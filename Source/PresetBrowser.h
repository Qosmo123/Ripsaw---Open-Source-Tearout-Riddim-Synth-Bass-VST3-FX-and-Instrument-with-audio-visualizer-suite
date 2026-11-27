#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include "Theme.h"
#include <vector>

//==============================================================================
// Full-Canvas Preset Browser, Sound-Design Search & Metadata Inspector Overlay
//==============================================================================
class PresetBrowserOverlay : public juce::Component, public juce::ListBoxModel
{
public:
    enum Scope { ScopeAll = 0, ScopeSynth, ScopeFx, ScopeFavs, ScopeUser, ScopeRecent };

    PresetBrowserOverlay (UiContext& c, RipsawAudioProcessor& p)
        : ctx (c), proc (p)
    {
       #if JucePlugin_IsSynth
        scope = ScopeSynth;
       #else
        scope = ScopeAll;
       #endif

        setInterceptsMouseClicks (true, true);

        searchBox.setTextToShowWhenEmpty ("Search 233+ presets, tags, engines...", ctx.theme.faint);
        searchBox.onTextChange = [this] { searchQuery = searchBox.getText().trim(); applyFilters(); };
        searchBox.onEscapeKey = [this] { if (onClose) onClose(); };
        addAndMakeVisible (searchBox);

        clearSearchBtn.onClick = [this] { searchBox.clear(); };
        addAndMakeVisible (clearSearchBtn);

        static const char* scopeLabels[] { "ALL", "SYNTH", "FX", "FAVS", "USER", "RECENT" };
        for (int i = 0; i < 6; ++i)
        {
            auto* b = scopeBtns.add (new juce::TextButton (scopeLabels[i]));
            b->onClick = [this, i] { scope = i; updateScopeButtons(); applyFilters(); };
            addAndMakeVisible (b);
        }

        randBtn.onClick = [this] { loadRandomFiltered(); };
        saveAsBtn.onClick = [this] { if (onSaveAs) onSaveAs(); };
        closeBtn.onClick = [this] { if (onClose) onClose(); };
        closeBtn.getProperties().set ("role", "cta");
        addAndMakeVisible (randBtn);
        addAndMakeVisible (saveAsBtn);
        addAndMakeVisible (closeBtn);

        catViewport.setViewedComponent (&catContent, false);
        catViewport.setScrollBarsShown (true, false);
        addAndMakeVisible (catViewport);

        tagViewport.setViewedComponent (&tagContent, false);
        tagViewport.setScrollBarsShown (true, false);
        addAndMakeVisible (tagViewport);

        resetFiltersBtn.onClick = [this]
        {
            scope = ScopeAll;
            activeCategory = "ALL";
            selectedTags.clear();
            searchBox.clear();
            updateScopeButtons();
            applyFilters();
        };
        addAndMakeVisible (resetFiltersBtn);

        presetList.setModel (this);
        presetList.setRowHeight (34);
        presetList.setOutlineThickness (0);
        addAndMakeVisible (presetList);

        // Inspector controls
        favToggleBtn.onClick = [this]
        {
            if (auto* e = selectedEntry())
            {
                const bool f = proc.browserStore.toggleFavorite (e->key);
                favToggleBtn.setButtonText (f ? juce::String::fromUTF8 ("\xe2\x98\x85 FAVORITE") : juce::String::fromUTF8 ("\xe2\x98\x86 FAVORITE"));
                favToggleBtn.getProperties().set ("role", f ? "live" : "");
                presetList.repaint();
                if (onFlash) onFlash ((f ? "Starred " : "Unstarred ") + e->name, 1);
            }
        };
        addAndMakeVisible (favToggleBtn);

        static const char* mLabels[] { "-> MORPH A", "-> MORPH B", "-> MORPH C", "-> MORPH D" };
        for (int s = 0; s < 4; ++s)
        {
            auto* b = morphCornerBtns.add (new juce::TextButton (mLabels[s]));
            b->onClick = [this, s]
            {
                if (auto* e = selectedEntry())
                {
                    if (e->isUser) proc.loadUserPresetToMorphSlot (1, s, e->userFile);
                    else           proc.loadFactoryPresetToMorphSlot (1, s, e->factoryIndex);
                    if (s < 2)
                    {
                        if (e->isUser) proc.loadUserPresetToMorphSlot (0, s, e->userFile);
                        else           proc.loadFactoryPresetToMorphSlot (0, s, e->factoryIndex);
                    }
                    if (onMorphSlotLoaded) onMorphSlotLoaded (1, s, e->name);
                    if (onFlash) onFlash ("Loaded '" + e->name + "' to Morph Corner " + juce::String::charToString ('A' + s), 1);
                }
            };
            addAndMakeVisible (b);
        }

        loadABtn.onClick = [this] { loadEntryIntoCompareSlot (0); };
        loadBBtn.onClick = [this] { loadEntryIntoCompareSlot (1); };
        addAndMakeVisible (loadABtn);
        addAndMakeVisible (loadBBtn);

        for (auto* ed : { &userNameEd, &catEd, &tagsEd, &authorEd, &notesEd })
            addAndMakeVisible (ed);
        notesEd.setMultiLine (true);
        notesEd.setReturnKeyStartsNewLine (true);

        saveMetaBtn.onClick = [this] { saveInspectorMeta(); };
        dupBtn.onClick = [this] { duplicateSelectedUserPreset(); };
        renameBtn.onClick = [this] { renameSelectedUserPreset(); };
        deleteBtn.onClick = [this] { handleDeleteClick(); };
        deleteBtn.getProperties().set ("role", "armed");
        addAndMakeVisible (saveMetaBtn);
        addAndMakeVisible (dupBtn);
        addAndMakeVisible (renameBtn);
        addAndMakeVisible (deleteBtn);

        updateScopeButtons();
        refreshTheme();
        refreshCatalog (false);
    }

