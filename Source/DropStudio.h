#pragma once
#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>
#include "DSP.h"

namespace rip
{
static constexpr double kStudioBars[6]     { 0.5, 1.0, 2.0, 4.0, 8.0, 16.0 };
static constexpr double kStudioGapBeats[7] { 0.0, 0.25, 0.5, 1.0, 2.0, 3.0, 4.0 };

// Club-calibrated sub root in 36.7 Hz .. 69.3 Hz (D1 .. C#2)
inline float studioSubHz (int key) noexcept
{
    const int k = juce::jlimit (0, 11, key);
    const int midi = 24 + k + (k < 2 ? 12 : 0);
    return 440.0f * std::exp2 ((float) (midi - 69) / 12.0f);
}

// Mid-register base pitch for riser synth layers (C3 = MIDI 48 +/- 2 octaves)
inline float studioToneBaseHz (int key, int octOffset) noexcept
{
    const int midi = 48 + juce::jlimit (0, 11, key) + juce::jlimit (-2, 2, octOffset) * 12;
    return 440.0f * std::exp2 ((float) (midi - 69) / 12.0f);
}

inline float studioEvalCurve (float t, int shape, float tension) noexcept
{
    t = juce::jlimit (0.0f, 1.0f, t);
    const float e = std::exp2 (juce::jlimit (-1.0f, 1.0f, tension) * 1.4f);
    switch (shape)
    {
        case 0:  return std::pow (t, 1.5f * e); // Exp
        case 1:  return std::pow (t, e);        // Linear
        case 2:  { const float s = t * t * (3.0f - 2.0f * t); return std::pow (s, e); } // S-Curve
        case 3:  return std::pow (t, 3.0f * e); // Late Rush
        case 4:
        {
            // Stepped: 8 tension tiers with short smoothstep ramps
            const float u = t * 8.0f;
            const float k = std::floor (u);
            const float f = u - k;
            const float sm = f * f * (3.0f - 2.0f * f);
            return juce::jlimit (0.0f, 1.0f, std::pow ((k + sm * 0.28f) / 8.0f, e));
        }
        default:
        {
            // Double Surge: mid-build swell -> mini dip -> final rush
            const float base = std::pow (t, e);
            return juce::jlimit (0.0f, 1.0f, base + 0.14f * std::sin (kTwoPi * t) * (1.0f - t));
        }
    }
}

struct DropStudioParams
{
    // Master
    bool on = false, solo = false;
    int trig = 1, bars = 3, key = 5, gap = 2, gapMode = 2, curveShape = 0;
    float level = 0.75f, tension = 0.25f, intensity = 0.0f;

    // Tone Synth
    bool toneOn = true;
    int toneMode = 0, toneStart = 0, toneGateRate = 2;
    float toneLvl = 0.55f, toneRange = 24.0f, toneChar = 0.45f, tonePulse = 0.25f, toneTone = 6000.0f, toneGate = 0.0f;

    // Noise & Air
    bool noiseOn = true;
    int noiseMode = 0;
    float noiseLvl = 0.60f, noiseFreq = 0.75f, noiseReso = 0.35f, noiseMotion = 0.50f, noiseSuck = 0.65f, noiseColor = 0.15f;

    // Build Roll
    bool rollOn = true;
    int rollMode = 0;
    float rollLvl = 0.65f, rollAccel = 0.65f, rollPitch = 10.0f, rollTight = 0.55f, rollTone = 0.50f, rollVel = 0.70f;
    float rollSpread = 0.0f, rollFlam = 0.0f;

    // Track Build FX
    bool fxOn = true;
    int fxTail = 0;
    float fxHp = 0.65f, fxWash = 0.45f, fxStutter = 0.0f, fxPitch = 0.0f, fxWidth = 0.35f, fxDip = 2.5f;

    // Drop Impact
    bool impOn = true;
    int impMode = 0;
    float impLvl = 0.80f, impSub = 0.80f, impDive = 0.55f, impDecay = 1.4f, impDown = 0.65f, impPunch = 0.60f;
    float impPump = 0.0f, impWidth = 0.5f;

    // Pre-Drop Callout / Vocal Tag WAV
    bool tagOn = false;
    float tagLvl = 0.85f;

    // Created Drop Sound Layer (Bounced / Captured / Loaded WAV triggered on Beat 1 Drop)
    bool dropSndOn = false;
    int dropSndMode = 0;       // 0 One-Shot, 1 Pitch Dive, 2 Riddim Chop, 3 Gun Stutter, 4 Loop Tail
    float dropSndLvl = 0.85f;
    float dropSndPitch = 0.0f; // -24..+24 semitones
};

class DropStudio
{
public:
    enum UiPhase { PhaseIdle = 0, PhaseArmed, PhaseBuild, PhaseGap, PhaseImpact };
    static constexpr float kDropNorm = 0.72f;

    struct PreviewData
    {
        static constexpr int kCols = 220;
        std::array<float, kCols> tone {}, noise {}, roll {}, impact {}, dropSnd {}, curve {};
        float gapStartNorm = kDropNorm, dropNorm = kDropNorm;
    };

    // UI telemetry (audio thread writes, UI thread reads)
    std::atomic<int> uiPhase { PhaseIdle };
    std::atomic<float> uiTimelinePos { 0.0f };
    std::atomic<float> uiBuildCurve { 0.0f };
    std::atomic<float> uiBuildBar { 0.0f };
    std::atomic<float> uiImpactEnv { 0.0f };
    std::atomic<bool> uiAuditioning { false };
    std::atomic<bool> uiArmed { false };
    std::atomic<float> uiPitchSt { 0.0f };
    std::atomic<uint32_t> uiDropCounter { 0 };

    // UI -> audio control requests
    void triggerAuditionPlay() noexcept
    {
        if (uiAuditioning.load()) reqStop.store (true);
        else                      reqPlay.store (true);
    }
    void triggerAuditionDrop() noexcept { reqDrop.store (true); }
    void triggerArm() noexcept          { reqArm.store (true); }
    void stopAudition() noexcept        { reqStop.store (true); }

    void prepare (double sampleRate, int maxBlockSize)
    {
        sr = juce::jmax (8000.0, sampleRate);
        const int brSize = juce::nextPowerOfTwo ((int) (sr * 4.0) + 16);
        brakeMask = brSize - 1;
        for (auto& b : brakeBuf) b.assign ((size_t) brSize, 0.0f);

        const int flSize = juce::nextPowerOfTwo ((int) (sr * 0.05) + 16);
        flangeMask = flSize - 1;
        for (auto& b : flangeBuf) b.assign ((size_t) flSize, 0.0f);

        const int wdSize = juce::nextPowerOfTwo ((int) (sr * 0.06) + 16);
        windMask = wdSize - 1;
        for (auto& b : windBuf) b.assign ((size_t) wdSize, 0.0f);

        const int wSize = juce::jmax (maxBlockSize, 8192);
        for (auto& b : washBuf) b.assign ((size_t) wSize, 0.0f);

        const int tcSize = juce::nextPowerOfTwo ((int) (sr * 0.05) + 16);
        toneCombMask = tcSize - 1;
        for (auto& b : toneCombBuf) b.assign ((size_t) tcSize, 0.0f);

        washVerb.setSampleRate (sr);
        reset();
    }

    bool loadTagWav (const juce::File& file)
    {
        if (! file.existsAsFile()) return false;
        juce::AudioFormatManager fm;
        fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (file));
        if (reader == nullptr || reader->lengthInSamples <= 0) return false;
        const int len = (int) juce::jmin<juce::int64> (reader->lengthInSamples, 48000 * 4);
        const int chs = juce::jmin (2, (int) reader->numChannels);
        juce::AudioBuffer<float> buf (chs, len);
        reader->read (&buf, 0, len, 0, true, true);
        float pk = 1.0e-5f;
        for (int c = 0; c < chs; ++c) pk = std::max (pk, buf.getMagnitude (c, 0, len));
        std::vector<float> l ((size_t) len), r ((size_t) len);
        const float* pl = buf.getReadPointer (0);
        const float* pr = chs > 1 ? buf.getReadPointer (1) : pl;
        for (int i = 0; i < len; ++i) { l[(size_t) i] = pl[i] / pk; r[(size_t) i] = pr[i] / pk; }
        const juce::SpinLock::ScopedLockType lock (tagLock);
        tagWavL = std::move (l);
        tagWavR = std::move (r);
        tagWavSr = reader->sampleRate > 1000.0 ? reader->sampleRate : 48000.0;
        return true;
    }

    void copyTagWavFrom (const DropStudio& other)
    {
        const juce::SpinLock::ScopedLockType l1 (const_cast<juce::SpinLock&> (other.tagLock));
        const juce::SpinLock::ScopedLockType l2 (tagLock);
        tagWavL = other.tagWavL;
        tagWavR = other.tagWavR;
        tagWavSr = other.tagWavSr;
    }

    bool hasTagWav() const noexcept { return ! tagWavL.empty(); }

    bool loadDropWav (const juce::File& file)
    {
        if (! file.existsAsFile()) return false;
        juce::AudioFormatManager fm;
        fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (file));
        if (reader == nullptr || reader->lengthInSamples <= 0) return false;
        const int len = (int) juce::jmin<juce::int64> (reader->lengthInSamples, 48000 * 8);
        const int chs = juce::jmin (2, (int) reader->numChannels);
        juce::AudioBuffer<float> buf (chs, len);
        reader->read (&buf, 0, len, 0, true, true);

        // Trim leading sub -54 dB silence up to 250 ms so beat-1 drop hits instantaneously
        const float* pl = buf.getReadPointer (0);
        const float* pr = chs > 1 ? buf.getReadPointer (1) : pl;
        const double wavSr = reader->sampleRate > 1000.0 ? reader->sampleRate : 48000.0;
        const int maxTrim = juce::jmin (len - 1, (int) (wavSr * 0.25));
        int startIdx = 0;
        while (startIdx < maxTrim && std::max (std::abs (pl[startIdx]), std::abs (pr[startIdx])) < 0.002f)
            ++startIdx;

        const int outLen = juce::jmax (1, len - startIdx);
        float pk = 1.0e-5f;
        for (int i = startIdx; i < len; ++i)
            pk = std::max (pk, std::max (std::abs (pl[i]), std::abs (pr[i])));

