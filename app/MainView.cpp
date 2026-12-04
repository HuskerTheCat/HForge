#include "MainView.h"
#include "Loudness.h"
#include "Version.h"
#include "Commands.h"
#include "Instruments.h"
#include "Loops.h"
#include "Plugins.h"
#include "Samples.h"
#include "SongFolders.h"
#include "SongState.h"
#include <BinaryData.h>

using Browser = juce::WebBrowserComponent;

// where songs get saved, the home screen lists what's in here
static juce::File songsFolder()
{
    return juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("HForge");
}

// saved song setups to start new songs from, one .template file each
static juce::File templatesFolder()
{
    return songsFolder().getChildFile ("Templates");
}

// a song that was never saved gets copied here every minute, so a crash doesn't lose it
static juce::File recoveryFile()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
               .getChildFile ("HForge/recovery/untitled.hforge");
}

MainView::MainView() : browser (browserOptions())
{
    addAndMakeVisible (browser);
    browser.goToURL (Browser::getResourceProviderRoot());
    // most of the screen, so it opens roomy without covering everything
    const auto screen = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()->userArea;
    setSize (screen.getWidth() * 9 / 10, screen.getHeight() * 9 / 10);
    startTimerHz (30);

    // closing a VST3's window keeps what was changed in it, as an undo step
    dynamic_cast<AppUI&> (engine->getUIBehaviour()).pluginClosed = [this] (const juce::String& id)
    {
        auto args = new juce::DynamicObject();
        args->setProperty ("plugin", id);
        attempt ([&] { handle ("keepPlugin", args); });
    };

    if (recoveryFile().existsAsFile())
        askToRecover();

    checkForUpdate();
}

// asks GitHub if a newer release is out, and offers to open its page. Quiet when offline or up to date.
void MainView::checkForUpdate()
{
    juce::Thread::launch ([safe = juce::Component::SafePointer<MainView> (this)]
    {
        const auto latest = juce::JSON::parse (juce::URL ("https://api.github.com/repos/HuskerTheCat/HForge/releases/latest")
                                                   .readEntireTextStream());
        const auto tag = latest["tag_name"].toString();
        const juce::URL page (latest["html_url"].toString());

        if (! hforge::isNewer (tag, JUCE_APPLICATION_VERSION_STRING))
            return;

        juce::MessageManager::callAsync ([safe, tag, page]
        {
            if (safe == nullptr)
                return;

            juce::AlertWindow::showAsync (juce::MessageBoxOptions()
                                              .withTitle ("A newer HForge is out")
                                              .withMessage (tag + " is on GitHub. You have " JUCE_APPLICATION_VERSION_STRING ".")
                                              .withButton ("Open the download page", 1)
                                              .withButton ("Not now", 2)
                                              .withAssociatedComponent (safe.getComponent()),
                                          [page] (int result) { if (result == 1) page.launchInDefaultBrowser(); });
        });
    });
}

// Brings back the unsaved song from last time. A copy that won't load is thrown away,
// otherwise it would fail the same way on every start.
void MainView::recover()
{
    try
    {
        song.restore (recoveryFile());
    }
    catch (...)
    {
        recoveryFile().deleteFile();
        throw;
    }
}

// Offers the unsaved song from last time. Closing the box without picking keeps the copy for the next start.
void MainView::askToRecover()
{
    auto options = juce::MessageBoxOptions()
                       .withTitle ("Unsaved song found")
                       .withMessage ("HForge closed before your last song was saved. Bring it back?")
                       .withButton ("Bring it back", 1)
                       .withButton ("Throw it away", 2)
                       .withAssociatedComponent (this);

    juce::AlertWindow::showAsync (options, [this] (int result)
    {
        if (result == 1)      attempt ([this] { recover(); });
        else if (result == 2) recoveryFile().deleteFile();
    });
}

// after an export: how loud the file came out
void MainView::reportLoudness (const juce::File& file)
{
    const auto heard = hforge::loudnessOf (file);

    juce::AlertWindow::showAsync (juce::MessageBoxOptions()
                                      .withTitle ("Exported " + file.getFileName())
                                      .withMessage ("Loudness: " + juce::String (heard.lufs, 1) + " LUFS (streaming sites aim for about -14)\n"
                                                    "Peak: " + juce::String (heard.peak, 1) + " dB"
                                                    + (heard.peak >= -0.1f ? "\nIt hits the top, a Limiter on the master would stop that." : ""))
                                      .withButton ("OK", 0)
                                      .withAssociatedComponent (this),
                                  nullptr);
}

