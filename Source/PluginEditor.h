#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include "PluginProcessor.h"
#include "Theme.h"
#include "VizHost.h"

// Shared, theme-dependent drawing state owned by the editor
struct UiContext
{
    Theme theme = themes::glass();
    ThemeOverrides themeOverrides;
    juce::Image background; // full-size rendered backdrop
    juce::Image frosted;    // downscaled + blurred backdrop for glass panels
    static constexpr int frostScale = 4;
    const std::atomic<float>* modNorm = nullptr;   // live modulated positions, for the rings on modulated knobs
    bool draggingMod = false;
    int learnBank = -1; // >= 0 when 1-click Macro/XY Knob Learn is armed
    bool dragPillActive = false;
    juce::String dragPillText;
    juce::Rectangle<int> dragPillKnobBounds;
    static constexpr int baseW = 1720, baseH = 1160;
};

#include "PresetBrowser.h"
#include "PerformView.h"
#include "ThemeStudio.h"
#include "CommandPalette.h"

//==============================================================================
class RipLookAndFeel : public juce::LookAndFeel_V4
{
public:
    explicit RipLookAndFeel (UiContext& c) : ctx (c) {}
    void applyTheme();

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float sliderPos, float minPos, float maxPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool highlighted, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return ctx.theme.font (13.0f, true); }
    juce::Font getPopupMenuFont() override { return ctx.theme.font (14.5f); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return ctx.theme.font (12.5f, true); }
    juce::Font getLabelFont (juce::Label& l) override;

private:
    UiContext& ctx;
};

//==============================================================================
// A slider whose right-click opens Ripsaw's modulation menu instead of turning it
struct ModSlider : juce::Slider
{
    std::function<void()> onRightClick;
    std::function<bool()> onInterceptLeftClick;
    void mouseDown (const juce::MouseEvent& e) override
    {
        rightClick = e.mods.isPopupMenu();
        if (rightClick) { if (onRightClick) onRightClick(); return; }
        if (onInterceptLeftClick && onInterceptLeftClick()) { intercepted = true; return; }
        intercepted = false;
        juce::Slider::mouseDown (e);
    }
    void mouseDrag (const juce::MouseEvent& e) override { if (! rightClick && ! intercepted) juce::Slider::mouseDrag (e); }
    void mouseUp (const juce::MouseEvent& e) override { if (! rightClick && ! intercepted) juce::Slider::mouseUp (e); rightClick = false; intercepted = false; }
    bool rightClick = false, intercepted = false;
};

//==============================================================================
// Hero knobs show their value underneath. Small knobs show their name, and
// swap it for the live value while you hover or drag.
struct Knob : juce::Component, public juce::DragAndDropTarget
{
    Knob (juce::AudioProcessorValueTreeState&, const juce::String& id, const juce::String& name, bool hero);
    void resized() override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void setColours (juce::Colour accent, juce::Colour nameCol, juce::Colour valueCol);
    void showValue (bool);

    ModSlider slider;
    juce::Label label;
    juce::String name;
    juce::Colour nameColour, valueColour;
    UiContext* uiCtx = nullptr;
    bool hero, dragging = false, showingValue = false, sideLabel = false, wasModded = false, hasModRoute = false;
    int modDest = -1;   // index into the mod matrix destinations, or -1
    bool dropHover = false;

    // drop a modulator's handle onto the knob to modulate it
    bool isInterestedInDragSource (const SourceDetails&) override;
    void itemDragEnter (const SourceDetails&) override { dropHover = true; repaint(); }
    void itemDragExit (const SourceDetails&) override { dropHover = false; repaint(); }
    void itemDropped (const SourceDetails&) override;
    void paintOverChildren (juce::Graphics&) override;
    std::function<void()> onGestureEnd;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
};

// A live display. The editor repaints all of them from one timer.
struct Visual : juce::Component
{
    Visual (UiContext& c, RipsawAudioProcessor& p) : ctx (c), proc (p) { setInterceptsMouseClicks (false, false); }
    virtual void tick() { repaint(); }
    UiContext& ctx;
    RipsawAudioProcessor& proc;
};

//==============================================================================
class ModulePanel : public juce::Component
{
public:
    using AccentFn = juce::Colour (Theme::*)() const;
    // Strip: tall module with a hero knob. Rack: wide panel, knobs in rows.
    // Row: one layer per row (name + controls, waveform display, knobs), as on the GunSmith and Drums pages.
    enum class Layout { Strip, Rack, Row };

    ModulePanel (UiContext&, juce::AudioProcessorValueTreeState&, const juce::String& title, AccentFn,
                 const juce::String& powerId = {});

