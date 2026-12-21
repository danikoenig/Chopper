#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;
using namespace ChopperIds;

//==============================================================================
AudioProcessorValueTreeState::ParameterLayout ChopperProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    auto pct = [] (float v, int) { return String (roundToInt (v * 100.0f)) + " %"; };
    auto bip = [] (float v, int) { return v > 0.005f ? "+" + String (roundToInt (v * 100.0f)) : String (roundToInt (v * 100.0f)); };
    auto dbStr = [] (float v, int) { return v <= -59.9f ? String ("-inf dB") : String (v, 1) + " dB"; };
    auto pid = [] (const String& id) { return ParameterID { id, 1 }; };

    // Slicing
    l.add (std::make_unique<AudioParameterChoice> (pid ("mode"), "Slice Mode", StringArray { "Transient", "Grid" }, 0));
    l.add (std::make_unique<AudioParameterFloat> (pid ("sens"), "Sensitivity", NormalisableRange<float> (0.0f, 1.0f), 0.5f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    l.add (std::make_unique<AudioParameterChoice> (pid ("bars"), "Loop Bars", StringArray { "1", "2", "4", "8" }, 2));
    l.add (std::make_unique<AudioParameterChoice> (pid ("slices"), "Grid Slices", StringArray { "4", "8", "16" }, 2));
    l.add (std::make_unique<AudioParameterBool> (pid ("snap"), "Snap to Transient", true));

    // Mixer
    // Pitch: +-12 Halbtoene, in der Mitte besonders fein (quadratisch), Drehung ueber den ganzen Weg
    NormalisableRange<float> pitchRange (-12.0f, 12.0f,
        [] (float, float, float p) { const float x = p * 2.0f - 1.0f; return 12.0f * x * std::abs (x); },
        [] (float, float, float v) { const float x = std::sqrt (std::abs (v) / 12.0f); return ((v < 0.0f ? -x : x) + 1.0f) * 0.5f; },
        [] (float, float, float v) { return jlimit (-12.0f, 12.0f, std::round (v * 100.0f) / 100.0f); });
    auto stStr = [] (float v, int) { return (v > 0.004f ? "+" : "") + String (v, 2) + " st"; };
    NormalisableRange<float> volRange (-60.0f, 6.0f);
    volRange.setSkewForCentre (-12.0f);
    for (int i = 0; i < numPads; ++i)
    {
        const String n = "Pad " + String (i + 1) + " ";
        l.add (std::make_unique<AudioParameterFloat> (pid (ch (i, "color")), n + "Color", NormalisableRange<float> (-1.0f, 1.0f), 0.0f,
                                                      AudioParameterFloatAttributes().withStringFromValueFunction (bip)));
        l.add (std::make_unique<AudioParameterFloat> (pid (ch (i, "dly")), n + "Delay Send", NormalisableRange<float> (0.0f, 1.0f), 0.0f,
                                                      AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
        l.add (std::make_unique<AudioParameterFloat> (pid (ch (i, "rm")), n + "Room Send", NormalisableRange<float> (0.0f, 1.0f), 0.0f,
                                                      AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
        l.add (std::make_unique<AudioParameterFloat> (pid (ch (i, "gain")), n + "Gain", NormalisableRange<float> (-24.0f, 12.0f), 0.0f,
                                                      AudioParameterFloatAttributes().withStringFromValueFunction (dbStr)));
        l.add (std::make_unique<AudioParameterFloat> (pid (ch (i, "vol")), n + "Fader", volRange, 0.0f,
                                                      AudioParameterFloatAttributes().withStringFromValueFunction (dbStr)));
        l.add (std::make_unique<AudioParameterFloat> (pid (ch (i, "pitch")), n + "Pitch", pitchRange, 0.0f,
                                                      AudioParameterFloatAttributes().withStringFromValueFunction (stStr)));
        l.add (std::make_unique<AudioParameterChoice> (pid (ch (i, "grp")), n + "Mute Group", StringArray { "Off", "1", "2", "3", "4" }, 0));
    }

    // Transient
    l.add (std::make_unique<AudioParameterBool> (pid ("tr_on"), "Transient On", true));
    l.add (std::make_unique<AudioParameterFloat> (pid ("tr_att"), "Attack", NormalisableRange<float> (-1.0f, 1.0f), 0.0f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction (bip)));
    l.add (std::make_unique<AudioParameterFloat> (pid ("tr_sus"), "Sustain", NormalisableRange<float> (-1.0f, 1.0f), 0.0f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction (bip)));
    // Delay
    l.add (std::make_unique<AudioParameterChoice> (pid ("dl_time"), "Delay Time", delayTimeNames(), 2));
    l.add (std::make_unique<AudioParameterFloat> (pid ("dl_fb"), "Delay Feedback", NormalisableRange<float> (0.0f, 110.0f), 30.0f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)) + " %"; })));
    l.add (std::make_unique<AudioParameterFloat> (pid ("dl_tone"), "Delay Tone", NormalisableRange<float> (-1.0f, 1.0f), 0.0f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction (bip)));
    l.add (std::make_unique<AudioParameterFloat> (pid ("dl_ret"), "Delay Return", NormalisableRange<float> (-60.0f, 6.0f), -8.0f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction (dbStr)));
    l.add (std::make_unique<AudioParameterBool> (pid ("dl_pp"), "Delay Ping-Pong", false));
    // Room
    l.add (std::make_unique<AudioParameterFloat> (pid ("rm_size"), "Room Size", NormalisableRange<float> (0.0f, 1.0f), 0.3f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    l.add (std::make_unique<AudioParameterFloat> (pid ("rm_decay"), "Room Decay", NormalisableRange<float> (0.0f, 1.0f), 0.3f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
                                                  { return String (0.15f * std::pow (2.0f / 0.15f, v), 2) + " s"; })));
    l.add (std::make_unique<AudioParameterFloat> (pid ("rm_tone"), "Room Tone", NormalisableRange<float> (-1.0f, 1.0f), 0.0f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction (bip)));
    l.add (std::make_unique<AudioParameterFloat> (pid ("rm_ret"), "Room Return", NormalisableRange<float> (-60.0f, 6.0f), -14.0f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction (dbStr)));
    // Clipper und Ausgang
    l.add (std::make_unique<AudioParameterBool> (pid ("cl_on"), "Clipper On", true));
    l.add (std::make_unique<AudioParameterBool> (pid ("cl_hard"), "Clipper Hard", false));
    l.add (std::make_unique<AudioParameterFloat> (pid ("cl_drive"), "Clipper Drive", NormalisableRange<float> (0.0f, 24.0f), 0.0f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return "+" + String (v, 1) + " dB"; })));
    l.add (std::make_unique<AudioParameterFloat> (pid ("cl_mix"), "Clipper Mix", NormalisableRange<float> (0.0f, 1.0f), 1.0f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    l.add (std::make_unique<AudioParameterFloat> (pid ("vel"), "Velocity Sensitivity", NormalisableRange<float> (0.0f, 1.0f), 1.0f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    l.add (std::make_unique<AudioParameterFloat> (pid ("out"), "Output", NormalisableRange<float> (-24.0f, 12.0f), 0.0f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction (dbStr)));
    l.add (std::make_unique<AudioParameterChoice> (pid ("theme"), "Theme", StringArray { "Init", "Light Gray", "Dark", "Colorblind" }, 0));
    // 1.2.0
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "link", 2 }, "Link A and B", false));
    struct MetaFloat : AudioParameterFloat   // DEPTH verstellt die Fader
    {
        using AudioParameterFloat::AudioParameterFloat;
        bool isMetaParameter() const override { return true; }
    };
    l.add (std::make_unique<MetaFloat> (ParameterID { "gr_depth", 2 }, "Snapshot Depth", NormalisableRange<float> (0.0f, 1.0f), 1.0f,
                                        AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    // 1.5.0: Slice spielt nur so lange wie die MIDI-Note (wie ReCycle / REX)
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "gate", 3 }, "Gate (Note Length)", true));
    // 1.4.0: BOUNCE - am Slice-Ende rueckwaerts weiterlaufen, solange die Note gehalten wird (wie der Alternating Loop des S950)
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bounce", 4 }, "Bounce (Alternating Loop)", false));
    return l;
}

