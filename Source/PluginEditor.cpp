#include "PluginEditor.h"

using namespace juce;
using namespace ChopperIds;

namespace
{
    // Kartenpositionen im Entwurf (1640 x 990)
    const Rectangle<int> headerR  { 14, 14, 1612, 44 };
    const Rectangle<int> displayR { 14, 72, 1222, 180 };
    const Rectangle<int> waveR    { 36, 114, 1178, 122 };
    const Rectangle<int> sliceR   { 1252, 72, 374, 180 };
    const Rectangle<int> padsR    { 14, 266, 456, 246 };
    const Rectangle<int> panelR   { 484, 266, 752, 246 };
    const Rectangle<int> seqR     { 14, 526, 1222, 450 };
    const Rectangle<int> delayR   { 1252, 266, 374, 200 };
    const Rectangle<int> roomR    { 1252, 480, 374, 200 };
    const Rectangle<int> outR     { 1252, 694, 374, 282 };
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
void ChoicePop::bind (RangedAudioParameter* p, StringArray n, LookAndFeel* lf)
{
    att.reset();
    param = p; names = std::move (n);
    att = std::make_unique<ParameterAttachment> (*param, [this] (float v) { setButtonText (names[roundToInt (v)]); repaint(); });
    att->sendInitialUpdate();
    onClick = [this, lf]
    {
        PopupMenu m;
        m.setLookAndFeel (lf);
        const int cur = roundToInt (param->convertFrom0to1 (param->getValue()));
        for (int i = 0; i < names.size(); ++i) m.addItem (i + 1, names[i], true, i == cur);
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (this), [safe = Component::SafePointer<ChoicePop> (this)] (int r)
        { if (safe != nullptr && r > 0) safe->att->setValueAsCompleteGesture ((float) (r - 1)); });
    };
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
float WaveView::tabWidth (int num, bool withLock) const
{
    const float tw = jmax (18.0f, GlyphArrangement::getStringWidth (ed.lnf.F (10.5f), String (num)) + 10.0f);
    return withLock ? tw + 12.0f : tw;
}

bool WaveView::lockHit (int index, Point<float> p) const
{
    if (! isPositiveAndBelow (index, (int) mk.size()) || ! ed.proc.isTransientMode() || p.y > laneH) return false;
    const auto& m = mk[(size_t) index];
    if (! m.active || m.pos <= 0) return false;
    int num = 0;
    for (int i = 0; i <= index; ++i) if (mk[(size_t) i].active) ++num;
    const float x = sampleToX (m.pos), tw = tabWidth (num, true);
    return p.x >= x + 2.0f + tw - 13.0f && p.x <= x + 2.0f + tw + 1.0f;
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
            if (p.x >= x - 4.0f && p.x <= x + 4.0f + tabWidth (it->second, tr && m.pos > 0)) return it->first;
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
        Colour col = T.acc;
        for (int p = 0; p < 16; ++p) if (data->padSlice[(size_t) p] == sel) { col = padColour (T, p); break; }
        g.setColour (col.withAlpha (0.14f));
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
        g.setFont (ed.lnf.F (10.5f));
        const float x = sampleToX (m.pos);
        if (x < -40.0f || x > (float) w + 2.0f) continue;
        const bool goner = i == dragMarker && dragOut;   // wird beim Loslassen geloescht
        // Farbe des Pads, das diese Slice spielt
        Colour col = T.acc;
        for (int p = 0; p < 16; ++p) if (data->padSlice[(size_t) p] == num - 1) { col = padColour (T, p); break; }
        g.setColour (goner ? T.textDim.withAlpha (0.4f) : col);
        g.fillRect (x, 0.0f, i == dragMarker ? 2.0f : 1.5f, (float) h);
        const String n (num);
        const bool lockIcon = ed.proc.isTransientMode() && m.pos > 0;
        const float tw = tabWidth (num, lockIcon);
        g.fillRoundedRectangle (x + 1.0f, 2.0f, tw, tabH, 3.0f);
        g.setColour (T.inset);
        g.setFont (ed.lnf.F (10.5f));
        g.drawText (n, (int) x + 1, 2, (int) tw - (lockIcon ? 12 : 0), (int) tabH, Justification::centred, false);
        if (lockIcon)
        {
            // Schloss: zu = gesperrt, offen und blass = frei (Klick schaltet um)
            const float lx = x + 1.0f + tw - 11.0f, ly = 5.0f;
            if (m.locked) drawPadlock (g, lx, ly, T.inset);
            else
            {
                g.setColour (T.inset.withAlpha (0.55f));
                Path sh;
                sh.addCentredArc (lx + 3.0f, ly + 1.6f, 1.9f, 2.2f, 0.0f, -MathConstants<float>::halfPi, MathConstants<float>::halfPi, true);
                g.strokePath (sh, PathStrokeType (1.1f));
                g.fillRoundedRectangle (lx, ly + 3.4f, 6.0f, 4.6f, 0.8f);
            }
        }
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
        if (e.mods.isCommandDown() || lockHit (hit, e.position))   // Schloss im Schild oder Cmd-Klick: sperren / entsperren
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
    menu.addSeparator();
    menu.addSectionHeader ("SLICE");
    menu.addItem (6, "Split this slice in 2", data != nullptr);
    menu.addItem (7, "Split this slice in 4", data != nullptr);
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
        else if (r == 6 || r == 7)
        {
            const int sl = safe->sliceAt (safe->xToSample (x));
            if (! safe->ed.proc.splitSlice (sl, r == 6 ? 2 : 4)) safe->ed.readout ("SPLIT", "not possible (max. 16 slices)");
        }
        safe->ed.refreshAll();
    });
}

//==============================================================================
Colour padColour (const ChopperColours::Theme& T, int pad)
{
    switch (jlimit (0, 15, pad) / 4)
    {
        case 0:  return T.acc;                                     // 1-4: Orange
        case 1:  return T.acc.interpolatedWith (T.text, 0.45f);    // 5-8: helles Orange
        case 2:  return T.blue;                                    // 9-12: Blau
        default: return T.blue.interpolatedWith (T.text, 0.45f);   // 13-16: helles Blau
    }
}

//==============================================================================
// Pads: 4 x 4, oben links Pad 1
Rectangle<float> PadGrid::padRect (int pad) const
{
    const float gap = 8.0f;
    const float w = ((float) getWidth() - 3.0f * gap) / 4.0f, h = ((float) getHeight() - 3.0f * gap) / 4.0f;
    return { (float) (pad % 4) * (w + gap), (float) (pad / 4) * (h + gap), w, h };
}

int PadGrid::padAt (Point<int> p) const
{
    for (int i = 0; i < 16; ++i) if (padRect (i).contains (p.toFloat())) return i;
    return -1;
}

void PadGrid::paint (Graphics& g)
{
    const auto& T = ed.T();
    auto d = ed.proc.getData();
    const int sel = ed.selectedPad();
    for (int i = 0; i < 16; ++i)
    {
        const auto r = padRect (i);
        const Colour col = padColour (T, i);
        const int slice = d != nullptr ? d->sliceFor (i) : -1;
        const bool has = slice >= 0;
        g.setColour (T.inset);
        g.fillRoundedRectangle (r, 5.0f);
        if (glow[(size_t) i] > 0.01f)
        {
            g.setColour (col.withAlpha (0.45f * glow[(size_t) i]));
            g.fillRoundedRectangle (r, 5.0f);
        }
        // Farbstreifen links
        g.setColour (col.withAlpha (has ? 0.9f : 0.3f));
        g.fillRoundedRectangle (r.withWidth (4.0f), 2.0f);
        g.setColour (i == sel ? col : (i == hoverPad ? T.text : T.cardBorder));
        g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, i == sel ? 1.8f : 1.0f);
        g.setFont (ed.lnf.F (10.0f));
        g.setColour (T.textDim);
        g.drawText (String (i + 1), r.reduced (10.0f, 5.0f), Justification::topLeft, false);
        g.drawText (MidiMessage::getMidiNoteName (firstNote + i, true, true, 3), r.reduced (8.0f, 5.0f), Justification::topRight, false);
        g.setFont (ed.lnf.F (17.0f));
        g.setColour (has ? col : T.textDim.withAlpha (0.4f));
        g.drawText (has ? "S" + String (slice + 1) : String ("-"), r.withTrimmedTop (8.0f), Justification::centred, false);
    }
}

