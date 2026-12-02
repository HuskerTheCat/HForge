#include "Fx.h"
#include "Effects.h"
#include "PitchDetector.h"

namespace hforge
{
namespace
{
    constexpr float pi = juce::MathConstants<float>::pi;

    // A ring of past samples that can be read part way between two of them.
    struct Ring
    {
        static constexpr int size = 1 << 16, mask = size - 1;
        std::vector<float> data = std::vector<float> (size, 0.0f);
        int at = 0;

        void push (float x)             { data[(size_t) (at = (at + 1) & mask)] = x; }

        float read (float delay) const
        {
            const int whole = (int) delay;
            const float part = delay - (float) whole;
            return data[(size_t) ((at - whole) & mask)] * (1.0f - part) + data[(size_t) ((at - whole - 1) & mask)] * part;
        }
    };

    // Changes pitch by reading a delay line faster or slower than it's written, and hopping back one
    // `period` (crossfaded) before it runs out. With the period of a sung note the hop can't be heard.
    struct Shifter
    {
        Ring rings[2];
        float delay = 600, old = 0, fade = 1, fadeStep = 0;

        float latency (float period) const  { return period; }

        void process (float* const* out, int channels, int i, float ratio, float period)
        {
            for (int c = 0; c < channels; ++c)
                rings[c].push (out[c][i]);

            const float drift = 1.0f - ratio;
            const float low = std::abs (drift) * period * 0.5f + 4.0f;

            if (fade >= 1.0f && (delay < low || delay > low + period))
            {
                old = delay;
                delay += delay < low ? period : -period;
                delay = juce::jlimit (low, low + period, delay);
                fade = 0;
                fadeStep = 2.0f / period;
            }

            for (int c = 0; c < channels; ++c)
            {
                const float now = rings[c].read (juce::jmax (1.0f, delay));
                out[c][i] = fade >= 1.0f ? now : now * fade + rings[c].read (juce::jmax (1.0f, old)) * (1.0f - fade);
            }

            delay += drift;
            old += drift;
            fade = juce::jmin (1.0f, fade + fadeStep);
        }
    };

    // what a block of audio and its settings look like to the effects below
    struct Block
    {
        float* channels[2];
        int count, samples;
        double rate;
        const float* knob;
        const te::PluginRenderContext& context;
    };

    struct Limiter
    {
        static constexpr const char* type = fx::limiter;
        float gain = 1;

        // knobs: push, ceiling, release
        void process (Block& b, te::Edit&)
        {
            const float push = juce::Decibels::decibelsToGain (b.knob[0]);
            const float top = juce::Decibels::decibelsToGain (b.knob[1]);
            const float back = 1.0f - std::exp (-1.0f / (float) (b.knob[2] * 0.001 * b.rate));

            for (int i = 0; i < b.samples; ++i)
            {
                float peak = 0;
                for (int c = 0; c < b.count; ++c)
                    peak = juce::jmax (peak, std::abs (b.channels[c][i] * push));

                // ducks at once, so nothing ever gets past the ceiling, and lets go slowly
                gain = juce::jmin (gain + (1.0f - gain) * back, peak > top ? top / peak : 1.0f);

                for (int c = 0; c < b.count; ++c)
                    b.channels[c][i] *= push * gain;
            }
        }
    };

    struct PitchShift
    {
        static constexpr const char* type = fx::pitch;
        Shifter shifter;

        // knobs: semitones, cents, mix
        void process (Block& b, te::Edit&)
        {
            const float ratio = std::pow (2.0f, (std::round (b.knob[0]) + b.knob[1] / 100.0f) / 12.0f);
            const float period = (float) b.rate * 0.03f, mix = b.knob[2];

            for (int i = 0; i < b.samples; ++i)
            {
                const float dry[] = { b.channels[0][i], b.count > 1 ? b.channels[1][i] : 0.0f };
                shifter.process (b.channels, b.count, i, ratio, period);

                for (int c = 0; c < b.count; ++c)
                    b.channels[c][i] = dry[c] + (b.channels[c][i] - dry[c]) * mix;
            }
        }
    };

