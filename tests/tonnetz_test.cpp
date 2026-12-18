// TONNETZ-WÜRFEL (18.12.2026): Schritte über das Tonnetz, ein Ton wandert, zwei bleiben
#include "../src/core/Tonnetz.h"
#include <cstdio>
#include <set>
using namespace psy;

static int fails = 0;
static void check (bool ok, const char* what) { std::printf ("%s  %s\n", ok ? "OK  " : "FAIL", what); if (! ok) ++fails; }

int main()
{
    // 1. Ein Schritt: immer zwei gemeinsame Töne, nie derselbe Akkord, immer ein reiner Dreiklang
    bool two = true, moved = true, triad = true, semis = true;
    for (int root = 0; root < 12; ++root)
        for (int minor = 0; minor < 2; ++minor)
            for (uint32_t seed = 1; seed <= 40; ++seed)
            {
                Chord c; c.root = root; c.minor = minor == 1;
                const auto r = tonnetz::walk (c, 1, seed);
                two = two && tonnetz::commonTones (c, r.chord) == 2 && r.path.size() == 1;
                moved = moved && ! c.sameHarmony (r.chord);
                triad = triad && r.chord.kind == 0 && r.chord.ext == 0 && r.chord.root >= 0 && r.chord.root < 12;
                const auto m = tonnetz::movedTone (c, r.chord);
                const int d = posMod (m[1] - m[0], 12);
                semis = semis && m[0] >= 0 && m[1] >= 0 && (d == 1 || d == 2 || d == 10 || d == 11);
            }
    check (two, "Ein Schritt: genau zwei Töne bleiben liegen");
    check (moved, "Ein Schritt: der Akkord ändert sich");
    check (triad, "Ergebnis ist ein reiner Dur-/Moll-Dreiklang");
    check (semis, "Der wandernde Ton geht höchstens einen Ganzton");

    // 2. Bekannte Nachbarn von A-Moll: A-Dur (P), C-Dur (R), F-Dur (L)
    {
        Chord am; am.root = 9; am.minor = true;
        std::set<int> seen;
        for (uint32_t seed = 1; seed <= 200; ++seed) { const auto r = tonnetz::walk (am, 1, seed); seen.insert (r.chord.root * 2 + (r.chord.minor ? 1 : 0)); }
        check (seen == std::set<int> ({ 9 * 2, 0 * 2, 5 * 2 }), "A-Moll: Nachbarn sind A-Dur, C-Dur und F-Dur (alle drei kommen vor)");
    }

    // 3. Mehrere Schritte: nie zurück zum Start, Weglänge stimmt, weiter weg = im Schnitt weniger gemeinsame Töne
    bool away = true, len = true;
    double common[5] = {};
    for (int steps = 1; steps <= 4; ++steps)
    {
        int n = 0;
        for (int root = 0; root < 12; ++root)
            for (uint32_t seed = 1; seed <= 100; ++seed)
            {
                Chord c; c.root = root; c.minor = (seed % 2) == 0;
                const auto r = tonnetz::walk (c, steps, seed);
                away = away && ! c.sameHarmony (r.chord);
                len = len && (int) r.path.size() >= steps && (int) r.path.size() <= steps + 1;
                for (size_t i = 1; i < r.path.size(); ++i) away = away && r.path[i] != r.path[i - 1];
                common[steps] += tonnetz::commonTones (c, r.chord); ++n;
            }
        common[steps] /= n;
        std::printf ("      Weite %d: im Schnitt %.2f gemeinsame Töne\n", steps, common[steps]);
    }
    check (away, "Mehrere Schritte: nie zurück zum Start, nie derselbe Schritt zweimal hintereinander");
    check (len, "Weg hat die gewählte Länge");
    check (common[1] > common[2] && common[2] > common[3], "Größere Weite = weniger gemeinsame Töne");

    // 4. Akkorde mit Zusätzen starten von ihrem Dreiklang; gleicher Seed = gleiches Ergebnis
    {
        Chord c; c.root = 4; c.minor = true; c.ext = 1; c.len = 3; c.locked = true; c.bass = 2;
        const auto a = tonnetz::walk (c, 2, 7u), b = tonnetz::walk (c, 2, 7u);
        check (a.chord.sameHarmony (b.chord) && a.path == b.path, "Gleicher Seed = gleiches Ergebnis");
        check (a.chord.ext == 0 && a.chord.len == 0 && ! a.chord.locked && a.chord.bass == -1, "Zusätze, Länge, Sperre und Bass des Startakkords werden nicht mitgenommen");
        Chord sus; sus.root = 0; sus.kind = 4;
        check (tonnetz::walk (sus, 1, 3u).chord.kind == 0, "sus-Akkord: startet als Dreiklang auf seinem Grundton");
    }

    std::printf ("%s\n", fails == 0 ? "ALLE TESTS OK" : "FEHLER");
    return fails == 0 ? 0 : 1;
}