void PadGrid::mouseDown (const MouseEvent& e)
{
    pressPad = padAt (e.getPosition());
    dragged = false;
    if (pressPad < 0) return;
    ed.selectPad (pressPad);
    ed.proc.triggerPad (pressPad, 0.9f);
}

void PadGrid::mouseDrag (const MouseEvent& e)
{
    // ganz aus dem Pad hinaus ziehen: Slice als WAV in die DAW
    if (pressPad < 0 || dragged || e.getDistanceFromDragStart() < 8 || padRect (pressPad).contains (e.position)) return;
    dragged = true;
    auto d = ed.proc.getData();
    if (d == nullptr || d->sliceFor (pressPad) < 0) return;
    auto f = ed.proc.exportSlice (d->sliceFor (pressPad));
    if (f.existsAsFile()) DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
}

void PadGrid::mouseUp (const MouseEvent&) { pressPad = -1; }

void PadGrid::itemDropped (const SourceDetails& sd)
{
    const int pad = padAt (sd.localPosition);
    hoverPad = -1;
    const int slice = sd.description.toString().fromFirstOccurrenceOf ("slice:", false, false).getIntValue();
    if (pad >= 0)
    {
        ed.proc.assignSliceToPad (slice, pad);
        ed.selectPad (pad);
    }
    ed.refreshAll();
}

//==============================================================================
// Grid
int StepGrid::stepAt (float x) const
{
    for (int s = 0; s < 16; ++s)
    {
        const auto r = cellRect (0, s);
        if (x < r.getRight() + 2.0f) return x >= r.getX() - 3.0f ? s : -1;
    }
    return -1;
}

Rectangle<float> StepGrid::cellRect (int pad, int step) const
{
    const float x0 = (float) labelW + 8.0f, gapBeat = 8.0f, gap = 3.0f;
    const float w = ((float) getWidth() - x0 - 3.0f * gapBeat - 12.0f * gap) / 16.0f;
    const float x = x0 + (float) step * (w + gap) + (float) (step / 4) * (gapBeat - gap);
    return { x, (float) pad * rowH() + 2.0f, w, rowH() - 4.0f };
}

Rectangle<float> StepGrid::diceRect (int pad) const
{
    return { (float) labelW - 22.0f, (float) pad * rowH() + (rowH() - 16.0f) * 0.5f, 18.0f, 16.0f };
}

void StepGrid::paint (Graphics& g)
{
    if (mode != kSteps) { paintLane (g); return; }
    const auto& T = ed.T();
    const int pat = ed.proc.currentPattern();
    const auto p = ed.proc.getPattern (pat);
    const int len = roundToInt (ed.proc.apvts.getRawParameterValue (patId (pat, "len"))->load());
    const int now = ed.proc.shownStep.load();
    const int sel = ed.selectedPad();
    auto d = ed.proc.getData();
    // laufender Step: Spalte blau hinterlegen
    if (now >= 0)
    {
        const auto c = cellRect (0, now);
        const auto col = Rectangle<float> (c.getX() - 2.0f, 0.0f, c.getWidth() + 4.0f, (float) getHeight());
        g.setColour (T.blue.withAlpha (0.16f));
        g.fillRoundedRectangle (col, 3.0f);
        g.setColour (T.blue.withAlpha (0.7f));
        g.drawRoundedRectangle (col.reduced (0.5f), 3.0f, 1.0f);
    }
    for (int pad = 0; pad < 16; ++pad)
    {
        const Colour col = padColour (T, pad);
        const float y = (float) pad * rowH();
        const bool has = d != nullptr && d->sliceFor (pad) >= 0;
        if (pad == sel)
        {
            g.setColour (col.withAlpha (0.08f));
            g.fillRoundedRectangle (0.0f, y + 1.0f, (float) getWidth(), rowH() - 2.0f, 3.0f);
        }
        // Zeilenname: Farbe, Nummer, Slice, Wuerfel
        g.setColour (col.withAlpha (has ? 1.0f : 0.35f));
        g.fillRoundedRectangle (2.0f, y + 4.0f, 4.0f, rowH() - 8.0f, 2.0f);
        g.setFont (ed.lnf.F (11.0f));
        g.setColour (pad == sel ? T.text : T.textDim);
        g.drawText (String (pad + 1), Rectangle<float> (12.0f, y, 22.0f, rowH()), Justification::centredLeft, false);
        if (has)
        {
            g.setColour (col.withAlpha (pad == sel ? 1.0f : 0.75f));
            g.drawText ("S" + String (d->sliceFor (pad) + 1), Rectangle<float> (36.0f, y, 50.0f, rowH()), Justification::centredLeft, false);
        }
        const auto dr = diceRect (pad);
        g.setColour (hoverRow == pad ? T.text : T.textDim.withAlpha (0.5f));
        g.drawRoundedRectangle (dr.reduced (1.5f), 2.5f, 1.0f);
        for (auto [dx, dy] : { std::pair<float, float> { -3.0f, -3.0f }, { 3.0f, 3.0f }, { 0.0f, 0.0f }, { 3.0f, -3.0f }, { -3.0f, 3.0f } })
            g.fillEllipse (dr.getCentreX() + dx * 0.85f - 1.0f, dr.getCentreY() + dy * 0.75f - 1.0f, 2.0f, 2.0f);

        for (int st = 0; st < 16; ++st)
        {
            const auto r = cellRect (pad, st);
            const auto& c = cq::cell (p, pad, st);
            const bool beyond = st >= len;
            g.setColour (st == now ? T.inset.interpolatedWith (T.blue, 0.12f) : T.inset);
            g.fillRoundedRectangle (r, 3.0f);
            if (st % 4 == 0)   // Zaehlzeit: feine Kante links
            {
                g.setColour (T.cardBorder);
                g.fillRect (r.getX(), r.getY() + 2.0f, 1.0f, r.getHeight() - 4.0f);
            }
            if (c.on)
            {
                float f = (float) c.vel / 127.0f;
                if (mode == kChance) f = (float) c.chance / 100.0f;
                if (mode == kRatchet) f = 1.0f;
                const auto fr = r.withTrimmedTop (r.getHeight() * (1.0f - jmax (0.18f, f)));
                g.setColour (col.withAlpha (beyond ? 0.25f : (st == now ? 1.0f : 0.85f)));
                g.fillRoundedRectangle (fr, 3.0f);
                if (c.ratchet > 1)
                {
                    g.setColour (T.inset);
                    for (int k = 1; k < c.ratchet; ++k)
                        g.fillRect (r.getX() + r.getWidth() * (float) k / (float) c.ratchet - 1.0f, fr.getY(), 2.0f, fr.getHeight());
                }
                if (c.chance < 100)
                {
                    if (mode == kChance)
                    {
                        g.setColour (T.text);
                        g.setFont (ed.lnf.F (9.0f));
                        g.drawText (String (c.chance) + "%", r.reduced (4.0f, 0.0f), Justification::centredLeft, false);
                    }
                    else   // Punkt oben rechts: spielt nicht immer
                    {
                        g.setColour (T.text.withAlpha (0.8f));
                        g.fillEllipse (r.getRight() - 6.0f, r.getY() + 2.0f, 4.0f, 4.0f);
                    }
                }
            }
            if (beyond)
            {
                g.setColour (T.bgBottom.withAlpha (0.45f));
                g.fillRoundedRectangle (r, 3.0f);
            }
        }
    }
}


