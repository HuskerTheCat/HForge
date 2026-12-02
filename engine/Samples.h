#pragma once
#include "Engine.h"

namespace hforge
{
    // One file of a sample instrument. note is the key that plays it.
    struct SampleSound { juce::File file; int note; };

    // Your own sounds from the samples folder. A loose .wav or .mp3 is played across the whole
    // keyboard (the file is middle C). A folder of drum sounds is a kit, and each file plays on
    // the drum grid row its name says, like "kick.wav" or "closed hat.wav".
    struct Sample
    {
        juce::String id, name;      // id looks like "sample:Pluck.wav"
        bool kit = false;
        std::vector<SampleSound> sounds;
    };

    juce::File samplesFolder();

    // Copies a .wav or .mp3 into the samples folder. row is empty for a sound played across the
    // keyboard, or a drum name ("kick", "closed hat"...) for a pad in "My Kit". Throws.
    void addSample (const juce::File& source, const juce::String& row);

    // Everything in the folder, looked at the first time it's asked for and again after addSample.
    const std::vector<Sample>& samples();
    juce::String sampleProblems();                  // empty when every file made sense
    bool isSampleId (const juce::String&);
    const Sample& findSample (const juce::String& id);      // throws
}
