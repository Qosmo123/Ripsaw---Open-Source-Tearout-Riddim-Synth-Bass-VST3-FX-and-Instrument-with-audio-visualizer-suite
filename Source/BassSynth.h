#pragma once
#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>
#include "DSP.h"
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>

namespace rip
{

//==============================================================================
struct SynthParams
{
    bool on = false;
    int playMode = 0;       // 0 Poly, 1 Mono, 2 Legato
    float glideMs = 25.0f;
    float pbRange = 12.0f;
    float level = 0.75f;
    float inBlend = 0.0f;   // 0 = Synth replaces input when ON, 1 = 50/50 blend with external input
    int fmOs = 0;           // 0 Off, 1 2x, 2 4x FM/warp oversampling
    float drift = 0.0f;     // 0..1 analog pitch & filter drift
    bool mpeOn = false;     // MPE per-channel bend / slide (CC74) / aftertouch
    int glideMode = 0;      // 0 Last Note, 1 Voice Lead (each new note slides from the nearest note of the last chord), 2 Rise, 3 Dive
    int engine = 0;         // voice character: 0 Clean, 1 Analog, 2 Digital, 3 Tube, 4 Fold, 5 Grit, 6 Crushed
    float engAmt = 0.5f;
    struct BandEnv { bool on = false; float loDec = 3.0f, loSus = 1.0f, miDec = 0.7f, miSus = 0.6f, hiDec = 0.18f, hiSus = 0.15f; } band;  // seconds / 0..1

    // OSC A & B
    struct Osc
    {
        bool on = true;
        int wave = 0;       // 0..11 & 13..24 built-in, 12 = User WAV
        float pos = 0.0f;   // 0..1 morph frame position
        int warpMode = 0;   // 0..12
        float warp = 0.0f;  // 0..1
        int oct = 0;        // -3..+3
        int semi = 0;       // -12..+12
        int uni = 1;        // 1..7
        float detune = 0.25f;
        float spread = 0.65f;
        float level = 0.75f;
        float phaseStart = 0.0f; // 0..1 initial phase offset
        float phaseRand = 0.0f;  // 0..1 random phase spread
        int uniMode = 0;         // 0 Classic, 1 Center-Heavy, 2 Oct/Fifth, 3 Chord
        int filtTarget = 0;      // 0 Auto, 1 Filt A, 2 Filt B, 3 Both, 4 Direct
    } oscA, oscB;

    // Sub & Noise
    bool subOn = true, subDirect = true;
    int subShape = 0;       // 0 Sine, 1 Tri, 2 Saw, 3 Heavy
    int subOct = -1;        // -2..0
    float subLvl = 0.70f;
    int subFiltTarget = 0;  // 0 Auto, 1 Filt A, 2 Filt B, 3 Both, 4 Direct

    bool nzOn = false, audioToFilt = false;
    int nzType = 0;         // 0 White, 1 Pink, 2 Metal Grit, 3 Air/Vinyl, 4 Pitch Buzz, 5 AudioIn, 6 User WAV
    float nzTone = 0.55f;
    float nzLvl = 0.25f;
    int nzFiltTarget = 0;   // 0 Auto, 1 Filt A, 2 Filt B, 3 Both, 4 Direct

    // Dual Filters
    bool filtOn = true;
    int filtRoute = 0;      // 0 Serial (A->B), 1 Parallel (A+B)
    struct Filter
    {
        int mode = 1;       // 0..12
        float cut = 2400.0f;
        float res = 0.28f;
        float drive = 0.20f;
        float key = 0.25f;
        float env = 0.45f;
        float mix = 1.0f;
    } fA, fB;

    // 3 ADSR Envelopes
    struct Env { float a = 0.008f, d = 0.35f, s = 0.75f, r = 0.18f, c = 0.0f; };
    Env env1, env2;
    struct PitchEnv { float a = 0.002f, d = 0.14f, s = 0.0f, r = 0.08f, amtSt = 0.0f; } env3;
};

//==============================================================================
// 24 Procedural Band-Limited Mipmapped Wavetables + User WAV Slot (index 12)
//==============================================================================
class WavetableBank
{
public:
    static constexpr int kUserIndex = 12;
    static constexpr int kTables = 25;   // 0..11 + 12 (User WAV) + 13..24
    static constexpr int kFrames = 16;
    static constexpr int kFftOrder = 11; // 2048 samples per frame
    static constexpr int kSamples = 1 << kFftOrder;
    static constexpr int kMipLevels = 9; // octave-spaced bandlimited mips

    static int pickBuiltInTable (juce::Random& r) noexcept
    {
        const int idx = r.nextInt (kTables - 1);
        return idx >= kUserIndex ? idx + 1 : idx;
    }

    static const juce::StringArray& tableNames()
    {
        static const juce::StringArray names {
            "Basic Shapes", "Monster Growl", "Metallic Riddim", "Acid Squelch",
            "Formant Yoi", "Neuro Reese", "FM Bell/Clang", "Tearout Stack",
            "Spectral Choir", "Hollow Pipe", "Sub Harmonics", "Harsh Digital", "User WAV",
            "Riddim Square", "Sub Crunch", "Laser Saw", "Screech FM",
            "Throat Talk", "Cyber Vowel", "Heavy Reese 2", "Pluck Bell",
            "Phase Distort", "Comb Metal", "Neuro Growl", "Acid Fold"
        };
        return names;
    }

    static const juce::StringArray& warpNames()
    {
        static const juce::StringArray names {
            "Off", "FM Other", "FM Audio", "Sync", "Bend +/-", "PWM", "Fold", "AM/Quant",
            "FM Sub", "Ring Mod", "Mirror", "Formant", "Asym Bend"
        };
        return names;
    }

    static const juce::StringArray& uniModeNames()
    {
        static const juce::StringArray names { "Classic", "Center-Heavy", "Oct / Fifth", "Chord Stack" };
        return names;
    }

    static const juce::StringArray& filtTargetNames()
    {
        static const juce::StringArray names { "Auto", "Filt A", "Filt B", "A + B", "Direct" };
        return names;
    }

    WavetableBank() { (void) sharedBuiltIn(); }

    float sample (int userSlot, int table, float pos01, float phase01) const noexcept
    {
        return sampleMip (userSlot, table, pos01, phase01, 110.0f, 48000.0f);
    }

    float sampleMip (int userSlot, int table, float pos01, float phase01, float freqHz, float sr) const noexcept
    {
        const float maxHarms = std::max (2.0f, (sr * 0.45f) / std::max (20.0f, freqHz));
        // mip 0 allows up to 1024 harmonics, mip m allows (1024 >> m) harmonics
        const float mipF = std::clamp (std::log2 (1024.0f / maxHarms), 0.0f, (float) (kMipLevels - 1));
        const int m0 = (int) mipF;
        const int m1 = std::min (kMipLevels - 1, m0 + 1);
        const float mf = mipF - (float) m0;

        const float* tbl0 = mipPtr (userSlot, table, m0);
        const float* tbl1 = mipPtr (userSlot, table, m1);

        const float ph = phase01 - std::floor (phase01);
        const float fPos = std::clamp (pos01, 0.0f, 1.0f) * (float) (kFrames - 1);
        const int f0 = std::min (kFrames - 1, (int) fPos);
        const int f1 = std::min (kFrames - 1, f0 + 1);
        const float ff = fPos - (float) f0;

        const float sPos = ph * (float) kSamples;
        const int s0 = (int) sPos & (kSamples - 1);
        const int s1 = (s0 + 1) & (kSamples - 1);
        const float sf = sPos - std::floor (sPos);

        auto readTbl = [&] (const float* tbl) noexcept
        {
            const float* d0 = tbl + f0 * kSamples;
            const float* d1 = tbl + f1 * kSamples;
            const float v0 = d0[s0] + sf * (d0[s1] - d0[s0]);
            const float v1 = d1[s0] + sf * (d1[s1] - d1[s0]);
            return v0 + ff * (v1 - v0);
        };
        const float a = readTbl (tbl0);
        if (m0 == m1 || mf < 0.001f) return a;
        return a + mf * (readTbl (tbl1) - a);
    }

