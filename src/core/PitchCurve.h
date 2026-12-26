#pragma once
// 26.12.2026: TONHÖHEN-KURVE – eine Linie wie ein LFO, die über dem Pattern liegt und die Tonhöhe vorgibt.
// Ganz unten flach = nur der tiefste Ton. Nach oben gezogen = höhere Töne der Skala. Der Rhythmus bleibt, wie er ist
// (Würfel, Blöcke, Kreis): die Kurve setzt nur die Stufe jeder klingenden, nicht gesperrten Note.
// Reines C++ ohne JUCE, Test: tests/pitchcurve_test.cpp.
#include "Pattern.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <sstream>
#include <string>

namespace psy::pitchcurve
{
constexpr int maxPts = 16;

struct Curve
{
    std::array<float, maxPts> v {};   // 0..1, gleichmäßig über das Pattern verteilt (erster Punkt = Anfang, letzter = Ende)
    int n = 8;
    bool operator== (const Curve& o) const
    {
        if (n != o.n) return false;
        for (int i = 0; i < n; ++i) if (std::abs (v[(size_t) i] - o.v[(size_t) i]) > 1.0e-4f) return false;
        return true;
    }
    bool operator!= (const Curve& o) const { return ! (*this == o); }
};

inline float clamp01 (float x) { return x < 0.0f ? 0.0f : x > 1.0f ? 1.0f : x; }

// weiche Linie durch die Punkte (Kosinus-Übergang: kein Überschwingen, flache Stücke bleiben flach)
inline float valueAt (const Curve& c, double pos01)
{
    const int n = std::clamp (c.n, 2, maxPts);
    const double u = std::clamp (pos01, 0.0, 1.0) * (double) (n - 1);
    const int i = std::min (n - 2, (int) std::floor (u));
    const double t = u - (double) i, s = 0.5 - 0.5 * std::cos (3.14159265358979 * t);
    return clamp01 ((float) ((double) c.v[(size_t) i] + ((double) c.v[(size_t) (i + 1)] - (double) c.v[(size_t) i]) * s));
}

// Kurvenwert -> Stufe. lowest = tiefste Stufe, range = Umfang in Stufen (0 = nur der tiefste Ton).
inline int degreeFor (float value, int lowest, int range) { return lowest + (int) std::lround (clamp01 (value) * (float) std::max (0, range)); }

// Mitte eines Steps (0..1 über das Pattern): so trifft die Kurve die Note dort, wo man sie sieht
inline double stepPos (int step, int length) { return length <= 1 ? 0.0 : ((double) step + 0.5) / (double) length; }

// Tonhöhen aus der Kurve: nur klingende, nicht gesperrte Noten; Rhythmus, Länge, Velocity, Rolls bleiben
inline Pattern apply (Pattern p, const Curve& c, int lowest, int range)
{
    const int len = p.length();
    for (int i = 0; i < len; ++i)
    {
        auto& s = p.steps[(size_t) i];
        if (! s.on || s.locked) continue;
        s.degree = degreeFor (valueAt (c, stepPos (i, len)), lowest, range);
        s.chroma = 0;
        s.trill = 0;
    }
    return p;
}

// Kurve aus einem Pattern lesen (Kurve einschalten = das Pattern bleibt zuerst, wie es ist)
inline Curve fromPattern (const Pattern& p, int lowest, int range, int points = 8)
{
    Curve c; c.n = std::clamp (points, 2, maxPts);
    const int len = p.length();
    for (int k = 0; k < c.n; ++k)
    {
        const double pos = (double) k / (double) (c.n - 1);
        int best = -1; double bestD = 1.0e9;
        for (int i = 0; i < len; ++i)
        {
            if (! p.steps[(size_t) i].on) continue;
            const double d = std::abs (stepPos (i, len) - pos);
            if (d < bestD) { bestD = d; best = i; }
        }
        c.v[(size_t) k] = best < 0 || range <= 0 ? 0.0f : clamp01 ((float) (p.steps[(size_t) best].degree - lowest) / (float) range);
    }
    return c;
}

inline Curve flat (float value = 0.0f, int points = 8) { Curve c; c.n = std::clamp (points, 2, maxPts); for (int i = 0; i < c.n; ++i) c.v[(size_t) i] = clamp01 (value); return c; }

// fertige Formen zum Anklicken: 0 flach unten, 1 Rampe hoch, 2 Rampe runter, 3 Berg, 4 Tal, 5 Welle, 6 Treppe, 7 Zickzack
inline Curve shape (int which, int points = 8)
{
    Curve c; c.n = std::clamp (points, 2, maxPts);
    for (int i = 0; i < c.n; ++i)
    {
        const float t = (float) i / (float) (c.n - 1);
        float y = 0.0f;
        switch (which)
        {
            case 1: y = t; break;
            case 2: y = 1.0f - t; break;
            case 3: y = 1.0f - std::abs (2.0f * t - 1.0f); break;
            case 4: y = std::abs (2.0f * t - 1.0f); break;
            case 5: y = 0.5f - 0.5f * std::cos (6.2831853f * 2.0f * t); break;
            case 6: y = std::floor (t * 3.999f) / 3.0f; break;
            case 7: y = (i % 2 == 0) ? 0.15f : 0.85f; break;
            default: y = 0.0f; break;
        }
        c.v[(size_t) i] = clamp01 (y);
    }
    return c;
}
inline const char* shapeName (int which)
{
    static const char* n[] = { "Flach", "Aufwärts", "Abwärts", "Berg", "Tal", "Welle", "Treppe", "Zickzack" };
    return n[(size_t) std::clamp (which, 0, 7)];
}

inline std::string toString (const Curve& c)
{
    std::ostringstream o;
    o << c.n;
    for (int i = 0; i < c.n; ++i) o << ' ' << (int) std::lround (clamp01 (c.v[(size_t) i]) * 1000.0f);
    return o.str();
}
inline bool fromString (const std::string& s, Curve& out)
{
    std::istringstream in (s);
    int n = 0;
    if (! (in >> n) || n < 2 || n > maxPts) return false;
    Curve c; c.n = n;
    for (int i = 0; i < n; ++i) { int v = 0; if (! (in >> v)) return false; c.v[(size_t) i] = clamp01 ((float) v / 1000.0f); }
    out = c;
    return true;
}
}
