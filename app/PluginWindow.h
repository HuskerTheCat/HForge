#pragma once
#include "Song.h"

// Gives VST3 plugins their own windows.
struct AppUI : hforge::EngineUI
{
    std::unique_ptr<juce::Component> createPluginWindow (hforge::te::PluginWindowState&) override;
};
