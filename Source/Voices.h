#pragma once
#include "DSP.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <vector>

// Synth voices shared by the audio engine and the editor's waveform previews,
// so what you see in a layer's display is exactly what it will play.
namespace rip
{
//==============================================================================
// Disperser: a stack of identical allpass filters. It smears the phase around
// one frequency, turning a transient into the downward "pew" of riddim basses.
struct Disperser
{
    static constexpr int maxStages = 32;
    float b0[2] { 1.0f, 1.0f }, b1[2] {}, a1[2] {}, a2[2] {};
    float z1[2][maxStages] {}, z2[2][maxStages] {};
    float fbState[2] {};

    void set (float f, float q, float sr, float spread = 0.0f) noexcept
    {
        const float spr = std::clamp (spread, 0.0f, 1.0f) * 0.35f;
        for (int c = 0; c < 2; ++c)
        {
            const float fc = f * (c == 0 ? (1.0f + spr) : (1.0f - spr * 0.78f));
            const float w = kTwoPi * std::clamp (fc, 20.0f, sr * 0.45f) / sr;
            const float al = std::sin (w) / (2.0f * std::max (q, 0.1f)), a0 = 1.0f + al;
            b0[c] = (1.0f - al) / a0;
            b1[c] = -2.0f * std::cos (w) / a0;
            a1[c] = b1[c];
            a2[c] = b0[c];
        }
    }

    inline float process (float x, int ch, int stages, float fb = 0.0f) noexcept
    {
        const float fbc = std::clamp (fb, -0.85f, 0.85f);
        float sIn = x + fbc * std::tanh (fbState[ch]);
        for (int s = 0; s < stages; ++s)
        {
            const float y = b0[ch] * sIn + z1[ch][s];
            z1[ch][s] = b1[ch] * sIn - a1[ch] * y + z2[ch][s];
            z2[ch][s] = sIn - a2[ch] * y;
            sIn = y;
        }
        fbState[ch] = sIn;
        return sIn;
    }

    void reset() noexcept
    {
        for (auto& c : z1) for (auto& v : c) v = 0.0f;
        for (auto& c : z2) for (auto& v : c) v = 0.0f;
        fbState[0] = fbState[1] = 0.0f;
    }
};

//==============================================================================
// GunSmith: four synth layers + User WAV foley + modal chamber resonator + sub punch.
struct GunParams
{
    float level = 0.6f;
    bool tOn = true, bOn = true, nOn = true, hOn = true;
    float crack = 0.7f, crackTone = 1500.0f, crackDecMs = 12.0f;                      // TRANSIENT
    float body = 0.8f, pitch = 110.0f, drop = 0.5f, bodyDecMs = 60.0f, metal = 0.3f;  // BODY
    float tail = 0.4f, tailTone = 500.0f, tailDecMs = 180.0f, tailRing = 0.3f;        // NOISE
    float high = 0.0f, highTune = 2500.0f, highSweep = 0.5f, highDecMs = 60.0f;       // HIGH
    // Upgrades
    float width = 0.0f, reso = 0.0f, resoFreq = 320.0f, sub = 0.0f, humanize = 0.0f;
    bool wavOn = false;
    float wavLvl = 0.7f, wavPitch = 0.0f;
};

struct GunVoice
{
    enum Layer { T = 1, B = 2, Nz = 4, H = 8, Wav = 16, All = 31 };

    float crackEnv = 0.0f, bodyEnv = 0.0f, tailEnv = 0.0f, highEnv = 0.0f, pitchEnv = 0.0f, subEnv = 0.0f, subPEnv = 0.0f;
    float bodyPhase = 0.0f, modPhase = 0.0f, highPhase = 0.0f, highPhase2 = 0.0f, subPhase = 0.0f, vel = 1.0f;
    float cC = 0.0f, cB = 0.0f, cN = 0.0f, cH = 0.0f, cP = 0.0f, cS = 0.0f, cSP = 0.0f;
    float rrPitchMul = 1.0f, rrToneMul = 1.0f, rrDecayMul = 1.0f;
    SVF crackFilt[2], tailFilt[2];
    std::array<std::array<float, 2048>, 2> chamberBuf {};
    std::array<float, 2> chamberLp {};
    int chamberW = 0;
    std::array<float, 2048> haasBuf {};
    int haasW = 0;
    double wavPos = 0.0;
    bool wavPlaying = false;
    uint32_t rrRng = 0x517CC1B7u;
    int counter = 0;