    static float warpPhase (float phase01, int warpMode, float warpAmt) noexcept
    {
        const float p = phase01 - std::floor (phase01);
        switch (warpMode)
        {
            case 3: // Sync
            {
                const float r = 1.0f + warpAmt * 4.5f;
                const float sp = p * r;
                return sp - std::floor (sp);
            }
            case 4: // Bend +/-
            {
                const float k = std::exp2 ((warpAmt - 0.5f) * 3.0f);
                return std::pow (std::clamp (p, 1.0e-5f, 1.0f), k);
            }
            case 5: // PWM / Squeeze
            {
                const float duty = std::max (0.12f, 1.0f - warpAmt * 0.85f);
                return p < duty ? p / duty : 1.0f;
            }
            case 10: // Mirror / Flip
            {
                const float fold = 0.5f - 0.42f * warpAmt;
                return p < fold ? (p / std::max (0.05f, fold)) * 0.5f
                                : 1.0f - ((p - fold) / std::max (0.05f, 1.0f - fold)) * 0.5f;
            }
            case 11: // Formant-Shift (windowed phase compression)
            {
                const float mult = 1.0f + warpAmt * 5.0f;
                const float sp = p * mult;
                return sp - std::floor (sp);
            }
            case 12: // Asymmetric Bend
            {
                const float s = std::sin (kTwoPi * p);
                return std::clamp (p + warpAmt * 0.24f * s, 0.0f, 0.9999f);
            }
            default: return p;
        }
    }

    static void renderPreview (const WavetableBank* bank, int slot, int table, float pos01,
                               int warpMode, float warpAmt, std::array<float, 128>& out) noexcept
    {
        for (int i = 0; i < 128; ++i)
        {
            const float ph = (float) i / 128.0f;
            const float wp = warpPhase (ph, warpMode, warpAmt);
            float v = bank != nullptr ? bank->sampleMip (slot, table, pos01, wp, 110.0f, 48000.0f) : std::sin (kTwoPi * wp);
            if (warpMode == 1 || warpMode == 2 || warpMode == 8)
            {
                const float mod = std::sin (kTwoPi * ph * (warpMode == 8 ? 1.0f : 2.0f));
                const float fph = ph + warpAmt * 0.45f * mod;
                v = bank != nullptr ? bank->sampleMip (slot, table, pos01, fph, 110.0f, 48000.0f) : std::sin (kTwoPi * fph);
            }
            else if (warpMode == 6) // Wavefold
            {
                v = std::sin (v * (1.0f + warpAmt * 3.8f));
            }
            else if (warpMode == 7) // AM / Quant
            {
                const float step = std::max (2.0f, 16.0f - warpAmt * 13.0f);
                v = std::round (v * step) / step * (0.65f + 0.35f * std::sin (kTwoPi * ph * 2.0f));
            }
            else if (warpMode == 9) // Ring Mod
            {
                v *= (1.0f - warpAmt) + warpAmt * std::sin (kTwoPi * ph * 2.0f);
            }
            else if (warpMode == 11) // Formant Hann window
            {
                const float win = 0.5f - 0.5f * std::cos (kTwoPi * ph);
                v *= (1.0f - 0.65f * warpAmt) + 0.65f * warpAmt * win * 1.4f;
            }
            out[(size_t) i] = std::clamp (v, -1.2f, 1.2f);
        }
    }

    bool loadUserWav (const juce::File& file, int slot)
    {
        if (slot < 0 || slot > 2 || ! file.existsAsFile()) return false;
        juce::AudioFormatManager fm;
        fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (file));
        if (reader == nullptr || reader->lengthInSamples <= 0) return false;

        const int len = (int) juce::jmin<juce::int64> (reader->lengthInSamples, 48000 * 6);
        juce::AudioBuffer<float> buf (1, len);
        reader->read (&buf, 0, len, 0, true, false);
        const float* src = buf.getReadPointer (0);

        if (slot == 2)
        {
            std::vector<float> tmp ((size_t) len);
            float pk = 1.0e-5f;
            for (int i = 0; i < len; ++i) pk = std::max (pk, std::abs (src[i]));
            for (int i = 0; i < len; ++i) tmp[(size_t) i] = src[i] / pk;
            const juce::SpinLock::ScopedLockType lock (userLock);
            userNoise = std::move (tmp);
            return true;
        }

        std::vector<float> raw ((size_t) (kFrames * kSamples), 0.0f);
        const int win = std::max (64, std::min (len, kSamples));
        for (int f = 0; f < kFrames; ++f)
        {
            const int start = (len > win) ? (int) ((double) f / (double) std::max (1, kFrames - 1) * (double) (len - win)) : 0;
            float pk = 1.0e-5f;
            double mean = 0.0;
            for (int s = 0; s < kSamples; ++s)
            {
                const double pos = (double) start + (double) s / (double) kSamples * (double) std::min (win - 1, len - start - 1);
                const int idx = std::clamp ((int) pos, 0, len - 2);
                const float fr = (float) (pos - (double) idx);
                float v = src[idx] + fr * (src[idx + 1] - src[idx]);
                if (len > kSamples)
                    v *= 0.5f - 0.5f * std::cos (kTwoPi * (float) s / (float) kSamples);
                raw[(size_t) (f * kSamples + s)] = v;
                mean += v;
                pk = std::max (pk, std::abs (v));
            }
            const float dc = (float) (mean / (double) kSamples);
            for (int s = 0; s < kSamples; ++s)
                raw[(size_t) (f * kSamples + s)] = (raw[(size_t) (f * kSamples + s)] - dc) / pk;
        }

        // Spectral frame smoothing across adjacent frames for seamless morphing
        std::vector<float> smoothed ((size_t) (kFrames * kSamples), 0.0f);
        for (int f = 0; f < kFrames; ++f)
        {
            const int fPrev = std::max (0, f - 1);
            const int fNext = std::min (kFrames - 1, f + 1);
            for (int s = 0; s < kSamples; ++s)
                smoothed[(size_t) (f * kSamples + s)] = 0.20f * raw[(size_t) (fPrev * kSamples + s)]
                                                       + 0.60f * raw[(size_t) (f * kSamples + s)]
                                                       + 0.20f * raw[(size_t) (fNext * kSamples + s)];
        }

        auto mips = std::make_unique<MipTable>();
        buildMipTable (smoothed.data(), *mips);

        const juce::SpinLock::ScopedLockType lock (userLock);
        userMips[(size_t) slot] = std::move (mips);
        hasUser[(size_t) slot] = true;
        return true;
    }

    float readUserNoise (double phase01) const noexcept
    {
        const juce::SpinLock::ScopedTryLockType lock (userLock);
        if (! lock.isLocked() || userNoise.empty()) return 0.0f;
        const size_t n = userNoise.size();
        const double p = (phase01 - std::floor (phase01)) * (double) n;
        const size_t i0 = (size_t) p % n;
        const size_t i1 = (i0 + 1) % n;
        const float fr = (float) (p - std::floor (p));
        return userNoise[i0] + fr * (userNoise[i1] - userNoise[i0]);
    }

private:
    struct MipTable
    {
        MipTable()
        {
            for (auto& v : mips)
                v.assign ((size_t) (kFrames * kSamples), 0.0f);
        }
        std::array<std::vector<float>, kMipLevels> mips;
    };

    static void buildMipTable (const float* baseFrames, MipTable& out)
    {
        juce::dsp::FFT fft (kFftOrder);
        std::vector<float> spec ((size_t) (2 * kSamples), 0.0f);
        std::vector<float> work ((size_t) (2 * kSamples), 0.0f);

        for (int f = 0; f < kFrames; ++f)
        {
            const float* src = baseFrames + f * kSamples;
            std::copy (src, src + kSamples, spec.begin());
            std::fill (spec.begin() + kSamples, spec.end(), 0.0f);
            fft.performRealOnlyForwardTransform (spec.data());

            for (int m = 0; m < kMipLevels; ++m)
            {
                const int maxBin = std::max (2, (kSamples / 2) >> m);
                std::copy (spec.begin(), spec.end(), work.begin());
                work[0] = 0.0f; work[1] = 0.0f; // remove DC
                for (int b = maxBin; b <= kSamples / 2; ++b)
                {
                    work[(size_t) (2 * b)] = 0.0f;
                    work[(size_t) (2 * b + 1)] = 0.0f;
                }
                fft.performRealOnlyInverseTransform (work.data());
                float* dst = out.mips[(size_t) m].data() + f * kSamples;
                std::copy (work.begin(), work.begin() + kSamples, dst);
            }
        }
    }

    struct BuiltInBank
    {
        std::vector<MipTable> tables;

