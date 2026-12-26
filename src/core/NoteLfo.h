#pragma once
// 26.12.2026 (2): NOTEN-LFO – das Feld neben dem Kreis. Eine Form wie in einem LFO einzeichnen, daraus entstehen die Töne.
// Unten = tiefster Ton, oben = höchster Ton der gewählten Skala. Der Rhythmus kommt wie bisher von Würfel, Blöcken und Kreis.
// Zwei Arten zu zeichnen, beide schreiben dieselbe Form:
//   STIFT  – frei mit der Maus malen (feine Tabelle, beim Loslassen werden daraus wenige Punkte)
//   PUNKTE – Punkte setzen, ziehen und löschen (frei in beide Richtungen, wie im LFO eines Synths)
// „cycles“ = wie oft die Form im Pattern durchläuft (1×, 2×, 4×, 8×). Löst die Kurve mit festen Punkten (PitchCurve.h) ab;
// eine alte Kurve wird mit fromCurve() exakt übernommen. Reines C++ ohne JUCE, Test: tests/notelfo_test.cpp.
#include "PitchCurve.h"
#include <cstdint>
#include <vector>

namespace psy::notelfo
{
constexpr int maxPts = 48;
constexpr int tableRes = 96;                       // Stift: 97 Stützstellen über eine Runde
using Table = std::array<float, tableRes + 1>;

enum Mode { Line = 0, Smooth = 1, Steps = 2 };

struct Pt { float x = 0.0f, y = 0.0f; };

struct Shape
{
    std::array<Pt, maxPts> p {};   // nach x sortiert; erster Punkt x = 0, letzter x = 1
    int n = 2;
    int mode = Line;               // Übergang zwischen den Punkten
    int cycles = 1;                // Runden pro Pattern
    Shape() { p[0] = { 0.0f, 0.0f }; p[1] = { 1.0f, 0.0f }; }
    bool operator== (const Shape& o) const
    {
        if (n != o.n || mode != o.mode || cycles != o.cycles) return false;
        for (int i = 0; i < n; ++i)
            if (std::abs (p[(size_t) i].x - o.p[(size_t) i].x) > 1.0e-3f || std::abs (p[(size_t) i].y - o.p[(size_t) i].y) > 1.0e-3f) return false;
        return true;
    }
    bool operator!= (const Shape& o) const { return ! (*this == o); }
};

inline float clamp01 (float v) { return v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v; }
inline int clampCycles (int c) { return c >= 8 ? 8 : c >= 4 ? 4 : c >= 2 ? 2 : 1; }

// bringt jede Form in Ordnung: Werte 0..1, x aufsteigend, Enden bei 0 und 1
inline void normalise (Shape& s)
{
    s.n = std::clamp (s.n, 2, maxPts);
    s.mode = std::clamp (s.mode, 0, 2);
    s.cycles = clampCycles (s.cycles);
    for (int i = 0; i < s.n; ++i) { s.p[(size_t) i].x = clamp01 (s.p[(size_t) i].x); s.p[(size_t) i].y = clamp01 (s.p[(size_t) i].y); }
    std::stable_sort (s.p.begin(), s.p.begin() + s.n, [] (const Pt& a, const Pt& b) { return a.x < b.x; });
    s.p[0].x = 0.0f;
    s.p[(size_t) (s.n - 1)].x = 1.0f;
}

// Wert innerhalb einer Runde (u = 0..1)
inline float valueInCycle (const Shape& s, double u)
{
    const int n = std::clamp (s.n, 2, maxPts);
    const float f = clamp01 ((float) u);
    int i = 0;
    while (i < n - 2 && f >= s.p[(size_t) (i + 1)].x) ++i;   // bei einem senkrechten Sprung gilt die rechte Seite
    const Pt a = s.p[(size_t) i], b = s.p[(size_t) (i + 1)];
    if (f >= b.x) return clamp01 (b.y);
    if (s.mode == Steps) return clamp01 (a.y);
    const float dx = b.x - a.x;
    if (dx < 1.0e-6f) return clamp01 (b.y);
    double t = ((double) f - (double) a.x) / (double) dx;
    if (s.mode == Smooth) t = 0.5 - 0.5 * std::cos (3.14159265358979 * t);
    return clamp01 ((float) ((double) a.y + ((double) b.y - (double) a.y) * t));
}

// Wert an einer Stelle des Patterns (pos01 = 0..1 über das ganze Pattern)
inline float valueAt (const Shape& s, double pos01)
{
    const double pos = std::clamp (pos01, 0.0, 1.0);
    const int c = clampCycles (s.cycles);
    if (c <= 1) return valueInCycle (s, pos);
    if (pos >= 1.0) return valueInCycle (s, 1.0);
    const double u = pos * (double) c;
    return valueInCycle (s, u - std::floor (u));
}

// Töne aus der Form: nur klingende, nicht gesperrte Noten; Rhythmus, Länge, Velocity und Rolls bleiben
inline Pattern apply (Pattern p, const Shape& s, int lowest, int range)
{
    const int len = p.length();
    for (int i = 0; i < len; ++i)
    {
        auto& st = p.steps[(size_t) i];
        if (! st.on || st.locked) continue;
        st.degree = pitchcurve::degreeFor (valueAt (s, pitchcurve::stepPos (i, len)), lowest, range);
        st.chroma = 0;
        st.trill = 0;
    }
    return p;
}

// alte Kurve (gleichmäßige Punkte, weicher Übergang) exakt übernehmen
inline Shape fromCurve (const pitchcurve::Curve& c)
{
    Shape s; s.mode = Smooth; s.cycles = 1;
    s.n = std::clamp (c.n, 2, pitchcurve::maxPts);
    for (int i = 0; i < s.n; ++i) s.p[(size_t) i] = { (float) i / (float) (s.n - 1), clamp01 (c.v[(size_t) i]) };
    return s;
}

inline bool isFlatLow (const Shape& s)
{
    for (int i = 0; i < s.n; ++i) if (s.p[(size_t) i].y > 1.0e-3f) return false;
    return true;
}

// ---------------------------------------------------------------- PUNKTE
// Punkt einfügen (zwischen den Enden). Gibt den Platz zurück, -1 = voll.
inline int insertPoint (Shape& s, float x, float y)
{
    if (s.n >= maxPts) return -1;
    x = std::clamp (x, 0.0f, 1.0f); y = clamp01 (y);
    int at = 1;
    while (at < s.n - 1 && s.p[(size_t) at].x <= x) ++at;
    for (int i = s.n; i > at; --i) s.p[(size_t) i] = s.p[(size_t) (i - 1)];
    s.p[(size_t) at] = { x, y };
    ++s.n;
    return at;
}
// Punkt löschen; die beiden Enden bleiben immer
inline bool removePoint (Shape& s, int index)
{
    if (index <= 0 || index >= s.n - 1 || s.n <= 2) return false;
    for (int i = index; i < s.n - 1; ++i) s.p[(size_t) i] = s.p[(size_t) (i + 1)];
    --s.n;
    return true;
}
// Punkt ziehen: Höhe frei, seitlich nur bis zu den Nachbarn; die Enden bleiben am Rand
inline void movePoint (Shape& s, int index, float x, float y)
{
    if (index < 0 || index >= s.n) return;
    auto& q = s.p[(size_t) index];
    q.y = clamp01 (y);
    if (index == 0) { q.x = 0.0f; return; }
    if (index == s.n - 1) { q.x = 1.0f; return; }
    q.x = std::clamp (x, s.p[(size_t) (index - 1)].x, s.p[(size_t) (index + 1)].x);
}

// ---------------------------------------------------------------- STIFT
inline Table toTable (const Shape& s)
{
    Table t {};
    for (int i = 0; i <= tableRes; ++i) t[(size_t) i] = valueInCycle (s, (double) i / (double) tableRes);
    return t;
}
// Strich von (x0, y0) nach (x1, y1): alle Stützstellen dazwischen werden mitgenommen (schnelles Ziehen lässt keine Lücken)
inline void paint (Table& t, float x0, float y0, float x1, float y1)
{
    int a = (int) std::lround (clamp01 (x0) * (float) tableRes), b = (int) std::lround (clamp01 (x1) * (float) tableRes);
    float ya = clamp01 (y0), yb = clamp01 (y1);
    if (a > b) { std::swap (a, b); std::swap (ya, yb); }
    for (int i = a; i <= b; ++i)
        t[(size_t) i] = a == b ? yb : ya + (yb - ya) * (float) (i - a) / (float) (b - a);
}
// Tabelle -> wenige Punkte (Linien-Vereinfachung: so viele Punkte, wie die Form braucht, höchstens maxOut)
inline Shape fromTable (const Table& t, float tolerance = 0.02f, int maxOut = 32)
{
    maxOut = std::clamp (maxOut, 2, maxPts);
    std::vector<char> keep;
    float tol = std::max (0.002f, tolerance);
    for (int attempt = 0; attempt < 24; ++attempt)
    {
        keep.assign ((size_t) tableRes + 1, 0);
        keep[0] = keep[(size_t) tableRes] = 1;
        std::vector<std::pair<int, int>> stack { { 0, tableRes } };
        while (! stack.empty())
        {
            const auto [a, b] = stack.back(); stack.pop_back();
            if (b - a < 2) continue;
            int worst = -1; float worstD = tol;
            for (int i = a + 1; i < b; ++i)
            {
                const float lineY = t[(size_t) a] + (t[(size_t) b] - t[(size_t) a]) * (float) (i - a) / (float) (b - a);
                const float d = std::abs (t[(size_t) i] - lineY);
                if (d > worstD) { worstD = d; worst = i; }
            }
            if (worst < 0) continue;
            keep[(size_t) worst] = 1;
            stack.push_back ({ a, worst }); stack.push_back ({ worst, b });
        }
        int count = 0; for (char k : keep) count += k;
        if (count <= maxOut) break;
        tol *= 1.5f;
    }
    Shape s; s.n = 0; s.mode = Line;
    for (int i = 0; i <= tableRes && s.n < maxPts; ++i)
        if (keep[(size_t) i]) s.p[(size_t) s.n++] = { (float) i / (float) tableRes, clamp01 (t[(size_t) i]) };
    normalise (s);
    return s;
}

// ---------------------------------------------------------------- fertige LFO-Formen
constexpr int numShapes = 8;
inline const char* shapeName (int which)
{
    static const char* n[] = { "Sinus", "Dreieck", "Säge auf", "Säge ab", "Rechteck", "Treppe", "Zufall", "Flach" };
    return n[(size_t) std::clamp (which, 0, numShapes - 1)];
}
inline Shape shape (int which, uint32_t seed = 1)
{
    Shape s; s.n = 0;
    auto add = [&s] (float x, float y) { if (s.n < maxPts) s.p[(size_t) s.n++] = { x, y }; };
    switch (which)
    {
        case 0: s.mode = Smooth; add (0.0f, 0.0f); add (0.5f, 1.0f); add (1.0f, 0.0f); break;   // beginnt unten (Grundton)
        case 1: s.mode = Line; add (0.0f, 0.0f); add (0.5f, 1.0f); add (1.0f, 0.0f); break;
        case 2: s.mode = Line; add (0.0f, 0.0f); add (1.0f, 1.0f); break;
        case 3: s.mode = Line; add (0.0f, 1.0f); add (1.0f, 0.0f); break;
        case 4: s.mode = Steps; add (0.0f, 0.0f); add (0.5f, 1.0f); add (1.0f, 1.0f); break;
        case 5: s.mode = Steps; add (0.0f, 0.0f); add (0.25f, 1.0f / 3.0f); add (0.5f, 2.0f / 3.0f); add (0.75f, 1.0f); add (1.0f, 1.0f); break;
        case 6:
        {
            s.mode = Steps;
            uint32_t h = seed * 2654435761u + 0x9e3779b9u;
            float last = -1.0f;
            for (int i = 0; i < 8; ++i)
            {
                float v = 0.0f;
                for (int tries = 0; tries < 4; ++tries)
                {
                    h ^= h << 13; h ^= h >> 17; h ^= h << 5;
                    v = (float) (h % 1000u) / 999.0f;
                    if (std::abs (v - last) > 0.12f) break;   // zwei gleiche Stufen hintereinander vermeiden
                }
                add ((float) i / 8.0f, v); last = v;
            }
            add (1.0f, last);
            break;
        }
        default: s.mode = Line; add (0.0f, 0.0f); add (1.0f, 0.0f); break;
    }
    normalise (s);
    return s;
}

// Form an ein Pattern anlegen (neun Punkte, weich) – beim Einschalten springt nichts
inline Shape fromPattern (const Pattern& p, int lowest, int range)
{
    return fromCurve (pitchcurve::fromPattern (p, lowest, range, 9));
}

// ---------------------------------------------------------------- Speichern
inline std::string toString (const Shape& s)
{
    std::ostringstream o;
    o << "L1 " << s.mode << ' ' << s.cycles << ' ' << s.n;
    for (int i = 0; i < s.n; ++i)
        o << ' ' << (int) std::lround (clamp01 (s.p[(size_t) i].x) * 1000.0f) << ' ' << (int) std::lround (clamp01 (s.p[(size_t) i].y) * 1000.0f);
    return o.str();
}
inline bool fromString (const std::string& text, Shape& out)
{
    std::istringstream in (text);
    std::string tag; int mode = 0, cycles = 1, n = 0;
    if (! (in >> tag >> mode >> cycles >> n) || tag != "L1" || n < 2 || n > maxPts || mode < 0 || mode > 2) return false;
    Shape s; s.n = n; s.mode = mode; s.cycles = clampCycles (cycles);
    for (int i = 0; i < n; ++i)
    {
        int x = 0, y = 0;
        if (! (in >> x >> y)) return false;
        s.p[(size_t) i] = { (float) x / 1000.0f, (float) y / 1000.0f };
    }
    normalise (s);
    out = s;
    return true;
}
}
