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
    const juce::Identifier attackProperty ("attack"), releaseProperty ("release"), brightnessProperty ("brightness");

    constexpr float maxAttack = 2.0f, maxRelease = 4.0f;    // seconds the knobs can add
    constexpr float dullestHz = 200.0f, brightestHz = 20000.0f;
}

SoundFontPlugin::SoundFontPlugin (te::PluginCreationInfo info) : te::Plugin (info)
{
    instrument.referTo (state, instrumentProperty, getUndoManager());
    attackTime.referTo (state, attackProperty, getUndoManager(), 0.0f);
    releaseTime.referTo (state, releaseProperty, getUndoManager(), 0.0f);
    bright.referTo (state, brightnessProperty, getUndoManager(), 1.0f);
    scratch.resize (chunk * 2);
    midi.ensureSize (8192);
    applyKnobs();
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

void SoundFontPlugin::setAttack (float seconds)
{
    attackTime.setValue (juce::jlimit (0.0f, maxAttack, seconds), getUndoManager());
}

void SoundFontPlugin::setRelease (float seconds)
{
    releaseTime.setValue (juce::jlimit (0.0f, maxRelease, seconds), getUndoManager());
}

void SoundFontPlugin::setBrightness (float amount)
{
    bright.setValue (juce::jlimit (0.0f, 1.0f, amount), getUndoManager());
}

// brightness is a low-pass filter on the whole sound, spread evenly from 200 Hz up to 20 kHz
void SoundFontPlugin::applyKnobs()
{
    const juce::ScopedLock sl (lock);
    attackNow = attackTime.get();
    releaseNow = releaseTime.get();
    filtering = bright.get() < 1.0f;

    if (filtering)
    {
        const auto hz = dullestHz * std::pow (brightestHz / dullestHz, bright.get());

        for (auto& f : filters)
            f.setCoefficients (juce::IIRCoefficients::makeLowPass (rate, hz));
    }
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

    tsf* old = nullptr;

    {
        const juce::ScopedLock sl (lock);
        old = std::exchange (player, next);
    }

    if (old != nullptr)
        tsf_close (old);      // freeing a whole sound takes a while, the audio doesn't wait for it
}

void SoundFontPlugin::valueTreePropertyChanged (juce::ValueTree& v, const juce::Identifier& id)
{
    if (v == state && id == instrumentProperty)
    {
        instrument.forceUpdateOfCachedValue();
        loadPlayer();
    }
    else if (v == state && (id == attackProperty || id == releaseProperty || id == brightnessProperty))
    {
        attackTime.forceUpdateOfCachedValue();
        releaseTime.forceUpdateOfCachedValue();
        bright.forceUpdateOfCachedValue();
        applyKnobs();
    }

    te::Plugin::valueTreePropertyChanged (v, id);
}

void SoundFontPlugin::restorePluginStateFromValueTree (const juce::ValueTree& v)
{
    te::copyPropertiesToCachedValues (v, instrument, attackTime, releaseTime, bright);
    applyKnobs();
}

void SoundFontPlugin::initialise (const te::PluginInitialisationInfo& info)
{
    const juce::ScopedLock sl (lock);
    rate = info.sampleRate;

    if (player != nullptr)
        tsf_set_output (player, TSF_STEREO_UNWEAVED, (int) rate, gainDb);

    applyKnobs();   // the filter depends on the sample rate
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
    if (m.isNoteOn())               noteOnShaped (player, 0, m.getNoteNumber(), m.getFloatVelocity(), attackNow, releaseNow);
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

        if (filtering)
            for (int channel = 0; channel < 2; ++channel)
                filters[channel].processSamples (scratch.data() + channel * n, n);

        for (int channel = 0; channel < std::min (2, out.getNumChannels()); ++channel)
            out.addFrom (channel, start, scratch.data() + channel * n, n);

        start += n;
        length -= n;
    }
}

void SoundFontPlugin::applyToBuffer (const te::PluginRenderContext& fc)
{
    // the knobs and a sound swap only hold this for a moment, skipping the block instead would drop its notes too
    const juce::ScopedLock sl (lock);

    if (player == nullptr || fc.destBuffer == nullptr)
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
