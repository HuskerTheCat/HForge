#pragma once
#include "Song.h"

namespace hforge
{
    // The one way the song gets changed. args is a JSON object.
    // Throws if the command or any argument is bad.
    void runCommand (Song&, const juce::String& name, const juce::var& args);

    // false for things like play and seek that leave the song as it was
    bool changesSong (const juce::String& name);
}
