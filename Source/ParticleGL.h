#pragma once
#include <juce_opengl/juce_opengl.h>
#include <juce_dsp/juce_dsp.h>
#include "Theme.h"

//==============================================================================
// Where a visualizer gets its audio from. The plugin feeds it the processed
// output; the standalone app feeds it a sound-card input.
struct VizFeed
{
    virtual ~VizFeed() = default;
    virtual const float* ring() const = 0;   // mono history
    virtual int ringSize() const = 0;        // power of two
    virtual int writePos() const = 0;
    virtual double sampleRate() const = 0;
    virtual float lfo1() const { return 0.0f; }
    virtual float lfo2() const { return 0.0f; }
    virtual float rise() const { return 0.0f; }
};

//==============================================================================
// Organic particle visualizer. Tens of thousands of particles are pulled into
// flowers, portals, ribbons and blooms, morph between them, and are pushed
// around by the music. Rendered on the GPU at the display's native resolution
// with motion trails and bloom.
//   bass       -> forms swell              mids  -> turbulence, ribbon twist
//   highs      -> sparkle and particle size
//   hits       -> particles burst outward  spectrum -> petals / ring bumps by frequency
//   LFO 1 / 2  -> rotate and squash the form (plugin only)
// Click: next form. Double-click: calls onDoubleClick (pop-out / full screen).
//==============================================================================
class ParticleGL : public juce::Component, private juce::OpenGLRenderer
{
public:
    enum Form { AutoForm = 0, FlowerForm, PortalForm, RibbonForm, BloomForm };
    enum Palette { Iridescent = 0, ThemeColours, NeonRose, GoldNebula, Cycle, FirstGradient };
    static constexpr int kNumPalettes = 17;
    static constexpr int kNumTypes = 10;
    static juce::StringArray formNames()    { return { "Auto", "Flower", "Portal", "Ribbon", "Bloom", "Galaxy", "Lotus", "Knot", "Sphere", "Helix", "Tunnel" }; }
    static juce::StringArray paletteNames() { return { "Iridescent", "Theme", "Neon Rose", "Gold Nebula", "Cycle", "Ember", "Ocean", "Aurora",
                                                       "Toxic", "Vaporwave", "Blood Moon", "Glacier", "Royal", "Sunset", "Bioluminescent", "Silver", "Rainbow" }; }

    ParticleGL (VizFeed& f, int particleCount = 60000) : feed (f), N (particleCount)
    {
        setOpaque (true);
        juce::Random r (1234);
        auto alloc = [this] (std::vector<float>& v) { v.assign ((size_t) N, 0.0f); };
        for (auto* v : { &U, &V, &W, &px, &py, &vx, &vy }) alloc (*v);
        verts.assign ((size_t) N * 7, 0.0f);
        for (int i = 0; i < N; ++i)
        {
            U[(size_t) i] = r.nextFloat(); V[(size_t) i] = r.nextFloat(); W[(size_t) i] = r.nextFloat();
            const float a = r.nextFloat() * 6.2831853f, d = std::sqrt (r.nextFloat()) * 0.9f;
            px[(size_t) i] = d * std::cos (a); py[(size_t) i] = d * std::sin (a);
        }
        for (int i = 0; i < fftSize; ++i)
            window[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) (fftSize - 1));
        cur = makeForm (0);

        context.setRenderer (this);
        context.setContinuousRepainting (true);
        context.setComponentPaintingEnabled (false);
        context.setSwapInterval (1);
        context.attachTo (*this);
    }

    ~ParticleGL() override { context.detach(); }

    // message thread
    void setTheme (const Theme& t, const std::array<juce::Colour, 4>& corners, float radius)
    {
        Look l;
        auto put = [] (float* d, juce::Colour c) { d[0] = c.getFloatRed(); d[1] = c.getFloatGreen(); d[2] = c.getFloatBlue(); };
        put (l.c[0], t.dump); put (l.c[1], t.rug); put (l.c[2], t.pump); put (l.c[3], t.holoCyan); put (l.c[4], t.holoPurple);
        put (l.bg, t.dark ? t.bg : juce::Colour (0xff0b0b10));
        put (l.ink, t.ink);
        for (size_t i = 0; i < 4; ++i) put (l.corner[i], corners[i]);
        l.radius = radius;
        l.scan = t.scanlines ? 1.0f : 0.0f;
        const juce::SpinLock::ScopedLockType lock (lookLock);
        look = l;
    }
    void setForm (int f)      { formSetting.store (juce::jlimit (0, kNumTypes, f)); }
    void setPalette (int p)   { paletteSetting.store (juce::jlimit (0, kNumPalettes - 1, p)); }
    void nextForm()           { nextRequest.store (true); }
    bool hasFailed() const    { return failed.load(); }

    std::function<void()> onDoubleClick;

    void paint (juce::Graphics& g) override { g.fillAll (juce::Colours::black); }
    void mouseDown (const juce::MouseEvent& e) override { updatePtr (e, true); }
    void mouseDrag (const juce::MouseEvent& e) override { updatePtr (e, true); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        ptrActive.store (false);
        if (e.getNumberOfClicks() == 1 && ! e.mouseWasDraggedSinceMouseDown()) nextForm();
    }
    void mouseDoubleClick (const juce::MouseEvent&) override { if (onDoubleClick) onDoubleClick(); }

