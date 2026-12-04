#include "Commands.h"
#include "Fx.h"
#include "Automation.h"
#include "Effects.h"
#include "HumNotes.h"
#include "Instruments.h"
#include "Loops.h"
#include "MidiTools.h"
#include "Plugins.h"
#include "SongState.h"
#include "SoundFontPlugin.h"
#include "SynthPlugin.h"
#include "Synths.h"

namespace hforge
{
namespace
{
    void fail (const juce::String& message)
    {
        throw std::runtime_error (message.toStdString());
    }

    // ---- reading arguments ----
    juce::var need (const juce::var& args, const char* key)
    {
        if (! args.hasProperty (key))
            fail (juce::String ("Missing ") + key);

        return args[key];
    }

    double num (const juce::var& args, const char* key)
    {
        const auto v = need (args, key);

        if (! (v.isInt() || v.isInt64() || v.isDouble()) || ! std::isfinite ((double) v))
            fail (juce::String (key) + " must be a number");

        return v;
    }

    double atLeast (const juce::var& args, const char* key, double minimum)
    {
        const auto v = num (args, key);

        if (v < minimum)
            fail (juce::String (key) + " is too small");

        return v;
    }

    const juce::Array<juce::var>& list (const juce::var& args, const char* key)
    {
        need (args, key);

        if (auto array = args[key].getArray())
            return *array;

        fail (juce::String (key) + " must be a list");
        std::abort();
    }

    // ---- finding things ----
    te::AudioTrack& findTrack (Song& song, const juce::var& args)
    {
        const auto id = need (args, "track").toString();

        for (auto track : te::getAudioTracks (song.edit()))
            if (track->itemID.toString() == id)
                return *track;

        fail ("That track is gone");
        std::abort();
    }

    // a frozen track plays its rendered sound, so changing what makes that sound would do nothing
    void checkNotFrozen (te::AudioTrack& track)
    {
        if (track.isFrozen (te::Track::anyFreeze))
            fail ("\"" + track.getName() + "\" is frozen. Unfreeze it to change its sound");
    }

    te::Clip& findClip (Song& song, const juce::var& args)
    {
        const auto id = need (args, "clip").toString();

        for (auto track : te::getAudioTracks (song.edit()))
            for (auto clip : track->getClips())
                if (clip->itemID.toString() == id)
                    return *clip;

        fail ("That clip is gone");
        std::abort();
    }

    te::MidiClip& findMidiClip (Song& song, const juce::var& args)
    {
        if (auto midi = dynamic_cast<te::MidiClip*> (&findClip (song, args)))
            return *midi;

        fail ("That clip has no notes");
        std::abort();
    }

    bool playsNotes (te::AudioTrack& track)
    {
        return instrumentPlugin (track) != nullptr;
    }

    te::MidiNote& findNote (te::MidiClip& clip, const juce::var& args)
    {
        const int index = (int) num (args, "note");
        const auto& notes = clip.getSequence().getNotes();

        if (index < 0 || index >= notes.size())
            fail ("That note is gone");

        return *notes[index];
    }

    te::TimePosition timeAt (te::Edit& edit, double beat)
    {
        return edit.tempoSequence.toTime (te::BeatPosition::fromBeats (beat));
    }

    te::TimeRange timeRange (te::Edit& edit, double start, double length)
    {
        return { timeAt (edit, start), timeAt (edit, start + length) };
    }

    constexpr double shortest = 1.0 / 16.0;     // beats

    // A clip put down over others wins: the parts of them it covers get cut away, so nothing hides underneath.
    void makeRoom (te::Clip& clip)
    {
        const auto range = clip.getEditTimeRange();
        std::vector<te::Clip::Ptr> others;      // look them up first, cutting changes the list

        for (auto other : dynamic_cast<te::ClipTrack&> (*clip.getTrack()).getClips())
            if (other != &clip && other->getEditTimeRange().overlaps (range))
                others.push_back (other);

        for (auto& other : others)
            te::deleteRegion (*other, range);
    }

    // Several clips put down at once. They're all placed before any cutting, so one landing
    // where another used to be doesn't cut that one before it moves. One cut away by an
    // earlier one in the list (they overlapped to begin with) is skipped.
    void makeRoom (const std::vector<te::Clip::Ptr>& clips)
    {
        for (auto& clip : clips)
            if (clip->getTrack() != nullptr)
                makeRoom (*clip);
    }

    // ---- tracks ----
    void addTrack (Song& song, const juce::var& a)
    {
        song.addTrack (need (a, "instrument").toString());
    }

    void addAudioTrack (Song& song, const juce::var&)
    {
        song.addAudioTrack();
    }

    // goes on the picked track if it's an audio track, otherwise on a new one
    void importAudio (Song& song, const juce::var& a)
    {
        auto picked = need (a, "track").toString().isEmpty() ? nullptr : &findTrack (song, a);
        song.importAudio (picked != nullptr && ! playsNotes (*picked) ? picked : nullptr,
                          juce::File (need (a, "file").toString()), atLeast (a, "start", 0), 0);
    }

    // like importAudio, but from the loops folder, stretched to the song's tempo when the loop says its own
    void addLoop (Song& song, const juce::var& a)
    {
        const auto& loop = findLoop (need (a, "loop").toString());
        auto picked = need (a, "track").toString().isEmpty() ? nullptr : &findTrack (song, a);
        song.importAudio (picked != nullptr && ! playsNotes (*picked) ? picked : nullptr,
                          loop.file, atLeast (a, "start", 0), loop.bpm);
    }

    void previewLoopCommand (Song& song, const juce::var& a)
    {
        previewLoop (song.edit().engine, findLoop (need (a, "loop").toString()));
    }

    void stopLoopPreviewCommand (Song&, const juce::var&)
    {
        stopLoopPreview();
    }

    void record (Song& song, const juce::var& a)
    {
        song.startRecording (findTrack (song, a));
    }

    void stopRecording (Song& song, const juce::var&)
    {
        song.stopRecording();
    }

    void removeTrack (Song& song, const juce::var& a)
    {
        auto& track = findTrack (song, a);
        clearSidechainsFrom (song.edit(), track);
        song.edit().deleteTrack (&track);
    }

    // Tracks without a picked colour get theirs from their row, so give them that one
    // for good before rows change, or moving a track would recolour the others.
    void keepColours (Song& song)
    {
        for (auto track : te::getAudioTracks (song.edit()))
            track->setColour (trackColour (*track));
    }

    // "#rrggbb"
    juce::Colour colourFrom (const juce::String& text)
    {
        const auto hex = text.removeCharacters ("#");

        if (hex.length() != 6 || ! hex.containsOnly ("0123456789abcdefABCDEF"))
            fail ("Colours look like #ff8a1f");

        return juce::Colour ((juce::uint32) (0xff000000 | (juce::uint32) hex.getHexValue32()));
    }

    // "index" is the row it ends up on
    void moveTrack (Song& song, const juce::var& a)
    {
        auto& track = findTrack (song, a);
        auto others = te::getAudioTracks (song.edit());
        others.removeFirstMatchingValue (&track);
        const int index = (int) num (a, "index");

        if (index < 0 || index > others.size())
            fail ("There's no row there");

        keepColours (song);
        song.edit().moveTrack (&track, index < others.size() ? te::TrackInsertPoint (*others[index], true)
                                                             : te::TrackInsertPoint (*others.getLast(), false));
    }