    void setLayout (Layout l, int rows = 1) { layout = l; rackRows = rows; }
    void setHero (const juce::String& id, const juce::String& name);
    void addKnob (const juce::String& id, const juce::String& name);
    void addChoice (const juce::String& id, int width);
    void addToggle (const juce::String& id, const juce::String& text, int width);
    void addButton (const juce::String& text, int width, std::function<void()> onClick, const juce::String& tipId, bool primary = false);
    void setVisual (juce::Component* v) { visual = v; addAndMakeVisible (v); }
    void addHeaderItem (juce::Component* c, int width) { extras.add (c); addAndMakeVisible (c); headerItems.push_back ({ c, width }); }
    void refreshTheme();
    void setMasterDimmed (bool dimmed);
    void setChainIndex (int idx) { chainIndex = idx; }
    bool isModuleActive() const { return ! hasPower || power.getToggleState(); }
    juce::Colour accent() const { return (ctx.theme.*accentFn)(); }

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void updateEnabled();
    struct Item { juce::Component* comp; int width; };
    std::vector<Item> headerItems; // choices, toggles and buttons, in the order they were added

    UiContext& ctx;
    juce::AudioProcessorValueTreeState& state;
    juce::String title;
    AccentFn accentFn;
    juce::ToggleButton power;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> powerAtt;

    std::unique_ptr<Knob> hero;
    juce::OwnedArray<Knob> knobs;
    juce::OwnedArray<juce::ComboBox> choices;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::ComboBoxAttachment> choiceAtts;
    juce::OwnedArray<juce::ToggleButton> toggles;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::ButtonAttachment> toggleAtts;
    juce::OwnedArray<juce::TextButton> buttons;
    juce::OwnedArray<juce::Component> extras;

    juce::Component* visual = nullptr;
    Layout layout = Layout::Strip;
    int rackRows = 1;
    int chainIndex = 0;
    bool hasPower = false;
    bool masterDimmed = false;
};

//==============================================================================
// Feeds the particle visualizer from the plugin's processed output and LFOs.
struct ProcFeed : VizFeed
{
    explicit ProcFeed (RipsawAudioProcessor& p) : proc (p) {}
    const float* ring() const override { return proc.vizBuffer.data(); }
    int ringSize() const override { return RipsawAudioProcessor::vizSize; }
    int writePos() const override { return proc.vizWrite.load (std::memory_order_relaxed); }
    double sampleRate() const override { return proc.uiSampleRate.load(); }
    float lfo1() const override { return proc.uiLfoValue.load(); }
    float lfo2() const override { return proc.uiLfo2Value.load(); }
    float rise() const override { return proc.uiRise.load(); }
    float gate() const override { return proc.uiGateLevel.load(); }
    RipsawAudioProcessor& proc;
};

// Separate, resizable window for the visualizer (put it on a second screen, or full screen).
class VizWindow : public juce::DocumentWindow
{
public:
    VizWindow (juce::Component* content, std::function<void()> onClose)
        : DocumentWindow ("Ripsaw Visuals", juce::Colours::black, DocumentWindow::allButtons), closeFn (std::move (onClose))
    {
        setUsingNativeTitleBar (true);
        setContentOwned (content, true);
        setResizable (true, true);
        setResizeLimits (320, 200, 10000, 10000);
        centreWithSize (getWidth(), getHeight());
        setVisible (true);
    }
    void closeButtonPressed() override { if (closeFn) closeFn(); }

private:
    std::function<void()> closeFn;
};

//==============================================================================
class RipsawAudioProcessorEditor : public juce::AudioProcessorEditor, public juce::DragAndDropContainer, private juce::Timer
{
public:
    explicit RipsawAudioProcessorEditor (RipsawAudioProcessor&);
    ~RipsawAudioProcessorEditor() override;
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;

    void addModRoute (int source, int dest);     // from dropping a modulator onto a knob
    void showKnobMenu (Knob&);                    // right-click on a modulatable knob
    bool interceptLearnKnob (Knob&);
    juce::Rectangle<int> getCanvasBoundsFor (juce::Component& c, juce::Rectangle<int> localRect) const { return canvas.getLocalArea (&c, localRect); }
    bool keyPressed (const juce::KeyPress&) override;

private:
    void timerCallback() override;
    void setParamValue (const juce::String& id, float value);
    void flash (const juce::String& text, int kind = 1);
    void setTheme (int index, bool persist);
    void applyThemeAndOverrides (bool persist);
    void setCompactDensity (bool compact, bool persist);
    void setUiScalePreset (float scale);
    void rebuildBackground();
    void layoutCanvas();
    void stepPreset (int delta);
    void updateTip();
    void rebuildPresetMenu();
    void syncPresetBox();
    void markAB();
    void refreshMacroLabels();
    void updateLockButtonText();
    void updateUndoButtons();
    void setPerformMode (bool on);
    void openPresetBrowser();
    void closePresetBrowser();
    void openCommandPalette();
    void closeCommandPalette();
    void openThemeStudio();
    void closeThemeStudio();
    void syncUiAfterStateChange();
    void collectModKnobs (juce::Component&);
    void pushLiquidTheme();
    void setVizMode (int);
    void refreshVizControls();
    void openPopout();
    void setPage (int);
    std::vector<ModulePanel*> pagePanels (int);
    std::vector<ModulePanel*> panels();

