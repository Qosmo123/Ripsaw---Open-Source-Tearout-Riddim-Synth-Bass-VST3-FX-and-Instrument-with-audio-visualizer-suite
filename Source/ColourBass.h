#pragma once
#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <vector>
#include "DSP.h"

namespace rip
{
//==============================================================================
// Music theory & harmony tables for the COLOUR (Colour Bass / Harmonic Resonator) page
//==============================================================================
inline const juce::StringArray& colourKeyNames()
{
    static const juce::StringArray names { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return names;
}

inline const juce::StringArray& colourChordNames()
{
    static const juce::StringArray names {
        "Min 9", "Maj 9", "Min 7", "Maj 7", "Add 9", "Sus 2", "Sus 4",
        "Power 5", "Min 11", "Maj7#11", "Dim 7", "Min Scale", "Maj Scale", "Penta Min"
    };
    return names;
}

inline const juce::StringArray& colourChordShortNames()
{
    static const juce::StringArray names {
        "m9", "maj9", "m7", "maj7", "add9", "sus2", "sus4",
        "5", "m11", "M7#11", "dim7", "min", "maj", "p5"
    };
    return names;
}

inline const juce::StringArray& colourProgNames()
{
    static const juce::StringArray names {
        "Custom",
        "i - VI - III - VII",
        "vi - IV - I - V",
        "i - iv - VI - V",
        "IV - V - vi - iii",
        "i - VII - VI - VII",
        "i - III - VII - VI",
        "i - ii\xc2\xb0 - V - i"
    };
    return names;
}

inline const juce::StringArray& colourHarmModeNames()
{
    static const juce::StringArray names { "Chord", "Progression", "Custom Keys", "MIDI" };
    return names;
}

inline const juce::StringArray& colourRouteNames()
{
    static const juce::StringArray names { "Pre-OTT", "Post-FX" };
    return names;
}

inline const juce::StringArray& colourModalModeNames()
{
    static const juce::StringArray names {
        "Modal Bells", "Glass Chords", "Metallic Combs", "Pluck Strings", "Crystal Choir"
    };
    return names;
}

inline const juce::StringArray& colourPrismModeNames()
{
    static const juce::StringArray names {
        "Static", "Strum", "Arp Up", "Arp Down", "Ping-Pong", "Sparkle"
    };
    return names;
}

inline const juce::StringArray& colourProgBarNames()
{
    static const juce::StringArray names { "1/2 Bar", "1 Bar", "2 Bars", "4 Bars" };
    return names;
}

inline const juce::StringArray& colourStyleNames()
{
    static const juce::StringArray names {
        "Future Riddim", "Glass Tearout", "Crystal Choir", "Prism Arp", "Hyperpop Sheen", "Dark Modal"
    };
    return names;
}

constexpr double kColourProgBeats[4] { 2.0, 4.0, 8.0, 16.0 };

// 12-bit pitch-class mask (bit 0 = C .. bit 11 = B) for any root + chord/scale quality
inline int colourChordMask (int root, int chordIdx) noexcept
{
    static constexpr int kIntervals[14][8] {
        {  0,  3,  7, 10, 14, -1, -1, -1 }, // Min 9
        {  0,  4,  7, 11, 14, -1, -1, -1 }, // Maj 9
        {  0,  3,  7, 10, -1, -1, -1, -1 }, // Min 7
        {  0,  4,  7, 11, -1, -1, -1, -1 }, // Maj 7
        {  0,  4,  7, 14, -1, -1, -1, -1 }, // Add 9
        {  0,  2,  7, -1, -1, -1, -1, -1 }, // Sus 2
        {  0,  5,  7, -1, -1, -1, -1, -1 }, // Sus 4
        {  0,  7, -1, -1, -1, -1, -1, -1 }, // Power 5
        {  0,  3,  7, 10, 14, 17, -1, -1 }, // Min 11
        {  0,  4,  7, 11, 14, 18, -1, -1 }, // Maj7#11
        {  0,  3,  6,  9, -1, -1, -1, -1 }, // Dim 7
        {  0,  2,  3,  5,  7,  8, 10, -1 }, // Min Scale
        {  0,  2,  4,  5,  7,  9, 11, -1 }, // Maj Scale
        {  0,  3,  5,  7, 10, -1, -1, -1 }, // Penta Min
    };
    const int r = ((root % 12) + 12) % 12;
    const int q = juce::jlimit (0, 13, chordIdx);
    int mask = 0;
    for (int iv : kIntervals[q])
    {
        if (iv < 0) break;
        mask |= (1 << ((r + iv) % 12));
    }
    return mask;
}

inline void colourProgStep (int progPreset, int key, int step, int& rootOut, int& qualOut) noexcept
{
    static constexpr int kProgOff[7][4] {
        { 0,  8,  3, 10 }, // i - VI - III - VII
        { 9,  5,  0,  7 }, // vi - IV - I - V
        { 0,  5,  8,  7 }, // i - iv - VI - V
        { 5,  7,  9,  4 }, // IV - V - vi - iii
        { 0, 10,  8, 10 }, // i - VII - VI - VII
        { 0,  3, 10,  8 }, // i - III - VII - VI
        { 0,  2,  7,  0 }, // i - ii° - V - i
    };
    static constexpr int kProgQual[7][4] {
        { 0,  1,  1,  4 },
        { 0,  1,  1,  4 },
        { 0,  2,  1,  6 },
        { 1,  4,  0,  2 },
        { 0,  4,  1,  5 },
        { 0,  1,  4,  1 },
        { 2, 10,  6,  0 },
    };
    const int p = juce::jlimit (0, 6, progPreset - 1);
    const int s = juce::jlimit (0, 3, step);
    rootOut = (((key + kProgOff[p][s]) % 12) + 12) % 12;
    qualOut = kProgQual[p][s];
}

//==============================================================================
struct ColourParams
{
    // Master / Routing / Harmony
    bool on = false, midiHold = true;
    int route = 0, harmMode = 0, key = 5, chord = 0, progPreset = 1, progBars = 1;
    float mix = 0.72f, blend = 0.35f, subHz = 110.0f;
    int customMask = 0x01A9; // F Min9: C(0), D#(3), F(5), G(7), G#(8)
    int pRoot[4] { 5, 1, 8, 3 };
    int pQual[4] { 0, 1, 1, 4 };

    // Spectral Quantizer
    float specSnap = 0.78f, specTilt = 0.20f, specDecay = 0.38f, specShimmer = 0.25f, specPreserve = 0.65f;

    // Modal / Comb Bank
    int modalMode = 0;
    float modalReso = 0.62f, modalInharm = 0.12f, modalDamp = 0.30f, modalExcite = 0.65f;

    // Voicing & Stereo
    int octave = 0, span = 2;
    float stereo = 0.65f, glideMs = 25.0f, density = 0.75f;

    // Prism Motion
    int prismMode = 0, prismRate = 4;
    float prismDepth = 0.55f, prismGate = 0.65f, prismPhase = 0.0f;

    // Post-Colour Shaper
    float shGlue = 0.35f, shWash = 0.25f, shChorus = 0.30f, shAir = 0.20f, shOutDb = 0.0f;
};

//==============================================================================
// Hybrid Colour Bass Engine:
//   - Spectral Chord Quantizer (2048-pt / 75% overlap STFT, Pitchmap-style)
//   - Zero-Latency Modal / Comb Bank (5 resonant models)
//   - Sub-Safe Crossover + Post-Colour Shaper (Glue, Shimmer Wash, Chorus, Air)
//==============================================================================
class ColourEngine
{
public:
    static constexpr int order = 11, N = 1 << order, hop = N / 4, bins = N / 2 + 1;
    static constexpr int kMaxPartials = 24, uiBins = 96, kDelaySize = 8192, kCombSize = 4096;

    static bool usesSpectral (const ColourParams& s) noexcept { return s.on && s.blend < 0.995f; }

    // UI telemetry (audio thread writes, editor reads)
    std::array<std::atomic<float>, uiBins> uiInSpec {}, uiOutSpec {}, uiMask {};
    std::atomic<int> uiActiveNoteMask { 0 }, uiMidiNoteMask { 0 }, uiProgStep { 0 };
    std::atomic<float> uiResEnergy { 0.0f };

    ColourEngine()
    {
        for (int i = 0; i < N; ++i)
            window[(size_t) i] = 0.5f - 0.5f * std::cos (kTwoPi * (float) i / (float) N);
    }

    void prepare (double sampleRate, int maxBlock)
    {
        sr = juce::jmax (8000.0, sampleRate);
        const size_t alloc = (size_t) juce::jmax (maxBlock, 8192);
        for (int c = 0; c < 2; ++c)
        {
            subBuf[c].assign (alloc, 0.0f);
            hiBuf[c].assign (alloc, 0.0f);
            specBuf[c].assign (alloc, 0.0f);
            modalBuf[c].assign (alloc, 0.0f);
            washBuf[c].assign (alloc, 0.0f);
            subDelay[c].assign (kDelaySize, 0.0f);
            modalDelay[c].assign (kDelaySize, 0.0f);
            dryHiDelay[c].assign (kDelaySize, 0.0f);
            stftIn[c].assign (N, 0.0f);
            stftOut[c].assign (N, 0.0f);
            specHold[c].assign (bins, 0.0f);
            for (auto& cb : combState[c]) cb.assign (kCombSize, 0.0f);
        }

        juce::dsp::ProcessSpec spec { sr, (juce::uint32) juce::jmax (64, maxBlock), 2 };
        subSplit.prepare (spec);
        subSplit.setCutoffFrequency (110.0f);

        glueLowLP.prepare (spec);  glueLowLP.setType (juce::dsp::LinkwitzRileyFilterType::lowpass);   glueLowLP.setCutoffFrequency (1600.0f);
        glueHighHP.prepare (spec); glueHighHP.setType (juce::dsp::LinkwitzRileyFilterType::highpass); glueHighHP.setCutoffFrequency (1600.0f);

        shWashVerb.setSampleRate (sr);
        const int chSize = juce::nextPowerOfTwo ((int) (sr * 0.05) + 16);
        shChorusMask = chSize - 1;
        for (auto& b : shChorusBuf) b.assign ((size_t) chSize, 0.0f);

        reset();
    }

    void reset()
    {
        for (int c = 0; c < 2; ++c)
        {
            std::fill (stftIn[c].begin(), stftIn[c].end(), 0.0f);
            std::fill (stftOut[c].begin(), stftOut[c].end(), 0.0f);
            std::fill (specHold[c].begin(), specHold[c].end(), 0.0f);
            std::fill (subDelay[c].begin(), subDelay[c].end(), 0.0f);
            std::fill (modalDelay[c].begin(), modalDelay[c].end(), 0.0f);
            std::fill (dryHiDelay[c].begin(), dryHiDelay[c].end(), 0.0f);
            std::fill (shChorusBuf[c].begin(), shChorusBuf[c].end(), 0.0f);
            for (auto& sv : modes[c]) sv.reset();
            for (auto& cb : combState[c]) std::fill (cb.begin(), cb.end(), 0.0f);
            combDamp[c].fill (0.0f);
            shAirShelf[c].reset();
            glueEnv[c][0] = glueEnv[c][1] = 0.0f;
            excFast[c] = excSlow[c] = 0.0f;
        }
        stftPos = hopCount = 0;
        frameCount = 0;
        subWrite = modalWrite = dryHiWrite = shChorusWrite = 0;
        shChorusPhase = 0.0;
        shWashVerb.reset();
        subSplit.reset();
        glueLowLP.reset();
        glueHighHP.reset();
        curHz.fill (0.0f);
        targetHz.fill (0.0f);
        partialGain.fill (0.0f);
        partialPanL.fill (0.707f);
        partialPanR.fill (0.707f);
        partialHarm.fill (1);
        numPartials = 0;
        combWrite = 0;
        heldNotes.fill (false);
        sustainDown = false;
        numLatched = 0;
        midiGateEnv = 1.0f;
        prevHeldCount = 0;
    }

    // Call from processChunk BEFORE midi.clear() so live chords & sustain pedal are captured
    void handleMidi (const juce::MidiBuffer& midi) noexcept
    {
        for (const auto meta : midi)
        {
            const auto msg = meta.getMessage();
            if (msg.isNoteOn())
            {
                const int n = juce::jlimit (0, 127, msg.getNoteNumber());
                int heldCount = 0;
                for (bool h : heldNotes) if (h) ++heldCount;
                if (heldCount == 0)
                    numLatched = 0; // fresh chord on first note after release
                heldNotes[(size_t) n] = true;

                // Append to latched chord if not already present
                bool found = false;
                for (int i = 0; i < numLatched; ++i)
                    if (latchedNotes[(size_t) i] == n) { found = true; break; }
                if (! found && numLatched < 12)
                    latchedNotes[(size_t) numLatched++] = n;
            }
            else if (msg.isNoteOff())
            {
                const int n = juce::jlimit (0, 127, msg.getNoteNumber());
                heldNotes[(size_t) n] = false;
            }
            else if (msg.isController() && msg.getControllerNumber() == 64)
            {
                sustainDown = msg.getControllerValue() >= 64;
            }
            else if (msg.isAllNotesOff() || msg.isAllSoundOff())
            {
                heldNotes.fill (false);
                sustainDown = false;
            }
        }
    }

    void process (float* const* ch, int numCh, int n, const ColourParams& s,
                  double ppq0, double ppqPerSample, double bpm)
    {
        if (! s.on || n <= 0 || numCh <= 0 || subDelay[0].empty()) return;
        const int nSafe = juce::jmin (n, (int) subBuf[0].size());
        if (nSafe <= 0) return;
        const float fsr = (float) sr;
        const bool useSpec = usesSpectral (s);
        const bool useModal = s.blend > 0.005f;

        // ---- 1. Resolve Harmony (Pitch classes / exact MIDI notes) & Prism Motion
        updateHarmonyAndPrism (s, ppq0, bpm, nSafe, fsr);

        // ---- 2. Sub-Safe Crossover: split clean mono-safe lows from highs
        subSplit.setCutoffFrequency (juce::jlimit (20.0f, 400.0f, s.subHz));
        for (int i = 0; i < nSafe; ++i)
        {
            for (int c = 0; c < numCh; ++c)
            {
                float lo, hi;
                subSplit.processSample (c, ch[c][i], lo, hi);
                subBuf[c][(size_t) i] = lo;
                hiBuf[c][(size_t) i]  = hi;
                specBuf[c][(size_t) i]  = hi;
                modalBuf[c][(size_t) i] = 0.0f;
            }
        }

        // ---- 3A. Branch A: Spectral Chord Quantizer (2048-pt STFT)
        if (useSpec)
            processSpectral (numCh, nSafe, s);

        // ---- 3B. Branch B: Zero-Latency Modal / Comb Bank
        if (useModal)
            processModal (numCh, nSafe, s, fsr);

        // ---- 4. Phase-align Sub-Safe lows and Modal when Spectral STFT is active
        const float wModal = s.blend;
        const float wSpec  = 1.0f - wModal;
        for (int i = 0; i < nSafe; ++i)
        {
            for (int c = 0; c < numCh; ++c)
            {
                float subOut = subBuf[c][(size_t) i];
                float modOut = modalBuf[c][(size_t) i];
                if (useSpec)
                {
                    subDelay[c][(size_t) subWrite] = subOut;
                    subOut = subDelay[c][(size_t) ((subWrite - N) & (kDelaySize - 1))];

                    if (useModal)
                    {
                        modalDelay[c][(size_t) modalWrite] = modOut;
                        modOut = modalDelay[c][(size_t) ((modalWrite - N) & (kDelaySize - 1))];
                    }
                }
                subBuf[c][(size_t) i] = subOut;
                washBuf[c][(size_t) i] = (useSpec ? specBuf[c][(size_t) i] * wSpec : 0.0f)
                                       + (useModal ? modOut * wModal : 0.0f);
            }
            if (useSpec)
            {
                subWrite   = (subWrite + 1) & (kDelaySize - 1);
                modalWrite = (modalWrite + 1) & (kDelaySize - 1);
            }
        }

        // ---- 5. Branch C: Post-Colour Shaper (Glue, Shimmer Wash, Chorus, Air, Output Trim)
        processShaper (numCh, nSafe, s, fsr);

        // ---- 6. Recombine Sub-Safe lows + wet Colour, blend with phase-aligned dry highs
        const float wetMix = juce::jlimit (0.0f, 1.0f, s.mix) * midiGateEnv;
        float resAcc = 0.0f;
        for (int i = 0; i < nSafe; ++i)
        {
            for (int c = 0; c < numCh; ++c)
            {
                float hiDryAligned = hiBuf[c][(size_t) i];
                if (useSpec)
                {
                    dryHiDelay[c][(size_t) dryHiWrite] = hiBuf[c][(size_t) i];
                    hiDryAligned = dryHiDelay[c][(size_t) ((dryHiWrite - N) & (kDelaySize - 1))];
                }
                const float wetColour = washBuf[c][(size_t) i];
                const float outHi = hiDryAligned + wetMix * (wetColour - hiDryAligned);
                ch[c][i] = subBuf[c][(size_t) i] + outHi;
                resAcc += std::abs (wetColour);
            }
            if (useSpec) dryHiWrite = (dryHiWrite + 1) & (kDelaySize - 1);
        }
        const float e = resAcc / (float) (nSafe * numCh);
        uiResEnergy.store (juce::jlimit (0.0f, 1.0f, e * 3.0f));
        juce::ignoreUnused (ppqPerSample);
    }

private:
    void updateHarmonyAndPrism (const ColourParams& s, double ppq0, double bpm, int n, float fsr) noexcept
    {
        // Active pitch classes & MIDI gate state
        int noteMask = 0;
        int exactNotes[12] {};
        int numExact = 0;
        int midiMask = 0;

        int heldCount = 0;
        for (int k = 0; k < 128; ++k)
            if (heldNotes[(size_t) k]) { ++heldCount; midiMask |= (1 << (k % 12)); }
        for (int i = 0; i < numLatched; ++i)
            midiMask |= (1 << (latchedNotes[(size_t) i] % 12));
        uiMidiNoteMask.store (midiMask);

        const bool midiActive = heldCount > 0 || sustainDown;
        float gateTarget = 1.0f;

        if (s.harmMode == 0) // Chord
        {
            noteMask = colourChordMask (s.key, s.chord);
        }
        else if (s.harmMode == 1) // Progression
        {
            const double stepBeats = kColourProgBeats[juce::jlimit (0, 3, s.progBars)];
            const int step = (int) (((long long) std::floor (ppq0 / stepBeats) % 4 + 4) % 4);
            uiProgStep.store (step);
            int r = s.key, q = s.chord;
            if (s.progPreset > 0) colourProgStep (s.progPreset, s.key, step, r, q);
            else { r = s.pRoot[step]; q = s.pQual[step]; }
            noteMask = colourChordMask (r, q);
        }
        else if (s.harmMode == 2) // Custom Keys
        {
            noteMask = s.customMask & 0x0FFF;
            if (noteMask == 0) noteMask = colourChordMask (s.key, 0);
        }
        else // MIDI exact polyphonic voicing
        {
            if (s.midiHold)
            {
                for (int i = 0; i < numLatched && numExact < 12; ++i)
                {
                    exactNotes[numExact++] = latchedNotes[(size_t) i];
                    noteMask |= (1 << (latchedNotes[(size_t) i] % 12));
                }
                if (numExact == 0)
                {
                    noteMask = colourChordMask (s.key, s.chord);
                    gateTarget = 0.0f;
                }
            }
            else
            {
                if (heldCount > 0)
                {
                    for (int k = 0; k < 128 && numExact < 12; ++k)
                        if (heldNotes[(size_t) k])
                        {
                            exactNotes[numExact++] = k;
                            noteMask |= (1 << (k % 12));
                        }
                }
                else if (sustainDown)
                {
                    for (int i = 0; i < numLatched && numExact < 12; ++i)
                    {
                        exactNotes[numExact++] = latchedNotes[(size_t) i];
                        noteMask |= (1 << (latchedNotes[(size_t) i] % 12));
                    }
                }
                if (numExact == 0)
                {
                    // Fade wet colour down cleanly while bass dry passes through
                    gateTarget = 0.0f;
                    // Keep last target pitches alive during fade tail
                    for (int i = 0; i < numLatched && numExact < 12; ++i)
                    {
                        exactNotes[numExact++] = latchedNotes[(size_t) i];
                        noteMask |= (1 << (latchedNotes[(size_t) i] % 12));
                    }
                }
            }
        }

        const float gateCoef = 1.0f - std::exp (-(float) n / ((gateTarget > midiGateEnv ? 0.008f : 0.085f) * fsr));
        midiGateEnv += gateCoef * (gateTarget - midiGateEnv);
        uiActiveNoteMask.store (noteMask);
        activePitchMask = noteMask;
        exactMidiMode = (s.harmMode == 3 && numExact > 0);

        // Expand into up to kMaxPartials sorted frequencies
        std::array<float, kMaxPartials> desiredHz {};
        std::array<int, kMaxPartials> desiredHarm {};
        int count = 0;

        if (exactMidiMode)
        {
            std::sort (exactNotes, exactNotes + numExact);
            const int maxPerNote = juce::jlimit (1, 4, 1 + s.span);
            for (int h = 1; h <= maxPerNote && count < kMaxPartials; ++h)
            {
                if (h > 1 && s.density < 0.35f) break;
                for (int i = 0; i < numExact && count < kMaxPartials; ++i)
                {
                    const float hz = 440.0f * std::exp2 ((float) (exactNotes[i] + s.octave * 12 - 69) / 12.0f) * (float) h;
                    if (hz >= 55.0f && hz <= fsr * 0.43f)
                    {
                        desiredHz[(size_t) count] = hz;
                        desiredHarm[(size_t) count] = h;
                        ++count;
                    }
                }
            }
        }
        else if (noteMask != 0)
        {
            const int baseOctMidi = 48 + juce::jlimit (-2, 2, s.octave) * 12; // C3 +/- 2 oct
            const int spanOct = juce::jlimit (1, 4, s.span);
            // Collect chord tones across the span
            int rawMidi[48] {};
            int rawCount = 0;
            for (int o = 0; o < spanOct; ++o)
            {
                for (int pc = 0; pc < 12; ++pc)
                {
                    if (((noteMask >> pc) & 1) == 0) continue;
                    const int m = baseOctMidi + o * 12 + pc;
                    if (m >= 24 && m <= 116 && rawCount < 48)
                        rawMidi[rawCount++] = m;
                }
            }
            // Density controls thinning of upper/middle duplicates while keeping root/chord shape
            const int maxKeep = juce::jlimit (2, kMaxPartials, (int) std::round (2.0f + s.density * (float) (kMaxPartials - 2)));
            for (int i = 0; i < rawCount && count < maxKeep; ++i)
            {
                const float hz = 440.0f * std::exp2 ((float) (rawMidi[i] - 69) / 12.0f);
                if (hz >= 55.0f && hz <= fsr * 0.43f)
                {
                    desiredHz[(size_t) count] = hz;
                    desiredHarm[(size_t) count] = 1 + (i / juce::jmax (1, rawCount / spanOct));
                    ++count;
                }
            }
        }

        numPartials = count;
        const float glideCoef = s.glideMs <= 0.5f ? 1.0f : 1.0f - std::exp (-(float) n / (s.glideMs * 0.001f * fsr));

        // Prism Motion clock
        const double rateBeats = kLfoRateBeats[(size_t) juce::jlimit (0, (int) kLfoRateBeats.size() - 1, s.prismRate)];
        const double cyc = ppq0 / rateBeats + (double) s.prismPhase;
        const float phase = (float) (cyc - std::floor (cyc));

        for (int p = 0; p < numPartials; ++p)
        {
            targetHz[(size_t) p] = desiredHz[(size_t) p];
            partialHarm[(size_t) p] = desiredHarm[(size_t) p];
            if (curHz[(size_t) p] <= 1.0f) curHz[(size_t) p] = targetHz[(size_t) p];
            else curHz[(size_t) p] += glideCoef * (targetHz[(size_t) p] - curHz[(size_t) p]);

            // Stereo spread: alternate odd/even notes L/R
            const float side = (p & 1) ? 1.0f : -1.0f;
            const float pan = 0.5f + 0.46f * s.stereo * side;
            partialPanL[(size_t) p] = std::sqrt (1.0f - pan);
            partialPanR[(size_t) p] = std::sqrt (pan);

            // Prism Motion gain envelope per partial
            float pg = 1.0f;
            if (s.prismMode > 0 && s.prismDepth > 0.001f && numPartials > 1)
            {
                const float normIdx = (float) p / (float) (numPartials - 1);
                float focus = 1.0f;
                const float width = 0.14f + 0.45f * (1.0f - s.prismGate);
                if (s.prismMode == 1) // Strum
                {
                    const float trig = normIdx * 0.65f;
                    focus = phase >= trig ? std::exp (-(phase - trig) / juce::jmax (0.08f, s.prismGate * 0.8f)) : 0.12f;
                }
                else if (s.prismMode == 2) // Arp Up
                {
                    const float d = std::abs (phase - normIdx);
                    const float wrapD = juce::jmin (d, 1.0f - d);
                    focus = std::exp (-(wrapD * wrapD) / (width * width));
                }
                else if (s.prismMode == 3) // Arp Down
                {
                    const float rev = 1.0f - normIdx;
                    const float d = std::abs (phase - rev);
                    const float wrapD = juce::jmin (d, 1.0f - d);
                    focus = std::exp (-(wrapD * wrapD) / (width * width));
                }
                else if (s.prismMode == 4) // Ping-Pong
                {
                    const float tri = 1.0f - 2.0f * std::abs (phase - 0.5f);
                    const float d = std::abs (tri - normIdx);
                    focus = std::exp (-(d * d) / (width * width));
                }
                else // Sparkle
                {
                    const uint32_t h = (uint32_t) (p * 2654435761u + (uint32_t) std::floor (cyc * 4.0) * 374761393u);
                    const float r = (float) (h & 255u) / 255.0f;
                    focus = r > (1.0f - 0.55f * s.prismGate) ? 1.25f : 0.18f;
                }
                pg = 1.0f + s.prismDepth * (focus - 1.0f);
            }
            partialGain[(size_t) p] = juce::jmax (0.04f, pg);
        }
        juce::ignoreUnused (bpm, midiActive);
    }

    //==========================================================================
    // Branch A: Pitchmap-style Spectral Chord Quantizer
    void processSpectral (int numCh, int n, const ColourParams& s) noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            for (int c = 0; c < numCh; ++c)
            {
                stftIn[c][(size_t) stftPos] = specBuf[c][(size_t) i];
                specBuf[c][(size_t) i] = stftOut[c][(size_t) stftPos];
                stftOut[c][(size_t) stftPos] = 0.0f;
            }
            stftPos = (stftPos + 1) & (N - 1);
            if (++hopCount >= hop)
            {
                hopCount = 0;
                spectralFrame (numCh, s);
            }
        }
    }

