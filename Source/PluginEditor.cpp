#include "PluginEditor.h"

using namespace juce;
using namespace ChopperIds;

namespace
{
    // Kartenpositionen im Entwurf (1640 x 820)
    const Rectangle<int> headerR  { 14, 14, 1612, 44 };
    const Rectangle<int> displayR { 14, 78, 540, 200 };
    const Rectangle<int> sliceR   { 14, 298, 540, 96 };
    const Rectangle<int> padsR    { 14, 414, 540, 392 };
    const Rectangle<int> mixerR   { 570, 78, 666, 728 };
    constexpr int fxX = 1252, fxW = 374, fxH = 134, fxGap = 14;
    Rectangle<int> fxCard (int i) { return { fxX, 78 + i * (fxH + fxGap), fxW, fxH }; }
    constexpr int stripX0 = 636, stripW = 68, stripStep = 74, rowY0 = 132, rowH = 50;
    const Rectangle<int> waveR { 36, 120, 496, 142 };
}

//==============================================================================
ParamKnob::ParamKnob (ChopperEditor& e, const String& l, bool text, bool ring, bool isFader)
    : ed (e), label (l), showText (text), fader (isFader)
{
    slider.setSliderStyle (fader ? Slider::LinearVertical : Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, true, 0, 0);
    if (! fader)
    {
        slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
        slider.setMouseDragSensitivity (180);
    }
    slider.getProperties().set ("ring", ring);
    auto show = [this]
    {
        if (param != nullptr)
            ed.readout (param->getName (40), param->getCurrentValueAsText());
        repaint();
    };
    slider.onDragStart = show;
    slider.onValueChange = [this, show] { if (slider.isMouseButtonDown()) show(); else repaint(); };
    addAndMakeVisible (slider);
}

void ParamKnob::bind (RangedAudioParameter* p)
{
    att.reset();
    param = p;
    if (p == nullptr) return;
    att = std::make_unique<SliderParameterAttachment> (*p, slider);
    slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
    repaint();
}

void ParamKnob::resized()
{
    if (fader)     slider.setBounds (getLocalBounds());
    else if (side) slider.setBounds (0, 0, getHeight(), getHeight());
    else           slider.setBounds ((getWidth() - 42) / 2, 0, 42, 42);
}

void ParamKnob::paint (Graphics& g)
{
    if (fader || label.isEmpty()) return;
    const auto& T = ed.T();
    if (side)
    {
        const int x = getHeight() + 4;
        g.setColour (T.textDim);
        g.setFont (ed.lnf.F (9.5f));
        g.drawText (label, x, getHeight() / 2 - 12, getWidth() - x, 12, Justification::centredLeft, false);
        if (param != nullptr)
        {
            g.setColour (T.text);
            g.setFont (ed.lnf.F (9.5f, false));
            g.drawText (param->getCurrentValueAsText(), x, getHeight() / 2, getWidth() - x, 12, Justification::centredLeft, false);
        }
        return;
    }
    g.setColour (T.textDim);
    g.setFont (ed.lnf.F (9.5f));
    g.drawText (label, 0, 44, getWidth(), 12, Justification::centred, false);
    if (showText && param != nullptr)
    {
        g.setColour (T.text);
        g.setFont (ed.lnf.F (9.5f, false));
        g.drawText (param->getCurrentValueAsText(), 0, 56, getWidth(), 12, Justification::centred, false);
    }
}

//==============================================================================
LedButton::LedButton (ChopperEditor& e, RangedAudioParameter* p, const String& l) : ed (e), param (p), label (l)
{
    att = std::make_unique<ParameterAttachment> (*param, [this] (float v) { on = v > 0.5f; repaint(); });
    att->sendInitialUpdate();
}
void LedButton::paint (Graphics& g)
{
    const auto& T = ed.T();
    const float d = 9.0f;
    drawLed (g, Rectangle<float> (d, d).withCentre ({ 6.0f, (float) getHeight() * 0.5f }), on, T.acc, T);
    g.setColour (T.text);
    g.setFont (ed.lnf.F (10.0f));
    g.drawText (label, 16, 0, getWidth() - 16, getHeight(), Justification::centredLeft, false);
}
void LedButton::mouseDown (const MouseEvent&) { att->setValueAsCompleteGesture (on ? 0.0f : 1.0f); }

//==============================================================================
Segmented::Segmented (RangedAudioParameter* p, StringArray labels) : param (p)
{
    for (int i = 0; i < labels.size(); ++i)
    {
        auto* b = buttons.add (new TextButton (labels[i]));
        b->onClick = [this, i] { att->setValueAsCompleteGesture ((float) i); };
        addAndMakeVisible (b);
    }
    att = std::make_unique<ParameterAttachment> (*param, [this] (float v) { update (roundToInt (v)); });
    att->sendInitialUpdate();
}
void Segmented::update (int idx)
{
    for (int i = 0; i < buttons.size(); ++i)
    {
        buttons[i]->getProperties().set ("on", i == idx);
        buttons[i]->repaint();
    }
}
void Segmented::resized()
{
    const int n = buttons.size(), gap = 3;
    const float w = (float) (getWidth() - gap * (n - 1)) / (float) n;
    for (int i = 0; i < n; ++i)
        buttons[i]->setBounds (roundToInt ((float) i * (w + (float) gap)), 0, roundToInt (w), getHeight());
}

//==============================================================================
void PopButton::paintButton (Graphics& g, bool over, bool)
{
    if (auto* l = dynamic_cast<ChopperLook*> (&getLookAndFeel()))
    {
        const auto& T = l->theme();
        auto r = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (T.inset);
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (over ? T.textDim : T.cardBorder);
        g.drawRoundedRectangle (r, 3.0f, 1.0f);
        g.setColour (T.text);
        g.setFont (l->F (10.0f));
        g.drawText (getButtonText(), getLocalBounds().reduced (6, 0).withTrimmedRight (10), Justification::centredLeft, false);
        Path p; const float ax = (float) getWidth() - 10.0f, ay = (float) getHeight() * 0.5f;
        p.addTriangle (ax - 3.5f, ay - 2, ax + 3.5f, ay - 2, ax, ay + 2.5f);
        g.setColour (T.acc);
        g.fillPath (p);
    }
}

void MenuButton::paintButton (Graphics& g, bool over, bool down)
{
    if (auto* l = dynamic_cast<ChopperLook*> (&getLookAndFeel()))
    {
        const auto& T = l->theme();
        auto r = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (down || over ? T.btnHover : T.btn);
        g.fillRoundedRectangle (r, jmin (3.0f, T.radius));
        g.setColour (over ? T.acc : T.cardBorder.brighter (0.3f));
        g.drawRoundedRectangle (r, jmin (3.0f, T.radius), 1.0f);
        g.setColour (T.btnText);
        for (int i = -1; i <= 1; ++i)
            g.fillRect (r.getCentreX() - 7.0f, r.getCentreY() - 1.0f + (float) i * 5.0f, 14.0f, 2.0f);
    }
}

//==============================================================================
void DragExportButton::mouseDrag (const MouseEvent& e)
{
    if (started || e.getDistanceFromDragStart() < 6) return;
    started = true;
    auto f = makeFile ? makeFile() : File();
    if (f.existsAsFile())
        DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
}

//==============================================================================
WaveView::WaveView (ChopperEditor& e) : ed (e) { setRepaintsOnMouseActivity (false); }

void WaveView::refresh()
{
    if (dragMarker >= 0) return;   // waehrend des Ziehens nichts austauschen, mouseUp holt nach
    data = ed.proc.getData();
    const void* id = data ? (const void*) data->audio.get() : nullptr;
    if (id != audioId) { audioId = id; zoomAll(); }
    rebuildMarks();
    version = -1;
    repaint();
}

void WaveView::zoomAll()
{
    viewStart = 0.0;
    viewLen = data ? (double) data->length() : 0.0;
    repaint();
}

void WaveView::rebuildMarks()
{
    mk.clear();
    if (! data) return;
    for (size_t i = 0; i < data->slices.size(); ++i)
        mk.push_back ({ data->slices[i], true, data->isLocked (data->slices[i]) });
    for (int p : data->inactive)
        mk.push_back ({ p, false, data->isLocked (p) });
    std::sort (mk.begin(), mk.end(), [] (const Mk& a, const Mk& b) { return a.pos < b.pos; });
}

bool WaveView::zoomed() const { return data && viewLen < (double) data->length() - 0.5; }

