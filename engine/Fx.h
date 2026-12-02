#pragma once
#include "Engine.h"

namespace hforge
{
    // HForge's own effects: arpeggiator, limiter, pitch shifter, vocal tune, hall reverb and vocoder.
    // Their names and knobs are in the table in Effects.cpp, in the order the code here reads them.
    namespace fx
    {
        inline constexpr const char* arp = "hforgeArp";
        inline constexpr const char* limiter = "hforgeLimiter";
        inline constexpr const char* pitch = "hforgePitch";
        inline constexpr const char* tune = "hforgeTune";
        inline constexpr const char* hall = "hforgeHall";
        inline constexpr const char* vocoder = "hforgeVocoder";
    }

    void registerOwnEffects (te::PluginManager&);

    // The arpeggiator works on notes, so it has to sit in front of the instrument instead of after it.
    inline bool isNoteEffect (te::Plugin& p)     { return p.getPluginType() == fx::arp; }
}