    std::function<void()> onClose;
    std::function<void (const juce::String&)> onPresetLoaded;
    std::function<void (int kind, int slot, const juce::String&)> onMorphSlotLoaded;
    std::function<void()> onSaveAs;
    std::function<void (const juce::String& msg, int kind)> onFlash;

    void refreshTheme()
    {
        const auto& t = ctx.theme;
        auto styleEd = [&] (juce::TextEditor& ed)
        {
            ed.setColour (juce::TextEditor::backgroundColourId, t.input);
            ed.setColour (juce::TextEditor::textColourId, t.ink);
            ed.setColour (juce::TextEditor::outlineColourId, t.line);
            ed.setColour (juce::TextEditor::focusedOutlineColourId, t.pump);
            ed.setFont (t.font (13.0f));
        };
        styleEd (searchBox);
        styleEd (userNameEd);
        styleEd (catEd);
        styleEd (tagsEd);
        styleEd (authorEd);
        styleEd (notesEd);
        presetList.setColour (juce::ListBox::backgroundColourId, t.input.withAlpha (t.dark ? 0.52f : 0.72f));
        presetList.setColour (juce::ListBox::outlineColourId, t.line);
        rebuildLeftFilters();
        repaint();
    }

    void refreshCatalog (bool keepSelection = true)
    {
        const juce::String prevKey = (keepSelection && selectedEntry() != nullptr) ? selectedEntry()->key
                                                                                    : proc.getCurrentPresetKey();
        allEntries = proc.buildPresetCatalog();
        rebuildLeftFilters();
        applyFilters (prevKey);
    }

    std::vector<rip::PresetEntry> getFilteredEntries() const
    {
        std::vector<rip::PresetEntry> out;
        out.reserve (filteredIndices.size());
        for (int idx : filteredIndices)
            if (idx >= 0 && idx < (int) allEntries.size())
                out.push_back (allEntries[(size_t) idx]);
        return out;
    }

