#pragma once
// LFOs wie in Serum: Formen, Sync oder Hz, Smooth, Rise, Delay, Phase, Retrigger.
// Ausgabe bipolar -1..+1. Zeit in Beats (Sync) bzw. Sekunden (Hz).
#include <algorithm>
#include <array>
#include <cmath>
#include <random>
#include <vector>

namespace psy::lfo
{
constexpr int numLfos = 4;
constexpr int numSlots = 8;
constexpr int numPoints = 16;

enum Shape { Sine = 0, Triangle, SawUp, SawDown, Square, SampleHold, SampleHoldSmooth, SampleGlide, Custom, NumShapes };

inline const std::vector<const char*>& shapeNames()
{
    static const std::vector<const char*> n = { "Sinus", "Dreieck", "Säge auf", "Säge ab", "Rechteck", "S&H (Zufall)", "S&H Smooth", "Sample & Glide", "Eigene (zeichnen)" };
    return n;
}
inline const std::vector<const char*>& rateNames()
{
    static const std::vector<const char*> n = { "8 Takte", "4 Takte", "2 Takte", "1 Takt", "1/2", "1/4", "1/8", "1/16", "1/32", "1/4 T", "1/8 T", "1/16 T", "1/4 .", "1/8 ." };
    return n;
}
inline double rateBeats (int i)
{
    static const double b[] = { 32.0, 16.0, 8.0, 4.0, 2.0, 1.0, 0.5, 0.25, 0.125, 2.0 / 3.0, 1.0 / 3.0, 1.0 / 6.0, 1.5, 0.75 };
    return b[std::clamp (i, 0, 13)];
}
inline const std::vector<const char*>& targetNames()
{
    static const std::vector<const char*> n = { "MIDI CC (Serum: MIDI Learn)", "Pitchbend", "Velocity", "Notenlänge" };
    return n;
}

struct Settings
{
    int shape = Sine;
    bool hz = false;
    int rate = 5;
    double hzValue = 1.0;
    float smooth = 0.0f;     // 0..1
    double rise = 0.0;       // Beats
    double delay = 0.0;      // Beats
    float phase = 0.0f;      // 0..1
    bool perKey = false;     // Retrigger pro Taste
};

class Engine
{
public:
    // Wert bei Zyklus-Position p (0..1) – deterministische Formen
    static float shapeAt (int shape, double p, const std::array<float, numPoints>& pts)
    {
        p = p - std::floor (p);
        switch (shape)
        {
            case Sine:     return (float) std::sin (p * 6.283185307179586);
            case Triangle: return (float) (p < 0.25 ? 4 * p : p < 0.75 ? 2 - 4 * p : 4 * p - 4);
            case SawUp:    return (float) (2 * p - 1);
            case SawDown:  return (float) (1 - 2 * p);
            case Square:   return p < 0.5 ? 1.0f : -1.0f;
            case Custom:
            {
                const double x = p * numPoints;
                const int i = (int) x % numPoints, j = (i + 1) % numPoints;
                const double f = x - std::floor (x);
                return (float) ((pts[(size_t) i] + (pts[(size_t) j] - pts[(size_t) i]) * f) * 2.0 - 1.0);
            }
            default:       return 0.0f;
        }
    }

    // pos = Zyklen seit Start (kontinuierlich), sinceTrig = Beats seit Tastendruck (für Rise/Delay)
    float process (const Settings& s, double pos, double sinceTrig, double dtSeconds, const std::array<float, numPoints>& pts)
    {
        pos += s.phase;
        const long long cycle = (long long) std::floor (pos);
        const double p = pos - (double) cycle;
        if (cycle != lastCycle)
        {
            prevRand = nextRand;
            nextRand = std::uniform_real_distribution<float> (-1.0f, 1.0f) (rng);
            lastCycle = cycle;
        }
        float v;
        switch (s.shape)
        {
            case SampleHold:       v = nextRand; break;
            case SampleHoldSmooth: { const float f = (float) (0.5 - 0.5 * std::cos (p * 3.141592653589793)); v = prevRand + (nextRand - prevRand) * f; break; }
            case SampleGlide:      { const float f = (float) std::min (1.0, p / 0.35); v = prevRand + (nextRand - prevRand) * f; break; }
            default:               v = shapeAt (s.shape, p, pts); break;
        }
        // Delay + Rise
        if (s.delay > 0.0 || s.rise > 0.0)
        {
            double t = sinceTrig - s.delay;
            float g = t <= 0.0 ? 0.0f : (s.rise > 0.0 ? (float) std::min (1.0, t / s.rise) : 1.0f);
            v *= g;
        }
        // Smooth: Glättung (bis ca. 250 ms)
        if (s.smooth > 0.001f)
        {
            const double tau = 0.25 * s.smooth * s.smooth + 0.002;
            const float a = (float) std::exp (-dtSeconds / tau);
            smoothed = smoothed * a + v * (1.0f - a);
            v = smoothed;
        }
        else smoothed = v;
        return std::clamp (v, -1.0f, 1.0f);
    }

private:
    long long lastCycle = -1;
    float prevRand = 0.0f, nextRand = 0.0f, smoothed = 0.0f;
    std::mt19937 rng { 4242u };
};
} // namespace psy::lfo
