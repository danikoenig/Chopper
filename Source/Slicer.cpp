#include "Slicer.h"
#include <algorithm>
#include <cmath>
#include <numeric>

namespace Slicer
{
static float monoAt (const juce::AudioBuffer<float>& a, int i)
{
    float s = 0.0f;
    for (int c = 0; c < a.getNumChannels(); ++c)
        s += a.getSample (c, i);
    return s / (float) juce::jmax (1, a.getNumChannels());
}

int snapToZeroCrossing (const juce::AudioBuffer<float>& audio, int pos, int maxDist)
{
    const int n = audio.getNumSamples();
    if (pos <= 0 || n < 2) return 0;
    pos = juce::jlimit (1, n - 1, pos);
    // erst rueckwaerts (der Schnitt soll vor dem Schlag liegen), dann vorwaerts
    for (int d = 0; d <= maxDist; ++d)
    {
        const int a = pos - d;
        if (a >= 1 && (monoAt (audio, a - 1) <= 0.0f) != (monoAt (audio, a) <= 0.0f))
            return a;
        const int b = pos + d;
        if (d > 0 && d <= maxDist / 2 && b < n && (monoAt (audio, b - 1) <= 0.0f) != (monoAt (audio, b) <= 0.0f))
            return b;
    }
    return pos;
}

Analysis analyse (const juce::AudioBuffer<float>& audio, double sampleRate)
{
    Analysis an;
    const int n = audio.getNumSamples();
    an.hop = sampleRate > 60000.0 ? 512 : 256;
    const int hop = an.hop;
    const int frames = n / hop;
    if (frames < 4) return an;

    // Energie je Frame, Hoehen betont (erste Ableitung), logarithmisch
    std::vector<float> e ((size_t) frames, 0.0f);
    float prev = 0.0f;
    for (int f = 0; f < frames; ++f)
    {
        double acc = 0.0;
        for (int i = f * hop; i < (f + 1) * hop; ++i)
        {
            const float x = monoAt (audio, i);
            const float d = x - prev;
            prev = x;
            acc += (double) x * x + 4.0 * (double) d * d;
        }
        e[(size_t) f] = (float) std::log (1.0e-9 + acc / hop);
    }

    an.flux.assign ((size_t) frames, 0.0f);
    for (int f = 1; f < frames; ++f)
        an.flux[(size_t) f] = std::max (0.0f, e[(size_t) f] - e[(size_t) f - 1]);

    // lokale Maxima
    struct Cand { int pos; float s; };
    std::vector<Cand> cands;
    for (int f = 1; f < frames - 1; ++f)
    {
        const float v = an.flux[(size_t) f];
        if (v < 0.35f) continue;   // ca. 1.5 dB Anstieg, darunter ist es kein Schlag
        bool isMax = true;
        for (int k = -3; k <= 3 && isMax; ++k)
        {
            const int j = f + k;
            if (k != 0 && j >= 0 && j < frames && an.flux[(size_t) j] > v) isMax = false;
        }
        if (! isMax) continue;

        // Position verfeinern: erster Sample im Fenster, der 20 % der Spitze erreicht
        const int w0 = std::max (0, (f - 1) * hop), w1 = std::min (n, (f + 2) * hop);
        float pk = 0.0f;
        for (int i = w0; i < w1; ++i) pk = std::max (pk, std::abs (monoAt (audio, i)));
        int p = f * hop;
        for (int i = w0; i < w1; ++i)
            if (std::abs (monoAt (audio, i)) >= 0.2f * pk) { p = i; break; }
        cands.push_back ({ p, v });
    }
    std::sort (cands.begin(), cands.end(), [] (const Cand& a, const Cand& b) { return a.s > b.s; });
    for (auto& c : cands) { an.peaks.push_back (c.pos); an.peakStrength.push_back (c.s); }
    return an;
}

Result computeSlices (const juce::AudioBuffer<float>& audio, double sampleRate,
                     const Analysis& an, const Settings& s, const Edits& edits)
{
    const int n = audio.getNumSamples();
    Result res;
    auto& out = res.active;
    if (n <= 0) return res;
    const int zcDist = (int) (sampleRate * 0.002);
    const int minGap = (int) (sampleRate * 0.04);

    if (s.transientMode)
    {
        auto startGone = [] (const std::vector<int>& v)
        {
            for (int q : v) if (q < 64) return true;
            return false;
        };
        const bool keepStart = ! startGone (edits.removed) && ! startGone (edits.moved);
        if (keepStart) out.push_back (0);

        // 1. gesperrte Marker: immer aktiv (bis zum Limit, der Rest grau)
        std::vector<int> locked;
        for (int p : edits.locked) if (p >= 64 && p < n - 64) locked.push_back (p);
        std::sort (locked.begin(), locked.end());
        locked.erase (std::unique (locked.begin(), locked.end(), [] (int a, int b) { return b - a < 64; }), locked.end());
        for (int p : locked)
        {
            if ((int) out.size() < maxSlices) out.push_back (p);
            else res.inactive.push_back (p);
        }

        // 2. automatische Marker nach Staerke
        const float sens = juce::jlimit (0.0f, 1.0f, s.sensitivity);
        if (! an.peaks.empty() && sens >= 0.01f)   // ganz links: nur gesperrte Marker
        {
            const float maxS = an.peakStrength.front();
            const float thr = maxS * 0.6f * std::pow (0.02f / 0.6f, sens);
            // Untere Haelfte begrenzt auch die Anzahl: wenig = 4 Slices, ab 0.5 = 16.
            // Sonst gibt ein Loop mit gleich lauten Schlaegen (Shaker, Hats) immer 16.
            // Gesperrte und geloeschte Marker zaehlen mit, damit nichts nachrueckt.
            const int cap = juce::jlimit (2, maxSlices, (int) std::lround (4.0f + 24.0f * sens));
            // Kandidaten ueber der Schwelle, gleich starke nach Taktposition ordnen (Eins, Halbe, Viertel ...)
            struct C { int pos; float score; };
            std::vector<C> cand;
            for (size_t i = 0; i < an.peaks.size(); ++i)
            {
                if (an.peakStrength[i] < thr) break;
                const int p = an.peaks[i];
                const float db = juce::Decibels::gainToDecibels (an.peakStrength[i] / maxS, -100.0f);
                const double f = (double) p / (double) n;
                int metric = 0;
                for (int k = 0; k <= 6; ++k)
                {
                    const double x = f * (double) (1 << k);
                    if (std::abs (x - std::round (x)) < 0.015 * (double) (1 << k)) { metric = 7 - k; break; }
                }
                // je Rasterstufe 1.5 dB Bonus: bei fast gleich lauten Schlaegen gewinnen Viertel vor Achteln
                cand.push_back ({ p, db + 1.5f * (float) metric });
            }
            std::stable_sort (cand.begin(), cand.end(), [] (const C& a, const C& b)
            { return a.score > b.score; });
            auto nearAny = [&] (const std::vector<int>& v, int p)
            {
                for (int q : v) if (std::abs (q - p) < minGap) return true;
                return false;
            };
            // geloeschte Marker: jeder belegt genau einen Platz, damit nichts nachrueckt
            std::vector<char> removedUsed (edits.removed.size(), 0);
            auto hitRemoved = [&] (int p, bool& first)
            {
                for (size_t k = 0; k < edits.removed.size(); ++k)
                {
                    const int q = edits.removed[k];
                    if (q >= 64 && std::abs (q - p) < minGap)
                    {
                        first = ! removedUsed[k];
                        removedUsed[k] = 1;
                        return true;
                    }
                }
                return false;
            };
            bool movedNear = false;
            int used = (int) out.size() + (startGone (edits.removed) ? 1 : 0);   // geloeschter Start belegt seinen Platz
            for (auto& c : cand)
            {
                if (nearAny (out, c.pos) || nearAny (res.inactive, c.pos)) continue;
                if (c.pos < minGap && ! keepStart) continue;
                movedNear = false;
                for (int q : edits.moved) if (q >= 64 && std::abs (q - c.pos) < minGap) movedNear = true;
                if (movedNear) continue;
                bool first = false;
                if (hitRemoved (c.pos, first)) { if (first) ++used; continue; }   // Platz bleibt leer
                if (used < cap)
                {
                    out.push_back (snapToZeroCrossing (audio, c.pos, zcDist));
                    ++used;
                }
                else if (cap == maxSlices && (int) res.inactive.size() < 48)
                    res.inactive.push_back (snapToZeroCrossing (audio, c.pos, zcDist));   // nur am 16er-Limit grau zeigen
                else if (cap < maxSlices)
                    break;
            }
        }
        std::sort (out.begin(), out.end());
        if (out.empty()) out.push_back (0);
    }
    else
    {
        const int num = juce::jlimit (1, maxSlices, s.gridSlices);
        const double len = (double) n / num;
        for (int i = 0; i < num; ++i)
        {
            int p = (int) std::lround (i * len);
            if (s.snap && i > 0)
            {
                const int win = (int) std::min (len * 0.3, sampleRate * 0.06);
                int best = -1, bestD = win + 1;
                for (int c : an.peaks)
                {
                    const int d = std::abs (c - p);
                    if (d < bestD) { bestD = d; best = c; }
                }
                if (best >= 0) p = best;
            }
            out.push_back (snapToZeroCrossing (audio, p, zcDist));
        }
        out[0] = 0;
    }

    std::sort (out.begin(), out.end());
    out.erase (std::unique (out.begin(), out.end(), [] (int a, int b) { return b - a < 64; }), out.end());
    std::sort (res.inactive.begin(), res.inactive.end());
    return res;
}
}
