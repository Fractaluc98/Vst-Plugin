// TONHÖHEN-KURVE (26.12.2026): Linie über dem Pattern gibt die Tonhöhe vor, Rhythmus bleibt
#include "../src/core/PitchCurve.h"
#include <cstdio>
using namespace psy;

static int fails = 0;
static void check (bool ok, const char* what) { std::printf ("%s  %s\n", ok ? "OK  " : "FAIL", what); if (! ok) ++fails; }

static Pattern rhythm16()
{
    Pattern p; p.steps.assign (16, {});
    for (int i : { 0, 2, 3, 5, 6, 8, 10, 11, 13, 14 }) { p.steps[(size_t) i].on = true; p.steps[(size_t) i].degree = 3; p.steps[(size_t) i].gate = 0.5f; p.steps[(size_t) i].velocity = 0.6f + 0.02f * (float) i; }
    return p;
}

int main()
{
    const auto base = rhythm16();
    // 1. flach ganz unten: alle Noten auf dem tiefsten Ton
    {
        const auto q = pitchcurve::apply (base, pitchcurve::flat (0.0f), 0, 7);
        bool low = true, rhythmSame = true;
        for (int i = 0; i < 16; ++i)
        {
            if (q.steps[(size_t) i].on != base.steps[(size_t) i].on || q.steps[(size_t) i].gate != base.steps[(size_t) i].gate || q.steps[(size_t) i].velocity != base.steps[(size_t) i].velocity) rhythmSame = false;
            if (q.steps[(size_t) i].on && q.steps[(size_t) i].degree != 0) low = false;
        }
        check (low, "Kurve flach unten: alle Noten auf dem tiefsten Ton");
        check (rhythmSame, "Kurve: Rhythmus, Laenge und Velocity bleiben exakt");
    }
    // 2. Rampe: Töne steigen von unten nach oben, nie außerhalb des Bereichs, je höher die Kurve desto höher der Ton
    {
        const auto q = pitchcurve::apply (base, pitchcurve::shape (1), 0, 7);
        bool rising = true, inRange = true; int prev = -100, first = -1, last = -1;
        for (int i = 0; i < 16; ++i)
        {
            if (! q.steps[(size_t) i].on) continue;
            const int d = q.steps[(size_t) i].degree;
            if (d < prev) rising = false;
            if (d < 0 || d > 7) inRange = false;
            if (first < 0) first = d;
            last = d; prev = d;
        }
        check (rising && inRange && first == 0 && last >= 6, "Kurve aufwaerts: Toene steigen vom tiefsten Ton bis fast ganz oben, alle im Bereich");
        const auto lowHalf = pitchcurve::apply (base, pitchcurve::flat (0.5f), 0, 7);
        const auto top = pitchcurve::apply (base, pitchcurve::flat (1.0f), 0, 7);
        check (lowHalf.steps[0].degree == 4 && top.steps[0].degree == 7, "Kurve: halbe Hoehe = Mitte des Bereichs, ganz oben = hoechster Ton");
        const auto wide = pitchcurve::apply (base, pitchcurve::flat (1.0f), 7, 14);
        check (wide.steps[0].degree == 21, "Kurve: tiefste Oktave und Umfang verschieben und strecken den Bereich (7 + 14 = 21)");
    }
    // 3. gesperrte Noten bleiben, Halbton-Versatz wird zurückgesetzt, Umfang 0 = alles auf einem Ton
    {
        auto p = base; p.steps[5].locked = true; p.steps[5].degree = 9; p.steps[8].chroma = 1;
        const auto q = pitchcurve::apply (p, pitchcurve::shape (3), 0, 7);
        check (q.steps[5].degree == 9 && q.steps[5].locked, "Kurve: gesperrte Note behaelt ihren Ton");
        check (q.steps[8].chroma == 0, "Kurve: der Ton liegt wieder auf der Skala (Halbton-Versatz weg)");
        const auto z = pitchcurve::apply (base, pitchcurve::shape (5), 2, 0);
        bool one = true; for (auto& s : z.steps) if (s.on && s.degree != 2) one = false;
        check (one, "Kurve: Umfang 0 = alle Noten auf dem tiefsten Ton, egal wie die Kurve liegt");
    }
    // 4. Linie: geht genau durch die Punkte, schwingt nicht über, bleibt in 0..1
    {
        pitchcurve::Curve c; c.n = 5; c.v = { 0.0f, 1.0f, 0.2f, 0.2f, 0.9f };
        bool through = true, bounded = true, flatStays = true;
        for (int i = 0; i < 5; ++i) if (std::abs (pitchcurve::valueAt (c, (double) i / 4.0) - c.v[(size_t) i]) > 1.0e-4f) through = false;
        for (int i = 0; i <= 400; ++i)
        {
            const double pos = (double) i / 400.0;
            const float v = pitchcurve::valueAt (c, pos);
            if (v < 0.0f || v > 1.0f) bounded = false;
            if (pos > 0.5 && pos < 0.75 && std::abs (v - 0.2f) > 1.0e-4f) flatStays = false;
        }
        check (through && bounded && flatStays, "Kurve: weiche Linie durch alle Punkte, kein Ueberschwingen, flache Stuecke bleiben flach");
    }
    // 5. Kurve aus dem Pattern lesen und wieder anwenden ergibt (fast) dieselbe Melodie
    {
        auto p = base; int k = 0;
        for (auto& s : p.steps) if (s.on) s.degree = (k++ * 3) % 8;
        const auto c = pitchcurve::fromPattern (p, 0, 7, 16);
        const auto q = pitchcurve::apply (p, c, 0, 7);
        int diff = 0, notes = 0;
        for (int i = 0; i < 16; ++i) if (p.steps[(size_t) i].on) { ++notes; if (std::abs (p.steps[(size_t) i].degree - q.steps[(size_t) i].degree) > 1) ++diff; }
        check (notes == 10 && diff <= 2, "Kurve einschalten: die Linie legt sich auf die vorhandene Melodie (hoechstens 2 von 10 Noten weichen mehr als eine Stufe ab)");
    }
    // 6. Speichern/Laden und Formen
    {
        const auto c = pitchcurve::shape (5, 12);
        pitchcurve::Curve back;
        const bool ok = pitchcurve::fromString (pitchcurve::toString (c), back);
        bool same = ok && back.n == c.n;
        for (int i = 0; same && i < c.n; ++i) same = std::abs (back.v[(size_t) i] - c.v[(size_t) i]) < 1.0e-3f;
        pitchcurve::Curve bad;
        check (same && ! pitchcurve::fromString ("", bad) && ! pitchcurve::fromString ("40 1 2", bad), "Kurve: speichern und laden, kaputter Text wird abgelehnt");
        bool shapesOk = true;
        for (int w = 0; w < 8; ++w) { const auto s = pitchcurve::shape (w); for (int i = 0; i < s.n; ++i) if (s.v[(size_t) i] < 0.0f || s.v[(size_t) i] > 1.0f) shapesOk = false; }
        check (shapesOk && pitchcurve::shape (1).v[0] == 0.0f && pitchcurve::shape (1).v[7] == 1.0f && pitchcurve::shape (2).v[0] == 1.0f, "Kurve: fertige Formen liegen in 0..1 (Aufwaerts beginnt unten, Abwaerts oben)");
    }
    std::printf ("%s\n", fails == 0 ? "ALLE TESTS OK" : "FEHLER");
    return fails == 0 ? 0 : 1;
}