    void applyFilters (const juce::String& selectKey = {})
    {
        const juce::String targetKey = selectKey.isNotEmpty()
                                           ? selectKey
                                           : (selectedEntry() != nullptr ? selectedEntry()->key : proc.getCurrentPresetKey());
        filteredIndices.clear();
        const auto q = searchQuery.toLowerCase();

        for (int i = 0; i < (int) allEntries.size(); ++i)
        {
            const auto& e = allEntries[(size_t) i];
            if (scope == ScopeSynth && ! e.hasSynthEngine()) continue;
            if (scope == ScopeFx && (e.hasSynthEngine() || e.isUser)) continue;
            if (scope == ScopeFavs && ! proc.browserStore.isFavorite (e.key)) continue;
            if (scope == ScopeUser && ! e.isUser) continue;
            if (scope == ScopeRecent && proc.browserStore.recentRank (e.key) < 0) continue;

            if (activeCategory != "ALL" && e.category != activeCategory) continue;

            bool tagOk = true;
            for (const auto& t : selectedTags)
                if (! e.hasTag (t)) { tagOk = false; break; }
            if (! tagOk) continue;

            if (q.isNotEmpty())
            {
                bool match = e.name.toLowerCase().contains (q)
                             || e.category.toLowerCase().contains (q)
                             || e.author.toLowerCase().contains (q)
                             || e.notes.toLowerCase().contains (q);
                if (! match)
                    for (const auto& t : e.allTags())
                        if (t.toLowerCase().contains (q)) { match = true; break; }
                if (! match) continue;
            }
            filteredIndices.push_back (i);
        }

        if (scope == ScopeRecent)
        {
            std::sort (filteredIndices.begin(), filteredIndices.end(), [&] (int a, int b)
            {
                return proc.browserStore.recentRank (allEntries[(size_t) a].key)
                       < proc.browserStore.recentRank (allEntries[(size_t) b].key);
            });
        }

        presetList.updateContent();
        int rowToSelect = -1;
        for (int r = 0; r < (int) filteredIndices.size(); ++r)
            if (allEntries[(size_t) filteredIndices[(size_t) r]].key == targetKey) { rowToSelect = r; break; }
        if (rowToSelect < 0 && ! filteredIndices.empty()) rowToSelect = 0;
        if (rowToSelect >= 0) presetList.selectRow (rowToSelect);
        else                  selectedCatalogIdx = -1;

        updateInspector();
        repaint();
    }

    int stepInFiltered (int delta)
    {
        if (allEntries.empty()) refreshCatalog (false);
        const auto& pool = filteredIndices.empty() ? [&]() -> const std::vector<int>&
        {
            static std::vector<int> fallback;
            fallback.resize (allEntries.size());
            for (size_t i = 0; i < allEntries.size(); ++i) fallback[i] = (int) i;
            return fallback;
        }() : filteredIndices;
        if (pool.empty()) return -1;

        const juce::String curKey = proc.getCurrentPresetKey();
        int pos = 0;
        for (int i = 0; i < (int) pool.size(); ++i)
            if (allEntries[(size_t) pool[(size_t) i]].key == curKey) { pos = i; break; }

        const int nextPoolIdx = (pos + delta + (int) pool.size()) % (int) pool.size();
        const int catIdx = pool[(size_t) nextPoolIdx];
        loadEntry (catIdx, false);
        return catIdx;
    }

    void loadRandomFiltered()
    {
        if (filteredIndices.empty()) return;
        juce::Random r;
        const int row = r.nextInt ((int) filteredIndices.size());
        presetList.selectRow (row);
        loadEntry (filteredIndices[(size_t) row], false);
    }

    int getNumRows() override { return (int) filteredIndices.size(); }