float StepGrid::laneValue (const cq::Cell& c) const
{
    switch (mode)
    {
        case kVelocity: return (float) c.vel / 127.0f;
        case kGate:     return (float) (c.gate == 0 ? 16 : c.gate) / 16.0f;
        case kChance:   return (float) c.chance / 100.0f;
        case kFilter:   return 1.0f - (float) c.cut / 31.0f;
        case kPitch:    return (float) (c.pitch + 24) / 48.0f;
        default:        return (float) c.ratchet / 4.0f;
    }
}

String StepGrid::laneText (const cq::Cell& c) const
{
    switch (mode)
    {
        case kVelocity: return String (c.vel);
        case kGate:     return c.gate == 0 ? String ("FULL") : String (roundToInt (c.gate * 12.5f)) + "%";
        case kChance:   return String (c.chance) + "%";
        case kFilter:
        {
            if (c.cut == 0) return "OPEN";
            const double hz = 20000.0 * std::pow (0.01, c.cut / 31.0);
            return hz >= 1000.0 ? String (hz / 1000.0, 1) + "k" : String (roundToInt (hz));
        }
        case kPitch:    return c.pitch == 0 ? String ("0") : (c.pitch > 0 ? "+" : "") + String (c.pitch);
        default:        return "x" + String (c.ratchet);
    }
}

void StepGrid::paintLane (Graphics& g)
{
    const auto& T = ed.T();
    const int pat = ed.proc.currentPattern();
    const auto p = ed.proc.getPattern (pat);
    const int len = roundToInt (ed.proc.apvts.getRawParameterValue (patId (pat, "len"))->load());
    const int now = ed.proc.shownStep.load();
    const int sel = ed.selectedPad();
    const Colour col = padColour (T, sel);
    auto d = ed.proc.getData();

    // links die Pads: Klick waehlt die Spur
    for (int pad = 0; pad < 16; ++pad)
    {
        const float y = (float) pad * rowH();
        const Colour pc = padColour (T, pad);
        const bool has = d != nullptr && d->sliceFor (pad) >= 0;
        if (pad == sel)
        {
            g.setColour (pc.withAlpha (0.16f));
            g.fillRoundedRectangle (0.0f, y + 1.0f, (float) labelW - 4.0f, rowH() - 2.0f, 3.0f);
        }
        g.setColour (pc.withAlpha (has ? 1.0f : 0.35f));
        g.fillRoundedRectangle (2.0f, y + 4.0f, 4.0f, rowH() - 8.0f, 2.0f);
        g.setFont (ed.lnf.F (11.0f));
        g.setColour (pad == sel ? T.text : T.textDim);
        g.drawText (String (pad + 1), Rectangle<float> (12.0f, y, 22.0f, rowH()), Justification::centredLeft, false);
        int n = 0; for (int st = 0; st < 16; ++st) n += cq::cell (p, pad, st).on;
        if (has)
        {
            g.setColour (pc.withAlpha (pad == sel ? 1.0f : 0.75f));
            g.drawText ("S" + String (d->sliceFor (pad) + 1), Rectangle<float> (36.0f, y, 50.0f, rowH()), Justification::centredLeft, false);
        }
        if (n > 0)   // wie viele Schlaege die Spur hat
        {
            g.setColour (T.textDim.withAlpha (0.7f));
            g.setFont (ed.lnf.F (9.5f));
            g.drawText (String (n), Rectangle<float> ((float) labelW - 34.0f, y, 26.0f, rowH()), Justification::centredRight, false);
        }
    }

    const auto top = cellRect (0, 0).withY (4.0f).withHeight ((float) getHeight() - 8.0f);
    const float x0 = top.getX(), x1 = cellRect (0, 15).getRight();

    for (int st = 0; st < 16; ++st)
    {
        auto c0 = cellRect (0, st);
        auto r = Rectangle<float> (c0.getX(), top.getY(), c0.getWidth(), top.getHeight());
        const auto& c = cq::cell (p, sel, st);
        g.setColour (T.inset);
        g.fillRoundedRectangle (r, 3.0f);
        if (st == now)
        {
            g.setColour (T.blue.withAlpha (0.16f));
            g.fillRoundedRectangle (r, 3.0f);
            g.setColour (T.blue.withAlpha (0.7f));
            g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 1.0f);
        }
        // Hilfslinien bei 25, 50, 75 % (bei PITCH die Mitte etwas deutlicher)
        for (float q : { 0.25f, 0.5f, 0.75f })
        {
            g.setColour (T.textDim.withAlpha (mode == kPitch && q == 0.5f ? 0.35f : 0.12f));
            g.drawHorizontalLine ((int) (r.getBottom() - q * r.getHeight()), r.getX(), r.getRight());
        }
        auto stepNo = [&, r] (bool onBar)
        {
            g.setFont (ed.lnf.F (10.0f));
            g.setColour (st == now ? T.blue.brighter (0.4f) : (onBar ? T.inset.withAlpha (0.8f) : T.textDim.withAlpha (0.5f)));
            g.drawText (String (st + 1), r.withTop (r.getBottom() - 16.0f), Justification::centred, false);
        };
        if (! c.on) { stepNo (false); continue; }
        const float v = jmax (0.03f, laneValue (c));
        auto bar = r.withTrimmedTop (r.getHeight() * (1.0f - v));
        if (mode == kPitch)   // von der Mitte aus: hoeher nach oben, tiefer nach unten
        {
            const float mid = r.getCentreY(), y = r.getBottom() - r.getHeight() * v;
            bar = Rectangle<float> (r.getX(), jmin (mid, y), r.getWidth(), jmax (3.0f, std::abs (y - mid)));
        }
        g.setColour (col.withAlpha (st >= len ? 0.25f : 0.85f));
        g.fillRoundedRectangle (bar, 3.0f);
        g.setColour (col);
        g.fillRoundedRectangle (mode == kPitch && c.pitch < 0 ? bar.withTop (bar.getBottom() - 3.0f) : bar.withHeight (3.0f), 1.5f);
        stepNo (bar.getBottom() >= r.getBottom() - 1.0f && bar.getY() < r.getBottom() - 16.0f);
        if (mode == kRatchet && c.ratchet > 1)
        {
            g.setColour (T.inset);
            for (int k = 1; k < c.ratchet; ++k)
                g.fillRect (r.getX() + r.getWidth() * (float) k / (float) c.ratchet - 1.0f, bar.getY(), 2.0f, bar.getHeight());
        }
        g.setFont (ed.lnf.F (10.5f));
        g.setColour (T.text);
        float ty = jmax (r.getY() + 2.0f, bar.getY() - 16.0f);
        if (mode == kPitch && c.pitch < 0) ty = jmin (r.getBottom() - 30.0f, bar.getBottom() + 2.0f);
        g.drawText (laneText (c), Rectangle<float> (r.getX(), ty, r.getWidth(), 14.0f), Justification::centred, false);
    }
}

