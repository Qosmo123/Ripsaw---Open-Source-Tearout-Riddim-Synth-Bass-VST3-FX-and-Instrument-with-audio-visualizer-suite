#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

// Themes ported from the Pumper app's token sets (web/styles.css):
// Glass, Midnight, Retro, Light, Paper. A theme is just a token set.
struct Theme
{
    juce::String key, name;

    juce::Colour bg, ink, muted, faint;
    juce::Colour surface, surface2, line, input, card;

    // Pumper signal colours + holo palette
    juce::Colour pump, dump, rug, info, holoCyan, holoPurple, holoPink;

    juce::Colour aura1, aura2, aura3;
    juce::Colour uniformCol = juce::Colour (0xff6ad7ff);
    float auraAlpha = 0.0f;   // strength of the background colour blobs
    float glow = 1.0f;        // neon glow multiplier
    float radius = 14.0f;
    float shadowAlpha = 0.0f;
    bool frosted = false;     // blur the background behind panels (glassmorphism)
    bool grain = false;       // paper fibre noise
    bool scanlines = false;   // CRT overlay
    bool mono = false;        // monospace everything
    bool serifHeads = false;
    bool uppercaseHeads = false;
    bool dark = true;
    bool uniformAccent = false;
    bool compactDensity = false;

    // Per-section accents, all drawn from the theme palette (or uniformCol in uniform accent mode)
    juce::Colour distort() const  { return uniformAccent ? uniformCol : dump; }
    juce::Colour comb() const     { return uniformAccent ? uniformCol : rug; }
    juce::Colour formant() const  { return uniformAccent ? uniformCol : holoPurple; }
    juce::Colour filter() const   { return uniformAccent ? uniformCol : holoCyan; }
    juce::Colour ott() const      { return uniformAccent ? uniformCol : holoPink; }
    juce::Colour gate() const     { return uniformAccent ? uniformCol : pump; }
    juce::Colour master() const   { return ink; }
    juce::Colour phaser() const   { return uniformAccent ? uniformCol : info; }
    juce::Colour lfo() const      { return uniformAccent ? uniformCol : holoPurple; }
    juce::Colour label() const    { return ink.withAlpha (dark ? 0.84f : 0.80f); }

    juce::Font font (float size, bool bold = false, bool heading = false) const
    {
        const int style = bold ? juce::Font::bold : juce::Font::plain;
        if (mono) return juce::FontOptions ("Consolas", size, style);
        if (heading && serifHeads) return juce::FontOptions ("Palatino Linotype", size + 1.0f, style);
        return juce::FontOptions ("Segoe UI", size, style);
    }

    juce::Font monoFont (float size, bool bold = false) const
    {
        return juce::FontOptions ("Consolas", size, bold ? juce::Font::bold : juce::Font::plain);
    }
};