//==============================================================================
ChopperProcessor::ChopperProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "CHOPPER", createLayout())
{
    formats.registerBasicFormats();
    for (auto& h : padHits) h.store (0);
    for (int i = 0; i < numPads; ++i)
        cp[(size_t) i] = { apvts.getRawParameterValue (ch (i, "color")), apvts.getRawParameterValue (ch (i, "dly")),
                           apvts.getRawParameterValue (ch (i, "rm")), apvts.getRawParameterValue (ch (i, "gain")),
                           apvts.getRawParameterValue (ch (i, "vol")), apvts.getRawParameterValue (ch (i, "grp")),
                           apvts.getRawParameterValue (ch (i, "pitch")) };
    auto P = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    pTrOn = P ("tr_on"); pTrAtt = P ("tr_att"); pTrSus = P ("tr_sus");
    pDlTime = P ("dl_time"); pDlFb = P ("dl_fb"); pDlTone = P ("dl_tone"); pDlRet = P ("dl_ret"); pDlPp = P ("dl_pp");
    pRmSize = P ("rm_size"); pRmDecay = P ("rm_decay"); pRmTone = P ("rm_tone"); pRmRet = P ("rm_ret");
    pClOn = P ("cl_on"); pClHard = P ("cl_hard"); pClDrive = P ("cl_drive"); pClMix = P ("cl_mix"); pVel = P ("vel"); pGate = P ("gate"); pBounce = P ("bounce"); pOut = P ("out");
    pMode = P ("mode"); pSens = P ("sens"); pBars = P ("bars"); pSlices = P ("slices"); pSnap = P ("snap");

    static const char* const cw[7] = { "color", "dly", "rm", "gain", "vol", "grp", "pitch" };
    static const char* const fw[9] = { "dl_time", "dl_fb", "dl_tone", "dl_ret", "dl_pp", "rm_size", "rm_decay", "rm_tone", "rm_ret" };
    for (int i = 0; i < numPads; ++i)
        for (int k = 0; k < 7; ++k)
        {
            chParam[(size_t) i][(size_t) k] = apvts.getParameter (ch (i, cw[k]));
            apvts.addParameterListener (ch (i, cw[k]), this);
        }
    for (int k = 0; k < 9; ++k) fxParam[(size_t) k] = apvts.getParameter (fw[k]);
    const int np = getParameters().size();
    gestures.on.reset (new std::atomic<bool>[(size_t) np]);
    for (int i = 0; i < np; ++i) gestures.on[(size_t) i].store (false);
    for (auto* prm : getParameters()) prm->addListener (&gestures);
    linkParam = apvts.getParameter ("link");
    depthParam = apvts.getParameter ("gr_depth");
    apvts.addParameterListener ("link", this);
    apvts.addParameterListener ("gr_depth", this);
    reloadSnapshots();
    startTimerHz (10);
}

ChopperProcessor::~ChopperProcessor()
{
    stopTimer();
    for (auto* prm : getParameters()) prm->removeListener (&gestures);
    apvts.removeParameterListener ("link", this);
    apvts.removeParameterListener ("gr_depth", this);
    static const char* const cw[7] = { "color", "dly", "rm", "gain", "vol", "grp", "pitch" };
    for (int i = 0; i < numPads; ++i)
        for (auto* w : cw) apvts.removeParameterListener (ch (i, w), this);
}

//==============================================================================
// LINK und Snapshots
namespace { thread_local int linkGuard = 0; struct Guard { Guard() { ++linkGuard; } ~Guard() { --linkGuard; } }; }

void ChopperProcessor::parameterChanged (const String& id, float value)
{
    if (linkGuard > 0) return;
    Guard g;
    if (id == "link")
    {
        if (value > 0.5f && inGesture (linkParam))   // Bank B uebernimmt Bank A (nur beim Einschalten von Hand)
            for (int i = 0; i < 8; ++i)
                for (int k = 0; k < 7; ++k)
                    chParam[(size_t) i + 8][(size_t) k]->setValueNotifyingHost (chParam[(size_t) i][(size_t) k]->getValue());
        return;
    }
    if (id == "gr_depth")
    {
        // DEPTH relativ anwenden: eigene Fader-Aenderungen bleiben erhalten
        if (currentSnap.load() < 0) return;
        const float delta = value - appliedDepth.load();
        for (int p = 0; p < numPads; ++p)
        {
            auto* v = chParam[(size_t) p][4];
            setReal (v, jlimit (-60.0f, 6.0f, getReal (v) + delta * curTarget[(size_t) p]));
        }
        appliedDepth.store (value);
        return;
    }
    // Kanal-Parameter: c<n>_<was>
    const int us = id.indexOfChar ('_');
    if (! id.startsWithChar ('c') || us < 2) return;
    const int c = id.substring (1, us).getIntValue() - 1;
    if (! isPositiveAndBelow (c, numPads)) return;
    snapEdited.store (true);
    if (linkParam->getValue() < 0.5f) return;
    int k = 0;
    while (k < 7 && chParam[(size_t) c][(size_t) k]->getParameterID() != id) ++k;
    if (k == 7) return;
    // LINK koppelt nur Bewegungen von Hand (Oberflaeche, Controller), keine Automation
    if (! inGesture (chParam[(size_t) c][(size_t) k])) return;
    const int partner = c < 8 ? c + 8 : c - 8;
    auto* src = chParam[(size_t) c][(size_t) k];
    auto* dst = chParam[(size_t) partner][(size_t) k];
    if (std::abs (dst->getValue() - src->getValue()) > 1.0e-6f)
    {
        dst->beginChangeGesture();
        dst->setValueNotifyingHost (src->getValue());
        dst->endChangeGesture();
    }
}

void ChopperProcessor::applySnapshot (const ChopperSnapshot& s, int index, const SampleData* d)
{
    Guard g;
    size_t u = 0;
    for (auto& row : chParam) for (auto* p : row) undoVals[u++] = p->getValue();
    for (auto* p : fxParam) undoVals[u++] = p->getValue();
    haveUndo.store (true);

    const float depth = depthParam->convertFrom0to1 (depthParam->getValue());
    const int bars = 1 << roundToInt (pBars->load());
    for (int p = 0; p < numPads; ++p)
    {
        float target = 0.0f;
        if (s.groove)
        {
            if (d != nullptr && d->length() > 0)
            {
                const int sl = d->padSlice[(size_t) p];
                if (sl >= 0)
                {
                    const double t16 = (double) d->sliceStart (sl) / (double) d->length() * bars * 16.0;
                    const int pos = ((int) std::lround (t16)) % 4;
                    target = s.pattern[(size_t) pos];
                }
            }
        }
        else
        {
            const auto& v = s.ch[(size_t) p];
            for (int k : { 0, 1, 2, 3, 5, 6 }) setReal (chParam[(size_t) p][(size_t) k], v[(size_t) k]);
            target = v[4];
        }
        curTarget[(size_t) p] = target;
        setReal (chParam[(size_t) p][4], jlimit (-60.0f, 6.0f, depth * target));
    }
    if (! s.groove)
        for (int k = 0; k < 9; ++k) setReal (fxParam[(size_t) k], s.fx[(size_t) k]);
    appliedDepth.store (depth);
    currentSnap.store (index);
    snapEdited.store (false);
}

void ChopperProcessor::recallSnapshot (int index)
{
    auto l = getSnapshots();
    if (l == nullptr || ! isPositiveAndBelow (index, (int) l->size())) return;
    auto d = getData();
    applySnapshot ((*l)[(size_t) index], index, d.get());
    currentSnapName = (*l)[(size_t) index].name;
}

void ChopperProcessor::undoSnapshot()
{
    if (! haveUndo.exchange (false)) return;
    Guard g;
    size_t u = 0;
    for (auto& row : chParam) for (auto* p : row) p->setValueNotifyingHost (undoVals[u++]);
    for (auto* p : fxParam) p->setValueNotifyingHost (undoVals[u++]);
    currentSnap.store (-1);
    currentSnapName = {};
}

