#include "Song.h"
#include "AppFolders.h"
#include "Effects.h"
#include "Instruments.h"
#include "Plugins.h"
#include "Sends.h"
#include "SoundFontPlugin.h"
#include "SynthPlugin.h"

namespace hforge
{
namespace
{
    void fail (const juce::String& message)
    {
        throw std::runtime_error (message.toStdString());
    }

}

void EngineUI::runTaskWithProgressBar (te::ThreadPoolJobWithProgress& task)
{
    while (task.runJob() == juce::ThreadPoolJob::jobNeedsRunningAgain) {}
}

std::unique_ptr<te::Engine> makeEngine (const juce::String& name, std::unique_ptr<te::UIBehaviour> ui)
{
    // Tracktion only scans plugins in another process if the engine says it can
    struct Behaviour : te::EngineBehaviour
    {
        bool canScanPluginsOutOfProcess() override    { return true; }
    };

    auto engine = std::make_unique<te::Engine> (name, std::move (ui), std::make_unique<Behaviour>());
    engine->getPluginManager().createBuiltInType<SoundFontPlugin>();
    engine->getPluginManager().createBuiltInType<SynthPlugin>();
    registerEffects (*engine);
    return engine;
}

Song::Song (te::Engine& e) : engine (e)
{
    createNew();
}

Song::~Song()
{
    stopListening();
    stopPreview();
}

void Song::preview (te::AudioTrack& track, const std::vector<PreviewNote>& notes)
{
    stopPreview();
    previewTrack = &track;

    const auto msPerBeat = 60000.0 / current->tempoSequence.getTempo (0)->getBpm();

    for (auto& n : notes)
    {
        upcoming.push_back ({ n.start * msPerBeat, juce::MidiMessage::noteOn (1, n.pitch, (juce::uint8) n.velocity) });
        upcoming.push_back ({ (n.start + n.length) * msPerBeat, juce::MidiMessage::noteOff (1, n.pitch) });
    }

    // note offs go first, so a note that repeats right away isn't cut short
    std::stable_sort (upcoming.begin(), upcoming.end(), [] (auto& x, auto& y)
    {
        return x.ms < y.ms || (x.ms == y.ms && x.message.isNoteOff() && y.message.isNoteOn());
    });

    previewStarted = juce::Time::getMillisecondCounterHiRes();
    startTimer (5);
    timerCallback();    // whatever's due right away
}

void Song::timerCallback()
{
    const auto now = juce::Time::getMillisecondCounterHiRes() - previewStarted;

    while (! upcoming.empty() && upcoming.front().ms <= now)
    {
        const auto message = upcoming.front().message;
        upcoming.erase (upcoming.begin());

        if (message.isNoteOn())
            sounding.add (message.getNoteNumber());
        else
            sounding.removeFirstMatchingValue (message.getNoteNumber());

        previewTrack->injectLiveMidiMessage (message, {});
    }

    if (upcoming.empty())
        stopTimer();
}

void Song::stopPreview()
{
    stopTimer();
    upcoming.clear();

    for (auto pitch : sounding)
        previewTrack->injectLiveMidiMessage (juce::MidiMessage::noteOff (1, pitch), {});

    sounding.clear();
    previewTrack = nullptr;
}

juce::String Song::name() const
{
    return songFile == juce::File() ? juce::String ("Untitled") : songFile.getFileNameWithoutExtension();
}

void Song::replaceEdit (std::unique_ptr<te::Edit> next, const juce::File& file)
{
    stopPreview();

    if (current != nullptr)
        current->getTransport().stop (false, true);

    meters.forget();
    copied.clear();
    current = std::move (next);
    songFile = file;
    current->editFileRetriever = [this] { return songFile; };     // so audio paths stay relative to the song
    keepFreezesWithSong();
    addMasterMeter (*current);
    current->getUndoManager().clearUndoHistory();
    current->getTransport().ensureContextAllocated();
    unsaved = false;
}

// Frozen tracks are rendered into the song's own folder, so they come back when the song opens.
// Tracktion looks for them in a folder named after the edit's id, so every song gets the same id.
static const te::ProjectItemID songId (1, te::ProjectID());

static juce::File freezeFolder (const juce::File& song)
{
    return song.getParentDirectory().getChildFile ("freeze")
               .getChildFile ("edit_" + te::ProjectItemRef (songId).toIDForFilename());
}

void Song::keepFreezesWithSong()
{
    if (songFile != juce::File())
        current->setTempDirectory (freezeFolder (songFile));
}

void Song::freezeTrack (te::AudioTrack& track)
{
    if (songFile == juce::File())
        fail ("Save the song first, then freeze a track");

    if (auto result = track.setFrozen (true, te::Track::individualFreeze); result.failed())
        fail (result.getErrorMessage());
}

void Song::unfreezeTrack (te::AudioTrack& track)
{
    track.unfreeze (te::Track::individualFreeze);
}

void Song::createNew()
{
    auto next = te::loadEditFromState (engine, te::loadEditFromFile (engine, {}, songId));

    // tracktion starts with one blank track, we want none
    for (auto track : te::getAudioTracks (*next))
        next->deleteTrack (track);

    next->clickTrackEnabled = false;
    replaceEdit (std::move (next), {});
}

void Song::open (const juce::File& file)
{
    if (! file.existsAsFile())
        fail ("Can't find " + file.getFullPathName());

    auto xml = juce::parseXML (file);

    if (xml == nullptr || ! xml->hasTagName ("EDIT"))
        fail (file.getFileName() + " isn't an HForge song");

    // tracktion checks that a frozen track's file is there while the song loads, so it has to look in the song's folder then
    auto& temp = engine.getTemporaryFileManager();
    const auto frozen = file.getParentDirectory().getChildFile ("freeze");

    if (! temp.setTempDirectory (frozen))
        fail ("Couldn't use " + frozen.getFullPathName());

    const auto state = te::loadEditFromFile (engine, file, songId);
    std::unique_ptr<te::Edit> loaded;

    // the song's file is needed while loading, to find the audio next to it
    if (state.isValid())
        loaded = te::Edit::createEdit ({ engine, state, songId, te::Edit::forEditing, nullptr,
                                         te::Edit::getDefaultNumUndoLevels(), [file] { return file; }, {} });

    if (! temp.setTempDirectory (engine.getPropertyStorage().getAppCacheFolder().getChildFile ("Temporary")))
        fail ("Couldn't go back to the normal temp folder");

    // setting the folder made it, and most songs have nothing frozen
    if (frozen.getNumberOfChildFiles (juce::File::findFilesAndDirectories) == 0)
        frozen.deleteFile();

    if (loaded == nullptr)
        fail ("Couldn't open " + file.getFileName());

    replaceEdit (std::move (loaded), file);
    applyAllSettings (*current);
}

void Song::save()
{
    if (songFile == juce::File())
        fail ("This song hasn't been saved anywhere yet");

    if (! te::EditFileOperations (*current).writeToFile (songFile, false))
        fail ("Couldn't write " + songFile.getFullPathName());

    unsaved = false;
}

void Song::saveAs (const juce::File& chosen)
{
    const auto songName = chosen.getFileNameWithoutExtension();
    const auto parent = chosen.getParentDirectory();
    const auto folder = parent.getFileName() == songName ? parent : parent.getChildFile (songName);

    if (auto result = folder.createDirectory(); result.failed())
        fail (result.getErrorMessage());

    // imported sounds and frozen tracks live next to the song, so they have to come along
    for (auto sub : { "audio", "freeze" })
    {
        const auto old = songFile.getParentDirectory().getChildFile (sub);
        const auto moved = folder.getChildFile (sub);

        if (songFile != juce::File() && old.isDirectory() && old != moved && ! old.copyDirectoryTo (moved))
            fail (juce::String ("Couldn't copy the ") + sub + " into " + folder.getFullPathName());
    }

    songFile = folder.getChildFile (songName + ".hforge");
    keepFreezesWithSong();
    save();
}

void Song::rename (const juce::String& wanted)
{
    const auto to = juce::File::createLegalFileName (wanted.trim());

    if (songFile == juce::File())
        fail ("Save the song before renaming it");
    if (to.isEmpty())
        fail ("A song needs a name");
    if (to == name())
        return;

    const auto original = songFile;
    auto folder = original.getParentDirectory();
    const bool ownFolder = folder.getFileName() == name();
    const auto movedFolder = ownFolder ? folder.getSiblingFile (to) : folder;
    const auto renamed = movedFolder.getChildFile (to + ".hforge");

    if (ownFolder ? movedFolder.exists() : renamed.exists())
        fail ("There's already a song called " + to);

    // The open song keeps its audio files locked, and Windows won't rename a folder
    // with open files in it. So save, close it, rename, and open it again.
    save();
    createNew();

    juce::String problem;

    if (ownFolder && ! folder.moveFileTo (movedFolder))
        problem = "Couldn't rename " + folder.getFullPathName();
    else if (! movedFolder.getChildFile (original.getFileName()).moveFileTo (renamed))
        problem = "Couldn't rename the song file";

    open (problem.isEmpty() ? renamed : original);

    if (problem.isNotEmpty())
        fail (problem);
}

void Song::saveCopy (const juce::File& copy)
{
    if (auto result = copy.getParentDirectory().createDirectory(); result.failed())
        fail (result.getErrorMessage());

    if (! te::EditFileOperations (*current).writeToFile (copy, false))
        fail ("Couldn't write " + copy.getFullPathName());
}

void Song::saveTemplate (const juce::File& file)
{
    for (auto track : te::getAudioTracks (*current))
        for (auto clip : track->getClips())
            if (dynamic_cast<te::WaveAudioClip*> (clip) != nullptr)
                fail ("A template can't hold recorded or imported audio. Delete the audio clips first.");

    saveCopy (file);
}

void Song::restore (const juce::File& copy)
{
    open (copy);
    songFile = {};          // it's still the song nobody has saved yet
    unsaved = true;
}

te::AudioTrack& Song::addTrack (const juce::String& instrument)
{
    const auto name = instrumentName (engine, instrument);

    if (name.isEmpty())
        fail ("No instrument called " + instrument);

    auto track = current->insertNewAudioTrack (te::TrackInsertPoint::getEndOfTracks (*current), nullptr);

    if (track == nullptr)
        fail ("Couldn't add a track");

    addInstrument (*track, instrument);
    track->setName (name);
    return *track;
}

te::AudioTrack& Song::addAudioTrack()
{
    auto track = current->insertNewAudioTrack (te::TrackInsertPoint::getEndOfTracks (*current), nullptr);

    if (track == nullptr)
        fail ("Couldn't add a track");

    track->setName ("Audio");
    return *track;
}

void Song::setSend (te::AudioTrack& track, int bus, float amount)
{
    setSendAmount (track, bus, amount);

    if (amount <= 0.0f || returnTrack (*current, bus) != nullptr)
        return;

    // a track that plays the bus through its effect, all effect and none of the dry sound
    auto& bust = addAudioTrack();
    bust.setName (sendBusName (bus));

    auto receiver = current->getPluginCache().createNewPlugin (te::AuxReturnPlugin::xmlTypeName, {});

    if (receiver == nullptr)
        fail ("Couldn't make the " + sendBusName (bus) + " bus");

    bust.pluginList.insertPlugin (receiver, 0, nullptr);
    dynamic_cast<te::AuxReturnPlugin&> (*receiver).busNumber = bus;
    addEffect (bust, sendBusEffect (bus), 0);

    for (auto plugin : bust.pluginList)
    {
        if (! isEffect (*plugin))
            continue;

        setEffectValue (*plugin, bus == 0 ? "wet" : "mix", 1.0f);

        if (bus == 0)
            setEffectValue (*plugin, "dry", 0.0f);
    }
}

te::WaveAudioClip& Song::importAudio (te::AudioTrack* track, const juce::File& source, double startBeat, double fileBpm)
{
    if (songFile == juce::File())
        fail ("Save the song first, then import audio");

    if (track != nullptr && instrumentPlugin (*track) != nullptr)
        fail ("That track plays notes. Pick an audio track");

    std::unique_ptr<juce::AudioFormatReader> reader (
        engine.getAudioFileFormatManager().readFormatManager.createReaderFor (source));

    if (reader == nullptr || reader->lengthInSamples == 0)
        fail ("Can't read " + source.getFileName());

    auto folder = songFile.getParentDirectory().getChildFile ("audio");
    auto copy = source;

    if (source.getParentDirectory() != folder)
    {
        folder.createDirectory();
        copy = folder.getNonexistentChildFile (source.getFileNameWithoutExtension(), source.getFileExtension());

        if (! source.copyFileTo (copy))
            fail ("Couldn't copy " + source.getFileName() + " into the song folder");
    }

    const auto start = current->tempoSequence.toTime (te::BeatPosition::fromBeats (startBeat));
    const auto length = te::TimeDuration::fromSeconds ((double) reader->lengthInSamples / reader->sampleRate);

    if (track == nullptr)
        track = &addAudioTrack();

    auto clip = te::insertWaveClip (*track, copy.getFileNameWithoutExtension(), copy, { .time = { start, length } },
                                    te::DeleteExistingClips::yes);     // it covers whatever was there

    if (clip == nullptr)
        fail ("Couldn't add the clip");

    if (fileBpm > 0)
    {
        clip->getLoopInfo().setBpm (fileBpm, clip->getAudioFile().getInfo());
        clip->setAutoTempo (true);
        clip->setLength (te::TimeDuration::fromSeconds (length.inSeconds() * fileBpm / current->tempoSequence.getTempo (0)->getBpm()), true);
    }

    return *clip;
}

void Song::startRecording (te::AudioTrack& track)
{
    if (songFile == juce::File())
        fail ("Save the song first, then record");

    if (instrumentPlugin (track) != nullptr)
        fail ("That track plays notes. Pick an audio track");

    auto* microphone = engine.getDeviceManager().getDefaultWaveInDevice();

    if (microphone == nullptr)
        fail ("No microphone found. Pick an input in Settings > Audio");

    recordedTrack = track.itemID.toString();
    clipsBeforeTake.clear();

    for (auto clip : track.getClips())
        clipsBeforeTake.insert (clip->itemID.toString());

    songFile.getParentDirectory().getChildFile ("audio").createDirectory();
    microphone->setFilenameMask ("%projectdir%/audio/%track%_%take%");
    microphone->setMonitorMode (te::InputDevice::MonitorMode::off);      // no feedback through the speakers
    // clicks at the song's tempo before it starts
    current->setCountInMode (countInBars == 0 ? te::Edit::CountIn::none
                           : countInBars == 1 ? te::Edit::CountIn::oneBar : te::Edit::CountIn::twoBar);

    if (! microphone->isEnabled())
        microphone->setEnabled (true);

    stopListening();
    microphone->levelMeasurer.addClient (micClient);
    listeningTo = microphone;

    auto& transport = current->getTransport();
    transport.ensureContextAllocated();
    auto* input = current->getCurrentPlaybackContext()->getInputFor (microphone);

    if (input == nullptr)
        fail ("The microphone isn't ready, try again");

    auto target = input->setTarget (track.itemID, true, nullptr);

    if (! target)
        fail (target.error());

    (*target)->recordEnabled = true;
    transport.record (false);
}

// Takes are our own list on the clip (a clip's state holds the files). The engine's built-in takes
// only work with project items, which songs here don't use.
static const juce::Identifier takesId ("HFORGE_TAKES"), takeId ("HFORGE_TAKE"), currentTakeId ("hforgeTake");

static juce::ValueTree takesOf (te::WaveAudioClip& clip)
{
    return clip.state.getChildWithName (takesId);
}

int numTakes (te::WaveAudioClip& clip)
{
    return takesOf (clip).getNumChildren();
}

int currentTake (te::WaveAudioClip& clip)
{
    return clip.state.getProperty (currentTakeId, 0);
}

static void addTake (te::WaveAudioClip& clip, const juce::File& file)
{
    auto* undo = &clip.edit.getUndoManager();
    auto list = clip.state.getOrCreateChildWithName (takesId, undo);
    juce::ValueTree take (takeId);
    te::SourceFileReference (clip.edit, take, te::IDs::source).setToFile (file, te::SourceFileReference::PathStyle::chooseBest, false);
    list.addChild (take, -1, undo);
}

void selectTake (te::WaveAudioClip& clip, int take)
{
    auto chosen = takesOf (clip).getChild (take);
    const auto file = te::SourceFileReference (clip.edit, chosen, te::IDs::source).getFile();
    te::SourceFileReference (clip.edit, clip.state, te::IDs::source).setToFile (file, te::SourceFileReference::PathStyle::chooseBest, false);
    clip.state.setProperty (currentTakeId, take, &clip.edit.getUndoManager());
}

void keepAsTakes (te::AudioTrack& track, const std::set<juce::String>& before)
{
    constexpr double sameStart = 0.05;      // seconds

    // look them all up first, merging changes the clips
    std::vector<te::WaveAudioClip*> fresh, older;

    for (auto clip : track.getClips())
        if (auto sound = dynamic_cast<te::WaveAudioClip*> (clip))
            (before.count (clip->itemID.toString()) > 0 ? older : fresh).push_back (sound);

    for (auto newer : fresh)
        for (auto old : older)
        {
            if (std::abs ((old->getPosition().getStart() - newer->getPosition().getStart()).inSeconds()) > sameStart
                  || old->getPosition().getOffset().inSeconds() > sameStart)
                continue;

            // the first take of an older clip is the sound it already plays
            if (numTakes (*old) == 0)
                addTake (*old, old->getOriginalFile());

            addTake (*old, newer->getOriginalFile());
            newer->removeFromParent();
            selectTake (*old, numTakes (*old) - 1);
            break;
        }
}

void Song::stopRecording()
{
    current->getTransport().stop (false, false);        // turns what was recorded into a clip

    for (auto track : te::getAudioTracks (*current))
        if (track->itemID.toString() == recordedTrack)
            keepAsTakes (*track, clipsBeforeTake);

    stopListening();

    // nothing stays armed, so the song never records by surprise
    for (auto* input : current->getCurrentPlaybackContext()->getAllInputs())
        for (auto id : input->getTargets())
            (void) input->removeTarget (id, nullptr);
}

// still true during the count-in, the screen counts down until the take starts
juce::String Song::recordingTrack() const
{
    if (! current->getTransport().isRecording())
        return {};

    for (auto* input : current->getCurrentPlaybackContext()->getAllInputs())
        if (! input->getTargets().isEmpty())
            return input->getTargets()[0].toString();

    return {};
}

void Song::stopListening()
{
    if (listeningTo != nullptr)
        listeningTo->levelMeasurer.removeClient (micClient);

    listeningTo = nullptr;
}

float Song::micLevel()
{
    float loudest = -100.0f;

    if (listeningTo != nullptr)
        for (int channel = 0; channel < micClient.getNumChannelsUsed(); ++channel)
            loudest = std::max (loudest, micClient.getAndClearAudioLevel (channel).dB);

    return loudest;
}

double Song::endBeat() const
{
    double end = 0;

    for (auto track : te::getAudioTracks (*current))
        for (auto clip : track->getClips())
            end = std::max (end, clip->getEndBeat().inBeats());

    return end;
}

juce::ValueTree Song::markers() const
{
    return current->state.getOrCreateChildWithName ("HFORGEMARKERS", nullptr);
}

void Song::importMidi (const juce::File& file)
{
    juce::OwnedArray<te::MidiList> lists;
    juce::Array<te::BeatPosition> tempoBeats;
    juce::Array<double> bpms;
    juce::Array<int> numerators, denominators;
    te::BeatDuration length;

    const bool read = te::MidiList::readSeparateTracksFromFile (file, lists, tempoBeats, bpms,
                                                                numerators, denominators, length, false);

    for (int i = lists.size(); --i >= 0;)
        if (lists[i]->getNumNotes() == 0)
            lists.remove (i);

    if (! read || lists.isEmpty())
        fail ("No notes found in " + file.getFileName());

    if (instruments().empty())
        fail (instrumentProblems());

    auto& edit = *current;
    auto um = &edit.getUndoManager();

    // an empty song takes the file's tempo
    if (endBeat() == 0 && ! bpms.isEmpty())
        edit.tempoSequence.getTempo (0)->setBpm (bpms.getFirst());

    const double beatsPerBar = edit.tempoSequence.getTimeSig (0)->numerator.get();

    for (auto list : lists)
    {
        auto& track = addTrack (instruments().front().id);
        const auto lastBeat = list->getLastBeatNumber().inBeats();
        const auto clipLength = std::ceil (lastBeat / beatsPerBar) * beatsPerBar;
        const auto end = edit.tempoSequence.toTime (te::BeatPosition::fromBeats (clipLength));

        auto clip = track.insertMIDIClip (file.getFileNameWithoutExtension(), { te::TimePosition(), end }, nullptr);

        if (clip == nullptr)
            fail ("Couldn't add a clip");

        for (auto note : list->getNotes())
            clip->getSequence().addNote (note->getNoteNumber(), note->getStartBeat(), note->getLengthBeats(),
                                         note->getVelocity(), 0, um);
    }
}

void Song::exportWav (const juce::File& file)
{
    juce::WavAudioFormat wav;
    render (file, wav);
}

void Song::exportFlac (const juce::File& file)
{
    juce::FlacAudioFormat flac;
    render (file, flac);
}

void Song::exportMp3 (const juce::File& file)
{
    te::LibLameEncoderAudioFormat mp3 (appFolder ("lib").getChildFile ("libmp3lame.dll").getFullPathName());

    if (! mp3.isLibraryLoaded())
        fail ("MP3 export needs lib/libmp3lame.dll in the HForge folder");

    render (file, mp3, 0);      // option 0 is the best variable bit rate (V0)
}

void Song::exportMidi (const juce::File& file)
{
    renderTo (file, [] (te::Renderer::Parameters& params)
    {
        params.audioFormat = nullptr;
        params.createMidiFile = true;
    });
}

void Song::exportStems (const juce::File& folder)
{
    if (endBeat() == 0)
        fail ("Nothing to export yet");

    folder.createDirectory();
    juce::WavAudioFormat wav;
    int number = 0;

    for (auto track : te::getAudioTracks (*current))
    {
        if (track->getClips().isEmpty())
            continue;

        const auto name = juce::String (++number).paddedLeft ('0', 2) + " " + track->getName();
        const juce::Array<te::Track*> only { track };

        renderTo (folder.getChildFile (juce::File::createLegalFileName (name) + ".wav"),
                  [&] (te::Renderer::Parameters& params)
                  {
                      params.audioFormat = &wav;
                      params.tracksToDo = te::toBitSet (only);
                  });
    }
}

void Song::render (const juce::File& file, juce::AudioFormat& format, int quality)
{
    renderTo (file, [&] (te::Renderer::Parameters& params)
    {
        params.audioFormat = &format;
        params.quality = quality;
    });
}

// the whole song unless `adjust` picks fewer tracks or a different format
void Song::renderTo (const juce::File& file, const std::function<void (te::Renderer::Parameters&)>& adjust)
{
    auto& edit = *current;

    if (endBeat() == 0)
        fail ("Nothing to export yet");

    te::Renderer::Parameters params (edit);
    params.destFile = file;
    params.bitDepth = 24;
    params.time = { te::TimePosition(), edit.tempoSequence.toTime (te::BeatPosition::fromBeats (endBeat())) };
    params.endAllowance = te::TimeDuration::fromSeconds (3.0);
    params.useMasterPlugins = true;
    params.canRenderInMono = false;
    params.tracksToDo = te::toBitSet (te::getAllTracks (edit));
    adjust (params);

    file.deleteFile();
    const bool ok = te::Renderer::renderToFile ("Exporting", params).existsAsFile();
    edit.getTransport().ensureContextAllocated();

    if (! ok)
        fail ("Export failed");
}
}
