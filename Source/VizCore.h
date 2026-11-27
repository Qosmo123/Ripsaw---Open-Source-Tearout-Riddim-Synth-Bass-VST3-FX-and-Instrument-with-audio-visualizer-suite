#pragma once
#include <juce_opengl/juce_opengl.h>
#include <juce_dsp/juce_dsp.h>
#include "Theme.h"
#include <array>
#include <cmath>
#include <vector>

//==============================================================================
// Where a visualizer gets its audio and modulation telemetry from.
// The plugin feeds it processed output + LFOs/Rise/Gate; standalone feeds sound-card input.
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
    virtual float gate() const { return 1.0f; }
};

//==============================================================================
enum class VizQuality { EmbeddedPlugin, Standalone4K };
enum class VizAutoMode { Off = 0, Evolve = 1, Showcase = 2 };

enum VizWorldId
{
    WorldGoo = 0,
    WorldParticles = 1,
    WorldInk = 2,
    WorldMycelium = 3,
    WorldBiolume = 4,
    WorldAether = 5,
    WorldSingularity = 6,
    WorldHyperFractal = 7,
    WorldMorphogenesis = 8,
    kNumWorlds = 9
};

struct VizRegistry
{
    static juce::StringArray worldNames()
    {
        return { "Goo", "Particles", "Ink Bloom", "Mycelium", "Abyssal Biolume",
                 "Aetherium", "Singularity", "Hyper-Fractal", "Morphogenesis" };
    }

    static juce::StringArray subModeNames (int world)
    {
        switch (juce::jlimit (0, kNumWorlds - 1, world))
        {
            case WorldGoo:           return { "Mercury", "Obsidian", "Oil Slick", "Molten" };
            case WorldParticles:     return { "Flower", "Portal", "Ribbon", "Bloom", "Galaxy", "Lotus", "Knot", "Sphere", "Helix", "Tunnel" };
            case WorldInk:           return { "Vortex", "Silk Currents", "Prism Burst", "Nebula Wash" };
            case WorldMycelium:      return { "Disc", "Ring", "Tri-Colony", "Scatter" };
            case WorldBiolume:       return { "Crown Medusa", "Siphonophore", "Abyssal Lotus", "Comb Ctenophore" };
            case WorldAether:        return { "Prism Caustics", "Silk Aurora", "Radial Chladni", "Diamond Dispersion" };
            case WorldSingularity:   return { "Gargantua Disk", "Magnetar Pulsar", "Quasar Jet", "Binary Merger" };
            case WorldHyperFractal:  return { "Mandelbulb", "Apollonian Cathedral", "Menger Vault", "Kleinian Portal" };
            case WorldMorphogenesis: return { "Brain Coral", "Mitosis", "Labyrinth", "Volcanic Veins" };
            default:                 return { "Default" };
        }
    }

    static juce::String nextButtonLabel (int world)
    {
        static const char* labels[] { "MATERIAL", "NEXT SHAPE", "RESHUFFLE", "RESHUFFLE", "SPECIES", "CRYSTAL", "COSMOS", "FRACTAL", "CULTURE" };
        return labels[juce::jlimit (0, kNumWorlds - 1, world)];
    }

    static juce::StringArray paletteNames()
    {
        return { "Cycle", "Theme", "Neon", "Iridescent", "Bioluminescent", "Ember",
                 "Aurora", "Glacier", "Toxic", "Royal", "Blood Moon", "Vaporwave",
                 "Neon Rose", "Gold Nebula", "Sunset", "Silver" };
    }

    static int defaultPalette (int world)
    {
        static const int defs[] { 1, 3, 2, 4, 4, 6, 5, 9, 8 };
        return defs[juce::jlimit (0, kNumWorlds - 1, world)];
    }

    static juce::String paletteSettingsKey (int world)
    {
        static const char* keys[] { "vizPalGoo", "vizPalPart", "vizPalInk", "vizPalMyc", "vizPalBio", "vizPalAet", "vizPalSing", "vizPalFrac", "vizPalMorph" };
        return keys[juce::jlimit (0, kNumWorlds - 1, world)];
    }

    static juce::String subModeSettingsKey (int world)
    {
        static const char* keys[] { "vizSubGoo", "vizSubPart", "vizSubInk", "vizSubMyc", "vizSubBio", "vizSubAet", "vizSubSing", "vizSubFrac", "vizSubMorph" };
        return keys[juce::jlimit (0, kNumWorlds - 1, world)];
    }

