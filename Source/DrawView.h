#pragma once
// Draw page UI: 12 drawable envelopes and a drawable keytrack curve.
// Included from PluginEditor.cpp (uses Visual, drawWell, param and ModDragHandle from there).

//------------------------------------------------------------------------------
// The curve editor. Click to add a point, drag to move, double-click to delete,
// Alt/Ctrl-drag a segment to bend it, Shift-drag (or the PENCIL toggle) to draw freehand.
struct DrawCurveEditor : Visual
{
    DrawCurveEditor (UiContext& c, RipsawAudioProcessor& p, bool keyMode) : Visual (c, p), isKey (keyMode)
    {
        setInterceptsMouseClicks (true, false);
        getProperties().set ("tip", isKey ? "drawKey" : "drawEditor");
        if (isKey) curveIdx = rip::kNumDrawEnvs;
    }

    void setCurve (int idx) { curveIdx = idx; dragPt = -1; repaint(); }
    int getCurve() const { return curveIdx; }

    bool pencil = false;
    int snapDiv = 16;   // grid divisions across the curve; 0 = free
    std::function<void()> onEdited;

    Rectangle<float> plotRect() const
    {
        auto r = getLocalBounds().toFloat().reduced (10.0f, 8.0f);
        r.removeFromTop (16.0f);
        if (isKey) r.removeFromBottom (24.0f);
        return r;
    }

    Point<float> toScreen (float x, float y) const
    {
        const auto pl = plotRect();
        return { pl.getX() + x * pl.getWidth(), pl.getBottom() - y * pl.getHeight() };
    }

    Point<float> toCurve (Point<float> s, bool snap) const
    {
        const auto pl = plotRect();
        float x = jlimit (0.0f, 1.0f, (s.x - pl.getX()) / jmax (1.0f, pl.getWidth()));
        const float y = jlimit (0.0f, 1.0f, (pl.getBottom() - s.y) / jmax (1.0f, pl.getHeight()));
        if (snap && snapDiv > 0) x = std::round (x * (float) snapDiv) / (float) snapDiv;
        return { x, y };
    }

    int hitPoint (const rip::DrawCurve& c, Point<float> s) const
    {
        int best = -1; float bestD = 9.0f;
        for (int i = 0; i < c.count; ++i)
        {
            const float d = s.getDistanceFrom (toScreen (c.pts[(size_t) i].x, c.pts[(size_t) i].y));
            if (d < bestD) { bestD = d; best = i; }
        }
        return best;
    }

    int segmentAt (const rip::DrawCurve& c, float x) const
    {
        for (int i = 0; i < c.count - 1; ++i)
            if (x <= c.pts[(size_t) (i + 1)].x) return i;
        return c.count - 2;
    }

    void commit (const rip::DrawCurve& c)
    {
        proc.setDrawCurve (curveIdx, c);
        if (onEdited) onEdited();
        repaint();
    }

    void mouseDown (const MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) { showMenu(); return; }
        auto c = proc.getDrawCurve (curveIdx);
        dragPt = -1; bendSeg = -1; drawing = false; edited = false;
        const bool snap = ! e.mods.isCommandDown();

        if (pencil || e.mods.isShiftDown())
        {
            drawing = true;
            lastPencil = toCurve (e.position, false);
            pencilTo (c, lastPencil);
            commit (c);
            edited = true;
            return;
        }
        const int hit = hitPoint (c, e.position);
        if (e.mods.isAltDown() || (e.mods.isCtrlDown() && hit < 0))
        {
            bendSeg = segmentAt (c, toCurve (e.position, false).x);
            bendStart = c.pts[(size_t) bendSeg].bend;
            bendY = e.position.y;
            return;
        }
        if (hit >= 0) { dragPt = hit; return; }

