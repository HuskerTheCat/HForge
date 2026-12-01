#pragma once
#include "Engine.h"

namespace hforge
{
    // Makes sure the microphone is switched on and the audio device is open. Throws when it can't be.
    // Call this a moment before the measuring starts, because the device needs a moment to follow.
    void prepareMicrophone (te::Engine&);

    // Plays a short burst of clicks through the speakers and listens for them on the microphone, to find
    // how late the microphone hears the computer's own sound. New recordings are then moved earlier by
    // that long, so a voice recorded over playback lands where it was sung.
    class MicCalibration
    {
    public:
        // done gets the delay now in use in milliseconds, or nothing when the clicks weren't heard.
        MicCalibration (te::Engine&, std::function<void (std::optional<double>)> done);
        ~MicCalibration();

    private:
        struct Tester;
        std::unique_ptr<Tester> tester;
    };
}
