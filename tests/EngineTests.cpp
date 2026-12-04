#include "Commands.h"
#include "Automation.h"
#include "HumNotes.h"
#include "Instruments.h"
#include "Loudness.h"
#include "Version.h"
#include "Loops.h"
#include "PitchDetector.h"
#include "Plugins.h"
#include "Samples.h"
#include "Synths.h"
#include "SongState.h"
#include <iostream>

using namespace hforge;

namespace
{
    int failures = 0;

    void check (bool ok, const char* what)
    {
        if (! ok) { ++failures; std::cout << "FAIL: " << what << std::endl; }
        else      { std::cout << "ok:   " << what << std::endl; }
    }

    template <typename Fn>
    bool throws (Fn&& fn)
    {
        try { fn(); } catch (const std::exception&) { return true; }
        return false;
    }

    juce::var json (const juce::String& text)
    {
        auto v = juce::JSON::parse (text);
        jassert (! v.isVoid());
        return v;
    }

    void run (Song& song, const char* name, const juce::String& args = "{}")
    {
        runCommand (song, name, json (args));
    }

    juce::var tracks (Song& s)                  { return songState (s)["tracks"]; }
    juce::var clips (Song& s, int track)        { return tracks (s)[track]["clips"]; }
    juce::String q (const juce::var& id)        { return "\"" + id.toString() + "\""; }
    bool near (const juce::var& a, double b)    { return std::abs ((double) a - b) < 0.001; }

    juce::AudioBuffer<float> audio (const juce::File& file)
    {
        juce::AudioFormatManager formats;
        formats.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
        juce::AudioBuffer<float> buffer;

        if (reader != nullptr)
        {
            buffer.setSize ((int) reader->numChannels, (int) reader->lengthInSamples);
            reader->read (&buffer, 0, buffer.getNumSamples(), 0, true, true);
        }

        return buffer;
    }

    // how different two renders are, 0 means identical
    float difference (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b)
    {
        const int length = std::min (a.getNumSamples(), b.getNumSamples());
        float most = 0.0f;

        for (int channel = 0; channel < std::min (a.getNumChannels(), b.getNumChannels()); ++channel)
            for (int i = 0; i < length; ++i)
                most = std::max (most, std::abs (a.getSample (channel, i) - b.getSample (channel, i)));

        return most;
    }

