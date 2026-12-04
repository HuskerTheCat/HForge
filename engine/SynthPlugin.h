#pragma once
#include "Engine.h"

namespace hforge
{
    // The instrument id of the plain built-in synth. A synth you saved has the id "synth:" and its name.
    inline const juce::String synthId = "synth:basic";
    inline bool isSynthId (const juce::String& id)      { return id.startsWith ("synth:"); }

    // A simple polyphonic synth: two oscillators and a sub, a low-pass filter with its own envelope,
    // a wobble (LFO) and a volume envelope (attack, decay, sustain, release).
    class SynthPlugin : public te::Plugin
    {
    public:
        static const char* xmlTypeName;
        static constexpr int knobCount = 16;    // see the table in SynthPlugin.cpp

        explicit SynthPlugin (te::PluginCreationInfo);
        ~SynthPlugin() override;

        juce::var knobs() const;                            // every knob's name and value, for the screen
        juce::var scope() const;                            // the last bit of sound it made, oldest first, for the screen to draw
        static juce::var ranges();                          // each knob's lowest, highest and starting value
        void setKnob (const juce::String& name, float value);   // throws on a name that isn't a knob
        void setKnobs (const juce::var& named);             // setKnob for every property, throws on a bad one

        // which saved synth this is (synthId when it's the plain one), only the label, the knobs are the sound
        juce::String presetId() const;
        void setPresetId (const juce::String&);

        juce::String getName() const override           { return "Synth"; }
        juce::String getPluginType() override           { return xmlTypeName; }
        juce::String getSelectableDescription() override { return getName(); }
        BusLayout getBusses() const override            { return BusLayout::singleStereoInOut(); }
        int getNumOutputChannelsGivenInputs (int) override { return 2; }
        bool takesMidiInput() override                  { return true; }
        bool isSynth() override                         { return true; }
        bool producesAudioWhenNoAudioInput() override   { return true; }
        double getTailLength() const override           { return 4.0; }

        void initialise (const te::PluginInitialisationInfo&) override;
        void deinitialise() override;
        void reset() override;
        void midiPanic() override                       { reset(); }
        void applyToBuffer (const te::PluginRenderContext&) override;
        void restorePluginStateFromValueTree (const juce::ValueTree&) override;

    private:
        enum class Stage { off, attack, decay, sustain, release };

        struct Voice
        {
            Stage stage = Stage::off;
            int note = 0;
            float velocity = 0, step = 0;               // step is how far the phase moves each sample
            float phase = 0, phase2 = 0, subPhase = 0, lfoPhase = 0;
            float level = 0, releaseStep = 0;
            float filterLevel = 1;                      // the filter envelope, drops from 1 to 0
            float low1 = 0, low2 = 0;                   // the filter's memory
        };

        static constexpr int voiceCount = 16;
        static constexpr int scopeSize = 2048;      // samples kept for the scope, about a twentieth of a second

        void valueTreePropertyChanged (juce::ValueTree&, const juce::Identifier&) override;
        void applyKnobs();      // copies the saved knob values to what the audio thread uses
        void handle (const juce::MidiMessage&);
        void noteOn (int note, float velocity);
        void noteOff (int note);
        void render (juce::AudioBuffer<float>&, int start, int length);
        float oscillators (Voice&, float lfo) const;
        float envelope (Voice&) const;
        float filter (Voice&, float input, float g) const;

        juce::CachedValue<float> saved[knobCount];
        mutable juce::CriticalSection lock;         // guards everything below
        float recent[scopeSize] {};                 // a ring of what the voices played, scopeAt is the next place to write
        int scopeAt = 0;
        float live[knobCount] {};
        float filterG = 0, filterK = 0;     // filter settings worked out from brightness and resonance
        float detuneRatio = 1;              // how much faster oscillator 2 runs than oscillator 1
        float cutoffG (float position) const;   // the filter's setting for a brightness from 0 to 1
        double rate = 44100.0;
        Voice voices[voiceCount];
        juce::MidiBuffer midi;
    };
}
