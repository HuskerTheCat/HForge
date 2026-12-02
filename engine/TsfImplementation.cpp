// TinySoundFont is a single header, this is where its code gets compiled
#include "Instruments.h"
#define TSF_IMPLEMENTATION
#include <tsf.h>

namespace hforge
{
// The sound's own envelope is shared by every track using the same .sf2, so the knobs
// can't change it. Instead the voices a note just started get a longer attack and release.
void noteOnShaped (tsf* f, int channel, int key, float velocity, float extraAttack, float extraRelease)
{
    tsf_channel_note_on (f, channel, key, velocity);

    for (auto* v = f->voices; v != f->voices + f->voiceNum; ++v)
    {
        if (v->playingPreset == -1 || v->playIndex != f->voicePlayIndex - 1)
            continue;

        v->ampenv.parameters.release += extraRelease;

        if (extraAttack > 0.0f)
        {
            v->ampenv.parameters.attack += extraAttack;
            tsf_voice_envelope_nextsegment (&v->ampenv, TSF_SEGMENT_NONE, f->outSampleRate);
        }
    }
}
}