    // the copy goes right below, with its sound, effects and clips
    void duplicateTrack (Song& song, const juce::var& a)
    {
        auto& track = findTrack (song, a);
        keepColours (song);

        if (song.edit().copyTrack (&track, te::TrackInsertPoint (track, false)) == nullptr)
            fail ("Couldn't copy the track");
    }

    // ---- folders ----
    te::FolderTrack& findFolder (Song& song, const juce::var& args)
    {
        const auto id = need (args, "folder").toString();

        for (auto folder : te::getTracksOfType<te::FolderTrack> (song.edit(), true))
            if (folder->itemID.toString() == id)
                return *folder;

        fail ("That folder is gone");
        std::abort();
    }

    void addFolder (Song& song, const juce::var&)
    {
        auto& edit = song.edit();
        auto folder = edit.insertNewFolderTrack (te::TrackInsertPoint::getEndOfTracks (edit), nullptr, false);

        if (folder == nullptr)
            fail ("Couldn't add a folder");

        folder->setName ("Folder " + juce::String (te::getTracksOfType<te::FolderTrack> (edit, true).size()));
    }

    void setFolder (Song& song, const juce::var& a)
    {
        auto& folder = findFolder (song, a);

        if (a.hasProperty ("name")) folder.setName (a["name"].toString());
        if (a.hasProperty ("mute")) folder.setMute ((bool) a["mute"]);
        if (a.hasProperty ("solo")) folder.setSolo ((bool) a["solo"]);
    }

    // "index" counts the audio tracks outside this folder, like moveTrack. Folders don't nest,
    // so landing in front of a track inside another folder puts it in front of that folder.
    void moveFolder (Song& song, const juce::var& a)
    {
        auto& folder = findFolder (song, a);
        auto others = te::getAudioTracks (song.edit());
        others.removeIf ([&] (te::AudioTrack* t) { return t->getParentFolderTrack() == &folder; });
        const int index = (int) num (a, "index");

        if (index < 0 || index > others.size())
            fail ("There's no row there");

        keepColours (song);

        if (index == others.size())
            return song.edit().moveTrack (&folder, te::TrackInsertPoint::getEndOfTracks (song.edit()));

        te::Track* before = others[index];
        if (auto parent = before->getParentFolderTrack())
            before = parent;

        song.edit().moveTrack (&folder, te::TrackInsertPoint (*before, true));
    }

    // "keepTracks" moves the tracks inside out to where the folder was, otherwise they go with it
    void removeFolder (Song& song, const juce::var& a)
    {
        auto& folder = findFolder (song, a);

        const bool keep = need (a, "keepTracks");

        for (auto track : folder.getAllSubTracks (false))
            if (keep)
                song.edit().moveTrack (track, te::TrackInsertPoint (folder, true));
            else if (auto audio = dynamic_cast<te::AudioTrack*> (track))
                clearSidechainsFrom (song.edit(), *audio);      // like removeTrack, nothing ducks from a gone track

        song.edit().deleteTrack (&folder);
    }

    // goes in as the folder's last track. "folder" empty takes it out, to just below its folder.
    void putInFolder (Song& song, const juce::var& a)
    {
        auto& track = findTrack (song, a);
        keepColours (song);

        if (need (a, "folder").toString().isEmpty())
        {
            auto parent = track.getParentFolderTrack();

            if (parent == nullptr)
                fail ("That track isn't in a folder");

            song.edit().moveTrack (&track, te::TrackInsertPoint (*parent, false));
            return;
        }

        auto& folder = findFolder (song, a);
        auto inside = folder.getAllSubTracks (false);
        song.edit().moveTrack (&track, te::TrackInsertPoint (&folder, inside.isEmpty() ? nullptr : inside.getLast()));
    }

    void setTrack (Song& song, const juce::var& a)
    {
        auto& track = findTrack (song, a);
        auto mixer = track.getVolumePlugin();

        if (a.hasProperty ("name"))
        {
            track.setName (a["name"].toString());
            track.state.setProperty (nameSetId, true, &song.edit().getUndoManager());
        }

        if (a.hasProperty ("color"))  track.setColour (colourFrom (a["color"].toString()));
        if (a.hasProperty ("mute"))   track.setMute ((bool) a["mute"]);
        if (a.hasProperty ("solo"))   track.setSolo ((bool) a["solo"]);
        if (a.hasProperty ("volume")) mixer->setVolumeDb ((float) num (a, "volume"));
        if (a.hasProperty ("pan"))    mixer->setPan ((float) num (a, "pan"));
        if (a.hasProperty ("instrument"))
        {
            checkNotFrozen (track);
            changeInstrument (track, a["instrument"].toString());
        }
    }

    // the knobs on a track's instrument. A .sf2 sound has attack and release (seconds added) and brightness (0 to 1),
    // the synth has its own list (see SynthPlugin.cpp)
    void setSound (Song& song, const juce::var& a)
    {
        auto& track = findTrack (song, a);
        auto plugin = instrumentPlugin (track);
        checkNotFrozen (track);

        if (auto synth = dynamic_cast<SynthPlugin*> (plugin))
        {
            for (auto& knob : a.getDynamicObject()->getProperties())
                if (knob.name.toString() != "track")
                    synth->setKnob (knob.name.toString(), (float) knob.value);

            return;
        }

        auto font = dynamic_cast<SoundFontPlugin*> (plugin);

        if (font == nullptr)
            fail ("This track's instrument has no sound knobs");

        if (a.hasProperty ("attack"))      font->setAttack ((float) num (a, "attack"));
        if (a.hasProperty ("release"))     font->setRelease ((float) num (a, "release"));
        if (a.hasProperty ("brightness"))  font->setBrightness ((float) num (a, "brightness"));
    }

    // keeps the track's synth in the synths folder under a name, and the track now plays that saved synth
    void saveSynthAs (Song& song, const juce::var& a)
    {
        auto synth = dynamic_cast<SynthPlugin*> (instrumentPlugin (findTrack (song, a)));

        if (synth == nullptr)
            fail ("This track's instrument isn't the synth");

        synth->setPresetId (saveSynth (need (a, "name").toString(), synth->knobs()));
    }

    void setSend (Song& song, const juce::var& a)
    {
        song.setSend (findTrack (song, a), (int) num (a, "bus"), (float) num (a, "amount"));
    }

    void freezeTrack (Song& song, const juce::var& a)
    {
        auto& track = findTrack (song, a);

        if ((bool) need (a, "frozen"))
            song.freezeTrack (track);
        else
            song.unfreezeTrack (track);
    }

    // ---- effects ----
    te::Plugin& findEffect (Song& song, const juce::var& args)
    {
        const auto id = need (args, "effect").toString();

        for (auto track : te::getAudioTracks (song.edit()))
            for (auto plugin : track->pluginList)
                if (plugin->itemID.toString() == id && isEffect (*plugin))
                {
                    checkNotFrozen (*track);
                    return *plugin;
                }

        for (auto plugin : song.edit().getMasterPluginList())
            if (plugin->itemID.toString() == id && isEffect (*plugin))
                return *plugin;

        fail ("That effect is gone");
        std::abort();
    }

    void addTrackEffect (Song& song, const juce::var& a)
    {
        const auto type = need (a, "type").toString();
        const int index = (int) num (a, "index");

        // "master" is the whole song's chain
        if (need (a, "track").toString() == "master")
            addMasterEffect (song.edit(), type, index);
        else
        {
            auto& track = findTrack (song, a);
            checkNotFrozen (track);
            addEffect (track, type, index);
        }
    }

