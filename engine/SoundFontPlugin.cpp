#include "SoundFontPlugin.h"
#include "Instruments.h"
#include <tsf.h>

namespace hforge
{
const char* SoundFontPlugin::xmlTypeName = "hforgeSoundFont";

namespace
{
    constexpr int chunk = 512;          // most samples rendered in one go
    constexpr float gainDb = -3.0f;
    const juce::Identifier instrumentProperty ("instrument");
}

SoundFontPlugin::SoundFontPlugin (te::PluginCreationInfo info) : te::Plugin (info)
{
    instrument.referTo (state, instrumentProperty, getUndoManager());
    scratch.resize (chunk * 2);
    midi.ensureSize (8192);
    loadPlayer();
}

SoundFontPlugin::~SoundFontPlugin()
{
    notifyListenersOfDeletion();

    if (player != nullptr)
        tsf_close (player);
}

void SoundFontPlugin::setInstrument (const juce::String& id)
{
    findInstrument (id);
    instrument.setValue (id, getUndoManager());
}

// a song can name a sound whose file has been removed, that track stays silent
// and shows up as missing on screen
void SoundFontPlugin::loadPlayer()
{
    tsf* next = nullptr;

    for (auto& i : instruments())
        if (i.id == instrument.get())
            next = createPlayer (i);

    if (next != nullptr)
        tsf_set_output (next, TSF_STEREO_UNWEAVED, (int) rate, gainDb);

    const juce::ScopedLock sl (lock);

    if (player != nullptr)
        tsf_close (player);

    player = next;
}

void SoundFontPlugin::valueTreePropertyChanged (juce::ValueTree& v, const juce::Identifier& id)
{
    if (v == state && id == instrumentProperty)
    {
        instrument.forceUpdateOfCachedValue();
        loadPlayer();
    }

    te::Plugin::valueTreePropertyChanged (v, id);
}

void SoundFontPlugin::restorePluginStateFromValueTree (const juce::ValueTree& v)
{
    te::copyPropertiesToCachedValues (v, instrument);
}

void SoundFontPlugin::initialise (const te::PluginInitialisationInfo& info)
{
    const juce::ScopedLock sl (lock);
    rate = info.sampleRate;

    if (player != nullptr)
        tsf_set_output (player, TSF_STEREO_UNWEAVED, (int) rate, gainDb);
}

void SoundFontPlugin::deinitialise() {}

void SoundFontPlugin::reset()
{
    const juce::ScopedLock sl (lock);

    if (player != nullptr)
        tsf_channel_sounds_off_all (player, 0);
}

void SoundFontPlugin::handle (const juce::MidiMessage& m)
{
    if (m.isNoteOn())               tsf_channel_note_on (player, 0, m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff())         tsf_channel_note_off (player, 0, m.getNoteNumber());
    else if (m.isAllNotesOff())     tsf_channel_note_off_all (player, 0);
    else if (m.isAllSoundOff())     tsf_channel_sounds_off_all (player, 0);
    else if (m.isPitchWheel())      tsf_channel_set_pitchwheel (player, 0, m.getPitchWheelValue());
    else if (m.isController())      tsf_channel_midi_control (player, 0, m.getControllerNumber(), m.getControllerValue());
}

void SoundFontPlugin::render (juce::AudioBuffer<float>& out, int start, int length)
{
    while (length > 0)
    {
        const int n = std::min (length, chunk);
        tsf_render_float (player, scratch.data(), n, 0);   // n left samples, then n right

        for (int channel = 0; channel < std::min (2, out.getNumChannels()); ++channel)
            out.addFrom (channel, start, scratch.data() + channel * n, n);

        start += n;
        length -= n;
    }
}

void SoundFontPlugin::applyToBuffer (const te::PluginRenderContext& fc)
{
    const juce::ScopedTryLock sl (lock);    // skip a block while the sound is being swapped

    if (! sl.isLocked() || player == nullptr || fc.destBuffer == nullptr)
        return;

    midi.clear();

    if (auto messages = fc.bufferForMidiMessages)
    {
        if (messages->isAllNotesOff)
            tsf_channel_note_off_all (player, 0);

        for (auto& m : *messages)
            midi.addEvent (m, juce::jlimit (0, std::max (0, fc.bufferNumSamples - 1),
                                            juce::roundToInt ((m.getTimeStamp() + fc.midiBufferOffset) * rate)));
    }

    int done = 0;

    for (const auto event : midi)
    {
        render (*fc.destBuffer, fc.bufferStartSample + done, event.samplePosition - done);
        done = event.samplePosition;
        handle (event.getMessage());
    }

    render (*fc.destBuffer, fc.bufferStartSample + done, fc.bufferNumSamples - done);
}
}
