#pragma once
#include <juce_core/juce_core.h>
#include <array>
#include <atomic>
#include <cmath>
#include <vector>

// The FX RACK page: six post effects that run in a fixed order after the spectral stage and tape.
//   CRUSH -> RING -> SHIFT -> TRANSIENT -> GLITCH -> TAPE STOP
namespace rip
{
// Hilbert transformer: two parallel allpass chains whose outputs stay ~90 degrees apart
// from about 20 Hz to 20 kHz (Olli Niemitalo's 8th order design).
struct Hilbert
{
    static constexpr double ka[4] { 0.6923878, 0.9360654322959, 0.9882295226860, 0.9987488452737 };
    static constexpr double kb[4] { 0.4021921162426, 0.8561710882420, 0.9722909545651, 0.9952884791278 };
    struct Stage { double c = 0, x1 = 0, x2 = 0, y1 = 0, y2 = 0;
        double tick (double x) { const double y = c * (x + y2) - x2; x2 = x1; x1 = x; y2 = y1; y1 = y; return y; } };
    std::array<Stage, 4> a, b;
    double bDelay = 0.0;

    Hilbert() { for (int i = 0; i < 4; ++i) { a[(size_t) i].c = ka[i] * ka[i]; b[(size_t) i].c = kb[i] * kb[i]; } }
    void reset() { for (auto* s : { &a, &b }) for (auto& st : *s) st.x1 = st.x2 = st.y1 = st.y2 = 0; bDelay = 0; }

    // re = in-phase part, im = quadrature part
    void process (float x, float& re, float& im)
    {
        double ya = x, yb = x;
        for (auto& s : a) ya = s.tick (ya);
        for (auto& s : b) yb = s.tick (yb);
        re = (float) bDelay;   // path A, one sample late
        bDelay = ya;
        im = (float) yb;
    }
};

struct RackSettings
{
    bool crOn = false; float crRate = 44100.0f, crBits = 16.0f, crJitter = 0.0f, crMix = 1.0f;
    bool rmOn = false; float rmFreq = 200.0f, rmShape = 0.0f, rmDrift = 0.0f, rmMix = 0.5f;
    bool fsOn = false; float fsShift = 0.0f, fsFb = 0.0f, fsSpread = 0.0f, fsMix = 0.5f;
    bool trOn = false; float trAttack = 0.0f, trSustain = 0.0f, trOutput = 0.0f;
    bool glOn = false; int glGrid = 1, glRate = 1; float glChance = 0.3f, glReverse = 0.0f, glPitch = 0.0f, glMix = 1.0f;
    bool tsOn = false; int tsMode = 0; bool tsStop = false; float tsTime = 600.0f, tsCurve = 0.0f;
};

class FxRack
{
public:
    // read by the editor
    std::atomic<float> uiTapeSpeed { 1.0f };
    std::atomic<int> uiGlitchHistory { 0 };   // last 16 grid decisions: bit i = repeat fired, bit 16+i = reversed
    std::atomic<int> uiGlitchCount { 0 };
    std::atomic<float> uiTransient { 0.0f };
    std::atomic<float> uiRingPhase { 0.0f };

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        const int size = juce::nextPowerOfTwo ((int) (sampleRate * 4.0) + 16);
        mask = size - 1;
        for (auto& b : glBuf) b.assign ((size_t) size, 0.0f);
        for (auto& b : tsBuf) b.assign ((size_t) size, 0.0f);
        reset();
    }

    void reset()
    {
        for (auto& h : hil) h.reset();
        fsPhase = {}; rmPhase = 0.0;
        fsLast = {};
        crHold = {}; crCount = 0.0f; crPeriod = 1.0f;
        trFast = trSlow = trSus = 0.0f;
        glWrite = 0; glActive = false; glPhase = 0.0; glAct = 0.0f; glLastSlot = -1;
        tsWrite = 0; tsRead = 0.0; tsSpeed = 1.0f; tsT = 0.0f; tsWasStopping = false; tsFadeBack = 0;
        rmDriftVal = rmDriftTarget = 0.0f;
    }

