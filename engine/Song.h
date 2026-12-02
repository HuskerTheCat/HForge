#pragma once
#include "Engine.h"
#include "Levels.h"

namespace hforge
{
    // The engine's default does nothing for long jobs, so renders would never run.
    struct EngineUI : te::UIBehaviour
    {
        void runTaskWithProgressBar (te::ThreadPoolJobWithProgress&) override;
    };

    // An engine set up the way HForge needs it.
    std::unique_ptr<te::Engine> makeEngine (const juce::String& name,
                                            std::unique_ptr<te::UIBehaviour> = std::make_unique<EngineUI>());

    // start and length are in beats from now
    struct PreviewNote { int pitch; double start, length; int velocity; };

    // Owns the one open song and everything to do with files.
    class Song : private juce::Timer
    {
    public:
        explicit Song (te::Engine&);
        ~Song() override;

        te::Edit& edit() const                  { return *current; }
        Levels& levels()                        { return meters; }
        juce::File file() const                 { return songFile; }
        juce::String name() const;
        bool hasUnsavedChanges() const          { return unsaved; }
        int timesLoaded() const                 { return loads; }      // goes up with every song opened or started
        void markChanged()                      { unsaved = true; }

        // clips copied with Ctrl+C or Ctrl+X, so they can be pasted even after the originals are gone.
        // Emptied when another song opens, since a copied audio clip points into its own song's folder.
        std::vector<juce::ValueTree>& clipboard() { return copied; }

        void createNew();
        void open (const juce::File&);
        void save();                            // throws if it has no file yet
        void saveAs (const juce::File&);        // makes <chosen folder>/<name>/<name>.hforge
        void rename (const juce::String&);      // renames the song's folder and file; throws if it has no file yet

        // For crash recovery of a song that was never saved: write a copy somewhere else without
        // touching this song, and later load that copy back as a still unsaved song.
        void saveCopy (const juce::File&);
        void restore (const juce::File&);

        // A template is the song's setup (tracks, sounds, effects, tempo) saved to start new songs from,
        // opened again with restore. Audio clips can't come along, they point into the song's own folder.
        void saveTemplate (const juce::File&);

        void importMidi (const juce::File&);    // one new track per MIDI track
        // How a bounce is made: the bit depth and sample rate (MP3 ignores the bit depth), and whether to
        // render only the loop region instead of the whole song. Throws if the loop is asked for but off.
        struct ExportOptions { int bitDepth = 24; double sampleRate = 44100.0; bool loopOnly = false; };

        void exportWav (const juce::File&, const ExportOptions& = {});
        void exportFlac (const juce::File&, const ExportOptions& = {});
        void exportMp3 (const juce::File&, const ExportOptions& = {});     // throws if lib/libmp3lame.dll is missing
        void exportMidi (const juce::File&);    // every track's notes in one .mid file
        void exportStems (const juce::File&);   // a folder with one WAV per track that has clips

        double endBeat() const;                 // where the last clip stops

        // section markers (Verse, Chorus...), MARKER children with beat and name.
        // Kept in the edit's own state so they get saved and undone along with everything else.
        juce::ValueTree markers() const;

        te::AudioTrack& addTrack (const juce::String& instrument);
        te::AudioTrack& addAudioTrack();        // no instrument, it plays sound files

        // Sends some of the track to a shared bus (0 is a reverb, 1 is a delay), 0 to 1. The first send to a
        // bus makes the bus's own track, which plays it. 0 turns the send off.
        void setSend (te::AudioTrack&, int bus, float amount);

        // Copies the file into the song's audio folder and puts it on the track, or on a new audio track
        // when the track is null. The song has to be saved first so there's a folder to copy into.
        // When the file's own tempo is given (more than 0) it's stretched to the song's tempo and follows it.
        te::WaveAudioClip& importAudio (te::AudioTrack*, const juce::File&, double startBeat, double fileBpm);

        // Records the default microphone onto the track from the playhead until stopRecording,
        // which turns the take into a clip. Like importAudio it needs the song saved, the take
        // goes into the song's audio folder.
        void startRecording (te::AudioTrack&);
        // Bars of clicks before a take starts, 0 for none, 2 at most. It's a setting of the app, not of one song,
        // so it's kept in the settings file and comes back after a restart.
        int countIn() const;
        void setCountIn (int bars);
        void stopRecording();
        juce::String recordingTrack() const;    // id of the track being recorded, empty when not recording
        float micLevel();                       // how loud the microphone got since the last call, in dB (-100 is silent)

        // Freezing renders the track's sound (instrument and effects, not volume and pan) to a file in the
        // song's freeze folder and plays that instead, which saves CPU. Unfreezing brings the live track back.
        // Freezing needs the song saved so there's a folder; both throw when they can't.
        void freezeTrack (te::AudioTrack&);
        void unfreezeTrack (te::AudioTrack&);

        // plays notes in time without the song running, so you can hear what you're clicking
        void preview (te::AudioTrack&, const std::vector<PreviewNote>&);

    private:
        struct PreviewEvent { double ms; juce::MidiMessage message; };

        void timerCallback() override;
        void stopPreview();
        void replaceEdit (std::unique_ptr<te::Edit>, const juce::File&);
        void keepFreezesWithSong();
        void render (const juce::File&, juce::AudioFormat&, const ExportOptions&, int quality = 0);
        void renderTo (const juce::File&, const std::function<void (te::Renderer::Parameters&)>& adjust);
        void stopListening();

        te::Engine& engine;
        std::unique_ptr<te::Edit> current;
        Levels meters;                          // after the edit, so it stops listening first
        juce::File songFile;
        te::WaveInputDevice* listeningTo = nullptr;     // the microphone while recording
        te::LevelMeasurer::Client micClient;
        std::vector<juce::ValueTree> copied;
        te::AudioTrack::Ptr previewTrack;
        std::vector<PreviewEvent> upcoming;     // in the order they're due
        juce::Array<int> sounding;
        double previewStarted = 0;
        bool unsaved = false;
        int loads = 0;
        juce::String recordedTrack;                     // the track being recorded onto
        std::set<juce::String> clipsBeforeTake;         // ids of the clips on it when recording started
    };

    // A take recorded right on top of an older clip on the track (the ones in `before` are the older
    // ones, by id) goes into that clip as another take and the new clip goes away, so you can flip
    // between takes instead of the new one covering the old.
    void keepAsTakes (te::AudioTrack&, const std::set<juce::String>& before);
    int numTakes (te::WaveAudioClip&);          // 0 until a second take is recorded
    int currentTake (te::WaveAudioClip&);
    void selectTake (te::WaveAudioClip&, int take);
}
