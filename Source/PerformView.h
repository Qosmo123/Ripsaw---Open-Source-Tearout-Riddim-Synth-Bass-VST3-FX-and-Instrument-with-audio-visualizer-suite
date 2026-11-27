#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include "Theme.h"
#include <array>

//==============================================================================
// 3-Zone PERFORM Center Stage (lives inside vizBounds 836 x 482):
//   Left   : Interactive Live XY Performance Pad (Macro XY & 4-Corner Morph + Physics/Trails)
//   Center : Dual Preset Morph Deck (A <-> B Fader + 4-Corner A/B/C/D Patch Grid + Commit/Rand 4)
//   Right  : Custom Macro Mapper (M1..M6 + XY-X/Y, 4 targets/bank, Curve/Min/Max, Knob LEARN, MIDI CC Learn)
//==============================================================================
class PerformView : public juce::Component, private juce::Timer
{
public:
    PerformView (UiContext& c, RipsawAudioProcessor& p)
        : ctx (c), proc (p), xyCanvas (*this)
    {
        addAndMakeVisible (xyCanvas);

        modeMacroBtn.onClick = [this] { setMorphMode (0); };
        modeCornerBtn.onClick = [this]
        {
            auto& me = proc.getMorphEngine();
            for (int s = 0; s < 4; ++s)
                if (! me.slotRef (1, s).valid) proc.captureMorphSlot (1, s);
            setMorphMode (2);
        };
        addAndMakeVisible (modeMacroBtn);
        addAndMakeVisible (modeCornerBtn);

        physicsBox.addItemList ({ "Direct", "Smooth", "Spring", "Orbit" }, 1);
        physicsAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "xyPhysics", physicsBox);
        addAndMakeVisible (physicsBox);