        const auto q = toCurve (e.position, snap);
        dragPt = c.insert (q.x, q.y);
        if (dragPt >= 0) { commit (c); edited = true; }
    }

    void mouseDrag (const MouseEvent& e) override
    {
        auto c = proc.getDrawCurve (curveIdx);
        if (drawing)
        {
            const auto q = toCurve (e.position, false);
            if (std::abs (q.x - lastPencil.x) < 1.0f / 96.0f && std::abs (q.y - lastPencil.y) < 0.02f) return;
            pencilTo (c, q);
            lastPencil = q;
            commit (c); edited = true;
            return;
        }
        if (bendSeg >= 0 && bendSeg < c.count - 1)
        {
            // dragging up always bulges the segment upward, whichever way it slopes
            const float dir = c.pts[(size_t) (bendSeg + 1)].y >= c.pts[(size_t) bendSeg].y ? -1.0f : 1.0f;
            c.pts[(size_t) bendSeg].bend = jlimit (-1.0f, 1.0f, bendStart + dir * (bendY - e.position.y) / 90.0f);
            commit (c); edited = true;
            return;
        }
        if (dragPt < 0 || dragPt >= c.count) return;
        auto q = toCurve (e.position, ! e.mods.isCommandDown());
        if (dragPt == 0) q.x = 0.0f;
        else if (dragPt == c.count - 1) q.x = 1.0f;
        else q.x = jlimit (c.pts[(size_t) (dragPt - 1)].x, c.pts[(size_t) (dragPt + 1)].x, q.x);
        c.pts[(size_t) dragPt].x = q.x;
        c.pts[(size_t) dragPt].y = q.y;
        commit (c); edited = true;
    }

    void mouseUp (const MouseEvent&) override
    {
        if (edited) proc.pushUndoSnapshot (isKey ? "Draw Key Curve" : "Draw Envelope " + String (curveIdx + 1), true);
        dragPt = bendSeg = -1; drawing = edited = false;
        repaint();
    }

    void mouseDoubleClick (const MouseEvent& e) override
    {
        auto c = proc.getDrawCurve (curveIdx);
        const int hit = hitPoint (c, e.position);
        if (hit > 0 && hit < c.count - 1)
        {
            c.remove (hit);
            commit (c);
            proc.pushUndoSnapshot ("Delete Draw Point", false);
            return;
        }
        // double-click on a segment flattens its bend
        if (hit < 0)
        {
            const int s = segmentAt (c, toCurve (e.position, false).x);
            if (c.pts[(size_t) s].bend != 0.0f) { c.pts[(size_t) s].bend = 0.0f; commit (c); proc.pushUndoSnapshot ("Straighten Segment", false); }
        }
    }

    void mouseMove (const MouseEvent& e) override
    {
        const int h = hitPoint (proc.getDrawCurve (curveIdx), e.position);
        if (h != hoverPt) { hoverPt = h; repaint(); }
    }
    void mouseExit (const MouseEvent&) override { hoverPt = -1; repaint(); }

    // freehand: replace whatever lies between the last pencil point and this one
    static void pencilTo (rip::DrawCurve& c, Point<float> q)
    {
        for (int i = c.count - 2; i >= 1; --i)
            if (std::abs (c.pts[(size_t) i].x - q.x) < 1.0f / 96.0f) c.remove (i);
        if (q.x <= 0.0f) { c.pts[0].y = q.y; return; }
        if (q.x >= 1.0f) { c.pts[(size_t) (c.count - 1)].y = q.y; return; }
        if (c.insert (q.x, q.y) < 0)
        {
            // full: move the nearest interior point instead
            int best = 1; float bd = 2.0f;
            for (int i = 1; i < c.count - 1; ++i)
                if (const float d = std::abs (c.pts[(size_t) i].x - q.x); d < bd) { bd = d; best = i; }
            c.pts[(size_t) best].y = q.y;
        }
    }

    void showMenu()
    {
        PopupMenu m, shapes, snap;
        const auto& names = rip::DrawCurve::shapeNames();
        for (int i = 0; i < names.size(); ++i)
            shapes.addItem (names[i], [this, i] { commit (rip::DrawCurve::make (i)); proc.pushUndoSnapshot ("Draw Shape", false); });
        m.addSubMenu ("Load shape", shapes);
        for (int d : { 0, 4, 8, 16, 32, 64 })
            snap.addItem (d == 0 ? String ("Off") : "1/" + String (d), true, snapDiv == d, [this, d] { snapDiv = d; repaint(); });
        m.addSubMenu ("Snap grid", snap);
        m.addItem ("Pencil (freehand)", true, pencil, [this] { pencil = ! pencil; if (onEdited) onEdited(); repaint(); });
        m.addSeparator();
        m.addItem ("Flip vertically", [this]
        {
            auto c = proc.getDrawCurve (curveIdx);
            for (int i = 0; i < c.count; ++i) c.pts[(size_t) i].y = 1.0f - c.pts[(size_t) i].y;
            commit (c); proc.pushUndoSnapshot ("Flip Draw Curve", false);
        });
        m.addItem ("Reverse", [this]
        {
            const auto c = proc.getDrawCurve (curveIdx);
            rip::DrawCurve r; r.count = c.count;
            for (int i = 0; i < c.count; ++i)
            {
                const auto& src = c.pts[(size_t) (c.count - 1 - i)];
                const float bend = i < c.count - 1 ? -c.pts[(size_t) (c.count - 2 - i)].bend : 0.0f;
                r.pts[(size_t) i] = { 1.0f - src.x, src.y, bend };
            }
            r.sanitise();
            commit (r); proc.pushUndoSnapshot ("Reverse Draw Curve", false);
        });
        m.addItem ("Copy", [this] { SystemClipboard::copyTextToClipboard ("ripsawDraw|" + proc.getDrawCurve (curveIdx).toString()); });
        m.addItem ("Paste", SystemClipboard::getTextFromClipboard().startsWith ("ripsawDraw|"), false, [this]
        {
            rip::DrawCurve c;
            if (c.fromString (SystemClipboard::getTextFromClipboard().fromFirstOccurrenceOf ("|", false, false)))
            { commit (c); proc.pushUndoSnapshot ("Paste Draw Curve", false); }
        });
        m.addSeparator();
        m.addItem ("Reset", [this]
        {
            commit (isKey ? rip::DrawCurve::keyDefault() : rip::DrawCurve::envDefault (curveIdx));
            proc.pushUndoSnapshot ("Reset Draw Curve", false);
        });
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (this));
    }

    void paint (Graphics& g) override
    {
        const auto& t = ctx.theme;
        auto r = getLocalBounds().toFloat();
        drawWell (g, r, t);
        const auto col = isKey ? t.formant() : t.lfo();
        const auto pl = plotRect();
        const auto c = proc.getDrawCurve (curveIdx);

        // header line
        {
            auto top = r.reduced (10.0f, 6.0f).removeFromTop (14.0f);
            g.setFont (t.monoFont (10.5f, true));
            g.setColour (t.muted);
            g.drawText (isKey ? "NOTE TO LEVEL" : "DRAW " + String (curveIdx + 1), top, Justification::centredLeft);
            String hint = pencil ? "PENCIL: drag to draw"
                        : (getWidth() < 640 ? "right-click for options"
                                            : "click add   drag move   dbl-click delete   alt-drag bend   shift-drag draw   right-click menu");
            g.setColour (t.faint);
            g.setFont (t.monoFont (9.5f, false));
            g.drawText (hint, top, Justification::centredRight);
        }

        // grid
        g.setColour (t.ink.withAlpha (0.06f));
        for (int i = 1; i < 4; ++i) g.drawHorizontalLine (roundToInt (pl.getY() + pl.getHeight() * (float) i / 4.0f), pl.getX(), pl.getRight());
        if (isKey)
        {
            for (int oct = 1; oct < 11; ++oct)
            {
                const float x = pl.getX() + (float) (oct * 12) / 127.0f * pl.getWidth();
                g.setColour (t.ink.withAlpha (0.10f));
                g.drawVerticalLine (roundToInt (x), pl.getY(), pl.getBottom());
            }
        }
        else if (snapDiv > 0)
        {
            for (int i = 1; i < snapDiv; ++i)
            {
                const bool major = (i * 4) % snapDiv == 0;
                g.setColour (t.ink.withAlpha (major ? 0.13f : 0.05f));
                g.drawVerticalLine (roundToInt (pl.getX() + pl.getWidth() * (float) i / (float) snapDiv), pl.getY(), pl.getBottom());
            }
        }
        g.setColour (t.line);
        g.drawRect (pl, 1.0f);

        // curve
        Path curve;
        const int steps = jmax (64, roundToInt (pl.getWidth()));
        for (int i = 0; i <= steps; ++i)
        {
            const float x = (float) i / (float) steps;
            const auto s = toScreen (x, c.eval (x));
            if (i == 0) curve.startNewSubPath (s); else curve.lineTo (s);
        }
        Path fill (curve);
        fill.lineTo (pl.getRight(), pl.getBottom());
        fill.lineTo (pl.getX(), pl.getBottom());
        fill.closeSubPath();
        g.setGradientFill (ColourGradient (col.withAlpha (0.30f), 0.0f, pl.getY(), col.withAlpha (0.03f), 0.0f, pl.getBottom(), false));
        g.fillPath (fill);
        if (t.glow > 0.0f)
        {
            g.setColour (col.withAlpha (0.25f * t.glow));
            g.strokePath (curve, PathStrokeType (7.0f, PathStrokeType::curved));
        }
        g.setColour (col);
        g.strokePath (curve, PathStrokeType (2.2f, PathStrokeType::curved));

        // bend handles at segment midpoints
        for (int i = 0; i < c.count - 1; ++i)
        {
            const float mx = 0.5f * (c.pts[(size_t) i].x + c.pts[(size_t) (i + 1)].x);
            if ((c.pts[(size_t) (i + 1)].x - c.pts[(size_t) i].x) * pl.getWidth() < 18.0f) continue;
            const auto s = toScreen (mx, c.eval (mx));
            g.setColour (bendSeg == i ? t.pump : col.withAlpha (0.55f));
            g.drawEllipse (s.x - 2.5f, s.y - 2.5f, 5.0f, 5.0f, 1.0f);
        }

        // points
        for (int i = 0; i < c.count; ++i)
        {
            const auto s = toScreen (c.pts[(size_t) i].x, c.pts[(size_t) i].y);
            const bool hot = i == dragPt || i == hoverPt;
            const float rad = hot ? 5.0f : 3.8f;
            g.setColour (hot ? t.pump : t.ink);
            g.fillEllipse (s.x - rad, s.y - rad, rad * 2.0f, rad * 2.0f);
            g.setColour (col);
            g.drawEllipse (s.x - rad, s.y - rad, rad * 2.0f, rad * 2.0f, 1.3f);
        }

        // playhead: envelope position, or the last played note on the key curve
        const float px01 = isKey ? proc.uiKeyCurveX.load() : proc.uiDrawPos[(size_t) jlimit (0, rip::kNumDrawEnvs - 1, curveIdx)].load();
        const auto ph = toScreen (px01, c.eval (px01));
        g.setColour (t.ink.withAlpha (0.35f));
        g.drawVerticalLine (roundToInt (ph.x), pl.getY(), pl.getBottom());
        g.setColour (t.pump);
        g.fillEllipse (ph.x - 4.5f, ph.y - 4.5f, 9.0f, 9.0f);

        if (isKey) paintKeyboard (g, pl, px01);
    }

    void paintKeyboard (Graphics& g, Rectangle<float> pl, float lastX)
    {
        const auto& t = ctx.theme;
        auto kb = Rectangle<float> (pl.getX(), pl.getBottom() + 4.0f, pl.getWidth(), 18.0f);
        const float kw = kb.getWidth() / 128.0f;
        const int lastNote = roundToInt (lastX * 127.0f);
        for (int n = 0; n < 128; ++n)
        {
            const int pc = n % 12;
            const bool black = pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
            const auto k = Rectangle<float> (kb.getX() + (float) n * kw, kb.getY(), kw, black ? kb.getHeight() * 0.6f : kb.getHeight());
            g.setColour (n == lastNote ? t.pump : (black ? t.ink.withAlpha (0.55f) : t.ink.withAlpha (0.14f)));
            g.fillRect (k.reduced (0.15f, 0.0f));
        }
        g.setColour (t.faint);
        g.setFont (t.monoFont (9.0f, false));
        for (int oct = 0; oct <= 9; ++oct)
            g.drawText ("C" + String (oct - 1), Rectangle<float> (kb.getX() + (float) (oct * 12) * kw + 1.0f, kb.getY() + 7.0f, 30.0f, 11.0f), Justification::centredLeft);
    }

    const bool isKey;
    int curveIdx = 0, dragPt = -1, hoverPt = -1, bendSeg = -1;
    float bendStart = 0.0f, bendY = 0.0f;
    bool drawing = false, edited = false;
    Point<float> lastPencil;
};

