#include "PluginEditor.h"
#include "Tips.h"

using namespace juce;

//==============================================================================
// LookAndFeel
//==============================================================================
void RipLookAndFeel::applyTheme()
{
    const auto& t = ctx.theme;
    setColour (Slider::textBoxTextColourId, t.ink);
    setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    setColour (Slider::textBoxHighlightColourId, t.info.withAlpha (0.4f));
    setColour (Label::textColourId, t.label());
    setColour (Label::textWhenEditingColourId, t.ink);
    setColour (ComboBox::backgroundColourId, t.input);
    setColour (ComboBox::textColourId, t.ink);
    setColour (ComboBox::outlineColourId, t.line);
    setColour (ComboBox::arrowColourId, t.muted);
    setColour (TextButton::textColourOffId, t.ink);
    setColour (TextButton::textColourOnId, t.ink);
    setColour (PopupMenu::backgroundColourId, t.card.withAlpha (1.0f));
    setColour (PopupMenu::textColourId, t.ink);
    setColour (PopupMenu::highlightedBackgroundColourId, t.surface2.withAlpha (jmax (0.25f, t.surface2.getFloatAlpha())));
    setColour (PopupMenu::highlightedTextColourId, t.ink);
    setColour (TextEditor::backgroundColourId, t.card.withAlpha (1.0f));
    setColour (TextEditor::textColourId, t.ink);
    setColour (TextEditor::highlightColourId, t.info.withAlpha (0.4f));
    setColour (TextEditor::outlineColourId, t.line);
    setColour (TextEditor::focusedOutlineColourId, t.muted);
    setColour (CaretComponent::caretColourId, t.ink);
    setColour (TooltipWindow::backgroundColourId, t.card.withAlpha (1.0f));
    setColour (TooltipWindow::textColourId, t.ink);
    setColour (TooltipWindow::outlineColourId, t.line);
}

Font RipLookAndFeel::getLabelFont (Label& l)
{
    const auto& t = ctx.theme;
    if (auto* s = dynamic_cast<Slider*> (l.getParentComponent()))
        return t.monoFont (s->getProperties().contains ("hero") ? 16.0f : 12.5f, true);
    if (l.getProperties().contains ("hero"))
        return t.font (13.0f, true);
    return t.font (11.5f, true);
}

void RipLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                       float startAngle, float endAngle, Slider& s)
{
    const auto& t = ctx.theme;
    const bool hero = s.getProperties().contains ("hero");
    const bool hovered = s.isEnabled() && s.isMouseOverOrDragging();
    auto bounds = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (hero ? 4.0f : 2.5f);
    const float r = jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    if (r < 6.0f) return;
    const auto c = bounds.getCentre();
    const float angle = startAngle + pos * (endAngle - startAngle);
    const auto accent = s.findColour (Slider::rotarySliderFillColourId);
    const bool square = t.radius <= 0.0f;
    const auto cap = square ? PathStrokeType::butt : PathStrokeType::rounded;

    const float stroke = hero ? 6.0f : 3.6f;
    const float arcR = hero ? r - 12.5f : r - 6.0f;
    const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
    const float from = bipolar ? (startAngle + endAngle) * 0.5f : startAngle;

    // machined radial tick ring (hero: 25 ticks, standard knobs: 11 ticks when >= 14px radius)
    if (hero || r >= 14.0f)
    {
        const int ticks = hero ? 25 : 11;
        const float loA = jmin (from, angle), hiA = jmax (from, angle);
        for (int i = 0; i < ticks; ++i)
        {
            const float a = startAngle + (endAngle - startAngle) * (float) i / (float) (ticks - 1);
            const bool major = hero ? (i % 6 == 0) : (i == 0 || i == 5 || i == 10);
            const float r0 = r - (hero ? (major ? 4.2f : 2.8f) : (major ? 3.2f : 2.1f)), r1 = r - 0.4f;
            const float sx = std::sin (a), cy = -std::cos (a);
            const bool lit = bipolar ? (a >= loA - 0.002f && a <= hiA + 0.002f) : (a <= angle + 0.002f);
            g.setColour (lit ? accent.withAlpha (0.88f) : t.ink.withAlpha (major ? 0.34f : 0.14f));
            g.drawLine (c.x + sx * r0, c.y + cy * r0, c.x + sx * r1, c.y + cy * r1, major ? (hero ? 1.5f : 1.2f) : 0.9f);
        }
    }

    // recessed trough + track arc
    Path trackArc;
    trackArc.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
    g.setColour (t.input.withAlpha (t.dark ? 0.9f : 0.75f));
    g.strokePath (trackArc, PathStrokeType (stroke + 1.8f, PathStrokeType::curved, cap));
    g.setColour (t.surface2.withMultipliedAlpha (t.dark ? 1.35f : 1.0f));
    g.strokePath (trackArc, PathStrokeType (stroke, PathStrokeType::curved, cap));

    if (bipolar)
    {
        const float ma = from;
        const float sx = std::sin (ma), cy = -std::cos (ma);
        const float d0 = arcR - stroke * 0.7f, d1 = arcR + stroke * 0.75f;
        g.setColour (t.ink.withAlpha (0.55f));
        g.drawLine (c.x + sx * d0, c.y + cy * d0, c.x + sx * d1, c.y + cy * d1, 1.4f);
    }

    Path valueArc;
    valueArc.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, from, angle, true);
    if (t.glow > 0.0f)
    {
        const float hoverBoost = hovered ? 1.45f : 1.0f;
        g.setColour (accent.withAlpha ((hero ? 0.16f : 0.19f) * t.glow * hoverBoost));
        g.strokePath (valueArc, PathStrokeType (stroke + (hero ? 10.0f : 4.5f), PathStrokeType::curved, cap));
        if (hero)
        {
            g.setColour (accent.withAlpha (0.22f * t.glow * hoverBoost));
            g.strokePath (valueArc, PathStrokeType (stroke + 4.5f, PathStrokeType::curved, cap));
        }
    }
    g.setColour (hovered ? accent.brighter (0.15f) : accent);
    g.strokePath (valueArc, PathStrokeType (stroke, PathStrokeType::curved, cap));

    // Machined knob cap with crisp chamfer ring & distinct contrast
    const float bodyR = jmax (4.0f, hero ? arcR - 8.5f : arcR - 4.8f);
    auto body = Rectangle<float> (c.x - bodyR, c.y - bodyR, bodyR * 2.0f, bodyR * 2.0f);
    if (t.shadowAlpha > 0.0f || t.dark)
    {
        g.setColour (Colours::black.withAlpha (t.dark ? 0.44f : 0.14f));
        g.fillEllipse (body.translated (0.0f, hero ? 3.5f : 1.8f).expanded (0.8f));
    }
    const Colour bodyFill = t.dark ? t.card.withAlpha (t.frosted ? 0.82f : 1.0f)
                                   : t.surface2.interpolatedWith (t.card, 0.45f);
    g.setColour (bodyFill);
    g.fillEllipse (body);
    g.setGradientFill (ColourGradient (Colours::white.withAlpha (t.dark ? 0.18f : 0.65f), c.x - bodyR * 0.25f, body.getY(),
                                       Colours::black.withAlpha (t.dark ? 0.20f : 0.08f), c.x + bodyR * 0.25f, body.getBottom(), false));
    g.fillEllipse (body);
    g.setColour (hovered ? accent.withAlpha (0.82f) : t.line.withMultipliedAlpha (1.35f));
    g.drawEllipse (body, hovered ? 1.4f : 1.0f);
    if (bodyR >= 10.0f)
    {
        g.setColour (Colours::white.withAlpha (t.dark ? 0.10f : 0.42f));
        g.drawEllipse (body.reduced (0.8f), 0.8f);
    }

    if (hero)
    {
        // inner chamfered cap
        const float capR = bodyR * 0.70f;
        auto inner = Rectangle<float> (c.x - capR, c.y - capR, capR * 2.0f, capR * 2.0f);
        g.setGradientFill (ColourGradient (t.ink.withAlpha (t.dark ? 0.10f : 0.03f), c.x, inner.getY(),
                                           Colours::black.withAlpha (t.dark ? 0.26f : 0.07f), c.x, inner.getBottom(), false));
        g.fillEllipse (inner);
        g.setColour (t.line);
        g.drawEllipse (inner, 1.0f);
    }

    // modulation ring: kept strictly inside bounds and painted in high-contrast t.pump
    if (ctx.modNorm != nullptr && s.getProperties().contains ("modDest"))
    {
        const float mv = ctx.modNorm[(int) s.getProperties()["modDest"]].load();
        if (mv >= 0.0f)
        {
            const float ma = startAngle + jlimit (0.0f, 1.0f, mv) * (endAngle - startAngle);
            const float mr = hero ? arcR + 5.0f : arcR + 3.0f;
            Path modArc;
            modArc.addCentredArc (c.x, c.y, mr, mr, 0.0f, angle, ma, true);
            const auto mCol = t.pump;
            g.setColour (mCol.withAlpha (0.95f));
            g.strokePath (modArc, PathStrokeType (hero ? 2.2f : 1.6f, PathStrokeType::curved, cap));
            const float dot = hero ? 5.0f : 3.6f;
            g.fillEllipse (c.x + std::sin (ma) * mr - dot * 0.5f, c.y - std::cos (ma) * mr - dot * 0.5f, dot, dot);
        }
    }

    Path pointer;
    const float pw = hero ? 3.8f : 2.6f;
    const float pLen = hero ? bodyR * 0.44f : bodyR * 0.56f;
    pointer.addRoundedRectangle (-pw * 0.5f, -bodyR + (hero ? 4.5f : 2.5f), pw, pLen, square ? 0.0f : pw * 0.5f);
    g.setColour (hero || hovered ? accent : t.ink);
    g.fillPath (pointer, AffineTransform::rotation (angle).translated (c.x, c.y));
}

void RipLookAndFeel::drawLinearSlider (Graphics& g, int x, int y, int w, int h, float sliderPos, float minPos, float maxPos,
                                       Slider::SliderStyle style, Slider& s)
{
    if (style != Slider::LinearHorizontal)
    {
        LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, sliderPos, minPos, maxPos, style, s);
        return;
    }
    const auto& t = ctx.theme;
    auto r = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).withSizeKeepingCentre ((float) w, jmin ((float) h, 24.0f));
    const float rad = jmin (t.radius * 0.4f, 6.0f);
    g.setColour (t.input);
    g.fillRoundedRectangle (r, rad);
    const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
    const float zero = bipolar ? r.getX() + r.getWidth() * (float) ((0.0 - s.getMinimum()) / (s.getMaximum() - s.getMinimum())) : r.getX();
    const auto accent = s.findColour (Slider::rotarySliderFillColourId);
    auto fill = Rectangle<float> (jmin (zero, sliderPos), r.getY(), std::abs (sliderPos - zero), r.getHeight());
    g.setColour (accent.withAlpha (0.55f));
    g.fillRoundedRectangle (fill, rad);
    g.setColour (accent);
    g.fillRect (Rectangle<float> (sliderPos - 1.0f, r.getY(), 2.0f, r.getHeight()));
    if (bipolar)
    {
        g.setColour (t.ink.withAlpha (0.35f));
        g.fillRect (Rectangle<float> (zero - 0.5f, r.getY() + 3.0f, 1.0f, r.getHeight() - 6.0f));
    }
    g.setColour (t.line);
    g.drawRoundedRectangle (r.reduced (0.5f), rad, 1.0f);
    g.setColour (t.ink);
    g.setFont (t.font (12.5f, true));
    g.drawText (s.getTextFromValue (s.getValue()), r.reduced (10.0f, 0.0f), Justification::centredRight);
}

void RipLookAndFeel::drawToggleButton (Graphics& g, ToggleButton& b, bool highlighted, bool)
{
    const auto& t = ctx.theme;
    auto bounds = b.getLocalBounds().toFloat();
    const float d = 15.0f;
    auto led = Rectangle<float> (bounds.getX() + 3.0f, bounds.getCentreY() - d * 0.5f, d, d);
    const auto accent = b.findColour (ToggleButton::tickColourId);
    const bool on = b.getToggleState();
    const bool square = t.radius <= 0.0f;

    auto fill = [&] (Rectangle<float> r) { square ? g.fillRect (r) : g.fillEllipse (r); };
    if (on && t.glow > 0.0f)
    {
        g.setColour (accent.withAlpha (0.3f * t.glow));
        fill (led.expanded (3.5f));
    }
    g.setColour (on ? accent : t.surface2.withMultipliedAlpha (t.dark ? 1.5f : 1.0f));
    fill (led);
    g.setColour (highlighted ? t.ink : t.line.withMultipliedAlpha (1.5f));
    square ? g.drawRect (led, 1.0f) : g.drawEllipse (led, 1.0f);

    if (b.getButtonText().isNotEmpty())
    {
        g.setColour (on ? t.ink : t.muted);
        g.setFont (t.font (13.0f, true));
        g.drawText (b.getButtonText(), bounds.withTrimmedLeft (d + 9.0f), Justification::centredLeft);
    }
}

void RipLookAndFeel::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool highlighted, bool down)
{
    const auto& t = ctx.theme;
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const float rad = jmin (t.radius * 0.5f, 7.0f);
    String role = b.getProperties()["role"].toString();
    if (role.isEmpty() && b.getProperties().contains ("primary")) role = "cta";

    if (role == "tabOff")
    {
        if (highlighted || down)
        {
            g.setColour (t.surface2.withAlpha (down ? 0.9f : 0.55f));
            g.fillRoundedRectangle (r, rad);
        }
        if (b.hasKeyboardFocus (true))
        {
            g.setColour (t.info.withAlpha (0.65f));
            g.drawRoundedRectangle (r, rad, 1.0f);
        }
        return;
    }

    if (role == "tab")
    {
        g.setColour (t.surface2.withAlpha (t.dark ? 0.95f : 1.0f));
        g.fillRoundedRectangle (r, rad);
        g.setColour (t.line.interpolatedWith (t.filter(), 0.45f));
        g.drawRoundedRectangle (r, rad, 1.1f);
        const float bw = jmax (10.0f, r.getWidth() - 12.0f);
        Rectangle<float> bar (r.getCentreX() - bw * 0.5f, r.getBottom() - 3.0f, bw, 2.5f);
        if (t.glow > 0.0f)
        {
            g.setColour (t.filter().withAlpha (0.28f * t.glow));
            g.fillRoundedRectangle (bar.expanded (2.0f, 1.0f), 2.0f);
        }
        g.setColour (t.filter());
        g.fillRoundedRectangle (bar, 1.25f);
        return;
    }

    if (role == "toggle" || role == "live" || role == "armed" || role == "cta")
    {
        const Colour col = role == "live" ? t.pump : (role == "armed" ? t.rug : (role == "toggle" ? t.info : t.dump));
        if (t.glow > 0.0f && (highlighted || role == "live" || role == "armed"))
        {
            g.setColour (col.withAlpha ((role == "cta" ? 0.25f : 0.22f) * t.glow));
            g.fillRoundedRectangle (r.expanded (1.8f), rad + 1.5f);
        }
        if (role == "cta")
        {
            g.setGradientFill (ColourGradient (col.withAlpha (down ? 0.58f : (highlighted ? 0.44f : 0.34f)), 0.0f, r.getY(),
                                               col.withAlpha (down ? 0.42f : (highlighted ? 0.28f : 0.20f)), 0.0f, r.getBottom(), false));
        }
        else
        {
            g.setColour (col.withAlpha (down ? 0.42f : (highlighted ? 0.30f : 0.22f)));
        }
        g.fillRoundedRectangle (r, rad);
        g.setColour (col);
        g.drawRoundedRectangle (r, rad, 1.3f);
        return;
    }

    g.setColour (down ? t.surface2 : (highlighted ? t.input.interpolatedWith (t.surface2, 0.55f) : t.input));
    g.fillRoundedRectangle (r, rad);
    g.setColour (b.hasKeyboardFocus (true) ? t.info : (highlighted ? t.muted : t.line));
    g.drawRoundedRectangle (r, rad, b.hasKeyboardFocus (true) ? 1.4f : 1.0f);
}

void RipLookAndFeel::drawButtonText (Graphics& g, TextButton& b, bool highlighted, bool)
{
    const auto& t = ctx.theme;
    const String role = b.getProperties()["role"].toString();
    Font font = getTextButtonFont (b, b.getHeight());
    g.setFont (font);
    Colour tc = t.ink;
    if (role == "tabOff") tc = highlighted ? t.ink : t.muted;
    else if (role == "tab") tc = t.surface2.getPerceivedBrightness() > 0.6f ? t.bg : t.ink;   // keep text readable on light tab fills
    else if (! b.isEnabled()) tc = t.muted;
    g.setColour (tc.withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.55f));
    const int xIndent = jmin (6, b.getWidth() / 8);
    g.drawFittedText (b.getButtonText(), xIndent, 0, jmax (1, b.getWidth() - 2 * xIndent), b.getHeight(), Justification::centred, 1, 0.72f);
}

void RipLookAndFeel::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox& box)
{
    const auto& t = ctx.theme;
    auto r = Rectangle<float> (0.0f, 0.0f, (float) w, (float) h).reduced (0.5f);
    const float rad = jmin (t.radius * 0.5f, 7.0f);
    g.setColour (box.findColour (ComboBox::backgroundColourId));
    g.fillRoundedRectangle (r, rad);
    g.setColour (box.hasKeyboardFocus (true) ? t.info : (box.isMouseOver (true) ? t.muted : box.findColour (ComboBox::outlineColourId)));
    g.drawRoundedRectangle (r, rad, 1.0f);

    Path arrow;
    const float ax = (float) w - 10.5f, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 3.5f, ay - 2.0f, ax + 3.5f, ay - 2.0f, ax, ay + 2.8f);
    g.setColour (box.findColour (ComboBox::arrowColourId));
    g.fillPath (arrow);
}

void RipLookAndFeel::positionComboBoxText (ComboBox& box, Label& label)
{
    label.setBounds (6, 1, jmax (4, box.getWidth() - 20), box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
    label.setMinimumHorizontalScale (0.72f);
}

void RipLookAndFeel::drawPopupMenuBackground (Graphics& g, int w, int h)
{
    const auto& t = ctx.theme;
    g.fillAll (t.card.withAlpha (1.0f));
    g.setColour (t.line);
    g.drawRect (0, 0, w, h, 1);
}

//==============================================================================
// Knob
//==============================================================================
Knob::Knob (AudioProcessorValueTreeState& s, const String& id, const String& nm, bool isHero)
    : name (nm.toUpperCase()), hero (isHero)
{
    slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    slider.setMouseCursor (MouseCursor::UpDownResizeCursor);
    if (hero)
    {
        slider.setTextBoxStyle (Slider::TextBoxBelow, false, 130, 22);
        slider.getProperties().set ("hero", true);
        label.getProperties().set ("hero", true);
    }
    else
    {
        slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    }
    addAndMakeVisible (slider);

    label.setText (name, dontSendNotification);
    label.setJustificationType (Justification::centred);
    label.setMinimumHorizontalScale (0.72f);
    label.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (label);

    att = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (s, id, slider);

    auto pushPill = [this] (bool show)
    {
        if (uiCtx == nullptr) return;
        if (! show)
        {
            if (uiCtx->dragPillActive)
            {
                uiCtx->dragPillActive = false;
                if (auto* ed = findParentComponentOfClass<RipsawAudioProcessorEditor>())
                    ed->repaint();
            }
            return;
        }
        if (auto* ed = findParentComponentOfClass<RipsawAudioProcessorEditor>())
        {
            uiCtx->dragPillActive = true;
            uiCtx->dragPillText = name.toUpperCase() + "  " + slider.getTextFromValue (slider.getValue());
            uiCtx->dragPillKnobBounds = ed->getCanvasBoundsFor (*this, slider.getBounds());
            ed->repaint();
        }
    };

    if (! hero)
        slider.addMouseListener (this, false);

    slider.onValueChange = [this, pushPill]
    {
        if (! hero && showingValue) showValue (true);
        if (dragging) pushPill (true);
    };
    slider.onDragStart = [this, pushPill]
    {
        dragging = true;
        if (! hero) showValue (true);
        pushPill (true);
    };
    slider.onDragEnd = [this, pushPill]
    {
        dragging = false;
        if (! hero && ! slider.isMouseOver()) showValue (false);
        pushPill (false);
        if (onGestureEnd) onGestureEnd();
    };

    slider.getProperties().set ("tip", id);
    getProperties().set ("tip", id);
    modDest = rip::modDestIndex (id);
    if (modDest >= 0)
    {
        slider.getProperties().set ("modDest", modDest);
        slider.onInterceptLeftClick = [this] () -> bool
        {
            if (auto* ed = findParentComponentOfClass<RipsawAudioProcessorEditor>())
                return ed->interceptLearnKnob (*this);
            return false;
        };
        slider.onRightClick = [this]
        {
            if (auto* ed = findParentComponentOfClass<RipsawAudioProcessorEditor>()) ed->showKnobMenu (*this);
        };
    }
}

void Knob::mouseEnter (const MouseEvent& e) { if (! hero && e.eventComponent == &slider) showValue (true); }
void Knob::mouseExit (const MouseEvent& e)  { if (! hero && e.eventComponent == &slider && ! dragging) showValue (false); }

void Knob::showValue (bool show)
{
    showingValue = show;
    label.setText (show ? slider.getTextFromValue (slider.getValue()) : name, dontSendNotification);
    label.setColour (Label::textColourId, show ? valueColour : nameColour);
}

void Knob::setColours (Colour accent, Colour nameCol, Colour valueCol)
{
    nameColour = nameCol;
    valueColour = valueCol;
    slider.setColour (Slider::rotarySliderFillColourId, accent);
    label.setColour (Label::textColourId, showingValue ? valueColour : nameColour);
}

bool Knob::isInterestedInDragSource (const SourceDetails& d)
{
    return modDest >= 0 && d.description.toString().startsWith ("modsrc:");
}

void Knob::itemDropped (const SourceDetails& d)
{
    dropHover = false;
    repaint();
    const int src = d.description.toString().fromFirstOccurrenceOf (":", false, false).getIntValue();
    if (auto* ed = findParentComponentOfClass<RipsawAudioProcessorEditor>()) ed->addModRoute (src, modDest);
}

void Knob::paintOverChildren (Graphics& g)
{
    const Colour pump = uiCtx != nullptr ? uiCtx->theme.pump : Colour (0xff6cffc0);
    if (hasModRoute)
    {
        const float px = jmin ((float) getWidth() - 6.0f, (float) slider.getRight() - 4.0f);
        g.setColour (pump);
        g.fillEllipse (px, 2.0f, 4.5f, 4.5f);
    }

    const bool dragAll = uiCtx != nullptr && uiCtx->draggingMod && modDest >= 0;
    const bool learnAll = uiCtx != nullptr && uiCtx->learnBank >= 0 && modDest >= 0;
    if (! dropHover && ! dragAll && ! learnAll) return;

    const auto r = slider.getBounds().toFloat();
    const float s = jmin (r.getWidth(), r.getHeight()) - 2.0f;
    const auto circle = r.withSizeKeepingCentre (s, s);
    if (dropHover)
    {
        g.setColour (pump.withAlpha (0.22f));
        g.fillEllipse (circle);
        g.setColour (pump);
        g.drawEllipse (circle, 2.0f);
    }
    else if (learnAll)
    {
        const Colour rug = uiCtx != nullptr ? uiCtx->theme.rug : Colour (0xffffd27a);
        g.setColour (rug.withAlpha (0.65f));
        g.drawEllipse (circle, 1.6f);
    }
    else
    {
        g.setColour (pump.withAlpha (0.42f));
        g.drawEllipse (circle, 1.3f);
    }
}

void Knob::resized()
{
    auto b = getLocalBounds();
    if (sideLabel)
    {
        slider.setBounds (b.removeFromLeft (b.getHeight()));
        label.setJustificationType (Justification::centredLeft);
        label.setBounds (b.withTrimmedLeft (4));
    }
    else if (hero)
    {
        label.setBounds (b.removeFromTop (20));
        slider.setBounds (b);
    }
    else
    {
        label.setBounds (b.removeFromBottom (17));
        slider.setBounds (b.reduced (1, 0));
    }
}

//==============================================================================
// Module panel
//==============================================================================
ModulePanel::ModulePanel (UiContext& c, AudioProcessorValueTreeState& s, const String& t, AccentFn fn, const String& powerId)
    : ctx (c), state (s), title (t), accentFn (fn)
{
    if (powerId.isNotEmpty())
    {
        hasPower = true;
        power.getProperties().set ("tip", powerId);
        addAndMakeVisible (power);
        powerAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (s, powerId, power);
        power.onStateChange = [this] { updateEnabled(); };
        getProperties().set ("tip", powerId);
    }
}

void ModulePanel::setHero (const String& id, const String& name)
{
    hero = std::make_unique<Knob> (state, id, name, true);
    hero->uiCtx = &ctx;
    addAndMakeVisible (*hero);
}

void ModulePanel::addKnob (const String& id, const String& name)
{
    auto* k = knobs.add (new Knob (state, id, name, false));
    k->uiCtx = &ctx;
    addAndMakeVisible (k);
}

void ModulePanel::addChoice (const String& id, int width)
{
    auto* box = choices.add (new ComboBox());
    if (auto* p = dynamic_cast<AudioParameterChoice*> (state.getParameter (id)))
        box->addItemList (p->choices, 1);
    box->getProperties().set ("tip", id);
    addAndMakeVisible (box);
    choiceAtts.add (new AudioProcessorValueTreeState::ComboBoxAttachment (state, id, *box));
    headerItems.push_back ({ box, width });
}

void ModulePanel::addToggle (const String& id, const String& text, int width)
{
    auto* b = toggles.add (new ToggleButton (text));
    b->getProperties().set ("tip", id);
    addAndMakeVisible (b);
    toggleAtts.add (new AudioProcessorValueTreeState::ButtonAttachment (state, id, *b));
    headerItems.push_back ({ b, width });
}

void ModulePanel::addButton (const String& text, int width, std::function<void()> onClick, const String& tipId, bool primary)
{
    auto* b = buttons.add (new TextButton (text));
    b->onClick = std::move (onClick);
    b->getProperties().set ("tip", tipId);
    if (primary) b->getProperties().set ("role", "cta");
    addAndMakeVisible (b);
    headerItems.push_back ({ b, width });
}

void ModulePanel::refreshTheme()
{
    updateEnabled();
}

void ModulePanel::setMasterDimmed (bool dimmed)
{
    if (masterDimmed == dimmed) return;
    masterDimmed = dimmed;
    updateEnabled();
}

void ModulePanel::updateEnabled()
{
    const bool active = (! hasPower || power.getToggleState()) && ! masterDimmed;
    const auto a = accent();
    const auto knobAcc = active ? a : a.withMultipliedSaturation (0.12f).withAlpha (0.55f);
    power.setColour (ToggleButton::tickColourId, a);
    for (auto* b : toggles) b->setColour (ToggleButton::tickColourId, active ? a : knobAcc);
    if (hero) hero->setColours (knobAcc, active ? ctx.theme.label() : ctx.theme.muted, ctx.theme.ink);
    for (auto* k : knobs) k->setColours (knobAcc, active ? ctx.theme.label() : ctx.theme.muted, ctx.theme.ink);

    const float alpha = active ? 1.0f : 0.44f;
    if (hero) hero->setAlpha (alpha);
    for (auto* k : knobs) k->setAlpha (alpha);
    for (auto& item : headerItems) item.comp->setAlpha (alpha);
    if (visual != nullptr) visual->setAlpha (alpha);
    repaint();
}

void ModulePanel::paint (Graphics& g)
{
    const auto& t = ctx.theme;
    const auto a = accent();
    const bool on = (! hasPower || power.getToggleState()) && ! masterDimmed;
    auto r = getLocalBounds().toFloat().reduced (0.5f);

    Path shape;
    shape.addRoundedRectangle (r, t.radius);

    if (t.frosted && ctx.frosted.isValid())
    {
        Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (shape);
        const auto pos = getBoundsInParent().toFloat() / (float) UiContext::frostScale;
        g.setImageResamplingQuality (Graphics::highResamplingQuality);
        g.drawImage (ctx.frosted, 0, 0, getWidth(), getHeight(),
                     roundToInt (pos.getX()), roundToInt (pos.getY()),
                     roundToInt (pos.getWidth()), roundToInt (pos.getHeight()));
        g.setColour (Colour (6, 10, 28).withAlpha (0.44f));
        g.fillPath (shape);
    }
    else
    {
        g.setColour (t.card);
        g.fillPath (shape);
    }

    g.setColour (t.surface);
    g.fillPath (shape);

    if (t.frosted)
    {
        g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.08f), 0.0f, 0.0f,
                                           Colours::white.withAlpha (0.0f), 0.0f, (float) getHeight() * 0.42f, false));
        g.fillPath (shape);
    }

    // soft accent wash from the top of active modules
    if (on && t.glow > 0.0f && hasPower)
    {
        Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (shape);
        g.setGradientFill (ColourGradient (a.withAlpha (0.11f * t.glow), (float) getWidth() * 0.5f, 0.0f,
                                           a.withAlpha (0.0f), (float) getWidth() * 0.5f, (float) getHeight() * 0.5f, false));
        g.fillRect (getLocalBounds());
    }

    if (t.dark && t.radius > 0.0f)
    {
        g.setColour (Colours::white.withAlpha (t.frosted ? 0.20f : 0.05f));
        g.drawHorizontalLine (1, r.getX() + t.radius, r.getRight() - t.radius);
    }

    g.setColour (on ? t.line.interpolatedWith (a, t.frosted ? 0.25f : 0.35f) : t.line.withMultipliedAlpha (0.7f));
    g.strokePath (shape, PathStrokeType (1.0f));

    // Left vertical accent pip + clamped title (never collides with right header items)
    const int railX = hasPower ? 35 : 10;
    const int tx = hasPower ? 43 : 18;
    int titleRight = getWidth() - (chainIndex > 0 ? 28 : 10);
    if (layout != Layout::Row)
        for (const auto& item : headerItems)
            if (item.comp != nullptr && item.comp->getY() < 40)
                titleRight = jmin (titleRight, item.comp->getX() - 6);

    g.setColour (on ? a.withAlpha (0.95f) : t.muted.withAlpha (0.35f));
    g.fillRoundedRectangle ((float) railX, 15.0f, 3.0f, 16.0f, t.radius <= 0.0f ? 0.0f : 1.5f);

    const String head = t.uppercaseHeads ? "> " + title : title;
    g.setColour (on ? t.ink : t.muted);
    g.setFont (t.font (14.5f, true, true));
    if (titleRight > tx + 16)
        g.drawFittedText (head, tx, 9, titleRight - tx, 28, Justification::centredLeft, 1, 0.72f);

    if (chainIndex > 0)
    {
        g.setColour (on ? t.faint : t.faint.withAlpha (0.5f));
        g.setFont (t.monoFont (10.5f, true));
        g.drawText (String (chainIndex).paddedLeft ('0', 2), getWidth() - 28, 10, 20, 24, Justification::centredRight);
    }

    if (layout != Layout::Row)
    {
        g.setColour (t.line.withMultipliedAlpha (0.45f));
        g.drawHorizontalLine (39, r.getX() + 10.0f, r.getRight() - 10.0f);
    }
}

void ModulePanel::resized()
{
    const bool cmp = ctx.theme.compactDensity;
    if (layout == Layout::Row)
    {
        // [ on/off + name, controls ] [ waveform ] [ knobs ... ]
        auto r = getLocalBounds().reduced (cmp ? 7 : 10, cmp ? 4 : 6);
        auto leftCol = r.removeFromLeft (158);
        auto top = leftCol.removeFromTop (30);
        if (hasPower) power.setBounds (top.removeFromLeft (28));
        leftCol.removeFromTop (4);
        auto items = leftCol.removeFromTop (24);
        for (auto& item : headerItems)
        {
            if (items.getWidth() < item.width && leftCol.getHeight() >= 28)
            {
                leftCol.removeFromTop (4);
                items = leftCol.removeFromTop (24);
            }
            item.comp->setBounds (items.removeFromLeft (jmin (item.width, items.getWidth())));
            items.removeFromLeft (5);
        }
        r.removeFromLeft (cmp ? 8 : 10);
        if (visual != nullptr)
        {
            visual->setBounds (r.removeFromLeft (jmin (270, r.getWidth() * 3 / 10)).reduced (0, 2));
            r.removeFromLeft (cmp ? 10 : 14);
        }
        const int n = knobs.size();
        if (n > 0)
        {
            const int cw = jmin (124, r.getWidth() / n);
            for (int i = 0; i < n; ++i)
                knobs[i]->setBounds (r.getX() + i * cw, r.getY(), cw, r.getHeight());
        }
        return;
    }

    auto b = getLocalBounds().reduced (cmp ? 7 : 10, cmp ? 5 : 8);
    auto header = b.removeFromTop (30);
    if (hasPower) power.setBounds (header.removeFromLeft (28));

    if (layout == Layout::Rack)
    {
        // header: title on the left, controls packed to the right
        for (auto it = headerItems.rbegin(); it != headerItems.rend(); ++it)
        {
            it->comp->setBounds (header.removeFromRight (it->width).withSizeKeepingCentre (it->width, 24));
            header.removeFromRight (cmp ? 3 : 5);
        }
        b.removeFromTop (cmp ? 5 : 8);

        const int n = knobs.size();
        if (n > 0)
        {
            const int rows = jmax (1, rackRows);
            const int cols = (n + rows - 1) / rows;
            const int rowH = visual != nullptr
                                 ? (rows >= 2 ? jmin (78, jmax (62, (b.getHeight() - 62) / rows)) : jmin (84, b.getHeight() / 2))
                                 : b.getHeight() / rows;
            auto ka = b.removeFromBottom (rowH * rows);
            const int cw = ka.getWidth() / cols;
            for (int i = 0; i < n; ++i)
                knobs[i]->setBounds (ka.getX() + (i % cols) * cw, ka.getY() + (i / cols) * rowH, cw, rowH);
            b.removeFromBottom (6);
        }
        if (visual != nullptr) visual->setBounds (b);
        return;
    }

    // ---- Strip: smart header / controls / display / hero / adaptive small-knob grid
    b.removeFromTop (6);
    if (! headerItems.empty() || visual != nullptr)
    {
        if (headerItems.empty())
        {
            auto disp = b.removeFromTop (jmin (56, b.getHeight() / 6));
            if (visual != nullptr) visual->setBounds (disp);
            b.removeFromTop (6);
        }
        else
        {
            auto rowA = b.removeFromTop (25);
            b.removeFromTop (5);
            int total = 0;
            for (auto& item : headerItems) total += item.width;
            const int gaps = 5 * ((int) headerItems.size() - 1);
            if (visual == nullptr && headerItems.size() > 2 && total + gaps > rowA.getWidth())
            {
                auto rowB = b.removeFromTop (25);
                b.removeFromTop (5);
                const size_t split = (headerItems.size() + 1) / 2;
                auto layoutSubRow = [&] (Rectangle<int> row, size_t lo, size_t hi)
                {
                    int subTotal = 0;
                    for (size_t i = lo; i < hi; ++i) subTotal += headerItems[i].width;
                    const int subGaps = 5 * jmax (0, (int) (hi - lo) - 1);
                    for (size_t i = lo; i < hi; ++i)
                    {
                        const int w = (i + 1 == hi) ? row.getWidth() : (row.getWidth() - subGaps) * headerItems[i].width / jmax (1, subTotal);
                        headerItems[i].comp->setBounds (row.removeFromLeft (w));
                        row.removeFromLeft (5);
                    }
                };
                layoutSubRow (rowA, 0, split);
                layoutSubRow (rowB, split, headerItems.size());
            }
            else
            {
                auto row = rowA;
                for (size_t i = 0; i < headerItems.size(); ++i)
                {
                    const int w = i + 1 == headerItems.size() ? row.getWidth()
                                                              : (rowA.getWidth() - gaps) * headerItems[i].width / jmax (1, total);
                    headerItems[i].comp->setBounds (row.removeFromLeft (w));
                    row.removeFromLeft (5);
                }
                if (visual != nullptr)
                {
                    auto rowB = b.removeFromTop (knobs.size() <= 4 ? 44 : 36);
                    b.removeFromTop (5);
                    visual->setBounds (rowB);
                }
            }
        }
    }

    const int n = knobs.size();
    if (n > 0)
    {
        const int cols = n <= 4 ? 2 : 3;
        const int rows = (n + cols - 1) / cols;
        const int gridH = rows == 1 ? 84 : (rows == 2 ? 148 : 186);
        auto grid = b.removeFromBottom (jmin (gridH, b.getHeight() * 55 / 100));
        b.removeFromBottom (4);
        const int cw = grid.getWidth() / cols, chh = grid.getHeight() / rows;
        for (int i = 0; i < n; ++i)
            knobs[i]->setBounds (grid.getX() + (i % cols) * cw, grid.getY() + (i / cols) * chh, cw, chh);
    }
    if (hero) hero->setBounds (b);
}

//==============================================================================
// Visuals
//==============================================================================
namespace
{
void drawWell (Graphics& g, Rectangle<float> r, const Theme& t)
{
    const float rad = jmin (t.radius * 0.5f, 7.0f);
    g.setColour (t.input);
    g.fillRoundedRectangle (r, rad);
    {
        Graphics::ScopedSaveState save (g);
        Path p;
        p.addRoundedRectangle (r, rad);
        g.reduceClipRegion (p);
        g.setGradientFill (ColourGradient (Colours::black.withAlpha (t.dark ? 0.28f : 0.08f), 0.0f, r.getY(),
                                           Colours::transparentBlack, 0.0f, r.getY() + 6.0f, false));
        g.fillRect (r.withHeight (6.0f));
    }
    g.setColour (t.line);
    g.drawRoundedRectangle (r.reduced (0.5f), rad, 1.0f);
}

float param (RipsawAudioProcessor& p, const char* id) { return p.apvts.getRawParameterValue (id)->load(); }

ColourGradient spectrumGradient (const Theme& t, float x0, float x1, float alpha)
{
    ColourGradient grad (t.dump.withAlpha (alpha), x0, 0.0f, t.holoPurple.withAlpha (alpha), x1, 0.0f, false);
    grad.addColour (0.28, t.rug.withAlpha (alpha));
    grad.addColour (0.52, t.pump.withAlpha (alpha));
    grad.addColour (0.78, t.holoCyan.withAlpha (alpha));
    return grad;
}

//------------------------------------------------------------------------------
// Liquid scope: a ripple-tank simulation that the audio disturbs, with the
// waveform of the last two beats floating on top.
//  - every transient throws a drop into the tank
//  - LFO 1 drags a "stirrer" left and right
//  - the waveform itself pushes the surface along the bottom edge
struct ScopeView : Visual
{
    static constexpr int GW = 112, GH = 44;

    ScopeView (UiContext& c, RipsawAudioProcessor& p)
        : Visual (c, p), cur ((size_t) (GW * GH), 0.0f), prev (cur), next (cur), img (Image::RGB, GW, GH, true) {}

    void drop (int cx, int cy, float amount)
    {
        for (int dy = -2; dy <= 2; ++dy)
            for (int dx = -2; dx <= 2; ++dx)
            {
                const int x = cx + dx, y = cy + dy;
                if (x < 1 || y < 1 || x >= GW - 1 || y >= GH - 1) continue;
                cur[(size_t) (y * GW + x)] += amount * std::exp (-0.5f * (float) (dx * dx + dy * dy));
            }
    }

    void tick() override
    {
        const float peak = jmin (1.0f, jmax (proc.uiOutPeak[0].load(), proc.uiOutPeak[1].load()));
        level += 0.3f * (peak - level);

        // transients throw drops in
        if (peak > avg * 1.5f + 0.04f)
            drop (2 + rnd.nextInt (GW - 4), 2 + rnd.nextInt (GH - 4), 1.8f * peak);
        avg = avg * 0.85f + peak * 0.15f;

        // LFO 1 stirs the tank
        drop ((int) ((0.5f + 0.44f * jlimit (-1.0f, 1.0f, proc.uiLfoValue.load())) * (float) (GW - 1)), GH / 2, 0.4f * level);

        // the audio itself drives the surface along the bottom
        const int mask = RipsawAudioProcessor::vizSize - 1;
        const int w = proc.vizWrite.load (std::memory_order_relaxed);
        for (int x = 1; x < GW - 1; ++x)
            cur[(size_t) ((GH - 3) * GW + x)] += 0.22f * proc.vizBuffer[(size_t) ((w - (GW - x) * 48) & mask)];

        // 2D wave equation, two steps per frame
        for (int stepN = 0; stepN < 2; ++stepN)
        {
            for (int y = 1; y < GH - 1; ++y)
                for (int x = 1; x < GW - 1; ++x)
                {
                    const auto i = (size_t) (y * GW + x);
                    const float lap = cur[i - 1] + cur[i + 1] + cur[i - (size_t) GW] + cur[i + (size_t) GW] - 4.0f * cur[i];
                    next[i] = (2.0f * cur[i] - prev[i] + 0.22f * lap) * 0.986f;
                }
            std::swap (prev, cur);
            std::swap (cur, next);
        }

        render();
        repaint();
    }

    void render()
    {
        const auto& t = ctx.theme;
        const auto grad = spectrumGradient (t, 0.0f, 1.0f, 1.0f);
        std::array<Colour, GW> column;
        for (int x = 0; x < GW; ++x)
            column[(size_t) x] = grad.getColourAtPosition ((double) x / (double) (GW - 1));
        const Colour deep = t.dark ? t.bg.darker (0.3f) : t.bg;

        Image::BitmapData bd (img, Image::BitmapData::writeOnly);
        for (int y = 0; y < GH; ++y)
            for (int x = 0; x < GW; ++x)
            {
                const int xc = jlimit (1, GW - 2, x), yc = jlimit (1, GH - 2, y);
                const auto i = (size_t) (yc * GW + xc);
                const float v = cur[i];
                const float sx = cur[i + 1] - cur[i - 1], sy = cur[i + (size_t) GW] - cur[i - (size_t) GW];
                const float body = jlimit (0.0f, 1.0f, 0.14f + std::abs (v) * 0.85f + level * 0.18f);
                float spec = jlimit (0.0f, 1.0f, (sx - sy) * 2.4f);
                spec *= spec;
                const float shade = jlimit (0.0f, 1.0f, (sy - sx) * 1.6f);
                auto col = deep.interpolatedWith (column[(size_t) x], body)
                               .interpolatedWith (Colours::black, shade * (t.dark ? 0.45f : 0.2f))
                               .interpolatedWith (Colours::white, spec * 0.75f);
                bd.setPixelColour (x, y, col);
            }
    }

    void paint (Graphics& g) override
    {
        const auto& t = ctx.theme;
        auto r = getLocalBounds().toFloat();
        const float rad = jmin (t.radius * 0.5f, 8.0f);
        Path clip;
        clip.addRoundedRectangle (r, rad);
        {
            Graphics::ScopedSaveState save (g);
            g.reduceClipRegion (clip);
            g.setImageResamplingQuality (Graphics::highResamplingQuality);
            g.drawImage (img, r);
        }
        g.setColour (t.line);
        g.drawRoundedRectangle (r.reduced (0.5f), rad, 1.0f);

        auto plot = r.reduced (6.0f, 8.0f);
        const double sr = proc.uiSampleRate.load(), bpm = jmax (30.0, proc.uiBpm.load());
        const int mask = RipsawAudioProcessor::vizSize - 1;
        const int count = jlimit (2048, RipsawAudioProcessor::vizSize - 256, (int) (sr * 120.0 / bpm));
        const int w = proc.vizWrite.load (std::memory_order_relaxed);
        const int cols = jmax (8, (int) plot.getWidth());
        const float mid = plot.getCentreY(), half = plot.getHeight() * 0.5f;

        std::vector<float> hi ((size_t) cols), lo ((size_t) cols);
        for (int cx = 0; cx < cols; ++cx)
        {
            const int i0 = (int) ((int64) cx * count / cols), i1 = (int) ((int64) (cx + 1) * count / cols);
            const int stride = jmax (1, (i1 - i0) / 32);
            float mn = 1.0f, mx = -1.0f;
            for (int i = i0; i < i1; i += stride)
            {
                const float v = proc.vizBuffer[(size_t) ((w - count + i) & mask)];
                mn = jmin (mn, v);
                mx = jmax (mx, v);
            }
            if (mn > mx) mn = mx = 0.0f;
            hi[(size_t) cx] = mid - jlimit (-1.0f, 1.0f, mx) * half;
            lo[(size_t) cx] = mid - jlimit (-1.0f, 1.0f, mn) * half;
        }

        Path body;
        body.startNewSubPath (plot.getX(), hi[0]);
        for (int cx = 1; cx < cols; ++cx) body.lineTo (plot.getX() + (float) cx, hi[(size_t) cx]);
        for (int cx = cols; --cx >= 0;) body.lineTo (plot.getX() + (float) cx, lo[(size_t) cx] + 1.2f);
        body.closeSubPath();

        g.setColour ((t.dark ? Colours::black : Colours::white).withAlpha (0.25f));
        g.strokePath (body, PathStrokeType (3.0f));
        g.setColour (t.dark ? Colours::white.withAlpha (0.88f) : t.ink.withAlpha (0.85f));
        g.fillPath (body);

        g.setColour (t.dark ? Colours::white.withAlpha (0.7f) : t.ink.withAlpha (0.7f));
        g.setFont (t.font (11.5f, true));
        g.drawText ("2 BEATS", plot.reduced (4.0f, 0.0f).toNearestInt(), Justification::topRight);
    }

    std::vector<float> cur, prev, next;
    Image img;
    Random rnd;
    float avg = 0.0f, level = 0.0f;
};

//------------------------------------------------------------------------------
// Log spectrum with the wobble filter's live response drawn over it
struct SpectrumView : Visual
{
    static constexpr int order = 12, N = 1 << order, points = 150;

    SpectrumView (UiContext& c, RipsawAudioProcessor& p) : Visual (c, p)
    {
        for (int i = 0; i < N; ++i)
            window[(size_t) i] = 0.5f - 0.5f * std::cos (MathConstants<float>::twoPi * (float) i / (float) (N - 1));
    }

    static float xToFreq (float norm) { return 20.0f * std::pow (1000.0f, norm); }
    static float freqToX (float f) { return std::log (f / 20.0f) / std::log (1000.0f); }

    void tick() override
    {
        const int mask = RipsawAudioProcessor::vizSize - 1;
        const int w = proc.vizWrite.load (std::memory_order_relaxed);
        for (int i = 0; i < N; ++i)
            data[(size_t) i] = proc.vizBuffer[(size_t) ((w - N + i) & mask)] * window[(size_t) i];
        std::fill (data.begin() + N, data.end(), 0.0f);
        fft.performFrequencyOnlyForwardTransform (data.data());

        const float sr = (float) proc.uiSampleRate.load();
        for (int pt = 0; pt < points; ++pt)
        {
            const float f = xToFreq ((float) pt / (float) (points - 1));
            const float fNext = xToFreq ((float) (pt + 1) / (float) (points - 1));
            const float bin = f * (float) N / sr;
            const int b0 = jlimit (1, N / 2 - 2, (int) bin);
            const int b1 = jlimit (b0 + 1, N / 2 - 1, (int) (fNext * (float) N / sr));
            float mag;
            if (b1 - b0 <= 1)
            {
                const float fr = jlimit (0.0f, 1.0f, bin - (float) b0);
                mag = data[(size_t) b0] + fr * (data[(size_t) b0 + 1] - data[(size_t) b0]);
            }
            else
            {
                mag = 0.0f;
                for (int b = b0; b < b1; ++b) mag = jmax (mag, data[(size_t) b]);
            }
            const float db = Decibels::gainToDecibels (mag / ((float) N * 0.25f), -120.0f) + 3.0f * std::log2 (f / 1000.0f);
            const float target = jlimit (0.0f, 1.0f, jmap (db, -72.0f, 6.0f, 0.0f, 1.0f));
            auto& s = smooth[(size_t) pt];
            s = target > s ? s + 0.6f * (target - s) : s + 0.14f * (target - s);
        }
        repaint();
    }

    void paint (Graphics& g) override
    {
        const auto& t = ctx.theme;
        auto r = getLocalBounds().toFloat();
        drawWell (g, r, t);
        auto plot = r.reduced (6.0f, 6.0f);
        plot.removeFromBottom (16.0f);

        // frequency grid
        g.setFont (t.font (11.5f, true));
        static const std::array<std::pair<float, const char*>, 6> marks { {
            { 50.0f, "50" }, { 100.0f, "100" }, { 500.0f, "500" }, { 1000.0f, "1k" }, { 5000.0f, "5k" }, { 10000.0f, "10k" } } };
        for (const auto& [f, name] : marks)
        {
            const float x = plot.getX() + freqToX (f) * plot.getWidth();
            g.setColour (t.ink.withAlpha (0.08f));
            g.drawVerticalLine (roundToInt (x), plot.getY(), plot.getBottom());
            g.setColour (t.muted);
            g.drawText (name, Rectangle<float> (x - 20.0f, plot.getBottom() + 1.0f, 40.0f, 15.0f), Justification::centred);
        }

        Path line;
        for (int pt = 0; pt < points; ++pt)
        {
            const float x = plot.getX() + plot.getWidth() * (float) pt / (float) (points - 1);
            const float y = plot.getBottom() - smooth[(size_t) pt] * plot.getHeight();
            if (pt == 0) line.startNewSubPath (x, y);
            else line.lineTo (x, y);
        }
        Path fill (line);
        fill.lineTo (plot.getRight(), plot.getBottom());
        fill.lineTo (plot.getX(), plot.getBottom());
        fill.closeSubPath();

        {
            Graphics::ScopedSaveState save (g);
            g.reduceClipRegion (fill);
            g.setGradientFill (spectrumGradient (t, plot.getX(), plot.getRight(), 0.5f));
            g.fillRect (plot);
            g.setGradientFill (ColourGradient (t.input.withAlpha (0.0f), 0.0f, plot.getY(),
                                               t.bg.withAlpha (0.75f), 0.0f, plot.getBottom(), false));
            g.fillRect (plot);
        }
        g.setGradientFill (spectrumGradient (t, plot.getX(), plot.getRight(), 1.0f));
        g.strokePath (line, PathStrokeType (1.8f, PathStrokeType::curved));

        // sub keeper marker
        if (param (proc, "subOn") > 0.5f)
        {
            const float x = plot.getX() + freqToX (param (proc, "subFreq")) * plot.getWidth();
            g.setColour (t.ink.withAlpha (0.12f));
            g.fillRect (Rectangle<float> (plot.getX(), plot.getY(), x - plot.getX(), plot.getHeight()));
            g.setColour (t.ink.withAlpha (0.7f));
            g.drawVerticalLine (roundToInt (x), plot.getY(), plot.getBottom());
            g.drawText ("CLEAN SUB", Rectangle<float> (plot.getX() + 6.0f, plot.getY() + 2.0f, 90.0f, 14.0f), Justification::centredLeft);
        }

        // live wobble filter response
        if (param (proc, "filtOn") > 0.5f)
        {
            const int type = (int) param (proc, "filtType");
            const float q = 0.5f * std::pow (40.0f, param (proc, "filtReso"));
            const float fc = proc.uiCutoff.load();
            Path curve;
            for (int pt = 0; pt <= 120; ++pt)
            {
                const float norm = (float) pt / 120.0f;
                const float db = Decibels::gainToDecibels (rip::svfMagnitude (xToFreq (norm), fc, q, type), -80.0f);
                const float y = jlimit (plot.getY() - 4.0f, plot.getBottom() + 4.0f,
                                        jmap (db, -42.0f, 30.0f, plot.getBottom(), plot.getY()));
                const float x = plot.getX() + norm * plot.getWidth();
                if (pt == 0) curve.startNewSubPath (x, y);
                else curve.lineTo (x, y);
            }
            Graphics::ScopedSaveState save (g);
            g.reduceClipRegion (plot.toNearestInt());
            const auto col = t.filter();
            if (t.glow > 0.0f)
            {
                g.setColour (col.withAlpha (0.25f * t.glow));
                g.strokePath (curve, PathStrokeType (7.0f, PathStrokeType::curved));
            }
            g.setColour (t.dark ? Colours::white.interpolatedWith (col, 0.35f) : col);
            g.strokePath (curve, PathStrokeType (2.2f, PathStrokeType::curved));
        }
    }

    dsp::FFT fft { order };
    std::array<float, N> window {};
    std::array<float, 2 * N> data {};
    std::array<float, points> smooth {};
};

//------------------------------------------------------------------------------
// LFO shape with live playhead, current rate and the wub pattern slots
struct LfoView : Visual
{
    void initInteractive() { setInterceptsMouseClicks (true, false); }
    LfoView (UiContext& c, RipsawAudioProcessor& p) : Visual (c, p) { initInteractive(); }

    Rectangle<float> plotRect() const
    {
        const int pattern = (int) param (proc, "lfoPattern");
        auto area = getLocalBounds().toFloat().reduced (8.0f, 6.0f);
        area.removeFromTop (20.0f);
        if (pattern > 0) area.removeFromBottom (28.0f);
        return area.reduced (0.0f, 4.0f);
    }

    void mouseDown (const MouseEvent& e) override
    {
        dragPt = -1;
        if ((int) param (proc, "lfoShape") != rip::CustomLfo)
        {
            if (auto* prm = proc.apvts.getParameter ("lfoShape"))
                prm->setValueNotifyingHost (prm->convertTo0to1 ((float) rip::CustomLfo));
        }
        const auto pl = plotRect();
        const auto c = proc.getCustomLfo();
        float bestD = 16.0f;
        for (int i = 0; i < rip::CustomLfoCurve::kPoints; ++i)
        {
            const float px = pl.getX() + c.pts[(size_t) i].x * pl.getWidth();
            const float py = pl.getCentreY() - c.pts[(size_t) i].y * pl.getHeight() * 0.5f;
            const float d = e.position.getDistanceFrom ({ px, py });
            if (d < bestD) { bestD = d; dragPt = i; }
        }
    }

    void mouseDrag (const MouseEvent& e) override
    {
        if (dragPt < 0) return;
        const auto pl = plotRect();
        auto c = proc.getCustomLfo();
        const float y = jlimit (-1.0f, 1.0f, (pl.getCentreY() - e.position.y) / jmax (1.0f, pl.getHeight() * 0.5f));
        float x = jlimit (0.0f, 1.0f, (e.position.x - pl.getX()) / jmax (1.0f, pl.getWidth()));
        if (dragPt == 0) x = 0.0f;
        else if (dragPt == rip::CustomLfoCurve::kPoints - 1) x = 1.0f;
        else x = jlimit (c.pts[(size_t) (dragPt - 1)].x + 0.015f, c.pts[(size_t) (dragPt + 1)].x - 0.015f, x);
        c.pts[(size_t) dragPt] = { x, y };
        proc.setCustomLfo (c);
        repaint();
    }

    void mouseUp (const MouseEvent&) override
    {
        if (dragPt >= 0) proc.pushUndoSnapshot ("Custom LFO", true);
        dragPt = -1;
    }

    void mouseDoubleClick (const MouseEvent&) override
    {
        if ((int) param (proc, "lfoShape") == rip::CustomLfo)
        {
            rip::CustomLfoCurve c;
            c.resetDefault();
            proc.setCustomLfo (c);
            proc.pushUndoSnapshot ("Reset Custom LFO", false);
            repaint();
        }
    }

    void paint (Graphics& g) override
    {
        const auto& t = ctx.theme;
        auto r = getLocalBounds().toFloat();
        drawWell (g, r, t);

        const int shape = (int) param (proc, "lfoShape");
        const int pattern = (int) param (proc, "lfoPattern");
        const float depth = param (proc, "lfoDepth");
        const float skewExp = std::exp2 (-1.6f * param (proc, "lfoSkew"));
        const auto col = t.lfo();

        auto area = r.reduced (8.0f, 6.0f);
        auto top = area.removeFromTop (20.0f);
        Rectangle<float> slots;
        if (pattern > 0) { slots = area.removeFromBottom (24.0f); area.removeFromBottom (4.0f); }
        auto plot = area.reduced (0.0f, 4.0f);

        g.setColour (t.muted);
        g.setFont (t.font (11.5f, true));
        g.drawText (shape == rip::CustomLfo ? "MSEG" : "RATE", top, Justification::centredLeft);
        g.setColour (t.ink);
        g.setFont (t.font (16.0f, true));
        g.drawText (rip::kLfoRateNames[(size_t) jlimit (0, 8, proc.uiLfoRateIdx.load())], top, Justification::centredRight);

        g.setColour (t.ink.withAlpha (0.1f));
        g.drawHorizontalLine (roundToInt (plot.getCentreY()), plot.getX(), plot.getRight());

        auto yFor = [&] (float v) { return plot.getCentreY() - v * plot.getHeight() * 0.5f; };
        static const float sh[8] { 0.6f, -0.3f, 0.9f, -0.8f, 0.1f, -0.5f, 0.4f, -0.1f };
        const auto custom = shape == rip::CustomLfo ? proc.getCustomLfo() : rip::CustomLfoCurve {};

        Path curve;
        constexpr int pts = 180;
        for (int i = 0; i <= pts; ++i)
        {
            const float ph = jmin ((float) i / (float) pts, 0.9999f);
            const float wp = std::pow (ph, skewExp);
            const float raw = shape == rip::CustomLfo ? custom.eval (wp) : rip::lfoValue (wp, shape, sh[jmin (7, (int) (ph * 8.0f))]);
            const float v = depth * raw;
            const float x = plot.getX() + ph * plot.getWidth();
            if (i == 0) curve.startNewSubPath (x, yFor (v));
            else curve.lineTo (x, yFor (v));
        }
        Path fill (curve);
        fill.lineTo (plot.getRight(), plot.getCentreY());
        fill.lineTo (plot.getX(), plot.getCentreY());
        fill.closeSubPath();
        g.setColour (col.withAlpha (0.14f));
        g.fillPath (fill);
        if (t.glow > 0.0f)
        {
            g.setColour (col.withAlpha (0.25f * t.glow));
            g.strokePath (curve, PathStrokeType (7.0f, PathStrokeType::curved));
        }
        g.setColour (col);
        g.strokePath (curve, PathStrokeType (2.4f, PathStrokeType::curved));

        if (shape == rip::CustomLfo)
        {
            for (int i = 0; i < rip::CustomLfoCurve::kPoints; ++i)
            {
                const float px = plot.getX() + custom.pts[(size_t) i].x * plot.getWidth();
                const float py = yFor (custom.pts[(size_t) i].y);
                g.setColour (dragPt == i ? t.pump : t.ink);
                g.fillEllipse (px - 3.5f, py - 3.5f, 7.0f, 7.0f);
                g.setColour (col);
                g.drawEllipse (px - 3.5f, py - 3.5f, 7.0f, 7.0f, 1.3f);
            }
        }

        // playhead uses the real (smoothed, chaos-affected) LFO value
        const float phase = proc.uiLfoPhase.load();
        const float px = plot.getX() + phase * plot.getWidth();
        const float py = yFor (jlimit (-1.0f, 1.0f, proc.uiLfoValue.load()));
        g.setColour (t.ink.withAlpha (0.3f));
        g.drawVerticalLine (roundToInt (px), plot.getY(), plot.getBottom());
        if (t.glow > 0.0f)
        {
            g.setColour (col.withAlpha (0.4f * t.glow));
            g.fillEllipse (px - 9.0f, py - 9.0f, 18.0f, 18.0f);
        }
        g.setColour (t.ink);
        g.fillEllipse (px - 5.0f, py - 5.0f, 10.0f, 10.0f);

        // wub pattern: one cell per beat over two bars
        if (pattern > 0)
        {
            const int cur = proc.uiWubSlot.load();
            const float cw = slots.getWidth() / (float) rip::kWubSlots;
            g.setFont (t.font (11.5f, true));
            for (int i = 0; i < rip::kWubSlots; ++i)
            {
                auto cell = Rectangle<float> (slots.getX() + (float) i * cw, slots.getY(), cw, slots.getHeight()).reduced (1.5f, 0.0f);
                const bool on = i == cur;
                g.setColour (on ? col : t.surface2);
                g.fillRoundedRectangle (cell, jmin (t.radius, 4.0f));
                g.setColour (on ? t.bg : t.label());
                const int rate = rip::kWubPatterns[(size_t) jlimit (1, (int) rip::kWubPatterns.size(), pattern) - 1][(size_t) i];
                g.drawText (rip::kLfoRateNames[(size_t) rate], cell, Justification::centred);
            }
        }
    }

    int dragPt = -1;
};

//------------------------------------------------------------------------------
// Distortion transfer curve: input level left-to-right, output bottom-to-top
struct CurveView : Visual
{
    using Visual::Visual;

    void paint (Graphics& g) override
    {
        const auto& t = ctx.theme;
        auto r = getLocalBounds().toFloat();
        drawWell (g, r, t);
        auto plot = r.reduced (5.0f);
        const int mode = (int) param (proc, "distMode");
        const float driveDb = param (proc, "distDrive");
        const float drive = Decibels::decibelsToGain (driveDb), bias = param (proc, "distBias");
        const float splitHz = param (proc, "distSplit");
        const auto col = t.distort();

        g.setColour (t.ink.withAlpha (0.1f));
        g.drawLine (plot.getX(), plot.getBottom(), plot.getRight(), plot.getY(), 1.0f);
        g.drawHorizontalLine (roundToInt (plot.getCentreY()), plot.getX(), plot.getRight());
        g.drawVerticalLine (roundToInt (plot.getCentreX()), plot.getY(), plot.getBottom());

        const float levels = std::pow (2.0f, 12.0f - jlimit (0.0f, 1.0f, driveDb / 48.0f) * 10.0f);
        Path p;
        constexpr int pts = 160;
        for (int i = 0; i <= pts; ++i)
        {
            const float x = -1.0f + 2.0f * (float) i / (float) pts;
            float y = mode == rip::Bitcrush ? std::round ((x + bias * 0.2f) * levels) / levels
                                            : rip::distort ((x + bias) * drive, mode) * 0.75f;
            y = jlimit (-1.0f, 1.0f, y);
            const float px = plot.getX() + (x * 0.5f + 0.5f) * plot.getWidth();
            const float py = plot.getCentreY() - y * plot.getHeight() * 0.5f;
            if (i == 0) p.startNewSubPath (px, py);
            else p.lineTo (px, py);
        }
        Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (r.toNearestInt());
        if (t.glow > 0.0f)
        {
            g.setColour (col.withAlpha (0.25f * t.glow));
            g.strokePath (p, PathStrokeType (6.0f, PathStrokeType::curved));
        }
        g.setColour (col);
        g.strokePath (p, PathStrokeType (2.0f, PathStrokeType::curved));

        if (splitHz > 25.0f)
        {
            g.setColour (t.pump);
            g.setFont (t.font (10.0f, true));
            g.drawText ("MB " + String (roundToInt (splitHz)) + "Hz", plot, Justification::topLeft);
        }
    }
};

//------------------------------------------------------------------------------
struct VowelView : Visual
{
    using Visual::Visual;

    void paint (Graphics& g) override
    {
        const auto& t = ctx.theme;
        auto r = getLocalBounds().toFloat();
        drawWell (g, r, t);
        const bool on = param (proc, "fmtOn") > 0.5f;
        const float pos = on ? proc.uiVowelPos.load() : param (proc, "fmtVowel");
        const int bank = jlimit (0, 4, (int) param (proc, "fmtBank"));
        const auto col = t.formant();
        static const char* names[] { "A", "E", "I", "O", "U" };
        const float cw = r.getWidth() / 5.0f;

        // sliding highlight
        auto marker = Rectangle<float> (r.getX() + pos * cw, r.getY(), cw, r.getHeight()).reduced (4.0f, 5.0f);
        g.setColour (col.withAlpha (0.28f));
        g.fillRoundedRectangle (marker, jmin (t.radius, 6.0f));
        g.setColour (col);
        g.drawRoundedRectangle (marker, jmin (t.radius, 6.0f), 1.5f);

        for (int i = 0; i < 5; ++i)
        {
            const float closeness = jmax (0.0f, 1.0f - std::abs (pos - (float) i));
            g.setColour (t.muted.interpolatedWith (t.ink, closeness));
            g.setFont (t.font (17.0f + 9.0f * closeness, true, true));
            g.drawText (names[i], Rectangle<float> (r.getX() + (float) i * cw, r.getY(), cw, r.getHeight()), Justification::centred);
        }
        g.setColour (t.muted.withAlpha (0.8f));
        g.setFont (t.font (9.5f, true));
        g.drawText (rip::kFormantBankNames[(size_t) bank], r.reduced (5.0f, 2.0f), Justification::topLeft);
    }
};

//------------------------------------------------------------------------------
// OTT: per-band gain change. Left of centre = squashing, right = lifting.
struct OttMeters : Visual
{
    using Visual::Visual;

    void tick() override
    {
        for (size_t b = 0; b < 3; ++b)
            shown[b] += 0.35f * (proc.uiOttGainDb[b].load() - shown[b]);
        repaint();
    }

    void paint (Graphics& g) override
    {
        const auto& t = ctx.theme;
        auto r = getLocalBounds().toFloat();
        drawWell (g, r, t);
        auto area = r.reduced (8.0f, 5.0f);
        static const char* names[] { "LOW", "MID", "HIGH" };
        const float rowH = area.getHeight() / 3.0f;
        const auto col = t.ott();
        g.setFont (t.font (11.5f, true));
        for (int b = 0; b < 3; ++b)
        {
            auto row = Rectangle<float> (area.getX(), area.getY() + (float) b * rowH, area.getWidth(), rowH).reduced (0.0f, 2.5f);
            g.setColour (t.label());
            g.drawText (names[b], row.removeFromLeft (40.0f), Justification::centredLeft);
            g.setColour (t.surface2);
            g.fillRoundedRectangle (row, 2.0f);
            const float cx = row.getCentreX();
            const float w = jlimit (-1.0f, 1.0f, shown[(size_t) b] / 24.0f) * row.getWidth() * 0.5f;
            g.setColour (w < 0.0f ? col : t.pump);
            g.fillRoundedRectangle (Rectangle<float> (jmin (cx, cx + w), row.getY(), std::abs (w), row.getHeight()), 2.0f);
            g.setColour (t.ink.withAlpha (0.5f));
            g.fillRect (cx - 0.5f, row.getY() - 1.0f, 1.0f, row.getHeight() + 2.0f);
        }
    }

    std::array<float, 3> shown {};
};

//------------------------------------------------------------------------------
struct GateSteps : Visual
{
    void initInteractive() { setInterceptsMouseClicks (true, false); }
    GateSteps (UiContext& c, RipsawAudioProcessor& p) : Visual (c, p) { initInteractive(); }

    void applyAt (Point<float> pos, bool toggleOnly)
    {
        auto r = getLocalBounds().toFloat();
        const int idx = jlimit (0, 15, (int) ((pos.x - r.getX()) / jmax (1.0f, r.getWidth()) * 16.0f));
        auto g = proc.getCustomGate();
        if ((int) param (proc, "gatePattern") != 11)
            if (auto* prm = proc.apvts.getParameter ("gatePattern"))
                prm->setValueNotifyingHost (prm->convertTo0to1 (11.0f));
        if (toggleOnly)
            g.levels[(size_t) idx] = g.levels[(size_t) idx] > 0.05f ? 0.0f : 1.0f;
        else
        {
            const float h = jmax (1.0f, r.getHeight() - 5.0f);
            const float v = jlimit (0.0f, 1.0f, (r.getBottom() - 5.0f - pos.y) / h);
            g.levels[(size_t) idx] = v < 0.12f ? 0.0f : v;
        }
        proc.setCustomGate (g);
        repaint();
    }

    void mouseDown (const MouseEvent& e) override { applyAt (e.position, e.mods.isPopupMenu() || e.mods.isShiftDown()); }
    void mouseDrag (const MouseEvent& e) override { applyAt (e.position, false); }
    void mouseUp   (const MouseEvent&)   override { proc.pushUndoSnapshot ("Custom Gate", true); }

    void paint (Graphics& g) override
    {
        const auto& t = ctx.theme;
        auto r = getLocalBounds().toFloat();
        const bool gateOn = param (proc, "gateOn") > 0.5f;
        const int patChoice = (int) param (proc, "gatePattern");
        const bool isCustom = patChoice >= 11;
        const auto customG = isCustom ? proc.getCustomGate() : rip::CustomGateGrid {};
        const int pattern = gateOn || patChoice == 10
                                ? proc.uiPattern.load()
                                : (int) rip::patternMask (patChoice);
        const int step = proc.uiGateStep.load();
        const float level = proc.uiGateLevel.load();
        const auto col = t.gate();
        const float cw = r.getWidth() / 16.0f;
        const float fullH = r.getHeight() - 5.0f;

        for (int i = 0; i < 16; ++i)
        {
            auto base = Rectangle<float> (r.getX() + (float) i * cw, r.getY(), cw, fullH).reduced (1.5f, 0.0f);
            const float stepLvl = isCustom ? jlimit (0.0f, 1.0f, customG.levels[(size_t) i]) : (((pattern >> i) & 1) != 0 ? 1.0f : 0.0f);
            const bool active = stepLvl > 0.05f;
            const bool current = gateOn && i == step;
            auto cell = active && isCustom ? base.withTop (base.getBottom() - fullH * stepLvl) : base;
            Colour c = active ? col.withAlpha (gateOn ? 0.75f : 0.4f) : t.surface2;
            if (current) c = active ? t.ink.interpolatedWith (col, 1.0f - jlimit (0.0f, 1.0f, level)) : t.surface2.withMultipliedAlpha (2.2f);
            if (current && active && t.glow > 0.0f)
            {
                g.setColour (col.withAlpha (0.35f * t.glow));
                g.fillRoundedRectangle (cell.expanded (2.0f), jmin (t.radius, 4.0f));
            }
            if (isCustom && active)
            {
                g.setColour (t.surface2);
                g.fillRoundedRectangle (base, jmin (t.radius, 3.0f));
            }
            g.setColour (c);
            g.fillRoundedRectangle (cell, jmin (t.radius, 3.0f));
            if (i % 4 == 0)
            {
                g.setColour (t.muted);
                g.fillRect (base.getX(), r.getBottom() - 2.0f, base.getWidth(), 2.0f);
            }
        }
    }
};

//------------------------------------------------------------------------------
struct LevelMeters : Visual
{
    using Visual::Visual;

    void tick() override
    {
        for (size_t c = 0; c < 2; ++c)
        {
            const float iv = proc.uiInPeak[c].load(), ov = proc.uiOutPeak[c].load();
            in[c] = jmax (iv, in[c] * 0.86f);
            out[c] = jmax (ov, out[c] * 0.86f);
            inHold[c] = iv >= inHold[c] ? iv : inHold[c] * 0.992f;
            outHold[c] = ov >= outHold[c] ? ov : outHold[c] * 0.992f;
            if (ov > 0.995f) clipHold = 54;
        }
        if (clipHold > 0) --clipHold;
        repaint();
    }

    void paint (Graphics& g) override
    {
        const auto& t = ctx.theme;
        auto r = getLocalBounds().toFloat();
        drawWell (g, r, t);
        auto area = r.reduced (8.0f, 5.0f);
        auto clipBox = area.removeFromRight (38.0f);
        area.removeFromRight (6.0f);
        const float rowH = area.getHeight() / 2.0f;
        g.setFont (t.monoFont (10.5f, true));

        auto drawRow = [&] (Rectangle<float> row, const char* name, const std::array<float, 2>& v, const std::array<float, 2>& hold)
        {
            g.setColour (t.label());
            g.drawText (name, row.removeFromLeft (28.0f), Justification::centredLeft);
            const float barH = (row.getHeight() - 3.0f) * 0.5f;
            for (int c = 0; c < 2; ++c)
            {
                auto bar = Rectangle<float> (row.getX(), row.getY() + (float) c * (barH + 3.0f), row.getWidth(), barH);
                g.setColour (t.surface2);
                g.fillRoundedRectangle (bar, 1.5f);
                const float db = Decibels::gainToDecibels (v[(size_t) c], -60.0f);
                const float norm = jlimit (0.0f, 1.0f, jmap (db, -48.0f, 3.0f, 0.0f, 1.0f));
                auto lit = bar.withWidth (bar.getWidth() * norm);
                g.setGradientFill (ColourGradient (t.pump, bar.getX(), 0.0f, t.dump, bar.getRight(), 0.0f, false));
                g.fillRoundedRectangle (lit, 1.5f);

                const float hdb = Decibels::gainToDecibels (hold[(size_t) c], -60.0f);
                if (hdb > -45.0f)
                {
                    const float hx = bar.getX() + bar.getWidth() * jlimit (0.0f, 1.0f, jmap (hdb, -48.0f, 3.0f, 0.0f, 1.0f));
                    g.setColour (hdb > 0.0f ? t.dump : t.ink.withAlpha (0.85f));
                    g.fillRect (hx - 1.0f, bar.getY(), 2.0f, bar.getHeight());
                }
            }
            const float zx = row.getX() + row.getWidth() * jmap (0.0f, -48.0f, 3.0f, 0.0f, 1.0f);
            g.setColour (t.ink.withAlpha (0.45f));
            g.fillRect (zx, row.getY() - 1.0f, 1.0f, row.getHeight() + 2.0f);
        };

        drawRow (Rectangle<float> (area.getX(), area.getY(), area.getWidth(), rowH).reduced (0.0f, 2.5f), "IN", in, inHold);
        drawRow (Rectangle<float> (area.getX(), area.getY() + rowH, area.getWidth(), rowH).reduced (0.0f, 2.5f), "OUT", out, outHold);

        const bool clipped = clipHold > 0;
        const float peakOut = jmax (out[0], out[1]);
        const float peakDb = Decibels::gainToDecibels (peakOut, -60.0f);
        auto pill = clipBox.withSizeKeepingCentre (36.0f, 22.0f);
        g.setColour (clipped ? t.dump.withAlpha (0.85f) : t.surface2);
        g.fillRoundedRectangle (pill, 4.0f);
        g.setColour (clipped ? t.ink : t.muted);
        g.setFont (t.monoFont (9.5f, true));
        g.drawText (clipped ? "CLIP" : (peakDb <= -59.0f ? "-INF" : String (peakDb, 1)), pill, Justification::centred);
    }

    std::array<float, 2> in {}, out {}, inHold {}, outHold {};
    int clipHold = 0;
};
//------------------------------------------------------------------------------
// Comb: shows which musical note the comb is ringing at, so it can be tuned to the track
struct NoteView : Visual
{
    using Visual::Visual;

    void paint (Graphics& g) override
    {
        const auto& t = ctx.theme;
        auto r = getLocalBounds().toFloat();
        drawWell (g, r, t);
        const float f = param (proc, "combFreq");
        const float midi = 69.0f + 12.0f * std::log2 (f / 440.0f);
        const int note = roundToInt (midi);
        const int cents = roundToInt ((midi - (float) note) * 100.0f);
        auto area = r.reduced (10.0f, 4.0f);

        g.setColour (t.muted);
        g.setFont (t.font (11.5f, true));
        g.drawText ("RINGS AT", area, Justification::topLeft);
        g.drawText ((cents >= 0 ? "+" : "") + String (cents) + " ct", area, Justification::bottomRight);
        g.setColour (std::abs (cents) <= 8 ? t.pump : t.ink);
        g.setFont (t.font (26.0f, true, true));
        g.drawText (MidiMessage::getMidiNoteName (note, true, true, 3), area, Justification::centredBottom);
    }
};

//------------------------------------------------------------------------------
// Wobble: small live curve of the filter at its current (modulated) cutoff
struct FilterCurveView : Visual
{
    using Visual::Visual;

    void paint (Graphics& g) override
    {
        const auto& t = ctx.theme;
        auto r = getLocalBounds().toFloat();
        drawWell (g, r, t);
        auto plot = r.reduced (3.0f);
        const int type = (int) param (proc, "filtType");
        const float q = 0.5f * std::pow (40.0f, param (proc, "filtReso"));
        const float fc = param (proc, "filtOn") > 0.5f ? proc.uiCutoff.load() : param (proc, "filtCutoff");

        Path curve;
        for (int pt = 0; pt <= 80; ++pt)
        {
            const float norm = (float) pt / 80.0f;
            const float db = Decibels::gainToDecibels (rip::wobbleMagnitude (20.0f * std::pow (1000.0f, norm), fc, q, type), -80.0f);
            const float y = jlimit (plot.getY(), plot.getBottom(), jmap (db, -36.0f, 26.0f, plot.getBottom(), plot.getY()));
            const float x = plot.getX() + norm * plot.getWidth();
            if (pt == 0) curve.startNewSubPath (x, y);
            else curve.lineTo (x, y);
        }
        Path fill (curve);
        fill.lineTo (plot.getRight(), plot.getBottom());
        fill.lineTo (plot.getX(), plot.getBottom());
        fill.closeSubPath();
        const auto col = t.filter();
        g.setColour (col.withAlpha (0.2f));
        g.fillPath (fill);
        g.setColour (col);
        g.strokePath (curve, PathStrokeType (1.8f, PathStrokeType::curved));
    }
};
//------------------------------------------------------------------------------
// Pitch: the bend drawn over one cycle
struct BendView : Visual
{
    using Visual::Visual;

    void paint (Graphics& g) override
    {
        const auto& t = ctx.theme;
        auto r = getLocalBounds().toFloat();
        drawWell (g, r, t);
        auto plot = r.reduced (5.0f, 4.0f);
        const int mode = (int) param (proc, "pbMode");
        const float bend = param (proc, "pbBend") / 24.0f, time = param (proc, "pbTime"), curve = param (proc, "pbCurve");
        static const float steps[8] { 0.7f, -0.4f, 1.0f, -0.9f, 0.2f, -0.6f, 0.5f, -0.2f };

        g.setColour (t.ink.withAlpha (0.15f));
        g.drawHorizontalLine (roundToInt (plot.getCentreY()), plot.getX(), plot.getRight());

        Path p;
        for (int i = 0; i <= 100; ++i)
        {
            const float c = (float) i / 100.0f;
            float v = 0.0f;
            switch (mode)
            {
                case 0: v = 1.0f; break;
                case 1: case 4: { const float x = c / time; v = x < 1.0f ? std::pow (1.0f - x, curve) : 0.0f; break; }
                case 2: { const float x = (c - (1.0f - time)) / time; v = x > 0.0f ? std::pow (x, curve) : 0.0f; break; }
                case 3: v = std::pow (std::sin (MathConstants<float>::pi * c), curve); break;
                case 5: v = std::sin (MathConstants<float>::twoPi * c); break;
                default: v = steps[jmin (7, (int) (c * 8.0f))]; break;
            }
            const float x = plot.getX() + c * plot.getWidth();
            const float y = plot.getCentreY() - v * bend * plot.getHeight() * 0.5f;
            if (i == 0) p.startNewSubPath (x, y);
            else p.lineTo (x, y);
        }
        g.setColour (t.filter());
        g.strokePath (p, PathStrokeType (2.0f, PathStrokeType::curved));
    }
};

//------------------------------------------------------------------------------
// Spectral view: output spectrum, the FREAKY filter shape and the SUPPRESS cuts
struct SpectralShapeView : Visual
{
    using Visual::Visual;

    void paint (Graphics& g) override
    {
        const auto& t = ctx.theme;
        auto r = getLocalBounds().toFloat();
        drawWell (g, r, t);
        auto plot = r.reduced (8.0f, 8.0f);
        const int n = rip::SpectralEngine::uiPoints;
        const bool freak = param (proc, "fkOn") > 0.5f, smear = param (proc, "dnOn") > 0.5f, sup = param (proc, "flOn") > 0.5f;

        g.setFont (t.font (12.5f, true));
        if (! (freak || smear || sup))
        {
            g.setColour (t.muted);
            g.drawText ("Turn on FREAKY, SMEAR or SUPPRESS to see the spectral engine at work", plot, Justification::centred);
            return;
        }

        auto xAt = [&] (int i) { return plot.getX() + plot.getWidth() * (float) i / (float) (n - 1); };

        // output spectrum
        Path spec;
        spec.startNewSubPath (plot.getX(), plot.getBottom());
        for (int i = 0; i < n; ++i)
            spec.lineTo (xAt (i), plot.getBottom() - proc.spectral.uiSpec[(size_t) i].load() * plot.getHeight());
        spec.lineTo (plot.getRight(), plot.getBottom());
        spec.closeSubPath();
        g.setGradientFill (spectrumGradient (t, plot.getX(), plot.getRight(), 0.45f));
        g.fillPath (spec);

        // suppression: cuts hang down from the top
        if (sup)
        {
            Path cut;
            cut.startNewSubPath (plot.getX(), plot.getY());
            for (int i = 0; i < n; ++i)
                cut.lineTo (xAt (i), plot.getY() + jlimit (0.0f, 1.0f, -proc.spectral.uiCut[(size_t) i].load() / 30.0f) * plot.getHeight());
            cut.lineTo (plot.getRight(), plot.getY());
            cut.closeSubPath();
            g.setColour (t.ott().withAlpha (0.55f));
            g.fillPath (cut);
        }

        // freaky filter shape: centre line = no change
        if (freak)
        {
            Path shape;
            for (int i = 0; i < n; ++i)
            {
                const float gdb = Decibels::gainToDecibels (proc.spectral.uiShape[(size_t) i].load(), -36.0f);
                const float y = jlimit (plot.getY(), plot.getBottom(), jmap (gdb, -30.0f, 14.0f, plot.getBottom(), plot.getY()));
                if (i == 0) shape.startNewSubPath (xAt (i), y);
                else shape.lineTo (xAt (i), y);
            }
            if (t.glow > 0.0f)
            {
                g.setColour (t.comb().withAlpha (0.25f * t.glow));
                g.strokePath (shape, PathStrokeType (6.0f, PathStrokeType::curved));
            }
            g.setColour (t.comb());
            g.strokePath (shape, PathStrokeType (2.0f, PathStrokeType::curved));
        }

        g.setColour (t.muted);
        String legend;
        if (freak) legend << "LINE: filter shape    ";
        if (sup) legend << "TOP: suppression    ";
        legend << "FILL: output";
        g.drawText (legend, plot.reduced (4.0f, 2.0f), Justification::topRight);
        if (param (proc, "dnFreeze") > 0.5f && smear)
        {
            g.setColour (t.formant());
            g.drawText ("FROZEN", plot.reduced (4.0f, 2.0f), Justification::topLeft);
        }
    }
};
//------------------------------------------------------------------------------
// Disperse: where the allpass stack is focused and how much smear it adds
struct DisperseView : Visual
{
    using Visual::Visual;

    void paint (Graphics& g) override
    {
        const auto& t = ctx.theme;
        auto r = getLocalBounds().toFloat();
        drawWell (g, r, t);
        auto plot = r.reduced (4.0f);
        const float amount = param (proc, "dspAmount") / 32.0f, freq = param (proc, "dspFreq"), pinch = param (proc, "dspPinch");
        const auto col = t.distort();
        Path curve;
        for (int i = 0; i <= 80; ++i)
        {
            const float norm = (float) i / 80.0f;
            const float oct = std::log2 (20.0f * std::pow (1000.0f, norm) / freq);
            const float v = amount / (1.0f + oct * oct * pinch * pinch * 2.0f);
            const float x = plot.getX() + norm * plot.getWidth(), y = plot.getBottom() - v * plot.getHeight() * 0.92f;
            if (i == 0) curve.startNewSubPath (x, y);
            else curve.lineTo (x, y);
        }
        Path fill (curve);
        fill.lineTo (plot.getRight(), plot.getBottom());
        fill.lineTo (plot.getX(), plot.getBottom());
        fill.closeSubPath();
        g.setColour (col.withAlpha (0.2f));
        g.fillPath (fill);
        g.setColour (col);
        g.strokePath (curve, PathStrokeType (1.8f, PathStrokeType::curved));
    }
};

//------------------------------------------------------------------------------
// FX RACK visuals
// Crush: a test tone (faint) against what the crusher makes of it
struct CrushView : Visual
{
    using Visual::Visual;
    void paint (Graphics& g) override
    {
        const auto& t = ctx.theme;
        auto r = getLocalBounds().toFloat();
        drawWell (g, r, t);
        auto plot = r.reduced (6.0f);
        const auto col = t.distort();
        const float rate = param (proc, "crRate"), bits = param (proc, "crBits");
        const float levels = std::exp2 (bits - 1.0f);
        const int pts = 240;
        // show a 2.2 kHz tone over ~1 ms so the hold steps are visible at every rate
        const float cycles = 2.2f;
        const float hold = jmax (1.0f, (float) pts / (rate * 0.001f));
        Path tone, crushed;
        float held = 0.0f, acc = hold;
        for (int i = 0; i <= pts; ++i)
        {
            const float ph = (float) i / (float) pts;
            const float v = std::sin (MathConstants<float>::twoPi * cycles * ph) * 0.9f;
            acc += 1.0f;
            if (acc >= hold) { acc -= hold; held = std::round (v * levels) / levels; }
            const float x = plot.getX() + ph * plot.getWidth();
            const float y0 = plot.getCentreY() - v * plot.getHeight() * 0.45f;
            const float y1 = plot.getCentreY() - held * plot.getHeight() * 0.45f;
            if (i == 0) { tone.startNewSubPath (x, y0); crushed.startNewSubPath (x, y1); }
            else { tone.lineTo (x, y0); crushed.lineTo (x, y1); }
        }
        g.setColour (t.muted.withAlpha (0.6f));
        g.strokePath (tone, PathStrokeType (1.0f));
        g.setColour (col);
        g.strokePath (crushed, PathStrokeType (1.8f));
    }
};

// Ring: the carrier wave, scrolling with the real oscillator
struct RingView : Visual
{
    using Visual::Visual;
    void paint (Graphics& g) override
    {
        const auto& t = ctx.theme;
        auto r = getLocalBounds().toFloat();
        drawWell (g, r, t);
        auto plot = r.reduced (6.0f);
        const auto col = t.formant();
        const float shape = param (proc, "rmShape"), freq = param (proc, "rmFreq");
        const float cycles = jlimit (1.0f, 8.0f, 1.0f + std::log2 (freq / 20.0f));
        const float off = proc.rack.uiRingPhase.load();
        Path p;
        for (int i = 0; i <= 200; ++i)
        {
            const float ph = (float) i / 200.0f;
            const float sn = std::sin (MathConstants<float>::twoPi * (cycles * ph + off));
            const float v = sn + shape * (std::tanh (sn * 6.0f) - sn);
            const float x = plot.getX() + ph * plot.getWidth(), y = plot.getCentreY() - v * plot.getHeight() * 0.42f;
            if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        g.setColour (col.withAlpha (0.25f));
        g.strokePath (p, PathStrokeType (5.0f));
        g.setColour (col);
        g.strokePath (p, PathStrokeType (1.8f));
    }
};

// Shift: the harmonics of a 110 Hz note (faint) and where the shifter moves them
struct ShiftView : Visual
{
    using Visual::Visual;
    void paint (Graphics& g) override
    {
        const auto& t = ctx.theme;
        auto r = getLocalBounds().toFloat();
        drawWell (g, r, t);
        auto plot = r.reduced (6.0f);
        const auto col = t.filter();
        const float shift = param (proc, "fsShift");
        auto xOf = [&] (float hz) { return plot.getX() + plot.getWidth() * std::log (hz / 40.0f) / std::log (8000.0f / 40.0f); };
        for (int h = 1; h <= 24; ++h)
        {
            const float f0 = 110.0f * (float) h;
            const float hgt = plot.getHeight() * (0.9f / std::sqrt ((float) h));
            g.setColour (t.muted.withAlpha (0.5f));
            g.fillRect (xOf (f0) - 0.5f, plot.getBottom() - hgt, 1.0f, hgt);
            const float f1 = f0 + shift;
            if (f1 > 40.0f && f1 < 8000.0f)
            {
                g.setColour (col);
                g.fillRect (xOf (f1) - 1.0f, plot.getBottom() - hgt * 0.9f, 2.0f, hgt * 0.9f);
            }
        }
    }
};

// Transient: a drum-like envelope before (faint) and after, with a live attack meter
struct TransientView : Visual
{
    using Visual::Visual;
    void paint (Graphics& g) override
    {
        const auto& t = ctx.theme;
        auto r = getLocalBounds().toFloat();
        drawWell (g, r, t);
        auto plot = r.reduced (6.0f);
        auto meter = plot.removeFromRight (6.0f);
        plot.removeFromRight (4.0f);
        const auto col = t.gate();
        const float att = param (proc, "trAttack"), sus = param (proc, "trSustain");
        Path before, after;
        for (int i = 0; i <= 160; ++i)
        {
            const float x01 = (float) i / 160.0f;
            const float env = x01 < 0.04f ? x01 / 0.04f : std::exp (-(x01 - 0.04f) * 5.0f);
            const float atk = jlimit (0.0f, 1.0f, 1.0f - (x01 - 0.04f) / 0.12f);
            const float tail = jlimit (0.0f, 1.0f, (x01 - 0.15f) / 0.2f);
            const float gDb = att * 18.0f * atk * 0.6f + sus * 18.0f * tail * 0.6f;
            const float v = jmin (1.4f, env * Decibels::decibelsToGain (gDb));
            const float x = plot.getX() + x01 * plot.getWidth();
            const float yb = plot.getBottom() - env * plot.getHeight() * 0.65f;
            const float ya = plot.getBottom() - v * plot.getHeight() * 0.65f;
            if (i == 0) { before.startNewSubPath (x, yb); after.startNewSubPath (x, ya); }
            else { before.lineTo (x, yb); after.lineTo (x, ya); }
        }
        g.setColour (t.muted.withAlpha (0.6f));
        g.strokePath (before, PathStrokeType (1.0f));
        g.setColour (col);
        g.strokePath (after, PathStrokeType (1.8f));
        const float m = param (proc, "trOn") > 0.5f ? proc.rack.uiTransient.load() : 0.0f;
        g.setColour (t.surface2);
        g.fillRoundedRectangle (meter, 2.0f);
        g.setColour (col);
        g.fillRoundedRectangle (meter.withTop (meter.getBottom() - meter.getHeight() * m), 2.0f);
    }
};

// Glitch: the last 16 grid steps; lit = the slice repeated, arrow = repeated in reverse
struct GlitchView : Visual
{
    using Visual::Visual;
    void paint (Graphics& g) override
    {
        const auto& t = ctx.theme;
        auto r = getLocalBounds().toFloat();
        const auto col = t.comb();
        const auto h = (unsigned) proc.rack.uiGlitchHistory.load();
        const bool on = param (proc, "glOn") > 0.5f;
        const float cw = r.getWidth() / 16.0f;
        for (int i = 0; i < 16; ++i)
        {
            const int bit = 15 - i;   // newest step on the right
            auto cell = Rectangle<float> (r.getX() + (float) i * cw, r.getY(), cw, r.getHeight() - 5.0f).reduced (1.5f, 0.0f);
            const bool hit = on && ((h >> bit) & 1u) != 0;
            const bool rev = on && ((h >> (bit + 16)) & 1u) != 0;
            g.setColour (hit ? col.withAlpha (i == 15 ? 0.95f : 0.65f) : t.surface2);
            g.fillRoundedRectangle (cell, jmin (t.radius, 3.0f));
            if (rev)
            {
                g.setColour (t.ink.withAlpha (0.85f));
                Path arrow;
                const auto c = cell.getCentre();
                const float s = jmin (4.0f, cell.getWidth() * 0.3f);
                arrow.addTriangle (c.x + s, c.y - s, c.x + s, c.y + s, c.x - s, c.y);
                g.fillPath (arrow);
            }
            if (i % 4 == 0)
            {
                g.setColour (t.muted);
                g.fillRect (cell.getX(), r.getBottom() - 2.0f, cell.getWidth(), 2.0f);
            }
        }
    }
};

// Tape stop: the slow-down curve, with the live playback speed
struct TapeStopView : Visual
{
    using Visual::Visual;
    void paint (Graphics& g) override
    {
        const auto& t = ctx.theme;
        auto r = getLocalBounds().toFloat();
        drawWell (g, r, t);
        auto plot = r.reduced (6.0f);
        const auto col = t.phaser();
        const float expo = std::exp2 (param (proc, "tsCurve") * 1.5f);
        const float speed = proc.rack.uiTapeSpeed.load();
        Path p;
        for (int i = 0; i <= 100; ++i)
        {
            const float x01 = (float) i / 100.0f;
            const float v = std::pow (1.0f - x01, expo);
            const float x = plot.getX() + x01 * plot.getWidth(), y = plot.getBottom() - v * plot.getHeight() * 0.9f;
            if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        g.setColour (col);
        g.strokePath (p, PathStrokeType (1.8f));
        if (speed < 0.999f)
        {
            const float x01 = 1.0f - std::pow (jmax (0.0f, speed), 1.0f / expo);
            const float x = plot.getX() + x01 * plot.getWidth(), y = plot.getBottom() - speed * plot.getHeight() * 0.9f;
            g.setColour (t.ink);
            g.fillEllipse (x - 4.0f, y - 4.0f, 8.0f, 8.0f);
        }
    }
};

//------------------------------------------------------------------------------
// LOOP page visuals
// Looper: the captured loop (or, while waiting, the audio it would capture) with the playhead
struct LooperView : Visual
{
    using Visual::Visual;
    void paint (Graphics& g) override
    {
        const auto& t = ctx.theme;
        auto r = getLocalBounds().toFloat();
        drawWell (g, r, t);
        auto plot = r.reduced (8.0f, 6.0f);
        const auto col = t.comb();
        auto& fx = proc.loopFx;
        const auto& buf = fx.loopBuffer();
        const int mask = fx.loopMask();
        if (buf.empty() || mask == 0) return;
        const bool active = fx.uiLoopActive.load() && param (proc, "lpOn") > 0.5f;
        const int len = jmax (64, fx.uiLoopLen.load());
        const int start = active ? fx.uiLoopStart.load() : ((fx.uiLoopWrite.load() - len) & mask);

        // beat grid: 4 divisions
        g.setColour (t.ink.withAlpha (0.08f));
        for (int k = 1; k < 4; ++k)
            g.drawVerticalLine (roundToInt (plot.getX() + plot.getWidth() * (float) k / 4.0f), plot.getY(), plot.getBottom());

        const int cols = jmax (16, (int) plot.getWidth() / 2);
        const int per = jmax (1, len / cols), stride = jmax (1, per / 48);
        Path wave;
        const float mid = plot.getCentreY(), half = plot.getHeight() * 0.46f;
        std::vector<float> hi ((size_t) cols), lo ((size_t) cols);
        float peak = 1.0e-3f;
        for (int c = 0; c < cols; ++c)
        {
            float mx = 0.0f, mn = 0.0f;
            for (int k = 0; k < per; k += stride)
            {
                const float v = buf[(size_t) ((start + c * per + k) & mask)];
                mx = jmax (mx, v); mn = jmin (mn, v);
            }
            hi[(size_t) c] = mx; lo[(size_t) c] = mn;
            peak = jmax (peak, mx, -mn);
        }
        const float scale = 1.0f / jmax (0.25f, peak);
        wave.startNewSubPath (plot.getX(), mid);
        for (int c = 0; c < cols; ++c) wave.lineTo (plot.getX() + plot.getWidth() * (float) c / (float) (cols - 1), mid - hi[(size_t) c] * scale * half);
        for (int c = cols; --c >= 0;) wave.lineTo (plot.getX() + plot.getWidth() * (float) c / (float) (cols - 1), mid - lo[(size_t) c] * scale * half);
        wave.closeSubPath();
        g.setColour (col.withAlpha (active ? 0.75f : 0.3f));
        g.fillPath (wave);

        if (active)
        {
            const float x = plot.getX() + plot.getWidth() * jlimit (0.0f, 1.0f, fx.uiLoopPos.load());
            g.setColour (t.ink);
            g.fillRect (x - 1.0f, plot.getY(), 2.0f, plot.getHeight());
        }
        g.setColour (active ? col : t.muted);
        g.setFont (t.font (13.0f, true));
        g.drawText (active ? "LOOPING" : "READY: shows what LOOP will capture", plot.reduced (4.0f).toNearestInt(), Justification::topLeft);
    }
};

// Scatter: each live grain as a dot. Left/right = how far back it reads, up/down = pitch
struct ScatterView : Visual
{
    using Visual::Visual;
    void paint (Graphics& g) override
    {
        const auto& t = ctx.theme;
        auto r = getLocalBounds().toFloat();
        drawWell (g, r, t);
        auto plot = r.reduced (8.0f);
        const auto col = t.formant();
        g.setColour (t.ink.withAlpha (0.08f));
        g.drawHorizontalLine (roundToInt (plot.getCentreY()), plot.getX(), plot.getRight());
        const bool on = param (proc, "scOn") > 0.5f;
        auto& fx = proc.loopFx;
        if (on)
            for (int k = 0; k < rip::LoopFx::kMaxGrains; ++k)
            {
                const float a = fx.uiGrainA[(size_t) k].load();
                if (a <= 0.0f) continue;
                const float x = plot.getRight() - plot.getWidth() * fx.uiGrainX[(size_t) k].load();
                const float y = plot.getCentreY() - jlimit (-1.0f, 1.0f, fx.uiGrainY[(size_t) k].load()) * plot.getHeight() * 0.45f;
                const float rad = 3.0f + 7.0f * a;
                g.setColour (col.withAlpha (0.25f * a));
                g.fillEllipse (x - rad * 1.8f, y - rad * 1.8f, rad * 3.6f, rad * 3.6f);
                g.setColour (col.withAlpha (0.4f + 0.6f * a));
                g.fillEllipse (x - rad * 0.5f, y - rad * 0.5f, rad, rad);
            }
        g.setFont (t.font (12.0f, true));
        g.setColour (t.muted);
        g.drawText ("1 s ago", plot.toNearestInt(), Justification::bottomLeft);
        g.drawText ("now", plot.toNearestInt(), Justification::bottomRight);
        if (param (proc, "scFreeze") > 0.5f)
        {
            g.setColour (col);
            g.drawText ("FROZEN", plot.toNearestInt(), Justification::topLeft);
        }
    }
};

// Auto-pan: the left-right position (or tremolo level) as a moving dot with a short trail
struct AutoPanView : Visual
{
    using Visual::Visual;
    void tick() override
    {
        hist[(size_t) w] = param (proc, "apOn") > 0.5f ? proc.loopFx.uiPan.load() : 0.0f;
        w = (w + 1) % (int) hist.size();
        repaint();
    }
    void paint (Graphics& g) override
    {
        const auto& t = ctx.theme;
        auto r = getLocalBounds().toFloat();
        drawWell (g, r, t);
        auto plot = r.reduced (14.0f, 8.0f);
        const auto col = t.filter();
        g.setFont (t.font (13.0f, true));
        g.setColour (t.muted);
        g.drawText ("L", plot.toNearestInt(), Justification::centredLeft);
        g.drawText ("R", plot.toNearestInt(), Justification::centredRight);
        plot = plot.reduced (16.0f, 0.0f);
        const int n = (int) hist.size();
        Path trail;
        for (int i = 0; i < n; ++i)
        {
            const float v = hist[(size_t) ((w + i) % n)];
            const float x = plot.getCentreX() + v * plot.getWidth() * 0.5f;
            const float y = plot.getY() + plot.getHeight() * (float) i / (float) (n - 1);
            if (i == 0) trail.startNewSubPath (x, y); else trail.lineTo (x, y);
        }
        g.setColour (col.withAlpha (0.5f));
        g.strokePath (trail, PathStrokeType (1.6f));
        const float v = hist[(size_t) ((w + n - 1) % n)];
        const float x = plot.getCentreX() + v * plot.getWidth() * 0.5f;
        g.setColour (col);
        g.fillEllipse (x - 7.0f, plot.getBottom() - 7.0f, 14.0f, 14.0f);
    }
    std::array<float, 90> hist {};
    int w = 0;
};

//------------------------------------------------------------------------------
// Space: the band of frequencies the delay or reverb is allowed to occupy
struct SpaceView : Visual
{
    using Visual::Visual;

    void paint (Graphics& g) override
    {
        const auto& t = ctx.theme;
        auto r = getLocalBounds().toFloat();
        drawWell (g, r, t);
        auto plot = r.reduced (4.0f);
        const float lo = param (proc, "spLow"), hi = param (proc, "spHigh");
        const auto col = t.phaser();
        Path curve;
        for (int i = 0; i <= 80; ++i)
        {
            const float norm = (float) i / 80.0f;
            const float f = 20.0f * std::pow (1000.0f, norm);
            const float m = rip::svfMagnitude (f, lo, 0.707f, 2) * rip::svfMagnitude (f, hi, 0.707f, 0);
            const float x = plot.getX() + norm * plot.getWidth(), y = plot.getBottom() - jlimit (0.0f, 1.0f, m) * plot.getHeight() * 0.9f;
            if (i == 0) curve.startNewSubPath (x, y);
            else curve.lineTo (x, y);
        }
        Path fill (curve);
        fill.lineTo (plot.getRight(), plot.getBottom());
        fill.lineTo (plot.getX(), plot.getBottom());
        fill.closeSubPath();
        g.setColour (col.withAlpha (0.2f));
        g.fillPath (fill);
        g.setColour (col);
        g.strokePath (curve, PathStrokeType (1.8f, PathStrokeType::curved));
    }
};

//------------------------------------------------------------------------------
// Waveform preview of one synthesized layer, rendered with the same voice code the engine plays.
struct LayerWaveView : Visual
{
    // gunMask > 0: a GunSmith layer. Otherwise drumType 0..5.
    void initInteractive() { setInterceptsMouseClicks (gunMask == 0, false); }

    LayerWaveView (UiContext& c, RipsawAudioProcessor& p, int gunLayerMask, int drum, ModulePanel::AccentFn fn)
        : Visual (c, p), gunMask (gunLayerMask), drumType (drum), accentFn (fn) { initInteractive(); }

    float signature() const
    {
        float s = 0.0f;
        if (gunMask > 0)
        {
            const auto g = proc.getGunParams();
            for (float v : { g.crack, g.crackTone, g.crackDecMs, g.body, g.pitch, g.drop, g.bodyDecMs, g.metal, g.tail, g.tailTone,
                             g.tailDecMs, g.tailRing, g.high, g.highTune, g.highSweep, g.highDecMs,
                             g.width, g.reso, g.resoFreq, g.sub, g.wavLvl, g.wavPitch }) s = s * 1.37f + v;
            s += (g.tOn ? 1.0f : 0.0f) + (g.bOn ? 2.0f : 0.0f) + (g.nOn ? 4.0f : 0.0f) + (g.hOn ? 8.0f : 0.0f) + (g.wavOn ? 16.0f : 0.0f);
            s += (float) proc.getGunWavName().hashCode();
        }
        else
        {
            const auto d = proc.getDrumParams (drumType);
            s = d.punch + d.decay * 3.1f + d.pitch * 7.3f + d.tone * 13.7f + d.level * 29.1f + d.pan * 41.3f + d.drive * 59.7f;
            s += param (proc, "drCustomSeq") * 101.0f;
        }
        return s + (float) ctx.theme.key.hashCode();
    }

    void tick() override
    {
        const float s = signature();
        const int st = (gunMask == 0 && param (proc, "drCustomSeq") > 0.5f) ? proc.getCurrentDrumStep() : -1;
        if (s != lastSignature || st != lastDrumStepUi)
        {
            lastSignature = s;
            lastDrumStepUi = st;
            repaint();
        }
    }

    void mouseDown (const MouseEvent& e) override
    {
        if (gunMask > 0 || param (proc, "drCustomSeq") < 0.5f) return;
        applySeqEdit (e.position, true, e.mods.isPopupMenu(), e.mods.isShiftDown());
    }

    void mouseDrag (const MouseEvent& e) override
    {
        if (gunMask > 0 || param (proc, "drCustomSeq") < 0.5f || e.mods.isPopupMenu() || e.mods.isShiftDown()) return;
        applySeqEdit (e.position, false, false, false);
    }

    void mouseUp (const MouseEvent&) override
    {
        if (gunMask == 0 && param (proc, "drCustomSeq") >= 0.5f)
            proc.pushUndoSnapshot ("Drum Sequencer", true);
    }

    void applySeqEdit (Point<float> pos, bool isClick, bool cycleRatchet, bool cycleProb)
    {
        auto r = getLocalBounds().toFloat().reduced (5.0f, 4.0f);
        auto grid = r.removeFromBottom (r.getHeight() * 0.58f);
        if (! grid.contains (pos) && ! isClick) return;
        const int step = jlimit (0, 15, (int) ((pos.x - grid.getX()) / jmax (1.0f, grid.getWidth()) * 16.0f));
        auto seq = proc.getDrumSeq();
        auto& st = seq.steps[(size_t) jlimit (0, rip::kNumDrums - 1, drumType)][(size_t) step];
        if (cycleRatchet)
        {
            if (st.vel == 0) st.vel = 110;
            st.ratchet = (uint8_t) ((st.ratchet % 4) + 1);
        }
        else if (cycleProb)
        {
            if (st.vel == 0) st.vel = 110;
            st.prob = st.prob >= 100 ? 75 : (st.prob >= 75 ? 50 : (st.prob >= 50 ? 25 : 100));
        }
        else
        {
            const float normY = jlimit (0.0f, 1.0f, (grid.getBottom() - pos.y) / jmax (1.0f, grid.getHeight()));
            if (isClick && normY < 0.14f) st.vel = st.vel > 0 ? 0 : 110;
            else st.vel = (uint8_t) jlimit (35, 127, roundToInt (normY * 127.0f));
        }
        proc.setDrumSeq (seq);
        repaint();
    }

    void paint (Graphics& g) override
    {
        const auto& t = ctx.theme;
        auto r = getLocalBounds().toFloat();
        drawWell (g, r, t);
        auto fullPlot = r.reduced (5.0f, 4.0f);
        const bool showSeq = gunMask == 0 && param (proc, "drCustomSeq") > 0.5f;
        auto grid = showSeq ? fullPlot.removeFromBottom (fullPlot.getHeight() * 0.58f) : Rectangle<float>();
        if (showSeq) fullPlot.removeFromBottom (2.0f);
        auto plot = fullPlot;

        const int cols = jmax (8, (int) plot.getWidth());
        const float sr = 48000.0f;
        const int total = (int) (sr * (gunMask > 0 ? 0.30f : 0.40f));
        std::vector<float> hi ((size_t) cols, 0.0f), lo ((size_t) cols, 0.0f);

        juce::uint32 seed = 12345u;
        auto noise = [&seed] { seed = seed * 1664525u + 1013904223u; return (float) (seed >> 8) * (2.0f / 16777216.0f) - 1.0f; };

        rip::GunVoice gv;
        proc.copyGunWavTo (gv);
        rip::DrumVoice dv;
        auto gp = proc.getGunParams();
        gp.level = 1.0f;
        const auto dp = proc.getDrumParams (drumType);
        if (gunMask > 0) gv.trigger (1.0f, 0.0f);
        else { dv.type = drumType; dv.trigger (1.0f); }

        for (int i = 0; i < total; ++i)
        {
            float v = 0.0f;
            if (gunMask > 0)
            {
                float gl = 0.0f, gr = 0.0f;
                gv.tickStereo (gp, sr, noise(), noise(), gl, gr, gunMask);
                v = 0.5f * (gl + gr);
            }
            else
            {
                v = dv.tick (dp, sr, noise());
            }
            const auto cx = (size_t) jmin (cols - 1, (int) ((int64) i * cols / total));
            hi[cx] = jmax (hi[cx], v);
            lo[cx] = jmin (lo[cx], v);
        }

        const float mid = plot.getCentreY(), half = plot.getHeight() * 0.5f;
        Path body;
        body.startNewSubPath (plot.getX(), mid);
        for (int cx = 0; cx < cols; ++cx) body.lineTo (plot.getX() + (float) cx, mid - jlimit (0.0f, 1.0f, hi[(size_t) cx]) * half);
        for (int cx = cols; --cx >= 0;) body.lineTo (plot.getX() + (float) cx, mid - jlimit (-1.0f, 0.0f, lo[(size_t) cx]) * half + 1.0f);
        body.closeSubPath();

        const auto col = (t.*accentFn)();
        if (t.glow > 0.0f)
        {
            g.setColour (col.withAlpha (0.2f * t.glow));
            g.strokePath (body, PathStrokeType (4.0f));
        }
        g.setColour (col);
        g.fillPath (body);
        g.setColour (t.ink.withAlpha (0.12f));
        g.drawHorizontalLine (roundToInt (mid), plot.getX(), plot.getRight());

        if (showSeq)
        {
            const auto seq = proc.getDrumSeq();
            const int dIdx = jlimit (0, rip::kNumDrums - 1, drumType);
            const int curStep = proc.getCurrentDrumStep();
            const float cw = grid.getWidth() / 16.0f;
            g.setFont (t.font (8.5f, true));
            for (int s = 0; s < 16; ++s)
            {
                const auto& st = seq.steps[(size_t) dIdx][(size_t) s];
                auto cell = Rectangle<float> (grid.getX() + (float) s * cw, grid.getY(), cw, grid.getHeight()).reduced (1.0f, 0.5f);
                g.setColour (s == curStep ? t.surface2.withMultipliedAlpha (1.8f) : t.surface2);
                g.fillRoundedRectangle (cell, 2.0f);
                if (st.vel > 0)
                {
                    const float h = cell.getHeight() * (float) st.vel / 127.0f;
                    const float alpha = (s == curStep ? 1.0f : 0.72f) * (0.35f + 0.65f * (float) st.prob / 100.0f);
                    g.setColour ((s == curStep ? t.ink : col).withAlpha (alpha));
                    g.fillRoundedRectangle (cell.withTop (cell.getBottom() - h), 2.0f);
                    if (st.ratchet > 1)
                    {
                        g.setColour (t.pump);
                        g.drawText ("x" + String ((int) st.ratchet), cell.toNearestInt(), Justification::centredTop);
                    }
                }
            }
        }
    }

    int gunMask, drumType;
    ModulePanel::AccentFn accentFn;
    float lastSignature = -1.0f;
    int lastDrumStepUi = -1;
};

//------------------------------------------------------------------------------
// Step sequencer: draw the 16 steps with the mouse
struct SeqEditor : Visual
{
    SeqEditor (UiContext& c, RipsawAudioProcessor& p) : Visual (c, p)
    {
        setInterceptsMouseClicks (true, false);
        getProperties().set ("tip", "seqSteps");
        for (int i = 0; i < rip::kSeqSteps; ++i) params[(size_t) i] = p.apvts.getParameter ("seq" + String (i + 1));
    }

    Rectangle<float> plot() const { return getLocalBounds().toFloat().reduced (8.0f, 8.0f); }

    void setFromMouse (Point<float> pos)
    {
        const auto r = plot();
        const int i = jlimit (0, rip::kSeqSteps - 1, (int) ((pos.x - r.getX()) / r.getWidth() * (float) rip::kSeqSteps));
        const float v = jlimit (0.0f, 1.0f, (r.getBottom() - pos.y) / r.getHeight());
        if (i != lastIndex)
        {
            if (lastIndex >= 0) params[(size_t) lastIndex]->endChangeGesture();
            params[(size_t) i]->beginChangeGesture();
            lastIndex = i;
        }
        params[(size_t) i]->setValueNotifyingHost (v);
    }

    void mouseDown (const MouseEvent& e) override { lastIndex = -1; setFromMouse (e.position); }
    void mouseDrag (const MouseEvent& e) override { setFromMouse (e.position); }
    void mouseUp (const MouseEvent&) override
    {
        if (lastIndex >= 0) params[(size_t) lastIndex]->endChangeGesture();
        lastIndex = -1;
    }

    void paint (Graphics& g) override
    {
        const auto& t = ctx.theme;
        auto r = getLocalBounds().toFloat();
        drawWell (g, r, t);
        const auto pl = plot();
        const int len = jlimit (1, rip::kSeqSteps, roundToInt (param (proc, "seqLen")));
        const int cur = proc.uiSeqStep.load();
        const auto col = t.comb();
        const float cw = pl.getWidth() / (float) rip::kSeqSteps;

        g.setColour (t.ink.withAlpha (0.07f));
        for (int k = 1; k < 4; ++k)
            g.drawHorizontalLine (roundToInt (pl.getBottom() - pl.getHeight() * (float) k / 4.0f), pl.getX(), pl.getRight());

        for (int i = 0; i < rip::kSeqSteps; ++i)
        {
            const float v = params[(size_t) i]->getValue();
            auto cell = Rectangle<float> (pl.getX() + (float) i * cw, pl.getY(), cw, pl.getHeight()).reduced (2.0f, 0.0f);
            const bool inUse = i < len, now = i == cur;
            g.setColour (inUse ? t.surface2 : t.surface2.withMultipliedAlpha (0.4f));
            g.fillRoundedRectangle (cell, jmin (t.radius * 0.3f, 4.0f));
            auto bar = cell.withTop (cell.getBottom() - cell.getHeight() * v);
            if (now && t.glow > 0.0f)
            {
                g.setColour (col.withAlpha (0.3f * t.glow));
                g.fillRoundedRectangle (bar.expanded (3.0f), jmin (t.radius * 0.3f, 4.0f));
            }
            g.setColour (! inUse ? col.withAlpha (0.2f) : (now ? t.ink.interpolatedWith (col, 0.3f) : col.withAlpha (0.8f)));
            g.fillRoundedRectangle (bar, jmin (t.radius * 0.3f, 4.0f));
            if (i % 4 == 0)
            {
                g.setColour (t.muted);
                g.fillRect (cell.getX(), r.getBottom() - 5.0f, cell.getWidth(), 2.0f);
            }
        }
    }

    std::array<RangedAudioParameter*, rip::kSeqSteps> params {};
    int lastIndex = -1;
};

//------------------------------------------------------------------------------
// Rolling history of one modulation source
struct SourceScope : Visual
{
    SourceScope (UiContext& c, RipsawAudioProcessor& p, int source, ModulePanel::AccentFn fn)
        : Visual (c, p), src (source), accentFn (fn) {}

    void tick() override
    {
        hist[(size_t) w] = proc.uiModSrc[(size_t) src].load();
        w = (w + 1) % (int) hist.size();
        repaint();
    }

    void paint (Graphics& g) override
    {
        const auto& t = ctx.theme;
        auto r = getLocalBounds().toFloat();
        drawWell (g, r, t);
        auto pl = r.reduced (6.0f, 5.0f);
        const bool bip = rip::modSourceBipolar (src);
        auto yFor = [&] (float v) { return bip ? pl.getCentreY() - v * pl.getHeight() * 0.5f : pl.getBottom() - v * pl.getHeight(); };
        if (bip)
        {
            g.setColour (t.ink.withAlpha (0.1f));
            g.drawHorizontalLine (roundToInt (pl.getCentreY()), pl.getX(), pl.getRight());
        }
        const int n = (int) hist.size();
        Path line;
        for (int i = 0; i < n; ++i)
        {
            const float v = hist[(size_t) ((w + i) % n)];
            const float x = pl.getX() + pl.getWidth() * (float) i / (float) (n - 1);
            if (i == 0) line.startNewSubPath (x, yFor (v));
            else line.lineTo (x, yFor (v));
        }
        Path fill (line);
        fill.lineTo (pl.getRight(), yFor (0.0f));
        fill.lineTo (pl.getX(), yFor (0.0f));
        fill.closeSubPath();
        const auto col = (t.*accentFn)();
        g.setColour (col.withAlpha (0.2f));
        g.fillPath (fill);
        g.setColour (col);
        g.strokePath (line, PathStrokeType (1.8f, PathStrokeType::curved));
    }

    int src;
    ModulePanel::AccentFn accentFn;
    std::array<float, 150> hist {};
    int w = 0;
};

//------------------------------------------------------------------------------
// The mod matrix: 8 slots of SOURCE -> DESTINATION with a bipolar amount and a live source meter
struct MatrixView : Visual
{
    struct Row
    {
        ComboBox src, dst;
        Slider amt;
        std::unique_ptr<AudioProcessorValueTreeState::ComboBoxAttachment> sa, da;
        std::unique_ptr<AudioProcessorValueTreeState::SliderAttachment> aa;
    };

    MatrixView (UiContext& c, RipsawAudioProcessor& p) : Visual (c, p)
    {
        setInterceptsMouseClicks (false, true);
        for (int i = 0; i < rip::kModSlots; ++i)
        {
            auto& row = rows[(size_t) i];
            row = std::make_unique<Row>();
            const String n (i + 1);
            row->src.addItemList (rip::modSourceNames(), 1);
            row->dst.addItem ("None", 1);
            String group;
            for (int d = 0; d < rip::kNumModDests; ++d)
            {
                const String name (rip::kModDests[(size_t) d].name);
                const auto grp = name.upToFirstOccurrenceOf (":", false, false);
                if (grp != group) { row->dst.addSectionHeading (grp); group = grp; }
                row->dst.addItem (name, d + 2);
            }
            row->amt.setSliderStyle (Slider::LinearHorizontal);
            row->amt.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
            row->amt.setDoubleClickReturnValue (true, 0.0);
            row->src.getProperties().set ("tip", "modSrc");
            row->dst.getProperties().set ("tip", "modDst");
            row->amt.getProperties().set ("tip", "modAmt");
            for (auto* comp : std::initializer_list<Component*> { &row->src, &row->dst, &row->amt }) addAndMakeVisible (comp);
            row->sa = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, "m" + n + "Src", row->src);
            row->da = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, "m" + n + "Dst", row->dst);
            row->aa = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (p.apvts, "m" + n + "Amt", row->amt);
        }
    }

    void setAccent (Colour a) { for (auto& r : rows) r->amt.setColour (Slider::rotarySliderFillColourId, a); }

    static constexpr int headH = 20, numW = 26, srcW = 148, arrowW = 22, dstW = 204, meterW = 72;

    void resized() override
    {
        auto b = getLocalBounds();
        b.removeFromTop (headH);
        const int rh = b.getHeight() / rip::kModSlots;
        for (auto& row : rows)
        {
            auto r = b.removeFromTop (rh).reduced (0, jmax (1, (rh - 24) / 2));
            r.removeFromLeft (numW);
            row->src.setBounds (r.removeFromLeft (srcW));
            r.removeFromLeft (arrowW);
            row->dst.setBounds (r.removeFromLeft (dstW));
            r.removeFromLeft (10);
            r.removeFromRight (meterW + 10);
            row->amt.setBounds (r);
        }
    }

    void paint (Graphics& g) override
    {
        const auto& t = ctx.theme;
        auto b = getLocalBounds();
        auto head = b.removeFromTop (headH);
        g.setColour (t.muted);
        g.setFont (t.font (11.0f, true));
        g.drawText ("SOURCE", head.withX (numW).withWidth (srcW), Justification::centredLeft);
        g.drawText ("DESTINATION", head.withX (numW + srcW + arrowW).withWidth (dstW), Justification::centredLeft);
        g.drawText ("AMOUNT", head.withX (numW + srcW + arrowW + dstW + 10).withRight (getWidth() - meterW - 10), Justification::centred);
        g.drawText ("LIVE", head.withX (getWidth() - meterW).withWidth (meterW), Justification::centred);

        const int rh = b.getHeight() / rip::kModSlots;
        for (int i = 0; i < rip::kModSlots; ++i)
        {
            auto r = b.removeFromTop (rh);
            const int s = rows[(size_t) i]->src.getSelectedItemIndex();
            const bool on = s > 0 && rows[(size_t) i]->dst.getSelectedItemIndex() > 0;
            g.setColour (on ? t.ink : t.faint);
            g.setFont (t.font (13.0f, true));
            g.drawText (String (i + 1), r.withWidth (numW - 4), Justification::centredLeft);
            g.drawText (String::fromUTF8 ("\xe2\x86\x92"), r.withX (numW + srcW).withWidth (arrowW), Justification::centred);

            auto meter = r.withX (getWidth() - meterW).withWidth (meterW).toFloat().withSizeKeepingCentre ((float) meterW, 8.0f);
            g.setColour (t.surface2);
            g.fillRoundedRectangle (meter, 3.0f);
            if (s > 0)
            {
                const float v = jlimit (-1.0f, 1.0f, proc.uiModSrc[(size_t) s].load());
                const bool bip = rip::modSourceBipolar (s);
                const float zero = bip ? meter.getCentreX() : meter.getX();
                const float x = bip ? meter.getCentreX() + v * meter.getWidth() * 0.5f : meter.getX() + jmax (0.0f, v) * meter.getWidth();
                g.setColour (t.pump);
                g.fillRoundedRectangle (Rectangle<float> (jmin (zero, x), meter.getY(), std::abs (x - zero), meter.getHeight()), 3.0f);
            }
            if (i > 0)
            {
                g.setColour (t.line.withMultipliedAlpha (0.6f));
                g.drawHorizontalLine (r.getY(), 0.0f, (float) getWidth());
            }
        }
    }

    std::array<std::unique_ptr<Row>, rip::kModSlots> rows;
};

//------------------------------------------------------------------------------
// Drag this onto any knob to modulate it with this source
struct ModDragHandle : Component
{
    ModDragHandle (UiContext& c, int source, ModulePanel::AccentFn fn, String shortTag = {})
        : ctx (c), src (source), accentFn (fn), tag (std::move (shortTag))
    {
        getProperties().set ("tip", "dragMod");
        setMouseCursor (MouseCursor::DraggingHandCursor);
    }

    void paint (Graphics& g) override
    {
        const auto& t = ctx.theme;
        const auto col = (t.*accentFn)();
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        const float rad = jmin (t.radius * 0.5f, 6.0f);
        g.setColour (col.withAlpha (isMouseOver() ? 0.45f : 0.24f));
        g.fillRoundedRectangle (r, rad);
        g.setColour (col);
        g.drawRoundedRectangle (r, rad, 1.2f);

        if (tag.isNotEmpty())
        {
            g.setColour (t.ink);
            g.setFont (t.monoFont (10.0f, true));
            g.drawText (tag, r, Justification::centred);
            return;
        }

        // four-way arrow
        const auto cc = r.getCentre();
        const float a = jmin (r.getWidth(), r.getHeight()) * 0.32f;
        Path p;
        p.startNewSubPath (cc.x - a, cc.y); p.lineTo (cc.x + a, cc.y);
        p.startNewSubPath (cc.x, cc.y - a); p.lineTo (cc.x, cc.y + a);
        const float h = a * 0.4f;
        for (auto [dx, dy] : { std::pair<float, float> { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } })
        {
            const Point<float> tip (cc.x + dx * a, cc.y + dy * a);
            p.startNewSubPath (tip.x - dx * h + dy * h, tip.y - dy * h + dx * h);
            p.lineTo (tip);
            p.lineTo (tip.x - dx * h - dy * h, tip.y - dy * h - dx * h);
        }
        g.setColour (t.ink);
        g.strokePath (p, PathStrokeType (1.6f, PathStrokeType::curved, PathStrokeType::rounded));
    }

    void mouseEnter (const MouseEvent&) override { repaint(); }
    void mouseExit (const MouseEvent&) override { repaint(); }

    void mouseDrag (const MouseEvent& e) override
    {
        if (e.getDistanceFromDragStart() < 4) return;
        auto* dc = DragAndDropContainer::findParentDragContainerFor (this);
        if (dc == nullptr || dc->isDragAndDropActive()) return;

        const auto& t = ctx.theme;
        const String name = rip::modSourceNames()[src];
        Image img (Image::ARGB, 130, 30, true);
        {
            Graphics g (img);
            const auto col = (t.*accentFn)();
            g.setColour (t.card.withAlpha (0.95f));
            g.fillRoundedRectangle (1.0f, 1.0f, 128.0f, 28.0f, 8.0f);
            g.setColour (col);
            g.drawRoundedRectangle (1.0f, 1.0f, 128.0f, 28.0f, 8.0f, 1.5f);
            g.setColour (t.ink);
            g.setFont (t.font (13.0f, true));
            g.drawText (name, 0, 0, 130, 30, Justification::centred);
        }
        dc->startDragging ("modsrc:" + String (src), this, ScaledImage (img));
    }

    UiContext& ctx;
    int src;
    ModulePanel::AccentFn accentFn;
    String tag;
};

#include "DrawView.h"

//------------------------------------------------------------------------------
// Drop & Riser Studio helpers + visuals
struct DropSlotButton : TextButton
{
    DropSlotButton (const String& label, std::function<void()> leftFn, std::function<void()> rightFn)
        : TextButton (label), onLeft (std::move (leftFn)), onRight (std::move (rightFn))
    {
        onClick = [this] { if (onLeft) onLeft(); };
    }

    void mouseDown (const MouseEvent& e) override
    {
        if (e.mods.isPopupMenu() && onRight) { onRight(); return; }
        TextButton::mouseDown (e);
    }

    std::function<void()> onLeft, onRight;
    std::unique_ptr<FileChooser> chooser;
};

uint64_t studioHash (const rip::DropStudioParams& s, double bpm, const String& themeKey, uint32_t dropWavTag = 0)
{
    uint64_t h = 14695981039346656037ULL;
    auto mixU = [&h] (uint32_t v)
    {
        h ^= v;
        h *= 1099511628211ULL;
    };
    auto mixF = [&mixU] (float v)
    {
        uint32_t u = 0;
        std::memcpy (&u, &v, sizeof (u));
        mixU (u);
    };
    mixU ((uint32_t) s.bars);  mixU ((uint32_t) s.key);     mixU ((uint32_t) s.gap);
    mixU ((uint32_t) s.gapMode); mixU ((uint32_t) s.curveShape);
    mixF (s.level); mixF (s.tension);
    mixU ((uint32_t) s.toneOn); mixU ((uint32_t) s.toneMode); mixU ((uint32_t) (s.toneStart + 8));
    mixF (s.toneLvl); mixF (s.toneRange); mixF (s.toneChar); mixF (s.tonePulse); mixF (s.toneTone);
    mixU ((uint32_t) s.noiseOn); mixU ((uint32_t) s.noiseMode);
    mixF (s.noiseLvl); mixF (s.noiseFreq); mixF (s.noiseReso); mixF (s.noiseMotion); mixF (s.noiseSuck); mixF (s.noiseColor);
    mixU ((uint32_t) s.rollOn); mixU ((uint32_t) s.rollMode);
    mixF (s.rollLvl); mixF (s.rollAccel); mixF (s.rollPitch); mixF (s.rollTight); mixF (s.rollTone); mixF (s.rollVel);
    mixU ((uint32_t) s.fxOn); mixU ((uint32_t) s.fxTail);
    mixF (s.fxHp); mixF (s.fxWash); mixF (s.fxStutter); mixF (s.fxPitch); mixF (s.fxWidth); mixF (s.fxDip);
    mixU ((uint32_t) s.impOn); mixU ((uint32_t) s.impMode);
    mixF (s.impLvl); mixF (s.impSub); mixF (s.impDive); mixF (s.impDecay); mixF (s.impDown); mixF (s.impPunch);
    mixU ((uint32_t) s.dropSndOn); mixU ((uint32_t) s.dropSndMode);
    mixF (s.dropSndLvl); mixF (s.dropSndPitch);
    mixU (dropWavTag);
    mixF ((float) bpm);
    mixU ((uint32_t) themeKey.hashCode());
    return h;
}

struct StudioControlView : Visual
{
    StudioControlView (UiContext& c, RipsawAudioProcessor& p, std::function<void (const String&)> flashFn)
        : Visual (c, p), onFlash (std::move (flashFn))
    {
        setInterceptsMouseClicks (false, true);

        auto enableStudio = [this]
        {
            if (auto* prm = proc.apvts.getParameter ("dsOn"))
                if (prm->getValue() < 0.5f) prm->setValueNotifyingHost (1.0f);
        };

        playBtn.getProperties().set ("tip", "dsPlay");
        dropBtn.getProperties().set ("tip", "dsDropBtn");
        armBtn.getProperties().set ("tip", "dsArm");
        archBox.getProperties().set ("tip", "dsArch");
        forgeBtn.getProperties().set ("tip", "dsForge");
        forgeBtn.getProperties().set ("role", "cta");
        wavBtn.getProperties().set ("tip", "dsWav");

        playBtn.onClick = [this, enableStudio]
        {
            if (! proc.dropStudio.uiAuditioning.load()) enableStudio();
            proc.dropStudio.triggerAuditionPlay();
        };
        dropBtn.onClick = [this, enableStudio]
        {
            enableStudio();
            proc.dropStudio.triggerAuditionDrop();
        };
        armBtn.onClick = [this, enableStudio]
        {
            enableStudio();
            if (auto* prm = proc.apvts.getParameter ("dsTrig"))
                if ((int) proc.apvts.getRawParameterValue ("dsTrig")->load() != 2)
                    prm->setValueNotifyingHost (prm->convertTo0to1 (2.0f));
            proc.dropStudio.triggerArm();
        };

        archBox.addItemList ({ "Festival", "Tearout", "Riddim", "Cinema", "Shepard", "Fakeout",
                               "Sub Rumble", "Laser Rain", "Amen Break", "Auto-Morph" }, 1);
        archBox.setSelectedId (1, dontSendNotification);
        forgeBtn.onClick = [this]
        {
            const int idx = jmax (0, archBox.getSelectedId() - 1);
            proc.forgeDropStudio (idx);
            if (onFlash) onFlash ("Forged Drop Studio patch: " + archBox.getText());
        };
        wavBtn.onClick = [this]
        {
            PopupMenu m;
            m.addSectionHeader ("EXPORT 24-BIT STEREO WAV");
            m.addItem (1, "Full Build + Drop Impact");
            m.addItem (2, "Riser Only (to Beat 1)");
            m.addItem (3, "Drop Impact & Downlifter Only");
            m.addSeparator();
            m.addItem (4, "Export All Stems (Folder)...");
            m.showMenuAsync (PopupMenu::Options().withTargetComponent (&wavBtn),
                             [sp = Component::SafePointer<StudioControlView> (this)] (int choice)
            {
                if (sp == nullptr || choice <= 0) return;
                static const char* tags[] { "Drop", "Riser", "Impact" };
                static const char* keys[] { "C", "Cs", "D", "Ds", "E", "F", "Fs", "G", "Gs", "A", "As", "B" };
                const int kIdx = jlimit (0, 11, (int) sp->proc.apvts.getRawParameterValue ("dsKey")->load());
                const int bpm = roundToInt (sp->proc.uiBpm.load() > 20.0 ? sp->proc.uiBpm.load() : 140.0);
                const auto folder = RipsawAudioProcessor::userPresetFolder().getParentDirectory().getChildFile ("Exports");
                folder.createDirectory();
                if (choice == 4)
                {
                    const String baseName = "Ripsaw_" + String (keys[kIdx]) + "_" + String (bpm) + "bpm";
                    sp->chooser = std::make_unique<FileChooser> ("Choose folder for Drop Studio Stems", folder);
                    sp->chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectDirectories,
                                              [sp, baseName] (const FileChooser& fc)
                    {
                        if (sp == nullptr) return;
                        const auto dir = fc.getResult();
                        if (dir == File()) return;
                        const bool ok = sp->proc.exportDropStudioStems (dir, baseName);
                        if (sp->onFlash)
                            sp->onFlash (ok ? ("Exported Drop Studio stems to " + dir.getFileName()) : "Stem export failed.");
                    });
                    return;
                }
                const int mode = choice - 1;
                const String defName = "Ripsaw_" + String (tags[mode]) + "_" + keys[kIdx] + "_" + String (bpm) + "bpm.wav";
                sp->chooser = std::make_unique<FileChooser> ("Export Drop Studio WAV", folder.getChildFile (defName), "*.wav");
                sp->chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting,
                                          [sp, mode] (const FileChooser& fc)
                {
                    if (sp == nullptr) return;
                    auto file = fc.getResult();
                    if (file == File()) return;
                    if (! file.hasFileExtension ("wav")) file = file.withFileExtension ("wav");
                    const bool ok = sp->proc.exportDropStudioWav (file, mode);
                    if (sp->onFlash)
                        sp->onFlash (ok ? ("Exported 24-bit WAV: " + file.getFileName()) : "WAV export failed.");
                });
            });
        };

        tagWavBtn.getProperties().set ("tip", "dsTagLoad");
        tagWavBtn.onClick = [this]
        {
            chooser = std::make_unique<FileChooser> ("Choose a Pre-Drop Callout / Tag WAV", File(), "*.wav;*.aif;*.aiff;*.flac");
            chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                                  [sp = Component::SafePointer<StudioControlView> (this)] (const FileChooser& fc)
            {
                if (sp == nullptr) return;
                const auto file = fc.getResult();
                if (file.existsAsFile() && sp->proc.loadDropTagWav (file))
                {
                    if (auto* prm = sp->proc.apvts.getParameter ("dsTagOn")) prm->setValueNotifyingHost (1.0f);
                    if (sp->onFlash) sp->onFlash ("Loaded Pre-Drop Tag WAV: " + file.getFileName());
                }
            });
        };
        tagBtn.getProperties().set ("tip", "dsTagOn");
        tagAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "dsTagOn", tagBtn);

        for (auto* cPtr : std::initializer_list<Component*> { &playBtn, &dropBtn, &armBtn, &archBox, &forgeBtn, &wavBtn, &tagWavBtn, &tagBtn })
            addAndMakeVisible (cPtr);

        auto addSel = [this] (const char* id, const char* labelText)
        {
            auto* r = rows.add (new SelRow());
            r->lbl.setText (labelText, dontSendNotification);
            r->lbl.setJustificationType (Justification::centredLeft);
            r->lbl.setInterceptsMouseClicks (false, false);
            if (auto* ap = dynamic_cast<AudioParameterChoice*> (proc.apvts.getParameter (id)))
                r->box.addItemList (ap->choices, 1);
            r->box.getProperties().set ("tip", id);
            r->lbl.getProperties().set ("tip", id);
            addAndMakeVisible (r->lbl);
            addAndMakeVisible (r->box);
            r->att = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, id, r->box);
        };

        addSel ("dsTrig",       "TRIGGER");
        addSel ("dsBars",       "LENGTH");
        addSel ("dsKey",        "KEY");
        addSel ("dsGap",        "PRE-DROP");
        addSel ("dsGapMode",    "GAP FX");
        addSel ("dsCurveShape", "CURVE");
    }

    void tick() override
    {
        const bool aud = proc.dropStudio.uiAuditioning.load();
        const bool arm = proc.dropStudio.uiArmed.load();
        if (aud != lastAud)
        {
            lastAud = aud;
            playBtn.setButtonText (aud ? "STOP" : "PLAY");
            if (aud) playBtn.getProperties().set ("role", "live");
            else     playBtn.getProperties().remove ("role");
            playBtn.repaint();
        }
        if (arm != lastArm)
        {
            lastArm = arm;
            armBtn.setButtonText (arm ? "ARMED" : "ARM");
            if (arm) armBtn.getProperties().set ("role", "armed");
            else     armBtn.getProperties().remove ("role");
            armBtn.repaint();
        }
    }

    void resized() override
    {
        auto b = getLocalBounds();
        auto r1 = b.removeFromTop (25);
        const int bw = (r1.getWidth() - 10) / 3;
        playBtn.setBounds (r1.removeFromLeft (bw)); r1.removeFromLeft (5);
        dropBtn.setBounds (r1.removeFromLeft (bw)); r1.removeFromLeft (5);
        armBtn.setBounds (r1);

        b.removeFromTop (4);
        auto r2 = b.removeFromTop (24);
        archBox.setBounds (r2.removeFromLeft (jmax (92, r2.getWidth() * 42 / 100))); r2.removeFromLeft (5);
        forgeBtn.setBounds (r2.removeFromLeft (jmax (64, r2.getWidth() * 54 / 100))); r2.removeFromLeft (5);
        wavBtn.setBounds (r2);

        b.removeFromTop (4);
        auto r3 = b.removeFromTop (22);
        tagWavBtn.setBounds (r3.removeFromLeft (r3.getWidth() * 64 / 100));
        r3.removeFromLeft (5);
        tagBtn.setBounds (r3);

        b.removeFromTop (5);
        const int rh = b.getHeight() / jmax (1, rows.size());
        for (auto* r : rows)
        {
            auto rr = b.removeFromTop (rh).withSizeKeepingCentre (b.getWidth(), jmin (22, rh - 1));
            r->lbl.setBounds (rr.removeFromLeft (68));
            r->box.setBounds (rr);
        }
    }

    void lookAndFeelChanged() override
    {
        for (auto* r : rows) r->lbl.setColour (Label::textColourId, ctx.theme.muted);
    }

    void paint (Graphics& g) override
    {
        const auto& t = ctx.theme;
        g.setColour (t.line.withMultipliedAlpha (0.45f));
        g.drawHorizontalLine (82, 0.0f, (float) getWidth());
    }

    struct SelRow
    {
        Label lbl;
        ComboBox box;
        std::unique_ptr<AudioProcessorValueTreeState::ComboBoxAttachment> att;
    };

    TextButton playBtn { "PLAY" }, dropBtn { "DROP" }, armBtn { "ARM" }, forgeBtn { "FORGE" }, wavBtn { "WAV" }, tagWavBtn { "TAG WAV" };
    ToggleButton tagBtn { "TAG" };
    std::unique_ptr<AudioProcessorValueTreeState::ButtonAttachment> tagAtt;
    ComboBox archBox;
    OwnedArray<SelRow> rows;
    std::unique_ptr<FileChooser> chooser;
    std::function<void (const String&)> onFlash;
    bool lastAud = false, lastArm = false;
};

struct DropTimelineView : Visual
{
    void initInteractive()
    {
        setInterceptsMouseClicks (true, false);
        getProperties().set ("tip", "dsTimeline");
    }

    DropTimelineView (UiContext& c, RipsawAudioProcessor& p) : Visual (c, p) { initInteractive(); }

    void refreshPreviewIfNeeded (bool force = false)
    {
        const auto s = proc.getDropStudioParams();
        const double bpm = proc.uiBpm.load() > 20.0 ? proc.uiBpm.load() : 140.0;
        const uint32_t wavTag = proc.dropStudio.hasDropWav()
                                    ? ((uint32_t) proc.dropStudio.getDropWavLabel().hashCode() ^ 0xA5A5u)
                                    : 0u;
        const uint64_t h = studioHash (s, bpm, ctx.theme.key, wavTag);
        const double now = Time::getMillisecondCounterHiRes();
        if (force || (h != lastHash && (now - lastRenderMs >= 55.0)))
        {
            lastHash = h;
            lastRenderMs = now;
            preview = rip::DropStudio::renderPreview (s, bpm, &proc.dropStudio);
            repaint();
        }
    }

    void tick() override
    {
        refreshPreviewIfNeeded (false);
        const float dm = param (proc, "dsDropMorph");
        const int am = (int) param (proc, "dsDropAutoMode");
        if (proc.dropStudio.uiPhase.load() != rip::DropStudio::PhaseIdle
            || std::abs (dm - lastDropMorph) > 0.005f || am != lastAutoMode)
        {
            lastDropMorph = dm;
            lastAutoMode = am;
            repaint();
        }
    }

    void mouseMove (const MouseEvent& e) override
    {
        const auto pl = getLocalBounds().toFloat().reduced (8.0f, 6.0f);
        const float dropX = pl.getX() + pl.getWidth() * preview.dropNorm;
        const float gapX  = pl.getX() + pl.getWidth() * preview.gapStartNorm;
        if (std::abs (e.position.x - dropX) < 12.0f)
            setMouseCursor (MouseCursor::PointingHandCursor);
        else if (std::abs (e.position.x - gapX) < 10.0f)
            setMouseCursor (MouseCursor::LeftRightResizeCursor);
        else if (e.position.x < dropX)
            setMouseCursor (MouseCursor::UpDownResizeCursor);
        else
            setMouseCursor (MouseCursor::NormalCursor);
    }

    void mouseDown (const MouseEvent& e) override
    {
        const auto pl = getLocalBounds().toFloat().reduced (8.0f, 6.0f);
        const float dropX = pl.getX() + pl.getWidth() * preview.dropNorm;
        const float gapX  = pl.getX() + pl.getWidth() * preview.gapStartNorm;

        dragMode = 0;
        if (std::abs (e.position.x - dropX) < 13.0f)
        {
            if (auto* prm = proc.apvts.getParameter ("dsOn"))
                if (prm->getValue() < 0.5f) prm->setValueNotifyingHost (1.0f);
            proc.dropStudio.triggerAuditionDrop();
            return;
        }
        if (std::abs (e.position.x - gapX) < 11.0f)
        {
            dragMode = 1;
            if (auto* prm = proc.apvts.getParameter ("dsGap")) prm->beginChangeGesture();
        }
        else if (e.position.x < dropX)
        {
            if (e.mods.isShiftDown() || (int) proc.apvts.getRawParameterValue ("dsTrig")->load() == 0)
            {
                dragMode = 3;
                if (auto* prm = proc.apvts.getParameter ("dsIntensity")) prm->beginChangeGesture();
            }
            else
            {
                dragMode = 2;
                if (auto* prm = proc.apvts.getParameter ("dsTension")) prm->beginChangeGesture();
            }
            applyDrag (e.position);
        }
    }

    void mouseDrag (const MouseEvent& e) override
    {
        if (dragMode > 0) applyDrag (e.position);
    }

    void mouseUp (const MouseEvent&) override
    {
        if (dragMode == 1) { if (auto* prm = proc.apvts.getParameter ("dsGap")) prm->endChangeGesture(); }
        else if (dragMode == 2) { if (auto* prm = proc.apvts.getParameter ("dsTension")) prm->endChangeGesture(); }
        else if (dragMode == 3) { if (auto* prm = proc.apvts.getParameter ("dsIntensity")) prm->endChangeGesture(); }
        dragMode = 0;
    }

    void applyDrag (Point<float> pos)
    {
        const auto pl = getLocalBounds().toFloat().reduced (8.0f, 6.0f);
        const float dropX = pl.getX() + pl.getWidth() * preview.dropNorm;
        const float buildW = jmax (20.0f, dropX - pl.getX());
        if (dragMode == 1)
        {
            if (auto* prm = proc.apvts.getParameter ("dsGap"))
            {
                const int barIdx = jlimit (0, 5, (int) proc.apvts.getRawParameterValue ("dsBars")->load());
                const double totalBeats = rip::kStudioBars[barIdx] * 4.0;
                const double wantedGap = jlimit (0.0, 1.0, (double) ((dropX - pos.x) / buildW)) * totalBeats;
                int bestIdx = 0;
                double bestDiff = 1.0e9;
                for (int i = 0; i < 7; ++i)
                {
                    const double diff = std::abs (rip::kStudioGapBeats[i] - wantedGap);
                    if (diff < bestDiff) { bestDiff = diff; bestIdx = i; }
                }
                prm->setValueNotifyingHost (prm->convertTo0to1 ((float) bestIdx));
            }
        }
        else if (dragMode == 2)
        {
            if (auto* prm = proc.apvts.getParameter ("dsTension"))
            {
                // Drag curve belly up for early rise (-tension), down for late steep rise (+tension)
                const float norm = jlimit (-1.0f, 1.0f, (pos.y - pl.getCentreY()) / (pl.getHeight() * 0.42f));
                prm->setValueNotifyingHost (prm->convertTo0to1 (norm));
            }
        }
        else if (dragMode == 3)
        {
            if (auto* prm = proc.apvts.getParameter ("dsIntensity"))
            {
                const float v = jlimit (0.0f, 1.0f, (pos.x - pl.getX()) / buildW);
                prm->setValueNotifyingHost (v);
            }
        }
    }

    void paint (Graphics& g) override
    {
        refreshPreviewIfNeeded (lastHash == 0);
        const auto& t = ctx.theme;
        auto r = getLocalBounds().toFloat();
        drawWell (g, r, t);
        auto pl = r.reduced (8.0f, 6.0f);

        const int barIdx = jlimit (0, 5, (int) param (proc, "dsBars"));
        const double bars = rip::kStudioBars[barIdx];
        const int numGrid = jmax (2, bars < 1.0 ? 2 : (int) bars);
        const float dropX = pl.getX() + pl.getWidth() * preview.dropNorm;
        const float gapX  = pl.getX() + pl.getWidth() * preview.gapStartNorm;
        const float buildW = dropX - pl.getX();

        // Bar gridlines + numbers
        g.setFont (t.font (10.5f, true));
        for (int b = 0; b <= numGrid; ++b)
        {
            const float x = pl.getX() + buildW * (float) b / (float) numGrid;
            g.setColour (t.ink.withAlpha (b == 0 ? 0.14f : 0.08f));
            g.drawVerticalLine (roundToInt (x), pl.getY(), pl.getBottom());
            if (b < numGrid && (numGrid <= 8 || (b & 1) == 0))
            {
                g.setColour (t.faint);
                g.drawText (String (b + 1), roundToInt (x) + 3, roundToInt (pl.getY()), 20, 14, Justification::topLeft);
            }
        }
        g.setColour (t.ink.withAlpha (0.08f));
        g.drawHorizontalLine (roundToInt (pl.getCentreY()), pl.getX(), pl.getRight());

        // Pre-Drop Gap highlight zone
        if (gapX < dropX - 3.0f)
        {
            const Rectangle<float> gapRect (gapX, pl.getY(), dropX - gapX, pl.getHeight());
            g.setColour (t.rug.withAlpha (0.12f));
            g.fillRect (gapRect);
            g.setColour (t.rug.withAlpha (0.55f));
            g.drawVerticalLine (roundToInt (gapX), pl.getY(), pl.getBottom());
            static const char* gmNames[] { "MUTE", "BRAKE", "SUCK", "SLAM", "FAKE", "SPIN", "FREEZE", "DIVE" };
            const int gm = jlimit (0, 7, (int) param (proc, "dsGapMode"));
            if (gapRect.getWidth() > 26.0f)
            {
                g.setFont (t.font (10.0f, true));
                g.drawText (gmNames[gm], gapRect.reduced (2.0f).toNearestInt(), Justification::centredBottom);
                if (param (proc, "dsTagOn") > 0.5f)
                {
                    g.setColour (t.pump);
                    g.drawText ("TAG", gapRect.reduced (2.0f).toNearestInt(), Justification::centredTop);
                }
            }
        }

        // Stacked rendered layer waveforms
        const float mid = pl.getCentreY();
        const float half = pl.getHeight() * 0.44f;
        const int cols = rip::DropStudio::PreviewData::kCols;

        auto drawWave = [&] (const std::array<float, rip::DropStudio::PreviewData::kCols>& data, Colour col, float alpha, float boost)
        {
            float maxV = 0.25f;
            for (float v : data) maxV = jmax (maxV, v);
            const float inv = 1.0f / maxV;
            Path p;
            p.startNewSubPath (pl.getX(), mid);
            for (int c = 0; c < cols; ++c)
            {
                const float x = pl.getX() + pl.getWidth() * (float) c / (float) (cols - 1);
                const float h = jlimit (0.0f, 1.0f, data[(size_t) c] * inv * boost) * half;
                p.lineTo (x, mid - h);
            }
            for (int c = cols; --c >= 0;)
            {
                const float x = pl.getX() + pl.getWidth() * (float) c / (float) (cols - 1);
                const float h = jlimit (0.0f, 1.0f, data[(size_t) c] * inv * boost) * half;
                p.lineTo (x, mid + h);
            }
            p.closeSubPath();
            g.setColour (col.withAlpha (alpha));
            g.fillPath (p);
            g.setColour (col.withAlpha (jmin (1.0f, alpha * 2.2f)));
            g.strokePath (p, PathStrokeType (1.0f));
        };

        if (param (proc, "dsNoiseOn") > 0.5f) drawWave (preview.noise,  t.filter(),  0.22f, 0.90f);
        if (param (proc, "dsToneOn")  > 0.5f) drawWave (preview.tone,   t.formant(), 0.24f, 0.92f);
        if (param (proc, "dsRollOn")  > 0.5f) drawWave (preview.roll,   t.comb(),    0.26f, 0.96f);
        if (param (proc, "dsImpOn")   > 0.5f) drawWave (preview.impact, t.distort(), 0.34f, 1.00f);
        if (param (proc, "dsDropSndOn") > 0.5f && proc.dropStudio.hasDropWav())
            drawWave (preview.dropSnd, t.pump, 0.36f, 1.00f);

        // Tension curve spline over build region
        {
            const int dropCol = jlimit (2, cols - 1, (int) std::round (preview.dropNorm * (float) cols));
            Path curve;
            for (int c = 0; c < dropCol; ++c)
            {
                const float x = pl.getX() + pl.getWidth() * (float) c / (float) (cols - 1);
                const float y = pl.getBottom() - preview.curve[(size_t) c] * (pl.getHeight() - 4.0f) - 2.0f;
                if (c == 0) curve.startNewSubPath (x, y);
                else        curve.lineTo (x, y);
            }
            if (t.glow > 0.0f)
            {
                g.setColour (t.ott().withAlpha (0.28f * t.glow));
                g.strokePath (curve, PathStrokeType (4.5f, PathStrokeType::curved, PathStrokeType::rounded));
            }
            g.setColour (t.ott());
            g.strokePath (curve, PathStrokeType (2.0f, PathStrokeType::curved, PathStrokeType::rounded));
        }

        // Visible direct-manipulation grab handles: pre-drop gap edge & curve belly
        if (gapX < dropX - 3.0f)
        {
            g.setColour (t.rug);
            g.fillRoundedRectangle (gapX - 2.5f, pl.getCentreY() - 10.0f, 5.0f, 20.0f, 2.5f);
        }
        {
            const int midC = jlimit (1, cols - 2, (int) std::round (preview.dropNorm * 0.5f * (float) cols));
            const float cx = pl.getX() + pl.getWidth() * (float) midC / (float) (cols - 1);
            const float cy = pl.getBottom() - preview.curve[(size_t) midC] * (pl.getHeight() - 4.0f) - 2.0f;
            g.setColour (t.card);
            g.fillEllipse (cx - 4.5f, cy - 4.5f, 9.0f, 9.0f);
            g.setColour (t.ott());
            g.drawEllipse (cx - 4.5f, cy - 4.5f, 9.0f, 9.0f, 1.6f);
        }

        // DROP vertical marker + pill badge
        {
            if (t.glow > 0.0f)
            {
                g.setColour (t.dump.withAlpha (0.30f * t.glow));
                g.fillRect (dropX - 3.0f, pl.getY(), 6.0f, pl.getHeight());
            }
            g.setColour (t.dump);
            g.fillRect (dropX - 1.0f, pl.getY(), 2.0f, pl.getHeight());
            const Rectangle<float> badge (dropX - 22.0f, pl.getY() + 2.0f, 44.0f, 15.0f);
            g.setColour (t.card.withAlpha (0.94f));
            g.fillRoundedRectangle (badge, 4.0f);
            g.setColour (t.dump);
            g.drawRoundedRectangle (badge, 4.0f, 1.0f);
            g.setFont (t.monoFont (9.5f, true));
            g.drawText ("DROP", badge.toNearestInt(), Justification::centred);
        }

        // Live playhead
        const int phase = proc.dropStudio.uiPhase.load();
        const float pos = proc.dropStudio.uiTimelinePos.load();
        if (phase != rip::DropStudio::PhaseIdle && pos > 0.0f)
        {
            const float px = pl.getX() + jlimit (0.0f, 1.0f, pos) * pl.getWidth();
            g.setColour (t.ink.withAlpha (0.35f));
            g.fillRect (px - 2.5f, pl.getY(), 5.0f, pl.getHeight());
            g.setColour (t.ink);
            g.fillRect (px - 0.75f, pl.getY(), 1.5f, pl.getHeight());
        }

        // Build -> Drop auto-morph pill when active
        if ((int) param (proc, "dsDropAutoMode") > 0 && (pl.getRight() - dropX) > 76.0f)
        {
            const int pct = roundToInt (param (proc, "dsDropMorph") * 100.0f);
            const String mTxt = "BUILD -> DROP " + String (pct) + "%";
            g.setFont (t.monoFont (9.5f, true));
            const float mw = jmin (pl.getRight() - dropX - 30.0f, (float) mTxt.length() * 6.0f + 12.0f);
            const Rectangle<float> mp (pl.getRight() - mw - 2.0f, pl.getY() + 2.0f, mw, 15.0f);
            g.setColour (t.card.withAlpha (0.86f));
            g.fillRoundedRectangle (mp, 4.0f);
            g.setColour (t.ott().withAlpha (0.85f));
            g.drawRoundedRectangle (mp, 4.0f, 0.9f);
            g.drawFittedText (mTxt, mp.toNearestInt(), Justification::centred, 1, 0.7f);
        }

        // Status readout anchored cleanly inside Impact region (or top-right clear of DROP pill)
        static const char* keys[] { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        const int kIdx = jlimit (0, 11, (int) param (proc, "dsKey"));
        const int bpm = roundToInt (proc.uiBpm.load() > 20.0 ? proc.uiBpm.load() : 140.0);
        String status = String (bpm) + " BPM | " + keys[kIdx] + " | ";
        Colour sCol = t.muted;
        if      (phase == rip::DropStudio::PhaseArmed)  { status += "ARMED"; sCol = t.rug; }
        else if (phase == rip::DropStudio::PhaseBuild)  { status += "BUILD " + String (proc.dropStudio.uiBuildBar.load(), 1); sCol = t.pump; }
        else if (phase == rip::DropStudio::PhaseGap)    { status += "GAP FX"; sCol = t.rug; }
        else if (phase == rip::DropStudio::PhaseImpact) { status += "DROP!"; sCol = t.dump; }
        else                                            { status += param (proc, "dsOn") > 0.5f ? "READY" : "OFF"; }

        g.setFont (t.monoFont (10.5f, true));
        const float sw = (float) status.length() * 6.4f + 12.0f;
        const Rectangle<float> statusPill (pl.getRight() - sw - 2.0f, pl.getBottom() - 18.0f, sw, 16.0f);
        g.setColour (t.card.withAlpha (0.86f));
        g.fillRoundedRectangle (statusPill, 4.0f);
        g.setColour (t.line);
        g.drawRoundedRectangle (statusPill, 4.0f, 0.8f);
        g.setColour (sCol);
        g.drawText (status, statusPill.toNearestInt(), Justification::centred);
    }

    rip::DropStudio::PreviewData preview;
    uint64_t lastHash = 0;
    double lastRenderMs = 0.0;
    int dragMode = 0;
    float lastDropMorph = -1.0f;
    int lastAutoMode = -1;
};

struct StudioLayerWaveView : Visual
{
    StudioLayerWaveView (UiContext& c, RipsawAudioProcessor& p, int layerIndex, const char* lvlId, ModulePanel::AccentFn fn)
        : Visual (c, p), layer (layerIndex), levelParam (lvlId), accentFn (fn) {}

    void tick() override
    {
        const auto s = proc.getDropStudioParams();
        const double bpm = proc.uiBpm.load() > 20.0 ? proc.uiBpm.load() : 140.0;
        const uint32_t wavTag = proc.dropStudio.hasDropWav()
                                    ? ((uint32_t) proc.dropStudio.getDropWavLabel().hashCode() ^ 0xA5A5u)
                                    : 0u;
        const uint64_t h = studioHash (s, bpm, ctx.theme.key, wavTag);
        const double now = Time::getMillisecondCounterHiRes();
        if (h != lastHash && (now - lastRenderMs >= 65.0))
        {
            lastHash = h;
            lastRenderMs = now;
            preview = rip::DropStudio::renderPreview (s, bpm, &proc.dropStudio);
            repaint();
        }
        else if (proc.dropStudio.uiPhase.load() != rip::DropStudio::PhaseIdle)
        {
            repaint();
        }
    }

    void paint (Graphics& g) override
    {
        if (lastHash == 0)
        {
            const auto s = proc.getDropStudioParams();
            const double bpm = proc.uiBpm.load() > 20.0 ? proc.uiBpm.load() : 140.0;
            const uint32_t wavTag = proc.dropStudio.hasDropWav()
                                        ? ((uint32_t) proc.dropStudio.getDropWavLabel().hashCode() ^ 0xA5A5u)
                                        : 0u;
            lastHash = studioHash (s, bpm, ctx.theme.key, wavTag);
            preview = rip::DropStudio::renderPreview (s, bpm, &proc.dropStudio);
        }

        const auto& t = ctx.theme;
        auto r = getLocalBounds().toFloat();
        drawWell (g, r, t);
        auto pl = r.reduced (5.0f, 4.0f);
        const auto col = (t.*accentFn)();

        const float dropX = pl.getX() + pl.getWidth() * preview.dropNorm;
        g.setColour (t.ink.withAlpha (0.08f));
        g.drawHorizontalLine (roundToInt (pl.getCentreY()), pl.getX(), pl.getRight());
        g.setColour (t.dump.withAlpha (0.45f));
        g.drawVerticalLine (roundToInt (dropX), pl.getY(), pl.getBottom());

        const auto& arr = layer == 0 ? preview.tone : (layer == 1 ? preview.noise : (layer == 2 ? preview.roll : preview.impact));
        float peak = 0.2f;
        for (float v : arr) peak = jmax (peak, v);
        const float lvlScale = 0.25f + 0.75f * jlimit (0.0f, 1.0f, param (proc, levelParam));
        const float inv = lvlScale / peak;
        const float mid = pl.getCentreY(), half = pl.getHeight() * 0.45f;
        const int cols = rip::DropStudio::PreviewData::kCols;

        Path body;
        body.startNewSubPath (pl.getX(), mid);
        for (int c = 0; c < cols; ++c)
            body.lineTo (pl.getX() + pl.getWidth() * (float) c / (float) (cols - 1), mid - jlimit (0.0f, 1.0f, arr[(size_t) c] * inv) * half);
        for (int c = cols; --c >= 0;)
            body.lineTo (pl.getX() + pl.getWidth() * (float) c / (float) (cols - 1), mid + jlimit (0.0f, 1.0f, arr[(size_t) c] * inv) * half);
        body.closeSubPath();

        if (t.glow > 0.0f)
        {
            g.setColour (col.withAlpha (0.2f * t.glow));
            g.strokePath (body, PathStrokeType (2.5f));
        }
        g.setColour (col.withAlpha (0.72f));
        g.fillPath (body);

        const int phase = proc.dropStudio.uiPhase.load();
        const float pos = proc.dropStudio.uiTimelinePos.load();
        if (phase != rip::DropStudio::PhaseIdle && pos > 0.0f)
        {
            const float px = pl.getX() + jlimit (0.0f, 1.0f, pos) * pl.getWidth();
            g.setColour (t.ink.withAlpha (0.85f));
            g.fillRect (px - 0.75f, pl.getY(), 1.5f, pl.getHeight());
        }
    }

    int layer;
    const char* levelParam;
    ModulePanel::AccentFn accentFn;
    rip::DropStudio::PreviewData preview;
    uint64_t lastHash = 0;
    double lastRenderMs = 0.0;
};

struct StudioFxView : Visual
{
    using Visual::Visual;

    void paint (Graphics& g) override
    {
        const auto& t = ctx.theme;
        auto r = getLocalBounds().toFloat();
        drawWell (g, r, t);
        auto pl = r.reduced (5.0f, 4.0f);
        const float dropX = pl.getX() + pl.getWidth() * rip::DropStudio::kDropNorm;

        g.setColour (t.dump.withAlpha (0.45f));
        g.drawVerticalLine (roundToInt (dropX), pl.getY(), pl.getBottom());

        const float hp = param (proc, "dsFxHp");
        const float wash = param (proc, "dsFxWash");
        const int tailMode = jlimit (0, 2, (int) param (proc, "dsFxTail"));
        const int shape = jlimit (0, 5, (int) param (proc, "dsCurveShape"));
        const float tension = param (proc, "dsTension");

        Path hpPath, washPath;
        constexpr int N = 72;
        for (int i = 0; i <= N; ++i)
        {
            const float u = (float) i / (float) N;
            const float x = pl.getX() + u * pl.getWidth();
            float hpY = pl.getBottom() - 2.0f;
            float wV = 0.0f;
            if (u <= rip::DropStudio::kDropNorm)
            {
                const float e = rip::studioEvalCurve (u / rip::DropStudio::kDropNorm, shape, tension);
                hpY = pl.getBottom() - e * hp * (pl.getHeight() - 4.0f) - 2.0f;
                wV = wash * std::pow (e, 1.35f);
            }
            else
            {
                const float tu = (u - rip::DropStudio::kDropNorm) / (1.0f - rip::DropStudio::kDropNorm);
                if (tailMode == 0)
                    wV = wash * jmax (0.0f, 1.0f - tu * 12.0f);
                else if (tailMode == 1)
                    wV = wash * std::exp (-tu * 2.5f);
                else
                {
                    const float duck = 1.0f - 0.8f * std::exp (-std::fmod (tu * 3.0f, 1.0f) * 5.0f);
                    wV = wash * std::exp (-tu * 2.2f) * duck;
                }
            }
            const float wY = pl.getBottom() - wV * (pl.getHeight() - 4.0f) - 2.0f;
            if (i == 0) { hpPath.startNewSubPath (x, hpY); washPath.startNewSubPath (x, wY); }
            else        { hpPath.lineTo (x, hpY);        washPath.lineTo (x, wY); }
        }

        Path washFill (washPath);
        washFill.lineTo (pl.getRight(), pl.getBottom());
        washFill.lineTo (pl.getX(), pl.getBottom());
        washFill.closeSubPath();
        g.setColour (t.holoCyan.withAlpha (0.24f));
        g.fillPath (washFill);
        g.setColour (t.holoCyan);
        g.strokePath (washPath, PathStrokeType (1.5f));

        g.setColour (t.phaser());
        g.strokePath (hpPath, PathStrokeType (1.8f));

        const int phase = proc.dropStudio.uiPhase.load();
        const float pos = proc.dropStudio.uiTimelinePos.load();
        if (phase != rip::DropStudio::PhaseIdle && pos > 0.0f)
        {
            const float px = pl.getX() + jlimit (0.0f, 1.0f, pos) * pl.getWidth();
            g.setColour (t.ink.withAlpha (0.85f));
            g.fillRect (px - 0.75f, pl.getY(), 1.5f, pl.getHeight());
        }
    }
};

//------------------------------------------------------------------------------
// Bass Synth views (Page 9: SYNTH)
struct SynthControlView : Visual
{
    void initInteractive() { setInterceptsMouseClicks (true, true); getProperties().set ("tip", "synKeyboard"); }

    SynthControlView (UiContext& c, RipsawAudioProcessor& p) : Visual (c, p)
    {
        initInteractive();
        if (auto* prm = dynamic_cast<AudioParameterChoice*> (p.apvts.getParameter ("synStyle")))
            styleBox.addItemList (prm->choices, 1);
        styleBox.getProperties().set ("tip", "synStyle");
        styleAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, "synStyle", styleBox);
        addAndMakeVisible (styleBox);

        forgeBtn.getProperties().set ("role", "cta");
        forgeBtn.getProperties().set ("tip", "synForge");
        forgeBtn.onClick = [this] { proc.forgeSynth (styleBox.getSelectedId() - 1); };
        addAndMakeVisible (forgeBtn);

        if (auto* prm = dynamic_cast<AudioParameterChoice*> (p.apvts.getParameter ("synFmOs")))
            fmOsBox.addItemList (prm->choices, 1);
        fmOsBox.getProperties().set ("tip", "synFmOs");
        fmOsAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, "synFmOs", fmOsBox);
        addAndMakeVisible (fmOsBox);

        mpeBtn.getProperties().set ("tip", "synMpe");
        mpeAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "synMpe", mpeBtn);
        addAndMakeVisible (mpeBtn);

        holdBtn.getProperties().set ("tip", "synAudition");
        holdBtn.setClickingTogglesState (true);
        holdBtn.onClick = [this]
        {
            holding = holdBtn.getToggleState();
            if (holding)
                if (auto* prm = proc.apvts.getParameter ("synOn"))
                    if (prm->getValue() < 0.5f) prm->setValueNotifyingHost (1.0f);
            if (holding) holdBtn.getProperties().set ("role", "live");
            else         holdBtn.getProperties().remove ("role");
            proc.bassSynth.triggerAudition (lastMidi, holding);
            holdBtn.repaint();
        };
        addAndMakeVisible (holdBtn);
    }

    ~SynthControlView() override
    {
        if (holding || kbdDownNote >= 0) proc.bassSynth.triggerAudition (lastMidi, false);
    }

    Rectangle<float> kbdRect() const
    {
        auto b = getLocalBounds().toFloat().reduced (6.0f, 5.0f);
        b.removeFromTop (56.0f);
        b.removeFromBottom (18.0f);
        return b;
    }

    int keyAt (Point<float> pos) const
    {
        const auto kb = kbdRect();
        if (! kb.contains (pos)) return -1;
        static constexpr int whiteMidi[15] { 24, 26, 28, 29, 31, 33, 35, 36, 38, 40, 41, 43, 45, 47, 48 };
        static constexpr int blackAfter[10] { 0, 1, 3, 4, 5, 7, 8, 10, 11, 12 };
        static constexpr int blackMidi[10]  { 25, 27, 30, 32, 34, 37, 39, 42, 44, 46 };
        const float kw = kb.getWidth() / 15.0f;
        const float bw = kw * 0.62f, bh = kb.getHeight() * 0.60f;
        if (pos.y <= kb.getY() + bh)
        {
            for (int b = 0; b < 10; ++b)
            {
                const float bx = kb.getX() + ((float) blackAfter[b] + 1.0f) * kw - bw * 0.5f;
                if (pos.x >= bx && pos.x <= bx + bw) return blackMidi[b];
            }
        }
        const int wi = jlimit (0, 14, (int) ((pos.x - kb.getX()) / jmax (1.0f, kw)));
        return whiteMidi[wi];
    }

    void triggerKey (int note)
    {
        if (note < 0 || note == kbdDownNote) return;
        if (auto* prm = proc.apvts.getParameter ("synOn"))
            if (prm->getValue() < 0.5f) prm->setValueNotifyingHost (1.0f);
        if (holding && kbdDownNote >= 0) proc.bassSynth.triggerAudition (kbdDownNote, false);
        kbdDownNote = note;
        lastMidi = note;
        proc.bassSynth.triggerAudition (note, true);
        repaint();
    }

    void mouseDown (const MouseEvent& e) override { triggerKey (keyAt (e.position)); }
    void mouseDrag (const MouseEvent& e) override { triggerKey (keyAt (e.position)); }
    void mouseUp (const MouseEvent&) override
    {
        if (kbdDownNote >= 0)
        {
            if (! holding) proc.bassSynth.triggerAudition (kbdDownNote, false);
            kbdDownNote = -1;
            repaint();
        }
    }

    void resized() override
    {
        auto b = getLocalBounds().reduced (6, 5);
        auto row1 = b.removeFromTop (24);
        styleBox.setBounds (row1.removeFromLeft (row1.getWidth() * 58 / 100));
        row1.removeFromLeft (5);
        forgeBtn.setBounds (row1);

        b.removeFromTop (4);
        auto row2 = b.removeFromTop (22);
        fmOsBox.setBounds (row2.removeFromLeft (row2.getWidth() * 48 / 100));
        row2.removeFromLeft (4);
        mpeBtn.setBounds (row2.removeFromLeft (52));
        row2.removeFromLeft (4);
        holdBtn.setBounds (row2);
    }

    void tick() override
    {
        if (lastKey != ctx.theme.key)
        {
            lastKey = ctx.theme.key;
            mpeBtn.setColour (ToggleButton::tickColourId, ctx.theme.filter());
        }
        repaint();
    }

    void paint (Graphics& g) override
    {
        const auto& t = ctx.theme;
        auto r = getLocalBounds().toFloat();
        drawWell (g, r, t);

        // 2-octave clickable audition keyboard (C1..C3)
        const auto kb = kbdRect();
        static constexpr int whiteMidi[15] { 24, 26, 28, 29, 31, 33, 35, 36, 38, 40, 41, 43, 45, 47, 48 };
        static constexpr int blackAfter[10] { 0, 1, 3, 4, 5, 7, 8, 10, 11, 12 };
        static constexpr int blackMidi[10]  { 25, 27, 30, 32, 34, 37, 39, 42, 44, 46 };
        const float kw = kb.getWidth() / 15.0f;
        const bool isActiveHold = holding || kbdDownNote >= 0;
        for (int w = 0; w < 15; ++w)
        {
            const bool lit = isActiveHold && whiteMidi[w] == lastMidi;
            Rectangle<float> kr (kb.getX() + (float) w * kw + 0.5f, kb.getY(), kw - 1.0f, kb.getHeight());
            g.setColour (lit ? t.pump : t.ink.withAlpha (0.85f));
            g.fillRoundedRectangle (kr, 2.0f);
            g.setColour (t.bg.withAlpha (0.55f));
            g.drawRoundedRectangle (kr, 2.0f, 0.8f);
        }
        const float bw = kw * 0.62f, bh = kb.getHeight() * 0.60f;
        for (int b = 0; b < 10; ++b)
        {
            const bool lit = isActiveHold && blackMidi[b] == lastMidi;
            Rectangle<float> br (kb.getX() + ((float) blackAfter[b] + 1.0f) * kw - bw * 0.5f, kb.getY(), bw, bh);
            g.setColour (lit ? t.filter() : t.bg);
            g.fillRoundedRectangle (br, 2.0f);
            g.setColour (t.line);
            g.drawRoundedRectangle (br, 2.0f, 0.8f);
        }

        auto meter = r.reduced (8.0f, 5.0f).removeFromBottom (14.0f);
        const int active = proc.bassSynth.uiActiveVoices.load();
        const float e1 = proc.bassSynth.uiEnv1.load();
        g.setColour (t.muted);
        g.setFont (t.font (10.0f, true));
        g.drawText ("V " + String (active) + "/8", meter.removeFromLeft (44.0f), Justification::centredLeft);

        const float segW = (meter.getWidth() - 7.0f * 3.0f) / 8.0f;
        const float segH = jmin (10.0f, meter.getHeight() - 2.0f);
        for (int i = 0; i < 8; ++i)
        {
            Rectangle<float> sr (meter.getX() + (float) i * (segW + 3.0f), meter.getCentreY() - segH * 0.5f, segW, segH);
            const bool lit = i < active;
            g.setColour (lit ? t.pump.withAlpha (0.45f + 0.55f * e1) : t.surface2);
            g.fillRoundedRectangle (sr, 2.0f);
        }
    }

    ComboBox styleBox, fmOsBox;
    ToggleButton mpeBtn { "MPE" };
    TextButton forgeBtn { "FORGE" }, holdBtn { "HOLD" };
    std::unique_ptr<AudioProcessorValueTreeState::ComboBoxAttachment> styleAtt, fmOsAtt;
    std::unique_ptr<AudioProcessorValueTreeState::ButtonAttachment> mpeAtt;
    bool holding = false;
    int lastMidi = 36, kbdDownNote = -1;
    String lastKey;
};

struct SynthWaveView : Visual
{
    SynthWaveView (UiContext& c, RipsawAudioProcessor& p, int slotIdx, ModulePanel::AccentFn fn)
        : Visual (c, p), slot (slotIdx), accentFn (fn)
    {
        setInterceptsMouseClicks (false, true);
        const String pre = slot == 0 ? "synA" : "synB";
        auto addSel = [&] (ComboBox& box, std::unique_ptr<AudioProcessorValueTreeState::ComboBoxAttachment>& att, const String& id)
        {
            if (auto* prm = dynamic_cast<AudioParameterChoice*> (p.apvts.getParameter (id)))
                box.addItemList (prm->choices, 1);
            box.getProperties().set ("tip", id);
            att = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, id, box);
            addAndMakeVisible (box);
        };
        addSel (warpBox, warpAtt, pre + "WarpMode");
        addSel (uniBox,  uniAtt,  pre + "UniMode");
        addSel (filtBox, filtAtt, pre + "FiltTgt");
    }

    void resized() override
    {
        auto b = getLocalBounds().reduced (6, 5);
        auto bot = b.removeFromBottom (22);
        const int w1 = bot.getWidth() * 36 / 100, w2 = bot.getWidth() * 34 / 100;
        warpBox.setBounds (bot.removeFromLeft (w1)); bot.removeFromLeft (3);
        uniBox.setBounds (bot.removeFromLeft (w2));  bot.removeFromLeft (3);
        filtBox.setBounds (bot);
    }

    void tick() override { repaint(); }

    void paint (Graphics& g) override
    {
        const auto& t = ctx.theme;
        const auto col = (t.*accentFn)();
        auto r = getLocalBounds().toFloat();
        drawWell (g, r, t);

        auto pl = r.reduced (6.0f, 6.0f);
        pl.removeFromBottom (26.0f);

        const auto sp = proc.getSynthParams();
        const auto& osc = slot == 0 ? sp.oscA : sp.oscB;
        float posNow = osc.pos, warpNow = osc.warp;
        if (const float mp = proc.uiModNorm[(size_t) (slot == 0 ? 60 : 63)].load(); mp >= 0.0f) posNow = mp;
        if (const float mw = proc.uiModNorm[(size_t) (slot == 0 ? 61 : 64)].load(); mw >= 0.0f) warpNow = mw;

        std::array<float, 128> pts {};
        rip::WavetableBank::renderPreview (&proc.bassSynth.bank, slot, osc.wave, posNow, osc.warpMode, warpNow, pts);

        g.setColour (t.line.withMultipliedAlpha (0.7f));
        g.drawHorizontalLine (roundToInt (pl.getCentreY()), pl.getX(), pl.getRight());

        Path p;
        for (int i = 0; i < 128; ++i)
        {
            const float x = pl.getX() + (float) i / 127.0f * pl.getWidth();
            const float y = pl.getCentreY() - pts[(size_t) i] * pl.getHeight() * 0.42f;
            if (i == 0) p.startNewSubPath (x, y);
            else        p.lineTo (x, y);
        }
        Path fill (p);
        fill.lineTo (pl.getRight(), pl.getCentreY());
        fill.lineTo (pl.getX(), pl.getCentreY());
        fill.closeSubPath();
        g.setColour (col.withAlpha (osc.on ? 0.22f : 0.07f));
        g.fillPath (fill);
        if (osc.on && t.glow > 0.0f)
        {
            g.setColour (col.withAlpha (0.25f * t.glow));
            g.strokePath (p, PathStrokeType (4.0f));
        }
        g.setColour (osc.on ? col : t.muted);
        g.strokePath (p, PathStrokeType (1.8f));

        String tag = osc.wave == rip::WavetableBank::kUserIndex ? proc.getSynthFileName (slot) : ("POS " + String (roundToInt (posNow * 100.0f)) + "%");
        if (tag.isEmpty()) tag = "NO WAV";
        g.setColour (t.muted);
        g.setFont (t.font (10.0f, true));
        g.drawText (tag, pl.reduced (2.0f, 0.0f), Justification::topRight, true);
    }

    int slot = 0;
    ModulePanel::AccentFn accentFn;
    ComboBox warpBox, uniBox, filtBox;
    std::unique_ptr<AudioProcessorValueTreeState::ComboBoxAttachment> warpAtt, uniAtt, filtAtt;
};

struct SynthSubNzView : Visual
{
    SynthSubNzView (UiContext& c, RipsawAudioProcessor& p, std::function<void()> onLoadNz)
        : Visual (c, p), loadCallback (std::move (onLoadNz))
    {
        setInterceptsMouseClicks (false, true);
        auto addT = [&] (ToggleButton& b, std::unique_ptr<AudioProcessorValueTreeState::ButtonAttachment>& att, const String& id)
        {
            b.getProperties().set ("tip", id);
            addAndMakeVisible (b);
            att = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, id, b);
        };
        auto addC = [&] (ComboBox& box, std::unique_ptr<AudioProcessorValueTreeState::ComboBoxAttachment>& att, const String& id)
        {
            if (auto* prm = dynamic_cast<AudioParameterChoice*> (p.apvts.getParameter (id)))
                box.addItemList (prm->choices, 1);
            box.getProperties().set ("tip", id);
            addAndMakeVisible (box);
            att = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, id, box);
        };
        addT (subOnBtn, subOnAtt, "synSubOn");
        addT (subDirBtn, subDirAtt, "synSubDirect");
        addT (nzOnBtn, nzOnAtt, "synNzOn");
        addT (inFiltBtn, inFiltAtt, "synAudioToFilt");
        addC (subFiltBox, subFiltAtt, "synSubFiltTgt");
        addC (nzFiltBox, nzFiltAtt, "synNzFiltTgt");
        addC (nzTypeBox, nzTypeAtt, "synNzType");

        loadNzBtn.getProperties().set ("tip", "synLoadNz");
        loadNzBtn.onClick = [this] { if (loadCallback) loadCallback(); };
        addAndMakeVisible (loadNzBtn);
    }

    void resized() override
    {
        auto b = getLocalBounds().reduced (6, 6);
        auto rows = b.removeFromBottom (80);
        auto r1 = rows.removeFromTop (24);
        subOnBtn.setBounds (r1.removeFromLeft (r1.getWidth() * 32 / 100));
        subDirBtn.setBounds (r1.removeFromLeft (r1.getWidth() * 48 / 100));
        subFiltBox.setBounds (r1);
        rows.removeFromTop (4);
        auto r2 = rows.removeFromTop (24);
        nzOnBtn.setBounds (r2.removeFromLeft (r2.getWidth() * 34 / 100));
        inFiltBtn.setBounds (r2.removeFromLeft (r2.getWidth() * 46 / 100));
        nzFiltBox.setBounds (r2);
        rows.removeFromTop (4);
        auto r3 = rows;
        loadNzBtn.setBounds (r3.removeFromRight (44));
        r3.removeFromRight (4);
        nzTypeBox.setBounds (r3);
    }

    void tick() override
    {
        if (lastKey != ctx.theme.key)
        {
            lastKey = ctx.theme.key;
            for (auto* b : { &subOnBtn, &subDirBtn, &nzOnBtn, &inFiltBtn })
                b->setColour (ToggleButton::tickColourId, ctx.theme.distort());
        }
        repaint();
    }

    void paint (Graphics& g) override
    {
        const auto& t = ctx.theme;
        auto r = getLocalBounds().toFloat();
        drawWell (g, r, t);
        auto pl = r.reduced (6.0f, 6.0f);
        pl.removeFromBottom (84.0f);

        const auto sp = proc.getSynthParams();
        g.setColour (t.line);
        g.drawHorizontalLine (roundToInt (pl.getCentreY()), pl.getX(), pl.getRight());
        Path subP;
        const int halfW = (int) (pl.getWidth() * 0.55f);
        for (int i = 0; i <= 48; ++i)
        {
            const float u = (float) i / 48.0f;
            const float x = pl.getX() + u * (float) halfW;
            const float wp = rip::kTwoPi * u;
            float s = std::sin (wp);
            if (sp.subShape == 1)      s = 1.0f - 4.0f * std::abs (u - 0.5f);
            else if (sp.subShape == 2) s = 2.0f * u - 1.0f;
            else if (sp.subShape == 3) s = 0.78f * std::sin (wp) + 0.25f * std::sin (2.0f * wp) + 0.12f * std::sin (3.0f * wp);
            const float y = pl.getCentreY() - s * sp.subLvl * pl.getHeight() * 0.42f;
            if (i == 0) subP.startNewSubPath (x, y); else subP.lineTo (x, y);
        }
        g.setColour (sp.subOn ? t.distort() : t.muted);
        g.strokePath (subP, PathStrokeType (1.8f));

        // noise burst bars on right
        const float nx0 = pl.getX() + (float) halfW + 8.0f;
        const float nw = jmax (20.0f, pl.getRight() - nx0);
        for (int b = 0; b < 14; ++b)
        {
            const float u = (float) b / 13.0f;
            const float mag = jlimit (0.08f, 1.0f, (1.0f - std::abs (u - sp.nzTone) * 1.4f)) * (sp.nzOn ? 0.35f + 0.65f * sp.nzLvl : 0.15f);
            const float bh = mag * pl.getHeight() * 0.8f;
            g.setColour ((sp.nzOn ? t.filter() : t.muted).withAlpha (0.75f));
            g.fillRoundedRectangle (nx0 + u * (nw - 3.0f), pl.getCentreY() - bh * 0.5f, 3.0f, bh, 1.5f);
        }
    }

    ToggleButton subOnBtn { "SUB" }, subDirBtn { "DIR" }, nzOnBtn { "NZ" }, inFiltBtn { "IN>F" };
    ComboBox nzTypeBox, subFiltBox, nzFiltBox;
    TextButton loadNzBtn { "WAV" };
    std::unique_ptr<AudioProcessorValueTreeState::ButtonAttachment> subOnAtt, subDirAtt, nzOnAtt, inFiltAtt;
    std::unique_ptr<AudioProcessorValueTreeState::ComboBoxAttachment> nzTypeAtt, subFiltAtt, nzFiltAtt;
    std::function<void()> loadCallback;
    String lastKey;
};

struct SynthFilterView : Visual
{
    SynthFilterView (UiContext& c, RipsawAudioProcessor& p) : Visual (c, p)
    {
        setInterceptsMouseClicks (false, true);
        if (auto* prm = dynamic_cast<AudioParameterChoice*> (p.apvts.getParameter ("synFAMode")))
            modeABox.addItemList (prm->choices, 1);
        if (auto* prm = dynamic_cast<AudioParameterChoice*> (p.apvts.getParameter ("synFBMode")))
            modeBBox.addItemList (prm->choices, 1);
        modeABox.getProperties().set ("tip", "synFAMode");
        modeBBox.getProperties().set ("tip", "synFBMode");
        attA = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, "synFAMode", modeABox);
        attB = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, "synFBMode", modeBBox);
        addAndMakeVisible (modeABox);
        addAndMakeVisible (modeBBox);
    }

    void resized() override
    {
        auto b = getLocalBounds().reduced (6, 6);
        auto top = b.removeFromTop (24);
        modeABox.setBounds (top.removeFromLeft (top.getWidth() / 2 - 4));
        top.removeFromLeft (8);
        modeBBox.setBounds (top);
    }

    void tick() override { repaint(); }

    void paint (Graphics& g) override
    {
        const auto& t = ctx.theme;
        auto r = getLocalBounds().toFloat();
        drawWell (g, r, t);
        auto pl = r.reduced (6.0f, 6.0f);
        pl.removeFromTop (28.0f);

        auto sp = proc.getSynthParams();
        if (const float ca = proc.uiModNorm[68].load(); ca >= 0.0f)
            if (auto* prm = proc.apvts.getParameter ("synFACut")) sp.fA.cut = prm->convertFrom0to1 (ca);
        if (const float ra = proc.uiModNorm[69].load(); ra >= 0.0f) sp.fA.res = ra * 0.95f;
        if (const float cb = proc.uiModNorm[70].load(); cb >= 0.0f)
            if (auto* prm = proc.apvts.getParameter ("synFBCut")) sp.fB.cut = prm->convertFrom0to1 (cb);
        if (const float rb = proc.uiModNorm[71].load(); rb >= 0.0f) sp.fB.res = rb * 0.95f;

        const float env2 = proc.bassSynth.uiEnv2.load();
        const float modCutA = jlimit (20.0f, 18500.0f, sp.fA.cut * std::exp2 (env2 * sp.fA.env * 5.0f));
        const float modCutB = jlimit (20.0f, 18500.0f, sp.fB.cut * std::exp2 (env2 * sp.fB.env * 5.0f));

        // 0 dB reference line
        const float y0db = pl.getBottom() - pl.getHeight() * 0.45f;
        g.setColour (t.line.withMultipliedAlpha (0.7f));
        g.drawHorizontalLine (roundToInt (y0db), pl.getX(), pl.getRight());

        Path pA, pC;
        constexpr int N = 96;
        for (int i = 0; i <= N; ++i)
        {
            const float u = (float) i / (float) N;
            const float f = 25.0f * std::pow (18000.0f / 25.0f, u);
            const float x = pl.getX() + u * pl.getWidth();
            auto mapY = [&] (float mag)
            {
                const float db = Decibels::gainToDecibels (jmax (1.0e-4f, mag), -48.0f);
                const float ny = jlimit (-0.1f, 1.15f, (db + 36.0f) / 54.0f);
                return pl.getBottom() - ny * pl.getHeight();
            };
            const float magA = rip::VoiceFilter::singleMag (f, sp.fA.mode, modCutA, sp.fA.res);
            const auto spMod = [&] { auto s = sp; s.fA.cut = modCutA; s.fB.cut = modCutB; return s; }();
            const float magC = rip::VoiceFilter::evalResponse (spMod, f);
            const float yA = mapY (magA), yC = mapY (magC);
            if (i == 0) { pA.startNewSubPath (x, yA); pC.startNewSubPath (x, yC); }
            else        { pA.lineTo (x, yA);        pC.lineTo (x, yC); }
        }
        Path fill (pC);
        fill.lineTo (pl.getRight(), pl.getBottom());
        fill.lineTo (pl.getX(), pl.getBottom());
        fill.closeSubPath();
        g.setColour ((sp.filtOn ? t.comb() : t.muted).withAlpha (0.20f));
        g.fillPath (fill);
        g.setColour (t.muted.withAlpha (0.55f));
        g.strokePath (pA, PathStrokeType (1.0f));
        g.setColour (sp.filtOn ? t.comb() : t.muted);
        g.strokePath (pC, PathStrokeType (2.0f));
    }

    ComboBox modeABox, modeBBox;
    std::unique_ptr<AudioProcessorValueTreeState::ComboBoxAttachment> attA, attB;
};

struct SynthEnvView : Visual
{
    SynthEnvView (UiContext& c, RipsawAudioProcessor& p) : Visual (c, p)
    {
        setInterceptsMouseClicks (true, true);
        const char* names[3] { "1 AMP", "2 FILT", "3 PITCH" };
        const char* ids[3][5] {
            { "synE1A", "synE1D", "synE1S", "synE1R", "synE1C" },
            { "synE2A", "synE2D", "synE2S", "synE2R", "synE2C" },
            { "synE3A", "synE3D", "synE3S", "synE3R", "synE3Amt" }
        };
        const char* labs[3][5] {
            { "Attack", "Decay", "Sustain", "Release", "Curve" },
            { "Attack", "Decay", "Sustain", "Release", "Curve" },
            { "Attack", "Decay", "Sustain", "Release", "Pitch" }
        };
        for (int b = 0; b < 3; ++b)
        {
            tabBtn[b].setButtonText (names[b]);
            tabBtn[b].onClick = [this, b] { setTab (b); };
            tabBtn[b].getProperties().set ("tip", "synEnvTab");
            addAndMakeVisible (tabBtn[b]);
            for (int k = 0; k < 5; ++k)
            {
                knobs[b][k] = std::make_unique<Knob> (p.apvts, ids[b][k], labs[b][k], false);
                knobs[b][k]->uiCtx = &c;
                addChildComponent (*knobs[b][k]);
            }
        }
        setTab (0);
    }

    void setTab (int b)
    {
        activeTab = jlimit (0, 2, b);
        for (int i = 0; i < 3; ++i)
        {
            tabBtn[i].getProperties().set ("role", i == activeTab ? "tab" : "tabOff");
            tabBtn[i].repaint();
            for (int k = 0; k < 5; ++k) knobs[i][k]->setVisible (i == activeTab);
        }
        repaint();
    }

    void resized() override
    {
        auto b = getLocalBounds().reduced (4, 4);
        auto top = b.removeFromTop (24);
        const int tw = (top.getWidth() - 8) / 3;
        for (int i = 0; i < 3; ++i)
        {
            tabBtn[i].setBounds (top.removeFromLeft (tw));
            top.removeFromLeft (4);
        }
        auto kg = b.removeFromBottom (164);
        const int rowH = 82, cw = kg.getWidth() / 3;
        for (int bank = 0; bank < 3; ++bank)
            for (int k = 0; k < 5; ++k)
                knobs[bank][k]->setBounds (kg.getX() + (k % 3) * cw, kg.getY() + (k / 3) * rowH, cw, rowH);
    }

    void tick() override
    {
        if (lastKey != ctx.theme.key)
        {
            lastKey = ctx.theme.key;
            for (int b = 0; b < 3; ++b)
                for (int k = 0; k < 5; ++k)
                    knobs[b][k]->setColours (ctx.theme.filter(), ctx.theme.label(), ctx.theme.ink);
        }
        repaint();
    }

    Rectangle<float> graphRect() const
    {
        auto r = getLocalBounds().toFloat().reduced (6.0f, 6.0f);
        r.removeFromTop (28.0f);
        r.removeFromBottom (168.0f);
        return r;
    }

    void mouseDown (const MouseEvent& e) override
    {
        if (! graphRect().contains (e.position)) return;
        const String pre = activeTab == 0 ? "synE1" : (activeTab == 1 ? "synE2" : "synE3");
        for (const char* suf : { "A", "D", "S", "R" })
            if (auto* prm = proc.apvts.getParameter (pre + suf)) prm->beginChangeGesture();
        draggingCurve = true;
        applyCurveDrag (e.position);
    }

    void mouseDrag (const MouseEvent& e) override
    {
        if (draggingCurve) applyCurveDrag (e.position);
    }

    void mouseUp (const MouseEvent&) override
    {
        if (! draggingCurve) return;
        const String pre = activeTab == 0 ? "synE1" : (activeTab == 1 ? "synE2" : "synE3");
        for (const char* suf : { "A", "D", "S", "R" })
            if (auto* prm = proc.apvts.getParameter (pre + suf)) prm->endChangeGesture();
        draggingCurve = false;
    }

    void applyCurveDrag (Point<float> pos)
    {
        const auto gr = graphRect();
        if (! gr.contains (pos)) return;
        const float u = jlimit (0.0f, 1.0f, (pos.x - gr.getX()) / jmax (1.0f, gr.getWidth()));
        const float v = jlimit (0.0f, 1.0f, 1.0f - (pos.y - gr.getY()) / jmax (1.0f, gr.getHeight()));
        const String pre = activeTab == 0 ? "synE1" : (activeTab == 1 ? "synE2" : "synE3");
        auto set01 = [&] (const String& id, float val)
        {
            if (auto* prm = proc.apvts.getParameter (id)) prm->setValueNotifyingHost (jlimit (0.0f, 1.0f, val));
        };
        if (u < 0.30f)      set01 (pre + "A", u / 0.30f);
        else if (u < 0.72f) { set01 (pre + "D", (u - 0.30f) / 0.42f); set01 (pre + "S", v); }
        else                set01 (pre + "R", (u - 0.72f) / 0.28f);
    }

    void paint (Graphics& g) override
    {
        const auto& t = ctx.theme;
        const auto gr = graphRect();
        drawWell (g, gr, t);
        auto pl = gr.reduced (6.0f, 6.0f);

        const String pre = activeTab == 0 ? "synE1" : (activeTab == 1 ? "synE2" : "synE3");
        auto normOf = [&] (const String& id) {
            if (auto* prm = proc.apvts.getParameter (id)) return prm->convertTo0to1 (proc.apvts.getRawParameterValue (id)->load());
            return 0.5f;
        };
        const float aN = normOf (pre + "A"), dN = normOf (pre + "D"), sN = normOf (pre + "S"), rN = normOf (pre + "R");
        const float x0 = pl.getX(), xA = x0 + pl.getWidth() * (0.04f + 0.26f * aN);
        const float xD = xA + pl.getWidth() * (0.06f + 0.32f * dN);
        const float xS = jmax (xD + 8.0f, pl.getX() + pl.getWidth() * 0.72f);
        const float xR = jmin (pl.getRight(), xS + pl.getWidth() * (0.05f + 0.23f * rN));
        const float yBot = pl.getBottom(), yTop = pl.getY(), ySus = yBot - sN * pl.getHeight();

        Path ep;
        ep.startNewSubPath (x0, yBot);
        ep.quadraticTo ((x0 + xA) * 0.5f, (yBot + yTop) * 0.45f, xA, yTop);
        ep.quadraticTo ((xA + xD) * 0.5f, ySus + (yTop - ySus) * 0.25f, xD, ySus);
        ep.lineTo (xS, ySus);
        ep.quadraticTo ((xS + xR) * 0.5f, ySus + (yBot - ySus) * 0.4f, xR, yBot);

        Path fill (ep); fill.lineTo (x0, yBot); fill.closeSubPath();
        g.setColour (t.filter().withAlpha (0.22f)); g.fillPath (fill);
        g.setColour (t.filter()); g.strokePath (ep, PathStrokeType (2.0f));

        // Draggable ADSR handles
        for (const auto pt : { Point<float> (xA, yTop), Point<float> (xD, ySus), Point<float> (xR, yBot) })
        {
            g.setColour (t.card);
            g.fillEllipse (pt.x - 3.5f, pt.y - 3.5f, 7.0f, 7.0f);
            g.setColour (t.filter());
            g.drawEllipse (pt.x - 3.5f, pt.y - 3.5f, 7.0f, 7.0f, 1.4f);
        }

        // live readout meter dot on the envelope curve
        const float curVal = activeTab == 0 ? proc.bassSynth.uiEnv1.load()
                                            : (activeTab == 1 ? proc.bassSynth.uiEnv2.load() : proc.bassSynth.uiEnv3.load());
        if (curVal > 0.005f)
        {
            const float yDot = yBot - jlimit (0.0f, 1.0f, curVal) * pl.getHeight();
            g.setColour (t.ink);
            g.fillEllipse (xD - 3.5f, yDot - 3.5f, 7.0f, 7.0f);
        }
    }

    TextButton tabBtn[3];
    std::unique_ptr<Knob> knobs[3][5];
    int activeTab = 0;
    bool draggingCurve = false;
    String lastKey;
};

//------------------------------------------------------------------------------
// Colour Bass views (Page 10: COLOUR)
struct ColourControlView : Visual
{
    ColourControlView (UiContext& c, RipsawAudioProcessor& p) : Visual (c, p)
    {
        setInterceptsMouseClicks (false, true);

        if (auto* prm = dynamic_cast<AudioParameterChoice*> (p.apvts.getParameter ("cbStyle")))
            styleBox.addItemList (prm->choices, 1);
        styleBox.getProperties().set ("tip", "cbStyle");
        styleAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, "cbStyle", styleBox);
        addAndMakeVisible (styleBox);

        forgeBtn.getProperties().set ("role", "cta");
        forgeBtn.getProperties().set ("tip", "cbForge");
        forgeBtn.onClick = [this]
        {
            proc.forgeColour (jmax (0, styleBox.getSelectedId() - 1));
            if (onFlash) onFlash ("Forged Colour Bass patch: " + styleBox.getText());
        };
        addAndMakeVisible (forgeBtn);

        auto addSel = [this] (ComboBox& box, std::unique_ptr<AudioProcessorValueTreeState::ComboBoxAttachment>& att, const char* id)
        {
            if (auto* ap = dynamic_cast<AudioParameterChoice*> (proc.apvts.getParameter (id)))
                box.addItemList (ap->choices, 1);
            box.getProperties().set ("tip", id);
            addAndMakeVisible (box);
            att = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, id, box);
        };

        addSel (routeBox, routeAtt, "cbRoute");
        addSel (modeBox, modeAtt, "cbHarmMode");
        addSel (keyBox, keyAtt, "cbKey");
        addSel (chordBox, chordAtt, "cbChord");
        addSel (progBox, progAtt, "cbProgPreset");
        addSel (barsBox, barsAtt, "cbProgBars");

        progBox.onChange = [this]
        {
            const int id = progBox.getSelectedId() - 1;
            if (id > 0) proc.applyColourProgPreset (id);
        };
        keyBox.onChange = [this]
        {
            const int pid = (int) proc.apvts.getRawParameterValue ("cbProgPreset")->load();
            if (pid > 0) proc.applyColourProgPreset (pid);
        };

        holdBtn.getProperties().set ("tip", "cbMidiHold");
        addAndMakeVisible (holdBtn);
        holdAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "cbMidiHold", holdBtn);
    }

    void resized() override
    {
        auto b = getLocalBounds().reduced (6, 6);
        auto r1 = b.removeFromTop (28);
        styleBox.setBounds (r1.removeFromLeft (r1.getWidth() * 62 / 100));
        r1.removeFromLeft (6);
        forgeBtn.setBounds (r1);

        b.removeFromTop (6);
        auto r2 = b.removeFromTop (28);
        routeBox.setBounds (r2.removeFromLeft (86));
        r2.removeFromLeft (5);
        holdBtn.setBounds (r2.removeFromRight (64));
        r2.removeFromRight (4);
        modeBox.setBounds (r2);

        b.removeFromTop (6);
        auto r3 = b.removeFromTop (28);
        keyBox.setBounds (r3.removeFromLeft (66));
        r3.removeFromLeft (6);
        chordBox.setBounds (r3);

        b.removeFromTop (6);
        auto r4 = b.removeFromTop (28);
        barsBox.setBounds (r4.removeFromRight (78));
        r4.removeFromRight (6);
        progBox.setBounds (r4);
    }

    void tick() override
    {
        if (lastKey != ctx.theme.key)
        {
            lastKey = ctx.theme.key;
            holdBtn.setColour (ToggleButton::tickColourId, ctx.theme.ott());
        }
        repaint();
    }

    void paint (Graphics& g) override
    {
        const auto& t = ctx.theme;
        auto r = getLocalBounds().toFloat();
        drawWell (g, r, t);

        auto meter = r.reduced (8.0f, 8.0f).removeFromBottom (46.0f);
        const float energy = proc.colourEngine.uiResEnergy.load();
        const bool on = param (proc, "cbOn") > 0.5f;
        const bool spec = on && param (proc, "cbBlend") < 0.995f;
        const int route = (int) param (proc, "cbRoute");

        g.setColour (t.muted);
        g.setFont (t.font (11.5f, true));
        const String tag = ! on ? "BYPASSED"
                                : (String (route == 0 ? "PRE-OTT" : "POST-FX") + (spec ? "  |  STFT 2048" : "  |  0-LATENCY"));
        g.drawText (tag, meter.removeFromTop (16.0f), Justification::centredLeft);

        meter.removeFromTop (6.0f);
        auto bar = meter.removeFromTop (12.0f);
        g.setColour (t.surface2);
        g.fillRoundedRectangle (bar, 4.0f);
        auto fill = bar.withWidth (bar.getWidth() * jlimit (0.0f, 1.0f, energy));
        g.setGradientFill (spectrumGradient (t, bar.getX(), bar.getRight(), on ? 0.9f : 0.25f));
        g.fillRoundedRectangle (fill, 4.0f);
        g.setColour (t.line);
        g.drawRoundedRectangle (bar, 4.0f, 1.0f);
    }

    ComboBox styleBox, routeBox, modeBox, keyBox, chordBox, progBox, barsBox;
    TextButton forgeBtn { "FORGE" };
    ToggleButton holdBtn { "HOLD" };
    std::unique_ptr<AudioProcessorValueTreeState::ComboBoxAttachment> styleAtt, routeAtt, modeAtt, keyAtt, chordAtt, progAtt, barsAtt;
    std::unique_ptr<AudioProcessorValueTreeState::ButtonAttachment> holdAtt;
    std::function<void (const String&)> onFlash;
    String lastKey;
};

struct ColourHarmonyView : Visual
{
    ColourHarmonyView (UiContext& c, RipsawAudioProcessor& p) : Visual (c, p)
    {
        setInterceptsMouseClicks (true, false);
        getProperties().set ("tip", "cbHarmony");
    }

    void tick() override { repaint(); }

    void mouseDown (const MouseEvent& e) override
    {
        const auto b = getLocalBounds().toFloat().reduced (6.0f, 5.0f);
        auto bot = b;
        bot.removeFromTop (b.getHeight() * 0.46f + 6.0f);
        auto pianoR = bot.removeFromLeft (bot.getWidth() * 0.56f);
        bot.removeFromLeft (10.0f);
        auto progR = bot;

        if (pianoR.contains (e.position))
        {
            const int pc = hitTestPiano (pianoR, e.position);
            if (pc >= 0)
            {
                int mask = roundToInt (proc.apvts.getRawParameterValue ("cbCustomMask")->load());
                mask ^= (1 << pc);
                if (mask == 0) mask = (1 << pc);
                if (auto* prm = proc.apvts.getParameter ("cbCustomMask"))
                    prm->setValueNotifyingHost (prm->convertTo0to1 ((float) mask));
                if (auto* hm = proc.apvts.getParameter ("cbHarmMode"))
                    hm->setValueNotifyingHost (hm->convertTo0to1 (2.0f)); // switch to Custom Keys
                repaint();
            }
            return;
        }

        if (progR.contains (e.position))
        {
            const float stepW = (progR.getWidth() - 18.0f) / 4.0f;
            int hit = -1;
            for (int i = 0; i < 4; ++i)
            {
                Rectangle<float> card (progR.getX() + (float) i * (stepW + 6.0f), progR.getY(), stepW, progR.getHeight());
                if (card.contains (e.position)) { hit = i; break; }
            }
            if (hit >= 0) showStepMenu (hit, progR);
        }
    }

    void showStepMenu (int stepIdx, Rectangle<float> area)
    {
        const String pfx = "cbP" + String (stepIdx + 1);
        const int curR = (int) proc.apvts.getRawParameterValue (pfx + "Root")->load();
        const int curQ = (int) proc.apvts.getRawParameterValue (pfx + "Qual")->load();
        const auto keys = rip::colourKeyNames();
        const auto quals = rip::colourChordNames();
        const auto progs = rip::colourProgNames();

        PopupMenu m;
        m.addSectionHeader ("STEP " + String (stepIdx + 1) + "  -  " + keys[jlimit (0, 11, curR)] + rip::colourChordShortNames()[jlimit (0, 13, curQ)]);

        PopupMenu rootMenu;
        for (int k = 0; k < keys.size(); ++k)
            rootMenu.addItem (keys[k], true, k == curR, [this, pfx, k]
            {
                if (auto* prm = proc.apvts.getParameter (pfx + "Root")) prm->setValueNotifyingHost (prm->convertTo0to1 ((float) k));
                if (auto* pp = proc.apvts.getParameter ("cbProgPreset")) pp->setValueNotifyingHost (0.0f);
                if (auto* hm = proc.apvts.getParameter ("cbHarmMode")) hm->setValueNotifyingHost (hm->convertTo0to1 (1.0f));
            });
        m.addSubMenu ("Root Note", rootMenu);

        PopupMenu qualMenu;
        for (int q = 0; q < quals.size(); ++q)
            qualMenu.addItem (quals[q], true, q == curQ, [this, pfx, q]
            {
                if (auto* prm = proc.apvts.getParameter (pfx + "Qual")) prm->setValueNotifyingHost (prm->convertTo0to1 ((float) q));
                if (auto* pp = proc.apvts.getParameter ("cbProgPreset")) pp->setValueNotifyingHost (0.0f);
                if (auto* hm = proc.apvts.getParameter ("cbHarmMode")) hm->setValueNotifyingHost (hm->convertTo0to1 (1.0f));
            });
        m.addSubMenu ("Chord Quality", qualMenu);

        PopupMenu progMenu;
        for (int p = 1; p < progs.size(); ++p)
            progMenu.addItem (progs[p], [this, p]
            {
                if (auto* pp = proc.apvts.getParameter ("cbProgPreset")) pp->setValueNotifyingHost (pp->convertTo0to1 ((float) p));
                proc.applyColourProgPreset (p);
                if (auto* hm = proc.apvts.getParameter ("cbHarmMode")) hm->setValueNotifyingHost (hm->convertTo0to1 (1.0f));
            });
        m.addSeparator();
        m.addSubMenu ("Load Progression Preset", progMenu);

        m.showMenuAsync (PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (area.toNearestInt())));
    }

    int hitTestPiano (Rectangle<float> r, Point<float> pt) const noexcept
    {
        static constexpr int whitePc[7] { 0, 2, 4, 5, 7, 9, 11 };
        static constexpr int blackPc[5] { 1, 3, 6, 8, 10 };
        static constexpr float blackX[5] { 1.0f, 2.0f, 4.0f, 5.0f, 6.0f };
        const float kw = r.getWidth() / 7.0f;
        const float bw = kw * 0.62f, bh = r.getHeight() * 0.60f;
        for (int b = 0; b < 5; ++b)
        {
            Rectangle<float> br (r.getX() + blackX[b] * kw - bw * 0.5f, r.getY(), bw, bh);
            if (br.contains (pt)) return blackPc[b];
        }
        const int wi = jlimit (0, 6, (int) ((pt.x - r.getX()) / kw));
        return whitePc[wi];
    }

    void paint (Graphics& g) override
    {
        const auto& t = ctx.theme;
        auto r = getLocalBounds().toFloat();
        drawWell (g, r, t);
        auto pl = r.reduced (6.0f, 5.0f);

        auto specR = pl.removeFromTop (pl.getHeight() * 0.46f);
        pl.removeFromTop (6.0f);
        auto pianoR = pl.removeFromLeft (pl.getWidth() * 0.56f);
        pl.removeFromLeft (10.0f);
        auto progR = pl;

        // ---- 1. Live Bass vs Resonating Chord Spectrum + Pillars
        {
            g.setColour (t.input);
            g.fillRoundedRectangle (specR, 5.0f);
            const int N = rip::ColourEngine::uiBins;
            Path inP, outP;
            for (int i = 0; i < N; ++i)
            {
                const float x = specR.getX() + (float) i / (float) (N - 1) * specR.getWidth();
                const float vi = jlimit (0.0f, 1.0f, proc.colourEngine.uiInSpec[(size_t) i].load());
                const float vo = jlimit (0.0f, 1.0f, proc.colourEngine.uiOutSpec[(size_t) i].load());
                const float vm = jlimit (0.0f, 1.0f, proc.colourEngine.uiMask[(size_t) i].load());
                if (vm > 0.12f)
                {
                    const float mh = vm * specR.getHeight() * 0.88f;
                    g.setColour (t.holoCyan.withAlpha (0.20f * vm));
                    g.fillRect (x - 1.0f, specR.getBottom() - mh, 2.0f, mh);
                }
                const float yi = specR.getBottom() - vi * (specR.getHeight() - 4.0f) - 2.0f;
                const float yo = specR.getBottom() - vo * (specR.getHeight() - 4.0f) - 2.0f;
                if (i == 0) { inP.startNewSubPath (x, yi); outP.startNewSubPath (x, yo); }
                else        { inP.lineTo (x, yi);        outP.lineTo (x, yo); }
            }
            Path inFill (inP); inFill.lineTo (specR.getRight(), specR.getBottom()); inFill.lineTo (specR.getX(), specR.getBottom()); inFill.closeSubPath();
            g.setColour (t.muted.withAlpha (0.22f));
            g.fillPath (inFill);

            Path outFill (outP); outFill.lineTo (specR.getRight(), specR.getBottom()); outFill.lineTo (specR.getX(), specR.getBottom()); outFill.closeSubPath();
            g.setGradientFill (spectrumGradient (t, specR.getX(), specR.getRight(), 0.34f));
            g.fillPath (outFill);
            g.setGradientFill (spectrumGradient (t, specR.getX(), specR.getRight(), 0.95f));
            g.strokePath (outP, PathStrokeType (1.8f));

            g.setColour (t.line);
            g.drawRoundedRectangle (specR, 5.0f, 1.0f);
        }

        // ---- 2. Interactive 12-Note Piano Strip (C..B)
        {
            const int activeMask = proc.colourEngine.uiActiveNoteMask.load();
            const int midiMask   = proc.colourEngine.uiMidiNoteMask.load();
            const auto keys = rip::colourKeyNames();
            static constexpr int whitePc[7] { 0, 2, 4, 5, 7, 9, 11 };
            static constexpr int blackPc[5] { 1, 3, 6, 8, 10 };
            static constexpr float blackX[5] { 1.0f, 2.0f, 4.0f, 5.0f, 6.0f };
            const float kw = pianoR.getWidth() / 7.0f;
            const float bw = kw * 0.62f, bh = pianoR.getHeight() * 0.60f;

            g.setFont (t.font (10.5f, true));
            for (int w = 0; w < 7; ++w)
            {
                const int pc = whitePc[w];
                const bool on = ((activeMask >> pc) & 1) != 0;
                const bool md = ((midiMask >> pc) & 1) != 0;
                Rectangle<float> kr (pianoR.getX() + (float) w * kw + 1.0f, pianoR.getY(), kw - 2.0f, pianoR.getHeight());
                g.setColour (on ? t.holoCyan.withAlpha (0.36f) : t.surface2);
                g.fillRoundedRectangle (kr, 4.0f);
                g.setColour (md ? t.pump : (on ? t.holoCyan : t.line));
                g.drawRoundedRectangle (kr, 4.0f, on || md ? 1.5f : 1.0f);
                g.setColour (on ? t.ink : t.muted);
                g.drawText (keys[pc], kr.removeFromBottom (16.0f).toNearestInt(), Justification::centred);
            }
            for (int b = 0; b < 5; ++b)
            {
                const int pc = blackPc[b];
                const bool on = ((activeMask >> pc) & 1) != 0;
                const bool md = ((midiMask >> pc) & 1) != 0;
                Rectangle<float> kr (pianoR.getX() + blackX[b] * kw - bw * 0.5f, pianoR.getY(), bw, bh);
                g.setColour (on ? t.holoPink.withAlpha (0.78f) : t.card.withAlpha (0.96f));
                g.fillRoundedRectangle (kr, 3.5f);
                g.setColour (md ? t.pump : (on ? t.holoPink : t.line));
                g.drawRoundedRectangle (kr, 3.5f, on || md ? 1.5f : 1.0f);
                g.setColour (on ? t.ink : t.faint);
                g.drawText (keys[pc], kr.toNearestInt(), Justification::centred);
            }
        }

        // ---- 3. 4-Step Tempo-Synced Progression Strip
        {
            const int harmMode = (int) param (proc, "cbHarmMode");
            const int progPreset = (int) param (proc, "cbProgPreset");
            const int key = (int) param (proc, "cbKey");
            const int curStep = proc.colourEngine.uiProgStep.load();
            const float stepW = (progR.getWidth() - 18.0f) / 4.0f;
            const auto keys = rip::colourKeyNames();
            const auto shorts = rip::colourChordShortNames();

            for (int i = 0; i < 4; ++i)
            {
                int rIdx = (int) param (proc, ("cbP" + String (i + 1) + "Root").toRawUTF8());
                int qIdx = (int) param (proc, ("cbP" + String (i + 1) + "Qual").toRawUTF8());
                if (progPreset > 0) rip::colourProgStep (progPreset, key, i, rIdx, qIdx);

                const bool active = (harmMode == 1 && curStep == i);
                Rectangle<float> card (progR.getX() + (float) i * (stepW + 6.0f), progR.getY(), stepW, progR.getHeight());
                g.setColour (active ? t.ott().withAlpha (0.26f) : t.surface2.withAlpha (0.7f));
                g.fillRoundedRectangle (card, 5.0f);
                g.setColour (active ? t.ott() : t.line);
                g.drawRoundedRectangle (card, 5.0f, active ? 1.6f : 1.0f);

                g.setColour (active ? t.ott() : t.muted);
                g.setFont (t.font (10.0f, true));
                g.drawText ("STEP " + String (i + 1), card.reduced (5.0f, 3.0f).removeFromTop (13.0f).toNearestInt(), Justification::centredLeft);

                g.setColour (t.ink);
                g.setFont (t.font (13.5f, true));
                const String cname = keys[jlimit (0, 11, rIdx)] + shorts[jlimit (0, 13, qIdx)];
                g.drawText (cname, card.reduced (4.0f, 4.0f).withTrimmedTop (12.0f).toNearestInt(), Justification::centred);
            }
        }
    }
};

} // namespace

//==============================================================================
// Editor
//==============================================================================
RipsawAudioProcessorEditor::RipsawAudioProcessorEditor (RipsawAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      lfo (ctx, p.apvts, "LFO 1", &Theme::lfo),
      drop (ctx, p.apvts, "DROP & SUB", &Theme::distort, "dtOn"),
      mod2 (ctx, p.apvts, "LFO 2", &Theme::comb),
      master (ctx, p.apvts, "MASTER", &Theme::master),
      riser (ctx, p.apvts, "RISER", &Theme::ott, "riseOn"),
      dist (ctx, p.apvts, "DISTORT", &Theme::distort, "distOn"),
      disperse (ctx, p.apvts, "DISPERSE", &Theme::distort, "dspOn"),
      comb (ctx, p.apvts, "COMBS", &Theme::comb, "combOn"),
      formant (ctx, p.apvts, "FORMANT", &Theme::formant, "fmtOn"),
      filter (ctx, p.apvts, "WOBBLE", &Theme::filter, "filtOn"),
      phaser (ctx, p.apvts, "PHASE", &Theme::phaser, "phsOn"),
      ott (ctx, p.apvts, "OTT", &Theme::ott, "ottOn"),
      gate (ctx, p.apvts, "GUNSHOT", &Theme::gate, "gateOn"),
      pitch (ctx, p.apvts, "PITCH", &Theme::filter, "pbOn"),
      freaky (ctx, p.apvts, "FREAKY", &Theme::comb, "fkOn"),
      smear (ctx, p.apvts, "SMEAR", &Theme::formant, "dnOn"),
      suppress (ctx, p.apvts, "SUPPRESS", &Theme::ott, "flOn"),
      tape (ctx, p.apvts, "TAPE", &Theme::phaser, "tpOn"),
      chorus (ctx, p.apvts, "ENSEMBLE", &Theme::gate, "chOn"),
      space (ctx, p.apvts, "SPACE", &Theme::phaser, "spOn"),
      specPanel (ctx, p.apvts, "SPECTRAL VIEW", &Theme::master),
      gun (ctx, p.apvts, "GUNSMITH", &Theme::gate, "gsOn"),
      gunT (ctx, p.apvts, "TRANSIENT", &Theme::distort, "gsTOn"),
      gunB (ctx, p.apvts, "BODY", &Theme::comb, "gsBOn"),
      gunN (ctx, p.apvts, "NOISE", &Theme::filter, "gsNOn"),
      gunH (ctx, p.apvts, "HIGH", &Theme::formant, "gsHOn"),
      drumCtl (ctx, p.apvts, "DRUMS", &Theme::gate, "drOn"),
      drumK (ctx, p.apvts, "KICK", &Theme::distort, "drKOn"),
      drumS (ctx, p.apvts, "SNARE", &Theme::comb, "drSOn"),
      drumH (ctx, p.apvts, "HATS", &Theme::filter, "drHOn"),
      drumX (ctx, p.apvts, "CLAP", &Theme::ott, "drXOn"),
      drumT (ctx, p.apvts, "PERC", &Theme::formant, "drTOn"),
      drumB (ctx, p.apvts, "808", &Theme::gate, "drBOn"),
      seqPanel (ctx, p.apvts, "STEP SEQUENCER", &Theme::comb),
      envPanel (ctx, p.apvts, "ENVELOPE FOLLOWER", &Theme::gate),
      rndPanel (ctx, p.apvts, "RANDOM", &Theme::formant),
      matrixPanel (ctx, p.apvts, "MOD MATRIX", &Theme::master),
      rkCrush (ctx, p.apvts, "CRUSH", &Theme::distort, "crOn"),
      rkRing (ctx, p.apvts, "RING MOD", &Theme::formant, "rmOn"),
      rkShift (ctx, p.apvts, "FREQ SHIFT", &Theme::filter, "fsOn"),
      rkTrans (ctx, p.apvts, "TRANSIENT", &Theme::gate, "trOn"),
      rkGlitch (ctx, p.apvts, "GLITCH", &Theme::comb, "glOn"),
      rkStop (ctx, p.apvts, "TAPE STOP", &Theme::phaser, "tsOn"),
      lpPanel (ctx, p.apvts, "LOOPER", &Theme::comb, "lpOn"),
      scPanel (ctx, p.apvts, "SCATTER", &Theme::formant, "scOn"),
      apPanel (ctx, p.apvts, "AUTO-PAN", &Theme::filter, "apOn"),
      lfo3Panel (ctx, p.apvts, "LFO 3", &Theme::lfo),
      drkPanel (ctx, p.apvts, "DRUNK", &Theme::ott),
      drawPanel (ctx, p.apvts, "DRAW ENVELOPES", &Theme::lfo),
      keyPanel (ctx, p.apvts, "KEY CURVE", &Theme::formant),
      charPanel (ctx, p.apvts, "CHARACTER", &Theme::distort),
      dsCtl (ctx, p.apvts, "DROP STUDIO", &Theme::ott, "dsOn"),
      dsTimePanel (ctx, p.apvts, String::fromUTF8 ("BUILD \xe2\x86\x92 DROP TIMELINE"), &Theme::filter),
      dsTonePanel (ctx, p.apvts, "TONE", &Theme::formant, "dsToneOn"),
      dsNoisePanel (ctx, p.apvts, "NOISE", &Theme::filter, "dsNoiseOn"),
      dsRollPanel (ctx, p.apvts, "ROLL", &Theme::comb, "dsRollOn"),
      dsFxPanel (ctx, p.apvts, "DROP FX", &Theme::phaser, "dsFxOn"),
      dsImpPanel (ctx, p.apvts, "IMPACT", &Theme::distort, "dsImpOn"),
      synVoicePanel (ctx, p.apvts, "SYNTH", &Theme::gate, "synOn"),
      synOscAPanel (ctx, p.apvts, "OSC A", &Theme::filter, "synAOn"),
      synOscBPanel (ctx, p.apvts, "OSC B", &Theme::formant, "synBOn"),
      synSubNzPanel (ctx, p.apvts, "SUB / NZ", &Theme::distort),
      synFiltPanel (ctx, p.apvts, "FILTERS", &Theme::comb, "synFiltOn"),
      synEnvPanel (ctx, p.apvts, "ENV 1-3", &Theme::filter),
      cbCtl (ctx, p.apvts, "COLOUR BASS", &Theme::ott, "cbOn"),
      cbHarmPanel (ctx, p.apvts, "HARMONY & SPECTRUM", &Theme::filter),
      cbSpecPanel (ctx, p.apvts, "SPECTRAL", &Theme::filter),
      cbModalPanel (ctx, p.apvts, "MODAL", &Theme::comb),
      cbVoicePanel (ctx, p.apvts, "VOICING", &Theme::formant),
      cbPrismPanel (ctx, p.apvts, "PRISM", &Theme::ott),
      cbShaperPanel (ctx, p.apvts, "SHAPER", &Theme::gate)
{
    PropertiesFile::Options opts;
    opts.applicationName = "Ripsaw";
    opts.folderName = "Ripsaw";
    opts.filenameSuffix = ".settings";
    opts.osxLibrarySubFolder = "Application Support";
    settings = std::make_unique<PropertiesFile> (opts);

    ctx.modNorm = proc.uiModNorm.data();
    setLookAndFeel (&lnf);
    addAndMakeVisible (canvas);

    auto visual = [this] (Visual* v) { visuals.add (v); return v; };

    // ---- centrepiece: unified 9-world 4K GPU visualizer, with CPU scope kept as a fallback
    fallbackScope = visual (new ScopeView (ctx, proc));
    canvas.addChildComponent (fallbackScope);

    vizHost = std::make_unique<VizHost> (feed, VizQuality::EmbeddedPlugin);
    vizHost->onDoubleClick = [this] { openPopout(); };
    vizHost->paletteLookup = [this] (int w) -> int
    {
        return settings->getIntValue (VizRegistry::paletteSettingsKey (w), VizRegistry::defaultPalette (w));
    };
    vizHost->onStateChanged = [this] (int w, int s)
    {
        vizMode = juce::jlimit (0, kNumWorlds - 1, w);
        settings->setValue ("vizMode", vizMode);
        settings->setValue (VizRegistry::subModeSettingsKey (vizMode), s);
        vizModeBox.setSelectedId (vizMode + 1, dontSendNotification);
        vizHost->getProperties().set ("tip", VizRegistry::tipId (vizMode));
        refreshVizControls();
        if (popViz != nullptr)
        {
            if (popViz->getWorld() != vizMode) popViz->setWorld (vizMode, true);
            popViz->setSubMode (s, false);
            popViz->setPalette (vizPalette.getSelectedId() - 1);
        }
    };
    canvas.addAndMakeVisible (*vizHost);

    // visualizer bar: world mode, sub-mode, palette, 3-state auto, next, pop out
    vizModeBox.addItemList (VizRegistry::worldNames(), 1);
    vizPalette.addItemList (VizRegistry::paletteNames(), 1);
    vizAutoBox.addItemList (VizRegistry::autoModeNames(), 1);

    vizModeBox.onChange = [this]
    {
        const int m = vizModeBox.getSelectedId() - 1;
        if (m >= 0 && m != vizMode) setVizMode (m);
    };
    vizSubBox.onChange = [this]
    {
        const int s = vizSubBox.getSelectedId() - 1;
        if (s < 0) return;
        settings->setValue (VizRegistry::subModeSettingsKey (vizMode), s);
        if (vizHost) vizHost->setSubMode (s, false);
        if (popViz)  popViz->setSubMode (s, false);
    };
    vizPalette.onChange = [this]
    {
        const int pl = vizPalette.getSelectedId() - 1;
        if (pl < 0) return;
        settings->setValue (VizRegistry::paletteSettingsKey (vizMode), pl);
        if (vizHost) vizHost->setPalette (pl);
        if (popViz)  popViz->setPalette (pl);
    };
    const int savedAuto = juce::jlimit (0, 2, settings->getIntValue ("vizAuto", 0));
    vizAutoBox.setSelectedId (savedAuto + 1, dontSendNotification);
    vizHost->setAutoMode ((VizAutoMode) savedAuto);
    vizAutoBox.onChange = [this]
    {
        const int am = juce::jlimit (0, 2, vizAutoBox.getSelectedId() - 1);
        settings->setValue ("vizAuto", am);
        if (vizHost) vizHost->setAutoMode ((VizAutoMode) am);
    };
    vizNext.onClick = [this]
    {
        if (vizHost) vizHost->nextSubMode();
    };
    vizPop.onClick = [this] { openPopout(); };

    vizModeBox.getProperties().set ("tip", "vizModeBox");
    vizSubBox.getProperties().set ("tip", "vizSubBox");
    vizPalette.getProperties().set ("tip", "vizPalette");
    vizAutoBox.getProperties().set ("tip", "vizAutoBox");
    vizNext.getProperties().set ("tip", "vizNext");
    vizPop.getProperties().set ("tip", "vizPop");
    stageVizBtn.getProperties().set ("tip", "stageViz");
    stagePerfBtn.getProperties().set ("tip", "stagePerf");
    stageVizBtn.onClick = [this] { setPerformMode (false); };
    stagePerfBtn.onClick = [this] { setPerformMode (true); };
    canvas.addAndMakeVisible (stageVizBtn);
    canvas.addAndMakeVisible (stagePerfBtn);
    for (auto* comp : std::initializer_list<Component*> { &vizModeBox, &vizSubBox, &vizPalette, &vizAutoBox, &vizNext, &vizPop })
        canvas.addAndMakeVisible (comp);

    performView = std::make_unique<PerformView> (ctx, proc);
    performView->onStateEdited = [this] (const String& label, bool coalesce)
    {
        proc.pushUndoSnapshot (label, coalesce);
        updateUndoButtons();
    };
    performView->onFlash = [this] (const String& msg, int kind) { flash (msg, kind); };
    performView->onToggleLearnBank = [this] (int bank)
    {
        ctx.learnBank = bank;
        performView->setArmedLearnBank (bank);
        for (auto* k : modKnobs) k->repaint();
        repaint();
        if (bank >= 0)
        {
            const auto cm = proc.getCustomMacros();
            flash ("LEARN: Click any knob to bind to " + rip::CustomMacroState::bankDisplayName (bank, cm) + " (ESC to cancel)", 1);
        }
    };
    performView->onMacroNamesChanged = [this] { refreshMacroLabels(); };
    performView->getPool = [this] { return browserOverlay != nullptr ? browserOverlay->getFilteredEntries() : proc.buildPresetCatalog(); };
    canvas.addChildComponent (*performView);

    // ---- left of the visualizer
    lfo.setLayout (ModulePanel::Layout::Rack);
    lfo.addChoice ("lfoRate", 66);
    lfo.addChoice ("lfoShape", 88);
    lfo.addChoice ("lfoPattern", 108);
    lfo.addHeaderItem (new ModDragHandle (ctx, rip::SrcLfo1, &Theme::lfo, "L1"), 26);
    lfo.setVisual (visual (new LfoView (ctx, proc)));
    lfo.addKnob ("lfoDepth", "Depth");
    lfo.addKnob ("lfoSkew", "Skew");
    lfo.addKnob ("lfoChaos", "Chaos");
    lfo.addKnob ("lfoSmooth", "Smooth");
    lfo.addKnob ("lfoPhase", "Phase");

    drop.setLayout (ModulePanel::Layout::Rack, 2);
    drop.addKnob ("dtSlam", "Slam");
    drop.addKnob ("dtSub", "Sub+");
    drop.addKnob ("dtBody", "Body");
    drop.addKnob ("dtGrowl", "Growl");
    drop.addKnob ("dtFizz", "Fizz");
    drop.addKnob ("dtDuck", "Duck");
    drop.addKnob ("dtOct", "Octave");
    drop.addKnob ("dtWeight", "Weight");
    drop.addKnob ("dtThump", "Thump");
    drop.addKnob ("dtFocus", "Focus");

    // ---- right of the visualizer
    mod2.setLayout (ModulePanel::Layout::Rack);
    mod2.addChoice ("lfo2Rate", 78);
    mod2.addChoice ("lfo2Shape", 108);
    mod2.addHeaderItem (new ModDragHandle (ctx, rip::SrcLfo2, &Theme::comb, "L2"), 26);
    mod2.addKnob ("m2Drive", "Drive");
    mod2.addKnob ("m2Cutoff", "Cutoff");
    mod2.addKnob ("m2Comb", "Comb");
    mod2.addKnob ("m2Vowel", "Vowel");
    mod2.addKnob ("m2Vol", "Volume");

    master.setLayout (ModulePanel::Layout::Rack);
    master.addToggle ("subOn", "SUB", 62);
    master.addToggle ("clip", "CLIP", 66);
    master.addKnob ("mix", "Mix");
    master.addKnob ("inGain", "Input");
    master.addKnob ("outGain", "Output");
    master.addKnob ("width", "Width");
    master.addKnob ("subFreq", "Sub Hz");

    riser.setLayout (ModulePanel::Layout::Rack, 2);
    riser.addChoice ("riseAuto", 124);
    riser.addKnob ("riseAmt", "Rise");
    riser.addKnob ("risePitch", "Pitch");
    riser.addKnob ("riseFilter", "Filter");
    riser.addKnob ("riseStutter", "Stutter");
    riser.addKnob ("riseNoise", "Noise");
    riser.addKnob ("riseTone", "Tone");
    riser.addKnob ("riseWash", "Wash");
    riser.addKnob ("riseWidth", "Width");
    riser.addKnob ("riseImpact", "Impact");
    riser.addKnob ("riseCurve", "Curve");

    // ---- effect strips
    dist.addChoice ("distMode", 100);
    dist.setHero ("distDrive", "Drive");
    dist.setVisual (visual (new CurveView (ctx, proc)));
    dist.addKnob ("distCrunch", "Crunch");
    dist.addKnob ("distBias", "Bias");
    dist.addKnob ("distTone", "Tone");
    dist.addKnob ("distSplit", "MB Split");
    dist.addKnob ("distMix", "Mix");

    comb.addToggle ("combKeyTrack", "KEY", 54);
    comb.setHero ("combFb", "Feedback");
    comb.setVisual (visual (new NoteView (ctx, proc)));
    comb.addKnob ("combFreq", "C1 Freq");
    comb.addKnob ("combMix", "C1 Mix");
    comb.addKnob ("combDamp", "Damp");
    comb.addKnob ("comb2Freq", "C2 Freq");
    comb.addKnob ("comb2Mix", "C2 Mix");
    comb.addKnob ("comb2Fb", "C2 FB");
    comb.addKnob ("combLfo", "Mod Amt");

    formant.addChoice ("fmtBank", 92);
    formant.setHero ("fmtVowel", "Vowel");
    formant.setVisual (visual (new VowelView (ctx, proc)));
    formant.addKnob ("fmtShift", "Shift");
    formant.addKnob ("fmtLfo", "LFO");
    formant.addKnob ("fmtReso", "Reso");
    formant.addKnob ("fmtMix", "Mix");

    filter.addChoice ("filtType", 100);
    filter.setHero ("filtCutoff", "Cutoff");
    filter.setVisual (visual (new FilterCurveView (ctx, proc)));
    filter.addKnob ("filtReso", "Reso");
    filter.addKnob ("filtLfo", "LFO");
    filter.addKnob ("filtEnv", "Env");
    filter.addKnob ("filtDrive", "Drive");

    phaser.addChoice ("phsMode", 100);
    phaser.setHero ("phsFb", "Feedback");
    phaser.addKnob ("phsRate", "Rate");
    phaser.addKnob ("phsDepth", "Depth");
    phaser.addKnob ("phsCentre", "Centre");
    phaser.addKnob ("phsSpread", "Spread");
    phaser.addKnob ("phsLfo", "LFO");
    phaser.addKnob ("phsMix", "Mix");

    ott.setHero ("ottDepth", "Depth");
    ott.setVisual (visual (new OttMeters (ctx, proc)));
    ott.addKnob ("ottDown", "Down");
    ott.addKnob ("ottUp", "Up");
    ott.addKnob ("ottTime", "Time");
    ott.addKnob ("ottLowHz", "Low Hz");
    ott.addKnob ("ottHighHz", "Hi Hz");
    ott.addKnob ("ottLowGain", "Lo Gain");
    ott.addKnob ("ottMidGain", "Mid Gain");
    ott.addKnob ("ottHighGain", "Hi Gain");
    ott.addKnob ("ottClip", "Clip");

    gate.addChoice ("gatePattern", 104);
    gate.addChoice ("gateRate", 70);
    gate.setHero ("gatePunch", "Punch");
    gate.setVisual (visual (new GateSteps (ctx, proc)));
    gate.addKnob ("gateLen", "Length");
    gate.addKnob ("gateAtt", "Attack");
    gate.addKnob ("gateRel", "Release");
    gate.addKnob ("gateSwing", "Swing");
    gate.addKnob ("gateVary", "Vary");
    gate.addKnob ("gateDepth", "Depth");

    disperse.setHero ("dspAmount", "Amount");
    disperse.setVisual (visual (new DisperseView (ctx, proc)));
    disperse.addKnob ("dspFreq", "Freq");
    disperse.addKnob ("dspPinch", "Pinch");
    disperse.addKnob ("dspSpread", "Spread");
    disperse.addKnob ("dspFb", "Feedback");
    disperse.addKnob ("dspLfo", "LFO");

    // ---- page 2: pitch + spectral strips
    pitch.addChoice ("pbMode", 104);
    pitch.addChoice ("pbRate", 70);
    pitch.setHero ("pbBend", "Bend");
    pitch.setVisual (visual (new BendView (ctx, proc)));
    pitch.addKnob ("pbTime", "Time");
    pitch.addKnob ("pbCurve", "Curve");
    pitch.addKnob ("pbMix", "Mix");

    freaky.addChoice ("fkShape", 100);
    freaky.addButton ("LOAD", 62, [this]
    {
        chooser = std::make_unique<FileChooser> ("Choose a WAV or wavetable to use as the filter shape", File(), "*.wav;*.aif;*.aiff;*.flac");
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this] (const FileChooser& fc)
        {
            const auto file = fc.getResult();
            if (file.existsAsFile() && proc.loadFreakyFile (file))
                if (auto* prm = proc.apvts.getParameter ("fkShape"))
                    prm->setValueNotifyingHost (prm->convertTo0to1 (7.0f)); // User WAV
        });
    }, "fkLoad");
    freaky.setHero ("fkDepth", "Depth");
    freaky.addKnob ("fkShift", "Shift");
    freaky.addKnob ("fkLfo", "LFO");
    freaky.addKnob ("fkNoise", "Noise");

    smear.addToggle ("dnFreeze", "FREEZE", 100);
    smear.setHero ("dnSmear", "Smear");
    smear.addKnob ("dnAttack", "Attack");
    smear.addKnob ("dnBlur", "Blur");
    smear.addKnob ("dnCore", "Core");

    suppress.setHero ("flDepth", "Depth");
    suppress.addKnob ("flSharp", "Sharp");
    suppress.addKnob ("flSpeed", "Speed");
    suppress.addKnob ("flSide", "Side");

    tape.setHero ("tpWarble", "Warble");
    tape.addKnob ("tpFlutter", "Flutter");
    tape.addKnob ("tpHiss", "Hiss");
    tape.addKnob ("tpDrive", "Drive");
    tape.addKnob ("tpAge", "Age");

    chorus.addChoice ("chVoices", 100);
    chorus.setHero ("chMix", "Mix");
    chorus.addKnob ("chDetune", "Detune");
    chorus.addKnob ("chRate", "Rate");
    chorus.addKnob ("chSpread", "Spread");

    space.addChoice ("spMode", 84);
    space.addChoice ("spTime", 80);
    space.setHero ("spMix", "Mix");
    space.setVisual (visual (new SpaceView (ctx, proc)));
    space.addKnob ("spSize", "Size");
    space.addKnob ("spLow", "Low Cut");
    space.addKnob ("spHigh", "Hi Cut");

    // ---- page 3: gunsmith, one row per layer
    gun.addChoice ("gsTrig", 100);
    gun.addButton ("BUILD", 56, [this] { proc.buildGun(); proc.fireGun(); }, "gunBuild", true);
    gun.addButton ("FIRE", 46, [this] { proc.fireGun(); }, "gunFire");
    gun.addButton ("WAV", 44, [this]
    {
        chooser = std::make_unique<FileChooser> ("Choose a foley/shot WAV for GunSmith", File(), "*.wav;*.aif;*.aiff;*.flac");
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this] (const FileChooser& fc)
        {
            const auto file = fc.getResult();
            if (file.existsAsFile() && proc.loadGunWav (file))
            {
                if (auto* prm = proc.apvts.getParameter ("gsWavOn")) prm->setValueNotifyingHost (1.0f);
                flash ("Loaded GunSmith foley WAV: " + file.getFileName());
            }
        });
    }, "gsWavLoad");
    gun.addButton ("EXP", 44, [this]
    {
        const auto folder = RipsawAudioProcessor::userPresetFolder().getParentDirectory().getChildFile ("Exports");
        folder.createDirectory();
        chooser = std::make_unique<FileChooser> ("Export GunSmith Shot WAV", folder.getChildFile ("Ripsaw_GunShot.wav"), "*.wav");
        chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting,
                              [this] (const FileChooser& fc)
        {
            auto file = fc.getResult();
            if (file == File()) return;
            if (! file.hasFileExtension ("wav")) file = file.withFileExtension ("wav");
            flash (proc.exportGunWav (file) ? ("Exported Gun WAV: " + file.getFileName()) : "Gun WAV export failed.");
        });
    }, "gsExport");
    gun.addToggle ("gsWavOn", "FOLEY", 58);
    gun.setHero ("gunLevel", "Level");
    gun.addKnob ("gsWidth", "Width");
    gun.addKnob ("gsReso", "Chamber");
    gun.addKnob ("gsResoFreq", "Chmb Hz");
    gun.addKnob ("gsSub", "Sub+");
    gun.addKnob ("gsHumanize", "Humanize");
    gun.addKnob ("gsWavLvl", "Foley Lvl");
    gun.addKnob ("gsWavPitch", "Foley Pt");

    auto gunRow = [&] (ModulePanel& row, int layer, int mask, ModulePanel::AccentFn fn)
    {
        row.setLayout (ModulePanel::Layout::Row);
        row.addButton ("ROLL", 60, [this, layer] { proc.rollGunLayer (layer); proc.fireGun(); }, "gunRoll");
        row.setVisual (visual (new LayerWaveView (ctx, proc, mask, 0, fn)));
    };
    gunRow (gunT, 0, rip::GunVoice::T, &Theme::distort);
    gunT.addKnob ("gsCrack", "Level");
    gunT.addKnob ("gunTone", "Tone");
    gunT.addKnob ("gsCrackDec", "Decay");

    gunRow (gunB, 1, rip::GunVoice::B, &Theme::comb);
    gunB.addKnob ("gsBody", "Level");
    gunB.addKnob ("gsPitch", "Tune");
    gunB.addKnob ("gsDrop", "Drop");
    gunB.addKnob ("gunDecay", "Decay");
    gunB.addKnob ("gsMetal", "Metal");

    gunRow (gunN, 2, rip::GunVoice::Nz, &Theme::filter);
    gunN.addKnob ("gsTail", "Level");
    gunN.addKnob ("gsTailTone", "Tone");
    gunN.addKnob ("gsTailDec", "Decay");
    gunN.addKnob ("gsTailRing", "Ring");

    gunRow (gunH, 3, rip::GunVoice::H, &Theme::formant);
    gunH.addKnob ("gsHigh", "Level");
    gunH.addKnob ("gsHighTune", "Tune");
    gunH.addKnob ("gsHighSweep", "Sweep");
    gunH.addKnob ("gsHighDec", "Decay");

    // ---- page 4: drums
    drumCtl.addChoice ("drTrigMode", 92);
    drumCtl.addToggle ("drCustomSeq", "CUSTOM", 66);
    drumCtl.addButton ("ROLL ALL", 72, [this]
    {
        static const char* tag[] { "K", "S", "H", "X", "T", "B" };
        for (int d = 0; d < rip::kNumDrums; ++d)
            if (d < 3 || proc.apvts.getRawParameterValue ("dr" + String (tag[d]) + "On")->load() > 0.5f)
                proc.rollDrum (d);
    }, "drumRollAll", true);
    drumCtl.setHero ("drLevel", "Level");
    drumCtl.addKnob ("drClip", "Clip");
    drumCtl.addKnob ("drKnee", "Knee");
    drumCtl.addKnob ("drSwing", "Swing");
    drumCtl.addKnob ("drGlue", "Glue");
    drumCtl.addKnob ("drPunch", "Punch");
    drumCtl.addKnob ("drDuck", "Duck");

    auto drumRow = [&] (ModulePanel& row, int drum, const String& tag, ModulePanel::AccentFn fn)
    {
        row.setLayout (ModulePanel::Layout::Row);
        row.addChoice ("dr" + tag + "Pat", 64);
        row.addButton ("ROLL", 54, [this, drum] { proc.rollDrum (drum); }, "drumRoll");
        row.addToggle ("dr" + tag + "ToFx", "FX", 44);
        row.addToggle ("dr" + tag + "Choke", "CHK", 50);
        row.setVisual (visual (new LayerWaveView (ctx, proc, 0, drum, fn)));
        row.addKnob ("dr" + tag + "Punch", "Punch");
        row.addKnob ("dr" + tag + "Decay", "Decay");
        row.addKnob ("dr" + tag + "Pitch", "Pitch");
        row.addKnob ("dr" + tag + "Tone", "Tone");
        row.addKnob ("dr" + tag + "Pan", "Pan");
        row.addKnob ("dr" + tag + "Drive", "Drive");
        row.addKnob ("dr" + tag + "Vol", "Level");
    };
    drumRow (drumK, 0, "K", &Theme::distort);
    drumRow (drumS, 1, "S", &Theme::comb);
    drumRow (drumH, 2, "H", &Theme::filter);
    drumRow (drumX, 3, "X", &Theme::ott);
    drumRow (drumT, 4, "T", &Theme::formant);
    drumRow (drumB, 5, "B", &Theme::gate);

    // ---- page 5: modulation
    seqPanel.setLayout (ModulePanel::Layout::Rack);
    seqPanel.addChoice ("seqRate", 84);
    seqPanel.addButton ("RANDOM", 84, [this]
    {
        Random r;
        for (int i = 0; i < rip::kSeqSteps; ++i)
            if (auto* prm = proc.apvts.getParameter ("seq" + String (i + 1)))
                prm->setValueNotifyingHost (r.nextFloat() < 0.3f ? 0.0f : r.nextFloat());
    }, "seqRandom");
    seqPanel.addHeaderItem (new ModDragHandle (ctx, rip::SrcSeq, &Theme::comb, "SQ"), 26);
    seqPanel.setVisual (visual (new SeqEditor (ctx, proc)));
    seqPanel.addKnob ("seqLen", "Length");
    seqPanel.addKnob ("seqGlide", "Glide");

    envPanel.setLayout (ModulePanel::Layout::Rack);
    envPanel.addHeaderItem (new ModDragHandle (ctx, rip::SrcEnv, &Theme::gate, "EV"), 26);
    envPanel.setVisual (visual (new SourceScope (ctx, proc, rip::SrcEnv, &Theme::gate)));
    envPanel.addKnob ("envAtt", "Attack");
    envPanel.addKnob ("envRel", "Release");
    envPanel.addKnob ("envGain", "Gain");

    rndPanel.setLayout (ModulePanel::Layout::Rack);
    rndPanel.addChoice ("rndRate", 80);
    rndPanel.addHeaderItem (new ModDragHandle (ctx, rip::SrcRandom, &Theme::formant, "RN"), 26);
    rndPanel.setVisual (visual (new SourceScope (ctx, proc, rip::SrcRandom, &Theme::formant)));
    rndPanel.addKnob ("rndSmooth", "Smooth");

    matrixPanel.setLayout (ModulePanel::Layout::Rack);
    matrixPanel.setVisual (visual (new MatrixView (ctx, proc)));

    // ---- page 6: FX rack
    rkCrush.setHero ("crRate", "Rate");
    rkCrush.setVisual (visual (new CrushView (ctx, proc)));
    rkCrush.addKnob ("crBits", "Bits");
    rkCrush.addKnob ("crJitter", "Jitter");
    rkCrush.addKnob ("crMix", "Mix");

    rkRing.setHero ("rmFreq", "Freq");
    rkRing.setVisual (visual (new RingView (ctx, proc)));
    rkRing.addKnob ("rmShape", "Shape");
    rkRing.addKnob ("rmDrift", "Drift");
    rkRing.addKnob ("rmMix", "Mix");

    rkShift.setHero ("fsShift", "Shift");
    rkShift.setVisual (visual (new ShiftView (ctx, proc)));
    rkShift.addKnob ("fsFb", "Feedback");
    rkShift.addKnob ("fsSpread", "Spread");
    rkShift.addKnob ("fsMix", "Mix");

    rkTrans.setHero ("trAttack", "Attack");
    rkTrans.setVisual (visual (new TransientView (ctx, proc)));
    rkTrans.addKnob ("trSustain", "Sustain");
    rkTrans.addKnob ("trOutput", "Output");

    rkGlitch.addChoice ("glGrid", 104);
    rkGlitch.addChoice ("glRate", 70);
    rkGlitch.setHero ("glChance", "Chance");
    rkGlitch.setVisual (visual (new GlitchView (ctx, proc)));
    rkGlitch.addKnob ("glReverse", "Reverse");
    rkGlitch.addKnob ("glPitch", "Pitch");
    rkGlitch.addKnob ("glMix", "Mix");

    rkStop.addChoice ("tsMode", 116);
    rkStop.addToggle ("tsStop", "STOP", 62);
    rkStop.setHero ("tsTime", "Time");
    rkStop.setVisual (visual (new TapeStopView (ctx, proc)));
    rkStop.addKnob ("tsCurve", "Curve");

    // ---- page 7: looper, scatter, auto-pan
    lpPanel.setLayout (ModulePanel::Layout::Rack);
    lpPanel.addChoice ("lpTrig", 130);
    lpPanel.addChoice ("lpLen", 84);
    lpPanel.addChoice ("lpSpeed", 120);
    lpPanel.addToggle ("lpHold", "LOOP", 74);
    lpPanel.setVisual (visual (new LooperView (ctx, proc)));
    lpPanel.addKnob ("lpFade", "Fade");
    lpPanel.addKnob ("lpMix", "Mix");

    scPanel.setLayout (ModulePanel::Layout::Rack);
    scPanel.addToggle ("scFreeze", "FREEZE", 92);
    scPanel.setVisual (visual (new ScatterView (ctx, proc)));
    for (auto [id, name] : std::initializer_list<std::pair<const char*, const char*>> {
             { "scSize", "Size" }, { "scDensity", "Density" }, { "scPitch", "Pitch" }, { "scSpread", "Spread" },
             { "scSpray", "Spray" }, { "scReverse", "Reverse" }, { "scMix", "Mix" } })
        scPanel.addKnob (id, name);

    apPanel.setLayout (ModulePanel::Layout::Rack);
    apPanel.addChoice ("apMode", 84);
    apPanel.addChoice ("apRate", 66);
    apPanel.addChoice ("apShape", 92);
    apPanel.setVisual (visual (new AutoPanView (ctx, proc)));
    apPanel.addKnob ("apDepth", "Depth");
    apPanel.addKnob ("apHaas", "Haas");

    lfo3Panel.setLayout (ModulePanel::Layout::Rack);
    lfo3Panel.addChoice ("lfo3Rate", 70);
    lfo3Panel.addChoice ("lfo3Shape", 84);
    lfo3Panel.addHeaderItem (new ModDragHandle (ctx, rip::SrcLfo3, &Theme::lfo, "L3"), 26);
    lfo3Panel.setVisual (visual (new SourceScope (ctx, proc, rip::SrcLfo3, &Theme::lfo)));

    drkPanel.setLayout (ModulePanel::Layout::Rack);
    drkPanel.addHeaderItem (new ModDragHandle (ctx, rip::SrcDrunk, &Theme::ott, "DR"), 26);
    drkPanel.setVisual (visual (new SourceScope (ctx, proc, rip::SrcDrunk, &Theme::ott)));
    drkPanel.addKnob ("drkRate", "Rate");
    drkPanel.addKnob ("drkStep", "Step");

    // ---- page 11: Draw (8 freely drawn envelopes + drawn keytrack curve)
    drawPanel.setLayout (ModulePanel::Layout::Rack);
    drawPage = visual (new DrawPage (ctx, proc));
    drawPanel.setVisual (drawPage);
    keyPanel.setLayout (ModulePanel::Layout::Rack);
    {
        auto* keyEd = new DrawCurveEditor (ctx, proc, true);
        keyEd->snapDiv = 0;
        keyPanel.addButton ("RESET", 58, [this, keyEd]
        {
            proc.setDrawCurve (rip::kNumDrawEnvs, rip::DrawCurve::keyDefault());
            proc.pushUndoSnapshot ("Reset Key Curve", false);
            keyEd->repaint();
        }, "drawKeyReset");
        keyPanel.addHeaderItem (new ModDragHandle (ctx, rip::SrcKeyCurve, &Theme::formant, "KC"), 26);
        keyPanel.setVisual (visual (keyEd));
    }
    // synth voice character: engine, glide mode, DNA, 3-band amp envelope, drag-out one-shot
    charPanel.setLayout (ModulePanel::Layout::Rack, 2);
    charPanel.addChoice ("synEngine", 82);
    charPanel.addChoice ("synGlideMode", 92);
    charPanel.addToggle ("synBandOn", "3-BAND", 66);
    charPanel.addButton ("DNA", 50, [this]
    {
        proc.dnaMutate (proc.apvts.getRawParameterValue ("synDnaAmt")->load());
        proc.pushUndoSnapshot ("DNA Mutate", false);
        if (proc.apvts.getRawParameterValue ("synOn")->load() < 0.5f)
            flash ("DNA changed the synth voice. Turn the synth ON (SYNTH page) to hear it.");
    }, "synDna", true);
    charPanel.setVisual (visual (new OneShotTile (ctx, proc)));
    for (auto [id, name] : std::initializer_list<std::pair<const char*, const char*>> {
             { "synEngAmt", "Character" }, { "synGlide", "Glide" }, { "synDnaAmt", "DNA Amt" }, { "synBLoDec", "Lo Dec" }, { "synBLoSus", "Lo Sus" },
             { "synBMiDec", "Mid Dec" }, { "synBMiSus", "Mid Sus" }, { "synBHiDec", "Hi Dec" }, { "synBHiSus", "Hi Sus" }, { "synDrift", "Drift" } })
        charPanel.addKnob (id, name);

    // ---- page 8: Drop & Riser Studio
    dsCtl.setLayout (ModulePanel::Layout::Rack, 2);
    dsCtl.setVisual (visual (new StudioControlView (ctx, proc, [this] (const String& msg) { flash (msg); })));
    dsCtl.addKnob ("dsLevel", "Level");
    dsCtl.addKnob ("dsTension", "Tension");
    dsCtl.addKnob ("dsIntensity", "Rise");
    dsCtl.addKnob ("dsDropMorph", "Morph");
    dsCtl.addKnob ("dsAutoEvolve", "Evolve");
    dsCtl.addKnob ("dsDropSndLvl", "Drop Snd");
    dsCtl.addKnob ("dsDropSndPitch", "Pitch");
    dsCtl.addKnob ("dsTagLvl", "Tag Lvl");

    dsTimePanel.setLayout (ModulePanel::Layout::Rack);
    dsTimePanel.addToggle ("dsSolo", "SOLO", 56);
    dsTimePanel.addChoice ("dsDropAutoMode", 104);

    auto addDropSlotBtn = [this] (int slot, const char* title, int w, const char* tip)
    {
        auto* b = new DropSlotButton (title, {}, {});
        b->getProperties().set ("tip", tip);
        Component::SafePointer<DropSlotButton> sp (b);
        b->onLeft = [this, slot]
        {
            proc.captureDropPatchSlot (slot);
            flash (String (slot == 0 ? "BUILD" : "DROP") + " slot captured: " + proc.getDropSlotLabel (slot));
        };
        b->onRight = [this, slot, sp]
        {
            if (sp == nullptr) return;
            PopupMenu m;
            m.addSectionHeader (slot == 0 ? "BUILD PATCH SLOT" : "DROP PATCH SLOT");
            m.addItem (1, "Capture Current Patch (" + proc.getCurrentPresetDisplayName() + ")");
            m.addSeparator();
            const auto catOrder = RipsawAudioProcessor::programCategoryOrder();
            for (const auto& cat : catOrder)
            {
                PopupMenu sub;
                for (int i = 0; i < proc.getNumPrograms(); ++i)
                    if (proc.getProgramCategory (i) == cat)
                        sub.addItem (1000 + i, proc.getProgramName (i));
                if (sub.getNumItems() > 0) m.addSubMenu (cat, sub);
            }
            m.addSeparator();
            m.addItem (2, "Load User Preset...");
            m.showMenuAsync (PopupMenu::Options().withTargetComponent (sp.getComponent()),
                             [this, slot, sp] (int choice)
            {
                if (sp == nullptr || choice <= 0) return;
                if (choice == 1)
                {
                    proc.captureDropPatchSlot (slot);
                    flash (String (slot == 0 ? "BUILD" : "DROP") + " slot captured: " + proc.getDropSlotLabel (slot));
                }
                else if (choice == 2)
                {
                    sp->chooser = std::make_unique<FileChooser> ("Load Preset into Drop Slot",
                                                                RipsawAudioProcessor::userPresetFolder(), "*.ripsaw;*.xml");
                    sp->chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                                              [this, slot, sp] (const FileChooser& fc)
                    {
                        if (sp == nullptr) return;
                        const auto f = fc.getResult();
                        if (f.existsAsFile() && proc.loadUserToDropSlot (slot, f))
                            flash (String (slot == 0 ? "BUILD" : "DROP") + " slot loaded: " + proc.getDropSlotLabel (slot));
                    });
                }
                else if (choice >= 1000)
                {
                    const int idx = choice - 1000;
                    if (proc.loadFactoryToDropSlot (slot, idx))
                        flash (String (slot == 0 ? "BUILD" : "DROP") + " slot loaded: " + proc.getDropSlotLabel (slot));
                }
            });
        };
        dsTimePanel.addHeaderItem (b, w);
    };
    addDropSlotBtn (0, "BUILD", 56, "dsCapBuild");
    addDropSlotBtn (1, "DROP",  54, "dsCapDrop");

    {
        auto* bounceBtn = new DropSlotButton ("BOUNCE", {}, {});
        bounceBtn->getProperties().set ("tip", "dsBounceDrop");
        bounceBtn->getProperties().set ("role", "cta");
        Component::SafePointer<DropSlotButton> sp (bounceBtn);
        bounceBtn->onLeft = [this]
        {
            const bool ok = proc.bounceCurrentPatchToDrop();
            flash (ok ? ("Bounced current patch to Drop Sound: " + proc.dropStudio.getDropWavLabel())
                      : "Bounce produced silent signal (play or enable Synth/FX first).");
        };
        bounceBtn->onRight = [this, sp]
        {
            if (sp == nullptr) return;
            PopupMenu m;
            m.addSectionHeader ("CUSTOM DROP SOUND SOURCE");
            m.addItem (1, "Bounce Current Patch (1.5s in Key)");
            m.addItem (2, "Capture Live Audio (Last 1.5s)");
            m.addItem (3, "Load Drop Sound WAV / AIFF / FLAC...");
            m.showMenuAsync (PopupMenu::Options().withTargetComponent (sp.getComponent()),
                             [this, sp] (int choice)
            {
                if (sp == nullptr || choice <= 0) return;
                if (choice == 1)
                {
                    const bool ok = proc.bounceCurrentPatchToDrop();
                    flash (ok ? ("Bounced current patch to Drop Sound: " + proc.dropStudio.getDropWavLabel())
                              : "Bounce produced silent signal.");
                }
                else if (choice == 2)
                {
                    const bool ok = proc.captureLiveAudioToDrop();
                    flash (ok ? "Captured live audio to Custom Drop Sound!"
                              : "Capture buffer is silent - play audio first.");
                }
                else if (choice == 3)
                {
                    sp->chooser = std::make_unique<FileChooser> ("Load Custom Drop Sound WAV", File(), "*.wav;*.aif;*.aiff;*.flac");
                    sp->chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                                              [this, sp] (const FileChooser& fc)
                    {
                        if (sp == nullptr) return;
                        const auto f = fc.getResult();
                        if (f.existsAsFile() && proc.loadDropSoundWav (f))
                        {
                            if (auto* prm = proc.apvts.getParameter ("dsDropSndOn")) prm->setValueNotifyingHost (1.0f);
                            flash ("Loaded Custom Drop Sound: " + f.getFileName());
                        }
                    });
                }
            });
        };
        dsTimePanel.addHeaderItem (bounceBtn, 72);
    }

    dsTimePanel.addToggle ("dsDropSndOn", "SND", 52);
    dsTimePanel.addChoice ("dsDropSndMode", 88);
    dsTimePanel.addHeaderItem (new ModDragHandle (ctx, rip::SrcRiser, &Theme::ott, "RS"), 26);
    {
        auto* imHandle = new ModDragHandle (ctx, rip::SrcDropImpact, &Theme::distort, "IM");
        imHandle->getProperties().set ("tip", "dsImpMod");
        dsTimePanel.addHeaderItem (imHandle, 26);
    }
    dsTimePanel.setVisual (visual (new DropTimelineView (ctx, proc)));

    dsTonePanel.setLayout (ModulePanel::Layout::Rack, 2);
    dsTonePanel.addChoice ("dsToneMode", 72);
    dsTonePanel.addChoice ("dsToneGateRate", 52);
    dsTonePanel.addButton ("ROLL", 44, [this] { proc.rollDropLayer (0); }, "dsRollBtn");
    dsTonePanel.setVisual (visual (new StudioLayerWaveView (ctx, proc, 0, "dsToneLvl", &Theme::formant)));
    dsTonePanel.addKnob ("dsToneLvl", "Level");
    dsTonePanel.addKnob ("dsToneRange", "Climb");
    dsTonePanel.addKnob ("dsToneChar", "Char");
    dsTonePanel.addKnob ("dsTonePulse", "Pulse");
    dsTonePanel.addKnob ("dsToneTone", "Filter");
    dsTonePanel.addKnob ("dsToneStart", "Octave");
    dsTonePanel.addKnob ("dsToneGate", "Gate");

    dsNoisePanel.setLayout (ModulePanel::Layout::Rack, 2);
    dsNoisePanel.addChoice ("dsNoiseMode", 80);
    dsNoisePanel.addButton ("ROLL", 46, [this] { proc.rollDropLayer (1); }, "dsRollBtn");
    dsNoisePanel.setVisual (visual (new StudioLayerWaveView (ctx, proc, 1, "dsNoiseLvl", &Theme::filter)));
    dsNoisePanel.addKnob ("dsNoiseLvl", "Level");
    dsNoisePanel.addKnob ("dsNoiseFreq", "Sweep");
    dsNoisePanel.addKnob ("dsNoiseReso", "Reso");
    dsNoisePanel.addKnob ("dsNoiseMotion", "Motion");
    dsNoisePanel.addKnob ("dsNoiseSuck", "Suck");
    dsNoisePanel.addKnob ("dsNoiseColor", "Colour");

    dsRollPanel.setLayout (ModulePanel::Layout::Rack, 2);
    dsRollPanel.addChoice ("dsRollMode", 80);
    dsRollPanel.addButton ("ROLL", 46, [this] { proc.rollDropLayer (2); }, "dsRollBtn");
    dsRollPanel.setVisual (visual (new StudioLayerWaveView (ctx, proc, 2, "dsRollLvl", &Theme::comb)));
    dsRollPanel.addKnob ("dsRollLvl", "Level");
    dsRollPanel.addKnob ("dsRollAccel", "Accel");
    dsRollPanel.addKnob ("dsRollPitch", "Climb");
    dsRollPanel.addKnob ("dsRollTight", "Tight");
    dsRollPanel.addKnob ("dsRollTone", "Tone");
    dsRollPanel.addKnob ("dsRollVel", "Vel");
    dsRollPanel.addKnob ("dsRollSpread", "Spread");
    dsRollPanel.addKnob ("dsRollFlam", "Flam");

    dsFxPanel.setLayout (ModulePanel::Layout::Rack, 2);
    dsFxPanel.addChoice ("dsFxTail", 80);
    dsFxPanel.addButton ("ROLL", 46, [this] { proc.rollDropLayer (3); }, "dsRollBtn");
    dsFxPanel.setVisual (visual (new StudioFxView (ctx, proc)));
    dsFxPanel.addKnob ("dsFxHp", "HP Swp");
    dsFxPanel.addKnob ("dsFxWash", "Wash");
    dsFxPanel.addKnob ("dsFxStutter", "Stutter");
    dsFxPanel.addKnob ("dsFxPitch", "Pitch");
    dsFxPanel.addKnob ("dsFxWidth", "Width");
    dsFxPanel.addKnob ("dsFxDip", "Lift");

    dsImpPanel.setLayout (ModulePanel::Layout::Rack, 2);
    dsImpPanel.addChoice ("dsImpMode", 80);
    dsImpPanel.addButton ("ROLL", 46, [this] { proc.rollDropLayer (4); }, "dsRollBtn");
    dsImpPanel.setVisual (visual (new StudioLayerWaveView (ctx, proc, 3, "dsImpLvl", &Theme::distort)));
    dsImpPanel.addKnob ("dsImpLvl", "Level");
    dsImpPanel.addKnob ("dsImpSub", "Sub");
    dsImpPanel.addKnob ("dsImpDive", "Dive");
    dsImpPanel.addKnob ("dsImpDecay", "Decay");
    dsImpPanel.addKnob ("dsImpDown", "Down");
    dsImpPanel.addKnob ("dsImpPunch", "Punch");
    dsImpPanel.addKnob ("dsImpPump", "Pump");
    dsImpPanel.addKnob ("dsImpWidth", "Width");

    // ---- page 9: Bass Synth (6 panels)
    synVoicePanel.setLayout (ModulePanel::Layout::Rack, 2);
    synVoicePanel.addChoice ("synPlayMode", 76);
    synVoicePanel.setVisual (visual (new SynthControlView (ctx, proc)));
    synVoicePanel.addKnob ("synGlide", "Glide");
    synVoicePanel.addKnob ("synPbRange", "PB Rng");
    synVoicePanel.addKnob ("synLevel", "Level");
    synVoicePanel.addKnob ("synInBlend", "In Mix");
    synVoicePanel.addKnob ("synDrift", "Drift");

    auto setupOscPanel = [&] (ModulePanel& pan, int slot, const char* waveId, const char* pre, const char* rollTip)
    {
        pan.setLayout (ModulePanel::Layout::Rack, 2);
        pan.addChoice (waveId, 96);
        pan.addButton ("LOAD", 44, [this, slot, waveId]
        {
            chooser = std::make_unique<FileChooser> ("Choose a WAV or wavetable for Synth OSC", File(), "*.wav;*.aif;*.aiff;*.flac");
            chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this, slot, waveId] (const FileChooser& fc)
            {
                const auto file = fc.getResult();
                if (file.existsAsFile() && proc.loadSynthFile (file, slot))
                    if (auto* prm = proc.apvts.getParameter (waveId))
                        prm->setValueNotifyingHost (prm->convertTo0to1 ((float) rip::WavetableBank::kUserIndex));
            });
        }, "synLoadWav");
        pan.addButton ("ROLL", 44, [this, slot] { proc.rollSynthSection (slot); }, rollTip);
        pan.setVisual (visual (new SynthWaveView (ctx, proc, slot, slot == 0 ? &Theme::filter : &Theme::formant)));
        pan.addKnob (String (pre) + "Pos", "Pos");
        pan.addKnob (String (pre) + "Warp", "Warp");
        pan.addKnob (String (pre) + "Oct", "Oct");
        pan.addKnob (String (pre) + "Semi", "Semi");
        pan.addKnob (String (pre) + "Uni", "Uni");
        pan.addKnob (String (pre) + "Det", "Detune");
        pan.addKnob (String (pre) + "Spread", "Spread");
        pan.addKnob (String (pre) + "Phase", "Phase");
        pan.addKnob (String (pre) + "PhaseRand", "Ph Rnd");
        pan.addKnob (String (pre) + "Lvl", "Level");
    };
    setupOscPanel (synOscAPanel, 0, "synAWave", "synA", "synRollBtn");
    setupOscPanel (synOscBPanel, 1, "synBWave", "synB", "synRollBtn");

    synSubNzPanel.setLayout (ModulePanel::Layout::Rack, 2);
    synSubNzPanel.addChoice ("synSubShape", 72);
    synSubNzPanel.addButton ("ROLL", 44, [this] { proc.rollSynthSection (2); }, "synRollBtn");
    synSubNzPanel.setVisual (visual (new SynthSubNzView (ctx, proc, [this]
    {
        chooser = std::make_unique<FileChooser> ("Choose a WAV texture loop for Synth Noise", File(), "*.wav;*.aif;*.aiff;*.flac");
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this] (const FileChooser& fc)
        {
            const auto file = fc.getResult();
            if (file.existsAsFile() && proc.loadSynthFile (file, 2))
                if (auto* prm = proc.apvts.getParameter ("synNzType"))
                    prm->setValueNotifyingHost (prm->convertTo0to1 (6.0f)); // User WAV
        });
    })));
    synSubNzPanel.addKnob ("synSubOct", "Sub Oct");
    synSubNzPanel.addKnob ("synSubLvl", "Sub Lvl");
    synSubNzPanel.addKnob ("synNzTone", "Nz Tone");
    synSubNzPanel.addKnob ("synNzLvl", "Nz Lvl");

    synFiltPanel.setLayout (ModulePanel::Layout::Rack, 2);
    synFiltPanel.addChoice ("synFiltRoute", 86);
    synFiltPanel.addButton ("ROLL", 44, [this] { proc.rollSynthSection (3); }, "synRollBtn");
    synFiltPanel.setVisual (visual (new SynthFilterView (ctx, proc)));
    synFiltPanel.addKnob ("synFACut", "A Cut");
    synFiltPanel.addKnob ("synFAReso", "A Res");
    synFiltPanel.addKnob ("synFADrive", "A Drv");
    synFiltPanel.addKnob ("synFAKey", "Key");
    synFiltPanel.addKnob ("synFAEnv", "A Env");
    synFiltPanel.addKnob ("synFBCut", "B Cut");
    synFiltPanel.addKnob ("synFBReso", "B Res");
    synFiltPanel.addKnob ("synFBDrive", "B Drv");
    synFiltPanel.addKnob ("synFBEnv", "B Env");
    synFiltPanel.addKnob ("synFBMix", "B Mix");

    synEnvPanel.setLayout (ModulePanel::Layout::Rack);
    synEnvPanel.addHeaderItem (new ModDragHandle (ctx, rip::SrcSynEnv2, &Theme::filter, "E2"), 24);
    synEnvPanel.addHeaderItem (new ModDragHandle (ctx, rip::SrcSynEnv3, &Theme::comb, "E3"), 24);
    synEnvPanel.addHeaderItem (new ModDragHandle (ctx, rip::SrcVel, &Theme::gate, "VL"), 24);
    synEnvPanel.addHeaderItem (new ModDragHandle (ctx, rip::SrcKeyTrack, &Theme::formant, "KY"), 24);
    synEnvPanel.addHeaderItem (new ModDragHandle (ctx, rip::SrcModWheel, &Theme::phaser, "MW"), 24);
    synEnvPanel.addHeaderItem (new ModDragHandle (ctx, rip::SrcAftertouch, &Theme::distort, "AT"), 24);
    synEnvPanel.setVisual (visual (new SynthEnvView (ctx, proc)));

    // ---- page 10: Colour Bass / Harmonic Resonator
    cbCtl.setLayout (ModulePanel::Layout::Rack, 1);
    {
        auto* cv = new ColourControlView (ctx, proc);
        cv->onFlash = [this] (const String& msg) { flash (msg); };
        cbCtl.setVisual (visual (cv));
    }
    cbCtl.addKnob ("cbMix", "Mix");
    cbCtl.addKnob ("cbBlend", "Spec/Mod");
    cbCtl.addKnob ("cbSubHz", "Sub Hz");

    cbHarmPanel.setLayout (ModulePanel::Layout::Rack);
    cbHarmPanel.setVisual (visual (new ColourHarmonyView (ctx, proc)));

    cbSpecPanel.setLayout (ModulePanel::Layout::Rack, 2);
    cbSpecPanel.addButton ("ROLL", 46, [this] { proc.rollColourSection (1); }, "cbRollBtn");
    cbSpecPanel.addKnob ("cbSpecSnap", "Snap");
    cbSpecPanel.addKnob ("cbSpecTilt", "Tilt");
    cbSpecPanel.addKnob ("cbSpecDecay", "Decay");
    cbSpecPanel.addKnob ("cbSpecShimmer", "Shimmer");
    cbSpecPanel.addKnob ("cbSpecPreserve", "Preserve");

    cbModalPanel.setLayout (ModulePanel::Layout::Rack, 2);
    cbModalPanel.addChoice ("cbModalMode", 104);
    cbModalPanel.addButton ("ROLL", 46, [this] { proc.rollColourSection (2); }, "cbRollBtn");
    cbModalPanel.addKnob ("cbModalReso", "Reso");
    cbModalPanel.addKnob ("cbModalInharm", "Inharm");
    cbModalPanel.addKnob ("cbModalDamp", "Damp");
    cbModalPanel.addKnob ("cbModalExcite", "Excite");

    cbVoicePanel.setLayout (ModulePanel::Layout::Rack, 2);
    cbVoicePanel.addButton ("ROLL", 46, [this] { proc.rollColourSection (3); }, "cbRollBtn");
    cbVoicePanel.addKnob ("cbOctave", "Octave");
    cbVoicePanel.addKnob ("cbSpan", "Span");
    cbVoicePanel.addKnob ("cbStereo", "Stereo");
    cbVoicePanel.addKnob ("cbGlide", "Glide");
    cbVoicePanel.addKnob ("cbDensity", "Density");

    cbPrismPanel.setLayout (ModulePanel::Layout::Rack, 2);
    cbPrismPanel.addChoice ("cbPrismMode", 80);
    cbPrismPanel.addChoice ("cbPrismRate", 54);
    cbPrismPanel.addButton ("ROLL", 46, [this] { proc.rollColourSection (4); }, "cbRollBtn");
    cbPrismPanel.addKnob ("cbPrismDepth", "Depth");
    cbPrismPanel.addKnob ("cbPrismGate", "Gate");
    cbPrismPanel.addKnob ("cbPrismPhase", "Phase");

    cbShaperPanel.setLayout (ModulePanel::Layout::Rack, 2);
    cbShaperPanel.addButton ("ROLL", 46, [this] { proc.rollColourSection (5); }, "cbRollBtn");
    cbShaperPanel.addKnob ("cbShGlue", "Glue");
    cbShaperPanel.addKnob ("cbShWash", "Wash");
    cbShaperPanel.addKnob ("cbShChorus", "Chorus");
    cbShaperPanel.addKnob ("cbShAir", "Air");
    cbShaperPanel.addKnob ("cbShOutDb", "Trim");

    // ---- macro row + Undo/Redo/History/Locks
    undoBtn.getProperties().set ("tip", "undo");
    redoBtn.getProperties().set ("tip", "redo");
    histBtn.getProperties().set ("tip", "hist");
    locksBtn.getProperties().set ("tip", "locks");
    undoBtn.onClick = [this]
    {
        String lbl;
        if (proc.undoState (&lbl)) { syncUiAfterStateChange(); flash ("Undid: " + lbl, 1); }
    };
    redoBtn.onClick = [this]
    {
        String lbl;
        if (proc.redoState (&lbl)) { syncUiAfterStateChange(); flash ("Redid: " + lbl, 1); }
    };
    histBtn.onClick = [this]
    {
        const auto& entries = proc.getUndoHistory().entries();
        const int cur = proc.getUndoHistory().currentIndex();
        PopupMenu m;
        m.addSectionHeader ("UNDO HISTORY (" + String ((int) entries.size()) + ")");
        const int lo = jmax (0, (int) entries.size() - 24);
        for (int idx = (int) entries.size() - 1; idx >= lo; --idx)
        {
            const auto& e = entries[(size_t) idx];
            m.addItem (String (idx + 1) + ".  " + e.label, true, idx == cur, [this, idx]
            {
                String lbl;
                if (proc.jumpUndoState (idx, &lbl)) { syncUiAfterStateChange(); flash ("Jumped to: " + lbl, 1); }
            });
        }
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (&histBtn));
    };
    locksBtn.onClick = [this]
    {
        PopupMenu m;
        m.addSectionHeader ("GLOBAL LOCK PINS (PRESERVED ON LOAD/FORGE/MORPH)");
        auto l = proc.getGlobalLocks();
        m.addItem ("Lock Master (Gain, Mix, Clip, Width)", true, l.master, [this, l] () mutable { l.master = ! l.master; proc.setGlobalLocks (l); updateLockButtonText(); });
        m.addItem ("Lock Sub Bass (Sub On, Sub Hz)",       true, l.sub,    [this, l] () mutable { l.sub    = ! l.sub;    proc.setGlobalLocks (l); updateLockButtonText(); });
        m.addItem ("Lock Key / Scale (Colour & Drop)",     true, l.key,    [this, l] () mutable { l.key    = ! l.key;    proc.setGlobalLocks (l); updateLockButtonText(); });
        m.addItem ("Lock Macros & XY (M1-M6, Perf X/Y)",   true, l.macros, [this, l] () mutable { l.macros = ! l.macros; proc.setGlobalLocks (l); updateLockButtonText(); });
        m.addItem ("Lock Groove & Rates (LFO/Gate/Seq)",   true, l.groove, [this, l] () mutable { l.groove = ! l.groove; proc.setGlobalLocks (l); updateLockButtonText(); });
        if (l.anyLocked())
        {
            m.addSeparator();
            m.addItem ("Unlock All", [this] { proc.setGlobalLocks (rip::GlobalLocks {}); updateLockButtonText(); });
        }
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (&locksBtn));
    };
    for (auto* b : { &undoBtn, &redoBtn, &histBtn, &locksBtn }) canvas.addAndMakeVisible (b);

    for (auto [id, name] : std::initializer_list<std::pair<const char*, const char*>> {
             { "mcFilth", "Filth" }, { "mcWub", "Wub" }, { "mcSpread", "Spread" }, { "mcSpace", "Space" }, { "mcCrush", "Crush" }, { "mcChaos", "Chaos" } })
    {
        auto* k = macros.add (new Knob (p.apvts, id, name, false));
        k->uiCtx = &ctx;
        k->sideLabel = true;
        canvas.addAndMakeVisible (k);
    }
    macroMeters = visual (new LevelMeters (ctx, proc));
    canvas.addAndMakeVisible (macroMeters);

    specPanel.setLayout (ModulePanel::Layout::Rack);
    specPanel.setVisual (visual (new SpectralShapeView (ctx, proc)));

    {
        ModulePanel* p1[] { &dist, &disperse, &comb, &formant, &filter, &phaser, &ott, &gate };
        for (int i = 0; i < 8; ++i) p1[i]->setChainIndex (i + 1);
        ModulePanel* p2[] { &pitch, &freaky, &smear, &suppress, &tape, &chorus, &space };
        for (int i = 0; i < 7; ++i) p2[i]->setChainIndex (i + 1);
        ModulePanel* p6[] { &rkCrush, &rkRing, &rkShift, &rkTrans, &rkGlitch, &rkStop };
        for (int i = 0; i < 6; ++i) p6[i]->setChainIndex (i + 1);
    }

    for (auto* s : panels())
        canvas.addAndMakeVisible (s);

    pageA.getProperties().set ("tip", "pageA");
    pageB.getProperties().set ("tip", "pageB");
    pageC.getProperties().set ("tip", "pageC");
    pageD.getProperties().set ("tip", "pageD");
    pageA.onClick = [this] { setPage (0); };
    pageB.onClick = [this] { setPage (1); };
    pageC.onClick = [this] { setPage (2); };
    pageD.onClick = [this] { setPage (3); };
    pageE.onClick = [this] { setPage (4); };
    pageE.getProperties().set ("tip", "pageE");
    pageF.onClick = [this] { setPage (5); };
    pageF.getProperties().set ("tip", "pageF");
    pageG.onClick = [this] { setPage (6); };
    pageG.getProperties().set ("tip", "pageG");
    pageH.onClick = [this] { setPage (7); };
    pageH.getProperties().set ("tip", "pageH");
    pageS.onClick = [this] { setPage (8); };
    pageS.getProperties().set ("tip", "pageS");
    pageCol.onClick = [this] { setPage (9); };
    pageCol.getProperties().set ("tip", "pageCol");
    pageDraw.onClick = [this] { setPage (10); };
    pageDraw.getProperties().set ("tip", "pageDraw");
    for (auto* b : { &pageA, &pageB, &pageC, &pageD, &pageE, &pageF, &pageG, &pageH, &pageS, &pageCol, &pageDraw }) canvas.addAndMakeVisible (b);

    // ---- presets & Browser Overlay
    browserOverlay = std::make_unique<PresetBrowserOverlay> (ctx, proc);
    browserOverlay->onClose = [this] { closePresetBrowser(); };
    browserOverlay->onPresetLoaded = [this] (const String&) { syncUiAfterStateChange(); };
    browserOverlay->onMorphSlotLoaded = [this] (int, int, const String&)
    {
        if (performView != nullptr) performView->refreshFromProcessor();
    };
    browserOverlay->onSaveAs = [this] { savePreset.triggerClick(); };
    browserOverlay->onFlash = [this] (const String& msg, int kind) { flash (msg, kind); };

    rebuildPresetMenu();
    presetBtn.getProperties().set ("tip", "preset");
    presetBtn.onClick = [this] { openPresetBrowser(); };
    favBtn.getProperties().set ("tip", "favBtn");
    favBtn.onClick = [this]
    {
        const bool fav = proc.browserStore.toggleFavorite (proc.getCurrentPresetKey());
        syncPresetBox();
        if (browserOverlay != nullptr && browserOverlay->isVisible())
            browserOverlay->refreshCatalog (true);
        flash ((fav ? "Starred '" : "Unstarred '") + proc.getCurrentPresetDisplayName() + "'", 1);
    };
    savePreset.getProperties().set ("tip", "savePreset");
    savePreset.onClick = [this]
    {
        const auto folder = RipsawAudioProcessor::userPresetFolder();
        folder.createDirectory();
        const String base = proc.getUserPresetName().isNotEmpty() ? proc.getUserPresetName() : proc.getProgramName (proc.getCurrentProgram()) + " (mine)";
        chooser = std::make_unique<FileChooser> ("Save Ripsaw preset", folder.getChildFile (File::createLegalFileName (base) + ".ripsaw"), "*.ripsaw");
        chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting,
                              [this] (const FileChooser& fc)
        {
            auto file = fc.getResult();
            if (file == File()) return;
            if (! file.hasFileExtension ("ripsaw")) file = file.withFileExtension ("ripsaw");
            if (proc.saveUserPreset (file))
            {
                proc.browserStore.touchRecent ("U:" + file.getFileNameWithoutExtension());
                proc.pushUndoSnapshot ("Save: " + file.getFileNameWithoutExtension(), false);
                rebuildPresetMenu();
                if (browserOverlay != nullptr) browserOverlay->refreshCatalog (true);
                syncUiAfterStateChange();
            }
        });
    };
    abA.getProperties().set ("tip", "abA");
    abB.getProperties().set ("tip", "abB");
    abA.onClick = [this]
    {
        if (ModifierKeys::currentModifiers.isShiftDown() && proc.getAbSlot() == 1) proc.abCopyToOther();
        else { proc.abSelect (0); proc.pushUndoSnapshot ("Compare A", false); }
        syncUiAfterStateChange();
    };
    abB.onClick = [this]
    {
        if (ModifierKeys::currentModifiers.isShiftDown() && proc.getAbSlot() == 0) proc.abCopyToOther();
        else { proc.abSelect (1); proc.pushUndoSnapshot ("Compare B", false); }
        syncUiAfterStateChange();
    };
    for (auto* b : { &savePreset, &abA, &abB, &presetBtn, &favBtn, &prevPreset, &nextPreset }) canvas.addAndMakeVisible (b);
    prevPreset.onClick = [this] { stepPreset (-1); };
    nextPreset.onClick = [this] { stepPreset (1); };
    prevPreset.getProperties().set ("tip", "preset");
    nextPreset.getProperties().set ("tip", "preset");

    // ---- Forge: one-press patch generator + variation
    styleBox.addItemList ({ "Riddim", "Tearout", "Wonky", "Gunshot", "Colour" }, 1);
    styleBox.setSelectedId (settings->getIntValue ("forgeStyle", 0) + 1, dontSendNotification);
    styleBox.onChange = [this] { settings->setValue ("forgeStyle", styleBox.getSelectedId() - 1); };
    styleBox.getProperties().set ("tip", "forgeStyle");
    forgeBtn.getProperties().set ("tip", "forge");
    forgeBtn.getProperties().set ("role", "cta");
    mutateBtn.getProperties().set ("tip", "mutate");
    forgeBtn.onClick = [this]
    {
        proc.forge (jmax (0, styleBox.getSelectedId() - 1));
        proc.pushUndoSnapshot ("Forge " + styleBox.getText(), false);
        syncUiAfterStateChange();
        flash ("Forged " + styleBox.getText() + " patch.", 1);
    };
    mutateBtn.onClick = [this]
    {
        proc.mutate (0.08f);
        proc.pushUndoSnapshot ("Mutate", true);
        syncUiAfterStateChange();
        flash ("Mutated patch parameters.", 1);
    };
    canvas.addAndMakeVisible (styleBox);
    canvas.addAndMakeVisible (forgeBtn);
    canvas.addAndMakeVisible (mutateBtn);

    scaleBtn.getProperties().set ("tip", "scaleBtn");
    scaleBtn.onClick = [this]
    {
        PopupMenu m;
        m.addSectionHeader ("WINDOW SCALE");
        for (float s : { 0.65f, 0.75f, 0.85f, 0.90f, 1.0f, 1.15f, 1.25f, 1.40f, 1.50f })
        {
            const int pct = roundToInt (s * 100.0f);
            m.addItem (String (pct) + "%", true, std::abs (uiScale - s) < 0.03f, [this, s] { setUiScalePreset (s); });
        }
        m.addSeparator();
        m.addSectionHeader ("PANEL DENSITY");
        m.addItem ("Compact Panel Density", true, ctx.themeOverrides.compactDensity,
                   [this] { setCompactDensity (! ctx.themeOverrides.compactDensity, true); });
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (&scaleBtn));
    };
    canvas.addAndMakeVisible (scaleBtn);

    // ---- Command Palette + Theme Studio controls
    cmdBtn.getProperties().set ("tip", "cmdPalette");
    cmdBtn.onClick = [this] { openCommandPalette(); };
    canvas.addAndMakeVisible (cmdBtn);

    tuneThemeBtn.getProperties().set ("tip", "themeTune");
    tuneThemeBtn.onClick = [this] { openThemeStudio(); };
    canvas.addAndMakeVisible (tuneThemeBtn);

    // ---- themes & persisted studio look overrides
    ctx.themeOverrides.accentHue      = (float) settings->getDoubleValue ("ovHue", -0.05);
    ctx.themeOverrides.bgDarkness     = (float) settings->getDoubleValue ("ovDark", 0.0);
    ctx.themeOverrides.bgWarmth       = (float) settings->getDoubleValue ("ovWarm", 0.0);
    ctx.themeOverrides.glowScale      = (float) settings->getDoubleValue ("ovGlow", 1.0);
    ctx.themeOverrides.cornerRadius   = (float) settings->getDoubleValue ("ovRad", -1.0);
    ctx.themeOverrides.uniformAccent  = settings->getBoolValue ("ovUniform", false);
    ctx.themeOverrides.compactDensity = settings->getBoolValue ("ovCompact", false);

    for (int i = 0; i < (int) themes::all().size(); ++i)
        themeBox.addItem (themes::all()[(size_t) i].name, i + 1);
    const String saved = proc.apvts.state.getProperty ("theme", settings->getValue ("theme", "glass")).toString();
    themeBox.getProperties().set ("tip", "theme");
    themeBox.onChange = [this] { setTheme (themeBox.getSelectedId() - 1, true); };
    canvas.addAndMakeVisible (themeBox);

    cmdPalette = std::make_unique<CommandPaletteOverlay> (ctx.theme);
    cmdPalette->onClose = [this] { closeCommandPalette(); };
    canvas.addChildComponent (*cmdPalette);

    themeStudio = std::make_unique<ThemeStudioOverlay> (ctx.theme, themes::indexOf (saved), ctx.themeOverrides);
    themeStudio->onSelectTheme = [this] (int idx)
    {
        themeBox.setSelectedId (idx + 1, dontSendNotification);
        setTheme (idx, true);
    };
    themeStudio->onOverridesChanged = [this] (const ThemeOverrides& ov)
    {
        ctx.themeOverrides = ov;
        applyThemeAndOverrides (true);
    };
    themeStudio->onClose = [this] { closeThemeStudio(); };
    canvas.addChildComponent (*themeStudio);

    canvas.addChildComponent (*browserOverlay);
    setWantsKeyboardFocus (true);

    layoutCanvas();
   #if JucePlugin_IsSynth
    setPage (settings->getIntValue ("pageSynth", 8));
   #else
    setPage (settings->getIntValue ("page", 0));
   #endif
    themeBox.setSelectedId (themes::indexOf (saved) + 1, dontSendNotification);
    setTheme (themes::indexOf (saved), false);
    setVizMode (settings->getIntValue ("vizMode", 0));
    setPerformMode (settings->getIntValue ("performMode", 0) != 0);
    collectModKnobs (canvas);
    syncUiAfterStateChange();

    // ---- resizable, scaled window
    double scale = settings->getDoubleValue ("scale", 0.0);
    if (scale <= 0.0)
    {
        scale = 1.0;
        if (auto* d = Desktop::getInstance().getDisplays().getPrimaryDisplay())
            scale = jmin (1.0, (d->userBounds.getWidth() - 80) / (double) UiContext::baseW,
                          (d->userBounds.getHeight() - 160) / (double) UiContext::baseH);
    }
    scale = jlimit (0.55, 2.0, scale);
    setResizable (true, true);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) UiContext::baseW / (double) UiContext::baseH);
    setResizeLimits (roundToInt (UiContext::baseW * 0.55), roundToInt (UiContext::baseH * 0.55),
                     roundToInt (UiContext::baseW * 2.0), roundToInt (UiContext::baseH * 2.0));
    setSize (roundToInt (UiContext::baseW * scale), roundToInt (UiContext::baseH * scale));

    startTimerHz (30);
}

RipsawAudioProcessorEditor::~RipsawAudioProcessorEditor()
{
    stopTimer();
    // shut the GL contexts down before anything they read goes away
    popout.reset();
    popViz = nullptr;
    vizHost.reset();
    settings->saveIfNeeded();
    setLookAndFeel (nullptr);
}

std::vector<ModulePanel*> RipsawAudioProcessorEditor::panels()
{
    return { &lfo, &drop, &mod2, &master, &riser,
             &dist, &disperse, &comb, &formant, &filter, &phaser, &ott, &gate,
             &pitch, &freaky, &smear, &suppress, &tape, &chorus, &space, &specPanel,
             &gun, &gunT, &gunB, &gunN, &gunH,
             &drumCtl, &drumK, &drumS, &drumH, &drumX, &drumT, &drumB,
             &seqPanel, &envPanel, &rndPanel, &matrixPanel,
             &rkCrush, &rkRing, &rkShift, &rkTrans, &rkGlitch, &rkStop,
             &lpPanel, &scPanel, &apPanel, &lfo3Panel, &drkPanel,
             &dsCtl, &dsTimePanel, &dsTonePanel, &dsNoisePanel, &dsRollPanel, &dsFxPanel, &dsImpPanel,
             &synVoicePanel, &synOscAPanel, &synOscBPanel, &synSubNzPanel, &synFiltPanel, &synEnvPanel,
             &cbCtl, &cbHarmPanel, &cbSpecPanel, &cbModalPanel, &cbVoicePanel, &cbPrismPanel, &cbShaperPanel,
             &drawPanel, &keyPanel, &charPanel };
}

std::vector<ModulePanel*> RipsawAudioProcessorEditor::pagePanels (int index)
{
    switch (index)
    {
        case 0:  return { &dist, &disperse, &comb, &formant, &filter, &phaser, &ott, &gate };
        case 1:  return { &pitch, &freaky, &smear, &suppress, &tape, &chorus, &space, &specPanel };
        case 2:  return { &gun, &gunT, &gunB, &gunN, &gunH };
        case 3:  return { &drumCtl, &drumK, &drumS, &drumH, &drumX, &drumT, &drumB };
        case 4:  return { &seqPanel, &envPanel, &rndPanel, &lfo3Panel, &drkPanel, &matrixPanel };
        case 5:  return { &rkCrush, &rkRing, &rkShift, &rkTrans, &rkGlitch, &rkStop };
        case 6:  return { &lpPanel, &scPanel, &apPanel };
        case 7:  return { &dsCtl, &dsTimePanel, &dsTonePanel, &dsNoisePanel, &dsRollPanel, &dsFxPanel, &dsImpPanel };
        case 8:  return { &synVoicePanel, &synOscAPanel, &synOscBPanel, &synSubNzPanel, &synFiltPanel, &synEnvPanel };
        case 10: return { &drawPanel, &keyPanel, &charPanel };
        default: return { &cbCtl, &cbHarmPanel, &cbSpecPanel, &cbModalPanel, &cbVoicePanel, &cbPrismPanel, &cbShaperPanel };
    }
}

void RipsawAudioProcessorEditor::setPage (int index)
{
    page = jlimit (0, 10, index);
    for (int pg = 0; pg < 11; ++pg)
        for (auto* s : pagePanels (pg)) s->setVisible (pg == page);
    TextButton* tabs[] { &pageA, &pageB, &pageC, &pageD, &pageE, &pageF, &pageG, &pageH, &pageS, &pageCol, &pageDraw };
    for (int pg = 0; pg < 11; ++pg)
    {
        tabs[pg]->getProperties().set ("role", pg == page ? "tab" : "tabOff");
        tabs[pg]->repaint();
    }
   #if JucePlugin_IsSynth
    settings->setValue ("pageSynth", page);
   #else
    settings->setValue ("page", page);
   #endif
    repaint();
}

void RipsawAudioProcessorEditor::timerCallback()
{
    // if the GPU visualizer could not start, swap in the CPU one
    if (! vizFailed && vizHost != nullptr && vizHost->hasFailed())
    {
        vizFailed = true;
        vizHost.reset();
        fallbackScope->setVisible (true);
        flash ("The GPU visualizer could not start on this graphics card, so Ripsaw fell back to the CPU scope.", 2);
    }

    for (auto* v : visuals)
        if (v->isShowing()) v->tick();

    // Master-bypass cascade: dim sibling modules when a page's master power is off
    auto rawOn = [this] (const char* id) { return proc.apvts.getRawParameterValue (id)->load() > 0.5f; };
    const bool gsOn = rawOn ("gsOn"), drOn = rawOn ("drOn"), dsOn = rawOn ("dsOn"), synOn = rawOn ("synOn"), cbOn = rawOn ("cbOn");
    for (auto* s : { &gunT, &gunB, &gunN, &gunH }) s->setMasterDimmed (! gsOn);
    for (auto* s : { &drumK, &drumS, &drumH, &drumX, &drumT, &drumB }) s->setMasterDimmed (! drOn);
    for (auto* s : { &dsTonePanel, &dsNoisePanel, &dsRollPanel, &dsFxPanel, &dsImpPanel }) s->setMasterDimmed (! dsOn);
    for (auto* s : { &synOscAPanel, &synOscBPanel, &synSubNzPanel, &synFiltPanel, &synEnvPanel }) s->setMasterDimmed (! synOn);
    for (auto* s : { &cbHarmPanel, &cbSpecPanel, &cbModalPanel, &cbVoicePanel, &cbPrismPanel, &cbShaperPanel }) s->setMasterDimmed (! cbOn);
    charPanel.setMasterDimmed (! synOn);

    // Drag-and-drop mod highlight state + active mod route pips + header tab indicators
    const bool dragging = isDragAndDropActive();
    const bool dragChanged = dragging != ctx.draggingMod;
    ctx.draggingMod = dragging;

    std::array<bool, rip::kNumModDests> routed {};
    int activeRoutes = 0;
    for (int i = 0; i < rip::kModSlots; ++i)
    {
        const String n (i + 1);
        const int src = (int) proc.apvts.getRawParameterValue ("m" + n + "Src")->load();
        const int dst = (int) proc.apvts.getRawParameterValue ("m" + n + "Dst")->load() - 1;
        if (src > 0 && dst >= 0 && dst < rip::kNumModDests)
        {
            routed[(size_t) dst] = true;
            ++activeRoutes;
        }
    }

    std::array<bool, 11> nextActive {};
    nextActive[0] = rawOn ("distOn") || rawOn ("dspOn") || rawOn ("combOn") || rawOn ("fmtOn") || rawOn ("filtOn") || rawOn ("phsOn") || rawOn ("ottOn") || rawOn ("gateOn");
    nextActive[1] = rawOn ("pbOn") || rawOn ("fkOn") || rawOn ("dnOn") || rawOn ("flOn") || rawOn ("tpOn") || rawOn ("chOn") || rawOn ("spOn");
    nextActive[2] = gsOn;
    nextActive[3] = drOn;
    nextActive[4] = activeRoutes > 0;
    nextActive[5] = rawOn ("crOn") || rawOn ("rmOn") || rawOn ("fsOn") || rawOn ("trOn") || rawOn ("glOn") || rawOn ("tsOn");
    nextActive[6] = rawOn ("lpOn") || rawOn ("scOn") || rawOn ("apOn");
    nextActive[7] = dsOn;
    nextActive[8] = synOn;
    nextActive[9] = cbOn;
    for (int i = 0; i < rip::kModSlots && ! nextActive[10]; ++i)
    {
        const int src = (int) proc.apvts.getRawParameterValue ("m" + String (i + 1) + "Src")->load();
        nextActive[10] = src >= rip::SrcDraw1 && src <= rip::SrcDraw12;
    }
    if (nextActive != pageActive)
    {
        pageActive = nextActive;
        repaint (0, 0, getWidth(), roundToInt (60.0f * uiScale));
    }

    updateTip();
    syncPresetBox();
    updateUndoButtons();

    // Periodic footer telemetry refresh
    repaint (0, getHeight() - roundToInt (52.0f * uiScale), getWidth(), roundToInt (52.0f * uiScale));

    for (auto* k : modKnobs)
    {
        const bool routeNow = k->modDest >= 0 && routed[(size_t) k->modDest];
        const bool modded = proc.uiModNorm[(size_t) k->modDest].load() >= 0.0f;
        const bool vis = k->isShowing();
        if (vis && (dragChanged || routeNow != k->hasModRoute))
        {
            k->hasModRoute = routeNow;
            k->repaint();
        }
        else
        {
            k->hasModRoute = routeNow;
        }
        if ((modded || k->wasModded) && vis) k->slider.repaint();
        k->wasModded = modded;
    }
}

void RipsawAudioProcessorEditor::updateTip()
{
    String tip;
    if (Time::getMillisecondCounterHiRes() < flashUntil)
        tip = flashText;
    else if (auto* under = Desktop::getInstance().getMainMouseSource().getComponentUnderMouse())
        for (auto* q = under; q != nullptr; q = q->getParentComponent())
            if (q->getProperties().contains ("tip"))
            {
                tip = tipFor (q->getProperties()["tip"].toString());
                break;
            }
    if (tip.isEmpty()) tip = defaultTip();
    if (tip != tipText)
    {
        tipText = tip;
        const int hgt = roundToInt (52.0f * uiScale);
        repaint (0, getHeight() - hgt, getWidth(), hgt);
    }
}

void RipsawAudioProcessorEditor::setParamValue (const String& id, float value)
{
    if (auto* prm = proc.apvts.getParameter (id))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 (value));
        prm->endChangeGesture();
    }
}

void RipsawAudioProcessorEditor::flash (const String& text, int kind)
{
    flashText = text;
    flashKind = kind;
    flashUntil = Time::getMillisecondCounterHiRes() + 4000.0;
    updateTip();
}

void RipsawAudioProcessorEditor::addModRoute (int source, int dest)
{
    if (source <= 0 || source >= rip::NumModSources || dest < 0 || dest >= rip::kNumModDests) return;
    const String srcName = rip::modSourceNames()[source], dstName = rip::kModDests[(size_t) dest].name;
    auto val = [this] (const String& id) { return (int) proc.apvts.getRawParameterValue (id)->load(); };

    for (int i = 0; i < rip::kModSlots; ++i)
    {
        const String n (i + 1);
        if (val ("m" + n + "Src") == source && val ("m" + n + "Dst") == dest + 1)
        {
            flash (srcName + " already moves " + dstName + " (slot " + n + "). Right-click the knob to change the amount.");
            return;
        }
    }
    for (int i = 0; i < rip::kModSlots; ++i)
    {
        const String n (i + 1);
        if (val ("m" + n + "Src") == 0 || val ("m" + n + "Dst") == 0)
        {
            setParamValue ("m" + n + "Src", (float) source);
            setParamValue ("m" + n + "Dst", (float) (dest + 1));
            setParamValue ("m" + n + "Amt", 0.35f);
            flash (srcName + String::fromUTF8 (" \xe2\x86\x92 ") + dstName + " added at +35% (slot " + n + "). Right-click the knob to change or remove it.");
            return;
        }
    }
    flash ("The mod matrix is full (" + String (rip::kModSlots) + " routes). Remove one on the MOD page, or right-click a modulated knob.");
}

void RipsawAudioProcessorEditor::showKnobMenu (Knob& k)
{
    if (k.modDest < 0) return;
    const int dest = k.modDest;
    PopupMenu m;
    m.addSectionHeader (String (rip::kModDests[(size_t) dest].name).toUpperCase() + "  -  MODULATION");
    bool any = false;
    for (int i = 0; i < rip::kModSlots; ++i)
    {
        const String n (i + 1);
        const int s = (int) proc.apvts.getRawParameterValue ("m" + n + "Src")->load();
        const int d = (int) proc.apvts.getRawParameterValue ("m" + n + "Dst")->load() - 1;
        if (s <= 0 || d != dest) continue;
        any = true;
        const float amt = proc.apvts.getRawParameterValue ("m" + n + "Amt")->load();
        PopupMenu sub;
        for (float a : { 1.0f, 0.5f, 0.35f, 0.25f, 0.1f, -0.1f, -0.25f, -0.5f, -1.0f })
            sub.addItem ((a > 0.0f ? "+" : "") + String (roundToInt (a * 100.0f)) + "%", true, std::abs (a - amt) < 0.005f,
                         [this, n, a] { setParamValue ("m" + n + "Amt", a); });
        sub.addSeparator();
        sub.addItem ("Remove this route", [this, n]
        {
            setParamValue ("m" + n + "Src", 0.0f); setParamValue ("m" + n + "Dst", 0.0f); setParamValue ("m" + n + "Amt", 0.0f);
        });
        m.addSubMenu (rip::modSourceNames()[s] + "    " + (amt > 0.0f ? "+" : "") + String (roundToInt (amt * 100.0f)) + "%   (slot " + n + ")", sub);
    }
    if (! any)
    {
        m.addItem ("Drag a modulator's handle onto this knob to modulate it", false, false, nullptr);
    }
    else
    {
        m.addSeparator();
        m.addItem ("Remove all modulation from this knob", [this, dest]
        {
            for (int i = 0; i < rip::kModSlots; ++i)
            {
                const String n (i + 1);
                if ((int) proc.apvts.getRawParameterValue ("m" + n + "Dst")->load() - 1 == dest)
                {
                    setParamValue ("m" + n + "Src", 0.0f); setParamValue ("m" + n + "Dst", 0.0f); setParamValue ("m" + n + "Amt", 0.0f);
                }
            }
        });
    }
    m.addSeparator();
    m.addItem ("Open the mod matrix", [this] { setPage (4); });
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (&k.slider));
}

void RipsawAudioProcessorEditor::stepPreset (int delta)
{
    if (browserOverlay != nullptr)
    {
        browserOverlay->stepInFiltered (delta);
        syncUiAfterStateChange();
        return;
    }
    const int n = (int) presetOrder.size();
    if (n == 0) return;
    int pos = 0;
    for (int i = 0; i < n; ++i)
        if (presetOrder[(size_t) i] == proc.getCurrentProgram()) pos = i;
    const int next = presetOrder[(size_t) ((pos + delta + n) % n)];
    proc.setCurrentProgram (next);
    proc.pushUndoSnapshot ("Load: " + proc.getProgramName (next));
    syncUiAfterStateChange();
}

void RipsawAudioProcessorEditor::rebuildPresetMenu()
{
    presetOrder.clear();
    for (const auto& cat : RipsawAudioProcessor::programCategoryOrder())
        for (int i = 0; i < proc.getNumPrograms(); ++i)
            if (proc.getProgramCategory (i) == cat)
                presetOrder.push_back (i);

    userPresets.clear();
    const auto folder = RipsawAudioProcessor::userPresetFolder();
    if (folder.isDirectory())
        for (const auto& f : folder.findChildFiles (File::findFiles, false, "*.ripsaw")) userPresets.add (f);
    std::sort (userPresets.begin(), userPresets.end(),
               [] (const File& a, const File& b) { return a.getFileName().compareIgnoreCase (b.getFileName()) < 0; });
    syncPresetBox();
}

void RipsawAudioProcessorEditor::syncPresetBox()
{
    const String nm = proc.getCurrentPresetDisplayName();
    if (presetBtn.getButtonText() != nm)
        presetBtn.setButtonText (nm);

    const bool fav = proc.browserStore.isFavorite (proc.getCurrentPresetKey());
    const String star = fav ? String::fromUTF8 ("\xe2\x98\x85") : String::fromUTF8 ("\xe2\x98\x86");
    if (favBtn.getButtonText() != star)
    {
        favBtn.setButtonText (star);
        favBtn.getProperties().set ("role", fav ? "armed" : "");
        favBtn.repaint();
    }
}

void RipsawAudioProcessorEditor::markAB()
{
    auto mark = [] (TextButton& b, bool on)
    {
        if (on) b.getProperties().set ("role", "toggle");
        else b.getProperties().remove ("role");
        b.repaint();
    };
    mark (abA, proc.getAbSlot() == 0);
    mark (abB, proc.getAbSlot() == 1);
}

void RipsawAudioProcessorEditor::collectModKnobs (Component& root)
{
    for (auto* child : root.getChildren())
    {
        if (auto* k = dynamic_cast<Knob*> (child))
        {
            k->onGestureEnd = [this, k]
            {
                proc.pushUndoSnapshot ("Edit " + k->name, true);
                updateUndoButtons();
            };
            if (k->modDest >= 0) modKnobs.push_back (k);
        }
        else
        {
            collectModKnobs (*child);
        }
    }
}

bool RipsawAudioProcessorEditor::interceptLearnKnob (Knob& k)
{
    if (ctx.learnBank < 0 || k.modDest < 0) return false;
    const int bank = ctx.learnBank;
    auto cm = proc.getCustomMacros();
    auto& targets = cm.targets[(size_t) bank];

    int slotIdx = -1;
    for (int r = 0; r < rip::CustomMacroState::kTargetsPerBank; ++r)
        if (targets[(size_t) r].destIdx == k.modDest) { slotIdx = r; break; }
    if (slotIdx < 0)
        for (int r = 0; r < rip::CustomMacroState::kTargetsPerBank; ++r)
            if (targets[(size_t) r].destIdx < 0) { slotIdx = r; break; }
    if (slotIdx < 0) slotIdx = 0;

    targets[(size_t) slotIdx].destIdx = k.modDest;
    if (std::abs (targets[(size_t) slotIdx].depth) < 0.01f)
        targets[(size_t) slotIdx].depth = 0.50f;
    proc.setCustomMacros (cm);
    proc.pushUndoSnapshot ("Macro Learn: " + k.name, false);

    ctx.learnBank = -1;
    if (performView != nullptr)
    {
        performView->setArmedLearnBank (-1);
        performView->refreshFromProcessor();
    }
    for (auto* mk : modKnobs) mk->repaint();
    updateUndoButtons();
    flash ("Mapped " + rip::CustomMacroState::bankDisplayName (bank, cm) + " -> " + rip::kModDests[(size_t) k.modDest].name, 1);
    return true;
}

void RipsawAudioProcessorEditor::setPerformMode (bool on)
{
    performMode = on;
    settings->setValue ("performMode", on ? 1 : 0);
    stageVizBtn.getProperties().set ("role", ! on ? "tab" : "tabOff");
    stagePerfBtn.getProperties().set ("role", on ? "tab" : "tabOff");
    stageVizBtn.repaint();
    stagePerfBtn.repaint();

    const bool overlayOpen = (browserOverlay != nullptr && browserOverlay->isVisible())
                          || (cmdPalette != nullptr && cmdPalette->isVisible())
                          || (themeStudio != nullptr && themeStudio->isVisible());
    for (auto* c : std::initializer_list<Component*> { &vizModeBox, &vizSubBox, &vizPalette, &vizAutoBox, &vizNext })
        c->setVisible (! on);
    if (performView != nullptr)
    {
        performView->setVisible (on && ! overlayOpen);
        if (on) performView->refreshFromProcessor();
    }

    // Critical Windows OpenGL z-order rule: hide native GL canvas whenever PERFORM or any Overlay is visible
    const bool showEmbeddedViz = ! on && ! overlayOpen && ! vizFailed;
    if (vizHost != nullptr) vizHost->setVisible (showEmbeddedViz);
    if (fallbackScope != nullptr) fallbackScope->setVisible (vizFailed && ! on && ! overlayOpen);
    repaint();
}

void RipsawAudioProcessorEditor::openPresetBrowser()
{
    if (browserOverlay == nullptr) return;
    closeCommandPalette();
    closeThemeStudio();
    if (vizHost != nullptr) vizHost->setVisible (false);
    if (fallbackScope != nullptr) fallbackScope->setVisible (false);
    if (performView != nullptr) performView->setVisible (false);
    browserOverlay->refreshCatalog (true);
    browserOverlay->setVisible (true);
    browserOverlay->toFront (true);
    presetBtn.getProperties().set ("role", "toggle");
    presetBtn.repaint();
}

void RipsawAudioProcessorEditor::closePresetBrowser()
{
    if (browserOverlay == nullptr) return;
    browserOverlay->setVisible (false);
    presetBtn.getProperties().remove ("role");
    presetBtn.repaint();
    setPerformMode (performMode);
}

void RipsawAudioProcessorEditor::openCommandPalette()
{
    if (cmdPalette == nullptr) return;
    if (cmdPalette->isVisible()) { closeCommandPalette(); return; }
    closePresetBrowser();
    closeThemeStudio();
    if (vizHost != nullptr) vizHost->setVisible (false);
    if (fallbackScope != nullptr) fallbackScope->setVisible (false);
    if (performView != nullptr) performView->setVisible (false);

    std::vector<CommandEntry> list;
    static const char* pageTitles[11] {
        "Page 1: Bass FX", "Page 2: Spectral & Pitch", "Page 3: GunSmith", "Page 4: Drums",
        "Page 5: Modulation", "Page 6: FX Rack", "Page 7: Loop & Scatter", "Page 8: Drop Studio",
        "Page 9: Bass Synth", "Page 10: Colour Bass", "Page 11: Draw"
    };
    static const char* pageSubs[11] {
        "Distort, Disperse, Combs, Formant, Wobble, Phase, OTT, Gate",
        "Pitch Bend, Freaky, Smear, Suppress, Tape, Chorus, Space",
        "Transient, Body, Noise, High, User Foley & WAV Export",
        "6-Voice Heavy Drum Synthesizer & 16-Pattern Step Grid",
        "16-Step Sequencer, Envelope, Random, LFO 3, Drunk, 12-Slot Matrix",
        "Crush, Ring Mod, Freq Shift, Transient, Glitch, Tape Stop",
        "Beat Repeat Looper, Spectral Granular Scatter, Auto-Pan",
        "Modular Riser, Gap FX, Beat-1 Drop Sound Bounce & Auto-Morph",
        "Dual-Osc 24-Wavetable Bass Synth, Sub, Noise & Dual Filters",
        "Harmonic Spectral Pitchmap & Zero-Latency Modal Resonator",
        "12 Freely Drawn Envelopes (Sync, MIDI Note, Audio Hit) & Drawn Key Curve"
    };
    for (int i = 0; i < 11; ++i)
    {
        const String sc = i < 10 ? String ((i + 1) % 10) : String ("D");
        list.push_back ({ "PAGE", pageTitles[i], pageSubs[i], sc, [this, i] { setPage (i); } });
    }

    list.push_back ({ "ACTION", "Toggle Perform / Visual Stage", "Switch between 4K GPU Visualizer and XY/Morph Perform Stage", "Tab",
                      [this] { setPerformMode (! performMode); } });
    list.push_back ({ "ACTION", "Forge New Patch", "Generate a fresh patch in the active Forge style", "Shift+F",
                      [this] { forgeBtn.triggerClick(); } });
    list.push_back ({ "ACTION", "Mutate Current Patch", "Subtle organic variation on active sound parameters", "Shift+M",
                      [this] { mutateBtn.triggerClick(); } });
    list.push_back ({ "ACTION", "Open Preset Browser", "Full filterable preset catalog with favorites & morph slots", "Ctrl+B",
                      [this] { openPresetBrowser(); } });
    list.push_back ({ "ACTION", "Open Theme & Studio Look", "10 pro themes, custom accent hue, glow, radius & density", "",
                      [this] { openThemeStudio(); } });
    list.push_back ({ "ACTION", "Toggle Compact Panel Density", "Tighten panel padding for dense workstations", "",
                      [this] { setCompactDensity (! ctx.themeOverrides.compactDensity, true); } });
    list.push_back ({ "ACTION", "Compare Slot A", "Switch to A comparison buffer", "Shift+A",
                      [this] { proc.abSelect (0); syncUiAfterStateChange(); } });
    list.push_back ({ "ACTION", "Compare Slot B", "Switch to B comparison buffer", "Shift+B",
                      [this] { proc.abSelect (1); syncUiAfterStateChange(); } });
    list.push_back ({ "ACTION", "Pop Out 4K Visualizer Window", "Open detached resizable 4K visual window", "",
                      [this] { openPopout(); } });

    const auto& thms = themes::all();
    for (int i = 0; i < (int) thms.size(); ++i)
    {
        list.push_back ({ "THEME", "Theme: " + thms[(size_t) i].name, thms[(size_t) i].dark ? "Dark studio theme" : "Light theme", "",
                          [this, i] { themeBox.setSelectedId (i + 1, dontSendNotification); setTheme (i, true); } });
    }

    const auto wNames = VizRegistry::worldNames();
    for (int i = 0; i < wNames.size(); ++i)
    {
        list.push_back ({ "VIZ", "Visualizer: " + wNames[i], "Switch 4K GPU world", "",
                          [this, i] { setPerformMode (false); setVizMode (i); } });
    }

    for (const auto& entry : proc.buildPresetCatalog())
    {
        list.push_back ({ "PRESET", entry.name, entry.category + (entry.isUser ? " (User)" : ""), "",
                          [this, entry]
        {
            if (entry.isUser)
            {
                if (proc.loadUserPreset (entry.userFile))
                    proc.browserStore.touchRecent (entry.key);
            }
            else
            {
                proc.setCurrentProgram (entry.factoryIndex);
                proc.browserStore.touchRecent (entry.key);
            }
            proc.pushUndoSnapshot ("Preset: " + entry.name, false);
            syncUiAfterStateChange();
            flash ("Loaded '" + entry.name + "'", 1);
        } });
    }

    cmdPalette->setEntries (std::move (list));
    cmdPalette->open();
    cmdBtn.getProperties().set ("role", "toggle");
    cmdBtn.repaint();
}

void RipsawAudioProcessorEditor::closeCommandPalette()
{
    if (cmdPalette == nullptr) return;
    cmdPalette->setVisible (false);
    cmdBtn.getProperties().remove ("role");
    cmdBtn.repaint();
    setPerformMode (performMode);
}

void RipsawAudioProcessorEditor::openThemeStudio()
{
    if (themeStudio == nullptr) return;
    if (themeStudio->isVisible()) { closeThemeStudio(); return; }
    closePresetBrowser();
    closeCommandPalette();
    if (vizHost != nullptr) vizHost->setVisible (false);
    if (fallbackScope != nullptr) fallbackScope->setVisible (false);
    if (performView != nullptr) performView->setVisible (false);
    themeStudio->syncFromState (activeThemeIndex, ctx.themeOverrides);
    themeStudio->setVisible (true);
    themeStudio->toFront (true);
    tuneThemeBtn.getProperties().set ("role", "toggle");
    tuneThemeBtn.repaint();
}

void RipsawAudioProcessorEditor::closeThemeStudio()
{
    if (themeStudio == nullptr) return;
    themeStudio->setVisible (false);
    tuneThemeBtn.getProperties().remove ("role");
    tuneThemeBtn.repaint();
    setPerformMode (performMode);
}

void RipsawAudioProcessorEditor::refreshMacroLabels()
{
    const auto cm = proc.getCustomMacros();
    for (int i = 0; i < macros.size() && i < rip::CustomMacroState::kNumMacros; ++i)
    {
        macros[i]->name = cm.names[(size_t) i].toUpperCase();
        if (! macros[i]->showingValue)
            macros[i]->label.setText (macros[i]->name, dontSendNotification);
        macros[i]->repaint();
    }
}

void RipsawAudioProcessorEditor::updateLockButtonText()
{
    const auto l = proc.getGlobalLocks();
    const int n = l.count();
    const String txt = n > 0 ? ("LOCK " + String (n)) : "LOCK";
    if (locksBtn.getButtonText() != txt) locksBtn.setButtonText (txt);
    locksBtn.getProperties().set ("role", n > 0 ? "live" : "");
    locksBtn.repaint();
}

void RipsawAudioProcessorEditor::updateUndoButtons()
{
    const bool u = proc.getUndoHistory().canUndo();
    const bool r = proc.getUndoHistory().canRedo();
    if (undoBtn.isEnabled() != u) undoBtn.setEnabled (u);
    if (redoBtn.isEnabled() != r) redoBtn.setEnabled (r);
}

void RipsawAudioProcessorEditor::syncUiAfterStateChange()
{
    syncPresetBox();
    markAB();
    refreshMacroLabels();
    updateLockButtonText();
    updateUndoButtons();
    if (performView != nullptr) performView->refreshFromProcessor();
    for (auto* v : visuals) v->repaint();
    repaint();
}

bool RipsawAudioProcessorEditor::keyPressed (const KeyPress& key)
{
    if (key == KeyPress::escapeKey)
    {
        if (cmdPalette != nullptr && cmdPalette->isVisible())       { closeCommandPalette(); return true; }
        if (themeStudio != nullptr && themeStudio->isVisible())     { closeThemeStudio(); return true; }
        if (browserOverlay != nullptr && browserOverlay->isVisible()) { closePresetBrowser(); return true; }
        if (ctx.learnBank >= 0)
        {
            ctx.learnBank = -1;
            if (performView != nullptr) performView->setArmedLearnBank (-1);
            for (auto* k : modKnobs) k->repaint();
            flash ("Cancelled Knob Learn.", 1);
            return true;
        }
    }
    if (key.getModifiers().isCommandDown())
    {
        const int code = CharacterFunctions::toLowerCase (key.getTextCharacter());
        if (code == 'k')
        {
            openCommandPalette();
            return true;
        }
        if (code == 'z' && key.getModifiers().isShiftDown())
        {
            String lbl;
            if (proc.redoState (&lbl)) { syncUiAfterStateChange(); flash ("Redid: " + lbl, 1); }
            return true;
        }
        if (code == 'z')
        {
            String lbl;
            if (proc.undoState (&lbl)) { syncUiAfterStateChange(); flash ("Undid: " + lbl, 1); }
            return true;
        }
        if (code == 'y')
        {
            String lbl;
            if (proc.redoState (&lbl)) { syncUiAfterStateChange(); flash ("Redid: " + lbl, 1); }
            return true;
        }
        if (code == 'b')
        {
            if (browserOverlay != nullptr && browserOverlay->isVisible()) closePresetBrowser();
            else openPresetBrowser();
            return true;
        }
    }

    // Do not intercept single-key shortcuts while typing inside a search/text field
    if (dynamic_cast<TextEditor*> (Component::getCurrentlyFocusedComponent()) != nullptr)
        return false;

    if (key == KeyPress::tabKey)
    {
        setPerformMode (! performMode);
        return true;
    }

    const int ch = key.getTextCharacter();
    if (! key.getModifiers().isCommandDown() && ! key.getModifiers().isAltDown())
    {
        if (ch >= '1' && ch <= '9') { setPage (ch - '1'); return true; }
        if (ch == '0')              { setPage (9); return true; }
        if (key.getModifiers().isShiftDown())
        {
            const int lc = CharacterFunctions::toLowerCase (ch);
            if (lc == 'f') { forgeBtn.triggerClick(); return true; }
            if (lc == 'm') { mutateBtn.triggerClick(); return true; }
            if (lc == 'a') { proc.abSelect (0); syncUiAfterStateChange(); flash ("Compare Slot A", 1); return true; }
            if (lc == 'b') { proc.abSelect (1); syncUiAfterStateChange(); flash ("Compare Slot B", 1); return true; }
        }
    }
    return false;
}

void RipsawAudioProcessorEditor::setUiScalePreset (float scale)
{
    const float s = jlimit (0.55f, 2.0f, scale);
    setSize (roundToInt (UiContext::baseW * s), roundToInt (UiContext::baseH * s));
}

void RipsawAudioProcessorEditor::setTheme (int index, bool persist)
{
    const auto& list = themes::all();
    activeThemeIndex = jlimit (0, (int) list.size() - 1, index);
    applyThemeAndOverrides (persist);
}

void RipsawAudioProcessorEditor::setCompactDensity (bool compact, bool persist)
{
    ctx.themeOverrides.compactDensity = compact;
    if (themeStudio != nullptr)
        themeStudio->syncFromState (activeThemeIndex, ctx.themeOverrides);
    applyThemeAndOverrides (persist);
}

void RipsawAudioProcessorEditor::applyThemeAndOverrides (bool persist)
{
    const auto& list = themes::all();
    const auto& base = list[(size_t) jlimit (0, (int) list.size() - 1, activeThemeIndex)];
    ctx.theme = applyThemeOverrides (base, ctx.themeOverrides);
    lnf.applyTheme();

    if (persist)
    {
        proc.apvts.state.setProperty ("theme", ctx.theme.key, nullptr);
        settings->setValue ("theme", ctx.theme.key);
        settings->setValue ("ovHue", (double) ctx.themeOverrides.accentHue);
        settings->setValue ("ovDark", (double) ctx.themeOverrides.bgDarkness);
        settings->setValue ("ovWarm", (double) ctx.themeOverrides.bgWarmth);
        settings->setValue ("ovGlow", (double) ctx.themeOverrides.glowScale);
        settings->setValue ("ovRad", (double) ctx.themeOverrides.cornerRadius);
        settings->setValue ("ovUniform", ctx.themeOverrides.uniformAccent);
        settings->setValue ("ovCompact", ctx.themeOverrides.compactDensity);
        settings->saveIfNeeded();
    }

    rebuildBackground();
    pushLiquidTheme();
    for (auto* s : panels())
    {
        s->refreshTheme();
        s->resized();
    }
    if (performView != nullptr) performView->refreshTheme();
    if (browserOverlay != nullptr) browserOverlay->refreshTheme();
    if (cmdPalette != nullptr) cmdPalette->setTheme (ctx.theme);
    if (themeStudio != nullptr) themeStudio->setTheme (ctx.theme, activeThemeIndex);
    for (auto* v : visuals)
        if (auto* m = dynamic_cast<MatrixView*> (v)) m->setAccent (ctx.theme.pump);
    {
        const Colour accents[] { ctx.theme.dump, ctx.theme.rug, ctx.theme.pump, ctx.theme.holoCyan, ctx.theme.holoPurple, ctx.theme.holoPink };
        for (int i = 0; i < macros.size(); ++i)
            macros[i]->setColours (ctx.theme.uniformAccent ? ctx.theme.uniformCol : accents[i % 6], ctx.theme.label(), ctx.theme.ink);
    }
    sendLookAndFeelChange();
    repaint();
}

void RipsawAudioProcessorEditor::setVizMode (int m)
{
    vizMode = jlimit (0, kNumWorlds - 1, m);
    settings->setValue ("vizMode", vizMode);
    vizModeBox.setSelectedId (vizMode + 1, dontSendNotification);

    const int savedSub = settings->getIntValue (VizRegistry::subModeSettingsKey (vizMode), 0);
    const int savedPal = settings->getIntValue (VizRegistry::paletteSettingsKey (vizMode), VizRegistry::defaultPalette (vizMode));

    if (vizHost != nullptr)
    {
        vizHost->getProperties().set ("tip", VizRegistry::tipId (vizMode));
        vizHost->setWorld (vizMode, false);
        vizHost->setSubMode (savedSub, true);
        vizHost->setPalette (savedPal);
    }
    if (popViz != nullptr)
    {
        popViz->setWorld (vizMode, false);
        popViz->setSubMode (savedSub, true);
        popViz->setPalette (savedPal);
    }

    pushLiquidTheme();
    refreshVizControls();
}

// sub-mode, colour and NEXT controls follow the current visualizer
void RipsawAudioProcessorEditor::refreshVizControls()
{
    vizSubBox.clear (dontSendNotification);
    vizSubBox.addItemList (VizRegistry::subModeNames (vizMode), 1);
    const int sub = vizHost != nullptr ? vizHost->getSubMode()
                                       : settings->getIntValue (VizRegistry::subModeSettingsKey (vizMode), 0);
    vizSubBox.setSelectedId (jlimit (0, jmax (0, vizSubBox.getNumItems() - 1), sub) + 1, dontSendNotification);

    const int pl = (vizHost != nullptr && vizHost->getPalette() == 0)
                 ? 0
                 : settings->getIntValue (VizRegistry::paletteSettingsKey (vizMode), VizRegistry::defaultPalette (vizMode));
    vizPalette.setSelectedId (jlimit (0, VizRegistry::paletteNames().size() - 1, pl) + 1, dontSendNotification);
    if (vizHost != nullptr && vizHost->getPalette() != pl)
        vizHost->setPalette (pl);

    vizNext.setButtonText (VizRegistry::nextButtonLabel (vizMode));
}

void RipsawAudioProcessorEditor::openPopout()
{
    if (popout != nullptr)
    {
        popout->toFront (true);
        return;
    }
    const Colour bk = Colours::black;
    auto* hv = new VizHost (feed, VizQuality::Standalone4K);
    hv->setTheme (ctx.theme, { bk, bk, bk, bk }, 0.0f);
    hv->setWorld (vizMode, false);
    hv->setSubMode (vizSubBox.getSelectedId() - 1, true);
    hv->setPalette (vizPalette.getSelectedId() - 1);
    hv->setAutoMode (VizAutoMode::Off);
    hv->onDoubleClick = [this] { if (popout) popout->setFullScreen (! popout->isFullScreen()); };
    hv->onStateChanged = [this] (int w, int s)
    {
        if (vizHost != nullptr && w == vizMode)
        {
            vizHost->setSubMode (s, false);
            settings->setValue (VizRegistry::subModeSettingsKey (vizMode), s);
            refreshVizControls();
        }
    };
    popViz = hv;
    hv->setSize (1280, 720);
    popout = std::make_unique<VizWindow> (hv, [sp = Component::SafePointer<RipsawAudioProcessorEditor> (this)]
    {
        MessageManager::callAsync ([sp]
        {
            if (sp != nullptr)
            {
                sp->popViz = nullptr;
                sp->popout.reset();
            }
        });
    });
}

void RipsawAudioProcessorEditor::pushLiquidTheme()
{
    if ((vizHost == nullptr && popViz == nullptr) || ! ctx.background.isValid() || vizBounds.isEmpty()) return;
    auto px = [this] (int x, int y)
    {
        return ctx.background.getPixelAt (jlimit (0, UiContext::baseW - 1, x), jlimit (0, UiContext::baseH - 1, y)).withAlpha (1.0f);
    };
    const auto r = vizBounds;
    const std::array<Colour, 4> corners { px (r.getX() + 2, r.getY() + 2), px (r.getRight() - 3, r.getY() + 2),
                                          px (r.getX() + 2, r.getBottom() - 3), px (r.getRight() - 3, r.getBottom() - 3) };
    if (vizHost != nullptr) vizHost->setTheme (ctx.theme, corners, ctx.theme.radius);
    if (popViz  != nullptr)
    {
        const Colour bk = Colours::black;
        popViz->setTheme (ctx.theme, { bk, bk, bk, bk }, 0.0f);
    }
}

void RipsawAudioProcessorEditor::rebuildBackground()
{
    const int w = UiContext::baseW, h = UiContext::baseH;
    const auto& t = ctx.theme;

    Image img (Image::ARGB, w, h, true);
    {
        Graphics g (img);
        g.fillAll (t.bg);

        // Aura blobs: saturated light the glass floats over
        if (t.auraAlpha > 0.0f)
        {
            struct Blob { float x, y, r; Colour c; };
            const Blob blobs[] {
                { 0.10f, 0.02f, 0.55f, t.aura1 },
                { 0.95f, 0.30f, 0.50f, t.aura2 },
                { 0.42f, 1.08f, 0.55f, t.aura3 },
                { 0.70f, -0.1f, 0.30f, t.aura3 },
            };
            for (const auto& b : blobs)
            {
                const float cx = b.x * (float) w, cy = b.y * (float) h, rr = b.r * (float) w;
                g.setGradientFill (ColourGradient (b.c.withAlpha (t.auraAlpha), cx, cy, b.c.withAlpha (0.0f), cx + rr, cy, true));
                g.fillEllipse (cx - rr, cy - rr, rr * 2.0f, rr * 2.0f);
            }
        }

        if (t.dark && ! t.scanlines)
        {
            g.setColour (t.ink.withAlpha (t.frosted ? 0.07f : 0.035f));
            for (int y = 10; y < h; y += 16)
                for (int x = 10; x < w; x += 16)
                    g.fillRect (x, y, 1, 1);
        }

        if (t.grain)
        {
            Random rng (1234);
            for (int i = 0; i < w * h / 6; ++i)
            {
                g.setColour (t.ink.withAlpha (rng.nextFloat() * 0.06f));
                g.fillRect (rng.nextInt (w), rng.nextInt (h), 1 + rng.nextInt (2), 1);
            }
        }
    }
    ctx.background = img;

    if (t.frosted)
    {
        auto small = img.rescaled (w / UiContext::frostScale, h / UiContext::frostScale, Graphics::highResamplingQuality);
        small = small.convertedToFormat (Image::ARGB);
        ImageConvolutionKernel kernel (11);
        kernel.createGaussianBlur (4.5f);
        for (int pass = 0; pass < 2; ++pass)
            kernel.applyToImage (small, small, small.getBounds());
        ctx.frosted = small;
    }
    else
    {
        ctx.frosted = {};
    }
}

void RipsawAudioProcessorEditor::paint (Graphics& g)
{
    const auto& t = ctx.theme;
    g.fillAll (t.bg);
    g.addTransform (AffineTransform::scale (uiScale));
    g.setImageResamplingQuality (Graphics::highResamplingQuality);
    if (ctx.background.isValid())
        g.drawImageAt (ctx.background, 0, 0);

    if (t.shadowAlpha > 0.0f)
    {
        auto shadow = [&] (Rectangle<int> r)
        {
            Path p;
            p.addRoundedRectangle (r.toFloat(), t.radius);
            DropShadow (Colours::black.withAlpha (t.shadowAlpha), 24, { 0, 10 }).drawForPath (g, p);
        };
        for (auto* s : panels())
            if (s->isVisible()) shadow (s->getBounds());
        shadow (vizBounds);
    }

    // Wordmark + edition pill
    g.setColour (t.dump);
    g.setFont (t.font (28.0f, true, true));
    g.drawText (t.mono ? "RIPSAW_" : "RIPSAW", 18, 12, 114, 34, Justification::centredLeft);
    {
       #if JucePlugin_IsSynth
        const String tag = "SYN";
        const Colour tc = t.pump;
       #else
        const String tag = "FX";
        const Colour tc = t.info;
       #endif
        Rectangle<float> badge (128.0f, 21.0f, 30.0f, 17.0f);
        g.setColour (tc.withAlpha (0.20f));
        g.fillRoundedRectangle (badge, 4.0f);
        g.setColour (tc.withAlpha (0.85f));
        g.drawRoundedRectangle (badge, 4.0f, 0.9f);
        g.setFont (t.monoFont (9.5f, true));
        g.drawText (tag, badge, Justification::centred);
    }

    // Segmented page tab rail + active-module pips
    {
        const Rectangle<float> rail ((float) pageA.getX() - 4.0f, 12.0f, (float) (pageCol.getRight() - pageA.getX()) + 8.0f, 36.0f);   // pageCol is the right-most tab
        const float rad = jmin (t.radius * 0.6f, 9.0f);
        g.setColour (t.frosted ? t.card.withAlpha (0.50f) : t.card);
        g.fillRoundedRectangle (rail, rad);
        g.setColour (t.line);
        g.drawRoundedRectangle (rail.reduced (0.5f), rad, 1.0f);

        TextButton* tabs[] { &pageA, &pageB, &pageC, &pageD, &pageE, &pageF, &pageG, &pageH, &pageS, &pageCol, &pageDraw };
        for (int i = 0; i < 11; ++i)
        {
            if (pageActive[(size_t) i])
            {
                const auto tb = tabs[i]->getBounds().toFloat();
                g.setColour (t.pump);
                g.fillEllipse (tb.getRight() - 6.0f, tb.getY() + 3.0f, 3.8f, 3.8f);
            }
        }
    }

    // Right header group wells (Forge | Theme | Preset)
    {
        const float rad = jmin (t.radius * 0.6f, 9.0f);
        auto drawGroupWell = [&] (int x0, int x1)
        {
            Rectangle<float> grp ((float) x0 - 4.0f, 12.0f, (float) (x1 - x0) + 8.0f, 36.0f);
            g.setColour (t.frosted ? t.card.withAlpha (0.42f) : t.card.withAlpha (0.85f));
            g.fillRoundedRectangle (grp, rad);
            g.setColour (t.line.withMultipliedAlpha (0.85f));
            g.drawRoundedRectangle (grp.reduced (0.5f), rad, 1.0f);
        };
        drawGroupWell (styleBox.getX(), mutateBtn.getRight());
        drawGroupWell (themeBox.getX() - 52, themeBox.getRight());
        drawGroupWell (abA.getX(), nextPreset.getRight());
    }

    // visualizer / perform bar
    {
        const auto bar = vizBar.toFloat();
        const float rad = jmin (t.radius * 0.6f, 10.0f);
        g.setColour (t.frosted ? t.card.withAlpha (0.45f) : t.card);
        g.fillRoundedRectangle (bar, rad);
        g.setColour (t.line);
        g.drawRoundedRectangle (bar.reduced (0.5f), rad, 1.0f);
        if (performMode)
        {
            const bool learning = ctx.learnBank >= 0;
            g.setColour (learning ? t.rug : t.muted);
            g.setFont (t.monoFont (11.0f, true));
            const String txt = learning
                ? ("LEARN ACTIVE (" + rip::CustomMacroState::bankDisplayName (ctx.learnBank, proc.getCustomMacros()) + ")  -  CLICK ANY KNOB TO MAP  (ESC CANCEL)")
                : "LIVE XY PAD  |  A-B & 4-CORNER MORPHING  |  CUSTOM MACRO & MIDI CC MAPPER";
            g.drawText (txt, stagePerfBtn.getRight() + 10, vizBar.getY(),
                        vizPop.getX() - stagePerfBtn.getRight() - 18, vizBar.getHeight(),
                        Justification::centredLeft, true);
        }
    }

    // macro bar
    {
        const auto bar = macroBounds.toFloat();
        const float rad = jmin (t.radius * 0.6f, 10.0f);
        g.setColour (t.frosted ? t.card.withAlpha (0.45f) : t.card);
        g.fillRoundedRectangle (bar, rad);
        g.setColour (t.line);
        g.drawRoundedRectangle (bar.reduced (0.5f), rad, 1.0f);
    }

    // Signal-chain chevrons between FX strips on Pages 0, 1, and 5
    if (page == 0 || page == 1 || page == 5)
    {
        g.setColour (t.faint);
        g.setFont (t.font (16.0f, true));
        if (page == 0)
        {
            ModulePanel* p1[] { &dist, &disperse, &comb, &formant, &filter, &phaser, &ott, &gate };
            for (int i = 0; i < 7; ++i)
                g.drawText (String::fromUTF8 ("\xe2\x80\xba"), p1[i]->getRight(), p1[i]->getY(), p1[i + 1]->getX() - p1[i]->getRight(), 42, Justification::centred);
        }
        else if (page == 1)
        {
            ModulePanel* p2[] { &pitch, &freaky, &smear, &suppress, &tape, &chorus, &space };
            for (int i = 0; i < 6; ++i)
                g.drawText (String::fromUTF8 ("\xe2\x80\xba"), p2[i]->getRight(), p2[i]->getY(), p2[i + 1]->getX() - p2[i]->getRight(), 42, Justification::centred);
        }
        else
        {
            ModulePanel* p6[] { &rkCrush, &rkRing, &rkShift, &rkTrans, &rkGlitch, &rkStop };
            for (int i = 0; i < 5; ++i)
                g.drawText (String::fromUTF8 ("\xe2\x80\xba"), p6[i]->getRight(), p6[i]->getY(), p6[i + 1]->getX() - p6[i]->getRight(), 42, Justification::centred);
        }
    }

    // Telemetry + tip bar
    {
        Rectangle<float> bar (18.0f, (float) UiContext::baseH - 44.0f, (float) UiContext::baseW - 36.0f, 32.0f);
        const float rad = jmin (t.radius * 0.5f, 8.0f);
        g.setColour (t.frosted ? t.card.withAlpha (0.58f) : t.card);
        g.fillRoundedRectangle (bar, rad);
        g.setColour (t.line);
        g.drawRoundedRectangle (bar.reduced (0.5f), rad, 1.0f);

        const bool flashing = Time::getMillisecondCounterHiRes() < flashUntil;
        const Colour tagCol = flashing ? (flashKind == 2 ? t.rug : t.info) : t.pump;
        const String tagTxt = flashing ? (flashKind == 2 ? "WARN" : "OK") : "TIP";
        auto badge = bar.withWidth (48.0f).reduced (5.0f, 6.0f);
        g.setColour (tagCol.withAlpha (0.20f));
        g.fillRoundedRectangle (badge, 4.0f);
        g.setColour (tagCol);
        g.setFont (t.monoFont (11.0f, true));
        g.drawText (tagTxt, badge, Justification::centred);

        // Right telemetry strip before scaleBtn
        const double bpm = proc.uiBpm.load() > 20.0 ? proc.uiBpm.load() : 140.0;
        const int activeMods = [&]
        {
            int c = 0;
            for (int i = 0; i < rip::kModSlots; ++i)
            {
                const String n (i + 1);
                if (proc.apvts.getRawParameterValue ("m" + n + "Src")->load() > 0.5f
                    && proc.apvts.getRawParameterValue ("m" + n + "Dst")->load() > 0.5f)
                    ++c;
            }
            return c;
        }();
        const float outPk = jmax (proc.uiOutPeak[0].load(), proc.uiOutPeak[1].load());
        const float pkDb = Decibels::gainToDecibels (outPk, -60.0f);
        const bool synOn = proc.apvts.getRawParameterValue ("synOn")->load() > 0.5f;
        String telem = String (roundToInt (bpm)) + " BPM  |  MOD " + String (activeMods) + "/" + String (rip::kModSlots);
        if (synOn) telem += "  |  SYN " + String (proc.bassSynth.uiActiveVoices.load()) + "/8";
        telem += "  |  " + (pkDb <= -59.0f ? "-INF dB" : (String (pkDb, 1) + " dB"));

        const float rightEdge = (float) scaleBtn.getX() - 8.0f;
        const float telemW = 290.0f;
        g.setColour (pkDb > 0.0f ? t.dump : t.muted);
        g.setFont (t.monoFont (11.5f, true));
        g.drawText (telem, Rectangle<float> (rightEdge - telemW, bar.getY(), telemW, bar.getHeight()), Justification::centredRight);

        g.setColour (t.ink);
        g.setFont (t.font (13.5f));
        g.drawText (tipText, Rectangle<float> (bar.getX() + 54.0f, bar.getY(), rightEdge - telemW - (bar.getX() + 64.0f), bar.getHeight()),
                    Justification::centredLeft, true);
    }
}

void RipsawAudioProcessorEditor::paintOverChildren (Graphics& g)
{
    if (ctx.dragPillActive && ctx.dragPillText.isNotEmpty())
    {
        Graphics::ScopedSaveState ss (g);
        g.addTransform (AffineTransform::scale (uiScale));
        const auto& t = ctx.theme;
        const Font f = t.monoFont (11.5f, true);
        g.setFont (f);
        const int pw = jlimit (72, 260, roundToInt (GlyphArrangement::getStringWidth (f, ctx.dragPillText)) + 18);
        constexpr int ph = 22;
        int px = ctx.dragPillKnobBounds.getCentreX() - pw / 2;
        int py = ctx.dragPillKnobBounds.getY() - ph - 6;
        if (py < 8) py = ctx.dragPillKnobBounds.getBottom() + 6;
        px = jlimit (8, UiContext::baseW - pw - 8, px);
        py = jlimit (8, UiContext::baseH - ph - 8, py);
        const Rectangle<float> pr ((float) px, (float) py, (float) pw, (float) ph);
        g.setColour (Colours::black.withAlpha (0.45f));
        g.fillRoundedRectangle (pr.translated (0.0f, 2.0f), 6.0f);
        g.setColour (t.card.withAlpha (0.96f));
        g.fillRoundedRectangle (pr, 6.0f);
        g.setColour (t.filter().withAlpha (0.85f));
        g.drawRoundedRectangle (pr.reduced (0.5f), 6.0f, 1.1f);
        g.setColour (t.ink);
        g.drawText (ctx.dragPillText, pr.toNearestInt(), Justification::centred);
    }

    if (! ctx.theme.scanlines) return;

    g.setColour (Colours::black.withAlpha (0.09f));
    for (int y = 0; y < getHeight(); y += 3)
        g.fillRect (0, y, getWidth(), 1);

    const auto c = getLocalBounds().toFloat().getCentre();
    ColourGradient vignette (Colours::transparentBlack, c.x, c.y, Colours::black.withAlpha (0.20f), 0.0f, 0.0f, true);
    vignette.addColour (0.60, Colours::transparentBlack);
    g.setGradientFill (vignette);
    g.fillAll();
}

void RipsawAudioProcessorEditor::layoutCanvas()
{
    const int W = UiContext::baseW, H = UiContext::baseH;
    const int margin = 18, gap = 14, sideW = 410;

    // header: wordmark + segmented 10-tab rail on left, grouped toolbars on right
    int tx = 166;
    for (auto [b, w] : std::initializer_list<std::pair<TextButton*, int>> {
             { &pageA, 62 }, { &pageB, 70 }, { &pageC, 74 }, { &pageD, 54 }, { &pageE, 42 }, { &pageDraw, 46 }, { &pageF, 46 }, { &pageG, 46 }, { &pageH, 88 }, { &pageS, 52 }, { &pageCol, 60 } })
    {
        b->setBounds (tx, 16, w, 28);
        tx += w + 2;
    }
    nextPreset.setBounds   (W - margin - 28, 16, 28, 28);
    favBtn.setBounds       (nextPreset.getX() - 3 - 28, 16, 28, 28);
    presetBtn.setBounds    (favBtn.getX() - 4 - 156, 16, 156, 28);
    prevPreset.setBounds   (presetBtn.getX() - 4 - 28, 16, 28, 28);
    cmdBtn.setBounds       (prevPreset.getX() - 6 - 48, 16, 48, 28);
    savePreset.setBounds   (cmdBtn.getX() - 6 - 48, 16, 48, 28);
    abB.setBounds          (savePreset.getX() - 4 - 28, 16, 28, 28);
    abA.setBounds          (abB.getX() - 3 - 28, 16, 28, 28);
    tuneThemeBtn.setBounds (abA.getX() - 16 - 48, 16, 48, 28);
    themeBox.setBounds     (tuneThemeBtn.getX() - 4 - 114, 16, 114, 28);
    mutateBtn.setBounds    (themeBox.getX() - 14 - 70, 16, 70, 28);
    forgeBtn.setBounds     (mutateBtn.getX() - 4 - 64, 16, 64, 28);
    styleBox.setBounds     (forgeBtn.getX() - 4 - 96, 16, 96, 28);

    // footer scale button inside bottom bar
    scaleBtn.setBounds (W - margin - 62, H - 40, 56, 24);

    // macro row: Undo/Redo/Hist/Locks | six macros | in/out meters
    macroBounds = { margin, 58, W - 2 * margin, 46 };
    {
        auto m = macroBounds.reduced (6, 4);
        auto ctl = m.removeFromLeft (206);
        undoBtn.setBounds  (ctl.removeFromLeft (44).reduced (0, 5)); ctl.removeFromLeft (3);
        redoBtn.setBounds  (ctl.removeFromLeft (44).reduced (0, 5)); ctl.removeFromLeft (3);
        histBtn.setBounds  (ctl.removeFromLeft (40).reduced (0, 5)); ctl.removeFromLeft (3);
        locksBtn.setBounds (ctl.removeFromLeft (69).reduced (0, 5));
        m.removeFromLeft (6);
        macroMeters->setBounds (m.removeFromRight (308));
        m.removeFromRight (8);
        const int cw = m.getWidth() / jmax (1, macros.size());
        for (auto* k : macros) k->setBounds (m.removeFromLeft (cw).reduced (4, 0));
    }

    // top block: LFO 1 + Drop Tools | VISUALIZER / PERFORM STAGE | LFO 2 + Master + Riser
    const int top = macroBounds.getBottom() + 12, vizH = 526;
    Rectangle<int> left (margin, top, sideW, vizH), right (W - margin - sideW, top, sideW, vizH);
    vizBounds = { left.getRight() + gap, top, right.getX() - left.getRight() - 2 * gap, vizH };
    vizBar = vizBounds.removeFromTop (36);
    vizBounds.removeFromTop (8);
    {
        auto b = vizBar.reduced (6, 4);
        stageVizBtn.setBounds (b.removeFromLeft (62));
        b.removeFromLeft (2);
        stagePerfBtn.setBounds (b.removeFromLeft (74));
        b.removeFromLeft (6);
        vizModeBox.setBounds (b.removeFromLeft (122));
        b.removeFromLeft (4);
        vizSubBox.setBounds (b.removeFromLeft (132));
        b.removeFromLeft (4);
        vizPalette.setBounds (b.removeFromLeft (114));
        b.removeFromLeft (4);
        vizAutoBox.setBounds (b.removeFromLeft (104));
        vizPop.setBounds (b.removeFromRight (68));
        b.removeFromRight (4);
        vizNext.setBounds (b.removeFromRight (84));
    }
    if (vizHost != nullptr) vizHost->setBounds (vizBounds);
    fallbackScope->setBounds (vizBounds);
    if (performView != nullptr) performView->setBounds (vizBounds);
    if (browserOverlay != nullptr) browserOverlay->setBounds (0, 0, W, H);
    if (cmdPalette != nullptr) cmdPalette->setBounds (0, 0, W, H);
    if (themeStudio != nullptr) themeStudio->setBounds (0, 0, W, H);

    lfo.setBounds (left.removeFromTop (258));
    left.removeFromTop (gap);
    drop.setBounds (left);

    mod2.setBounds (right.removeFromTop (132));
    right.removeFromTop (gap);
    master.setBounds (right.removeFromTop (140));
    right.removeFromTop (gap);
    riser.setBounds (right);

    // bottom area, shared by all 10 pages
    const int stripGap = 12;
    const Rectangle<int> area (margin, top + vizH + gap, W - 2 * margin, H - 52 - (top + vizH + gap));
    const int stripW = (area.getWidth() - 7 * stripGap) / 8;

    auto strips = [&] (std::initializer_list<ModulePanel*> list)
    {
        auto row = area;
        for (auto* s : list)
        {
            s->setBounds (row.removeFromLeft (stripW));
            row.removeFromLeft (stripGap);
        }
        return row;
    };
    strips ({ &dist, &disperse, &comb, &formant, &filter, &phaser, &ott, &gate });

    // page 2: full-width Spectral View over 7 balanced FX strips
    {
        auto a = area;
        specPanel.setBounds (a.removeFromTop (114));
        a.removeFromTop (10);
        const int w7 = (a.getWidth() - 6 * stripGap) / 7;
        for (auto* s : { &pitch, &freaky, &smear, &suppress, &tape, &chorus, &space })
        {
            s->setBounds (a.removeFromLeft (w7));
            a.removeFromLeft (stripGap);
        }
    }

    auto rows = [&] (ModulePanel& control, std::initializer_list<ModulePanel*> list)
    {
        auto a = area;
        control.setBounds (a.removeFromLeft (250));
        a.removeFromLeft (gap);
        const int rowGap = 10;
        const int n = (int) list.size();
        const int rh = (a.getHeight() - (n - 1) * rowGap) / n;
        for (auto* r : list)
        {
            r->setBounds (a.removeFromTop (rh));
            a.removeFromTop (rowGap);
        }
    };
    rows (gun, { &gunT, &gunB, &gunN, &gunH });
    {
        auto a = area;
        drumCtl.setBounds (a.removeFromLeft (250));
        a.removeFromLeft (gap);
        const int colW = (a.getWidth() - gap) / 2, rowGap = 10, rh = (a.getHeight() - 2 * rowGap) / 3;
        auto colA = a.removeFromLeft (colW);
        a.removeFromLeft (gap);
        auto colB = a;
        for (auto* r : { &drumK, &drumS, &drumH }) { r->setBounds (colA.removeFromTop (rh)); colA.removeFromTop (rowGap); }
        for (auto* r : { &drumX, &drumT, &drumB }) { r->setBounds (colB.removeFromTop (rh)); colB.removeFromTop (rowGap); }
    }

    // page 5: sequencer | env+random | lfo3+drunk | wide mod matrix
    {
        auto a = area;
        seqPanel.setBounds (a.removeFromLeft (396));
        a.removeFromLeft (gap);
        auto col = a.removeFromLeft (264);
        envPanel.setBounds (col.removeFromTop ((col.getHeight() - gap) / 2));
        col.removeFromTop (gap);
        rndPanel.setBounds (col);
        a.removeFromLeft (gap);
        auto col2 = a.removeFromLeft (264);
        lfo3Panel.setBounds (col2.removeFromTop ((col2.getHeight() - gap) / 2));
        col2.removeFromTop (gap);
        drkPanel.setBounds (col2);
        a.removeFromLeft (gap);
        matrixPanel.setBounds (a);
    }

    // page 11: draw envelopes | key curve
    {
        auto a = area;
        auto col = a.removeFromRight (600);
        a.removeFromRight (gap);
        drawPanel.setBounds (a);
        keyPanel.setBounds (col.removeFromTop (178));
        col.removeFromTop (10);
        charPanel.setBounds (col);
    }

    // page 7: looper | scatter | auto-pan
    {
        auto a = area;
        lpPanel.setBounds (a.removeFromLeft (640));
        a.removeFromLeft (gap);
        scPanel.setBounds (a.removeFromLeft (590));
        a.removeFromLeft (gap);
        apPanel.setBounds (a);
    }

    // page 6: the FX rack, six strips in signal order
    {
        auto row = area;
        const int w = (row.getWidth() - 5 * stripGap) / 6;
        for (auto* s : { &rkCrush, &rkRing, &rkShift, &rkTrans, &rkGlitch, &rkStop })
        {
            s->setBounds (row.removeFromLeft (w));
            row.removeFromLeft (stripGap);
        }
    }

    // page 8: Drop & Riser Studio (controls left | timeline over 5 sculpting panels)
    {
        auto a = area;
        dsCtl.setBounds (a.removeFromLeft (276));
        a.removeFromLeft (gap);
        dsTimePanel.setBounds (a.removeFromTop (132));
        a.removeFromTop (10);
        const int colGap = 10;
        const int w = (a.getWidth() - 4 * colGap) / 5;
        ModulePanel* cols[5] { &dsTonePanel, &dsNoisePanel, &dsRollPanel, &dsFxPanel, &dsImpPanel };
        for (int i = 0; i < 5; ++i)
        {
            if (i < 4) { cols[i]->setBounds (a.removeFromLeft (w)); a.removeFromLeft (colGap); }
            else       { cols[i]->setBounds (a); }
        }
    }

    // page 9: Bass Synth (6 panels)
    {
        auto a = area;
        const int colGap = 10;
        const int widths[6] { 232, 310, 310, 224, 314, 244 };
        ModulePanel* synCols[6] { &synVoicePanel, &synOscAPanel, &synOscBPanel, &synSubNzPanel, &synFiltPanel, &synEnvPanel };
        for (int i = 0; i < 6; ++i)
        {
            if (i < 5) { synCols[i]->setBounds (a.removeFromLeft (widths[i])); a.removeFromLeft (colGap); }
            else       { synCols[i]->setBounds (a); }
        }
    }

    // page 10: Colour Bass (controls left | harmony & spectrum over 5 sculpting panels)
    {
        auto a = area;
        cbCtl.setBounds (a.removeFromLeft (276));
        a.removeFromLeft (gap);
        cbHarmPanel.setBounds (a.removeFromTop (158));
        a.removeFromTop (10);
        const int colGap = 10;
        const int w = (a.getWidth() - 4 * colGap) / 5;
        ModulePanel* cols[5] { &cbSpecPanel, &cbModalPanel, &cbVoicePanel, &cbPrismPanel, &cbShaperPanel };
        for (int i = 0; i < 5; ++i)
        {
            if (i < 4) { cols[i]->setBounds (a.removeFromLeft (w)); a.removeFromLeft (colGap); }
            else       { cols[i]->setBounds (a); }
        }
    }
}

void RipsawAudioProcessorEditor::resized()
{
    uiScale = (float) getWidth() / (float) UiContext::baseW;
    scaleBtn.setButtonText (String (roundToInt (uiScale * 100.0f)) + "%");
    canvas.setTransform (AffineTransform());
    canvas.setBounds (0, 0, UiContext::baseW, UiContext::baseH);
    canvas.setTransform (AffineTransform::scale (uiScale));
    if (settings != nullptr)
        settings->setValue ("scale", (double) uiScale);
}
