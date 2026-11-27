#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_core/juce_core.h>
#include "ModDefs.h"
#include <array>
#include <vector>
#include <cmath>
#include <cstring>
#include <map>

namespace rip
{

//==============================================================================
// Custom Macro & XY Performance Routing System
// Independent of the 12-slot Mod Matrix: 6 Macros (M1..M6) + 2 XY Axes (XY-X, XY-Y),
// up to 4 custom targets per bank, custom macro names, built-in FX toggles, and MIDI CC learn.
//==============================================================================
struct CustomMacroState
{
    static constexpr int kNumMacros = 6;
    static constexpr int kNumPerfBanks = 8;   // 0..5 = M1..M6, 6 = XY-X, 7 = XY-Y
    static constexpr int kTargetsPerBank = 4;
    static constexpr int kNumCcSlots = 9;     // 0..5 = M1..M6, 6 = XY-X, 7 = XY-Y, 8 = Morph A-B

    struct MacroTarget
    {
        int destIdx = -1;       // index into rip::kModDests, or -1 if unused
        float depth = 0.0f;     // -1.0 .. +1.0 modulation throw
        float minNorm = 0.0f;   // 0..1 lower output clamp inside span
        float maxNorm = 1.0f;   // 0..1 upper output clamp inside span
        int curve = 0;          // 0 = Linear, 1 = Exp, 2 = Log

        bool isActive() const noexcept { return destIdx >= 0 && destIdx < kNumModDests && std::abs (depth) > 0.0005f; }

        float eval (float src01) const noexcept
        {
            if (! isActive()) return 0.0f;
            float u = juce::jlimit (0.0f, 1.0f, src01);
            if (curve == 1)      u = u * u;
            else if (curve == 2) u = std::sqrt (u);
            const float lo = juce::jlimit (0.0f, 1.0f, juce::jmin (minNorm, maxNorm));
            const float hi = juce::jlimit (0.0f, 1.0f, juce::jmax (minNorm, maxNorm));
            const float pos = lo + u * (hi - lo);
            return depth * pos;
        }
    };

    std::array<juce::String, kNumMacros> names { "Filth", "Wub", "Spread", "Space", "Crush", "Chaos" };
    std::array<bool, kNumMacros> builtInOn { true, true, true, true, true, true };
    std::array<std::array<MacroTarget, kTargetsPerBank>, kNumPerfBanks> targets {};
    std::array<int, kNumCcSlots> midiCc { -1, -1, -1, -1, -1, -1, -1, -1, -1 };

    void resetDefaults()
    {
        static const char* defNames[kNumMacros] { "Filth", "Wub", "Spread", "Space", "Crush", "Chaos" };
        for (int i = 0; i < kNumMacros; ++i)
        {
            names[(size_t) i] = defNames[i];
            builtInOn[(size_t) i] = true;
        }
        for (auto& bank : targets)
            for (auto& t : bank) t = MacroTarget {};
        midiCc.fill (-1);
    }

    static juce::String defaultMacroName (int idx)
    {
        static const char* defNames[kNumMacros] { "Filth", "Wub", "Spread", "Space", "Crush", "Chaos" };
        return juce::isPositiveAndBelow (idx, kNumMacros) ? juce::String (defNames[idx]) : "Macro";
    }

    static juce::String bankDisplayName (int bank, const CustomMacroState& s)
    {
        if (bank >= 0 && bank < kNumMacros) return s.names[(size_t) bank].isNotEmpty() ? s.names[(size_t) bank] : defaultMacroName (bank);
        if (bank == 6) return "XY-X";
        if (bank == 7) return "XY-Y";
        if (bank == 8) return "MORPH";
        return {};
    }

    int countActiveTargets (int bank) const noexcept
    {
        if (bank < 0 || bank >= kNumPerfBanks) return 0;
        int c = 0;
        for (const auto& t : targets[(size_t) bank])
            if (t.destIdx >= 0 && t.destIdx < kNumModDests) ++c;
        return c;
    }