//------------------------------------------------------------------------------
// One of the 12 envelope selector tabs: number, mini curve, live level bar.
struct DrawTab : Component
{
    DrawTab (UiContext& c, RipsawAudioProcessor& p, int index) : ctx (c), proc (p), idx (index)
    {
        getProperties().set ("tip", "drawTab");
        setMouseCursor (MouseCursor::PointingHandCursor);
    }

    std::function<void (int)> onSelect;
    bool selected = false;

    void mouseUp (const MouseEvent& e) override { if (! e.mouseWasDraggedSinceMouseDown() && onSelect) onSelect (idx); }

    void paint (Graphics& g) override
    {
        const auto& t = ctx.theme;
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        const auto col = t.lfo();
        const float rad = jmin (t.radius * 0.5f, 6.0f);
        g.setColour (selected ? col.withAlpha (0.22f) : t.input);
        g.fillRoundedRectangle (r, rad);
        g.setColour (selected ? col : t.line);
        g.drawRoundedRectangle (r, rad, selected ? 1.6f : 1.0f);

        // is it routed anywhere?
        bool routed = false;
        for (int i = 0; i < rip::kModSlots && ! routed; ++i)
            routed = (int) proc.apvts.getRawParameterValue ("m" + String (i + 1) + "Src")->load() == rip::drawSource (idx);

        auto inner = r.reduced (5.0f, 3.0f);
        auto top = inner.removeFromTop (13.0f);
        g.setColour (selected ? t.ink : t.muted);
        g.setFont (t.monoFont (10.0f, true));
        g.drawText (String (idx + 1), top, Justification::centredLeft);
        if (routed)
        {
            g.setColour (t.pump);
            g.fillEllipse (top.getRight() - 5.0f, top.getCentreY() - 2.0f, 4.0f, 4.0f);
        }

        // mini curve + level bar
        auto bar = inner.removeFromRight (4.0f);
        inner.removeFromRight (3.0f);
        const auto c = proc.getDrawCurve (idx);
        Path p;
        for (int i = 0; i <= 40; ++i)
        {
            const float x = (float) i / 40.0f;
            const Point<float> s (inner.getX() + x * inner.getWidth(), inner.getBottom() - c.eval (x) * inner.getHeight());
            if (i == 0) p.startNewSubPath (s); else p.lineTo (s);
        }
        g.setColour (selected ? col : col.withAlpha (0.6f));
        g.strokePath (p, PathStrokeType (1.3f));
        const float v = jlimit (0.0f, 1.0f, proc.uiModSrc[(size_t) rip::drawSource (idx)].load());
        g.setColour (t.ink.withAlpha (0.08f));
        g.fillRect (bar);
        g.setColour (t.pump);
        g.fillRect (bar.withTop (bar.getBottom() - v * bar.getHeight()));
    }

