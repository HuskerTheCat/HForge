#pragma once
#include "Engine.h"

namespace hforge
{
    // A synth you designed and saved: its knobs, in a .json file in the synths folder.
    // The id looks like "synth:Warm pad" and the name is the file's name.
    struct SavedSynth { juce::String id, name; };

    juce::File synthsFolder();

    // Writes the knobs to the synths folder under that name, replacing a synth of the same name. Returns its id. Throws.
    juce::String saveSynth (const juce::String& name, const juce::var& knobs);

    // Everything in the folder, looked at the first time it's asked for and again after saveSynth.
    const std::vector<SavedSynth>& savedSynths();
    const SavedSynth& findSavedSynth (const juce::String& id);      // throws
    juce::var savedSynthKnobs (const juce::String& id);             // throws
}