    std::vector<float> userWavL, userWavR;
    double userWavSr = 48000.0;
    juce::SpinLock wavLock;

    bool active() const noexcept
    {
        return crackEnv > 1.0e-4f || bodyEnv > 1.0e-4f || tailEnv > 1.0e-4f || highEnv > 1.0e-4f
            || subEnv > 1.0e-4f || wavPlaying;
    }

    bool loadUserWav (const juce::File& file)
    {
        if (! file.existsAsFile()) return false;
        juce::AudioFormatManager fm;
        fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (file));
        if (reader == nullptr || reader->lengthInSamples <= 0) return false;
        const int len = (int) juce::jmin<juce::int64> (reader->lengthInSamples, 48000 * 3);
        const int chs = juce::jmin (2, (int) reader->numChannels);
        juce::AudioBuffer<float> buf (chs, len);
        reader->read (&buf, 0, len, 0, true, true);
        float pk = 1.0e-5f;
        for (int c = 0; c < chs; ++c) pk = std::max (pk, buf.getMagnitude (c, 0, len));
        std::vector<float> l ((size_t) len), r ((size_t) len);
        const float* pl = buf.getReadPointer (0);
        const float* pr = chs > 1 ? buf.getReadPointer (1) : pl;
        for (int i = 0; i < len; ++i) { l[(size_t) i] = pl[i] / pk; r[(size_t) i] = pr[i] / pk; }
        const juce::SpinLock::ScopedLockType lock (wavLock);
        userWavL = std::move (l);
        userWavR = std::move (r);
        userWavSr = reader->sampleRate > 1000.0 ? reader->sampleRate : 48000.0;
        return true;
    }

    void copyUserWavFrom (const GunVoice& other)
    {
        const juce::SpinLock::ScopedLockType l1 (const_cast<juce::SpinLock&> (other.wavLock));
        const juce::SpinLock::ScopedLockType l2 (wavLock);
        userWavL = other.userWavL;
        userWavR = other.userWavR;
        userWavSr = other.userWavSr;
    }

    void trigger (float velocity, float humanize = 0.0f) noexcept
    {
        crackEnv = bodyEnv = tailEnv = highEnv = pitchEnv = subEnv = subPEnv = 1.0f;
        bodyPhase = modPhase = highPhase = highPhase2 = subPhase = 0.0f;
        vel = velocity;
        counter = 0;
        wavPos = 0.0;
        wavPlaying = ! userWavL.empty();
        if (humanize > 0.001f)
        {
            auto nextF = [&] { rrRng = rrRng * 1664525u + 1013904223u; return (float) (rrRng >> 8) * (2.0f / 16777216.0f) - 1.0f; };
            rrPitchMul = std::exp2 (nextF() * humanize * 1.4f / 12.0f);
            rrToneMul  = std::exp2 (nextF() * humanize * 0.5f);
            rrDecayMul = std::exp2 (nextF() * humanize * 0.35f);
        }
        else
        {
            rrPitchMul = rrToneMul = rrDecayMul = 1.0f;
        }
    }

    void reset() noexcept
    {
        crackEnv = bodyEnv = tailEnv = highEnv = pitchEnv = subEnv = subPEnv = 0.0f;
        wavPlaying = false;
        for (auto& f : crackFilt) f.reset();
        for (auto& f : tailFilt) f.reset();
        for (auto& c : chamberBuf) c.fill (0.0f);
        chamberLp = {};
        haasBuf.fill (0.0f);
        chamberW = haasW = 0;
    }