Browser::Options MainView::browserOptions()
{
    return Browser::Options()
        .withBackend (Browser::Options::Backend::webview2)
        .withKeepPageLoadedWhenBrowserIsHidden()   // otherwise minimizing blanks the page and restoring reloads it at the home screen
        .withWinWebView2Options (Browser::Options::WinWebView2()
            .withUserDataFolder (juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                                     .getChildFile ("HForge/WebView")))
        .withNativeIntegrationEnabled()
        .withResourceProvider ([this] (const juce::String& path) { return resource (path); })
        .withNativeFunction ("command", [this] (const juce::Array<juce::var>& args, Browser::NativeFunctionCompletion done)
        {
            done (juce::var());
            runFromScreen (args[0].toString(), args[1]);
        });
}

void MainView::runFromScreen (const juce::String& command, const juce::var& args)
{
    // play, seek and previews don't change the song, so don't redraw for them
    if (hforge::changesSong (command))
        attempt ([&] { handle (command, args); });
    else
        report ([&] { hforge::runCommand (song, command, args); });
}

void MainView::openSynth (const juce::String& track)
{
    if (hforge::synthState (song, track).isVoid())
        throw std::runtime_error ("This track doesn't have the synth");

    if (synthWindow != nullptr)
    {
        synthWindow->showTrack (track);
        synthWindow->toFront (true);
        return;
    }

    synthWindow = std::make_unique<SynthWindow> (
        track,
        [this] (const juce::String& path) { return resource (path); },
        [this] (const juce::String& command, const juce::var& args) { runFromScreen (command, args); },
        // the window can't be deleted from inside its own button, so that waits a moment
        [safe = juce::Component::SafePointer<MainView> (this)]
        {
            juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->synthWindow.reset(); });
        });
}

void MainView::sendSynth()
{
    if (synthWindow == nullptr)
        return;

    const auto state = hforge::synthState (song, synthWindow->track());

    if (state.isVoid())
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<MainView> (this)]
                                         { if (safe != nullptr) safe->synthWindow.reset(); });
    else
        synthWindow->emit ("synth", state);
}

std::optional<Browser::Resource> MainView::resource (const juce::String& path)
{
    const auto file = path == "/" ? juce::String ("index.html") : path.substring (1);

    for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
    {
        if (file != BinaryData::originalFilenames[i])
            continue;

        int size = 0;
        auto data = reinterpret_cast<const std::byte*> (BinaryData::getNamedResource (BinaryData::namedResourceList[i], size));
        const char* type = file.endsWith (".html") ? "text/html"
                         : file.endsWith (".css")  ? "text/css"
                                                   : "text/javascript";
        return Browser::Resource { { data, data + size }, type };
    }

    return std::nullopt;
}

void MainView::resized()
{
    browser.setBounds (getLocalBounds());
}

void MainView::report (const std::function<void()>& action)
{
    try
    {
        action();
    }
    catch (const std::exception& e)
    {
        juce::Logger::writeToLog (juce::String ("Error: ") + e.what());
        browser.emitEventIfBrowserIsVisible ("error", juce::String (e.what()));

        if (synthWindow != nullptr)
            synthWindow->emit ("error", juce::String (e.what()));
    }
}

void MainView::attempt (const std::function<void()>& action)
{
    report (action);
    sendState();
}

void MainView::sendState()
{
    auto state = hforge::songState (song);

    if (engine->getDeviceManager().deviceManager.getCurrentAudioDevice() == nullptr)
        state.getDynamicObject()->setProperty ("audioError",
                                               "No audio device is open. Pick one in Settings > Audio.");

    browser.emitEventIfBrowserIsVisible ("state", state);
    sendSynth();
}

