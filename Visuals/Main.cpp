// Ripsaw Visuals: 9 4K GPU audio-reactive worlds (Goo, Particles, Ink Bloom, Mycelium,
// Abyssal Biolume, Aetherium, Singularity, Hyper-Fractal & Morphogenesis) on one persistent
// OpenGL 3.2 context. Listens to any audio input (interface, mic, or loopback / Stereo Mix).
#include <juce_audio_utils/juce_audio_utils.h>
#include "../Source/VizHost.h"

namespace
{
//==============================================================================
class InputFeed : public VizFeed, public juce::AudioIODeviceCallback
{
public:
    InputFeed() : buffer ((size_t) size, 0.0f) {}

    const float* ring() const override { return buffer.data(); }
    int ringSize() const override { return size; }
    int writePos() const override { return write.load (std::memory_order_relaxed); }
    double sampleRate() const override { return rate.load(); }

    void audioDeviceIOCallbackWithContext (const float* const* in, int numIn, float* const* out, int numOut,
                                           int numSamples, const juce::AudioIODeviceCallbackContext&) override
    {
        int w = write.load (std::memory_order_relaxed);
        for (int i = 0; i < numSamples; ++i)
        {
            float v = 0.0f;
            int used = 0;
            for (int c = 0; c < numIn; ++c)
                if (in[c] != nullptr) { v += in[c][i]; ++used; }
            buffer[(size_t) w] = used > 0 ? v / (float) used : 0.0f;
            w = (w + 1) & (size - 1);
        }
        write.store (w, std::memory_order_relaxed);
        for (int c = 0; c < numOut; ++c)
            if (out[c] != nullptr) juce::FloatVectorOperations::clear (out[c], numSamples);
    }

    void audioDeviceAboutToStart (juce::AudioIODevice* d) override { if (d != nullptr) rate.store (d->getCurrentSampleRate()); }
    void audioDeviceStopped() override {}

private:
    static constexpr int size = 1 << 16;
    std::vector<float> buffer;
    std::atomic<int> write { 0 };
    std::atomic<double> rate { 48000.0 };
};

//==============================================================================
class TopBar : public juce::LookAndFeel_V4
{
public:
    TopBar()
    {
        setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff15151c));
        setColour (juce::ComboBox::outlineColourId, juce::Colour (0x33ffffff));
        setColour (juce::ComboBox::textColourId, juce::Colours::white);
        setColour (juce::TextButton::buttonColourId, juce::Colour (0xff15151c));
        setColour (juce::TextButton::textColourOffId, juce::Colours::white);
        setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff15151c));
        setColour (juce::PopupMenu::textColourId, juce::Colours::white);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xff2c2c38));
        setColour (juce::ResizableWindow::backgroundColourId, juce::Colour (0xff0b0b10));
    }
};

