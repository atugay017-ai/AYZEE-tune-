// Offline test for TuneEngine: synthetic "voice" -> measure output pitch
#include "../Source/TuneEngine.h"
#include <cstdio>
#include <random>
#include <string>

using namespace ayz;

static std::vector<float> makeVoice (double sr, int len, std::vector<double>& truthHz,
                                     double (*pitchFn) (double))
{
    std::vector<float> out ((size_t) len);
    truthHz.resize ((size_t) len);
    double phase = 0.0;
    // two simple formant resonators (biquad bandpass) at 700 / 1200 Hz
    struct BP { double b0, a1, a2, z1 = 0, z2 = 0; double proc (double x) { double y = b0 * x - a1 * z1 - a2 * z2; z2 = z1; z1 = y; return y; } };
    auto mk = [&] (double f, double bw) { double r = std::exp (-kPi * bw / sr); BP b; b.b0 = 1 - r; b.a1 = -2 * r * std::cos (2 * kPi * f / sr); b.a2 = r * r; return b; };
    BP f1 = mk (700, 110), f2 = mk (1200, 120);
    std::mt19937 rng (1);
    std::normal_distribution<double> nd (0, 0.002);
    for (int i = 0; i < len; ++i)
    {
        double t = i / sr;
        double hz = pitchFn (t);
        truthHz[(size_t) i] = hz;
        phase += hz / sr;
        phase -= std::floor (phase);
        double src = 0;
        for (int h = 1; h * hz < sr * 0.45 && h < 40; ++h)
            src += std::sin (2 * kPi * h * phase) / h;
        double y = f1.proc (src) * 0.5 + f2.proc (src) * 0.4 + 0.05 * src + nd (rng);
        out[(size_t) i] = (float) (0.3 * y);
    }
    // normalise
    float mx = 0; for (auto v : out) mx = std::max (mx, std::abs (v));
    for (auto& v : out) v *= 0.5f / mx;
    return out;
}

static double midiOf (double hz) { return 69 + 12 * std::log2 (hz / 440); }

static void measure (const char* name, const std::vector<float>& sig, double sr, int latency,
                     const std::vector<double>& truth, double (*expectFn) (double), double tolCents)
{
    PitchDetector pd; pd.prepare (sr, 60, 1200);
    int N = pd.frameSize();
    int fails = 0, count = 0;
    double sumErr = 0;
    for (int s = (int) (sr * 0.3); s + N < (int) sig.size(); s += 1024)
    {
        double conf; double hz = pd.detect (&sig[(size_t) s], 0.001, conf);
        double tInput = (s + N / 2 - latency) / sr;
        if (tInput < 0.3) continue;
        double exp = expectFn (tInput);
        if (exp <= 0) continue;
        ++count;
        double err = hz > 0 ? 100 * (midiOf (hz) - midiOf (exp)) : 9999;
        sumErr += std::abs (err);
        if (std::abs (err) > tolCents) ++fails;
    }
    (void) truth;
    std::printf ("%-28s frames=%3d  meanErr=%6.1f cents  outOfTol=%d (%.1f%%)\n", name, count, sumErr / count, fails, 100.0 * fails / count);
}

// --- scenarios ---
static double offKey (double) { return 225.0; }                    // A3 + 39 cents
static double expectA3 (double) { return 220.0; }
static double vib (double t) { return 207.0 * std::pow (2.0, 0.35 / 12 * std::sin (2 * kPi * 5.5 * t)); } // around G#3/A3
static double slide (double t) { return 196.0 * std::pow (2.0, (t / 3.0) * 5.0 / 12.0); } // G3 -> C4 over 3s
static double expectSlideCMaj (double t)
{
    double m = midiOf (slide (t));
    // nearest C-major note
    int best = 0; double bd = 99;
    for (int k = 50; k < 70; ++k) { int pc = k % 12; if ((0xAB5 >> pc) & 1) { double d = std::abs (m - k); if (d < bd) { bd = d; best = k; } } }
    if (bd > 0.38) return -1; // near boundary: skip (hysteresis zone)
    return 440 * std::pow (2.0, (best - 69) / 12.0);
}
static double same (double t) { return vib (t); }

