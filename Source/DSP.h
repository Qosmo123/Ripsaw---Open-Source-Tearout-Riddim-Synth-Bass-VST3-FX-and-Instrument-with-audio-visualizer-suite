#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <juce_core/juce_core.h>

namespace rip
{
constexpr float kPi = 3.14159265358979f;
constexpr float kTwoPi = 2.0f * kPi;

//==============================================================================
// Zero-delay-feedback state variable filter (Cytomic / Simper). Cheap to modulate.
struct SVF
{
    float g = 0.0f, k = 1.0f, a1 = 0.0f, a2 = 0.0f, a3 = 0.0f;
    float ic1 = 0.0f, ic2 = 0.0f;

    void set (float fc, float q, float sr) noexcept
    {
        fc = std::clamp (fc, 10.0f, sr * 0.49f);
        g = std::tan (kPi * fc / sr);
        k = 1.0f / std::max (q, 0.05f);
        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }

    void reset() noexcept { ic1 = ic2 = 0.0f; }

    inline void tick (float v0, float& lp, float& bp, float& hp) noexcept
    {
        const float v3 = v0 - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        lp = v2;
        bp = v1;
        hp = v0 - k * v1 - v2;
    }
};

// Analytic magnitude of the SVF responses, for drawing the filter curve.
// type: 0 LP, 1 BP (unity peak), 2 HP, 3 Notch
inline float svfMagnitude (float f, float fc, float q, int type) noexcept
{
    const float w = f / std::max (fc, 1.0f);
    const float re = 1.0f - w * w, im = w / std::max (q, 0.05f);
    const float den = std::sqrt (re * re + im * im) + 1.0e-9f;
    switch (type)
    {
        case 0:  return 1.0f / den;
        case 1:  return im / den;
        case 2:  return (w * w) / den;
        default: return std::abs (re) / den;
    }
}

// 4-pole nonlinear TPT Acid Ladder (24 dB/oct LP with bass-preserving feedback)
struct AcidLadder
{
    float s[4] {};

    void reset() noexcept { s[0] = s[1] = s[2] = s[3] = 0.0f; }

