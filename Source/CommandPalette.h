#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "Theme.h"
#include <functional>
#include <vector>

struct CommandEntry
{
    juce::String category;
    juce::String title;
    juce::String subtitle;
    juce::String shortcut;
    std::function<void()> run;
};

// Ctrl+K Quick-Jump Command Palette overlay
class CommandPaletteOverlay : public juce::Component,
                              private juce::TextEditor::Listener,
                              private juce::KeyListener
{
public:
    explicit CommandPaletteOverlay (const Theme& activeTheme) : theme (activeTheme)
    {
        setWantsKeyboardFocus (true);

        searchBox.setMultiLine (false);
        searchBox.setReturnKeyStartsNewLine (false);
        searchBox.setTextToShowWhenEmpty ("Search pages, presets, actions, themes, visualizers...",
                                          theme.muted.withAlpha (0.65f));
        searchBox.addListener (this);
        searchBox.addKeyListener (this);
        addAndMakeVisible (searchBox);
    }

    std::function<void()> onClose;

    void setTheme (const Theme& t)
    {
        theme = t;
        searchBox.setColour (juce::TextEditor::backgroundColourId, t.input);
        searchBox.setColour (juce::TextEditor::textColourId, t.ink);
        searchBox.setColour (juce::TextEditor::outlineColourId, t.line);
        searchBox.setColour (juce::TextEditor::focusedOutlineColourId, t.filter());
        searchBox.setFont (t.font (15.0f));
        repaint();
    }

    void setEntries (std::vector<CommandEntry> list)
    {
        allEntries = std::move (list);
        refilter();
    }

    void open()
    {
        searchBox.setText ("", juce::dontSendNotification);
        selectedIdx = 0;
        scrollRow = 0;
        refilter();
        setVisible (true);
        toFront (true);
        searchBox.grabKeyboardFocus();
    }

    juce::Rectangle<int> cardBounds() const
    {
        const int cw = juce::jmin (660, getWidth() - 60);
        const int ch = juce::jmin (480, getHeight() - 80);
        return juce::Rectangle<int> (cw, ch).withCentre (getLocalBounds().getCentre());
    }

    juce::Rectangle<int> listBounds() const
    {
        auto card = cardBounds().reduced (14, 14);
        card.removeFromTop (64); // title + search box
        card.removeFromBottom (22); // footer hints
        return card;
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colours::black.withAlpha (0.58f));

        const auto& t = theme;
        const auto card = cardBounds().toFloat();
        const float rad = juce::jmin (t.radius, 12.0f);

        juce::Path p;
        p.addRoundedRectangle (card, rad);
        juce::DropShadow (juce::Colours::black.withAlpha (0.65f), 32, { 0, 14 }).drawForPath (g, p);

        g.setColour (t.card.withAlpha (0.98f));
        g.fillRoundedRectangle (card, rad);
        g.setColour (t.line.interpolatedWith (t.filter(), 0.35f));
        g.drawRoundedRectangle (card.reduced (0.5f), rad, 1.1f);

        g.setColour (t.muted);
        g.setFont (t.monoFont (10.5f, true));
        g.drawText ("COMMAND PALETTE  (" + juce::String (filtered.size()) + " ITEMS)",
                    (int) card.getX() + 16, (int) card.getY() + 10, 320, 18, juce::Justification::centredLeft);
        g.drawText ("CTRL+K", (int) card.getRight() - 90, (int) card.getY() + 10, 74, 18, juce::Justification::centredRight);

        const auto lb = listBounds();
        if (filtered.empty())
        {
            g.setColour (t.muted);
            g.setFont (t.font (14.0f));
            g.drawText ("No matching commands or presets.", lb, juce::Justification::centred);
        }
        else
        {
            juce::Graphics::ScopedSaveState ss (g);
            g.reduceClipRegion (lb);

            const int rowH = kRowH;
            const int vis = visibleRows();
            for (int r = 0; r <= vis; ++r)
            {
                const int idx = scrollRow + r;
                if (idx >= (int) filtered.size()) break;
                const auto& entry = *filtered[(size_t) idx];
                const auto rowR = juce::Rectangle<int> (lb.getX(), lb.getY() + r * rowH, lb.getWidth(), rowH - 2).toFloat();
                const bool sel = (idx == selectedIdx);

                if (sel)
                {
                    g.setColour (t.filter().withAlpha (0.16f));
                    g.fillRoundedRectangle (rowR, 6.0f);
                    g.setColour (t.filter().withAlpha (0.75f));
                    g.drawRoundedRectangle (rowR.reduced (0.5f), 6.0f, 1.0f);
                }

                // Category badge
                juce::Colour catCol = t.info;
                if      (entry.category == "PAGE")   catCol = t.filter();
                else if (entry.category == "PRESET") catCol = t.pump;
                else if (entry.category == "ACTION") catCol = t.dump;
                else if (entry.category == "THEME")  catCol = t.rug;
                else if (entry.category == "VIZ")    catCol = t.formant();

                const auto badge = juce::Rectangle<float> (rowR.getX() + 8.0f, rowR.getCentreY() - 9.0f, 58.0f, 18.0f);
                g.setColour (catCol.withAlpha (0.18f));
                g.fillRoundedRectangle (badge, 4.0f);
                g.setColour (catCol);
                g.setFont (t.monoFont (9.5f, true));
                g.drawText (entry.category, badge, juce::Justification::centred);

                float rightLimit = rowR.getRight() - 10.0f;
                if (entry.shortcut.isNotEmpty())
                {
                    const float sw = (float) entry.shortcut.length() * 6.8f + 14.0f;
                    const auto scR = juce::Rectangle<float> (rightLimit - sw, rowR.getCentreY() - 9.0f, sw, 18.0f);
                    g.setColour (t.surface2);
                    g.fillRoundedRectangle (scR, 4.0f);
                    g.setColour (t.muted);
                    g.setFont (t.monoFont (10.0f, true));
                    g.drawText (entry.shortcut, scR, juce::Justification::centred);
                    rightLimit = scR.getX() - 8.0f;
                }

                const int titleX = (int) badge.getRight() + 10;
                const int availW = juce::jmax (60, (int) rightLimit - titleX);
                g.setColour (t.ink);
                g.setFont (t.font (13.5f, sel));
                if (entry.subtitle.isNotEmpty())
                {
                    g.drawText (entry.title, titleX, (int) rowR.getY() + 2, availW, 18, juce::Justification::centredLeft, true);
                    g.setColour (t.muted);
                    g.setFont (t.font (11.0f));
                    g.drawText (entry.subtitle, titleX, (int) rowR.getY() + 19, availW, 14, juce::Justification::centredLeft, true);
                }
                else
                {
                    g.drawText (entry.title, titleX, (int) rowR.getY(), availW, (int) rowR.getHeight(), juce::Justification::centredLeft, true);
                }
            }
        }

        g.setColour (t.faint);
        g.setFont (t.monoFont (10.0f));
        g.drawText ("Up/Down: Navigate   |   Enter: Run   |   Esc: Close",
                    (int) card.getX() + 16, (int) card.getBottom() - 22, (int) card.getWidth() - 32, 16,
                    juce::Justification::centredLeft);
    }

    void resized() override
    {
        auto card = cardBounds().reduced (14, 14);
        card.removeFromTop (22);
        searchBox.setBounds (card.removeFromTop (34));
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (! cardBounds().contains (e.position.toInt()))
        {
            if (onClose) onClose();
            return;
        }
        const int idx = rowAtY ((int) e.position.y);
        if (idx >= 0) executeIdx (idx);
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const int idx = rowAtY ((int) e.position.y);
        if (idx >= 0 && idx != selectedIdx)
        {
            selectedIdx = idx;
            repaint();
        }
    }

    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel) override
    {
        const int maxScroll = juce::jmax (0, (int) filtered.size() - visibleRows());
        scrollRow = juce::jlimit (0, maxScroll, scrollRow - juce::roundToInt (wheel.deltaY * 4.0f));
        repaint();
    }

