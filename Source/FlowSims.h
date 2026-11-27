#pragma once
#include <juce_opengl/juce_opengl.h>
#include <juce_dsp/juce_dsp.h>
#include "ParticleGL.h"   // VizFeed
#include "Theme.h"

//==============================================================================
// Two GPU simulations for the visualizer, sharing one base:
//   InkGL       - "Ink Bloom": a stable-fluids solver. Coloured ink poured into dark water curls into
//                 marbled silk. Bass pours and pushes, mids curl, kicks bloom from the centre.
//   MyceliumGL  - "Mycelium": tens of thousands of slime-mould agents in three colonies follow their own
//                 scent trails and weave a glowing network. Bass thickens and speeds it, kicks shatter it.
// Both run in an OpenGL 3.2 core context with float render targets, and share the colour themes below.
//==============================================================================
class GpuSim : public juce::Component, private juce::OpenGLRenderer
{
public:
    static juce::StringArray paletteNames()
    {
        return { "Cycle", "Neon", "Theme", "Bioluminescent", "Ember", "Aurora", "Glacier", "Toxic", "Royal",
                 "Blood Moon", "Silver", "Vaporwave" };
    }

    explicit GpuSim (VizFeed& f) : feed (f)
    {
        setOpaque (true);
        for (int i = 0; i < fftSize; ++i)
            window[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) (fftSize - 1));
        context.setOpenGLVersionRequired (juce::OpenGLContext::openGL3_2);
        context.setRenderer (this);
        context.setContinuousRepainting (true);
        context.setComponentPaintingEnabled (false);
        context.setSwapInterval (1);
    }
    ~GpuSim() override { context.detach(); }

    void setTheme (const Theme& t, const std::array<juce::Colour, 4>& corners, float radius)
    {
        Look l;
        auto put = [] (float* d, juce::Colour c) { d[0] = c.getFloatRed(); d[1] = c.getFloatGreen(); d[2] = c.getFloatBlue(); };
        put (l.theme[0], t.dump); put (l.theme[1], t.holoCyan); put (l.theme[2], t.pump); put (l.theme[3], t.holoPurple);
        put (l.ink, t.ink);
        for (size_t i = 0; i < 4; ++i) put (l.corner[i], corners[i]);
        l.radius = radius;
        const juce::SpinLock::ScopedLockType lock (lookLock);
        look = l;
    }
    void setPalette (int p) { paletteSetting.store (juce::jlimit (0, paletteNames().size() - 1, p)); }
    void reshuffle()        { reshuffleRequest.store (true); }
    bool hasFailed() const  { return failed.load(); }

    std::function<void()> onDoubleClick;
    void paint (juce::Graphics& g) override { g.fillAll (juce::Colours::black); }
    void resized() override { if (getHeight() > 0) aspectNow.store ((float) getWidth() / (float) getHeight()); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (getWidth() <= 0 || getHeight() <= 0) return;
        const float u = juce::jlimit (0.0f, 1.0f, (float) e.position.x / (float) getWidth());
        const float v = juce::jlimit (0.0f, 1.0f, 1.0f - (float) e.position.y / (float) getHeight());
        const juce::SpinLock::ScopedLockType lock (dragLock);
        lastMouseU = u;
        lastMouseV = v;
        hasMouseDown = true;
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (getWidth() <= 0 || getHeight() <= 0) return;
        const float u = juce::jlimit (0.0f, 1.0f, (float) e.position.x / (float) getWidth());
        const float v = juce::jlimit (0.0f, 1.0f, 1.0f - (float) e.position.y / (float) getHeight());
        const juce::SpinLock::ScopedLockType lock (dragLock);
        if (! hasMouseDown) { lastMouseU = u; lastMouseV = v; hasMouseDown = true; return; }
        const float du = u - lastMouseU, dv = v - lastMouseV;
        lastMouseU = u;
        lastMouseV = v;
        if (du * du + dv * dv > 1e-7f && dragQueue.size() < 16)
            dragQueue.push_back ({ u, v, du, dv });
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        {
            const juce::SpinLock::ScopedLockType lock (dragLock);
            hasMouseDown = false;
        }
        if (e.getNumberOfClicks() == 1 && ! e.mouseWasDraggedSinceMouseDown()) reshuffle();
    }
    void mouseDoubleClick (const juce::MouseEvent&) override { if (onDoubleClick) onDoubleClick(); }