    inline float process (float x, float fc, float res01, float sr) noexcept
    {
        fc = std::clamp (fc, 15.0f, sr * 0.44f);
        const float g = std::tan (kPi * fc / sr);
        const float G = g / (1.0f + g);
        const float G2 = G * G, G3 = G2 * G, G4 = G2 * G2;
        const float k = std::clamp (res01, 0.0f, 0.99f) * 3.85f;

        const float S = G3 * s[0] + G2 * s[1] + G * s[2] + s[3];
        // Slight asymmetric soft-clip in feedback loop gives classic acid squelch
        const float u = (x - k * std::tanh (S * 0.85f)) / (1.0f + k * G4);
        const float in = std::tanh (u * 1.15f);

        float v = in;
        for (int i = 0; i < 4; ++i)
        {
            const float lp = (v - s[i]) * G + s[i];
            s[i] = lp + (v - s[i]) * G;
            v = lp;
        }
        // Subtle low-end resonance compensation
        return v * (1.0f + 0.25f * std::clamp (res01, 0.0f, 1.0f));
    }
};

// Analytic magnitude for all 8 Wobble filter modes:
// 0 LP12, 1 BP12, 2 HP12, 3 Notch, 4 LP24, 5 Acid 24, 6 Twin-Notch, 7 Scream
inline float wobbleMagnitude (float f, float fc, float q, int type) noexcept
{
    switch (type)
    {
        case 4: { const float m = svfMagnitude (f, fc, std::max (0.65f, q * 0.6f), 0); return m * m; }
        case 5: { const float m = svfMagnitude (f, fc, std::max (0.7f, q * 0.85f), 0); return m * m * (1.0f + 0.15f * std::min (q, 10.0f)); }
        case 6: return svfMagnitude (f, fc * 0.72f, std::max (1.2f, q * 0.75f), 3)
                     * svfMagnitude (f, fc * 1.42f, std::max (1.2f, q * 0.75f), 3);
        case 7: return 0.35f + 1.35f * svfMagnitude (f, fc, std::max (2.0f, q * 1.3f), 1);
        default: return svfMagnitude (f, fc, q, type);
    }
}

//==============================================================================
struct OnePole
{
    float z = 0.0f, a = 0.0f;
    void setTimeMs (float ms, float sr) noexcept { a = ms <= 0.01f ? 0.0f : std::exp (-1.0f / (ms * 0.001f * sr)); }
    inline float process (float x) noexcept { z = x + a * (z - x); return z; }
    void reset (float v = 0.0f) noexcept { z = v; }
};

struct DCBlocker
{
    float x1 = 0.0f, y1 = 0.0f, R = 0.995f;
    void setSampleRate (float sr) noexcept { R = 1.0f - (kTwoPi * 8.0f / sr); }
    inline float process (float x) noexcept { const float y = x - x1 + R * y1; x1 = x; y1 = y; return y; }
    void reset() noexcept { x1 = y1 = 0.0f; }
};

// First-order allpass (phaser stage)
struct Allpass1
{
    float s = 0.0f;
    inline float process (float x, float a) noexcept { const float y = a * x + s; s = x - a * y; return y; }
    void reset() noexcept { s = 0.0f; }
};

//==============================================================================
// Soft knee output clipper: linear below 0.7, smoothly saturates to 1.0
inline float softClip (float x) noexcept
{
    constexpr float t = 0.7f;
    const float ax = std::abs (x);
    if (ax <= t) return x;
    const float y = t + (1.0f - t) * std::tanh ((ax - t) / (1.0f - t));
    return x < 0.0f ? -y : y;
}

//==============================================================================
// Distortion modes. Bitcrush and SlewGrit are handled statefully by the processor (with clean stateless fallback).
enum DistMode { Saturate = 0, HardClip, Wavefold, AsymTube, Bitcrush, Rectify, Grind, Shred,
                DiodeFuzz, SineFoldPlus, PhaseWarp, SlewGrit };

inline float distort (float x, int mode) noexcept
{
    switch (mode)
    {
        case Saturate:     return std::tanh (x);
        case HardClip:     return std::clamp (x, -1.0f, 1.0f);
        case Wavefold:     return std::sin (x);
        case AsymTube:     return x >= 0.0f ? std::tanh (x) : std::tanh (0.45f * x) * 1.6f;
        case Rectify:      return std::abs (std::tanh (x * 1.3f)) * 1.4f - 0.3f;
        case Grind:        return std::tanh (1.6f * std::sin (x + 0.8f * std::sin (2.3f * x)));
        case Shred:
        {
            // hard clip into a triangle fold: buzzy, square-ish tearout edge
            const float c = std::clamp (x * 0.5f, -1.5f, 1.5f);
            const float f = 4.0f * std::abs (c * 0.5f + 0.25f - std::floor (c * 0.5f + 0.75f)) - 1.0f;
            return std::clamp (f * 1.4f + 0.25f * std::tanh (x), -1.0f, 1.0f);
        }
        case DiodeFuzz:
        {
            const float pos = 1.0f - std::exp (-2.2f * std::max (0.0f, x));
            const float neg = -(1.0f - std::exp (-1.35f * std::max (0.0f, -x))) * 0.78f;
            return std::tanh ((x >= 0.0f ? pos : neg) * 1.45f);
        }
        case SineFoldPlus:
            return std::sin (1.65f * std::sin (x * 1.35f) + 0.55f * std::tanh (x));
        case PhaseWarp:
        {
            const float tx = std::tanh (x * 0.85f);
            return std::tanh (std::sin (x * 1.1f) + 0.65f * std::cos (2.4f * tx) - 0.65f);
        }
        case SlewGrit:
            return std::clamp (std::tanh (x * 1.85f) - 0.32f * std::sin (3.2f * std::clamp (x, -2.0f, 2.0f)), -1.0f, 1.0f);
        default: return x;
    }
}

//==============================================================================
// LFO shapes, bipolar [-1, 1] (Custom = 8 evaluated via CustomLfoCurve)
enum LfoShape { Sine = 0, Triangle, SawDown, SawUp, Square, SampleHold, Wonk, Yoi, CustomLfo };

struct CustomLfoCurve
{
    static constexpr int kPoints = 8;
    struct Pt { float x, y; };
    std::array<Pt, kPoints> pts { {
        { 0.00f, -1.0f }, { 0.10f, 1.0f }, { 0.26f, 0.65f }, { 0.45f, -0.35f },
        { 0.60f,  0.45f }, { 0.76f, -0.75f }, { 0.90f, -0.95f }, { 1.00f, -1.0f }
    } };

