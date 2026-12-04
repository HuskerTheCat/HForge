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

    // What the synth window shows for a track: its name, saved synth, knobs and each knob's range.
    // Void when the track is gone or doesn't have the synth.
    juce::var synthState (Song&, const juce::String& trackId);

    // The last bit of sound that track's synth made, for the window's scope. Void like synthState.
    juce::var synthScope (Song&, const juce::String& trackId);
}
