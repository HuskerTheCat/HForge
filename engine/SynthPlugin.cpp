#include "SynthPlugin.h"

namespace hforge
{
const char* SynthPlugin::xmlTypeName = "hforgeSynth";

namespace
{
    struct Knob { const char* name; float min, max, start; };

    // wave is 0 sine, 1 saw, 2 square, 3 triangle. Brightness is the filter, 0 is dull and 1 is wide open.
    enum { wave, attack, decay, sustain, release, brightness, resonance };

    constexpr Knob knobTable[] = { { "wave", 0, 3, 1 },         { "attack", 0, 2, 0.01f },  { "decay", 0, 4, 0.2f },
                                   { "sustain", 0, 1, 0.7f },   { "release", 0, 4, 0.3f },
                                   { "brightness", 0, 1, 0.8f }, { "resonance", 0, 1, 0.1f } };

    constexpr float minTime = 0.002f;       // seconds, so an envelope of 0 doesn't click or divide by zero
    constexpr float voiceGain = 0.25f;
    constexpr float lowestHz = 100.0f, highestHz = 20000.0f;

    // takes the harsh edge off a saw or square's jump
    float polyBlep (float t, float step)
    {
        if (t < step)
        {
            t /= step;
            return t + t - t * t - 1.0f;
        }

        if (t > 1.0f - step)
        {
            t = (t - 1.0f) / step;
            return t * t + t + t + 1.0f;
        }

        return 0.0f;
    }
}

static_assert (SynthPlugin::knobCount == (int) std::size (knobTable));

SynthPlugin::SynthPlugin (te::PluginCreationInfo info) : te::Plugin (info)
{
    for (int i = 0; i < knobCount; ++i)
        saved[i].referTo (state, juce::Identifier (knobTable[i].name), getUndoManager(), knobTable[i].start);

    midi.ensureSize (8192);
    applyKnobs();
}

SynthPlugin::~SynthPlugin()
{
    notifyListenersOfDeletion();
}

juce::var SynthPlugin::knobs() const
{
    auto* object = new juce::DynamicObject();

    for (int i = 0; i < knobCount; ++i)
        object->setProperty (knobTable[i].name, saved[i].get());

    return object;
}

void SynthPlugin::setKnob (const juce::String& name, float value)
{
    for (int i = 0; i < knobCount; ++i)
    {
        if (name == knobTable[i].name)
        {
            value = juce::jlimit (knobTable[i].min, knobTable[i].max, value);
            saved[i].setValue (i == wave ? std::round (value) : value, getUndoManager());
            return;
        }
    }

    throw std::runtime_error (("The synth has no knob called " + name).toStdString());
}

void SynthPlugin::applyKnobs()
{
    const juce::ScopedLock sl (lock);

    for (int i = 0; i < knobCount; ++i)
        live[i] = saved[i].get();

    // a low-pass filter, brightness sweeps it up from 100 Hz to 20 kHz
    const auto hz = juce::jmin (lowestHz * std::pow (highestHz / lowestHz, live[brightness]), (float) rate * 0.45f);
    filterG = std::tan (juce::MathConstants<float>::pi * hz / (float) rate);
    filterK = 1.0f / (0.7f + live[resonance] * 9.0f);
}

void SynthPlugin::valueTreePropertyChanged (juce::ValueTree& v, const juce::Identifier& id)
{
    if (v == state)
    {
        for (auto& s : saved)
            s.forceUpdateOfCachedValue();

        applyKnobs();
    }

    te::Plugin::valueTreePropertyChanged (v, id);
}

void SynthPlugin::restorePluginStateFromValueTree (const juce::ValueTree& v)
{
    for (auto& s : saved)
        te::copyPropertiesToCachedValues (v, s);

    applyKnobs();
}

void SynthPlugin::initialise (const te::PluginInitialisationInfo& info)
{
    {
        const juce::ScopedLock sl (lock);
        rate = info.sampleRate;
    }

    applyKnobs();   // the filter depends on the sample rate
}

void SynthPlugin::deinitialise() {}

void SynthPlugin::reset()
{
    const juce::ScopedLock sl (lock);

    for (auto& v : voices)
        v = {};
}

void SynthPlugin::noteOn (int note, float velocity)
{
    Voice* pick = nullptr;

    for (auto& v : voices)
        if (v.stage == Stage::off)
        {
            pick = &v;
            break;
        }

    // all busy: take over the quietest one
    if (pick == nullptr)
    {
        pick = &voices[0];

        for (auto& v : voices)
            if (v.level < pick->level)
                pick = &v;
    }

    *pick = {};
    pick->stage = Stage::attack;
    pick->note = note;
    pick->velocity = velocity;
    pick->step = 440.0f * std::pow (2.0f, (note - 69) / 12.0f) / (float) rate;
}

void SynthPlugin::noteOff (int note)
{
    for (auto& v : voices)
        if (v.note == note && v.stage != Stage::off && v.stage != Stage::release)
        {
            v.stage = Stage::release;
            v.releaseStep = v.level / (std::max (live[release], minTime) * (float) rate);
        }
}

void SynthPlugin::handle (const juce::MidiMessage& m)
{
    if (m.isNoteOn())                               noteOn (m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff())                         noteOff (m.getNoteNumber());
    else if (m.isAllNotesOff())                     for (int n = 0; n < 128; ++n) noteOff (n);
    else if (m.isAllSoundOff())                     for (auto& v : voices) v = {};
}

float SynthPlugin::oscillator (Voice& v) const
{
    float out = 0.0f;

    switch ((int) live[wave])
    {
        case 0:  out = std::sin (juce::MathConstants<float>::twoPi * v.phase); break;
        case 1:  out = 2.0f * v.phase - 1.0f - polyBlep (v.phase, v.step); break;
        case 2:  out = (v.phase < 0.5f ? 1.0f : -1.0f) + polyBlep (v.phase, v.step)
                         - polyBlep (std::fmod (v.phase + 0.5f, 1.0f), v.step); break;
        default: out = 4.0f * std::abs (v.phase - 0.5f) - 1.0f; break;
    }

    v.phase += v.step;

    if (v.phase >= 1.0f)
        v.phase -= 1.0f;

    return out;
}

float SynthPlugin::envelope (Voice& v) const
{
    switch (v.stage)
    {
        case Stage::attack:
            v.level += 1.0f / (std::max (live[attack], minTime) * (float) rate);

            if (v.level >= 1.0f)
            {
                v.level = 1.0f;
                v.stage = Stage::decay;
            }
            break;

        case Stage::decay:
            v.level -= (1.0f - live[sustain]) / (std::max (live[decay], minTime) * (float) rate);

            if (v.level <= live[sustain])
            {
                v.level = live[sustain];
                v.stage = live[sustain] > 0.0f ? Stage::sustain : Stage::off;
            }
            break;

        case Stage::sustain:
            v.level = live[sustain];
            break;

        case Stage::release:
            v.level -= v.releaseStep;

            if (v.level <= 0.0f)
            {
                v.level = 0.0f;
                v.stage = Stage::off;
            }
            break;

        case Stage::off:
            break;
    }

    return v.level;
}

// a state variable filter, it stays steady however far the knob is turned
float SynthPlugin::filter (Voice& v, float input) const
{
    const auto a1 = 1.0f / (1.0f + filterG * (filterG + filterK));
    const auto a2 = filterG * a1;
    const auto a3 = filterG * a2;
    const auto v3 = input - v.low2;
    const auto band = a1 * v.low1 + a2 * v3;
    const auto low = v.low2 + a2 * v.low1 + a3 * v3;

    v.low1 = 2.0f * band - v.low1;
    v.low2 = 2.0f * low - v.low2;
    return low;
}

void SynthPlugin::render (juce::AudioBuffer<float>& out, int start, int length)
{
    for (auto& v : voices)
    {
        if (v.stage == Stage::off)
            continue;

        for (int i = 0; i < length; ++i)
        {
            const auto level = envelope (v);
            const auto sample = filter (v, oscillator (v)) * level * v.velocity * voiceGain;

            for (int channel = 0; channel < std::min (2, out.getNumChannels()); ++channel)
                out.addSample (channel, start + i, sample);

            if (v.stage == Stage::off)
                break;
        }
    }
}

void SynthPlugin::applyToBuffer (const te::PluginRenderContext& fc)
{
    // a knob only holds this for a moment, skipping the block instead would drop its notes too
    const juce::ScopedLock sl (lock);

    if (fc.destBuffer == nullptr)
        return;

    midi.clear();

    if (auto messages = fc.bufferForMidiMessages)
    {
        if (messages->isAllNotesOff)
            for (int n = 0; n < 128; ++n)
                noteOff (n);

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