    // Stereo GunSmith evaluation with chamber resonator, sub punch, micro-width and User WAV layer.
    void tickStereo (const GunParams& g, float sr, float nzL, float nzR, float& outL, float& outR, int mask = All) noexcept
    {
        outL = outR = 0.0f;
        if (! active()) return;

        if ((counter++ & 7) == 0)
        {
            auto coef = [sr] (float ms) { return std::exp (-1.0f / (std::max (ms, 1.0f) * 0.001f * sr)); };
            cC = coef (g.crackDecMs * rrDecayMul);
            cB = coef (g.bodyDecMs * rrDecayMul);
            cN = coef (g.tailDecMs * rrDecayMul);
            cH = coef (g.highDecMs * rrDecayMul);
            cP = coef (8.0f + g.bodyDecMs * 0.25f);
            cS = coef (40.0f + g.bodyDecMs * 1.25f);
            cSP = coef (14.0f);
            for (int c = 0; c < 2; ++c)
            {
                crackFilt[c].set (g.crackTone * rrToneMul * (1.0f + 2.0f * crackEnv), 1.2f, sr);
                tailFilt[c].set (g.tailTone * rrToneMul * (1.0f + 0.5f * pitchEnv), 2.0f + 14.0f * g.tailRing, sr);
            }
        }
        crackEnv *= cC; bodyEnv *= cB; tailEnv *= cN; highEnv *= cH; pitchEnv *= cP; subEnv *= cS; subPEnv *= cSP;

        float sumL = 0.0f, sumR = 0.0f;
        const float wMix = std::clamp (g.width, 0.0f, 1.0f);
        const float n0 = nzL, n1 = nzL + wMix * (nzR - nzL);

        float lp, bp, hp;
        crackFilt[0].tick (n0, lp, bp, hp);
        const float cL = (hp * 0.5f + bp) * crackEnv * g.crack * 1.4f;
        crackFilt[1].tick (n1, lp, bp, hp);
        const float cR = (hp * 0.5f + bp) * crackEnv * g.crack * 1.4f;
        if ((mask & T) != 0 && g.tOn) { sumL += cL; sumR += cR; }

        const float f = g.pitch * rrPitchMul * (1.0f + g.drop * 10.0f * pitchEnv * pitchEnv);
        modPhase += f * 1.414f / sr;  modPhase -= std::floor (modPhase);
        bodyPhase += f / sr;          bodyPhase -= std::floor (bodyPhase);
        if ((mask & B) != 0 && g.bOn)
        {
            const float bSig = std::sin (kTwoPi * bodyPhase + g.metal * 4.0f * bodyEnv * std::sin (kTwoPi * modPhase)) * bodyEnv * g.body * 1.2f;
            sumL += bSig; sumR += bSig;
        }

        // Dedicated sub-impact punch layer (45-85 Hz pitch-drop sine)
        if ((mask & B) != 0 && g.sub > 0.001f)
        {
            const float sf = std::clamp (g.pitch * 0.55f, 40.0f, 85.0f) * (1.0f + 3.2f * subPEnv * subPEnv);
            subPhase += sf / sr; subPhase -= std::floor (subPhase);
            const float sSig = std::tanh (std::sin (kTwoPi * subPhase) * 1.5f) * subEnv * g.sub * 0.95f;
            sumL += sSig; sumR += sSig;
        }

        tailFilt[0].tick (n0, lp, bp, hp);
        const float tL = bp * tailEnv * g.tail * 1.5f;
        tailFilt[1].tick (n1, lp, bp, hp);
        const float tR = bp * tailEnv * g.tail * 1.5f;
        if ((mask & Nz) != 0 && g.nOn) { sumL += tL; sumR += tR; }

        // HIGH: a metallic zap that sweeps down from above its tuning
        const float hf = g.highTune * rrPitchMul * (1.0f + g.highSweep * 3.0f * highEnv * highEnv);
        highPhase += hf / sr;           highPhase -= std::floor (highPhase);
        highPhase2 += hf * 1.48f / sr;  highPhase2 -= std::floor (highPhase2);
        if ((mask & H) != 0 && g.hOn)
        {
            const float hL = (std::sin (kTwoPi * highPhase) + (highPhase2 < 0.5f ? 0.5f : -0.5f)) * highEnv * g.high * 0.6f;
            const float hR = (std::sin (kTwoPi * highPhase + 0.35f * wMix) + (highPhase2 < 0.5f ? 0.5f : -0.5f)) * highEnv * g.high * 0.6f;
            sumL += hL; sumR += hR;
        }

        // 5th Layer: User WAV transient/foley
        if ((mask & Wav) != 0 && g.wavOn && wavPlaying)
        {
            const juce::SpinLock::ScopedTryLockType lock (wavLock);
            if (lock.isLocked() && ! userWavL.empty())
            {
                const int i0 = (int) wavPos;
                if (i0 + 1 < (int) userWavL.size())
                {
                    const float fr = (float) (wavPos - (double) i0);
                    const float wl = userWavL[(size_t) i0] + fr * (userWavL[(size_t) (i0 + 1)] - userWavL[(size_t) i0]);
                    const float wr = userWavR[(size_t) i0] + fr * (userWavR[(size_t) (i0 + 1)] - userWavR[(size_t) i0]);
                    sumL += wl * g.wavLvl * 1.25f;
                    sumR += wr * g.wavLvl * 1.25f;
                    wavPos += (userWavSr / (double) sr) * (double) std::exp2 (g.wavPitch / 12.0f);
                }
                else
                {
                    wavPlaying = false;
                }
            }
        }

        // Metallic modal / comb chamber resonator
        if (g.reso > 0.001f)
        {
            const float fb = std::clamp (g.reso * 0.90f, 0.0f, 0.90f);
            const float dL = std::clamp (sr / std::max (50.0f, g.resoFreq * rrPitchMul), 4.0f, 2040.0f);
            const float dR = std::clamp (sr / std::max (50.0f, g.resoFreq * rrPitchMul * (1.0f + 0.045f * wMix)), 4.0f, 2040.0f);
            float* outP[2] { &sumL, &sumR };
            const float dArr[2] { dL, dR };
            for (int c = 0; c < 2; ++c)
            {
                const float rp = (float) chamberW - dArr[c];
                const int r0 = (int) std::floor (rp);
                const float fr = rp - (float) r0;
                const auto& cb = chamberBuf[(size_t) c];
                const float tap = cb[(size_t) (r0 & 2047)] + fr * (cb[(size_t) ((r0 + 1) & 2047)] - cb[(size_t) (r0 & 2047)]);
                chamberLp[(size_t) c] += 0.42f * (tap - chamberLp[(size_t) c]);
                const float y = *outP[c] + fb * std::tanh (chamberLp[(size_t) c]);
                chamberBuf[(size_t) c][(size_t) chamberW] = y;
                *outP[c] += g.reso * 0.65f * (y - *outP[c]);
            }
            chamberW = (chamberW + 1) & 2047;
        }

        // Micro-Haas stereo spread on top end (keeps sub/lows tight while widening crack/metal)
        haasBuf[(size_t) haasW] = sumR;
        if (wMix > 0.01f)
        {
            const int hd = std::clamp ((int) (wMix * 0.0085f * sr), 1, 1024);
            const float delayedR = haasBuf[(size_t) ((haasW - hd) & 2047)];
            sumR += wMix * 0.45f * (delayedR - sumR);
        }
        haasW = (haasW + 1) & 2047;

        outL = std::tanh (sumL * 1.8f) * g.level * vel;
        outR = std::tanh (sumR * 1.8f) * g.level * vel;
    }

