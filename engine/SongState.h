#pragma once
#include "Song.h"

namespace hforge
{
    // Everything the screen needs to draw the song.
    juce::var songState (const Song&);

    // A track's own colour, or the one its row gets from the palette if none was picked yet.
    juce::Colour trackColour (te::AudioTrack&);

    // The bits that change while playing. Reading the levels resets them, so call it once per update.
    juce::var transportState (Song&);
}