        BuiltInBank()
        {
            tables.resize ((size_t) kTables);
            std::vector<float> raw ((size_t) (kFrames * kSamples), 0.0f);
            for (int t = 0; t < kTables; ++t)
            {
                if (t == kUserIndex) continue;
                for (int f = 0; f < kFrames; ++f)
                {
                    const float m = (float) f / (float) (kFrames - 1);
                    float* dst = raw.data() + f * kSamples;
                    float pk = 1.0e-5f;
                    for (int s = 0; s < kSamples; ++s)
                    {
                        const float ph = (float) s / (float) kSamples;
                        const float w = kTwoPi * ph;
                        float v = 0.0f;
                        switch (t)
                        {
                            case 0: // Basic Shapes: Sine -> Tri -> Saw -> Pulse
                            {
                                const float si = std::sin (w);
                                const float tr = 1.0f - 4.0f * std::abs (ph - 0.5f);
                                const float sw = 2.0f * ph - 1.0f;
                                const float pw = ph < (0.5f - 0.35f * m) ? 1.0f : -1.0f;
                                const float u = m * 3.0f;
                                if (u < 1.0f)      v = si + u * (tr - si);
                                else if (u < 2.0f) v = tr + (u - 1.0f) * (sw - tr);
                                else               v = sw + (u - 2.0f) * (pw - sw);
                                break;
                            }
                            case 1: // Monster Growl
                            {
                                const float idx = 1.2f + 4.8f * m;
                                v = 0.65f * std::sin (w + idx * std::sin (2.0f * w) + 0.6f * m * std::sin (5.0f * w))
                                  + 0.35f * std::sin (2.0f * w + 1.5f * std::cos (3.0f * w));
                                break;
                            }
                            case 2: // Metallic Riddim
                            {
                                for (int h = 1; h <= 9; ++h)
                                {
                                    const float ratio = (float) h + (h > 2 ? 0.35f * m : 0.0f);
                                    v += std::sin (ratio * w + (float) h * m * 1.3f) / std::sqrt ((float) h);
                                }
                                v = std::tanh (v * (0.7f + 0.6f * m));
                                break;
                            }
                            case 3: // Acid Squelch
                            {
                                const float saw = 2.0f * ph - 1.0f;
                                const float resF = 3.0f + 13.0f * m;
                                v = std::tanh (saw * 1.4f + std::sin (w * resF) * std::exp (-3.2f * ph) * 1.1f);
                                break;
                            }
                            case 4: // Formant Yoi
                            {
                                const float fc1 = 2.0f + 4.0f * std::sin (m * kPi);
                                const float fc2 = 5.0f + 7.0f * m;
                                v = std::sin (w) * 0.55f + std::sin (w * std::round (fc1)) * 0.45f * std::cos (w * 0.5f)
                                  + std::sin (w * std::round (fc2)) * 0.35f * std::exp (-2.0f * ph);
                                break;
                            }
                            case 5: // Neuro Reese
                            {
                                for (int h = 1; h <= 16; ++h)
                                    v += std::sin ((float) h * w + m * std::sin ((float) h * 1.7f) * 2.4f) / (float) h;
                                v = std::tanh (v * (1.4f + m));
                                break;
                            }
                            case 6: // FM Bell/Clang
                            {
                                const float ind = 0.5f + 5.5f * m;
                                v = std::sin (w + ind * std::sin (3.0f * w) + 0.5f * ind * std::sin (7.0f * w));
                                break;
                            }
                            case 7: // Tearout Stack
                            {
                                const float rawV = (2.0f * ph - 1.0f) + 0.6f * std::sin (3.0f * w + m * 3.0f);
                                v = std::sin (rawV * (1.8f + 3.2f * m));
                                break;
                            }
                            case 8: // Spectral Choir
                            {
                                const float a1 = 1.0f + 3.0f * m;
                                for (int h = 1; h <= 14; ++h)
                                {
                                    const float e = std::exp (-0.18f * std::pow ((float) h - (3.0f + 5.0f * m), 2.0f));
                                    v += (e + 0.25f / (float) h) * std::sin ((float) h * w + 0.4f * a1 * (float) (h & 1));
                                }
                                break;
                            }
                            case 9: // Hollow Pipe
                            {
                                for (int h = 1; h <= 13; h += 2)
                                    v += std::sin ((float) h * w) / std::pow ((float) h, 1.3f - 0.6f * m);
                                v += 0.35f * m * std::sin (2.0f * w);
                                break;
                            }
                            case 10: // Sub Harmonics
                            {
                                v = std::sin (w) + 0.45f * m * std::sin (2.0f * w) + 0.28f * m * std::sin (3.0f * w)
                                  + 0.16f * m * m * std::sin (5.0f * w);
                                break;
                            }
                            case 11: // Harsh Digital
                            {
                                const float s2 = std::sin (w + 1.5f * std::sin (4.0f * w));
                                const float bits = std::max (2.0f, 12.0f - 9.0f * m);
                                v = std::round (s2 * bits) / bits;
                                break;
                            }
                            case 13: // Riddim Square (PWM + resonant sync buzz)
                            {
                                const float sq = ph < (0.48f - 0.34f * m) ? 1.0f : -1.0f;
                                v = std::tanh (sq * 1.1f + 0.6f * std::sin (w * (3.0f + 6.0f * m)) * (1.0f - ph));
                                break;
                            }
                            case 14: // Sub Crunch (fundamental + odd/even grit morph)
                            {
                                v = std::sin (w) + 0.55f * m * std::tanh (2.5f * std::sin (2.0f * w) + 1.5f * std::sin (3.0f * w));
                                break;
                            }
                            case 15: // Laser Saw (chirped saw harmonics)
                            {
                                const float warp = std::pow (std::clamp (ph, 1.0e-4f, 1.0f), 1.0f - 0.65f * m);
                                v = (2.0f * warp - 1.0f) * 0.7f + 0.4f * std::sin (kTwoPi * warp * (2.0f + 4.0f * m));
                                break;
                            }
                            case 16: // Screech FM
                            {
                                const float idx = 1.0f + 7.5f * m;
                                v = std::sin (w + idx * std::sin (4.0f * w + 1.2f * std::sin (w)));
                                break;
                            }
                            case 17: // Throat Talk (formant pulse train)
                            {
                                const float f1 = 2.5f + 2.5f * m;
                                const float f2 = 6.0f + 8.0f * std::sin (m * kPi);
                                v = (0.5f + 0.5f * std::cos (w)) * (std::sin (w * f1) + 0.65f * std::sin (w * f2));
                                break;
                            }
                            case 18: // Cyber Vowel (hard digital formant sweep)
                            {
                                const float car = std::sin (w * (4.0f + 10.0f * m));
                                const float win = std::exp (-3.5f * ph);
                                v = std::tanh (std::sin (w) * 0.8f + car * win * 1.2f);
                                break;
                            }
                            case 19: // Heavy Reese 2 (beating 5-harmonic phase stack)
                            {
                                for (int h = 1; h <= 12; ++h)
                                    v += std::sin ((float) h * w + m * 3.1f * std::cos ((float) h * 0.9f)) / std::pow ((float) h, 0.8f);
                                v = std::tanh (v * 1.3f);
                                break;
                            }
                            case 20: // Pluck Bell (bright Karplus-like harmonic decay profile)
                            {
                                for (int h = 1; h <= 16; ++h)
                                {
                                    const float damp = std::exp (-0.25f * (1.0f - m) * (float) h);
                                    v += damp * std::sin ((float) h * w * (1.0f + 0.02f * (float) h * m)) / std::sqrt ((float) h);
                                }
                                break;
                            }
                            case 21: // Phase Distort (CZ-style resonant cosine window)
                            {
                                const float pw = ph < 0.5f ? ph * (1.0f + 4.0f * m) : 1.0f - (ph - 0.5f) * 2.0f;
                                v = std::cos (kTwoPi * std::min (1.0f, pw)) * (1.0f - ph * 0.3f);
                                break;
                            }
                            case 22: // Comb Metal
                            {
                                for (int h = 1; h <= 18; ++h)
                                    v += (std::cos ((float) h * m * 2.2f)) * std::sin ((float) h * w) / std::sqrt ((float) h);
                                v = std::tanh (v * 0.75f);
                                break;
                            }
                            case 23: // Neuro Growl
                            {
                                const float fm = std::sin (2.0f * w + 3.2f * m * std::sin (w));
                                v = std::tanh (1.8f * std::sin (w + 2.4f * fm) + 0.5f * std::sin (3.0f * w));
                                break;
                            }
                            default: // 24: Acid Fold
                            {
                                const float saw = 2.0f * ph - 1.0f;
                                v = std::sin (saw * (1.5f + 5.0f * m) + 0.6f * std::sin (3.0f * w));
                                break;
                            }
                        }
                        dst[s] = v;
                        pk = std::max (pk, std::abs (v));
                    }
                    double mean = 0.0;
                    for (int s = 0; s < kSamples; ++s) mean += dst[s];
                    const float dc = (float) (mean / (double) kSamples);
                    for (int s = 0; s < kSamples; ++s) dst[s] = (dst[s] - dc) / pk;
                }
                buildMipTable (raw.data(), tables[(size_t) t]);
            }
        }
    };

    static const BuiltInBank& sharedBuiltIn()
    {
        static const BuiltInBank bank;
        return bank;
    }

    const float* mipPtr (int userSlot, int table, int mip) const noexcept
    {
        const int m = std::clamp (mip, 0, kMipLevels - 1);
        if (table == kUserIndex && (userSlot == 0 || userSlot == 1) && hasUser[(size_t) userSlot] && userMips[(size_t) userSlot] != nullptr)
            return userMips[(size_t) userSlot]->mips[(size_t) m].data();
        int idx = std::clamp (table, 0, kTables - 1);
        if (idx == kUserIndex) idx = 0;
        return sharedBuiltIn().tables[(size_t) idx].mips[(size_t) m].data();
    }

