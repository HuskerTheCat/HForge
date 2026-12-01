#pragma once
#include <optional>
#include <vector>

namespace hforge
{
    // A note sung or hummed: the pitch is a piano key with a fraction (60.3 is a little above middle C),
    // the start and length are in song beats.
    struct HumNote
    {
        double pitch;
        double start;
        double length;
    };

    // Cuts a stream of pitch readings into notes. Feed it a reading every so often, in order;
    // a reading is the pitch heard right then, or nothing for silence.
    class HumNotes
    {
    public:
        void add (double beat, std::optional<double> pitch);

        // Ends the note being sung and hands over every note heard so far.
        std::vector<HumNote> take();

    private:
        struct Run
        {
            double total;       // of the pitches, to average them
            double start;
            double last;        // the beat of the latest reading
            int count;

            double mean() const { return total / count; }
            void add (double beat, double pitch) { total += pitch; last = beat; ++count; }
        };

        void endNote (std::optional<double> at = {});

        std::optional<Run> current;     // the note being sung
        std::optional<Run> candidate;   // a new pitch that hasn't held long enough to be a note yet
        std::vector<HumNote> done;
        std::optional<double> lastBeat;
        double reading = 0.1;           // how many beats one reading covers
        int silent = 0;                 // readings in a row with no pitch
    };

    // The note of the key (root 0 is C) nearest to the pitch.
    int nearestKeyNote (double pitch, int root, bool minor);
}
