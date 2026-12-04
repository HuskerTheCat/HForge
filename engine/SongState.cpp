#include "SongState.h"
#include "Fx.h"
#include "AudioPeaks.h"
#include "Automation.h"
#include "Effects.h"
#include "Instruments.h"
#include "Plugins.h"
#include "Loops.h"
#include "Sends.h"
#include "Samples.h"
#include "SoundFontPlugin.h"
#include "SynthPlugin.h"
#include "Synths.h"

namespace hforge
{
namespace
{
    using Fields = std::initializer_list<std::pair<const char*, juce::var>>;

    juce::var object (Fields fields)
    {
        auto o = new juce::DynamicObject();

        for (auto& [key, value] : fields)
            o->setProperty (key, value);

        return o;
    }

    juce::var clipState (te::MidiClip& clip)
    {
        juce::Array<juce::var> notes;

        for (auto note : clip.getSequence().getNotes())
            notes.add (object ({ { "pitch", note->getNoteNumber() },
                                 { "start", note->getStartBeat().inBeats() },
                                 { "length", note->getLengthBeats().inBeats() },
                                 { "velocity", note->getVelocity() },
                                 { "chance", note->state.getProperty (chanceId, 100) } }));

        return object ({ { "id", clip.itemID.toString() },
                         { "name", clip.getName() },
                         { "start", clip.getStartBeat().inBeats() },
                         { "length", clip.getLengthInBeats().inBeats() },
                         { "offset", clip.getOffsetInBeats().inBeats() },
                         { "loop", clip.isLooping() ? clip.getLoopLengthBeats().inBeats() : 0.0 },
                         { "notes", notes } });
    }

    // A sound file's clip. The waveform covers the whole file, from and to say which part the clip plays (0 to 1).
    juce::var audioClipState (te::WaveAudioClip& clip)
    {
        const auto position = clip.getPosition();
        // how long the whole file plays for, stretched when it follows the tempo.
        // A missing file has no length, dividing by it would put NaN in the state the screen reads
        const auto fileLength = std::max (clip.getMaximumLength().inSeconds(), 1e-9);
        juce::Array<juce::var> peaks;
        juce::String error;

        try
        {
            for (auto level : peaksOf (clip.edit.engine, clip.getOriginalFile()))
                peaks.add (level);
        }
        catch (const std::exception& e)
        {
            error = e.what();
        }

        return object ({ { "id", clip.itemID.toString() },
                         { "name", clip.getName() },
                         { "start", clip.getStartBeat().inBeats() },
                         { "length", clip.getLengthInBeats().inBeats() },
                         { "offset", clip.edit.tempoSequence.toBeats (te::TimePosition::fromSeconds (position.getOffset().inSeconds())).inBeats() },
                         { "loop", 0.0 },
                         { "notes", juce::Array<juce::var>() },
                         { "audio", object ({ { "peaks", peaks },
                                              { "pitch", (double) clip.getPitchChange() },
                                              { "followTempo", clip.getAutoTempo() },
                                              { "fadeIn", clip.edit.tempoSequence.toBeats (position.getStart() + clip.getFadeIn()).inBeats() - clip.edit.tempoSequence.toBeats (position.getStart()).inBeats() },
                                              { "fadeOut", clip.edit.tempoSequence.toBeats (position.getEnd()).inBeats() - clip.edit.tempoSequence.toBeats (position.getEnd() - clip.getFadeOut()).inBeats() },
                                              { "reversed", clip.getIsReversed() },
                                              { "takes", numTakes (clip) },      // more than one when it was recorded over
                                              { "take", currentTake (clip) },
                                              { "from", position.getOffset().inSeconds() / fileLength },
                                              { "to", (position.getOffset() + position.getLength()).inSeconds() / fileLength },
                                              { "error", error } }) } });
    }