private:
    static constexpr int kRowH = 38;

    int visibleRows() const { return juce::jmax (1, listBounds().getHeight() / kRowH); }

    int rowAtY (int y) const
    {
        const auto lb = listBounds();
        if (! lb.contains (lb.getCentreX(), y)) return -1;
        const int idx = scrollRow + (y - lb.getY()) / kRowH;
        return (idx >= 0 && idx < (int) filtered.size()) ? idx : -1;
    }

    void ensureVisible()
    {
        const int vis = visibleRows();
        if (selectedIdx < scrollRow) scrollRow = selectedIdx;
        else if (selectedIdx >= scrollRow + vis) scrollRow = selectedIdx - vis + 1;
    }

    void executeIdx (int idx)
    {
        if (idx < 0 || idx >= (int) filtered.size()) return;
        auto fn = filtered[(size_t) idx]->run;
        if (onClose) onClose();
        if (fn) fn();
    }

    void refilter()
    {
        filtered.clear();
        const juce::String q = searchBox.getText().trim().toLowerCase();
        juce::StringArray tokens;
        tokens.addTokens (q, " ", "");
        tokens.removeEmptyStrings();

        struct Scored { int score; const CommandEntry* entry; };
        std::vector<Scored> matches;
        matches.reserve (allEntries.size());

        for (const auto& e : allEntries)
        {
            if (tokens.isEmpty())
            {
                matches.push_back ({ 0, &e });
                continue;
            }
            const juce::String hay = (e.category + " " + e.title + " " + e.subtitle).toLowerCase();
            bool ok = true;
            int score = 0;
            for (const auto& tok : tokens)
            {
                const int pos = hay.indexOf (tok);
                if (pos < 0) { ok = false; break; }
                score += pos;
                if (e.title.toLowerCase().startsWith (tok)) score -= 20;
            }
            if (ok) matches.push_back ({ score, &e });
        }

        if (! tokens.isEmpty())
            std::stable_sort (matches.begin(), matches.end(), [] (const Scored& a, const Scored& b) { return a.score < b.score; });

        const int cap = juce::jmin (80, (int) matches.size());
        for (int i = 0; i < cap; ++i)
            filtered.push_back (matches[(size_t) i].entry);

        selectedIdx = juce::jlimit (0, juce::jmax (0, (int) filtered.size() - 1), 0);
        scrollRow = 0;
        repaint();
    }

    void textEditorTextChanged (juce::TextEditor&) override { refilter(); }
    void textEditorReturnKeyPressed (juce::TextEditor&) override { executeIdx (selectedIdx); }
    void textEditorEscapeKeyPressed (juce::TextEditor&) override { if (onClose) onClose(); }

    bool keyPressed (const juce::KeyPress& key, juce::Component*) override
    {
        if (key == juce::KeyPress::escapeKey)
        {
            if (onClose) onClose();
            return true;
        }
        if (key == juce::KeyPress::upKey && ! filtered.empty())
        {
            selectedIdx = (selectedIdx - 1 + (int) filtered.size()) % (int) filtered.size();
            ensureVisible();
            repaint();
            return true;
        }
        if (key == juce::KeyPress::downKey && ! filtered.empty())
        {
            selectedIdx = (selectedIdx + 1) % (int) filtered.size();
            ensureVisible();
            repaint();
            return true;
        }
        if (key == juce::KeyPress::returnKey)
        {
            executeIdx (selectedIdx);
            return true;
        }
        return false;
    }

    Theme theme;
    juce::TextEditor searchBox;
    std::vector<CommandEntry> allEntries;
    std::vector<const CommandEntry*> filtered;
    int selectedIdx = 0;
    int scrollRow = 0;
};