    void spectralFrame (int numCh, const ColourParams& s) noexcept
    {
        const float fsr = (float) sr;
        const float binHz = fsr / (float) N;
        const float hopSec = (float) hop / fsr;
        const float decCoef = s.specDecay <= 0.005f ? 1.0f : 1.0f - std::exp (-hopSec / (0.012f + s.specDecay * s.specDecay * 1.6f));
        const float attCoef = 1.0f - std::exp (-hopSec / 0.004f);

        // Compute chord-locked harmonic mask per bin (shared across channels except stereo partial pan)
        const float sigmaSemi = 0.72f - 0.50f * juce::jlimit (0.0f, 1.0f, s.specSnap); // 0.72 st wide -> 0.22 st tight
        const float invTwoSig2 = 0.5f / (sigmaSemi * sigmaSemi);
        const float floorGain = 1.0f - 0.96f * s.specSnap; // out-of-key attenuation
        const float tiltSlope = (s.specTilt - 0.15f) * 1.1f;

        maskL[0] = maskR[0] = 0.0f;
        nearestBin[0] = 0;
        for (int k = 1; k < bins; ++k)
        {
            const float f = (float) k * binHz;
            if (f < juce::jmax (35.0f, s.subHz * 0.75f) || numPartials == 0)
            {
                maskL[(size_t) k] = maskR[(size_t) k] = 0.0f;
                nearestBin[(size_t) k] = k;
                continue;
            }

            float bestDist = 999.0f;
            float bestHz = f;
            int bestIdx = 0;

            if (exactMidiMode)
            {
                for (int p = 0; p < numPartials; ++p)
                {
                    const float pf = curHz[(size_t) p];
                    const float dist = std::abs (12.0f * std::log2 (f / pf));
                    if (dist < bestDist) { bestDist = dist; bestHz = pf; bestIdx = p; }
                }
            }
            else
            {
                // Match against active pitch classes across octaves above the lowest partial
                const float fMidi = 69.0f + 12.0f * std::log2 (f / 440.0f);
                const float pcFloat = std::fmod (fMidi + 120.0f, 12.0f);
                for (int p = 0; p < numPartials; ++p)
                {
                    const float pMidi = 69.0f + 12.0f * std::log2 (curHz[(size_t) p] / 440.0f);
                    const float pPc = std::fmod (pMidi + 120.0f, 12.0f);
                    float d = std::abs (pcFloat - pPc);
                    if (d > 6.0f) d = 12.0f - d;
                    if (d < bestDist)
                    {
                        bestDist = d;
                        const float signedShift = (pcFloat - pPc);
                        float wrapped = signedShift;
                        if (wrapped > 6.0f) wrapped -= 12.0f;
                        if (wrapped < -6.0f) wrapped += 12.0f;
                        bestHz = f * std::exp2 (-wrapped / 12.0f);
                        bestIdx = p;
                    }
                }
            }

            const float halfBinSemi = 6.0f * std::log2 ((f + 0.5f * binHz) / juce::jmax (20.0f, f - 0.5f * binHz));
            const float effDist = juce::jmax (0.0f, bestDist - 0.55f * halfBinSemi);
            const float peak = std::exp (-effDist * effDist * invTwoSig2);
            const float tilt = std::exp2 (tiltSlope * std::log2 (f / 1000.0f) * 0.5f);
            const float pg = partialGain[(size_t) bestIdx];
            const float baseG = (floorGain + (1.0f - floorGain) * peak * 1.45f) * pg * tilt;
            const float pL = 0.707f + s.stereo * (partialPanL[(size_t) bestIdx] - 0.707f);
            const float pR = 0.707f + s.stereo * (partialPanR[(size_t) bestIdx] - 0.707f);

            maskL[(size_t) k] = baseG * (1.414f * pL);
            maskR[(size_t) k] = baseG * (1.414f * pR);
            nearestBin[(size_t) k] = juce::jlimit (1, bins - 1, (int) std::round (bestHz / binHz));
        }

        for (int c = 0; c < numCh; ++c)
        {
            for (int j = 0; j < N; ++j)
                work[(size_t) j] = stftIn[c][(size_t) ((stftPos + j) & (N - 1))] * window[(size_t) j];
            std::fill (work.begin() + N, work.end(), 0.0f);
            fft.performRealOnlyForwardTransform (work.data());

            // Magnitudes + input broadband spectral envelope (for Formant/Growl Preserve)
            prefix[0] = 0.0f;
            float inEnergy = 0.0f;
            for (int k = 0; k < bins; ++k)
            {
                const float r = work[(size_t) (2 * k)];
                const float q = work[(size_t) (2 * k + 1)];
                re[(size_t) k] = r;
                im[(size_t) k] = q;
                const float m = std::sqrt (r * r + q * q);
                mag[(size_t) k] = m;
                inEnergy += m * m;
                prefix[(size_t) k + 1] = prefix[(size_t) k] + m;
            }

            if (c == 0)
                updateUiSpectrum (uiInSpec, mag.data(), fsr);

            // Pitchmap-style energy transfer: pull off-key bin energy onto nearest in-chord bin
            snapMag.fill (0.0f);
            const float transfer = s.specSnap * 0.85f;
            for (int k = 1; k < bins; ++k)
            {
                const int dst = nearestBin[(size_t) k];
                const float m = mag[(size_t) k];
                snapMag[(size_t) k] += m * (1.0f - transfer);
                snapMag[(size_t) dst] += m * transfer;
            }

            // Formant/Envelope Preserve + Shimmer + Sustain
            const auto& msk = (c == 0) ? maskL : maskR;
            float outEnergy = 0.0f;
            for (int k = 1; k < bins; ++k)
            {
                const int half = juce::jmax (4, k / 6);
                const int lo = juce::jmax (1, k - half), hi = juce::jmin (bins - 1, k + half);
                const float env = (prefix[(size_t) hi + 1] - prefix[(size_t) lo]) / (float) (hi - lo + 1);
                const float targetM = (snapMag[(size_t) k] * (1.0f - s.specPreserve * 0.45f) + env * (s.specPreserve * 0.55f)) * msk[(size_t) k];
                auto& held = specHold[c][(size_t) k];
                held += (targetM > held ? attCoef : decCoef) * (targetM - held);
                outMag[(size_t) k] = held;
            }

            // Octave Shimmer: feed 1 octave below up into upper harmonics
            if (s.specShimmer > 0.001f)
            {
                for (int k = bins - 1; k >= 4; --k)
                    outMag[(size_t) k] += s.specShimmer * 0.55f * outMag[(size_t) (k / 2)];
            }

            for (int k = 1; k < bins; ++k)
                outEnergy += outMag[(size_t) k] * outMag[(size_t) k];

            // Loudness-matched makeup so snapping tight doesn't drop level
            const float norm = outEnergy > 1.0e-12f
                ? juce::jlimit (0.4f, 2.8f, std::sqrt ((inEnergy + 1.0e-12f) / outEnergy))
                : 1.0f;

            re[0] = im[0] = 0.0f;
            for (int k = 1; k < bins; ++k)
            {
                const float finalM = outMag[(size_t) k] * norm;
                const float sc = finalM / (mag[(size_t) k] + 1.0e-12f);
                // Synthesized/transferred chord bins advance phase coherently across OLA hops
                if (mag[(size_t) k] < finalM * 0.1f)
                {
                    const float th = kTwoPi * (float) ((frameCount * (juce::uint64) k * (juce::uint64) hop) % (juce::uint64) N) / (float) N
                                   + (float) k * 0.731f;
                    re[(size_t) k] = finalM * std::cos (th);
                    im[(size_t) k] = finalM * std::sin (th);
                }
                else
                {
                    re[(size_t) k] *= sc;
                    im[(size_t) k] *= sc;
                }
                mag[(size_t) k] = finalM;
            }

            if (c == 0)
            {
                updateUiSpectrum (uiOutSpec, mag.data(), fsr);
                for (int pt = 0; pt < uiBins; ++pt)
                {
                    const float f = 40.0f * std::pow (16000.0f / 40.0f, (float) pt / (float) (uiBins - 1));
                    const int k = juce::jlimit (1, bins - 1, (int) std::round (f / binHz));
                    uiMask[(size_t) pt].store (juce::jlimit (0.0f, 1.0f, maskL[(size_t) k] * 0.5f));
                }
            }

            for (int k = 0; k < bins; ++k)
            {
                work[(size_t) (2 * k)]     = re[(size_t) k];
                work[(size_t) (2 * k + 1)] = im[(size_t) k];
            }
            for (int k = 1; k < N / 2; ++k)
            {
                work[(size_t) (2 * (N - k))]     = re[(size_t) k];
                work[(size_t) (2 * (N - k) + 1)] = -im[(size_t) k];
            }
            fft.performRealOnlyInverseTransform (work.data());
            for (int j = 0; j < N; ++j)
                stftOut[c][(size_t) ((stftPos + j) & (N - 1))] += work[(size_t) j] * window[(size_t) j] * (1.0f / 1.5f);
        }
        ++frameCount;
    }

