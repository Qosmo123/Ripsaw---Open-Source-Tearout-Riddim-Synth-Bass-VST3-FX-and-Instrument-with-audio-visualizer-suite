#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "Theme.h"

// Floating Theme, Accent, Glow & Density Studio popover overlay
class ThemeStudioOverlay : public juce::Component
{
public:
    ThemeStudioOverlay (const Theme& activeTheme, int themeIndex, const ThemeOverrides& ov)
        : theme (activeTheme), activeIdx (themeIndex), overrides (ov)
    {
        setWantsKeyboardFocus (true);

        auto setupSlider = [this] (juce::Slider& s, const char* name, double lo, double hi, double val, double step = 0.01)
        {
            s.setSliderStyle (juce::Slider::LinearHorizontal);
            s.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
            s.setRange (lo, hi, step);
            s.setValue (val, juce::dontSendNotification);
            s.onValueChange = [this] { pushOverrides(); };
            addAndMakeVisible (s);
            auto* l = labels.add (new juce::Label());
            l->setText (name, juce::dontSendNotification);
            l->setJustificationType (juce::Justification::centredLeft);
            addAndMakeVisible (l);
        };

        setupSlider (hueSlider,    "ACCENT HUE",    -0.05, 1.0,  overrides.accentHue, 0.005);
        setupSlider (darkSlider,   "BG BRIGHTNESS", -0.25, 0.25, overrides.bgDarkness, 0.005);
        setupSlider (warmSlider,   "BG WARMTH",     -1.0,  1.0,  overrides.bgWarmth, 0.02);
        setupSlider (glowSlider,   "GLOW LEVEL",     0.0,  1.5,  overrides.glowScale, 0.02);
        setupSlider (radSlider,    "CORNER RADIUS", -1.0, 18.0,  overrides.cornerRadius, 0.5);

        uniformToggle.setToggleState (overrides.uniformAccent, juce::dontSendNotification);
        uniformToggle.onClick = [this] { pushOverrides(); };
        addAndMakeVisible (uniformToggle);

        compactToggle.setToggleState (overrides.compactDensity, juce::dontSendNotification);
        compactToggle.onClick = [this] { pushOverrides(); };
        addAndMakeVisible (compactToggle);

        resetBtn.onClick = [this]
        {
            overrides.resetDefaults();
            syncFromState (activeIdx, overrides);
            if (onOverridesChanged) onOverridesChanged (overrides);
        };
        closeBtn.onClick = [this] { if (onClose) onClose(); };
        closeBtn.getProperties().set ("role", "cta");
        addAndMakeVisible (resetBtn);
        addAndMakeVisible (closeBtn);

        const auto& allThemes = themes::all();
        for (int i = 0; i < (int) allThemes.size(); ++i)
        {
            auto* b = swatches.add (new juce::TextButton (allThemes[(size_t) i].name));
            b->onClick = [this, i]
            {
                activeIdx = i;
                if (onSelectTheme) onSelectTheme (i);
                repaint();
            };
            b->setAlpha (0.01f); // hit target underneath custom swatch painting
            addAndMakeVisible (b);
        }

        syncFromState (themeIndex, overrides);
    }

    std::function<void (int)> onSelectTheme;
    std::function<void (const ThemeOverrides&)> onOverridesChanged;
    std::function<void()> onClose;

    void setTheme (const Theme& t, int themeIndex)
    {
        theme = t;
        activeIdx = themeIndex;
        repaint();
    }

    void syncFromState (int themeIndex, const ThemeOverrides& ov)
    {
        activeIdx = themeIndex;
        overrides = ov;
        hueSlider.setValue (ov.accentHue, juce::dontSendNotification);
        darkSlider.setValue (ov.bgDarkness, juce::dontSendNotification);
        warmSlider.setValue (ov.bgWarmth, juce::dontSendNotification);
        glowSlider.setValue (ov.glowScale, juce::dontSendNotification);
        radSlider.setValue (ov.cornerRadius, juce::dontSendNotification);
        uniformToggle.setToggleState (ov.uniformAccent, juce::dontSendNotification);
        compactToggle.setToggleState (ov.compactDensity, juce::dontSendNotification);
        repaint();
    }

    juce::Rectangle<int> cardBounds() const
    {
        return { juce::jmax (16, getWidth() - 404), 52, 386, 476 };
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (! cardBounds().contains (e.position.toInt()) && onClose)
            onClose();
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colours::black.withAlpha (0.38f));

        const auto& t = theme;
        const auto card = cardBounds().toFloat();
        const float rad = juce::jmin (t.radius, 12.0f);

        juce::Path p;
        p.addRoundedRectangle (card, rad);
        juce::DropShadow (juce::Colours::black.withAlpha (0.58f), 28, { 0, 12 }).drawForPath (g, p);

        g.setColour (t.card.withAlpha (0.98f));
        g.fillRoundedRectangle (card, rad);
        g.setColour (t.line.interpolatedWith (t.filter(), 0.35f));
        g.drawRoundedRectangle (card.reduced (0.5f), rad, 1.1f);

        // Header
        g.setColour (t.ink);
        g.setFont (t.font (14.5f, true, true));
        g.drawText ("THEME & STUDIO LOOK", juce::Rectangle<float> (card.getX() + 14.0f, card.getY() + 10.0f, 220.0f, 24.0f), juce::Justification::centredLeft, false);

        g.setColour (t.muted);
        g.setFont (t.monoFont (10.0f, true));
        g.drawText ("10 PRESETS + LIVE TUNE", juce::Rectangle<float> (card.getRight() - 165.0f, card.getY() + 10.0f, 150.0f, 24.0f), juce::Justification::centredRight, false);

