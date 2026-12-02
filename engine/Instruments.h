#pragma once
#include "Engine.h"

struct tsf;

namespace hforge
{
    // One sound inside a .sf2 file from the instruments folder.
    struct Instrument
    {
        juce::String id, name, font;
        int bank = 0, number = 0;
    };

    juce::File instrumentsFolder();

    // Everything in the folder, loaded the first time it's asked for.
    const std::vector<Instrument>& instruments();
    juce::String instrumentProblems();                  // empty when every file loaded
    const Instrument& findInstrument (const juce::String& id);    // throws

    // A fresh player set to that sound. Close it with tsf_close. Message thread only.
    tsf* createPlayer (const Instrument&);

    // Plays a note with extra attack and release (seconds) on top of what the sound already has.
    void noteOnShaped (tsf*, int channel, int key, float velocity, float extraAttack, float extraRelease);
}