    std::array<std::unique_ptr<MipTable>, 2> userMips;
    std::array<bool, 2> hasUser { false, false };
    std::vector<float> userNoise;
    juce::SpinLock userLock;
};

//==============================================================================
struct AdsrEnv
{
    enum Stage { Idle = 0, Attack, Decay, Sustain, Release };
    Stage stage = Idle;
    float value = 0.0f;

    void noteOn (bool retrigger = false) noexcept
    {
        if (retrigger) value = 0.0f;
        stage = Attack;
    }
    void noteOff() noexcept { if (stage != Idle) stage = Release; }
    void reset() noexcept { stage = Idle; value = 0.0f; }

    inline float tick (float aSec, float dSec, float sus, float rSec, float curve, float sr) noexcept
    {
        auto rateFor = [sr] (float sec) { return 1.0f / std::max (1.0f, sec * sr); };
        const float shp = std::exp2 (-std::clamp (curve, -1.0f, 1.0f) * 1.5f);
        switch (stage)
        {
            case Attack:
            {
                value += rateFor (aSec) * (0.4f + 1.4f * (1.0f - value * 0.5f));
                if (value >= 1.0f) { value = 1.0f; stage = Decay; }
                return std::pow (std::clamp (value, 0.0f, 1.0f), shp);
            }
            case Decay:
            {
                const float k = 1.0f - std::exp (-4.5f * rateFor (dSec));
                value += k * (sus - value);
                if (std::abs (value - sus) < 1.0e-4f) { value = sus; stage = Sustain; }
                return std::clamp (value, 0.0f, 1.0f);
            }
            case Sustain:
                value += (1.0f - std::exp (-25.0f / sr)) * (sus - value);
                return std::clamp (value, 0.0f, 1.0f);
            case Release:
            {
                const float k = 1.0f - std::exp (-5.0f * rateFor (rSec));
                value -= k * value;
                if (value < 1.0e-4f) { value = 0.0f; stage = Idle; }
                return std::clamp (value, 0.0f, 1.0f);
            }
            default:
                value = 0.0f;
                return 0.0f;
        }
    }
};

//==============================================================================
// Per-Voice ZDF Multimode Filter (13 modes: LP12/LP24/BP/HP/Notch/Peak/Comb/Vowel/Acid24/Comb-/Phaser/Diffuser/Scream)
//==============================================================================
struct VoiceFilter
{
    std::array<SVF, 2> svf1, svf2;
    std::array<AcidLadder, 2> ladder;
    std::array<std::array<Allpass1, 6>, 2> apStages {};
    std::array<float, 2> phsFb {};
    std::array<std::array<float, 512>, 2> comb {};
    int combW = 0;

    static const juce::StringArray& modeNames()
    {
        static const juce::StringArray names {
            "LP 12", "LP 24", "BP 12", "HP 12", "Notch", "Peak", "Comb", "Vowel",
            "Acid 24", "Comb -", "Phaser", "Diffuser", "Scream"
        };
        return names;
    }

    void reset() noexcept
    {
        for (auto& s : svf1) s.reset();
        for (auto& s : svf2) s.reset();
        for (auto& l : ladder) l.reset();
        for (auto& ch : apStages) for (auto& a : ch) a.reset();
        phsFb = {};
        for (auto& c : comb) c.fill (0.0f);
        combW = 0;
    }

    void process (float& l, float& r, int mode, float fc, float res, float drive, float sr) noexcept
    {
        const float q = 0.6f + std::clamp (res, 0.0f, 0.99f) * 11.0f;
        const float drv = 1.0f + std::clamp (drive, 0.0f, 1.0f) * 3.5f;
        auto runDrive = [drv] (float x) { return drv > 1.01f ? std::tanh (x * drv) / std::tanh (drv) : x; };

        l = runDrive (l);
        r = runDrive (r);

        if (mode == 6 || mode == 9) // Tuned Comb (+ / -)
        {
            const float delaySamp = std::clamp (sr / std::max (fc, 45.0f), 2.0f, 500.0f);
            const int d0 = (int) delaySamp;
            const float fr = delaySamp - (float) d0;
            const int r0 = (combW - d0) & 511, r1 = (r0 - 1) & 511;
            const float fb = (mode == 9 ? -1.0f : 1.0f) * std::clamp (res * 0.92f, 0.0f, 0.92f);
            float* in[2] { &l, &r };
            for (int c = 0; c < 2; ++c)
            {
                const float tap = comb[(size_t) c][(size_t) r0] + fr * (comb[(size_t) c][(size_t) r1] - comb[(size_t) c][(size_t) r0]);
                const float y = *in[c] + fb * tap;
                comb[(size_t) c][(size_t) combW] = std::tanh (y * 0.85f);
                *in[c] = y;
            }
            combW = (combW + 1) & 511;
            return;
        }

        if (mode == 7) // Vowel Formant
        {
            const float vPos = std::clamp ((std::log2 (std::max (fc, 40.0f)) - std::log2 (40.0f)) / (std::log2 (16000.0f / 40.0f)), 0.0f, 1.0f);
            static constexpr float f1[5] { 730.0f, 530.0f, 270.0f, 570.0f, 300.0f };
            static constexpr float f2[5] { 1090.0f, 1840.0f, 2290.0f, 840.0f, 870.0f };
            const float pos = vPos * 4.0f;
            const int i = std::min (3, (int) pos);
            const float fr = pos - (float) i;
            const float fc1 = f1[i] + fr * (f1[i + 1] - f1[i]);
            const float fc2 = f2[i] + fr * (f2[i + 1] - f2[i]);
            for (int c = 0; c < 2; ++c)
            {
                svf1[(size_t) c].set (fc1, 3.0f + res * 7.0f, sr);
                svf2[(size_t) c].set (fc2, 3.5f + res * 8.0f, sr);
                const float x = (c == 0 ? l : r);
                float lp1, bp1, hp1, lp2, bp2, hp2;
                svf1[(size_t) c].tick (x, lp1, bp1, hp1);
                svf2[(size_t) c].tick (x, lp2, bp2, hp2);
                (c == 0 ? l : r) = 1.6f * (bp1 + 0.85f * bp2);
            }
            return;
        }

        if (mode == 8) // Acid 24
        {
            l = ladder[0].process (l, fc, res, sr);
            r = ladder[1].process (r, fc, res, sr);
            return;
        }

        if (mode == 10 || mode == 11) // Phaser / Diffuser (allpass bank)
        {
            const float spread = mode == 11 ? 0.14f : 0.0f;
            float* in[2] { &l, &r };
            for (int c = 0; c < 2; ++c)
            {
                const float f = std::clamp (fc * (c == 0 ? 1.0f + spread : 1.0f - spread), 30.0f, sr * 0.44f);
                const float t = std::tan (kPi * f / sr);
                const float a = (t - 1.0f) / (t + 1.0f);
                const int stages = mode == 10 ? 6 : 4;
                float y = *in[c] + (mode == 10 ? res * 0.78f : res * 0.45f) * phsFb[(size_t) c];
                for (int s = 0; s < stages; ++s) y = apStages[(size_t) c][(size_t) s].process (y, a);
                phsFb[(size_t) c] = std::tanh (y);
                *in[c] = mode == 10 ? 0.5f * (*in[c] + y) : y;
            }
            return;
        }

        if (mode == 12) // Scream (high-Q resonant BP + soft-clip feedback)
        {
            const float sq = 2.0f + std::clamp (res, 0.0f, 0.99f) * 16.0f;
            float* in[2] { &l, &r };
            for (int c = 0; c < 2; ++c)
            {
                svf1[(size_t) c].set (fc, sq, sr);
                float lp, bp, hp;
                svf1[(size_t) c].tick (*in[c] + std::tanh (phsFb[(size_t) c] * 1.4f) * res * 0.65f, lp, bp, hp);
                phsFb[(size_t) c] = bp;
                *in[c] = *in[c] * 0.35f + std::tanh (bp * (1.5f + res * 2.5f)) * 0.9f;
            }
            return;
        }

        const bool twoStage = (mode == 1);
        const float qStage = twoStage ? (0.707f + std::clamp (res, 0.0f, 0.98f) * 6.0f) : q;
        float* in[2] { &l, &r };
        for (int c = 0; c < 2; ++c)
        {
            svf1[(size_t) c].set (fc, qStage, sr);
            float lp, bp, hp;
            svf1[(size_t) c].tick (*in[c], lp, bp, hp);
            float y = lp;
            if (mode == 1)
            {
                svf2[(size_t) c].set (fc, qStage, sr);
                float lp2, bp2, hp2;
                svf2[(size_t) c].tick (lp, lp2, bp2, hp2);
                y = lp2;
            }
            else if (mode == 2) y = bp * (1.2f + 0.35f * q);
            else if (mode == 3) y = hp;
            else if (mode == 4) y = *in[c] - bp * q * 0.5f;
            else if (mode == 5) y = *in[c] + bp * (0.4f + res * 2.4f);
            *in[c] = y;
        }
    }