//==============================================================================
class MainComponent : public juce::Component, private juce::Timer
{
public:
    explicit MainComponent (juce::PropertiesFile& s) : settings (s)
    {
        setLookAndFeel (&lnf);
        setWantsKeyboardFocus (true);

        std::unique_ptr<juce::XmlElement> saved (settings.getXmlValue ("audio"));
        devices.initialise (2, 0, saved.get(), true);
        devices.addAudioCallback (&feed);

        const std::array<juce::Colour, 4> black { juce::Colours::black, juce::Colours::black, juce::Colours::black, juce::Colours::black };
        viz = std::make_unique<VizHost> (feed, VizQuality::Standalone4K);
        viz->setTheme (themes::midnight(), black, 0.0f);
        viz->onDoubleClick = [this] { toggleFullScreen(); };
        viz->paletteLookup = [this] (int w)
        {
            return settings.getIntValue (VizRegistry::paletteSettingsKey (w), VizRegistry::defaultPalette (w));
        };
        viz->onStateChanged = [this] (int w, int sub)
        {
            currentWorld = juce::jlimit (0, kNumWorlds - 1, w);
            settings.setValue ("mode", currentWorld);
            settings.setValue (VizRegistry::subModeSettingsKey (currentWorld), sub);
            mode.setSelectedId (currentWorld + 1, juce::dontSendNotification);
            syncControls (sub);
        };
        addAndMakeVisible (*viz);
        viz->toBack();

        mode.addItemList (VizRegistry::worldNames(), 1);
        mode.onChange = [this]
        {
            const int m = mode.getSelectedId() - 1;
            if (m >= 0) setWorld (m);
        };

        subMode.onChange = [this]
        {
            const int sub = subMode.getSelectedId() - 1;
            if (sub < 0) return;
            settings.setValue (VizRegistry::subModeSettingsKey (currentWorld), sub);
            if (viz) viz->setSubMode (sub, false);
        };

        palette.addItemList (VizRegistry::paletteNames(), 1);
        palette.onChange = [this]
        {
            const int pl = palette.getSelectedId() - 1;
            if (pl < 0) return;
            settings.setValue (VizRegistry::paletteSettingsKey (currentWorld), pl);
            if (viz) viz->setPalette (pl);
        };

        autoBox.addItemList (VizRegistry::autoModeNames(), 1);
        const int savedAuto = juce::jlimit (0, 2, settings.getIntValue ("autoMode", 0));
        autoBox.setSelectedId (savedAuto + 1, juce::dontSendNotification);
        viz->setAutoMode ((VizAutoMode) savedAuto);
        autoBox.onChange = [this]
        {
            const int am = juce::jlimit (0, 2, autoBox.getSelectedId() - 1);
            settings.setValue ("autoMode", am);
            if (viz) viz->setAutoMode ((VizAutoMode) am);
        };

        audioBtn.onClick = [this] { showAudioSettings(); };
        nextBtn.onClick  = [this] { if (viz) viz->nextSubMode(); };
        fullBtn.onClick  = [this] { toggleFullScreen(); };

        for (auto* c : std::initializer_list<juce::Component*> { &mode, &subMode, &palette, &autoBox, &audioBtn, &nextBtn, &fullBtn, &hint })
            addAndMakeVisible (c);
        hint.setText ("1-9: Worlds   Drag: interact/orbit   Scroll: zoom   Click/Space: next   A: Auto   F11/Dbl-click: full screen   H: hide bar", juce::dontSendNotification);
        hint.setColour (juce::Label::textColourId, juce::Colour (0xff9a9aa8));

        setSize (1440, 840);
        const int startWorld = juce::jlimit (0, kNumWorlds - 1, settings.getIntValue ("mode", 0));
        setWorld (startWorld);
        startTimer (1000);
    }

    ~MainComponent() override
    {
        if (auto state = devices.createStateXml()) settings.setValue ("audio", state.get());
        settings.saveIfNeeded();
        viz.reset();
        devices.removeAudioCallback (&feed);
        setLookAndFeel (nullptr);
    }

    void paint (juce::Graphics& g) override { g.fillAll (juce::Colour (0xff0b0b10)); }

    void resized() override
    {
        auto r = getLocalBounds();
        if (barVisible)
        {
            auto bar = r.removeFromTop (44).reduced (10, 7);
            audioBtn.setBounds (bar.removeFromLeft (116)); bar.removeFromLeft (8);
            mode.setBounds     (bar.removeFromLeft (148)); bar.removeFromLeft (8);
            subMode.setBounds  (bar.removeFromLeft (156)); bar.removeFromLeft (8);
            palette.setBounds  (bar.removeFromLeft (138)); bar.removeFromLeft (8);
            autoBox.setBounds  (bar.removeFromLeft (132)); bar.removeFromLeft (8);
            nextBtn.setBounds  (bar.removeFromLeft (96));  bar.removeFromLeft (8);
            fullBtn.setBounds  (bar.removeFromRight (108)); bar.removeFromRight (12);
            hint.setBounds (bar);
        }
        for (auto* c : std::initializer_list<juce::Component*> { &mode, &subMode, &palette, &autoBox, &audioBtn, &nextBtn, &fullBtn, &hint })
            c->setVisible (barVisible);
        if (viz) viz->setBounds (r);
    }

    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k == juce::KeyPress::F11Key || (k == juce::KeyPress::escapeKey && isFullScreen())) { toggleFullScreen(); return true; }
        const auto ch = k.getTextCharacter();
        if (ch == 'h' || ch == 'H') { barVisible = ! barVisible; resized(); return true; }
        if (ch == 'a' || ch == 'A')
        {
            const int nextAuto = (autoBox.getSelectedId()) % 3; // 1..3 -> 0..2 cycling
            autoBox.setSelectedId (nextAuto + 1);
            return true;
        }
        if (k == juce::KeyPress::spaceKey || k == juce::KeyPress::rightKey)
        {
            if (viz) viz->nextSubMode();
            return true;
        }
        if (ch >= '1' && ch <= '9')
        {
            setWorld (ch - '1');
            return true;
        }
        return false;
    }

