#pragma once
#include "Song.h"

namespace hforge
{
    // Everything the screen needs to draw the song.
    juce::var songState (const Song&);

    // The bits that change while playing.
    juce::var transportState (const Song&);
}
