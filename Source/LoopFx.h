#pragma once
#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <atomic>
#include <cmath>
#include <vector>
#include "DSP.h"

// The LOOP page: a tempo-locked LOOPER, a granular SCATTER and an AUTO-PAN / tremolo.
// Signal order: ... rack -> SCATTER -> LOOPER -> AUTO-PAN -> ensemble / space ...
namespace rip
{
struct LoopSettings
{
    // looper
    bool lpOn = false, lpHold = false; int lpLen = 2, lpTrig = 0, lpSpeed = 0; float lpFade = 0.0f, lpMix = 1.0f;
    // scatter
    bool scOn = false, scFreeze = false; float scSize = 80.0f, scDensity = 16.0f, scPitch = 0.0f, scSpread = 0.0f,
         scSpray = 60.0f, scReverse = 0.0f, scMix = 0.5f;
    // auto-pan
    bool apOn = false; int apMode = 0, apRate = 4, apShape = 0; float apDepth = 0.7f, apHaas = 0.0f;
};

class LoopFx
{
public:
    static constexpr int kMaxGrains = 40;

    // ---- read by the editor
    std::atomic<bool> uiLoopActive { false };
    std::atomic<float> uiLoopPos { 0.0f };      // 0..1 playhead through the loop
    std::atomic<int> uiLoopStart { 0 }, uiLoopLen { 0 }, uiLoopWrite { 0 };
    std::atomic<float> uiPan { 0.0f };
    std::array<std::atomic<float>, kMaxGrains> uiGrainX {}, uiGrainY {}, uiGrainA {};
    const std::vector<float>& loopBuffer() const { return lpBuf[0]; }
    int loopMask() const { return lpMask; }

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        const int lpSize = juce::nextPowerOfTwo ((int) (sampleRate * 16.0) + 16);
        lpMask = lpSize - 1;
        for (auto& b : lpBuf) b.assign ((size_t) lpSize, 0.0f);
        const int scSize = juce::nextPowerOfTwo ((int) (sampleRate * 3.0) + 16);
        scMask = scSize - 1;
        for (auto& b : scBuf) b.assign ((size_t) scSize, 0.0f);
        const int hz = juce::nextPowerOfTwo ((int) (sampleRate * 0.03) + 16);
        haasMask = hz - 1;
        haasBuf.assign ((size_t) hz, 0.0f);
        reset();
    }

    void reset()
    {
        lpWrite = 0; lpActive = false; lpAct = 0.0f; lpWasHeld = false;
        scWrite = 0; scNext = 0.0;
        for (auto& g : grains) g.live = false;
        haasWrite = 0; apLastCycle = -1; apRandom = 0.0f; apSmooth = 0.0f;
    }

    void process (float* const* ch, int numCh, int n, const LoopSettings& s, double ppq0, double ppqPerSample, double bpm)
    {
        if (lpMask == 0) return;
        const double spb = 60.0 / juce::jmax (30.0, bpm) * sr;   // samples per beat

        if (s.scOn) scatter (ch, numCh, n, s);
        looper (ch, numCh, n, s, ppq0, ppqPerSample, spb);
        if (s.apOn) autopan (ch, numCh, n, s, ppq0, ppqPerSample);
        else uiPan.store (0.0f);
    }

private:
    double sr = 44100.0;
    juce::Random rng;

    // ---- looper state
    std::array<std::vector<float>, 2> lpBuf;
    int lpMask = 0, lpWrite = 0, lpStart = 0, lpLenS = 1;
    double lpBoundary = 0.0;
    bool lpActive = false, lpWasHeld = false;
    float lpAct = 0.0f;

    // ---- scatter state
    struct Grain { bool live = false; double pos = 0.0, speed = 1.0; int len = 1, age = 0; bool reverse = false; float panL = 1.0f, panR = 1.0f; };
    std::array<Grain, kMaxGrains> grains;
    std::array<std::vector<float>, 2> scBuf;
    int scMask = 0, scWrite = 0;
    double scNext = 0.0;

    // ---- auto-pan state
    std::vector<float> haasBuf;
    int haasMask = 0, haasWrite = 0;
    long long apLastCycle = -1;
    float apRandom = 0.0f, apSmooth = 0.0f;

