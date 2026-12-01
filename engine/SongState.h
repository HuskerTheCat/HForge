#pragma once
#include "Song.h"

namespace hforge
{
    // Everything the screen needs to draw the song.
    juce::var songState (const Song&);

    // The bits that change while playing. Reading the levels resets them, so call it once per update.
    juce::var transportState (Song&);
}
