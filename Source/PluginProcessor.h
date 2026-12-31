#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <memory>
#include "Slicer.h"
#include "Effects.h"
#include "Sequencer.h"
#include "LoopInfo.h"

#include "KeyRange.h"

namespace ChopperIds
{
    constexpr int numPads = 16;
    // Pad 1 liegt auf keyRange.note() (Standard C1), alle anderen Noten wandern mit
    inline juce::String ch (int i, const char* what) { return "c" + juce::String (i + 1) + "_" + what; }

    struct DelayPreset { const char* name; int time; float fb, tone, ret; bool pp; };
    struct RoomPreset  { const char* name; float size, decay, tone, ret; };
    // Zeit-Index: 0 1/16, 1 1/8, 2 1/8D, 3 1/4, 4 1/4D, 5 1/2, 6 1/8T, 7 1/4T
    inline const std::array<DelayPreset, 5>& delayPresets()
    {
        static const std::array<DelayPreset, 5> p { {
            { "CLEAN", 2, 30.0f,  0.0f,  -8.0f, false },
            { "SLAP",  0, 10.0f,  0.6f, -10.0f, false },
            { "TAPE",  1, 55.0f, -0.35f, -8.0f, false },
            { "DUB",   4, 75.0f, -0.7f,  -6.0f, true },
            { "THROW", 3, 95.0f, -0.85f, -4.0f, true } } };
        return p;
    }
    inline const std::array<RoomPreset, 5>& roomPresets()
    {
        static const std::array<RoomPreset, 5> p { {
            { "TIGHT",  0.10f, 0.10f,  0.0f, -12.0f },
            { "BOOTH",  0.30f, 0.30f,  0.0f, -12.0f },
            { "STUDIO", 0.50f, 0.50f, -0.3f, -12.0f },
            { "GARAGE", 0.55f, 0.75f,  0.5f, -12.0f },
            { "WIDE",   0.85f, 0.60f, -0.5f, -12.0f } } };
        return p;
    }
    inline juce::String patId (int i, const char* what) { return "p" + juce::String (i + 1) + "_" + what; }
    inline juce::StringArray rateNames()  { return { "1/2", "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32", "1/32T" }; }
    inline juce::StringArray orderNames() { return { "FORWARD", "REVERSE", "PING-PONG", "RANDOM" }; }
    inline juce::StringArray kickNames()  { juce::StringArray a; for (int i = 0; i < cq::kKickPatterns; ++i) a.add (cq::kickPattern (i).name); return a; }
    inline juce::StringArray delayTimeNames() { return { "1/16", "1/8", "1/8D", "1/4", "1/4D", "1/2", "1/8T", "1/4T" }; }
    inline double delayTimeBeats (int i)
    {
        static const double b[8] = { 0.25, 0.5, 0.75, 1.0, 1.5, 2.0, 1.0 / 3.0, 2.0 / 3.0 };
        return b[juce::jlimit (0, 7, i)];
    }
}

// Unveraenderliche Momentaufnahme von Sample und Slices (wird bei jeder Aenderung ersetzt)
struct SampleData
{
    std::shared_ptr<const juce::AudioBuffer<float>> audio;   // immer stereo
    double sampleRate = 44100.0;
    juce::String name, path;                                  // path = Originaldatei
    juce::String storedName;                                  // Name der Kopie im Projekt-Ordner
    std::vector<int> slices;                                  // Startpunkte, aufsteigend, erster = 0
    std::vector<int> inactive;                                // Marker ueber dem 16er-Limit (grau)
    std::vector<int> locked, removed, moved;                  // Handarbeit im Transient-Mode
    bool isLocked (int pos) const { return std::find (locked.begin(), locked.end(), pos) != locked.end(); }
    std::array<int, ChopperIds::numPads> padSlice {};            // Slice je Pad, -1 = leer
    int length() const { return audio ? audio->getNumSamples() : 0; }
    // Slice fuer einen Step. Hat der Loop weniger Slices, geht es vorne weiter statt stumm zu bleiben
    int sliceFor (int pad) const
    {
        const int s = padSlice[(size_t) pad];
        return s >= 0 || slices.empty() ? s : pad % (int) slices.size();
    }
    int sliceStart (int s) const { return slices[(size_t) s]; }
    int sliceEnd (int s) const { return s + 1 < (int) slices.size() ? slices[(size_t) s + 1] : length(); }
};