std::shared_ptr<const ChopperProcessor::SnapList> ChopperProcessor::getSnapshots() const
{
    const SpinLock::ScopedLockType sl (snapsLock);
    return snaps;
}

void ChopperProcessor::publishSnapshots (std::shared_ptr<const SnapList> l)
{
    snapsKeep.push_back (l);
    const SpinLock::ScopedLockType sl (snapsLock);
    snaps = l;
}

File ChopperProcessor::snapshotDir()
{
    auto d = File::getSpecialLocation (File::userApplicationDataDirectory).getChildFile ("Dani Koenig/CHOPPER/Snapshots");
    d.createDirectory();
    return d;
}

void ChopperProcessor::reloadSnapshots()
{
    auto l = std::make_shared<SnapList>();
    struct G { const char* n; float a, b, c, d; };
    static const G grooves[] = {
        { "STRAIGHT",   0.0f,   0.0f,  0.0f,   0.0f },
        { "DOWNBEAT",   0.0f,  -8.0f, -4.0f,  -8.0f },
        { "OFFBEAT",   -4.0f,  -9.0f,  0.0f,  -9.0f },
        { "SHUFFLE",    0.0f, -10.0f, -5.0f,  -2.0f },
        { "LAID BACK",  0.0f,  -4.0f, -8.0f, -12.0f },
        { "GHOST",      0.0f, -14.0f, -6.0f, -14.0f } };
    for (auto& g : grooves)
    {
        ChopperSnapshot s; s.name = g.n; s.groove = true; s.pattern = { g.a, g.b, g.c, g.d };
        l->push_back (s);
    }
    auto files = snapshotDir().findChildFiles (File::findFiles, false, "*.xml");
    files.sort();
    for (auto& f : files)
    {
        auto xml = XmlDocument::parse (f);
        if (xml == nullptr || ! xml->hasTagName ("CHOPPERSNAPSHOT")) continue;
        ChopperSnapshot s;
        s.name = xml->getStringAttribute ("name", f.getFileNameWithoutExtension());
        static const char* const cw[7] = { "color", "dly", "rm", "gain", "vol", "grp", "pitch" };
        static const char* const fw[9] = { "dl_time", "dl_fb", "dl_tone", "dl_ret", "dl_pp", "rm_size", "rm_decay", "rm_tone", "rm_ret" };
        for (int p = 0; p < numPads; ++p)
            for (int k = 0; k < 7; ++k) s.ch[(size_t) p][(size_t) k] = chParam[(size_t) p][(size_t) k]->getDefaultValue() >= 0.0f
                                         ? chParam[(size_t) p][(size_t) k]->convertFrom0to1 (chParam[(size_t) p][(size_t) k]->getDefaultValue()) : 0.0f;
        for (auto* e : xml->getChildWithTagNameIterator ("CH"))
        {
            const int p = e->getIntAttribute ("i", -1);
            if (! isPositiveAndBelow (p, numPads)) continue;
            for (int k = 0; k < 7; ++k)
                if (e->hasAttribute (cw[k])) s.ch[(size_t) p][(size_t) k] = (float) e->getDoubleAttribute (cw[k]);
        }
        for (int k = 0; k < 9; ++k) s.fx[(size_t) k] = fxParam[(size_t) k]->convertFrom0to1 (fxParam[(size_t) k]->getDefaultValue());
        if (auto* fx = xml->getChildByName ("FX"))
            for (int k = 0; k < 9; ++k)
                if (fx->hasAttribute (fw[k])) s.fx[(size_t) k] = (float) fx->getDoubleAttribute (fw[k]);
        l->push_back (s);
    }
    // aktuellen Snapshot nach Namen wiederfinden
    int cur = -1;
    for (int i = 0; i < (int) l->size(); ++i) if ((*l)[(size_t) i].name == currentSnapName) cur = i;
    publishSnapshots (l);
    if (currentSnapName.isNotEmpty()) currentSnap.store (cur);
}

static String safeFileName (const String& n)
{
    auto s = File::createLegalFileName (n.trim());
    return s.isEmpty() ? String ("Snapshot") : s;
}

bool ChopperProcessor::saveSnapshot (const String& rawName)
{
    const String name = rawName.trim().substring (0, 40);
    if (name.isEmpty()) return false;
    XmlElement x ("CHOPPERSNAPSHOT");
    x.setAttribute ("name", name);
    x.setAttribute ("version", JucePlugin_VersionString);
    static const char* const cw[7] = { "color", "dly", "rm", "gain", "vol", "grp", "pitch" };
    static const char* const fw[9] = { "dl_time", "dl_fb", "dl_tone", "dl_ret", "dl_pp", "rm_size", "rm_decay", "rm_tone", "rm_ret" };
    for (int p = 0; p < numPads; ++p)
    {
        auto* e = x.createNewChildElement ("CH");
        e->setAttribute ("i", p);
        for (int k = 0; k < 7; ++k) e->setAttribute (cw[k], (double) getReal (chParam[(size_t) p][(size_t) k]));
    }
    auto* fx = x.createNewChildElement ("FX");
    for (int k = 0; k < 9; ++k) fx->setAttribute (fw[k], (double) getReal (fxParam[(size_t) k]));
    const bool ok = x.writeTo (snapshotDir().getChildFile (safeFileName (name) + ".xml"));
    if (ok)
    {
        currentSnapName = name;
        reloadSnapshots();
        for (int i = 0; i < (int) getSnapshots()->size(); ++i) if ((*getSnapshots())[(size_t) i].name == name) currentSnap.store (i);
        for (int p = 0; p < numPads; ++p) curTarget[(size_t) p] = getReal (chParam[(size_t) p][4]);
        appliedDepth.store (1.0f);
        setReal (depthParam, 1.0f);
        snapEdited.store (false);
    }
    return ok;
}

void ChopperProcessor::deleteSnapshot (const String& name)
{
    for (auto& f : snapshotDir().findChildFiles (File::findFiles, false, "*.xml"))
        if (auto xml = XmlDocument::parse (f))
            if (xml->getStringAttribute ("name", f.getFileNameWithoutExtension()) == name) f.deleteFile();
    if (currentSnapName == name) { currentSnapName = {}; currentSnap.store (-1); }
    reloadSnapshots();
}

bool ChopperProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == AudioChannelSet::stereo();
}

void ChopperProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    chanBuf.setSize (numPads * 2, samplesPerBlock);
    dlyBus.setSize (2, samplesPerBlock);
    rmBus.setSize (2, samplesPerBlock);
    dryBuf.setSize (2, samplesPerBlock);
    take.setSize (2, (int) (sampleRate * 40.0));   // 40 s Mitschnitt
    take.clear();
    takeWritten.store (0);
    marksWritten.store (0);
    for (auto& c : color) c.prepare (sr);
    delay.prepare (sr);
    room.prepare (sr);
    for (auto& v : voices) v.active = false;
    for (int i = 0; i < numPads; ++i)
    {
        lastGain[(size_t) i] = -1.0f; lastDly[(size_t) i] = 0.0f; lastRm[(size_t) i] = 0.0f; idle[(size_t) i] = 1 << 30;
    }
    lastDlRet = lastRmRet = 0.0f; lastOut = 1.0f;
}

//==============================================================================
juce::File ChopperProcessor::cacheDir()
{
    auto d = File::getSpecialLocation (File::userApplicationDataDirectory).getChildFile ("Dani Koenig/CHOPPER/Samples");
    d.createDirectory();
    return d;
}