    //==========================================================================
    // Branch B: Zero-Latency Parallel Modal / Comb Resonator Bank
    void processModal (int numCh, int n, const ColourParams& s, float fsr) noexcept
    {
        if (numPartials == 0) return;
        const float qBase = 12.0f + s.modalReso * s.modalReso * 110.0f;
        const float dampLp = 0.04f + (1.0f - s.modalDamp) * 0.88f;
        const float fFastR = std::exp (-1.0f / (0.006f * fsr));
        const float fSlowA = std::exp (-1.0f / (0.030f * fsr));
        const float fSlowR = std::exp (-1.0f / (0.120f * fsr));
        const float invNorm = 1.8f / std::sqrt ((float) numPartials);
        const bool combMode = (s.modalMode == 2 || s.modalMode == 3);

        // Update SVF resonator coefficients once per slice (32 samples max)
        if (! combMode)
        {
            for (int p = 0; p < numPartials; ++p)
            {
                float f = curHz[(size_t) p];
                if (s.modalMode == 0) // Modal Bells: slight bell stretch
                {
                    const float h = (float) partialHarm[(size_t) p];
                    f *= std::sqrt (1.0f + s.modalInharm * 0.08f * h * h);
                }
                else if (s.modalMode == 4) // Crystal Choir: gentle alternating detune
                {
                    f *= 1.0f + ((p & 1) ? 1.0f : -1.0f) * s.modalInharm * 0.018f;
                }
                else // Glass Chords
                {
                    f *= 1.0f + ((p & 1) ? 0.5f : -0.5f) * s.modalInharm * 0.008f;
                }
                const float dampScale = 1.0f / (1.0f + s.modalDamp * (f / 3200.0f));
                const float q = juce::jlimit (4.0f, 160.0f, qBase * dampScale);
                const float fc = juce::jlimit (45.0f, fsr * 0.44f, f);
                for (int c = 0; c < numCh; ++c)
                    modes[c][(size_t) p].set (fc, q, fsr);
            }
        }

        for (int i = 0; i < n; ++i)
        {
            for (int c = 0; c < numCh; ++c)
            {
                const float x = hiBuf[c][(size_t) i];
                const float ax = std::abs (x);
                excFast[c] = ax + (ax > excFast[c] ? 0.0f : fFastR) * (excFast[c] - ax);
                excSlow[c] = ax + (ax > excSlow[c] ? fSlowA : fSlowR) * (excSlow[c] - ax);
                const float trans = juce::jmax (0.0f, excFast[c] - excSlow[c]);
                const float drv = x * (0.45f + 0.55f * (1.0f - s.modalExcite)) + (x >= 0.0f ? 1.0f : -1.0f) * trans * (s.modalExcite * 3.2f);

                float sum = 0.0f;
                if (! combMode)
                {
                    for (int p = 0; p < numPartials; ++p)
                    {
                        float lp, bp, hp;
                        modes[c][(size_t) p].tick (drv, lp, bp, hp);
                        const float pan = (c == 0) ? partialPanL[(size_t) p] : partialPanR[(size_t) p];
                        const float tilt = 1.0f + (s.specTilt - 0.1f) * (((float) p / (float) numPartials) - 0.3f);
                        sum += bp * (modes[c][(size_t) p].k * 0.35f + 0.85f) * partialGain[(size_t) p] * pan * tilt;
                    }
                }
                else
                {
                    const float fb = (s.modalMode == 2 ? 0.72f : 0.65f) + 0.29f * s.modalReso;
                    const float excit = s.modalMode == 3 ? (drv * 0.6f + trans * 2.5f * (x >= 0.0f ? 1.0f : -1.0f)) : drv;
                    for (int p = 0; p < numPartials; ++p)
                    {
                        const float f = curHz[(size_t) p] * (1.0f + ((p & 1) ? 1.0f : -1.0f) * s.modalInharm * 0.02f);
                        const float d = juce::jlimit (2.0f, (float) (kCombSize - 4), fsr / juce::jmax (45.0f, f));
                        const float rp = (float) combWrite - d;
                        const int r0 = (int) std::floor (rp);
                        const float fr = rp - (float) r0;
                        auto& buf = combState[c][(size_t) p];
                        const float a = buf[(size_t) (r0 & (kCombSize - 1))];
                        const float b = buf[(size_t) ((r0 + 1) & (kCombSize - 1))];
                        const float del = a + fr * (b - a);
                        combDamp[c][(size_t) p] += dampLp * (del - combDamp[c][(size_t) p]);
                        const float y = excit * 0.22f + fb * std::tanh (combDamp[c][(size_t) p]);
                        buf[(size_t) combWrite] = y;
                        const float pan = (c == 0) ? partialPanL[(size_t) p] : partialPanR[(size_t) p];
                        sum += y * partialGain[(size_t) p] * pan;
                    }
                }
                modalBuf[c][(size_t) i] = std::tanh (sum * invNorm * 0.85f);
            }
            if (combMode) combWrite = (combWrite + 1) & (kCombSize - 1);
        }

        // If Pure Modal (no STFT running), also refresh UI spectrum snapshot from active modes
        if (! usesSpectral (s) && numPartials > 0)
        {
            const float level = juce::jlimit (0.0f, 1.0f, excSlow[0] * 3.5f);
            for (int pt = 0; pt < uiBins; ++pt)
            {
                const float f = 40.0f * std::pow (16000.0f / 40.0f, (float) pt / (float) (uiBins - 1));
                float m = 0.0f;
                for (int p = 0; p < numPartials; ++p)
                {
                    const float d = 12.0f * std::log2 (f / juce::jmax (40.0f, curHz[(size_t) p]));
                    m = juce::jmax (m, std::exp (-d * d * 2.2f) * partialGain[(size_t) p]);
                }
                uiMask[(size_t) pt].store (m * 0.85f);
                uiOutSpec[(size_t) pt].store (m * (0.25f + 0.75f * level));
                uiInSpec[(size_t) pt].store (level * 0.35f * std::exp (-std::abs (std::log2 (f / 260.0f)) * 0.6f));
            }
        }
    }

