#pragma once
#include <optional>
#include <string>

namespace hforge
{
    // Finds the pitch of a hummed or played note with the YIN method, in Hz.
    // Gives nothing when there's no clear note (silence, noise, a chord).
    // Needs at least 2048 samples to see low notes.
    std::optional<float> detectPitch (const float* samples, int count, double sampleRate);

    struct HeardNote
    {
        int midi;       // 60 is middle C
        int cents;      // how far off the note it was, -50 to 50
    };

    // Where a frequency sits on the piano: 69 is A4 (440 Hz), 60 is middle C, and the part after the
    // point is how far it is toward the next key.
    float midiOf (float frequency);

    HeardNote nearestNote (float midi);

    // "C#4"
    std::string noteName (int midi);
}