    // Mono shim used by LayerWaveView previews and mono callers
    float tick (const GunParams& g, float sr, float noise, int mask = All) noexcept
    {
        float l = 0.0f, r = 0.0f;
        tickStereo (g, sr, noise, noise, l, r, mask);
        return 0.5f * (l + r);
    }

    static bool exportGunWav (const juce::File& file, const GunParams& g, double sr, const GunVoice* wavSource = nullptr)
    {
        const double safeSr = juce::jlimit (22050.0, 96000.0, sr);
        const double lenSec = juce::jlimit (0.35, 3.0, (double) std::max ({ g.crackDecMs, g.bodyDecMs, g.tailDecMs, g.highDecMs }) * 0.0045 + (g.reso > 0.1f ? 0.4 : 0.15));
        const int total = (int) std::round (lenSec * safeSr);
        GunVoice v;
        if (wavSource != nullptr) v.copyUserWavFrom (*wavSource);
        GunParams gp = g;
        gp.level = std::max (0.6f, g.level);
        v.trigger (1.0f, 0.0f);

        juce::AudioBuffer<float> out (2, total);
        uint32_t rng = 0x2468ACE1u;
        auto nextNz = [&] { rng = rng * 1664525u + 1013904223u; return (float) (rng >> 8) * (2.0f / 16777216.0f) - 1.0f; };
        for (int i = 0; i < total; ++i)
        {
            float l = 0.0f, r = 0.0f;
            v.tickStereo (gp, (float) safeSr, nextNz(), nextNz(), l, r);
            out.setSample (0, i, l);
            out.setSample (1, i, r);
        }
        const float pk = out.getMagnitude (0, total);
        if (pk > 1.0e-5f) out.applyGain (0.944f / pk);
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
        return writer->writeFromAudioSampleBuffer (out, 0, total);
    }
};

