#include "PitchDetector.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace hforge
{
namespace
{
    constexpr float quietest = 0.01f;       // below this loudness (rms) nobody is humming
    constexpr float clearEnough = 0.15f;    // YIN's usual cutoff, lower is pickier
    constexpr double lowestHz = 60.0;
    constexpr double highestHz = 1000.0;
}

std::optional<float> detectPitch (const float* samples, int count, double sampleRate)
{
    const int window = count / 2;
    const int shortest = (int) (sampleRate / highestHz);
    const int longest = std::min (window - 1, (int) (sampleRate / lowestHz));

    double energy = 0.0;
    for (int i = 0; i < count; ++i)
        energy += samples[i] * samples[i];

    if (std::sqrt (energy / count) < quietest)
        return {};

    // how different the sound is from itself shifted by `lag`
    std::vector<float> d (longest + 1, 0.0f);
    for (int lag = 1; lag <= longest; ++lag)
        for (int i = 0; i < window; ++i)
        {
            const float diff = samples[i] - samples[i + lag];
            d[lag] += diff * diff;
        }

    // squash the dips so they can be compared across lags
    d[0] = 1.0f;
    float running = 0.0f;
    for (int lag = 1; lag <= longest; ++lag)
    {
        running += d[lag];
        d[lag] = running > 0.0f ? d[lag] * lag / running : 1.0f;
    }

    // the first clear dip, followed down to its bottom
    for (int lag = shortest; lag < longest; ++lag)
    {
        if (d[lag] >= clearEnough)
            continue;

        while (lag + 1 < longest && d[lag + 1] < d[lag])
            ++lag;

        // a parabola through the three points around the bottom gives a lag between whole samples
        const float before = d[lag - 1], here = d[lag], after = d[lag + 1];
        const float bend = before - 2.0f * here + after;
        const float exact = bend != 0.0f ? lag + 0.5f * (before - after) / bend : (float) lag;
        return (float) (sampleRate / exact);
    }

    return {};
}

float midiOf (float frequency)
{
    return (float) (69.0 + 12.0 * std::log2 (frequency / 440.0));
}

HeardNote nearestNote (float exact)
{
    const int midi = (int) std::lround (exact);
    return { midi, (int) std::lround ((exact - midi) * 100.0) };
}

std::string noteName (int midi)
{
    static const char* const names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return std::string (names[((midi % 12) + 12) % 12]) + std::to_string (midi / 12 - 1);
}
}
