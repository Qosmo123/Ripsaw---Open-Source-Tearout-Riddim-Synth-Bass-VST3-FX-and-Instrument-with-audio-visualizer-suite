#pragma once
#include <juce_opengl/juce_opengl.h>
#include <juce_dsp/juce_dsp.h>
#include "PluginProcessor.h"
#include "Theme.h"

//==============================================================================
// The centrepiece: a GPU-raymarched, floating mass of dark metallic goo that the audio moves.
// It is always one connected object: it stretches, sags and pulls out lobes, but never splits.
//
// One fragment shader draws it at the display's native pixel resolution, so it is
// as sharp on a 4K screen as the screen allows.
//   bass      -> it stretches, swells and the drip sags      mids  -> the lobes reach further
//   highs     -> soft bumps on the skin                      hits  -> it snaps outward and flashes
//   LFO 1/2   -> drag the lobes around                       riser -> it grows and glows
//   spectrum  -> glowing floor
// Drag to orbit it, double-click to recentre.
//==============================================================================
class LiquidGL : public juce::Component, private juce::OpenGLRenderer
{
public:
    explicit LiquidGL (RipsawAudioProcessor& p) : proc (p)
    {
        setOpaque (true);
        for (int i = 0; i < fftSize; ++i)
            window[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) (fftSize - 1));

        context.setRenderer (this);
        context.setContinuousRepainting (true);
        context.setComponentPaintingEnabled (false);
        context.setSwapInterval (1);
        context.attachTo (*this);
    }

    ~LiquidGL() override { context.detach(); }

    // Called on the message thread when the theme or layout changes.
    // corners: backdrop colour behind each corner (TL, TR, BL, BR) for the rounded mask.
    void setTheme (const Theme& t, const std::array<juce::Colour, 4>& corners)
    {
        Look l;
        auto put = [] (float* dst, juce::Colour c) { dst[0] = c.getFloatRed(); dst[1] = c.getFloatGreen(); dst[2] = c.getFloatBlue(); };
        put (l.c[0], t.dump); put (l.c[1], t.rug); put (l.c[2], t.pump); put (l.c[3], t.holoCyan); put (l.c[4], t.holoPurple);
        put (l.bg, t.bg); put (l.ink, t.ink);
        for (size_t i = 0; i < 4; ++i) put (l.corner[i], corners[i]);
        l.dark = t.dark ? 1.0f : 0.0f;
        l.scan = t.scanlines ? 1.0f : 0.0f;
        l.radius = t.radius;
        l.glow = t.glow;
        backdrop = t.bg;
        const juce::SpinLock::ScopedLockType lock (lookLock);
        look = l;
    }

    bool hasFailed() const noexcept { return failed.load(); }
    void shutdown() { context.detach(); }

    void paint (juce::Graphics& g) override { g.fillAll (backdrop); } // only seen until the first GL frame
    // drag to orbit the form, double-click to recentre
    void mouseDown (const juce::MouseEvent&) override { dragYaw = camYaw.load(); dragPitch = camPitch.load(); }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        camYaw.store (dragYaw + (float) e.getDistanceFromDragStartX() * 0.008f);
        camPitch.store (juce::jlimit (-1.2f, 1.2f, dragPitch + (float) e.getDistanceFromDragStartY() * 0.008f));
    }
    void mouseDoubleClick (const juce::MouseEvent&) override { camYaw.store (0.0f); camPitch.store (0.0f); }