    //==========================================================================
    // LOOPER: when engaged, loops the last Length of audio, locked to the beat grid.
    // The loop region ends on the most recent beat (or Length, if shorter), so
    // engaging off the beat still lands in time.
    void looper (float* const* ch, int numCh, int n, const LoopSettings& s, double ppq0, double ppqPerSample, double spb)
    {
        static const double lenBeats[] { 0.25, 0.5, 1.0, 2.0, 4.0, 8.0 };
        static const float speeds[] { 1.0f, -1.0f, 0.5f, 2.0f, -0.5f };
        const double L = lenBeats[juce::jlimit (0, 5, s.lpLen)];
        const float speed = speeds[juce::jlimit (0, 4, s.lpSpeed)];
        const int maxLen = lpMask - (int) (sr * 2.0);

        for (int i = 0; i < n; ++i)
        {
            const double ppq = ppq0 + ppqPerSample * i;

            // should the loop be playing right now?
            bool want = false;
            double autoBoundary = 0.0;
            if (s.lpOn)
            {
                if (s.lpTrig == 0) want = s.lpHold;
                else
                {
                    // auto: loop the end of every 2 bars, 4 bars, or the last beat of each bar
                    const double cycle = s.lpTrig == 1 ? 8.0 : (s.lpTrig == 2 ? 16.0 : 4.0);
                    const double startAt = s.lpTrig == 1 ? 4.0 : (s.lpTrig == 2 ? 12.0 : 3.0);
                    const double base = cycle * std::floor (ppq / cycle);
                    want = ppq - base >= startAt;
                    autoBoundary = base + startAt;
                }
            }

            if (want && ! lpActive)
            {
                // capture: region [boundary - L, boundary)
                const double q = juce::jmin (L, 1.0);
                lpBoundary = s.lpTrig == 0 ? q * std::floor (ppq / q) : autoBoundary;
                lpLenS = juce::jlimit (64, maxLen, (int) std::round (L * spb));
                const int back = (int) std::round ((ppq - lpBoundary) * spb) + lpLenS;
                lpStart = (lpWrite - juce::jmin (back, maxLen)) & lpMask;
                lpActive = true;
                uiLoopStart.store (lpStart);
                uiLoopLen.store (lpLenS);
            }
            else if (! want && lpActive && lpAct < 0.001f)
                lpActive = false;

            lpAct += 0.003f * ((want ? 1.0f : 0.0f) - lpAct);

            // record only while not looping, so the loop region stays intact
            if (! want)
            {
                for (int c = 0; c < 2; ++c) lpBuf[(size_t) c][(size_t) lpWrite] = ch[juce::jmin (c, numCh - 1)][i];
                lpWrite = (lpWrite + 1) & lpMask;
            }

            if (lpActive && lpAct > 1.0e-4f)
            {
                const double content = juce::jmax (0.0, (ppq - lpBoundary) * spb * std::abs (speed));
                const double rep = std::floor (content / lpLenS);
                double pos = content - rep * lpLenS;
                if (speed < 0.0f) pos = (double) lpLenS - 1.0 - pos;
                const float edge = juce::jmin (1.0f, (float) pos / 48.0f, ((float) lpLenS - (float) pos) / 48.0f);
                const float gain = std::pow (1.0f - 0.6f * s.lpFade, (float) rep) * juce::jmax (0.0f, edge);
                const double rp = (double) lpStart + pos;
                const int r0 = (int) std::floor (rp);
                const float fr = (float) (rp - r0);
                const float amt = lpAct * s.lpMix;
                for (int c = 0; c < numCh; ++c)
                {
                    const auto& b = lpBuf[(size_t) c];
                    const float a0 = b[(size_t) (r0 & lpMask)], a1 = b[(size_t) ((r0 + 1) & lpMask)];
                    const float wet = (a0 + fr * (a1 - a0)) * gain;
                    ch[c][i] += amt * (wet - ch[c][i]);
                }
                if (i == n - 1) uiLoopPos.store ((float) (pos / lpLenS));
            }
        }
        uiLoopActive.store (lpActive);
        uiLoopWrite.store (lpWrite);
        if (! lpActive) uiLoopLen.store (juce::jlimit (64, maxLen, (int) std::round (L * spb)));
    }