    UiContext& ctx;
    RipsawAudioProcessor& proc;
    const int idx;
};

//------------------------------------------------------------------------------
// The whole envelope side of the Draw page.
struct DrawPage : Visual
{
    DrawPage (UiContext& c, RipsawAudioProcessor& p) : Visual (c, p), editor (c, p, false)
    {
        setInterceptsMouseClicks (true, true);
        for (int i = 0; i < rip::kNumDrawEnvs; ++i)
        {
            auto* tab = tabs.add (new DrawTab (c, p, i));
            tab->onSelect = [this] (int idx) { select (idx); };
            addAndMakeVisible (tab);
            auto* h = handles.add (new ModDragHandle (c, rip::drawSource (i), &Theme::lfo, "D" + String (i + 1)));
            addChildComponent (h);
        }
        addAndMakeVisible (editor);
        editor.onEdited = [this] { pencilBtn.setToggleState (editor.pencil, dontSendNotification); for (auto* t : tabs) t->repaint(); };

        for (auto* l : { &trigLbl, &lenLbl, &smoothLbl, &snapLbl })
        {
            l->setFont (FontOptions (11.0f, Font::bold));
            l->setJustificationType (Justification::centredLeft);
            addAndMakeVisible (l);
        }
        trigBox.addItemList (rip::drawTrigNames(), 1);
        lenBox.addItemList (rip::drawLenNames(), 1);
        trigBox.getProperties().set ("tip", "drawTrig");
        lenBox.getProperties().set ("tip", "drawLen");
        loopBtn.getProperties().set ("tip", "drawLoop");
        addAndMakeVisible (trigBox);
        addAndMakeVisible (lenBox);
        addAndMakeVisible (loopBtn);

        smooth.setSliderStyle (Slider::LinearHorizontal);
        smooth.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
        smooth.getProperties().set ("tip", "drawSmooth");
        addAndMakeVisible (smooth);

        snapBox.addItemList ({ "Free", "1/4", "1/8", "1/16", "1/32", "1/64" }, 1);
        snapBox.setSelectedId (4, dontSendNotification);
        snapBox.onChange = [this] { static const int d[] { 0, 4, 8, 16, 32, 64 }; editor.snapDiv = d[jlimit (0, 5, snapBox.getSelectedId() - 1)]; editor.repaint(); };
        snapBox.getProperties().set ("tip", "drawSnap");
        addAndMakeVisible (snapBox);

        shapeBox.setTextWhenNothingSelected ("SHAPE");
        shapeBox.addItemList (rip::DrawCurve::shapeNames(), 1);
        shapeBox.onChange = [this]
        {
            const int id = shapeBox.getSelectedId();
            if (id <= 0) return;
            proc.setDrawCurve (editor.getCurve(), rip::DrawCurve::make (id - 1));
            proc.pushUndoSnapshot ("Draw Shape", false);
            shapeBox.setSelectedId (0, dontSendNotification);
            repaint();
        };
        shapeBox.getProperties().set ("tip", "drawShape");
        addAndMakeVisible (shapeBox);

        pencilBtn.setClickingTogglesState (true);
        pencilBtn.onClick = [this] { editor.pencil = pencilBtn.getToggleState(); editor.repaint(); };
        pencilBtn.getProperties().set ("tip", "drawPencil");
        addAndMakeVisible (pencilBtn);

        hitLbl.setFont (FontOptions (11.0f, Font::bold));
        addAndMakeVisible (hitLbl);
        hitSens.setSliderStyle (Slider::LinearHorizontal);
        hitSens.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
        hitSens.getProperties().set ("tip", "dwHitSens");
        hitAtt = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "dwHitSens", hitSens);
        addAndMakeVisible (hitSens);