    void resetDefault() noexcept
    {
        *this = CustomLfoCurve {};
    }

    float eval (float phase01) const noexcept
    {
        const float ph = std::clamp (phase01, 0.0f, 1.0f);
        for (int i = 0; i < kPoints - 1; ++i)
        {
            const float x0 = pts[(size_t) i].x, x1 = pts[(size_t) (i + 1)].x;
            if (ph <= x1 || i == kPoints - 2)
            {
                const float span = std::max (1.0e-4f, x1 - x0);
                const float u = std::clamp ((ph - x0) / span, 0.0f, 1.0f);
                const float s = u * u * (3.0f - 2.0f * u);
                return std::clamp (pts[(size_t) i].y + s * (pts[(size_t) (i + 1)].y - pts[(size_t) i].y), -1.0f, 1.0f);
            }
        }
        return pts.back().y;
    }

    juce::String toString() const
    {
        juce::StringArray arr;
        for (const auto& p : pts)
            arr.add (juce::String (p.x, 4) + ":" + juce::String (p.y, 4));
        return arr.joinIntoString (";");
    }

    bool fromString (const juce::String& s)
    {
        if (s.isEmpty()) return false;
        const auto parts = juce::StringArray::fromTokens (s, ";", "");
        if (parts.size() != kPoints) return false;
        for (int i = 0; i < kPoints; ++i)
        {
            const float px = parts[i].upToFirstOccurrenceOf (":", false, false).getFloatValue();
            const float py = parts[i].fromFirstOccurrenceOf (":", false, false).getFloatValue();
            pts[(size_t) i] = { std::clamp (px, 0.0f, 1.0f), std::clamp (py, -1.0f, 1.0f) };
        }
        pts[0].x = 0.0f;
        pts[kPoints - 1].x = 1.0f;
        for (int i = 1; i < kPoints - 1; ++i)
            pts[(size_t) i].x = std::max (pts[(size_t) (i - 1)].x + 0.01f, std::min (pts[(size_t) i].x, 0.99f));
        return true;
    }
};

struct CustomGateGrid
{
    std::array<float, 16> levels {
        1.0f, 0.0f, 0.55f, 1.0f, 0.0f, 0.4f, 0.9f, 0.0f,
        1.0f, 0.35f, 0.0f, 0.85f, 0.5f, 0.0f, 0.75f, 0.0f
    };

    juce::String toString() const
    {
        juce::StringArray arr;
        for (float v : levels) arr.add (juce::String (v, 3));
        return arr.joinIntoString (",");
    }

