#pragma once
#include <juce_dsp/juce_dsp.h>
#include "DSP.h"

namespace rip
{
//==============================================================================
// Delay-line pitch shifter: two taps sweep through a short window and crossfade.
// Cheap, no added latency to report, and well suited to bends and dives.
struct PitchShifter
{
    std::vector<float> buf;
    int mask = 0, w = 0;
    float phase = 0.0f, win = 2000.0f;

    void prepare (double sr)
    {
        const int size = juce::nextPowerOfTwo ((int) (sr * 0.12) + 16);
        buf.assign ((size_t) size, 0.0f);
        mask = size - 1;
        win = (float) (sr * 0.045);
        w = 0;
        phase = 0.0f;
    }

    inline float read (float delay) const noexcept
    {
        const float rp = (float) w - delay - 1.0f;
        const int r0 = (int) std::floor (rp);
        const float fr = rp - (float) r0;
        const float a = buf[(size_t) (r0 & mask)], b = buf[(size_t) ((r0 + 1) & mask)];
        return a + fr * (b - a);
    }

    inline float process (float x, float ratio) noexcept
    {
        buf[(size_t) w] = x;
        phase += (1.0f - ratio) / win;
        phase -= std::floor (phase);
        float p2 = phase + 0.5f;
        p2 -= std::floor (p2);
        const float g1 = 0.5f - 0.5f * std::cos (kTwoPi * phase);
        const float y = read (phase * win) * g1 + read (p2 * win) * (1.0f - g1);
        w = (w + 1) & mask;
        return y;
    }
};

//==============================================================================
// One STFT (2048 / 75% overlap) shared by three spectral processors:
//   SMEAR    spectral attack / decay, phase blur, core shift and FREEZE
//   FREAKY   a filter whose shape is the harmonic series of a wavetable or WAV
//   SUPPRESS per-bin resonance suppression, with optional sidechain ducking
// Latency is exactly N samples while any of them is on.
//==============================================================================
class SpectralEngine
{
public:
    static constexpr int order = 11, N = 1 << order, hop = N / 4, bins = N / 2 + 1;
    static constexpr int tableSize = 256, numShapes = 8, uiPoints = 96;
    enum Shape { Saw = 0, Square, Organ, Vowel, Bell, Comb, Noise, User };

    struct Settings
    {
        bool smearOn = false, freeze = false;
        float smear = 0.0f, attack = 0.0f, blur = 0.0f, core = 1.0f;
        bool freakOn = false;
        int shape = 0;
        float freakDepth = 0.8f, freakShift = 1.0f, noiseRate = 0.3f;
        bool supOn = false;
        float supDepth = 0.5f, supSharp = 0.5f, supSpeed = 0.5f, sidechain = 0.0f;
    };

    SpectralEngine()
    {
        for (int i = 0; i < N; ++i)
            window[(size_t) i] = 0.5f - 0.5f * std::cos (kTwoPi * (float) i / (float) N);

        // built-in filter shapes, indexed by harmonic number
        for (auto& t : tables) t.fill (0.0f);
        auto gaussian = [] (float h, float centre, float width) { const float d = (h - centre) / width; return std::exp (-0.5f * d * d); };
        for (int h = 1; h < tableSize; ++h)
        {
            const float fh = (float) h;
            tables[Saw][(size_t) h] = std::pow (1.0f / fh, 0.6f);
            tables[Square][(size_t) h] = (h % 2 == 1) ? std::pow (1.0f / fh, 0.5f) : 0.0f;
            tables[Organ][(size_t) h] = (h == 1 || h == 2 || h == 3 || h == 4 || h == 6 || h == 8 || h == 12 || h == 16) ? 1.0f : 0.04f;
            tables[Vowel][(size_t) h] = 0.05f + gaussian (fh, 9.0f, 2.2f) + 0.8f * gaussian (fh, 15.0f, 2.5f) + 0.6f * gaussian (fh, 33.0f, 4.0f);
            tables[Bell][(size_t) h] = 0.03f + gaussian (fh, 1.0f, 0.4f) + gaussian (fh, 2.76f, 0.4f) + gaussian (fh, 5.4f, 0.5f)
                                       + gaussian (fh, 8.9f, 0.6f) + gaussian (fh, 13.3f, 0.7f) + gaussian (fh, 18.6f, 0.8f);
            tables[Comb][(size_t) h] = (h % 3 == 0) ? 1.0f : 0.06f;
            tables[Noise][(size_t) h] = 1.0f;
            tables[User][(size_t) h] = 1.0f;
        }
        noiseTarget = tables[Noise];
        for (auto& a : uiShape) a.store (1.0f);
        for (auto& a : uiCut) a.store (0.0f);
        for (auto& a : uiSpec) a.store (0.0f);
    }

