#include "Levels.h"

namespace hforge
{
void addMasterMeter (te::Edit& edit)
{
    auto& list = edit.getMasterPluginList();

    if (! list.getPluginsOfType<te::LevelMeterPlugin>().isEmpty())
        return;

    auto meter = edit.getPluginCache().createNewPlugin (te::LevelMeterPlugin::xmlTypeName, {});

    if (meter == nullptr)
        throw std::runtime_error ("Couldn't make the master meter");

    list.insertPlugin (meter, -1, nullptr);
}

Levels::Meter::Meter (te::LevelMeterPlugin& p) : plugin (&p)
{
    p.measurer.addClient (client);
}

Levels::Meter::~Meter()
{
    dynamic_cast<te::LevelMeterPlugin&> (*plugin).measurer.removeClient (client);
}

float Levels::Meter::take()
{
    float loudest = -100.0f;

    for (int channel = 0; channel < client.getNumChannelsUsed(); ++channel)
        loudest = std::max (loudest, client.getAndClearAudioLevel (channel).dB);

    return loudest;
}

Levels::~Levels()
{
    forget();
}

void Levels::forget()
{
    meters.clear();
}

Levels::Meter& Levels::meterFor (te::LevelMeterPlugin& plugin)
{
    auto& found = meters[&plugin];

    if (found == nullptr)
        found = std::make_unique<Meter> (plugin);

    return *found;
}

juce::var Levels::take (te::Edit& edit)
{
    std::set<te::LevelMeterPlugin*> live;
    juce::Array<juce::var> tracks;

    for (auto track : te::getAudioTracks (edit))
    {
        auto plugin = track->getLevelMeterPlugin();

        if (plugin == nullptr)
            continue;

        live.insert (plugin);
        auto level = new juce::DynamicObject();
        level->setProperty ("id", track->itemID.toString());
        level->setProperty ("level", meterFor (*plugin).take());
        tracks.add (level);
    }

    auto masters = edit.getMasterPluginList().getPluginsOfType<te::LevelMeterPlugin>();
    jassert (! masters.isEmpty());      // addMasterMeter runs for every song
    live.insert (masters.getFirst());
    const auto master = meterFor (*masters.getFirst()).take();

    // tracks that were deleted
    std::erase_if (meters, [&] (auto& entry) { return live.count (entry.first) == 0; });

    auto all = new juce::DynamicObject();
    all->setProperty ("master", master);
    all->setProperty ("tracks", tracks);
    return all;
}
}