    static juce::String tipId (int world)
    {
        static const char* tips[] { "liquid", "particles", "inkViz", "mycViz", "bioViz", "aetViz", "singViz", "fracViz", "morphViz" };
        return tips[juce::jlimit (0, kNumWorlds - 1, world)];
    }

    static juce::StringArray autoModeNames()
    {
        return { "Auto: Off", "Auto: Evolve", "Auto: Showcase" };
    }
};

//==============================================================================
// Shared Audio Brain:
//   - Musical slow AGC (~8s loudness window with noise floor)
//   - 4-band smoothed energies: sub, bass, mid, high
//   - Dual spectral-flux onset detectors: kickHit/kickEnv + snareHit/snareEnv
//   - Drop detector: fires dropTrigger when energy surges with a kick hit
//   - Zero-crossing-locked waveform + smoothed log spectrum uploaded to GPU
struct VizAudio
{
    static constexpr int kAudioW = 128;
    static constexpr int fftOrder = 11;
    static constexpr int fftSize = 1 << fftOrder;

    float sub = 0.0f, bass = 0.0f, mid = 0.0f, high = 0.0f, level = 0.0f;
    float kickHit = 0.0f, kickEnv = 0.0f;
    float snareHit = 0.0f, snareEnv = 0.0f;
    float hit = 0.0f, hitEnv = 0.0f;
    float dropTrigger = 0.0f;
    float lfo1 = 0.0f, lfo2 = 0.0f, rise = 0.0f, gate = 1.0f;
    float agcGain = 1.0f, idleEnergy = 0.0f;

