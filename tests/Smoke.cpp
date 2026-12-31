// Lokaler Rauchtest: Loop erzeugen, laden, schneiden, spielen, exportieren, Zustand, Oberflaeche rendern
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <cstdio>

using namespace juce;

static File makeLoop (double sr, double bpm, int bars)
{
    const int len = (int) (sr * 60.0 / bpm * 4 * bars);
    AudioBuffer<float> b (2, len);
    b.clear();
    Random rng (7);
    const int step = len / (16 * bars);
    for (int s = 0; s < 16 * bars; ++s)
    {
        const int at = s * step + (s % 2 ? step / 6 : 0);   // etwas Swing
        const bool kick = s % 8 == 0, snare = s % 8 == 4;
        for (int i = 0; i < step && at + i < len; ++i)
        {
            const float t = (float) i / (float) sr;
            float v = 0.0f;
            if (kick)  v += std::sin (2.0f * MathConstants<float>::pi * (50.0f + 120.0f * std::exp (-t * 30.0f)) * t) * std::exp (-t * 9.0f) * 0.9f;
            if (snare) v += (rng.nextFloat() * 2.0f - 1.0f) * std::exp (-t * 18.0f) * 0.6f;
            v += (rng.nextFloat() * 2.0f - 1.0f) * std::exp (-t * 70.0f) * 0.25f;   // Hi-Hat
            b.addSample (0, at + i, v); b.addSample (1, at + i, v * 0.95f);
        }
    }
    auto f = File::getSpecialLocation (File::tempDirectory).getChildFile ("chopper_test_loop.wav");
    f.deleteFile();
    WavAudioFormat wav;
    std::unique_ptr<AudioFormatWriter> w (wav.createWriterFor (new FileOutputStream (f), sr, 2, 24, {}, 0));
    w->writeFromAudioSampleBuffer (b, 0, len);
    return f;
}

struct FakeHead : AudioPlayHead
{
    double ppq = 0.0;
    Optional<PositionInfo> getPosition() const override
    {
        PositionInfo i; i.setBpm (120.0); i.setPpqPosition (ppq); i.setIsPlaying (true);
        i.setTimeSignature (TimeSignature { 4, 4 });
        return i;
    }
};