bool ChopperProcessor::loadFile (const File& f, bool guessBars)
{
    std::unique_ptr<AudioFormatReader> reader (formats.createReaderFor (f));
    if (reader == nullptr || reader->lengthInSamples < 64)
        return false;

    const int len = (int) jmin<int64> (reader->lengthInSamples, (int64) (reader->sampleRate * 30.0));   // hoechstens 30 s
    auto buf = std::make_shared<AudioBuffer<float>> (2, len);
    reader->read (buf.get(), 0, len, 0, true, true);
    if (reader->numChannels == 1)
        buf->copyFrom (1, 0, *buf, 0, 0, len);

    // Kopie im eigenen Ordner, damit das Projekt auch ohne die Originaldatei funktioniert
    File stored = f;
    auto dir = cacheDir();
    if (! f.isAChildOf (dir))
    {
        const String key = String::toHexString ((int64) (f.getFullPathName().hashCode64() ^ f.getSize()));
        auto target = dir.getChildFile (key + "_" + f.getFileName());
        if (target.existsAsFile() || f.copyFileTo (target))
            stored = target;
    }

    auto d = std::make_shared<SampleData>();
    d->audio = buf;
    d->sampleRate = reader->sampleRate;
    d->name = f.getFileNameWithoutExtension();
    d->path = stored.getFullPathName();
    analysis = Slicer::analyse (*buf, d->sampleRate);
    if (guessBars && hostBpm.load() > 20.0)
    {
        // BARS so waehlen, dass das Loop-Tempo am naechsten beim Host-Tempo liegt
        const double secs = (double) buf->getNumSamples() / d->sampleRate;
        int best = 0; double bestErr = 1.0e9;
        for (int k = 0; k < 4; ++k)
        {
            const double bpm = (1 << k) * 4.0 * 60.0 / secs;
            const double err = std::abs (std::log (bpm / hostBpm.load()));
            if (err < bestErr) { bestErr = err; best = k; }
        }
        if (bestErr < 0.2)   // nur bei klarer Uebereinstimmung (rund 20 %)
            if (auto* pb = apvts.getParameter ("bars")) pb->setValueNotifyingHost (pb->convertTo0to1 ((float) best));
    }
    rebuild (d, false);
    return true;
}

std::shared_ptr<const SampleData> ChopperProcessor::getData() const
{
    SpinLock::ScopedLockType sl (dataLock);
    return data;
}

void ChopperProcessor::unloadSample()
{
    haveSettings = false;
    publish (nullptr);
}

void ChopperProcessor::initAll()
{
    unloadSample();
    {
        Guard g;
        for (auto* prm : getParameters())
            if (auto* rp = dynamic_cast<RangedAudioParameter*> (prm))
                if (rp->getParameterID() != "theme") rp->setValueNotifyingHost (rp->getDefaultValue());
    }
    currentSnap.store (-1);
    currentSnapName = {};
    snapEdited.store (false);
    haveUndo.store (false);
}

void ChopperProcessor::publish (std::shared_ptr<SampleData> d)
{
    {
        SpinLock::ScopedLockType sl (dataLock);
        data = std::move (d);
    }
    ++dataVersion;
}

void ChopperProcessor::setSlices (std::vector<int> starts, bool keepPadMap)
{
    auto cur = getData();
    if (cur == nullptr) return;
    auto d = std::make_shared<SampleData> (*cur);
    std::sort (starts.begin(), starts.end());
    starts.erase (std::unique (starts.begin(), starts.end()), starts.end());
    if (starts.empty() || starts.front() != 0) starts.insert (starts.begin(), 0);
    if ((int) starts.size() > Slicer::maxSlices) starts.resize ((size_t) Slicer::maxSlices);
    d->slices = starts;
    d->inactive.clear();
    for (int i = 0; i < numPads; ++i)
    {
        auto& ps = d->padSlice[(size_t) i];
        if (! keepPadMap) ps = i < (int) starts.size() ? i : -1;
        else if (ps >= (int) starts.size()) ps = -1;
    }
    publish (d);
}

Slicer::Settings ChopperProcessor::currentSettings() const
{
    Slicer::Settings s;
    s.transientMode = pMode->load() < 0.5f;
    s.sensitivity = pSens->load();
    s.gridSlices = 4 << roundToInt (pSlices->load());
    s.snap = pSnap->load() > 0.5f;
    return s;
}

void ChopperProcessor::rebuild (std::shared_ptr<SampleData> d, bool keepPads)
{
    const auto s = currentSettings();
    lastSettings = s; haveSettings = true;
    if (d == nullptr || d->audio == nullptr) return;
    // Pad-Zuordnung: Standard (Pad i = Slice i) bleibt Standard, eigene Zuordnung bleibt erhalten
    bool identity = true;
    const int oldCount = (int) d->slices.size();
    for (int i = 0; i < numPads; ++i)
        if (d->padSlice[(size_t) i] != (i < oldCount ? i : -1)) identity = false;
    // doppelte gesperrte Marker (weniger als 64 Samples auseinander) zusammenfassen
    std::sort (d->locked.begin(), d->locked.end());
    d->locked.erase (std::unique (d->locked.begin(), d->locked.end(), [] (int a, int b) { return b - a < 64; }), d->locked.end());
    Slicer::Edits ed { d->locked, d->removed, d->moved };
    auto r = Slicer::computeSlices (*d->audio, d->sampleRate, analysis, s, ed);
    d->slices = std::move (r.active);
    d->inactive = std::move (r.inactive);
    for (int i = 0; i < numPads; ++i)
    {
        auto& ps = d->padSlice[(size_t) i];
        if (! keepPads || identity) ps = i < (int) d->slices.size() ? i : -1;
        else if (ps >= (int) d->slices.size()) ps = -1;
    }
    publish (d);
}

int ChopperProcessor::snapZc (const SampleData& d, int pos) const
{
    return Slicer::snapToZeroCrossing (*d.audio, pos, (int) (d.sampleRate * 0.002));
}

void ChopperProcessor::addMarker (int pos, bool zeroCross)
{
    auto cur = getData();
    if (cur == nullptr || cur->audio == nullptr) return;
    pos = jlimit (64, jmax (64, cur->length() - 64), zeroCross ? snapZc (*cur, pos) : pos);
    if (! isTransientMode())
    {
        if ((int) cur->slices.size() >= Slicer::maxSlices) return;
        auto m = cur->slices; m.push_back (pos);
        setSlices (m, true);
        return;
    }
    // nicht direkt neben einen bestehenden Marker (unter 10 ms)
    const int gap = (int) (cur->sampleRate * 0.01);
    for (const auto* v : { &cur->slices, &cur->inactive })
        for (int q : *v) if (std::abs (q - pos) < gap) return;
    auto d = std::make_shared<SampleData> (*cur);
    d->locked.push_back (pos);
    rebuild (d, true);
}

void ChopperProcessor::moveMarker (int from, int to, bool zeroCross)
{
    auto cur = getData();
    if (cur == nullptr || cur->audio == nullptr) return;
    const bool tr = isTransientMode();
    if (from <= 0 && ! tr) return;   // Grid: Start bleibt fix
    to = jlimit (64, jmax (64, cur->length() - 64), zeroCross ? snapZc (*cur, to) : to);
    if (! tr)
    {
        auto m = cur->slices;
        for (auto& v : m) if (v == from) v = to;
        setSlices (m, true);
        return;
    }
    auto d = std::make_shared<SampleData> (*cur);
    auto it = std::find (d->locked.begin(), d->locked.end(), from);
    if (it != d->locked.end()) *it = to;
    else
    {
        d->moved.push_back (from);   // der automatische Marker soll dort nicht wieder auftauchen
        d->locked.push_back (to);
    }
    rebuild (d, true);
}

void ChopperProcessor::deleteMarker (int pos)
{
    auto cur = getData();
    if (cur == nullptr) return;
    const bool tr = isTransientMode();
    if (pos <= 0 && ! tr) return;
    if (! tr)
    {
        auto m = cur->slices;
        m.erase (std::remove (m.begin(), m.end(), pos), m.end());
        setSlices (m, true);
        return;
    }
    auto d = std::make_shared<SampleData> (*cur);
    auto it = std::find (d->locked.begin(), d->locked.end(), pos);
    if (it != d->locked.end()) d->locked.erase (it);
    else d->removed.push_back (pos);
    rebuild (d, true);
}

void ChopperProcessor::setMarkerLocked (int pos, bool lock)
{
    auto cur = getData();
    if (cur == nullptr || pos <= 0 || ! isTransientMode()) return;
    auto d = std::make_shared<SampleData> (*cur);
    d->locked.erase (std::remove (d->locked.begin(), d->locked.end(), pos), d->locked.end());
    if (lock) d->locked.push_back (pos);
    rebuild (d, true);
}

