#pragma once
#include <juce_gui_extra/juce_gui_extra.h>
#include "MicCalibration.h"
#include "NoteListener.h"
#include "PluginWindow.h"
#include "Song.h"
#include "SynthWindow.h"

class SongFolders;

// The window contents: a web view showing the screen, wired to the song.
class MainView : public juce::Component,
                 private juce::Timer
{
public:
    MainView();

    // Runs `then` straight away, or after asking about unsaved changes.
    void ifSafeToDiscard (std::function<void()> then);

    void resized() override;

private:
    void handle (const juce::String& command, const juce::var& args);
    void chooseFile (const juce::String& title, const juce::String& pattern, bool saving,
                     std::function<void (juce::File)>, const juce::String& suggestedName = {});
    void exportSong (const juce::File&, const juce::String& name, const juce::String& format);   // wav, flac or mp3
    void reportLoudness (const juce::File&);
    void checkForUpdate();
    void save (std::function<void()> then);
    void report (const std::function<void()>& action);   // runs it, shows any error
    void attempt (const std::function<void()>&);    // shows any error on screen
    void sendState();
    void runFromScreen (const juce::String& command, const juce::var& args);   // from the main screen or the synth window
    void openSynth (const juce::String& track);     // the synth window for a track's synth, throws if it has none
    void sendSynth();       // the synth's knobs to the synth window, which closes if its track or synth is gone
    void sendSongs();       // every song in the songs folder, newest first, and the home screen folders
    void changeSongFolders (const std::function<void (SongFolders&)>&);     // then sends the list again
    void showAudioSettings();
    void useDefaultAudio();
    void calibrateMicrophone();
    void toggleNoteListener();
    void timerCallback() override;
    void autosave();
    void recover();         // the unsaved song from before a crash
    void askToRecover();

    std::optional<juce::WebBrowserComponent::Resource> resource (const juce::String& path);
    juce::WebBrowserComponent::Options browserOptions();

    std::unique_ptr<hforge::te::Engine> engine { hforge::makeEngine ("HForge", std::make_unique<AppUI>()) };
    hforge::Song song { *engine };
    juce::WebBrowserComponent browser;
    std::unique_ptr<hforge::MicCalibration> calibration;    // the last measuring, kept until the next one
    std::unique_ptr<NoteListener> noteListener;             // there while the note popup is open
    std::unique_ptr<juce::FileChooser> chooser;
    juce::uint32 lastAutosave = juce::Time::getMillisecondCounter();
    std::unique_ptr<SynthWindow> synthWindow;               // there while the synth maker is open, last so it goes first
};
