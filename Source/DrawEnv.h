#pragma once
#include <juce_core/juce_core.h>
#include <array>
#include <algorithm>
#include <cmath>

// Drawable modulation: 12 freely drawn envelopes and a drawn keytrack curve.
// A curve is a list of points (x 0..1 across the length, y 0..1 level) joined by
// segments that can each be bent into a fast or slow curve.
namespace rip
{
constexpr int kNumDrawEnvs = 12;

struct DrawCurve
{
    static constexpr int kMaxPts = 64;
    struct Pt { float x, y, bend; };   // bend shapes the segment from this point to the next, -1..1

    std::array<Pt, kMaxPts> pts {};
    int count = 2;

    DrawCurve() { pts[0] = { 0.0f, 0.0f, 0.0f }; pts[1] = { 1.0f, 1.0f, 0.0f }; }

    static float shape (float u, float b) noexcept
    {
        if (std::abs (b) < 1.0e-3f) return u;
        const float e = 1.0f + std::abs (b) * 5.0f;
        return b > 0.0f ? std::pow (u, e) : 1.0f - std::pow (1.0f - u, e);
    }

    float eval (float x) const noexcept
    {
        x = std::clamp (x, 0.0f, 1.0f);
        if (count < 2) return count == 1 ? pts[0].y : 0.0f;
        if (x <= pts[0].x) return pts[0].y;
        for (int i = 0; i < count - 1; ++i)
        {
            const auto& a = pts[(size_t) i];
            const auto& b = pts[(size_t) (i + 1)];
            if (x <= b.x)
            {
                const float span = b.x - a.x;
                if (span <= 1.0e-5f) return b.y;   // vertical jump
                const float u = (x - a.x) / span;
                return a.y + (b.y - a.y) * shape (u, a.bend);
            }
        }
        return pts[(size_t) (count - 1)].y;
    }

    // keeps x sorted, the ends pinned to 0 and 1, and every value in range
    void sanitise() noexcept
    {
        count = std::clamp (count, 2, kMaxPts);
        std::sort (pts.begin(), pts.begin() + count, [] (const Pt& a, const Pt& b) { return a.x < b.x; });
        for (int i = 0; i < count; ++i)
        {
            auto& p = pts[(size_t) i];
            p.x = std::clamp (p.x, 0.0f, 1.0f);
            p.y = std::clamp (p.y, 0.0f, 1.0f);
            p.bend = std::clamp (p.bend, -1.0f, 1.0f);
        }
        pts[0].x = 0.0f;
        pts[(size_t) (count - 1)].x = 1.0f;
    }

    int insert (float x, float y)
    {
        if (count >= kMaxPts) return -1;
        int at = 1;
        while (at < count && pts[(size_t) at].x < x) ++at;
        at = std::clamp (at, 1, count - 1);
        for (int i = count; i > at; --i) pts[(size_t) i] = pts[(size_t) (i - 1)];
        pts[(size_t) at] = { std::clamp (x, 0.0f, 1.0f), std::clamp (y, 0.0f, 1.0f), 0.0f };
        ++count;
        return at;
    }

    void remove (int idx)
    {
        if (idx <= 0 || idx >= count - 1) return;   // the two end points stay
        for (int i = idx; i < count - 1; ++i) pts[(size_t) i] = pts[(size_t) (i + 1)];
        --count;
    }

    juce::String toString() const
    {
        juce::StringArray arr;
        for (int i = 0; i < count; ++i)
        {
            const auto& p = pts[(size_t) i];
            arr.add (juce::String (p.x, 4) + ":" + juce::String (p.y, 4) + ":" + juce::String (p.bend, 3));
        }
        return arr.joinIntoString (";");
    }

    bool fromString (const juce::String& s)
    {
        const auto parts = juce::StringArray::fromTokens (s, ";", "");
        if (parts.size() < 2) return false;
        DrawCurve c;
        c.count = 0;
        for (const auto& part : parts)
        {
            if (c.count >= kMaxPts) break;
            const auto f = juce::StringArray::fromTokens (part, ":", "");
            if (f.size() < 2) continue;
            c.pts[(size_t) c.count++] = { f[0].getFloatValue(), f[1].getFloatValue(), f.size() > 2 ? f[2].getFloatValue() : 0.0f };
        }
        if (c.count < 2) return false;
        c.sanitise();
        *this = c;
        return true;
    }

    //--------------------------------------------------------------------------
    // ready-made shapes, used as defaults and from the editor's shape menu
    enum Shape { Pluck = 0, Swell, RampDown, Triangle, Stairs, Bounce, Wobble, Chop, RampUp, Flat, DoubleHit, Wave, Scatter, NumShapes };

    static const juce::StringArray& shapeNames()
    {
        static const juce::StringArray n { "Pluck", "Swell", "Ramp Down", "Triangle", "Stairs", "Bounce", "Wobble", "Chop", "Ramp Up", "Flat", "Double Hit", "Wave", "Scatter" };
        return n;
    }