        std::vector<float> l ((size_t) outLen), r ((size_t) outLen);
        for (int i = 0; i < outLen; ++i)
        {
            l[(size_t) i] = pl[startIdx + i] / pk;
            r[(size_t) i] = pr[startIdx + i] / pk;
        }
        setDropWav (std::move (l), std::move (r), wavSr, file.getFileNameWithoutExtension());
        return true;
    }

    void setDropWav (std::vector<float> l, std::vector<float> r, double wavSr, const juce::String& label)
    {
        const juce::SpinLock::ScopedLockType lock (dropWavLock);
        dropWavL = std::move (l);
        dropWavR = std::move (r);
        dropWavSr = wavSr > 1000.0 ? wavSr : 48000.0;
        dropWavLabel = label.isNotEmpty() ? label : "Drop Sound";
        dropWavPos = 0.0;
        dropWavActive = false;
    }

    void copyDropWavFrom (const DropStudio& other)
    {
        const juce::SpinLock::ScopedLockType l1 (const_cast<juce::SpinLock&> (other.dropWavLock));
        const juce::SpinLock::ScopedLockType l2 (dropWavLock);
        dropWavL = other.dropWavL;
        dropWavR = other.dropWavR;
        dropWavSr = other.dropWavSr;
        dropWavLabel = other.dropWavLabel;
    }

    bool hasDropWav() const noexcept { return ! dropWavL.empty(); }
    juce::String getDropWavLabel() const
    {
        const juce::SpinLock::ScopedLockType lock (const_cast<juce::SpinLock&> (dropWavLock));
        return dropWavL.empty() ? "No Drop Sound" : dropWavLabel;
    }

    void reset() noexcept
    {
        prng = 0x13579BDFu;
        audActive = false; audDropped = false; audBeats = 0.0; audStartBeats = 0.0; audKeyOverride = -1;
        armed = false; armStartBar = -1;
        oneShotActive = false; oneShotDropped = false; oneShotBeats = 0.0;
        midiKeyOverride = -1; midiImpKeyOverride = -1;
        lastAutoPos = -1.0; lastManualE = 0.0f;

        toneEnv = 0.0f; pulsePhase = 0.0; laserPhase = 0.0; laserFreqPhase = 0.0; laserLastStep = -1;
        for (auto& p : sawPhases) p = 0.0f;
        for (auto& p : shepPhases) p = 0.0f;
        fmCarPhase = 0.0f; fmModPhase = 0.0f; toneCombWrite = 0; toneCombDamp = {};
        for (auto& f : toneFilt) f.reset();
        for (auto& f : toneFmtFilt) for (auto& s : f) s.reset();
        for (auto& b : toneCombBuf) std::fill (b.begin(), b.end(), 0.0f);

        noiseEnv = 0.0f; suckEnv = 0.0f; noisePanPhase = 0.0; flangeWrite = 0; windWrite = 0;
        cymPhases.fill (0.0f);
        shHoldL = shHoldR = 0.0f; shCounter = 0.0f;
        brownState = {};
        rainPhase = 0.0f; rainFreq = 1200.0f; rainEnv = 0.0f; rainPan = 0.5f; rainStep = -1;
        for (auto& chAp : noiseAp) for (auto& ap : chAp) ap.reset();
        noiseApFb = {};
        for (auto& chState : pinkState) chState.fill (0.0f);
        for (auto& chState : noiseTilt) chState = 0.0f;
        for (auto& f : noiseFilt) f.reset();
        for (auto& f : noiseExtraFilt) for (auto& s : f) s.reset();
        for (auto& f : suckFilt) f.reset();
        for (auto& b : flangeBuf) std::fill (b.begin(), b.end(), 0.0f);
        for (auto& b : windBuf)   std::fill (b.begin(), b.end(), 0.0f);

        rollPhase = 0.0; lastRollHit = -1; lastBeatHit = -1;
        rollEnv = 0.0f; rollPEnv = 0.0f; rollNoiseEnv = 0.0f; rollPhaseOsc = 0.0f; rollModOsc = 0.0f; rollMod2Osc = 0.0f;
        rollHatPhases.fill (0.0f);
        rollKickEnv = 0.0f; rollKickPEnv = 0.0f; rollKickPhase = 0.0f; rollDiv = 1.0;
        rollPanSign = 1.0f; rollFlamDelay = 0; rollFlamEnv = 0.0f; rollPullEnv = 0.0f;
        for (auto& f : rollFilt) f.reset();

        brakeWrite = 0; brakeRead = 0.0; brakeWasGap = false; brakeFade = 1.0f;
        stutLenSamples = 1; stutPos = 0;
        for (auto& b : brakeBuf) std::fill (b.begin(), b.end(), 0.0f);
        for (auto& f : fxHpFilt) f.reset();
        for (auto& f : gapSlamFilt) f.reset();
        fxStutSmooth = 1.0f; dropBoostEnv = 0.0f; fakeHitEnv = 0.0f; fakeHitPhase = 0.0f;
        washVerb.reset();
        washTailEnv = 0.0f; washCutFade = 1.0f;

        impSubEnv = 0.0f; impPitchEnv = 0.0f; impSlamEnv = 0.0f; impDownEnv = 0.0f; impBraamEnv = 0.0f; impAttack = 0.0f;
        impSubPhase = 0.0f; impClangPhase = 0.0f; impClangMod = 0.0f; impLaserPhase = 0.0f; impKey = 5;
        gongPhases.fill (0.0f); glitchHoldL = glitchHoldR = 0.0f; glitchCount = 0;
        braamPhases.fill (0.0f);
        for (auto& f : impDownFilt) f.reset();
        for (auto& f : impBraamFilt) f.reset();

        dropWavPos = 0.0; dropWavActive = false; dropWavEnv = 0.0f; dropWavSubDiv = -1;

        uiPhase.store (PhaseIdle);
        uiTimelinePos.store (0.0f);
        uiBuildCurve.store (0.0f);
        uiBuildBar.store (0.0f);
        uiImpactEnv.store (0.0f);
        uiAuditioning.store (false);
        uiArmed.store (false);
        uiPitchSt.store (0.0f);
    }

    void process (float* const* ch, int numCh, int n, const DropStudioParams& s,
                  double ppq0, double ppqPerSample, double bpm, bool transportRunning,
                  const int* midiPos, const int* midiNote, int numMidi,
                  int layerMask = 0x7F) noexcept
    {
        processImpl (ch, numCh, n, s, ppq0, ppqPerSample, bpm, transportRunning,
                     midiPos, midiNote, numMidi, layerMask, nullptr, 0);
    }

    static PreviewData renderPreview (const DropStudioParams& s, double bpm, const DropStudio* wavSrc = nullptr)
    {
        PreviewData out;
        const double bars = kStudioBars[juce::jlimit (0, 5, s.bars)];
        const double rawBeats = bars * 4.0;
        const double rawGap = kStudioGapBeats[juce::jlimit (0, 6, s.gap)];
        const double gapBeats = juce::jmin (rawGap, rawBeats * 0.45);
        out.dropNorm = kDropNorm;
        out.gapStartNorm = (float) ((rawBeats - gapBeats) / rawBeats) * kDropNorm;

        // Precompute tension curve directly across build columns
        const int dropCol = juce::jlimit (1, PreviewData::kCols - 1, (int) std::round (kDropNorm * (float) PreviewData::kCols));
        const int gapCol  = juce::jlimit (1, dropCol, (int) std::round (out.gapStartNorm * (float) PreviewData::kCols));
        for (int c = 0; c < dropCol; ++c)
        {
            const float rawT = c < gapCol ? (float) c / (float) juce::jmax (1, gapCol - 1) : 1.0f;
            out.curve[(size_t) c] = studioEvalCurve (rawT, s.curveShape, s.tension);
        }

        // Render 1 fast deterministic pass at 8 kHz (cap build length to <= 2.4 s via scaled preview BPM)
        constexpr double prevSr = 8000.0;
        const double buildSec = rawBeats * 60.0 / juce::jmax (40.0, bpm);
        const double timeScale = buildSec > 2.4 ? 2.4 / buildSec : 1.0;
        const double effBpm = buildSec > 2.4 ? bpm * (buildSec / 2.4) : bpm;
        const double ppqPerS = effBpm / 60.0 / prevSr;
        const double buildSamplesD = rawBeats / ppqPerS;
        const int buildSamples = juce::jlimit (64, 24000, (int) std::round (buildSamplesD));
        const int tailSamples  = juce::jlimit (32, 12000, (int) std::round ((double) buildSamples * (1.0f - kDropNorm) / kDropNorm));
        const int totalSamples = buildSamples + tailSamples;

        DropStudioParams ps = s;
        ps.on = true;
        ps.solo = true;
        ps.trig = 1; // Auto Loop style sweep
        ps.intensity = 1.0f;
        ps.level = 1.0f;
        ps.impDecay = s.impDecay * (float) timeScale;

        DropStudio eng;
        eng.prepare (prevSr, 256);
        if (wavSrc != nullptr) eng.copyDropWavFrom (*wavSrc);
        eng.reqPlay.store (true);

        juce::AudioBuffer<float> tmp (2, 256);
        int done = 0;
        while (done < totalSamples)
        {
            const int blk = juce::jmin (256, totalSamples - done);
            tmp.clear();
            float* ptrs[2] { tmp.getWritePointer (0), tmp.getWritePointer (1) };
            eng.processImpl (ptrs, 2, blk, ps, (double) done * ppqPerS, ppqPerS, effBpm, true,
                             nullptr, nullptr, 0, 0x5F, &out, done, totalSamples);
            done += blk;
        }
        return out;
    }

    static bool exportWav (const juce::File& file, const DropStudioParams& s, double sr, double bpm, int exportMode,
                           const DropStudio* tagSource = nullptr, int explicitMask = -1)
    {
        // exportMode: 0 = Full Build + Drop, 1 = Riser Only, 2 = Drop Impact Only
        const double safeSr = juce::jlimit (22050.0, 96000.0, sr);
        const double safeBpm = juce::jlimit (40.0, 240.0, bpm);
        const double bars = kStudioBars[juce::jlimit (0, 5, s.bars)];
        const double buildSec = (bars * 4.0) * 60.0 / safeBpm;
        const double tailSec = exportMode == 1 ? 0.08 : juce::jlimit (0.8, 6.0, (double) s.impDecay * 2.4 + (s.fxTail > 0 ? 1.5 : 0.3));
        const double totalSec = exportMode == 2 ? tailSec : (buildSec + tailSec);
        const int totalSamples = juce::jlimit (256, (int) (safeSr * 60.0), (int) std::round (totalSec * safeSr));

        DropStudioParams es = s;
        es.on = true;
        es.solo = true;
        es.intensity = 1.0f;
        es.level = juce::jmax (0.5f, s.level);

        auto eng = std::make_unique<DropStudio>();
        eng->prepare (safeSr, 512);
        if (tagSource != nullptr)
        {
            eng->copyTagWavFrom (*tagSource);
            eng->copyDropWavFrom (*tagSource);
        }
        if (exportMode == 2)
        {
            es.trig = 3; // MIDI instant impact
        }
        else
        {
            eng->reqPlay.store (true);
        }

        juce::AudioBuffer<float> out (2, totalSamples);
        out.clear();
        const double ppqPerS = safeBpm / 60.0 / safeSr;
        int done = 0;
        bool sentImpact = false;
        while (done < totalSamples)
        {
            const int blk = juce::jmin (512, totalSamples - done);
            float* ptrs[2] { out.getWritePointer (0) + done, out.getWritePointer (1) + done };
            int mPos = 0, mNote = 36 + juce::jlimit (0, 11, s.key);
            const int nMidi = (exportMode == 2 && ! sentImpact) ? 1 : 0;
            sentImpact = true;
            const int mask = explicitMask >= 0 ? explicitMask : (exportMode == 1 ? 0x2F : 0x7F);
            eng->processImpl (ptrs, 2, blk, es, (double) done * ppqPerS, ppqPerS, safeBpm, true,
                              nMidi > 0 ? &mPos : nullptr, nMidi > 0 ? &mNote : nullptr, nMidi, mask, nullptr, 0);
            done += blk;
        }

        const float peak = out.getMagnitude (0, totalSamples);
        if (peak > 1.0e-5f)
            out.applyGain (0.944f / peak);

        file.getParentDirectory().createDirectory();
        if (file.existsAsFile()) file.deleteFile();
        std::unique_ptr<juce::OutputStream> stream = file.createOutputStream();
        if (stream == nullptr) return false;

        juce::WavAudioFormat wav;
        auto writer = wav.createWriterFor (stream, juce::AudioFormatWriterOptions{}
                                                       .withSampleRate (safeSr)
                                                       .withNumChannels (2)
                                                       .withBitsPerSample (24));
        if (writer == nullptr) return false;
        return writer->writeFromAudioSampleBuffer (out, 0, totalSamples);
    }

    static bool exportStemsWav (const juce::File& folder, const juce::String& baseName,
                                const DropStudioParams& s, double sr, double bpm, const DropStudio* tagSource = nullptr)
    {
        folder.createDirectory();
        bool ok = exportWav (folder.getChildFile (baseName + "_Full.wav"), s, sr, bpm, 0, tagSource, 0x7F);
        if (s.toneOn)  ok = exportWav (folder.getChildFile (baseName + "_Tone.wav"),   s, sr, bpm, 0, tagSource, 0x01 | 0x08) && ok;
        if (s.noiseOn) ok = exportWav (folder.getChildFile (baseName + "_Noise.wav"),  s, sr, bpm, 0, tagSource, 0x02 | 0x08) && ok;
        if (s.rollOn)  ok = exportWav (folder.getChildFile (baseName + "_Roll.wav"),   s, sr, bpm, 0, tagSource, 0x04 | 0x08) && ok;
        if (s.impOn)   ok = exportWav (folder.getChildFile (baseName + "_Impact.wav"), s, sr, bpm, 0, tagSource, 0x10)        && ok;
        if (s.dropSndOn && tagSource != nullptr && tagSource->hasDropWav())
            ok = exportWav (folder.getChildFile (baseName + "_DropSound.wav"), s, sr, bpm, 0, tagSource, 0x40) && ok;
        if (s.tagOn && tagSource != nullptr && tagSource->hasTagWav())
            ok = exportWav (folder.getChildFile (baseName + "_Tag.wav"), s, sr, bpm, 0, tagSource, 0x20) && ok;
        return ok;
    }

