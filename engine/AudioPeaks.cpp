#include "AudioPeaks.h"

namespace hforge
{
const std::vector<int>& peaksOf (te::Engine& engine, const juce::File& file)
{
    // the modified time is in the key so a replaced file gets looked at again
    static std::map<juce::String, std::vector<int>> seen;
    const auto key = file.getFullPathName() + "|" + juce::String (file.getLastModificationTime().toMilliseconds());

    if (const auto found = seen.find (key); found != seen.end())
        return found->second;

    std::unique_ptr<juce::AudioFormatReader> reader (
        engine.getAudioFileFormatManager().readFormatManager.createReaderFor (file));

    if (reader == nullptr)
        throw std::runtime_error (("Can't read " + file.getFileName()).toStdString());

    std::vector<float> loudest (peakCount, 0.0f);
    juce::AudioBuffer<float> block ((int) reader->numChannels, 65536);

    for (juce::int64 at = 0; at < reader->lengthInSamples; at += block.getNumSamples())
    {
        const int count = (int) std::min<juce::int64> (block.getNumSamples(), reader->lengthInSamples - at);
        reader->read (&block, 0, count, at, true, true);

        for (int channel = 0; channel < block.getNumChannels(); ++channel)
            for (int i = 0; i < count; ++i)
            {
                auto& slot = loudest[(size_t) ((at + i) * peakCount / reader->lengthInSamples)];
                slot = std::max (slot, std::abs (block.getSample (channel, i)));
            }
    }

    std::vector<int> peaks;

    for (auto level : loudest)
        peaks.push_back (juce::jlimit (0, 100, juce::roundToInt (level * 100)));

    return seen[key] = std::move (peaks);
}
}
