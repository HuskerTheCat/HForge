#pragma once
#include "Engine.h"

namespace hforge
{
// instruments, samples, loops, plugins and lib sit right next to the exe
inline juce::File appFolder (const char* name)
{
    return juce::File::getSpecialLocation (juce::File::currentExecutableFile)
        .getParentDirectory().getChildFile (name);
}
}