void StepGrid::laneSet (int st, float y, bool add)
{
    auto& proc = ed.proc;
    const int pat = proc.currentPattern(), pad = ed.selectedPad();
    auto c = proc.getCell (pat, pad, st);
    const float v = valueAtY (y);
    if (mode == kVelocity)
    {
        if (v < 0.04f) { if (c.on) { c.on = false; proc.setCell (pat, pad, st, c); } return; }   // ganz unten: Schlag weg
        if (! c.on)
        {
            if (! add) return;
            c = cq::Cell();
            c.on = true;
        }
        c.vel = jlimit (1, 127, roundToInt (v * 127.0f));
    }
    else
    {
        if (! c.on) return;   // Gate, Chance, Ratchet nur fuer bestehende Schlaege
        if (mode == kGate)        { const int lvl = jlimit (1, 16, (int) std::ceil (v * 16.0f)); c.gate = lvl == 16 ? 0 : lvl; }
        else if (mode == kChance) c.chance = jlimit (0, 100, roundToInt (v * 100.0f));
        else if (mode == kFilter) c.cut = jlimit (0, 31, roundToInt ((1.0f - v) * 31.0f));
        else if (mode == kPitch)  c.pitch = jlimit (-24, 24, roundToInt (v * 48.0f) - 24);
        else                      c.ratchet = jlimit (1, 4, (int) std::ceil (v * 4.0f));
    }
    proc.setCell (pat, pad, st, c);
    static const char* const names[] = { "", "VELOCITY ", "GATE ", "CHANCE ", "RATCHET ", "FILTER ", "PITCH " };
    ed.readout (String (names[mode]) + "STEP " + String (st + 1), laneText (c));
}

void StepGrid::mouseMove (const MouseEvent& e)
{
    const int r = e.position.x < (float) labelW ? rowAt (e.position.y) : -1;
    if (r != hoverRow) { hoverRow = r; repaint(); }
}

void StepGrid::mouseDown (const MouseEvent& e)
{
    auto& proc = ed.proc;
    const int pat = proc.currentPattern();
    const int pad = rowAt (e.position.y);
    editing = painting = false;
    if (e.position.x < (float) labelW)
    {
        // Zeilenname: anhoeren und waehlen. Wuerfel: neue Zeile. Rechtsklick: Menue
        ed.selectPad (pad);
        if (e.mods.isPopupMenu())
        {
            PopupMenu m;
            m.setLookAndFeel (&ed.lnf);
            m.addSectionHeader ("PAD " + String (pad + 1));
            m.addItem (1, "Random row");
            m.addItem (2, "Clear row");
            m.showMenuAsync (PopupMenu::Options(), [safe = Component::SafePointer<StepGrid> (this), pad] (int r)
            {
                if (safe == nullptr) return;
                if (r == 1) safe->ed.proc.randomRow (safe->ed.proc.currentPattern(), pad);
                if (r == 2) safe->ed.proc.clearRow (safe->ed.proc.currentPattern(), pad);
            });
            return;
        }
        if (mode == kSteps && diceRect (pad).contains (e.position)) { proc.randomRow (pat, pad); return; }
        proc.previewPad (pad);
        return;
    }
    const int st = stepAt (e.position.x);
    if (st < 0) return;
    proc.pushPatternUndo();
    if (mode != kSteps)
    {
        // Spalten-Editor: Klick setzt den Wert, Ziehen malt eine Linie ueber die Steps
        editing = true;
        laneAdding = ! proc.getCell (pat, ed.selectedPad(), st).on;
        laneSet (st, e.position.y, true);
        lastLaneStep = st; lastLaneY = e.position.y;
        return;
    }
    auto c = proc.getCell (pat, pad, st);
    dragPad = pad; dragStep = st;
    touched.clear();
    painting = true;
    paintOn = ! c.on;
    if (paintOn) c = cq::Cell { true };
    else c.on = false;
    proc.setCell (pat, pad, st, c);
    touched.push_back (pad * 16 + st);
    if (paintOn) proc.previewPad (pad);
}

void StepGrid::mouseDrag (const MouseEvent& e)
{
    auto& proc = ed.proc;
    const int pat = proc.currentPattern();
    if (painting)
    {
        const int pad = rowAt (e.position.y), st = stepAt (e.position.x);
        if (st < 0 || pad != dragPad) return;   // nur in der eigenen Zeile malen
        const int key = pad * 16 + st;
        if (std::find (touched.begin(), touched.end(), key) != touched.end()) return;
        touched.push_back (key);
        auto c = proc.getCell (pat, pad, st);
        if (c.on == paintOn) return;
        if (paintOn) c = cq::Cell { true }; else c.on = false;
        proc.setCell (pat, pad, st, c);
        return;
    }
    if (editing)
    {
        const int st = stepAt (jlimit (cellRect (0, 0).getX(), cellRect (0, 15).getRight() - 1.0f, e.position.x));
        if (st < 0) return;
        // alle ueberstrichenen Spalten mitnehmen, damit eine schnelle Linie keine Luecken hat
        const int a = lastLaneStep < 0 ? st : lastLaneStep;
        const int dir = st >= a ? 1 : -1;
        for (int k = a; ; k += dir)
        {
            const float t = st == a ? 1.0f : (float) (k - a) / (float) (st - a);
            laneSet (k, lastLaneY + (e.position.y - lastLaneY) * t, laneAdding);
            if (k == st) break;
        }
        lastLaneStep = st; lastLaneY = e.position.y;
    }
}

void StepGrid::mouseUp (const MouseEvent&) { painting = editing = false; dragPad = dragStep = -1; lastLaneStep = -1; }