void ChopperProcessor::lockAllMarkers()
{
    auto cur = getData();
    if (cur == nullptr || ! isTransientMode()) return;
    auto d = std::make_shared<SampleData> (*cur);
    for (int p : d->slices)
        if (p >= 64 && ! d->isLocked (p)) d->locked.push_back (p);
    rebuild (d, true);
}

void ChopperProcessor::unlockAllMarkers()
{
    auto cur = getData();
    if (cur == nullptr) return;
    auto d = std::make_shared<SampleData> (*cur);
    d->locked.clear();
    rebuild (d, true);
}

void ChopperProcessor::resetMarkers()
{
    auto cur = getData();
    if (cur == nullptr) return;
    auto d = std::make_shared<SampleData> (*cur);
    d->locked.clear();
    d->removed.clear();
    d->moved.clear();
    rebuild (d, true);
}

void ChopperProcessor::assignSliceToPad (int slice, int pad)
{
    auto cur = getData();
    if (cur == nullptr || ! isPositiveAndBelow (pad, numPads)) return;
    auto d = std::make_shared<SampleData> (*cur);
    d->padSlice[(size_t) pad] = slice;
    publish (d);
}

void ChopperProcessor::reslice()
{
    auto cur = getData();
    if (cur == nullptr || cur->audio == nullptr) { lastSettings = currentSettings(); haveSettings = true; return; }
    rebuild (std::make_shared<SampleData> (*cur), false);
}

double ChopperProcessor::getLoopBpm() const
{
    auto d = getData();
    if (d == nullptr || d->length() == 0) return 0.0;
    const int bars = 1 << roundToInt (pBars->load());
    return bars * 4.0 * 60.0 / ((double) d->length() / d->sampleRate);
}

void ChopperProcessor::timerCallback()
{
    // Slicing-Einstellungen geaendert (auch per Automation)? Dann neu schneiden.
    if (haveSettings)
    {
        const auto s = currentSettings();
        const bool changed = s.transientMode != lastSettings.transientMode
            || (s.transientMode && std::abs (s.sensitivity - lastSettings.sensitivity) > 0.004f)
            || (! s.transientMode && (s.gridSlices != lastSettings.gridSlices || s.snap != lastSettings.snap));
        if (changed) reslice();
    }
    // alte Momentaufnahmen hier freigeben, nicht im Audio-Thread
    SpinLock::ScopedTryLockType gl (graveLock);
    if (gl.isLocked()) graveyard.clear();
}

//==============================================================================
void ChopperProcessor::triggerPad (int pad, float velocity)
{
    SpinLock::ScopedLockType sl (uiMidiLock);
    uiMidi.addEvent (MidiMessage::noteOn (1, firstNote + pad, velocity), 0);
}

void ChopperProcessor::previewSlice (int slice) { previewStopRequest.store (false); previewRequest.store (slice); }
void ChopperProcessor::stopPreview() { previewStopRequest.store (true); }

ChopperProcessor::Voice* ChopperProcessor::startVoice (int chan, int slice, float velocity, const SampleData& d)
{
    if (! isPositiveAndBelow (slice, (int) d.slices.size())) return nullptr;

    // Mute Group: andere Pads derselben Gruppe (und das Pad selbst) abschneiden
    const int grp = roundToInt (cp[(size_t) chan].grp->load());
    for (auto& v : voices)
    {
        if (! v.active || v.stopping) continue;
        bool choke = false;
        if (grp > 0)
            choke = v.chan == chan || roundToInt (cp[(size_t) v.chan].grp->load()) == grp;
        if (choke)
        {
            v.stopping = true;
            v.fadeStep = 1.0f / (float) jmax (1.0, sr * 0.003);
        }
    }

    Voice* slot = nullptr;
    for (auto& v : voices) if (! v.active) { slot = &v; break; }
    if (slot == nullptr)
    {
        slot = &voices[0];
        for (auto& v : voices) if (v.age > slot->age) slot = &v;
    }
    auto& v = *slot;
    v.active = true; v.stopping = false; v.preview = false; v.note = -1;
    v.chan = chan; v.slice = slice;
    v.start = d.sliceStart (slice); v.end = d.sliceEnd (slice);
    v.pos = (double) v.start;
    v.dir = 1;
    v.step = d.sampleRate / sr;
    v.gain = velocity;
    v.fade = 1.0f; v.fadeStep = 0.0f;
    v.age = 0;
    padHits[(size_t) chan].fetch_add (1);
    return &v;
}

void ChopperProcessor::renderVoices (const SampleData& d, int offset, int n)
{
    const auto& a = *d.audio;
    const float* srcL = a.getReadPointer (0);
    const float* srcR = a.getReadPointer (1);
    const bool trOn = pTrOn->load() > 0.5f;
    const float att = trOn ? pTrAtt->load() : 0.0f;
    const float sus = trOn ? pTrSus->load() : 0.0f;
    const float susTau = 0.4f * std::pow (0.03f / 0.4f, std::abs (sus));
    const float fadeInLen = (float) (sr * 0.001), fadeOutLen = (float) (d.sampleRate * 0.003);
    const float invSr = (float) (1.0 / sr);
    const bool bounceOn = pBounce->load() > 0.5f && pGate->load() > 0.5f;

    for (auto& v : voices)
    {
        if (! v.active) continue;
        float* L = chanBuf.getWritePointer (v.chan * 2) + offset;
        float* R = chanBuf.getWritePointer (v.chan * 2 + 1) + offset;
        // Pitch des Kanals (Varispeed, wie beim alten Hardware-Sampler): live aus dem Regler
        v.step = d.sampleRate / sr * std::exp2 ((double) cp[(size_t) v.chan].pitch->load() / 12.0);
        for (int i = 0; i < n; ++i)
        {
            int ip = (int) v.pos;
            if (bounceOn && v.note >= 0 && ! v.stopping && ! v.preview)
            {
                // Am Ende rueckwaerts, am Anfang wieder vorwaerts, solange die Note gehalten wird
                const double hi = (double) jmin (v.end, a.getNumSamples()) - 2.0, lo = (double) v.start;
                if (v.dir > 0 && v.pos >= hi) { v.pos = jmax (lo, 2.0 * hi - v.pos); v.dir = -1; }
                else if (v.dir < 0 && v.pos <= lo) { v.pos = jmin (hi, 2.0 * lo - v.pos); v.dir = 1; }
                ip = (int) v.pos;
            }
            if (ip < 0 || ip + 1 >= v.end || ip + 1 >= a.getNumSamples()) { v.active = false; break; }
            const float fr = (float) (v.pos - ip);
            float l = srcL[ip] + fr * (srcL[ip + 1] - srcL[ip]);
            float r = srcR[ip] + fr * (srcR[ip + 1] - srcR[ip]);

            // Fades an Anfang und Ende der Slice
            float g = v.gain * jmin (1.0f, (float) v.age / fadeInLen) * jmin (1.0f, (float) (v.end - v.pos) / fadeOutLen);
            if (bounceOn) g *= jmin (1.0f, (float) (v.pos - v.start) / fadeOutLen);   // weicher Wendepunkt am Anfang
            // Transient Designer: Attack und Sustain als Huellkurve ab dem Anschlag
            const float t = (float) v.age * invSr;
            if (att > 0.0f) g *= 1.0f + att * std::exp (-t / 0.012f);
            else if (att < 0.0f) g *= 1.0f + att * std::exp (-t / 0.01f);
            if (t > 0.03f)
            {
                if (sus < 0.0f) g *= std::exp (-(t - 0.03f) / susTau);
                else if (sus > 0.0f) g *= 1.0f + sus * (1.0f - std::exp (-(t - 0.03f) / 0.08f));
            }
            if (v.stopping)
            {
                v.fade -= v.fadeStep;
                if (v.fade <= 0.0f) { v.active = false; break; }
                g *= v.fade;
            }
            L[i] += l * g;
            R[i] += r * g;
            v.pos += v.step * (double) v.dir;
            ++v.age;
        }
        idle[(size_t) v.chan] = 0;
    }
}

