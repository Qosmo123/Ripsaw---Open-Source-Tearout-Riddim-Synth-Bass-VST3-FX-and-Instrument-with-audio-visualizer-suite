#pragma once
#include "VizCore.h"
#include "VizWorldsClassic.h"
#include "VizWorldsNew.h"

//==============================================================================
// Unified single-OpenGL-3.2-context host for all 9 Ripsaw visual worlds.
// Keeps one persistent GL context alive across mode switches, runs the shared
// VizAudio brain & 16-palette cross-fader, manages adaptive 4K render scaling,
// and drives smooth dip-to-bloom Showcase transitions and Auto-Evolve.
//==============================================================================
class VizHost : public juce::Component, private juce::OpenGLRenderer
{
public:
    VizHost (VizFeed& f, VizQuality q)
        : feed (f), gl (context, q)
    {
        setOpaque (true);
        context.setOpenGLVersionRequired (juce::OpenGLContext::openGL3_2);
        context.setRenderer (this);
        context.setContinuousRepainting (true);
        context.setComponentPaintingEnabled (false);
        context.setSwapInterval (1);
        context.attachTo (*this);
    }

    ~VizHost() override
    {
        context.detach();
    }

    void setWorld (int worldIdx, bool smoothTransition = false)
    {
        const int w = juce::jlimit (0, kNumWorlds - 1, worldIdx);
        worldIndex.store (w);
        const juce::SpinLock::ScopedLockType lock (ctrlLock);
        pendingWorld = w;
        pendingWorldImmediate = ! smoothTransition;
        pendingSub = -1;
    }

    void setSubMode (int subIdx, bool immediate = false)
    {
        const int n = VizRegistry::subModeNames (worldIndex.load()).size();
        const int s = juce::jlimit (0, juce::jmax (0, n - 1), subIdx);
        subModeIndex.store (s);
        const juce::SpinLock::ScopedLockType lock (ctrlLock);
        pendingSub = s;
        pendingSubImmediate = immediate;
    }

    void nextSubMode()
    {
        const int w = worldIndex.load();
        const int n = VizRegistry::subModeNames (w).size();
        if (n <= 0) return;
        const int next = (subModeIndex.load() + 1) % n;
        setSubMode (next, false);
        notifyState (w, next);
    }

    void setPalette (int palIdx)
    {
        paletteSetting.store (juce::jlimit (0, VizRegistry::paletteNames().size() - 1, palIdx));
    }

    void setAutoMode (VizAutoMode m)
    {
        autoMode.store ((int) m);
        const juce::SpinLock::ScopedLockType lock (ctrlLock);
        resetAutoTimers = true;
    }

    void setTheme (const Theme& t, const std::array<juce::Colour, 4>& corners, float radius)
    {
        VizLook l;
        auto put = [] (float* d, juce::Colour c)
        {
            d[0] = c.getFloatRed();
            d[1] = c.getFloatGreen();
            d[2] = c.getFloatBlue();
        };
        put (l.theme[0], t.dump);
        put (l.theme[1], t.holoCyan);
        put (l.theme[2], t.pump);
        put (l.theme[3], t.holoPurple);
        put (l.bg, t.dark ? t.bg : juce::Colour (0xff0b0b10));
        put (l.ink, t.ink);
        for (size_t i = 0; i < 4; ++i) put (l.corner[i], corners[i]);
        l.radius = radius;
        l.dark = t.dark ? 1.0f : 0.0f;
        l.scan = t.scanlines ? 1.0f : 0.0f;
        l.glow = t.glow;
        const juce::SpinLock::ScopedLockType lock (lookLock);
        pendingLook = l;
    }

    int getWorld() const noexcept       { return worldIndex.load(); }
    int getSubMode() const noexcept     { return subModeIndex.load(); }
    int getPalette() const noexcept     { return paletteSetting.load(); }
    VizAutoMode getAutoMode() const noexcept { return (VizAutoMode) autoMode.load(); }
    bool hasFailed() const noexcept     { return failed.load(); }

    std::function<void()> onDoubleClick;
    std::function<void (int world, int subMode)> onStateChanged;
    std::function<int (int world)> paletteLookup;

    void paint (juce::Graphics& g) override { g.fillAll (juce::Colours::black); }

