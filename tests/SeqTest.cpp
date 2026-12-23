// Test des Sequencers: Engine, Zeitgenauigkeit, Export, Zustand
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <cstdio>
#include <set>
using namespace juce;

static File makeLoop (double sr, double bpm)   // 1 Takt, 16 klar unterscheidbare Toene
{
    const int len = (int) (sr * 60.0 / bpm * 4);
    AudioBuffer<float> b (2, len); b.clear();
    for (int s = 0; s < 16; ++s)
        for (int i = 0; i < len / 16; ++i)
        {
            const float t = (float) i / (float) sr;
            const float v = std::sin (6.2831853f * (300.0f + 100.0f * (float) s) * t) * std::exp (-t * 25.0f) * 0.7f;
            b.addSample (0, s * (len / 16) + i, v); b.addSample (1, s * (len / 16) + i, v);
        }
    auto f = File::getSpecialLocation (File::tempDirectory).getChildFile ("chopper_seq_loop.wav");
    f.deleteFile();
    std::unique_ptr<AudioFormatWriter> w (WavAudioFormat().createWriterFor (new FileOutputStream (f), sr, 2, 24, {}, 0));
    w->writeFromAudioSampleBuffer (b, 0, len);
    return f;
}
static AudioBuffer<float> readWav (const File& f)
{
    std::unique_ptr<AudioFormatReader> r (WavAudioFormat().createReaderFor (f.createInputStream().release(), true));
    if (r == nullptr) return {};
    AudioBuffer<float> b (2, (int) r->lengthInSamples);
    r->read (&b, 0, (int) r->lengthInSamples, 0, true, true);
    return b;
}
struct Head : AudioPlayHead
{
    double ppq = 0.0, bpm = 123.0; bool play = true;
    Optional<PositionInfo> getPosition() const override
    { PositionInfo i; i.setBpm (bpm); i.setPpqPosition (ppq); i.setIsPlaying (play); i.setTimeSignature (TimeSignature { 4, 4 }); return i; }
};

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui;
    if (argc > 1 && String (argv[1]) == "window") { Component c; c.setSize (100, 100); c.addToDesktop (0); c.setVisible (true); MessageManager::getInstance()->runDispatchLoopUntil (300); std::printf ("window ok\n"); return 0; }
    int fails = 0;
    auto check = [&] (bool ok, const char* what) { std::printf ("%s  %s\n", ok ? "ok  " : "FAIL", what); if (! ok) ++fails; };
    auto loop = makeLoop (48000.0, 120.0);

    // --- Engine -------------------------------------------------------------
    {
        cq::Step s; s.on = true; s.rev = true; s.pad = 13; s.pitch = -12; s.vel = 127; s.chance = 55; s.ratchet = 4; s.lenQ = 64;
        check (cq::Step::unpack (s.pack()) == s, "Step packen/auspacken");
        std::vector<cq::SliceHit> h; for (int i = 0; i < 16; ++i) h.push_back ({ i / 16.0, i });
        auto o = cq::makeOriginal (h);
        bool id = true; for (int i = 0; i < 16; ++i) id &= o[(size_t) i].on && o[(size_t) i].pad == i && o[(size_t) i].lenQ == 4;
        check (id, "ORIGINAL: Slice i auf Step i");
        check (cq::makeChop (o, 0.0f, 0.5f, 99u) == o, "CHOP mit AMOUNT 0 = Original");
        int diffLo = 0, diffHi = 0, onLo = 0, onHi = 0;
        for (std::uint32_t sd = 1; sd <= 200; ++sd)
        {
            auto a = cq::makeChop (o, 0.2f, 0.5f, sd * 7919u), b = cq::makeChop (o, 1.0f, 0.5f, sd * 7919u), c = cq::makeChop (o, 0.5f, 0.1f, sd * 7919u);
            for (size_t i = 0; i < 16; ++i) { diffLo += a[i].pad != o[i].pad; diffHi += b[i].pad != o[i].pad; onLo += c[i].on; onHi += b[i].on; }
        }
        std::printf ("      andere Slices bei 20 / 100 %%: %.1f / %.1f von 16, Hits bei DENSITY 10 %%: %.1f\n", diffLo / 200.0, diffHi / 200.0, onLo / 200.0);
        check (diffLo < diffHi / 2 && onLo < onHi * 0.7, "AMOUNT und DENSITY wirken");

        // jede Blockgroesse liefert dieselben Anschlaege, keiner doppelt, keiner fehlt
        auto p = cq::makeChop (o, 1.0f, 0.8f, 4242u);
        auto run = [&] (int block, int rate, int len, int order)
        {
            cq::Config c; c.pattern = &p; c.kick = true; c.kickPat = 4; c.ghost = 0.6f; c.fillBars = 4; c.swing = 0.62f; c.rate = rate; c.len = len; c.order = order;
            const double spb = 60.0 / 123.0 * 44100.0;
            std::vector<cq::Hit> out; out.reserve (100000);
            const int total = (int) (spb * 32);
            double beat = 0.0;
            for (int pos = 0; pos < total; pos += block)
            {
                const int n = std::min (block, total - pos);
                std::vector<cq::Hit> v; v.reserve (20000);
                const double e = (pos + n) / spb;
                cq::collect (c, beat, e, spb, 0, n, v);
                beat = e;
                for (auto x : v) { x.offset += pos; out.push_back (x); }
            }
            return out;
        };
        bool same = true; size_t cnt = 0;
        for (int rate = 0; rate < cq::kRates; ++rate)
            for (int order = 0; order < 4; ++order)
                for (int len : { 16, 7, 1 })
                {
                    auto ref = run (1 << 24, rate, len, order);
                    cnt += ref.size();
                    for (int bl : { 1, 32, 441, 512, 4096 })
                    {
                        if (bl == 1 && (rate != 4 || len != 16)) continue;
                        auto t = run (bl, rate, len, order);
                        if (t.size() != ref.size()) { same = false; continue; }
                        long sr = 0, st = 0; for (auto& x : ref) sr += x.offset; for (auto& x : t) st += x.offset;
                        if (std::labs (sr - st) > (long) ref.size()) same = false;
                    }
                }
        std::printf ("      %d Anschlaege geprueft\n", (int) cnt);
        check (same && cnt > 5000, "Blockgroesse egal: nichts doppelt, nichts verloren");
    }

    // --- Plugin in der DAW ----------------------------------------------------
    auto setp = [] (ChopperProcessor& p, const String& id, float v) { auto* q = p.apvts.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); };
    {
        ChopperProcessor p; Head head; head.bpm = 120.0;
        p.setPlayHead (&head);
        p.setPlayConfigDetails (0, 2, 48000.0, 480); p.prepareToPlay (48000.0, 480);
        setp (p, "mode", 1.0f); setp (p, "bars", 0.0f); setp (p, "vel", 0.0f); setp (p, "cl_on", 0.0f);   // ohne Level-Einfluss und Clipper: 1:1 vergleichbar
        check (p.loadFile (loop), "Loop laden");
        bool id = true; for (int i = 0; i < 16; ++i) id &= p.getStep (0, i).on && p.getStep (0, i).pad == i;
        { String t; for (int v : p.getData()->slices) t << (v - (int) std::lround (v / 6000.0) * 6000) << " "; std::printf ("      Marker neben dem Raster (Samples): %s\n", t.toRawUTF8()); }
        check (id && ! (p.getPattern (1) == p.getPattern (0)) && ! (p.getPattern (3) == p.getPattern (1)), "Erster Loop: A Original, B-D Varianten");

        AudioBuffer<float> o (2, 480); MidiBuffer m;
        AudioBuffer<float> rec (2, 96000);
        auto src = readWav (loop);
        head.ppq = 0.0;
        for (int b = 0; b < 200; ++b) { m.clear(); p.processBlock (o, m); for (int c = 0; c < 2; ++c) rec.copyFrom (c, b * 480, o, c, 0, 480); head.ppq += 480.0 / 24000.0; }
        setp (p, "cl_on", 1.0f);
        double err = 0.0, en = 0.0;
        for (int i = 0; i < 90000; ++i) { const double a = rec.getSample (0, i), q = src.getSample (0, i); err += (a - q) * (a - q); en += q * q; }
        std::printf ("      Pattern A gegen Loop: Abweichung %.1f dB\n", 10.0 * std::log10 (err / en));
        check (err / en < 0.02, "Pattern A spielt den Loop sample-genau nach");

        head.play = false; m.clear();
        for (int b = 0; b < 30; ++b) p.processBlock (o, m);
        check (o.getMagnitude (0, 480) < 1.0e-4f && p.shownStep.load() == -1, "DAW stoppt: Sequencer stoppt");
        p.setPlay (true);
        for (int b = 0; b < 5; ++b) p.processBlock (o, m);
        check (o.getMagnitude (0, 480) > 0.01f, "PLAY laeuft ohne DAW-Transport");
        p.setPlay (false);
        for (int b = 0; b < 30; ++b) p.processBlock (o, m);
        // KEYS
        setp (p, "seq_trig", 1.0f);
        m.addEvent (MidiMessage::noteOn (1, 53, 1.0f), 100); p.processBlock (o, m); m.clear();
        for (int b = 0; b < 5; ++b) p.processBlock (o, m);
        check (o.getMagnitude (0, 480) > 0.005f, "KEYS: gehaltene Taste spielt");
        m.addEvent (MidiMessage::noteOff (1, 53), 0); p.processBlock (o, m); m.clear();
        for (int b = 0; b < 30; ++b) p.processBlock (o, m);
        check (o.getMagnitude (0, 480) < 1.0e-4f, "KEYS: Loslassen stoppt");
        setp (p, "seq_trig", 0.0f);
        m.addEvent (MidiMessage::noteOn (1, 54, 1.0f), 0); p.processBlock (o, m); m.clear();
        check (p.currentPattern() == 2, "Pattern-Wechsel per MIDI-Note");
        setp (p, "seq_pat", 0.0f);

        // Exporte
        p.setHostBpm (120.0);
        setp (p, "x_bars", 1.0f);
        auto a = readWav (p.exportSequence (false)), k = readWav (p.exportSequence (true));
        check (a.getNumSamples() == 192000 && k.getNumSamples() == 192000, "DRAG LOOP / + KICK: genau 2 Takte");
        double low = 0; for (int i = 0; i < 192000; ++i) low += std::abs (k.getSample (0, i) - a.getSample (0, i));
        check (a.getMagnitude (0, 192000) > 0.1f && low > 1000.0, "Kick nur in + KICK");
        std::printf ("      Spitze ohne / mit Kick %.2f / %.2f\n", a.getMagnitude (0, 192000), k.getMagnitude (0, 192000));
        check (k.getMagnitude (0, 192000) <= 1.0f, "Mit Kick nicht ueber 0 dB");
        setp (p, "k_on", 1.0f);
        auto mf = p.exportSequenceMidi();
        FileInputStream is (mf); MidiFile rd; rd.readFrom (is);
        int notes = 0, kicks = 0; for (auto* ev : *rd.getTrack (0)) if (ev->message.isNoteOn()) { ++notes; kicks += ev->message.getNoteNumber() == 35; }
        std::printf ("      MIDI: %d Noten, davon %d Kick\n", notes, kicks);
        check (kicks == 8 && notes == 40, "DRAG MIDI: Sequenz und Kick");

        // Bearbeiten, Undo, Zustand
        auto before = p.getPattern (0);
        p.chopPattern (0); check (! (p.getPattern (0) == before), "CHOP IT aendert das Pattern");
        p.undoPattern();   check (p.getPattern (0) == before, "UNDO");
        p.chopPattern (3); setp (p, "p4_len", 11.0f); setp (p, "p4_rate", 6.0f);
        MemoryBlock st; p.getStateInformation (st);
        ChopperProcessor q; q.setStateInformation (st.getData(), (int) st.getSize());
        bool eq = true; for (int i = 0; i < 4; ++i) eq &= q.getPattern (i) == p.getPattern (i);
        check (eq && q.apvts.getRawParameterValue ("p4_len")->load() == 11.0f, "Zustand: alle Patterns");
        auto keep = p.getPattern (3); p.loadFile (loop);
        check (p.getPattern (3) == keep, "Neuer Loop behaelt bearbeitete Patterns");
        p.initAll(); check (! p.getStep (0, 0).on, "INIT leert die Patterns");
        p.setPlayHead (nullptr);
    }

    // --- OFFSET, SHIFT, ALL ---------------------------------------------------------
    {
        cq::Pattern p; p[0].on = true; p[0].pad = 3; p[0].nudge = 2; p[8].on = true; p[8].pad = 5; p[15].on = true; p[15].nudge = 3;
        cq::Config c; c.pattern = &p; c.rate = 4;
        std::vector<cq::Hit> h; h.reserve (64);
        const double spb = 1000.0;
        cq::collect (c, 0.0, 8.0, spb, 0, 8000, h);
        // Takt 1: Step 16 aus dem Takt davor (+3/16) und Step 1 (+2/16) auf Beat 0.5, Step 9 auf 2.0, Step 16 auf 4.5; Takt 2 gleich
        std::vector<int> got, want { 500, 500, 2000, 4500, 4500, 6000 };
        for (auto& x : h) got.push_back (x.offset);
        std::sort (got.begin(), got.end());
        std::vector<cq::Hit> b; b.reserve (64);
        for (double t = 0.0; t < 8.0; t += 0.37) cq::collect (c, t, std::min (8.0, t + 0.37), spb, (int) std::lround (t * spb), 8000, b);
        std::vector<int> gb; for (auto& x : b) gb.push_back (x.offset); std::sort (gb.begin(), gb.end());
        bool near = gb.size() == want.size(); for (size_t k = 0; near && k < gb.size(); ++k) near = std::abs (gb[k] - want[k]) <= 1;
        check (got == want && near, "OFFSET: Sechzehntel spaeter, auch ueber Takt- und Blockgrenzen");
        cq::rotate (p, 16, 1);
        check (p[1].on && p[1].pad == 3 && p[1].nudge == 2 && p[9].on && p[0].on && p[0].nudge == 3, "SHIFT dreht das Pattern um einen Step");
        cq::rotate (p, 16, -1);
        check (p[0].pad == 3 && p[8].pad == 5, "SHIFT zurueck");
    }
    {
        ChopperProcessor p; p.setPlayConfigDetails (0, 2, 48000.0, 512); p.prepareToPlay (48000.0, 512);
        setp (p, "bars", 0.0f); p.loadFile (loop); p.setHostBpm (120.0); setp (p, "x_bars", 0.0f);
        auto dry = readWav (p.exportSequence (false));
        setp (p, "rm_all", 1.0f); setp (p, "dl_all", 0.6f);
        auto wet = readWav (p.exportSequence (false));
        double d = 0; for (int i = 0; i < dry.getNumSamples(); ++i) d += std::abs (wet.getSample (0, i) - dry.getSample (0, i));
        check (d > 100.0, "ALL schickt alle Slices in Delay und Room");
    }

    // --- 1.2.0: LOCK + RE-ROLL, FEEL, SPLIT, FADE --------------------------------
    {
        cq::Step s; s.on = true; s.lock = true; s.fade = 3; s.nudge = 1; s.pad = 7;
        check (cq::Step::unpack (s.pack()) == s && cq::Step::unpack (s.pack()).fade == 3, "LOCK und FADE packen");
        cq::Pattern p;
        for (int i = 0; i < 16; ++i) { p[(size_t) i].on = i % 2 == 0; p[(size_t) i].pad = i % 16; }
        p[4].lock = true;
        auto r = cq::reroll (p, 16, 1234u);
        bool rhythm = true, moved = true;
        for (int i = 0; i < 16; ++i) { rhythm &= r[(size_t) i].on == p[(size_t) i].on; if (p[(size_t) i].on && i != 4) moved &= r[(size_t) i].pad != p[(size_t) i].pad; }
        check (rhythm && moved && r[4] == p[4], "RE-ROLL: neue Slices, Rhythmus bleibt, gesperrter Step bleibt");
        auto c = cq::makeChop (p, 1.0f, 0.9f, 77u); cq::keepLocked (c, p);
        check (c[4] == p[4], "CHOP IT laesst gesperrte Steps in Ruhe");

        cq::Pattern q; for (int i = 0; i < 16; ++i) { q[(size_t) i].on = true; q[(size_t) i].lenQ = 4; }
        cq::Config cf; cf.pattern = &q; cf.rate = 4;
        auto count = [&] (cq::Config cc) { std::vector<cq::Hit> h; h.reserve (512); cq::collect (cc, 0.0, 64.0, 1000.0, 0, 64000, h); return h; };
        const auto all = count (cf);
        auto c2 = cf; c2.feelChance = 0.5f; const auto half = count (c2);
        bool first = true; { std::vector<cq::Hit> h; h.reserve (512); cq::collect (c2, 0.0, 64.0, 1000.0, 0, 64000, h); int f = 0; for (auto& x : h) if (x.step == 0) ++f; first = f == 16; }
        check (all.size() == 256 && half.size() > 100 && half.size() < 160 && first, "FEEL CHANCE: etwa die Haelfte faellt weg, Step 1 bleibt");
        auto c3 = cf; c3.feelNudge = 1.0f; const auto nud = count (c3);
        int dev = 0, maxd = 0; for (auto& x : nud) { const int d = std::abs (x.offset - (int) std::lround (x.offset / 250.0) * 250); maxd = std::max (maxd, d); if (d > 5) ++dev; }
        check (nud.size() >= 254 && nud.size() <= 258 && dev > 150 && maxd <= 63, "FEEL NUDGE: Timing wackelt, hoechstens 1/64");
        auto c4 = cf; c4.feelPitch = 5; const auto pit = count (c4);
        bool inRange = true; int var = 0; for (auto& x : pit) { inRange &= std::abs (x.pitch) <= 5; if (x.pitch != 0) ++var; }
        check (inRange && var > 150, "FEEL RND PITCH: zufaellig bis +-5");
        auto c5 = cf; c5.feelTight = 1.0f; const auto ti = count (c5);
        check (std::abs (ti[3].life - all[3].life * 0.2) < 1.0, "FEEL TIGHT kuerzt die Slices");
    }
    {
        ChopperProcessor p; p.setPlayConfigDetails (0, 2, 48000.0, 512); p.prepareToPlay (48000.0, 512);
        setp (p, "bars", 0.0f); setp (p, "mode", 1.0f); setp (p, "slices", 1.0f); p.loadFile (loop);
        const int n0 = (int) p.getData()->slices.size();
        const int a = p.getData()->sliceStart (2), b = p.getData()->sliceEnd (2);
        check (p.splitSlice (2, 4) && (int) p.getData()->slices.size() == n0 + 3, "SPLIT 4 im GRID-Modus");
        const auto& sl = p.getData()->slices;
        check (sl[2] == a && std::abs (sl[3] - (a + (b - a) / 4)) < 200 && std::abs (sl[5] - (a + 3 * (b - a) / 4)) < 200 && p.getData()->sliceEnd (5) == b, "SPLIT teilt gleichmaessig");
        setp (p, "mode", 0.0f); setp (p, "sens", 0.1f); p.reslice();
        const int t0 = (int) p.getData()->slices.size();
        int big = 0; for (int i = 1; i < t0; ++i) if (p.getData()->sliceEnd (i) - p.getData()->sliceStart (i) > p.getData()->sliceEnd (big) - p.getData()->sliceStart (big)) big = i;
        const int ba = p.getData()->sliceStart (big);
        const bool okT = t0 < 16 && p.splitSlice (big, 2);
        std::printf ("      SPLIT transient: %d -> %d slices, big %d, start %d -> %d, ok %d\n", t0, (int) p.getData()->slices.size(), big, ba, p.getData()->sliceStart (big), (int) okT);
        check (okT && ((int) p.getData()->slices.size() == t0 + 1 && p.getData()->sliceStart (big) == ba), "SPLIT 2 im TRANSIENT-Modus");
        while ((int) p.getData()->slices.size() < 16 && p.splitSlice (0, 2)) {}
        check (! p.splitSlice (1, 2), "SPLIT: hoechstens 16 Slices");

        // FADE: LONG klingt am Ende leiser als ohne
        ChopperProcessor f; f.setPlayConfigDetails (0, 2, 48000.0, 512); f.prepareToPlay (48000.0, 512);
        setp (f, "bars", 0.0f); f.loadFile (loop); f.setHostBpm (120.0); setp (f, "x_bars", 0.0f); setp (f, "gate", 0.0f);
        f.originalPattern (0);
        auto dry = readWav (f.exportSequence (false));
        auto pt = f.getPattern (0); for (auto& st : pt) st.fade = 3;
        for (int i = 0; i < 16; ++i) f.setStep (0, i, pt[(size_t) i]);
        auto soft = readWav (f.exportSequence (false));
        check (soft.getRMSLevel (0, 0, soft.getNumSamples()) < dry.getRMSLevel (0, 0, dry.getNumSamples()) * 0.9f, "FADE LONG macht die Slices weicher");
        // RE-ROLL im Prozessor mit Undo
        auto before = f.getPattern (0);
        auto lk = before[0]; lk.lock = true; f.setStep (0, 0, lk); before = f.getPattern (0);
        f.rerollPattern (0);
        check (f.getPattern (0)[0] == before[0] && ! (f.getPattern (0) == before), "RE-ROLL im Plugin");
        f.undoPattern(); check (f.getPattern (0) == before, "RE-ROLL: UNDO");
    }


    // MONO: die zweite Slice blendet die erste aus
    {
        auto run = [&] (bool mono, bool a, bool b)
        {
            ChopperProcessor r; r.setPlayConfigDetails (0, 2, 48000.0, 480); r.prepareToPlay (48000.0, 480);
            auto rp = [&r] (const String& id, float v) { auto* q = r.apvts.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); };
            rp ("mode", 1.0f); rp ("slices", 0.0f); rp ("bars", 0.0f); rp ("gate", 0.0f); rp ("cl_on", 0.0f); rp ("mono", mono ? 1.0f : 0.0f);
            rp ("seq_on", 0.0f);
            r.loadFile (loop);
            juce::AudioBuffer<float> o (2, 480), all (1, 480 * 40); juce::MidiBuffer m;
            for (int k = 0; k < 40; ++k)
            {
                m.clear();
                if (k == 0 && a) m.addEvent (juce::MidiMessage::noteOn (1, 36, 1.0f), 0);
                if (k == 10 && b) m.addEvent (juce::MidiMessage::noteOn (1, 37, 1.0f), 0);
                r.processBlock (o, m); all.copyFrom (0, k * 480, o, 0, 0, 480);
            }
            return all;
        };
        auto both = run (false, true, true), mono = run (true, true, true), onlyB = run (false, false, true);
        float dPoly = 0, dMono = 0;
        for (int i = 480 * 11; i < 480 * 40; ++i) { dPoly += std::abs (both.getSample (0, i) - onlyB.getSample (0, i)); dMono += std::abs (mono.getSample (0, i) - onlyB.getSample (0, i)); }
        std::printf ("      MONO: Rest der ersten Slice %.3f statt %.3f\n", dMono, dPoly);
        check (dPoly > 1.0f && dMono < dPoly * 0.01f, "MONO: neue Slice schneidet die alte ab");
    }

    // --- Taktzahl erkennen ------------------------------------------------------
    {
        auto L = [] (double bars, double bpm, const char* n, double host = 0.0) { return LoopInfo::detect (bars * 240.0 / bpm, n, host); };
        bool ok = true;
        for (double bpm : { 90.0, 100.0, 118.0, 124.0, 128.0, 140.0, 165.0 })
            for (int b : { 1, 2, 4, 8, 16 }) { auto r = L (b, bpm, "Perc Loop 03"); ok &= r.bars == b && std::abs (r.bpm - bpm) < 0.1; }
        check (ok, "BARS: 1 bis 16 Takte, 90 bis 165 BPM ohne Hinweis");
        check (L (4, 72.0, "Dub 72bpm").bars == 4 && L (2, 174.0, "DnB_174").bars == 2, "BARS: Tempo aus dem Dateinamen");
        check (L (2, 80.0, "Loop", 80.0).bars == 2, "BARS: DAW-Tempo entscheidet");
        auto t = L (4.3, 124.0, "Shaker 124 bpm");
        check (t.bars == 4 && std::abs (t.seconds - 4 * 240.0 / 124.0) < 1e-6, "BARS: Fahne hinter dem letzten Takt faellt weg");
    }
    // --- Loop im laufenden Pattern tauschen, A / B, Vorhoeren ------------------------
    {
        ChopperProcessor p; p.setPlayConfigDetails (0, 2, 48000.0, 256); p.prepareToPlay (48000.0, 256);
        auto dir = File::getSpecialLocation (File::tempDirectory).getChildFile ("chopper_swap"); dir.createDirectory();
        auto f1 = dir.getChildFile ("one.wav"), f2 = dir.getChildFile ("two 126 bpm.wav");
        loop.copyFileTo (f1);
        makeLoop (48000.0, 63.0).copyFileTo (f2);   // 1 Takt bei 63 = 2 Takte bei 126
        makeLoop (48000.0, 120.0);
        AudioBuffer<float> o (2, 256); MidiBuffer m;
        auto run = [&] (int n, float& pk) { pk = 0; for (int b = 0; b < n; ++b) { p.processBlock (o, m); pk = jmax (pk, o.getMagnitude (0, 256)); } };
        float pk = 0;
        check (p.previewLoop (f1), "Vorhoeren startet"); run (40, pk);
        check (pk > 0.3f && p.getData() == nullptr, "Vorhoeren klingt, ohne zu laden");
        p.stopLoopPreview(); run (10, pk); run (4, pk);
        check (pk < 1e-5f, "Vorhoeren stoppt");
        p.loadFile (f1, true);
        check (std::abs (p.getLoopBpm() - 120.0) < 0.1 && std::abs (p.apvts.getRawParameterValue ("bpm")->load() - 120.0f) < 0.1f, "Laden stellt BARS und Tempo");
        p.chopPattern (1); auto keep = p.getPattern (1);
        p.setPlay (true); run (50, pk);
        const auto step0 = p.shownKick.load();
        p.loadFile (f2, true);
        check (std::abs (p.getLoopBpm() - 126.0) < 0.2 && std::abs (p.apvts.getRawParameterValue ("bpm")->load() - 120.0f) < 0.1f, "Tausch im Lauf: BARS passt, Tempo bleibt");
        check (p.getPattern (1) == keep && (int) p.apvts.getRawParameterValue ("p1_rate")->load() == 2, "Tausch im Lauf: Pattern bleibt, ORIGINAL folgt dem neuen Loop");
        run (2, pk); check (p.isPlayOn() && p.shownKick.load() >= step0 && p.shownKick.load() <= step0 + 1, "Sequencer laeuft weiter");
        run (100, pk); check (pk > 0.05f, "neuer Loop klingt sofort");
        p.addMarker (30000, false); const auto edited = p.getData()->slices;
        p.swapLastLoop(); check (p.loadedSource() == f1 && std::abs (p.getLoopBpm() - 120.0) < 0.1, "A / B: zurueck zum vorigen Loop");
        p.swapLastLoop(); check (p.loadedSource() == f2 && p.getData()->slices == edited, "A / B: Marker bleiben erhalten");
        MemoryBlock st; p.getStateInformation (st);
        f1.deleteFile(); f2.deleteFile();
        ChopperProcessor q; q.setStateInformation (st.getData(), (int) st.getSize());
        check (q.getData() != nullptr && q.getData()->length() == p.getData()->length() && q.getData()->slices == edited && q.getData()->name == p.getData()->name, "Projekt laedt auch ohne die Originaldatei");
    }

    // --- Stresstest: alles wild, zufaellige Blockgroessen ----------------------
    {
        ChopperProcessor p; Head head; p.setPlayHead (&head);
        p.setPlayConfigDetails (0, 2, 44100.0, 1024); p.prepareToPlay (44100.0, 1024);
        p.loadFile (loop);
        setp (p, "k_on", 1.0f); setp (p, "k_ghost", 1.0f); setp (p, "bounce", 1.0f); setp (p, "k_lvl", 6.0f); setp (p, "chop_amt", 1.0f); setp (p, "chop_dens", 1.0f);
        Random r (3); float pk = 0.0f, jump = 0.0f, last = 0.0f; bool fin = true;
        for (int b = 0; b < 6000; ++b)
        {
            if (b % 200 == 0) { p.chopPattern (p.currentPattern()); setp (p, "seq_pat", (float) r.nextInt (4)); setp (p, "order", (float) r.nextInt (4));
                                setp (p, ChopperIds::patId (p.currentPattern(), "rate"), (float) r.nextInt (8)); setp (p, "k_pat", (float) r.nextInt (6)); }
            const int n = 1 + r.nextInt (1024);
            AudioBuffer<float> o (2, n); MidiBuffer m; p.processBlock (o, m);
            head.ppq += n / 44100.0 * head.bpm / 60.0; if (b % 777 == 0) head.ppq = r.nextInt (64) + 0.37;
            for (int i = 0; i < n; ++i) { const float v = o.getSample (0, i); fin &= std::isfinite (v); pk = jmax (pk, std::abs (v)); jump = jmax (jump, std::abs (v - last)); last = v; }
        }
        std::printf ("      Spitze %.3f\n", pk);
        check (fin && pk < 1.01f, "Stresstest: kein NaN, nicht ueber 0 dB");
        p.setPlayHead (nullptr);
    }
    // --- Kick -------------------------------------------------------------------
    {
        cq::KickSynth k; k.prepare (48000.0); cq::KickParams kp; kp.click = 0.0f;
        std::vector<float> x (48000, 0.0f); k.trigger (1.0f); k.render (x.data(), 9600, kp); k.trigger (1.0f); k.render (x.data() + 9600, 38400, kp);
        float pk = 0, jump = 0; for (int i = 1; i < 48000; ++i) { pk = std::max (pk, std::abs (x[(size_t) i])); jump = std::max (jump, std::abs (x[(size_t) i] - x[(size_t) i - 1])); }
        std::printf ("      Kick Spitze %.2f, groesster Sprung %.3f\n", pk, jump);
        check (pk > 0.8f && pk < 1.15f && jump < 0.15f && ! k.active(), "Kick: Pegel, kein Knacksen beim Retrigger, endet");
    }

    // --- Bilder und Hoerprobe ------------------------------------------------------
    if (argc > 1)
    {
        File dir (argv[1]); dir.createDirectory();
        ChopperProcessor p; p.setPlayConfigDetails (0, 2, 48000.0, 512); p.prepareToPlay (48000.0, 512);
        setp (p, "k_on", 1.0f); setp (p, "k_ghost", 0.3f); setp (p, "bars", 0.0f);
        p.loadFile (argc > 2 ? File (argv[2]) : loop, argc > 2);
        for (int t = 0; t < 4; ++t)
        {
            setp (p, "theme", (float) t); setp (p, "seq_pat", (float) t);
            p.uiBrowser = t == 1;
            if (t == 1)   // Beispiel mit stummen Steps, Oktaven und Reglern
            {
                for (int i : { 3, 6, 11, 14 }) p.setStepOn (1, i, false);
                for (auto [i, o] : { std::pair<int, int> { 2, 1 }, { 7, -1 }, { 10, 2 } }) { auto s = p.getStep (1, i); s.pitch = 12 * o; p.setStep (1, i, s); }
                { auto s3 = p.getStep (1, 4); s3.nudge = 2; p.setStep (1, 4, s3); }
                for (int i : { 0, 8 }) { auto s4 = p.getStep (1, i); s4.lock = true; p.setStep (1, i, s4); }
                for (auto [i, fd] : { std::pair<int, int> { 5, 1 }, { 9, 3 }, { 12, 2 } }) { auto s5 = p.getStep (1, i); s5.fade = fd; p.setStep (1, i, s5); }
                setp (p, "feel_nudge", 0.3f); setp (p, "feel_chance", 0.85f);
                setp (p, "rm_all", 0.25f);
                setp (p, "c3_dly", 0.5f); setp (p, "c5_rm", 0.4f); setp (p, "c8_color", -0.4f); setp (p, "c10_vol", -9.0f); setp (p, "c13_vol", -5.0f); setp (p, "theme", 0.0f);
            }
            std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
            ed->setSize (ChopperEditor::W + (p.uiBrowser ? ChopperEditor::browserW : 0), ChopperEditor::H);
            p.setPlay (true);
            AudioBuffer<float> o (2, 512); MidiBuffer m;
            for (int b = 0; b < 100; ++b) { p.processBlock (o, m); }
            MessageManager::getInstance()->runDispatchLoopUntil (400);
            auto img = ed->createComponentSnapshot (ed->getLocalBounds());
            auto f = dir.getChildFile ("theme" + String (t) + ".png"); f.deleteFile();
            FileOutputStream os (f); PNGImageFormat().writeImageToStream (img, os);
        }
        for (int i = 0; i < 4; ++i) { setp (p, "seq_pat", (float) i); p.exportSequence (true).copyFileTo (dir.getChildFile ("pattern" + String (i) + ".wav")); }
    }
    std::printf ("%s (%d Fehler)\n", fails == 0 ? "ALLES OK" : "FEHLER", fails);
    return fails;
}
