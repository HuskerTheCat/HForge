#pragma once
#include "Engine.h"

namespace hforge::midiTools
{
    // Each one rewrites the given notes of a clip, so it can be undone like any edit.
    using Notes = juce::Array<te::MidiNote*>;

    void quantize (const Notes&, double grid, juce::UndoManager*);
    void humanize (const Notes&, juce::Random&, juce::UndoManager*);
    void strum (const Notes&, bool downwards, juce::UndoManager*);
    void glue (te::MidiList&, const Notes&, juce::UndoManager*);
    void snapToKey (const Notes&, int root, bool minor, juce::UndoManager*);

    // pattern is "up", "down" or "updown"
    void arpeggiate (te::MidiList&, const Notes&, double rate, const juce::String& pattern, juce::UndoManager*);
}