    // Listens to the voice and nudges it toward the nearest note of the key.
    struct VocalTune
    {
        static constexpr const char* type = fx::tune;
        static constexpr int window = 2048, hop = 512;
        Shifter shifter;
        std::vector<float> heard = std::vector<float> (window, 0.0f);
        int fresh = 0;
        float period = 220, goal = 0, shift = 0;     // goal and shift are in semitones

        static float nearest (float midi, int key, int scale)
        {
            static constexpr int allowed[] = { 0xfff, 0b101010110101, 0b010110101101 };    // every note, major, minor
            const int around = (int) std::lround (midi);
            float best = (float) around, off = 100;

            for (int n = around - 2; n <= around + 2; ++n)
                if (((allowed[scale] >> (((n - key) % 12 + 12) % 12)) & 1) != 0 && std::abs ((float) n - midi) < off)
                {
                    off = std::abs ((float) n - midi);
                    best = (float) n;
                }

            return best;
        }

        // knobs: key, scale, amount, speed
        void process (Block& b, te::Edit&)
        {
            const int key = (int) std::lround (b.knob[0]), scale = (int) std::lround (b.knob[1]);
            const float glide = 1.0f - std::exp (-1.0f / (float) (b.knob[3] * 0.001 * b.rate));

            for (int i = 0; i < b.samples; ++i)
            {
                heard[(size_t) (window - hop + fresh)] = b.channels[0][i];

                if (++fresh == hop)
                {
                    // ponytail: detectPitch allocates on the audio thread, give it a scratch buffer if it ever clicks
                    if (const auto hz = detectPitch (heard.data(), window, b.rate))
                    {
                        const float midi = midiOf (*hz);
                        goal = (nearest (midi, key, scale) - midi) * b.knob[2];
                        period = (float) (b.rate / *hz);
                    }
                    else
                    {
                        goal = 0;
                    }

                    std::copy (heard.begin() + hop, heard.end(), heard.begin());
                    fresh = 0;
                }

                shift += (goal - shift) * glide;
                shifter.process (b.channels, b.count, i, std::pow (2.0f, shift / 12.0f), period);
            }
        }
    };

    // Eight echo lines feeding each other, which gets much thicker and smoother than the basic reverb.
    struct Hall
    {
        static constexpr const char* type = fx::hall;
        static constexpr int lines = 8;
        Ring line[lines], early, spread[2];
        float damped[lines] {};

        static float allpass (Ring& r, float in, float delay)
        {
            const float out = r.read (delay);
            const float feed = in + out * 0.6f;
            r.push (feed);
            return out - feed * 0.6f;
        }

        // knobs: size, tail, damping, gap before it, mix
        void process (Block& b, te::Edit&)
        {
            static constexpr float lengths[lines] = { 29.7f, 37.1f, 41.1f, 43.7f, 53.9f, 61.3f, 67.9f, 73.3f };     // ms
            const float ms = (float) b.rate * 0.001f;
            float delay[lines], keep[lines];

            for (int n = 0; n < lines; ++n)
            {
                delay[n] = lengths[n] * (0.5f + b.knob[0] * 1.5f) * ms;
                keep[n] = std::pow (10.0f, -3.0f * delay[n] / (float) (b.knob[1] * b.rate));
            }

            const float dull = b.knob[2] * 0.8f, mix = b.knob[4];

            for (int i = 0; i < b.samples; ++i)
            {
                float mono = 0;
                for (int c = 0; c < b.count; ++c)
                    mono += b.channels[c][i] / (float) b.count;

                early.push (mono);
                const float in = allpass (spread[1], allpass (spread[0], early.read (b.knob[3] * ms + 1.0f), 4.7f * ms), 12.3f * ms);

                float out[lines], sum = 0;
                for (int n = 0; n < lines; ++n)
                {
                    damped[n] += (line[n].read (delay[n]) - damped[n]) * (1.0f - dull);
                    out[n] = damped[n];
                    sum += out[n];
                }

                for (int n = 0; n < lines; ++n)
                    line[n].push (in + (out[n] - sum * 2.0f / lines) * keep[n]);

                const float wet[] = { (out[0] - out[2] + out[4] - out[6]) * 0.6f, (out[1] - out[3] + out[5] - out[7]) * 0.6f };

                for (int c = 0; c < b.count; ++c)
                    b.channels[c][i] = b.channels[c][i] * (1.0f - mix * 0.5f) + wet[c] * mix;
            }
        }
    };