void WaveView::clampView()
{
    if (! data || data->length() == 0) return;
    const double len = (double) data->length();
    viewLen = jlimit (jmin (len, 48.0), len, viewLen);
    viewStart = jlimit (0.0, len - viewLen, viewStart);
}

void WaveView::zoomAround (float x, double factor)
{
    if (! data || data->length() == 0) return;
    const double anchor = xToPos (x);
    const double frac = (double) x / jmax (1, getWidth());
    viewLen *= factor;
    clampView();
    viewStart = anchor - frac * viewLen;
    clampView();
    repaint();
}

void WaveView::scrollBy (double samples)
{
    viewStart += samples;
    clampView();
    repaint();
}

Rectangle<float> WaveView::overviewBar() const
{
    return { 0.0f, (float) getHeight() - 7.0f, (float) getWidth(), 7.0f };
}

double WaveView::xToPos (float x) const
{
    if (getWidth() <= 0) return 0.0;
    return viewStart + (double) x / (double) getWidth() * viewLen;
}
int WaveView::xToSample (float x) const
{
    if (! data || data->length() == 0) return 0;
    return jlimit (0, data->length() - 1, (int) std::lround (xToPos (x)));
}
float WaveView::sampleToX (double s) const
{
    if (viewLen <= 0.0) return 0.0f;
    return (float) ((s - viewStart) / viewLen * getWidth());
}
float WaveView::tabWidth (int num, bool locked) const
{
    const float tw = GlyphArrangement::getStringWidth (ed.lnf.F (9.0f), String (num)) + 6.0f;
    return locked ? tw + 8.0f : tw;
}

int WaveView::markerAt (Point<float> p) const
{
    const bool tr = ed.proc.isTransientMode();
    // 1. Nummern-Schild oben (aktive Marker), von rechts nach links, damit das oberste gewinnt
    if (p.y < laneH + 2.0f)
    {
        int num = 0;
        std::vector<std::pair<int, int>> act;   // Index, Nummer
        for (int i = 0; i < (int) mk.size(); ++i) if (mk[(size_t) i].active) act.push_back ({ i, ++num });
        for (auto it = act.rbegin(); it != act.rend(); ++it)
        {
            const auto& m = mk[(size_t) it->first];
            if (m.pos == 0 && ! tr) continue;
            const float x = sampleToX (m.pos);
            if (p.x >= x - 4.0f && p.x <= x + 4.0f + tabWidth (it->second, m.locked && m.pos > 0)) return it->first;
        }
    }
    // 2. Linie
    int best = -1;
    float bestD = 6.0f;
    for (int i = 0; i < (int) mk.size(); ++i)
    {
        if (mk[(size_t) i].pos == 0 && ! tr) continue;   // Grid: Start fix
        const float d = std::abs (sampleToX (mk[(size_t) i].pos) - p.x);
        if (d < bestD) { bestD = d; best = i; }
    }
    return best;
}

bool WaveView::nearMarker (float x, float px) const
{
    for (auto& m : mk) if (std::abs (sampleToX (m.pos) - x) < px) return true;
    return false;
}

int WaveView::sliceAt (int sample) const
{
    if (! data) return -1;
    int s = -1;   // vor dem ersten Marker: keine Slice
    for (int i = 0; i < (int) data->slices.size(); ++i) if (data->slices[(size_t) i] <= sample) s = i;
    return s;
}

static void drawPadlock (Graphics& g, float x, float y, Colour c)
{
    // 6 x 8 px: Buegel oben, Koerper unten
    g.setColour (c);
    Path shackle;
    shackle.addCentredArc (x + 3.0f, y + 3.2f, 1.9f, 2.2f, 0.0f, -MathConstants<float>::halfPi, MathConstants<float>::halfPi, true);
    g.strokePath (shackle, PathStrokeType (1.1f));
    g.fillRoundedRectangle (x, y + 3.4f, 6.0f, 4.6f, 0.8f);
}

