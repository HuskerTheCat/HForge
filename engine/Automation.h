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

    struct Point { double beat; float value; };

    std::vector<Knob> knobs (te::AudioTrack&);
    Knob findKnob (te::AudioTrack&, const juce::String& key);       // throws

    // Replaces the whole line. No points means no automation.
    void setPoints (te::AutomatableParameter&, std::vector<Point>);
    std::vector<Point> points (te::AutomatableParameter&);

    // switched off keeps the line but ignores it
    void setLineEnabled (te::AutomatableParameter&, bool);
    bool isLineEnabled (te::AutomatableParameter&);
}