    static float singleMag (float freq, int mode, float fc, float res) noexcept
    {
        const float q = 0.6f + std::clamp (res, 0.0f, 0.99f) * 11.0f;
        switch (mode)
        {
            case 0:  return svfMagnitude (freq, fc, q, 0);
            case 1:  { const float m = svfMagnitude (freq, fc, 0.707f + res * 6.0f, 0); return m * m; }
            case 2:  return svfMagnitude (freq, fc, q, 1);
            case 3:  return svfMagnitude (freq, fc, q, 2);
            case 4:  return svfMagnitude (freq, fc, q, 3);
            case 5:  return 1.0f + res * 2.2f * svfMagnitude (freq, fc, q, 1);
            case 6:  return 0.8f + 0.6f * res * std::cos (kTwoPi * freq / std::max (fc, 45.0f));
            case 7:
            {
                const float vPos = std::clamp ((std::log2 (std::max (fc, 40.0f)) - std::log2 (40.0f)) / (std::log2 (16000.0f / 40.0f)), 0.0f, 1.0f);
                static constexpr float f1[5] { 730.0f, 530.0f, 270.0f, 570.0f, 300.0f };
                static constexpr float f2[5] { 1090.0f, 1840.0f, 2290.0f, 840.0f, 870.0f };
                const float pos = vPos * 4.0f;
                const int i = std::min (3, (int) pos);
                const float fr = pos - (float) i;
                return svfMagnitude (freq, f1[i] + fr * (f1[i + 1] - f1[i]), 3.5f + res * 7.0f, 1)
                     + 0.85f * svfMagnitude (freq, f2[i] + fr * (f2[i + 1] - f2[i]), 3.5f + res * 8.0f, 1);
            }
            case 8:  return wobbleMagnitude (freq, fc, 0.707f + res * 8.0f, 5);
            case 9:  return 0.8f - 0.6f * res * std::cos (kTwoPi * freq / std::max (fc, 45.0f));
            case 10: return 0.55f + 0.55f * std::cos (kPi * std::log2 (std::max (freq, 20.0f) / std::max (fc, 20.0f)) * 2.2f);
            case 11: return 1.0f;
            default: return wobbleMagnitude (freq, fc, 2.0f + res * 12.0f, 7);
        }
    }

    static float evalResponse (const SynthParams& sp, float freqHz) noexcept
    {
        const float mA = singleMag (freqHz, sp.fA.mode, sp.fA.cut, sp.fA.res);
        const float mB = singleMag (freqHz, sp.fB.mode, sp.fB.cut, sp.fB.res);
        if (sp.filtRoute == 0)
            return mA * (1.0f + sp.fB.mix * (mB - 1.0f));
        return (1.0f - sp.fB.mix * 0.5f) * mA + (sp.fB.mix * 0.7f) * mB;
    }
};

//==============================================================================
// 8-Voice Poly / Mono / Legato Wavetable & FM Bass Synth
//==============================================================================
class BassSynth
{
public:
    static constexpr int kMaxVoices = 8;
    static constexpr int kMaxUni = 7;

    std::atomic<float> uiEnv1 { 0.0f }, uiEnv2 { 0.0f }, uiEnv3 { 0.0f };
    std::atomic<int>   uiActiveVoices { 0 };
    std::atomic<float> uiLastVel { 0.0f }, uiLastKeyNorm { 0.0f }, uiModWheel { 0.0f }, uiAftertouch { 0.0f };

    WavetableBank bank;

    void prepare (double sampleRate)
    {
        sr = juce::jmax (8000.0, sampleRate);
        reset();
    }

    void reset() noexcept
    {
        for (auto& v : voices) v.reset();
        noteStack.clear();
        audNoteDown = false;
        pitchBend = 0.0f;
        modWheel = 0.0f;
        aftertouch = 0.0f;
        rngState = 0x9E3779B9u;
        lastMonoMidi = 45.0f;
        uiEnv1.store (0.0f); uiEnv2.store (0.0f); uiEnv3.store (0.0f);
        uiActiveVoices.store (0);
        uiModWheel.store (0.0f); uiAftertouch.store (0.0f);
    }

    void triggerAudition (int midiNote, bool down) noexcept
    {
        audReqNote.store (juce::jlimit (24, 96, midiNote));
        audReqState.store (down ? 1 : 0);
    }

    bool loadUserWav (const juce::File& file, int slot) { return bank.loadUserWav (file, slot); }