void WaveView::paint (Graphics& g)
{
    const auto& T = ed.T();
    const int w = getWidth(), h = getHeight();
    if (! data || data->length() == 0)
    {
        g.setColour (T.textDim);
        g.setFont (ed.lnf.F (12.0f));
        g.drawText ("DROP A LOOP HERE  (WAV / AIFF)   OR CLICK TO LOAD", getLocalBounds(), Justification::centred);
        return;
    }
    if (viewLen <= 0.0) zoomAll();
    const auto& a = *data->audio;
    const int len = a.getNumSamples();
    const double spp = viewLen / jmax (1, w);   // Samples pro Pixel
    auto mono = [&a] (int s) { return 0.5f * (a.getSample (0, s) + a.getSample (1, s)); };

    if (spp >= 1.0 && (version != ed.proc.dataVersion.load() || peaksW != w || std::abs (peaksStart - viewStart) > 1.0e-6 || std::abs (peaksLen - viewLen) > 1.0e-6))
    {
        version = ed.proc.dataVersion.load();
        peaksW = w; peaksStart = viewStart; peaksLen = viewLen;
        peaks.assign ((size_t) w * 2, 0.0f);
        for (int x = 0; x < w; ++x)
        {
            const int s0 = jlimit (0, len, (int) (viewStart + x * spp));
            const int s1 = jlimit (0, len, jmax (s0 + 1, (int) (viewStart + (x + 1) * spp)));
            float mn = 0.0f, mx = 0.0f;
            for (int s = s0; s < s1; ++s)
            {
                const float v = mono (s);
                mn = jmin (mn, v); mx = jmax (mx, v);
            }
            peaks[(size_t) x * 2] = mn; peaks[(size_t) x * 2 + 1] = mx;
        }
    }

    const auto& sl = data->slices;
    const int sel = ed.selectedSlice();
    if (isPositiveAndBelow (sel, (int) sl.size()))
    {
        const float x0 = sampleToX (sl[(size_t) sel]);
        const float x1 = sel + 1 < (int) sl.size() ? sampleToX (sl[(size_t) sel + 1]) : sampleToX (len);
        g.setColour (T.acc.withAlpha (0.12f));
        g.fillRect (jmax (0.0f, x0), 0.0f, jmin ((float) w, x1) - jmax (0.0f, x0), (float) h);
    }
    const float mid = (float) h * 0.5f, amp = (float) h * 0.46f;
    g.setColour (T.wave.withAlpha (0.18f));
    g.drawHorizontalLine ((int) mid, 0.0f, (float) w);
    g.setColour (T.wave);
    if (spp >= 1.0)
    {
        for (int x = 0; x < w; ++x)
        {
            const float y0 = mid - peaks[(size_t) x * 2 + 1] * amp, y1 = mid - peaks[(size_t) x * 2] * amp;
            g.fillRect ((float) x, y0, 1.0f, jmax (1.0f, y1 - y0));
        }
    }
    else
    {
        // ganz nah: einzelne Samples als Linie, ab 6 px Abstand mit Punkten
        Path p;
        const int s0 = jmax (0, (int) std::floor (viewStart) - 1), s1 = jmin (len - 1, (int) std::ceil (viewStart + viewLen) + 1);
        for (int s = s0; s <= s1; ++s)
        {
            const float x = sampleToX (s), y = mid - mono (s) * amp;
            if (s == s0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        g.strokePath (p, PathStrokeType (1.2f));
        if (1.0 / spp >= 6.0)
            for (int s = s0; s <= s1; ++s)
                g.fillEllipse (sampleToX (s) - 1.5f, mid - mono (s) * amp - 1.5f, 3.0f, 3.0f);
    }

    // vor dem ersten Marker: wird nicht gespielt
    if (! sl.empty() && sl.front() > 0)
    {
        const float x1 = jmin ((float) w, sampleToX (sl.front()));
        if (x1 > 0.0f)
        {
            g.setColour (T.inset.withAlpha (0.6f));
            g.fillRect (0.0f, 0.0f, x1, (float) h);
        }
    }
    // Marker-Leiste oben
    g.setColour (T.wave.withAlpha (0.05f));
    g.fillRect (0.0f, 0.0f, (float) w, laneH);

    // Marker: aktiv = Akzentfarbe mit Nummer oben, grau = ueber dem 16er-Limit (Dreieck unten),
    // Schloss = gesperrt. Graue zuerst, damit die aktiven obenauf liegen.
    g.setFont (ed.lnf.F (9.0f));
    const float bottom = (float) h - (zoomed() ? 9.0f : 1.0f);
    for (int i = 0; i < (int) mk.size(); ++i)
    {
        const auto& m = mk[(size_t) i];
        if (m.active) continue;
        const float x = sampleToX (m.pos);
        if (x < -10.0f || x > (float) w + 10.0f) continue;
        const Colour c = T.textDim.withAlpha (i == dragMarker ? 0.9f : 0.45f);
        g.setColour (c.withMultipliedAlpha (0.6f));
        g.fillRect (x, 0.0f, 1.0f, bottom);
        g.setColour (c);
        Path tri;
        tri.addTriangle (x - 4.0f, bottom, x + 4.0f, bottom, x, bottom - 6.0f);
        g.fillPath (tri);
        if (m.locked) drawPadlock (g, x + 5.0f, bottom - 8.0f, c);
    }
    int activeIdx = 0;
    for (int i = 0; i < (int) mk.size(); ++i)
    {
        const auto& m = mk[(size_t) i];
        if (! m.active) continue;
        const int num = ++activeIdx;
        const float x = sampleToX (m.pos);
        if (x < -40.0f || x > (float) w + 2.0f) continue;
        const bool goner = i == dragMarker && dragOut;   // wird beim Loslassen geloescht
        g.setColour (goner ? T.textDim.withAlpha (0.4f) : T.acc);
        g.fillRect (x, 0.0f, i == dragMarker ? 2.0f : 1.5f, (float) h);
        const String n (num);
        const bool lockIcon = m.locked && m.pos > 0;
        const float tw = tabWidth (num, lockIcon);
        g.fillRoundedRectangle (x + 2.0f, 2.0f, tw, 12.0f, 2.0f);
        g.setColour (T.inset);
        g.drawText (n, (int) x + 2, 2, (int) tw - (lockIcon ? 8 : 0), 12, Justification::centred, false);
        if (lockIcon)
            drawPadlock (g, x + 2.0f + tw - 9.0f, 4.0f, T.inset);
    }

    // Uebersicht beim Zoomen: ganzer Loop unten, heller Bereich = sichtbarer Ausschnitt
    if (zoomed())
    {
        const auto r = overviewBar();
        g.setColour (T.inset.withAlpha (0.85f));
        g.fillRect (r);
        g.setColour (T.wave.withAlpha (0.25f));
        g.fillRect (r.reduced (0.0f, 2.0f));
        g.setColour (T.acc.withAlpha (0.35f));
        for (int p : sl) g.fillRect ((float) p / len * r.getWidth(), r.getY() + 2.0f, 1.0f, r.getHeight() - 4.0f);
        const float tx = (float) (viewStart / len) * r.getWidth();
        const float twid = jmax (6.0f, (float) (viewLen / len) * r.getWidth());
        g.setColour (T.acc.withAlpha (draggingOverview ? 0.9f : 0.65f));
        g.fillRoundedRectangle (tx, r.getY() + 1.0f, twid, r.getHeight() - 2.0f, 2.0f);
    }
}

void WaveView::mouseMove (const MouseEvent& e)
{
    if (! data) { setMouseCursor (MouseCursor::NormalCursor); return; }
    if (zoomed() && overviewBar().contains (e.position)) setMouseCursor (MouseCursor::DraggingHandCursor);
    else if (markerAt (e.position) >= 0) setMouseCursor (MouseCursor::LeftRightResizeCursor);
    else setMouseCursor (e.position.y < laneH ? MouseCursor::CrosshairCursor : MouseCursor::NormalCursor);
}

void WaveView::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w)
{
    if (! data || data->length() == 0) return;
    const bool horizontal = e.mods.isShiftDown() || std::abs (w.deltaX) > std::abs (w.deltaY);
    if (horizontal)
    {
        const float d = std::abs (w.deltaX) > std::abs (w.deltaY) ? w.deltaX : w.deltaY;
        scrollBy (-(double) d * viewLen * 0.6);
        return;
    }
    const float dy = w.isReversed ? -w.deltaY : w.deltaY;
    zoomAround (e.position.x, std::exp (-(double) dy * 2.0));
}

void WaveView::mouseMagnify (const MouseEvent& e, float scale)
{
    if (scale > 0.0f) zoomAround (e.position.x, 1.0 / scale);
}

void WaveView::mouseDown (const MouseEvent& e)
{
    draggingSlice = false;
    draggingOverview = false;
    dragMarker = -1;
    if (! data || data->length() == 0) { ed.openFileChooser(); return; }
    const int hit = markerAt (e.position);
    if (e.mods.isPopupMenu())
    {
        if (hit >= 0) showMarkerMenu (hit);
        else showViewMenu (e.position.x);
        return;
    }
    if (zoomed() && overviewBar().contains (e.position))
    {
        draggingOverview = true;
        const double pos = (double) e.position.x / getWidth() * data->length();
        overviewGrab = (pos >= viewStart && pos <= viewStart + viewLen) ? pos - viewStart : viewLen * 0.5;
        viewStart = pos - overviewGrab;
        clampView();
        repaint();
        return;
    }
    if (hit >= 0)
    {
        if (e.mods.isCommandDown())   // Cmd-Klick: Schloss an/aus
        {
            if (ed.proc.isTransientMode() && mk[(size_t) hit].pos > 0)
                ed.proc.setMarkerLocked (mk[(size_t) hit].pos, ! mk[(size_t) hit].locked);
            ed.refreshAll();
            return;
        }
        dragMarker = hit;
        dragOrigPos = mk[(size_t) hit].pos;
        freeDrag = e.mods.isAltDown();
        dragOut = false;
        return;
    }
    if (e.position.y < laneH)   // Klick in die Marker-Leiste: neuer Marker
    {
        if (nearMarker (e.position.x, 10.0f)) return;   // zu nah an einem bestehenden
        ed.proc.addMarker (xToSample (e.position.x), ! e.mods.isAltDown());
        ed.refreshAll();
        return;
    }
    pressSlice = sliceAt (xToSample (e.position.x));
    if (pressSlice < 0) return;
    ed.selectSlice (pressSlice);
    ed.proc.previewSlice (pressSlice);
    previewing = true;
}

void WaveView::mouseDrag (const MouseEvent& e)
{
    if (! data) return;
    if (draggingOverview)
    {
        viewStart = (double) e.position.x / getWidth() * data->length() - overviewGrab;
        clampView();
        repaint();
        return;
    }
    if (dragMarker >= 0)
    {
        // am Rand mitscrollen, wenn gezoomt
        if (zoomed())
        {
            if (e.position.x < 0.0f) scrollBy (-viewLen * 0.02);
            if (e.position.x > (float) getWidth()) scrollBy (viewLen * 0.02);
        }
        dragOut = e.position.y < -24.0f || e.position.y > (float) getHeight() + 24.0f;
        const int lo = dragMarker > 0 ? mk[(size_t) dragMarker - 1].pos + 64 : 0;
        const int hi = dragMarker + 1 < (int) mk.size() ? mk[(size_t) dragMarker + 1].pos - 64 : data->length() - 64;
        mk[(size_t) dragMarker].pos = jlimit (lo, jmax (lo, hi), xToSample (e.position.x));
        freeDrag = e.mods.isAltDown();
        repaint();
        return;
    }
    if (! draggingSlice && pressSlice >= 0 && e.getDistanceFromDragStart() > 10)
    {
        draggingSlice = true;
        Image img (Image::ARGB, 60, 26, true);
        {
            Graphics g (img);
            g.setColour (ed.T().acc.withAlpha (0.85f));
            g.fillRoundedRectangle (0, 0, 60, 26, 4.0f);
            g.setColour (ed.T().inset);
            g.setFont (ed.lnf.F (12.0f));
            g.drawText ("S" + String (pressSlice + 1), 0, 0, 60, 26, Justification::centred);
        }
        ed.startDragging ("slice:" + String (pressSlice), this, ScaledImage (img));
    }
}

void WaveView::mouseUp (const MouseEvent&)
{
    const int m = dragMarker;
    dragMarker = -1;
    draggingSlice = false;
    if (previewing) { ed.proc.stopPreview(); previewing = false; }
    if (draggingOverview) { draggingOverview = false; repaint(); return; }
    if (m >= 0 && data)
    {
        const int to = mk[(size_t) m].pos;
        if (dragOut) ed.proc.deleteMarker (dragOrigPos);
        else if (to != dragOrigPos) ed.proc.moveMarker (dragOrigPos, to, ! freeDrag);
        dragOut = false;
        ed.refreshAll();
    }
}

void WaveView::mouseDoubleClick (const MouseEvent& e)
{
    if (! data || data->length() == 0) return;
    dragMarker = -1;
    if (zoomed() && overviewBar().contains (e.position)) { zoomAll(); return; }
    const int hit = markerAt (e.position);
    if (hit >= 0) ed.proc.deleteMarker (mk[(size_t) hit].pos);
    else ed.proc.addMarker (xToSample (e.position.x), ! e.mods.isAltDown());
    ed.refreshAll();
}

void WaveView::showMarkerMenu (int index)
{
    const auto m = mk[(size_t) index];
    const bool tr = ed.proc.isTransientMode();
    PopupMenu menu;
    menu.setLookAndFeel (&ed.lnf);
    menu.addSectionHeader (m.active ? "MARKER " + String (sliceAt (m.pos) + 1) : String ("MARKER (INACTIVE, OVER 16)"));
    if (tr && m.pos > 0) menu.addItem (1, m.locked ? "Unlock" : "Lock", true, m.locked);
    menu.addItem (2, "Delete marker");
    menu.addSeparator();
    menu.addItem (4, "Zoom to slice", m.active);
    menu.showMenuAsync (PopupMenu::Options().withMousePosition(),
                        [safe = Component::SafePointer<WaveView> (this), m] (int r)
    {
        if (safe == nullptr || r <= 0) return;
        auto& p = safe->ed.proc;
        if (r == 1) p.setMarkerLocked (m.pos, ! m.locked);
        else if (r == 2) p.deleteMarker (m.pos);
        else if (r == 3) { const int s = safe->sliceAt (m.pos); safe->ed.selectSlice (s); p.previewSlice (s); }
        else if (r == 4 && safe->data)
        {
            const int s = safe->sliceAt (m.pos);
            const auto& sl = safe->data->slices;
            const double a = sl[(size_t) s], b = s + 1 < (int) sl.size() ? sl[(size_t) s + 1] : safe->data->length();
            const double pad = (b - a) * 0.15;
            safe->viewStart = a - pad; safe->viewLen = (b - a) + 2.0 * pad;
            safe->clampView();
        }
        safe->ed.refreshAll();
    });
}

void WaveView::showViewMenu (float x)
{
    const bool tr = ed.proc.isTransientMode();
    const bool anyLocked = data && ! data->locked.empty();
    const bool anyEdit = data && (anyLocked || ! data->removed.empty() || ! data->moved.empty());
    PopupMenu menu;
    menu.setLookAndFeel (&ed.lnf);
    menu.addSectionHeader ("DISPLAY");
    menu.addItem (1, "Zoom in here");
    menu.addItem (2, "Show whole loop", zoomed());
    if (tr)
    {
        menu.addSeparator();
        menu.addSectionHeader ("MARKERS");
        menu.addItem (5, "Lock all markers", data != nullptr);
        menu.addItem (3, "Unlock all markers", anyLocked);
        menu.addItem (4, "Reset markers (back to automatic)", anyEdit);
    }
    menu.showMenuAsync (PopupMenu::Options().withMousePosition(),
                        [safe = Component::SafePointer<WaveView> (this), x] (int r)
    {
        if (safe == nullptr || r <= 0) return;
        if (r == 1) safe->zoomAround (x, 0.25);
        else if (r == 2) safe->zoomAll();
        else if (r == 3) safe->ed.proc.unlockAllMarkers();
        else if (r == 4) safe->ed.proc.resetMarkers();
        else if (r == 5) safe->ed.proc.lockAllMarkers();
        safe->ed.refreshAll();
    });
}

//==============================================================================
PadView::PadView (ChopperEditor& e, int i) : ed (e), index (i) {}

void PadView::paint (Graphics& g)
{
    const auto& T = ed.T();
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    const bool sel = ed.proc.uiSelectedPad == index;
    const float rad = jmin (4.0f, T.radius);
    g.setColour (T.inset);
    g.fillRoundedRectangle (r, rad);
    if (glow > 0.01f)
    {
        g.setGradientFill (ColourGradient (T.acc.withAlpha (0.55f * glow), r.getCentreX(), r.getCentreY(),
                                           T.acc.withAlpha (0.08f * glow), r.getX(), r.getY(), true));
        g.fillRoundedRectangle (r, rad);
        g.setColour (T.acc.withAlpha (0.35f * glow * T.glowScale + 0.15f * glow));
        g.drawRoundedRectangle (r.expanded (0.5f), rad + 1.0f, 3.0f);
    }
    g.setColour (hover ? T.text : (sel ? T.acc : T.cardBorder.brighter (0.2f)));
    g.drawRoundedRectangle (r, rad, sel || hover ? 1.5f : 1.0f);

    g.setColour (T.textDim);
    g.setFont (ed.lnf.F (9.5f));
    auto top = getLocalBounds().reduced (9, 6).removeFromTop (12);
    g.drawText (String (index + 1), top, Justification::centredLeft, false);
    g.drawText (MidiMessage::getMidiNoteName (firstNote + index, true, true, 3), top, Justification::centredRight, false);

    int slice = -1;
    if (auto d = ed.proc.getData()) slice = d->padSlice[(size_t) index];
    g.setColour (slice >= 0 ? T.acc : T.textDim.withAlpha (0.5f));
    g.setFont (ed.lnf.F (18.0f));
    g.drawText (slice >= 0 ? "S" + String (slice + 1) : String ("-"), getLocalBounds().withTrimmedTop (10), Justification::centred, false);
}

void PadView::mouseDown (const MouseEvent& e)
{
    ed.selectPad (index);
    const float vel = jlimit (0.3f, 1.0f, 1.0f - 0.7f * (e.position.y / (float) jmax (1, getHeight())) + 0.3f);
    ed.proc.triggerPad (index, vel);
}

bool PadView::isInterestedInDragSource (const SourceDetails& d) { return d.description.toString().startsWith ("slice:"); }

void PadView::itemDropped (const SourceDetails& d)
{
    hover = false;
    const int slice = d.description.toString().fromFirstOccurrenceOf ("slice:", false, false).getIntValue();
    ed.proc.assignSliceToPad (slice, index);
    ed.selectPad (index);
}

//==============================================================================
ChannelStrip::ChannelStrip (ChopperEditor& e) : ed (e)
{
    color = std::make_unique<ParamKnob> (e, "", false, true);
    dly   = std::make_unique<ParamKnob> (e, "", false, true);
    rm    = std::make_unique<ParamKnob> (e, "", false, true);
    gain  = std::make_unique<ParamKnob> (e, "", false, true);
    pitch = std::make_unique<ParamKnob> (e, "", false, true);
    vol   = std::make_unique<ParamKnob> (e, "", false, false, true);
    grp.addItemList ({ "GRP OFF", "GRP 1", "GRP 2", "GRP 3", "GRP 4" }, 1);
}

void ChannelStrip::bind (int c)
{
    chan = c;
    color->bind (ed.P (ch (c, "color")));
    dly->bind (ed.P (ch (c, "dly")));
    rm->bind (ed.P (ch (c, "rm")));
    gain->bind (ed.P (ch (c, "gain")));
    pitch->bind (ed.P (ch (c, "pitch")));
    vol->bind (ed.P (ch (c, "vol")));
    grpAtt.reset();
    grpAtt = std::make_unique<ComboBoxParameterAttachment> (*ed.P (ch (c, "grp")), grp);
}

//==============================================================================
ChopperEditor::ChopperEditor (ChopperProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      dragSlice ("DRAG SLICE", [this] { return proc.exportSlice (selectedSlice()); }),
      dragMidi ("DRAG MIDI", [this] { return proc.exportMidi(); }),
      dragAudio ("DRAG AUDIO", [this] { return proc.exportRender(); }),
      dragTake ("DRAG TAKE", [this] { return proc.exportTake(); })
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);

    // Kopfzeile
    menuBtn.onClick = [this] { showSettings(); };
    content.addAndMakeVisible (menuBtn);

    // Display und Slicing
    content.addAndMakeVisible (wave);
    modeSeg = std::make_unique<Segmented> (P ("mode"), StringArray { "TRANSIENT", "GRID" });
    barsSeg = std::make_unique<Segmented> (P ("bars"), StringArray { "1", "2", "4", "8" });
    slicesSeg = std::make_unique<Segmented> (P ("slices"), StringArray { "4", "8", "16" });
    sensKnob = std::make_unique<ParamKnob> (*this, "SENSITIVITY", false, true);
    snapLed = std::make_unique<LedButton> (*this, P ("snap"), "SNAP");
    for (Component* c : std::initializer_list<Component*> { modeSeg.get(), barsSeg.get(), slicesSeg.get(), sensKnob.get(), snapLed.get() })
        content.addAndMakeVisible (c);

    // Pads
    for (int i = 0; i < numPads; ++i)
        content.addAndMakeVisible (pads.add (new PadView (*this, i)));
    dragSlice.setTooltip ("Drag the selected slice as WAV into your DAW");
    dragMidi.setTooltip ("Drag a MIDI clip that plays the loop with the pads");
    dragAudio.setTooltip ("Drag the loop rendered through mixer and effects as WAV");
    dragTake.setTooltip ("Drag the last bars you played (fader moves and sends included) as WAV");
    for (auto* b : { &dragSlice, &dragMidi, &dragAudio, &dragTake })
        content.addAndMakeVisible (b);
    velKnob = std::make_unique<ParamKnob> (*this, "VEL", true, true);
    velKnob->side = true;
    velKnob->bind (P ("vel"));
    content.addAndMakeVisible (*velKnob);
    gateLed = std::make_unique<LedButton> (*this, P ("gate"), "GATE");
    content.addAndMakeVisible (*gateLed);
    bounceLed = std::make_unique<LedButton> (*this, P ("bounce"), "BOUNCE");
    content.addAndMakeVisible (*bounceLed);

    // Mixer
    resetBtn.onClick = [this] { doReset(); };
    bankA.onClick = [this] { setBank (0); };
    bankB.onClick = [this] { setBank (1); };
    content.addAndMakeVisible (resetBtn);
    content.addAndMakeVisible (bankA);
    content.addAndMakeVisible (bankB);
    snapBtn.onClick = [this] { showSnapMenu(); };
    snapBtn.setTooltip ("Grooves and your own mixer snapshots. Also on MIDI notes from C3");
    content.addAndMakeVisible (snapBtn);
    depthKnob = std::make_unique<ParamKnob> (*this, "DEPTH", true, true);
    depthKnob->side = true;
    depthKnob->bind (P ("gr_depth"));
    content.addAndMakeVisible (*depthKnob);
    linkLed = std::make_unique<LedButton> (*this, P ("link"), "LINK");
    content.addAndMakeVisible (*linkLed);
    for (int i = 0; i < 8; ++i)
    {
        auto* s = strips.add (new ChannelStrip (*this));
        for (auto* k : { s->color.get(), s->dly.get(), s->rm.get(), s->gain.get(), s->pitch.get(), s->vol.get() })
            content.addAndMakeVisible (k);
        content.addAndMakeVisible (s->grp);
        content.addAndMakeVisible (s->sel);
        s->sel.onClick = [this, s] { selectPad (s->chan); };
    }

    // Effekte
    trOn = std::make_unique<LedButton> (*this, P ("tr_on"), "ON");
    clOn = std::make_unique<LedButton> (*this, P ("cl_on"), "ON");
    clMode = std::make_unique<Segmented> (P ("cl_hard"), StringArray { "SOFT", "HARD" });
    auto knob = [this] (std::unique_ptr<ParamKnob>& k, const char* id, const char* label, bool ring)
    {
        k = std::make_unique<ParamKnob> (*this, label, true, ring);
        k->bind (P (id));
        content.addAndMakeVisible (*k);
    };
    knob (trAtt, "tr_att", "ATTACK", true);   knob (trSus, "tr_sus", "SUSTAIN", true);
    knob (dlTime, "dl_time", "TIME", false);  knob (dlFb, "dl_fb", "FEEDBK", false);
    knob (dlTone, "dl_tone", "TONE", true);   knob (dlRet, "dl_ret", "RETURN", false);
    knob (rmSize, "rm_size", "SIZE", false);  knob (rmDecay, "rm_decay", "DECAY", false);
    knob (rmTone, "rm_tone", "TONE", true);   knob (rmRet, "rm_ret", "RETURN", false);
    knob (clDrive, "cl_drive", "DRIVE", false);
    knob (clMix, "cl_mix", "MIX", false);
    knob (outGain, "out", "GAIN", false);
    sensKnob->bind (P ("sens"));
    for (Component* c : std::initializer_list<Component*> { trOn.get(), clOn.get(), clMode.get(), &dlPreset, &rmPreset })
        content.addAndMakeVisible (c);
    dlPreset.onClick = [this] { showPresetMenu (true); };
    rmPreset.onClick = [this] { showPresetMenu (false); };
    dlPreset.setButtonText (delayPresets()[(size_t) jlimit (0, 4, proc.uiDelayPreset)].name);
    rmPreset.setButtonText (roomPresets()[(size_t) jlimit (0, 4, proc.uiRoomPreset)].name);

    applyTheme (roundToInt (proc.apvts.getRawParameterValue ("theme")->load()));
    setBank (proc.uiBank);
    layout();

    setResizable (true, true);
    getConstrainer()->setFixedAspectRatio ((double) W / (double) H);
    setResizeLimits (W / 2, H / 2, W * 3 / 2, H * 3 / 2);
    setSize (roundToInt (W * 0.8f), roundToInt (H * 0.8f));
    refreshAll();
    updateSnapButton();
    startTimerHz (30);
}