//==============================================================================
// Drums: synthesized kick, snare, hat, clap, perc and 808. All five controls run 0..1.
constexpr int kNumDrums = 6;
struct DrumParams
{
    float punch = 0.5f, decay = 0.5f, pitch = 0.5f, tone = 0.5f, level = 0.8f;
    float pan = 0.0f, drive = 0.0f;
    bool toFx = false, choke = false;
};

struct DrumVoice
{
    enum Type { Kick = 0, Snare, Hat, Clap, Perc, Sub808 };
    int type = Kick, counter = 0;
    float env = 0.0f, penv = 0.0f, phase = 0.0f, phase2 = 0.0f, cE = 0.0f, cP = 0.0f;
    float velGain = 1.0f, glideMidi = 0.0f;
    std::array<float, 6> hatPhases {};
    std::array<float, 64> wireDelay {};
    int wireW = 0;
    float chokeEnv = 1.0f;
    SVF filt, clickFilt;

    void trigger (float vel01 = 1.0f, bool isChokeRetrig = false) noexcept
    {
        velGain = std::clamp (vel01, 0.05f, 1.2f);
        if (isChokeRetrig && env > 0.05f)
        {
            // smooth anti-click retrigger for 808 / choked hats
            penv = 1.0f;
            env = std::max (env, 0.85f);
            chokeEnv = 1.0f;
        }
        else
        {
            env = penv = chokeEnv = 1.0f;
            phase = phase2 = 0.0f;
            hatPhases.fill (0.0f);
        }
        counter = 0;
    }

    void chokeStop() noexcept { chokeEnv *= 0.85f; if (chokeEnv < 0.01f) env = 0.0f; }

    void reset() noexcept
    {
        env = penv = 0.0f; chokeEnv = 1.0f;
        filt.reset(); clickFilt.reset();
        wireDelay.fill (0.0f); wireW = 0;
    }