    void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool rowIsSelected) override
    {
        if (row < 0 || row >= (int) filteredIndices.size()) return;
        const auto& e = allEntries[(size_t) filteredIndices[(size_t) row]];
        const auto& t = ctx.theme;
        const bool isCurrent = (e.key == proc.getCurrentPresetKey());
        const bool isFav = proc.browserStore.isFavorite (e.key);

        auto r = juce::Rectangle<float> (1.0f, 1.0f, (float) w - 2.0f, (float) h - 2.0f);
        if (rowIsSelected)
        {
            g.setColour (t.pump.withAlpha (t.dark ? 0.18f : 0.14f));
            g.fillRoundedRectangle (r, 5.0f);
            g.setColour (t.pump.withAlpha (0.80f));
            g.drawRoundedRectangle (r, 5.0f, 1.0f);
        }
        else if (isCurrent)
        {
            g.setColour (t.info.withAlpha (0.10f));
            g.fillRoundedRectangle (r, 5.0f);
        }
        else if ((row & 1) == 1)
        {
            g.setColour (t.surface.withMultipliedAlpha (0.45f));
            g.fillRoundedRectangle (r, 5.0f);
        }

        // Star icon
        g.setColour (isFav ? t.rug : t.faint.withAlpha (0.65f));
        g.setFont (t.font (14.5f, isFav));
        g.drawText (isFav ? juce::String::fromUTF8 ("\xe2\x98\x85") : juce::String::fromUTF8 ("\xe2\x98\x86"),
                    6, 0, 24, h, juce::Justification::centred);

        // Name
        g.setColour (rowIsSelected || isCurrent ? t.ink : t.label());
        g.setFont (t.font (13.5f, rowIsSelected || isCurrent));
        const int nameW = juce::jmax (180, w - 420);
        g.drawText (e.name, 34, 0, nameW, h, juce::Justification::centredLeft, true);

        // Category pill
        int px = 34 + nameW + 8;
        {
            const int cw = 114;
            auto cb = juce::Rectangle<float> ((float) px, 6.0f, (float) cw, (float) h - 12.0f);
            g.setColour (t.surface2);
            g.fillRoundedRectangle (cb, 4.0f);
            g.setColour (t.muted);
            g.setFont (t.font (10.5f, true));
            g.drawText (e.category, cb.reduced (4.0f, 0.0f), juce::Justification::centred, true);
            px += cw + 6;
        }

        // Up to 3 tag pills
        const auto tags = e.allTags();
        for (int ti = 0; ti < juce::jmin (3, tags.size()); ++ti)
        {
            if (px + 72 > w - 58) break;
            auto tb = juce::Rectangle<float> ((float) px, 7.0f, 68.0f, (float) h - 14.0f);
            const juce::Colour col = e.engineTags.contains (tags[ti]) ? t.info : t.holoPurple;
            g.setColour (col.withAlpha (0.14f));
            g.fillRoundedRectangle (tb, 4.0f);
            g.setColour (col.withAlpha (0.90f));
            g.setFont (t.font (9.8f, true));
            g.drawText (tags[ti], tb.reduced (3.0f, 0.0f), juce::Justification::centred, true);
            px += 72;
        }

        // Source pill (USER / FAC)
        {
            auto sb = juce::Rectangle<float> ((float) w - 48.0f, 7.0f, 40.0f, (float) h - 14.0f);
            const juce::Colour col = e.isUser ? t.pump : t.faint;
            g.setColour (col.withAlpha (0.16f));
            g.fillRoundedRectangle (sb, 4.0f);
            g.setColour (col);
            g.setFont (t.monoFont (9.5f, true));
            g.drawText (e.isUser ? "USER" : "FAC", sb, juce::Justification::centred);
        }
    }

    void listBoxItemClicked (int row, const juce::MouseEvent& e) override
    {
        if (row < 0 || row >= (int) filteredIndices.size()) return;
        const int catIdx = filteredIndices[(size_t) row];
        if (e.x < 32)
        {
            proc.browserStore.toggleFavorite (allEntries[(size_t) catIdx].key);
            updateInspector();
            presetList.repaint();
            return;
        }
        loadEntry (catIdx, false);
    }

    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override
    {
        if (row < 0 || row >= (int) filteredIndices.size()) return;
        loadEntry (filteredIndices[(size_t) row], true);
    }

    void selectedRowsChanged (int lastRowSelected) override
    {
        pendingDeleteConfirm = false;
        deleteBtn.setButtonText ("DELETE");
        if (lastRowSelected >= 0 && lastRowSelected < (int) filteredIndices.size())
            selectedCatalogIdx = filteredIndices[(size_t) lastRowSelected];
        else
            selectedCatalogIdx = -1;
        updateInspector();
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = ctx.theme;
        g.fillAll (t.bg.withAlpha (0.86f));

        const auto modal = modalBounds().toFloat();
        const float rad = juce::jmin (t.radius, 14.0f);
        g.setColour (t.card);
        g.fillRoundedRectangle (modal, rad);
        g.setColour (t.line.withMultipliedAlpha (1.25f));
        g.drawRoundedRectangle (modal.reduced (0.5f), rad, 1.2f);

        // Title & Column frames
        g.setColour (t.pump);
        g.setFont (t.font (16.0f, true, true));
        g.drawText ("PRESET BROWSER & SOUND-DESIGN LIBRARY", modalBounds().getX() + 20, modalBounds().getY() + 14, 420, 26, juce::Justification::centredLeft);

        g.setColour (t.muted);
        g.setFont (t.monoFont (11.5f, true));
        const auto counts = juce::String ((int) filteredIndices.size()) + " / " + juce::String ((int) allEntries.size()) + " PRESETS";
        g.drawText (counts, modalBounds().getX() + 450, modalBounds().getY() + 16, 220, 22, juce::Justification::centredLeft);

        // Left / Center / Right section headers
        g.setColour (t.faint);
        g.setFont (t.monoFont (10.5f, true));
        g.drawText ("CATEGORIES", leftCol.getX(), leftCol.getY() - 18, leftCol.getWidth(), 16, juce::Justification::centredLeft);
        g.drawText ("ENGINE & CHARACTER TAGS", tagViewport.getX(), tagViewport.getY() - 18, tagViewport.getWidth(), 16, juce::Justification::centredLeft);
        g.drawText ("PATCH INSPECTOR & MORPH ASSIGN", inspBounds.getX(), inspBounds.getY() - 18, inspBounds.getWidth(), 16, juce::Justification::centredLeft);

        // Inspector card fill
        g.setColour (t.surface);
        g.fillRoundedRectangle (inspBounds.toFloat(), 8.0f);
        g.setColour (t.line);
        g.drawRoundedRectangle (inspBounds.toFloat().reduced (0.5f), 8.0f, 1.0f);

        if (auto* e = selectedEntry())
        {
            auto a = inspBounds.reduced (14);
            g.setColour (t.ink);
            g.setFont (t.font (17.0f, true));
            g.drawText (e->name, a.removeFromTop (24), juce::Justification::centredLeft, true);

            g.setColour (e->isUser ? t.pump : t.info);
            g.setFont (t.monoFont (11.0f, true));
            g.drawText ((e->isUser ? "USER PRESET  |  " : "FACTORY PRESET  |  ") + e->category.toUpperCase(),
                        a.removeFromTop (18), juce::Justification::centredLeft, true);

            const int labelX = inspBounds.getX() + 14;
            const int labelW = 74;
            g.setColour (t.muted);
            g.setFont (t.monoFont (10.5f, true));
            g.drawText ("NAME",     labelX, userNameEd.getY(), labelW, 24, juce::Justification::centredLeft);
            g.drawText ("CATEGORY", labelX, catEd.getY(),      labelW, 24, juce::Justification::centredLeft);
            g.drawText ("TAGS",     labelX, tagsEd.getY(),     labelW, 24, juce::Justification::centredLeft);
            g.drawText ("AUTHOR",   labelX, authorEd.getY(),   labelW, 24, juce::Justification::centredLeft);
            g.drawText ("NOTES",    labelX, notesEd.getY(),    labelW, 22, juce::Justification::centredLeft);
        }
        else
        {
            g.setColour (t.muted);
            g.setFont (t.font (13.0f));
            g.drawText ("No presets match the current filter.", inspBounds, juce::Justification::centred);
        }
    }

    void resized() override
    {
        auto m = modalBounds().reduced (20, 16);
        auto topA = m.removeFromTop (28);
        closeBtn.setBounds (topA.removeFromRight (84));
        topA.removeFromRight (8);
        saveAsBtn.setBounds (topA.removeFromRight (92));
        topA.removeFromRight (8);
        randBtn.setBounds (topA.removeFromRight (76));

        m.removeFromTop (10);
        auto topB = m.removeFromTop (30);
        searchBox.setBounds (topB.removeFromLeft (420));
        clearSearchBtn.setBounds (topB.removeFromLeft (30).reduced (2, 1));
        topB.removeFromLeft (14);
        for (int i = 0; i < scopeBtns.size(); ++i)
        {
            scopeBtns[i]->setBounds (topB.removeFromLeft (72));
            topB.removeFromLeft (6);
        }
        resetFiltersBtn.setBounds (topB.removeFromRight (116));

        m.removeFromTop (24);
        leftCol = m.removeFromLeft (272);
        m.removeFromLeft (14);
        inspBounds = m.removeFromRight (430);
        m.removeFromRight (14);
        presetList.setBounds (m);

        // Left column split: categories (46%) + tags (54%)
        auto lc = leftCol;
        catViewport.setBounds (lc.removeFromTop (lc.getHeight() * 46 / 100));
        lc.removeFromTop (24);
        tagViewport.setBounds (lc);
        layoutLeftContents();

        // Inspector layout
        auto ir = inspBounds.reduced (14);
        ir.removeFromTop (52); // title + subtitle painted directly
        favToggleBtn.setBounds (ir.removeFromTop (28));
        ir.removeFromTop (10);

        // Morph corner buttons 2x2
        auto r1 = ir.removeFromTop (28);
        const int mw = (r1.getWidth() - 8) / 2;
        morphCornerBtns[0]->setBounds (r1.removeFromLeft (mw)); r1.removeFromLeft (8);
        morphCornerBtns[1]->setBounds (r1);
        ir.removeFromTop (6);
        auto r2 = ir.removeFromTop (28);
        morphCornerBtns[2]->setBounds (r2.removeFromLeft (mw)); r2.removeFromLeft (8);
        morphCornerBtns[3]->setBounds (r2);
        ir.removeFromTop (8);

        auto cmp = ir.removeFromTop (28);
        loadABtn.setBounds (cmp.removeFromLeft (mw)); cmp.removeFromLeft (8);
        loadBBtn.setBounds (cmp);
        ir.removeFromTop (16);

        const int lw = 76;
        auto field = [&] (juce::Component& c, int h)
        {
            auto row = ir.removeFromTop (h);
            row.removeFromLeft (lw);
            c.setBounds (row);
            ir.removeFromTop (8);
        };
        field (userNameEd, 26);
        field (catEd, 26);
        field (tagsEd, 26);
        field (authorEd, 26);
        field (notesEd, juce::jmax (70, ir.getHeight() - 78));

        auto act1 = ir.removeFromTop (28);
        const int bw = (act1.getWidth() - 6) / 2;
        saveMetaBtn.setBounds (act1.removeFromLeft (bw)); act1.removeFromLeft (6);
        dupBtn.setBounds (act1);
        ir.removeFromTop (6);
        auto act2 = ir.removeFromTop (28);
        renameBtn.setBounds (act2.removeFromLeft (bw)); act2.removeFromLeft (6);
        deleteBtn.setBounds (act2);
    }

    bool keyPressed (const juce::KeyPress& key) override
    {
        if (key == juce::KeyPress::escapeKey)
        {
            if (onClose) onClose();
            return true;
        }
        return false;
    }