    RipsawAudioProcessor& proc;
    UiContext ctx;
    RipLookAndFeel lnf { ctx };
    std::unique_ptr<juce::PropertiesFile> settings;

    juce::Component canvas; // fixed-size design surface, scaled to the window
    juce::OwnedArray<Visual> visuals;

    // centrepiece: unified single-GL-context 9-world 4K visualizer + Perform Stage + Preset Browser Overlay
    ProcFeed feed { proc };
    std::unique_ptr<VizHost> vizHost;
    VizHost* popViz = nullptr;         // owned by the pop-out window
    Visual* fallbackScope = nullptr;   // CPU version, shown only if the GPU visualizer cannot start
    std::unique_ptr<PerformView> performView;
    std::unique_ptr<PresetBrowserOverlay> browserOverlay;
    std::unique_ptr<CommandPaletteOverlay> cmdPalette;
    std::unique_ptr<ThemeStudioOverlay> themeStudio;
    juce::Rectangle<int> vizBounds, vizBar;
    bool vizFailed = false, performMode = false;
    int vizMode = 0;
    juce::TextButton stageVizBtn { "VISUAL" }, stagePerfBtn { "PERFORM" };
    juce::ComboBox vizModeBox, vizSubBox, vizPalette, vizAutoBox;
    juce::TextButton vizNext { "NEXT" }, vizPop { "POP OUT" };
    std::unique_ptr<VizWindow> popout;

    ModulePanel lfo, drop, mod2, master, riser;                                // beside the visualizer
    ModulePanel dist, disperse, comb, formant, filter, phaser, ott, gate;      // page 1: bass fx strips
    ModulePanel pitch, freaky, smear, suppress, tape, chorus, space, specPanel; // page 2: spectral + pitch
    ModulePanel gun, gunT, gunB, gunN, gunH;                                   // page 3: gunsmith layers
    ModulePanel drumCtl, drumK, drumS, drumH, drumX, drumT, drumB;                                  // page 4: drums
    ModulePanel seqPanel, envPanel, rndPanel, matrixPanel;                     // page 5: modulation
    ModulePanel rkCrush, rkRing, rkShift, rkTrans, rkGlitch, rkStop;           // page 6: FX rack
    ModulePanel lpPanel, scPanel, apPanel, lfo3Panel, drkPanel;                // page 7: loop (+ LFO 3 / Drunk on page 5)
    ModulePanel dsCtl, dsTimePanel, dsTonePanel, dsNoisePanel, dsRollPanel, dsFxPanel, dsImpPanel; // page 8: drop & riser studio
    ModulePanel synVoicePanel, synOscAPanel, synOscBPanel, synSubNzPanel, synFiltPanel, synEnvPanel; // page 9: bass synth
    ModulePanel cbCtl, cbHarmPanel, cbSpecPanel, cbModalPanel, cbVoicePanel, cbPrismPanel, cbShaperPanel; // page 10: colour bass
    ModulePanel drawPanel, keyPanel, charPanel;                                          // page 11: draw (8 drawn envelopes + key curve)
    juce::Component* drawPage = nullptr;
    juce::OwnedArray<Knob> macros;                                             // macro row under the header
    Visual* macroMeters = nullptr;
    juce::Rectangle<int> macroBounds;
    juce::TextButton undoBtn { "UNDO" }, redoBtn { "REDO" }, histBtn { "HIST" }, locksBtn { "LOCK" };
    juce::ComboBox themeBox, styleBox;
    juce::TextButton cmdBtn { "CMD" }, tuneThemeBtn { "TUNE" };
    juce::TextButton presetBtn { "Init" }, favBtn { juce::String::fromUTF8 ("\xe2\x98\x86") };
    juce::TextButton prevPreset { "<" }, nextPreset { ">" };
    juce::TextButton forgeBtn { "FORGE" }, mutateBtn { "MUTATE" };
    juce::TextButton pageA { "BASS FX" }, pageB { "SPECTRAL" }, pageC { "GUNSMITH" }, pageD { "DRUMS" }, pageE { "MOD" }, pageF { "RACK" }, pageG { "LOOP" }, pageH { "DROP STUDIO" }, pageS { "SYNTH" }, pageCol { "COLOUR" }, pageDraw { "DRAW" };
    juce::TextButton savePreset { "SAVE" }, abA { "A" }, abB { "B" }, scaleBtn { "100%" };
    juce::Array<juce::File> userPresets;
    std::vector<int> presetOrder;              // factory presets in menu order
    std::vector<Knob*> modKnobs;               // knobs that can show a modulation ring
    std::unique_ptr<juce::FileChooser> chooser;
    int page = 0;
    int activeThemeIndex = 0;
    int flashKind = 0;
    std::array<bool, 11> pageActive {};
    juce::String tipText, flashText;
    double flashUntil = 0.0;
    float uiScale = 1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RipsawAudioProcessorEditor)
};
