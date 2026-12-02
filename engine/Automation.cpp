#include "Automation.h"
#include "Effects.h"
#include "Plugins.h"

namespace hforge
{
static void addKnob (std::vector<Knob>& found, te::AutomatableParameter& p, const juce::String& name)
{
    found.push_back ({ p.getPlugin()->itemID.toString() + "/" + p.paramID, name, &p });
}

static void addPluginKnobs (std::vector<Knob>& found, te::Plugin& plugin)
{
    for (auto p : plugin.getAutomatableParameters())
        addKnob (found, *p, effectName (plugin) + ": " + knobName (*p));
}

std::vector<Knob> knobs (te::AudioTrack& track)
{
    std::vector<Knob> found;

    auto mixer = track.getVolumePlugin();
    addKnob (found, *mixer->volParam, "Volume");
    addKnob (found, *mixer->panParam, "Pan");

    for (auto plugin : track.pluginList)
        if (isEffect (*plugin) || instrumentOf (*plugin).isNotEmpty())
            addPluginKnobs (found, *plugin);

    return found;
}

std::vector<Knob> masterKnobs (te::Edit& edit)
{
    std::vector<Knob> found;
    addKnob (found, *edit.getMasterVolumePlugin()->volParam, "Master volume");

    for (auto plugin : edit.getMasterPluginList())
        if (isEffect (*plugin))
            addPluginKnobs (found, *plugin);

    return found;
}

Knob findKnob (te::AudioTrack& track, const juce::String& key)
{
    for (auto& k : knobs (track))
        if (k.key == key)
            return k;

    throw std::runtime_error ("That knob is gone");
}

void setPoints (te::AutomatableParameter& p, std::vector<Point> next)
{
    auto um = &p.getEdit().getUndoManager();
    auto& curve = p.getCurve();

    std::stable_sort (next.begin(), next.end(), [] (auto& a, auto& b) { return a.beat < b.beat; });
    curve.clear (um);

    for (auto& point : next)
        curve.addPoint (te::EditPosition (te::BeatPosition::fromBeats (point.beat)),
                        p.valueRange.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, point.value)),
                        juce::jlimit (-0.5f, 0.5f, point.curve), um);

    if (next.empty())
        restoreKnob (p);    // back to where the knob was left
}

std::vector<Point> points (te::AutomatableParameter& p)
{
    std::vector<Point> found;
    auto& curve = p.getCurve();
    auto& tempo = p.getEdit().tempoSequence;

    for (int i = 0; i < curve.getNumPoints(); ++i)
        found.push_back ({ te::toBeats (curve.getPointPosition (i), tempo).inBeats(),
                           p.valueRange.convertTo0to1 (curve.getPointValue (i)), curve.getPointCurve (i) });

    return found;
}

void rideKnob (te::AutomatableParameter& p, float value)
{
    p.getCurve().state.setProperty (te::IDs::bypass, true, nullptr);
    p.setParameter (p.valueRange.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, value)), juce::sendNotificationSync);
}

void endRide (te::AutomatableParameter& p)
{
    p.getCurve().state.setProperty (te::IDs::bypass, false, nullptr);
}

void setLineEnabled (te::AutomatableParameter& p, bool enabled)
{
    p.getCurve().state.setProperty (te::IDs::bypass, ! enabled, &p.getEdit().getUndoManager());

    if (! enabled)
        restoreKnob (p);
}

bool isLineEnabled (te::AutomatableParameter& p)
{
    return ! (bool) p.getCurve().state[te::IDs::bypass];
}
}
