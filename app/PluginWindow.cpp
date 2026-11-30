#include "PluginWindow.h"

namespace te = hforge::te;

namespace
{
    class PluginWindow : public juce::DocumentWindow
    {
    public:
        PluginWindow (te::PluginWindowState& s, const juce::String& title, juce::AudioProcessorEditor* editor)
            : DocumentWindow (title, juce::Colour (0xff2a2a2c), closeButton), state (s)
        {
            setUsingNativeTitleBar (true);
            setContentOwned (editor, true);
            setResizable (editor->isResizable(), false);
            setAlwaysOnTop (true);      // otherwise it hides behind HForge
            centreWithSize (getWidth(), getHeight());
        }

        // this deletes the window
        void closeButtonPressed() override      { state.closeWindowExplicitly(); }

    private:
        te::PluginWindowState& state;
    };
}

std::unique_ptr<juce::Component> AppUI::createPluginWindow (te::PluginWindowState& state)
{
    auto owner = dynamic_cast<te::Plugin::WindowState*> (&state);

    if (owner == nullptr)
        return {};

    auto external = dynamic_cast<te::ExternalPlugin*> (&owner->plugin);
    auto instance = external != nullptr ? external->getAudioPluginInstance() : nullptr;

    if (instance == nullptr)
        return {};

    juce::AudioProcessorEditor* editor = instance->hasEditor() ? instance->createEditorIfNeeded()
                                                              : new juce::GenericAudioProcessorEditor (*instance);

    if (editor == nullptr)
        return {};

    auto window = std::make_unique<PluginWindow> (state, external->getName(), editor);
    window->addToDesktop();
    return window;
}