    juce::String toString() const
    {
        juce::XmlElement root ("CUSTOM_MACROS");
        for (int i = 0; i < kNumMacros; ++i)
        {
            auto* m = root.createNewChildElement ("M");
            m->setAttribute ("i", i);
            m->setAttribute ("n", names[(size_t) i]);
            m->setAttribute ("bi", builtInOn[(size_t) i] ? 1 : 0);
        }
        for (int b = 0; b < kNumPerfBanks; ++b)
        {
            for (int s = 0; s < kTargetsPerBank; ++s)
            {
                const auto& t = targets[(size_t) b][(size_t) s];
                if (t.destIdx < 0 && std::abs (t.depth) < 0.0005f) continue;
                auto* e = root.createNewChildElement ("T");
                e->setAttribute ("b", b);
                e->setAttribute ("s", s);
                e->setAttribute ("d", t.destIdx >= 0 ? juce::String (kModDests[(size_t) juce::jlimit (0, kNumModDests - 1, t.destIdx)].id) : juce::String());
                e->setAttribute ("a", (double) t.depth);
                e->setAttribute ("lo", (double) t.minNorm);
                e->setAttribute ("hi", (double) t.maxNorm);
                e->setAttribute ("c", t.curve);
            }
        }
        for (int c = 0; c < kNumCcSlots; ++c)
        {
            if (midiCc[(size_t) c] >= 0)
            {
                auto* e = root.createNewChildElement ("CC");
                e->setAttribute ("s", c);
                e->setAttribute ("v", midiCc[(size_t) c]);
            }
        }
        return root.toString (juce::XmlElement::TextFormat().singleLine());
    }

    void fromString (const juce::String& text)
    {
        resetDefaults();
        if (text.trim().isEmpty()) return;
        auto xml = juce::XmlDocument::parse (text);
        if (xml == nullptr || ! xml->hasTagName ("CUSTOM_MACROS")) return;
        for (auto* e : xml->getChildIterator())
        {
            if (e->hasTagName ("M"))
            {
                const int i = e->getIntAttribute ("i", -1);
                if (juce::isPositiveAndBelow (i, kNumMacros))
                {
                    const auto nm = e->getStringAttribute ("n", defaultMacroName (i)).trim();
                    names[(size_t) i] = nm.isNotEmpty() ? nm.substring (0, 14) : defaultMacroName (i);
                    builtInOn[(size_t) i] = e->getIntAttribute ("bi", 1) != 0;
                }
            }
            else if (e->hasTagName ("T"))
            {
                const int b = e->getIntAttribute ("b", -1);
                const int s = e->getIntAttribute ("s", -1);
                if (juce::isPositiveAndBelow (b, kNumPerfBanks) && juce::isPositiveAndBelow (s, kTargetsPerBank))
                {
                    auto& t = targets[(size_t) b][(size_t) s];
                    const auto did = e->getStringAttribute ("d");
                    t.destIdx = did.isNotEmpty() ? modDestIndex (did) : -1;
                    t.depth = juce::jlimit (-1.0f, 1.0f, (float) e->getDoubleAttribute ("a", 0.0));
                    t.minNorm = juce::jlimit (0.0f, 1.0f, (float) e->getDoubleAttribute ("lo", 0.0));
                    t.maxNorm = juce::jlimit (0.0f, 1.0f, (float) e->getDoubleAttribute ("hi", 1.0));
                    t.curve = juce::jlimit (0, 2, e->getIntAttribute ("c", 0));
                }
            }
            else if (e->hasTagName ("CC"))
            {
                const int s = e->getIntAttribute ("s", -1);
                const int v = e->getIntAttribute ("v", -1);
                if (juce::isPositiveAndBelow (s, kNumCcSlots))
                    midiCc[(size_t) s] = juce::jlimit (-1, 127, v);
            }
        }
    }
};

//==============================================================================
// 5 Global Lock Pins: preserve parameter groups across Preset Load, Forge, Mutate & Morph
//==============================================================================
struct GlobalLocksData
{
    bool master = false;   // inGain, outGain, mix, clip, width
    bool sub    = false;   // subOn, subFreq
    bool key    = false;   // cbKey, cbChord, cbHarmMode, cbProgPreset, dsKey
    bool macros = false;   // mcFilth..mcChaos, perfX, perfY + customMacros
    bool groove = false;   // lfoRate, lfoPattern, gateRate, gatePattern, seqRate, lfo2Rate, lfo3Rate

    bool anyLocked() const noexcept { return master || sub || key || macros || groove; }
    int count() const noexcept { return (master ? 1 : 0) + (sub ? 1 : 0) + (key ? 1 : 0) + (macros ? 1 : 0) + (groove ? 1 : 0); }

    int toBitmask() const noexcept
    {
        return (master ? 1 : 0) | (sub ? 2 : 0) | (key ? 4 : 0) | (macros ? 8 : 0) | (groove ? 16 : 0);
    }