    float tick (const DrumParams& d, float sr, float noise) noexcept
    {
        if (env < 1.0e-4f) return 0.0f;
        const bool update = (counter++ & 15) == 0;
        float lp, bp, hp, out = 0.0f;

        if (type == Kick)
        {
            if (update)
            {
                cE = std::exp (-1.0f / ((0.07f + d.decay * 0.52f) * sr));
                cP = std::exp (-1.0f / ((0.010f + 0.028f * d.decay) * sr));
                clickFilt.set (2400.0f + d.punch * 3600.0f, 1.4f, sr);
            }
            env *= cE; penv *= cP;
            const float f = (36.0f + d.pitch * 60.0f) * (1.0f + d.punch * 7.2f * penv * penv);
            phase += f / sr; phase -= std::floor (phase);
            const float body = std::tanh (std::sin (kTwoPi * phase) * (1.0f + d.tone * 5.0f)) / (1.0f + d.tone * 0.55f);
            clickFilt.tick (noise, lp, bp, hp);
            const float p8 = penv * penv * penv * penv;
            const float click = (bp * 0.8f + std::sin (kTwoPi * phase * 4.2f) * 0.5f) * p8 * p8 * d.punch * 0.85f;
            out = (body + click) * env;
        }
        else if (type == Snare)
        {
            if (update)
            {
                cE = std::exp (-1.0f / ((0.05f + d.decay * 0.32f) * sr));
                cP = std::exp (-1.0f / (0.018f * sr));
                filt.set (1200.0f + d.tone * 5200.0f, 0.85f, sr);
            }
            env *= cE; penv *= cP;
            const float f = (150.0f + d.pitch * 160.0f) * (1.0f + 0.65f * penv);
            phase += f / sr;          phase -= std::floor (phase);
            phase2 += f * 1.58f / sr; phase2 -= std::floor (phase2);
            const float shell = (std::sin (kTwoPi * phase) + 0.38f * std::sin (kTwoPi * phase2)) * (0.55f + 0.5f * penv);
            // Multi-tap snare wires
            wireDelay[(size_t) wireW] = noise;
            const float wires = 0.55f * noise + 0.35f * wireDelay[(size_t) ((wireW - 11) & 63)] - 0.25f * wireDelay[(size_t) ((wireW - 29) & 63)];
            wireW = (wireW + 1) & 63;
            filt.tick (wires, lp, bp, hp);
            out = (shell + (bp + hp * 0.55f) * (0.5f + d.punch * 0.9f)) * env * 0.78f;
        }
        else if (type == Hat)
        {
            if (update)
            {
                cE = std::exp (-1.0f / ((0.012f + d.decay * d.decay * 0.34f) * sr));
                cP = std::exp (-1.0f / (0.004f * sr));
                filt.set (4500.0f + d.pitch * 7000.0f, 0.95f, sr);
            }
            env *= cE; penv *= cP;
            // 6-oscillator 808/909 metallic square cluster
            static constexpr float ratios[6] { 1.0f, 1.447f, 1.617f, 1.926f, 2.503f, 2.664f };
            const float baseF = 290.0f + d.pitch * 380.0f;
            float metal = 0.0f;
            for (int k = 0; k < 6; ++k)
            {
                hatPhases[(size_t) k] += (baseF * ratios[k]) / sr;
                if (hatPhases[(size_t) k] >= 1.0f) hatPhases[(size_t) k] -= 1.0f;
                metal += (hatPhases[(size_t) k] < 0.5f ? 1.0f : -1.0f);
            }
            metal *= (1.0f / 6.0f);
            filt.tick (noise * 0.72f + metal * (0.25f + d.tone * 0.75f), lp, bp, hp);
            out = hp * (1.0f + d.punch * 1.5f * penv) * env * 0.72f;
        }
        else if (type == Clap)
        {
            if (update)
            {
                cE = std::exp (-1.0f / ((0.06f + d.decay * 0.45f) * sr));
                filt.set (800.0f + d.pitch * 2200.0f, 1.3f, sr);
            }
            env *= cE;
            const float t = (float) counter / sr, spacing = 0.007f + 0.006f * (1.0f - d.punch);
            float burst = 0.0f;
            for (int k = 0; k < 4; ++k)
            {
                const float dt = t - (float) k * spacing;
                if (dt >= 0.0f) burst += std::exp (-dt / 0.0030f) * (k == 3 ? 1.15f : 0.85f);
            }
            filt.tick (noise, lp, bp, hp);
            out = (bp * 1.5f + hp * d.tone * 0.8f) * (burst * (0.45f + d.punch * 0.65f) + env * 0.55f) * 0.76f;
        }
        else if (type == Perc)
        {
            if (update) { cE = std::exp (-1.0f / ((0.05f + d.decay * 0.5f) * sr)); cP = std::exp (-1.0f / (0.03f * sr)); }
            env *= cE; penv *= cP;
            const float f = (70.0f + d.pitch * 330.0f) * (1.0f + d.punch * 1.25f * penv);
            phase += f / sr;           phase -= std::floor (phase);
            phase2 += f * 1.59f / sr;  phase2 -= std::floor (phase2);
            const float body = std::sin (kTwoPi * phase) + d.tone * 0.55f * std::sin (kTwoPi * phase2) * (0.4f + 0.6f * penv);
            out = (body + noise * penv * penv * penv * d.punch * 0.4f) * env * 0.82f;
        }
        else // Sub808
        {
            if (update) { cE = std::exp (-1.0f / ((0.25f + d.decay * 2.2f) * sr)); cP = std::exp (-1.0f / (0.045f * sr)); }
            env *= cE; penv *= cP;
            const float f = (30.0f + d.pitch * 45.0f) * (1.0f + d.punch * 1.5f * penv * penv);
            phase += f / sr; phase -= std::floor (phase);
            const float drv = 1.0f + d.tone * 6.0f;
            out = std::tanh (std::sin (kTwoPi * phase) * drv) / std::tanh (drv) * env * 0.9f;
        }

        if (d.drive > 0.01f)
        {
            const float dg = 1.0f + d.drive * 4.5f;
            out = std::tanh (out * dg) / std::tanh (dg);
        }
        return out * d.level * velGain;
    }
};