    //==========================================================================
    // SCATTER: granular. Grains are read from the last ~3 s with random position (Spray),
    // pitch (Pitch + Spread), direction (Reverse) and pan; FREEZE stops recording.
    void scatter (float* const* ch, int numCh, int n, const LoopSettings& s)
    {
        const int len = juce::jlimit (64, (int) (sr * 0.5), (int) (s.scSize * 0.001 * sr));
        const double interval = sr / juce::jmax (1.0f, s.scDensity);
        const float overlap = juce::jmax (1.0f, (float) len / (float) interval);
        const float norm = 1.0f / std::sqrt (overlap);
        const int spray = (int) (s.scSpray * 0.001 * sr);

        for (int i = 0; i < n; ++i)
        {
            if (! s.scFreeze)
            {
                for (int c = 0; c < 2; ++c) scBuf[(size_t) c][(size_t) scWrite] = ch[juce::jmin (c, numCh - 1)][i];
                scWrite = (scWrite + 1) & scMask;
            }

            scNext -= 1.0;
            if (scNext <= 0.0)
            {
                scNext += interval * (0.6 + 0.8 * rng.nextDouble());
                for (auto& g : grains)
                    if (! g.live)
                    {
                        const float st = s.scPitch + s.scSpread * (rng.nextFloat() * 2.0f - 1.0f);
                        g.speed = std::exp2 (st / 12.0f);
                        g.len = len;
                        g.age = 0;
                        g.reverse = rng.nextFloat() < s.scReverse;
                        // start far enough back that a fast grain never overtakes the write head
                        const int need = (int) (len * juce::jmax (1.0, g.speed)) + 8;
                        g.pos = (double) (scWrite - need - (spray > 0 ? rng.nextInt (spray) : 0));
                        const float pan = 0.5f + 0.45f * (rng.nextFloat() * 2.0f - 1.0f);
                        g.panL = std::sqrt (1.0f - pan) * 1.41f; g.panR = std::sqrt (pan) * 1.41f;
                        g.live = true;
                        break;
                    }
            }

            float wl = 0.0f, wr = 0.0f;
            for (auto& g : grains)
            {
                if (! g.live) continue;
                const float ph = (float) g.age / (float) g.len;
                const float win = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * ph);
                const double off = g.reverse ? (g.len - g.age) * g.speed : g.age * g.speed;
                const double rp = g.pos + off;
                const int r0 = (int) std::floor (rp);
                const float fr = (float) (rp - r0);
                const auto& bl = scBuf[0]; const auto& br = scBuf[1];
                const float l = bl[(size_t) (r0 & scMask)] + fr * (bl[(size_t) ((r0 + 1) & scMask)] - bl[(size_t) (r0 & scMask)]);
                const float r = br[(size_t) (r0 & scMask)] + fr * (br[(size_t) ((r0 + 1) & scMask)] - br[(size_t) (r0 & scMask)]);
                wl += l * win * g.panL;
                wr += r * win * g.panR;
                if (++g.age >= g.len) g.live = false;
            }
            wl *= norm; wr *= norm;
            ch[0][i] += s.scMix * (wl - ch[0][i]);
            if (numCh > 1) ch[1][i] += s.scMix * (wr - ch[1][i]);
        }

        // grain snapshot for the display: x = how far back it reads, y = pitch, a = window
        for (int k = 0; k < kMaxGrains; ++k)
        {
            const auto& g = grains[(size_t) k];
            if (! g.live) { uiGrainA[(size_t) k].store (0.0f); continue; }
            const double back = (double) ((scWrite - (int) g.pos) & scMask);
            uiGrainX[(size_t) k].store ((float) juce::jlimit (0.0, 1.0, back / (sr * 1.0)));
            uiGrainY[(size_t) k].store ((float) std::log2 (g.speed) / 2.0f);
            uiGrainA[(size_t) k].store (std::sin (juce::MathConstants<float>::pi * (float) g.age / (float) g.len));
        }
    }

    //==========================================================================
    // AUTO-PAN: tempo-synced pan or tremolo, plus a Haas delay for width
    void autopan (float* const* ch, int numCh, int n, const LoopSettings& s, double ppq0, double ppqPerSample)
    {
        const double beats = kLfoRateBeats[(size_t) juce::jlimit (0, 8, s.apRate)];
        const int haas = juce::jlimit (0, haasMask - 2, (int) (s.apHaas * 0.001f * (float) sr));
        float v = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            const double pos = (ppq0 + ppqPerSample * i) / beats;
            const auto cyc = (long long) std::floor (pos);
            if (cyc != apLastCycle) { apLastCycle = cyc; apRandom = rng.nextFloat() * 2.0f - 1.0f; }
            const float raw = lfoValue ((float) (pos - (double) cyc), s.apShape, apRandom);
            apSmooth += 0.02f * (raw - apSmooth);   // takes the click out of square and S&H
            v = apSmooth * s.apDepth;

            if (s.apMode == 0 && numCh > 1)
            {
                // equal-power pan
                const float p = 0.5f + 0.5f * v;
                const float gl = std::cos (p * juce::MathConstants<float>::halfPi) * 1.4142f;
                const float gr = std::sin (p * juce::MathConstants<float>::halfPi) * 1.4142f;
                ch[0][i] *= juce::jmin (1.0f, gl);
                ch[1][i] *= juce::jmin (1.0f, gr);
            }
            else
            {
                // tremolo: dips to (1 - depth) at the bottom of the wave
                const float g = 1.0f - s.apDepth * (0.5f - 0.5f * apSmooth);
                for (int c = 0; c < numCh; ++c) ch[c][i] *= g;
            }

            if (haas > 0 && numCh > 1)
            {
                haasBuf[(size_t) haasWrite] = ch[1][i];
                ch[1][i] = haasBuf[(size_t) ((haasWrite - haas) & haasMask)];
                haasWrite = (haasWrite + 1) & haasMask;
            }
        }
        uiPan.store (s.apMode == 0 ? v : apSmooth);
    }
};
} // namespace rip