private:
    struct Look
    {
        float c[5][3] {}, bg[3] { 0.03f, 0.03f, 0.05f }, ink[3] { 1, 1, 1 }, corner[4][3] {};
        float radius = 16.0f, scan = 0.0f;
    };

    struct FormState
    {
        int type = 0;                         // 0 flower 1 portal 2 ribbon 3 bloom 4 galaxy 5 lotus 6 knot 7 sphere 8 helix 9 tunnel
        float k = 6.0f, seed = 0.0f;          // flower petals
        float m = 6.0f, n1 = 1.0f, n2 = 1.0f, n3 = 1.0f, norm = 1.0f; // bloom superformula
        float hueShift = 0.0f;
    };

    static constexpr int fftOrder = 11, fftSize = 1 << fftOrder, bands = 128;

    //==========================================================================
    FormState makeForm (int type)
    {
        FormState f;
        f.type = type;
        f.seed = rnd.nextFloat() * 6.2831853f;
        f.hueShift = rnd.nextFloat();
        static const float petals[] { 5.0f, 6.0f, 7.0f, 8.0f, 10.0f, 12.0f };
        f.k = petals[rnd.nextInt (6)];
        static const float ms[] { 3.0f, 4.0f, 5.0f, 6.0f, 7.0f, 8.0f, 12.0f };
        f.m = ms[rnd.nextInt (7)];
        f.n1 = 0.3f + rnd.nextFloat() * 1.7f;
        f.n2 = 0.3f + rnd.nextFloat() * 2.2f;
        f.n3 = 0.3f + rnd.nextFloat() * 2.2f;
        float mx = 1.0e-3f;
        for (int i = 0; i < 128; ++i) mx = juce::jmax (mx, superformula (f, 6.2831853f * (float) i / 128.0f));
        f.norm = 1.0f / mx;
        return f;
    }

    static float superformula (const FormState& f, float th)
    {
        const float a = std::pow (std::abs (std::cos (f.m * th * 0.25f)), f.n2);
        const float b = std::pow (std::abs (std::sin (f.m * th * 0.25f)), f.n3);
        return juce::jmin (4.0f, std::pow (a + b + 1.0e-6f, -1.0f / f.n1));
    }

    float specAt (float u) const
    {
        const float m = u < 0.5f ? u * 2.0f : (1.0f - u) * 2.0f;   // mirrored, so shapes stay symmetric
        const float pos = m * (float) (bands - 1);
        const int i = juce::jlimit (0, bands - 2, (int) pos);
        return spectrum[(size_t) i] + (pos - (float) i) * (spectrum[(size_t) i + 1] - spectrum[(size_t) i]);
    }

    // where particle i wants to be for this form, plus its colour position and brightness
    void target (const FormState& f, int i, float aspect, float& x, float& y, float& hue, float& br) const
    {
        const float u = U[(size_t) i], v = V[(size_t) i], w = W[(size_t) i];
        const float t = time, bass = energy[0], mid = energy[1], high = energy[2];
        const float swell = 1.0f + 0.45f * bass + 0.25f * riseNow;
        const float rot = lfo1Now * 0.35f;

        switch (f.type)
        {
            case 0: // FLOWER: layered rose petals around a glowing core
            {
                if (w < 0.10f)
                {
                    const float th = u * 6.2831853f + t * 0.2f;
                    const float r = (0.12f + 0.02f * (v - 0.5f)) * (1.0f + 0.5f * bass);
                    x = r * std::cos (th); y = r * std::sin (th);
                    hue = 0.48f; br = 1.4f;
                    return;
                }
                const int layer = juce::jmin (2, (int) (v * 3.0f));
                const float dir = (layer & 1) ? -1.0f : 1.0f;
                const float th = u * 6.2831853f + dir * t * 0.05f + (float) layer * 3.14159f / f.k + rot;
                const float petal = std::pow (std::abs (std::cos (0.5f * f.k * th)), 0.75f);
                const bool edge = w > 0.42f;
                const float fill = edge ? 1.0f : std::sqrt ((w - 0.10f) / 0.32f);
                const float R = (0.34f + 0.24f * (float) layer) * swell * (1.0f + 0.45f * specAt (u));
                const float r = R * (0.30f + 0.70f * petal) * fill;
                x = r * std::cos (th); y = r * std::sin (th);
                hue = 0.80f + 0.08f * (float) layer + 0.20f * petal + f.hueShift * 0.3f;
                br = edge ? 1.0f : 0.45f;
                return;
            }
            case 1: // PORTAL: a ring with a star at its heart, in a field of dust
            {
                if (w < 0.62f)
                {
                    const float th = u * 6.2831853f + t * 0.03f + rot;
                    const float r = 0.68f * swell + (v - 0.5f) * (0.05f + 0.10f * mid) + 0.10f * specAt (u);
                    x = r * std::cos (th); y = r * std::sin (th);
                    hue = 0.08f + 0.06f * v; br = 1.0f + 0.4f * high;
                }
                else if (w < 0.70f)
                {
                    const int arm = juce::jmin (3, (int) (v * 4.0f));
                    const float ang = (float) arm * 1.5707963f + 0.7853982f + t * 0.02f + rot;
                    const float len = std::pow (u, 2.4f) * 0.36f * (1.0f + 0.8f * bass);
                    const float jit = (w - 0.66f) * 0.06f;
                    x = len * std::cos (ang) - jit * std::sin (ang); y = len * std::sin (ang) + jit * std::cos (ang);
                    hue = 0.10f; br = 1.6f;
                }
                else
                {
                    x = (u * 2.0f - 1.0f) * aspect * 1.05f + 0.03f * std::sin (t * 0.10f + v * 20.0f);
                    y = (v * 2.0f - 1.0f) * 1.05f + 0.03f * std::cos (t * 0.08f + u * 17.0f);
                    hue = 0.62f + 0.1f * w; br = 0.55f + 1.2f * high * w;
                }
                return;
            }
            case 2: // RIBBON: folding iridescent sheets
            {
                const bool second = w > 0.55f;
                const float s = u, q = v;
                const float ph = f.seed + (second ? 2.4f : 0.0f);
                float cx = (s - 0.5f) * 2.0f * aspect;
                const float cy = 0.30f * std::sin (2.6f * s * 3.14159f + t * 0.30f + ph) + 0.13f * std::sin (6.3f * s + t * 0.55f + ph);
                const float twist = 2.4f * s * 3.14159f + t * 0.40f * (1.0f + mid) + ph;
                const float width = 0.32f * (1.0f + 0.6f * bass + 0.2f * riseNow);
                const float off = (q - 0.5f) * width;
                cx += off * std::sin (twist) * 0.45f;
                x = cx;
                y = (cy + off * std::cos (twist)) * (second ? -0.85f : 1.0f) + (second ? 0.08f : 0.0f);
                y *= 1.0f + 0.25f * lfo2Now;
                hue = 0.5f + 0.35f * std::cos (twist) + 0.25f * q + (second ? 0.3f : 0.0f);
                br = 0.45f + 0.8f * std::abs (std::sin (twist));
                return;
            }
            case 3: // BLOOM: organic superformula shapes in nested layers
            {
                const int layer = juce::jmin (3, (int) (v * 4.0f));
                const float dir = (layer & 1) ? -1.0f : 1.0f;
                const float th = u * 6.2831853f + dir * t * 0.04f + rot;
                const float r0 = superformula (f, th) * f.norm;
                const bool edge = w > 0.35f;
                const float fill = edge ? 1.0f : std::sqrt (w / 0.35f);
                const float r = r0 * (0.20f + 0.16f * (float) layer) * swell * (1.0f + 0.35f * specAt (u)) * fill;
                x = r * std::cos (th); y = r * std::sin (th);
                hue = f.hueShift + 0.15f * (float) layer + 0.3f * r0;
                br = edge ? 1.0f : 0.4f;
                return;
            }
            case 4: // GALAXY: spiral arms around a bright core
            {
                const int arms = 2 + (int) f.k % 3;
                const int arm = juce::jmin (arms - 1, (int) (v * (float) arms));
                const float r = std::pow (u, 0.55f) * 0.9f * swell;
                const float th = (float) arm * 6.2831853f / (float) arms + r * 5.0f + t * 0.10f + rot + (w - 0.5f) * 0.7f * (1.0f - r);
                const float rr = r * (1.0f + 0.3f * specAt (u));
                x = rr * std::cos (th);
                y = rr * std::sin (th) * 0.82f;
                hue = 0.62f - 0.45f * r + f.hueShift * 0.2f;
                br = 0.35f + 0.9f * (1.0f - r);
                return;
            }
            case 5: // LOTUS: overlapping circles in two rings of petals
            {
                const int petal = juce::jmin (7, (int) (v * 8.0f));
                const bool inner = w < 0.4f;
                const float a = (float) petal * 0.7853982f + (inner ? 0.3927f : 0.0f) + t * (inner ? -0.05f : 0.05f) + rot;
                const float R = (inner ? 0.17f : 0.29f) * swell * (1.0f + 0.35f * specAt (u));
                const float th = u * 6.2831853f;
                x = R * std::cos (a) + R * std::cos (th);
                y = R * std::sin (a) + R * std::sin (th);
                hue = 0.85f + 0.06f * (float) petal / 8.0f + (inner ? 0.2f : 0.0f) + f.hueShift * 0.2f;
                br = inner ? 0.8f : 1.0f;
                return;
            }
            case 6: // KNOT: a rotating 3D torus knot
            {
                const float P = f.k <= 6.0f ? 2.0f : 3.0f, Q = P == 2.0f ? 3.0f : 5.0f;
                const float s = u * 6.2831853f;
                const float rr = 0.42f + 0.18f * std::cos (Q * s);
                const float sc = swell * (1.0f + 0.25f * specAt (u));
                const float X = (rr * std::cos (P * s) + (v - 0.5f) * 0.05f) * sc;
                const float Z = (rr * std::sin (P * s) + (w - 0.5f) * 0.05f) * sc;
                const float Y = (0.20f * std::sin (Q * s) + (v - w) * 0.03f) * sc;
                float depth;
                project (X, Y, Z, x, y, depth);
                hue = u + f.hueShift;
                br = 0.55f + 0.7f * juce::jlimit (0.0f, 1.0f, 0.5f - depth);
                return;
            }
            case 7: // SPHERE: a rotating 3D sphere whose surface bulges with the spectrum
            {
                const float z = 1.0f - 2.0f * ((float) i + 0.5f) / (float) N;
                const float rad = std::sqrt (juce::jmax (0.0f, 1.0f - z * z));
                const float th = (float) i * 2.3999632f;
                const float R = 0.58f * swell * (1.0f + 0.45f * specAt (std::abs (z) * 0.5f));
                float depth;
                project (rad * std::cos (th) * R, z * R, rad * std::sin (th) * R, x, y, depth);
                hue = 0.55f + 0.3f * z + f.hueShift;
                br = depth < 0.0f ? 1.0f : 0.3f;
                return;
            }
            case 8: // HELIX: a turning double helix across the screen
            {
                const float s = u;
                const float X = (s - 0.5f) * 2.0f * aspect * 0.85f;
                const float ang = s * 18.0f + t * 0.9f + f.seed;
                const float R = 0.28f * swell * (1.0f + 0.4f * specAt (s));
                float Y, Z;
                int strand = 0;
                if (w > 0.85f)
                {
                    // rungs: particles spread between the two strands at regular steps
                    const float sq = std::floor (s * 36.0f) / 36.0f;
                    const float a2 = sq * 18.0f + t * 0.9f + f.seed;
                    const float k = v * 2.0f - 1.0f;
                    x = (sq - 0.5f) * 2.0f * aspect * 0.85f;
                    Y = R * std::cos (a2) * k;
                    Z = R * std::sin (a2) * k;
                    strand = 2;
                }
                else
                {
                    const float sign = w < 0.425f ? 1.0f : -1.0f;
                    strand = sign > 0.0f ? 0 : 1;
                    x = X;
                    Y = sign * R * std::cos (ang) + (v - 0.5f) * 0.02f;
                    Z = sign * R * std::sin (ang);
                }
                const float persp = 1.0f / (1.0f + Z * 0.8f);
                y = Y * persp * (1.0f + 0.25f * lfo2Now);
                hue = s * 0.8f + (float) strand * 0.33f + f.hueShift;
                br = (strand == 2 ? 0.6f : 1.0f) * (0.55f + 0.6f * juce::jlimit (0.0f, 1.0f, 0.5f - Z * 2.0f));
                return;
            }
            default: // TUNNEL: rings flying towards you
            {
                const int ring = juce::jmin (13, (int) (v * 14.0f));
                float z = (float) ring / 14.0f - t * 0.12f * (1.0f + bass);
                z -= std::floor (z);
                const float th = u * 6.2831853f + (float) ring * 0.3f + rot;
                const float r = juce::jmin (2.0f, 0.09f / (z + 0.08f)) * (1.0f + 0.3f * specAt (u)) * (1.0f + 0.15f * bass);
                x = r * std::cos (th);
                y = r * std::sin (th);
                hue = (float) ring / 14.0f + f.hueShift;
                br = juce::jlimit (0.0f, 1.0f, z * 8.0f) * (1.0f - z) * 1.6f;
                return;
            }
        }
    }

    // rotate (yaw then pitch, angles set once per frame) and project with a little perspective
    void project (float X, float Y, float Z, float& x, float& y, float& depth) const
    {
        const float x1 = X * cyaw + Z * syaw, z1 = -X * syaw + Z * cyaw;
        const float y1 = Y * cpit - z1 * spit, z2 = Y * spit + z1 * cpit;
        const float persp = 1.0f / (1.0f + z2 * 0.45f);
        x = x1 * persp;
        y = y1 * persp;
        depth = z2;
    }

    static float trailFor (int type) { return (type == 2 || type == 4 || type == 9) ? 0.90f : (type == 6 || type == 8 ? 0.85f : 0.80f); }

    void colour (int palette, const Look& l, float hue, float& r, float& g, float& b) const
    {
        hue -= std::floor (hue);
        switch (palette)
        {
            case Iridescent:
            {
                const float k = 6.2831853f * hue;
                r = 0.55f + 0.45f * std::cos (k);
                g = 0.55f + 0.45f * std::cos (k - 2.094f);
                b = 0.55f + 0.45f * std::cos (k - 4.189f);
                return;
            }
            case ThemeColours:
            {
                const float tt = hue * 5.0f;
                const int i = juce::jmin (4, (int) tt), j = (i + 1) % 5;
                const float f = tt - (float) i;
                r = l.c[i][0] + f * (l.c[j][0] - l.c[i][0]);
                g = l.c[i][1] + f * (l.c[j][1] - l.c[i][1]);
                b = l.c[i][2] + f * (l.c[j][2] - l.c[i][2]);
                return;
            }
            case NeonRose:
            {
                const float tt = 0.5f + 0.5f * std::sin (6.2831853f * hue);
                r = 1.00f + tt * (0.12f - 1.00f);
                g = 0.22f + tt * (0.92f - 0.22f);
                b = 0.45f + tt * (0.85f - 0.45f);
                return;
            }
            case GoldNebula:
            {
                float tt = 0.5f + 0.5f * std::cos (6.2831853f * hue);
                tt *= tt;
                r = 0.16f + tt * (1.00f - 0.16f);
                g = 0.32f + tt * (0.72f - 0.32f);
                b = 1.00f + tt * (0.28f - 1.00f);
                return;
            }
            case Cycle:
            {
                // drift through the gradient themes, 18 s each, cross-fading over the last third
                const float pos = std::fmod (time / 18.0f, (float) (kNumPalettes - FirstGradient));
                const int a = (int) pos;
                const float f = juce::jlimit (0.0f, 1.0f, (pos - (float) a - 0.66f) / 0.34f), s = f * f * (3.0f - 2.0f * f);
                float r2, g2, b2;
                colour (FirstGradient + a, l, hue, r, g, b);
                colour (FirstGradient + (a + 1) % (kNumPalettes - FirstGradient), l, hue, r2, g2, b2);
                r += s * (r2 - r); g += s * (g2 - g); b += s * (b2 - b);
                return;
            }
            default:
            {
                // gradient themes: four colours around the hue circle, smoothly blended
                static const float stops[][4][3] {
                    { { 0.55f, 0.03f, 0.05f }, { 1.00f, 0.30f, 0.05f }, { 1.00f, 0.72f, 0.18f }, { 1.00f, 0.95f, 0.75f } },  // Ember
                    { { 0.02f, 0.15f, 0.55f }, { 0.05f, 0.55f, 0.80f }, { 0.25f, 0.95f, 0.90f }, { 0.85f, 1.00f, 1.00f } },  // Ocean
                    { { 0.15f, 1.00f, 0.50f }, { 0.10f, 0.75f, 0.90f }, { 0.55f, 0.30f, 1.00f }, { 1.00f, 0.40f, 0.80f } },  // Aurora
                    { { 0.70f, 1.00f, 0.10f }, { 0.25f, 1.00f, 0.40f }, { 0.70f, 0.20f, 1.00f }, { 0.95f, 0.95f, 0.20f } },  // Toxic
                    { { 1.00f, 0.40f, 0.85f }, { 0.60f, 0.35f, 1.00f }, { 0.25f, 0.90f, 1.00f }, { 1.00f, 0.75f, 0.55f } },  // Vaporwave
                    { { 0.85f, 0.05f, 0.10f }, { 0.45f, 0.02f, 0.12f }, { 1.00f, 0.40f, 0.35f }, { 1.00f, 0.82f, 0.75f } },  // Blood Moon
                    { { 0.90f, 0.97f, 1.00f }, { 0.50f, 0.78f, 1.00f }, { 0.75f, 0.70f, 1.00f }, { 0.55f, 1.00f, 0.95f } },  // Glacier
                    { { 1.00f, 0.78f, 0.30f }, { 0.55f, 0.25f, 1.00f }, { 1.00f, 0.95f, 0.85f }, { 0.85f, 0.30f, 0.55f } },  // Royal
                    { { 1.00f, 0.25f, 0.55f }, { 1.00f, 0.50f, 0.15f }, { 1.00f, 0.85f, 0.35f }, { 0.50f, 0.25f, 0.85f } },  // Sunset
                    { { 0.10f, 0.95f, 0.85f }, { 0.10f, 0.55f, 0.75f }, { 0.20f, 0.30f, 1.00f }, { 0.60f, 1.00f, 0.50f } },  // Bioluminescent
                    { { 0.95f, 0.96f, 1.00f }, { 0.55f, 0.60f, 0.72f }, { 0.80f, 0.84f, 0.95f }, { 0.40f, 0.44f, 0.55f } },  // Silver
                };
                const int idx = palette - FirstGradient;
                if (idx >= (int) (sizeof (stops) / sizeof (stops[0])))
                {
                    // Rainbow: full-saturation hue wheel
                    const float k = 6.2831853f * hue;
                    r = juce::jlimit (0.0f, 1.0f, 0.5f + 0.6f * std::cos (k));
                    g = juce::jlimit (0.0f, 1.0f, 0.5f + 0.6f * std::cos (k - 2.094f));
                    b = juce::jlimit (0.0f, 1.0f, 0.5f + 0.6f * std::cos (k - 4.189f));
                    return;
                }
                const float tt = hue * 4.0f;
                const int i = juce::jmin (3, (int) tt), j = (i + 1) & 3;
                float f = tt - (float) i;
                f = f * f * (3.0f - 2.0f * f);
                const auto& A = stops[idx][i]; const auto& B = stops[idx][j];
                r = A[0] + f * (B[0] - A[0]); g = A[1] + f * (B[1] - A[1]); b = A[2] + f * (B[2] - A[2]);
                return;
            }
        }
    }

    //==========================================================================
    void analyse (double dt)
    {
        const float* ring = feed.ring();
        const int mask = feed.ringSize() - 1;
        const int w = feed.writePos();
        const float sr = (float) feed.sampleRate();

        for (int i = 0; i < fftSize; ++i)
            fftData[(size_t) i] = ring[(size_t) ((w - fftSize + i) & mask)] * window[(size_t) i];
        std::fill (fftData.begin() + fftSize, fftData.end(), 0.0f);
        fft.performFrequencyOnlyForwardTransform (fftData.data());

        float sum[3] {};
        int cnt[3] {};
        for (int b = 0; b < bands; ++b)
        {
            const float f = 30.0f * std::pow (16000.0f / 30.0f, (float) b / (float) (bands - 1));
            const int bin = juce::jlimit (1, fftSize / 2 - 1, (int) (f * (float) fftSize / sr));
            const float db = juce::Decibels::gainToDecibels (fftData[(size_t) bin] / ((float) fftSize * 0.25f), -100.0f) + 3.0f * std::log2 (f / 1000.0f);
            const float target = juce::jlimit (0.0f, 1.0f, juce::jmap (db, -62.0f, 3.0f, 0.0f, 1.0f));
            auto& s = spectrum[(size_t) b];
            s += (target > s ? 0.5f : 0.10f) * (target - s);
            const int grp = f < 160.0f ? 0 : (f < 2200.0f ? 1 : 2);
            sum[grp] += s; ++cnt[grp];
        }
        auto ease = [] (float& v, float target) { v += (target > v ? 0.35f : 0.06f) * (target - v); };
        for (int g = 0; g < 3; ++g) ease (energy[g], cnt[g] > 0 ? juce::jmin (1.0f, 1.6f * sum[g] / (float) cnt[g]) : 0.0f);

        float peak = 0.0f;
        for (int i = 0; i < 1024; ++i) peak = juce::jmax (peak, std::abs (ring[(size_t) ((w - 1024 + i) & mask)]));
        peak = juce::jmin (1.0f, peak);
        ease (energy[3], peak);

        // transients become a one-shot outward burst
        hit = 0.0f;
        if (hitCooldown > 0.0) hitCooldown -= dt;
        else if (peak > avgPeak * 1.45f + 0.04f)
        {
            hit = 0.6f + 1.2f * peak;
            hitCooldown = 0.12;
        }
        avgPeak = avgPeak * 0.88f + peak * 0.12f;
        hitEnv = juce::jmax (hitEnv * std::exp ((float) -dt * 5.0f), juce::jmin (1.0f, hit));

        lfo1Now = juce::jlimit (-1.0f, 1.0f, feed.lfo1());
        lfo2Now = juce::jlimit (-1.0f, 1.0f, feed.lfo2());
        riseNow = juce::jlimit (0.0f, 1.0f, feed.rise());
    }

    void step (float dt, float aspect, const Look& l)
    {
        time += dt;
        formTime += dt;

        // form changes: fixed choice, auto cycle, or a click
        const int setting = formSetting.load();
        if (morph >= 1.0f)
        {
            const bool next = nextRequest.exchange (false);
            if (setting != AutoForm && cur.type != setting - 1)       startMorph (setting - 1);
            else if (next)                                              startMorph (setting == AutoForm ? (cur.type + 1) % kNumTypes : cur.type);
            else if (setting == AutoForm && formTime > 24.0f)          startMorph ((cur.type + 1) % kNumTypes);
        }
        if (morph < 1.0f)
        {
            morph = juce::jmin (1.0f, morph + dt / 2.8f);
            if (morph >= 1.0f) cur = nxt;
        }
        const float m = morph * morph * (3.0f - 2.0f * morph);
        const bool morphing = morph < 1.0f;

        const int palette = paletteSetting.load();
        const float mid = energy[1], high = energy[2], level = energy[3];
        const float k = 13.0f, damp = std::exp (-dt * 5.0f);
        const float turb = 0.05f + 1.1f * mid + 0.4f * riseNow;
        const float burst = hit;
        const float glow = 0.55f + 0.9f * level + 0.4f * riseNow;
        const float alphaBase = 0.15f * juce::jlimit (0.4f, 1.6f, 60000.0f / (float) N);
        const float yaw = time * 0.22f + lfo1Now * 0.4f, pitchA = 0.45f + 0.3f * lfo2Now;
        const float cy = std::cos (yaw), sy = std::sin (yaw), cp = std::cos (pitchA), sp = std::sin (pitchA);
        cyaw = cy; syaw = sy; cpit = cp; spit = sp;
        const bool dragOn = ptrActive.load();
        const float pxCur = ptrX.load() * aspect, pyCur = ptrY.load();

        for (int i = 0; i < N; ++i)
        {
            float tx, ty, hue, br;
            target (cur, i, aspect, tx, ty, hue, br);
            if (morphing)
            {
                float bx, by, bh, bb;
                target (nxt, i, aspect, bx, by, bh, bb);
                tx += m * (bx - tx); ty += m * (by - ty); hue += m * (bh - hue); br += m * (bb - br);
            }

            auto& x = px[(size_t) i];
            auto& y = py[(size_t) i];
            auto& u = vx[(size_t) i];
            auto& v = vy[(size_t) i];
            const float fx = std::sin (y * 3.1f + time * 0.7f) + 0.5f * std::sin (y * 7.3f - time * 1.1f + x * 2.0f);
            const float fy = std::cos (x * 2.9f - time * 0.6f) + 0.5f * std::cos (x * 6.1f + time * 0.9f - y * 1.7f);
            u = (u + ((tx - x) * k + fx * turb) * dt) * damp;
            v = (v + ((ty - y) * k + fy * turb) * dt) * damp;
            if (dragOn)
            {
                const float dx = pxCur - x, dy = pyCur - y;
                const float d2 = dx * dx + dy * dy + 0.02f;
                if (d2 < 0.85f)
                {
                    const float pull = 12.0f / (d2 * 5.0f + 0.15f) * dt;
                    u += (dx * 0.65f - dy * 1.35f) * pull;
                    v += (dy * 0.65f + dx * 1.35f) * pull;
                }
            }
            if (burst > 0.0f)
            {
                const float len = std::sqrt (x * x + y * y) + 1.0e-3f;
                const float kick = burst * (0.4f + W[(size_t) i]);
                u += x / len * kick; v += y / len * kick;
            }
            x += u * dt; y += v * dt;

            float r, g, b;
            colour (palette, l, hue, r, g, b);
            const float speed = juce::jmin (1.0f, std::sqrt (u * u + v * v) * 0.6f);
            const float a = alphaBase * br * glow * (1.0f + 1.2f * speed);
            float* o = verts.data() + (size_t) i * 7;
            o[0] = x; o[1] = y;
            o[2] = (r + speed * (1.0f - r) * 0.5f) * a;
            o[3] = (g + speed * (1.0f - g) * 0.5f) * a;
            o[4] = (b + speed * (1.0f - b) * 0.5f) * a;
            o[5] = 1.0f;
            o[6] = 1.1f + 0.8f * br + 1.8f * high * W[(size_t) i] * W[(size_t) i];
        }
        trailKeep = morphing ? trailFor (cur.type) * (1.0f - m) + trailFor (nxt.type) * m : trailFor (cur.type);
    }

    void startMorph (int type)
    {
        nxt = makeForm (type);
        morph = 0.0f;
        formTime = 0.0f;
    }

    //==========================================================================
    void newOpenGLContextCreated() override
    {
        using namespace juce::gl;

        static const char* quadVS = R"(
            attribute vec2 aPos;
            varying vec2 vUv;
            void main() { vUv = aPos * 0.5 + 0.5; gl_Position = vec4 (aPos, 0.0, 1.0); })";

        static const char* solidFS = R"(
            uniform vec4 uCol;
            void main() { gl_FragColor = uCol; })";

        static const char* pointVS = R"(
            attribute vec2 aPos;
            attribute vec4 aCol;
            attribute float aSize;
            uniform vec2 uScale;
            uniform float uPx;
            varying vec4 vCol;
            void main()
            {
                vCol = aCol;
                gl_Position = vec4 (aPos * uScale, 0.0, 1.0);
                gl_PointSize = max (1.0, aSize * uPx);
            })";

        static const char* pointFS = R"(
            varying vec4 vCol;
            void main()
            {
                vec2 c = gl_PointCoord - 0.5;
                float r2 = dot (c, c);
                if (r2 > 0.25) discard;
                float edge = 1.0 - smoothstep (0.14, 0.25, r2);
                float a = (exp (-r2 * 18.0) * 0.85 + exp (-r2 * 6.0) * 0.35) * edge;
                gl_FragColor = vec4 (vCol.rgb * a, 1.0);
            })";

        static const char* compositeFS = R"(
            varying vec2 vUv;
            uniform sampler2D uTex;
            uniform vec2 uRes;
            uniform float uTime;
            uniform float uHit;
            uniform vec3 uBg; uniform vec3 uInk;
            uniform vec3 uK0; uniform vec3 uK1; uniform vec3 uK2; uniform vec3 uK3;
            uniform vec2 uStyle;   // corner radius px, scanlines

            float hash (vec2 p) { p = fract (p * vec2 (123.34, 456.21)); p += dot (p, p + 45.32); return fract (p.x * p.y); }

            void main()
            {
                vec2 uv = vUv;
                float S = uRes.y / 720.0;
                vec2 disp = (uv - 0.5) * (0.0028 * uHit);
                vec3 base = vec3 (texture2D (uTex, uv + disp).r, texture2D (uTex, uv).g, texture2D (uTex, uv - disp).b);

                // smooth golden-angle bokeh bloom across 3 radial scales
                vec3 bloom = vec3 (0.0);
                for (int i = 0; i < 16; i++)
                {
                    float fi = float (i);
                    float a = fi * 2.3999632 + 0.35;
                    float r = mix (2.5, 22.0, fi / 15.0);
                    float w = mix (0.075, 0.022, fi / 15.0);
                    vec2 d = vec2 (cos (a), sin (a)) / uRes;
                    bloom += texture2D (uTex, uv + d * r * S).rgb * w;
                }

                vec2 c = uv - 0.5;
                vec3 bg = uBg * 0.32 * (1.0 - dot (c, c) * 1.4);
                vec3 col = bg + base + bloom * (1.0 + 0.35 * uHit);
                float lum = dot (col, vec3 (0.2126, 0.7152, 0.0722));
                float mapped = 1.0 - exp (-lum * 1.38);
                vec3 hueCol = (col / (lum + 1.0e-4)) * mapped;
                col = mix (hueCol, 1.0 - exp (-col * 1.35), smoothstep (0.75, 2.3, lum) * 0.42);

                if (uStyle.y > 0.5) col *= 0.76 + 0.24 * step (0.5, fract (gl_FragCoord.y / 3.0));
                col += (hash (gl_FragCoord.xy + fract (uTime)) - 0.5) / 255.0;

                vec2 pp = uv * uRes, hs = uRes * 0.5;
                float r = uStyle.x;
                vec2 qd = abs (pp - hs) - (hs - vec2 (r));
                float sd = length (max (qd, 0.0)) + min (max (qd.x, qd.y), 0.0) - r;
                vec3 behind = mix (mix (uK2, uK3, uv.x), mix (uK0, uK1, uv.x), uv.y);
                col = mix (col, mix (col, uInk, 0.25), smoothstep (-2.0, -1.0, sd) * step (0.5, r));
                col = mix (col, behind, smoothstep (-0.75, 0.75, sd));
                gl_FragColor = vec4 (col, 1.0);
            })";

        auto build = [this] (const char* vs, const char* fs) -> std::unique_ptr<juce::OpenGLShaderProgram>
        {
            auto p = std::make_unique<juce::OpenGLShaderProgram> (context);
            if (p->addVertexShader (juce::OpenGLHelpers::translateVertexShaderToV3 (vs))
                && p->addFragmentShader (juce::OpenGLHelpers::translateFragmentShaderToV3 (fs))
                && p->link())
                return p;
            DBG (p->getLastError());
            return nullptr;
        };
        solid = build (quadVS, solidFS);
        points = build (pointVS, pointFS);
        composite = build (quadVS, compositeFS);
        if (solid == nullptr || points == nullptr || composite == nullptr) { failed.store (true); return; }

        while (glGetError() != GL_NO_ERROR) {}
        static const GLfloat quad[] { -1.0f, -1.0f, 1.0f, -1.0f, -1.0f, 1.0f, 1.0f, 1.0f };
        glGenBuffers (1, &quadVbo);
        glBindBuffer (GL_ARRAY_BUFFER, quadVbo);
        glBufferData (GL_ARRAY_BUFFER, sizeof (quad), quad, GL_STATIC_DRAW);
        glGenBuffers (1, &pointVbo);
        glBindBuffer (GL_ARRAY_BUFFER, 0);
        lastTime = juce::Time::getMillisecondCounterHiRes() * 0.001;
    }

    void drawQuad (juce::OpenGLShaderProgram& prog)
    {
        using namespace juce::gl;
        const GLint loc = glGetAttribLocation (prog.getProgramID(), "aPos");
        if (loc < 0) return;
        glBindBuffer (GL_ARRAY_BUFFER, quadVbo);
        glVertexAttribPointer ((GLuint) loc, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
        glEnableVertexAttribArray ((GLuint) loc);
        glDrawArrays (GL_TRIANGLE_STRIP, 0, 4);
        glDisableVertexAttribArray ((GLuint) loc);
        glBindBuffer (GL_ARRAY_BUFFER, 0);
    }

    void renderOpenGL() override
    {
        using namespace juce::gl;

        const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
        const double dt = juce::jlimit (0.001, 1.0 / 20.0, now - lastTime);
        lastTime = now;

        Look l;
        {
            const juce::SpinLock::ScopedLockType lock (lookLock);
            l = look;
        }
        if (failed.load())
        {
            juce::OpenGLHelpers::clear (juce::Colours::black);
            return;
        }

        GLint vp[4] {};
        glGetIntegerv (GL_VIEWPORT, vp);
        const int Wd = juce::jmax (1, vp[2]), Ht = juce::jmax (1, vp[3]);
        const float aspect = (float) Wd / (float) Ht;

        analyse (dt);
        step ((float) dt, aspect, l);

        if (! fbo.isValid() || fbo.getWidth() != Wd || fbo.getHeight() != Ht)
        {
            if (! fbo.initialise (context, Wd, Ht)) { failed.store (true); return; }
            fbo.clear (juce::Colours::black);
        }

        // ---- 1. fade the previous frame (motion trails), then add this frame's particles
        fbo.makeCurrentRenderingTarget();
        glViewport (0, 0, Wd, Ht);
        glDisable (GL_DEPTH_TEST);
        glEnable (GL_BLEND);

        solid->use();
        glBlendEquation (GL_FUNC_ADD);
        glBlendFunc (GL_ZERO, GL_SRC_COLOR);
        solid->setUniform ("uCol", trailKeep, trailKeep, trailKeep, 1.0f);
        drawQuad (*solid);
        glBlendEquation (GL_FUNC_REVERSE_SUBTRACT);   // remove the last bits an 8-bit fade leaves behind
        glBlendFunc (GL_ONE, GL_ONE);
        solid->setUniform ("uCol", 2.0f / 255.0f, 2.0f / 255.0f, 2.0f / 255.0f, 1.0f);
        drawQuad (*solid);
        glBlendEquation (GL_FUNC_ADD);

        glBlendFunc (GL_ONE, GL_ONE);
        glEnable (0x8642); // GL_VERTEX_PROGRAM_POINT_SIZE
        glEnable (0x8861); // GL_POINT_SPRITE (legacy contexts)
        while (glGetError() != GL_NO_ERROR) {}

        points->use();
        points->setUniform ("uScale", 1.0f / aspect, 1.0f);
        points->setUniform ("uPx", (float) Ht / 720.0f);
        glBindBuffer (GL_ARRAY_BUFFER, pointVbo);
        glBufferData (GL_ARRAY_BUFFER, (GLsizeiptr) (verts.size() * sizeof (float)), verts.data(), GL_STREAM_DRAW);
        const auto pid = points->getProgramID();
        const GLint aPos = glGetAttribLocation (pid, "aPos"), aCol = glGetAttribLocation (pid, "aCol"), aSize = glGetAttribLocation (pid, "aSize");
        const GLsizei stride = 7 * sizeof (float);
        if (aPos >= 0) { glVertexAttribPointer ((GLuint) aPos, 2, GL_FLOAT, GL_FALSE, stride, nullptr); glEnableVertexAttribArray ((GLuint) aPos); }
        if (aCol >= 0) { glVertexAttribPointer ((GLuint) aCol, 4, GL_FLOAT, GL_FALSE, stride, (const void*) (2 * sizeof (float))); glEnableVertexAttribArray ((GLuint) aCol); }
        if (aSize >= 0) { glVertexAttribPointer ((GLuint) aSize, 1, GL_FLOAT, GL_FALSE, stride, (const void*) (6 * sizeof (float))); glEnableVertexAttribArray ((GLuint) aSize); }
        glDrawArrays (GL_POINTS, 0, N);
        if (aPos >= 0) glDisableVertexAttribArray ((GLuint) aPos);
        if (aCol >= 0) glDisableVertexAttribArray ((GLuint) aCol);
        if (aSize >= 0) glDisableVertexAttribArray ((GLuint) aSize);
        glBindBuffer (GL_ARRAY_BUFFER, 0);
        fbo.releaseAsRenderingTarget();

        // ---- 2. composite to the screen with bloom, tone mapping and the rounded frame
        glViewport (vp[0], vp[1], vp[2], vp[3]);
        glDisable (GL_BLEND);
        composite->use();
        glActiveTexture (GL_TEXTURE0);
        glBindTexture (GL_TEXTURE_2D, fbo.getTextureID());
        composite->setUniform ("uTex", 0);
        composite->setUniform ("uRes", (float) Wd, (float) Ht);
        composite->setUniform ("uTime", (float) std::fmod (time, 3600.0f));
        composite->setUniform ("uHit", hitEnv);
        composite->setUniform ("uBg", l.bg[0], l.bg[1], l.bg[2]);
        composite->setUniform ("uInk", l.ink[0], l.ink[1], l.ink[2]);
        static const char* corners[] { "uK0", "uK1", "uK2", "uK3" };
        for (int i = 0; i < 4; ++i) composite->setUniform (corners[i], l.corner[i][0], l.corner[i][1], l.corner[i][2]);
        const float pxPerUnit = getHeight() > 0 ? (float) Ht / (float) getHeight() : 1.0f;
        composite->setUniform ("uStyle", l.radius * pxPerUnit, l.scan);
        drawQuad (*composite);
        glBindTexture (GL_TEXTURE_2D, 0);
    }

    void openGLContextClosing() override
    {
        using namespace juce::gl;
        solid.reset(); points.reset(); composite.reset();
        fbo.release();
        if (quadVbo != 0) glDeleteBuffers (1, &quadVbo);
        if (pointVbo != 0) glDeleteBuffers (1, &pointVbo);
        quadVbo = pointVbo = 0;
    }

    //==========================================================================
    VizFeed& feed;
    const int N;
    juce::OpenGLContext context;
    std::unique_ptr<juce::OpenGLShaderProgram> solid, points, composite;
    juce::OpenGLFrameBuffer fbo;
    GLuint quadVbo = 0, pointVbo = 0;
    std::atomic<bool> failed { false };

    juce::SpinLock lookLock;
    Look look;

    std::vector<float> U, V, W, px, py, vx, vy, verts;
    juce::Random rnd;
    FormState cur, nxt;
    float morph = 1.0f, formTime = 0.0f, time = 0.0f, trailKeep = 0.8f;
    float cyaw = 1.0f, syaw = 0.0f, cpit = 1.0f, spit = 0.0f;
    std::atomic<int> formSetting { AutoForm }, paletteSetting { Iridescent };
    std::atomic<bool> nextRequest { false };

    juce::dsp::FFT fft { fftOrder };
    std::array<float, fftSize> window {};
    std::array<float, 2 * fftSize> fftData {};
    std::array<float, bands> spectrum {};
    float energy[4] {};
    void updatePtr (const juce::MouseEvent& e, bool active)
    {
        if (getWidth() <= 0 || getHeight() <= 0) return;
        ptrX.store (juce::jlimit (-1.0f, 1.0f, (float) e.position.x / (float) getWidth() * 2.0f - 1.0f));
        ptrY.store (juce::jlimit (-1.0f, 1.0f, 1.0f - (float) e.position.y / (float) getHeight() * 2.0f));
        ptrActive.store (active);
    }

    float avgPeak = 0.0f, hit = 0.0f, hitEnv = 0.0f, lfo1Now = 0.0f, lfo2Now = 0.0f, riseNow = 0.0f;
    double hitCooldown = 0.0, lastTime = 0.0;
    std::atomic<float> ptrX { 0.0f }, ptrY { 0.0f };
    std::atomic<bool> ptrActive { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ParticleGL)
};