    VizAudio()
    {
        for (int i = 0; i < fftSize; ++i)
            window[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) (fftSize - 1));
    }

    void analyse (VizFeed& feed, float dt, std::array<float, 2 * kAudioW>& audioData)
    {
        const float* ring = feed.ring();
        const int size = feed.ringSize();
        if (ring == nullptr || size <= 0) return;

        const int mask = size - 1;
        const int w = feed.writePos();
        const float sr = (float) juce::jmax (8000.0, feed.sampleRate());

        // ---- 1. Block RMS + peak for Musical Slow AGC (~8s window, noise-floor gated)
        double sumSq = 0.0;
        float rawPeak = 0.0f;
        for (int i = 0; i < 1024; ++i)
        {
            const float s = ring[(size_t) ((w - 1024 + i) & mask)];
            sumSq += (double) s * (double) s;
            rawPeak = juce::jmax (rawPeak, std::abs (s));
        }
        const float rms = (float) std::sqrt (sumSq / 1024.0);
        if (rms > 0.002f)
        {
            const float agcAlpha = 1.0f - std::exp (-dt / 8.0f);
            slowRms += agcAlpha * (rms - slowRms);
        }
        agcGain = juce::jlimit (0.55f, 8.0f, 0.22f / juce::jmax (0.025f, slowRms));

        const float activeTarget = rms > 0.0015f ? 1.0f : 0.0f;
        idleEnergy += (1.0f - std::exp (-dt * (activeTarget > idleEnergy ? 4.0f : 0.6f))) * (activeTarget - idleEnergy);

        // ---- 2. Hann-windowed FFT -> 128 log-frequency spectrum bands + spectral flux
        for (int i = 0; i < fftSize; ++i)
            fftData[(size_t) i] = ring[(size_t) ((w - fftSize + i) & mask)] * window[(size_t) i];
        std::fill (fftData.begin() + fftSize, fftData.end(), 0.0f);
        fft.performFrequencyOnlyForwardTransform (fftData.data());

        const float specUp = 1.0f - std::exp (-dt * 20.0f);
        const float specDn = 1.0f - std::exp (-dt * 4.5f);

        float bandSum[4] {};
        int bandCnt[4] {};
        float kickFlux = 0.0f, snareFlux = 0.0f;

        for (int b = 0; b < kAudioW; ++b)
        {
            const float f = 24.0f * std::pow (16000.0f / 24.0f, (float) b / (float) (kAudioW - 1));
            const float binF = f * (float) fftSize / sr;
            const int b0 = juce::jlimit (1, fftSize / 2 - 2, (int) binF);
            const float fr = juce::jlimit (0.0f, 1.0f, binF - (float) b0);
            const float mag = (fftData[(size_t) b0] + fr * (fftData[(size_t) b0 + 1] - fftData[(size_t) b0])) * agcGain;
            const float db = juce::Decibels::gainToDecibels (mag / ((float) fftSize * 0.25f), -100.0f)
                           + 3.0f * std::log2 (juce::jmax (20.0f, f) / 1000.0f);
            const float val = juce::jlimit (0.0f, 1.0f, juce::jmap (db, -60.0f, 2.0f, 0.0f, 1.0f));

            const float diff = juce::jmax (0.0f, val - prevSpec[(size_t) b]);
            prevSpec[(size_t) b] = val;
            if (f >= 25.0f && f <= 150.0f)       kickFlux += diff;
            else if (f >= 800.0f && f <= 6000.0f) snareFlux += diff;

            auto& s = audioData[(size_t) b];
            s += (val > s ? specUp : specDn) * (val - s);

            const int g = f < 85.0f ? 0 : (f < 220.0f ? 1 : (f < 2400.0f ? 2 : 3));
            bandSum[g] += val;
            ++bandCnt[g];
        }

        // ---- 3. Zero-crossing-locked smoothed waveform (row 1)
        constexpr int waveSpan = 2048;
        constexpr int waveStride = waveSpan / kAudioW;
        int start = w - waveSpan - 16;
        for (int back = 0; back < 1024; ++back)
        {
            const float a = ring[(size_t) ((start - back - 1) & mask)];
            const float b = ring[(size_t) ((start - back) & mask)];
            if (a <= 0.0f && b > 0.0f) { start -= back; break; }
        }
        const float waveAlpha = 1.0f - std::exp (-dt * 28.0f);
        for (int i = 0; i < kAudioW; ++i)
        {
            const float v = juce::jlimit (-1.0f, 1.0f, ring[(size_t) ((start + i * waveStride) & mask)] * agcGain);
            auto& dst = audioData[(size_t) (kAudioW + i)];
            dst += waveAlpha * (v - dst);
        }

        // ---- 4. 4-band energies + level
        auto ease = [dt] (float& v, float target, float up, float down)
        {
            v += (1.0f - std::exp (-dt * (target > v ? up : down))) * (target - v);
        };
        ease (sub,  bandCnt[0] ? juce::jmin (1.0f, 1.55f * bandSum[0] / (float) bandCnt[0]) : 0.0f, 16.0f, 3.2f);
        ease (bass, bandCnt[1] ? juce::jmin (1.0f, 1.60f * bandSum[1] / (float) bandCnt[1]) : 0.0f, 15.0f, 3.0f);
        ease (mid,  bandCnt[2] ? juce::jmin (1.0f, 1.65f * bandSum[2] / (float) bandCnt[2]) : 0.0f, 13.0f, 2.8f);
        ease (high, bandCnt[3] ? juce::jmin (1.0f, 1.85f * bandSum[3] / (float) bandCnt[3]) : 0.0f, 18.0f, 4.2f);

        const float scaledPeak = juce::jmin (1.0f, rawPeak * agcGain);
        ease (level, scaledPeak, 16.0f, 3.2f);

        // ---- 5. Dual spectral-flux onset detectors (Kick + Snare)
        kickHit = 0.0f;
        if (kickCooldown > 0.0f) kickCooldown -= dt;
        else if (kickFlux > avgKickFlux * 1.65f + 0.45f && scaledPeak > 0.05f)
        {
            kickHit = juce::jlimit (0.35f, 1.0f, 0.35f + 0.55f * scaledPeak + 0.10f * (kickFlux / juce::jmax (0.4f, avgKickFlux) - 1.0f));
            kickCooldown = 0.13f;
        }
        avgKickFlux += (1.0f - std::exp (-dt * 4.5f)) * (kickFlux - avgKickFlux);
        kickEnv = juce::jmax (kickEnv * std::exp (-dt * 5.2f), kickHit);

        snareHit = 0.0f;
        if (snareCooldown > 0.0f) snareCooldown -= dt;
        else if (snareFlux > avgSnareFlux * 1.75f + 0.70f && scaledPeak > 0.05f)
        {
            snareHit = juce::jlimit (0.30f, 1.0f, 0.30f + 0.55f * scaledPeak + 0.08f * (snareFlux / juce::jmax (0.6f, avgSnareFlux) - 1.0f));
            snareCooldown = 0.11f;
        }
        avgSnareFlux += (1.0f - std::exp (-dt * 5.0f)) * (snareFlux - avgSnareFlux);
        snareEnv = juce::jmax (snareEnv * std::exp (-dt * 6.5f), snareHit);

        hit = juce::jmax (kickHit, 0.85f * snareHit);
        hitEnv = juce::jmax (kickEnv, 0.85f * snareEnv);

        // ---- 6. Drop detector (energy surge + kick onset)
        const float instEnergy = 0.45f * sub + 0.35f * bass + 0.20f * level;
        shortEnergy += (1.0f - std::exp (-dt * 6.0f)) * (instEnergy - shortEnergy);
        longEnergy  += (1.0f - std::exp (-dt * 0.25f)) * (instEnergy - longEnergy);
        dropTrigger = 0.0f;
        if (dropCooldown > 0.0f) dropCooldown -= dt;
        else if (kickHit > 0.35f && shortEnergy > longEnergy * 1.45f + 0.12f)
        {
            dropTrigger = 1.0f;
            dropCooldown = 6.0f;
        }

        // ---- 7. Modulation telemetry (plugin only, smooth zero in standalone)
        ease (lfo1, juce::jlimit (-1.0f, 1.0f, feed.lfo1()), 8.0f, 8.0f);
        ease (lfo2, juce::jlimit (-1.0f, 1.0f, feed.lfo2()), 8.0f, 8.0f);
        ease (rise, juce::jlimit (0.0f, 1.0f, feed.rise()), 7.0f, 7.0f);
        ease (gate, juce::jlimit (0.0f, 1.0f, feed.gate()), 22.0f, 10.0f);
    }