    // a saved set of effects, put on the end of the chain
    void addEffectPreset (Song& song, const juce::var& a)
    {
        const bool master = need (a, "track").toString() == "master";
        auto* track = master ? nullptr : &findTrack (song, a);

        if (track != nullptr)
            checkNotFrozen (*track);

        addPreset (song.edit(), track, need (a, "effects"));
    }

    void vocalChain (Song& song, const juce::var& a)
    {
        auto& track = findTrack (song, a);
        checkNotFrozen (track);
        addVocalChain (track, need (a, "style").toString(), juce::jlimit (0, 11, (int) num (a, "key")), (bool) need (a, "minor"));
    }

    void moveTrackEffect (Song& song, const juce::var& a)
    {
        moveEffect (findEffect (song, a), (int) num (a, "index"));
    }

    void removeEffect (Song& song, const juce::var& a)
    {
        findEffect (song, a).deleteFromParent();
    }

    // the track a compressor ducks from, empty means none
    te::AudioTrack* sidechainSource (Song& song, const juce::String& id)
    {
        if (id.isEmpty())
            return nullptr;

        for (auto track : te::getAudioTracks (song.edit()))
            if (track->itemID.toString() == id)
                return track;

        fail ("That track is gone");
        std::abort();
    }

    void setEffect (Song& song, const juce::var& a)
    {
        auto& effect = findEffect (song, a);

        if (a.hasProperty ("setting") && effectTypeOf (effect) == nullptr) fail ("Use the plugin's own window");
        if (a.hasProperty ("setting")) setEffectValue (effect, a["setting"].toString(), (float) num (a, "value"));
        if (a.hasProperty ("enabled")) effect.setEnabled ((bool) a["enabled"]);
        if (a.hasProperty ("sidechain")) setSidechain (effect, sidechainSource (song, a["sidechain"].toString()));
    }

    // ---- plugin windows ----
    te::Plugin& pluginWithId (Song& song, const juce::var& a)
    {
        const auto id = need (a, "plugin").toString();

        for (auto plugin : te::getAllPlugins (song.edit(), false))
            if (plugin->itemID.toString() == id)
                return *plugin;

        fail ("That plugin is gone");
        std::abort();
    }

    // A VST3 keeps its settings inside itself. They're copied into the song before its window opens and
    // again when it closes, so everything changed in the window is one undo step.
    void keepPlugin (Song& song, const juce::var& a)    { pluginWithId (song, a).flushPluginStateToValueTree(); }

    void openPlugin (Song& song, const juce::var& a)
    {
        keepPlugin (song, a);
        pluginWithId (song, a).showWindowExplicitly();
    }

    // ---- automation ----
    // the song's own volume has a line too, its "track" is called master
    Knob automationKnob (Song& song, const juce::var& a)
    {
        const auto key = need (a, "key").toString();

        if (need (a, "track").toString() != "master")
            return findKnob (findTrack (song, a), key);

        for (auto& knob : masterKnobs (song.edit()))
            if (knob.key == key)
                return knob;

        fail ("That knob is gone");
        return {};
    }

    void setAutomation (Song& song, const juce::var& a)
    {
        auto knob = automationKnob (song, a);
        std::vector<Point> next;

        for (auto& p : list (a, "points"))
            next.push_back ({ atLeast (p, "beat", 0), (float) num (p, "value"),
                              p.hasProperty ("curve") ? (float) num (p, "curve") : 0.0f });

        setPoints (*knob.parameter, next);
    }

    void enableAutomation (Song& song, const juce::var& a)
    {
        auto knob = automationKnob (song, a);
        setLineEnabled (*knob.parameter, (bool) need (a, "enabled"));
    }

    // Recording a knob: rideAutomation turns it live while the song plays, then recordAutomation writes the
    // line it made. "begin" on the first ride starts the undo step both belong to.
    void rideAutomation (Song& song, const juce::var& a)
    {
        auto knob = automationKnob (song, a);

        if ((bool) need (a, "begin"))
            song.edit().getUndoManager().beginNewTransaction();

        rideKnob (*knob.parameter, (float) num (a, "value"));
    }

    void recordAutomation (Song& song, const juce::var& a)
    {
        endRide (*automationKnob (song, a).parameter);
        setAutomation (song, a);
    }

    // ---- clips ----
    // which of a sound clip's takes plays
    void setTake (Song& song, const juce::var& a)
    {
        auto* clip = dynamic_cast<te::WaveAudioClip*> (&findClip (song, a));

        if (clip == nullptr)
            fail ("Only sound clips have takes");

        const int take = (int) num (a, "take");

        if (take < 0 || take >= numTakes (*clip))
            fail ("That take is gone");

        selectTake (*clip, take);
    }

    void addClip (Song& song, const juce::var& a)
    {
        auto& track = findTrack (song, a);

        if (! playsNotes (track))
            fail ("Audio tracks take imported sounds, not notes");

        const auto range = timeRange (song.edit(), atLeast (a, "start", 0), atLeast (a, "length", shortest));

        auto clip = track.insertMIDIClip (track.getName(), range, nullptr);

        if (clip == nullptr)
            fail ("Couldn't add a clip");

        makeRoom (*clip);
    }

    void checkFits (te::Clip& clip, te::AudioTrack& track)
    {
        if ((dynamic_cast<te::MidiClip*> (&clip) != nullptr) != playsNotes (track))
            fail ("Notes and audio can't share a track");
    }

    void setChance (te::MidiClip& clip, te::MidiNote& note, int chance, juce::UndoManager* um)
    {
        if (chance >= 100)
            return note.state.removeProperty (chanceId, um);

        note.state.setProperty (chanceId, chance, um);

        if (auto track = dynamic_cast<te::AudioTrack*> (clip.getTrack()))
            useChance (*track);
    }

    // a clip that lands on a track brings its notes' chances with it
    void keepChances (te::Clip& clip)
    {
        if (auto midi = dynamic_cast<te::MidiClip*> (&clip))
            if (auto track = dynamic_cast<te::AudioTrack*> (clip.getTrack()))
                for (auto note : midi->getSequence().getNotes())
                    if (note->state.hasProperty (chanceId))
                        return useChance (*track);
    }

    te::Clip& moveOnly (Song& song, const juce::var& a)
    {
        auto& clip = findClip (song, a);
        const auto start = atLeast (a, "start", 0);
        auto& target = findTrack (song, a);

        checkFits (clip, target);

        if (clip.getTrack() != &target && ! clip.moveTo (target))
            fail ("Couldn't move the clip there");

        clip.setStart (timeAt (song.edit(), start), false, true);
        keepChances (clip);
        return clip;
    }

    void moveClip (Song& song, const juce::var& a)
    {
        makeRoom (moveOnly (song, a));
    }

    // ---- stretching clips ----
    struct NoteCopy { int pitch, velocity; double start, length; int chance; };

    std::vector<NoteCopy> notesOf (te::MidiClip& clip)
    {
        std::vector<NoteCopy> all;

        for (auto note : clip.getSequence().getNotes())
            all.push_back ({ note->getNoteNumber(), note->getVelocity(),
                             note->getStartBeat().inBeats(), note->getLengthBeats().inBeats(),
                             note->state.getProperty (chanceId, 100) });

        return all;
    }

    void addCopy (te::MidiClip& clip, const NoteCopy& n, double start, double length, juce::UndoManager* um)
    {
        setChance (clip, *clip.getSequence().addNote (n.pitch, te::BeatPosition::fromBeats (start), te::BeatDuration::fromBeats (length),
                                                      n.velocity, 0, um), n.chance, um);
    }

