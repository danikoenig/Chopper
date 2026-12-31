#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "Look.h"
#include "LoopBrowser.h"

class ChopperEditor;

// Drehregler oder Fader mit Label und Wert, an einen Parameter gebunden (umbindbar fuer Bank A/B)
class ParamKnob : public juce::Component
{
public:
    ParamKnob (ChopperEditor& e, const juce::String& label, bool showText, bool ring, bool fader = false);
    bool side = false;   // Label und Wert rechts neben dem Knopf
    void bind (juce::RangedAudioParameter* p);
    void paint (juce::Graphics&) override;
    void resized() override;
    juce::Slider slider;
private:
    ChopperEditor& ed;
    juce::String label;
    bool showText, fader;
    juce::RangedAudioParameter* param = nullptr;
    std::unique_ptr<juce::SliderParameterAttachment> att;
};

// LED-Schalter mit Text
class LedButton : public juce::Component
{
public:
    LedButton (ChopperEditor& e, juce::RangedAudioParameter* p, const juce::String& label);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
private:
    ChopperEditor& ed;
    juce::RangedAudioParameter* param;
    juce::String label;
    std::unique_ptr<juce::ParameterAttachment> att;
    bool on = false;
};

// Reihe aus Buttons fuer einen Auswahl-Parameter
class Segmented : public juce::Component
{
public:
    Segmented (juce::RangedAudioParameter* p, juce::StringArray labels);
    void setTooltip (const juce::String& t) { for (auto* b : buttons) b->setTooltip (t); }
    void resized() override;
private:
    void update (int idx);
    juce::RangedAudioParameter* param;
    juce::OwnedArray<juce::TextButton> buttons;
    std::unique_ptr<juce::ParameterAttachment> att;
};

// Wellenform mit Markern, zoombar (Mausrad), Marker sperrbar (wie ReCycle)
class WaveView : public juce::Component
{
public:
    explicit WaveView (ChopperEditor& e);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseMagnify (const juce::MouseEvent&, float scale) override;
    void refresh();
    void zoomAll();
private:
    struct Mk { int pos; bool active, locked; };
    double xToPos (float x) const;
    int xToSample (float x) const;
    float sampleToX (double s) const;
    int markerAt (juce::Point<float> p) const; // Index in mk, -1 = keiner; trifft Linie und Nummern-Schild
    float tabWidth (int num, bool locked) const;
    bool nearMarker (float x, float px) const;
    int sliceAt (int sample) const;
    void rebuildMarks();
    void zoomAround (float x, double factor);
    void scrollBy (double samples);
    void clampView();
    juce::Rectangle<float> overviewBar() const;
    bool zoomed() const;
    void showMarkerMenu (int index);
    void showViewMenu (float x);
    ChopperEditor& ed;
    std::shared_ptr<const SampleData> data;
    std::vector<Mk> mk;
    std::vector<float> peaks;   // min/max je Pixelspalte
    int peaksW = 0, version = -1;
    double peaksStart = -1.0, peaksLen = -1.0;
    double viewStart = 0.0, viewLen = 0.0;   // sichtbarer Ausschnitt in Samples
    int dragMarker = -1, pressSlice = -1, dragOrigPos = 0;
    bool draggingSlice = false, draggingOverview = false, freeDrag = false, dragOut = false, previewing = false;
    static constexpr float laneH = 20.0f, tabH = 16.0f;   // Marker-Leiste oben: Klick setzt einen Marker
    bool lockHit (int index, juce::Point<float> p) const;   // Klick aufs Schloss im Schild
    double overviewGrab = 0.0;
    const void* audioId = nullptr;
};

// Zieht eine Datei (WAV oder MIDI) aus dem Plugin in die DAW
class DragExportButton : public juce::TextButton
{
public:
    DragExportButton (const juce::String& name, std::function<juce::File()> make) : juce::TextButton (name), makeFile (std::move (make)) {}
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override { started = false; juce::TextButton::mouseUp (e); }
private:
    std::function<juce::File()> makeFile;
    bool started = false;
};

// Combo-artiger Button, oeffnet ein Pop-up
class PopButton : public juce::Button
{
public:
    PopButton() : juce::Button ("") {}
    void paintButton (juce::Graphics&, bool, bool) override;
};

