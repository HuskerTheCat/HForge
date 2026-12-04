#include "SynthPlugin.h"

namespace hforge
{
const char* SynthPlugin::xmlTypeName = "hforgeSynth";

namespace
{
    // steps is for the knobs that pick one thing (a wave, pitch or filter), they only sit on whole numbers
    struct Knob { const char* name; float min, max, start; bool steps; };

    // wave is 0 sine, 1 saw, 2 square, 3 triangle. Brightness is the filter, 0 is dull and 1 is wide open.
    // Oscillator 2 (wave2, detune in cents, mix2) and the sub (an octave down) are off until you turn them up.
    // The filter envelope opens the filter on every note and closes it over filterDecay seconds.
    // The wobble (lfoRate in Hz, lfoDepth) moves the pitch (lfoTarget 0) or the filter (lfoTarget 1).
    enum { wave, attack, decay, sustain, release, brightness, resonance,
           wave2, detune, mix2, sub, filterEnv, filterDecay, lfoRate, lfoDepth, lfoTarget };

    constexpr Knob knobTable[] = { { "wave", 0, 3, 1, true },         { "attack", 0, 2, 0.01f, false },  { "decay", 0, 4, 0.2f, false },
                                   { "sustain", 0, 1, 0.7f, false },  { "release", 0, 4, 0.3f, false },
                                   { "brightness", 0, 1, 0.8f, false }, { "resonance", 0, 1, 0.1f, false },
                                   { "wave2", 0, 3, 1, true },        { "detune", 0, 100, 10, false },   { "mix2", 0, 1, 0, false },
                                   { "sub", 0, 1, 0, false },         { "filterEnv", 0, 1, 0, false },   { "filterDecay", 0, 4, 0.3f, false },
                                   { "lfoRate", 0, 20, 5, false },    { "lfoDepth", 0, 1, 0, false },    { "lfoTarget", 0, 1, 1, true } };

    constexpr float minTime = 0.002f;       // seconds, so an envelope of 0 doesn't click or divide by zero
    constexpr float voiceGain = 0.25f;
    constexpr float lowestHz = 100.0f, highestHz = 20000.0f;
    constexpr float lfoPitchSemitones = 2.0f;       // how far the wobble moves the pitch at full depth
    constexpr float lfoFilterReach = 0.5f;          // and how far along the brightness knob it moves the filter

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