    void prepare (double sampleRate)
    {
        sr = (float) sampleRate;
        reset();
    }

    void reset()
    {
        for (int c = 0; c < 2; ++c)
        {
            in[c].fill (0.0f); outAcc[c].fill (0.0f);
            smearMag[c].fill (0.0f); supRed[c].fill (0.0f);
        }
        scIn.fill (0.0f);
        scMag.fill (0.0f);
        pos = hopCount = 0;
    }

    // message thread: harmonic magnitudes (index = harmonic number) taken from a loaded WAV
    void setUserTable (const std::vector<float>& harmonics)
    {
        std::array<float, tableSize> t {};
        float peak = 1.0e-9f;
        for (int h = 1; h < tableSize && h < (int) harmonics.size(); ++h) peak = juce::jmax (peak, harmonics[(size_t) h]);
        for (int h = 1; h < tableSize; ++h)
            t[(size_t) h] = h < (int) harmonics.size() ? std::pow (harmonics[(size_t) h] / peak, 0.6f) : 0.0f;
        const juce::SpinLock::ScopedLockType lock (userLock);
        pendingUser = t;
        userPending = true;
    }

    // In-place. sc is an optional mono sidechain (may be nullptr).
    void process (float* const* ch, int numCh, const float* sc, int n, const Settings& s)
    {
        for (int i = 0; i < n; ++i)
        {
            for (int c = 0; c < numCh; ++c)
            {
                in[c][(size_t) pos] = ch[c][i];
                ch[c][i] = outAcc[c][(size_t) pos];
                outAcc[c][(size_t) pos] = 0.0f;
            }
            scIn[(size_t) pos] = sc != nullptr ? sc[i] : 0.0f;
            pos = (pos + 1) & (N - 1);
            if (++hopCount >= hop)
            {
                hopCount = 0;
                frame (numCh, sc != nullptr, s);
            }
        }
    }

    // read by the editor
    std::array<std::atomic<float>, uiPoints> uiShape, uiCut, uiSpec;

private:
    float rnd() noexcept
    {
        seed = seed * 1664525u + 1013904223u;
        return (float) (seed >> 8) * (1.0f / 16777216.0f);
    }

    void buildShape (const Settings& s)
    {
        if (userPending)
        {
            const juce::SpinLock::ScopedTryLockType lock (userLock);
            if (lock.isLocked()) { tables[User] = pendingUser; userPending = false; }
        }

        if (s.shape == Noise)
        {
            // noise mode: the shape keeps re-rolling and gliding to the new one
            const int holdFrames = 1 + (int) ((1.0f - s.noiseRate) * 40.0f);
            if (++noiseCounter >= holdFrames)
            {
                noiseCounter = 0;
                for (int h = 1; h < tableSize; ++h) { const float r = rnd(); noiseTarget[(size_t) h] = r * r; }
            }
            const float glide = 0.08f + 0.5f * s.noiseRate;
            for (int h = 1; h < tableSize; ++h)
                tables[Noise][(size_t) h] += glide * (noiseTarget[(size_t) h] - tables[Noise][(size_t) h]);
        }

        const auto& tab = tables[(size_t) juce::jlimit (0, numShapes - 1, s.shape)];
        const float f0 = juce::jlimit (15.0f, 4000.0f, 40.0f * s.freakShift);
        const float binHz = sr / (float) N;
        double sumSq = 0.0;
        for (int k = 0; k < bins; ++k)
        {
            const float hp = juce::jlimit (1.0f, (float) tableSize - 1.001f, (float) k * binHz / f0);
            const int i = (int) hp;
            const float g = tab[(size_t) i] + (hp - (float) i) * (tab[(size_t) i + 1] - tab[(size_t) i]);
            shapeGain[(size_t) k] = g;
            sumSq += (double) g * g;
        }
        // keep roughly the same loudness whatever the shape
        const float makeup = juce::jlimit (1.0f, 4.0f, 1.0f / (float) std::sqrt (sumSq / (double) bins + 1.0e-9));
        for (int k = 0; k < bins; ++k)
            shapeGain[(size_t) k] = 1.0f + s.freakDepth * (shapeGain[(size_t) k] * makeup - 1.0f);
    }