// Custom 6x16 drum sequencer grid with per-step velocity, ratchet (1..4) and probability (0..100).
struct DrumSeqGrid
{
    struct Step
    {
        uint8_t vel = 0;     // 0 = off, 1..127 = active velocity
        uint8_t ratchet = 1; // 1, 2, 3, 4
        uint8_t prob = 100;  // 0..100%
    };
    std::array<std::array<Step, 16>, kNumDrums> steps {};

    DrumSeqGrid() = default;

    void loadDefault() noexcept
    {
        for (int d = 0; d < kNumDrums; ++d)
            loadFromPresetPattern (d, 0);
    }

    void loadFromPresetPattern (int drum, int patIdx) noexcept;

    juce::String toString() const
    {
        juce::String s;
        for (int d = 0; d < kNumDrums; ++d)
        {
            if (d > 0) s << "|";
            for (int i = 0; i < 16; ++i)
            {
                if (i > 0) s << ",";
                const auto& st = steps[(size_t) d][(size_t) i];
                s << (int) st.vel << ":" << (int) st.ratchet << ":" << (int) st.prob;
            }
        }
        return s;
    }

    bool fromString (const juce::String& str)
    {
        if (str.isEmpty()) return false;
        const auto rows = juce::StringArray::fromTokens (str, "|", "");
        if (rows.size() != kNumDrums) return false;
        for (int d = 0; d < kNumDrums; ++d)
        {
            const auto cols = juce::StringArray::fromTokens (rows[d], ",", "");
            if (cols.size() != 16) return false;
            for (int i = 0; i < 16; ++i)
            {
                const auto parts = juce::StringArray::fromTokens (cols[i], ":", "");
                if (parts.size() < 3) return false;
                steps[(size_t) d][(size_t) i] = {
                    (uint8_t) juce::jlimit (0, 127, parts[0].getIntValue()),
                    (uint8_t) juce::jlimit (1, 4, parts[1].getIntValue()),
                    (uint8_t) juce::jlimit (0, 100, parts[2].getIntValue())
                };
            }
        }
        return true;
    }
};

// Zero-latency Drum Bus glue compressor + parallel punch + auto-duck output
struct DrumBusGlue
{
    float env = 0.0f, pFast = 0.0f, pSlow = 0.0f;

    void reset() noexcept { env = pFast = pSlow = 0.0f; }

    inline void processStereo (float& l, float& r, float glue, float punch, float sr) noexcept
    {
        const float pk = std::max (std::abs (l), std::abs (r));
        const float att = std::exp (-1.0f / (0.004f * sr));
        const float rel = std::exp (-1.0f / (0.075f * sr));
        env = pk + (pk > env ? att : rel) * (env - pk);

        if (glue > 0.001f)
        {
            const float thresh = 0.35f;
            float gain = 1.0f;
            if (env > thresh)
            {
                const float over = env / thresh;
                const float comp = std::pow (over, -(0.65f * glue));
                gain = comp;
            }
            const float makeup = 1.0f + 0.55f * glue;
            l *= gain * makeup;
            r *= gain * makeup;
        }
        if (punch > 0.001f)
        {
            const float fa = std::exp (-1.0f / (0.0005f * sr)), fr = std::exp (-1.0f / (0.025f * sr));
            const float sa = std::exp (-1.0f / (0.018f * sr));
            pFast = pk + (pk > pFast ? fa : fr) * (pFast - pk);
            pSlow = pk + (pk > pSlow ? sa : fr) * (pSlow - pk);
            const float boost = std::min (2.4f, 1.0f + punch * 3.5f * std::max (0.0f, pFast - pSlow) / (pSlow + 1.0e-3f));
            l *= boost;
            r *= boost;
        }
    }
};

