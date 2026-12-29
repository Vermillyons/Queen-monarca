#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <cmath>
#include <memory>
#include <vector>

namespace qm
{
// Plain values, in the units shown on the panel.
struct Settings
{
    float inputDb = 0, thresholdDb = -18, filterHz = 40, drive = 15, weight = 30, makeupDb = 0, mix = 100;
    int attack = 2, release = 2, oversampling = 1; // steps 0..4 slow to fast; 0 = off, 1 = 2x, 2 = 4x
    bool bypass = false, autoGain = true, link = true;
};

struct Meters
{
    std::array<std::atomic<float>, 2> inputDb { -100.0f, -100.0f };
    std::atomic<float> outputDb { -100.0f }, reductionDb { 0.0f };
    std::atomic<int> clipCount { 0 };
};

/** Input > low-end bump > tube stage > variable-mu style compressor > makeup > mix.
    Nothing here allocates or locks after prepare(). */
class Engine
{
public:
    static constexpr float weightHz = 80.0f, weightMaxDb = 3.0f, filterOffBelow = 50.0f;

    void prepare (double sampleRate, int maxBlock, int channels, const Settings& s)
    {
        rate = sampleRate; block = juce::jmax (1, maxBlock); chans = juce::jlimit (1, 2, channels);
        int maxLat = 0;
        for (int i = 0; i < 3; ++i)
        {
            os[(size_t) i] = std::make_unique<juce::dsp::Oversampling<float>> ((size_t) chans, (size_t) i,
                juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple, true, true);
            os[(size_t) i]->initProcessing ((size_t) block);
            maxLat = juce::jmax (maxLat, latencyFor (i));
        }
        wet.setSize (chans, block); dry.setSize (chans, block);
        delay.setSize (chans, maxLat + 1); delay.clear(); delayPos = 0;
        active = juce::jlimit (0, 2, s.oversampling); ramp = Ramp::none;
        configureRate(); snap (s); clearState();
        mixSm = s.mix * 0.01f; bypSm = s.bypass ? 0.0f : 1.0f;
        inMs = { 0.0f, 0.0f }; outMs = 0.0f; grMeter = 0.0f;
    }

    int latencyFor (int factor) const { return juce::roundToInt (os[(size_t) factor]->getLatencyInSamples()); }

    void process (juce::AudioBuffer<float>& buf, const Settings& s, Meters& m)
    {
        const int n = buf.getNumSamples();
        for (int pos = 0; pos < n; pos += block)
            processChunk (buf, pos, juce::jmin (block, n - pos), s, m);
    }

private:
    enum class Ramp { none, out, wait, in };
    // Topology-preserving state variable filter (stable while its settings move).
    struct Svf
    {
        float a = 0, b = 0;
        void run (float x, float g, float k, float& bp, float& hp)
        {
            hp = (x - (g + k) * a - b) / (1.0f + g * (g + k));
            const float v = g * hp; bp = v + a; a = bp + v;
            const float w = g * bp, lp = w + b; b = lp + w;
        }
    };
    struct Chan { Svf bump, side; float dcX = 0, dcY = 0, avg = 0, air = 0, fast = 0, slow = 0; };

    static float onePole (double seconds, double r) { return 1.0f - (float) std::exp (-1.0 / (seconds * r)); }

    void configureRate()
    {
        osRate = rate * (1 << active);
        smooth = onePole (0.015, osRate);
        bumpG = std::tan (juce::MathConstants<float>::pi * weightHz / (float) osRate);
        dcR = 1.0f - juce::MathConstants<float>::twoPi * 4.0f / (float) osRate;
        static constexpr double atk[] { 0.040, 0.024, 0.014, 0.007, 0.0025 };
        static constexpr double rel[] { 1.1, 0.6, 0.3, 0.15, 0.07 };
        for (size_t i = 0; i < 5; ++i) { atkC[i] = onePole (atk[i], osRate); relC[i] = onePole (rel[i], osRate); slowRelC[i] = onePole (juce::jmin (2.0, rel[i] * 4.0), osRate); }
        slowAtkC = onePole (0.35, osRate); avgC = onePole (0.004, osRate); airC = onePole (1.0 / (juce::MathConstants<double>::twoPi * 9000.0), osRate);
        sideG = filterG (sideHz);
    }
    float filterG (float hz) const { return std::tan (juce::MathConstants<float>::pi * hz / (float) osRate); }

