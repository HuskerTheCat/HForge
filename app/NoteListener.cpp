#include "NoteListener.h"
#include "PitchDetector.h"
#include <array>
#include <deque>
#include <optional>
#include <tuple>
#define NOMINMAX
#include <windows.h>

namespace
{
    const auto orange = juce::Colour (0xffff8a1f);
    const auto panelGrey = juce::Colour (0xff2a2a2c);

    // The screen is a web view that would cover anything drawn over it, so the popup is windows of its
    // own. They're owned by the app window: they stay on top of it, but not of other programs, and
    // they hide when it minimizes.
    void floatOver (juce::Component& popup, juce::Component& app, int styleFlags)
    {
        popup.addToDesktop (juce::ComponentPeer::windowIsTemporary | styleFlags);
        SetWindowLongPtrW ((HWND) popup.getWindowHandle(), GWLP_HWNDPARENT,
                           (LONG_PTR) app.getTopLevelComponent()->getWindowHandle());
    }
}

// A piano down the left and the last few seconds of the pitch scrolling past on the right,
// one row per key, so you can see exactly where a note lands.
class NoteListener::Overlay : public juce::Component
{
public:
    Overlay (juce::Component& app, const Settings& s) : appWindow (app), settings (s)
    {
        setOpaque (true);
        setSize (width, headerHeight + rows * rowHeight);
        floatOver (*this, appWindow, juce::ComponentPeer::windowIgnoresMouseClicks);     // clicks go straight through
        follow();
        setVisible (true);
    }

    // sits in the top right of the app window, below the title bar and top bar
    void follow()
    {
        const auto frame = appWindow.getTopLevelComponent()->getScreenBounds();
        setTopLeftPosition (frame.getRight() - getWidth() - 24, frame.getY() + 110);
    }

    // The pitch just heard as a (fractional) piano key, or nothing.
    void hear (std::optional<float> midi)
    {
        trace.push_back (midi);

        if ((int) trace.size() > traceLength)
            trace.pop_front();

        smoothed = median();

        // the keys on show follow the voice once it nears an edge
        if (smoothed && (*smoothed < lowest + 3 || *smoothed > lowest + rows - 4))
            lowest = juce::roundToInt (*smoothed) - rows / 2;

        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (panelGrey);

        paintHeader (g, orange);
        paintKeys (g, orange);
        paintTrace (g, orange);

        g.setColour (orange);
        g.drawRect (getLocalBounds(), 2);
    }

private:
    static constexpr int width = 420;
    static constexpr int headerHeight = 54;
    static constexpr int pianoWidth = 50;
    static constexpr int rows = 24;             // two octaves
    static constexpr int rowHeight = 10;
    static constexpr int traceLength = 80;      // 4 seconds

    // the middle of the last few readings, which ignores the odd wild one where a plain average wouldn't
    std::optional<float> median() const
    {
        std::vector<float> recent;
        const int from = std::max (0, (int) trace.size() - settings.smoothing);

        for (int i = from; i < (int) trace.size(); ++i)
            if (trace[i])
                recent.push_back (*trace[i]);

        if (recent.empty())
            return {};

        std::sort (recent.begin(), recent.end());
        return recent[recent.size() / 2];
    }

    float rowTop (int midi) const   { return (float) (headerHeight + (rows - 1 - (midi - lowest)) * rowHeight); }
    static bool isBlack (int midi)  { const int n = ((midi % 12) + 12) % 12; return n == 1 || n == 3 || n == 6 || n == 8 || n == 10; }