    // one point of a wave, then the phase moves on
    float oscillator (int shape, float& phase, float step)
    {
        float out = 0.0f;

        switch (shape)
        {
            case 0:  out = std::sin (juce::MathConstants<float>::twoPi * phase); break;
            case 1:  out = 2.0f * phase - 1.0f - polyBlep (phase, step); break;
            case 2:  out = (phase < 0.5f ? 1.0f : -1.0f) + polyBlep (phase, step)
                             - polyBlep (std::fmod (phase + 0.5f, 1.0f), step); break;
            default: out = 4.0f * std::abs (phase - 0.5f) - 1.0f; break;
        }

        phase += step;

        if (phase >= 1.0f)
            phase -= 1.0f;

        return out;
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

juce::var SynthPlugin::ranges()
{
    auto* all = new juce::DynamicObject();

    for (auto& knob : knobTable)
    {
        auto* one = new juce::DynamicObject();
        one->setProperty ("min", knob.min);
        one->setProperty ("max", knob.max);
        one->setProperty ("start", knob.start);
        all->setProperty (knob.name, juce::var (one));
    }

    return all;
}

juce::var SynthPlugin::scope() const
{
    const juce::ScopedLock sl (lock);
    juce::Array<juce::var> points;

    // every other sample is plenty to draw
    for (int i = 0; i < scopeSize; i += 2)
        points.add (recent[(scopeAt + i) % scopeSize]);

    return points;
}

void SynthPlugin::setKnob (const juce::String& name, float value)
{
    for (int i = 0; i < knobCount; ++i)
    {
        if (name == knobTable[i].name)
        {
            value = juce::jlimit (knobTable[i].min, knobTable[i].max, value);
            saved[i].setValue (knobTable[i].steps ? std::round (value) : value, getUndoManager());
            return;
        }
    }

    throw std::runtime_error (("The synth has no knob called " + name).toStdString());
}

void SynthPlugin::setKnobs (const juce::var& named)
{
    auto* object = named.getDynamicObject();

    if (object == nullptr)
        throw std::runtime_error ("The synth's knobs have to be a list of names and numbers");

    for (auto& knob : object->getProperties())
        setKnob (knob.name.toString(), (float) knob.value);
}

juce::String SynthPlugin::presetId() const
{
    const auto id = state["preset"].toString();
    return id.isEmpty() ? synthId : id;
}

void SynthPlugin::setPresetId (const juce::String& id)
{
    state.setProperty ("preset", id == synthId ? juce::String() : id, getUndoManager());
}

float SynthPlugin::cutoffG (float position) const
{
    // a low-pass filter, brightness sweeps it up from 100 Hz to 20 kHz
    const auto hz = juce::jmin (lowestHz * std::pow (highestHz / lowestHz, position), (float) rate * 0.45f);
    return std::tan (juce::MathConstants<float>::pi * hz / (float) rate);
}

void SynthPlugin::applyKnobs()
{
    const juce::ScopedLock sl (lock);

    for (int i = 0; i < knobCount; ++i)
        live[i] = saved[i].get();

    filterG = cutoffG (live[brightness]);
    filterK = 1.0f / (0.7f + live[resonance] * 9.0f);
    detuneRatio = std::pow (2.0f, live[detune] / 1200.0f);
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

// the voice's sound for one sample: oscillator 1, oscillator 2 and the sub, lfo is the wobble from -1 to 1
float SynthPlugin::oscillators (Voice& v, float lfo) const
{
    auto step = v.step;

    if ((int) live[lfoTarget] == 0)
        step *= std::pow (2.0f, lfo * live[lfoDepth] * lfoPitchSemitones / 12.0f);

    auto out = oscillator ((int) live[wave], v.phase, step);

    if (live[mix2] > 0.0f)
        out += live[mix2] * oscillator ((int) live[wave2], v.phase2, step * detuneRatio);

    if (live[sub] > 0.0f)
        out += live[sub] * oscillator (0, v.subPhase, step * 0.5f);

    return out / (1.0f + live[mix2] + live[sub]);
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
float SynthPlugin::filter (Voice& v, float input, float g) const
{
    const auto a1 = 1.0f / (1.0f + g * (g + filterK));
    const auto a2 = g * a1;
    const auto a3 = g * a2;
    const auto v3 = input - v.low2;
    const auto band = a1 * v.low1 + a2 * v3;
    const auto low = v.low2 + a2 * v.low1 + a3 * v3;

    v.low1 = 2.0f * band - v.low1;
    v.low2 = 2.0f * low - v.low2;
    return low;
}

void SynthPlugin::render (juce::AudioBuffer<float>& out, int start, int length)
{
    const auto wobbling = live[lfoDepth] > 0.0f;
    const auto filterMoves = live[filterEnv] > 0.0f || (wobbling && (int) live[lfoTarget] == 1);

    for (auto& v : voices)
    {
        if (v.stage == Stage::off)
            continue;

        for (int i = 0; i < length; ++i)
        {
            const auto level = envelope (v);
            auto lfo = 0.0f;

            if (wobbling)
            {
                lfo = std::sin (juce::MathConstants<float>::twoPi * v.lfoPhase);
                v.lfoPhase += live[lfoRate] / (float) rate;

                if (v.lfoPhase >= 1.0f)
                    v.lfoPhase -= 1.0f;
            }

            // the filter only gets worked out again for every sample when something moves it
            auto g = filterG;

            if (filterMoves)
            {
                auto position = live[brightness] + live[filterEnv] * v.filterLevel;

                if ((int) live[lfoTarget] == 1)
                    position += lfo * live[lfoDepth] * lfoFilterReach;

                g = cutoffG (juce::jlimit (0.0f, 1.0f, position));
                v.filterLevel = std::max (0.0f, v.filterLevel - 1.0f / (std::max (live[filterDecay], minTime) * (float) rate));
            }

            const auto sample = filter (v, oscillators (v, lfo), g) * level * v.velocity * voiceGain;

            for (int channel = 0; channel < std::min (2, out.getNumChannels()); ++channel)
                out.addSample (channel, start + i, sample);

            if (v.stage == Stage::off)
                break;
        }
    }

    for (int i = 0; i < length; ++i)
    {
        recent[scopeAt] = out.getSample (0, start + i);
        scopeAt = (scopeAt + 1) % scopeSize;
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
