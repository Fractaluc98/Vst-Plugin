#pragma once
// LFOs wie in Serum: Formen, eigene Kurven mit Punkten, Sync (Notenwerte) oder Hz, Bipolar/Unipolar,
// Depth, Offset, Phase, Skew/Pulsbreite, Smooth, Delay, Rise (Fade-in), Fall, Zufall, Quantisierung,
// Modi: frei zum Song, pro Taste, One Shot, frei laufend.
// Ausgabe: bipolar -1..+1 bzw. unipolar 0..+1 (vor Depth/Offset). Zeit in Beats (Sync) bzw. Sekunden (Hz).
// Alles hier ist echtzeitfest: keine Speicher-Anforderung im Audio-Thread.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <random>
#include <cstdio>
#include <string>
#include <vector>

namespace psy::lfo
{
constexpr int numLfos = 4;
constexpr int numSlots = 16;
constexpr int numPoints = 16;          // altes Raster (Projekte von früher)
constexpr int maxCurvePoints = 32;

// neue Formen immer hinten anhängen (gespeicherte Projekte)
enum Shape { Sine = 0, Triangle, SawUp, SawDown, Square, SampleHold, SampleHoldSmooth, SampleGlide, Custom,
             Exponential, Logarithmic, FibonacciCurve, SteppedRandom, Pulse, Noise, NumShapes };

inline const std::vector<const char*>& shapeNames()
{
    static const std::vector<const char*> n = { "Sinus", "Dreieck", "Säge auf", "Säge ab", "Rechteck", "Sample & Hold", "Zufall weich (Smooth Random)", "Sample & Glide", "Eigene Kurve (zeichnen)",
                                                "Exponentiell", "Logarithmisch", "Fibonacci-Kurve", "Zufall gestuft (8 Stufen)", "Puls (Breite)", "Zufall (Rauschen)" };
    return n;
}
// alte Tempo-Liste (nur noch zum Übernehmen alter Projekte)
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
// neue Tempo-Liste: geordnet von langsam nach schnell (für den Tempo-Knopf)
inline const std::vector<const char*>& syncNames()
{
    static const std::vector<const char*> n = { "8 Takte", "4 Takte", "2 Takte", "1/1 .", "1/1", "1/2 .", "1/1 T", "1/2", "1/4 .", "1/2 T", "1/4",
                                                "1/8 .", "1/4 T", "1/8", "1/16 .", "1/8 T", "1/16", "1/32 .", "1/16 T", "1/32", "1/32 T", "1/64" };
    return n;
}
inline double syncBeats (int i)
{
    static const double b[] = { 32.0, 16.0, 8.0, 6.0, 4.0, 3.0, 8.0 / 3.0, 2.0, 1.5, 4.0 / 3.0, 1.0,
                                0.75, 2.0 / 3.0, 0.5, 0.375, 1.0 / 3.0, 0.25, 0.1875, 1.0 / 6.0, 0.125, 1.0 / 12.0, 0.0625 };
    return b[std::clamp (i, 0, 21)];
}
inline int syncFromOldRate (int old)
{
    const double beats = rateBeats (old);
    int best = 10;   // 1/4
    for (int i = 0; i < 22; ++i) if (std::abs (syncBeats (i) - beats) < std::abs (syncBeats (best) - beats)) best = i;
    return best;
}
inline const std::vector<const char*>& modeNames()
{
    static const std::vector<const char*> n = { "Frei (zum Song)", "Pro Taste (Retrigger)", "One Shot (pro Taste)", "Frei laufend" };
    return n;
}
inline const std::vector<const char*>& targetNames()
{
    static const std::vector<const char*> n = { "MIDI CC (Serum: MIDI Learn)", "Pitchbend", "Velocity", "Notenlänge",
                                                "Dichte (Generatoren)", "Oktave (Generatoren)",
                                                "Plugin-Regler (hingezogen)" };
    return n;
}

// ---------------- Eigene Kurve: bis zu 32 Punkte, je Abschnitt Linear / Weich / Stufe ----------------
enum Interp { Linear = 0, Smooth, Step };

struct Curve
{
    int n = 0;
    std::array<float, maxCurvePoints> x {}, y {};        // x 0..1 aufsteigend, y 0..1
    std::array<uint8_t, maxCurvePoints> interp {};       // Art des Abschnitts ab Punkt k

