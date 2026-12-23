#pragma once
// CHOPPER - Sequencer und Kick (ohne JUCE, daher einzeln testbar).
// Idee aus Grinder: 16 Steps am DAW-Raster mit Swing und Laufrichtung. Hier waehlt jeder Step ein Pad
// (also eine Slice) statt einer Tonhoehe. Alles haengt nur von der Position ab: dieselbe Stelle im
// Song klingt immer gleich, auch CHANCE und RND, und der Export klingt wie das Plugin.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace cq
{
constexpr int kSteps = 16, kPatterns = 4, kPads = 16;
constexpr int kRates = 8;
constexpr double kRateBeats[kRates] = { 2.0, 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125, 1.0 / 12.0 };
enum Order { kFwd = 0, kRev, kPing, kRnd };

struct Step
{
    bool on = false, rev = false;
    int pad = 0;        // 0..15
    int pitch = 0;      // Oktave in Halbtoenen (-24..24), zusaetzlich zum PITCH des Kanalzugs
    int vel = 127;      // 1..127
    int chance = 100;   // 0..100 %
    int ratchet = 1;    // 1..4
    int lenQ = 4;       // Laenge in Viertel-Steps, 1..64
    int nudge = 0;      // OFFSET: spaeter um 0..3 Sechzehntel
    bool lock = false;  // LOCK: RE-ROLL und CHOP IT lassen den Step in Ruhe
    int fade = 0;       // FADE: 0 aus, 1 SOFT, 2 MED, 3 LONG

    bool operator== (const Step& o) const { return pack() == o.pack(); }
    std::uint64_t pack() const
    {
        return (std::uint64_t) (on ? 1 : 0) | (std::uint64_t) (rev ? 1 : 0) << 1 | (std::uint64_t) (pad & 15) << 2
             | (std::uint64_t) (pitch + 32) << 6 | (std::uint64_t) vel << 12 | (std::uint64_t) chance << 19
             | (std::uint64_t) ratchet << 26 | (std::uint64_t) lenQ << 29 | (std::uint64_t) (nudge & 3) << 36
             | (std::uint64_t) (lock ? 1 : 0) << 38 | (std::uint64_t) (fade & 3) << 39;
    }
    static Step unpack (std::uint64_t v)
    {
        Step s;
        s.on = (v & 1) != 0; s.rev = (v >> 1 & 1) != 0; s.pad = (int) (v >> 2 & 15);
        s.pitch = std::clamp ((int) (v >> 6 & 63) - 32, -24, 24);
        s.vel = std::clamp ((int) (v >> 12 & 127), 1, 127);
        s.chance = std::clamp ((int) (v >> 19 & 127), 0, 100);
        s.ratchet = std::clamp ((int) (v >> 26 & 7), 1, 4);
        s.lenQ = std::clamp ((int) (v >> 29 & 127), 1, 64);
        s.nudge = (int) (v >> 36 & 3);
        s.lock = (v >> 38 & 1) != 0;
        s.fade = (int) (v >> 39 & 3);
        return s;
    }
};
using Pattern = std::array<Step, kSteps>;

inline std::uint32_t hash32 (std::int64_t k, std::uint32_t salt)
{
    std::uint64_t x = (std::uint64_t) k * 0x9E3779B97F4A7C15ull + (std::uint64_t) salt * 0xD1B54A32D192ED03ull + 0x632BE59BD9B4E019ull;
    x ^= x >> 30; x *= 0xBF58476D1CE4E5B9ull; x ^= x >> 27; x *= 0x94D049BB133111EBull; x ^= x >> 31;
    return (std::uint32_t) (x >> 16);
}

struct Rng
{
    std::uint32_t s;
    explicit Rng (std::uint32_t seed) : s (seed != 0 ? seed : 0x1234abcdu) { for (int i = 0; i < 8; ++i) next(); }
    std::uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float f() { return (float) (next() >> 8) / 16777216.0f; }
    int i (int n) { return (int) (next() % (std::uint32_t) n); }
};

// Laenge jedes Steps bis zum naechsten aktiven Step
inline void legatoLengths (Pattern& p)
{
    for (int i = 0; i < kSteps; ++i)
    {
        int d = 1;
        while (i + d < kSteps && ! p[(size_t) (i + d)].on) ++d;
        p[(size_t) i].lenQ = std::min (64, d * 4);
    }
}

// ORIGINAL: der Loop selbst, auf 16 Steps gelegt. hits: Startpunkt 0..1 im Loop und Pad
struct SliceHit { double pos; int pad; };
inline Pattern makeOriginal (const std::vector<SliceHit>& hits)
{
    Pattern p;
    for (const auto& h : hits)
    {
        int st = std::clamp ((int) std::floor (h.pos * kSteps + 0.5), 0, kSteps - 1);
        if (p[(size_t) st].on && st + 1 < kSteps) ++st;   // zwei Slices auf demselben Step: die zweite rueckt nach
        if (p[(size_t) st].on) continue;
        p[(size_t) st].on = true;
        p[(size_t) st].pad = h.pad;
    }
    legatoLengths (p);
    // stumme Steps kennen trotzdem eine Slice: die, die dort im Loop gerade klingt
    int last = hits.empty() ? 0 : hits.front().pad;
    for (auto& s : p) { if (s.on) last = s.pad; else s.pad = last; }
    return p;
}

// Step einschalten: er klingt bis zum naechsten aktiven Step, der vorherige nur noch bis hierher
inline void switchOn (Pattern& p, int i)
{
    p[(size_t) i].on = true;
    int d = 1;
    while (i + d < kSteps && ! p[(size_t) (i + d)].on) ++d;
    p[(size_t) i].lenQ = std::min (64, d * 4);
    for (int j = i - 1; j >= 0; --j)
        if (p[(size_t) j].on) { p[(size_t) j].lenQ = std::min (p[(size_t) j].lenQ, (i - j) * 4); break; }
}

// SHIFT: aktive Steps (0..len-1) um eine Stelle drehen, dir +1 = spaeter
inline void rotate (Pattern& p, int len, int dir)
{
    len = std::clamp (len, 1, kSteps);
    if (len < 2) return;
    if (dir > 0) std::rotate (p.begin(), p.begin() + (len - 1), p.begin() + len);
    else         std::rotate (p.begin(), p.begin() + 1, p.begin() + len);
    legatoLengths (p);
}

// CHOP IT: aus dem Original ein neues Pattern ableiten. amount 0 und density 0.5 = Original
inline Pattern makeChop (const Pattern& orig, float amount, float density, std::uint32_t seed)
{
    Rng r (seed);
    Pattern p = orig;
    std::vector<int> src;
    for (int i = 0; i < kSteps; ++i) if (orig[(size_t) i].on) src.push_back (i);
    if (src.empty()) return p;
    auto pick = [&] (int i)
    {
        // bevorzugt eine Slice von derselben Stelle im Schlag (Snare bleibt eher Snare-Position)
        std::vector<int> same;
        for (int s : src) if (s % 4 == i % 4) same.push_back (s);
        if (! same.empty() && r.f() < 0.55f) return orig[(size_t) same[(size_t) r.i ((int) same.size())]].pad;
        return orig[(size_t) src[(size_t) r.i ((int) src.size())]].pad;
    };
    for (int i = 0; i < kSteps; ++i)
    {
        auto& s = p[(size_t) i];
        const float weak = i == 0 ? 0.0f : (i % 4 == 0 ? 0.45f : (i % 2 == 0 ? 0.8f : 1.0f));
        const float a = amount * (i == 0 ? 0.25f : (i % 4 == 0 ? 0.6f : 1.0f));
        const float rDens = r.f(), rSwap = r.f(), rRat = r.f(), rRev = r.f(), rOct = r.f();
        if (density < 0.5f && s.on && rDens < (0.5f - density) * 2.0f * weak) s.on = false;
        if (density > 0.5f && ! s.on && rDens < (density - 0.5f) * 2.0f) { s = {}; s.on = true; s.pad = pick (i); }
        const int alt = pick (i);
        if (! s.on) continue;
        if (rSwap < a * 0.85f) s.pad = alt;
        if (rRat < a * 0.22f * (weak + 0.2f)) s.ratchet = 2 + (r.f() < 0.35f ? 1 + r.i (2) : 0);
        if (rRev < a * 0.18f) s.rev = true;
        if (rOct < a * 0.18f) s.pitch = r.f() < 0.6f ? -12 : 12;
    }
    legatoLengths (p);
    return p;
}

// gesperrte Steps aus dem alten Pattern zurueckholen
inline void keepLocked (Pattern& p, const Pattern& old)
{
    bool any = false;
    for (int i = 0; i < kSteps; ++i)
        if (old[(size_t) i].lock) { p[(size_t) i] = old[(size_t) i]; any = true; }
    if (any) legatoLengths (p);
}

// RE-ROLL: jeder offene aktive Step bekommt eine andere Slice, Rhythmus und alles andere bleibt
inline Pattern reroll (const Pattern& old, int numSlices, std::uint32_t seed)
{
    Pattern p = old;
    if (numSlices < 2) return p;
    Rng r (seed);
    for (int i = 0; i < kSteps; ++i)
    {
        auto& s = p[(size_t) i];
        if (s.lock || ! s.on) continue;
        int n = r.i (numSlices - 1);
        if (n >= s.pad) ++n;          // nie dieselbe Slice wie vorher
        s.pad = std::clamp (n, 0, 15);
    }
    return p;
}

//==============================================================================
// Kick-Muster, 16tel, Ziffer = Lautstaerke
constexpr int kKickPatterns = 6;
struct KickPattern { const char* name; const char* steps; };
inline const KickPattern& kickPattern (int i)
{
    static const KickPattern p[kKickPatterns] = {
        { "FOUR ON THE FLOOR", "9...9...9...9..." },
        { "OFFBEAT",           "..9...9...9...9." },
        { "BROKEN 3-3-2",      "9..9..9.9..9..9." },
        { "HALF-TIME DUB",     "9.......9......." },
        { "ROLLING",           "9..39..39..39.5." },
        { "BREAKBEAT",         "9.....9...9....." } };
    return p[i < 0 ? 0 : (i >= kKickPatterns ? kKickPatterns - 1 : i)];
}
// Lautstaerke 0..1 der Kick auf Step s in Takt bar. ghost 0..1 = Dichte der leisen Zwischenschlaege,
// fillBars 0 = aus, sonst alle n Takte ein Fill in der zweiten Takthaelfte
inline float kickLevel (int pattern, int s, std::int64_t bar, float ghost, int fillBars)
{
    static const char* fill = "9..69.89";
    const char* str = kickPattern (pattern).steps;
    const bool inFill = fillBars > 0 && ((bar % fillBars) + fillBars) % fillBars == fillBars - 1 && s >= 8;
    const char c = inFill ? fill[s - 8] : str[s];
    if (c >= '1' && c <= '9') return (float) (c - '0') / 9.0f;
    static const float rank[16] = { 2.0f, 0.90f, 0.55f, 0.12f, 2.0f, 0.95f, 0.40f, 0.72f, 2.0f, 0.86f, 0.25f, 0.64f, 2.0f, 0.98f, 0.48f, 0.80f };
    if (ghost > 0.001f && rank[s] <= ghost) return 0.24f + 0.12f * (float) (hash32 (s, 77u) % 100) * 0.01f;
    return 0.0f;
}

//==============================================================================
struct Config
{
    const Pattern* pattern = nullptr;
    bool seq = true, kick = false;
    int rate = 4, len = kSteps, order = kFwd;
    float swing = 0.5f;       // 0.5 gerade .. 0.75
    int kickPat = 0, fillBars = 0;
    float ghost = 0.0f;
    // FEEL: wirkt auf alle Steps beim Abspielen
    float feelChance = 1.0f;  // 1 = alles wie programmiert
    float feelNudge = 0.0f;   // 0..1, zufaellig bis +-1/64 Note
    int feelPitch = 0;        // 0..12 Halbtoene zufaellig
    float feelTight = 0.0f;   // 0..1 kuerzt die Slices
};

struct Hit
{
    int offset = 0;
    bool kick = false, rev = false;
    int pad = 0;              // Slice
    int step = 0;             // Kanalzug
    float vel = 1.0f;
    int pitch = 0;
    double life = 0.0;        // Laenge in Samples (bzw. Ticks)
    int fade = 0;             // FADE des Steps
};

inline std::int64_t floorMod (std::int64_t a, std::int64_t m) { const auto r = a % m; return r < 0 ? r + m : r; }

inline int stepIndex (std::int64_t k, int len, int order)
{
    len = std::clamp (len, 1, kSteps);
    switch (order)
    {
        case kRev:  return len - 1 - (int) floorMod (k, len);
        case kPing: { if (len == 1) return 0; const int per = 2 * len - 2, m = (int) floorMod (k, per); return m < len ? m : per - m; }
        case kRnd:  return (int) (hash32 (k, 11u) % (std::uint32_t) len);
        default:    return (int) floorMod (k, len);
    }
}

// Alle Anschlaege mit Zeitpunkt in [b0, b1). spb = Samples pro Beat, base = Offset von b0 im Block, limit = Blocklaenge
inline void collect (const Config& c, double b0, double b1, double spb, int base, int limit, std::vector<Hit>& out)
{
    constexpr double eps = 1.0e-7;   // Rundungsfehler der Host-Position
    auto push = [&] (Hit h, double t)
    {
        if (out.size() >= out.capacity()) return;   // nie auf dem Audio-Thread vergroessern
        h.offset = std::clamp (base + (int) std::floor ((t - b0) * spb + 0.5), 0, std::max (0, limit - 1));
        out.push_back (h);
    };
    const size_t first = out.size();
    const float sw = std::clamp ((c.swing - 0.5f) * 2.0f, 0.0f, 0.6f);
    if (c.seq && c.pattern != nullptr)
    {
        const double rb = kRateBeats[std::clamp (c.rate, 0, kRates - 1)];
        const auto k0 = (std::int64_t) std::floor ((b0 - 1.0) / rb) - 2, k1 = (std::int64_t) std::floor (b1 / rb) + 1;
        for (auto k = k0; k <= k1; ++k)
        {
            const int idx = stepIndex (k, c.len, c.order);
            const auto& s = (*c.pattern)[(size_t) idx];
            if (! s.on || (s.chance < 100 && (int) (hash32 (k, 23u) % 100u) >= s.chance)) continue;
            // FEEL CHANCE: der erste Step des Patterns bleibt immer
            if (c.feelChance < 0.999f && idx != 0 && (float) (hash32 (k, 29u) % 1000u) >= c.feelChance * 1000.0f) continue;
            double hum = 0.0;
            if (c.feelNudge > 0.0f) hum = ((double) (hash32 (k, 31u) % 2001u) / 1000.0 - 1.0) * c.feelNudge * 0.0625;
            int rp = 0;
            if (c.feelPitch > 0) rp = (int) (hash32 (k, 41u) % (std::uint32_t) (2 * c.feelPitch + 1)) - c.feelPitch;
            const double t0 = (double) k * rb + ((k & 1) ? (double) sw * rb : 0.0) + s.nudge * 0.25 + hum, sub = rb / s.ratchet;
            for (int j = 0; j < s.ratchet; ++j)
            {
                const double t = t0 + j * sub;
                if (t < b0 - eps || t >= b1 - eps) continue;
                Hit h;
                h.pad = s.pad; h.step = idx; h.rev = s.rev; h.pitch = s.pitch + rp; h.fade = s.fade;
                h.vel = (float) s.vel / 127.0f * (1.0f - 0.1f * (float) j);
                h.life = (s.ratchet > 1 ? std::min (s.lenQ * 0.25 * rb, sub) : s.lenQ * 0.25 * rb) * spb * (1.0 - 0.8 * c.feelTight);
                push (h, t);
            }
        }
    }
    if (c.kick)
    {
        const auto k0 = (std::int64_t) std::floor (b0 * 4.0) - 1, k1 = (std::int64_t) std::floor (b1 * 4.0) + 1;
        for (auto k = k0; k <= k1; ++k)
        {
            const double t = (double) k * 0.25 + ((k & 1) ? (double) sw * 0.25 : 0.0);
            if (t < b0 - eps || t >= b1 - eps) continue;
            const float v = kickLevel (c.kickPat, (int) floorMod (k, 16), (k - floorMod (k, 16)) / 16, c.ghost, c.fillBars);
            if (v <= 0.0f) continue;
            Hit h; h.kick = true; h.vel = v; h.life = 0.2 * spb;
            push (h, t);
        }
    }
    // kleine Listen: einfaches Einfuegen reicht und braucht keinen Speicher
    for (size_t i = first + 1; i < out.size(); ++i)
        for (size_t j = i; j > first && out[j].offset < out[j - 1].offset; --j) std::swap (out[j], out[j - 1]);
}

//==============================================================================
// Kick-Synth: Sinus mit Tonhoehen-Huellkurve, Klick, leichte Saettigung
struct KickParams { float tune = 50.0f, decay = 0.35f, punch = 0.5f, click = 0.3f; };

class KickSynth
{
public:
    void prepare (double sampleRate) { sr = sampleRate; for (auto& v : voices) v = {}; }
    void trigger (float vel)
    {
        auto& old = voices[(size_t) cur];
        if (old.on) old.rel = 1.0f;
        cur ^= 1;
        voices[(size_t) cur] = {};
        voices[(size_t) cur].on = true;
        voices[(size_t) cur].vel = vel;
    }
    bool active() const { return voices[0].on || voices[1].on; }
    void render (float* out, int n, const KickParams& p)   // addiert mono
    {
        const float dt = (float) (1.0 / sr);
        const float relStep = dt / 0.003f;
        for (auto& v : voices)
        {
            if (! v.on) continue;
            const float tau = std::max (0.02f, p.decay) / 4.6f;   // decay = Zeit bis rund -40 dB
            for (int i = 0; i < n; ++i)
            {
                const float t = v.t;
                const float f = p.tune * (1.0f + p.punch * (5.0f * std::exp (-t / 0.012f) + 1.6f * std::exp (-t / 0.05f)));
                v.ph += 6.2831853f * f * dt;
                if (v.ph > 6.2831853f) v.ph -= 6.2831853f;
                const float hold = 0.03f;
                const float amp = std::min (1.0f, t / 0.0006f) * (t < hold ? 1.0f : std::exp (-(t - hold) / tau));
                float x = std::tanh (1.6f * std::sin (v.ph) * amp) * 1.085f;
                if (t < 0.02f)
                {
                    v.rng = v.rng * 1664525u + 1013904223u;
                    const float w = (float) (std::int32_t) v.rng / 2147483648.0f;
                    x += p.click * (w - v.lastNoise) * 0.45f * std::exp (-t / 0.0022f);
                    v.lastNoise = w;
                }
                float g = v.vel;
                if (v.rel > 0.0f) { g *= v.rel; v.rel -= relStep; if (v.rel <= 0.0f) { v.on = false; break; } }
                out[i] += x * g;
                v.t += dt;
                if (t > hold && amp < 1.0e-4f) { v.on = false; break; }
            }
        }
    }

private:
    struct Voice { bool on = false; float vel = 1.0f, t = 0.0f, ph = 0.0f, rel = 0.0f, lastNoise = 0.0f; std::uint32_t rng = 0x5eed1234u; };
    std::array<Voice, 2> voices;
    int cur = 0;
    double sr = 44100.0;
};
} // namespace cq
