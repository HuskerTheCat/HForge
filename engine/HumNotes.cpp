#include "HumNotes.h"
#include <algorithm>
#include <cmath>
#include <set>
#include <utility>

namespace hforge
{
namespace
{
    constexpr double sameNote = 0.75;       // semitones a pitch can wander and still be the same note
    constexpr int readingsToStart = 2;      // a new pitch has to hold this long to count
    constexpr int readingsToEnd = 2;        // this much silence ends a note
    constexpr int shortestNote = 3;         // readings, anything shorter was a squeak
}

void HumNotes::add (double beat, std::optional<double> pitch)
{
    if (lastBeat && beat < *lastBeat)       // the playhead jumped back, a loop came round
    {
        endNote();
        candidate.reset();
    }
    else if (lastBeat)
    {
        reading = std::clamp (beat - *lastBeat, 0.01, 1.0);
    }

    lastBeat = beat;

    if (! pitch)
    {
        if (++silent >= readingsToEnd)
        {
            endNote();
            candidate.reset();
        }

        return;
    }

    silent = 0;

    if (current && std::abs (*pitch - current->mean()) <= sameNote)
    {
        current->add (beat, *pitch);
        candidate.reset();
        return;
    }

    if (candidate && std::abs (*pitch - candidate->mean()) <= sameNote)
        candidate->add (beat, *pitch);
    else
        candidate = Run { *pitch, beat, beat, 1 };

    if (candidate->count >= readingsToStart)
    {
        endNote (candidate->start);
        current = candidate;
        candidate.reset();
    }
}

void HumNotes::endNote (std::optional<double> at)
{
    if (current && current->count >= shortestNote)
    {
        const auto end = at ? *at : current->last + reading;
        done.push_back ({ current->mean(), current->start, end - current->start });
    }

    current.reset();
}

std::vector<HumNote> HumNotes::take()
{
    endNote();
    candidate.reset();
    lastBeat.reset();
    silent = 0;
    return std::exchange (done, {});
}

int nearestKeyNote (double pitch, int root, bool minor)
{
    const std::set<int> scale = minor ? std::set<int> { 0, 2, 3, 5, 7, 8, 10 }
                                      : std::set<int> { 0, 2, 4, 5, 7, 9, 11 };
    auto inKey = [&] (int note) { return scale.count (((note - root) % 12 + 12) % 12) > 0; };

    const int nearest = (int) std::lround (pitch);

    if (inKey (nearest))
        return nearest;

    // no two gaps in a scale are next to each other, so both neighbours are in the key
    return std::abs (pitch - (nearest - 1)) < std::abs (pitch - (nearest + 1)) ? nearest - 1 : nearest + 1;
}
}