namespace themes
{
inline juce::Colour rgba (int r, int g, int b, float a) { return juce::Colour ((juce::uint8) r, (juce::uint8) g, (juce::uint8) b, a); }
inline juce::Colour hex (juce::uint32 v) { return juce::Colour (0xff000000 | v); }

inline Theme glass()
{
    Theme t;
    t.key = "glass"; t.name = "Glass";
    t.bg = hex (0x080c20); t.ink = hex (0xf3f6ff); t.muted = hex (0xb4bee2); t.faint = hex (0x8896be);
    t.surface = rgba (255, 255, 255, 0.07f); t.surface2 = rgba (255, 255, 255, 0.16f);
    t.line = rgba (255, 255, 255, 0.22f); t.input = rgba (6, 10, 28, 0.56f); t.card = rgba (16, 22, 50, 0.96f);
    t.pump = hex (0x6cffc0); t.dump = hex (0xff7d92); t.rug = hex (0xffd27a); t.info = hex (0xa9c1ff);
    t.holoCyan = hex (0x6ad7ff); t.holoPurple = hex (0xc0a6ff); t.holoPink = hex (0xff9bd8);
    t.uniformCol = hex (0x6ad7ff);
    t.aura1 = hex (0x6a5cff); t.aura2 = hex (0x00c8ff); t.aura3 = hex (0xff4fa3);
    t.auraAlpha = 0.48f; t.glow = 1.0f; t.radius = 16.0f; t.shadowAlpha = 0.55f; t.frosted = true;
    return t;
}

inline Theme midnight()
{
    Theme t;
    t.key = "midnight"; t.name = "Midnight";
    t.bg = hex (0x050908); t.ink = hex (0xebf5f0); t.muted = hex (0x93a59e); t.faint = hex (0x72867e);
    t.surface = rgba (255, 255, 255, 0.035f); t.surface2 = rgba (255, 255, 255, 0.08f);
    t.line = rgba (255, 255, 255, 0.10f); t.input = rgba (0, 0, 0, 0.36f); t.card = hex (0x0c1412);
    t.pump = hex (0x5dfdb0); t.dump = hex (0xff6b7a); t.rug = hex (0xffc46b); t.info = hex (0x9db8ff);
    t.holoCyan = hex (0x6ad7ff); t.holoPurple = hex (0xb69cff); t.holoPink = hex (0xff8bd1);
    t.uniformCol = hex (0x5dfdb0);
    t.aura1 = hex (0x1fd98a); t.aura2 = hex (0x2a7dff); t.aura3 = hex (0xff5d8f);
    t.auraAlpha = 0.16f; t.glow = 1.0f; t.radius = 14.0f;
    return t;
}

inline Theme retro()
{
    Theme t;
    t.key = "retro"; t.name = "Retro";
    t.bg = hex (0x0e0902); t.ink = hex (0xffb84d); t.muted = hex (0xc9923d); t.faint = hex (0x986b2b);
    t.surface = rgba (255, 176, 64, 0.05f); t.surface2 = rgba (255, 176, 64, 0.13f);
    t.line = rgba (255, 176, 64, 0.34f); t.input = rgba (0, 0, 0, 0.50f); t.card = hex (0x160f05);
    t.pump = hex (0x7dff6b); t.dump = hex (0xff5a3c); t.rug = hex (0xffe14d); t.info = hex (0x5ad1ff);
    t.holoCyan = hex (0x5ad1ff); t.holoPurple = hex (0xff77c8); t.holoPink = hex (0xff6bd6);
    t.uniformCol = hex (0xffb84d);
    t.glow = 1.25f; t.radius = 0.0f; t.scanlines = true; t.mono = true; t.uppercaseHeads = true;
    return t;
}

inline Theme light()
{
    Theme t;
    t.key = "light"; t.name = "Light";
    t.bg = hex (0xe8ece9); t.ink = hex (0x121816); t.muted = hex (0x4c5a54); t.faint = hex (0x5b6a64);
    t.surface = rgba (255, 255, 255, 0.72f); t.surface2 = hex (0xdde3df);
    t.line = rgba (18, 28, 24, 0.16f); t.input = hex (0xf0f3f1); t.card = hex (0xffffff);
    t.pump = hex (0x08915a); t.dump = hex (0xd2334a); t.rug = hex (0xa8690a); t.info = hex (0x3558cf);
    t.holoCyan = hex (0x178fd1); t.holoPurple = hex (0x7b5ce6); t.holoPink = hex (0xd64896);
    t.uniformCol = hex (0x178fd1);
    t.glow = 0.35f; t.radius = 14.0f; t.shadowAlpha = 0.14f; t.dark = false;
    return t;
}

inline Theme paper()
{
    Theme t;
    t.key = "paper"; t.name = "Paper";
    t.bg = hex (0xded1ba); t.ink = hex (0x2a241b); t.muted = hex (0x5d5242); t.faint = hex (0x6b5f4d);
    t.surface = rgba (248, 242, 228, 0.75f); t.surface2 = hex (0xe2d6be);
    t.line = rgba (74, 58, 32, 0.24f); t.input = hex (0xebe1cb); t.card = hex (0xf6efe0);
    t.pump = hex (0x2c7548); t.dump = hex (0xb04029); t.rug = hex (0x9c6a14); t.info = hex (0x3c5a85);
    t.holoCyan = hex (0x3c5a85); t.holoPurple = hex (0x8a6418); t.holoPink = hex (0xb8892b);
    t.uniformCol = hex (0x9c6a14);
    t.glow = 0.0f; t.radius = 10.0f; t.shadowAlpha = 0.3f; t.grain = true; t.serifHeads = true; t.dark = false;
    return t;
}

inline Theme oled()
{
    Theme t;
    t.key = "oled"; t.name = "OLED Studio";
    t.bg = hex (0x040406); t.ink = hex (0xf2f5fa); t.muted = hex (0x8f98aa); t.faint = hex (0x626b7d);
    t.surface = rgba (255, 255, 255, 0.025f); t.surface2 = rgba (255, 255, 255, 0.075f);
    t.line = rgba (255, 255, 255, 0.11f); t.input = hex (0x090a0e); t.card = hex (0x0c0d12);
    t.pump = hex (0x3ef0a5); t.dump = hex (0xff5c77); t.rug = hex (0xffc966); t.info = hex (0x74a8ff);
    t.holoCyan = hex (0x5ce1ff); t.holoPurple = hex (0xa78bfa); t.holoPink = hex (0xf472b6);
    t.uniformCol = hex (0x5ce1ff);
    t.glow = 0.65f; t.radius = 10.0f;
    return t;
}

inline Theme obsidian()
{
    Theme t;
    t.key = "obsidian"; t.name = "Obsidian Gold";
    t.bg = hex (0x09090b); t.ink = hex (0xf4f1ea); t.muted = hex (0xa69f92); t.faint = hex (0x756f64);
    t.surface = rgba (245, 215, 140, 0.03f); t.surface2 = rgba (245, 215, 140, 0.09f);
    t.line = rgba (232, 188, 94, 0.22f); t.input = hex (0x101014); t.card = hex (0x141419);
    t.pump = hex (0x6ee7b7); t.dump = hex (0xf87171); t.rug = hex (0xe8bc5e); t.info = hex (0x93c5fd);
    t.holoCyan = hex (0xe8bc5e); t.holoPurple = hex (0xc4b5fd); t.holoPink = hex (0xfbbf24);
    t.uniformCol = hex (0xe8bc5e);
    t.aura1 = hex (0xc08c2b); t.aura2 = hex (0x4c3a1a); t.auraAlpha = 0.14f;
    t.glow = 0.70f; t.radius = 12.0f; t.shadowAlpha = 0.45f;
    return t;
}

inline Theme cyber()
{
    Theme t;
    t.key = "cyber"; t.name = "Synthwave Cyber";
    t.bg = hex (0x0c0618); t.ink = hex (0xf7f2ff); t.muted = hex (0xb59fd6); t.faint = hex (0x826ca8);
    t.surface = rgba (255, 255, 255, 0.055f); t.surface2 = rgba (255, 60, 166, 0.14f);
    t.line = rgba (165, 110, 255, 0.28f); t.input = rgba (10, 4, 24, 0.72f); t.card = rgba (22, 11, 42, 0.94f);
    t.pump = hex (0x24f0ff); t.dump = hex (0xff3ca6); t.rug = hex (0xffcc4d); t.info = hex (0x9a6bff);
    t.holoCyan = hex (0x24f0ff); t.holoPurple = hex (0xb36bff); t.holoPink = hex (0xff3ca6);
    t.uniformCol = hex (0x24f0ff);
    t.aura1 = hex (0xff1e8a); t.aura2 = hex (0x00d9ff); t.aura3 = hex (0x7a2cff);
    t.auraAlpha = 0.42f; t.glow = 1.20f; t.radius = 14.0f; t.shadowAlpha = 0.55f; t.frosted = true;
    return t;
}

inline Theme slate()
{
    Theme t;
    t.key = "slate"; t.name = "Ableton Slate";
    t.bg = hex (0x1e1f22); t.ink = hex (0xe8eaed); t.muted = hex (0xa0a6b0); t.faint = hex (0x787e88);
    t.surface = rgba (255, 255, 255, 0.04f); t.surface2 = hex (0x35383e);
    t.line = rgba (255, 255, 255, 0.13f); t.input = hex (0x17181b); t.card = hex (0x2a2c30);
    t.pump = hex (0x5cd69a); t.dump = hex (0xff764d); t.rug = hex (0xf2c14e); t.info = hex (0x6aa6ff);
    t.holoCyan = hex (0x50b8e7); t.holoPurple = hex (0xa78bfa); t.holoPink = hex (0xff764d);
    t.uniformCol = hex (0xff764d);
    t.glow = 0.22f; t.radius = 6.0f;
    return t;
}

inline Theme hardware()
{
    Theme t;
    t.key = "hardware"; t.name = "Hardware Rack";
    t.bg = hex (0x141619); t.ink = hex (0xe9edf2); t.muted = hex (0x9aa2ad); t.faint = hex (0x6d747f);
    t.surface = rgba (255, 255, 255, 0.04f); t.surface2 = hex (0x2c3037);
    t.line = rgba (210, 220, 235, 0.18f); t.input = hex (0x0e1013); t.card = hex (0x202328);
    t.pump = hex (0x36e28a); t.dump = hex (0xff5544); t.rug = hex (0xffae33); t.info = hex (0x55aaff);
    t.holoCyan = hex (0x45c8ff); t.holoPurple = hex (0xb08dff); t.holoPink = hex (0xff6b9d);
    t.uniformCol = hex (0xffae33);
    t.glow = 0.55f; t.radius = 4.0f; t.shadowAlpha = 0.40f; t.uppercaseHeads = true;
    return t;
}

inline const std::vector<Theme>& all()
{
    static const std::vector<Theme> list {
        glass(), midnight(), retro(), light(), paper(),
        oled(), obsidian(), cyber(), slate(), hardware()
    };
    return list;
}

inline int indexOf (const juce::String& key)
{
    const auto& l = all();
    for (int i = 0; i < (int) l.size(); ++i)
        if (l[(size_t) i].key == key) return i;
    return 0;
}
} // namespace themes