    void fromBitmask (int m) noexcept
    {
        master = (m & 1) != 0;
        sub    = (m & 2) != 0;
        key    = (m & 4) != 0;
        macros = (m & 8) != 0;
        groove = (m & 16) != 0;
    }
};

struct GlobalLocks : GlobalLocksData
{
    static bool isParamInGroup (const juce::String& id, const GlobalLocksData& l)
    {
        if (l.master && (id == "inGain" || id == "outGain" || id == "mix" || id == "clip" || id == "width")) return true;
        if (l.sub    && (id == "subOn" || id == "subFreq")) return true;
        if (l.key    && (id == "cbKey" || id == "cbChord" || id == "cbHarmMode" || id == "cbProgPreset" || id == "dsKey")) return true;
        if (l.macros && (id == "mcFilth" || id == "mcWub" || id == "mcSpread" || id == "mcSpace" || id == "mcCrush" || id == "mcChaos"
                         || id == "perfX" || id == "perfY")) return true;
        if (l.groove && (id == "lfoRate" || id == "lfoPattern" || id == "gateRate" || id == "gatePattern"
                         || id == "seqRate" || id == "lfo2Rate" || id == "lfo3Rate")) return true;
        return false;
    }

    struct LockedSnapshot
    {
        GlobalLocksData mask;
        std::vector<std::pair<juce::String, float>> normValues;
        CustomMacroState savedMacros;
    };

    static LockedSnapshot capture (juce::AudioProcessorValueTreeState& apvts, const GlobalLocksData& locks, const CustomMacroState& cm)
    {
        LockedSnapshot snap;
        snap.mask = locks;
        if (! locks.anyLocked()) return snap;
        auto captureList = [&] (std::initializer_list<const char*> ids)
        {
            for (const char* id : ids)
                if (auto* p = apvts.getParameter (id))
                    snap.normValues.emplace_back (id, p->getValue());
        };
        if (locks.master) captureList ({ "inGain", "outGain", "mix", "clip", "width" });
        if (locks.sub)    captureList ({ "subOn", "subFreq" });
        if (locks.key)    captureList ({ "cbKey", "cbChord", "cbHarmMode", "cbProgPreset", "dsKey" });
        if (locks.macros)
        {
            captureList ({ "mcFilth", "mcWub", "mcSpread", "mcSpace", "mcCrush", "mcChaos", "perfX", "perfY" });
            snap.savedMacros = cm;
        }
        if (locks.groove) captureList ({ "lfoRate", "lfoPattern", "gateRate", "gatePattern", "seqRate", "lfo2Rate", "lfo3Rate" });
        return snap;
    }

    static void restore (juce::AudioProcessorValueTreeState& apvts, const LockedSnapshot& snap, CustomMacroState& cmOut)
    {
        if (! snap.mask.anyLocked()) return;
        for (const auto& [id, v] : snap.normValues)
            if (auto* p = apvts.getParameter (id))
                p->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, v));
        if (snap.mask.macros)
            cmOut = snap.savedMacros;
    }
};

//==============================================================================
// Preset Catalog Entry, Auto-Tagging & Shared Metadata Persistence
//==============================================================================
struct PresetEntry
{
    bool isUser = false;
    int factoryIndex = -1;
    juce::File userFile;
    juce::String key;       // "F:<name>" or "U:<filename>"
    juce::String name;
    juce::String category;
    juce::String author;
    juce::String notes;
    juce::StringArray engineTags;
    juce::StringArray charTags;
    juce::StringArray userTags;

    bool hasSynthEngine() const { return engineTags.contains ("Synth", true) || name.startsWith ("Synth:"); }
    bool hasTag (const juce::String& tag) const
    {
        return engineTags.contains (tag, true) || charTags.contains (tag, true) || userTags.contains (tag, true);
    }
    juce::StringArray allTags() const
    {
        juce::StringArray out = engineTags;
        for (const auto& t : charTags) if (! out.contains (t, true)) out.add (t);
        for (const auto& t : userTags) if (! out.contains (t, true)) out.add (t);
        return out;
    }
};

struct PresetUserMeta
{
    juce::String category = "User";
    juce::String tags;
    juce::String author;
    juce::String notes;
};

