#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>

// Slicing eines Loops: Transienten-Erkennung (wie ReCycle Sensitivity) oder gleichmaessiges Raster
// mit optionalem Snap auf Transienten. Jeder Schnitt landet auf einem Nulldurchgang.
namespace Slicer
{
    constexpr int maxSlices = 16;

    struct Settings
    {
        bool  transientMode = true;   // false = Grid
        float sensitivity = 0.5f;     // 0..1
        int   gridSlices = 16;        // 4, 8, 16
        bool  snap = true;            // nur Grid: Marker auf naechsten Transienten
    };

    // Onset-Staerke je Hop (fuer Transienten-Erkennung)
    struct Analysis
    {
        int hop = 256;
        std::vector<float> flux;      // Onset-Funktion
        std::vector<int> peaks;       // Kandidaten (Sample-Positionen), nach Staerke absteigend
        std::vector<float> peakStrength;
    };

    Analysis analyse (const juce::AudioBuffer<float>& audio, double sampleRate);

    // Handarbeit im Transient-Mode (wie ReCycle): gesperrte Marker bleiben immer,
    // geloeschte automatische Marker kommen nicht wieder
    struct Edits
    {
        std::vector<int> locked;      // Sample-Positionen, exakt (nicht erneut auf Nulldurchgang gesetzt)
        std::vector<int> removed;     // geloescht: kein automatischer Marker mehr, der Platz bleibt leer
        std::vector<int> moved;       // verschoben: kein automatischer Marker mehr, Platz hat der gesperrte
        // Position 0 in removed/moved: der Start-Marker ist weg, die erste Slice beginnt beim ersten Marker
    };

    struct Result
    {
        std::vector<int> active;      // aufsteigend (Grid: erster = 0), hoechstens maxSlices
        std::vector<int> inactive;    // Marker ueber dem 16er-Limit (grau angezeigt, spielen nicht)
    };

    // Transient: erst gesperrte Marker, dann die staerksten Transienten bis zum Limit.
    // Grid: Raster, Edits werden ignoriert.
    Result computeSlices (const juce::AudioBuffer<float>& audio, double sampleRate,
                         const Analysis& an, const Settings& s, const Edits& edits = {});

    // naechster Nulldurchgang (Mono-Summe) innerhalb von +-maxDist Samples, bevorzugt davor
    int snapToZeroCrossing (const juce::AudioBuffer<float>& audio, int pos, int maxDist);
}