    void process (float* const* ch, int numCh, int n, const RackSettings& s, double ppq0, double ppqPerSample, double bpm)
    {
        if (mask == 0) return;
        const float fsr = (float) sr;
        const float twoPi = juce::MathConstants<float>::twoPi;

        // ---- CRUSH: sample-rate reduction (with jitter) and bit depth
        if (s.crOn)
        {
            const float levels = std::exp2 (s.crBits - 1.0f);
            const float basePeriod = juce::jmax (1.0f, fsr / s.crRate);
            for (int i = 0; i < n; ++i)
            {
                crCount += 1.0f;
                if (crCount >= crPeriod)
                {
                    crCount -= crPeriod;
                    crPeriod = basePeriod * (1.0f + s.crJitter * (rng.nextFloat() - 0.5f) * 1.6f);
                    for (int c = 0; c < numCh; ++c)
                        crHold[(size_t) c] = std::round (ch[c][i] * levels) / levels;
                }
                for (int c = 0; c < numCh; ++c)
                    ch[c][i] += s.crMix * (crHold[(size_t) c] - ch[c][i]);
            }
        }

        // ---- RING: multiply with a sine (or squarer) carrier that can drift
        if (s.rmOn)
        {
            for (int i = 0; i < n; ++i)
            {
                if ((i & 63) == 0)
                {
                    if (rng.nextFloat() < 0.004f) rmDriftTarget = rng.nextFloat() * 2.0f - 1.0f;
                    rmDriftVal += 0.05f * (rmDriftTarget - rmDriftVal);
                }
                const double f = s.rmFreq * std::exp2 (s.rmDrift * rmDriftVal * 1.5f);
                rmPhase += f / sr;
                if (rmPhase >= 1.0) rmPhase -= 1.0;
                const float sn = std::sin (twoPi * (float) rmPhase);
                const float sq = std::tanh (sn * 6.0f);
                const float car = sn + s.rmShape * (sq - sn);
                for (int c = 0; c < numCh; ++c)
                    ch[c][i] += s.rmMix * (ch[c][i] * car * 1.4f - ch[c][i]);
            }
            uiRingPhase.store ((float) rmPhase);
        }

        // ---- SHIFT: Bode frequency shifter, left and right can shift apart
        if (s.fsOn)
        {
            for (int i = 0; i < n; ++i)
            {
                for (int c = 0; c < numCh; ++c)
                {
                    const auto cu = (size_t) c;
                    const float shift = s.fsShift * (c == 0 ? 1.0f : 1.0f - 2.0f * s.fsSpread);
                    fsPhase[cu] += (double) shift / sr;
                    fsPhase[cu] -= std::floor (fsPhase[cu]);
                    const float dry = ch[c][i];
                    float re, im;
                    hil[cu].process (dry + s.fsFb * fsLast[cu], re, im);
                    const float ph = twoPi * (float) fsPhase[cu];
                    const float y = re * std::cos (ph) + im * std::sin (ph);   // + : positive Hz shifts up
                    fsLast[cu] = std::tanh (y);
                    ch[c][i] = dry + s.fsMix * (y - dry);
                }
            }
        }

        // ---- TRANSIENT: boost or soften the attack and the tail (stereo-linked detector)
        if (s.trOn)
        {
            const float aF = std::exp (-1.0f / (0.0005f * fsr)), rF = std::exp (-1.0f / (0.04f * fsr));
            const float aS = std::exp (-1.0f / (0.02f * fsr)),   rS = std::exp (-1.0f / (0.04f * fsr));
            const float rSus = std::exp (-1.0f / (0.35f * fsr));
            const float out = juce::Decibels::decibelsToGain (s.trOutput);
            float peakT = 0.0f;
            for (int i = 0; i < n; ++i)
            {
                float lvl = 0.0f;
                for (int c = 0; c < numCh; ++c) lvl = juce::jmax (lvl, std::abs (ch[c][i]));
                trFast = lvl + (lvl > trFast ? aF : rF) * (trFast - lvl);
                trSlow = lvl + (lvl > trSlow ? aS : rS) * (trSlow - lvl);
                trSus  = lvl + (lvl > trSus ? aF : rSus) * (trSus - lvl);
                const float att = juce::jlimit (0.0f, 1.0f, (trFast - trSlow) / (trFast + 1.0e-4f) * 2.0f);
                const float sus = juce::jlimit (0.0f, 1.0f, (trSus - trFast) / (trSus + 1.0e-4f) * 2.0f);
                peakT = juce::jmax (peakT, att);
                const float gDb = s.trAttack * 18.0f * att + s.trSustain * 18.0f * sus;
                const float g = juce::Decibels::decibelsToGain (juce::jlimit (-36.0f, 18.0f, gDb)) * out;
                for (int c = 0; c < numCh; ++c) ch[c][i] *= g;
            }
            uiTransient.store (peakT);
        }

        // ---- GLITCH: tempo-synced slice repeat. Every grid step, roll the dice; on a hit, loop the
        // slice that just played (optionally reversed and pitched) for the length of that grid step.
        static const double gridBeats[] { 1.0, 0.5, 0.25 };              // 1/4, 1/8, 1/16
        static const double rateBeats[] { 0.5, 0.25, 0.125, 0.0625, 0.03125 }; // 1/8 .. 1/128
        const double grid = gridBeats[juce::jlimit (0, 2, s.glGrid)];
        const double sliceBeats = juce::jmin (grid, rateBeats[juce::jlimit (0, 4, s.glRate)]);
        const double samplesPerBeat = 60.0 / juce::jmax (20.0, bpm) * sr;
        const int sliceLen = juce::jlimit (32, mask / 2, (int) (sliceBeats * samplesPerBeat));
        const float glSpeed = std::exp2 (s.glPitch / 12.0f);
        const float fade = juce::jmin (96.0f, (float) sliceLen * 0.25f);

        // ---- TAPE STOP target
        static const int tsBars[] { 0, 1, 2, 4 };
        const double stopBeats = (double) s.tsTime * 0.001 * bpm / 60.0;

        for (int i = 0; i < n; ++i)
        {
            const double ppq = ppq0 + ppqPerSample * i;

            // glitch
            for (int c = 0; c < 2; ++c) glBuf[(size_t) c][(size_t) glWrite] = ch[juce::jmin (c, numCh - 1)][i];
            if (s.glOn)
            {
                const long long slot = (long long) std::floor (ppq / grid);
                if (slot != glLastSlot)
                {
                    glLastSlot = slot;
                    glActive = rng.nextFloat() < s.glChance;
                    glReverse = glActive && rng.nextFloat() < s.glReverse;
                    glStart = (glWrite - sliceLen) & mask;
                    glPhase = 0.0;
                    auto h = (unsigned) uiGlitchHistory.load();
                    h = ((h << 1) & 0xFFFEu) | ((h << 1) & 0xFFFE0000u) | (glActive ? 1u : 0u) | (glReverse ? 0x10000u : 0u);
                    uiGlitchHistory.store ((int) h);
                    if (glActive) uiGlitchCount.fetch_add (1);
                }
                glAct += 0.004f * ((glActive ? 1.0f : 0.0f) - glAct);
                if (glAct > 1.0e-4f)
                {
                    const double pos = glReverse ? (double) sliceLen - 1.0 - glPhase : glPhase;
                    const double rp = (double) glStart + pos;
                    const int r0 = (int) std::floor (rp);
                    const float fr = (float) (rp - r0);
                    const float edge = juce::jmin (1.0f, (float) glPhase / fade, ((float) sliceLen - (float) glPhase) / fade);
                    for (int c = 0; c < numCh; ++c)
                    {
                        const auto& b = glBuf[(size_t) c];
                        const float a0 = b[(size_t) (r0 & mask)], a1 = b[(size_t) ((r0 + 1) & mask)];
                        const float wet = (a0 + fr * (a1 - a0)) * juce::jmax (0.0f, edge);
                        const float amt = glAct * s.glMix;
                        ch[c][i] += amt * (wet - ch[c][i]);
                    }
                    glPhase += glSpeed;
                    if (glPhase >= (double) sliceLen) glPhase -= (double) sliceLen;
                }
            }
            glWrite = (glWrite + 1) & mask;

            // tape stop: slow the playback down to nothing, then snap back
            for (int c = 0; c < 2; ++c) tsBuf[(size_t) c][(size_t) tsWrite] = ch[juce::jmin (c, numCh - 1)][i];
            bool stopping = false;
            if (s.tsOn)
            {
                if (s.tsMode == 0) stopping = s.tsStop;
                else
                {
                    const double cycle = 4.0 * tsBars[juce::jlimit (1, 3, s.tsMode)];
                    const double inCycle = ppq - cycle * std::floor (ppq / cycle);
                    stopping = inCycle >= cycle - juce::jmin (cycle * 0.5, stopBeats);
                }
            }
            if (stopping)
            {
                if (! tsWasStopping) { tsRead = (double) tsWrite; tsT = 0.0f; }
                tsT = juce::jmin (1.0f, tsT + 1000.0f / (s.tsTime * fsr));
                const float expo = std::exp2 (s.tsCurve * 1.5f);   // -1 = drops fast then lingers, +1 = holds then drops
                tsSpeed = std::pow (1.0f - tsT, expo);
                tsRead += tsSpeed;
                const int r0 = (int) std::floor (tsRead);
                const float fr = (float) (tsRead - r0);
                const float g = juce::jmin (1.0f, tsSpeed * 3.0f);
                for (int c = 0; c < numCh; ++c)
                {
                    const auto& b = tsBuf[(size_t) c];
                    const float a0 = b[(size_t) (r0 & mask)], a1 = b[(size_t) ((r0 + 1) & mask)];
                    tsHeld[(size_t) c] = (a0 + fr * (a1 - a0)) * g;
                    ch[c][i] = tsHeld[(size_t) c];
                }
                tsFadeBack = 0;
            }
            else
            {
                if (tsWasStopping) tsFadeBack = 128;
                tsSpeed = 1.0f;
                if (tsFadeBack > 0)
                {
                    // spin back in with a short fade from silence so the restart doesn't click
                    const float k = 1.0f - (float) tsFadeBack / 128.0f;
                    for (int c = 0; c < numCh; ++c) ch[c][i] *= k;
                    --tsFadeBack;
                }
            }
            tsWasStopping = stopping;
            tsWrite = (tsWrite + 1) & mask;
        }
        uiTapeSpeed.store (tsSpeed);
    }

private:
    double sr = 44100.0;
    juce::Random rng;
    int mask = 0;

    std::array<Hilbert, 2> hil;
    std::array<double, 2> fsPhase {};
    std::array<float, 2> fsLast {};
    double rmPhase = 0.0;
    float rmDriftVal = 0.0f, rmDriftTarget = 0.0f;

    std::array<float, 2> crHold {};
    float crCount = 0.0f, crPeriod = 1.0f;

    float trFast = 0.0f, trSlow = 0.0f, trSus = 0.0f;

    std::array<std::vector<float>, 2> glBuf, tsBuf;
    int glWrite = 0, glStart = 0;
    bool glActive = false, glReverse = false;
    double glPhase = 0.0;
    float glAct = 0.0f;
    long long glLastSlot = -1;

    int tsWrite = 0, tsFadeBack = 0;
    double tsRead = 0.0;
    float tsSpeed = 1.0f, tsT = 0.0f;
    bool tsWasStopping = false;
    std::array<float, 2> tsHeld {};
};
} // namespace rip
