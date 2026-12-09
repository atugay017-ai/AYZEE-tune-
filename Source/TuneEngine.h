// AYZEE Tune - DSP engine (no JUCE dependency, unit-testable)
// Pitch detection: FFT-accelerated YIN
// Pitch shifting:  pitch-synchronous overlap-add (PSOLA) -> formant-preserving
#pragma once

#include <vector>
#include <cmath>
#include <complex>
#include <atomic>
#include <algorithm>
#include <cstdint>
#include <array>

namespace ayz
{
static constexpr double kPi = 3.14159265358979323846;

//==============================================================================
// Minimal radix-2 complex FFT
class FFT
{
public:
    void prepare (int size)
    {
        n = size;
        tw.resize ((size_t) n / 2);
        for (int i = 0; i < n / 2; ++i)
            tw[(size_t) i] = std::polar (1.0, -2.0 * kPi * i / n);
        rev.resize ((size_t) n);
        int bits = 0;
        while ((1 << bits) < n) ++bits;
        for (int i = 0; i < n; ++i)
        {
            int r = 0;
            for (int b = 0; b < bits; ++b)
                if (i & (1 << b)) r |= 1 << (bits - 1 - b);
            rev[(size_t) i] = r;
        }
    }

    void transform (std::complex<double>* d, bool inverse) const
    {
        for (int i = 0; i < n; ++i)
            if (i < rev[(size_t) i]) std::swap (d[i], d[rev[(size_t) i]]);

        for (int len = 2; len <= n; len <<= 1)
        {
            const int half = len / 2, step = n / len;
            for (int i = 0; i < n; i += len)
                for (int j = 0; j < half; ++j)
                {
                    auto w = tw[(size_t) (j * step)];
                    if (inverse) w = std::conj (w);
                    auto u = d[i + j];
                    auto v = d[i + j + half] * w;
                    d[i + j] = u + v;
                    d[i + j + half] = u - v;
                }
        }
    }

    int size() const { return n; }

private:
    int n = 0;
    std::vector<std::complex<double>> tw;
    std::vector<int> rev;
};

//==============================================================================
// YIN pitch detector (difference function computed via FFT)
class PitchDetector
{
public:
    void prepare (double sampleRate, double minHz, double maxHz)
    {
        sr = sampleRate;
        tauMax = (int) std::ceil (sr / minHz) + 2;
        tauMin = std::max (2, (int) std::floor (sr / maxHz));
        W = (int) (sr * 0.025);                // 25 ms integration window
        N = W + tauMax;
        int m = 1;
        while (m < N) m <<= 1;
        fft.prepare (m);
        A.assign ((size_t) m, {});
        B.assign ((size_t) m, {});
        cs.assign ((size_t) N + 1, 0.0);
        d.assign ((size_t) tauMax + 1, 0.0);
    }

    int frameSize() const { return N; }

    // frame: N samples (oldest first). returns Hz or 0 if unvoiced.
    double detect (const float* frame, double gateLinear, double& confidence)
    {
        confidence = 0.0;
        const int M = fft.size();

        cs[0] = 0.0;
        for (int i = 0; i < N; ++i)
            cs[(size_t) i + 1] = cs[(size_t) i] + (double) frame[i] * frame[i];

        const double rms = std::sqrt (cs[(size_t) N] / N);
        if (rms < gateLinear)
            return 0.0;

        for (int i = 0; i < M; ++i)
        {
            A[(size_t) i] = (i < W) ? std::complex<double> (frame[i], 0.0) : 0.0;
            B[(size_t) i] = (i < N) ? std::complex<double> (frame[i], 0.0) : 0.0;
        }
        fft.transform (A.data(), false);
        fft.transform (B.data(), false);
        for (int i = 0; i < M; ++i)
            A[(size_t) i] = std::conj (A[(size_t) i]) * B[(size_t) i];
        fft.transform (A.data(), true);

        const double e0 = cs[(size_t) W];
        d[0] = 1.0;
        double running = 0.0;
        for (int tau = 1; tau <= tauMax; ++tau)
        {
            const double r  = A[(size_t) tau].real() / M;
            const double et = cs[(size_t) (tau + W)] - cs[(size_t) tau];
            const double diff = std::max (0.0, e0 + et - 2.0 * r);
            running += diff;
            d[(size_t) tau] = running > 0.0 ? diff * tau / running : 1.0;
        }

        // absolute threshold search
        int best = -1;
        for (int tau = tauMin; tau < tauMax; ++tau)
        {
            if (d[(size_t) tau] < threshold)
            {
                while (tau + 1 < tauMax && d[(size_t) tau + 1] < d[(size_t) tau])
                    ++tau;
                best = tau;
                break;
            }
        }

        if (best < 0)
        {
            // fall back to global minimum if reasonably periodic
            double mn = 1e9;
            for (int tau = tauMin; tau < tauMax; ++tau)
                if (d[(size_t) tau] < mn) { mn = d[(size_t) tau]; best = tau; }
            if (mn > 0.3)
                return 0.0;
        }

        // parabolic interpolation
        double t = best;
        if (best > 1 && best < tauMax)
        {
            const double a = d[(size_t) best - 1], b = d[(size_t) best], c = d[(size_t) best + 1];
            const double den = a - 2.0 * b + c;
            if (std::abs (den) > 1e-12)
                t = best + 0.5 * (a - c) / den;
        }

        confidence = std::clamp (1.0 - d[(size_t) best], 0.0, 1.0);
        return sr / t;
    }