    void frame (int numCh, bool hasSidechain, const Settings& s)
    {
        if (s.freakOn) buildShape (s);

        if (s.supOn && s.sidechain > 0.0f && hasSidechain)
        {
            for (int j = 0; j < N; ++j) work[(size_t) j] = scIn[(size_t) ((pos + j) & (N - 1))] * window[(size_t) j];
            std::fill (work.begin() + N, work.end(), 0.0f);
            fft.performRealOnlyForwardTransform (work.data());
            for (int k = 0; k < bins; ++k)
                scMag[(size_t) k] = std::sqrt (work[(size_t) (2 * k)] * work[(size_t) (2 * k)] + work[(size_t) (2 * k + 1)] * work[(size_t) (2 * k + 1)]) / ((float) N * 0.25f);
        }
        else
        {
            scMag.fill (0.0f);
        }

        const float hopSec = (float) hop / sr;
        const float attCoef = s.attack <= 0.001f ? 1.0f : 1.0f - std::exp (-hopSec / (s.attack * s.attack * 1.5f));
        const float decCoef = s.smear <= 0.001f ? 1.0f : 1.0f - std::exp (-hopSec / (s.smear * s.smear * 6.0f));
        const float supAtt = 1.0f - std::exp (-hopSec / (0.005f + (1.0f - s.supSpeed) * 0.06f));
        const float supRel = 1.0f - std::exp (-hopSec / (0.03f + (1.0f - s.supSpeed) * 0.5f));
        const float thresholdDb = 1.0f + (1.0f - s.supSharp) * 7.0f;

        for (int c = 0; c < numCh; ++c)
        {
            for (int j = 0; j < N; ++j) work[(size_t) j] = in[c][(size_t) ((pos + j) & (N - 1))] * window[(size_t) j];
            std::fill (work.begin() + N, work.end(), 0.0f);
            fft.performRealOnlyForwardTransform (work.data());

            for (int k = 0; k < bins; ++k)
            {
                re[(size_t) k] = work[(size_t) (2 * k)];
                im[(size_t) k] = work[(size_t) (2 * k + 1)];
            }

            // ---- SMEAR (Dione-style spectral resynthesis)
            if (s.smearOn)
            {
                if (std::abs (s.core - 1.0f) > 0.01f)
                {
                    // move the core: slide the whole spectrum up or down
                    tmpRe = re; tmpIm = im;
                    for (int k = 0; k < bins; ++k)
                    {
                        const int j = (int) ((float) k / s.core);
                        re[(size_t) k] = j < bins ? tmpRe[(size_t) j] : 0.0f;
                        im[(size_t) k] = j < bins ? tmpIm[(size_t) j] : 0.0f;
                    }
                }
                for (int k = 0; k < bins; ++k)
                {
                    const float m = std::sqrt (re[(size_t) k] * re[(size_t) k] + im[(size_t) k] * im[(size_t) k]);
                    auto& held = smearMag[c][(size_t) k];
                    if (! s.freeze) held += (m > held ? attCoef : decCoef) * (m - held);

                    if (s.freeze)
                    {
                        // frozen: keep the captured magnitudes alive with fresh random phases
                        const float th = kTwoPi * rnd();
                        re[(size_t) k] = held * std::cos (th);
                        im[(size_t) k] = held * std::sin (th);
                    }
                    else
                    {
                        const float sc = held / (m + 1.0e-12f);
                        float r = re[(size_t) k] * sc, q = im[(size_t) k] * sc;
                        if (s.blur > 0.001f)
                        {
                            const float th = s.blur * kPi * (rnd() * 2.0f - 1.0f);
                            const float cs = std::cos (th), sn = std::sin (th);
                            const float r2 = r * cs - q * sn;
                            q = r * sn + q * cs;
                            r = r2;
                        }
                        re[(size_t) k] = r;
                        im[(size_t) k] = q;
                    }
                }
            }

            // ---- FREAKY (wavetable-harmonics filter shape)
            if (s.freakOn)
                for (int k = 0; k < bins; ++k)
                {
                    re[(size_t) k] *= shapeGain[(size_t) k];
                    im[(size_t) k] *= shapeGain[(size_t) k];
                }

            // ---- SUPPRESS (Florah-style resonance suppression + sidechain ducking)
            if (s.supOn)
            {
                prefix[0] = 0.0f;
                for (int k = 0; k < bins; ++k)
                {
                    mag[(size_t) k] = std::sqrt (re[(size_t) k] * re[(size_t) k] + im[(size_t) k] * im[(size_t) k]);
                    prefix[(size_t) k + 1] = prefix[(size_t) k] + mag[(size_t) k];
                }
                for (int k = 1; k < bins; ++k)
                {
                    // compare each bin with the average of its neighbourhood (about a third of an octave)
                    const int half = juce::jmax (3, k / 5);
                    const int lo = juce::jmax (1, k - half), hi = juce::jmin (bins - 1, k + half);
                    const float envAvg = (prefix[(size_t) hi + 1] - prefix[(size_t) lo]) / (float) (hi - lo + 1);
                    const float overDb = 20.0f * std::log10 ((mag[(size_t) k] + 1.0e-9f) / (envAvg + 1.0e-9f)) - thresholdDb;
                    float target = overDb > 0.0f ? -juce::jmin (24.0f, overDb * s.supDepth * 2.0f) : 0.0f;
                    if (s.sidechain > 0.0f)
                    {
                        const float scDb = 20.0f * std::log10 (scMag[(size_t) k] + 1.0e-6f);
                        target -= s.sidechain * 30.0f * juce::jlimit (0.0f, 1.0f, (scDb + 54.0f) / 48.0f);
                    }
                    auto& red = supRed[c][(size_t) k];
                    red += (target < red ? supAtt : supRel) * (target - red);
                    const float g = std::pow (10.0f, red * 0.05f);
                    re[(size_t) k] *= g;
                    im[(size_t) k] *= g;
                }
            }
            else
            {
                supRed[c].fill (0.0f);
            }

            // ---- feed the display (left channel)
            if (c == 0)
                for (int pt = 0; pt < uiPoints; ++pt)
                {
                    const float f = 30.0f * std::pow (16000.0f / 30.0f, (float) pt / (float) (uiPoints - 1));
                    const int k = juce::jlimit (1, bins - 1, (int) (f * (float) N / sr));
                    const float m = std::sqrt (re[(size_t) k] * re[(size_t) k] + im[(size_t) k] * im[(size_t) k]) / ((float) N * 0.25f);
                    const float db = 20.0f * std::log10 (m + 1.0e-7f) + 3.0f * std::log2 (f / 1000.0f);
                    uiSpec[(size_t) pt].store (juce::jlimit (0.0f, 1.0f, (db + 66.0f) / 69.0f));
                    uiShape[(size_t) pt].store (s.freakOn ? shapeGain[(size_t) k] : 1.0f);
                    uiCut[(size_t) pt].store (supRed[0][(size_t) k]);
                }

            // ---- back to audio, overlap-add
            for (int k = 0; k < bins; ++k)
            {
                work[(size_t) (2 * k)] = re[(size_t) k];
                work[(size_t) (2 * k + 1)] = im[(size_t) k];
            }
            for (int k = 1; k < N / 2; ++k)
            {
                work[(size_t) (2 * (N - k))] = re[(size_t) k];
                work[(size_t) (2 * (N - k) + 1)] = -im[(size_t) k];
            }
            fft.performRealOnlyInverseTransform (work.data());
            for (int j = 0; j < N; ++j)
                outAcc[c][(size_t) ((pos + j) & (N - 1))] += work[(size_t) j] * window[(size_t) j] * (1.0f / 1.5f);
        }
    }

    juce::dsp::FFT fft { order };
    float sr = 48000.0f;
    int pos = 0, hopCount = 0, noiseCounter = 0;
    juce::uint32 seed = 0x1234abcdu;

    std::array<float, N> window {};
    std::array<std::array<float, N>, 2> in {}, outAcc {};
    std::array<float, N> scIn {};
    std::array<float, 2 * N> work {};
    std::array<float, bins> re {}, im {}, tmpRe {}, tmpIm {}, mag {}, shapeGain {}, scMag {};
    std::array<float, bins + 1> prefix {};
    std::array<std::array<float, bins>, 2> smearMag {}, supRed {};

    std::array<std::array<float, tableSize>, numShapes> tables {};
    std::array<float, tableSize> noiseTarget {}, pendingUser {};
    juce::SpinLock userLock;
    bool userPending = false;
};

} // namespace rip
