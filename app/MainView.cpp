#include "MainView.h"
#include "Commands.h"
#include "Instruments.h"
#include "Plugins.h"
#include "SongState.h"
#include <BinaryData.h>

using Browser = juce::WebBrowserComponent;

MainView::MainView() : browser (browserOptions())
{
    addAndMakeVisible (browser);
    browser.goToURL (Browser::getResourceProviderRoot());
    setSize (1400, 850);
    startTimerHz (30);
}

Browser::Options MainView::browserOptions()
{
    return Browser::Options()
        .withBackend (Browser::Options::Backend::webview2)
        .withWinWebView2Options (Browser::Options::WinWebView2()
            .withUserDataFolder (juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                                     .getChildFile ("HForge/WebView")))
        .withNativeIntegrationEnabled()
        .withResourceProvider ([this] (const juce::String& path) { return resource (path); })
        .withNativeFunction ("command", [this] (const juce::Array<juce::var>& args, Browser::NativeFunctionCompletion done)
        {
            done (juce::var());
            const auto command = args[0].toString();

            // play, seek and previews don't change the song, so don't redraw for them
            if (hforge::changesSong (command))
                attempt ([&] { handle (command, args[1]); });
            else
                report ([&] { hforge::runCommand (song, command, args[1]); });
        });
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
}

void MainView::timerCallback()
{
    browser.emitEventIfBrowserIsVisible ("transport", hforge::transportState (song));
}

void MainView::handle (const juce::String& command, const juce::var& args)
{
    if (command == "ready")          return;     // the state gets sent after every command
    if (command == "newSong")        return ifSafeToDiscard ([this] { song.createNew(); });
    if (command == "save")           return save ([] {});
    if (command == "audioSettings")  return showAudioSettings();
    if (command == "openInstruments") return (void) hforge::instrumentsFolder().startAsProcess();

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
            chooseFile ("Open song", "*.hforge", false, [this] (juce::File f) { song.open (f); });
        });

    if (command == "saveAs")
        return chooseFile ("Save song as", "*.hforge", true, [this] (juce::File f) { song.saveAs (f); });

    if (command == "importMidi")
        return chooseFile ("Import MIDI", "*.mid;*.midi", false, [this] (juce::File f) { song.importMidi (f); });

    if (command == "exportWav")
        return chooseFile ("Export WAV", "*.wav", true,
                           [this] (juce::File f) { song.exportWav (f.withFileExtension ("wav")); });

    hforge::runCommand (song, command, args);
}

void MainView::chooseFile (const juce::String& title, const juce::String& pattern, bool saving,
                           std::function<void (juce::File)> use)
{
    using Flags = juce::FileBrowserComponent;
    const int flags = Flags::canSelectFiles
                        | (saving ? Flags::saveMode | Flags::warnAboutOverwriting : Flags::openMode);

    chooser = std::make_unique<juce::FileChooser> (title, juce::File::getSpecialLocation (juce::File::userMusicDirectory),
                                                   pattern);
    chooser->launchAsync (flags, [this, use] (const juce::FileChooser& c)
    {
        if (const auto file = c.getResult(); file != juce::File())
            attempt ([&] { use (file); });
    });
}

void MainView::save (std::function<void()> then)
{
    if (song.file() == juce::File())
        return chooseFile ("Save song as", "*.hforge", true, [this, then] (juce::File f)
        {
            song.saveAs (f);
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
        else if (result == 2) attempt (then);
    });
}

void MainView::showAudioSettings()
{
    auto selector = std::make_unique<juce::AudioDeviceSelectorComponent> (
        engine->getDeviceManager().deviceManager, 0, 2, 2, 2, false, false, true, false);
    selector->setSize (500, 450);

    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned (selector.release());
    options.dialogTitle = "Audio settings";
    options.dialogBackgroundColour = juce::Colour (0xff2a2a2c);
    options.launchAsync();
}