    // Stretching a note clip on the right repeats its notes into the new part (unless told not to).
    // A clip that already loops keeps looping instead. Audio clips just stop at the end of their file.
    void resizeClip (Song& song, const juce::var& a)
    {
        auto& clip = findClip (song, a);
        const auto length = atLeast (a, "length", shortest);
        const auto start = clip.getStartBeat().inBeats();
        auto end = timeAt (song.edit(), start + length);

        if (auto audio = dynamic_cast<te::WaveAudioClip*> (&clip))
        {
            const auto position = clip.getPosition();
            end = std::min (end, position.getStart() + (audio->getMaximumLength() - position.getOffset()));  // stretched if it follows the tempo
        }
        else if (auto midi = dynamic_cast<te::MidiClip*> (&clip))
        {
            const auto now = clip.getLengthInBeats().inBeats();
            const auto period = now + clip.getOffsetInBeats().inBeats();

            const auto um = &song.edit().getUndoManager();

            if (length > now && ! clip.isLooping() && (bool) need (a, "repeat"))
                for (auto& n : notesOf (*midi))
                    for (auto at = n.start + period; n.start < period && at < period + length - now - 1e-6; at += period)
                        addCopy (*midi, n, at, std::min (n.length, period + length - now - at), um);

            // making it shorter cuts off the notes that no longer fit
            if (length < now)
            {
                auto all = midi->getSequence().getNotes();      // look them all up first, editing re-sorts

                for (auto note : all)
                    if (note->getStartBeat().inBeats() >= period - now + length - 1e-6)
                        midi->getSequence().removeNote (*note, um);
            }
        }

        clip.setEnd (end, true);
        makeRoom (clip);
    }

    // a new clip made from a saved clip's state
    te::Clip& insertCopy (Song& song, const juce::ValueTree& source, te::AudioTrack& track, te::TimePosition start)
    {
        if (source.hasType (te::IDs::MIDICLIP) != playsNotes (track))
            fail ("Notes and audio can't share a track");

        auto state = source.createCopy();
        song.edit().createNewItemID().writeID (state, nullptr);

        auto copy = track.insertClipWithState (state);

        if (copy == nullptr)
            fail ("Couldn't copy the clip");

        copy->setStart (start, false, true);
        keepChances (*copy);
        return *copy;
    }

    void duplicateClip (Song& song, const juce::var& a)
    {
        auto& clip = findClip (song, a);
        makeRoom (insertCopy (song, clip.state, *dynamic_cast<te::AudioTrack*> (clip.getTrack()), clip.getPosition().getEnd()));
    }

    te::Clip& pasteOnly (Song& song, const juce::var& a)
    {
        return insertCopy (song, findClip (song, a).state, findTrack (song, a), timeAt (song.edit(), atLeast (a, "start", 0)));
    }

    void pasteClip (Song& song, const juce::var& a)
    {
        makeRoom (pasteOnly (song, a));
    }

    // Ctrl+C: keeps copies of the clips, in the order given, so pasting works even after they're deleted
    void copyClips (Song& song, const juce::var& a)
    {
        std::vector<juce::ValueTree> states;

        for (auto& item : list (a, "clips"))
            states.push_back (findClip (song, item).state.createCopy());

        song.clipboard() = std::move (states);
    }

    // Ctrl+V: "clips" has a track and start for each copied clip, in the order they were copied
    void pasteCopied (Song& song, const juce::var& a)
    {
        const auto& places = list (a, "clips");
        auto& copied = song.clipboard();

        if (places.size() != (int) copied.size())
            fail ("Copy some clips first");

        std::vector<std::pair<te::AudioTrack*, te::TimePosition>> targets;     // all checked before any is added

        for (int i = 0; i < places.size(); ++i)
        {
            auto& track = findTrack (song, places[i]);

            if (copied[(size_t) i].hasType (te::IDs::MIDICLIP) != playsNotes (track))
                fail ("Notes and audio can't share a track");

            targets.push_back ({ &track, timeAt (song.edit(), atLeast (places[i], "start", 0)) });
        }

        std::vector<te::Clip::Ptr> added;

        for (size_t i = 0; i < targets.size(); ++i)
            added.push_back (&insertCopy (song, copied[i], *targets[i].first, targets[i].second));

        makeRoom (added);
    }

    void splitClip (Song& song, const juce::var& a)
    {
        auto& clip = findClip (song, a);
        const auto beat = num (a, "beat");

        if (beat <= clip.getStartBeat().inBeats() || beat >= clip.getEndBeat().inBeats())
            fail ("Put the playhead inside the clip to split it");

        auto track = dynamic_cast<te::ClipTrack*> (clip.getTrack());

        if (track->splitClip (clip, timeAt (song.edit(), beat)) == nullptr)
            fail ("Couldn't split the clip");
    }

    void removeClip (Song& song, const juce::var& a)
    {
        findClip (song, a).removeFromParent();
    }

    // Several clips at once. "clips" is a list, each item holds what the one-clip command takes.
    // Everything is checked first so a bad item doesn't leave the others half done.
    void moveClips (Song& song, const juce::var& a)
    {
        for (auto& item : list (a, "clips"))
            checkFits (findClip (song, item), findTrack (song, item));

        std::vector<te::Clip::Ptr> moved;

        for (auto& item : list (a, "clips"))
            moved.push_back (&moveOnly (song, item));

        makeRoom (moved);
    }

    void pasteClips (Song& song, const juce::var& a)
    {
        for (auto& item : list (a, "clips"))
            checkFits (findClip (song, item), findTrack (song, item));

        std::vector<te::Clip::Ptr> added;

        for (auto& item : list (a, "clips"))
            added.push_back (&pasteOnly (song, item));

        makeRoom (added);
    }

    void removeClips (Song& song, const juce::var& a)
    {
        for (auto& item : list (a, "clips"))
            findClip (song, item);

        for (auto& item : list (a, "clips"))
            removeClip (song, item);
    }

    // Drag a clip's left edge: the end stays put and what's inside stays where it was.
    // Past the start of its notes a note clip slides them right to make room, and repeats
    // them into it unless told not to. An audio clip can't go past the start of its file.
    void trimClip (Song& song, const juce::var& a)
    {
        auto& clip = findClip (song, a);
        const auto position = clip.getPosition();
        const auto beat = atLeast (a, "start", 0);

        if (beat > clip.getEndBeat().inBeats() - shortest)
            fail ("The clip is too short to trim there");

        const auto start = timeAt (song.edit(), beat);
        auto offset = position.getOffset() + (start - position.getStart());

        if (offset < te::TimeDuration())
        {
            auto midi = dynamic_cast<te::MidiClip*> (&clip);

            if (midi == nullptr)
                fail ("There's nothing more of the sound to show on the left");

            if (clip.isLooping())
                fail ("This clip already loops, so there's no more to show on the left");

            const auto um = &song.edit().getUndoManager();
            const auto repeat = (bool) need (a, "repeat");
            const auto extra = clip.getStartBeat().inBeats() - beat - clip.getOffsetInBeats().inBeats();
            const auto period = clip.getLengthInBeats().inBeats() + clip.getOffsetInBeats().inBeats();
            const auto before = notesOf (*midi);
            auto all = midi->getSequence().getNotes();      // look them all up first, editing re-sorts

            for (auto note : all)
                note->setStartAndLength (note->getStartBeat() + te::BeatDuration::fromBeats (extra), note->getLengthBeats(), um);

            for (auto& n : before)
                for (auto at = n.start + extra - period; repeat && n.start < period && at > -1e-6; at -= period)
                    addCopy (*midi, n, std::max (0.0, at), n.length, um);

            offset = te::TimeDuration();
        }

        clip.setPosition ({ { start, position.getEnd() }, offset });
        makeRoom (clip);
    }