    float peak (const juce::File& file)
    {
        juce::AudioFormatManager formats;
        formats.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));

        if (reader == nullptr)
            return -1.0f;

        juce::AudioBuffer<float> buffer ((int) reader->numChannels, (int) reader->lengthInSamples);
        reader->read (&buffer, 0, buffer.getNumSamples(), 0, true, true);
        return buffer.getMagnitude (0, buffer.getNumSamples());
    }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceRunning;

    // the plugin scan starts a copy of this program to load each plugin in
    juce::StringArray args;
    for (int i = 1; i < argc; ++i)
        args.add (argv[i]);

    if (te::PluginManager::startChildProcessPluginScan (args.joinIntoString (" ")))
    {
        juce::MessageManager::getInstance()->runDispatchLoop();
        return 0;
    }

    auto engine = makeEngine ("HForgeTests");
    engine->getPluginManager().knownPluginList.clear();     // the last run's scan is remembered and would add to the lists
    Song song (*engine);

    auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory)
                   .getChildFile ("hforge-tests-" + juce::String (juce::Time::currentTimeMillis()));      // one per run, so runs at the same time don't wipe each other's files
    dir.deleteRecursively();
    dir.createDirectory();

    check (instrumentProblems().isEmpty() && instruments().size() > 200, "instruments load");
    {
        // a 220 Hz tone with a bit of 2nd harmonic, like a voice
        std::vector<float> tone (2048), hiss (2048);
        juce::Random random (1);
        for (int i = 0; i < 2048; ++i)
        {
            const double t = i / 44100.0;
            tone[i] = (float) (0.3 * std::sin (juce::MathConstants<double>::twoPi * 220.0 * t)
                               + 0.1 * std::sin (juce::MathConstants<double>::twoPi * 440.0 * t));
            hiss[i] = random.nextFloat() * 0.6f - 0.3f;
        }

        const auto pitch = detectPitch (tone.data(), 2048, 44100.0);
        check (pitch && std::abs (*pitch - 220.0f) < 1.0f, "pitch detector finds 220 Hz");
        check (pitch && nearestNote (midiOf (*pitch)).midi == 57 && noteName (57) == "A3", "220 Hz is A3");
        check (! detectPitch (hiss.data(), 2048, 44100.0), "pitch detector ignores noise");
        check (! detectPitch (std::vector<float> (2048).data(), 2048, 44100.0), "pitch detector ignores silence");

        // humming: C for two beats with a wobble, a gap, then D for one beat, a reading every tenth of a beat
        HumNotes humming;
        double beat = 0;
        for (int i = 0; i < 20; ++i, beat += 0.1)
            humming.add (beat, 60.0 + (i % 2 ? 0.3 : -0.3));
        for (int i = 0; i < 5; ++i, beat += 0.1)
            humming.add (beat, std::nullopt);
        for (int i = 0; i < 10; ++i, beat += 0.1)
            humming.add (beat, 62.0);
        for (int i = 0; i < 2; ++i, beat += 0.1)       // a squeak is not a note
            humming.add (beat, 70.0);
        const auto heard = humming.take();
        check (heard.size() == 2 && std::abs (heard[0].pitch - 60.0) < 0.1 && std::abs (heard[0].start) < 0.01
                 && std::abs (heard[0].length - 2.0) < 0.15 && std::abs (heard[1].pitch - 62.0) < 0.1
                 && std::abs (heard[1].start - 2.5) < 0.01,
               "humming becomes notes");
        check (nearestKeyNote (61.4, 0, false) == 62 && nearestKeyNote (64.2, 0, false) == 64
                 && nearestKeyNote (63.1, 0, true) == 63 && nearestKeyNote (60.9, 0, false) == 60,
               "hummed pitch snaps to the key");
    }

    const juce::String font = "GeneralUser-GS.sf2:";
    const auto organ = font + "0:19";

    check (tracks (song).size() == 0, "new song is empty");
    check (throws ([&] { song.exportWav (dir.getChildFile ("empty.wav")); }), "exporting an empty song errors");
    check (throws ([&] { run (song, "nope"); }), "unknown command errors");
    check (throws ([&] { run (song, "addTrack", R"({"instrument":"Kazoo"})"); }), "unknown instrument errors");

    song.createNew();
    run (song, "addTrack", "{\"instrument\":\"" + organ + "\"}");
    const auto track = q (tracks (song)[0]["id"]);
    check (tracks (song).size() == 1 && tracks (song)[0]["instrument"] == organ, "add track");

    {
        // a track and its clips are named after the instrument until the user renames them
        const auto other = instruments()[organ == instruments()[0].id ? 1 : 0].id;
        run (song, "addTrack", "{\"instrument\":\"" + organ + "\"}");
        const auto named = q (tracks (song)[1]["id"]);
        run (song, "addClip", "{\"track\":" + named + ",\"start\":0,\"length\":4}");
        run (song, "setTrack", "{\"track\":" + named + ",\"instrument\":\"" + other + "\"}");
        check (tracks (song)[1]["name"] != tracks (song)[0]["name"] && clips (song, 1)[0]["name"] == tracks (song)[1]["name"],
               "track and clip follow a new instrument");

        run (song, "setClip", "{\"clip\":" + q (clips (song, 1)[0]["id"]) + ",\"name\":\"Verse\"}");
        run (song, "setTrack", "{\"track\":" + named + ",\"name\":\"Lead\"}");
        run (song, "setTrack", "{\"track\":" + named + ",\"instrument\":\"" + organ + "\"}");
        check (tracks (song)[1]["name"] == "Lead" && clips (song, 1)[0]["name"] == "Verse", "renamed track and clip keep their names");
        run (song, "removeTrack", "{\"track\":" + named + "}");
    }

    run (song, "addClip", "{\"track\":" + track + ",\"start\":0,\"length\":4}");
    auto clip = q (clips (song, 0)[0]["id"]);
    run (song, "addNotes", "{\"clip\":" + clip + ",\"notes\":[{\"pitch\":60,\"start\":0.1,\"length\":1,\"velocity\":100}]}");
    check (clips (song, 0)[0]["notes"].size() == 1, "add note");

    run (song, "quantize", "{\"clip\":" + clip + ",\"indices\":[],\"grid\":0.25}");
    check (near (clips (song, 0)[0]["notes"][0]["start"], 0.0), "quantize snaps");

    run (song, "undo");
    check (near (clips (song, 0)[0]["notes"][0]["start"], 0.1), "undo");
    run (song, "redo");
    check (near (clips (song, 0)[0]["notes"][0]["start"], 0.0), "redo");

    run (song, "resizeClip", "{\"clip\":" + clip + ",\"length\":16,\"repeat\":true}");
    check (near (clips (song, 0)[0]["length"], 16) && near (clips (song, 0)[0]["loop"], 0)
             && clips (song, 0)[0]["notes"].size() == 4 && near (clips (song, 0)[0]["notes"][3]["start"], 12),
           "stretching repeats the notes");

    run (song, "setSong", R"({"loopStart":4,"loopEnd":8})");
    run (song, "setSong", R"({"bpm":170})");
    check (near (songState (song)["loopStart"], 4) && near (songState (song)["loopEnd"], 8), "tempo change keeps the loop region");
    check (near (songState (song)["bpm"], 170)
             && near (clips (song, 0)[0]["start"], 0) && near (clips (song, 0)[0]["length"], 16),
           "tempo change keeps clips on their beats");

    run (song, "duplicateClip", "{\"clip\":" + clip + "}");
    check (clips (song, 0).size() == 2 && near (clips (song, 0)[1]["start"], 16)
             && clips (song, 0)[1]["id"] != clips (song, 0)[0]["id"]
             && clips (song, 0)[1]["notes"].size() == 4,
           "duplicate goes right after");

    const auto copy = q (clips (song, 0)[1]["id"]);
    const juce::String note = ",\"notes\":[{\"pitch\":72,\"start\":1,\"length\":1,\"velocity\":100}]}}";
    run (song, "batch", "{\"commands\":[{\"command\":\"addNotes\",\"args\":{\"clip\":" + clip + note
           + ",{\"command\":\"addNotes\",\"args\":{\"clip\":" + copy + note + "]}");
    check (clips (song, 0)[0]["notes"].size() == 5 && clips (song, 0)[1]["notes"].size() == 5, "a batch runs every command");
    run (song, "undo");
    check (clips (song, 0)[0]["notes"].size() == 4 && clips (song, 0)[1]["notes"].size() == 4, "and one undo takes all of it back");

    run (song, "splitClip", "{\"clip\":" + clip + ",\"beat\":8}");
    check (clips (song, 0).size() == 3 && near (clips (song, 0)[0]["length"], 8)
             && near (clips (song, 0)[1]["start"], 8), "split");
    check (throws ([&] { run (song, "splitClip", "{\"clip\":" + clip + ",\"beat\":99}"); }), "split outside clip errors");

    run (song, "pasteClip", "{\"clip\":" + clip + ",\"track\":" + track + ",\"start\":32}");
    check (clips (song, 0).size() == 4 && near (clips (song, 0)[3]["start"], 32), "paste lands where asked");
    run (song, "undo");
    check (clips (song, 0).size() == 3, "undo takes the paste back");

    // arranging: each command is undone with one undo
    const auto second = q (clips (song, 0)[1]["id"]);
    const auto third = q (clips (song, 0)[2]["id"]);

    run (song, "trimClip", "{\"clip\":" + clip + ",\"start\":2}");
    check (near (clips (song, 0)[0]["start"], 2) && near (clips (song, 0)[0]["length"], 6)
             && near (clips (song, 0)[0]["offset"], 2), "trimming the left edge keeps the end and the notes in place");
    check (throws ([&] { run (song, "trimClip", "{\"clip\":" + clip + ",\"start\":8}"); }), "trimming past the end errors");
    run (song, "undo");
    check (near (clips (song, 0)[0]["start"], 0) && near (clips (song, 0)[0]["length"], 8), "undo takes the trim back");

    run (song, "addClip", "{\"track\":" + track + ",\"start\":40,\"length\":4}");
    const auto fresh = q (clips (song, 0)[3]["id"]);
    run (song, "addNotes", "{\"clip\":" + fresh + ",\"notes\":[{\"pitch\":60,\"start\":0,\"length\":1,\"velocity\":100}]}");
    run (song, "trimClip", "{\"clip\":" + fresh + ",\"start\":36,\"repeat\":true}");
    check (near (clips (song, 0)[3]["start"], 36) && near (clips (song, 0)[3]["length"], 8)
             && near (clips (song, 0)[3]["offset"], 0) && clips (song, 0)[3]["notes"].size() == 2
             && near (clips (song, 0)[3]["notes"][0]["start"], 0) && near (clips (song, 0)[3]["notes"][1]["start"], 4),
           "a note clip stretches left by repeating its notes");
    run (song, "trimClip", "{\"clip\":" + fresh + ",\"start\":35,\"repeat\":false}");
    check (near (clips (song, 0)[3]["start"], 35) && clips (song, 0)[3]["notes"].size() == 2
             && near (clips (song, 0)[3]["notes"][0]["start"], 1), "without repeat the notes just slide right");
    run (song, "resizeClip", "{\"clip\":" + fresh + ",\"length\":12,\"repeat\":false}");
    check (near (clips (song, 0)[3]["length"], 12) && clips (song, 0)[3]["notes"].size() == 2, "stretching right without repeat");
    run (song, "resizeClip", "{\"clip\":" + fresh + ",\"length\":18,\"repeat\":true}");
    check (clips (song, 0)[3]["notes"].size() == 4, "stretching right repeats the notes");
    run (song, "resizeClip", "{\"clip\":" + fresh + ",\"length\":10,\"repeat\":false}");
    check (near (clips (song, 0)[3]["length"], 10) && clips (song, 0)[3]["notes"].size() == 2,
           "making a clip shorter cuts off the notes past the end");
    for (int i = 0; i < 7; ++i)
        run (song, "undo");
    check (clips (song, 0).size() == 3, "undo takes the new clip and its stretching back");

    run (song, "setClip", "{\"clip\":" + clip + ",\"name\":\"Verse\"}");
    check (clips (song, 0)[0]["name"] == "Verse", "rename a clip");
    run (song, "undo");

    run (song, "moveClips", "{\"clips\":[{\"clip\":" + second + ",\"track\":" + track + ",\"start\":40},"
                            "{\"clip\":" + third + ",\"track\":" + track + ",\"start\":48}]}");
    check (near (clips (song, 0)[1]["start"], 40) && near (clips (song, 0)[2]["start"], 48), "move several clips");
    run (song, "undo");
    check (near (clips (song, 0)[1]["start"], 8) && near (clips (song, 0)[2]["start"], 16), "one undo moves them all back");

    run (song, "pasteClips", "{\"clips\":[{\"clip\":" + clip + ",\"track\":" + track + ",\"start\":100},"
                             "{\"clip\":" + second + ",\"track\":" + track + ",\"start\":110}]}");
    check (clips (song, 0).size() == 5, "paste several clips");
    run (song, "undo");

    run (song, "removeClips", "{\"clips\":[{\"clip\":" + second + "},{\"clip\":" + third + "}]}");
    check (clips (song, 0).size() == 1, "remove several clips");
    check (throws ([&] { run (song, "removeClips", "{\"clips\":[{\"clip\":" + clip + "},{\"clip\":" + second + "}]}"); })
             && clips (song, 0).size() == 1, "a gone clip in the list changes nothing");
    run (song, "undo");
    check (clips (song, 0).size() == 3, "one undo brings them all back");

    // a clip put down over others cuts them, so nothing hides underneath
    run (song, "pasteClip", "{\"clip\":" + clip + ",\"track\":" + track + ",\"start\":4}");
    check (clips (song, 0).size() == 4 && near (clips (song, 0)[0]["length"], 4) && near (clips (song, 0)[1]["start"], 4)
             && near (clips (song, 0)[2]["start"], 12) && near (clips (song, 0)[2]["length"], 4),
           "pasting over clips cuts them back");
    run (song, "undo");
    check (clips (song, 0).size() == 3 && near (clips (song, 0)[0]["length"], 8) && near (clips (song, 0)[1]["start"], 8),
           "one undo puts the cut clips back");
    run (song, "moveClip", "{\"clip\":" + second + ",\"track\":" + track + ",\"start\":20}");
    check (clips (song, 0).size() == 4 && near (clips (song, 0)[1]["start"], 16) && near (clips (song, 0)[1]["length"], 4)
             && near (clips (song, 0)[3]["start"], 28), "moving onto a clip splits it around the moved one");
    run (song, "undo");

    // cut and paste: the copy is kept, so it pastes after the clips are deleted
    run (song, "copyClips", "{\"clips\":[{\"clip\":" + second + "},{\"clip\":" + third + "}]}");
    run (song, "removeClips", "{\"clips\":[{\"clip\":" + second + "},{\"clip\":" + third + "}]}");
    run (song, "pasteCopied", "{\"clips\":[{\"track\":" + track + ",\"start\":40},{\"track\":" + track + ",\"start\":48}]}");
    check (clips (song, 0).size() == 3 && near (clips (song, 0)[1]["start"], 40) && near (clips (song, 0)[2]["start"], 48)
             && clips (song, 0)[2]["notes"].size() > 0, "paste works after the copied clips are deleted");
    check (throws ([&] { run (song, "pasteCopied", "{\"clips\":[{\"track\":" + track + ",\"start\":60}]}"); }),
           "pasting a different number of clips than were copied errors");
    run (song, "undo");
    run (song, "undo");
    check (clips (song, 0).size() == 3 && near (clips (song, 0)[1]["start"], 8), "undo takes the cut and paste back");

    run (song, "joinClips", "{\"clips\":[{\"clip\":" + second + "},{\"clip\":" + clip + "}]}");
    check (clips (song, 0).size() == 2 && near (clips (song, 0)[0]["start"], 0) && near (clips (song, 0)[0]["length"], 16)
             && clips (song, 0)[0]["notes"].size() == 4 && near (clips (song, 0)[0]["notes"][2]["start"], 8),
           "join glues clips into the first one");
    check (throws ([&] { run (song, "joinClips", "{\"clips\":[{\"clip\":" + clip + "}]}"); }), "joining one clip errors");
    run (song, "undo");
    check (clips (song, 0).size() == 3 && near (clips (song, 0)[0]["length"], 8), "undo takes the join back");

    run (song, "addMarker", R"({"beat":0,"name":"Intro"})");
    run (song, "addMarker", R"({"beat":16,"name":"Verse"})");
    run (song, "setMarker", R"({"marker":1,"beat":8,"name":"Chorus"})");
    check (songState (song)["markers"].size() == 2 && near (songState (song)["markers"][1]["beat"], 8)
             && songState (song)["markers"][1]["name"] == "Chorus", "add and change markers");
    run (song, "removeMarker", R"({"marker":0})");
    check (songState (song)["markers"].size() == 1, "remove a marker");
    run (song, "undo");
    check (songState (song)["markers"].size() == 2 && songState (song)["markers"][0]["name"] == "Intro", "undo brings the marker back");
    check (throws ([&] { run (song, "removeMarker", R"({"marker":5})"); }), "a gone marker errors");

    run (song, "setTrack", "{\"track\":" + track + ",\"volume\":-6,\"mute\":true,\"name\":\"Pads\"}");
    check (tracks (song)[0]["name"] == "Pads" && (bool) tracks (song)[0]["mute"]
             && near (tracks (song)[0]["volume"], -6), "track settings");
    run (song, "setTrack", "{\"track\":" + track + ",\"mute\":false}");

    run (song, "seek", R"({"beat":6})");
    check (near (transportState (song)["beat"], 6), "seek moves the playhead");
    run (song, "seek", R"({"beat":0})");

    const auto wav = dir.getChildFile ("out.wav");
    song.exportWav (wav);
    const auto loud = peak (wav);
    check (loud > 0.01f, "export has sound");

    // shared sends: some of the track goes to a reverb bus, which is a track of its own
    run (song, "setSend", "{\"track\":" + track + ",\"bus\":0,\"amount\":0.5}");
    check (tracks (song).size() == 2 && tracks (song)[1]["name"] == "Reverb" && (bool) tracks (song)[1]["isReturn"]
             && ! (bool) tracks (song)[0]["isReturn"] && near (tracks (song)[0]["sends"][0], 0.5)
             && near (tracks (song)[0]["sends"][1], 0), "a send makes its bus track");
    song.exportWav (dir.getChildFile ("send.wav"));
    check (difference (audio (wav), audio (dir.getChildFile ("send.wav"))) > 0.005f, "the send adds reverb to the sound");
    run (song, "setTrack", "{\"track\":" + track + ",\"solo\":true}");
    song.exportWav (dir.getChildFile ("send solo.wav"));
    check (difference (audio (wav), audio (dir.getChildFile ("send solo.wav"))) > 0.005f, "soloing a track keeps its reverb");
    run (song, "setTrack", "{\"track\":" + track + ",\"solo\":false}");
    run (song, "setSend", "{\"track\":" + track + ",\"bus\":0,\"amount\":0.25}");
    check (tracks (song).size() == 2 && near (tracks (song)[0]["sends"][0], 0.25), "a second send reuses the bus track");
    run (song, "setSend", "{\"track\":" + track + ",\"bus\":0,\"amount\":0}");
    song.exportWav (dir.getChildFile ("sendoff.wav"));
    check (difference (audio (wav), audio (dir.getChildFile ("sendoff.wav"))) < 0.002f, "send off gives the dry sound back");
    check (throws ([&] { run (song, "setSend", "{\"track\":" + q (tracks (song)[1]["id"]) + ",\"bus\":0,\"amount\":1}"); }),
           "a bus can't send to a bus");
    check (throws ([&] { run (song, "setSend", "{\"track\":" + track + ",\"bus\":5,\"amount\":1}"); }), "no such bus errors");
    run (song, "removeTrack", "{\"track\":" + q (tracks (song)[1]["id"]) + "}");
    check (tracks (song).size() == 1, "the bus track can be removed");

    run (song, "setSong", R"({"masterVolume":-40})");
    song.exportWav (dir.getChildFile ("quiet.wav"));
    check (peak (dir.getChildFile ("quiet.wav")) < loud * 0.1f, "export follows master volume");

    const auto exported = dir.getChildFile ("exported.mid");
    song.exportMidi (exported);
    juce::MidiFile midiFile;
    juce::FileInputStream midiIn (exported);
    int midiNotes = 0;
    if (midiIn.openedOk() && midiFile.readFrom (midiIn))
        for (int t = 0; t < midiFile.getNumTracks(); ++t)
            for (auto* event : *midiFile.getTrack (t))
                midiNotes += event->message.isNoteOn() ? 1 : 0;
    check (midiNotes > 0 && midiFile.getNumTracks() == 1 + (int) tracks (song).size(), "midi export has the notes, a MIDI track for each track");

    const auto stems = dir.getChildFile ("stems");
    song.exportStems (stems);
    const auto stemFiles = stems.findChildFiles (juce::File::findFiles, false, "*.wav");
    float loudestStem = 0;
    for (const auto& stem : stemFiles)
        loudestStem = std::max (loudestStem, peak (stem));
    check (! stemFiles.isEmpty() && stemFiles.size() <= (int) tracks (song).size() && loudestStem > 0.0003f,     // the master is at -40 dB here
           "stems are a wav per track with sound");

    const auto templateFile = dir.getChildFile ("Templates/Starter.template");
    const auto setup = juce::JSON::toString (tracks (song));
    song.saveTemplate (templateFile);
    song.createNew();
    song.restore (templateFile);
    check (juce::JSON::toString (tracks (song)) == setup && song.file() == juce::File() && song.hasUnsavedChanges(),
           "a template opens as a new unsaved song with the same tracks");

    song.saveAs (dir.getChildFile ("My Song.hforge"));
    check (dir.getChildFile ("My Song/My Song.hforge").existsAsFile(), "save makes a project folder");
    check (! song.hasUnsavedChanges(), "saved song is clean");

    const auto before = juce::JSON::toString (tracks (song));
    const int loadedBefore = songState (song)["loaded"];
    song.createNew();
    song.open (dir.getChildFile ("My Song/My Song.hforge"));
    check (juce::JSON::toString (tracks (song)) == before, "reopen gives the same song");
    check ((int) songState (song)["loaded"] > loadedBefore, "the screen can tell another song was opened");
    check (songState (song)["markers"].size() == 2 && songState (song)["markers"][1]["name"] == "Chorus", "markers get saved");
    song.rename ("Renamed");
    check (song.name() == "Renamed" && dir.getChildFile ("Renamed/Renamed.hforge").existsAsFile()
             && ! dir.getChildFile ("My Song").exists(), "renaming moves the song's folder and file");
    check (throws ([&] { song.rename ("  "); }), "a blank name errors");
    song.save();
    check (dir.getChildFile ("Renamed/Renamed.hforge").existsAsFile(), "and it saves under the new name");

    // the picker only warns about the file picked, and a song lives in a folder of its own one level down
    song.createNew();
    check (throws ([&] { song.saveAs (dir.getChildFile ("Renamed.hforge")); }) && song.file() == juce::File(),
           "save as won't overwrite another song with the same name");

    // track tools
    song.createNew();
    for (auto n : { "0:19", "0:0", "0:40" })
        run (song, "addTrack", "{\"instrument\":\"" + font + n + "\"}");
    const auto firstTrack = q (tracks (song)[0]["id"]);
    const auto firstColour = tracks (song)[0]["color"].toString();
    check (firstColour.startsWith ("#") && firstColour != tracks (song)[1]["color"].toString(), "tracks get their own colours");
    run (song, "addClip", "{\"track\":" + firstTrack + ",\"start\":0,\"length\":4}");
    run (song, "moveTrack", "{\"track\":" + firstTrack + ",\"index\":2}");
    check (q (tracks (song)[2]["id"]) == firstTrack && tracks (song)[2]["color"].toString() == firstColour, "move a track, it keeps its colour");
    run (song, "moveTrack", "{\"track\":" + firstTrack + ",\"index\":0}");
    check (q (tracks (song)[0]["id"]) == firstTrack, "move a track to the top");
    check (throws ([&] { run (song, "moveTrack", "{\"track\":" + firstTrack + ",\"index\":3}"); }), "moving past the last row errors");
    run (song, "undo");
    check (q (tracks (song)[2]["id"]) == firstTrack, "undo moves it back");
    run (song, "undo");
    run (song, "duplicateTrack", "{\"track\":" + firstTrack + "}");
    check (tracks (song).size() == 4 && tracks (song)[1]["instrument"] == tracks (song)[0]["instrument"]
             && clips (song, 1).size() == 1 && tracks (song)[1]["id"] != tracks (song)[0]["id"],
           "duplicate a track with its sound and clips, right below");
    run (song, "undo");
    check (tracks (song).size() == 3, "undo takes the copy away");
    run (song, "setTrack", "{\"track\":" + firstTrack + ",\"color\":\"#123456\"}");
    check (tracks (song)[0]["color"] == "#123456", "pick a track colour");
    check (throws ([&] { run (song, "setTrack", "{\"track\":" + firstTrack + ",\"color\":\"blue\"}"); }), "a bad colour errors");

    // folders
    run (song, "addFolder");
    auto folders = [&] { return songState (song)["folders"]; };
    const auto folder = q (folders()[0]["id"]);
    check (folders().size() == 1 && (int) folders()[0]["at"] == 3, "add a folder below the tracks");
    run (song, "putInFolder", "{\"track\":" + firstTrack + ",\"folder\":" + folder + "}");
    check (q (tracks (song)[2]["id"]) == firstTrack && q (tracks (song)[2]["folder"]) == folder
             && (int) folders()[0]["at"] == 2, "put a track in a folder");
    run (song, "setFolder", "{\"folder\":" + folder + ",\"name\":\"Keys\",\"mute\":true}");
    check (folders()[0]["name"] == "Keys" && (bool) folders()[0]["mute"], "rename and mute a folder");
    run (song, "putInFolder", "{\"track\":" + firstTrack + ",\"folder\":\"\"}");
    check (tracks (song)[2]["folder"].toString().isEmpty() && q (tracks (song)[2]["id"]) == firstTrack, "take a track out of its folder");
    check (throws ([&] { run (song, "putInFolder", "{\"track\":" + firstTrack + ",\"folder\":\"\"}"); }), "taking out a track that's in no folder errors");
    run (song, "undo");
    run (song, "removeFolder", "{\"folder\":" + folder + ",\"keepTracks\":true}");
    check (folders().size() == 0 && tracks (song).size() == 3 && tracks (song)[2]["folder"].toString().isEmpty(),
           "deleting a folder can keep its tracks");
    run (song, "undo");
    run (song, "removeFolder", "{\"folder\":" + folder + ",\"keepTracks\":false}");
    check (folders().size() == 0 && tracks (song).size() == 2, "or delete them with it");
    run (song, "undo");
    check (folders().size() == 1 && tracks (song).size() == 3, "undo brings the folder back");
    run (song, "moveFolder", "{\"folder\":" + folder + ",\"index\":0}");
    check ((int) folders()[0]["at"] == 0 && q (tracks (song)[0]["id"]) == firstTrack
             && q (tracks (song)[0]["folder"]) == folder, "drag a folder to the top, its tracks go with it");
    run (song, "addFolder");
    const auto empty = q (folders()[1]["id"]);
    run (song, "moveFolder", "{\"folder\":" + empty + ",\"index\":1}");
    check (q (folders()[0]["id"]) == folder && q (folders()[1]["id"]) == empty && (int) folders()[1]["at"] == 1,
           "an empty folder moves too, and lands outside the other folder");
    check (throws ([&] { run (song, "moveFolder", "{\"folder\":" + empty + ",\"index\":9}"); }), "moving a folder off the end errors");

    // tempo and time signature changes
    song.createNew();
    run (song, "addTrack", "{\"instrument\":\"" + organ + "\"}");
    run (song, "addClip", "{\"track\":" + q (tracks (song)[0]["id"]) + ",\"start\":16,\"length\":8}");
    auto state = [&] { return songState (song); };
    check (state()["tempos"].size() == 1 && state()["signatures"].size() == 1, "a song starts with one tempo and one time signature");
    run (song, "setSong", "{\"loopOn\":true,\"loopStart\":16,\"loopEnd\":24}");
    run (song, "addTempo", "{\"beat\":8,\"bpm\":90}");
    check (state()["tempos"].size() == 2 && near (state()["tempos"][1]["beat"], 8) && near (state()["tempos"][1]["bpm"], 90),
           "add a tempo change");
    check (near (clips (song, 0)[0]["start"], 16) && near (clips (song, 0)[0]["length"], 8), "clips stay on their beats");
    check (near (state()["loopStart"], 16) && near (state()["loopEnd"], 24), "and so does the loop");
    run (song, "setTempo", "{\"beat\":8,\"bpm\":150,\"to\":12}");
    check (near (state()["tempos"][1]["beat"], 12) && near (state()["tempos"][1]["bpm"], 150), "change and move a tempo change");
    check (throws ([&] { run (song, "addTempo", "{\"beat\":12,\"bpm\":100}"); }), "two tempo changes on one beat error");
    check (throws ([&] { run (song, "removeTempo", "{\"beat\":0}"); }), "the song's own tempo can't be removed");
    run (song, "removeTempo", "{\"beat\":12}");
    check (state()["tempos"].size() == 1, "remove a tempo change");
    run (song, "undo");
    check (state()["tempos"].size() == 2, "undo brings it back");
    // sliding to the next tempo instead of jumping
    {
        auto seconds = [&] (double beat) { return song.edit().tempoSequence.toTime (te::BeatPosition::fromBeats (beat)).inSeconds(); };
        const auto jumped = seconds (8);
        check (! (bool) state()["tempos"][0]["ramp"], "tempo changes jump by default");
        run (song, "setTempo", "{\"beat\":0,\"ramp\":true}");
        check ((bool) state()["tempos"][0]["ramp"] && std::abs (seconds (8) - jumped) > 0.1, "slide to the next tempo");
        check (near (clips (song, 0)[0]["start"], 16) && near (clips (song, 0)[0]["length"], 8), "clips stay on their beats while it slides");
        run (song, "undo");
        check (! (bool) state()["tempos"][0]["ramp"] && std::abs (seconds (8) - jumped) < 0.001, "undo the slide");
    }

    run (song, "addTimeSig", "{\"beat\":8,\"numerator\":3}");
    check (state()["signatures"].size() == 2 && (int) state()["signatures"][1]["numerator"] == 3, "add a time signature change");
    check (throws ([&] { run (song, "addTimeSig", "{\"beat\":9,\"numerator\":5}"); }), "it has to start on a bar");
    check (throws ([&] { run (song, "addTimeSig", "{\"beat\":10,\"numerator\":5}"); }), "a bar of the one before it, not of the song");
    run (song, "addTimeSig", "{\"beat\":14,\"numerator\":4}");
    check (state()["signatures"].size() == 3, "bars are counted in the signature before");
    run (song, "setTimeSig", "{\"beat\":14,\"numerator\":6}");
    check ((int) state()["signatures"][2]["numerator"] == 6, "change a time signature");
    run (song, "removeTimeSig", "{\"beat\":14}");
    check (state()["signatures"].size() == 2 && throws ([&] { run (song, "removeTimeSig", "{\"beat\":0}"); }),
           "remove one, but not the first");

    // the right half of a split clip starts part way into its notes, they have to stay put too
    song.createNew();
    run (song, "addTrack", "{\"instrument\":\"" + organ + "\"}");
    run (song, "addClip", "{\"track\":" + q (tracks (song)[0]["id"]) + ",\"start\":16,\"length\":8}");
    run (song, "addNotes", "{\"clip\":" + q (clips (song, 0)[0]["id"])
           + ",\"notes\":[{\"pitch\":60,\"start\":6,\"length\":1,\"velocity\":100}]}");
    run (song, "splitClip", "{\"clip\":" + q (clips (song, 0)[0]["id"]) + ",\"beat\":20}");
    run (song, "addTempo", "{\"beat\":8,\"bpm\":200}");
    check (near (clips (song, 0)[1]["start"], 20) && near (clips (song, 0)[1]["offset"], 4),
           "a tempo change keeps the notes of a split clip on their beats");

    // changing the sound, and undoing it
    song.createNew();
    run (song, "addTrack", "{\"instrument\":\"" + organ + "\"}");
    auto t = q (tracks (song)[0]["id"]);
    const auto organName = tracks (song)[0]["name"].toString();
    run (song, "setTrack", "{\"track\":" + t + ",\"instrument\":\"" + font + "0:60\"}");
    check (tracks (song)[0]["instrument"] == font + "0:60" && tracks (song)[0]["name"] != organName,
           "changing the instrument renames the track");
    run (song, "undo");
    check (tracks (song)[0]["instrument"] == organ && tracks (song)[0]["name"] == organName, "undo brings the old sound back");

    // every kind of sound actually plays, drum kits too
    for (auto& id : { font + "0:0", font + "0:60", font + "0:33", font + "128:0" })
    {
        song.createNew();
        run (song, "addTrack", "{\"instrument\":\"" + id + "\"}");
        const auto tr = q (tracks (song)[0]["id"]);
        run (song, "addClip", "{\"track\":" + tr + ",\"start\":0,\"length\":4}");
        run (song, "addNotes", "{\"clip\":" + q (clips (song, 0)[0]["id"])
               + ",\"notes\":[{\"pitch\":38,\"start\":0,\"length\":2,\"velocity\":110},"
                 "{\"pitch\":60,\"start\":2,\"length\":2,\"velocity\":110}]}");
        const auto out = dir.getChildFile ("inst.wav");
        song.exportWav (out);
        const auto level = peak (out);
        std::cout << "      " << findInstrument (id).name << " peak " << level << std::endl;
        check (level > 0.02f && level < 1.0f, "instrument is audible and not clipping");
    }

    // the sound knobs: a slow attack and a dull filter both make a short high note quieter, undo puts them back
    {
        song.createNew();
        run (song, "addTrack", "{\"instrument\":\"" + font + "0:0\"}");
        const auto tr = q (tracks (song)[0]["id"]);
        run (song, "addClip", "{\"track\":" + tr + ",\"start\":0,\"length\":4}");
        run (song, "addNotes", "{\"clip\":" + q (clips (song, 0)[0]["id"])
               + ",\"notes\":[{\"pitch\":84,\"start\":0,\"length\":1,\"velocity\":110}]}");
        auto loud = [&]
        {
            const auto out = dir.getChildFile ("knobs.wav");
            song.exportWav (out);
            return peak (out);
        };

        const auto plain = loud();
        check (near (tracks (song)[0]["sound"]["attack"], 0) && near (tracks (song)[0]["sound"]["brightness"], 1),
               "the knobs start untouched");
        run (song, "setSound", "{\"track\":" + tr + ",\"attack\":2}");
        check (near (tracks (song)[0]["sound"]["attack"], 2) && loud() < plain * 0.5f, "a slow attack is quieter on a short note");
        run (song, "undo");
        check (near (loud(), plain), "undo puts the attack back");
        run (song, "setSound", "{\"track\":" + tr + ",\"brightness\":0}");
        check (loud() < plain * 0.5f, "a dull sound is quieter up high");
        run (song, "setSound", "{\"track\":" + tr + ",\"release\":3}");
        check (near (tracks (song)[0]["sound"]["release"], 3), "release is saved");
    }

    // the built-in synth: it plays, the knobs change it, and it swaps with a .sf2 sound
    {
        song.createNew();
        run (song, "addTrack", "{\"instrument\":\"synth:basic\"}");
        const auto tr = q (tracks (song)[0]["id"]);
        check (tracks (song)[0]["instrument"] == "synth:basic" && tracks (song)[0]["name"] == "Basic synth"
                 && ! (bool) tracks (song)[0]["audio"], "synth track");
        run (song, "addClip", "{\"track\":" + tr + ",\"start\":0,\"length\":4}");
        run (song, "addNotes", "{\"clip\":" + q (clips (song, 0)[0]["id"])
               + ",\"notes\":[{\"pitch\":60,\"start\":0,\"length\":2,\"velocity\":110}]}");
        auto loud = [&]
        {
            const auto out = dir.getChildFile ("synth.wav");
            song.exportWav (out);
            return peak (out);
        };

        const auto saw = loud();
        check (saw > 0.02f && saw < 1.0f, "synth is audible and not clipping");
        check (near (tracks (song)[0]["sound"]["wave"], 1) && near (tracks (song)[0]["sound"]["sustain"], 0.7),
               "synth knobs start at their defaults");
        run (song, "setSound", "{\"track\":" + tr + ",\"wave\":0,\"brightness\":0}");
        check (near (tracks (song)[0]["sound"]["wave"], 0) && loud() < saw * 0.5f, "a dull sine is quieter than the saw");
        run (song, "setSound", "{\"track\":" + tr + ",\"attack\":2,\"brightness\":1}");
        check (loud() < saw * 0.7f, "a slow attack is quieter on a short note");
        check (throws ([&] { run (song, "setSound", "{\"track\":" + tr + ",\"cowbell\":1}"); }), "an unknown knob errors");

        song.saveAs (dir.getChildFile ("Synth Song.hforge"));
        song.open (dir.getChildFile ("Synth Song/Synth Song.hforge"));
        check (near (tracks (song)[0]["sound"]["attack"], 2) && tracks (song)[0]["instrument"] == "synth:basic",
               "synth knobs survive reopening");

        run (song, "setTrack", "{\"track\":" + q (tracks (song)[0]["id"]) + ",\"instrument\":\"" + organ + "\"}");
        check (tracks (song)[0]["instrument"] == organ && tracks (song)[0]["sound"].hasProperty ("brightness")
                 && ! tracks (song)[0]["sound"].hasProperty ("wave"), "swap the synth for a SoundFont");
        run (song, "undo");
        check (tracks (song)[0]["instrument"] == "synth:basic", "undo brings the synth back");
    }

    // the synth's second oscillator, sub, filter sweep and wobble, and keeping a synth under a name
    {
        song.createNew();
        run (song, "addTrack", "{\"instrument\":\"synth:basic\"}");
        const auto tr = q (tracks (song)[0]["id"]);
        run (song, "addClip", "{\"track\":" + tr + ",\"start\":0,\"length\":4}");
        run (song, "addNotes", "{\"clip\":" + q (clips (song, 0)[0]["id"])
               + ",\"notes\":[{\"pitch\":60,\"start\":0,\"length\":2,\"velocity\":110}]}");
        auto loud = [&]
        {
            const auto out = dir.getChildFile ("synth2.wav");
            song.exportWav (out);
            return peak (out);
        };

        check (near (tracks (song)[0]["sound"]["mix2"], 0) && near (tracks (song)[0]["sound"]["sub"], 0)
                 && near (tracks (song)[0]["sound"]["lfoDepth"], 0), "the new knobs start switched off");
        run (song, "setSound", "{\"track\":" + tr + ",\"wave2\":2.7}");
        check (near (tracks (song)[0]["sound"]["wave2"], 3), "a wave knob sits on a whole number");

        run (song, "setSound", "{\"track\":" + tr + ",\"mix2\":1,\"detune\":20,\"sub\":1,\"filterEnv\":1,\"lfoDepth\":1,\"lfoRate\":6}");
        const auto busy = loud();
        check (busy > 0.02f && busy < 1.0f, "every new knob on is audible and not clipping");
        run (song, "setSound", "{\"track\":" + tr + ",\"lfoTarget\":0}");
        const auto wobblyPitch = loud();
        check (wobblyPitch > 0.02f && wobblyPitch < 1.0f, "a pitch wobble is audible and not clipping");

        // what the synth window is given
        const auto trackId = tracks (song)[0]["id"].toString();
        const auto window = synthState (song, trackId);
        check (window["instrument"] == "synth:basic" && near (window["knobs"]["lfoRate"], 6) && near (window["ranges"]["detune"]["max"], 100)
                 && near (window["ranges"]["attack"]["start"], 0.01), "the synth window gets knobs and their ranges");
        check (synthScope (song, trackId).size() == 1024, "the synth window gets a line to draw");
        check (synthState (song, "nobody").isVoid() && synthScope (song, "nobody").isVoid(), "the synth window gets nothing for a track that's gone");

        const auto name = juce::String ("Test warm pad");
        run (song, "saveSynth", "{\"track\":" + tr + ",\"name\":\"" + name + "\"}");
        check (tracks (song)[0]["instrument"] == "synth:" + name && synthsFolder().getChildFile (name + ".json").existsAsFile(),
               "saving a synth writes its file and the track plays it");
        check (findSavedSynth ("synth:" + name).name == name, "the saved synth is listed");
        check (throws ([&] { run (song, "saveSynth", "{\"track\":" + tr + ",\"name\":\"Basic\"}"); }),
               "the plain synth's name can't be taken");
        check (throws ([&] { run (song, "saveSynth", "{\"track\":" + tr + ",\"name\":\"  \"}"); }), "a saved synth needs a name");

        run (song, "addTrack", "{\"instrument\":\"synth:" + name + "\"}");
        check (tracks (song)[1]["instrument"] == "synth:" + name && tracks (song)[1]["name"] == name
                 && near (tracks (song)[1]["sound"]["mix2"], 1) && near (tracks (song)[1]["sound"]["detune"], 20)
                 && near (tracks (song)[1]["sound"]["lfoTarget"], 0), "a new track with the saved synth has its knobs");

        run (song, "setTrack", "{\"track\":" + q (tracks (song)[1]["id"]) + ",\"instrument\":\"synth:basic\"}");
        check (tracks (song)[1]["instrument"] == "synth:basic" && near (tracks (song)[1]["sound"]["mix2"], 0),
               "swapping to the plain synth gives its default knobs");
        check (throws ([&] { run (song, "addTrack", "{\"instrument\":\"synth:Nope\"}"); }), "a synth that isn't saved errors");

        synthsFolder().getChildFile (name + ".json").deleteFile();
    }

    // chords go into one growing clip
    song.createNew();
    run (song, "addTrack", "{\"instrument\":\"" + organ + "\"}");
    t = q (tracks (song)[0]["id"]);
    auto chord = [&] (int start)
    {
        run (song, "addChord", "{\"track\":" + t + ",\"start\":" + juce::String (start) + ",\"length\":4,\"notes\":["
               "{\"pitch\":60,\"start\":0,\"length\":4,\"velocity\":100},"
               "{\"pitch\":64,\"start\":0,\"length\":4,\"velocity\":100},"
               "{\"pitch\":67,\"start\":0,\"length\":4,\"velocity\":100}]}");
    };
    chord (0);
    chord (4);
    check (clips (song, 0).size() == 1 && near (clips (song, 0)[0]["length"], 8)
             && clips (song, 0)[0]["notes"].size() == 6, "chords extend the clip");
    chord (16);
    check (clips (song, 0).size() == 2 && near (clips (song, 0)[1]["start"], 16), "a chord further along makes a clip");
    check (throws ([&] { chord (14); }), "a chord running into another clip errors");
    check (clips (song, 0).size() == 2, "and changes nothing");

    // hearing notes plays them in rhythm, like the chord pads do with a playing style
    {
        struct Heard : te::AudioTrack::Listener
        {
            std::vector<std::pair<double, bool>> notes;     // ms, was a note on
            const double from = juce::Time::getMillisecondCounterHiRes();

            void recordedMidiMessageSentToPlugins (te::AudioTrack&, const juce::MidiMessage&) override {}

            void injectLiveMidiMessage (te::AudioTrack&, const te::MidiMessageWithSource& m, bool& used) override
            {
                used = true;
                notes.push_back ({ juce::Time::getMillisecondCounterHiRes() - from, m.isNoteOn() });
            }
        } heard;

        auto track = te::getAudioTracks (song.edit())[0];
        track->addListener (&heard);
        run (song, "preview", "{\"track\":" + t + ",\"notes\":["      // two stabs at 120 bpm: 0.25 s and 0.75 s
               "{\"pitch\":60,\"start\":0.5,\"length\":0.5,\"velocity\":95},"
               "{\"pitch\":60,\"start\":1.5,\"length\":0.5,\"velocity\":95}]}");
        juce::MessageManager::getInstance()->runDispatchLoopUntil (1500);
        track->removeListener (&heard);

        auto around = [&] (int i, double ms, bool on)
        {
            return heard.notes[(size_t) i].second == on && std::abs (heard.notes[(size_t) i].first - ms) < 120;
        };

        check (heard.notes.size() == 4 && around (0, 250, true) && around (1, 500, false)
                 && around (2, 750, true) && around (3, 1000, false), "notes are heard in their rhythm");
    }

    clip = q (clips (song, 0)[0]["id"]);
    auto got = [&] { return clips (song, 0)[0]["notes"]; };
    const auto use = [&] (const juce::String& indices) { return "{\"clip\":" + clip + ",\"indices\":" + indices; };

    run (song, "arpeggiate", use ("[0,1,2]") + ",\"rate\":0.5,\"pattern\":\"up\"}");
    check (got().size() == 11 && near (got()[0]["pitch"], 60) && near (got()[1]["pitch"], 64)
             && near (got()[1]["start"], 0.5), "arpeggiate steps through the chord");
    run (song, "undo");
    check (got().size() == 6, "undo arpeggio");

    run (song, "strum", use ("[]") + ",\"down\":false}");
    check (near (got()[0]["start"], 0) && (double) got()[1]["start"] > 0.05
             && (double) got()[2]["start"] > (double) got()[1]["start"], "strum staggers low to high");
    run (song, "undo");

    run (song, "humanize", use ("[]") + "}");
    bool close = true;
    for (int i = 0; i < got().size(); ++i)
        close = close && std::abs ((int) got()[i]["velocity"] - 100) <= 12
                      && std::fmod ((double) got()[i]["start"] + 0.05, 4.0) < 0.09;
    check (close, "humanize only nudges");
    run (song, "undo");

    run (song, "setNotes", "{\"clip\":" + clip + ",\"notes\":[{\"index\":0,\"pitch\":61,\"start\":0,\"length\":1,\"velocity\":50}]}");
    run (song, "snapToKey", use ("[]") + ",\"root\":0,\"minor\":false}");
    check (near (got()[0]["pitch"], 60), "snap to key moves C# to C");

    run (song, "removeNotes", use ("[0,1]") + "}");
    check (got().size() == 4, "remove several notes at once");
    run (song, "removeNotes", use ("[]") + "}");
    check (got().size() == 4, "removing nothing removes nothing");
    run (song, "addNotes", "{\"clip\":" + clip + ",\"notes\":[{\"pitch\":72,\"start\":0,\"length\":1,\"velocity\":90},"
                           "{\"pitch\":72,\"start\":1,\"length\":1,\"velocity\":90}]}");
    juce::StringArray high;
    for (int i = 0; i < got().size(); ++i)
        if ((int) got()[i]["pitch"] == 72) high.add (juce::String (i));
    run (song, "glue", use ("[" + high.joinIntoString (",") + "]") + "}");
    check (got().size() == 5, "glue joins notes");
    check (throws ([&] { run (song, "removeNotes", use ("[99]") + "}"); }), "missing note errors");

    // effects
    song.createNew();
    run (song, "addTrack", "{\"instrument\":\"" + organ + "\"}");
    t = q (tracks (song)[0]["id"]);
    run (song, "addClip", "{\"track\":" + t + ",\"start\":0,\"length\":4}");
    run (song, "addNotes", "{\"clip\":" + q (clips (song, 0)[0]["id"])
           + ",\"notes\":[{\"pitch\":60,\"start\":0,\"length\":1,\"velocity\":100}]}");

    auto render = [&] (const char* name)
    {
        const auto out = dir.getChildFile (name);
        song.exportWav (out);
        return audio (out);
    };
    auto effects = [&] { return tracks (song)[0]["effects"]; };
    auto set = [&] (const juce::String& fx, const char* setting, double value)
    {
        run (song, "setEffect", "{\"effect\":" + fx + ",\"setting\":\"" + setting + "\",\"value\":" + juce::String (value) + "}");
    };
    const auto dry = render ("dry.wav");
    check (difference (dry, render ("dry2.wav")) < 0.001f, "rendering twice sounds the same");
    check (songState (song)["effectTypes"].size() == 50, "all the built in effects to pick from");

    for (int i = 0; i < songState (song)["effectTypes"].size(); ++i)
    {
        const auto type = songState (song)["effectTypes"][i]["type"].toString();
        run (song, "addEffect", "{\"track\":" + t + ",\"type\":\"" + type + "\",\"index\":0}");
        const auto fx = q (effects()[0]["id"]);

        if (effects()[0]["name"] == "EQ")    // flat until you move something
            set (fx, "loGain", 15);

        if (effects()[0]["name"] == "Compressor")    // one quiet organ note needs a low threshold
            set (fx, "threshold", 0.02);

        const auto changed = difference (dry, render ("fx.wav"));
        std::cout << "      " << effects()[0]["name"].toString() << " changes the sound by " << changed << std::endl;
        // one organ note has no esses and is already mono, so those two only get loaded
        if (effects()[0]["name"] != "De-esser" && effects()[0]["name"] != "Widener" && effects()[0]["name"] != "Vocal tune")    // and it is in tune
            check (changed > 0.01f, "effect changes the sound");

        run (song, "setEffect", "{\"effect\":" + fx + ",\"enabled\":false}");
        check (! (bool) effects()[0]["enabled"] && difference (dry, render ("off.wav")) < 0.002f, "turned off is clean");

        run (song, "removeEffect", "{\"effect\":" + fx + "}");
        check (effects().size() == 0, "remove effect");
    }

    run (song, "addEffect", "{\"track\":" + t + ",\"type\":\"reverb\",\"index\":0}");
    run (song, "addEffect", "{\"track\":" + t + ",\"type\":\"delay\",\"index\":1}");
    check (effects().size() == 2 && effects()[0]["name"] == "Reverb" && effects()[1]["name"] == "Delay",
           "effects stack in the order added");

    auto fx = q (effects()[0]["id"]);
    const auto before1 = render ("before.wav");
    check (throws ([&] { set (fx, "bananas", 1.0); }), "unknown setting errors");
    set (fx, "wet", 1.0);
    check (near (effects()[0]["settings"][2]["value"], 1.0) && difference (before1, render ("after.wav")) > 0.01f,
           "changing a setting changes the sound");
    run (song, "undo");
    check (near (effects()[0]["settings"][2]["value"], 0.33) && difference (before1, render ("undone.wav")) < 0.002f,
           "undo puts the setting and the sound back");
    set (fx, "wet", 50.0);
    check (near (effects()[0]["settings"][2]["value"], 1.0), "settings stay in range");

    run (song, "undo");
    run (song, "undo");     // takes the delay off again
    check (effects().size() == 1, "undo removes an added effect");
    run (song, "redo");
    check (effects().size() == 2, "redo brings it back");

    auto names = [&]
    {
        juce::StringArray all;
        for (int i = 0; i < effects().size(); ++i)
            all.add (effects()[i]["name"].toString());
        return all.joinIntoString (",");
    };
    run (song, "addEffect", "{\"track\":" + t + ",\"type\":\"delay\",\"index\":1}");
    check (names() == "Reverb,Delay,Delay", "add an effect in the middle");
    run (song, "undo");
    run (song, "moveEffect", "{\"effect\":" + q (effects()[1]["id"]) + ",\"index\":0}");
    check (names() == "Delay,Reverb", "move an effect to the front");
    run (song, "moveEffect", "{\"effect\":" + q (effects()[0]["id"]) + ",\"index\":1}");
    check (names() == "Reverb,Delay", "move it back to the end");
    run (song, "undo");
    check (names() == "Delay,Reverb", "undo a move");
    run (song, "undo");
    check (names() == "Reverb,Delay", "undo the first move");
    check (throws ([&] { run (song, "moveEffect", "{\"effect\":" + fx + ",\"index\":5}"); }), "no spot 5");

    // effects on the whole song
    {
        auto master = [&] { return songState (song)["masterEffects"]; };
        const auto dry = render ("dry.wav");
        run (song, "addEffect", R"({"track":"master","type":"reverb","index":0})");
        run (song, "addEffect", R"({"track":"master","type":"delay","index":1})");
        check (master().size() == 2 && master()[0]["name"] == "Reverb" && master()[1]["name"] == "Delay", "add master effects");
        const auto chain = song.edit().getMasterPluginList().getPlugins();
        check (dynamic_cast<te::LevelMeterPlugin*> (chain[chain.size() - 2].get()) != nullptr,
               "master effects go before the master meter, so it hears them");
        check (difference (dry, render ("wet.wav")) > 0.01f, "master effects change the sound");

        run (song, "moveEffect", "{\"effect\":" + q (master()[1]["id"]) + ",\"index\":0}");
        check (master()[0]["name"] == "Delay", "move a master effect");
        run (song, "setEffect", "{\"effect\":" + q (master()[0]["id"]) + ",\"enabled\":false}");
        check (! (bool) master()[0]["enabled"], "turn a master effect off");
        run (song, "undo");
        run (song, "undo");
        check (master()[0]["name"] == "Reverb", "undo the move");

        run (song, "removeEffect", "{\"effect\":" + q (master()[0]["id"]) + "}");
        run (song, "removeEffect", "{\"effect\":" + q (master()[0]["id"]) + "}");
        check (master().size() == 0 && difference (dry, render ("dry2.wav")) < 0.002f, "remove master effects");
        check (throws ([&] { run (song, "addEffect", R"({"track":"master","type":"reverb","index":3})"); }), "no master spot 3");
    }

    // loudness of a file: a 1 kHz tone at -23 dB in both ears is -23 LUFS, that's how the scale is set
    {
        juce::AudioBuffer<float> tone (2, 48000 * 3);
        for (int i = 0; i < tone.getNumSamples(); ++i)
            for (int c = 0; c < 2; ++c)
                tone.setSample (c, i, juce::Decibels::decibelsToGain (-23.0f) * (float) std::sin (juce::MathConstants<double>::twoPi * 1000.0 * i / 48000.0));

        const auto file = dir.getChildFile ("loudness-tone.wav");
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatWriter> writer (wav.createWriterFor (new juce::FileOutputStream (file), 48000.0, 2, 24, {}, 0));
        writer->writeFromAudioSampleBuffer (tone, 0, tone.getNumSamples());
        writer.reset();

        const auto heard = hforge::loudnessOf (file);
        check (std::abs (heard.lufs + 23.0f) < 0.2f && std::abs (heard.peak + 23.0f) < 0.1f, "loudness reads a test tone right");
    }

    // a note with no chance never plays, and gets its chance back with undo
    {
        const auto full = render ("sure.wav");
        const auto clip = q (clips (song, 0)[0]["id"]);
        auto count = clips (song, 0)[0]["notes"].size();
        juce::StringArray changes;
        for (int i = 0; i < count; ++i)
        {
            auto n = clips (song, 0)[0]["notes"][i];
            changes.add ("{\"index\":" + juce::String (i) + ",\"pitch\":" + n["pitch"].toString() + ",\"start\":" + n["start"].toString()
                           + ",\"length\":" + n["length"].toString() + ",\"velocity\":" + n["velocity"].toString() + ",\"chance\":0}");
        }
        run (song, "setNotes", "{\"clip\":" + clip + ",\"notes\":[" + changes.joinIntoString (",") + "]}");
        check ((int) clips (song, 0)[0]["notes"][0]["chance"] == 0 && render ("never.wav").getMagnitude (0, 20000) < 0.001f, "a note with no chance stays quiet");
        run (song, "undo");
        check ((int) clips (song, 0)[0]["notes"][0]["chance"] == 100 && difference (full, render ("again.wav")) < 0.002f, "undo gives it back");
    }

    check (hforge::isNewer ("v0.10.0", "0.9.1") && ! hforge::isNewer ("v0.1.0", "0.1.0") && ! hforge::isNewer ("", "0.1.0"), "newer versions are spotted");

    // our own effects
    {
        // the arpeggiator stays in front of the instrument, whatever gets added or moved around it
        auto order = [&] { juce::StringArray n; for (int i = 0; i < effects().size(); ++i) n.add (effects()[i]["name"].toString()); return n.joinIntoString (","); };
        const auto was = order();
        run (song, "addEffect", "{\"track\":" + t + ",\"type\":\"hforgeArp\",\"index\":0}");
        run (song, "addEffect", "{\"track\":" + t + ",\"type\":\"hforgeLimiter\",\"index\":0}");
        check (order().startsWith ("Arpeggiator,") && render ("arp.wav").getMagnitude (0, 20000) > 0.01f, "the arpeggiator stays first and the track still plays");
        run (song, "setTrack", "{\"track\":" + t + ",\"instrument\":\"synth:basic\"}");
        check (order().startsWith ("Arpeggiator,") && render ("arpsynth.wav").getMagnitude (0, 20000) > 0.01f, "and after changing the instrument");
        check (throws ([&] { run (song, "addEffect", R"({"track":"master","type":"hforgeArp","index":0})"); }), "no arpeggiator on the master");
        run (song, "undo");
        run (song, "undo");
        run (song, "undo");
        check (order() == was, "undo takes them off again");

        // the one-click vocal chain, each style
        const auto count = effects().size();
        for (auto style : { "natural", "pop", "airy" })
        {
            run (song, "vocalChain", "{\"track\":" + t + ",\"style\":\"" + juce::String (style) + "\",\"key\":9,\"minor\":true}");
            check (effects().size() >= count + 6 && render ("vocal.wav").getMagnitude (0, 20000) > 0.01f, "the vocal chain goes on and plays");
            run (song, "undo");
            check (effects().size() == count, "one undo takes the whole chain off");
        }
        check (throws ([&] { run (song, "vocalChain", "{\"track\":" + t + ",\"style\":\"nope\",\"key\":0,\"minor\":false}"); }), "unknown vocal style errors");

        // vocal tune really moves a note: C isn't in F# major, so it lands on B or C#
        run (song, "addEffect", "{\"track\":" + t + ",\"type\":\"hforgeTune\",\"index\":0}");
        const auto tuner = q (effects()[0]["id"]);
        set (tuner, "key", 6);
        set (tuner, "amount", 1.0);
        set (tuner, "speed", 5.0);
        auto heardAt = [&] (const juce::AudioBuffer<float>& b) { return hforge::detectPitch (b.getReadPointer (0, 8000), 4096, 44100.0).value_or (0.0f); };
        const float tuned = heardAt (render ("tuned.wav"));
        run (song, "removeEffect", "{\"effect\":" + tuner + "}");
        const float plain = heardAt (render ("plain.wav"));
        std::cout << "      " << plain << " Hz tuned to " << tuned << " Hz" << std::endl;
        check (plain > 0 && std::abs (std::abs (12.0f * std::log2 (tuned / plain)) - 1.0f) < 0.3f, "vocal tune pulls an off note into the key");

        run (song, "addEffect", R"({"track":"master","type":"hforgeLimiter","index":0})");
        const auto lim = q (songState (song)["masterEffects"][0]["id"]);
        set (lim, "push", 24.0);
        set (lim, "ceiling", -6.0);
        check (render ("limited.wav").getMagnitude (0, 20000) <= juce::Decibels::decibelsToGain (-6.0f) + 0.001f, "nothing gets past the limiter's ceiling");
        run (song, "removeEffect", "{\"effect\":" + lim + "}");
    }

    // a saved set of effects goes on the end of the chain with its settings
    {
        const auto before = effects().size();
        run (song, "addEffectPreset", "{\"track\":" + t + ",\"effects\":[{\"type\":\"reverb\",\"settings\":{\"roomSize\":0.2}},{\"type\":\"delay\",\"settings\":{}}]}");
        check (effects().size() == before + 2 && effects()[before]["name"] == "Reverb" && effects()[before + 1]["name"] == "Delay", "a preset adds its effects at the end");
        auto room = effects()[before]["settings"];
        double got = -1;
        for (int i = 0; i < room.size(); ++i)
            if (room[i]["id"] == "roomSize")
                got = (double) room[i]["value"];
        check (near (got, 0.2), "a preset sets its settings");
        run (song, "undo");
        check (effects().size() == before, "undo takes the whole preset off");
        run (song, "addEffectPreset", R"({"track":"master","effects":[{"type":"delay","settings":{}}]})");
        check (songState (song)["masterEffects"].size() == 1, "a preset can go on the master");
        run (song, "undo");
        check (throws ([&] { run (song, "addEffectPreset", R"({"track":"master","effects":[{"type":"nope","settings":{}}]})"); }), "a preset with an unknown effect errors");
    }
    set (fx, "roomSize", 0.9);
    const auto withEffects = juce::JSON::toString (tracks (song));
    const auto sounded = render ("kept.wav");
    song.saveAs (dir.getChildFile ("Fx.hforge"));
    song.createNew();
    song.open (dir.getChildFile ("Fx/Fx.hforge"));
    check (juce::JSON::toString (tracks (song)) == withEffects && difference (sounded, render ("reopened.wav")) < 0.002f,
           "effects survive save and reopen");
    check (throws ([&] { run (song, "addEffect", "{\"track\":" + q (tracks (song)[0]["id"]) + ",\"type\":\"volume\",\"index\":0}"); }),
           "only real effects can be added");

    // Airwindows knobs are stored by us, so check they stick
    {
        t = q (tracks (song)[0]["id"]);

        while (effects().size() > 0)
            run (song, "removeEffect", "{\"effect\":" + q (effects()[0]["id"]) + "}");

        run (song, "addEffect", "{\"track\":" + t + ",\"type\":\"airwindows_density\",\"index\":0}");
        const auto aw = q (effects()[0]["id"]);
        auto drive = [&] { return effects()[0]["settings"][0]["value"]; };
        const auto soft = render ("aw.wav");

        set (aw, "knob_density", 0.9);
        const auto hard = render ("awhard.wav");
        check (near (drive(), 0.9) && difference (soft, hard) > 0.01f, "Airwindows knob changes the sound");
        run (song, "undo");
        check (near (drive(), 0.5) && difference (soft, render ("awundo.wav")) < 0.002f, "undo puts it back");
        run (song, "redo");
        check (difference (hard, render ("awredo.wav")) < 0.002f, "redo too");

        song.save();
        song.createNew();
        song.open (dir.getChildFile ("Fx/Fx.hforge"));
        check (near (drive(), 0.9) && difference (hard, render ("awopen.wav")) < 0.002f, "Airwindows survives reopening");

        juce::String driveKey;
        for (int i = 0; i < tracks (song)[0]["knobs"].size(); ++i)
            if (tracks (song)[0]["knobs"][i]["name"] == "Saturation: Drive")
                driveKey = tracks (song)[0]["knobs"][i]["key"].toString();

        check (driveKey.isNotEmpty(), "Airwindows knobs can be automated");
        t = q (tracks (song)[0]["id"]);
        const auto line = "{\"track\":" + t + ",\"key\":\"" + driveKey + "\",";
        run (song, "setAutomation", line + "\"points\":[{\"beat\":0,\"value\":0}]}");
        check (difference (hard, render ("awline.wav")) > 0.01f, "the line drives it");
        run (song, "enableAutomation", line + "\"enabled\":false}");
        check (difference (hard, render ("awoff.wav")) < 0.002f, "switched off goes back to the knob");
        run (song, "enableAutomation", line + "\"enabled\":true}");
        render ("awon.wav");
        run (song, "setAutomation", line + "\"points\":[]}");
        check (difference (hard, render ("awgone.wav")) < 0.002f, "removed line goes back to the knob");

        run (song, "setAutomation", line + "\"points\":[{\"beat\":0,\"value\":0,\"curve\":0.3},{\"beat\":4,\"value\":1}]}");
        const auto bent = tracks (song)[0]["automation"][0]["points"];
        check (near (bent[0]["curve"], 0.3) && near (bent[1]["curve"], 0), "a bend on a line is kept");
        run (song, "setAutomation", line + "\"points\":[{\"beat\":0,\"value\":0,\"curve\":2}]}");
        check (near (tracks (song)[0]["automation"][0]["points"][0]["curve"], 0.5), "a bend can't go past 0.5");
        run (song, "setAutomation", line + "\"points\":[]}");

        const auto masterKey = songState (song)["masterAutomation"]["knobs"][0]["key"].toString();
        const auto masterLine = "{\"track\":\"master\",\"key\":\"" + masterKey + "\",";
        run (song, "setAutomation", masterLine + "\"points\":[{\"beat\":0,\"value\":0}]}");
        check (songState (song)["masterAutomation"]["automation"].size() == 1, "the master volume can have a line");
        check (difference (hard, render ("masterline.wav")) > 0.01f, "the master line changes the sound");
        run (song, "setAutomation", masterLine + "\"points\":[]}");
        check (difference (hard, render ("mastergone.wav")) < 0.002f, "removed master line goes back to the knob");

        // and so can the knobs of an effect on the whole song
        run (song, "addEffect", R"({"track":"master","type":"reverb","index":0})");
        const auto knobList = songState (song)["masterAutomation"]["knobs"];
        juce::String wetKey;
        for (int i = 0; i < knobList.size(); ++i)
            if (knobList[i]["name"].toString().startsWith ("Reverb: Wet"))
                wetKey = knobList[i]["key"].toString();
        check (wetKey.isNotEmpty(), "a master effect's knobs can be drawn");
        const auto wetLine = "{\"track\":\"master\",\"key\":\"" + wetKey + "\",";
        run (song, "setAutomation", wetLine + "\"points\":[{\"beat\":0,\"value\":0}]}");
        const auto closed = render ("wetshut.wav");
        run (song, "setAutomation", wetLine + "\"points\":[{\"beat\":0,\"value\":1}]}");
        check (difference (closed, render ("wetopen.wav")) > 0.01f, "the line drives the master effect");
        run (song, "removeEffect", "{\"effect\":" + q (songState (song)["masterEffects"][0]["id"]) + "}");
        check (songState (song)["masterAutomation"]["knobs"].size() == 1 && difference (hard, render ("wetgone.wav")) < 0.002f,
               "removing the effect takes its line along");
    }

    // VST3 plugins
    auto& known = engine->getPluginManager().knownPluginList;
    known.clear();
    {
        // the built file sits three folders inside the .vst3 bundle
        auto folderOf = [] (const char* file)
        {
            return juce::File (file).getParentDirectory().getParentDirectory().getParentDirectory().getParentDirectory();
        };
        juce::FileSearchPath where;
        where.add (folderOf (TEST_SYNTH_FILE));
        where.add (folderOf (TEST_GAIN_FILE));
        check (scanPlugins (*engine, where).isEmpty(), "scan finds nothing broken");
    }
    check (knownPlugins (*engine, true).size() == 1 && knownPlugins (*engine, false).size() == 1, "one synth and one effect found");
    const auto synthId = pluginId (knownPlugins (*engine, true)[0]);
    const auto gainId = pluginId (knownPlugins (*engine, false)[0]);
    check (songState (song)["instruments"].size() == (int) (instruments().size() + savedSynths().size() + samples().size()) + 2
             && songState (song)["effectTypes"].size() == 51, "plugins show up in the lists");

    {
        // a plugin that crashes while loading must not take the scan down: it's skipped, and skipped again next time
        juce::FileSearchPath crashFolder;
        crashFolder.add (juce::File (CRASH_PLUGIN_FILE).getParentDirectory().getParentDirectory().getParentDirectory().getParentDirectory());
        known.clearBlacklistedFiles();
        check (engine->getPluginManager().usesSeparateProcessForScanning(), "scans are set to run in another process");

        auto skippedCrashPlugin = [&]
        {
            for (auto& file : scanPlugins (*engine, crashFolder))
                if (file.containsIgnoreCase ("HForgeCrashPlugin"))
                    return true;

            return false;
        };

        check (skippedCrashPlugin(), "a plugin that crashes is skipped");
        check (known.getBlacklistedFiles().size() == 1, "and remembered");
        check (skippedCrashPlugin(), "a remembered plugin stays skipped");
        known.clearBlacklistedFiles();
    }

    song.createNew();
    run (song, "addTrack", "{\"instrument\":" + q (synthId) + "}");
    t = q (tracks (song)[0]["id"]);
    check (tracks (song)[0]["name"] == "HForgeTestSynth" && tracks (song)[0]["instrument"] == synthId
             && tracks (song)[0]["plugin"].toString().isNotEmpty() && tracks (song)[0]["effects"].size() == 0,
           "VST3 instrument track");
    run (song, "addClip", "{\"track\":" + t + ",\"start\":0,\"length\":4}");
    run (song, "addNotes", "{\"clip\":" + q (clips (song, 0)[0]["id"])
           + ",\"notes\":[{\"pitch\":60,\"start\":0,\"length\":4,\"velocity\":100}]}");
    const auto beep = render ("beep.wav");
    check (beep.getMagnitude (0, beep.getNumSamples()) > 0.05f, "VST3 instrument makes sound");

    run (song, "addEffect", "{\"track\":" + t + ",\"type\":" + q (gainId) + ",\"index\":0}");
    check (effects().size() == 1 && effects()[0]["name"] == "HForgeTestGain" && (bool) effects()[0]["isPlugin"], "VST3 effect");
    const auto quieter = render ("quieter.wav");
    check (quieter.getMagnitude (0, quieter.getNumSamples()) < 0.7f * beep.getMagnitude (0, beep.getNumSamples()),
           "VST3 effect changes the sound");
    check (throws ([&] { set (q (effects()[0]["id"]), "level", 1); }), "VST3 knobs are set in its own window");
    run (song, "openPlugin", "{\"plugin\":" + q (effects()[0]["id"]) + "}");

    // what's changed in a plugin's window is one undo step once the window closes
    {
        auto& knobInWindow = [&] () -> juce::AudioProcessorParameter&
        {
            for (auto plugin : te::getAllPlugins (song.edit(), false))
                if (plugin->itemID.toString() == effects()[0]["id"].toString())
                    return *dynamic_cast<te::ExternalPlugin&> (*plugin).getAudioPluginInstance()->getParameters()[0];

            throw std::runtime_error ("no test effect");
        } ();

        const float before = knobInWindow.getValue();
        knobInWindow.setValueNotifyingHost (0.1f);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (100);
        run (song, "keepPlugin", "{\"plugin\":" + q (effects()[0]["id"]) + "}");
        run (song, "undo");
        check (std::abs (knobInWindow.getValue() - before) < 0.001f && difference (quieter, render ("winundo.wav")) < 0.01f,
               "undo takes back a change made in a plugin window");
        run (song, "redo");
        check (std::abs (knobInWindow.getValue() - 0.1f) < 0.001f, "redo brings it back");
        run (song, "undo");
    }

    run (song, "setTrack", "{\"track\":" + t + ",\"instrument\":\"" + organ + "\"}");
    check (tracks (song)[0]["instrument"] == organ && tracks (song)[0]["name"] == "Pipe Organ" && effects().size() == 1,
           "swap VST3 instrument for a SoundFont");
    run (song, "undo");
    check (tracks (song)[0]["instrument"] == synthId, "undo brings the VST3 instrument back");

    song.saveAs (dir.getChildFile ("Vst.hforge"));
    song.createNew();
    song.open (dir.getChildFile ("Vst/Vst.hforge"));
    check (tracks (song)[0]["instrument"] == synthId && effects().size() == 1 && tracks (song)[0]["error"].toString().isEmpty()
             && difference (quieter, render ("vstopen.wav")) < 0.01f, "VST3s survive save and reopen");
    check (throws ([&] { run (song, "addTrack", R"({"instrument":"vst3:nope"})"); }) && tracks (song).size() == 1,
           "missing plugin errors");

    // automation
    song.createNew();
    run (song, "addTrack", "{\"instrument\":\"" + organ + "\"}");
    t = q (tracks (song)[0]["id"]);
    run (song, "addClip", "{\"track\":" + t + ",\"start\":0,\"length\":8}");
    run (song, "addNotes", "{\"clip\":" + q (clips (song, 0)[0]["id"])
           + ",\"notes\":[{\"pitch\":60,\"start\":0,\"length\":8,\"velocity\":100}]}");
    const auto flat = render ("flat.wav");
    const auto volumeKey = q (tracks (song)[0]["knobs"][0]["key"]);
    check (tracks (song)[0]["knobs"][0]["name"] == "Volume" && tracks (song)[0]["knobs"][1]["name"] == "Pan"
             && tracks (song)[0]["automation"].size() == 0, "volume and pan can be automated");

    auto draw = [&] (const juce::String& key, const char* pts)
    {
        run (song, "setAutomation", "{\"track\":" + t + ",\"key\":" + key + ",\"points\":" + pts + "}");
    };
    auto rms = [] (const juce::AudioBuffer<float>& b, double fromPart, double toPart)
    {
        const int from = (int) (fromPart * b.getNumSamples());
        return b.getRMSLevel (0, from, (int) (toPart * b.getNumSamples()) - from);
    };
    auto lines = [&] { return tracks (song)[0]["automation"]; };

    draw (volumeKey, R"([{"beat":4,"value":0},{"beat":0,"value":0.8}])");    // 170 bpm default doesn't matter here
    check (lines().size() == 1 && lines()[0]["points"].size() == 2 && near (lines()[0]["points"][0]["beat"], 0)
             && near (lines()[0]["points"][1]["beat"], 4) && near (lines()[0]["points"][0]["value"], 0.8), "points stored in order");
    const auto faded = render ("faded.wav");
    std::cout << "      loudness " << rms (flat, 0.25, 0.35) << " -> " << rms (faded, 0.55, 0.65) << std::endl;
    check (rms (faded, 0.45, 0.6) < 0.1f * rms (flat, 0.45, 0.6), "volume line fades the track out");

    run (song, "enableAutomation", "{\"track\":" + t + ",\"key\":" + volumeKey + ",\"enabled\":false}");
    check (! (bool) lines()[0]["enabled"] && difference (flat, render ("bypass.wav")) < 0.01f, "switched off line is ignored");
    run (song, "enableAutomation", "{\"track\":" + t + ",\"key\":" + volumeKey + ",\"enabled\":true}");
    check (difference (faded, render ("on.wav")) < 0.01f, "switched back on");

    run (song, "setSong", R"({"bpm":60})");
    check (near (lines()[0]["points"][1]["beat"], 4), "points stay on their beats when tempo changes");
    run (song, "undo");

    draw (volumeKey, "[]");
    check (lines().size() == 0 && difference (flat, render ("gone.wav")) < 0.01f, "removing the line restores the knob");
    run (song, "undo");
    check (lines().size() == 1 && difference (faded, render ("back.wav")) < 0.01f, "undo brings the line back");

    // recording a knob: ride it, then write the line, and one undo takes the whole take back
    {
        const auto knob = "{\"track\":" + t + ",\"key\":" + volumeKey + ",";
        run (song, "rideAutomation", knob + "\"value\":0.1,\"begin\":true}");
        run (song, "rideAutomation", knob + "\"value\":0.2,\"begin\":false}");
        run (song, "recordAutomation", knob + "\"points\":[{\"beat\":0,\"value\":0.2},{\"beat\":8,\"value\":0.2}]}");
        check ((bool) lines()[0]["enabled"] && near (lines()[0]["points"][0]["value"], 0.2)
                 && difference (faded, render ("ridden.wav")) > 0.01f, "a recorded knob becomes the line");
        run (song, "undo");
        check ((bool) lines()[0]["enabled"] && near (lines()[0]["points"][0]["value"], 0.8)
                 && difference (faded, render ("unridden.wav")) < 0.01f, "one undo takes the recording back");

        draw (volumeKey, "[]");
        const double level = tracks (song)[0]["volume"];
        run (song, "rideAutomation", knob + "\"value\":0.1,\"begin\":true}");
        run (song, "recordAutomation", knob + "\"points\":[{\"beat\":0,\"value\":0.1}]}");
        run (song, "undo");
        check (lines().size() == 0 && near (tracks (song)[0]["volume"], level), "undoing a first recording puts the knob back");
        run (song, "undo");     // the removed line
    }

    run (song, "addEffect", "{\"track\":" + t + ",\"type\":\"reverb\",\"index\":0}");
    juce::String wetKey;
    for (int i = 0; i < tracks (song)[0]["knobs"].size(); ++i)
        if (tracks (song)[0]["knobs"][i]["name"].toString().startsWith ("Reverb: Wet"))
            wetKey = q (tracks (song)[0]["knobs"][i]["key"]);
    check (wetKey.isNotEmpty(), "effect knobs listed");
    const auto steady = render ("steady.wav");
    draw (wetKey, R"([{"beat":0,"value":1},{"beat":8,"value":1}])");
    check (difference (steady, render ("wetline.wav")) > 0.01f && near (effects()[0]["settings"][2]["value"], 0.33),
           "effect line changes the sound, not the slider");

    run (song, "addEffect", "{\"track\":" + t + ",\"type\":" + q (gainId) + ",\"index\":1}");
    juce::String levelKey;
    for (int i = 0; i < tracks (song)[0]["knobs"].size(); ++i)
        if (tracks (song)[0]["knobs"][i]["name"].toString() == "HForgeTestGain: Level")
            levelKey = q (tracks (song)[0]["knobs"][i]["key"]);
    check (levelKey.isNotEmpty(), "plugin knobs listed");
    draw (levelKey, R"([{"beat":0,"value":0}])");
    const auto muted = render ("plugline.wav");
    check (rms (muted, 0.1, 0.5) < 0.01f, "plugin knob line works");

    const auto kept = juce::JSON::toString (lines());
    song.saveAs (dir.getChildFile ("Auto.hforge"));
    song.createNew();
    song.open (dir.getChildFile ("Auto/Auto.hforge"));
    check (juce::JSON::toString (lines()) == kept && rms (render ("autoopen.wav"), 0.1, 0.5) < 0.01f,
           "automation survives save and reopen");
    check (throws ([&] { draw (q ("1/bananas"), "[]"); }), "unknown knob errors");

    // audio tracks and sound files
    const auto tone = dir.getChildFile ("tone.wav");
    {
        juce::WavAudioFormat format;
        std::unique_ptr<juce::AudioFormatWriter> writer (
            format.createWriterFor (new juce::FileOutputStream (tone), 44100.0, 1, 16, {}, 0));
        juce::AudioBuffer<float> sine (1, 44100);       // one second at half volume

        for (int i = 0; i < sine.getNumSamples(); ++i)
            sine.setSample (0, i, 0.5f * std::sin (i * 0.1f));

        writer->writeFromAudioSampleBuffer (sine, 0, sine.getNumSamples());
    }

    song.createNew();
    run (song, "addAudioTrack");
    check (tracks (song).size() == 1 && (bool) tracks (song)[0]["audio"], "add audio track");

    const auto onAudio = "{\"track\":" + q (tracks (song)[0]["id"]) + ",\"start\":4,\"file\":"
                         + juce::JSON::toString (juce::var (tone.getFullPathName())) + "}";
    check (throws ([&] { run (song, "importAudio", onAudio); }), "importing before saving errors");

    song.saveAs (dir.getChildFile ("Audio Song.hforge"));
    run (song, "importAudio", onAudio);
    const auto beatsInTone = (double) songState (song)["bpm"] / 60;
    check (clips (song, 0).size() == 1 && near (clips (song, 0)[0]["start"], 4)
             && near (clips (song, 0)[0]["length"], beatsInTone), "import puts the file at the playhead");
    check (dir.getChildFile ("Audio Song/audio/tone.wav").existsAsFile(), "import copies the file into the song");

    const auto peaks = clips (song, 0)[0]["audio"]["peaks"];
    check (peaks.size() == 1000 && (int) peaks[500] >= 45 && (int) peaks[500] <= 50, "waveform follows the file");

    const auto audioClip = q (clips (song, 0)[0]["id"]);
    check (throws ([&] { song.saveTemplate (dir.getChildFile ("Templates/Audio.template")); }),
           "a template with audio in it errors");
    run (song, "splitClip", "{\"clip\":" + audioClip + ",\"beat\":5}");
    check (clips (song, 0).size() == 2 && near (clips (song, 0)[1]["audio"]["from"], 0.5), "split an audio clip");
    run (song, "undo");
    run (song, "resizeClip", "{\"clip\":" + audioClip + ",\"length\":50}");
    check (near (clips (song, 0)[0]["length"], beatsInTone), "audio clips can't be longer than their file");
    run (song, "resizeClip", "{\"clip\":" + audioClip + ",\"length\":1}");
    check (near (clips (song, 0)[0]["length"], 1) && near (clips (song, 0)[0]["audio"]["to"], 1 / beatsInTone),
           "trimming an audio clip");

    // the left edge goes in and back out without losing any of the sound
    const auto audioStart = (double) clips (song, 0)[0]["start"];
    run (song, "trimClip", "{\"clip\":" + audioClip + ",\"start\":" + juce::String (audioStart + 0.5) + "}");
    check (near (clips (song, 0)[0]["audio"]["from"], 0.5 / beatsInTone) && near (clips (song, 0)[0]["offset"], 0.5),
           "trimming an audio clip from the left");
    run (song, "trimClip", "{\"clip\":" + audioClip + ",\"start\":" + juce::String (audioStart) + "}");
    check (near (clips (song, 0)[0]["audio"]["from"], 0) && near (clips (song, 0)[0]["length"], 1),
           "the left edge of an audio clip goes back out");

    run (song, "setClip", "{\"clip\":" + audioClip + ",\"fadeIn\":0.5,\"fadeOut\":0.25,\"reversed\":true}");
    check (near (clips (song, 0)[0]["audio"]["fadeIn"], 0.5) && near (clips (song, 0)[0]["audio"]["fadeOut"], 0.25)
             && (bool) clips (song, 0)[0]["audio"]["reversed"], "a sound clip fades and reverses");
    run (song, "setClip", "{\"clip\":" + audioClip + ",\"fadeIn\":0,\"fadeOut\":0,\"reversed\":false}");
    check (near (clips (song, 0)[0]["audio"]["fadeIn"], 0) && ! (bool) clips (song, 0)[0]["audio"]["reversed"],
           "fades and reverse go back");
    check (throws ([&] { run (song, "crossfadeClip", "{\"clip\":" + audioClip + "}"); }), "crossfade with nothing before errors");

    // a take recorded on top of it joins it as a second take
    {
        auto& audioTrack = *te::getAudioTracks (song.edit())[0];
        const std::set<juce::String> before { audioClip.unquoted() };
        const auto at = song.edit().tempoSequence.toTime (te::BeatPosition::fromBeats (audioStart));
        const auto second = dir.getChildFile ("Audio Song/audio/tone2.wav");      // a recording is a file of its own
        dir.getChildFile ("Audio Song/audio/tone.wav").copyFileTo (second);
        te::insertWaveClip (audioTrack, "again", second,
                            { .time = { at, te::TimeDuration::fromSeconds (1.0) } }, te::DeleteExistingClips::no);
        check (clips (song, 0).size() == 2, "a recorded take starts as a clip of its own");
        keepAsTakes (audioTrack, before);
        check (clips (song, 0).size() == 1 && (int) clips (song, 0)[0]["audio"]["takes"] == 2
                 && (int) clips (song, 0)[0]["audio"]["take"] == 1, "a take recorded on top joins the old clip");
        run (song, "setTake", "{\"clip\":" + audioClip + ",\"take\":0}");
        check ((int) clips (song, 0)[0]["audio"]["take"] == 0, "flip back to the first take");
        check (throws ([&] { run (song, "setTake", "{\"clip\":" + audioClip + ",\"take\":5}"); }), "no such take errors");

        // cut the clip in two and each half picks its own take
        const double cutAt = (double) clips (song, 0)[0]["start"] + (double) clips (song, 0)[0]["length"] / 2;
        run (song, "splitClip", "{\"clip\":" + audioClip + ",\"beat\":" + juce::String (cutAt) + "}");
        check (clips (song, 0).size() == 2 && (int) clips (song, 0)[0]["audio"]["takes"] == 2
                 && (int) clips (song, 0)[1]["audio"]["takes"] == 2, "both halves of a split clip keep the takes");
        run (song, "setTake", "{\"clip\":" + q (clips (song, 0)[1]["id"]) + ",\"take\":1}");
        check ((int) clips (song, 0)[0]["audio"]["take"] == 0 && (int) clips (song, 0)[1]["audio"]["take"] == 1,
               "each half plays the take picked for it");

        while (clips (song, 0).size() > 1)
            run (song, "undo");
    }

    run (song, "stretchClip", "{\"clip\":" + audioClip + ",\"pitch\":5}");
    check (near (clips (song, 0)[0]["audio"]["pitch"], 5), "a sound clip's pitch changes");
    check (throws ([&] { run (song, "stretchClip", "{\"clip\":" + audioClip + ",\"pitch\":30}"); }), "pitch out of range errors");
    run (song, "undo");
    check (near (clips (song, 0)[0]["audio"]["pitch"], 0), "undo takes the pitch back");

    // a plain tone has no beat to follow
    check (throws ([&] { run (song, "stretchClip", "{\"clip\":" + audioClip + ",\"followTempo\":true}"); }),
           "following the tempo of a sound with no beat errors");
    check (! (bool) clips (song, 0)[0]["audio"]["followTempo"], "and the clip stays as it was");

    // a sound that doesn't follow the tempo plays at its own speed, so a faster tempo can't cut it short
    run (song, "addTempo", "{\"beat\":2,\"bpm\":" + juce::String (2 * (double) songState (song)["bpm"]) + "}");
    check (near (clips (song, 0)[0]["start"], audioStart) && near (clips (song, 0)[0]["length"], 2),
           "a tempo change keeps a sound clip's start beat and its whole sound");
    run (song, "undo");

    run (song, "addTrack", "{\"instrument\":\"" + organ + "\"}");
    run (song, "importAudio", "{\"track\":" + q (tracks (song)[1]["id"]) + ",\"start\":0,\"file\":"
                              + juce::JSON::toString (juce::var (tone.getFullPathName())) + "}");
    check (tracks (song).size() == 3 && (bool) tracks (song)[2]["audio"] && clips (song, 2).size() == 1,
           "importing onto a note track makes a new audio track");
    run (song, "undo");
    check (tracks (song).size() == 2, "one undo takes the new audio track back");
    check (throws ([&] { run (song, "addClip", "{\"track\":" + q (tracks (song)[0]["id"]) + ",\"start\":0,\"length\":4}"); }),
           "note clip on an audio track errors");
    check (throws ([&] { run (song, "moveClip", "{\"clip\":" + audioClip + ",\"track\":" + q (tracks (song)[1]["id"]) + ",\"start\":0}"); }),
           "audio clip onto a note track errors");

    song.exportWav (dir.getChildFile ("audio.wav"));
    const auto heard = audio (dir.getChildFile ("audio.wav"));
    check (heard.getMagnitude (0, heard.getNumSamples()) > 0.3f, "audio clips play in the export");

    song.save();
    const auto withAudio = juce::JSON::toString (tracks (song));
    song.open (dir.getChildFile ("Audio Song/Audio Song.hforge"));
    dir.getChildFile ("dbg-before.json").replaceWithText (withAudio);
    dir.getChildFile ("dbg-after.json").replaceWithText (juce::JSON::toString (tracks (song)));
    check (juce::JSON::toString (tracks (song)) == withAudio, "audio survives save and reopen");

    song.saveAs (dir.getChildFile ("Copy Song.hforge"));
    check (dir.getChildFile ("Copy Song/audio/tone.wav").existsAsFile(), "save as brings the audio along");
    song.open (dir.getChildFile ("Audio Song/Audio Song.hforge"));

    dir.getChildFile ("Audio Song/audio/tone.wav").deleteFile();
    check (clips (song, 0)[0]["audio"]["error"].toString().isNotEmpty(), "a missing sound file shows an error");

    // sample instruments
    check (sampleProblems().isEmpty() && samples().size() >= 4, "starter samples load");
    check (findSample ("sample:Starter Kit").kit && findSample ("sample:Starter Kit").sounds.size() == 11,
           "starter kit has every drum");
    check (throws ([&] { findSample ("sample:Nope"); }), "unknown sample errors");
    check (throws ([&] { run (song, "addTrack", R"({"instrument":"sample:Nope"})"); }), "unknown sample instrument errors");

    // adding your own sound: a loose one plays on the keyboard, a drum one lands in My Kit
    {
        const auto before = samples().size();
        const auto mine = dir.getChildFile ("Mine.wav");
        samplesFolder().getChildFile ("Bell.wav").copyFileTo (mine);

        addSample (mine, {});
        check (samples().size() == before + 1 && ! findSample ("sample:Mine.wav").kit, "added sound shows up");

        addSample (mine, "kick");
        check (findSample ("sample:My Kit").sounds.size() == 1 && findSample ("sample:My Kit").sounds[0].note == 36,
               "added drum sound goes on its row");
        check (throws ([&] { addSample (mine, "banjo"); }), "unknown drum row errors");

        samplesFolder().getChildFile ("Mine.wav").deleteFile();
        samplesFolder().getChildFile ("My Kit").deleteRecursively();
    }

    // the sampler loads its files when the message loop runs, as it does in the app
    auto letItLoad = [] { juce::MessageManager::getInstance()->runDispatchLoopUntil (300); };

    // plays one note on a fresh track and gives back what came out
    auto hear = [&] (const juce::String& instrument, int pitch)
    {
        song.createNew();
        run (song, "addTrack", "{\"instrument\":\"" + instrument + "\"}");
        letItLoad();
        run (song, "addClip", "{\"track\":" + q (tracks (song)[0]["id"]) + ",\"start\":0,\"length\":4}");
        run (song, "addNotes", "{\"clip\":" + q (clips (song, 0)[0]["id"]) + ",\"notes\":[{\"pitch\":"
                                 + juce::String (pitch) + ",\"start\":0,\"length\":1,\"velocity\":110}]}");
        song.exportWav (dir.getChildFile ("sample.wav"));
        return audio (dir.getChildFile ("sample.wav"));
    };
    auto loudest = [] (const juce::AudioBuffer<float>& b) { return b.getMagnitude (0, b.getNumSamples()); };
    auto crossings = [] (const juce::AudioBuffer<float>& b)
    {
        int count = 0;

        for (int i = 1; i < std::min (b.getNumSamples(), 8000); ++i)
            count += (b.getSample (0, i - 1) < 0) != (b.getSample (0, i) < 0);

        return count;
    };

    check (loudest (hear ("sample:Starter Kit", 36)) > 0.1f, "kit kick plays");
    check (loudest (hear ("sample:Starter Kit", 38)) > 0.1f, "kit snare plays");
    check (loudest (hear ("sample:Starter Kit", 60)) < 0.001f, "a note with no drum on it is silent");
    check (tracks (song)[0]["name"] == "Starter Kit", "a sample track is named after the sample");

    // a plain tone makes pitch easy to count, the plucked string is mostly noise
    const auto middle = hear ("sample:Sub.wav", 60);
    const auto octaveUp = hear ("sample:Sub.wav", 72);
    check (loudest (middle) > 0.1f && loudest (octaveUp) > 0.1f, "a pitched sample plays on several keys");
    check (crossings (octaveUp) > crossings (middle) * 1.5, "a pitched sample is tuned to the key");
    check (loudest (hear ("sample:Pluck.wav", 60)) > 0.1f, "the plucked string plays");

    song.saveAs (dir.getChildFile ("Sampled.hforge"));
    song.createNew();
    song.open (dir.getChildFile ("Sampled/Sampled.hforge"));
    letItLoad();
    check (tracks (song)[0]["instrument"] == "sample:Pluck.wav", "sample instrument survives reopening");     // last hear() was the pluck
    song.exportWav (dir.getChildFile ("sample.wav"));
    check (loudest (audio (dir.getChildFile ("sample.wav"))) > 0.1f, "and still plays");

    song.exportFlac (dir.getChildFile ("sample.flac"));
    check (loudest (audio (dir.getChildFile ("sample.flac"))) > 0.1f, "FLAC export has the same sound");

    song.exportMp3 (dir.getChildFile ("sample.mp3"));
    check (loudest (audio (dir.getChildFile ("sample.mp3"))) > 0.1f, "MP3 export has the same sound");

    // just the loop, at another bit depth and sample rate
    hforge::Song::ExportOptions loopOnly;
    loopOnly.loopOnly = true;
    check (throws ([&] { song.exportWav (dir.getChildFile ("noloop.wav"), loopOnly); }), "exporting the loop with the loop off errors");

    run (song, "setSong", "{\"loopStart\":0,\"loopEnd\":1,\"loopOn\":true}");
    loopOnly.bitDepth = 16;
    loopOnly.sampleRate = 48000.0;
    song.exportWav (dir.getChildFile ("loop.wav"), loopOnly);

    juce::AudioFormatManager loopFormats;
    loopFormats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> loopReader (loopFormats.createReaderFor (dir.getChildFile ("loop.wav")));
    check (loopReader != nullptr && loopReader->sampleRate == 48000.0 && loopReader->bitsPerSample == 16, "the export keeps the chosen quality");
    check (audio (dir.getChildFile ("loop.wav")).getNumSamples() / 48000.0
             < audio (dir.getChildFile ("sample.wav")).getNumSamples() / 44100.0, "the loop export is shorter than the whole song");

    const auto sampled = q (tracks (song)[0]["id"]);
    run (song, "setTrack", "{\"track\":" + sampled + ",\"instrument\":\"" + organ + "\"}");
    check (tracks (song)[0]["instrument"] == organ && clips (song, 0)[0]["notes"].size() == 1, "swap a sample for a soundfont");
    run (song, "setTrack", "{\"track\":" + sampled + ",\"instrument\":\"sample:Starter Kit\"}");
    check (tracks (song)[0]["instrument"] == "sample:Starter Kit" && tracks (song)[0]["effects"].size() == 0,
           "and a soundfont for a sample kit");

    // level meters
    song.createNew();
    check ((double) song.levels().take (song.edit())["master"] < -90 && song.levels().take (song.edit())["tracks"].size() == 0,
           "an empty song is silent on the meters");

    run (song, "addTrack", "{\"instrument\":\"" + organ + "\"}");
    song.levels().take (song.edit());       // starts listening to the new track

    // offline renders don't pass through the live meters, so feed them a half-volume signal directly
    juce::AudioBuffer<float> halfScale (2, 512);

    for (int channel = 0; channel < 2; ++channel)
        juce::FloatVectorOperations::fill (halfScale.getWritePointer (channel), 0.5f, 512);

    song.edit().getMasterPluginList().getPluginsOfType<te::LevelMeterPlugin>().getFirst()->measurer.processBuffer (halfScale, 0, 512);
    te::getAudioTracks (song.edit()).getFirst()->getLevelMeterPlugin()->measurer.processBuffer (halfScale, 0, 512);

    const auto meters = song.levels().take (song.edit());
    const double masterDb = songState (song)["masterVolume"];      // a new song starts the master a little down
    check (meters["tracks"].size() == 1 && meters["tracks"][0]["id"] == tracks (song)[0]["id"]
             && std::abs ((double) meters["tracks"][0]["level"] + 6.0) < 1.0
             && std::abs ((double) meters["master"] - (masterDb - 6.0)) < 1.0,
           "meters read the level of what plays, the master after its volume");
    check ((double) song.levels().take (song.edit())["master"] < -90, "and drop back once it's quiet");
    run (song, "removeTrack", "{\"track\":" + q (tracks (song)[0]["id"]) + "}");
    check (song.levels().take (song.edit())["tracks"].size() == 0, "a deleted track leaves the meters");

    // crash recovery of a song that was never saved
    song.createNew();
    run (song, "addTrack", "{\"instrument\":\"" + organ + "\"}");
    run (song, "addClip", "{\"track\":" + q (tracks (song)[0]["id"]) + ",\"start\":0,\"length\":4}");
    run (song, "addNotes", "{\"clip\":" + q (clips (song, 0)[0]["id"])
                             + ",\"notes\":[{\"pitch\":64,\"start\":1,\"length\":2,\"velocity\":90}]}");
    const auto unsavedWork = juce::JSON::toString (tracks (song));
    const auto recovery = dir.getChildFile ("recovery/untitled.hforge");
    song.saveCopy (recovery);
    check (recovery.existsAsFile() && song.file() == juce::File() && song.hasUnsavedChanges(),
           "a recovery copy leaves the song as it was");

    song.createNew();
    check (tracks (song).size() == 0 && ! song.hasUnsavedChanges(), "a new song starts empty");
    song.restore (recovery);
    check (juce::JSON::toString (tracks (song)) == unsavedWork, "the recovered song has all the work");
    check (song.file() == juce::File() && song.hasUnsavedChanges() && song.name() == "Untitled",
           "and it's still an unsaved untitled song");

    recovery.replaceWithText ("not a song");
    check (throws ([&] { song.restore (recovery); }), "a damaged recovery copy errors");

    // recording (no real microphone in tests, so only what's checked before it opens)
    song.createNew();
    run (song, "addAudioTrack");
    const auto audioToRecord = "{\"track\":" + q (tracks (song)[0]["id"]) + "}";
    check (throws ([&] { run (song, "record", audioToRecord); }), "recording before saving errors");

    song.saveAs (dir.getChildFile ("Record Song.hforge"));
    run (song, "addTrack", "{\"instrument\":\"" + organ + "\"}");
    check (throws ([&] { run (song, "record", "{\"track\":" + q (tracks (song)[1]["id"]) + "}"); }),
           "can't record onto a track that plays notes");
    run (song, "stopRecording");
    check (song.recordingTrack().isEmpty(), "nothing is recording unless asked");

    // MIDI import
    juce::MidiFile midi;
    midi.setTicksPerQuarterNote (480);
    juce::MidiMessageSequence notes;
    notes.addEvent (juce::MidiMessage::tempoMetaEvent (500000), 0);
    notes.addEvent (juce::MidiMessage::noteOn (1, 64, (juce::uint8) 90), 0);
    notes.addEvent (juce::MidiMessage::noteOff (1, 64), 960);
    notes.updateMatchedPairs();
    midi.addTrack (notes);
    const auto mid = dir.getChildFile ("in.mid");
    {
        juce::FileOutputStream out (mid);
        midi.writeTo (out);
    }

    song.createNew();
    song.importMidi (mid);
    check (tracks (song).size() == 1 && clips (song, 0)[0]["notes"].size() == 1
             && near (clips (song, 0)[0]["notes"][0]["length"], 2), "MIDI import brings notes");
    check (near (songState (song)["bpm"], 120), "empty song takes the file's tempo");

    const auto junk = dir.getChildFile ("junk.mid");
    junk.replaceWithText ("not midi");
    const auto untouched = juce::JSON::toString (tracks (song));
    check (throws ([&] { song.importMidi (junk); }), "broken MIDI errors");
    check (juce::JSON::toString (tracks (song)) == untouched, "broken MIDI leaves the song alone");
    check (throws ([&] { song.open (junk); }), "opening a non-song errors");

    // hummed notes: a bit sharp of C#, a bit early and late. In C major with a 16th grid.
    song.createNew();
    run (song, "addTrack", "{\"instrument\":\"" + organ + "\"}");
    const auto humTrack = q (tracks (song)[0]["id"]);
    const auto hummed = "{\"track\":" + humTrack + ",\"root\":0,\"minor\":false,\"snapKey\":true,\"grid\":0.25,"
                        "\"notes\":[{\"pitch\":61.4,\"start\":1.1,\"length\":0.55}]}";
    run (song, "addHummed", hummed);
    check (clips (song, 0).size() == 1 && clips (song, 0)[0]["notes"].size() == 1
             && (int) clips (song, 0)[0]["notes"][0]["pitch"] == 62
             && near (clips (song, 0)[0]["notes"][0]["start"], 1.0) && near (clips (song, 0)[0]["notes"][0]["length"], 0.75),
           "hummed notes land in a new clip, snapped to the key and the grid");
    run (song, "addHummed", hummed);
    check (clips (song, 0).size() == 1 && clips (song, 0)[0]["notes"].size() == 2, "more hummed notes join the clip");
    check ((int) songState (song)["countIn"] == 1, "recording starts with a one bar count-in");
    run (song, "setSong", R"({"countIn":2})");
    check ((int) songState (song)["countIn"] == 2, "count-in can change");
    run (song, "setSong", R"({"countIn":1})");
    check (throws ([&] { run (song, "addHummed", "{\"track\":\"\",\"root\":0,\"minor\":false,\"snapKey\":true,\"grid\":0.25,\"notes\":[]}"); }),
           "humming needs a track");
    run (song, "addNotes", "{\"clip\":" + q (clips (song, 0)[0]["id"])
           + ",\"notes\":[{\"pitch\":40,\"start\":0,\"length\":0.001,\"velocity\":90}]}");     // imported MIDI has notes a tick long
    check (clips (song, 0)[0]["notes"].size() == 3, "a very short note is made the shortest length, not refused");

    // a loop that says its tempo is stretched to the song's tempo
    check (bpmInName ("Dance Loop 01 - 120BPM - Am") == 120 && bpmInName ("beat 98 bpm") == 98 && bpmInName ("Piano loop") == 0,
           "the tempo comes from the loop's file name");
    song.createNew();
    song.saveAs (dir.getChildFile ("Loop Song.hforge"));
    song.importAudio (nullptr, tone, 0, 60);        // one second at 60 BPM, whatever tempo the song is at
    check (near (clips (song, 0)[0]["length"], 1), "a loop is stretched to the song tempo");
    const auto loopClip = q (clips (song, 0)[0]["id"]);
    check (near (clips (song, 0)[0]["audio"]["to"], 1), "the stretched loop shows all of its sound");
    run (song, "resizeClip", "{\"clip\":" + loopClip + ",\"length\":50}");
    check (near (clips (song, 0)[0]["length"], 1), "a stretched loop can't be longer than its beats");
    run (song, "resizeClip", "{\"clip\":" + loopClip + ",\"length\":0.5}");
    check (near (clips (song, 0)[0]["length"], 0.5) && near (clips (song, 0)[0]["audio"]["to"], 0.5), "or it can be cut shorter");

    // sidechain: the bass is squeezed by the kick, and the kick itself is muted so only its effect is heard
    song.createNew();
    song.saveAs (dir.getChildFile ("Sidechain.hforge"));
    run (song, "addTrack", "{\"instrument\":\"" + organ + "\"}");
    run (song, "addTrack", "{\"instrument\":\"" + organ + "\"}");
    const auto bass = q (tracks (song)[0]["id"]);
    const auto kick = q (tracks (song)[1]["id"]);
    run (song, "addClip", "{\"track\":" + bass + ",\"start\":0,\"length\":8}");
    run (song, "addNotes", "{\"clip\":" + q (clips (song, 0)[0]["id"])
           + ",\"notes\":[{\"pitch\":48,\"start\":0,\"length\":8,\"velocity\":100}]}");
    run (song, "addClip", "{\"track\":" + kick + ",\"start\":0,\"length\":2}");
    run (song, "addNotes", "{\"clip\":" + q (clips (song, 1)[0]["id"])
           + ",\"notes\":[{\"pitch\":36,\"start\":0,\"length\":1,\"velocity\":127}]}");
    run (song, "setTrack", "{\"track\":" + kick + ",\"mute\":true}");
    run (song, "addEffect", "{\"track\":" + bass + ",\"type\":\"compressor\",\"index\":0}");

    auto squeezer = [&] { return tracks (song)[0]["effects"][0]; };
    const auto comp = q (squeezer()["id"]);
    run (song, "setEffect", "{\"effect\":" + comp + ",\"setting\":\"threshold\",\"value\":0.02}");
    check ((bool) squeezer()["canSidechain"] && squeezer()["sidechain"].toString().isEmpty(), "a compressor can listen to another track");

    // how loud the second half is, long after the kick has stopped
    auto tail = [&] (const char* name)
    {
        const auto out = dir.getChildFile (name);
        song.exportWav (out);
        const auto rendered = audio (out);
        const int half = rendered.getNumSamples() / 2;
        return rendered.getMagnitude (half, rendered.getNumSamples() - half);
    };
    const auto squeezedByItself = tail ("own.wav");

    run (song, "setEffect", "{\"effect\":" + comp + ",\"sidechain\":" + kick + "}");
    check (squeezer()["sidechain"] == tracks (song)[1]["id"], "the compressor says which track it ducks from");
    const auto keyed = tail ("keyed.wav");
    check (keyed > squeezedByItself * 1.2f, "the bass is only squeezed while the kick plays");

    check (throws ([&] { run (song, "setEffect", "{\"effect\":" + comp + ",\"sidechain\":" + bass + "}"); }), "a track can't duck from itself");
    run (song, "addEffect", "{\"track\":" + bass + ",\"type\":\"reverb\",\"index\":0}");
    check (throws ([&] { run (song, "setEffect", "{\"effect\":" + q (squeezer()["id"]) + ",\"sidechain\":" + kick + "}"); }),
           "only the compressor can duck");
    check (! (bool) squeezer()["canSidechain"], "the reverb doesn't offer it");
    run (song, "removeEffect", "{\"effect\":" + q (squeezer()["id"]) + "}");

    run (song, "setEffect", "{\"effect\":" + comp + ",\"sidechain\":\"\"}");
    check (squeezer()["sidechain"].toString().isEmpty() && std::abs (tail ("none.wav") - squeezedByItself) < squeezedByItself * 0.05f,
           "turning it off goes back to squeezing from its own sound");

    run (song, "setEffect", "{\"effect\":" + comp + ",\"sidechain\":" + kick + "}");
    run (song, "removeTrack", "{\"track\":" + kick + "}");
    check (squeezer()["sidechain"].toString().isEmpty() && std::abs (tail ("gone.wav") - squeezedByItself) < squeezedByItself * 0.05f,
           "deleting the kick puts the bass back to squeezing from its own sound");
    run (song, "undo");
    run (song, "setEffect", "{\"effect\":" + comp + ",\"sidechain\":" + kick + "}");
    run (song, "addFolder");
    const auto kickFolder = q (songState (song)["folders"][0]["id"]);
    run (song, "putInFolder", "{\"track\":" + kick + ",\"folder\":" + kickFolder + "}");
    run (song, "removeFolder", "{\"folder\":" + kickFolder + ",\"keepTracks\":false}");
    check (tracks (song).size() == 1 && std::abs (tail ("folder gone.wav") - squeezedByItself) < squeezedByItself * 0.05f,
           "so does deleting a folder with the kick in it");

    // stems: each track on its own, even while another one is soloed
    song.createNew();
    for (int i = 0; i < 2; ++i)
    {
        run (song, "addTrack", "{\"instrument\":\"" + organ + "\"}");
        run (song, "addClip", "{\"track\":" + q (tracks (song)[i]["id"]) + ",\"start\":0,\"length\":4}");
        run (song, "addNotes", "{\"clip\":" + q (clips (song, i)[0]["id"])
               + ",\"notes\":[{\"pitch\":60,\"start\":0,\"length\":3,\"velocity\":100}]}");
    }
    run (song, "setTrack", "{\"track\":" + q (tracks (song)[0]["id"]) + ",\"solo\":true}");
    const auto soloStems = dir.getChildFile ("Solo stems");
    song.exportStems (soloStems);
    auto soloStemFiles = soloStems.findChildFiles (juce::File::findFiles, false, "*.wav");
    soloStemFiles.sort();
    check (soloStemFiles.size() == 2 && peak (soloStemFiles[0]) > 0.01f && peak (soloStemFiles[1]) > 0.01f,
           "a soloed track doesn't leave the other stems silent");
    check ((bool) tracks (song)[0]["solo"] && ! song.edit().getUndoManager().canRedo(), "and the solo is still on after");
    // the reverb bus gets a stem of its own, and the dry stems stay dry
    run (song, "setTrack", "{\"track\":" + q (tracks (song)[0]["id"]) + ",\"solo\":false}");
    run (song, "setSend", "{\"track\":" + q (tracks (song)[0]["id"]) + ",\"bus\":0,\"amount\":1}");
    const auto busStems = dir.getChildFile ("Bus stems");
    song.exportStems (busStems);
    auto busStemFiles = busStems.findChildFiles (juce::File::findFiles, false, "*.wav");
    busStemFiles.sort();
    check (busStemFiles.size() == 3 && busStemFiles[2].getFileName().contains ("Reverb") && peak (busStemFiles[2]) > 0.001f
             && difference (audio (soloStemFiles[0]), audio (busStemFiles[0])) < 0.002f, "the reverb bus gets its own stem");
    check (! (bool) tracks (song)[0]["mute"], "and the track sending to it isn't left muted");

    // freeze: the sound is rendered into the song's folder and plays from there
    song.createNew();
    run (song, "addTrack", "{\"instrument\":\"" + organ + "\"}");
    const auto frozenTrack = q (tracks (song)[0]["id"]);
    run (song, "addClip", "{\"track\":" + frozenTrack + ",\"start\":0,\"length\":4}");
    run (song, "addNotes", "{\"clip\":" + q (clips (song, 0)[0]["id"])
           + ",\"notes\":[{\"pitch\":60,\"start\":0,\"length\":3,\"velocity\":100}]}");
    const auto freezeArgs = [&] (bool on) { return "{\"track\":" + frozenTrack + ",\"frozen\":" + (on ? "true" : "false") + "}"; };
    check (throws ([&] { run (song, "freezeTrack", freezeArgs (true)); }), "freezing before saving errors");

    song.saveAs (dir.getChildFile ("Freeze.hforge"));
    const auto freezeFolder = dir.getChildFile ("Freeze").getChildFile ("freeze");
    const auto live = [&] { const auto out = dir.getChildFile ("live.wav"); song.exportWav (out); return audio (out); }();
    check (! (bool) tracks (song)[0]["frozen"], "tracks start unfrozen");

    run (song, "freezeTrack", freezeArgs (true));
    auto sound = [&] (const char* name) { const auto out = dir.getChildFile (name); song.exportWav (out); return audio (out); };
    check ((bool) tracks (song)[0]["frozen"], "freeze marks the track");
    check (freezeFolder.findChildFiles (juce::File::findFiles, true, "*.freeze").size() == 1, "the frozen sound is kept in the song's folder");
    check (difference (live, sound ("frozen.wav")) < 0.02f, "a frozen track sounds the same");
    check (throws ([&] { run (song, "addEffect", "{\"track\":" + frozenTrack + ",\"type\":\"reverb\",\"index\":0}"); }),
           "a frozen track's effects are locked");
    check (throws ([&] { run (song, "setTrack", "{\"track\":" + frozenTrack + ",\"instrument\":\"" + organ + "\"}"); }),
           "a frozen track's instrument is locked");
    run (song, "setTrack", "{\"track\":" + frozenTrack + ",\"volume\":-6}");
    check (near (tracks (song)[0]["volume"], -6), "volume still moves on a frozen track");

    run (song, "setTrack", "{\"track\":" + frozenTrack + ",\"volume\":0}");
    song.save();
    song.open (dir.getChildFile ("Freeze").getChildFile ("Freeze.hforge"));
    check ((bool) tracks (song)[0]["frozen"] && difference (live, sound ("reopened.wav")) < 0.02f, "a song reopens with the track still frozen");

    song.saveAs (dir.getChildFile ("Freeze Copy.hforge"));
    song.open (dir.getChildFile ("Freeze Copy").getChildFile ("Freeze Copy.hforge"));
    check ((bool) tracks (song)[0]["frozen"] && difference (live, sound ("copied.wav")) < 0.02f, "save as brings the frozen sound along");

    run (song, "freezeTrack", freezeArgs (false));
    check (! (bool) tracks (song)[0]["frozen"], "unfreeze");
    run (song, "addEffect", "{\"track\":" + frozenTrack + ",\"type\":\"reverb\",\"index\":0}");
    check (tracks (song)[0]["effects"].size() == 1, "an unfrozen track takes effects again");

    std::cout << (failures == 0 ? "ALL PASSED" : "FAILURES: " + std::to_string (failures)) << std::endl;
    return failures == 0 ? 0 : 1;
}