    // The voice's shape is stamped onto a synth chord: the robot-singer sound.
    struct Vocoder
    {
        static constexpr const char* type = fx::vocoder;
        static constexpr int bands = 20;

        struct Band
        {
            float b0 = 0, a1 = 0, a2 = 0, v1 = 0, v2 = 0, c1 = 0, c2 = 0, level = 0;

            // a band pass, run once for the voice and once for the synth
            float pass (float x, float& s1, float& s2) const
            {
                const float y = b0 * x + s1;
                s1 = s2 - a1 * y;
                s2 = -b0 * x - a2 * y;
                return y;
            }
        };

        Band band[bands];
        float phase[4] {};
        double made = 0;
        juce::Random random { 1 };

        void design (double rate)
        {
            for (int n = 0; n < bands; ++n)
            {
                const float w = 2.0f * pi * 120.0f * std::pow (7500.0f / 120.0f, (float) n / (bands - 1)) / (float) rate;
                const float alpha = std::sin (w) / (2.0f * 7.0f), a0 = 1.0f + alpha;
                band[n].b0 = alpha / a0;
                band[n].a1 = -2.0f * std::cos (w) / a0;
                band[n].a2 = (1.0f - alpha) / a0;
            }

            made = rate;
        }

        // knobs: note, chord, breath, mix
        void process (Block& b, te::Edit&)
        {
            if (made != b.rate)
                design (b.rate);

            static constexpr int chords[3][4] = { { 0, 12, 0, 12 }, { 0, 4, 7, 12 }, { 0, 3, 7, 12 } };
            const auto& chord = chords[(int) std::lround (b.knob[1])];
            float step[4];

            for (int v = 0; v < 4; ++v)
                step[v] = 440.0f * std::pow (2.0f, (std::round (b.knob[0]) + (float) chord[v] - 69.0f) / 12.0f) / (float) b.rate;

            const float up = 1.0f - std::exp (-1.0f / (float) (0.004 * b.rate));
            const float down = 1.0f - std::exp (-1.0f / (float) (0.03 * b.rate));

            for (int i = 0; i < b.samples; ++i)
            {
                float voice = 0;
                for (int c = 0; c < b.count; ++c)
                    voice += b.channels[c][i] / (float) b.count;

                float synth = 0;
                for (int v = 0; v < 4; ++v)
                {
                    phase[v] += step[v];
                    phase[v] -= std::floor (phase[v]);
                    synth += (phase[v] * 2.0f - 1.0f) * 0.25f;
                }

                const float hiss = random.nextFloat() * 2.0f - 1.0f;
                float out = 0;

                for (int n = 0; n < bands; ++n)
                {
                    auto& x = band[n];
                    const float loud = std::abs (x.pass (voice, x.v1, x.v2));
                    x.level += (loud - x.level) * (loud > x.level ? up : down);
                    out += x.pass (n > bands * 2 / 3 ? synth + hiss * b.knob[2] : synth, x.c1, x.c2) * x.level;
                }

                out = juce::jlimit (-1.0f, 1.0f, out * 24.0f);

                for (int c = 0; c < b.count; ++c)
                    b.channels[c][i] += (out - b.channels[c][i]) * b.knob[3];
            }
        }
    };

    // Plays the held notes one at a time, in time with the song. Works on what's in clips and on keys
    // held live, also while the song is stopped.
    struct Arp
    {
        static constexpr const char* type = fx::arp;
        bool held[128] {};
        float velocity[128] {};
        int count = 0, step = 0, sounding = -1;
        double free = 0, next = 0, offAt = 0, expected = -1;     // all in beats
        juce::Random random { 1 };
        std::vector<int> order = std::vector<int> (128 * 3);