    void process (float* outL, float* outR, float* subDirectOut,
                  const float* extL, const float* extR, int n,
                  const SynthParams& sp, const juce::MidiBuffer& midi) noexcept
    {
        std::fill (outL, outL + n, 0.0f);
        std::fill (outR, outR + n, 0.0f);
        std::fill (subDirectOut, subDirectOut + n, 0.0f);

        // handle UI audition hold/press requests (supports sliding/re-clicking notes cleanly)
        const int req = audReqState.exchange (-1);
        if (req == 1)
        {
            const int nextNote = audReqNote.load();
            if (audNoteDown && audCurNote != nextNote)
                handleNoteOff (audCurNote, sp, 1);
            audNoteDown = true;
            audCurNote = nextNote;
            handleNoteOn (audCurNote, 0.90f, sp, 1);
        }
        else if (req == 0 && audNoteDown)
        {
            audNoteDown = false;
            handleNoteOff (audCurNote, sp, 1);
        }

        // gather block-local MIDI events (keeping order; sub-32 sample slice already small!)
        for (const auto meta : midi)
        {
            const auto msg = meta.getMessage();
            const int mCh = msg.getChannel();
            if (msg.isNoteOn())
                handleNoteOn (msg.getNoteNumber(), msg.getFloatVelocity(), sp, mCh);
            else if (msg.isNoteOff())
                handleNoteOff (msg.getNoteNumber(), sp, mCh);
            else if (msg.isPitchWheel())
            {
                const float pb = (float) (msg.getPitchWheelValue() - 8192) / 8192.0f;
                if (sp.mpeOn && mCh > 1)
                {
                    for (auto& v : voices)
                        if (v.e1.stage != AdsrEnv::Idle && v.midiChannel == mCh) v.voicePb = pb;
                }
                else pitchBend = pb;
            }
            else if (msg.isController())
            {
                const int cc = msg.getControllerNumber();
                const float val = (float) msg.getControllerValue() / 127.0f;
                if (cc == 1) modWheel = val;
                else if (sp.mpeOn && cc == 74)
                {
                    for (auto& v : voices)
                        if (v.e1.stage != AdsrEnv::Idle && v.midiChannel == mCh) v.voiceSlide = val;
                }
            }
            else if (msg.isChannelPressure())
            {
                const float at = (float) msg.getChannelPressureValue() / 127.0f;
                aftertouch = at;
                if (sp.mpeOn)
                {
                    for (auto& v : voices)
                        if (v.e1.stage != AdsrEnv::Idle && v.midiChannel == mCh) v.voicePress = at;
                }
            }
            else if (msg.isAftertouch())
            {
                const float at = (float) msg.getAfterTouchValue() / 127.0f;
                aftertouch = at;
                for (auto& v : voices)
                    if (v.e1.stage != AdsrEnv::Idle && v.note == msg.getNoteNumber()) v.voicePress = at;
            }
            else if (msg.isAllNotesOff() || msg.isAllSoundOff())
                for (auto& v : voices) v.noteOff();
        }

        const float fsr = (float) sr;
        const int osFactor = sp.fmOs == 2 ? 4 : (sp.fmOs == 1 ? 2 : 1);
        const float osSr = fsr * (float) osFactor;
        const float invOs = 1.0f / (float) osFactor;
        const float glideCoef = sp.glideMs <= 0.1f ? 1.0f : 1.0f - std::exp (-1.0f / (sp.glideMs * 0.001f * fsr));

        float maxE1 = 0.0f, maxE2 = 0.0f, maxE3 = 0.0f;
        int activeCnt = 0;

        for (auto& v : voices)
        {
            if (v.e1.stage == AdsrEnv::Idle)
            {
                if (sp.audioToFilt && extL != nullptr && &v == &voices[0] && sp.filtOn)
                {
                    // external audio can pass directly through Filter A/B even with zero held notes
                }
                else continue;
            }
            else
            {
                ++activeCnt;
            }

            const float noteGain = v.velGain;
            const int ua = juce::jlimit (1, kMaxUni, sp.oscA.uni);
            const int ub = juce::jlimit (1, kMaxUni, sp.oscB.uni);
            const float normA = sp.oscA.level / std::sqrt ((float) ua);
            const float normB = sp.oscB.level / std::sqrt ((float) ub);

            auto evalUnison = [] (const SynthParams::Osc& o, int u, int uCount, float& semiOff, float& weight) noexcept
            {
                const float span = uCount > 1 ? ((float) u / (float) (uCount - 1) * 2.0f - 1.0f) : 0.0f;
                weight = 1.0f;
                semiOff = span * o.detune * 0.5f;
                if (o.uniMode == 1) // Center-Heavy
                {
                    const float dist = std::abs (span);
                    weight = dist < 0.15f ? 1.35f : 0.80f;
                    semiOff = span * std::abs (span) * o.detune * 0.7f;
                }
                else if (o.uniMode == 2 && uCount > 1) // Oct / Fifth
                {
                    static constexpr float octFifth[7] { 0.0f, 12.0f, 7.0f, -12.0f, 7.0f, 12.0f, 0.0f };
                    semiOff = octFifth[u % 7] + span * o.detune * 0.35f;
                    weight = u == 0 ? 1.15f : 0.85f;
                }
                else if (o.uniMode == 3 && uCount > 1) // Chord Stack (min9/power)
                {
                    static constexpr float chordSt[7] { 0.0f, 7.0f, 12.0f, 3.0f, 10.0f, -12.0f, 14.0f };
                    semiOff = chordSt[u % 7] + span * o.detune * 0.28f;
                    weight = u == 0 ? 1.15f : 0.82f;
                }
            };

            for (int i = 0; i < n; ++i)
            {
                v.curMidi += glideCoef * (v.targetMidi - v.curMidi);
                if (sp.drift > 0.001f)
                {
                    v.driftPhase += 0.37f / fsr;
                    if (v.driftPhase >= 1.0f) v.driftPhase -= 1.0f;
                    v.driftVal = std::sin (kTwoPi * v.driftPhase + v.voiceSeed * 6.28f) * sp.drift;
                }
                else v.driftVal = 0.0f;

                const bool isVoiceActive = (v.e1.stage != AdsrEnv::Idle);
                const float e1 = isVoiceActive ? v.e1.tick (sp.env1.a, sp.env1.d, sp.env1.s, sp.env1.r, sp.env1.c, fsr) : 0.0f;
                const float e2 = isVoiceActive ? v.e2.tick (sp.env2.a, sp.env2.d, sp.env2.s, sp.env2.r, sp.env2.c, fsr) : 0.0f;
                const float e3 = isVoiceActive ? v.e3.tick (sp.env3.a, sp.env3.d, sp.env3.s, sp.env3.r, 0.0f, fsr) : 0.0f;
                if (i == n - 1)
                {
                    maxE1 = std::max (maxE1, e1);
                    maxE2 = std::max (maxE2, e2);
                    maxE3 = std::max (maxE3, e3);
                }

                const float activePbSt = (sp.mpeOn && v.midiChannel > 1 ? v.voicePb : pitchBend) * sp.pbRange;
                const float baseMidi = v.curMidi + activePbSt + e3 * sp.env3.amtSt + v.driftVal * 0.22f;
                const float freqA = 440.0f * std::exp2 ((baseMidi + (float) (sp.oscA.oct * 12 + sp.oscA.semi) - 69.0f) / 12.0f);
                const float freqB = 440.0f * std::exp2 ((baseMidi + (float) (sp.oscB.oct * 12 + sp.oscB.semi) - 69.0f) / 12.0f);
                const float freqS = 440.0f * std::exp2 ((baseMidi + (float) (sp.subOct * 12) - 69.0f) / 12.0f);
                const float extM = (extL != nullptr && extR != nullptr) ? 0.5f * (extL[i] + extR[i]) : (extL != nullptr ? extL[i] : 0.0f);

                // Oversampled oscillator + warp block (1x, 2x, or 4x)
                float aL = 0.0f, aR = 0.0f, bL = 0.0f, bR = 0.0f, subS = 0.0f;
                for (int os = 0; os < osFactor; ++os)
                {
                    float subSub = 0.0f;
                    if (sp.subOn && isVoiceActive)
                    {
                        v.phSub += std::clamp (freqS / osSr, 0.0f, 0.45f);
                        if (v.phSub >= 1.0f) v.phSub -= 1.0f;
                        const float wp = kTwoPi * v.phSub;
                        if (sp.subShape == 0)      subSub = std::sin (wp);
                        else if (sp.subShape == 1) subSub = 1.0f - 4.0f * std::abs (v.phSub - 0.5f);
                        else if (sp.subShape == 2) subSub = 2.0f * v.phSub - 1.0f;
                        else                       subSub = 0.78f * std::sin (wp) + 0.25f * std::sin (2.0f * wp) + 0.12f * std::sin (3.0f * wp);
                        subS += subSub * invOs;
                    }

                    const float monoB = sp.oscB.on ? bank.sampleMip (1, sp.oscB.wave, sp.oscB.pos, v.phB[0], freqB, osSr) : 0.0f;
                    const float monoA = sp.oscA.on ? bank.sampleMip (0, sp.oscA.wave, sp.oscA.pos, v.phA[0], freqA, osSr) : 0.0f;

                    auto synthOsc = [&] (const SynthParams::Osc& o, int slot, std::array<float, kMaxUni>& phs,
                                         float fHz, int uCount, float fmSrc, float normGain, float& lOut, float& rOut)
                    {
                        if (! o.on) return;
                        const float posEff = std::clamp (o.pos + (sp.mpeOn ? v.voiceSlide * 0.4f : 0.0f), 0.0f, 1.0f);
                        for (int u = 0; u < uCount; ++u)
                        {
                            float semiOff = 0.0f, wMul = 1.0f;
                            evalUnison (o, u, uCount, semiOff, wMul);
                            const float span = uCount > 1 ? ((float) u / (float) (uCount - 1) * 2.0f - 1.0f) : 0.0f;
                            const float dHz = fHz * std::exp2 (semiOff / 12.0f);
                            phs[(size_t) u] += std::clamp (dHz / osSr, 0.0f, 0.48f);
                            if (phs[(size_t) u] >= 1.0f) phs[(size_t) u] -= 1.0f;

                            float ph = phs[(size_t) u];
                            if (o.warpMode == 1)      ph += o.warp * 0.65f * fmSrc;
                            else if (o.warpMode == 2) ph += o.warp * 0.85f * extM;
                            else if (o.warpMode == 8) ph += o.warp * 0.65f * subSub;
                            else                      ph = WavetableBank::warpPhase (ph, o.warpMode, o.warp);

                            float s = bank.sampleMip (slot, o.wave, posEff, ph, dHz, osSr);
                            if (o.warpMode == 6) s = std::sin (s * (1.0f + o.warp * 4.2f));
                            else if (o.warpMode == 7)
                            {
                                const float steps = std::max (2.0f, 16.0f - o.warp * 13.0f);
                                s = std::round (s * steps) / steps * (0.65f + 0.35f * fmSrc);
                            }
                            else if (o.warpMode == 9)
                            {
                                s *= (1.0f - o.warp) + o.warp * fmSrc;
                            }
                            else if (o.warpMode == 11)
                            {
                                const float win = 0.5f - 0.5f * std::cos (kTwoPi * phs[(size_t) u]);
                                s *= (1.0f - 0.65f * o.warp) + 0.65f * o.warp * win * 1.4f;
                            }

                            const float pan = uCount > 1 ? 0.5f + 0.5f * span * o.spread : 0.5f;
                            lOut += s * (1.0f - pan * 0.5f) * normGain * wMul * invOs;
                            rOut += s * (0.5f + pan * 0.5f) * normGain * wMul * invOs;
                        }
                    };
                    synthOsc (sp.oscA, 0, v.phA, freqA, ua, monoB, normA, aL, aR);
                    synthOsc (sp.oscB, 1, v.phB, freqB, ub, monoA, normB, bL, bR);
                }
                subS *= sp.subLvl * e1 * noteGain;

                // Noise / Texture
                float nzL = 0.0f, nzR = 0.0f;
                if (sp.nzOn && isVoiceActive)
                {
                    rngState = rngState * 1664525u + 1013904223u;
                    const float w1 = (float) ((int32_t) rngState) / 2147483648.0f;
                    float ns = w1;
                    if (sp.nzType == 1) // Pink approx
                    {
                        v.pinkZ = v.pinkZ * 0.96f + w1 * 0.14f;
                        ns = v.pinkZ * 2.2f;
                    }
                    else if (sp.nzType == 2) // Metal grit
                    {
                        v.nzPh += std::clamp (freqA * 1.414f / fsr, 0.0f, 0.45f);
                        if (v.nzPh >= 1.0f) v.nzPh -= 1.0f;
                        ns = std::sin (kTwoPi * (float) v.nzPh * (3.0f + w1 * 2.5f));
                    }
                    else if (sp.nzType == 3) // Air / Vinyl crackle
                    {
                        ns = (std::abs (w1) > 0.94f ? w1 * 2.2f : w1 * 0.22f);
                    }
                    else if (sp.nzType == 4) // Pitch buzz
                    {
                        v.nzPh += std::clamp (freqA * 2.0f / fsr, 0.0f, 0.45f);
                        if (v.nzPh >= 1.0f) v.nzPh -= 1.0f;
                        ns = (v.nzPh < 0.15f ? 1.0f : -0.25f) + w1 * 0.2f;
                    }
                    else if (sp.nzType == 5) // External Audio-In
                    {
                        ns = extM;
                    }
                    else if (sp.nzType == 6) // User WAV loop
                    {
                        v.nzPh += (double) std::clamp (freqA / 220.0f, 0.1f, 8.0f) / fsr;
                        if (v.nzPh >= 1000.0) v.nzPh -= 1000.0;
                        ns = bank.readUserNoise (v.nzPh);
                    }
                    const float cutHz = 180.0f * std::exp2 (sp.nzTone * 6.4f);
                    v.nzSvf.set (cutHz, 0.85f, fsr);
                    float lp, bp, hp;
                    v.nzSvf.tick (ns, lp, bp, hp);
                    const float nf = sp.nzTone < 0.5f ? lp : (sp.nzTone > 0.7f ? hp : bp * 1.4f);
                    nzL = nzR = nf * sp.nzLvl;
                }

                // Route sources cleanly according to per-osc filtTarget (0=Auto, 1=A, 2=B, 3=Both, 4=Direct)
                const float gEnv = e1 * noteGain;
                float autoL = 0.0f, autoR = 0.0f;
                float toAL = 0.0f, toAR = 0.0f, toBL = 0.0f, toBR = 0.0f, dirL = 0.0f, dirR = 0.0f;
                auto routeSrc = [&] (float sl, float srS, int tgt) noexcept
                {
                    if      (tgt == 0) { autoL += sl; autoR += srS; }
                    else if (tgt == 1) { toAL  += sl; toAR  += srS; }
                    else if (tgt == 2) { toBL  += sl; toBR  += srS; }
                    else if (tgt == 3) { toAL  += sl * 0.7f; toAR += srS * 0.7f; toBL += sl * 0.7f; toBR += srS * 0.7f; }
                    else               { dirL  += sl; dirR  += srS; }
                };
                routeSrc (aL * gEnv, aR * gEnv, sp.oscA.filtTarget);
                routeSrc (bL * gEnv, bR * gEnv, sp.oscB.filtTarget);
                routeSrc (nzL * gEnv, nzR * gEnv, sp.nzFiltTarget);
                if (! sp.subDirect) routeSrc (subS, subS, sp.subFiltTarget);

                // Hybrid resynthesis: route external audio through per-voice dual filters A/B
                if (sp.audioToFilt && extL != nullptr && extR != nullptr && &v == &voices[0])
                {
                    autoL += extL[i];
                    autoR += extR[i];
                }

                float vl = autoL, vr = autoR;
                if (sp.filtOn)
                {
                    const float keyOff = (baseMidi - 60.0f) / 12.0f;
                    const float slideBoost = sp.mpeOn ? v.voiceSlide * 2.5f + v.voicePress * 1.5f : 0.0f;
                    const float cutA = std::clamp (sp.fA.cut * std::exp2 (e2 * sp.fA.env * 5.0f + keyOff * sp.fA.key + slideBoost + v.driftVal * 0.45f), 20.0f, 19500.0f);
                    const float cutB = std::clamp (sp.fB.cut * std::exp2 (e2 * sp.fB.env * 5.0f + keyOff * sp.fA.key + slideBoost - v.driftVal * 0.35f), 20.0f, 19500.0f);

                    if (sp.filtRoute == 0) // Serial A -> B (plus explicit A/B feeds)
                    {
                        float al = autoL + toAL, ar = autoR + toAR;
                        v.filtA.process (al, ar, sp.fA.mode, cutA, sp.fA.res, sp.fA.drive, fsr);
                        float bl = al + toBL, br = ar + toBR;
                        v.filtB.process (bl, br, sp.fB.mode, cutB, sp.fB.res, sp.fB.drive, fsr);
                        vl = al + sp.fB.mix * (bl - al) + (toBL * (1.0f - sp.fB.mix));
                        vr = ar + sp.fB.mix * (br - ar) + (toBR * (1.0f - sp.fB.mix));
                    }
                    else // Parallel A + B
                    {
                        float al = autoL + toAL, ar = autoR + toAR;
                        float bl = autoL + toBL, br = autoR + toBR;
                        v.filtA.process (al, ar, sp.fA.mode, cutA, sp.fA.res, sp.fA.drive, fsr);
                        v.filtB.process (bl, br, sp.fB.mode, cutB, sp.fB.res, sp.fB.drive, fsr);
                        const float bWt = (toBL != 0.0f || toBR != 0.0f) ? std::max (0.65f, sp.fB.mix) : sp.fB.mix;
                        vl = al * (1.0f - sp.fB.mix * 0.5f) + bl * bWt;
                        vr = ar * (1.0f - sp.fB.mix * 0.5f) + br * bWt;
                    }
                }
                else
                {
                    vl = autoL + toAL + toBL;
                    vr = autoR + toAR + toBR;
                }
                if (sp.band.on && isVoiceActive) applyBandEnv (v, sp.band, vl, vr, fsr);
                if (sp.engine > 0) applyEngine (v, sp.engine, sp.engAmt, vl, vr, fsr);
                v.bandT += 1.0f / fsr;

                vl += dirL;
                vr += dirR;

                outL[i] += vl * sp.level;
                outR[i] += vr * sp.level;
                if (sp.subDirect) subDirectOut[i] += subS * sp.level;
            }
        }

        uiEnv1.store (maxE1);
        uiEnv2.store (maxE2);
        uiEnv3.store (maxE3);
        uiActiveVoices.store (activeCnt);
        uiModWheel.store (modWheel);
        uiAftertouch.store (aftertouch);
    }

private:
    struct Voice
    {
        int note = -1, midiChannel = 1;
        float targetMidi = 45.0f, curMidi = 45.0f, velGain = 1.0f;
        float voicePb = 0.0f, voiceSlide = 0.0f, voicePress = 0.0f, voiceSeed = 0.0f;
        float driftPhase = 0.0f, driftVal = 0.0f;
        float bandT = 0.0f;                                   // seconds since note-on, for the 3-band amp envelope
        std::array<float, 4> bandLp {};                       // band split states: L low, R low, L mid, R mid
        std::array<float, 2> engLp {}, engDc {}, engDcIn {}, engHold {};
        int engCount = 0;
        uint32_t age = 0;
        std::array<float, kMaxUni> phA {}, phB {};
        float phSub = 0.0f, pinkZ = 0.0f;
        double nzPh = 0.0;
        AdsrEnv e1, e2, e3;
        VoiceFilter filtA, filtB;
        SVF nzSvf;