private:
    juce::dsp::FFT fft { fftOrder };
    std::array<float, fftSize> window {};
    std::array<float, 2 * fftSize> fftData {};
    std::array<float, kAudioW> prevSpec {};
    float slowRms = 0.12f;
    float avgKickFlux = 0.0f, avgSnareFlux = 0.0f;
    float kickCooldown = 0.0f, snareCooldown = 0.0f;
    float shortEnergy = 0.0f, longEnergy = 0.0f, dropCooldown = 0.0f;
};

//==============================================================================
struct VizDrag { float x, y, dx, dy; };

struct VizLook
{
    float theme[4][3] {
        { 1.00f, 0.49f, 0.57f },
        { 0.42f, 0.84f, 1.00f },
        { 0.42f, 1.00f, 0.75f },
        { 0.75f, 0.65f, 1.00f }
    };
    float bg[3] { 0.03f, 0.03f, 0.06f };
    float ink[3] { 1.0f, 1.0f, 1.0f };
    float corner[4][3] {};
    float radius = 0.0f, dark = 1.0f, scan = 0.0f, glow = 1.0f;
};

struct VizTarget { GLuint tex = 0, fbo = 0; int w = 0, h = 0; };
struct VizPair { VizTarget a, b; VizTarget& r() { return a; } VizTarget& w() { return b; } void swap() { std::swap (a, b); } };

//==============================================================================
// Shared OpenGL 3.2 Core context utilities, audio texture, unified 16 palettes,
// adaptive 4K scale, and shared separable Gaussian bloom pass.
struct VizGL
{
    explicit VizGL (juce::OpenGLContext& ctx, VizQuality q) : context (ctx), quality (q) {}

    juce::OpenGLContext& context;
    VizQuality quality = VizQuality::Standalone4K;
    GLint defaultFbo = 0;
    GLuint vao = 0;
    GLuint audioTex = 0;
    VizAudio audio;
    VizLook look;
    float pal[4][3] {};
    float aspect = 16.0f / 9.0f;
    float compHeight = 720.0f;
    float renderScale = 1.0f;
    float transitionGain = 1.0f;
    float transitionBloom = 0.0f;
    float time = 0.0f;
    bool targetsOk = true;
    bool paletteInit = false;
    juce::Random rng;
    std::unique_ptr<juce::OpenGLShaderProgram> pSharedBlur;

