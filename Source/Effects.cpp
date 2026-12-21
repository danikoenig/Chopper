#include "Effects.h"
#include <algorithm>

namespace ChopperFx
{
//==============================================================================
void DjFilter::process (float* l, float* r, int n, float amount)
{
    float* ch[2] = { l, r };
    int done = 0;
    while (done < n)
    {
        const int len = std::min (16, n - done);
        cur += (amount - cur) * 0.25f;
        if (std::abs (amount - cur) < 1.0e-4f) cur = amount;

        const float a = juce::jlimit (0.0f, 1.0f, (std::abs (cur) - 0.03f) / 0.97f);   // kleine tote Zone um die Mitte
        if (a <= 0.0f)
        {
            for (auto& f : lp) f.reset();
            for (auto& f : hp) f.reset();
        }
        else
        {
            const bool low = cur < 0.0f;
            const float fc = low ? 20000.0f * std::pow (80.0f / 20000.0f, a) : 20.0f * std::pow (8000.0f / 20.0f, a);
            for (int c = 0; c < 2; ++c)
            {
                auto& f = low ? lp[c] : hp[c];
                (low ? hp[c] : lp[c]).reset();
                f.set (sr, fc, 0.3f, low ? FilterType::lowpass : FilterType::highpass);
                for (int i = 0; i < len; ++i)
                    ch[c][done + i] = f.process (ch[c][done + i]);
            }
        }
        done += len;
    }
}

//==============================================================================
void TapeDelay::prepare (double sampleRate)
{
    sr = sampleRate;
    int size = 1;
    while (size < (int) (sr * 4.5)) size <<= 1;
    for (auto& b : buf) b.assign ((size_t) size, 0.0f);
    mask = size - 1;
    reset();
}

void TapeDelay::reset()
{
    for (auto& b : buf) std::fill (b.begin(), b.end(), 0.0f);
    w = 0;
    curDelay = 0.0;
    for (auto& f : lp) f.reset();
    for (auto& f : hp) f.reset();
    lastTone = 99.0f;
}

float TapeDelay::sat (float x) const noexcept
{
    // weiche Bandsaettigung, kleine Pegel bleiben fast linear
    return std::tanh (x * 1.15f) / 1.15f;
}

float TapeDelay::read (int ch, double d) const noexcept
{
    const double pos = (double) w - d;
    const double fl = std::floor (pos);
    const float f = (float) (pos - fl);
    const int i = (int) fl;
    const auto& b = buf[ch];
    const float y0 = b[(size_t) ((i - 1) & mask)], y1 = b[(size_t) (i & mask)],
                y2 = b[(size_t) ((i + 1) & mask)], y3 = b[(size_t) ((i + 2) & mask)];
    const float c1 = 0.5f * (y2 - y0);
    const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
    const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
    return ((c3 * f + c2) * f + c1) * f + y1;
}

void TapeDelay::process (float* l, float* r, int n, const DelayParams& p)
{
    if (std::abs (p.tone - lastTone) > 1.0e-4f)
    {
        lastTone = p.tone;
        const float t = (p.tone + 1.0f) * 0.5f;
        const float lpf = 1500.0f * std::pow (16000.0f / 1500.0f, t);
        const float hpf = 60.0f * std::pow (400.0f / 60.0f, t);
        for (int c = 0; c < 2; ++c)
        {
            lp[c].set (sr, lpf, 0.1f, FilterType::lowpass);
            hp[c].set (sr, hpf, 0.1f, FilterType::highpass);
        }
    }
    const double target = juce::jlimit (8.0, (double) mask - 8.0, p.delaySec * sr);
    if (curDelay <= 0.0) curDelay = target;
    const float fb = juce::jlimit (0.0f, 1.1f, p.feedback);

    for (int i = 0; i < n; ++i)
    {
        curDelay += (target - curDelay) * 0.0004;   // Zeitwechsel gleitet (Repitch wie beim Band)
        const float yL = read (0, curDelay), yR = read (1, curDelay);
        const float fL = hp[0].process (lp[0].process (yL));
        const float fR = hp[1].process (lp[1].process (yR));
        float wL, wR;
        if (p.pingPong)
        {
            wL = 0.5f * (l[i] + r[i]) + fb * fR;
            wR = fb * fL;
        }
        else
        {
            wL = l[i] + fb * fL;
            wR = r[i] + fb * fR;
        }
        buf[0][(size_t) (w & mask)] = sat (wL);
        buf[1][(size_t) (w & mask)] = sat (wR);
        ++w;
        l[i] = yL;
        r[i] = yR;
    }
}

//==============================================================================
static const float roomMs[8] = { 11.3f, 13.7f, 16.1f, 18.9f, 21.4f, 24.7f, 27.3f, 31.1f };

void Room::prepare (double sampleRate)
{
    sr = sampleRate;
    for (int i = 0; i < N; ++i)
        line[i].assign ((size_t) (sr * 0.07) + 4, 0.0f);
    int size = 1;
    while (size < (int) (sr * 0.01) + 4) size <<= 1;
    for (auto& p : pre) p.assign ((size_t) size, 0.0f);
    preMask = size - 1;
    lastSize = -1.0f;
    reset();
}

void Room::reset()
{
    for (int i = 0; i < N; ++i) { std::fill (line[i].begin(), line[i].end(), 0.0f); pos[i] = 0; damp[i] = 0.0f; }
    for (auto& p : pre) std::fill (p.begin(), p.end(), 0.0f);
    preW = 0;
}

void Room::setSize (float size)
{
    lastSize = size;
    const float scale = 0.4f + 1.6f * size;
    for (int i = 0; i < N; ++i)
    {
        len[i] = juce::jlimit (8, (int) line[i].size() - 1, (int) (roomMs[i] * scale * 0.001f * (float) sr));
        pos[i] %= len[i];
    }
}

void Room::process (float* l, float* r, int n, const RoomParams& p)
{
    if (std::abs (p.size - lastSize) > 0.002f) setSize (p.size);
    const float rt60 = 0.15f * std::pow (2.0f / 0.15f, juce::jlimit (0.0f, 1.0f, p.decay));
    float g[N];
    for (int i = 0; i < N; ++i)
        g[i] = std::pow (10.0f, -3.0f * (float) len[i] / (rt60 * (float) sr));
    const float cutoff = 2500.0f * std::pow (12000.0f / 2500.0f, (p.tone + 1.0f) * 0.5f);
    const float dc = 1.0f - std::exp (-2.0f * juce::MathConstants<float>::pi * cutoff / (float) sr);
    const int preD = (int) (sr * 0.005);

    for (int s = 0; s < n; ++s)
    {
        pre[0][(size_t) (preW & preMask)] = l[s];
        pre[1][(size_t) (preW & preMask)] = r[s];
        const float inL = pre[0][(size_t) ((preW - preD) & preMask)];
        const float inR = pre[1][(size_t) ((preW - preD) & preMask)];
        ++preW;

        float o[N];
        for (int i = 0; i < N; ++i)
        {
            const float y = line[i][(size_t) pos[i]];
            damp[i] += dc * (y - damp[i]);
            o[i] = damp[i] * g[i];
        }
        // Hadamard 8x8 (schnelle Walsh-Transformation), normiert
        for (int h = 1; h < N; h <<= 1)
            for (int i = 0; i < N; i += h * 2)
                for (int j = i; j < i + h; ++j)
                {
                    const float a = o[j], b = o[j + h];
                    o[j] = a + b; o[j + h] = a - b;
                }
        const float norm = 0.35355339f;
        float outL = 0.0f, outR = 0.0f;
        for (int i = 0; i < N; ++i)
        {
            const float in = (i & 1) ? inR : inL;
            const float v = o[i] * norm + in * ((i & 2) ? -0.5f : 0.5f);
            const float y = line[i][(size_t) pos[i]];
            line[i][(size_t) pos[i]] = v;
            pos[i] = (pos[i] + 1) % len[i];
            if (i & 1) outR += y; else outL += y;
        }
        // lauter als bei CHOP (dort 0.4): sonst ist der Raum auch bei vollem Send kaum zu hoeren
        l[s] = outL * 1.13f;
        r[s] = outR * 1.13f;
    }
}

//==============================================================================
void Clipper::process (float* l, float* r, int n, float driveDb, bool hard)
{
    const float gIn = juce::Decibels::decibelsToGain (driveDb);
    const float k = hard ? 12.0f : 4.0f;
    const float invK = 1.0f / k;
    auto shape = [k, invK] (float x) { return x / std::pow (1.0f + std::pow (std::abs (x), k), invK); };
    for (int i = 0; i < n; ++i)
    {
        l[i] = shape (l[i] * gIn);
        r[i] = shape (r[i] * gIn);
    }
}
}