void MainView::sendSongs()
{
    auto files = songsFolder().findChildFiles (juce::File::findFiles, true, "*.hforge");
    std::sort (files.begin(), files.end(), [] (const juce::File& a, const juce::File& b)
    {
        return a.getLastModificationTime() > b.getLastModificationTime();
    });

    const SongFolders folders (songsFolder());

    juce::Array<juce::var> songs;
    for (const auto& file : files)
    {
        auto entry = new juce::DynamicObject();
        entry->setProperty ("name", file.getFileNameWithoutExtension());
        entry->setProperty ("path", file.getFullPathName());
        entry->setProperty ("changed", file.getLastModificationTime().toMilliseconds());
        entry->setProperty ("folder", folders.folderOf (file));
        songs.add (juce::var (entry));
    }

    juce::Array<juce::var> names;
    for (const auto& name : folders.names())
        names.add (name);

    auto templateFiles = templatesFolder().findChildFiles (juce::File::findFiles, false, "*.template");
    templateFiles.sort();

    juce::Array<juce::var> templates;
    for (const auto& file : templateFiles)
        templates.add (file.getFileNameWithoutExtension());

    auto reply = new juce::DynamicObject();
    reply->setProperty ("folders", names);
    reply->setProperty ("songs", songs);
    reply->setProperty ("templates", templates);
    browser.emitEventIfBrowserIsVisible ("songs", juce::var (reply));
}

void MainView::changeSongFolders (const std::function<void (SongFolders&)>& change)
{
    SongFolders folders (songsFolder());
    change (folders);
    sendSongs();
}

void MainView::timerCallback()
{
    browser.emitEventIfBrowserIsVisible ("transport", hforge::transportState (song));

    if (synthWindow != nullptr)
    {
        const auto scope = hforge::synthScope (song, synthWindow->track());

        if (! scope.isVoid())
            synthWindow->emit ("scope", scope);
    }

    autosave();
}

// About once a minute, when something changed: a saved song saves itself, and a song that was
// never saved has no file of its own yet, so it gets a recovery copy instead.
void MainView::autosave()
{
    const auto now = juce::Time::getMillisecondCounter();

    if (now - lastAutosave < 60000)
        return;

    lastAutosave = now;

    if (! song.hasUnsavedChanges())
        return;

    if (song.file() == juce::File())
    {
        report ([this] { song.saveCopy (recoveryFile()); });
        return;
    }

    juce::Logger::writeToLog ("Autosaving " + song.file().getFullPathName());
    attempt ([this] { song.save(); });
}

