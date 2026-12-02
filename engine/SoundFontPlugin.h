#pragma once
#include "Engine.h"

struct tsf;

namespace hforge
{
    // The synth on every track: plays one sound out of a .sf2 file.
    class SoundFontPlugin : public te::Plugin
    {
    public:
        static const char* xmlTypeName;

        explicit SoundFontPlugin (te::PluginCreationInfo);
        ~SoundFontPlugin() override;

        juce::String instrumentId() const               { return instrument.get(); }
        void setInstrument (const juce::String& id);    // throws if there's no such sound

        // The knobs. Attack and release add seconds to the sound's own, brightness is 1 (open) down to 0 (dull).
        float attack() const                            { return attackTime.get(); }
        float release() const                           { return releaseTime.get(); }
        float brightness() const                        { return bright.get(); }
        void setAttack (float seconds);
        void setRelease (float seconds);
        void setBrightness (float amount);

        juce::String getName() const override           { return "SoundFont"; }
        juce::String getPluginType() override           { return xmlTypeName; }
        juce::String getSelectableDescription() override { return getName(); }
        BusLayout getBusses() const override            { return BusLayout::singleStereoInOut(); }
        int getNumOutputChannelsGivenInputs (int) override { return 2; }
        bool takesMidiInput() override                  { return true; }
        bool isSynth() override                         { return true; }
        bool producesAudioWhenNoAudioInput() override   { return true; }
        double getTailLength() const override           { return 3.0 + releaseTime.get(); }   // the release knob rings on longer

        void initialise (const te::PluginInitialisationInfo&) override;
        void deinitialise() override;
        void reset() override;
        void midiPanic() override                       { reset(); }
        void applyToBuffer (const te::PluginRenderContext&) override;
        void restorePluginStateFromValueTree (const juce::ValueTree&) override;

    private:
        void valueTreePropertyChanged (juce::ValueTree&, const juce::Identifier&) override;
        void loadPlayer();
        void handle (const juce::MidiMessage&);
        void render (juce::AudioBuffer<float>&, int start, int length);
        void applyKnobs();      // copies the saved knob values to what the audio thread uses

        juce::CachedValue<juce::String> instrument;
        juce::CachedValue<float> attackTime, releaseTime, bright;
        juce::CriticalSection lock;     // guards everything below
        float attackNow = 0.0f, releaseNow = 0.0f;
        bool filtering = false;         // brightness all the way up skips the filter
        juce::IIRFilter filters[2];     // left and right, the brightness knob
        tsf* player = nullptr;
        double rate = 44100.0;
        std::vector<float> scratch;
        juce::MidiBuffer midi;
    };
}
