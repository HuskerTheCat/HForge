#pragma once
#include "Song.h"

// Gives VST3 plugins their own windows.
struct AppUI : hforge::EngineUI
{
    std::function<void (const juce::String& pluginId)> pluginClosed;     // after the user closes a plugin's window

    std::unique_ptr<juce::Component> createPluginWindow (hforge::te::PluginWindowState&) override;
};
