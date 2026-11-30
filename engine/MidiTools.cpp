#include "MidiTools.h"

namespace hforge::midiTools
{
namespace
{
    constexpr double shortest = 1.0 / 16.0;

    double startOf (const te::MidiNote* n)    { return n->getStartBeat().inBeats(); }
    double lengthOf (const te::MidiNote* n)   { return n->getLengthBeats().inBeats(); }
    double endOf (const te::MidiNote* n)      { return startOf (n) + lengthOf (n); }

    void place (te::MidiNote* n, double start, double length, juce::UndoManager* um)
    {
        n->setStartAndLength (te::BeatPosition::fromBeats (std::max (0.0, start)),
                              te::BeatDuration::fromBeats (std::max (shortest, length)), um);
    }

    // Notes that start together, each group lowest pitch first.
    std::vector<std::vector<te::MidiNote*>> chordsIn (const Notes& notes)
    {
        std::vector<te::MidiNote*> sorted (notes.begin(), notes.end());
        std::stable_sort (sorted.begin(), sorted.end(),
                          [] (auto a, auto b) { return startOf (a) < startOf (b); });

        std::vector<std::vector<te::MidiNote*>> chords;

        for (auto n : sorted)
        {
            if (chords.empty() || startOf (n) - startOf (chords.back().front()) > 0.02)
                chords.push_back ({});

            chords.back().push_back (n);
        }

        for (auto& c : chords)
            std::stable_sort (c.begin(), c.end(),
                              [] (auto a, auto b) { return a->getNoteNumber() < b->getNoteNumber(); });

        return chords;
    }
}

void quantize (const Notes& notes, double grid, juce::UndoManager* um)
{
    for (auto n : notes)
        place (n, std::round (startOf (n) / grid) * grid, lengthOf (n), um);
}

// nudges timing and loudness a little so it sounds less like a machine
void humanize (const Notes& notes, juce::Random& random, juce::UndoManager* um)
{
    for (auto n : notes)
    {
        place (n, startOf (n) + (random.nextDouble() - 0.5) * 0.06, lengthOf (n), um);
        n->setVelocity (juce::jlimit (1, 127, n->getVelocity() + random.nextInt ({ -12, 13 })), um);
    }
}

void strum (const Notes& notes, bool downwards, juce::UndoManager* um)
{
    for (auto chord : chordsIn (notes))
    {
        if (downwards)
            std::reverse (chord.begin(), chord.end());

        const auto start = startOf (chord.front());
        double delay = 0;

        for (auto n : chord)
        {
            const auto end = endOf (n);
            place (n, start + delay, end - (start + delay), um);
            delay += 0.06;
        }
    }
}

void glue (te::MidiList& list, const Notes& notes, juce::UndoManager* um)
{
    std::map<int, std::vector<te::MidiNote*>> byPitch;

    for (auto n : notes)
        byPitch[n->getNoteNumber()].push_back (n);

    for (auto& [pitch, group] : byPitch)
    {
        if (group.size() < 2)
            continue;

        double start = startOf (group.front()), end = endOf (group.front());

        for (auto n : group)
        {
            start = std::min (start, startOf (n));
            end = std::max (end, endOf (n));
        }

        const auto keep = group.front();

        for (size_t i = 1; i < group.size(); ++i)
            list.removeNote (*group[i], um);

        place (keep, start, end - start, um);
    }
}

void snapToKey (const Notes& notes, int root, bool minor, juce::UndoManager* um)
{
    const std::set<int> scale = minor ? std::set<int> { 0, 2, 3, 5, 7, 8, 10 }
                                      : std::set<int> { 0, 2, 4, 5, 7, 9, 11 };
    auto inKey = [&] (int pitch) { return scale.count (((pitch - root) % 12 + 12) % 12) > 0; };

    for (auto n : notes)
    {
        const int pitch = n->getNoteNumber();

        if (! inKey (pitch))    // no two gaps in a scale are next to each other, one step is enough
            n->setNoteNumber (inKey (pitch - 1) ? pitch - 1 : pitch + 1, um);
    }
}

void arpeggiate (te::MidiList& list, const Notes& notes, double rate, const juce::String& pattern,
                 juce::UndoManager* um)
{
    if (pattern != "up" && pattern != "down" && pattern != "updown")
        throw std::runtime_error ("Unknown arpeggio pattern");

    bool didSomething = false;

    for (auto& chord : chordsIn (notes))
    {
        if (chord.size() < 2)
            continue;

        std::vector<int> order;

        for (auto n : chord)
            order.push_back (n->getNoteNumber());

        if (pattern == "down")
            std::reverse (order.begin(), order.end());

        if (pattern == "updown")
            for (int i = (int) order.size() - 2; i > 0; --i)
                order.push_back (order[(size_t) i]);

        const auto start = startOf (chord.front());
        const auto velocity = chord.front()->getVelocity();
        double end = start;

        for (auto n : chord)
            end = std::max (end, endOf (n));

        for (auto n : chord)
            list.removeNote (*n, um);

        int step = 0;

        for (double at = start; at < end - 0.001; at += rate, ++step)
            list.addNote (order[(size_t) step % order.size()], te::BeatPosition::fromBeats (at),
                          te::BeatDuration::fromBeats (std::min (rate, end - at)), velocity, 0, um);

        didSomething = true;
    }

    if (! didSomething)
        throw std::runtime_error ("The arpeggiator needs a chord (notes that start together)");
}
}