//==============================================================================
ChopperEditor::ChopperEditor (ChopperProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      dragSlice ("DRAG SLICE", [this] { return proc.exportSlice (selectedSlice()); }),
      dragTake ("DRAG TAKE", [this] { return proc.exportTake(); }),
      dragSeq ("DRAG LOOP", [this] { return proc.exportSequence (false); }),
      dragSeqMidi ("DRAG MIDI", [this] { return proc.exportSequenceMidi(); })
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);

    menuBtn.onClick = [this] { showSettings(); };
    content.addAndMakeVisible (menuBtn);

    // Display und Slicing
    content.addAndMakeVisible (wave);
    modeSeg = std::make_unique<Segmented> (P ("mode"), StringArray { "TRANSIENT", "GRID" });
    barsSeg = std::make_unique<Segmented> (P ("bars"), StringArray { "1", "2", "4", "8" });
    slicesSeg = std::make_unique<Segmented> (P ("slices"), StringArray { "4", "8", "16" });
    sensKnob = std::make_unique<ParamKnob> (*this, "SENSITIVITY", false, true);
    sensKnob->bind (P ("sens"));
    snapLed = std::make_unique<LedButton> (*this, P ("snap"), "SNAP");
    gateLed = std::make_unique<LedButton> (*this, P ("gate"), "GATE");
    bounceLed = std::make_unique<LedButton> (*this, P ("bounce"), "BOUNCE");
    voicesSeg = std::make_unique<Segmented> (P ("voices"), StringArray { "MONO", "POLY" });
    voicesSeg->setTooltip ("MONO: every new hit cuts off the last one, like the loop itself. POLY: every hit rings out");
    for (Component* c : std::initializer_list<Component*> { modeSeg.get(), barsSeg.get(), slicesSeg.get(), sensKnob.get(), snapLed.get(),
                                                            gateLed.get(), bounceLed.get(), &dragSlice, &dragTake, &split2, &split4 })
        content.addAndMakeVisible (c);
    dragSlice.setTooltip ("Drag the selected slice as WAV into your DAW");
    dragTake.setTooltip ("Drag the last bars you heard as WAV");
    auto doSplit = [this] (int parts)
    {
        if (! proc.splitSlice (selectedSlice(), parts)) readout ("SPLIT", "not possible (max. 16 slices)");
        refreshAll();
    };
    split2.onClick = [doSplit] { doSplit (2); };
    split4.onClick = [doSplit] { doSplit (4); };
    split2.setTooltip ("Cut the selected slice into 2 equal parts");
    split4.setTooltip ("Cut the selected slice into 4 equal parts");

    // Pads und Panel
    content.addAndMakeVisible (pads);
    auto padKnob = [this] (std::unique_ptr<ParamKnob>& k, const char* label, bool ring)
    {
        k = std::make_unique<ParamKnob> (*this, label, true, ring);
        content.addAndMakeVisible (*k);
    };
    padKnob (pPitch, "PITCH", true);   padKnob (pLevel, "LEVEL", false); padKnob (pPan, "PAN", true);
    padKnob (pFilter, "FILTER", true); padKnob (pRes, "RESO", false); padKnob (pAttack, "ATTACK", false); padKnob (pDecay, "DECAY", false);
    pRes->slider.setTooltip ("Resonance of the low-pass you draw in the FILTER lane");
    padKnob (pDelay, "DELAY", false);  padKnob (pRoom, "ROOM", false);
    pFilter->slider.setTooltip ("Left: low-pass, right: high-pass");
    pDecay->slider.setTooltip ("How long the slice sounds. FULL: the whole slice");
    revBtn.setTooltip ("Plays this pad's slice backwards");
    revBtn.onClick = [this]
    {
        if (auto* p = P (ch (selectedPad(), "rev"))) revAtt->setValueAsCompleteGesture (p->getValue() > 0.5f ? 0.0f : 1.0f);
    };
    chokePop.setTooltip ("Pads in the same group cut each other off");
    content.addAndMakeVisible (revBtn);
    content.addAndMakeVisible (chokePop);

    // Effekte
    auto knob = [this] (std::unique_ptr<ParamKnob>& k, const char* id, const char* label, bool ring)
    {
        k = std::make_unique<ParamKnob> (*this, label, true, ring);
        k->bind (P (id));
        content.addAndMakeVisible (*k);
    };
    knob (dlTime, "dl_time", "TIME", false);  knob (dlFb, "dl_fb", "FEEDBK", false);
    knob (dlTone, "dl_tone", "TONE", true);   knob (dlRet, "dl_ret", "RETURN", false);
    knob (rmSize, "rm_size", "SIZE", false);  knob (rmDecay, "rm_decay", "DECAY", false);
    knob (rmTone, "rm_tone", "TONE", true);   knob (rmRet, "rm_ret", "RETURN", false);
    knob (dlAll, "dl_all", "ALL PADS", false); knob (rmAll, "rm_all", "ALL PADS", false);
    dlAll->slider.setTooltip ("Sends every pad to the delay, on top of each pad's own send");
    rmAll->slider.setTooltip ("Sends every pad to the room, on top of each pad's own send");
    knob (clDrive, "cl_drive", "DRIVE", false);
    knob (outGain, "out", "LEVEL", false);
    content.addAndMakeVisible (dlPreset);
    content.addAndMakeVisible (rmPreset);
    dlPreset.onClick = [this] { showPresetMenu (true); };
    rmPreset.onClick = [this] { showPresetMenu (false); };
    dlPreset.setButtonText (delayPresets()[(size_t) jlimit (0, 4, proc.uiDelayPreset)].name);
    rmPreset.setButtonText (roomPresets()[(size_t) jlimit (0, 4, proc.uiRoomPreset)].name);

    // Sequencer
    content.addAndMakeVisible (grid);
    const char* modes[] = { "STEPS", "VELOCITY", "GATE", "CHANCE", "RATCHET", "FILTER", "PITCH" };
    const char* modeTips[] = { "Click or drag along a row: hits on and off",
                               "The selected pad, one column per step: click or draw how loud. Empty column: new hit, very bottom: hit off",
                               "The selected pad: draw how long each hit sounds. Top = FULL, the slice plays out",
                               "The selected pad: draw how often each hit plays",
                               "The selected pad: 1 to 4 hits in one step",
                               "The selected pad: draw a low-pass for each hit. Top = open. RESO in the pad panel",
                               "The selected pad: draw the pitch of each hit, middle = original" };
    for (int i = 0; i < 7; ++i)
    {
        auto* b = modeBtns.add (new TextButton (modes[i]));
        b->setTooltip (modeTips[i]);
        b->onClick = [this, i] { setGridMode (i); };
        content.addAndMakeVisible (b);
    }
    playBtn.onClick = [this] { proc.setPlay (! proc.isPlayOn()); updateSequencer(); };
    playBtn.setTooltip ("Runs the sequencer without the DAW. When the DAW plays, CHOPPER follows it");
    for (int i = 0; i < cq::kPatterns; ++i)
    {
        auto* b = patBtns.add (new PatButton());
        b->setButtonText (String::charToString ((juce_wchar) ('A' + i)));
        b->setTooltip ("Pattern " + b->getButtonText() + " (MIDI note " + MidiMessage::getMidiNoteName (ChopperProcessor::patFirstNote + i, true, true, 3) + "). Right-click: copy, clear");
        b->onClick = [this, i] { setPattern (i); };
        b->onMenu = [this, i] { showPatternMenu (i); };
        content.addAndMakeVisible (b);
    }
    origBtn.onClick = [this] { proc.originalPattern (proc.currentPattern()); };
    origBtn.setTooltip ("The loop as it is: pad 1 to 16 in their place");
    randBtn.onClick = [this] { proc.randomPattern (proc.currentPattern()); };
    randBtn.setTooltip ("A new pattern from the pads. DENSITY: how busy");
    randBtn.getProperties().set ("on", true);
    clearBtn.onClick = [this]
    {
        const int pat = proc.currentPattern();
        if (grid.mode == StepGrid::kSteps) { proc.clearPattern (pat); return; }
        // in einer Spur: nur diesen Wert auf die Grundeinstellung, die Schlaege bleiben. Mit Shift fuer alle Pads
        proc.pushPatternUndo();
        const bool all = ModifierKeys::currentModifiers.isShiftDown();
        for (int pad = 0; pad < 16; ++pad)
        {
            if (! all && pad != selectedPad()) continue;
            for (int st = 0; st < 16; ++st)
            {
                auto c = proc.getCell (pat, pad, st);
                const cq::Cell def;
                switch (grid.mode)
                {
                    case StepGrid::kVelocity: c.vel = def.vel; break;
                    case StepGrid::kGate:     c.gate = def.gate; break;
                    case StepGrid::kChance:   c.chance = def.chance; break;
                    case StepGrid::kRatchet:  c.ratchet = def.ratchet; break;
                    case StepGrid::kFilter:   c.cut = def.cut; break;
                    default:                  c.pitch = def.pitch; break;
                }
                proc.setCell (pat, pad, st, c);
            }
        }
    };
    patUndoBtn.onClick = [this] { proc.undoPattern(); };
    auto sideKnob = [this] (std::unique_ptr<ParamKnob>& k, const char* id, const char* label)
    {
        k = std::make_unique<ParamKnob> (*this, label, true, true);
        k->side = true;
        k->bind (P (id));
        content.addAndMakeVisible (*k);
    };
    sideKnob (densKnob, "chop_dens", "DENSITY");
    sideKnob (swingKnob, "swing", "SWING");
    sideKnob (tempoKnob, "bpm", "TEMPO");
    xBarsPop.bind (P ("x_bars"), { "1 BAR", "2 BARS", "4 BARS", "8 BARS" }, &lnf);
    for (int i = 1; i <= cq::kSteps; ++i) lenBox.addItem (String (i), i);
    dragSeq.setTooltip ("Drag the pattern, through delay, room and out, as WAV");
    dragSeqMidi.setTooltip ("Drag the pattern as MIDI: pad 1 on C1");
    content.addAndMakeVisible (*voicesSeg);
    for (Component* c : std::initializer_list<Component*> { &playBtn, &origBtn, &randBtn, &clearBtn, &patUndoBtn,
                                                            &ratePop, &lenBox, &xBarsPop, &dragSeq, &dragSeqMidi })
        content.addAndMakeVisible (c);

    applyTheme (roundToInt (proc.apvts.getRawParameterValue ("theme")->load()));
    layout();
    setGridMode (0);
    bindPadPanel();
    updateSequencer();
    browser = std::make_unique<LoopBrowser> (*this);
    addChildComponent (*browser);
    browseBtn.setTooltip ("Your loop folders: click to listen, double-click to load");
    browseBtn.onClick = [this] { showBrowser (! proc.uiBrowser); };
    content.addAndMakeVisible (browseBtn);
    showBrowser (proc.uiBrowser);
    refreshAll();
    startTimerHz (30);
}