// Auswahl-Parameter als Pop-up
class ChoicePop : public PopButton
{
public:
    ChoicePop() = default;
    void bind (juce::RangedAudioParameter* p, juce::StringArray names, juce::LookAndFeel* lf);
private:
    juce::RangedAudioParameter* param = nullptr;
    juce::StringArray names;
    std::unique_ptr<juce::ParameterAttachment> att;
};

// Farbe eines Pads: vier Gruppen wie bei einer Drum Machine (1-4, 5-8, 9-12, 13-16)
juce::Colour sliceColour (int slice);
juce::Colour padColour (const ChopperColours::Theme& T, int pad, int slice = -1);

// 16 Pads, oben links 1. Klick spielt und waehlt, Ziehen holt die Slice als WAV, Slice aus dem Display hier ablegen
class PadGrid : public juce::Component, public juce::DragAndDropTarget
{
public:
    explicit PadGrid (ChopperEditor& e) : ed (e) {}
    ~PadGrid() override { release(); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    bool isInterestedInDragSource (const SourceDetails& d) override { return d.description.toString().startsWith ("slice:"); }
    void itemDragMove (const SourceDetails& d) override { const int p = padAt (d.localPosition); if (p != hoverPad) { hoverPad = p; repaint(); } }
    void itemDragExit (const SourceDetails&) override { hoverPad = -1; repaint(); }
    void itemDropped (const SourceDetails& d) override;
    juce::Rectangle<float> padRect (int pad) const;
    int padAt (juce::Point<int> p) const;
    std::array<float, 16> glow {};
    std::array<int, 16> lastHits {};
private:
    void release();
    ChopperEditor& ed;
    int pressPad = -1, hoverPad = -1, heldPad = -1;   // heldPad: Note-Off steht aus
    bool dragged = false;
};

// Das Grid: Zeilen = Pads, Spalten = Steps. Je nach Modus setzt ein Klick Schlaege oder aendert Velocity, Chance, Ratchet
class StepGrid : public juce::Component
{
public:
    explicit StepGrid (ChopperEditor& e) : ed (e) {}
    enum Mode { kSteps = 0, kVelocity, kGate, kChance, kRatchet, kFilter, kPitch };
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { hoverRow = -1; repaint(); }
    int mode = kSteps;
    static constexpr int labelW = 132;
    juce::Rectangle<float> cellRect (int pad, int step) const;
    float rowH() const { return (float) getHeight() / 16.0f; }
private:
    int rowAt (float y) const { return juce::jlimit (0, 15, (int) (y / rowH())); }
    int stepAt (float x) const;
    juce::Rectangle<float> diceRect (int pad) const;
    // Spalten-Editor (wie beim OXI ONE): eine Spalte pro Step, unten wenig, oben viel
    void paintLane (juce::Graphics&);
    void laneSet (int step, float y, bool add);
    float laneValue (int v) const;
    void clearColumnForMono (int pat, int pad, int st);
    juce::String laneText (int v) const;
    juce::Rectangle<float> lenButton (bool plus) const;
    float valueAtY (float y) const { return juce::jlimit (0.0f, 1.0f, 1.0f - (y - 4.0f) / ((float) getHeight() - 8.0f)); }
    int lastLaneStep = -1;
    float lastLaneY = 0.0f;
    bool laneAdding = false;
    ChopperEditor& ed;
    int dragPad = -1, dragStep = -1, startVal = 0, hoverRow = -1;
    bool paintOn = false, painting = false, editing = false;
    std::vector<int> touched;
};

class MenuButton : public juce::Button
{
public:
    MenuButton() : juce::Button ("Settings") {}
    void paintButton (juce::Graphics&, bool, bool) override;
};

class ChopperEditor : public juce::AudioProcessorEditor,
                   public juce::DragAndDropContainer,
                   public juce::FileDragAndDropTarget,
                   private juce::Timer
{
public:
    explicit ChopperEditor (ChopperProcessor&);
    ~ChopperEditor() override;
    void resized() override;
    void paint (juce::Graphics& g) override { g.fillAll (T().bgBottom); }

    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int, int) override;

    ChopperProcessor& proc;
    ChopperLook lnf;
    const ChopperColours::Theme& T() const { return lnf.theme(); }
    juce::RangedAudioParameter* P (const juce::String& id) { return proc.apvts.getParameter (id); }