        int pick (int pattern, int octaves)
        {
            int n = 0;
            for (int o = 0; o < octaves; ++o)
                for (int p = 0; p < 128; ++p)
                    if (held[p] && p + 12 * o < 128)
                        order[(size_t) n++] = p + 128 * o;     // the octave rides on top

            if (n == 0)
                return -1;

            int i = step % n;

            if (pattern == 1)
                i = n - 1 - i;
            else if (pattern == 2 && n > 1)
            {
                i = step % (2 * n - 2);
                if (i >= n) i = 2 * n - 2 - i;
            }
            else if (pattern == 3)
                i = random.nextInt (n);

            ++step;
            return order[(size_t) i];
        }

        // knobs: speed, pattern, octaves, note length
        void process (Block& b, te::Edit& edit)
        {
            auto* midi = b.context.bufferForMidiMessages;

            if (midi == nullptr)
                return;

            const bool wasEmpty = count == 0;
            bool allOff = midi->isAllNotesOff;

            if (allOff)
                std::fill (std::begin (held), std::end (held), false);

            for (auto& m : *midi)
                if (m.isNoteOn())
                {
                    held[m.getNoteNumber()] = true;
                    velocity[m.getNoteNumber()] = m.getFloatVelocity();
                }
                else if (m.isNoteOff())
                    held[m.getNoteNumber()] = false;
                else if (m.isAllNotesOff())
                    std::fill (std::begin (held), std::end (held), false);

            midi->removeNoteOnsAndOffs();
            count = (int) std::count (std::begin (held), std::end (held), true);

            const double seconds = b.samples / b.rate;
            const auto start = b.context.editTime.getStart();
            const double bpm = edit.tempoSequence.getBpmAt (start);
            const double from = b.context.isPlaying ? edit.tempoSequence.toBeats (start).inBeats() : free;
            const double to = from + seconds * bpm / 60.0;
            free = to;

            const double length = 1.0 / (double) (1 << (int) std::lround (b.knob[0]));     // 1/4, 1/8, 1/16, 1/32

            auto send = [&] (const juce::MidiMessage& m, double beat)
            {
                const double offset = juce::jlimit (0.0, seconds, (beat - from) / (to - from) * seconds);
                midi->addMidiMessage (m, juce::jmax (0.0, offset - b.context.midiBufferOffset), {});
            };

            auto release = [&] (double beat)
            {
                if (sounding >= 0)
                    send (juce::MidiMessage::noteOff (1, sounding), beat);

                sounding = -1;
            };

            const bool jumped = std::abs (from - expected) > 0.01;     // started, looped or seeked
            expected = to;

            if (allOff || count == 0 || jumped)
                release (from);

            if (count == 0)
                return;

            if (wasEmpty || jumped)
            {
                // a chord that lands a hair after the grid line still starts on it
                next = std::ceil (from / length - 0.15) * length;
                step = 0;
            }

            while (true)
            {
                if (sounding >= 0 && offAt < to && offAt <= next)
                    release (offAt);

                if (next >= to)
                    break;

                const double at = juce::jmax (next, from);
                release (at);

                if (const int code = pick ((int) std::lround (b.knob[1]), (int) std::lround (b.knob[2])); code >= 0)
                {
                    const int key = code % 128;
                    sounding = key + 12 * (code / 128);
                    send (juce::MidiMessage::noteOn (1, sounding, velocity[key]), at);
                    offAt = next + length * b.knob[3];
                }

                next += length;
            }
        }
    };

    class ChancePlugin : public te::Plugin, private juce::AsyncUpdater
    {
    public:
        static const char* xmlTypeName;

        explicit ChancePlugin (te::PluginCreationInfo info) : te::Plugin (info) {}

        ~ChancePlugin() override
        {
            watched.removeListener (&watcher);
            cancelPendingUpdate();
            notifyListenersOfDeletion();
        }

