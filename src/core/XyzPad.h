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

enum Mode { Hand = 0, Kreis, Lissajous, Planet, Sterne, numModes };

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
inline P3 position (const Settings& s, const RouteCurve& rc, double beat)
{
    const double ph = frac (beat / std::max (0.25, s.beats));
    const double th = twoPi * ph;
    const float r = 0.5f * clamp01 (s.size);
    const float zr = 0.5f * clamp01 (s.size) * clamp01 (s.zMove);
    float ux = 0.0f, uy = 0.0f, uz = 0.0f;   // -1..1
    switch (s.mode)
    {
        case Kreis:
        {
            // shape 0 = Kreis, aufgedreht = immer schmalere, gedrehte Ellipse
            const double squash = 1.0 - 0.88 * clamp01 (s.shape);
            const double tilt = 3.14159265358979 * clamp01 (s.shape);
            const double ex = std::cos (th), ey = std::sin (th) * squash;
            ux = (float) (ex * std::cos (tilt) - ey * std::sin (tilt));
            uy = (float) (ex * std::sin (tilt) + ey * std::cos (tilt));
            uz = (float) std::sin (th);
            break;
        }
        case Lissajous:
        {
            const auto q = lissajousRatio (s.shape);
            ux = (float) std::sin (q.a * th + 1.5707963267949);
            uy = (float) std::sin (q.b * th);
            uz = (float) std::sin ((q.a + q.b) * th);
            break;
        }
        case Planet:
        {
            const int k = planetMoon (s.shape);
            const double m = 0.36;   // Abstand des Mondes
            ux = (float) ((1.0 - m) * std::cos (th) + m * std::cos (k * th));
            uy = (float) ((1.0 - m) * std::sin (th) + m * std::sin (k * th));
            uz = (float) std::cos (k * th);
            break;
        }
        case Sterne:
        {
            if (rc.route.n < 2) return { clamp01 (s.x), clamp01 (s.y), clamp01 (s.z) };
            const Pt p = rc.atPhase (ph);
            const float sc = clamp01 (s.size);
            const double waves = (double) std::max (1, rc.route.n / 2);
            return { clamp01 (rc.centre.x + (p.x - rc.centre.x) * sc),
                     clamp01 (rc.centre.y + (p.y - rc.centre.y) * sc),
                     clamp01 (s.z + zr * (float) std::sin (waves * th)) };
        }
        default:
            return { clamp01 (s.x), clamp01 (s.y), clamp01 (s.z) };
    }
    return { clamp01 (s.x + r * ux), clamp01 (s.y + r * uy), clamp01 (s.z + zr * uz) };
}

inline int toCc (float v01) { return std::clamp ((int) std::lround (clamp01 (v01) * 127.0f), 0, 127); }

inline double beatsForRate (int index)   // Auswahl „Tempo“: ¼ Takt … 16 Takte (4/4)
{
    static const double t[] = { 1.0, 2.0, 4.0, 8.0, 16.0, 32.0, 64.0 };
    return t[(size_t) std::clamp (index, 0, 6)];
}

inline const char* modeName (int m)
{
    static const char* n[] = { "HAND", "KREIS", "LISSAJOUS", "PLANET", "STERNE" };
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
inline Route routeFromInts (const int* in, int count)
{
    Route r;
    for (int i = 0; i + 1 < count && r.n < maxRoute; i += 2)
        r.p[(size_t) r.n++] = { clamp01 ((float) in[i] / 10000.0f), clamp01 ((float) in[i + 1] / 10000.0f) };
    return r;
}
}
