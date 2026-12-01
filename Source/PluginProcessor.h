#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "DSP.h"
#include "Spectral.h"
#include "Voices.h"
#include "ModDefs.h"
#include "Rack.h"
#include "LoopFx.h"
#include "DropStudio.h"
#include "BassSynth.h"
#include "DrawEnv.h"
#include "ColourBass.h"
#include "PerfSystem.h"

class RipsawAudioProcessor : public juce::AudioProcessor, private juce::AsyncUpdater
{
public:
    RipsawAudioProcessor();
    ~RipsawAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; } // MIDI notes can fire the GunSmith
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.5; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override { return getProgramNameConst (index); }
    const juce::String getProgramNameConst (int index) const;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // One-press patch generators (call from the message thread)
    enum ForgeStyle { Riddim = 0, Tearout, Wonky, Gunshot, Colour };
    void forge (int style);
    void mutate (float amount);
    bool loadFreakyFile (const juce::File&);          // FREAKY: use a WAV's harmonics as the filter shape
    juce::String getFreakyFileName() const { return juce::File (apvts.state.getProperty ("freakyWav").toString()).getFileName(); }
    rip::SpectralEngine spectral;                     // public so the editor can read its display data
    rip::GunParams getGunParams() const;             // also used by the editor's waveform previews
    rip::DrumParams getDrumParams (int drum) const;
    rip::DropStudioParams getDropStudioParams() const;
    rip::SynthParams getSynthParams() const;
    rip::ColourParams getColourParams() const;
    bool loadSynthFile (const juce::File&, int slot); // 0 OSC A, 1 OSC B, 2 Noise WAV
    juce::String getSynthFileName (int slot) const;
    void forgeSynth (int style);                      // 0 Riddim, 1 Tearout, 2 Neuro, 3 Reese, 4 Chord, 5 Pluck
    void rollSynthSection (int sec);                  // 0 OSC A, 1 OSC B, 2 Sub/Noise, 3 Filters, 4 Envs
    void forgeColour (int style);                     // 0 Future Riddim, 1 Glass Tearout, 2 Crystal Choir, 3 Prism Arp, 4 Hyperpop Sheen, 5 Dark Modal
    void rollColourSection (int sec);                 // 0 Harmony, 1 Spectral, 2 Modal, 3 Voicing, 4 Prism, 5 Shaper
    void applyColourProgPreset (int presetIdx);
    void rollGunLayer (int layer);                   // 0 transient, 1 body, 2 noise, 3 high
    void rollDrum (int drum);                        // 0 kick, 1 snare, 2 hats
    void buildGun();
    void forgeDropStudio (int style);                // 0 Festival, 1 Tearout, 2 Riddim, 3 Cinema, 4 Shepard, 5 Fakeout
    void rollDropLayer (int layer);                  // 0 Tone, 1 Noise, 2 Roll, 3 Fx, 4 Impact
    bool exportDropStudioWav (const juce::File& file, int exportMode);
    bool exportDropStudioStems (const juce::File& folder, const juce::String& baseName);
    bool loadGunWav (const juce::File&);
    void copyGunWavTo (rip::GunVoice& dst) const { dst.copyUserWavFrom (gunVoice); }
    juce::String getGunWavName() const { return juce::File (apvts.state.getProperty ("gunWav").toString()).getFileName(); }
    bool exportGunWav (const juce::File&);
    bool loadDropTagWav (const juce::File&);
    juce::String getDropTagWavName() const { return juce::File (apvts.state.getProperty ("dsTagWav").toString()).getFileName(); }
    bool loadDropSoundWav (const juce::File&);
    bool captureLiveAudioToDrop();
    bool bounceCurrentPatchToDrop();
    void captureDropPatchSlot (int which, const juce::String& customLabel = {});
    bool loadFactoryToDropSlot (int which, int programIdx);
    bool loadUserToDropSlot (int which, const juce::File& file);
    juce::String getDropSlotLabel (int which) const { return dropPatchSnap[(size_t) juce::jlimit (0, 1, which)].label; }
    void applyDropMorphAmount (float amount01);
    void triggerAutoCreateDrop();
    rip::CustomLfoCurve getCustomLfo() const { const juce::SpinLock::ScopedLockType sl (customStateLock); return customLfo; }
    void setCustomLfo (const rip::CustomLfoCurve& c);
    // Draw page: index 0..7 = the drawable envelopes, kNumDrawEnvs = the keytrack curve
    rip::DrawCurve getDrawCurve (int idx) const;
    void setDrawCurve (int idx, const rip::DrawCurve& c);
    void resetDrawCurves();
    std::array<std::atomic<float>, rip::kNumDrawEnvs> uiDrawPos {};
    std::atomic<float> uiKeyCurveX { 60.0f / 127.0f };
    std::atomic<int> uiDrawHits { 0 };

    // One-shot export: the plugin's output from the last MIDI note-on, ready to drag into the DAW
    struct OneShot { juce::AudioBuffer<float> audio; int note = -1; double sampleRate = 44100.0; };
    bool getLastOneShot (OneShot& out) const;        // false when nothing has been captured yet
    std::atomic<int> uiOneShotVersion { 0 };
    static juce::String noteName (int midiNote);

    // DNA: mutate the synth (engine, oscillators, filters, envelopes) and the drawn curves around the current sound
    void dnaMutate (float amount);
    rip::CustomGateGrid getCustomGate() const { const juce::SpinLock::ScopedLockType sl (customStateLock); return customGate; }
    void setCustomGate (const rip::CustomGateGrid& g);
    rip::DrumSeqGrid getDrumSeq() const { const juce::SpinLock::ScopedLockType sl (customStateLock); return drumSeq; }
    void setDrumSeq (const rip::DrumSeqGrid& s);
    void loadDrumSeqPreset (int drum, int patIdx);
    std::atomic<int> uiDrumStep { -1 };
    int getCurrentDrumStep() const noexcept { return uiDrumStep.load(); }

    // Presets: factory categories, user preset files and A/B compare
    juce::String getProgramCategory (int index) const;
    static juce::StringArray programCategoryOrder();
    static juce::File userPresetFolder();
    bool saveUserPreset (const juce::File&);
    bool loadUserPreset (const juce::File&);
    juce::String getUserPresetName() const { return userPresetName; }
    juce::String getCurrentPresetKey() const;
    juce::String getCurrentPresetDisplayName() const;
    std::vector<rip::PresetEntry> buildPresetCatalog() const;
    rip::BrowserStore browserStore;

    // A/B compare, Dual Preset Morphing, Global Locks, Custom Macros & 64-step Undo/Redo
    void abSelect (int slot);
    void abCopyToOther();
    int getAbSlot() const { return abSlot; }

    void captureMorphSlot (int kind, int slot, const juce::String& customLabel = {});
    bool loadFactoryPresetToMorphSlot (int kind, int slot, int programIdx);
    bool loadUserPresetToMorphSlot (int kind, int slot, const juce::File& file);
    void applyMorphFromParams();
    void commitMorph();
    void randomizeMorphCorners (const std::vector<rip::PresetEntry>& pool);
    rip::PresetMorphEngine& getMorphEngine() noexcept { return morphEngine; }
    const rip::PresetMorphEngine& getMorphEngine() const noexcept { return morphEngine; }

    void setGlobalLocks (rip::GlobalLocks l);
    rip::GlobalLocks getGlobalLocks() const noexcept { return globalLocks; }

    void setCustomMacros (const rip::CustomMacroState& s);
    rip::CustomMacroState getCustomMacros() const;
    void armMidiLearn (int ccSlot); // 0..5 macros, 6..7 XY, 8 MorphAB, -1 cancel
    int getArmedMidiSlot() const noexcept { return midiLearnSlot.load (std::memory_order_relaxed); }
    void clearMidiCc (int ccSlot);
    void processPendingMidiAndMorph();

    void pushUndoSnapshot (const juce::String& label, bool coalesce = false);
    bool undoState (juce::String* outLabel = nullptr);
    bool redoState (juce::String* outLabel = nullptr);
    bool jumpUndoState (int idx, juce::String* outLabel = nullptr);
    const rip::UndoHistory& getUndoHistory() const noexcept { return undoHistory; }

    void fireGun() { fireRequest.store (true); }  // GunSmith: audition

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    juce::AudioProcessorValueTreeState apvts;

    //==========================================================================
    // Read by the editor's visualisers (audio thread writes, UI thread reads)
    static constexpr int vizSize = 1 << 16;
    std::array<float, vizSize> vizBuffer {};   // mono output history
    std::atomic<int> vizWrite { 0 };
    std::atomic<double> uiSampleRate { 44100.0 };
    std::atomic<double> uiBpm { 140.0 };

    std::atomic<float> uiLfoPhase { 0.0f }, uiLfoValue { 0.0f }, uiLfo2Value { 0.0f }, uiRise { 0.0f };
    std::atomic<int> uiLfoRateIdx { 4 }, uiWubSlot { 0 };
    std::atomic<int> uiGateStep { 0 }, uiPattern { 0xFFFF };
    std::atomic<float> uiGateLevel { 1.0f };
    std::atomic<float> uiCutoff { 800.0f }, uiVowelPos { 0.0f };
    std::array<std::atomic<float>, rip::kNumModDests> uiModNorm {};    // -1 = not modulated, else the modulated 0..1 position
    std::array<std::atomic<float>, rip::NumModSources> uiModSrc {};
    rip::FxRack rack;
    rip::LoopFx loopFx;   // LOOP page: looper, scatter, auto-pan   // FX RACK page: crush, ring, shift, transient, glitch, tape stop
    rip::DropStudio dropStudio; // DROP STUDIO page: modular riser, pre-drop gap FX & drop impact designer
    rip::BassSynth bassSynth;   // SYNTH page: dual wavetable/FM bass synth + dual filters + 3 envs
    rip::ColourEngine colourEngine; // COLOUR page: hybrid spectral quantizer + modal resonator bank
    std::atomic<int> uiSeqStep { 0 };
    std::array<std::atomic<float>, 3> uiOttGainDb {};
    std::array<std::atomic<float>, 2> uiInPeak {}, uiOutPeak {};
    std::atomic<float> uiPerfX { 0.5f }, uiPerfY { 0.5f };
    std::atomic<bool> uiXyDragging { false };

