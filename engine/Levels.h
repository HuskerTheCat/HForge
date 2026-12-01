#pragma once
#include "Engine.h"

namespace hforge
{
    // The master gets a level meter too, since the engine only puts them on tracks.
    void addMasterMeter (te::Edit&);

    // Listens to the level meters on every track and on the master, so the screen can draw them.
    class Levels
    {
    public:
        ~Levels();

        // How loud each track (by id) and the master got since the last call, in dB. -100 is silent, 0 is clipping.
        juce::var take (te::Edit&);

        // Stops listening. Call before the song these belong to goes away.
        void forget();

    private:
        struct Meter
        {
            explicit Meter (te::LevelMeterPlugin&);
            ~Meter();
            float take();

            te::Plugin::Ptr plugin;     // keeps it alive until we've stopped listening
            te::LevelMeasurer::Client client;
        };

        Meter& meterFor (te::LevelMeterPlugin&);

        std::map<te::LevelMeterPlugin*, std::unique_ptr<Meter>> meters;
    };
}