        juce::String getName() const override            { return "Note chance"; }
        juce::String getPluginType() override            { return xmlTypeName; }
        juce::String getSelectableDescription() override { return getName(); }
        bool takesMidiInput() override                   { return true; }
        BusLayout getBusses() const override             { return BusLayout::singleStereoInOut(); }
        int getNumOutputChannelsGivenInputs (int in) override { return in; }

        void initialise (const te::PluginInitialisationInfo&) override
        {
            if (auto track = getOwnerTrack(); track != nullptr && watched != track->state)
            {
                watched.removeListener (&watcher);
                watched = track->state;
                watched.addListener (&watcher);
            }

            collect();
        }

        void deinitialise() override {}

        void applyToBuffer (const te::PluginRenderContext& fc) override
        {
            auto* midi = fc.bufferForMidiMessages;

            if (midi == nullptr || ! fc.isPlaying)
                return;

            const juce::SpinLock::ScopedLockType sl (lock);

            midi->removeIf ([&] (const te::MidiMessageWithSource& m)
            {
                if (! m.isNoteOn())
                    return false;

                const auto time = fc.editTime.getStart() + te::TimeDuration::fromSeconds (m.getTimeStamp() + fc.midiBufferOffset);
                const double beat = edit.tempoSequence.toBeats (time).inBeats();

                for (auto& n : unsure)
                    if (n.pitch == m.getNoteNumber() && std::abs (n.beat - beat) < 0.03)
                        return random.nextInt (100) >= n.chance;

                return false;
            });
        }

    private:
        struct Unsure { int pitch; double beat; int chance; };     // a note that doesn't always play, at its beat in the song

        // looks up every such note on the track, once for each time a looping clip comes round to it
        void collect()
        {
            std::vector<Unsure> found;

            if (auto track = dynamic_cast<te::AudioTrack*> (getOwnerTrack()))
                for (auto clip : track->getClips())
                    if (auto midiClip = dynamic_cast<te::MidiClip*> (clip))
                        for (auto note : midiClip->getSequence().getNotes())
                        {
                            const int chance = note->state.getProperty (chanceId, 100);

                            if (chance >= 100)
                                continue;

                            const double start = midiClip->getStartBeat().inBeats();
                            const double end = start + midiClip->getLengthInBeats().inBeats();
                            const double loop = midiClip->isLooping() ? midiClip->getLoopLengthBeats().inBeats() : 0.0;

                            for (double at = start - midiClip->getOffsetInBeats().inBeats() + note->getStartBeat().inBeats(); at < end; at += loop)
                            {
                                if (at > start - 0.03)
                                    found.push_back ({ note->getNoteNumber(), at, chance });

                                if (loop <= 0)
                                    break;
                            }
                        }

            const juce::SpinLock::ScopedLockType sl (lock);
            unsure.swap (found);
        }

        // hears of any change to the track's notes and clips
        struct Watcher : juce::ValueTree::Listener
        {
            explicit Watcher (juce::AsyncUpdater& u) : later (u) {}
            void valueTreePropertyChanged (juce::ValueTree&, const juce::Identifier&) override  { later.triggerAsyncUpdate(); }
            void valueTreeChildAdded (juce::ValueTree&, juce::ValueTree&) override              { later.triggerAsyncUpdate(); }
            void valueTreeChildRemoved (juce::ValueTree&, juce::ValueTree&, int) override       { later.triggerAsyncUpdate(); }
            juce::AsyncUpdater& later;
        };

        void handleAsyncUpdate() override       { collect(); }

        Watcher watcher { *this };

        juce::ValueTree watched;
        juce::SpinLock lock;            // guards unsure
        std::vector<Unsure> unsure;
        juce::Random random;
    };

    const char* ChancePlugin::xmlTypeName = "hforgeChance";

    template <typename Dsp>
    class FxPlugin : public te::Plugin
    {
    public:
        static const char* xmlTypeName;