    double threshold = 0.15;

private:
    double sr = 44100.0;
    int tauMin = 2, tauMax = 100, W = 512, N = 1024;
    FFT fft;
    std::vector<std::complex<double>> A, B;
    std::vector<double> cs, d;
};

//==============================================================================
struct TuneParams
{
    int      key        = 0;      // 0 = C
    uint16_t noteMask   = 0xFFF;  // bit i = pitch class i allowed (absolute, C=bit0)
    float    retuneMs   = 0.0f;   // 0 = instant hard tune
    float    amount     = 1.0f;   // 0..1 correction strength
    float    transpose  = 0.0f;   // semitones
    float    formant    = 0.0f;   // semitones (timbre shift)
    float    mix        = 1.0f;   // 0..1 wet
    float    humanize   = 0.0f;   // 0..1 lets sustained-note drift through
    bool     midiMode   = false;  // MIDI notes define the target scale
};

//==============================================================================
class TuneEngine
{
public:
    static constexpr double kMinHz = 70.0;
    static constexpr double kMaxHz = 1100.0;

    void prepare (double sampleRate, int maxChannels)
    {
        sr = sampleRate;
        numCh = std::max (1, maxChannels);

        detector.prepare (sr, kMinHz, kMaxHz);
        frameN = detector.frameSize();

        tMax      = sr / kMinHz;
        tUnvoiced = sr / 200.0;
        latency   = (int) std::ceil (tMax * 2.0) + 16;
        hop       = std::max (64, (int) std::round (sr * 0.004));

        int need = (int) (latency * 4 + tMax * 8 + frameN * 2);
        size = 1;
        while (size < need) size <<= 1;
        mask = size - 1;

        inRing.assign ((size_t) numCh, std::vector<float> ((size_t) size, 0.0f));
        outRing.assign ((size_t) numCh, std::vector<float> ((size_t) size, 0.0f));
        monoRing.assign ((size_t) size, 0.0f);
        frame.assign ((size_t) frameN, 0.0f);

        reset();
    }

    void reset()
    {
        for (auto& r : inRing)  std::fill (r.begin(), r.end(), 0.0f);
        for (auto& r : outRing) std::fill (r.begin(), r.end(), 0.0f);
        std::fill (monoRing.begin(), monoRing.end(), 0.0f);
        n = 0;
        hopCounter = 0;
        nextSynth = 0.0;
        lastMark = -(double) latency;
        period = 0.0;
        ratio = 1.0;
        corr = 0.0;
        prevMidi = -1.0;
        targetNote = -1;
        histCount = 0;
        voicedFrames = 0;
        frames.fill (Frame {});
        frameWrite = 0;
        uiInHz.store (0.0f);
        uiOutHz.store (0.0f);
        uiTarget.store (-1);
        uiCents.store (0.0f);
    }

    int getLatency() const { return latency; }

    void setParams (const TuneParams& p) { params = p; }

    // pitch classes of currently held MIDI notes (bit mask, 0 = none)
    void setMidiMask (uint16_t m) { midiMask = m; }