    void paintHeader (juce::Graphics& g, juce::Colour orange)
    {
        auto area = getLocalBounds().removeFromTop (headerHeight).reduced (10, 0);

        if (! smoothed)
        {
            g.setColour (juce::Colours::lightgrey);
            g.setFont (juce::Font (16.0f));
            g.drawText ("hum or play a note", area, juce::Justification::centredLeft);
            return;
        }

        const auto heard = hforge::nearestNote (*smoothed);
        g.setColour (orange);
        g.setFont (juce::Font (40.0f, juce::Font::bold));
        g.drawText (hforge::noteName (heard.midi), area.removeFromLeft (110), juce::Justification::centredLeft);
        g.setColour (juce::Colours::lightgrey);
        g.setFont (juce::Font (16.0f));
        g.drawText (heard.cents == 0 ? juce::String ("in tune")
                                     : juce::String (heard.cents > 0 ? "+" : "") + juce::String (heard.cents) + " cents",
                    area, juce::Justification::centredLeft);
    }

    void paintKeys (juce::Graphics& g, juce::Colour orange)
    {
        const auto picked = smoothed ? hforge::nearestNote (*smoothed).midi : -1;
        g.setFont (juce::Font (9.0f));

        for (int midi = lowest; midi < lowest + rows; ++midi)
        {
            const auto top = rowTop (midi);
            const auto key = juce::Rectangle<float> (0.0f, top, (float) pianoWidth, (float) rowHeight);
            const auto across = key.withLeft ((float) pianoWidth).withRight ((float) getWidth());

            // the row across the graph, so a key lines up with its place in the trace
            g.setColour (isBlack (midi) ? juce::Colour (0xff232325) : juce::Colour (0xff303033));
            g.fillRect (across);

            if (isBlack (midi))
            {
                g.setColour (midi == picked ? orange : juce::Colour (0xff111111));
                g.fillRect (key.withWidth (pianoWidth * 0.6f));
                g.setColour (juce::Colour (0xffe8e8e8));
                g.fillRect (key.withLeft (pianoWidth * 0.6f).reduced (0.0f, 0.5f));
            }
            else
            {
                g.setColour (midi == picked ? orange : juce::Colour (0xffe8e8e8));
                g.fillRect (key.reduced (0.0f, 0.5f));
            }

            if (midi % 12 == 0)
            {
                g.setColour (juce::Colours::black);
                g.drawText (juce::String (hforge::noteName (midi)), key.withLeft (pianoWidth * 0.6f).toNearestInt(),
                            juce::Justification::centred);
            }

            if (midi == picked)
            {
                g.setColour (orange.withAlpha (0.25f));
                g.fillRect (across);
            }
        }
    }

    void paintTrace (juce::Graphics& g, juce::Colour orange)
    {
        const auto graph = juce::Rectangle<int> (pianoWidth, headerHeight, getWidth() - pianoWidth, rows * rowHeight);
        const auto step = graph.getWidth() / (float) (traceLength - 1);

        // newest on the right. A gap in the voice breaks the line.
        juce::Path line;
        bool drawing = false;

        for (int i = 0; i < (int) trace.size(); ++i)
        {
            if (! trace[i])
            {
                drawing = false;
                continue;
            }

            const auto x = graph.getX() + (traceLength - (int) trace.size() + i) * step;
            const auto y = rowTop (lowest) + rowHeight - (*trace[i] - lowest + 0.5f) * rowHeight;

            if (drawing)
                line.lineTo (x, y);
            else
                line.startNewSubPath (x, y);

            drawing = true;
        }

        g.saveState();
        g.reduceClipRegion (graph);
        g.setColour (orange);
        g.strokePath (line, juce::PathStrokeType (2.0f));
        g.restoreState();
    }

    juce::Component& appWindow;
    const Settings& settings;
    std::deque<std::optional<float>> trace;     // oldest first, empty entries are silence
    std::optional<float> smoothed;
    int lowest = 48;                            // the bottom key shown
};