    void setClip (Song& song, const juce::var& a)
    {
        auto& clip = findClip (song, a);

        if (a.hasProperty ("name"))
        {
            clip.setName (a["name"].toString());
            clip.state.setProperty (nameSetId, true, &song.edit().getUndoManager());
        }

        if (a.hasProperty ("fadeIn") || a.hasProperty ("fadeOut") || a.hasProperty ("reversed"))
        {
            auto audio = dynamic_cast<te::WaveAudioClip*> (&clip);

            if (audio == nullptr)
                fail ("Only sound clips have fades and reverse");

            const auto start = clip.getStartBeat().inBeats(), end = clip.getEndBeat().inBeats();

            // in beats from each end, the tempo can change inside the clip
            if (a.hasProperty ("fadeIn"))  audio->setFadeIn (timeRange (song.edit(), start, atLeast (a, "fadeIn", 0)).getLength());
            if (a.hasProperty ("fadeOut")) audio->setFadeOut (timeAt (song.edit(), end) - timeAt (song.edit(), std::max (0.0, end - atLeast (a, "fadeOut", 0))));
            if (a.hasProperty ("reversed")) audio->setIsReversed ((bool) a["reversed"]);
        }
    }

    // Sound clips only. pitch is in semitones and keeps the speed, followTempo stretches the sound to the
    // song's tempo (and keeps following if it changes) without changing the pitch.
    void stretchClip (Song& song, const juce::var& a)
    {
        auto audio = dynamic_cast<te::WaveAudioClip*> (&findClip (song, a));

        if (audio == nullptr)
            fail ("Only sound clips can be stretched");

        if (a.hasProperty ("pitch"))
        {
            const auto semitones = num (a, "pitch");

            if (semitones < -24 || semitones > 24)
                fail ("Pitch goes from -24 to +24 semitones");

            audio->setPitchChange ((float) semitones);
        }

        if (a.hasProperty ("followTempo") && (bool) a["followTempo"] != audio->getAutoTempo())
        {
            if (! audio->getAutoTempo() && ! audio->performTempoDetect())
                fail ("Couldn't find the tempo of this sound");

            const auto songTempo = song.edit().tempoSequence.getBpmAt (audio->getPosition().getStart());
            const auto soundTempo = audio->getLoopInfo().getBpm (audio->getAudioFile().getInfo());
            const auto seconds = audio->getPosition().getLength().inSeconds();
            const auto follow = (bool) a["followTempo"];

            audio->setAutoTempo (follow);
            audio->setLength (te::TimeDuration::fromSeconds (follow ? seconds * soundTempo / songTempo
                                                                    : seconds * songTempo / soundTempo), true);
            makeRoom (*audio);      // a longer clip can't hide the next one
        }
    }

    // Blends a sound clip into the one right before it: the earlier one is stretched under the start
    // of this one (as far as its file goes), then both fade across the overlap.
    void crossfadeClip (Song& song, const juce::var& a)
    {
        auto& clip = findClip (song, a);
        auto next = dynamic_cast<te::WaveAudioClip*> (&clip);

        if (next == nullptr)
            fail ("Only sound clips can crossfade");

        te::WaveAudioClip* before = nullptr;

        for (auto other : dynamic_cast<te::ClipTrack&> (*clip.getTrack()).getClips())
            if (auto wave = dynamic_cast<te::WaveAudioClip*> (other); wave != nullptr && wave != next
                && wave->getPosition().getEnd() <= clip.getPosition().getEnd()
                && wave->getPosition().getEnd() >= clip.getPosition().getStart() - te::TimeDuration::fromSeconds (0.001)
                && (before == nullptr || wave->getPosition().getStart() > before->getPosition().getStart()))
                before = wave;

        if (before == nullptr)
            fail ("There's no sound clip right before this one to crossfade with");

        const auto length = timeRange (song.edit(), clip.getStartBeat().inBeats(), atLeast (a, "length", shortest)).getLength();
        const auto position = before->getPosition();
        const auto wanted = clip.getPosition().getStart() + length;

        if (wanted > position.getEnd())
        {
            if (wanted - position.getStart() + position.getOffset() > before->getMaximumLength())
                fail ("The earlier clip has no more of its sound left to blend with");

            before->setEnd (wanted, true);
        }

        before->setAutoCrossfade (true);
        next->setAutoCrossfade (true);
        next->updateAutoCrossfadesAsync (true);
    }

    // Glue note clips on one track into the first of them, gaps become empty space.
    // Each clip only brings the notes you can see in it.
    void joinClips (Song& song, const juce::var& a)
    {
        std::vector<te::MidiClip*> clips;

        for (auto& item : list (a, "clips"))
        {
            auto& midi = findMidiClip (song, item);

            if (midi.isLooping())
                fail ("Looping clips can't be joined");

            if (! clips.empty() && midi.getTrack() != clips.front()->getTrack())
                fail ("Only clips on the same track can be joined");

            if (std::find (clips.begin(), clips.end(), &midi) == clips.end())
                clips.push_back (&midi);
        }

        if (clips.size() < 2)
            fail ("Pick at least two clips to join");

        std::sort (clips.begin(), clips.end(),
                   [] (te::MidiClip* x, te::MidiClip* y) { return x->getStartBeat() < y->getStartBeat(); });

        auto& first = *clips.front();
        const auto um = &song.edit().getUndoManager();
        const auto origin = [] (te::MidiClip& c) { return c.getStartBeat().inBeats() - c.getOffsetInBeats().inBeats(); };
        const auto visibleEnd = [] (te::MidiClip& c) { return c.getOffsetInBeats().inBeats() + c.getLengthInBeats().inBeats(); };
        auto end = first.getEndBeat().inBeats();

        // hidden notes past its end would show up once it's longer
        auto all = first.getSequence().getNotes();      // look them all up first, editing re-sorts

        for (auto note : all)
            if (note->getStartBeat().inBeats() >= visibleEnd (first) - 1e-6)
                first.getSequence().removeNote (*note, um);

        for (size_t i = 1; i < clips.size(); ++i)
        {
            auto& other = *clips[i];
            const auto shift = origin (other) - origin (first);

            for (auto& n : notesOf (other))
                if (n.start >= other.getOffsetInBeats().inBeats() - 1e-6 && n.start < visibleEnd (other) - 1e-6)
                    addCopy (first, n, n.start + shift, n.length, um);

            end = std::max (end, other.getEndBeat().inBeats());
            other.removeFromParent();
        }

        first.setEnd (timeAt (song.edit(), end), true);
        makeRoom (first);
    }

    // ---- section markers (Verse, Chorus...), found by their place in the list ----
    juce::ValueTree findMarker (Song& song, const juce::var& a)
    {
        const auto marker = song.markers().getChild ((int) num (a, "marker"));

        if (! marker.isValid())
            fail ("That marker is gone");

        return marker;
    }

    void addMarker (Song& song, const juce::var& a)
    {
        juce::ValueTree marker ("MARKER");
        marker.setProperty ("beat", atLeast (a, "beat", 0), nullptr);
        marker.setProperty ("name", need (a, "name").toString(), nullptr);
        song.markers().appendChild (marker, &song.edit().getUndoManager());
    }

    void setMarker (Song& song, const juce::var& a)
    {
        auto marker = findMarker (song, a);
        const auto um = &song.edit().getUndoManager();

        if (a.hasProperty ("beat")) marker.setProperty ("beat", atLeast (a, "beat", 0), um);
        if (a.hasProperty ("name")) marker.setProperty ("name", a["name"].toString(), um);
    }