int main()
{
    ScopedJuceInitialiser_GUI gui;
    int fails = 0;
    auto check = [&] (bool ok, const char* what) { std::printf ("%s  %s\n", ok ? "ok  " : "FAIL", what); if (! ok) ++fails; };

    ChopperProcessor p;
    p.setPlayConfigDetails (0, 2, 48000.0, 512);
    p.prepareToPlay (48000.0, 512);
    auto loop = makeLoop (44100.0, 96.0, 2);
    p.apvts.getParameter ("bars")->setValueNotifyingHost (p.apvts.getParameter ("bars")->convertTo0to1 (1.0f));   // 2 Takte
    check (p.loadFile (loop), "Loop laden");
    auto d = p.getData();
    check (d && d->slices.size() >= 8 && d->slices.size() <= 16, "Transienten: 8-16 Slices");
    std::printf ("      %d Slices, Loop-BPM %.2f\n", (int) d->slices.size(), p.getLoopBpm());
    check (std::abs (p.getLoopBpm() - 96.0) < 0.1, "Loop-BPM 96");

    // Sensitivity-Wirkung
    for (float s : { 0.0f, 0.5f, 1.0f })
    {
        p.apvts.getParameter ("sens")->setValueNotifyingHost (s);
        p.reslice();
        std::printf ("      Sensitivity %.1f -> %d Slices\n", s, (int) p.getData()->slices.size());
    }
    p.apvts.getParameter ("mode")->setValueNotifyingHost (1.0f);   // Grid
    p.reslice();
    check (p.getData()->slices.size() == 16, "Grid: 16 Slices");

    // Spielen
    AudioBuffer<float> out (2, 512);
    MidiBuffer midi;
    float peak = 0.0f; bool finite = true;
    for (int blk = 0; blk < 400; ++blk)
    {
        midi.clear();
        if (blk % 20 == 0) midi.addEvent (MidiMessage::noteOn (1, 36 + (blk / 20) % 16, (uint8) 110), 17);
        p.processBlock (out, midi);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < 512; ++i) { const float v = out.getSample (c, i); finite &= std::isfinite (v); peak = jmax (peak, std::abs (v)); }
    }
    check (finite, "Ausgang ohne NaN/Inf");
    check (peak > 0.05f && peak < 2.0f, "Pads klingen");
    std::printf ("      Spitze %.3f\n", peak);

    // Sends, Effekte, Mute Group
    for (int i = 0; i < 16; ++i)
    {
        p.apvts.getParameter (ChopperIds::ch (i, "dly"))->setValueNotifyingHost (0.6f);
        p.apvts.getParameter (ChopperIds::ch (i, "rm"))->setValueNotifyingHost (0.6f);
        p.apvts.getParameter (ChopperIds::ch (i, "color"))->setValueNotifyingHost (i % 2 ? 0.2f : 0.8f);
        p.apvts.getParameter (ChopperIds::ch (i, "grp"))->setValueNotifyingHost (0.25f);
    }
    p.apvts.getParameter ("dl_fb")->setValueNotifyingHost (1.0f);   // 110 %
    p.apvts.getParameter ("cl_drive")->setValueNotifyingHost (1.0f);
    p.apvts.getParameter ("tr_att")->setValueNotifyingHost (1.0f);
    p.apvts.getParameter ("tr_sus")->setValueNotifyingHost (0.0f);
    peak = 0.0f; finite = true;
    for (int blk = 0; blk < 1500; ++blk)
    {
        midi.clear();
        if (blk % 7 == 0) midi.addEvent (MidiMessage::noteOn (1, 36 + blk % 16, (uint8) 127), 0);
        p.processBlock (out, midi);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < 512; ++i) { const float v = out.getSample (c, i); finite &= std::isfinite (v); peak = jmax (peak, std::abs (v)); }
    }
    check (finite, "Volle Effekte ohne NaN/Inf");
    check (peak < 1.6f, "Clipper haelt den Pegel");
    std::printf ("      Spitze mit Feedback 110 %% und Drive 24 dB: %.3f\n", peak);

    // Export
    auto wavF = p.exportSlice (2);
    check (wavF.existsAsFile() && wavF.getSize() > 1000, "Slice als WAV");
    // Velocity: VEL 0 = alle gleich laut
    {
        auto peakFor = [&] (float velSens, uint8 v)
        {
            ChopperProcessor t;
            t.setPlayConfigDetails (0, 2, 48000.0, 512);
            t.prepareToPlay (48000.0, 512);
            t.loadFile (loop);
            t.apvts.getParameter ("vel")->setValueNotifyingHost (velSens);
            t.apvts.getParameter ("cl_on")->setValueNotifyingHost (0.0f);
            MidiBuffer mb; AudioBuffer<float> o (2, 512); float pk = 0.0f;
            for (int blk = 0; blk < 20; ++blk)
            {
                mb.clear();
                if (blk == 0) mb.addEvent (MidiMessage::noteOn (1, 36, v), 0);
                t.processBlock (o, mb);
                pk = jmax (pk, o.getMagnitude (0, 512));
            }
            return pk;
        };
        const float a1 = peakFor (1.0f, 30), a2 = peakFor (1.0f, 127), b1 = peakFor (0.0f, 30), b2 = peakFor (0.0f, 127);
        check (a1 < a2 * 0.5f, "VEL 100 %: leiser Anschlag leiser");
        check (std::abs (b1 - b2) < 0.01f * b2, "VEL 0 %: gleich laut");
    }

    // Clipper MIX
    p.apvts.getParameter ("cl_mix")->setValueNotifyingHost (0.5f);
    for (int blk = 0; blk < 50; ++blk) { midi.clear(); p.processBlock (out, midi); }
    check (std::isfinite (out.getMagnitude (0, 512)), "Clipper MIX");

    // DRAG TAKE
    {
        auto t = p.exportTake();
        std::unique_ptr<AudioFormatReader> r3 (WavAudioFormat().createReaderFor (t.createInputStream().release(), true));
        check (p.hasTake() && r3 != nullptr && r3->lengthInSamples > 48000, "DRAG TAKE");
    }

    // DRAG TAKE auf Taktgrenzen: 120 BPM, 2 Takte = 4 s
    {
        ChopperProcessor t;
        FakeHead head;
        t.setPlayHead (&head);
        t.setPlayConfigDetails (0, 2, 48000.0, 480);
        t.prepareToPlay (48000.0, 480);
        t.loadFile (loop);
        t.apvts.getParameter ("bars")->setValueNotifyingHost (t.apvts.getParameter ("bars")->convertTo0to1 (1.0f));
        AudioBuffer<float> o (2, 480); MidiBuffer mb;
        head.ppq = 0.37;
        for (int blk = 0; blk < 700; ++blk)   // 7 s
        {
            mb.clear();
            if (blk % 25 == 0) mb.addEvent (MidiMessage::noteOn (1, 36 + blk % 8, (uint8) 100), 0);
            t.processBlock (o, mb);
            head.ppq += 480.0 / 48000.0 * 2.0;
        }
        auto f = t.exportTake();
        std::unique_ptr<AudioFormatReader> r (WavAudioFormat().createReaderFor (f.createInputStream().release(), true));
        check (r != nullptr && std::abs ((double) r->lengthInSamples - 4.0 * 48000.0) < 2.0, "DRAG TAKE: genau 2 Takte auf dem Raster");
        t.setPlayHead (nullptr);
    }

    // Zustand
    p.assignSliceToPad (5, 0);
    MemoryBlock state;
    p.getStateInformation (state);
    ChopperProcessor q;
    q.setStateInformation (state.getData(), (int) state.getSize());
    auto qd = q.getData();
    check (qd && qd->slices == p.getData()->slices, "Zustand: Slices");
    check (qd && qd->padSlice[0] == 5, "Zustand: Pad-Zuordnung");
    check (std::abs (q.apvts.getRawParameterValue ("c1_dly")->load() - 0.6f) < 0.01f, "Zustand: Parameter");

    // 1.4.0: BOUNCE (Alternating Loop)
    {
        auto lenHeld = [&] (bool bounce)
        {
            ChopperProcessor q;
            q.prepareToPlay (48000.0, 512);
            q.loadFile (loop);
            q.apvts.getParameter ("bounce")->setValueNotifyingHost (bounce ? 1.0f : 0.0f);
            q.apvts.getParameter ("gate")->setValueNotifyingHost (1.0f);   // BOUNCE braucht GATE (seit 2.0 aus)
            juce::AudioBuffer<float> b (2, 512);
            int last = 0;
            for (int blk = 0; blk < 300; ++blk)
            {
                juce::MidiBuffer m;
                if (blk == 0) m.addEvent (juce::MidiMessage::noteOn (1, 36, 1.0f), 0);
                if (blk == 250) m.addEvent (juce::MidiMessage::noteOff (1, 36), 0);
                q.processBlock (b, m);
                for (int i = 0; i < 512; ++i)
                    if (std::abs (b.getSample (0, i)) > 0.002f) last = blk * 512 + i;
            }
            return last;
        };
        const int a = lenHeld (false), b = lenHeld (true);
        std::printf ("      Gehaltene Note ohne / mit BOUNCE: %d / %d\n", a, b);
        check (b > a * 2 && b < 251 * 512 + 600, "BOUNCE: laeuft rueckwaerts weiter und stoppt beim Loslassen");
    }

    // 1.3.0: PITCH pro Kanal
    {
        ChopperProcessor r;
        r.prepareToPlay (48000.0, 512);
        r.loadFile (loop);
        auto* pp = r.apvts.getParameter ("c1_pitch");
        check (pp != nullptr, "PITCH: Parameter da");
        pp->setValueNotifyingHost (0.5f);
        check (std::abs (r.apvts.getRawParameterValue ("c1_pitch")->load()) < 0.001f, "PITCH: Mitte = 0 st");
        pp->setValueNotifyingHost (0.55f);
        const float fine = r.apvts.getRawParameterValue ("c1_pitch")->load();
        check (std::abs (fine - 0.12f) < 0.02f, "PITCH: in der Mitte fein (0.12 st)");
        pp->setValueNotifyingHost (1.0f);
        check (std::abs (r.apvts.getRawParameterValue ("c1_pitch")->load() - 12.0f) < 0.01f, "PITCH: Anschlag +12 st");
        // Laenge: +12 st spielt die Slice in halber Zeit, -12 st in doppelter Zeit
        auto lenFor = [&] (float norm)
        {
            ChopperProcessor q;
            q.prepareToPlay (48000.0, 512);
            q.loadFile (loop);
            q.apvts.getParameter ("c1_pitch")->setValueNotifyingHost (norm);
            juce::AudioBuffer<float> b (2, 512);
            int last = 0;
            for (int blk = 0; blk < 200; ++blk)
            {
                juce::MidiBuffer m;
                if (blk == 0) m.addEvent (juce::MidiMessage::noteOn (1, 36, 1.0f), 0);
                q.processBlock (b, m);
                for (int i = 0; i < 512; ++i)
                    if (std::abs (b.getSample (0, i)) > 0.002f) last = blk * 512 + i;
            }
            return last;
        };
        const int l0 = lenFor (0.5f), lUp = lenFor (1.0f), lDn = lenFor (0.0f);
        std::printf ("      Laenge 0 / +12 / -12 st: %d / %d / %d\n", l0, lUp, lDn);
        check (lUp < l0 * 0.65 && lDn > l0 * 1.4, "PITCH: Varispeed (Laenge aendert sich)");
        // Snapshot nimmt Pitch mit
        pp->setValueNotifyingHost (0.7f);
        const float want = r.apvts.getRawParameterValue ("c1_pitch")->load();
        r.saveSnapshot ("PitchTest");
        pp->setValueNotifyingHost (0.5f);
        auto snaps = r.getSnapshots();
        int idx = -1; for (int i = 0; i < (int) snaps->size(); ++i) if ((*snaps)[(size_t) i].name == "PitchTest") idx = i;
        check (idx >= 0, "PITCH: Snapshot gespeichert");
        if (idx >= 0)
        {
            r.recallSnapshot (idx);
            check (std::abs (r.apvts.getRawParameterValue ("c1_pitch")->load() - want) < 0.02f, "PITCH: Snapshot stellt Pitch her");
            r.deleteSnapshot ("PitchTest");
        }
    }

    // 1.2.1: Eject, Init, BARS-Erkennung
    {
        ChopperProcessor r;
        r.prepareToPlay (48000.0, 512);
        r.setHostBpm (96.0 * 2.0);
        auto* bp = r.apvts.getParameter ("bars");
        // gleich laute Schlaege (Shaker): SENSITIVITY muss trotzdem wirken
        {
            juce::AudioBuffer<float> sh (1, 96000);
            sh.clear();
            juce::Random rnd (7);
            for (int h = 0; h < 16; ++h)
                for (int i = 0; i < 1500; ++i)
                    sh.setSample (0, h * 6000 + i, (rnd.nextFloat() * 2.0f - 1.0f) * std::exp (-i / 300.0f) * 0.8f);
            auto an = Slicer::analyse (sh, 48000.0);
            Slicer::Settings s0; s0.transientMode = true; s0.sensitivity = 0.015f;
            Slicer::Settings s1 = s0; s1.sensitivity = 0.25f;
            Slicer::Settings s2 = s0; s2.sensitivity = 1.0f;
            auto a = Slicer::computeSlices (sh, 48000.0, an, s0).active;
            auto b = Slicer::computeSlices (sh, 48000.0, an, s1).active;
            auto c = Slicer::computeSlices (sh, 48000.0, an, s2).active;
            std::printf ("      Shaker: %d / %d / %d Slices\n", (int) a.size(), (int) b.size(), (int) c.size());
            check (a.size() < b.size() && b.size() < c.size(), "1.2.1: SENSITIVITY bei gleich lauten Schlaegen");
            bool quarter = true;
            for (int q : a) if (q % 24000 > 200 && q % 24000 < 23800) quarter = false;
            check (quarter, "1.2.1: wenige Slices landen auf den Vierteln");
        }
        check (r.loadFile (loop, true), "1.2.1: Laden mit BARS-Erkennung");
        std::printf ("      BARS-Index %d, Loop %.1f BPM\n", (int) bp->convertFrom0to1 (bp->getValue()), r.getLoopBpm());
        check (std::abs (r.getLoopBpm() - 192.0) < 1.0, "1.2.1: BARS passt zum Host-Tempo");
        r.unloadSample();
        check (r.getData() == nullptr, "1.2.1: Sample ausgeworfen");
        juce::AudioBuffer<float> b (2, 512); juce::MidiBuffer mm; mm.addEvent (juce::MidiMessage::noteOn (1, 36, 1.0f), 0);
        r.processBlock (b, mm);
        check (b.getMagnitude (0, 512) == 0.0f, "1.2.1: leerer Slot bleibt still");
        r.loadFile (loop);
        r.apvts.getParameter ("c1_dly")->setValueNotifyingHost (0.8f);
        r.initAll();
        check (r.getData() == nullptr && r.apvts.getRawParameterValue ("c1_dly")->load() < 0.01f, "1.2.1: INIT leert Slot und Regler");
    }

    // 1.2.0: Snapshots, DEPTH, LINK
    {
        ChopperProcessor g;
        g.setPlayConfigDetails (0, 2, 48000.0, 512);
        g.prepareToPlay (48000.0, 512);
        g.apvts.getParameter ("bars")->setValueNotifyingHost (g.apvts.getParameter ("bars")->convertTo0to1 (1.0f));
        g.loadFile (loop);
        g.apvts.getParameter ("mode")->setValueNotifyingHost (1.0f);
        g.reslice();
        auto real = [&] (const char* id) { auto* q = g.apvts.getParameter (id); return q->convertFrom0to1 (q->getValue()); };
        auto set  = [&] (const char* id, float v) { auto* q = g.apvts.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); };
        auto hand = [&] (const char* id, float v) { auto* q = g.apvts.getParameter (id); q->beginChangeGesture(); q->setValueNotifyingHost (q->convertTo0to1 (v)); q->endChangeGesture(); };
        auto near = [] (float a, float b) { return std::abs (a - b) < 0.05f; };
        auto l = g.getSnapshots();
        check (l && l->size() >= 6 && (*l)[1].name == "DOWNBEAT", "Snapshots: 6 Grooves");
        g.recallSnapshot (1);   // DOWNBEAT 0 -8 -4 -8, Slices auf Achteln
        check (near (real ("c1_vol"), 0.0f) && near (real ("c2_vol"), -4.0f), "Groove: Fader nach Position im Schlag");
        set ("gr_depth", 0.5f);
        check (near (real ("c2_vol"), -2.0f), "DEPTH 50 %");
        set ("c1_vol", -3.0f);
        check (g.snapEdited.load(), "Snapshot als veraendert markiert");
        set ("gr_depth", 1.0f);
        check (near (real ("c1_vol"), -3.0f) && near (real ("c2_vol"), -4.0f), "DEPTH relativ, eigene Fader bleiben");
        g.undoSnapshot();
        check (near (real ("c2_vol"), 0.0f) && g.currentSnap.load() == -1, "Snapshot rueckgaengig");

        hand ("link", 1.0f);
        hand ("c2_vol", -10.0f);
        hand ("c12_rm", 0.4f);
        check (near (real ("c10_vol"), -10.0f) && near (real ("c4_rm"), 0.4f), "LINK koppelt A und B");
        set ("c3_vol", -30.0f);
        check (near (real ("c11_vol"), 0.0f), "LINK: Automation bleibt pro Kanal");
        hand ("link", 0.0f);
        hand ("c2_vol", -20.0f);
        check (near (real ("c10_vol"), -10.0f), "LINK aus: getrennt");

        // eigener Snapshot
        set ("c5_rm", 0.7f); set ("dl_fb", 80.0f); set ("c3_color", -0.5f);
        check (g.saveSnapshot ("Smoke Test"), "Snapshot speichern");
        int idx = -1; l = g.getSnapshots();
        for (int i = 0; i < (int) l->size(); ++i) if ((*l)[(size_t) i].name == "Smoke Test") idx = i;
        check (idx >= 6 && g.currentSnap.load() == idx, "Snapshot in der Liste");
        set ("c5_rm", 0.0f); set ("dl_fb", 20.0f); set ("c3_color", 0.0f);
        g.recallSnapshot (idx);
        check (near (real ("c5_rm"), 0.7f) && near (real ("dl_fb"), 80.0f) && near (real ("c3_color"), -0.5f), "Snapshot abrufen: Sends, Color, Delay");

        // per MIDI-Note: SHUFFLE (Index 3) auf D#3
        AudioBuffer<float> o (2, 512);
        MidiBuffer mm; mm.addEvent (MidiMessage::noteOn (1, 60 + 3, (uint8) 100), 10);
        g.processBlock (o, mm);
        check (g.currentSnap.load() == 3 && near (real ("c2_vol"), -5.0f), "Snapshot per MIDI-Note");
        MemoryBlock st; g.getStateInformation (st);
        ChopperProcessor h; h.setStateInformation (st.getData(), (int) st.getSize());
        check (h.currentSnap.load() == 3, "Zustand: aktueller Snapshot");
        g.deleteSnapshot ("Smoke Test");
        bool gone = true; for (auto& sn : *g.getSnapshots()) if (sn.name == "Smoke Test") gone = false;
        check (gone, "Snapshot loeschen");
    }

    // 1.3.0: Marker von Hand, Lock, 16er-Prioritaet, Zoom
    {
        ChopperProcessor mq;
        mq.setPlayConfigDetails (0, 2, 48000.0, 512);
        mq.prepareToPlay (48000.0, 512);
        auto setP = [&mq] (const char* id, float v) { auto* pp = mq.apvts.getParameter (id); pp->setValueNotifyingHost (pp->convertTo0to1 (v)); };
        setP ("mode", 0.0f);
        setP ("sens", 0.5f);
        check (mq.loadFile (loop), "1.3: Laden");
        auto d = mq.getData();
        const int len = d->length();
        // Marker mitten zwischen zwei Slices setzen (ohne Nulldurchgang) -> gesperrt
        const int s0 = d->slices[2], s1 = d->sliceEnd (2);
        const int at = s0 + (s1 - s0) / 2 + 13;
        mq.addMarker (at, false);
        d = mq.getData();
        check (d->isLocked (at) && std::find (d->slices.begin(), d->slices.end(), at) != d->slices.end(), "1.3: Doppelklick setzt gesperrten Marker, exakt");
        // Sensitivity ganz runter: nur noch 0 und der gesperrte Marker
        setP ("sens", 0.0f); mq.reslice();
        d = mq.getData();
        std::printf ("      SENS 0: %d Slices\n", (int) d->slices.size());
        check (d->slices.size() == 2 && d->slices[1] == at, "1.3: SENSITIVITY 0 laesst nur gesperrte Marker");
        setP ("sens", 1.0f); mq.reslice();
        d = mq.getData();
        check ((int) d->slices.size() == 16 && d->isLocked (at)
               && std::find (d->slices.begin(), d->slices.end(), at) != d->slices.end(), "1.3: gesperrter Marker bleibt bei voller SENSITIVITY aktiv");
        std::printf ("      SENS 1: %d aktiv, %d grau\n", (int) d->slices.size(), (int) d->inactive.size());
        check (! d->inactive.empty(), "1.3: Marker ueber 16 werden grau gezeigt");
        // automatischen Marker verschieben -> gesperrt, alter Platz bleibt frei
        int autoM = -1;
        for (size_t i = 1; i < d->slices.size(); ++i) if (! d->isLocked (d->slices[i])) { autoM = d->slices[i]; break; }
        mq.moveMarker (autoM, autoM + 300, false);
        d = mq.getData();
        check (d->isLocked (autoM + 300) && std::find (d->slices.begin(), d->slices.end(), autoM) == d->slices.end(), "1.3: verschobener Marker wird gesperrt");
        // automatischen Marker loeschen -> kommt nicht wieder
        int del = -1;
        for (size_t i = 1; i < d->slices.size(); ++i) if (! d->isLocked (d->slices[i])) { del = d->slices[i]; break; }
        mq.deleteMarker (del);
        setP ("sens", 0.9f); mq.reslice(); setP ("sens", 1.0f); mq.reslice();
        d = mq.getData();
        bool back = false;
        for (int v : d->slices) if (std::abs (v - del) < 1000) back = true;
        check (! back, "1.3: geloeschter Marker kommt nicht wieder");
        // 1.3.1: nichts rueckt nach, Start-Marker frei, Lock all
        {
            setP ("sens", 0.7f); mq.reslice();
            auto before = mq.getData()->slices;
            int victim = -1;
            for (size_t i = 1; i < before.size(); ++i) if (! mq.getData()->isLocked (before[i])) { victim = before[i]; break; }
            mq.deleteMarker (victim);
            auto after = mq.getData()->slices;
            auto expect = before; expect.erase (std::find (expect.begin(), expect.end(), victim));
            check (after == expect, "1.3.1: Loeschen laesst keinen anderen Marker nachruecken");
            before = after;
            int mv = -1;
            for (size_t i = 1; i < before.size(); ++i) if (! mq.getData()->isLocked (before[i])) { mv = before[i]; break; }
            mq.moveMarker (mv, mv + 211, false);
            after = mq.getData()->slices;
            expect = before; *std::find (expect.begin(), expect.end(), mv) = mv + 211; std::sort (expect.begin(), expect.end());
            check (after == expect, "1.3.1: Verschieben laesst keinen anderen Marker nachruecken");
            mq.deleteMarker (0);
            auto dd = mq.getData();
            check (dd->slices.front() > 0 && dd->slices.size() == after.size() - 1, "1.3.1: Start-Marker loeschbar, Marker 2 wird zur 1");
            setP ("sens", 0.9f); mq.reslice(); setP ("sens", 0.7f); mq.reslice();
            check (mq.getData()->slices.front() > 0, "1.3.1: Start bleibt weg, auch nach SENSITIVITY");
            mq.lockAllMarkers();
            dd = mq.getData();
            bool all = true;
            for (int v : dd->slices) if (! dd->isLocked (v)) all = false;
            check (all, "1.3.1: Lock all");
            setP ("sens", 0.0f); mq.reslice();
            check (mq.getData()->slices == dd->slices, "1.3.1: nach Lock all bleibt alles bei SENSITIVITY 0");
            mq.resetMarkers();
            check (mq.getData()->slices.front() == 0, "1.3.1: Reset holt den Start zurueck");
            setP ("sens", 1.0f); mq.reslice();
        }
        // 1.3.1: Vorhoeren stoppt beim Loslassen
        {
            juce::AudioBuffer<float> pb (2, 512); juce::MidiBuffer pm;
            setP ("tr_on", 0.0f); setP ("dl_ret", -60.0f); setP ("rm_ret", -60.0f);
            mq.previewSlice (0);
            for (int k = 0; k < 4; ++k) { pb.clear(); mq.processBlock (pb, pm); }
            const float on = pb.getMagnitude (0, 512);
            mq.stopPreview();
            for (int k = 0; k < 4; ++k) { pb.clear(); mq.processBlock (pb, pm); }
            const float off = pb.getMagnitude (0, 512);
            std::printf ("      Vorhoeren %.3f -> %.5f\n", on, off);
            check (on > 0.001f && off < 0.001f, "1.3.1: Vorhoeren stoppt beim Loslassen");
        }
        // 1.5.0: GATE - Slice spielt nur so lange wie die Note
        {
            setP ("sens", 0.0f); mq.resetMarkers(); mq.reslice();   // eine lange Slice
            mq.addMarker (mq.getData()->length() / 2, true);
            auto run = [&] (bool gate)
            {
                setP ("gate", gate ? 1.0f : 0.0f);
                juce::AudioBuffer<float> pb (2, 512);
                juce::MidiBuffer on;  on.addEvent (juce::MidiMessage::noteOn (1, 36, 1.0f), 0);
                juce::MidiBuffer off; off.addEvent (juce::MidiMessage::noteOff (1, 36), 0);
                juce::MidiBuffer none;
                pb.clear(); mq.processBlock (pb, on);
                pb.clear(); mq.processBlock (pb, off);
                for (int k = 0; k < 6; ++k) { pb.clear(); mq.processBlock (pb, none); }
                return pb.getMagnitude (0, 512);
            };
            const float g1 = run (true), g0 = run (false);
            std::printf ("      GATE an %.5f, aus %.4f\n", g1, g0);
            check (g1 < 0.001f && g0 > 0.001f, "1.5: GATE stoppt die Slice bei Note-Off");
            // Klick auf ein Pad: halten klingt weiter, loslassen stoppt (nur mit GATE)
            auto click = [&] (bool gate, bool release)
            {
                setP ("gate", gate ? 1.0f : 0.0f);
                juce::AudioBuffer<float> pb (2, 512);
                juce::MidiBuffer none;
                for (int k = 0; k < 400; ++k) { pb.clear(); mq.processBlock (pb, none); }   // Vorheriges ausklingen lassen
                mq.triggerPad (0, 1.0f);
                pb.clear(); none.clear(); mq.processBlock (pb, none);
                if (release) mq.releasePad (0);
                for (int k = 0; k < 7; ++k) { pb.clear(); none.clear(); mq.processBlock (pb, none); }
                return pb.getMagnitude (0, 512);
            };
            const float held = click (true, false), rel = click (true, true), noGate = click (false, true);
            std::printf ("      Pad-Klick: gehalten %.4f, losgelassen %.5f, ohne GATE %.4f\n", held, rel, noGate);
            check (held > 0.001f && rel < 0.001f && noGate > 0.001f, "GATE stoppt die Slice beim Loslassen des Pads");
            setP ("gate", 1.0f);
        }
        // 17 gesperrte Marker: 16 aktiv (inkl. Anfang), Rest grau
        for (int k = 1; k <= 20; ++k) mq.addMarker (k * (len / 21) + 7, false);
        d = mq.getData();
        check ((int) d->slices.size() == 16 && ! d->inactive.empty(), "1.3: hoechstens 16 aktiv, auch mit vielen gesperrten");
        // Zustand speichern und laden
        MemoryBlock st; mq.getStateInformation (st);
        ChopperProcessor q2; q2.prepareToPlay (48000.0, 512); q2.setStateInformation (st.getData(), (int) st.getSize());
        auto d2 = q2.getData();
        check (d2 != nullptr && d2->locked == d->locked && d2->slices == d->slices && d2->removed == d->removed, "1.3: Marker und Locks im Projekt gespeichert");
        mq.resetMarkers();
        d = mq.getData();
        check (d->locked.empty() && d->removed.empty(), "1.3: Reset markers");
        // Grid: weiterhin direkte Bearbeitung, keine Locks
        setP ("mode", 1.0f); mq.reslice();
        mq.addMarker (len / 3, true);
        d = mq.getData();
        check (d->locked.empty() && (int) d->slices.size() == 16, "1.3: Grid ohne Locks, 16 bleibt Grenze");

        // Editor gezoomt rendern
        setP ("mode", 0.0f); setP ("sens", 0.6f); mq.reslice();
        mq.addMarker (d->length() / 5, true);
        std::unique_ptr<AudioProcessorEditor> ed (mq.createEditor());
        ed->setSize (ChopperEditor::W, ChopperEditor::H);
        if (auto* ce = dynamic_cast<ChopperEditor*> (ed.get())) ce->refreshAll();
        WaveView* wv = nullptr;
        std::function<void (Component*)> find = [&] (Component* c)
        {
            if (auto* w = dynamic_cast<WaveView*> (c)) wv = w;
            for (auto* ch : c->getChildren()) find (ch);
        };
        find (ed.get());
        check (wv != nullptr, "1.3: Display gefunden");
        auto shot = [&] (const char* name)
        {
            auto img = ed->createComponentSnapshot (ed->getLocalBounds());
            File f (String ("/home/claude/chopper-shots/") + name);
            f.getParentDirectory().createDirectory(); f.deleteFile();
            FileOutputStream os (f); PNGImageFormat().writeImageToStream (img, os);
        };
        shot ("zoom0.png");
        if (wv != nullptr)
        {
            MouseWheelDetails w {}; w.deltaY = 0.5f;
            auto ev = MouseEvent (Desktop::getInstance().getMainMouseSource(), { (float) wv->getWidth() * 0.2f, 50.0f },
                                  ModifierKeys(), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, wv, wv, Time(), {}, Time(), 1, false);
            wv->mouseWheelMove (ev, w);
            shot ("zoom1.png");
            for (int k = 0; k < 4; ++k) wv->mouseWheelMove (ev, w);
            shot ("zoom2.png");
            // 1.3.2: Klick aufs Nummern-Schild setzt keinen neuen Marker
            wv->zoomAll();
            auto dz = mq.getData();
            const size_t n0 = dz->slices.size(), l0 = dz->locked.size();
            const int target = dz->slices[n0 / 2];
            const float tx = (float) ((double) target / dz->length() * wv->getWidth()) + 12.0f;
            auto click = MouseEvent (Desktop::getInstance().getMainMouseSource(), { tx, 8.0f },
                                     ModifierKeys(), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, wv, wv, Time(), { tx, 8.0f }, Time(), 1, false);
            wv->mouseDown (click); wv->mouseUp (click);
            dz = mq.getData();
            check (dz->slices.size() == n0 && dz->locked.size() == l0, "1.3.2: Klick aufs Schild setzt keinen Marker");
            const size_t c0 = dz->slices.size();
            mq.addMarker (target + 100, false);
            check (mq.getData()->slices.size() == c0, "1.3.2: kein Marker direkt neben einem bestehenden");
        }
    }

    // Oberflaeche in allen Themes rendern
    for (int t = 0; t < 4; ++t)
    {
        p.apvts.getParameter ("theme")->setValueNotifyingHost (p.apvts.getParameter ("theme")->convertTo0to1 ((float) t));
        std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
        ed->setSize (ChopperEditor::W, ChopperEditor::H);
        auto img = ed->createComponentSnapshot (ed->getLocalBounds());
        auto f = File ("/home/claude/chopper-shots/theme" + String (t) + ".png");
        f.getParentDirectory().createDirectory();
        f.deleteFile();
        FileOutputStream os (f);
        PNGImageFormat().writeImageToStream (img, os);
        check (img.getWidth() == ChopperEditor::W, "Editor rendert");
    }
    {
        // sauberer Screenshot fuers Handbuch
        ChopperProcessor c;
        c.setPlayConfigDetails (0, 2, 48000.0, 512);
        c.prepareToPlay (48000.0, 512);
        c.apvts.getParameter ("bars")->setValueNotifyingHost (c.apvts.getParameter ("bars")->convertTo0to1 (1.0f));
        c.loadFile (loop);
        c.apvts.getParameter ("c3_dly")->setValueNotifyingHost (0.45f);
        c.apvts.getParameter ("c2_color")->setValueNotifyingHost (0.35f);
        c.apvts.getParameter ("c5_rm")->setValueNotifyingHost (0.3f);
        c.apvts.getParameter ("c3_grp")->setValueNotifyingHost (0.25f);
        c.apvts.getParameter ("c4_grp")->setValueNotifyingHost (0.25f);
        c.recallSnapshot (3);
        std::unique_ptr<AudioProcessorEditor> ed (c.createEditor());
        ed->setSize (ChopperEditor::W, ChopperEditor::H);
        auto img = ed->createComponentSnapshot (ed->getLocalBounds());
        File f ("/home/claude/chopper-shots/manual.png");
        f.deleteFile();
        FileOutputStream os (f);
        PNGImageFormat().writeImageToStream (img, os);
    }
    // KEYBOARD RANGE: Standard, Learn, Speichern, alte Projekte
    {
        const File df = KeyRange::defaultFile(); const String had = df.existsAsFile() ? df.loadFileAsString() : String(); df.deleteFile();
        auto hits = [] (ChopperProcessor& x) { int h = 0; for (int i = 0; i < 16; ++i) h += x.padHits[(size_t) i].load() << i; return h; };
        auto one = [] (ChopperProcessor& x, int n) { AudioBuffer<float> b (2, 512); MidiBuffer m; m.addEvent (MidiMessage::noteOn (1, n, 1.0f), 0); b.clear(); x.processBlock (b, m); };
        ChopperProcessor q; q.setPlayConfigDetails (0, 2, 48000.0, 512); q.prepareToPlay (48000.0, 512); q.loadFile (loop);
        one (q, 36); check (hits (q) == 1, "KEYBOARD RANGE: Standard C1");
        q.keyRange.set (60); int h0 = hits (q); one (q, 60); one (q, 36); check (hits (q) - h0 == 1, "KEYBOARD RANGE: Pad 1 auf C3, C1 stumm");
        h0 = hits (q); q.triggerPad (2, 1.0f); one (q, 0); check (hits (q) - h0 == 4, "KEYBOARD RANGE: Maus spielt weiter das richtige Pad");
        MemoryBlock st; q.getStateInformation (st); { ChopperProcessor w; w.setStateInformation (st.getData(), (int) st.getSize()); check (w.keyRange.note() == 60, "KEYBOARD RANGE: im Projekt gespeichert"); }
        q.keyRange.handle (9005, "Pad 1"); q.triggerPad (0, 1.0f); one (q, 53); check (q.keyRange.note() == 53 && ! q.keyRange.isLearning(), "KEYBOARD RANGE: Learn nimmt die Taste, nicht die Maus");
        q.keyRange.set (36);
        { auto* sp = q.apvts.getParameter ("seq_pat"); q.keyRange.set (48); one (q, 52); const float a = sp->getValue(); one (q, 66); check (a == 0.0f && std::abs (sp->convertFrom0to1 (sp->getValue()) - 2.0f) < 0.1f, "KEYBOARD RANGE: Patterns wandern mit"); q.keyRange.set (36); }
        KeyRange::writeDefault (60); { ChopperProcessor w; check (w.keyRange.note() == 60, "KEYBOARD RANGE: neue Instanz startet mit dem Standard");
            auto xml = AudioProcessor::getXmlFromBinary (st.getData(), (int) st.getSize()); if (auto* u = xml->getChildByName ("UI")) u->removeAttribute ("keyBase");
            MemoryBlock old; AudioProcessor::copyXmlToBinary (*xml, old); w.setStateInformation (old.getData(), (int) old.getSize()); check (w.keyRange.note() == 36, "KEYBOARD RANGE: altes Projekt bleibt auf C1"); }
        if (had.isNotEmpty()) df.replaceWithText (had); else df.deleteFile();
    }
    std::printf (fails == 0 ? "\nALLE TESTS OK\n" : "\n%d FEHLER\n", fails);
    return fails;
}