    //==========================================================================
    // Branch C: Post-Colour Shaper (Glue OTT, Shimmer Wash, Chorus, Air, Output Trim)
    void processShaper (int numCh, int n, const ColourParams& s, float fsr) noexcept
    {
        // 1. Colour-only 2-band Glue (up/down compression)
        if (s.shGlue > 0.005f)
        {
            const float att = std::exp (-1.0f / (0.004f * fsr));
            const float rel = std::exp (-1.0f / (0.085f * fsr));
            for (int i = 0; i < n; ++i)
            {
                for (int c = 0; c < numCh; ++c)
                {
                    const float x = washBuf[c][(size_t) i];
                    const float lo = glueLowLP.processSample (c, x);
                    const float hi = glueHighHP.processSample (c, x);
                    float bands[2] { lo, hi };
                    float out = 0.0f;
                    for (int b = 0; b < 2; ++b)
                    {
                        auto& env = glueEnv[c][b];
                        const float lvl = std::abs (bands[b]);
                        env = lvl + (lvl > env ? att : rel) * (env - lvl);
                        const float db = 20.0f * std::log10 (env + 1.0e-7f);
                        float gDb = 0.0f;
                        if (db > -20.0f) gDb += (-20.0f - db) * 0.75f;
                        if (db < -36.0f && db > -72.0f)
                            gDb += juce::jmin (18.0f, (-36.0f - db) * 0.65f) * juce::jlimit (0.0f, 1.0f, (db + 72.0f) / 14.0f);
                        out += bands[b] * juce::Decibels::decibelsToGain ((gDb + 3.0f) * s.shGlue);
                    }
                    washBuf[c][(size_t) i] = x + s.shGlue * (out - x);
                }
            }
        }

        // 2. Sparkle Chorus (4-voice stereo detuned)
        if (s.shChorus > 0.005f && shChorusMask > 0)
        {
            const double inc = 0.45 / sr;
            for (int i = 0; i < n; ++i)
            {
                shChorusPhase += inc;
                if (shChorusPhase >= 1.0) shChorusPhase -= 1.0;
                for (int c = 0; c < numCh; ++c) shChorusBuf[(size_t) c][(size_t) shChorusWrite] = washBuf[c][(size_t) i];
                float wL = 0.0f, wR = 0.0f;
                for (int v = 0; v < 4; ++v)
                {
                    const float ph = (float) shChorusPhase + (float) v * 0.25f;
                    const float d = (0.009f + 0.005f * s.shChorus * std::sin (kTwoPi * ph) + 0.0018f * (float) v) * fsr;
                    const float rp = (float) shChorusWrite - d;
                    const int r0 = (int) std::floor (rp);
                    const float fr = rp - (float) r0;
                    const int src = numCh > 1 ? (v & 1) : 0;
                    const auto& buf = shChorusBuf[(size_t) src];
                    const float val = buf[(size_t) (r0 & shChorusMask)] + fr * (buf[(size_t) ((r0 + 1) & shChorusMask)] - buf[(size_t) (r0 & shChorusMask)]);
                    if ((v & 1) == 0) wL += val; else wR += val;
                }
                washBuf[0][(size_t) i] += s.shChorus * (wL * 0.5f - washBuf[0][(size_t) i] * 0.25f);
                if (numCh > 1) washBuf[1][(size_t) i] += s.shChorus * (wR * 0.5f - washBuf[1][(size_t) i] * 0.25f);
                shChorusWrite = (shChorusWrite + 1) & shChorusMask;
            }
        }

        // 3. Shimmer Wash reverb (wet colour only)
        if (s.shWash > 0.005f)
        {
            juce::Reverb::Parameters rp;
            rp.roomSize = 0.72f + 0.24f * s.shWash;
            rp.damping = 0.28f;
            rp.wetLevel = 0.42f * s.shWash;
            rp.dryLevel = 1.0f;
            rp.width = 1.0f;
            rp.freezeMode = 0.0f;
            shWashVerb.setParameters (rp);
            if (numCh > 1) shWashVerb.processStereo (washBuf[0].data(), washBuf[1].data(), n);
            else           shWashVerb.processMono (washBuf[0].data(), n);
        }

        // 4. Air Exciter + Output Trim + Soft Safety Headroom
        const float airDb = s.shAir * 9.0f;
        const float trim = juce::Decibels::decibelsToGain (s.shOutDb);
        for (int c = 0; c < numCh; ++c) shAirShelf[c].setHighShelf (4500.0f, airDb, fsr);

        for (int i = 0; i < n; ++i)
        {
            for (int c = 0; c < numCh; ++c)
            {
                float y = washBuf[c][(size_t) i];
                if (s.shAir > 0.005f) y = shAirShelf[c].process (y, c);
                washBuf[c][(size_t) i] = std::tanh (y * trim * 0.75f) * 1.33f;
            }
        }
    }