    void removeMarker (Song& song, const juce::var& a)
    {
        song.markers().removeChild (findMarker (song, a), &song.edit().getUndoManager());
    }

    // ---- notes (positions are beats inside the clip) ----
    struct NoteArgs
    {
        int pitch, velocity;
        te::BeatPosition start;
        te::BeatDuration length;
        int chance;     // percent
    };

    NoteArgs readNote (const juce::var& a)
    {
        return { juce::jlimit (0, 127, (int) num (a, "pitch")),
                 juce::jlimit (1, 127, (int) num (a, "velocity")),
                 te::BeatPosition::fromBeats (atLeast (a, "start", 0)),
                 // imported MIDI can have notes a tick long, they still have to be editable
                 te::BeatDuration::fromBeats (std::max (shortest, num (a, "length"))),
                 juce::jlimit (0, 100, (int) a.getProperty ("chance", 100)) };
    }

    te::MidiNote* noteAt (te::MidiClip& clip, int index)
    {
        const auto& notes = clip.getSequence().getNotes();

        if (index < 0 || index >= notes.size())
            fail ("That note is gone");

        return notes[index];
    }

    // The notes named in "indices", or every note when it's empty.
    // Look them all up before changing any, editing re-sorts the clip.
    midiTools::Notes chosen (te::MidiClip& clip, const juce::var& a)
    {
        midiTools::Notes notes;

        for (auto& index : list (a, "indices"))
            notes.add (noteAt (clip, (int) index));

        if (notes.isEmpty())
            notes = clip.getSequence().getNotes();

        return notes;
    }

    void insertNotes (te::MidiClip& clip, const juce::var& a, double shift, juce::UndoManager* um)
    {
        std::vector<NoteArgs> notes;    // read them all first so a bad one changes nothing

        for (auto& item : list (a, "notes"))
            notes.push_back (readNote (item));

        for (auto& n : notes)
            setChance (clip, *clip.getSequence().addNote (n.pitch, n.start + te::BeatDuration::fromBeats (shift),
                                                          n.length, n.velocity, 0, um), n.chance, um);
    }

    void addNotes (Song& song, const juce::var& a)
    {
        insertNotes (findMidiClip (song, a), a, 0, &song.edit().getUndoManager());
    }

    // Notes that were hummed. The pitch is a piano key with a fraction, start and length are in song beats.
    // They snap to the grid and, when asked, to the key, then go into a clip on the track that covers
    // them, or a new one if there isn't one.
    void addHummed (Song& song, const juce::var& a)
    {
        if (need (a, "track").toString().isEmpty())
            fail ("Pick a track to hum into first");

        auto& track = findTrack (song, a);

        if (! playsNotes (track))
            fail ("Audio tracks take sounds, not notes. Pick a track with an instrument");

        const auto grid = atLeast (a, "grid", shortest);
        const auto snap = (bool) need (a, "snapKey");

        struct Heard { int pitch; double start; double end; };
        std::vector<Heard> heard;

        for (auto& item : list (a, "notes"))
        {
            const auto start = std::round (num (item, "start") / grid) * grid;
            const auto end = std::round ((num (item, "start") + num (item, "length")) / grid) * grid;
            const auto pitch = num (item, "pitch");
            heard.push_back ({ snap ? nearestKeyNote (pitch, (int) num (a, "root"), (bool) need (a, "minor"))
                                    : (int) std::lround (pitch),
                               std::max (0.0, start), std::max (start + grid, end) });
        }

        if (heard.empty())
            fail ("No notes were heard");

        double first = heard.front().start, last = heard.front().end;

        for (auto& h : heard)
        {
            first = std::min (first, h.start);
            last = std::max (last, h.end);
        }

        auto& edit = song.edit();
        te::MidiClip* clip = nullptr;

        for (auto other : track.getClips())
            if (auto midi = dynamic_cast<te::MidiClip*> (other))
                if (midi->getStartBeat().inBeats() <= first
                      && midi->getStartBeat().inBeats() + midi->getLengthInBeats().inBeats() >= last)
                    clip = midi;

        if (clip == nullptr)
        {
            const auto bar = (double) edit.tempoSequence.getTimeSig (0)->numerator.get();
            const auto start = std::floor (first / bar) * bar;
            clip = track.insertMIDIClip (track.getName(), timeRange (edit, start, std::ceil (last / bar) * bar - start), nullptr).get();

            if (clip == nullptr)
                fail ("Couldn't add a clip");

            makeRoom (*clip);
        }

        const auto shift = clip->getOffsetInBeats().inBeats() - clip->getStartBeat().inBeats();

        for (auto& h : heard)
            clip->getSequence().addNote (h.pitch, te::BeatPosition::fromBeats (h.start + shift),
                                         te::BeatDuration::fromBeats (h.end - h.start), 100, 0, &edit.getUndoManager());
    }

    void setNotes (Song& song, const juce::var& a)
    {
        auto& clip = findMidiClip (song, a);
        std::vector<std::pair<te::MidiNote*, NoteArgs>> changes;

        for (auto& item : list (a, "notes"))
            changes.push_back ({ noteAt (clip, (int) num (item, "index")), readNote (item) });

        auto um = &song.edit().getUndoManager();

        for (auto& [note, n] : changes)
        {
            note->setNoteNumber (n.pitch, um);
            note->setStartAndLength (n.start, n.length, um);
            note->setVelocity (n.velocity, um);
            setChance (clip, *note, n.chance, um);
        }
    }

    void removeNotes (Song& song, const juce::var& a)
    {
        auto& clip = findMidiClip (song, a);

        if (list (a, "indices").isEmpty())
            return;

        for (auto note : chosen (clip, a))
            clip.getSequence().removeNote (*note, &song.edit().getUndoManager());
    }

    void quantize (Song& song, const juce::var& a)
    {
        auto& clip = findMidiClip (song, a);
        midiTools::quantize (chosen (clip, a), atLeast (a, "grid", shortest), &song.edit().getUndoManager());
    }

    void humanize (Song& song, const juce::var& a)
    {
        auto& clip = findMidiClip (song, a);
        midiTools::humanize (chosen (clip, a), juce::Random::getSystemRandom(), &song.edit().getUndoManager());
    }

    void strum (Song& song, const juce::var& a)
    {
        auto& clip = findMidiClip (song, a);
        midiTools::strum (chosen (clip, a), (bool) need (a, "down"), &song.edit().getUndoManager());
    }

    void glue (Song& song, const juce::var& a)
    {
        auto& clip = findMidiClip (song, a);
        midiTools::glue (clip.getSequence(), chosen (clip, a), &song.edit().getUndoManager());
    }

    void snapToKey (Song& song, const juce::var& a)
    {
        auto& clip = findMidiClip (song, a);
        midiTools::snapToKey (chosen (clip, a), (int) num (a, "root"), (bool) need (a, "minor"),
                              &song.edit().getUndoManager());
    }

    void arpeggiate (Song& song, const juce::var& a)
    {
        auto& clip = findMidiClip (song, a);
        midiTools::arpeggiate (clip.getSequence(), chosen (clip, a), atLeast (a, "rate", shortest),
                               need (a, "pattern").toString(), &song.edit().getUndoManager());
    }