    struct Targets { float in, thr, drv, bump, mak, side, hz; };
    static Targets targets (const Settings& s)
    {
        const bool off = s.filterHz < filterOffBelow;
        return { juce::Decibels::decibelsToGain (s.inputDb), s.thresholdDb, 0.1f + 2.9f * std::pow (s.drive * 0.01f, 1.4f),
                 juce::Decibels::decibelsToGain (weightMaxDb * s.weight * 0.01f) - 1.0f, juce::Decibels::decibelsToGain (s.makeupDb),
                 off ? 0.0f : 1.0f, juce::jmax (filterOffBelow, s.filterHz) };
    }
    void snap (const Settings& s)
    {
        const auto t = targets (s); in = t.in; thr = t.thr; drv = t.drv; bump = t.bump; mak = t.mak; side = t.side; sideHz = t.hz;
        comp = s.autoGain ? 1.0f : 0.0f; linkSm = s.link ? 1.0f : 0.0f; sideG = filterG (sideHz);
    }
    void clearState() { ch = {}; for (auto& o : os) o->reset(); }

    // Reduction the tubes would settle at: the ratio rises the harder it is pushed.
    static float curve (float overDb)
    {
        constexpr float knee = 4.0f; // wide and soft: about 1.4:1 at first, past 2:1 when leaned on
        const float o = overDb > 40.0f ? overDb : knee * std::log1p (std::exp (overDb / knee));
        return juce::jmin (40.0f, o * (1.0f - 1.0f / (1.0f + 0.35f * juce::jmin (1.0f, o * 0.25f) + 0.05f * o)));
    }

    void processChunk (juce::AudioBuffer<float>& buf, int pos, int n, const Settings& s, Meters& m)
    {
        bool clipped = false;
        const int want = juce::jlimit (0, 2, s.oversampling);
        if (want != active && ramp == Ramp::none) { ramp = Ramp::out; rampPos = 0; }
        const int fadeLen = juce::jmax (8, juce::roundToInt (rate * 0.006)), waitLen = juce::roundToInt (rate * 0.03);
        const int lat = latencyFor (active), dn = delay.getNumSamples();

        for (int c = 0; c < chans; ++c)
        {
            auto* x = buf.getWritePointer (c, pos); auto* w = wet.getWritePointer (c); auto* d = dry.getWritePointer (c); auto* q = delay.getWritePointer (c);
            int p = delayPos;
            for (int i = 0; i < n; ++i)
            {
                if (! std::isfinite (x[i])) x[i] = 0.0f;
                x[i] = juce::jlimit (-64.0f, 64.0f, x[i]);
                clipped |= std::abs (x[i]) >= 0.99999f;
                w[i] = x[i]; q[p] = x[i];
                d[i] = q[(p + dn - lat) % dn];
                if (++p == dn) p = 0;
            }
        }
        delayPos = (delayPos + n) % dn;

        juce::dsp::AudioBlock<float> wb (wet.getArrayOfWritePointers(), (size_t) chans, (size_t) n);
        auto up = os[(size_t) active]->processSamplesUp (wb);
        tubeAndCompress (up, s);
        os[(size_t) active]->processSamplesDown (wb);

        // Mix, power switch and a short fade when the oversampling setting changes.
        const float c15 = onePole (0.015, rate), mixT = s.mix * 0.01f, bypT = s.bypass ? 0.0f : 1.0f;
        const float vu = onePole (0.12, rate);
        bool bad = false;
        for (int i = 0; i < n; ++i)
        {
            mixSm += c15 * (mixT - mixSm); bypSm += c15 * (bypT - bypSm);
            float fade = 1.0f;
            if (ramp == Ramp::out)  fade = 1.0f - (float) juce::jmin (++rampPos, fadeLen) / (float) fadeLen;
            if (ramp == Ramp::wait) { fade = 0.0f; if (++rampPos >= waitLen) { ramp = Ramp::in; rampPos = 0; } }
            else if (ramp == Ramp::in) { fade = (float) ++rampPos / (float) fadeLen; if (rampPos >= fadeLen) ramp = Ramp::none; }
            fade = fade * fade * (3.0f - 2.0f * fade);
            float sum = 0.0f;
            for (int c = 0; c < chans; ++c)
            {
                const float dr = dry.getSample (c, i); float wt = wet.getSample (c, i);
                if (! std::isfinite (wt)) { wt = 0.0f; bad = true; }
                const float y = (dr + (wt - dr) * mixSm * bypSm) * fade;
                clipped |= std::abs (y) >= 0.99999f;
                buf.setSample (c, pos + i, y); sum = juce::jmax (sum, y * y);
                const float xi = dr * (s.bypass ? 1.0f : in);
                inMs[(size_t) c] += vu * (xi * xi - inMs[(size_t) c]);
            }
            outMs += vu * (sum - outMs);
        }
        if (bad) clearState();
        if (ramp == Ramp::out && rampPos >= fadeLen) { active = want; configureRate(); clearState(); ramp = Ramp::wait; rampPos = 0; }

        if (chans == 1) inMs[1] = inMs[0];
        for (size_t c = 0; c < 2; ++c) m.inputDb[c].store (juce::Decibels::gainToDecibels (std::sqrt (inMs[c]), -100.0f), std::memory_order_relaxed);
        m.outputDb.store (juce::Decibels::gainToDecibels (std::sqrt (outMs), -100.0f), std::memory_order_relaxed);
        m.reductionDb.store (s.bypass ? 0.0f : grMeter, std::memory_order_relaxed);
        if (clipped) m.clipCount.fetch_add (1, std::memory_order_relaxed);
    }