        select (0);
    }

    void select (int idx)
    {
        sel = jlimit (0, rip::kNumDrawEnvs - 1, idx);
        for (int i = 0; i < rip::kNumDrawEnvs; ++i)
        {
            tabs[i]->selected = i == sel;
            tabs[i]->repaint();
            handles[i]->setVisible (i == sel);
        }
        const String n (sel + 1);
        trigAtt.reset(); lenAtt.reset(); loopAtt.reset(); smAtt.reset();
        trigAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "dw" + n + "Trig", trigBox);
        lenAtt  = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "dw" + n + "Len", lenBox);
        loopAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "dw" + n + "Loop", loopBtn);
        smAtt   = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "dw" + n + "Smooth", smooth);
        editor.setCurve (sel);
        resized();
    }

    void tick() override
    {
        editor.repaint();
        for (auto* t : tabs) t->repaint();
        // Loop only matters for MIDI Note and Audio Hit triggers
        loopBtn.setEnabled ((int) param (proc, ("dw" + String (sel + 1) + "Trig").toRawUTF8()) != rip::DrawSync);
        // flash the hit label when the audio-hit detector fires
        const int hits = proc.uiDrawHits.load();
        if (hits != lastHits) { lastHits = hits; hitFlash = 1.0f; }
        hitFlash *= 0.8f;
        hitLbl.setColour (Label::textColourId, ctx.theme.muted.interpolatedWith (ctx.theme.pump, hitFlash));
    }

    void resized() override
    {
        auto r = getLocalBounds();
        auto tabRow = r.removeFromTop (44);
        const int tw = (tabRow.getWidth() - (rip::kNumDrawEnvs - 1) * 5) / rip::kNumDrawEnvs;
        for (int i = 0; i < rip::kNumDrawEnvs; ++i)
        {
            tabs[i]->setBounds (tabRow.removeFromLeft (tw));
            tabRow.removeFromLeft (5);
        }
        r.removeFromTop (8);

        auto ctl = r.removeFromTop (26);
        handles[sel]->setBounds (ctl.removeFromLeft (30));
        ctl.removeFromLeft (10);
        trigLbl.setBounds (ctl.removeFromLeft (54));  trigBox.setBounds (ctl.removeFromLeft (104)); ctl.removeFromLeft (10);
        lenLbl.setBounds (ctl.removeFromLeft (50));   lenBox.setBounds (ctl.removeFromLeft (78));   ctl.removeFromLeft (8);
        loopBtn.setBounds (ctl.removeFromLeft (64));  ctl.removeFromLeft (8);
        smoothLbl.setBounds (ctl.removeFromLeft (52)); smooth.setBounds (ctl.removeFromLeft (96));  ctl.removeFromLeft (14);
        pencilBtn.setBounds (ctl.removeFromRight (70)); ctl.removeFromRight (6);
        shapeBox.setBounds (ctl.removeFromRight (100)); ctl.removeFromRight (6);
        snapBox.setBounds (ctl.removeFromRight (68));
        snapLbl.setBounds (ctl.removeFromRight (40));
        r.removeFromTop (8);

        auto foot = r.removeFromBottom (22);
        hitSens.setBounds (foot.removeFromRight (150));
        hitLbl.setBounds (foot.removeFromRight (200));
        r.removeFromBottom (6);
        editor.setBounds (r);
    }

    DrawCurveEditor editor;
    OwnedArray<DrawTab> tabs;
    OwnedArray<ModDragHandle> handles;
    Label trigLbl { {}, "TRIGGER" }, lenLbl { {}, "LENGTH" }, smoothLbl { {}, "SMOOTH" }, snapLbl { {}, "SNAP" }, hitLbl { {}, "AUDIO HIT SENSITIVITY" };
    ComboBox trigBox, lenBox, snapBox, shapeBox;
    ToggleButton loopBtn { "LOOP" };
    TextButton pencilBtn { "PENCIL" };
    Slider smooth, hitSens;
    std::unique_ptr<AudioProcessorValueTreeState::ComboBoxAttachment> trigAtt, lenAtt;
    std::unique_ptr<AudioProcessorValueTreeState::ButtonAttachment> loopAtt;
    std::unique_ptr<AudioProcessorValueTreeState::SliderAttachment> smAtt, hitAtt;
    int sel = 0, lastHits = 0;
    float hitFlash = 0.0f;
};

