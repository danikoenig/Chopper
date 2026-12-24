#pragma once
// CHOPPER - Sequencer und Kick (ohne JUCE, daher einzeln testbar).
// 2.0: ein Drum-Grid, 16 Pads x 16 Steps am DAW-Raster mit Swing. Jede Zelle: an, Velocity, Chance, Ratchet. Alles haengt nur von der Position ab: dieselbe Stelle im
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

// Eine Zelle im Grid: Pad x Step
struct Cell
{
    bool on = false;
    int vel = 127;      // 1..127
    int chance = 100;   // 0..100 %
    int ratchet = 1;    // 1..4
    int gate = 0;       // 0 = FULL (Slice spielt aus), 1..15 = Laenge in Achteln eines Steps
    int cut = 0;        // FILTER: 0 = offen, 1..31 = Tiefpass immer tiefer
    int pitch = 0;      // PITCH: Halbtoene -24..24

    bool operator== (const Cell& o) const { return pack() == o.pack(); }
    std::uint32_t pack() const
    {
        return (std::uint32_t) (on ? 1 : 0) | (std::uint32_t) (vel & 127) << 1 | (std::uint32_t) (chance & 127) << 8
             | (std::uint32_t) ((ratchet - 1) & 3) << 15 | (std::uint32_t) (gate & 15) << 17
             | (std::uint32_t) (cut & 31) << 21 | (std::uint32_t) (pitch & 63) << 26;
    }
    static Cell unpack (std::uint32_t v)
    {
        Cell c;
        c.on = (v & 1) != 0;
        c.vel = std::clamp ((int) (v >> 1 & 127), 1, 127);
        c.chance = std::clamp ((int) (v >> 8 & 127), 0, 100);
        c.ratchet = (int) (v >> 15 & 3) + 1;
        c.gate = (int) (v >> 17 & 15);
        c.cut = (int) (v >> 21 & 31);
        const int p = (int) (v >> 26 & 63);
        c.pitch = std::clamp (p >= 32 ? p - 64 : p, -24, 24);
        return c;
    }
};
constexpr int kCells = kPads * kSteps;

// Spuren wie beim OXI ONE: Werte pro Step (nicht pro Pad), jede Spur mit eigener Laenge
enum Lane { kVel = 0, kGate, kChance, kRatchet, kCut, kPitch, kLanes };
inline int laneDefault (int lane)
{
    static const int d[kLanes] = { 127, 0, 100, 1, 0, 0 };   // Velocity 127, Gate FULL, Chance 100 %, Ratchet 1, Filter offen, Pitch 0
    return d[std::clamp (lane, 0, kLanes - 1)];
}
inline int laneMin (int lane) { static const int m[kLanes] = { 1, 0, 0, 1, 0, -24 };  return m[lane]; }
inline int laneMax (int lane) { static const int m[kLanes] = { 127, 15, 100, 4, 31, 24 }; return m[lane]; }

struct Pattern
{
    std::array<Cell, kCells> cells {};
    std::array<std::array<int, kSteps>, kLanes> lane {};
    std::array<int, kLanes> laneLen {};
    Pattern() { resetLanes(); }
    void resetLane (int l) { lane[(size_t) l].fill (laneDefault (l)); laneLen[(size_t) l] = kSteps; }
    void resetLanes() { for (int l = 0; l < kLanes; ++l) resetLane (l); }
    Cell& operator[] (size_t i) { return cells[i]; }
    const Cell& operator[] (size_t i) const { return cells[i]; }
    auto begin() { return cells.begin(); }
    auto end() { return cells.end(); }
    auto begin() const { return cells.begin(); }
    auto end() const { return cells.end(); }
    bool operator== (const Pattern& o) const { return cells == o.cells && lane == o.lane && laneLen == o.laneLen; }
    int value (int l, int i) const { return lane[(size_t) l][(size_t) i]; }
};
inline Cell& cell (Pattern& p, int pad, int step) { return p[(size_t) (pad * kSteps + step)]; }
inline const Cell& cell (const Pattern& p, int pad, int step) { return p[(size_t) (pad * kSteps + step)]; }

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

// ORIGINAL: der Loop selbst. hits: Startpunkt 0..1 im Loop und Pad
struct SliceHit { double pos; int pad; };
inline Pattern makeOriginal (const std::vector<SliceHit>& hits)
{
    Pattern p;
    for (const auto& h : hits)
    {
        const int st = std::clamp ((int) std::floor (h.pos * kSteps + 0.5), 0, kSteps - 1);
        auto& c = cell (p, std::clamp (h.pad, 0, kPads - 1), st);
        c.on = true;
    }
    return p;
}

// Gewicht einer Stelle im Takt: Zaehlzeit, Achtel, Sechzehntel
inline float beatWeight (int st)
{
    if (st % 8 == 0) return 1.0f;
    if (st % 4 == 0) return 0.8f;
    if (st % 2 == 0) return 0.55f;
    return 0.3f;
}

// Eine Zeile wuerfeln. Ein Pad, das im Original oft vorkommt, bekommt mehr Schlaege
// MONO: das Pad, das auf diesem Step klingt (hoechste Nummer), -1 = keins
inline int monoPad (const Pattern& p, int st)
{
    for (int pad = kPads - 1; pad >= 0; --pad) if (cell (p, pad, st).on) return pad;
    return -1;
}

