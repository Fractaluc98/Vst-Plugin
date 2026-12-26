// NOTEN-LFO (26.12.2026): Form einzeichnen (Stift oder Punkte) -> Töne. Rhythmus bleibt.
#include "../src/core/NoteLfo.h"
#include <cstdio>
using namespace psy;

static int fails = 0;
static void check (bool ok, const char* what) { std::printf ("%s  %s\n", ok ? "OK  " : "FAIL", what); if (! ok) ++fails; }

static Pattern rhythm16()
{
    Pattern p; p.steps.assign (16, {});
    for (int i = 0; i < 16; ++i) { p.steps[(size_t) i].on = true; p.steps[(size_t) i].degree = 3; p.steps[(size_t) i].gate = 0.5f; p.steps[(size_t) i].velocity = 0.6f; }
    return p;
}

int main()
{
    const auto base = rhythm16();
    // 1. Standard: flach unten = nur der tiefste Ton, Rhythmus unverändert
    {
        const auto q = notelfo::apply (base, notelfo::Shape(), 0, 7);
        bool low = true, same = true;
        for (int i = 0; i < 16; ++i) { if (q.steps[(size_t) i].degree != 0) low = false; if (q.steps[(size_t) i].on != base.steps[(size_t) i].on || q.steps[(size_t) i].gate != base.steps[(size_t) i].gate) same = false; }
        check (low && same && notelfo::isFlatLow (notelfo::Shape()), "flach unten: nur der tiefste Ton, Rhythmus bleibt");
    }
    // 2. Säge auf: Töne steigen vom tiefsten zum höchsten
    {
        const auto q = notelfo::apply (base, notelfo::shape (2), 0, 7);
        bool rising = true; for (int i = 1; i < 16; ++i) if (q.steps[(size_t) i].degree < q.steps[(size_t) (i - 1)].degree) rising = false;
        check (rising && q.steps[0].degree == 0 && q.steps[15].degree == 7, "Saege auf: Toene steigen vom tiefsten zum hoechsten");
    }
    // 3. Runden: 2x = die zweite Hälfte wiederholt die erste
    {
        auto s = notelfo::shape (2); s.cycles = 2;
        const auto q = notelfo::apply (base, s, 0, 7);
        bool rep = true; for (int i = 0; i < 8; ++i) if (q.steps[(size_t) i].degree != q.steps[(size_t) (i + 8)].degree) rep = false;
        check (rep && q.steps[7].degree > q.steps[8].degree, "2 Runden: die Form laeuft zweimal durch das Pattern");
    }
    // 4. gesperrte Noten bleiben
    {
        auto p = base; p.steps[5].locked = true; p.steps[5].degree = 11;
        const auto q = notelfo::apply (p, notelfo::shape (1), 0, 7);
        check (q.steps[5].degree == 11, "gesperrte Note bleibt, wo sie ist");
    }
    // 5. alte Kurve wird exakt übernommen
    {
        bool same = true;
        for (int which = 0; which < 8; ++which)
            for (int pts : { 5, 9, 16 })
            {
                const auto c = pitchcurve::shape (which, pts);
                const auto a = pitchcurve::apply (base, c, -7, 14), b = notelfo::apply (base, notelfo::fromCurve (c), -7, 14);
                for (int i = 0; i < 16; ++i) if (a.steps[(size_t) i].degree != b.steps[(size_t) i].degree) same = false;
            }
        check (same, "alte Tonhoehen-Kurve: gleiche Toene wie vorher");
    }
    // 6. Punkte: einfügen, ziehen (nur bis zum Nachbarn), löschen; Enden bleiben
    {
        notelfo::Shape s;
        const int k = notelfo::insertPoint (s, 0.5f, 1.0f);
        check (k == 1 && s.n == 3 && std::abs (notelfo::valueAt (s, 0.5) - 1.0f) < 1.0e-4f && std::abs (notelfo::valueAt (s, 0.25) - 0.5f) < 1.0e-3f, "Punkt einfuegen: die Linie laeuft durch den Punkt");
        const int k2 = notelfo::insertPoint (s, 0.75f, 0.2f);
        notelfo::movePoint (s, k, 0.95f, 0.8f);
        check (k2 == 2 && std::abs (s.p[1].x - 0.75f) < 1.0e-4f && std::abs (s.p[1].y - 0.8f) < 1.0e-4f, "Punkt ziehen: seitlich nur bis zum Nachbarn");
        notelfo::movePoint (s, 0, 0.4f, 0.6f);
        check (s.p[0].x == 0.0f && std::abs (s.p[0].y - 0.6f) < 1.0e-4f, "Ende ziehen: bleibt am Rand, Hoehe frei");
        check (! notelfo::removePoint (s, 0) && ! notelfo::removePoint (s, s.n - 1) && notelfo::removePoint (s, 1) && s.n == 3, "Punkt loeschen: die Enden bleiben");
        notelfo::Shape full; while (notelfo::insertPoint (full, 0.5f, 0.5f) >= 0) {}
        check (full.n == notelfo::maxPts, "Punkte: nie mehr als der Platz reicht");
    }
    // 7. Stift: gemalte Rampe -> wenige Punkte, gleiche Form
    {
        auto t = notelfo::toTable (notelfo::Shape());
        notelfo::paint (t, 0.0f, 0.0f, 1.0f, 1.0f);
        const auto s = notelfo::fromTable (t);
        check (s.n == 2 && std::abs (notelfo::valueAt (s, 0.5) - 0.5f) < 0.02f, "Stift, gerade Rampe: zwei Punkte reichen");
        // Zickzack schnell gemalt: bleibt erhalten, höchstens 32 Punkte
        auto z = notelfo::toTable (notelfo::Shape());
        for (int i = 0; i < 8; ++i) notelfo::paint (z, (float) i / 8.0f, i % 2 == 0 ? 0.1f : 0.9f, (float) (i + 1) / 8.0f, i % 2 == 0 ? 0.9f : 0.1f);
        const auto zs = notelfo::fromTable (z);
        float worst = 0.0f; for (int i = 0; i <= notelfo::tableRes; ++i) worst = std::max (worst, std::abs (notelfo::valueInCycle (zs, (double) i / notelfo::tableRes) - z[(size_t) i]));
        check (zs.n <= 32 && zs.n >= 9 && worst < 0.05f, "Stift, Zickzack: Form bleibt, wenige Punkte");
        // nur ein Stück übermalen: der Rest bleibt
        auto part = notelfo::toTable (notelfo::shape (2));
        notelfo::paint (part, 0.4f, 1.0f, 0.6f, 1.0f);
        const auto ps = notelfo::fromTable (part);
        check (std::abs (notelfo::valueAt (ps, 0.5) - 1.0f) < 0.02f && std::abs (notelfo::valueAt (ps, 0.2) - 0.2f) < 0.03f && std::abs (notelfo::valueAt (ps, 0.9) - 0.9f) < 0.03f, "Stift: nur das gemalte Stueck aendert sich");
        // von rechts nach links malen geht genauso
        auto back = notelfo::toTable (notelfo::Shape());
        notelfo::paint (back, 1.0f, 1.0f, 0.0f, 0.0f);
        check (std::abs (back[notelfo::tableRes / 2] - 0.5f) < 0.02f, "Stift: von rechts nach links malen");
    }
    // 8. fertige Formen: alle gültig, beginnen unten (außer Säge ab), Zufall hängt vom Seed ab
    {
        bool ok = true;
        for (int w = 0; w < notelfo::numShapes; ++w)
        {
            const auto s = notelfo::shape (w, 7);
            if (s.n < 2 || s.p[0].x != 0.0f || s.p[(size_t) (s.n - 1)].x != 1.0f) ok = false;
            for (int i = 1; i < s.n; ++i) if (s.p[(size_t) i].x < s.p[(size_t) (i - 1)].x) ok = false;
        }
        check (ok && notelfo::shape (6, 1) != notelfo::shape (6, 2), "fertige Formen: gueltig, Zufall wechselt");
        const auto q = notelfo::apply (base, notelfo::shape (4), 0, 7);
        check (q.steps[0].degree == 0 && q.steps[7].degree == 0 && q.steps[8].degree == 7 && q.steps[15].degree == 7, "Rechteck: erste Haelfte unten, zweite oben");
    }
    // 9. Speichern und Laden
    {
        auto s = notelfo::shape (6, 5); s.cycles = 4;
        notelfo::Shape r;
        check (notelfo::fromString (notelfo::toString (s), r) && r == s, "Speichern/Laden: gleiche Form");
        check (! notelfo::fromString ("", r) && ! notelfo::fromString ("9 0 500 1000", r) && ! notelfo::fromString ("L1 0 1 99", r), "Laden: kaputter Text wird abgelehnt");
    }
    std::printf (fails == 0 ? "ALLE OK\n" : "%d FEHLER\n", fails);
    return fails == 0 ? 0 : 1;
}