    // Writes a chord (or a rhythm of it) at a spot on a track, growing or making
    // a clip so there's somewhere to put it.
    void addChord (Song& song, const juce::var& a)
    {
        auto& edit = song.edit();
        auto& track = findTrack (song, a);
        const auto start = atLeast (a, "start", 0);
        const auto end = start + atLeast (a, "length", shortest);
        constexpr double slack = 0.001;

        te::MidiClip* target = nullptr;

        for (auto clip : track.getClips())
        {
            const auto from = clip->getStartBeat().inBeats();
            const auto to = clip->getEndBeat().inBeats();
            const bool covers = from <= start + slack && start < to - slack;
            const bool leadsIn = std::abs (to - start) < slack && ! clip->isLooping();

            if (covers || (leadsIn && target == nullptr))
                target = dynamic_cast<te::MidiClip*> (clip);
        }

        if (target != nullptr && target->isLooping())
            fail ("There's a looped clip there, move the playhead past it");

        const auto freeFrom = target != nullptr ? target->getEndBeat().inBeats() : start;

        for (auto clip : track.getClips())
            if (clip != target && clip->getStartBeat().inBeats() < end - slack
                && clip->getEndBeat().inBeats() > freeFrom + slack)
                fail ("There's already a clip in the way");

        if (target == nullptr)
        {
            target = track.insertMIDIClip (track.getName(), timeRange (edit, start, end - start), nullptr).get();

            if (target == nullptr)
                fail ("Couldn't add a clip");
        }
        else if (target->getEndBeat().inBeats() < end)
        {
            target->setEnd (timeAt (edit, end), true);
        }

        const auto shift = start - target->getStartBeat().inBeats() + target->getOffsetInBeats().inBeats();
        insertNotes (*target, a, shift, &edit.getUndoManager());
    }

    // ---- tempo and time signature changes. The first of each is the song's own (setSong). ----
    // They're found by the beat they start on.

    // The loop, every clip and the notes inside them stay on the same beats while the tempo changes
    // under them, the same as when the song's own tempo changes. Sound clips that don't follow the
    // tempo keep their length in seconds, so none of the sound gets cut off.
    void keepBeats (te::Edit& edit, const std::function<void()>& change)
    {
        te::EditTimecodeRemapperSnapshot before;
        before.savePreChangeState (edit);
        change();
        before.remapEdit (edit);
    }

    bool sameBeat (double x, double y) { return std::abs (x - y) < 0.001; }

    int tempoIndex (Song& song, double beat)
    {
        auto& sequence = song.edit().tempoSequence;

        for (int i = 0; i < sequence.getNumTempos(); ++i)
            if (sameBeat (sequence.getTempo (i)->getStartBeat().inBeats(), beat))
                return i;

        fail ("There's no tempo change there");
        return -1;
    }

    int signatureIndex (Song& song, double beat)
    {
        auto& sequence = song.edit().tempoSequence;

        for (int i = 0; i < sequence.getNumTimeSigs(); ++i)
            if (sameBeat (sequence.getTimeSig (i)->getStartBeat().inBeats(), beat))
                return i;

        fail ("There's no time signature change there");
        return -1;
    }

    bool hasTempoAt (Song& song, double beat)
    {
        auto& sequence = song.edit().tempoSequence;

        for (int i = 0; i < sequence.getNumTempos(); ++i)
            if (sameBeat (sequence.getTempo (i)->getStartBeat().inBeats(), beat))
                return true;

        return false;
    }

    // a new time signature has to start where a bar starts, counting bars in the signature before it
    bool startsBar (Song& song, double beat)
    {
        auto& sequence = song.edit().tempoSequence;

        for (int i = sequence.getNumTimeSigs() - 1; i >= 0; --i)
        {
            auto* sig = sequence.getTimeSig (i);
            const double start = sig->getStartBeat().inBeats();

            if (beat < start - 0.001)
                continue;

            const double bars = (beat - start) / sig->numerator.get();
            return std::abs (bars - std::round (bars)) < 0.001;
        }

        return false;
    }

    void addTempoChange (Song& song, const juce::var& a)
    {
        const auto beat = num (a, "beat");

        if (beat <= 0 || hasTempoAt (song, beat))
            fail ("There's already a tempo change there");

        auto& edit = song.edit();
        keepBeats (edit, [&] { edit.tempoSequence.insertTempo (te::BeatPosition::fromBeats (beat),
                                                              juce::jlimit (20.0, 300.0, num (a, "bpm")), 1.0f); });
    }

    // "bpm" changes its tempo, "to" moves it to another beat, "ramp" slides to the next one instead of
    // jumping there. The song's own tempo stays at the start.
    void setTempoChange (Song& song, const juce::var& a)
    {
        auto& edit = song.edit();
        const auto beat = num (a, "beat");
        const int index = tempoIndex (song, beat);

        keepBeats (edit, [&]
        {
            if (a.hasProperty ("bpm"))
                edit.tempoSequence.getTempo (index)->setBpm (juce::jlimit (20.0, 300.0, num (a, "bpm")));

            if (a.hasProperty ("to") && ! sameBeat (num (a, "to"), beat))
            {
                if (index == 0 || num (a, "to") <= 0 || hasTempoAt (song, num (a, "to")))
                    fail ("That tempo can't go there");

                edit.tempoSequence.moveTempoStart (index, te::BeatDuration::fromBeats (num (a, "to") - beat), false);
            }

            if (a.hasProperty ("ramp"))     // the engine's curve: 0 is a straight slide, 1 is a jump
                edit.tempoSequence.getTempo (index)->setCurve ((bool) a["ramp"] ? 0.0f : 1.0f);
        });
    }

    void removeTempoChange (Song& song, const juce::var& a)
    {
        const int index = tempoIndex (song, num (a, "beat"));

        if (index == 0)
            fail ("The song's own tempo can't be removed");

        keepBeats (song.edit(), [&] { song.edit().tempoSequence.removeTempo (index, false); });
    }

    void addTimeSignature (Song& song, const juce::var& a)
    {
        const auto beat = num (a, "beat");

        if (beat <= 0 || ! startsBar (song, beat))
            fail ("A time signature has to start at the beginning of a bar");

        for (int i = 0; i < song.edit().tempoSequence.getNumTimeSigs(); ++i)
            if (sameBeat (song.edit().tempoSequence.getTimeSig (i)->getStartBeat().inBeats(), beat))
                fail ("There's already a time signature change there");

        auto sig = song.edit().tempoSequence.insertTimeSig (te::BeatPosition::fromBeats (beat));
        sig->numerator = juce::jlimit (1, 16, (int) num (a, "numerator"));
    }

    void setTimeSignature (Song& song, const juce::var& a)
    {
        song.edit().tempoSequence.getTimeSig (signatureIndex (song, num (a, "beat")))->numerator
            = juce::jlimit (1, 16, (int) num (a, "numerator"));
    }

    void removeTimeSignature (Song& song, const juce::var& a)
    {
        const int index = signatureIndex (song, num (a, "beat"));

        if (index == 0)
            fail ("The song's own time signature can't be removed");

        song.edit().tempoSequence.removeTimeSig (index);
    }

