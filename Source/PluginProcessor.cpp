#include <map>
#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

//==============================================================================
// Parameter layout
//==============================================================================
namespace
{
String fmtDb (float v, int)   { return String (v, 1) + " dB"; }
String fmtPct (float v, int)  { return String (roundToInt (v * 100.0f)) + "%"; }
String fmtMs (float v, int)   { return v < 10.0f ? String (v, 1) + " ms" : String (roundToInt (v)) + " ms"; }
String fmtHz (float v, int)   { return v < 1000.0f ? String (roundToInt (v)) + " Hz" : String (v / 1000.0f, 2) + " kHz"; }
String fmtRate (float v, int) { return String (v, 2) + " Hz"; }
String fmtBi (float v, int)   { return (v > 0.0f ? "+" : "") + String (roundToInt (v * 100.0f)) + "%"; }
String fmtHzBi (float v, int) { return (v > 0.5f ? "+" : "") + String (roundToInt (v)) + " Hz"; }
String fmtBits (float v, int) { return String (v, 1) + " bit"; }
String fmtX (float v, int)    { return String (v, 2) + "x"; }
String fmtSemi (float v, int) { return (v > 0.05f ? "+" : "") + String (v, 1) + " st"; }
String fmtOct (float v, int)  { return String (roundToInt (40.0f * std::exp2 (v))) + " Hz"; }
String fmtStages (float v, int) { return String (roundToInt (v)) + " stg"; }
String fmtSteps (float v, int) { return String (roundToInt (v)) + " steps"; }
String fmtDeg (float v, int)  { return String (roundToInt (v * 360.0f)) + String::fromUTF8 ("\xc2\xb0"); }
String fmtSec (float v, int)  { return String (v, 2) + " s"; }
String fmtOctOff (float v, int) { const int o = roundToInt (v); return (o > 0 ? "+" : "") + String (o) + " oct"; }
String fmtSemiOff (float v, int) { const int s = roundToInt (v); return (s > 0 ? "+" : "") + String (s) + " st"; }
String fmtVoices (float v, int) { const int u = roundToInt (v); return String (u) + (u == 1 ? " v" : " vs"); }
String fmtVowel (float v, int)
{
    static const char* names[] { "A", "E", "I", "O", "U" };
    const int i = jlimit (0, 3, (int) v);
    const float t = v - (float) i;
    if (v >= 4.0f) return "U";
    if (t < 0.05f) return names[i];
    if (t > 0.95f) return names[i + 1];
    return String (names[i]) + ">" + names[i + 1];
}

NormalisableRange<float> skewed (float lo, float hi, float centre)
{
    NormalisableRange<float> r (lo, hi);
    r.setSkewForCentre (centre);
    return r;
}

const StringArray kRateNames { "1/1", "1/2", "1/4", "1/4T", "1/8", "1/8T", "1/16", "1/16T", "1/32" };
const StringArray kGateRateNames { "1/8", "1/8T", "1/16", "1/16T", "1/32" };
const StringArray kShapeNames { "Sine", "Triangle", "Saw Down", "Saw Up", "Square", "S&H", "Wonk", "Yoi", "Custom" };
const StringArray kWubNames { "Wub: Off", "Riddim Roll", "Gallop", "Triplet Flip", "Speed Up", "Tearout",
                              "Half & Half", "Stutter Step", "Wonk Walk" };
const StringArray kDistNames { "Saturate", "Hard Clip", "Wavefold", "Asym Tube", "Bitcrush", "Rectify", "Grind", "Shred",
                               "Diode Fuzz", "Sine-Fold+", "Phase Warp", "Slew Grit" };
const StringArray kFiltNames { "Low Pass", "Band Pass", "High Pass", "Notch",
                               "LP 24", "Acid 24", "Twin-Notch", "Scream" };
const StringArray kFmtBankNames { "Classic", "Yoi", "Monster", "Robot", "Throat" };
const StringArray kFmOsNames { "FM OS: Off", "FM OS: 2x", "FM OS: 4x" };
const StringArray kDrTrigNames { "Seq Only", "MIDI Kit", "Seq + MIDI" };
const StringArray kDsGateRates { "1/4", "1/8", "1/16", "1/16T", "1/32" };
const StringArray kPhsNames { "Phaser", "Flanger" };
const StringArray kChorusVoices { "2 voices", "4 voices", "6 voices" };
const StringArray kSpaceModes { "Delay", "Hall", "Room" };
const StringArray kSpaceTimes { "1/4", "1/8 dot", "1/8", "1/8T", "1/16" };
const StringArray kDrumPats { "01", "02", "03", "04", "05", "06", "07", "08",
                                "09", "10", "11", "12", "13", "14", "15", "16" };
const StringArray kBendModes { "Static", "Bend In", "Dive Out", "Up-Down", "Per Note", "LFO 2", "Random Steps" };
const StringArray kFreakShapes { "Saw", "Square", "Organ", "Vowel", "Bell", "Comb", "Noise", "User WAV" };
const StringArray kRiseNames { "Manual", "Auto 1 Bar", "Auto 2 Bars", "Auto 4 Bars", "Auto 8 Bars", "Auto 16 Bars" };
const StringArray kTrigNames { "Gate Steps", "MIDI Note", "Input Hit", "Every 1/4", "Every 1/8", "Every 1/16" };
const StringArray kPatternNames { "Chop", "Gunshot", "Tearout", "Riddim", "Triplet", "Off-beat", "Halftime",
                                  "Stutter", "Machine Gun", "Double Tap", "Random", "Custom" };
const StringArray kDsTrigNames { "Manual / Play", "Auto Loop", "Arm 1-Shot", "MIDI Note" };
const StringArray kDsBarNames { "1/2 Bar", "1 Bar", "2 Bars", "4 Bars", "8 Bars", "16 Bars" };
const StringArray kDsKeyNames { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
const StringArray kDsGapNames { "Off", "1/16", "1/8", "1/4", "1/2", "3/4", "1 Bar" };
const StringArray kDsGapModes { "Mute Cut", "Tape Brake", "Rev Suck", "Filter Slam", "Fakeout",
                                "Backspin", "Stutter Freeze", "Pitch Dive" };
const StringArray kDsCurveShapes { "Exp", "Linear", "S-Curve", "Late Rush", "Stepped", "Double Surge" };
const StringArray kDsToneModes { "SuperSaw", "Shepard", "FM Siren", "Chord", "Laser",
                                 "Vocal Swell", "Comb Screech", "Reese Climb" };
const StringArray kDsNoiseModes { "White Air", "Pink Wash", "Jet Flange", "Metal Wind", "Static", "Rev Cymbal",
                                  "Sub Rumble", "Crowd Roar", "Laser Rain", "Tape Hiss", "Formant Gale", "Phaser Abyss" };
const StringArray kDsRollModes { "Snare Roll", "Kick Build", "Tearout Gun", "Triplet", "Hybrid Kit",
                                 "64th Buzz", "Clap/Tom Fill",
                                 "Fill: Half+Full", "Fill: Toms Down", "Fill: Dubstep 16th", "Fill: Glitch Stutter",
                                 "Fill: Brass Hit", "Fill: Amen Chop", "Fill: Rim Shot" };
const StringArray kDsFxTails { "Tail: Cut", "Tail: Ring", "Tail: Duck" };
const StringArray kDsImpModes { "Sub + Crash", "Tearout Slam", "Cinema Braam", "Laser Drop", "Rev Impact",
                                "Anvil Gong", "Quake Braam", "Glitch Shatter" };
const StringArray kDsDropSndModes { "One-Shot", "Pitch Dive", "Riddim Chop", "Gun Stutter", "Loop Tail" };
const StringArray kDsDropAutoModes { "Off", "Build->Drop", "Snap Drop", "Auto-Create", "Morph+Evolve" };

//==============================================================================
// Factory presets
struct Preset
{
    const char* name;
    std::vector<std::pair<const char*, float>> values;
};

const std::vector<Preset>& presets()
{
    static const std::vector<Preset> list {
        { "Init", {} },

        // ---- Wubs
        { "Riddim Wub", { { "distMode", 0.f }, { "distDrive", 18.f },
                          { "filtOn", 1.f }, { "filtCutoff", 260.f }, { "filtReso", 0.55f }, { "filtLfo", 0.65f },
                          { "lfoRate", 4.f }, { "lfoShape", 0.f },
                          { "ottOn", 1.f }, { "ottDepth", 0.5f } } },
        { "Riddim Roll", { { "distMode", 7.f }, { "distDrive", 16.f }, { "distTone", 8000.f },
                           { "filtOn", 1.f }, { "filtCutoff", 220.f }, { "filtReso", 0.62f }, { "filtLfo", 0.7f },
                           { "lfoPattern", 1.f }, { "lfoShape", 7.f }, { "lfoSmooth", 6.f },
                           { "ottOn", 1.f }, { "ottDepth", 0.65f } } },
        { "Deep Wobble", { { "distMode", 0.f }, { "distDrive", 9.f },
                           { "filtOn", 1.f }, { "filtCutoff", 140.f }, { "filtReso", 0.7f }, { "filtLfo", 0.8f }, { "filtDrive", 6.f },
                           { "lfoRate", 3.f }, { "lfoShape", 1.f }, { "lfoSmooth", 12.f },
                           { "subOn", 1.f }, { "subFreq", 80.f }, { "ottOn", 1.f }, { "ottDepth", 0.35f } } },
        { "Yoi Machine", { { "distMode", 3.f }, { "distDrive", 14.f },
                           { "fmtOn", 1.f }, { "fmtVowel", 3.f }, { "fmtLfo", 0.0f }, { "fmtReso", 0.6f }, { "fmtMix", 0.75f },
                           { "filtOn", 1.f }, { "filtType", 1.f }, { "filtCutoff", 420.f }, { "filtReso", 0.6f }, { "filtLfo", 0.75f },
                           { "lfoRate", 4.f }, { "lfoShape", 7.f },
                           { "ottOn", 1.f }, { "ottDepth", 0.6f } } },
        { "Wonky Yoi", { { "distMode", 3.f }, { "distDrive", 10.f },
                         { "fmtOn", 1.f }, { "fmtVowel", 0.f }, { "fmtLfo", 1.0f }, { "fmtReso", 0.7f },
                         { "lfoRate", 3.f }, { "lfoShape", 1.f },
                         { "ottOn", 1.f }, { "ottDepth", 0.45f } } },
        { "Wonk Stepper", { { "distMode", 6.f }, { "distDrive", 14.f },
                            { "fmtOn", 1.f }, { "fmtVowel", 1.f }, { "fmtLfo", 0.7f }, { "fmtReso", 0.65f }, { "fmtMix", 0.7f },
                            { "filtOn", 1.f }, { "filtCutoff", 500.f }, { "filtReso", 0.5f }, { "filtLfo", 0.5f },
                            { "lfoPattern", 8.f }, { "lfoShape", 6.f },
                            { "ottOn", 1.f }, { "ottDepth", 0.5f } } },

        // ---- Riddim movement
        { "Riddim Flange", { { "distMode", 7.f }, { "distDrive", 20.f }, { "distTone", 7000.f },
                             { "phsOn", 1.f }, { "phsMode", 1.f }, { "phsRate", 0.12f }, { "phsDepth", 0.8f }, { "phsFb", 0.8f },
                             { "phsCentre", 500.f }, { "phsMix", 0.9f },
                             { "ottOn", 1.f }, { "ottDepth", 0.7f } } },
        { "Phase Growl", { { "distMode", 6.f }, { "distDrive", 22.f },
                           { "phsOn", 1.f }, { "phsMode", 0.f }, { "phsRate", 0.3f }, { "phsDepth", 0.5f }, { "phsFb", 0.75f },
                           { "phsCentre", 900.f }, { "phsLfo", 0.6f }, { "phsMix", 1.0f },
                           { "fmtOn", 1.f }, { "fmtVowel", 0.f }, { "fmtLfo", 0.6f }, { "fmtMix", 0.5f },
                           { "lfoRate", 6.f }, { "lfoShape", 6.f },
                           { "ottOn", 1.f }, { "ottDepth", 0.8f } } },
        { "Crushed Riddim", { { "distMode", 4.f }, { "distDrive", 30.f }, { "distMix", 0.8f },
                              { "filtOn", 1.f }, { "filtCutoff", 400.f }, { "filtReso", 0.5f }, { "filtLfo", 0.55f },
                              { "lfoRate", 5.f }, { "lfoShape", 4.f }, { "lfoSmooth", 4.f },
                              { "gateOn", 1.f }, { "gatePattern", 3.f }, { "gateLen", 0.8f }, { "gatePunch", 0.4f } } },

        // ---- Tearout
        { "Tearout Growl", { { "distMode", 6.f }, { "distDrive", 26.f }, { "distTone", 9000.f },
                             { "combOn", 1.f }, { "combFreq", 180.f }, { "combFb", 0.86f }, { "combDamp", 0.35f }, { "combLfo", 0.25f }, { "combMix", 0.55f },
                             { "fmtOn", 1.f }, { "fmtLfo", 0.8f }, { "fmtReso", 0.55f }, { "fmtMix", 0.8f },
                             { "lfoRate", 6.f }, { "lfoShape", 6.f },
                             { "ottOn", 1.f }, { "ottDepth", 0.8f } } },
        { "Tearout Sequence", { { "distMode", 7.f }, { "distDrive", 28.f },
                                { "combOn", 1.f }, { "combFreq", 240.f }, { "combFb", 0.88f }, { "combLfo", 0.5f }, { "combMix", 0.6f },
                                { "filtOn", 1.f }, { "filtType", 1.f }, { "filtCutoff", 900.f }, { "filtReso", 0.5f }, { "filtLfo", 0.6f }, { "filtEnv", 0.3f },
                                { "lfoPattern", 5.f }, { "lfoShape", 2.f }, { "lfoSmooth", 2.f },
                                { "subOn", 1.f }, { "ottOn", 1.f }, { "ottDepth", 0.9f } } },
        { "Metal Screech", { { "distMode", 2.f }, { "distDrive", 15.f },
                             { "combOn", 1.f }, { "combFreq", 900.f }, { "combFb", 0.93f }, { "combDamp", 0.15f }, { "combLfo", 0.3f }, { "combMix", 0.7f },
                             { "filtOn", 1.f }, { "filtType", 2.f }, { "filtCutoff", 220.f }, { "filtReso", 0.2f }, { "filtLfo", 0.0f },
                             { "lfoRate", 7.f }, { "lfoShape", 5.f } } },
        { "Laser Screech", { { "distMode", 5.f }, { "distDrive", 24.f }, { "distBias", 0.3f },
                             { "combOn", 1.f }, { "combFreq", 1400.f }, { "combFb", 0.9f }, { "combDamp", 0.1f }, { "combLfo", 1.0f }, { "combMix", 0.75f },
                             { "phsOn", 1.f }, { "phsMode", 1.f }, { "phsRate", 2.5f }, { "phsDepth", 0.5f }, { "phsFb", 0.7f }, { "phsCentre", 2200.f }, { "phsMix", 0.6f },
                             { "lfoRate", 6.f }, { "lfoShape", 2.f },
                             { "subOn", 1.f }, { "ottOn", 1.f }, { "ottDepth", 0.7f } } },
        { "Rectified Tear", { { "distMode", 5.f }, { "distDrive", 22.f }, { "distBias", 0.2f },
                              { "combOn", 1.f }, { "combFreq", 110.f }, { "combFb", -0.8f }, { "combMix", 0.5f },
                              { "filtOn", 1.f }, { "filtType", 1.f }, { "filtCutoff", 1200.f }, { "filtReso", 0.45f }, { "filtLfo", 0.5f },
                              { "lfoRate", 6.f }, { "lfoShape", 6.f },
                              { "ottOn", 1.f }, { "ottDepth", 0.9f } } },
        { "Sub Safe Tearout", { { "distMode", 7.f }, { "distDrive", 30.f }, { "distTone", 10000.f },
                                { "combOn", 1.f }, { "combFreq", 150.f }, { "combFb", 0.9f }, { "combMix", 0.6f },
                                { "filtOn", 1.f }, { "filtType", 3.f }, { "filtCutoff", 1500.f }, { "filtReso", 0.6f }, { "filtLfo", 0.7f },
                                { "lfoPattern", 4.f }, { "lfoShape", 3.f },
                                { "subOn", 1.f }, { "subFreq", 110.f }, { "width", 1.4f },
                                { "ottOn", 1.f }, { "ottDepth", 1.0f } } },

        // ---- Gunshots / chops
        { "Gunshot Chop", { { "distMode", 1.f }, { "distDrive", 20.f },
                            { "gateOn", 1.f }, { "gatePattern", 1.f }, { "gateLen", 0.45f },
                            { "gateAtt", 0.3f }, { "gateRel", 18.f }, { "gatePunch", 0.85f },
                            { "ottOn", 1.f }, { "ottDepth", 0.7f } } },
        { "Machine Gun", { { "distMode", 7.f }, { "distDrive", 24.f },
                           { "gateOn", 1.f }, { "gatePattern", 8.f }, { "gateRate", 4.f }, { "gateLen", 0.5f },
                           { "gateAtt", 0.2f }, { "gateRel", 8.f }, { "gatePunch", 1.0f },
                           { "filtOn", 1.f }, { "filtType", 1.f }, { "filtCutoff", 1100.f }, { "filtReso", 0.4f }, { "filtLfo", 0.0f }, { "filtEnv", 0.5f },
                           { "ottOn", 1.f }, { "ottDepth", 0.8f } } },
        { "Double Tap", { { "distMode", 1.f }, { "distDrive", 18.f },
                          { "combOn", 1.f }, { "combFreq", 320.f }, { "combFb", 0.7f }, { "combMix", 0.35f },
                          { "gateOn", 1.f }, { "gatePattern", 9.f }, { "gateLen", 0.7f }, { "gateRel", 30.f }, { "gatePunch", 0.9f },
                          { "ottOn", 1.f }, { "ottDepth", 0.6f } } },
        { "Halftime Stomp", { { "distMode", 0.f }, { "distDrive", 14.f },
                              { "gateOn", 1.f }, { "gatePattern", 6.f }, { "gateLen", 1.0f }, { "gatePunch", 1.0f },
                              { "ottOn", 1.f }, { "ottDepth", 1.0f } } },

        // ---- Double modulation (LFO 2)
        { "Pump Wub", { { "distMode", 0.f }, { "distDrive", 16.f },
                        { "filtOn", 1.f }, { "filtCutoff", 300.f }, { "filtReso", 0.6f }, { "filtLfo", 0.7f },
                        { "lfoRate", 5.f }, { "lfoShape", 7.f },
                        { "lfo2Rate", 2.f }, { "lfo2Shape", 3.f }, { "m2Vol", 0.8f },
                        { "ottOn", 1.f }, { "ottDepth", 0.55f } } },
        { "Double LFO Growl", { { "distMode", 6.f }, { "distDrive", 22.f },
                                { "fmtOn", 1.f }, { "fmtLfo", 0.6f }, { "fmtReso", 0.6f }, { "fmtMix", 0.8f },
                                { "filtOn", 1.f }, { "filtType", 1.f }, { "filtCutoff", 700.f }, { "filtReso", 0.5f }, { "filtLfo", 0.3f },
                                { "lfoRate", 6.f }, { "lfoShape", 6.f },
                                { "lfo2Rate", 1.f }, { "lfo2Shape", 1.f }, { "m2Cutoff", 0.6f }, { "m2Vowel", 0.5f },
                                { "ottOn", 1.f }, { "ottDepth", 0.8f } } },
        { "Drive Dancer", { { "distMode", 2.f }, { "distDrive", 14.f }, { "distCrunch", 0.3f },
                            { "lfo2Rate", 4.f }, { "lfo2Shape", 2.f }, { "m2Drive", 0.8f },
                            { "combOn", 1.f }, { "combFreq", 200.f }, { "combFb", 0.8f }, { "combMix", 0.4f }, { "m2Comb", 0.3f },
                            { "ottOn", 1.f }, { "ottDepth", 0.6f } } },
        { "Vowel Roulette", { { "distMode", 3.f }, { "distDrive", 12.f },
                              { "fmtOn", 1.f }, { "fmtVowel", 2.f }, { "fmtLfo", 0.0f }, { "fmtReso", 0.7f }, { "fmtShift", 3.f },
                              { "lfo2Rate", 4.f }, { "lfo2Shape", 5.f }, { "m2Vowel", 1.0f },
                              { "filtOn", 1.f }, { "filtCutoff", 600.f }, { "filtReso", 0.45f }, { "filtLfo", 0.5f },
                              { "lfoRate", 4.f }, { "lfoShape", 7.f },
                              { "ottOn", 1.f }, { "ottDepth", 0.5f } } },
        { "Yoi Sequence", { { "distMode", 3.f }, { "distDrive", 15.f },
                            { "fmtOn", 1.f }, { "fmtVowel", 3.f }, { "fmtLfo", 0.0f }, { "fmtReso", 0.65f }, { "fmtMix", 0.7f },
                            { "filtOn", 1.f }, { "filtType", 1.f }, { "filtCutoff", 380.f }, { "filtReso", 0.62f }, { "filtLfo", 0.8f },
                            { "lfoPattern", 3.f }, { "lfoShape", 7.f }, { "lfoSmooth", 5.f },
                            { "lfo2Rate", 0.f }, { "lfo2Shape", 1.f }, { "m2Vowel", 0.7f },
                            { "ottOn", 1.f }, { "ottDepth", 0.6f } } },
        { "Triplet Riddim", { { "distMode", 7.f }, { "distDrive", 18.f }, { "distTone", 7500.f },
                              { "filtOn", 1.f }, { "filtCutoff", 240.f }, { "filtReso", 0.6f }, { "filtLfo", 0.7f },
                              { "lfoRate", 5.f }, { "lfoShape", 0.f }, { "lfoSkew", 0.3f },
                              { "phsOn", 1.f }, { "phsMode", 1.f }, { "phsRate", 0.08f }, { "phsDepth", 0.7f }, { "phsFb", 0.7f }, { "phsCentre", 400.f }, { "phsMix", 0.6f },
                              { "ottOn", 1.f }, { "ottDepth", 0.6f } } },
        { "Sub Wobbler", { { "distMode", 0.f }, { "distDrive", 10.f }, { "distCrunch", -0.4f },
                           { "filtOn", 1.f }, { "filtCutoff", 110.f }, { "filtReso", 0.75f }, { "filtLfo", 0.9f }, { "filtDrive", 9.f },
                           { "lfoRate", 2.f }, { "lfoShape", 0.f }, { "lfoSmooth", 15.f },
                           { "lfo2Rate", 6.f }, { "lfo2Shape", 0.f }, { "m2Cutoff", 0.15f },
                           { "ottOn", 1.f }, { "ottDepth", 0.3f } } },
        { "Notch Sweeper", { { "distMode", 6.f }, { "distDrive", 20.f },
                             { "filtOn", 1.f }, { "filtType", 3.f }, { "filtCutoff", 900.f }, { "filtReso", 0.7f }, { "filtLfo", 0.8f },
                             { "lfoRate", 3.f }, { "lfoShape", 1.f },
                             { "phsOn", 1.f }, { "phsRate", 0.2f }, { "phsDepth", 0.7f }, { "phsFb", 0.7f }, { "phsMix", 1.0f },
                             { "ottOn", 1.f }, { "ottDepth", 0.7f } } },

        // ---- Chaos / stereo
        { "Chaos Engine", { { "distMode", 6.f }, { "distDrive", 24.f },
                            { "combOn", 1.f }, { "combFreq", 260.f }, { "combFb", 0.85f }, { "combLfo", 0.6f }, { "combSpread", 0.6f }, { "combMix", 0.6f },
                            { "fmtOn", 1.f }, { "fmtLfo", 0.9f }, { "fmtMix", 0.6f },
                            { "lfoRate", 6.f }, { "lfoShape", 5.f }, { "lfoChaos", 0.8f }, { "lfoSmooth", 8.f },
                            { "lfo2Rate", 7.f }, { "lfo2Shape", 5.f }, { "m2Drive", 0.4f },
                            { "subOn", 1.f }, { "ottOn", 1.f }, { "ottDepth", 0.8f } } },
        { "Wide Screech", { { "distMode", 5.f }, { "distDrive", 20.f }, { "distCrunch", 0.5f },
                            { "combOn", 1.f }, { "combFreq", 700.f }, { "combFb", 0.92f }, { "combDamp", 0.1f }, { "combSpread", 1.0f }, { "combLfo", 0.4f }, { "combMix", 0.7f },
                            { "phsOn", 1.f }, { "phsMode", 1.f }, { "phsRate", 0.6f }, { "phsSpread", 1.0f }, { "phsCentre", 1800.f }, { "phsMix", 0.5f },
                            { "lfoRate", 7.f }, { "lfoShape", 2.f },
                            { "subOn", 1.f }, { "subFreq", 120.f }, { "width", 1.6f }, { "ottOn", 1.f }, { "ottDepth", 0.7f } } },
        { "Flange Stutter", { { "distMode", 7.f }, { "distDrive", 20.f },
                              { "phsOn", 1.f }, { "phsMode", 1.f }, { "phsRate", 0.1f }, { "phsDepth", 0.9f }, { "phsFb", 0.85f }, { "phsCentre", 350.f }, { "phsMix", 0.9f },
                              { "gateOn", 1.f }, { "gatePattern", 7.f }, { "gateLen", 0.75f }, { "gateSwing", 0.3f }, { "gatePunch", 0.5f },
                              { "ottOn", 1.f }, { "ottDepth", 0.7f } } },

        // ---- Gun layer
        { "Gun Layer Chop", { { "gsOn", 1.f }, { "distMode", 1.f }, { "distDrive", 20.f },
                              { "gateOn", 1.f }, { "gatePattern", 1.f }, { "gateLen", 0.5f }, { "gateRel", 20.f }, { "gatePunch", 0.8f },
                              { "gunLevel", 0.6f }, { "gunTone", 1800.f }, { "gunDecay", 70.f },
                              { "ottOn", 1.f }, { "ottDepth", 0.7f } } },
        { "Laser Gun", { { "gsOn", 1.f }, { "distMode", 5.f }, { "distDrive", 22.f },
                         { "combOn", 1.f }, { "combFreq", 1200.f }, { "combFb", 0.9f }, { "combLfo", 1.0f }, { "combMix", 0.6f },
                         { "lfoRate", 6.f }, { "lfoShape", 2.f },
                         { "gateOn", 1.f }, { "gatePattern", 9.f }, { "gateLen", 0.6f }, { "gatePunch", 0.9f },
                         { "gunLevel", 0.75f }, { "gunTone", 4200.f }, { "gunDecay", 120.f },
                         { "subOn", 1.f }, { "ottOn", 1.f }, { "ottDepth", 0.8f } } },
        { "Swing Chop", { { "gsOn", 1.f }, { "distMode", 7.f }, { "distDrive", 18.f },
                          { "filtOn", 1.f }, { "filtType", 1.f }, { "filtCutoff", 800.f }, { "filtReso", 0.5f }, { "filtLfo", 0.0f }, { "filtEnv", 0.6f },
                          { "gateOn", 1.f }, { "gatePattern", 0.f }, { "gateLen", 0.55f }, { "gateSwing", 0.6f }, { "gateVary", 0.5f }, { "gatePunch", 0.7f },
                          { "gunLevel", 0.3f }, { "gunTone", 900.f },
                          { "ottOn", 1.f }, { "ottDepth", 0.6f } } },

        // ---- GunSmith builds
        { "Cannon", { { "distMode", 1.f }, { "distDrive", 18.f },
                      { "gsOn", 1.f }, { "gsTrig", 0.f }, { "gunLevel", 0.8f }, { "gsCrack", 0.6f }, { "gsBody", 1.0f }, { "gsTail", 0.5f },
                      { "gsPitch", 60.f }, { "gsDrop", 0.8f }, { "gunDecay", 180.f }, { "gsMetal", 0.15f }, { "gunTone", 900.f },
                      { "gateOn", 1.f }, { "gatePattern", 6.f }, { "gateLen", 1.0f }, { "gatePunch", 0.8f },
                      { "dtOn", 1.f }, { "dtSlam", 4.f }, { "dtBody", 3.f },
                      { "ottOn", 1.f }, { "ottDepth", 0.7f } } },
        { "Laser Pistol", { { "distMode", 5.f }, { "distDrive", 20.f },
                            { "gsOn", 1.f }, { "gsTrig", 0.f }, { "gunLevel", 0.7f }, { "gsCrack", 0.9f }, { "gsBody", 0.7f }, { "gsTail", 0.2f },
                            { "gsPitch", 320.f }, { "gsDrop", 1.0f }, { "gunDecay", 70.f }, { "gsMetal", 0.8f }, { "gunTone", 4500.f },
                            { "gateOn", 1.f }, { "gatePattern", 1.f }, { "gateLen", 0.5f }, { "gatePunch", 0.9f },
                            { "ottOn", 1.f }, { "ottDepth", 0.7f } } },
        { "Metal Burst", { { "distMode", 7.f }, { "distDrive", 24.f },
                           { "gsOn", 1.f }, { "gsTrig", 0.f }, { "gunLevel", 0.75f }, { "gsCrack", 0.8f }, { "gsBody", 0.6f }, { "gsTail", 0.9f },
                           { "gsPitch", 150.f }, { "gsDrop", 0.5f }, { "gunDecay", 110.f }, { "gsMetal", 1.0f }, { "gunTone", 2600.f },
                           { "gateOn", 1.f }, { "gatePattern", 8.f }, { "gateRate", 3.f }, { "gateLen", 0.5f }, { "gatePunch", 1.0f },
                           { "combOn", 1.f }, { "combFreq", 300.f }, { "combFb", 0.85f }, { "combMix", 0.4f },
                           { "ottOn", 1.f }, { "ottDepth", 0.8f } } },
        { "Beat Gun (no gate)", { { "distMode", 6.f }, { "distDrive", 20.f },
                                  { "gsOn", 1.f }, { "gsTrig", 3.f }, { "gunLevel", 0.65f }, { "gsCrack", 0.7f }, { "gsBody", 0.9f }, { "gsTail", 0.4f },
                                  { "gsPitch", 90.f }, { "gsDrop", 0.7f }, { "gunDecay", 120.f }, { "gsMetal", 0.4f },
                                  { "filtOn", 1.f }, { "filtCutoff", 300.f }, { "filtReso", 0.6f }, { "filtLfo", 0.7f },
                                  { "lfoRate", 5.f }, { "lfoShape", 7.f },
                                  { "ottOn", 1.f }, { "ottDepth", 0.6f } } },

        // ---- Drop finishing
        { "Drop Slammer", { { "distMode", 7.f }, { "distDrive", 24.f },
                            { "combOn", 1.f }, { "combFreq", 170.f }, { "combFb", 0.88f }, { "combMix", 0.55f },
                            { "filtOn", 1.f }, { "filtType", 1.f }, { "filtCutoff", 900.f }, { "filtReso", 0.5f }, { "filtLfo", 0.6f },
                            { "lfoRate", 6.f }, { "lfoShape", 6.f },
                            { "dtOn", 1.f }, { "dtSlam", 8.f }, { "dtSub", 0.5f }, { "dtBody", 2.f }, { "dtGrowl", 3.f }, { "dtFizz", 2.f },
                            { "subOn", 1.f }, { "ottOn", 1.f }, { "ottDepth", 0.9f } } },
        { "Sub Reinforcer", { { "distMode", 6.f }, { "distDrive", 26.f }, { "distCrunch", 0.5f },
                              { "fmtOn", 1.f }, { "fmtLfo", 0.8f }, { "fmtMix", 0.8f },
                              { "lfoRate", 5.f }, { "lfoShape", 7.f },
                              { "dtOn", 1.f }, { "dtSub", 0.8f }, { "dtSlam", 3.f }, { "dtGrowl", 4.f },
                              { "ottOn", 1.f }, { "ottDepth", 0.7f } } },
        { "Sidechain Wub", { { "distMode", 0.f }, { "distDrive", 16.f },
                             { "filtOn", 1.f }, { "filtCutoff", 280.f }, { "filtReso", 0.6f }, { "filtLfo", 0.7f },
                             { "lfoRate", 5.f }, { "lfoShape", 0.f },
                             { "dtOn", 1.f }, { "dtDuck", 0.85f }, { "dtSlam", 4.f }, { "dtBody", 2.f },
                             { "ottOn", 1.f }, { "ottDepth", 0.55f } } },

        // ---- Risers / build-ups
        { "Riser: Noise Sweep 4 Bars", { { "distMode", 0.f }, { "distDrive", 10.f },
                                         { "riseOn", 1.f }, { "riseAuto", 3.f }, { "riseAmt", 1.0f }, { "riseNoise", 0.9f }, { "riseTone", 0.15f },
                                         { "riseFilter", 0.7f }, { "riseStutter", 0.0f },
                                         { "ottOn", 1.f }, { "ottDepth", 0.5f } } },
        { "Riser: Stutter Build 2 Bars", { { "distMode", 7.f }, { "distDrive", 18.f },
                                           { "riseOn", 1.f }, { "riseAuto", 2.f }, { "riseAmt", 1.0f }, { "riseNoise", 0.5f }, { "riseTone", 0.0f },
                                           { "riseFilter", 0.5f }, { "riseStutter", 1.0f },
                                           { "ottOn", 1.f }, { "ottDepth", 0.7f } } },
        { "Riser: Siren Tone 8 Bars", { { "distMode", 6.f }, { "distDrive", 16.f },
                                        { "riseOn", 1.f }, { "riseAuto", 4.f }, { "riseAmt", 1.0f }, { "riseNoise", 0.4f }, { "riseTone", 0.9f },
                                        { "riseFilter", 0.6f }, { "riseStutter", 0.3f },
                                        { "phsOn", 1.f }, { "phsMode", 1.f }, { "phsRate", 0.2f }, { "phsFb", 0.7f }, { "phsMix", 0.6f },
                                        { "ottOn", 1.f }, { "ottDepth", 0.6f } } },
        { "Riser: Manual (automate Rise)", { { "distMode", 0.f }, { "distDrive", 12.f },
                                             { "riseOn", 1.f }, { "riseAuto", 0.f }, { "riseAmt", 0.0f }, { "riseNoise", 0.7f }, { "riseTone", 0.4f },
                                             { "riseFilter", 0.7f }, { "riseStutter", 0.6f },
                                             { "ottOn", 1.f }, { "ottDepth", 0.5f } } },

        // ---- Pitch bends
        { "Pitch: Bend In Riddim", { { "distMode", 7.f }, { "distDrive", 18.f },
                                     { "pbOn", 1.f }, { "pbMode", 1.f }, { "pbRate", 2.f }, { "pbBend", -12.f }, { "pbTime", 0.45f }, { "pbCurve", 1.6f },
                                     { "filtOn", 1.f }, { "filtCutoff", 260.f }, { "filtReso", 0.6f }, { "filtLfo", 0.7f },
                                     { "lfoRate", 4.f }, { "lfoShape", 7.f },
                                     { "ottOn", 1.f }, { "ottDepth", 0.6f } } },
        { "Pitch: Dive Bombs", { { "distMode", 6.f }, { "distDrive", 22.f },
                                 { "pbOn", 1.f }, { "pbMode", 2.f }, { "pbRate", 1.f }, { "pbBend", -24.f }, { "pbTime", 0.5f }, { "pbCurve", 2.0f },
                                 { "combOn", 1.f }, { "combFreq", 200.f }, { "combFb", 0.85f }, { "combMix", 0.5f },
                                 { "ottOn", 1.f }, { "ottDepth", 0.8f } } },
        { "Pitch: Per-Note Scoop", { { "distMode", 3.f }, { "distDrive", 14.f },
                                     { "pbOn", 1.f }, { "pbMode", 4.f }, { "pbRate", 4.f }, { "pbBend", 7.f }, { "pbTime", 0.6f }, { "pbCurve", 1.4f },
                                     { "fmtOn", 1.f }, { "fmtLfo", 0.8f }, { "fmtMix", 0.7f },
                                     { "lfoRate", 4.f }, { "lfoShape", 7.f },
                                     { "ottOn", 1.f }, { "ottDepth", 0.55f } } },
        { "Pitch: Random Riddim Steps", { { "distMode", 7.f }, { "distDrive", 20.f },
                                          { "pbOn", 1.f }, { "pbMode", 6.f }, { "pbRate", 4.f }, { "pbBend", 12.f }, { "pbTime", 0.15f },
                                          { "phsOn", 1.f }, { "phsMode", 1.f }, { "phsRate", 0.1f }, { "phsFb", 0.8f }, { "phsMix", 0.8f },
                                          { "ottOn", 1.f }, { "ottDepth", 0.7f } } },

        // ---- Spectral
        { "Freaky Square Sweep", { { "distMode", 6.f }, { "distDrive", 20.f },
                                   { "fkOn", 1.f }, { "fkShape", 1.f }, { "fkDepth", 0.9f }, { "fkShift", 1.5f }, { "fkLfo", 0.6f },
                                   { "lfoRate", 4.f }, { "lfoShape", 1.f },
                                   { "ottOn", 1.f }, { "ottDepth", 0.7f } } },
        { "Freaky Noise Table", { { "distMode", 7.f }, { "distDrive", 22.f },
                                  { "fkOn", 1.f }, { "fkShape", 6.f }, { "fkDepth", 1.0f }, { "fkShift", 2.5f }, { "fkNoise", 0.7f },
                                  { "ottOn", 1.f }, { "ottDepth", 0.8f } } },
        { "Vowel Table Talk", { { "distMode", 3.f }, { "distDrive", 16.f },
                                { "fkOn", 1.f }, { "fkShape", 3.f }, { "fkDepth", 0.9f }, { "fkShift", 1.0f }, { "fkLfo", 0.8f },
                                { "lfoPattern", 1.f }, { "lfoShape", 7.f },
                                { "ottOn", 1.f }, { "ottDepth", 0.6f } } },
        { "Smooth Tearout (Suppress)", { { "distMode", 7.f }, { "distDrive", 28.f },
                                         { "combOn", 1.f }, { "combFreq", 190.f }, { "combFb", 0.9f }, { "combMix", 0.6f },
                                         { "flOn", 1.f }, { "flDepth", 0.7f }, { "flSharp", 0.6f }, { "flSpeed", 0.7f },
                                         { "ottOn", 1.f }, { "ottDepth", 0.9f } } },
        { "Spectral Smear Wash", { { "distMode", 0.f }, { "distDrive", 12.f },
                                   { "dnOn", 1.f }, { "dnSmear", 0.75f }, { "dnAttack", 0.3f }, { "dnBlur", 0.8f }, { "dnCore", 1.0f },
                                   { "width", 1.5f }, { "ottOn", 1.f }, { "ottDepth", 0.5f } } },
        { "Tape Wobble Bass", { { "distMode", 0.f }, { "distDrive", 12.f },
                                { "filtOn", 1.f }, { "filtCutoff", 300.f }, { "filtReso", 0.55f }, { "filtLfo", 0.6f },
                                { "lfoRate", 4.f }, { "lfoShape", 0.f },
                                { "tpOn", 1.f }, { "tpWarble", 0.7f }, { "tpFlutter", 0.4f }, { "tpHiss", 0.15f }, { "tpDrive", 0.5f }, { "tpAge", 0.5f },
                                { "ottOn", 1.f }, { "ottDepth", 0.4f } } },

        // ---- Disperse / dual combs / space
        { "Disperse Pew", { { "distMode", 7.f }, { "distDrive", 18.f },
                            { "dspOn", 1.f }, { "dspAmount", 20.f }, { "dspFreq", 335.f }, { "dspPinch", 0.5f },
                            { "filtOn", 1.f }, { "filtCutoff", 300.f }, { "filtReso", 0.55f }, { "filtLfo", 0.6f },
                            { "lfoRate", 4.f }, { "lfoShape", 7.f },
                            { "ottOn", 1.f }, { "ottDepth", 0.7f } } },
        { "Disperse Sweep", { { "distMode", 6.f }, { "distDrive", 20.f },
                              { "dspOn", 1.f }, { "dspAmount", 28.f }, { "dspFreq", 600.f }, { "dspPinch", 1.5f }, { "dspLfo", 0.7f },
                              { "lfoRate", 3.f }, { "lfoShape", 1.f },
                              { "ottOn", 1.f }, { "ottDepth", 0.8f } } },
        { "Twin Combs", { { "distMode", 7.f }, { "distDrive", 22.f },
                          { "combOn", 1.f }, { "combFreq", 110.f }, { "combFb", 0.86f }, { "combMix", 0.5f },
                          { "comb2Freq", 165.f }, { "comb2Mix", 0.45f }, { "combLfo", 0.3f },
                          { "lfoRate", 6.f }, { "lfoShape", 6.f },
                          { "ottOn", 1.f }, { "ottDepth", 0.8f } } },
        { "Riddim Hall", { { "distMode", 7.f }, { "distDrive", 18.f },
                           { "dspOn", 1.f }, { "dspAmount", 14.f }, { "dspFreq", 400.f },
                           { "phsOn", 1.f }, { "phsMode", 1.f }, { "phsRate", 0.12f }, { "phsFb", 0.8f }, { "phsMix", 0.8f },
                           { "spOn", 1.f }, { "spMode", 1.f }, { "spMix", 0.3f }, { "spSize", 0.6f }, { "spLow", 350.f }, { "spHigh", 7000.f },
                           { "ottOn", 1.f }, { "ottDepth", 0.6f } } },
        { "Delay Stabs", { { "distMode", 1.f }, { "distDrive", 18.f },
                           { "gateOn", 1.f }, { "gatePattern", 1.f }, { "gateLen", 0.4f }, { "gatePunch", 0.8f },
                           { "spOn", 1.f }, { "spMode", 0.f }, { "spTime", 1.f }, { "spMix", 0.35f }, { "spSize", 0.5f }, { "spLow", 400.f },
                           { "ottOn", 1.f }, { "ottDepth", 0.6f } } },

        // ---- Drums + gun layers
        { "Halftime Kit + Wub", { { "distMode", 0.f }, { "distDrive", 16.f },
                                  { "filtOn", 1.f }, { "filtCutoff", 280.f }, { "filtReso", 0.6f }, { "filtLfo", 0.7f },
                                  { "lfoRate", 4.f }, { "lfoShape", 0.f },
                                  { "drOn", 1.f }, { "drKPat", 0.f }, { "drSPat", 0.f }, { "drHPat", 0.f }, { "drClip", 0.3f },
                                  { "dtOn", 1.f }, { "dtDuck", 0.5f }, { "ottOn", 1.f }, { "ottDepth", 0.5f } } },
        { "Tearout Kit + Gun", { { "distMode", 7.f }, { "distDrive", 24.f },
                                 { "combOn", 1.f }, { "combFreq", 180.f }, { "combFb", 0.88f }, { "combMix", 0.5f },
                                 { "drOn", 1.f }, { "drKPat", 7.f }, { "drSPat", 1.f }, { "drHPat", 3.f }, { "drClip", 0.5f }, { "drKnee", 0.2f },
                                 { "gsOn", 1.f }, { "gsTrig", 0.f }, { "gunLevel", 0.6f }, { "gsHigh", 0.6f }, { "gsHighTune", 3200.f },
                                 { "gatePattern", 9.f }, { "ottOn", 1.f }, { "ottDepth", 0.8f } } },
        { "Four-Layer Gun", { { "distMode", 1.f }, { "distDrive", 18.f },
                              { "gsOn", 1.f }, { "gsTrig", 3.f }, { "gunLevel", 0.8f },
                              { "gsCrack", 0.9f }, { "gunTone", 2500.f }, { "gsCrackDec", 10.f },
                              { "gsBody", 1.0f }, { "gsPitch", 70.f }, { "gsDrop", 0.8f }, { "gunDecay", 150.f }, { "gsMetal", 0.4f },
                              { "gsTail", 0.6f }, { "gsTailTone", 900.f }, { "gsTailDec", 300.f }, { "gsTailRing", 0.5f },
                              { "gsHigh", 0.7f }, { "gsHighTune", 4000.f }, { "gsHighSweep", 0.9f }, { "gsHighDec", 90.f },
                              { "ottOn", 1.f }, { "ottDepth", 0.6f } } },

        // ---- Chorus / macros
        { "Ensemble Wide Growl", { { "distMode", 6.f }, { "distDrive", 20.f },
                                   { "fmtOn", 1.f }, { "fmtLfo", 0.8f }, { "fmtMix", 0.7f },
                                   { "lfoRate", 5.f }, { "lfoShape", 7.f },
                                   { "chOn", 1.f }, { "chVoices", 2.f }, { "chDetune", 0.5f }, { "chRate", 0.4f }, { "chSpread", 1.0f }, { "chMix", 0.6f },
                                   { "subOn", 1.f }, { "ottOn", 1.f }, { "ottDepth", 0.7f } } },
        { "Macro Playground", { { "distMode", 7.f }, { "distDrive", 12.f },
                                { "combOn", 1.f }, { "combFreq", 160.f }, { "combFb", 0.8f }, { "combMix", 0.4f },
                                { "filtOn", 1.f }, { "filtCutoff", 350.f }, { "filtReso", 0.45f }, { "filtLfo", 0.5f },
                                { "lfoRate", 4.f }, { "lfoShape", 0.f },
                                { "spOn", 1.f }, { "spMode", 1.f }, { "spMix", 0.0f }, { "spSize", 0.6f },
                                { "dtOn", 1.f }, { "ottOn", 1.f }, { "ottDepth", 0.3f } } },

        // ---- Modulation (mod matrix, step sequencer, envelope, random)
        { "Seq: Riddim Cutoff Steps", { { "distMode", 7.0f }, { "distDrive", 18.0f }, { "filtOn", 1.0f }, { "filtCutoff", 260.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.0f }, { "seqRate", 6.0f }, { "seqGlide", 0.12f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "subOn", 1.0f }, { "m1Src", 3.0f }, { "m1Dst", 15.0f }, { "m1Amt", 0.38f }, { "seq1", 1.0f }, { "seq2", 0.0f }, { "seq3", 0.6f }, { "seq4", 0.0f }, { "seq5", 0.85f }, { "seq6", 0.0f }, { "seq7", 0.35f }, { "seq8", 0.0f }, { "seq9", 1.0f }, { "seq10", 0.0f }, { "seq11", 0.7f }, { "seq12", 0.0f }, { "seq13", 0.9f }, { "seq14", 0.25f }, { "seq15", 0.5f }, { "seq16", 0.0f } } },
        { "Seq: Vowel Sequencer", { { "distMode", 3.0f }, { "distDrive", 14.0f }, { "fmtOn", 1.0f }, { "fmtVowel", 0.0f }, { "fmtLfo", 0.0f }, { "fmtReso", 0.65f }, { "fmtMix", 0.85f }, { "seqRate", 4.0f }, { "seqGlide", 0.3f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "m1Src", 3.0f }, { "m1Dst", 12.0f }, { "m1Amt", 1.0f }, { "seq1", 0.0f }, { "seq2", 0.25f }, { "seq3", 0.5f }, { "seq4", 0.75f }, { "seq5", 1.0f }, { "seq6", 0.75f }, { "seq7", 0.5f }, { "seq8", 0.25f }, { "seq9", 0.0f }, { "seq10", 0.5f }, { "seq11", 1.0f }, { "seq12", 0.5f }, { "seq13", 0.2f }, { "seq14", 0.8f }, { "seq15", 0.4f }, { "seq16", 0.6f } } },
        { "Seq: Comb Melody", { { "distMode", 6.0f }, { "distDrive", 20.0f }, { "combOn", 1.0f }, { "combFreq", 110.0f }, { "combFb", 0.88f }, { "combMix", 0.6f }, { "seqRate", 6.0f }, { "seqGlide", 0.05f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "subOn", 1.0f }, { "m1Src", 3.0f }, { "m1Dst", 8.0f }, { "m1Amt", 0.45f }, { "seq1", 0.0f }, { "seq2", 0.0f }, { "seq3", 0.58f }, { "seq4", 0.58f }, { "seq5", 0.42f }, { "seq6", 0.42f }, { "seq7", 0.33f }, { "seq8", 0.33f }, { "seq9", 0.0f }, { "seq10", 0.0f }, { "seq11", 0.58f }, { "seq12", 0.75f }, { "seq13", 0.67f }, { "seq14", 0.58f }, { "seq15", 0.42f }, { "seq16", 0.33f } } },
        { "Seq: Drive Stutter", { { "distMode", 1.0f }, { "distDrive", 10.0f }, { "gateOn", 1.0f }, { "gatePattern", 0.0f }, { "gateLen", 0.7f }, { "gatePunch", 0.6f }, { "seqRate", 6.0f }, { "seqGlide", 0.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "m1Src", 3.0f }, { "m1Dst", 1.0f }, { "m1Amt", 0.5f }, { "m2Src", 3.0f }, { "m2Dst", 22.0f }, { "m2Amt", -0.4f }, { "seq1", 1.0f }, { "seq2", 0.8f }, { "seq3", 0.6f }, { "seq4", 0.4f }, { "seq5", 1.0f }, { "seq6", 0.0f }, { "seq7", 1.0f }, { "seq8", 0.0f }, { "seq9", 0.9f }, { "seq10", 0.7f }, { "seq11", 0.5f }, { "seq12", 0.3f }, { "seq13", 1.0f }, { "seq14", 1.0f }, { "seq15", 0.0f }, { "seq16", 0.5f } } },
        { "Seq: Pitch Steps", { { "distMode", 7.0f }, { "distDrive", 18.0f }, { "filtOn", 1.0f }, { "filtCutoff", 260.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.5f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f }, { "pbOn", 1.0f }, { "pbMode", 0.0f }, { "pbBend", 0.0f }, { "seqRate", 5.0f }, { "seqGlide", 0.08f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "m1Src", 3.0f }, { "m1Dst", 25.0f }, { "m1Amt", 0.5f }, { "seq1", 0.5f }, { "seq2", 0.5f }, { "seq3", 0.5f }, { "seq4", 0.5f }, { "seq5", 0.25f }, { "seq6", 0.25f }, { "seq7", 0.5f }, { "seq8", 0.5f }, { "seq9", 0.5f }, { "seq10", 0.5f }, { "seq11", 0.75f }, { "seq12", 0.75f }, { "seq13", 0.5f }, { "seq14", 0.5f }, { "seq15", 0.375f }, { "seq16", 0.375f } } },
        { "Seq: Gun Accents", { { "distMode", 1.0f }, { "distDrive", 16.0f }, { "gsOn", 1.0f }, { "gsTrig", 5.0f }, { "gunLevel", 0.1f }, { "gsHigh", 0.5f }, { "gsHighTune", 3000.0f }, { "seqRate", 6.0f }, { "seqGlide", 0.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "m1Src", 3.0f }, { "m1Dst", 24.0f }, { "m1Amt", 0.8f }, { "seq1", 1.0f }, { "seq2", 0.0f }, { "seq3", 0.0f }, { "seq4", 0.7f }, { "seq5", 0.0f }, { "seq6", 0.0f }, { "seq7", 1.0f }, { "seq8", 0.0f }, { "seq9", 0.0f }, { "seq10", 0.8f }, { "seq11", 0.0f }, { "seq12", 1.0f }, { "seq13", 0.0f }, { "seq14", 0.0f }, { "seq15", 0.6f }, { "seq16", 0.0f } } },
        { "Seq: Formant Shifter", { { "distMode", 6.0f }, { "distDrive", 18.0f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.6f }, { "fmtMix", 0.8f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f }, { "seqRate", 5.0f }, { "seqGlide", 0.2f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "m1Src", 3.0f }, { "m1Dst", 13.0f }, { "m1Amt", 0.6f }, { "seq1", 0.5f }, { "seq2", 0.7f }, { "seq3", 0.3f }, { "seq4", 0.9f }, { "seq5", 0.5f }, { "seq6", 0.1f }, { "seq7", 0.8f }, { "seq8", 0.4f }, { "seq9", 0.5f }, { "seq10", 0.7f }, { "seq11", 0.3f }, { "seq12", 1.0f }, { "seq13", 0.5f }, { "seq14", 0.2f }, { "seq15", 0.9f }, { "seq16", 0.6f } } },
        { "Seq: Bit Glitch", { { "distMode", 4.0f }, { "distDrive", 12.0f }, { "distMix", 0.9f }, { "filtOn", 1.0f }, { "filtCutoff", 260.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.0f }, { "seqRate", 7.0f }, { "seqGlide", 0.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "m1Src", 3.0f }, { "m1Dst", 1.0f }, { "m1Amt", 0.55f }, { "m2Src", 3.0f }, { "m2Dst", 15.0f }, { "m2Amt", 0.25f }, { "seq1", 1.0f }, { "seq2", 0.8f }, { "seq3", 0.6f }, { "seq4", 0.4f }, { "seq5", 1.0f }, { "seq6", 0.0f }, { "seq7", 1.0f }, { "seq8", 0.0f }, { "seq9", 0.9f }, { "seq10", 0.7f }, { "seq11", 0.5f }, { "seq12", 0.3f }, { "seq13", 1.0f }, { "seq14", 1.0f }, { "seq15", 0.0f }, { "seq16", 0.5f } } },
        { "Env: Talking Growl", { { "distMode", 6.0f }, { "distDrive", 20.0f }, { "fmtOn", 1.0f }, { "fmtVowel", 0.0f }, { "fmtLfo", 0.0f }, { "fmtMix", 0.8f }, { "filtOn", 1.0f }, { "filtCutoff", 500.0f }, { "filtReso", 0.5f }, { "filtLfo", 0.0f }, { "envAtt", 4.0f }, { "envRel", 140.0f }, { "envGain", 8.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "m1Src", 4.0f }, { "m1Dst", 12.0f }, { "m1Amt", 0.8f }, { "m2Src", 4.0f }, { "m2Dst", 15.0f }, { "m2Amt", 0.3f } } },
        { "Env: Dynamic Comb", { { "distMode", 7.0f }, { "distDrive", 22.0f }, { "combOn", 1.0f }, { "combFreq", 160.0f }, { "combFb", 0.7f }, { "combMix", 0.2f }, { "envAtt", 2.0f }, { "envRel", 90.0f }, { "envGain", 6.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "m1Src", 4.0f }, { "m1Dst", 10.0f }, { "m1Amt", 0.25f }, { "m2Src", 4.0f }, { "m2Dst", 11.0f }, { "m2Amt", 0.5f } } },
        { "Env: Ducked Space", { { "distMode", 0.0f }, { "distDrive", 14.0f }, { "filtOn", 1.0f }, { "filtCutoff", 260.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.6f }, { "lfoRate", 4.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.45f }, { "spSize", 0.7f }, { "envAtt", 2.0f }, { "envRel", 250.0f }, { "envGain", 10.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "m1Src", 4.0f }, { "m1Dst", 32.0f }, { "m1Amt", -0.45f } } },
        { "Random: Glitch Riddim", { { "distMode", 7.0f }, { "distDrive", 20.0f }, { "filtOn", 1.0f }, { "filtCutoff", 260.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.0f }, { "dspOn", 1.0f }, { "dspAmount", 16.0f }, { "dspFreq", 400.0f }, { "rndRate", 6.0f }, { "rndSmooth", 0.1f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "m1Src", 5.0f }, { "m1Dst", 15.0f }, { "m1Amt", 0.35f }, { "m2Src", 5.0f }, { "m2Dst", 7.0f }, { "m2Amt", 0.3f } } },
        { "Random: Drifting Wonk", { { "distMode", 3.0f }, { "distDrive", 12.0f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.7f }, { "fmtMix", 0.8f }, { "combOn", 1.0f }, { "combFreq", 200.0f }, { "combFb", 0.75f }, { "combMix", 0.35f }, { "lfoRate", 3.0f }, { "lfoShape", 6.0f }, { "rndRate", 2.0f }, { "rndSmooth", 0.8f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "m1Src", 5.0f }, { "m1Dst", 13.0f }, { "m1Amt", 0.3f }, { "m2Src", 5.0f }, { "m2Dst", 8.0f }, { "m2Amt", 0.2f } } },
        { "LFO: Freaky Sweep", { { "distMode", 6.0f }, { "distDrive", 20.0f }, { "fkOn", 1.0f }, { "fkShape", 1.0f }, { "fkDepth", 0.9f }, { "fkShift", 1.5f }, { "lfoRate", 4.0f }, { "lfoShape", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "m1Src", 1.0f }, { "m1Dst", 26.0f }, { "m1Amt", 0.35f }, { "m2Src", 2.0f }, { "m2Dst", 27.0f }, { "m2Amt", -0.3f } } },
        { "Gate: Phaser Chop", { { "distMode", 7.0f }, { "distDrive", 18.0f }, { "gateOn", 1.0f }, { "gatePattern", 3.0f }, { "gateLen", 0.8f }, { "gatePunch", 0.6f }, { "phsOn", 1.0f }, { "phsMode", 1.0f }, { "phsRate", 0.1f }, { "phsFb", 0.8f }, { "phsMix", 0.8f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "m1Src", 6.0f }, { "m1Dst", 18.0f }, { "m1Amt", 0.4f } } },
        { "Macro: One-Knob Drop", { { "distMode", 7.0f }, { "distDrive", 14.0f }, { "combOn", 1.0f }, { "combFreq", 150.0f }, { "combFb", 0.85f }, { "combMix", 0.0f }, { "dspOn", 1.0f }, { "dspAmount", 0.0f }, { "dspFreq", 380.0f }, { "filtOn", 1.0f }, { "filtCutoff", 260.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.6f }, { "lfoRate", 4.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.3f }, { "m1Src", 8.0f }, { "m1Dst", 11.0f }, { "m1Amt", 0.6f }, { "m2Src", 8.0f }, { "m2Dst", 6.0f }, { "m2Amt", 0.6f }, { "m3Src", 8.0f }, { "m3Dst", 15.0f }, { "m3Amt", 0.3f }, { "m4Src", 8.0f }, { "m4Dst", 21.0f }, { "m4Amt", 0.5f } } },
        { "Riser: Everything Builds", { { "distMode", 7.0f }, { "distDrive", 14.0f }, { "combOn", 1.0f }, { "combFreq", 180.0f }, { "combFb", 0.7f }, { "combMix", 0.4f }, { "phsOn", 1.0f }, { "phsMode", 1.0f }, { "phsRate", 0.15f }, { "phsFb", 0.7f }, { "phsMix", 0.0f }, { "riseOn", 1.0f }, { "riseAuto", 3.0f }, { "riseAmt", 1.0f }, { "riseNoise", 0.6f }, { "riseFilter", 0.6f }, { "riseStutter", 0.5f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "m1Src", 7.0f }, { "m1Dst", 1.0f }, { "m1Amt", 0.3f }, { "m2Src", 7.0f }, { "m2Dst", 10.0f }, { "m2Amt", 0.25f }, { "m3Src", 7.0f }, { "m3Dst", 20.0f }, { "m3Amt", 0.8f }, { "m4Src", 7.0f }, { "m4Dst", 34.0f }, { "m4Amt", 0.3f } } },
        { "Tearout Mod Matrix", { { "distMode", 7.0f }, { "distDrive", 22.0f }, { "combOn", 1.0f }, { "combFreq", 170.0f }, { "combFb", 0.88f }, { "combMix", 0.55f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.3f }, { "fmtMix", 0.6f }, { "filtOn", 1.0f }, { "filtCutoff", 900.0f }, { "filtReso", 0.5f }, { "filtLfo", 0.0f }, { "filtType", 1.0f }, { "lfoRate", 6.0f }, { "lfoShape", 6.0f }, { "seqRate", 6.0f }, { "seqGlide", 0.1f }, { "rndRate", 5.0f }, { "rndSmooth", 0.3f }, { "envAtt", 3.0f }, { "envRel", 100.0f }, { "envGain", 6.0f }, { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.9f }, { "m1Src", 1.0f }, { "m1Dst", 8.0f }, { "m1Amt", 0.2f }, { "m2Src", 3.0f }, { "m2Dst", 15.0f }, { "m2Amt", 0.3f }, { "m3Src", 4.0f }, { "m3Dst", 1.0f }, { "m3Amt", 0.25f }, { "m4Src", 5.0f }, { "m4Dst", 13.0f }, { "m4Amt", 0.25f }, { "seq1", 1.0f }, { "seq2", 0.0f }, { "seq3", 0.6f }, { "seq4", 0.0f }, { "seq5", 0.85f }, { "seq6", 0.0f }, { "seq7", 0.35f }, { "seq8", 0.0f }, { "seq9", 1.0f }, { "seq10", 0.0f }, { "seq11", 0.7f }, { "seq12", 0.0f }, { "seq13", 0.9f }, { "seq14", 0.25f }, { "seq15", 0.5f }, { "seq16", 0.0f } } },
        { "Wide Movement", { { "distMode", 0.0f }, { "distDrive", 14.0f }, { "filtOn", 1.0f }, { "filtCutoff", 260.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.6f }, { "lfoRate", 4.0f }, { "chOn", 1.0f }, { "chVoices", 2.0f }, { "chMix", 0.3f }, { "lfo2Rate", 1.0f }, { "lfo2Shape", 0.0f }, { "rndRate", 4.0f }, { "rndSmooth", 0.6f }, { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "m1Src", 2.0f }, { "m1Dst", 34.0f }, { "m1Amt", 0.4f }, { "m2Src", 5.0f }, { "m2Dst", 31.0f }, { "m2Amt", 0.35f } } },
        { "Liquid Smear Steps", { { "distMode", 3.0f }, { "distDrive", 12.0f }, { "dnOn", 1.0f }, { "dnSmear", 0.4f }, { "dnBlur", 0.2f }, { "filtOn", 1.0f }, { "filtCutoff", 260.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.4f }, { "lfoRate", 4.0f }, { "seqRate", 5.0f }, { "seqGlide", 0.25f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "m1Src", 1.0f }, { "m1Dst", 29.0f }, { "m1Amt", 0.4f }, { "m2Src", 3.0f }, { "m2Dst", 15.0f }, { "m2Amt", 0.3f }, { "m3Src", 3.0f }, { "m3Dst", 28.0f }, { "m3Amt", 0.3f }, { "seq1", 0.0f }, { "seq2", 0.25f }, { "seq3", 0.5f }, { "seq4", 0.75f }, { "seq5", 1.0f }, { "seq6", 0.75f }, { "seq7", 0.5f }, { "seq8", 0.25f }, { "seq9", 0.0f }, { "seq10", 0.5f }, { "seq11", 1.0f }, { "seq12", 0.5f }, { "seq13", 0.2f }, { "seq14", 0.8f }, { "seq15", 0.4f }, { "seq16", 0.6f } } },

        // ---- Build-ups and drops
        { "Build & Drop: Riddim 8 Bars", { { "distMode", 7.0f }, { "distDrive", 18.0f }, { "filtOn", 1.0f }, { "filtCutoff", 260.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.65f }, { "lfoRate", 4.0f }, { "lfoShape", 0.0f }, { "riseOn", 1.0f }, { "riseAuto", 4.0f }, { "riseAmt", 1.0f }, { "risePitch", 12.0f }, { "riseNoise", 0.7f }, { "riseTone", 0.2f }, { "riseFilter", 0.7f }, { "riseStutter", 0.6f }, { "riseWash", 0.5f }, { "riseWidth", 0.4f }, { "riseImpact", 0.8f }, { "riseCurve", 1.6f }, { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "m1Src", 7.0f }, { "m1Dst", 15.0f }, { "m1Amt", 0.3f } } },
        { "Build & Drop: Tearout 4 Bars", { { "distMode", 6.0f }, { "distDrive", 22.0f }, { "combOn", 1.0f }, { "combFreq", 170.0f }, { "combFb", 0.8f }, { "combMix", 0.5f }, { "riseOn", 1.0f }, { "riseAuto", 3.0f }, { "riseAmt", 1.0f }, { "risePitch", 7.0f }, { "riseNoise", 0.6f }, { "riseFilter", 0.6f }, { "riseStutter", 1.0f }, { "riseWash", 0.3f }, { "riseImpact", 1.0f }, { "riseCurve", 2.0f }, { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.9f }, { "m1Src", 7.0f }, { "m1Dst", 10.0f }, { "m1Amt", 0.2f }, { "m2Src", 7.0f }, { "m2Dst", 1.0f }, { "m2Amt", 0.25f } } },
        { "Build & Drop: Halftime Slam 4 Bars", { { "distMode", 0.0f }, { "distDrive", 16.0f }, { "gateOn", 1.0f }, { "gatePattern", 6.0f }, { "gateLen", 1.0f }, { "gatePunch", 1.0f }, { "riseOn", 1.0f }, { "riseAuto", 3.0f }, { "riseAmt", 1.0f }, { "risePitch", 5.0f }, { "riseNoise", 0.8f }, { "riseFilter", 0.8f }, { "riseStutter", 0.7f }, { "riseWash", 0.6f }, { "riseImpact", 1.0f }, { "dtOn", 1.0f }, { "dtSlam", 5.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f } } },
        { "Build & Drop: Wonky 8 Bars", { { "distMode", 3.0f }, { "distDrive", 12.0f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.6f }, { "fmtMix", 0.85f }, { "lfoRate", 3.0f }, { "lfoShape", 6.0f }, { "riseOn", 1.0f }, { "riseAuto", 4.0f }, { "riseAmt", 1.0f }, { "risePitch", 12.0f }, { "riseNoise", 0.5f }, { "riseTone", 0.4f }, { "riseFilter", 0.5f }, { "riseStutter", 0.4f }, { "riseWash", 0.5f }, { "riseWidth", 0.5f }, { "riseImpact", 0.7f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "m1Src", 7.0f }, { "m1Dst", 12.0f }, { "m1Amt", 0.6f }, { "m2Src", 7.0f }, { "m2Dst", 13.0f }, { "m2Amt", 0.3f } } },
        { "Build & Drop: Gun Barrage 4 Bars", { { "distMode", 1.0f }, { "distDrive", 18.0f }, { "gsOn", 1.0f }, { "gsTrig", 5.0f }, { "gunLevel", 0.0f }, { "gsHigh", 0.6f }, { "gsHighTune", 3200.0f }, { "riseOn", 1.0f }, { "riseAuto", 3.0f }, { "riseAmt", 1.0f }, { "risePitch", 7.0f }, { "riseNoise", 0.6f }, { "riseFilter", 0.7f }, { "riseStutter", 0.5f }, { "riseImpact", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "m1Src", 7.0f }, { "m1Dst", 24.0f }, { "m1Amt", 0.9f } } },
        { "Riser: Pitch Climb 2 Bars", { { "distMode", 0.0f }, { "distDrive", 12.0f }, { "riseOn", 1.0f }, { "riseAuto", 2.0f }, { "riseAmt", 1.0f }, { "risePitch", 24.0f }, { "riseNoise", 0.5f }, { "riseFilter", 0.6f }, { "riseCurve", 1.3f }, { "riseImpact", 0.6f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f } } },
        { "Riser: Washout 8 Bars", { { "distMode", 0.0f }, { "distDrive", 10.0f }, { "filtOn", 1.0f }, { "filtCutoff", 260.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.65f }, { "lfoRate", 4.0f }, { "lfoShape", 0.0f }, { "riseOn", 1.0f }, { "riseAuto", 4.0f }, { "riseAmt", 1.0f }, { "riseNoise", 0.6f }, { "riseFilter", 0.8f }, { "riseWash", 1.0f }, { "riseWidth", 1.0f }, { "riseCurve", 1.8f }, { "riseImpact", 0.5f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f } } },
        { "Riser: Snare-Roll Stutter 4 Bars", { { "distMode", 1.0f }, { "distDrive", 14.0f }, { "riseOn", 1.0f }, { "riseAuto", 3.0f }, { "riseAmt", 1.0f }, { "riseNoise", 0.85f }, { "riseTone", 0.2f }, { "riseFilter", 0.5f }, { "riseStutter", 1.0f }, { "riseCurve", 2.2f }, { "riseImpact", 0.9f }, { "riseWash", 0.25f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f } } },
        { "Riser: Siren Build 16 Bars", { { "distMode", 6.0f }, { "distDrive", 14.0f }, { "riseOn", 1.0f }, { "riseAuto", 5.0f }, { "riseAmt", 1.0f }, { "risePitch", 12.0f }, { "riseNoise", 0.4f }, { "riseTone", 1.0f }, { "riseFilter", 0.6f }, { "riseStutter", 0.3f }, { "riseWash", 0.4f }, { "riseWidth", 0.6f }, { "riseImpact", 0.8f }, { "phsOn", 1.0f }, { "phsMode", 1.0f }, { "phsRate", 0.2f }, { "phsFb", 0.7f }, { "phsMix", 0.5f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f } } },
        { "Riser: Downlifter Impact (Manual)", { { "distMode", 0.0f }, { "distDrive", 12.0f }, { "riseOn", 1.0f }, { "riseAuto", 0.0f }, { "riseAmt", 0.0f }, { "risePitch", 12.0f }, { "riseNoise", 0.7f }, { "riseFilter", 0.7f }, { "riseStutter", 0.5f }, { "riseWash", 0.5f }, { "riseImpact", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f } } },

        // ---- Heavy bass (sub octave, weight, thump)
        { "Heavy: Sub Octave Riddim", { { "distMode", 7.0f }, { "distDrive", 18.0f }, { "filtOn", 1.0f }, { "filtCutoff", 280.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.65f }, { "lfoRate", 4.0f }, { "lfoShape", 0.0f }, { "dtOn", 1.0f }, { "subOn", 1.0f }, { "subFreq", 90.0f }, { "dtOct", 0.7f }, { "dtWeight", 0.3f }, { "dtSlam", 4.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f } } },
        { "Heavy: Weighted Tearout", { { "distMode", 6.0f }, { "distDrive", 26.0f }, { "combOn", 1.0f }, { "combFreq", 160.0f }, { "combFb", 0.88f }, { "combMix", 0.55f }, { "lfoRate", 6.0f }, { "lfoShape", 6.0f }, { "dtOn", 1.0f }, { "subOn", 1.0f }, { "subFreq", 90.0f }, { "dtWeight", 0.8f }, { "dtThump", 0.4f }, { "dtOct", 0.3f }, { "dtSlam", 6.0f }, { "dtGrowl", 3.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.9f } } },
        { "Heavy: Thump Halftime", { { "distMode", 1.0f }, { "distDrive", 18.0f }, { "gateOn", 1.0f }, { "gatePattern", 6.0f }, { "gateLen", 1.0f }, { "gatePunch", 0.8f }, { "dtOn", 1.0f }, { "subOn", 1.0f }, { "subFreq", 90.0f }, { "dtThump", 1.0f }, { "dtOct", 0.5f }, { "dtWeight", 0.4f }, { "dtSlam", 5.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f } } },
        { "Heavy: Massive Wub", { { "distMode", 0.0f }, { "distDrive", 16.0f }, { "filtOn", 1.0f }, { "filtCutoff", 180.0f }, { "filtReso", 0.7f }, { "filtLfo", 0.8f }, { "filtDrive", 8.0f }, { "lfoRate", 3.0f }, { "lfoShape", 1.0f }, { "lfoSmooth", 10.0f }, { "dtOn", 1.0f }, { "subOn", 1.0f }, { "subFreq", 90.0f }, { "dtOct", 0.9f }, { "dtWeight", 0.6f }, { "dtThump", 0.3f }, { "dtBody", 3.0f }, { "dtSlam", 5.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.5f } } },
        { "Heavy: 808 Weight", { { "distMode", 3.0f }, { "distDrive", 10.0f }, { "dtOn", 1.0f }, { "subOn", 1.0f }, { "subFreq", 90.0f }, { "dtFocus", 80.0f }, { "dtOct", 0.6f }, { "dtWeight", 0.9f }, { "dtThump", 0.6f }, { "dtBody", 2.0f }, { "dtSlam", 4.0f }, { "clip", 1.0f } } },
        { "Heavy: Ground Shaker", { { "distMode", 7.0f }, { "distDrive", 22.0f }, { "dspOn", 1.0f }, { "dspAmount", 14.0f }, { "dspFreq", 350.0f }, { "filtOn", 1.0f }, { "filtType", 1.0f }, { "filtCutoff", 700.0f }, { "filtReso", 0.5f }, { "filtLfo", 0.6f }, { "lfoPattern", 1.0f }, { "lfoShape", 7.0f }, { "dtOn", 1.0f }, { "subOn", 1.0f }, { "subFreq", 90.0f }, { "dtOct", 1.0f }, { "dtWeight", 0.7f }, { "dtThump", 0.7f }, { "dtSlam", 8.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.8f } } },
        // ---- Drunk, wobbles, chillstep, flowing
        { "Drunk: Wandering Filter", { { "distMode", 0.0f }, { "distDrive", 12.0f }, { "filtOn", 1.0f }, { "filtCutoff", 500.0f }, { "filtReso", 0.55f }, { "filtLfo", 0.2f }, { "lfoRate", 4.0f }, { "drkRate", 1.5f }, { "drkStep", 0.5f }, { "m1Src", 15.0f }, { "m1Dst", 15.0f }, { "m1Amt", 0.35f }, { "subOn", 1.0f } } },
        { "Drunk: Tipsy Vowels", { { "distMode", 3.0f }, { "distDrive", 14.0f }, { "fmtOn", 1.0f }, { "fmtMix", 0.85f }, { "fmtLfo", 0.1f }, { "fmtReso", 0.6f }, { "drkRate", 2.5f }, { "drkStep", 0.6f }, { "m1Src", 15.0f }, { "m1Dst", 12.0f }, { "m1Amt", 0.7f }, { "subOn", 1.0f } } },
        { "Drunk: Stumbling Wub", { { "distMode", 0.0f }, { "distDrive", 16.0f }, { "filtOn", 1.0f }, { "filtCutoff", 300.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.6f }, { "lfoRate", 4.0f }, { "drkRate", 4.0f }, { "drkStep", 0.5f }, { "m1Src", 15.0f }, { "m1Dst", 15.0f }, { "m1Amt", 0.25f }, { "m2Src", 15.0f }, { "m2Dst", 1.0f }, { "m2Amt", 0.3f }, { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.5f } } },
        { "Drunk: Swaying Stereo", { { "distDrive", 10.0f }, { "apOn", 1.0f }, { "apMode", 0.0f }, { "apRate", 1.0f }, { "apDepth", 0.3f }, { "chOn", 1.0f }, { "chMix", 0.3f }, { "drkRate", 0.6f }, { "drkStep", 0.4f }, { "m1Src", 15.0f }, { "m1Dst", 34.0f }, { "m1Amt", 0.35f }, { "m2Src", 15.0f }, { "m2Dst", 54.0f }, { "m2Amt", 0.4f }, { "subOn", 1.0f } } },
        { "Drunk: Lazy Comb Drift", { { "distMode", 6.0f }, { "distDrive", 14.0f }, { "combOn", 1.0f }, { "combFreq", 140.0f }, { "combFb", 0.8f }, { "combMix", 0.45f }, { "combDamp", 0.5f }, { "drkRate", 0.8f }, { "drkStep", 0.35f }, { "m1Src", 15.0f }, { "m1Dst", 8.0f }, { "m1Amt", 0.2f }, { "m2Src", 15.0f }, { "m2Dst", 9.0f }, { "m2Amt", -0.2f }, { "subOn", 1.0f } } },
        { "Drunk: Wobbly Phaser", { { "distDrive", 10.0f }, { "phsOn", 1.0f }, { "phsMode", 0.0f }, { "phsRate", 0.2f }, { "phsFb", 0.7f }, { "phsMix", 0.6f }, { "drkRate", 1.2f }, { "drkStep", 0.5f }, { "m1Src", 15.0f }, { "m1Dst", 18.0f }, { "m1Amt", 0.4f }, { "subOn", 1.0f } } },
        { "Drunk: Grain Haze", { { "distDrive", 8.0f }, { "scOn", 1.0f }, { "scSize", 160.0f }, { "scDensity", 22.0f }, { "scSpray", 300.0f }, { "scMix", 0.5f }, { "drkRate", 0.5f }, { "drkStep", 0.5f }, { "m1Src", 15.0f }, { "m1Dst", 49.0f }, { "m1Amt", 0.2f }, { "m2Src", 15.0f }, { "m2Dst", 47.0f }, { "m2Amt", 0.3f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.25f }, { "spSize", 0.7f } } },
        { "Drunk: Tape Wander", { { "distDrive", 8.0f }, { "tpOn", 1.0f }, { "tpWarble", 0.4f }, { "tpFlutter", 0.2f }, { "tpDrive", 0.4f }, { "tpHiss", 0.08f }, { "filtOn", 1.0f }, { "filtCutoff", 1800.0f }, { "filtLfo", 0.0f }, { "drkRate", 0.3f }, { "drkStep", 0.6f }, { "m1Src", 15.0f }, { "m1Dst", 30.0f }, { "m1Amt", 0.4f }, { "m2Src", 15.0f }, { "m2Dst", 15.0f }, { "m2Amt", 0.2f } } },
        { "Wobble: Classic 1/8", { { "distMode", 0.0f }, { "distDrive", 16.0f }, { "filtOn", 1.0f }, { "filtCutoff", 200.0f }, { "filtReso", 0.65f }, { "filtLfo", 0.8f }, { "filtDrive", 6.0f }, { "lfoRate", 4.0f }, { "lfoShape", 0.0f }, { "lfoSmooth", 8.0f }, { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.5f } } },
        { "Wobble: Triplet Growl", { { "distMode", 6.0f }, { "distDrive", 20.0f }, { "filtOn", 1.0f }, { "filtType", 1.0f }, { "filtCutoff", 500.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.7f }, { "lfoRate", 5.0f }, { "lfoShape", 7.0f }, { "fmtOn", 1.0f }, { "fmtMix", 0.5f }, { "fmtLfo", 0.6f }, { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f } } },
        { "Wobble: Slow Half-Note", { { "distMode", 3.0f }, { "distDrive", 14.0f }, { "filtOn", 1.0f }, { "filtCutoff", 160.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.85f }, { "lfoRate", 1.0f }, { "lfoShape", 0.0f }, { "lfoSmooth", 12.0f }, { "chOn", 1.0f }, { "chMix", 0.2f }, { "subOn", 1.0f } } },
        { "Wobble: Square Chop", { { "distMode", 1.0f }, { "distDrive", 16.0f }, { "filtOn", 1.0f }, { "filtCutoff", 250.0f }, { "filtReso", 0.5f }, { "filtLfo", 0.75f }, { "lfoRate", 6.0f }, { "lfoShape", 4.0f }, { "lfoSmooth", 4.0f }, { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.5f } } },
        { "Wobble: Gallop", { { "distMode", 7.0f }, { "distDrive", 18.0f }, { "filtOn", 1.0f }, { "filtCutoff", 300.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.7f }, { "lfoPattern", 2.0f }, { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f } } },
        { "Wobble: Speed-Up Bar", { { "distMode", 0.0f }, { "distDrive", 16.0f }, { "filtOn", 1.0f }, { "filtCutoff", 260.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.75f }, { "lfoPattern", 4.0f }, { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.5f } } },
        { "Wobble: Wonk Walk", { { "distMode", 3.0f }, { "distDrive", 15.0f }, { "filtOn", 1.0f }, { "filtCutoff", 340.0f }, { "filtReso", 0.55f }, { "filtLfo", 0.7f }, { "lfoPattern", 8.0f }, { "lfoShape", 6.0f }, { "fmtOn", 1.0f }, { "fmtMix", 0.4f }, { "subOn", 1.0f } } },
        { "Wobble: Double LFO", { { "distMode", 7.0f }, { "distDrive", 18.0f }, { "filtOn", 1.0f }, { "filtCutoff", 280.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.6f }, { "lfoRate", 4.0f }, { "lfo2Rate", 6.0f }, { "lfo2Shape", 0.0f }, { "m2Cutoff", 0.4f }, { "m2Drive", 0.3f }, { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f } } },
        { "Wobble: Stepped Seq", { { "distMode", 0.0f }, { "distDrive", 16.0f }, { "filtOn", 1.0f }, { "filtCutoff", 300.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.5f }, { "lfoRate", 4.0f }, { "seqRate", 6.0f }, { "seqGlide", 0.15f }, { "m1Src", 3.0f }, { "m1Dst", 15.0f }, { "m1Amt", 0.35f }, { "subOn", 1.0f }, { "seq1", 1.0f }, { "seq2", 0.0f }, { "seq3", 0.6f }, { "seq4", 0.0f }, { "seq5", 1.0f }, { "seq6", 0.0f }, { "seq7", 0.8f }, { "seq8", 0.3f }, { "seq9", 1.0f }, { "seq10", 0.0f }, { "seq11", 0.5f }, { "seq12", 0.0f }, { "seq13", 0.9f }, { "seq14", 0.4f }, { "seq15", 0.7f }, { "seq16", 0.0f } } },
        { "Chill: Melancholy Wobble", { { "distMode", 0.0f }, { "distDrive", 8.0f }, { "filtOn", 1.0f }, { "filtCutoff", 600.0f }, { "filtReso", 0.4f }, { "filtLfo", 0.45f }, { "lfoRate", 2.0f }, { "lfoShape", 0.0f }, { "lfoSmooth", 20.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.35f }, { "spSize", 0.75f }, { "spLow", 300.0f }, { "spHigh", 7000.0f }, { "chOn", 1.0f }, { "chMix", 0.3f }, { "tpOn", 1.0f }, { "tpWarble", 0.25f }, { "tpHiss", 0.05f }, { "subOn", 1.0f } } },
        { "Chill: Slow Breathing Pad", { { "distDrive", 6.0f }, { "filtOn", 1.0f }, { "filtCutoff", 900.0f }, { "filtLfo", 0.3f }, { "lfoRate", 0.0f }, { "lfoShape", 1.0f }, { "scOn", 1.0f }, { "scSize", 250.0f }, { "scDensity", 20.0f }, { "scSpray", 400.0f }, { "scMix", 0.35f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.45f }, { "spSize", 0.85f }, { "spLow", 300.0f }, { "spHigh", 7000.0f }, { "chOn", 1.0f }, { "chMix", 0.4f } } },
        { "Chill: Rainy Tape", { { "distDrive", 6.0f }, { "tpOn", 1.0f }, { "tpWarble", 0.5f }, { "tpFlutter", 0.3f }, { "tpHiss", 0.25f }, { "tpAge", 0.6f }, { "tpDrive", 0.3f }, { "filtOn", 1.0f }, { "filtCutoff", 1500.0f }, { "filtLfo", 0.2f }, { "lfoRate", 1.0f }, { "spOn", 1.0f }, { "spMode", 0.0f }, { "spTime", 1.0f }, { "spMix", 0.25f }, { "spSize", 0.5f } } },
        { "Chill: Glacier Wub", { { "distMode", 3.0f }, { "distDrive", 8.0f }, { "filtOn", 1.0f }, { "filtCutoff", 400.0f }, { "filtReso", 0.5f }, { "filtLfo", 0.55f }, { "lfoRate", 1.0f }, { "lfoShape", 7.0f }, { "fmtOn", 1.0f }, { "fmtMix", 0.3f }, { "fmtVowel", 3.0f }, { "fmtLfo", 0.2f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.4f }, { "spSize", 0.8f }, { "chOn", 1.0f }, { "chMix", 0.3f }, { "subOn", 1.0f } } },
        { "Chill: Dream Shimmer", { { "distDrive", 6.0f }, { "scOn", 1.0f }, { "scPitch", 12.0f }, { "scSize", 180.0f }, { "scDensity", 18.0f }, { "scSpray", 350.0f }, { "scMix", 0.3f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.45f }, { "spSize", 0.85f }, { "chOn", 1.0f }, { "chMix", 0.35f }, { "filtOn", 1.0f }, { "filtCutoff", 3000.0f }, { "filtLfo", 0.15f }, { "lfoRate", 0.0f } } },
        { "Chill: Lo-fi Halftime", { { "distDrive", 8.0f }, { "crOn", 1.0f }, { "crRate", 12000.0f }, { "crBits", 10.0f }, { "crMix", 0.35f }, { "tpOn", 1.0f }, { "tpWarble", 0.3f }, { "tpHiss", 0.2f }, { "filtOn", 1.0f }, { "filtCutoff", 1200.0f }, { "filtLfo", 0.25f }, { "lfoRate", 2.0f }, { "drOn", 1.0f }, { "drKPat", 0.0f }, { "drSPat", 0.0f }, { "drHPat", 2.0f }, { "drClip", 0.2f }, { "drLevel", 0.55f }, { "spOn", 1.0f }, { "spMode", 2.0f }, { "spMix", 0.2f } } },
        { "Chill: Sunset Delay", { { "distDrive", 8.0f }, { "spOn", 1.0f }, { "spMode", 0.0f }, { "spTime", 1.0f }, { "spMix", 0.35f }, { "spSize", 0.6f }, { "spHigh", 5000.0f }, { "apOn", 1.0f }, { "apMode", 0.0f }, { "apRate", 1.0f }, { "apDepth", 0.35f }, { "filtOn", 1.0f }, { "filtCutoff", 1100.0f }, { "filtLfo", 0.3f }, { "lfoRate", 1.0f }, { "chOn", 1.0f }, { "chMix", 0.25f }, { "subOn", 1.0f } } },
        { "Chill: Underwater", { { "distDrive", 6.0f }, { "filtOn", 1.0f }, { "filtCutoff", 350.0f }, { "filtReso", 0.3f }, { "filtLfo", 0.25f }, { "lfoRate", 0.0f }, { "lfoShape", 0.0f }, { "phsOn", 1.0f }, { "phsMode", 0.0f }, { "phsRate", 0.1f }, { "phsFb", 0.5f }, { "phsMix", 0.4f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.4f }, { "spHigh", 3000.0f }, { "chOn", 1.0f }, { "chMix", 0.3f }, { "drkRate", 0.4f }, { "drkStep", 0.3f }, { "m1Src", 15.0f }, { "m1Dst", 15.0f }, { "m1Amt", 0.15f } } },
        { "Chill: Emotional Sub Swell", { { "distDrive", 8.0f }, { "dtOn", 1.0f }, { "subOn", 1.0f }, { "dtOct", 0.5f }, { "dtWeight", 0.2f }, { "filtOn", 1.0f }, { "filtCutoff", 500.0f }, { "filtLfo", 0.4f }, { "lfoRate", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.3f }, { "spSize", 0.7f }, { "lfo3Rate", 1.0f }, { "lfo3Shape", 0.0f }, { "m1Src", 14.0f }, { "m1Dst", 15.0f }, { "m1Amt", 0.3f } } },
        { "Chill: Soft Vowel Choir", { { "distDrive", 6.0f }, { "fmtOn", 1.0f }, { "fmtVowel", 0.0f }, { "fmtLfo", 0.35f }, { "fmtMix", 0.7f }, { "fmtReso", 0.45f }, { "lfoRate", 0.0f }, { "lfoShape", 0.0f }, { "chOn", 1.0f }, { "chVoices", 2.0f }, { "chMix", 0.45f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.45f }, { "spSize", 0.8f } } },
        { "Flow: Four-Bar Tide", { { "distDrive", 12.0f }, { "filtOn", 1.0f }, { "filtCutoff", 500.0f }, { "filtReso", 0.5f }, { "filtLfo", 0.15f }, { "lfo3Rate", 0.0f }, { "lfo3Shape", 0.0f }, { "m1Src", 14.0f }, { "m1Dst", 15.0f }, { "m1Amt", 0.45f }, { "m2Src", 14.0f }, { "m2Dst", 34.0f }, { "m2Amt", 0.3f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.25f }, { "chOn", 1.0f }, { "chMix", 0.25f }, { "subOn", 1.0f } } },
        { "Flow: River of Vowels", { { "distMode", 3.0f }, { "distDrive", 12.0f }, { "fmtOn", 1.0f }, { "fmtMix", 0.8f }, { "fmtLfo", 0.0f }, { "lfo3Rate", 1.0f }, { "lfo3Shape", 1.0f }, { "m1Src", 14.0f }, { "m1Dst", 12.0f }, { "m1Amt", 0.8f }, { "drkRate", 0.5f }, { "drkStep", 0.4f }, { "m2Src", 15.0f }, { "m2Dst", 13.0f }, { "m2Amt", 0.2f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.2f }, { "subOn", 1.0f } } },
        { "Flow: Morphing Comb", { { "distMode", 6.0f }, { "distDrive", 16.0f }, { "combOn", 1.0f }, { "combFreq", 160.0f }, { "combFb", 0.82f }, { "combMix", 0.5f }, { "lfo3Rate", 1.0f }, { "lfo3Shape", 0.0f }, { "m1Src", 14.0f }, { "m1Dst", 8.0f }, { "m1Amt", 0.3f }, { "drkRate", 0.6f }, { "drkStep", 0.4f }, { "m2Src", 15.0f }, { "m2Dst", 9.0f }, { "m2Amt", 0.25f }, { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f } } },
        { "Flow: Liquid Flanger", { { "distDrive", 10.0f }, { "phsOn", 1.0f }, { "phsMode", 1.0f }, { "phsRate", 0.08f }, { "phsFb", 0.75f }, { "phsMix", 0.5f }, { "lfo3Rate", 0.0f }, { "m1Src", 14.0f }, { "m1Dst", 18.0f }, { "m1Amt", 0.4f }, { "filtOn", 1.0f }, { "filtCutoff", 800.0f }, { "filtLfo", 0.3f }, { "lfoRate", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.2f }, { "subOn", 1.0f } } },
        { "Flow: Glide Sequence", { { "distMode", 0.0f }, { "distDrive", 14.0f }, { "filtOn", 1.0f }, { "filtCutoff", 350.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.0f }, { "seqRate", 4.0f }, { "seqGlide", 0.7f }, { "m1Src", 3.0f }, { "m1Dst", 15.0f }, { "m1Amt", 0.45f }, { "chOn", 1.0f }, { "chMix", 0.2f }, { "subOn", 1.0f }, { "seq1", 0.2f }, { "seq2", 0.4f }, { "seq3", 0.6f }, { "seq4", 0.8f }, { "seq5", 1.0f }, { "seq6", 0.8f }, { "seq7", 0.6f }, { "seq8", 0.4f }, { "seq9", 0.3f }, { "seq10", 0.5f }, { "seq11", 0.7f }, { "seq12", 0.9f }, { "seq13", 0.7f }, { "seq14", 0.5f }, { "seq15", 0.3f }, { "seq16", 0.1f } } },
        { "Flow: Evolving Grains", { { "distDrive", 8.0f }, { "scOn", 1.0f }, { "scSize", 120.0f }, { "scDensity", 30.0f }, { "scSpray", 250.0f }, { "scMix", 0.45f }, { "lfo3Rate", 0.0f }, { "m1Src", 14.0f }, { "m1Dst", 47.0f }, { "m1Amt", 0.4f }, { "drkRate", 0.4f }, { "drkStep", 0.5f }, { "m2Src", 15.0f }, { "m2Dst", 49.0f }, { "m2Amt", 0.25f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.3f } } },
        { "Flow: Breathing Width", { { "distDrive", 10.0f }, { "apOn", 1.0f }, { "apMode", 0.0f }, { "apRate", 0.0f }, { "apDepth", 0.4f }, { "apHaas", 6.0f }, { "lfo3Rate", 1.0f }, { "m1Src", 14.0f }, { "m1Dst", 34.0f }, { "m1Amt", 0.4f }, { "filtOn", 1.0f }, { "filtCutoff", 700.0f }, { "filtLfo", 0.35f }, { "lfoRate", 2.0f }, { "chOn", 1.0f }, { "chMix", 0.3f }, { "subOn", 1.0f } } },
        { "Flow: Endless Spiral", { { "distDrive", 10.0f }, { "fsOn", 1.0f }, { "fsShift", 3.0f }, { "fsFb", 0.5f }, { "fsMix", 0.45f }, { "fsSpread", 0.2f }, { "filtOn", 1.0f }, { "filtCutoff", 900.0f }, { "filtLfo", 0.3f }, { "lfoRate", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.3f }, { "subOn", 1.0f } } },
        // ---- Loop page, LFO 3 / Drunk, instruments
        { "Loop: Beat 4 Repeat", { { "distMode", 7.0f }, { "distDrive", 16.0f }, { "filtOn", 1.0f }, { "filtCutoff", 420.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.6f }, { "lfoRate", 4.0f }, { "lpOn", 1.0f }, { "lpTrig", 3.0f }, { "lpLen", 1.0f }, { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f } } },
        { "Loop: 2-Bar Fill Stutter", { { "distMode", 7.0f }, { "distDrive", 18.0f }, { "combOn", 1.0f }, { "combFreq", 170.0f }, { "combFb", 0.8f }, { "combMix", 0.4f }, { "lpOn", 1.0f }, { "lpTrig", 1.0f }, { "lpLen", 0.0f }, { "lpFade", 0.2f }, { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f } } },
        { "Loop: Reverse Bar 4", { { "distMode", 3.0f }, { "distDrive", 12.0f }, { "filtOn", 1.0f }, { "filtCutoff", 420.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.6f }, { "lfoRate", 4.0f }, { "lpOn", 1.0f }, { "lpTrig", 2.0f }, { "lpLen", 4.0f }, { "lpSpeed", 1.0f }, { "subOn", 1.0f } } },
        { "Loop: Half-Speed Bar 4", { { "distMode", 6.0f }, { "distDrive", 20.0f }, { "combOn", 1.0f }, { "combFreq", 150.0f }, { "combFb", 0.85f }, { "combMix", 0.5f }, { "lpOn", 1.0f }, { "lpTrig", 2.0f }, { "lpLen", 3.0f }, { "lpSpeed", 2.0f }, { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.8f } } },
        { "Loop: Live Beat Repeat", { { "distMode", 7.0f }, { "distDrive", 16.0f }, { "filtOn", 1.0f }, { "filtCutoff", 420.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.6f }, { "lfoRate", 4.0f }, { "lpOn", 1.0f }, { "lpTrig", 0.0f }, { "lpLen", 2.0f }, { "lpFade", 0.3f }, { "subOn", 1.0f } } },
        { "Loop: Echo Fade Repeat", { { "distDrive", 12.0f }, { "lpOn", 1.0f }, { "lpTrig", 1.0f }, { "lpLen", 1.0f }, { "lpFade", 0.7f }, { "spOn", 1.0f }, { "spMode", 0.0f }, { "spMix", 0.25f }, { "spSize", 0.4f } } },
        { "Scatter: Grain Cloud", { { "distDrive", 10.0f }, { "scOn", 1.0f }, { "scSize", 120.0f }, { "scDensity", 30.0f }, { "scSpread", 0.5f }, { "scSpray", 200.0f }, { "scMix", 0.6f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.25f }, { "spSize", 0.6f } } },
        { "Scatter: Sub Swarm", { { "distMode", 7.0f }, { "distDrive", 16.0f }, { "scOn", 1.0f }, { "scSize", 60.0f }, { "scDensity", 40.0f }, { "scPitch", -12.0f }, { "scSpread", 2.0f }, { "scSpray", 80.0f }, { "scMix", 0.4f }, { "dtOn", 1.0f }, { "subOn", 1.0f }, { "dtOct", 0.3f }, { "dtWeight", 0.3f } } },
        { "Scatter: Shimmer Octave", { { "distDrive", 8.0f }, { "scOn", 1.0f }, { "scSize", 150.0f }, { "scDensity", 20.0f }, { "scPitch", 12.0f }, { "scSpray", 300.0f }, { "scMix", 0.35f }, { "chOn", 1.0f }, { "chMix", 0.3f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.3f } } },
        { "Scatter: Glitch Grains", { { "distMode", 7.0f }, { "distDrive", 18.0f }, { "scOn", 1.0f }, { "scSize", 25.0f }, { "scDensity", 12.0f }, { "scSpread", 7.0f }, { "scReverse", 0.5f }, { "scSpray", 400.0f }, { "scMix", 0.7f }, { "subOn", 1.0f } } },
        { "Scatter: Drifting Texture", { { "distDrive", 10.0f }, { "scOn", 1.0f }, { "scSize", 300.0f }, { "scDensity", 25.0f }, { "scSpray", 800.0f }, { "scMix", 0.8f }, { "drkRate", 1.0f }, { "drkStep", 0.5f }, { "m1Src", 15.0f }, { "m1Dst", 49.0f }, { "m1Amt", 0.15f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.3f }, { "spSize", 0.8f } } },
        { "Scatter: Seq Grain Pitch", { { "distMode", 3.0f }, { "distDrive", 12.0f }, { "scOn", 1.0f }, { "scSize", 70.0f }, { "scDensity", 25.0f }, { "scMix", 0.6f }, { "seqRate", 6.0f }, { "m1Src", 3.0f }, { "m1Dst", 49.0f }, { "m1Amt", 0.4f }, { "subOn", 1.0f } } },
        { "Ping Pong Auto-Pan", { { "distDrive", 12.0f }, { "filtOn", 1.0f }, { "filtCutoff", 420.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.6f }, { "lfoRate", 4.0f }, { "apOn", 1.0f }, { "apMode", 0.0f }, { "apRate", 4.0f }, { "apShape", 4.0f }, { "apDepth", 0.8f }, { "subOn", 1.0f } } },
        { "Haas Wide Wub", { { "distMode", 0.0f }, { "distDrive", 14.0f }, { "filtOn", 1.0f }, { "filtCutoff", 420.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.6f }, { "lfoRate", 4.0f }, { "apOn", 1.0f }, { "apMode", 0.0f }, { "apRate", 2.0f }, { "apDepth", 0.3f }, { "apHaas", 8.0f }, { "subOn", 1.0f } } },
        { "Triplet Tremolo Chop", { { "distMode", 1.0f }, { "distDrive", 16.0f }, { "apOn", 1.0f }, { "apMode", 1.0f }, { "apRate", 5.0f }, { "apShape", 4.0f }, { "apDepth", 1.0f }, { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f } } },
        { "LFO: Four Bar Sweep", { { "distMode", 7.0f }, { "distDrive", 16.0f }, { "filtOn", 1.0f }, { "filtCutoff", 400.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.3f }, { "lfoRate", 4.0f }, { "lfo3Rate", 0.0f }, { "lfo3Shape", 1.0f }, { "m1Src", 14.0f }, { "m1Dst", 15.0f }, { "m1Amt", 0.5f }, { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f } } },
        { "LFO: Slow Vowel Morph", { { "distMode", 3.0f }, { "distDrive", 14.0f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.2f }, { "fmtMix", 0.8f }, { "lfo3Rate", 1.0f }, { "lfo3Shape", 0.0f }, { "m1Src", 14.0f }, { "m1Dst", 12.0f }, { "m1Amt", 0.6f }, { "subOn", 1.0f } } },
        { "Drunk: Wandering Comb", { { "distMode", 6.0f }, { "distDrive", 18.0f }, { "combOn", 1.0f }, { "combFreq", 200.0f }, { "combFb", 0.85f }, { "combMix", 0.5f }, { "drkRate", 3.0f }, { "drkStep", 0.4f }, { "m1Src", 15.0f }, { "m1Dst", 8.0f }, { "m1Amt", 0.25f }, { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f } } },
        { "Drunk: Nervous Shifter", { { "distMode", 6.0f }, { "distDrive", 18.0f }, { "fsOn", 1.0f }, { "fsShift", 0.0f }, { "fsMix", 0.5f }, { "drkRate", 8.0f }, { "drkStep", 0.6f }, { "m1Src", 15.0f }, { "m1Dst", 41.0f }, { "m1Amt", 0.2f }, { "subOn", 1.0f } } },
        { "Kit: Halftime + 808", { { "distMode", 7.0f }, { "distDrive", 16.0f }, { "filtOn", 1.0f }, { "filtCutoff", 420.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.6f }, { "lfoRate", 4.0f }, { "drOn", 1.0f }, { "drKPat", 0.0f }, { "drSPat", 0.0f }, { "drHPat", 2.0f }, { "drXOn", 1.0f }, { "drXPat", 0.0f }, { "drXVol", 0.6f }, { "drBOn", 1.0f }, { "drBPat", 1.0f }, { "drBPitch", 0.35f }, { "drBDecay", 0.6f }, { "drBTone", 0.4f }, { "subOn", 1.0f } } },
        { "Kit: Tribal Percs", { { "distDrive", 12.0f }, { "filtOn", 1.0f }, { "filtCutoff", 420.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.6f }, { "lfoRate", 4.0f }, { "drOn", 1.0f }, { "drKPat", 4.0f }, { "drSOn", 0.0f }, { "drHPat", 6.0f }, { "drTOn", 1.0f }, { "drTPat", 2.0f }, { "drTPitch", 0.5f }, { "drTTone", 0.6f }, { "subOn", 1.0f } } },
        { "Kit: Riddim Claps", { { "distMode", 7.0f }, { "distDrive", 18.0f }, { "filtOn", 1.0f }, { "filtCutoff", 300.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.65f }, { "lfoPattern", 1.0f }, { "drOn", 1.0f }, { "drKPat", 1.0f }, { "drSOn", 0.0f }, { "drHPat", 0.0f }, { "drXOn", 1.0f }, { "drXPat", 1.0f }, { "drXTone", 0.6f }, { "subOn", 1.0f } } },
        { "Kit: 808 Bounce", { { "distDrive", 12.0f }, { "drOn", 1.0f }, { "drKPat", 0.0f }, { "drSPat", 0.0f }, { "drHPat", 3.0f }, { "drBOn", 1.0f }, { "drBPat", 6.0f }, { "drBPunch", 0.8f }, { "drBDecay", 0.5f }, { "drBTone", 0.7f }, { "subOn", 1.0f } } },
        { "Build & Drop: Loop Roll 4 Bars", { { "distMode", 7.0f }, { "distDrive", 18.0f }, { "filtOn", 1.0f }, { "filtCutoff", 420.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.6f }, { "lfoRate", 4.0f }, { "riseOn", 1.0f }, { "riseAuto", 3.0f }, { "riseAmt", 1.0f }, { "risePitch", 12.0f }, { "riseNoise", 0.6f }, { "riseFilter", 0.6f }, { "riseWash", 0.4f }, { "riseImpact", 0.9f }, { "riseCurve", 1.6f }, { "lpOn", 1.0f }, { "lpTrig", 2.0f }, { "lpLen", 0.0f }, { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f } } },
        // ---- FX rack (crush, ring, shift, transient, glitch, tape stop)
        { "Rack: Robot Ring", { { "distMode", 0.0f }, { "distDrive", 14.0f }, { "rmOn", 1.0f }, { "rmFreq", 110.0f }, { "rmShape", 0.3f }, { "rmMix", 0.6f }, { "filtOn", 1.0f }, { "filtCutoff", 900.0f }, { "filtReso", 0.5f }, { "filtLfo", 0.5f }, { "lfoRate", 4.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.5f }, { "subOn", 1.0f } } },
        { "Rack: Barber Pole Shift", { { "distDrive", 10.0f }, { "fsOn", 1.0f }, { "fsShift", 4.0f }, { "fsFb", 0.6f }, { "fsSpread", 0.3f }, { "fsMix", 0.5f }, { "filtOn", 1.0f }, { "filtCutoff", 1400.0f }, { "filtLfo", 0.3f }, { "lfoRate", 2.0f }, { "subOn", 1.0f } } },
        { "Rack: Metal Shift Tearout", { { "distMode", 6.0f }, { "distDrive", 24.0f }, { "combOn", 1.0f }, { "combFreq", 180.0f }, { "combFb", 0.85f }, { "combMix", 0.5f }, { "fsOn", 1.0f }, { "fsShift", 230.0f }, { "fsFb", 0.2f }, { "fsMix", 0.45f }, { "lfoRate", 6.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.8f }, { "subOn", 1.0f }, { "m1Src", 1.0f }, { "m1Dst", 41.0f }, { "m1Amt", 0.3f } } },
        { "Rack: Bit Riddim", { { "distMode", 0.0f }, { "distDrive", 12.0f }, { "crOn", 1.0f }, { "crRate", 6000.0f }, { "crBits", 6.0f }, { "crJitter", 0.2f }, { "crMix", 0.7f }, { "filtOn", 1.0f }, { "filtCutoff", 600.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.7f }, { "lfoPattern", 1.0f }, { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f } } },
        { "Rack: Console Fizz", { { "distMode", 1.0f }, { "distDrive", 16.0f }, { "crOn", 1.0f }, { "crRate", 1800.0f }, { "crBits", 5.0f }, { "crJitter", 0.4f }, { "crMix", 0.5f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f } } },
        { "Rack: Snap Attack", { { "distMode", 3.0f }, { "distDrive", 12.0f }, { "trOn", 1.0f }, { "trAttack", 0.8f }, { "trSustain", -0.4f }, { "trOutput", -2.0f }, { "gateOn", 1.0f }, { "gatePattern", 1.0f }, { "gatePunch", 0.6f }, { "subOn", 1.0f } } },
        { "Rack: Long Tails", { { "distDrive", 10.0f }, { "trOn", 1.0f }, { "trAttack", -0.3f }, { "trSustain", 0.8f }, { "trOutput", -3.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.25f }, { "spSize", 0.6f } } },
        { "Rack: Glitch Roll", { { "distMode", 7.0f }, { "distDrive", 14.0f }, { "glOn", 1.0f }, { "glGrid", 1.0f }, { "glRate", 3.0f }, { "glChance", 0.4f }, { "glReverse", 0.2f }, { "subOn", 1.0f } } },
        { "Rack: Reverse Stutter", { { "distDrive", 12.0f }, { "glOn", 1.0f }, { "glGrid", 2.0f }, { "glRate", 1.0f }, { "glChance", 0.5f }, { "glReverse", 0.8f }, { "filtOn", 1.0f }, { "filtCutoff", 1800.0f }, { "filtLfo", 0.2f } } },
        { "Rack: Slowmo Stutter", { { "distMode", 6.0f }, { "distDrive", 18.0f }, { "glOn", 1.0f }, { "glGrid", 1.0f }, { "glRate", 2.0f }, { "glChance", 0.35f }, { "glPitch", -12.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f }, { "subOn", 1.0f } } },
        { "Rack: Bar Tape Stop", { { "distDrive", 12.0f }, { "tsOn", 1.0f }, { "tsMode", 2.0f }, { "tsTime", 700.0f }, { "tsCurve", 0.2f }, { "filtOn", 1.0f }, { "filtCutoff", 700.0f }, { "filtLfo", 0.5f }, { "lfoRate", 4.0f }, { "subOn", 1.0f } } },
        { "Rack: Power Down", { { "distMode", 3.0f }, { "distDrive", 14.0f }, { "tsOn", 1.0f }, { "tsMode", 3.0f }, { "tsTime", 1800.0f }, { "tsCurve", -0.4f }, { "spOn", 1.0f }, { "spMode", 0.0f }, { "spMix", 0.2f } } },
        { "Rack: Chaos Chain", { { "distMode", 6.0f }, { "distDrive", 18.0f }, { "crOn", 1.0f }, { "crRate", 9000.0f }, { "crBits", 8.0f }, { "crMix", 0.5f }, { "rmOn", 1.0f }, { "rmFreq", 60.0f }, { "rmDrift", 0.6f }, { "rmMix", 0.3f }, { "fsOn", 1.0f }, { "fsShift", -60.0f }, { "fsMix", 0.3f }, { "glOn", 1.0f }, { "glRate", 3.0f }, { "glChance", 0.25f }, { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f }, { "m1Src", 5.0f }, { "m1Dst", 39.0f }, { "m1Amt", 0.4f } } },
        { "Rack: Seq Crusher", { { "distDrive", 14.0f }, { "crOn", 1.0f }, { "crRate", 8000.0f }, { "crBits", 8.0f }, { "crMix", 1.0f }, { "subOn", 1.0f }, { "m1Src", 3.0f }, { "m1Dst", 37.0f }, { "m1Amt", -0.5f }, { "m2Src", 3.0f }, { "m2Dst", 38.0f }, { "m2Amt", -0.35f } } },
        { "Rack: Envelope Shifter", { { "distMode", 6.0f }, { "distDrive", 16.0f }, { "fsOn", 1.0f }, { "fsShift", 0.0f }, { "fsFb", 0.3f }, { "fsMix", 0.6f }, { "envAtt", 3.0f }, { "envRel", 150.0f }, { "envGain", 8.0f }, { "subOn", 1.0f }, { "m1Src", 4.0f }, { "m1Dst", 41.0f }, { "m1Amt", 0.35f } } },
        { "Rack: Ring Wub", { { "distMode", 3.0f }, { "distDrive", 12.0f }, { "rmOn", 1.0f }, { "rmFreq", 40.0f }, { "rmMix", 0.7f }, { "filtOn", 1.0f }, { "filtCutoff", 1200.0f }, { "filtLfo", 0.4f }, { "lfoRate", 4.0f }, { "subOn", 1.0f }, { "m1Src", 1.0f }, { "m1Dst", 39.0f }, { "m1Amt", 0.5f } } },
        { "Heavy: Crushed Sub", { { "distMode", 7.0f }, { "distDrive", 16.0f }, { "crOn", 1.0f }, { "crRate", 5000.0f }, { "crBits", 7.0f }, { "crMix", 0.5f }, { "dtOn", 1.0f }, { "subOn", 1.0f }, { "subFreq", 90.0f }, { "dtOct", 0.7f }, { "dtWeight", 0.5f }, { "dtSlam", 5.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f } } },
        { "Build & Drop: Tape Stop 4 Bars", { { "distMode", 7.0f }, { "distDrive", 18.0f }, { "filtOn", 1.0f }, { "filtCutoff", 300.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.6f }, { "lfoRate", 4.0f }, { "riseOn", 1.0f }, { "riseAuto", 3.0f }, { "riseAmt", 1.0f }, { "risePitch", 12.0f }, { "riseNoise", 0.6f }, { "riseFilter", 0.6f }, { "riseStutter", 0.5f }, { "riseWash", 0.4f }, { "riseImpact", 0.9f }, { "riseCurve", 1.6f }, { "tsOn", 1.0f }, { "tsMode", 3.0f }, { "tsTime", 500.0f }, { "tsCurve", 0.3f }, { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f } } },
        { "Build & Drop: Glitch Fill 2 Bars", { { "distMode", 6.0f }, { "distDrive", 20.0f }, { "combOn", 1.0f }, { "combFreq", 170.0f }, { "combFb", 0.8f }, { "combMix", 0.4f }, { "riseOn", 1.0f }, { "riseAuto", 2.0f }, { "riseAmt", 1.0f }, { "risePitch", 7.0f }, { "riseNoise", 0.5f }, { "riseFilter", 0.5f }, { "riseImpact", 1.0f }, { "riseCurve", 1.8f }, { "glOn", 1.0f }, { "glGrid", 2.0f }, { "glRate", 3.0f }, { "glChance", 0.0f }, { "glReverse", 0.3f }, { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.8f }, { "m1Src", 7.0f }, { "m1Dst", 45.0f }, { "m1Amt", 0.9f } } },
        { "Riser: Glitch Climb 4 Bars", { { "distDrive", 12.0f }, { "riseOn", 1.0f }, { "riseAuto", 3.0f }, { "riseAmt", 1.0f }, { "riseFilter", 0.5f }, { "riseNoise", 0.4f }, { "riseWash", 0.4f }, { "riseCurve", 1.4f }, { "glOn", 1.0f }, { "glGrid", 2.0f }, { "glRate", 3.0f }, { "glChance", 0.0f }, { "glPitch", 0.0f }, { "m1Src", 7.0f }, { "m1Dst", 45.0f }, { "m1Amt", 1.0f } } },
        { "Riser: Shifter Spiral 8 Bars", { { "distDrive", 10.0f }, { "riseOn", 1.0f }, { "riseAuto", 4.0f }, { "riseAmt", 1.0f }, { "riseFilter", 0.6f }, { "riseNoise", 0.5f }, { "riseWash", 0.6f }, { "riseWidth", 0.6f }, { "riseCurve", 1.3f }, { "fsOn", 1.0f }, { "fsShift", 0.0f }, { "fsFb", 0.7f }, { "fsMix", 0.5f }, { "m1Src", 7.0f }, { "m1Dst", 41.0f }, { "m1Amt", 0.4f } } },
        { "Gunshot Crack Rack", { { "distMode", 1.0f }, { "distDrive", 18.0f }, { "gateOn", 1.0f }, { "gatePattern", 1.0f }, { "gatePunch", 0.8f }, { "trOn", 1.0f }, { "trAttack", 1.0f }, { "trSustain", -0.6f }, { "crOn", 1.0f }, { "crRate", 12000.0f }, { "crBits", 9.0f }, { "crMix", 0.4f }, { "subOn", 1.0f } } },
        { "Ring Gun Chop", { { "distMode", 6.0f }, { "distDrive", 18.0f }, { "gateOn", 1.0f }, { "gatePattern", 2.0f }, { "gatePunch", 0.6f }, { "rmOn", 1.0f }, { "rmFreq", 320.0f }, { "rmMix", 0.5f }, { "trOn", 1.0f }, { "trAttack", 0.6f }, { "subOn", 1.0f } } },
        { "Wonky Shift Vowel", { { "distMode", 3.0f }, { "distDrive", 14.0f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.7f }, { "fmtMix", 0.8f }, { "lfoShape", 6.0f }, { "lfoRate", 4.0f }, { "fsOn", 1.0f }, { "fsShift", 35.0f }, { "fsSpread", 0.5f }, { "fsMix", 0.4f }, { "subOn", 1.0f } } },
        { "Riddim Glitch Roll", { { "distMode", 7.0f }, { "distDrive", 16.0f }, { "filtOn", 1.0f }, { "filtCutoff", 500.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.7f }, { "lfoPattern", 1.0f }, { "glOn", 1.0f }, { "glGrid", 1.0f }, { "glRate", 3.0f }, { "glChance", 0.3f }, { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f } } },
        { "Tearout Ring Grind", { { "distMode", 6.0f }, { "distDrive", 28.0f }, { "rmOn", 1.0f }, { "rmFreq", 90.0f }, { "rmShape", 0.6f }, { "rmMix", 0.4f }, { "combOn", 1.0f }, { "combFreq", 150.0f }, { "combFb", 0.85f }, { "combMix", 0.5f }, { "ottOn", 1.0f }, { "ottDepth", 0.9f }, { "subOn", 1.0f } } },
        // ---- Drop & Riser Studio
        { "Studio: Festival Anthem 4 Bars", { { "distDrive", 12.0f }, { "filtOn", 1.0f }, { "filtCutoff", 340.f }, { "filtLfo", 0.55f }, { "dsOn", 1.0f }, { "dsTrig", 1.0f }, { "dsBars", 3.0f }, { "dsKey", 5.0f }, { "dsGap", 2.0f }, { "dsGapMode", 2.0f }, { "dsCurveShape", 0.0f }, { "dsToneMode", 0.0f }, { "dsToneLvl", 0.65f }, { "dsToneRange", 24.0f }, { "dsNoiseMode", 0.0f }, { "dsNoiseLvl", 0.70f }, { "dsNoiseSuck", 0.75f }, { "dsRollMode", 0.0f }, { "dsRollLvl", 0.75f }, { "dsRollAccel", 0.70f }, { "dsFxHp", 0.70f }, { "dsFxWash", 0.55f }, { "dsFxTail", 2.0f }, { "dsImpMode", 0.0f }, { "dsImpLvl", 0.85f }, { "dsImpSub", 0.85f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f } } },
        { "Studio: Tearout Fakeout 4 Bars", { { "distMode", 7.0f }, { "distDrive", 20.0f }, { "combOn", 1.0f }, { "combFreq", 165.0f }, { "combFb", 0.84f }, { "combMix", 0.45f }, { "dsOn", 1.0f }, { "dsTrig", 1.0f }, { "dsBars", 3.0f }, { "dsKey", 5.0f }, { "dsGap", 4.0f }, { "dsGapMode", 4.0f }, { "dsCurveShape", 3.0f }, { "dsToneMode", 2.0f }, { "dsToneLvl", 0.55f }, { "dsToneChar", 0.75f }, { "dsNoiseMode", 2.0f }, { "dsNoiseLvl", 0.65f }, { "dsNoiseSuck", 0.80f }, { "dsRollMode", 2.0f }, { "dsRollLvl", 0.80f }, { "dsRollAccel", 0.85f }, { "dsFxHp", 0.75f }, { "dsFxPitch", 7.0f }, { "dsImpMode", 1.0f }, { "dsImpLvl", 0.90f }, { "dsImpPunch", 0.85f }, { "ottOn", 1.0f }, { "ottDepth", 0.80f } } },
        { "Studio: Shepard Infinite Climb 8 Bars", { { "distDrive", 12.0f }, { "filtOn", 1.0f }, { "filtCutoff", 280.0f }, { "filtLfo", 0.60f }, { "dsOn", 1.0f }, { "dsTrig", 1.0f }, { "dsBars", 4.0f }, { "dsKey", 4.0f }, { "dsGap", 3.0f }, { "dsGapMode", 2.0f }, { "dsCurveShape", 1.0f }, { "dsTension", 0.1f }, { "dsToneMode", 1.0f }, { "dsToneLvl", 0.75f }, { "dsToneRange", 36.0f }, { "dsToneChar", 0.40f }, { "dsNoiseMode", 1.0f }, { "dsNoiseLvl", 0.60f }, { "dsRollMode", 4.0f }, { "dsRollLvl", 0.65f }, { "dsFxWash", 0.65f }, { "dsFxTail", 1.0f }, { "dsImpMode", 0.0f }, { "dsImpSub", 0.85f }, { "ottOn", 1.0f }, { "ottDepth", 0.60f } } },
        { "Studio: Riddim Laser Build 2 Bars", { { "distMode", 7.0f }, { "distDrive", 18.0f }, { "dspOn", 1.0f }, { "dspAmount", 16.0f }, { "dspFreq", 360.0f }, { "filtOn", 1.0f }, { "filtCutoff", 260.0f }, { "filtLfo", 0.65f }, { "dsOn", 1.0f }, { "dsTrig", 1.0f }, { "dsBars", 2.0f }, { "dsKey", 7.0f }, { "dsGap", 2.0f }, { "dsGapMode", 3.0f }, { "dsCurveShape", 4.0f }, { "dsToneMode", 4.0f }, { "dsToneLvl", 0.70f }, { "dsToneChar", 0.70f }, { "dsNoiseMode", 3.0f }, { "dsNoiseLvl", 0.55f }, { "dsRollMode", 3.0f }, { "dsRollLvl", 0.70f }, { "dsFxStutter", 0.60f }, { "dsImpMode", 3.0f }, { "dsImpLvl", 0.85f }, { "ottOn", 1.0f }, { "ottDepth", 0.70f } } },
        { "Studio: Cinema Braam Impact 4 Bars", { { "distMode", 0.0f }, { "distDrive", 10.0f }, { "dsOn", 1.0f }, { "dsTrig", 1.0f }, { "dsBars", 3.0f }, { "dsKey", 2.0f }, { "dsGap", 3.0f }, { "dsGapMode", 0.0f }, { "dsCurveShape", 2.0f }, { "dsToneMode", 3.0f }, { "dsToneLvl", 0.65f }, { "dsToneChar", 0.50f }, { "dsNoiseMode", 1.0f }, { "dsNoiseLvl", 0.55f }, { "dsRollMode", 1.0f }, { "dsRollLvl", 0.60f }, { "dsFxWash", 0.75f }, { "dsFxTail", 1.0f }, { "dsImpMode", 2.0f }, { "dsImpLvl", 0.90f }, { "dsImpDecay", 2.2f }, { "dsImpPunch", 0.75f }, { "ottOn", 1.0f }, { "ottDepth", 0.55f } } },
        { "Studio: Tape Brake Slam 4 Bars", { { "distMode", 6.0f }, { "distDrive", 18.0f }, { "filtOn", 1.0f }, { "filtCutoff", 360.0f }, { "filtLfo", 0.60f }, { "dsOn", 1.0f }, { "dsTrig", 1.0f }, { "dsBars", 3.0f }, { "dsKey", 5.0f }, { "dsGap", 4.0f }, { "dsGapMode", 1.0f }, { "dsCurveShape", 0.0f }, { "dsToneMode", 0.0f }, { "dsToneLvl", 0.60f }, { "dsNoiseLvl", 0.60f }, { "dsRollMode", 0.0f }, { "dsRollLvl", 0.75f }, { "dsFxHp", 0.70f }, { "dsFxPitch", 12.0f }, { "dsImpMode", 1.0f }, { "dsImpLvl", 0.85f }, { "ottOn", 1.0f }, { "ottDepth", 0.70f } } },
        { "Studio: Double Surge Tension 8 Bars", { { "distMode", 3.0f }, { "distDrive", 14.0f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.65f }, { "dsOn", 1.0f }, { "dsTrig", 1.0f }, { "dsBars", 4.0f }, { "dsKey", 9.0f }, { "dsGap", 2.0f }, { "dsGapMode", 2.0f }, { "dsCurveShape", 5.0f }, { "dsToneMode", 2.0f }, { "dsToneLvl", 0.60f }, { "dsTonePulse", 0.55f }, { "dsNoiseMode", 2.0f }, { "dsNoiseLvl", 0.65f }, { "dsRollMode", 4.0f }, { "dsRollLvl", 0.65f }, { "dsFxWidth", 0.65f }, { "dsFxWash", 0.55f }, { "dsImpMode", 4.0f }, { "dsImpLvl", 0.85f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f } } },
        { "Studio: Manual Performance Build", { { "distMode", 7.0f }, { "distDrive", 14.0f }, { "filtOn", 1.0f }, { "filtCutoff", 260.0f }, { "filtReso", 0.55f }, { "filtLfo", 0.60f }, { "dsOn", 1.0f }, { "dsTrig", 0.0f }, { "dsIntensity", 0.0f }, { "dsGap", 2.0f }, { "dsGapMode", 2.0f }, { "dsToneMode", 0.0f }, { "dsToneLvl", 0.65f }, { "dsNoiseLvl", 0.70f }, { "dsRollLvl", 0.70f }, { "dsFxHp", 0.75f }, { "dsFxWash", 0.50f }, { "dsImpMode", 0.0f }, { "dsImpLvl", 0.85f }, { "m1Src", 7.0f }, { "m1Dst", 15.0f }, { "m1Amt", 0.35f }, { "m2Src", 7.0f }, { "m2Dst", 1.0f }, { "m2Amt", 0.25f }, { "ottOn", 1.0f }, { "ottDepth", 0.60f } } },
        { "Studio: One-Shot Armed Drop", { { "distMode", 7.0f }, { "distDrive", 18.0f }, { "filtOn", 1.0f }, { "filtCutoff", 300.0f }, { "filtLfo", 0.65f }, { "dsOn", 1.0f }, { "dsTrig", 2.0f }, { "dsBars", 2.0f }, { "dsKey", 5.0f }, { "dsGap", 3.0f }, { "dsGapMode", 2.0f }, { "dsToneMode", 0.0f }, { "dsToneLvl", 0.70f }, { "dsNoiseLvl", 0.65f }, { "dsRollMode", 0.0f }, { "dsRollLvl", 0.75f }, { "dsImpMode", 1.0f }, { "dsImpLvl", 0.90f }, { "ottOn", 1.0f }, { "ottDepth", 0.70f } } },
        { "Studio: MIDI Playable Builds & Drops", { { "distMode", 6.0f }, { "distDrive", 18.0f }, { "filtOn", 1.0f }, { "filtCutoff", 340.0f }, { "filtLfo", 0.55f }, { "dsOn", 1.0f }, { "dsTrig", 3.0f }, { "dsBars", 2.0f }, { "dsKey", 5.0f }, { "dsGap", 2.0f }, { "dsGapMode", 2.0f }, { "dsToneMode", 1.0f }, { "dsToneLvl", 0.65f }, { "dsNoiseLvl", 0.60f }, { "dsRollMode", 2.0f }, { "dsRollLvl", 0.70f }, { "dsImpMode", 2.0f }, { "dsImpLvl", 0.90f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f } } },

        // ---- Bass Synth (playable via MIDI in Ripsaw Synth or Ripsaw FX)
        { "Synth: Riddim Monster", { { "synOn", 1.f }, { "synPlayMode", 2.f }, { "synGlide", 35.f }, { "synAWave", 1.f }, { "synAPos", 0.35f }, { "synAWarpMode", 1.f }, { "synAWarp", 0.30f }, { "synBWave", 4.f }, { "synBOct", 1.f }, { "synFAMode", 1.f }, { "synFACut", 680.f }, { "synFAEnv", 0.65f }, { "distMode", 7.f }, { "distDrive", 20.f }, { "filtOn", 1.f }, { "filtCutoff", 360.f }, { "filtReso", 0.55f }, { "filtLfo", 0.70f }, { "lfoRate", 5.f }, { "lfoShape", 7.f }, { "ottOn", 1.f }, { "ottDepth", 0.70f } } },
        { "Synth: Tearout Metallic Clang", { { "synOn", 1.f }, { "synPlayMode", 1.f }, { "synAWave", 2.f }, { "synAPos", 0.55f }, { "synAWarpMode", 6.f }, { "synAWarp", 0.45f }, { "synBWave", 6.f }, { "synBSemi", 7.f }, { "synBLvl", 0.65f }, { "synE3Amt", 12.f }, { "synFAMode", 6.f }, { "synFACut", 280.f }, { "synFAReso", 0.72f }, { "distMode", 6.f }, { "distDrive", 24.f }, { "combOn", 1.f }, { "combFreq", 190.f }, { "combFb", 0.86f }, { "combMix", 0.55f }, { "ottOn", 1.f }, { "ottDepth", 0.80f } } },
        { "Synth: Neuro Reese Glide", { { "synOn", 1.f }, { "synPlayMode", 2.f }, { "synGlide", 90.f }, { "synAWave", 5.f }, { "synAUni", 5.f }, { "synADet", 0.42f }, { "synASpread", 0.90f }, { "synBWave", 5.f }, { "synBPos", 0.70f }, { "synBSemi", 7.f }, { "synBUni", 3.f }, { "synFACut", 1400.f }, { "synFAReso", 0.45f }, { "synFBMode", 4.f }, { "synFBCut", 900.f }, { "synFBMix", 0.50f }, { "distMode", 0.f }, { "distDrive", 16.f }, { "m1Src", 1.f }, { "m1Dst", 69.f }, { "m1Amt", 0.40f }, { "ottOn", 1.f }, { "ottDepth", 0.65f } } },
        { "Synth: FM Screech Pluck", { { "synOn", 1.f }, { "synPlayMode", 0.f }, { "synAWave", 7.f }, { "synAWarpMode", 1.f }, { "synAWarp", 0.75f }, { "synAOct", 0.f }, { "synBWave", 6.f }, { "synBOct", 1.f }, { "synBLvl", 0.40f }, { "synE1D", 0.30f }, { "synE1S", 0.05f }, { "synE3Amt", 24.f }, { "synFACut", 4500.f }, { "distMode", 7.f }, { "distDrive", 22.f }, { "spOn", 1.f }, { "spMode", 2.f }, { "spMix", 0.25f }, { "ottOn", 1.f }, { "ottDepth", 0.75f } } },
        { "Synth: Talking Vowel Yoi", { { "synOn", 1.f }, { "synPlayMode", 2.f }, { "synGlide", 40.f }, { "synAWave", 4.f }, { "synAPos", 0.45f }, { "synBWave", 3.f }, { "synFAMode", 7.f }, { "synFACut", 550.f }, { "synFAEnv", 0.75f }, { "m1Src", 1.f }, { "m1Dst", 60.f }, { "m1Amt", 0.55f }, { "fmtOn", 1.f }, { "fmtLfo", 0.70f }, { "fmtMix", 0.65f }, { "distMode", 3.f }, { "distDrive", 18.f }, { "ottOn", 1.f }, { "ottDepth", 0.70f } } },
        { "Synth: Acid 303 Squelch", { { "synOn", 1.f }, { "synPlayMode", 2.f }, { "synGlide", 55.f }, { "synAWave", 3.f }, { "synAPos", 0.50f }, { "synBOn", 0.f }, { "synFAMode", 1.f }, { "synFACut", 260.f }, { "synFAReso", 0.78f }, { "synFADrive", 0.55f }, { "synFAEnv", 0.80f }, { "synE2D", 0.24f }, { "synE2S", 0.05f }, { "distMode", 1.f }, { "distDrive", 14.f }, { "spOn", 1.f }, { "spMode", 0.f }, { "spMix", 0.22f } } },
        { "Synth: Phase-Locked Sub Hammer", { { "synOn", 1.f }, { "synPlayMode", 1.f }, { "synGlide", 30.f }, { "synAWave", 10.f }, { "synAPos", 0.40f }, { "synALvl", 0.45f }, { "synBOn", 0.f }, { "synSubShape", 3.f }, { "synSubLvl", 0.90f }, { "synSubDirect", 1.f }, { "synE3Amt", 18.f }, { "synE3D", 0.07f }, { "dtOn", 1.f }, { "dtSlam", 6.f }, { "dtWeight", 0.35f }, { "ottOn", 1.f }, { "ottDepth", 0.45f } } },
        { "Synth: Tearout Sync Chainsaw", { { "synOn", 1.f }, { "synPlayMode", 0.f }, { "synAWave", 0.f }, { "synAPos", 0.72f }, { "synAWarpMode", 3.f }, { "synAWarp", 0.65f }, { "synAUni", 5.f }, { "synADet", 0.35f }, { "synBWave", 11.f }, { "synBWarpMode", 6.f }, { "synBWarp", 0.50f }, { "synFACut", 3200.f }, { "distMode", 7.f }, { "distDrive", 24.f }, { "ottOn", 1.f }, { "ottDepth", 0.85f } } },
        { "Synth: Poly Supersaw Stack", { { "synOn", 1.f }, { "synPlayMode", 0.f }, { "synAWave", 0.f }, { "synAPos", 0.68f }, { "synAOct", 0.f }, { "synAUni", 7.f }, { "synADet", 0.48f }, { "synASpread", 1.0f }, { "synBWave", 5.f }, { "synBOct", 1.f }, { "synBUni", 5.f }, { "synBDet", 0.35f }, { "synBLvl", 0.65f }, { "synFACut", 7500.f }, { "synFAEnv", 0.30f }, { "distMode", 0.f }, { "distDrive", 8.f }, { "chOn", 1.f }, { "chMix", 0.35f }, { "spOn", 1.f }, { "spMode", 1.f }, { "spMix", 0.28f } } },
        { "Synth: Metallic Disperser Zap", { { "synOn", 1.f }, { "synPlayMode", 1.f }, { "synAWave", 6.f }, { "synAPos", 0.40f }, { "synE3Amt", 24.f }, { "synE3D", 0.09f }, { "synE1D", 0.35f }, { "synE1S", 0.2f }, { "dspOn", 1.f }, { "dspAmount", 24.f }, { "dspFreq", 380.f }, { "distMode", 7.f }, { "distDrive", 20.f }, { "ottOn", 1.f }, { "ottDepth", 0.75f } } },
        { "Synth: Spectral Choir Pad", { { "synOn", 1.f }, { "synPlayMode", 0.f }, { "synAWave", 8.f }, { "synAOct", 0.f }, { "synAUni", 5.f }, { "synADet", 0.32f }, { "synBWave", 9.f }, { "synBOct", 1.f }, { "synBLvl", 0.45f }, { "synE1A", 0.35f }, { "synE1R", 0.85f }, { "synFACut", 4200.f }, { "spOn", 1.f }, { "spMode", 1.f }, { "spSize", 0.85f }, { "spMix", 0.48f }, { "chOn", 1.f }, { "chMix", 0.45f } } },
        { "Synth: Hollow Pipe Riddim", { { "synOn", 1.f }, { "synPlayMode", 2.f }, { "synAWave", 9.f }, { "synAPos", 0.35f }, { "synBWave", 2.f }, { "synBWarpMode", 5.f }, { "synBWarp", 0.45f }, { "synFACut", 1600.f }, { "synFAReso", 0.42f }, { "filtOn", 1.f }, { "filtCutoff", 280.f }, { "filtReso", 0.58f }, { "filtLfo", 0.72f }, { "lfoRate", 4.f }, { "lfoShape", 7.f }, { "ottOn", 1.f }, { "ottDepth", 0.65f } } },
        { "Synth: Dubstep Wobble Chord", { { "synOn", 1.f }, { "synPlayMode", 0.f }, { "synAWave", 0.f }, { "synAPos", 0.67f }, { "synAOct", 0.f }, { "synAUni", 5.f }, { "synADet", 0.30f }, { "synBWave", 8.f }, { "synBSemi", 7.f }, { "synBUni", 3.f }, { "filtOn", 1.f }, { "filtType", 1.f }, { "filtCutoff", 260.f }, { "filtReso", 0.55f }, { "filtLfo", 0.78f }, { "lfoRate", 5.f }, { "lfoShape", 0.f }, { "ottOn", 1.f }, { "ottDepth", 0.60f } } },
        { "Synth: Shredder Bit Bass", { { "synOn", 1.f }, { "synPlayMode", 1.f }, { "synAWave", 11.f }, { "synAWarpMode", 7.f }, { "synAWarp", 0.60f }, { "synNzOn", 1.f }, { "synNzType", 2.f }, { "synNzLvl", 0.35f }, { "distMode", 7.f }, { "distDrive", 22.f }, { "crOn", 1.f }, { "crRate", 9000.f }, { "crBits", 6.f }, { "crMix", 0.45f }, { "ottOn", 1.f }, { "ottDepth", 0.75f } } },
        { "Synth: Hybrid Audio-In FM", { { "synOn", 1.f }, { "synInBlend", 0.25f }, { "synAudioToFilt", 1.f }, { "synAWave", 1.f }, { "synAWarpMode", 2.f }, { "synAWarp", 0.65f }, { "synBWave", 4.f }, { "synNzOn", 1.f }, { "synNzType", 5.f }, { "synNzLvl", 0.35f }, { "synFAMode", 1.f }, { "synFACut", 1800.f }, { "distMode", 6.f }, { "distDrive", 18.f }, { "ottOn", 1.f }, { "ottDepth", 0.65f } } },
        { "Synth: Liquid Chill Pluck", { { "synOn", 1.f }, { "synPlayMode", 0.f }, { "synAWave", 9.f }, { "synAOct", 0.f }, { "synAUni", 3.f }, { "synBWave", 8.f }, { "synBOct", 1.f }, { "synE1D", 0.45f }, { "synE1S", 0.15f }, { "synE1R", 0.55f }, { "synFACut", 1200.f }, { "synFAEnv", 0.65f }, { "synFBMix", 0.35f }, { "spOn", 1.f }, { "spMode", 1.f }, { "spMix", 0.40f }, { "chOn", 1.f }, { "chMix", 0.30f } } },

        // ---- Colour Bass (Harmonic Resonator)
        { "Colour: Future Riddim Fm9", { { "distMode", 7.f }, { "distDrive", 18.f }, { "filtOn", 1.f }, { "filtCutoff", 280.f }, { "filtReso", 0.58f }, { "filtLfo", 0.72f }, { "lfoRate", 4.f }, { "lfoShape", 7.f }, { "cbOn", 1.f }, { "cbRoute", 0.f }, { "cbHarmMode", 0.f }, { "cbKey", 5.f }, { "cbChord", 0.f }, { "cbMix", 0.76f }, { "cbBlend", 0.22f }, { "cbSpecSnap", 0.85f }, { "cbSpecShimmer", 0.32f }, { "cbStereo", 0.75f }, { "cbShGlue", 0.45f }, { "cbShChorus", 0.30f }, { "ottOn", 1.f }, { "ottDepth", 0.72f } } },
        { "Colour: Spectral Pitchmap Lock", { { "distMode", 6.f }, { "distDrive", 16.f }, { "cbOn", 1.f }, { "cbRoute", 1.f }, { "cbHarmMode", 0.f }, { "cbKey", 7.f }, { "cbChord", 1.f }, { "cbMix", 0.85f }, { "cbBlend", 0.0f }, { "cbSpecSnap", 0.94f }, { "cbSpecTilt", 0.28f }, { "cbSpecDecay", 0.48f }, { "cbSpecShimmer", 0.42f }, { "cbSpecPreserve", 0.55f }, { "cbStereo", 0.80f }, { "cbShGlue", 0.40f }, { "cbShAir", 0.35f }, { "ottOn", 1.f }, { "ottDepth", 0.60f } } },
        { "Colour: Zero-Latency Modal Bells", { { "distMode", 3.f }, { "distDrive", 14.f }, { "filtOn", 1.f }, { "filtCutoff", 420.f }, { "filtLfo", 0.60f }, { "lfoRate", 4.f }, { "cbOn", 1.f }, { "cbRoute", 0.f }, { "cbHarmMode", 0.f }, { "cbKey", 5.f }, { "cbChord", 8.f }, { "cbMix", 0.72f }, { "cbBlend", 1.0f }, { "cbModalMode", 0.f }, { "cbModalReso", 0.74f }, { "cbModalInharm", 0.14f }, { "cbModalExcite", 0.78f }, { "cbStereo", 0.72f }, { "cbShWash", 0.32f }, { "ottOn", 1.f }, { "ottDepth", 0.65f } } },
        { "Colour: 4-Bar Chord Progression", { { "distMode", 0.f }, { "distDrive", 15.f }, { "filtOn", 1.f }, { "filtCutoff", 340.f }, { "filtLfo", 0.55f }, { "lfoRate", 4.f }, { "cbOn", 1.f }, { "cbRoute", 0.f }, { "cbHarmMode", 1.f }, { "cbKey", 5.f }, { "cbProgPreset", 1.f }, { "cbProgBars", 1.f }, { "cbMix", 0.80f }, { "cbBlend", 0.32f }, { "cbSpecSnap", 0.82f }, { "cbGlide", 45.f }, { "cbStereo", 0.82f }, { "cbShGlue", 0.42f }, { "cbShWash", 0.28f }, { "ottOn", 1.f }, { "ottDepth", 0.70f } } },
        { "Colour: Prism Arp Shimmer", { { "distMode", 7.f }, { "distDrive", 18.f }, { "cbOn", 1.f }, { "cbRoute", 1.f }, { "cbHarmMode", 0.f }, { "cbKey", 2.f }, { "cbChord", 9.f }, { "cbMix", 0.82f }, { "cbBlend", 0.45f }, { "cbSpecSnap", 0.80f }, { "cbSpecShimmer", 0.55f }, { "cbModalMode", 1.f }, { "cbModalReso", 0.68f }, { "cbSpan", 3.f }, { "cbPrismMode", 2.f }, { "cbPrismRate", 6.f }, { "cbPrismDepth", 0.85f }, { "cbPrismGate", 0.72f }, { "cbShWash", 0.42f }, { "cbShAir", 0.45f }, { "ottOn", 1.f }, { "ottDepth", 0.65f } } },
        { "Colour: Glass Tearout Combs", { { "distMode", 6.f }, { "distDrive", 24.f }, { "combOn", 1.f }, { "combFreq", 175.f }, { "combFb", 0.85f }, { "combMix", 0.45f }, { "cbOn", 1.f }, { "cbRoute", 0.f }, { "cbHarmMode", 0.f }, { "cbKey", 4.f }, { "cbChord", 4.f }, { "cbMix", 0.68f }, { "cbBlend", 0.68f }, { "cbModalMode", 2.f }, { "cbModalReso", 0.72f }, { "cbModalInharm", 0.22f }, { "cbModalExcite", 0.85f }, { "cbSpecSnap", 0.76f }, { "cbShGlue", 0.52f }, { "ottOn", 1.f }, { "ottDepth", 0.82f } } },
        { "Colour: Crystal Choir Wash", { { "distMode", 3.f }, { "distDrive", 12.f }, { "cbOn", 1.f }, { "cbRoute", 1.f }, { "cbHarmMode", 0.f }, { "cbKey", 9.f }, { "cbChord", 1.f }, { "cbMix", 0.84f }, { "cbBlend", 0.52f }, { "cbSpecDecay", 0.65f }, { "cbSpecShimmer", 0.48f }, { "cbModalMode", 4.f }, { "cbModalReso", 0.70f }, { "cbStereo", 0.90f }, { "cbShWash", 0.55f }, { "cbShChorus", 0.50f }, { "cbShAir", 0.35f } } },
        { "Colour: Synth + Colour Hybrid", { { "synOn", 1.f }, { "synPlayMode", 2.f }, { "synGlide", 30.f }, { "synAWave", 1.f }, { "synAPos", 0.40f }, { "synFACut", 1400.f }, { "distMode", 7.f }, { "distDrive", 16.f }, { "cbOn", 1.f }, { "cbRoute", 0.f }, { "cbHarmMode", 1.f }, { "cbKey", 5.f }, { "cbProgPreset", 1.f }, { "cbMix", 0.78f }, { "cbBlend", 0.35f }, { "cbSpecSnap", 0.84f }, { "cbSpecShimmer", 0.35f }, { "cbShGlue", 0.45f }, { "ottOn", 1.f }, { "ottDepth", 0.72f } } },

        // ---- V3 Showcase Presets (all 4 engines + 12-slot Matrix)
        { "Wobble: MB Diode Fuzz Splitter", { { "distMode", 8.f }, { "distSplit", 140.f }, { "distDrive", 24.f }, { "filtOn", 1.f }, { "filtType", 5.f }, { "filtCutoff", 420.f }, { "filtReso", 0.65f }, { "filtLfo", 0.68f }, { "dspOn", 1.f }, { "dspSpread", 0.60f }, { "dspFb", 0.45f }, { "ottOn", 1.f }, { "ottLowHz", 110.f }, { "ottHighHz", 2800.f }, { "ottClip", 0.35f } } },
        { "Monster Vowel Scream", { { "distMode", 9.f }, { "distDrive", 22.f }, { "fmtOn", 1.f }, { "fmtBank", 2.f }, { "fmtLfo", 0.85f }, { "filtOn", 1.f }, { "filtType", 7.f }, { "filtCutoff", 580.f }, { "filtReso", 0.62f }, { "filtLfo", 0.55f }, { "combOn", 1.f }, { "combKeyTrack", 1.f }, { "comb2Mix", 0.45f }, { "comb2Fb", -0.78f }, { "ottOn", 1.f } } },
        { "Slew Grit Twin-Notch", { { "distMode", 11.f }, { "distDrive", 26.f }, { "filtOn", 1.f }, { "filtType", 6.f }, { "filtCutoff", 900.f }, { "filtReso", 0.72f }, { "filtLfo", 0.75f }, { "ottOn", 1.f }, { "ottHighGain", 4.5f }, { "ottClip", 0.45f } } },
        { "Synth: Hyper FM 4x Tearout", { { "synOn", 1.f }, { "synFmOs", 2.f }, { "synPlayMode", 1.f }, { "synAWave", 14.f }, { "synAWarpMode", 8.f }, { "synAWarp", 0.72f }, { "synBWave", 21.f }, { "synBFiltTgt", 2.f }, { "synFAMode", 9.f }, { "synFACut", 240.f }, { "synFAReso", 0.78f }, { "synFBMode", 12.f }, { "synFBMix", 0.65f }, { "distMode", 10.f }, { "distDrive", 20.f }, { "ottOn", 1.f } } },
        { "Synth: MPE Chord Stack Diffuser", { { "synOn", 1.f }, { "synMpe", 1.f }, { "synDrift", 0.35f }, { "synAWave", 23.f }, { "synAUni", 7.f }, { "synAUniMode", 3.f }, { "synADet", 0.36f }, { "synASpread", 1.0f }, { "synBWave", 17.f }, { "synBOct", 1.f }, { "synFAMode", 11.f }, { "synFACut", 3600.f }, { "m9Src", 20.f }, { "m9Dst", 69.f }, { "m9Amt", 0.45f }, { "m10Src", 21.f }, { "m10Dst", 91.f }, { "m10Amt", 0.50f } } },
        { "Synth: Acid 24 Mipmap Lead", { { "synOn", 1.f }, { "synAWave", 19.f }, { "synAWarpMode", 12.f }, { "synAWarp", 0.58f }, { "synFAMode", 8.f }, { "synFACut", 220.f }, { "synFAReso", 0.78f }, { "synFADrive", 0.55f }, { "synFAEnv", 0.85f }, { "synSubFiltTgt", 4.f } } },
        { "Synth: Split-Filter Mirror Bass", { { "synOn", 1.f }, { "synAWave", 15.f }, { "synAWarpMode", 10.f }, { "synAWarp", 0.65f }, { "synAFiltTgt", 1.f }, { "synBWave", 22.f }, { "synBFiltTgt", 2.f }, { "synFiltRoute", 1.f }, { "synFAMode", 1.f }, { "synFBMode", 10.f }, { "synFBMix", 0.75f } } },
        { "Stereo Chamber Heavy Shot", { { "gsOn", 1.f }, { "gunLevel", 0.82f }, { "gsWidth", 0.75f }, { "gsReso", 0.62f }, { "gsResoFreq", 340.f }, { "gsSub", 0.78f }, { "gsHumanize", 0.35f }, { "gsMetal", 0.65f }, { "gateOn", 1.f }, { "gatePattern", 1.f } } },
        { "Kit: Riddim Pre-FX Crunch & Duck", { { "drOn", 1.f }, { "drTrigMode", 0.f }, { "drGlue", 0.65f }, { "drPunch", 0.55f }, { "drDuck", 0.72f }, { "drSwing", 0.25f }, { "drKOn", 1.f }, { "drSOn", 1.f }, { "drHOn", 1.f }, { "drHChoke", 1.f }, { "drXOn", 1.f }, { "drXToFx", 1.f }, { "drXDrive", 0.50f }, { "dtOn", 1.f } } },
        { "Kit: MIDI Drumpad Trap 808", { { "drOn", 1.f }, { "drTrigMode", 1.f }, { "drGlue", 0.50f }, { "drPunch", 0.70f }, { "drBOn", 1.f }, { "drBChoke", 1.f }, { "drBDrive", 0.45f }, { "drHChoke", 1.f }, { "drHPan", 0.35f } } },
        { "Studio: Backspin Vocal Reese", { { "dsOn", 1.f }, { "dsTrig", 1.f }, { "dsGap", 3.f }, { "dsGapMode", 5.f }, { "dsToneMode", 7.f }, { "dsToneGate", 0.65f }, { "dsNoiseMode", 5.f }, { "dsRollMode", 5.f }, { "dsRollSpread", 0.75f }, { "dsRollFlam", 0.55f }, { "dsImpMode", 5.f }, { "dsImpPump", 0.55f }, { "dsImpWidth", 0.85f } } },
        { "Studio: Quake Pitch-Dive Braam", { { "dsOn", 1.f }, { "dsTrig", 1.f }, { "dsGap", 4.f }, { "dsGapMode", 7.f }, { "dsToneMode", 5.f }, { "dsRollMode", 6.f }, { "dsRollFlam", 0.75f }, { "dsImpMode", 6.f }, { "dsImpPump", 0.45f }, { "dsImpWidth", 0.90f } } },
        { "Studio: Stutter Freeze Glitch", { { "dsOn", 1.f }, { "dsTrig", 1.f }, { "dsGap", 2.f }, { "dsGapMode", 6.f }, { "dsToneMode", 6.f }, { "dsToneGate", 0.80f }, { "dsToneGateRate", 4.f }, { "dsImpMode", 7.f }, { "dsImpPump", 0.70f } } },

        // ---- V4 Drop Studio, Noise, Rolls & Heavy Drop Presets (+16 Studio/Riser)
        { "Studio: Sub Rumble Earthquake 4B", { { "dsOn", 1.f }, { "dsTrig", 1.f }, { "dsBars", 3.f }, { "dsGap", 3.f }, { "dsGapMode", 7.f }, { "dsNoiseMode", 6.f }, { "dsNoiseLvl", 0.80f }, { "dsNoiseFreq", 0.80f }, { "dsNoiseReso", 0.55f }, { "dsRollMode", 7.f }, { "dsRollLvl", 0.72f }, { "dsImpMode", 6.f }, { "dsImpSub", 0.90f }, { "dsDropAutoMode", 1.f }, { "ottOn", 1.f }, { "ottDepth", 0.65f } } },
        { "Studio: Stadium Crowd Surge 8B", { { "dsOn", 1.f }, { "dsTrig", 1.f }, { "dsBars", 4.f }, { "dsGap", 3.f }, { "dsGapMode", 2.f }, { "dsToneMode", 0.f }, { "dsToneLvl", 0.62f }, { "dsNoiseMode", 7.f }, { "dsNoiseLvl", 0.78f }, { "dsNoiseMotion", 0.70f }, { "dsRollMode", 11.f }, { "dsRollLvl", 0.75f }, { "dsImpMode", 2.f }, { "dsImpLvl", 0.88f }, { "ottOn", 1.f }, { "ottDepth", 0.60f } } },
        { "Studio: Laser Rain Psy-Rise 4B", { { "dsOn", 1.f }, { "dsTrig", 1.f }, { "dsBars", 3.f }, { "dsGap", 2.f }, { "dsGapMode", 3.f }, { "dsCurveShape", 4.f }, { "dsToneMode", 4.f }, { "dsToneLvl", 0.68f }, { "dsNoiseMode", 8.f }, { "dsNoiseLvl", 0.75f }, { "dsRollMode", 10.f }, { "dsImpMode", 3.f }, { "dsImpLvl", 0.85f } } },
        { "Studio: Analog Tape Flutter Build", { { "dsOn", 1.f }, { "dsTrig", 1.f }, { "dsBars", 3.f }, { "dsGap", 4.f }, { "dsGapMode", 1.f }, { "dsToneMode", 7.f }, { "dsNoiseMode", 9.f }, { "dsNoiseLvl", 0.72f }, { "dsRollMode", 13.f }, { "dsImpMode", 4.f }, { "dsImpLvl", 0.82f } } },
        { "Studio: Formant Gale Talking Rise", { { "dsOn", 1.f }, { "dsTrig", 1.f }, { "dsBars", 3.f }, { "dsGap", 2.f }, { "dsGapMode", 2.f }, { "dsToneMode", 5.f }, { "dsToneLvl", 0.65f }, { "dsNoiseMode", 10.f }, { "dsNoiseLvl", 0.75f }, { "dsNoiseReso", 0.65f }, { "dsRollMode", 9.f }, { "dsImpMode", 7.f } } },
        { "Studio: Phaser Abyss Psy-Spin 4B", { { "dsOn", 1.f }, { "dsTrig", 1.f }, { "dsBars", 3.f }, { "dsGap", 3.f }, { "dsGapMode", 5.f }, { "dsNoiseMode", 11.f }, { "dsNoiseLvl", 0.76f }, { "dsNoiseReso", 0.70f }, { "dsRollMode", 8.f }, { "dsImpMode", 4.f }, { "dsImpWidth", 0.90f } } },
        { "Studio: Amen Breakbeat Escalator", { { "dsOn", 1.f }, { "dsTrig", 1.f }, { "dsBars", 2.f }, { "dsGap", 1.f }, { "dsGapMode", 5.f }, { "dsToneMode", 3.f }, { "dsNoiseMode", 5.f }, { "dsRollMode", 12.f }, { "dsRollLvl", 0.82f }, { "dsRollAccel", 0.78f }, { "dsImpMode", 1.f } } },
        { "Studio: Half-Time Tom Cannon 4B", { { "dsOn", 1.f }, { "dsTrig", 1.f }, { "dsBars", 3.f }, { "dsGap", 3.f }, { "dsGapMode", 7.f }, { "dsNoiseMode", 6.f }, { "dsRollMode", 8.f }, { "dsRollLvl", 0.82f }, { "dsRollSpread", 0.70f }, { "dsImpMode", 6.f }, { "dsImpPunch", 0.85f } } },
        { "Studio: Dubstep 16th Snare Swarm", { { "dsOn", 1.f }, { "dsTrig", 1.f }, { "dsBars", 3.f }, { "dsGap", 2.f }, { "dsGapMode", 4.f }, { "dsToneMode", 6.f }, { "dsNoiseMode", 2.f }, { "dsRollMode", 9.f }, { "dsRollLvl", 0.85f }, { "dsRollFlam", 0.65f }, { "dsImpMode", 1.f }, { "ottOn", 1.f }, { "ottDepth", 0.72f } } },
        { "Studio: Glitch Stutter Fracture 2B", { { "dsOn", 1.f }, { "dsTrig", 1.f }, { "dsBars", 2.f }, { "dsGap", 2.f }, { "dsGapMode", 6.f }, { "dsToneMode", 6.f }, { "dsNoiseMode", 4.f }, { "dsRollMode", 10.f }, { "dsRollLvl", 0.78f }, { "dsFxStutter", 0.65f }, { "dsImpMode", 7.f } } },
        { "Studio: Orchestral Brass Stabs 4B", { { "dsOn", 1.f }, { "dsTrig", 1.f }, { "dsBars", 3.f }, { "dsGap", 3.f }, { "dsGapMode", 0.f }, { "dsToneMode", 3.f }, { "dsToneLvl", 0.70f }, { "dsNoiseMode", 7.f }, { "dsRollMode", 11.f }, { "dsRollLvl", 0.78f }, { "dsImpMode", 2.f }, { "dsImpDecay", 2.2f } } },
        { "Studio: Rim Shot Techno Climb", { { "dsOn", 1.f }, { "dsTrig", 1.f }, { "dsBars", 3.f }, { "dsGap", 2.f }, { "dsGapMode", 3.f }, { "dsToneMode", 1.f }, { "dsNoiseMode", 8.f }, { "dsRollMode", 13.f }, { "dsRollLvl", 0.76f }, { "dsFxHp", 0.75f }, { "dsImpMode", 3.f } } },
        { "Studio: Auto-Morph Build -> Drop", { { "dsOn", 1.f }, { "dsTrig", 1.f }, { "dsBars", 3.f }, { "dsGap", 2.f }, { "dsGapMode", 2.f }, { "dsNoiseMode", 6.f }, { "dsRollMode", 7.f }, { "dsImpMode", 1.f }, { "dsDropAutoMode", 1.f }, { "dsDropSndOn", 1.f }, { "dsDropSndMode", 0.f }, { "ottOn", 1.f }, { "ottDepth", 0.65f } } },
        { "Studio: Snap Drop Impact Morph", { { "dsOn", 1.f }, { "dsTrig", 1.f }, { "dsBars", 2.f }, { "dsGap", 2.f }, { "dsGapMode", 4.f }, { "dsNoiseMode", 10.f }, { "dsRollMode", 9.f }, { "dsImpMode", 7.f }, { "dsDropAutoMode", 2.f }, { "dsDropSndOn", 1.f }, { "dsDropSndMode", 1.f }, { "ottOn", 1.f }, { "ottDepth", 0.70f } } },
        { "Riser: Infinite Formant Hurricane", { { "dsOn", 1.f }, { "dsTrig", 1.f }, { "dsBars", 4.f }, { "dsGap", 3.f }, { "dsCurveShape", 1.f }, { "dsToneMode", 5.f }, { "dsToneLvl", 0.68f }, { "dsNoiseMode", 10.f }, { "dsNoiseLvl", 0.78f }, { "dsRollMode", 4.f }, { "dsFxWash", 0.68f }, { "dsImpMode", 4.f } } },
        { "Riser: Subterranean Pressure Valve", { { "dsOn", 1.f }, { "dsTrig", 1.f }, { "dsBars", 4.f }, { "dsGap", 4.f }, { "dsGapMode", 2.f }, { "dsToneMode", 7.f }, { "dsToneStart", -1.f }, { "dsNoiseMode", 6.f }, { "dsNoiseLvl", 0.80f }, { "dsRollMode", 1.f }, { "dsImpMode", 6.f }, { "dsImpSub", 0.90f } } },

        // ---- V4 Heavy Drums & Fills (+10 Kit)
        { "Kit: Half-Time Tearout Stomp", { { "drOn", 1.f }, { "drKOn", 1.f }, { "drKPat", 8.f }, { "drSOn", 1.f }, { "drSPat", 9.f }, { "drHOn", 1.f }, { "drHPat", 10.f }, { "drBOn", 1.f }, { "drBPat", 8.f }, { "drGlue", 0.72f }, { "drPunch", 0.68f }, { "drDuck", 0.75f }, { "drLevel", 0.82f } } },
        { "Kit: Double-Kick Metal Machine", { { "drOn", 1.f }, { "drKOn", 1.f }, { "drKPat", 9.f }, { "drKDrive", 0.35f }, { "drSOn", 1.f }, { "drSPat", 8.f }, { "drHOn", 1.f }, { "drHPat", 11.f }, { "drXOn", 1.f }, { "drXPat", 9.f }, { "drGlue", 0.68f }, { "drPunch", 0.75f } } },
        { "Kit: Amen Jungle Chop Kit", { { "drOn", 1.f }, { "drKOn", 1.f }, { "drKPat", 10.f }, { "drSOn", 1.f }, { "drSPat", 10.f }, { "drHOn", 1.f }, { "drHPat", 12.f }, { "drTOn", 1.f }, { "drTPat", 10.f }, { "drSwing", 0.14f }, { "drGlue", 0.62f } } },
        { "Kit: DnB Two-Step Break", { { "drOn", 1.f }, { "drKOn", 1.f }, { "drKPat", 11.f }, { "drSOn", 1.f }, { "drSPat", 11.f }, { "drHOn", 1.f }, { "drHPat", 13.f }, { "drSwing", 0.10f }, { "drPunch", 0.72f }, { "drDuck", 0.65f } } },
        { "Kit: Riddim Pocket Bounce", { { "drOn", 1.f }, { "drKOn", 1.f }, { "drKPat", 12.f }, { "drSOn", 1.f }, { "drSPat", 12.f }, { "drHOn", 1.f }, { "drHPat", 14.f }, { "drBOn", 1.f }, { "drBPat", 12.f }, { "drDuck", 0.78f }, { "drGlue", 0.65f } } },
        { "Kit: Gun-Layer Snare Smacker", { { "drOn", 1.f }, { "drKOn", 1.f }, { "drKPat", 13.f }, { "drSOn", 1.f }, { "drSPat", 13.f }, { "drSToFx", 1.f }, { "drSDrive", 0.45f }, { "drXOn", 1.f }, { "drXPat", 13.f }, { "drGlue", 0.75f }, { "drLevel", 0.80f } } },
        { "Kit: 16th Trap Hat Hi-Speed", { { "drOn", 1.f }, { "drKOn", 1.f }, { "drKPat", 14.f }, { "drSOn", 1.f }, { "drSPat", 14.f }, { "drHOn", 1.f }, { "drHPat", 15.f }, { "drHChoke", 1.f }, { "drBOn", 1.f }, { "drBPat", 14.f }, { "drBDrive", 0.35f } } },
        { "Kit: Tom Cascade Tribal Fill", { { "drOn", 1.f }, { "drKOn", 1.f }, { "drKPat", 15.f }, { "drSOn", 1.f }, { "drSPat", 15.f }, { "drTOn", 1.f }, { "drTPat", 11.f }, { "drTPan", 0.35f }, { "drXOn", 1.f }, { "drXPat", 11.f }, { "drXPan", -0.35f } } },
        { "Kit: Sub-Dropped 808 Slammer", { { "drOn", 1.f }, { "drKOn", 1.f }, { "drKPat", 8.f }, { "drSOn", 1.f }, { "drSPat", 9.f }, { "drBOn", 1.f }, { "drBPat", 15.f }, { "drBPunch", 0.88f }, { "drBDrive", 0.48f }, { "drDuck", 0.80f }, { "dtOn", 1.f } } },
        { "Kit: Crushed Breakbeat Anvil", { { "drOn", 1.f }, { "drKOn", 1.f }, { "drKPat", 10.f }, { "drSOn", 1.f }, { "drSPat", 12.f }, { "drSToFx", 1.f }, { "drXOn", 1.f }, { "drXToFx", 1.f }, { "drClip", 0.50f }, { "drGlue", 0.78f }, { "distDrive", 14.f }, { "ottOn", 1.f }, { "ottDepth", 0.55f } } },

        // ---- V4 Heavier Bass FX Presets (+10 Heavy)
        { "Heavy: Subterranean Octave Crusher", { { "distMode", 7.f }, { "distDrive", 20.f }, { "distSplit", 120.f }, { "dtOn", 1.f }, { "subOn", 1.f }, { "subFreq", 95.f }, { "dtOct", 0.80f }, { "dtWeight", 0.70f }, { "dtThump", 0.65f }, { "dtSlam", 4.5f }, { "ottOn", 1.f }, { "ottDepth", 0.72f }, { "ottLowGain", 2.5f } } },
        { "Heavy: Dual-Comb Anvil Tearout", { { "distMode", 6.f }, { "distDrive", 24.f }, { "combOn", 1.f }, { "combFreq", 130.f }, { "combFb", 0.88f }, { "combMix", 0.58f }, { "comb2Freq", 195.f }, { "comb2Mix", 0.50f }, { "comb2Fb", -0.80f }, { "dtOn", 1.f }, { "dtWeight", 0.55f }, { "ottOn", 1.f }, { "ottDepth", 0.82f } } },
        { "Heavy: Diode Split Skull-Rattler", { { "distMode", 8.f }, { "distDrive", 24.f }, { "distSplit", 150.f }, { "filtOn", 1.f }, { "filtType", 0.f }, { "filtCutoff", 290.f }, { "filtReso", 0.68f }, { "filtLfo", 0.72f }, { "dtOn", 1.f }, { "dtSub", 0.65f }, { "dtBody", 3.5f }, { "ottOn", 1.f }, { "ottDepth", 0.78f } } },
        { "Heavy: Slew-Grit Riddim Hammer", { { "distMode", 11.f }, { "distDrive", 22.f }, { "lfoPattern", 2.f }, { "filtOn", 1.f }, { "filtType", 1.f }, { "filtCutoff", 380.f }, { "filtReso", 0.72f }, { "filtLfo", 0.78f }, { "dtOn", 1.f }, { "dtOct", 0.65f }, { "dtWeight", 0.60f }, { "ottOn", 1.f }, { "ottDepth", 0.75f } } },
        { "Heavy: Rectified Monster Roar", { { "distMode", 9.f }, { "distDrive", 22.f }, { "fmtOn", 1.f }, { "fmtBank", 2.f }, { "fmtLfo", 0.82f }, { "fmtReso", 0.72f }, { "fmtMix", 0.75f }, { "dtOn", 1.f }, { "dtWeight", 0.65f }, { "dtSlam", 4.0f }, { "ottOn", 1.f }, { "ottDepth", 0.75f } } },
        { "Heavy: Phased Sub Quake 808", { { "distMode", 3.f }, { "distDrive", 18.f }, { "phsOn", 1.f }, { "phsMode", 1.f }, { "phsFb", 0.82f }, { "phsCentre", 240.f }, { "phsMix", 0.62f }, { "dtOn", 1.f }, { "subOn", 1.f }, { "dtOct", 0.75f }, { "dtWeight", 0.75f }, { "dtThump", 0.72f }, { "ottOn", 1.f }, { "ottDepth", 0.65f } } },
        { "Heavy: Formant Throat Devastator", { { "distMode", 6.f }, { "distDrive", 24.f }, { "fmtOn", 1.f }, { "fmtBank", 4.f }, { "fmtVowel", 1.5f }, { "fmtLfo", 0.70f }, { "fmtMix", 0.80f }, { "rmOn", 1.f }, { "rmFreq", 68.f }, { "rmMix", 0.35f }, { "dtOn", 1.f }, { "dtWeight", 0.55f }, { "ottOn", 1.f }, { "ottDepth", 0.78f } } },
        { "Heavy: Gun-Chop Cannon Sub", { { "distMode", 7.f }, { "distDrive", 22.f }, { "gateOn", 1.f }, { "gatePattern", 1.f }, { "gatePunch", 0.85f }, { "gsOn", 1.f }, { "gunLevel", 0.78f }, { "gsSub", 0.85f }, { "gsMetal", 0.65f }, { "dtOn", 1.f }, { "dtOct", 0.60f }, { "dtSlam", 4.0f }, { "ottOn", 1.f }, { "ottDepth", 0.72f } } },
        { "Heavy: Dispersed Laser Sub-Slam", { { "distMode", 7.f }, { "distDrive", 20.f }, { "dspOn", 1.f }, { "dspAmount", 24.f }, { "dspFreq", 260.f }, { "dspSpread", 0.65f }, { "dspFb", 0.55f }, { "dtOn", 1.f }, { "subOn", 1.f }, { "dtOct", 0.70f }, { "dtThump", 0.75f }, { "ottOn", 1.f }, { "ottDepth", 0.72f } } },
        { "Heavy: Wall-of-Sound OTT Brick", { { "distMode", 6.f }, { "distDrive", 22.f }, { "distSplit", 110.f }, { "combOn", 1.f }, { "combFreq", 145.f }, { "combFb", 0.82f }, { "combMix", 0.42f }, { "ottOn", 1.f }, { "ottDepth", 0.88f }, { "ottLowGain", 2.0f }, { "ottHighGain", 2.5f }, { "ottClip", 0.45f }, { "dtOn", 1.f }, { "dtSlam", 3.5f } } },

        // ---- V4 Heavier Bass Synth Presets (+10 Synth)
        { "Synth: Briddim FM Machine-Gun", { { "synOn", 1.f }, { "synFmOs", 2.f }, { "synPlayMode", 1.f }, { "synAWave", 13.f }, { "synAWarpMode", 8.f }, { "synAWarp", 0.70f }, { "synBWave", 18.f }, { "synSubOn", 1.f }, { "synSubLvl", 0.82f }, { "gateOn", 1.f }, { "gatePattern", 8.f }, { "distMode", 7.f }, { "distDrive", 20.f }, { "ottOn", 1.f }, { "ottDepth", 0.75f } } },
        { "Synth: Seismik Sub + Fold Growl", { { "synOn", 1.f }, { "synPlayMode", 2.f }, { "synGlide", 42.f }, { "synAWave", 15.f }, { "synAWarpMode", 6.f }, { "synAWarp", 0.62f }, { "synSubShape", 3.f }, { "synSubLvl", 0.90f }, { "synSubDirect", 1.f }, { "synFAMode", 6.f }, { "synFACut", 320.f }, { "synFAEnv", 0.78f }, { "distMode", 6.f }, { "distDrive", 20.f }, { "ottOn", 1.f }, { "ottDepth", 0.72f } } },
        { "Synth: Triple-Stack Chordzilla", { { "synOn", 1.f }, { "synPlayMode", 0.f }, { "synAWave", 23.f }, { "synAUni", 7.f }, { "synAUniMode", 3.f }, { "synADet", 0.42f }, { "synBWave", 0.f }, { "synBUni", 5.f }, { "synBSemi", 7.f }, { "synFACut", 5200.f }, { "distMode", 0.f }, { "distDrive", 14.f }, { "ottOn", 1.f }, { "ottDepth", 0.68f } } },
        { "Synth: Square-Warp Hollow Clank", { { "synOn", 1.f }, { "synPlayMode", 1.f }, { "synAWave", 19.f }, { "synAWarpMode", 5.f }, { "synAWarp", 0.65f }, { "synBWave", 14.f }, { "synBSemi", 5.f }, { "combOn", 1.f }, { "combKeyTrack", 1.f }, { "combFb", -0.84f }, { "combMix", 0.55f }, { "distMode", 7.f }, { "distDrive", 18.f }, { "ottOn", 1.f } } },
        { "Synth: Vowel-Morph Yoi Cannon", { { "synOn", 1.f }, { "synPlayMode", 2.f }, { "synGlide", 38.f }, { "synAWave", 4.f }, { "synAPos", 0.48f }, { "synFAMode", 7.f }, { "synFACut", 420.f }, { "synFAEnv", 0.80f }, { "fmtOn", 1.f }, { "fmtBank", 1.f }, { "fmtLfo", 0.80f }, { "distMode", 9.f }, { "distDrive", 18.f }, { "ottOn", 1.f }, { "ottDepth", 0.72f } } },
        { "Synth: Split-Filter Screech Venom", { { "synOn", 1.f }, { "synFmOs", 1.f }, { "synAWave", 20.f }, { "synAFiltTgt", 1.f }, { "synBWave", 21.f }, { "synBOct", 1.f }, { "synBFiltTgt", 2.f }, { "synFiltRoute", 1.f }, { "synFAMode", 9.f }, { "synFBMode", 10.f }, { "synFBMix", 0.75f }, { "distMode", 8.f }, { "distDrive", 20.f }, { "ottOn", 1.f } } },
        { "Synth: Sub-Octave Phase-Lock Anvil", { { "synOn", 1.f }, { "synPlayMode", 1.f }, { "synAWave", 16.f }, { "synAPhaseRand", 0.0f }, { "synBWave", 12.f }, { "synBPhaseRand", 0.0f }, { "synSubLvl", 0.88f }, { "synSubDirect", 1.f }, { "synE3Amt", 24.f }, { "synE3D", 0.06f }, { "distMode", 11.f }, { "distDrive", 18.f }, { "ottOn", 1.f } } },
        { "Synth: Disperser Zap Detonator", { { "synOn", 1.f }, { "synPlayMode", 1.f }, { "synAWave", 18.f }, { "synE3Amt", 36.f }, { "synE3D", 0.08f }, { "dspOn", 1.f }, { "dspAmount", 28.f }, { "dspFreq", 320.f }, { "dspFb", 0.55f }, { "distMode", 7.f }, { "distDrive", 20.f }, { "ottOn", 1.f }, { "ottDepth", 0.75f } } },
        { "Synth: Unison-7 Reese Earthquake", { { "synOn", 1.f }, { "synPlayMode", 2.f }, { "synGlide", 110.f }, { "synAWave", 5.f }, { "synAUni", 7.f }, { "synADet", 0.48f }, { "synASpread", 1.0f }, { "synBWave", 15.f }, { "synBUni", 5.f }, { "synFACut", 1600.f }, { "synFBMode", 4.f }, { "synFBMix", 0.55f }, { "dtOn", 1.f }, { "dtOct", 0.65f }, { "distMode", 0.f }, { "distDrive", 16.f } } },
        // ---- Fleshy modern tearout: clean loud sub, heavy mids that never stop moving
        { "Flesh Peeler", { { "distMode", 6.f }, { "distDrive", 24.f }, { "fmtOn", 1.f }, { "fmtBank", 2.f }, { "fmtVowel", 1.5f }, { "fmtLfo", 0.75f }, { "fmtReso", 0.7f }, { "fmtMix", 0.85f }, { "lfoRate", 2.f }, { "lfoShape", 7.f }, { "combOn", 1.f }, { "combFreq", 180.f }, { "combFb", 0.6f }, { "combMix", 0.3f }, { "combLfo", 0.4f }, { "lfo2Rate", 4.f }, { "m1Src", 2.f }, { "m1Dst", 13.f }, { "m1Amt", 0.3f }, { "subOn", 1.f }, { "subFreq", 110.f }, { "distSplit", 130.f }, { "distTone", 18000.f }, { "dtOn", 1.f }, { "dtSub", 0.55f }, { "dtWeight", 0.5f }, { "dtFizz", 4.f }, { "dtGrowl", 2.f }, { "ottOn", 1.f }, { "ottDepth", 0.82f }, { "ottLowHz", 130.f }, { "ottHighGain", 3.f }, { "ottClip", 0.3f } } },
        { "Rubber Nose Chop", { { "distMode", 7.f }, { "distDrive", 22.f }, { "gateOn", 1.f }, { "gatePattern", 2.f }, { "gateRate", 2.f }, { "gateLen", 0.55f }, { "gatePunch", 0.6f }, { "rmOn", 1.f }, { "rmFreq", 120.f }, { "rmMix", 0.45f }, { "seqRate", 6.f }, { "seq1", 0.2f }, { "seq2", 0.9f }, { "seq3", 0.4f }, { "seq4", 1.0f }, { "seq5", 0.1f }, { "seq6", 0.7f }, { "seq7", 0.3f }, { "seq8", 0.85f }, { "seqLen", 8.f }, { "m1Src", 3.f }, { "m1Dst", 39.f }, { "m1Amt", 0.6f }, { "fmtOn", 1.f }, { "fmtLfo", 0.6f }, { "fmtShift", 3.f }, { "fmtMix", 0.7f }, { "lfoRate", 4.f }, { "lfoShape", 4.f }, { "subOn", 1.f }, { "subFreq", 110.f }, { "distSplit", 130.f }, { "distTone", 18000.f }, { "dtOn", 1.f }, { "dtSub", 0.55f }, { "dtWeight", 0.5f }, { "dtFizz", 4.f }, { "dtGrowl", 2.f }, { "ottOn", 1.f }, { "ottDepth", 0.82f }, { "ottLowHz", 130.f }, { "ottHighGain", 3.f }, { "ottClip", 0.3f } } },
        { "Never Lets Go", { { "distMode", 10.f }, { "distDrive", 22.f }, { "phsOn", 1.f }, { "phsMode", 1.f }, { "phsFb", 0.85f }, { "phsRate", 0.3f }, { "phsDepth", 0.8f }, { "phsMix", 0.55f }, { "combOn", 1.f }, { "combFreq", 140.f }, { "combFb", 0.85f }, { "combLfo", 0.6f }, { "combMix", 0.45f }, { "lfoRate", 1.f }, { "lfoShape", 0.f }, { "m1Src", 1.f }, { "m1Dst", 8.f }, { "m1Amt", 0.4f }, { "subOn", 1.f }, { "subFreq", 110.f }, { "distSplit", 130.f }, { "distTone", 18000.f }, { "dtOn", 1.f }, { "dtSub", 0.55f }, { "dtWeight", 0.5f }, { "dtFizz", 4.f }, { "dtGrowl", 2.f }, { "ottOn", 1.f }, { "ottDepth", 0.82f }, { "ottLowHz", 130.f }, { "ottHighGain", 3.f }, { "ottClip", 0.3f } } },
        { "Cell Division", { { "distMode", 9.f }, { "distDrive", 20.f }, { "rmOn", 1.f }, { "rmFreq", 88.f }, { "rmShape", 0.3f }, { "rmMix", 0.55f }, { "fsOn", 1.f }, { "fsShift", 35.f }, { "fsFb", 0.45f }, { "fsMix", 0.4f }, { "lfoRate", 4.f }, { "lfoShape", 1.f }, { "m1Src", 1.f }, { "m1Dst", 41.f }, { "m1Amt", 0.35f }, { "gateOn", 1.f }, { "gatePattern", 0.f }, { "gateRate", 2.f }, { "gateLen", 0.75f }, { "gateDepth", 0.6f }, { "subOn", 1.f }, { "subFreq", 110.f }, { "distSplit", 130.f }, { "distTone", 18000.f }, { "dtOn", 1.f }, { "dtSub", 0.55f }, { "dtWeight", 0.5f }, { "dtFizz", 4.f }, { "dtGrowl", 2.f }, { "ottOn", 1.f }, { "ottDepth", 0.82f }, { "ottLowHz", 130.f }, { "ottHighGain", 3.f }, { "ottClip", 0.3f } } },
        { "Steel Throat", { { "distMode", 1.f }, { "distDrive", 26.f }, { "combOn", 1.f }, { "combFreq", 210.f }, { "combFb", 0.93f }, { "combDamp", 0.15f }, { "combLfo", 0.7f }, { "combMix", 0.55f }, { "combSpread", 0.4f }, { "comb2Freq", 315.f }, { "comb2Mix", 0.4f }, { "lfoRate", 4.f }, { "lfoShape", 3.f }, { "subOn", 1.f }, { "subFreq", 110.f }, { "distSplit", 130.f }, { "distTone", 18000.f }, { "dtOn", 1.f }, { "dtSub", 0.55f }, { "dtWeight", 0.5f }, { "dtFizz", 4.f }, { "dtGrowl", 2.f }, { "ottOn", 1.f }, { "ottDepth", 0.82f }, { "ottLowHz", 130.f }, { "ottHighGain", 3.f }, { "ottClip", 0.3f } } },
        { "Gnash Notch", { { "distMode", 11.f }, { "distDrive", 24.f }, { "filtOn", 1.f }, { "filtType", 6.f }, { "filtCutoff", 650.f }, { "filtReso", 0.25f }, { "filtLfo", 0.9f }, { "lfoRate", 5.f }, { "lfoShape", 6.f }, { "lfoSmooth", 4.f }, { "lfo2Rate", 4.f }, { "lfo2Shape", 3.f }, { "m1Src", 2.f }, { "m1Dst", 15.f }, { "m1Amt", 0.7f }, { "subOn", 1.f }, { "subFreq", 110.f }, { "distSplit", 130.f }, { "distTone", 18000.f }, { "dtOn", 1.f }, { "dtSub", 0.55f }, { "dtWeight", 0.5f }, { "dtFizz", 4.f }, { "dtGrowl", 2.f }, { "ottOn", 1.f }, { "ottDepth", 0.82f }, { "ottLowHz", 130.f }, { "ottHighGain", 3.f }, { "ottClip", 0.3f }, { "ottDepth", 0.45f }, { "ottUp", 0.2f } } },
        { "Dive Bomber Yoi", { { "distMode", 6.f }, { "distDrive", 22.f }, { "pbOn", 1.f }, { "pbMode", 2.f }, { "pbRate", 2.f }, { "pbBend", -12.f }, { "pbTime", 0.4f }, { "pbCurve", 1.6f }, { "fmtOn", 1.f }, { "fmtBank", 1.f }, { "fmtLfo", 0.7f }, { "fmtMix", 0.8f }, { "lfoRate", 2.f }, { "lfoShape", 7.f }, { "subOn", 1.f }, { "subFreq", 110.f }, { "distSplit", 130.f }, { "distTone", 18000.f }, { "dtOn", 1.f }, { "dtSub", 0.55f }, { "dtWeight", 0.5f }, { "dtFizz", 4.f }, { "dtGrowl", 2.f }, { "ottOn", 1.f }, { "ottDepth", 0.82f }, { "ottLowHz", 130.f }, { "ottHighGain", 3.f }, { "ottClip", 0.3f } } },
        { "Gut Punch Diode", { { "distMode", 8.f }, { "distDrive", 26.f }, { "filtOn", 1.f }, { "filtType", 7.f }, { "filtCutoff", 500.f }, { "filtReso", 0.6f }, { "filtEnv", 0.6f }, { "filtLfo", 0.3f }, { "gateOn", 1.f }, { "gatePattern", 1.f }, { "gateRate", 2.f }, { "gatePunch", 0.8f }, { "gunLevel", 0.3f }, { "subOn", 1.f }, { "subFreq", 110.f }, { "distSplit", 130.f }, { "distTone", 18000.f }, { "dtOn", 1.f }, { "dtSub", 0.55f }, { "dtWeight", 0.5f }, { "dtFizz", 4.f }, { "dtGrowl", 2.f }, { "ottOn", 1.f }, { "ottDepth", 0.82f }, { "ottLowHz", 130.f }, { "ottHighGain", 3.f }, { "ottClip", 0.3f } } },
        { "Snarl Engine", { { "distMode", 7.f }, { "distDrive", 22.f }, { "fkOn", 1.f }, { "fkShape", 1.f }, { "fkDepth", 0.9f }, { "fkShift", 1.2f }, { "fkLfo", 1.0f }, { "lfoRate", 3.f }, { "lfoShape", 7.f }, { "envAtt", 10.f }, { "envRel", 200.f }, { "m1Src", 4.f }, { "m1Dst", 26.f }, { "m1Amt", 0.5f }, { "subOn", 1.f }, { "subFreq", 110.f }, { "distSplit", 130.f }, { "distTone", 18000.f }, { "dtOn", 1.f }, { "dtSub", 0.55f }, { "dtWeight", 0.5f }, { "dtFizz", 4.f }, { "dtGrowl", 2.f }, { "ottOn", 1.f }, { "ottDepth", 0.82f }, { "ottLowHz", 130.f }, { "ottHighGain", 3.f }, { "ottClip", 0.3f } } },
        { "Robot Gargle", { { "distMode", 3.f }, { "distDrive", 22.f }, { "fmtOn", 1.f }, { "fmtBank", 3.f }, { "fmtLfo", 0.9f }, { "fmtReso", 0.75f }, { "lfoRate", 6.f }, { "lfoShape", 5.f }, { "lfoSmooth", 12.f }, { "dspOn", 1.f }, { "dspAmount", 10.f }, { "dspFreq", 500.f }, { "subOn", 1.f }, { "subFreq", 110.f }, { "distSplit", 130.f }, { "distTone", 18000.f }, { "dtOn", 1.f }, { "dtSub", 0.55f }, { "dtWeight", 0.5f }, { "dtFizz", 4.f }, { "dtGrowl", 2.f }, { "ottOn", 1.f }, { "ottDepth", 0.82f }, { "ottLowHz", 130.f }, { "ottHighGain", 3.f }, { "ottClip", 0.3f } } },
        { "Stepped Snarl Riddim", { { "distMode", 7.f }, { "distDrive", 22.f }, { "seqRate", 6.f }, { "seq1", 1.0f }, { "seq2", 0.3f }, { "seq3", 0.6f }, { "seq4", 0.1f }, { "seq5", 0.9f }, { "seq6", 0.45f }, { "seq7", 0.75f }, { "seq8", 0.2f }, { "seqLen", 8.f }, { "m1Src", 3.f }, { "m1Dst", 8.f }, { "m1Amt", 0.6f }, { "m2Src", 3.f }, { "m2Dst", 12.f }, { "m2Amt", 0.5f }, { "combOn", 1.f }, { "combFb", 0.8f }, { "combMix", 0.45f }, { "fmtOn", 1.f }, { "fmtLfo", 0.0f }, { "fmtMix", 0.6f }, { "gateOn", 1.f }, { "gatePattern", 3.f }, { "gateRate", 2.f }, { "gateLen", 0.7f }, { "subOn", 1.f }, { "subFreq", 110.f }, { "distSplit", 130.f }, { "distTone", 18000.f }, { "dtOn", 1.f }, { "dtSub", 0.55f }, { "dtWeight", 0.5f }, { "dtFizz", 4.f }, { "dtGrowl", 2.f }, { "ottOn", 1.f }, { "ottDepth", 0.82f }, { "ottLowHz", 130.f }, { "ottHighGain", 3.f }, { "ottClip", 0.3f } } },
        { "Drunk Meat Wobble", { { "distMode", 0.f }, { "distDrive", 26.f }, { "drkRate", 3.f }, { "drkStep", 0.5f }, { "m1Src", 15.f }, { "m1Dst", 13.f }, { "m1Amt", 0.5f }, { "m2Src", 15.f }, { "m2Dst", 15.f }, { "m2Amt", 0.4f }, { "filtOn", 1.f }, { "filtType", 4.f }, { "filtCutoff", 500.f }, { "filtReso", 0.55f }, { "filtLfo", 0.5f }, { "lfoRate", 4.f }, { "lfoShape", 0.f }, { "fmtOn", 1.f }, { "fmtMix", 0.6f }, { "subOn", 1.f }, { "subFreq", 110.f }, { "distSplit", 130.f }, { "distTone", 18000.f }, { "dtOn", 1.f }, { "dtSub", 0.55f }, { "dtWeight", 0.5f }, { "dtFizz", 4.f }, { "dtGrowl", 2.f }, { "ottOn", 1.f }, { "ottDepth", 0.82f }, { "ottLowHz", 130.f }, { "ottHighGain", 3.f }, { "ottClip", 0.3f } } },
        { "Wide Flesh Screech", { { "distMode", 5.f }, { "distDrive", 24.f }, { "phsOn", 1.f }, { "phsMode", 1.f }, { "phsFb", 0.7f }, { "phsRate", 0.6f }, { "phsMix", 0.5f }, { "fsOn", 1.f }, { "fsShift", 12.f }, { "fsSpread", 0.8f }, { "fsMix", 0.3f }, { "width", 1.4f }, { "lfoRate", 6.f }, { "lfoShape", 7.f }, { "fmtOn", 1.f }, { "fmtShift", 5.f }, { "fmtLfo", 0.7f }, { "fmtMix", 0.6f }, { "subOn", 1.f }, { "subFreq", 110.f }, { "distSplit", 130.f }, { "distTone", 18000.f }, { "dtOn", 1.f }, { "dtSub", 0.55f }, { "dtWeight", 0.5f }, { "dtFizz", 4.f }, { "dtGrowl", 2.f }, { "ottOn", 1.f }, { "ottDepth", 0.82f }, { "ottLowHz", 130.f }, { "ottHighGain", 3.f }, { "ottClip", 0.3f } } },
        { "Throat Ripper", { { "distMode", 6.f }, { "distDrive", 25.f }, { "fmtOn", 1.f }, { "fmtBank", 4.f }, { "fmtLfo", 0.85f }, { "fmtReso", 0.8f }, { "fmtMix", 0.9f }, { "lfoRate", 5.f }, { "lfoShape", 6.f }, { "combOn", 1.f }, { "combFreq", 260.f }, { "combFb", 0.75f }, { "combMix", 0.3f }, { "combLfo", 0.5f }, { "subOn", 1.f }, { "subFreq", 110.f }, { "distSplit", 130.f }, { "distTone", 18000.f }, { "dtOn", 1.f }, { "dtSub", 0.55f }, { "dtWeight", 0.5f }, { "dtFizz", 4.f }, { "dtGrowl", 2.f }, { "ottOn", 1.f }, { "ottDepth", 0.82f }, { "ottLowHz", 130.f }, { "ottHighGain", 3.f }, { "ottClip", 0.3f } } },
        { "Wook Whistle", { { "distMode", 0.f }, { "distDrive", 16.f }, { "fmtOn", 1.f }, { "fmtVowel", 2.f }, { "fmtReso", 0.95f }, { "fmtLfo", 0.3f }, { "fmtMix", 0.85f }, { "filtOn", 1.f }, { "filtType", 1.f }, { "filtCutoff", 700.f }, { "filtReso", 0.85f }, { "filtLfo", 0.4f }, { "lfoRate", 1.f }, { "lfoShape", 0.f }, { "pbOn", 1.f }, { "pbMode", 3.f }, { "pbRate", 1.f }, { "pbBend", 7.f }, { "pbTime", 0.5f }, { "spOn", 1.f }, { "spMode", 1.f }, { "spMix", 0.15f }, { "subOn", 1.f }, { "subFreq", 110.f }, { "distSplit", 130.f }, { "distTone", 18000.f }, { "dtOn", 1.f }, { "dtSub", 0.55f }, { "dtWeight", 0.5f }, { "dtFizz", 4.f }, { "dtGrowl", 2.f }, { "ottOn", 1.f }, { "ottDepth", 0.82f }, { "ottLowHz", 130.f }, { "ottHighGain", 3.f }, { "ottClip", 0.3f } } },
        { "Wook Gloop Slide", { { "distMode", 3.f }, { "distDrive", 18.f }, { "pbOn", 1.f }, { "pbMode", 1.f }, { "pbBend", -12.f }, { "pbTime", 0.3f }, { "pbCurve", 0.6f }, { "fmtOn", 1.f }, { "fmtBank", 1.f }, { "fmtLfo", 0.7f }, { "fmtReso", 0.75f }, { "lfoRate", 3.f }, { "lfoShape", 7.f }, { "phsOn", 1.f }, { "phsMode", 0.f }, { "phsFb", 0.6f }, { "phsMix", 0.4f }, { "subOn", 1.f }, { "subFreq", 110.f }, { "distSplit", 130.f }, { "distTone", 18000.f }, { "dtOn", 1.f }, { "dtSub", 0.55f }, { "dtWeight", 0.5f }, { "dtFizz", 4.f }, { "dtGrowl", 2.f }, { "ottOn", 1.f }, { "ottDepth", 0.82f }, { "ottLowHz", 130.f }, { "ottHighGain", 3.f }, { "ottClip", 0.3f } } },
        { "Alert Mainstage", { { "distMode", 7.f }, { "distDrive", 30.f }, { "gateOn", 1.f }, { "gatePattern", 0.f }, { "gateRate", 0.f }, { "gateLen", 0.8f }, { "gatePunch", 0.7f }, { "fmtOn", 1.f }, { "fmtVowel", 1.f }, { "fmtLfo", 0.5f }, { "fmtMix", 0.75f }, { "lfoRate", 4.f }, { "lfoShape", 7.f }, { "width", 1.3f }, { "chOn", 1.f }, { "chMix", 0.2f }, { "subOn", 1.f }, { "subFreq", 110.f }, { "distSplit", 130.f }, { "distTone", 18000.f }, { "dtOn", 1.f }, { "dtSub", 0.55f }, { "dtWeight", 0.5f }, { "dtFizz", 4.f }, { "dtGrowl", 2.f }, { "ottOn", 1.f }, { "ottDepth", 0.82f }, { "ottLowHz", 130.f }, { "ottHighGain", 3.f }, { "ottClip", 0.3f } } },
        { "Arc Welder Comb", { { "distMode", 6.f }, { "distDrive", 24.f }, { "combOn", 1.f }, { "combFreq", 160.f }, { "combFb", 0.9f }, { "combMix", 0.6f }, { "combDamp", 0.2f }, { "envAtt", 20.f }, { "envRel", 260.f }, { "m1Src", 4.f }, { "m1Dst", 8.f }, { "m1Amt", 0.8f }, { "filtOn", 1.f }, { "filtType", 1.f }, { "filtCutoff", 900.f }, { "filtReso", 0.5f }, { "filtLfo", 0.f }, { "m2Src", 4.f }, { "m2Dst", 15.f }, { "m2Amt", 0.5f }, { "gateOn", 1.f }, { "gatePattern", 2.f }, { "gateRate", 2.f }, { "gateLen", 0.85f }, { "subOn", 1.f }, { "subFreq", 110.f }, { "distSplit", 130.f }, { "distTone", 18000.f }, { "dtOn", 1.f }, { "dtSub", 0.55f }, { "dtWeight", 0.5f }, { "dtFizz", 4.f }, { "dtGrowl", 2.f }, { "ottOn", 1.f }, { "ottDepth", 0.82f }, { "ottLowHz", 130.f }, { "ottHighGain", 3.f }, { "ottClip", 0.3f } } },
        { "Zigzag Throat Vibrato", { { "distMode", 6.f }, { "distDrive", 24.f }, { "fmtOn", 1.f }, { "fmtBank", 2.f }, { "fmtLfo", 0.6f }, { "fmtReso", 0.8f }, { "fmtMix", 0.85f }, { "lfoRate", 2.f }, { "lfoShape", 0.f }, { "lfo2Rate", 8.f }, { "lfo2Shape", 1.f }, { "m1Src", 2.f }, { "m1Dst", 13.f }, { "m1Amt", 0.25f }, { "subOn", 1.f }, { "subFreq", 110.f }, { "distSplit", 130.f }, { "distTone", 18000.f }, { "dtOn", 1.f }, { "dtSub", 0.55f }, { "dtWeight", 0.5f }, { "dtFizz", 4.f }, { "dtGrowl", 2.f }, { "ottOn", 1.f }, { "ottDepth", 0.82f }, { "ottLowHz", 130.f }, { "ottHighGain", 3.f }, { "ottClip", 0.3f } } },
        { "Stutter Pull-Up", { { "distMode", 7.f }, { "distDrive", 24.f }, { "glOn", 1.f }, { "glGrid", 2.f }, { "glRate", 2.f }, { "glChance", 0.5f }, { "glPitch", 0.f }, { "gateOn", 1.f }, { "gatePattern", 7.f }, { "gateRate", 2.f }, { "gateLen", 0.6f }, { "fmtOn", 1.f }, { "fmtLfo", 0.5f }, { "lfoRate", 4.f }, { "lfoShape", 4.f }, { "subOn", 1.f }, { "subFreq", 110.f }, { "distSplit", 130.f }, { "distTone", 18000.f }, { "dtOn", 1.f }, { "dtSub", 0.55f }, { "dtWeight", 0.5f }, { "dtFizz", 4.f }, { "dtGrowl", 2.f }, { "ottOn", 1.f }, { "ottDepth", 0.82f }, { "ottLowHz", 130.f }, { "ottHighGain", 3.f }, { "ottClip", 0.3f } } },
        // ---- 150 more: every category
        { "Synth: Gutter Reese Saw", { { "synOn", 1.0f }, { "synPlayMode", 2.0f }, { "synGlide", 70.0f }, { "synAWave", 5.0f }, { "synAUni", 7.0f }, { "synADet", 0.45f }, { "synASpread", 0.9f }, { "synBWave", 0.0f }, { "synBUni", 5.0f }, { "synBDet", 0.3f }, { "synBOct", 0.0f }, { "synFAMode", 4.0f }, { "synFACut", 900.0f }, { "synFAReso", 0.35f }, { "synFAEnv", 0.3f }, { "distMode", 6.0f }, { "distDrive", 18.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f } } },
        { "Synth: Wobble Square Monster", { { "synOn", 1.0f }, { "synPlayMode", 1.0f }, { "synAWave", 4.0f }, { "synAPos", 0.5f }, { "synBWave", 1.0f }, { "synBOct", 1.0f }, { "synBLvl", 0.5f }, { "synFAMode", 1.0f }, { "synFACut", 700.0f }, { "synFAEnv", 0.4f }, { "distMode", 7.0f }, { "distDrive", 20.0f }, { "filtOn", 1.0f }, { "filtCutoff", 300.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.75f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f } } },
        { "Synth: FM Growl Engine", { { "synOn", 1.0f }, { "synFmOs", 2.0f }, { "synPlayMode", 1.0f }, { "synAWave", 13.0f }, { "synAWarpMode", 8.0f }, { "synAWarp", 0.6f }, { "synBWave", 6.0f }, { "synBSemi", 12.0f }, { "synFAMode", 6.0f }, { "synFACut", 420.0f }, { "synFAReso", 0.6f }, { "distMode", 6.0f }, { "distDrive", 22.0f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.7f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.78f } } },
        { "Synth: Sync Saw Screamer", { { "synOn", 1.0f }, { "synPlayMode", 0.0f }, { "synAWave", 0.0f }, { "synAWarpMode", 3.0f }, { "synAWarp", 0.75f }, { "synAUni", 3.0f }, { "synBWave", 2.0f }, { "synBSemi", 7.0f }, { "synFACut", 2800.0f }, { "synFAEnv", 0.5f }, { "distMode", 5.0f }, { "distDrive", 20.0f }, { "phsOn", 1.0f }, { "phsMode", 1.0f }, { "phsFb", 0.7f }, { "phsMix", 0.45f }, { "ottOn", 1.0f }, { "ottDepth", 0.8f } } },
        { "Synth: Hollow Wook Pipe", { { "synOn", 1.0f }, { "synPlayMode", 2.0f }, { "synGlide", 90.0f }, { "synAWave", 9.0f }, { "synAPos", 0.4f }, { "synBWave", 8.0f }, { "synBOct", 1.0f }, { "synBLvl", 0.35f }, { "synFAMode", 1.0f }, { "synFACut", 900.0f }, { "synFAReso", 0.6f }, { "fmtOn", 1.0f }, { "fmtReso", 0.9f }, { "fmtLfo", 0.4f }, { "lfoRate", 2.0f }, { "lfoShape", 0.0f }, { "distMode", 0.0f }, { "distDrive", 12.0f }, { "spOn", 1.0f }, { "spMix", 0.15f } } },
        { "Synth: Detuned Chord Stack", { { "synOn", 1.0f }, { "synPlayMode", 0.0f }, { "synAWave", 23.0f }, { "synAUni", 5.0f }, { "synADet", 0.35f }, { "synAOct", 0.0f }, { "synBWave", 5.0f }, { "synBOct", 1.0f }, { "synBUni", 3.0f }, { "synFACut", 4800.0f }, { "synFAEnv", 0.25f }, { "chOn", 1.0f }, { "chMix", 0.35f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.3f }, { "distDrive", 6.0f } } },
        { "Synth: Bit Shredder Mono", { { "synOn", 1.0f }, { "synPlayMode", 1.0f }, { "synAWave", 11.0f }, { "synAWarpMode", 7.0f }, { "synAWarp", 0.5f }, { "synNzOn", 1.0f }, { "synNzType", 2.0f }, { "synNzLvl", 0.25f }, { "distMode", 4.0f }, { "distDrive", 18.0f }, { "crOn", 1.0f }, { "crRate", 7000.0f }, { "crBits", 7.0f }, { "crMix", 0.4f }, { "ottOn", 1.0f }, { "ottDepth", 0.75f } } },
        { "Synth: Pluck Zap Lead", { { "synOn", 1.0f }, { "synPlayMode", 0.0f }, { "synAWave", 7.0f }, { "synAOct", 0.0f }, { "synE1D", 0.25f }, { "synE1S", 0.0f }, { "synE1R", 0.3f }, { "synE3Amt", 24.0f }, { "synE3D", 0.06f }, { "synFACut", 3500.0f }, { "synFAEnv", 0.6f }, { "distMode", 0.0f }, { "distDrive", 10.0f }, { "spOn", 1.0f }, { "spMode", 0.0f }, { "spTime", 2.0f }, { "spMix", 0.25f } } },
        { "Synth: Neuro Rolling Bass", { { "synOn", 1.0f }, { "synPlayMode", 2.0f }, { "synGlide", 40.0f }, { "synAWave", 15.0f }, { "synAWarpMode", 10.0f }, { "synAWarp", 0.55f }, { "synBWave", 22.0f }, { "synBSemi", -12.0f }, { "synFAMode", 4.0f }, { "synFACut", 600.0f }, { "synFAEnv", 0.55f }, { "distMode", 11.0f }, { "distDrive", 20.0f }, { "filtOn", 1.0f }, { "filtType", 4.0f }, { "filtCutoff", 500.0f }, { "filtReso", 0.5f }, { "filtLfo", 0.55f }, { "lfoRate", 6.0f }, { "lfoShape", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.75f } } },
        { "Colour: Minor Riddim Halo", { { "cbOn", 1.0f }, { "cbMix", 0.78f }, { "cbStereo", 0.75f }, { "ottOn", 1.0f }, { "ottDepth", 0.68f }, { "distMode", 7.0f }, { "distDrive", 18.0f }, { "filtOn", 1.0f }, { "filtCutoff", 300.0f }, { "filtReso", 0.55f }, { "filtLfo", 0.7f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f }, { "cbRoute", 0.0f }, { "cbHarmMode", 0.0f }, { "cbKey", 5.0f }, { "cbChord", 0.0f }, { "cbBlend", 0.25f }, { "cbSpecSnap", 0.86f }, { "cbSpecShimmer", 0.3f }, { "cbShGlue", 0.45f } } },
        { "Colour: Glass Chord Wobble", { { "cbOn", 1.0f }, { "cbMix", 0.78f }, { "cbStereo", 0.75f }, { "ottOn", 1.0f }, { "ottDepth", 0.68f }, { "distMode", 3.0f }, { "distDrive", 14.0f }, { "filtOn", 1.0f }, { "filtCutoff", 500.0f }, { "filtLfo", 0.6f }, { "lfoRate", 2.0f }, { "lfoShape", 0.0f }, { "cbRoute", 0.0f }, { "cbHarmMode", 0.0f }, { "cbKey", 0.0f }, { "cbChord", 1.0f }, { "cbBlend", 0.6f }, { "cbSpecSnap", 0.9f }, { "cbSpecShimmer", 0.5f }, { "cbShAir", 0.4f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.25f } } },
        { "Colour: Dark Modal Gong", { { "cbOn", 1.0f }, { "cbMix", 0.78f }, { "cbStereo", 0.75f }, { "ottOn", 1.0f }, { "ottDepth", 0.68f }, { "distMode", 6.0f }, { "distDrive", 16.0f }, { "cbRoute", 0.0f }, { "cbHarmMode", 0.0f }, { "cbKey", 2.0f }, { "cbChord", 8.0f }, { "cbBlend", 1.0f }, { "cbModalMode", 0.0f }, { "cbModalReso", 0.82f }, { "cbModalInharm", 0.3f }, { "cbModalExcite", 0.7f }, { "cbShWash", 0.4f } } },
        { "Colour: Tearout Pitchmap", { { "cbOn", 1.0f }, { "cbMix", 0.78f }, { "cbStereo", 0.75f }, { "ottOn", 1.0f }, { "ottDepth", 0.82f }, { "subOn", 1.0f }, { "subFreq", 110.0f }, { "distSplit", 130.0f }, { "distTone", 18000.0f }, { "dtOn", 1.0f }, { "dtSub", 0.55f }, { "dtWeight", 0.5f }, { "dtFizz", 4.0f }, { "dtGrowl", 2.0f }, { "ottLowHz", 130.0f }, { "ottHighGain", 3.0f }, { "ottClip", 0.3f }, { "distMode", 7.0f }, { "distDrive", 22.0f }, { "combOn", 1.0f }, { "combFreq", 180.0f }, { "combFb", 0.85f }, { "combMix", 0.45f }, { "cbRoute", 1.0f }, { "cbHarmMode", 0.0f }, { "cbKey", 5.0f }, { "cbChord", 0.0f }, { "cbBlend", 0.1f }, { "cbSpecSnap", 0.92f }, { "cbSpecTilt", 0.2f } } },
        { "Colour: Chillstep Shimmer", { { "cbOn", 1.0f }, { "cbMix", 0.78f }, { "cbStereo", 0.75f }, { "ottOn", 1.0f }, { "ottDepth", 0.68f }, { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.32f }, { "spSize", 0.75f }, { "spLow", 300.0f }, { "spHigh", 7000.0f }, { "chOn", 1.0f }, { "chMix", 0.3f }, { "distDrive", 8.0f }, { "cbRoute", 0.0f }, { "cbHarmMode", 0.0f }, { "cbKey", 9.0f }, { "cbChord", 1.0f }, { "cbBlend", 0.5f }, { "cbSpecSnap", 0.8f }, { "cbSpecShimmer", 0.7f }, { "cbShAir", 0.5f }, { "cbShChorus", 0.4f } } },
        { "Colour: Major Lift Growl", { { "cbOn", 1.0f }, { "cbMix", 0.78f }, { "cbStereo", 0.75f }, { "ottOn", 1.0f }, { "ottDepth", 0.68f }, { "distMode", 6.0f }, { "distDrive", 20.0f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.7f }, { "fmtMix", 0.7f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f }, { "cbRoute", 0.0f }, { "cbHarmMode", 0.0f }, { "cbKey", 7.0f }, { "cbChord", 2.0f }, { "cbBlend", 0.3f }, { "cbSpecSnap", 0.88f } } },
        { "Colour: Prism Bell Chop", { { "cbOn", 1.0f }, { "cbMix", 0.78f }, { "cbStereo", 0.75f }, { "ottOn", 1.0f }, { "ottDepth", 0.68f }, { "distMode", 1.0f }, { "distDrive", 16.0f }, { "gateOn", 1.0f }, { "gatePattern", 3.0f }, { "gateRate", 2.0f }, { "gateLen", 0.6f }, { "cbRoute", 0.0f }, { "cbHarmMode", 0.0f }, { "cbKey", 4.0f }, { "cbChord", 8.0f }, { "cbBlend", 0.9f }, { "cbModalReso", 0.7f }, { "cbPrismDepth", 0.6f } } },
        { "Colour: Wide Harmonic Wash", { { "cbOn", 1.0f }, { "cbMix", 0.78f }, { "cbStereo", 0.75f }, { "ottOn", 1.0f }, { "ottDepth", 0.68f }, { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.22f }, { "chOn", 1.0f }, { "chMix", 0.22f }, { "distMode", 0.0f }, { "distDrive", 10.0f }, { "cbRoute", 0.0f }, { "cbHarmMode", 0.0f }, { "cbKey", 0.0f }, { "cbChord", 1.0f }, { "cbBlend", 0.45f }, { "cbSpecShimmer", 0.55f }, { "cbShWash", 0.6f }, { "width", 1.4f } } },
        { "Wobble: Quarter Note Thump", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 240.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.75f }, { "lfoRate", 2.0f }, { "lfoShape", 0.0f }, { "distMode", 0.0f }, { "distDrive", 16.0f } } },
        { "Wobble: Sixteenth Riddim Roll", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 320.0f }, { "filtReso", 0.62f }, { "filtLfo", 0.72f }, { "lfoRate", 6.0f }, { "lfoShape", 7.0f }, { "distMode", 7.0f }, { "distDrive", 18.0f }, { "lfoPattern", 1.0f } } },
        { "Wobble: Triplet Flip Bounce", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 300.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.7f }, { "lfoRate", 5.0f }, { "lfoShape", 0.0f }, { "distMode", 6.0f }, { "distDrive", 18.0f }, { "lfoPattern", 3.0f } } },
        { "Wobble: Acid Ladder Wub", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "filtOn", 1.0f }, { "filtType", 5.0f }, { "filtCutoff", 260.0f }, { "filtReso", 0.75f }, { "filtLfo", 0.7f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f }, { "distMode", 3.0f }, { "distDrive", 16.0f } } },
        { "Wobble: Scream Filter Riddim", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "filtOn", 1.0f }, { "filtType", 7.0f }, { "filtCutoff", 420.0f }, { "filtReso", 0.55f }, { "filtLfo", 0.7f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f }, { "distMode", 7.0f }, { "distDrive", 20.0f } } },
        { "Riddim Pocket Square", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 280.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.72f }, { "lfoRate", 4.0f }, { "lfoShape", 4.0f }, { "distMode", 1.0f }, { "distDrive", 18.0f }, { "gateOn", 1.0f }, { "gatePattern", 3.0f }, { "gateRate", 2.0f }, { "gateLen", 0.7f } } },
        { "Riddim Stepped Seq Wub", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 300.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.0f }, { "lfoRate", 4.0f }, { "lfoShape", 0.0f }, { "seq1", 1.0f }, { "seq2", 0.2f }, { "seq3", 0.6f }, { "seq4", 0.3f }, { "seq5", 0.9f }, { "seq6", 0.1f }, { "seq7", 0.7f }, { "seq8", 0.4f }, { "seqLen", 8.0f }, { "m1Src", 3.0f }, { "m1Dst", 15.0f }, { "m1Amt", 0.7f }, { "seqRate", 6.0f }, { "distMode", 7.0f }, { "distDrive", 18.0f } } },
        { "Riddim Speed-Up Wub", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 300.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.72f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f }, { "lfoPattern", 4.0f }, { "distMode", 7.0f }, { "distDrive", 18.0f } } },
        { "Wonk Walk Vowels", { { "fmtOn", 1.0f }, { "fmtMix", 0.8f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "subOn", 1.0f }, { "fmtLfo", 0.8f }, { "lfoRate", 4.0f }, { "lfoShape", 6.0f }, { "lfoPattern", 8.0f }, { "distMode", 3.0f }, { "distDrive", 14.0f } } },
        { "Yoi Factory", { { "fmtOn", 1.0f }, { "fmtMix", 0.8f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "subOn", 1.0f }, { "fmtBank", 1.0f }, { "fmtLfo", 0.85f }, { "fmtReso", 0.7f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f }, { "distMode", 6.0f }, { "distDrive", 18.0f } } },
        { "Monster Mouth", { { "fmtOn", 1.0f }, { "fmtMix", 0.8f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "subOn", 1.0f }, { "fmtBank", 2.0f }, { "fmtLfo", 0.7f }, { "fmtReso", 0.75f }, { "lfoRate", 2.0f }, { "lfoShape", 0.0f }, { "distMode", 6.0f }, { "distDrive", 20.0f } } },
        { "Robot Speech", { { "fmtOn", 1.0f }, { "fmtMix", 0.8f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "subOn", 1.0f }, { "fmtBank", 3.0f }, { "fmtLfo", 0.9f }, { "lfoRate", 6.0f }, { "lfoShape", 5.0f }, { "lfoSmooth", 6.0f }, { "distMode", 4.0f }, { "distDrive", 14.0f } } },
        { "Throat Singer", { { "fmtOn", 1.0f }, { "fmtMix", 0.8f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "subOn", 1.0f }, { "fmtBank", 4.0f }, { "fmtLfo", 0.5f }, { "fmtReso", 0.85f }, { "lfoRate", 1.0f }, { "lfoShape", 1.0f }, { "distMode", 3.0f }, { "distDrive", 12.0f }, { "spOn", 1.0f }, { "spMix", 0.15f } } },
        { "Drunk Vowel Wander", { { "fmtOn", 1.0f }, { "fmtMix", 0.8f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "subOn", 1.0f }, { "fmtLfo", 0.0f }, { "drkRate", 1.5f }, { "drkStep", 0.5f }, { "distMode", 3.0f }, { "distDrive", 14.0f }, { "m1Src", 15.0f }, { "m1Dst", 12.0f }, { "m1Amt", 0.8f }, { "m2Src", 15.0f }, { "m2Dst", 13.0f }, { "m2Amt", 0.25f } } },
        { "Seq Vowel Talk", { { "fmtOn", 1.0f }, { "fmtMix", 0.8f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "subOn", 1.0f }, { "fmtLfo", 0.0f }, { "seqRate", 4.0f }, { "seq1", 0.0f }, { "seq2", 0.5f }, { "seq3", 1.0f }, { "seq4", 0.25f }, { "seq5", 0.75f }, { "seq6", 0.1f }, { "seq7", 0.9f }, { "seq8", 0.4f }, { "seqLen", 8.0f }, { "m1Src", 3.0f }, { "m1Dst", 12.0f }, { "m1Amt", 0.9f }, { "distMode", 6.0f }, { "distDrive", 16.0f } } },
        { "Wonky Pitch Wah", { { "fmtOn", 1.0f }, { "fmtMix", 0.8f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "subOn", 1.0f }, { "fmtLfo", 0.6f }, { "lfoRate", 5.0f }, { "lfoShape", 6.0f }, { "pbOn", 1.0f }, { "pbMode", 5.0f }, { "pbBend", 3.0f }, { "lfo2Rate", 5.0f }, { "lfo2Shape", 6.0f }, { "distMode", 3.0f }, { "distDrive", 14.0f } } },
        { "Formant Shift Glider", { { "fmtOn", 1.0f }, { "fmtMix", 0.8f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "subOn", 1.0f }, { "fmtLfo", 0.4f }, { "lfoRate", 2.0f }, { "lfoShape", 0.0f }, { "lfo2Rate", 1.0f }, { "lfo2Shape", 1.0f }, { "m1Src", 2.0f }, { "m1Dst", 13.0f }, { "m1Amt", 0.5f }, { "distMode", 0.0f }, { "distDrive", 14.0f } } },
        { "Bouncy Bubble Vowel", { { "fmtOn", 1.0f }, { "fmtMix", 0.8f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "subOn", 1.0f }, { "fmtLfo", 0.75f }, { "lfoRate", 7.0f }, { "lfoShape", 0.0f }, { "fmtShift", 4.0f }, { "gateOn", 1.0f }, { "gatePattern", 4.0f }, { "gateRate", 1.0f }, { "gateLen", 0.65f }, { "distMode", 3.0f }, { "distDrive", 12.0f } } },
        { "Rust Bucket Comb", { { "subOn", 1.0f }, { "subFreq", 110.0f }, { "distSplit", 130.0f }, { "distTone", 18000.0f }, { "dtOn", 1.0f }, { "dtSub", 0.55f }, { "dtWeight", 0.5f }, { "dtFizz", 4.0f }, { "dtGrowl", 2.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.82f }, { "ottLowHz", 130.0f }, { "ottHighGain", 3.0f }, { "ottClip", 0.3f }, { "distMode", 6.0f }, { "distDrive", 26.0f }, { "combOn", 1.0f }, { "combFreq", 150.0f }, { "combFb", 0.9f }, { "combMix", 0.55f }, { "combLfo", 0.5f }, { "lfoRate", 4.0f }, { "lfoShape", 6.0f } } },
        { "Chainsaw Formant", { { "subOn", 1.0f }, { "subFreq", 110.0f }, { "distSplit", 130.0f }, { "distTone", 18000.0f }, { "dtOn", 1.0f }, { "dtSub", 0.55f }, { "dtWeight", 0.5f }, { "dtFizz", 4.0f }, { "dtGrowl", 2.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.82f }, { "ottLowHz", 130.0f }, { "ottHighGain", 3.0f }, { "ottClip", 0.3f }, { "distMode", 7.0f }, { "distDrive", 26.0f }, { "fmtOn", 1.0f }, { "fmtBank", 2.0f }, { "fmtLfo", 0.8f }, { "fmtMix", 0.8f }, { "lfoRate", 6.0f }, { "lfoShape", 7.0f } } },
        { "Fold Grinder", { { "subOn", 1.0f }, { "subFreq", 110.0f }, { "distSplit", 130.0f }, { "distTone", 18000.0f }, { "dtOn", 1.0f }, { "dtSub", 0.55f }, { "dtWeight", 0.5f }, { "dtFizz", 4.0f }, { "dtGrowl", 2.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.82f }, { "ottLowHz", 130.0f }, { "ottHighGain", 3.0f }, { "ottClip", 0.3f }, { "distMode", 9.0f }, { "distDrive", 24.0f }, { "filtOn", 1.0f }, { "filtType", 7.0f }, { "filtCutoff", 600.0f }, { "filtReso", 0.5f }, { "filtLfo", 0.6f }, { "lfoRate", 5.0f }, { "lfoShape", 6.0f } } },
        { "Dual Comb Gnaw", { { "subOn", 1.0f }, { "subFreq", 110.0f }, { "distSplit", 130.0f }, { "distTone", 18000.0f }, { "dtOn", 1.0f }, { "dtSub", 0.55f }, { "dtWeight", 0.5f }, { "dtFizz", 4.0f }, { "dtGrowl", 2.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.82f }, { "ottLowHz", 130.0f }, { "ottHighGain", 3.0f }, { "ottClip", 0.3f }, { "distMode", 6.0f }, { "distDrive", 24.0f }, { "combOn", 1.0f }, { "combFreq", 170.0f }, { "combFb", 0.86f }, { "combMix", 0.5f }, { "comb2Freq", 255.0f }, { "comb2Mix", 0.45f }, { "lfo2Rate", 4.0f }, { "lfo2Shape", 3.0f }, { "m1Src", 2.0f }, { "m1Dst", 9.0f }, { "m1Amt", 0.5f } } },
        { "Snapping Jaw Gate", { { "subOn", 1.0f }, { "subFreq", 110.0f }, { "distSplit", 130.0f }, { "distTone", 18000.0f }, { "dtOn", 1.0f }, { "dtSub", 0.55f }, { "dtWeight", 0.5f }, { "dtFizz", 4.0f }, { "dtGrowl", 2.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.82f }, { "ottLowHz", 130.0f }, { "ottHighGain", 3.0f }, { "ottClip", 0.3f }, { "distMode", 7.0f }, { "distDrive", 24.0f }, { "gateOn", 1.0f }, { "gatePattern", 2.0f }, { "gateRate", 3.0f }, { "gateLen", 0.5f }, { "gatePunch", 0.8f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.7f }, { "lfoRate", 4.0f }, { "lfoShape", 4.0f } } },
        { "Ringing Teeth", { { "subOn", 1.0f }, { "subFreq", 110.0f }, { "distSplit", 130.0f }, { "distTone", 18000.0f }, { "dtOn", 1.0f }, { "dtSub", 0.55f }, { "dtWeight", 0.5f }, { "dtFizz", 4.0f }, { "dtGrowl", 2.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.82f }, { "ottLowHz", 130.0f }, { "ottHighGain", 3.0f }, { "ottClip", 0.3f }, { "distMode", 1.0f }, { "distDrive", 24.0f }, { "rmOn", 1.0f }, { "rmFreq", 240.0f }, { "rmShape", 0.5f }, { "rmMix", 0.5f }, { "lfo2Rate", 6.0f }, { "lfo2Shape", 5.0f }, { "m1Src", 2.0f }, { "m1Dst", 39.0f }, { "m1Amt", 0.5f } } },
        { "Rectified Howl", { { "subOn", 1.0f }, { "subFreq", 110.0f }, { "distSplit", 130.0f }, { "distTone", 18000.0f }, { "dtOn", 1.0f }, { "dtSub", 0.55f }, { "dtWeight", 0.5f }, { "dtFizz", 4.0f }, { "dtGrowl", 2.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.82f }, { "ottLowHz", 130.0f }, { "ottHighGain", 3.0f }, { "ottClip", 0.3f }, { "distMode", 5.0f }, { "distDrive", 24.0f }, { "phsOn", 1.0f }, { "phsMode", 1.0f }, { "phsFb", 0.85f }, { "phsMix", 0.6f }, { "phsRate", 0.5f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.6f }, { "lfoRate", 3.0f }, { "lfoShape", 7.0f } } },
        { "Glitch Gnasher", { { "subOn", 1.0f }, { "subFreq", 110.0f }, { "distSplit", 130.0f }, { "distTone", 18000.0f }, { "dtOn", 1.0f }, { "dtSub", 0.55f }, { "dtWeight", 0.5f }, { "dtFizz", 4.0f }, { "dtGrowl", 2.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.82f }, { "ottLowHz", 130.0f }, { "ottHighGain", 3.0f }, { "ottClip", 0.3f }, { "distMode", 11.0f }, { "distDrive", 24.0f }, { "glOn", 1.0f }, { "glGrid", 2.0f }, { "glRate", 3.0f }, { "glChance", 0.4f }, { "glReverse", 0.3f }, { "combOn", 1.0f }, { "combFreq", 190.0f }, { "combFb", 0.8f }, { "combMix", 0.4f } } },
        { "Heavy: Tectonic Plate", { { "subOn", 1.0f }, { "subFreq", 100.0f }, { "distSplit", 120.0f }, { "dtOn", 1.0f }, { "dtSub", 0.7f }, { "dtWeight", 0.7f }, { "dtThump", 0.5f }, { "dtSlam", 4.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.75f }, { "ottLowGain", 2.0f }, { "distMode", 6.0f }, { "distDrive", 22.0f }, { "combOn", 1.0f }, { "combFreq", 140.0f }, { "combFb", 0.85f }, { "combMix", 0.45f }, { "combLfo", 0.4f }, { "lfoRate", 2.0f }, { "lfoShape", 0.0f } } },
        { "Heavy: Bunker Buster", { { "subOn", 1.0f }, { "subFreq", 100.0f }, { "distSplit", 120.0f }, { "dtOn", 1.0f }, { "dtSub", 0.7f }, { "dtWeight", 0.7f }, { "dtThump", 0.5f }, { "dtSlam", 4.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.75f }, { "ottLowGain", 2.0f }, { "distMode", 8.0f }, { "distDrive", 26.0f }, { "filtOn", 1.0f }, { "filtType", 4.0f }, { "filtCutoff", 420.0f }, { "filtReso", 0.55f }, { "filtLfo", 0.6f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f } } },
        { "Heavy: Octave Stomper", { { "subOn", 1.0f }, { "subFreq", 100.0f }, { "distSplit", 120.0f }, { "dtOn", 1.0f }, { "dtSub", 0.7f }, { "dtWeight", 0.7f }, { "dtThump", 0.5f }, { "dtSlam", 4.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.75f }, { "ottLowGain", 2.0f }, { "dtOct", 0.8f }, { "distMode", 7.0f }, { "distDrive", 20.0f }, { "gateOn", 1.0f }, { "gatePattern", 6.0f }, { "gateRate", 0.0f }, { "gateLen", 0.85f }, { "gatePunch", 0.7f } } },
        { "Heavy: Anvil Formant", { { "subOn", 1.0f }, { "subFreq", 100.0f }, { "distSplit", 120.0f }, { "dtOn", 1.0f }, { "dtSub", 0.7f }, { "dtWeight", 0.7f }, { "dtThump", 0.5f }, { "dtSlam", 4.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.75f }, { "ottLowGain", 2.0f }, { "distMode", 6.0f }, { "distDrive", 24.0f }, { "fmtOn", 1.0f }, { "fmtBank", 2.0f }, { "fmtLfo", 0.6f }, { "fmtMix", 0.75f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f } } },
        { "Heavy: Lava Flow", { { "subOn", 1.0f }, { "subFreq", 100.0f }, { "distSplit", 120.0f }, { "dtOn", 1.0f }, { "dtSub", 0.7f }, { "dtWeight", 0.7f }, { "dtThump", 0.5f }, { "dtSlam", 4.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.75f }, { "ottLowGain", 2.0f }, { "distMode", 3.0f }, { "distDrive", 22.0f }, { "filtOn", 1.0f }, { "filtCutoff", 380.0f }, { "filtReso", 0.5f }, { "filtLfo", 0.45f }, { "lfo3Rate", 1.0f }, { "lfo3Shape", 0.0f }, { "m1Src", 14.0f }, { "m1Dst", 15.0f }, { "m1Amt", 0.4f } } },
        { "Heavy: Concrete Mixer", { { "subOn", 1.0f }, { "subFreq", 100.0f }, { "distSplit", 120.0f }, { "dtOn", 1.0f }, { "dtSub", 0.7f }, { "dtWeight", 0.7f }, { "dtThump", 0.5f }, { "dtSlam", 4.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.75f }, { "ottLowGain", 2.0f }, { "distMode", 11.0f }, { "distDrive", 24.0f }, { "dspOn", 1.0f }, { "dspAmount", 16.0f }, { "dspFreq", 300.0f }, { "dspLfo", 0.5f }, { "lfoRate", 4.0f }, { "lfoShape", 1.0f } } },
        { "Heavy: Sub Earthquake", { { "subOn", 1.0f }, { "subFreq", 100.0f }, { "distSplit", 120.0f }, { "dtOn", 1.0f }, { "dtSub", 0.9f }, { "dtWeight", 0.9f }, { "dtThump", 0.5f }, { "dtSlam", 4.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.75f }, { "ottLowGain", 2.0f }, { "dtOct", 0.6f }, { "distMode", 0.0f }, { "distDrive", 20.0f }, { "filtOn", 1.0f }, { "filtCutoff", 250.0f }, { "filtReso", 0.55f }, { "filtLfo", 0.7f }, { "lfoRate", 2.0f }, { "lfoShape", 0.0f } } },
        { "LFO: Twin LFO Crossfire", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 320.0f }, { "filtReso", 0.55f }, { "filtLfo", 0.6f }, { "lfoRate", 4.0f }, { "lfoShape", 0.0f }, { "distMode", 7.0f }, { "distDrive", 18.0f }, { "lfo2Rate", 5.0f }, { "lfo2Shape", 1.0f }, { "m1Src", 2.0f }, { "m1Dst", 12.0f }, { "m1Amt", 0.6f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.0f }, { "fmtMix", 0.6f } } },
        { "LFO: Bar-Long Morph", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "distMode", 6.0f }, { "distDrive", 16.0f }, { "combOn", 1.0f }, { "combFreq", 200.0f }, { "combFb", 0.8f }, { "combMix", 0.45f }, { "lfo3Rate", 2.0f }, { "lfo3Shape", 1.0f }, { "m1Src", 14.0f }, { "m1Dst", 8.0f }, { "m1Amt", 0.5f }, { "m2Src", 14.0f }, { "m2Dst", 1.0f }, { "m2Amt", 0.3f } } },
        { "Seq: Comb Melody Line", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.45f }, { "distMode", 6.0f }, { "distDrive", 18.0f }, { "combOn", 1.0f }, { "combFb", 0.92f }, { "combMix", 0.7f }, { "combDamp", 0.1f }, { "seqRate", 6.0f }, { "seq1", 0.0f }, { "seq2", 0.42f }, { "seq3", 0.58f }, { "seq4", 0.25f }, { "seq5", 0.83f }, { "seq6", 0.42f }, { "seq7", 1.0f }, { "seq8", 0.58f }, { "seqLen", 8.0f }, { "m1Src", 3.0f }, { "m1Dst", 8.0f }, { "m1Amt", 0.8f } } },
        { "Seq: Gate Shuffle", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 400.0f }, { "filtReso", 0.5f }, { "filtLfo", 0.4f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f }, { "seq1", 1.0f }, { "seq2", 0.0f }, { "seq3", 1.0f }, { "seq4", 1.0f }, { "seq5", 0.0f }, { "seq6", 1.0f }, { "seq7", 0.0f }, { "seq8", 1.0f }, { "seq9", 1.0f }, { "seq10", 1.0f }, { "seq11", 0.0f }, { "seq12", 1.0f }, { "seq13", 0.0f }, { "seq14", 0.0f }, { "seq15", 1.0f }, { "seq16", 0.0f }, { "seqLen", 16.0f }, { "m1Src", 3.0f }, { "m1Dst", 35.0f }, { "m1Amt", 0.9f }, { "distMode", 7.0f }, { "distDrive", 18.0f }, { "seqRate", 6.0f }, { "seqGlide", 0.0f } } },
        { "Env: Pluck Opener", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "distMode", 3.0f }, { "distDrive", 16.0f }, { "filtOn", 1.0f }, { "filtType", 4.0f }, { "filtCutoff", 220.0f }, { "filtReso", 0.55f }, { "filtLfo", 0.0f }, { "envAtt", 2.0f }, { "envRel", 180.0f }, { "m1Src", 4.0f }, { "m1Dst", 15.0f }, { "m1Amt", 0.9f } } },
        { "Random: Sample & Hold Comb", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.45f }, { "distMode", 6.0f }, { "distDrive", 18.0f }, { "combOn", 1.0f }, { "combFb", 0.92f }, { "combMix", 0.7f }, { "combDamp", 0.1f }, { "rndRate", 6.0f }, { "rndSmooth", 0.1f }, { "m1Src", 5.0f }, { "m1Dst", 8.0f }, { "m1Amt", 0.95f } } },
        { "Drunk: Staggering Wub", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 300.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.5f }, { "lfoRate", 4.0f }, { "lfoShape", 0.0f }, { "distMode", 7.0f }, { "distDrive", 18.0f }, { "drkRate", 4.0f }, { "drkStep", 0.6f }, { "m1Src", 15.0f }, { "m1Dst", 15.0f }, { "m1Amt", 0.5f } } },
        { "Macro: Filth Fader", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 280.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.7f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f }, { "distMode", 7.0f }, { "distDrive", 12.0f }, { "mcFilth", 0.4f }, { "m1Src", 8.0f }, { "m1Dst", 1.0f }, { "m1Amt", 0.8f }, { "m2Src", 8.0f }, { "m2Dst", 21.0f }, { "m2Amt", 0.5f } } },
        { "Chill: Midnight Drive", { { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.32f }, { "spSize", 0.75f }, { "spLow", 300.0f }, { "spHigh", 7000.0f }, { "chOn", 1.0f }, { "chMix", 0.3f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 700.0f }, { "filtReso", 0.4f }, { "filtLfo", 0.4f }, { "lfoRate", 2.0f }, { "lfoShape", 0.0f }, { "lfoSmooth", 20.0f }, { "distDrive", 8.0f }, { "tpOn", 1.0f }, { "tpWarble", 0.2f } } },
        { "Chill: Velvet Sub Swell", { { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.32f }, { "spSize", 0.75f }, { "spLow", 300.0f }, { "spHigh", 7000.0f }, { "chOn", 1.0f }, { "chMix", 0.3f }, { "distDrive", 6.0f }, { "filtOn", 1.0f }, { "filtType", 4.0f }, { "filtCutoff", 500.0f }, { "filtReso", 0.35f }, { "filtLfo", 0.3f }, { "lfoRate", 1.0f }, { "lfoShape", 0.0f }, { "apOn", 1.0f }, { "apMode", 1.0f }, { "apRate", 2.0f }, { "apDepth", 0.3f } } },
        { "Chill: Glacier Pad", { { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.5f }, { "spSize", 0.9f }, { "spLow", 300.0f }, { "spHigh", 7000.0f }, { "chOn", 1.0f }, { "chMix", 0.3f }, { "distDrive", 4.0f }, { "scOn", 1.0f }, { "scSize", 300.0f }, { "scDensity", 24.0f }, { "scSpray", 500.0f }, { "scPitch", 12.0f }, { "scMix", 0.3f } } },
        { "Chill: Lofi Heartbeat", { { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.32f }, { "spSize", 0.75f }, { "spLow", 300.0f }, { "spHigh", 7000.0f }, { "chOn", 1.0f }, { "chMix", 0.3f }, { "distDrive", 6.0f }, { "tpOn", 1.0f }, { "tpWarble", 0.4f }, { "tpFlutter", 0.25f }, { "tpHiss", 0.15f }, { "tpAge", 0.5f }, { "crOn", 1.0f }, { "crRate", 16000.0f }, { "crBits", 12.0f }, { "crMix", 0.3f } } },
        { "Chill: Starlight Wobble", { { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.32f }, { "spSize", 0.75f }, { "spLow", 300.0f }, { "spHigh", 7000.0f }, { "chOn", 1.0f }, { "chMix", 0.3f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 900.0f }, { "filtReso", 0.35f }, { "filtLfo", 0.35f }, { "lfoRate", 1.0f }, { "lfoShape", 1.0f }, { "lfoSmooth", 25.0f }, { "distDrive", 6.0f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.3f }, { "fmtMix", 0.3f } } },
        { "Chill: Echo Valley", { { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 0.0f }, { "spMix", 0.35f }, { "spSize", 0.6f }, { "spLow", 300.0f }, { "spHigh", 7000.0f }, { "chOn", 1.0f }, { "chMix", 0.3f }, { "distDrive", 6.0f }, { "spTime", 1.0f }, { "filtOn", 1.0f }, { "filtCutoff", 1400.0f }, { "filtLfo", 0.25f }, { "lfoRate", 1.0f } } },
        { "Chill: Soft Focus Chorus", { { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.32f }, { "spSize", 0.75f }, { "spLow", 300.0f }, { "spHigh", 7000.0f }, { "chOn", 1.0f }, { "chMix", 0.55f }, { "distDrive", 5.0f }, { "chVoices", 2.0f }, { "chDetune", 0.5f }, { "chRate", 0.3f }, { "width", 1.5f } } },
        { "Chill: Weeping Vowel", { { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.32f }, { "spSize", 0.75f }, { "spLow", 300.0f }, { "spHigh", 7000.0f }, { "chOn", 1.0f }, { "chMix", 0.3f }, { "distDrive", 6.0f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.45f }, { "fmtReso", 0.6f }, { "fmtMix", 0.5f }, { "lfoRate", 1.0f }, { "lfoShape", 0.0f }, { "lfoSmooth", 30.0f } } },
        { "Chill: Dusk Riser", { { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.32f }, { "spSize", 0.75f }, { "spLow", 300.0f }, { "spHigh", 7000.0f }, { "chOn", 1.0f }, { "chMix", 0.3f }, { "distDrive", 6.0f }, { "riseOn", 1.0f }, { "riseAuto", 4.0f }, { "riseAmt", 1.0f }, { "riseNoise", 0.4f }, { "riseTone", 0.5f }, { "riseFilter", 0.5f }, { "riseWash", 0.6f } } },
        { "Flow: Ocean Current", { { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.22f }, { "chOn", 1.0f }, { "chMix", 0.22f }, { "distDrive", 10.0f }, { "filtOn", 1.0f }, { "filtCutoff", 600.0f }, { "filtReso", 0.45f }, { "filtLfo", 0.1f }, { "lfo3Rate", 0.0f }, { "lfo3Shape", 0.0f }, { "m1Src", 14.0f }, { "m1Dst", 15.0f }, { "m1Amt", 0.5f }, { "m2Src", 14.0f }, { "m2Dst", 34.0f }, { "m2Amt", 0.3f } } },
        { "Flow: Silk Ribbon", { { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.22f }, { "chOn", 1.0f }, { "chMix", 0.22f }, { "distMode", 3.0f }, { "distDrive", 12.0f }, { "phsOn", 1.0f }, { "phsMode", 0.0f }, { "phsRate", 0.08f }, { "phsDepth", 0.8f }, { "phsMix", 0.5f }, { "lfo3Rate", 1.0f }, { "lfo3Shape", 1.0f }, { "m1Src", 14.0f }, { "m1Dst", 18.0f }, { "m1Amt", 0.4f } } },
        { "Flow: Drifting Comb Haze", { { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.22f }, { "chOn", 1.0f }, { "chMix", 0.22f }, { "distMode", 6.0f }, { "distDrive", 14.0f }, { "combOn", 1.0f }, { "combFreq", 200.0f }, { "combFb", 0.75f }, { "combMix", 0.4f }, { "drkRate", 0.4f }, { "drkStep", 0.35f }, { "m1Src", 15.0f }, { "m1Dst", 8.0f }, { "m1Amt", 0.4f }, { "m2Src", 15.0f }, { "m2Dst", 9.0f }, { "m2Amt", 0.3f }, { "comb2Mix", 0.3f } } },
        { "Flow: Breathing Formant", { { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.22f }, { "chOn", 1.0f }, { "chMix", 0.22f }, { "distMode", 0.0f }, { "distDrive", 10.0f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.0f }, { "fmtMix", 0.6f }, { "lfo3Rate", 1.0f }, { "lfo3Shape", 0.0f }, { "m1Src", 14.0f }, { "m1Dst", 12.0f }, { "m1Amt", 0.7f } } },
        { "Flow: Aurora Shift", { { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.22f }, { "chOn", 1.0f }, { "chMix", 0.22f }, { "distDrive", 8.0f }, { "fsOn", 1.0f }, { "fsShift", 6.0f }, { "fsFb", 0.4f }, { "fsSpread", 0.7f }, { "fsMix", 0.35f }, { "lfo3Rate", 0.0f }, { "lfo3Shape", 1.0f }, { "m1Src", 14.0f }, { "m1Dst", 41.0f }, { "m1Amt", 0.3f } } },
        { "Flow: Tidal Width", { { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.22f }, { "chOn", 1.0f }, { "chMix", 0.22f }, { "distDrive", 10.0f }, { "apOn", 1.0f }, { "apMode", 0.0f }, { "apRate", 1.0f }, { "apShape", 0.0f }, { "apDepth", 0.6f }, { "apHaas", 10.0f }, { "filtOn", 1.0f }, { "filtCutoff", 900.0f }, { "filtLfo", 0.2f }, { "lfoRate", 1.0f } } },
        { "Flow: Slow Motion Riddim", { { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.22f }, { "chOn", 1.0f }, { "chMix", 0.22f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 400.0f }, { "filtReso", 0.5f }, { "filtLfo", 0.5f }, { "lfoRate", 2.0f }, { "lfoShape", 0.0f }, { "lfoSmooth", 30.0f }, { "distMode", 7.0f }, { "distDrive", 14.0f }, { "lfo3Rate", 1.0f }, { "lfo3Shape", 0.0f }, { "m1Src", 14.0f }, { "m1Dst", 16.0f }, { "m1Amt", 0.3f } } },
        { "Flow: Liquid Glass", { { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.3f }, { "chOn", 1.0f }, { "chMix", 0.22f }, { "distDrive", 6.0f }, { "dnOn", 1.0f }, { "dnSmear", 0.5f }, { "dnBlur", 0.3f } } },
        { "Flow: Wandering Grains", { { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.22f }, { "chOn", 1.0f }, { "chMix", 0.22f }, { "distDrive", 8.0f }, { "scOn", 1.0f }, { "scSize", 160.0f }, { "scDensity", 18.0f }, { "scSpray", 300.0f }, { "scMix", 0.35f }, { "drkRate", 0.5f }, { "drkStep", 0.4f }, { "m1Src", 15.0f }, { "m1Dst", 49.0f }, { "m1Amt", 0.3f } } },
        { "Twelve Gauge", { { "gsOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.75f }, { "subOn", 1.0f }, { "distMode", 1.0f }, { "distDrive", 20.0f }, { "gsTrig", 0.0f }, { "gatePattern", 1.0f }, { "gateOn", 1.0f }, { "gateRate", 2.0f }, { "gunLevel", 0.7f }, { "gsCrack", 0.9f }, { "gsBody", 0.8f }, { "gsPitch", 90.0f }, { "gsDrop", 0.7f } } },
        { "Laser Burst Chop", { { "gsOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.75f }, { "subOn", 1.0f }, { "distMode", 7.0f }, { "distDrive", 20.0f }, { "gsTrig", 5.0f }, { "gunLevel", 0.5f }, { "gsHigh", 0.8f }, { "gsHighTune", 4200.0f }, { "gsHighSweep", 0.8f }, { "gateOn", 1.0f }, { "gatePattern", 8.0f }, { "gateRate", 3.0f } } },
        { "Shotgun Stutter", { { "gsOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.75f }, { "subOn", 1.0f }, { "distMode", 6.0f }, { "distDrive", 22.0f }, { "gsTrig", 0.0f }, { "gateOn", 1.0f }, { "gatePattern", 7.0f }, { "gateRate", 2.0f }, { "gateLen", 0.5f }, { "gunLevel", 0.6f }, { "gsTail", 0.6f }, { "gsTailDec", 250.0f } } },
        { "Metal Plate Shots", { { "gsOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.75f }, { "subOn", 1.0f }, { "distMode", 1.0f }, { "distDrive", 20.0f }, { "gsTrig", 4.0f }, { "gunLevel", 0.55f }, { "gsMetal", 0.8f }, { "gsTailRing", 0.7f }, { "gateOn", 1.0f }, { "gatePattern", 9.0f }, { "gateRate", 0.0f } } },
        { "Cannon Halftime", { { "gsOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.75f }, { "subOn", 1.0f }, { "distMode", 8.0f }, { "distDrive", 22.0f }, { "gsTrig", 3.0f }, { "gunLevel", 0.7f }, { "gsBody", 1.0f }, { "gsPitch", 60.0f }, { "gsDrop", 0.8f }, { "gateOn", 1.0f }, { "gatePattern", 6.0f }, { "gateRate", 0.0f } } },
        { "Random Fire", { { "gsOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.75f }, { "subOn", 1.0f }, { "distMode", 7.0f }, { "distDrive", 20.0f }, { "gsTrig", 0.0f }, { "gateOn", 1.0f }, { "gatePattern", 10.0f }, { "gateRate", 2.0f }, { "gateVary", 0.6f }, { "gunLevel", 0.6f } } },
        { "Triplet Trigger", { { "gsOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.75f }, { "subOn", 1.0f }, { "distMode", 3.0f }, { "distDrive", 18.0f }, { "gsTrig", 0.0f }, { "gateOn", 1.0f }, { "gatePattern", 4.0f }, { "gateRate", 1.0f }, { "gunLevel", 0.5f }, { "gsCrack", 0.7f } } },
        { "Pitch: Octave Drop Bar", { { "pbOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "pbMode", 2.0f }, { "pbRate", 0.0f }, { "pbBend", -12.0f }, { "pbTime", 0.8f }, { "pbCurve", 1.2f }, { "distMode", 7.0f }, { "distDrive", 18.0f } } },
        { "Pitch: Up-Down Siren", { { "pbOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "pbMode", 3.0f }, { "pbRate", 2.0f }, { "pbBend", 12.0f }, { "pbTime", 0.5f }, { "distMode", 6.0f }, { "distDrive", 18.0f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.5f } } },
        { "Pitch: Random Step Glitch", { { "pbOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "pbMode", 6.0f }, { "pbRate", 6.0f }, { "pbBend", 12.0f }, { "distMode", 7.0f }, { "distDrive", 20.0f }, { "gateOn", 1.0f }, { "gatePattern", 0.0f }, { "gateRate", 2.0f }, { "gateLen", 0.8f } } },
        { "Pitch: LFO Vibrato Growl", { { "pbOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "pbMode", 5.0f }, { "pbBend", 1.0f }, { "lfo2Rate", 6.0f }, { "lfo2Shape", 0.0f }, { "distMode", 6.0f }, { "distDrive", 20.0f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.7f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f } } },
        { "Pitch: Scoop Up Riddim", { { "pbOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "pbMode", 1.0f }, { "pbRate", 4.0f }, { "pbBend", -7.0f }, { "pbTime", 0.35f }, { "pbCurve", 0.7f }, { "distMode", 7.0f }, { "distDrive", 18.0f }, { "filtOn", 1.0f }, { "filtCutoff", 300.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.7f }, { "lfoRate", 4.0f } } },
        { "Pitch: Fifth Up Static", { { "pbOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "pbMode", 0.0f }, { "pbBend", 7.0f }, { "pbMix", 0.5f }, { "distMode", 3.0f }, { "distDrive", 16.0f } } },
        { "Pitch: Down Octave Layer", { { "pbOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "pbMode", 0.0f }, { "pbBend", -12.0f }, { "pbMix", 0.5f }, { "distMode", 6.0f }, { "distDrive", 20.0f }, { "combOn", 1.0f }, { "combFreq", 180.0f }, { "combFb", 0.8f }, { "combMix", 0.35f } } },
        { "Pitch: Per-Note Dive", { { "pbOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "pbMode", 4.0f }, { "pbRate", 4.0f }, { "pbBend", -12.0f }, { "pbTime", 0.5f }, { "pbCurve", 1.8f }, { "distMode", 6.0f }, { "distDrive", 20.0f } } },
        { "Pitch: Whammy Bend", { { "pbOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "pbMode", 1.0f }, { "pbRate", 2.0f }, { "pbBend", 12.0f }, { "pbTime", 0.6f }, { "pbCurve", 0.5f }, { "distMode", 5.0f }, { "distDrive", 18.0f }, { "phsOn", 1.0f }, { "phsMode", 1.0f }, { "phsMix", 0.4f } } },
        { "Pitch: Slow Detune Drift", { { "pbOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "pbMode", 5.0f }, { "pbBend", 0.5f }, { "lfo2Rate", 0.0f }, { "lfo2Shape", 0.0f }, { "distMode", 0.0f }, { "distDrive", 12.0f }, { "chOn", 1.0f }, { "chMix", 0.35f }, { "spOn", 1.0f }, { "spMix", 0.2f } } },
        { "Freaky Organ Tear", { { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "fkOn", 1.0f }, { "fkShape", 2.0f }, { "fkDepth", 0.85f }, { "fkShift", 1.0f }, { "fkLfo", 0.5f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f }, { "distMode", 6.0f }, { "distDrive", 20.0f } } },
        { "Freaky Vowel Spectra", { { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "fkOn", 1.0f }, { "fkShape", 3.0f }, { "fkDepth", 0.9f }, { "fkShift", 0.5f }, { "fkLfo", 0.7f }, { "lfoRate", 2.0f }, { "lfoShape", 0.0f }, { "distMode", 3.0f }, { "distDrive", 16.0f } } },
        { "Freaky Bell Harmonics", { { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "fkOn", 1.0f }, { "fkShape", 4.0f }, { "fkDepth", 0.8f }, { "fkShift", 2.0f }, { "fkLfo", 0.4f }, { "lfoRate", 1.0f }, { "distMode", 0.0f }, { "distDrive", 12.0f }, { "spOn", 1.0f }, { "spMix", 0.2f } } },
        { "Freaky Comb Spectrum", { { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "fkOn", 1.0f }, { "fkShape", 5.0f }, { "fkDepth", 0.9f }, { "fkShift", 1.5f }, { "fkLfo", 0.6f }, { "lfoRate", 4.0f }, { "lfoShape", 6.0f }, { "distMode", 7.0f }, { "distDrive", 20.0f } } },
        { "Freaky Saw Climber", { { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "fkOn", 1.0f }, { "fkShape", 0.0f }, { "fkDepth", 0.85f }, { "fkShift", 0.0f }, { "distMode", 6.0f }, { "distDrive", 18.0f }, { "lfo3Rate", 2.0f }, { "lfo3Shape", 3.0f }, { "m1Src", 14.0f }, { "m1Dst", 26.0f }, { "m1Amt", 0.6f } } },
        { "Smear Cloud Bass", { { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "dnOn", 1.0f }, { "dnSmear", 0.7f }, { "dnBlur", 0.5f }, { "dnCore", 1.2f }, { "distMode", 3.0f }, { "distDrive", 14.0f }, { "spOn", 1.0f }, { "spMix", 0.2f } } },
        { "Smear Attack Reverse", { { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "dnOn", 1.0f }, { "dnSmear", 0.55f }, { "dnAttack", 0.8f }, { "dnBlur", 0.3f }, { "distMode", 6.0f }, { "distDrive", 16.0f } } },
        { "Suppressed Smooth Riddim", { { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "flOn", 1.0f }, { "flDepth", 0.65f }, { "flSharp", 0.5f }, { "flSpeed", 0.6f }, { "distMode", 7.0f }, { "distDrive", 24.0f }, { "filtOn", 1.0f }, { "filtCutoff", 320.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.7f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f } } },
        { "Suppress Sidechain Pump", { { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "flOn", 1.0f }, { "flDepth", 0.5f }, { "flSide", 0.7f }, { "distMode", 6.0f }, { "distDrive", 20.0f }, { "drOn", 1.0f }, { "drKPat", 0.0f }, { "drSOn", 0.0f }, { "drHOn", 0.0f } } },
        { "Tape Warp Spectral", { { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "tpOn", 1.0f }, { "tpWarble", 0.6f }, { "tpFlutter", 0.4f }, { "tpDrive", 0.5f }, { "tpAge", 0.4f }, { "fkOn", 1.0f }, { "fkShape", 3.0f }, { "fkDepth", 0.6f }, { "fkLfo", 0.4f }, { "lfoRate", 2.0f }, { "distMode", 3.0f }, { "distDrive", 14.0f } } },
        { "Rack: Crushed Wub", { { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 300.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.7f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f }, { "crOn", 1.0f }, { "crRate", 6000.0f }, { "crBits", 6.0f }, { "crMix", 0.5f }, { "distMode", 0.0f }, { "distDrive", 16.0f } } },
        { "Rack: Ring Siren", { { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "rmOn", 1.0f }, { "rmFreq", 400.0f }, { "rmMix", 0.5f }, { "lfo2Rate", 1.0f }, { "lfo2Shape", 1.0f }, { "m1Src", 2.0f }, { "m1Dst", 39.0f }, { "m1Amt", 0.7f }, { "distMode", 6.0f }, { "distDrive", 18.0f } } },
        { "Rack: Shift Spiral Down", { { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "fsOn", 1.0f }, { "fsShift", -40.0f }, { "fsFb", 0.6f }, { "fsSpread", 0.5f }, { "fsMix", 0.5f }, { "distMode", 7.0f }, { "distDrive", 18.0f } } },
        { "Rack: Punch Transient", { { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "trOn", 1.0f }, { "trAttack", 0.8f }, { "trSustain", -0.4f }, { "distMode", 7.0f }, { "distDrive", 20.0f }, { "gateOn", 1.0f }, { "gatePattern", 2.0f }, { "gateRate", 2.0f } } },
        { "Rack: Reverse Glitch Cloud", { { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "glOn", 1.0f }, { "glGrid", 1.0f }, { "glRate", 1.0f }, { "glChance", 0.5f }, { "glPitch", 12.0f }, { "glReverse", 0.8f }, { "distMode", 6.0f }, { "distDrive", 18.0f }, { "spOn", 1.0f }, { "spMix", 0.3f }, { "spMode", 1.0f } } },
        { "Rack: Octave Glitch Drop", { { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "glOn", 1.0f }, { "glGrid", 2.0f }, { "glRate", 2.0f }, { "glChance", 0.5f }, { "glPitch", -12.0f }, { "distMode", 7.0f }, { "distDrive", 20.0f } } },
        { "Rack: 2-Bar Power Down", { { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "tsOn", 1.0f }, { "tsMode", 2.0f }, { "tsTime", 900.0f }, { "tsCurve", 0.3f }, { "distMode", 6.0f }, { "distDrive", 18.0f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.7f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f } } },
        { "Loop: Bar 2 Half-Speed Drop", { { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "subOn", 1.0f }, { "lpOn", 1.0f }, { "lpLen", 4.0f }, { "lpTrig", 1.0f }, { "lpSpeed", 2.0f }, { "lpFade", 0.2f }, { "distMode", 7.0f }, { "distDrive", 18.0f } } },
        { "Loop: Beat Repeat Double", { { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "subOn", 1.0f }, { "lpOn", 1.0f }, { "lpLen", 2.0f }, { "lpTrig", 3.0f }, { "lpSpeed", 3.0f }, { "distMode", 7.0f }, { "distDrive", 20.0f }, { "combOn", 1.0f }, { "combFb", 0.8f }, { "combMix", 0.35f } } },
        { "Loop: Eighth Stutter Fill", { { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "subOn", 1.0f }, { "lpOn", 1.0f }, { "lpLen", 1.0f }, { "lpTrig", 2.0f }, { "lpSpeed", 0.0f }, { "lpFade", 0.4f }, { "distMode", 6.0f }, { "distDrive", 18.0f } } },
        { "Loop: Reverse Half Bar", { { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "subOn", 1.0f }, { "lpOn", 1.0f }, { "lpLen", 3.0f }, { "lpTrig", 1.0f }, { "lpSpeed", 4.0f }, { "distMode", 3.0f }, { "distDrive", 14.0f }, { "spOn", 1.0f }, { "spMix", 0.2f } } },
        { "Scatter: Frozen Cloud", { { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "subOn", 1.0f }, { "scOn", 1.0f }, { "scFreeze", 0.0f }, { "scSize", 220.0f }, { "scDensity", 30.0f }, { "scSpray", 600.0f }, { "scReverse", 0.3f }, { "scMix", 0.45f }, { "distDrive", 10.0f }, { "spOn", 1.0f }, { "spMix", 0.25f } } },
        { "Scatter: Octave Sparkle", { { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "subOn", 1.0f }, { "scOn", 1.0f }, { "scSize", 60.0f }, { "scDensity", 40.0f }, { "scPitch", 12.0f }, { "scSpread", 12.0f }, { "scSpray", 200.0f }, { "scMix", 0.35f }, { "distMode", 3.0f }, { "distDrive", 14.0f } } },
        { "Scatter: Riddim Grain Chop", { { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "subOn", 1.0f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 300.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.7f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f }, { "scOn", 1.0f }, { "scSize", 40.0f }, { "scDensity", 24.0f }, { "scSpray", 80.0f }, { "scMix", 0.5f }, { "distMode", 7.0f }, { "distDrive", 18.0f } } },
        { "Scatter: Drunk Grains", { { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "subOn", 1.0f }, { "scOn", 1.0f }, { "scSize", 120.0f }, { "scDensity", 20.0f }, { "scSpray", 300.0f }, { "scMix", 0.4f }, { "drkRate", 2.0f }, { "drkStep", 0.5f }, { "m1Src", 15.0f }, { "m1Dst", 49.0f }, { "m1Amt", 0.4f }, { "m2Src", 15.0f }, { "m2Dst", 47.0f }, { "m2Amt", 0.3f }, { "distDrive", 12.0f } } },
        { "Cathedral Wub", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 320.0f }, { "filtReso", 0.55f }, { "filtLfo", 0.65f }, { "lfoRate", 4.0f }, { "lfoShape", 0.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.35f }, { "spSize", 0.9f }, { "spLow", 400.0f }, { "distMode", 7.0f }, { "distDrive", 16.0f } } },
        { "Dotted Echo Growl", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f }, { "spOn", 1.0f }, { "spMode", 0.0f }, { "spTime", 1.0f }, { "spMix", 0.3f }, { "spSize", 0.55f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.7f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f }, { "distMode", 6.0f }, { "distDrive", 18.0f } } },
        { "Small Room Punch", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f }, { "spOn", 1.0f }, { "spMode", 2.0f }, { "spMix", 0.2f }, { "spSize", 0.3f }, { "distMode", 7.0f }, { "distDrive", 20.0f }, { "gateOn", 1.0f }, { "gatePattern", 3.0f }, { "gateRate", 2.0f } } },
        { "Haas Wide Screech", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f }, { "apOn", 1.0f }, { "apMode", 0.0f }, { "apDepth", 0.0f }, { "apHaas", 18.0f }, { "distMode", 5.0f }, { "distDrive", 20.0f }, { "phsOn", 1.0f }, { "phsMode", 1.0f }, { "phsMix", 0.4f } } },
        { "Six Voice Ensemble", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f }, { "chOn", 1.0f }, { "chVoices", 2.0f }, { "chDetune", 0.6f }, { "chRate", 0.5f }, { "chSpread", 1.0f }, { "chMix", 0.55f }, { "distMode", 3.0f }, { "distDrive", 16.0f }, { "width", 1.4f } } },
        { "Ping Pong Pan", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f }, { "apOn", 1.0f }, { "apMode", 0.0f }, { "apRate", 4.0f }, { "apShape", 4.0f }, { "apDepth", 0.8f }, { "distMode", 7.0f }, { "distDrive", 18.0f }, { "spOn", 1.0f }, { "spMode", 0.0f }, { "spTime", 2.0f }, { "spMix", 0.2f } } },
        { "Tremolo Hall", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f }, { "apOn", 1.0f }, { "apMode", 1.0f }, { "apRate", 6.0f }, { "apDepth", 0.6f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.3f }, { "distMode", 6.0f }, { "distDrive", 16.0f } } },
        { "Mono Centre Tight", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f }, { "width", 0.4f }, { "distMode", 7.0f }, { "distDrive", 22.0f }, { "combOn", 1.0f }, { "combFreq", 180.0f }, { "combFb", 0.85f }, { "combMix", 0.45f } } },
        { "Width Breathing", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f }, { "distMode", 6.0f }, { "distDrive", 16.0f }, { "lfo2Rate", 1.0f }, { "lfo2Shape", 0.0f }, { "m1Src", 2.0f }, { "m1Dst", 34.0f }, { "m1Amt", 0.6f }, { "chOn", 1.0f }, { "chMix", 0.3f } } },
        { "Drop Glue Master", { { "dtOn", 1.0f }, { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.8f }, { "dtSlam", 6.0f }, { "dtSub", 0.6f }, { "dtBody", 2.0f }, { "dtGrowl", 2.0f }, { "dtFizz", 2.0f }, { "distMode", 7.0f }, { "distDrive", 18.0f }, { "combOn", 1.0f }, { "combFb", 0.8f }, { "combMix", 0.35f } } },
        { "Sidechain Ducker", { { "dtOn", 1.0f }, { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.8f }, { "dtDuck", 0.8f }, { "distMode", 6.0f }, { "distDrive", 20.0f }, { "drOn", 1.0f }, { "drKPat", 0.0f }, { "drSOn", 1.0f }, { "drHOn", 1.0f } } },
        { "Body Boost Growl", { { "dtOn", 1.0f }, { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.8f }, { "dtBody", 6.0f }, { "dtGrowl", 4.0f }, { "dtFizz", -2.0f }, { "distMode", 6.0f }, { "distDrive", 20.0f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.6f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f } } },
        { "Fizz Lifter", { { "dtOn", 1.0f }, { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.8f }, { "dtFizz", 7.0f }, { "dtGrowl", 1.0f }, { "distMode", 5.0f }, { "distDrive", 18.0f }, { "phsOn", 1.0f }, { "phsMode", 1.0f }, { "phsMix", 0.3f } } },
        { "Thump Focus", { { "dtOn", 1.0f }, { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.8f }, { "dtThump", 0.8f }, { "dtFocus", 80.0f }, { "dtWeight", 0.6f }, { "distMode", 7.0f }, { "distDrive", 20.0f }, { "gateOn", 1.0f }, { "gatePattern", 6.0f }, { "gateRate", 0.0f } } },
        { "Low Focus Tighten", { { "dtOn", 1.0f }, { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.8f }, { "dtFocus", 150.0f }, { "dtSub", 0.5f }, { "dtSlam", 3.0f }, { "distMode", 7.0f }, { "distDrive", 22.0f }, { "distSplit", 150.0f } } },
        { "Slam Limiter Riddim", { { "dtOn", 1.0f }, { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.8f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 300.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.7f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f }, { "dtSlam", 10.0f }, { "distMode", 7.0f }, { "distDrive", 18.0f } } },
        { "Clean Sub Splitter", { { "dtOn", 1.0f }, { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.8f }, { "subFreq", 120.0f }, { "distSplit", 140.0f }, { "dtSub", 0.7f }, { "distMode", 6.0f }, { "distDrive", 24.0f }, { "combOn", 1.0f }, { "combFb", 0.85f }, { "combMix", 0.45f } } },
        { "Gentle Master Polish", { { "dtOn", 1.0f }, { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.45f }, { "dtSlam", 2.0f }, { "dtBody", 1.0f }, { "dtFizz", 1.0f }, { "distMode", 0.0f }, { "distDrive", 8.0f }, { "spOn", 1.0f }, { "spMode", 2.0f }, { "spMix", 0.08f } } },
        { "Kit: Halftime Wub Session", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 280.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.7f }, { "lfoRate", 4.0f }, { "lfoShape", 0.0f }, { "drOn", 1.0f }, { "drKOn", 1.0f }, { "drSOn", 1.0f }, { "drHOn", 1.0f }, { "drKPat", 0.0f }, { "drSPat", 0.0f }, { "drHPat", 2.0f }, { "distMode", 0.0f }, { "distDrive", 16.0f } } },
        { "Kit: Tearout Pounder", { { "subOn", 1.0f }, { "subFreq", 110.0f }, { "distSplit", 130.0f }, { "distTone", 18000.0f }, { "dtOn", 1.0f }, { "dtSub", 0.55f }, { "dtWeight", 0.5f }, { "dtFizz", 4.0f }, { "dtGrowl", 2.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.82f }, { "ottLowHz", 130.0f }, { "ottHighGain", 3.0f }, { "ottClip", 0.3f }, { "drOn", 1.0f }, { "drKOn", 1.0f }, { "drSOn", 1.0f }, { "drHOn", 1.0f }, { "drKPat", 8.0f }, { "drSPat", 9.0f }, { "drHPat", 10.0f }, { "distMode", 7.0f }, { "distDrive", 24.0f }, { "combOn", 1.0f }, { "combFreq", 180.0f }, { "combFb", 0.85f }, { "combMix", 0.45f }, { "drGlue", 0.7f }, { "drPunch", 0.7f } } },
        { "Kit: Riddim Bounce Claps", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 300.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.72f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f }, { "drOn", 1.0f }, { "drKOn", 1.0f }, { "drSOn", 1.0f }, { "drHOn", 1.0f }, { "drKPat", 12.0f }, { "drSPat", 12.0f }, { "drHPat", 14.0f }, { "drXOn", 1.0f }, { "drXPat", 1.0f }, { "distMode", 7.0f }, { "distDrive", 18.0f } } },
        { "Kit: Chill Brush Beat", { { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.32f }, { "spSize", 0.75f }, { "spLow", 300.0f }, { "spHigh", 7000.0f }, { "chOn", 1.0f }, { "chMix", 0.3f }, { "drOn", 1.0f }, { "drKOn", 1.0f }, { "drSOn", 1.0f }, { "drHOn", 1.0f }, { "drKPat", 1.0f }, { "drSPat", 1.0f }, { "drHPat", 6.0f }, { "drLevel", 0.55f }, { "distDrive", 6.0f } } },
        { "Kit: 808 Trap Halftime", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "drOn", 1.0f }, { "drKOn", 1.0f }, { "drSOn", 1.0f }, { "drHOn", 1.0f }, { "drKPat", 14.0f }, { "drSPat", 14.0f }, { "drHPat", 15.0f }, { "drBOn", 1.0f }, { "drBPat", 14.0f }, { "drBDrive", 0.35f }, { "distMode", 6.0f }, { "distDrive", 16.0f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.6f }, { "lfoRate", 4.0f } } },
        { "Kit: Tribal Tom Wub", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 300.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.65f }, { "lfoRate", 5.0f }, { "lfoShape", 0.0f }, { "drOn", 1.0f }, { "drKOn", 1.0f }, { "drSOn", 0.0f }, { "drHOn", 1.0f }, { "drKPat", 4.0f }, { "drSPat", 0.0f }, { "drHPat", 6.0f }, { "drTOn", 1.0f }, { "drTPat", 2.0f }, { "distMode", 3.0f }, { "distDrive", 16.0f } } },
        { "Kit: Breakbeat Grit", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "drOn", 1.0f }, { "drKOn", 1.0f }, { "drSOn", 1.0f }, { "drHOn", 1.0f }, { "drKPat", 10.0f }, { "drSPat", 10.0f }, { "drHPat", 12.0f }, { "drClip", 0.5f }, { "distMode", 7.0f }, { "distDrive", 20.0f }, { "combOn", 1.0f }, { "combFb", 0.8f }, { "combMix", 0.35f } } },
        { "Riser: Washout Siren 4 Bars", { { "distDrive", 10.0f }, { "riseOn", 1.0f }, { "riseAuto", 3.0f }, { "riseAmt", 1.0f }, { "riseNoise", 0.5f }, { "riseTone", 0.7f }, { "risePitch", 12.0f }, { "riseWash", 0.7f }, { "riseWidth", 0.5f }, { "riseCurve", 1.4f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f } } },
        { "Riser: Snare Climb 1 Bar", { { "distMode", 7.0f }, { "distDrive", 16.0f }, { "riseOn", 1.0f }, { "riseAuto", 1.0f }, { "riseAmt", 1.0f }, { "riseNoise", 0.6f }, { "riseStutter", 0.9f }, { "riseFilter", 0.6f }, { "riseImpact", 0.8f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f } } },
        { "Riser: Filter Sweep 8 Bars", { { "distDrive", 10.0f }, { "riseOn", 1.0f }, { "riseAuto", 4.0f }, { "riseAmt", 1.0f }, { "riseNoise", 0.7f }, { "riseFilter", 0.9f }, { "riseTone", 0.2f }, { "riseCurve", 1.8f }, { "ottOn", 1.0f }, { "ottDepth", 0.5f } } },
        { "Build & Drop: Riddim 2 Bars", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 280.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.72f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f }, { "riseOn", 1.0f }, { "riseAuto", 2.0f }, { "riseAmt", 1.0f }, { "risePitch", 12.0f }, { "riseNoise", 0.6f }, { "riseStutter", 0.6f }, { "riseImpact", 0.9f }, { "distMode", 7.0f }, { "distDrive", 18.0f } } },
        { "Build & Drop: Heavy 4 Bars", { { "subOn", 1.0f }, { "subFreq", 100.0f }, { "distSplit", 120.0f }, { "dtOn", 1.0f }, { "dtSub", 0.7f }, { "dtWeight", 0.7f }, { "dtThump", 0.5f }, { "dtSlam", 4.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.75f }, { "ottLowGain", 2.0f }, { "riseOn", 1.0f }, { "riseAuto", 3.0f }, { "riseAmt", 1.0f }, { "risePitch", 7.0f }, { "riseNoise", 0.7f }, { "riseFilter", 0.7f }, { "riseImpact", 1.0f }, { "distMode", 8.0f }, { "distDrive", 24.0f } } },
        { "Studio: Classic 8-Bar Build", { { "dsOn", 1.0f }, { "dsTrig", 1.0f }, { "dsBars", 3.0f }, { "dsIntensity", 1.0f }, { "dsToneLvl", 0.55f }, { "dsNoiseLvl", 0.6f }, { "dsRollLvl", 0.65f }, { "dsImpLvl", 0.8f }, { "distDrive", 12.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f } } },
        { "Studio: Tearout Snare Storm", { { "dsOn", 1.0f }, { "dsTrig", 1.0f }, { "dsBars", 2.0f }, { "dsIntensity", 1.0f }, { "dsRollLvl", 0.9f }, { "dsRollAccel", 0.85f }, { "dsRollPitch", 14.0f }, { "dsNoiseLvl", 0.5f }, { "dsImpLvl", 1.0f }, { "dsImpSub", 0.9f }, { "distMode", 7.0f }, { "distDrive", 18.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.75f } } },
        // ---- 300 more: generated from hand-built archetypes, rendered and picked for distinctness
        { "Synth: Velvet Wub Machine", { { "synOn", 1.0f }, { "synPlayMode", 1.0f }, { "synAWave", 9.0f }, { "synAPos", 0.31f }, { "synBWave", 0.0f }, { "synBOct", 1.0f }, { "synBLvl", 0.4f }, { "synFAMode", 7.0f }, { "synFACut", 500.0f }, { "synFAReso", 0.5f }, { "synFAEnv", 0.3f }, { "distMode", 7.0f }, { "distDrive", 12.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 320.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.72f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f } } },
        { "Synth: Fat Growl Bass", { { "synOn", 1.0f }, { "synPlayMode", 1.0f }, { "synAWave", 7.0f }, { "synAPos", 0.68f }, { "synBWave", 8.0f }, { "synBOct", -1.0f }, { "synBLvl", 0.4f }, { "synFAMode", 7.0f }, { "synFACut", 1600.0f }, { "synFAReso", 0.65f }, { "synFAEnv", 0.7f }, { "distMode", 6.0f }, { "distDrive", 12.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "synAWarpMode", 3.0f }, { "synAWarp", 0.6f }, { "combOn", 1.0f }, { "combFb", 0.85f }, { "combMix", 0.45f } } },
        { "Synth: Vapor FM Growl", { { "synOn", 1.0f }, { "synPlayMode", 1.0f }, { "synAWave", 7.0f }, { "synAPos", 0.39f }, { "synBWave", 4.0f }, { "synBOct", -1.0f }, { "synBLvl", 0.4f }, { "synFAMode", 9.0f }, { "synFACut", 500.0f }, { "synFAReso", 0.3f }, { "synFAEnv", 0.3f }, { "distMode", 0.0f }, { "distDrive", 16.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "synFmOs", 2.0f }, { "synAWarpMode", 8.0f }, { "synAWarp", 0.6f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.6f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f } } },
        { "Synth: Neon Lead", { { "synOn", 1.0f }, { "synPlayMode", 2.0f }, { "synAWave", 0.0f }, { "synAPos", 0.32f }, { "synBWave", 17.0f }, { "synBOct", 1.0f }, { "synBLvl", 0.55f }, { "synFAMode", 4.0f }, { "synFACut", 4000.0f }, { "synFAReso", 0.5f }, { "synFAEnv", 0.7f }, { "distMode", 3.0f }, { "distDrive", 12.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "synAOct", 0.0f }, { "synAUni", 3.0f }, { "synADet", 0.2f }, { "synGlide", 50.0f }, { "phsOn", 1.0f }, { "phsMode", 1.0f }, { "phsMix", 0.3f } } },
        { "Synth: Dark Pluck", { { "synOn", 1.0f }, { "synPlayMode", 1.0f }, { "synAWave", 22.0f }, { "synAPos", 0.36f }, { "synBWave", 6.0f }, { "synBOct", 0.0f }, { "synBLvl", 0.65f }, { "synFAMode", 4.0f }, { "synFACut", 500.0f }, { "synFAReso", 0.3f }, { "synFAEnv", 0.3f }, { "distMode", 6.0f }, { "distDrive", 8.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "synE1D", 0.3f }, { "synE1S", 0.0f }, { "synE1R", 0.35f }, { "synE3Amt", 24.0f }, { "synE3D", 0.07f }, { "synAOct", 0.0f }, { "spOn", 1.0f }, { "spMode", 0.0f }, { "spMix", 0.25f } } },
        { "Synth: Glassy Reese", { { "synOn", 1.0f }, { "synPlayMode", 2.0f }, { "synAWave", 19.0f }, { "synAPos", 0.53f }, { "synBWave", 17.0f }, { "synBOct", -1.0f }, { "synBLvl", 0.4f }, { "synFAMode", 8.0f }, { "synFACut", 900.0f }, { "synFAReso", 0.5f }, { "synFAEnv", 0.7f }, { "distMode", 3.0f }, { "distDrive", 16.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "synAUni", 7.0f }, { "synADet", 0.4f }, { "synASpread", 0.9f }, { "synBUni", 5.0f }, { "synBDet", 0.3f }, { "synGlide", 80.0f } } },
        { "Synth: Hollow Pluck", { { "synOn", 1.0f }, { "synPlayMode", 0.0f }, { "synAWave", 22.0f }, { "synAPos", 0.29f }, { "synBWave", 12.0f }, { "synBOct", 0.0f }, { "synBLvl", 0.4f }, { "synFAMode", 8.0f }, { "synFACut", 1600.0f }, { "synFAReso", 0.3f }, { "synFAEnv", 0.5f }, { "distMode", 0.0f }, { "distDrive", 8.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "synE1D", 0.3f }, { "synE1S", 0.0f }, { "synE1R", 0.35f }, { "synE3Amt", 12.0f }, { "synE3D", 0.07f }, { "synAOct", 0.0f }, { "spOn", 1.0f }, { "spMode", 0.0f }, { "spMix", 0.25f } } },
        { "Synth: Gritty Growl Bass", { { "synOn", 1.0f }, { "synPlayMode", 1.0f }, { "synAWave", 23.0f }, { "synAPos", 0.22f }, { "synBWave", 17.0f }, { "synBOct", -1.0f }, { "synBLvl", 0.55f }, { "synFAMode", 7.0f }, { "synFACut", 500.0f }, { "synFAReso", 0.65f }, { "synFAEnv", 0.5f }, { "distMode", 3.0f }, { "distDrive", 20.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "synAWarpMode", 6.0f }, { "synAWarp", 0.6f }, { "combOn", 1.0f }, { "combFb", 0.85f }, { "combMix", 0.45f } } },
        { "Synth: Acid Pluck", { { "synOn", 1.0f }, { "synPlayMode", 2.0f }, { "synAWave", 22.0f }, { "synAPos", 0.6f }, { "synBWave", 17.0f }, { "synBOct", -1.0f }, { "synBLvl", 0.55f }, { "synFAMode", 7.0f }, { "synFACut", 500.0f }, { "synFAReso", 0.5f }, { "synFAEnv", 0.3f }, { "distMode", 3.0f }, { "distDrive", 8.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "synE1D", 0.3f }, { "synE1S", 0.0f }, { "synE1R", 0.35f }, { "synE3Amt", 24.0f }, { "synE3D", 0.07f }, { "synAOct", 0.0f }, { "spOn", 1.0f }, { "spMode", 0.0f }, { "spMix", 0.25f } } },
        { "Synth: Steel Pluck", { { "synOn", 1.0f }, { "synPlayMode", 0.0f }, { "synAWave", 13.0f }, { "synAPos", 0.55f }, { "synBWave", 5.0f }, { "synBOct", 1.0f }, { "synBLvl", 0.65f }, { "synFAMode", 6.0f }, { "synFACut", 900.0f }, { "synFAReso", 0.3f }, { "synFAEnv", 0.5f }, { "distMode", 3.0f }, { "distDrive", 8.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "synE1D", 0.3f }, { "synE1S", 0.0f }, { "synE1R", 0.35f }, { "synE3Amt", 24.0f }, { "synE3D", 0.07f }, { "synAOct", 0.0f }, { "spOn", 1.0f }, { "spMode", 0.0f }, { "spMix", 0.25f } } },
        { "Synth: Rubber FM Growl", { { "synOn", 1.0f }, { "synPlayMode", 1.0f }, { "synAWave", 7.0f }, { "synAPos", 0.2f }, { "synBWave", 8.0f }, { "synBOct", -1.0f }, { "synBLvl", 0.55f }, { "synFAMode", 6.0f }, { "synFACut", 1600.0f }, { "synFAReso", 0.3f }, { "synFAEnv", 0.5f }, { "distMode", 7.0f }, { "distDrive", 20.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "synFmOs", 2.0f }, { "synAWarpMode", 8.0f }, { "synAWarp", 0.6f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.6f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f } } },
        { "Synth: Chrome Wub Machine", { { "synOn", 1.0f }, { "synPlayMode", 1.0f }, { "synAWave", 23.0f }, { "synAPos", 0.49f }, { "synBWave", 8.0f }, { "synBOct", 1.0f }, { "synBLvl", 0.55f }, { "synFAMode", 7.0f }, { "synFACut", 900.0f }, { "synFAReso", 0.5f }, { "synFAEnv", 0.3f }, { "distMode", 7.0f }, { "distDrive", 20.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 320.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.72f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f } } },
        { "Synth: Obsidian Lead", { { "synOn", 1.0f }, { "synPlayMode", 2.0f }, { "synAWave", 9.0f }, { "synAPos", 0.29f }, { "synBWave", 21.0f }, { "synBOct", 0.0f }, { "synBLvl", 0.55f }, { "synFAMode", 9.0f }, { "synFACut", 4000.0f }, { "synFAReso", 0.65f }, { "synFAEnv", 0.5f }, { "distMode", 0.0f }, { "distDrive", 20.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "synAOct", 0.0f }, { "synAUni", 3.0f }, { "synADet", 0.2f }, { "synGlide", 50.0f }, { "phsOn", 1.0f }, { "phsMode", 1.0f }, { "phsMix", 0.3f } } },
        { "Synth: Plasma Growl Bass", { { "synOn", 1.0f }, { "synPlayMode", 1.0f }, { "synAWave", 4.0f }, { "synAPos", 0.65f }, { "synBWave", 17.0f }, { "synBOct", -1.0f }, { "synBLvl", 0.65f }, { "synFAMode", 8.0f }, { "synFACut", 3000.0f }, { "synFAReso", 0.65f }, { "synFAEnv", 0.7f }, { "distMode", 7.0f }, { "distDrive", 12.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "synAWarpMode", 3.0f }, { "synAWarp", 0.6f }, { "combOn", 1.0f }, { "combFb", 0.85f }, { "combMix", 0.45f } } },
        { "Synth: Lunar Lead", { { "synOn", 1.0f }, { "synPlayMode", 2.0f }, { "synAWave", 13.0f }, { "synAPos", 0.21f }, { "synBWave", 2.0f }, { "synBOct", 0.0f }, { "synBLvl", 0.4f }, { "synFAMode", 9.0f }, { "synFACut", 4000.0f }, { "synFAReso", 0.3f }, { "synFAEnv", 0.7f }, { "distMode", 0.0f }, { "distDrive", 16.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "synAOct", 0.0f }, { "synAUni", 3.0f }, { "synADet", 0.2f }, { "synGlide", 50.0f }, { "phsOn", 1.0f }, { "phsMode", 1.0f }, { "phsMix", 0.3f } } },
        { "Synth: Toxic Wub Machine", { { "synOn", 1.0f }, { "synPlayMode", 1.0f }, { "synAWave", 1.0f }, { "synAPos", 0.44f }, { "synBWave", 21.0f }, { "synBOct", 0.0f }, { "synBLvl", 0.4f }, { "synFAMode", 1.0f }, { "synFACut", 1600.0f }, { "synFAReso", 0.65f }, { "synFAEnv", 0.3f }, { "distMode", 3.0f }, { "distDrive", 16.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 320.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.72f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f } } },
        { "Synth: Frozen Pluck", { { "synOn", 1.0f }, { "synPlayMode", 2.0f }, { "synAWave", 5.0f }, { "synAPos", 0.63f }, { "synBWave", 0.0f }, { "synBOct", 1.0f }, { "synBLvl", 0.55f }, { "synFAMode", 9.0f }, { "synFACut", 500.0f }, { "synFAReso", 0.3f }, { "synFAEnv", 0.3f }, { "distMode", 0.0f }, { "distDrive", 8.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "synE1D", 0.3f }, { "synE1S", 0.0f }, { "synE1R", 0.35f }, { "synE3Amt", 24.0f }, { "synE3D", 0.07f }, { "synAOct", 0.0f }, { "spOn", 1.0f }, { "spMode", 0.0f }, { "spMix", 0.25f } } },
        { "Synth: Molten Reese", { { "synOn", 1.0f }, { "synPlayMode", 2.0f }, { "synAWave", 19.0f }, { "synAPos", 0.62f }, { "synBWave", 5.0f }, { "synBOct", 0.0f }, { "synBLvl", 0.55f }, { "synFAMode", 6.0f }, { "synFACut", 500.0f }, { "synFAReso", 0.3f }, { "synFAEnv", 0.7f }, { "distMode", 7.0f }, { "distDrive", 12.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "synAUni", 7.0f }, { "synADet", 0.4f }, { "synASpread", 0.9f }, { "synBUni", 5.0f }, { "synBDet", 0.3f }, { "synGlide", 80.0f } } },
        { "Synth: Ivory Growl Bass", { { "synOn", 1.0f }, { "synPlayMode", 1.0f }, { "synAWave", 1.0f }, { "synAPos", 0.53f }, { "synBWave", 5.0f }, { "synBOct", -1.0f }, { "synBLvl", 0.55f }, { "synFAMode", 4.0f }, { "synFACut", 500.0f }, { "synFAReso", 0.65f }, { "synFAEnv", 0.3f }, { "distMode", 7.0f }, { "distDrive", 20.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "synAWarpMode", 10.0f }, { "synAWarp", 0.6f }, { "combOn", 1.0f }, { "combFb", 0.85f }, { "combMix", 0.45f } } },
        { "Synth: Crimson Growl Bass", { { "synOn", 1.0f }, { "synPlayMode", 1.0f }, { "synAWave", 2.0f }, { "synAPos", 0.47f }, { "synBWave", 21.0f }, { "synBOct", -1.0f }, { "synBLvl", 0.55f }, { "synFAMode", 4.0f }, { "synFACut", 1600.0f }, { "synFAReso", 0.5f }, { "synFAEnv", 0.3f }, { "distMode", 0.0f }, { "distDrive", 12.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "synAWarpMode", 3.0f }, { "synAWarp", 0.6f }, { "combOn", 1.0f }, { "combFb", 0.85f }, { "combMix", 0.45f } } },
        { "Synth: Cobalt Wub Machine", { { "synOn", 1.0f }, { "synPlayMode", 1.0f }, { "synAWave", 23.0f }, { "synAPos", 0.33f }, { "synBWave", 21.0f }, { "synBOct", -1.0f }, { "synBLvl", 0.4f }, { "synFAMode", 4.0f }, { "synFACut", 900.0f }, { "synFAReso", 0.5f }, { "synFAEnv", 0.5f }, { "distMode", 0.0f }, { "distDrive", 20.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 320.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.72f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f } } },
        { "Synth: Phantom Wub Machine", { { "synOn", 1.0f }, { "synPlayMode", 1.0f }, { "synAWave", 19.0f }, { "synAPos", 0.51f }, { "synBWave", 0.0f }, { "synBOct", -1.0f }, { "synBLvl", 0.4f }, { "synFAMode", 1.0f }, { "synFACut", 500.0f }, { "synFAReso", 0.3f }, { "synFAEnv", 0.5f }, { "distMode", 6.0f }, { "distDrive", 16.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 320.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.72f }, { "lfoRate", 6.0f }, { "lfoShape", 7.0f } } },
        { "Colour: B Modal Wobble", { { "cbOn", 1.0f }, { "cbMix", 0.7f }, { "cbStereo", 0.75f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "cbRoute", 0.0f }, { "cbHarmMode", 0.0f }, { "cbKey", 11.0f }, { "cbChord", 0.0f }, { "cbBlend", 0.6f }, { "cbSpecSnap", 0.9f }, { "cbSpecShimmer", 0.2f }, { "distMode", 7.0f }, { "distDrive", 8.0f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 300.0f }, { "filtReso", 0.55f }, { "filtLfo", 0.7f }, { "lfoRate", 2.0f }, { "lfoShape", 7.0f } } },
        { "Colour: A Major Tearout", { { "cbOn", 1.0f }, { "cbMix", 0.8f }, { "cbStereo", 0.75f }, { "ottOn", 1.0f }, { "ottDepth", 0.82f }, { "cbRoute", 0.0f }, { "cbHarmMode", 0.0f }, { "cbKey", 9.0f }, { "cbChord", 1.0f }, { "cbBlend", 0.6f }, { "cbSpecSnap", 0.9f }, { "cbSpecShimmer", 0.2f }, { "distMode", 6.0f }, { "distDrive", 22.0f }, { "subOn", 1.0f }, { "subFreq", 110.0f }, { "distSplit", 130.0f }, { "distTone", 18000.0f }, { "dtOn", 1.0f }, { "dtSub", 0.55f }, { "dtWeight", 0.5f }, { "dtFizz", 4.0f }, { "dtGrowl", 2.0f }, { "ottLowHz", 130.0f }, { "ottHighGain", 3.0f }, { "ottClip", 0.3f }, { "combOn", 1.0f }, { "combFb", 0.85f }, { "combMix", 0.4f } } },
        { "Colour: C# Prism Growl", { { "cbOn", 1.0f }, { "cbMix", 0.8f }, { "cbStereo", 0.75f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "cbRoute", 0.0f }, { "cbHarmMode", 0.0f }, { "cbKey", 1.0f }, { "cbChord", 2.0f }, { "cbBlend", 0.1f }, { "cbSpecSnap", 0.8f }, { "cbSpecShimmer", 0.6f }, { "distMode", 6.0f }, { "distDrive", 14.0f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.7f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f } } },
        { "Colour: F Modal Shimmer", { { "cbOn", 1.0f }, { "cbMix", 0.8f }, { "cbStereo", 0.75f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "cbRoute", 1.0f }, { "cbHarmMode", 0.0f }, { "cbKey", 5.0f }, { "cbChord", 1.0f }, { "cbBlend", 0.6f }, { "cbSpecSnap", 0.8f }, { "cbSpecShimmer", 0.2f }, { "distMode", 3.0f }, { "distDrive", 6.0f }, { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.32f }, { "spSize", 0.75f }, { "spLow", 300.0f }, { "spHigh", 7000.0f }, { "chOn", 1.0f }, { "chMix", 0.3f }, { "cbShAir", 0.5f } } },
        { "Colour: B Modal Growl", { { "cbOn", 1.0f }, { "cbMix", 0.7f }, { "cbStereo", 0.75f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "cbRoute", 1.0f }, { "cbHarmMode", 0.0f }, { "cbKey", 11.0f }, { "cbChord", 0.0f }, { "cbBlend", 0.6f }, { "cbSpecSnap", 0.9f }, { "cbSpecShimmer", 0.6f }, { "distMode", 0.0f }, { "distDrive", 8.0f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.7f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f } } },
        { "Colour: D Halo Bells", { { "cbOn", 1.0f }, { "cbMix", 0.8f }, { "cbStereo", 0.75f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "cbRoute", 0.0f }, { "cbHarmMode", 0.0f }, { "cbKey", 2.0f }, { "cbChord", 8.0f }, { "cbBlend", 1.0f }, { "cbSpecSnap", 0.8f }, { "cbSpecShimmer", 0.4f }, { "distMode", 7.0f }, { "distDrive", 8.0f }, { "cbModalReso", 0.8f }, { "cbModalInharm", 0.3f }, { "cbModalExcite", 0.7f } } },
        { "Colour: F Prism Wobble", { { "cbOn", 1.0f }, { "cbMix", 0.7f }, { "cbStereo", 0.75f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "cbRoute", 0.0f }, { "cbHarmMode", 0.0f }, { "cbKey", 5.0f }, { "cbChord", 1.0f }, { "cbBlend", 0.1f }, { "cbSpecSnap", 0.8f }, { "cbSpecShimmer", 0.6f }, { "distMode", 3.0f }, { "distDrive", 18.0f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 300.0f }, { "filtReso", 0.55f }, { "filtLfo", 0.7f }, { "lfoRate", 4.0f }, { "lfoShape", 0.0f } } },
        { "Colour: A Minor Bells", { { "cbOn", 1.0f }, { "cbMix", 0.7f }, { "cbStereo", 0.75f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "cbRoute", 1.0f }, { "cbHarmMode", 0.0f }, { "cbKey", 9.0f }, { "cbChord", 8.0f }, { "cbBlend", 1.0f }, { "cbSpecSnap", 0.9f }, { "cbSpecShimmer", 0.6f }, { "distMode", 3.0f }, { "distDrive", 18.0f }, { "cbModalReso", 0.8f }, { "cbModalInharm", 0.1f }, { "cbModalExcite", 0.7f } } },
        { "Colour: A Modal Wash", { { "cbOn", 1.0f }, { "cbMix", 0.8f }, { "cbStereo", 0.75f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "cbRoute", 0.0f }, { "cbHarmMode", 0.0f }, { "cbKey", 9.0f }, { "cbChord", 0.0f }, { "cbBlend", 0.1f }, { "cbSpecSnap", 0.9f }, { "cbSpecShimmer", 0.6f }, { "distMode", 6.0f }, { "distDrive", 8.0f }, { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.22f }, { "chOn", 1.0f }, { "chMix", 0.22f }, { "cbShWash", 0.6f }, { "width", 1.3f } } },
        { "Colour: C Major Growl", { { "cbOn", 1.0f }, { "cbMix", 0.8f }, { "cbStereo", 0.75f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "cbRoute", 0.0f }, { "cbHarmMode", 0.0f }, { "cbKey", 0.0f }, { "cbChord", 0.0f }, { "cbBlend", 0.1f }, { "cbSpecSnap", 0.8f }, { "cbSpecShimmer", 0.4f }, { "distMode", 7.0f }, { "distDrive", 18.0f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.7f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f } } },
        { "Colour: F Minor Shimmer", { { "cbOn", 1.0f }, { "cbMix", 0.8f }, { "cbStereo", 0.75f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "cbRoute", 1.0f }, { "cbHarmMode", 0.0f }, { "cbKey", 5.0f }, { "cbChord", 1.0f }, { "cbBlend", 0.9f }, { "cbSpecSnap", 0.8f }, { "cbSpecShimmer", 0.6f }, { "distMode", 7.0f }, { "distDrive", 6.0f }, { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.32f }, { "spSize", 0.75f }, { "spLow", 300.0f }, { "spHigh", 7000.0f }, { "chOn", 1.0f }, { "chMix", 0.3f }, { "cbShAir", 0.5f } } },
        { "Colour: Bb Crystal Bells", { { "cbOn", 1.0f }, { "cbMix", 0.7f }, { "cbStereo", 0.75f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "cbRoute", 1.0f }, { "cbHarmMode", 0.0f }, { "cbKey", 10.0f }, { "cbChord", 8.0f }, { "cbBlend", 1.0f }, { "cbSpecSnap", 0.9f }, { "cbSpecShimmer", 0.6f }, { "distMode", 0.0f }, { "distDrive", 18.0f }, { "cbModalReso", 0.8f }, { "cbModalInharm", 0.3f }, { "cbModalExcite", 0.7f } } },
        { "Colour: Ab Major Bells", { { "cbOn", 1.0f }, { "cbMix", 0.8f }, { "cbStereo", 0.75f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "cbRoute", 0.0f }, { "cbHarmMode", 0.0f }, { "cbKey", 8.0f }, { "cbChord", 8.0f }, { "cbBlend", 1.0f }, { "cbSpecSnap", 0.8f }, { "cbSpecShimmer", 0.6f }, { "distMode", 7.0f }, { "distDrive", 18.0f }, { "cbModalReso", 0.8f }, { "cbModalInharm", 0.3f }, { "cbModalExcite", 0.7f } } },
        { "Colour: C Crystal Wash", { { "cbOn", 1.0f }, { "cbMix", 0.8f }, { "cbStereo", 0.75f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "cbRoute", 0.0f }, { "cbHarmMode", 0.0f }, { "cbKey", 0.0f }, { "cbChord", 1.0f }, { "cbBlend", 0.9f }, { "cbSpecSnap", 0.9f }, { "cbSpecShimmer", 0.2f }, { "distMode", 7.0f }, { "distDrive", 18.0f }, { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.22f }, { "chOn", 1.0f }, { "chMix", 0.22f }, { "cbShWash", 0.6f }, { "width", 1.3f } } },
        { "Colour: D Minor Bells", { { "cbOn", 1.0f }, { "cbMix", 0.7f }, { "cbStereo", 0.75f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "cbRoute", 1.0f }, { "cbHarmMode", 0.0f }, { "cbKey", 2.0f }, { "cbChord", 8.0f }, { "cbBlend", 1.0f }, { "cbSpecSnap", 0.9f }, { "cbSpecShimmer", 0.4f }, { "distMode", 7.0f }, { "distDrive", 8.0f }, { "cbModalReso", 0.8f }, { "cbModalInharm", 0.1f }, { "cbModalExcite", 0.7f } } },
        { "Colour: B Major Wash", { { "cbOn", 1.0f }, { "cbMix", 0.8f }, { "cbStereo", 0.75f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "cbRoute", 0.0f }, { "cbHarmMode", 0.0f }, { "cbKey", 11.0f }, { "cbChord", 2.0f }, { "cbBlend", 0.9f }, { "cbSpecSnap", 0.9f }, { "cbSpecShimmer", 0.4f }, { "distMode", 3.0f }, { "distDrive", 18.0f }, { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.22f }, { "chOn", 1.0f }, { "chMix", 0.22f }, { "cbShWash", 0.6f }, { "width", 1.3f } } },
        { "Wobble: Eighth Skank", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 220.0f }, { "filtReso", 0.5f }, { "filtLfo", 0.6f }, { "lfoRate", 4.0f }, { "lfoShape", 0.0f }, { "distMode", 6.0f }, { "distDrive", 14.0f }, { "gateOn", 1.0f }, { "gatePattern", 3.0f }, { "gateRate", 2.0f }, { "gateLen", 0.6f } } },
        { "Wobble: Sixteenth Pocket", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "filtOn", 1.0f }, { "filtType", 5.0f }, { "filtCutoff", 220.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.6f }, { "lfoRate", 6.0f }, { "lfoShape", 1.0f }, { "distMode", 7.0f }, { "distDrive", 16.0f }, { "lfoPattern", 6.0f } } },
        { "Wobble: Sixteenth Roller", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "filtOn", 1.0f }, { "filtType", 1.0f }, { "filtCutoff", 260.0f }, { "filtReso", 0.7f }, { "filtLfo", 0.6f }, { "lfoRate", 6.0f }, { "lfoShape", 4.0f }, { "distMode", 7.0f }, { "distDrive", 18.0f }, { "phsOn", 1.0f }, { "phsMode", 0.0f }, { "phsFb", 0.7f }, { "phsMix", 0.4f } } },
        { "Wobble: Dotted Pump", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "filtOn", 1.0f }, { "filtType", 5.0f }, { "filtCutoff", 360.0f }, { "filtReso", 0.5f }, { "filtLfo", 0.8f }, { "lfoRate", 5.0f }, { "lfoShape", 4.0f }, { "distMode", 3.0f }, { "distDrive", 20.0f } } },
        { "Wobble: Quarter Swing", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "filtOn", 1.0f }, { "filtType", 5.0f }, { "filtCutoff", 260.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.6f }, { "lfoRate", 2.0f }, { "lfoShape", 1.0f }, { "distMode", 1.0f }, { "distDrive", 16.0f }, { "gateOn", 1.0f }, { "gatePattern", 3.0f }, { "gateRate", 2.0f }, { "gateLen", 0.75f } } },
        { "Wobble: Dotted Stomp", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "filtOn", 1.0f }, { "filtType", 4.0f }, { "filtCutoff", 360.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.8f }, { "lfoRate", 5.0f }, { "lfoShape", 7.0f }, { "distMode", 6.0f }, { "distDrive", 20.0f }, { "phsOn", 1.0f }, { "phsMode", 1.0f }, { "phsFb", 0.7f }, { "phsMix", 0.4f } } },
        { "Wobble: Sixteenth Hop", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "filtOn", 1.0f }, { "filtType", 7.0f }, { "filtCutoff", 220.0f }, { "filtReso", 0.7f }, { "filtLfo", 0.6f }, { "lfoRate", 6.0f }, { "lfoShape", 6.0f }, { "distMode", 1.0f }, { "distDrive", 14.0f }, { "combOn", 1.0f }, { "combFreq", 200.0f }, { "combFb", 0.8f }, { "combMix", 0.35f } } },
        { "Wobble: Eighth Bounce", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 220.0f }, { "filtReso", 0.7f }, { "filtLfo", 0.8f }, { "lfoRate", 4.0f }, { "lfoShape", 4.0f }, { "distMode", 7.0f }, { "distDrive", 14.0f }, { "lfoPattern", 2.0f } } },
        { "Wobble: Sixteenth Lurch", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 220.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.6f }, { "lfoRate", 6.0f }, { "lfoShape", 0.0f }, { "distMode", 1.0f }, { "distDrive", 20.0f }, { "dspOn", 1.0f }, { "dspAmount", 10.0f }, { "dspFreq", 300.0f } } },
        { "Wobble: Eighth Shuffle", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "filtOn", 1.0f }, { "filtType", 1.0f }, { "filtCutoff", 360.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.8f }, { "lfoRate", 4.0f }, { "lfoShape", 1.0f }, { "distMode", 1.0f }, { "distDrive", 20.0f }, { "gateOn", 1.0f }, { "gatePattern", 3.0f }, { "gateRate", 2.0f }, { "gateLen", 0.75f } } },
        { "Wobble: Eighth Nod", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "filtOn", 1.0f }, { "filtType", 4.0f }, { "filtCutoff", 300.0f }, { "filtReso", 0.5f }, { "filtLfo", 0.7f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f }, { "distMode", 0.0f }, { "distDrive", 18.0f }, { "gateOn", 1.0f }, { "gatePattern", 3.0f }, { "gateRate", 2.0f }, { "gateLen", 0.75f } } },
        { "Wobble: Eighth Thud", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "filtOn", 1.0f }, { "filtType", 1.0f }, { "filtCutoff", 220.0f }, { "filtReso", 0.7f }, { "filtLfo", 0.8f }, { "lfoRate", 4.0f }, { "lfoShape", 4.0f }, { "distMode", 0.0f }, { "distDrive", 18.0f }, { "lfoPattern", 6.0f } } },
        { "Wobble: Eighth Wade", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "filtOn", 1.0f }, { "filtType", 5.0f }, { "filtCutoff", 220.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.6f }, { "lfoRate", 4.0f }, { "lfoShape", 6.0f }, { "distMode", 6.0f }, { "distDrive", 14.0f }, { "gateOn", 1.0f }, { "gatePattern", 3.0f }, { "gateRate", 2.0f }, { "gateLen", 0.75f } } },
        { "Wobble: Dotted Bob", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "filtOn", 1.0f }, { "filtType", 4.0f }, { "filtCutoff", 300.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.8f }, { "lfoRate", 5.0f }, { "lfoShape", 1.0f }, { "distMode", 6.0f }, { "distDrive", 16.0f }, { "dspOn", 1.0f }, { "dspAmount", 16.0f }, { "dspFreq", 500.0f } } },
        { "Wobble: Dotted Sway", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 300.0f }, { "filtReso", 0.7f }, { "filtLfo", 0.8f }, { "lfoRate", 5.0f }, { "lfoShape", 1.0f }, { "distMode", 6.0f }, { "distDrive", 16.0f }, { "combOn", 1.0f }, { "combFreq", 150.0f }, { "combFb", 0.8f }, { "combMix", 0.35f } } },
        { "Wobble: Sixteenth Rock", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 220.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.7f }, { "lfoRate", 6.0f }, { "lfoShape", 7.0f }, { "distMode", 1.0f }, { "distDrive", 18.0f }, { "lfoPattern", 1.0f } } },
        { "Wobble: Eighth Tilt", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "filtOn", 1.0f }, { "filtType", 1.0f }, { "filtCutoff", 260.0f }, { "filtReso", 0.7f }, { "filtLfo", 0.7f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f }, { "distMode", 7.0f }, { "distDrive", 14.0f }, { "phsOn", 1.0f }, { "phsMode", 0.0f }, { "phsFb", 0.7f }, { "phsMix", 0.4f } } },
        { "Wobble: Sixteenth Jolt", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "filtOn", 1.0f }, { "filtType", 7.0f }, { "filtCutoff", 220.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.7f }, { "lfoRate", 6.0f }, { "lfoShape", 7.0f }, { "distMode", 7.0f }, { "distDrive", 20.0f }, { "gateOn", 1.0f }, { "gatePattern", 3.0f }, { "gateRate", 2.0f }, { "gateLen", 0.75f } } },
        { "Wobble: Quarter Jab", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 220.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.8f }, { "lfoRate", 2.0f }, { "lfoShape", 4.0f }, { "distMode", 0.0f }, { "distDrive", 16.0f }, { "phsOn", 1.0f }, { "phsMode", 0.0f }, { "phsFb", 0.7f }, { "phsMix", 0.4f } } },
        { "Wobble: Quarter Waddle", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "filtOn", 1.0f }, { "filtType", 4.0f }, { "filtCutoff", 300.0f }, { "filtReso", 0.7f }, { "filtLfo", 0.8f }, { "lfoRate", 2.0f }, { "lfoShape", 1.0f }, { "distMode", 0.0f }, { "distDrive", 18.0f } } },
        { "Wobble: Dotted Plod", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 360.0f }, { "filtReso", 0.7f }, { "filtLfo", 0.6f }, { "lfoRate", 5.0f }, { "lfoShape", 4.0f }, { "distMode", 7.0f }, { "distDrive", 16.0f }, { "dspOn", 1.0f }, { "dspAmount", 16.0f }, { "dspFreq", 500.0f } } },
        { "Wobble: Dotted Trot", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 260.0f }, { "filtReso", 0.5f }, { "filtLfo", 0.8f }, { "lfoRate", 5.0f }, { "lfoShape", 7.0f }, { "distMode", 7.0f }, { "distDrive", 16.0f }, { "gateOn", 1.0f }, { "gatePattern", 3.0f }, { "gateRate", 2.0f }, { "gateLen", 0.6f } } },
        { "Talking Chatterbox", { { "fmtOn", 1.0f }, { "fmtMix", 0.8f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "subOn", 1.0f }, { "fmtBank", 0.0f }, { "fmtLfo", 0.8f }, { "fmtReso", 0.75f }, { "lfoRate", 4.0f }, { "lfoShape", 0.0f }, { "distMode", 3.0f }, { "distDrive", 14.0f }, { "gateOn", 1.0f }, { "gatePattern", 5.0f }, { "gateRate", 1.0f }, { "gateLen", 0.65f } } },
        { "Throat Gossip", { { "fmtOn", 1.0f }, { "fmtMix", 0.8f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "subOn", 1.0f }, { "fmtBank", 4.0f }, { "fmtLfo", 0.0f }, { "fmtReso", 0.6f }, { "lfoRate", 7.0f }, { "lfoShape", 5.0f }, { "distMode", 6.0f }, { "distDrive", 14.0f }, { "drkRate", 2.0f }, { "drkStep", 0.5f }, { "m1Src", 15.0f }, { "m1Dst", 12.0f }, { "m1Amt", 0.8f } } },
        { "Robot Mumbler", { { "fmtOn", 1.0f }, { "fmtMix", 0.8f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "subOn", 1.0f }, { "fmtBank", 3.0f }, { "fmtLfo", 0.9f }, { "fmtReso", 0.85f }, { "lfoRate", 5.0f }, { "lfoShape", 6.0f }, { "distMode", 0.0f }, { "distDrive", 14.0f }, { "gateOn", 1.0f }, { "gatePattern", 4.0f }, { "gateRate", 1.0f }, { "gateLen", 0.65f } } },
        { "Monster Ventriloquist", { { "fmtOn", 1.0f }, { "fmtMix", 0.8f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "subOn", 1.0f }, { "fmtBank", 2.0f }, { "fmtLfo", 0.6f }, { "fmtReso", 0.75f }, { "lfoRate", 7.0f }, { "lfoShape", 5.0f }, { "distMode", 0.0f }, { "distDrive", 14.0f } } },
        { "Yoi Puppet Mouth", { { "fmtOn", 1.0f }, { "fmtMix", 0.8f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "subOn", 1.0f }, { "fmtBank", 1.0f }, { "fmtLfo", 0.6f }, { "fmtReso", 0.6f }, { "lfoRate", 3.0f }, { "lfoShape", 0.0f }, { "distMode", 6.0f }, { "distDrive", 18.0f } } },
        { "Throat Duck Call", { { "fmtOn", 1.0f }, { "fmtMix", 0.8f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "subOn", 1.0f }, { "fmtBank", 4.0f }, { "fmtLfo", 0.9f }, { "fmtReso", 0.75f }, { "lfoRate", 4.0f }, { "lfoShape", 6.0f }, { "distMode", 3.0f }, { "distDrive", 16.0f }, { "gateOn", 1.0f }, { "gatePattern", 5.0f }, { "gateRate", 1.0f }, { "gateLen", 0.65f } } },
        { "Talking Kazoo", { { "fmtOn", 1.0f }, { "fmtMix", 0.8f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "subOn", 1.0f }, { "fmtBank", 0.0f }, { "fmtLfo", 0.0f }, { "fmtReso", 0.75f }, { "lfoRate", 4.0f }, { "lfoShape", 5.0f }, { "distMode", 6.0f }, { "distDrive", 12.0f }, { "seqRate", 6.0f }, { "seq1", 0.55f }, { "seq2", 0.3f }, { "seq3", 0.67f }, { "seq4", 0.31f }, { "seq5", 0.57f }, { "seq6", 0.57f }, { "seq7", 0.51f }, { "seq8", 0.56f }, { "seqLen", 8.0f }, { "m1Src", 3.0f }, { "m1Dst", 12.0f }, { "m1Amt", 0.9f } } },
        { "Talking Talkbox", { { "fmtOn", 1.0f }, { "fmtMix", 0.8f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "subOn", 1.0f }, { "fmtBank", 0.0f }, { "fmtLfo", 0.8f }, { "fmtReso", 0.75f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f }, { "distMode", 0.0f }, { "distDrive", 14.0f }, { "gateOn", 1.0f }, { "gatePattern", 5.0f }, { "gateRate", 1.0f }, { "gateLen", 0.65f } } },
        { "Talking Grumble", { { "fmtOn", 1.0f }, { "fmtMix", 0.8f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "subOn", 1.0f }, { "fmtBank", 0.0f }, { "fmtLfo", 0.8f }, { "fmtReso", 0.85f }, { "lfoRate", 7.0f }, { "lfoShape", 0.0f }, { "distMode", 4.0f }, { "distDrive", 14.0f }, { "gateOn", 1.0f }, { "gatePattern", 5.0f }, { "gateRate", 1.0f }, { "gateLen", 0.65f } } },
        { "Talking Babble", { { "fmtOn", 1.0f }, { "fmtMix", 0.8f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "subOn", 1.0f }, { "fmtBank", 0.0f }, { "fmtLfo", 0.0f }, { "fmtReso", 0.6f }, { "lfoRate", 4.0f }, { "lfoShape", 1.0f }, { "distMode", 4.0f }, { "distDrive", 16.0f }, { "drkRate", 2.0f }, { "drkStep", 0.5f }, { "m1Src", 15.0f }, { "m1Dst", 12.0f }, { "m1Amt", 0.8f } } },
        { "Talking Parrot", { { "fmtOn", 1.0f }, { "fmtMix", 0.8f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "subOn", 1.0f }, { "fmtBank", 0.0f }, { "fmtLfo", 0.6f }, { "fmtReso", 0.6f }, { "lfoRate", 7.0f }, { "lfoShape", 0.0f }, { "distMode", 0.0f }, { "distDrive", 14.0f }, { "pbOn", 1.0f }, { "pbMode", 5.0f }, { "pbBend", 2.0f }, { "lfo2Rate", 7.0f }, { "lfo2Shape", 6.0f } } },
        { "Yoi Yodel", { { "fmtOn", 1.0f }, { "fmtMix", 0.8f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "subOn", 1.0f }, { "fmtBank", 1.0f }, { "fmtLfo", 0.9f }, { "fmtReso", 0.6f }, { "lfoRate", 4.0f }, { "lfoShape", 1.0f }, { "distMode", 4.0f }, { "distDrive", 18.0f }, { "lfo2Rate", 1.0f }, { "lfo2Shape", 1.0f }, { "m1Src", 2.0f }, { "m1Dst", 13.0f }, { "m1Amt", 0.5f } } },
        { "Throat Gobble", { { "fmtOn", 1.0f }, { "fmtMix", 0.8f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "subOn", 1.0f }, { "fmtBank", 4.0f }, { "fmtLfo", 0.8f }, { "fmtReso", 0.85f }, { "lfoRate", 7.0f }, { "lfoShape", 1.0f }, { "distMode", 4.0f }, { "distDrive", 16.0f }, { "pbOn", 1.0f }, { "pbMode", 5.0f }, { "pbBend", 3.0f }, { "lfo2Rate", 7.0f }, { "lfo2Shape", 6.0f } } },
        { "Talking Blabber", { { "fmtOn", 1.0f }, { "fmtMix", 0.8f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "subOn", 1.0f }, { "fmtBank", 0.0f }, { "fmtLfo", 0.8f }, { "fmtReso", 0.6f }, { "lfoRate", 5.0f }, { "lfoShape", 7.0f }, { "distMode", 6.0f }, { "distDrive", 16.0f } } },
        { "Monster Squawk", { { "fmtOn", 1.0f }, { "fmtMix", 0.8f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "subOn", 1.0f }, { "fmtBank", 2.0f }, { "fmtLfo", 0.9f }, { "fmtReso", 0.75f }, { "lfoRate", 4.0f }, { "lfoShape", 6.0f }, { "distMode", 0.0f }, { "distDrive", 14.0f }, { "lfo2Rate", 2.0f }, { "lfo2Shape", 1.0f }, { "m1Src", 2.0f }, { "m1Dst", 13.0f }, { "m1Amt", 0.5f } } },
        { "Talking Wah Pedal", { { "fmtOn", 1.0f }, { "fmtMix", 0.8f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "subOn", 1.0f }, { "fmtBank", 0.0f }, { "fmtLfo", 0.6f }, { "fmtReso", 0.85f }, { "lfoRate", 5.0f }, { "lfoShape", 6.0f }, { "distMode", 6.0f }, { "distDrive", 18.0f }, { "lfo2Rate", 2.0f }, { "lfo2Shape", 1.0f }, { "m1Src", 2.0f }, { "m1Dst", 13.0f }, { "m1Amt", 0.5f } } },
        { "Throat Burble", { { "fmtOn", 1.0f }, { "fmtMix", 0.8f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "subOn", 1.0f }, { "fmtBank", 4.0f }, { "fmtLfo", 0.8f }, { "fmtReso", 0.85f }, { "lfoRate", 2.0f }, { "lfoShape", 7.0f }, { "distMode", 6.0f }, { "distDrive", 16.0f }, { "pbOn", 1.0f }, { "pbMode", 5.0f }, { "pbBend", 3.0f }, { "lfo2Rate", 2.0f }, { "lfo2Shape", 6.0f } } },
        { "Talking Natter", { { "fmtOn", 1.0f }, { "fmtMix", 0.8f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "subOn", 1.0f }, { "fmtBank", 0.0f }, { "fmtLfo", 0.9f }, { "fmtReso", 0.85f }, { "lfoRate", 7.0f }, { "lfoShape", 6.0f }, { "distMode", 3.0f }, { "distDrive", 12.0f } } },
        { "Robot Prattle", { { "fmtOn", 1.0f }, { "fmtMix", 0.8f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "subOn", 1.0f }, { "fmtBank", 3.0f }, { "fmtLfo", 0.0f }, { "fmtReso", 0.6f }, { "lfoRate", 2.0f }, { "lfoShape", 7.0f }, { "distMode", 0.0f }, { "distDrive", 12.0f }, { "drkRate", 2.0f }, { "drkStep", 0.5f }, { "m1Src", 15.0f }, { "m1Dst", 12.0f }, { "m1Amt", 0.8f } } },
        { "Yoi Jabber", { { "fmtOn", 1.0f }, { "fmtMix", 0.8f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "subOn", 1.0f }, { "fmtBank", 1.0f }, { "fmtLfo", 0.8f }, { "fmtReso", 0.85f }, { "lfoRate", 5.0f }, { "lfoShape", 7.0f }, { "distMode", 6.0f }, { "distDrive", 14.0f }, { "pbOn", 1.0f }, { "pbMode", 5.0f }, { "pbBend", 2.0f }, { "lfo2Rate", 5.0f }, { "lfo2Shape", 6.0f } } },
        { "Jawbreaker", { { "subOn", 1.0f }, { "subFreq", 110.0f }, { "distSplit", 130.0f }, { "distTone", 18000.0f }, { "dtOn", 1.0f }, { "dtSub", 0.55f }, { "dtWeight", 0.5f }, { "dtFizz", 4.0f }, { "dtGrowl", 2.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.82f }, { "ottLowHz", 130.0f }, { "ottHighGain", 3.0f }, { "ottClip", 0.3f }, { "distMode", 5.0f }, { "distDrive", 26.0f }, { "gateOn", 1.0f }, { "gatePattern", 9.0f }, { "gateRate", 2.0f }, { "gateLen", 0.65f }, { "gatePunch", 0.8f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.6f }, { "lfoRate", 5.0f }, { "lfoShape", 4.0f } } },
        { "Bonesaw", { { "subOn", 1.0f }, { "subFreq", 110.0f }, { "distSplit", 130.0f }, { "distTone", 18000.0f }, { "dtOn", 1.0f }, { "dtSub", 0.55f }, { "dtWeight", 0.5f }, { "dtFizz", 4.0f }, { "dtGrowl", 2.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.55f }, { "ottLowHz", 130.0f }, { "ottHighGain", 3.0f }, { "ottClip", 0.3f }, { "distMode", 6.0f }, { "distDrive", 26.0f }, { "filtOn", 1.0f }, { "filtType", 6.0f }, { "filtCutoff", 800.0f }, { "filtReso", 0.4f }, { "filtLfo", 0.8f }, { "lfoRate", 3.0f }, { "lfoShape", 6.0f } } },
        { "Meat Hook", { { "subOn", 1.0f }, { "subFreq", 110.0f }, { "distSplit", 130.0f }, { "distTone", 18000.0f }, { "dtOn", 1.0f }, { "dtSub", 0.55f }, { "dtWeight", 0.5f }, { "dtFizz", 4.0f }, { "dtGrowl", 2.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.82f }, { "ottLowHz", 130.0f }, { "ottHighGain", 3.0f }, { "ottClip", 0.3f }, { "distMode", 8.0f }, { "distDrive", 24.0f }, { "gateOn", 1.0f }, { "gatePattern", 2.0f }, { "gateRate", 3.0f }, { "gateLen", 0.65f }, { "gatePunch", 0.8f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.6f }, { "lfoRate", 3.0f }, { "lfoShape", 4.0f } } },
        { "Gut Ripper", { { "subOn", 1.0f }, { "subFreq", 110.0f }, { "distSplit", 130.0f }, { "distTone", 18000.0f }, { "dtOn", 1.0f }, { "dtSub", 0.55f }, { "dtWeight", 0.5f }, { "dtFizz", 4.0f }, { "dtGrowl", 2.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.82f }, { "ottLowHz", 130.0f }, { "ottHighGain", 3.0f }, { "ottClip", 0.3f }, { "distMode", 11.0f }, { "distDrive", 24.0f }, { "fmtOn", 1.0f }, { "fmtBank", 0.0f }, { "fmtLfo", 0.7f }, { "fmtReso", 0.75f }, { "fmtMix", 0.85f }, { "lfoRate", 6.0f }, { "lfoShape", 4.0f } } },
        { "Iron Maw", { { "subOn", 1.0f }, { "subFreq", 110.0f }, { "distSplit", 130.0f }, { "distTone", 18000.0f }, { "dtOn", 1.0f }, { "dtSub", 0.55f }, { "dtWeight", 0.5f }, { "dtFizz", 4.0f }, { "dtGrowl", 2.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.82f }, { "ottLowHz", 130.0f }, { "ottHighGain", 3.0f }, { "ottClip", 0.3f }, { "distMode", 7.0f }, { "distDrive", 22.0f }, { "phsOn", 1.0f }, { "phsMode", 1.0f }, { "phsFb", 0.9f }, { "phsRate", 0.8f }, { "phsMix", 0.6f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.5f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f } } },
        { "Scrap Yard", { { "subOn", 1.0f }, { "subFreq", 110.0f }, { "distSplit", 130.0f }, { "distTone", 18000.0f }, { "dtOn", 1.0f }, { "dtSub", 0.55f }, { "dtWeight", 0.5f }, { "dtFizz", 4.0f }, { "dtGrowl", 2.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.82f }, { "ottLowHz", 130.0f }, { "ottHighGain", 3.0f }, { "ottClip", 0.3f }, { "distMode", 1.0f }, { "distDrive", 24.0f }, { "fmtOn", 1.0f }, { "fmtBank", 2.0f }, { "fmtLfo", 0.85f }, { "fmtReso", 0.75f }, { "fmtMix", 0.85f }, { "lfoRate", 2.0f }, { "lfoShape", 7.0f } } },
        { "Rust Eater", { { "subOn", 1.0f }, { "subFreq", 110.0f }, { "distSplit", 130.0f }, { "distTone", 18000.0f }, { "dtOn", 1.0f }, { "dtSub", 0.55f }, { "dtWeight", 0.5f }, { "dtFizz", 4.0f }, { "dtGrowl", 2.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.82f }, { "ottLowHz", 130.0f }, { "ottHighGain", 3.0f }, { "ottClip", 0.3f }, { "distMode", 11.0f }, { "distDrive", 24.0f }, { "gateOn", 1.0f }, { "gatePattern", 2.0f }, { "gateRate", 3.0f }, { "gateLen", 0.5f }, { "gatePunch", 0.8f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.6f }, { "lfoRate", 5.0f }, { "lfoShape", 4.0f } } },
        { "Chain Gnasher", { { "subOn", 1.0f }, { "subFreq", 110.0f }, { "distSplit", 130.0f }, { "distTone", 18000.0f }, { "dtOn", 1.0f }, { "dtSub", 0.55f }, { "dtWeight", 0.5f }, { "dtFizz", 4.0f }, { "dtGrowl", 2.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.82f }, { "ottLowHz", 130.0f }, { "ottHighGain", 3.0f }, { "ottClip", 0.3f }, { "distMode", 5.0f }, { "distDrive", 28.0f }, { "fmtOn", 1.0f }, { "fmtBank", 1.0f }, { "fmtLfo", 0.7f }, { "fmtReso", 0.75f }, { "fmtMix", 0.85f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f } } },
        { "Skull Drill", { { "subOn", 1.0f }, { "subFreq", 110.0f }, { "distSplit", 130.0f }, { "distTone", 18000.0f }, { "dtOn", 1.0f }, { "dtSub", 0.55f }, { "dtWeight", 0.5f }, { "dtFizz", 4.0f }, { "dtGrowl", 2.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.82f }, { "ottLowHz", 130.0f }, { "ottHighGain", 3.0f }, { "ottClip", 0.3f }, { "distMode", 7.0f }, { "distDrive", 28.0f }, { "gateOn", 1.0f }, { "gatePattern", 1.0f }, { "gateRate", 2.0f }, { "gateLen", 0.65f }, { "gatePunch", 0.8f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.6f }, { "lfoRate", 4.0f }, { "lfoShape", 4.0f } } },
        { "Razor Wire", { { "subOn", 1.0f }, { "subFreq", 110.0f }, { "distSplit", 130.0f }, { "distTone", 18000.0f }, { "dtOn", 1.0f }, { "dtSub", 0.55f }, { "dtWeight", 0.5f }, { "dtFizz", 4.0f }, { "dtGrowl", 2.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.82f }, { "ottLowHz", 130.0f }, { "ottHighGain", 3.0f }, { "ottClip", 0.3f }, { "distMode", 2.0f }, { "distDrive", 28.0f }, { "filtOn", 1.0f }, { "filtType", 7.0f }, { "filtCutoff", 700.0f }, { "filtReso", 0.5f }, { "filtLfo", 0.6f }, { "lfoRate", 5.0f }, { "lfoShape", 6.0f } } },
        { "Steel Fang", { { "subOn", 1.0f }, { "subFreq", 110.0f }, { "distSplit", 130.0f }, { "distTone", 18000.0f }, { "dtOn", 1.0f }, { "dtSub", 0.55f }, { "dtWeight", 0.5f }, { "dtFizz", 4.0f }, { "dtGrowl", 2.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.82f }, { "ottLowHz", 130.0f }, { "ottHighGain", 3.0f }, { "ottClip", 0.3f }, { "distMode", 9.0f }, { "distDrive", 28.0f }, { "gateOn", 1.0f }, { "gatePattern", 7.0f }, { "gateRate", 3.0f }, { "gateLen", 0.65f }, { "gatePunch", 0.8f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.6f }, { "lfoRate", 2.0f }, { "lfoShape", 4.0f } } },
        { "Shrapnel Throat", { { "subOn", 1.0f }, { "subFreq", 110.0f }, { "distSplit", 130.0f }, { "distTone", 18000.0f }, { "dtOn", 1.0f }, { "dtSub", 0.55f }, { "dtWeight", 0.5f }, { "dtFizz", 4.0f }, { "dtGrowl", 2.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.82f }, { "ottLowHz", 130.0f }, { "ottHighGain", 3.0f }, { "ottClip", 0.3f }, { "distMode", 9.0f }, { "distDrive", 28.0f }, { "fmtOn", 1.0f }, { "fmtBank", 1.0f }, { "fmtLfo", 0.85f }, { "fmtReso", 0.75f }, { "fmtMix", 0.85f }, { "lfoRate", 3.0f }, { "lfoShape", 4.0f } } },
        { "Tank Tread", { { "subOn", 1.0f }, { "subFreq", 110.0f }, { "distSplit", 130.0f }, { "distTone", 18000.0f }, { "dtOn", 1.0f }, { "dtSub", 0.55f }, { "dtWeight", 0.5f }, { "dtFizz", 4.0f }, { "dtGrowl", 2.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.82f }, { "ottLowHz", 130.0f }, { "ottHighGain", 3.0f }, { "ottClip", 0.3f }, { "distMode", 10.0f }, { "distDrive", 24.0f }, { "rmOn", 1.0f }, { "rmFreq", 90.0f }, { "rmShape", 0.0f }, { "rmMix", 0.5f }, { "lfo2Rate", 2.0f }, { "lfo2Shape", 1.0f }, { "m1Src", 2.0f }, { "m1Dst", 39.0f }, { "m1Amt", 0.5f } } },
        { "Crowbar", { { "subOn", 1.0f }, { "subFreq", 110.0f }, { "distSplit", 130.0f }, { "distTone", 18000.0f }, { "dtOn", 1.0f }, { "dtSub", 0.55f }, { "dtWeight", 0.5f }, { "dtFizz", 4.0f }, { "dtGrowl", 2.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.82f }, { "ottLowHz", 130.0f }, { "ottHighGain", 3.0f }, { "ottClip", 0.3f }, { "distMode", 9.0f }, { "distDrive", 28.0f }, { "fmtOn", 1.0f }, { "fmtBank", 4.0f }, { "fmtLfo", 0.85f }, { "fmtReso", 0.75f }, { "fmtMix", 0.85f }, { "lfoRate", 3.0f }, { "lfoShape", 6.0f } } },
        { "Wrecker", { { "subOn", 1.0f }, { "subFreq", 110.0f }, { "distSplit", 130.0f }, { "distTone", 18000.0f }, { "dtOn", 1.0f }, { "dtSub", 0.55f }, { "dtWeight", 0.5f }, { "dtFizz", 4.0f }, { "dtGrowl", 2.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.82f }, { "ottLowHz", 130.0f }, { "ottHighGain", 3.0f }, { "ottClip", 0.3f }, { "distMode", 1.0f }, { "distDrive", 22.0f }, { "gateOn", 1.0f }, { "gatePattern", 9.0f }, { "gateRate", 2.0f }, { "gateLen", 0.5f }, { "gatePunch", 0.8f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.6f }, { "lfoRate", 6.0f }, { "lfoShape", 4.0f } } },
        { "Junkyard Howl", { { "subOn", 1.0f }, { "subFreq", 110.0f }, { "distSplit", 130.0f }, { "distTone", 18000.0f }, { "dtOn", 1.0f }, { "dtSub", 0.55f }, { "dtWeight", 0.5f }, { "dtFizz", 4.0f }, { "dtGrowl", 2.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.82f }, { "ottLowHz", 130.0f }, { "ottHighGain", 3.0f }, { "ottClip", 0.3f }, { "distMode", 10.0f }, { "distDrive", 26.0f }, { "fmtOn", 1.0f }, { "fmtBank", 0.0f }, { "fmtLfo", 0.85f }, { "fmtReso", 0.75f }, { "fmtMix", 0.85f }, { "lfoRate", 6.0f }, { "lfoShape", 7.0f } } },
        { "Pipe Bomb", { { "subOn", 1.0f }, { "subFreq", 110.0f }, { "distSplit", 130.0f }, { "distTone", 18000.0f }, { "dtOn", 1.0f }, { "dtSub", 0.55f }, { "dtWeight", 0.5f }, { "dtFizz", 4.0f }, { "dtGrowl", 2.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.82f }, { "ottLowHz", 130.0f }, { "ottHighGain", 3.0f }, { "ottClip", 0.3f }, { "distMode", 5.0f }, { "distDrive", 26.0f }, { "fsOn", 1.0f }, { "fsShift", -60.0f }, { "fsFb", 0.4f }, { "fsMix", 0.45f }, { "lfoRate", 4.0f }, { "lfoShape", 3.0f }, { "m1Src", 1.0f }, { "m1Dst", 41.0f }, { "m1Amt", 0.4f } } },
        { "Sawblade", { { "subOn", 1.0f }, { "subFreq", 110.0f }, { "distSplit", 130.0f }, { "distTone", 18000.0f }, { "dtOn", 1.0f }, { "dtSub", 0.55f }, { "dtWeight", 0.5f }, { "dtFizz", 4.0f }, { "dtGrowl", 2.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.82f }, { "ottLowHz", 130.0f }, { "ottHighGain", 3.0f }, { "ottClip", 0.3f }, { "distMode", 2.0f }, { "distDrive", 24.0f }, { "filtOn", 1.0f }, { "filtType", 7.0f }, { "filtCutoff", 500.0f }, { "filtReso", 0.5f }, { "filtLfo", 0.6f }, { "lfoRate", 5.0f }, { "lfoShape", 6.0f } } },
        { "Grindstone", { { "subOn", 1.0f }, { "subFreq", 110.0f }, { "distSplit", 130.0f }, { "distTone", 18000.0f }, { "dtOn", 1.0f }, { "dtSub", 0.55f }, { "dtWeight", 0.5f }, { "dtFizz", 4.0f }, { "dtGrowl", 2.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.82f }, { "ottLowHz", 130.0f }, { "ottHighGain", 3.0f }, { "ottClip", 0.3f }, { "distMode", 1.0f }, { "distDrive", 22.0f }, { "combOn", 1.0f }, { "combFreq", 140.0f }, { "combFb", 0.93f }, { "combMix", 0.55f }, { "combLfo", 0.4f }, { "lfoRate", 5.0f }, { "lfoShape", 6.0f } } },
        { "Bone Crusher", { { "subOn", 1.0f }, { "subFreq", 110.0f }, { "distSplit", 130.0f }, { "distTone", 18000.0f }, { "dtOn", 1.0f }, { "dtSub", 0.55f }, { "dtWeight", 0.5f }, { "dtFizz", 4.0f }, { "dtGrowl", 2.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.82f }, { "ottLowHz", 130.0f }, { "ottHighGain", 3.0f }, { "ottClip", 0.3f }, { "distMode", 11.0f }, { "distDrive", 22.0f }, { "combOn", 1.0f }, { "combFreq", 170.0f }, { "combFb", 0.93f }, { "combMix", 0.55f }, { "combLfo", 0.6f }, { "lfoRate", 5.0f }, { "lfoShape", 0.0f } } },
        { "Rebar", { { "subOn", 1.0f }, { "subFreq", 110.0f }, { "distSplit", 130.0f }, { "distTone", 18000.0f }, { "dtOn", 1.0f }, { "dtSub", 0.55f }, { "dtWeight", 0.5f }, { "dtFizz", 4.0f }, { "dtGrowl", 2.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.82f }, { "ottLowHz", 130.0f }, { "ottHighGain", 3.0f }, { "ottClip", 0.3f }, { "distMode", 9.0f }, { "distDrive", 22.0f }, { "gateOn", 1.0f }, { "gatePattern", 1.0f }, { "gateRate", 3.0f }, { "gateLen", 0.5f }, { "gatePunch", 0.8f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.6f }, { "lfoRate", 3.0f }, { "lfoShape", 4.0f } } },
        { "Hacksaw", { { "subOn", 1.0f }, { "subFreq", 110.0f }, { "distSplit", 130.0f }, { "distTone", 18000.0f }, { "dtOn", 1.0f }, { "dtSub", 0.55f }, { "dtWeight", 0.5f }, { "dtFizz", 4.0f }, { "dtGrowl", 2.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.82f }, { "ottLowHz", 130.0f }, { "ottHighGain", 3.0f }, { "ottClip", 0.3f }, { "distMode", 9.0f }, { "distDrive", 26.0f }, { "fmtOn", 1.0f }, { "fmtBank", 0.0f }, { "fmtLfo", 0.85f }, { "fmtReso", 0.75f }, { "fmtMix", 0.85f }, { "lfoRate", 2.0f }, { "lfoShape", 4.0f } } },
        { "Heavy: Tectonic", { { "subOn", 1.0f }, { "subFreq", 100.0f }, { "distSplit", 120.0f }, { "dtOn", 1.0f }, { "dtSub", 0.7f }, { "dtWeight", 0.7f }, { "dtThump", 0.8f }, { "dtSlam", 4.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.75f }, { "ottLowGain", 2.0f }, { "distMode", 6.0f }, { "distDrive", 22.0f }, { "gateOn", 1.0f }, { "gatePattern", 6.0f }, { "gateRate", 0.0f }, { "gateLen", 0.85f }, { "gatePunch", 0.8f } } },
        { "Heavy: Monolith", { { "subOn", 1.0f }, { "subFreq", 100.0f }, { "distSplit", 120.0f }, { "dtOn", 1.0f }, { "dtSub", 0.7f }, { "dtWeight", 0.7f }, { "dtThump", 0.5f }, { "dtSlam", 4.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.75f }, { "ottLowGain", 2.0f }, { "distMode", 7.0f }, { "distDrive", 26.0f }, { "fmtOn", 1.0f }, { "fmtBank", 4.0f }, { "fmtLfo", 0.6f }, { "fmtMix", 0.75f }, { "lfoRate", 2.0f }, { "lfoShape", 7.0f } } },
        { "Heavy: Leviathan", { { "subOn", 1.0f }, { "subFreq", 100.0f }, { "distSplit", 120.0f }, { "dtOn", 1.0f }, { "dtSub", 0.85f }, { "dtWeight", 0.7f }, { "dtThump", 0.5f }, { "dtSlam", 4.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.75f }, { "ottLowGain", 2.0f }, { "distMode", 7.0f }, { "distDrive", 24.0f }, { "dtOct", 0.85f }, { "filtOn", 1.0f }, { "filtCutoff", 260.0f }, { "filtReso", 0.55f }, { "filtLfo", 0.65f }, { "lfoRate", 2.0f } } },
        { "Heavy: Behemoth", { { "subOn", 1.0f }, { "subFreq", 100.0f }, { "distSplit", 120.0f }, { "dtOn", 1.0f }, { "dtSub", 0.7f }, { "dtWeight", 0.7f }, { "dtThump", 0.5f }, { "dtSlam", 4.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.75f }, { "ottLowGain", 2.0f }, { "distMode", 11.0f }, { "distDrive", 26.0f }, { "combOn", 1.0f }, { "combFreq", 120.0f }, { "combFb", 0.88f }, { "combMix", 0.5f }, { "combLfo", 0.4f }, { "lfoRate", 4.0f }, { "lfoShape", 0.0f } } },
        { "Heavy: Avalanche", { { "subOn", 1.0f }, { "subFreq", 100.0f }, { "distSplit", 120.0f }, { "dtOn", 1.0f }, { "dtSub", 0.7f }, { "dtWeight", 0.7f }, { "dtThump", 0.5f }, { "dtSlam", 4.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.75f }, { "ottLowGain", 2.0f }, { "distMode", 0.0f }, { "distDrive", 26.0f }, { "filtOn", 1.0f }, { "filtType", 4.0f }, { "filtCutoff", 220.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.7f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f } } },
        { "Heavy: Sinkhole", { { "subOn", 1.0f }, { "subFreq", 100.0f }, { "distSplit", 120.0f }, { "dtOn", 1.0f }, { "dtSub", 0.7f }, { "dtWeight", 0.7f }, { "dtThump", 0.5f }, { "dtSlam", 4.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.75f }, { "ottLowGain", 2.0f }, { "distMode", 6.0f }, { "distDrive", 20.0f }, { "combOn", 1.0f }, { "combFreq", 150.0f }, { "combFb", 0.88f }, { "combMix", 0.5f }, { "combLfo", 0.4f }, { "lfoRate", 2.0f }, { "lfoShape", 0.0f } } },
        { "Heavy: Mudslide", { { "subOn", 1.0f }, { "subFreq", 100.0f }, { "distSplit", 120.0f }, { "dtOn", 1.0f }, { "dtSub", 0.7f }, { "dtWeight", 0.7f }, { "dtThump", 0.5f }, { "dtSlam", 4.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.75f }, { "ottLowGain", 2.0f }, { "distMode", 11.0f }, { "distDrive", 22.0f }, { "filtOn", 1.0f }, { "filtType", 4.0f }, { "filtCutoff", 220.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.7f }, { "lfoRate", 4.0f }, { "lfoShape", 0.0f } } },
        { "Heavy: Black Hole", { { "subOn", 1.0f }, { "subFreq", 100.0f }, { "distSplit", 120.0f }, { "dtOn", 1.0f }, { "dtSub", 0.7f }, { "dtWeight", 0.7f }, { "dtThump", 0.5f }, { "dtSlam", 4.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.75f }, { "ottLowGain", 2.0f }, { "distMode", 3.0f }, { "distDrive", 26.0f }, { "fmtOn", 1.0f }, { "fmtBank", 2.0f }, { "fmtLfo", 0.6f }, { "fmtMix", 0.75f }, { "lfoRate", 2.0f }, { "lfoShape", 7.0f } } },
        { "Heavy: Iron Giant", { { "subOn", 1.0f }, { "subFreq", 100.0f }, { "distSplit", 120.0f }, { "dtOn", 1.0f }, { "dtSub", 0.7f }, { "dtWeight", 0.7f }, { "dtThump", 0.5f }, { "dtSlam", 4.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.75f }, { "ottLowGain", 2.0f }, { "distMode", 3.0f }, { "distDrive", 20.0f }, { "fmtOn", 1.0f }, { "fmtBank", 4.0f }, { "fmtLfo", 0.6f }, { "fmtMix", 0.75f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f } } },
        { "Heavy: Juggernaut", { { "subOn", 1.0f }, { "subFreq", 100.0f }, { "distSplit", 120.0f }, { "dtOn", 1.0f }, { "dtSub", 0.7f }, { "dtWeight", 0.7f }, { "dtThump", 0.8f }, { "dtSlam", 4.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.75f }, { "ottLowGain", 2.0f }, { "distMode", 11.0f }, { "distDrive", 20.0f }, { "gateOn", 1.0f }, { "gatePattern", 6.0f }, { "gateRate", 0.0f }, { "gateLen", 0.85f }, { "gatePunch", 0.8f } } },
        { "Heavy: Mammoth", { { "subOn", 1.0f }, { "subFreq", 100.0f }, { "distSplit", 120.0f }, { "dtOn", 1.0f }, { "dtSub", 0.7f }, { "dtWeight", 0.7f }, { "dtThump", 0.5f }, { "dtSlam", 4.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.75f }, { "ottLowGain", 2.0f }, { "distMode", 7.0f }, { "distDrive", 26.0f }, { "dspOn", 1.0f }, { "dspAmount", 14.0f }, { "dspFreq", 400.0f }, { "dspLfo", 0.5f }, { "lfoRate", 2.0f }, { "lfoShape", 1.0f } } },
        { "Heavy: Quake", { { "subOn", 1.0f }, { "subFreq", 100.0f }, { "distSplit", 120.0f }, { "dtOn", 1.0f }, { "dtSub", 0.7f }, { "dtWeight", 0.7f }, { "dtThump", 0.5f }, { "dtSlam", 4.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.75f }, { "ottLowGain", 2.0f }, { "distMode", 8.0f }, { "distDrive", 26.0f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 260.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.6f }, { "lfoRate", 1.0f }, { "lfoShape", 0.0f }, { "lfoSmooth", 30.0f } } },
        { "Heavy: Abyss", { { "subOn", 1.0f }, { "subFreq", 100.0f }, { "distSplit", 120.0f }, { "dtOn", 1.0f }, { "dtSub", 0.7f }, { "dtWeight", 0.7f }, { "dtThump", 0.5f }, { "dtSlam", 4.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.75f }, { "ottLowGain", 2.0f }, { "distMode", 0.0f }, { "distDrive", 20.0f }, { "dspOn", 1.0f }, { "dspAmount", 14.0f }, { "dspFreq", 250.0f }, { "dspLfo", 0.5f }, { "lfoRate", 4.0f }, { "lfoShape", 1.0f } } },
        { "Heavy: Magma Core", { { "subOn", 1.0f }, { "subFreq", 100.0f }, { "distSplit", 120.0f }, { "dtOn", 1.0f }, { "dtSub", 0.7f }, { "dtWeight", 0.7f }, { "dtThump", 0.8f }, { "dtSlam", 4.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.75f }, { "ottLowGain", 2.0f }, { "distMode", 3.0f }, { "distDrive", 26.0f }, { "gateOn", 1.0f }, { "gatePattern", 6.0f }, { "gateRate", 0.0f }, { "gateLen", 0.85f }, { "gatePunch", 0.8f } } },
        { "Heavy: Gravity Well", { { "subOn", 1.0f }, { "subFreq", 100.0f }, { "distSplit", 120.0f }, { "dtOn", 1.0f }, { "dtSub", 0.7f }, { "dtWeight", 0.7f }, { "dtThump", 0.5f }, { "dtSlam", 4.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.75f }, { "ottLowGain", 2.0f }, { "distMode", 11.0f }, { "distDrive", 20.0f }, { "fmtOn", 1.0f }, { "fmtBank", 2.0f }, { "fmtLfo", 0.6f }, { "fmtMix", 0.75f }, { "lfoRate", 2.0f }, { "lfoShape", 7.0f } } },
        { "Heavy: Titan Fall", { { "subOn", 1.0f }, { "subFreq", 100.0f }, { "distSplit", 120.0f }, { "dtOn", 1.0f }, { "dtSub", 0.85f }, { "dtWeight", 0.7f }, { "dtThump", 0.5f }, { "dtSlam", 4.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.75f }, { "ottLowGain", 2.0f }, { "distMode", 11.0f }, { "distDrive", 20.0f }, { "dtOct", 0.85f }, { "filtOn", 1.0f }, { "filtCutoff", 260.0f }, { "filtReso", 0.55f }, { "filtLfo", 0.65f }, { "lfoRate", 2.0f } } },
        { "Heavy: Deep Trench", { { "subOn", 1.0f }, { "subFreq", 100.0f }, { "distSplit", 120.0f }, { "dtOn", 1.0f }, { "dtSub", 0.7f }, { "dtWeight", 0.7f }, { "dtThump", 0.5f }, { "dtSlam", 4.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.75f }, { "ottLowGain", 2.0f }, { "distMode", 11.0f }, { "distDrive", 22.0f }, { "dspOn", 1.0f }, { "dspAmount", 20.0f }, { "dspFreq", 250.0f }, { "dspLfo", 0.5f }, { "lfoRate", 4.0f }, { "lfoShape", 1.0f } } },
        { "Heavy: Granite", { { "subOn", 1.0f }, { "subFreq", 100.0f }, { "distSplit", 120.0f }, { "dtOn", 1.0f }, { "dtSub", 0.7f }, { "dtWeight", 0.7f }, { "dtThump", 0.8f }, { "dtSlam", 4.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.75f }, { "ottLowGain", 2.0f }, { "distMode", 7.0f }, { "distDrive", 24.0f }, { "gateOn", 1.0f }, { "gatePattern", 6.0f }, { "gateRate", 0.0f }, { "gateLen", 0.85f }, { "gatePunch", 0.8f } } },
        { "Gate: Freaky Clock", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "distMode", 6.0f }, { "distDrive", 18.0f }, { "fkOn", 1.0f }, { "fkShape", 1.0f }, { "fkDepth", 0.85f }, { "gateOn", 1.0f }, { "gatePattern", 3.0f }, { "gateRate", 2.0f }, { "m1Src", 6.0f }, { "m1Dst", 26.0f }, { "m1Amt", 0.7f } } },
        { "Macro: Freaky Throw", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "distMode", 3.0f }, { "distDrive", 14.0f }, { "fkOn", 1.0f }, { "fkShape", 3.0f }, { "fkDepth", 0.85f }, { "mcWub", 0.5f }, { "m1Src", 9.0f }, { "m1Dst", 26.0f }, { "m1Amt", 0.8f }, { "m2Src", 9.0f }, { "m2Dst", 21.0f }, { "m2Amt", 0.4f } } },
        { "Random: Filter Scatter", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "distMode", 7.0f }, { "distDrive", 14.0f }, { "filtOn", 1.0f }, { "filtCutoff", 400.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.0f }, { "rndRate", 6.0f }, { "rndSmooth", 0.7f }, { "m1Src", 5.0f }, { "m1Dst", 15.0f }, { "m1Amt", 0.7f } } },
        { "Env: Vowel Follower", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "distMode", 7.0f }, { "distDrive", 14.0f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.0f }, { "fmtMix", 0.75f }, { "envAtt", 2.0f }, { "envRel", 120.0f }, { "m1Src", 4.0f }, { "m1Dst", 12.0f }, { "m1Amt", 0.8f } } },
        { "Gate: Drive Clock", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "distMode", 7.0f }, { "distDrive", 14.0f }, { "gateOn", 1.0f }, { "gatePattern", 4.0f }, { "gateRate", 2.0f }, { "m1Src", 6.0f }, { "m1Dst", 1.0f }, { "m1Amt", 0.7f } } },
        { "Gate: Filter Clock", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "distMode", 3.0f }, { "distDrive", 18.0f }, { "filtOn", 1.0f }, { "filtCutoff", 400.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.0f }, { "gateOn", 1.0f }, { "gatePattern", 4.0f }, { "gateRate", 2.0f }, { "m1Src", 6.0f }, { "m1Dst", 15.0f }, { "m1Amt", 0.7f } } },
        { "Drunk: Freaky Lurch", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "distMode", 6.0f }, { "distDrive", 14.0f }, { "fkOn", 1.0f }, { "fkShape", 1.0f }, { "fkDepth", 0.85f }, { "drkRate", 6.0f }, { "drkStep", 0.3f }, { "m1Src", 15.0f }, { "m1Dst", 26.0f }, { "m1Amt", 0.6f } } },
        { "LFO: Eighth Freaky Sweep", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "distMode", 3.0f }, { "distDrive", 14.0f }, { "fkOn", 1.0f }, { "fkShape", 3.0f }, { "fkDepth", 0.85f }, { "lfo2Rate", 4.0f }, { "lfo2Shape", 5.0f }, { "m1Src", 2.0f }, { "m1Dst", 26.0f }, { "m1Amt", 0.7f } } },
        { "Seq: Freaky Steps D", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "distMode", 7.0f }, { "distDrive", 14.0f }, { "fkOn", 1.0f }, { "fkShape", 3.0f }, { "fkDepth", 0.85f }, { "seqRate", 4.0f }, { "seqGlide", 0.0f }, { "seq1", 0.02f }, { "seq2", 0.56f }, { "seq3", 0.67f }, { "seq4", 0.66f }, { "seq5", 1.0f }, { "seq6", 0.74f }, { "seq7", 0.87f }, { "seq8", 0.98f }, { "seq9", 0.02f }, { "seq10", 0.28f }, { "seq11", 0.39f }, { "seq12", 0.68f }, { "seq13", 0.13f }, { "seq14", 0.47f }, { "seq15", 0.86f }, { "seq16", 0.72f }, { "seqLen", 16.0f }, { "m1Src", 3.0f }, { "m1Dst", 26.0f }, { "m1Amt", 0.8f } } },
        { "Gate: Vowel Clock", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "distMode", 7.0f }, { "distDrive", 18.0f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.0f }, { "fmtMix", 0.75f }, { "gateOn", 1.0f }, { "gatePattern", 3.0f }, { "gateRate", 2.0f }, { "m1Src", 6.0f }, { "m1Dst", 12.0f }, { "m1Amt", 0.7f } } },
        { "Gate: Width Clock", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "distMode", 6.0f }, { "distDrive", 18.0f }, { "chOn", 1.0f }, { "chMix", 0.3f }, { "gateOn", 1.0f }, { "gatePattern", 3.0f }, { "gateRate", 2.0f }, { "m1Src", 6.0f }, { "m1Dst", 34.0f }, { "m1Amt", 0.7f } } },
        { "Gate: Shift Clock", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "distMode", 6.0f }, { "distDrive", 14.0f }, { "fsOn", 1.0f }, { "fsShift", 20.0f }, { "fsMix", 0.4f }, { "gateOn", 1.0f }, { "gatePattern", 0.0f }, { "gateRate", 2.0f }, { "m1Src", 6.0f }, { "m1Dst", 41.0f }, { "m1Amt", 0.7f } } },
        { "Macro: Vowel Throw", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "distMode", 3.0f }, { "distDrive", 18.0f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.0f }, { "fmtMix", 0.75f }, { "mcWub", 0.5f }, { "m1Src", 9.0f }, { "m1Dst", 12.0f }, { "m1Amt", 0.8f }, { "m2Src", 9.0f }, { "m2Dst", 21.0f }, { "m2Amt", 0.4f } } },
        { "Env: Ring Follower", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "distMode", 7.0f }, { "distDrive", 18.0f }, { "rmOn", 1.0f }, { "rmFreq", 150.0f }, { "rmMix", 0.5f }, { "envAtt", 2.0f }, { "envRel", 120.0f }, { "m1Src", 4.0f }, { "m1Dst", 39.0f }, { "m1Amt", 0.8f } } },
        { "Drunk: Freaky Wander", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "distMode", 6.0f }, { "distDrive", 14.0f }, { "fkOn", 1.0f }, { "fkShape", 1.0f }, { "fkDepth", 0.85f }, { "drkRate", 1.0f }, { "drkStep", 0.3f }, { "m1Src", 15.0f }, { "m1Dst", 26.0f }, { "m1Amt", 0.6f } } },
        { "Macro: Filter Throw", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "distMode", 7.0f }, { "distDrive", 18.0f }, { "filtOn", 1.0f }, { "filtCutoff", 400.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.0f }, { "mcWub", 0.5f }, { "m1Src", 9.0f }, { "m1Dst", 15.0f }, { "m1Amt", 0.8f }, { "m2Src", 9.0f }, { "m2Dst", 21.0f }, { "m2Amt", 0.4f } } },
        { "Macro: Comb Throw", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.45f }, { "distMode", 7.0f }, { "distDrive", 14.0f }, { "combOn", 1.0f }, { "combFb", 0.88f }, { "combMix", 0.6f }, { "mcWub", 0.5f }, { "m1Src", 9.0f }, { "m1Dst", 8.0f }, { "m1Amt", 0.8f }, { "m2Src", 9.0f }, { "m2Dst", 21.0f }, { "m2Amt", 0.4f } } },
        { "Drunk: Ring Wander", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "distMode", 7.0f }, { "distDrive", 14.0f }, { "rmOn", 1.0f }, { "rmFreq", 150.0f }, { "rmMix", 0.5f }, { "drkRate", 1.0f }, { "drkStep", 0.3f }, { "m1Src", 15.0f }, { "m1Dst", 39.0f }, { "m1Amt", 0.6f } } },
        { "Random: Phaser Flicker", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "distMode", 6.0f }, { "distDrive", 14.0f }, { "phsOn", 1.0f }, { "phsMix", 0.5f }, { "phsFb", 0.7f }, { "rndRate", 4.0f }, { "rndSmooth", 0.0f }, { "m1Src", 5.0f }, { "m1Dst", 18.0f }, { "m1Amt", 0.7f } } },
        { "LFO: Eighth Comb Sweep", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.45f }, { "distMode", 3.0f }, { "distDrive", 14.0f }, { "combOn", 1.0f }, { "combFb", 0.88f }, { "combMix", 0.6f }, { "lfo2Rate", 4.0f }, { "lfo2Shape", 7.0f }, { "m1Src", 2.0f }, { "m1Dst", 8.0f }, { "m1Amt", 0.7f } } },
        { "Chill: Paper Lanterns", { { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.32f }, { "spSize", 0.75f }, { "spLow", 300.0f }, { "spHigh", 7000.0f }, { "chOn", 1.0f }, { "chMix", 0.3f }, { "distDrive", 8.0f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 600.0f }, { "filtReso", 0.4f }, { "filtLfo", 0.4f }, { "lfoRate", 2.0f }, { "lfoShape", 0.0f }, { "lfoSmooth", 25.0f } } },
        { "Chill: Snow Globe", { { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 0.0f }, { "spMix", 0.35f }, { "spSize", 0.75f }, { "spLow", 300.0f }, { "spHigh", 7000.0f }, { "chOn", 1.0f }, { "chMix", 0.3f }, { "distDrive", 4.0f }, { "spTime", 3.0f } } },
        { "Chill: Night Bus", { { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.5f }, { "spSize", 0.9f }, { "spLow", 300.0f }, { "spHigh", 7000.0f }, { "chOn", 1.0f }, { "chMix", 0.3f }, { "distDrive", 4.0f }, { "filtOn", 1.0f }, { "filtType", 4.0f }, { "filtCutoff", 700.0f }, { "filtLfo", 0.2f }, { "lfoRate", 0.0f } } },
        { "Chill: Rain on Glass", { { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.5f }, { "spSize", 0.9f }, { "spLow", 300.0f }, { "spHigh", 7000.0f }, { "chOn", 1.0f }, { "chMix", 0.3f }, { "distDrive", 8.0f }, { "filtOn", 1.0f }, { "filtType", 4.0f }, { "filtCutoff", 1200.0f }, { "filtLfo", 0.2f }, { "lfoRate", 0.0f } } },
        { "Chill: Last Train", { { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.32f }, { "spSize", 0.75f }, { "spLow", 300.0f }, { "spHigh", 7000.0f }, { "chOn", 1.0f }, { "chMix", 0.3f }, { "distDrive", 4.0f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 900.0f }, { "filtReso", 0.4f }, { "filtLfo", 0.4f }, { "lfoRate", 2.0f }, { "lfoShape", 0.0f }, { "lfoSmooth", 25.0f } } },
        { "Chill: Fog Lights", { { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.32f }, { "spSize", 0.75f }, { "spLow", 300.0f }, { "spHigh", 7000.0f }, { "chOn", 1.0f }, { "chMix", 0.3f }, { "distDrive", 8.0f }, { "tpOn", 1.0f }, { "tpWarble", 0.3f }, { "tpFlutter", 0.3f }, { "tpHiss", 0.1f }, { "tpAge", 0.5f } } },
        { "Chill: Paper Moon", { { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.32f }, { "spSize", 0.75f }, { "spLow", 300.0f }, { "spHigh", 7000.0f }, { "chOn", 1.0f }, { "chMix", 0.3f }, { "distDrive", 4.0f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.45f }, { "fmtReso", 0.6f }, { "fmtMix", 0.5f }, { "lfoRate", 1.0f }, { "lfoShape", 0.0f }, { "lfoSmooth", 30.0f } } },
        { "Chill: Northern Lights", { { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.32f }, { "spSize", 0.75f }, { "spLow", 300.0f }, { "spHigh", 7000.0f }, { "chOn", 1.0f }, { "chMix", 0.3f }, { "distDrive", 6.0f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 900.0f }, { "filtReso", 0.4f }, { "filtLfo", 0.4f }, { "lfoRate", 1.0f }, { "lfoShape", 1.0f }, { "lfoSmooth", 25.0f } } },
        { "Chill: Slow Dance", { { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.32f }, { "spSize", 0.75f }, { "spLow", 300.0f }, { "spHigh", 7000.0f }, { "chOn", 1.0f }, { "chMix", 0.3f }, { "distDrive", 6.0f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 600.0f }, { "filtReso", 0.4f }, { "filtLfo", 0.4f }, { "lfoRate", 2.0f }, { "lfoShape", 1.0f }, { "lfoSmooth", 25.0f } } },
        { "Chill: Empty Streets", { { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.45f }, { "spSize", 0.75f }, { "spLow", 300.0f }, { "spHigh", 7000.0f }, { "chOn", 1.0f }, { "chMix", 0.3f }, { "distDrive", 8.0f }, { "fsOn", 1.0f }, { "fsShift", 5.0f }, { "fsFb", 0.5f }, { "fsMix", 0.3f } } },
        { "Chill: Candlelight", { { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.32f }, { "spSize", 0.75f }, { "spLow", 300.0f }, { "spHigh", 7000.0f }, { "chOn", 1.0f }, { "chMix", 0.3f }, { "distDrive", 4.0f }, { "apOn", 1.0f }, { "apMode", 0.0f }, { "apRate", 1.0f }, { "apDepth", 0.6f } } },
        { "Chill: Ocean Floor", { { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.45f }, { "spSize", 0.75f }, { "spLow", 300.0f }, { "spHigh", 7000.0f }, { "chOn", 1.0f }, { "chMix", 0.3f }, { "distDrive", 4.0f }, { "fsOn", 1.0f }, { "fsShift", 9.0f }, { "fsFb", 0.5f }, { "fsMix", 0.3f } } },
        { "Chill: Sleepwalk", { { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 0.0f }, { "spMix", 0.35f }, { "spSize", 0.75f }, { "spLow", 300.0f }, { "spHigh", 7000.0f }, { "chOn", 1.0f }, { "chMix", 0.3f }, { "distDrive", 8.0f }, { "spTime", 2.0f } } },
        { "Chill: Daydream", { { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.32f }, { "spSize", 0.75f }, { "spLow", 300.0f }, { "spHigh", 7000.0f }, { "chOn", 1.0f }, { "chMix", 0.3f }, { "distDrive", 4.0f }, { "tpOn", 1.0f }, { "tpWarble", 0.3f }, { "tpFlutter", 0.3f }, { "tpHiss", 0.1f }, { "tpAge", 0.5f } } },
        { "Chill: Window Seat", { { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.32f }, { "spSize", 0.75f }, { "spLow", 300.0f }, { "spHigh", 7000.0f }, { "chOn", 1.0f }, { "chMix", 0.3f }, { "distDrive", 6.0f }, { "scOn", 1.0f }, { "scSize", 200.0f }, { "scDensity", 24.0f }, { "scSpray", 500.0f }, { "scPitch", 12.0f }, { "scMix", 0.3f } } },
        { "Chill: Afterglow", { { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.5f }, { "spSize", 0.9f }, { "spLow", 300.0f }, { "spHigh", 7000.0f }, { "chOn", 1.0f }, { "chMix", 0.3f }, { "distDrive", 4.0f }, { "filtOn", 1.0f }, { "filtType", 4.0f }, { "filtCutoff", 700.0f }, { "filtLfo", 0.2f }, { "lfoRate", 0.0f } } },
        { "Chill: Moth Wings", { { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.32f }, { "spSize", 0.75f }, { "spLow", 300.0f }, { "spHigh", 7000.0f }, { "chOn", 1.0f }, { "chMix", 0.3f }, { "distDrive", 8.0f }, { "apOn", 1.0f }, { "apMode", 0.0f }, { "apRate", 2.0f }, { "apDepth", 0.6f } } },
        { "Chill: Starfall", { { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.32f }, { "spSize", 0.75f }, { "spLow", 300.0f }, { "spHigh", 7000.0f }, { "chOn", 1.0f }, { "chMix", 0.3f }, { "distDrive", 8.0f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.45f }, { "fmtReso", 0.6f }, { "fmtMix", 0.5f }, { "lfoRate", 1.0f }, { "lfoShape", 0.0f }, { "lfoSmooth", 30.0f } } },
        { "Flow: Drifting Tide", { { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.22f }, { "chOn", 1.0f }, { "chMix", 0.22f }, { "distMode", 6.0f }, { "distDrive", 14.0f }, { "filtOn", 1.0f }, { "filtCutoff", 600.0f }, { "filtReso", 0.45f }, { "filtLfo", 0.1f }, { "lfo3Rate", 1.0f }, { "lfo3Shape", 0.0f }, { "m1Src", 14.0f }, { "m1Dst", 15.0f }, { "m1Amt", 0.4f } } },
        { "Flow: Endless Width Breath", { { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.22f }, { "chOn", 1.0f }, { "chMix", 0.22f }, { "distMode", 6.0f }, { "distDrive", 12.0f }, { "lfo3Rate", 0.0f }, { "lfo3Shape", 1.0f }, { "m1Src", 14.0f }, { "m1Dst", 34.0f }, { "m1Amt", 0.6f } } },
        { "Flow: Slow Tide", { { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.22f }, { "chOn", 1.0f }, { "chMix", 0.22f }, { "distMode", 6.0f }, { "distDrive", 8.0f }, { "filtOn", 1.0f }, { "filtCutoff", 600.0f }, { "filtReso", 0.45f }, { "filtLfo", 0.1f }, { "drkRate", 0.3f }, { "drkStep", 0.4f }, { "m1Src", 15.0f }, { "m1Dst", 15.0f }, { "m1Amt", 0.6f } } },
        { "Flow: Deep Tide", { { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.22f }, { "chOn", 1.0f }, { "chMix", 0.22f }, { "distMode", 6.0f }, { "distDrive", 14.0f }, { "filtOn", 1.0f }, { "filtCutoff", 600.0f }, { "filtReso", 0.45f }, { "filtLfo", 0.1f }, { "drkRate", 0.3f }, { "drkStep", 0.4f }, { "m1Src", 15.0f }, { "m1Dst", 15.0f }, { "m1Amt", 0.6f } } },
        { "Flow: Gentle Vowel River", { { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.22f }, { "chOn", 1.0f }, { "chMix", 0.22f }, { "distMode", 6.0f }, { "distDrive", 8.0f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.0f }, { "fmtMix", 0.6f }, { "drkRate", 0.6f }, { "drkStep", 0.4f }, { "m1Src", 15.0f }, { "m1Dst", 12.0f }, { "m1Amt", 0.4f } } },
        { "Flow: Lunar Tide", { { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.22f }, { "chOn", 1.0f }, { "chMix", 0.22f }, { "distMode", 6.0f }, { "distDrive", 8.0f }, { "filtOn", 1.0f }, { "filtCutoff", 600.0f }, { "filtReso", 0.45f }, { "filtLfo", 0.1f }, { "lfo3Rate", 1.0f }, { "lfo3Shape", 0.0f }, { "m1Src", 14.0f }, { "m1Dst", 15.0f }, { "m1Amt", 0.4f } } },
        { "Flow: Drifting Aurora", { { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.22f }, { "chOn", 1.0f }, { "chMix", 0.22f }, { "distMode", 6.0f }, { "distDrive", 8.0f }, { "fsOn", 1.0f }, { "fsShift", 6.0f }, { "fsFb", 0.4f }, { "fsMix", 0.35f }, { "drkRate", 0.3f }, { "drkStep", 0.4f }, { "m1Src", 15.0f }, { "m1Dst", 41.0f }, { "m1Amt", 0.6f } } },
        { "Flow: Lunar Aurora", { { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.22f }, { "chOn", 1.0f }, { "chMix", 0.22f }, { "distMode", 6.0f }, { "distDrive", 8.0f }, { "fsOn", 1.0f }, { "fsShift", 6.0f }, { "fsFb", 0.4f }, { "fsMix", 0.35f }, { "drkRate", 0.6f }, { "drkStep", 0.4f }, { "m1Src", 15.0f }, { "m1Dst", 41.0f }, { "m1Amt", 0.4f } } },
        { "Flow: Endless Vowel River", { { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.22f }, { "chOn", 1.0f }, { "chMix", 0.22f }, { "distMode", 0.0f }, { "distDrive", 12.0f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.0f }, { "fmtMix", 0.6f }, { "lfo3Rate", 0.0f }, { "lfo3Shape", 0.0f }, { "m1Src", 14.0f }, { "m1Dst", 12.0f }, { "m1Amt", 0.6f } } },
        { "Flow: Slow Grain Drift", { { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.22f }, { "chOn", 1.0f }, { "chMix", 0.22f }, { "distMode", 6.0f }, { "distDrive", 14.0f }, { "scOn", 1.0f }, { "scSize", 160.0f }, { "scDensity", 18.0f }, { "scSpray", 300.0f }, { "scMix", 0.35f }, { "lfo3Rate", 0.0f }, { "lfo3Shape", 0.0f }, { "m1Src", 14.0f }, { "m1Dst", 49.0f }, { "m1Amt", 0.4f } } },
        { "Flow: Endless Aurora", { { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.22f }, { "chOn", 1.0f }, { "chMix", 0.22f }, { "distMode", 3.0f }, { "distDrive", 12.0f }, { "fsOn", 1.0f }, { "fsShift", 6.0f }, { "fsFb", 0.4f }, { "fsMix", 0.35f }, { "drkRate", 0.3f }, { "drkStep", 0.4f }, { "m1Src", 15.0f }, { "m1Dst", 41.0f }, { "m1Amt", 0.4f } } },
        { "Flow: Lunar Vowel River", { { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.22f }, { "chOn", 1.0f }, { "chMix", 0.22f }, { "distMode", 6.0f }, { "distDrive", 12.0f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.0f }, { "fmtMix", 0.6f }, { "lfo3Rate", 0.0f }, { "lfo3Shape", 1.0f }, { "m1Src", 14.0f }, { "m1Dst", 12.0f }, { "m1Amt", 0.4f } } },
        { "Flow: Drifting Shape Shift", { { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.22f }, { "chOn", 1.0f }, { "chMix", 0.22f }, { "distMode", 3.0f }, { "distDrive", 12.0f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.3f }, { "fmtMix", 0.5f }, { "drkRate", 0.6f }, { "drkStep", 0.4f }, { "m1Src", 15.0f }, { "m1Dst", 13.0f }, { "m1Amt", 0.4f } } },
        { "Flow: Lunar Shape Shift", { { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.22f }, { "chOn", 1.0f }, { "chMix", 0.22f }, { "distMode", 6.0f }, { "distDrive", 12.0f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.3f }, { "fmtMix", 0.5f }, { "drkRate", 0.3f }, { "drkStep", 0.4f }, { "m1Src", 15.0f }, { "m1Dst", 13.0f }, { "m1Amt", 0.6f } } },
        { "Flow: Deep Width Breath", { { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.22f }, { "chOn", 1.0f }, { "chMix", 0.22f }, { "distMode", 6.0f }, { "distDrive", 8.0f }, { "drkRate", 0.3f }, { "drkStep", 0.4f }, { "m1Src", 15.0f }, { "m1Dst", 34.0f }, { "m1Amt", 0.6f } } },
        { "Flow: Lunar Silk", { { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.22f }, { "chOn", 1.0f }, { "chMix", 0.22f }, { "distMode", 0.0f }, { "distDrive", 14.0f }, { "phsOn", 1.0f }, { "phsRate", 0.08f }, { "phsMix", 0.5f }, { "drkRate", 0.6f }, { "drkStep", 0.4f }, { "m1Src", 15.0f }, { "m1Dst", 18.0f }, { "m1Amt", 0.4f } } },
        { "Flow: Gentle Tide", { { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.22f }, { "chOn", 1.0f }, { "chMix", 0.22f }, { "distMode", 6.0f }, { "distDrive", 14.0f }, { "filtOn", 1.0f }, { "filtCutoff", 600.0f }, { "filtReso", 0.45f }, { "filtLfo", 0.1f }, { "drkRate", 0.6f }, { "drkStep", 0.4f }, { "m1Src", 15.0f }, { "m1Dst", 15.0f }, { "m1Amt", 0.6f } } },
        { "Flow: Slow Shape Shift", { { "subOn", 1.0f }, { "spOn", 1.0f }, { "spMode", 1.0f }, { "spMix", 0.22f }, { "chOn", 1.0f }, { "chMix", 0.22f }, { "distMode", 6.0f }, { "distDrive", 8.0f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.3f }, { "fmtMix", 0.5f }, { "lfo3Rate", 1.0f }, { "lfo3Shape", 1.0f }, { "m1Src", 14.0f }, { "m1Dst", 13.0f }, { "m1Amt", 0.6f } } },
        { "Hollow-Point Random Fire", { { "gsOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.75f }, { "subOn", 1.0f }, { "gsTrig", 0.0f }, { "gateOn", 1.0f }, { "gatePattern", 10.0f }, { "gateRate", 0.0f }, { "gunLevel", 0.5f }, { "gsCrack", 0.6f }, { "gsBody", 0.6f }, { "gsPitch", 90.0f }, { "gsDrop", 0.4f }, { "gsMetal", 0.1f }, { "gsHigh", 0.6f }, { "distMode", 7.0f }, { "distDrive", 22.0f } } },
        { "Shrapnel Machine Gun", { { "gsOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.75f }, { "subOn", 1.0f }, { "gsTrig", 5.0f }, { "gateOn", 1.0f }, { "gatePattern", 8.0f }, { "gateRate", 3.0f }, { "gunLevel", 0.5f }, { "gsCrack", 0.9f }, { "gsBody", 0.6f }, { "gsPitch", 130.0f }, { "gsDrop", 0.8f }, { "gsMetal", 0.6f }, { "gsHigh", 0.6f }, { "distMode", 7.0f }, { "distDrive", 18.0f } } },
        { "Rail Double Tap", { { "gsOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.75f }, { "subOn", 1.0f }, { "gsTrig", 0.0f }, { "gateOn", 1.0f }, { "gatePattern", 9.0f }, { "gateRate", 2.0f }, { "gunLevel", 0.65f }, { "gsCrack", 0.6f }, { "gsBody", 0.6f }, { "gsPitch", 60.0f }, { "gsDrop", 0.4f }, { "gsMetal", 0.6f }, { "gsHigh", 0.0f }, { "distMode", 8.0f }, { "distDrive", 18.0f } } },
        { "Hollow-Point Stutter", { { "gsOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.75f }, { "subOn", 1.0f }, { "gsTrig", 0.0f }, { "gateOn", 1.0f }, { "gatePattern", 7.0f }, { "gateRate", 2.0f }, { "gunLevel", 0.65f }, { "gsCrack", 0.9f }, { "gsBody", 0.6f }, { "gsPitch", 130.0f }, { "gsDrop", 0.4f }, { "gsMetal", 0.1f }, { "gsHigh", 0.6f }, { "distMode", 7.0f }, { "distDrive", 22.0f } } },
        { "Plasma Gunshot", { { "gsOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.75f }, { "subOn", 1.0f }, { "gsTrig", 0.0f }, { "gateOn", 1.0f }, { "gatePattern", 1.0f }, { "gateRate", 3.0f }, { "gunLevel", 0.65f }, { "gsCrack", 0.9f }, { "gsBody", 0.6f }, { "gsPitch", 60.0f }, { "gsDrop", 0.8f }, { "gsMetal", 0.6f }, { "gsHigh", 0.0f }, { "distMode", 8.0f }, { "distDrive", 18.0f } } },
        { "Tracer Triplet Burst", { { "gsOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.75f }, { "subOn", 1.0f }, { "gsTrig", 0.0f }, { "gateOn", 1.0f }, { "gatePattern", 4.0f }, { "gateRate", 0.0f }, { "gunLevel", 0.5f }, { "gsCrack", 0.9f }, { "gsBody", 0.6f }, { "gsPitch", 130.0f }, { "gsDrop", 0.4f }, { "gsMetal", 0.1f }, { "gsHigh", 0.0f }, { "distMode", 7.0f }, { "distDrive", 18.0f } } },
        { "Shrapnel Halftime Cannon", { { "gsOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.75f }, { "subOn", 1.0f }, { "gsTrig", 5.0f }, { "gateOn", 1.0f }, { "gatePattern", 6.0f }, { "gateRate", 2.0f }, { "gunLevel", 0.5f }, { "gsCrack", 0.6f }, { "gsBody", 1.0f }, { "gsPitch", 130.0f }, { "gsDrop", 0.8f }, { "gsMetal", 0.1f }, { "gsHigh", 0.0f }, { "distMode", 7.0f }, { "distDrive", 22.0f } } },
        { "Shrapnel Random Fire", { { "gsOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.75f }, { "subOn", 1.0f }, { "gsTrig", 0.0f }, { "gateOn", 1.0f }, { "gatePattern", 10.0f }, { "gateRate", 2.0f }, { "gunLevel", 0.65f }, { "gsCrack", 0.9f }, { "gsBody", 1.0f }, { "gsPitch", 90.0f }, { "gsDrop", 0.8f }, { "gsMetal", 0.1f }, { "gsHigh", 0.0f }, { "distMode", 7.0f }, { "distDrive", 22.0f } } },
        { "Hollow-Point Halftime Cannon", { { "gsOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.75f }, { "subOn", 1.0f }, { "gsTrig", 3.0f }, { "gateOn", 1.0f }, { "gatePattern", 6.0f }, { "gateRate", 0.0f }, { "gunLevel", 0.5f }, { "gsCrack", 0.6f }, { "gsBody", 1.0f }, { "gsPitch", 90.0f }, { "gsDrop", 0.8f }, { "gsMetal", 0.1f }, { "gsHigh", 0.6f }, { "distMode", 7.0f }, { "distDrive", 22.0f } } },
        { "Buckshot Gunshot", { { "gsOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.75f }, { "subOn", 1.0f }, { "gsTrig", 0.0f }, { "gateOn", 1.0f }, { "gatePattern", 1.0f }, { "gateRate", 0.0f }, { "gunLevel", 0.5f }, { "gsCrack", 0.9f }, { "gsBody", 1.0f }, { "gsPitch", 60.0f }, { "gsDrop", 0.4f }, { "gsMetal", 0.6f }, { "gsHigh", 0.6f }, { "distMode", 8.0f }, { "distDrive", 18.0f } } },
        { "Recoil Double Tap", { { "gsOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.75f }, { "subOn", 1.0f }, { "gsTrig", 4.0f }, { "gateOn", 1.0f }, { "gatePattern", 9.0f }, { "gateRate", 2.0f }, { "gunLevel", 0.65f }, { "gsCrack", 0.6f }, { "gsBody", 1.0f }, { "gsPitch", 90.0f }, { "gsDrop", 0.4f }, { "gsMetal", 0.1f }, { "gsHigh", 0.0f }, { "distMode", 6.0f }, { "distDrive", 22.0f } } },
        { "Shrapnel Double Tap", { { "gsOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.75f }, { "subOn", 1.0f }, { "gsTrig", 3.0f }, { "gateOn", 1.0f }, { "gatePattern", 9.0f }, { "gateRate", 0.0f }, { "gunLevel", 0.65f }, { "gsCrack", 0.9f }, { "gsBody", 0.6f }, { "gsPitch", 60.0f }, { "gsDrop", 0.4f }, { "gsMetal", 0.6f }, { "gsHigh", 0.6f }, { "distMode", 8.0f }, { "distDrive", 18.0f } } },
        { "Recoil Machine Gun", { { "gsOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.75f }, { "subOn", 1.0f }, { "gsTrig", 4.0f }, { "gateOn", 1.0f }, { "gatePattern", 8.0f }, { "gateRate", 3.0f }, { "gunLevel", 0.5f }, { "gsCrack", 0.6f }, { "gsBody", 1.0f }, { "gsPitch", 60.0f }, { "gsDrop", 0.4f }, { "gsMetal", 0.1f }, { "gsHigh", 0.0f }, { "distMode", 8.0f }, { "distDrive", 18.0f } } },
        { "Tracer Stutter", { { "gsOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.75f }, { "subOn", 1.0f }, { "gsTrig", 3.0f }, { "gateOn", 1.0f }, { "gatePattern", 7.0f }, { "gateRate", 2.0f }, { "gunLevel", 0.65f }, { "gsCrack", 0.6f }, { "gsBody", 0.6f }, { "gsPitch", 90.0f }, { "gsDrop", 0.4f }, { "gsMetal", 0.1f }, { "gsHigh", 0.6f }, { "distMode", 1.0f }, { "distDrive", 18.0f } } },
        { "Recoil Random Fire", { { "gsOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.75f }, { "subOn", 1.0f }, { "gsTrig", 4.0f }, { "gateOn", 1.0f }, { "gatePattern", 10.0f }, { "gateRate", 3.0f }, { "gunLevel", 0.65f }, { "gsCrack", 0.6f }, { "gsBody", 1.0f }, { "gsPitch", 130.0f }, { "gsDrop", 0.8f }, { "gsMetal", 0.6f }, { "gsHigh", 0.0f }, { "distMode", 7.0f }, { "distDrive", 18.0f } } },
        { "Rail Halftime Cannon", { { "gsOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.75f }, { "subOn", 1.0f }, { "gsTrig", 0.0f }, { "gateOn", 1.0f }, { "gatePattern", 6.0f }, { "gateRate", 2.0f }, { "gunLevel", 0.5f }, { "gsCrack", 0.6f }, { "gsBody", 0.6f }, { "gsPitch", 90.0f }, { "gsDrop", 0.4f }, { "gsMetal", 0.1f }, { "gsHigh", 0.0f }, { "distMode", 6.0f }, { "distDrive", 18.0f } } },
        { "Pitch: Fifth Siren", { { "pbOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "pbMode", 3.0f }, { "pbRate", 1.0f }, { "pbBend", 12.0f }, { "pbTime", 0.3f }, { "pbCurve", 1.0f }, { "distMode", 6.0f }, { "distDrive", 20.0f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 300.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.7f }, { "lfoRate", 4.0f }, { "lfoShape", 0.0f } } },
        { "Pitch: Octave Siren", { { "pbOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "pbMode", 3.0f }, { "pbRate", 2.0f }, { "pbBend", 12.0f }, { "pbTime", 0.7f }, { "pbCurve", 0.6f }, { "distMode", 7.0f }, { "distDrive", 20.0f }, { "combOn", 1.0f }, { "combFb", 0.8f }, { "combMix", 0.35f } } },
        { "Pitch: Octave Dive", { { "pbOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "pbMode", 2.0f }, { "pbRate", 1.0f }, { "pbBend", -24.0f }, { "pbTime", 0.7f }, { "pbCurve", 0.6f }, { "distMode", 7.0f }, { "distDrive", 16.0f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.6f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f } } },
        { "Pitch: Deep Per-Note Bend", { { "pbOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "pbMode", 4.0f }, { "pbRate", 0.0f }, { "pbBend", 12.0f }, { "pbTime", 0.7f }, { "pbCurve", 0.6f }, { "distMode", 6.0f }, { "distDrive", 20.0f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.6f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f } } },
        { "Pitch: Elastic Per-Note Bend", { { "pbOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "pbMode", 4.0f }, { "pbRate", 0.0f }, { "pbBend", -24.0f }, { "pbTime", 0.3f }, { "pbCurve", 1.6f }, { "distMode", 6.0f }, { "distDrive", 16.0f }, { "combOn", 1.0f }, { "combFb", 0.8f }, { "combMix", 0.35f } } },
        { "Pitch: Falling Scoop", { { "pbOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "pbMode", 1.0f }, { "pbRate", 1.0f }, { "pbBend", 7.0f }, { "pbTime", 0.3f }, { "pbCurve", 0.6f }, { "distMode", 3.0f }, { "distDrive", 20.0f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 300.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.7f }, { "lfoRate", 4.0f }, { "lfoShape", 0.0f } } },
        { "Pitch: Wide Vibrato", { { "pbOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "pbMode", 5.0f }, { "pbRate", 2.0f }, { "pbBend", 2.0f }, { "pbTime", 0.5f }, { "pbCurve", 0.6f }, { "distMode", 7.0f }, { "distDrive", 20.0f }, { "lfo2Rate", 4.0f }, { "lfo2Shape", 1.0f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.6f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f } } },
        { "Pitch: Falling Step Jumper", { { "pbOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "pbMode", 6.0f }, { "pbRate", 0.0f }, { "pbBend", 5.0f }, { "pbTime", 0.7f }, { "pbCurve", 1.0f }, { "distMode", 5.0f }, { "distDrive", 20.0f } } },
        { "Pitch: Elastic Dive", { { "pbOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "pbMode", 2.0f }, { "pbRate", 2.0f }, { "pbBend", -12.0f }, { "pbTime", 0.3f }, { "pbCurve", 1.0f }, { "distMode", 3.0f }, { "distDrive", 20.0f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.6f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f } } },
        { "Pitch: Rising Scoop", { { "pbOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "pbMode", 1.0f }, { "pbRate", 6.0f }, { "pbBend", 12.0f }, { "pbTime", 0.7f }, { "pbCurve", 1.0f }, { "distMode", 6.0f }, { "distDrive", 16.0f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 300.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.7f }, { "lfoRate", 4.0f }, { "lfoShape", 0.0f } } },
        { "Pitch: Rising Dive", { { "pbOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "pbMode", 2.0f }, { "pbRate", 6.0f }, { "pbBend", 12.0f }, { "pbTime", 0.7f }, { "pbCurve", 1.6f }, { "distMode", 6.0f }, { "distDrive", 20.0f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.6f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f } } },
        { "Pitch: Deep Vibrato", { { "pbOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "pbMode", 5.0f }, { "pbRate", 1.0f }, { "pbBend", 3.0f }, { "pbTime", 0.5f }, { "pbCurve", 0.6f }, { "distMode", 5.0f }, { "distDrive", 20.0f }, { "lfo2Rate", 4.0f }, { "lfo2Shape", 1.0f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 300.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.7f }, { "lfoRate", 4.0f }, { "lfoShape", 0.0f } } },
        { "Pitch: Rising Vibrato", { { "pbOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "pbMode", 5.0f }, { "pbRate", 0.0f }, { "pbBend", 1.0f }, { "pbTime", 0.3f }, { "pbCurve", 1.0f }, { "distMode", 7.0f }, { "distDrive", 20.0f }, { "lfo2Rate", 4.0f }, { "lfo2Shape", 0.0f }, { "combOn", 1.0f }, { "combFb", 0.8f }, { "combMix", 0.35f } } },
        { "Pitch: Wide Siren", { { "pbOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "pbMode", 3.0f }, { "pbRate", 1.0f }, { "pbBend", 12.0f }, { "pbTime", 0.3f }, { "pbCurve", 0.6f }, { "distMode", 7.0f }, { "distDrive", 16.0f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.6f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f } } },
        { "Freaky Organ Snarl", { { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "distMode", 7.0f }, { "distDrive", 18.0f }, { "fkOn", 1.0f }, { "fkShape", 2.0f }, { "fkDepth", 0.9f }, { "fkShift", 2.0f }, { "fkLfo", 0.8f }, { "lfoRate", 2.0f }, { "lfoShape", 6.0f } } },
        { "Freaky Vowel Snarl", { { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "distMode", 6.0f }, { "distDrive", 14.0f }, { "fkOn", 1.0f }, { "fkShape", 3.0f }, { "fkDepth", 0.9f }, { "fkShift", 2.0f }, { "fkLfo", 0.8f }, { "lfoRate", 5.0f }, { "lfoShape", 0.0f } } },
        { "Smear Ghost", { { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "distMode", 7.0f }, { "distDrive", 22.0f }, { "dnOn", 1.0f }, { "dnSmear", 0.4f }, { "dnAttack", 0.0f }, { "dnBlur", 0.5f } } },
        { "Freaky Square Snarl", { { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "distMode", 7.0f }, { "distDrive", 14.0f }, { "fkOn", 1.0f }, { "fkShape", 1.0f }, { "fkDepth", 0.9f }, { "fkShift", 0.0f }, { "fkLfo", 0.4f }, { "lfoRate", 5.0f }, { "lfoShape", 7.0f } } },
        { "Freaky Vowel Tilt", { { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "distMode", 3.0f }, { "distDrive", 14.0f }, { "fkOn", 1.0f }, { "fkShape", 3.0f }, { "fkDepth", 0.7f }, { "fkShift", 1.0f }, { "fkLfo", 0.8f }, { "lfoRate", 2.0f }, { "lfoShape", 7.0f } } },
        { "Freaky Square Smear", { { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "distMode", 3.0f }, { "distDrive", 18.0f }, { "fkOn", 1.0f }, { "fkShape", 1.0f }, { "fkDepth", 0.9f }, { "fkShift", 1.0f }, { "fkLfo", 0.4f }, { "lfoRate", 5.0f }, { "lfoShape", 0.0f } } },
        { "Freaky Noise Morph", { { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "distMode", 6.0f }, { "distDrive", 14.0f }, { "fkOn", 1.0f }, { "fkShape", 6.0f }, { "fkDepth", 0.7f }, { "fkShift", 0.0f }, { "fkLfo", 0.8f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f } } },
        { "Freaky Comb Scan", { { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "distMode", 6.0f }, { "distDrive", 22.0f }, { "fkOn", 1.0f }, { "fkShape", 5.0f }, { "fkDepth", 0.9f }, { "fkShift", 1.0f }, { "fkLfo", 0.8f }, { "lfoRate", 5.0f }, { "lfoShape", 0.0f } } },
        { "Freaky Vowel Morph", { { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "distMode", 3.0f }, { "distDrive", 14.0f }, { "fkOn", 1.0f }, { "fkShape", 3.0f }, { "fkDepth", 0.9f }, { "fkShift", 1.0f }, { "fkLfo", 0.8f }, { "lfoRate", 4.0f }, { "lfoShape", 6.0f } } },
        { "Tape Spectra Melt", { { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "distMode", 6.0f }, { "distDrive", 18.0f }, { "tpOn", 1.0f }, { "tpWarble", 0.4f }, { "tpDrive", 0.5f }, { "fkOn", 1.0f }, { "fkShape", 3.0f }, { "fkDepth", 0.6f }, { "fkLfo", 0.4f }, { "lfoRate", 2.0f } } },
        { "Freaky Square Tilt", { { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "distMode", 6.0f }, { "distDrive", 18.0f }, { "fkOn", 1.0f }, { "fkShape", 1.0f }, { "fkDepth", 0.9f }, { "fkShift", 2.0f }, { "fkLfo", 0.4f }, { "lfoRate", 4.0f }, { "lfoShape", 6.0f } } },
        { "Freaky Bell Smear", { { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "distMode", 7.0f }, { "distDrive", 18.0f }, { "fkOn", 1.0f }, { "fkShape", 4.0f }, { "fkDepth", 0.7f }, { "fkShift", 1.0f }, { "fkLfo", 0.8f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f } } },
        { "Freaky Bell Tilt", { { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "distMode", 7.0f }, { "distDrive", 22.0f }, { "fkOn", 1.0f }, { "fkShape", 4.0f }, { "fkDepth", 0.9f }, { "fkShift", 2.0f }, { "fkLfo", 0.4f }, { "lfoRate", 5.0f }, { "lfoShape", 0.0f } } },
        { "Suppressed Growl", { { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "distMode", 7.0f }, { "distDrive", 24.0f }, { "flOn", 1.0f }, { "flDepth", 0.5f }, { "flSharp", 0.5f }, { "flSpeed", 0.4f }, { "combOn", 1.0f }, { "combFb", 0.85f }, { "combMix", 0.5f } } },
        { "Freaky Bell Snarl", { { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "distMode", 3.0f }, { "distDrive", 14.0f }, { "fkOn", 1.0f }, { "fkShape", 4.0f }, { "fkDepth", 0.9f }, { "fkShift", 2.0f }, { "fkLfo", 0.8f }, { "lfoRate", 2.0f }, { "lfoShape", 6.0f } } },
        { "Freaky Noise Snarl", { { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "distMode", 7.0f }, { "distDrive", 18.0f }, { "fkOn", 1.0f }, { "fkShape", 6.0f }, { "fkDepth", 0.9f }, { "fkShift", 1.0f }, { "fkLfo", 0.4f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f } } },
        { "Rack: Static Transient Snap", { { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "distMode", 0.0f }, { "distDrive", 20.0f }, { "trOn", 1.0f }, { "trAttack", 0.9f }, { "trSustain", -0.5f }, { "gateOn", 1.0f }, { "gatePattern", 3.0f }, { "gateRate", 2.0f } } },
        { "Rack: Servo Bit Wub", { { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "distMode", 0.0f }, { "distDrive", 20.0f }, { "crOn", 1.0f }, { "crRate", 8000.0f }, { "crBits", 9.0f }, { "crMix", 0.4f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 300.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.7f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f } } },
        { "Rack: Circuit Shift Spiral", { { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "distMode", 6.0f }, { "distDrive", 20.0f }, { "fsOn", 1.0f }, { "fsShift", 30.0f }, { "fsFb", 0.7f }, { "fsSpread", 0.5f }, { "fsMix", 0.5f } } },
        { "Rack: Servo Tape Stop Drop", { { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "distMode", 0.0f }, { "distDrive", 20.0f }, { "tsOn", 1.0f }, { "tsMode", 3.0f }, { "tsTime", 400.0f }, { "tsCurve", -0.4f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.6f }, { "lfoRate", 4.0f } } },
        { "Rack: Voltage Bit Wub", { { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "distMode", 6.0f }, { "distDrive", 20.0f }, { "crOn", 1.0f }, { "crRate", 8000.0f }, { "crBits", 5.0f }, { "crMix", 0.6f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 300.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.7f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f } } },
        { "Rack: Circuit Transient Snap", { { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "distMode", 7.0f }, { "distDrive", 16.0f }, { "trOn", 1.0f }, { "trAttack", 0.9f }, { "trSustain", 0.4f }, { "gateOn", 1.0f }, { "gatePattern", 3.0f }, { "gateRate", 2.0f } } },
        { "Rack: Circuit Bit Wub", { { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "distMode", 7.0f }, { "distDrive", 20.0f }, { "crOn", 1.0f }, { "crRate", 4000.0f }, { "crBits", 9.0f }, { "crMix", 0.6f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 300.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.7f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f } } },
        { "Rack: Digital Ring Mod Sweep", { { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "distMode", 7.0f }, { "distDrive", 16.0f }, { "rmOn", 1.0f }, { "rmFreq", 600.0f }, { "rmShape", 0.0f }, { "rmMix", 0.5f }, { "lfo2Rate", 1.0f }, { "lfo2Shape", 1.0f }, { "m1Src", 2.0f }, { "m1Dst", 39.0f }, { "m1Amt", 0.6f } } },
        { "Rack: Digital Bit Wub", { { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "distMode", 7.0f }, { "distDrive", 20.0f }, { "crOn", 1.0f }, { "crRate", 12000.0f }, { "crBits", 9.0f }, { "crMix", 0.4f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 300.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.7f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f } } },
        { "Rack: Broken Tape Stop Drop", { { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "distMode", 7.0f }, { "distDrive", 20.0f }, { "tsOn", 1.0f }, { "tsMode", 3.0f }, { "tsTime", 400.0f }, { "tsCurve", 0.4f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.6f }, { "lfoRate", 4.0f } } },
        { "Rack: Voltage Tape Stop Drop", { { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "distMode", 0.0f }, { "distDrive", 16.0f }, { "tsOn", 1.0f }, { "tsMode", 1.0f }, { "tsTime", 400.0f }, { "tsCurve", 0.4f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.6f }, { "lfoRate", 4.0f } } },
        { "Rack: Voltage Transient Snap", { { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "distMode", 6.0f }, { "distDrive", 16.0f }, { "trOn", 1.0f }, { "trAttack", 0.6f }, { "trSustain", 0.4f }, { "gateOn", 1.0f }, { "gatePattern", 2.0f }, { "gateRate", 2.0f } } },
        { "Rack: Circuit Tape Stop Drop", { { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "distMode", 7.0f }, { "distDrive", 16.0f }, { "tsOn", 1.0f }, { "tsMode", 3.0f }, { "tsTime", 400.0f }, { "tsCurve", -0.4f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.6f }, { "lfoRate", 4.0f } } },
        { "Rack: Circuit Glitch Slicer", { { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "distMode", 0.0f }, { "distDrive", 16.0f }, { "glOn", 1.0f }, { "glGrid", 2.0f }, { "glRate", 3.0f }, { "glChance", 0.6f }, { "glReverse", 0.6f }, { "glPitch", 0.0f } } },
        { "Rack: Voltage Glitch Slicer", { { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "distMode", 6.0f }, { "distDrive", 16.0f }, { "glOn", 1.0f }, { "glGrid", 1.0f }, { "glRate", 2.0f }, { "glChance", 0.4f }, { "glReverse", 0.6f }, { "glPitch", -12.0f } } },
        { "Rack: Static Glitch Slicer", { { "ottOn", 1.0f }, { "ottDepth", 0.7f }, { "subOn", 1.0f }, { "distMode", 6.0f }, { "distDrive", 20.0f }, { "glOn", 1.0f }, { "glGrid", 1.0f }, { "glRate", 2.0f }, { "glChance", 0.4f }, { "glReverse", 0.0f }, { "glPitch", 12.0f } } },
        { "Loop: 1/8 Double-Time", { { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "subOn", 1.0f }, { "distMode", 6.0f }, { "distDrive", 18.0f }, { "lpOn", 1.0f }, { "lpLen", 1.0f }, { "lpSpeed", 3.0f }, { "lpTrig", 3.0f }, { "lpFade", 0.3f } } },
        { "Loop: Bar Half-Speed", { { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "subOn", 1.0f }, { "distMode", 3.0f }, { "distDrive", 14.0f }, { "lpOn", 1.0f }, { "lpLen", 4.0f }, { "lpSpeed", 2.0f }, { "lpTrig", 1.0f }, { "lpFade", 0.0f } } },
        { "Scatter: Hail Field", { { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "subOn", 1.0f }, { "distMode", 6.0f }, { "distDrive", 18.0f }, { "scOn", 1.0f }, { "scSize", 160.0f }, { "scDensity", 40.0f }, { "scPitch", -12.0f }, { "scSpread", 0.0f }, { "scSpray", 80.0f }, { "scReverse", 0.5f }, { "scMix", 0.5f } } },
        { "Loop: Beat Repeat", { { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "subOn", 1.0f }, { "distMode", 7.0f }, { "distDrive", 14.0f }, { "lpOn", 1.0f }, { "lpLen", 2.0f }, { "lpSpeed", 0.0f }, { "lpTrig", 3.0f }, { "lpFade", 0.0f } } },
        { "Loop: Beat Reverse", { { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "subOn", 1.0f }, { "distMode", 3.0f }, { "distDrive", 14.0f }, { "lpOn", 1.0f }, { "lpLen", 2.0f }, { "lpSpeed", 1.0f }, { "lpTrig", 3.0f }, { "lpFade", 0.3f } } },
        { "Loop: 2-Beat Half-Speed", { { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "subOn", 1.0f }, { "distMode", 6.0f }, { "distDrive", 14.0f }, { "lpOn", 1.0f }, { "lpLen", 3.0f }, { "lpSpeed", 2.0f }, { "lpTrig", 1.0f }, { "lpFade", 0.0f } } },
        { "Scatter: Mist Storm", { { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "subOn", 1.0f }, { "distMode", 7.0f }, { "distDrive", 18.0f }, { "scOn", 1.0f }, { "scSize", 300.0f }, { "scDensity", 40.0f }, { "scPitch", 0.0f }, { "scSpread", 7.0f }, { "scSpray", 700.0f }, { "scReverse", 0.5f }, { "scMix", 0.5f } } },
        { "Loop: Bar Double-Time", { { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "subOn", 1.0f }, { "distMode", 7.0f }, { "distDrive", 18.0f }, { "lpOn", 1.0f }, { "lpLen", 4.0f }, { "lpSpeed", 3.0f }, { "lpTrig", 3.0f }, { "lpFade", 0.0f } } },
        { "Scatter: Glitter Cloud", { { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "subOn", 1.0f }, { "distMode", 6.0f }, { "distDrive", 18.0f }, { "scOn", 1.0f }, { "scSize", 160.0f }, { "scDensity", 24.0f }, { "scPitch", 7.0f }, { "scSpread", 0.0f }, { "scSpray", 300.0f }, { "scReverse", 0.0f }, { "scMix", 0.5f } } },
        { "Loop: Beat Half Reverse", { { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "subOn", 1.0f }, { "distMode", 3.0f }, { "distDrive", 18.0f }, { "lpOn", 1.0f }, { "lpLen", 2.0f }, { "lpSpeed", 4.0f }, { "lpTrig", 3.0f }, { "lpFade", 0.0f } } },
        { "Scatter: Sand Cloud", { { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "subOn", 1.0f }, { "distMode", 6.0f }, { "distDrive", 14.0f }, { "scOn", 1.0f }, { "scSize", 40.0f }, { "scDensity", 24.0f }, { "scPitch", 0.0f }, { "scSpread", 0.0f }, { "scSpray", 700.0f }, { "scReverse", 0.5f }, { "scMix", 0.35f } } },
        { "Loop: 1/8 Repeat", { { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "subOn", 1.0f }, { "distMode", 7.0f }, { "distDrive", 18.0f }, { "lpOn", 1.0f }, { "lpLen", 1.0f }, { "lpSpeed", 0.0f }, { "lpTrig", 1.0f }, { "lpFade", 0.0f } } },
        { "Scatter: Sand Field", { { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "subOn", 1.0f }, { "distMode", 6.0f }, { "distDrive", 18.0f }, { "scOn", 1.0f }, { "scSize", 40.0f }, { "scDensity", 12.0f }, { "scPitch", -12.0f }, { "scSpread", 7.0f }, { "scSpray", 700.0f }, { "scReverse", 0.0f }, { "scMix", 0.35f } } },
        { "Loop: Bar Half Reverse", { { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "subOn", 1.0f }, { "distMode", 7.0f }, { "distDrive", 18.0f }, { "lpOn", 1.0f }, { "lpLen", 4.0f }, { "lpSpeed", 4.0f }, { "lpTrig", 1.0f }, { "lpFade", 0.3f } } },
        { "Stadium Ensemble Wub", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f }, { "distMode", 7.0f }, { "distDrive", 16.0f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 300.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.65f }, { "lfoRate", 4.0f }, { "lfoShape", 0.0f }, { "chOn", 1.0f }, { "chVoices", 1.0f }, { "chDetune", 0.5f }, { "chSpread", 1.0f }, { "chMix", 0.5f }, { "width", 1.3f } } },
        { "Wide Ensemble Growl", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f }, { "distMode", 6.0f }, { "distDrive", 20.0f }, { "chOn", 1.0f }, { "chVoices", 2.0f }, { "chDetune", 0.5f }, { "chSpread", 1.0f }, { "chMix", 0.5f }, { "width", 1.3f } } },
        { "Vast Haas Spread Riddim", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f }, { "distMode", 3.0f }, { "distDrive", 16.0f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.7f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f }, { "apOn", 1.0f }, { "apDepth", 0.0f }, { "apHaas", 12.0f } } },
        { "Wide Room Growl", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f }, { "distMode", 6.0f }, { "distDrive", 20.0f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 300.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.65f }, { "lfoRate", 4.0f }, { "lfoShape", 0.0f }, { "spOn", 1.0f }, { "spMode", 2.0f }, { "spMix", 0.2f }, { "spSize", 0.35f } } },
        { "Cavern Tremolo Growl", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f }, { "distMode", 7.0f }, { "distDrive", 20.0f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.7f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f }, { "apOn", 1.0f }, { "apMode", 1.0f }, { "apRate", 4.0f }, { "apDepth", 0.6f } } },
        { "Vast Tremolo Wub", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f }, { "distMode", 3.0f }, { "distDrive", 16.0f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 300.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.65f }, { "lfoRate", 4.0f }, { "lfoShape", 0.0f }, { "apOn", 1.0f }, { "apMode", 1.0f }, { "apRate", 6.0f }, { "apDepth", 0.6f } } },
        { "Vast Haas Spread Wub", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f }, { "distMode", 6.0f }, { "distDrive", 20.0f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.7f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f }, { "apOn", 1.0f }, { "apDepth", 0.0f }, { "apHaas", 20.0f } } },
        { "Stadium Ensemble Riddim", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f }, { "distMode", 3.0f }, { "distDrive", 16.0f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.7f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f }, { "chOn", 1.0f }, { "chVoices", 1.0f }, { "chDetune", 0.5f }, { "chSpread", 1.0f }, { "chMix", 0.5f }, { "width", 1.3f } } },
        { "Vast Auto-Pan Riddim", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f }, { "distMode", 3.0f }, { "distDrive", 20.0f }, { "combOn", 1.0f }, { "combFb", 0.85f }, { "combMix", 0.45f }, { "apOn", 1.0f }, { "apMode", 0.0f }, { "apRate", 6.0f }, { "apShape", 4.0f }, { "apDepth", 0.75f } } },
        { "Cavern Echo Riddim", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f }, { "distMode", 6.0f }, { "distDrive", 16.0f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 300.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.65f }, { "lfoRate", 4.0f }, { "lfoShape", 0.0f }, { "spOn", 1.0f }, { "spMode", 0.0f }, { "spTime", 1.0f }, { "spMix", 0.3f } } },
        { "Vast Room Bass", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f }, { "distMode", 3.0f }, { "distDrive", 20.0f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 300.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.65f }, { "lfoRate", 4.0f }, { "lfoShape", 0.0f }, { "spOn", 1.0f }, { "spMode", 2.0f }, { "spMix", 0.2f }, { "spSize", 0.35f } } },
        { "Wide Tremolo Growl", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f }, { "distMode", 6.0f }, { "distDrive", 16.0f }, { "apOn", 1.0f }, { "apMode", 1.0f }, { "apRate", 6.0f }, { "apDepth", 0.6f } } },
        { "Slam Glue", { { "dtOn", 1.0f }, { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.8f }, { "distMode", 6.0f }, { "distDrive", 22.0f }, { "dtSlam", 6.0f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 300.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.7f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f } } },
        { "Air Lift Glue", { { "dtOn", 1.0f }, { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.8f }, { "distMode", 7.0f }, { "distDrive", 18.0f }, { "dtFizz", 5.0f }, { "combOn", 1.0f }, { "combFb", 0.85f }, { "combMix", 0.45f } } },
        { "Octave Floor Glue", { { "dtOn", 1.0f }, { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.8f }, { "distMode", 6.0f }, { "distDrive", 18.0f }, { "dtOct", 0.7f }, { "dtSub", 0.6f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.6f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f } } },
        { "Low Focus Glue", { { "dtOn", 1.0f }, { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.8f }, { "distMode", 7.0f }, { "distDrive", 22.0f }, { "dtFocus", 150.0f }, { "distSplit", 140.0f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.6f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f } } },
        { "Sub Weight Booster", { { "dtOn", 1.0f }, { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f }, { "distMode", 7.0f }, { "distDrive", 22.0f }, { "dtSub", 0.85f }, { "dtWeight", 0.6f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 300.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.7f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f } } },
        { "Low Focus Booster", { { "dtOn", 1.0f }, { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.8f }, { "distMode", 7.0f }, { "distDrive", 18.0f }, { "dtFocus", 90.0f }, { "distSplit", 140.0f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 300.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.7f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f } } },
        { "Octave Floor Polish", { { "dtOn", 1.0f }, { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f }, { "distMode", 6.0f }, { "distDrive", 18.0f }, { "dtOct", 0.7f }, { "dtSub", 0.6f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 300.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.7f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f } } },
        { "Body Push Glue", { { "dtOn", 1.0f }, { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.8f }, { "distMode", 7.0f }, { "distDrive", 18.0f }, { "dtBody", 4.0f }, { "dtGrowl", 3.0f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.6f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f } } },
        { "Duck Pump Master", { { "dtOn", 1.0f }, { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.8f }, { "distMode", 6.0f }, { "distDrive", 18.0f }, { "dtDuck", 0.8f }, { "drOn", 1.0f }, { "drKPat", 0.0f }, { "drSOn", 0.0f }, { "drHOn", 0.0f }, { "combOn", 1.0f }, { "combFb", 0.85f }, { "combMix", 0.45f } } },
        { "Thump Finisher", { { "dtOn", 1.0f }, { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f }, { "distMode", 7.0f }, { "distDrive", 22.0f }, { "dtThump", 0.85f }, { "dtFocus", 80.0f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 300.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.7f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f } } },
        { "Low Focus Finisher", { { "dtOn", 1.0f }, { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.8f }, { "distMode", 7.0f }, { "distDrive", 18.0f }, { "dtFocus", 90.0f }, { "distSplit", 140.0f }, { "combOn", 1.0f }, { "combFb", 0.85f }, { "combMix", 0.45f } } },
        { "Slam Polish", { { "dtOn", 1.0f }, { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f }, { "distMode", 7.0f }, { "distDrive", 18.0f }, { "dtSlam", 10.0f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 300.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.7f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f } } },
        { "Kit: Festival Beat", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "drOn", 1.0f }, { "drKOn", 1.0f }, { "drSOn", 1.0f }, { "drHOn", 1.0f }, { "drKPat", 11.0f }, { "drSPat", 0.0f }, { "drHPat", 2.0f }, { "distMode", 0.0f }, { "distDrive", 18.0f }, { "drGlue", 0.5f }, { "drPunch", 0.8f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 300.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.7f }, { "lfoRate", 4.0f }, { "lfoShape", 0.0f } } },
        { "Kit: Basement Beat", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "drOn", 1.0f }, { "drKOn", 1.0f }, { "drSOn", 1.0f }, { "drHOn", 1.0f }, { "drKPat", 9.0f }, { "drSPat", 12.0f }, { "drHPat", 5.0f }, { "distMode", 7.0f }, { "distDrive", 14.0f }, { "drGlue", 0.5f }, { "drPunch", 0.5f }, { "combOn", 1.0f }, { "combFb", 0.85f }, { "combMix", 0.45f }, { "drXOn", 1.0f }, { "drXPat", 2.0f } } },
        { "Kit: Rooftop Beat", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "drOn", 1.0f }, { "drKOn", 1.0f }, { "drSOn", 1.0f }, { "drHOn", 1.0f }, { "drKPat", 0.0f }, { "drSPat", 7.0f }, { "drHPat", 12.0f }, { "distMode", 0.0f }, { "distDrive", 14.0f }, { "drGlue", 0.5f }, { "drPunch", 0.5f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 300.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.7f }, { "lfoRate", 4.0f }, { "lfoShape", 0.0f } } },
        { "Kit: Garage Pattern", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "drOn", 1.0f }, { "drKOn", 1.0f }, { "drSOn", 1.0f }, { "drHOn", 1.0f }, { "drKPat", 8.0f }, { "drSPat", 8.0f }, { "drHPat", 6.0f }, { "distMode", 0.0f }, { "distDrive", 14.0f }, { "drGlue", 0.7f }, { "drPunch", 0.8f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.6f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f } } },
        { "Kit: Bunker Beat", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "drOn", 1.0f }, { "drKOn", 1.0f }, { "drSOn", 1.0f }, { "drHOn", 1.0f }, { "drKPat", 6.0f }, { "drSPat", 0.0f }, { "drHPat", 3.0f }, { "distMode", 6.0f }, { "distDrive", 14.0f }, { "drGlue", 0.5f }, { "drPunch", 0.8f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 300.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.7f }, { "lfoRate", 4.0f }, { "lfoShape", 0.0f }, { "drBOn", 1.0f }, { "drBPat", 6.0f }, { "drXOn", 1.0f }, { "drXPat", 0.0f } } },
        { "Kit: Garage Break", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "drOn", 1.0f }, { "drKOn", 1.0f }, { "drSOn", 1.0f }, { "drHOn", 1.0f }, { "drKPat", 9.0f }, { "drSPat", 2.0f }, { "drHPat", 1.0f }, { "distMode", 6.0f }, { "distDrive", 18.0f }, { "drGlue", 0.7f }, { "drPunch", 0.8f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 300.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.7f }, { "lfoRate", 4.0f }, { "lfoShape", 0.0f } } },
        { "Kit: Basement Pattern", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "drOn", 1.0f }, { "drKOn", 1.0f }, { "drSOn", 1.0f }, { "drHOn", 1.0f }, { "drKPat", 10.0f }, { "drSPat", 4.0f }, { "drHPat", 0.0f }, { "distMode", 0.0f }, { "distDrive", 14.0f }, { "drGlue", 0.5f }, { "drPunch", 0.5f }, { "combOn", 1.0f }, { "combFb", 0.85f }, { "combMix", 0.45f }, { "drBOn", 1.0f }, { "drBPat", 11.0f } } },
        { "Kit: Festival Pattern", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "drOn", 1.0f }, { "drKOn", 1.0f }, { "drSOn", 1.0f }, { "drHOn", 1.0f }, { "drKPat", 4.0f }, { "drSPat", 13.0f }, { "drHPat", 3.0f }, { "distMode", 7.0f }, { "distDrive", 18.0f }, { "drGlue", 0.5f }, { "drPunch", 0.5f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.6f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f }, { "drBOn", 1.0f }, { "drBPat", 2.0f } } },
        { "Kit: Rooftop Pattern", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "drOn", 1.0f }, { "drKOn", 1.0f }, { "drSOn", 1.0f }, { "drHOn", 1.0f }, { "drKPat", 1.0f }, { "drSPat", 9.0f }, { "drHPat", 10.0f }, { "distMode", 0.0f }, { "distDrive", 18.0f }, { "drGlue", 0.5f }, { "drPunch", 0.5f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 300.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.7f }, { "lfoRate", 4.0f }, { "lfoShape", 0.0f }, { "drXOn", 1.0f }, { "drXPat", 9.0f } } },
        { "Kit: Garage Beat", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "drOn", 1.0f }, { "drKOn", 1.0f }, { "drSOn", 1.0f }, { "drHOn", 1.0f }, { "drKPat", 1.0f }, { "drSPat", 6.0f }, { "drHPat", 15.0f }, { "distMode", 7.0f }, { "distDrive", 18.0f }, { "drGlue", 0.5f }, { "drPunch", 0.8f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.6f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f } } },
        { "Build & Drop: Tearout 4 Bars Detonate", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 280.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.72f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f }, { "riseOn", 1.0f }, { "riseAuto", 3.0f }, { "riseAmt", 1.0f }, { "risePitch", 12.0f }, { "riseNoise", 0.6f }, { "riseStutter", 0.4f }, { "riseImpact", 1.0f }, { "distMode", 7.0f }, { "distDrive", 18.0f } } },
        { "Riser: Pressure 8 Bars", { { "distDrive", 10.0f }, { "riseOn", 1.0f }, { "riseAuto", 4.0f }, { "riseAmt", 1.0f }, { "riseNoise", 0.8f }, { "riseTone", 0.8f }, { "risePitch", 12.0f }, { "riseFilter", 0.8f }, { "riseStutter", 0.0f }, { "riseWash", 0.5f }, { "riseImpact", 0.4f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f } } },
        { "Studio: Arena Build", { { "dsOn", 1.0f }, { "dsTrig", 1.0f }, { "dsBars", 2.0f }, { "dsIntensity", 1.0f }, { "dsToneLvl", 0.4f }, { "dsNoiseLvl", 0.7f }, { "dsRollLvl", 0.9f }, { "dsRollAccel", 0.6f }, { "dsImpLvl", 1.0f }, { "dsImpSub", 0.9f }, { "distDrive", 12.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f } } },
        { "Riser: Ignition 8 Bars", { { "distDrive", 10.0f }, { "riseOn", 1.0f }, { "riseAuto", 4.0f }, { "riseAmt", 1.0f }, { "riseNoise", 0.4f }, { "riseTone", 0.0f }, { "risePitch", 12.0f }, { "riseFilter", 0.5f }, { "riseStutter", 0.0f }, { "riseWash", 0.5f }, { "riseImpact", 0.4f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f } } },
        { "Studio: Club Build", { { "dsOn", 1.0f }, { "dsTrig", 1.0f }, { "dsBars", 3.0f }, { "dsIntensity", 1.0f }, { "dsToneLvl", 0.4f }, { "dsNoiseLvl", 0.7f }, { "dsRollLvl", 0.9f }, { "dsRollAccel", 0.6f }, { "dsImpLvl", 1.0f }, { "dsImpSub", 0.6f }, { "distDrive", 12.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f } } },
        { "Riser: Pressure 4 Bars", { { "distDrive", 10.0f }, { "riseOn", 1.0f }, { "riseAuto", 3.0f }, { "riseAmt", 1.0f }, { "riseNoise", 0.4f }, { "riseTone", 0.8f }, { "risePitch", 7.0f }, { "riseFilter", 0.8f }, { "riseStutter", 1.0f }, { "riseWash", 0.0f }, { "riseImpact", 0.9f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f } } },
        { "Riser: Rocket 8 Bars", { { "distDrive", 10.0f }, { "riseOn", 1.0f }, { "riseAuto", 4.0f }, { "riseAmt", 1.0f }, { "riseNoise", 0.4f }, { "riseTone", 0.0f }, { "risePitch", 7.0f }, { "riseFilter", 0.8f }, { "riseStutter", 0.0f }, { "riseWash", 0.5f }, { "riseImpact", 0.4f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f } } },
        { "Riser: Pressure 2 Bars", { { "distDrive", 10.0f }, { "riseOn", 1.0f }, { "riseAuto", 2.0f }, { "riseAmt", 1.0f }, { "riseNoise", 0.4f }, { "riseTone", 0.8f }, { "risePitch", 24.0f }, { "riseFilter", 0.5f }, { "riseStutter", 0.0f }, { "riseWash", 0.0f }, { "riseImpact", 0.9f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f } } },
        { "Riser: Ignition 4 Bars", { { "distDrive", 10.0f }, { "riseOn", 1.0f }, { "riseAuto", 3.0f }, { "riseAmt", 1.0f }, { "riseNoise", 0.4f }, { "riseTone", 0.0f }, { "risePitch", 12.0f }, { "riseFilter", 0.5f }, { "riseStutter", 1.0f }, { "riseWash", 0.5f }, { "riseImpact", 0.4f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f } } },
        { "Riser: Uplift 4 Bars", { { "distDrive", 10.0f }, { "riseOn", 1.0f }, { "riseAuto", 3.0f }, { "riseAmt", 1.0f }, { "riseNoise", 0.8f }, { "riseTone", 0.5f }, { "risePitch", 24.0f }, { "riseFilter", 0.8f }, { "riseStutter", 0.0f }, { "riseWash", 0.5f }, { "riseImpact", 0.4f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f } } },
        { "Build & Drop: Heavy 2 Bars Detonate", { { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.65f }, { "filtOn", 1.0f }, { "filtType", 0.0f }, { "filtCutoff", 280.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.72f }, { "lfoRate", 4.0f }, { "lfoShape", 7.0f }, { "riseOn", 1.0f }, { "riseAuto", 2.0f }, { "riseAmt", 1.0f }, { "risePitch", 7.0f }, { "riseNoise", 0.6f }, { "riseStutter", 0.4f }, { "riseImpact", 1.0f }, { "distMode", 7.0f }, { "distDrive", 18.0f } } },
        { "Riser: Uplift 8 Bars", { { "distDrive", 10.0f }, { "riseOn", 1.0f }, { "riseAuto", 4.0f }, { "riseAmt", 1.0f }, { "riseNoise", 0.4f }, { "riseTone", 0.8f }, { "risePitch", 0.0f }, { "riseFilter", 0.5f }, { "riseStutter", 0.5f }, { "riseWash", 0.0f }, { "riseImpact", 0.9f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f } } },
        { "Riser: Rocket 2 Bars", { { "distDrive", 10.0f }, { "riseOn", 1.0f }, { "riseAuto", 2.0f }, { "riseAmt", 1.0f }, { "riseNoise", 0.8f }, { "riseTone", 0.0f }, { "risePitch", 12.0f }, { "riseFilter", 0.5f }, { "riseStutter", 0.0f }, { "riseWash", 0.0f }, { "riseImpact", 0.4f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f } } },
        { "Riser: Uplift 1 Bar", { { "distDrive", 10.0f }, { "riseOn", 1.0f }, { "riseAuto", 1.0f }, { "riseAmt", 1.0f }, { "riseNoise", 0.4f }, { "riseTone", 0.5f }, { "risePitch", 7.0f }, { "riseFilter", 0.5f }, { "riseStutter", 0.0f }, { "riseWash", 0.5f }, { "riseImpact", 0.4f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f } } },
        // ---- Draw page: presets built on the drawn envelopes
        { "Draw: Hit Pluck Filter", { { "distMode", 7.0f }, { "distDrive", 18.0f }, { "filtOn", 1.0f }, { "filtCutoff", 260.0f }, { "filtReso", 0.55f }, { "filtLfo", 0.0f }, { "dw1Trig", 2.0f }, { "dw1Len", 2.0f }, { "dw1Smooth", 0.05f }, { "m1Src", 25.0f }, { "m1Dst", 15.0f }, { "m1Amt", 0.55f }, { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f } } },
        { "Draw: Swelling Comb", { { "distMode", 6.0f }, { "distDrive", 20.0f }, { "combOn", 1.0f }, { "combFreq", 120.0f }, { "combFb", 0.85f }, { "combMix", 0.55f }, { "dw2Len", 4.0f }, { "m1Src", 26.0f }, { "m1Dst", 8.0f }, { "m1Amt", 0.35f }, { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f } } },
        { "Draw: Falling Vowels", { { "distMode", 3.0f }, { "distDrive", 14.0f }, { "fmtOn", 1.0f }, { "fmtLfo", 0.0f }, { "fmtReso", 0.7f }, { "fmtMix", 0.85f }, { "dw3Len", 3.0f }, { "m1Src", 27.0f }, { "m1Dst", 12.0f }, { "m1Amt", 1.0f }, { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f } } },
        { "Draw: Triangle Phaser", { { "distMode", 0.0f }, { "distDrive", 12.0f }, { "phsOn", 1.0f }, { "phsMode", 0.0f }, { "phsFb", 0.75f }, { "phsMix", 0.6f }, { "dw4Len", 5.0f }, { "dw4Smooth", 0.2f }, { "m1Src", 28.0f }, { "m1Dst", 18.0f }, { "m1Amt", 0.6f }, { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f } } },
        { "Draw: Stair Formant", { { "distMode", 6.0f }, { "distDrive", 18.0f }, { "fmtOn", 1.0f }, { "fmtBank", 2.0f }, { "fmtLfo", 0.3f }, { "fmtMix", 0.8f }, { "lfoRate", 4.0f }, { "dw5Len", 4.0f }, { "dw5Smooth", 0.0f }, { "m1Src", 29.0f }, { "m1Dst", 13.0f }, { "m1Amt", 0.6f }, { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f } } },
        { "Draw: Bouncing Drive", { { "distMode", 7.0f }, { "distDrive", 12.0f }, { "filtOn", 1.0f }, { "filtCutoff", 500.0f }, { "filtReso", 0.45f }, { "filtLfo", 0.0f }, { "dw6Trig", 2.0f }, { "dw6Len", 4.0f }, { "m1Src", 30.0f }, { "m1Dst", 1.0f }, { "m1Amt", 0.45f }, { "m2Src", 30.0f }, { "m2Dst", 15.0f }, { "m2Amt", 0.4f }, { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f } } },
        { "Draw: Drawn Wobble", { { "distMode", 0.0f }, { "distDrive", 16.0f }, { "filtOn", 1.0f }, { "filtCutoff", 240.0f }, { "filtReso", 0.6f }, { "filtLfo", 0.0f }, { "dw7Len", 5.0f }, { "dw7Smooth", 0.05f }, { "m1Src", 31.0f }, { "m1Dst", 15.0f }, { "m1Amt", 0.5f }, { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f } } },
        { "Draw: Chopped Cutoff", { { "distMode", 1.0f }, { "distDrive", 16.0f }, { "filtOn", 1.0f }, { "filtCutoff", 200.0f }, { "filtReso", 0.5f }, { "filtLfo", 0.0f }, { "dw8Len", 4.0f }, { "dw8Smooth", 0.04f }, { "m1Src", 32.0f }, { "m1Dst", 15.0f }, { "m1Amt", 0.6f }, { "m2Src", 32.0f }, { "m2Dst", 1.0f }, { "m2Amt", 0.25f }, { "subOn", 1.0f }, { "ottOn", 1.0f }, { "ottDepth", 0.6f } } },
        { "Synth: Spectral Formant Leviathan", { { "synOn", 1.f }, { "synPlayMode", 1.f }, { "synAWave", 22.f }, { "synBWave", 17.f }, { "synFACut", 1800.f }, { "fkOn", 1.f }, { "fkShape", 3.f }, { "fkDepth", 0.65f }, { "fmtOn", 1.f }, { "fmtBank", 2.f }, { "distMode", 10.f }, { "distDrive", 20.f }, { "ottOn", 1.f }, { "ottDepth", 0.72f } } },
    };
    return list;
}
} // namespace

AudioProcessorValueTreeState::ParameterLayout RipsawAudioProcessor::createLayout()
{
    std::vector<std::unique_ptr<RangedAudioParameter>> ps;

    auto addF = [&] (const char* id, const char* name, NormalisableRange<float> r, float def,
                     String (*fmt) (float, int))
    {
        ps.push_back (std::make_unique<AudioParameterFloat> (
            ParameterID { id, 1 }, name, r, def,
            AudioParameterFloatAttributes().withStringFromValueFunction (fmt)));
    };
    auto addB = [&] (const char* id, const char* name, bool def)
    { ps.push_back (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def)); };
    auto addC = [&] (const char* id, const char* name, const StringArray& c, int def)
    { ps.push_back (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, c, def)); };

    // Master
    addF ("inGain", "Input", { -24.0f, 24.0f }, 0.0f, fmtDb);
    addF ("outGain", "Output", { -24.0f, 24.0f }, 0.0f, fmtDb);
    addF ("mix", "Mix", { 0.0f, 1.0f }, 1.0f, fmtPct);
    addB ("clip", "Clipper", true);
    addF ("width", "Width", { 0.0f, 2.0f }, 1.0f, fmtPct);
    addB ("subOn", "Sub Keeper", false);
    addF ("subFreq", "Sub Freq", skewed (40.0f, 250.0f, 100.0f), 90.0f, fmtHz);

    // LFO
    addC ("lfoRate", "LFO Rate", kRateNames, 4);
    addC ("lfoShape", "LFO Shape", kShapeNames, 0);
    addC ("lfoPattern", "Wub Pattern", kWubNames, 0);
    addF ("lfoSmooth", "LFO Smooth", skewed (0.0f, 60.0f, 10.0f), 3.0f, fmtMs);
    addF ("lfoPhase", "LFO Phase", { 0.0f, 1.0f }, 0.0f, fmtDeg);
    addF ("lfoDepth", "LFO Depth", { 0.0f, 1.0f }, 1.0f, fmtPct);
    addF ("lfoSkew", "LFO Skew", { -1.0f, 1.0f }, 0.0f, fmtBi);
    addF ("lfoChaos", "LFO Chaos", { 0.0f, 1.0f }, 0.0f, fmtPct);

    // Distortion
    addB ("distOn", "Distort On", true);
    addC ("distMode", "Distort Mode", kDistNames, 0);
    addF ("distDrive", "Drive", { 0.0f, 48.0f }, 12.0f, fmtDb);
    addF ("distBias", "Bias", { -1.0f, 1.0f }, 0.0f, fmtBi);
    addF ("distTone", "Tone", skewed (500.0f, 20000.0f, 4000.0f), 14000.0f, fmtHz);
    addF ("distMix", "Distort Mix", { 0.0f, 1.0f }, 1.0f, fmtPct);
    addF ("distCrunch", "Crunch", { -1.0f, 1.0f }, 0.0f, fmtBi);

    // Comb / feedback resonator
    addB ("combOn", "Comb On", false);
    addF ("combFreq", "Comb Freq", skewed (30.0f, 2000.0f, 250.0f), 220.0f, fmtHz);
    addF ("combFb", "Feedback", { -0.98f, 0.98f }, 0.7f, fmtBi);
    addF ("combDamp", "Damp", { 0.0f, 1.0f }, 0.3f, fmtPct);
    addF ("combLfo", "Comb LFO", { 0.0f, 1.0f }, 0.0f, fmtPct);
    addF ("combMix", "Comb Mix", { 0.0f, 1.0f }, 0.5f, fmtPct);
    addF ("combSpread", "Comb Spread", { 0.0f, 1.0f }, 0.0f, fmtPct);

    // Formant
    addB ("fmtOn", "Formant On", false);
    addF ("fmtVowel", "Vowel", { 0.0f, 4.0f }, 0.0f, fmtVowel);
    addF ("fmtLfo", "Vowel LFO", { 0.0f, 1.0f }, 0.5f, fmtPct);
    addF ("fmtReso", "Formant Reso", { 0.0f, 1.0f }, 0.5f, fmtPct);
    addF ("fmtMix", "Formant Mix", { 0.0f, 1.0f }, 1.0f, fmtPct);
    addF ("fmtShift", "Formant Shift", { -12.0f, 12.0f }, 0.0f, fmtSemi);

    // Wobble filter
    addB ("filtOn", "Filter On", false);
    addC ("filtType", "Filter Type", kFiltNames, 0);
    addF ("filtCutoff", "Cutoff", skewed (20.0f, 20000.0f, 800.0f), 800.0f, fmtHz);
    addF ("filtReso", "Resonance", { 0.0f, 1.0f }, 0.4f, fmtPct);
    addF ("filtLfo", "Filter LFO", { -1.0f, 1.0f }, 0.5f, fmtBi);
    addF ("filtDrive", "Filter Drive", { 0.0f, 24.0f }, 0.0f, fmtDb);
    addF ("filtEnv", "Filter Env", { -1.0f, 1.0f }, 0.0f, fmtBi);

    // Phaser / flanger
    addB ("phsOn", "Phase On", false);
    addC ("phsMode", "Phase Mode", kPhsNames, 0);
    addF ("phsRate", "Phase Rate", skewed (0.02f, 8.0f, 0.5f), 0.25f, fmtRate);
    addF ("phsDepth", "Phase Depth", { 0.0f, 1.0f }, 0.6f, fmtPct);
    addF ("phsFb", "Phase Feedback", { -0.95f, 0.95f }, 0.6f, fmtBi);
    addF ("phsCentre", "Phase Centre", skewed (100.0f, 6000.0f, 800.0f), 800.0f, fmtHz);
    addF ("phsLfo", "Phase LFO", { 0.0f, 1.0f }, 0.0f, fmtPct);
    addF ("phsMix", "Phase Mix", { 0.0f, 1.0f }, 0.7f, fmtPct);
    addF ("phsSpread", "Phase Spread", { 0.0f, 1.0f }, 0.5f, fmtPct);

    // OTT
    addB ("ottOn", "OTT On", false);
    addF ("ottDepth", "OTT Depth", { 0.0f, 1.0f }, 0.6f, fmtPct);
    addF ("ottDown", "Downward", { 0.0f, 1.0f }, 1.0f, fmtPct);
    addF ("ottUp", "Upward", { 0.0f, 1.0f }, 1.0f, fmtPct);
    addF ("ottTime", "OTT Time", skewed (0.1f, 4.0f, 1.0f), 1.0f, fmtX);

    // Gate / gunshot
    addB ("gateOn", "Gate On", false);
    addC ("gatePattern", "Gate Pattern", kPatternNames, 1);
    addC ("gateRate", "Gate Rate", kGateRateNames, 2);
    addF ("gateLen", "Length", { 0.05f, 1.0f }, 0.6f, fmtPct);
    addF ("gateAtt", "Attack", skewed (0.1f, 50.0f, 3.0f), 0.5f, fmtMs);
    addF ("gateRel", "Release", skewed (1.0f, 300.0f, 30.0f), 25.0f, fmtMs);
    addF ("gatePunch", "Punch", { 0.0f, 1.0f }, 0.3f, fmtPct);
    addF ("gateDepth", "Gate Depth", { 0.0f, 1.0f }, 1.0f, fmtPct);
    addF ("gateSwing", "Swing", { 0.0f, 1.0f }, 0.0f, fmtPct);
    addF ("gateVary", "Vary", { 0.0f, 1.0f }, 0.0f, fmtPct);
    addF ("gunLevel", "Gun Layer", { 0.0f, 1.0f }, 0.0f, fmtPct);
    addF ("gunTone", "Gun Tone", skewed (300.0f, 6000.0f, 1500.0f), 1500.0f, fmtHz);
    addF ("gunDecay", "Gun Decay", skewed (10.0f, 250.0f, 60.0f), 60.0f, fmtMs);

    // GunSmith: a three-part gun builder (crack + body + tail)
    addB ("gsOn", "GunSmith On", false);
    addC ("gsTrig", "Gun Trigger", kTrigNames, 0);
    addF ("gsCrack", "Gun Crack", { 0.0f, 1.0f }, 0.7f, fmtPct);
    addF ("gsBody", "Gun Body", { 0.0f, 1.0f }, 0.8f, fmtPct);
    addF ("gsTail", "Gun Tail", { 0.0f, 1.0f }, 0.4f, fmtPct);
    addF ("gsPitch", "Gun Pitch", skewed (40.0f, 400.0f, 120.0f), 110.0f, fmtHz);
    addF ("gsDrop", "Gun Pitch Drop", { 0.0f, 1.0f }, 0.5f, fmtPct);
    addF ("gsMetal", "Gun Metal", { 0.0f, 1.0f }, 0.3f, fmtPct);

    // Macros: each one moves several controls at once (great for automation and performance)
    addF ("mcFilth", "Macro Filth", { 0.0f, 1.0f }, 0.0f, fmtPct);
    addF ("mcWub", "Macro Wub", { 0.0f, 1.0f }, 0.0f, fmtPct);
    addF ("mcSpread", "Macro Spread", { 0.0f, 1.0f }, 0.0f, fmtPct);
    addF ("mcSpace", "Macro Space", { 0.0f, 1.0f }, 0.0f, fmtPct);
    addF ("mcCrush", "Macro Crush", { 0.0f, 1.0f }, 0.0f, fmtPct);
    addF ("mcChaos", "Macro Chaos", { 0.0f, 1.0f }, 0.0f, fmtPct);

    // Chorus / ensemble
    addB ("chOn", "Chorus On", false);
    addC ("chVoices", "Chorus Voices", kChorusVoices, 1);
    addF ("chDetune", "Chorus Detune", { 0.0f, 1.0f }, 0.4f, fmtPct);
    addF ("chRate", "Chorus Rate", skewed (0.05f, 6.0f, 0.6f), 0.5f, fmtRate);
    addF ("chSpread", "Chorus Spread", { 0.0f, 1.0f }, 0.8f, fmtPct);
    addF ("chMix", "Chorus Mix", { 0.0f, 1.0f }, 0.5f, fmtPct);

    // Modulation matrix: 8 slots, each routes one source to one destination
    for (int i = 0; i < rip::kModSlots; ++i)
    {
        const String n (i + 1);
        ps.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "m" + n + "Src", 1 }, "Mod " + n + " Source", rip::modSourceNames(), 0));
        ps.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "m" + n + "Dst", 1 }, "Mod " + n + " Destination", rip::modDestChoices(), 0));
        ps.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "m" + n + "Amt", 1 }, "Mod " + n + " Amount",
            NormalisableRange<float> (-1.0f, 1.0f), 0.0f, AudioParameterFloatAttributes().withStringFromValueFunction (fmtBi)));
    }
    // Modulators: step sequencer, envelope follower, random
    for (int i = 0; i < rip::kSeqSteps; ++i)
        ps.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "seq" + String (i + 1), 1 }, "Step " + String (i + 1),
            NormalisableRange<float> (0.0f, 1.0f), rip::kSeqDefault[(size_t) i], AudioParameterFloatAttributes().withStringFromValueFunction (fmtPct)));
    addC ("seqRate", "Step Rate", kRateNames, 6);
    addF ("seqLen", "Step Length", { 1.0f, 16.0f, 1.0f }, 16.0f, fmtSteps);
    addF ("seqGlide", "Step Glide", { 0.0f, 1.0f }, 0.1f, fmtPct);
    addF ("envAtt", "Env Attack", skewed (0.5f, 200.0f, 10.0f), 5.0f, fmtMs);
    addF ("envRel", "Env Release", skewed (10.0f, 1000.0f, 120.0f), 120.0f, fmtMs);
    addF ("envGain", "Env Gain", { -12.0f, 24.0f }, 6.0f, fmtDb);
    addC ("rndRate", "Random Rate", kRateNames, 6);
    addF ("rndSmooth", "Random Smooth", { 0.0f, 1.0f }, 0.2f, fmtPct);

    // Disperse + second comb + space (the riddim toolkit)
    addB ("dspOn", "Disperse On", false);
    addF ("dspAmount", "Disperse Amount", { 0.0f, 32.0f, 1.0f }, 12.0f, fmtStages);
    addF ("dspFreq", "Disperse Freq", skewed (40.0f, 4000.0f, 400.0f), 335.0f, fmtHz);
    addF ("dspPinch", "Disperse Pinch", skewed (0.2f, 8.0f, 1.0f), 0.5f, fmtX);
    addF ("dspLfo", "Disperse LFO", { -1.0f, 1.0f }, 0.0f, fmtBi);
    addF ("comb2Freq", "Comb 2 Freq", skewed (30.0f, 2000.0f, 250.0f), 330.0f, fmtHz);
    addF ("comb2Mix", "Comb 2 Mix", { 0.0f, 1.0f }, 0.0f, fmtPct);

    addB ("spOn", "Space On", false);
    addC ("spMode", "Space Mode", kSpaceModes, 1);
    addC ("spTime", "Delay Time", kSpaceTimes, 2);
    addF ("spMix", "Space Mix", { 0.0f, 1.0f }, 0.25f, fmtPct);
    addF ("spSize", "Space Size", { 0.0f, 1.0f }, 0.5f, fmtPct);
    addF ("spLow", "Space Low Cut", skewed (20.0f, 2000.0f, 300.0f), 250.0f, fmtHz);
    addF ("spHigh", "Space High Cut", skewed (1000.0f, 20000.0f, 6000.0f), 8000.0f, fmtHz);

    // GunSmith layers
    addB ("gsTOn", "Gun Transient On", true);
    addB ("gsBOn", "Gun Body On", true);
    addB ("gsNOn", "Gun Noise On", true);
    addB ("gsHOn", "Gun High On", true);
    addF ("gsCrackDec", "Gun Transient Decay", skewed (2.0f, 80.0f, 15.0f), 12.0f, fmtMs);
    addF ("gsTailTone", "Gun Noise Tone", skewed (100.0f, 4000.0f, 700.0f), 500.0f, fmtHz);
    addF ("gsTailDec", "Gun Noise Decay", skewed (20.0f, 600.0f, 150.0f), 180.0f, fmtMs);
    addF ("gsTailRing", "Gun Noise Ring", { 0.0f, 1.0f }, 0.3f, fmtPct);
    addF ("gsHigh", "Gun High", { 0.0f, 1.0f }, 0.0f, fmtPct);
    addF ("gsHighTune", "Gun High Tune", skewed (500.0f, 8000.0f, 2500.0f), 2500.0f, fmtHz);
    addF ("gsHighSweep", "Gun High Sweep", { 0.0f, 1.0f }, 0.5f, fmtPct);
    addF ("gsHighDec", "Gun High Decay", skewed (10.0f, 300.0f, 70.0f), 60.0f, fmtMs);

    // Drums
    addB ("drOn", "Drums On", false);
    addF ("drClip", "Drum Clip", { 0.0f, 1.0f }, 0.2f, fmtPct);
    addF ("drKnee", "Drum Clip Knee", { 0.0f, 1.0f }, 0.5f, fmtPct);
    addF ("drLevel", "Drum Level", { 0.0f, 1.0f }, 0.7f, fmtPct);
    {
        static const char* tag[] { "K", "S", "H", "X", "T", "B" };
        static const char* nm[] { "Kick", "Snare", "Hats", "Clap", "Perc", "808" };
        static const float defDecay[] { 0.45f, 0.4f, 0.2f, 0.35f, 0.4f, 0.5f }, defPitch[] { 0.3f, 0.4f, 0.5f, 0.45f, 0.4f, 0.35f };
        static const int defPat[] { 0, 0, 0, 0, 0, 0 };
        for (int d = 0; d < rip::kNumDrums; ++d)
        {
            const String t (tag[d]), n (nm[d]);
            ps.push_back (std::make_unique<AudioParameterBool> (ParameterID { "dr" + t + "On", 1 }, n + " On", d < 3));
            ps.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "dr" + t + "Pat", 1 }, n + " Pattern", kDrumPats, defPat[d]));
            auto f = [&] (const char* suffix, const char* label, float def)
            {
                ps.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "dr" + t + suffix, 1 }, n + " " + label,
                    NormalisableRange<float> (0.0f, 1.0f), def, AudioParameterFloatAttributes().withStringFromValueFunction (fmtPct)));
            };
            f ("Punch", "Punch", 0.5f); f ("Decay", "Decay", defDecay[d]); f ("Pitch", "Pitch", defPitch[d]);
            f ("Tone", "Tone", 0.4f); f ("Vol", "Level", 0.8f);
        }
    }

    // Pitch bend
    addB ("pbOn", "Pitch On", false);
    addC ("pbMode", "Pitch Mode", kBendModes, 1);
    addC ("pbRate", "Pitch Rate", kRateNames, 2);
    addF ("pbBend", "Bend", { -24.0f, 24.0f }, -12.0f, fmtSemi);
    addF ("pbTime", "Bend Time", { 0.05f, 1.0f }, 0.5f, fmtPct);
    addF ("pbCurve", "Bend Curve", skewed (0.3f, 4.0f, 1.0f), 1.0f, fmtX);
    addF ("pbMix", "Pitch Mix", { 0.0f, 1.0f }, 1.0f, fmtPct);

    // Freaky: wavetable-harmonics filter shape
    addB ("fkOn", "Freaky On", false);
    addC ("fkShape", "Freaky Shape", kFreakShapes, 1);
    addF ("fkDepth", "Freaky Depth", { 0.0f, 1.0f }, 0.8f, fmtPct);
    addF ("fkShift", "Freaky Shift", { -1.0f, 5.0f }, 1.0f, fmtOct);
    addF ("fkLfo", "Freaky LFO", { -1.0f, 1.0f }, 0.0f, fmtBi);
    addF ("fkNoise", "Freaky Noise Rate", { 0.0f, 1.0f }, 0.3f, fmtPct);

    // Smear: spectral resynthesis (attack / decay / blur / core / freeze)
    addB ("dnOn", "Smear On", false);
    addF ("dnSmear", "Smear", { 0.0f, 1.0f }, 0.4f, fmtPct);
    addF ("dnAttack", "Smear Attack", { 0.0f, 1.0f }, 0.0f, fmtPct);
    addF ("dnBlur", "Phase Blur", { 0.0f, 1.0f }, 0.2f, fmtPct);
    addF ("dnCore", "Core", skewed (0.5f, 2.0f, 1.0f), 1.0f, fmtX);
    addB ("dnFreeze", "Freeze", false);

    // Suppress: spectral resonance suppression + sidechain ducking
    addB ("flOn", "Suppress On", false);
    addF ("flDepth", "Suppress Depth", { 0.0f, 1.0f }, 0.5f, fmtPct);
    addF ("flSharp", "Suppress Sharpness", { 0.0f, 1.0f }, 0.5f, fmtPct);
    addF ("flSpeed", "Suppress Speed", { 0.0f, 1.0f }, 0.6f, fmtPct);
    addF ("flSide", "Sidechain Duck", { 0.0f, 1.0f }, 0.0f, fmtPct);

    // Tape
    addB ("tpOn", "Tape On", false);
    addF ("tpWarble", "Warble", { 0.0f, 1.0f }, 0.3f, fmtPct);
    addF ("tpFlutter", "Flutter", { 0.0f, 1.0f }, 0.2f, fmtPct);
    addF ("tpHiss", "Hiss", { 0.0f, 1.0f }, 0.1f, fmtPct);
    addF ("tpDrive", "Tape Drive", { 0.0f, 1.0f }, 0.3f, fmtPct);
    addF ("tpAge", "Age", { 0.0f, 1.0f }, 0.3f, fmtPct);

    // Riser: build-up tools driven by one Rise control (or an automatic bar-synced ramp)
    addB ("riseOn", "Riser On", false);
    addF ("riseAmt", "Rise", { 0.0f, 1.0f }, 0.0f, fmtPct);
    addC ("riseAuto", "Riser Mode", kRiseNames, 0);
    addF ("riseNoise", "Riser Noise", { 0.0f, 1.0f }, 0.6f, fmtPct);
    addF ("riseTone", "Riser Tone", { 0.0f, 1.0f }, 0.3f, fmtPct);
    addF ("riseFilter", "Riser Filter", { 0.0f, 1.0f }, 0.6f, fmtPct);
    addF ("riseStutter", "Riser Stutter", { 0.0f, 1.0f }, 0.0f, fmtPct);
    addF ("risePitch", "Riser Pitch", { 0.0f, 24.0f }, 0.0f, fmtSemi);
    addF ("riseWash", "Riser Wash", { 0.0f, 1.0f }, 0.0f, fmtPct);
    addF ("riseWidth", "Riser Width", { 0.0f, 1.0f }, 0.0f, fmtPct);
    addF ("riseImpact", "Drop Impact", { 0.0f, 1.0f }, 0.0f, fmtPct);
    addF ("riseCurve", "Riser Curve", skewed (0.3f, 3.0f, 1.0f), 1.5f, fmtX);

    // Drop Tools: bass / drop finishing
    addB ("dtOn", "Drop Tools On", false);
    addF ("dtSlam", "Slam", { 0.0f, 18.0f }, 0.0f, fmtDb);
    addF ("dtSub", "Sub Reinforce", { 0.0f, 1.0f }, 0.0f, fmtPct);
    addF ("dtBody", "Body", { -9.0f, 9.0f }, 0.0f, fmtDb);
    addF ("dtGrowl", "Growl", { -9.0f, 9.0f }, 0.0f, fmtDb);
    addF ("dtFizz", "Fizz", { -9.0f, 9.0f }, 0.0f, fmtDb);
    addF ("dtDuck", "Duck", { 0.0f, 1.0f }, 0.0f, fmtPct);
    addF ("dtOct", "Sub Octave", { 0.0f, 1.0f }, 0.0f, fmtPct);
    addF ("dtWeight", "Weight", { 0.0f, 1.0f }, 0.0f, fmtPct);
    addF ("dtThump", "Thump", { 0.0f, 1.0f }, 0.0f, fmtPct);
    addF ("dtFocus", "Low Focus", skewed (40.0f, 250.0f, 110.0f), 110.0f, fmtHz);

    // FX RACK
    addB ("crOn", "Crush On", false);
    addF ("crRate", "Crush Rate", skewed (400.0f, 44100.0f, 6000.0f), 11025.0f, fmtHz);
    addF ("crBits", "Crush Bits", { 2.0f, 16.0f }, 10.0f, fmtBits);
    addF ("crJitter", "Crush Jitter", { 0.0f, 1.0f }, 0.0f, fmtPct);
    addF ("crMix", "Crush Mix", { 0.0f, 1.0f }, 1.0f, fmtPct);
    addB ("rmOn", "Ring On", false);
    addF ("rmFreq", "Ring Freq", skewed (5.0f, 5000.0f, 300.0f), 180.0f, fmtHz);
    addF ("rmShape", "Ring Shape", { 0.0f, 1.0f }, 0.0f, fmtPct);
    addF ("rmDrift", "Ring Drift", { 0.0f, 1.0f }, 0.0f, fmtPct);
    addF ("rmMix", "Ring Mix", { 0.0f, 1.0f }, 0.5f, fmtPct);
    addB ("fsOn", "Shift On", false);
    addF ("fsShift", "Freq Shift", NormalisableRange<float> (-1500.0f, 1500.0f, 0.0f, 0.35f, true), 0.0f, fmtHzBi);
    addF ("fsFb", "Shift Feedback", { 0.0f, 0.9f }, 0.0f, fmtPct);
    addF ("fsSpread", "Shift Spread", { 0.0f, 1.0f }, 0.0f, fmtPct);
    addF ("fsMix", "Shift Mix", { 0.0f, 1.0f }, 0.5f, fmtPct);
    addB ("trOn", "Transient On", false);
    addF ("trAttack", "Attack", { -1.0f, 1.0f }, 0.0f, fmtBi);
    addF ("trSustain", "Sustain", { -1.0f, 1.0f }, 0.0f, fmtBi);
    addF ("trOutput", "Transient Out", { -12.0f, 12.0f }, 0.0f, fmtDb);
    addB ("glOn", "Glitch On", false);
    addC ("glGrid", "Glitch Grid", StringArray { "Every 1/4", "Every 1/8", "Every 1/16" }, 1);
    addC ("glRate", "Glitch Slice", StringArray { "1/8", "1/16", "1/32", "1/64", "1/128" }, 2);
    addF ("glChance", "Glitch Chance", { 0.0f, 1.0f }, 0.35f, fmtPct);
    addF ("glReverse", "Glitch Reverse", { 0.0f, 1.0f }, 0.0f, fmtPct);
    addF ("glPitch", "Glitch Pitch", { -24.0f, 12.0f }, 0.0f, fmtSemi);
    addF ("glMix", "Glitch Mix", { 0.0f, 1.0f }, 1.0f, fmtPct);
    addB ("tsOn", "Tape Stop On", false);
    addC ("tsMode", "Tape Stop Trigger", StringArray { "STOP button", "End of 1 bar", "End of 2 bars", "End of 4 bars" }, 0);
    addB ("tsStop", "Tape Stop", false);
    addF ("tsTime", "Stop Time", skewed (50.0f, 4000.0f, 600.0f), 600.0f, fmtMs);
    addF ("tsCurve", "Stop Curve", { -1.0f, 1.0f }, 0.0f, fmtBi);

    // LOOP page
    addB ("lpOn", "Looper On", false);
    addB ("lpHold", "Loop", false);
    addC ("lpLen", "Loop Length", StringArray { "1/16", "1/8", "1 beat", "2 beats", "1 bar", "2 bars" }, 2);
    addC ("lpTrig", "Loop Trigger", StringArray { "LOOP button", "Bar 2 of 2", "Bar 4 of 4", "Beat 4 of 4" }, 0);
    addC ("lpSpeed", "Loop Speed", StringArray { "Forward", "Reverse", "Half speed", "Double", "Half reverse" }, 0);
    addF ("lpFade", "Loop Fade", { 0.0f, 1.0f }, 0.0f, fmtPct);
    addF ("lpMix", "Loop Mix", { 0.0f, 1.0f }, 1.0f, fmtPct);
    addB ("scOn", "Scatter On", false);
    addB ("scFreeze", "Scatter Freeze", false);
    addF ("scSize", "Grain Size", skewed (10.0f, 400.0f, 80.0f), 80.0f, fmtMs);
    addF ("scDensity", "Grain Density", skewed (2.0f, 80.0f, 16.0f), 16.0f, fmtRate);
    addF ("scPitch", "Grain Pitch", { -24.0f, 24.0f }, 0.0f, fmtSemi);
    addF ("scSpread", "Pitch Spread", { 0.0f, 12.0f }, 0.0f, fmtSemi);
    addF ("scSpray", "Spray", skewed (0.0f, 1000.0f, 120.0f), 60.0f, fmtMs);
    addF ("scReverse", "Grain Reverse", { 0.0f, 1.0f }, 0.0f, fmtPct);
    addF ("scMix", "Scatter Mix", { 0.0f, 1.0f }, 0.5f, fmtPct);
    addB ("apOn", "Auto-Pan On", false);
    addC ("apMode", "Auto-Pan Mode", StringArray { "Pan", "Tremolo" }, 0);
    addC ("apRate", "Auto-Pan Rate", kRateNames, 2);
    addC ("apShape", "Auto-Pan Shape", kShapeNames, 0);
    addF ("apDepth", "Auto-Pan Depth", { 0.0f, 1.0f }, 0.7f, fmtPct);
    addF ("apHaas", "Haas Width", { 0.0f, 25.0f }, 0.0f, fmtMs);

    // LFO 3 and Drunk (extra mod sources)
    addC ("lfo3Rate", "LFO 3 Rate", StringArray { "4 bars", "2 bars", "1 bar", "1/2", "1/4", "1/8", "1/16", "1/16T" }, 2);
    addC ("lfo3Shape", "LFO 3 Shape", kShapeNames, 0);
    addF ("drkRate", "Drunk Rate", skewed (0.1f, 20.0f, 2.0f), 2.0f, fmtRate);
    addF ("drkStep", "Drunk Step", { 0.0f, 1.0f }, 0.3f, fmtPct);

    // Draw: 12 drawable envelopes (curves live in the state tree, timing here)
    for (int i = 1; i <= rip::kNumDrawEnvs; ++i)
    {
        const String n (i);
        ps.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "dw" + n + "Trig", 1 }, "Draw " + n + " Trigger", rip::drawTrigNames(), 0));
        ps.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "dw" + n + "Len", 1 }, "Draw " + n + " Length", rip::drawLenNames(), 4));
        ps.push_back (std::make_unique<AudioParameterBool> (ParameterID { "dw" + n + "Loop", 1 }, "Draw " + n + " Loop", false));
        ps.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "dw" + n + "Smooth", 1 }, "Draw " + n + " Smooth",
            NormalisableRange<float> { 0.0f, 1.0f }, 0.1f, AudioParameterFloatAttributes().withStringFromValueFunction (fmtPct)));
    }
    addF ("dwHitSens", "Draw Hit Sensitivity", { 0.0f, 1.0f }, 0.5f, fmtPct);

    // LFO 2: a second, independent modulator
    addC ("lfo2Rate", "LFO 2 Rate", kRateNames, 2);
    addC ("lfo2Shape", "LFO 2 Shape", kShapeNames, 0);
    addF ("m2Drive", "LFO 2 > Drive", { -1.0f, 1.0f }, 0.0f, fmtBi);
    addF ("m2Cutoff", "LFO 2 > Cutoff", { -1.0f, 1.0f }, 0.0f, fmtBi);
    addF ("m2Comb", "LFO 2 > Comb", { -1.0f, 1.0f }, 0.0f, fmtBi);
    addF ("m2Vowel", "LFO 2 > Vowel", { -1.0f, 1.0f }, 0.0f, fmtBi);
    addF ("m2Vol", "LFO 2 > Volume", { 0.0f, 1.0f }, 0.0f, fmtPct);

    // DROP STUDIO (Page 8)
    addB ("dsOn", "Drop Studio On", false);
    addB ("dsSolo", "Drop Studio Solo", false);
    addC ("dsTrig", "Studio Trigger", kDsTrigNames, 1);
    addC ("dsBars", "Studio Length", kDsBarNames, 3);
    addC ("dsKey", "Studio Key", kDsKeyNames, 5);
    addC ("dsGap", "Pre-Drop Gap", kDsGapNames, 2);
    addC ("dsGapMode", "Gap FX Mode", kDsGapModes, 2);
    addC ("dsCurveShape", "Curve Shape", kDsCurveShapes, 0);
    addF ("dsLevel", "Studio Level", { 0.0f, 1.0f }, 0.75f, fmtPct);
    addF ("dsTension", "Curve Tension", { -1.0f, 1.0f }, 0.25f, fmtBi);
    addF ("dsIntensity", "Studio Rise", { 0.0f, 1.0f }, 0.0f, fmtPct);

    addB ("dsToneOn", "Tone Synth On", true);
    addC ("dsToneMode", "Tone Mode", kDsToneModes, 0);
    addF ("dsToneLvl", "Tone Level", { 0.0f, 1.0f }, 0.55f, fmtPct);
    addF ("dsToneRange", "Tone Climb", { 0.0f, 48.0f }, 24.0f, fmtSemi);
    addF ("dsToneChar", "Tone Character", { 0.0f, 1.0f }, 0.45f, fmtPct);
    addF ("dsTonePulse", "Tone Pulse", { 0.0f, 1.0f }, 0.25f, fmtPct);
    addF ("dsToneTone", "Tone Filter", skewed (400.0f, 18000.0f, 3500.0f), 6000.0f, fmtHz);
    addF ("dsToneStart", "Tone Start Oct", { -2.0f, 2.0f, 1.0f }, 0.0f, fmtOctOff);

    addB ("dsNoiseOn", "Noise & Air On", true);
    addC ("dsNoiseMode", "Noise Mode", kDsNoiseModes, 0);
    addF ("dsNoiseLvl", "Noise Level", { 0.0f, 1.0f }, 0.60f, fmtPct);
    addF ("dsNoiseFreq", "Noise Sweep", { 0.0f, 1.0f }, 0.75f, fmtPct);
    addF ("dsNoiseReso", "Noise Reso", { 0.0f, 1.0f }, 0.35f, fmtPct);
    addF ("dsNoiseMotion", "Noise Motion", { 0.0f, 1.0f }, 0.50f, fmtPct);
    addF ("dsNoiseSuck", "Pre-Drop Suck", { 0.0f, 1.0f }, 0.65f, fmtPct);
    addF ("dsNoiseColor", "Noise Colour", { -1.0f, 1.0f }, 0.15f, fmtBi);

    addB ("dsRollOn", "Build Roll On", true);
    addC ("dsRollMode", "Roll Mode", kDsRollModes, 0);
    addF ("dsRollLvl", "Roll Level", { 0.0f, 1.0f }, 0.65f, fmtPct);
    addF ("dsRollAccel", "Roll Accel", { 0.0f, 1.0f }, 0.65f, fmtPct);
    addF ("dsRollPitch", "Roll Climb", { 0.0f, 24.0f }, 10.0f, fmtSemi);
    addF ("dsRollTight", "Roll Tight", { 0.0f, 1.0f }, 0.55f, fmtPct);
    addF ("dsRollTone", "Roll Tone", { 0.0f, 1.0f }, 0.50f, fmtPct);
    addF ("dsRollVel", "Roll Vel Ramp", { 0.0f, 1.0f }, 0.70f, fmtPct);

    addB ("dsFxOn", "Track FX On", true);
    addC ("dsFxTail", "Wash Tail", kDsFxTails, 0);
    addF ("dsFxHp", "HP Sweep", { 0.0f, 1.0f }, 0.65f, fmtPct);
    addF ("dsFxWash", "Washout", { 0.0f, 1.0f }, 0.45f, fmtPct);
    addF ("dsFxStutter", "Track Stutter", { 0.0f, 1.0f }, 0.0f, fmtPct);
    addF ("dsFxPitch", "Track Pitch", { 0.0f, 24.0f }, 0.0f, fmtSemi);
    addF ("dsFxWidth", "Width Morph", { 0.0f, 1.0f }, 0.35f, fmtPct);
    addF ("dsFxDip", "Drop Lift", { 0.0f, 9.0f }, 2.5f, fmtDb);

    addB ("dsImpOn", "Drop Impact On", true);
    addC ("dsImpMode", "Impact Mode", kDsImpModes, 0);
    addF ("dsImpLvl", "Impact Level", { 0.0f, 1.0f }, 0.80f, fmtPct);
    addF ("dsImpSub", "Sub Boom", { 0.0f, 1.0f }, 0.80f, fmtPct);
    addF ("dsImpDive", "Sub Dive", { 0.0f, 1.0f }, 0.55f, fmtPct);
    addF ("dsImpDecay", "Impact Decay", skewed (0.2f, 4.0f, 1.2f), 1.4f, fmtSec);
    addF ("dsImpDown", "Downlifter", { 0.0f, 1.0f }, 0.65f, fmtPct);
    addF ("dsImpPunch", "Impact Punch", { 0.0f, 1.0f }, 0.60f, fmtPct);

    // ---- Bass Synth workstation (Page 9: SYNTH)
   #if JucePlugin_IsSynth
    constexpr bool kSynDefaultOn = true;
   #else
    constexpr bool kSynDefaultOn = false;
   #endif
    addB ("synOn", "Synth On", kSynDefaultOn);
    addC ("synPlayMode", "Play Mode", { "Poly (8v)", "Mono", "Legato" }, 0);
    addF ("synGlide", "Glide", skewed (0.0f, 600.0f, 60.0f), 20.0f, fmtMs);
    addF ("synPbRange", "PB Range", { 2.0f, 24.0f, 1.0f }, 12.0f, fmtSemiOff);
    addF ("synLevel", "Synth Level", { 0.0f, 1.0f }, 0.78f, fmtPct);
    addF ("synInBlend", "Audio-In Blend", { 0.0f, 1.0f }, 0.0f, fmtPct);
    addC ("synStyle", "Synth Forge Style", { "Riddim", "Tearout", "Neuro", "Reese", "Chord", "Pluck" }, 0);

    const auto wtNames = rip::WavetableBank::tableNames();
    const auto wpNames = rip::WavetableBank::warpNames();
    addB ("synAOn", "OSC A On", true);
    addC ("synAWave", "OSC A Wave", wtNames, 1);
    addF ("synAPos", "OSC A Pos", { 0.0f, 1.0f }, 0.25f, fmtPct);
    addC ("synAWarpMode", "OSC A Warp Mode", wpNames, 0);
    addF ("synAWarp", "OSC A Warp", { 0.0f, 1.0f }, 0.20f, fmtPct);
    addF ("synAOct", "OSC A Oct", { -3.0f, 3.0f, 1.0f }, -1.0f, fmtOctOff);
    addF ("synASemi", "OSC A Semi", { -12.0f, 12.0f, 1.0f }, 0.0f, fmtSemiOff);
    addF ("synAUni", "OSC A Unison", { 1.0f, 7.0f, 1.0f }, 2.0f, fmtVoices);
    addF ("synADet", "OSC A Detune", { 0.0f, 1.0f }, 0.22f, fmtPct);
    addF ("synASpread", "OSC A Spread", { 0.0f, 1.0f }, 0.65f, fmtPct);
    addF ("synALvl", "OSC A Level", { 0.0f, 1.0f }, 0.80f, fmtPct);

    addB ("synBOn", "OSC B On", true);
    addC ("synBWave", "OSC B Wave", wtNames, 5);
    addF ("synBPos", "OSC B Pos", { 0.0f, 1.0f }, 0.35f, fmtPct);
    addC ("synBWarpMode", "OSC B Warp Mode", wpNames, 0);
    addF ("synBWarp", "OSC B Warp", { 0.0f, 1.0f }, 0.15f, fmtPct);
    addF ("synBOct", "OSC B Oct", { -3.0f, 3.0f, 1.0f }, 0.0f, fmtOctOff);
    addF ("synBSemi", "OSC B Semi", { -12.0f, 12.0f, 1.0f }, 0.0f, fmtSemiOff);
    addF ("synBUni", "OSC B Unison", { 1.0f, 7.0f, 1.0f }, 1.0f, fmtVoices);
    addF ("synBDet", "OSC B Detune", { 0.0f, 1.0f }, 0.20f, fmtPct);
    addF ("synBSpread", "OSC B Spread", { 0.0f, 1.0f }, 0.60f, fmtPct);
    addF ("synBLvl", "OSC B Level", { 0.0f, 1.0f }, 0.55f, fmtPct);

    addB ("synSubOn", "Sub Osc On", true);
    addC ("synSubShape", "Sub Shape", { "Sine", "Triangle", "Saw", "Heavy Sub" }, 0);
    addF ("synSubOct", "Sub Octave", { -2.0f, 0.0f, 1.0f }, -1.0f, fmtOctOff);
    addF ("synSubLvl", "Sub Level", { 0.0f, 1.0f }, 0.70f, fmtPct);
    addB ("synSubDirect", "Sub Direct Out", true);

    addB ("synNzOn", "Noise On", false);
    addC ("synNzType", "Noise Type", { "White", "Pink", "Metal Grit", "Air/Vinyl", "Pitch Buzz", "Audio In", "User WAV" }, 0);
    addF ("synNzTone", "Noise Tone", { 0.0f, 1.0f }, 0.55f, fmtPct);
    addF ("synNzLvl", "Noise Level", { 0.0f, 1.0f }, 0.22f, fmtPct);
    addB ("synAudioToFilt", "Audio-In To Filters", false);

    const auto vfModes = rip::VoiceFilter::modeNames();
    addB ("synFiltOn", "Dual Filters On", true);
    addC ("synFiltRoute", "Filter Routing", { "Serial A>B", "Parallel A+B" }, 0);
    addC ("synFAMode", "Filter A Mode", vfModes, 1);
    addF ("synFACut", "Filter A Cutoff", skewed (20.0f, 18000.0f, 1200.0f), 2400.0f, fmtHz);
    addF ("synFAReso", "Filter A Reso", { 0.0f, 0.95f }, 0.25f, fmtPct);
    addF ("synFADrive", "Filter A Drive", { 0.0f, 1.0f }, 0.20f, fmtPct);
    addF ("synFAKey", "Filter Keytrack", { 0.0f, 1.0f }, 0.30f, fmtPct);
    addF ("synFAEnv", "Filter A Env 2", { -1.0f, 1.0f }, 0.45f, fmtBi);
    addC ("synFBMode", "Filter B Mode", vfModes, 7);
    addF ("synFBCut", "Filter B Cutoff", skewed (20.0f, 18000.0f, 1200.0f), 1800.0f, fmtHz);
    addF ("synFBReso", "Filter B Reso", { 0.0f, 0.95f }, 0.20f, fmtPct);
    addF ("synFBDrive", "Filter B Drive", { 0.0f, 1.0f }, 0.15f, fmtPct);
    addF ("synFBEnv", "Filter B Env 2", { -1.0f, 1.0f }, 0.25f, fmtBi);
    addF ("synFBMix", "Filter B Mix", { 0.0f, 1.0f }, 0.0f, fmtPct);

    addF ("synE1A", "Env 1 Attack", skewed (0.001f, 3.0f, 0.25f), 0.006f, fmtSec);
    addF ("synE1D", "Env 1 Decay", skewed (0.01f, 4.0f, 0.45f), 0.45f, fmtSec);
    addF ("synE1S", "Env 1 Sustain", { 0.0f, 1.0f }, 0.80f, fmtPct);
    addF ("synE1R", "Env 1 Release", skewed (0.005f, 4.0f, 0.40f), 0.16f, fmtSec);
    addF ("synE1C", "Env 1 Curve", { -1.0f, 1.0f }, 0.0f, fmtBi);

    addF ("synE2A", "Env 2 Attack", skewed (0.001f, 3.0f, 0.25f), 0.012f, fmtSec);
    addF ("synE2D", "Env 2 Decay", skewed (0.01f, 4.0f, 0.45f), 0.40f, fmtSec);
    addF ("synE2S", "Env 2 Sustain", { 0.0f, 1.0f }, 0.35f, fmtPct);
    addF ("synE2R", "Env 2 Release", skewed (0.005f, 4.0f, 0.40f), 0.20f, fmtSec);
    addF ("synE2C", "Env 2 Curve", { -1.0f, 1.0f }, 0.0f, fmtBi);

    addF ("synE3A", "Env 3 Attack", skewed (0.0005f, 1.0f, 0.10f), 0.002f, fmtSec);
    addF ("synE3D", "Env 3 Decay", skewed (0.005f, 2.0f, 0.25f), 0.12f, fmtSec);
    addF ("synE3S", "Env 3 Sustain", { 0.0f, 1.0f }, 0.0f, fmtPct);
    addF ("synE3R", "Env 3 Release", skewed (0.005f, 2.0f, 0.25f), 0.08f, fmtSec);
    addF ("synE3Amt", "Env 3 Pitch Amt", { -24.0f, 36.0f }, 0.0f, fmtSemi);

    // ---- Colour Bass / Harmonic Resonator (Page 10: COLOUR)
    addB ("cbOn", "Colour On", false);
    addC ("cbRoute", "Colour Routing", rip::colourRouteNames(), 0);
    addC ("cbHarmMode", "Harmony Mode", rip::colourHarmModeNames(), 0);
    addB ("cbMidiHold", "MIDI Chord Hold", true);
    addC ("cbKey", "Colour Key", rip::colourKeyNames(), 5);
    addC ("cbChord", "Colour Chord", rip::colourChordNames(), 0);
    addC ("cbProgPreset", "Progression", rip::colourProgNames(), 1);
    addC ("cbProgBars", "Step Length", rip::colourProgBarNames(), 1);
    addC ("cbStyle", "Colour Forge Style", rip::colourStyleNames(), 0);
    addF ("cbMix", "Colour Mix", { 0.0f, 1.0f }, 0.72f, fmtPct);
    addF ("cbBlend", "Spec / Modal", { 0.0f, 1.0f }, 0.35f, fmtPct);
    addF ("cbSubHz", "Sub-Safe Hz", skewed (20.0f, 400.0f, 110.0f), 110.0f, fmtHz);
    addF ("cbCustomMask", "Custom Key Mask", { 0.0f, 4095.0f, 1.0f }, 425.0f, fmtSteps);
    {
        const int defRoots[4] { 5, 1, 8, 3 };
        const int defQuals[4] { 0, 1, 1, 4 };
        for (int i = 0; i < 4; ++i)
        {
            const String pfx = "cbP" + String (i + 1);
            ps.push_back (std::make_unique<AudioParameterChoice> (ParameterID { pfx + "Root", 1 }, "Step " + String (i + 1) + " Root", rip::colourKeyNames(), defRoots[i]));
            ps.push_back (std::make_unique<AudioParameterChoice> (ParameterID { pfx + "Qual", 1 }, "Step " + String (i + 1) + " Chord", rip::colourChordNames(), defQuals[i]));
        }
    }
    addF ("cbSpecSnap", "Spectral Snap", { 0.0f, 1.0f }, 0.78f, fmtPct);
    addF ("cbSpecTilt", "Spectral Tilt", { -1.0f, 1.0f }, 0.20f, fmtBi);
    addF ("cbSpecDecay", "Spectral Decay", { 0.0f, 1.0f }, 0.38f, fmtPct);
    addF ("cbSpecShimmer", "Spectral Shimmer", { 0.0f, 1.0f }, 0.25f, fmtPct);
    addF ("cbSpecPreserve", "Envelope Preserve", { 0.0f, 1.0f }, 0.65f, fmtPct);
    addC ("cbModalMode", "Modal Mode", rip::colourModalModeNames(), 0);
    addF ("cbModalReso", "Modal Reso", { 0.0f, 1.0f }, 0.62f, fmtPct);
    addF ("cbModalInharm", "Modal Inharm", { 0.0f, 1.0f }, 0.12f, fmtPct);
    addF ("cbModalDamp", "Modal Damp", { 0.0f, 1.0f }, 0.30f, fmtPct);
    addF ("cbModalExcite", "Modal Excite", { 0.0f, 1.0f }, 0.65f, fmtPct);
    addF ("cbOctave", "Voicing Octave", { -2.0f, 2.0f, 1.0f }, 0.0f, fmtOctOff);
    addF ("cbSpan", "Voicing Span", { 1.0f, 4.0f, 1.0f }, 2.0f, fmtOctOff);
    addF ("cbStereo", "Colour Stereo", { 0.0f, 1.0f }, 0.65f, fmtPct);
    addF ("cbGlide", "Chord Glide", skewed (0.0f, 250.0f, 25.0f), 25.0f, fmtMs);
    addF ("cbDensity", "Voicing Density", { 0.0f, 1.0f }, 0.75f, fmtPct);
    addC ("cbPrismMode", "Prism Motion", rip::colourPrismModeNames(), 0);
    addC ("cbPrismRate", "Prism Rate", kRateNames, 4);
    addF ("cbPrismDepth", "Prism Depth", { 0.0f, 1.0f }, 0.55f, fmtPct);
    addF ("cbPrismGate", "Prism Gate", { 0.05f, 1.0f }, 0.65f, fmtPct);
    addF ("cbPrismPhase", "Prism Phase", { 0.0f, 1.0f }, 0.0f, fmtDeg);
    addF ("cbShGlue", "Shaper Glue", { 0.0f, 1.0f }, 0.35f, fmtPct);
    addF ("cbShWash", "Shimmer Wash", { 0.0f, 1.0f }, 0.25f, fmtPct);
    addF ("cbShChorus", "Sparkle Chorus", { 0.0f, 1.0f }, 0.30f, fmtPct);
    addF ("cbShAir", "Air Exciter", { 0.0f, 1.0f }, 0.20f, fmtPct);
    addF ("cbShOutDb", "Colour Trim", { -12.0f, 12.0f }, 0.0f, fmtDb);

    // ---- V3 DSP Expansions (appended for 100% preset backward compatibility)
    addF ("distSplit", "MB Dist Split", skewed (20.0f, 1000.0f, 180.0f), 20.0f, fmtHz);
    addC ("fmtBank", "Formant Bank", kFmtBankNames, 0);
    addB ("combKeyTrack", "Comb Keytrack", false);
    addF ("comb2Fb", "Comb 2 FB", { -0.98f, 0.98f }, 0.7f, fmtBi);
    addF ("dspSpread", "Disperse Spread", { -1.0f, 1.0f }, 0.0f, fmtBi);
    addF ("dspFb", "Disperse FB", { -0.85f, 0.85f }, 0.0f, fmtBi);
    addF ("ottLowHz", "OTT Low Xover", skewed (40.0f, 500.0f, 120.0f), 120.0f, fmtHz);
    addF ("ottHighHz", "OTT High Xover", skewed (800.0f, 8000.0f, 2500.0f), 2500.0f, fmtHz);
    addF ("ottLowGain", "OTT Low Gain", { -12.0f, 12.0f }, 0.0f, fmtDb);
    addF ("ottMidGain", "OTT Mid Gain", { -12.0f, 12.0f }, 0.0f, fmtDb);
    addF ("ottHighGain", "OTT High Gain", { -12.0f, 12.0f }, 0.0f, fmtDb);
    addF ("ottClip", "OTT Clip", { 0.0f, 1.0f }, 0.0f, fmtPct);

    const auto uniModes = rip::WavetableBank::uniModeNames();
    const auto filtTgts = rip::WavetableBank::filtTargetNames();
    addC ("synFmOs", "FM Oversample", kFmOsNames, 0);
    addF ("synDrift", "Analog Drift", { 0.0f, 1.0f }, 0.0f, fmtPct);
    addB ("synMpe", "MPE Mode", false);
    addC ("synGlideMode", "Glide Mode", { "Last Note", "Voice Lead", "Rise", "Dive" }, 0);
    addC ("synEngine", "Voice Engine", { "Clean", "Analog", "Digital", "Tube", "Fold", "Grit", "Crushed" }, 0);
    addF ("synEngAmt", "Engine Character", { 0.0f, 1.0f }, 0.5f, fmtPct);
    addB ("synBandOn", "3-Band Amp Env", false);
    addF ("synBLoDec", "Low Band Decay", skewed (10.0f, 6000.0f, 600.0f), 3000.0f, fmtMs);
    addF ("synBLoSus", "Low Band Sustain", { 0.0f, 1.0f }, 1.0f, fmtPct);
    addF ("synBMiDec", "Mid Band Decay", skewed (10.0f, 6000.0f, 600.0f), 700.0f, fmtMs);
    addF ("synBMiSus", "Mid Band Sustain", { 0.0f, 1.0f }, 0.6f, fmtPct);
    addF ("synBHiDec", "High Band Decay", skewed (10.0f, 6000.0f, 600.0f), 180.0f, fmtMs);
    addF ("synBHiSus", "High Band Sustain", { 0.0f, 1.0f }, 0.15f, fmtPct);
    addF ("synDnaAmt", "DNA Amount", { 0.0f, 1.0f }, 0.35f, fmtPct);
    addF ("synAPhase", "OSC A Phase", { 0.0f, 1.0f }, 0.0f, fmtDeg);
    addF ("synAPhaseRand", "OSC A Phase Rnd", { 0.0f, 1.0f }, 0.0f, fmtPct);
    addC ("synAUniMode", "OSC A Uni Mode", uniModes, 0);
    addC ("synAFiltTgt", "OSC A Filter", filtTgts, 0);
    addF ("synBPhase", "OSC B Phase", { 0.0f, 1.0f }, 0.0f, fmtDeg);
    addF ("synBPhaseRand", "OSC B Phase Rnd", { 0.0f, 1.0f }, 0.0f, fmtPct);
    addC ("synBUniMode", "OSC B Uni Mode", uniModes, 0);
    addC ("synBFiltTgt", "OSC B Filter", filtTgts, 0);
    addC ("synSubFiltTgt", "Sub Filter", filtTgts, 0);
    addC ("synNzFiltTgt", "Noise Filter", filtTgts, 0);

    addF ("gsWidth", "Gun Width", { 0.0f, 1.0f }, 0.0f, fmtPct);
    addF ("gsReso", "Gun Chamber", { 0.0f, 1.0f }, 0.0f, fmtPct);
    addF ("gsResoFreq", "Gun Chamber Hz", skewed (80.0f, 2000.0f, 320.0f), 320.0f, fmtHz);
    addF ("gsSub", "Gun Sub Punch", { 0.0f, 1.0f }, 0.0f, fmtPct);
    addF ("gsHumanize", "Gun Humanize", { 0.0f, 1.0f }, 0.0f, fmtPct);
    addB ("gsWavOn", "Gun Foley On", false);
    addF ("gsWavLvl", "Gun Foley Level", { 0.0f, 1.0f }, 0.7f, fmtPct);
    addF ("gsWavPitch", "Gun Foley Pitch", { -24.0f, 24.0f }, 0.0f, fmtSemi);

    addC ("drTrigMode", "Drum Trigger Mode", kDrTrigNames, 0);
    addF ("drSwing", "Drum Swing", { 0.0f, 1.0f }, 0.0f, fmtPct);
    addF ("drGlue", "Drum Bus Glue", { 0.0f, 1.0f }, 0.0f, fmtPct);
    addF ("drPunch", "Drum Bus Punch", { 0.0f, 1.0f }, 0.0f, fmtPct);
    addF ("drDuck", "Drum Auto Duck", { 0.0f, 1.0f }, 0.0f, fmtPct);
    addB ("drCustomSeq", "Custom Drum Seq", false);
    {
        static const char* tag[] { "K", "S", "H", "X", "T", "B" };
        static const char* nm[] { "Kick", "Snare", "Hats", "Clap", "Perc", "808" };
        for (int d = 0; d < rip::kNumDrums; ++d)
        {
            const String t (tag[d]), n (nm[d]);
            ps.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "dr" + t + "Pan", 1 }, n + " Pan",
                NormalisableRange<float> (-1.0f, 1.0f), 0.0f, AudioParameterFloatAttributes().withStringFromValueFunction (fmtBi)));
            ps.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "dr" + t + "Drive", 1 }, n + " Drive",
                NormalisableRange<float> (0.0f, 1.0f), 0.0f, AudioParameterFloatAttributes().withStringFromValueFunction (fmtPct)));
            ps.push_back (std::make_unique<AudioParameterBool> (ParameterID { "dr" + t + "ToFx", 1 }, n + " To FX", false));
            ps.push_back (std::make_unique<AudioParameterBool> (ParameterID { "dr" + t + "Choke", 1 }, n + " Choke", false));
        }
    }

    addF ("dsToneGate", "Tone Gate", { 0.0f, 1.0f }, 0.0f, fmtPct);
    addC ("dsToneGateRate", "Tone Gate Rate", kDsGateRates, 2);
    addF ("dsRollSpread", "Roll Spread", { 0.0f, 1.0f }, 0.0f, fmtPct);
    addF ("dsRollFlam", "Roll Flam", { 0.0f, 1.0f }, 0.0f, fmtPct);
    addF ("dsImpPump", "Impact Pump", { 0.0f, 1.0f }, 0.0f, fmtPct);
    addF ("dsImpWidth", "Impact Tail Width", { 0.0f, 1.0f }, 0.5f, fmtPct);
    addB ("dsTagOn", "Drop Tag On", false);
    addF ("dsTagLvl", "Drop Tag Level", { 0.0f, 1.0f }, 0.85f, fmtPct);

    // Performance XY Pad, Physics, Orbit, Dual Preset Morphing
    addF ("perfX", "XY Pad X", { 0.0f, 1.0f }, 0.5f, fmtPct);
    addF ("perfY", "XY Pad Y", { 0.0f, 1.0f }, 0.5f, fmtPct);
    addC ("xyPhysics", "XY Physics", { "Direct", "Smooth", "Spring", "Orbit" }, 0);
    addC ("xyOrbitRate", "XY Orbit Rate", { "4 Bars", "2 Bars", "1 Bar", "1/2", "1/4", "1/8" }, 2);
    addC ("morphMode", "Morph Mode", { "Off", "A-B", "4-Corner" }, 0);
    addF ("morphAB", "Morph A-B", { 0.0f, 1.0f }, 0.0f, fmtPct);
    addF ("morphX", "Morph X", { 0.0f, 1.0f }, 0.0f, fmtPct);
    addF ("morphY", "Morph Y", { 0.0f, 1.0f }, 0.0f, fmtPct);
    addB ("morphSafe", "Morph Safe Latency", true);

    // Drop Studio V4: Created Drop Sound layer & Drop Creation / Morph Automation
    addB ("dsDropSndOn", "Drop Sound On", false);
    addC ("dsDropSndMode", "Drop Sound Mode", kDsDropSndModes, 0);
    addF ("dsDropSndLvl", "Drop Sound Level", { 0.0f, 1.0f }, 0.85f, fmtPct);
    addF ("dsDropSndPitch", "Drop Sound Pitch", { -24.0f, 24.0f }, 0.0f, fmtSemi);
    addC ("dsDropAutoMode", "Drop Auto Mode", kDsDropAutoModes, 0);
    addF ("dsDropMorph", "Drop Morph", { 0.0f, 1.0f }, 0.0f, fmtPct);
    addF ("dsAutoEvolve", "Auto-Create Evolve", { 0.0f, 1.0f }, 0.35f, fmtPct);

    return { ps.begin(), ps.end() };
}

//==============================================================================
RipsawAudioProcessor::RipsawAudioProcessor()
    : AudioProcessor (BusesProperties()
                         #if JucePlugin_IsSynth
                          .withInput ("Sidechain", AudioChannelSet::stereo(), false)
                         #else
                          .withInput ("Input", AudioChannelSet::stereo(), true)
                          .withInput ("Sidechain", AudioChannelSet::stereo(), false)
                         #endif
                          .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "RIPSAW", createLayout())
{
    auto get = [this] (const char* id) { auto* v = apvts.getRawParameterValue (id); jassert (v != nullptr); return v; };
    p.inGain = get ("inGain"); p.outGain = get ("outGain"); p.mix = get ("mix"); p.clip = get ("clip");
    p.width = get ("width"); p.subOn = get ("subOn"); p.subFreq = get ("subFreq");
    p.lfoRate = get ("lfoRate"); p.lfoShape = get ("lfoShape"); p.lfoPattern = get ("lfoPattern");
    p.lfoSmooth = get ("lfoSmooth"); p.lfoPhase = get ("lfoPhase");
    p.lfoDepth = get ("lfoDepth"); p.lfoSkew = get ("lfoSkew"); p.lfoChaos = get ("lfoChaos");
    p.distCrunch = get ("distCrunch"); p.combSpread = get ("combSpread"); p.fmtShift = get ("fmtShift");
    p.phsSpread = get ("phsSpread"); p.gateSwing = get ("gateSwing"); p.gateVary = get ("gateVary");
    p.gunLevel = get ("gunLevel"); p.gunTone = get ("gunTone"); p.gunDecay = get ("gunDecay");
    p.gsOn = get ("gsOn"); p.gsTrig = get ("gsTrig"); p.gsCrack = get ("gsCrack"); p.gsBody = get ("gsBody");
    p.gsTail = get ("gsTail"); p.gsPitch = get ("gsPitch"); p.gsDrop = get ("gsDrop"); p.gsMetal = get ("gsMetal");
    p.dtOn = get ("dtOn"); p.dtSlam = get ("dtSlam"); p.dtSub = get ("dtSub"); p.dtBody = get ("dtBody");
    p.dtGrowl = get ("dtGrowl"); p.dtFizz = get ("dtFizz"); p.dtDuck = get ("dtDuck");
    p.dtOct = get ("dtOct"); p.dtWeight = get ("dtWeight"); p.dtThump = get ("dtThump"); p.dtFocus = get ("dtFocus");
    p.riseOn = get ("riseOn"); p.riseAmt = get ("riseAmt"); p.riseAuto = get ("riseAuto"); p.riseNoise = get ("riseNoise");
    p.riseTone = get ("riseTone"); p.riseFilter = get ("riseFilter"); p.riseStutter = get ("riseStutter");
    p.risePitch = get ("risePitch"); p.riseWash = get ("riseWash"); p.riseWidth = get ("riseWidth");
    p.riseImpact = get ("riseImpact"); p.riseCurve = get ("riseCurve");
    p.pbOn = get ("pbOn"); p.pbMode = get ("pbMode"); p.pbRate = get ("pbRate"); p.pbBend = get ("pbBend");
    p.pbTime = get ("pbTime"); p.pbCurve = get ("pbCurve"); p.pbMix = get ("pbMix");
    p.fkOn = get ("fkOn"); p.fkShape = get ("fkShape"); p.fkDepth = get ("fkDepth"); p.fkShift = get ("fkShift");
    p.fkLfo = get ("fkLfo"); p.fkNoise = get ("fkNoise");
    p.dnOn = get ("dnOn"); p.dnSmear = get ("dnSmear"); p.dnAttack = get ("dnAttack"); p.dnBlur = get ("dnBlur");
    p.dnCore = get ("dnCore"); p.dnFreeze = get ("dnFreeze");
    p.flOn = get ("flOn"); p.flDepth = get ("flDepth"); p.flSharp = get ("flSharp"); p.flSpeed = get ("flSpeed"); p.flSide = get ("flSide");
    p.tpOn = get ("tpOn"); p.tpWarble = get ("tpWarble"); p.tpFlutter = get ("tpFlutter"); p.tpHiss = get ("tpHiss");
    p.tpDrive = get ("tpDrive"); p.tpAge = get ("tpAge");
    p.dspOn = get ("dspOn"); p.dspAmount = get ("dspAmount"); p.dspFreq = get ("dspFreq"); p.dspPinch = get ("dspPinch");
    p.dspLfo = get ("dspLfo"); p.comb2Freq = get ("comb2Freq"); p.comb2Mix = get ("comb2Mix");
    p.spOn = get ("spOn"); p.spMode = get ("spMode"); p.spTime = get ("spTime"); p.spMix = get ("spMix");
    p.spSize = get ("spSize"); p.spLow = get ("spLow"); p.spHigh = get ("spHigh");
    p.gsTOn = get ("gsTOn"); p.gsBOn = get ("gsBOn"); p.gsNOn = get ("gsNOn"); p.gsHOn = get ("gsHOn");
    p.gsCrackDec = get ("gsCrackDec"); p.gsTailTone = get ("gsTailTone"); p.gsTailDec = get ("gsTailDec"); p.gsTailRing = get ("gsTailRing");
    p.gsHigh = get ("gsHigh"); p.gsHighTune = get ("gsHighTune"); p.gsHighSweep = get ("gsHighSweep"); p.gsHighDec = get ("gsHighDec");
    p.drOn = get ("drOn"); p.drClip = get ("drClip"); p.drKnee = get ("drKnee"); p.drLevel = get ("drLevel");
    p.mcFilth = get ("mcFilth"); p.mcWub = get ("mcWub"); p.mcSpread = get ("mcSpread");
    p.mcSpace = get ("mcSpace"); p.mcCrush = get ("mcCrush"); p.mcChaos = get ("mcChaos");
    p.chOn = get ("chOn"); p.chVoices = get ("chVoices"); p.chDetune = get ("chDetune");
    p.chRate = get ("chRate"); p.chSpread = get ("chSpread"); p.chMix = get ("chMix");
    p.crOn = get ("crOn"); p.crRate = get ("crRate"); p.crBits = get ("crBits"); p.crJitter = get ("crJitter"); p.crMix = get ("crMix");
    p.rmOn = get ("rmOn"); p.rmFreq = get ("rmFreq"); p.rmShape = get ("rmShape"); p.rmDrift = get ("rmDrift"); p.rmMix = get ("rmMix");
    p.fsOn = get ("fsOn"); p.fsShift = get ("fsShift"); p.fsFb = get ("fsFb"); p.fsSpread = get ("fsSpread"); p.fsMix = get ("fsMix");
    p.trOn = get ("trOn"); p.trAttack = get ("trAttack"); p.trSustain = get ("trSustain"); p.trOutput = get ("trOutput");
    p.glOn = get ("glOn"); p.glGrid = get ("glGrid"); p.glRate = get ("glRate"); p.glChance = get ("glChance");
    p.glReverse = get ("glReverse"); p.glPitch = get ("glPitch"); p.glMix = get ("glMix");
    p.lpOn = get ("lpOn"); p.lpHold = get ("lpHold"); p.lpLen = get ("lpLen"); p.lpTrig = get ("lpTrig");
    p.lpSpeed = get ("lpSpeed"); p.lpFade = get ("lpFade"); p.lpMix = get ("lpMix");
    p.scOn = get ("scOn"); p.scFreeze = get ("scFreeze"); p.scSize = get ("scSize"); p.scDensity = get ("scDensity");
    p.scPitch = get ("scPitch"); p.scSpread = get ("scSpread"); p.scSpray = get ("scSpray"); p.scReverse = get ("scReverse"); p.scMix = get ("scMix");
    p.apOn = get ("apOn"); p.apMode = get ("apMode"); p.apRate = get ("apRate"); p.apShape = get ("apShape");
    p.apDepth = get ("apDepth"); p.apHaas = get ("apHaas");
    p.lfo3Rate = get ("lfo3Rate"); p.lfo3Shape = get ("lfo3Shape"); p.drkRate = get ("drkRate"); p.drkStep = get ("drkStep");
    for (int i = 0; i < rip::kNumDrawEnvs; ++i)
    {
        const String n (i + 1);
        p.dwTrig[(size_t) i] = get (("dw" + n + "Trig").toRawUTF8()); p.dwLen[(size_t) i] = get (("dw" + n + "Len").toRawUTF8());
        p.dwLoop[(size_t) i] = get (("dw" + n + "Loop").toRawUTF8()); p.dwSmooth[(size_t) i] = get (("dw" + n + "Smooth").toRawUTF8());
    }
    p.dwHitSens = get ("dwHitSens");
    p.tsOn = get ("tsOn"); p.tsMode = get ("tsMode"); p.tsStop = get ("tsStop"); p.tsTime = get ("tsTime"); p.tsCurve = get ("tsCurve");
    p.dsOn = get ("dsOn"); p.dsSolo = get ("dsSolo"); p.dsTrig = get ("dsTrig"); p.dsBars = get ("dsBars");
    p.dsKey = get ("dsKey"); p.dsGap = get ("dsGap"); p.dsGapMode = get ("dsGapMode"); p.dsCurveShape = get ("dsCurveShape");
    p.dsLevel = get ("dsLevel"); p.dsTension = get ("dsTension"); p.dsIntensity = get ("dsIntensity");
    p.dsToneOn = get ("dsToneOn"); p.dsToneMode = get ("dsToneMode"); p.dsToneLvl = get ("dsToneLvl"); p.dsToneRange = get ("dsToneRange");
    p.dsToneChar = get ("dsToneChar"); p.dsTonePulse = get ("dsTonePulse"); p.dsToneTone = get ("dsToneTone"); p.dsToneStart = get ("dsToneStart");
    p.dsNoiseOn = get ("dsNoiseOn"); p.dsNoiseMode = get ("dsNoiseMode"); p.dsNoiseLvl = get ("dsNoiseLvl"); p.dsNoiseFreq = get ("dsNoiseFreq");
    p.dsNoiseReso = get ("dsNoiseReso"); p.dsNoiseMotion = get ("dsNoiseMotion"); p.dsNoiseSuck = get ("dsNoiseSuck"); p.dsNoiseColor = get ("dsNoiseColor");
    p.dsRollOn = get ("dsRollOn"); p.dsRollMode = get ("dsRollMode"); p.dsRollLvl = get ("dsRollLvl"); p.dsRollAccel = get ("dsRollAccel");
    p.dsRollPitch = get ("dsRollPitch"); p.dsRollTight = get ("dsRollTight"); p.dsRollTone = get ("dsRollTone"); p.dsRollVel = get ("dsRollVel");
    p.dsFxOn = get ("dsFxOn"); p.dsFxTail = get ("dsFxTail"); p.dsFxHp = get ("dsFxHp"); p.dsFxWash = get ("dsFxWash");
    p.dsFxStutter = get ("dsFxStutter"); p.dsFxPitch = get ("dsFxPitch"); p.dsFxWidth = get ("dsFxWidth"); p.dsFxDip = get ("dsFxDip");
    p.dsImpOn = get ("dsImpOn"); p.dsImpMode = get ("dsImpMode"); p.dsImpLvl = get ("dsImpLvl"); p.dsImpSub = get ("dsImpSub");
    p.dsImpDive = get ("dsImpDive"); p.dsImpDecay = get ("dsImpDecay"); p.dsImpDown = get ("dsImpDown"); p.dsImpPunch = get ("dsImpPunch");
    p.synOn = get ("synOn"); p.synPlayMode = get ("synPlayMode"); p.synGlide = get ("synGlide");
    p.synPbRange = get ("synPbRange"); p.synLevel = get ("synLevel"); p.synInBlend = get ("synInBlend"); p.synStyle = get ("synStyle");
    p.synAOn = get ("synAOn"); p.synAWave = get ("synAWave"); p.synAPos = get ("synAPos"); p.synAWarpMode = get ("synAWarpMode"); p.synAWarp = get ("synAWarp");
    p.synAOct = get ("synAOct"); p.synASemi = get ("synASemi"); p.synAUni = get ("synAUni"); p.synADet = get ("synADet"); p.synASpread = get ("synASpread"); p.synALvl = get ("synALvl");
    p.synBOn = get ("synBOn"); p.synBWave = get ("synBWave"); p.synBPos = get ("synBPos"); p.synBWarpMode = get ("synBWarpMode"); p.synBWarp = get ("synBWarp");
    p.synBOct = get ("synBOct"); p.synBSemi = get ("synBSemi"); p.synBUni = get ("synBUni"); p.synBDet = get ("synBDet"); p.synBSpread = get ("synBSpread"); p.synBLvl = get ("synBLvl");
    p.synSubOn = get ("synSubOn"); p.synSubShape = get ("synSubShape"); p.synSubOct = get ("synSubOct"); p.synSubLvl = get ("synSubLvl"); p.synSubDirect = get ("synSubDirect");
    p.synNzOn = get ("synNzOn"); p.synNzType = get ("synNzType"); p.synNzTone = get ("synNzTone"); p.synNzLvl = get ("synNzLvl"); p.synAudioToFilt = get ("synAudioToFilt");
    p.synFiltOn = get ("synFiltOn"); p.synFiltRoute = get ("synFiltRoute");
    p.synFAMode = get ("synFAMode"); p.synFACut = get ("synFACut"); p.synFAReso = get ("synFAReso"); p.synFADrive = get ("synFADrive"); p.synFAKey = get ("synFAKey"); p.synFAEnv = get ("synFAEnv");
    p.synFBMode = get ("synFBMode"); p.synFBCut = get ("synFBCut"); p.synFBReso = get ("synFBReso"); p.synFBDrive = get ("synFBDrive"); p.synFBEnv = get ("synFBEnv"); p.synFBMix = get ("synFBMix");
    p.synE1A = get ("synE1A"); p.synE1D = get ("synE1D"); p.synE1S = get ("synE1S"); p.synE1R = get ("synE1R"); p.synE1C = get ("synE1C");
    p.synE2A = get ("synE2A"); p.synE2D = get ("synE2D"); p.synE2S = get ("synE2S"); p.synE2R = get ("synE2R"); p.synE2C = get ("synE2C");
    p.synE3A = get ("synE3A"); p.synE3D = get ("synE3D"); p.synE3S = get ("synE3S"); p.synE3R = get ("synE3R"); p.synE3Amt = get ("synE3Amt");
    p.cbOn = get ("cbOn"); p.cbRoute = get ("cbRoute"); p.cbHarmMode = get ("cbHarmMode"); p.cbMidiHold = get ("cbMidiHold");
    p.cbKey = get ("cbKey"); p.cbChord = get ("cbChord"); p.cbProgPreset = get ("cbProgPreset"); p.cbProgBars = get ("cbProgBars");
    p.cbStyle = get ("cbStyle"); p.cbMix = get ("cbMix"); p.cbBlend = get ("cbBlend"); p.cbSubHz = get ("cbSubHz");
    p.cbCustomMask = get ("cbCustomMask");
    for (int i = 0; i < 4; ++i)
    {
        p.cbPRoot[i] = get (("cbP" + String (i + 1) + "Root").toRawUTF8());
        p.cbPQual[i] = get (("cbP" + String (i + 1) + "Qual").toRawUTF8());
    }
    p.cbSpecSnap = get ("cbSpecSnap"); p.cbSpecTilt = get ("cbSpecTilt"); p.cbSpecDecay = get ("cbSpecDecay");
    p.cbSpecShimmer = get ("cbSpecShimmer"); p.cbSpecPreserve = get ("cbSpecPreserve");
    p.cbModalMode = get ("cbModalMode"); p.cbModalReso = get ("cbModalReso"); p.cbModalInharm = get ("cbModalInharm");
    p.cbModalDamp = get ("cbModalDamp"); p.cbModalExcite = get ("cbModalExcite");
    p.cbOctave = get ("cbOctave"); p.cbSpan = get ("cbSpan"); p.cbStereo = get ("cbStereo");
    p.cbGlide = get ("cbGlide"); p.cbDensity = get ("cbDensity");
    p.cbPrismMode = get ("cbPrismMode"); p.cbPrismRate = get ("cbPrismRate"); p.cbPrismDepth = get ("cbPrismDepth");
    p.cbPrismGate = get ("cbPrismGate"); p.cbPrismPhase = get ("cbPrismPhase");
    p.cbShGlue = get ("cbShGlue"); p.cbShWash = get ("cbShWash"); p.cbShChorus = get ("cbShChorus");
    p.cbShAir = get ("cbShAir"); p.cbShOutDb = get ("cbShOutDb");

    p.distSplit = get ("distSplit"); p.fmtBank = get ("fmtBank");
    p.combKeyTrack = get ("combKeyTrack"); p.comb2Fb = get ("comb2Fb");
    p.dspSpread = get ("dspSpread"); p.dspFb = get ("dspFb");
    p.ottLowHz = get ("ottLowHz"); p.ottHighHz = get ("ottHighHz");
    p.ottLowGain = get ("ottLowGain"); p.ottMidGain = get ("ottMidGain"); p.ottHighGain = get ("ottHighGain"); p.ottClip = get ("ottClip");
    p.synFmOs = get ("synFmOs"); p.synDrift = get ("synDrift"); p.synMpe = get ("synMpe");
    p.synGlideMode = get ("synGlideMode"); p.synEngine = get ("synEngine"); p.synEngAmt = get ("synEngAmt");
    p.synBandOn = get ("synBandOn"); p.synBLoDec = get ("synBLoDec"); p.synBLoSus = get ("synBLoSus");
    p.synBMiDec = get ("synBMiDec"); p.synBMiSus = get ("synBMiSus"); p.synBHiDec = get ("synBHiDec"); p.synBHiSus = get ("synBHiSus");
    p.synAPhase = get ("synAPhase"); p.synAPhaseRand = get ("synAPhaseRand"); p.synAUniMode = get ("synAUniMode"); p.synAFiltTgt = get ("synAFiltTgt");
    p.synBPhase = get ("synBPhase"); p.synBPhaseRand = get ("synBPhaseRand"); p.synBUniMode = get ("synBUniMode"); p.synBFiltTgt = get ("synBFiltTgt");
    p.synSubFiltTgt = get ("synSubFiltTgt"); p.synNzFiltTgt = get ("synNzFiltTgt");
    p.gsWidth = get ("gsWidth"); p.gsReso = get ("gsReso"); p.gsResoFreq = get ("gsResoFreq"); p.gsSub = get ("gsSub"); p.gsHumanize = get ("gsHumanize");
    p.gsWavOn = get ("gsWavOn"); p.gsWavLvl = get ("gsWavLvl"); p.gsWavPitch = get ("gsWavPitch");
    p.drTrigMode = get ("drTrigMode"); p.drSwing = get ("drSwing"); p.drGlue = get ("drGlue");
    p.drBusPunch = get ("drPunch"); p.drDuck = get ("drDuck"); p.drCustomSeq = get ("drCustomSeq");
    p.dsToneGate = get ("dsToneGate"); p.dsToneGateRate = get ("dsToneGateRate");
    p.dsRollSpread = get ("dsRollSpread"); p.dsRollFlam = get ("dsRollFlam");
    p.dsImpPump = get ("dsImpPump"); p.dsImpWidth = get ("dsImpWidth");
    p.dsTagOn = get ("dsTagOn"); p.dsTagLvl = get ("dsTagLvl");
    p.perfX = get ("perfX"); p.perfY = get ("perfY");
    p.xyPhysics = get ("xyPhysics"); p.xyOrbitRate = get ("xyOrbitRate");
    p.morphMode = get ("morphMode"); p.morphAB = get ("morphAB");
    p.morphX = get ("morphX"); p.morphY = get ("morphY");
    p.morphSafe = get ("morphSafe");
    p.dsDropSndOn = get ("dsDropSndOn"); p.dsDropSndMode = get ("dsDropSndMode");
    p.dsDropSndLvl = get ("dsDropSndLvl"); p.dsDropSndPitch = get ("dsDropSndPitch");
    p.dsDropAutoMode = get ("dsDropAutoMode"); p.dsDropMorph = get ("dsDropMorph");
    p.dsAutoEvolve = get ("dsAutoEvolve");
    customMacros.resetDefaults();
    macroBuiltIn.fill (true);
    for (int i = 0; i < rip::CustomMacroState::kNumCcSlots; ++i)
    {
        midiCcAtomics[(size_t) i].store (-1, std::memory_order_relaxed);
        pendingCcValue[(size_t) i].store (0.0f, std::memory_order_relaxed);
        pendingCcDirty[(size_t) i].store (false, std::memory_order_relaxed);
    }
    {
        static const char* tag[] { "K", "S", "H", "X", "T", "B" };
        for (int d = 0; d < rip::kNumDrums; ++d)
        {
            const String t (tag[d]);
            auto g = [&] (const char* suffix) { auto* v = apvts.getRawParameterValue ("dr" + t + suffix); jassert (v != nullptr); return v; };
            p.drOnX[d] = g ("On"); p.drPat[d] = g ("Pat"); p.drPunch[d] = g ("Punch"); p.drDecay[d] = g ("Decay");
            p.drPitch[d] = g ("Pitch"); p.drTone[d] = g ("Tone"); p.drVol[d] = g ("Vol");
            p.drPan[d] = g ("Pan"); p.drDrive[d] = g ("Drive"); p.drToFx[d] = g ("ToFx"); p.drChoke[d] = g ("Choke");
            drums[(size_t) d].type = d;
        }
    }
    customLfo.resetDefault();
    for (int d = 0; d < rip::kNumDrums; ++d) drumSeq.loadFromPresetPattern (d, 0);
    syncCustomStateToTree();
    for (int i = 0; i < rip::kModSlots; ++i)
    {
        const String n (i + 1);
        p.mSrc[(size_t) i] = apvts.getRawParameterValue ("m" + n + "Src");
        p.mDst[(size_t) i] = apvts.getRawParameterValue ("m" + n + "Dst");
        p.mAmt[(size_t) i] = apvts.getRawParameterValue ("m" + n + "Amt");
    }
    for (int i = 0; i < rip::kSeqSteps; ++i) p.seq[(size_t) i] = apvts.getRawParameterValue ("seq" + String (i + 1));
    p.seqRate = get ("seqRate"); p.seqLen = get ("seqLen"); p.seqGlide = get ("seqGlide");
    p.envAtt = get ("envAtt"); p.envRel = get ("envRel"); p.envGain = get ("envGain");
    p.rndRate = get ("rndRate"); p.rndSmooth = get ("rndSmooth");
    for (int d = 0; d < rip::kNumModDests; ++d)
    {
        destRaw[(size_t) d] = apvts.getRawParameterValue (rip::kModDests[(size_t) d].id);
        destParam[(size_t) d] = apvts.getParameter (rip::kModDests[(size_t) d].id);
        jassert (destRaw[(size_t) d] != nullptr && destParam[(size_t) d] != nullptr);
    }
    for (auto& a : uiModNorm) a.store (-1.0f);
    p.lfo2Rate = get ("lfo2Rate"); p.lfo2Shape = get ("lfo2Shape");
    p.m2Drive = get ("m2Drive"); p.m2Cutoff = get ("m2Cutoff"); p.m2Comb = get ("m2Comb");
    p.m2Vowel = get ("m2Vowel"); p.m2Vol = get ("m2Vol");
    p.distOn = get ("distOn"); p.distMode = get ("distMode"); p.distDrive = get ("distDrive");
    p.distBias = get ("distBias"); p.distTone = get ("distTone"); p.distMix = get ("distMix");
    p.combOn = get ("combOn"); p.combFreq = get ("combFreq"); p.combFb = get ("combFb");
    p.combDamp = get ("combDamp"); p.combLfo = get ("combLfo"); p.combMix = get ("combMix");
    p.fmtOn = get ("fmtOn"); p.fmtVowel = get ("fmtVowel"); p.fmtLfo = get ("fmtLfo");
    p.fmtReso = get ("fmtReso"); p.fmtMix = get ("fmtMix");
    p.filtOn = get ("filtOn"); p.filtType = get ("filtType"); p.filtCutoff = get ("filtCutoff");
    p.filtReso = get ("filtReso"); p.filtLfo = get ("filtLfo"); p.filtDrive = get ("filtDrive"); p.filtEnv = get ("filtEnv");
    p.phsOn = get ("phsOn"); p.phsMode = get ("phsMode"); p.phsRate = get ("phsRate"); p.phsDepth = get ("phsDepth");
    p.phsFb = get ("phsFb"); p.phsCentre = get ("phsCentre"); p.phsLfo = get ("phsLfo"); p.phsMix = get ("phsMix");
    p.ottOn = get ("ottOn"); p.ottDepth = get ("ottDepth"); p.ottDown = get ("ottDown");
    p.ottUp = get ("ottUp"); p.ottTime = get ("ottTime");
    p.gateOn = get ("gateOn"); p.gatePattern = get ("gatePattern"); p.gateRate = get ("gateRate");
    p.gateLen = get ("gateLen"); p.gateAtt = get ("gateAtt"); p.gateRel = get ("gateRel");
    p.gatePunch = get ("gatePunch"); p.gateDepth = get ("gateDepth");

    // 4x oversampling for the distortion stage, integer latency so dry/wet stays aligned
    oversampler = std::make_unique<dsp::Oversampling<float>> (
        2, 2, dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);

    // Preset Morph schema & default 4 corners + initial Undo snapshot
    morphEngine.buildSchema (*this);
    {
        const int numP = getNumPrograms();
        const int seedIdx[4] { 0, jmin (1, numP - 1), jmin (18, numP - 1), jmin (38, numP - 1) };
        const auto& list = presets();
        for (int s = 0; s < 4; ++s)
        {
            const int idx = seedIdx[s];
            morphEngine.slotRef (1, s) = rip::PresetMorphEngine::captureFromFactoryValues (*this, apvts, list[(size_t) idx].values, list[(size_t) idx].name);
            if (s < 2)
                morphEngine.slotRef (0, s) = morphEngine.slotRef (1, s);
        }
        dropPatchSnap[0] = morphEngine.slotRef (0, 0);
        dropPatchSnap[1] = morphEngine.slotRef (1, 2);
    }
    pushUndoSnapshot ("Init State", false);
}

bool RipsawAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
   #if JucePlugin_IsSynth
    if (layouts.inputBuses.size() > 0)
    {
        const auto sc = layouts.inputBuses[0];
        if (! sc.isDisabled() && sc != AudioChannelSet::mono() && sc != AudioChannelSet::stereo()) return false;
    }
   #else
    if (out != layouts.getMainInputChannelSet()) return false;
    if (layouts.inputBuses.size() > 1)
    {
        const auto sc = layouts.inputBuses[1];
        if (! sc.isDisabled() && sc != AudioChannelSet::mono() && sc != AudioChannelSet::stereo()) return false;
    }
   #endif
    return true;
}

void RipsawAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    for (auto& b : osBuf) { b.setSize (2, (int) (sampleRate * 8.0) + 1); b.clear(); }
    osLen = 0; osActive = false; osReadyIdx.store (-1);
    uiSampleRate.store (sr);
    const auto fsr = (float) sr;
    dsp::ProcessSpec spec { sr, (uint32) samplesPerBlock, 2 };

    oversampler->reset();
    oversampler->initProcessing ((size_t) samplesPerBlock);
    osLatency = jlimit (0, 1500, (int) oversampler->getLatencyInSamples());
    const bool specOnNow = p.fkOn->load() > 0.5f || p.dnOn->load() > 0.5f || p.flOn->load() > 0.5f;
    const bool cbSpecNow = rip::ColourEngine::usesSpectral (getColourParams());
    latencySamples = osLatency + (specOnNow ? rip::SpectralEngine::N : 0) + (cbSpecNow ? rip::ColourEngine::N : 0);
    hostLatency.store (latencySamples);
    setLatencySamples (latencySamples);

    spectral.prepare (sampleRate);
    rack.prepare (sampleRate);
    loopFx.prepare (sampleRate);
    dropStudio.prepare (sampleRate, samplesPerBlock);
    bassSynth.prepare (sampleRate);
    colourEngine.prepare (sampleRate, samplesPerBlock);
    lfo3Cycle = -1; lfo3Random = drunkTarget = drunkValue = 0.0f; drunkPhase = 0.0;
    for (auto& r : drawRun) r.reset();
    drawNoteTrig = false; hitSlow = 0.0f; hitSince = 1.0f;
    for (auto& ps : pitch) ps.prepare (sampleRate);
    pbSmooth = pbWet = pbEnv = pbTarget = pbFast = pbSlow = 0.0f;
    pbHold = 0;
    {
        const int size = nextPowerOfTwo ((int) (sampleRate * 0.03) + 16);
        tapeMask = size - 1;
        for (auto& b : tapeBuf) b.assign ((size_t) size, 0.0f);
        tapeWrite = 0;
        tapeLp = {};
    }
    const size_t synAlloc = (size_t) jmax (samplesPerBlock, 8192);
    scBlock.assign (synAlloc, 0.0f);
    synBufL.assign (synAlloc, 0.0f);
    synBufR.assign (synAlloc, 0.0f);
    synSubDir.assign (synAlloc, 0.0f);
    synExtL.assign (synAlloc, 0.0f);
    synExtR.assign (synAlloc, 0.0f);
    chunkMidi.ensureSize (2048);
    seqValue = envValue = rndValue = rndTarget = 0.0f;
    lastRndCycle = -1;

    {
        const int size = nextPowerOfTwo ((int) (sampleRate * 0.06) + 16);
        chorusMask = size - 1;
        for (auto& b : chorusBuf) b.assign ((size_t) size, 0.0f);
        chorusWrite = 0;
    }
    disperser.reset();
    for (auto& b : comb2Buf) b.assign ((size_t) nextPowerOfTwo ((int) (sampleRate / 15.0) + 8), 0.0f);
    comb2DampState = {};
    reverb.setSampleRate (sampleRate);
    reverb.reset();
    for (auto& b : spaceWet) b.assign ((size_t) jmax (samplesPerBlock, 8192), 0.0f);
    {
        const int size = nextPowerOfTwo ((int) (sampleRate * 2.2));
        delayMask = size - 1;
        for (auto& b : delayBuf) b.assign ((size_t) size, 0.0f);
        delayWrite = 0;
    }
    for (auto& f : spaceHP) f.reset();
    for (auto& f : spaceLP) f.reset();
    gunVoice.reset();
    for (auto& d : drums) d.reset();
    lastDrumStep = -1;

    dryWet.prepare (spec);
    dryWet.setMixingRule (dsp::DryWetMixingRule::linear);
    dryWet.setWetLatency ((float) latencySamples);

    inGainSm.reset (sr, 0.03);
    outGainSm.reset (sr, 0.03);
    widthSm.reset (sr, 0.03);
    inGainSm.setCurrentAndTargetValue (Decibels::decibelsToGain (p.inGain->load()));
    outGainSm.setCurrentAndTargetValue (Decibels::decibelsToGain (p.outGain->load()));
    widthSm.setCurrentAndTargetValue (p.width->load());

    subSplit.prepare (spec);
    subSplit.reset();
    subBlock.assign ((size_t) jmax (samplesPerBlock, 8192), 0.0f);
    mod2Block.assign ((size_t) jmax (samplesPerBlock, 8192), 0.0f);
    gunFilt.reset();
    gsTailFilt.reset();
    crackEnv = bodyEnv = tailEnv = pitchEnv = 0.0f;
    trFast = trSlow = 0.0f;
    trHold = 0;
    eqBody.reset(); eqGrowl.reset(); eqFizz.reset();
    dtSubLP.prepare (spec);
    dtSubLP.reset();
    dtSubLP.setType (dsp::LinkwitzRileyFilterType::lowpass);
    dtSubLP.setCutoffFrequency (85.0f);
    dtSubBlock.assign ((size_t) jmax (samplesPerBlock, 8192), 0.0f);
    dtSubDelay.fill (0.0f);
    dtSubWrite = 0;
    slamGain = 1.0f;
    heavyLow.reset(); heavyOctA.reset(); heavyOctB.reset();
    heavyLast = heavyEnv = heavyFast = heavySlow = 0.0f;
    heavyFlip = 1.0f;
    for (auto& f : riseHP) f.reset();
    for (auto& f : riseBP) f.reset();
    riseTrem = 1.0f;
    riseVerb.setSampleRate (sampleRate);
    riseVerb.reset();
    for (auto& b : riseWet) b.assign ((size_t) jmax (samplesPerBlock, 8192), 0.0f);
    riseLastE = impBoom = impCrash = impPhase = impLp = 0.0f;
    subDelay.fill (0.0f);
    subDelayWrite = 0;

    for (size_t c = 0; c < 2; ++c)
    {
        distDc[c].setSampleRate (fsr);
        distDc[c].reset();
        distToneFilt[c].reset();
        wobFilt[c].reset();
        for (auto& f : fmtFilt[c]) f.reset();
        for (auto& s : phsStages[c]) s.reset();
        phsFbState[c] = 0.0f; phsCoeff[c] = 0.0f; phsDelaySamples[c] = 100.0f;
        crushHold[c] = 0.0f; crushCount[c] = 0;
        punchFast[c] = punchSlow[c] = 0.0f;
        combDampState[c] = 0.0f;
        ottEnv[c] = {};
    }
    filtEnvState = 0.0f;

    // Comb delay line: long enough for 30 Hz at -1 octave of LFO modulation
    {
        const int size = nextPowerOfTwo ((int) (sr / 15.0) + 8);
        combMask = size - 1;
        for (auto& b : combBuf) b.assign ((size_t) size, 0.0f);
        combWrite = 0;
    }
    // Flanger delay line: down to ~12 Hz
    {
        const int size = nextPowerOfTwo ((int) (sr / 12.0) + 8);
        flangeMask = size - 1;
        for (auto& b : flangeBuf) b.assign ((size_t) size, 0.0f);
        flangeWrite = 0;
    }

    for (auto* f : { &xLowLP, &xLowHP, &xHighLP, &xHighHP, &xLowAP })
    {
        f->prepare (spec);
        f->reset();
    }
    xLowLP.setType (dsp::LinkwitzRileyFilterType::lowpass);   xLowLP.setCutoffFrequency (120.0f);
    xLowHP.setType (dsp::LinkwitzRileyFilterType::highpass);  xLowHP.setCutoffFrequency (120.0f);
    xHighLP.setType (dsp::LinkwitzRileyFilterType::lowpass);  xHighLP.setCutoffFrequency (2500.0f);
    xHighHP.setType (dsp::LinkwitzRileyFilterType::highpass); xHighHP.setCutoffFrequency (2500.0f);
    xLowAP.setType (dsp::LinkwitzRileyFilterType::allpass);   xLowAP.setCutoffFrequency (2500.0f);

    {
        const int osFac = (int) oversampler->getOversamplingFactor();
        dsp::ProcessSpec osSpec { sr * (double) osFac, (uint32) (samplesPerBlock * osFac), 2 };
        distSplitLP.prepare (osSpec); distSplitLP.reset();
        distSplitLP.setType (dsp::LinkwitzRileyFilterType::lowpass);  distSplitLP.setCutoffFrequency (180.0f);
        distSplitHP.prepare (osSpec); distSplitHP.reset();
        distSplitHP.setType (dsp::LinkwitzRileyFilterType::highpass); distSplitHP.setCutoffFrequency (180.0f);
    }
    distSlewState = {};
    for (auto& l : wobLadder) l.reset();
    for (auto& f : wobFilt2) f.reset();
    drumBusGlue.reset();
    drumDuckEnv = 0.0f;
    lastDrumSubDiv = -1;
    lastMidiHz = 110.0f;
    for (auto& b : drumFxSend) b.assign ((size_t) jmax (samplesPerBlock, 8192), 0.0f);
    for (auto& b : drumDry)    b.assign ((size_t) jmax (samplesPerBlock, 8192), 0.0f);

    lfoSmoother.reset();
    gateEnv = 1.0f;
    lastBar = -1;
    xyCurrX = p.perfX->load(); xyCurrY = p.perfY->load(); xyVelX = xyVelY = 0.0f;
    lastMorphAB = p.morphAB->load(); lastMorphX = p.morphX->load(); lastMorphY = p.morphY->load();
    lastMorphMode = (int) p.morphMode->load();

    // 2s live pre-DropStudio stereo ring buffer for Capture Live Audio
    {
        const int capSize = nextPowerOfTwo ((int) (sr * 2.0) + 16);
        dropCapMask = capSize - 1;
        for (auto& b : dropCapBuf) b.assign ((size_t) capSize, 0.0f);
        dropCapWrite = 0;
    }
    lastDsDropCounter = dropStudio.uiDropCounter.load (std::memory_order_relaxed);
    lastDsMorphVal = p.dsDropMorph->load();
    lastDsRiseWatch = p.dsIntensity->load();
}

//==============================================================================
void RipsawAudioProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals noDenormals;

    // host transport, read once per host block
    blockBpm = 140.0;
    blockPlaying = blockPpqValid = blockHasHost = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            blockHasHost = true;
            blockPlaying = pos->getIsPlaying();
            if (auto b = pos->getBpm()) blockBpm = *b;
            if (blockPlaying)
                if (auto q = pos->getPpqPosition()) { blockPpq = *q; blockPpqValid = true; }
        }

    // process in 32-sample slices so modulation and parameter changes stay smooth at any block size
    const int n = buffer.getNumSamples();
    chunkFirst = true;
    for (int start = 0; start < n; start += chunkSize)
    {
        const int len = jmin (chunkSize, n - start);
        AudioBuffer<float> slice (buffer.getArrayOfWritePointers(), buffer.getNumChannels(), start, len);
        chunkMidi.clear();
        for (const auto m : midi)
            if (m.samplePosition >= start && m.samplePosition < start + len)
                chunkMidi.addEvent (m.getMessage(), m.samplePosition - start);
        chunkStart = start;
        processChunk (slice, chunkMidi);
        chunkFirst = false;
    }
    captureOneShot (buffer, midi);
    midi.clear();
}

//==============================================================================
// One-shot capture: record the output from each MIDI note-on until the sound dies away (max 8 s)
void RipsawAudioProcessor::captureOneShot (const AudioBuffer<float>& out, const MidiBuffer& midi)
{
    auto& dst = osBuf[(size_t) osWrite];
    const int cap = dst.getNumSamples();
    if (cap < 2) return;
    const int n = out.getNumSamples(), chans = jmin (2, out.getNumChannels());
    if (chans == 0) return;

    int startAt = -1;
    for (const auto meta : midi)
        if (meta.getMessage().isNoteOn()) { startAt = meta.samplePosition; osNote = meta.getMessage().getNoteNumber(); }

    auto publish = [this]
    {
        if (osLen > (int) (0.02 * sr))
        {
            osReadyLen.store (osLen); osReadyNote.store (osNote); osReadyIdx.store (osWrite);
            uiOneShotVersion.fetch_add (1);
            osWrite ^= 1;
        }
        osActive = false; osLen = 0;
    };

    if (startAt >= 0)
    {
        if (osActive) publish();   // a new note cuts the previous take
        osActive = true; osLen = 0; osQuiet = 0;
    }
    if (! osActive) return;

    auto& buf = osBuf[(size_t) osWrite];
    const int from = jmax (0, startAt);
    const int count = jmin (n - from, cap - osLen);
    for (int c = 0; c < 2; ++c)
        buf.copyFrom (c, osLen, out, jmin (c, chans - 1), from, count);
    osLen += count;

    // stop once every voice has finished and the tail is quiet for 300 ms, or the buffer is full
    const float pk = out.getMagnitude (from, n - from);
    osQuiet = (pk < 0.0003f && bassSynth.uiActiveVoices.load() == 0) ? osQuiet + (n - from) : 0;
    if (osQuiet > (int) (0.3 * sr) || osLen >= cap) publish();
}

bool RipsawAudioProcessor::getLastOneShot (OneShot& o) const
{
    const int idx = osReadyIdx.load(), len = osReadyLen.load();
    if (idx < 0 || len <= 0) return false;
    const auto& src = osBuf[(size_t) idx];
    // trim the silent tail, keep 50 ms, and fade the last 10 ms
    int end = jmin (len, src.getNumSamples());
    while (end > 1 && std::abs (src.getSample (0, end - 1)) < 0.0003f && std::abs (src.getSample (1, end - 1)) < 0.0003f) --end;
    end = jmin (len, end + (int) (0.05 * sr));
    o.audio.setSize (2, jmax (1, end));
    for (int c = 0; c < 2; ++c) o.audio.copyFrom (c, 0, src, c, 0, end);
    const int fade = jmin (end, (int) (0.01 * sr));
    if (fade > 0) o.audio.applyGainRamp (end - fade, fade, 1.0f, 0.0f);
    const float pk = o.audio.getMagnitude (0, end);
    if (pk > 0.98f) o.audio.applyGain (0.98f / pk);   // never export clipped samples
    o.note = osReadyNote.load();
    o.sampleRate = sr;
    return true;
}

String RipsawAudioProcessor::noteName (int midiNote)
{
    return midiNote < 0 ? String ("note") : MidiMessage::getMidiNoteName (midiNote, true, true, 3);
}

void RipsawAudioProcessor::computeModulation (const AudioBuffer<float>& buffer, int numCh, int n, double ppq)
{
    std::array<float, rip::NumModSources> src {};
    src[rip::SrcLfo1] = lfo1Last;
    src[rip::SrcLfo2] = lfo2Last;

    // step sequencer
    {
        const int len = jlimit (1, rip::kSeqSteps, roundToInt (p.seqLen->load()));
        const double beats = rip::kLfoRateBeats[(size_t) jlimit (0, 8, (int) p.seqRate->load())];
        const auto s = (long long) std::floor (ppq / beats);
        const int step = (int) (((s % len) + len) % len);
        const float target = p.seq[(size_t) step]->load();
        const float glide = p.seqGlide->load();
        const float coef = glide <= 0.001f ? 1.0f : 1.0f - std::exp (-(float) n / (glide * glide * 0.4f * (float) sr));
        seqValue += coef * (target - seqValue);
        src[rip::SrcSeq] = seqValue;
        uiSeqStep.store (step);
    }

    // envelope follower on the incoming signal
    {
        float peak = 0.0f;
        for (int ch = 0; ch < numCh; ++ch) peak = jmax (peak, buffer.getMagnitude (ch, 0, n));
        peak = jmin (1.0f, peak * Decibels::decibelsToGain (p.envGain->load()));
        const float ms = peak > envValue ? p.envAtt->load() : p.envRel->load();
        envValue += (1.0f - std::exp (-(float) n / (ms * 0.001f * (float) sr))) * (peak - envValue);
        src[rip::SrcEnv] = envValue;
    }

    // random: a new value on every synced step, optionally smoothed
    {
        const double beats = rip::kLfoRateBeats[(size_t) jlimit (0, 8, (int) p.rndRate->load())];
        const auto cyc = (long long) std::floor (ppq / beats);
        if (cyc != lastRndCycle) { lastRndCycle = cyc; rndTarget = rng.nextFloat() * 2.0f - 1.0f; }
        const float sm = p.rndSmooth->load();
        const float coef = sm <= 0.001f ? 1.0f : 1.0f - std::exp (-(float) n / (sm * sm * 0.5f * (float) sr));
        rndValue += coef * (rndTarget - rndValue);
        src[rip::SrcRandom] = rndValue;
    }

    // LFO 3: slow tempo-synced LFO (up to 4 bars per cycle)
    {
        static const double beats[] { 16.0, 8.0, 4.0, 2.0, 1.0, 0.5, 0.25, 1.0 / 6.0 };
        const double b = beats[jlimit (0, 7, (int) p.lfo3Rate->load())];
        const double pos = ppq / b;
        const auto cyc = (long long) std::floor (pos);
        if (cyc != lfo3Cycle) { lfo3Cycle = cyc; lfo3Random = rng.nextFloat() * 2.0f - 1.0f; }
        src[rip::SrcLfo3] = rip::lfoValue ((float) (pos - (double) cyc), (int) p.lfo3Shape->load(), lfo3Random);
    }

    // Drunk: a smooth random walk at a free rate (not tempo synced)
    {
        const float rate = p.drkRate->load();
        drunkPhase += (double) n * rate / sr;
        while (drunkPhase >= 1.0)
        {
            drunkPhase -= 1.0;
            drunkTarget += p.drkStep->load() * (rng.nextFloat() * 2.0f - 1.0f);
            if (drunkTarget > 1.0f) drunkTarget = 2.0f - drunkTarget;     // bounce off the edges
            if (drunkTarget < -1.0f) drunkTarget = -2.0f - drunkTarget;
        }
        drunkValue += (1.0f - std::exp (-(float) n * rate * 3.0f / (float) sr)) * (drunkTarget - drunkValue);
        src[rip::SrcDrunk] = drunkValue;
    }

    // Draw: 12 drawn envelopes (synced loop, MIDI note or audio hit) and the drawn key curve
    {
        if (const int ver = drawVersion.load (std::memory_order_acquire); ver != drawCacheVersion)
        {
            const SpinLock::ScopedTryLockType tl (customStateLock);
            if (tl.isLocked()) { drawCache = drawState; drawCacheVersion = ver; }
        }

        // audio hit: a fast peak jumping well above the slow average, at most every 70 ms
        float peak = 0.0f;
        for (int ch = 0; ch < numCh; ++ch) peak = jmax (peak, buffer.getMagnitude (ch, 0, n));
        const float sens = p.dwHitSens->load();
        const float dt = (float) n / (float) sr;
        hitSince += dt;
        const bool hit = hitSince > 0.07f && peak > (0.12f - 0.105f * sens) && peak > hitSlow * (2.6f - 1.4f * sens);
        if (hit) { hitSince = 0.0f; uiDrawHits.fetch_add (1, std::memory_order_relaxed); }
        hitSlow += (1.0f - std::exp (-dt / (peak > hitSlow ? 0.03f : 0.25f))) * (peak - hitSlow);

        const double beatsThisChunk = (double) n * blockBpm / 60.0 / sr;
        for (int i = 0; i < rip::kNumDrawEnvs; ++i)
        {
            const int trig = (int) p.dwTrig[(size_t) i]->load();
            const double len = rip::kDrawLenBeats[(size_t) jlimit (0, 7, (int) p.dwLen[(size_t) i]->load())];
            const float sm = p.dwSmooth[(size_t) i]->load();
            const float coef = sm <= 0.001f ? 1.0f : 1.0f - std::exp (-(float) n / (sm * sm * 0.12f * (float) sr));
            const bool fire = (trig == rip::DrawNote && drawNoteTrig) || (trig == rip::DrawHit && hit);
            auto& run = drawRun[(size_t) i];
            src[(size_t) rip::drawSource (i)] = run.advance (drawCache.env[(size_t) i], trig, len, p.dwLoop[(size_t) i]->load() > 0.5f,
                                                             ppq, beatsThisChunk, fire, coef);
            uiDrawPos[(size_t) i].store (run.pos, std::memory_order_relaxed);
        }
        drawNoteTrig = false;
        const float kx = (float) drawLastNote / 127.0f;
        uiKeyCurveX.store (kx, std::memory_order_relaxed);
        src[rip::SrcKeyCurve] = drawCache.key.eval (kx);
    }

    src[rip::SrcGate] = gateEnv;
    src[rip::SrcRiser] = uiRise.load();
    src[rip::SrcDropImpact] = dropStudio.uiImpactEnv.load();
    src[rip::SrcSynEnv2] = bassSynth.uiEnv2.load();
    src[rip::SrcSynEnv3] = bassSynth.uiEnv3.load();
    src[rip::SrcVel] = bassSynth.uiLastVel.load();
    src[rip::SrcKeyTrack] = bassSynth.uiLastKeyNorm.load();
    src[rip::SrcModWheel] = bassSynth.uiModWheel.load();
    src[rip::SrcAftertouch] = bassSynth.uiAftertouch.load();
    src[rip::SrcFilth] = p.mcFilth->load(); src[rip::SrcWub] = p.mcWub->load(); src[rip::SrcSpread] = p.mcSpread->load();
    src[rip::SrcSpace] = p.mcSpace->load(); src[rip::SrcCrush] = p.mcCrush->load(); src[rip::SrcChaos] = p.mcChaos->load();

    // XY Pad Physics / Tempo-Synced Orbit -> SrcPerfX, SrcPerfY
    {
        const float targetX = p.perfX->load(), targetY = p.perfY->load();
        const int phys = (int) p.xyPhysics->load();
        const float dtChunk = (float) n / (float) jmax (1.0, sr);
        if (phys == 0) // Direct
        {
            const float c = 1.0f - std::exp (-dtChunk / 0.004f);
            xyCurrX += c * (targetX - xyCurrX);
            xyCurrY += c * (targetY - xyCurrY);
            xyVelX = xyVelY = 0.0f;
        }
        else if (phys == 1) // Smooth inertia
        {
            const float c = 1.0f - std::exp (-dtChunk / 0.14f);
            xyCurrX += c * (targetX - xyCurrX);
            xyCurrY += c * (targetY - xyCurrY);
            xyVelX = xyVelY = 0.0f;
        }
        else if (phys == 2) // Spring (underdamped response + overshoot)
        {
            const float k = 110.0f, damp = 9.5f;
            xyVelX += (k * (targetX - xyCurrX) - damp * xyVelX) * dtChunk;
            xyVelY += (k * (targetY - xyCurrY) - damp * xyVelY) * dtChunk;
            xyCurrX = jlimit (0.0f, 1.0f, xyCurrX + xyVelX * dtChunk);
            xyCurrY = jlimit (0.0f, 1.0f, xyCurrY + xyVelY * dtChunk);
        }
        else // Orbit (tempo-synced)
        {
            static const double orbitBeats[] { 16.0, 8.0, 4.0, 2.0, 1.0, 0.5 };
            const double beats = orbitBeats[jlimit (0, 5, (int) p.xyOrbitRate->load())];
            const double ang = rip::kTwoPi * (ppq / beats);
            const float ox = jlimit (0.0f, 1.0f, targetX + 0.34f * (float) std::cos (ang));
            const float oy = jlimit (0.0f, 1.0f, targetY + 0.34f * (float) std::sin (ang));
            const float c = 1.0f - std::exp (-dtChunk / 0.008f);
            xyCurrX += c * (ox - xyCurrX);
            xyCurrY += c * (oy - xyCurrY);
            xyVelX = xyVelY = 0.0f;
        }
        uiPerfX.store (xyCurrX, std::memory_order_relaxed);
        uiPerfY.store (xyCurrY, std::memory_order_relaxed);
        src[rip::SrcPerfX] = xyCurrX;
        src[rip::SrcPerfY] = xyCurrY;
    }

    for (size_t s = 0; s < src.size(); ++s) uiModSrc[s].store (src[s]);

    // sum every slot's contribution (12-slot Mod Matrix + Custom Macro/XY Mapper)
    std::array<float, rip::kNumModDests> offset {};
    std::array<bool, rip::kNumModDests> active {};
    for (int i = 0; i < rip::kModSlots; ++i)
    {
        const int s = (int) p.mSrc[(size_t) i]->load(), d = (int) p.mDst[(size_t) i]->load() - 1;
        const float amt = p.mAmt[(size_t) i]->load();
        if (s <= 0 || s >= rip::NumModSources || d < 0 || d >= rip::kNumModDests || amt == 0.0f) continue;
        offset[(size_t) d] += amt * src[(size_t) s];
        active[(size_t) d] = true;
    }

    rip::CustomMacroState cmSnap;
    { const SpinLock::ScopedLockType sl (customStateLock); cmSnap = customMacros; }
    const float bankSrc[rip::CustomMacroState::kNumPerfBanks] {
        src[rip::SrcFilth], src[rip::SrcWub], src[rip::SrcSpread], src[rip::SrcSpace],
        src[rip::SrcCrush], src[rip::SrcChaos], xyCurrX, xyCurrY
    };
    for (int b = 0; b < rip::CustomMacroState::kNumPerfBanks; ++b)
    {
        for (const auto& t : cmSnap.targets[(size_t) b])
        {
            if (! t.isActive()) continue;
            offset[(size_t) t.destIdx] += t.eval (bankSrc[b]);
            active[(size_t) t.destIdx] = true;
        }
    }

    for (int d = 0; d < rip::kNumModDests; ++d)
    {
        const float raw = destRaw[(size_t) d]->load();
        if (! active[(size_t) d])
        {
            modv[(size_t) d] = raw;
            uiModNorm[(size_t) d].store (-1.0f);
            continue;
        }
        const float v01 = jlimit (0.0f, 1.0f, destParam[(size_t) d]->convertTo0to1 (raw) + offset[(size_t) d]);
        modv[(size_t) d] = destParam[(size_t) d]->convertFrom0to1 (v01);
        uiModNorm[(size_t) d].store (v01);
    }
}

void RipsawAudioProcessor::processChunk (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals noDenormals;
   #if JucePlugin_IsSynth
    const int numCh = jmin (getMainBusNumOutputChannels(), 2);
   #else
    const int numCh = jmin (getMainBusNumInputChannels(), 2);
   #endif
    const int n = buffer.getNumSamples();
    for (int c = numCh; c < getTotalNumOutputChannels(); ++c)
        buffer.clear (c, 0, n);
    if (numCh == 0 || n == 0) return;

    // Lock-free MIDI CC Learn & Playback (writes atomics only; message thread applies APVTS)
    for (const auto meta : midi)
    {
        const auto msg = meta.getMessage();
        if (! msg.isController()) continue;
        const int ccNum = msg.getControllerNumber();
        const float ccVal = jlimit (0.0f, 1.0f, (float) msg.getControllerValue() / 127.0f);
        const int learn = midiLearnSlot.load (std::memory_order_relaxed);
        if (learn >= 0 && learn < rip::CustomMacroState::kNumCcSlots)
        {
            midiCcAtomics[(size_t) learn].store (ccNum, std::memory_order_relaxed);
            lastLearnedSlot.store (learn, std::memory_order_relaxed);
            lastLearnedCc.store (ccNum, std::memory_order_relaxed);
            midiLearnSlot.store (-1, std::memory_order_relaxed);
            midiPending.store (true, std::memory_order_relaxed);
            triggerAsyncUpdate();
        }
        else
        {
            for (int sl = 0; sl < rip::CustomMacroState::kNumCcSlots; ++sl)
            {
                if (midiCcAtomics[(size_t) sl].load (std::memory_order_relaxed) == ccNum)
                {
                    pendingCcValue[(size_t) sl].store (ccVal, std::memory_order_relaxed);
                    pendingCcDirty[(size_t) sl].store (true, std::memory_order_relaxed);
                    midiPending.store (true, std::memory_order_relaxed);
                    triggerAsyncUpdate();
                }
            }
        }
    }

    // Watch DAW automation on Morph controls
    if (! applyingMorphOrUndo.load (std::memory_order_relaxed))
    {
        const int mm = (int) p.morphMode->load();
        const float mab = p.morphAB->load(), mx = p.morphX->load(), my = p.morphY->load();
        if (mm > 0 && (mm != lastMorphMode || std::abs (mab - lastMorphAB) > 1e-4f
                       || std::abs (mx - lastMorphX) > 1e-4f || std::abs (my - lastMorphY) > 1e-4f))
        {
            lastMorphMode = mm; lastMorphAB = mab; lastMorphX = mx; lastMorphY = my;
            morphDirty.store (true, std::memory_order_relaxed);
            triggerAsyncUpdate();
        }
        else if (mm == 0)
        {
            lastMorphMode = 0;
        }
    }

    // optional sidechain input (mono sum), used by SUPPRESS and Audio-In FM/Filters
    const float* scPtr = nullptr;
    const float *scL = nullptr, *scR = nullptr;
    int scChans = 0;
   #if JucePlugin_IsSynth
    constexpr int scBusIdx = 0;
   #else
    constexpr int scBusIdx = 1;
   #endif
    if (getBusCount (true) > scBusIdx && n <= (int) scBlock.size())
    {
        auto scBuf = getBusBuffer (buffer, true, scBusIdx);
        scChans = scBuf.getNumChannels();
        if (scChans > 0)
        {
            scL = scBuf.getReadPointer (0);
            scR = scChans > 1 ? scBuf.getReadPointer (1) : scL;
            for (int i = 0; i < n; ++i)
            {
                float v = 0.0f;
                for (int c = 0; c < scChans; ++c) v += scBuf.getReadPointer (c)[i];
                scBlock[(size_t) i] = v / (float) scChans;
            }
            scPtr = scBlock.data();
        }
    }

    const auto fsr = (float) sr;

    //--------------------------------------------------------------------------
    // Host tempo sync
    double bpm = blockBpm, ppq = freeRunPpq;
    const bool transportRunning = blockHasHost ? blockPlaying : true; // no playhead (standalone) counts as running
    const double ppqPerSample = bpm / 60.0 / sr;
    if (blockPpqValid) ppq = blockPpq + (double) chunkStart * ppqPerSample;
    const double ppqBlockStart = ppq;
    uiBpm.store (bpm);

    // note-ons in this slice retrigger MIDI-triggered Draw envelopes and move the key curve
    for (const auto meta : midi)
    {
        const auto msg = meta.getMessage();
        if (msg.isNoteOn()) { drawNoteTrig = true; drawLastNote = msg.getNoteNumber(); }
    }

    // modulation matrix for this slice
    computeModulation (buffer, numCh, n, ppq);

    //--------------------------------------------------------------------------
    // Snapshot parameters
    const float mix = modv[34];
    const bool clipOn = p.clip->load() > 0.5f;

    // Macros: built-in offsets layered on top of the knobs they control (can be bypassed per-macro)
    std::array<bool, 6> bi {};
    { const SpinLock::ScopedLockType sl (customStateLock); bi = macroBuiltIn; }
    const float mcFilth  = bi[0] ? p.mcFilth->load()  : 0.0f;
    const float mcWub    = bi[1] ? p.mcWub->load()    : 0.0f;
    const float mcSpread = bi[2] ? p.mcSpread->load() : 0.0f;
    const float mcSpace  = bi[3] ? p.mcSpace->load()  : 0.0f;
    const float mcCrush  = bi[4] ? p.mcCrush->load()  : 0.0f;
    const float mcChaos  = bi[5] ? p.mcChaos->load()  : 0.0f;
    inGainSm.setTargetValue (Decibels::decibelsToGain (p.inGain->load()));
    outGainSm.setTargetValue (Decibels::decibelsToGain (modv[35]));
    widthSm.setTargetValue (jmin (2.0f, modv[33] + mcSpread));
    const bool subActive = p.subOn->load() > 0.5f && n <= (int) subBlock.size();

    const int lfoRateIdx = jlimit (0, (int) rip::kLfoRateBeats.size() - 1, (int) p.lfoRate->load());
    const int lfoShape = (int) p.lfoShape->load();
    const int wubPattern = jlimit (0, (int) rip::kWubPatterns.size(), (int) p.lfoPattern->load());
    const double lfoPhaseOffset = (double) p.lfoPhase->load();
    lfoSmoother.setTimeMs (p.lfoSmooth->load(), fsr);
    const float lfoDepth = jmin (1.5f, p.lfoDepth->load() * (1.0f + 0.5f * mcWub)), lfoChaos = jmin (1.0f, p.lfoChaos->load() + mcChaos);
    const float lfoSkewExp = std::exp2 (-1.6f * p.lfoSkew->load());
    const float crunch = jlimit (-1.0f, 1.0f, modv[1] + 0.5f * mcFilth);
    const float combSpread = jmin (1.0f, p.combSpread->load() + mcSpread) * 0.035f;
    const float fmtShift = std::exp2 (modv[12] / 12.0f);
    const double phsSpread = 0.5 * (double) p.phsSpread->load();
    const float gateSwing = p.gateSwing->load() * 0.6f, gateVary = jmin (1.0f, p.gateVary->load() + mcChaos);
    // GunSmith (layered)
    const bool gsOn = p.gsOn->load() > 0.5f;
    const int gsTrig = (int) p.gsTrig->load();
    rip::GunParams gun = getGunParams();
    gun.level = modv[23];
    gun.reso  = modv[92];
    gun.sub   = modv[93];
    const float gsPitch = gun.pitch;

    // Disperse / second comb / Bass FX V3 snapshots
    const bool dspOn = p.dspOn->load() > 0.5f;
    const int dspStages = jlimit (0, rip::Disperser::maxStages, roundToInt (modv[5]));
    const float dspFreq = modv[6], dspPinch = p.dspPinch->load(), dspLfo = p.dspLfo->load();
    const float dspSpread = p.dspSpread->load(), dspFb = modv[83];
    const float comb2Freq = modv[8], comb2Mix = p.comb2Mix->load(), comb2Fb = modv[84];
    const bool combKeyTrack = p.combKeyTrack->load() > 0.5f;
    const int fmtBank = jlimit (0, 4, (int) p.fmtBank->load());
    const float distSplit = modv[82];
    const float ottLowHz = p.ottLowHz->load();
    const float ottHighHz = jmax (ottLowHz * 1.5f, p.ottHighHz->load());
    const float ottLowGain = modv[85], ottMidGain = p.ottMidGain->load(), ottHighGain = modv[86], ottClip = modv[87];

    const bool manualFire = fireRequest.exchange (false);

    // MIDI note-ons (used by Synth AND when GunSmith, Drums, or Drop Studio trigger via MIDI)
    int midiPos[32] {}, midiNote[32] {};
    float midiHz[32] {}, midiVel[32] {};
    int numMidi = 0, midiIdx = 0, drMidiIdx = 0;
    for (const auto meta : midi)
    {
        const auto msg = meta.getMessage();
        if (msg.isNoteOn() && numMidi < 32)
        {
            midiPos[numMidi] = meta.samplePosition;
            midiNote[numMidi] = msg.getNoteNumber();
            midiHz[numMidi] = (float) MidiMessage::getMidiNoteInHertz (msg.getNoteNumber());
            midiVel[numMidi] = 0.4f + 0.6f * msg.getFloatVelocity();
            lastMidiHz = midiHz[numMidi];
            ++numMidi;
        }
    }

    rip::SynthParams synP = getSynthParams();
    synP.oscA.pos   = modv[60]; synP.oscA.warp = modv[61]; synP.oscA.level = modv[62];
    synP.oscB.pos   = modv[63]; synP.oscB.warp = modv[64]; synP.oscB.level = modv[65];
    synP.subLvl     = modv[66]; synP.nzLvl     = modv[67];
    synP.fA.cut     = modv[68]; synP.fA.res    = modv[69];
    synP.fB.cut     = modv[70]; synP.fB.res    = modv[71];
    synP.oscA.phaseStart = modv[88]; synP.oscB.phaseStart = modv[89];
    synP.fA.drive = modv[90]; synP.fB.mix = modv[91];
    const bool synSubDirActive = synP.on && synP.subOn && synP.subDirect && n <= (int) synSubDir.size();

    rip::DropStudioParams studioParams = getDropStudioParams();
    studioParams.intensity = modv[54];
    studioParams.toneLvl   = modv[55];
    studioParams.tonePulse = modv[56];
    studioParams.noiseLvl  = modv[57];
    studioParams.rollLvl   = modv[58];
    studioParams.fxHp      = modv[59];
    studioParams.toneGate  = modv[94];
    studioParams.impPump   = modv[95];
    studioParams.dropSndOn    = p.dsDropSndOn->load() > 0.5f;
    studioParams.dropSndMode  = (int) p.dsDropSndMode->load();
    studioParams.dropSndLvl   = modv[97];
    studioParams.dropSndPitch = p.dsDropSndPitch->load();
    const float studioPitchSt = dropStudio.uiPitchSt.load();

    // Drop Tools
    const bool dtOn = p.dtOn->load() > 0.5f;
    const float dtSlam = Decibels::decibelsToGain (p.dtSlam->load() + 9.0f * mcCrush);
    const float dtSub = p.dtSub->load() * 4.0f, dtDuck = p.dtDuck->load();
    const bool dtSubOk = dtOn && dtSub > 0.0f && n <= (int) dtSubBlock.size();
    if (dtOn)
    {
        eqBody.setPeak (140.0f, 0.9f, p.dtBody->load(), fsr);
        eqGrowl.setPeak (1200.0f, 0.8f, p.dtGrowl->load(), fsr);
        eqFizz.setHighShelf (6000.0f, p.dtFizz->load(), fsr);
    }
    const float dtOct = p.dtOct->load(), dtWeight = p.dtWeight->load(), dtThump = p.dtThump->load();
    const bool heavyOn = dtOn && (dtOct > 0.0f || dtWeight > 0.0f || dtThump > 0.0f);
    if (heavyOn)
    {
        const float focus = p.dtFocus->load();
        heavyLow.set (focus, 0.707f, fsr);
        heavyOctA.set (focus * 0.6f, 0.6f, fsr);
        heavyOctB.set (focus * 0.6f, 0.6f, fsr);
    }
    const float hvA = std::exp (-1.0f / (0.002f * fsr)), hvR = std::exp (-1.0f / (0.06f * fsr));
    const float hvFastR = std::exp (-1.0f / (0.03f * fsr)), hvSlowA = std::exp (-1.0f / (0.025f * fsr));
    const float slamRel = std::exp (-1.0f / (0.06f * fsr));

    // Spectral + Colour Bass engines: dynamically report STFT latency only while active
    rip::ColourParams cbP = getColourParams();
    cbP.mix         = modv[72];
    cbP.blend       = modv[73];
    cbP.specSnap    = modv[74];
    cbP.specTilt    = modv[75];
    cbP.specShimmer = modv[76];
    cbP.modalReso   = modv[77];
    cbP.modalInharm = modv[78];
    cbP.stereo      = modv[79];
    cbP.prismDepth  = modv[80];
    cbP.shWash      = modv[81];
    const bool cbSpecActive = rip::ColourEngine::usesSpectral (cbP);
    const int cbLatency = cbSpecActive ? rip::ColourEngine::N : 0;
    const int preSubLatency = osLatency + (cbP.route == 0 ? cbLatency : 0);

    rip::SpectralEngine::Settings spec;
    spec.freakOn = p.fkOn->load() > 0.5f;
    spec.smearOn = p.dnOn->load() > 0.5f;
    spec.supOn = p.flOn->load() > 0.5f;
    const bool specOn = spec.freakOn || spec.smearOn || spec.supOn;
    {
        const int wanted = osLatency + cbLatency + (specOn ? rip::SpectralEngine::N : 0);
        if (wanted != latencySamples)
        {
            const bool hadCbSpec = latencySamples > osLatency + (specOn ? rip::SpectralEngine::N : 0);
            latencySamples = wanted;
            dryWet.setWetLatency ((float) latencySamples);
            hostLatency.store (latencySamples);
            triggerAsyncUpdate();
            if (specOn) spectral.reset();
            if (cbSpecActive && ! hadCbSpec) colourEngine.reset();
        }
    }

    // Pitch bend
    const bool pbOn = p.pbOn->load() > 0.5f;
    const int pbMode = (int) p.pbMode->load();
    const double pbBeats = rip::kLfoRateBeats[(size_t) jlimit (0, (int) rip::kLfoRateBeats.size() - 1, (int) p.pbRate->load())];
    const float pbBend = modv[24], pbTime = p.pbTime->load(), pbCurve = p.pbCurve->load(), pbMix = p.pbMix->load();

    // Tape
    const bool tpOn = p.tpOn->load() > 0.5f;
    const float tpWarble = modv[29], tpFlutter = p.tpFlutter->load(), tpHiss = p.tpHiss->load();
    const float tpDrive = 1.0f + p.tpDrive->load() * 5.0f;
    const float tpLpCoef = std::exp (-rip::kTwoPi * (18000.0f * std::pow (0.17f, p.tpAge->load())) / fsr);

    // Riser
    const bool riseOn = p.riseOn->load() > 0.5f;
    const float riseAmt = modv[32], riseNoise = p.riseNoise->load(), riseTone = p.riseTone->load();
    const float riseFilter = p.riseFilter->load(), riseStutter = p.riseStutter->load();
    static const double riseBarTable[] { 0.0, 1.0, 2.0, 4.0, 8.0, 16.0 };
    const double riseBars = riseBarTable[jlimit (0, 5, (int) p.riseAuto->load())];
    const float riseCurve = p.riseCurve->load(), riseImpact = p.riseImpact->load();
    const float impBoomCoef = std::exp (-1.0f / (0.9f * fsr)), impCrashCoef = std::exp (-1.0f / (1.8f * fsr));
    float riseUi = 0.0f;

    // riser progress for this slice (the main loop works it out per sample too)
    float riseChunk = 0.0f;
    if (riseOn)
    {
        float prog = 1.0f;
        if (riseBars > 0.0)
        {
            const double pos = ppqBlockStart / (4.0 * riseBars);
            prog = (float) (pos - std::floor (pos));
        }
        riseChunk = riseBars > 0.0 ? (riseAmt <= 0.0f ? prog : riseAmt * prog) : riseAmt;
        riseChunk = std::pow (jlimit (0.0f, 1.0f, riseChunk), riseCurve);
    }
    const float risePitchSt = riseOn ? p.risePitch->load() * riseChunk : 0.0f;
    const float m2Drive = p.m2Drive->load(), m2Cutoff = p.m2Cutoff->load(), m2Comb = p.m2Comb->load();
    const float m2Vowel = p.m2Vowel->load(), m2Vol = p.m2Vol->load();

    // LFO 2 for this block
    const int mod2Count = jmin (n, (int) mod2Block.size());
    {
        const int shape2 = (int) p.lfo2Shape->load();
        const double beats2 = rip::kLfoRateBeats[(size_t) jlimit (0, (int) rip::kLfoRateBeats.size() - 1, (int) p.lfo2Rate->load())];
        double q = ppq;
        for (int i = 0; i < mod2Count; ++i)
        {
            const double cyc = q / beats2;
            const float ph = (float) (cyc - std::floor (cyc));
            if (ph < lastLfo2Phase) sh2Value = rng.nextFloat() * 2.0f - 1.0f;
            lastLfo2Phase = ph;
            mod2Block[(size_t) i] = rip::lfoValue (ph, shape2, sh2Value);
            q += ppqPerSample;
        }
    }
    auto mod2At = [this, mod2Count] (int i) { return i < mod2Count ? mod2Block[(size_t) i] : 0.0f; };

    const bool distOn = p.distOn->load() > 0.5f;
    const int distMode = (int) p.distMode->load();
    const float driveDb = jmin (48.0f, modv[0] + 18.0f * mcFilth);
    const float drive = Decibels::decibelsToGain (driveDb);
    const float bias = modv[2];
    const float distMix = modv[4];
    const float distTone = modv[3];

    const bool combOn = p.combOn->load() > 0.5f;
    const float combFreq = jlimit (30.0f, 2000.0f, combKeyTrack ? lastMidiHz : modv[7]), combFb = modv[9];
    const float combDamp = p.combDamp->load() * 0.95f, combLfo = p.combLfo->load(), combMix = modv[10];

    const bool fmtOn = p.fmtOn->load() > 0.5f;
    const float fmtVowel = modv[11], fmtLfo = p.fmtLfo->load();
    const float fmtQ = 3.0f + p.fmtReso->load() * 22.0f, fmtMix = modv[13];

    const bool filtOn = p.filtOn->load() > 0.5f;
    const int filtType = (int) p.filtType->load();
    const float cutoff = modv[14];
    const float filtQ = 0.5f * std::pow (40.0f, jmin (1.0f, modv[15] + 0.25f * mcWub));
    const float filtLfo = jlimit (-1.0f, 1.0f, p.filtLfo->load() * (1.0f + 0.5f * mcWub)), filtEnvAmt = p.filtEnv->load();
    const float filtDrive = Decibels::decibelsToGain (modv[16]);
    const float fEnvA = std::exp (-1.0f / (0.002f * fsr)), fEnvR = std::exp (-1.0f / (0.08f * fsr));

    const bool phsOn = p.phsOn->load() > 0.5f;
    const int phsMode = (int) p.phsMode->load();
    const float phsDepth = p.phsDepth->load(), phsFb = modv[18], phsCentre = modv[17];
    const float phsLfo = p.phsLfo->load(), phsMix = modv[19];
    const double phsInc = (double) p.phsRate->load() / sr;

    const bool ottOn = p.ottOn->load() > 0.5f;
    const float ottDepth = jmin (1.0f, modv[20] + mcCrush), ottDown = p.ottDown->load(), ottUp = p.ottUp->load();
    const float ottTime = p.ottTime->load();
    const float ottAtt = std::exp (-1.0f / (0.003f * ottTime * fsr));
    const float ottRel = std::exp (-1.0f / (0.090f * ottTime * fsr));
    if (ottOn)
    {
        xLowLP.setCutoffFrequency (ottLowHz);   xLowHP.setCutoffFrequency (ottLowHz);
        xHighLP.setCutoffFrequency (ottHighHz); xHighHP.setCutoffFrequency (ottHighHz);
        xLowAP.setCutoffFrequency (ottHighHz);
    }

    const bool gateOn = p.gateOn->load() > 0.5f;
    const int patternIdx = (int) p.gatePattern->load();
    const bool randomGate = patternIdx == (int) rip::kGatePatterns.size();
    const bool customGateOn = patternIdx >= (int) rip::kGatePatterns.size() + 1;
    const int gateRateIdx = jlimit (0, (int) rip::kGateRateBeats.size() - 1, (int) p.gateRate->load());
    const double stepBeats = rip::kGateRateBeats[(size_t) gateRateIdx];
    const float gateLen = modv[21];
    const float gAtt = std::exp (-1.0f / (p.gateAtt->load() * 0.001f * fsr));
    const float gRel = std::exp (-1.0f / (p.gateRel->load() * 0.001f * fsr));
    const float punch = modv[22], gateDepth = p.gateDepth->load();
    const float pFastA = std::exp (-1.0f / (0.0005f * fsr)), pFastR = std::exp (-1.0f / (0.03f * fsr));
    const float pSlowA = std::exp (-1.0f / (0.02f * fsr)),   pSlowR = std::exp (-1.0f / (0.03f * fsr));

    rip::CustomLfoCurve customLfoCopy;
    rip::CustomGateGrid customGateCopy;
    if (lfoShape == rip::CustomLfo || customGateOn)
    {
        const SpinLock::ScopedLockType sl (customStateLock);
        customLfoCopy = customLfo;
        customGateCopy = customGate;
    }

    //--------------------------------------------------------------------------
    dsp::AudioBlock<float> block (buffer);
    auto io = block.getSubsetChannelBlock (0, (size_t) numCh);
    float* ch[2] { buffer.getWritePointer (0), numCh > 1 ? buffer.getWritePointer (1) : nullptr };

    // Bass Synth injection (or Sidechain cleanup on Synth builds) before dry/wet split
    if (synP.on && n <= (int) synBufL.size())
    {
        for (int i = 0; i < n; ++i)
        {
           #if JucePlugin_IsSynth
            synExtL[(size_t) i] = scL != nullptr ? scL[i] : 0.0f;
            synExtR[(size_t) i] = scR != nullptr ? scR[i] : 0.0f;
           #else
            synExtL[(size_t) i] = ch[0][i];
            synExtR[(size_t) i] = numCh > 1 ? ch[1][i] : ch[0][i];
           #endif
        }
        bassSynth.process (synBufL.data(), synBufR.data(), synSubDir.data(),
                           synExtL.data(), synExtR.data(), n, synP, midi);
        for (int i = 0; i < n; ++i)
        {
            ch[0][i] = synBufL[(size_t) i] + synExtL[(size_t) i] * synP.inBlend;
            if (numCh > 1) ch[1][i] = synBufR[(size_t) i] + synExtR[(size_t) i] * synP.inBlend;
        }
    }
    else
    {
       #if JucePlugin_IsSynth
        for (int c = 0; c < numCh; ++c)
            juce::FloatVectorOperations::clear (ch[c], n);
       #endif
        if (n <= (int) synSubDir.size()) std::fill (synSubDir.begin(), synSubDir.begin() + n, 0.0f);
    }
    colourEngine.handleMidi (midi);
    midi.clear();

    dryWet.setWetMixProportion (mix);
    dryWet.pushDrySamples (io);

    // Input gain + input meter
    {
        float peak[2] {};
        for (int i = 0; i < n; ++i)
        {
            const float g = inGainSm.getNextValue();
            for (int c = 0; c < numCh; ++c)
            {
                ch[c][i] *= g;
                peak[c] = jmax (peak[c], std::abs (ch[c][i]));
            }
        }
        uiInPeak[0].store (chunkFirst ? peak[0] : jmax (uiInPeak[0].load(), peak[0]));
        uiInPeak[1].store (chunkFirst ? (numCh > 1 ? peak[1] : peak[0]) : jmax (uiInPeak[1].load(), numCh > 1 ? peak[1] : peak[0]));
    }

    // Pitch bend: first in the chain, so everything after it follows the bend (plus the riser's climb)
    if (pbOn || risePitchSt > 0.001f || studioPitchSt > 0.001f || std::abs (pbSmooth) > 0.01f)
    {
        const float glide = 1.0f - std::exp (-1.0f / ((pbMode == 6 ? 0.01f + pbTime * 0.2f : 0.003f) * fsr));
        const float envStep = (float) (ppqPerSample / jmax (0.01, (double) pbTime * pbBeats));
        for (int i = 0; i < n; ++i)
        {
            const double cyc = (ppqBlockStart + (double) i * ppqPerSample) / pbBeats;
            const double cycFloor = std::floor (cyc);
            const float c = (float) (cyc - cycFloor);
            float st = 0.0f;
            switch (pbMode)
            {
                case 0: st = pbBend; break;                                                        // static shift
                case 1: { const float t = c / pbTime; st = t < 1.0f ? pbBend * std::pow (1.0f - t, pbCurve) : 0.0f; break; }   // bend in
                case 2: { const float t = (c - (1.0f - pbTime)) / pbTime; st = t > 0.0f ? pbBend * std::pow (t, pbCurve) : 0.0f; break; } // dive out
                case 3: st = pbBend * std::pow (std::sin (rip::kPi * c), pbCurve); break;          // up and back
                case 4:                                                                            // every new note bends in
                {
                    float lvl = std::abs (ch[0][i]);
                    if (numCh > 1) lvl = jmax (lvl, std::abs (ch[1][i]));
                    pbFast = lvl + (lvl > pbFast ? 0.0f : 0.9993f) * (pbFast - lvl);
                    pbSlow = lvl + (lvl > pbSlow ? 0.999f : 0.9993f) * (pbSlow - lvl);
                    if (pbHold > 0) --pbHold;
                    else if (pbFast > pbSlow * 2.2f + 0.05f) { pbEnv = 1.0f; pbHold = (int) (0.08f * fsr); }
                    pbEnv = jmax (0.0f, pbEnv - envStep);
                    st = pbBend * std::pow (pbEnv, pbCurve);
                    break;
                }
                case 5: st = pbBend * mod2At (i); break;                                           // follows LFO 2
                default:                                                                           // a new random step each cycle
                {
                    const auto idx = (long long) cycFloor;
                    if (idx != pbLastCycle) { pbLastCycle = idx; pbTarget = std::round (pbBend * (rng.nextFloat() * 2.0f - 1.0f)); }
                    st = pbTarget;
                    break;
                }
            }
            if (! pbOn) st = 0.0f;
            st += risePitchSt + studioPitchSt;
            pbSmooth += glide * (st - pbSmooth);
            pbWet += 0.002f * ((std::abs (pbSmooth) > 0.02f ? 1.0f : 0.0f) - pbWet);   // fade the shifter out when there is no bend
            const float ratio = std::exp2 (pbSmooth / 12.0f);
            const float wet = (pbOn ? pbMix : 1.0f) * pbWet;
            for (int cc = 0; cc < numCh; ++cc)
            {
                const float y = pitch[(size_t) cc].process (ch[cc][i], ratio);
                ch[cc][i] += wet * (y - ch[cc][i]);
            }
        }
    }

    // Drop Tools sub reinforce: clean mono lows taken from the input, time-aligned with the chain
    if (dtSubOk)
    {
        for (int i = 0; i < n; ++i)
        {
            const float monoIn = numCh > 1 ? 0.5f * (ch[0][i] + ch[1][i]) : ch[0][i];
            dtSubDelay[(size_t) dtSubWrite] = dtSubLP.processSample (0, monoIn);
            dtSubBlock[(size_t) i] = dtSubDelay[(size_t) ((dtSubWrite - latencySamples) & 8191)];
            dtSubWrite = (dtSubWrite + 1) & 8191;
        }
    }

    //--------------------------------------------------------------------------
    // Sub keeper: split off clean mono lows, delay them by the pre-OTT chain latency
    if (subActive)
    {
        subSplit.setCutoffFrequency (p.subFreq->load());
        for (int i = 0; i < n; ++i)
        {
            float lowSum = 0.0f;
            for (int c = 0; c < numCh; ++c)
            {
                float lo, hi;
                subSplit.processSample (c, ch[c][i], lo, hi);
                ch[c][i] = hi;
                lowSum += lo;
            }
            subDelay[(size_t) subDelayWrite] = lowSum / (float) numCh;
            subBlock[(size_t) i] = subDelay[(size_t) ((subDelayWrite - preSubLatency) & 8191)];
            subDelayWrite = (subDelayWrite + 1) & 8191;
        }
    }

    //--------------------------------------------------------------------------
    // Drum synthesis & split routing: drums with ToFX inject before Distortion; dry drums wait until post-Space
    if (p.drOn->load() > 0.5f && n <= (int) drumFxSend[0].size())
    {
        rip::DrumParams dp[rip::kNumDrums];
        bool on[rip::kNumDrums];
        int pat[rip::kNumDrums];
        for (int d = 0; d < rip::kNumDrums; ++d)
        {
            dp[d] = getDrumParams (d);
            on[d] = p.drOnX[d]->load() > 0.5f;
            pat[d] = (int) p.drPat[d]->load();
        }
        const int trigMode = (int) p.drTrigMode->load();
        const float swingSplit = 1.0f + p.drSwing->load() * 0.6f;
        const bool customSeqOn = p.drCustomSeq->load() > 0.5f;
        rip::DrumSeqGrid seqCopy;
        if (customSeqOn)
        {
            const SpinLock::ScopedLockType sl (customStateLock);
            seqCopy = drumSeq;
        }
        const float duckA = std::exp (-1.0f / (0.001f * fsr));
        const float duckR = std::exp (-1.0f / (0.110f * fsr));
        int curUiStep = -1;

        for (int i = 0; i < n; ++i)
        {
            bool trig[rip::kNumDrums] {};
            float tVel[rip::kNumDrums];
            std::fill (std::begin (tVel), std::end (tVel), 1.0f);

            const double q = ppqBlockStart + (double) i * ppqPerSample;
            const double pairs = q / 0.5;
            const double pairFloor = std::floor (pairs);
            const float pairPos = (float) (pairs - pairFloor) * 2.0f;
            const bool second = pairPos >= swingSplit;
            const float frac = second ? (pairPos - swingSplit) / (2.0f - swingSplit) : pairPos / swingSplit;
            const auto stepAbs = (long long) pairFloor * 2 + (second ? 1 : 0);
            const int curStep = (int) (((stepAbs % 16) + 16) % 16);
            curUiStep = curStep;

            const auto subDiv12 = stepAbs * 12 + (long long) jlimit (0, 11, (int) (frac * 12.0f));
            const bool newStep = stepAbs != lastDrumStep;
            const bool newSub = subDiv12 != lastDrumSubDiv;
            if (newStep) lastDrumStep = stepAbs;
            if (newSub) lastDrumSubDiv = subDiv12;

            if ((trigMode == 0 || trigMode == 2) && transportRunning)
            {
                if (customSeqOn && newSub)
                {
                    const int subPhase = (int) (((subDiv12 % 12) + 12) % 12);
                    for (int d = 0; d < rip::kNumDrums; ++d)
                    {
                        if (! on[d]) continue;
                        const auto& st = seqCopy.steps[(size_t) d][(size_t) curStep];
                        if (st.vel == 0) continue;
                        const int r = jlimit (1, 4, (int) st.ratchet);
                        const int stride = 12 / r;
                        if ((subPhase % stride) == 0)
                        {
                            if (st.prob >= 100 || rng.nextInt (100) < (int) st.prob)
                            {
                                trig[d] = true;
                                tVel[d] = (float) st.vel / 127.0f;
                            }
                        }
                    }
                }
                else if (! customSeqOn && newStep)
                {
                    for (int d = 0; d < rip::kNumDrums; ++d)
                        if (on[d] && rip::drumStep (d, pat[d], curStep))
                            trig[d] = true;
                }
            }

            if (trigMode == 1 || trigMode == 2)
            {
                while (drMidiIdx < numMidi && midiPos[drMidiIdx] <= i)
                {
                    const int d = midiNote[drMidiIdx] - 36; // C1..F1 (36..41)
                    if (isPositiveAndBelow (d, rip::kNumDrums) && on[d])
                    {
                        trig[d] = true;
                        tVel[d] = midiVel[drMidiIdx];
                    }
                    ++drMidiIdx;
                }
            }

            for (int d = 0; d < rip::kNumDrums; ++d)
            {
                if (! trig[d]) continue;
                if (dp[d].choke)
                    for (int o = 0; o < rip::kNumDrums; ++o)
                        if (o != d && dp[o].choke) drums[(size_t) o].chokeStop();
                drums[(size_t) d].trigger (tVel[d], dp[d].choke);
            }

            const float nz = rng.nextFloat() * 2.0f - 1.0f;
            float fxL = 0.0f, fxR = 0.0f, dryL = 0.0f, dryR = 0.0f, duckSig = 0.0f;
            for (int d = 0; d < rip::kNumDrums; ++d)
            {
                const float s = drums[(size_t) d].tick (dp[d], fsr, nz);
                if (d <= 1) duckSig = jmax (duckSig, std::abs (s));
                const float pL = 1.0f - jmax (0.0f, dp[d].pan);
                const float pR = 1.0f + jmin (0.0f, dp[d].pan);
                if (dp[d].toFx) { fxL += s * pL; fxR += s * pR; }
                else            { dryL += s * pL; dryR += s * pR; }
            }
            drumDuckEnv = duckSig + (duckSig > drumDuckEnv ? duckA : duckR) * (drumDuckEnv - duckSig);
            drumFxSend[0][(size_t) i] = fxL; drumFxSend[1][(size_t) i] = fxR;
            drumDry[0][(size_t) i]    = dryL; drumDry[1][(size_t) i]   = dryR;
            ch[0][i] += fxL;
            if (numCh > 1) ch[1][i] += fxR;
        }
        uiDrumStep.store (curUiStep);
    }
    else
    {
        drumDuckEnv *= std::exp (-(float) n / (0.110f * fsr));
        uiDrumStep.store (-1);
    }

    //--------------------------------------------------------------------------
    // Stage 1: Distortion (4x oversampled). Always run through the oversampler so latency is constant.
    {
        auto up = oversampler->processSamplesUp (io);
        if (distOn)
        {
            const int osFactor = (int) oversampler->getOversamplingFactor();
            const float norm = jlimit (0.0f, 1.0f, driveDb / 48.0f);
            const float levels = std::pow (2.0f, 12.0f - norm * 10.0f); // 12 bits -> 2 bits
            const int holdLen = osFactor * (1 + (int) (norm * 15.0f));  // sample-rate reduction
            const float makeup = distMode == rip::Bitcrush ? 1.0f : 0.75f;
            // Crunch: tilt the signal around 700 Hz before the shaper (+ = fizzier, - = fatter)
            const float crA = std::exp (-rip::kTwoPi * 700.0f / (fsr * (float) osFactor));
            const float crLow = 1.0f - 0.6f * crunch;
            const float crHigh = 1.0f + 2.5f * jmax (0.0f, crunch) + 0.7f * jmin (0.0f, crunch);
            const bool mbSplit = distSplit > 25.0f;
            if (mbSplit)
            {
                distSplitLP.setCutoffFrequency (distSplit);
                distSplitHP.setCutoffFrequency (distSplit);
            }

            for (size_t c = 0; c < up.getNumChannels(); ++c)
            {
                auto* d = up.getChannelPointer (c);
                float dmul = 1.0f;
                for (size_t i = 0; i < up.getNumSamples(); ++i)
                {
                    if (m2Drive != 0.0f && (i % (size_t) osFactor) == 0)
                        dmul = std::exp2 (3.0f * m2Drive * mod2At ((int) (i / (size_t) osFactor)));
                    const float dry = d[i];
                    const float lo = mbSplit ? distSplitLP.processSample ((int) c, dry) : 0.0f;
                    const float bandIn = mbSplit ? distSplitHP.processSample ((int) c, dry) : dry;
                    crunchLp[c] = bandIn + crA * (crunchLp[c] - bandIn);
                    const float tilted = crunchLp[c] * crLow + (bandIn - crunchLp[c]) * crHigh;
                    float y;
                    if (distMode == rip::Bitcrush)
                    {
                        if (crushCount[c]++ % holdLen == 0)
                            crushHold[c] = std::round ((tilted + bias * 0.2f) * levels) / levels;
                        y = crushHold[c];
                    }
                    else if (distMode == rip::SlewGrit)
                    {
                        const float tgt = (tilted + bias) * drive * dmul;
                        const float maxDelta = 0.45f * std::exp (-0.09f * driveDb);
                        distSlewState[c] += jlimit (-maxDelta, maxDelta, tgt - distSlewState[c]);
                        y = std::tanh (distSlewState[c]) * makeup;
                    }
                    else
                    {
                        y = rip::distort ((tilted + bias) * drive * dmul, distMode) * makeup;
                    }
                    d[i] = dry + distMix * ((lo + y) - dry);
                }
            }
        }
        oversampler->processSamplesDown (io);

        if (distOn)
        {
            for (int c = 0; c < numCh; ++c)
            {
                auto& tone = distToneFilt[(size_t) c];
                tone.set (distTone, 0.707f, fsr);
                float lp, bp, hp;
                for (int i = 0; i < n; ++i)
                {
                    tone.tick (distDc[(size_t) c].process (ch[c][i]), lp, bp, hp);
                    ch[c][i] = lp;
                }
            }
        }
    }

    //--------------------------------------------------------------------------
    // Stages 2+, per sample (they all follow the tempo-synced LFO / step clock)
    float lfo = 0.0f, phase = 0.0f, wobCut = uiCutoff.load(), vowelPos = fmtVowel;
    int step = 0, slot = 0, effRateIdx = lfoRateIdx;
    float ottGainUi[3] {};
    uint16_t pattern = randomGate ? randomPattern : (customGateOn ? 0 : rip::patternMask (patternIdx));
    if (customGateOn)
        for (int s = 0; s < 16; ++s)
            if (customGateCopy.levels[(size_t) s] > 0.05f) pattern |= (uint16_t) (1u << s);
    std::array<float, chunkSize> gateEnvArr {}, gunOutLArr {}, gunOutRArr {}, volModArr {}, riseGateArr {}, riseNoiseArr {}, riseToneArr {}, impOutArr {};

    for (int i = 0; i < n; ++i)
    {
        // ---- LFO (optionally following a per-beat wub rate pattern or custom 8-point MSEG)
        {
            const double beatFloor = std::floor (ppq);
            slot = (int) ((((long long) beatFloor % rip::kWubSlots) + rip::kWubSlots) % rip::kWubSlots);
            double cyc;
            if (wubPattern > 0)
            {
                effRateIdx = rip::kWubPatterns[(size_t) (wubPattern - 1)][(size_t) slot];
                cyc = (ppq - beatFloor) / rip::kLfoRateBeats[(size_t) effRateIdx];
            }
            else
            {
                effRateIdx = lfoRateIdx;
                cyc = ppq / rip::kLfoRateBeats[(size_t) lfoRateIdx];
            }
            cyc += lfoPhaseOffset;
            phase = (float) (cyc - std::floor (cyc));
            if (phase < lastLfoPhase)
            {
                // new cycle: fresh S&H value and a fresh dose of chaos
                shValue = rng.nextFloat() * 2.0f - 1.0f;
                chaosScale = 1.0f - lfoChaos * rng.nextFloat() * 0.8f;
                chaosOffset = lfoChaos * (rng.nextFloat() * 2.0f - 1.0f) * 0.5f;
            }
            lastLfoPhase = phase;
            const float warped = std::pow (phase, lfoSkewExp);
            const float rawShape = (lfoShape == rip::CustomLfo)
                ? customLfoCopy.eval (warped)
                : rip::lfoValue (warped, lfoShape, shValue);
            const float raw = rawShape * chaosScale + chaosOffset;
            lfo = lfoSmoother.process (jlimit (-1.0f, 1.0f, raw)) * lfoDepth;
        }

        // ---- Gate step clock
        bool stepTrigger = false;
        float gateTarget = 1.0f;
        {
            // steps come in pairs; swing pushes the second step of each pair late
            const double pairs = ppq / (stepBeats * 2.0);
            const double pairFloor = std::floor (pairs);
            const float pairPos = (float) (pairs - pairFloor) * 2.0f;
            const float split = 1.0f + gateSwing;
            const bool second = pairPos >= split;
            const float frac = second ? (pairPos - split) / (2.0f - split) : pairPos / split;
            const long long stepAbs = (long long) pairFloor * 2 + (second ? 1 : 0);
            step = (int) (((stepAbs % 16) + 16) % 16);
            if (customGateOn)
            {
                const float lvl = jlimit (0.0f, 1.0f, customGateCopy.levels[(size_t) step]);
                if (stepAbs != lastStepAbs)
                {
                    lastStepAbs = stepAbs;
                    gateStepLevel = (1.0f - gateVary * rng.nextFloat() * 0.85f) * lvl;
                    stepTrigger = lvl > 0.05f;
                }
                gateTarget = (lvl > 0.05f && frac < gateLen) ? gateStepLevel : 0.0f;
            }
            else
            {
                if (stepAbs != lastStepAbs)
                {
                    lastStepAbs = stepAbs;
                    gateStepLevel = 1.0f - gateVary * rng.nextFloat() * 0.85f;
                    stepTrigger = ((pattern >> step) & 1) != 0;
                }

                const long bar = (long) std::floor (ppq / 4.0);
                if (randomGate && bar != lastBar)
                {
                    randomPattern = (uint16_t) (rng.nextInt (0x10000) | 1); // always hit the downbeat
                    pattern = randomPattern;
                }
                lastBar = bar;

                const bool on = ((pattern >> step) & 1) != 0 && frac < gateLen;
                gateTarget = on ? gateStepLevel : 0.0f;
            }
        }
        if (gateOn)
        {
            const float a = gateTarget > gateEnv ? gAtt : gRel;
            gateEnv = gateTarget + a * (gateEnv - gateTarget);
        }
        else
        {
            gateEnv = 1.0f;
        }

        const bool updateCoeffs = (counter++ & 7) == 0;
        const float l2 = mod2At (i);
        const float volMod = 1.0f - m2Vol * (0.5f - 0.5f * l2);

        // ---- Riser: how far through the build-up we are, and what it adds at that point
        float riseE = 0.0f, riseGate = 1.0f, riseNoiseGain = 0.0f, riseToneOut = 0.0f;
        if (riseOn)
        {
            float prog = 1.0f;
            if (riseBars > 0.0)
            {
                // auto: ramps from 0 to full over the chosen bars, then snaps back (the drop)
                const double pos = ppq / (4.0 * riseBars);
                prog = (float) (pos - std::floor (pos));
            }
            riseE = (riseBars > 0.0 ? jmax (riseAmt, 0.001f) : riseAmt) * prog;
            if (riseBars > 0.0 && riseAmt <= 0.0f) riseE = prog; // auto with Rise at zero still does a full ramp
            riseE = std::pow (jlimit (0.0f, 1.0f, riseE), riseCurve);
            riseUi = riseE;

            // the drop: the ramp falls back (auto wraps around, or Rise is pulled down) -> fire the impact
            if (riseLastE > 0.7f && riseE < 0.2f && riseImpact > 0.0f)
            {
                impBoom = impCrash = 1.0f;
                impPhase = 0.0f;
            }
            riseLastE = riseE;

            if (updateCoeffs)
            {
                const float hpF = 20.0f * std::pow (100.0f, riseE * riseFilter);   // 20 Hz -> 2 kHz
                const float bpF = 300.0f * std::exp2 (riseE * 5.0f);               // 300 Hz -> 9.6 kHz
                for (auto& f : riseHP) f.set (hpF, 0.9f, fsr);
                for (auto& f : riseBP) f.set (bpF, 1.6f, fsr);
            }

            // accelerating stutter: 1, 2, 4, 8 then 16 chops per beat as the rise builds
            const double div = (double) (1 << jlimit (0, 4, (int) (riseE * 4.99f)));
            const double sp = ppq * div;
            const float target = (sp - std::floor (sp)) < 0.5 ? 1.0f : 1.0f - riseStutter * jmin (1.0f, riseE * 3.0f);
            riseTrem += 0.02f * (target - riseTrem);
            riseGate = riseTrem;

            riseNoiseGain = riseNoise * riseE * riseE * 0.6f;
            const float tf = 110.0f * std::exp2 (riseE * 4.0f);                    // 110 Hz -> 1.76 kHz
            risePhaseA += tf / fsr;          risePhaseA -= std::floor (risePhaseA);
            risePhaseB += tf * 1.007f / fsr; risePhaseB -= std::floor (risePhaseB);
            riseToneOut = ((2.0f * risePhaseA - 1.0f) * 0.5f + std::sin (rip::kTwoPi * risePhaseB)) * riseTone * riseE * 0.22f;
        }

        // ---- Drop impact: a sub boom that drops in pitch, plus a crash that darkens as it fades
        float impOut = 0.0f;
        if (impBoom > 1.0e-4f || impCrash > 1.0e-4f)
        {
            impBoom *= impBoomCoef;
            impCrash *= impCrashCoef;
            const float bf = 38.0f + 110.0f * impBoom * impBoom * impBoom;
            impPhase += bf / fsr;
            impPhase -= std::floor (impPhase);
            impLp += (0.02f + 0.6f * impCrash * impCrash) * ((rng.nextFloat() * 2.0f - 1.0f) - impLp);
            impOut = (std::sin (rip::kTwoPi * impPhase) * impBoom * 0.9f + impLp * impCrash * 1.1f) * riseImpact;
        }

        // ---- GunSmith: decide whether to fire on this sample
        bool fire = manualFire && i == 0;
        float fireVel = 1.0f;
        if (gsOn)
        {
            if (gsTrig == 0)
            {
                fire = fire || stepTrigger;
            }
            else if (gsTrig == 1)
            {
                while (midiIdx < numMidi && midiPos[midiIdx] <= i)
                {
                    fire = true;
                    fireVel = midiVel[midiIdx];
                    gsNoteHz = midiHz[midiIdx];
                    ++midiIdx;
                }
            }
            else if (gsTrig == 2)
            {
                float lvl = std::abs (ch[0][i]);
                if (numCh > 1) lvl = jmax (lvl, std::abs (ch[1][i]));
                trFast = lvl + (lvl > trFast ? 0.0f : pFastR) * (trFast - lvl);
                trSlow = lvl + (lvl > trSlow ? pSlowA : pSlowR) * (trSlow - lvl);
                if (trHold > 0) --trHold;
                else if (trFast > trSlow * 2.2f + 0.06f) { fire = true; trHold = (int) (0.07f * fsr); }
            }
            else
            {
                const double div = gsTrig == 3 ? 1.0 : (gsTrig == 4 ? 0.5 : 0.25);
                const auto d = (long long) std::floor (ppq / div);
                if (d != lastTrigDiv) { lastTrigDiv = d; fire = true; }
            }
        }
        if (fire) gunVoice.trigger (fireVel, gun.humanize);

        // ---- GunSmith voice: five stereo layers + chamber resonator summed into one shot
        float gunOutL = 0.0f, gunOutR = 0.0f;
        if (gunVoice.active())
        {
            gun.pitch = (gsTrig == 1 && gsNoteHz > 0.0f) ? gsNoteHz : gsPitch;
            gunVoice.tickStereo (gun, fsr, rng.nextFloat() * 2.0f - 1.0f, rng.nextFloat() * 2.0f - 1.0f, gunOutL, gunOutR);
        }

        if (i < chunkSize)
        {
            gateEnvArr[(size_t) i]   = gateEnv;
            gunOutLArr[(size_t) i]   = gunOutL;
            gunOutRArr[(size_t) i]   = gunOutR;
            volModArr[(size_t) i]    = volMod;
            riseGateArr[(size_t) i]  = riseGate;
            riseNoiseArr[(size_t) i] = riseNoiseGain;
            riseToneArr[(size_t) i]  = riseToneOut;
            impOutArr[(size_t) i]    = impOut;
        }

        if (dspOn && updateCoeffs)
            disperser.set (dspFreq * std::exp2 (2.0f * dspLfo * lfo), dspPinch, fsr, dspSpread);
        const float comb2Delay = combOn && comb2Mix > 0.0f
            ? jlimit (2.0f, (float) combMask - 4.0f, fsr / (comb2Freq * std::exp2 (combLfo * lfo + m2Comb * l2)))
            : 0.0f;

        // envelope follower (for the filter)
        {
            float lvl = std::abs (ch[0][i]);
            if (numCh > 1) lvl = jmax (lvl, std::abs (ch[1][i]));
            filtEnvState = lvl + (lvl > filtEnvState ? fEnvA : fEnvR) * (filtEnvState - lvl);
        }

        float formantF[3] {};
        if (fmtOn && updateCoeffs)
        {
            vowelPos = jlimit (0.0f, 4.0f, fmtVowel + fmtLfo * 4.0f * (lfo * 0.5f + 0.5f) + m2Vowel * 2.0f * l2);
            const int vi = jmin (3, (int) vowelPos);
            const float t = vowelPos - (float) vi;
            for (int k = 0; k < 3; ++k)
                formantF[k] = fmtShift * (rip::kFormantBanks[(size_t) fmtBank][(size_t) vi][(size_t) k]
                                          + t * (rip::kFormantBanks[(size_t) fmtBank][(size_t) (vi + 1)][(size_t) k]
                                                 - rip::kFormantBanks[(size_t) fmtBank][(size_t) vi][(size_t) k]));
        }

        if (updateCoeffs)
            wobCut = jlimit (20.0f, 20000.0f,
                             cutoff * std::exp2 (filtLfo * 4.0f * lfo + m2Cutoff * 3.0f * l2 + filtEnvAmt * 4.0f * jmin (1.0f, filtEnvState * 1.5f)));

        const float combDelay = combOn
            ? jlimit (2.0f, (float) combMask - 4.0f, fsr / (combFreq * std::exp2 (combLfo * lfo + m2Comb * l2)))
            : 0.0f;

        for (int c = 0; c < numCh; ++c)
        {
            float x = ch[c][i];
            const auto cu = (size_t) c;

            // ---- Disperse: allpass stack, the riddim "pew"
            if (dspOn && dspStages > 0) x = disperser.process (x, c, dspStages, dspFb);

            // ---- Comb / feedback resonator
            if (combOn)
            {
                auto& buf = combBuf[cu];
                const float spreadMul = c == 0 ? 1.0f + combSpread : 1.0f - combSpread;
                const float rp = (float) combWrite - jmax (2.0f, combDelay * spreadMul);
                const int r0 = (int) std::floor (rp);
                const float fr = rp - (float) r0;
                const float a = buf[(size_t) (r0 & combMask)];
                const float b = buf[(size_t) ((r0 + 1) & combMask)];
                const float delayed = a + fr * (b - a);
                combDampState[cu] += (1.0f - combDamp) * (delayed - combDampState[cu]);
                const float y = x + combFb * std::tanh (combDampState[cu]);
                buf[(size_t) combWrite] = y;
                x += combMix * (y * 0.7f - x);

                // second comb, tuned and fed back independently
                if (comb2Mix > 0.0f)
                {
                    auto& buf2 = comb2Buf[cu];
                    const float rp2 = (float) combWrite - comb2Delay;
                    const int q0 = (int) std::floor (rp2);
                    const float f2 = rp2 - (float) q0;
                    const float d2 = buf2[(size_t) (q0 & combMask)] + f2 * (buf2[(size_t) ((q0 + 1) & combMask)] - buf2[(size_t) (q0 & combMask)]);
                    comb2DampState[cu] += (1.0f - combDamp) * (d2 - comb2DampState[cu]);
                    const float y2 = x + comb2Fb * std::tanh (comb2DampState[cu]);
                    buf2[(size_t) combWrite] = y2;
                    x += comb2Mix * (y2 * 0.7f - x);
                }
            }

            // ---- Formant (vowel) filter
            if (fmtOn)
            {
                auto& fs = fmtFilt[cu];
                if (updateCoeffs)
                    for (int k = 0; k < 3; ++k) fs[(size_t) k].set (formantF[k], fmtQ, fsr);
                float sum = 0.0f, lp, bp, hp;
                for (int k = 0; k < 3; ++k)
                {
                    fs[(size_t) k].tick (x, lp, bp, hp);
                    sum += bp * fs[(size_t) k].k * rip::kFormantGains[k];
                }
                x += fmtMix * (sum * (2.0f + 0.22f * fmtQ) - x); // make-up: narrow vowels lose level
            }

            // ---- Wobble filter
            if (filtOn)
            {
                auto& f = wobFilt[cu];
                auto& f2 = wobFilt2[cu];
                const float in = filtDrive > 1.001f ? std::tanh (x * filtDrive) : x;
                if (filtType < 4)
                {
                    if (updateCoeffs) f.set (wobCut, filtQ, fsr);
                    float lp, bp, hp;
                    f.tick (in, lp, bp, hp);
                    switch (filtType)
                    {
                        case 0:  x = lp; break;
                        case 1:  x = bp * f.k; break;
                        case 2:  x = hp; break;
                        default: x = lp + hp; break;
                    }
                }
                else if (filtType == 4) // LP 24
                {
                    if (updateCoeffs)
                    {
                        const float q24 = jmax (0.6f, std::sqrt (filtQ));
                        f.set (wobCut, q24, fsr);
                        f2.set (wobCut, q24, fsr);
                    }
                    float l1, b1, h1, l2f, b2f, h2f;
                    f.tick (in, l1, b1, h1);
                    f2.tick (l1, l2f, b2f, h2f);
                    x = l2f;
                }
                else if (filtType == 5) // Acid 24
                {
                    const float res01 = jlimit (0.0f, 0.98f, modv[15] + 0.25f * mcWub);
                    x = wobLadder[cu].process (in, wobCut, res01, fsr);
                }
                else if (filtType == 6) // Twin-Notch
                {
                    if (updateCoeffs)
                    {
                        f.set (jlimit (20.0f, 18000.0f, wobCut * 0.72f), jmin (12.0f, filtQ), fsr);
                        f2.set (jlimit (20.0f, 19500.0f, wobCut * 1.42f), jmin (12.0f, filtQ), fsr);
                    }
                    float l1, b1, h1, l2f, b2f, h2f;
                    f.tick (in, l1, b1, h1);
                    f2.tick (l1 + h1, l2f, b2f, h2f);
                    x = l2f + h2f;
                }
                else // Scream
                {
                    if (updateCoeffs) f.set (wobCut, jlimit (1.5f, 16.0f, filtQ * 0.8f), fsr);
                    float lp, bp, hp;
                    f.tick (std::tanh (in * 1.5f), lp, bp, hp);
                    x = std::tanh (lp * 0.8f + bp * f.k * 1.35f);
                }
            }

            // ---- Phaser / flanger (own slow sweep + optional main LFO, stereo offset)
            if (phsOn)
            {
                const float sweep = std::sin (rip::kTwoPi * (float) (phsPhase + phsSpread * (double) c));
                const float m = jlimit (-1.5f, 1.5f, phsDepth * sweep + phsLfo * lfo);
                const float fc = jlimit (20.0f, fsr * 0.45f, phsCentre * std::exp2 (2.0f * m));

                if (phsMode == 0)
                {
                    if (updateCoeffs)
                    {
                        const float t = std::tan (rip::kPi * fc / fsr);
                        phsCoeff[cu] = (t - 1.0f) / (t + 1.0f);
                    }
                    float y = x + phsFb * phsFbState[cu];
                    for (auto& st : phsStages[cu]) y = st.process (y, phsCoeff[cu]);
                    phsFbState[cu] = std::tanh (y);
                    x = x * (1.0f - 0.5f * phsMix) + y * 0.5f * phsMix;
                }
                else
                {
                    auto& buf = flangeBuf[cu];
                    const float d = jlimit (1.0f, (float) flangeMask - 4.0f, fsr / fc);
                    const float rp = (float) flangeWrite - d;
                    const int r0 = (int) std::floor (rp);
                    const float fr = rp - (float) r0;
                    const float a = buf[(size_t) (r0 & flangeMask)];
                    const float b = buf[(size_t) ((r0 + 1) & flangeMask)];
                    const float delayed = a + fr * (b - a);
                    buf[(size_t) flangeWrite] = x + phsFb * std::tanh (delayed);
                    x = (x + phsMix * delayed) / (1.0f + 0.5f * phsMix);
                }
            }

            ch[c][i] = x;
        }

        if (combOn) combWrite = (combWrite + 1) & combMask;
        if (phsOn)
        {
            flangeWrite = (flangeWrite + 1) & flangeMask;
            phsPhase += phsInc;
            if (phsPhase >= 1.0) phsPhase -= 1.0;
        }
        ppq += ppqPerSample;
    }
    freeRunPpq = ppq;

    // ---- Colour Bass (Pre-OTT routing: glues harmonics into OTT + Gate)
    if (cbP.on && cbP.route == 0)
        colourEngine.process (ch, numCh, n, cbP, ppqBlockStart, ppqPerSample, bpm);

    for (int i = 0; i < n; ++i)
    {
        const float ge  = i < chunkSize ? gateEnvArr[(size_t) i]   : gateEnv;
        const float goL = i < chunkSize ? gunOutLArr[(size_t) i]   : 0.0f;
        const float goR = i < chunkSize ? gunOutRArr[(size_t) i]   : 0.0f;
        const float vm  = i < chunkSize ? volModArr[(size_t) i]    : 1.0f;
        const float rg  = i < chunkSize ? riseGateArr[(size_t) i]  : 1.0f;
        const float rngG= i < chunkSize ? riseNoiseArr[(size_t) i] : 0.0f;
        const float rt  = i < chunkSize ? riseToneArr[(size_t) i]  : 0.0f;
        const float io2 = i < chunkSize ? impOutArr[(size_t) i]    : 0.0f;

        for (int c = 0; c < numCh; ++c)
        {
            float x = ch[c][i];
            const auto cu = (size_t) c;
            const float go = c == 0 ? goL : goR;

            // ---- OTT style 3-band up/down compression
            if (ottOn)
            {
                const float low = xLowAP.processSample (c, xLowLP.processSample (c, x));
                const float rest = xLowHP.processSample (c, x);
                const float mid = xHighLP.processSample (c, rest);
                const float high = xHighHP.processSample (c, rest);
                float bands[3] { low, mid, high };
                constexpr float thDown = -22.0f, ratioDown = 8.0f, thUp = -38.0f, ratioUp = 4.0f;
                constexpr float bandTrim[3] { 0.0f, 0.0f, 2.0f };
                const float bandGain[3] { ottLowGain, ottMidGain, ottHighGain };
                float out = 0.0f;
                for (int bnd = 0; bnd < 3; ++bnd)
                {
                    auto& env = ottEnv[cu][(size_t) bnd];
                    const float lvl = std::abs (bands[bnd]);
                    env = lvl + (lvl > env ? ottAtt : ottRel) * (env - lvl);
                    const float db = 20.0f * std::log10 (env + 1.0e-9f);
                    float gDb = 0.0f;
                    if (db > thDown) gDb += ottDown * (thDown - db) * (1.0f - 1.0f / ratioDown);
                    if (db < thUp && db > -70.0f)
                    {
                        const float fade = jlimit (0.0f, 1.0f, (db + 70.0f) / 12.0f);
                        gDb += ottUp * fade * jmin (24.0f, (thUp - db) * (1.0f - 1.0f / ratioUp));
                    }
                    gDb *= ottDepth;
                    if (c == 0) ottGainUi[bnd] = gDb;
                    float bOut = bands[bnd] * Decibels::decibelsToGain (gDb + bandGain[bnd] + ottDepth * (4.0f + bandTrim[bnd]));
                    if (ottClip > 0.001f)
                        bOut = bOut * (1.0f - ottClip) + std::tanh (bOut * (1.0f + 3.0f * ottClip)) * ottClip;
                    out += bOut;
                }
                x = out;
            }

            // ---- Sub keeper rejoins here, so the gate still chops the whole signal
            if (subActive) x += subBlock[(size_t) i];

            // ---- Gate + gunshot transient punch
            if (gateOn)
            {
                if (punch > 0.0f)
                {
                    const float ax = std::abs (x);
                    auto& f = punchFast[cu];
                    auto& s = punchSlow[cu];
                    f = ax + (ax > f ? pFastA : pFastR) * (f - ax);
                    s = ax + (ax > s ? pSlowA : pSlowR) * (s - ax);
                    const float boost = jmin (6.0f, 1.0f + punch * 6.0f * jmax (0.0f, f - s) / (s + 1.0e-4f));
                    x *= boost;
                }
                x *= 1.0f - gateDepth * (1.0f - ge);
            }

            // ---- LFO 2 volume pump, then the gun layer on top
            x = x * vm + go;

            // ---- Riser: sweep the lows out, stutter faster and faster, add the noise sweep and rising tone
            if (riseOn)
            {
                float lp, bp, hp;
                if (riseFilter > 0.0f) { riseHP[cu].tick (x, lp, bp, hp); x = hp; }
                x *= rg;
                if (rngG > 0.0f)
                {
                    riseBP[cu].tick (rng.nextFloat() * 2.0f - 1.0f, lp, bp, hp);
                    x += bp * rngG;
                }
                x += rt;
            }
            x += io2;

            ch[c][i] = x;
        }
    }

    //--------------------------------------------------------------------------
    // Spectral stage: SMEAR -> FREAKY -> SUPPRESS in one STFT
    if (specOn)
    {
        spec.freeze = p.dnFreeze->load() > 0.5f;
        spec.smear = modv[27]; spec.attack = p.dnAttack->load();
        spec.blur = modv[28]; spec.core = p.dnCore->load();
        spec.shape = (int) p.fkShape->load();
        spec.freakDepth = modv[26];
        spec.freakShift = std::exp2 (modv[25] + 2.0f * p.fkLfo->load() * lfo);
        spec.noiseRate = p.fkNoise->load();
        spec.supDepth = p.flDepth->load(); spec.supSharp = p.flSharp->load();
        spec.supSpeed = p.flSpeed->load(); spec.sidechain = p.flSide->load();
        spectral.process (ch, numCh, scPtr, n, spec);
    }

    // Tape: warble (slow pitch drift), flutter, saturation, age and hiss
    if (tpOn)
    {
        for (int i = 0; i < n; ++i)
        {
            wowPhase += 0.55 / sr;      if (wowPhase >= 1.0) wowPhase -= 1.0;
            flutterPhase += 6.3 / sr;   if (flutterPhase >= 1.0) flutterPhase -= 1.0;
            tapeDrift += 0.0004f * (rng.nextFloat() - 0.5f) - tapeDrift * 0.00005f;
            const float d = (0.006f
                             + tpWarble * (0.0035f * (float) std::sin (MathConstants<double>::twoPi * wowPhase) + 0.02f * tapeDrift)
                             + tpFlutter * 0.0005f * (float) std::sin (MathConstants<double>::twoPi * flutterPhase)) * fsr;
            for (int c = 0; c < numCh; ++c)
            {
                auto& buf = tapeBuf[(size_t) c];
                buf[(size_t) tapeWrite] = ch[c][i];
                const float rp = (float) tapeWrite - jlimit (1.0f, (float) tapeMask - 2.0f, d);
                const int r0 = (int) std::floor (rp);
                const float fr = rp - (float) r0;
                float y = buf[(size_t) (r0 & tapeMask)] + fr * (buf[(size_t) ((r0 + 1) & tapeMask)] - buf[(size_t) (r0 & tapeMask)]);
                y = std::tanh (y * tpDrive) / std::pow (tpDrive, 0.6f);
                tapeLp[(size_t) c] = y + tpLpCoef * (tapeLp[(size_t) c] - y);
                ch[c][i] = tapeLp[(size_t) c] + (rng.nextFloat() * 2.0f - 1.0f) * tpHiss * 0.012f;
            }
            tapeWrite = (tapeWrite + 1) & tapeMask;
        }
    }

    // FX RACK: crush -> ring -> shift -> transient -> glitch -> tape stop
    {
        rip::RackSettings rs;
        rs.crOn = p.crOn->load() > 0.5f; rs.crRate = modv[36]; rs.crBits = modv[37];
        rs.crJitter = p.crJitter->load(); rs.crMix = jmin (1.0f, p.crMix->load());
        rs.rmOn = p.rmOn->load() > 0.5f; rs.rmFreq = modv[38]; rs.rmShape = p.rmShape->load();
        rs.rmDrift = p.rmDrift->load(); rs.rmMix = modv[39];
        rs.fsOn = p.fsOn->load() > 0.5f; rs.fsShift = modv[40]; rs.fsFb = p.fsFb->load();
        rs.fsSpread = p.fsSpread->load(); rs.fsMix = modv[41];
        rs.trOn = p.trOn->load() > 0.5f; rs.trAttack = modv[42]; rs.trSustain = modv[43]; rs.trOutput = p.trOutput->load();
        rs.glOn = p.glOn->load() > 0.5f; rs.glGrid = (int) p.glGrid->load(); rs.glRate = (int) p.glRate->load();
        rs.glChance = modv[44]; rs.glReverse = p.glReverse->load(); rs.glPitch = p.glPitch->load(); rs.glMix = modv[45];
        rs.tsOn = p.tsOn->load() > 0.5f; rs.tsMode = (int) p.tsMode->load(); rs.tsStop = p.tsStop->load() > 0.5f;
        rs.tsTime = p.tsTime->load(); rs.tsCurve = p.tsCurve->load();
        if (rs.crOn || rs.rmOn || rs.fsOn || rs.trOn || rs.glOn || rs.tsOn)
            rack.process (ch, numCh, n, rs, ppqBlockStart, ppqPerSample, bpm);
    }

    // LOOP page: scatter -> looper -> auto-pan
    {
        rip::LoopSettings ls;
        ls.lpOn = p.lpOn->load() > 0.5f; ls.lpHold = p.lpHold->load() > 0.5f; ls.lpLen = (int) p.lpLen->load();
        ls.lpTrig = (int) p.lpTrig->load(); ls.lpSpeed = (int) p.lpSpeed->load(); ls.lpFade = modv[51]; ls.lpMix = modv[52];
        ls.scOn = p.scOn->load() > 0.5f; ls.scFreeze = p.scFreeze->load() > 0.5f; ls.scSize = modv[46]; ls.scDensity = modv[47];
        ls.scPitch = modv[48]; ls.scSpread = p.scSpread->load(); ls.scSpray = modv[49]; ls.scReverse = p.scReverse->load(); ls.scMix = modv[50];
        ls.apOn = p.apOn->load() > 0.5f; ls.apMode = (int) p.apMode->load(); ls.apRate = (int) p.apRate->load();
        ls.apShape = (int) p.apShape->load(); ls.apDepth = modv[53]; ls.apHaas = p.apHaas->load();
        loopFx.process (ch, numCh, n, ls, ppqBlockStart, ppqPerSample, bpm);
    }

    // Colour Bass (Post-FX routing: after Spectral/Tape/Rack/Loop, before Chorus/Space)
    if (cbP.on && cbP.route == 1)
        colourEngine.process (ch, numCh, n, cbP, ppqBlockStart, ppqPerSample, bpm);

    // Chorus / ensemble: 2, 4 or 6 slowly drifting copies spread across the stereo field
    if (p.chOn->load() > 0.5f)
    {
        const int voices = 2 + 2 * jlimit (0, 2, (int) p.chVoices->load());
        const float detune = p.chDetune->load(), spread = p.chSpread->load();
        const float chMix = jmin (1.0f, modv[30] + 0.5f * mcSpace);
        const double inc = (double) p.chRate->load() / sr;
        for (int i = 0; i < n; ++i)
        {
            chorusPhase += inc;
            if (chorusPhase >= 1.0) chorusPhase -= 1.0;
            for (int c = 0; c < numCh; ++c) chorusBuf[(size_t) c][(size_t) chorusWrite] = ch[c][i];

            float wetL = 0.0f, wetR = 0.0f;
            for (int v = 0; v < voices; ++v)
            {
                const float ph = (float) chorusPhase + (float) v / (float) voices;
                const float d = (0.012f + detune * 0.007f * std::sin (rip::kTwoPi * ph) + 0.0015f * (float) v) * fsr;
                const float rp = (float) chorusWrite - d;
                const int r0 = (int) std::floor (rp);
                const float fr = rp - (float) r0;
                const int src = numCh > 1 ? (v & 1) : 0;   // alternate source channel per voice
                const auto& buf = chorusBuf[(size_t) src];
                const float s = buf[(size_t) (r0 & chorusMask)] + fr * (buf[(size_t) ((r0 + 1) & chorusMask)] - buf[(size_t) (r0 & chorusMask)]);
                const float pan = 0.5f + 0.5f * spread * ((v & 1) ? 1.0f : -1.0f) * (1.0f - 0.2f * (float) (v / 2));
                wetL += s * (1.0f - pan);
                wetR += s * pan;
            }
            const float norm = 2.0f / (float) voices;
            ch[0][i] += chMix * (wetL * norm - ch[0][i] * 0.3f);
            if (numCh > 1) ch[1][i] += chMix * (wetR * norm - ch[1][i] * 0.3f);
            chorusWrite = (chorusWrite + 1) & chorusMask;
        }
    }

    // Space: tempo delay, hall or room, with the wet signal band-limited
    if (p.spOn->load() > 0.5f && n <= (int) spaceWet[0].size())
    {
        const int mode = (int) p.spMode->load();
        const float spMix = jmin (1.0f, modv[31] + 0.6f * mcSpace), spSize = p.spSize->load();
        float* wl = spaceWet[0].data();
        float* wr = spaceWet[1].data();
        for (int i = 0; i < n; ++i) { wl[i] = ch[0][i]; wr[i] = numCh > 1 ? ch[1][i] : ch[0][i]; }

        if (mode == 0)
        {
            static const double beats[] { 1.0, 0.75, 0.5, 1.0 / 3.0, 0.25 };
            const double b = beats[jlimit (0, 4, (int) p.spTime->load())];
            const int d = jlimit (16, delayMask - 4, (int) (b * 60.0 / bpm * sr));
            const float fb = 0.15f + 0.75f * spSize;
            for (int i = 0; i < n; ++i)
            {
                // ping-pong: left feeds right and back again
                const float dl = delayBuf[0][(size_t) ((delayWrite - d) & delayMask)];
                const float dr = delayBuf[1][(size_t) ((delayWrite - d) & delayMask)];
                delayBuf[0][(size_t) delayWrite] = 0.5f * (wl[i] + wr[i]) + dr * fb;
                delayBuf[1][(size_t) delayWrite] = dl * fb;
                delayWrite = (delayWrite + 1) & delayMask;
                wl[i] = dl; wr[i] = dr;
            }
        }
        else
        {
            Reverb::Parameters rp;
            rp.roomSize = mode == 1 ? 0.6f + 0.39f * spSize : 0.15f + 0.5f * spSize;
            rp.damping = mode == 1 ? 0.35f : 0.6f;
            rp.wetLevel = 0.4f; rp.dryLevel = 0.0f; rp.width = 1.0f; rp.freezeMode = 0.0f;
            reverb.setParameters (rp);
            reverb.processStereo (wl, wr, n);
        }

        const float lowCut = p.spLow->load(), highCut = p.spHigh->load();
        for (size_t c = 0; c < 2; ++c) { spaceHP[c].set (lowCut, 0.707f, fsr); spaceLP[c].set (highCut, 0.707f, fsr); }
        for (int i = 0; i < n; ++i)
        {
            float lp, bp, hp;
            spaceHP[0].tick (wl[i], lp, bp, hp); spaceLP[0].tick (hp, lp, bp, hp); ch[0][i] += lp * spMix;
            if (numCh > 1) { spaceHP[1].tick (wr[i], lp, bp, hp); spaceLP[1].tick (hp, lp, bp, hp); ch[1][i] += lp * spMix; }
        }
    }

    // Riser wash: a big reverb that blooms as the build rises and rings out over the drop
    {
        const float washAmt = p.riseWash->load();
        if (washAmt > 0.0f && n <= (int) riseWet[0].size())
        {
            const float inGain = riseOn ? washAmt * std::pow (riseChunk, 1.5f) : 0.0f;
            float* wl = riseWet[0].data();
            float* wr = riseWet[1].data();
            for (int i = 0; i < n; ++i)
            {
                wl[i] = ch[0][i] * inGain;
                wr[i] = (numCh > 1 ? ch[1][i] : ch[0][i]) * inGain;
            }
            Reverb::Parameters rp;
            rp.roomSize = 0.93f; rp.damping = 0.35f; rp.wetLevel = 1.0f; rp.dryLevel = 0.0f; rp.width = 1.0f; rp.freezeMode = 0.0f;
            riseVerb.setParameters (rp);
            riseVerb.processStereo (wl, wr, n);
            for (int i = 0; i < n; ++i)
            {
                ch[0][i] += wl[i] * 0.8f;
                if (numCh > 1) ch[1][i] += wr[i] * 0.8f;
            }
        }
    }

    // Drums (dry bus): drums with ToFX OFF glue + clip cleanly after Space & Riser Wash
    if (p.drOn->load() > 0.5f && n <= (int) drumDry[0].size())
    {
        const float drumBusDrive = 1.0f + p.drClip->load() * 7.0f, knee = p.drKnee->load(), level = p.drLevel->load();
        const float drGlue = p.drGlue->load(), drPunch = p.drBusPunch->load();
        const float gainComp = level / std::pow (drumBusDrive, 0.35f);
        for (int i = 0; i < n; ++i)
        {
            float dl = drumDry[0][(size_t) i], dr = drumDry[1][(size_t) i];
            drumBusGlue.processStereo (dl, dr, drGlue, drPunch, fsr);
            dl *= drumBusDrive; dr *= drumBusDrive;
            dl = (jlimit (-1.0f, 1.0f, dl) * (1.0f - knee) + std::tanh (dl) * knee) * gainComp;
            dr = (jlimit (-1.0f, 1.0f, dr) * (1.0f - knee) + std::tanh (dr) * knee) * gainComp;
            ch[0][i] += dl;
            if (numCh > 1) ch[1][i] += dr;
        }
    }

    // Capture pre-DropStudio stereo audio into ring buffer for live Drop Sound capture
    if (dropCapMask > 0)
    {
        const float* inL = ch[0];
        const float* inR = numCh > 1 ? ch[1] : inL;
        for (int i = 0; i < n; ++i)
        {
            dropCapBuf[0][(size_t) dropCapWrite] = inL[i];
            dropCapBuf[1][(size_t) dropCapWrite] = inR[i];
            dropCapWrite = (dropCapWrite + 1) & dropCapMask;
        }
    }

    // Drop & Riser Studio: multi-layer build, pre-drop gap FX and key-tuned drop impact
    dropStudio.process (ch, numCh, n, studioParams, ppqBlockStart, ppqPerSample, bpm, transportRunning,
                        midiPos, midiNote, numMidi);

    // Watch Drop Studio impacts & Drop Morph automation (message thread applies APVTS changes)
    {
        const uint32_t dc = dropStudio.uiDropCounter.load (std::memory_order_relaxed);
        const bool newDrop = (dc != lastDsDropCounter);
        lastDsDropCounter = dc;
        if (! applyingMorphOrUndo.load (std::memory_order_relaxed))
        {
            const int autoMode = (int) p.dsDropAutoMode->load();
            const int dsPhase = dropStudio.uiPhase.load (std::memory_order_relaxed);
            if (newDrop && (autoMode == 3 || autoMode == 4))
            {
                dropAutoCreatePending.store (true, std::memory_order_relaxed);
                triggerAsyncUpdate();
            }
            if (autoMode == 1 || autoMode == 4)
            {
                if (dsPhase == rip::DropStudio::PhaseBuild || dsPhase == rip::DropStudio::PhaseGap
                    || dsPhase == rip::DropStudio::PhaseImpact)
                {
                    const float tgt = dsPhase == rip::DropStudio::PhaseImpact
                                        ? 1.0f
                                        : jlimit (0.0f, 1.0f, dropStudio.uiBuildCurve.load (std::memory_order_relaxed));
                    if (std::abs (tgt - lastDsMorphVal) > 5e-3f || newDrop)
                    {
                        lastDsMorphVal = tgt;
                        dropMorphPendingAmt.store (tgt, std::memory_order_relaxed);
                        dropMorphPending.store (true, std::memory_order_relaxed);
                        triggerAsyncUpdate();
                    }
                }
            }
            else if (autoMode == 2)
            {
                if (newDrop)
                {
                    lastDsMorphVal = 1.0f;
                    dropMorphPendingAmt.store (1.0f, std::memory_order_relaxed);
                    dropMorphPending.store (true, std::memory_order_relaxed);
                    triggerAsyncUpdate();
                }
                else if (dsPhase == rip::DropStudio::PhaseBuild
                         && dropStudio.uiBuildCurve.load (std::memory_order_relaxed) < 0.08f
                         && lastDsMorphVal > 0.1f)
                {
                    lastDsMorphVal = 0.0f;
                    dropMorphPendingAmt.store (0.0f, std::memory_order_relaxed);
                    dropMorphPending.store (true, std::memory_order_relaxed);
                    triggerAsyncUpdate();
                }
            }
            else
            {
                const float dm = modv[96];
                if (std::abs (dm - lastDsMorphVal) > 1.5e-3f)
                {
                    lastDsMorphVal = dm;
                    dropMorphPendingAmt.store (dm, std::memory_order_relaxed);
                    dropMorphPending.store (true, std::memory_order_relaxed);
                    triggerAsyncUpdate();
                }
            }
        }
    }

    //--------------------------------------------------------------------------
    // Output: drop tools, stereo width, gain, slam limiter, clipper
    const float drDuckAmt = p.drOn->load() > 0.5f ? p.drDuck->load() : 0.0f;
    const float drumDuck = 1.0f - jlimit (0.0f, 0.92f, drumDuckEnv * drDuckAmt * 1.6f);

    for (int i = 0; i < n; ++i)
    {
        const float g = outGainSm.getNextValue();
        const float w = jmin (2.0f, widthSm.getNextValue() + (riseOn ? p.riseWidth->load() * riseChunk : 0.0f));

        if (dtOn)
        {
            // tone bands, clean sub reinforcement, then a beat-synced duck (dips on every quarter note) + drum auto-duck
            const double beat = ppqBlockStart + (double) i * ppqPerSample;
            const float frac = (float) (beat - std::floor (beat));
            const float duck = 1.0f - dtDuck * std::exp (-frac * 5.0f);
            const float sub = dtSubOk ? dtSubBlock[(size_t) i] * dtSub : 0.0f;

            // heavy bass: everything added here is mono, so the low end stays centred
            float heavy = 0.0f;
            if (heavyOn)
            {
                const float mono = numCh > 1 ? 0.5f * (ch[0][i] + ch[1][i]) : ch[0][i];
                float lp, bp, hp;
                heavyLow.tick (mono, lp, bp, hp);
                const float low = lp;

                // sub octave: flip on every upward zero crossing of the lows (half the frequency),
                // follow the lows' level, then round the square into a sine-like sub
                if (low > 0.004f && heavyLast <= 0.004f) heavyFlip = -heavyFlip;
                heavyLast = low;
                const float al = std::abs (low);
                heavyEnv = al + (al > heavyEnv ? hvA : hvR) * (heavyEnv - al);
                float o1, o2, ob, oh;
                heavyOctA.tick (heavyFlip * heavyEnv, o1, ob, oh);
                heavyOctB.tick (o1, o2, ob, oh);
                heavy += o2 * dtOct * 2.2f;

                // weight: saturated harmonics of the lows, so the bass reads on small speakers too
                const float weightDrive = 1.0f + dtWeight * 7.0f;
                heavy += (std::tanh (low * weightDrive) / std::sqrt (weightDrive) - low * 0.35f) * dtWeight;

                // thump: boost the start of every low note
                heavyFast = al + (al > heavyFast ? 0.0f : hvFastR) * (heavyFast - al);
                heavySlow = al + (al > heavySlow ? hvSlowA : hvFastR) * (heavySlow - al);
                heavy += low * jmin (3.0f, dtThump * 3.0f * jmax (0.0f, heavyFast - heavySlow) / (heavySlow + 1.0e-4f));
            }

            for (int c = 0; c < numCh; ++c)
            {
                float s = ch[c][i];
                s = eqFizz.process (eqGrowl.process (eqBody.process (s, c), c), c);
                ch[c][i] = (s + sub + heavy) * duck * drumDuck;
            }
        }

        if (synSubDirActive)
            for (int c = 0; c < numCh; ++c) ch[c][i] += synSubDir[(size_t) i];

        if (numCh > 1)
        {
            const float mid = 0.5f * (ch[0][i] + ch[1][i]);
            const float side = 0.5f * (ch[0][i] - ch[1][i]) * w;
            ch[0][i] = mid + side;
            ch[1][i] = mid - side;
        }

        float pk = 0.0f;
        for (int c = 0; c < numCh; ++c)
        {
            ch[c][i] *= g * (dtOn ? dtSlam : 1.0f);
            pk = jmax (pk, std::abs (ch[c][i]));
        }

        if (dtOn)
        {
            // Slam: instant-attack limiter at -0.5 dBFS, 60 ms release
            const float target = pk > 0.944f ? 0.944f / pk : 1.0f;
            slamGain = target < slamGain ? target : target + slamRel * (slamGain - target);
            for (int c = 0; c < numCh; ++c) ch[c][i] *= slamGain;
        }

        if (clipOn)
            for (int c = 0; c < numCh; ++c) ch[c][i] = rip::softClip (ch[c][i]);
    }

    dryWet.mixWetSamples (io);

    //--------------------------------------------------------------------------
    // Feed the visualisers
    {
        float peak[2] {};
        int w = vizWrite.load (std::memory_order_relaxed);
        for (int i = 0; i < n; ++i)
        {
            float m = ch[0][i];
            peak[0] = jmax (peak[0], std::abs (ch[0][i]));
            if (numCh > 1)
            {
                m = 0.5f * (m + ch[1][i]);
                peak[1] = jmax (peak[1], std::abs (ch[1][i]));
            }
            vizBuffer[(size_t) w] = m;
            w = (w + 1) & (vizSize - 1);
        }
        vizWrite.store (w, std::memory_order_relaxed);
        uiOutPeak[0].store (chunkFirst ? peak[0] : jmax (uiOutPeak[0].load(), peak[0]));
        uiOutPeak[1].store (chunkFirst ? (numCh > 1 ? peak[1] : peak[0]) : jmax (uiOutPeak[1].load(), numCh > 1 ? peak[1] : peak[0]));
    }

    uiLfoPhase.store (phase);
    uiLfoValue.store (lfo);
    uiLfo2Value.store (mod2At (n - 1));
    uiRise.store (jmax (riseUi, dropStudio.uiBuildCurve.load()));
    lfo1Last = lfo;
    lfo2Last = mod2At (n - 1);
    uiLfoRateIdx.store (effRateIdx);
    uiWubSlot.store (slot);
    uiGateStep.store (step);
    uiPattern.store ((int) pattern);
    uiGateLevel.store (gateEnv);
    uiCutoff.store (wobCut);
    uiVowelPos.store (vowelPos);
    for (size_t b = 0; b < 3; ++b)
        uiOttGainDb[b].store (ottOn ? ottGainUi[b] : 0.0f);
}

//==============================================================================
StringArray RipsawAudioProcessor::programCategoryOrder()
{
    return { "Init", "Bass Synth", "Colour Bass", "Riddim & Wubs", "Wonky & Vowels", "Tearout", "Heavy Bass", "Modulation", "Chillstep", "Flowing", "Guns & Chops", "Pitch",
             "Spectral", "Rack FX", "Loop & Granular", "Space & Width", "Drop & Mix", "Drums", "Risers & Drops", "More" };
}

String RipsawAudioProcessor::getProgramCategory (int index) const
{
    static const std::map<String, String> cats {
        { "Init", "Init" },
        { "Ping Pong Auto-Pan", "Space & Width" },
        { "Haas Wide Wub", "Space & Width" },
        { "Triplet Tremolo Chop", "Guns & Chops" },
        { "Gunshot Crack Rack", "Guns & Chops" },
        { "Ring Gun Chop", "Guns & Chops" },
        { "Wonky Shift Vowel", "Wonky & Vowels" },
        { "Riddim Glitch Roll", "Riddim & Wubs" },
        { "Tearout Ring Grind", "Tearout" },
        { "Riddim Wub", "Riddim & Wubs" },
        { "Riddim Roll", "Riddim & Wubs" },
        { "Deep Wobble", "Riddim & Wubs" },
        { "Riddim Flange", "Riddim & Wubs" },
        { "Phase Growl", "Riddim & Wubs" },
        { "Crushed Riddim", "Riddim & Wubs" },
        { "Pump Wub", "Riddim & Wubs" },
        { "Triplet Riddim", "Riddim & Wubs" },
        { "Sub Wobbler", "Riddim & Wubs" },
        { "Notch Sweeper", "Riddim & Wubs" },
        { "Disperse Pew", "Riddim & Wubs" },
        { "Disperse Sweep", "Riddim & Wubs" },
        { "Sidechain Wub", "Riddim & Wubs" },
        { "Yoi Machine", "Wonky & Vowels" },
        { "Wonky Yoi", "Wonky & Vowels" },
        { "Wonk Stepper", "Wonky & Vowels" },
        { "Vowel Roulette", "Wonky & Vowels" },
        { "Yoi Sequence", "Wonky & Vowels" },
        { "Double LFO Growl", "Wonky & Vowels" },
        { "Vowel Table Talk", "Wonky & Vowels" },
        { "Tearout Growl", "Tearout" },
        { "Tearout Sequence", "Tearout" },
        { "Metal Screech", "Tearout" },
        { "Laser Screech", "Tearout" },
        { "Rectified Tear", "Tearout" },
        { "Sub Safe Tearout", "Tearout" },
        { "Chaos Engine", "Tearout" },
        { "Wide Screech", "Tearout" },
        { "Twin Combs", "Tearout" },
        { "Drive Dancer", "Tearout" },
        { "Gunshot Chop", "Guns & Chops" },
        { "Machine Gun", "Guns & Chops" },
        { "Double Tap", "Guns & Chops" },
        { "Halftime Stomp", "Guns & Chops" },
        { "Flange Stutter", "Guns & Chops" },
        { "Gun Layer Chop", "Guns & Chops" },
        { "Laser Gun", "Guns & Chops" },
        { "Swing Chop", "Guns & Chops" },
        { "Cannon", "Guns & Chops" },
        { "Laser Pistol", "Guns & Chops" },
        { "Metal Burst", "Guns & Chops" },
        { "Beat Gun (no gate)", "Guns & Chops" },
        { "Four-Layer Gun", "Guns & Chops" },
        { "Delay Stabs", "Guns & Chops" },
        { "Freaky Square Sweep", "Spectral" },
        { "Freaky Noise Table", "Spectral" },
        { "Smooth Tearout (Suppress)", "Spectral" },
        { "Spectral Smear Wash", "Spectral" },
        { "Tape Wobble Bass", "Spectral" },
        { "Riddim Hall", "Space & Width" },
        { "Ensemble Wide Growl", "Space & Width" },
        { "Wide Movement", "Space & Width" },
        { "Drop Slammer", "Drop & Mix" },
        { "Sub Reinforcer", "Drop & Mix" },
        { "Macro Playground", "Drop & Mix" },
        { "Halftime Kit + Wub", "Drums" },
        { "Tearout Kit + Gun", "Drums" },
        { "Tearout Mod Matrix", "Modulation" },
        { "Liquid Smear Steps", "Modulation" },
        { "Monster Vowel Scream", "Wonky & Vowels" },
        { "Slew Grit Twin-Notch", "Tearout" },
        { "Stereo Chamber Heavy Shot", "Guns & Chops" },
        { "Flesh Peeler", "Tearout" },
        { "Rubber Nose Chop", "Tearout" },
        { "Never Lets Go", "Tearout" },
        { "Cell Division", "Tearout" },
        { "Steel Throat", "Tearout" },
        { "Gnash Notch", "Tearout" },
        { "Dive Bomber Yoi", "Tearout" },
        { "Gut Punch Diode", "Tearout" },
        { "Snarl Engine", "Tearout" },
        { "Robot Gargle", "Riddim & Wubs" },
        { "Stepped Snarl Riddim", "Riddim & Wubs" },
        { "Drunk Meat Wobble", "Riddim & Wubs" },
        { "Wide Flesh Screech", "Tearout" },
        { "Throat Ripper", "Tearout" },
        { "Wook Whistle", "Wonky & Vowels" },
        { "Wook Gloop Slide", "Wonky & Vowels" },
        { "Alert Mainstage", "Heavy Bass" },
        { "Arc Welder Comb", "Tearout" },
        { "Zigzag Throat Vibrato", "Tearout" },
        { "Stutter Pull-Up", "Tearout" },
        { "Riddim Pocket Square", "Riddim & Wubs" },
        { "Riddim Stepped Seq Wub", "Riddim & Wubs" },
        { "Riddim Speed-Up Wub", "Riddim & Wubs" },
        { "Wonk Walk Vowels", "Wonky & Vowels" },
        { "Yoi Factory", "Wonky & Vowels" },
        { "Monster Mouth", "Wonky & Vowels" },
        { "Robot Speech", "Wonky & Vowels" },
        { "Throat Singer", "Wonky & Vowels" },
        { "Drunk Vowel Wander", "Wonky & Vowels" },
        { "Seq Vowel Talk", "Wonky & Vowels" },
        { "Wonky Pitch Wah", "Wonky & Vowels" },
        { "Formant Shift Glider", "Wonky & Vowels" },
        { "Bouncy Bubble Vowel", "Wonky & Vowels" },
        { "Rust Bucket Comb", "Tearout" },
        { "Chainsaw Formant", "Tearout" },
        { "Fold Grinder", "Tearout" },
        { "Dual Comb Gnaw", "Tearout" },
        { "Snapping Jaw Gate", "Tearout" },
        { "Ringing Teeth", "Tearout" },
        { "Rectified Howl", "Tearout" },
        { "Glitch Gnasher", "Tearout" },
        { "Twelve Gauge", "Guns & Chops" },
        { "Laser Burst Chop", "Guns & Chops" },
        { "Shotgun Stutter", "Guns & Chops" },
        { "Metal Plate Shots", "Guns & Chops" },
        { "Cannon Halftime", "Guns & Chops" },
        { "Random Fire", "Guns & Chops" },
        { "Triplet Trigger", "Guns & Chops" },
        { "Freaky Organ Tear", "Spectral" },
        { "Freaky Vowel Spectra", "Spectral" },
        { "Freaky Bell Harmonics", "Spectral" },
        { "Freaky Comb Spectrum", "Spectral" },
        { "Freaky Saw Climber", "Spectral" },
        { "Smear Cloud Bass", "Spectral" },
        { "Smear Attack Reverse", "Spectral" },
        { "Suppressed Smooth Riddim", "Spectral" },
        { "Suppress Sidechain Pump", "Spectral" },
        { "Tape Warp Spectral", "Spectral" },
        { "Cathedral Wub", "Space & Width" },
        { "Dotted Echo Growl", "Space & Width" },
        { "Small Room Punch", "Space & Width" },
        { "Haas Wide Screech", "Space & Width" },
        { "Six Voice Ensemble", "Space & Width" },
        { "Ping Pong Pan", "Space & Width" },
        { "Tremolo Hall", "Space & Width" },
        { "Mono Centre Tight", "Space & Width" },
        { "Width Breathing", "Space & Width" },
        { "Drop Glue Master", "Drop & Mix" },
        { "Sidechain Ducker", "Drop & Mix" },
        { "Body Boost Growl", "Drop & Mix" },
        { "Fizz Lifter", "Drop & Mix" },
        { "Thump Focus", "Drop & Mix" },
        { "Low Focus Tighten", "Drop & Mix" },
        { "Slam Limiter Riddim", "Drop & Mix" },
        { "Clean Sub Splitter", "Drop & Mix" },
        { "Gentle Master Polish", "Drop & Mix" },
        { "Talking Chatterbox", "Wonky & Vowels" },
        { "Throat Gossip", "Wonky & Vowels" },
        { "Robot Mumbler", "Wonky & Vowels" },
        { "Monster Ventriloquist", "Wonky & Vowels" },
        { "Yoi Puppet Mouth", "Wonky & Vowels" },
        { "Throat Duck Call", "Wonky & Vowels" },
        { "Talking Kazoo", "Wonky & Vowels" },
        { "Talking Talkbox", "Wonky & Vowels" },
        { "Talking Grumble", "Wonky & Vowels" },
        { "Talking Babble", "Wonky & Vowels" },
        { "Talking Parrot", "Wonky & Vowels" },
        { "Yoi Yodel", "Wonky & Vowels" },
        { "Throat Gobble", "Wonky & Vowels" },
        { "Talking Blabber", "Wonky & Vowels" },
        { "Monster Squawk", "Wonky & Vowels" },
        { "Talking Wah Pedal", "Wonky & Vowels" },
        { "Throat Burble", "Wonky & Vowels" },
        { "Talking Natter", "Wonky & Vowels" },
        { "Robot Prattle", "Wonky & Vowels" },
        { "Yoi Jabber", "Wonky & Vowels" },
        { "Jawbreaker", "Tearout" },
        { "Bonesaw", "Tearout" },
        { "Meat Hook", "Tearout" },
        { "Gut Ripper", "Tearout" },
        { "Iron Maw", "Tearout" },
        { "Scrap Yard", "Tearout" },
        { "Rust Eater", "Tearout" },
        { "Chain Gnasher", "Tearout" },
        { "Skull Drill", "Tearout" },
        { "Razor Wire", "Tearout" },
        { "Steel Fang", "Tearout" },
        { "Shrapnel Throat", "Tearout" },
        { "Tank Tread", "Tearout" },
        { "Crowbar", "Tearout" },
        { "Wrecker", "Tearout" },
        { "Junkyard Howl", "Tearout" },
        { "Pipe Bomb", "Tearout" },
        { "Sawblade", "Tearout" },
        { "Grindstone", "Tearout" },
        { "Bone Crusher", "Tearout" },
        { "Rebar", "Tearout" },
        { "Hacksaw", "Tearout" },
        { "Hollow-Point Random Fire", "Guns & Chops" },
        { "Shrapnel Machine Gun", "Guns & Chops" },
        { "Rail Double Tap", "Guns & Chops" },
        { "Hollow-Point Stutter", "Guns & Chops" },
        { "Plasma Gunshot", "Guns & Chops" },
        { "Tracer Triplet Burst", "Guns & Chops" },
        { "Shrapnel Halftime Cannon", "Guns & Chops" },
        { "Shrapnel Random Fire", "Guns & Chops" },
        { "Hollow-Point Halftime Cannon", "Guns & Chops" },
        { "Buckshot Gunshot", "Guns & Chops" },
        { "Recoil Double Tap", "Guns & Chops" },
        { "Shrapnel Double Tap", "Guns & Chops" },
        { "Recoil Machine Gun", "Guns & Chops" },
        { "Tracer Stutter", "Guns & Chops" },
        { "Recoil Random Fire", "Guns & Chops" },
        { "Rail Halftime Cannon", "Guns & Chops" },
        { "Freaky Organ Snarl", "Spectral" },
        { "Freaky Vowel Snarl", "Spectral" },
        { "Smear Ghost", "Spectral" },
        { "Freaky Square Snarl", "Spectral" },
        { "Freaky Vowel Tilt", "Spectral" },
        { "Freaky Square Smear", "Spectral" },
        { "Freaky Noise Morph", "Spectral" },
        { "Freaky Comb Scan", "Spectral" },
        { "Freaky Vowel Morph", "Spectral" },
        { "Tape Spectra Melt", "Spectral" },
        { "Freaky Square Tilt", "Spectral" },
        { "Freaky Bell Smear", "Spectral" },
        { "Freaky Bell Tilt", "Spectral" },
        { "Suppressed Growl", "Spectral" },
        { "Freaky Bell Snarl", "Spectral" },
        { "Freaky Noise Snarl", "Spectral" },
        { "Stadium Ensemble Wub", "Space & Width" },
        { "Wide Ensemble Growl", "Space & Width" },
        { "Vast Haas Spread Riddim", "Space & Width" },
        { "Wide Room Growl", "Space & Width" },
        { "Cavern Tremolo Growl", "Space & Width" },
        { "Vast Tremolo Wub", "Space & Width" },
        { "Vast Haas Spread Wub", "Space & Width" },
        { "Stadium Ensemble Riddim", "Space & Width" },
        { "Vast Auto-Pan Riddim", "Space & Width" },
        { "Cavern Echo Riddim", "Space & Width" },
        { "Vast Room Bass", "Space & Width" },
        { "Wide Tremolo Growl", "Space & Width" },
        { "Slam Glue", "Drop & Mix" },
        { "Air Lift Glue", "Drop & Mix" },
        { "Octave Floor Glue", "Drop & Mix" },
        { "Low Focus Glue", "Drop & Mix" },
        { "Sub Weight Booster", "Drop & Mix" },
        { "Low Focus Booster", "Drop & Mix" },
        { "Octave Floor Polish", "Drop & Mix" },
        { "Body Push Glue", "Drop & Mix" },
        { "Duck Pump Master", "Drop & Mix" },
        { "Thump Finisher", "Drop & Mix" },
        { "Low Focus Finisher", "Drop & Mix" },
        { "Slam Polish", "Drop & Mix" }
    };
    const auto name = getProgramNameConst (index);
    if (name.startsWith ("Synth:")) return "Bass Synth";
    if (name.startsWith ("Colour:")) return "Colour Bass";
    if (name.startsWith ("Riser") || name.startsWith ("Build & Drop") || name.startsWith ("Studio:")) return "Risers & Drops";
    if (name.startsWith ("Pitch:")) return "Pitch";
    if (name.startsWith ("Heavy:")) return "Heavy Bass";
    if (name.startsWith ("Wobble:")) return "Riddim & Wubs";
    if (name.startsWith ("Chill:")) return "Chillstep";
    if (name.startsWith ("Flow:")) return "Flowing";
    if (name.startsWith ("Rack:")) return "Rack FX";
    if (name.startsWith ("Loop:") || name.startsWith ("Scatter:")) return "Loop & Granular";
    if (name.startsWith ("Kit:")) return "Drums";
    for (auto prefix : { "Seq:", "Env:", "Random:", "LFO:", "Gate:", "Macro:", "Drunk:", "Draw:" })
        if (name.startsWith (prefix)) return "Modulation";
    const auto it = cats.find (name);
    return it != cats.end() ? it->second : "More";
}

//==============================================================================
// User presets: the full parameter state as XML, in Documents/Ripsaw/Presets
File RipsawAudioProcessor::userPresetFolder()
{
    return File::getSpecialLocation (File::userDocumentsDirectory).getChildFile ("Ripsaw").getChildFile ("Presets");
}

bool RipsawAudioProcessor::saveUserPreset (const File& file)
{
    syncCustomStateToTree();
    auto state = apvts.copyState();
    state.removeProperty ("theme", nullptr);
    state.removeProperty ("program", nullptr);
    auto xml = state.createXml();
    if (xml == nullptr) return false;
    file.getParentDirectory().createDirectory();
    if (! xml->writeTo (file)) return false;
    userPresetName = file.getFileNameWithoutExtension();
    return true;
}

bool RipsawAudioProcessor::loadUserPreset (const File& file)
{
    auto xml = XmlDocument::parse (file);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return false;
    const auto theme = apvts.state.getProperty ("theme");
    const auto savedLocks = rip::GlobalLocks::capture (apvts, globalLocks, customMacros);
    std::array<int, rip::CustomMacroState::kNumCcSlots> savedCc;
    { const SpinLock::ScopedLockType sl (customStateLock); savedCc = customMacros.midiCc; }

    // start from defaults so presets saved by older versions load cleanly
    for (auto* param : getParameters())
        if (auto* r = dynamic_cast<RangedAudioParameter*> (param))
            r->setValueNotifyingHost (r->getDefaultValue());
    apvts.replaceState (ValueTree::fromXml (*xml));
    if (! theme.isVoid()) apvts.state.setProperty ("theme", theme, nullptr);
    const File wav (apvts.state.getProperty ("freakyWav").toString());
    if (wav.existsAsFile()) loadFreakyFile (wav);
    static const char* sKeys[] { "synWavA", "synWavB", "synWavN" };
    for (int i = 0; i < 3; ++i)
    {
        const File sf (apvts.state.getProperty (sKeys[i]).toString());
        if (sf.existsAsFile()) bassSynth.loadUserWav (sf, i);
    }
    loadCustomStateFromTree();
    {
        // Keep user's hardware MIDI CC bindings if preset did not define any
        const SpinLock::ScopedLockType sl (customStateLock);
        bool hasAnyCc = false;
        for (int v : customMacros.midiCc) if (v >= 0) { hasAnyCc = true; break; }
        if (! hasAnyCc) customMacros.midiCc = savedCc;
        for (int i = 0; i < rip::CustomMacroState::kNumCcSlots; ++i)
            midiCcAtomics[(size_t) i].store (customMacros.midiCc[(size_t) i], std::memory_order_relaxed);
    }
    if (savedLocks.mask.anyLocked())
    {
        rip::CustomMacroState cmCopy;
        { const SpinLock::ScopedLockType sl (customStateLock); cmCopy = customMacros; }
        rip::GlobalLocks::restore (apvts, savedLocks, cmCopy);
        setCustomMacros (cmCopy);
    }
    if (auto* mm = apvts.getParameter ("morphMode")) mm->setValueNotifyingHost (0.0f);
    {
        const bool specOnNow = p.fkOn->load() > 0.5f || p.dnOn->load() > 0.5f || p.flOn->load() > 0.5f;
        const bool cbSpecNow = rip::ColourEngine::usesSpectral (getColourParams());
        latencySamples = osLatency + (specOnNow ? rip::SpectralEngine::N : 0) + (cbSpecNow ? rip::ColourEngine::N : 0);
        hostLatency.store (latencySamples);
        setLatencySamples (latencySamples);
    }
    userPresetName = file.getFileNameWithoutExtension();
    return true;
}

String RipsawAudioProcessor::getCurrentPresetKey() const
{
    if (userPresetName.isNotEmpty()) return "U:" + userPresetName;
    const auto nm = getProgramNameConst (currentProgram);
    return nm.isNotEmpty() ? ("F:" + nm) : "F:Init";
}

String RipsawAudioProcessor::getCurrentPresetDisplayName() const
{
    if (userPresetName.isNotEmpty()) return userPresetName;
    const auto nm = getProgramNameConst (currentProgram);
    return nm.isNotEmpty() ? nm : "Init";
}

std::vector<rip::PresetEntry> RipsawAudioProcessor::buildPresetCatalog() const
{
    std::vector<rip::PresetEntry> out;
    const auto& list = presets();
    auto& bs = const_cast<rip::BrowserStore&> (browserStore);
    bs.ensureLoaded();

    for (const auto& cat : programCategoryOrder())
    {
        for (int i = 0; i < (int) list.size(); ++i)
        {
            if (getProgramCategory (i) != cat) continue;
            rip::PresetEntry e;
            e.isUser = false;
            e.factoryIndex = i;
            e.name = list[(size_t) i].name;
            e.key = "F:" + e.name;
            e.category = cat;
            e.author = "Ripsaw Factory";
            rip::deriveFactoryTags (e.name, e.category, list[(size_t) i].values, e.engineTags, e.charTags);
            e.userTags = bs.getCustomTags (e.key);
            out.push_back (std::move (e));
        }
    }

    const auto folder = userPresetFolder();
    if (folder.isDirectory())
    {
        Array<File> files;
        for (const auto& f : folder.findChildFiles (File::findFiles, false, "*.ripsaw"))
            files.add (f);
        std::sort (files.begin(), files.end(),
                   [] (const File& a, const File& b) { return a.getFileName().compareIgnoreCase (b.getFileName()) < 0; });
        for (const auto& f : files)
        {
            rip::PresetEntry e;
            e.isUser = true;
            e.userFile = f;
            e.name = f.getFileNameWithoutExtension();
            e.key = "U:" + e.name;
            const auto meta = rip::BrowserStore::readUserPresetMeta (f);
            e.category = meta.category.isNotEmpty() ? meta.category : "User";
            e.author = meta.author;
            e.notes = meta.notes;
            e.userTags = rip::BrowserStore::parseCsvTags (meta.tags);
            for (const auto& ct : bs.getCustomTags (e.key))
                e.userTags.addIfNotAlreadyThere (ct);
            if (auto xml = XmlDocument::parse (f))
            {
                for (auto* child : xml->getChildIterator())
                {
                    if (! child->hasTagName ("PARAM")) continue;
                    const auto pid = child->getStringAttribute ("id");
                    const float pv = (float) child->getDoubleAttribute ("value", 0.0);
                    if (pid == "synOn" && pv > 0.5f) e.engineTags.addIfNotAlreadyThere ("Synth");
                    else if (pid == "cbOn" && pv > 0.5f) e.engineTags.addIfNotAlreadyThere ("Colour");
                    else if (pid == "dsOn" && pv > 0.5f) e.engineTags.addIfNotAlreadyThere ("Drop Studio");
                    else if ((pid == "fkOn" || pid == "dnOn" || pid == "flOn") && pv > 0.5f) e.engineTags.addIfNotAlreadyThere ("Spectral");
                    else if (pid == "gsOn" && pv > 0.5f) e.engineTags.addIfNotAlreadyThere ("GunSmith");
                    else if (pid == "drOn" && pv > 0.5f) e.engineTags.addIfNotAlreadyThere ("Drums");
                }
            }
            if (e.engineTags.isEmpty()) e.engineTags.add ("Bass FX");
            out.push_back (std::move (e));
        }
    }
    return out;
}

//==============================================================================
// A/B compare: two complete states you can flip between
void RipsawAudioProcessor::abSelect (int slot)
{
    slot = jlimit (0, 1, slot);
    if (slot == abSlot) return;
    abState[abSlot].reset();
    getStateInformation (abState[abSlot]);
    if (abState[slot].getSize() == 0)
        abState[slot] = abState[abSlot];          // first visit: B starts as a copy of A
    else
        setStateInformation (abState[slot].getData(), (int) abState[slot].getSize());
    abSlot = slot;
}

void RipsawAudioProcessor::abCopyToOther()
{
    auto& other = abState[1 - abSlot];
    other.reset();
    getStateInformation (other);
}

//==============================================================================
// Dual Preset Morphing, Global Locks, Custom Macros, MIDI CC & 64-Step Undo/Redo
void RipsawAudioProcessor::captureMorphSlot (int kind, int slot, const String& customLabel)
{
    const String lbl = customLabel.isNotEmpty() ? customLabel : getCurrentPresetDisplayName();
    morphEngine.slotRef (kind, slot) = rip::PresetMorphEngine::captureFromProcessor (*this, lbl);
}

bool RipsawAudioProcessor::loadFactoryPresetToMorphSlot (int kind, int slot, int programIdx)
{
    const auto& list = presets();
    if (! isPositiveAndBelow (programIdx, (int) list.size())) return false;
    const auto& pr = list[(size_t) programIdx];
    morphEngine.slotRef (kind, slot) = rip::PresetMorphEngine::captureFromFactoryValues (*this, apvts, pr.values, pr.name);
    return true;
}

bool RipsawAudioProcessor::loadUserPresetToMorphSlot (int kind, int slot, const File& file)
{
    auto xml = XmlDocument::parse (file);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return false;
    std::map<String, float> rawVals;
    for (auto* ch : xml->getChildIterator())
        if (ch->hasTagName ("PARAM"))
            rawVals[ch->getStringAttribute ("id")] = (float) ch->getDoubleAttribute ("value", 0.0);

    rip::MorphSnapshot snap;
    snap.label = file.getFileNameWithoutExtension();
    snap.valid = true;
    for (auto* base : getParameters())
    {
        auto* prm = dynamic_cast<AudioProcessorParameterWithID*> (base);
        auto* rPrm = dynamic_cast<RangedAudioParameter*> (base);
        if (prm == nullptr || rPrm == nullptr) continue;
        auto it = rawVals.find (prm->paramID);
        if (it != rawVals.end()) snap.norm.push_back (rPrm->convertTo0to1 (it->second));
        else                     snap.norm.push_back (rPrm->getDefaultValue());
    }
    morphEngine.slotRef (kind, slot) = std::move (snap);
    return true;
}

void RipsawAudioProcessor::applyMorphFromParams()
{
    const int mode = (int) p.morphMode->load();
    if (mode <= 0) return;

    std::vector<float> cur, blended;
    cur.reserve ((size_t) morphEngine.schemaSize());
    for (auto* base : getParameters())
        if (auto* rPrm = dynamic_cast<RangedAudioParameter*> (base))
            cur.push_back (rPrm->getValue());

    const bool safeMode = p.morphSafe->load() > 0.5f;
    if (! morphEngine.computeBlendedNormalized (mode, p.morphAB->load(), p.morphX->load(), p.morphY->load(),
                                              safeMode, cur, blended, &globalLocks))
        return;

    applyingMorphOrUndo.store (true, std::memory_order_relaxed);
    const auto& ids = morphEngine.getParamIds();
    for (size_t i = 0; i < ids.size() && i < blended.size(); ++i)
    {
        if (std::abs (blended[i] - cur[i]) > 1e-4f)
            if (auto* prm = apvts.getParameter (ids[i]))
                prm->setValueNotifyingHost (blended[i]);
    }
    applyingMorphOrUndo.store (false, std::memory_order_relaxed);
}

void RipsawAudioProcessor::commitMorph()
{
    applyMorphFromParams();
    applyingMorphOrUndo.store (true, std::memory_order_relaxed);
    if (auto* mm = apvts.getParameter ("morphMode")) mm->setValueNotifyingHost (0.0f);
    applyingMorphOrUndo.store (false, std::memory_order_relaxed);
    pushUndoSnapshot ("Commit Morph", false);
}

void RipsawAudioProcessor::randomizeMorphCorners (const std::vector<rip::PresetEntry>& pool)
{
    if (pool.empty()) return;
    Random r;
    std::vector<int> idxs ((size_t) pool.size());
    for (size_t i = 0; i < pool.size(); ++i) idxs[i] = (int) i;
    for (int s = 0; s < 4; ++s)
    {
        const int pickIdx = idxs.empty() ? 0 : idxs[(size_t) r.nextInt ((int) idxs.size())];
        const auto& e = pool[(size_t) pickIdx];
        if (e.isUser) loadUserPresetToMorphSlot (1, s, e.userFile);
        else          loadFactoryPresetToMorphSlot (1, s, e.factoryIndex);
        if (s < 2)
            morphEngine.slotRef (0, s) = morphEngine.slotRef (1, s);
    }
}

void RipsawAudioProcessor::setGlobalLocks (rip::GlobalLocks l)
{
    globalLocks = l;
    apvts.state.setProperty ("globalLocks", globalLocks.toBitmask(), nullptr);
}

void RipsawAudioProcessor::setCustomMacros (const rip::CustomMacroState& s)
{
    {
        const SpinLock::ScopedLockType sl (customStateLock);
        customMacros = s;
        macroBuiltIn = s.builtInOn;
        for (int i = 0; i < rip::CustomMacroState::kNumCcSlots; ++i)
            midiCcAtomics[(size_t) i].store (s.midiCc[(size_t) i], std::memory_order_relaxed);
    }
    apvts.state.setProperty ("customMacros", s.toString(), nullptr);
}

rip::CustomMacroState RipsawAudioProcessor::getCustomMacros() const
{
    const SpinLock::ScopedLockType sl (customStateLock);
    return customMacros;
}

void RipsawAudioProcessor::armMidiLearn (int ccSlot)
{
    if (ccSlot < -1 || ccSlot >= rip::CustomMacroState::kNumCcSlots) ccSlot = -1;
    midiLearnSlot.store (ccSlot, std::memory_order_relaxed);
}

void RipsawAudioProcessor::clearMidiCc (int ccSlot)
{
    if (! isPositiveAndBelow (ccSlot, rip::CustomMacroState::kNumCcSlots)) return;
    auto cm = getCustomMacros();
    cm.midiCc[(size_t) ccSlot] = -1;
    setCustomMacros (cm);
}

void RipsawAudioProcessor::handleAsyncUpdate()
{
    setLatencySamples (hostLatency.load());
    processPendingMidiAndMorph();
}

void RipsawAudioProcessor::processPendingMidiAndMorph()
{
    if (midiPending.exchange (false, std::memory_order_relaxed))
    {
        const int learnedSlot = lastLearnedSlot.exchange (-1, std::memory_order_relaxed);
        const int learnedCc   = lastLearnedCc.exchange (-1, std::memory_order_relaxed);
        if (isPositiveAndBelow (learnedSlot, rip::CustomMacroState::kNumCcSlots) && learnedCc >= 0)
        {
            auto cm = getCustomMacros();
            cm.midiCc[(size_t) learnedSlot] = learnedCc;
            setCustomMacros (cm);
        }
        static const char* ccParamIds[rip::CustomMacroState::kNumCcSlots] {
            "mcFilth", "mcWub", "mcSpread", "mcSpace", "mcCrush", "mcChaos", "perfX", "perfY", "morphAB"
        };
        for (int sl = 0; sl < rip::CustomMacroState::kNumCcSlots; ++sl)
        {
            if (pendingCcDirty[(size_t) sl].exchange (false, std::memory_order_relaxed))
            {
                const float v = jlimit (0.0f, 1.0f, pendingCcValue[(size_t) sl].load (std::memory_order_relaxed));
                if (auto* prm = apvts.getParameter (ccParamIds[sl]))
                    prm->setValueNotifyingHost (v);
            }
        }
    }

    if (morphDirty.exchange (false, std::memory_order_relaxed))
        applyMorphFromParams();

    if (dropAutoCreatePending.exchange (false, std::memory_order_relaxed))
        triggerAutoCreateDrop();
    if (dropMorphPending.exchange (false, std::memory_order_relaxed))
        applyDropMorphAmount (dropMorphPendingAmt.load (std::memory_order_relaxed));
}

void RipsawAudioProcessor::pushUndoSnapshot (const String& label, bool coalesce)
{
    if (applyingMorphOrUndo.load (std::memory_order_relaxed)) return;
    MemoryBlock mb;
    getStateInformation (mb);
    undoHistory.push (label, mb, coalesce);
}

bool RipsawAudioProcessor::undoState (String* outLabel)
{
    MemoryBlock mb;
    String lbl;
    if (! undoHistory.undo (mb, lbl)) return false;
    applyingMorphOrUndo.store (true, std::memory_order_relaxed);
    setStateInformation (mb.getData(), (int) mb.getSize());
    applyingMorphOrUndo.store (false, std::memory_order_relaxed);
    if (outLabel != nullptr) *outLabel = lbl;
    return true;
}

bool RipsawAudioProcessor::redoState (String* outLabel)
{
    MemoryBlock mb;
    String lbl;
    if (! undoHistory.redo (mb, lbl)) return false;
    applyingMorphOrUndo.store (true, std::memory_order_relaxed);
    setStateInformation (mb.getData(), (int) mb.getSize());
    applyingMorphOrUndo.store (false, std::memory_order_relaxed);
    if (outLabel != nullptr) *outLabel = lbl;
    return true;
}

bool RipsawAudioProcessor::jumpUndoState (int idx, String* outLabel)
{
    MemoryBlock mb;
    String lbl;
    if (! undoHistory.jumpTo (idx, mb, lbl)) return false;
    applyingMorphOrUndo.store (true, std::memory_order_relaxed);
    setStateInformation (mb.getData(), (int) mb.getSize());
    applyingMorphOrUndo.store (false, std::memory_order_relaxed);
    if (outLabel != nullptr) *outLabel = lbl;
    return true;
}

//==============================================================================
int RipsawAudioProcessor::getNumPrograms() { return (int) presets().size(); }

const String RipsawAudioProcessor::getProgramNameConst (int index) const
{
    const auto& list = presets();
    return isPositiveAndBelow (index, (int) list.size()) ? String (list[(size_t) index].name) : String();
}

void RipsawAudioProcessor::setCurrentProgram (int index)
{
    const auto& list = presets();
    if (! isPositiveAndBelow (index, (int) list.size())) return;

    const auto savedLocks = rip::GlobalLocks::capture (apvts, globalLocks, customMacros);
    std::array<int, rip::CustomMacroState::kNumCcSlots> savedCc;
    { const SpinLock::ScopedLockType sl (customStateLock); savedCc = customMacros.midiCc; }

    currentProgram = index;
    userPresetName.clear();

    for (auto* param : getParameters())
        if (auto* r = dynamic_cast<RangedAudioParameter*> (param))
            r->setValueNotifyingHost (r->getDefaultValue());

    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* r = apvts.getParameter (id))
            r->setValueNotifyingHost (r->convertTo0to1 (value));

    rip::CustomMacroState nextCm;
    nextCm.resetDefaults();
    nextCm.midiCc = savedCc;
    if (savedLocks.mask.anyLocked())
        rip::GlobalLocks::restore (apvts, savedLocks, nextCm);
    setCustomMacros (nextCm);

    if (auto* mm = apvts.getParameter ("morphMode")) mm->setValueNotifyingHost (0.0f);
    resetDrawCurves();   // factory presets use the default drawn shapes

    const bool specOnNow = p.fkOn->load() > 0.5f || p.dnOn->load() > 0.5f || p.flOn->load() > 0.5f;
    const bool cbSpecNow = rip::ColourEngine::usesSpectral (getColourParams());
    latencySamples = osLatency + (specOnNow ? rip::SpectralEngine::N : 0) + (cbSpecNow ? rip::ColourEngine::N : 0);
    hostLatency.store (latencySamples);
    setLatencySamples (latencySamples);
}

//==============================================================================
// FORGE: build a fresh, musically sensible patch in a chosen style from one press.
void RipsawAudioProcessor::forge (int style)
{
    const auto savedLocks = rip::GlobalLocks::capture (apvts, globalLocks, customMacros);
    Random r;
    auto set = [this] (const char* id, float v)
    {
        if (auto* prm = apvts.getParameter (id))
            prm->setValueNotifyingHost (prm->convertTo0to1 (v));
    };
    auto rnd = [&r] (float lo, float hi) { return lo + (hi - lo) * r.nextFloat(); };
    auto chance = [&r] (float pr) { return r.nextFloat() < pr; };
    auto pick = [&r] (std::initializer_list<int> opts) { return (float) *(opts.begin() + r.nextInt ((int) opts.size())); };

    // keep the user's gain staging
    const float in = p.inGain->load(), out = p.outGain->load(), mx = p.mix->load();
    for (auto* param : getParameters())
        if (auto* ra = dynamic_cast<RangedAudioParameter*> (param))
            ra->setValueNotifyingHost (ra->getDefaultValue());
    set ("inGain", in); set ("outGain", out); set ("mix", mx);

    set ("ottOn", 1.f);
    set ("distCrunch", rnd (-0.3f, 0.6f));
    set ("lfoSmooth", rnd (1.0f, 10.0f));

    switch (style)
    {
        case Riddim:
        {
            set ("distMode", pick ({ 0, 3, 7, 1, 8 })); set ("distDrive", rnd (12.f, 22.f)); set ("distTone", rnd (6000.f, 12000.f));
            if (chance (0.4f)) set ("distSplit", rnd (90.f, 180.f));
            set ("filtOn", 1.f); set ("filtType", pick ({ 0, 4, 5, 1 })); set ("filtCutoff", rnd (150.f, 500.f));
            set ("filtReso", rnd (0.4f, 0.7f)); set ("filtLfo", rnd (0.5f, 0.85f));
            if (chance (0.6f)) set ("lfoPattern", pick ({ 1, 2, 3, 4, 6 })); else set ("lfoRate", pick ({ 3, 4, 5, 6 }));
            set ("lfoShape", pick ({ 0, 1, 7, 7, 4 })); set ("lfoSkew", rnd (-0.3f, 0.4f));
            if (chance (0.5f))
            {
                set ("phsOn", 1.f); set ("phsMode", 1.f); set ("phsRate", rnd (0.05f, 0.4f)); set ("phsDepth", rnd (0.5f, 0.9f));
                set ("phsFb", rnd (0.5f, 0.85f)); set ("phsCentre", rnd (300.f, 900.f)); set ("phsMix", rnd (0.5f, 0.9f));
            }
            if (chance (0.35f)) { set ("fmtOn", 1.f); set ("fmtBank", pick ({ 0, 1 })); set ("fmtVowel", rnd (0.f, 4.f)); set ("fmtLfo", rnd (0.f, 0.5f)); set ("fmtMix", rnd (0.4f, 0.8f)); }
            if (chance (0.4f)) { set ("lfo2Rate", pick ({ 1, 2 })); set ("lfo2Shape", pick ({ 3, 1 })); set ("m2Vol", rnd (0.4f, 0.8f)); }
            if (chance (0.4f)) { set ("subOn", 1.f); set ("subFreq", rnd (70.f, 110.f)); }
            if (chance (0.6f)) { set ("dspOn", 1.f); set ("dspAmount", rnd (8.f, 28.f)); set ("dspFreq", rnd (200.f, 700.f)); set ("dspPinch", rnd (0.3f, 1.5f)); set ("dspFb", rnd (0.f, 0.4f)); }
            if (chance (0.3f)) { set ("spOn", 1.f); set ("spMode", pick ({ 1, 2, 0 })); set ("spMix", rnd (0.15f, 0.3f)); }
            if (chance (0.35f)) { set ("pbOn", 1.f); set ("pbMode", pick ({ 1, 1, 4 })); set ("pbBend", pick ({ -12, -7, 7, 12 })); set ("pbTime", rnd (0.3f, 0.6f)); }
            set ("ottDepth", rnd (0.4f, 0.7f));
            break;
        }
        case Tearout:
        {
            set ("distMode", pick ({ 6, 7, 5, 8, 9, 10, 11 })); set ("distDrive", rnd (20.f, 34.f)); set ("distBias", rnd (-0.2f, 0.3f));
            if (chance (0.4f)) set ("distSplit", rnd (85.f, 160.f));
            set ("combOn", 1.f); set ("combFreq", rnd (90.f, 420.f)); set ("combFb", chance (0.2f) ? -rnd (0.7f, 0.9f) : rnd (0.75f, 0.93f));
            set ("combDamp", rnd (0.1f, 0.45f)); set ("combLfo", rnd (0.f, 0.5f)); set ("combSpread", rnd (0.f, 0.6f)); set ("combMix", rnd (0.45f, 0.7f));
            if (chance (0.5f)) { set ("fmtOn", 1.f); set ("fmtBank", pick ({ 2, 4 })); set ("fmtVowel", rnd (0.f, 4.f)); set ("fmtLfo", rnd (0.5f, 0.9f)); set ("fmtMix", rnd (0.5f, 0.85f)); }
            if (chance (0.5f))
            {
                set ("filtOn", 1.f); set ("filtType", pick ({ 1, 3, 6, 7 })); set ("filtCutoff", rnd (600.f, 1600.f));
                set ("filtReso", rnd (0.4f, 0.65f)); set ("filtLfo", rnd (0.4f, 0.8f)); set ("filtEnv", rnd (0.f, 0.4f));
            }
            if (chance (0.4f)) set ("lfoPattern", pick ({ 5, 7, 2 })); else set ("lfoRate", pick ({ 5, 6, 7, 8 }));
            set ("lfoShape", pick ({ 6, 2, 5, 4 })); set ("lfoChaos", rnd (0.f, 0.4f));
            if (chance (0.4f)) { set ("lfo2Rate", pick ({ 1, 2, 4 })); set ("lfo2Shape", pick ({ 0, 1, 5 })); set ("m2Drive", rnd (0.2f, 0.6f)); set ("m2Comb", rnd (-0.4f, 0.4f)); }
            if (chance (0.6f)) { set ("subOn", 1.f); set ("subFreq", rnd (80.f, 120.f)); }
            if (chance (0.5f)) { set ("dtOn", 1.f); set ("dtSlam", rnd (2.f, 8.f)); set ("dtSub", rnd (0.f, 0.6f)); set ("dtGrowl", rnd (0.f, 4.f)); }
            set ("ottDepth", rnd (0.7f, 1.0f));
            break;
        }
        case Wonky:
        {
            set ("distMode", pick ({ 3, 0, 6, 2, 9 })); set ("distDrive", rnd (8.f, 18.f));
            set ("fmtOn", 1.f); set ("fmtBank", pick ({ 1, 2, 3 })); set ("fmtVowel", rnd (0.f, 3.f)); set ("fmtLfo", rnd (0.7f, 1.0f));
            set ("fmtReso", rnd (0.5f, 0.8f)); set ("fmtShift", rnd (-5.f, 5.f)); set ("fmtMix", rnd (0.6f, 1.0f));
            if (chance (0.5f)) set ("lfoPattern", pick ({ 3, 8, 7 })); else set ("lfoRate", pick ({ 3, 5, 4 }));
            set ("lfoShape", pick ({ 6, 1, 7, 5 })); set ("lfoSkew", rnd (-0.6f, 0.6f)); set ("lfoChaos", rnd (0.2f, 0.6f));
            if (chance (0.4f)) { set ("fkOn", 1.f); set ("fkShape", pick ({ 1, 3, 4, 5, 6 })); set ("fkShift", rnd (0.5f, 3.0f)); set ("fkLfo", rnd (-0.8f, 0.8f)); }
            if (chance (0.3f)) { set ("pbOn", 1.f); set ("pbMode", pick ({ 3, 6, 5 })); set ("pbBend", pick ({ -12, -5, 5, 7, 12 })); }
            if (chance (0.5f)) { set ("filtOn", 1.f); set ("filtType", pick ({ 0, 1, 5 })); set ("filtCutoff", rnd (300.f, 900.f)); set ("filtReso", rnd (0.4f, 0.65f)); set ("filtLfo", rnd (0.3f, 0.7f)); }
            if (chance (0.4f)) { set ("phsOn", 1.f); set ("phsRate", rnd (0.1f, 1.5f)); set ("phsLfo", rnd (0.f, 0.7f)); set ("phsFb", rnd (0.4f, 0.8f)); }
            if (chance (0.5f)) { set ("lfo2Rate", pick ({ 0, 1, 3 })); set ("lfo2Shape", pick ({ 1, 5, 0 })); set ("m2Vowel", rnd (0.3f, 1.0f)); set ("m2Cutoff", rnd (-0.4f, 0.5f)); }
            set ("ottDepth", rnd (0.35f, 0.6f));
            break;
        }
        case Colour:
        {
            set ("distMode", pick ({ 0, 3, 7 })); set ("distDrive", rnd (12.f, 20.f));
            set ("filtOn", 1.f); set ("filtType", 0.f); set ("filtCutoff", rnd (220.f, 480.f));
            set ("filtReso", rnd (0.45f, 0.65f)); set ("filtLfo", rnd (0.45f, 0.80f));
            set ("lfoRate", pick ({ 3, 4, 5 })); set ("lfoShape", pick ({ 0, 1, 7 }));
            set ("ottDepth", rnd (0.55f, 0.80f));
            forgeColour (r.nextInt (6));
            break;
        }
        default: // Gunshot
        {
            set ("distMode", pick ({ 1, 7, 6 })); set ("distDrive", rnd (16.f, 28.f));
            set ("gateOn", 1.f); set ("gatePattern", (float) r.nextInt (10)); set ("gateRate", pick ({ 2, 2, 3, 4, 1 }));
            set ("gateLen", rnd (0.3f, 0.8f)); set ("gateRel", rnd (8.f, 40.f)); set ("gatePunch", rnd (0.6f, 1.0f));
            if (chance (0.4f)) set ("gateSwing", rnd (0.2f, 0.6f));
            if (chance (0.4f)) set ("gateVary", rnd (0.2f, 0.6f));
            buildGun();
            set ("gunLevel", rnd (0.45f, 0.8f));
            if (chance (0.5f)) { set ("combOn", 1.f); set ("combFreq", rnd (150.f, 1200.f)); set ("combFb", rnd (0.6f, 0.9f)); set ("combLfo", rnd (0.f, 1.0f)); set ("combMix", rnd (0.3f, 0.6f)); }
            if (chance (0.5f)) { set ("filtOn", 1.f); set ("filtType", 1.f); set ("filtCutoff", rnd (600.f, 1400.f)); set ("filtLfo", 0.f); set ("filtEnv", rnd (0.3f, 0.7f)); }
            set ("lfoRate", pick ({ 5, 6, 7 })); set ("lfoShape", pick ({ 2, 6, 4 }));
            set ("ottDepth", rnd (0.6f, 0.9f));
            break;
        }
    }

    if (style != Gunshot && chance (0.5f))
    {
        static const char* dests[] { "filtCutoff", "fmtVowel", "combFreq", "distDrive", "dspFreq", "phsCentre" };
        const int di = rip::modDestIndex (dests[r.nextInt (6)]);
        set ("m1Src", (float) rip::SrcSeq);
        set ("m1Dst", (float) (di + 1));
        set ("m1Amt", rnd (0.15f, 0.45f) * (chance (0.25f) ? -1.0f : 1.0f));
        set ("seqRate", pick ({ 4, 5, 6 }));
        set ("seqGlide", rnd (0.0f, 0.4f));
        for (int s = 0; s < rip::kSeqSteps; ++s)
            set (("seq" + String (s + 1)).toRawUTF8(), chance (0.35f) ? 0.0f : r.nextFloat());
    }

    // sometimes finish the patch with one FX rack effect
    if (chance (0.35f))
    {
        switch (r.nextInt (5))
        {
            case 0:  set ("crOn", 1.f); set ("crRate", rnd (4000.f, 14000.f)); set ("crBits", rnd (6.f, 11.f)); set ("crMix", rnd (0.3f, 0.7f)); break;
            case 1:  set ("rmOn", 1.f); set ("rmFreq", rnd (40.f, 400.f)); set ("rmShape", rnd (0.f, 0.6f)); set ("rmMix", rnd (0.2f, 0.5f)); break;
            case 2:  set ("fsOn", 1.f); set ("fsShift", rnd (-250.f, 250.f)); set ("fsFb", rnd (0.f, 0.4f)); set ("fsMix", rnd (0.25f, 0.5f)); break;
            case 3:  set ("trOn", 1.f); set ("trAttack", rnd (0.2f, 0.8f)); set ("trSustain", rnd (-0.5f, 0.2f)); break;
            default: set ("glOn", 1.f); set ("glGrid", pick ({ 1, 2 })); set ("glRate", pick ({ 1, 2, 3 })); set ("glChance", rnd (0.15f, 0.35f)); break;
        }
    }

    if (savedLocks.mask.anyLocked())
    {
        auto cmCopy = getCustomMacros();
        rip::GlobalLocks::restore (apvts, savedLocks, cmCopy);
        setCustomMacros (cmCopy);
    }
}

// FREAKY: turn a WAV's harmonic content into the filter shape.
bool RipsawAudioProcessor::loadFreakyFile (const File& file)
{
    AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr || reader->lengthInSamples < 16) return false;

    constexpr int order = 11, size = 1 << order;
    const int length = (int) jmin ((int64) size, reader->lengthInSamples);
    // long files: analyse a slice from a quarter of the way in, where there is usually sound
    const int64 start = reader->lengthInSamples > 4 * size ? reader->lengthInSamples / 4 : 0;
    AudioBuffer<float> audio ((int) reader->numChannels, size);
    audio.clear();
    reader->read (&audio, 0, length, start, true, true);

    std::vector<float> data ((size_t) (2 * size), 0.0f);
    for (int i = 0; i < length; ++i)
    {
        float v = 0.0f;
        for (int c = 0; c < audio.getNumChannels(); ++c) v += audio.getSample (c, i);
        // short files are treated as one wavetable cycle (no window); long ones get a Hann window
        const float w = reader->lengthInSamples > size ? 0.5f - 0.5f * std::cos (MathConstants<float>::twoPi * (float) i / (float) length) : 1.0f;
        data[(size_t) i] = v * w;
    }
    dsp::FFT fft (order);
    fft.performFrequencyOnlyForwardTransform (data.data());

    // a single-cycle wavetable of L samples has harmonic h at bin h * size / L
    const double binPerHarmonic = reader->lengthInSamples <= size ? (double) size / (double) length : 1.0;
    std::vector<float> harmonics ((size_t) rip::SpectralEngine::tableSize, 0.0f);
    for (int h = 1; h < rip::SpectralEngine::tableSize; ++h)
    {
        const int bin = (int) std::round ((double) h * binPerHarmonic);
        if (bin < size / 2) harmonics[(size_t) h] = data[(size_t) bin];
    }
    spectral.setUserTable (harmonics);
    apvts.state.setProperty ("freakyWav", file.getFullPathName(), nullptr);
    return true;
}

void RipsawAudioProcessor::setParam (const char* id, float value)
{
    if (auto* prm = apvts.getParameter (id))
        prm->setValueNotifyingHost (prm->convertTo0to1 (value));
}

rip::GunParams RipsawAudioProcessor::getGunParams() const
{
    rip::GunParams g;
    g.level = p.gunLevel->load();
    g.tOn = p.gsTOn->load() > 0.5f; g.bOn = p.gsBOn->load() > 0.5f; g.nOn = p.gsNOn->load() > 0.5f; g.hOn = p.gsHOn->load() > 0.5f;
    g.crack = p.gsCrack->load(); g.crackTone = p.gunTone->load(); g.crackDecMs = p.gsCrackDec->load();
    g.body = p.gsBody->load(); g.pitch = p.gsPitch->load(); g.drop = p.gsDrop->load(); g.bodyDecMs = p.gunDecay->load(); g.metal = p.gsMetal->load();
    g.tail = p.gsTail->load(); g.tailTone = p.gsTailTone->load(); g.tailDecMs = p.gsTailDec->load(); g.tailRing = p.gsTailRing->load();
    g.high = p.gsHigh->load(); g.highTune = p.gsHighTune->load(); g.highSweep = p.gsHighSweep->load(); g.highDecMs = p.gsHighDec->load();
    g.width = p.gsWidth->load(); g.reso = p.gsReso->load(); g.resoFreq = p.gsResoFreq->load();
    g.sub = p.gsSub->load(); g.humanize = p.gsHumanize->load();
    g.wavOn = p.gsWavOn->load() > 0.5f; g.wavLvl = p.gsWavLvl->load(); g.wavPitch = p.gsWavPitch->load();
    return g;
}

rip::DrumParams RipsawAudioProcessor::getDrumParams (int d) const
{
    rip::DrumParams r;
    d = jlimit (0, rip::kNumDrums - 1, d);
    r.punch = p.drPunch[d]->load(); r.decay = p.drDecay[d]->load(); r.pitch = p.drPitch[d]->load();
    r.tone = p.drTone[d]->load(); r.level = p.drVol[d]->load();
    r.pan = p.drPan[d]->load(); r.drive = p.drDrive[d]->load();
    r.toFx = p.drToFx[d]->load() > 0.5f; r.choke = p.drChoke[d]->load() > 0.5f;
    return r;
}

rip::DropStudioParams RipsawAudioProcessor::getDropStudioParams() const
{
    rip::DropStudioParams d;
    d.on = p.dsOn->load() > 0.5f;
    d.solo = p.dsSolo->load() > 0.5f;
    d.trig = (int) p.dsTrig->load();
    d.bars = (int) p.dsBars->load();
    d.key = (int) p.dsKey->load();
    d.gap = (int) p.dsGap->load();
    d.gapMode = (int) p.dsGapMode->load();
    d.curveShape = (int) p.dsCurveShape->load();
    d.level = p.dsLevel->load();
    d.tension = p.dsTension->load();
    d.intensity = p.dsIntensity->load();

    d.toneOn = p.dsToneOn->load() > 0.5f;
    d.toneMode = (int) p.dsToneMode->load();
    d.toneLvl = p.dsToneLvl->load();
    d.toneRange = p.dsToneRange->load();
    d.toneChar = p.dsToneChar->load();
    d.tonePulse = p.dsTonePulse->load();
    d.toneTone = p.dsToneTone->load();
    d.toneStart = roundToInt (p.dsToneStart->load());
    d.toneGate = p.dsToneGate->load();
    d.toneGateRate = (int) p.dsToneGateRate->load();

    d.noiseOn = p.dsNoiseOn->load() > 0.5f;
    d.noiseMode = (int) p.dsNoiseMode->load();
    d.noiseLvl = p.dsNoiseLvl->load();
    d.noiseFreq = p.dsNoiseFreq->load();
    d.noiseReso = p.dsNoiseReso->load();
    d.noiseMotion = p.dsNoiseMotion->load();
    d.noiseSuck = p.dsNoiseSuck->load();
    d.noiseColor = p.dsNoiseColor->load();

    d.rollOn = p.dsRollOn->load() > 0.5f;
    d.rollMode = (int) p.dsRollMode->load();
    d.rollLvl = p.dsRollLvl->load();
    d.rollAccel = p.dsRollAccel->load();
    d.rollPitch = p.dsRollPitch->load();
    d.rollTight = p.dsRollTight->load();
    d.rollTone = p.dsRollTone->load();
    d.rollVel = p.dsRollVel->load();
    d.rollSpread = p.dsRollSpread->load();
    d.rollFlam = p.dsRollFlam->load();

    d.fxOn = p.dsFxOn->load() > 0.5f;
    d.fxTail = (int) p.dsFxTail->load();
    d.fxHp = p.dsFxHp->load();
    d.fxWash = p.dsFxWash->load();
    d.fxStutter = p.dsFxStutter->load();
    d.fxPitch = p.dsFxPitch->load();
    d.fxWidth = p.dsFxWidth->load();
    d.fxDip = p.dsFxDip->load();

    d.impOn = p.dsImpOn->load() > 0.5f;
    d.impMode = (int) p.dsImpMode->load();
    d.impLvl = p.dsImpLvl->load();
    d.impSub = p.dsImpSub->load();
    d.impDive = p.dsImpDive->load();
    d.impDecay = p.dsImpDecay->load();
    d.impDown = p.dsImpDown->load();
    d.impPunch = p.dsImpPunch->load();
    d.impPump = p.dsImpPump->load();
    d.impWidth = p.dsImpWidth->load();
    d.tagOn = p.dsTagOn->load() > 0.5f;
    d.tagLvl = p.dsTagLvl->load();
    d.dropSndOn = p.dsDropSndOn->load() > 0.5f;
    d.dropSndMode = (int) p.dsDropSndMode->load();
    d.dropSndLvl = p.dsDropSndLvl->load();
    d.dropSndPitch = p.dsDropSndPitch->load();
    return d;
}

void RipsawAudioProcessor::rollDropLayer (int layer)
{
    Random r;
    auto rnd = [&r] (float lo, float hi) { return lo + (hi - lo) * r.nextFloat(); };
    switch (layer)
    {
        case 0: // Tone Synth
            setParam ("dsToneOn", 1.0f);
            setParam ("dsToneMode", (float) r.nextInt (8));
            setParam ("dsToneLvl", rnd (0.45f, 0.85f));
            setParam ("dsToneRange", (float) (r.nextInt (4) * 12 + 12));
            setParam ("dsToneChar", rnd (0.2f, 0.9f));
            setParam ("dsTonePulse", rnd (0.0f, 0.7f));
            setParam ("dsToneTone", rnd (2800.0f, 14000.0f));
            setParam ("dsToneStart", (float) (r.nextInt (3) - 1));
            setParam ("dsToneGate", r.nextFloat() < 0.45f ? rnd (0.3f, 0.9f) : 0.0f);
            setParam ("dsToneGateRate", (float) r.nextInt (5));
            break;
        case 1: // Noise & Air
            setParam ("dsNoiseOn", 1.0f);
            setParam ("dsNoiseMode", (float) r.nextInt (12));
            setParam ("dsNoiseLvl", rnd (0.45f, 0.85f));
            setParam ("dsNoiseFreq", rnd (0.45f, 1.0f));
            setParam ("dsNoiseReso", rnd (0.15f, 0.75f));
            setParam ("dsNoiseMotion", rnd (0.15f, 0.9f));
            setParam ("dsNoiseSuck", rnd (0.35f, 1.0f));
            setParam ("dsNoiseColor", rnd (-0.4f, 0.6f));
            break;
        case 2: // Build Roll
            setParam ("dsRollOn", 1.0f);
            setParam ("dsRollMode", (float) r.nextInt (14));
            setParam ("dsRollLvl", rnd (0.5f, 0.85f));
            setParam ("dsRollAccel", rnd (0.45f, 0.95f));
            setParam ("dsRollPitch", rnd (4.0f, 18.0f));
            setParam ("dsRollTight", rnd (0.3f, 0.85f));
            setParam ("dsRollTone", rnd (0.25f, 0.85f));
            setParam ("dsRollVel", rnd (0.45f, 0.95f));
            setParam ("dsRollSpread", rnd (0.2f, 0.85f));
            setParam ("dsRollFlam", rnd (0.1f, 0.7f));
            break;
        case 3: // Track Build FX
            setParam ("dsFxOn", 1.0f);
            setParam ("dsFxTail", (float) r.nextInt (3));
            setParam ("dsFxHp", rnd (0.35f, 0.9f));
            setParam ("dsFxWash", rnd (0.25f, 0.85f));
            setParam ("dsFxStutter", r.nextFloat() < 0.45f ? rnd (0.35f, 0.9f) : 0.0f);
            setParam ("dsFxPitch", r.nextFloat() < 0.4f ? (float) (r.nextInt (3) * 5 + 5) : 0.0f);
            setParam ("dsFxWidth", rnd (0.15f, 0.8f));
            setParam ("dsFxDip", rnd (1.0f, 6.0f));
            break;
        default: // Drop Impact
            setParam ("dsImpOn", 1.0f);
            setParam ("dsImpMode", (float) r.nextInt (8));
            setParam ("dsImpLvl", rnd (0.65f, 0.95f));
            setParam ("dsImpSub", rnd (0.6f, 1.0f));
            setParam ("dsImpDive", rnd (0.25f, 0.85f));
            setParam ("dsImpDecay", rnd (0.8f, 2.5f));
            setParam ("dsImpDown", rnd (0.35f, 0.9f));
            setParam ("dsImpPunch", rnd (0.35f, 0.95f));
            setParam ("dsImpPump", r.nextFloat() < 0.5f ? rnd (0.25f, 0.75f) : 0.0f);
            setParam ("dsImpWidth", rnd (0.4f, 0.95f));
            break;
    }
}

void RipsawAudioProcessor::forgeDropStudio (int style)
{
    const auto savedLocks = rip::GlobalLocks::capture (apvts, globalLocks, customMacros);
    Random r;
    auto rnd = [&r] (float lo, float hi) { return lo + (hi - lo) * r.nextFloat(); };
    setParam ("dsOn", 1.0f);
    setParam ("dsLevel", 0.78f);

    for (int k = 0; k < 5; ++k) rollDropLayer (k);

    switch (jlimit (0, 9, style))
    {
        case 0: // Festival Anthem
            setParam ("dsBars", 3.0f); setParam ("dsGap", 2.0f); setParam ("dsGapMode", 2.0f); setParam ("dsCurveShape", 0.0f);
            setParam ("dsTension", rnd (0.1f, 0.5f));
            setParam ("dsToneMode", 0.0f); setParam ("dsToneRange", 24.0f); setParam ("dsToneGate", 0.35f);
            setParam ("dsNoiseMode", 5.0f); setParam ("dsNoiseSuck", rnd (0.65f, 0.95f));
            setParam ("dsRollMode", 6.0f); setParam ("dsFxTail", 2.0f); setParam ("dsFxStutter", 0.0f);
            setParam ("dsImpMode", 0.0f); setParam ("dsImpPump", 0.45f);
            break;
        case 1: // Tearout Slam
            setParam ("dsBars", 3.0f); setParam ("dsGap", 4.0f); setParam ("dsGapMode", 5.0f); setParam ("dsCurveShape", 3.0f);
            setParam ("dsTension", rnd (0.2f, 0.6f));
            setParam ("dsToneMode", 6.0f); setParam ("dsToneChar", rnd (0.6f, 0.95f));
            setParam ("dsNoiseMode", 2.0f); setParam ("dsRollMode", 5.0f); setParam ("dsRollAccel", rnd (0.7f, 0.95f));
            setParam ("dsFxPitch", 7.0f); setParam ("dsFxTail", 0.0f);
            setParam ("dsImpMode", 5.0f); setParam ("dsImpPunch", rnd (0.7f, 1.0f));
            break;
        case 2: // Riddim Laser
            setParam ("dsBars", 2.0f); setParam ("dsGap", 2.0f); setParam ("dsGapMode", 6.0f); setParam ("dsCurveShape", 4.0f);
            setParam ("dsTension", rnd (-0.1f, 0.3f));
            setParam ("dsToneMode", 4.0f); setParam ("dsToneGate", 0.7f); setParam ("dsNoiseMode", 3.0f);
            setParam ("dsRollMode", 3.0f); setParam ("dsFxStutter", rnd (0.4f, 0.8f)); setParam ("dsFxTail", 0.0f);
            setParam ("dsImpMode", 7.0f);
            break;
        case 3: // Cinema Braam
            setParam ("dsBars", 4.0f); setParam ("dsGap", 3.0f); setParam ("dsGapMode", 7.0f); setParam ("dsCurveShape", 2.0f);
            setParam ("dsTension", rnd (0.0f, 0.4f));
            setParam ("dsToneMode", 7.0f); setParam ("dsNoiseMode", 1.0f);
            setParam ("dsRollMode", 1.0f); setParam ("dsFxWash", rnd (0.6f, 0.9f)); setParam ("dsFxTail", 1.0f);
            setParam ("dsImpMode", 6.0f); setParam ("dsImpDecay", rnd (1.8f, 3.0f));
            break;
        case 4: // Shepard Climb
            setParam ("dsBars", 4.0f); setParam ("dsGap", 3.0f); setParam ("dsGapMode", 2.0f); setParam ("dsCurveShape", 1.0f);
            setParam ("dsTension", rnd (-0.1f, 0.25f));
            setParam ("dsToneMode", 1.0f); setParam ("dsToneRange", 36.0f);
            setParam ("dsNoiseMode", 1.0f); setParam ("dsRollMode", 4.0f);
            setParam ("dsFxTail", 1.0f); setParam ("dsImpMode", 0.0f);
            break;
        case 5: // Fakeout Drop
            setParam ("dsBars", 3.0f); setParam ("dsGap", 4.0f); setParam ("dsGapMode", 4.0f); setParam ("dsCurveShape", 3.0f);
            setParam ("dsTension", rnd (0.3f, 0.7f));
            setParam ("dsToneMode", 5.0f); setParam ("dsNoiseMode", 5.0f); setParam ("dsNoiseSuck", rnd (0.7f, 1.0f));
            setParam ("dsRollMode", 6.0f); setParam ("dsFxPitch", 12.0f); setParam ("dsFxTail", 0.0f);
            setParam ("dsImpMode", 1.0f);
            break;
        case 6: // Sub Rumble
            setParam ("dsBars", 3.0f); setParam ("dsGap", 3.0f); setParam ("dsGapMode", 7.0f); setParam ("dsCurveShape", 3.0f);
            setParam ("dsTension", rnd (0.2f, 0.6f));
            setParam ("dsToneMode", 7.0f); setParam ("dsToneStart", -1.0f);
            setParam ("dsNoiseMode", 6.0f); setParam ("dsNoiseLvl", 0.80f);
            setParam ("dsRollMode", 7.0f); setParam ("dsImpMode", 6.0f); setParam ("dsImpSub", 0.92f);
            break;
        case 7: // Laser Rain
            setParam ("dsBars", 2.0f); setParam ("dsGap", 2.0f); setParam ("dsGapMode", 3.0f); setParam ("dsCurveShape", 4.0f);
            setParam ("dsTension", rnd (0.0f, 0.4f));
            setParam ("dsToneMode", 4.0f); setParam ("dsToneGate", 0.65f);
            setParam ("dsNoiseMode", 8.0f); setParam ("dsNoiseLvl", 0.78f);
            setParam ("dsRollMode", 10.0f); setParam ("dsImpMode", 3.0f);
            break;
        case 8: // Amen Break
            setParam ("dsBars", 2.0f); setParam ("dsGap", 1.0f); setParam ("dsGapMode", 5.0f); setParam ("dsCurveShape", 1.0f);
            setParam ("dsTension", rnd (0.1f, 0.4f));
            setParam ("dsToneMode", 3.0f); setParam ("dsNoiseMode", 5.0f);
            setParam ("dsRollMode", 12.0f); setParam ("dsRollLvl", 0.85f); setParam ("dsImpMode", 1.0f);
            break;
        default: // Auto-Morph Drop
            setParam ("dsBars", 3.0f); setParam ("dsGap", 2.0f); setParam ("dsGapMode", 2.0f); setParam ("dsCurveShape", 0.0f);
            setParam ("dsTension", rnd (0.2f, 0.55f));
            setParam ("dsToneMode", 5.0f); setParam ("dsNoiseMode", 10.0f);
            setParam ("dsRollMode", 9.0f); setParam ("dsImpMode", 7.0f);
            setParam ("dsDropAutoMode", 4.0f); setParam ("dsAutoEvolve", 0.45f);
            break;
    }

    if (savedLocks.mask.anyLocked())
    {
        auto cmCopy = getCustomMacros();
        rip::GlobalLocks::restore (apvts, savedLocks, cmCopy);
        setCustomMacros (cmCopy);
    }
}

bool RipsawAudioProcessor::exportDropStudioWav (const File& file, int exportMode)
{
    return rip::DropStudio::exportWav (file, getDropStudioParams(),
                                       uiSampleRate.load() > 1000.0 ? uiSampleRate.load() : 48000.0,
                                       uiBpm.load() > 20.0 ? uiBpm.load() : 140.0,
                                       exportMode, &dropStudio);
}

bool RipsawAudioProcessor::exportDropStudioStems (const File& folder, const String& baseName)
{
    return rip::DropStudio::exportStemsWav (folder, baseName, getDropStudioParams(),
                                            uiSampleRate.load() > 1000.0 ? uiSampleRate.load() : 48000.0,
                                            uiBpm.load() > 20.0 ? uiBpm.load() : 140.0,
                                            &dropStudio);
}

bool RipsawAudioProcessor::loadGunWav (const File& file)
{
    if (! gunVoice.loadUserWav (file)) return false;
    apvts.state.setProperty ("gunWav", file.getFullPathName(), nullptr);
    return true;
}

bool RipsawAudioProcessor::exportGunWav (const File& file)
{
    return rip::GunVoice::exportGunWav (file, getGunParams(),
                                        uiSampleRate.load() > 1000.0 ? uiSampleRate.load() : 48000.0,
                                        &gunVoice);
}

bool RipsawAudioProcessor::loadDropTagWav (const File& file)
{
    if (! dropStudio.loadTagWav (file)) return false;
    apvts.state.setProperty ("dsTagWav", file.getFullPathName(), nullptr);
    return true;
}

bool RipsawAudioProcessor::loadDropSoundWav (const File& file)
{
    if (! dropStudio.loadDropWav (file)) return false;
    apvts.state.setProperty ("dsDropWav", file.getFullPathName(), nullptr);
    return true;
}

bool RipsawAudioProcessor::captureLiveAudioToDrop()
{
    if (dropCapMask <= 0 || dropCapBuf[0].empty()) return false;
    const int capLen = dropCapMask + 1;
    const int takeLen = jmin (capLen, (int) (jmax (8000.0, sr) * 1.5));
    const int w = dropCapWrite;
    std::vector<float> tmpL ((size_t) takeLen), tmpR ((size_t) takeLen);
    float pk = 0.0f;
    for (int i = 0; i < takeLen; ++i)
    {
        const int idx = (w - takeLen + i) & dropCapMask;
        const float lv = dropCapBuf[0][(size_t) idx];
        const float rv = dropCapBuf[1][(size_t) idx];
        tmpL[(size_t) i] = lv;
        tmpR[(size_t) i] = rv;
        pk = jmax (pk, jmax (std::abs (lv), std::abs (rv)));
    }
    if (pk < 1.0e-5f) return false;
    const int maxTrim = takeLen - 1;
    int start = 0;
    while (start < maxTrim && jmax (std::abs (tmpL[(size_t) start]), std::abs (tmpR[(size_t) start])) < pk * 0.01f)
        ++start;
    const int outLen = jmax (1, takeLen - start);
    std::vector<float> outL ((size_t) outLen), outR ((size_t) outLen);
    const float invPk = 1.0f / pk;
    for (int i = 0; i < outLen; ++i)
    {
        outL[(size_t) i] = tmpL[(size_t) (start + i)] * invPk;
        outR[(size_t) i] = tmpR[(size_t) (start + i)] * invPk;
    }
    dropStudio.setDropWav (std::move (outL), std::move (outR), jmax (8000.0, sr), "Live Capture");
    setParam ("dsDropSndOn", 1.0f);
    return true;
}

bool RipsawAudioProcessor::bounceCurrentPatchToDrop()
{
    MemoryBlock mb;
    getStateInformation (mb);
    auto temp = std::make_unique<RipsawAudioProcessor>();
    temp->setStateInformation (mb.getData(), (int) mb.getSize());

    const double bsr = jlimit (44100.0, 96000.0, sr);
    constexpr int block = 256;
    temp->setPlayConfigDetails (getTotalNumInputChannels(), getTotalNumOutputChannels(), bsr, block);
    temp->prepareToPlay (bsr, block);
    temp->setParam ("dsOn", 0.0f);
    temp->setParam ("dsDropSndOn", 0.0f);

    const int key = jlimit (0, 11, (int) p.dsKey->load());
    const int midiN = 36 + key;
    const double freqHz = 440.0 * std::exp2 ((double) (midiN - 69) / 12.0);
    const bool useCarrier = (p.synOn->load() < 0.5f && p.drOn->load() < 0.5f && p.gsOn->load() < 0.5f);

    const int totalSamples = (int) (bsr * 1.5);
    const int noteOffSample = (int) (bsr * 1.05);
    std::vector<float> tmpL ((size_t) totalSamples, 0.0f), tmpR ((size_t) totalSamples, 0.0f);
    AudioBuffer<float> buf (2, block);
    MidiBuffer midi;
    double phase = 0.0;
    const double phaseInc = freqHz / bsr;
    bool sentOff = false;

    for (int pos = 0; pos < totalSamples; pos += block)
    {
        const int len = jmin (block, totalSamples - pos);
        buf.setSize (2, len, false, false, true);
        buf.clear();
        midi.clear();

        if (! useCarrier)
        {
            if (pos == 0)
                midi.addEvent (MidiMessage::noteOn (1, midiN, (uint8) 120), 0);
            if (! sentOff && pos + len > noteOffSample)
            {
                midi.addEvent (MidiMessage::noteOff (1, midiN), jmax (0, noteOffSample - pos));
                sentOff = true;
            }
        }
        else
        {
            for (int i = 0; i < len; ++i)
            {
                const int idx = pos + i;
                float env = 1.0f;
                if (idx < 512) env = (float) idx / 512.0f;
                else if (idx >= noteOffSample)
                    env = jmax (0.0f, 1.0f - (float) (idx - noteOffSample) / (float) jmax (1, totalSamples - noteOffSample));
                const float saw = (float) (2.0 * phase - 1.0) * 0.5f * env;
                buf.setSample (0, i, saw);
                buf.setSample (1, i, saw);
                phase += phaseInc;
                if (phase >= 1.0) phase -= 1.0;
            }
        }

        temp->processBlock (buf, midi);
        const float* rl = buf.getReadPointer (0);
        const float* rr = buf.getReadPointer (1);
        for (int i = 0; i < len; ++i)
        {
            tmpL[(size_t) (pos + i)] = rl[i];
            tmpR[(size_t) (pos + i)] = rr[i];
        }
    }

    float pk = 0.0f;
    for (int i = 0; i < totalSamples; ++i)
        pk = jmax (pk, jmax (std::abs (tmpL[(size_t) i]), std::abs (tmpR[(size_t) i])));
    if (pk < 1.0e-5f) return false;

    const int maxTrim = totalSamples - 1;
    int start = 0;
    while (start < maxTrim && jmax (std::abs (tmpL[(size_t) start]), std::abs (tmpR[(size_t) start])) < pk * 0.01f)
        ++start;
    const int outLen = jmax (1, totalSamples - start);
    std::vector<float> outL ((size_t) outLen), outR ((size_t) outLen);
    const float invPk = 1.0f / pk;
    for (int i = 0; i < outLen; ++i)
    {
        outL[(size_t) i] = tmpL[(size_t) (start + i)] * invPk;
        outR[(size_t) i] = tmpR[(size_t) (start + i)] * invPk;
    }

    dropStudio.setDropWav (std::move (outL), std::move (outR), bsr, "Bounce: " + getCurrentPresetDisplayName());
    setParam ("dsDropSndOn", 1.0f);
    return true;
}

void RipsawAudioProcessor::captureDropPatchSlot (int which, const String& customLabel)
{
    const int idx = jlimit (0, 1, which);
    const String lbl = customLabel.isNotEmpty() ? customLabel : getCurrentPresetDisplayName();
    dropPatchSnap[(size_t) idx] = rip::PresetMorphEngine::captureFromProcessor (*this, lbl);
}

bool RipsawAudioProcessor::loadFactoryToDropSlot (int which, int programIdx)
{
    const auto& list = presets();
    if (! isPositiveAndBelow (programIdx, (int) list.size())) return false;
    const auto& pr = list[(size_t) programIdx];
    dropPatchSnap[(size_t) jlimit (0, 1, which)] =
        rip::PresetMorphEngine::captureFromFactoryValues (*this, apvts, pr.values, pr.name);
    return true;
}

bool RipsawAudioProcessor::loadUserToDropSlot (int which, const File& file)
{
    auto xml = XmlDocument::parse (file);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return false;
    std::map<String, float> rawVals;
    for (auto* ch : xml->getChildIterator())
        if (ch->hasTagName ("PARAM"))
            rawVals[ch->getStringAttribute ("id")] = (float) ch->getDoubleAttribute ("value", 0.0);

    rip::MorphSnapshot snap;
    snap.label = file.getFileNameWithoutExtension();
    snap.valid = true;
    for (auto* base : getParameters())
    {
        auto* prm = dynamic_cast<AudioProcessorParameterWithID*> (base);
        auto* rPrm = dynamic_cast<RangedAudioParameter*> (base);
        if (prm == nullptr || rPrm == nullptr) continue;
        auto it = rawVals.find (prm->paramID);
        snap.norm.push_back (it != rawVals.end() ? rPrm->convertTo0to1 (it->second) : rPrm->getDefaultValue());
    }
    dropPatchSnap[(size_t) jlimit (0, 1, which)] = std::move (snap);
    return true;
}

void RipsawAudioProcessor::applyDropMorphAmount (float amount01)
{
    if (applyingMorphOrUndo.load (std::memory_order_relaxed)) return;
    const float t = jlimit (0.0f, 1.0f, amount01);
    if (! dropPatchSnap[0].valid || ! dropPatchSnap[1].valid) return;

    std::vector<float> cur, blended;
    cur.reserve ((size_t) morphEngine.schemaSize());
    for (auto* base : getParameters())
        if (auto* rPrm = dynamic_cast<RangedAudioParameter*> (base))
            cur.push_back (rPrm->getValue());

    const bool safeMode = p.morphSafe->load() > 0.5f;
    if (! morphEngine.computePairBlend (dropPatchSnap[0], dropPatchSnap[1], t, safeMode,
                                        true /*skipDropStudio*/, cur, blended, &globalLocks))
        return;

    applyingMorphOrUndo.store (true, std::memory_order_relaxed);
    const auto& ids = morphEngine.getParamIds();
    for (size_t i = 0; i < ids.size() && i < blended.size(); ++i)
    {
        if (std::abs (blended[i] - cur[i]) > 1e-4f)
            if (auto* prm = apvts.getParameter (ids[i]))
                prm->setValueNotifyingHost (blended[i]);
    }
    if (auto* dmPrm = apvts.getParameter ("dsDropMorph"))
        if (std::abs (dmPrm->getValue() - t) > 1e-3f)
            dmPrm->setValueNotifyingHost (t);
    lastDsMorphVal = t;
    applyingMorphOrUndo.store (false, std::memory_order_relaxed);
}

void RipsawAudioProcessor::triggerAutoCreateDrop()
{
    if (! dropPatchSnap[1].valid)
        captureDropPatchSlot (1, "Drop Seed");

    const float evolve = jlimit (0.05f, 0.85f, p.dsAutoEvolve->load());
    const bool safeMode = p.morphSafe->load() > 0.5f;
    Random localRng;
    morphEngine.mutateSnapshot (dropPatchSnap[1], evolve, safeMode, true /*skipDropStudio*/, &globalLocks, localRng);
    dropPatchSnap[1].label = "Evolved Drop";
    applyDropMorphAmount (1.0f);
}

void RipsawAudioProcessor::setCustomLfo (const rip::CustomLfoCurve& c)
{
    { const SpinLock::ScopedLockType sl (customStateLock); customLfo = c; }
    apvts.state.setProperty ("lfoCustom", c.toString(), nullptr);
}

static juce::Identifier drawKey (int idx)
{
    return idx >= rip::kNumDrawEnvs ? juce::Identifier ("drawKey") : juce::Identifier ("drawEnv" + String (idx + 1));
}

rip::DrawCurve RipsawAudioProcessor::getDrawCurve (int idx) const
{
    const SpinLock::ScopedLockType sl (customStateLock);
    return idx >= rip::kNumDrawEnvs ? drawState.key : drawState.env[(size_t) jlimit (0, rip::kNumDrawEnvs - 1, idx)];
}

void RipsawAudioProcessor::setDrawCurve (int idx, const rip::DrawCurve& c)
{
    idx = jlimit (0, rip::kNumDrawEnvs, idx);
    {
        const SpinLock::ScopedLockType sl (customStateLock);
        (idx == rip::kNumDrawEnvs ? drawState.key : drawState.env[(size_t) idx]) = c;
    }
    drawVersion.fetch_add (1, std::memory_order_release);
    apvts.state.setProperty (drawKey (idx), c.toString(), nullptr);
}

void RipsawAudioProcessor::resetDrawCurves()
{
    rip::DrawState d;
    { const SpinLock::ScopedLockType sl (customStateLock); drawState = d; }
    drawVersion.fetch_add (1, std::memory_order_release);
    for (int i = 0; i <= rip::kNumDrawEnvs; ++i)
        apvts.state.setProperty (drawKey (i), (i == rip::kNumDrawEnvs ? d.key : d.env[(size_t) i]).toString(), nullptr);
}

void RipsawAudioProcessor::setCustomGate (const rip::CustomGateGrid& g)
{
    { const SpinLock::ScopedLockType sl (customStateLock); customGate = g; }
    apvts.state.setProperty ("gateCustom", g.toString(), nullptr);
}

void RipsawAudioProcessor::setDrumSeq (const rip::DrumSeqGrid& s)
{
    { const SpinLock::ScopedLockType sl (customStateLock); drumSeq = s; }
    apvts.state.setProperty ("drumSeqCustom", s.toString(), nullptr);
}

void RipsawAudioProcessor::loadDrumSeqPreset (int drum, int patIdx)
{
    rip::DrumSeqGrid copy;
    {
        const SpinLock::ScopedLockType sl (customStateLock);
        drumSeq.loadFromPresetPattern (drum, patIdx);
        copy = drumSeq;
    }
    apvts.state.setProperty ("drumSeqCustom", copy.toString(), nullptr);
}

void RipsawAudioProcessor::syncCustomStateToTree()
{
    rip::CustomLfoCurve l; rip::CustomGateGrid g; rip::DrumSeqGrid s; rip::CustomMacroState cm;
    { const SpinLock::ScopedLockType sl (customStateLock); l = customLfo; g = customGate; s = drumSeq; cm = customMacros; }
    apvts.state.setProperty ("lfoCustom", l.toString(), nullptr);
    apvts.state.setProperty ("gateCustom", g.toString(), nullptr);
    apvts.state.setProperty ("drumSeqCustom", s.toString(), nullptr);
    apvts.state.setProperty ("customMacros", cm.toString(), nullptr);
    apvts.state.setProperty ("globalLocks", globalLocks.toBitmask(), nullptr);
    rip::DrawState d;
    { const SpinLock::ScopedLockType sl (customStateLock); d = drawState; }
    for (int i = 0; i <= rip::kNumDrawEnvs; ++i)
        apvts.state.setProperty (drawKey (i), (i == rip::kNumDrawEnvs ? d.key : d.env[(size_t) i]).toString(), nullptr);
}

void RipsawAudioProcessor::loadCustomStateFromTree()
{
    rip::CustomLfoCurve l; l.resetDefault();
    rip::CustomGateGrid g;
    rip::DrumSeqGrid s;
    for (int d = 0; d < rip::kNumDrums; ++d) s.loadFromPresetPattern (d, (int) p.drPat[d]->load());
    l.fromString (apvts.state.getProperty ("lfoCustom").toString());
    g.fromString (apvts.state.getProperty ("gateCustom").toString());
    s.fromString (apvts.state.getProperty ("drumSeqCustom").toString());
    rip::CustomMacroState cm;
    cm.fromString (apvts.state.getProperty ("customMacros").toString());
    rip::DrawState dw;   // states saved before the Draw page fall back to the default shapes
    for (int i = 0; i < rip::kNumDrawEnvs; ++i) dw.env[(size_t) i].fromString (apvts.state.getProperty (drawKey (i)).toString());
    dw.key.fromString (apvts.state.getProperty (drawKey (rip::kNumDrawEnvs)).toString());
    {
        const SpinLock::ScopedLockType sl (customStateLock);
        customLfo = l; customGate = g; drumSeq = s; customMacros = cm; drawState = dw;
        macroBuiltIn = cm.builtInOn;
        for (int i = 0; i < rip::CustomMacroState::kNumCcSlots; ++i)
            midiCcAtomics[(size_t) i].store (cm.midiCc[(size_t) i], std::memory_order_relaxed);
    }
    drawVersion.fetch_add (1, std::memory_order_release);
    if (apvts.state.hasProperty ("globalLocks"))
        globalLocks.fromBitmask ((int) apvts.state.getProperty ("globalLocks", 0));
    const File gw (apvts.state.getProperty ("gunWav").toString());
    if (gw.existsAsFile()) gunVoice.loadUserWav (gw);
    const File tw (apvts.state.getProperty ("dsTagWav").toString());
    if (tw.existsAsFile()) dropStudio.loadTagWav (tw);
    const File dsw (apvts.state.getProperty ("dsDropWav").toString());
    if (dsw.existsAsFile()) dropStudio.loadDropWav (dsw);
}

rip::SynthParams RipsawAudioProcessor::getSynthParams() const
{
    rip::SynthParams s;
    s.on       = p.synOn->load() > 0.5f;
    s.playMode = (int) p.synPlayMode->load();
    s.glideMs  = p.synGlide->load();
    s.pbRange  = p.synPbRange->load();
    s.level    = p.synLevel->load();
    s.inBlend  = p.synInBlend->load();
    s.fmOs     = (int) p.synFmOs->load();
    s.drift    = p.synDrift->load();
    s.mpeOn    = p.synMpe->load() > 0.5f;
    s.glideMode = (int) p.synGlideMode->load();
    s.engine   = (int) p.synEngine->load();
    s.engAmt   = p.synEngAmt->load();
    s.band.on  = p.synBandOn->load() > 0.5f;
    s.band.loDec = p.synBLoDec->load() * 0.001f; s.band.loSus = p.synBLoSus->load();
    s.band.miDec = p.synBMiDec->load() * 0.001f; s.band.miSus = p.synBMiSus->load();
    s.band.hiDec = p.synBHiDec->load() * 0.001f; s.band.hiSus = p.synBHiSus->load();

    s.oscA.on         = p.synAOn->load() > 0.5f;
    s.oscA.wave       = (int) p.synAWave->load();
    s.oscA.pos        = p.synAPos->load();
    s.oscA.warpMode   = (int) p.synAWarpMode->load();
    s.oscA.warp       = p.synAWarp->load();
    s.oscA.oct        = roundToInt (p.synAOct->load());
    s.oscA.semi       = roundToInt (p.synASemi->load());
    s.oscA.uni        = roundToInt (p.synAUni->load());
    s.oscA.detune     = p.synADet->load();
    s.oscA.spread     = p.synASpread->load();
    s.oscA.level      = p.synALvl->load();
    s.oscA.phaseStart = p.synAPhase->load();
    s.oscA.phaseRand  = p.synAPhaseRand->load();
    s.oscA.uniMode    = (int) p.synAUniMode->load();
    s.oscA.filtTarget = (int) p.synAFiltTgt->load();

    s.oscB.on         = p.synBOn->load() > 0.5f;
    s.oscB.wave       = (int) p.synBWave->load();
    s.oscB.pos        = p.synBPos->load();
    s.oscB.warpMode   = (int) p.synBWarpMode->load();
    s.oscB.warp       = p.synBWarp->load();
    s.oscB.oct        = roundToInt (p.synBOct->load());
    s.oscB.semi       = roundToInt (p.synBSemi->load());
    s.oscB.uni        = roundToInt (p.synBUni->load());
    s.oscB.detune     = p.synBDet->load();
    s.oscB.spread     = p.synBSpread->load();
    s.oscB.level      = p.synBLvl->load();
    s.oscB.phaseStart = p.synBPhase->load();
    s.oscB.phaseRand  = p.synBPhaseRand->load();
    s.oscB.uniMode    = (int) p.synBUniMode->load();
    s.oscB.filtTarget = (int) p.synBFiltTgt->load();

    s.subOn         = p.synSubOn->load() > 0.5f;
    s.subShape      = (int) p.synSubShape->load();
    s.subOct        = roundToInt (p.synSubOct->load());
    s.subLvl        = p.synSubLvl->load();
    s.subDirect     = p.synSubDirect->load() > 0.5f;
    s.subFiltTarget = (int) p.synSubFiltTgt->load();

    s.nzOn         = p.synNzOn->load() > 0.5f;
    s.nzType       = (int) p.synNzType->load();
    s.nzTone       = p.synNzTone->load();
    s.nzLvl        = p.synNzLvl->load();
    s.audioToFilt  = p.synAudioToFilt->load() > 0.5f;
    s.nzFiltTarget = (int) p.synNzFiltTgt->load();

    s.filtOn    = p.synFiltOn->load() > 0.5f;
    s.filtRoute = (int) p.synFiltRoute->load();
    s.fA.mode   = (int) p.synFAMode->load();
    s.fA.cut    = p.synFACut->load();
    s.fA.res    = p.synFAReso->load();
    s.fA.drive  = p.synFADrive->load();
    s.fA.key    = p.synFAKey->load();
    s.fA.env    = p.synFAEnv->load();
    s.fB.mode   = (int) p.synFBMode->load();
    s.fB.cut    = p.synFBCut->load();
    s.fB.res    = p.synFBReso->load();
    s.fB.drive  = p.synFBDrive->load();
    s.fB.env    = p.synFBEnv->load();
    s.fB.mix    = p.synFBMix->load();

    s.env1 = { p.synE1A->load(), p.synE1D->load(), p.synE1S->load(), p.synE1R->load(), p.synE1C->load() };
    s.env2 = { p.synE2A->load(), p.synE2D->load(), p.synE2S->load(), p.synE2R->load(), p.synE2C->load() };
    s.env3 = { p.synE3A->load(), p.synE3D->load(), p.synE3S->load(), p.synE3R->load(), p.synE3Amt->load() };
    return s;
}

bool RipsawAudioProcessor::loadSynthFile (const File& file, int slot)
{
    if (! bassSynth.loadUserWav (file, slot)) return false;
    static const char* keys[] { "synWavA", "synWavB", "synWavN" };
    if (isPositiveAndBelow (slot, 3))
        apvts.state.setProperty (keys[slot], file.getFullPathName(), nullptr);
    return true;
}

String RipsawAudioProcessor::getSynthFileName (int slot) const
{
    static const char* keys[] { "synWavA", "synWavB", "synWavN" };
    if (! isPositiveAndBelow (slot, 3)) return {};
    return File (apvts.state.getProperty (keys[slot]).toString()).getFileName();
}

void RipsawAudioProcessor::rollSynthSection (int sec)
{
    Random r;
    auto rnd = [&r] (float lo, float hi) { return lo + (hi - lo) * r.nextFloat(); };
    switch (sec)
    {
        case 0:
            setParam ("synAOn", 1.0f);
            setParam ("synAWave", (float) rip::WavetableBank::pickBuiltInTable (r));
            setParam ("synAPos", rnd (0.05f, 0.90f));
            setParam ("synAWarpMode", (float) r.nextInt (13));
            setParam ("synAWarp", rnd (0.10f, 0.70f));
            setParam ("synAOct", (float) (r.nextInt (3) - 1));
            setParam ("synAUni", (float) (1 + r.nextInt (5)));
            setParam ("synADet", rnd (0.10f, 0.50f));
            setParam ("synAUniMode", (float) r.nextInt (4));
            setParam ("synAPhaseRand", r.nextFloat() < 0.4f ? rnd (0.0f, 0.5f) : 0.0f);
            break;
        case 1:
            setParam ("synBOn", 1.0f);
            setParam ("synBWave", (float) rip::WavetableBank::pickBuiltInTable (r));
            setParam ("synBPos", rnd (0.05f, 0.90f));
            setParam ("synBWarpMode", (float) r.nextInt (13));
            setParam ("synBWarp", rnd (0.10f, 0.70f));
            setParam ("synBOct", (float) (r.nextInt (3) - 1));
            setParam ("synBSemi", r.nextFloat() < 0.35f ? 7.0f : 0.0f);
            setParam ("synBLvl", rnd (0.35f, 0.85f));
            setParam ("synBUniMode", (float) r.nextInt (4));
            break;
        case 2:
            setParam ("synSubOn", 1.0f);
            setParam ("synSubShape", (float) r.nextInt (4));
            setParam ("synSubLvl", rnd (0.55f, 0.90f));
            setParam ("synNzOn", r.nextFloat() < 0.7f ? 1.0f : 0.0f);
            setParam ("synNzType", (float) r.nextInt (5));
            setParam ("synNzTone", rnd (0.20f, 0.85f));
            setParam ("synNzLvl", rnd (0.12f, 0.45f));
            break;
        case 3:
            setParam ("synFiltOn", 1.0f);
            setParam ("synFiltRoute", (float) r.nextInt (2));
            setParam ("synFAMode", (float) r.nextInt (13));
            setParam ("synFACut", rnd (220.0f, 4500.0f));
            setParam ("synFAReso", rnd (0.15f, 0.70f));
            setParam ("synFADrive", rnd (0.10f, 0.65f));
            setParam ("synFAEnv", rnd (-0.3f, 0.8f));
            setParam ("synFBMode", (float) r.nextInt (13));
            setParam ("synFBCut", rnd (300.0f, 6000.0f));
            setParam ("synFBMix", rnd (0.0f, 0.75f));
            break;
        default:
            setParam ("synE1A", rnd (0.002f, 0.06f));
            setParam ("synE1D", rnd (0.18f, 0.90f));
            setParam ("synE1S", rnd (0.15f, 0.90f));
            setParam ("synE1R", rnd (0.08f, 0.45f));
            setParam ("synE2A", rnd (0.002f, 0.12f));
            setParam ("synE2D", rnd (0.12f, 0.70f));
            setParam ("synE2S", rnd (0.05f, 0.65f));
            setParam ("synE3Amt", r.nextFloat() < 0.55f ? rnd (7.0f, 24.0f) : 0.0f);
            break;
    }
}

void RipsawAudioProcessor::forgeSynth (int style)
{
    const auto savedLocks = rip::GlobalLocks::capture (apvts, globalLocks, customMacros);
    Random r;
    auto rnd = [&r] (float lo, float hi) { return lo + (hi - lo) * r.nextFloat(); };
    setParam ("synOn", 1.0f);
    setParam ("synStyle", (float) jlimit (0, 5, style));
    setParam ("synLevel", 0.78f);
    setParam ("synSubOn", 1.0f);
    setParam ("synSubDirect", 1.0f);
    setParam ("synSubLvl", rnd (0.65f, 0.85f));
    setParam ("synFmOs", 1.0f);
    rollSynthSection (0);
    rollSynthSection (1);
    rollSynthSection (3);

    switch (style)
    {
        case 0: // Riddim
            setParam ("synPlayMode", 2.0f); setParam ("synGlide", rnd (20.0f, 55.0f));
            setParam ("synAWave", (float) (r.nextBool() ? 1 : 13)); setParam ("synAUni", 2.0f); setParam ("synAUniMode", 1.0f);
            setParam ("synFAMode", 8.0f); setParam ("synFACut", rnd (320.0f, 1100.0f)); setParam ("synFAEnv", rnd (0.45f, 0.80f));
            setParam ("synE1A", 0.004f); setParam ("synE1S", 0.85f); setParam ("synE3Amt", 0.0f);
            break;
        case 1: // Tearout
            setParam ("synPlayMode", 1.0f); setParam ("synAWave", (float) (r.nextBool() ? 14 : 21));
            setParam ("synAWarpMode", (float) (r.nextBool() ? 8 : 11)); setParam ("synAWarp", rnd (0.4f, 0.8f));
            setParam ("synFAMode", (float) (r.nextBool() ? 9 : 12)); setParam ("synFACut", rnd (220.0f, 800.0f)); setParam ("synFAReso", rnd (0.5f, 0.8f));
            setParam ("synE3Amt", rnd (12.0f, 24.0f)); setParam ("synE3D", 0.09f);
            break;
        case 2: // Neuro
            setParam ("synPlayMode", 2.0f); setParam ("synGlide", rnd (50.0f, 140.0f));
            setParam ("synAWave", 15.0f); setParam ("synAUni", 5.0f); setParam ("synAUniMode", 1.0f); setParam ("synADet", rnd (0.28f, 0.48f));
            setParam ("synFiltRoute", 1.0f); setParam ("synFAMode", 10.0f); setParam ("synFBMode", 2.0f); setParam ("synFBMix", rnd (0.4f, 0.8f));
            break;
        case 3: // Reese
            setParam ("synPlayMode", 2.0f); setParam ("synGlide", rnd (70.0f, 180.0f));
            setParam ("synAWave", 5.0f); setParam ("synAUni", 7.0f); setParam ("synAUniMode", 2.0f); setParam ("synADet", rnd (0.35f, 0.55f)); setParam ("synAOct", -1.0f);
            setParam ("synFAMode", 1.0f); setParam ("synFACut", rnd (600.0f, 1800.0f));
            break;
        case 4: // Chord
            setParam ("synPlayMode", 0.0f); setParam ("synAWave", 23.0f); setParam ("synAPos", 0.55f);
            setParam ("synAUni", 7.0f); setParam ("synAUniMode", 3.0f); setParam ("synADet", 0.35f); setParam ("synASpread", 0.95f); setParam ("synAOct", 0.0f);
            setParam ("synBUni", 5.0f); setParam ("synBSemi", 7.0f);
            setParam ("synFACut", rnd (2800.0f, 9000.0f)); setParam ("synE1R", 0.45f);
            break;
        default: // Pluck
            setParam ("synPlayMode", 0.0f); setParam ("synE1A", 0.002f); setParam ("synE1D", rnd (0.20f, 0.48f));
            setParam ("synE1S", rnd (0.0f, 0.15f)); setParam ("synE1R", 0.35f);
            setParam ("synE2D", 0.25f); setParam ("synE2S", 0.0f); setParam ("synFACut", rnd (300.0f, 900.0f)); setParam ("synFAEnv", 0.85f);
            break;
    }
    if (savedLocks.mask.anyLocked())
    {
        auto cmCopy = getCustomMacros();
        rip::GlobalLocks::restore (apvts, savedLocks, cmCopy);
        setCustomMacros (cmCopy);
    }
}

rip::ColourParams RipsawAudioProcessor::getColourParams() const
{
    rip::ColourParams c;
    c.on         = p.cbOn->load() > 0.5f;
    c.route      = (int) p.cbRoute->load();
    c.harmMode   = (int) p.cbHarmMode->load();
    c.midiHold   = p.cbMidiHold->load() > 0.5f;
    c.key        = (int) p.cbKey->load();
    c.chord      = (int) p.cbChord->load();
    c.progPreset = (int) p.cbProgPreset->load();
    c.progBars   = (int) p.cbProgBars->load();
    c.mix        = p.cbMix->load();
    c.blend      = p.cbBlend->load();
    c.subHz      = p.cbSubHz->load();
    c.customMask = roundToInt (p.cbCustomMask->load());
    for (int i = 0; i < 4; ++i)
    {
        c.pRoot[i] = (int) p.cbPRoot[i]->load();
        c.pQual[i] = (int) p.cbPQual[i]->load();
    }
    c.specSnap     = p.cbSpecSnap->load();
    c.specTilt     = p.cbSpecTilt->load();
    c.specDecay    = p.cbSpecDecay->load();
    c.specShimmer  = p.cbSpecShimmer->load();
    c.specPreserve = p.cbSpecPreserve->load();
    c.modalMode    = (int) p.cbModalMode->load();
    c.modalReso    = p.cbModalReso->load();
    c.modalInharm  = p.cbModalInharm->load();
    c.modalDamp    = p.cbModalDamp->load();
    c.modalExcite  = p.cbModalExcite->load();
    c.octave       = roundToInt (p.cbOctave->load());
    c.span         = roundToInt (p.cbSpan->load());
    c.stereo       = p.cbStereo->load();
    c.glideMs      = p.cbGlide->load();
    c.density      = p.cbDensity->load();
    c.prismMode    = (int) p.cbPrismMode->load();
    c.prismRate    = (int) p.cbPrismRate->load();
    c.prismDepth   = p.cbPrismDepth->load();
    c.prismGate    = p.cbPrismGate->load();
    c.prismPhase   = p.cbPrismPhase->load();
    c.shGlue       = p.cbShGlue->load();
    c.shWash       = p.cbShWash->load();
    c.shChorus     = p.cbShChorus->load();
    c.shAir        = p.cbShAir->load();
    c.shOutDb      = p.cbShOutDb->load();
    return c;
}

void RipsawAudioProcessor::applyColourProgPreset (int presetIdx)
{
    if (presetIdx <= 0) return;
    const int key = (int) p.cbKey->load();
    for (int i = 0; i < 4; ++i)
    {
        int r = key, q = 0;
        rip::colourProgStep (presetIdx, key, i, r, q);
        setParam (("cbP" + String (i + 1) + "Root").toRawUTF8(), (float) r);
        setParam (("cbP" + String (i + 1) + "Qual").toRawUTF8(), (float) q);
    }
}

void RipsawAudioProcessor::rollColourSection (int sec)
{
    Random r;
    auto rnd = [&r] (float lo, float hi) { return lo + (hi - lo) * r.nextFloat(); };
    setParam ("cbOn", 1.0f);
    switch (sec)
    {
        case 0: // Harmony
            setParam ("cbKey", (float) r.nextInt (12));
            setParam ("cbChord", (float) r.nextInt (11));
            setParam ("cbProgPreset", (float) (1 + r.nextInt (7)));
            applyColourProgPreset ((int) p.cbProgPreset->load());
            break;
        case 1: // Spectral
            setParam ("cbSpecSnap", rnd (0.55f, 0.96f));
            setParam ("cbSpecTilt", rnd (-0.15f, 0.55f));
            setParam ("cbSpecDecay", rnd (0.15f, 0.70f));
            setParam ("cbSpecShimmer", rnd (0.10f, 0.65f));
            setParam ("cbSpecPreserve", rnd (0.35f, 0.85f));
            break;
        case 2: // Modal
            setParam ("cbModalMode", (float) r.nextInt (5));
            setParam ("cbModalReso", rnd (0.45f, 0.88f));
            setParam ("cbModalInharm", rnd (0.0f, 0.35f));
            setParam ("cbModalDamp", rnd (0.12f, 0.55f));
            setParam ("cbModalExcite", rnd (0.40f, 0.90f));
            break;
        case 3: // Voicing
            setParam ("cbOctave", (float) (r.nextInt (3) - 1));
            setParam ("cbSpan", (float) (1 + r.nextInt (3)));
            setParam ("cbStereo", rnd (0.45f, 0.95f));
            setParam ("cbGlide", rnd (8.0f, 80.0f));
            setParam ("cbDensity", rnd (0.45f, 0.95f));
            break;
        case 4: // Prism
            setParam ("cbPrismMode", (float) r.nextInt (6));
            setParam ("cbPrismRate", (float) (2 + r.nextInt (5)));
            setParam ("cbPrismDepth", rnd (0.35f, 0.90f));
            setParam ("cbPrismGate", rnd (0.40f, 0.90f));
            setParam ("cbPrismPhase", rnd (0.0f, 0.5f));
            break;
        default: // Shaper
            setParam ("cbShGlue", rnd (0.20f, 0.65f));
            setParam ("cbShWash", rnd (0.10f, 0.50f));
            setParam ("cbShChorus", rnd (0.15f, 0.60f));
            setParam ("cbShAir", rnd (0.10f, 0.50f));
            break;
    }
}

void RipsawAudioProcessor::forgeColour (int style)
{
    const auto savedLocks = rip::GlobalLocks::capture (apvts, globalLocks, customMacros);
    Random r;
    auto rnd = [&r] (float lo, float hi) { return lo + (hi - lo) * r.nextFloat(); };
    setParam ("cbOn", 1.0f);
    setParam ("cbStyle", (float) jlimit (0, 5, style));
    for (int s = 0; s < 6; ++s) rollColourSection (s);

    switch (jlimit (0, 5, style))
    {
        case 0: // Future Riddim
            setParam ("cbRoute", 0.0f); setParam ("cbHarmMode", 0.0f); setParam ("cbChord", 0.0f);
            setParam ("cbMix", rnd (0.70f, 0.85f)); setParam ("cbBlend", rnd (0.18f, 0.35f));
            setParam ("cbSpecSnap", rnd (0.78f, 0.92f)); setParam ("cbPrismMode", 0.0f);
            setParam ("cbShGlue", rnd (0.35f, 0.55f));
            break;
        case 1: // Glass Tearout
            setParam ("cbRoute", 0.0f); setParam ("cbHarmMode", 0.0f); setParam ("cbChord", 4.0f);
            setParam ("cbMix", rnd (0.62f, 0.80f)); setParam ("cbBlend", rnd (0.55f, 0.80f));
            setParam ("cbModalMode", 2.0f); setParam ("cbModalInharm", rnd (0.15f, 0.35f));
            setParam ("cbPrismMode", 0.0f); setParam ("cbShGlue", rnd (0.45f, 0.65f));
            break;
        case 2: // Crystal Choir
            setParam ("cbRoute", 1.0f); setParam ("cbHarmMode", 1.0f);
            setParam ("cbMix", rnd (0.75f, 0.90f)); setParam ("cbBlend", rnd (0.40f, 0.60f));
            setParam ("cbModalMode", 4.0f); setParam ("cbSpecDecay", rnd (0.45f, 0.72f));
            setParam ("cbShWash", rnd (0.40f, 0.65f)); setParam ("cbShChorus", rnd (0.35f, 0.60f));
            break;
        case 3: // Prism Arp
            setParam ("cbRoute", 1.0f); setParam ("cbHarmMode", 0.0f); setParam ("cbChord", 9.0f);
            setParam ("cbMix", rnd (0.75f, 0.88f)); setParam ("cbBlend", rnd (0.35f, 0.60f));
            setParam ("cbSpan", 3.0f); setParam ("cbPrismMode", (float) (2 + r.nextInt (3)));
            setParam ("cbPrismRate", (float) (4 + r.nextInt (3))); setParam ("cbPrismDepth", rnd (0.75f, 0.95f));
            break;
        case 4: // Hyperpop Sheen
            setParam ("cbRoute", 0.0f); setParam ("cbHarmMode", 1.0f);
            setParam ("cbMix", rnd (0.75f, 0.92f)); setParam ("cbBlend", 0.0f);
            setParam ("cbSpecSnap", rnd (0.85f, 0.98f)); setParam ("cbSpecShimmer", rnd (0.45f, 0.75f));
            setParam ("cbSpecTilt", rnd (0.25f, 0.55f)); setParam ("cbShAir", rnd (0.35f, 0.60f));
            break;
        default: // Dark Modal (zero-latency)
            setParam ("cbRoute", 0.0f); setParam ("cbHarmMode", 0.0f); setParam ("cbChord", 7.0f);
            setParam ("cbMix", rnd (0.65f, 0.82f)); setParam ("cbBlend", 1.0f);
            setParam ("cbModalMode", (float) (r.nextBool() ? 0 : 3)); setParam ("cbModalReso", rnd (0.60f, 0.85f));
            setParam ("cbSpecTilt", rnd (-0.30f, 0.05f)); setParam ("cbPrismMode", 0.0f);
            break;
    }

    if (savedLocks.mask.anyLocked())
    {
        auto cmCopy = getCustomMacros();
        rip::GlobalLocks::restore (apvts, savedLocks, cmCopy);
        setCustomMacros (cmCopy);
    }
}

// ROLL one gun layer: new random settings for just that part.
void RipsawAudioProcessor::rollGunLayer (int layer)
{
    Random r;
    auto rnd = [&r] (float lo, float hi) { return lo + (hi - lo) * r.nextFloat(); };
    switch (layer)
    {
        case 0: setParam ("gsTOn", 1.0f); setParam ("gsCrack", rnd (0.4f, 1.0f)); setParam ("gunTone", rnd (600.0f, 5000.0f)); setParam ("gsCrackDec", rnd (4.0f, 40.0f)); break;
        case 1: setParam ("gsBOn", 1.0f); setParam ("gsBody", rnd (0.5f, 1.0f));
                setParam ("gsPitch", r.nextFloat() < 0.6f ? rnd (50.0f, 140.0f) : rnd (140.0f, 380.0f));
                setParam ("gsDrop", rnd (0.15f, 1.0f)); setParam ("gunDecay", rnd (35.0f, 200.0f)); setParam ("gsMetal", rnd (0.0f, 1.0f));
                setParam ("gsReso", rnd (0.0f, 0.55f)); setParam ("gsResoFreq", rnd (160.0f, 650.0f)); setParam ("gsSub", rnd (0.1f, 0.65f)); break;
        case 2: setParam ("gsNOn", 1.0f); setParam ("gsTail", rnd (0.2f, 0.9f)); setParam ("gsTailTone", rnd (200.0f, 2500.0f));
                setParam ("gsTailDec", rnd (60.0f, 450.0f)); setParam ("gsTailRing", rnd (0.0f, 0.9f));
                setParam ("gsWidth", rnd (0.15f, 0.75f)); setParam ("gsHumanize", rnd (0.05f, 0.45f)); break;
        default: setParam ("gsHOn", 1.0f); setParam ("gsHigh", rnd (0.3f, 0.9f)); setParam ("gsHighTune", rnd (900.0f, 6000.0f));
                 setParam ("gsHighSweep", rnd (0.0f, 1.0f)); setParam ("gsHighDec", rnd (20.0f, 200.0f)); break;
    }
}

// ROLL one drum: new pattern and sound.
void RipsawAudioProcessor::rollDrum (int drum)
{
    static const char* tag[] { "K", "S", "H", "X", "T", "B" };
    Random r;
    const int idx = jlimit (0, rip::kNumDrums - 1, drum);
    const String t (tag[idx]);
    auto set = [&] (const char* suffix, float v) { setParam (("dr" + t + suffix).toRawUTF8(), v); };
    const int pat = r.nextInt (16);
    set ("On", 1.0f);
    set ("Pat", (float) pat);
    set ("Punch", 0.3f + 0.7f * r.nextFloat());
    set ("Decay", idx == 2 ? 0.05f + 0.5f * r.nextFloat() : 0.25f + 0.5f * r.nextFloat());
    set ("Pitch", 0.15f + 0.7f * r.nextFloat());
    set ("Tone", r.nextFloat());
    set ("Pan", idx >= 2 ? (r.nextFloat() * 0.7f - 0.35f) : 0.0f);
    set ("Drive", 0.05f + 0.45f * r.nextFloat());
    loadDrumSeqPreset (idx, pat);
}

// GUNSMITH BUILD: roll a new gun from random parts.
void RipsawAudioProcessor::buildGun()
{
    setParam ("gsOn", 1.0f);
    for (int layer = 0; layer < 4; ++layer) rollGunLayer (layer);
    if (p.gunLevel->load() < 0.2f) setParam ("gunLevel", 0.65f);
}

// MUTATE: nudge every sound-shaping knob a little for a variation of the current patch.
void RipsawAudioProcessor::mutate (float amount)
{
    const auto savedLocks = rip::GlobalLocks::capture (apvts, globalLocks, customMacros);
    Random r;
    static const StringArray keep { "inGain", "outGain", "mix", "width", "subFreq", "dtSlam", "riseAmt", "pbBend",
                                    "mcFilth", "mcWub", "mcSpread", "mcSpace", "mcCrush", "mcChaos",
                                    "perfX", "perfY", "morphAB", "morphX", "morphY",
                                    "drLevel", "drClip", "drKnee",
                                    "dsLevel", "dsIntensity", "dsToneStart",
                                    "dsDropMorph", "dsAutoEvolve", "dsDropSndLvl", "dsDropSndPitch",
                                    "cbSubHz", "cbCustomMask", "cbOctave", "cbSpan", "cbShOutDb",
                                    "distSplit", "ottLowHz", "ottHighHz", "synMpe", "drTrigMode" };
    for (auto* param : getParameters())
        if (auto* f = dynamic_cast<AudioParameterFloat*> (param))
            if (! keep.contains (f->paramID))
                f->setValueNotifyingHost (jlimit (0.0f, 1.0f, f->convertTo0to1 (f->get()) + (r.nextFloat() * 2.0f - 1.0f) * amount));

    if (savedLocks.mask.anyLocked())
    {
        auto cmCopy = getCustomMacros();
        rip::GlobalLocks::restore (apvts, savedLocks, cmCopy);
        setCustomMacros (cmCopy);
    }
}

//==============================================================================
// DNA: explore mutations of the current synth voice. Small amounts keep its identity;
// large ones can jump wavetables and swap the voice engine. Drawn curves wobble too.
void RipsawAudioProcessor::dnaMutate (float amount)
{
    amount = jlimit (0.0f, 1.0f, amount);
    Random r;
    static const StringArray keep { "synOn", "synLevel", "synInBlend", "synPbRange", "synMpe", "synPlayMode", "synFmOs", "synDnaAmt",
                                    "synGlideMode", "synBandOn" };
    auto bell = [&r] { return (r.nextFloat() + r.nextFloat() + r.nextFloat()) / 1.5f - 1.0f; };   // -1..1, centre-weighted
    for (auto* param : getParameters())
    {
        auto* rp = dynamic_cast<RangedAudioParameter*> (param);
        if (rp == nullptr || ! rp->getParameterID().startsWith ("syn") || keep.contains (rp->getParameterID())) continue;
        const float v = rp->getValue();
        if (auto* c = dynamic_cast<AudioParameterChoice*> (param))
        {
            // wavetables and engine only change now and then
            if (r.nextFloat() < amount * 0.3f && c->choices.size() > 1)
            {
                const int step = (r.nextBool() ? 1 : -1) * (1 + r.nextInt (2));
                const int idx = (c->getIndex() + step + c->choices.size() * 4) % c->choices.size();
                c->setValueNotifyingHost (c->convertTo0to1 ((float) idx));
            }
            continue;
        }
        if (dynamic_cast<AudioParameterBool*> (param) != nullptr) continue;
        rp->setValueNotifyingHost (jlimit (0.0f, 1.0f, v + bell() * amount * 0.35f));
    }

    for (int e = 0; e < rip::kNumDrawEnvs; ++e)
    {
        auto c = getDrawCurve (e);
        for (int i = 0; i < c.count; ++i)
        {
            auto& pt = c.pts[(size_t) i];
            pt.y = jlimit (0.0f, 1.0f, pt.y + bell() * amount * 0.25f);
            pt.bend = jlimit (-1.0f, 1.0f, pt.bend + bell() * amount * 0.4f);
        }
        setDrawCurve (e, c);
    }
}

//==============================================================================
void RipsawAudioProcessor::getStateInformation (MemoryBlock& destData)
{
    syncCustomStateToTree();
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    state.setProperty ("userPresetName", userPresetName, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void RipsawAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = ValueTree::fromXml (*xml);
            currentProgram = tree.getProperty ("program", 0);
            userPresetName = tree.getProperty ("userPresetName", "").toString();
            apvts.replaceState (tree);
            const File wav (apvts.state.getProperty ("freakyWav").toString());
            if (wav.existsAsFile()) loadFreakyFile (wav);
            static const char* sKeys[] { "synWavA", "synWavB", "synWavN" };
            for (int i = 0; i < 3; ++i)
            {
                const File sf (apvts.state.getProperty (sKeys[i]).toString());
                if (sf.existsAsFile()) bassSynth.loadUserWav (sf, i);
            }
            loadCustomStateFromTree();
        }
}

AudioProcessorEditor* RipsawAudioProcessor::createEditor() { return new RipsawAudioProcessorEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RipsawAudioProcessor(); }
