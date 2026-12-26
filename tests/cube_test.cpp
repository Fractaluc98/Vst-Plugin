// ZAUBERWÜRFEL (26.12.2026): 3×3×3-Würfel verdreht das Pattern – jede Drehung ist umkehrbar, gelöst = Original
#include "../src/core/Cube.h"
#include <cstdio>
#include <set>
using namespace psy;

static int fails = 0;
static void check (bool ok, const char* what) { std::printf ("%s  %s\n", ok ? "OK  " : "FAIL", what); if (! ok) ++fails; }

static Pattern melody16()
{
    Pattern p; p.steps.assign (16, {});
    for (int i = 0; i < 16; ++i) { p.steps[(size_t) i].on = (i % 4) != 3; p.steps[(size_t) i].degree = i / 2; p.steps[(size_t) i].gate = 0.5f; p.steps[(size_t) i].velocity = 0.5f + 0.02f * (float) i; }
    return p;
}
static bool same (const Pattern& a, const Pattern& b)
{
    if (a.length() != b.length()) return false;
    for (int i = 0; i < a.length(); ++i)
        if (a.steps[(size_t) i].on != b.steps[(size_t) i].on || a.steps[(size_t) i].degree != b.steps[(size_t) i].degree || a.steps[(size_t) i].gate != b.steps[(size_t) i].gate) return false;
    return true;
}
static int onCount (const Pattern& p) { int n = 0; for (auto& s : p.steps) if (s.on) ++n; return n; }