private:
    static inline float polyBlep (float t, float dt) noexcept
    {
        if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
        if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
        return 0.0f;
    }

    inline float nextNoise() noexcept
    {
        prng = prng * 1664525u + 1013904223u;
        return (float) (prng >> 8) * (2.0f / 16777216.0f) - 1.0f;
    }

    void triggerImpact (const DropStudioParams& s, int key) noexcept
    {
        uiDropCounter.fetch_add (1, std::memory_order_relaxed);
        impSubEnv = 1.0f;
        impPitchEnv = 1.0f;
        impSlamEnv = 1.0f;
        impDownEnv = 1.0f;
        impBraamEnv = 1.0f;
        impAttack = 0.0f;
        impSubPhase = 0.0f;
        impClangPhase = 0.0f;
        impClangMod = 0.0f;
        impLaserPhase = 0.0f;
        braamPhases.fill (0.0f);
        impKey = juce::jlimit (0, 11, key);
        dropBoostEnv = 1.0f;
        dropWavPos = 0.0;
        dropWavActive = ! dropWavL.empty();
        dropWavEnv = 1.0f;
        dropWavSubDiv = -1;
        if (s.fxTail == 0) washCutFade = 0.999f;
    }

    void processImpl (float* const* ch, int numCh, int n, const DropStudioParams& s,
                      double ppq0, double ppqPerSample, double bpm, bool transportRunning,
                      const int* midiPos, const int* midiNote, int numMidi,
                      int layerMask, PreviewData* preview, int previewSampleOffset, int previewTotalSamples = 1) noexcept
    {
        if (n <= 0 || numCh <= 0 || brakeMask == 0 || flangeMask == 0 || windMask == 0) return;

        const float fsr = (float) sr;
        const double totalBeats = kStudioBars[juce::jlimit (0, 5, s.bars)] * 4.0;
        const double rawGap = kStudioGapBeats[juce::jlimit (0, 6, s.gap)];
        const double gapBeats = juce::jmin (rawGap, totalBeats * 0.45);
        const double activeBuildBeats = juce::jmax (0.25, totalBeats - gapBeats);
        const double tailBeatsMax = juce::jmax (4.0, (double) s.impDecay * 2.2 * bpm / 60.0);

        if (reqStop.exchange (false))
        {
            audActive = false;
            oneShotActive = false;
        }
        if (reqPlay.exchange (false))
        {
            audActive = true;
            audDropped = false;
            audBeats = 0.0;
            audStartBeats = 0.0;
            audKeyOverride = -1;
            rollPhase = 0.0;
            lastRollHit = -1;
            lastBeatHit = -1;
        }
        if (reqDrop.exchange (false))
        {
            audActive = true;
            audDropped = false;
            audStartBeats = juce::jmax (0.0, totalBeats - juce::jmax (1.0, gapBeats + 0.5));
            audBeats = audStartBeats;
            audKeyOverride = -1;
            rollPhase = 0.0;
            lastRollHit = -1;
            lastBeatHit = -1;
        }
        if (reqArm.exchange (false))
        {
            armed = ! armed;
            armStartBar = (long long) std::floor (ppq0 / 4.0);
        }

        const bool activeOverall = s.on || audActive || armed || oneShotActive
                                || impSubEnv > 1.0e-4f || impDownEnv > 1.0e-4f || washTailEnv > 1.0e-4f
                                || (s.dropSndOn && dropWavActive);
        if (! activeOverall)
        {
            uiPhase.store (PhaseIdle);
            uiTimelinePos.store (0.0f);
            uiBuildCurve.store (0.0f);
            uiBuildBar.store (0.0f);
            uiImpactEnv.store (0.0f);
            uiAuditioning.store (false);
            uiArmed.store (false);
            uiPitchSt.store (0.0f);
            return;
        }

        const float impSubCoef  = std::exp (-1.0f / (juce::jmax (0.15f, s.impDecay) * fsr));
        const float impPitCoef  = std::exp (-1.0f / (0.055f * fsr));
        const float impSlamCoef = std::exp (-1.0f / (juce::jmax (0.08f, s.impDecay * 0.45f) * fsr));
        const float impDownCoef = std::exp (-1.0f / (juce::jmax (0.25f, s.impDecay * 1.35f) * fsr));
        const float impBraamCoef = std::exp (-1.0f / (juce::jmax (0.25f, s.impDecay * 1.10f) * fsr));
        const float dropBoostCoef = std::exp (-1.0f / (0.35f * fsr));
        const float toneAttCoef = 1.0f - std::exp (-1.0f / (0.005f * fsr));
        const float toneRelCoef = 1.0f - std::exp (-1.0f / (0.014f * fsr));
        const float fakeCoef    = std::exp (-1.0f / (0.065f * fsr));

        const int washCount = juce::jmin (n, (int) washBuf[0].size());
        float* wl = washBuf[0].data();
        float* wr = washBuf[1].data();
        float washSendBlock = 0.0f;
        bool inBuildBlock = false;
        float pitchBlock = 0.0f;

        int lastUiPhase = PhaseIdle;
        float lastUiPos = 0.0f, lastUiCurve = 0.0f, lastUiBar = 0.0f;
        int midiIdx = 0;

        for (int i = 0; i < n; ++i)
        {
            const double ppq = ppq0 + (double) i * ppqPerSample;

            // 1. Handle MIDI triggers if configured
            if (s.on && s.trig == 3 && midiPos != nullptr && midiNote != nullptr)
            {
                while (midiIdx < numMidi && midiPos[midiIdx] <= i)
                {
                    const int note = midiNote[midiIdx++];
                    if (note < 48)
                    {
                        midiImpKeyOverride = note % 12;
                        triggerImpact (s, midiImpKeyOverride);
                    }
                    else
                    {
                        midiKeyOverride = note % 12;
                        oneShotActive = true;
                        oneShotDropped = false;
                        oneShotBeats = 0.0;
                        rollPhase = 0.0;
                        lastRollHit = -1;
                        lastBeatHit = -1;
                    }
                }
            }

            // 2. Check Arm 1-Shot launch at next bar (or immediately when stopped)
            if (s.on && s.trig == 2 && armed)
            {
                const long long bar = (long long) std::floor (ppq / 4.0);
                if (! transportRunning || bar != armStartBar)
                {
                    armed = false;
                    oneShotActive = true;
                    oneShotDropped = false;
                    oneShotBeats = 0.0;
                    midiKeyOverride = -1;
                    rollPhase = 0.0;
                    lastRollHit = -1;
                    lastBeatHit = -1;
                }
            }

            // 3. Determine build / gap / drop state for this sample
            bool inBuild = false, inGap = false, justDropped = false;
            float rawT = 0.0f, gapT = 0.0f, tlPos = 0.0f;
            int activeKey = s.key;
            double activeBeat = 0.0;

            if (audActive)
            {
                activeKey = audKeyOverride >= 0 ? audKeyOverride : s.key;
                if (audBeats < totalBeats)
                {
                    inBuild = true;
                    activeBeat = audBeats;
                    if (audBeats < activeBuildBeats)
                    {
                        rawT = (float) (audBeats / activeBuildBeats);
                    }
                    else
                    {
                        inGap = gapBeats > 0.0;
                        rawT = 1.0f;
                        gapT = gapBeats > 0.0 ? (float) ((audBeats - activeBuildBeats) / gapBeats) : 0.0f;
                    }
                    tlPos = (float) (audBeats / totalBeats) * kDropNorm;
                }
                else
                {
                    if (! audDropped) { audDropped = true; justDropped = true; }
                    const double after = audBeats - totalBeats;
                    tlPos = kDropNorm + juce::jlimit (0.0f, 1.0f, (float) (after / tailBeatsMax)) * (1.0f - kDropNorm);
                    if (after >= tailBeatsMax) audActive = false;
                }
                audBeats += ppqPerSample;
            }
            else if (s.on && oneShotActive)
            {
                activeKey = midiKeyOverride >= 0 ? midiKeyOverride : s.key;
                if (oneShotBeats < totalBeats)
                {
                    inBuild = true;
                    activeBeat = oneShotBeats;
                    if (oneShotBeats < activeBuildBeats)
                    {
                        rawT = (float) (oneShotBeats / activeBuildBeats);
                    }
                    else
                    {
                        inGap = gapBeats > 0.0;
                        rawT = 1.0f;
                        gapT = gapBeats > 0.0 ? (float) ((oneShotBeats - activeBuildBeats) / gapBeats) : 0.0f;
                    }
                    tlPos = (float) (oneShotBeats / totalBeats) * kDropNorm;
                }
                else
                {
                    if (! oneShotDropped) { oneShotDropped = true; justDropped = true; }
                    const double after = oneShotBeats - totalBeats;
                    tlPos = kDropNorm + juce::jlimit (0.0f, 1.0f, (float) (after / tailBeatsMax)) * (1.0f - kDropNorm);
                    if (after >= tailBeatsMax) oneShotActive = false;
                }
                oneShotBeats += ppqPerSample;
            }
            else if (s.on && s.trig == 1) // Auto Loop
            {
                if (transportRunning)
                {
                    double pos = std::fmod (ppq, totalBeats);
                    if (pos < 0.0) pos += totalBeats;
                    if (lastAutoPos >= 0.0 && pos < lastAutoPos && lastAutoPos > totalBeats * 0.5)
                        justDropped = true;
                    lastAutoPos = pos;

                    inBuild = true;
                    activeBeat = pos;
                    if (pos < activeBuildBeats)
                    {
                        rawT = (float) (pos / activeBuildBeats);
                    }
                    else
                    {
                        inGap = gapBeats > 0.0;
                        rawT = 1.0f;
                        gapT = gapBeats > 0.0 ? (float) ((pos - activeBuildBeats) / gapBeats) : 0.0f;
                    }
                    tlPos = (float) (pos / totalBeats) * kDropNorm;
                }
            }
            else if (s.on && s.trig == 0) // Manual
            {
                const float m = juce::jlimit (0.0f, 1.0f, s.intensity);
                if (lastManualE > 0.72f && m < 0.18f)
                    justDropped = true;
                lastManualE = m;
                if (m > 0.002f)
                {
                    inBuild = true;
                    activeBeat = (double) m * totalBeats;
                    const float gapFrac = (float) (gapBeats / totalBeats);
                    if (gapFrac > 0.001f && m >= 1.0f - gapFrac)
                    {
                        inGap = true;
                        rawT = 1.0f;
                        gapT = juce::jlimit (0.0f, 1.0f, (m - (1.0f - gapFrac)) / gapFrac);
                    }
                    else
                    {
                        rawT = juce::jlimit (0.0f, 1.0f, m / juce::jmax (0.01f, 1.0f - gapFrac));
                    }
                    tlPos = m * kDropNorm;
                }
            }

            if (justDropped)
                triggerImpact (s, activeKey);

            const float scale = (s.trig == 0 && ! audActive && ! oneShotActive)
                                ? 1.0f : (s.intensity <= 0.001f ? 1.0f : s.intensity);
            const float riseE = inBuild ? studioEvalCurve (rawT, s.curveShape, s.tension) * scale : 0.0f;
            const bool synthSounding = inBuild && (! inGap || s.gapMode == 1 || s.gapMode == 3);
            const bool updateCoeffs = (i & 7) == 0;

            if (inBuild) inBuildBlock = true;
            if (inBuild && ! inGap && s.fxOn) pitchBlock = s.fxPitch * riseE;

            // ---- Track Audio Preparation (Solo vs Track FX)
            float trkL = s.solo ? 0.0f : ch[0][i];
            float trkR = s.solo ? 0.0f : (numCh > 1 ? ch[1][i] : ch[0][i]);

            if (! s.solo && s.fxOn)
            {
                if (inBuild && ! inGap && s.fxHp > 0.001f)
                {
                    if (updateCoeffs)
                    {
                        const float hpF = 20.0f * std::pow (180.0f, riseE * s.fxHp);
                        for (auto& f : fxHpFilt) f.set (hpF, 0.85f, fsr);
                    }
                    float lp, bp, hp;
                    fxHpFilt[0].tick (trkL, lp, bp, hp); trkL = hp;
                    fxHpFilt[1].tick (trkR, lp, bp, hp); trkR = hp;
                }
                if (inBuild && ! inGap && s.fxStutter > 0.001f)
                {
                    const double div = (double) (1 << juce::jlimit (0, 4, (int) (riseE * 4.99f)));
                    const double sp = ppq * div;
                    const float tgt = (sp - std::floor (sp)) < 0.5 ? 1.0f : 1.0f - s.fxStutter * juce::jmin (1.0f, riseE * 2.5f + 0.15f);
                    fxStutSmooth += 0.025f * (tgt - fxStutSmooth);
                    trkL *= fxStutSmooth;
                    trkR *= fxStutSmooth;
                }
                if (inBuild && s.fxWidth > 0.001f)
                {
                    const float mid = 0.5f * (trkL + trkR);
                    const float side = 0.5f * (trkL - trkR) * (1.0f + s.fxWidth * riseE);
                    trkL = mid + side;
                    trkR = mid - side;
                }
                if (s.fxDip > 0.01f)
                {
                    const float dipDb = (inBuild ? -s.fxDip * riseE : 0.0f) + 0.5f * s.fxDip * dropBoostEnv;
                    const float g = juce::Decibels::decibelsToGain (dipDb);
                    trkL *= g;
                    trkR *= g;
                }
            }
            dropBoostEnv *= dropBoostCoef;

            // ---- Layer 1: Tone Synth
            float tL = 0.0f, tR = 0.0f;
            if ((layerMask & 1) != 0 && s.toneOn)
            {
                const float tgt = synthSounding ? 1.0f : 0.0f;
                toneEnv += (tgt > toneEnv ? toneAttCoef : toneRelCoef) * (tgt - toneEnv);

                if (toneEnv > 1.0e-4f)
                {
                    const float pRate = 1.5f + 22.0f * riseE * riseE;
                    pulsePhase += (double) pRate / sr;
                    if (pulsePhase >= 1.0) pulsePhase -= 1.0;
                    const float pSin = std::sin (kTwoPi * (float) pulsePhase);
                    const float vibSt = 0.35f * s.tonePulse * pSin;
                    const float am = 1.0f - 0.55f * s.tonePulse * (0.5f - 0.5f * pSin);

                    const float baseHz = studioToneBaseHz (activeKey, s.toneStart);
                    const float freq = baseHz * std::exp2 ((s.toneRange * riseE + vibSt) / 12.0f);

                    if (s.toneMode == 0) // SuperSaw
                    {
                        static constexpr float det[5] { -1.0f, -0.5f, 0.0f, 0.5f, 1.0f };
                        static constexpr float pan[5] { 0.15f, 0.35f, 0.5f, 0.65f, 0.85f };
                        const float detSemi = 0.03f + 0.42f * s.toneChar;
                        for (int v = 0; v < 5; ++v)
                        {
                            const float vf = juce::jlimit (20.0f, fsr * 0.45f, freq * std::exp2 (det[v] * detSemi / 12.0f));
                            const float dt = vf / fsr;
                            sawPhases[(size_t) v] += dt;
                            if (sawPhases[(size_t) v] >= 1.0f) sawPhases[(size_t) v] -= 1.0f;
                            const float sv = (2.0f * sawPhases[(size_t) v] - 1.0f) - polyBlep (sawPhases[(size_t) v], dt);
                            tL += sv * (1.0f - pan[v]) * 0.5f;
                            tR += sv * pan[v] * 0.5f;
                        }
                    }
                    else if (s.toneMode == 1) // Shepard Tone (infinite 6-octave circular climb)
                    {
                        const float octShift = (s.toneRange / 12.0f) * riseE;
                        for (int k = 0; k < 6; ++k)
                        {
                            float octPos = std::fmod ((float) k + octShift, 6.0f);
                            if (octPos < 0.0f) octPos += 6.0f;
                            const float pf = juce::jlimit (20.0f, fsr * 0.45f, baseHz * 0.25f * std::exp2 (octPos));
                            const float dt = pf / fsr;
                            shepPhases[(size_t) k] += dt;
                            if (shepPhases[(size_t) k] >= 1.0f) shepPhases[(size_t) k] -= 1.0f;
                            const float bell = std::exp (-0.5f * ((octPos - 3.0f) / 1.15f) * ((octPos - 3.0f) / 1.15f));
                            const float sn = std::sin (kTwoPi * shepPhases[(size_t) k]);
                            const float sw = (2.0f * shepPhases[(size_t) k] - 1.0f) - polyBlep (shepPhases[(size_t) k], dt);
                            const float sig = (sn + s.toneChar * (sw - sn)) * bell * 0.36f;
                            const float pan = 0.5f + 0.25f * std::sin (octPos * 1.047f);
                            tL += sig * (1.0f - pan) * 1.41f;
                            tR += sig * pan * 1.41f;
                        }
                    }
                    else if (s.toneMode == 2) // FM Siren
                    {
                        const float cf = juce::jlimit (20.0f, fsr * 0.45f, freq);
                        const float ratio = 1.5f + 1.5f * s.toneChar;
                        fmCarPhase += cf / fsr; fmCarPhase -= std::floor (fmCarPhase);
                        fmModPhase += (cf * ratio) / fsr; fmModPhase -= std::floor (fmModPhase);
                        const float idx = 0.5f + 6.5f * s.toneChar * (0.25f + 0.75f * riseE);
                        const float mod = std::sin (kTwoPi * fmModPhase);
                        tL = std::tanh (std::sin (kTwoPi * fmCarPhase + idx * mod) * 1.3f) * 0.55f;
                        tR = std::tanh (std::sin (kTwoPi * fmCarPhase + 0.18f + idx * mod) * 1.3f) * 0.55f;
                    }
                    else if (s.toneMode == 3) // Chord (tension min7 -> sus4)
                    {
                        const float ivs[4] { 0.0f, 3.0f + 2.0f * s.toneChar, 7.0f, 10.0f + 2.0f * s.toneChar };
                        for (int v = 0; v < 4; ++v)
                        {
                            const float vf = juce::jlimit (20.0f, fsr * 0.45f, freq * std::exp2 (ivs[v] / 12.0f));
                            const float dt = vf / fsr;
                            sawPhases[(size_t) v] += dt;
                            if (sawPhases[(size_t) v] >= 1.0f) sawPhases[(size_t) v] -= 1.0f;
                            const float sv = (2.0f * sawPhases[(size_t) v] - 1.0f) - polyBlep (sawPhases[(size_t) v], dt);
                            const float pan = 0.2f + 0.2f * (float) v;
                            tL += sv * (1.0f - pan) * 0.42f;
                            tR += sv * pan * 0.42f;
                        }
                    }
                    else if (s.toneMode == 4) // Laser (accelerating chirps)
                    {
                        const int lDiv = 1 << juce::jlimit (0, 4, (int) (riseE * 4.5f));
                        const double lpos = ppq * (double) lDiv;
                        const long long lstep = (long long) std::floor (lpos);
                        if (lstep != laserLastStep) { laserLastStep = lstep; laserPhase = 0.0; }
                        const float lf = (float) (lpos - (double) lstep);
                        const float lenv = std::exp (-lf * 4.5f);
                        const float chF = juce::jlimit (40.0f, fsr * 0.45f, freq * (1.0f + 2.5f * s.toneChar * (1.0f - lf)));
                        laserFreqPhase += (double) chF / sr;
                        laserFreqPhase -= std::floor (laserFreqPhase);
                        const float sig = std::sin (kTwoPi * (float) laserFreqPhase + 2.0f * s.toneChar * std::sin (kTwoPi * (float) laserFreqPhase * 1.5f)) * lenv * 0.65f;
                        const float p = 0.5f + 0.35f * ((lstep & 1) ? 1.0f : -1.0f);
                        tL = sig * (1.0f - p) * 1.3f;
                        tR = sig * p * 1.3f;
                    }
                    else if (s.toneMode == 5) // Vocal Formant Swell (U -> O -> A -> E -> I)
                    {
                        const float dt = juce::jlimit (20.0f, fsr * 0.45f, freq) / fsr;
                        sawPhases[0] += dt; if (sawPhases[0] >= 1.0f) sawPhases[0] -= 1.0f;
                        sawPhases[1] += dt * 1.005f; if (sawPhases[1] >= 1.0f) sawPhases[1] -= 1.0f;
                        const float rawL = (2.0f * sawPhases[0] - 1.0f) - polyBlep (sawPhases[0], dt);
                        const float rawR = (2.0f * sawPhases[1] - 1.0f) - polyBlep (sawPhases[1], dt * 1.005f);
                        if (updateCoeffs)
                        {
                            // Traverse U(4) -> O(3) -> A(0) -> E(1) -> I(2)
                            static constexpr int order[5] { 4, 3, 0, 1, 2 };
                            const float pos = juce::jlimit (0.0f, 3.999f, riseE * 4.0f);
                            const int idx = (int) pos;
                            const float fr = pos - (float) idx;
                            const float fq = 4.5f + s.toneChar * 12.0f;
                            for (int k = 0; k < 3; ++k)
                            {
                                const float fk = kVowels[order[idx]][k] + fr * (kVowels[order[idx + 1]][k] - kVowels[order[idx]][k]);
                                for (int c = 0; c < 2; ++c) toneFmtFilt[c][k].set (fk, fq, fsr);
                            }
                        }
                        for (int c = 0; c < 2; ++c)
                        {
                            float sum = 0.0f, lp, bp, hp;
                            const float src = (c == 0 ? rawL : rawR);
                            for (int k = 0; k < 3; ++k)
                            {
                                toneFmtFilt[c][k].tick (src, lp, bp, hp);
                                sum += bp * toneFmtFilt[c][k].k * kFormantGains[k];
                            }
                            if (c == 0) tL = std::tanh (sum * 1.6f) * 0.55f;
                            else        tR = std::tanh (sum * 1.6f) * 0.55f;
                        }
                    }
                    else if (s.toneMode == 6) // Comb Screech (rising metallic comb)
                    {
                        const float dt = juce::jlimit (20.0f, fsr * 0.45f, freq) / fsr;
                        sawPhases[0] += dt; if (sawPhases[0] >= 1.0f) sawPhases[0] -= 1.0f;
                        const float exc = ((2.0f * sawPhases[0] - 1.0f) - polyBlep (sawPhases[0], dt)) * 0.65f + nextNoise() * 0.2f;
                        const float combHz = juce::jlimit (60.0f, 4000.0f, freq * (1.0f + s.toneChar * 2.0f));
                        const float fb = 0.68f + 0.25f * s.toneChar;
                        for (int c = 0; c < 2; ++c)
                        {
                            const float dS = juce::jlimit (2.0f, (float) toneCombMask - 3.0f, fsr / (combHz * (c == 0 ? 1.0f : 1.015f)));
                            const float rp = (float) toneCombWrite - dS;
                            const int r0 = (int) std::floor (rp);
                            const float fr = rp - (float) r0;
                            auto& tb = toneCombBuf[(size_t) c];
                            const float tap = tb[(size_t) (r0 & toneCombMask)] + fr * (tb[(size_t) ((r0 + 1) & toneCombMask)] - tb[(size_t) (r0 & toneCombMask)]);
                            toneCombDamp[(size_t) c] += 0.45f * (tap - toneCombDamp[(size_t) c]);
                            const float y = exc + fb * std::tanh (toneCombDamp[(size_t) c]);
                            tb[(size_t) toneCombWrite] = y;
                            if (c == 0) tL = y * 0.48f; else tR = y * 0.48f;
                        }
                        toneCombWrite = (toneCombWrite + 1) & toneCombMask;
                    }
                    else // 7: Detuned Reese Climb
                    {
                        static constexpr float rDet[5] { -1.2f, -0.5f, 0.0f, 0.55f, 1.25f };
                        static constexpr float rPan[5] { 0.1f, 0.35f, 0.5f, 0.65f, 0.9f };
                        const float spreadSt = 0.08f + 0.55f * s.toneChar;
                        for (int v = 0; v < 5; ++v)
                        {
                            const float vf = juce::jlimit (20.0f, fsr * 0.45f, freq * 0.5f * std::exp2 (rDet[v] * spreadSt / 12.0f));
                            const float dt = vf / fsr;
                            sawPhases[(size_t) v] += dt; if (sawPhases[(size_t) v] >= 1.0f) sawPhases[(size_t) v] -= 1.0f;
                            const float sv = std::tanh (((2.0f * sawPhases[(size_t) v] - 1.0f) - polyBlep (sawPhases[(size_t) v], dt)) * 1.4f);
                            tL += sv * (1.0f - rPan[v]) * 0.48f;
                            tR += sv * rPan[v] * 0.48f;
                        }
                    }

                    // Tempo-synced Riser Gate / Chop
                    float gMul = 1.0f;
                    if (s.toneGate > 0.001f)
                    {
                        static constexpr double gateDivs[4] { 1.0, 2.0, 4.0, 3.0 }; // 1/4, 1/8, 1/16, 1/8T
                        const double gPhase = ppq * gateDivs[juce::jlimit (0, 3, s.toneGateRate)];
                        const float gf = (float) (gPhase - std::floor (gPhase));
                        const float shape = gf < 0.45f ? 1.0f : std::exp (-(gf - 0.45f) * 14.0f);
                        gMul = 1.0f - s.toneGate * (1.0f - shape);
                    }

                    if (updateCoeffs)
                    {
                        const float cut = juce::jlimit (120.0f, fsr * 0.45f, 300.0f + (s.toneTone - 300.0f) * (0.18f + 0.82f * riseE));
                        for (auto& f : toneFilt) f.set (cut, 0.9f + 2.2f * s.toneChar, fsr);
                    }
                    float lp, bp, hp;
                    toneFilt[0].tick (tL, lp, bp, hp); tL = lp * toneEnv * am * gMul * s.toneLvl * 0.55f;
                    toneFilt[1].tick (tR, lp, bp, hp); tR = lp * toneEnv * am * gMul * s.toneLvl * 0.55f;
                }
            }

            // ---- Layer 2: Noise & Air + Pre-Drop Suck
            float nL = 0.0f, nR = 0.0f, suckL = 0.0f, suckR = 0.0f;
            if ((layerMask & 2) != 0 && s.noiseOn)
            {
                const float nzTgt = synthSounding ? 1.0f : 0.0f;
                noiseEnv += (nzTgt > noiseEnv ? toneAttCoef : toneRelCoef) * (nzTgt - noiseEnv);

                const float wL = nextNoise();
                const float wR = nextNoise();

                auto shapeNoise = [&] (float w, int cIdx) noexcept
                {
                    auto& b = pinkState[(size_t) cIdx];
                    b[0] = 0.99765f * b[0] + w * 0.0990460f;
                    b[1] = 0.96300f * b[1] + w * 0.2965164f;
                    b[2] = 0.57000f * b[2] + w * 1.0526913f;
                    const float pink = (b[0] + b[1] + b[2] + w * 0.1848f) * 0.22f;
                    float base = s.noiseMode == 1 ? pink : w;
                    // Spectral colour tilt (-1 dark .. +1 bright)
                    noiseTilt[(size_t) cIdx] += 0.18f * (base - noiseTilt[(size_t) cIdx]);
                    return base + s.noiseColor * (base - 2.0f * noiseTilt[(size_t) cIdx]) * 0.45f;
                };

                if (noiseEnv > 1.0e-4f)
                {
                    float cL = shapeNoise (wL, 0);
                    float cR = shapeNoise (wR, 1);

                    if (s.noiseMode == 2) // Jet Flange
                    {
                        const float delMs = 12.0f - 11.4f * std::pow (riseE, 0.8f) * s.noiseFreq;
                        const float dS = juce::jlimit (1.0f, (float) flangeMask - 3.0f, delMs * 0.001f * fsr);
                        const float fb = 0.25f + 0.62f * s.noiseReso;
                        for (int c = 0; c < 2; ++c)
                        {
                            const float rp = (float) flangeWrite - dS * (c == 0 ? 1.0f : 1.04f);
                            const int r0 = (int) std::floor (rp);
                            const float fr = rp - (float) r0;
                            auto& fbBuf = flangeBuf[(size_t) c];
                            const float dl = fbBuf[(size_t) (r0 & flangeMask)] + fr * (fbBuf[(size_t) ((r0 + 1) & flangeMask)] - fbBuf[(size_t) (r0 & flangeMask)]);
                            const float y = (c == 0 ? cL : cR) * 0.5f + fb * std::tanh (dl);
                            fbBuf[(size_t) flangeWrite] = y;
                            if (c == 0) cL = y * 0.7f; else cR = y * 0.7f;
                        }
                        flangeWrite = (flangeWrite + 1) & flangeMask;
                    }
                    else if (s.noiseMode == 3) // Metal Wind (key-tuned comb)
                    {
                        const float fHz = studioToneBaseHz (activeKey, 0) * std::exp2 (riseE * 2.0f);
                        const float dL = juce::jlimit (2.0f, (float) windMask - 3.0f, fsr / fHz);
                        const float dR = juce::jlimit (2.0f, (float) windMask - 3.0f, fsr / (fHz * 1.498f));
                        const float fb = 0.45f + 0.42f * s.noiseReso;
                        for (int c = 0; c < 2; ++c)
                        {
                            const float rp = (float) windWrite - (c == 0 ? dL : dR);
                            const int r0 = (int) std::floor (rp);
                            const float fr = rp - (float) r0;
                            auto& wb = windBuf[(size_t) c];
                            const float dl = wb[(size_t) (r0 & windMask)] + fr * (wb[(size_t) ((r0 + 1) & windMask)] - wb[(size_t) (r0 & windMask)]);
                            const float y = (c == 0 ? cL : cR) * 0.35f + fb * std::tanh (dl);
                            wb[(size_t) windWrite] = y;
                            if (c == 0) cL = y * 0.65f; else cR = y * 0.65f;
                        }
                        windWrite = (windWrite + 1) & windMask;
                    }
                    else if (s.noiseMode == 4) // Static (accelerating sample & hold)
                    {
                        const float rateHz = 1200.0f + 20000.0f * riseE * s.noiseFreq;
                        shCounter += rateHz / fsr;
                        if (shCounter >= 1.0f)
                        {
                            shCounter -= std::floor (shCounter);
                            shHoldL = cL;
                            shHoldR = cR;
                        }
                        cL = shHoldL;
                        cR = shHoldR;
                    }
                    else if (s.noiseMode == 5) // Reverse-Cymbal / Shimmer swell
                    {
                        static constexpr float cymR[6] { 1.0f, 1.447f, 1.617f, 1.926f, 2.503f, 2.664f };
                        const float baseC = 320.0f + 160.0f * s.noiseColor;
                        float metL = 0.0f, metR = 0.0f;
                        for (int k = 0; k < 6; ++k)
                        {
                            cymPhases[(size_t) k] += (baseC * cymR[k] * (1.0f + 0.15f * riseE)) / fsr;
                            if (cymPhases[(size_t) k] >= 1.0f) cymPhases[(size_t) k] -= 1.0f;
                            const float sq = cymPhases[(size_t) k] < 0.5f ? 1.0f : -1.0f;
                            if ((k & 1) == 0) metL += sq; else metR += sq;
                        }
                        const float swell = 0.15f + 0.85f * riseE * riseE;
                        cL = (cL * 0.65f + metL * 0.25f) * swell;
                        cR = (cR * 0.65f + metR * 0.25f) * swell;
                    }
                    else if (s.noiseMode == 6) // Sub Rumble (seismic lowpass brown noise + sub growl)
                    {
                        brownState[0] = juce::jlimit (-1.0f, 1.0f, brownState[0] * 0.996f + wL * 0.055f);
                        brownState[1] = juce::jlimit (-1.0f, 1.0f, brownState[1] * 0.996f + wR * 0.055f);
                        const float subF = 38.0f + (180.0f + 240.0f * s.noiseFreq) * riseE * riseE;
                        noiseExtraFilt[0][0].set (subF, 1.4f + 2.5f * s.noiseReso, fsr);
                        noiseExtraFilt[1][0].set (subF, 1.4f + 2.5f * s.noiseReso, fsr);
                        float lp0, bp0, hp0, lp1, bp1, hp1;
                        noiseExtraFilt[0][0].tick (brownState[0], lp0, bp0, hp0);
                        noiseExtraFilt[1][0].tick (brownState[1], lp1, bp1, hp1);
                        cL = std::tanh ((lp0 * 2.2f + bp0 * 0.6f) * (1.2f + 1.8f * s.noiseReso));
                        cR = std::tanh ((lp1 * 2.2f + bp1 * 0.6f) * (1.2f + 1.8f * s.noiseReso));
                    }
                    else if (s.noiseMode == 7) // Crowd Roar (stadium sweeping multi-band formant swell)
                    {
                        if (updateCoeffs)
                        {
                            const float sc = 0.8f + 0.9f * riseE;
                            noiseExtraFilt[0][0].set (420.0f * sc, 2.8f + 3.0f * s.noiseReso, fsr);
                            noiseExtraFilt[0][1].set (1150.0f * sc, 3.2f + 3.0f * s.noiseReso, fsr);
                            noiseExtraFilt[1][0].set (455.0f * sc, 2.8f + 3.0f * s.noiseReso, fsr);
                            noiseExtraFilt[1][1].set (1230.0f * sc, 3.2f + 3.0f * s.noiseReso, fsr);
                        }
                        float lp, bp, hp, sumL = 0.0f, sumR = 0.0f;
                        for (int b = 0; b < 2; ++b)
                        {
                            noiseExtraFilt[0][b].tick (cL, lp, bp, hp); sumL += bp * 1.4f;
                            noiseExtraFilt[1][b].tick (cR, lp, bp, hp); sumR += bp * 1.4f;
                        }
                        cL = cL * 0.25f + std::tanh (sumL) * 0.75f;
                        cR = cR * 0.25f + std::tanh (sumR) * 0.75f;
                    }
                    else if (s.noiseMode == 8) // Laser Rain (accelerating stereo chirp droplets)
                    {
                        const int dropDiv = 2 << juce::jlimit (0, 3, (int) (riseE * 3.8f));
                        const long long rStep = (long long) std::floor (ppq * (double) dropDiv);
                        if (rStep != rainStep)
                        {
                            rainStep = rStep;
                            rainEnv = 1.0f;
                            rainFreq = (480.0f + 2600.0f * (0.5f + 0.5f * nextNoise())) * (0.6f + 1.4f * riseE);
                            rainPan = 0.1f + 0.8f * (0.5f + 0.5f * nextNoise());
                        }
                        rainEnv *= std::exp (-1.0f / (0.045f * fsr));
                        rainPhase += (rainFreq * (0.4f + 1.2f * rainEnv)) / fsr;
                        if (rainPhase >= 1.0f) rainPhase -= 1.0f;
                        const float dropSig = std::sin (kTwoPi * rainPhase) * rainEnv * 0.75f;
                        cL = cL * 0.28f + dropSig * (1.0f - rainPan) * 1.4f;
                        cR = cR * 0.28f + dropSig * rainPan * 1.4f;
                    }
                    else if (s.noiseMode == 9) // Tape Hiss (warm saturated analog wash + flutter)
                    {
                        const float flt = 1.0f + 0.12f * std::sin (kTwoPi * (float) noisePanPhase * 7.0f);
                        const float satL = std::tanh (cL * flt * (1.8f + 1.5f * s.noiseReso));
                        const float satR = std::tanh (cR * flt * (1.8f + 1.5f * s.noiseReso));
                        cL = satL * 0.72f;
                        cR = satR * 0.72f;
                    }
                    else if (s.noiseMode == 10) // Formant Gale (sweeping U->O->A->E->I wind)
                    {
                        if (updateCoeffs)
                        {
                            static constexpr int galeOrd[5] { 4, 3, 0, 1, 2 };
                            const float gp = juce::jlimit (0.0f, 3.999f, riseE * 4.0f);
                            const int gi = (int) gp;
                            const float gf = gp - (float) gi;
                            const float fq = 4.0f + 10.0f * s.noiseReso;
                            for (int b = 0; b < 3; ++b)
                            {
                                const float fk = kVowels[galeOrd[gi]][b] + gf * (kVowels[galeOrd[gi + 1]][b] - kVowels[galeOrd[gi]][b]);
                                noiseExtraFilt[0][b].set (fk, fq, fsr);
                                noiseExtraFilt[1][b].set (fk * 1.02f, fq, fsr);
                            }
                        }
                        float sumL = 0.0f, sumR = 0.0f, lp, bp, hp;
                        for (int b = 0; b < 3; ++b)
                        {
                            noiseExtraFilt[0][b].tick (cL, lp, bp, hp); sumL += bp * kFormantGains[b] * 2.2f;
                            noiseExtraFilt[1][b].tick (cR, lp, bp, hp); sumR += bp * kFormantGains[b] * 2.2f;
                        }
                        cL = std::tanh (sumL) * 0.7f;
                        cR = std::tanh (sumR) * 0.7f;
                    }
                    else // 11: Phaser Abyss (deep stereo 4-stage swept allpass vacuum)
                    {
                        const float notchHz = 160.0f * std::pow (24.0f, riseE);
                        const float wc = juce::jlimit (0.01f, 0.9f, (float) std::tan (kPi * notchHz / fsr));
                        const float coef = (wc - 1.0f) / (wc + 1.0f);
                        const float fb = 0.2f + 0.65f * s.noiseReso;
                        for (int c = 0; c < 2; ++c)
                        {
                            float x = (c == 0 ? cL : cR) * 0.65f + fb * noiseApFb[(size_t) c];
                            for (int st = 0; st < 4; ++st)
                                x = noiseAp[(size_t) c][(size_t) st].process (x, coef * (c == 0 ? 1.0f : 0.97f));
                            noiseApFb[(size_t) c] = std::tanh (x);
                            if (c == 0) cL = x; else cR = x;
                        }
                    }

                    if (updateCoeffs && s.noiseMode != 6)
                    {
                        const float top = 1600.0f + 13500.0f * s.noiseFreq;
                        const float cf = juce::jlimit (120.0f, fsr * 0.45f, 160.0f * std::pow (top / 160.0f, riseE));
                        const float q = 0.8f + 8.5f * s.noiseReso;
                        for (auto& f : noiseFilt) f.set (cf, q, fsr);
                    }
                    if (s.noiseMode != 6)
                    {
                        float lp, bp, hp;
                        noiseFilt[0].tick (cL, lp, bp, hp); cL = (bp * (0.6f + 0.4f * s.noiseReso) + hp * 0.35f);
                        noiseFilt[1].tick (cR, lp, bp, hp); cR = (bp * (0.6f + 0.4f * s.noiseReso) + hp * 0.35f);
                    }

                    noisePanPhase += (0.35 + 6.5 * (double) riseE * riseE) / sr;
                    if (noisePanPhase >= 1.0) noisePanPhase -= 1.0;
                    const float pan = 0.5f + 0.48f * s.noiseMotion * std::sin (kTwoPi * (float) noisePanPhase);
                    const float gl = 1.0f - s.noiseMotion * 0.35f + s.noiseMotion * 0.7f * (1.0f - pan);
                    const float gr = 1.0f - s.noiseMotion * 0.35f + s.noiseMotion * 0.7f * pan;

                    const float lvl = noiseEnv * (0.12f + 0.88f * riseE * riseE) * s.noiseLvl * 0.52f;
                    nL = cL * gl * lvl;
                    nR = cR * gr * lvl;
                }

                // Pre-Drop Reverse Suction Swell
                float suckT = 0.0f;
                if (s.noiseSuck > 0.001f && inBuild)
                {
                    if (inGap)
                        suckT = gapT;
                    else if (gapBeats <= 0.0 && totalBeats - activeBeat <= 1.0)
                        suckT = juce::jlimit (0.0f, 1.0f, 1.0f - (float) (totalBeats - activeBeat));
                }
                if (suckT > 0.001f)
                {
                    const float swell = std::pow (suckT, 2.8f) * s.noiseSuck * s.noiseLvl;
                    if (updateCoeffs)
                    {
                        const float sf = juce::jlimit (400.0f, fsr * 0.45f, 550.0f * std::exp2 (suckT * 4.2f));
                        for (auto& f : suckFilt) f.set (sf, 1.4f + 2.0f * s.noiseReso, fsr);
                    }
                    float lp, bp, hp;
                    suckFilt[0].tick (wL, lp, bp, hp); suckL = (bp * 0.8f + hp * 0.4f) * swell * 0.65f;
                    suckFilt[1].tick (wR, lp, bp, hp); suckR = (bp * 0.8f + hp * 0.4f) * swell * 0.65f;
                }
            }

            // ---- Layer 3: Build Roll
            float rL = 0.0f, rR = 0.0f;
            if ((layerMask & 4) != 0 && s.rollOn)
            {
                if (synthSounding)
                {
                    double div = 1.0;
                    if (s.rollMode == 3) // Triplet
                    {
                        const float p = rawT * (0.45f + 0.55f * s.rollAccel);
                        if      (p > 0.84f) div = 12.0;
                        else if (p > 0.68f) div = 6.0;
                        else if (p > 0.46f) div = 3.0;
                        else if (p > 0.24f) div = 1.5;
                        else                div = 1.0;
                    }
                    else if (s.rollMode == 5 || s.rollMode == 9 || s.rollMode == 13) // 64th Buzz, Trap Hats, Glitch Ratchet
                    {
                        const float p = rawT * (0.40f + 0.60f * s.rollAccel);
                        if      (p > 0.90f) div = (s.rollMode == 9) ? 48.0 : 64.0;
                        else if (p > 0.78f) div = (s.rollMode == 9) ? 24.0 : 32.0;
                        else if (p > 0.62f) div = 16.0;
                        else if (p > 0.42f) div = 8.0;
                        else if (p > 0.22f) div = 4.0;
                        else                div = 2.0;
                    }
                    else if (s.rollMode == 8) // DnB Break
                    {
                        const float p = rawT * (0.35f + 0.65f * s.rollAccel);
                        div = (p > 0.75f) ? 16.0 : ((p > 0.35f) ? 8.0 : 4.0);
                    }
                    else
                    {
                        const float p = rawT * (0.38f + 0.62f * s.rollAccel);
                        if      (p > 0.86f) div = 16.0;
                        else if (p > 0.70f) div = 8.0;
                        else if (p > 0.48f) div = 4.0;
                        else if (p > 0.24f) div = 2.0;
                        else                div = 1.0;
                    }
                    rollDiv = div;
                    rollPhase += div * ppqPerSample;
                    const long long hitIdx = (long long) std::floor (rollPhase);
                    if (hitIdx != lastRollHit)
                    {
                        lastRollHit = hitIdx;
                        const float vel = (1.0f - 0.72f * s.rollVel) + 0.72f * s.rollVel * std::pow (riseE, 1.15f);
                        rollEnv = vel;
                        rollPEnv = 1.0f;
                        rollNoiseEnv = vel;
                        rollPhaseOsc = 0.0f;
                        rollModOsc = 0.0f;
                        rollPanSign = (hitIdx & 1) ? 1.0f : -1.0f;
                        if (s.rollFlam > 0.01f && div <= 8.0)
                        {
                            rollFlamDelay = (int) (0.020f * fsr);
                            rollFlamEnv = vel * s.rollFlam * 0.65f;
                        }
                    }
                    if (rollFlamDelay > 0 && --rollFlamDelay == 0 && rollFlamEnv > 0.01f)
                    {
                        rollEnv = juce::jmax (rollEnv, rollFlamEnv);
                        rollNoiseEnv = juce::jmax (rollNoiseEnv, rollFlamEnv);
                        rollPEnv = juce::jmax (rollPEnv, 0.75f);
                        rollFlamEnv = 0.0f;
                    }
                    if (s.rollFlam > 0.01f && rawT > 0.72f)
                        rollPullEnv = std::pow ((rawT - 0.72f) / 0.28f, 2.2f) * s.rollFlam * 0.45f;
                    else
                        rollPullEnv = 0.0f;

                    if (s.rollMode == 4) // Hybrid Kit adds steady quarter-note kick underneath accelerating snare
                    {
                        const long long bIdx = (long long) std::floor (activeBeat);
                        if (bIdx != lastBeatHit)
                        {
                            lastBeatHit = bIdx;
                            rollKickEnv = 0.85f;
                            rollKickPEnv = 1.0f;
                            rollKickPhase = 0.0f;
                        }
                    }
                }
                else
                {
                    rollPhase = 0.0;
                    lastRollHit = -1;
                    lastBeatHit = -1;
                    rollPullEnv = 0.0f;
                }

                if (rollEnv > 1.0e-4f || rollKickEnv > 1.0e-4f || rollPullEnv > 1.0e-4f)
                {
                    const float rateTight = 1.0f / std::sqrt ((float) juce::jmax (1.0, rollDiv));
                    const float decMul = rateTight * (1.15f - 0.75f * s.rollTight);
                    const float envDec  = std::exp (-1.0f / (juce::jmax (0.010f, 0.16f * decMul) * fsr));
                    const float nzDec   = std::exp (-1.0f / (juce::jmax (0.012f, 0.20f * decMul) * fsr));
                    const float pitchCo = std::exp (-1.0f / (juce::jmax (0.008f, 0.025f * decMul) * fsr));

                    rollEnv *= envDec;
                    rollNoiseEnv *= nzDec;
                    rollPEnv *= pitchCo;

                    const float climbMul = std::exp2 ((s.rollPitch * riseE) / 12.0f);
                    const float rnL = nextNoise(), rnR = nextNoise();

                    float hitL = 0.0f, hitR = 0.0f;
                    if (s.rollMode == 1) // Kick Build
                    {
                        const float f = (48.0f + s.rollTone * 45.0f) * climbMul * (1.0f + 4.5f * rollPEnv * rollPEnv);
                        rollPhaseOsc += f / fsr; rollPhaseOsc -= std::floor (rollPhaseOsc);
                        const float k = std::tanh (std::sin (kTwoPi * rollPhaseOsc) * (1.4f + 2.0f * s.rollTone)) * rollEnv;
                        hitL = hitR = k * 0.78f;
                    }
                    else if (s.rollMode == 2 || s.rollMode == 5) // Tearout Gun & 64th Buzz
                    {
                        const float f = (130.0f + s.rollTone * 160.0f) * climbMul * (1.0f + 5.0f * rollPEnv * rollPEnv);
                        rollPhaseOsc += f / fsr; rollPhaseOsc -= std::floor (rollPhaseOsc);
                        rollModOsc += (f * 1.414f) / fsr; rollModOsc -= std::floor (rollModOsc);
                        const float fm = std::sin (kTwoPi * rollPhaseOsc + 2.6f * rollEnv * std::sin (kTwoPi * rollModOsc));
                        if (updateCoeffs)
                            for (auto& rf : rollFilt) rf.set (1400.0f + s.rollTone * 5000.0f, 1.3f, fsr);
                        float lp, bp, hp;
                        rollFilt[0].tick (rnL, lp, bp, hp); const float snapL = (bp + hp * 0.5f) * rollNoiseEnv;
                        rollFilt[1].tick (rnR, lp, bp, hp); const float snapR = (bp + hp * 0.5f) * rollNoiseEnv;
                        hitL = std::tanh ((fm * rollEnv * 0.9f + snapL * 1.1f) * 1.6f) * 0.6f;
                        hitR = std::tanh ((fm * rollEnv * 0.9f + snapR * 1.1f) * 1.6f) * 0.6f;
                    }
                    else if (s.rollMode == 6) // Clap / Tom Hybrid Fill
                    {
                        const float tomStep = (float) ((lastRollHit & 3)) * 3.0f;
                        const float f = (110.0f + s.rollTone * 140.0f) * std::exp2 (tomStep / 12.0f) * climbMul * (1.0f + 1.4f * rollPEnv);
                        rollPhaseOsc += f / fsr; rollPhaseOsc -= std::floor (rollPhaseOsc);
                        if (updateCoeffs)
                            for (auto& rf : rollFilt) rf.set (1100.0f + s.rollTone * 3800.0f, 1.25f, fsr);
                        float lp, bp, hp;
                        rollFilt[0].tick (rnL, lp, bp, hp); const float clpL = (bp * 1.3f + hp * 0.4f) * rollNoiseEnv;
                        rollFilt[1].tick (rnR, lp, bp, hp); const float clpR = (bp * 1.3f + hp * 0.4f) * rollNoiseEnv;
                        const float tom = std::sin (kTwoPi * rollPhaseOsc) * rollEnv * 0.62f;
                        hitL = (lastRollHit & 1) ? clpL * 0.72f : tom;
                        hitR = (lastRollHit & 1) ? clpR * 0.72f : tom;
                    }
                    else if (s.rollMode == 7) // Riddim Clap (multi-burst clap + tight punch snare)
                    {
                        const float f = (145.0f + s.rollTone * 90.0f) * climbMul * (1.0f + 1.2f * rollPEnv);
                        rollPhaseOsc += f / fsr; rollPhaseOsc -= std::floor (rollPhaseOsc);
                        if (updateCoeffs)
                            for (auto& rf : rollFilt) rf.set (1200.0f + s.rollTone * 3200.0f, 1.4f, fsr);
                        float lp, bp, hp;
                        rollFilt[0].tick (rnL, lp, bp, hp); const float clapL = (bp * 1.5f + hp * 0.6f) * rollNoiseEnv;
                        rollFilt[1].tick (rnR, lp, bp, hp); const float clapR = (bp * 1.5f + hp * 0.6f) * rollNoiseEnv;
                        const float body = std::sin (kTwoPi * rollPhaseOsc) * rollEnv * 0.45f;
                        hitL = std::tanh ((body + clapL * 0.85f) * 1.35f) * 0.7f;
                        hitR = std::tanh ((body + clapR * 0.85f) * 1.35f) * 0.7f;
                    }
                    else if (s.rollMode == 8) // DnB Break (boom-boom-chak + crisp ghost break)
                    {
                        const int stepMod = (int) (lastRollHit & 3);
                        const float f = (stepMod == 0 ? 58.0f : (stepMod == 2 ? 195.0f : 320.0f)) * climbMul * (1.0f + 2.2f * rollPEnv);
                        rollPhaseOsc += f / fsr; rollPhaseOsc -= std::floor (rollPhaseOsc);
                        if (updateCoeffs)
                            for (auto& rf : rollFilt) rf.set (stepMod == 2 ? 2200.0f : 5800.0f, 1.1f, fsr);
                        float lp, bp, hp;
                        rollFilt[0].tick (rnL, lp, bp, hp); const float brL = (bp + hp * 0.6f) * rollNoiseEnv;
                        rollFilt[1].tick (rnR, lp, bp, hp); const float brR = (bp + hp * 0.6f) * rollNoiseEnv;
                        const float shell = std::sin (kTwoPi * rollPhaseOsc) * rollEnv * (stepMod == 0 ? 0.85f : 0.48f);
                        hitL = shell + brL * (stepMod == 0 ? 0.15f : 0.78f);
                        hitR = shell + brR * (stepMod == 0 ? 0.15f : 0.78f);
                    }
                    else if (s.rollMode == 9) // Trap Hats (808 metallic hat roll + pitch drops)
                    {
                        static constexpr float hRat[6] { 1.0f, 1.447f, 1.617f, 1.926f, 2.503f, 2.664f };
                        const float dropStep = (float) ((lastRollHit & 3)) * 2.0f;
                        const float baseF = (310.0f + s.rollTone * 280.0f) * climbMul * std::exp2 (-dropStep / 24.0f);
                        float met = 0.0f;
                        for (int k = 0; k < 6; ++k)
                        {
                            rollHatPhases[(size_t) k] += (baseF * hRat[k]) / fsr;
                            if (rollHatPhases[(size_t) k] >= 1.0f) rollHatPhases[(size_t) k] -= 1.0f;
                            met += (rollHatPhases[(size_t) k] < 0.5f ? 1.0f : -1.0f);
                        }
                        if (updateCoeffs)
                            for (auto& rf : rollFilt) rf.set (4800.0f + s.rollTone * 6000.0f, 1.1f, fsr);
                        float lp, bp, hp;
                        rollFilt[0].tick (rnL * 0.65f + met * 0.12f, lp, bp, hp); const float hL = hp * rollNoiseEnv;
                        rollFilt[1].tick (rnR * 0.65f + met * 0.12f, lp, bp, hp); const float hR = hp * rollNoiseEnv;
                        hitL = hL * 0.78f;
                        hitR = hR * 0.78f;
                    }
                    else if (s.rollMode == 10) // Taiko War (massive stereo cinema drum + rim crack)
                    {
                        const float f = (46.0f + s.rollTone * 35.0f) * climbMul * (1.0f + 2.8f * rollPEnv * rollPEnv);
                        rollPhaseOsc += f / fsr; rollPhaseOsc -= std::floor (rollPhaseOsc);
                        rollModOsc += (f * 1.505f) / fsr; rollModOsc -= std::floor (rollModOsc);
                        const float boom = std::tanh ((std::sin (kTwoPi * rollPhaseOsc) + 0.35f * std::sin (kTwoPi * rollModOsc)) * 1.8f) * rollEnv;
                        const float crack = rnL * rollPEnv * rollPEnv * 0.42f;
                        hitL = boom * 0.80f + crack;
                        hitR = boom * 0.80f - crack * 0.7f;
                    }
                    else if (s.rollMode == 11) // Industrial Metal (inharmonic FM pipe clang roll)
                    {
                        const float f = (120.0f + s.rollTone * 220.0f) * climbMul * (1.0f + 1.8f * rollPEnv);
                        rollPhaseOsc += f / fsr; rollPhaseOsc -= std::floor (rollPhaseOsc);
                        rollModOsc += (f * 1.414f) / fsr; rollModOsc -= std::floor (rollModOsc);
                        rollMod2Osc += (f * 2.31f) / fsr; rollMod2Osc -= std::floor (rollMod2Osc);
                        const float clang = std::tanh (std::sin (kTwoPi * rollPhaseOsc + 2.4f * rollEnv * (std::sin (kTwoPi * rollModOsc) + 0.6f * std::sin (kTwoPi * rollMod2Osc))) * 2.0f) * rollEnv;
                        hitL = clang * 0.68f + rnL * rollNoiseEnv * 0.32f;
                        hitR = clang * 0.68f + rnR * rollNoiseEnv * 0.32f;
                    }
                    else if (s.rollMode == 12) // Halftime Stomp (heavy 42 Hz stomp kick + wide slap snare)
                    {
                        const bool isKick = (lastRollHit & 1) == 0;
                        const float f = (isKick ? 42.0f : (165.0f + s.rollTone * 110.0f)) * climbMul * (1.0f + 3.8f * rollPEnv * rollPEnv);
                        rollPhaseOsc += f / fsr; rollPhaseOsc -= std::floor (rollPhaseOsc);
                        const float kSig = std::tanh (std::sin (kTwoPi * rollPhaseOsc) * (isKick ? 2.2f : 1.4f)) * rollEnv;
                        hitL = kSig * 0.75f + (isKick ? 0.0f : rnL * rollNoiseEnv * 0.55f);
                        hitR = kSig * 0.75f + (isKick ? 0.0f : rnR * rollNoiseEnv * 0.55f);
                    }
                    else if (s.rollMode == 13) // Glitch Ratchet (pitch-jumping crushed micro-perc bursts)
                    {
                        const float jump = (float) (((lastRollHit * 7) % 12)) - 4.0f;
                        const float f = (180.0f + s.rollTone * 240.0f) * std::exp2 (jump / 12.0f) * climbMul;
                        rollPhaseOsc += f / fsr; rollPhaseOsc -= std::floor (rollPhaseOsc);
                        const float sq = std::round (std::sin (kTwoPi * rollPhaseOsc) * 4.0f) / 4.0f * rollEnv;
                        hitL = (sq * 0.65f + rnL * rollNoiseEnv * 0.45f) * 0.72f;
                        hitR = (sq * 0.65f + rnR * rollNoiseEnv * 0.45f) * 0.72f;
                    }
                    else // Snare Roll, Triplet, Hybrid Kit snare
                    {
                        const float f = (165.0f + s.rollTone * 110.0f) * climbMul * (1.0f + 0.85f * rollPEnv);
                        rollPhaseOsc += f / fsr; rollPhaseOsc -= std::floor (rollPhaseOsc);
                        if (updateCoeffs)
                            for (auto& rf : rollFilt) rf.set (1300.0f + s.rollTone * 4500.0f, 0.85f, fsr);
                        float lp, bp, hp;
                        rollFilt[0].tick (rnL, lp, bp, hp); const float sL = (bp + hp * 0.45f) * rollNoiseEnv;
                        rollFilt[1].tick (rnR, lp, bp, hp); const float sR = (bp + hp * 0.45f) * rollNoiseEnv;
                        const float body = std::sin (kTwoPi * rollPhaseOsc) * rollEnv * 0.55f;
                        hitL = body + sL * 0.65f;
                        hitR = body + sR * 0.65f;
                    }

                    if (rollPullEnv > 1.0e-4f)
                    {
                        hitL += rnL * rollPullEnv;
                        hitR += rnR * rollPullEnv;
                    }

                    if (s.rollMode == 4 && rollKickEnv > 1.0e-4f)
                    {
                        rollKickEnv *= std::exp (-1.0f / (0.14f * fsr));
                        rollKickPEnv *= std::exp (-1.0f / (0.022f * fsr));
                        const float kf = 50.0f * (1.0f + 4.5f * rollKickPEnv * rollKickPEnv);
                        rollKickPhase += kf / fsr; rollKickPhase -= std::floor (rollKickPhase);
                        const float kick = std::tanh (std::sin (kTwoPi * rollKickPhase) * 1.6f) * rollKickEnv * 0.65f;
                        hitL += kick;
                        hitR += kick;
                    }

                    const float pan = 0.5f + 0.45f * s.rollSpread * rollPanSign;
                    const float pL = (1.0f - pan) * 1.41f * (1.0f - 0.35f * s.rollSpread) + 0.35f * s.rollSpread * (1.0f - pan) * 2.0f;
                    const float pR = pan * 1.41f * (1.0f - 0.35f * s.rollSpread) + 0.35f * s.rollSpread * pan * 2.0f;
                    const float gL = 1.0f + s.rollSpread * (pL - 1.0f);
                    const float gR = 1.0f + s.rollSpread * (pR - 1.0f);
                    rL = hitL * gL * s.rollLvl * 0.72f;
                    rR = hitR * gR * s.rollLvl * 0.72f;
                }
            }

            // ---- Pre-Drop Gap Processing on (trk + Tone + Roll)
            float preL = trkL + (tL + rL) * s.level;
            float preR = trkR + (tR + rR) * s.level;

            for (int c = 0; c < 2; ++c)
                brakeBuf[(size_t) c][(size_t) brakeWrite] = (c == 0 ? preL : preR);

            float gapToneRollMul = 1.0f;
            if ((layerMask & 8) != 0 && inGap)
            {
                if (s.gapMode == 0) // Mute Cut
                {
                    brakeFade = juce::jmax (0.0f, brakeFade - 1.0f / (0.005f * fsr));
                    preL *= brakeFade;
                    preR *= brakeFade;
                    gapToneRollMul = brakeFade;
                }
                else if (s.gapMode == 1) // Tape Brake
                {
                    if (! brakeWasGap) brakeRead = (double) brakeWrite;
                    const float speed = std::pow (juce::jmax (0.0f, 1.0f - gapT), 1.85f);
                    brakeRead += (double) speed;
                    const int r0 = (int) std::floor (brakeRead);
                    const float fr = (float) (brakeRead - (double) r0);
                    const float fade = juce::jmin (1.0f, speed * 3.5f);
                    for (int c = 0; c < 2; ++c)
                    {
                        const auto& bb = brakeBuf[(size_t) c];
                        const float a = bb[(size_t) (r0 & brakeMask)];
                        const float b = bb[(size_t) ((r0 + 1) & brakeMask)];
                        const float v = (a + fr * (b - a)) * fade;
                        if (c == 0) preL = v; else preR = v;
                    }
                    gapToneRollMul = fade;
                }
                else if (s.gapMode == 2) // Rev Suck (high-pass + duck music while suck rises)
                {
                    const float duck = 1.0f - 0.78f * std::pow (gapT, 0.7f);
                    if (updateCoeffs)
                        for (auto& gf : gapSlamFilt) gf.set (900.0f + 2200.0f * gapT, 1.1f, fsr);
                    float lp, bp, hp;
                    gapSlamFilt[0].tick (preL, lp, bp, hp); preL = hp * duck;
                    gapSlamFilt[1].tick (preR, lp, bp, hp); preR = hp * duck;
                    gapToneRollMul = duck;
                }
                else if (s.gapMode == 3) // Filter Slam (choke into tight bandpass)
                {
                    if (updateCoeffs)
                        for (auto& gf : gapSlamFilt) gf.set (1150.0f - 450.0f * gapT, 4.5f, fsr);
                    float lp, bp, hp;
                    gapSlamFilt[0].tick (preL, lp, bp, hp); preL = bp * 0.75f;
                    gapSlamFilt[1].tick (preR, lp, bp, hp); preR = bp * 0.75f;
                    gapToneRollMul = 0.55f;
                }
                else if (s.gapMode == 4) // Fakeout (early mini-hit, then dead silence before real drop!)
                {
                    if (! brakeWasGap)
                    {
                        fakeHitEnv = 1.0f;
                        fakeHitPhase = 0.0f;
                    }
                    float fakeSig = 0.0f;
                    if (gapT < 0.36f)
                    {
                        fakeHitEnv *= fakeCoef;
                        fakeHitPhase += (72.0f + 90.0f * fakeHitEnv) / fsr;
                        fakeHitPhase -= std::floor (fakeHitPhase);
                        fakeSig = (std::sin (kTwoPi * fakeHitPhase) * 0.65f + nextNoise() * 0.25f) * fakeHitEnv * 0.55f * s.level;
                    }
                    const float gate = gapT < 0.32f ? (1.0f - gapT * 2.5f) : 0.0f;
                    preL = preL * juce::jmax (0.0f, gate) + fakeSig;
                    preR = preR * juce::jmax (0.0f, gate) + fakeSig;
                    gapToneRollMul = juce::jmax (0.0f, gate);
                }
                else if (s.gapMode == 5) // Backspin / Vinyl Rewind
                {
                    if (! brakeWasGap) brakeRead = (double) brakeWrite;
                    const float speed = 0.5f + 2.8f * std::pow (gapT, 0.75f);
                    brakeRead -= (double) speed;
                    const int r0 = (int) std::floor (brakeRead);
                    const float fr = (float) (brakeRead - (double) r0);
                    const float fade = gapT < 0.88f ? 1.0f : juce::jmax (0.0f, (1.0f - gapT) / 0.12f);
                    for (int c = 0; c < 2; ++c)
                    {
                        const auto& bb = brakeBuf[(size_t) c];
                        const float a = bb[(size_t) (r0 & brakeMask)];
                        const float b = bb[(size_t) ((r0 + 1) & brakeMask)];
                        const float v = (a + fr * (b - a)) * fade;
                        if (c == 0) preL = v; else preR = v;
                    }
                    gapToneRollMul = fade;
                }
                else if (s.gapMode == 6) // Stutter Freeze Repeat
                {
                    if (! brakeWasGap)
                    {
                        stutLenSamples = juce::jlimit (64, brakeMask / 2, (int) (0.25 / ppqPerSample));
                        stutPos = 0;
                        brakeRead = (double) (brakeWrite - stutLenSamples);
                    }
                    const int sliceLen = juce::jmax (32, (int) ((float) stutLenSamples * (1.0f - 0.68f * gapT)));
                    const int rp = ((int) brakeRead + (stutPos % sliceLen)) & brakeMask;
                    preL = brakeBuf[0][(size_t) rp];
                    preR = brakeBuf[1][(size_t) rp];
                    ++stutPos;
                    gapToneRollMul = 1.0f;
                }
                else // 7: Pitch Dive Vacuum
                {
                    if (! brakeWasGap) brakeRead = (double) brakeWrite;
                    const float speed = std::pow (juce::jmax (0.05f, 1.0f - gapT * 0.92f), 2.4f);
                    brakeRead += (double) speed;
                    const int r0 = (int) std::floor (brakeRead);
                    const float fr = (float) (brakeRead - (double) r0);
                    const float fade = gapT < 0.85f ? 1.0f - 0.3f * gapT : juce::jmax (0.0f, (1.0f - gapT) / 0.15f) * 0.7f;
                    for (int c = 0; c < 2; ++c)
                    {
                        const auto& bb = brakeBuf[(size_t) c];
                        const float a = bb[(size_t) (r0 & brakeMask)];
                        const float b = bb[(size_t) ((r0 + 1) & brakeMask)];
                        const float v = (a + fr * (b - a)) * fade;
                        if (c == 0) preL = v; else preR = v;
                    }
                    gapToneRollMul = fade;
                }
            }
            else
            {
                brakeFade = juce::jmin (1.0f, brakeFade + 1.0f / (0.004f * fsr));
                preL *= brakeFade;
                preR *= brakeFade;
            }
            brakeWasGap = inGap;
            brakeWrite = (brakeWrite + 1) & brakeMask;

            // Add noise + pre-drop suck + Pre-Drop Callout / Tag WAV
            preL += (nL + suckL) * s.level;
            preR += (nR + suckR) * s.level;

            if ((layerMask & 32) != 0 && s.tagOn && inBuild && ! tagWavL.empty())
            {
                const juce::SpinLock::ScopedTryLockType lock (tagLock);
                if (lock.isLocked() && ! tagWavL.empty())
                {
                    const double remSec = juce::jmax (0.0, (totalBeats - activeBeat) * 60.0 / juce::jmax (40.0, bpm));
                    const double wavDur = (double) tagWavL.size() / tagWavSr;
                    const double maxTagDur = gapBeats > 0.0 ? gapBeats * 60.0 / juce::jmax (40.0, bpm) : (2.0 * 60.0 / juce::jmax (40.0, bpm));
                    const double playDur = juce::jmin (wavDur, maxTagDur);
                    if (remSec <= playDur && remSec > 0.0)
                    {
                        const double posSec = playDur - remSec;
                        const double idxD = posSec * tagWavSr;
                        const int i0 = (int) idxD;
                        if (i0 + 1 < (int) tagWavL.size())
                        {
                            const float fr = (float) (idxD - (double) i0);
                            const float tl = tagWavL[(size_t) i0] + fr * (tagWavL[(size_t) (i0 + 1)] - tagWavL[(size_t) i0]);
                            const float tr = tagWavR[(size_t) i0] + fr * (tagWavR[(size_t) (i0 + 1)] - tagWavR[(size_t) i0]);
                            preL += tl * s.tagLvl * s.level;
                            preR += tr * s.tagLvl * s.level;
                        }
                    }
                }
            }

            // Feed Washout Reverb
            if (i < washCount)
            {
                const float send = (s.fxOn && inBuild && ! inGap) ? s.fxWash * std::pow (riseE, 1.35f) : 0.0f;
                washSendBlock = juce::jmax (washSendBlock, send);
                wl[i] = preL * send;
                wr[i] = preR * send;
            }

            // ---- Layer 5: Drop Impact & Downlifter
            float iL = 0.0f, iR = 0.0f;
            if ((layerMask & 16) != 0 && s.impOn && (impSubEnv > 1.0e-4f || impDownEnv > 1.0e-4f || impBraamEnv > 1.0e-4f))
            {
                impSubEnv *= impSubCoef;
                impPitchEnv *= impPitCoef;
                impSlamEnv *= impSlamCoef;
                impDownEnv *= impDownCoef;
                impBraamEnv *= impBraamCoef;
                impAttack = juce::jmin (1.0f, impAttack + 1.0f / (0.0012f * fsr));

                const float rootSub = studioSubHz (impKey);
                const float subFreq = rootSub * (1.0f + s.impDive * 4.5f * impPitchEnv * impPitchEnv * impPitchEnv);
                impSubPhase += subFreq / fsr;
                impSubPhase -= std::floor (impSubPhase);
                const float drv = 1.0f + 3.5f * s.impPunch;
                const float sub = std::tanh (std::sin (kTwoPi * impSubPhase) * drv) / std::tanh (drv) * impSubEnv * s.impSub * 0.85f;

                float bodyL = 0.0f, bodyR = 0.0f;
                const float nzL = nextNoise(), nzR = nextNoise();

                if (s.impMode == 0) // Sub + Crash
                {
                    bodyL = nzL * 0.45f * impSlamEnv * s.impPunch;
                    bodyR = nzR * 0.45f * impSlamEnv * s.impPunch;
                }
                else if (s.impMode == 1) // Tearout Slam
                {
                    const float cf = rootSub * 2.5f * (1.0f + 3.0f * impPitchEnv);
                    impClangPhase += cf / fsr; impClangPhase -= std::floor (impClangPhase);
                    impClangMod += (cf * 1.414f) / fsr; impClangMod -= std::floor (impClangMod);
                    const float clL = std::tanh (std::sin (kTwoPi * impClangPhase + 3.5f * impSlamEnv * std::sin (kTwoPi * impClangMod)) * 2.0f);
                    const float clR = std::tanh (std::sin (kTwoPi * impClangPhase + 0.25f + 3.5f * impSlamEnv * std::sin (kTwoPi * impClangMod * 1.01f)) * 2.0f);
                    bodyL = (clL * 0.55f + nzL * 0.5f * impPitchEnv) * impSlamEnv * (0.5f + 0.5f * s.impPunch);
                    bodyR = (clR * 0.55f + nzR * 0.5f * impPitchEnv) * impSlamEnv * (0.5f + 0.5f * s.impPunch);
                }
                else if (s.impMode == 2) // Cinema Braam
                {
                    const float bFreq = rootSub * 2.0f;
                    static constexpr float ratios[5] { 1.0f, 1.006f, 0.994f, 1.498f, 2.0f };
                    static constexpr float pans[5]   { 0.5f, 0.25f, 0.75f, 0.35f, 0.65f };
                    float sL = 0.0f, sR = 0.0f;
                    for (int v = 0; v < 5; ++v)
                    {
                        const float dt = juce::jlimit (20.0f, fsr * 0.45f, bFreq * ratios[v]) / fsr;
                        braamPhases[(size_t) v] += dt;
                        if (braamPhases[(size_t) v] >= 1.0f) braamPhases[(size_t) v] -= 1.0f;
                        const float sv = (2.0f * braamPhases[(size_t) v] - 1.0f) - polyBlep (braamPhases[(size_t) v], dt);
                        sL += sv * (1.0f - pans[v]) * 0.45f;
                        sR += sv * pans[v] * 0.45f;
                    }
                    if (updateCoeffs)
                    {
                        const float bf = 220.0f + 4200.0f * impSlamEnv * (0.4f + 0.6f * s.impPunch);
                        for (auto& f : impBraamFilt) f.set (bf, 1.4f, fsr);
                    }
                    float lp, bp, hp;
                    impBraamFilt[0].tick (sL, lp, bp, hp); bodyL = std::tanh (lp * 1.4f) * impBraamEnv * 0.65f;
                    impBraamFilt[1].tick (sR, lp, bp, hp); bodyR = std::tanh (lp * 1.4f) * impBraamEnv * 0.65f;
                }
                else if (s.impMode == 3) // Laser Drop
                {
                    const float lf = rootSub + 2600.0f * std::pow (impSlamEnv, 2.2f);
                    impLaserPhase += lf / fsr; impLaserPhase -= std::floor (impLaserPhase);
                    const float las = std::sin (kTwoPi * impLaserPhase + 2.2f * impSlamEnv * std::sin (kTwoPi * impLaserPhase * 1.5f)) * impSlamEnv;
                    bodyL = las * 0.6f + nzL * 0.35f * impPitchEnv;
                    bodyR = las * 0.6f + nzR * 0.35f * impPitchEnv;
                }
                else if (s.impMode == 4) // Rev Impact
                {
                    bodyL = nzL * 0.6f * impPitchEnv + std::sin (kTwoPi * impSubPhase * 2.0f) * impSlamEnv * 0.25f;
                    bodyR = nzR * 0.6f * impPitchEnv + std::sin (kTwoPi * impSubPhase * 2.0f) * impSlamEnv * 0.25f;
                }
                else if (s.impMode == 5) // Anvil / Metallic Gong
                {
                    static constexpr float gRat[5] { 1.0f, 1.414f, 1.732f, 2.236f, 2.828f };
                    const float gf = rootSub * 3.0f;
                    float gL = 0.0f, gR = 0.0f;
                    for (int v = 0; v < 5; ++v)
                    {
                        gongPhases[(size_t) v] += (gf * gRat[v]) / fsr;
                        gongPhases[(size_t) v] -= std::floor (gongPhases[(size_t) v]);
                        const float gs = std::sin (kTwoPi * gongPhases[(size_t) v] + 1.4f * impSlamEnv * std::sin (kTwoPi * gongPhases[(size_t) ((v + 1) % 5)]));
                        if ((v & 1) == 0) gL += gs * 0.32f; else gR += gs * 0.32f;
                    }
                    bodyL = std::tanh (gL * 1.5f) * impBraamEnv * 0.72f;
                    bodyR = std::tanh (gR * 1.5f) * impBraamEnv * 0.72f;
                }
                else if (s.impMode == 6) // Sub-Earthquake + Braam Stack
                {
                    const float bFreq = rootSub * 2.0f;
                    static constexpr float ratios[5] { 1.0f, 1.008f, 0.992f, 1.498f, 2.0f };
                    static constexpr float pans[5]   { 0.5f, 0.2f, 0.8f, 0.3f, 0.7f };
                    float sL = 0.0f, sR = 0.0f;
                    for (int v = 0; v < 5; ++v)
                    {
                        const float dt = juce::jlimit (20.0f, fsr * 0.45f, bFreq * ratios[v]) / fsr;
                        braamPhases[(size_t) v] += dt;
                        if (braamPhases[(size_t) v] >= 1.0f) braamPhases[(size_t) v] -= 1.0f;
                        const float sv = (2.0f * braamPhases[(size_t) v] - 1.0f) - polyBlep (braamPhases[(size_t) v], dt);
                        sL += sv * (1.0f - pans[v]) * 0.5f;
                        sR += sv * pans[v] * 0.5f;
                    }
                    if (updateCoeffs)
                    {
                        const float bf = 300.0f + 5600.0f * impSlamEnv * (0.4f + 0.6f * s.impPunch);
                        for (auto& f : impBraamFilt) f.set (bf, 1.8f, fsr);
                    }
                    float lp, bp, hp;
                    impBraamFilt[0].tick (sL, lp, bp, hp); bodyL = std::tanh (lp * 2.2f) * impBraamEnv * 0.75f;
                    impBraamFilt[1].tick (sR, lp, bp, hp); bodyR = std::tanh (lp * 2.2f) * impBraamEnv * 0.75f;
                }
                else // 7: Glitch Shatter
                {
                    if ((glitchCount++ & 255) == 0)
                    {
                        glitchHoldL = nextNoise() * 1.4f;
                        glitchHoldR = nextNoise() * 1.4f;
                    }
                    const float gf = rootSub * (3.0f + 8.0f * std::abs (glitchHoldL));
                    impClangPhase += gf / fsr; impClangPhase -= std::floor (impClangPhase);
                    const float shardL = std::sin (kTwoPi * impClangPhase + 3.0f * glitchHoldL) * impSlamEnv;
                    const float shardR = std::sin (kTwoPi * impClangPhase + 3.0f * glitchHoldR) * impSlamEnv;
                    bodyL = (shardL * 0.55f + nzL * 0.45f * impPitchEnv) * (0.55f + 0.45f * s.impPunch);
                    bodyR = (shardR * 0.55f + nzR * 0.45f * impPitchEnv) * (0.55f + 0.45f * s.impPunch);
                }

                // Sweeping stereo downlifter
                float dlL = 0.0f, dlR = 0.0f;
                if (s.impDown > 0.001f)
                {
                    if (updateCoeffs)
                    {
                        const float df = 180.0f + 12500.0f * impDownEnv * impDownEnv;
                        for (auto& f : impDownFilt) f.set (df, 1.15f, fsr);
                    }
                    float lp, bp, hp;
                    impDownFilt[0].tick (nzL, lp, bp, hp); dlL = (lp * 0.65f + bp * 0.45f) * impDownEnv * s.impDown * 0.55f;
                    impDownFilt[1].tick (nzR, lp, bp, hp); dlR = (lp * 0.65f + bp * 0.45f) * impDownEnv * s.impDown * 0.55f;
                }

                // Tail Stereo Width on body + downlifter (keep mono sub centred!)
                const float midBD = 0.5f * ((bodyL + dlL) + (bodyR + dlR));
                const float sideBD = 0.5f * ((bodyL + dlL) - (bodyR + dlR)) * (s.impWidth * 2.0f);
                const float wL = midBD + sideBD, wR = midBD - sideBD;

                // Post-Drop beat-synced sidechain pump
                float pump = 1.0f;
                if (s.impPump > 0.001f)
                {
                    const float bf = (float) (ppq - std::floor (ppq));
                    pump = 1.0f - s.impPump * 0.85f * std::exp (-bf * 5.0f);
                }

                iL = (sub + wL) * impAttack * pump * s.impLvl;
                iR = (sub + wR) * impAttack * pump * s.impLvl;
            }

            // ---- Layer 6: Created Drop Sound Playback (Bounced / Captured / Loaded WAV on Beat 1)
            float dsL = 0.0f, dsR = 0.0f;
            if ((layerMask & 0x40) != 0 && s.dropSndOn && dropWavActive)
            {
                const juce::SpinLock::ScopedTryLockType lock (dropWavLock);
                if (lock.isLocked() && dropWavL.size() >= 2)
                {
                    const int lenD = (int) dropWavL.size();
                    const int dMode = juce::jlimit (0, 4, s.dropSndMode);
                    float stShift = s.dropSndPitch;
                    float chopMul = 1.0f;

                    if (dMode == 1) // Pitch Dive Drop (+12 -> target pitch)
                    {
                        stShift += 12.0f * impPitchEnv;
                    }
                    else if (dMode == 2 || dMode == 3) // Riddim Chop (1/8) or Gun Stutter (1/16)
                    {
                        const double divRate = (dMode == 2) ? 2.0 : 4.0;
                        const double beatPos = ppq * divRate;
                        const long long subIdx = (long long) std::floor (beatPos);
                        const float phaseF = (float) (beatPos - (double) subIdx);
                        if (subIdx != dropWavSubDiv)
                        {
                            dropWavSubDiv = subIdx;
                            dropWavPos = 0.0;
                        }
                        const float gateDec = dMode == 2 ? 4.5f : 7.5f;
                        chopMul = std::exp (-phaseF * gateDec) * (dropWavEnv > 0.02f ? dropWavEnv : 0.0f);
                    }

                    const double posInc = (dropWavSr / sr) * (double) std::exp2 (stShift / 12.0f);
                    if (dMode == 4) // Loop Tail
                    {
                        while (dropWavPos >= (double) (lenD - 1)) dropWavPos -= (double) (lenD - 1);
                        if (dropWavPos < 0.0) dropWavPos = 0.0;
                    }

                    const int i0 = (int) dropWavPos;
                    if (i0 + 1 < lenD)
                    {
                        const float fr = (float) (dropWavPos - (double) i0);
                        dsL = dropWavL[(size_t) i0] + fr * (dropWavL[(size_t) (i0 + 1)] - dropWavL[(size_t) i0]);
                        dsR = dropWavR[(size_t) i0] + fr * (dropWavR[(size_t) (i0 + 1)] - dropWavR[(size_t) i0]);

                        float dPump = 1.0f;
                        if (s.impPump > 0.001f)
                        {
                            const float bf = (float) (ppq - std::floor (ppq));
                            dPump = 1.0f - s.impPump * 0.85f * std::exp (-bf * 5.0f);
                        }
                        const float g = s.dropSndLvl * dPump * chopMul * (dMode == 4 ? dropWavEnv : 1.0f);
                        dsL *= g;
                        dsR *= g;
                        dropWavPos += posInc;
                    }
                    else
                    {
                        dropWavActive = false;
                    }
                    dropWavEnv *= impSubCoef;
                    if (dMode == 4 && dropWavEnv < 1.0e-3f) dropWavActive = false;
                }
            }

            ch[0][i] = preL + (iL + dsL) * s.level;
            if (numCh > 1) ch[1][i] = preR + (iR + dsR) * s.level;

            // Record preview columns if rendering visual preview
            if (preview != nullptr)
            {
                const int col = juce::jlimit (0, PreviewData::kCols - 1,
                    (int) (((int64_t) (previewSampleOffset + i) * PreviewData::kCols) / previewTotalSamples));
                const float tlPeak = std::abs (tL) * gapToneRollMul;
                const float nzPeak = juce::jmax (std::abs (nL) * (inGap && s.gapMode == 0 ? 0.0f : 1.0f), std::abs (suckL));
                const float rlPeak = std::abs (rL) * gapToneRollMul;
                const float imPeak = std::abs (iL);
                const float dsPeak = std::abs (dsL);
                preview->tone[(size_t) col]    = juce::jmax (preview->tone[(size_t) col], tlPeak);
                preview->noise[(size_t) col]   = juce::jmax (preview->noise[(size_t) col], nzPeak);
                preview->roll[(size_t) col]    = juce::jmax (preview->roll[(size_t) col], rlPeak);
                preview->impact[(size_t) col]  = juce::jmax (preview->impact[(size_t) col], imPeak);
                preview->dropSnd[(size_t) col] = juce::jmax (preview->dropSnd[(size_t) col], dsPeak);
            }

            // Track last UI status
            if (inGap)          lastUiPhase = PhaseGap;
            else if (inBuild)   lastUiPhase = PhaseBuild;
            else if (impSubEnv > 0.01f || impDownEnv > 0.01f || dropWavActive) lastUiPhase = PhaseImpact;
            else if (armed)     lastUiPhase = PhaseArmed;
            else                lastUiPhase = PhaseIdle;

            lastUiPos   = tlPos;
            lastUiCurve = riseE;
            lastUiBar   = (float) (activeBeat / 4.0) + 1.0f;
        }

        // ---- Chunk Washout Reverb Output (Cut / Ring / Duck)
        if ((layerMask & 8) != 0 && s.fxOn && s.fxWash > 0.001f && washCount == n)
        {
            if (washSendBlock > 1.0e-4f || washTailEnv > 1.0e-4f)
            {
                juce::Reverb::Parameters rp;
                rp.roomSize = 0.94f;
                rp.damping = 0.28f;
                rp.wetLevel = 1.0f;
                rp.dryLevel = 0.0f;
                rp.width = 1.0f;
                rp.freezeMode = 0.0f;
                washVerb.setParameters (rp);
                washVerb.processStereo (wl, wr, n);

                float peakW = 0.0f;
                for (int i = 0; i < n; ++i)
                {
                    if (s.fxTail == 0 && ! inBuildBlock)
                        washCutFade = juce::jmax (0.0f, washCutFade - 1.0f / (0.012f * fsr));
                    else if (inBuildBlock)
                        washCutFade = 1.0f;

                    float duck = 1.0f;
                    if (s.fxTail == 2 && ! inBuildBlock)
                    {
                        const double b = ppq0 + (double) i * ppqPerSample;
                        const float bf = (float) (b - std::floor (b));
                        duck = 1.0f - 0.82f * std::exp (-bf * 5.0f);
                    }
                    const float g = 0.78f * washCutFade * duck;
                    wl[i] *= g;
                    wr[i] *= g;
                    peakW = juce::jmax (peakW, std::abs (wl[i]), std::abs (wr[i]));
                    ch[0][i] += wl[i];
                    if (numCh > 1) ch[1][i] += wr[i];
                }
                washTailEnv = peakW;
                if (s.fxTail == 0 && ! inBuildBlock && washCutFade <= 0.001f)
                {
                    washVerb.reset();
                    washTailEnv = 0.0f;
                }
            }
        }

        // Gentle safety soft-clip on synthesized headroom spikes so no sample ever blows past NaN/Inf
        for (int c = 0; c < numCh; ++c)
            for (int i = 0; i < n; ++i)
                ch[c][i] = std::isfinite (ch[c][i]) ? juce::jlimit (-4.0f, 4.0f, ch[c][i]) : 0.0f;

        if (preview == nullptr)
        {
            uiPhase.store (lastUiPhase);
            uiTimelinePos.store (lastUiPos);
            uiBuildCurve.store (lastUiCurve);
            uiBuildBar.store (lastUiBar);
            uiImpactEnv.store (juce::jmax (impSubEnv, impDownEnv));
            uiAuditioning.store (audActive);
            uiArmed.store (armed);
            uiPitchSt.store (pitchBlock);
        }
    }

    double sr = 44100.0;
    uint32_t prng = 0x13579BDFu;

    // Transport / audition state
    std::atomic<bool> reqPlay { false }, reqDrop { false }, reqArm { false }, reqStop { false };
    bool audActive = false, audDropped = false;
    double audBeats = 0.0, audStartBeats = 0.0;
    int audKeyOverride = -1;
    bool armed = false;
    long long armStartBar = -1;
    bool oneShotActive = false, oneShotDropped = false;
    double oneShotBeats = 0.0;
    int midiKeyOverride = -1, midiImpKeyOverride = -1;
    double lastAutoPos = -1.0;
    float lastManualE = 0.0f;

    // Tone Synth
    float toneEnv = 0.0f;
    double pulsePhase = 0.0, laserPhase = 0.0, laserFreqPhase = 0.0;
    long long laserLastStep = -1;
    std::array<float, 5> sawPhases {};
    std::array<float, 6> shepPhases {};
    float fmCarPhase = 0.0f, fmModPhase = 0.0f;
    std::array<SVF, 2> toneFilt;
    std::array<std::array<SVF, 3>, 2> toneFmtFilt;
    std::array<std::vector<float>, 2> toneCombBuf;
    std::array<float, 2> toneCombDamp {};
    int toneCombMask = 0, toneCombWrite = 0;

    // Noise & Air
    float noiseEnv = 0.0f, suckEnv = 0.0f;
    double noisePanPhase = 0.0;
    std::array<std::array<float, 3>, 2> pinkState {};
    std::array<float, 2> noiseTilt {};
    std::array<SVF, 2> noiseFilt, suckFilt;
    std::array<std::vector<float>, 2> flangeBuf, windBuf;
    int flangeMask = 0, flangeWrite = 0, windMask = 0, windWrite = 0;
    float shHoldL = 0.0f, shHoldR = 0.0f, shCounter = 0.0f;
    std::array<float, 6> cymPhases {};
    std::array<float, 2> brownState {};
    float rainPhase = 0.0f, rainFreq = 1200.0f, rainEnv = 0.0f, rainPan = 0.5f;
    long long rainStep = -1;
    std::array<std::array<Allpass1, 4>, 2> noiseAp;
    std::array<float, 2> noiseApFb {};
    std::array<std::array<SVF, 3>, 2> noiseExtraFilt;

    // Build Roll
    double rollPhase = 0.0, rollDiv = 1.0;
    long long lastRollHit = -1, lastBeatHit = -1;
    float rollEnv = 0.0f, rollPEnv = 0.0f, rollNoiseEnv = 0.0f, rollPhaseOsc = 0.0f, rollModOsc = 0.0f, rollMod2Osc = 0.0f;
    std::array<float, 6> rollHatPhases {};
    float rollKickEnv = 0.0f, rollKickPEnv = 0.0f, rollKickPhase = 0.0f;
    float rollPanSign = 1.0f, rollFlamEnv = 0.0f, rollPullEnv = 0.0f;
    int rollFlamDelay = 0;
    std::array<SVF, 2> rollFilt;

    // Track Build FX & Pre-Drop Gap
    std::array<std::vector<float>, 2> brakeBuf, washBuf;
    int brakeMask = 0, brakeWrite = 0, stutLenSamples = 1, stutPos = 0;
    double brakeRead = 0.0;
    bool brakeWasGap = false;
    float brakeFade = 1.0f, fxStutSmooth = 1.0f, dropBoostEnv = 0.0f, fakeHitEnv = 0.0f, fakeHitPhase = 0.0f;
    std::array<SVF, 2> fxHpFilt, gapSlamFilt;
    juce::Reverb washVerb;
    float washTailEnv = 0.0f, washCutFade = 1.0f;

    // Pre-drop Callout / Vocal Tag WAV
    std::vector<float> tagWavL, tagWavR;
    double tagWavSr = 48000.0;
    juce::SpinLock tagLock;

    // Created Drop Sound WAV Layer
    std::vector<float> dropWavL, dropWavR;
    double dropWavSr = 48000.0, dropWavPos = 0.0;
    juce::String dropWavLabel;
    juce::SpinLock dropWavLock;
    bool dropWavActive = false;
    float dropWavEnv = 0.0f;
    long long dropWavSubDiv = -1;

    // Drop Impact & Downlifter
    float impSubEnv = 0.0f, impPitchEnv = 0.0f, impSlamEnv = 0.0f, impDownEnv = 0.0f, impBraamEnv = 0.0f, impAttack = 0.0f;
    float impSubPhase = 0.0f, impClangPhase = 0.0f, impClangMod = 0.0f, impLaserPhase = 0.0f;
    float glitchHoldL = 0.0f, glitchHoldR = 0.0f;
    int impKey = 5, glitchCount = 0;
    std::array<float, 5> braamPhases {}, gongPhases {};
    std::array<SVF, 2> impDownFilt, impBraamFilt;
};
} // namespace rip