ChopperEditor::~ChopperEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void ChopperEditor::resized()
{
    const float s = (float) getWidth() / (float) W;
    content.setBounds (0, 0, W, H);
    content.setTransform (AffineTransform::scale (s));
}

void ChopperEditor::layout()
{
    menuBtn.setBounds (headerR.getRight() - 16 - 30, headerR.getY() + 9, 30, 26);

    wave.setBounds (waveR);
    const int y = sliceR.getY() + 36;
    modeSeg->setBounds (28, y, 150, 26);
    sensKnob->setBounds (188, sliceR.getY() + 16, 56, 58);
    barsSeg->setBounds (254, y, 121, 26);
    slicesSeg->setBounds (387, y, 90, 26);
    snapLed->setBounds (489, y, 56, 26);

    const int gx = padsR.getX() + 12, gy = padsR.getY() + 18, gw = padsR.getWidth() - 24;
    const int gh = padsR.getHeight() - 18 - 12 - 36 - 10;
    const int pw = (gw - 24) / 4, ph = (gh - 24) / 4;
    for (int i = 0; i < numPads; ++i)
    {
        // Pad 1 unten links wie bei der MPC
        const int col = i % 4, row = 3 - i / 4;
        pads[i]->setBounds (gx + col * (pw + 8), gy + row * (ph + 8), pw, ph);
    }
    const int by = padsR.getBottom() - 12 - 36;
    velKnob->setBounds (gx, by, 84, 36);
    gateLed->setBounds (gx + 88, by, 66, 18);
    bounceLed->setBounds (gx + 88, by + 18, 66, 18);
    const int bx = gx + 156, bw = (gx + gw - bx - 18) / 4;
    int bi = 0;
    for (auto* b : { &dragSlice, &dragMidi, &dragAudio, &dragTake })
        b->setBounds (bx + bi++ * (bw + 6), by + 4, bw, 28);

    resetBtn.setBounds (mixerR.getX() + 14, mixerR.getY() + 18, 110, 24);
    bankB.setBounds (mixerR.getRight() - 14 - 80, mixerR.getY() + 18, 80, 24);
    bankA.setBounds (bankB.getX() - 3 - 80, mixerR.getY() + 18, 80, 24);
    snapBtn.setBounds (resetBtn.getRight() + 10, mixerR.getY() + 18, 150, 24);
    depthKnob->setBounds (snapBtn.getRight() + 10, mixerR.getY() + 12, 84, 36);
    linkLed->setBounds (bankA.getX() - 12 - 66, mixerR.getY() + 18, 66, 24);
    for (int i = 0; i < 8; ++i)
    {
        auto* s = strips[i];
        const int x = stripX0 + i * stripStep;
        int row = 0;
        for (auto* k : { s->color.get(), s->dly.get(), s->rm.get(), s->gain.get(), s->pitch.get() })
            k->setBounds (x + (stripW - 42) / 2, rowY0 + row++ * rowH + 4, 42, 42);
        s->grp.setBounds (x + 2, rowY0 + 5 * rowH + 6, stripW - 4, 20);
        s->sel.setBounds (x + (stripW - 54) / 2, rowY0 + 5 * rowH + 32, 54, 24);
        const int fy = rowY0 + 5 * rowH + 64;
        s->vol->setBounds (x + (stripW - 44) / 2, fy, 44, mixerR.getBottom() - 12 - 20 - fy);
    }

    auto fxRow = [] (int card, int slot) { auto c = fxCard (card); return Rectangle<int> (c.getX() + 14 + slot * 64, c.getY() + 46, 56, 70); };
    {
        auto c = fxCard (0);
        trOn->setBounds (c.getX() + 14, c.getY() + 16, 60, 20);
        trAtt->setBounds (fxRow (0, 0)); trSus->setBounds (fxRow (0, 1));
    }
    {
        auto c = fxCard (1);
        dlPreset.setBounds (c.getX() + 14, c.getY() + 16, 110, 20);
        dlTime->setBounds (fxRow (1, 0)); dlFb->setBounds (fxRow (1, 1)); dlTone->setBounds (fxRow (1, 2)); dlRet->setBounds (fxRow (1, 3));
    }
    {
        auto c = fxCard (2);
        rmPreset.setBounds (c.getX() + 14, c.getY() + 16, 110, 20);
        rmSize->setBounds (fxRow (2, 0)); rmDecay->setBounds (fxRow (2, 1)); rmTone->setBounds (fxRow (2, 2)); rmRet->setBounds (fxRow (2, 3));
    }
    {
        auto c = fxCard (3);
        clMode->setBounds (c.getX() + 14, c.getY() + 16, 110, 20);
        clOn->setBounds (c.getX() + 136, c.getY() + 16, 60, 20);
        clDrive->setBounds (fxRow (3, 0));
        clMix->setBounds (fxRow (3, 1));
    }
    outGain->setBounds (fxRow (4, 0));
}