    bool fromString (const juce::String& s)
    {
        if (s.isEmpty()) return false;
        const auto parts = juce::StringArray::fromTokens (s, ",", "");
        if (parts.size() != 16) return false;
        for (int i = 0; i < 16; ++i)
            levels[(size_t) i] = std::clamp (parts[i].getFloatValue(), 0.0f, 1.0f);
        return true;
    }
};

inline float lfoValue (float phase, int shape, float shRandom) noexcept
{
    switch (shape)
    {
        case Sine:       return std::sin (kTwoPi * phase);
        case Triangle:   return 1.0f - 4.0f * std::abs (phase - 0.5f);
        case SawDown:    return 1.0f - 2.0f * phase;
        case SawUp:      return 2.0f * phase - 1.0f;
        case Square:     return phase < 0.5f ? 1.0f : -1.0f;
        case SampleHold: return shRandom;
        case Wonk:
        {
            // skewed sine quantised to 5 levels: lurching, "drunk" riddim movement
            const float s = std::sin (kTwoPi * std::pow (phase, 1.7f));
            return std::round (s * 2.0f) * 0.5f;
        }
        case Yoi:
        {
            // fast open, slow exponential close: the classic "yoi" / "wub" contour
            const float up = std::min (1.0f, phase * 8.0f);
            const float down = std::exp (-4.5f * std::max (0.0f, phase - 0.125f));
            return 2.0f * up * down - 1.0f;
        }
        default: return 0.0f;
    }
}

// Tempo divisions, in quarter-note beats
constexpr std::array<double, 9> kLfoRateBeats { 4.0, 2.0, 1.0, 2.0 / 3.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };
constexpr std::array<const char*, 9> kLfoRateNames { "1/1", "1/2", "1/4", "1/4T", "1/8", "1/8T", "1/16", "1/16T", "1/32" };
constexpr std::array<double, 5> kGateRateBeats { 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };

//==============================================================================
// Wub patterns: the LFO rate changes every beat over a 2-bar loop, and the LFO
// retriggers on each beat. Entries index kLfoRateBeats. Index 0 of the choice
// parameter is "Off" (constant rate), so pattern N lives at kWubPatterns[N - 1].
constexpr int kWubSlots = 8;
constexpr std::array<std::array<int, kWubSlots>, 8> kWubPatterns { {
    { 2, 2, 4, 5, 2, 2, 4, 6 }, // Riddim Roll
    { 4, 6, 4, 6, 4, 6, 5, 6 }, // Gallop
    { 5, 5, 2, 5, 5, 5, 2, 7 }, // Triplet Flip
    { 2, 4, 5, 6, 2, 4, 6, 8 }, // Speed Up
    { 6, 6, 2, 8, 6, 5, 2, 8 }, // Tearout
    { 2, 2, 2, 2, 4, 4, 6, 6 }, // Half & Half
    { 4, 4, 7, 4, 4, 4, 7, 8 }, // Stutter Step
    { 3, 4, 3, 5, 3, 4, 7, 2 }, // Wonk Walk
} };

//==============================================================================
// 16-step gate patterns. The last choice (Random) is generated per bar by the processor.
constexpr std::array<const char*, 10> kGatePatterns {
    "1111111111111111", // Chop
    "1001001000100100", // Gunshot
    "1010001010100010", // Tearout
    "1000101010001011", // Riddim
    "1001001001001001", // Triplet
    "0010001000100010", // Off-beat
    "1000000010001000", // Halftime
    "1111000011001010", // Stutter
    "1110111011101110", // Machine Gun
    "1000001010000011", // Double Tap
};

inline uint16_t patternMask (int idx) noexcept
{
    if (idx < 0 || idx >= (int) kGatePatterns.size()) return 0xFFFF;
    uint16_t m = 0;
    for (int i = 0; i < 16; ++i)
        if (kGatePatterns[(size_t) idx][i] == '1') m |= (uint16_t) (1u << i);
    return m;
}

//==============================================================================
// Vowel formant tables (F1, F2, F3) in Hz across 5 character banks
// Bank 0: Classic (A E I O U), 1: Yoi, 2: Monster, 3: Robot, 4: Throat
constexpr float kVowels[5][3] {
    { 730.0f, 1090.0f, 2440.0f },
    { 530.0f, 1840.0f, 2480.0f },
    { 270.0f, 2290.0f, 3010.0f },
    { 570.0f,  840.0f, 2410.0f },
    { 300.0f,  870.0f, 2240.0f },
};
constexpr float kFormantBanks[5][5][3] {
    { { 730.0f, 1090.0f, 2440.0f }, { 530.0f, 1840.0f, 2480.0f }, { 270.0f, 2290.0f, 3010.0f }, { 570.0f,  840.0f, 2410.0f }, { 300.0f,  870.0f, 2240.0f } },
    { { 280.0f,  950.0f, 2300.0f }, { 420.0f, 1750.0f, 2650.0f }, { 260.0f, 2450.0f, 3200.0f }, { 620.0f, 1180.0f, 2450.0f }, { 240.0f,  720.0f, 2150.0f } },
    { { 190.0f,  620.0f, 1450.0f }, { 250.0f,  880.0f, 1750.0f }, { 340.0f, 1180.0f, 2100.0f }, { 290.0f,  740.0f, 1600.0f }, { 180.0f,  520.0f, 1320.0f } },
    { { 440.0f, 1320.0f, 2640.0f }, { 580.0f, 1740.0f, 2900.0f }, { 350.0f, 2100.0f, 3500.0f }, { 660.0f, 1100.0f, 2750.0f }, { 300.0f, 1500.0f, 3000.0f } },
    { { 500.0f, 1500.0f, 2800.0f }, { 480.0f, 1950.0f, 3100.0f }, { 460.0f, 2400.0f, 3400.0f }, { 520.0f, 1250.0f, 2600.0f }, { 420.0f,  980.0f, 2400.0f } },
};
constexpr std::array<const char*, 5> kFormantBankNames { "Classic", "Yoi", "Monster", "Robot", "Throat" };
constexpr float kFormantGains[3] { 1.0f, 0.6f, 0.3f };

//==============================================================================
// RBJ biquad (peak / high shelf), stereo state. Used by the Drop Tools tone bands.
struct Biquad
{
    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f;
    float z1[2] {}, z2[2] {};