//------------------------------------------------------------------------------
// The last played note as a one-shot: drag it straight onto a DAW track, or click to save it.
struct OneShotTile : Visual
{
    OneShotTile (UiContext& c, RipsawAudioProcessor& p) : Visual (c, p)
    {
        setInterceptsMouseClicks (true, false);
        getProperties().set ("tip", "oneShot");
        setMouseCursor (MouseCursor::DraggingHandCursor);
    }

    void tick() override
    {
        const int v = proc.uiOneShotVersion.load();
        if (v != version)
        {
            version = v;
            RipsawAudioProcessor::OneShot o;
            if (proc.getLastOneShot (o))
            {
                shot = std::move (o);
                peaks.assign (240, 0.0f);
                const int n = shot.audio.getNumSamples();
                for (int i = 0; i < (int) peaks.size(); ++i)
                {
                    const int a = i * n / (int) peaks.size();
                    const int b = jmin (n, jmax (a + 1, (i + 1) * n / (int) peaks.size()));
                    if (b > a) peaks[(size_t) i] = jmax (shot.audio.getMagnitude (0, a, b - a), shot.audio.getMagnitude (1, a, b - a));
                }
            }
        }
        repaint();
    }

    bool hasShot() const { return shot.audio.getNumSamples() > 1; }