//==============================================================================
void ChopperEditor::applyTheme (int idx)
{
    if (idx == themeIdx) return;
    themeIdx = idx;
    lnf.setTheme (&ChopperColours::themeFor (idx));
    sendLookAndFeelChange();
    content.repaint();
}

void ChopperEditor::setParam (const String& id, float value)
{
    if (auto* p = P (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (value));
        p->endChangeGesture();
    }
}

void ChopperEditor::showSettings()
{
    PopupMenu m;
    m.setLookAndFeel (&lnf);
    m.addSectionHeader ("SETTINGS");
    m.addSeparator();
    m.addSectionHeader ("THEME");
    const auto names = ChopperColours::themeNames();
    for (int i = 0; i < names.size(); ++i)
        m.addItem (i + 1, names[i], true, i == themeIdx);
    m.addItem (60, "Init (empty sample slot, all settings back)");
    m.addSeparator();
    m.addSectionHeader ("DRAG AUDIO");
    m.addItem (50, "Fold delay and room tails into the loop", true, proc.uiFoldTail);
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (menuBtn).withMinimumWidth (190),
                     [safe = Component::SafePointer<ChopperEditor> (this)] (int r)
    {
        if (safe == nullptr || r <= 0) return;
        if (r == 50) safe->proc.uiFoldTail = ! safe->proc.uiFoldTail;
        else if (r == 60) { safe->proc.initAll(); safe->selSlice = 0; safe->undoMode = false; safe->refreshAll(); safe->repaint(); }
        else safe->setParam ("theme", (float) (r - 1));
    });
}