        orbitBox.addItemList ({ "4 Bars", "2 Bars", "1 Bar", "1/2", "1/4", "1/8" }, 1);
        orbitAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "xyOrbitRate", orbitBox);
        addAndMakeVisible (orbitBox);

        // ---- Morph Deck
        abEnableBtn.onClick = [this]
        {
            const int cur = (int) proc.apvts.getRawParameterValue ("morphMode")->load();
            if (cur == 1) setMorphMode (0);
            else
            {
                auto& me = proc.getMorphEngine();
                for (int s = 0; s < 2; ++s)
                    if (! me.slotRef (0, s).valid) proc.captureMorphSlot (0, s);
                setMorphMode (1);
            }
        };
        addAndMakeVisible (abEnableBtn);

        safeBtn.setClickingTogglesState (true);
        safeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "morphSafe", safeBtn);
        addAndMakeVisible (safeBtn);

        abSlider.setSliderStyle (juce::Slider::LinearHorizontal);
        abSlider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        abSlider.onDragStart = [this]
        {
            if ((int) proc.apvts.getRawParameterValue ("morphMode")->load() != 1)
                abEnableBtn.triggerClick();
        };
        abSlider.onDragEnd = [this]
        {
            proc.applyMorphFromParams();
            if (onStateEdited) onStateEdited ("Morph A-B", true);
        };
        abAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "morphAB", abSlider);
        addAndMakeVisible (abSlider);

        capABtn.onClick = [this] { proc.captureMorphSlot (0, 0); repaint(); if (onFlash) onFlash ("Captured current sound to Morph A", 1); };
        capBBtn.onClick = [this] { proc.captureMorphSlot (0, 1); repaint(); if (onFlash) onFlash ("Captured current sound to Morph B", 1); };
        addAndMakeVisible (capABtn);
        addAndMakeVisible (capBBtn);

        for (int s = 0; s < 4; ++s)
        {
            auto* cap = cornerCapBtns.add (new juce::TextButton ("CAP"));
            cap->onClick = [this, s]
            {
                proc.captureMorphSlot (1, s);
                repaint();
                if (onFlash) onFlash ("Captured current patch to Corner " + juce::String::charToString ('A' + s), 1);
            };
            addAndMakeVisible (cap);

            auto* pick = cornerPickBtns.add (new juce::TextButton ("..."));
            pick->onClick = [this, s] { showCornerPickerMenu (1, s); };
            addAndMakeVisible (pick);
        }

        commitBtn.getProperties().set ("role", "cta");
        commitBtn.onClick = [this]
        {
            proc.commitMorph();
            if (onStateEdited) onStateEdited ("Commit Morph", false);
            if (onFlash) onFlash ("Committed morphed sound to patch.", 1);
            refreshFromProcessor();
        };
        addAndMakeVisible (commitBtn);

        rand4Btn.onClick = [this]
        {
            const auto pool = getPool ? getPool() : proc.buildPresetCatalog();
            proc.randomizeMorphCorners (pool);
            setMorphMode (2);
            proc.applyMorphFromParams();
            if (onFlash) onFlash ("Loaded 4 random corners into Morph Pad.", 1);
            refreshFromProcessor();
        };
        addAndMakeVisible (rand4Btn);

        // ---- Custom Macro Mapper
        for (int b = 0; b < rip::CustomMacroState::kNumPerfBanks; ++b)
        {
            auto* btn = bankBtns.add (new juce::TextButton ());
            btn->onClick = [this, b] { activeBank = b; refreshMapperControls(); };
            addAndMakeVisible (btn);
        }

        macroNameEd.onReturnKey = [this] { commitBankName(); };
        macroNameEd.onFocusLost = [this] { commitBankName(); };
        addAndMakeVisible (macroNameEd);

        builtInBtn.onClick = [this]
        {
            if (activeBank >= rip::CustomMacroState::kNumMacros) return;
            auto cm = proc.getCustomMacros();
            cm.builtInOn[(size_t) activeBank] = ! cm.builtInOn[(size_t) activeBank];
            proc.setCustomMacros (cm);
            proc.pushUndoSnapshot ("Macro Built-in FX", false);
            refreshMapperControls();
        };
        addAndMakeVisible (builtInBtn);

        learnKnobBtn.onClick = [this]
        {
            if (onToggleLearnBank)
                onToggleLearnBank (armedLearnBank == activeBank ? -1 : activeBank);
        };
        addAndMakeVisible (learnKnobBtn);

        midiCcBtn.addMouseListener (this, false);
        midiCcBtn.onClick = [this]
        {
            const int armed = proc.getArmedMidiSlot();
            proc.armMidiLearn (armed == activeBank ? -1 : activeBank);
            refreshMapperControls();
        };
        addAndMakeVisible (midiCcBtn);

        midiMorphBtn.addMouseListener (this, false);
        midiMorphBtn.onClick = [this]
        {
            const int armed = proc.getArmedMidiSlot();
            proc.armMidiLearn (armed == 8 ? -1 : 8);
            refreshMapperControls();
        };
        addAndMakeVisible (midiMorphBtn);

        for (int r = 0; r < rip::CustomMacroState::kTargetsPerBank; ++r)
        {
            auto& row = targetRows[(size_t) r];
            row.destBox.addItemList (rip::modDestChoices(), 1);
            row.destBox.onChange = [this, r] { writeTargetRow (r); };
            addAndMakeVisible (row.destBox);

            row.depthSlider.setSliderStyle (juce::Slider::LinearHorizontal);
            row.depthSlider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            row.depthSlider.setRange (-1.0, 1.0, 0.01);
            row.depthSlider.textFromValueFunction = [] (double v)
            {
                const int pct = juce::roundToInt (v * 100.0);
                return (pct > 0 ? "+" : "") + juce::String (pct) + "%";
            };
            row.depthSlider.onValueChange = [this, r] { writeTargetRow (r); };
            row.depthSlider.onDragEnd = [this] { proc.pushUndoSnapshot ("Macro Depth", true); };
            addAndMakeVisible (row.depthSlider);

            row.minSlider.setSliderStyle (juce::Slider::LinearBar);
            row.minSlider.setRange (0.0, 1.0, 0.01);
            row.minSlider.textFromValueFunction = [] (double v) { return "Lo " + juce::String (juce::roundToInt (v * 100.0)); };
            row.minSlider.onValueChange = [this, r] { writeTargetRow (r); };
            addAndMakeVisible (row.minSlider);

            row.maxSlider.setSliderStyle (juce::Slider::LinearBar);
            row.maxSlider.setRange (0.0, 1.0, 0.01);
            row.maxSlider.textFromValueFunction = [] (double v) { return "Hi " + juce::String (juce::roundToInt (v * 100.0)); };
            row.maxSlider.onValueChange = [this, r] { writeTargetRow (r); };
            addAndMakeVisible (row.maxSlider);

            row.curveBtn.onClick = [this, r]
            {
                auto cm = proc.getCustomMacros();
                auto& tgt = cm.targets[(size_t) activeBank][(size_t) r];
                tgt.curve = (tgt.curve + 1) % 3;
                proc.setCustomMacros (cm);
                proc.pushUndoSnapshot ("Macro Curve", false);
                refreshMapperControls();
            };
            addAndMakeVisible (row.curveBtn);

            row.clearBtn.onClick = [this, r]
            {
                auto cm = proc.getCustomMacros();
                cm.targets[(size_t) activeBank][(size_t) r] = rip::CustomMacroState::MacroTarget {};
                proc.setCustomMacros (cm);
                proc.pushUndoSnapshot ("Clear Macro Target", false);
                refreshMapperControls();
            };
            addAndMakeVisible (row.clearBtn);
        }

        refreshTheme();
        refreshFromProcessor();
        startTimerHz (30);
    }

    ~PerformView() override { stopTimer(); }

    std::function<void (const juce::String& label, bool coalesce)> onStateEdited;
    std::function<void (const juce::String& msg, int kind)> onFlash;
    std::function<void (int bank)> onToggleLearnBank;
    std::function<void()> onMacroNamesChanged;
    std::function<std::vector<rip::PresetEntry>()> getPool;

    void setArmedLearnBank (int bank)
    {
        armedLearnBank = bank;
        refreshMapperControls();
    }

    void refreshTheme()
    {
        const auto& t = ctx.theme;
        macroNameEd.setColour (juce::TextEditor::backgroundColourId, t.input);
        macroNameEd.setColour (juce::TextEditor::textColourId, t.ink);
        macroNameEd.setColour (juce::TextEditor::outlineColourId, t.line);
        macroNameEd.setColour (juce::TextEditor::focusedOutlineColourId, t.pump);
        macroNameEd.setFont (t.font (12.0f, true));
        abSlider.setColour (juce::Slider::rotarySliderFillColourId, t.info);
        for (auto& row : targetRows)
        {
            row.depthSlider.setColour (juce::Slider::rotarySliderFillColourId, t.pump);
            row.minSlider.setColour (juce::Slider::trackColourId, t.surface2);
            row.minSlider.setColour (juce::Slider::textBoxTextColourId, t.muted);
            row.maxSlider.setColour (juce::Slider::trackColourId, t.surface2);
            row.maxSlider.setColour (juce::Slider::textBoxTextColourId, t.muted);
        }
        refreshMapperControls();
        repaint();
    }

    void refreshFromProcessor()
    {
        refreshMapperControls();
        updateModeButtons();
        repaint();
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
        {
            if (e.eventComponent == &midiCcBtn)
            {
                proc.clearMidiCc (activeBank);
                refreshMapperControls();
                if (onFlash) onFlash ("Cleared MIDI CC binding.", 1);
            }
            else if (e.eventComponent == &midiMorphBtn)
            {
                proc.clearMidiCc (8);
                refreshMapperControls();
                if (onFlash) onFlash ("Cleared Morph MIDI CC binding.", 1);
            }
        }
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = ctx.theme;
        const float rad = juce::jmin (t.radius * 0.7f, 10.0f);
        auto drawCard = [&] (juce::Rectangle<int> b, const juce::String& title, juce::Colour accent)
        {
            g.setColour (t.frosted ? t.card.withAlpha (0.58f) : t.card);
            g.fillRoundedRectangle (b.toFloat(), rad);
            g.setColour (t.line);
            g.drawRoundedRectangle (b.toFloat().reduced (0.5f), rad, 1.0f);
            g.setColour (accent);
            g.setFont (t.monoFont (11.0f, true));
            g.drawText (title, b.getX() + 10, b.getY() + 6, 170, 16, juce::Justification::centredLeft);
        };

        drawCard (zoneLeft,   "XY PERFORMANCE", t.pump);
        drawCard (zoneCenter, "PRESET MORPH",   t.info);
        drawCard (zoneRight,  "MACRO MAPPER",   t.holoPurple);

        // Morph A/B labels inside zoneCenter
        const auto& me = proc.getMorphEngine();
        g.setFont (t.font (11.5f, true));
        g.setColour (t.label());
        g.drawText ("A: " + me.slotRef (0, 0).label, abSlotRectA, juce::Justification::centredLeft, true);
        g.drawText ("B: " + me.slotRef (0, 1).label, abSlotRectB, juce::Justification::centredRight, true);

        // 4-Corner cards
        const int mode = (int) proc.apvts.getRawParameterValue ("morphMode")->load();
        const float mx = proc.apvts.getRawParameterValue ("morphX")->load();
        const float my = proc.apvts.getRawParameterValue ("morphY")->load();
        const float ab = proc.apvts.getRawParameterValue ("morphAB")->load();
        std::array<float, 4> w {};
        me.computeWeights (mode == 1 ? 1 : 2, ab, mx, my, w);

        const juce::Colour cornerCols[4] { t.pump, t.info, t.rug, t.holoPink };
        for (int s = 0; s < 4; ++s)
        {
            const auto cb = cornerCardRects[(size_t) s].toFloat();
            g.setColour (t.input.withAlpha (t.dark ? 0.65f : 0.85f));
            g.fillRoundedRectangle (cb, 7.0f);
            const float wt = mode == 2 ? w[(size_t) s] : 0.0f;
            if (wt > 0.01f)
            {
                g.setColour (cornerCols[s].withAlpha (0.14f + 0.16f * wt));
                g.fillRoundedRectangle (cb, 7.0f);
            }
            g.setColour (wt > 0.35f ? cornerCols[s] : t.line);
            g.drawRoundedRectangle (cb.reduced (0.5f), 7.0f, wt > 0.35f ? 1.4f : 1.0f);

            g.setColour (cornerCols[s]);
            g.setFont (t.monoFont (12.0f, true));
            g.drawText (juce::String::charToString ('A' + s), (int) cb.getX() + 7, (int) cb.getY() + 5, 18, 16, juce::Justification::centredLeft);

            if (mode == 2)
            {
                g.setColour (t.muted);
                g.setFont (t.monoFont (10.5f, true));
                g.drawText (juce::String (juce::roundToInt (wt * 100.0f)) + "%", (int) cb.getRight() - 42, (int) cb.getY() + 5, 36, 16, juce::Justification::centredRight);
            }

            g.setColour (t.ink);
            g.setFont (t.font (11.5f, true));
            g.drawText (me.slotRef (1, s).label, (int) cb.getX() + 7, (int) cb.getY() + 25, (int) cb.getWidth() - 14, 24, juce::Justification::centredLeft, true);

            // Weight meter bar
            auto bar = cb.reduced (7.0f, 0.0f).withTop (cb.getBottom() - 32.0f).withHeight (3.5f);
            g.setColour (t.surface2);
            g.fillRoundedRectangle (bar, 1.7f);
            if (wt > 0.01f)
            {
                g.setColour (cornerCols[s]);
                g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * wt), 1.7f);
            }
        }
    }

    void resized() override
    {
        auto b = getLocalBounds();
        const int gap = 8;
        zoneLeft   = b.removeFromLeft (296); b.removeFromLeft (gap);
        zoneCenter = b.removeFromLeft (258); b.removeFromLeft (gap);
        zoneRight  = b;

        // Zone Left
        {
            auto a = zoneLeft.reduced (8, 8);
            auto hdr = a.removeFromTop (22);
            hdr.removeFromLeft (112);
            modeCornerBtn.setBounds (hdr.removeFromRight (74));
            hdr.removeFromRight (4);
            modeMacroBtn.setBounds (hdr.removeFromRight (74));
            a.removeFromTop (6);
            auto bot = a.removeFromBottom (26);
            physicsBox.setBounds (bot.removeFromLeft (134));
            bot.removeFromLeft (6);
            orbitBox.setBounds (bot);
            a.removeFromBottom (6);
            xyCanvas.setBounds (a);
        }

        // Zone Center
        {
            auto a = zoneCenter.reduced (8, 8);
            auto hdr = a.removeFromTop (22);
            hdr.removeFromLeft (104);
            safeBtn.setBounds (hdr.removeFromRight (56));
            hdr.removeFromRight (4);
            abEnableBtn.setBounds (hdr.removeFromRight (66));
            a.removeFromTop (6);

            auto abLbl = a.removeFromTop (18);
            abSlotRectA = abLbl.removeFromLeft (abLbl.getWidth() / 2);
            abSlotRectB = abLbl;
            abSlider.setBounds (a.removeFromTop (24));
            a.removeFromTop (4);

            auto capRow = a.removeFromTop (22);
            capABtn.setBounds (capRow.removeFromLeft (72));
            capBBtn.setBounds (capRow.removeFromRight (72));
            a.removeFromTop (10);

            auto bot = a.removeFromBottom (28);
            rand4Btn.setBounds (bot.removeFromRight (80));
            bot.removeFromRight (6);
            commitBtn.setBounds (bot);
            a.removeFromBottom (8);

            // 2x2 Corners grid
            const int cg = 6;
            const int cw = (a.getWidth() - cg) / 2;
            const int ch = (a.getHeight() - cg) / 2;
            for (int s = 0; s < 4; ++s)
            {
                const int cx = a.getX() + (s & 1) * (cw + cg);
                const int cy = a.getY() + (s >> 1) * (ch + cg);
                juce::Rectangle<int> cr (cx, cy, cw, ch);
                cornerCardRects[(size_t) s] = cr;
                auto brow = cr.reduced (6, 5).removeFromBottom (22);
                cornerPickBtns[s]->setBounds (brow.removeFromRight (32));
                brow.removeFromRight (4);
                cornerCapBtns[s]->setBounds (brow);
            }
        }

        // Zone Right
        {
            auto a = zoneRight.reduced (8, 8);
            a.removeFromTop (22);
            auto bg = a.removeFromTop (48);
            const int gw = (bg.getWidth() - 9) / 4;
            for (int r = 0; r < 2; ++r)
            {
                auto row = bg.removeFromTop (22);
                for (int c = 0; c < 4; ++c)
                {
                    bankBtns[r * 4 + c]->setBounds (row.removeFromLeft (gw));
                    row.removeFromLeft (3);
                }
                bg.removeFromTop (4);
            }
            a.removeFromTop (6);

            auto ctl = a.removeFromTop (24);
            macroNameEd.setBounds (ctl.removeFromLeft (86));
            ctl.removeFromLeft (4);
            builtInBtn.setBounds (ctl.removeFromLeft (52));
            ctl.removeFromLeft (4);
            learnKnobBtn.setBounds (ctl.removeFromLeft (56));
            ctl.removeFromLeft (4);
            midiCcBtn.setBounds (ctl);
            a.removeFromTop (6);

            auto foot = a.removeFromBottom (24);
            midiMorphBtn.setBounds (foot);
            a.removeFromBottom (6);

            const int rh = (a.getHeight() - 12) / 4;
            for (int r = 0; r < rip::CustomMacroState::kTargetsPerBank; ++r)
            {
                auto card = a.removeFromTop (rh);
                a.removeFromTop (4);
                auto r1 = card.removeFromTop (23);
                targetRows[(size_t) r].clearBtn.setBounds (r1.removeFromRight (24));
                r1.removeFromRight (3);
                targetRows[(size_t) r].curveBtn.setBounds (r1.removeFromRight (38));
                r1.removeFromRight (3);
                targetRows[(size_t) r].destBox.setBounds (r1);
                card.removeFromTop (3);
                auto r2 = card.removeFromTop (22);
                targetRows[(size_t) r].maxSlider.setBounds (r2.removeFromRight (44));
                r2.removeFromRight (3);
                targetRows[(size_t) r].minSlider.setBounds (r2.removeFromRight (44));
                r2.removeFromRight (3);
                targetRows[(size_t) r].depthSlider.setBounds (r2);
            }
        }
    }

