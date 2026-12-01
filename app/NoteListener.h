#pragma once
#include "HumNotes.h"
#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_gui_basics/juce_gui_basics.h>

// Listens to the microphone and shows the note it hears in a small window that floats over the app
// and lets clicks through, with a clickable strip under it for the settings and for humming notes into
// the song. Listening lasts as long as this object does.
class NoteListener : private juce::AudioIODeviceCallback,
                     private juce::Timer
{
public:
    struct Hooks
    {
        // The song beat that was playing `secondsAgo` ago, or nothing when the song isn't playing.
        std::function<std::optional<double> (double secondsAgo)> beatHeard;

        // The notes hummed since humming was switched on: { notes, snapKey, grid }.
        std::function<void (const juce::var&)> hummed;
    };

    // The microphone has to be switched on already, throws when the audio device has no input.
    // The popup floats over `app`, the window it belongs to.
    NoteListener (juce::AudioDeviceManager&, juce::Component& app, Hooks);
    ~NoteListener() override;

private:
    class Overlay;
    class Panel;

    struct Settings
    {
        int smoothing = 8;          // readings the note shown is the middle of, 20 a second
        bool snapToKey = true;      // hummed notes go to the song's key, otherwise to the nearest key
        double grid = 0.25;         // beats, hummed notes start and end on it
    };

    void audioDeviceIOCallbackWithContext (const float* const* inputs, int numInputs, float* const* outputs,
                                           int numOutputs, int numSamples,
                                           const juce::AudioIODeviceCallbackContext&) override;
    void audioDeviceAboutToStart (juce::AudioIODevice*) override;
    void audioDeviceStopped() override {}
    void timerCallback() override;

    void humToggled (bool on);
    void sendHummed();      // hands over the notes heard so far, if any
    void hum (std::optional<double> pitch);     // one reading while humming is on

    static constexpr int window = 2048;     // about 45 ms, enough for the lowest voice notes

    juce::AudioDeviceManager& devices;
    Hooks hooks;
    Settings settings;
    std::unique_ptr<Overlay> overlay;
    std::unique_ptr<Panel> panel;
    hforge::HumNotes humming;
    bool humOn = false;
    bool wasPlaying = false;                // the song was playing at the last reading
    juce::String humResult;                 // what the last humming added, shown in the strip
    juce::SpinLock lock;
    std::array<float, window> latest {};    // the newest sound, oldest first
    std::atomic<double> sampleRate { 44100.0 };
};