    static DrawCurve make (int shapeId)
    {
        DrawCurve c;
        c.count = 0;
        auto add = [&c] (float x, float y, float b = 0.0f) { if (c.count < kMaxPts) c.pts[(size_t) c.count++] = { x, y, b }; };
        switch (shapeId)
        {
            case Pluck:    add (0, 0); add (0.02f, 1, -0.75f); add (1, 0); break;
            case Swell:    add (0, 0, 0.55f); add (0.85f, 1, -0.4f); add (1, 0.85f); break;
            case RampDown: add (0, 1, -0.35f); add (1, 0); break;
            case Triangle: add (0, 0); add (0.5f, 1); add (1, 0); break;
            case Stairs:
                for (int i = 0; i < 4; ++i) { add (i * 0.25f, i / 3.0f); add (i * 0.25f + 0.2499f, i / 3.0f); }
                c.pts[(size_t) (c.count - 1)].x = 1.0f;
                break;
            case Bounce:
            {
                add (0, 1, 0.5f);
                float x = 0.0f, h = 1.0f, w = 0.36f;
                for (int i = 0; i < 4 && x + w < 1.0f; ++i)
                {
                    add (x + w * 0.5f, 0.0f, -0.6f);
                    h *= 0.55f; x += w; w *= 0.62f;
                    add (x, h, 0.5f);
                }
                add (1, 0);
                break;
            }
            case Wobble:
                for (int i = 0; i < 8; ++i) { add (i / 8.0f, 0.0f, -0.5f); add (i / 8.0f + 1.0f / 16.0f, 1.0f, 0.5f); }
                add (1, 0);
                break;
            case Chop:
            {
                static const bool on[8] { true, true, false, true, false, true, true, false };
                for (int i = 0; i < 8; ++i)
                {
                    const float v = on[i] ? 1.0f : 0.0f;
                    add (i / 8.0f, v); add (i / 8.0f + 0.1249f, v);
                }
                c.pts[(size_t) (c.count - 1)].x = 1.0f;
                break;
            }
            case RampUp:   add (0, 0, 0.35f); add (1, 1); break;
            case DoubleHit: add (0, 0); add (0.01f, 1, -0.7f); add (0.5f, 0.05f); add (0.51f, 0.8f, -0.7f); add (1, 0); break;
            case Wave:
                for (int i = 0; i <= 4; ++i) add (i * 0.25f, (i % 2 == 0) ? 0.5f : (i == 1 ? 1.0f : 0.0f), (i % 2 == 0) ? -0.45f : 0.45f);
                break;
            case Scatter:
            {
                static const float lv[16] { 0.9f, 0.2f, 0.6f, 0.0f, 1.0f, 0.4f, 0.75f, 0.1f, 0.55f, 0.95f, 0.3f, 0.7f, 0.05f, 0.85f, 0.45f, 0.15f };
                for (int i = 0; i < 16; ++i) { add (i / 16.0f, lv[i]); add (i / 16.0f + 0.0624f, lv[i]); }
                c.pts[(size_t) (c.count - 1)].x = 1.0f;
                break;
            }
            default:       add (0, 0.5f); add (1, 0.5f); break;
        }
        c.sanitise();
        return c;
    }

    // each of the 8 envelopes starts from a different shape
    static DrawCurve envDefault (int env)
    {
        static const int ids[kNumDrawEnvs] { Pluck, Swell, RampDown, Triangle, Stairs, Bounce, Wobble, Chop, RampUp, DoubleHit, Wave, Scatter };
        return make (ids[std::clamp (env, 0, kNumDrawEnvs - 1)]);
    }

    // keytrack curve: low notes at 0, high notes at 1
    static DrawCurve keyDefault() { DrawCurve c; return c; }
};

struct DrawState
{
    std::array<DrawCurve, kNumDrawEnvs> env;
    DrawCurve key;

    void resetDefault()
    {
        for (int i = 0; i < kNumDrawEnvs; ++i) env[(size_t) i] = DrawCurve::envDefault (i);
        key = DrawCurve::keyDefault();
    }

    DrawState() { resetDefault(); }
};

// length choices, in beats
inline const juce::StringArray& drawLenNames()
{
    static const juce::StringArray n { "1/16", "1/8", "1/4", "1/2", "1 bar", "2 bars", "4 bars", "8 bars" };
    return n;
}
constexpr std::array<double, 8> kDrawLenBeats { 0.25, 0.5, 1.0, 2.0, 4.0, 8.0, 16.0, 32.0 };

inline const juce::StringArray& drawTrigNames()
{
    static const juce::StringArray n { "Sync Loop", "MIDI Note", "Audio Hit" };
    return n;
}
enum DrawTrig { DrawSync = 0, DrawNote, DrawHit };

// The running side of one envelope (audio thread only)
struct DrawRunner
{
    double elapsedBeats = 1.0e9;   // time since the last trigger; huge = parked at the end
    float value = 0.0f;
    float pos = 1.0f;               // 0..1 position along the curve, for the editor playhead

    void reset() { elapsedBeats = 1.0e9; value = 0.0f; pos = 1.0f; }

    float advance (const DrawCurve& c, int trig, double lenBeats, bool loop, double ppq, double beatsThisChunk,
                   bool trigger, float smoothCoef)
    {
        lenBeats = std::max (1.0e-3, lenBeats);
        if (trig == DrawSync)
        {
            const double ph = ppq / lenBeats;
            pos = (float) (ph - std::floor (ph));
        }
        else
        {
            if (trigger) elapsedBeats = 0.0;
            else elapsedBeats += beatsThisChunk;
            const double ph = elapsedBeats / lenBeats;
            pos = loop ? (float) (ph - std::floor (ph)) : (float) std::min (1.0, ph);
        }
        const float target = c.eval (pos);
        value += smoothCoef * (target - value);
        return value;
    }
};
} // namespace rip