//==============================================================================
void ChopperProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    buffer.clear();
    if (n > chanBuf.getNumSamples())
    {
        chanBuf.setSize (numPads * 2, n, false, false, true);
        dlyBus.setSize (2, n, false, false, true);
        rmBus.setSize (2, n, false, false, true);
        dryBuf.setSize (2, n, false, false, true);
    }

    bool playing = false;
    double ppqNow = 0.0, barQ = 4.0;
    if (forcedBpm.load() > 0.0)
        hostBpm.store (forcedBpm.load());
    else if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto bpm = pos->getBpm()) hostBpm.store (*bpm);
            if (auto ts = pos->getTimeSignature())
                barQ = ts->numerator * 4.0 / jmax (1, ts->denominator);
            if (auto q = pos->getPpqPosition())
            {
                playing = pos->getIsPlaying();
                ppqNow = *q;
            }
        }

    // aktuelle Momentaufnahme holen
    {
        SpinLock::ScopedTryLockType sl (dataLock);
        if (sl.isLocked() && data != audioData)
        {
            SpinLock::ScopedTryLockType gl (graveLock);
            if (gl.isLocked())
            {
                // Stimmen eines anderen Samples beenden (bei neuen Markern laufen sie weiter)
                if (audioData == nullptr || data == nullptr || audioData->audio != data->audio)
                    for (auto& v : voices) v.active = false;
                if (audioData) graveyard.push_back (audioData);
                audioData = data;
            }
        }
    }

    {
        SpinLock::ScopedTryLockType sl (snapsLock);
        if (sl.isLocked() && snaps != snapsAudio) snapsAudio = snaps;
    }

    {
        SpinLock::ScopedTryLockType sl (uiMidiLock);
        if (sl.isLocked() && ! uiMidi.isEmpty())
        {
            midi.addEvents (uiMidi, 0, n, 0);
            uiMidi.clear();
        }
    }

    chanBuf.clear (0, n);
    const SampleData* d = audioData.get();
    const bool ready = d != nullptr && d->audio != nullptr && ! d->slices.empty();

    // MIDI sampleweise genau: Block an den Noten aufteilen
    int done = 0;
    auto renderTo = [&] (int upTo)
    {
        if (ready && upTo > done)
        {
            renderVoices (*d, done, upTo - done);
        }
        done = upTo;
    };
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (m.isNoteOff() && pGate->load() > 0.5f)
        {
            // GATE: die aelteste Stimme dieser Note ausblenden (5 ms)
            renderTo (jlimit (0, n, meta.samplePosition));
            Voice* oldest = nullptr;
            for (auto& v : voices)
                if (v.active && ! v.stopping && ! v.preview && v.note == m.getNoteNumber())
                    if (oldest == nullptr || v.age > oldest->age) oldest = &v;
            if (oldest != nullptr)
            {
                oldest->stopping = true;
                oldest->fadeStep = 1.0f / (float) jmax (1.0, sr * 0.005);
            }
            continue;
        }
        if (! m.isNoteOn()) continue;
        if (m.getNoteNumber() >= snapFirstNote)   // Snapshot per MIDI-Note
        {
            const int si = m.getNoteNumber() - snapFirstNote;
            if (snapsAudio != nullptr && si < (int) snapsAudio->size())
            {
                renderTo (jlimit (0, n, meta.samplePosition));
                applySnapshot ((*snapsAudio)[(size_t) si], si, d);
            }
            continue;
        }
        const int pad = m.getNoteNumber() - firstNote;
        if (! isPositiveAndBelow (pad, numPads)) continue;
        renderTo (jlimit (0, n, meta.samplePosition));
        if (ready)
        {
            const int slice = d->padSlice[(size_t) pad];
            const float vs = pVel->load();
            const float vel = 1.0f - vs * (1.0f - m.getFloatVelocity());
            if (slice >= 0) { if (auto* v = startVoice (pad, slice, vel, *d)) v->note = m.getNoteNumber(); }
            else padHits[(size_t) pad].fetch_add (1);
        }
    }
    const int pv = previewRequest.exchange (-1);
    if (pv >= 0 && ready)
    {
        int chan = 0;
        for (int i = 0; i < numPads; ++i) if (d->padSlice[(size_t) i] == pv) { chan = i; break; }
        renderTo (0);
        if (auto* v = startVoice (chan, pv, 0.9f, *d)) v->preview = true;
    }
    if (previewStopRequest.exchange (false))
    {
        renderTo (0);
        for (auto& v : voices)
            if (v.active && v.preview && ! v.stopping)
            {
                v.stopping = true;
                v.fadeStep = 1.0f / (float) jmax (1.0, sr * 0.01);
            }
    }
    renderTo (n);

    // Kanaele: COLOR, Gain, Fader, Sends
    dlyBus.clear (0, n);
    rmBus.clear (0, n);
    float* outL = buffer.getWritePointer (0);
    float* outR = buffer.getWritePointer (1);
    for (int c = 0; c < numPads; ++c)
    {
        auto& p = cp[(size_t) c];
        const float vol = p.vol->load();
        const float g = (vol <= -59.9f ? 0.0f : Decibels::decibelsToGain (vol)) * Decibels::decibelsToGain (p.gain->load());
        const float sd = p.dly->load(), sm = p.rm->load();
        if (idle[(size_t) c] > (int) (sr * 2.0))
        {
            lastGain[(size_t) c] = g; lastDly[(size_t) c] = sd; lastRm[(size_t) c] = sm;
            continue;   // still: Kanal ueberspringen
        }
        idle[(size_t) c] += n;
        float* L = chanBuf.getWritePointer (c * 2);
        float* R = chanBuf.getWritePointer (c * 2 + 1);
        color[(size_t) c].process (L, R, n, p.color->load());

        float g0 = lastGain[(size_t) c] < 0.0f ? g : lastGain[(size_t) c];
        const float gInc = (g - g0) / (float) n;
        const float dInc = (sd - lastDly[(size_t) c]) / (float) n, rInc = (sm - lastRm[(size_t) c]) / (float) n;
        float dg = lastDly[(size_t) c], rg = lastRm[(size_t) c];
        float* dL = dlyBus.getWritePointer (0); float* dR = dlyBus.getWritePointer (1);
        float* rL = rmBus.getWritePointer (0);  float* rR = rmBus.getWritePointer (1);
        for (int i = 0; i < n; ++i)
        {
            g0 += gInc; dg += dInc; rg += rInc;
            const float l = L[i] * g0, r = R[i] * g0;
            outL[i] += l; outR[i] += r;
            dL[i] += l * dg; dR[i] += r * dg;
            rL[i] += l * rg; rR[i] += r * rg;
        }
        lastGain[(size_t) c] = g; lastDly[(size_t) c] = sd; lastRm[(size_t) c] = sm;
    }

    // Delay
    ChopperFx::DelayParams dp;
    dp.delaySec = delayTimeBeats (roundToInt (pDlTime->load())) * 60.0 / jlimit (20.0, 400.0, hostBpm.load());
    dp.feedback = pDlFb->load() * 0.01f;
    dp.tone = pDlTone->load();
    dp.pingPong = pDlPp->load() > 0.5f;
    delay.process (dlyBus.getWritePointer (0), dlyBus.getWritePointer (1), n, dp);
    // Room
    ChopperFx::RoomParams rp { pRmSize->load(), pRmDecay->load(), pRmTone->load() };
    room.process (rmBus.getWritePointer (0), rmBus.getWritePointer (1), n, rp);

    auto retGain = [] (float db) { return db <= -59.9f ? 0.0f : Decibels::decibelsToGain (db); };
    const float dlRet = retGain (pDlRet->load()), rmRet = retGain (pRmRet->load());
    {
        const float* dL = dlyBus.getReadPointer (0); const float* dR = dlyBus.getReadPointer (1);
        const float* rL = rmBus.getReadPointer (0);  const float* rR = rmBus.getReadPointer (1);
        float a = lastDlRet, b = lastRmRet;
        const float aI = (dlRet - a) / (float) n, bI = (rmRet - b) / (float) n;
        for (int i = 0; i < n; ++i)
        {
            a += aI; b += bI;
            outL[i] += dL[i] * a + rL[i] * b;
            outR[i] += dR[i] * a + rR[i] * b;
        }
        lastDlRet = dlRet; lastRmRet = rmRet;
    }

    // Clipper und Ausgang
    if (pClOn->load() > 0.5f)
    {
        const float mix = pClMix->load();
        if (mix < 0.999f)
            for (int c = 0; c < 2; ++c) dryBuf.copyFrom (c, 0, buffer, c, 0, n);
        clipper.process (outL, outR, n, pClDrive->load(), pClHard->load() > 0.5f);
        if (mix < 0.999f)
        {
            // Parallel-Clipping: Original dazumischen (der Clipper hat keine Latenz)
            const float* dL = dryBuf.getReadPointer (0); const float* dR = dryBuf.getReadPointer (1);
            for (int i = 0; i < n; ++i)
            {
                outL[i] = dL[i] + mix * (outL[i] - dL[i]);
                outR[i] = dR[i] + mix * (outR[i] - dR[i]);
            }
        }
    }
    const float og = Decibels::decibelsToGain (pOut->load());
    float o = lastOut;
    const float oI = (og - o) / (float) n;
    float pkL = 0.0f, pkR = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        o += oI;
        outL[i] *= o; outR[i] *= o;
        pkL = jmax (pkL, std::abs (outL[i])); pkR = jmax (pkR, std::abs (outR[i]));
    }
    lastOut = og;

    // Mitschnitt
    if (take.getNumSamples() > 0)
    {
        const int64 w = takeWritten.load();
        if (playing)
        {
            const int mi = marksWritten.load();
            marks[(size_t) (mi % numMarks)] = { w, ppqNow, hostBpm.load(), barQ };
            marksWritten.store (mi + 1);
        }
        const int len = take.getNumSamples();
        int at = (int) (w % len);
        for (int done2 = 0; done2 < n;)
        {
            const int chunk = jmin (n - done2, len - at);
            take.copyFrom (0, at, buffer, 0, done2, chunk);
            take.copyFrom (1, at, buffer, 1, done2, chunk);
            done2 += chunk; at = (at + chunk) % len;
        }
        takeWritten.store (w + n);
    }
    outPeakL.store (jmax (pkL, outPeakL.load() * 0.9f));
    outPeakR.store (jmax (pkR, outPeakR.load() * 0.9f));
}

