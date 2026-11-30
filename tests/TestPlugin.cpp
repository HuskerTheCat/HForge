// A very small VST3, built twice: once as a beep synth, once as a volume knob effect.
#include <juce_audio_utils/juce_audio_utils.h>

struct TestPlugin : juce::AudioProcessor
{
    TestPlugin()
        : AudioProcessor (TEST_SYNTH ? BusesProperties().withOutput ("Out", juce::AudioChannelSet::stereo())
                                     : BusesProperties().withInput ("In", juce::AudioChannelSet::stereo())
                                                        .withOutput ("Out", juce::AudioChannelSet::stereo()))
    {
        addParameter (level = new juce::AudioParameterFloat ({ "level", 1 }, "Level", 0.0f, 1.0f, 0.5f));
    }

    const juce::String getName() const override
    {
       #if TEST_SYNTH
        return "HForgeTestSynth";
       #else
        return "HForgeTestGain";
       #endif
    }

    void prepareToPlay (double rate, int) override      { sampleRate = rate; held = 0; phase = 0; }
    void releaseResources() override                    {}

    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override
    {
       #if TEST_SYNTH
        buffer.clear();

        for (const auto event : midi)
        {
            const auto m = event.getMessage();

            if (m.isNoteOn())       { ++held; step = juce::MathConstants<double>::twoPi
                                                       * juce::MidiMessage::getMidiNoteInHertz (m.getNoteNumber()) / sampleRate; }
            else if (m.isNoteOff()) held = std::max (0, held - 1);
        }

        if (held > 0)
            for (int i = 0; i < buffer.getNumSamples(); ++i, phase += step)
                for (int c = 0; c < buffer.getNumChannels(); ++c)
                    buffer.setSample (c, i, 0.4f * level->get() * (float) std::sin (phase));
       #else
        juce::ignoreUnused (midi);
        buffer.applyGain (level->get());
       #endif
    }

    juce::AudioProcessorEditor* createEditor() override { return new juce::GenericAudioProcessorEditor (*this); }
    bool hasEditor() const override                     { return true; }
    double getTailLengthSeconds() const override        { return 0; }
    bool acceptsMidi() const override                   { return TEST_SYNTH; }
    bool producesMidi() const override                  { return false; }
    int getNumPrograms() override                       { return 1; }
    int getCurrentProgram() override                    { return 0; }
    void setCurrentProgram (int) override               {}
    const juce::String getProgramName (int) override    { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& data) override
    {
        juce::MemoryOutputStream (data, false).writeFloat (level->get());
    }

    void setStateInformation (const void* data, int size) override
    {
        *level = juce::MemoryInputStream (data, (size_t) size, false).readFloat();
    }

    juce::AudioParameterFloat* level = nullptr;
    double sampleRate = 44100.0, phase = 0, step = 0;
    int held = 0;
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()    { return new TestPlugin(); }
