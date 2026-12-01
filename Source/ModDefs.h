#pragma once
#include <juce_core/juce_core.h>
#include <array>

// The modulation matrix: sources, destinations and their display names.
// Shared by the engine (routing) and the editor (menus, knob rings).
namespace rip
{
constexpr int kModSlots = 12;
constexpr int kSeqSteps = 16;

enum ModSource { SrcOff = 0, SrcLfo1, SrcLfo2, SrcSeq, SrcEnv, SrcRandom, SrcGate, SrcRiser,
                 SrcFilth, SrcWub, SrcSpread, SrcSpace, SrcCrush, SrcChaos, SrcLfo3, SrcDrunk,
                 SrcSynEnv2, SrcSynEnv3, SrcVel, SrcKeyTrack, SrcModWheel, SrcAftertouch,
                 SrcPerfX, SrcPerfY, SrcDropImpact,
                 SrcDraw1, SrcDraw2, SrcDraw3, SrcDraw4, SrcDraw5, SrcDraw6, SrcDraw7, SrcDraw8, SrcKeyCurve,
                 SrcDraw9, SrcDraw10, SrcDraw11, SrcDraw12,
                 NumModSources };

inline const juce::StringArray& modSourceNames()
{
    static const juce::StringArray names { "Off", "LFO 1", "LFO 2", "Step Seq", "Envelope", "Random", "Gate", "Riser",
                                           "Macro: Filth", "Macro: Wub", "Macro: Spread", "Macro: Space", "Macro: Crush", "Macro: Chaos", "LFO 3", "Drunk",
                                           "Synth: Env 2", "Synth: Env 3", "MIDI: Velocity", "MIDI: Keytrack", "MIDI: Mod Wheel", "MIDI: Aftertouch",
                                           "XY Pad: X", "XY Pad: Y", "Studio: Impact",
                                           "Draw 1", "Draw 2", "Draw 3", "Draw 4", "Draw 5", "Draw 6", "Draw 7", "Draw 8", "MIDI: Key Curve",
                                           "Draw 9", "Draw 10", "Draw 11", "Draw 12" };
    return names;
}

// true when the source swings both ways (-1..1); the others run 0..1
inline bool modSourceBipolar (int s) { return s == SrcLfo1 || s == SrcLfo2 || s == SrcRandom || s == SrcLfo3 || s == SrcDrunk || s == SrcKeyTrack; }

// Draw envelope i (0-based) as a mod source. Draw 9-12 came later, so they sit after the key curve.
inline int drawSource (int i) { return i < 8 ? SrcDraw1 + i : SrcDraw9 + (i - 8); }

struct ModDest { const char* id; const char* name; };

constexpr std::array<ModDest, 98> kModDests { {
    { "distDrive",  "Distort: Drive" },   { "distCrunch", "Distort: Crunch" }, { "distBias", "Distort: Bias" },
    { "distTone",   "Distort: Tone" },    { "distMix",    "Distort: Mix" },
    { "dspAmount",  "Disperse: Amount" }, { "dspFreq",    "Disperse: Freq" },
    { "combFreq",   "Combs: C1 Freq" },   { "comb2Freq",  "Combs: C2 Freq" },  { "combFb",   "Combs: Feedback" },
    { "combMix",    "Combs: C1 Mix" },
    { "fmtVowel",   "Formant: Vowel" },   { "fmtShift",   "Formant: Shift" },  { "fmtMix",   "Formant: Mix" },
    { "filtCutoff", "Wobble: Cutoff" },   { "filtReso",   "Wobble: Reso" },    { "filtDrive", "Wobble: Drive" },
    { "phsCentre",  "Phase: Centre" },    { "phsFb",      "Phase: Feedback" }, { "phsMix",   "Phase: Mix" },
    { "ottDepth",   "OTT: Depth" },
    { "gateLen",    "Gunshot: Length" },  { "gatePunch",  "Gunshot: Punch" },
    { "gunLevel",   "GunSmith: Level" },
    { "pbBend",     "Pitch: Bend" },
    { "fkShift",    "Freaky: Shift" },    { "fkDepth",    "Freaky: Depth" },
    { "dnSmear",    "Smear: Smear" },     { "dnBlur",     "Smear: Blur" },
    { "tpWarble",   "Tape: Warble" },
    { "chMix",      "Ensemble: Mix" },    { "spMix",      "Space: Mix" },
    { "riseAmt",    "Riser: Rise" },
    { "width",      "Master: Width" },    { "mix",        "Master: Mix" },     { "outGain",  "Master: Output" },
    { "crRate",     "Crush: Rate" },      { "crBits",     "Crush: Bits" },
    { "rmFreq",     "Ring: Freq" },       { "rmMix",      "Ring: Mix" },
    { "fsShift",    "Shift: Hz" },        { "fsMix",      "Shift: Mix" },
    { "trAttack",   "Transient: Attack" },{ "trSustain",  "Transient: Sustain" },
    { "glChance",   "Glitch: Chance" },   { "glMix",      "Glitch: Mix" },
    { "scSize",     "Scatter: Size" },    { "scDensity",  "Scatter: Density" }, { "scPitch", "Scatter: Pitch" },
    { "scSpray",    "Scatter: Spray" },   { "scMix",      "Scatter: Mix" },
    { "lpFade",     "Looper: Fade" },     { "lpMix",      "Looper: Mix" },
    { "apDepth",    "Auto-Pan: Depth" },
    { "dsIntensity","Studio: Rise" },     { "dsToneLvl",  "Studio: Tone Lvl" },
    { "dsTonePulse","Studio: Tone Pulse" },{ "dsNoiseLvl", "Studio: Noise Lvl" },
    { "dsRollLvl",  "Studio: Roll Lvl" }, { "dsFxHp",     "Studio: HP Sweep" },
    { "synAPos",    "Synth: OSC A Pos" }, { "synAWarp",   "Synth: OSC A Warp" }, { "synALvl", "Synth: OSC A Lvl" },
    { "synBPos",    "Synth: OSC B Pos" }, { "synBWarp",   "Synth: OSC B Warp" }, { "synBLvl", "Synth: OSC B Lvl" },
    { "synSubLvl",  "Synth: Sub Lvl" },   { "synNzLvl",   "Synth: Noise Lvl" },
    { "synFACut",   "Synth: Filt A Cut" },{ "synFAReso",  "Synth: Filt A Res" },
    { "synFBCut",   "Synth: Filt B Cut" },{ "synFBReso",  "Synth: Filt B Res" },
    { "cbMix",      "Colour: Mix" },      { "cbBlend",    "Colour: Blend" },
    { "cbSpecSnap", "Colour: Snap" },     { "cbSpecTilt", "Colour: Tilt" },
    { "cbSpecShimmer","Colour: Shimmer" },{ "cbModalReso","Colour: Reso" },
    { "cbModalInharm","Colour: Inharm" }, { "cbStereo",   "Colour: Stereo" },
    { "cbPrismDepth","Colour: Prism" },   { "cbShWash",   "Colour: Wash" },
    { "distSplit",  "Distort: Split Hz" },{ "dspFb",      "Disperse: Feedback" },
    { "comb2Fb",    "Combs: C2 Fb" },     { "ottLowGain", "OTT: Low Gain" },
    { "ottHighGain","OTT: High Gain" },   { "ottClip",    "OTT: Clip" },
    { "synAPhase",  "Synth: OSC A Phase" },{ "synBPhase", "Synth: OSC B Phase" },
    { "synFADrive", "Synth: Filt A Drv" },{ "synFBMix",   "Synth: Filt B Mix" },
    { "gsReso",     "GunSmith: Chamber" },{ "gsSub",      "GunSmith: Sub" },
    { "dsToneGate", "Studio: Tone Gate" },{ "dsImpPump",  "Studio: Drop Pump" },
    { "dsDropMorph","Studio: Drop Morph" },{ "dsDropSndLvl","Studio: Drop Snd" },
} };
constexpr int kNumModDests = (int) kModDests.size();

// choice list for a slot's destination: "None" followed by every destination
inline const juce::StringArray& modDestChoices()
{
    static const juce::StringArray names = []
    {
        juce::StringArray s { "None" };
        for (const auto& d : kModDests) s.add (d.name);
        return s;
    }();
    return names;
}

inline int modDestIndex (const juce::String& id)
{
    for (int i = 0; i < kNumModDests; ++i)
        if (id == kModDests[(size_t) i].id) return i;
    return -1;
}

// default step-sequencer pattern: a riddim-style accent pattern
constexpr std::array<float, kSeqSteps> kSeqDefault { 1.0f, 0.0f, 0.5f, 0.0f, 0.8f, 0.0f, 0.3f, 0.0f,
                                                      1.0f, 0.0f, 0.6f, 0.0f, 0.9f, 0.2f, 0.4f, 0.0f };
} // namespace rip
