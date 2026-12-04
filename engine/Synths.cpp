#include "Synths.h"
#include "AppFolders.h"
#include "SynthPlugin.h"

namespace hforge
{
namespace
{
    std::unique_ptr<std::vector<SavedSynth>> loaded;

    juce::File fileFor (const juce::String& name)
    {
        return synthsFolder().getChildFile (name + ".json");
    }
}

juce::File synthsFolder()
{
    return appFolder ("synths");
}

juce::String saveSynth (const juce::String& name, const juce::var& knobs)
{
    const auto clean = juce::File::createLegalFileName (name.trim()).trim();

    if (clean.isEmpty())
        throw std::runtime_error ("Give the synth a name");

    // "synth:basic" is the plain synth
    if (("synth:" + clean).equalsIgnoreCase (synthId))
        throw std::runtime_error ("\"basic\" is taken by the plain synth, pick another name");

    synthsFolder().createDirectory();

    if (! fileFor (clean).replaceWithText (juce::JSON::toString (knobs)))
        throw std::runtime_error (("Couldn't save " + clean).toStdString());

    loaded.reset();
    return "synth:" + clean;
}

const std::vector<SavedSynth>& savedSynths()
{
    if (loaded == nullptr)
    {
        loaded = std::make_unique<std::vector<SavedSynth>>();
        auto files = synthsFolder().findChildFiles (juce::File::findFiles, false, "*.json");
        files.sort();

        for (auto& file : files)
            loaded->push_back ({ "synth:" + file.getFileNameWithoutExtension(), file.getFileNameWithoutExtension() });
    }

    return *loaded;
}

const SavedSynth& findSavedSynth (const juce::String& id)
{
    for (auto& s : savedSynths())
        if (s.id == id)
            return s;

    throw std::runtime_error (("No saved synth called " + id).toStdString());
}

juce::var savedSynthKnobs (const juce::String& id)
{
    const auto file = fileFor (findSavedSynth (id).name);
    const auto knobs = juce::JSON::parse (file);

    if (knobs.getDynamicObject() == nullptr)
        throw std::runtime_error (("Couldn't read " + file.getFileName()).toStdString());

    return knobs;
}
}