inline void deriveFactoryTags (const juce::String& name, const juce::String& category,
                               const std::vector<std::pair<const char*, float>>& values,
                               juce::StringArray& engineTags, juce::StringArray& charTags)
{
    engineTags.clear();
    charTags.clear();

    auto hasParamOn = [&] (const char* id, float thresh = 0.5f)
    {
        for (const auto& [k, v] : values)
            if (std::strcmp (k, id) == 0) return v >= thresh;
        return false;
    };
    auto getParamVal = [&] (const char* id, float fallback = 0.0f)
    {
        for (const auto& [k, v] : values)
            if (std::strcmp (k, id) == 0) return v;
        return fallback;
    };

    if (hasParamOn ("synOn") || name.startsWith ("Synth:")) engineTags.addIfNotAlreadyThere ("Synth");
    if (hasParamOn ("cbOn")  || name.startsWith ("Colour:")) engineTags.addIfNotAlreadyThere ("Colour");
    if (hasParamOn ("dsOn")  || name.startsWith ("Studio:") || name.startsWith ("Riser") || name.startsWith ("Build & Drop"))
        engineTags.addIfNotAlreadyThere ("Drop Studio");
    if (hasParamOn ("fkOn") || hasParamOn ("dnOn") || hasParamOn ("flOn") || category == "Spectral")
        engineTags.addIfNotAlreadyThere ("Spectral");
    if (hasParamOn ("gsOn") || getParamVal ("gunLevel") > 0.1f || category == "Guns & Chops")
        engineTags.addIfNotAlreadyThere ("GunSmith");
    if (hasParamOn ("drOn") || category == "Drums" || name.startsWith ("Kit:"))
        engineTags.addIfNotAlreadyThere ("Drums");
    if (hasParamOn ("crOn") || hasParamOn ("rmOn") || hasParamOn ("fsOn") || hasParamOn ("trOn") || hasParamOn ("glOn") || hasParamOn ("tsOn") || category == "Rack FX")
        engineTags.addIfNotAlreadyThere ("FX Rack");
    if (hasParamOn ("lpOn") || hasParamOn ("scOn") || hasParamOn ("apOn") || category == "Loop & Granular")
        engineTags.addIfNotAlreadyThere ("Loop");
    if (getParamVal ("m1Src") > 0.5f || getParamVal ("m2Src") > 0.5f || getParamVal ("m9Src") > 0.5f || category == "Modulation")
        engineTags.addIfNotAlreadyThere ("Mod Matrix");
    if (getParamVal ("distDrive") > 6.0f || hasParamOn ("ottOn") || hasParamOn ("filtOn") || hasParamOn ("combOn")
        || hasParamOn ("fmtOn") || hasParamOn ("dspOn") || hasParamOn ("phsOn"))
        engineTags.addIfNotAlreadyThere ("Bass FX");
    if (engineTags.isEmpty()) engineTags.add ("Core");

    // Character tags
    const auto lowName = name.toLowerCase();
    const auto lowCat  = category.toLowerCase();
    if (lowCat.contains ("riddim") || lowName.contains ("riddim") || lowName.contains ("wub") || lowName.contains ("wobble"))
        charTags.addIfNotAlreadyThere ("Riddim");
    if (lowCat.contains ("tearout") || lowName.contains ("tearout") || lowName.contains ("screech") || lowName.contains ("growl")
        || getParamVal ("distDrive") >= 18.0f)
        charTags.addIfNotAlreadyThere ("Tearout");
    if (lowCat.contains ("heavy") || lowName.contains ("heavy") || lowName.contains ("slam") || lowName.contains ("hammer")
        || hasParamOn ("dtOn") || getParamVal ("ottDepth") >= 0.65f)
        charTags.addIfNotAlreadyThere ("Heavy");
    if (lowCat.contains ("wonky") || lowName.contains ("wonk") || lowName.contains ("yoi") || lowName.contains ("vowel") || hasParamOn ("fmtOn"))
        charTags.addIfNotAlreadyThere ("Wonky");
    if (lowCat.contains ("colour") || lowCat.contains ("chill") || lowName.contains ("chord") || lowName.contains ("choir")
        || lowName.contains ("liquid") || lowName.contains ("melod"))
        charTags.addIfNotAlreadyThere ("Melodic");
    if (lowCat.contains ("space") || hasParamOn ("spOn") || hasParamOn ("chOn") || getParamVal ("synASpread") >= 0.6f
        || getParamVal ("cbStereo") >= 0.6f || hasParamOn ("apOn"))
        charTags.addIfNotAlreadyThere ("Wide");
    if (hasParamOn ("glOn") || hasParamOn ("scOn") || lowName.contains ("glitch") || lowName.contains ("scatter") || lowName.contains ("stutter"))
        charTags.addIfNotAlreadyThere ("Glitch");
    if (hasParamOn ("gateOn") || hasParamOn ("drOn") || lowName.contains ("chop") || lowName.contains ("seq") || getParamVal ("filtLfo") > 0.25f)
        charTags.addIfNotAlreadyThere ("Rhythmic");
    if (hasParamOn ("subOn") || lowName.contains ("sub") || hasParamOn ("synSubOn"))
        charTags.addIfNotAlreadyThere ("Sub-Safe");
    if (hasParamOn ("dsOn") || hasParamOn ("riseOn") || lowCat.contains ("riser"))
        charTags.addIfNotAlreadyThere ("Riser");
}

class BrowserStore
{
public:
    static juce::File defaultMetaFile()
    {
        return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                   .getChildFile ("Ripsaw")
                   .getChildFile ("browser_meta.json");
    }

    void setMetaFile (const juce::File& f) { metaFileOverride = f; loaded = false; }
    juce::File getMetaFile() const { return metaFileOverride != juce::File() ? metaFileOverride : defaultMetaFile(); }