    // ---- whole song ----
    void setSong (Song& song, const juce::var& a)
    {
        auto& edit = song.edit();
        auto& transport = edit.getTransport();

        if (a.hasProperty ("bpm"))
        {
            // keep the loop region on the same bars
            const auto loop = edit.tempoSequence.toBeats (transport.getLoopRange());
            edit.tempoSequence.getTempo (0)->setBpm (juce::jlimit (20.0, 300.0, num (a, "bpm")));
            transport.setLoopRange (edit.tempoSequence.toTime (loop));
        }

        if (a.hasProperty ("beatsPerBar"))
            edit.tempoSequence.getTimeSig (0)->numerator = juce::jlimit (1, 16, (int) num (a, "beatsPerBar"));

        if (a.hasProperty ("masterVolume"))
            edit.getMasterVolumePlugin()->setVolumeDb ((float) num (a, "masterVolume"));

        if (a.hasProperty ("metronome"))
            edit.clickTrackEnabled = (bool) a["metronome"];

        if (a.hasProperty ("countIn"))
            song.setCountIn ((int) num (a, "countIn"));

        if (a.hasProperty ("loopStart"))
            transport.setLoopRange (timeRange (edit, atLeast (a, "loopStart", 0),
                                               num (a, "loopEnd") - num (a, "loopStart")));

        if (a.hasProperty ("loopOn"))
            transport.looping = (bool) a["loopOn"];
    }

    // ---- undo and transport ----
    void stepHistory (te::Edit& edit, bool forward)
    {
        std::vector<std::pair<te::Plugin::Ptr, juce::String>> stored;     // each VST3's settings before the step

        for (auto plugin : te::getAllPlugins (edit, false))
            if (dynamic_cast<te::ExternalPlugin*> (plugin))
                stored.push_back ({ plugin, plugin->state[te::IDs::state].toString() });

        if (forward)
            edit.getUndoManager().redo();
        else
            edit.getUndoManager().undo();

        // a VST3 doesn't watch the song, so hand it back settings the step changed
        for (auto& [plugin, before] : stored)
            if (plugin->state[te::IDs::state].toString() != before)
                plugin->restorePluginStateFromValueTree (plugin->state);

        // a fader doesn't always follow its stored value back, after a recorded ride for one
        for (auto plugin : te::getAllPlugins (edit, true))
            if (dynamic_cast<te::VolumeAndPanPlugin*> (plugin))
                for (auto p : plugin->getAutomatableParameters())
                    p->updateFromAttachedValue();

        applyAllSettings (edit);
        edit.restartPlayback();     // so an effect moved back or forth is heard in its new spot
    }

    void undo (Song& song, const juce::var&)    { stepHistory (song.edit(), false); }
    void redo (Song& song, const juce::var&)    { stepHistory (song.edit(), true); }
    void play (Song& song, const juce::var&)    { song.edit().getTransport().play (false); }
    void stop (Song& song, const juce::var&)    { song.edit().getTransport().stop (false, false); }

    void seek (Song& song, const juce::var& a)
    {
        song.edit().getTransport().setPosition (timeAt (song.edit(), atLeast (a, "beat", 0)));
    }

    void preview (Song& song, const juce::var& a)
    {
        std::vector<PreviewNote> notes;

        for (auto& item : list (a, "notes"))
        {
            const auto n = readNote (item);
            notes.push_back ({ n.pitch, n.start.inBeats(), n.length.inBeats(), n.velocity });
        }

        song.preview (findTrack (song, a), notes);
    }

    enum class Kind { edit, history, transport };

    struct Command
    {
        void (*run) (Song&, const juce::var&);
        Kind kind = Kind::edit;
    };

    const std::map<juce::String, Command> commands
    {
        { "addTrack", { addTrack } },       { "removeTrack", { removeTrack } },   { "setTrack", { setTrack } },
        { "setSend", { setSend } },         { "setSound", { setSound } },
        { "saveSynth", { saveSynthAs } },
        { "moveTrack", { moveTrack } },     { "duplicateTrack", { duplicateTrack } },
        { "addFolder", { addFolder } },     { "setFolder", { setFolder } },       { "removeFolder", { removeFolder } },
        { "moveFolder", { moveFolder } },
        { "addTempo", { addTempoChange } }, { "setTempo", { setTempoChange } }, { "removeTempo", { removeTempoChange } },
        { "addTimeSig", { addTimeSignature } }, { "setTimeSig", { setTimeSignature } }, { "removeTimeSig", { removeTimeSignature } },
        { "putInFolder", { putInFolder } },
        { "addAudioTrack", { addAudioTrack } },                                   { "importAudio", { importAudio } },
        { "addLoop", { addLoop } },
        { "previewLoop", { previewLoopCommand, Kind::transport } },  { "stopLoopPreview", { stopLoopPreviewCommand, Kind::transport } },
        { "record", { record } },                                                 { "stopRecording", { stopRecording } },
        { "addEffect", { addTrackEffect } }, { "addEffectPreset", { addEffectPreset } }, { "removeEffect", { removeEffect } }, { "setEffect", { setEffect } },
        { "moveEffect", { moveTrackEffect } },  { "vocalChain", { vocalChain } },  { "freezeTrack", { freezeTrack } },
        { "openPlugin", { openPlugin } },   { "keepPlugin", { keepPlugin } },   { "setAutomation", { setAutomation } },
        { "enableAutomation", { enableAutomation } },
        { "rideAutomation", { rideAutomation, Kind::transport } },  { "recordAutomation", { recordAutomation, Kind::history } },
        { "addClip", { addClip } },         { "moveClip", { moveClip } },         { "resizeClip", { resizeClip } },
        { "duplicateClip", { duplicateClip } }, { "pasteClip", { pasteClip } },   { "splitClip", { splitClip } },
        { "removeClip", { removeClip } },   { "moveClips", { moveClips } },       { "pasteClips", { pasteClips } },
        { "removeClips", { removeClips } }, { "trimClip", { trimClip } },         { "setClip", { setClip } },      { "setTake", { setTake } },       { "stretchClip", { stretchClip } }, { "crossfadeClip", { crossfadeClip } },
        { "copyClips", { copyClips, Kind::transport } },                          { "pasteCopied", { pasteCopied } },
        { "joinClips", { joinClips } },
        { "addMarker", { addMarker } },     { "setMarker", { setMarker } },       { "removeMarker", { removeMarker } },
        { "addNotes", { addNotes } },       { "addHummed", { addHummed } },       { "setNotes", { setNotes } },
        { "removeNotes", { removeNotes } }, { "quantize", { quantize } },         { "humanize", { humanize } },
        { "strum", { strum } },             { "glue", { glue } },                 { "snapToKey", { snapToKey } },
        { "arpeggiate", { arpeggiate } },   { "addChord", { addChord } },         { "setSong", { setSong } },
        { "undo", { undo, Kind::history } },    { "redo", { redo, Kind::history } },
        { "play", { play, Kind::transport } },  { "stop", { stop, Kind::transport } },
        { "seek", { seek, Kind::transport } },  { "preview", { preview, Kind::transport } },
    };
}

bool changesSong (const juce::String& name)
{
    const auto found = commands.find (name);
    return found == commands.end() || found->second.kind != Kind::transport;
}

void runCommand (Song& song, const juce::String& name, const juce::var& args)
{
    // several edits that undo as one, like a tool run on every picked clip: { commands: [{ command, args }] }
    if (name == "batch")
    {
        auto list = need (args, "commands").getArray();

        if (list == nullptr)
            fail ("commands has to be a list");

        song.edit().getUndoManager().beginNewTransaction();

        for (auto& item : *list)
        {
            const auto inner = commands.find (item["command"].toString());

            if (inner == commands.end() || inner->second.kind != Kind::edit)
                fail ("Can't batch " + item["command"].toString());

            inner->second.run (song, item["args"]);
        }

        song.markChanged();
        return;
    }

    const auto found = commands.find (name);

    if (found == commands.end())
        fail ("Unknown command " + name);

    const auto& command = found->second;

    if (command.kind == Kind::edit)
        song.edit().getUndoManager().beginNewTransaction();

    command.run (song, args);

    if (command.kind != Kind::transport)
        song.markChanged();
}
}