    bool initShared()
    {
        pSharedBlur = compile (head() + R"(uniform sampler2D uT; uniform vec2 uDir;
            void main(){
              vec3 s = texture(uT, vUv).rgb * 0.227027;
              s += (texture(uT, vUv + uDir * 1.0).rgb + texture(uT, vUv - uDir * 1.0).rgb) * 0.1945946;
              s += (texture(uT, vUv + uDir * 2.0).rgb + texture(uT, vUv - uDir * 2.0).rgb) * 0.1216216;
              s += (texture(uT, vUv + uDir * 3.0).rgb + texture(uT, vUv - uDir * 3.0).rgb) * 0.054054;
              s += (texture(uT, vUv + uDir * 4.0).rgb + texture(uT, vUv - uDir * 4.0).rgb) * 0.016216;
              o = vec4(clamp(s, 0.0, 4.0), 1.0);
            })");
        return pSharedBlur != nullptr;
    }

    void releaseShared() { pSharedBlur.reset(); }

    void blurBloom (VizTarget& bloomA, VizTarget& bloomB, float spread = 1.65f)
    {
        if (pSharedBlur == nullptr || bloomA.fbo == 0 || bloomB.fbo == 0) return;
        pSharedBlur->use();
        bindTex (*pSharedBlur, "uT", 0, bloomA.tex);
        pSharedBlur->setUniform ("uDir", spread / (float) juce::jmax (1, bloomA.w), 0.0f);
        bindTarget (bloomB); drawQuad();

        bindTex (*pSharedBlur, "uT", 0, bloomB.tex);
        pSharedBlur->setUniform ("uDir", 0.0f, spread / (float) juce::jmax (1, bloomB.h));
        bindTarget (bloomA); drawQuad();
    }

