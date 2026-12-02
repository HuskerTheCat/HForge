#pragma once
#include <juce_core/juce_core.h>

namespace hforge
{
    // is a release tag like "v0.10.0" newer than the version running, like "0.9.1"?
    inline bool isNewer (const juce::String& tag, const juce::String& current)
    {
        const auto a = juce::StringArray::fromTokens (tag.trimCharactersAtStart ("vV"), ".", "");
        const auto b = juce::StringArray::fromTokens (current, ".", "");

        for (int i = 0; i < juce::jmax (a.size(), b.size()); ++i)
            if (a[i].getIntValue() != b[i].getIntValue())
                return a[i].getIntValue() > b[i].getIntValue();

        return false;
    }
}
