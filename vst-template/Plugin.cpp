#include <juce_audio_utils/juce_audio_utils.h>

struct MyPlugin : juce::AudioProcessor
{
    MyPlugin() : AudioProcessor (BusesProperties().withInput ("In", juce::AudioChannelSet::stereo())
                                                  .withOutput ("Out", juce::AudioChannelSet::stereo()))
    {
        addParameter (volume = new juce::AudioParameterFloat ({ "volume", 1 }, "Volume", 0.0f, 1.0f, 0.8f));
    }

    // your sound goes here
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override
    {
        buffer.applyGain (volume->get());
    }

    // saving and loading the knobs with the song
    void getStateInformation (juce::MemoryBlock& data) override
    {
        juce::MemoryOutputStream (data, false).writeFloat (volume->get());
    }

    void setStateInformation (const void* data, int size) override
    {
        if (size >= 4)
            *volume = juce::MemoryInputStream (data, (size_t) size, false).readFloat();
    }

    const juce::String getName() const override         { return "MyPlugin"; }
    void prepareToPlay (double, int) override           {}
    void releaseResources() override                    {}
    juce::AudioProcessorEditor* createEditor() override { return new juce::GenericAudioProcessorEditor (*this); }
    bool hasEditor() const override                     { return true; }
    double getTailLengthSeconds() const override        { return 0; }
    bool acceptsMidi() const override                   { return false; }
    bool producesMidi() const override                  { return false; }
    int getNumPrograms() override                       { return 1; }
    int getCurrentProgram() override                    { return 0; }
    void setCurrentProgram (int) override               {}
    const juce::String getProgramName (int) override    { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    juce::AudioParameterFloat* volume;
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MyPlugin(); }