    static Curve standard()
    {
        Curve c;
        const float xs[] = { 0.0f, 0.25f, 0.5f, 0.75f };
        const float ys[] = { 1.0f, 0.2f, 0.6f, 0.2f };
        for (int k = 0; k < 4; ++k) { c.x[(size_t) k] = xs[k]; c.y[(size_t) k] = ys[k]; c.interp[(size_t) k] = Linear; }
        c.n = 4;
        return c;
    }
    static Curve fromGrid (const float* v, int count)
    {
        Curve c;
        c.n = std::min (count, maxCurvePoints);
        for (int k = 0; k < c.n; ++k) { c.x[(size_t) k] = (float) k / (float) count; c.y[(size_t) k] = std::clamp (v[k], 0.0f, 1.0f); c.interp[(size_t) k] = Linear; }
        return c;
    }
    // Wert 0..1 an Position p (0..1, zyklisch)
    float at (double p) const
    {
        if (n <= 0) return 0.5f;
        if (n == 1) return y[0];
        p -= std::floor (p);
        int k = -1;
        for (int i = 0; i < n; ++i) if (x[(size_t) i] <= p) k = i;
        double x0, x1;
        if (k < 0) { k = n - 1; x0 = x[(size_t) k] - 1.0; x1 = x[0]; }
        else       { x0 = x[(size_t) k]; x1 = k + 1 < n ? x[(size_t) k + 1] : x[0] + 1.0; }
        const float y0 = y[(size_t) k], y1 = y[(size_t) ((k + 1) % n)];
        const double pp = p;
        const double span = std::max (1e-6, x1 - x0);
        double f = std::clamp ((pp - x0) / span, 0.0, 1.0);
        switch (interp[(size_t) k])
        {
            case Step:   f = 0.0; break;
            case Smooth: f = 0.5 - 0.5 * std::cos (f * 3.141592653589793); break;
            default: break;
        }
        return (float) (y0 + (y1 - y0) * f);
    }
    void sort()
    {
        for (int i = 1; i < n; ++i)
            for (int j = i; j > 0 && x[(size_t) j - 1] > x[(size_t) j]; --j)
            {
                std::swap (x[(size_t) j - 1], x[(size_t) j]); std::swap (y[(size_t) j - 1], y[(size_t) j]); std::swap (interp[(size_t) j - 1], interp[(size_t) j]);
            }
    }
    int add (float px, float py, int in = Linear)
    {
        if (n >= maxCurvePoints) return -1;
        x[(size_t) n] = std::clamp (px, 0.0f, 0.999f); y[(size_t) n] = std::clamp (py, 0.0f, 1.0f); interp[(size_t) n] = (uint8_t) in;
        ++n;
        const float keepX = std::clamp (px, 0.0f, 0.999f);
        sort();
        for (int k = 0; k < n; ++k) if (x[(size_t) k] == keepX) return k;
        return n - 1;
    }
    void remove (int k)
    {
        if (k < 0 || k >= n || n <= 1) return;
        for (int i = k; i < n - 1; ++i) { x[(size_t) i] = x[(size_t) i + 1]; y[(size_t) i] = y[(size_t) i + 1]; interp[(size_t) i] = interp[(size_t) i + 1]; }
        --n;
    }
    void invert() { for (int k = 0; k < n; ++k) y[(size_t) k] = 1.0f - y[(size_t) k]; }
    void reverse()                                   // zeitlich umkehren
    {
        Curve c; c.n = 0;
        for (int k = n - 1; k >= 0; --k)
        {
            const int i = c.n++;
            c.x[(size_t) i] = x[(size_t) k] <= 0.0f ? 0.0f : 1.0f - x[(size_t) k];
            c.y[(size_t) i] = y[(size_t) k];
            c.interp[(size_t) i] = interp[(size_t) (k > 0 ? k - 1 : n - 1)];
        }
        c.sort();
        *this = c;
    }
    void mirror()                                    // erste Hälfte, gespiegelt in die zweite
    {
        Curve c;
        for (int k = 0; k < n && c.n < maxCurvePoints / 2; ++k)
            if (x[(size_t) k] < 0.5f || n == 1) { c.x[(size_t) c.n] = x[(size_t) k]; c.y[(size_t) c.n] = y[(size_t) k]; c.interp[(size_t) c.n] = interp[(size_t) k]; ++c.n; }
        if (c.n == 0) return;
        for (int k = c.n - 1; k >= 0 && c.n < maxCurvePoints; --k)
        {
            const float mx = 1.0f - c.x[(size_t) k];
            if (mx >= 1.0f || mx <= 0.5f) continue;
            c.x[(size_t) c.n] = mx; c.y[(size_t) c.n] = c.y[(size_t) k]; c.interp[(size_t) c.n] = c.interp[(size_t) (k > 0 ? k - 1 : 0)]; ++c.n;
        }
        c.sort();
        *this = c;
    }
    void repeat()                                    // zweimal pro Zyklus
    {
        if (n * 2 > maxCurvePoints) return;
        Curve c; c.n = n * 2;
        for (int k = 0; k < n; ++k)
        {
            c.x[(size_t) k] = x[(size_t) k] * 0.5f;            c.y[(size_t) k] = y[(size_t) k];            c.interp[(size_t) k] = interp[(size_t) k];
            c.x[(size_t) (k + n)] = 0.5f + x[(size_t) k] * 0.5f; c.y[(size_t) (k + n)] = y[(size_t) k];     c.interp[(size_t) (k + n)] = interp[(size_t) k];
        }
        *this = c;
    }
    std::string toString() const
    {
        std::string s;
        for (int k = 0; k < n; ++k)
            s += std::to_string ((int) std::lround (x[(size_t) k] * 10000.0f)) + ":" + std::to_string ((int) std::lround (y[(size_t) k] * 10000.0f)) + ":"
                 + std::to_string ((int) interp[(size_t) k]) + ";";
        return s;
    }
    static Curve fromString (const std::string& s)
    {
        Curve c;
        size_t pos = 0;
        while (pos < s.size() && c.n < maxCurvePoints)
        {
            const size_t end = s.find (';', pos);
            const std::string tok = s.substr (pos, end == std::string::npos ? std::string::npos : end - pos);
            int a = 0, b = 0, i = 0;
            if (std::sscanf (tok.c_str(), "%d:%d:%d", &a, &b, &i) >= 2)
            {
                c.x[(size_t) c.n] = std::clamp ((float) a / 10000.0f, 0.0f, 0.999f);
                c.y[(size_t) c.n] = std::clamp ((float) b / 10000.0f, 0.0f, 1.0f);
                c.interp[(size_t) c.n] = (uint8_t) std::clamp (i, 0, 2);
                ++c.n;
            }
            if (end == std::string::npos) break;
            pos = end + 1;
        }
        c.sort();
        return c.n > 0 ? c : standard();
    }
};

struct Settings
{
    bool on = true;
    int shape = Sine;
    bool hz = false;
    int rate = 10;           // Index in syncNames()
    double hzValue = 1.0;
    bool unipolar = false;
    float depth = 1.0f;      // 0..1
    float offset = 0.0f;     // -1..1
    float width = 0.5f;      // Skew bzw. Pulsbreite (0.5 = neutral)
    float smooth = 0.0f;     // 0..1
    double rise = 0.0;       // Beats (Fade-in)
    double delay = 0.0;      // Beats
    double fall = 0.0;       // Beats (Ausblenden nach dem Loslassen, 0 = läuft weiter)
    float phase = 0.0f;      // 0..1
    float randomAmt = 0.0f;  // 0..1
    int quant = 0;           // 0 = aus, sonst Stufen
    int mode = 0;            // modeNames()
    bool perKey = false;     // (alt) = mode 1
};

// Wertebereich vor Depth/Offset in bipolar (-1..1) umrechnen
inline float applyOutput (const Settings& s, float v)
{
    const float out = s.unipolar ? (v + 1.0f) * 0.5f * s.depth + s.offset : v * s.depth + s.offset;
    return std::clamp (out, -1.0f, 1.0f);
}

class Engine
{
public:
    // Wert bei Zyklus-Position p (0..1) – deterministische Formen
    static float shapeAt (int shape, double p, const Curve& curve, float width = 0.5f)
    {
        p = p - std::floor (p);
        if (shape == Pulse) return p < std::clamp ((double) width, 0.02, 0.98) ? 1.0f : -1.0f;
        if (std::abs (width - 0.5f) > 0.001f)        // Skew: Zeit verbiegen
        {
            const double w = std::clamp ((double) width, 0.02, 0.98);
            p = p < w ? 0.5 * p / w : 0.5 + 0.5 * (p - w) / (1.0 - w);
        }
        switch (shape)
        {
            case Sine:     return (float) std::sin (p * 6.283185307179586);
            case Triangle: return (float) (p < 0.25 ? 4 * p : p < 0.75 ? 2 - 4 * p : 4 * p - 4);
            case SawUp:    return (float) (2 * p - 1);
            case SawDown:  return (float) (1 - 2 * p);
            case Square:   return p < 0.5 ? 1.0f : -1.0f;
            case Custom:   return curve.at (p) * 2.0f - 1.0f;
            case Exponential:  return (float) (2.0 * (std::exp (3.0 * p) - 1.0) / (std::exp (3.0) - 1.0) - 1.0);    // langsam, dann schnell
            case Logarithmic:  return (float) (2.0 * std::log1p (p * (std::exp (3.0) - 1.0)) / 3.0 - 1.0);         // schnell, dann langsam
            case FibonacciCurve:
            {
                static const double f[] = { 1, 1, 2, 3, 5, 8 };
                const int k = std::min (5, (int) (p * 6.0));
                return (float) (2.0 * f[k] / 8.0 - 1.0);
            }
            default:       return 0.0f;
        }
    }
    static bool isRandom (int shape)
    {
        return shape == SampleHold || shape == SampleHoldSmooth || shape == SampleGlide || shape == SteppedRandom || shape == Noise;
    }