        void reset() noexcept
        {
            note = -1; midiChannel = 1; targetMidi = curMidi = 45.0f; velGain = 1.0f; age = 0;
            voicePb = voiceSlide = voicePress = driftPhase = driftVal = bandT = 0.0f;
            bandLp.fill (0.0f); engLp.fill (0.0f); engDc.fill (0.0f); engDcIn.fill (0.0f); engHold.fill (0.0f); engCount = 0;
            phA.fill (0.0f); phB.fill (0.0f); phSub = 0.0f; pinkZ = 0.0f; nzPh = 0.0;
            e1.reset(); e2.reset(); e3.reset();
            filtA.reset(); filtB.reset(); nzSvf.reset();
        }
        void noteOff() noexcept { e1.noteOff(); e2.noteOff(); e3.noteOff(); }
    };

    float nextRand01() noexcept
    {
        rngState = rngState * 1664525u + 1013904223u;
        return (float) (rngState >> 8) * (1.0f / 16777216.0f);
    }

    // 3-band amp envelope: low, mid and high each fade from full level to their own sustain
    // at their own speed (splits at 180 Hz and 1.8 kHz; the bands sum back to the input when flat)
    static void applyBandEnv (Voice& v, const SynthParams::BandEnv& b, float& l, float& r, float fsr) noexcept
    {
        const float cLo = 1.0f - std::exp (-kTwoPi * 180.0f / fsr);
        const float cMi = 1.0f - std::exp (-kTwoPi * 1800.0f / fsr);
        auto gain = [&] (float dec, float sus) { return sus + (1.0f - sus) * std::exp (-v.bandT / std::max (0.005f, dec)); };
        const float gL = gain (b.loDec, b.loSus), gM = gain (b.miDec, b.miSus), gH = gain (b.hiDec, b.hiSus);
        float* ch[2] { &l, &r };
        for (int c = 0; c < 2; ++c)
        {
            const float x = *ch[c];
            float& lo = v.bandLp[(size_t) c];
            float& lm = v.bandLp[(size_t) (c + 2)];
            lo += cLo * (x - lo);
            const float rest = x - lo;
            lm += cMi * (rest - lm);
            const float hi = rest - lm;
            *ch[c] = lo * gL + lm * gM + hi * gH;
        }
    }

