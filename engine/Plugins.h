#pragma once
#include "Engine.h"

namespace hforge
{
    // ---- VST3 ----
    juce::File pluginsFolder();                 // drop .vst3 files in here
    juce::FileSearchPath pluginSearchPath();    // the usual Windows place plus that folder

    // Finds the VST3s in those folders. Returns the files that wouldn't load or crashed (those are skipped from then on).
    juce::StringArray scanPlugins (te::Engine&, const juce::FileSearchPath&);

    std::vector<juce::PluginDescription> knownPlugins (te::Engine&, bool instruments);
    juce::String pluginId (const juce::PluginDescription&);     // "vst3:..."
    bool isPluginId (const juce::String&);
    te::Plugin::Ptr createPlugin (te::Edit&, const juce::String& id);    // throws

    // set (and saved with the song) on a track or clip the user named by hand, so a new instrument leaves its name alone
    inline const juce::Identifier nameSetId { "hforgeNameSet" };

    // ---- the instrument on a track, either a .sf2 sound or a VST3 ----
    te::Plugin* instrumentPlugin (te::AudioTrack&);
    juce::String instrumentOf (te::Plugin&);            // its id, empty if it isn't an instrument
    juce::String instrumentName (te::Engine&, const juce::String& id);      // empty if it's gone
    void addInstrument (te::AudioTrack&, const juce::String& id);           // throws
    void changeInstrument (te::AudioTrack&, const juce::String& id);        // throws
}