    void process (float* const* io, int channels, int numSamples)
    {
        channels = std::min (channels, numCh);
        if (channels <= 0 || numSamples <= 0)
            return;
        const double fRatio = std::pow (2.0, params.formant / 12.0);
        const float mix = std::clamp (params.mix, 0.0f, 1.0f);

        for (int i = 0; i < numSamples; ++i)
        {
            const int64_t idx = n & mask;
            float mono = 0.0f;
            for (int c = 0; c < channels; ++c)
            {
                inRing[(size_t) c][(size_t) idx] = io[c][i];
                mono += io[c][i];
            }
            monoRing[(size_t) idx] = mono / (float) channels;

            if (++hopCounter >= hop)
            {
                hopCounter = 0;
                analyse();
            }

            // --- schedule PSOLA grains --------------------------------------
            for (int guard = 0; guard < 64; ++guard)
            {
                // use the pitch analysis whose frame is centred on the input we read
                const auto& fr = lookup (nextSynth - latency);
                const bool voiced = fr.period > 0.0;
                const double tIn  = voiced ? fr.period : tUnvoiced;
                const double r    = voiced ? fr.ratio : 1.0;
                const double gOut = tIn / fRatio;
                if (nextSynth - gOut > (double) n)
                    break;

                const double target = nextSynth - latency;
                if (std::abs (target - lastMark) > 4.0 * tIn)
                    lastMark = target;
                while (target - lastMark > 0.5 * tIn)
                    lastMark += tIn;

                double a = lastMark;
                while (a + tIn > (double) n)
                    a -= tIn;

                const double gain = fRatio / std::sqrt (r);
                addGrain (channels, a, tIn, nextSynth, gOut, fRatio, gain);
                nextSynth += tIn / r;
            }

            // --- output ------------------------------------------------------
            const int64_t dryIdx = (n - latency) & mask;
            for (int c = 0; c < channels; ++c)
            {
                auto& o = outRing[(size_t) c][(size_t) idx];
                const float wet = o;
                o = 0.0f;
                const float dry = inRing[(size_t) c][(size_t) dryIdx];
                io[c][i] = dry + mix * (wet - dry);
            }
            ++n;
        }
    }

    // UI feedback (read from message thread)
    std::atomic<float> uiInHz { 0.0f }, uiOutHz { 0.0f }, uiCents { 0.0f };
    std::atomic<int>   uiTarget { -1 };

private:
    void addGrain (int channels, double a, double tIn, double s, double gOut, double f, double gain)
    {
        int64_t k0 = (int64_t) std::ceil (s - gOut);
        const int64_t k1 = (int64_t) std::floor (s + gOut);
        if (k0 < n) k0 = n; // never write into already-emitted samples

        for (int64_t k = k0; k <= k1; ++k)
        {
            const double u = ((double) k - s) / gOut;
            const double w = 0.5 * (1.0 + std::cos (kPi * u)) * gain;
            const double p = a + ((double) k - s) * f;
            const double pf = std::floor (p);
            const float frac = (float) (p - pf);
            const int64_t i0 = ((int64_t) pf) & mask;
            const int64_t i1 = (i0 + 1) & mask;
            const int64_t ko = k & mask;
            (void) tIn;
            for (int c = 0; c < channels; ++c)
            {
                const auto& in = inRing[(size_t) c];
                const float x = in[(size_t) i0] + frac * (in[(size_t) i1] - in[(size_t) i0]);
                outRing[(size_t) c][(size_t) ko] += (float) (w * x);
            }
        }
    }

    struct Frame { double centre = -1e18, period = 0.0, ratio = 1.0; };
    static constexpr int kHist = 128;
    std::array<Frame, kHist> frames {};
    int frameWrite = 0;

    void pushFrame()
    {
        auto& f = frames[(size_t) frameWrite];
        f.centre = (double) n - frameN * 0.5;
        f.period = period;
        f.ratio  = ratio;
        frameWrite = (frameWrite + 1) % kHist;
    }

    const Frame& lookup (double time) const
    {
        int best = (frameWrite + kHist - 1) % kHist;
        double bestD = std::abs (frames[(size_t) best].centre - time);
        for (int k = 2; k <= kHist; ++k)
        {
            const int i = (frameWrite + kHist - k) % kHist;
            const double dd = std::abs (frames[(size_t) i].centre - time);
            if (dd < bestD) { bestD = dd; best = i; }
            else if (frames[(size_t) i].centre < time) break; // moving further away
        }
        return frames[(size_t) best];
    }