    // Voice engines: a character stage on every voice, so chords keep their own grit
    static void applyEngine (Voice& v, int engine, float a, float& l, float& r, float fsr) noexcept
    {
        a = std::clamp (a, 0.0f, 1.0f);
        if (engine == 6)   // Crushed: per-voice sample-rate reduction
        {
            const int hold = 1 + (int) (a * a * 24.0f);
            if (v.engCount <= 0) { v.engHold[0] = l; v.engHold[1] = r; v.engCount = hold; }
            --v.engCount;
            l = v.engHold[0]; r = v.engHold[1];
            return;
        }
        float* ch[2] { &l, &r };
        for (int c = 0; c < 2; ++c)
        {
            const float x = *ch[c];
            float y = x;
            switch (engine)
            {
                case 1: // Analog: warm soft clip, gently darkened
                {
                    const float d = 1.0f + 3.0f * a;
                    y = std::tanh (x * d) / std::tanh (d);
                    const float cf = 1.0f - std::exp (-kTwoPi * (14000.0f - 9000.0f * a) / fsr);
                    v.engLp[(size_t) c] += cf * (y - v.engLp[(size_t) c]);
                    y = v.engLp[(size_t) c];
                    break;
                }
                case 2: // Digital: hard edge plus fewer bits
                {
                    const float d = 1.0f + 5.0f * a;
                    y = std::clamp (x * d, -1.0f, 1.0f);
                    const float steps = std::exp2 (12.0f - 8.5f * a);
                    y = std::round (y * steps) / steps;
                    break;
                }
                case 3: // Tube: uneven (2nd-harmonic) saturation
                {
                    const float d = 1.0f + 4.0f * a;
                    const float t = std::tanh (x * d);
                    y = std::tanh (t + 0.45f * a * t * t) * 0.9f;
                    break;
                }
                case 4: // Fold: sine wavefolder
                {
                    const float d = 1.0f + 6.0f * a;
                    y = std::sin (std::clamp (x * d, -8.0f, 8.0f) * 1.5707963f) * 0.85f;
                    break;
                }
                case 5: // Grit: blend in a rectified (octave-up) layer
                {
                    const float d = 1.0f + 3.0f * a;
                    const float t = std::tanh (x * d);
                    y = t * (1.0f - 0.55f * a) + (std::abs (t) - 0.5f) * 0.9f * a;
                    break;
                }
                default: break;
            }
            if (engine == 3 || engine == 5)   // DC blocker for the uneven engines
            {
                const float hp = y - v.engDcIn[(size_t) c] + 0.9975f * v.engDc[(size_t) c];
                v.engDcIn[(size_t) c] = y;
                v.engDc[(size_t) c] = hp;
                y = hp;
            }
            *ch[c] = y;
        }
    }

    // where a new note's glide starts
    float glideStart (int midiNote, const SynthParams& sp, const Voice* skip) const noexcept
    {
        switch (sp.glideMode)
        {
            case 1: // Voice Lead: nearest pitch among the most recently used voices (the last chord)
            {
                float best = lastMonoMidi, bestD = 1.0e9f;
                for (const auto& o : voices)
                {
                    if (&o == skip || o.age == 0 || o.age + (uint32_t) kMaxVoices < ageCounter) continue;
                    const float d = std::abs (o.curMidi - (float) midiNote);
                    if (d < bestD && d > 0.01f) { bestD = d; best = o.curMidi; }
                }
                return best;
            }
            case 2: return (float) midiNote - 12.0f;
            case 3: return (float) midiNote + 12.0f;
            default: return lastMonoMidi;
        }
    }

    void handleNoteOn (int midiNote, float velocity, const SynthParams& sp, int mCh = 1) noexcept
    {
        uiLastVel.store (std::clamp (velocity, 0.0f, 1.0f));
        uiLastKeyNorm.store (std::clamp ((float) (midiNote - 60) / 36.0f, -1.0f, 1.0f));
        const float vg = 0.35f + 0.65f * std::clamp (velocity, 0.0f, 1.0f);

        auto initOscPhases = [&] (Voice& v) noexcept
        {
            for (int u = 0; u < kMaxUni; ++u)
            {
                const float rA = sp.oscA.phaseStart + sp.oscA.phaseRand * nextRand01();
                const float rB = sp.oscB.phaseStart + sp.oscB.phaseRand * nextRand01();
                v.phA[(size_t) u] = rA - std::floor (rA);
                v.phB[(size_t) u] = rB - std::floor (rB);
            }
            v.phSub = 0.0f;
            v.voiceSeed = nextRand01();
        };

        if (sp.playMode != 0) // Mono or Legato
        {
            const bool alreadyHeld = ! noteStack.empty();
            noteStack.push_back ({ midiNote, vg });
            if (noteStack.size() > 16) noteStack.erase (noteStack.begin());

            auto& v = voices[0];
            v.note = midiNote;
            v.midiChannel = mCh;
            v.targetMidi = (float) midiNote;
            v.velGain = vg;
            if (! alreadyHeld || sp.playMode == 1)
            {
                if (! alreadyHeld)
                {
                    v.curMidi = sp.glideMs > 0.1f ? (sp.glideMode >= 2 ? glideStart (midiNote, sp, nullptr) : lastMonoMidi) : (float) midiNote;
                    v.bandT = 0.0f;
                    initOscPhases (v);
                }
                v.e1.noteOn (false); v.e2.noteOn (false); v.e3.noteOn (true);
            }
            lastMonoMidi = (float) midiNote;
            for (int i = 1; i < kMaxVoices; ++i) voices[(size_t) i].noteOff();
            return;
        }

        // Polyphonic (8 voices, steal oldest or idle)
        Voice* pick = nullptr;
        for (auto& v : voices)
            if (v.e1.stage == AdsrEnv::Idle) { pick = &v; break; }
        if (pick == nullptr)
        {
            pick = &voices[0];
            for (auto& v : voices) if (v.age < pick->age) pick = &v;
        }
        pick->note = midiNote;
        pick->midiChannel = mCh;
        pick->targetMidi = (float) midiNote;
        pick->curMidi = sp.glideMs > 0.5f ? glideStart (midiNote, sp, pick) : (float) midiNote;
        pick->bandT = 0.0f;
        pick->bandLp.fill (0.0f); pick->engLp.fill (0.0f); pick->engDc.fill (0.0f); pick->engDcIn.fill (0.0f); pick->engCount = 0;
        pick->velGain = vg;
        pick->voicePb = pick->voiceSlide = pick->voicePress = 0.0f;
        pick->age = ++ageCounter;
        initOscPhases (*pick);
        pick->filtA.reset(); pick->filtB.reset();
        pick->e1.noteOn (false); pick->e2.noteOn (false); pick->e3.noteOn (true);
        lastMonoMidi = (float) midiNote;
    }

    void handleNoteOff (int midiNote, const SynthParams& sp, int mCh = 1) noexcept
    {
        if (sp.playMode != 0)
        {
            noteStack.erase (std::remove_if (noteStack.begin(), noteStack.end(),
                                             [midiNote] (const auto& p) { return p.first == midiNote; }),
                             noteStack.end());
            if (! noteStack.empty())
            {
                const auto& top = noteStack.back();
                voices[0].note = top.first;
                voices[0].targetMidi = (float) top.first;
                voices[0].velGain = top.second;
                lastMonoMidi = (float) top.first;
            }
            else
            {
                voices[0].noteOff();
            }
            return;
        }
        for (auto& v : voices)
            if (v.note == midiNote && (! sp.mpeOn || v.midiChannel == mCh)
                && v.e1.stage != AdsrEnv::Release && v.e1.stage != AdsrEnv::Idle)
                v.noteOff();
    }

    double sr = 44100.0;
    std::array<Voice, kMaxVoices> voices {};
    std::vector<std::pair<int, float>> noteStack;
    uint32_t ageCounter = 0, rngState = 0x9E3779B9u;
    float pitchBend = 0.0f, modWheel = 0.0f, aftertouch = 0.0f, lastMonoMidi = 45.0f;
    bool audNoteDown = false;
    int audCurNote = 45;
    std::atomic<int> audReqNote { 45 }, audReqState { -1 };
};

} // namespace rip
