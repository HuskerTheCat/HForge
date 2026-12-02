#pragma once
#include "Engine.h"

namespace hforge
{
    // The instrument id of the built-in synth, there's only the one.
    inline const juce::String synthId = "synth:basic";
    inline bool isSynthId (const juce::String& id)      { return id == synthId; }

    // A simple polyphonic synth: one oscillator, a low-pass filter and a volume envelope (attack, decay, sustain, release).
    class SynthPlugin : public te::Plugin
    {
    public:
        static const char* xmlTypeName;
        static constexpr int knobCount = 7;     // wave, attack, decay, sustain, release, brightness, resonance

        explicit SynthPlugin (te::PluginCreationInfo);
        ~SynthPlugin() override;

        juce::var knobs() const;                            // every knob's name and value, for the screen
        void setKnob (const juce::String& name, float value);   // throws on a name that isn't a knob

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
            float velocity = 0, phase = 0, step = 0;    // step is how far the phase moves each sample
            float level = 0, releaseStep = 0;
            float low1 = 0, low2 = 0;                   // the filter's memory
        };

        static constexpr int voiceCount = 16;

        void valueTreePropertyChanged (juce::ValueTree&, const juce::Identifier&) override;
        void applyKnobs();      // copies the saved knob values to what the audio thread uses
        void handle (const juce::MidiMessage&);
        void noteOn (int note, float velocity);
        void noteOff (int note);
        void render (juce::AudioBuffer<float>&, int start, int length);
        float oscillator (Voice&) const;
        float envelope (Voice&) const;
        float filter (Voice&, float input) const;

        juce::CachedValue<float> saved[knobCount];
        juce::CriticalSection lock;         // guards everything below
        float live[knobCount] {};
        float filterG = 0, filterK = 0;     // filter settings worked out from brightness and resonance
        double rate = 44100.0;
        Voice voices[voiceCount];
        juce::MidiBuffer midi;
    };
}