// 16-step drum patterns (1/16 notes), 16 per drum
constexpr std::array<const char*, 16> kKickPatterns {
    "1000000000000000", "1000000000100000", "1001000000100000", "1000001000100100",
    "1000100010001000", "1010000000100010", "1000000100100000", "1001001000101000",
    // V4 expansions (09..16): Riddim Stomp, Tearout Double, DnB 2-Step, Trap Bounce, Neuro Break, Halftime Heavy, Industrial 4x4, Glitch Sync
    "1000000010000000", "1100001000100010", "1000000000100100", "1001000100000100",
    "1000001001000010", "1000000000001001", "1000100010001010", "1010010010100010",
};
constexpr std::array<const char*, 16> kSnarePatterns {
    "0000000010000000", "0000000010000010", "0000100000001000", "0000000010010000",
    "0000000010000101", "0010000010000010", "0000100001001000", "0000000011000000",
    "0000100000001000", "0000000010100010", "0000100000101001", "0000000010001010",
    "0000100100101000", "0000000010000001", "0010001010100010", "0001000010110010",
};
constexpr std::array<const char*, 16> kHatPatterns {
    "1010101010101010", "1111111111111111", "0010001000100010", "1011101110111011",
    "1010101110101011", "0010101000101011", "1000100010001000", "1110111011101110",
    "1111101111111011", "1011111010111111", "1110101111101010", "1010111110101111",
    "1101110111011111", "1001100110101110", "1111001111110011", "1111110111111101",
};

constexpr std::array<const char*, 16> kClapPatterns {
    "0000000010000000", "0000100000001000", "0000000010000010", "0000000010001000",
    "0000100010001000", "0000000010000001", "0001000010000000", "0000000011000000",
    "0000100000001010", "0000000010000100", "0000100000001001", "0000000010100000",
    "0000100001001000", "0000000010010010", "0010000010100000", "0000010010001010",
};
constexpr std::array<const char*, 16> kPercPatterns {
    "0010000000100000", "0000001000000010", "0010001000100010", "0000000100000100",
    "0001000000010000", "0010010000100100", "0000000000001010", "1001001000000000",
    "0100010001000100", "0010001001001010", "0001001000100100", "0100100001001001",
    "0010100100101001", "0101000001010010", "1010010100100101", "0011001001001100",
};
constexpr std::array<const char*, 16> kSubPatterns {
    "1000000000000000", "1000000000100000", "1000000100100000", "1000000000001000",
    "1000001000000010", "1000000010000000", "1001000000100100", "1000000000000100",
    "1000000010000000", "1100001000000010", "1000000000100100", "1001000100100000",
    "1000001001000010", "1000000000001010", "1000100010001000", "1010000100100010",
};

inline bool drumStep (int drum, int pattern, int step) noexcept
{
    static const std::array<const char*, 16>* sets[] { &kKickPatterns, &kSnarePatterns, &kHatPatterns,
                                                       &kClapPatterns, &kPercPatterns, &kSubPatterns };
    const auto& set = *sets[std::clamp (drum, 0, kNumDrums - 1)];
    return set[(size_t) std::clamp (pattern, 0, 15)][step & 15] == '1';
}

inline void DrumSeqGrid::loadFromPresetPattern (int drum, int patIdx) noexcept
{
    const int d = std::clamp (drum, 0, kNumDrums - 1);
    for (int i = 0; i < 16; ++i)
    {
        const bool on = drumStep (d, patIdx, i);
        steps[(size_t) d][(size_t) i] = { (uint8_t) (on ? (i % 4 == 0 ? 120 : 95) : 0), 1, 100 };
    }
}

} // namespace rip
