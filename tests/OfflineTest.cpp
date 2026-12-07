// Offline DSP test for AUTO TUNE 007: renders synthetic vocals through TuneEngine and measures output pitch.
#include "../Source/DSP/TuneEngine.h"
#include <cstdio>
#include <vector>
#include <cmath>
#include <algorithm>

using namespace aura;

static std::vector<float> makeVoice (double sr, double hz, double seconds, double vibratoCents)
{
    std::vector<float> x ((size_t) (sr * seconds));
    double phase = 0.0;
    for (size_t i = 0; i < x.size(); ++i)
    {
        const double t = (double) i / sr;
        const double f = hz * std::pow (2.0, vibratoCents * std::sin (2 * kPi * 5.5 * t) / 1200.0);
        phase += 2 * kPi * f / sr;
        double s = 0.0;
        for (int k = 1; k <= 14; ++k)
        {
            const double hk = f * k;
            const double env = std::exp (-std::pow ((hk - 700) / 400, 2)) + 0.6 * std::exp (-std::pow ((hk - 1200) / 500, 2)) + 0.15;
            s += env * std::sin (phase * k) / k;
        }
        x[i] = (float) (0.3 * s);
    }
    return x;
}

static float measure (const std::vector<float>& x, double sr, size_t start)
{
    YinPitchDetector d;
    d.prepare (sr);
    std::vector<float> fs;
    for (size_t i = 0; i < x.size(); ++i)
        if (d.pushSample (x[i]) && i > start && d.getFrequency() > 0) fs.push_back (d.getFrequency());
    if (fs.empty()) return 0.0f;
    std::nth_element (fs.begin(), fs.begin() + (long) fs.size() / 2, fs.end());
    return fs[fs.size() / 2];
}

static int failures = 0;

static void run (const char* name, double sr, double inHz, TuneSettings s, double expectedHz, double vib = 0, TuneEngine* keep = nullptr)
{
    TuneEngine local;
    TuneEngine& e = keep ? *keep : local;
    e.prepare (sr, 2, s.lowLatency, s.range);
    e.setSettings (s);
    auto L = makeVoice (sr, inHz, 2.0, vib);
    auto R = L;
    bool bad = false;
    float peak = 0;
    for (size_t off = 0; off < L.size(); off += 512)
    {
        const int n = (int) std::min<size_t> (512, L.size() - off);
        float* ch[2] = { L.data() + off, R.data() + off };
        e.process (ch, 2, n);
    }
    for (float v : L) { if (! std::isfinite (v)) bad = true; peak = std::max (peak, std::abs (v)); }
    const float out = measure (L, sr, (size_t) (sr * 0.8));
    const double cents = out > 0 ? 1200.0 * std::log2 (out / expectedHz) : 9999;
    const bool ok = ! bad && std::abs (cents) < 15 && peak < 2.0f;
    if (! ok) ++failures;
    std::printf ("[%s] %-36s sr=%6.0f in=%7.2fHz out=%7.2fHz expected=%7.2fHz err=%+6.1fc latency=%dsmp\n",
                 ok ? "PASS" : "FAIL", name, sr, inHz, out, expectedHz, cents, e.getLatencySamples());
}

