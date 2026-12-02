#include "Levels.h"

namespace hforge
{
namespace
{
    // Passes the sound through untouched, remembering the latest of it.
    class SpectrumTap : public te::Plugin
    {
    public:
        static const char* xmlTypeName;
        static constexpr int order = 11, size = 1 << order, bands = 48;

        explicit SpectrumTap (te::PluginCreationInfo info) : te::Plugin (info) {}
        ~SpectrumTap() override                          { notifyListenersOfDeletion(); }

        juce::String getName() const override            { return "Spectrum"; }
        juce::String getPluginType() override            { return xmlTypeName; }
        juce::String getSelectableDescription() override { return getName(); }
        BusLayout getBusses() const override             { return BusLayout::singleStereoInOut(); }
        int getNumOutputChannelsGivenInputs (int in) override { return in; }
        void initialise (const te::PluginInitialisationInfo& info) override { rate = info.sampleRate; }
        void deinitialise() override                     {}

        void applyToBuffer (const te::PluginRenderContext& fc) override
        {
            if (fc.destBuffer == nullptr || fc.isRendering)
                return;

            const int channels = juce::jmin (2, fc.destBuffer->getNumChannels());
            int to = at.load();

            for (int i = 0; i < fc.bufferNumSamples && channels > 0; ++i)
            {
                float mono = 0;
                for (int c = 0; c < channels; ++c)
                    mono += fc.destBuffer->getSample (c, fc.bufferStartSample + i) / (float) channels;

                recent[(size_t) to].store (mono, std::memory_order_relaxed);
                to = (to + 1) % size;
            }

            at.store (to);
            fresh.store (true);
        }

        // dB in each band, low to high, from 30 Hz to 18 kHz. All -100 when nothing new has played.
        juce::Array<juce::var> read()
        {
            std::vector<float> data (size * 2, 0.0f);

            if (fresh.exchange (false))
                for (int i = 0, from = at.load(); i < size; ++i)
                    data[(size_t) i] = recent[(size_t) ((from + i) % size)].load (std::memory_order_relaxed)
                                         * (0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / size));

            fft.performFrequencyOnlyForwardTransform (data.data());
            juce::Array<juce::var> found;
            auto binAt = [&] (int band) { return (int) (30.0 * std::pow (600.0, (double) band / bands) * size / rate); };

            for (int band = 0; band < bands; ++band)
            {
                const int low = juce::jlimit (1, size / 2 - 1, binAt (band));
                float most = 0;

                for (int bin = low; bin <= juce::jlimit (low, size / 2 - 1, binAt (band + 1) - 1); ++bin)
                    most = juce::jmax (most, data[(size_t) bin]);

                found.add (juce::Decibels::gainToDecibels (most * 4.0f / size));     // a full scale tone reads 0
            }

            return found;
        }

    private:
        std::array<std::atomic<float>, size> recent {};
        std::atomic<int> at { 0 };
        std::atomic<bool> fresh { false };
        juce::dsp::FFT fft { order };
        double rate = 44100.0;
    };

    const char* SpectrumTap::xmlTypeName = "hforgeSpectrum";
}

void registerSpectrum (te::PluginManager& manager)
{
    manager.createBuiltInType<SpectrumTap>();
}

void addMasterMeter (te::Edit& edit)
{
    auto& list = edit.getMasterPluginList();

    if (list.getPluginsOfType<SpectrumTap>().isEmpty())
        if (auto tap = edit.getPluginCache().createNewPlugin (SpectrumTap::xmlTypeName, {}))
            list.insertPlugin (tap, -1, nullptr);

    // the tap stays behind the meter
    auto toEnd = [] (te::Plugin& p) { auto parent = p.state.getParent(); parent.moveChild (parent.indexOf (p.state), -1, nullptr); };

    // older songs put master effects after it, where it couldn't hear them
    if (auto found = list.getPluginsOfType<te::LevelMeterPlugin>(); ! found.isEmpty())
    {
        toEnd (*found.getFirst());
        toEnd (*list.getPluginsOfType<SpectrumTap>().getFirst());
        return;
    }

    auto meter = edit.getPluginCache().createNewPlugin (te::LevelMeterPlugin::xmlTypeName, {});

    if (meter == nullptr)
        throw std::runtime_error ("Couldn't make the master meter");

    list.insertPlugin (meter, -1, nullptr);
    toEnd (*list.getPluginsOfType<SpectrumTap>().getFirst());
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
    // the master volume comes after every master plugin, so it's added on to what the meter heard
    const auto master = std::max (-100.0f, meterFor (*masters.getFirst()).take() + edit.getMasterVolumePlugin()->getVolumeDb());

    // tracks that were deleted
    std::erase_if (meters, [&] (auto& entry) { return live.count (entry.first) == 0; });

    auto all = new juce::DynamicObject();
    all->setProperty ("master", master);
    all->setProperty ("tracks", tracks);

    if (auto taps = edit.getMasterPluginList().getPluginsOfType<SpectrumTap>(); ! taps.isEmpty())
        all->setProperty ("spectrum", taps.getFirst()->read());
    return all;
}
}
