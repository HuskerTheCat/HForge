#include "Plugins.h"
#include "AppFolders.h"
#include "Instruments.h"
#include "Samples.h"
#include "SoundFontPlugin.h"
#include "SynthPlugin.h"
#include "Synths.h"
#include "Fx.h"

namespace hforge
{
namespace
{
    const juce::Identifier instrumentProperty ("hforgeInstrument");    // marks a VST3 as the track's instrument

    void fail (const juce::String& message)
    {
        throw std::runtime_error (message.toStdString());
    }

    double secondsIn (te::Engine& engine, const juce::File& file)
    {
        std::unique_ptr<juce::AudioFormatReader> reader (
            engine.getAudioFileFormatManager().readFormatManager.createReaderFor (file));

        if (reader == nullptr || reader->lengthInSamples == 0)
            fail ("Can't read " + file.getFileName());

        return (double) reader->lengthInSamples / reader->sampleRate;
    }

    // Each sound plays on its own key. A kit's sounds play out whole, a pitched sound is tuned across the keyboard.
    void addSampler (te::AudioTrack& track, const Sample& sample)
    {
        auto& edit = track.edit;
        auto made = edit.getPluginCache().createNewPlugin (te::SamplerPlugin::xmlTypeName, {});

        if (made == nullptr)
            fail ("Couldn't make the sampler");

        track.pluginList.insertPlugin (made, 0, nullptr);
        auto& sampler = dynamic_cast<te::SamplerPlugin&> (*made);

        for (auto& sound : sample.sounds)
        {
            const auto error = sampler.addSound (sound.file.getFullPathName(), sound.file.getFileNameWithoutExtension(),
                                                 0.0, secondsIn (edit.engine, sound.file), 0.0f);

            if (error.isNotEmpty())
                fail (error);

            const auto index = sampler.getNumSounds() - 1;
            sampler.setSoundParams (index, sound.note, sample.kit ? sound.note : 0, sample.kit ? sound.note : 127);
            sampler.setSoundOpenEnded (index, sample.kit);
        }

        made->state.setProperty (instrumentProperty, sample.id, &edit.getUndoManager());
    }
}

juce::File pluginsFolder()
{
    return appFolder ("plugins");
}

juce::FileSearchPath pluginSearchPath()
{
    auto path = juce::VST3PluginFormat().getDefaultLocationsToSearch();
    path.add (pluginsFolder());
    return path;
}

juce::StringArray scanPlugins (te::Engine& engine, const juce::FileSearchPath& where)
{
    juce::VST3PluginFormat format;

    // Tracktion scans each VST3 in a separate copy of the app (see Main.cpp). One that crashes is
    // blacklisted, which is saved with the plugin list, so later scans skip it.
    auto& known = engine.getPluginManager().knownPluginList;
    juce::StringArray skipped;
    std::atomic<bool> finished { false };

    // The scan waits for the other app to answer, and only the message thread hears that it crashed.
    // So the scan runs on its own thread while this one keeps the message loop going.
    std::thread scanThread ([&]
    {
        juce::PluginDirectoryScanner scanner (known, format, where, true, {});
        juce::String name;

        while (scanner.scanNextFile (true, name)) {}

        skipped = scanner.getFailedFiles();
        finished = true;
    });

    while (! finished)
        juce::MessageManager::getInstance()->runDispatchLoopUntil (20);

    scanThread.join();
    skipped.addArray (known.getBlacklistedFiles());
    skipped.removeDuplicates (false);
    return skipped;
}

juce::String pluginId (const juce::PluginDescription& d)    { return "vst3:" + d.createIdentifierString(); }
bool isPluginId (const juce::String& id)                    { return id.startsWith ("vst3:"); }

std::vector<juce::PluginDescription> knownPlugins (te::Engine& engine, bool instruments)
{
    std::vector<juce::PluginDescription> found;

    for (auto& d : engine.getPluginManager().knownPluginList.getTypes())
        if (d.isInstrument == instruments)
            found.push_back (d);

    std::sort (found.begin(), found.end(),
               [] (auto& a, auto& b) { return a.name.compareNatural (b.name) < 0; });
    return found;
}

te::Plugin::Ptr createPlugin (te::Edit& edit, const juce::String& id)
{
    for (auto& d : edit.engine.getPluginManager().knownPluginList.getTypes())
    {
        if (pluginId (d) != id)
            continue;

        auto plugin = edit.getPluginCache().createNewPlugin (te::ExternalPlugin::xmlTypeName, d);
        auto external = dynamic_cast<te::ExternalPlugin*> (plugin.get());

        if (external == nullptr || external->getAudioPluginInstance() == nullptr)
            fail ("Couldn't load " + d.name);

        return plugin;
    }

    fail ("That plugin isn't installed. Try scanning again");
    return {};
}

juce::String instrumentOf (te::Plugin& plugin)
{
    if (auto synth = dynamic_cast<SoundFontPlugin*> (&plugin))
        return synth->instrumentId();

    if (auto basic = dynamic_cast<SynthPlugin*> (&plugin))
        return basic->presetId();

    return plugin.state[instrumentProperty].toString();
}

te::Plugin* instrumentPlugin (te::AudioTrack& track)
{
    for (auto plugin : track.pluginList)
        if (instrumentOf (*plugin).isNotEmpty())
            return plugin;

    return nullptr;
}

juce::String instrumentName (te::Engine& engine, const juce::String& id)
{
    if (id == synthId)
        return "Basic synth";

    if (isSynthId (id))
    {
        for (auto& s : savedSynths())
            if (s.id == id)
                return s.name;

        return {};
    }

    if (isPluginId (id))
    {
        for (auto& d : engine.getPluginManager().knownPluginList.getTypes())
            if (pluginId (d) == id)
                return d.name;

        return {};
    }

    if (isSampleId (id))
    {
        for (auto& s : samples())
            if (s.id == id)
                return s.name;

        return {};
    }

    for (auto& i : instruments())
        if (i.id == id)
            return i.name;

    return {};
}

void addInstrument (te::AudioTrack& track, const juce::String& id)
{
    auto& edit = track.edit;

    // behind the arpeggiator, so it still feeds the new sound
    int first = 0;
    while (first < track.pluginList.size() && (isNoteEffect (*track.pluginList[first]) || isChance (*track.pluginList[first])))
        ++first;

    if (isPluginId (id))
    {
        auto plugin = createPlugin (edit, id);
        plugin->state.setProperty (instrumentProperty, id, &edit.getUndoManager());
        track.pluginList.insertPlugin (plugin, first, nullptr);
        return;
    }

    if (isSynthId (id))
    {
        const auto knobs = id == synthId ? juce::var() : savedSynthKnobs (id);     // check before making anything
        auto synth = edit.getPluginCache().createNewPlugin (SynthPlugin::xmlTypeName, {});

        if (synth == nullptr)
            fail ("Couldn't make the synth");

        auto& basic = dynamic_cast<SynthPlugin&> (*synth);

        if (id != synthId)
        {
            basic.setKnobs (knobs);
            basic.setPresetId (id);
        }

        track.pluginList.insertPlugin (synth, first, nullptr);
        return;
    }

    if (isSampleId (id))
        return addSampler (track, findSample (id));

    findInstrument (id);    // check before making anything
    auto synth = edit.getPluginCache().createNewPlugin (SoundFontPlugin::xmlTypeName, {});

    if (synth == nullptr)
        fail ("Couldn't make the instrument");

    track.pluginList.insertPlugin (synth, first, nullptr);
    dynamic_cast<SoundFontPlugin&> (*synth).setInstrument (id);
}

void changeInstrument (te::AudioTrack& track, const juce::String& id)
{
    auto old = instrumentPlugin (track);

    if (old == nullptr)
        fail ("This track has no instrument");

    const auto oldId = instrumentOf (*old);

    if (oldId == id)
        return;

    const auto oldName = instrumentName (track.edit.engine, oldId);

    // swapping one .sf2 sound for another keeps the same player
    if (auto synth = dynamic_cast<SoundFontPlugin*> (old); synth != nullptr && ! isPluginId (id) && ! isSampleId (id) && ! isSynthId (id))
    {
        synth->setInstrument (id);
    }
    else
    {
        te::Plugin::Ptr keep (old);
        addInstrument (track, id);      // throws before anything is removed
        keep->deleteFromParent();
    }

    // a track nobody renamed takes the new sound's name, and so do its clips that still carry the old one
    if (! track.state.getProperty (nameSetId, false) && track.getName() == oldName)
    {
        const auto name = instrumentName (track.edit.engine, id);
        track.setName (name);

        for (auto* clip : track.getClips())
            if (! clip->state.getProperty (nameSetId, false) && clip->getName() == oldName)
                clip->setName (name);
    }
}
}