private:
    struct Params
    {
        std::atomic<float> *inGain, *outGain, *mix, *clip, *width, *subOn, *subFreq;
        std::atomic<float> *lfoRate, *lfoShape, *lfoPattern, *lfoSmooth, *lfoPhase, *lfoDepth, *lfoSkew, *lfoChaos;
        std::atomic<float> *distOn, *distMode, *distDrive, *distBias, *distTone, *distMix, *distCrunch;
        std::atomic<float> *combOn, *combFreq, *combFb, *combDamp, *combLfo, *combMix, *combSpread;
        std::atomic<float> *fmtOn, *fmtVowel, *fmtLfo, *fmtReso, *fmtMix, *fmtShift;
        std::atomic<float> *filtOn, *filtType, *filtCutoff, *filtReso, *filtLfo, *filtDrive, *filtEnv;
        std::atomic<float> *phsOn, *phsMode, *phsRate, *phsDepth, *phsFb, *phsCentre, *phsLfo, *phsMix, *phsSpread;
        std::atomic<float> *ottOn, *ottDepth, *ottDown, *ottUp, *ottTime;
        std::atomic<float> *gateOn, *gatePattern, *gateRate, *gateLen, *gateAtt, *gateRel, *gatePunch, *gateDepth, *gateSwing, *gateVary;
        std::atomic<float> *gunLevel, *gunTone, *gunDecay;
        std::atomic<float> *gsOn, *gsTrig, *gsCrack, *gsBody, *gsTail, *gsPitch, *gsDrop, *gsMetal;
        std::atomic<float> *dtOn, *dtSlam, *dtSub, *dtBody, *dtGrowl, *dtFizz, *dtDuck;
        std::atomic<float> *riseOn, *riseAmt, *riseAuto, *riseNoise, *riseTone, *riseFilter, *riseStutter;
        std::atomic<float> *risePitch, *riseWash, *riseWidth, *riseImpact, *riseCurve;
        std::atomic<float> *dtOct, *dtWeight, *dtThump, *dtFocus;
        std::atomic<float> *pbOn, *pbMode, *pbRate, *pbBend, *pbTime, *pbCurve, *pbMix;
        std::atomic<float> *fkOn, *fkShape, *fkDepth, *fkShift, *fkLfo, *fkNoise;
        std::atomic<float> *dnOn, *dnSmear, *dnAttack, *dnBlur, *dnCore, *dnFreeze;
        std::atomic<float> *flOn, *flDepth, *flSharp, *flSpeed, *flSide;
        std::atomic<float> *tpOn, *tpWarble, *tpFlutter, *tpHiss, *tpDrive, *tpAge;
        std::atomic<float> *dspOn, *dspAmount, *dspFreq, *dspPinch, *dspLfo, *comb2Freq, *comb2Mix;
        std::atomic<float> *spOn, *spMode, *spTime, *spMix, *spSize, *spLow, *spHigh;
        std::atomic<float> *gsTOn, *gsBOn, *gsNOn, *gsHOn, *gsCrackDec, *gsTailTone, *gsTailDec, *gsTailRing;
        std::atomic<float> *gsHigh, *gsHighTune, *gsHighSweep, *gsHighDec;
        std::atomic<float> *drOn, *drClip, *drKnee, *drLevel;
        std::atomic<float> *mcFilth, *mcWub, *mcSpread, *mcSpace, *mcCrush, *mcChaos;
        std::atomic<float> *chOn, *chVoices, *chDetune, *chRate, *chSpread, *chMix;
        std::array<std::atomic<float>*, rip::kModSlots> mSrc {}, mDst {}, mAmt {};
        std::array<std::atomic<float>*, rip::kSeqSteps> seq {};
        std::atomic<float> *seqRate, *seqLen, *seqGlide, *envAtt, *envRel, *envGain, *rndRate, *rndSmooth;
        std::atomic<float> *drOnX[rip::kNumDrums], *drPat[rip::kNumDrums], *drPunch[rip::kNumDrums], *drDecay[rip::kNumDrums],
                           *drPitch[rip::kNumDrums], *drTone[rip::kNumDrums], *drVol[rip::kNumDrums];
        std::atomic<float> *lpOn, *lpHold, *lpLen, *lpTrig, *lpSpeed, *lpFade, *lpMix;
        std::atomic<float> *scOn, *scFreeze, *scSize, *scDensity, *scPitch, *scSpread, *scSpray, *scReverse, *scMix;
        std::atomic<float> *apOn, *apMode, *apRate, *apShape, *apDepth, *apHaas;
        std::atomic<float> *lfo3Rate, *lfo3Shape, *drkRate, *drkStep;
        std::array<std::atomic<float>*, rip::kNumDrawEnvs> dwTrig {}, dwLen {}, dwLoop {}, dwSmooth {};
        std::atomic<float>* dwHitSens = nullptr;
        std::atomic<float> *synGlideMode = nullptr, *synEngine = nullptr, *synEngAmt = nullptr, *synBandOn = nullptr,
                           *synBLoDec = nullptr, *synBLoSus = nullptr, *synBMiDec = nullptr, *synBMiSus = nullptr,
                           *synBHiDec = nullptr, *synBHiSus = nullptr;
        std::atomic<float> *crOn, *crRate, *crBits, *crJitter, *crMix, *rmOn, *rmFreq, *rmShape, *rmDrift, *rmMix;
        std::atomic<float> *fsOn, *fsShift, *fsFb, *fsSpread, *fsMix, *trOn, *trAttack, *trSustain, *trOutput;
        std::atomic<float> *glOn, *glGrid, *glRate, *glChance, *glReverse, *glPitch, *glMix;
        std::atomic<float> *tsOn, *tsMode, *tsStop, *tsTime, *tsCurve;
        std::atomic<float> *lfo2Rate, *lfo2Shape, *m2Drive, *m2Cutoff, *m2Comb, *m2Vowel, *m2Vol;
        std::atomic<float> *dsOn, *dsSolo, *dsTrig, *dsBars, *dsKey, *dsGap, *dsGapMode, *dsCurveShape, *dsLevel, *dsTension, *dsIntensity;
        std::atomic<float> *dsToneOn, *dsToneMode, *dsToneLvl, *dsToneRange, *dsToneChar, *dsTonePulse, *dsToneTone, *dsToneStart;
        std::atomic<float> *dsNoiseOn, *dsNoiseMode, *dsNoiseLvl, *dsNoiseFreq, *dsNoiseReso, *dsNoiseMotion, *dsNoiseSuck, *dsNoiseColor;
        std::atomic<float> *dsRollOn, *dsRollMode, *dsRollLvl, *dsRollAccel, *dsRollPitch, *dsRollTight, *dsRollTone, *dsRollVel;
        std::atomic<float> *dsFxOn, *dsFxTail, *dsFxHp, *dsFxWash, *dsFxStutter, *dsFxPitch, *dsFxWidth, *dsFxDip;
        std::atomic<float> *dsImpOn, *dsImpMode, *dsImpLvl, *dsImpSub, *dsImpDive, *dsImpDecay, *dsImpDown, *dsImpPunch;
        std::atomic<float> *synOn, *synPlayMode, *synGlide, *synPbRange, *synLevel, *synInBlend, *synStyle;
        std::atomic<float> *synAOn, *synAWave, *synAPos, *synAWarpMode, *synAWarp, *synAOct, *synASemi, *synAUni, *synADet, *synASpread, *synALvl;
        std::atomic<float> *synBOn, *synBWave, *synBPos, *synBWarpMode, *synBWarp, *synBOct, *synBSemi, *synBUni, *synBDet, *synBSpread, *synBLvl;
        std::atomic<float> *synSubOn, *synSubShape, *synSubOct, *synSubLvl, *synSubDirect;
        std::atomic<float> *synNzOn, *synNzType, *synNzTone, *synNzLvl, *synAudioToFilt;
        std::atomic<float> *synFiltOn, *synFiltRoute, *synFAMode, *synFACut, *synFAReso, *synFADrive, *synFAKey, *synFAEnv;
        std::atomic<float> *synFBMode, *synFBCut, *synFBReso, *synFBDrive, *synFBEnv, *synFBMix;
        std::atomic<float> *synE1A, *synE1D, *synE1S, *synE1R, *synE1C;
        std::atomic<float> *synE2A, *synE2D, *synE2S, *synE2R, *synE2C;
        std::atomic<float> *synE3A, *synE3D, *synE3S, *synE3R, *synE3Amt;
        std::atomic<float> *cbOn, *cbRoute, *cbHarmMode, *cbMidiHold, *cbKey, *cbChord, *cbProgPreset, *cbProgBars, *cbStyle;
        std::atomic<float> *cbMix, *cbBlend, *cbSubHz, *cbCustomMask;
        std::atomic<float> *cbPRoot[4], *cbPQual[4];
        std::atomic<float> *cbSpecSnap, *cbSpecTilt, *cbSpecDecay, *cbSpecShimmer, *cbSpecPreserve;
        std::atomic<float> *cbModalMode, *cbModalReso, *cbModalInharm, *cbModalDamp, *cbModalExcite;
        std::atomic<float> *cbOctave, *cbSpan, *cbStereo, *cbGlide, *cbDensity;
        std::atomic<float> *cbPrismMode, *cbPrismRate, *cbPrismDepth, *cbPrismGate, *cbPrismPhase;
        std::atomic<float> *cbShGlue, *cbShWash, *cbShChorus, *cbShAir, *cbShOutDb;

        // V3 DSP expansions
        std::atomic<float> *distSplit, *fmtBank, *combKeyTrack, *comb2Fb, *dspSpread, *dspFb;
        std::atomic<float> *ottLowHz, *ottHighHz, *ottLowGain, *ottMidGain, *ottHighGain, *ottClip;
        std::atomic<float> *synFmOs, *synDrift, *synMpe;
        std::atomic<float> *synAPhase, *synAPhaseRand, *synAUniMode, *synAFiltTgt;
        std::atomic<float> *synBPhase, *synBPhaseRand, *synBUniMode, *synBFiltTgt;
        std::atomic<float> *synSubFiltTgt, *synNzFiltTgt;
        std::atomic<float> *gsWidth, *gsReso, *gsResoFreq, *gsSub, *gsHumanize, *gsWavOn, *gsWavLvl, *gsWavPitch;
        std::atomic<float> *drTrigMode, *drSwing, *drGlue, *drBusPunch, *drDuck, *drCustomSeq;
        std::atomic<float> *drPan[rip::kNumDrums], *drDrive[rip::kNumDrums], *drToFx[rip::kNumDrums], *drChoke[rip::kNumDrums];
        std::atomic<float> *dsToneGate, *dsToneGateRate, *dsRollSpread, *dsRollFlam, *dsImpPump, *dsImpWidth, *dsTagOn, *dsTagLvl;
        std::atomic<float> *dsDropSndOn, *dsDropSndMode, *dsDropSndLvl, *dsDropSndPitch;
        std::atomic<float> *dsDropAutoMode, *dsDropMorph, *dsAutoEvolve;
        std::atomic<float> *perfX, *perfY, *xyPhysics, *xyOrbitRate;
        std::atomic<float> *morphMode, *morphAB, *morphX, *morphY, *morphSafe;
    } p {};

    double sr = 44100.0;
    int currentProgram = 0;
    int latencySamples = 0;

    // Timing
    double freeRunPpq = 0.0;
    float lastLfoPhase = 0.0f, shValue = 0.0f;
    long lastBar = -1;
    uint16_t randomPattern = 0xFFFF;
    juce::Random rng;
    rip::OnePole lfoSmoother;
    float chaosScale = 1.0f, chaosOffset = 0.0f;
    std::array<float, 2> crunchLp {};
    float gateStepLevel = 1.0f;
    long long lastStepAbs = -1;

    // LFO 2 (per-block buffer so the oversampled distortion can read it too)
    std::vector<float> mod2Block;
    float lastLfo2Phase = 0.0f, sh2Value = 0.0f;

    // Gun layer: a synthesized shot fired on each active gate step
    float gunEnv = 0.0f, gunPhase = 0.0f;
    rip::SVF gunFilt, gsTailFilt;
    float crackEnv = 0.0f, bodyEnv = 0.0f, tailEnv = 0.0f, pitchEnv = 0.0f;
    float bodyPhase = 0.0f, modPhase = 0.0f, gsVel = 1.0f, gsNoteHz = 0.0f;
    float trFast = 0.0f, trSlow = 0.0f;
    int trHold = 0;
    long long lastTrigDiv = -1;
    std::atomic<bool> fireRequest { false };

    // Drop Tools
    rip::Biquad eqBody, eqGrowl, eqFizz;
    juce::dsp::LinkwitzRileyFilter<float> dtSubLP;
    std::vector<float> dtSubBlock;
    std::array<float, 8192> dtSubDelay {};
    int dtSubWrite = 0;
    float slamGain = 1.0f;

    // Heavy bass: sub-octave divider, low-end harmonics, low transient boost
    rip::SVF heavyLow, heavyOctA, heavyOctB;
    float heavyLast = 0.0f, heavyFlip = 1.0f, heavyEnv = 0.0f, heavyFast = 0.0f, heavySlow = 0.0f;

    // Riser: wash reverb, drop impact
    juce::Reverb riseVerb;
    std::array<std::vector<float>, 2> riseWet;
    float riseLastE = 0.0f, impBoom = 0.0f, impCrash = 0.0f, impPhase = 0.0f, impLp = 0.0f;
    std::array<rip::SVF, 2> riseHP, riseBP;
    float risePhaseA = 0.0f, risePhaseB = 0.0f, riseTrem = 1.0f;

    // Pitch bend
    std::array<rip::PitchShifter, 2> pitch;
    float pbSmooth = 0.0f, pbWet = 0.0f, pbEnv = 0.0f, pbTarget = 0.0f, pbFast = 0.0f, pbSlow = 0.0f;
    int pbHold = 0;
    long long pbLastCycle = -1;

    // Tape
    std::array<std::vector<float>, 2> tapeBuf;
    int tapeWrite = 0, tapeMask = 0;
    double wowPhase = 0.0, flutterPhase = 0.0;
    float tapeDrift = 0.0f;
    std::array<float, 2> tapeLp {};

    // Sidechain + Synth buffers + latency reporting (the spectral engine adds latency only while it is on)
    std::vector<float> scBlock, synBufL, synBufR, synSubDir, synExtL, synExtR;
    int osLatency = 0;
    std::atomic<int> hostLatency { 0 };
    void handleAsyncUpdate() override;

    // Disperser, second comb, space
    rip::Disperser disperser;
    std::array<std::vector<float>, 2> comb2Buf;
    std::array<float, 2> comb2DampState {};
    juce::Reverb reverb;
    std::array<std::vector<float>, 2> spaceWet, delayBuf;
    int delayWrite = 0, delayMask = 0;
    std::array<rip::SVF, 2> spaceHP, spaceLP;

    // Chorus / ensemble
    std::array<std::vector<float>, 2> chorusBuf;
    int chorusWrite = 0, chorusMask = 0;
    double chorusPhase = 0.0;

    // Layered gun + drums
    rip::GunVoice gunVoice;
    std::array<rip::DrumVoice, rip::kNumDrums> drums;
    long long lastDrumStep = -1;

    // Modulation matrix
    std::array<juce::RangedAudioParameter*, rip::kNumModDests> destParam {};
    std::array<std::atomic<float>*, rip::kNumModDests> destRaw {};
    std::array<float, rip::kNumModDests> modv {};          // values the engine uses this slice (modulated or not)
    float seqValue = 0.0f, envValue = 0.0f, rndValue = 0.0f, rndTarget = 0.0f, lfo1Last = 0.0f, lfo2Last = 0.0f;
    long long lastRndCycle = -1, lfo3Cycle = -1;
    float lfo3Random = 0.0f, drunkTarget = 0.0f, drunkValue = 0.0f;
    double drunkPhase = 0.0;
    // Draw envelopes (audio thread): runners, a cached copy of the curves, triggers
    std::array<rip::DrawRunner, rip::kNumDrawEnvs> drawRun;
    rip::DrawState drawCache;
    int drawCacheVersion = -1;
    bool drawNoteTrig = false;
    int drawLastNote = 60;
    float hitSlow = 0.0f, hitSince = 1.0f;
    void computeModulation (const juce::AudioBuffer<float>&, int numCh, int n, double ppq);

    // The host block is processed in short slices so modulation stays smooth
    static constexpr int chunkSize = 32;
    double blockBpm = 140.0, blockPpq = 0.0;
    bool blockPpqValid = false, blockPlaying = false, blockHasHost = false, chunkFirst = true;
    int chunkStart = 0;
    juce::MidiBuffer chunkMidi;
    void processChunk (juce::AudioBuffer<float>&, juce::MidiBuffer&);

    juce::String userPresetName;
    juce::MemoryBlock abState[2];
    int abSlot = 0;

    // Performance XY, Custom Macros, MIDI CC Learn, Preset Morphing, Global Locks & Undo/Redo
    rip::CustomMacroState customMacros;
    std::array<bool, rip::CustomMacroState::kNumMacros> macroBuiltIn { true, true, true, true, true, true };
    std::array<std::atomic<int>, rip::CustomMacroState::kNumCcSlots> midiCcAtomics {};
    std::array<std::atomic<float>, rip::CustomMacroState::kNumCcSlots> pendingCcValue {};
    std::array<std::atomic<bool>, rip::CustomMacroState::kNumCcSlots> pendingCcDirty {};
    std::atomic<int> midiLearnSlot { -1 }, lastLearnedSlot { -1 }, lastLearnedCc { -1 };
    std::atomic<bool> midiPending { false }, morphDirty { false };
    float lastMorphAB = -1.0f, lastMorphX = -1.0f, lastMorphY = -1.0f;
    int lastMorphMode = 0;
    float xyCurrX = 0.5f, xyCurrY = 0.5f, xyVelX = 0.0f, xyVelY = 0.0f;
    rip::PresetMorphEngine morphEngine;
    rip::GlobalLocks globalLocks;
    rip::UndoHistory undoHistory;
    std::atomic<bool> applyingMorphOrUndo { false };

    void setParam (const char* id, float value);

    // Global
    juce::SmoothedValue<float> inGainSm, outGainSm, widthSm;
    juce::dsp::DryWetMixer<float> dryWet { 8192 };
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;

    // Sub keeper: clean mono lows bypass the chain, delayed to stay phase-aligned
    juce::dsp::LinkwitzRileyFilter<float> subSplit;
    std::vector<float> subBlock;               // delayed sub for the current block
    std::array<float, 8192> subDelay {};
    int subDelayWrite = 0;

    // Distortion
    std::array<float, 2> crushHold {}; std::array<int, 2> crushCount {};
    std::array<rip::DCBlocker, 2> distDc;
    std::array<rip::SVF, 2> distToneFilt;
    juce::dsp::LinkwitzRileyFilter<float> distSplitLP, distSplitHP;
    std::array<float, 2> distSlewState {};

    // Wobble extras + Custom LFO / Gate / Drum Seq state
    std::array<rip::AcidLadder, 2> wobLadder;
    std::array<rip::SVF, 2> wobFilt2;
    rip::CustomLfoCurve customLfo;
    rip::DrawState drawState;

    // one-shot capture (audio thread writes buffer [osWrite]; finished takes are published by index)
    std::array<juce::AudioBuffer<float>, 2> osBuf;
    int osWrite = 0, osLen = 0, osNote = -1, osQuiet = 0;
    bool osActive = false;
    std::atomic<int> osReadyIdx { -1 }, osReadyLen { 0 }, osReadyNote { -1 };
    void captureOneShot (const juce::AudioBuffer<float>& out, const juce::MidiBuffer& midi);
    std::atomic<int> drawVersion { 0 };
    rip::CustomGateGrid customGate;
    rip::DrumSeqGrid drumSeq;
    mutable juce::SpinLock customStateLock;
    void syncCustomStateToTree();
    void loadCustomStateFromTree();

    // MIDI key-tracking, drum bus glue, pre-FX split & duck envelope
    float lastMidiHz = 110.0f;
    rip::DrumBusGlue drumBusGlue;
    std::array<std::vector<float>, 2> drumFxSend, drumDry;
    float drumDuckEnv = 0.0f;
    long long lastDrumSubDiv = -1;

    // Comb
    std::array<std::vector<float>, 2> combBuf;
    int combWrite = 0, combMask = 0;
    std::array<float, 2> combDampState {};

    // Formant
    std::array<std::array<rip::SVF, 3>, 2> fmtFilt;

    // Wobble filter
    std::array<rip::SVF, 2> wobFilt;
    float filtEnvState = 0.0f;

    // Phaser / flanger
    std::array<std::array<rip::Allpass1, 6>, 2> phsStages;
    std::array<float, 2> phsFbState {}, phsCoeff {}, phsDelaySamples {};
    std::array<std::vector<float>, 2> flangeBuf;
    int flangeWrite = 0, flangeMask = 0;
    double phsPhase = 0.0;

    // OTT (3 band)
    juce::dsp::LinkwitzRileyFilter<float> xLowLP, xLowHP, xHighLP, xHighHP, xLowAP;
    std::array<std::array<float, 3>, 2> ottEnv {};

    // Gate + transient punch
    float gateEnv = 1.0f;
    std::array<float, 2> punchFast {}, punchSlow {};

    // Drop Studio V4: ring-buffered live audio capture + Build/Drop patch snapshots + message-thread morph
    std::array<std::vector<float>, 2> dropCapBuf;
    int dropCapMask = 0, dropCapWrite = 0;
    std::array<rip::MorphSnapshot, 2> dropPatchSnap;
    std::atomic<bool> dropMorphPending { false }, dropAutoCreatePending { false };
    std::atomic<float> dropMorphPendingAmt { 0.0f };
    uint32_t lastDsDropCounter = 0;
    float lastDsMorphVal = -1.0f;
    float lastDsRiseWatch = -1.0f;

    int counter = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RipsawAudioProcessor)
};