ChopperEditor::~ChopperEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void ChopperEditor::resized()
{
    const float s = (float) getWidth() / (float) fullW();
    const int off = proc.uiBrowser ? browserW : 0;
    content.setBounds (0, 0, W, H);
    content.setTransform (AffineTransform::translation ((float) off, 0.0f).scaled (s));
    if (browser != nullptr)
    {
        browser->setBounds (10, 14, browserW - 14, H - 28);
        browser->setTransform (AffineTransform::scale (s));
    }
}

void ChopperEditor::showBrowser (bool open)
{
    // Massstab behalten und das Fenster nach links verbreitern, ausser der Bildschirm ist zu klein
    float s = getWidth() > 0 ? (float) getHeight() / (float) H : 0.8f;
    proc.uiBrowser = open;
    if (auto* disp = Desktop::getInstance().getDisplays().getPrimaryDisplay())
    {
        if (disp->userArea.getWidth() > 600) s = jmin (s, (float) disp->userArea.getWidth() * 0.98f / (float) fullW());
        if (disp->userArea.getHeight() > 400) s = jmin (s, (float) disp->userArea.getHeight() * 0.92f / (float) H);
    }
    s = jmax (0.5f, s);
    setResizable (true, true);
    getConstrainer()->setFixedAspectRatio ((double) fullW() / (double) H);
    setResizeLimits (fullW() / 2, H / 2, fullW() * 3 / 2, H * 3 / 2);
    browser->setVisible (open);
    if (open) browser->rebuild();
    browseBtn.getProperties().set ("on", open);
    browseBtn.repaint();
    setSize (roundToInt ((float) fullW() * s), roundToInt ((float) H * s));
    resized();
    repaint();
}

void ChopperEditor::layout()
{
    menuBtn.setBounds (headerR.getRight() - 16 - 30, headerR.getY() + 9, 30, 26);
    browseBtn.setBounds (headerR.getX() + 296, headerR.getY() + 9, 96, 26);
    playBtn.setBounds (headerR.getX() + 404, headerR.getY() + 9, 78, 26);
    tempoKnob->setBounds (headerR.getX() + 496, headerR.getY() + 3, 100, 38);

    wave.setBounds (waveR);
    {
        const int x = sliceR.getX() + 14, y = sliceR.getY();
        modeSeg->setBounds (x, y + 30, 170, 26);
        snapLed->setBounds (x + 182, y + 30, 60, 26);
        sensKnob->setBounds (x + 276, y + 14, 60, 58);
        barsSeg->setBounds (x, y + 80, 150, 24);
        slicesSeg->setBounds (x + 170, y + 80, 166, 24);
        gateLed->setBounds (x, y + 116, 58, 22);
        bounceLed->setBounds (x + 64, y + 116, 76, 22);
        split2.setBounds (x + 210, y + 115, 61, 24);
        split4.setBounds (x + 275, y + 115, 61, 24);
        dragSlice.setBounds (x, y + 146, 166, 24);
        dragTake.setBounds (x + 170, y + 146, 166, 24);
    }

    pads.setBounds (padsR.getX() + 14, padsR.getY() + 22, padsR.getWidth() - 28, padsR.getHeight() - 36);
    {
        int x = panelR.getX() + 14;
        for (auto* k : { pPitch.get(), pLevel.get(), pPan.get(), pFilter.get(), pRes.get(), pAttack.get(), pDecay.get(), pDelay.get(), pRoom.get() })
        { k->setBounds (x, panelR.getY() + 26, 74, 76); x += 80; }
        revBtn.setBounds (panelR.getX() + 14, panelR.getY() + 128, 112, 26);
        chokePop.setBounds (panelR.getX() + 14, panelR.getY() + 168, 112, 24);
    }

    auto fxRow = [] (Rectangle<int> c, int slot) { return Rectangle<int> (c.getX() + 14 + slot * 70, c.getY() + 50, 62, 74); };
    dlPreset.setBounds (delayR.getX() + 14, delayR.getY() + 18, 110, 22);
    dlTime->setBounds (fxRow (delayR, 0)); dlFb->setBounds (fxRow (delayR, 1)); dlTone->setBounds (fxRow (delayR, 2));
    dlRet->setBounds (fxRow (delayR, 3)); dlAll->setBounds (fxRow (delayR, 4));
    rmPreset.setBounds (roomR.getX() + 14, roomR.getY() + 18, 110, 22);
    rmSize->setBounds (fxRow (roomR, 0)); rmDecay->setBounds (fxRow (roomR, 1)); rmTone->setBounds (fxRow (roomR, 2));
    rmRet->setBounds (fxRow (roomR, 3)); rmAll->setBounds (fxRow (roomR, 4));
    clDrive->setBounds (fxRow (outR, 0).withY (outR.getY() + 24));
    outGain->setBounds (fxRow (outR, 1).withY (outR.getY() + 24));

    {
        const int y1 = seqR.getY() + 16, y2 = seqR.getY() + 50, sh = 26;
        int x = seqR.getX() + 14;
        auto put = [&] (Component& c, int y, int w, int gap) { c.setBounds (x, y, w, sh); x += w + gap; };
        for (auto* b : modeBtns) put (*b, y1, 70, 3);
        x += 16;
        for (auto* b : patBtns) put (*b, y1, 38, 4);
        x += 16;
        put (origBtn, y1, 92, 6);
        put (randBtn, y1, 92, 8);
        densKnob->setBounds (x, y1 - 5, 96, 36); x += 104;
        put (clearBtn, y1, 100, 6);
        put (patUndoBtn, y1, 62, 0);

        x = seqR.getX() + 14 + 38;
        ratePop.setBounds (x, y2 + 2, 76, 22);   x += 76 + 58;
        lenBox.setBounds (x, y2 + 2, 60, 22);    x += 60 + 24;
        swingKnob->setBounds (x, y2 - 5, 96, 36); x += 110;
        voicesSeg->setBounds (x, y2 + 1, 130, 24);
        int rx = seqR.getRight() - 14;
        for (auto* b : { &dragSeq, &dragSeqMidi }) { rx -= 96; b->setBounds (rx, y2, 96, sh); rx -= 6; }
        rx -= 92;
        xBarsPop.setBounds (rx, y2 + 2, 92, 22);
    }
    grid.setBounds (seqR.getX() + 14, seqR.getY() + 86, seqR.getWidth() - 28, seqR.getHeight() - 98);
}