    void ensureLoaded()
    {
        if (loaded) return;
        loaded = true;
        favorites.clear();
        recents.clear();
        customTags.clear();
        const auto f = getMetaFile();
        if (! f.existsAsFile()) return;
        const auto parsed = juce::JSON::parse (f);
        if (auto* obj = parsed.getDynamicObject())
        {
            if (auto* favArr = obj->getProperty ("favorites").getArray())
                for (const auto& v : *favArr)
                    if (v.toString().isNotEmpty()) favorites.addIfNotAlreadyThere (v.toString());
            if (auto* recArr = obj->getProperty ("recents").getArray())
                for (const auto& v : *recArr)
                    if (v.toString().isNotEmpty()) recents.addIfNotAlreadyThere (v.toString());
            if (auto* tagObj = obj->getProperty ("customTags").getDynamicObject())
            {
                for (const auto& kv : tagObj->getProperties())
                {
                    juce::StringArray list;
                    if (auto* arr = kv.value.getArray())
                        for (const auto& t : *arr)
                            if (t.toString().isNotEmpty()) list.addIfNotAlreadyThere (t.toString());
                    if (! list.isEmpty()) customTags[kv.name.toString()] = std::move (list);
                }
            }
        }
    }

    void save()
    {
        ensureLoaded();
        auto* root = new juce::DynamicObject();
        juce::Array<juce::var> favArr, recArr;
        for (const auto& s : favorites) favArr.add (s);
        for (const auto& s : recents)   recArr.add (s);
        root->setProperty ("favorites", favArr);
        root->setProperty ("recents", recArr);

        auto* tagObj = new juce::DynamicObject();
        for (const auto& [k, arr] : customTags)
        {
            if (arr.isEmpty()) continue;
            juce::Array<juce::var> vs;
            for (const auto& t : arr) vs.add (t);
            tagObj->setProperty (k, vs);
        }
        root->setProperty ("customTags", juce::var (tagObj));

        const auto f = getMetaFile();
        f.getParentDirectory().createDirectory();
        f.replaceWithText (juce::JSON::toString (juce::var (root), false));
    }

    bool isFavorite (const juce::String& key) { ensureLoaded(); return favorites.contains (key); }
    void setFavorite (const juce::String& key, bool fav)
    {
        ensureLoaded();
        if (fav) favorites.addIfNotAlreadyThere (key);
        else     favorites.removeString (key);
        save();
    }
    bool toggleFavorite (const juce::String& key)
    {
        const bool next = ! isFavorite (key);
        setFavorite (key, next);
        return next;
    }

    void touchRecent (const juce::String& key)
    {
        if (key.isEmpty()) return;
        ensureLoaded();
        recents.removeString (key);
        recents.insert (0, key);
        while (recents.size() > 24) recents.remove (recents.size() - 1);
        save();
    }

    int recentRank (const juce::String& key)
    {
        ensureLoaded();
        return recents.indexOf (key);
    }

    juce::StringArray getCustomTags (const juce::String& key)
    {
        ensureLoaded();
        auto it = customTags.find (key);
        return it != customTags.end() ? it->second : juce::StringArray();
    }

    void setCustomTags (const juce::String& key, const juce::StringArray& tags)
    {
        ensureLoaded();
        if (tags.isEmpty()) customTags.erase (key);
        else                customTags[key] = tags;
        save();
    }

    static PresetUserMeta readUserPresetMeta (const juce::File& file)
    {
        PresetUserMeta meta;
        auto xml = juce::XmlDocument::parse (file);
        if (xml == nullptr) return meta;
        meta.category = xml->getStringAttribute ("presetCategory", "User");
        if (meta.category.isEmpty()) meta.category = "User";
        meta.tags   = xml->getStringAttribute ("presetTags", "");
        meta.author = xml->getStringAttribute ("presetAuthor", "");
        meta.notes  = xml->getStringAttribute ("presetNotes", "");
        return meta;
    }

    static bool writeUserPresetMeta (const juce::File& file, const PresetUserMeta& meta)
    {
        auto xml = juce::XmlDocument::parse (file);
        if (xml == nullptr) return false;
        xml->setAttribute ("presetCategory", meta.category.isNotEmpty() ? meta.category : "User");
        xml->setAttribute ("presetTags", meta.tags);
        xml->setAttribute ("presetAuthor", meta.author);
        xml->setAttribute ("presetNotes", meta.notes);
        return xml->writeTo (file);
    }

    static juce::StringArray parseCsvTags (const juce::String& csv)
    {
        juce::StringArray out;
        for (const auto& part : juce::StringArray::fromTokens (csv, ",", "\""))
        {
            const auto t = part.trim();
            if (t.isNotEmpty()) out.addIfNotAlreadyThere (t);
        }
        return out;
    }

private:
    juce::File metaFileOverride;
    bool loaded = false;
    juce::StringArray favorites;
    juce::StringArray recents;
    std::map<juce::String, juce::StringArray> customTags;
};