int main()
{
    const auto base = melody16();
    // 1. gelöst = Original
    { cube::State s; check (s.solved() && same (cube::apply (base, s), base), "Geloester Wuerfel = dein Original, unveraendert"); }
    // 2. jede Drehung: viermal = wieder gelöst, Zug + Gegenzug = gelöst, jeder Zug bewegt genau 8 der 26 Steine (4 Ecken, 4 Kanten)
    {
        bool four = true, inv = true, moves8 = true;
        for (int m = 0; m < cube::numMoves; ++m)
        {
            cube::State s; for (int k = 0; k < 4; ++k) s.turn (m);
            if (! s.solved()) four = false;
            cube::State t; t.turn (m); t.turn (cube::inverseMove (m));
            if (! t.solved()) inv = false;
            cube::State u; u.turn (m);
            int moved = 0, corners = 0;
            for (auto& q : u.c) { const auto p = q.pos(); if (p.x != q.home.x || p.y != q.home.y || p.z != q.home.z) { ++moved; if (q.home.x && q.home.y && q.home.z) ++corners; } }
            if (moved != 8 || corners != 4) moves8 = false;
        }
        check (four, "Jede Drehung viermal = wieder das Original");
        check (inv, "Drehung und Gegendrehung heben sich auf");
        check (moves8, "Jede Drehung bewegt genau vier Ecken und vier Kanten");
    }
    // 3. OBEN dreht nur die erste Hälfte, UNTEN nur die zweite; Töne bleiben (keine verdrehten Ecken)
    {
        cube::State s; s.turn (cube::U * 2);
        const auto q = cube::apply (base, s);
        bool secondSame = true, firstChanged = false, sameNotes = true;
        for (int i = 8; i < 16; ++i) if (q.steps[(size_t) i].degree != base.steps[(size_t) i].degree || q.steps[(size_t) i].on != base.steps[(size_t) i].on) secondSame = false;
        for (int i = 0; i < 8; ++i) if (q.steps[(size_t) i].degree != base.steps[(size_t) i].degree) firstChanged = true;
        std::multiset<int> a, b; for (int i = 0; i < 8; ++i) { if (base.steps[(size_t) i].on) a.insert (base.steps[(size_t) i].degree); if (q.steps[(size_t) i].on) b.insert (q.steps[(size_t) i].degree); }
        sameNotes = a == b;
        check (secondSame && firstChanged && sameNotes, "OBEN: nur die erste Haelfte wird umsortiert, die Toene selbst bleiben, die zweite Haelfte bleibt");
        cube::State d; d.turn (cube::D * 2);
        const auto qd = cube::apply (base, d);
        bool firstSame = true; for (int i = 0; i < 8; ++i) if (qd.steps[(size_t) i].degree != base.steps[(size_t) i].degree) firstSame = false;
        check (firstSame && ! same (qd, base), "UNTEN: nur die zweite Haelfte wird umsortiert");
    }
    // 4. Seiten mischen die Hälften und heben Blöcke um Terz/Quinte; kein Ton geht verloren
    {
        bool lossless = true, lifts = false, mixes = false;
        for (int f : { cube::L, cube::R, cube::F, cube::B })
        {
            cube::State s; s.turn (f * 2);
            const auto q = cube::apply (base, s);
            if (onCount (q) != onCount (base)) lossless = false;
            std::array<int, 8> src {}, tw {}; s.corners (src, tw);
            int twisted = 0, crossed = 0;
            for (int i = 0; i < 8; ++i) { if (tw[(size_t) i] != 0) ++twisted; if ((src[(size_t) i] < 4) != (i < 4)) ++crossed; }
            if (twisted == 4) lifts = true;
            if (crossed == 2) mixes = true;
            std::set<int> seen (src.begin(), src.end());
            if (seen.size() != 8) lossless = false;
        }
        check (lossless, "Seiten-Drehung: alle acht Bloecke bleiben erhalten, keine Note geht verloren");
        check (lifts && mixes, "Seiten-Drehung: zwei Bloecke wechseln die Haelfte, vier Ecken sind verdreht (Terz/Quinte hoeher)");
    }
    // 5. Verdrehen und Zurückdrehen: beliebige Zugfolge rückwärts = Original; nach jeder Folge gleich viele Noten
    {
        bool back = true, count = true;
        uint32_t r = 12345u;
        for (int trial = 0; trial < 200; ++trial)
        {
            std::vector<int> mv;
            for (int k = 0; k < 1 + trial % 12; ++k) { r = r * 1664525u + 1013904223u; mv.push_back ((int) ((r >> 16) % 12u)); }
            auto s = cube::fromMoves (mv);
            if (onCount (cube::apply (base, s)) != onCount (base)) count = false;
            for (int k = (int) mv.size() - 1; k >= 0; --k) s.turn (cube::inverseMove (mv[(size_t) k]));
            if (! s.solved() || ! same (cube::apply (base, s), base)) back = false;
        }
        check (back, "200 zufaellige Zugfolgen rueckwaerts gedreht: immer wieder das Original");
        check (count, "Nach jeder Zugfolge gleich viele Noten wie im Original");
    }
    // 6. Zugfolge kürzen, speichern, laden
    {
        std::vector<int> mv { 0, 1, 4, 4, 4, 4, 6, 7, 7, 2 };
        cube::simplify (mv);
        check (mv == std::vector<int> ({ 7, 2 }), "Zugfolge kuerzen: Zug+Gegenzug und viermal derselbe Zug fallen weg");
        const std::vector<int> a { 3, 11, 0, 8 };
        check (cube::movesFromString (cube::movesToString (a)) == a && cube::movesFromString ("x 99 5").size() == 1, "Zugfolge speichern und laden; ungueltige Zuege werden ignoriert");
    }
    // 7. gesperrte Noten bleiben an ihrer Stelle; Längen, die nicht durch 8 teilbar sind; Noten ragen nicht über den Block
    {
        auto p = base; p.steps[2].locked = true; p.steps[2].degree = 9;
        cube::State s; for (int m : { 6, 8, 0, 3 }) s.turn (m);
        const auto q = cube::apply (p, s);
        check (q.steps[2].locked && q.steps[2].degree == 9, "Gesperrte Note bleibt an ihrem Platz und behaelt ihren Ton");
        Pattern odd; odd.steps.assign (12, {}); for (int i = 0; i < 12; ++i) { odd.steps[(size_t) i].on = true; odd.steps[(size_t) i].degree = i; }
        const auto qo = cube::apply (odd, s);
        bool tail = qo.length() == 12; for (int i = 8; i < 12; ++i) if (qo.steps[(size_t) i].degree != i) tail = false;
        Pattern tiny; tiny.steps.assign (6, {});
        check (tail && cube::apply (tiny, s).length() == 6, "Laenge 12: acht Bloecke je 1 Step, der Rest bleibt; Laenge unter 8: unveraendert");
        auto lg = base; lg.steps[0].gate = 6.0f;
        const auto ql = cube::apply (lg, s);
        bool fits = true; for (int i = 0; i < 16; ++i) if (ql.steps[(size_t) i].on && ql.steps[(size_t) i].gate > (float) (2 - i % 2) + 1.0e-4f) fits = false;
        check (fits, "Lange Noten werden am Blockende gekuerzt (kein Ueberlappen in den Nachbarblock)");
    }
    // 8. Aufkleber: gelöst hat jede sichtbare Seite eine Farbe; nach einer Drehung sind sie gemischt, aber alle vorhanden
    {
        cube::State s;
        bool uni = true;
        for (int f : { cube::U, cube::F, cube::R }) for (int r = 0; r < 3; ++r) for (int c = 0; c < 3; ++c) if (s.sticker (f, r, c) != f) uni = false;
        s.turn (cube::R * 2);
        int missing = 0, mixed = 0;
        for (int f : { cube::U, cube::F, cube::R }) for (int r = 0; r < 3; ++r) for (int c = 0; c < 3; ++c) { const int v = s.sticker (f, r, c); if (v < 0) ++missing; else if (v != f) ++mixed; }
        int slot = -2; s.sticker (cube::U, 2, 0, &slot);
        check (uni && missing == 0 && mixed == 6 && slot == 0, "Aufkleber: geloest einfarbig; nach RECHTS sind 6 sichtbare Aufkleber gewandert, keiner fehlt");
    }
    std::printf ("%s\n", fails == 0 ? "ALLE TESTS OK" : "FEHLER");
    return fails == 0 ? 0 : 1;
}