void MainView::handle (const juce::String& command, const juce::var& args)
{
    if (command == "ready")          return;     // the state gets sent after every command
    if (command == "newSong")        return ifSafeToDiscard ([this] { song.createNew(); });
    if (command == "save")           return save ([] {});
    if (command == "listSongs")     // the home page: the note popup belongs to a song
    {
        noteListener.reset();
        return sendSongs();
    }

    if (command == "renameSong")
    {
        // the home screen files songs by their path, so the renamed one goes back in its folder
        const auto before = song.file();
        song.rename (args["name"].toString());

        SongFolders folders (songsFolder());
        if (const auto folder = folders.folderOf (before); folder.isNotEmpty())
        {
            folders.move (before, {});
            folders.move (song.file(), folder);
        }
        return;
    }
    if (command == "addSongFolder")
        return changeSongFolders ([&] (SongFolders& f) { f.add (args["name"].toString()); });
    if (command == "renameSongFolder")
        return changeSongFolders ([&] (SongFolders& f) { f.rename (args["from"].toString(), args["to"].toString()); });
    if (command == "removeSongFolder")
        return changeSongFolders ([&] (SongFolders& f) { f.remove (args["name"].toString()); });
    if (command == "moveSong")
        return changeSongFolders ([&] (SongFolders& f) { f.move (juce::File (args["path"].toString()), args["folder"].toString()); });
    if (command == "saveTemplate")
        return chooseFile ("Save as template", "*.template", true, [this] (juce::File f)
        {
            song.saveTemplate (f.withFileExtension ("template"));
            sendSongs();
        });
    if (command == "newFromTemplate")
        return ifSafeToDiscard ([this, file = templatesFolder().getChildFile (args["name"].toString() + ".template")]
                                { song.restore (file); });
    if (command == "exportSong")
        return exportSong (juce::File (args["path"].toString()), args["name"].toString(), args["format"].toString());
    if (command == "openSong")
        return ifSafeToDiscard ([this, path = args["path"].toString()] { song.open (juce::File (path)); });
    if (command == "audioSettings")  return showAudioSettings();
    if (command == "useDefaultAudio") return useDefaultAudio();
    if (command == "calibrateMic")   return calibrateMicrophone();
    if (command == "hearNote")       return toggleNoteListener();
    if (command == "openSynth")      return openSynth (args["track"].toString());
    if (command == "openInstruments") return (void) hforge::instrumentsFolder().startAsProcess();

    if (command == "openSamples")
    {
        hforge::samplesFolder().createDirectory();
        hforge::samplesFolder().startAsProcess();
        return;
    }

    // row says where the sound goes: empty for the whole keyboard, or a drum name
    if (command == "addSound")
        return chooseFile ("Add a sound", "*.wav;*.mp3", false, [row = args["row"].toString()] (juce::File f)
        {
            hforge::addSample (f, row);
        });

    if (command == "openLoops")
    {
        hforge::loopsFolder().createDirectory();
        hforge::loopsFolder().startAsProcess();
        return;
    }

    if (command == "scanPlugins")
    {
        hforge::pluginsFolder().createDirectory();
        const auto failed = hforge::scanPlugins (*engine, hforge::pluginSearchPath());

        if (! failed.isEmpty())
            throw std::runtime_error (("Couldn't load: " + failed.joinIntoString (", ")).toStdString());

        return;
    }

    if (command == "openPluginsFolder")
    {
        hforge::pluginsFolder().createDirectory();
        hforge::pluginsFolder().startAsProcess();
        return;
    }

    if (command == "open")
        return ifSafeToDiscard ([this]
        {
            chooseFile ("Open song", "*.hforge", false, [this] (juce::File f)
            {
                song.open (f);
                browser.emitEventIfBrowserIsVisible ("opened", juce::var());
            });
        });

    if (command == "saveAs")
        return chooseFile ("Save song as", "*.hforge", true, [this] (juce::File f)
        {
            song.saveAs (f);
            recoveryFile().deleteFile();
        });

    if (command == "importMidi")
        return chooseFile ("Import MIDI", "*.mid;*.midi", false, [this] (juce::File f) { song.importMidi (f); });

    // args say which track and where, the picked file gets added to them.
    // The sound gets copied next to the song, so a song that was never saved gets saved first.
    if (command == "importAudio")
    {
        auto pick = [this, args]
        {
            chooseFile ("Import audio", "*.wav;*.mp3", false, [this, args] (juce::File f)
            {
                auto withFile = args.clone();
                withFile.getDynamicObject()->setProperty ("file", f.getFullPathName());
                hforge::runCommand (song, "importAudio", withFile);
            });
        };

        return song.file() == juce::File() ? save (pick) : pick();
    }

    // the take goes next to the song, so a song that was never saved gets saved first
    if (command == "record")
        return song.file() == juce::File() ? save ([this, args] { hforge::runCommand (song, "record", args); })
                                           : hforge::runCommand (song, "record", args);

    // bitDepth, sampleRate and loopOnly are optional, and only mean something to the audio formats
    if (command == "exportWav" || command == "exportFlac" || command == "exportMp3")
    {
        hforge::Song::ExportOptions options;
        options.bitDepth = (int) args.getProperty ("bitDepth", options.bitDepth);
        options.sampleRate = (double) args.getProperty ("sampleRate", options.sampleRate);
        options.loopOnly = (bool) args.getProperty ("loopOnly", options.loopOnly);

        if (command == "exportWav")
            return chooseFile ("Export WAV", "*.wav", true, [this, options] (juce::File f)
            {
                song.exportWav (f.withFileExtension ("wav"), options);
                reportLoudness (f.withFileExtension ("wav"));
            });

        if (command == "exportFlac")
            return chooseFile ("Export FLAC", "*.flac", true, [this, options] (juce::File f)
            {
                song.exportFlac (f.withFileExtension ("flac"), options);
                reportLoudness (f.withFileExtension ("flac"));
            });

        return chooseFile ("Export MP3", "*.mp3", true, [this, options] (juce::File f)
        {
            song.exportMp3 (f.withFileExtension ("mp3"), options);
            reportLoudness (f.withFileExtension ("mp3"));
        });
    }

    if (command == "exportMidi")
        return chooseFile ("Export MIDI", "*.mid", true,
                           [this] (juce::File f) { song.exportMidi (f.withFileExtension ("mid")); });

    // the name picked is a new folder with a WAV per track in it
    if (command == "exportStems")
        return chooseFile ("Export stems", "*", true, [this] (juce::File f) { song.exportStems (f); },
                           song.name() + " stems");

    hforge::runCommand (song, command, args);
}

