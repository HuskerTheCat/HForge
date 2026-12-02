#include "Loudness.h"

namespace hforge
{
namespace
{
    struct Biquad
    {
        double b0, b1, b2, a1, a2, z1 = 0, z2 = 0;

        double run (double x)
        {
            const double y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
    };

    // the two filters BS.1770 puts in front, so highs count more and rumble less, like our ears
    Biquad shelf (double rate)
    {
        const double k = std::tan (juce::MathConstants<double>::pi * 1681.9744509555319 / rate), q = 0.7071752369554193;
        const double high = std::pow (10.0, 3.99984385397 / 20.0), mid = std::pow (high, 0.499666774155);
        const double a0 = 1.0 + k / q + k * k;
        return { (high + mid * k / q + k * k) / a0, 2.0 * (k * k - high) / a0, (high - mid * k / q + k * k) / a0,
                 2.0 * (k * k - 1.0) / a0, (1.0 - k / q + k * k) / a0 };
    }

    Biquad rumbleCut (double rate)
    {
        const double k = std::tan (juce::MathConstants<double>::pi * 38.13547087613982 / rate), q = 0.5003270373253953;
        const double a0 = 1.0 + k / q + k * k;
        return { 1.0, -2.0, 1.0, 2.0 * (k * k - 1.0) / a0, (1.0 - k / q + k * k) / a0 };
    }

    double lufsOf (double power)    { return -0.691 + 10.0 * std::log10 (power); }
}

Loudness loudnessOf (const juce::File& file)
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));

    if (reader == nullptr)
        throw std::runtime_error (("Couldn't read " + file.getFileName()).toStdString());

    const int channels = (int) reader->numChannels;
    const int tenth = (int) (reader->sampleRate / 10.0);
    std::vector<Biquad> first ((size_t) channels, shelf (reader->sampleRate)), second ((size_t) channels, rumbleCut (reader->sampleRate));
    juce::AudioBuffer<float> chunk (channels, tenth);
    std::vector<double> power;      // of every tenth of a second
    float peak = 0;

    for (juce::int64 at = 0; at < reader->lengthInSamples; at += tenth)
    {
        const int count = (int) std::min<juce::int64> (tenth, reader->lengthInSamples - at);
        reader->read (&chunk, 0, count, at, true, true);
        peak = std::max (peak, chunk.getMagnitude (0, count));
        double sum = 0;

        for (int c = 0; c < channels; ++c)
            for (int i = 0; i < count; ++i)
            {
                const double y = second[(size_t) c].run (first[(size_t) c].run (chunk.getSample (c, i)));
                sum += y * y;
            }

        if (count == tenth)
            power.push_back (sum / tenth);
    }

    // 400 ms blocks a tenth apart. Silence is left out, then anything far quieter than the rest.
    std::vector<double> blocks;
    for (size_t i = 0; i + 4 <= power.size(); ++i)
        blocks.push_back ((power[i] + power[i + 1] + power[i + 2] + power[i + 3]) / 4.0);

    auto meanAbove = [&] (double floor)
    {
        double sum = 0;
        int n = 0;
        for (auto b : blocks)
            if (b > 0 && lufsOf (b) > floor)
            {
                sum += b;
                ++n;
            }

        return n > 0 ? sum / n : 0.0;
    };

    const double loudEnough = meanAbove (-70.0);
    const double result = loudEnough > 0 ? meanAbove (lufsOf (loudEnough) - 10.0) : 0.0;

    return { result > 0 ? (float) lufsOf (result) : -100.0f, juce::Decibels::gainToDecibels (peak) };
}
}