//==============================================================================
// Dual Preset Morph Engine (A <-> B and 4-Corner A/B/C/D XY Pad) with Smart Safe Morphing
//==============================================================================
struct MorphSnapshot
{
    std::vector<float> norm;
    juce::String label { "Empty" };
    bool valid = false;
};

class PresetMorphEngine
{
public:
    void buildSchema (const juce::AudioProcessor& proc)
    {
        paramIds.clear();
        isContinuous.clear();
        isPowerToggle.clear();
        isLatencyToggle.clear();
        isMorphControl.clear();
        isDropStudioParam.clear();

        for (auto* base : proc.getParameters())
        {
            auto* prm = dynamic_cast<juce::AudioProcessorParameterWithID*> (base);
            auto* rng = dynamic_cast<juce::RangedAudioParameter*> (base);
            if (prm == nullptr || rng == nullptr) continue;

            const auto& id = prm->paramID;
            paramIds.push_back (id);

            const bool isMorphCtrl = (id == "morphMode" || id == "morphAB" || id == "morphX" || id == "morphY" || id == "morphSafe"
                                      || id == "perfX" || id == "perfY" || id == "xyPhysics" || id == "xyOrbitRate");
            isMorphControl.push_back (isMorphCtrl);
            isDropStudioParam.push_back (id.startsWith ("ds"));

            const bool isLat = (id == "fkOn" || id == "dnOn" || id == "flOn" || id == "cbOn");
            isLatencyToggle.push_back (isLat);

            const bool isBool = (dynamic_cast<juce::AudioParameterBool*> (base) != nullptr)
                                || (rng->getNumSteps() == 2);
            const bool isPwr = isBool && (id.endsWith ("On") || id == "subOn" || id == "dsSolo" || id == "clip" || id == "drOn");
            isPowerToggle.push_back (isPwr);

            const bool isCont = (dynamic_cast<juce::AudioParameterFloat*> (base) != nullptr)
                                || (! rng->isDiscrete() && rng->getNumSteps() > 16);
            isContinuous.push_back (isCont);
        }
    }

    int schemaSize() const noexcept { return (int) paramIds.size(); }
    const std::vector<juce::String>& getParamIds() const noexcept { return paramIds; }

    static MorphSnapshot captureFromProcessor (const juce::AudioProcessor& proc, const juce::String& label)
    {
        MorphSnapshot s;
        s.label = label;
        s.valid = true;
        for (auto* base : proc.getParameters())
            if (auto* rng = dynamic_cast<juce::RangedAudioParameter*> (base))
                s.norm.push_back (rng->getValue());
        return s;
    }

    static MorphSnapshot captureFromFactoryValues (const juce::AudioProcessor& proc, juce::AudioProcessorValueTreeState& apvts,
                                                   const std::vector<std::pair<const char*, float>>& values, const juce::String& label)
    {
        MorphSnapshot s;
        s.label = label;
        s.valid = true;
        std::map<juce::String, float> overrides;
        for (const auto& [k, v] : values) overrides[k] = v;

        for (auto* base : proc.getParameters())
        {
            auto* prm = dynamic_cast<juce::AudioProcessorParameterWithID*> (base);
            auto* rng = dynamic_cast<juce::RangedAudioParameter*> (base);
            if (prm == nullptr || rng == nullptr) continue;
            auto it = overrides.find (prm->paramID);
            if (it != overrides.end())
            {
                if (auto* ap = apvts.getParameter (prm->paramID))
                    s.norm.push_back (ap->convertTo0to1 (it->second));
                else
                    s.norm.push_back (rng->getDefaultValue());
            }
            else
            {
                s.norm.push_back (rng->getDefaultValue());
            }
        }
        return s;
    }

    // kind 0 = A/B (slot 0..1), kind 1 = 4-Corner (slot 0..3)
    MorphSnapshot& slotRef (int kind, int slot) noexcept
    {
        return kind == 0 ? abSnap[(size_t) juce::jlimit (0, 1, slot)]
                         : cornerSnap[(size_t) juce::jlimit (0, 3, slot)];
    }

    const MorphSnapshot& slotRef (int kind, int slot) const noexcept
    {
        return kind == 0 ? abSnap[(size_t) juce::jlimit (0, 1, slot)]
                         : cornerSnap[(size_t) juce::jlimit (0, 3, slot)];
    }

    bool canMorph (int mode) const noexcept
    {
        if (mode == 1) return abSnap[0].valid && abSnap[1].valid;
        if (mode == 2) return cornerSnap[0].valid && cornerSnap[1].valid && cornerSnap[2].valid && cornerSnap[3].valid;
        return false;
    }