    // empty when it loaded fine
    juce::String loadError (te::Plugin* plugin)
    {
        auto external = dynamic_cast<te::ExternalPlugin*> (plugin);
        return external != nullptr && external->getAudioPluginInstance() == nullptr
                   ? "Couldn't load " + external->getName() : juce::String();
    }

    juce::var effectState (te::Plugin& plugin)
    {
        juce::Array<juce::var> settings;
        auto type = effectTypeOf (plugin);

        if (type != nullptr)
            for (auto& s : type->settings)
                settings.add (object ({ { "id", s.id.toString() },
                                        { "name", s.name },
                                        { "min", s.min },
                                        { "max", s.max },
                                        { "value", (float) plugin.state.getProperty (s.id, s.start) },
                                        { "format", s.format } }));

        return object ({ { "id", plugin.itemID.toString() },
                         { "name", effectName (plugin) },
                         { "enabled", plugin.isEnabled() },
                         { "isPlugin", type == nullptr },
                         { "canSidechain", canSidechain (plugin) },
                         { "sidechain", sidechainOf (plugin) },
                         { "error", loadError (&plugin) },
                         { "settings", settings } });
    }

    // every knob that can be automated, and the lines drawn for them
    void automationState (const std::vector<Knob>& found, juce::Array<juce::var>& all, juce::Array<juce::var>& lines)
    {
        for (auto& knob : found)
        {
            auto& p = *knob.parameter;
            all.add (object ({ { "key", knob.key },
                               { "name", knob.name },
                               { "value", p.valueRange.convertTo0to1 (p.getCurrentBaseValue()) } }));

            juce::Array<juce::var> drawn;

            for (auto& point : points (p))
                drawn.add (object ({ { "beat", point.beat },
                                     { "value", point.value },
                                     { "curve", point.curve },
                                     { "label", p.valueToString (p.valueRange.convertFrom0to1 (point.value)) } }));

            if (! drawn.isEmpty())
                lines.add (object ({ { "key", knob.key }, { "enabled", isLineEnabled (p) }, { "points", drawn } }));
        }
    }