// Renders a song from the picker without opening it in the editor. A second Song is loaded just for
// the render, then dropped.
void MainView::exportSong (const juce::File& file, const juce::String& name, const juce::String& format)
{
    const auto stems = format == "stems";

    if (format != "wav" && format != "flac" && format != "mp3" && format != "mid" && ! stems)
        throw std::runtime_error (("Can't export as " + format).toStdString());

    chooseFile ("Export " + format, stems ? "*" : "*." + format, true, [this, file, format, stems] (juce::File f)
    {
        hforge::Song other (*engine);
        other.open (file);

        if (stems)
            other.exportStems (f);
        else if (format == "wav")
            other.exportWav (f.withFileExtension (format));
        else if (format == "flac")
            other.exportFlac (f.withFileExtension (format));
        else if (format == "mid")
            other.exportMidi (f.withFileExtension (format));
        else
            other.exportMp3 (f.withFileExtension (format));
    }, stems ? name + " stems" : name + "." + format);
}

void MainView::chooseFile (const juce::String& title, const juce::String& pattern, bool saving,
                           std::function<void (juce::File)> use, const juce::String& suggestedName)
{
    using Flags = juce::FileBrowserComponent;
    const int flags = Flags::canSelectFiles
                        | (saving ? Flags::saveMode | Flags::warnAboutOverwriting : Flags::openMode);

    // song files start in the songs folder so they show up on the home screen
    const auto songFile = pattern == "*.hforge";
    const auto templateFile = pattern == "*.template";
    if (templateFile)
        templatesFolder().createDirectory();
    if (songFile)
        songsFolder().createDirectory();

    const auto folder = songFile ? songsFolder()
                      : templateFile ? templatesFolder()
                      : juce::File::getSpecialLocation (juce::File::userMusicDirectory);
    chooser = std::make_unique<juce::FileChooser> (title, suggestedName.isEmpty() ? folder : folder.getChildFile (suggestedName), pattern);
    chooser->launchAsync (flags, [this, use] (const juce::FileChooser& c)
    {
        // run it once this dialog is finished with, so `use` can open another one
        if (const auto file = c.getResult(); file != juce::File())
            juce::MessageManager::callAsync ([this, use, file] { attempt ([&] { use (file); }); });
    });
}

void MainView::save (std::function<void()> then)
{
    if (song.file() == juce::File())
        return chooseFile ("Save song as", "*.hforge", true, [this, then] (juce::File f)
        {
            song.saveAs (f);
            recoveryFile().deleteFile();
            then();
        });

    song.save();
    then();
}

void MainView::ifSafeToDiscard (std::function<void()> then)
{
    if (! song.hasUnsavedChanges())
    {
        attempt (then);
        return;
    }

    auto options = juce::MessageBoxOptions()
                       .withTitle ("Unsaved changes")
                       .withMessage ("Save changes to " + song.name() + " first?")
                       .withButton ("Save", 1)
                       .withButton ("Don't save", 2)
                       .withButton ("Cancel", 0)
                       .withAssociatedComponent (this);

    juce::AlertWindow::showAsync (options, [this, then] (int result)
    {
        if (result == 1)      attempt ([&] { save (then); });
        else if (result == 2)
        {
            recoveryFile().deleteFile();        // they chose to throw this song away
            attempt (then);
        }
    });
}

// the same as picking "Windows Audio" and the default input and output by hand in the audio dialog
void MainView::useDefaultAudio()
{
    auto& devices = engine->getDeviceManager().deviceManager;
    devices.setCurrentAudioDeviceType ("Windows Audio", true);

    auto* type = devices.getCurrentDeviceTypeObject();
    if (type == nullptr || type->getTypeName() != "Windows Audio")
        throw std::runtime_error ("Windows Audio isn't available");

    type->scanForDevices();
    const auto input = type->getDeviceNames (true) [type->getDefaultDeviceIndex (true)];
    const auto output = type->getDeviceNames (false) [type->getDefaultDeviceIndex (false)];

    auto setup = devices.getAudioDeviceSetup();
    setup.inputDeviceName = input;
    setup.outputDeviceName = output;
    setup.useDefaultInputChannels = true;
    setup.useDefaultOutputChannels = true;

    const auto error = devices.setAudioDeviceSetup (setup, true);
    if (error.isNotEmpty())
        throw std::runtime_error (error.toStdString());
}