    File writeShot (const File& folder) const
    {
        folder.createDirectory();
        const auto f = folder.getNonexistentChildFile ("Ripsaw " + RipsawAudioProcessor::noteName (shot.note)
                                                       + " " + Time::getCurrentTime().formatted ("%H%M%S"), ".wav", false);
        std::unique_ptr<OutputStream> stream = f.createOutputStream();
        if (stream == nullptr) return {};
        WavAudioFormat wav;
        auto writer = wav.createWriterFor (stream, AudioFormatWriterOptions{}.withSampleRate (shot.sampleRate).withNumChannels (2).withBitsPerSample (24));
        if (writer == nullptr || ! writer->writeFromAudioSampleBuffer (shot.audio, 0, shot.audio.getNumSamples())) return {};
        return f;
    }

    void mouseDrag (const MouseEvent& e) override
    {
        if (dragged || ! hasShot() || e.getDistanceFromDragStart() < 6) return;
        dragged = true;
        const auto f = writeShot (File::getSpecialLocation (File::tempDirectory).getChildFile ("Ripsaw One-Shots"));
        if (f.existsAsFile())
            DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
    }

    void mouseUp (const MouseEvent& e) override
    {
        if (! dragged && hasShot() && ! e.mouseWasDraggedSinceMouseDown())
        {
            const auto f = writeShot (File::getSpecialLocation (File::userDocumentsDirectory).getChildFile ("Ripsaw").getChildFile ("One-Shots"));
            if (f.existsAsFile()) { savedAt = Time::getMillisecondCounterHiRes(); f.revealToUser(); }
        }
        dragged = false;
    }