    // pos = Zyklen seit Start, sinceTrig = Beats seit Tastendruck (Delay/Rise), sinceRelease = Beats seit dem Loslassen (< 0 = gehalten)
    // Rückgabe: Rohwert -1..1 (vor Polarität/Depth/Offset, siehe applyOutput)
    float process (const Settings& s, double pos, double sinceTrig, double dtSeconds, const Curve& curve, double sinceRelease = -1.0)
    {
        if (! s.on) { smoothed = 0.0f; return 0.0f; }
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
            case Noise:            v = std::uniform_real_distribution<float> (-1.0f, 1.0f) (rng); break;
            case SteppedRandom:
            {
                const int step = std::min (7, (int) (p * 8.0));
                uint32_t h = (uint32_t) (cycle * 8 + step) * 2654435761u ^ 0x9e3779b9u;
                h ^= h >> 15; h *= 2246822519u; h ^= h >> 13;
                v = (float) (h % 2001) / 1000.0f - 1.0f;
                break;
            }
            default:               v = shapeAt (s.shape, p, curve, s.width); break;
        }
        // Zufall beimischen (pro Zyklus fest)
        if (s.randomAmt > 0.001f) v = v * (1.0f - s.randomAmt) + nextRand * s.randomAmt;
        // Quantisierung in Stufen
        if (s.quant >= 2)
        {
            const float q = (float) (s.quant - 1);
            v = std::round ((v + 1.0f) * 0.5f * q) / q * 2.0f - 1.0f;
        }
        // Delay + Rise (Fade-in) + Fall (nach dem Loslassen)
        float g = 1.0f;
        if (s.delay > 0.0 || s.rise > 0.0)
        {
            const double t = sinceTrig - s.delay;
            g = t <= 0.0 ? 0.0f : (s.rise > 0.0 ? (float) std::min (1.0, t / s.rise) : 1.0f);
        }
        if (s.fall > 0.0 && sinceRelease >= 0.0) g *= (float) std::max (0.0, 1.0 - sinceRelease / s.fall);
        v *= g;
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

// Modulations-Kurve pro Verbindung: -1 (schnell) .. 0 (linear) .. +1 (langsam)
inline float bendCurve (float v, float crv)
{
    if (std::abs (crv) < 0.01f) return v;
    const float e = std::pow (4.0f, crv);
    return (v < 0 ? -1.0f : 1.0f) * std::pow (std::abs (v), e);
}

// Rückkopplung verhindern: edges[a][b] = LFO a moduliert einen Regler von LFO b. Würde a->b einen Kreis schließen?
inline bool wouldCycle (const std::array<std::array<bool, numLfos>, numLfos>& edges, int a, int b)
{
    if (a == b) return true;
    std::array<bool, numLfos> seen {};
    std::vector<int> st { b };
    while (! st.empty())
    {
        const int x = st.back(); st.pop_back();
        if (x == a) return true;
        if (seen[(size_t) x]) continue;
        seen[(size_t) x] = true;
        for (int y = 0; y < numLfos; ++y) if (edges[(size_t) x][(size_t) y]) st.push_back (y);
    }
    return false;
}
} // namespace psy::lfo