        g.setColour (t.line.withMultipliedAlpha (0.55f));
        g.drawHorizontalLine ((int) card.getY() + 38, card.getX() + 12.0f, card.getRight() - 12.0f);

        // Swatch grid custom paint
        const auto& list = themes::all();
        for (int i = 0; i < swatches.size() && i < (int) list.size(); ++i)
        {
            const auto& th = list[(size_t) i];
            const auto r = swatches[i]->getBounds().toFloat().reduced (1.0f);
            const bool sel = (i == activeIdx);
            const float sr = juce::jmin (6.0f, juce::jmax (2.0f, th.radius * 0.4f));

            g.setColour (th.bg);
            g.fillRoundedRectangle (r, sr);
            g.setColour (sel ? t.filter() : th.line);
            g.drawRoundedRectangle (r, sr, sel ? 1.8f : 1.0f);

            // 3 tiny palette dots + short theme label
            const float cy = r.getY() + 11.0f;
            const juce::Colour dots[3] { th.dump, th.holoCyan, th.pump };
            for (int d = 0; d < 3; ++d)
            {
                g.setColour (dots[d]);
                g.fillEllipse (r.getX() + 7.0f + (float) d * 7.5f, cy - 2.5f, 5.0f, 5.0f);
            }
            g.setColour (th.ink);
            g.setFont (t.font (10.5f, sel));
            g.drawFittedText (th.name, (int) r.getX() + 5, (int) r.getY() + 17, (int) r.getWidth() - 10, 18,
                              juce::Justification::centredLeft, 1, 0.72f);
        }

        // Value readouts on right of sliders
        const float vals[5] {
            (float) hueSlider.getValue(), (float) darkSlider.getValue(), (float) warmSlider.getValue(),
            (float) glowSlider.getValue(), (float) radSlider.getValue()
        };
        const juce::Slider* slds[5] { &hueSlider, &darkSlider, &warmSlider, &glowSlider, &radSlider };
        for (int i = 0; i < 5; ++i)
        {
            juce::String txt;
            if (i == 0) txt = vals[i] < 0.0f ? "Theme" : (juce::String (juce::roundToInt (vals[i] * 360.0f)) + " deg");
            else if (i == 1) txt = (vals[i] >= 0.0f ? "+" : "") + juce::String (juce::roundToInt (vals[i] * 100.0f)) + "%";
            else if (i == 2) txt = (vals[i] >= 0.0f ? "+" : "") + juce::String (juce::roundToInt (vals[i] * 100.0f)) + "%";
            else if (i == 3) txt = juce::String (juce::roundToInt (vals[i] * 100.0f)) + "%";
            else txt = vals[i] < 0.0f ? "Auto" : (juce::String (juce::roundToInt (vals[i])) + " px");

            const auto b = slds[i]->getBounds();
            g.setColour (t.ink);
            g.setFont (t.monoFont (10.5f, true));
            g.drawText (txt, b.getRight() + 6, b.getY(), 54, b.getHeight(), juce::Justification::centredRight);
        }
    }

    void resized() override
    {
        auto area = cardBounds().reduced (14, 12);
        area.removeFromTop (32); // header

        // 2 rows x 5 cols swatches
        auto grid = area.removeFromTop (84);
        const int cw = (grid.getWidth() - 16) / 5;
        const int ch = (grid.getHeight() - 4) / 2;
        for (int i = 0; i < swatches.size(); ++i)
        {
            const int row = i / 5, col = i % 5;
            swatches[i]->setBounds (grid.getX() + col * (cw + 4), grid.getY() + row * (ch + 4), cw, ch);
        }

        area.removeFromTop (12);
        juce::Slider* slds[5] { &hueSlider, &darkSlider, &warmSlider, &glowSlider, &radSlider };
        for (int i = 0; i < 5; ++i)
        {
            auto r = area.removeFromTop (28);
            labels[i]->setBounds (r.removeFromLeft (106));
            r.removeFromRight (60); // space for painted readout
            slds[i]->setBounds (r);
            area.removeFromTop (6);
        }

        area.removeFromTop (6);
        auto togRow = area.removeFromTop (28);
        uniformToggle.setBounds (togRow.removeFromLeft (togRow.getWidth() / 2));
        compactToggle.setBounds (togRow);

        area.removeFromTop (14);
        auto btnRow = area.removeFromTop (30);
        resetBtn.setBounds (btnRow.removeFromLeft (130));
        closeBtn.setBounds (btnRow.removeFromRight (96));
    }

private:
    void pushOverrides()
    {
        overrides.accentHue      = (float) hueSlider.getValue();
        overrides.bgDarkness     = (float) darkSlider.getValue();
        overrides.bgWarmth       = (float) warmSlider.getValue();
        overrides.glowScale      = (float) glowSlider.getValue();
        overrides.cornerRadius   = (float) radSlider.getValue();
        overrides.uniformAccent  = uniformToggle.getToggleState();
        overrides.compactDensity = compactToggle.getToggleState();
        repaint();
        if (onOverridesChanged) onOverridesChanged (overrides);
    }

    Theme theme;
    int activeIdx = 0;
    ThemeOverrides overrides;

    juce::OwnedArray<juce::TextButton> swatches;
    juce::OwnedArray<juce::Label> labels;
    juce::Slider hueSlider, darkSlider, warmSlider, glowSlider, radSlider;
    juce::ToggleButton uniformToggle { "Uniform Accent" }, compactToggle { "Compact Panels" };
    juce::TextButton resetBtn { "RESET DEFAULTS" }, closeBtn { "DONE" };
};
