#include "SynthWindow.h"

using Browser = juce::WebBrowserComponent;

SynthWindow::SynthWindow (const juce::String& track,
                          std::function<Resource (const juce::String&)> resource,
                          std::function<void (const juce::String&, const juce::var&)> command,
                          std::function<void()> onClosed)
    : DocumentWindow ("Synth maker", juce::Colour (0xff222225), closeButton), trackId (track), closed (std::move (onClosed))
{
    auto options = Browser::Options()
        .withBackend (Browser::Options::Backend::webview2)
        .withWinWebView2Options (Browser::Options::WinWebView2()
            .withUserDataFolder (juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                                     .getChildFile ("HForge/WebView")))
        .withNativeIntegrationEnabled()
        .withResourceProvider (std::move (resource))
        .withNativeFunction ("command", [command] (const juce::Array<juce::var>& args, Browser::NativeFunctionCompletion done)
        {
            done (juce::var());
            command (args[0].toString(), args[1]);
        });

    auto page = std::make_unique<Browser> (options);
    browser = page.get();
    browser->goToURL (juce::URL (Browser::getResourceProviderRoot()).getChildURL ("synth.html").toString (true));

    setUsingNativeTitleBar (true);
    setContentOwned (page.release(), false);
    setResizable (true, false);
    setResizeLimits (700, 560, 1600, 1200);
    centreWithSize (840, 820);
    setAlwaysOnTop (true);      // otherwise it hides behind HForge, same as the plugin windows
    setVisible (true);
}

void SynthWindow::emit (const juce::String& event, const juce::var& value)
{
    browser->emitEventIfBrowserIsVisible (event, value);
}