    void tubeAndCompress (juce::dsp::AudioBlock<float>& b, const Settings& s)
    {
        const auto t = targets (s);
        const float aut = s.autoGain ? 1.0f : 0.0f, lnk = s.link ? 1.0f : 0.0f;
        const float ac = atkC[(size_t) juce::jlimit (0, 4, s.attack)], rc = relC[(size_t) juce::jlimit (0, 4, s.release)], src = slowRelC[(size_t) juce::jlimit (0, 4, s.release)];
        const int n = (int) b.getNumSamples();
        float* data[2] { b.getChannelPointer (0), chans > 1 ? b.getChannelPointer (1) : nullptr };
        constexpr float bias = 0.22f; const float tb = std::tanh (bias), slope = 1.0f - tb * tb;
        float loudest = 0.0f;

        for (int i = 0; i < n; ++i)
        {
            in += smooth * (t.in - in); thr += smooth * (t.thr - thr); drv += smooth * (t.drv - drv); bump += smooth * (t.bump - bump);
            mak += smooth * (t.mak - mak); side += smooth * (t.side - side); comp += smooth * (aut - comp); linkSm += smooth * (lnk - linkSm);
            sideHz += smooth * (t.hz - sideHz);
            if ((i & 15) == 0) sideG = filterG (sideHz);

            float level[2] {};
            for (int c = 0; c < chans; ++c)
            {
                auto& k = ch[(size_t) c];
                float x = data[c][i] * in, bp, hp;
                k.bump.run (x, bumpG, bumpK, bp, hp);
                x += bump * bumpK * bp;                                               // up to +3 dB around 80 Hz
                k.air += airC * (x - k.air); x += airLift * (x - k.air);              // a touch of openness on top
                x = (std::tanh (drv * x + bias) - tb) / (drv * slope);                // lopsided curve: even and odd harmonics
                const float y = x - k.dcX + dcR * k.dcY; k.dcX = x; k.dcY = y;        // removes the offset that leaves behind
                data[c][i] = y;
                k.side.run (y, sideG, juce::MathConstants<float>::sqrt2, bp, hp);
                const float sc = y + side * (hp - y); k.avg += avgC * (sc * sc - k.avg); level[c] = k.avg;
            }
            const float both = juce::jmax (level[0], level[1]);
            // Undo the input gain when auto gain is on, sliding between the two so the switch is silent.
            const float out = mak * (1.0f + comp * (1.0f / in - 1.0f));
            for (int c = 0; c < chans; ++c)
            {
                auto& k = ch[(size_t) c];
                const float lv = level[c] + linkSm * (both - level[c]);
                const float want = curve (10.0f * std::log10 (2.0f * lv + 1.0e-12f) - thr);
                k.fast += (want > k.fast ? ac : rc) * (want - k.fast);
                k.slow += (k.fast > k.slow ? slowAtkC : src) * (k.fast - k.slow);     // long passages recover more slowly
                const float gr = juce::jmax (k.fast, 0.6f * k.slow);
                loudest = juce::jmax (loudest, gr);
                data[c][i] *= std::exp (-0.115129255f * gr) * out;
            }
        }
        grMeter = loudest;
    }

    double rate = 48000, osRate = 96000;
    int block = 512, chans = 2, active = 1, delayPos = 0, rampPos = 0;
    std::array<std::unique_ptr<juce::dsp::Oversampling<float>>, 3> os;
    juce::AudioBuffer<float> wet, dry, delay;
    std::array<Chan, 2> ch;
    Ramp ramp = Ramp::none;
    static constexpr float bumpK = 1.25f, airLift = 0.07f;
    float smooth = 0, bumpG = 0, dcR = 0, slowAtkC = 0, sideG = 0, avgC = 0, airC = 0;
    std::array<float, 5> atkC {}, relC {}, slowRelC {};
    float in = 1, thr = -18, drv = 0.1f, bump = 0, mak = 1, side = 0, sideHz = 50, comp = 1, linkSm = 1, mixSm = 1, bypSm = 1;
    std::array<float, 2> inMs {}; float outMs = 0, grMeter = 0;
};
} // namespace qm
