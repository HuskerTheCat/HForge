#pragma once
#include "Engine.h"

namespace hforge
{
    // Two shared effect buses. A track sends some of its sound to a bus, and the bus's own track (the
    // return) plays what arrives through one effect: bus 0 is a reverb and bus 1 is a delay.
    constexpr int sendBusCount = 2;

    juce::String sendBusName (int bus);                     // throws when there's no such bus
    juce::String sendBusEffect (int bus);                   // the effect type the return track plays it through

    te::AudioTrack* returnTrack (te::Edit&, int bus);       // null until something is sent to that bus
    bool isReturn (te::AudioTrack&);

    // 0 to 1, how much of the track goes to the bus. 0 is off.
    float sendAmount (te::AudioTrack&, int bus);
    void setSendAmount (te::AudioTrack&, int bus, float amount);
}