        explicit FxPlugin (te::PluginCreationInfo info) : te::Plugin (info)
        {
            for (auto& t : effectTypes())
                if (t.type == Dsp::type)
                    spec = &t;

            jassert (spec != nullptr);
            saved = std::make_unique<juce::CachedValue<float>[]> (spec->settings.size());

            for (size_t i = 0; i < spec->settings.size(); ++i)
            {
                auto& s = spec->settings[i];
                saved[i].referTo (state, s.id, getUndoManager(), s.start);
                auto* p = addParam (s.id.toString(), s.name, { s.min, s.max });
                p->attachToCurrentValue (saved[i]);
                params.push_back (p);
            }
        }

        ~FxPlugin() override
        {
            notifyListenersOfDeletion();

            for (auto& p : params)
                p->detachFromCurrentValue();
        }

        juce::String getName() const override            { return spec->name; }
        juce::String getPluginType() override            { return Dsp::type; }
        juce::String getSelectableDescription() override { return getName(); }
        BusLayout getBusses() const override             { return BusLayout::singleStereoInOut(); }
        int getNumOutputChannelsGivenInputs (int in) override { return juce::jmin (in, 2); }
        bool takesMidiInput() override                   { return std::is_same_v<Dsp, Arp>; }
        bool producesAudioWhenNoAudioInput() override    { return std::is_same_v<Dsp, Hall>; }
        double getTailLength() const override            { return std::is_same_v<Dsp, Hall> ? 6.0 : 0.0; }

        void initialise (const te::PluginInitialisationInfo& info) override
        {
            rate = info.sampleRate;
            dsp = std::make_unique<Dsp>();
        }

        void deinitialise() override        {}
        void reset() override               { if (dsp != nullptr) dsp = std::make_unique<Dsp>(); }

        void applyToBuffer (const te::PluginRenderContext& fc) override
        {
            if (dsp == nullptr)
                return;

            float knobs[8] {};
            for (size_t i = 0; i < params.size(); ++i)
                knobs[i] = params[i]->getCurrentValue();

            Block block { { nullptr, nullptr }, 0, fc.bufferNumSamples, rate, knobs, fc };

            if (fc.destBuffer != nullptr)
            {
                block.count = juce::jmin (2, fc.destBuffer->getNumChannels());

                for (int c = 0; c < block.count; ++c)
                    block.channels[c] = fc.destBuffer->getWritePointer (c, fc.bufferStartSample);
            }

            if (block.count > 0 || std::is_same_v<Dsp, Arp>)
                dsp->process (block, edit);
        }

        void restorePluginStateFromValueTree (const juce::ValueTree& v) override
        {
            for (size_t i = 0; i < params.size(); ++i)
            {
                te::copyPropertiesToCachedValues (v, saved[i]);
                params[i]->updateFromAttachedValue();
            }
        }

    private:
        const EffectType* spec = nullptr;
        std::unique_ptr<juce::CachedValue<float>[]> saved;
        std::vector<te::AutomatableParameter::Ptr> params;
        std::unique_ptr<Dsp> dsp;
        double rate = 44100.0;
    };

    template <typename Dsp>
    const char* FxPlugin<Dsp>::xmlTypeName = Dsp::type;
}

void registerOwnEffects (te::PluginManager& manager)
{
    manager.createBuiltInType<FxPlugin<Arp>>();
    manager.createBuiltInType<FxPlugin<Limiter>>();
    manager.createBuiltInType<FxPlugin<PitchShift>>();
    manager.createBuiltInType<FxPlugin<VocalTune>>();
    manager.createBuiltInType<FxPlugin<Hall>>();
    manager.createBuiltInType<FxPlugin<Vocoder>>();
    manager.createBuiltInType<ChancePlugin>();
}

bool isChance (te::Plugin& p)
{
    return p.getPluginType() == ChancePlugin::xmlTypeName;
}

void useChance (te::AudioTrack& track)
{
    for (auto plugin : track.pluginList)
        if (isChance (*plugin))
            return;

    auto plugin = track.edit.getPluginCache().createNewPlugin (ChancePlugin::xmlTypeName, {});

    if (plugin == nullptr)
        throw std::runtime_error ("Couldn't set up note chance");

    track.pluginList.insertPlugin (plugin, 0, nullptr);    // ahead of the arpeggiator and the instrument
}
}