    void resized() override
    {
        if (getHeight() > 0)
        {
            aspectNow.store ((float) getWidth() / (float) getHeight());
            heightNow.store ((float) getHeight());
        }
    }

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
        if (e.getNumberOfClicks() == 1 && ! e.mouseWasDraggedSinceMouseDown())
            clickRequest.store (true);
    }

    void mouseDoubleClick (const juce::MouseEvent&) override
    {
        if (onDoubleClick) onDoubleClick();
    }

    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel) override
    {
        const juce::SpinLock::ScopedLockType lock (dragLock);
        wheelQueue += wheel.deltaY;
    }

private:
    static std::unique_ptr<VizWorld> createWorldInstance (int idx)
    {
        switch (juce::jlimit (0, kNumWorlds - 1, idx))
        {
            case WorldGoo:           return std::make_unique<GooWorld>();
            case WorldParticles:     return std::make_unique<ParticleWorld>();
            case WorldInk:           return std::make_unique<InkWorld>();
            case WorldMycelium:      return std::make_unique<MyceliumWorld>();
            case WorldBiolume:       return std::make_unique<BiolumeWorld>();
            case WorldAether:        return std::make_unique<AetherWorld>();
            case WorldSingularity:   return std::make_unique<SingularityWorld>();
            case WorldHyperFractal:  return std::make_unique<HyperFractalWorld>();
            case WorldMorphogenesis: return std::make_unique<MorphogenesisWorld>();
            default:                 return std::make_unique<GooWorld>();
        }
    }

    void notifyState (int w, int s)
    {
        if (! onStateChanged) return;
        juce::Component::SafePointer<VizHost> sp (this);
        juce::MessageManager::callAsync ([sp, w, s]
        {
            if (sp != nullptr && sp->onStateChanged)
                sp->onStateChanged (w, s);
        });
    }

    bool swapToWorld (int w)
    {
        if (activeWorld != nullptr)
        {
            activeWorld->release (gl);
            activeWorld.reset();
        }
        gl.targetsOk = true;
        gl.renderScale = 1.0f;
        frameAvg = 1.0 / 60.0;
        scaleTimer = 0.0;

        activeWorld = createWorldInstance (w);
        if (! activeWorld->create (gl) || ! gl.targetsOk)
        {
            activeWorld->release (gl);
            activeWorld.reset();
            return false;
        }
        activeWorldIdx = w;
        return true;
    }

    void newOpenGLContextCreated() override
    {
        using namespace juce::gl;
        glGetIntegerv (GL_FRAMEBUFFER_BINDING, &gl.defaultFbo);
        glGenVertexArrays (1, &gl.vao);
        glBindVertexArray (gl.vao);

        glGenTextures (1, &gl.audioTex);
        glBindTexture (GL_TEXTURE_2D, gl.audioTex);
        glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glPixelStorei (GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D (GL_TEXTURE_2D, 0, GL_R32F, VizAudio::kAudioW, 2, 0, GL_RED, GL_FLOAT, audioData.data());
        glBindTexture (GL_TEXTURE_2D, 0);

        gl.aspect = juce::jlimit (1.1f, 2.6f, aspectNow.load());
        gl.compHeight = heightNow.load();
        if (! gl.initShared())
        {
            failed.store (true);
            glBindVertexArray (0);
            return;
        }

        int initW = worldIndex.load();
        int initS = subModeIndex.load();
        {
            const juce::SpinLock::ScopedLockType lock (ctrlLock);
            if (pendingWorld >= 0) initW = pendingWorld;
            if (pendingSub >= 0) initS = pendingSub;
            pendingWorld = -1;
            pendingSub = -1;
        }

        if (! swapToWorld (initW))
        {
            failed.store (true);
            glBindVertexArray (0);
            return;
        }
        activeWorld->setSubMode (initS, true);
        subModeIndex.store (activeWorld->getSubMode());
        glBindVertexArray (0);
        lastTime = juce::Time::getMillisecondCounterHiRes() * 0.001;
    }

    void renderOpenGL() override
    {
        using namespace juce::gl;
        const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
        const float dt = (float) juce::jlimit (0.001, 0.08, now - lastTime);
        lastTime = now;
        gl.time += dt;

        glGetIntegerv (GL_FRAMEBUFFER_BINDING, &gl.defaultFbo);
        GLint vp[4] {};
        glGetIntegerv (GL_VIEWPORT, vp);
        const int vpW = juce::jmax (1, (int) vp[2]);
        const int vpH = juce::jmax (1, (int) vp[3]);
        gl.aspect = (float) vpW / (float) vpH;
        gl.compHeight = heightNow.load();

        if (failed.load())
        {
            glClearColor (0.0f, 0.0f, 0.0f, 1.0f);
            glClear (GL_COLOR_BUFFER_BIT);
            return;
        }

        // ---- Adaptive 4K resolution scaling targeting 60 fps
        frameAvg = frameAvg * 0.92 + (double) dt * 0.08;
        if ((scaleTimer += dt) > 1.0)
        {
            scaleTimer = 0.0;
            if (frameAvg > 0.0185 && gl.renderScale > 0.65f)
                gl.renderScale = juce::jmax (0.65f, gl.renderScale * 0.92f);
            else if (frameAvg < 0.0155 && gl.renderScale < 1.0f)
                gl.renderScale = juce::jmin (1.0f, gl.renderScale * 1.05f);
        }

        {
            const juce::SpinLock::ScopedLockType lock (lookLock);
            gl.look = pendingLook;
        }

        gl.audio.analyse (feed, dt, audioData);
        if (gl.audioTex != 0)
        {
            glBindTexture (GL_TEXTURE_2D, gl.audioTex);
            glPixelStorei (GL_UNPACK_ALIGNMENT, 1);
            glTexSubImage2D (GL_TEXTURE_2D, 0, 0, 0, VizAudio::kAudioW, 2, GL_RED, GL_FLOAT, audioData.data());
            glBindTexture (GL_TEXTURE_2D, 0);
        }
        gl.updatePalette (paletteSetting.load(), dt);

        glBindVertexArray (gl.vao);
        glDisable (GL_DEPTH_TEST);
        glDisable (GL_BLEND);

        // ---- Pull pending world/submode commands & drags
        int reqWorld = -1, reqSub = -1;
        bool reqWorldImm = true, reqSubImm = false, resetTimers = false;
        {
            const juce::SpinLock::ScopedLockType lock (ctrlLock);
            reqWorld = pendingWorld;
            reqWorldImm = pendingWorldImmediate;
            reqSub = pendingSub;
            reqSubImm = pendingSubImmediate;
            resetTimers = resetAutoTimers;
            pendingWorld = -1;
            pendingSub = -1;
            resetAutoTimers = false;
        }
        if (resetTimers) { subTimer = 0.0f; worldTimer = 0.0f; }

        if (reqWorld >= 0 && reqWorld != activeWorldIdx)
        {
            if (reqWorldImm)
            {
                transState = 0;
                gl.transitionGain = 1.0f;
                gl.transitionBloom = 0.0f;
                if (! swapToWorld (reqWorld)) { failed.store (true); glBindVertexArray (0); return; }
                const int s = reqSub >= 0 ? reqSub : subModeIndex.load();
                activeWorld->setSubMode (s, true);
                subModeIndex.store (activeWorld->getSubMode());
            }
            else
            {
                queuedWorld = reqWorld;
                queuedSub = reqSub;
                transState = 1;
                transPhase = 0.0f;
            }
            subTimer = 0.0f;
            worldTimer = 0.0f;
        }
        else if (reqSub >= 0 && activeWorld != nullptr)
        {
            activeWorld->setSubMode (reqSub, reqSubImm);
            subModeIndex.store (activeWorld->getSubMode());
        }

        // ---- Showcase dip-to-bloom transition state machine
        if (transState == 1)
        {
            transPhase = juce::jmin (1.0f, transPhase + dt / 0.35f);
            const float sm = transPhase * transPhase * (3.0f - 2.0f * transPhase);
            gl.transitionGain = 1.0f - sm;
            gl.transitionBloom = std::sin (transPhase * 1.5707963f) * 0.38f;
            if (transPhase >= 1.0f)
            {
                if (! swapToWorld (queuedWorld)) { failed.store (true); glBindVertexArray (0); return; }
                const int s = queuedSub >= 0 ? queuedSub : 0;
                activeWorld->setSubMode (s, true);
                subModeIndex.store (activeWorld->getSubMode());
                transState = 2;
                transPhase = 0.0f;
            }
        }
        else if (transState == 2)
        {
            transPhase = juce::jmin (1.0f, transPhase + dt / 0.45f);
            const float sm = transPhase * transPhase * (3.0f - 2.0f * transPhase);
            gl.transitionGain = sm;
            gl.transitionBloom = (1.0f - transPhase) * 0.38f;
            if (transPhase >= 1.0f)
            {
                transState = 0;
                gl.transitionGain = 1.0f;
                gl.transitionBloom = 0.0f;
            }
        }

        // ---- Drags, wheel & canvas click
        std::vector<VizDrag> drags;
        float wheel = 0.0f;
        {
            const juce::SpinLock::ScopedLockType lock (dragLock);
            drags.swap (dragQueue);
            wheel = wheelQueue;
            wheelQueue = 0.0f;
        }
        if (activeWorld != nullptr)
        {
            if (std::abs (wheel) > 1e-4f) activeWorld->onWheel (wheel);
            if (clickRequest.exchange (false))
            {
                activeWorld->onClick (gl);
                const int ns = activeWorld->getSubMode();
                subModeIndex.store (ns);
                subTimer = 0.0f;
                notifyState (activeWorldIdx, ns);
            }
        }

        // ---- 3-state Auto mode (Off / Evolve / Showcase)
        const auto am = (VizAutoMode) autoMode.load();
        if (am != VizAutoMode::Off && activeWorld != nullptr && transState == 0)
        {
            subTimer += dt;
            if (am == VizAutoMode::Showcase) worldTimer += dt;

            if (am == VizAutoMode::Showcase
                && (worldTimer >= 45.0f || (worldTimer >= 36.0f && gl.audio.dropTrigger > 0.5f)))
            {
                worldTimer = 0.0f;
                subTimer = 0.0f;
                const int nextW = (activeWorldIdx + 1) % kNumWorlds;
                worldIndex.store (nextW);
                if (paletteSetting.load() != 0 && paletteLookup)
                    paletteSetting.store (paletteLookup (nextW));
                queuedWorld = nextW;
                queuedSub = 0;
                transState = 1;
                transPhase = 0.0f;
                notifyState (nextW, 0);
            }
            else if (subTimer >= 25.0f || (subTimer >= 16.0f && gl.audio.dropTrigger > 0.5f))
            {
                subTimer = 0.0f;
                const int nSub = juce::jmax (1, activeWorld->numSubModes());
                const int nextS = (activeWorld->getSubMode() + 1) % nSub;
                activeWorld->setSubMode (nextS, false);
                subModeIndex.store (nextS);
                notifyState (activeWorldIdx, nextS);
            }
        }

        if (activeWorld != nullptr)
        {
            activeWorld->step (gl, dt, drags);
            gl.bindScreen (vpW, vpH);
            activeWorld->draw (gl, vpW, vpH);
        }

        glBindVertexArray (0);
        glUseProgram (0);
        glActiveTexture (GL_TEXTURE0);
        glBindTexture (GL_TEXTURE_2D, 0);
    }

    void openGLContextClosing() override
    {
        using namespace juce::gl;
        if (activeWorld != nullptr)
        {
            activeWorld->release (gl);
            activeWorld.reset();
        }
        gl.releaseShared();
        if (gl.audioTex != 0) glDeleteTextures (1, &gl.audioTex);
        if (gl.vao != 0) glDeleteVertexArrays (1, &gl.vao);
        gl.audioTex = gl.vao = 0;
    }

    VizFeed& feed;
    juce::OpenGLContext context;
    VizGL gl;
    std::unique_ptr<VizWorld> activeWorld;
    int activeWorldIdx = 0;

    std::atomic<int> worldIndex { 0 }, subModeIndex { 0 }, paletteSetting { 1 }, autoMode { 0 };
    std::atomic<bool> failed { false }, clickRequest { false };
    std::atomic<float> aspectNow { 16.0f / 9.0f }, heightNow { 720.0f };

    juce::SpinLock ctrlLock, lookLock, dragLock;
    int pendingWorld = -1, pendingSub = -1, queuedWorld = 0, queuedSub = 0;
    bool pendingWorldImmediate = true, pendingSubImmediate = false, resetAutoTimers = false;
    int transState = 0;
    float transPhase = 0.0f, subTimer = 0.0f, worldTimer = 0.0f;

    VizLook pendingLook;
    std::vector<VizDrag> dragQueue;
    float lastMouseU = 0.5f, lastMouseV = 0.5f, wheelQueue = 0.0f;
    bool hasMouseDown = false;

    double lastTime = 0.0, frameAvg = 1.0 / 60.0, scaleTimer = 0.0;
    std::array<float, 2 * VizAudio::kAudioW> audioData {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VizHost)
};