int main()
{
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        std::printf ("\n=== Samplerate %.0f ===\n", sr);
        int len = (int) (sr * 3.0);
        std::vector<double> truth;

        { // 1) off-key note, hard tune, C major -> must land on A3
            auto v = makeVoice (sr, len, truth, offKey);
            TuneEngine e; e.prepare (sr, 1);
            TuneParams p; p.noteMask = 0xAB5; p.retuneMs = 0; e.setParams (p);
            std::vector<float> buf = v; float* ch[1] = { buf.data() };
            for (int i = 0; i < len; i += 512) { float* c[1] = { buf.data() + i }; e.process (c, 1, std::min (512, len - i)); }
            (void) ch;
            measure ("offkey->A3 hard", buf, sr, e.getLatency(), truth, expectA3, 8);
        }
        { // 2) vibrato, hard tune -> flat on nearest
            auto v = makeVoice (sr, len, truth, vib);
            TuneEngine e; e.prepare (sr, 1);
            TuneParams p; p.noteMask = 0xFFF; p.retuneMs = 0; e.setParams (p);
            std::vector<float> buf = v;
            for (int i = 0; i < len; i += 256) { float* c[1] = { buf.data() + i }; e.process (c, 1, std::min (256, len - i)); }
            measure ("vibrato flattened (chrom)", buf, sr, e.getLatency(), truth,
                     [] (double t) { double m = midiOf (vib (t)); double r = std::round (m); return std::abs (m - r) > 0.38 ? -1.0 : 440 * std::pow (2.0, (r - 69) / 12); }, 12);
        }
        { // 3) slide, C major, hard -> staircase
            auto v = makeVoice (sr, len, truth, slide);
            TuneEngine e; e.prepare (sr, 2);
            TuneParams p; p.noteMask = 0xAB5; p.retuneMs = 0; e.setParams (p);
            std::vector<float> L = v, R = v;
            for (int i = 0; i < len; i += 333) { float* c[2] = { L.data() + i, R.data() + i }; e.process (c, 2, std::min (333, len - i)); }
            measure ("slide staircase (stereo L)", L, sr, e.getLatency(), truth, expectSlideCMaj, 15);
        }
        { // 4) amount 0 -> transparent: compare to delayed input
            auto v = makeVoice (sr, len, truth, vib);
            TuneEngine e; e.prepare (sr, 1);
            TuneParams p; p.amount = 0; e.setParams (p);
            std::vector<float> buf = v;
            for (int i = 0; i < len; i += 512) { float* c[1] = { buf.data() + i }; e.process (c, 1, std::min (512, len - i)); }
            measure ("amount=0 pitch untouched", buf, sr, e.getLatency(), truth, same, 10);
            double es = 0, en = 0; int L = e.getLatency();
            for (int i = (int) sr; i < len; ++i) { double d = buf[(size_t) i] - v[(size_t) (i - L)]; es += v[(size_t) (i - L)] * v[(size_t) (i - L)]; en += d * d; }
            std::printf ("%-28s SNR vs delayed input = %.1f dB, latency=%d smp (%.1f ms)\n", "amount=0 transparency", 10 * std::log10 (es / en), L, 1000.0 * L / sr);
        }
        { auto v = makeVoice (sr, len, truth, vib); measure ("BASELINE: raw input vs truth", v, sr, 0, truth, same, 10); }
        { // 5) transpose +12 -> octave up
            auto v = makeVoice (sr, len, truth, offKey);
            TuneEngine e; e.prepare (sr, 1);
            TuneParams p; p.amount = 0; p.transpose = 7; e.setParams (p);
            std::vector<float> buf = v;
            for (int i = 0; i < len; i += 512) { float* c[1] = { buf.data() + i }; e.process (c, 1, std::min (512, len - i)); }
            measure ("transpose +7", buf, sr, e.getLatency(), truth, [] (double) { return 225.0 * std::pow (2.0, 7 / 12.0); }, 10);
        }
        { // 6) formant shift must not change pitch
            auto v = makeVoice (sr, len, truth, offKey);
            TuneEngine e; e.prepare (sr, 1);
            TuneParams p; p.noteMask = 0xAB5; p.formant = 4; e.setParams (p);
            std::vector<float> buf = v;
            for (int i = 0; i < len; i += 512) { float* c[1] = { buf.data() + i }; e.process (c, 1, std::min (512, len - i)); }
            measure ("formant +4, pitch stays A3", buf, sr, e.getLatency(), truth, expectA3, 10);
            float mx = 0; for (auto x : buf) mx = std::max (mx, std::abs (x));
            std::printf ("%-28s peak=%.3f\n", "formant level check", mx);
        }
    }
    return 0;
}