// The strip under the popup. This one takes clicks: the button to hum notes into the song, and the settings.
class NoteListener::Panel : public juce::Component
{
public:
    Panel (juce::Component& app, Settings& s, std::function<void (bool)> humToggled) : appWindow (app), settings (s)
    {
        arm.setClickingTogglesState (true);
        arm.setColour (juce::TextButton::buttonOnColourId, orange);
        arm.onClick = [this, humToggled]
        {
            arm.setButtonText (arm.getToggleState() ? "Stop humming" : "Hum into track");
            humToggled (arm.getToggleState());
        };

        more.onClick = [this] { open = ! open; resized(); };

        smoothing.addItem ("Quick (changes fast)", 4);
        smoothing.addItem ("Normal", 8);
        smoothing.addItem ("Smooth (steady)", 16);
        smoothing.setSelectedId (settings.smoothing, juce::dontSendNotification);
        smoothing.onChange = [this] { settings.smoothing = smoothing.getSelectedId(); };

        notes.addItem ("Snap to the song's key", 1);
        notes.addItem ("Any note", 2);
        notes.setSelectedId (settings.snapToKey ? 1 : 2, juce::dontSendNotification);
        notes.onChange = [this] { settings.snapToKey = notes.getSelectedId() == 1; };

        for (auto [id, name, beats] : grids)
            grid.addItem (name, id);

        grid.setSelectedId (3, juce::dontSendNotification);
        grid.onChange = [this] { settings.grid = std::get<2> (grids[grid.getSelectedId() - 1]); };

        status.setColour (juce::Label::textColourId, juce::Colours::lightgrey);
        status.setFont (juce::Font (14.0f));

        const char* names[] = { "Smoothing", "Notes", "Timing" };
        for (int i = 0; i < 3; ++i)
        {
            labels[i].setText (names[i], juce::dontSendNotification);
            labels[i].setColour (juce::Label::textColourId, juce::Colours::lightgrey);
            addChildComponent (labels[i]);
        }

        for (auto* child : std::initializer_list<juce::Component*> { &arm, &status, &more })
            addAndMakeVisible (child);
        for (auto* child : std::initializer_list<juce::Component*> { &smoothing, &notes, &grid })
            addChildComponent (child);

        floatOver (*this, appWindow, 0);
        resized();
    }

    void setStatus (const juce::String& text) { status.setText (text, juce::dontSendNotification); }

    // sits right under the popup
    void follow (juce::Rectangle<int> above) { setTopLeftPosition (above.getX(), above.getBottom()); }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (panelGrey);
        g.setColour (orange);
        g.drawRect (getLocalBounds(), 2);
    }

    void resized() override
    {
        // setSize inside resized would loop, so only the first call after a toggle gets to change it
        const int height = open ? closedHeight + 3 * rowHeight + 6 : closedHeight;
        if (getHeight() != height || getWidth() != width)
        {
            setSize (width, height);
            return;
        }

        arm.setBounds (8, 6, 140, 28);
        status.setBounds (156, 6, 160, 28);
        more.setBounds (width - 98, 6, 90, 28);
        more.setButtonText (open ? "Settings ^" : "Settings v");

        juce::Component* rows[][2] = { { &labels[0], &smoothing }, { &labels[1], &notes }, { &labels[2], &grid } };
        for (int i = 0; i < 3; ++i)
        {
            rows[i][0]->setBounds (10, closedHeight + i * rowHeight, 90, 26);
            rows[i][1]->setBounds (106, closedHeight + i * rowHeight, width - 118, 26);
            rows[i][0]->setVisible (open);
            rows[i][1]->setVisible (open);
        }
    }

private:
    static constexpr int width = 420;
    static constexpr int closedHeight = 40;
    static constexpr int rowHeight = 32;

    // each way to snap the start and end of a note: id, name, beats
    static inline const std::array<std::tuple<int, const char*, double>, 4> grids {{
        { 1, "Quarter notes", 1.0 }, { 2, "Eighth notes", 0.5 }, { 3, "Sixteenth notes", 0.25 }, { 4, "Thirty-second notes", 0.125 } }};

    juce::Component& appWindow;
    Settings& settings;
    bool open = false;
    juce::TextButton arm { "Hum into track" }, more { "Settings v" };
    juce::Label status;
    juce::Label labels[3];
    juce::ComboBox smoothing, notes, grid;
};