private:
    void setWorld (int w)
    {
        currentWorld = juce::jlimit (0, kNumWorlds - 1, w);
        settings.setValue ("mode", currentWorld);
        mode.setSelectedId (currentWorld + 1, juce::dontSendNotification);

        const int savedSub = settings.getIntValue (VizRegistry::subModeSettingsKey (currentWorld), 0);
        const int savedPal = (viz && viz->getPalette() == 0)
                           ? 0
                           : settings.getIntValue (VizRegistry::paletteSettingsKey (currentWorld), VizRegistry::defaultPalette (currentWorld));
        if (viz)
        {
            viz->setWorld (currentWorld, false);
            viz->setSubMode (savedSub, true);
            viz->setPalette (savedPal);
        }
        syncControls (savedSub);
    }

    void syncControls (int activeSub)
    {
        subMode.clear (juce::dontSendNotification);
        subMode.addItemList (VizRegistry::subModeNames (currentWorld), 1);
        subMode.setSelectedId (juce::jlimit (0, juce::jmax (0, subMode.getNumItems() - 1), activeSub) + 1, juce::dontSendNotification);

        const int pl = (viz && viz->getPalette() == 0)
                     ? 0
                     : settings.getIntValue (VizRegistry::paletteSettingsKey (currentWorld), VizRegistry::defaultPalette (currentWorld));
        palette.setSelectedId (juce::jlimit (0, VizRegistry::paletteNames().size() - 1, pl) + 1, juce::dontSendNotification);
        nextBtn.setButtonText (VizRegistry::nextButtonLabel (currentWorld));
    }

    void timerCallback() override { if (! hasKeyboardFocus (true)) grabKeyboardFocus(); }

    bool isFullScreen() const
    {
        auto* w = dynamic_cast<juce::ResizableWindow*> (getTopLevelComponent());
        return w != nullptr && w->isFullScreen();
    }

    void toggleFullScreen()
    {
        if (auto* w = dynamic_cast<juce::ResizableWindow*> (getTopLevelComponent()))
        {
            const bool full = ! w->isFullScreen();
            w->setFullScreen (full);
            barVisible = ! full;
            resized();
        }
    }

    void showAudioSettings()
    {
        auto* selector = new juce::AudioDeviceSelectorComponent (devices, 1, 2, 0, 0, false, false, true, false);
        selector->setSize (520, 400);
        juce::DialogWindow::LaunchOptions o;
        o.content.setOwned (selector);
        o.dialogTitle = "Audio input for Ripsaw Visuals";
        o.dialogBackgroundColour = juce::Colour (0xff15151c);
        o.useNativeTitleBar = true;
        o.resizable = false;
        o.launchAsync();
    }

    juce::PropertiesFile& settings;
    TopBar lnf;
    juce::AudioDeviceManager devices;
    InputFeed feed;
    std::unique_ptr<VizHost> viz;
    int currentWorld = 0;
    juce::ComboBox mode, subMode, palette, autoBox;
    juce::TextButton audioBtn { "AUDIO INPUT" }, nextBtn { "NEXT" }, fullBtn { "FULL SCREEN" };
    juce::Label hint;
    bool barVisible = true;
};

//==============================================================================
class VisualsApp : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return "Ripsaw Visuals"; }
    const juce::String getApplicationVersion() override { return "1.0.0"; }
    bool moreThanOneInstanceAllowed() override { return true; }

    void initialise (const juce::String&) override
    {
        juce::PropertiesFile::Options o;
        o.applicationName = "RipsawVisuals";
        o.folderName = "Ripsaw";
        o.filenameSuffix = ".settings";
        o.osxLibrarySubFolder = "Application Support";
        settings = std::make_unique<juce::PropertiesFile> (o);
        window = std::make_unique<Window> (*settings);
    }

    void shutdown() override { window.reset(); settings.reset(); }
    void systemRequestedQuit() override { quit(); }

private:
    struct Window : public juce::DocumentWindow
    {
        explicit Window (juce::PropertiesFile& s)
            : DocumentWindow ("Ripsaw Visuals", juce::Colours::black, DocumentWindow::allButtons)
        {
            setUsingNativeTitleBar (true);
            setContentOwned (new MainComponent (s), true);
            setResizable (true, true);
            setResizeLimits (480, 300, 10000, 10000);
            centreWithSize (getWidth(), getHeight());
            setVisible (true);
        }
        void closeButtonPressed() override { juce::JUCEApplication::getInstance()->systemRequestedQuit(); }
    };

    std::unique_ptr<juce::PropertiesFile> settings;
    std::unique_ptr<Window> window;
};
} // namespace

START_JUCE_APPLICATION (VisualsApp)
