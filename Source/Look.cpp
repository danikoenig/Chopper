#include "Look.h"
#include <cmath>

using namespace juce;

ChopperLook::ChopperLook() { setTheme (&ChopperColours::themeFor (0)); }

void ChopperLook::setTheme (const ChopperColours::Theme* t)
{
    th = t;
    const auto& T = *th;
    setColour (ComboBox::backgroundColourId, T.inset);
    setColour (ComboBox::outlineColourId, T.cardBorder);
    setColour (ComboBox::textColourId, T.text);
    setColour (ComboBox::arrowColourId, T.acc);
    setColour (PopupMenu::backgroundColourId, T.card);
    setColour (PopupMenu::textColourId, T.text);
    setColour (PopupMenu::headerTextColourId, T.textDim);
    setColour (PopupMenu::highlightedBackgroundColourId, T.acc.darker (0.3f));
    setColour (PopupMenu::highlightedTextColourId, Colours::white);
    setColour (TextButton::buttonColourId, T.btn);
    setColour (TextButton::textColourOffId, T.btnText);
    setColour (BubbleComponent::backgroundColourId, T.card);
    setColour (BubbleComponent::outlineColourId, T.cardBorder);
    setColour (TooltipWindow::backgroundColourId, T.card);
    setColour (TooltipWindow::textColourId, T.text);
    setColour (TooltipWindow::outlineColourId, T.cardBorder);
    setColour (Label::textColourId, T.text);
}

void drawLed (Graphics& g, Rectangle<float> r, bool on, Colour led, const ChopperColours::Theme& t)
{
    const auto c = r.getCentre();
    if (on)
    {
        g.setGradientFill (ColourGradient (led.withAlpha (0.45f * t.glowScale + 0.1f), c.x, c.y, led.withAlpha (0.0f), c.x + r.getWidth() * 1.1f, c.y, true));
        g.fillEllipse (r.expanded (r.getWidth() * 0.9f));
    }
    g.setColour (on ? led : t.knobTrack);
    g.fillEllipse (r);
    g.setColour (Colours::white.withAlpha (on ? 0.45f : 0.12f));
    g.fillEllipse (r.reduced (r.getWidth() * 0.28f).translated (-r.getWidth() * 0.08f, -r.getWidth() * 0.1f));
    g.setColour (Colours::black.withAlpha (0.6f));
    g.drawEllipse (r, 0.8f);
}