// MONO: pro Step nur einen Schlag behalten (zufaellig gewaehlt)
inline void thinToMono (Pattern& p, Rng& r)
{
    for (int st = 0; st < kSteps; ++st)
    {
        int on[kPads], n = 0;
        for (int pad = 0; pad < kPads; ++pad) if (cell (p, pad, st).on) on[n++] = pad;
        if (n < 2) continue;
        const int keep = on[r.i (n)];
        for (int i = 0; i < n; ++i) if (on[i] != keep) cell (p, on[i], st).on = false;
    }
}

inline void randomRow (Pattern& p, const Pattern& orig, int pad, float density, Rng& r)
{
    int inOrig = 0;
    for (int st = 0; st < kSteps; ++st) inOrig += cell (orig, pad, st).on ? 1 : 0;
    const float base = std::clamp (density, 0.0f, 1.0f) * (0.35f + 0.25f * (float) std::min (inOrig, 4));
    for (int st = 0; st < kSteps; ++st)
    {
        auto& c = cell (p, pad, st);
        c = {};
        float prob = base * beatWeight (st);
        if (cell (orig, pad, st).on) prob = std::max (prob, 0.55f + 0.4f * density);
        if (r.f() >= prob) continue;
        c.on = true;
    }
}

// RANDOM: neues Pattern fuer alle Pads, die eine Slice haben. density 0..1
inline Pattern makeRandom (const Pattern& orig, int numPads, float density, std::uint32_t seed)
{
    Rng r (seed);
    Pattern p;
    numPads = std::clamp (numPads, 0, kPads);
    if (numPads == 0) return p;
    // wenige Pads tragen den Groove, die anderen kommen nur ab und zu
    for (int pad = 0; pad < numPads; ++pad)
    {
        const bool lead = r.f() < 0.35f + 0.3f * density;
        randomRow (p, orig, pad, density * (lead ? 1.0f : 0.25f), r);
    }
    // nicht zu viele Schlaege pro Step
    for (int st = 0; st < kSteps; ++st)
    {
        int n = 0;
        for (int pad = 0; pad < kPads; ++pad) n += cell (p, pad, st).on ? 1 : 0;
        while (n > 2 + (int) (density * 2.0f))
        {
            const int pad = r.i (kPads);
            if (cell (p, pad, st).on) { cell (p, pad, st).on = false; --n; }
        }
    }
    // Velocity-Spur mit Akzenten auf den Zaehlzeiten, ab und zu ein Ratchet
    for (int st = 0; st < kSteps; ++st)
    {
        p.lane[kVel][(size_t) st] = std::clamp ((int) (80.0f + 47.0f * beatWeight (st) * (0.75f + 0.25f * r.f())), 1, 127);
        if (r.f() < 0.05f * density) p.lane[kRatchet][(size_t) st] = 2;
    }
    // der erste Schlag bleibt
    bool any = false;
    for (int pad = 0; pad < kPads; ++pad) any = any || cell (p, pad, 0).on;
    if (! any) cell (p, 0, 0).on = true;
    return p;
}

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
    bool seq = true, kick = false, gate = false;
    bool mono = false;        // MONO: pro Step spielt nur der Schlag mit der hoechsten Pad-Nummer
    int rate = 4, len = kSteps, order = kFwd;
    float swing = 0.5f;       // 0.5 gerade .. 0.75
    int kickPat = 0, fillBars = 0;
    float ghost = 0.0f;
};

struct Hit
{
    int offset = 0;
    bool kick = false;
    int pad = 0;              // Pad = Kanal
    int step = 0;
    float vel = 1.0f;
    double life = -1.0;       // Laenge in Samples (bzw. Ticks), < 0 = Slice spielt aus
    int cut = 0, pitch = 0;   // FILTER und PITCH des Schlags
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
            const double t0 = (double) k * rb + ((k & 1) ? (double) sw * rb : 0.0);
            // jede Spur laeuft mit ihrer eigenen Laenge
            const auto& P = *c.pattern;
            auto lv = [&] (int l) { return P.value (l, stepIndex (k, P.laneLen[(size_t) l], c.order)); };
            const int vel = lv (kVel), gate = lv (kGate), chance = lv (kChance), ratchet = std::clamp (lv (kRatchet), 1, 4), cut = lv (kCut), pitch = lv (kPitch);
            const int only = c.mono ? monoPad (P, idx) : -1;
            for (int pad = 0; pad < kPads; ++pad)
            {
                if (c.mono && pad != only) continue;
                const auto& s = cell (P, pad, idx);
                if (! s.on || (chance < 100 && (int) (hash32 (k * kPads + pad, 23u) % 100u) >= chance)) continue;
                const double sub = rb / ratchet;
                for (int j = 0; j < ratchet; ++j)
                {
                    const double t = t0 + j * sub;
                    if (t < b0 - eps || t >= b1 - eps) continue;
                    Hit h;
                    h.pad = pad; h.step = idx; h.cut = cut; h.pitch = pitch;
                    h.vel = (float) vel / 127.0f * (1.0f - 0.1f * (float) j);
                    // GATE (Achtel eines Steps), sonst globales GATE, sonst spielt die Slice aus
                    if (gate > 0) h.life = std::min (gate / 8.0 * rb, ratchet > 1 ? sub : 1.0e9) * spb;
                    else h.life = c.gate || ratchet > 1 ? sub * spb : -1.0;
                    push (h, t);
                }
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