// Mixer-Snapshot: entweder ein eingebauter Groove (nur Fader, nach Position im Schlag)
// oder ein eigener Snapshot (alle 16 Kanaele plus Delay und Room)
struct ChopperSnapshot
{
    juce::String name;
    bool groove = false;
    std::array<float, 4> pattern {};                                   // dB auf 1, e, &, a
    std::array<std::array<float, 7>, ChopperIds::numPads> ch {};          // color, dly, rm, gain, vol, grp, pitch (echte Werte)
    std::array<float, 9> fx {};                                        // dl_time, dl_fb, dl_tone, dl_ret, dl_pp, rm_size, rm_decay, rm_tone, rm_ret
};

class ChopperProcessor : public juce::AudioProcessor, private juce::Timer,
                      private juce::AudioProcessorValueTreeState::Listener
{
public:
    ChopperProcessor();
    ~ChopperProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "CHOPPER"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    KeyRange keyRange;
    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    // Sample und Slices (Message-Thread)
    // guessBars: Taktzahl erkennen und BARS setzen. frames > 0: genau so viele Samples nehmen (Projekt laden)
    bool loadFile (const juce::File& f, bool guessBars = false, int frames = 0);
    juce::File loadedSource() const;
    void swapLastLoop();                                          // A / B: zwischen den letzten zwei Loops
    bool canSwapLoop() const { return lastData != nullptr; }
    bool isRunning() const { return hostPlaying.load() || uiPlay.load(); }
    // Loop im Originaltempo vorhoeren, ohne ihn zu laden
    bool previewLoop (const juce::File& f);
    void stopLoopPreview();
    juce::File previewSource() const { return previewFile; }
    void unloadSample();                                          // Sample-Slot leeren
    void initAll();                                               // alles auf Anfang, ohne Sample
    std::shared_ptr<const SampleData> getData() const;
    void setSlices (std::vector<int> starts, bool keepPadMap);   // manuelle Marker
    void assignSliceToPad (int slice, int pad);
    void reslice();                                               // nach Mode / Sensitivity / Slices / Snap

    // Marker von Hand (Transient: gesetzte und verschobene Marker werden gesperrt; Grid: direkt)
    bool isTransientMode() const { return pMode->load() < 0.5f; }
    void addMarker (int pos, bool zeroCross);
    void moveMarker (int from, int to, bool zeroCross);
    void deleteMarker (int pos);
    void setMarkerLocked (int pos, bool lock);
    void unlockAllMarkers();
    void lockAllMarkers();
    void resetMarkers();                                          // alles zurueck auf automatisch
    double getLoopBpm() const;
    double getHostBpm() const { return hostBpm.load(); }
    void setHostBpm (double b) { hostBpm.store (b); hostTempo.store (b > 20.0); }

    // Spielen aus der Oberflaeche
    void triggerPad (int pad, float velocity = 1.0f);
    void releasePad (int pad);                                    // Maus losgelassen: Note-Off (GATE)
    void previewSlice (int slice);
    void stopPreview();                                           // Vorhoeren beim Loslassen beenden

    // Export fuer Drag-and-Drop
    juce::File exportSlice (int slice);
    juce::File exportTake();     // die letzten Takte aus dem Mitschnitt
    bool hasTake() const { return takeWritten.load() > 0; }
    void setOfflineBpm (double bpm) { forcedBpm.store (bpm); }

    // Sequencer. Patterns liegen als atomare Steps, damit Oberflaeche und Audio-Thread sich nie blockieren
    int kickNote() const { return 35 + keyRange.shift(); }        // B0 spielt die Kick
    int patFirstNote() const { return 52 + keyRange.shift(); }    // E2..G2 = Pattern A..D
    cq::Cell getCell (int pat, int pad, int step) const { return cq::Cell::unpack (seqSteps[(size_t) pat][(size_t) (pad * cq::kSteps + step)].load()); }
    void setCell (int pat, int pad, int step, const cq::Cell& c);
    bool isMono() const { return pMono != nullptr && pMono->load() < 0.5f; }
    void previewPad (int pad) { previewStopRequest.store (false); previewStepRequest.store (pad); }
    int usedPads() const;                       // Pads mit Slice
    // Spuren (wie OXI ONE): Wert pro Step und eigene Laenge
    int getLane (int pat, int lane, int step) const { return seqLanes[(size_t) pat][(size_t) (lane * cq::kSteps + step)].load(); }
    int getLaneLen (int pat, int lane) const { return seqLanes[(size_t) pat][(size_t) (cq::kLanes * cq::kSteps + lane)].load(); }
    void setLane (int pat, int lane, int step, int value);
    void setLaneLen (int pat, int lane, int len);
    void resetLane (int pat, int lane);
    std::array<std::atomic<int>, cq::kLanes> shownLaneStep {};
    cq::Pattern getPattern (int pat) const;
    int currentPattern() const { return juce::jlimit (0, cq::kPatterns - 1, juce::roundToInt (pSeqPat->load())); }
    void pushPatternUndo();                     // vor jeder Aenderung von Hand
    void undoPattern();
    bool canUndoPattern() const { return ! patUndo.empty(); }
    void originalPattern (int pat);             // Loop auf 16 Steps, RATE passend zu BARS
    void randomPattern (int pat);               // RANDOM mit DENSITY
    void randomRow (int pat, int pad);          // Wuerfel einer Zeile
    void clearRow (int pat, int pad);
    void clearPattern (int pat);
    bool splitSlice (int slice, int parts);     // SPLIT: Slice in 2 oder 4 Teile
    void copyPattern (int from, int to);
    void setPlay (bool b) { uiPlay.store (b); }
    bool isPlayOn() const { return uiPlay.load(); }
    bool isHostPlaying() const { return hostPlaying.load(); }
    bool hasHostTempo() const { return hostTempo.load(); }
    juce::File exportSequence (bool withKick);  // Sequenz offline durch Mixer und Effekte
    juce::File exportSequenceMidi();
    std::atomic<int> shownStep { -1 }, shownKick { -1 }, patVersion { 0 }, kickHits { 0 };

    // Snapshots (Message-Thread, ausser recall per MIDI-Note)
    int snapFirstNote() const { return 60 + keyRange.shift(); }   // C3
    using SnapList = std::vector<ChopperSnapshot>;
    std::shared_ptr<const SnapList> getSnapshots() const;
    void reloadSnapshots();
    bool saveSnapshot (const juce::String& name);
    void deleteSnapshot (const juce::String& name);
    void recallSnapshot (int index);
    bool canUndoSnapshot() const { return haveUndo.load(); }
    void undoSnapshot();
    static juce::File snapshotDir();
    std::atomic<int> currentSnap { -1 };
    std::atomic<bool> snapEdited { false };
    juce::String currentSnapName;

    // Anzeige
    std::array<std::atomic<int>, ChopperIds::numPads> padHits {};
    std::atomic<float> outPeakL { 0.0f }, outPeakR { 0.0f };
    std::atomic<int> dataVersion { 0 };

    // Zustand der Oberflaeche (wird im Projekt gespeichert)
    int uiBank = 0, uiDelayPreset = 0, uiRoomPreset = 2, uiSelectedPad = 0;
    bool uiBrowser = false;   // Loop-Ordner aufgeklappt
    bool uiFoldTail = true;   // WAV-Export: Effekt-Fahnen an den Loop-Anfang falten

private:
    void timerCallback() override;
    void parameterChanged (const juce::String& id, float value) override;
    void applySnapshot (const ChopperSnapshot& s, int index, const SampleData* d);
    static void setReal (juce::RangedAudioParameter* p, float v) { p->setValueNotifyingHost (p->convertTo0to1 (v)); }
    static float getReal (juce::RangedAudioParameter* p) { return p->convertFrom0to1 (p->getValue()); }
    void publishSnapshots (std::shared_ptr<const SnapList> l);

    struct GestureWatch : juce::AudioProcessorParameter::Listener
    {
        std::unique_ptr<std::atomic<bool>[]> on;
        void parameterValueChanged (int, float) override {}
        void parameterGestureChanged (int i, bool s) override { on[(size_t) i].store (s); }
    } gestures;
    bool inGesture (juce::RangedAudioParameter* p) const { return gestures.on[(size_t) p->getParameterIndex()].load(); }
    std::array<std::array<juce::RangedAudioParameter*, 7>, ChopperIds::numPads> chParam {};
    std::array<juce::RangedAudioParameter*, 9> fxParam {};
    juce::RangedAudioParameter *linkParam = nullptr, *depthParam = nullptr;
    mutable juce::SpinLock snapsLock;
    std::shared_ptr<const SnapList> snaps, snapsAudio;
    std::vector<std::shared_ptr<const SnapList>> snapsKeep;   // nie auf dem Audio-Thread freigeben
    std::array<float, ChopperIds::numPads> curTarget {};
    std::atomic<float> appliedDepth { 1.0f };
    std::array<float, ChopperIds::numPads * 7 + 9> undoVals {};
    std::atomic<bool> haveUndo { false };
    void publish (std::shared_ptr<SampleData> d);
    Slicer::Settings currentSettings() const;
    void rebuild (std::shared_ptr<SampleData> d, bool keepPads);  // Slices aus Analyse + Handarbeit
    int snapZc (const SampleData& d, int pos) const;
    static juce::File cacheDir();

    struct Voice
    {
        bool active = false, stopping = false, preview = false;
        int note = -1;   // ausloesende MIDI-Note (fuer GATE), -1 = Oberflaeche
        int chan = 0, slice = 0, start = 0, end = 0;
        double pos = 0.0, step = 1.0;
        int dir = 1;          // 1 = vorwaerts, -1 = rueckwaerts (BOUNCE)
        float gain = 1.0f, fade = 1.0f, fadeStep = 0.0f;
        int age = 0;
        double life = -1.0;   // Restlaenge in Samples (Sequencer), < 0 = unbegrenzt
        float pitch = 0.0f;   // Halbtoene aus dem Step
        int fadeMode = 0;     // (1.x) FADE
        double total = -1.0;
        float attLen = 0.0f, decLen = 0.0f;
        float cutMul = 1.0f, s1L = 0.0f, s2L = 0.0f, s1R = 0.0f, s2R = 0.0f;   // FILTER-Spur des Schlags (Faktor auf CUTOFF)   // ATTACK und DECAY des Pads in Samples, decLen 0 = ganze Slice
    };
    Voice* startVoice (int chan, int slice, float velocity, const SampleData& d);
    // Velocity in Lautstaerke: 127 = 0 dB, 64 = -10 dB, 1 = -20 dB (bleibt auch tief noch hoerbar)
    static float velGain (float v) { return juce::Decibels::decibelsToGain (-20.0f * (1.0f - juce::jlimit (0.0f, 1.0f, v))); }
    void renderVoices (const SampleData& d, int offset, int n);

    // A / B und Vorhoeren
    std::shared_ptr<SampleData> lastData;
    Slicer::Analysis lastAnalysis;
    int lastBars = 0;
    void followOriginals (const std::array<bool, cq::kPatterns>& wasOriginal);
    std::array<bool, cq::kPatterns> originalFlags() const;
    static juce::String ensureStored (const SampleData& d);
    struct LoopPlayer { juce::AudioBuffer<float> audio; double rate = 44100.0; };
    juce::SpinLock loopLock;
    std::shared_ptr<LoopPlayer> loopNext, loopNow;   // Next: Message-Thread, Now: Audio-Thread
    std::vector<std::shared_ptr<LoopPlayer>> loopKeep;
    juce::File previewFile;
    double loopPos = 0.0;
    float loopGain = 0.0f;
    void renderLoopPreview (float* l, float* r, int n);

    // Sequencer
    std::array<std::array<std::atomic<std::uint32_t>, cq::kCells>, cq::kPatterns> seqSteps {};
    std::array<std::array<std::atomic<int>, cq::kLanes * cq::kSteps + cq::kLanes>, cq::kPatterns> seqLanes {};   // Werte, dann Laengen
    std::array<std::array<std::atomic<float>*, 2>, cq::kPatterns> pPat {};   // rate, len
    std::vector<std::array<cq::Pattern, cq::kPatterns>> patUndo;
    bool patFresh = true;                       // Patterns noch unberuehrt: folgen den Slices
    int patSeenVersion = -1, patSeenBars = -1;
    std::uint32_t chopSeed = 0x2f6e2b1u;
    void storePattern (int pat, const cq::Pattern& p);
    cq::Pattern loopAsPattern() const;
    void seedPatterns();
    cq::Config seqConfig (int pat, cq::Pattern& buffer) const;
    std::vector<cq::Hit> hits;
    std::atomic<bool> uiPlay { false }, hostPlaying { false }, hostTempo { false };
    double freeBeat = 0.0, expectedBeat = 0.0;
    bool wasRunning = false, wasHost = false;
    int heldPat = -1;                           // KEYS: gehaltene Pattern-Taste
    cq::KickSynth kick;
    juce::AudioBuffer<float> kickBuf;
    float lastKick = 0.0f;

    static constexpr int maxVoices = 32;
    std::array<Voice, maxVoices> voices;

    // Sample-Austausch zwischen Threads
    mutable juce::SpinLock dataLock;
    std::shared_ptr<SampleData> data;               // Message-Thread-Sicht
    std::shared_ptr<const SampleData> audioData;    // nur Audio-Thread
    std::vector<std::shared_ptr<const SampleData>> graveyard;
    juce::SpinLock graveLock;
    Slicer::Analysis analysis;
    Slicer::Settings lastSettings;
    bool haveSettings = false;

    // Pads aus der Oberflaeche
    juce::SpinLock uiMidiLock;
    juce::MidiBuffer uiMidi;
    std::atomic<int> previewRequest { -1 }, previewStepRequest { -1 };
    std::atomic<bool> previewStopRequest { false };

    // Mixer und Effekte
    double sr = 44100.0;
    juce::AudioBuffer<float> chanBuf, dlyBus, rmBus;
    std::array<ChopperFx::DjFilter, ChopperIds::numPads> color;
    std::array<float, ChopperIds::numPads> lastGain {}, lastDly {}, lastRm {};
    std::array<int, ChopperIds::numPads> idle {};
    ChopperFx::TapeDelay delay;
    ChopperFx::Room room;
    ChopperFx::Clipper clipper;
    float lastDlRet = 0.0f, lastRmRet = 0.0f, lastOut = 1.0f;
    std::atomic<double> hostBpm { 120.0 }, forcedBpm { 0.0 };

    // Mitschnitt fuer DRAG TAKE: Ringpuffer des Ausgangs plus Takt-Positionen
    juce::AudioBuffer<float> take;
    std::atomic<juce::int64> takeWritten { 0 };          // Samples insgesamt geschrieben
    struct TakeMark { juce::int64 pos; double ppq; double bpm; double barQ; };
    static constexpr int numMarks = 8192;
    std::array<TakeMark, numMarks> marks {};
    std::atomic<int> marksWritten { 0 };
    juce::AudioBuffer<float> dryBuf;

    juce::AudioFormatManager formats;

    struct ChanParams { std::atomic<float>* color; std::atomic<float>* dly; std::atomic<float>* rm;
                        std::atomic<float>* gain; std::atomic<float>* vol; std::atomic<float>* grp; std::atomic<float>* pitch;
                        std::atomic<float>* pan; std::atomic<float>* att; std::atomic<float>* dec; std::atomic<float>* rev; };
    std::array<ChanParams, ChopperIds::numPads> cp {};
    std::atomic<float> *pTrOn, *pTrAtt, *pTrSus, *pDlTime, *pDlFb, *pDlTone, *pDlRet, *pDlPp,
                       *pDlAll = nullptr, *pRmAll = nullptr, *pRmSize, *pRmDecay, *pRmTone, *pRmRet, *pClOn, *pClHard, *pClDrive, *pClMix, *pOut, *pVel, *pGate, *pBounce, *pMono = nullptr,
                       *pMode, *pSens, *pBars, *pSlices, *pSnap,
                       *pSeqOn, *pSeqTrig, *pSeqPat, *pSwing, *pOrder, *pChopAmt, *pChopDens, *pFCut = nullptr, *pFRes = nullptr, *pFEnv = nullptr, *pFDec = nullptr, *pXBars, *pBpm,
                       *pKickOn, *pKickPat, *pKickTune, *pKickDecay, *pKickPunch, *pKickClick, *pKickGhost, *pKickFill, *pKickLvl;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChopperProcessor)
};