struct ThemeOverrides
{
    float accentHue = -0.05f;   // < 0 = theme default, 0..1 = custom hue
    float bgDarkness = 0.0f;    // -0.25..+0.25
    float bgWarmth = 0.0f;      // -1.0..+1.0
    float glowScale = 1.0f;     // 0.0..1.5
    float cornerRadius = -1.0f; // < 0 = theme default, 0..18
    bool uniformAccent = false;
    bool compactDensity = false;

    void resetDefaults() noexcept
    {
        accentHue = -0.05f;
        bgDarkness = 0.0f;
        bgWarmth = 0.0f;
        glowScale = 1.0f;
        cornerRadius = -1.0f;
        uniformAccent = false;
        compactDensity = false;
    }
};

inline Theme applyThemeOverrides (Theme t, const ThemeOverrides& o)
{
    auto shiftTone = [&] (juce::Colour c) -> juce::Colour
    {
        const float a = c.getFloatAlpha();
        float r = c.getFloatRed(), g = c.getFloatGreen(), b = c.getFloatBlue();
        const float d = juce::jlimit (-0.25f, 0.25f, o.bgDarkness);
        const float w = juce::jlimit (-1.0f, 1.0f, o.bgWarmth);
        r = juce::jlimit (0.0f, 1.0f, r + d + w * 0.045f);
        g = juce::jlimit (0.0f, 1.0f, g + d + (w > 0.0f ? w * 0.012f : 0.0f));
        b = juce::jlimit (0.0f, 1.0f, b + d - w * 0.055f);
        return juce::Colour::fromFloatRGBA (r, g, b, a);
    };

    if (std::abs (o.bgDarkness) > 0.002f || std::abs (o.bgWarmth) > 0.002f)
    {
        t.bg     = shiftTone (t.bg);
        t.card   = shiftTone (t.card);
        t.input  = shiftTone (t.input);
        t.surface2 = shiftTone (t.surface2);
    }

    if (o.accentHue >= 0.0f)
    {
        const float h = std::fmod (o.accentHue + 1.0f, 1.0f);
        const float sat = t.dark ? 0.78f : 0.76f;
        const float val = t.dark ? 0.96f : 0.68f;
        t.uniformCol  = juce::Colour::fromHSV (h, sat, val, 1.0f);
        t.holoCyan    = t.uniformCol;
        t.dump        = juce::Colour::fromHSV (std::fmod (h + 0.42f, 1.0f), sat, val, 1.0f);
        t.rug         = juce::Colour::fromHSV (std::fmod (h + 0.14f, 1.0f), sat, val, 1.0f);
        t.pump        = juce::Colour::fromHSV (std::fmod (h + 0.25f, 1.0f), sat, val, 1.0f);
        t.info        = juce::Colour::fromHSV (std::fmod (h + 0.62f, 1.0f), sat, val, 1.0f);
        t.holoPurple  = juce::Colour::fromHSV (std::fmod (h + 0.82f, 1.0f), sat, val, 1.0f);
        t.holoPink    = juce::Colour::fromHSV (std::fmod (h + 0.90f, 1.0f), sat, val, 1.0f);
        t.aura1       = t.uniformCol;
        t.aura2       = t.holoPurple;
    }

    t.glow = juce::jlimit (0.0f, 1.8f, t.glow * o.glowScale);
    if (o.cornerRadius >= 0.0f)
        t.radius = juce::jlimit (0.0f, 18.0f, o.cornerRadius);
    t.uniformAccent = o.uniformAccent;
    t.compactDensity = o.compactDensity;
    return t;
}
