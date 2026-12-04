#pragma once
#include <juce_gui_extra/juce_gui_extra.h>

// The synth maker: its own window, with its own web view, for the built-in synth on one track.
// MainView owns the song, so it hands over the screen's files and takes the window's commands.
class SynthWindow : public juce::DocumentWindow
{
public:
    using Resource = std::optional<juce::WebBrowserComponent::Resource>;

    SynthWindow (const juce::String& track,
                 std::function<Resource (const juce::String& path)> resource,
                 std::function<void (const juce::String& command, const juce::var& args)> command,
                 std::function<void()> closed);

    const juce::String& track() const       { return trackId; }
    void showTrack (const juce::String& track)   { trackId = track; }

    void emit (const juce::String& event, const juce::var& value);

    // this deletes the window, so it's up to whoever is told
    void closeButtonPressed() override      { closed(); }

private:
    juce::String trackId;
    juce::WebBrowserComponent* browser = nullptr;       // the window's content, which owns it
    std::function<void()> closed;
};