private:
    juce::Rectangle<int> modalBounds() const
    {
        return getLocalBounds().reduced (68, 56);
    }

    const rip::PresetEntry* selectedEntry() const
    {
        return (selectedCatalogIdx >= 0 && selectedCatalogIdx < (int) allEntries.size())
                   ? &allEntries[(size_t) selectedCatalogIdx]
                   : nullptr;
    }

    void updateScopeButtons()
    {
        for (int i = 0; i < scopeBtns.size(); ++i)
        {
            scopeBtns[i]->getProperties().set ("role", i == scope ? "live" : "");
            scopeBtns[i]->repaint();
        }
    }

    void rebuildLeftFilters()
    {
        catButtons.clear();
        catNames.clear();
        tagButtons.clear();
        tagNames.clear();

        // Categories ordered gracefully
        juce::StringArray order = RipsawAudioProcessor::programCategoryOrder();
        order.insert (0, "ALL");
        for (const auto& e : allEntries) order.addIfNotAlreadyThere (e.category);

        for (const auto& c : order)
        {
            int cnt = 0;
            for (const auto& e : allEntries)
                if (c == "ALL" || e.category == c) ++cnt;
            if (cnt == 0 && c != "ALL") continue;

            auto* b = catButtons.add (new juce::TextButton (c + "  (" + juce::String (cnt) + ")"));
            b->onClick = [this, c]
            {
                activeCategory = c;
                refreshLeftRoles();
                applyFilters();
            };
            catContent.addAndMakeVisible (b);
            catNames.add (c);
        }

        juce::StringArray uniqueTags;
        for (const auto& e : allEntries)
            for (const auto& t : e.allTags())
                uniqueTags.addIfNotAlreadyThere (t);
        uniqueTags.sort (true);

        for (const auto& tg : uniqueTags)
        {
            auto* b = tagButtons.add (new juce::TextButton (tg));
            b->onClick = [this, tg]
            {
                if (selectedTags.contains (tg)) selectedTags.removeString (tg);
                else                            selectedTags.add (tg);
                refreshLeftRoles();
                applyFilters();
            };
            tagContent.addAndMakeVisible (b);
            tagNames.add (tg);
        }

        layoutLeftContents();
        refreshLeftRoles();
    }

    void refreshLeftRoles()
    {
        for (int i = 0; i < catButtons.size(); ++i)
        {
            const bool on = (catNames[i] == activeCategory);
            catButtons[i]->getProperties().set ("role", on ? "toggle" : "");
            catButtons[i]->repaint();
        }
        for (int i = 0; i < tagButtons.size(); ++i)
        {
            const bool on = selectedTags.contains (tagNames[i]);
            tagButtons[i]->getProperties().set ("role", on ? "live" : "");
            tagButtons[i]->repaint();
        }
    }

    void layoutLeftContents()
    {
        const int cw = juce::jmax (180, leftCol.getWidth() - 16);
        int cy = 2;
        for (auto* b : catButtons)
        {
            b->setBounds (0, cy, cw, 24);
            cy += 27;
        }
        catContent.setSize (cw, juce::jmax (cy, 40));

        const int tw = juce::jmax (180, leftCol.getWidth() - 16);
        int tx = 0, ty = 2;
        const int pillW = (tw - 6) / 2;
        for (int i = 0; i < tagButtons.size(); ++i)
        {
            tagButtons[i]->setBounds (tx, ty, pillW, 24);
            if ((i & 1) == 0) { tx = pillW + 6; }
            else              { tx = 0; ty += 28; }
        }
        if ((tagButtons.size() & 1) == 1) ty += 28;
        tagContent.setSize (tw, juce::jmax (ty, 40));
    }

    void loadEntry (int catalogIdx, bool closeAfter)
    {
        if (catalogIdx < 0 || catalogIdx >= (int) allEntries.size()) return;
        const auto e = allEntries[(size_t) catalogIdx];
        bool ok = false;
        if (e.isUser) ok = proc.loadUserPreset (e.userFile);
        else          { proc.setCurrentProgram (e.factoryIndex); ok = true; }
        if (ok)
        {
            proc.browserStore.touchRecent (e.key);
            proc.pushUndoSnapshot ("Load: " + e.name);
            if (onPresetLoaded) onPresetLoaded (e.name);
            if (onFlash) onFlash ("Loaded '" + e.name + "'", 1);
            presetList.repaint();
            updateInspector();
            if (closeAfter && onClose) onClose();
        }
    }

    void loadEntryIntoCompareSlot (int abSlotTarget)
    {
        if (auto* e = selectedEntry())
        {
            proc.abSelect (abSlotTarget);
            loadEntry (selectedCatalogIdx, false);
            if (e->isUser) proc.loadUserPresetToMorphSlot (0, abSlotTarget, e->userFile);
            else           proc.loadFactoryPresetToMorphSlot (0, abSlotTarget, e->factoryIndex);
            if (onFlash) onFlash ("Loaded '" + e->name + "' to Compare Slot " + juce::String (abSlotTarget == 0 ? "A" : "B"), 1);
        }
    }

    void updateInspector()
    {
        auto* e = selectedEntry();
        const bool has = (e != nullptr);
        const bool isUser = has && e->isUser;

        favToggleBtn.setEnabled (has);
        loadABtn.setEnabled (has);
        loadBBtn.setEnabled (has);
        for (auto* b : morphCornerBtns) b->setEnabled (has);

        userNameEd.setReadOnly (! isUser);
        catEd.setReadOnly (! isUser);
        tagsEd.setReadOnly (! has);
        authorEd.setReadOnly (! isUser);
        notesEd.setReadOnly (! isUser);

        saveMetaBtn.setEnabled (has);
        saveMetaBtn.setButtonText (isUser ? "SAVE META" : "SAVE TAGS");
        dupBtn.setEnabled (isUser);
        renameBtn.setEnabled (isUser);
        deleteBtn.setEnabled (isUser);

        if (! has)
        {
            userNameEd.clear(); catEd.clear(); tagsEd.clear(); authorEd.clear(); notesEd.clear();
            favToggleBtn.setButtonText (juce::String::fromUTF8 ("\xe2\x98\x86 FAVORITE"));
            favToggleBtn.getProperties().remove ("role");
            return;
        }

        const bool fav = proc.browserStore.isFavorite (e->key);
        favToggleBtn.setButtonText (fav ? juce::String::fromUTF8 ("\xe2\x98\x85 FAVORITE") : juce::String::fromUTF8 ("\xe2\x98\x86 FAVORITE"));
        favToggleBtn.getProperties().set ("role", fav ? "live" : "");
        favToggleBtn.repaint();

        userNameEd.setText (e->name, juce::dontSendNotification);
        catEd.setText (e->category, juce::dontSendNotification);
        if (isUser)
            tagsEd.setText (e->userTags.joinIntoString (", "), juce::dontSendNotification);
        else
            tagsEd.setText (proc.browserStore.getCustomTags (e->key).joinIntoString (", "), juce::dontSendNotification);
        authorEd.setText (e->author.isNotEmpty() ? e->author : (isUser ? "" : "Ripsaw Factory"), juce::dontSendNotification);
        if (isUser)
            notesEd.setText (e->notes, juce::dontSendNotification);
        else
            notesEd.setText ("Auto tags: " + e->engineTags.joinIntoString (", ")
                             + (e->charTags.isEmpty() ? "" : ("\nCharacter: " + e->charTags.joinIntoString (", "))),
                             juce::dontSendNotification);
    }

    void saveInspectorMeta()
    {
        auto* e = selectedEntry();
        if (e == nullptr) return;
        const auto parsedTags = rip::BrowserStore::parseCsvTags (tagsEd.getText());
        if (e->isUser)
        {
            rip::PresetUserMeta meta;
            meta.category = catEd.getText().trim().isNotEmpty() ? catEd.getText().trim() : "User";
            meta.tags = parsedTags.joinIntoString (", ");
            meta.author = authorEd.getText().trim();
            meta.notes = notesEd.getText().trim();
            rip::BrowserStore::writeUserPresetMeta (e->userFile, meta);
            refreshCatalog (true);
            if (onFlash) onFlash ("Saved user preset metadata for " + e->name, 1);
        }
        else
        {
            proc.browserStore.setCustomTags (e->key, parsedTags);
            refreshCatalog (true);
            if (onFlash) onFlash ("Saved custom tags for " + e->name, 1);
        }
    }

    void duplicateSelectedUserPreset()
    {
        auto* e = selectedEntry();
        if (e == nullptr || ! e->isUser || ! e->userFile.existsAsFile()) return;
        const auto folder = e->userFile.getParentDirectory();
        auto dest = folder.getNonexistentChildFile (e->name + " Copy", ".ripsaw", false);
        if (e->userFile.copyFileTo (dest))
        {
            refreshCatalog (false);
            applyFilters ("U:" + dest.getFileNameWithoutExtension());
            if (onFlash) onFlash ("Duplicated to " + dest.getFileNameWithoutExtension(), 1);
        }
    }

    void renameSelectedUserPreset()
    {
        auto* e = selectedEntry();
        if (e == nullptr || ! e->isUser || ! e->userFile.existsAsFile()) return;
        const auto cleanName = juce::File::createLegalFileName (userNameEd.getText().trim());
        if (cleanName.isEmpty() || cleanName == e->name) return;
        const auto target = e->userFile.getParentDirectory().getChildFile (cleanName + ".ripsaw");
        if (target.existsAsFile())
        {
            if (onFlash) onFlash ("A preset named '" + cleanName + "' already exists.", 2);
            return;
        }
        if (e->userFile.moveFileTo (target))
        {
            refreshCatalog (false);
            applyFilters ("U:" + cleanName);
            if (onFlash) onFlash ("Renamed preset to " + cleanName, 1);
        }
    }

    void handleDeleteClick()
    {
        auto* e = selectedEntry();
        if (e == nullptr || ! e->isUser || ! e->userFile.existsAsFile()) return;
        if (! pendingDeleteConfirm)
        {
            pendingDeleteConfirm = true;
            deleteBtn.setButtonText ("CONFIRM DEL?");
            return;
        }
        const auto deletedName = e->name;
        e->userFile.deleteFile();
        pendingDeleteConfirm = false;
        deleteBtn.setButtonText ("DELETE");
        refreshCatalog (false);
        if (onFlash) onFlash ("Deleted user preset '" + deletedName + "'", 1);
    }

    UiContext& ctx;
    RipsawAudioProcessor& proc;
    std::vector<rip::PresetEntry> allEntries;
    std::vector<int> filteredIndices;
    int scope = ScopeAll;
    juce::String activeCategory { "ALL" };
    juce::StringArray selectedTags;
    juce::String searchQuery;
    int selectedCatalogIdx = -1;
    bool pendingDeleteConfirm = false;

    juce::TextEditor searchBox;
    juce::TextButton clearSearchBtn { "X" };
    juce::OwnedArray<juce::TextButton> scopeBtns;
    juce::TextButton randBtn { "RAND" }, saveAsBtn { "SAVE AS" }, closeBtn { "CLOSE" }, resetFiltersBtn { "RESET FILTERS" };

    juce::Rectangle<int> leftCol, inspBounds;
    juce::Viewport catViewport, tagViewport;
    juce::Component catContent, tagContent;
    juce::OwnedArray<juce::TextButton> catButtons, tagButtons;
    juce::StringArray catNames, tagNames;

    juce::ListBox presetList { "Presets", nullptr };

    juce::TextButton favToggleBtn { "FAVORITE" };
    juce::OwnedArray<juce::TextButton> morphCornerBtns;
    juce::TextButton loadABtn { "LOAD -> A" }, loadBBtn { "LOAD -> B" };
    juce::TextEditor userNameEd, catEd, tagsEd, authorEd, notesEd;
    juce::TextButton saveMetaBtn { "SAVE META" }, dupBtn { "DUPLICATE" }, renameBtn { "RENAME" }, deleteBtn { "DELETE" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PresetBrowserOverlay)
};