void ChopperEditor::bindPadPanel()
{
    const int pad = selectedPad();
    if (pad == boundPad) return;
    boundPad = pad;
    pPitch->bind (P (ch (pad, "pitch")));  pLevel->bind (P (ch (pad, "vol")));
    pPan->bind (P (ch (pad, "pan")));      pFilter->bind (P (ch (pad, "color")));   pRes->bind (P (ch (pad, "res")));
    pAttack->bind (P (ch (pad, "att")));   pDecay->bind (P (ch (pad, "dec")));
    pDelay->bind (P (ch (pad, "dly")));    pRoom->bind (P (ch (pad, "rm")));
    revAtt.reset();
    revAtt = std::make_unique<ParameterAttachment> (*P (ch (pad, "rev")), [this] (float v)
    {
        revBtn.getProperties().set ("on", v > 0.5f);
        revBtn.repaint();
        content.repaint (panelR);
    });
    revAtt->sendInitialUpdate();
    chokePop.bind (P (ch (pad, "grp")), { "CHOKE OFF", "CHOKE 1", "CHOKE 2", "CHOKE 3", "CHOKE 4" }, &lnf);
    content.repaint (panelR);
}

void ChopperEditor::selectPad (int pad)
{
    proc.uiSelectedPad = jlimit (0, 15, pad);
    if (auto d = proc.getData()) if (d->sliceFor (pad) >= 0) selSlice = d->sliceFor (pad);
    bindPadPanel();
    pads.repaint();
    grid.repaint();
    wave.repaint();
}

void ChopperEditor::selectSlice (int s)
{
    selSlice = s;
    // das Pad dieser Slice waehlen
    if (auto d = proc.getData())
        for (int p = 0; p < 16; ++p) if (d->padSlice[(size_t) p] == s) { proc.uiSelectedPad = p; bindPadPanel(); pads.repaint(); grid.repaint(); break; }
    wave.repaint();
}

int ChopperEditor::selectedSlice() const
{
    auto d = proc.getData();
    if (d == nullptr || d->slices.empty()) return 0;
    return jlimit (0, (int) d->slices.size() - 1, selSlice);
}

//==============================================================================
void ChopperEditor::setGridMode (int m)
{
    grid.mode = m;
    static const char* const resetNames[] = { "CLEAR", "RESET VEL", "RESET GATE", "RESET CHANCE", "RESET RATCHET", "RESET FILTER", "RESET PITCH" };
    clearBtn.setButtonText (resetNames[jlimit (0, 6, m)]);
    clearBtn.setTooltip (m == 0 ? "Clears the whole pattern" : "Back to the default for the selected pad (Shift: all pads). The hits stay");
    for (int i = 0; i < modeBtns.size(); ++i) { modeBtns[i]->getProperties().set ("on", i == m); modeBtns[i]->repaint(); }
    grid.repaint();
}

void ChopperEditor::setPattern (int p) { setParam ("seq_pat", (float) p); updateSequencer(); }

void ChopperEditor::updateSequencer()
{
    const int pat = proc.currentPattern();
    if (pat != shownPat)
    {
        shownPat = pat;
        ratePop.bind (P (patId (pat, "rate")), rateNames(), &lnf);
        lenAtt.reset();
        lenAtt = std::make_unique<ComboBoxParameterAttachment> (*P (patId (pat, "len")), lenBox);
        for (int i = 0; i < patBtns.size(); ++i) { patBtns[i]->getProperties().set ("on", i == pat); patBtns[i]->repaint(); }
        grid.repaint();
    }
    const bool run = proc.isHostPlaying() || proc.isPlayOn();
    if ((bool) playBtn.getProperties().getWithDefault ("on", false) != run)
    {
        playBtn.getProperties().set ("on", run);
        playBtn.repaint();
    }
    const String pt = proc.isHostPlaying() ? "DAW" : (proc.isPlayOn() ? "STOP" : "PLAY");
    if (playBtn.getButtonText() != pt) playBtn.setButtonText (pt);
    if (patUndoBtn.isEnabled() != proc.canUndoPattern()) patUndoBtn.setEnabled (proc.canUndoPattern());
    if (tempoKnob->isVisible() == proc.hasHostTempo()) tempoKnob->setVisible (! proc.hasHostTempo());
    const int st = proc.shownStep.load(), v = proc.patVersion.load();
    if (st != shownSeqStep || v != shownPatVersion) { shownSeqStep = st; shownPatVersion = v; grid.repaint(); }
}

void ChopperEditor::showPatternMenu (int p)
{
    PopupMenu m, cp;
    m.setLookAndFeel (&lnf);
    for (int i = 0; i < cq::kPatterns; ++i)
        cp.addItem (10 + i, String::charToString ((juce_wchar) ('A' + i)), i != p);
    m.addSectionHeader ("PATTERN " + patBtns[p]->getButtonText());
    m.addSubMenu ("Copy to", cp);
    m.addItem (1, "Clear");
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (patBtns[p]), [safe = Component::SafePointer<ChopperEditor> (this), p] (int r)
    {
        if (safe == nullptr || r <= 0) return;
        if (r == 1) safe->proc.clearPattern (p);
        else safe->proc.copyPattern (p, r - 10);
        safe->updateSequencer();
    });
}