    void updateUiSpectrum (std::array<std::atomic<float>, uiBins>& dst, const float* m, float fsr) noexcept
    {
        for (int pt = 0; pt < uiBins; ++pt)
        {
            const float f = 40.0f * std::pow (16000.0f / 40.0f, (float) pt / (float) (uiBins - 1));
            const int k = juce::jlimit (1, bins - 1, (int) (f * (float) N / fsr));
            const float amp = m[k] / ((float) N * 0.25f);
            const float db = 20.0f * std::log10 (amp + 1.0e-7f) + 3.0f * std::log2 (f / 1000.0f);
            dst[(size_t) pt].store (juce::jlimit (0.0f, 1.0f, (db + 64.0f) / 64.0f));
        }
    }

    float fastRand() noexcept
    {
        rngState = rngState * 1664525u + 1013904223u;
        return (float) (rngState >> 8) * (1.0f / 16777216.0f);
    }

    double sr = 48000.0;
    juce::uint32 rngState = 0x51A7C0DEu;

    // Sub-safe crossover & alignment
    juce::dsp::LinkwitzRileyFilter<float> subSplit;
    std::array<std::vector<float>, 2> subBuf, hiBuf, specBuf, modalBuf, washBuf;
    std::array<std::vector<float>, 2> subDelay, modalDelay, dryHiDelay;
    int subWrite = 0, modalWrite = 0, dryHiWrite = 0;