void ChopperEditor::applyDelayPreset (int i)
{
    const auto& p = delayPresets()[(size_t) i];
    setParam ("dl_time", (float) p.time); setParam ("dl_fb", p.fb); setParam ("dl_tone", p.tone);
    setParam ("dl_ret", p.ret); setParam ("dl_pp", p.pp ? 1.0f : 0.0f);
    proc.uiDelayPreset = i;
    dlPreset.setButtonText (p.name);
}

void ChopperEditor::applyRoomPreset (int i)
{
    const auto& p = roomPresets()[(size_t) i];
    setParam ("rm_size", p.size); setParam ("rm_decay", p.decay); setParam ("rm_tone", p.tone); setParam ("rm_ret", p.ret);
    proc.uiRoomPreset = i;
    rmPreset.setButtonText (p.name);
}

void ChopperEditor::showPresetMenu (bool delay)
{
    PopupMenu m;
    m.setLookAndFeel (&lnf);
    m.addSectionHeader ("PRESET");
    for (int i = 0; i < 5; ++i)
        m.addItem (i + 1, delay ? delayPresets()[(size_t) i].name : roomPresets()[(size_t) i].name, true,
                   i == (delay ? proc.uiDelayPreset : proc.uiRoomPreset));
    if (delay)
    {
        m.addSeparator();
        m.addItem (100, "Ping-Pong", true, proc.apvts.getRawParameterValue ("dl_pp")->load() > 0.5f);
    }
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (delay ? (Component*) &dlPreset : (Component*) &rmPreset).withMinimumWidth (150),
                     [safe = Component::SafePointer<ChopperEditor> (this), delay] (int r)
    {
        if (safe == nullptr || r <= 0) return;
        if (r == 100) safe->setParam ("dl_pp", safe->proc.apvts.getRawParameterValue ("dl_pp")->load() > 0.5f ? 0.0f : 1.0f);
        else if (delay) safe->applyDelayPreset (r - 1);
        else safe->applyRoomPreset (r - 1);
    });
}

void ChopperEditor::setBank (int b)
{
    proc.uiBank = jlimit (0, 1, b);
    for (int i = 0; i < 8; ++i) strips[i]->bind (proc.uiBank * 8 + i);
    bankA.getProperties().set ("on", proc.uiBank == 0);
    bankB.getProperties().set ("on", proc.uiBank == 1);
    bankA.repaint(); bankB.repaint();
    content.repaint (mixerR);
}

static const char* const chanParams[] = { "color", "dly", "rm", "gain", "vol", "grp", "pitch" };

bool ChopperEditor::mixerAtDefaults()
{
    for (int c = 0; c < numPads; ++c)
        for (auto* w : chanParams)
            if (auto* p = P (ch (c, w)))
                if (std::abs (p->getValue() - p->getDefaultValue()) > 1.0e-4f) return false;
    return true;
}

void ChopperEditor::doReset()
{
    if (! undoMode)
    {
        resetSnapshot.clear();
        for (int c = 0; c < numPads; ++c)
            for (auto* w : chanParams)
            {
                auto* p = P (ch (c, w));
                resetSnapshot.push_back (p->getValue());
                p->beginChangeGesture(); p->setValueNotifyingHost (p->getDefaultValue()); p->endChangeGesture();
            }
        undoMode = true;
    }
    else
    {
        size_t k = 0;
        for (int c = 0; c < numPads; ++c)
            for (auto* w : chanParams)
            {
                auto* p = P (ch (c, w));
                if (k < resetSnapshot.size())
                {
                    p->beginChangeGesture(); p->setValueNotifyingHost (resetSnapshot[k]); p->endChangeGesture();
                }
                ++k;
            }
        undoMode = false;
    }
    resetBtn.setButtonText (undoMode ? "UNDO RESET" : "RESET");
    resetBtn.getProperties().set ("warn", undoMode);
    resetBtn.repaint();
}

//==============================================================================
void ChopperEditor::updateSnapButton()
{
    String t = "SNAPSHOTS";
    auto l = proc.getSnapshots();
    const int cs = proc.currentSnap.load();
    if (l != nullptr && isPositiveAndBelow (cs, (int) l->size()))
        t = (*l)[(size_t) cs].name + (proc.snapEdited.load() ? " *" : "");
    if (t != snapText) { snapText = t; snapBtn.setButtonText (t); snapBtn.repaint(); }
}

void ChopperEditor::showSnapMenu()
{
    auto l = proc.getSnapshots();
    if (l == nullptr) return;
    PopupMenu m, del;
    m.setLookAndFeel (&lnf);
    const int cs = proc.currentSnap.load();
    auto item = [&] (int i)
    {
        PopupMenu::Item it ((*l)[(size_t) i].name);
        it.itemID = i + 1;
        it.isTicked = i == cs;
        it.shortcutKeyDescription = MidiMessage::getMidiNoteName (ChopperProcessor::snapFirstNote + i, true, true, 3);
        m.addItem (it);
    };
    m.addSectionHeader ("GROOVES");
    int i = 0;
    for (; i < (int) l->size() && (*l)[(size_t) i].groove; ++i) item (i);
    m.addSectionHeader ("MY SNAPSHOTS");
    if (i == (int) l->size()) m.addItem (-1, "(none yet)", false);
    for (; i < (int) l->size(); ++i)
    {
        item (i);
        del.addItem (2000 + i, (*l)[(size_t) i].name);
    }
    m.addSeparator();
    m.addItem (1000, "Save snapshot...");
    m.addItem (1001, "Undo last snapshot", proc.canUndoSnapshot());
    m.addSubMenu ("Delete snapshot", del, del.getNumItems() > 0);
    m.addItem (1002, "Show snapshot folder");
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (snapBtn).withMinimumWidth (200),
                     [safe = Component::SafePointer<ChopperEditor> (this), l] (int r)
    {
        if (safe == nullptr || r == 0) return;
        auto& p = safe->proc;
        if (r == 1000) safe->askSnapshotName();
        else if (r == 1001) p.undoSnapshot();
        else if (r == 1002) ChopperProcessor::snapshotDir().revealToUser();
        else if (r >= 2000 && r - 2000 < (int) l->size()) p.deleteSnapshot ((*l)[(size_t) (r - 2000)].name);
        else if (r >= 1 && r <= (int) l->size()) p.recallSnapshot (r - 1);
        safe->updateSnapButton();
    });
}