    void computeWeights (int mode, float ab, float x, float y, std::array<float, 4>& w) const noexcept
    {
        w.fill (0.0f);
        if (mode == 1)
        {
            const float t = juce::jlimit (0.0f, 1.0f, ab);
            w[0] = 1.0f - t;
            w[1] = t;
        }
        else if (mode == 2)
        {
            const float cx = juce::jlimit (0.0f, 1.0f, x);
            const float cy = juce::jlimit (0.0f, 1.0f, y);
            w[0] = (1.0f - cx) * (1.0f - cy); // A top-left
            w[1] = cx * (1.0f - cy);          // B top-right
            w[2] = (1.0f - cx) * cy;          // C bottom-left
            w[3] = cx * cy;                   // D bottom-right
        }
    }

    bool computeBlendedNormalized (int mode, float ab, float x, float y, bool safeMode,
                                   const std::vector<float>& currentNorm,
                                   std::vector<float>& outNorm,
                                   const GlobalLocks* locks = nullptr)
    {
        const size_t n = paramIds.size();
        if (n == 0 || currentNorm.size() != n) return false;
        if (! canMorph (mode)) return false;

        std::array<const MorphSnapshot*, 4> src {};
        int count = 0;
        if (mode == 1)
        {
            src[0] = &abSnap[0]; src[1] = &abSnap[1];
            count = 2;
        }
        else if (mode == 2)
        {
            for (int k = 0; k < 4; ++k) src[k] = &cornerSnap[k];
            count = 4;
        }
        else return false;

        for (int k = 0; k < count; ++k)
            if (src[k]->norm.size() != n) return false;

        std::array<float, 4> w {};
        computeWeights (mode, ab, x, y, w);

        // Dominant slot with hysteresis for discrete non-continuous choices
        int best = 0;
        for (int k = 1; k < count; ++k)
            if (w[k] > w[best]) best = k;

        int dom = best;
        if (lastDominantSlot >= 0 && lastDominantSlot < count && lastDominantSlot != best)
        {
            if (w[best] < 0.56f && (w[best] - w[lastDominantSlot]) < 0.12f)
                dom = lastDominantSlot;
        }
        lastDominantSlot = dom;

        outNorm.resize (n);
        for (size_t i = 0; i < n; ++i)
        {
            if (isMorphControl[i] || (locks != nullptr && GlobalLocks::isParamInGroup (paramIds[i], *locks)))
            {
                outNorm[i] = currentNorm[i];
                continue;
            }

            if (safeMode && isLatencyToggle[i])
            {
                outNorm[i] = currentNorm[i];
                continue;
            }

            if (isPowerToggle[i])
            {
                if (safeMode)
                {
                    bool anyOn = false;
                    for (int k = 0; k < count; ++k)
                        if (w[k] > 0.05f && src[k]->norm[i] > 0.5f) { anyOn = true; break; }
                    outNorm[i] = anyOn ? 1.0f : 0.0f;
                }
                else
                {
                    outNorm[i] = src[dom]->norm[i] > 0.5f ? 1.0f : 0.0f;
                }
                continue;
            }

            if (isContinuous[i])
            {
                float v = 0.0f;
                for (int k = 0; k < count; ++k)
                    v += w[k] * src[k]->norm[i];
                outNorm[i] = juce::jlimit (0.0f, 1.0f, v);
            }
            else
            {
                outNorm[i] = src[dom]->norm[i];
            }
        }
        return true;
    }

    bool computePairBlend (const MorphSnapshot& a, const MorphSnapshot& b, float t,
                           bool safeMode, bool skipDropStudio,
                           const std::vector<float>& currentNorm,
                           std::vector<float>& outNorm,
                           const GlobalLocks* locks = nullptr) const
    {
        const size_t n = paramIds.size();
        if (n == 0 || currentNorm.size() != n || ! a.valid || ! b.valid
            || a.norm.size() != n || b.norm.size() != n)
            return false;

        const float amt = juce::jlimit (0.0f, 1.0f, t);
        const bool preferB = amt >= 0.5f;
        outNorm.resize (n);

        for (size_t i = 0; i < n; ++i)
        {
            if (isMorphControl[i] || (skipDropStudio && isDropStudioParam[i])
                || (locks != nullptr && GlobalLocks::isParamInGroup (paramIds[i], *locks)))
            {
                outNorm[i] = currentNorm[i];
                continue;
            }
            if (safeMode && isLatencyToggle[i])
            {
                outNorm[i] = currentNorm[i];
                continue;
            }
            if (isPowerToggle[i])
            {
                if (safeMode)
                {
                    const bool aOn = (1.0f - amt) > 0.05f && a.norm[i] > 0.5f;
                    const bool bOn = amt > 0.05f && b.norm[i] > 0.5f;
                    outNorm[i] = (aOn || bOn) ? 1.0f : 0.0f;
                }
                else
                {
                    outNorm[i] = (preferB ? b.norm[i] : a.norm[i]) > 0.5f ? 1.0f : 0.0f;
                }
                continue;
            }
            if (isContinuous[i])
                outNorm[i] = juce::jlimit (0.0f, 1.0f, (1.0f - amt) * a.norm[i] + amt * b.norm[i]);
            else
                outNorm[i] = preferB ? b.norm[i] : a.norm[i];
        }
        return true;
    }