    void paint (Graphics& g) override
    {
        const auto& t = ctx.theme;
        auto r = getLocalBounds().toFloat();
        drawWell (g, r, t);
        auto in = r.reduced (8.0f, 5.0f);
        auto label = in.removeFromLeft (156.0f);
        in.removeFromLeft (6.0f);
        g.setFont (t.monoFont (10.0f, true));
        if (! hasShot())
        {
            g.setColour (t.muted);
            g.drawFittedText ("ONE-SHOT\nplay a MIDI note", label.toNearestInt(), Justification::centredLeft, 2);
            return;
        }
        const bool recent = Time::getMillisecondCounterHiRes() - savedAt < 2500.0;
        g.setColour (isMouseOver() ? t.pump : t.ink);
        g.drawFittedText ((recent ? String ("SAVED TO DOCUMENTS") : String ("DRAG NOTE TO DAW")) + "\n"
                              + RipsawAudioProcessor::noteName (shot.note) + "  "
                              + String ((double) shot.audio.getNumSamples() / shot.sampleRate, 2) + " s",
                          label.toNearestInt(), Justification::centredLeft, 2);
        const auto col = t.distort();
        const float mid = in.getCentreY(), half = in.getHeight() * 0.5f;
        const float w = in.getWidth() / (float) jmax ((size_t) 1, peaks.size());
        g.setColour (col.withAlpha (0.85f));
        for (size_t i = 0; i < peaks.size(); ++i)
        {
            const float h = jmax (0.6f, jmin (1.0f, peaks[i]) * half);
            g.fillRect (in.getX() + (float) i * w, mid - h, jmax (1.0f, w - 0.4f), h * 2.0f);
        }
    }

    void mouseEnter (const MouseEvent&) override { repaint(); }
    void mouseExit (const MouseEvent&) override { repaint(); }

    RipsawAudioProcessor::OneShot shot;
    std::vector<float> peaks;
    int version = -1;
    bool dragged = false;
    double savedAt = -1.0e9;
};