void ChopperLook::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float startAngle, float endAngle, Slider& s)
{
    const auto& T = *th;
    auto b = Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    const float size = jmin (b.getWidth(), b.getHeight());
    const auto c = b.getCentre();
    const float R = size * 0.5f;
    const float angle = startAngle + pos * (endAngle - startAngle);
    const bool ring = (bool) s.getProperties().getWithDefault ("ring", false);

    if (ring)
    {
        const float ar = R - 2.0f;
        Path bg; bg.addCentredArc (c.x, c.y, ar, ar, 0.0f, startAngle, endAngle, true);
        g.setColour (T.knobTrack); g.strokePath (bg, PathStrokeType (2.4f, PathStrokeType::curved, PathStrokeType::rounded));
        const bool bip = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
        const float from = bip ? startAngle + (float) s.valueToProportionOfLength (0.0) * (endAngle - startAngle) : startAngle;
        if (std::abs (angle - from) > 0.01f)
        {
            Path v; v.addCentredArc (c.x, c.y, ar, ar, 0.0f, jmin (from, angle), jmax (from, angle), true);
            g.setColour (T.acc.withAlpha (0.25f * T.glowScale)); g.strokePath (v, PathStrokeType (5.0f, PathStrokeType::curved, PathStrokeType::rounded));
            g.setColour (T.acc); g.strokePath (v, PathStrokeType (2.4f, PathStrokeType::curved, PathStrokeType::rounded));
        }
    }
    else
    {
        const int ticks = 11;
        for (int i = 0; i < ticks; ++i)
        {
            const float a = startAngle + (float) i / (float) (ticks - 1) * (endAngle - startAngle);
            const float r0 = R - 1.0f, r1 = R - (i % 5 == 0 ? 4.5f : 3.2f);
            g.setColour (T.text.withAlpha (i % 5 == 0 ? 0.7f : 0.35f));
            g.drawLine (c.x + std::sin (a) * r0, c.y - std::cos (a) * r0, c.x + std::sin (a) * r1, c.y - std::cos (a) * r1, 1.0f);
        }
    }

    const float bodyR = R - 6.0f;
    auto body = Rectangle<float> (bodyR * 2, bodyR * 2).withCentre (c);
    g.setColour (Colours::black.withAlpha (0.5f));
    g.fillEllipse (body.expanded (1.5f).translated (0.0f, 1.5f));
    const auto hi = T.knobBody.brighter (0.45f), lo = T.knobBody.darker (0.55f);
    g.setGradientFill (ColourGradient (hi, body.getX(), body.getY(), lo, body.getRight(), body.getBottom(), false));
    g.fillEllipse (body);
    for (int i = 0; i < 28; ++i)
    {
        const float a = (float) i / 28.0f * MathConstants<float>::twoPi;
        g.setColour (Colours::white.withAlpha (0.05f));
        g.drawLine (c.x + std::sin (a) * bodyR * 0.9f, c.y - std::cos (a) * bodyR * 0.9f, c.x + std::sin (a) * bodyR, c.y - std::cos (a) * bodyR, 0.8f);
    }
    g.setColour (T.knobBody.brighter (0.8f).withAlpha (0.7f));
    g.drawEllipse (body.reduced (0.5f), 1.0f);
    auto cap = body.reduced (bodyR * 0.22f);
    g.setGradientFill (ColourGradient (T.knobBody.brighter (0.25f), cap.getX(), cap.getY(), T.knobBody.darker (0.3f), cap.getRight(), cap.getBottom(), false));
    g.fillEllipse (cap);
    g.setColour (Colours::white.withAlpha (s.isMouseOverOrDragging() ? 0.22f : 0.1f));
    g.drawEllipse (cap, 0.8f);
    const float r0 = bodyR * 0.30f, r1 = bodyR * 0.93f;
    g.setColour (T.text);
    g.drawLine (c.x + std::sin (angle) * r0, c.y - std::cos (angle) * r0, c.x + std::sin (angle) * r1, c.y - std::cos (angle) * r1, 2.2f);
}

void ChopperLook::drawLinearSlider (Graphics& g, int x, int y, int w, int h, float pos, float, float, Slider::SliderStyle style, Slider& s)
{
    if (style != Slider::LinearVertical)
    {
        LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, pos, 0, 0, style, s);
        return;
    }
    const auto& T = *th;
    const float capH = 20.0f, capW = jmin (36.0f, (float) w - 4.0f);
    const float top = (float) y + capH * 0.5f, bottom = (float) (y + h) - capH * 0.5f;
    const float cx = (float) x + (float) w * 0.5f;

    // Skala
    for (int i = 0; i <= 10; ++i)
    {
        const float yy = top + (bottom - top) * (float) i / 10.0f;
        const float len = (i % 5 == 0) ? 7.0f : 4.0f;
        g.setColour (T.textDim.withAlpha (i % 5 == 0 ? 0.7f : 0.4f));
        g.fillRect (cx - capW * 0.5f - len + 2.0f, yy - 0.5f, len, 1.0f);
        g.fillRect (cx + capW * 0.5f - 2.0f, yy - 0.5f, len, 1.0f);
    }
    // Schlitz
    auto slot = Rectangle<float> (cx - 3.0f, top, 6.0f, bottom - top);
    g.setColour (T.inset);
    g.fillRoundedRectangle (slot, 3.0f);
    g.setColour (Colours::black.withAlpha (0.6f));
    g.drawRoundedRectangle (slot, 3.0f, 1.0f);
    // Aufleuchten, wenn das Pad spielt: Schlitz unter der Kappe und Schein um die Kappe
    const float glow = (float) s.getProperties().getWithDefault ("glow", 0.0f);
    auto cap = Rectangle<float> (capW, capH).withCentre ({ cx, pos });
    if (glow > 0.01f)
    {
        auto lit = Rectangle<float> (cx - 2.0f, pos, 4.0f, bottom - pos);
        g.setColour (T.blue.withAlpha (0.75f * glow));
        g.fillRoundedRectangle (lit, 2.0f);
        for (int k = 3; k >= 1; --k)
        {
            g.setColour (T.blue.withAlpha (0.13f * glow));
            g.fillRoundedRectangle (cap.expanded (3.0f * (float) k), 4.0f + 2.0f * (float) k);
        }
    }
    g.setColour (Colours::black.withAlpha (0.5f));
    g.fillRoundedRectangle (cap.translated (0.0f, 2.0f), 3.0f);
    g.setGradientFill (ColourGradient (T.knobBody.brighter (0.5f), 0, cap.getY(), T.knobBody.darker (0.5f), 0, cap.getBottom(), false));
    g.fillRoundedRectangle (cap, 3.0f);
    g.setColour (Colours::white.withAlpha (s.isMouseOverOrDragging() ? 0.25f : 0.12f));
    g.drawRoundedRectangle (cap.reduced (0.5f), 3.0f, 0.8f);
    g.setColour (T.blue.withAlpha (jmin (1.0f, 0.35f * T.glowScale + 0.1f + 0.6f * glow)));
    g.fillRect (cap.getX() + 2.0f, cap.getCentreY() - 2.5f, cap.getWidth() - 4.0f, 5.0f);
    g.setColour (T.blue.interpolatedWith (Colours::white, 0.55f * glow));
    g.fillRect (cap.getX() + 3.0f, cap.getCentreY() - 1.0f, cap.getWidth() - 6.0f, 2.0f);
}