//==============================================================================
File ChopperProcessor::exportSlice (int slice)
{
    auto d = getData();
    if (d == nullptr || ! isPositiveAndBelow (slice, (int) d->slices.size())) return {};
    const int s0 = d->sliceStart (slice), s1 = d->sliceEnd (slice), len = s1 - s0;
    if (len <= 0) return {};
    AudioBuffer<float> out (2, len);
    for (int c = 0; c < 2; ++c) out.copyFrom (c, 0, *d->audio, c, s0, len);
    const int fi = jmin (len / 2, (int) (d->sampleRate * 0.001)), fo = jmin (len / 2, (int) (d->sampleRate * 0.003));
    out.applyGainRamp (0, fi, 0.0f, 1.0f);
    out.applyGainRamp (len - fo, fo, 1.0f, 0.0f);

    auto dir = File::getSpecialLocation (File::tempDirectory).getChildFile ("CHOPPER");
    dir.createDirectory();
    auto f = dir.getChildFile (File::createLegalFileName (d->name) + " S" + String (slice + 1) + ".wav");
    f.deleteFile();
    WavAudioFormat wav;
    std::unique_ptr<OutputStream> os (f.createOutputStream());
    if (os == nullptr) return {};
    std::unique_ptr<AudioFormatWriter> w (wav.createWriterFor (os.get(), d->sampleRate, 2, 24, {}, 0));
    if (w == nullptr) return {};
    os.release();
    w->writeFromAudioSampleBuffer (out, 0, len);
    return f;
}

File ChopperProcessor::exportMidi()
{
    auto d = getData();
    if (d == nullptr || d->slices.empty()) return {};
    const double loopBpm = jmax (1.0, getLoopBpm());
    const int ppq = 960;
    auto toTicks = [&] (int sample) { return (double) sample / d->sampleRate * loopBpm / 60.0 * ppq; };

    MidiMessageSequence seq;
    for (int s = 0; s < (int) d->slices.size(); ++s)
    {
        int pad = -1;
        for (int i = 0; i < numPads; ++i) if (d->padSlice[(size_t) i] == s) { pad = i; break; }
        if (pad < 0) continue;
        const double t0 = toTicks (d->sliceStart (s)), t1 = toTicks (d->sliceEnd (s));
        seq.addEvent (MidiMessage::noteOn (1, firstNote + pad, (uint8) 100), t0);
        seq.addEvent (MidiMessage::noteOff (1, firstNote + pad), jmax (t0 + 1.0, t1 - 1.0));
    }
    seq.updateMatchedPairs();
    MidiFile mf;
    mf.setTicksPerQuarterNote (ppq);
    mf.addTrack (seq);

    auto dir = File::getSpecialLocation (File::tempDirectory).getChildFile ("CHOPPER");
    dir.createDirectory();
    auto f = dir.getChildFile (File::createLegalFileName (d->name) + " CHOPPER.mid");
    f.deleteFile();
    FileOutputStream os (f);
    if (! os.openedOk()) return {};
    mf.writeTo (os);
    return f;
}

static File writeWav (const String& fileName, const AudioBuffer<float>& b, double rate)
{
    auto dir = File::getSpecialLocation (File::tempDirectory).getChildFile ("CHOPPER");
    dir.createDirectory();
    auto f = dir.getChildFile (File::createLegalFileName (fileName) + ".wav");
    f.deleteFile();
    WavAudioFormat wav;
    std::unique_ptr<OutputStream> os (f.createOutputStream());
    if (os == nullptr) return {};
    std::unique_ptr<AudioFormatWriter> w (wav.createWriterFor (os.get(), rate, 2, 24, {}, 0));
    if (w == nullptr) return {};
    os.release();
    w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
    return f;
}

File ChopperProcessor::exportRender()
{
    auto d = getData();
    if (d == nullptr || d->slices.empty()) return {};
    const double rate = getSampleRate() > 0.0 ? getSampleRate() : 48000.0;
    const int block = 512;

    // eigene Instanz mit demselben Zustand, damit das Spielen in der DAW nicht gestoert wird
    ChopperProcessor off;
    MemoryBlock st;
    getStateInformation (st);
    off.setStateInformation (st.getData(), (int) st.getSize());
    off.setOfflineBpm (getHostBpm());
    off.setPlayConfigDetails (0, 2, rate, block);
    off.prepareToPlay (rate, block);
    off.take.setSize (2, 0);   // kein Mitschnitt noetig
    auto od = off.getData();
    if (od == nullptr) return {};

    const double ratio = rate / od->sampleRate;
    const int loopLen = (int) std::round (od->length() * ratio);
    std::vector<std::pair<int, int>> notes;   // Sample, Pad
    for (int s = 0; s < (int) od->slices.size(); ++s)
        for (int i = 0; i < numPads; ++i)
            if (od->padSlice[(size_t) i] == s) { notes.push_back ({ (int) std::round (od->sliceStart (s) * ratio), i }); break; }

    const int maxLen = loopLen + (int) (rate * 12.0);
    AudioBuffer<float> out (2, maxLen);
    out.clear();
    AudioBuffer<float> buf (2, block);
    MidiBuffer midi;
    int pos = 0, quiet = 0;
    while (pos < maxLen)
    {
        const int n = jmin (block, maxLen - pos);
        midi.clear();
        if (pos < loopLen)
            for (auto& [t, pad] : notes)
                if (t >= pos && t < pos + n) midi.addEvent (MidiMessage::noteOn (1, firstNote + pad, (uint8) 127), t - pos);
        AudioBuffer<float> view (buf.getArrayOfWritePointers(), 2, n);
        off.processBlock (view, midi);
        for (int c = 0; c < 2; ++c) out.copyFrom (c, pos, view, c, 0, n);
        pos += n;
        if (pos > loopLen)
        {
            quiet = view.getMagnitude (0, n) < 1.0e-4f ? quiet + n : 0;
            if (quiet > (int) (rate * 0.3)) break;
        }
    }
    const int total = pos;
    AudioBuffer<float> result (2, uiFoldTail ? loopLen : total);
    for (int c = 0; c < 2; ++c) result.copyFrom (c, 0, out, c, 0, jmin (total, result.getNumSamples()));
    if (uiFoldTail)
        // Fahnen von Delay und Room an den Anfang falten: der Loop laeuft nahtlos weiter
        for (int s = loopLen; s < total; ++s)
            for (int c = 0; c < 2; ++c)
                result.addSample (c, s % loopLen, out.getSample (c, s));
    const int bars = 1 << roundToInt (pBars->load());
    return writeWav (d->name + " CHOPPER " + String (bars) + (bars == 1 ? " bar" : " bars"), result, rate);
}