NoteListener::NoteListener (juce::AudioDeviceManager& manager, juce::Component& app, Hooks h)
    : devices (manager), hooks (std::move (h))
{
    auto* device = devices.getCurrentAudioDevice();

    if (device == nullptr || device->getActiveInputChannels().isZero())
        throw std::runtime_error ("The audio device has no microphone input. Pick one in Settings > Audio");

    overlay = std::make_unique<Overlay> (app, settings);
    panel = std::make_unique<Panel> (app, settings, [this] (bool on) { humToggled (on); });
    panel->follow (overlay->getScreenBounds());
    panel->setVisible (true);
    devices.addAudioCallback (this);
    startTimerHz (20);
}

NoteListener::~NoteListener()
{
    devices.removeAudioCallback (this);
}

void NoteListener::audioDeviceAboutToStart (juce::AudioIODevice* device)
{
    sampleRate = device->getCurrentSampleRate();
}

void NoteListener::audioDeviceIOCallbackWithContext (const float* const* inputs, int numInputs, float* const* outputs,
                                                     int numOutputs, int numSamples,
                                                     const juce::AudioIODeviceCallbackContext&)
{
    // the song's own callback fills the speakers, this one adds nothing
    for (int channel = 0; channel < numOutputs; ++channel)
        juce::FloatVectorOperations::clear (outputs[channel], numSamples);

    if (numInputs == 0 || inputs[0] == nullptr)
        return;

    const juce::SpinLock::ScopedTryLockType tryLock (lock);

    if (! tryLock.isLocked())
        return;

    const int keep = window - std::min (numSamples, window);
    std::copy (latest.begin() + (window - keep), latest.end(), latest.begin());
    std::copy (inputs[0] + (numSamples - (window - keep)), inputs[0] + numSamples, latest.begin() + keep);
}

void NoteListener::timerCallback()
{
    std::array<float, window> copy;
    {
        const juce::SpinLock::ScopedLockType scoped (lock);
        copy = latest;
    }

    overlay->follow();
    panel->follow (overlay->getScreenBounds());

    const auto heard = hforge::detectPitch (copy.data(), window, sampleRate);
    const auto pitch = heard ? std::optional<float> (hforge::midiOf (*heard)) : std::nullopt;
    overlay->hear (pitch);
    hum (pitch);
}

void NoteListener::humToggled (bool on)
{
    humResult = {};

    if (on)
        humming.take();         // nothing left over from before
    else
        sendHummed();

    humOn = on;
    panel->setStatus (humResult);
}

// While humming is on, every reading goes to the notes being made, as long as the song is playing.
// When it stops playing, what was hummed goes into the song.
void NoteListener::hum (std::optional<double> pitch)
{
    if (! humOn)
        return;

    const auto beat = hooks.beatHeard (window / 2.0 / sampleRate);   // the sound is as old as half the window

    if (beat)
    {
        humming.add (*beat, pitch);
        panel->setStatus ("listening...");
        wasPlaying = true;
        return;
    }

    if (wasPlaying)
    {
        wasPlaying = false;
        sendHummed();
    }

    panel->setStatus (humResult.isEmpty() ? "press play, then hum" : humResult);
}

void NoteListener::sendHummed()
{
    const auto notes = humming.take();

    if (notes.empty())
    {
        humResult = "no notes heard";
        return;
    }

    juce::Array<juce::var> list;

    for (auto& n : notes)
    {
        auto note = new juce::DynamicObject();
        note->setProperty ("pitch", n.pitch);
        note->setProperty ("start", n.start);
        note->setProperty ("length", n.length);
        list.add (juce::var (note));
    }

    auto result = new juce::DynamicObject();
    result->setProperty ("notes", list);
    result->setProperty ("snapKey", settings.snapToKey);
    result->setProperty ("grid", settings.grid);
    hooks.hummed (juce::var (result));
    humResult = "added " + juce::String ((int) notes.size()) + (notes.size() == 1 ? " note" : " notes");
}
