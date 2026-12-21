#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>
#include <vector>

namespace ChopperFx
{
enum class FilterType { lowpass = 0, bandpass, highpass };

// Zustandsvariablen-Filter (TPT), wie in Surge
class Svf
{
public:
    void set (double sr, float fc, float resonance, FilterType t) noexcept
    {
        const float maxFc = (float) (0.45 * sr);
        fc = juce::jlimit (20.0f, juce::jmin (20000.0f, maxFc), fc);
        k = 1.41f - 1.33f * juce::jlimit (0.0f, 1.0f, resonance);
        const float g = std::tan (juce::MathConstants<float>::pi * fc / (float) sr);
        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
        type = t;
    }
    float process (float x) noexcept
    {
        const float v3 = x - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        switch (type)
        {
            case FilterType::lowpass:  return v2;
            case FilterType::bandpass: return v1;
            case FilterType::highpass: return x - k * v1 - v2;
        }
        return v2;
    }
    void reset() noexcept { ic1 = ic2 = 0.0f; }

private:
    float a1 = 0, a2 = 0, a3 = 0, k = 1, ic1 = 0, ic2 = 0;
    FilterType type = FilterType::lowpass;
};

// DJ-Filter (COLOR): links Tiefpass (dumpfer), Mitte aus, rechts Hochpass (duenner). Wie in Surge.
class DjFilter
{
public:
    void prepare (double sampleRate) { sr = sampleRate; reset(); }
    void reset() { for (auto& f : lp) f.reset(); for (auto& f : hp) f.reset(); cur = 0.0f; }
    // amount -1..1, verarbeitet in place
    void process (float* l, float* r, int n, float amount);

private:
    double sr = 44100.0;
    Svf lp[2], hp[2];
    float cur = 0.0f;
};

// Delay mit Filter und Bandsaettigung im Feedback (nach dem Vorbild des Dub Delay), Ping-Pong
struct DelayParams
{
    double delaySec = 0.375;
    float feedback = 0.3f;    // 0..1.1 (ab ca. 1 Eigenschwingung, weich begrenzt)
    float tone = 0.0f;        // -1 dunkel .. +1 hell
    bool  pingPong = false;
};

class TapeDelay
{
public:
    void prepare (double sampleRate);
    void reset();
    void process (float* l, float* r, int n, const DelayParams& p);   // in: Send-Summe, out: nur Effekt

private:
    double sr = 44100.0;
    std::vector<float> buf[2];
    int mask = 0, w = 0;
    double curDelay = 0.0;
    Svf lp[2], hp[2];
    float lastTone = 99.0f;
    float sat (float x) const noexcept;
    float read (int ch, double d) const noexcept;
};

// Kurzer Drum-Room: Feedback-Delay-Netzwerk mit 8 Leitungen
struct RoomParams
{
    float size = 0.3f;    // 0..1
    float decay = 0.3f;   // 0..1 -> 0.15 .. 2.0 s
    float tone = 0.0f;    // -1 dunkel .. +1 hell
};

class Room
{
public:
    void prepare (double sampleRate);
    void reset();
    void process (float* l, float* r, int n, const RoomParams& p);   // in: Send-Summe, out: nur Effekt

private:
    static constexpr int N = 8;
    double sr = 44100.0;
    std::vector<float> line[N];
    int len[N] {}, pos[N] {};
    float damp[N] {};
    std::vector<float> pre[2];
    int preW = 0, preMask = 0;
    float lastSize = -1.0f;
    void setSize (float size);
};

// Clipper (Kurve wie KNACK): y = x / (1 + |x|^k)^(1/k), soft k klein, hard k gross
class Clipper
{
public:
    void process (float* l, float* r, int n, float driveDb, bool hard);
};
}