    VizTarget makeTarget (int w, int h, GLenum ifmt, GLenum type, GLenum filter, GLenum wrap,
                          const void* data = nullptr, float c0 = 0.0f, float c1 = 0.0f, float c2 = 0.0f, float c3 = 1.0f)
    {
        using namespace juce::gl;
        VizTarget t; t.w = w; t.h = h;
        glGenTextures (1, &t.tex);
        glBindTexture (GL_TEXTURE_2D, t.tex);
        glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, (GLint) filter);
        glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, (GLint) filter);
        glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, (GLint) wrap);
        glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, (GLint) wrap);
        glTexImage2D (GL_TEXTURE_2D, 0, (GLint) ifmt, w, h, 0, GL_RGBA, type, data);
        glGenFramebuffers (1, &t.fbo);
        glBindFramebuffer (GL_FRAMEBUFFER, t.fbo);
        glFramebufferTexture2D (GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t.tex, 0);
        if (glCheckFramebufferStatus (GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) targetsOk = false;
        if (data == nullptr)
        {
            glViewport (0, 0, w, h);
            glClearColor (c0, c1, c2, c3);
            glClear (GL_COLOR_BUFFER_BIT);
        }
        glBindFramebuffer (GL_FRAMEBUFFER, (GLuint) defaultFbo);
        return t;
    }

    void freeTarget (VizTarget& t)
    {
        using namespace juce::gl;
        if (t.fbo != 0) glDeleteFramebuffers (1, &t.fbo);
        if (t.tex != 0) glDeleteTextures (1, &t.tex);
        t = {};
    }

    void freePair (VizPair& p) { freeTarget (p.a); freeTarget (p.b); }

    std::unique_ptr<juce::OpenGLShaderProgram> compile (const juce::String& fs, const juce::String& vs = {})
    {
        auto p = std::make_unique<juce::OpenGLShaderProgram> (context);
        if (p->addVertexShader (vs.isEmpty() ? juce::String (quadVS()) : vs) && p->addFragmentShader (fs) && p->link())
            return p;
        DBG (p->getLastError());
        return nullptr;
    }

    void bindTarget (const VizTarget& t)
    {
        using namespace juce::gl;
        glBindFramebuffer (GL_FRAMEBUFFER, t.fbo);
        glViewport (0, 0, t.w, t.h);
    }

    void bindTex (juce::OpenGLShaderProgram& p, const char* name, int unit, GLuint tex)
    {
        using namespace juce::gl;
        glActiveTexture ((GLenum) (GL_TEXTURE0 + unit));
        glBindTexture (GL_TEXTURE_2D, tex);
        p.setUniform (name, (GLint) unit);
    }

    void drawQuad() { juce::gl::glDrawArrays (juce::gl::GL_TRIANGLES, 0, 3); }

    void bindScreen (int w, int h)
    {
        using namespace juce::gl;
        glBindFramebuffer (GL_FRAMEBUFFER, (GLuint) defaultFbo);
        glViewport (0, 0, w, h);
    }

    void setFrameUniforms (juce::OpenGLShaderProgram& p, int w, int h)
    {
        p.setUniform ("uRes", (GLfloat) w, (GLfloat) h);
        const float pxPerUnit = compHeight > 1.0f ? (float) h / compHeight : 1.0f;
        p.setUniform ("uRadius", look.radius * pxPerUnit);
        p.setUniform ("uScan", look.scan);
        static const char* names[] { "uK0", "uK1", "uK2", "uK3" };
        for (int i = 0; i < 4; ++i) p.setUniform (names[i], look.corner[i][0], look.corner[i][1], look.corner[i][2]);
        p.setUniform ("uInk", look.ink[0], look.ink[1], look.ink[2]);
        static const char* cols[] { "uP0", "uP1", "uP2", "uP3" };
        for (int i = 0; i < 4; ++i) p.setUniform (cols[i], pal[i][0], pal[i][1], pal[i][2]);
        p.setUniform ("uTrans", transitionGain, transitionBloom);
    }

    void updatePalette (int setting, float dt)
    {
        // 14 curated 4-colour palettes (Cycle=0 and Theme=1 handled specially)
        static const float table[14][4][3] {
            { { 1.00f, 0.28f, 0.55f }, { 0.25f, 0.80f, 1.00f }, { 1.00f, 0.72f, 0.30f }, { 0.55f, 0.25f, 1.00f } }, // 2: Neon
            { { 0.20f, 0.88f, 1.00f }, { 0.95f, 0.35f, 0.85f }, { 0.55f, 0.45f, 1.00f }, { 1.00f, 0.82f, 0.38f } }, // 3: Iridescent
            { { 0.10f, 0.90f, 0.75f }, { 0.20f, 0.55f, 1.00f }, { 0.45f, 0.30f, 1.00f }, { 0.60f, 1.00f, 0.50f } }, // 4: Bioluminescent
            { { 1.00f, 0.25f, 0.08f }, { 1.00f, 0.55f, 0.12f }, { 1.00f, 0.86f, 0.40f }, { 0.80f, 0.10f, 0.25f } }, // 5: Ember
            { { 0.20f, 1.00f, 0.55f }, { 0.55f, 0.30f, 1.00f }, { 0.20f, 0.85f, 1.00f }, { 1.00f, 0.40f, 0.80f } }, // 6: Aurora
            { { 0.78f, 0.92f, 1.00f }, { 0.40f, 0.70f, 1.00f }, { 0.80f, 0.75f, 1.00f }, { 0.50f, 1.00f, 0.95f } }, // 7: Glacier
            { { 0.70f, 1.00f, 0.15f }, { 0.75f, 0.20f, 1.00f }, { 0.20f, 1.00f, 0.60f }, { 1.00f, 0.90f, 0.20f } }, // 8: Toxic
            { { 1.00f, 0.78f, 0.30f }, { 0.60f, 0.30f, 1.00f }, { 1.00f, 0.95f, 0.85f }, { 0.90f, 0.35f, 0.50f } }, // 9: Royal
            { { 0.90f, 0.08f, 0.12f }, { 1.00f, 0.45f, 0.35f }, { 0.55f, 0.05f, 0.25f }, { 1.00f, 0.80f, 0.70f } }, // 10: Blood Moon
            { { 1.00f, 0.40f, 0.85f }, { 0.30f, 0.90f, 1.00f }, { 0.60f, 0.40f, 1.00f }, { 1.00f, 0.75f, 0.50f } }, // 11: Vaporwave
            { { 1.00f, 0.22f, 0.45f }, { 0.12f, 0.92f, 0.85f }, { 1.00f, 0.55f, 0.75f }, { 0.45f, 0.28f, 1.00f } }, // 12: Neon Rose
            { { 1.00f, 0.72f, 0.28f }, { 0.16f, 0.32f, 1.00f }, { 1.00f, 0.92f, 0.62f }, { 0.55f, 0.25f, 0.95f } }, // 13: Gold Nebula
            { { 1.00f, 0.34f, 0.14f }, { 0.95f, 0.20f, 0.58f }, { 1.00f, 0.82f, 0.28f }, { 0.42f, 0.12f, 0.68f } }, // 14: Sunset
            { { 0.92f, 0.94f, 1.00f }, { 0.60f, 0.65f, 0.78f }, { 1.00f, 1.00f, 1.00f }, { 0.75f, 0.80f, 0.92f } }  // 15: Silver
        };
        float target[4][3];
        if (setting == 0)
        {
            const float pos = std::fmod (time / 18.0f, 14.0f);
            const int ia = juce::jlimit (0, 13, (int) pos);
            const int ib = (ia + 1) % 14;
            const float f = pos - (float) ia;
            const float s = juce::jlimit (0.0f, 1.0f, (f - 0.6f) / 0.4f);
            const float sm = s * s * (3.0f - 2.0f * s);
            for (int k = 0; k < 4; ++k)
                for (int c = 0; c < 3; ++c)
                    target[k][c] = table[ia][k][c] + (table[ib][k][c] - table[ia][k][c]) * sm;
        }
        else if (setting == 1)
        {
            for (int k = 0; k < 4; ++k)
                for (int c = 0; c < 3; ++c)
                    target[k][c] = look.theme[k][c];
        }
        else
        {
            const int idx = juce::jlimit (0, 13, setting - 2);
            for (int k = 0; k < 4; ++k)
                for (int c = 0; c < 3; ++c)
                    target[k][c] = table[idx][k][c];
        }

        const float a = paletteInit ? (1.0f - std::exp (-dt * 2.8f)) : 1.0f;
        paletteInit = true;
        for (int k = 0; k < 4; ++k)
            for (int c = 0; c < 3; ++c)
                pal[k][c] += a * (target[k][c] - pal[k][c]);
    }

    static const char* quadVS()
    {
        return "#version 150\n"
               "out vec2 vUv;\n"
               "void main(){ vec2 p = vec2(float((gl_VertexID<<1)&2), float(gl_VertexID&2)); vUv = p; gl_Position = vec4(p*2.0-1.0, 0.0, 1.0); }\n";
    }

    static juce::String head()
    {
        return R"(#version 150
in vec2 vUv; out vec4 o;
float hash(vec2 p){ p = fract(p*vec2(123.34,456.21)); p += dot(p, p+45.32); return fract(p.x*p.y); }
float n2(vec2 p){ vec2 i = floor(p), f = fract(p); f = f*f*(3.0-2.0*f);
  return mix(mix(hash(i), hash(i+vec2(1,0)), f.x), mix(hash(i+vec2(0,1)), hash(i+vec2(1,1)), f.x), f.y); }
uniform vec2 uRes, uTrans; uniform float uRadius, uScan; uniform vec3 uK0, uK1, uK2, uK3, uInk;
uniform vec3 uP0, uP1, uP2, uP3;
vec3 frameMask(vec3 col, vec2 uv){
  col = mix(col + uP0 * 0.12 + uP1 * 0.08, col, uTrans.x);
  col *= uTrans.x;
  col += mix(uP0, uP1, uv.x) * uTrans.y;
  if (uScan > 0.5) col *= 0.80 + 0.20 * step(0.5, fract(gl_FragCoord.y / 3.0));
  vec2 pp = uv*uRes, hs = uRes*0.5; float r = uRadius;
  vec2 qd = abs(pp-hs) - (hs-vec2(r));
  float sd = length(max(qd,0.0)) + min(max(qd.x,qd.y),0.0) - r;
  vec3 behind = mix(mix(uK2,uK3,uv.x), mix(uK0,uK1,uv.x), uv.y);
  col = mix(col, mix(col, uInk, 0.25), smoothstep(-2.0,-1.0,sd)*step(0.5,r));
  col += (hash(gl_FragCoord.xy) - 0.5)/255.0;
  return mix(col, behind, smoothstep(-0.75,0.75,sd));
}
)";
    }
};

//==============================================================================
struct VizWorld
{
    virtual ~VizWorld() = default;
    virtual bool create (VizGL& gl) = 0;
    virtual void release (VizGL& gl) = 0;
    virtual void step (VizGL& gl, float dt, const std::vector<VizDrag>& drags) = 0;
    virtual void draw (VizGL& gl, int w, int h) = 0;
    virtual void setSubMode (int idx, bool immediate) = 0;
    virtual int getSubMode() const = 0;
    virtual int numSubModes() const = 0;
    virtual void onClick (VizGL& gl) { setSubMode ((getSubMode() + 1) % juce::jmax (1, numSubModes()), false); (void) gl; }
    virtual void onWheel (float delta) { (void) delta; }
};
