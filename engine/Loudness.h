#pragma once
#include "Engine.h"

namespace hforge
{
    struct Loudness
    {
        float lufs;     // how loud the whole thing sounds (ITU BS.1770), -100 for silence
        float peak;     // the biggest sample, in dB. 0 is clipping
    };

    Loudness loudnessOf (const juce::File& audioFile);      // throws if it can't be read
}
