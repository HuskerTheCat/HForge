#include "MicCalibration.h"
#include <tracktion_engine/testing/tracktion_RoundTripLatency.h>

namespace hforge
{
namespace
{
    te::WaveInputDevice& microphone (te::Engine& engine)
    {
        auto* device = engine.getDeviceManager().getDefaultWaveInDevice();

        if (device == nullptr)
            throw std::runtime_error ("No microphone found. Pick an input in Settings > Audio");

        return *device;
    }
}

void prepareMicrophone (te::Engine& engine)
{
    if (engine.getDeviceManager().deviceManager.getCurrentAudioDevice() == nullptr)
        throw std::runtime_error ("No audio device is open. Pick one in Settings > Audio");

    auto& device = microphone (engine);

    if (! device.isEnabled())
        device.setEnabled (true);
}

struct MicCalibration::Tester
{
    Tester (te::Engine& e, std::function<void (std::optional<double>)> d)
        : engine (e), done (std::move (d)),
          tester (e.getDeviceManager().deviceManager, [this] (std::optional<int> offset) { finished (offset); })
    {
        tester.beginTest();
    }

    // offset is how many samples after the clicks were played they were heard, which includes the
    // delay the sound card already tells us about and the engine already allows for
    void finished (std::optional<int> offset)
    {
        if (! offset)
            return done ({});

        const auto result = te::test_utilities::getLatencyTesterResult (engine.getDeviceManager(), *offset);
        auto& device = microphone (engine);
        device.setRecordAdjustmentMs (result.adjustedTime.inSeconds() * 1000.0);
        done (device.getRecordAdjustmentMs());
    }

    te::Engine& engine;
    std::function<void (std::optional<double>)> done;
    te::test_utilities::LatencyTester tester;
};

MicCalibration::MicCalibration (te::Engine& engine, std::function<void (std::optional<double>)> done)
    : tester (std::make_unique<Tester> (engine, std::move (done)))
{
}

MicCalibration::~MicCalibration() = default;
}