void ChopperEditor::askSnapshotName()
{
    auto* w = new AlertWindow ("Save snapshot", "Faders, gain, color, sends, mute groups, delay and room.", MessageBoxIconType::NoIcon, this);
    w->setLookAndFeel (&lnf);
    auto l = proc.getSnapshots();
    int user = 0;
    if (l != nullptr) for (auto& s : *l) if (! s.groove) ++user;
    w->addTextEditor ("name", "My groove " + String (user + 1), "Name");
    w->addButton ("Save", 1, KeyPress (KeyPress::returnKey));
    w->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
    w->enterModalState (true, ModalCallbackFunction::create ([safe = Component::SafePointer<ChopperEditor> (this), w] (int r)
    {
        if (safe != nullptr && r == 1)
        {
            safe->proc.saveSnapshot (w->getTextEditorContents ("name"));
            safe->updateSnapButton();
        }
    }), true);
}

void ChopperEditor::readout (const String& name, const String& value)
{
    readName = name; readValue = value; readTimer = 45;
    content.repaint (displayR);
}

void ChopperEditor::selectPad (int pad)
{
    proc.uiSelectedPad = pad;
    if (auto d = proc.getData())
        if (d->padSlice[(size_t) pad] >= 0) selSlice = d->padSlice[(size_t) pad];
    for (auto* p : pads) p->repaint();
    wave.repaint();
    content.repaint (mixerR);
}

void ChopperEditor::selectSlice (int s)
{
    selSlice = s;
    if (auto d = proc.getData())
        for (int i = 0; i < numPads; ++i)
            if (d->padSlice[(size_t) i] == s) { proc.uiSelectedPad = i; break; }
    for (auto* p : pads) p->repaint();
    wave.repaint();
    content.repaint (mixerR);
}

int ChopperEditor::selectedSlice() const
{
    auto d = proc.getData();
    if (d == nullptr || d->slices.empty()) return 0;
    return jlimit (0, (int) d->slices.size() - 1, selSlice);
}

void ChopperEditor::openFileChooser()
{
    chooser = std::make_unique<FileChooser> ("Load a loop", File(), "*.wav;*.aif;*.aiff;*.flac;*.mp3");
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                          [safe = Component::SafePointer<ChopperEditor> (this)] (const FileChooser& fc)
    {
        if (safe == nullptr) return;
        auto f = fc.getResult();
        if (f.existsAsFile() && safe->proc.loadFile (f, true)) { safe->selSlice = 0; safe->refreshAll(); }
    });
}

Rectangle<int> ChopperEditor::ejectRect() const { return { displayR.getRight() - 12 - 32, displayR.getY() + 16, 26, 26 }; }

void ChopperEditor::Content::mouseMove (const MouseEvent& e)
{
    const bool o = ed.proc.getData() != nullptr && ed.ejectRect().contains (e.getPosition());
    if (o != ed.isMouseOverEject) { ed.isMouseOverEject = o; repaint (ed.ejectRect()); }
    setMouseCursor (o ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor);
}

void ChopperEditor::Content::mouseExit (const MouseEvent&)
{
    if (ed.isMouseOverEject) { ed.isMouseOverEject = false; repaint (ed.ejectRect()); }
}

void ChopperEditor::Content::mouseDown (const MouseEvent& e)
{
    // X im Display: Sample entfernen
    if (ed.proc.getData() != nullptr && ed.ejectRect().contains (e.getPosition()))
    {
        ed.proc.unloadSample();
        ed.selSlice = 0;
        ed.refreshAll();
        return;
    }
    // Klick auf Dateiname im Display: neuen Loop laden
    if (Rectangle<int> (displayR.getX() + 12, displayR.getY() + 16, 300, 26).contains (e.getPosition()))
        ed.openFileChooser();
}

bool ChopperEditor::isInterestedInFileDrag (const StringArray& files)
{
    for (auto& f : files)
        if (File (f).hasFileExtension ("wav;aif;aiff;flac;mp3;ogg")) return true;
    return false;
}

void ChopperEditor::filesDropped (const StringArray& files, int, int)
{
    for (auto& f : files)
        if (proc.loadFile (File (f), true)) { selSlice = 0; refreshAll(); return; }
}

void ChopperEditor::refreshAll()
{
    lastVersion = proc.dataVersion.load();
    wave.refresh();
    for (auto* p : pads) p->repaint();
    content.repaint();
}

void ChopperEditor::timerCallback()
{
    const int th = roundToInt (proc.apvts.getRawParameterValue ("theme")->load());
    if (th != themeIdx) applyTheme (th);
    if (proc.dataVersion.load() != lastVersion) refreshAll();

    for (int i = 0; i < numPads; ++i)
    {
        auto* p = pads[i];
        const int h = proc.padHits[(size_t) i].load();
        if (h != p->lastHits) { p->lastHits = h; p->glow = 1.0f; p->repaint(); }
        else if (p->glow > 0.0f) { p->glow = p->glow < 0.02f ? 0.0f : p->glow * 0.84f; p->repaint(); }
    }
    updateSnapButton();
    // Fader der Pads, die gerade spielen, leuchten mit
    for (int i = 0; i < 8; ++i)
    {
        auto& sl = strips[i]->vol->slider;
        const float gl = pads[proc.uiBank * 8 + i]->glow;
        const float old = (float) sl.getProperties().getWithDefault ("glow", 0.0f);
        if (std::abs (gl - old) > 0.005f) { sl.getProperties().set ("glow", gl); sl.repaint(); }
    }
    if (undoMode && ! mixerAtDefaults())
    {
        undoMode = false;
        resetBtn.setButtonText ("RESET");
        resetBtn.getProperties().set ("warn", false);
        resetBtn.repaint();
    }
    if (readTimer > 0 && --readTimer == 0) content.repaint (displayR);
    if (dragTake.isEnabled() != proc.hasTake()) dragTake.setEnabled (proc.hasTake());

    const float l = proc.outPeakL.load(), r = proc.outPeakR.load();
    if (std::abs (l - meterL) > 0.001f || std::abs (r - meterR) > 0.001f)
    {
        meterL = l; meterR = r;
        content.repaint (fxCard (4));
    }
    static int slow = 0;
    if (++slow % 15 == 0) content.repaint (headerR);
}

//==============================================================================
static void drawCard (Graphics& g, Rectangle<int> ri, const String& title, const ChopperColours::Theme& T, const ChopperLook& l, bool blue = false)
{
    auto r = ri.toFloat();
    const float rad = jmin (6.0f, T.radius);
    g.setColour (T.card);
    g.fillRoundedRectangle (r, rad);
    if (blue)
    {
        g.setColour (T.blue.withAlpha (0.18f * T.glowScale));
        g.drawRoundedRectangle (r.expanded (2.0f), rad + 2.0f, 4.0f);
    }
    g.setColour (blue ? T.blue : T.cardBorder);
    g.drawRoundedRectangle (r, rad, blue ? 1.6f : 1.0f);
    // Titel auf der oberen Kante, davor ein leuchtender Punkt
    g.setFont (l.F (10.5f));
    const float tw = GlyphArrangement::getStringWidth (g.getCurrentFont(), title);
    g.setColour (T.card);
    g.fillRect (r.getX() + 12.0f, r.getY() - 2.0f, tw + 26.0f, 4.0f);
    drawLed (g, Rectangle<float> (7.0f, 7.0f).withCentre ({ r.getX() + 21.5f, r.getY() }), true, blue ? T.blue : T.acc, T);
    g.setColour (T.text);
    g.drawText (title, Rectangle<float> (r.getX() + 29.0f, r.getY() - 7.0f, tw + 6.0f, 14.0f), Justification::centredLeft, false);
}