void MainView::calibrateMicrophone()
{
    hforge::prepareMicrophone (*engine);
    hforge::runCommand (song, "stop", {});

    const auto explain = juce::MessageBoxOptions()
                             .withTitle ("Calibrate microphone")
                             .withMessage ("This plays a few clicks through your speakers and listens for them on your "
                                           "microphone, to find the delay between the two. Turn the speakers up, put the "
                                           "microphone where you sing, and keep the room quiet. Headphones won't work.")
                             .withButton ("Start", 1)
                             .withButton ("Cancel", 0)
                             .withAssociatedComponent (this);

    juce::AlertWindow::showAsync (explain, [this] (int result)
    {
        if (result != 1)
            return;

        attempt ([this]
        {
            calibration = std::make_unique<hforge::MicCalibration> (*engine, [this] (std::optional<double> delay)
            {
                const auto message = delay
                    ? "The microphone is " + juce::String (juce::roundToInt (*delay)) + " ms behind the speakers. "
                      "New recordings are moved earlier by that much so they line up."
                    : juce::String ("Couldn't hear the clicks. Turn the speakers up, move the microphone closer and try again.");

                juce::AlertWindow::showAsync (juce::MessageBoxOptions()
                                                  .withTitle ("Calibrate microphone")
                                                  .withMessage (message)
                                                  .withButton ("OK", 1)
                                                  .withAssociatedComponent (this),
                                              nullptr);
            });
        });
    });
}

// the note popup: the button opens it, the same button closes it
void MainView::toggleNoteListener()
{
    if (noteListener != nullptr)
    {
        noteListener.reset();
        return;
    }

    hforge::prepareMicrophone (*engine);

    NoteListener::Hooks hooks;
    hooks.beatHeard = [this] (double secondsAgo) -> std::optional<double>
    {
        auto& transport = song.edit().getTransport();

        if (! transport.isPlaying())
            return {};

        // the microphone hears late by the calibrated delay, on top of how old the sound already is
        // the input can be unplugged while listening
        auto input = engine->getDeviceManager().getDefaultWaveInDevice();
        const auto delay = secondsAgo + (input != nullptr ? input->getRecordAdjustmentMs() / 1000.0 : 0.0);
        return song.edit().tempoSequence.toBeats (transport.getPosition() - hforge::te::TimeDuration::fromSeconds (delay)).inBeats();
    };
    // the screen knows the track and key, so it sends the notes on to the song
    hooks.hummed = [this] (const juce::var& notes) { browser.emitEventIfBrowserIsVisible ("humNotes", notes); };

    noteListener = std::make_unique<NoteListener> (engine->getDeviceManager().deviceManager, *this, std::move (hooks));
}

void MainView::showAudioSettings()
{
    // juce's device picker can't take an extra "Windows default" entry, so the button sits on top of it
    struct AudioDialog : juce::Component
    {
        AudioDialog (juce::AudioDeviceManager& devices, std::function<void()> useDefault)
            : selector (devices, 0, 2, 2, 2, false, false, true, false)
        {
            windowsDefault.setButtonText ("Use Windows default");
            windowsDefault.onClick = std::move (useDefault);
            addAndMakeVisible (windowsDefault);
            addAndMakeVisible (selector);
            setSize (500, 490);
        }

        void resized() override
        {
            auto area = getLocalBounds();
            windowsDefault.setBounds (area.removeFromTop (40).reduced (8, 6));
            selector.setBounds (area);
        }

        juce::TextButton windowsDefault;
        juce::AudioDeviceSelectorComponent selector;
    };

    auto dialog = std::make_unique<AudioDialog> (engine->getDeviceManager().deviceManager, [this]
    {
        try { useDefaultAudio(); }
        catch (const std::exception& e)
        {
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Audio", e.what());
        }
    });

    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned (dialog.release());
    options.dialogTitle = "Audio settings";
    options.dialogBackgroundColour = juce::Colour (0xff2a2a2c);
    options.launchAsync();
}
