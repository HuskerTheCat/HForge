#include "Effects.h"
#include "Fx.h"
#include "Plugins.h"

namespace hforge
{
namespace
{
    // Airwindows knobs don't keep themselves in the song, so we store them under this
    juce::Identifier storedKnob (const juce::String& paramID)    { return "knob_" + paramID.replaceCharacter (' ', '_'); }

    EffectSetting knob (const char* paramID, const char* name, float start)
    {
        return { storedKnob (paramID), name, 0.0f, 1.0f, start, "percent" };
    }

    template <typename... Plugins>
    void registerTypes (te::PluginManager& manager)    { (manager.createBuiltInType<Plugins>(), ...); }
}

void registerEffects (te::Engine& engine)
{
    registerTypes<te::AirWindowsToTape5, te::AirWindowsDensity, te::AirWindowsDrive, te::AirWindowsDeRez2,
                  te::AirWindowsButterComp2, te::AirWindowsPressure4, te::AirWindowsPop, te::AirWindowsDeEss,
                  te::AirWindowsMV, te::AirWindowsTapeDelay, te::AirWindowsWider, te::AirWindowsVibrato,
                  te::AirWindowsTremolo, te::AirWindowsLowpass2, te::AirWindowsHighpass2, te::AirWindowsHardVacuum,
                  te::AirWindowsDesk4, te::AirWindowsFracture, te::AirWindowsChorusEnsemble, te::AirWindowsMelt,
                  te::AirWindowsDistance2, te::AirWindowsPocketVerbs, te::AirWindowsCojones, te::AirWindowsIronOxide5,
                  te::AirWindowsToVinyl4, te::AirWindowsTapeFat, te::AirWindowsFloor, te::AirWindowsNonlinearSpace,
                  te::AirWindowsBassDrive, te::AirWindowsBite, te::AirWindowsLoud, te::AirWindowsDrumSlam,
                  te::AirWindowsHolt, te::AirWindowsCapacitor, te::AirWindowsToneSlant, te::AirWindowsEnsemble,
                  te::AirWindowsPodcast, te::AirWindowsPyewacket> (engine.getPluginManager());
    registerOwnEffects (engine.getPluginManager());
}

const std::vector<EffectType>& effectTypes()
{
    namespace id = te::IDs;

    static const std::vector<EffectType> types
    {
        { te::ReverbPlugin::xmlTypeName, "Reverb", "Reverb", {
            { id::roomSize, "Room size", 0.0f, 1.0f, 0.5f, "percent" },
            { id::damp,     "Damping",   0.0f, 1.0f, 0.5f, "percent" },
            { id::wet,      "Reverb",    0.0f, 1.0f, 0.33f, "percent" },
            { id::dry,      "Original",  0.0f, 1.0f, 0.5f, "percent" },
            { id::width,    "Width",     0.0f, 1.0f, 1.0f, "percent" } } },

        { te::DelayPlugin::xmlTypeName, "Delay", "Delay", {
            { id::length,   "Time",      20.0f, 1000.0f, 300.0f, "ms" },
            { id::feedback, "Repeats",   -30.0f, 0.0f, -8.0f, "db" },
            { id::mix,      "Mix",       0.0f, 1.0f, 0.3f, "percent" } } },

        { te::EqualiserPlugin::xmlTypeName, "EQ", "EQ and filters", {
            { id::loGain,   "Bass",      -20.0f, 20.0f, 0.0f, "db" },
            { id::midGain1, "Mid",       -20.0f, 20.0f, 0.0f, "db" },
            { id::hiGain,   "Treble",    -20.0f, 20.0f, 0.0f, "db" },
            { id::loFreq,   "Bass at",   20.0f, 500.0f, 100.0f, "hz" },
            { id::midFreq1, "Mid at",    200.0f, 8000.0f, 1500.0f, "hz" },
            { id::hiFreq,   "Treble at", 2000.0f, 18000.0f, 6000.0f, "hz" } } },

        { te::CompressorPlugin::xmlTypeName, "Compressor", "Dynamics", {
            { id::threshold, "Threshold", 0.01f, 1.0f, 0.1f, "gain" },
            { id::ratio,     "Ratio",     0.05f, 0.95f, 0.35f, "ratio" },
            { id::attack,    "Attack",    0.3f, 200.0f, 20.0f, "ms" },
            { id::release,   "Release",   10.0f, 300.0f, 100.0f, "ms" },
            { id::outputDb,  "Output",    -10.0f, 24.0f, 0.0f, "db" } } },

        { te::ChorusPlugin::xmlTypeName, "Chorus", "Modulation", {
            { id::depthMs,       "Depth", 0.1f, 10.0f, 3.0f, "ms" },
            { id::speedHz,       "Speed", 0.1f, 10.0f, 1.0f, "hz" },
            { id::width,         "Width", 0.0f, 1.0f, 0.5f, "percent" },
            { id::mixProportion, "Mix",   0.0f, 1.0f, 0.5f, "percent" } } },

        { te::PhaserPlugin::xmlTypeName, "Phaser", "Modulation", {
            { id::depth,    "Depth",    0.0f, 8.0f, 5.0f, "" },
            { id::rate,     "Speed",    0.05f, 2.0f, 0.4f, "hz" },
            { id::feedback, "Feedback", 0.0f, 0.95f, 0.7f, "percent" } } },

        // Airwindows, by Chris Johnson
        { te::AirWindowsToTape5::xmlTypeName, "Tape", "Distortion and tape", {
            knob ("louder", "Drive", 0.5f), knob ("softer", "Soften", 0.3f), knob ("fatter", "Fatten", 0.3f),
            knob ("flutter", "Wobble", 0.1f), knob ("output", "Output", 0.8f) } },

        { te::AirWindowsDensity::xmlTypeName, "Saturation", "Distortion and tape", {
            knob ("density", "Drive", 0.5f), knob ("highpass", "Low cut", 0.0f), knob ("outlevel", "Output", 0.8f) } },

        { te::AirWindowsDrive::xmlTypeName, "Distortion", "Distortion and tape", {
            knob ("drive", "Drive", 0.7f), knob ("highpass", "Low cut", 0.0f), knob ("outlevel", "Output", 0.7f) } },

        { te::AirWindowsDeRez2::xmlTypeName, "Lo-fi", "Distortion and tape", {
            knob ("rate", "Sample rate", 0.35f), knob ("rez", "Bit depth", 0.4f) } },

        { te::AirWindowsHardVacuum::xmlTypeName, "Tube", "Distortion and tape", {
            knob ("drive", "Drive", 0.4f), knob ("warmth", "Warmth", 0.4f), knob ("aura", "Sparkle", 0.3f),
            knob ("output", "Output", 1.0f) } },

        { te::AirWindowsDesk4::xmlTypeName, "Analog desk", "Distortion and tape", {
            knob ("overdrive", "Drive", 0.5f), knob ("hichoke", "Soften highs", 0.3f), knob ("powersag", "Sag", 0.3f),
            knob ("frequency", "Tone", 0.54f), knob ("outputtrim", "Output", 0.84f) } },

        { te::AirWindowsFracture::xmlTypeName, "Crunch", "Distortion and tape", {
            knob ("drive", "Drive", 0.5f), knob ("fracture", "Edge", 0.5f), knob ("outlvl", "Output", 0.8f) } },

        { te::AirWindowsButterComp2::xmlTypeName, "Glue compressor", "Dynamics", {
            knob ("compress", "Squeeze", 0.5f), knob ("output", "Output", 0.5f) } },

        { te::AirWindowsPressure4::xmlTypeName, "Heavy compressor", "Dynamics", {
            knob ("pressure", "Squeeze", 0.5f), knob ("speed", "Speed", 0.2f), knob ("outputgain", "Output", 1.0f) } },

        { te::AirWindowsPop::xmlTypeName, "Pop compressor", "Dynamics", {
            knob ("intenst", "Squeeze", 0.5f), knob ("output", "Output", 1.0f) } },

        { te::AirWindowsDeEss::xmlTypeName, "De-esser", "Dynamics", {
            knob ("intense", "Amount", 0.5f), knob ("maxds", "Max cut", 0.5f), knob ("freq", "Tone", 0.5f) } },

        { te::AirWindowsMV::xmlTypeName, "Big reverb", "Reverb", {
            knob ("depth", "Size", 0.6f), knob ("bright", "Brightness", 0.5f), knob ("regen", "Tail", 0.5f),
            { id::wet, "Reverb", 0.0f, 1.0f, 0.35f, "percent" },
            { id::dry, "Original", 0.0f, 1.0f, 1.0f, "percent" } } },

        { te::AirWindowsTapeDelay::xmlTypeName, "Tape echo", "Delay", {
            knob ("delay", "Time", 0.5f), knob ("feedbak", "Repeats", 0.4f), knob ("wet", "Echo", 0.4f),
            knob ("dry", "Original", 1.0f) } },

        { te::AirWindowsWider::xmlTypeName, "Widener", "Stereo and space", {
            knob ("width", "Width", 0.7f), knob ("center", "Center", 0.5f) } },

        { te::AirWindowsDistance2::xmlTypeName, "Distance", "Stereo and space", {
            knob ("atmosph", "Air", 0.85f), knob ("darken", "Darken", 0.7f) } },

        { te::AirWindowsPocketVerbs::xmlTypeName, "Small room", "Reverb", {
            knob ("type", "Room type", 0.3f), knob ("size", "Size", 0.5f), knob ("gating", "Cut tail", 0.0f),
            { id::wet, "Reverb", 0.0f, 1.0f, 0.5f, "percent" },
            { id::dry, "Original", 0.0f, 1.0f, 1.0f, "percent" } } },

        { te::AirWindowsVibrato::xmlTypeName, "Vibrato", "Modulation", {
            knob ("speed", "Speed", 0.3f), knob ("depth", "Depth", 0.3f) } },

        { te::AirWindowsTremolo::xmlTypeName, "Tremolo", "Modulation", {
            knob ("speed", "Speed", 0.5f), knob ("depth", "Depth", 0.7f) } },

        { te::AirWindowsChorusEnsemble::xmlTypeName, "Ensemble chorus", "Modulation", {
            knob ("speed", "Speed", 0.5f), knob ("range", "Range", 0.5f),
            { id::wet, "Chorus", 0.0f, 1.0f, 0.8f, "percent" },
            { id::dry, "Original", 0.0f, 1.0f, 1.0f, "percent" } } },

        { te::AirWindowsMelt::xmlTypeName, "Melt", "Modulation", {
            knob ("depth", "Depth", 0.25f), knob ("range", "Range", 0.75f), knob ("output", "Output", 1.0f) } },

        { te::AirWindowsLowpass2::xmlTypeName, "Low-pass", "EQ and filters", {
            knob ("lowpass", "Darkness", 0.6f) } },

        { te::AirWindowsHighpass2::xmlTypeName, "High-pass", "EQ and filters", {
            knob ("hipass", "Thin out", 0.6f) } },

        { te::AirWindowsNonlinearSpace::xmlTypeName, "Plate", "Reverb", {
            knob ("smprate", "Size", 0.3f), knob ("livenes", "Liveness", 0.5f), knob ("treble", "Treble", 0.5f),
            knob ("bass", "Bass", 0.5f), knob ("nonlin", "Warp", 0.5f),
            { id::wet, "Reverb", 0.0f, 1.0f, 0.4f, "percent" },
            { id::dry, "Original", 0.0f, 1.0f, 1.0f, "percent" } } },

        { te::AirWindowsHolt::xmlTypeName, "Resonant filter", "EQ and filters", {
            knob ("freq", "Cutoff", 0.5f), knob ("reso", "Resonance", 0.5f), knob ("poles", "Steepness", 1.0f),
            knob ("output", "Output", 1.0f) } },

        { te::AirWindowsCapacitor::xmlTypeName, "Band filter", "EQ and filters", {
            knob ("lowpass", "Low-pass", 0.5f), knob ("highpass", "High-pass", 0.3f) } },

        { te::AirWindowsToneSlant::xmlTypeName, "Tone tilt", "EQ and filters", {
            knob ("voicing", "Voicing", 0.8f), knob ("highs", "Highs", 0.8f) } },

        { te::AirWindowsLoud::xmlTypeName, "Loudener", "Dynamics", {
            knob ("boost", "Boost", 0.5f), knob ("outputlevel", "Output", 1.0f) } },

        { te::AirWindowsDrumSlam::xmlTypeName, "Drum slam", "Dynamics", {
            knob ("drive", "Drive", 0.5f), knob ("output", "Output", 1.0f) } },

        { te::AirWindowsPodcast::xmlTypeName, "Voice polish", "Dynamics", {
            knob ("boost", "Boost", 0.5f) } },

        { te::AirWindowsPyewacket::xmlTypeName, "Leveler", "Dynamics", {
            knob ("inputgain", "Input", 0.6f), knob ("release", "Release", 0.5f), knob ("outputgain", "Output", 0.5f) } },

        { te::AirWindowsEnsemble::xmlTypeName, "Ensemble", "Modulation", {
            knob ("ensemble", "Ensemble", 0.5f), knob ("fullness", "Fullness", 0.3f), knob ("brighten", "Brighten", 1.0f) } },

        { te::AirWindowsCojones::xmlTypeName, "Muscle", "Distortion and tape", {
            knob ("breathy", "Breath", 0.5f), knob ("cojones", "Muscle", 0.6f), knob ("body", "Body", 0.5f),
            knob ("output", "Output", 1.0f) } },

        { te::AirWindowsIronOxide5::xmlTypeName, "Tape machine", "Distortion and tape", {
            knob ("inputtrim", "Input", 0.6f), knob ("tapehigh", "Highs", 0.56f), knob ("tapelow", "Lows", 0.56f),
            knob ("flutter", "Wobble", 0.3f), knob ("noise", "Hiss", 0.0f), knob ("outputtrim", "Output", 0.5f) } },

        { te::AirWindowsToVinyl4::xmlTypeName, "Vinyl", "Distortion and tape", {
            knob ("gvwear", "Wear", 0.3f), knob ("hlimit", "Limit", 0.32f) } },

        { te::AirWindowsTapeFat::xmlTypeName, "Fatten", "Distortion and tape", {
            knob ("leanft", "Lean to fat", 1.0f), knob ("depth", "Depth", 0.5f) } },

        { te::AirWindowsFloor::xmlTypeName, "Bass boost", "Distortion and tape", {
            knob ("floor", "Boost", 0.5f), knob ("drive", "Drive", 0.3f) } },

        { te::AirWindowsBassDrive::xmlTypeName, "Bass amp", "Distortion and tape", {
            knob ("presnce", "Presence", 0.5f), knob ("high", "Highs", 0.5f), knob ("mid", "Mids", 0.5f),
            knob ("low", "Lows", 0.5f), knob ("drive", "Drive", 0.5f) } },

        { te::AirWindowsBite::xmlTypeName, "Bite", "Distortion and tape", {
            knob ("bite", "Bite", 0.5f), knob ("outputlevel", "Output", 1.0f) } },

        // HForge's own, see Fx.cpp
        { fx::arp, "Arpeggiator", "Notes", {
            { "speed",   "Speed",       0.0f, 3.0f, 1.0f, "speed" },
            { "pattern", "Pattern",     0.0f, 3.0f, 0.0f, "pattern" },
            { "octaves", "Octaves",     1.0f, 3.0f, 1.0f, "count" },
            { "gate",    "Note length", 0.1f, 1.0f, 0.6f, "percent" } } },

        { fx::limiter, "Limiter", "Dynamics", {
            { "push",    "Push",    0.0f, 24.0f, 6.0f, "db" },
            { "ceiling", "Ceiling", -12.0f, 0.0f, -1.0f, "db" },
            { "release", "Release", 10.0f, 500.0f, 100.0f, "ms" } } },

        { fx::pitch, "Pitch shifter", "Pitch and voice", {
            { "semitones", "Semitones", -12.0f, 12.0f, 12.0f, "semi" },
            { "cents",     "Fine",      -50.0f, 50.0f, 0.0f, "" },
            { "mix",       "Mix",       0.0f, 1.0f, 1.0f, "percent" } } },

        { fx::tune, "Vocal tune", "Pitch and voice", {
            { "key",    "Key",    0.0f, 11.0f, 0.0f, "key" },
            { "scale",  "Scale",  0.0f, 2.0f, 1.0f, "scale" },
            { "amount", "Amount", 0.0f, 1.0f, 0.7f, "percent" },
            { "speed",  "Glide",  5.0f, 400.0f, 80.0f, "ms" } } },

        { fx::vocoder, "Vocoder", "Pitch and voice", {
            { "note",   "Note",   24.0f, 60.0f, 45.0f, "note" },
            { "chord",  "Chord",  0.0f, 2.0f, 1.0f, "chord" },
            { "breath", "Breath", 0.0f, 1.0f, 0.3f, "percent" },
            { "mix",    "Mix",    0.0f, 1.0f, 1.0f, "percent" } } },

        { fx::hall, "Hall reverb", "Reverb", {
            { "size",   "Size",       0.0f, 1.0f, 0.6f, "percent" },
            { "tail",   "Tail",       0.3f, 10.0f, 2.5f, "s" },
            { "damp",   "Damping",    0.0f, 1.0f, 0.4f, "percent" },
            { "gap",    "Gap before", 0.0f, 100.0f, 20.0f, "ms" },
            { "mix",    "Mix",        0.0f, 1.0f, 0.3f, "percent" } } },
    };

    return types;
}

const EffectType* effectTypeOf (te::Plugin& plugin)
{
    for (auto& t : effectTypes())
        if (t.type == plugin.getPluginType())
            return &t;

    return nullptr;
}

bool isEffect (te::Plugin& plugin)
{
    return effectTypeOf (plugin) != nullptr
        || (dynamic_cast<te::ExternalPlugin*> (&plugin) != nullptr && instrumentOf (plugin).isEmpty());
}

juce::String effectName (te::Plugin& plugin)
{
    auto type = effectTypeOf (plugin);
    return type != nullptr ? juce::String (type->name) : plugin.getName();
}

// some of the engine's effects read a copy of the setting that doesn't follow on its own
void restoreKnob (te::AutomatableParameter& p)
{
    auto& state = p.getPlugin()->state;
    const auto stored = storedKnob (p.paramID);

    if (state.hasProperty (stored))
        p.setParameter ((float) state[stored], juce::sendNotificationSync);
    else
        p.updateFromAttachedValue();
}

void applySettings (te::Plugin& plugin)
{
    for (auto p : plugin.getAutomatableParameters())
        restoreKnob (*p);
}

void applyAllSettings (te::Edit& edit)
{
    for (auto track : te::getAudioTracks (edit))
        for (auto plugin : track->pluginList)
            if (effectTypeOf (*plugin) != nullptr)
                applySettings (*plugin);

    for (auto plugin : edit.getMasterPluginList())
        if (effectTypeOf (*plugin) != nullptr)
            applySettings (*plugin);
}

juce::String knobName (te::AutomatableParameter& p)
{
    if (auto type = effectTypeOf (*p.getPlugin()))
        for (auto& s : type->settings)
            if (s.id == storedKnob (p.paramID))
                return s.name;

    return p.getParameterName();
}

// effects keep their settings as properties, so setting one is undoable and gets saved
void setEffectValue (te::Plugin& plugin, const juce::String& setting, float value)
{
    for (auto& s : effectTypeOf (plugin)->settings)
    {
        if (s.id.toString() != setting)
            continue;

        plugin.state.setProperty (s.id, juce::jlimit (s.min, s.max, value), plugin.getUndoManager());
        applySettings (plugin);
        return;
    }

    throw std::runtime_error (("No setting called " + setting).toStdString());
}

// the master has no other tracks to listen to, so only a track's own compressor can
bool canSidechain (te::Plugin& plugin)
{
    return dynamic_cast<te::CompressorPlugin*> (&plugin) != nullptr && plugin.getOwnerTrack() != nullptr;
}

void setSidechain (te::Plugin& effect, te::AudioTrack* source)
{
    if (! canSidechain (effect))
        throw std::runtime_error ("Only the Compressor on a track can duck from another track");

    if (source == effect.getOwnerTrack())
        throw std::runtime_error ("A track can't duck from itself");

    auto& compressor = static_cast<te::CompressorPlugin&> (effect);
    compressor.useSidechainTrigger = source != nullptr;
    compressor.setSidechainSourceID (source != nullptr ? source->itemID : te::EditItemID());

    if (source != nullptr && compressor.getNumWires() == 0)
        compressor.guessSidechainRouting();
}

juce::String sidechainOf (te::Plugin& plugin)
{
    const auto source = plugin.getSidechainSourceID();
    return source.isValid() && te::findTrackForID (plugin.edit, source) != nullptr ? source.toString() : juce::String();
}

void clearSidechainsFrom (te::Edit& edit, te::AudioTrack& source)
{
    for (auto plugin : edit.getPluginCache().getPlugins())
        if (canSidechain (*plugin) && plugin->getSidechainSourceID() == source.itemID)
            setSidechain (*plugin, nullptr);
}

// A chain of effects ends at a volume: the track's own, or the master's
struct Chain
{
    te::PluginList& list;
    te::Plugin& volume;
};

static Chain chainOf (te::AudioTrack& track) { return { track.pluginList, *track.getVolumePlugin() }; }
// the master meter ends the list (the master volume isn't in it), so master effects go before what it measures
static Chain masterChain (te::Edit& edit)    { return { edit.getMasterPluginList(), *edit.getMasterPluginList().getPluginsOfType<te::LevelMeterPlugin>().getFirst() }; }

// the effect at this spot in the chain, or the volume when the spot is the end.
// skip leaves out an effect that's being moved
static te::Plugin& effectAt (Chain chain, int index, te::Plugin* skip)
{
    juce::Array<te::Plugin*> effects;
    for (auto plugin : chain.list)
        if (plugin != skip && isEffect (*plugin))
            effects.add (plugin);

    if (index < 0 || index > effects.size())
        throw std::runtime_error ("There's no spot " + std::to_string (index) + " in the effects");

    return index < effects.size() ? *effects[index] : chain.volume;
}

// where the instrument is, -1 on a chain without one (audio tracks, the master)
static int instrumentSpot (te::PluginList& list)
{
    for (int i = 0; i < list.size(); ++i)
        if (instrumentOf (*list[i]).isNotEmpty())
            return i;

    return -1;
}

// index is the spot in the chain, 0 is first
static te::Plugin& addTo (te::Edit& edit, Chain chain, const juce::String& type, int index)
{
    int spot = chain.list.indexOf (&effectAt (chain, index, nullptr));
    const int instrument = instrumentSpot (chain.list);

    if (type == fx::arp)
    {
        if (instrument < 0)
            throw std::runtime_error ("The arpeggiator goes on a track with an instrument");

        spot = chain.list.size() > 0 && isChance (*chain.list[0]) ? 1 : 0;
    }
    else
    {
        spot = std::max (spot, instrument + 1);
    }

    if (isPluginId (type))
    {
        auto plugin = createPlugin (edit, type);
        chain.list.insertPlugin (plugin, spot, nullptr);
        return *plugin;
    }

    for (auto& t : effectTypes())
    {
        if (t.type != type)
            continue;

        auto plugin = edit.getPluginCache().createNewPlugin (t.type, {});

        if (plugin == nullptr)
            break;

        chain.list.insertPlugin (plugin, spot, nullptr);

        for (auto& s : t.settings)
            setEffectValue (*plugin, s.id.toString(), s.start);

        return *plugin;
    }

    throw std::runtime_error (("Couldn't add the effect " + type).toStdString());
}

void addEffect (te::AudioTrack& track, const juce::String& type, int index)
{
    addTo (track.edit, chainOf (track), type, index);
}

void addMasterEffect (te::Edit& edit, const juce::String& type, int index)
{
    addTo (edit, masterChain (edit), type, index);
}

// Adds saved effects to the end of a track's chain, or the master's when track is null.
// Each item is { type, settings: { settingId: value } }.
void addPreset (te::Edit& edit, te::AudioTrack* track, const juce::var& effects)
{
    auto chain = track != nullptr ? chainOf (*track) : masterChain (edit);

    for (auto& item : *effects.getArray())
    {
        int atEnd = 0;
        for (auto plugin : chain.list)
            if (isEffect (*plugin))
                ++atEnd;

        auto& plugin = addTo (edit, chain, item["type"].toString(), atEnd);

        if (auto* settings = item["settings"].getDynamicObject())
            for (auto& s : settings->getProperties())
                setEffectValue (plugin, s.name.toString(), (float) s.value);
    }
}
void addVocalChain (te::AudioTrack& track, const juce::String& style, int key, bool minor)
{
    struct Style { const char* name; float amount, glide, lows, highs, ess, threshold, ratio, gain, tail, space, echo; };
    static constexpr Style styles[] = {
        //  name       tune         tone          de-ess  compressor            reverb        echo
        { "natural", 0.55f, 120.0f, -2.0f, 2.0f, 0.4f, 0.12f, 0.35f, 3.0f, 1.4f, 0.14f, 0.0f },
        { "pop",     0.85f, 40.0f,  -3.0f, 4.0f, 0.5f, 0.08f, 0.25f, 6.0f, 1.8f, 0.18f, 0.12f },
        { "airy",    0.6f,  150.0f, -5.0f, 6.0f, 0.6f, 0.1f,  0.3f,  4.0f, 3.5f, 0.3f,  0.08f } };

    const auto found = std::find_if (std::begin (styles), std::end (styles), [&] (auto& s) { return style == s.name; });

    if (found == std::end (styles))
        throw std::runtime_error (("No vocal style called " + style).toStdString());

    juce::Array<juce::var> chain;
    auto add = [&] (const juce::String& type, std::initializer_list<std::pair<const char*, float>> settings)
    {
        auto values = new juce::DynamicObject();
        for (auto& [name, value] : settings)
            values->setProperty (name, value);

        auto item = new juce::DynamicObject();
        item->setProperty ("type", type);
        item->setProperty ("settings", values);
        chain.add (item);
    };

    const auto& s = *found;
    add (te::AirWindowsHighpass2::xmlTypeName, { { "knob_hipass", 0.15f } });
    add (fx::tune, { { "key", (float) key }, { "scale", minor ? 2.0f : 1.0f }, { "amount", s.amount }, { "speed", s.glide } });
    add (te::AirWindowsDeEss::xmlTypeName, { { "knob_intense", s.ess } });
    add (te::CompressorPlugin::xmlTypeName, { { "threshold", s.threshold }, { "ratio", s.ratio }, { "attack", 10.0f },
                                              { "release", 120.0f }, { "outputDb", s.gain } });
    add (te::EqualiserPlugin::xmlTypeName, { { "loGain", s.lows }, { "hiGain", s.highs } });

    if (s.echo > 0)
        add (te::DelayPlugin::xmlTypeName, { { "length", 260.0f }, { "feedback", -14.0f }, { "mix", s.echo } });

    add (fx::hall, { { "size", 0.5f }, { "tail", s.tail }, { "mix", s.space } });
    addPreset (track.edit, &track, chain);
}

// index is where it ends up in the chain, 0 is first
void moveEffect (te::Plugin& effect, int index)
{
    if (isNoteEffect (effect))
        throw std::runtime_error ("The arpeggiator always comes first");

    auto track = dynamic_cast<te::AudioTrack*> (effect.getOwnerTrack());
    auto chain = track != nullptr ? chainOf (*track) : masterChain (effect.edit);

    if (index == 0)
        for (auto plugin : chain.list)
            if (isNoteEffect (*plugin))
                index = 1;

    auto& before = effectAt (chain, index, &effect);
    auto parent = effect.state.getParent();
    const int from = parent.indexOf (effect.state);
    const int to = parent.indexOf (before.state);
    parent.moveChild (from, from < to ? to - 1 : to, &effect.edit.getUndoManager());
    effect.edit.restartPlayback();    // the engine doesn't notice a reorder by itself
}
}