    uint16_t activeMask() const
    {
        if (params.midiMode && midiMask != 0)
            return midiMask;
        return params.noteMask;
    }

    void analyse()
    {
        // copy newest frameN mono samples
        const int64_t start = n - frameN + 1;
        for (int j = 0; j < frameN; ++j)
            frame[(size_t) j] = monoRing[(size_t) ((start + j) & mask)];

        double conf = 0.0;
        double hz = detector.detect (frame.data(), 0.0018 /* about -55 dBFS */, conf);

        const double hopSec = hop / sr;

        if (hz <= 0.0)
        {
            voicedFrames = 0;
            histCount = 0;
            period = 0.0;
            ratio = 1.0;
            targetNote = -1;
            uiInHz.store (0.0f);
            uiOutHz.store (0.0f);
            uiTarget.store (-1);
            uiCents.store (0.0f);
            pushFrame();
            return;
        }

        double midi = 69.0 + 12.0 * std::log2 (hz / 440.0);

        // median of 3 against octave glitches
        hist[(size_t) (histCount % 3)] = midi;
        ++histCount;
        if (histCount >= 3)
        {
            auto h = hist;
            std::sort (h.begin(), h.end());
            midi = h[1];
        }
        hz = 440.0 * std::pow (2.0, (midi - 69.0) / 12.0);

        // --- choose target note -------------------------------------------
        const uint16_t m = activeMask();
        double desired = 0.0;
        if (m != 0)
        {
            const int base = (int) std::floor (midi);
            int best = -1;
            double bestDist = 1e9;
            for (int k = base - 12; k <= base + 12; ++k)
            {
                const int pc = ((k % 12) + 12) % 12;
                if ((m >> pc) & 1)
                {
                    const double dist = std::abs (midi - k);
                    if (dist < bestDist) { bestDist = dist; best = k; }
                }
            }

            // hysteresis: keep current target unless clearly closer to another note
            if (targetNote >= 0 && best != targetNote)
            {
                const int pc = ((targetNote % 12) + 12) % 12;
                if (((m >> pc) & 1) && std::abs (midi - targetNote) < bestDist + 0.12)
                    best = targetNote;
            }
            targetNote = best;
            desired = targetNote - midi;
        }
        else
        {
            targetNote = -1;
        }

        // --- retune speed ---------------------------------------------------
        double tauSec = params.retuneMs / 1000.0;

        // humanize: on steady notes, slow the correction down
        if (params.humanize > 0.0f && prevMidi > 0.0 && std::abs (midi - prevMidi) < 0.05)
            tauSec += params.humanize * 0.25;

        const double alpha = tauSec <= 0.0005 ? 1.0 : 1.0 - std::exp (-hopSec / tauSec);

        if (voicedFrames == 0)
            corr = desired;  // snap at note onset
        else
            corr += (desired - corr) * alpha;

        ++voicedFrames;
        prevMidi = midi;

        const double shift = params.amount * corr + params.transpose;
        ratio = std::pow (2.0, shift / 12.0);
        period = sr / hz;

        uiInHz.store ((float) hz);
        uiOutHz.store ((float) (hz * ratio));
        uiTarget.store (targetNote);
        uiCents.store ((float) ((midi - (targetNote >= 0 ? targetNote : std::round (midi))) * 100.0));
        pushFrame();
    }

    TuneParams params;
    uint16_t midiMask = 0;

    double sr = 44100.0;
    int numCh = 2;
    PitchDetector detector;
    int frameN = 1024;
    std::vector<float> frame;

    std::vector<std::vector<float>> inRing, outRing;
    std::vector<float> monoRing;
    int size = 0;
    int64_t mask = 0;

    int64_t n = 0;
    int hop = 256, hopCounter = 0;
    int latency = 1024;
    double tMax = 600.0, tUnvoiced = 240.0;

    double nextSynth = 0.0, lastMark = 0.0;
    double period = 0.0, ratio = 1.0, corr = 0.0, prevMidi = -1.0;
    int targetNote = -1;
    std::array<double, 3> hist {};
    int histCount = 0;
    int voicedFrames = 0;
};

} // namespace ayz