private:
    struct XyPadCanvas : public juce::Component
    {
        explicit XyPadCanvas (PerformView& owner) : pv (owner) {}

        void timerTick()
        {
            const int mode = (int) pv.proc.apvts.getRawParameterValue ("morphMode")->load();
            const float curX = (mode == 2) ? pv.proc.apvts.getRawParameterValue ("morphX")->load()
                                           : pv.proc.uiPerfX.load (std::memory_order_relaxed);
            const float curY = (mode == 2) ? pv.proc.apvts.getRawParameterValue ("morphY")->load()
                                           : pv.proc.uiPerfY.load (std::memory_order_relaxed);
            trail.insert (trail.begin(), { curX, curY });
            if (trail.size() > 24) trail.pop_back();
            repaint();
        }

        void paint (juce::Graphics& g) override
        {
            const auto& t = pv.ctx.theme;
            const auto r = getLocalBounds().toFloat().reduced (1.0f);
            g.setColour (t.input.withAlpha (t.dark ? 0.85f : 0.92f));
            g.fillRoundedRectangle (r, 8.0f);
            g.setColour (t.line);
            g.drawRoundedRectangle (r, 8.0f, 1.0f);

            const int mode = (int) pv.proc.apvts.getRawParameterValue ("morphMode")->load();
            const bool isMorph = (mode == 2);
            const juce::Colour accent = isMorph ? t.info : t.pump;

            // 4x4 Grid & center axis lines
            g.setColour (t.line.withAlpha (0.45f));
            for (int k = 1; k < 4; ++k)
            {
                const float gx = r.getX() + r.getWidth() * (float) k * 0.25f;
                const float gy = r.getY() + r.getHeight() * (float) k * 0.25f;
                g.drawVerticalLine ((int) gx, r.getY() + 2.0f, r.getBottom() - 2.0f);
                g.drawHorizontalLine ((int) gy, r.getX() + 2.0f, r.getRight() - 2.0f);
            }

            // Corner or Axis labels
            g.setFont (t.monoFont (10.0f, true));
            if (isMorph)
            {
                const auto& me = pv.proc.getMorphEngine();
                g.setColour (t.pump.withAlpha (0.85f));
                g.drawText ("A " + me.slotRef (1, 0).label, r.reduced (8.0f, 6.0f), juce::Justification::topLeft, true);
                g.setColour (t.info.withAlpha (0.85f));
                g.drawText (me.slotRef (1, 1).label + " B", r.reduced (8.0f, 6.0f), juce::Justification::topRight, true);
                g.setColour (t.rug.withAlpha (0.85f));
                g.drawText ("C " + me.slotRef (1, 2).label, r.reduced (8.0f, 6.0f), juce::Justification::bottomLeft, true);
                g.setColour (t.holoPink.withAlpha (0.85f));
                g.drawText (me.slotRef (1, 3).label + " D", r.reduced (8.0f, 6.0f), juce::Justification::bottomRight, true);
            }
            else
            {
                g.setColour (t.muted);
                g.drawText ("Y " + pv.summarizeBank (7), r.reduced (8.0f, 6.0f), juce::Justification::topLeft, true);
                g.drawText ("X " + pv.summarizeBank (6), r.reduced (8.0f, 6.0f), juce::Justification::bottomRight, true);
            }

            const float curX = isMorph ? pv.proc.apvts.getRawParameterValue ("morphX")->load()
                                         : pv.proc.uiPerfX.load (std::memory_order_relaxed);
            const float curY = isMorph ? pv.proc.apvts.getRawParameterValue ("morphY")->load()
                                         : pv.proc.uiPerfY.load (std::memory_order_relaxed);
            const float px = r.getX() + curX * r.getWidth();
            const float py = r.getY() + (isMorph ? curY : (1.0f - curY)) * r.getHeight();

            // Ambient radial glow + audio-reactive halo
            const float audio = juce::jlimit (0.0f, 1.0f, juce::jmax (pv.proc.uiOutPeak[0].load(), pv.proc.uiOutPeak[1].load()));
            const float glowRad = 72.0f + 42.0f * audio;
            g.setGradientFill (juce::ColourGradient (accent.withAlpha (0.28f + 0.18f * audio), px, py,
                                                     accent.withAlpha (0.0f), px + glowRad, py, true));
            g.fillEllipse (px - glowRad, py - glowRad, glowRad * 2.0f, glowRad * 2.0f);

            // Comet trail
            if (trail.size() > 1)
                for (size_t i = trail.size(); i-- > 1;)
            {
                const float alpha = 1.0f - (float) i / (float) trail.size();
                const float tx = r.getX() + trail[i].x * r.getWidth();
                const float ty = r.getY() + (isMorph ? trail[i].y : (1.0f - trail[i].y)) * r.getHeight();
                const float pr = 2.0f + 5.0f * alpha;
                g.setColour (accent.withAlpha (alpha * 0.42f));
                g.fillEllipse (tx - pr, ty - pr, pr * 2.0f, pr * 2.0f);
            }

            // Crosshair + puck
            g.setColour (accent.withAlpha (0.35f));
            g.drawVerticalLine ((int) px, r.getY() + 2.0f, r.getBottom() - 2.0f);
            g.drawHorizontalLine ((int) py, r.getX() + 2.0f, r.getRight() - 2.0f);

            const float halo = 11.0f + 8.0f * audio;
            g.setColour (accent.withAlpha (0.55f));
            g.drawEllipse (px - halo, py - halo, halo * 2.0f, halo * 2.0f, 1.4f);

            g.setColour (accent);
            g.fillEllipse (px - 7.5f, py - 7.5f, 15.0f, 15.0f);
            g.setColour (t.ink);
            g.fillEllipse (px - 3.0f, py - 3.0f, 6.0f, 6.0f);
        }

        void mouseDown (const juce::MouseEvent& e) override
        {
            const int mode = (int) pv.proc.apvts.getRawParameterValue ("morphMode")->load();
            if (mode != 2) pv.proc.uiXyDragging.store (true, std::memory_order_relaxed);
            dragAnchorNorm = { pv.proc.apvts.getRawParameterValue (mode == 2 ? "morphX" : "perfX")->load(),
                               pv.proc.apvts.getRawParameterValue (mode == 2 ? "morphY" : "perfY")->load() };
            dragAnchorPx = e.position;
            beginGestures (mode == 2);
            updateFromMouse (e);
        }

        void mouseDrag (const juce::MouseEvent& e) override { updateFromMouse (e); }

        void mouseUp (const juce::MouseEvent&) override
        {
            const int mode = (int) pv.proc.apvts.getRawParameterValue ("morphMode")->load();
            pv.proc.uiXyDragging.store (false, std::memory_order_relaxed);
            if (mode == 2)
            {
                pv.proc.applyMorphFromParams();
                if (pv.onStateEdited) pv.onStateEdited ("4-Corner Morph", true);
            }
            else
            {
                const int phys = (int) pv.proc.apvts.getRawParameterValue ("xyPhysics")->load();
                if (phys == 2) // Spring back toward center on release
                {
                    if (auto* px = pv.proc.apvts.getParameter ("perfX")) px->setValueNotifyingHost (0.5f);
                    if (auto* py = pv.proc.apvts.getParameter ("perfY")) py->setValueNotifyingHost (0.5f);
                }
                if (pv.onStateEdited) pv.onStateEdited ("XY Pad", true);
            }
            endGestures (mode == 2);
        }

        void mouseDoubleClick (const juce::MouseEvent&) override
        {
            const int mode = (int) pv.proc.apvts.getRawParameterValue ("morphMode")->load();
            const float resetVal = mode == 2 ? 0.0f : 0.5f;
            beginGestures (mode == 2);
            if (auto* px = pv.proc.apvts.getParameter (mode == 2 ? "morphX" : "perfX")) px->setValueNotifyingHost (resetVal);
            if (auto* py = pv.proc.apvts.getParameter (mode == 2 ? "morphY" : "perfY")) py->setValueNotifyingHost (resetVal);
            endGestures (mode == 2);
            if (mode == 2) pv.proc.applyMorphFromParams();
            if (pv.onStateEdited) pv.onStateEdited (mode == 2 ? "Reset Morph XY" : "Reset XY Pad", false);
        }

    private:
        void beginGestures (bool isMorph)
        {
            if (auto* px = pv.proc.apvts.getParameter (isMorph ? "morphX" : "perfX")) px->beginChangeGesture();
            if (auto* py = pv.proc.apvts.getParameter (isMorph ? "morphY" : "perfY")) py->beginChangeGesture();
        }
        void endGestures (bool isMorph)
        {
            if (auto* px = pv.proc.apvts.getParameter (isMorph ? "morphX" : "perfX")) px->endChangeGesture();
            if (auto* py = pv.proc.apvts.getParameter (isMorph ? "morphY" : "perfY")) py->endChangeGesture();
        }
        void updateFromMouse (const juce::MouseEvent& e)
        {
            const int mode = (int) pv.proc.apvts.getRawParameterValue ("morphMode")->load();
            const bool isMorph = (mode == 2);
            const auto r = getLocalBounds().toFloat().reduced (1.0f);
            float nx = 0.5f, ny = 0.5f;
            if (e.mods.isShiftDown())
            {
                const float dx = (e.position.x - dragAnchorPx.x) / juce::jmax (1.0f, r.getWidth()) * 0.25f;
                const float dy = (e.position.y - dragAnchorPx.y) / juce::jmax (1.0f, r.getHeight()) * 0.25f;
                nx = juce::jlimit (0.0f, 1.0f, dragAnchorNorm.x + dx);
                ny = juce::jlimit (0.0f, 1.0f, dragAnchorNorm.y + (isMorph ? dy : -dy));
            }
            else
            {
                nx = juce::jlimit (0.0f, 1.0f, (e.position.x - r.getX()) / juce::jmax (1.0f, r.getWidth()));
                const float rawY = juce::jlimit (0.0f, 1.0f, (e.position.y - r.getY()) / juce::jmax (1.0f, r.getHeight()));
                ny = isMorph ? rawY : (1.0f - rawY);
            }
            if (auto* px = pv.proc.apvts.getParameter (isMorph ? "morphX" : "perfX")) px->setValueNotifyingHost (nx);
            if (auto* py = pv.proc.apvts.getParameter (isMorph ? "morphY" : "perfY")) py->setValueNotifyingHost (ny);
            if (isMorph) pv.proc.applyMorphFromParams();
        }

        PerformView& pv;
        std::vector<juce::Point<float>> trail;
        juce::Point<float> dragAnchorNorm { 0.5f, 0.5f }, dragAnchorPx { 0.0f, 0.0f };
    };

    void timerCallback() override
    {
        xyCanvas.timerTick();
        const int phys = (int) proc.apvts.getRawParameterValue ("xyPhysics")->load();
        orbitBox.setEnabled (phys == 3);
        const int mMode = (int) proc.apvts.getRawParameterValue ("morphMode")->load();
        if (mMode != lastSeenMorphMode)
        {
            lastSeenMorphMode = mMode;
            updateModeButtons();
            repaint();
        }
        const int armed = proc.getArmedMidiSlot();
        if (armed != lastSeenMidiArm)
        {
            lastSeenMidiArm = armed;
            refreshMapperControls();
        }
    }

    void setMorphMode (int mode)
    {
        if (auto* prm = proc.apvts.getParameter ("morphMode"))
        {
            prm->beginChangeGesture();
            prm->setValueNotifyingHost (prm->convertTo0to1 ((float) mode));
            prm->endChangeGesture();
        }
        if (mode > 0) proc.applyMorphFromParams();
        updateModeButtons();
        repaint();
    }

    void updateModeButtons()
    {
        const int mMode = (int) proc.apvts.getRawParameterValue ("morphMode")->load();
        modeMacroBtn.getProperties().set ("role", mMode != 2 ? "live" : "");
        modeCornerBtn.getProperties().set ("role", mMode == 2 ? "live" : "");
        abEnableBtn.getProperties().set ("role", mMode == 1 ? "toggle" : "");
        modeMacroBtn.repaint();
        modeCornerBtn.repaint();
        abEnableBtn.repaint();
    }

    juce::String summarizeBank (int bank) const
    {
        const auto cm = proc.getCustomMacros();
        for (const auto& t : cm.targets[(size_t) bank])
            if (t.isActive()) return rip::kModDests[(size_t) t.destIdx].name;
        return "Unassigned (Mod Matrix)";
    }

    void commitBankName()
    {
        if (activeBank < 0 || activeBank >= rip::CustomMacroState::kNumMacros) return;
        auto cm = proc.getCustomMacros();
        const auto txt = macroNameEd.getText().trim().substring (0, 14);
        cm.names[(size_t) activeBank] = txt.isNotEmpty() ? txt : rip::CustomMacroState::defaultMacroName (activeBank);
        proc.setCustomMacros (cm);
        proc.pushUndoSnapshot ("Rename Macro", false);
        refreshMapperControls();
        if (onMacroNamesChanged) onMacroNamesChanged();
    }

    void refreshMapperControls()
    {
        updatingMapper = true;
        const auto cm = proc.getCustomMacros();
        for (int b = 0; b < rip::CustomMacroState::kNumPerfBanks; ++b)
        {
            juce::String lbl = rip::CustomMacroState::bankDisplayName (b, cm);
            const int cnt = cm.countActiveTargets (b);
            if (cnt > 0) lbl += " (" + juce::String (cnt) + ")";
            bankBtns[b]->setButtonText (lbl);
            bankBtns[b]->getProperties().set ("role", b == activeBank ? "toggle" : (cnt > 0 ? "tab" : ""));
            bankBtns[b]->repaint();
        }

        const bool isMacro = activeBank < rip::CustomMacroState::kNumMacros;
        macroNameEd.setEnabled (isMacro);
        macroNameEd.setText (rip::CustomMacroState::bankDisplayName (activeBank, cm), juce::dontSendNotification);
        builtInBtn.setEnabled (isMacro);
        const bool bi = isMacro ? cm.builtInOn[(size_t) activeBank] : false;
        builtInBtn.setButtonText (bi ? "FX ON" : "FX OFF");
        builtInBtn.getProperties().set ("role", (isMacro && bi) ? "toggle" : "");
        builtInBtn.repaint();

        const bool learningThis = (armedLearnBank == activeBank);
        learnKnobBtn.setButtonText (learningThis ? "PICK..." : "LEARN");
        learnKnobBtn.getProperties().set ("role", learningThis ? "armed" : "");
        learnKnobBtn.repaint();

        const int cc = cm.midiCc[(size_t) activeBank];
        const int armedMidi = proc.getArmedMidiSlot();
        if (armedMidi == activeBank)      midiCcBtn.setButtonText ("WAIT CC...");
        else if (cc >= 0)                 midiCcBtn.setButtonText ("CC " + juce::String (cc));
        else                              midiCcBtn.setButtonText ("MIDI");
        midiCcBtn.getProperties().set ("role", armedMidi == activeBank ? "armed" : (cc >= 0 ? "live" : ""));
        midiCcBtn.repaint();

        const int mcc = cm.midiCc[8];
        if (armedMidi == 8)      midiMorphBtn.setButtonText ("WAIT MORPH MIDI CC...");
        else if (mcc >= 0)       midiMorphBtn.setButtonText ("MORPH MIDI CC: CC " + juce::String (mcc) + " (R-Click Clear)");
        else                     midiMorphBtn.setButtonText ("LEARN MORPH A-B MIDI CC");
        midiMorphBtn.getProperties().set ("role", armedMidi == 8 ? "armed" : (mcc >= 0 ? "live" : ""));
        midiMorphBtn.repaint();

        static const char* curves[] { "LIN", "EXP", "LOG" };
        for (int r = 0; r < rip::CustomMacroState::kTargetsPerBank; ++r)
        {
            const auto& tgt = cm.targets[(size_t) activeBank][(size_t) r];
            auto& row = targetRows[(size_t) r];
            row.destBox.setSelectedId (tgt.destIdx >= 0 ? tgt.destIdx + 2 : 1, juce::dontSendNotification);
            row.depthSlider.setValue ((double) tgt.depth, juce::dontSendNotification);
            row.minSlider.setValue ((double) tgt.minNorm, juce::dontSendNotification);
            row.maxSlider.setValue ((double) tgt.maxNorm, juce::dontSendNotification);
            row.curveBtn.setButtonText (curves[juce::jlimit (0, 2, tgt.curve)]);
        }
        updatingMapper = false;
    }

    void writeTargetRow (int r)
    {
        if (updatingMapper) return;
        auto cm = proc.getCustomMacros();
        auto& tgt = cm.targets[(size_t) activeBank][(size_t) r];
        const auto& row = targetRows[(size_t) r];
        const int id = row.destBox.getSelectedId();
        tgt.destIdx = id >= 2 ? (id - 2) : -1;
        tgt.depth = (float) row.depthSlider.getValue();
        if (tgt.destIdx >= 0 && std::abs (tgt.depth) < 0.001f)
        {
            tgt.depth = 0.50f;
            updatingMapper = true;
            targetRows[(size_t) r].depthSlider.setValue (0.50, juce::dontSendNotification);
            updatingMapper = false;
        }
        tgt.minNorm = (float) row.minSlider.getValue();
        tgt.maxNorm = (float) row.maxSlider.getValue();
        proc.setCustomMacros (cm);
    }

    void showCornerPickerMenu (int kind, int slot)
    {
        juce::PopupMenu m;
        m.addItem ("Capture Current Patch", [this, kind, slot]
        {
            proc.captureMorphSlot (kind, slot);
            repaint();
        });
        m.addSeparator();
        const auto catalog = proc.buildPresetCatalog();
        for (const auto& cat : RipsawAudioProcessor::programCategoryOrder())
        {
            juce::PopupMenu sub;
            int added = 0;
            for (const auto& e : catalog)
            {
                if (e.isUser || e.category != cat) continue;
                const int idx = e.factoryIndex;
                const auto nm = e.name;
                sub.addItem (nm, [this, kind, slot, idx, nm]
                {
                    proc.loadFactoryPresetToMorphSlot (kind, slot, idx);
                    proc.applyMorphFromParams();
                    repaint();
                    if (onFlash) onFlash ("Loaded '" + nm + "' to Morph " + juce::String::charToString ('A' + slot), 1);
                });
                ++added;
            }
            if (added > 0) m.addSubMenu (cat, sub);
        }
        juce::PopupMenu userSub;
        int uCount = 0;
        for (const auto& e : catalog)
        {
            if (! e.isUser) continue;
            const auto f = e.userFile;
            const auto nm = e.name;
            userSub.addItem (nm, [this, kind, slot, f, nm]
            {
                proc.loadUserPresetToMorphSlot (kind, slot, f);
                proc.applyMorphFromParams();
                repaint();
                if (onFlash) onFlash ("Loaded '" + nm + "' to Morph " + juce::String::charToString ('A' + slot), 1);
            });
            ++uCount;
        }
        if (uCount > 0) m.addSubMenu ("User Presets", userSub);

        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (cornerPickBtns[slot]));
    }

    UiContext& ctx;
    RipsawAudioProcessor& proc;
    juce::Rectangle<int> zoneLeft, zoneCenter, zoneRight, abSlotRectA, abSlotRectB;
    std::array<juce::Rectangle<int>, 4> cornerCardRects;

    XyPadCanvas xyCanvas;
    juce::TextButton modeMacroBtn { "MACRO XY" }, modeCornerBtn { "4-CORNER" };
    juce::ComboBox physicsBox, orbitBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> physicsAtt, orbitAtt;

    juce::TextButton abEnableBtn { "A-B ON" }, safeBtn { "SAFE" }, capABtn { "CAP A" }, capBBtn { "CAP B" };
    juce::Slider abSlider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> abAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> safeAtt;
    juce::OwnedArray<juce::TextButton> cornerCapBtns, cornerPickBtns;
    juce::TextButton commitBtn { "COMMIT MORPH" }, rand4Btn { "RAND 4" };

    juce::OwnedArray<juce::TextButton> bankBtns;
    juce::TextEditor macroNameEd;
    juce::TextButton builtInBtn { "FX ON" }, learnKnobBtn { "LEARN" }, midiCcBtn { "MIDI" }, midiMorphBtn { "LEARN MORPH A-B MIDI CC" };
    struct TargetRow
    {
        juce::ComboBox destBox;
        juce::Slider depthSlider, minSlider, maxSlider;
        juce::TextButton curveBtn { "LIN" }, clearBtn { "X" };
    };
    std::array<TargetRow, rip::CustomMacroState::kTargetsPerBank> targetRows;

    int activeBank = 0, armedLearnBank = -1, lastSeenMorphMode = -1, lastSeenMidiArm = -2;
    bool updatingMapper = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PerformView)
};