//==============================================================================
void ChopperEditor::applyTheme (int idx)
{
    if (idx == themeIdx) return;
    themeIdx = idx;
    lnf.setTheme (&ChopperColours::themeFor (idx));
    sendLookAndFeelChange();
    if (browser != nullptr) browser->applyLook();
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
    m.addSectionHeader ("DRAG LOOP");
    m.addItem (50, "Fold delay and room tails into the loop", true, proc.uiFoldTail);
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (menuBtn).withMinimumWidth (190),
                     [safe = Component::SafePointer<ChopperEditor> (this)] (int r)
    {
        if (safe == nullptr || r <= 0) return;
        if (r == 50) safe->proc.uiFoldTail = ! safe->proc.uiFoldTail;
        else if (r == 60) { safe->proc.initAll(); safe->selSlice = 0; safe->refreshAll(); safe->repaint(); }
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

void ChopperEditor::readout (const String& name, const String& value)
{
    readName = name; readValue = value; readTimer = 45;
    content.repaint (displayR);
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
        if (File (f).isDirectory() || File (f).hasFileExtension ("wav;aif;aiff;flac;mp3;ogg")) return true;
    return false;
}

void ChopperEditor::filesDropped (const StringArray& files, int, int)
{
    if (File (files[0]).isDirectory())   // Ordner aufs Fenster: in den Browser
    {
        if (! proc.uiBrowser) showBrowser (true);
        browser->addFolder (File (files[0]));
        return;
    }
    for (auto& f : files)
        if (proc.loadFile (File (f), true)) { selSlice = 0; refreshAll(); return; }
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


void ChopperEditor::refreshAll()
{
    lastVersion = proc.dataVersion.load();
    wave.refresh();
    pads.repaint();
    grid.repaint();
    if (browser != nullptr) browser->repaint();
    content.repaint();
}

void ChopperEditor::timerCallback()
{
    const int th = roundToInt (proc.apvts.getRawParameterValue ("theme")->load());
    if (th != themeIdx) applyTheme (th);
    if (proc.dataVersion.load() != lastVersion) refreshAll();
    if (boundPad != selectedPad()) bindPadPanel();

    bool padsDirty = false;
    for (int i = 0; i < numPads; ++i)
    {
        const int h = proc.padHits[(size_t) i].load();
        auto& gl = pads.glow[(size_t) i];
        if (h != pads.lastHits[(size_t) i]) { pads.lastHits[(size_t) i] = h; gl = 1.0f; padsDirty = true; }
        else if (gl > 0.0f) { gl = gl < 0.02f ? 0.0f : gl * 0.82f; padsDirty = true; }
    }
    if (padsDirty) pads.repaint();
    updateSequencer();
    if (readTimer > 0 && --readTimer == 0) content.repaint (displayR);
    if (dragTake.isEnabled() != proc.hasTake()) dragTake.setEnabled (proc.hasTake());

    const float l = proc.outPeakL.load(), r = proc.outPeakR.load();
    if (std::abs (l - meterL) > 0.001f || std::abs (r - meterR) > 0.001f)
    {
        meterL = l; meterR = r;
        content.repaint (outR);
    }
    static int slow = 0;
    if (++slow % 15 == 0) content.repaint (headerR);
    // Bild des Pads folgt den Reglern
    {
        const int pad = selectedPad();
        float sig = 0.0f;
        for (auto* w : { "pitch", "att", "dec", "rev", "vol" }) sig = sig * 7.0f + proc.apvts.getRawParameterValue (ch (pad, w))->load();
        sig += (float) proc.dataVersion.load() * 13.0f + (float) pad * 101.0f;
        if (std::abs (sig - panelSig) > 1.0e-5f) { panelSig = sig; content.repaint (panelR); }
    }
}

//==============================================================================
void ChopperEditor::paintPadPanel (Graphics& g)
{
    const auto& T = this->T();
    const int pad = selectedPad();
    const Colour col = padColour (T, pad);
    auto d = proc.getData();
    const int slice = d != nullptr ? d->sliceFor (pad) : -1;
    auto pic = Rectangle<float> ((float) panelR.getX() + 140.0f, (float) panelR.getY() + 120.0f, (float) panelR.getWidth() - 154.0f, 112.0f);
    g.setColour (T.inset);
    g.fillRoundedRectangle (pic, 4.0f);
    g.setColour (T.cardBorder);
    g.drawRoundedRectangle (pic, 4.0f, 1.0f);
    g.setFont (lnf.F (10.0f));
    g.setColour (T.textDim);
    g.drawText ("CHOKE", Rectangle<int> (panelR.getX() + 14, panelR.getY() + 154, 112, 12), Justification::centredLeft, false);
    if (slice < 0 || d->audio == nullptr)
    {
        g.drawText ("NO SLICE ON THIS PAD", pic, Justification::centred, false);
        return;
    }
    const auto& a = *d->audio;
    const int s0 = d->sliceStart (slice), s1 = jmin (d->sliceEnd (slice), a.getNumSamples());
    const auto P2 = [this] (const String& id) { return proc.apvts.getRawParameterValue (id)->load(); };
    const double ratio = std::exp2 ((double) P2 (ch (pad, "pitch")) / 12.0);
    const double secs = (double) (s1 - s0) / d->sampleRate / ratio;
    const float att = P2 (ch (pad, "att")) * 0.001f, dec = P2 (ch (pad, "dec"));
    const bool full = dec >= 3.99f, rev = P2 (ch (pad, "rev")) > 0.5f;
    const double shown = full ? secs : jmin (secs, (double) (att + dec));
    auto in = pic.reduced (8.0f, 10.0f);
    // Wellenform der Slice, so wie sie klingt (rueckwaerts gespiegelt)
    const int w = (int) in.getWidth();
    const float mid = in.getCentreY(), amp = in.getHeight() * 0.48f;
    Path env;
    for (int x = 0; x < w; ++x)
    {
        const double t0 = shown * x / w, t1 = shown * (x + 1) / w;
        int a0 = s0 + (int) (t0 * ratio * d->sampleRate), a1 = s0 + (int) (t1 * ratio * d->sampleRate);
        if (rev) { const int b0 = s1 - (a1 - s0), b1 = s1 - (a0 - s0); a0 = b0; a1 = b1; }
        a0 = jlimit (s0, s1 - 1, a0); a1 = jlimit (a0 + 1, s1, a1);
        float mx = 0.0f;
        for (int s = a0; s < a1; s += jmax (1, (a1 - a0) / 64)) mx = jmax (mx, std::abs (a.getSample (0, s)) + std::abs (a.getSample (1, s)));
        const float t = (float) (t0 + t1) * 0.5f;
        float e = att > 0.0005f ? jmin (1.0f, t / att) : 1.0f;
        if (! full && t > att) e *= std::exp (-6.9f * (t - att) / jmax (0.01f, dec));
        const float v = jmin (1.0f, mx * 0.5f) * e;
        g.setColour (col.withAlpha (0.75f));
        g.fillRect ((float) in.getX() + x, mid - v * amp, 1.0f, jmax (1.0f, 2.0f * v * amp));
        const float ey = mid - e * amp;
        if (x == 0) env.startNewSubPath (in.getX(), ey); else env.lineTo (in.getX() + x, ey);
    }
    g.setColour (T.text.withAlpha (0.7f));
    g.strokePath (env, PathStrokeType (1.2f));
    g.setColour (T.textDim);
    g.setFont (lnf.F (9.5f));
    g.drawText ("SLICE " + String (slice + 1) + "  ·  " + String (roundToInt (secs * 1000.0)) + " MS" + (rev ? "  ·  REVERSE" : ""),
                pic.reduced (8.0f, 4.0f), Justification::topRight, false);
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
        String bpm = proc.hasHostTempo() ? "HOST " + String (proc.getHostBpm(), 1) + " BPM" : String();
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
            auto xr = ejectRect().toFloat();
            g.setColour (isMouseOverEject ? T.acc : T.textDim);
            const float k = 4.0f;
            g.drawLine (xr.getCentreX() - k, xr.getCentreY() - k, xr.getCentreX() + k, xr.getCentreY() + k, 1.6f);
            g.drawLine (xr.getCentreX() + k, xr.getCentreY() - k, xr.getCentreX() - k, xr.getCentreY() + k, 1.6f);
            g.setColour (readTimer > 0 ? T.acc : T.textDim);
            g.drawText (info, row.withTrimmedRight (24.0f), Justification::centredRight, true);
        }
        else
            g.drawText (info, row, Justification::centredRight, true);
    }

    // Slice
    drawCard (g, sliceR, "SLICE", T, lnf);
    g.setColour (T.textDim);
    g.setFont (lnf.F (9.5f));
    g.drawText ("MODE", sliceR.getX() + 14, sliceR.getY() + 14, 120, 12, Justification::centredLeft, false);
    g.drawText ("BARS", sliceR.getX() + 14, sliceR.getY() + 66, 120, 12, Justification::centredLeft, false);
    g.drawText ("SLICES", sliceR.getX() + 184, sliceR.getY() + 66, 120, 12, Justification::centredLeft, false);

    // Pads und Panel
    drawCard (g, padsR, "PADS", T, lnf);
    drawCard (g, panelR, "PAD " + String (selectedPad() + 1), T, lnf);
    paintPadPanel (g);

    // Effekte
    drawCard (g, delayR, "DELAY", T, lnf);
    drawCard (g, roomR, "ROOM", T, lnf);
    drawCard (g, outR, "OUT", T, lnf);
    {
        g.setColour (T.textDim);
        g.setFont (lnf.F (9.5f));
        g.drawText ("SEND OF EACH PAD: PAD PANEL", delayR.getX() + 140, delayR.getY() + 18, 220, 22, Justification::centredRight, false);
        g.drawText ("SEND OF EACH PAD: PAD PANEL", roomR.getX() + 140, roomR.getY() + 18, 220, 22, Justification::centredRight, false);
    }

    // Sequencer
    drawCard (g, seqR, "SEQUENCER", T, lnf, true);
    {
        g.setColour (T.textDim);
        g.setFont (lnf.F (9.5f));
        auto lab = [&] (const char* t, const Component& c, int w) { g.drawText (t, c.getX() - w - 6, c.getY(), w, c.getHeight(), Justification::centredRight, false); };
        lab ("RATE", ratePop, 32); lab ("STEPS", lenBox, 44); lab ("DRAG LENGTH", xBarsPop, 90);
    }

    // Ausgangsmeter
    {
        auto m = Rectangle<float> ((float) outR.getX() + 34.0f, (float) outR.getY() + 120.0f, (float) outR.getWidth() - 62.0f, 92.0f);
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