    void mutateSnapshot (MorphSnapshot& snap, float amount, bool safeMode, bool skipDropStudio,
                         const GlobalLocks* locks, juce::Random& r) const
    {
        const size_t n = paramIds.size();
        if (! snap.valid || snap.norm.size() != n) return;
        const float amt = juce::jlimit (0.0f, 0.5f, amount);
        for (size_t i = 0; i < n; ++i)
        {
            const auto& id = paramIds[i];
            if (isMorphControl[i] || (skipDropStudio && isDropStudioParam[i])
                || id == "inGain" || id == "outGain" || id == "mix" || id == "width" || id == "subFreq"
                || (locks != nullptr && GlobalLocks::isParamInGroup (id, *locks)))
                continue;
            if (safeMode && isLatencyToggle[i]) continue;
            if (isContinuous[i])
            {
                const float delta = (r.nextFloat() * 2.0f - 1.0f) * amt;
                snap.norm[i] = juce::jlimit (0.0f, 1.0f, snap.norm[i] + delta);
            }
        }
    }

private:
    std::vector<juce::String> paramIds;
    std::vector<bool> isContinuous, isPowerToggle, isLatencyToggle, isMorphControl, isDropStudioParam;
    std::array<MorphSnapshot, 2> abSnap;
    std::array<MorphSnapshot, 4> cornerSnap;
    int lastDominantSlot = 0;
};

//==============================================================================
// 64-Step Labeled Snapshot Undo/Redo History (immune to DAW automation playback)
//==============================================================================
class UndoHistory
{
public:
    static constexpr int kMaxEntries = 64;

    struct Entry
    {
        juce::String label;
        juce::MemoryBlock state;
        juce::int64 timeMs = 0;
    };

    void clear()
    {
        stack.clear();
        cursor = -1;
    }

    void push (const juce::String& label, const juce::MemoryBlock& state, bool coalesce = false)
    {
        if (state.getSize() == 0) return;
        const auto now = juce::Time::currentTimeMillis();

        // Trim any redo tail when diverging
        if (cursor >= 0 && cursor + 1 < (int) stack.size())
            stack.erase (stack.begin() + cursor + 1, stack.end());

        // Skip exact duplicate consecutive states
        if (cursor >= 0 && stack[(size_t) cursor].state == state)
            return;

        if (coalesce && cursor > 0 && stack[(size_t) cursor].label == label
            && (now - stack[(size_t) cursor].timeMs) < 650)
        {
            stack[(size_t) cursor].state = state;
            stack[(size_t) cursor].timeMs = now;
            return;
        }

        stack.push_back ({ label, state, now });
        if ((int) stack.size() > kMaxEntries)
            stack.erase (stack.begin());
        cursor = (int) stack.size() - 1;
    }

    bool canUndo() const noexcept { return cursor > 0 && cursor < (int) stack.size(); }
    bool canRedo() const noexcept { return cursor >= 0 && cursor + 1 < (int) stack.size(); }

    bool undo (juce::MemoryBlock& outState, juce::String& outLabel)
    {
        if (! canUndo()) return false;
        outLabel = stack[(size_t) cursor].label;
        --cursor;
        outState = stack[(size_t) cursor].state;
        return true;
    }

    bool redo (juce::MemoryBlock& outState, juce::String& outLabel)
    {
        if (! canRedo()) return false;
        ++cursor;
        outLabel = stack[(size_t) cursor].label;
        outState = stack[(size_t) cursor].state;
        return true;
    }

    bool jumpTo (int idx, juce::MemoryBlock& outState, juce::String& outLabel)
    {
        if (idx < 0 || idx >= (int) stack.size()) return false;
        cursor = idx;
        outState = stack[(size_t) cursor].state;
        outLabel = stack[(size_t) cursor].label;
        return true;
    }

    int currentIndex() const noexcept { return cursor; }
    int size() const noexcept { return (int) stack.size(); }
    const std::vector<Entry>& entries() const noexcept { return stack; }

private:
    std::vector<Entry> stack;
    int cursor = -1;
};

} // namespace rip
