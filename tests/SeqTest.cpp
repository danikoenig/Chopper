// Test des Sequencers: Engine, Zeitgenauigkeit, Export, Zustand
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <cstdio>
#include <set>
#include <tuple>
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

    // --- Engine: Grid -----------------------------------------------------------
    {
        cq::Cell c; c.on = true; c.vel = 77; c.chance = 55; c.ratchet = 4; c.gate = 5; c.cut = 31; c.pitch = -24;
        cq::Cell c2; c2.on = true; c2.pitch = 24; c2.cut = 1; c2.gate = 15;
        check (cq::Cell::unpack (c.pack()) == c && cq::Cell::unpack (c2.pack()).pitch == 24 && cq::Cell::unpack (cq::Cell().pack()) == cq::Cell()
               && cq::Cell::unpack (0u).pitch == 0 && cq::Cell::unpack (0u).gate == 0, "Zelle packen/auspacken (mit GATE, FILTER, PITCH)");
        std::vector<cq::SliceHit> h; for (int i = 0; i < 16; ++i) h.push_back ({ i / 16.0, i });
        auto o = cq::makeOriginal (h);
        int on = 0; bool diag = true;
        for (int pad = 0; pad < 16; ++pad) for (int st = 0; st < 16; ++st) { on += cq::cell (o, pad, st).on; if (pad == st) diag &= cq::cell (o, pad, st).on; }
        check (diag && on == 16, "ORIGINAL: Pad i auf Step i");
        int lo = 0, hi = 0;
        for (std::uint32_t sd = 1; sd <= 100; ++sd)
        {
            auto a1 = cq::makeRandom (o, 16, 0.15f, sd * 7919u), b1 = cq::makeRandom (o, 16, 0.9f, sd * 7919u);
            for (auto& x : a1) lo += x.on;
            for (auto& x : b1) hi += x.on;
        }
        std::printf ("      RANDOM: %.1f Schlaege bei DENSITY 15 %%, %.1f bei 90 %%\n", lo / 100.0, hi / 100.0);
        check (lo < hi * 0.6 && lo > 100 && cq::makeRandom (o, 16, 0.5f, 5u) == cq::makeRandom (o, 16, 0.5f, 5u), "RANDOM: DENSITY wirkt, gleich bei gleichem Wuerfel");
        auto few = cq::makeRandom (o, 4, 1.0f, 9u);
        bool only = true; for (int pad = 4; pad < 16; ++pad) for (int st = 0; st < 16; ++st) only &= ! cq::cell (few, pad, st).on;
        check (only, "RANDOM: nur Pads mit Slice");

        // Chance und Ratchet
        cq::Pattern q;
        for (int st = 0; st < 16; ++st) { cq::cell (q, 2, st).on = true; q.lane[cq::kChance][(size_t) st] = 50; }
        cq::cell (q, 9, 3).on = true; q.lane[cq::kChance][3] = 100; q.lane[cq::kRatchet][3] = 4;
        cq::Config cf; cf.pattern = &q; cf.rate = 4;
        std::vector<cq::Hit> v; v.reserve (4096);
        cq::collect (cf, 0.0, 64.0, 1000.0, 0, 64000, v);
        int p2 = 0, p9 = 0; for (auto& x : v) { p2 += x.pad == 2; p9 += x.pad == 9; }
        std::printf ("      CHANCE 50 %%: %d von 256, RATCHET 4: %d von 64\n", p2, p9);
        check (p2 > 160 && p2 < 205 && p9 == 64, "CHANCE und RATCHET pro Step (Step 4: beide Pads mit RATCHET 4)");
        {
            // MONO: drei Schlaege auf einem Step, nur der mit der hoechsten Pad-Nummer spielt
            cq::Pattern m; cq::cell (m, 4, 6).on = cq::cell (m, 7, 6).on = cq::cell (m, 9, 6).on = true; cq::cell (m, 1, 0).on = true;
            cq::Config cm; cm.pattern = &m; cm.rate = 4; cm.mono = true;
            std::vector<cq::Hit> mv; mv.reserve (256);
            cq::collect (cm, 0.0, 4.0, 1000.0, 0, 4000, mv);
            bool ok = mv.size() == 2; for (auto& x : mv) ok &= (x.step == 6 ? x.pad == 9 : x.pad == 1);
            cm.mono = false; mv.clear(); cq::collect (cm, 0.0, 4.0, 1000.0, 0, 4000, mv);
            check (ok && mv.size() == 4, "MONO: pro Step nur ein Schlag (hoechstes Pad), POLY spielt alle");
            int worst = 0;
            for (std::uint32_t sd = 1; sd <= 50; ++sd)
            {
                auto r = cq::makeRandom (o, 16, 0.9f, sd); cq::Rng rg (sd); cq::thinToMono (r, rg);
                for (int st = 0; st < 16; ++st) { int n = 0; for (int pad = 0; pad < 16; ++pad) n += cq::cell (r, pad, st).on; worst = std::max (worst, n); }
            }
            check (worst == 1, "RANDOM in MONO: hoechstens ein Schlag pro Step");
        }
        // eigene Laenge: Velocity-Spur 3 Steps lang gegen ein 16er-Pattern
        {
            cq::Pattern w;
            for (int st = 0; st < 16; ++st) cq::cell (w, 0, st).on = true;
            w.lane[cq::kVel] = { 127, 64, 32 }; w.lane[cq::kVel].fill (127); w.lane[cq::kVel][1] = 64; w.lane[cq::kVel][2] = 32; w.laneLen[cq::kVel] = 3;
            cq::Config cw; cw.pattern = &w; cw.rate = 4;
            std::vector<cq::Hit> hv; hv.reserve (256);
            cq::collect (cw, 0.0, 8.0, 1000.0, 0, 8000, hv);
            bool cyc = hv.size() == 32;
            for (size_t i = 0; i < hv.size(); ++i) cyc &= std::abs (hv[i].vel - (i % 3 == 0 ? 1.0f : i % 3 == 1 ? 64.0f / 127.0f : 32.0f / 127.0f)) < 1e-4f;
            check (cyc, "Spur mit eigener Laenge: Velocity laeuft ueber 3 Steps, das Pattern ueber 16");
        }

        // jede Blockgroesse liefert dieselben Anschlaege
        auto p = cq::makeRandom (o, 16, 0.9f, 4242u);
        auto run = [&] (int block, int rate, int len, int order)
        {
            cq::Config c2; c2.pattern = &p; c2.swing = 0.62f; c2.rate = rate; c2.len = len; c2.order = order;
            const double spb = 60.0 / 123.0 * 44100.0;
            std::vector<cq::Hit> out; out.reserve (100000);
            const int total = (int) (spb * 32);
            double beat = 0.0;
            for (int pos = 0; pos < total; pos += block)
            {
                const int n = std::min (block, total - pos);
                std::vector<cq::Hit> w; w.reserve (20000);
                const double e = (pos + n) / spb;
                cq::collect (c2, beat, e, spb, 0, n, w);
                beat = e;
                for (auto x : w) { x.offset += pos; out.push_back (x); }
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
                    for (int bl : { 32, 441, 512, 4096 })
                    {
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
        setp (p, "mode", 1.0f); setp (p, "bars", 0.0f); setp (p, "vel", 0.0f); setp (p, "cl_on", 0.0f);
        check (p.loadFile (loop), "Loop laden");
        bool id = true; for (int i = 0; i < 16; ++i) id &= p.getCell (0, i, i).on;
        check ((int) p.apvts.getRawParameterValue ("p2_rate")->load() == 2, "Neue Patterns laufen in 1/8");
        check (id && ! (p.getPattern (1) == p.getPattern (0)) && ! (p.getPattern (3) == p.getPattern (1)), "Erster Loop: A Original, B-D gewuerfelt");

        AudioBuffer<float> o (2, 480); MidiBuffer m;
        AudioBuffer<float> rec (2, 96000);
        auto src = readWav (loop);
        head.ppq = 0.0;
        for (int b = 0; b < 200; ++b) { m.clear(); p.processBlock (o, m); for (int c = 0; c < 2; ++c) rec.copyFrom (c, b * 480, o, c, 0, 480); head.ppq += 480.0 / 24000.0; }
        double err = 0.0, en = 0.0;
        for (int i = 0; i < 90000; ++i) { const double a1 = rec.getSample (0, i), q = src.getSample (0, i); err += (a1 - q) * (a1 - q); en += q * q; }
        std::printf ("      Pattern A gegen Loop: Abweichung %.1f dB\n", 10.0 * std::log10 (err / en));
        double best = 1e9;
        for (int lag = -3; lag <= 3; ++lag) { double e2 = 0; for (int i = 10; i < 90000; ++i) { const double d = rec.getSample (0, i + lag) - src.getSample (0, i); e2 += d * d; } best = std::min (best, e2 / en); }
        std::printf ("      mit bestem Versatz (hoechstens 3 Samples): %.1f dB\n", 10.0 * std::log10 (best));
        check (best < 0.05, "Pattern A spielt den Loop nach (1 ms Einblenden je Slice)");

        head.play = false; m.clear();
        for (int b = 0; b < 30; ++b) p.processBlock (o, m);
        check (o.getMagnitude (0, 480) < 1.0e-4f && p.shownStep.load() == -1, "DAW stoppt: Sequencer stoppt");
        p.setPlay (true);
        for (int b = 0; b < 5; ++b) p.processBlock (o, m);
        check (o.getMagnitude (0, 480) > 0.01f, "PLAY laeuft ohne DAW-Transport");
        p.setPlay (false);
        for (int b = 0; b < 30; ++b) p.processBlock (o, m);
        m.addEvent (MidiMessage::noteOn (1, 54, 1.0f), 0); p.processBlock (o, m); m.clear();
        check (p.currentPattern() == 2, "Pattern-Wechsel per MIDI-Note");
        setp (p, "seq_pat", 0.0f);

        // Pads per MIDI: C1 + 5 = Pad 6, klingt wie Slice 6
        auto playNote = [&] (int note) { AudioBuffer<float> all (2, 4800); for (int b = 0; b < 30; ++b) p.processBlock (o, m); m.addEvent (MidiMessage::noteOn (1, note, 1.0f), 0);
                                         for (int b = 0; b < 10; ++b) { p.processBlock (o, m); m.clear(); for (int c = 0; c < 2; ++c) all.copyFrom (c, b * 480, o, c, 0, 480); } return all; };
        auto n6 = playNote (41);
        double b6 = 1e9;
        for (int lag = 0; lag <= 3; ++lag) { double d6 = 0, e6 = 0; for (int i = 0; i < 4700; ++i) { const double q = src.getSample (0, 5 * 6000 + i); const double x = n6.getSample (0, i + lag) - q; d6 += x * x; e6 += q * q; } b6 = std::min (b6, d6 / e6); }
        std::printf ("      Pad 6 gegen Slice 6: %.1f dB\n", 10.0 * std::log10 (b6));
        check (b6 < 0.05, "MIDI-Note C1+5 spielt Pad 6");
        setp (p, "c6_pan", -1.0f); auto pl = playNote (41); setp (p, "c6_pan", 0.0f);
        check (pl.getMagnitude (1, 0, 4800) < 1.0e-4f && pl.getMagnitude (0, 0, 4800) > 0.3f, "PAN ganz links");
        setp (p, "c6_dec", 0.02f); auto dc = playNote (41); setp (p, "c6_dec", 4.0f);
        check (dc.getMagnitude (0, 1200, 3500) < 1.0e-4f && dc.getMagnitude (0, 0, 300) > 0.1f, "DECAY kuerzt die Slice");
        setp (p, "c6_att", 50.0f); auto at = playNote (41); setp (p, "c6_att", 0.0f);
        check (at.getMagnitude (0, 0, 200) < n6.getMagnitude (0, 0, 200) * 0.3f, "ATTACK blendet ein");
        setp (p, "c6_rev", 1.0f); auto rv = playNote (41); setp (p, "c6_rev", 0.0f);
        { int pkAt = 0; float pk = 0; for (int i = 0; i < 4800; ++i) if (std::abs (rv.getSample (0, i)) > pk) { pk = std::abs (rv.getSample (0, i)); pkAt = i; }
          check (pkAt > 4000, "REVERSE spielt die Slice rueckwaerts"); }

        // Spuren GATE, FILTER, PITCH im laufenden Pattern: Pad 1 auf Step 1
        {
            auto rec1 = [&] (int lane, int value)
            {
                p.clearPattern (1); cq::Cell on; on.on = true; p.setCell (1, 0, 0, on);
                if (lane >= 0) p.setLane (1, lane, 0, value);
                setp (p, "seq_pat", 1.0f); setp (p, "p2_rate", 4.0f);
                head.play = true; head.ppq = 0.0;
                AudioBuffer<float> all (1, 24000);
                for (int b = 0; b < 50; ++b) { m.clear(); p.processBlock (o, m); all.copyFrom (0, b * 480, o, 0, 0, 480); head.ppq += 480.0 / 24000.0; }
                head.play = false; for (int b = 0; b < 20; ++b) p.processBlock (o, m);
                return all;
            };
            auto full = rec1 (-1, 0);
            auto half = rec1 (cq::kGate, 4);   // ein halber Step = 3000 Samples
            std::printf ("      GATE: halb %.4f, voll %.4f\n", half.getMagnitude (0, 3400, 1500), full.getMagnitude (0, 3400, 1500));
            check (half.getMagnitude (0, 3400, 1500) < 1.0e-4f && full.getMagnitude (0, 3400, 1500) > 0.02f, "GATE der Zelle kuerzt den Schlag");
            auto dark = rec1 (cq::kCut, 31);
            double hfF = 0, hfD = 0; for (int i = 1; i < 5000; ++i) { hfF += std::abs (full.getSample (0, i) - full.getSample (0, i - 1)); hfD += std::abs (dark.getSample (0, i) - dark.getSample (0, i - 1)); }
            std::printf ("      FILTER zu: Hoehen %.0f %% von offen\n", 100.0 * hfD / hfF);
            check (hfD < hfF * 0.4, "FILTER der Zelle macht den Schlag dunkel");
            auto up = rec1 (cq::kPitch, 12);
            int lastF = 0, lastU = 0; for (int i = 0; i < 24000; ++i) { if (std::abs (full.getSample (0, i)) > 1e-3f) lastF = i; if (std::abs (up.getSample (0, i)) > 1e-3f) lastU = i; }
            std::printf ("      PITCH +12: Slice klingt %d statt %d Samples\n", lastU, lastF);
            check (std::abs (lastU * 2 - lastF) < 400, "PITCH der Zelle: eine Oktave hoeher, halb so lang");
            // FILTER-Karte: CUTOFF fuer alle, ENVELOPE oeffnet am Anfang
            auto hf = [] (const AudioBuffer<float>& x, int a0, int n) { double h = 0; for (int i = a0 + 1; i < a0 + n; ++i) h += std::abs (x.getSample (0, i) - x.getSample (0, i - 1)); return h; };
            setp (p, "f_cut", 80.0f); auto lowCut = rec1 (-1, 0);
            setp (p, "f_env", 1.0f); setp (p, "f_dec", 0.05f); auto envd = rec1 (-1, 0);
            setp (p, "f_cut", 20000.0f); setp (p, "f_env", 0.0f);
            std::printf ("      CUTOFF 80 Hz (Ton 300 Hz): Hoehen %.0f %%, mit ENVELOPE am Anfang %.0f %%\n", 100.0 * hf (lowCut, 0, 1500) / hf (full, 0, 1500), 100.0 * hf (envd, 0, 1500) / hf (full, 0, 1500));
            check (hf (lowCut, 0, 1500) < hf (full, 0, 1500) * 0.3 && hf (envd, 0, 1500) > hf (lowCut, 0, 1500) * 2.0, "FILTER-Karte: CUTOFF und ENVELOPE");
            setp (p, "seq_pat", 0.0f);
        }

        // MONO (Standard) und POLY: C1, dann C#1 kurz danach
        {
            auto two = [&] (bool poly, bool first, bool second)
            {
                setp (p, "voices", poly ? 1.0f : 0.0f);
                for (int b = 0; b < 30; ++b) p.processBlock (o, m);
                AudioBuffer<float> all (1, 9600);
                for (int b = 0; b < 20; ++b)
                {
                    m.clear();
                    if (b == 0 && first) m.addEvent (MidiMessage::noteOn (1, 36, 1.0f), 0);
                    if (b == 4 && second) m.addEvent (MidiMessage::noteOn (1, 37, 1.0f), 0);
                    p.processBlock (o, m); all.copyFrom (0, b * 480, o, 0, 0, 480);
                }
                m.clear();
                return all;
            };
            check (p.apvts.getRawParameterValue ("voices")->load() < 0.5f, "Neues CHOPPER startet in MONO");
            auto mono = two (false, true, true), poly = two (true, true, true), only2 = two (true, false, true);
            double dm = 0, dp = 0; for (int i = 2400; i < 9600; ++i) { dm += std::abs (mono.getSample (0, i) - only2.getSample (0, i)); dp += std::abs (poly.getSample (0, i) - only2.getSample (0, i)); }
            std::printf ("      Rest der ersten Slice: MONO %.2f, POLY %.2f\n", dm, dp);
            check (dm < dp * 0.02 && dp > 1.0, "MONO schneidet, POLY laesst ausklingen");
            setp (p, "voices", 0.0f);
            // Velocity wie ein Lautstaerkeregler: 64 = etwa -12 dB
            setp (p, "vel", 1.0f);
            for (int b = 0; b < 30; ++b) p.processBlock (o, m);
            float pk[2] {};
            for (int k = 0; k < 2; ++k)
            {
                m.addEvent (MidiMessage::noteOn (1, 38, (uint8) (k == 0 ? 127 : 64)), 0);
                for (int b = 0; b < 6; ++b) { p.processBlock (o, m); m.clear(); pk[k] = jmax (pk[k], o.getMagnitude (0, 0, 480)); }
                for (int b = 0; b < 30; ++b) p.processBlock (o, m);
            }
            const float db = Decibels::gainToDecibels (pk[1] / pk[0]);
            std::printf ("      Velocity 64 gegen 127: %.1f dB\n", db);
            check (db < -9.0f && db > -11.0f, "Velocity: 64 = -10 dB, auch tiefe Werte bleiben hoerbar");
            setp (p, "vel", 0.0f);
        }

        // Exporte
        p.setHostBpm (120.0);
        setp (p, "x_bars", 1.0f);
        auto a2 = readWav (p.exportSequence (false));
        check (a2.getNumSamples() == 192000 && a2.getMagnitude (0, 192000) > 0.1f, "DRAG LOOP: genau 2 Takte");
        auto mf = p.exportSequenceMidi();
        FileInputStream is (mf); MidiFile rd; rd.readFrom (is);
        int notes = 0; std::set<int> nn; for (auto* ev : *rd.getTrack (0)) if (ev->message.isNoteOn()) { ++notes; nn.insert (ev->message.getNoteNumber()); }
        std::printf ("      MIDI: %d Noten, %d verschiedene\n", notes, (int) nn.size());
        check (notes == 32 && nn.size() == 16 && *nn.begin() == 36, "DRAG MIDI: Pad 1 auf C1");

        // Bearbeiten, Undo, Zustand
        auto before = p.getPattern (0);
        p.randomPattern (0); check (! (p.getPattern (0) == before), "RANDOM aendert das Pattern");
        p.undoPattern();   check (p.getPattern (0) == before, "UNDO");
        p.clearRow (0, 3); check (! p.getCell (0, 3, 3).on && p.getCell (0, 4, 4).on, "Zeile leeren");
        p.randomRow (0, 3); p.undoPattern(); check (! p.getCell (0, 3, 3).on, "Zeile wuerfeln mit UNDO");
        p.randomPattern (3); setp (p, "p4_len", 11.0f); setp (p, "p4_rate", 6.0f);
        p.setLane (3, cq::kRatchet, 7, 3); p.setLaneLen (3, cq::kVel, 5); p.setLane (3, cq::kPitch, 2, -7);
        MemoryBlock st; p.getStateInformation (st);
        ChopperProcessor q; q.setStateInformation (st.getData(), (int) st.getSize());
        bool eq = true; for (int i = 0; i < 4; ++i) eq &= q.getPattern (i) == p.getPattern (i);
        check (eq && q.apvts.getRawParameterValue ("p4_len")->load() == 11.0f && q.getLane (3, cq::kRatchet, 7) == 3 && q.getLaneLen (3, cq::kVel) == 5
               && q.getLane (3, cq::kPitch, 2) == -7, "Zustand: alle Patterns mit Spuren");
        auto keep = p.getPattern (3); p.loadFile (loop);
        check (p.getPattern (3) == keep, "Neuer Loop behaelt bearbeitete Patterns");
        p.initAll(); check (! p.getCell (0, 0, 0).on, "INIT leert die Patterns");
        p.setPlayHead (nullptr);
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
    // --- Laden ueber den Browser: Takte und Tempo aus Name und Laenge, auch bei laufender DAW mit 120 BPM ------------
    {
        ChopperProcessor p; Head head; head.bpm = 120.0; head.play = false; p.setPlayHead (&head);
        p.setPlayConfigDetails (0, 2, 44100.0, 512); p.prepareToPlay (44100.0, 512);
        AudioBuffer<float> o (2, 512); MidiBuffer m; p.processBlock (o, m);
        const int len = (int) std::llround (4 * 240.0 / 124.0 * 44100.0);
        AudioBuffer<float> b (2, len); b.clear();
        for (int hit = 0; hit < 16; ++hit) for (int i = 0; i < 2000; ++i) { const float v = (float) std::sin (i * 0.3) * std::exp (-i / 300.0f) * 0.5f; const int at = (hit / 4) * (len / 4) + (hit % 4) * 1500 + i; b.setSample (0, at, v); b.setSample (1, at, v); }
        auto f = File::getSpecialLocation (File::tempDirectory).getChildFile ("006 AT Permutation Perc Loop - Trip 124.wav"); f.deleteFile();
        { std::unique_ptr<AudioFormatWriter> w (WavAudioFormat().createWriterFor (new FileOutputStream (f), 44100.0, 2, 24, {}, 0)); w->writeFromAudioSampleBuffer (b, 0, len); }
        p.loadFile (f, true);
        std::printf ("      Browser-Laden: %d Takte, Loop %.1f BPM\n", 1 << (int) p.apvts.getRawParameterValue ("bars")->load(), p.getLoopBpm());
        check (std::abs (p.getLoopBpm() - 124.0) < 0.2, "Browser-Laden: 4 Takte bei 124 BPM erkannt");
        p.setPlayHead (nullptr);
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
        p.randomPattern (1); auto keep = p.getPattern (1);
        p.setPlay (true); run (50, pk);
        const auto step0 = p.shownStep.load();
        p.loadFile (f2, true);
        check (std::abs (p.getLoopBpm() - 126.0) < 0.2 && std::abs (p.apvts.getRawParameterValue ("bpm")->load() - 120.0f) < 0.1f, "Tausch im Lauf: BARS passt, Tempo bleibt");
        check (p.getPattern (1) == keep && (int) p.apvts.getRawParameterValue ("p1_rate")->load() == 2, "Tausch im Lauf: Pattern bleibt, ORIGINAL folgt dem neuen Loop");
        run (2, pk); check (p.isPlayOn() && p.shownStep.load() >= 0 && std::abs (p.shownStep.load() - step0) <= 1, "Sequencer laeuft weiter");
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
        setp (p, "bounce", 1.0f); setp (p, "gate", 1.0f); setp (p, "chop_dens", 1.0f);
        for (int i = 1; i <= 16; ++i) { setp (p, "c" + String (i) + "_vol", 6.0f); setp (p, "c" + String (i) + "_rm", 1.0f); }
        Random r (3); float pk = 0.0f, jump = 0.0f, last = 0.0f; bool fin = true;
        for (int b = 0; b < 6000; ++b)
        {
            if (b % 200 == 0) { p.randomPattern (p.currentPattern()); setp (p, "seq_pat", (float) r.nextInt (4)); setp (p, "order", (float) r.nextInt (4));
                                setp (p, ChopperIds::patId (p.currentPattern(), "rate"), (float) r.nextInt (8)); setp (p, "gate", (float) r.nextInt (2)); }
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
        setp (p, "bars", 0.0f);
        p.loadFile (argc > 2 ? File (argv[2]) : loop, argc > 2);
        for (int t = 0; t < 4; ++t)
        {
            setp (p, "theme", (float) t); setp (p, "seq_pat", (float) (t == 1 ? 1 : t));
            p.uiBrowser = t == 1;
            if (t == 1)   // Beispiel: Velocity, Chance, Ratchet, Pad-Einstellungen
            {
                for (auto [pad, st, vel, ch, ra] : { std::tuple<int, int, int, int, int> { 0, 0, 127, 100, 1 }, { 0, 8, 120, 100, 1 }, { 4, 4, 110, 100, 1 }, { 4, 12, 115, 100, 1 },
                                                     { 9, 2, 60, 100, 1 }, { 9, 6, 70, 100, 1 }, { 9, 10, 64, 60, 1 }, { 9, 14, 90, 100, 2 }, { 13, 15, 100, 100, 4 } })
                { cq::Cell c; c.on = true; p.setCell (1, pad, st, c); ignoreUnused (vel, ch, ra); }
                setp (p, "c5_dly", 0.4f); setp (p, "c5_att", 12.0f); setp (p, "c5_dec", 0.35f); setp (p, "c5_pitch", -2.0f); setp (p, "c5_pan", -0.3f);
                setp (p, "rm_all", 0.2f); setp (p, "theme", 0.0f);
                p.uiSelectedPad = 9;
                int k = 0;
                p.originalPattern (1);
                for (int st = 0; st < 16; ++st)   // Velocity als Welle, Spur 12 Steps lang
                    p.setLane (1, cq::kVel, st, 40 + (int) (80.0 * (0.5 + 0.5 * std::sin (st * 0.6))));
                p.setLaneLen (1, cq::kVel, 12);
                ignoreUnused (k);
            }
            std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
            if (t == 1) if (auto* ce = dynamic_cast<ChopperEditor*> (ed.get())) ce->showGridMode (1);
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
