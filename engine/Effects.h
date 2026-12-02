#pragma once
#include "Engine.h"

namespace hforge
{
    // One knob on an effect. format says how the screen should write the value.
    struct EffectSetting
    {
        juce::Identifier id;
        const char* name;
        float min, max, start;
        const char* format;     // "percent", "ms", "db", "hz", "gain", "ratio" or ""
    };

    struct EffectType
    {
        juce::String type;      // tracktion's name for the plugin
        const char* name;
        const char* group;
        std::vector<EffectSetting> settings;
    };

    // The effects you can put on a track.
    const std::vector<EffectType>& effectTypes();

    // nullptr when the plugin isn't one of them (the synth, volume and so on)
    const EffectType* effectTypeOf (te::Plugin&);

    // Tells tracktion about the Airwindows effects, it doesn't load them on its own.
    void registerEffects (te::Engine&);

    // Makes the sound catch up with the stored settings. Needed after setting, undoing or loading.
    void applySettings (te::Plugin&);
    void applyAllSettings (te::Edit&);

    // Puts one knob back to its stored value, e.g. after its automation goes away.
    void restoreKnob (te::AutomatableParameter&);

    juce::String knobName (te::AutomatableParameter&);

    bool isEffect (te::Plugin&);                // a built in one or a VST3 that isn't the instrument
    juce::String effectName (te::Plugin&);

    void addEffect (te::AudioTrack&, const juce::String& type, int index);    // throws
    void addMasterEffect (te::Edit&, const juce::String& type, int index);    // on the whole song, throws
    // saved effects go on the end of the chain, track is null for the master
    void addPreset (te::Edit&, te::AudioTrack* track, const juce::var& effects);   // throws
    // A ready-made set of effects for singing, added to the end: gentle tuning to the key, cleanup,
    // compression and space. style is "natural", "pop" or "airy".
    void addVocalChain (te::AudioTrack&, const juce::String& style, int key, bool minor);   // throws
    void moveEffect (te::Plugin&, int index);                                 // throws
    void setEffectValue (te::Plugin&, const juce::String& setting, float value);   // throws

    // Sidechain: a track's Compressor can be squeezed by another track instead of its own sound,
    // like a kick ducking the bass. A null source puts it back to listening to itself.
    bool canSidechain (te::Plugin&);
    void setSidechain (te::Plugin&, te::AudioTrack* source);       // throws
    juce::String sidechainOf (te::Plugin&);                        // id of that track, empty for none
    void clearSidechainsFrom (te::Edit&, te::AudioTrack& source);  // for when the source track is going away
}