private:
    struct Look
    {
        float c[5][3] {}, bg[3] {}, ink[3] {}, corner[4][3] {};
        float dark = 1.0f, scan = 0.0f, radius = 16.0f, glow = 1.0f;
    };

    static constexpr int GW = 256, GH = 128;        // ripple tank
    static constexpr int DW = 512;                 // data texture width (row 0 waveform, row 1 spectrum)
    static constexpr int fftOrder = 11, fftSize = 1 << fftOrder;

    void addMouseDrop (const juce::MouseEvent& e)
    {
        if (getWidth() <= 0 || getHeight() <= 0) return;
        mouseX.store ((float) e.x / (float) getWidth());
        mouseY.store ((float) e.y / (float) getHeight());
        mousePending.store (true);
    }

    void drop (int cx, int cy, float amount, int radius = 3)
    {
        for (int dy = -radius; dy <= radius; ++dy)
            for (int dx = -radius; dx <= radius; ++dx)
            {
                const int x = cx + dx, y = cy + dy;
                if (x < 1 || y < 1 || x >= GW - 1 || y >= GH - 1) continue;
                cur[(size_t) (y * GW + x)] += amount * std::exp (-2.0f * (float) (dx * dx + dy * dy) / (float) (radius * radius));
            }
    }

    //==========================================================================
    void analyse()
    {
        const int mask = RipsawAudioProcessor::vizSize - 1;
        const int w = proc.vizWrite.load (std::memory_order_relaxed);
        const float sr = (float) proc.uiSampleRate.load();

        // ---- spectrum
        for (int i = 0; i < fftSize; ++i)
            fftData[(size_t) i] = proc.vizBuffer[(size_t) ((w - fftSize + i) & mask)] * window[(size_t) i];
        std::fill (fftData.begin() + fftSize, fftData.end(), 0.0f);
        fft.performFrequencyOnlyForwardTransform (fftData.data());

        float bass = 0.0f, mid = 0.0f, high = 0.0f;
        int nb = 0, nm = 0, nh = 0;
        for (int i = 0; i < DW; ++i)
        {
            const float norm = (float) i / (float) (DW - 1);
            const float f = 30.0f * std::pow (16000.0f / 30.0f, norm);
            const float bin = f * (float) fftSize / sr;
            const int b0 = juce::jlimit (1, fftSize / 2 - 2, (int) bin);
            const float fr = juce::jlimit (0.0f, 1.0f, bin - (float) b0);
            const float mag = fftData[(size_t) b0] + fr * (fftData[(size_t) b0 + 1] - fftData[(size_t) b0]);
            const float db = juce::Decibels::gainToDecibels (mag / ((float) fftSize * 0.25f), -100.0f) + 3.0f * std::log2 (f / 1000.0f);
            const float target = juce::jlimit (0.0f, 1.0f, juce::jmap (db, -66.0f, 3.0f, 0.0f, 1.0f));
            auto& s = data[(size_t) (DW + i)];
            s += (target > s ? 0.55f : 0.12f) * (target - s);
            if (f < 160.0f)       { bass += s; ++nb; }
            else if (f < 2200.0f) { mid += s; ++nm; }
            else                  { high += s; ++nh; }
        }
        auto ease = [] (float& v, float target) { v += (target > v ? 0.35f : 0.035f) * (target - v); };
        ease (energy[0], nb > 0 ? juce::jmin (1.0f, 1.7f * bass / (float) nb) : 0.0f);
        ease (energy[1], nm > 0 ? juce::jmin (1.0f, 1.7f * mid / (float) nm) : 0.0f);
        ease (energy[2], nh > 0 ? juce::jmin (1.0f, 1.9f * high / (float) nh) : 0.0f);

        const float peak = juce::jmin (1.0f, juce::jmax (proc.uiOutPeak[0].load(), proc.uiOutPeak[1].load()));
        ease (energy[3], peak);

        // ---- waveform: ~85 ms, locked to a rising zero crossing so it stands still
        constexpr int span = 4096, stride = span / DW;
        int start = w - span - 16;
        for (int back = 0; back < 2048; ++back)
        {
            const float a = proc.vizBuffer[(size_t) ((start - back - 1) & mask)];
            const float b = proc.vizBuffer[(size_t) ((start - back) & mask)];
            if (a <= 0.0f && b > 0.0f) { start -= back; break; }
        }
        for (int i = 0; i < DW; ++i)
        {
            const float v = juce::jlimit (-1.0f, 1.0f, proc.vizBuffer[(size_t) ((start + i * stride) & mask)]);
            data[(size_t) i] += 0.6f * (v - data[(size_t) i]);
        }

        // ---- transients throw drops into the tank
        // a hit sends one wide ring out from the centre (never more than a few per second)
        if (ringCooldown > 0) --ringCooldown;
        else if (peak > avgPeak * 1.45f + 0.04f)
        {
            hitImpulse = juce::jmax (hitImpulse, juce::jmin (1.0f, 0.4f + peak));   // kicks the jelly spring
            ringPending = true;
            ringAmount = 0.5f + 0.9f * peak;
            ringCooldown = 12;
        }
        avgPeak = avgPeak * 0.86f + peak * 0.14f;
    }

    void simulate (double dt)
    {
        simTime += dt;
        int steps = 0;
        while (simTime >= 1.0 / 60.0 && steps < 4)
        {
            simTime -= 1.0 / 60.0;
            ++steps;

            // a steady swell rolls in from the left edge; bass makes it taller
            const float rise = juce::jlimit (0.0f, 1.0f, proc.uiRise.load());
            wavePhase += 0.16f + 0.35f * rise;   // waves come faster as a riser builds
            if (wavePhase > 6.2831853f) wavePhase -= 6.2831853f;
            const float push = (0.010f + 0.15f * energy[0] + 0.04f * energy[3] + 0.10f * rise) * std::sin (wavePhase);
            for (int y = 1; y < GH - 1; ++y)
            {
                cur[(size_t) (y * GW + 1)] += push;
                cur[(size_t) (y * GW + 2)] += push * 0.6f;
            }

            if (ringPending)
            {
                ringPending = false;
                drop (GW / 2, GH / 2, ringAmount, 10);
            }

            if (mousePending.exchange (false))
                drop ((int) (mouseX.load() * (float) (GW - 1)), (int) (mouseY.load() * (float) (GH - 1)), 1.2f, 8);

            // three wave-equation steps per tick so waves cross the tank in a few seconds
            for (int iter = 0; iter < 3; ++iter)
            {
                for (int y = 1; y < GH - 1; ++y)
                    for (int x = 1; x < GW - 1; ++x)
                    {
                        const auto i = (size_t) (y * GW + x);
                        const float lap = cur[i - 1] + cur[i + 1] + cur[i - (size_t) GW] + cur[i + (size_t) GW] - 4.0f * cur[i];
                        next[i] = (2.0f * cur[i] - prev[i] + 0.24f * lap) * 0.995f;
                    }
                std::swap (prev, cur);
                std::swap (cur, next);
            }
        }
        if (steps == 4) simTime = 0.0;
    }

    //==========================================================================
    void newOpenGLContextCreated() override
    {
        using namespace juce::gl;

        static const char* vertexSrc = R"(
            attribute vec2 aPos;
            varying vec2 vUv;
            void main()
            {
                vUv = aPos * 0.5 + 0.5;
                gl_Position = vec4 (aPos, 0.0, 1.0);
            })";

        static const char* fragmentSrc = R"(
            varying vec2 vUv;
            uniform vec2 uRes;
            uniform float uTime;
            uniform vec4 uAudio;   // bass, mid, high, level
            uniform vec4 uMod;     // lfo1, lfo2, gate, glow
            uniform vec4 uFx;      // hit pulse, camera yaw, camera pitch, unused
            uniform float uRise;   // riser progress 0..1
            uniform vec4 uGoo;     // goo time, unused...
            uniform vec3 uC0; uniform vec3 uC1; uniform vec3 uC2; uniform vec3 uC3; uniform vec3 uC4;
            uniform vec3 uBg; uniform vec3 uInk;
            uniform vec3 uK0; uniform vec3 uK1; uniform vec3 uK2; uniform vec3 uK3;
            uniform vec3 uStyle;   // dark, scanlines, corner radius in pixels
            uniform sampler2D uData;

            float hash (vec2 p)
            {
                p = fract (p * vec2 (123.34, 456.21));
                p += dot (p, p + 45.32);
                return fract (p.x * p.y);
            }
            float hash3 (vec3 p)
            {
                p = fract (p * 0.3183099 + 0.1);
                p *= 17.0;
                return fract (p.x * p.y * p.z * (p.x + p.y + p.z));
            }
            float noise3 (vec3 x)
            {
                vec3 i = floor (x), f = fract (x);
                f = f * f * f * (f * (f * 6.0 - 15.0) + 10.0);
                return mix (mix (mix (hash3 (i), hash3 (i + vec3 (1.0, 0.0, 0.0)), f.x),
                                 mix (hash3 (i + vec3 (0.0, 1.0, 0.0)), hash3 (i + vec3 (1.0, 1.0, 0.0)), f.x), f.y),
                            mix (mix (hash3 (i + vec3 (0.0, 0.0, 1.0)), hash3 (i + vec3 (1.0, 0.0, 1.0)), f.x),
                                 mix (hash3 (i + vec3 (0.0, 1.0, 1.0)), hash3 (i + vec3 (1.0, 1.0, 1.0)), f.x), f.y), f.z);
            }
            float fbm3 (vec3 p)
            {
                float a = 0.5, s = 0.0;
                for (int i = 0; i < 3; i++) { s += a * noise3 (p); p = p * 2.02 + vec3 (11.3, 5.7, 3.1); a *= 0.5; }
                return s / 0.875;
            }
            mat2 rot (float a) { float c = cos (a), s = sin (a); return mat2 (c, -s, s, c); }
            float smin (float a, float b, float k)
            {
                float h = clamp (0.5 + 0.5 * (b - a) / k, 0.0, 1.0);
                return mix (b, a, h) - k * h * (1.0 - h);
            }
            vec3 pal (float t)
            {
                t = fract (t) * 5.0;
                vec3 c = mix (uC0, uC1, clamp (t, 0.0, 1.0));
                c = mix (c, uC2, clamp (t - 1.0, 0.0, 1.0));
                c = mix (c, uC3, clamp (t - 2.0, 0.0, 1.0));
                c = mix (c, uC4, clamp (t - 3.0, 0.0, 1.0));
                c = mix (c, uC0, clamp (t - 4.0, 0.0, 1.0));
                return c;
            }
            float spec (float x) { return texture2D (uData, vec2 (x, 0.75)).r; }

            // ---- one floating mass of dark, slimy goo (always a single connected object).
            // Every input arrives spring-smoothed from the CPU, so nothing here ever jumps:
            // it morphs through a slowly flowing domain warp, and drips stretch down and snap back.
            float map (vec3 p)
            {
                float t = uGoo.x;                 // goo time: integrated on the CPU, speeds up a little with the music
                p.y -= 0.30 + 0.05 * sin (t * 0.7);   // it hovers, high enough for the drips to hang below

                // a slow twist around the vertical axis; LFO 1 leans into it
                p.xz = rot ((0.22 * sin (t * 0.3) + 0.30 * uMod.x) * p.y) * p.xz;

                // squash and stretch. The hit spring swings both ways, so a hit stretches it and then it
                // wobbles back through a squash, like jelly.
                float st = clamp (0.12 * sin (t * 0.5) + 0.70 * uAudio.x + 0.55 * uFx.x + 0.20 * uRise, -0.35, 1.3);
                vec3 q = p;
                q.y /= 1.0 + 0.5 * st;
                q.xz *= 1.0 + 0.25 * st;

                // flowing domain warp: the whole shape slowly melts from one form into the next
                vec3 wq = q * 0.85;
                vec3 warp = vec3 (noise3 (wq + vec3 (0.0, t * 0.23, 0.0)),
                                  noise3 (wq + vec3 (5.2, -t * 0.19, 1.3)),
                                  noise3 (wq + vec3 (2.1, 7.3, t * 0.21))) - 0.5;
                q += warp * (0.60 + 0.55 * uAudio.y + 0.25 * uFx.x);

                float r = 0.62 + 0.20 * uAudio.x + 0.10 * uFx.x + 0.08 * uRise;
                float d = length (q) - r;

                // lobes that slowly bulge out and are pulled back in, always attached
                for (int i = 0; i < 3; i++)
                {
                    float fi = float (i);
                    float a = t * 0.28 + fi * 2.0944 + uMod.x * 0.8;
                    float reach = 0.42 + 0.20 * sin (t * 0.45 + fi * 2.1) + 0.40 * uAudio.y + 0.15 * uFx.x;
                    vec3 c = vec3 (cos (a), 0.25 * sin (a * 1.3 + fi) + 0.30 * uMod.y, sin (a)) * reach;
                    d = smin (d, length (q - c) - 0.28, 0.62);
                }

                // drips: three tendrils hang from the underside, each on its own slow cycle.
                // They ooze down, the neck thins and the bulb at the tip swells, then they snap back up.
                for (int i = 0; i < 3; i++)
                {
                    float fi = float (i);
                    float ph = fract (t * 0.085 + fi * 0.37);
                    float grow = smoothstep (0.0, 0.82, ph);
                    float snap = smoothstep (0.82, 1.0, ph);
                    float len = (0.25 + 0.95 * grow * grow + 0.45 * uAudio.x) * (1.0 - snap);
                    float ang = fi * 2.1 + 0.9 + 0.15 * sin (t * 0.2 + fi);
                    vec3 top = vec3 (0.32 * cos (ang), -0.32, 0.32 * sin (ang));
                    vec3 tip = top + vec3 (0.07 * sin (t * 0.7 + fi * 3.0), -len, 0.07 * cos (t * 0.6 + fi * 2.0));
                    vec3 pa = q - top, ba = tip - top;
                    float h = clamp (dot (pa, ba) / max (dot (ba, ba), 1e-4), 0.0, 1.0);
                    float neck = mix (0.17, 0.045 + 0.05 * (1.0 - grow), smoothstep (0.0, 0.7, h));
                    float rad = neck + 0.12 * smoothstep (0.65, 1.0, h) * (0.55 + 0.45 * grow) * (1.0 - snap);
                    d = smin (d, length (pa - ba * h) - rad, 0.24);
                }

                // gentle, low-frequency flow over the skin (no fine chatter)
                d += (fbm3 (q * 1.25 + vec3 (0.0, -t * 0.32, t * 0.1)) - 0.5) * (0.10 + 0.22 * uAudio.y + 0.10 * uRise);

                // highs raise soft, slowly sliding bumps
                float sp = noise3 (q * 2.8 + vec3 (0.0, -t * 0.45, 0.0));
                d -= sp * sp * (0.004 + 0.12 * uAudio.z);

                return d * 0.5;
            }

            // what the metal reflects: a dark studio with hard-edged light panels in the theme colours
            vec3 env (vec3 d)
            {
                float az = atan (d.z, d.x);
                vec3 c = mix (uBg * 0.85, vec3 (0.015, 0.02, 0.03) + uBg * 0.12, uStyle.x);

                // soft coloured sky above, faint coloured floor below
                c += mix (uC3, uC4, 0.5 + 0.5 * sin (az + uTime * 0.05)) * 0.20 * smoothstep (-0.1, 1.0, d.y);
                c += uC2 * 0.10 * smoothstep (0.0, -1.0, d.y);

                // overhead softbox with a crisp edge: the main white highlight
                float box = smoothstep (0.60, 0.68, d.y) * smoothstep (0.80, 0.60, abs (sin (az * 0.5 + 0.5)));
                c += vec3 (1.0, 0.98, 0.96) * box * 2.8;

                // tall strip lights either side, and a low warm kicker
                float stripA = smoothstep (0.13, 0.07, abs (sin (az - 1.0))) * smoothstep (-0.25, -0.05, d.y) * smoothstep (0.58, 0.40, d.y);
                c += uC3 * stripA * 2.2;
                float stripB = smoothstep (0.10, 0.05, abs (sin (az + 0.7))) * smoothstep (-0.55, -0.35, d.y) * smoothstep (0.30, 0.10, d.y);
                c += uC0 * stripB * 1.7;
                float stripC = smoothstep (0.08, 0.04, abs (sin (az * 0.5 + 2.2))) * smoothstep (-0.1, 0.1, d.y) * smoothstep (0.5, 0.3, d.y);
                c += uC4 * stripC * 1.5;

                // thin bright horizon
                c += pal (0.55 + 0.15 * az / 3.14159) * exp (-d.y * d.y * 70.0) * 0.9;
                return c;
            }

            void main()
            {
                vec2 uv = vUv;
                vec2 p = (uv - 0.5) * vec2 (uRes.x / uRes.y, 1.0);
                float S = uRes.y / 400.0;
                float dark = uStyle.x;

                // ---- backdrop: deep gradient with a soft light behind the form
                vec3 col = mix (uBg * mix (1.0, 0.28, dark), uBg * mix (0.97, 0.80, dark), uv.y);
                col += pal (0.68 + uTime * 0.004) * (0.20 + 0.25 * uRise + 0.35 * uAudio.w) * exp (-dot (p, p) * 2.2) * mix (0.4, 1.0, dark);

                // drifting motes that catch the highs
                vec2 gp = p * 14.0 + vec2 (0.0, -uTime * 0.07);
                vec2 gi = floor (gp), gf = fract (gp) - 0.5;
                float star = hash (gi);
                vec2 so = vec2 (hash (gi + 3.7), hash (gi + 9.1)) - 0.5;
                float mote = smoothstep (0.07, 0.0, length (gf - so * 0.6)) * step (0.88, star);
                col += pal (star * 3.0) * mote * (0.18 + 1.6 * uAudio.z) * (0.5 + 0.5 * sin (uTime * 0.7 + star * 40.0));

                // spectrum: a glowing floor along the bottom edge
                float spv = spec (uv.x) * 0.34;
                float fill = smoothstep (spv + 0.004, spv - 0.004, uv.y);
                float edge = exp (-abs (uv.y - spv) * uRes.y / (4.0 * S)) * step (0.012, spv);
                col += pal (uv.x * 0.55) * (fill * 0.24 * (1.0 - uv.y / 0.38) + edge * 0.5) * mix (0.6, 1.0, uMod.w);

                // soft pool of light underneath with gentle caustic ripples on hits/bass
                float under = exp (-(p.x * p.x * 8.0 + (p.y + 0.43) * (p.y + 0.43) * 380.0));
                float caustic = 0.5 + 0.5 * cos (length (p - vec2 (0.0, -0.43)) * 28.0 - uTime * 2.2 - 6.0 * uFx.x);
                col *= 1.0 - 0.5 * under * dark;
                col += pal (0.55) * under * (0.16 + 0.9 * uAudio.x + 0.6 * uFx.x);
                col += pal (0.58) * under * caustic * (0.22 * uAudio.x + 0.48 * uFx.x);

                // ---- camera (drag to orbit)
                vec3 ro = vec3 (0.0, 0.0, -4.1);
                vec3 rd = normalize (vec3 (p, 1.3));
                ro.yz = rot (uFx.z) * ro.yz;  rd.yz = rot (uFx.z) * rd.yz;
                ro.xz = rot (uFx.y) * ro.xz;  rd.xz = rot (uFx.y) * rd.xz;

                // ---- raymarch, inside a bounding sphere only
                float halo = 0.0, tt = 0.0, nearest = 10.0;
                bool hit = false;
                float b = dot (ro, rd);
                float disc = b * b - (dot (ro, ro) - 3.0 * 3.0);
                if (disc > 0.0)
                {
                    float sq = sqrt (disc);
                    float tEnd = -b + sq;
                    tt = max (-b - sq, 0.0);
                    for (int i = 0; i < 90; i++)
                    {
                        float d = map (ro + rd * tt);
                        nearest = min (nearest, d / tt);
                        halo += exp (-max (d, 0.0) * 7.5) * 0.015;
                        if (d < 0.0012 * tt) { hit = true; break; }
                        tt += d;
                        if (tt > tEnd) break;
                    }
                }

                vec3 surf = vec3 (0.0);
                float cover = 0.0;
                if (hit)
                {
                    vec3 pos = ro + rd * tt;
                    float eps = max (0.0018, 1.6 / uRes.y);          // finer normals on high-resolution screens
                    vec2 k = vec2 (1.0, -1.0) * eps;
                    vec3 n = normalize (k.xyy * map (pos + k.xyy) + k.yyx * map (pos + k.yyx)
                                      + k.yxy * map (pos + k.yxy) + k.xxx * map (pos + k.xxx));
                    float nv = max (dot (n, -rd), 0.0);
                    float fres = pow (1.0 - nv, 4.0);
                    float ao = 1.0 - 0.6 * clamp ((0.22 - map (pos + n * 0.22) / 0.6) * 3.0, 0.0, 1.0);

                    // polished liquid metal: almost pure reflection with subtle chromatic dispersion on Fresnel rim
                    vec3 refDir = reflect (rd, n);
                    vec3 dispAxis = normalize (cross (refDir, vec3 (0.0, 1.0, 0.1)) + vec3 (1e-4));
                    float dispAmt = (0.012 + 0.025 * uAudio.z + 0.02 * uFx.x) * fres;
                    vec3 refl = vec3 (env (normalize (refDir + dispAxis * dispAmt)).r,
                                      env (refDir).g,
                                      env (normalize (refDir - dispAxis * dispAmt)).b);
                    // dark gunmetal goo: the body stays near-black, the light lives in the reflections
                    vec3 tint = mix (vec3 (0.10, 0.11, 0.13), pal (0.5 + 0.2 * n.y + 0.15 * n.x), 0.05 + 0.22 * uAudio.w);
                    surf = refl * tint * (0.25 + 1.65 * fres);
                    surf += vec3 (0.012, 0.014, 0.018) * (0.5 + 0.5 * n.y);
                    // wet sheen: a tight, bright glint from the key light, the way slime catches light
                    vec3 key = normalize (vec3 (-0.5, 0.75, -0.4));
                    float glint = pow (max (dot (refDir, key), 0.0), 220.0);
                    float sheen = pow (max (dot (refDir, key), 0.0), 24.0);
                    surf += vec3 (1.0, 0.98, 0.96) * (glint * 2.2 + sheen * 0.10);
                    // subsurface electric core glow pulsing through thin drip necks
                    float sss = clamp (0.55 - abs (map (pos + rd * 0.25)) * 4.5, 0.0, 1.0);
                    surf += mix (uC2, uC4, 0.5 + 0.5 * n.y) * pow (sss, 2.0) * (0.14 + 0.55 * uAudio.x + 0.70 * uFx.x + 0.35 * uRise);
                    // thin oily film at glancing angles, like light on water
                    surf += pal (fres * 1.3 + n.x * 0.3 + uTime * 0.01) * fres * (0.12 + 0.52 * uAudio.w);
                    surf += uC4 * pow (1.0 - nv, 5.0) * (0.24 + 0.62 * uAudio.w + 0.52 * uFx.x);   // coloured rim so the black shape reads
                    surf *= ao;
                    surf *= 1.0 + 0.55 * uFx.x + 0.3 * uRise;          // flash on every hit, glow as a riser builds
                    if (dark < 0.5) surf = mix (surf, surf * 0.6 + uBg * 0.2, 0.3);
                    cover = 1.0;
                }
                else
                {
                    // anti-aliased silhouette mist on near-misses so 4K edges stay silky
                    float edgeMist = smoothstep (0.012, 0.0012, nearest);
                    col += uC4 * edgeMist * (0.15 + 0.35 * uAudio.w + 0.25 * uRise);
                    cover = 0.0;
                }
                col = mix (col, surf, cover);

                // glow hugging the silhouette
                col += pal (0.62 + uMod.x * 0.08) * halo * (0.30 + 1.6 * uAudio.w + 1.2 * uFx.x + 0.8 * uRise)
                       * mix (0.25, 1.0, dark) * mix (0.5, 1.0, uMod.w) * (1.0 - 0.6 * cover);

                // gate dims the scene between chops
                col *= 0.80 + 0.20 * uMod.z;

                // vignette + filmic roll-off on dark themes
                vec2 c2 = uv - 0.5;
                col *= 1.0 - dot (c2, c2) * 0.9 * dark;
                col = mix (clamp (col, 0.0, 1.0), 1.0 - exp (-col * 1.5), dark);

                if (uStyle.y > 0.5)
                    col *= 0.76 + 0.24 * step (0.5, fract (gl_FragCoord.y / 3.0));

                // dither away banding
                col += (hash (gl_FragCoord.xy + fract (uTime)) - 0.5) / 255.0;

                // rounded corners blended into the backdrop, with a hairline border
                vec2 pp = uv * uRes, hs = uRes * 0.5;
                float r = uStyle.z;
                vec2 qd = abs (pp - hs) - (hs - vec2 (r));
                float sd = length (max (qd, 0.0)) + min (max (qd.x, qd.y), 0.0) - r;
                vec3 behind = mix (mix (uK2, uK3, uv.x), mix (uK0, uK1, uv.x), uv.y);
                col = mix (col, mix (col, mix (uInk, vec3 (1.0), dark), 0.28), smoothstep (-2.0, -1.0, sd));
                col = mix (col, behind, smoothstep (-0.75, 0.75, sd));

                gl_FragColor = vec4 (col, 1.0);
            })";

        auto sh = std::make_unique<juce::OpenGLShaderProgram> (context);
        if (sh->addVertexShader (juce::OpenGLHelpers::translateVertexShaderToV3 (vertexSrc))
            && sh->addFragmentShader (juce::OpenGLHelpers::translateFragmentShaderToV3 (fragmentSrc))
            && sh->link())
        {
            shader = std::move (sh);
        }
        else
        {
            DBG (sh->getLastError());
            failed.store (true);
            return;
        }

        // soft halo bloom pass when drawing to screen
        static const char* blitSrc = R"(
            varying vec2 vUv;
            uniform sampler2D uTex;
            uniform vec2 uRes;
            void main()
            {
                vec3 c = texture2D (uTex, vUv).rgb;
                vec2 tx = 1.0 / max (uRes, vec2 (1.0));
                vec3 glw = vec3 (0.0);
                for (int i = 0; i < 8; i++)
                {
                    float a = float (i) * 2.3999632;
                    float r = mix (2.5, 7.5, float (i) / 7.0);
                    vec3 s = texture2D (uTex, vUv + vec2 (cos (a), sin (a)) * tx * r).rgb;
                    float l = dot (s, vec3 (0.2126, 0.7152, 0.0722));
                    glw += s * smoothstep (0.55, 1.15, l);
                }
                c += (glw / 8.0) * 0.32;
                gl_FragColor = vec4 (clamp (c, 0.0, 1.0), 1.0);
            })";
        auto bl = std::make_unique<juce::OpenGLShaderProgram> (context);
        if (bl->addVertexShader (juce::OpenGLHelpers::translateVertexShaderToV3 (vertexSrc))
            && bl->addFragmentShader (juce::OpenGLHelpers::translateFragmentShaderToV3 (blitSrc))
            && bl->link())
            blit = std::move (bl);

        while (glGetError() != GL_NO_ERROR) {}

        static const GLfloat quad[] { -1.0f, -1.0f, 1.0f, -1.0f, -1.0f, 1.0f, 1.0f, 1.0f };
        glGenBuffers (1, &vbo);
        glBindBuffer (GL_ARRAY_BUFFER, vbo);
        glBufferData (GL_ARRAY_BUFFER, sizeof (quad), quad, GL_STATIC_DRAW);
        glBindBuffer (GL_ARRAY_BUFFER, 0);

        auto makeTexture = [] (GLuint& tex, int w, int h)
        {
            glGenTextures (1, &tex);
            glBindTexture (GL_TEXTURE_2D, tex);
            glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glPixelStorei (GL_UNPACK_ALIGNMENT, 1);
            glTexImage2D (GL_TEXTURE_2D, 0, GL_R32F, w, h, 0, GL_RED, GL_FLOAT, nullptr);
        };
        makeTexture (rippleTex, GW, GH);
        makeTexture (dataTex, DW, 2);
        glBindTexture (GL_TEXTURE_2D, 0);

        if (glGetError() != GL_NO_ERROR)
            failed.store (true); // float textures unavailable: the editor falls back to the CPU scope

        lastTime = juce::Time::getMillisecondCounterHiRes() * 0.001;
    }

    void renderOpenGL() override
    {
        using namespace juce::gl;

        const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
        const double dt = juce::jlimit (0.0, 0.1, now - lastTime);
        lastTime = now;
        time += dt;

        Look l;
        {
            const juce::SpinLock::ScopedLockType lock (lookLock);
            l = look;
        }

        if (shader == nullptr || failed.load())
        {
            juce::OpenGLHelpers::clear (juce::Colour::fromFloatRGBA (l.bg[0], l.bg[1], l.bg[2], 1.0f));
            return;
        }

        analyse();

        // ---- everything that moves the goo goes through a spring, so it flows instead of jumping.
        // Slightly under-damped springs give the jelly wobble; a hit kicks the pulse spring's velocity.
        {
            const float lfo1 = juce::jlimit (-1.0f, 1.0f, proc.uiLfoValue.load());
            const float lfo2 = juce::jlimit (-1.0f, 1.0f, proc.uiLfo2Value.load());
            const float gate = juce::jlimit (0.0f, 1.0f, proc.uiGateLevel.load());
            const float rise = juce::jlimit (0.0f, 1.0f, proc.uiRise.load());
            if (hitImpulse > 0.0f) { sPulse.v += 5.0f * hitImpulse; hitImpulse = 0.0f; }
            const int subs = juce::jmax (1, (int) std::ceil (dt * 240.0));
            const float h = (float) dt / (float) subs;
            for (int s = 0; s < subs; ++s)
            {
                sBass.step (energy[0], h, 26.0f, 6.5f);
                sMid.step (energy[1], h, 12.0f, 5.0f);
                sHigh.step (energy[2], h, 16.0f, 7.0f);
                sLevel.step (energy[3], h, 20.0f, 8.0f);
                sPulse.step (0.0f, h, 30.0f, 3.8f);
                sLfo1.step (lfo1, h, 5.0f, 4.2f);
                sLfo2.step (lfo2, h, 5.0f, 4.2f);
                sGate.step (gate, h, 25.0f, 10.0f);
                sRise.step (rise, h, 8.0f, 5.5f);
            }
            gooTime += dt * (0.33 + 0.22 * juce::jlimit (0.0f, 1.0f, sLevel.x) + 0.15 * sRise.x);
        }

        // ---- adaptive resolution: if frames run slow, render the goo smaller and scale it up
        frameAvg = frameAvg * 0.9 + dt * 0.1;
        if ((scaleTimer += dt) > 1.0)
        {
            scaleTimer = 0.0;
            if (frameAvg > 0.028 && renderScale > 0.70f) renderScale = juce::jmax (0.70f, renderScale * 0.88f);
            else if (frameAvg < 0.020 && renderScale < 1.0f) renderScale = juce::jmin (1.0f, renderScale * 1.08f);
        }

        GLint vp[4] {};
        glGetIntegerv (GL_VIEWPORT, vp);
        const int fw = juce::jmax (1, (int) ((float) vp[2] * renderScale)), fh = juce::jmax (1, (int) ((float) vp[3] * renderScale));
        if (fbo.getWidth() != fw || fbo.getHeight() != fh)
            fbo.initialise (context, fw, fh);
        const bool useFbo = fbo.isValid() && blit != nullptr;
        if (useFbo)
        {
            fbo.makeCurrentRenderingTarget();
            glViewport (0, 0, fw, fh);
        }
        const float W = (float) (useFbo ? fw : juce::jmax (1, vp[2])), H = (float) (useFbo ? fh : juce::jmax (1, vp[3]));

        glDisable (GL_DEPTH_TEST);
        glDisable (GL_BLEND);
        shader->use();

        shader->setUniform ("uRes", W, H);
        shader->setUniform ("uTime", (GLfloat) std::fmod (time, 3600.0));
        shader->setUniform ("uGoo", (GLfloat) std::fmod (gooTime, 3600.0), 0.0f, 0.0f, 0.0f);
        shader->setUniform ("uAudio", juce::jlimit (0.0f, 1.2f, sBass.x), juce::jlimit (0.0f, 1.2f, sMid.x),
                            juce::jlimit (0.0f, 1.2f, sHigh.x), juce::jlimit (0.0f, 1.2f, sLevel.x));
        shader->setUniform ("uRise", juce::jlimit (0.0f, 1.0f, sRise.x));
        shader->setUniform ("uMod", juce::jlimit (-1.2f, 1.2f, sLfo1.x), juce::jlimit (-1.2f, 1.2f, sLfo2.x),
                            juce::jlimit (0.0f, 1.0f, sGate.x), juce::jlimit (0.0f, 1.0f, l.glow));
        static const char* names[] { "uC0", "uC1", "uC2", "uC3", "uC4" };
        for (int i = 0; i < 5; ++i) shader->setUniform (names[i], l.c[i][0], l.c[i][1], l.c[i][2]);
        shader->setUniform ("uBg", l.bg[0], l.bg[1], l.bg[2]);
        shader->setUniform ("uInk", l.ink[0], l.ink[1], l.ink[2]);
        static const char* corners[] { "uK0", "uK1", "uK2", "uK3" };
        for (int i = 0; i < 4; ++i) shader->setUniform (corners[i], l.corner[i][0], l.corner[i][1], l.corner[i][2]);
        const float pxPerUnit = getHeight() > 0 ? H / (float) getHeight() : 1.0f;
        shader->setUniform ("uStyle", l.dark, l.scan, l.radius * pxPerUnit);

        shader->setUniform ("uFx", juce::jlimit (-0.6f, 1.2f, sPulse.x), camYaw.load() + (float) std::fmod (time * 0.035, 6.283185307), camPitch.load(), 0.0f);
        glPixelStorei (GL_UNPACK_ALIGNMENT, 1);

        glActiveTexture (GL_TEXTURE1);
        glBindTexture (GL_TEXTURE_2D, dataTex);
        glTexSubImage2D (GL_TEXTURE_2D, 0, 0, 0, DW, 2, GL_RED, GL_FLOAT, data.data());
        shader->setUniform ("uData", 1);

        const auto pos = (GLuint) juce::jmax (0, (int) glGetAttribLocation (shader->getProgramID(), "aPos"));
        glBindBuffer (GL_ARRAY_BUFFER, vbo);
        glVertexAttribPointer (pos, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
        glEnableVertexAttribArray (pos);
        glDrawArrays (GL_TRIANGLE_STRIP, 0, 4);
        glDisableVertexAttribArray (pos);
        glBindTexture (GL_TEXTURE_2D, 0);
        glActiveTexture (GL_TEXTURE0);
        glBindTexture (GL_TEXTURE_2D, 0);

        // ---- upscale the goo frame to the screen with linear filtering
        if (useFbo)
        {
            fbo.releaseAsRenderingTarget();
            glViewport (vp[0], vp[1], vp[2], vp[3]);
            blit->use();
            glActiveTexture (GL_TEXTURE0);
            glBindTexture (GL_TEXTURE_2D, fbo.getTextureID());
            glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            blit->setUniform ("uTex", 0);
            blit->setUniform ("uRes", (GLfloat) juce::jmax (1, vp[2]), (GLfloat) juce::jmax (1, vp[3]));
            const auto bpos = (GLuint) juce::jmax (0, (int) glGetAttribLocation (blit->getProgramID(), "aPos"));
            glVertexAttribPointer (bpos, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
            glEnableVertexAttribArray (bpos);
            glDrawArrays (GL_TRIANGLE_STRIP, 0, 4);
            glDisableVertexAttribArray (bpos);
            glBindTexture (GL_TEXTURE_2D, 0);
        }
        glBindBuffer (GL_ARRAY_BUFFER, 0);
    }

    void openGLContextClosing() override
    {
        using namespace juce::gl;
        shader.reset();
        blit.reset();
        fbo.release();
        if (vbo != 0) glDeleteBuffers (1, &vbo);
        if (rippleTex != 0) glDeleteTextures (1, &rippleTex);
        if (dataTex != 0) glDeleteTextures (1, &dataTex);
        vbo = rippleTex = dataTex = 0;
    }

    //==========================================================================
    RipsawAudioProcessor& proc;
    juce::OpenGLContext context;
    std::unique_ptr<juce::OpenGLShaderProgram> shader;
    GLuint vbo = 0, rippleTex = 0, dataTex = 0;
    std::atomic<bool> failed { false };

    juce::SpinLock lookLock;
    Look look;
    juce::Colour backdrop { 0xff0a0f26 };

    std::vector<float> cur = std::vector<float> ((size_t) (GW * GH), 0.0f), prev = cur, next = cur;
    std::array<float, 2 * DW> data {};
    juce::dsp::FFT fft { fftOrder };
    std::array<float, fftSize> window {};
    std::array<float, 2 * fftSize> fftData {};
    float energy[4] {};
    float avgPeak = 0.0f, wavePhase = 0.0f, ringAmount = 0.0f, hitImpulse = 0.0f;

    // damped springs: x follows the target with momentum (k = stiffness, c = damping)
    struct Spring
    {
        float x = 0.0f, v = 0.0f;
        void step (float target, float dt, float k, float c) noexcept { v += (k * (target - x) - c * v) * dt; x += v * dt; }
    };
    Spring sBass, sMid, sHigh, sLevel, sPulse, sLfo1, sLfo2, sGate, sRise;
    double gooTime = 0.0, frameAvg = 1.0 / 60.0, scaleTimer = 0.0;
    float renderScale = 1.0f;
    std::unique_ptr<juce::OpenGLShaderProgram> blit;
    juce::OpenGLFrameBuffer fbo;
    std::atomic<float> camYaw { 0.0f }, camPitch { 0.0f };
    float dragYaw = 0.0f, dragPitch = 0.0f;
    bool ringPending = false;
    int ringCooldown = 0;
    juce::Random rnd;
    double time = 0.0, lastTime = 0.0, simTime = 0.0;

    std::atomic<float> mouseX { 0.5f }, mouseY { 0.5f };
    std::atomic<bool> mousePending { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LiquidGL)
};