void ChopperEditor::paintContent (Graphics& g)
{
    const auto& T = this->T();
    const auto full = Rectangle<float> (0, 0, (float) W, (float) H);
    g.setGradientFill (ColourGradient (T.bgTop, 0, 0, T.bgBottom, 0, (float) H, false));
    g.fillRect (full);
    g.setColour (T.frame);
    g.drawRect (full, 2.0f);

    // Kopfzeile
    {
        auto r = headerR.toFloat();
        g.setColour (T.inset);
        g.fillRoundedRectangle (r, jmin (6.0f, T.radius));
        g.setColour (T.cardBorder);
        g.drawRoundedRectangle (r, jmin (6.0f, T.radius), 1.0f);
        Font big = lnf.F (21.0f).withExtraKerningFactor (T.titleKerning);
        g.setColour (T.text);
        g.setFont (big);
        const float tw = GlyphArrangement::getStringWidth (big, "CHOPPER");
        g.drawText ("CHOPPER", Rectangle<float> (r.getX() + 16, r.getY(), tw + 10, r.getHeight()), Justification::centredLeft, false);
        g.setColour (T.textDim);
        g.setFont (lnf.F (9.0f).withExtraKerningFactor (0.1f));
        g.drawText (String ("by Dani Koenig  v") + JucePlugin_VersionString,
                    Rectangle<float> (r.getX() + 30 + tw, r.getY() + 19, 200, 14), Justification::centredLeft, false);

        String bpm = "HOST " + String (proc.getHostBpm(), 1) + " BPM";
        if (proc.getData() != nullptr)
        {
            const int bars = 1 << roundToInt (proc.apvts.getRawParameterValue ("bars")->load());
            bpm += "     LOOP " + String (proc.getLoopBpm(), 1) + " BPM  ·  " + String (bars) + (bars == 1 ? " BAR" : " BARS");
        }
        g.setColour (T.text);
        g.setFont (lnf.F (11.0f));
        g.drawText (bpm, Rectangle<float> (r.getRight() - 600, r.getY(), 538, r.getHeight()), Justification::centredRight, false);
    }

    // Display
    drawCard (g, displayR, "DISPLAY", T, lnf, true);
    {
        auto in = displayR.reduced (12).withTrimmedTop (4).toFloat();
        g.setGradientFill (ColourGradient (T.inset, 0, in.getY(), T.bgBottom, 0, in.getBottom(), false));
        g.fillRoundedRectangle (in, 3.0f);
        g.setColour (T.cardBorder);
        g.drawRoundedRectangle (in, 3.0f, 1.0f);
        g.drawHorizontalLine ((int) in.getY() + 26, in.getX(), in.getRight());
        auto d = proc.getData();
        g.setFont (lnf.F (12.0f));
        g.setColour (T.text);
        const auto row = Rectangle<float> (in.getX() + 10, in.getY(), in.getWidth() - 20, 26);
        g.drawText (d ? d->name.toUpperCase() : String ("NO LOOP LOADED"), row, Justification::centredLeft, true);
        String info;
        if (readTimer > 0) { info = readName.toUpperCase() + "  " + readValue; g.setColour (T.acc); }
        else
        {
            g.setColour (T.textDim);
            const bool tr = proc.apvts.getRawParameterValue ("mode")->load() < 0.5f;
            info = (d ? String ((int) d->slices.size()) : String ("0")) + " SLICES  ·  ";
            int nl = 0;
            if (d != nullptr) for (const auto* v : { &d->slices, &d->inactive }) for (int q : *v) if (d->isLocked (q)) ++nl;
            if (tr && nl > 0) info << nl << " LOCKED  ·  ";
            info << (tr ? "TRANSIENT" : "GRID");
        }
        if (d != nullptr)
        {
            // Auswerfen
            auto xr = ejectRect().toFloat();
            const bool over = isMouseOverEject;
            g.setColour (over ? T.acc : T.textDim);
            const float k = 4.0f;
            g.drawLine (xr.getCentreX() - k, xr.getCentreY() - k, xr.getCentreX() + k, xr.getCentreY() + k, 1.6f);
            g.drawLine (xr.getCentreX() + k, xr.getCentreY() - k, xr.getCentreX() - k, xr.getCentreY() + k, 1.6f);
            g.drawText (info, row.withTrimmedRight (24.0f), Justification::centredRight, true);
        }
        else
            g.drawText (info, row, Justification::centredRight, true);
    }

    // Slice
    drawCard (g, sliceR, "SLICE", T, lnf);
    g.setColour (T.textDim);
    g.setFont (lnf.F (9.5f));
    for (auto [x, s] : { std::pair<int, const char*> { 28, "MODE" }, { 254, "BARS" }, { 387, "SLICES" } })
        g.drawText (s, x, sliceR.getY() + 18, 120, 12, Justification::centredLeft, false);

    // Pads
    drawCard (g, padsR, "PADS", T, lnf);

    // Mixer
    drawCard (g, mixerR, "MIXER", T, lnf);
    {
        g.setColour (T.textDim);
        g.setFont (lnf.F (9.5f));
        const char* rows[] = { "COLOR", "DELAY", "ROOM", "GAIN", "PITCH" };
        for (int i = 0; i < 5; ++i)
            g.drawText (rows[i], mixerR.getX() + 14, rowY0 + i * rowH, 50, 50, Justification::centredLeft, false);
        g.drawText ("GROUP", mixerR.getX() + 14, rowY0 + 5 * rowH + 6, 50, 20, Justification::centredLeft, false);
        // Trennlinien zwischen den Kanaelen
        for (int i = 1; i < 8; ++i)
        {
            g.setColour (T.cardBorder.withAlpha (0.6f));
            const float x = (float) (stripX0 + i * stripStep) - 3.5f;
            g.drawVerticalLine ((int) x, (float) rowY0, (float) mixerR.getBottom() - 12.0f);
        }
        auto d = proc.getData();
        for (int i = 0; i < 8; ++i)
        {
            const int c = proc.uiBank * 8 + i;
            const bool sel = proc.uiSelectedPad == c;
            const float glow = pads[c]->glow;
            const int x = stripX0 + i * stripStep;
            auto nameR = Rectangle<int> (x, mixerR.getBottom() - 30, stripW, 18);
            g.setColour (sel ? T.acc : T.text.interpolatedWith (T.acc, glow));
            g.setFont (lnf.F (11.0f));
            String nm = String (c + 1);
            if (d && d->padSlice[(size_t) c] >= 0) nm << "  S" << (d->padSlice[(size_t) c] + 1);
            g.drawText (nm, nameR, Justification::centred, false);
            strips[i]->sel.getProperties().set ("on", sel);
        }
    }

    // Effekte
    const char* fxTitles[] = { "TRANSIENT", "DELAY", "ROOM", "CLIPPER", "OUTPUT" };
    for (int i = 0; i < 5; ++i) drawCard (g, fxCard (i), fxTitles[i], T, lnf);

    // Ausgangsmeter
    {
        auto c = fxCard (4);
        auto m = Rectangle<float> ((float) c.getX() + 100.0f, (float) c.getY() + 22.0f, 200.0f, 92.0f);
        auto bar = [&] (float y, float peak)
        {
            auto r = Rectangle<float> (m.getX(), y, m.getWidth(), 10.0f);
            g.setColour (T.inset);
            g.fillRoundedRectangle (r, 2.0f);
            const float db = Decibels::gainToDecibels (peak, -60.0f);
            const float f = jlimit (0.0f, 1.0f, (db + 60.0f) / 63.0f);
            auto v = r.withWidth (r.getWidth() * f);
            g.setGradientFill (ColourGradient (T.blue, r.getX(), 0, db > -1.0f ? Colour (0xffff3b3b) : T.acc, r.getRight(), 0, false));
            g.fillRoundedRectangle (v, 2.0f);
        };
        bar (m.getY() + 16.0f, meterL);
        bar (m.getY() + 32.0f, meterR);
        g.setColour (T.textDim);
        g.setFont (lnf.F (9.0f, false));
        for (auto [db, s] : { std::pair<float, const char*> { -60.0f, "-60" }, { -24.0f, "-24" }, { -12.0f, "-12" }, { -6.0f, "-6" }, { 0.0f, "0" } })
        {
            const float x = m.getX() + m.getWidth() * (db + 60.0f) / 63.0f;
            g.drawText (s, Rectangle<float> (x - 15.0f, m.getY() + 46.0f, 30.0f, 12.0f), Justification::centred, false);
        }
        g.setFont (lnf.F (9.5f));
        g.drawText ("L", Rectangle<float> (m.getX() - 14, m.getY() + 15, 10, 12), Justification::centred, false);
        g.drawText ("R", Rectangle<float> (m.getX() - 14, m.getY() + 31, 10, 12), Justification::centred, false);
    }
}