    void setPeak (float f, float q, float dB, float sr) noexcept
    {
        const float A = std::pow (10.0f, dB / 40.0f), w = kTwoPi * f / sr;
        const float al = std::sin (w) / (2.0f * q), c = std::cos (w), a0 = 1.0f + al / A;
        b0 = (1.0f + al * A) / a0; b1 = -2.0f * c / a0; b2 = (1.0f - al * A) / a0;
        a1 = -2.0f * c / a0;       a2 = (1.0f - al / A) / a0;
    }

    void setHighShelf (float f, float dB, float sr) noexcept
    {
        const float A = std::pow (10.0f, dB / 40.0f), w = kTwoPi * f / sr;
        const float c = std::cos (w), sq = 2.0f * std::sqrt (A) * std::sin (w) * 0.5f * 1.41421356f;
        const float a0 = (A + 1.0f) - (A - 1.0f) * c + sq;
        b0 = A * ((A + 1.0f) + (A - 1.0f) * c + sq) / a0;
        b1 = -2.0f * A * ((A - 1.0f) + (A + 1.0f) * c) / a0;
        b2 = A * ((A + 1.0f) + (A - 1.0f) * c - sq) / a0;
        a1 = 2.0f * ((A - 1.0f) - (A + 1.0f) * c) / a0;
        a2 = ((A + 1.0f) - (A - 1.0f) * c - sq) / a0;
    }

    inline float process (float x, int ch) noexcept
    {
        const float y = b0 * x + z1[ch];
        z1[ch] = b1 * x - a1 * y + z2[ch];
        z2[ch] = b2 * x - a2 * y;
        return y;
    }

    void reset() noexcept { z1[0] = z1[1] = z2[0] = z2[1] = 0.0f; }
};

} // namespace rip