File ChopperProcessor::exportTake()
{
    const int64 w = takeWritten.load();
    const int len = take.getNumSamples();
    if (w <= 0 || len == 0) return {};
    const double rate = getSampleRate() > 0.0 ? getSampleRate() : 48000.0;
    const int bars = 1 << roundToInt (pBars->load());

    int64 startPos = -1, endPos = -1;
    const int mw = marksWritten.load();
    if (mw > 0)
    {
        // Positionen der Taktgrenzen aus den Markierungen (nur waehrend die DAW lief)
        const auto& last = marks[(size_t) ((mw - 1) % numMarks)];
        const double endQ = std::floor (last.ppq / last.barQ + 1.0e-6) * last.barQ;
        const double startQ = endQ - bars * last.barQ;
        auto posOf = [&] (double q) -> int64
        {
            const int first = jmax (0, mw - numMarks);
            for (int i = mw - 1; i >= first; --i)
            {
                const auto& m = marks[(size_t) (i % numMarks)];
                if (m.ppq <= q + 1.0e-9)
                {
                    if (i < mw - 1 && marks[(size_t) ((i + 1) % numMarks)].ppq < m.ppq) return -1;   // Sprung im Transport
                    return m.pos + (int64) std::round ((q - m.ppq) * 60.0 / jmax (1.0, m.bpm) * rate);
                }
            }
            return -1;
        };
        endPos = posOf (endQ);
        startPos = posOf (startQ);
    }
    if (startPos < 0 || endPos <= startPos)
    {
        // ohne Transport: die letzten Takte nach Zeit
        endPos = w;
        startPos = endPos - (int64) std::round (bars * 4.0 * 60.0 / jmax (1.0, getHostBpm()) * rate);
    }
    startPos = jmax (startPos, w - (int64) len + 1, (int64) 0);
    const int n = (int) (endPos - startPos);
    if (n <= 0) return {};
    AudioBuffer<float> b (2, n);
    for (int i = 0; i < n; ++i)
    {
        const int at = (int) ((startPos + i) % len);
        b.setSample (0, i, take.getSample (0, at));
        b.setSample (1, i, take.getSample (1, at));
    }
    auto d = getData();
    return writeWav ((d ? d->name : String ("CHOPPER")) + " CHOPPER take " + String (bars) + (bars == 1 ? " bar" : " bars"), b, rate);
}

//==============================================================================
void ChopperProcessor::getStateInformation (MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.removeChild (state.getChildWithName ("SAMPLE"), nullptr);
    state.removeChild (state.getChildWithName ("UI"), nullptr);
    if (auto d = getData())
    {
        ValueTree s ("SAMPLE");
        s.setProperty ("path", d->path, nullptr);
        StringArray sl; for (int v : d->slices) sl.add (String (v));
        StringArray pm; for (int v : d->padSlice) pm.add (String (v));
        s.setProperty ("slices", sl.joinIntoString (","), nullptr);
        s.setProperty ("pads", pm.joinIntoString (","), nullptr);
        StringArray lk; for (int v : d->locked) lk.add (String (v));
        StringArray rm; for (int v : d->removed) rm.add (String (v));
        s.setProperty ("locked", lk.joinIntoString (","), nullptr);
        s.setProperty ("removed", rm.joinIntoString (","), nullptr);
        StringArray mv; for (int v : d->moved) mv.add (String (v));
        s.setProperty ("moved", mv.joinIntoString (","), nullptr);
        state.appendChild (s, nullptr);
    }
    ValueTree ui ("UI");
    ui.setProperty ("bank", uiBank, nullptr);
    ui.setProperty ("dlPreset", uiDelayPreset, nullptr);
    ui.setProperty ("rmPreset", uiRoomPreset, nullptr);
    ui.setProperty ("pad", uiSelectedPad, nullptr);
    ui.setProperty ("fold", uiFoldTail, nullptr);
    {
        String sn;
        auto l = getSnapshots();
        const int cs = currentSnap.load();
        if (l != nullptr && isPositiveAndBelow (cs, (int) l->size())) sn = (*l)[(size_t) cs].name;
        ui.setProperty ("snap", sn, nullptr);
    }
    state.appendChild (ui, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void ChopperProcessor::setStateInformation (const void* bytes, int size)
{
    auto xml = getXmlFromBinary (bytes, size);
    if (xml == nullptr) return;
    auto state = ValueTree::fromXml (*xml);
    if (! state.hasType (apvts.state.getType())) return;
    auto s = state.getChildWithName ("SAMPLE");
    auto ui = state.getChildWithName ("UI");
    {
        Guard g;   // beim Laden nichts koppeln
        apvts.replaceState (state);
    }

    if (ui.isValid())
    {
        uiBank = ui.getProperty ("bank", 0);
        uiDelayPreset = ui.getProperty ("dlPreset", 0);
        uiRoomPreset = ui.getProperty ("rmPreset", 1);
        uiSelectedPad = ui.getProperty ("pad", 0);
        uiFoldTail = ui.getProperty ("fold", true);
        currentSnapName = ui.getProperty ("snap", String()).toString();
        currentSnap.store (-1);
        if (auto l = getSnapshots())
            for (int i = 0; i < (int) l->size(); ++i) if ((*l)[(size_t) i].name == currentSnapName) currentSnap.store (i);
        snapEdited.store (false);
    }
    if (s.isValid())
    {
        const File f (s.getProperty ("path").toString());
        if (f.existsAsFile() && loadFile (f))
        {
            auto ints = [&s] (const char* key)
            {
                std::vector<int> v;
                for (auto& t : StringArray::fromTokens (s.getProperty (key).toString(), ",", ""))
                    if (t.isNotEmpty()) v.push_back (t.getIntValue());
                return v;
            };
            const auto starts = ints ("slices");
            if (s.hasProperty ("locked") && isTransientMode())
            {
                // ab 1.3: aus Analyse und Handarbeit neu aufbauen (liefert auch die grauen Marker)
                auto d0 = std::make_shared<SampleData> (*getData());
                d0->locked = ints ("locked");
                d0->removed = ints ("removed");
                d0->moved = ints ("moved");
                rebuild (d0, false);
            }
            else
            {
                if (s.hasProperty ("locked"))
                {
                    auto d0 = std::make_shared<SampleData> (*getData());
                    d0->locked = ints ("locked");
                    d0->removed = ints ("removed");
                    d0->moved = ints ("moved");
                    publish (d0);
                }
                if (! starts.empty()) setSlices (starts, false);
            }
            auto cur = getData();
            auto d = std::make_shared<SampleData> (*cur);
            auto pads = StringArray::fromTokens (s.getProperty ("pads").toString(), ",", "");
            for (int i = 0; i < numPads && i < pads.size(); ++i)
                d->padSlice[(size_t) i] = jlimit (-1, (int) d->slices.size() - 1, pads[i].getIntValue());
            publish (d);
        }
    }
}

juce::AudioProcessorEditor* ChopperProcessor::createEditor() { return new ChopperEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ChopperProcessor(); }
