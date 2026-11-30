#pragma once
#include "Engine.h"

namespace hforge
{
    constexpr int peakCount = 1000;

    // How loud a sound file is along its whole length, in peakCount steps from 0 to 100.
    // Remembered per file, so asking again is free. Throws if the file can't be read.
    const std::vector<int>& peaksOf (te::Engine&, const juce::File&);
}