    void readout (const juce::String& name, const juce::String& value);
    void selectPad (int pad);          // Pad waehlen: Panel, Display und Grid folgen
    int selectedPad() const { return juce::jlimit (0, 15, proc.uiSelectedPad); }
    void selectSlice (int slice);
    int selectedSlice() const;
    void openFileChooser();
    void refreshAll();
    void showGridMode (int m) { setGridMode (m); }

    static constexpr int W = 1640, H = 990, browserW = 300;

private:
    struct Content : juce::Component
    {
        explicit Content (ChopperEditor& e) : ed (e) {}
        void paint (juce::Graphics& g) override { ed.paintContent (g); }
        void mouseDown (const juce::MouseEvent&) override;
        void mouseMove (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override;
        ChopperEditor& ed;
    };
    void paintContent (juce::Graphics&);
    void paintPadPanel (juce::Graphics&);
    void timerCallback() override;
    void applyTheme (int idx);
    void showSettings();
    void showPresetMenu (bool delay);
    void applyDelayPreset (int i);
    void applyRoomPreset (int i);
    void setParam (const juce::String& id, float value);
    juce::Rectangle<int> ejectRect() const;
    bool isMouseOverEject = false;
    void layout();
    void bindPadPanel();

    Content content { *this };
    int themeIdx = -1;
    int lastKeyBase = -1;

    MenuButton menuBtn;
    WaveView wave { *this };
    std::unique_ptr<Segmented> modeSeg, barsSeg, slicesSeg;
    std::unique_ptr<ParamKnob> sensKnob;
    std::unique_ptr<LedButton> snapLed, gateLed, bounceLed;
    std::unique_ptr<Segmented> voicesSeg;
    DragExportButton dragSlice, dragTake;
    juce::TextButton split2 { "SPLIT 2" }, split4 { "SPLIT 4" };

    // Pads und Pad-Panel
    PadGrid pads { *this };
    std::unique_ptr<ParamKnob> pPitch, pLevel, pPan, pFilter, pAttack, pDecay, pDelay, pRoom;
    juce::TextButton revBtn { "REVERSE" };
    ChoicePop chokePop;
    std::unique_ptr<juce::ParameterAttachment> revAtt;
    int boundPad = -1;
    float panelSig = -1.0f;

    // Effekte und Ausgang
    std::unique_ptr<ParamKnob> fCut, fRes, fEnv, fDec, dlTime, dlFb, dlTone, dlAll, rmAll, dlRet, rmSize, rmDecay, rmTone, rmRet, clDrive, outGain;
    PopButton dlPreset, rmPreset;

    // Loop-Ordner
    void showBrowser (bool open);
    int fullW() const { return W + (proc.uiBrowser ? browserW : 0); }
    juce::TextButton browseBtn { "LOOPS" };
    std::unique_ptr<LoopBrowser> browser;

    // Sequencer
    void setPattern (int p);
    void updateSequencer();
    void showPatternMenu (int p);
    void setGridMode (int m);
    StepGrid grid { *this };
    juce::OwnedArray<juce::TextButton> modeBtns;
    juce::TextButton playBtn { "PLAY" }, origBtn { "ORIGINAL" }, randBtn { "RANDOM" }, clearBtn { "CLEAR" }, patUndoBtn { "UNDO" };
    struct PatButton : juce::TextButton
    {
        std::function<void()> onMenu;
        void mouseDown (const juce::MouseEvent& e) override { if (e.mods.isPopupMenu()) { if (onMenu) onMenu(); } else juce::TextButton::mouseDown (e); }
    };
    juce::OwnedArray<PatButton> patBtns;
    std::unique_ptr<ParamKnob> densKnob, swingKnob, tempoKnob;
    ChoicePop ratePop, xBarsPop;
    juce::ComboBox lenBox;
    std::unique_ptr<juce::ComboBoxParameterAttachment> lenAtt;
    DragExportButton dragSeq, dragSeqMidi;
    int shownPat = -1, shownPatVersion = -1, shownSeqStep = -2;

    juce::String readName, readValue;
    int readTimer = 0;
    int lastVersion = -1;
    int selSlice = 0;
    float meterL = 0.0f, meterR = 0.0f;
    std::unique_ptr<juce::FileChooser> chooser;

    friend class WaveView;
    friend class PadGrid;
    friend class StepGrid;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChopperEditor)
};