int main()
{
    for (double sr : { 44100.0, 48000.0, 88200.0, 96000.0 })
    {
        TuneEngine qualityEngine, lowLatencyEngine;
        qualityEngine.prepare (sr, 2, false);
        lowLatencyEngine.prepare (sr, 2, true, 2);
        const double qualityMs = qualityEngine.getLatencySamples() * 1000.0 / sr;
        const double lowLatencyMs = lowLatencyEngine.getLatencySamples() * 1000.0 / sr;
        const bool latencyOk = qualityMs >= 39.0 && qualityMs <= 43.0
                            && lowLatencyMs >= 27.0 && lowLatencyMs <= 31.0;
        if (! latencyOk) ++failures;
        std::printf ("[%s] Latency sr=%6.0f Quality=%d smp/%.2f ms Low=%d smp/%.2f ms\n",
                     latencyOk ? "PASS" : "FAIL", sr,
                     qualityEngine.getLatencySamples(), qualityMs,
                     lowLatencyEngine.getLatencySamples(), lowLatencyMs);

        // Explicit chromatic mask: all twelve notes are allowed.
        TuneSettings chrom; chrom.scale = 13; chrom.manualNotes.fill (true);
        run ("Chromatic 228Hz -> A#3", sr, 228, chrom, 233.08);

        // Scale index 0 is Major; C major excludes A# and targets A3.
        TuneSettings cmaj; cmaj.key = 0; cmaj.scale = 0;
        run ("C Major 228Hz -> A3", sr, 228, cmaj, 220.00);
        run ("C Major male 105Hz -> A2", sr, 105, cmaj, 110.00);
        run ("C Major female 505Hz -> B4", sr, 505, cmaj, 493.88);

        TuneSettings fast = cmaj; fast.retuneMs = 0.0f;
        run ("Retune 0ms 228Hz -> A3", sr, 228, fast, 220.00);
        TuneSettings magic = cmaj; magic.magic = 1.0f;
        run ("Magic 100% faster correction", sr, 228, magic, 220.00);
        TuneSettings lowLatency = cmaj; lowLatency.lowLatency = true; lowLatency.range = 2;
        run ("Low latency mode 228Hz -> A3", sr, 228, lowLatency, 220.00);

        TuneSettings byp = cmaj; byp.bypass = true;
        run ("Bypass keeps 228Hz", sr, 228, byp, 228.0);
        TuneSettings noCorrection = cmaj; noCorrection.correctionAmount = 0.0f;
        run ("Correction Amount 0% keeps 228Hz", sr, 228, noCorrection, 228.0);
        TuneSettings dryMix = cmaj; dryMix.mix = 0.0f;
        run ("Mix 0% keeps 228Hz", sr, 228, dryMix, 228.0);

        TuneSettings a432 = cmaj; a432.a4 = 432.0f;
        run ("A4=432 220Hz -> A3@432", sr, 220, a432, 216.0);

        TuneSettings hum = cmaj; hum.humanize = 1.0f;
        run ("Humanize 100% + vibrato -> A3", sr, 228, hum, 220.00, 30.0);

        TuneSettings ebmaj; ebmaj.key = 3; ebmaj.scale = 0;
        run ("Eb metadata 228Hz -> A#3", sr, 228, ebmaj, 233.08);
        TuneSettings ebmin; ebmin.key = 3; ebmin.scale = 1;
        run ("Eb minor metadata 200Hz -> G#3", sr, 200, ebmin, 207.65);
        TuneSettings dor; dor.key = 2; dor.scale = 4;
        run ("Dorian metadata 228Hz -> A3", sr, 228, dor, 220.00);

        TuneSettings fmt = cmaj; fmt.formantSt = 4.0f;
        run ("Formant +4st keeps pitch A3", sr, 228, fmt, 220.0);
        TuneSettings mono = cmaj; mono.monitor = 1;
        run ("Monitor Original keeps 228Hz", sr, 228, mono, 228.0);
        TuneSettings gain = cmaj; gain.inGainDb = -12.0f; gain.outGainDb = 6.0f;
        run ("Gains + quiet input -> A3", sr, 228, gain, 220.00);
        {
            TuneSettings gainOnly; gainOnly.correction = false;
            gainOnly.inGainDb = 6.0f; gainOnly.outGainDb = -3.0f;
            TuneEngine e; e.prepare (sr, 2); e.setSettings (gainOnly);
            auto input = makeVoice (sr, 220.0, 1.0, 0.0);
            auto left = input, right = input;
            for (size_t off = 0; off < left.size(); off += 512)
            {
                const int n = (int) std::min<size_t> (512, left.size() - off);
                float* channels[2] = { left.data() + off, right.data() + off };
                e.process (channels, 2, n);
            }
            const size_t latency = (size_t) e.getLatencySamples();
            const size_t begin = latency + (size_t) (sr * 0.2);
            const size_t end = left.size();
            double inPower = 0.0, outPower = 0.0;
            for (size_t i = begin; i < end; ++i)
            {
                const double a = input[i - latency], b = left[i];
                inPower += a * a; outPower += b * b;
            }
            const double levelRatio = std::sqrt (outPower / inPower);
            const double expectedRatio = std::pow (10.0, 3.0 / 20.0);
            const bool levelsOk = std::abs (levelRatio - expectedRatio) < 0.025;
            if (! levelsOk) ++failures;
            std::printf ("[%s] Input/Output gain level ratio %.3f (expected %.3f)\n",
                         levelsOk ? "PASS" : "FAIL", levelRatio, expectedRatio);
        }
        TuneSettings tenor = cmaj; tenor.range = 2;
        run ("Range Tenor 228Hz -> A3", sr, 228, tenor, 220.00);

        TuneSettings flex = cmaj; flex.flexTune = 1.0f;
        run ("Flex 100% small deviation 222Hz passes", sr, 222, flex, 222.0); // protected expressive zone
        run ("Flex 100% C major 230Hz -> A3", sr, 230.0, flex, 220.00); // out-of-scale note remains corrected
        TuneSettings noFlex = cmaj; noFlex.flexTune = 0.0f;
        run ("Flex OFF corrects small deviation 222Hz -> A3", sr, 222, noFlex, 220.0);
    }

    // continuity: 30 ms gap inside a phrase must not cut the voice after it
    {
        const double sr = 48000;
        TuneEngine e; TuneSettings cm; e.prepare (sr, 2); e.setSettings (cm);
        auto L = makeVoice (sr, 228, 1.5, 0);
        for (size_t i = (size_t) (sr * 0.70); i < (size_t) (sr * 0.73); ++i) L[i] = 0.0f;
        auto R = L; auto in = L;
        for (size_t off = 0; off < L.size(); off += 256)
        {
            const int n = (int) std::min<size_t> (256, L.size() - off);
            float* ch[2] = { L.data() + off, R.data() + off };
            e.process (ch, 2, n);
        }
        const size_t lat = (size_t) e.getLatencySamples();
        auto rms = [] (const std::vector<float>& v, size_t a, size_t b) { double s = 0; for (size_t i = a; i < b; ++i) s += v[i] * v[i]; return std::sqrt (s / (b - a)); };
        double worst = 1e9;
        for (size_t t = (size_t) (sr * 0.74); t < (size_t) (sr * 1.2); t += (size_t) (sr * 0.01))
            worst = std::min (worst, rms (L, t + lat, t + lat + (size_t) (sr * 0.01)) / rms (in, t, t + (size_t) (sr * 0.01)));
        const bool ok = worst > 0.6;
        if (! ok) ++failures;
        std::printf ("[%s] Continuity after 30ms gap: min level ratio %.2f\n", ok ? "PASS" : "FAIL", worst);
    }

    // key detection: sing A, C#, E (A major triad) -> A major
    std::array<float, 12> h {}; h[9] = 3; h[1] = 2; h[4] = 2; h[11] = 1; h[2] = 1;
    int key = -1, scale = -1;
    TuneEngine::estimateKey (h, key, scale);
    const bool keyOk = key == 9 && scale == 1;
    if (! keyOk) ++failures;
    {
        std::array<float, 12> eb {}; // Eb major melody material
        eb[3] = 4; eb[5] = 2; eb[7] = 3; eb[8] = 1.5f; eb[10] = 3.5f; eb[0] = 1.5f; eb[2] = 1;
        const auto r = TuneEngine::estimateKey (eb);
        const bool ok1 = r.key == 3 && r.scale == 1 && r.reliable;
        std::array<float, 12> little {}; little[9] = 0.6f; little[4] = 0.3f;
        const auto r2 = TuneEngine::estimateKey (little);
        const bool ok2 = ! r2.reliable;
        if (! ok1) ++failures;
        if (! ok2) ++failures;
        std::printf ("[%s] Auto Key Eb major -> key=%d scale=%d conf=%.2f\n", ok1 ? "PASS" : "FAIL", r.key, r.scale, r.confidence);
        std::printf ("[%s] Auto Key little data flagged low confidence (conf=%.2f)\n", ok2 ? "PASS" : "FAIL", r2.confidence);
    }
    std::printf ("[%s] Key detection A major triad -> key=%d scale=%d\n", keyOk ? "PASS" : "FAIL", key, scale);

    std::printf (failures == 0 ? "\nALL TESTS PASSED\n" : "\n%d TEST(S) FAILED\n", failures);
    return failures == 0 ? 0 : 1;
}
