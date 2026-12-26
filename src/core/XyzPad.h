#pragma once
// 24.12.2026: XYZ-PAD – drei Achsen, die als MIDI-CC an den Synth gehen (z. B. Serum: Wavetable-Position, Filter, FX).
// Reines C++ ohne JUCE, Test: tests/xyzpad_test.cpp.
//
// Grundsatz: Die Position ist eine reine Funktion der Song-Position (Beat). Gleiche Stelle im Song = gleiche Position,
// auch im Cubase-Loop und beim Export. Jede Bewegung ist nach genau einer Runde (Settings::beats) wieder am Anfang.
//
// Bewegungen:  HAND      – der Punkt bleibt, wo du ihn hinlegst (Maus, Mausrad, Automation)
//              KREIS     – Kreis / Ellipse um den Mittelpunkt (Z läuft als Spirale mit)
//              LISSAJOUS – Schleifen aus zwei Schwingungen (1:2, 2:3, 3:4 …)
//              PLANET    – Planet mit Mond: Rosetten wie beim Spirographen
//              STERNE    – die Bahn läuft durch die Sterne, die du eingesammelt hast (Reihenfolge = Route)
// 26.12.2026:  TORUS     – der Punkt wickelt sich um einen Ring (vorn groß, hinten klein: Z ist die Tiefe)
//              BLUME     – Blume des Lebens: Kreise, die alle durch die Mitte gehen; in der Mitte atmet Z auf
//              STERN     – Dreieck, Quadrat, Pentagramm, Sieben-, Acht- und Zwölfstern: gerade Kanten, Z pulst an den Ecken
//              SPIRALE   – aus der Mitte hinaus und wieder hinein
//              AUFNAHME  – deine eigene Mausbewegung als Loop im Takt
// 26.12.2026 (3): ARCADE – PONG, ASTEROIDS, SNAKE: drei Spiele, die von selbst im Songtempo laufen (core/XyzArcade.h)
// Dazu für alle Bewegungen: die Form im Raum kippen und drehen (tilt, turn) und zwischen zwei Formen überblenden (morph).
#include "XyzArcade.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace psy::xyz
{
constexpr double twoPi = 6.283185307179586476925;
constexpr int maxRoute = 12;     // so viele Sterne kann eine Bahn haben
constexpr int maxStars = 14;     // so viele Sterne liegen höchstens im Feld
constexpr int segSamples = 16;   // Stützpunkte pro Bahn-Abschnitt (für gleichmäßiges Tempo)

enum Mode { Hand = 0, Kreis, Lissajous, Planet, Sterne, Torus, Blume, Stern, Spirale, Aufnahme, Pong, Asteroids, Snake, Maze, numModes };   // neue Bewegungen nur hinten anhängen
constexpr int maxRec = 256;      // Stützpunkte einer Aufnahme (gleichmäßig über die Runde verteilt)

struct Pt { float x = 0.5f, y = 0.5f; };
struct P3 { float x = 0.5f, y = 0.5f, z = 0.5f; };

struct Route
{
    std::array<Pt, maxRoute> p {};
    int n = 0;
    bool operator== (const Route& o) const
    {
        if (n != o.n) return false;
        for (int i = 0; i < n; ++i)
            if (std::abs (p[(size_t) i].x - o.p[(size_t) i].x) > 1.0e-6f || std::abs (p[(size_t) i].y - o.p[(size_t) i].y) > 1.0e-6f) return false;
        return true;
    }
    bool operator!= (const Route& o) const { return ! (*this == o); }
};

struct Settings
{
    int mode = Hand;
    float x = 0.5f, y = 0.5f, z = 0.5f;   // Mittelpunkt (HAND: die Position selbst)
    float size = 0.8f;                    // 0..1: wie groß die Bewegung ist (1 = das ganze Pad)
    float shape = 0.25f;                  // 0..1: Form (je Bewegung etwas anderes, siehe shapeName)
    float zMove = 0.5f;                   // 0..1: wie stark Z mitläuft
    double beats = 8.0;                   // Länge einer Runde in Vierteln
    // 26.12.: Form im Raum und Überblenden (Standard = alles wie vorher)
    float tilt = 0.0f;                    // -1..1: um die waagrechte Achse kippen (±90°) – Y und Z tauschen
    float turn = 0.0f;                    // -1..1: um die senkrechte Achse drehen (±90°) – X und Z tauschen
    int mode2 = Kreis;                    // zweite Form
    float morph = 0.0f;                   // 0..1: wie weit zur zweiten Form
    int morphRounds = 0;                  // 0 = fester Wert; sonst pendelt es in so vielen Runden hin und zurück
};

// ---- Aufnahme: bis zu 256 Punkte, gleichmäßig über eine Runde ----
struct Recording
{
    std::array<P3, maxRec> p {};
    int n = 0;
    P3 centre;
    void finish()   // Mittelpunkt berechnen
    {
        n = std::clamp (n, 0, maxRec);
        centre = {};
        if (n <= 0) return;
        double sx = 0.0, sy = 0.0, sz = 0.0;
        for (int i = 0; i < n; ++i) { sx += p[(size_t) i].x; sy += p[(size_t) i].y; sz += p[(size_t) i].z; }
        centre = { (float) (sx / n), (float) (sy / n), (float) (sz / n) };
    }
    P3 atPhase (double ph) const
    {
        if (n <= 0) return centre;
        if (n == 1) return p[0];
        const double u = (ph - std::floor (ph)) * (double) n;
        const int i = (int) std::floor (u) % n, j = (i + 1) % n;
        const float f = (float) (u - std::floor (u));
        return { p[(size_t) i].x + (p[(size_t) j].x - p[(size_t) i].x) * f, p[(size_t) i].y + (p[(size_t) j].y - p[(size_t) i].y) * f,
                 p[(size_t) i].z + (p[(size_t) j].z - p[(size_t) i].z) * f };
    }
    bool operator== (const Recording& o) const
    {
        if (n != o.n) return false;
        for (int i = 0; i < n; ++i)
            if (std::abs (p[(size_t) i].x - o.p[(size_t) i].x) > 2.0e-3f || std::abs (p[(size_t) i].y - o.p[(size_t) i].y) > 2.0e-3f
                || std::abs (p[(size_t) i].z - o.p[(size_t) i].z) > 2.0e-3f) return false;   // gespeichert wird in Tausendsteln
        return true;
    }
    bool operator!= (const Recording& o) const { return ! (*this == o); }
};

inline float clamp01 (float v) { return v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v; }
inline double frac (double v) { return v - std::floor (v); }

// ---- Form-Tabellen ----
struct Ratio { int a, b; };
inline Ratio lissajousRatio (float shape)
{
    static const Ratio t[] = { { 1, 2 }, { 2, 3 }, { 3, 4 }, { 3, 2 }, { 1, 3 }, { 3, 5 }, { 4, 5 }, { 5, 6 } };
    return t[(size_t) std::clamp ((int) std::lround (shape * 7.0f), 0, 7)];
}
inline int planetMoon (float shape)   // Umläufe des Mondes pro Runde; negativ = gegenläufig (Schleifen nach innen)
{
    static const int t[] = { -2, -3, -4, -5, 3, 4, 5, 7 };
    return t[(size_t) std::clamp ((int) std::lround (shape * 7.0f), 0, 7)];
}

// 26.12.: Tabellen der neuen Formen
inline Ratio torusKnot (float shape)        // a = Umläufe um den Ring, b = Wicklungen um das Rohr
{
    static const Ratio t[] = { { 1, 2 }, { 1, 3 }, { 1, 5 }, { 1, 8 }, { 2, 3 }, { 2, 5 }, { 3, 4 }, { 3, 5 } };
    return t[(size_t) std::clamp ((int) std::lround (shape * 7.0f), 0, 7)];
}
inline int flowerPetals (float shape)       // Zahl der Kreise um die Mitte (6 = Blume des Lebens mit sieben Kreisen)
{
    static const int t[] = { 6, 3, 4, 5, 7, 8, 10, 12 };
    return t[(size_t) std::clamp ((int) std::lround (shape * 7.0f), 0, 7)];
}
inline Ratio starPolygon (float shape)      // a Ecken, jede b-te wird verbunden
{
    static const Ratio t[] = { { 5, 2 }, { 3, 1 }, { 4, 1 }, { 6, 1 }, { 7, 2 }, { 7, 3 }, { 8, 3 }, { 12, 5 } };
    return t[(size_t) std::clamp ((int) std::lround (shape * 7.0f), 0, 7)];
}
inline int spiralTurns (float shape) { return 2 + std::clamp ((int) std::lround (shape * 7.0f), 0, 7); }   // 2..9 Windungen

// ---- Bahn durch die Sterne: geschlossene Catmull-Rom-Kurve, gleichmäßiges Tempo über die Bogenlänge ----
struct RouteCurve
{
    Route route;
    std::array<float, maxRoute * segSamples + 1> len {};   // aufsummierte Länge bis zum Stützpunkt
    float total = 0.0f;
    Pt centre;

    static Pt spline (const Pt& p0, const Pt& p1, const Pt& p2, const Pt& p3, float t)
    {
        const float t2 = t * t, t3 = t2 * t;
        auto f = [=] (float a, float b, float c, float d)
        {
            return 0.5f * ((2.0f * b) + (-a + c) * t + (2.0f * a - 5.0f * b + 4.0f * c - d) * t2 + (-a + 3.0f * b - 3.0f * c + d) * t3);
        };
        return { f (p0.x, p1.x, p2.x, p3.x), f (p0.y, p1.y, p2.y, p3.y) };
    }
    Pt at (float u) const   // u = 0..n (Abschnitt + Anteil)
    {
        const int n = route.n;
        if (n <= 0) return centre;
        if (n == 1) return route.p[0];
        int seg = (int) std::floor (u);
        const float t = u - (float) seg;
        seg = ((seg % n) + n) % n;
        auto P = [&] (int i) { return route.p[(size_t) (((i % n) + n) % n)]; };
        if (n == 2)   // zwei Sterne: gerade hin und zurück
        {
            const Pt a = P (seg), b = P (seg + 1);
            const float s = 0.5f - 0.5f * (float) std::cos (3.14159265358979 * t);   // weich abbremsen an den Sternen
            return { a.x + (b.x - a.x) * s, a.y + (b.y - a.y) * s };
        }
        return spline (P (seg - 1), P (seg), P (seg + 1), P (seg + 2), t);
    }
    void build (const Route& r)
    {
        route = r;
        route.n = std::clamp (route.n, 0, maxRoute);
        const int n = route.n;
        centre = {};
        if (n > 0)
        {
            float sx = 0.0f, sy = 0.0f;
            for (int i = 0; i < n; ++i) { sx += route.p[(size_t) i].x; sy += route.p[(size_t) i].y; }
            centre = { sx / (float) n, sy / (float) n };
        }
        total = 0.0f;
        len[0] = 0.0f;
        const int steps = n * segSamples;
        Pt prev = at (0.0f);
        for (int i = 1; i <= steps; ++i)
        {
            const Pt q = at ((float) i / (float) segSamples);
            total += std::sqrt ((q.x - prev.x) * (q.x - prev.x) + (q.y - prev.y) * (q.y - prev.y));
            len[(size_t) i] = total;
            prev = q;
        }
    }
    // ph = 0..1 über die ganze Runde, gleichmäßige Geschwindigkeit
    Pt atPhase (double ph) const
    {
        const int n = route.n;
        if (n <= 1 || total <= 1.0e-6f) return at (0.0f);
        const int steps = n * segSamples;
        const float want = (float) frac (ph) * total;
        int lo = 0, hi = steps;
        while (hi - lo > 1) { const int mid = (lo + hi) / 2; if (len[(size_t) mid] <= want) lo = mid; else hi = mid; }
        const float span = len[(size_t) hi] - len[(size_t) lo];
        const float f = span > 1.0e-9f ? (want - len[(size_t) lo]) / span : 0.0f;
        return at (((float) lo + f) / (float) segSamples);
    }
};

// ---- Position zu einem Zeitpunkt ----
// Eine Form liefert einen Punkt im Einheitswürfel (-1..1 je Achse) und ihren Mittelpunkt. Kippen/Drehen wirken auf den
// Einheitspunkt, erst danach kommen Größe und Z-Tiefe. Ohne Kippen, Drehen und Überblenden rechnen die fünf alten
// Bewegungen exakt wie am 24.12.
struct UnitPoint { float ux = 0.0f, uy = 0.0f, uz = 0.0f; float cx = 0.5f, cy = 0.5f, cz = 0.5f; bool fixed = false; };

inline UnitPoint unitPoint (const Settings& s, int mode, float shape, const RouteCurve& rc, const Recording* rec, double ph)
{
    constexpr double pi = 3.14159265358979323846;
    const double th = twoPi * ph;
    UnitPoint u;
    u.cx = clamp01 (s.x); u.cy = clamp01 (s.y); u.cz = clamp01 (s.z);
    switch (mode)
    {
        case Kreis:
        {
            // shape 0 = Kreis, aufgedreht = immer schmalere, gedrehte Ellipse
            const double squash = 1.0 - 0.88 * clamp01 (shape);
            const double tilt = 3.14159265358979 * clamp01 (shape);
            const double ex = std::cos (th), ey = std::sin (th) * squash;
            u.ux = (float) (ex * std::cos (tilt) - ey * std::sin (tilt));
            u.uy = (float) (ex * std::sin (tilt) + ey * std::cos (tilt));
            u.uz = (float) std::sin (th);
            break;
        }
        case Lissajous:
        {
            const auto q = lissajousRatio (shape);
            u.ux = (float) std::sin (q.a * th + 1.5707963267949);
            u.uy = (float) std::sin (q.b * th);
            u.uz = (float) std::sin ((q.a + q.b) * th);
            break;
        }
        case Planet:
        {
            const int k = planetMoon (shape);
            const double m = 0.36;   // Abstand des Mondes
            u.ux = (float) ((1.0 - m) * std::cos (th) + m * std::cos (k * th));
            u.uy = (float) ((1.0 - m) * std::sin (th) + m * std::sin (k * th));
            u.uz = (float) std::cos (k * th);
            break;
        }
        case Sterne:
        {
            if (rc.route.n < 2) { u.fixed = true; break; }
            const Pt p = rc.atPhase (ph);
            const double waves = (double) std::max (1, rc.route.n / 2);
            u.cx = rc.centre.x; u.cy = rc.centre.y;
            u.ux = (p.x - rc.centre.x) * 2.0f; u.uy = (p.y - rc.centre.y) * 2.0f;
            u.uz = (float) std::sin (waves * th);
            break;
        }
        case Torus:
        {
            // Torus-Knoten: a-mal um den Ring, b-mal um das Rohr. uz = vorn/hinten am Rohr.
            const auto q = torusKnot (shape);
            const double R = 0.62, r = 0.38;
            const double w = R + r * std::cos (q.b * th);
            u.ux = (float) (w * std::cos (q.a * th));
            u.uy = (float) (w * std::sin (q.a * th));
            u.uz = (float) std::sin (q.b * th);
            break;
        }
        case Blume:
        {
            // n Kreise mit Radius ½, deren Mittelpunkte auf einem Kreis mit Radius ½ liegen: alle gehen durch die Mitte.
            // Der Punkt fährt ein Blatt nach dem anderen ab und kommt nach jedem durch die Mitte. Z: Mitte oben, außen unten.
            const int n = flowerPetals (shape);
            const double v = ph * (double) n;
            const int k = (int) std::floor (v) % n;
            const double t = v - std::floor (v);
            const double a = twoPi * (double) k / (double) n;
            const double cx = 0.5 * std::cos (a), cy = 0.5 * std::sin (a);
            const double px = cx + 0.5 * std::cos (a + pi + twoPi * t), py = cy + 0.5 * std::sin (a + pi + twoPi * t);
            u.ux = (float) px; u.uy = (float) py;
            u.uz = (float) (1.0 - 2.0 * std::min (1.0, std::sqrt (px * px + py * py)));
            break;
        }
        case Stern:
        {
            // Stern-Vieleck {a/b}: gerade Kanten zwischen den Ecken, gleichmäßiges Tempo; Z ist an den Ecken oben
            const auto q = starPolygon (shape);
            const double v = ph * (double) q.a;
            const int k = (int) std::floor (v) % q.a;
            const double t = v - std::floor (v);
            const double a0 = twoPi * (double) (k * q.b) / (double) q.a + pi * 0.5, a1 = twoPi * (double) ((k + 1) * q.b) / (double) q.a + pi * 0.5;
            u.ux = (float) (std::cos (a0) + (std::cos (a1) - std::cos (a0)) * t);
            u.uy = (float) (std::sin (a0) + (std::sin (a1) - std::sin (a0)) * t);
            u.uz = (float) std::cos (twoPi * t);
            break;
        }
        case Spirale:
        {
            // erste Hälfte: aus der Mitte hinaus, zweite Hälfte: auf derselben Drehrichtung wieder hinein. Z: Mitte oben.
            const int turns = spiralTurns (shape);
            const double r = 0.5 - 0.5 * std::cos (th);   // 0 -> 1 -> 0, weich an beiden Enden
            const double a = pi * (double) turns * (1.0 - std::cos (pi * ph));   // 0 .. 2π·Windungen, Start und Ende weich
            u.ux = (float) (r * std::cos (a)); u.uy = (float) (r * std::sin (a));
            u.uz = (float) (1.0 - 2.0 * r);
            break;
        }
        case Aufnahme:
        {
            if (rec == nullptr || rec->n < 2) { u.fixed = true; break; }
            const P3 p = rec->atPhase (ph);
            // Regler in Grundstellung (Größe 80 %, Z-Tiefe 50 %) = genau wie aufgenommen; Mittelpunkt verschiebt die Aufnahme
            u.cx = rec->centre.x + (s.x - 0.5f); u.cy = rec->centre.y + (s.y - 0.5f); u.cz = rec->centre.z + (s.z - 0.5f);
            u.ux = (p.x - rec->centre.x) * 2.5f; u.uy = (p.y - rec->centre.y) * 2.5f; u.uz = (p.z - rec->centre.z) * 5.0f;
            break;
        }
        case Pong:      { const auto g = arcade::pong (shape, ph);      u.ux = g.x; u.uy = g.y; u.uz = g.z; break; }
        case Asteroids: { const auto g = arcade::asteroids (shape, ph); u.ux = g.x; u.uy = g.y; u.uz = g.z; break; }
        case Snake:     { const auto g = arcade::snake (shape, ph);     u.ux = g.x; u.uy = g.y; u.uz = g.z; break; }
        case Maze:      { const auto g = arcade::maze (shape, ph);      u.ux = g.x; u.uy = g.y; u.uz = g.z; break; }
        default:
            u.fixed = true;
            break;
    }
    return u;
}

// ARCADE: Mittelpunkt so weit nach innen rücken, dass der ganze Weg (± r) in 0..1 passt – die Spiele werden nie abgeschnitten
inline float fitCentre (float c, float r) { return std::clamp (clamp01 (c), std::min (r, 0.5f), std::max (1.0f - r, 0.5f)); }
inline P3 positionOf (const Settings& s, int mode, float shape, const RouteCurve& rc, const Recording* rec, double ph)
{
    auto u = unitPoint (s, mode, shape, rc, rec, ph);
    if (u.fixed) return { clamp01 (s.x), clamp01 (s.y), clamp01 (s.z) };
    if (s.tilt != 0.0f || s.turn != 0.0f)
    {
        // kippen (um die X-Achse): Y und Z mischen sich; drehen (um die Y-Achse): X und Z mischen sich
        const float a = 1.5707963f * std::clamp (s.tilt, -1.0f, 1.0f), b = 1.5707963f * std::clamp (s.turn, -1.0f, 1.0f);
        const float ca = std::cos (a), sa = std::sin (a), cb = std::cos (b), sb = std::sin (b);
        const float y1 = u.uy * ca - u.uz * sa, z1 = u.uy * sa + u.uz * ca;
        const float x2 = u.ux * cb + z1 * sb, z2 = -u.ux * sb + z1 * cb;
        u.ux = x2; u.uy = y1; u.uz = z2;
    }
    const float r = 0.5f * clamp01 (s.size);
    const float zr = 0.5f * clamp01 (s.size) * clamp01 (s.zMove);
    if (mode >= Pong) { u.cx = fitCentre (u.cx, r); u.cy = fitCentre (u.cy, r); u.cz = fitCentre (u.cz, zr); }
    return { clamp01 (u.cx + r * u.ux), clamp01 (u.cy + r * u.uy), clamp01 (u.cz + zr * u.uz) };
}

// wie weit gerade zur zweiten Form (0..1) – fester Wert oder im Takt hin und zurück
inline float morphAt (const Settings& s, double beat)
{
    const float m = clamp01 (s.morph);
    if (m <= 0.0f || s.morphRounds <= 0) return m;
    const double period = std::max (0.25, s.beats) * (double) s.morphRounds;
    return m * (float) (0.5 - 0.5 * std::cos (twoPi * frac (beat / period)));
}

inline P3 position (const Settings& s, const RouteCurve& rc, double beat, const Recording* rec = nullptr)
{
    const double ph = frac (beat / std::max (0.25, s.beats));
    const P3 a = positionOf (s, s.mode, s.shape, rc, rec, ph);
    const float m = morphAt (s, beat);
    if (m <= 0.0f || s.mode == Hand || s.mode2 == s.mode) return a;
    const P3 b = positionOf (s, s.mode2, s.shape, rc, rec, ph);
    return { a.x + (b.x - a.x) * m, a.y + (b.y - a.y) * m, a.z + (b.z - a.z) * m };
}

// 26.12.: ein Ziel einer Achse – Stärke -1..1 (negativ = umgekehrt), immer um die Mitte herum
inline float targetValue (float v01, float amount) { return clamp01 (0.5f + (clamp01 (v01) - 0.5f) * std::clamp (amount, -1.0f, 1.0f)); }

inline int toCc (float v01) { return std::clamp ((int) std::lround (clamp01 (v01) * 127.0f), 0, 127); }

inline double beatsForRate (int index)   // Auswahl „Tempo“: ¼ Takt … 16 Takte (4/4)
{
    static const double t[] = { 1.0, 2.0, 4.0, 8.0, 16.0, 32.0, 64.0 };
    return t[(size_t) std::clamp (index, 0, 6)];
}

inline const char* modeName (int m)
{
    static const char* n[] = { "HAND", "KREIS", "LISSAJOUS", "PLANET", "STERNE", "TORUS", "BLUME", "STERN", "SPIRALE", "AUFNAHME", "PONG", "ASTEROIDS", "SNAKE", "MAZE" };
    return n[(size_t) std::clamp (m, 0, (int) numModes - 1)];
}

// ---- Zufall ohne Bibliothek (gleich auf Windows, Mac, Linux) ----
inline uint32_t hash32 (uint32_t v)
{
    v ^= v >> 16; v *= 0x7feb352du; v ^= v >> 15; v *= 0x846ca68bu; v ^= v >> 16;
    return v;
}
inline float rnd01 (uint32_t seed, uint32_t i) { return (float) (hash32 (seed * 0x9e3779b9u + i * 0x85ebca6bu + 0x1234567u) >> 8) / 16777216.0f; }

// ---- Sternenspiel: Kugel schießen, Sterne einsammeln, die Reihenfolge wird die Bahn ----
struct Game
{
    std::array<Pt, maxStars> stars {};
    std::array<bool, maxStars> got {};
    int numStars = 0;
    Pt ball, vel { 0.0f, 0.0f };
    bool flying = false;
    float flightTime = 0.0f;

    static constexpr float collectRadius = 0.05f;
    static constexpr float magnetRadius = 0.13f, magnetPull = 7.0f;   // Anziehung nur nah am Stern
    static constexpr float dragPerSecond = 1.15f, bounce = 0.7f;      // die Kugel wird langsamer und kommt nach wenigen Sekunden zur Ruhe

    void newField (uint32_t seed, int count = 9)
    {
        numStars = std::clamp (count, 3, maxStars);
        got.fill (false);
        flying = false;
        uint32_t tries = 0;
        for (int i = 0; i < numStars; ++i)
        {
            Pt c;
            for (int attempt = 0; attempt < 60; ++attempt, ++tries)
            {
                c = { 0.10f + 0.80f * rnd01 (seed, tries * 2u), 0.10f + 0.80f * rnd01 (seed, tries * 2u + 1u) };
                bool ok = true;
                for (int j = 0; j < i; ++j)
                {
                    const float dx = c.x - stars[(size_t) j].x, dy = c.y - stars[(size_t) j].y;
                    if (dx * dx + dy * dy < 0.20f * 0.20f) { ok = false; break; }
                }
                if (ok) { ++tries; break; }
            }
            stars[(size_t) i] = c;
        }
    }
    int remaining() const { int n = 0; for (int i = 0; i < numStars; ++i) if (! got[(size_t) i]) ++n; return n; }

    void shoot (Pt from, Pt velocity)
    {
        ball = from;
        const float sp = std::sqrt (velocity.x * velocity.x + velocity.y * velocity.y);
        const float maxSp = 2.4f;
        if (sp > maxSp) { velocity.x *= maxSp / sp; velocity.y *= maxSp / sp; }
        vel = velocity;
        flying = sp > 0.02f;
        flightTime = 0.0f;
    }

    // Ein Zeitschritt. Rückgabe: Index eines gerade eingesammelten Sterns oder -1.
    int step (float dt)
    {
        if (! flying) return -1;
        int hit = -1;
        const int sub = std::max (1, (int) std::ceil (dt / (1.0f / 240.0f)));
        const float h = dt / (float) sub;
        for (int k = 0; k < sub && flying; ++k)
        {
            // Magnet nur in der Nähe eines freien Sterns: knappe Schüsse biegen sich zum Stern hin, weite nicht
            float ax = 0.0f, ay = 0.0f;
            for (int i = 0; i < numStars; ++i)
            {
                if (got[(size_t) i]) continue;
                const float dx = stars[(size_t) i].x - ball.x, dy = stars[(size_t) i].y - ball.y;
                const float d = std::sqrt (dx * dx + dy * dy);
                if (d >= magnetRadius || d < 1.0e-5f) continue;
                const float pull = magnetPull * (1.0f - d / magnetRadius) * (1.0f - d / magnetRadius);
                ax += dx / d * pull; ay += dy / d * pull;
            }
            vel.x += ax * h; vel.y += ay * h;
            const float drag = std::exp (-dragPerSecond * h);
            vel.x *= drag; vel.y *= drag;
            ball.x += vel.x * h; ball.y += vel.y * h;
            if (ball.x < 0.02f) { ball.x = 0.02f; vel.x = std::abs (vel.x) * bounce; }
            if (ball.x > 0.98f) { ball.x = 0.98f; vel.x = -std::abs (vel.x) * bounce; }
            if (ball.y < 0.02f) { ball.y = 0.02f; vel.y = std::abs (vel.y) * bounce; }
            if (ball.y > 0.98f) { ball.y = 0.98f; vel.y = -std::abs (vel.y) * bounce; }
            for (int i = 0; i < numStars; ++i)
            {
                if (got[(size_t) i]) continue;
                const float dx = stars[(size_t) i].x - ball.x, dy = stars[(size_t) i].y - ball.y;
                if (dx * dx + dy * dy < collectRadius * collectRadius) { got[(size_t) i] = true; if (hit < 0) hit = i; }
            }
            flightTime += h;
            const float sp2 = vel.x * vel.x + vel.y * vel.y;
            if ((flightTime > 0.35f && sp2 < 0.09f * 0.09f) || flightTime > 6.0f || remaining() == 0) flying = false;
            if (hit >= 0) break;   // ein Stern pro Schritt melden (der Rest der Zeit ist unhörbar kurz)
        }
        return hit;
    }
};

// ---- Bahn als Text (für das Projekt): "n x0 y0 x1 y1 …" mit 4 Nachkommastellen ----
inline int routeToInts (const Route& r, int* out, int maxOut)   // je Punkt zwei Werte 0..10000
{
    int k = 0;
    for (int i = 0; i < r.n && k + 1 < maxOut; ++i)
    {
        out[k++] = (int) std::lround (clamp01 (r.p[(size_t) i].x) * 10000.0f);
        out[k++] = (int) std::lround (clamp01 (r.p[(size_t) i].y) * 10000.0f);
    }
    return k;
}
// ---- Aufnahme bauen: Punkte mit Zeit (Beats seit Beginn) -> maxRec gleichmäßige Stützpunkte, Ende weich zum Anfang ----
struct RecSample { double beat; P3 p; };
inline Recording buildRecording (const RecSample* in, int count, double totalBeats)
{
    Recording r;
    if (count < 2 || totalBeats <= 1.0e-6) return r;
    r.n = maxRec;
    int k = 0;
    for (int i = 0; i < maxRec; ++i)
    {
        const double t = totalBeats * (double) i / (double) maxRec;
        while (k + 1 < count - 1 && in[k + 1].beat <= t) ++k;
        const auto& a = in[k]; const auto& b = in[std::min (k + 1, count - 1)];
        const double span = b.beat - a.beat;
        const float f = span > 1.0e-9 ? (float) std::clamp ((t - a.beat) / span, 0.0, 1.0) : 0.0f;
        r.p[(size_t) i] = { clamp01 (a.p.x + (b.p.x - a.p.x) * f), clamp01 (a.p.y + (b.p.y - a.p.y) * f), clamp01 (a.p.z + (b.p.z - a.p.z) * f) };
    }
    // Naht: die letzten 10 % gleiten zum ersten Punkt, damit der Loop nicht springt
    const int fade = maxRec / 10;
    const P3 first = r.p[0];
    for (int i = 0; i < fade; ++i)
    {
        const float f = (float) (i + 1) / (float) (fade + 1), w = f * f * (3.0f - 2.0f * f);
        auto& q = r.p[(size_t) (maxRec - fade + i)];
        q = { q.x + (first.x - q.x) * w, q.y + (first.y - q.y) * w, q.z + (first.z - q.z) * w };
    }
    r.finish();
    return r;
}
// Länge einer Aufnahme auf eine Runden-Länge der Auswahl „Eine Runde dauert“ legen (nächste im Verhältnis)
inline int rateIndexForBeats (double beats)
{
    int best = 0; double bestD = 1.0e9;
    for (int i = 0; i <= 6; ++i)
    {
        const double d = std::abs (std::log (std::max (0.05, beats) / beatsForRate (i)));
        if (d < bestD) { bestD = d; best = i; }
    }
    return best;
}
// Aufnahme als Zahlen (für das Projekt): je Punkt drei Werte 0..1000
inline int recToInts (const Recording& r, int* out, int maxOut)
{
    int k = 0;
    for (int i = 0; i < r.n && k + 2 < maxOut; ++i)
    {
        out[k++] = (int) std::lround (clamp01 (r.p[(size_t) i].x) * 1000.0f);
        out[k++] = (int) std::lround (clamp01 (r.p[(size_t) i].y) * 1000.0f);
        out[k++] = (int) std::lround (clamp01 (r.p[(size_t) i].z) * 1000.0f);
    }
    return k;
}
inline Recording recFromInts (const int* in, int count)
{
    Recording r;
    for (int i = 0; i + 2 < count && r.n < maxRec; i += 3)
        r.p[(size_t) r.n++] = { clamp01 ((float) in[i] / 1000.0f), clamp01 ((float) in[i + 1] / 1000.0f), clamp01 ((float) in[i + 2] / 1000.0f) };
    r.finish();
    return r;
}
inline Route routeFromInts (const int* in, int count)
{
    Route r;
    for (int i = 0; i + 1 < count && r.n < maxRoute; i += 2)
        r.p[(size_t) r.n++] = { clamp01 ((float) in[i] / 10000.0f), clamp01 ((float) in[i + 1] / 10000.0f) };
    return r;
}
}