    juce::var trackState (te::AudioTrack& track)
    {
        juce::Array<juce::var> clips;

        auto inOrder = track.getClips();    // tracktion keeps them in creation order
        std::sort (inOrder.begin(), inOrder.end(),
                   [] (te::Clip* a, te::Clip* b) { return a->getStartBeat() < b->getStartBeat(); });

        for (auto clip : inOrder)
            if (auto midi = dynamic_cast<te::MidiClip*> (clip))
                clips.add (clipState (*midi));
            else if (auto wave = dynamic_cast<te::WaveAudioClip*> (clip))
                clips.add (audioClipState (*wave));

        juce::Array<juce::var> effects, all, lines;

        for (auto plugin : track.pluginList)
            if (isEffect (*plugin))
                effects.add (effectState (*plugin));

        automationState (knobs (track), all, lines);

        auto mixer = track.getVolumePlugin();
        auto synth = instrumentPlugin (track);
        auto external = dynamic_cast<te::ExternalPlugin*> (synth);

        juce::var sound;    // the knobs, only there when the instrument has them
        if (auto font = dynamic_cast<SoundFontPlugin*> (synth))
            sound = object ({ { "attack", font->attack() }, { "release", font->release() },
                              { "brightness", font->brightness() } });
        else if (auto basic = dynamic_cast<SynthPlugin*> (synth))
            sound = basic->knobs();


        juce::Array<juce::var> sends;      // how much goes to each bus
        for (int bus = 0; bus < sendBusCount; ++bus)
            sends.add (sendAmount (track, bus));

        return object ({ { "id", track.itemID.toString() },
                         { "name", track.getName() },
                         { "color", "#" + trackColour (track).toDisplayString (false).toLowerCase() },
                         { "folder", track.getParentFolderTrack() != nullptr ? track.getParentFolderTrack()->itemID.toString() : juce::String() },
                         { "audio", synth == nullptr },
                         { "instrument", synth != nullptr ? instrumentOf (*synth) : juce::String() },
                         { "plugin", external != nullptr ? external->itemID.toString() : juce::String() },
                         { "sound", sound },
                         { "error", loadError (synth) },
                         { "mute", track.isMuted (false) },
                         { "solo", track.isSolo (false) },
                         { "frozen", track.isFrozen (te::Track::anyFreeze) },
                         { "volume", mixer->getVolumeDb() },
                         { "pan", mixer->getPan() },
                         { "effects", effects },
                         { "knobs", all },
                         { "sends", sends },
                         { "isReturn", isReturn (track) },
                         { "automation", lines },
                         { "clips", clips } });
    }
}

juce::Colour trackColour (te::AudioTrack& track)
{
    static const juce::uint32 palette[] { 0xffff8a1f, 0xff9b6bf2, 0xffd6458a, 0xff9fd35c,
                                          0xff4fc4ae, 0xff5aa0f0, 0xffe6c34a, 0xffef6a5c };

    if (! track.getColour().isTransparent())
        return track.getColour();

    return juce::Colour (palette[te::getAudioTracks (track.edit).indexOf (&track) % 8]);
}

juce::var songState (const Song& song)
{
    auto& edit = song.edit();
    juce::Array<juce::var> tracks, sounds, effects;

    for (auto& t : effectTypes())
        effects.add (object ({ { "type", t.type }, { "name", t.name }, { "group", t.group } }));

    for (auto& d : knownPlugins (edit.engine, false))
        effects.add (object ({ { "type", pluginId (d) }, { "name", d.name }, { "group", "VST3 plugins" } }));

    for (auto track : te::getAudioTracks (edit))
        tracks.add (trackState (*track));

    juce::Array<juce::var> masterEffects;

    for (auto plugin : edit.getMasterPluginList())
        if (isEffect (*plugin))
            masterEffects.add (effectState (*plugin));

    for (auto& i : instruments())
        sounds.add (object ({ { "id", i.id }, { "name", i.name }, { "font", i.font },
                              { "bank", i.bank }, { "number", i.number } }));

    sounds.add (object ({ { "id", synthId }, { "name", "Basic synth" }, { "font", "Built-in" },
                          { "bank", 0 }, { "number", -1 } }));

    for (auto& s : savedSynths())
        sounds.add (object ({ { "id", s.id }, { "name", s.name }, { "font", "Synths" },
                              { "bank", 0 }, { "number", -1 } }));

    for (auto& s : samples())
        sounds.add (object ({ { "id", s.id }, { "name", s.name }, { "font", "Samples" },
                              { "bank", s.kit ? 128 : 0 }, { "number", -1 } }));

    for (auto& d : knownPlugins (edit.engine, true))
        sounds.add (object ({ { "id", pluginId (d) }, { "name", d.name }, { "font", "VST3" },
                              { "bank", -1 }, { "number", -1 } }));

    // "at" is how many tracks come before the folder, its own tracks follow it
    juce::Array<juce::var> loopList;

    for (auto& l : loops())
        loopList.add (object ({ { "id", l.id }, { "name", l.name }, { "group", l.group }, { "bpm", l.bpm } }));

    juce::Array<juce::var> folders;
    int at = 0;

    for (auto track : te::getAllTracks (edit))
        if (auto folder = dynamic_cast<te::FolderTrack*> (track))
            folders.add (object ({ { "id", folder->itemID.toString() }, { "name", folder->getName() },
                                   { "mute", folder->isMuted (false) }, { "solo", folder->isSolo (false) },
                                   { "at", at } }));
        else if (dynamic_cast<te::AudioTrack*> (track) != nullptr)
            ++at;

    juce::Array<juce::var> markers;

    for (auto marker : song.markers())
        markers.add (object ({ { "beat", marker["beat"] }, { "name", marker["name"] } }));

    const auto loop = edit.tempoSequence.toBeats (edit.getTransport().getLoopRange());

    juce::Array<juce::var> masterKnobList, masterLines;     // the song's volume can be drawn over time too
    automationState (masterKnobs (edit), masterKnobList, masterLines);

    // every tempo and time signature, the first of each is the song's starting one
    juce::Array<juce::var> tempos, signatures;
    auto& sequence = edit.tempoSequence;

    for (int i = 0; i < sequence.getNumTempos(); ++i)
        tempos.add (object ({ { "beat", sequence.getTempo (i)->getStartBeat().inBeats() },
                              { "bpm", sequence.getTempo (i)->getBpm() },
                              { "ramp", i + 1 < sequence.getNumTempos() && std::abs (sequence.getTempo (i)->getCurve()) < 1.0f } }));

    for (int i = 0; i < sequence.getNumTimeSigs(); ++i)
        signatures.add (object ({ { "beat", sequence.getTimeSig (i)->getStartBeat().inBeats() },
                                  { "numerator", sequence.getTimeSig (i)->numerator.get() } }));

    return object ({ { "name", song.name() },
                     { "unsaved", song.hasUnsavedChanges() },
                     { "saved", song.file() != juce::File() },     // has a file, so it can be renamed
                     { "loaded", song.timesLoaded() },             // the screen forgets what it picked when this changes
                     { "canUndo", edit.getUndoManager().canUndo() },
                     { "canRedo", edit.getUndoManager().canRedo() },
                     { "bpm", edit.tempoSequence.getTempo (0)->getBpm() },
                     { "beatsPerBar", edit.tempoSequence.getTimeSig (0)->numerator.get() },
                     { "masterVolume", edit.getMasterVolumePlugin()->getVolumeDb() },
                     { "metronome", edit.clickTrackEnabled.get() },
                     { "countIn", song.countIn() },
                     { "masterEffects", masterEffects },
                     { "masterAutomation", object ({ { "knobs", masterKnobList }, { "automation", masterLines } }) },
                     { "loopOn", edit.getTransport().looping.get() },
                     { "loopStart", loop.getStart().inBeats() },
                     { "loopEnd", loop.getEnd().inBeats() },
                     { "markers", markers },
                     { "folders", folders },
                     { "instruments", sounds },
                     { "instrumentError", instrumentProblems() + sampleProblems() },
                     { "loops", loopList },
                     { "tempos", tempos },
                     { "signatures", signatures },
                     { "effectTypes", effects },
                     { "tracks", tracks } });
}

namespace
{
    SynthPlugin* synthOnTrack (Song& song, const juce::String& trackId, te::AudioTrack*& found)
    {
        for (auto track : te::getAudioTracks (song.edit()))
            if (track->itemID.toString() == trackId)
            {
                found = track;
                return dynamic_cast<SynthPlugin*> (instrumentPlugin (*track));
            }

        return nullptr;
    }
}

juce::var synthState (Song& song, const juce::String& trackId)
{
    te::AudioTrack* track = nullptr;
    auto synth = synthOnTrack (song, trackId, track);

    if (synth == nullptr)
        return {};

    return object ({ { "track", trackId }, { "name", track->getName() }, { "instrument", synth->presetId() },
                     { "knobs", synth->knobs() }, { "ranges", SynthPlugin::ranges() } });
}

juce::var synthScope (Song& song, const juce::String& trackId)
{
    te::AudioTrack* track = nullptr;
    auto synth = synthOnTrack (song, trackId, track);
    return synth != nullptr ? synth->scope() : juce::var();
}

juce::var transportState (Song& song)
{
    auto& edit = song.edit();
    const auto time = edit.getTransport().getPosition();

    return object ({ { "playing", edit.getTransport().isPlaying() },
                     { "recording", song.recordingTrack() },
                     { "micLevel", song.micLevel() },
                     { "seconds", time.inSeconds() },
                     { "beat", edit.tempoSequence.toBeats (time).inBeats() },
                     { "levels", song.levels().take (edit) } });
}
}
