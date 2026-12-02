#include "MainView.h"

class MainWindow : public juce::DocumentWindow
{
public:
    MainWindow() : DocumentWindow ("HForge", juce::Colour (0xff1e1e1f), allButtons)
    {
        setUsingNativeTitleBar (true);
        setContentOwned (new MainView(), true);
        setResizable (true, false);
        centreWithSize (getWidth(), getHeight());
        setVisible (true);
    }

    void closeButtonPressed() override
    {
        juce::JUCEApplication::getInstance()->systemRequestedQuit();
    }

    MainView& view()    { return *static_cast<MainView*> (getContentComponent()); }
};

class HForgeApp : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override       { return JUCE_APPLICATION_NAME_STRING; }
    const juce::String getApplicationVersion() override    { return JUCE_APPLICATION_VERSION_STRING; }

    void initialise (const juce::String& commandLine) override
    {
        // plugin scans run in a copy of this app so a crashing plugin only takes the copy down
        if (tracktion::PluginManager::startChildProcessPluginScan (commandLine))
            return;

        window = std::make_unique<MainWindow>();
    }
    void shutdown() override                               { window = nullptr; }

    void systemRequestedQuit() override
    {
        if (window == nullptr)      // the plugin scanning process has no window
            return quit();

        window->view().ifSafeToDiscard ([] { quit(); });
    }

private:
    std::unique_ptr<MainWindow> window;
};

START_JUCE_APPLICATION (HForgeApp)