    // STFT Quantizer
    juce::dsp::FFT fft { order };
    int stftPos = 0, hopCount = 0;
    juce::uint64 frameCount = 0;
    std::array<float, N> window {};
    std::array<std::vector<float>, 2> stftIn, stftOut;
    std::array<float, 2 * N> work {};
    std::array<float, bins> re {}, im {}, mag {}, snapMag {}, outMag {}, maskL {}, maskR {};
    std::array<int, bins> nearestBin {};
    std::array<float, bins + 1> prefix {};
    std::array<std::vector<float>, 2> specHold;

    // Modal / Comb Bank
    std::array<std::array<SVF, kMaxPartials>, 2> modes {};
    std::array<std::array<std::vector<float>, kMaxPartials>, 2> combState;
    std::array<std::array<float, kMaxPartials>, 2> combDamp {};
    int combWrite = 0;
    std::array<float, 2> excFast {}, excSlow {};

    // Harmony / Glide / Prism
    int activePitchMask = 0, numPartials = 0;
    bool exactMidiMode = false;
    std::array<float, kMaxPartials> curHz {}, targetHz {}, partialGain {}, partialPanL {}, partialPanR {};
    std::array<int, kMaxPartials> partialHarm {};

    // MIDI latch / gate
    std::array<bool, 128> heldNotes {};
    std::array<int, 12> latchedNotes {};
    int numLatched = 0, prevHeldCount = 0;
    bool sustainDown = false;
    float midiGateEnv = 1.0f;

    // Post-Colour Shaper
    juce::dsp::LinkwitzRileyFilter<float> glueLowLP, glueHighHP;
    std::array<std::array<float, 2>, 2> glueEnv {};
    std::array<std::vector<float>, 2> shChorusBuf;
    int shChorusWrite = 0, shChorusMask = 0;
    double shChorusPhase = 0.0;
    juce::Reverb shWashVerb;
    std::array<Biquad, 2> shAirShelf;
};
} // namespace rip