protected:
    struct DragImpulse { float x, y, dx, dy; };
    std::vector<DragImpulse> consumeDrags()
    {
        const juce::SpinLock::ScopedLockType lock (dragLock);
        std::vector<DragImpulse> out;
        out.swap (dragQueue);
        return out;
    }

    // derived classes call start() at the end of their constructor and stop() first thing in their destructor
    void start() { context.attachTo (*this); }
    void stop()  { context.detach(); }

    virtual bool createSim() = 0;               // GL thread: compile, allocate. false = failed
    virtual void stepSim (float dt) = 0;        // GL thread: advance the simulation
    virtual void drawSim (int w, int h) = 0;    // GL thread: final pass into the bound framebuffer
    virtual void releaseSim() = 0;
    virtual void onReshuffle() {}

    //--------------------------------------------------------------------------
    struct Target { GLuint tex = 0, fbo = 0; int w = 0, h = 0; };
    struct Pair { Target a, b; Target& r() { return a; } Target& w() { return b; } void swap() { std::swap (a, b); } };

    Target makeTarget (int w, int h, GLenum ifmt, GLenum type, GLenum filter, GLenum wrap, const void* data = nullptr,
                       float c0 = 0.0f, float c1 = 0.0f, float c2 = 0.0f, float c3 = 1.0f)
    {
        using namespace juce::gl;
        Target t; t.w = w; t.h = h;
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
    void freeTarget (Target& t)
    {
        using namespace juce::gl;
        if (t.fbo != 0) glDeleteFramebuffers (1, &t.fbo);
        if (t.tex != 0) glDeleteTextures (1, &t.tex);
        t = {};
    }
    void freePair (Pair& p) { freeTarget (p.a); freeTarget (p.b); }

    std::unique_ptr<juce::OpenGLShaderProgram> compile (const juce::String& fs, const juce::String& vs = {})
    {
        auto p = std::make_unique<juce::OpenGLShaderProgram> (context);
        if (p->addVertexShader (vs.isEmpty() ? juce::String (quadVS()) : vs) && p->addFragmentShader (fs) && p->link())
            return p;
        DBG (p->getLastError());
        return nullptr;
    }

    void bindTarget (const Target& t) { using namespace juce::gl; glBindFramebuffer (GL_FRAMEBUFFER, t.fbo); glViewport (0, 0, t.w, t.h); }
    void bindTex (juce::OpenGLShaderProgram& p, const char* name, int unit, GLuint tex)
    {
        using namespace juce::gl;
        glActiveTexture ((GLenum) (GL_TEXTURE0 + unit));
        glBindTexture (GL_TEXTURE_2D, tex);
        p.setUniform (name, (GLint) unit);
    }
    void drawQuad() { juce::gl::glDrawArrays (juce::gl::GL_TRIANGLES, 0, 3); }
    void bindScreen (int w, int h) { using namespace juce::gl; glBindFramebuffer (GL_FRAMEBUFFER, (GLuint) defaultFbo); glViewport (0, 0, w, h); }

    // the rounded-corner mask and colour theme uniforms used by the final pass
    void setFrameUniforms (juce::OpenGLShaderProgram& p, int w, int h)
    {
        p.setUniform ("uRes", (GLfloat) w, (GLfloat) h);
        const float pxPerUnit = getHeight() > 0 ? (float) h / (float) getHeight() : 1.0f;
        p.setUniform ("uRadius", lookNow.radius * pxPerUnit);
        static const char* names[] { "uK0", "uK1", "uK2", "uK3" };
        for (int i = 0; i < 4; ++i) p.setUniform (names[i], lookNow.corner[i][0], lookNow.corner[i][1], lookNow.corner[i][2]);
        p.setUniform ("uInk", lookNow.ink[0], lookNow.ink[1], lookNow.ink[2]);
        static const char* cols[] { "uP0", "uP1", "uP2", "uP3" };
        for (int i = 0; i < 4; ++i) p.setUniform (cols[i], pal[i][0], pal[i][1], pal[i][2]);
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
uniform vec2 uRes; uniform float uRadius; uniform vec3 uK0, uK1, uK2, uK3, uInk;
uniform vec3 uP0, uP1, uP2, uP3;
vec3 frameMask(vec3 col, vec2 uv){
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

    // ---- audio state, refreshed every frame on the GL thread
    static constexpr int kAudioW = 128;
    float bass = 0.0f, mid = 0.0f, high = 0.0f, level = 0.0f, hit = 0.0f, hitEnv = 0.0f, lfo1 = 0.0f, lfo2 = 0.0f, rise = 0.0f;
    float pal[4][3] {};      // current colour theme (cross-fades when changed)
    float aspect = 16.0f / 9.0f;
    juce::Random rng;
    juce::OpenGLContext context;
    GLint defaultFbo = 0;
    GLuint audioTex = 0;     // kAudioW x 2 R32F texture: row 0 (y=0.25) spectrum, row 1 (y=0.75) waveform
    bool targetsOk = true;

private:
    struct Look { float theme[4][3] {}, ink[3] { 1, 1, 1 }, corner[4][3] {}; float radius = 0.0f; };

    static constexpr int fftOrder = 11, fftSize = 1 << fftOrder;

    void analyse (float dt)
    {
        const float* ring = feed.ring();
        const int mask = feed.ringSize() - 1;
        const int w = feed.writePos();
        const float sr = (float) feed.sampleRate();
        for (int i = 0; i < fftSize; ++i)
            fftData[(size_t) i] = ring[(size_t) ((w - fftSize + i) & mask)] * window[(size_t) i];
        std::fill (fftData.begin() + fftSize, fftData.end(), 0.0f);
        fft.performFrequencyOnlyForwardTransform (fftData.data());

        const float specUp = 1.0f - std::exp (-dt * 18.0f);
        const float specDn = 1.0f - std::exp (-dt * 4.0f);
        float sum[3] {}; int cnt[3] {};
        for (int b = 0; b < kAudioW; ++b)
        {
            const float f = 30.0f * std::pow (16000.0f / 30.0f, (float) b / (float) (kAudioW - 1));
            const float binF = f * (float) fftSize / sr;
            const int b0 = juce::jlimit (1, fftSize / 2 - 2, (int) binF);
            const float fr = juce::jlimit (0.0f, 1.0f, binF - (float) b0);
            const float mag = fftData[(size_t) b0] + fr * (fftData[(size_t) b0 + 1] - fftData[(size_t) b0]);
            const float db = juce::Decibels::gainToDecibels (mag / ((float) fftSize * 0.25f), -100.0f) + 3.0f * std::log2 (f / 1000.0f);
            const float val = juce::jlimit (0.0f, 1.0f, juce::jmap (db, -62.0f, 3.0f, 0.0f, 1.0f));
            auto& s = audioData[(size_t) b];
            s += (val > s ? specUp : specDn) * (val - s);
            const int g = f < 160.0f ? 0 : (f < 2200.0f ? 1 : 2);
            sum[g] += val; ++cnt[g];
        }

        // row 1: zero-crossing-locked smoothed waveform (2048 samples, stride 16)
        constexpr int waveSpan = 2048, waveStride = waveSpan / kAudioW;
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
            const float v = juce::jlimit (-1.0f, 1.0f, ring[(size_t) ((start + i * waveStride) & mask)]);
            auto& dst = audioData[(size_t) (kAudioW + i)];
            dst += waveAlpha * (v - dst);
        }

        auto ease = [dt] (float& v, float target, float up, float down)
        { v += (1.0f - std::exp (-dt * (target > v ? up : down))) * (target - v); };
        ease (bass, cnt[0] ? juce::jmin (1.0f, 1.6f * sum[0] / (float) cnt[0]) : 0.0f, 14.0f, 3.0f);
        ease (mid,  cnt[1] ? juce::jmin (1.0f, 1.6f * sum[1] / (float) cnt[1]) : 0.0f, 12.0f, 2.5f);
        ease (high, cnt[2] ? juce::jmin (1.0f, 1.8f * sum[2] / (float) cnt[2]) : 0.0f, 16.0f, 4.0f);

        float peak = 0.0f;
        for (int i = 0; i < 1024; ++i) peak = juce::jmax (peak, std::abs (ring[(size_t) ((w - 1024 + i) & mask)]));
        peak = juce::jmin (1.0f, peak);
        ease (level, peak, 14.0f, 3.0f);

        hit = 0.0f;
        if (hitCooldown > 0.0f) hitCooldown -= dt;
        else if (peak > avgPeak * 1.45f + 0.04f) { hit = juce::jmin (1.0f, 0.4f + peak); hitCooldown = 0.15f; }
        avgPeak = avgPeak * 0.88f + peak * 0.12f;
        hitEnv = juce::jmax (hitEnv * std::exp (-dt * 5.0f), hit);

        ease (lfo1, juce::jlimit (-1.0f, 1.0f, feed.lfo1()), 6.0f, 6.0f);
        ease (lfo2, juce::jlimit (-1.0f, 1.0f, feed.lfo2()), 6.0f, 6.0f);
        ease (rise, juce::jlimit (0.0f, 1.0f, feed.rise()), 6.0f, 6.0f);
    }

    // the colour themes: four colours each (Mycelium uses the first three)
    void updatePalette (float dt, float simTime)
    {
        static const float table[][4][3] {
            { { 1.0f, 0.28f, 0.55f }, { 0.25f, 0.80f, 1.0f }, { 1.0f, 0.72f, 0.30f }, { 0.55f, 0.25f, 1.0f } },   // Neon
            { { 0, 0, 0 }, { 0, 0, 0 }, { 0, 0, 0 }, { 0, 0, 0 } },                                               // Theme (filled below)
            { { 0.10f, 0.90f, 0.75f }, { 0.20f, 0.55f, 1.0f }, { 0.45f, 0.30f, 1.0f }, { 0.60f, 1.0f, 0.50f } },  // Bioluminescent
            { { 1.0f, 0.25f, 0.08f }, { 1.0f, 0.55f, 0.12f }, { 1.0f, 0.86f, 0.40f }, { 0.80f, 0.10f, 0.25f } },  // Ember
            { { 0.20f, 1.0f, 0.55f }, { 0.55f, 0.30f, 1.0f }, { 0.20f, 0.85f, 1.0f }, { 1.0f, 0.40f, 0.80f } },   // Aurora
            { { 0.78f, 0.92f, 1.0f }, { 0.40f, 0.70f, 1.0f }, { 0.80f, 0.75f, 1.0f }, { 0.50f, 1.0f, 0.95f } },   // Glacier
            { { 0.70f, 1.0f, 0.15f }, { 0.75f, 0.20f, 1.0f }, { 0.20f, 1.0f, 0.60f }, { 1.0f, 0.90f, 0.20f } },   // Toxic
            { { 1.0f, 0.78f, 0.30f }, { 0.60f, 0.30f, 1.0f }, { 1.0f, 0.95f, 0.85f }, { 0.90f, 0.35f, 0.50f } },  // Royal
            { { 0.90f, 0.08f, 0.12f }, { 1.0f, 0.45f, 0.35f }, { 0.55f, 0.05f, 0.25f }, { 1.0f, 0.80f, 0.70f } }, // Blood Moon
            { { 0.92f, 0.94f, 1.0f }, { 0.60f, 0.65f, 0.78f }, { 1.0f, 1.0f, 1.0f }, { 0.75f, 0.80f, 0.92f } },   // Silver
            { { 1.0f, 0.40f, 0.85f }, { 0.30f, 0.90f, 1.0f }, { 0.60f, 0.40f, 1.0f }, { 1.0f, 0.75f, 0.50f } },   // Vaporwave
        };
        constexpr int numFixed = (int) (sizeof (table) / sizeof (table[0]));
        auto colours = [&] (int idx, int k, int c)
        {
            if (idx == 1) return lookNow.theme[k][c];
            return table[idx][k][c];
        };
        float target[4][3];
        const int setting = paletteSetting.load();
        if (setting == 0)
        {
            // Cycle: drift through the fixed themes, 20 s each, with long cross-fades
            const float pos = std::fmod (simTime / 20.0f, (float) (numFixed - 1));
            int a = (int) pos; const float f = pos - (float) a;
            int ia = a >= 1 ? a + 1 : a, ib = (a + 1) % (numFixed - 1); ib = ib >= 1 ? ib + 1 : ib;   // skip Theme
            const float s = juce::jlimit (0.0f, 1.0f, (f - 0.6f) / 0.4f);
            for (int k = 0; k < 4; ++k) for (int c = 0; c < 3; ++c) target[k][c] = colours (ia, k, c) + (colours (ib, k, c) - colours (ia, k, c)) * s * s * (3.0f - 2.0f * s);
        }
        else
            for (int k = 0; k < 4; ++k) for (int c = 0; c < 3; ++c) target[k][c] = colours (juce::jlimit (0, numFixed - 1, setting - 1), k, c);

        const float a = paletteInit ? 1.0f - std::exp (-dt * 2.5f) : 1.0f;
        paletteInit = true;
        for (int k = 0; k < 4; ++k) for (int c = 0; c < 3; ++c) pal[k][c] += a * (target[k][c] - pal[k][c]);
    }

    void newOpenGLContextCreated() override
    {
        using namespace juce::gl;
        glGetIntegerv (GL_FRAMEBUFFER_BINDING, &defaultFbo);
        glGenVertexArrays (1, &vao);
        glBindVertexArray (vao);

        glGenTextures (1, &audioTex);
        glBindTexture (GL_TEXTURE_2D, audioTex);
        glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glPixelStorei (GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D (GL_TEXTURE_2D, 0, GL_R32F, kAudioW, 2, 0, GL_RED, GL_FLOAT, audioData.data());
        glBindTexture (GL_TEXTURE_2D, 0);

        aspect = juce::jlimit (1.1f, 2.6f, aspectNow.load());
        targetsOk = true;
        const bool ok = createSim() && targetsOk;
        glBindVertexArray (0);
        if (! ok) failed.store (true);
        lastTime = juce::Time::getMillisecondCounterHiRes() * 0.001;
    }

    void renderOpenGL() override
    {
        using namespace juce::gl;
        const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
        const float dt = (float) juce::jlimit (0.0, 0.1, now - lastTime);
        lastTime = now;
        time += dt;

        glGetIntegerv (GL_FRAMEBUFFER_BINDING, &defaultFbo);
        GLint vp[4] {};
        glGetIntegerv (GL_VIEWPORT, vp);
        if (failed.load()) { glClearColor (0, 0, 0, 1); glClear (GL_COLOR_BUFFER_BIT); return; }

        {
            const juce::SpinLock::ScopedLockType lock (lookLock);
            lookNow = look;
        }
        analyse (dt);
        if (audioTex != 0)
        {
            glBindTexture (GL_TEXTURE_2D, audioTex);
            glPixelStorei (GL_UNPACK_ALIGNMENT, 1);
            glTexSubImage2D (GL_TEXTURE_2D, 0, 0, 0, kAudioW, 2, GL_RED, GL_FLOAT, audioData.data());
            glBindTexture (GL_TEXTURE_2D, 0);
        }
        updatePalette (dt, time);

        glBindVertexArray (vao);
        glDisable (GL_DEPTH_TEST);
        glDisable (GL_BLEND);
        if (reshuffleRequest.exchange (false)) onReshuffle();
        stepSim (dt);
        bindScreen (juce::jmax (1, (int) vp[2]), juce::jmax (1, (int) vp[3]));
        drawSim (juce::jmax (1, (int) vp[2]), juce::jmax (1, (int) vp[3]));
        glBindVertexArray (0);
        glUseProgram (0);
        glActiveTexture (GL_TEXTURE0);
        glBindTexture (GL_TEXTURE_2D, 0);
    }

    void openGLContextClosing() override
    {
        using namespace juce::gl;
        releaseSim();
        if (audioTex != 0) glDeleteTextures (1, &audioTex);
        if (vao != 0) glDeleteVertexArrays (1, &vao);
        audioTex = vao = 0;
    }

    VizFeed& feed;
    std::atomic<bool> failed { false }, reshuffleRequest { false };
    std::atomic<int> paletteSetting { 1 };
    std::atomic<float> aspectNow { 16.0f / 9.0f };
    juce::SpinLock lookLock, dragLock;
    Look look, lookNow;
    std::vector<DragImpulse> dragQueue;
    float lastMouseU = 0.5f, lastMouseV = 0.5f;
    bool hasMouseDown = false;
    bool paletteInit = false;
    GLuint vao = 0;
    double lastTime = 0.0;
    float time = 0.0f, avgPeak = 0.0f, hitCooldown = 0.0f;
    juce::dsp::FFT fft { fftOrder };
    std::array<float, fftSize> window {};
    std::array<float, 2 * fftSize> fftData {};
    std::array<float, 2 * kAudioW> audioData {};
};

//==============================================================================
// Ink Bloom: stable fluids (MacCormack advection, vorticity + curl ambient flow,
//            pressure projection, 3-point liquid silk lighting, separable bloom)
//==============================================================================
class InkGL : public GpuSim
{
public:
    explicit InkGL (VizFeed& f, int dyeWidth = 1536) : GpuSim (f), targetDW (dyeWidth) { start(); }
    ~InkGL() override { stop(); }

private:
    static constexpr float kSpeed = 0.55f;   // the whole fluid runs at about half speed: slow, heavy ink

    bool createSim() override
    {
        using namespace juce::gl;
        GLint maxTex = 4096;
        glGetIntegerv (GL_MAX_TEXTURE_SIZE, &maxTex);
        DW = juce::jlimit (1024, juce::jmin (2048, (int) maxTex), targetDW);
        DH = juce::jmax (384, (int) std::round ((float) DW / aspect));
        SW = DW >= 1920 ? 512 : 384;
        SH = juce::jmax (96, (int) std::round ((float) SW / aspect));
        BW = juce::jmax (192, DW / 4);
        BH = juce::jmax (108, DH / 4);

        auto half = [this] (int w, int h) { return Pair { makeTarget (w, h, GL_RGBA16F, GL_HALF_FLOAT, GL_LINEAR, GL_CLAMP_TO_EDGE),
                                                          makeTarget (w, h, GL_RGBA16F, GL_HALF_FLOAT, GL_LINEAR, GL_CLAMP_TO_EDGE) }; };
        vel = half (SW, SH); prs = half (SW, SH); dye = half (DW, DH);
        div = makeTarget (SW, SH, GL_RGBA16F, GL_HALF_FLOAT, GL_LINEAR, GL_CLAMP_TO_EDGE);
        curl = makeTarget (SW, SH, GL_RGBA16F, GL_HALF_FLOAT, GL_LINEAR, GL_CLAMP_TO_EDGE);
        dyeTmp1 = makeTarget (DW, DH, GL_RGBA16F, GL_HALF_FLOAT, GL_LINEAR, GL_CLAMP_TO_EDGE);
        dyeTmp2 = makeTarget (DW, DH, GL_RGBA16F, GL_HALF_FLOAT, GL_LINEAR, GL_CLAMP_TO_EDGE);
        bloomA  = makeTarget (BW, BH, GL_RGBA16F, GL_HALF_FLOAT, GL_LINEAR, GL_CLAMP_TO_EDGE);
        bloomB  = makeTarget (BW, BH, GL_RGBA16F, GL_HALF_FLOAT, GL_LINEAR, GL_CLAMP_TO_EDGE);

        const auto H = head();
        pSplat = compile (H + R"(uniform sampler2D uT; uniform vec2 uPt; uniform vec3 uCol; uniform float uR, uAsp, uReplace;
            void main(){
              vec2 p = vUv - uPt; p.x *= uAsp;
              float g = exp(-dot(p, p) / max(uR, 1e-6));
              vec3 old = texture(uT, vUv).rgb;
              vec3 v = mix(old + g * uCol, mix(old, max(old * 0.45, uCol), clamp(g * 1.15, 0.0, 1.0)), uReplace);
              if (any(isnan(v)) || any(isinf(v))) v = vec3(0.0);
              o = vec4(v, 1.0);
            })");
        pAdv = compile (H + R"(uniform sampler2D uV, uS; uniform vec2 uTx; uniform float uDt, uDiss;
            void main(){
              vec2 c = clamp(vUv - uDt * texture(uV, vUv).xy * uTx, vec2(0.0005), vec2(0.9995));
              vec3 v = texture(uS, c).rgb / (1.0 + max(0.0, uDiss * abs(uDt)));
              if (any(isnan(v)) || any(isinf(v))) v = vec3(0.0);
              o = vec4(clamp(v, -2000.0, 2000.0), 1.0);
            })");
        pMac = compile (H + R"(uniform sampler2D uV, uPhiN, uPhiHat, uPhiHatN; uniform vec2 uVelTx, uSrcTx; uniform float uDt, uDiss;
            void main(){
              vec2 p = clamp(vUv - uDt * texture(uV, vUv).xy * uVelTx, uSrcTx * 0.5, 1.0 - uSrcTx * 0.5);
              vec2 st = p / uSrcTx - 0.5;
              vec2 base = (floor(st) + 0.5) * uSrcTx;
              vec3 n00 = texture(uPhiN, base).rgb;
              vec3 n10 = texture(uPhiN, base + vec2(uSrcTx.x, 0.0)).rgb;
              vec3 n01 = texture(uPhiN, base + vec2(0.0, uSrcTx.y)).rgb;
              vec3 n11 = texture(uPhiN, base + uSrcTx).rgb;
              vec3 mn = min(min(n00, n10), min(n01, n11));
              vec3 mx = max(max(n00, n10), max(n01, n11));
              vec3 res = texture(uPhiHat, vUv).rgb + 0.5 * (texture(uPhiN, vUv).rgb - texture(uPhiHatN, vUv).rgb);
              res = clamp(res, mn, mx);
              res = max(vec3(0.0), res) / (1.0 + max(0.0, uDiss * uDt));
              if (any(isnan(res)) || any(isinf(res))) res = vec3(0.0);
              o = vec4(clamp(res, 0.0, 12.0), 1.0);
            })");
        pCurl = compile (H + R"(uniform sampler2D uV; uniform vec2 uTx;
            void main(){ float L=texture(uV,vUv-vec2(uTx.x,0.)).y, R=texture(uV,vUv+vec2(uTx.x,0.)).y, T=texture(uV,vUv+vec2(0.,uTx.y)).x, B=texture(uV,vUv-vec2(0.,uTx.y)).x;
              o = vec4(0.5*(R-L-T+B),0.,0.,1.); })");
        pVort = compile (H + R"(uniform sampler2D uV, uC; uniform vec2 uTx; uniform float uCurl, uDt, uT, uAmbient;
            void main(){
              float L=texture(uC,vUv-vec2(uTx.x,0.)).x, R=texture(uC,vUv+vec2(uTx.x,0.)).x, T=texture(uC,vUv+vec2(0.,uTx.y)).x, B=texture(uC,vUv-vec2(0.,uTx.y)).x, C=texture(uC,vUv).x;
              vec2 f = 0.5*vec2(abs(T)-abs(B), abs(R)-abs(L)); f /= length(f)+1e-4; f *= uCurl*C; f.y *= -1.0;
              vec2 np = vUv * vec2(3.6, 2.2) + vec2(uT * 0.04, -uT * 0.03);
              float eps = 0.02;
              vec2 cn = vec2(n2(np + vec2(0.0, eps)) - n2(np - vec2(0.0, eps)),
                            -(n2(np + vec2(eps, 0.0)) - n2(np - vec2(eps, 0.0)))) / (2.0 * eps);
              vec2 v = texture(uV, vUv).xy + (f + cn * uAmbient) * uDt;
              if (any(isnan(v)) || any(isinf(v))) v = vec2(0.0);
              o = vec4(clamp(v, -2000.0, 2000.0), 0.0, 1.0);
            })");
        pDiv = compile (H + R"(uniform sampler2D uV; uniform vec2 uTx;
            void main(){ float L=texture(uV,vUv-vec2(uTx.x,0.)).x, R=texture(uV,vUv+vec2(uTx.x,0.)).x, T=texture(uV,vUv+vec2(0.,uTx.y)).y, B=texture(uV,vUv-vec2(0.,uTx.y)).y;
              vec2 C = texture(uV,vUv).xy;
              if (vUv.x-uTx.x < 0.) L = -C.x; if (vUv.x+uTx.x > 1.) R = -C.x; if (vUv.y+uTx.y > 1.) T = -C.y; if (vUv.y-uTx.y < 0.) B = -C.y;
              o = vec4(0.5*(R-L+T-B),0.,0.,1.); })");
        pScale = compile (H + R"(uniform sampler2D uT; uniform float uK; void main(){ o = vec4(texture(uT,vUv).rgb*uK, 1.0); })");
        pJac = compile (H + R"(uniform sampler2D uP, uD; uniform vec2 uTx;
            void main(){ float L=texture(uP,vUv-vec2(uTx.x,0.)).x, R=texture(uP,vUv+vec2(uTx.x,0.)).x, T=texture(uP,vUv+vec2(0.,uTx.y)).x, B=texture(uP,vUv-vec2(0.,uTx.y)).x;
              float p = (L+R+B+T-texture(uD,vUv).x)*0.25; if (isnan(p) || isinf(p)) p = 0.0; o = vec4(clamp(p,-10000.0,10000.0),0.,0.,1.); })");
        pGrad = compile (H + R"(uniform sampler2D uP, uV; uniform vec2 uTx;
            void main(){ float L=texture(uP,vUv-vec2(uTx.x,0.)).x, R=texture(uP,vUv+vec2(uTx.x,0.)).x, T=texture(uP,vUv+vec2(0.,uTx.y)).x, B=texture(uP,vUv-vec2(0.,uTx.y)).x;
              vec2 v = texture(uV,vUv).xy - vec2(R-L, T-B); if (any(isnan(v)) || any(isinf(v))) v = vec2(0.0);
              o = vec4(clamp(v, -2000.0, 2000.0), 0., 1.); })");
        pBloom = compile (H + R"(uniform sampler2D uD; uniform vec2 uTx;
            void main(){
              vec3 c = 0.25 * (
                texture(uD, vUv + vec2(-uTx.x, -uTx.y)).rgb +
                texture(uD, vUv + vec2( uTx.x, -uTx.y)).rgb +
                texture(uD, vUv + vec2(-uTx.x,  uTx.y)).rgb +
                texture(uD, vUv + vec2( uTx.x,  uTx.y)).rgb);
              float l = dot(max(c, vec3(0.0)), vec3(0.2126, 0.7152, 0.0722));
              vec3 g = max(c, vec3(0.0)) * smoothstep(0.06, 0.65, l);
              if (any(isnan(g)) || any(isinf(g))) g = vec3(0.0);
              o = vec4(clamp(g, 0.0, 4.0), 1.0);
            })");
        pBlur = compile (H + R"(uniform sampler2D uT; uniform vec2 uDir;
            void main(){
              vec3 s = texture(uT, vUv).rgb * 0.227027;
              s += (texture(uT, vUv + uDir * 1.0).rgb + texture(uT, vUv - uDir * 1.0).rgb) * 0.1945946;
              s += (texture(uT, vUv + uDir * 2.0).rgb + texture(uT, vUv - uDir * 2.0).rgb) * 0.1216216;
              s += (texture(uT, vUv + uDir * 3.0).rgb + texture(uT, vUv - uDir * 3.0).rgb) * 0.054054;
              s += (texture(uT, vUv + uDir * 4.0).rgb + texture(uT, vUv - uDir * 4.0).rgb) * 0.016216;
              o = vec4(clamp(s, 0.0, 4.0), 1.0);
            })");
        pShow = compile (H + R"(uniform sampler2D uD, uB, uAudio; uniform vec2 uTx; uniform float uT, uLev, uHit, uRise, uAsp;
            float lumOf(vec3 x){ return dot(max(x, vec3(0.0)), vec3(0.2126, 0.7152, 0.0722)); }
            float hAt(vec2 uv){ return log(1.0 + lumOf(texture(uD, uv).rgb) * 2.4); }
            void main(){
              vec3 c0 = max(texture(uD, vUv).rgb, vec3(0.0));
              vec3 cRing = 0.25 * (
                max(texture(uD, vUv + vec2(-uTx.x, -uTx.y)).rgb, vec3(0.0)) +
                max(texture(uD, vUv + vec2( uTx.x, -uTx.y)).rgb, vec3(0.0)) +
                max(texture(uD, vUv + vec2(-uTx.x,  uTx.y)).rgb, vec3(0.0)) +
                max(texture(uD, vUv + vec2( uTx.x,  uTx.y)).rgb, vec3(0.0)));
              vec3 c = max(c0 + (c0 - cRing) * 0.28, vec3(0.0));
              vec2 s1 = uTx, s2 = uTx * 3.0;
              float hTL = hAt(vUv + vec2(-s1.x,  s1.y)), hT = hAt(vUv + vec2(0.0,  s1.y)), hTR = hAt(vUv + vec2( s1.x,  s1.y));
              float hL  = hAt(vUv + vec2(-s1.x,  0.0)),                                      hR  = hAt(vUv + vec2( s1.x,  0.0));
              float hBL = hAt(vUv + vec2(-s1.x, -s1.y)), hB = hAt(vUv + vec2(0.0, -s1.y)), hBR = hAt(vUv + vec2( s1.x, -s1.y));
              vec2 g1 = vec2((hTR + 2.0*hR + hBR) - (hTL + 2.0*hL + hBL),
                             (hTL + 2.0*hT + hTR) - (hBL + 2.0*hB + hBR)) * 0.25;
              vec2 g2 = vec2(hAt(vUv + vec2(s2.x, 0.0)) - hAt(vUv - vec2(s2.x, 0.0)),
                             hAt(vUv + vec2(0.0, s2.y)) - hAt(vUv - vec2(0.0, s2.y))) * 0.5;
              vec2 grad = g1 * 0.62 + g2 * 0.38;
              vec3 n = normalize(vec3(-grad.x * 3.8, -grad.y * 3.8, 0.34));

              vec3 L1 = normalize(vec3(-0.46, 0.58, 0.67));
              vec3 L2 = normalize(vec3( 0.62, -0.42, 0.56));
              vec3 H1 = normalize(L1 + vec3(0.0, 0.0, 1.0));
              vec3 H2 = normalize(L2 + vec3(0.0, 0.0, 1.0));
              float dif1 = max(dot(n, L1), 0.0);
              float dif2 = max(dot(n, L2), 0.0);
              float sp1 = pow(max(dot(n, H1), 0.0), 108.0);
              float sat = pow(max(dot(n, H1), 0.0), 18.0);
              float sp2 = pow(max(dot(n, H2), 0.0), 42.0);

              float lum = lumOf(c);
              float mappedLum = 1.0 - exp(-lum * 2.05);
              vec3 chroma = c / (lum + 1e-4);
              vec3 ink = mix(chroma * mappedLum, 1.0 - exp(-c * 2.15), smoothstep(0.65, 2.2, lum) * 0.42);
              float inkLum = lumOf(ink);
              ink = max(vec3(0.0), mix(vec3(inkLum), ink, 1.16));

              float m = clamp(1.0 - exp(-lum * 2.6), 0.0, 1.0);
              float wetMask = smoothstep(0.04, 0.35, m);
              vec3 rimTint = mix(uP1, uP2, 0.5);
              vec3 lit = ink * (0.42 + 0.68 * dif1 + 0.24 * dif2 * mix(vec3(1.0), uP1, 0.45));
              lit += vec3(1.0, 0.97, 0.94) * sp1 * 0.58 * wetMask;
              lit += mix(ink, vec3(1.0), 0.4) * sat * 0.10 * wetMask;
              lit += mix(rimTint, vec3(1.0), 0.25) * sp2 * 0.26 * wetMask;

              float edge = smoothstep(0.02, 0.16, m) * (1.0 - smoothstep(0.16, 0.65, m));
              float ridge = smoothstep(0.15, 0.75, length(n.xy)) * smoothstep(0.06, 0.35, m);
              float spBand = texture(uAudio, vec2(clamp(m, 0.02, 0.98), 0.25)).r;
              vec3 irid = 0.5 + 0.5 * cos(6.28318 * (vec3(0.0, 0.33, 0.67) + m * 2.2 + length(n.xy) * 0.4 + uT * 0.025 + spBand * 0.18));
              lit += mix(irid, rimTint, 0.35) * ((edge * 0.09 + ridge * 0.06) * (0.85 + 0.75 * spBand));

              vec2 q = vUv - 0.5; q.x *= uAsp * 0.85;
              float glowEnv = exp(-dot(q, q) * 2.6);
              vec3 bg = vec3(0.015, 0.016, 0.028) + mix(uP3, uP0, 0.35) * 0.11 * glowEnv * (0.45 + 0.85 * uLev + 0.55 * uHit + 0.45 * uRise);
              vec3 col = bg * (1.0 - m * 0.92) + lit;
              col += texture(uB, vUv).rgb * (0.30 + 0.18 * uLev + 0.22 * uHit + 0.14 * uRise);
              col *= 1.0 - dot(q, q) * 0.28;
              col = col / (1.0 + col * 0.18);
              o = vec4(frameMask(clamp(col, 0.0, 1.0), vUv), 1.0);
            })");
        poured = false;   // the first pour waits for the colour theme, on the first step
        return pSplat && pAdv && pMac && pCurl && pVort && pDiv && pScale && pJac && pGrad && pBloom && pBlur && pShow;
    }

    void releaseSim() override
    {
        for (auto* p : { &pSplat, &pAdv, &pMac, &pCurl, &pVort, &pDiv, &pScale, &pJac, &pGrad, &pBloom, &pBlur, &pShow }) p->reset();
        freePair (vel); freePair (prs); freePair (dye);
        freeTarget (div); freeTarget (curl);
        freeTarget (dyeTmp1); freeTarget (dyeTmp2);
        freeTarget (bloomA); freeTarget (bloomB);
    }

    void splat (Pair& T, float x, float y, float r, float g, float b, float radius, float replace = 0.0f)
    {
        pSplat->use();
        bindTex (*pSplat, "uT", 0, T.r().tex);
        pSplat->setUniform ("uPt", x, y);
        pSplat->setUniform ("uCol", r, g, b);
        pSplat->setUniform ("uR", radius);
        pSplat->setUniform ("uAsp", aspect);
        pSplat->setUniform ("uReplace", replace);
        bindTarget (T.w()); drawQuad(); T.swap();
    }
    void dyeSplat (float x, float y, int colour, float amount, float radius, float replace = 0.0f)
    {
        const auto& c = pal[colour & 3];
        splat (dye, x, y, c[0] * amount, c[1] * amount, c[2] * amount, radius, replace);
    }

    void onReshuffle() override
    {
        // six sculpted counter-swirling jets across the frame + fine highlight filaments
        const float velScale = (float) SW / 256.0f;
        for (int i = 0; i < 6; ++i)
        {
            const float x = 0.15f + 0.70f * ((float) i + 0.25f + 0.5f * rng.nextFloat()) / 6.0f;
            const float y = 0.22f + rng.nextFloat() * 0.56f;
            const float a = rng.nextFloat() * 6.2832f;
            const float spd = (240.0f + 120.0f * rng.nextFloat()) * velScale;
            splat (vel, x, y, std::cos (a) * spd, std::sin (a) * spd, 0.0f, 0.0045f);
            dyeSplat (x, y, i, 0.92f, 0.0024f, 0.55f);
            splat (dye, x + std::cos (a) * 0.014f, y + std::sin (a) * 0.014f,
                   0.75f * pal[(i + 2) & 3][0] + 0.20f, 0.75f * pal[(i + 2) & 3][1] + 0.20f, 0.75f * pal[(i + 2) & 3][2] + 0.22f,
                   0.00055f, 0.50f);
        }
    }

    void stepSim (float realDt) override
    {
        using namespace juce::gl;
        const float dt = juce::jmin (realDt, 1.0f / 30.0f) * kSpeed;
        const float dtNorm = juce::jlimit (0.2f, 2.5f, realDt * 60.0f);
        const float velScale = (float) SW / 256.0f;
        t += dt;
        if (! poured) { poured = true; for (int i = 0; i < 2; ++i) onReshuffle(); }
        const float tx[2] { 1.0f / (float) SW, 1.0f / (float) SH };

        // two wide Lissajous/figure-8 primary silk streams
        const float repPrimary = 1.0f - std::pow (1.0f - 0.48f, dtNorm);
        for (int i = 0; i < 2; ++i)
        {
            const float fi = (float) i;
            const float ph = t * (0.22f + 0.04f * fi) + fi * 3.14159f + lfo1 * 0.45f;
            const float x = juce::jlimit (0.08f, 0.92f, 0.5f + 0.34f * std::sin (ph));
            const float y = juce::jlimit (0.12f, 0.88f, 0.5f + 0.28f * std::sin (ph * 2.0f + 0.6f * fi));
            const float dx = 0.34f * std::cos (ph);
            const float dy = 0.56f * std::cos (ph * 2.0f + 0.6f * fi);
            const float len = std::sqrt (dx * dx + dy * dy) + 1e-4f;
            const float dirX = dx / len, dirY = dy / len;
            const float sw = std::sin (t * 0.45f + fi * 1.9f) * 0.45f;
            const float F = (95.0f + 290.0f * bass + 140.0f * rise) * velScale;
            splat (vel, x, y, (dirX - dirY * sw) * F, (dirY + dirX * sw) * F, 0.0f, 0.0038f * (1.0f + 0.7f * bass));
            const float amt = 0.62f + 0.58f * bass + 0.22f * mid + 0.30f * rise;
            const int colour = (i * 2 + (int) (t * 0.06f)) & 3;
            dyeSplat (x, y, colour, amt, 0.0014f * (1.0f + 0.65f * bass), repPrimary);
        }

        // two finer filigree counter-eddy streams weaving crisp ribbons into shear zones
        const float repFiligree = 1.0f - std::pow (1.0f - 0.55f, dtNorm);
        for (int i = 0; i < 2; ++i)
        {
            const float fi = (float) i;
            const float a = -t * (0.18f + 0.05f * fi) + fi * 3.14159f + std::cos (t * 0.11f + fi) * 0.55f - lfo2 * 0.4f;
            const float r = 0.16f + 0.09f * std::sin (t * 0.23f + fi * 2.1f);
            const float x = juce::jlimit (0.08f, 0.92f, 0.5f + std::cos (a) * r / aspect * 1.35f);
            const float y = juce::jlimit (0.12f, 0.88f, 0.5f + std::sin (a) * r);
            const float F = (75.0f + 210.0f * mid + 110.0f * bass + 95.0f * rise) * velScale;
            splat (vel, x, y, std::sin (a) * F, -std::cos (a) * F, 0.0f, 0.0020f * (1.0f + 0.5f * mid));
            const int colour = (1 + i * 2 + (int) (t * 0.08f)) & 3;
            const float amt = 0.55f + 0.50f * mid + 0.35f * bass + 0.25f * rise;
            dyeSplat (x, y, colour, amt, 0.00065f * (1.0f + 0.5f * mid), repFiligree);
        }

        // interactive mouse drag stirring and ribbon painting
        for (const auto& d : consumeDrags())
        {
            const float vx = juce::jlimit (-900.0f * velScale, 900.0f * velScale, d.dx * (float) SW * 18.0f);
            const float vy = juce::jlimit (-900.0f * velScale, 900.0f * velScale, d.dy * (float) SH * 18.0f);
            splat (vel, d.x, d.y, vx, vy, 0.0f, 0.0026f);
            dyeSplat (d.x, d.y, (int) (t * 0.35f) & 3, 0.82f, 0.00085f, 0.52f);
        }

        // a hit blooms outward into a 10-petal spiral rosette from the centre
        if (hit > 0.05f)
        {
            const float off = rng.nextFloat() * 6.2832f;
            for (int k = 0; k < 10; ++k)
            {
                const float a = off + (float) k / 10.0f * 6.2832f;
                const float x = 0.5f + std::cos (a) * 0.032f / aspect, y = 0.5f + std::sin (a) * 0.032f;
                const float twist = a + 0.42f;
                const float spd = 680.0f * hit * velScale;
                splat (vel, x, y, std::cos (twist) * spd, std::sin (twist) * spd, 0.0f, 0.0012f);
                dyeSplat (x, y, k, 0.72f * hit, 0.00075f, 0.56f);
            }
        }

        // highs: delicate glowing micro-comets that curl into miniature paisleys
        if (rng.nextFloat() < high * 0.22f * dtNorm)
        {
            const float x = 0.1f + rng.nextFloat() * 0.8f, y = 0.1f + rng.nextFloat() * 0.8f;
            const float a = rng.nextFloat() * 6.2832f;
            const float spd = 160.0f * high * velScale;
            splat (vel, x, y, std::cos (a) * spd, std::sin (a) * spd, 0.0f, 0.0008f);
            const auto& hc = pal[(int) (rng.nextFloat() * 4.0f) & 3];
            splat (dye, x, y, (hc[0] * 0.65f + 0.35f) * 0.75f * high,
                              (hc[1] * 0.65f + 0.35f) * 0.75f * high,
                              (hc[2] * 0.65f + 0.35f) * 0.75f * high, 0.00028f, 0.45f);
        }

        auto pass = [&] (juce::OpenGLShaderProgram& p, Target& out)
        {
            p.setUniform ("uTx", tx[0], tx[1]);
            bindTarget (out); drawQuad();
        };
        pCurl->use(); bindTex (*pCurl, "uV", 0, vel.r().tex); pass (*pCurl, curl);
        pVort->use(); bindTex (*pVort, "uV", 0, vel.r().tex); bindTex (*pVort, "uC", 1, curl.tex);
        pVort->setUniform ("uCurl", 4.5f + 10.5f * mid + 4.0f * rise); pVort->setUniform ("uDt", dt);
        pVort->setUniform ("uT", t); pVort->setUniform ("uAmbient", velScale * (5.0f + 9.0f * rise));
        pass (*pVort, vel.w()); vel.swap();
        pDiv->use(); bindTex (*pDiv, "uV", 0, vel.r().tex); pass (*pDiv, div);
        pScale->use(); bindTex (*pScale, "uT", 0, prs.r().tex); pScale->setUniform ("uK", 0.85f); bindTarget (prs.w()); drawQuad(); prs.swap();
        pJac->use();
        for (int i = 0; i < 28; ++i)
        {
            bindTex (*pJac, "uP", 0, prs.r().tex); bindTex (*pJac, "uD", 1, div.tex);
            pass (*pJac, prs.w()); prs.swap();
        }
        pGrad->use(); bindTex (*pGrad, "uP", 0, prs.r().tex); bindTex (*pGrad, "uV", 1, vel.r().tex); pass (*pGrad, vel.w()); vel.swap();

        // velocity semi-Lagrangian advection
        pAdv->use();
        bindTex (*pAdv, "uV", 0, vel.r().tex); bindTex (*pAdv, "uS", 1, vel.r().tex);
        pAdv->setUniform ("uDt", dt); pAdv->setUniform ("uDiss", 0.22f); pass (*pAdv, vel.w()); vel.swap();

        // dye MacCormack advection (forward -> backward -> clamped error correction)
        bindTex (*pAdv, "uV", 0, vel.r().tex); bindTex (*pAdv, "uS", 1, dye.r().tex);
        pAdv->setUniform ("uDt", dt); pAdv->setUniform ("uDiss", 0.0f); pass (*pAdv, dyeTmp1);
        bindTex (*pAdv, "uV", 0, vel.r().tex); bindTex (*pAdv, "uS", 1, dyeTmp1.tex);
        pAdv->setUniform ("uDt", -dt); pAdv->setUniform ("uDiss", 0.0f); pass (*pAdv, dyeTmp2);

        pMac->use();
        bindTex (*pMac, "uV", 0, vel.r().tex);
        bindTex (*pMac, "uPhiN", 1, dye.r().tex);
        bindTex (*pMac, "uPhiHat", 2, dyeTmp1.tex);
        bindTex (*pMac, "uPhiHatN", 3, dyeTmp2.tex);
        pMac->setUniform ("uVelTx", tx[0], tx[1]);
        pMac->setUniform ("uSrcTx", 1.0f / (float) DW, 1.0f / (float) DH);
        pMac->setUniform ("uDt", dt);
        pMac->setUniform ("uDiss", 0.065f + 0.11f * (1.0f - level));
        bindTarget (dye.w()); drawQuad(); dye.swap();
    }

    void drawSim (int w, int h) override
    {
        pBloom->use();
        bindTex (*pBloom, "uD", 0, dye.r().tex);
        pBloom->setUniform ("uTx", 1.0f / (float) DW, 1.0f / (float) DH);
        bindTarget (bloomA); drawQuad();

        pBlur->use();
        bindTex (*pBlur, "uT", 0, bloomA.tex);
        pBlur->setUniform ("uDir", 1.65f / (float) BW, 0.0f);
        bindTarget (bloomB); drawQuad();

        bindTex (*pBlur, "uT", 0, bloomB.tex);
        pBlur->setUniform ("uDir", 0.0f, 1.65f / (float) BH);
        bindTarget (bloomA); drawQuad();

        bindScreen (w, h);
        pShow->use();
        bindTex (*pShow, "uD", 0, dye.r().tex);
        bindTex (*pShow, "uB", 1, bloomA.tex);
        bindTex (*pShow, "uAudio", 2, audioTex);
        pShow->setUniform ("uTx", 1.0f / (float) DW, 1.0f / (float) DH);
        pShow->setUniform ("uT", t);
        pShow->setUniform ("uLev", level);
        pShow->setUniform ("uHit", hitEnv);
        pShow->setUniform ("uRise", rise);
        pShow->setUniform ("uAsp", aspect);
        setFrameUniforms (*pShow, w, h);
        drawQuad();
    }

    int targetDW = 1536, SW = 384, SH = 216, DW = 1536, DH = 864, BW = 384, BH = 216;
    Pair vel, prs, dye;
    Target div, curl, dyeTmp1, dyeTmp2, bloomA, bloomB;
    bool poured = false;
    std::unique_ptr<juce::OpenGLShaderProgram> pSplat, pAdv, pMac, pCurl, pVort, pDiv, pScale, pJac, pGrad, pBloom, pBlur, pShow;
    float t = 0.0f;
};

//==============================================================================
// Mycelium: 4K Physarum slime-mould agents in three colonies with synaptic bloom
//==============================================================================
class MyceliumGL : public GpuSim
{
public:
    MyceliumGL (VizFeed& f, int agentSide = 320) : GpuSim (f), side (agentSide) { start(); }
    ~MyceliumGL() override { stop(); }

private:
    bool createSim() override
    {
        using namespace juce::gl;
        GLint maxTex = 4096;
        glGetIntegerv (GL_MAX_TEXTURE_SIZE, &maxTex);
        TW = juce::jmin ((int) maxTex, side >= 400 ? 2048 : (side >= 300 ? 1536 : 1024));
        TH = juce::jmax (384, (int) std::round ((float) TW / aspect));
        BW = juce::jmax (192, TW / 4);
        BH = juce::jmax (108, TH / 4);
        const auto data = seedAgents (0);
        agents = { makeTarget (side, side, GL_RGBA32F, GL_FLOAT, GL_NEAREST, GL_CLAMP_TO_EDGE, data.data()),
                   makeTarget (side, side, GL_RGBA32F, GL_FLOAT, GL_NEAREST, GL_CLAMP_TO_EDGE, data.data()) };
        trail = { makeTarget (TW, TH, GL_RGBA16F, GL_HALF_FLOAT, GL_LINEAR, GL_REPEAT),
                  makeTarget (TW, TH, GL_RGBA16F, GL_HALF_FLOAT, GL_LINEAR, GL_REPEAT) };
        bloomA = makeTarget (BW, BH, GL_RGBA16F, GL_HALF_FLOAT, GL_LINEAR, GL_CLAMP_TO_EDGE);
        bloomB = makeTarget (BW, BH, GL_RGBA16F, GL_HALF_FLOAT, GL_LINEAR, GL_CLAMP_TO_EDGE);

        const auto H = head();
        pAgent = compile (H + R"(uniform sampler2D uA, uTr; uniform vec2 uTR; uniform float uT, uSpeed, uSA, uSD, uTurn, uRnd, uAsp, uFlow;
            vec3 maskOf(float s){ return s < 0.5 ? vec3(1.,0.,0.) : (s < 1.5 ? vec3(0.,1.,0.) : vec3(0.,0.,1.)); }
            float sense(vec2 pos, float ang, vec3 m){
              vec3 t = texture(uTr, pos + vec2(cos(ang), sin(ang))*uSD/uTR).rgb;
              return dot(t, m) - 0.55*dot(t, vec3(1.0)-m);
            }
            void main(){
              vec4 ag = texelFetch(uA, ivec2(gl_FragCoord.xy), 0);
              vec2 pos = ag.xy; float ang = ag.z; vec3 m = maskOf(ag.w);
              float F = sense(pos, ang, m), FL = sense(pos, ang+uSA, m), FR = sense(pos, ang-uSA, m);
              float r = hash(pos*1731.0 + vec2(uT, uT*1.3));
              if (F > FL && F > FR) {}
              else if (F < FL && F < FR) ang += (r-0.5)*2.0*uTurn;
              else if (FL > FR) ang += uTurn*(0.7+0.3*r);
              else ang -= uTurn*(0.7+0.3*r);
              ang += (hash(pos*913.0 + uT*2.1)-0.5)*uRnd;
              vec2 c = pos-0.5; c.x *= uAsp;
              ang += sin(atan(c.y, c.x) + 1.5708 - ang)*uFlow;
              pos += vec2(cos(ang), sin(ang))/uTR*uSpeed;
              o = vec4(fract(pos), mod(ang, 6.2831853), ag.w);
            })");
        pDeposit = compile (R"(#version 150
            in vec3 vCol; uniform float uDep; out vec4 o;
            void main(){ o = vec4(vCol*uDep, 0.0); })",
            R"(#version 150
            uniform sampler2D uA; uniform float uSide; out vec3 vCol;
            void main(){
              int s = int(uSide); int id = gl_VertexID;
              vec4 ag = texelFetch(uA, ivec2(id % s, id / s), 0);
              gl_Position = vec4(ag.xy*2.0-1.0, 0.0, 1.0);
              vCol = ag.w < 0.5 ? vec3(1.,0.,0.) : (ag.w < 1.5 ? vec3(0.,1.,0.) : vec3(0.,0.,1.));
            })");
        pDiffuse = compile (H + R"(uniform sampler2D uTr; uniform vec2 uTx; uniform float uDecay;
            void main(){ vec3 s = vec3(0.);
              for (int y = -1; y <= 1; y++) for (int x = -1; x <= 1; x++) s += texture(uTr, vUv+vec2(x,y)*uTx).rgb;
              s /= 9.0; vec3 c = texture(uTr,vUv).rgb; o = vec4(min(mix(c, s, 0.36)*uDecay, vec3(48.0)), 1.0); })");
        pNutr = compile (H + R"(uniform sampler2D uTr; uniform vec2 uPt; uniform vec3 uCol; uniform float uR, uAsp;
            void main(){
              vec2 p = vUv - uPt; p.x *= uAsp;
              float g = exp(-dot(p, p) / max(uR, 1e-6));
              o = vec4(min(texture(uTr, vUv).rgb + g * uCol, vec3(48.0)), 1.0);
            })");
        pBloom = compile (H + R"(uniform sampler2D uTr; uniform vec2 uTx;
            void main(){
              vec3 c = 0.25 * (
                texture(uTr, vUv + vec2(-uTx.x, -uTx.y)).rgb +
                texture(uTr, vUv + vec2( uTx.x, -uTx.y)).rgb +
                texture(uTr, vUv + vec2(-uTx.x,  uTx.y)).rgb +
                texture(uTr, vUv + vec2( uTx.x,  uTx.y)).rgb);
              vec3 col = c.r * uP0 + c.g * uP1 + c.b * uP2;
              float l = dot(col, vec3(0.2126, 0.7152, 0.0722));
              vec3 g = col * smoothstep(0.15, 2.2, l) * 0.22;
              o = vec4(clamp(g, 0.0, 4.0), 1.0);
            })");
        pBlur = compile (H + R"(uniform sampler2D uT; uniform vec2 uDir;
            void main(){
              vec3 s = texture(uT, vUv).rgb * 0.227027;
              s += (texture(uT, vUv + uDir * 1.0).rgb + texture(uT, vUv - uDir * 1.0).rgb) * 0.1945946;
              s += (texture(uT, vUv + uDir * 2.0).rgb + texture(uT, vUv - uDir * 2.0).rgb) * 0.1216216;
              s += (texture(uT, vUv + uDir * 3.0).rgb + texture(uT, vUv - uDir * 3.0).rgb) * 0.054054;
              s += (texture(uT, vUv + uDir * 4.0).rgb + texture(uT, vUv - uDir * 4.0).rgb) * 0.016216;
              o = vec4(clamp(s, 0.0, 4.0), 1.0);
            })");
        pShow = compile (H + R"(uniform sampler2D uTr, uB, uAudio; uniform vec2 uTx; uniform float uT, uLev, uHit, uRise, uAsp;
            float lumOf(vec3 x){ return dot(max(x, vec3(0.0)), vec3(0.2126, 0.7152, 0.0722)); }
            float hAt(vec2 uv){ vec3 t = texture(uTr, uv).rgb; return log(1.0 + (t.r + t.g + t.b) * 0.55); }
            void main(){
              vec3 t = texture(uTr, vUv).rgb;
              vec2 s1 = uTx;
              float hTL = hAt(vUv + vec2(-s1.x,  s1.y)), hT = hAt(vUv + vec2(0.0,  s1.y)), hTR = hAt(vUv + vec2( s1.x,  s1.y));
              float hL  = hAt(vUv + vec2(-s1.x,  0.0)),                                      hR  = hAt(vUv + vec2( s1.x,  0.0));
              float hBL = hAt(vUv + vec2(-s1.x, -s1.y)), hB = hAt(vUv + vec2(0.0, -s1.y)), hBR = hAt(vUv + vec2( s1.x, -s1.y));
              vec2 grad = vec2((hTR + 2.0*hR + hBR) - (hTL + 2.0*hL + hBL),
                               (hTL + 2.0*hT + hTR) - (hBL + 2.0*hB + hBR)) * 0.25;
              vec3 n = normalize(vec3(-grad.x * 2.8, -grad.y * 2.8, 0.38));

              vec3 L1 = normalize(vec3(-0.45, 0.60, 0.66));
              vec3 H1 = normalize(L1 + vec3(0.0, 0.0, 1.0));
              float dif = 0.58 + 0.55 * max(dot(n, L1), 0.0);
              float sp  = pow(max(dot(n, H1), 0.0), 72.0);

              vec3 raw = t.r * uP0 + t.g * uP1 + t.b * uP2;
              float gain = 0.22 * (0.9 + 0.85 * uLev + 0.65 * uHit + 0.45 * uRise);
              vec3 scaled = raw * gain;
              float lum = lumOf(scaled);
              float mapped = 1.0 - exp(-lum * 1.45);
              vec3 veins = (scaled / (lum + 1e-4)) * mapped;
              veins = mix(veins, 1.0 - exp(-scaled * 1.35), smoothstep(0.6, 2.0, lum) * 0.45);
              float syn = clamp((min(t.r, t.g) + min(t.g, t.b) + min(t.b, t.r)) * 0.09, 0.0, 1.0);
              float spWave = texture(uAudio, vec2(clamp(mapped, 0.02, 0.98), 0.25)).r;
              vec3 lit = veins * dif + mix(uP3, vec3(1.0), 0.45) * syn * (0.45 + 0.6 * spWave)
                       + vec3(0.95, 0.98, 1.0) * sp * 0.34 * smoothstep(0.08, 0.55, mapped);

              vec2 q = vUv - 0.5; q.x *= uAsp * 0.82;
              vec3 bg = vec3(0.012, 0.015, 0.022) + mix(uP3, uP0, 0.4) * 0.075 * exp(-dot(q, q) * 2.5) * (0.45 + 0.85 * uLev + 0.5 * uRise);
              vec3 col = bg + lit + texture(uB, vUv).rgb * (0.55 + 0.35 * uLev + 0.45 * uHit + 0.30 * uRise);
              col *= 1.0 - dot(q, q) * 0.28;
              col = col / (1.0 + col * 0.16);
              o = vec4(frameMask(clamp(col, 0.0, 1.0), vUv), 1.0);
            })");
        return pAgent && pDeposit && pDiffuse && pNutr && pBloom && pBlur && pShow;
    }

    void releaseSim() override
    {
        for (auto* p : { &pAgent, &pDeposit, &pDiffuse, &pNutr, &pBloom, &pBlur, &pShow }) p->reset();
        freePair (agents); freePair (trail);
        freeTarget (bloomA); freeTarget (bloomB);
    }

    // starting layouts: a disc, a ring, three separate colonies, or scattered everywhere
    std::vector<float> seedAgents (int seedLayout)
    {
        const int n = side * side;
        std::vector<float> d ((size_t) n * 4);
        for (int i = 0; i < n; ++i)
        {
            const int species = i % 3;
            float x, y, ang;
            const float th = rng.nextFloat() * 6.2832f;
            switch (seedLayout)
            {
                case 1:  { const float r = 0.30f + 0.04f * rng.nextFloat(); x = 0.5f + std::cos (th) * r / aspect; y = 0.5f + std::sin (th) * r; ang = th + 3.1416f; break; }
                case 2:  { const float ca = (float) species * 2.094f + 0.5f, r = 0.12f * std::sqrt (rng.nextFloat());
                           x = 0.5f + (std::cos (ca) * 0.25f + std::cos (th) * r) / aspect; y = 0.5f + std::sin (ca) * 0.25f + std::sin (th) * r; ang = rng.nextFloat() * 6.2832f; break; }
                case 3:  { x = rng.nextFloat(); y = rng.nextFloat(); ang = rng.nextFloat() * 6.2832f; break; }
                default: { const float r = 0.32f * std::sqrt (rng.nextFloat()); x = 0.5f + std::cos (th) * r / aspect; y = 0.5f + std::sin (th) * r;
                           ang = th + (rng.nextBool() ? 0.0f : 3.1416f); break; }
            }
            d[(size_t) i * 4] = x; d[(size_t) i * 4 + 1] = y; d[(size_t) i * 4 + 2] = ang; d[(size_t) i * 4 + 3] = (float) species;
        }
        return d;
    }

    void onReshuffle() override
    {
        using namespace juce::gl;
        layout = (layout + 1) % 4;
        const auto data = seedAgents (layout);
        glBindTexture (GL_TEXTURE_2D, agents.r().tex);
        glTexSubImage2D (GL_TEXTURE_2D, 0, 0, 0, side, side, GL_RGBA, GL_FLOAT, data.data());
    }

    void stepSim (float dt) override
    {
        using namespace juce::gl;
        t += dt;
        const int steps = juce::jlimit (1, 4, (int) std::round (dt * 120.0f));
        const int n = side * side;
        const float resScale = (float) TW / 768.0f;

        // dragging paints nutrient pheromone trails that agents immediately swarm and bridge
        for (const auto& d : consumeDrags())
        {
            pNutr->use();
            bindTex (*pNutr, "uTr", 0, trail.r().tex);
            pNutr->setUniform ("uPt", d.x, d.y);
            const int sp = (int) (t * 0.6f) % 3;
            pNutr->setUniform ("uCol", sp == 0 ? 5.5f : 0.8f, sp == 1 ? 5.5f : 0.8f, sp == 2 ? 5.5f : 0.8f);
            pNutr->setUniform ("uR", 0.0011f);
            pNutr->setUniform ("uAsp", aspect);
            bindTarget (trail.w()); drawQuad(); trail.swap();
        }

        for (int s = 0; s < steps; ++s)
        {
            pAgent->use();
            bindTex (*pAgent, "uA", 0, agents.r().tex);
            bindTex (*pAgent, "uTr", 1, trail.r().tex);
            pAgent->setUniform ("uTR", (GLfloat) TW, (GLfloat) TH);
            pAgent->setUniform ("uT", t + (float) s * 0.37f);
            pAgent->setUniform ("uSpeed", (0.9f + 1.4f * bass + 2.2f * hitEnv + 0.8f * rise) * resScale);
            pAgent->setUniform ("uSA", 0.38f + 0.5f * mid + 0.12f * lfo1);
            pAgent->setUniform ("uSD", (8.0f + 11.0f * bass) * resScale);
            pAgent->setUniform ("uTurn", 0.25f + 0.35f * mid);
            pAgent->setUniform ("uRnd", 0.05f + 1.3f * hitEnv);
            pAgent->setUniform ("uAsp", aspect);
            pAgent->setUniform ("uFlow", 0.015f + 0.05f * bass + 0.02f * lfo2);
            bindTarget (agents.w()); drawQuad(); agents.swap();

            bindTarget (trail.r());
            glEnable (GL_BLEND);
            glBlendFunc (GL_ONE, GL_ONE);
            pDeposit->use();
            bindTex (*pDeposit, "uA", 0, agents.r().tex);
            pDeposit->setUniform ("uSide", (GLfloat) side);
            pDeposit->setUniform ("uDep", 0.35f + 0.5f * level);
            glDrawArrays (GL_POINTS, 0, n);
            glDisable (GL_BLEND);

            pDiffuse->use();
            bindTex (*pDiffuse, "uTr", 0, trail.r().tex);
            pDiffuse->setUniform ("uTx", 1.0f / (float) TW, 1.0f / (float) TH);
            pDiffuse->setUniform ("uDecay", 0.955f - 0.045f * high);
            bindTarget (trail.w()); drawQuad(); trail.swap();
        }
    }

    void drawSim (int w, int h) override
    {
        pBloom->use();
        bindTex (*pBloom, "uTr", 0, trail.r().tex);
        pBloom->setUniform ("uTx", 1.0f / (float) TW, 1.0f / (float) TH);
        for (int i = 0; i < 4; ++i)
        {
            static const char* cols[] { "uP0", "uP1", "uP2", "uP3" };
            pBloom->setUniform (cols[i], pal[i][0], pal[i][1], pal[i][2]);
        }
        bindTarget (bloomA); drawQuad();

        pBlur->use();
        bindTex (*pBlur, "uT", 0, bloomA.tex);
        pBlur->setUniform ("uDir", 1.65f / (float) BW, 0.0f);
        bindTarget (bloomB); drawQuad();

        bindTex (*pBlur, "uT", 0, bloomB.tex);
        pBlur->setUniform ("uDir", 0.0f, 1.65f / (float) BH);
        bindTarget (bloomA); drawQuad();

        bindScreen (w, h);
        pShow->use();
        bindTex (*pShow, "uTr", 0, trail.r().tex);
        bindTex (*pShow, "uB", 1, bloomA.tex);
        bindTex (*pShow, "uAudio", 2, audioTex);
        pShow->setUniform ("uTx", 1.0f / (float) TW, 1.0f / (float) TH);
        pShow->setUniform ("uT", t);
        pShow->setUniform ("uLev", level);
        pShow->setUniform ("uHit", hitEnv);
        pShow->setUniform ("uRise", rise);
        pShow->setUniform ("uAsp", aspect);
        setFrameUniforms (*pShow, w, h);
        drawQuad();
    }

    int side = 320, TW = 1536, TH = 864, BW = 384, BH = 216, layout = 0;
    Pair agents, trail;
    Target bloomA, bloomB;
    std::unique_ptr<juce::OpenGLShaderProgram> pAgent, pDeposit, pDiffuse, pNutr, pBloom, pBlur, pShow;
    float t = 0.0f;
};
