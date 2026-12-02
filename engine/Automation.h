#pragma once
#include "Engine.h"

namespace hforge
{
    // A knob that can be drawn over time: volume, pan, or anything on an effect or plugin.
    // Values here are always 0 to 1 across the knob's range.
    struct Knob
    {
        juce::String key, name;
        te::AutomatableParameter* parameter = nullptr;
    };

    // curve bends the line on its way to the next point: 0 is straight, -0.5 bends it toward the top left
    // of the gap between the two points and 0.5 toward the bottom right
    struct Point { double beat; float value; float curve = 0; };

    std::vector<Knob> knobs (te::AudioTrack&);
    Knob findKnob (te::AudioTrack&, const juce::String& key);       // throws
    std::vector<Knob> masterKnobs (te::Edit&);                      // the whole song's volume and effects

    // Replaces the whole line. No points means no automation.
    void setPoints (te::AutomatableParameter&, std::vector<Point>);
    std::vector<Point> points (te::AutomatableParameter&);

    // For recording: rideKnob sets the line aside and turns the knob, so it's heard under your hand.
    // endRide lets the line play again. Neither the setting aside nor the end is an undo step.
    void rideKnob (te::AutomatableParameter&, float value);
    void endRide (te::AutomatableParameter&);

    // switched off keeps the line but ignores it
    void setLineEnabled (te::AutomatableParameter&, bool);
    bool isLineEnabled (te::AutomatableParameter&);
}