void ChopperLook::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox& box)
{
    const auto& T = *th;
    auto r = Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (T.inset);
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (box.isMouseOver (true) ? T.textDim : T.cardBorder);
    g.drawRoundedRectangle (r, 3.0f, 1.0f);
    Path p; const float ax = (float) w - 10.0f, ay = (float) h * 0.5f;
    p.addTriangle (ax - 3.5f, ay - 2, ax + 3.5f, ay - 2, ax, ay + 2.5f);
    g.setColour (T.acc);
    g.fillPath (p);
}
void ChopperLook::positionComboBoxText (ComboBox& box, Label& l)
{
    l.setBounds (4, 0, box.getWidth() - 16, box.getHeight());
    l.setFont (getComboBoxFont (box));
    l.setJustificationType (Justification::centredLeft);
}
Font ChopperLook::getComboBoxFont (ComboBox&) { return F (10.0f); }
Font ChopperLook::getPopupMenuFont() { return F (13.0f, false); }
Font ChopperLook::getSliderPopupFont (Slider&) { return F (11.0f); }

void ChopperLook::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool hi, bool down)
{
    const auto& T = *th;
    const bool on = (bool) b.getProperties().getWithDefault ("on", false);
    const bool warn = (bool) b.getProperties().getWithDefault ("warn", false);
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const float rad = jmin (3.0f, T.radius);
    g.setColour (down ? T.btnHover.brighter (0.1f) : (hi ? T.btnHover : T.btn));
    g.fillRoundedRectangle (r, rad);
    if (on || warn)
    {
        g.setColour (T.acc.withAlpha (0.2f * T.glowScale));
        g.drawRoundedRectangle (r.expanded (1.0f), rad + 1.0f, 2.0f);
    }
    g.setColour (on || warn ? T.acc : T.cardBorder.brighter (0.3f));
    g.drawRoundedRectangle (r, rad, 1.0f);
}
void ChopperLook::drawButtonText (Graphics& g, TextButton& b, bool, bool)
{
    const auto& T = *th;
    const bool on = (bool) b.getProperties().getWithDefault ("on", false);
    const bool warn = (bool) b.getProperties().getWithDefault ("warn", false);
    g.setColour (on || warn ? T.acc : (b.isEnabled() ? T.btnText : T.textDim));
    g.setFont (F (jmin (10.5f, (float) b.getHeight() - 8.0f)));
    g.drawText (b.getButtonText(), b.getLocalBounds().reduced (3, 0), Justification::centred, false);
}
