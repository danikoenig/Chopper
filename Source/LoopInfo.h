#pragma once
// Taktzahl und Tempo eines Loops aus Laenge, Dateiname und DAW-Tempo bestimmen
#include <juce_core/juce_core.h>
#include <cmath>

struct LoopInfo
{
    int bars = 0;        // 0 = unbekannt, sonst 1, 2, 4, 8, 16, 32
    double bpm = 0.0;
    double seconds = 0.0; // davon genutzte Laenge (ohne Fahne hinter dem letzten Takt)

    static LoopInfo detect (double secs, const juce::String& name, double hostBpm)
    {
        LoopInfo r;
        r.seconds = secs;
        if (secs < 0.3) return r;
        auto fit = [&] (double bpm, double tol) -> int   // passende Taktzahl zu diesem Tempo, 0 = keine
        {
            const double bars = secs * bpm / 240.0;
            for (int b = 1; b <= 32; b *= 2) if (std::abs (bars / b - 1.0) < tol) return b;
            return 0;
        };
        auto take = [&] (int b) { r.bars = b; r.bpm = b * 240.0 / secs; return r; };

        // 1. Tempo im Dateinamen («Loop 126 bpm», «Perc_124»)
        double tagged = 0.0;
        const auto s = name.toLowerCase();
        for (int pass = 0; pass < 2; ++pass)
            for (int i = 0; i < s.length();)
            {
                if (! juce::CharacterFunctions::isDigit (s[i])) { ++i; continue; }
                int j = i;
                while (j < s.length() && (juce::CharacterFunctions::isDigit (s[j]) || (s[j] == '.' && juce::CharacterFunctions::isDigit (s[j + 1])))) ++j;
                const double v = s.substring (i, j).getDoubleValue();
                const bool tag = s.substring (j).trimCharactersAtStart (" _-").startsWith ("bpm")
                              || s.substring (0, i).trimCharactersAtEnd (" _-").endsWith ("bpm");
                if (v >= 60.0 && v <= 200.0 && tag == (pass == 0))
                {
                    if (tag && tagged <= 0.0) tagged = v;
                    if (const int b = fit (v, 0.015)) return take (b);
                }
                i = j;
            }
        // Tempo sicher bekannt, aber die Datei ist laenger: ganze Takte nehmen, Fahne weglassen
        if (tagged > 0.0)
        {
            const double bars = secs * tagged / 240.0;
            int b = 0;
            for (int k = 1; k <= 32 && k <= bars * 1.001; k *= 2) b = k;
            if (b > 0) { r.bars = b; r.bpm = tagged; r.seconds = b * 240.0 / tagged; return r; }
        }
        // 2. passt genau zum DAW-Tempo
        if (hostBpm > 20.0) if (const int b = fit (hostBpm, 0.03)) return take (b);
        // 3. uebliches Tempo: genau eine Taktzahl liegt zwischen 85 und 170 BPM
        for (int b = 1; b <= 32; b *= 2)
        {
            const double bpm = b * 240.0 / secs;
            if (bpm >= 85.0 && bpm < 170.0) return take (b);
        }
        return r;
    }
};
