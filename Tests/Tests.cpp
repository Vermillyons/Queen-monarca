#include "PluginEditor.h"
#include <iostream>
using namespace juce;
static int fails = 0;
static void check (bool ok, const String& what) { std::cout << (ok ? "ok    " : "FAIL  ") << what << std::endl; if (! ok) ++fails; }

struct Rig
{
    explicit Rig (double r = 48000, int b = 512, int chans = 2) : rate (r), block (b)
    {
        auto l = p.getBusesLayout(); const auto set = chans == 1 ? AudioChannelSet::mono() : AudioChannelSet::stereo();
        l.inputBuses.getReference (0) = set; l.outputBuses.getReference (0) = set; p.setBusesLayout (l); n = chans;
    }
    void set (const char* id, float v) { auto* q = p.params.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); }
    void start() { p.setRateAndBufferSizeDetails (rate, block); p.prepareToPlay (rate, block); }
    AudioBuffer<float> run (AudioBuffer<float> b, std::function<void (int)> each = {})
    {
        MidiBuffer m; for (int i = 0; i < b.getNumSamples(); i += block) { if (each) each (i); AudioBuffer<float> s (b.getArrayOfWritePointers(), n, i, jmin (block, b.getNumSamples() - i)); p.processBlock (s, m); } return b;
    }
    AudioBuffer<float> sine (double hz, float db, double secs) { AudioBuffer<float> b (n, (int) (rate * secs)); for (int i = 0; i < b.getNumSamples(); ++i) for (int c = 0; c < n; ++c) b.setSample (c, i, Decibels::decibelsToGain (db) * (float) std::sin (MathConstants<double>::twoPi * hz * i / rate)); return b; }
    // Size of one frequency in the last half second.
    double tone (const AudioBuffer<float>& b, double hz, int c = 0) const { const int len = (int) (rate * 0.5), st = b.getNumSamples() - len; double re = 0, im = 0; for (int i = 0; i < len; ++i) { const double t = MathConstants<double>::twoPi * hz * (st + i) / rate; re += b.getSample (c, st + i) * std::cos (t); im += b.getSample (c, st + i) * std::sin (t); } return 20 * std::log10 (2 * std::sqrt (re * re + im * im) / len + 1e-12); }
    void clean() { set ("threshold", 0); set ("drive", 0); set ("weight", 0); set ("makeup", 0); set ("mix", 100); set ("input", 0); }
    QMProcessor p; double rate; int block, n = 2;
};
static bool finite (const AudioBuffer<float>& b) { for (int c = 0; c < b.getNumChannels(); ++c) for (int i = 0; i < b.getNumSamples(); ++i) if (! std::isfinite (b.getSample (c, i))) return false; return true; }
static float jump (const AudioBuffer<float>& b, int from) { float m = 0; for (int i = from; i < b.getNumSamples() - 2; ++i) m = jmax (m, std::abs (b.getSample (0, i + 1) - 2 * b.getSample (0, i) + b.getSample (0, i - 1))); return m; }

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui;
    if (argc > 1)
    {
        Rig r; r.start(); r.p.loadPreset (3); QMEditor e (r.p); e.setSize (1280, 700);
        auto shot = [&] (const String& f, float s = 1) { auto im = e.createComponentSnapshot (e.getLocalBounds(), true, s); FileOutputStream o (File (argv[1]).getChildFile (f)); o.setPosition (0); o.truncate(); PNGImageFormat().writeImageToStream (im, o); };
        for (int i = 0; i < 40; ++i) e.refresh(); shot ("silent.png");
        const auto s = r.sine (220, -13, 1.0); r.run (s); for (int i = 0; i < 40; ++i) e.refresh(); shot ("playing.png"); shot ("retina.png", 2);
        r.set ("makeup", 24); r.set ("input", 14); e.panel.meter.setMode (2); r.run (r.sine (220, -1, 1.0)); for (int i = 0; i < 40; ++i) e.refresh(); shot ("clipping.png");
        e.setSize (768, 420); shot ("small.png"); return 0;
    }

    for (double sr : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
    {
        Rig r (sr); r.clean(); r.set ("weight", 100); r.start();
        String s; bool ok = true;
        for (auto [hz, lo, hi] : { std::tuple<double, double, double> { 20, -0.6, 0.6 }, { 80, 2.7, 3.2 }, { 200, 0.3, 1.2 }, { 1000, -0.2, 0.2 }, { 10000, 0.1, 0.7 } })
        { const double g = r.tone (r.run (r.sine (hz, -30, 1.5)), hz) + 30; s << hz << " Hz " << String (g, 2) << "  "; ok &= g > lo && g < hi; }
        check (ok, "Low weight at 100%, " + String (sr) + ": " + s);
    }
    {
        String s; double last = -99; bool ok = true;
        for (float d : { 0.0f, 25.0f, 50.0f, 100.0f })
        { Rig r; r.clean(); r.set ("drive", d); r.start(); const auto o = r.run (r.sine (500, -12, 1.5)); const double f = r.tone (o, 500), h2 = r.tone (o, 1000) - f, h3 = r.tone (o, 1500) - f; s << d << "%: 2nd " << String (h2, 0) << " 3rd " << String (h3, 0) << " dB  "; ok &= h2 > last; last = h2; }
        check (ok, "Tube drive adds harmonics: " + s);
    }
    {
        String s; double lastOut = -200, lastGr = -1; bool ok = true;
        for (float l : { -40.0f, -30.0f, -20.0f, -10.0f, 0.0f }) { Rig r; r.clean(); r.set ("threshold", -24); r.start(); const double o = r.tone (r.run (r.sine (500, l, 4)), 500); const double gr = l - o; s << l << ">" << String (o, 1) << "  "; ok &= o > lastOut && gr >= lastGr - 0.05; lastOut = o; lastGr = gr; }
        check (ok, "Compression curve, threshold -24: " + s);
    }
    {
        String s; bool ok = true; double la = 1e9, lr = 1e9;
        for (int k = 0; k < 5; ++k)
        {
            double t[2]; for (int w = 0; w < 2; ++w)
            {
                Rig r (48000, 16); r.clean(); r.set ("threshold", -30); r.set (w ? "release" : "attack", (float) k); r.set (w ? "attack" : "release", 2); r.start();
                auto b = r.sine (2000, -40, w ? 8 : 1.5); const int on = 24000, off = w ? 38400 : b.getNumSamples(); for (int i = on; i < off; ++i) for (int c = 0; c < 2; ++c) b.setSample (c, i, b.getSample (c, i) * 31.6f);
                std::vector<float> gr; r.run (b, [&] (int) { gr.push_back (r.p.meters.reductionDb.load()); });
                const size_t a = (size_t) (w ? off : on) / 16 + 1; const float top = w ? gr[a - 1] : gr.back(); size_t i = a; while (i < gr.size() && (w ? gr[i] > top * 0.37f : gr[i] < top * 0.63f)) ++i; t[w] = (double) (i - a) * 16 / 48.0;
            }
            s << String (t[0], 1) << "/" << String (t[1], 0) << " ms  "; ok &= t[0] <= la && t[1] < lr; la = t[0]; lr = t[1];
        }
        check (ok, "Attack/release, slow to fast: " + s);
    }
    { double g[2]; for (int f = 0; f < 2; ++f) { Rig r; r.clean(); r.set ("threshold", -30); r.set ("filter", f ? 250.0f : 40.0f); r.start(); r.run (r.sine (50, -10, 2)); g[f] = r.p.meters.reductionDb.load(); } check (g[1] < g[0] * 0.3, "Sidechain filter, 50 Hz tone: " + String (g[0], 1) + " dB off, " + String (g[1], 1) + " dB at 250 Hz"); }
    {
        double e[2]; for (int l = 0; l < 2; ++l) { Rig r; r.clean(); r.set ("threshold", -30); r.set ("link", (float) l); r.start(); auto b = r.sine (500, -10, 2); b.applyGain (1, 0, b.getNumSamples(), 0.03f); const auto o = r.run (b); e[l] = r.tone (o, 500, 0) - r.tone (o, 500, 1); }
        check (std::abs (e[1] - 30.46) < 0.2 && e[0] < 29, "Stereo link keeps the balance: " + String (e[1], 1) + " dB linked, " + String (e[0], 1) + " dB dual mono");
    }
    { double d = 0; for (float i : { -12.0f, 12.0f }) { Rig r; r.clean(); r.set ("input", i); r.start(); d = jmax (d, std::abs (r.tone (r.run (r.sine (500, -40, 1.5)), 500) + 40)); } check (d < 0.1, "Auto gain holds the level within " + String (d, 3) + " dB"); }
    for (int o = 0; o < 3; ++o)
    {
        Rig r; r.set ("os", (float) o); r.set ("mix", 0); r.start(); Random rnd (1); AudioBuffer<float> b (2, 48000); for (int c = 0; c < 2; ++c) for (int i = 0; i < 48000; ++i) b.setSample (c, i, rnd.nextFloat() - 0.5f);
        const auto y = r.run (b); const int lat = r.p.getLatencySamples(); float d = 0; for (int i = lat; i < 48000; ++i) d = jmax (d, std::abs (y.getSample (0, i) - b.getSample (0, i - lat)));
        Rig q; q.clean(); q.set ("os", (float) o); q.set ("mix", 50); q.start(); const double half = q.tone (q.run (q.sine (9000, -30, 1.5)), 9000) + 30;
        check (d < 1e-5f && std::abs (half) < 0.3, "Oversampling " + String (1 << o) + "x: delay " + String (lat) + " samples, dry exact, 50% mix at 9 kHz " + String (half, 2) + " dB");
    }
    {
        for (int o = 0; o < 3; ++o) { Rig r (44100); r.clean(); r.set ("drive", 100); r.set ("os", (float) o); r.start(); const double al = r.tone (r.run (r.sine (9000, -6, 1.5)), 44100 - 27000.0 - 0) ; std::cout << "      aliasing of 9 kHz at " << (1 << o) << "x: " << String (al, 0) << " dB" << std::endl; }
    }
    {
        String worst; float m = 0; struct Move { const char* id; float a, b; };
        for (auto mv : { Move { "bypass", 0, 1 }, { "auto", 0, 1 }, { "link", 0, 1 }, { "os", 0, 2 }, { "input", -12, 12 }, { "threshold", -40, 0 }, { "drive", 0, 100 }, { "weight", 0, 100 }, { "filter", 40, 250 }, { "makeup", 0, 12 }, { "mix", 0, 100 } })
        {
            Rig r; r.set ("threshold", -24); r.start(); int k = 0; const auto y = r.run (r.sine (200, -12, 2), [&] (int i) { if (i > 24000 && ++k % 12 == 0) r.set (mv.id, (k / 12) % 2 ? mv.a : mv.b); });
            const float j = jump (y, 12000); if (j > m) { m = j; worst = mv.id; }
        }
        check (m < 0.02f, "No clicks when switching or jumping controls; worst step " + String (m, 4) + " (" + worst + ")");
    }
    {
        Rig r; r.start(); auto b = r.sine (200, -6, 1); b.setSample (0, 5000, std::numeric_limits<float>::quiet_NaN()); b.setSample (1, 6000, std::numeric_limits<float>::infinity()); b.setSample (0, 7000, 1e30f);
        const auto y = r.run (b); check (finite (y) && y.getMagnitude (0, 40000, 8000) > 0.01f, "Recovers from broken input samples");
        AudioBuffer<float> z (2, 48000 * 5); z.clear(); const auto q = r.run (z); check (q.getMagnitude (0, 48000 * 4, 48000) < 1e-6f, "Silent when the input is silent");
    }
    { bool ok = true; for (double sr : { 44100.0, 192000.0 }) for (int bl : { 1, 17, 64, 2048 }) for (int c : { 1, 2 }) { Rig r (sr, bl, c); r.p.loadPreset (4); r.start(); ok &= finite (r.run (r.sine (300, -6, 0.3))) && r.n == r.p.getTotalNumOutputChannels(); } check (ok, "Mono and stereo, block sizes 1 to 2048"); }
    { Rig r; r.clean(); r.start(); r.run (r.sine (500, -3, 0.5)); const int before = r.p.meters.clipCount.load(); r.set ("makeup", 12); r.run (r.sine (500, -3, 0.5)); check (before == 0 && r.p.meters.clipCount.load() > 0, "Clip light: off at -3 dB, on once the output passes 0 dB"); }
    {
        // Voice-like test: a 160 Hz buzz with harmonics, syllables, and peaks near -8 dB.
        auto voice = [] (Rig& r) { AudioBuffer<float> b (2, (int) (r.rate * 6)); for (int i = 0; i < b.getNumSamples(); ++i) { const double t = i / r.rate, e = std::pow (std::abs (std::sin (t * 5.3) * std::cos (t * 0.9 + 0.3)), 0.6); double x = 0; for (int h = 1; h < 14; ++h) x += std::sin (MathConstants<double>::twoPi * 160 * h * t + h * h * 0.7) / std::pow (h, 1.1); for (int c = 0; c < 2; ++c) b.setSample (c, i, (float) (x * e)); } b.applyGain (0.4f / b.getMagnitude (0, b.getNumSamples())); return b; };
        bool ok = true;
        for (int i = 0; i < (int) qm::presets.size(); ++i)
        {
            Rig r; r.p.loadPreset (i); r.start(); const auto in = voice (r); float g = 0; double av = 0; int k = 0; const auto y = r.run (in, [&] (int) { const float x = r.p.meters.reductionDb.load(); g = jmax (g, x); av += x; ++k; });
            const double lv = Decibels::gainToDecibels (y.getRMSLevel (0, 0, y.getNumSamples()) / in.getRMSLevel (0, 0, in.getNumSamples())), pk = Decibels::gainToDecibels (y.getMagnitude (0, y.getNumSamples()));
            std::cout << "      " << String (qm::presets[(size_t) i].name).paddedRight (' ', 24) << "reduction avg " << String (av / k, 1) << " max " << String (g, 1) << "  level " << String (lv, 1) << "  peak " << String (pk, 1) << std::endl; ok &= pk < 0 && std::abs (lv) < 5;
        }
        check (ok, "All 16 presets stay under 0 dB and near the original level");
    }
    {
        Rig r; r.p.loadPreset (4); r.set ("mix", 33); r.p.compare (1); r.p.loadPreset (9); MemoryBlock mb; r.p.getStateInformation (mb);
        Rig q; q.p.setStateInformation (mb.getData(), (int) mb.getSize()); bool ok = q.p.presetName == "Tight Kick" && q.p.slot() == 1; for (auto& [k, v] : r.p.snapshot().v) ok &= std::abs (q.p.snapshot().v[k] - v) < 1e-5f;
        q.p.compare (0); ok &= std::abs (q.p.params.getRawParameterValue ("mix")->load() - 33) < 0.01f; check (ok, "Project save and reload, both A and B");
        Rig u; u.p.loadPreset (4); u.p.undo(); bool un = u.p.presetName == "Default" && std::abs (u.p.params.getRawParameterValue ("threshold")->load() + 18) < 0.01f; u.p.redo(); un &= u.p.presetName == "Aggressive Vocal"; check (un, "Undo and redo");
        const char junk[] = "not a state"; u.p.setStateInformation (junk, sizeof junk); check (u.p.presetName == "Aggressive Vocal", "Ignores a damaged save");
    }
    { Rig r; r.set ("os", 2); r.start(); const auto b = r.sine (300, -10, 20); const auto t = Time::getMillisecondCounterHiRes(); r.run (b); const double pc = (Time::getMillisecondCounterHiRes() - t) / 200; check (pc < 15, "CPU here at 4x: " + String (pc, 1) + "% of one core"); }
    std::cout << (fails ? String (fails) + " FAILED" : String ("ALL PASSED")) << std::endl; return fails;
}
