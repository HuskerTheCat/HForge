#pragma once
#include "Engine.h"

namespace hforge
{
    // One audio loop from the loops folder.
    struct Loop
    {
        juce::String id, name, group;     // id is the path inside the folder, group is the folder it's in
        juce::File file;
        double bpm = 0;                   // 0 when the file name doesn't say
    };

    juce::File loopsFolder();

    // Everything in the folder (subfolders too), looked at the first time it's asked for.
    const std::vector<Loop>& loops();
    const Loop& findLoop (const juce::String& id);      // throws

    // "Dance Loop 01 - 120BPM - Am" is 120, 0 when there's no number in front of "bpm"
    double bpmInName (const juce::String& name);

    // One loop plays at a time, through the speakers, until it ends or is stopped.
    void previewLoop (te::Engine&, const Loop&);
    void stopLoopPreview();
}
