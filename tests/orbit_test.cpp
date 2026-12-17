// GEOMETRIE / Orbit (17.12.2026): Formen auf dem Kreis, Schwerkraft, Ball-Fill, Kick-Regel
#include "../src/core/Orbit.h"
#include <cassert>
#include <cstdio>
#include <set>
using namespace psy;

static int fails = 0;
static void check (bool ok, const char* what) { std::printf ("%s  %s\n", ok ? "OK  " : "FAIL", what); if (! ok) ++fails; }

static std::string show (const Pattern& p)
{
    std::string s;
    for (auto& st : p.steps) s += st.on ? (st.ratchet == 2 ? 'r' : st.degree == 0 ? 'o' : st.degree > 0 ? '^' : 'v') : '.';
    return s;
}

int main()
{
    // 1. Formen: gleichmäßig verteilt, N verschiedene Plätze, Drehung verschiebt
    bool even = true;
    for (int c = 1; c <= 16; ++c)
    {
        const auto pos = orbit::cornerPositions (c, 0);
        even = even && (int) pos.size() == c && pos.front() == 0;
        for (size_t i = 1; i < pos.size(); ++i)
        {
            const int gap = pos[i] - pos[i - 1];
            even = even && (gap == 16 / c || gap == 16 / c + 1);   // maximal gleichmäßig: nur zwei Abstände
        }
    }
    check (even, "Formen 1..16 Ecken: gleichmäßig auf dem Kreis (nur zwei Abstände, N Plätze)");
    {
        const auto a = orbit::cornerPositions (3, 0), b = orbit::cornerPositions (3, 2);
        check (a == std::vector<int> ({ 0, 5, 10 }) && b == std::vector<int> ({ 2, 7, 12 }), "Dreieck = 0,5,10; gedreht um 2 = 2,7,12");
        check (orbit::cornerPositions (4, 0) == std::vector<int> ({ 0, 4, 8, 12 }), "Viereck = die vier Kicks");
    }

    // 2. Pattern: Länge, Anker auf dem Grundton, Anzahl Noten = Ecken, reproduzierbar
    orbit::Settings s; s.corners = 5; s.bars = 2; s.seed = 42;
    const auto p1 = orbit::build (s, 7), p2 = orbit::build (s, 7);
    check (p1.length() == 32, "2 Takte = 32 Sechzehntel");
    check (orbit::noteCount (p1) == 10, "Fünfeck, 2 Takte = 10 Noten");
    check (p1.serialise() == p2.serialise(), "gleicher Seed = gleiches Pattern (reproduzierbar)");
    check (p1.steps[0].on && p1.steps[0].degree == 0, "erste Note = Grundton (Anker)");
    std::printf ("      Fünfeck:              %s\n", show (p1).c_str());

    // 3. Kick-Regel: keine Note beginnt vor einem Beat und läuft über ihn – für viele Einstellungen
    bool kick = true, noOverlap = true;
    for (int c = 1; c <= 16; ++c)
        for (int c2 = 0; c2 <= 16; c2 += 3)
            for (int rot = 0; rot < 16; rot += 3)
                for (int ball = 0; ball <= 2; ++ball)
                    for (int bars : { 1, 2, 4 })
                    {
                        orbit::Settings t; t.corners = c; t.corners2 = c2; t.rotate = rot; t.rotate2 = rot * 3; t.ball = ball; t.bars = bars;
                        t.precess = rot % 5; t.length = 1.0f; t.kickFree = (rot & 1) != 0; t.seed = (uint32_t) (c * 131 + c2 * 7 + rot);
                        const auto p = orbit::build (t, 7);
                        for (int i = 0; i < p.length(); ++i)
                        {
                            const auto& st = p.steps[(size_t) i];
                            if (! st.on) continue;
                            if (i % 4 != 0 && (double) st.gate > 4 - i % 4 + 1e-6) kick = false;
                            if ((double) st.gate > p.distanceToNextNote (i) + 1e-6 && p.distanceToNextNote (i) < p.length())
                            { if (noOverlap) std::printf ("      Überlappung: Ecken %d/%d Ball %d Takte %d Step %d gate %.2f Abstand %d\n", c, c2, ball, bars, i, st.gate, p.distanceToNextNote (i)); noOverlap = false; }
                        }
                    }
    check (kick, "Kick-Regel: keine Note beginnt vor einem Beat und läuft darüber (alle Formen, Drehungen, Ball, 1/2/4 Takte)");
    check (noOverlap, "keine Note läuft in die nächste Note hinein");

    // 4. Schwerkraft: viel = nah am Grundton, wenig = wandert weit
    auto spread = [] (float g)
    {
        double sum = 0; int cnt = 0;
        for (uint32_t seed = 1; seed <= 60; ++seed)
        {
            orbit::Settings t; t.corners = 11; t.bars = 4; t.gravity = g; t.energy = 0.7f; t.seed = seed;
            const auto p = orbit::build (t, 7);
            for (auto& st : p.steps) if (st.on) { sum += std::abs (st.degree); ++cnt; }
        }
        return sum / std::max (1, cnt);
    };
    const double hi = spread (1.0f), lo = spread (0.0f);
    std::printf ("      mittlerer Abstand zum Grundton: Schwerkraft 1 = %.2f, Schwerkraft 0 = %.2f Stufen\n", hi, lo);
    check (hi < lo * 0.6, "mehr Schwerkraft = Töne deutlich näher am Grundton");
    {
        orbit::Settings t; t.corners = 7; t.gravity = 1.0f; t.energy = 0.0f;
        const auto p = orbit::build (t, 7);
        bool flat = true; for (auto& st : p.steps) if (st.on) flat = flat && st.degree == 0;
        check (flat, "kein Schwung = flach auf dem Grundton (Hitech)");
    }

    // 5. Tonvorrat: Grundton = nur Oktaven, Grundton+Quinte = nur 0/Quinte (+Oktaven)
    {
        bool okRoot = true, okFifth = true;
        for (uint32_t seed = 1; seed < 40; ++seed)
        {
            orbit::Settings t; t.corners = 9; t.bars = 2; t.gravity = 0.2f; t.energy = 1.0f; t.seed = seed;
            t.tones = 0; for (auto& st : orbit::build (t, 7).steps) if (st.on) okRoot = okRoot && st.degree % 7 == 0;
            t.tones = 1; for (auto& st : orbit::build (t, 7).steps) if (st.on) { const int m = ((st.degree % 7) + 7) % 7; okFifth = okFifth && (m == 0 || m == 4); }
        }
        check (okRoot, "Töne „Grundton“: nur Grundton und Oktaven");
        check (okFifth, "Töne „Grundton + Quinte“: nur Grundton, Quinte und Oktaven");
    }

    // 6. Zweite Form: Antwort eine Oktave höher, Kreuzung = Grundton
    {
        orbit::Settings t; t.corners = 4; t.corners2 = 3; t.rotate2 = 2; t.gravity = 0.3f; t.energy = 0.8f; t.seed = 5;
        const auto p = orbit::build (t, 7);
        const auto h = orbit::hitsForBar (t, 0);
        bool ans = true, cross = true; int lastA = 0, nAns = 0;
        for (auto& x : h)
        {
            const int d = p.steps[(size_t) x.step].degree;
            if (x.kind == 2) { ans = ans && d == std::min (lastA + 7, 14); ++nAns; }
            else lastA = d;
            if (x.kind == 3) cross = cross && d == 0;
        }
        ans = ans && nAns > 0;
        check (ans, "Form B allein = Antwort eine Oktave über der letzten Note von Form A");
        check (cross, "Kreuzung beider Formen = Grundton");
        std::printf ("      Viereck + Dreieck:    %s\n", show (p).c_str());
    }

    // 7. Präzession: Takt 2 ist gedreht
    {
        orbit::Settings t; t.corners = 3; t.bars = 2; t.precess = 1;
        const auto h0 = orbit::hitsForBar (t, 0), h1 = orbit::hitsForBar (t, 1);
        check (h0.size() == 3 && h1.size() == 3 && h1[0].step - 16 == h0[0].step + 1, "Präzession 1: die Form dreht sich pro Takt eine Sechzehntel weiter");
    }

    // 8. Ball: wird dichter, endet im Roll, fällt auf den Grundton
    {
        const auto t32 = orbit::ballTimes32 (32, 0.6f);
        bool denser = t32.size() >= 6;
        for (size_t i = 2; i < t32.size(); ++i) denser = denser && (t32[i] - t32[i - 1]) <= (t32[i - 1] - t32[i - 2]);
        check (denser, "Ball: jeder Aufprall kommt früher (Abstände werden nie größer)");
        orbit::Settings t; t.corners = 4; t.ball = 2; t.bars = 2; t.tones = 2; t.seed = 3;
        const auto p = orbit::build (t, 7);
        int rolls = 0, last = -1; for (int i = 16; i < 32; ++i) if (p.steps[(size_t) i].on) { last = i; rolls += p.steps[(size_t) i].ratchet == 2; }
        check (rolls >= 1, "Ball endet in Zweiunddreißigstel-Rolls");
        check (last >= 0 && p.steps[(size_t) last].degree == 0, "Ball fällt auf den Grundton");
        bool firstHigh = p.steps[16].on && p.steps[16].degree > 0;
        check (firstHigh, "Ball beginnt oben");
        std::printf ("      Viereck + Ball 1 Takt: %s\n", show (p).c_str());
    }

    // 9. Kick frei: keine Ecke auf dem Beat (wenn daneben Platz ist)
    {
        orbit::Settings t; t.corners = 4; t.kickFree = true;
        const auto p = orbit::build (t, 7);
        check (! p.steps[0].on && p.steps[1].on && ! p.steps[4].on && p.steps[5].on, "Kick frei: Viereck rutscht hinter die Kicks (Offbeat-Sechzehntel)");
        t.corners = 16; check (orbit::noteCount (orbit::build (t, 7)) == 16, "Kick frei verliert nie eine Note");
    }

    std::printf (fails == 0 ? "orbit_test: alle bestanden\n" : "orbit_test: %d FEHLER\n", fails);
    return fails == 0 ? 0 : 1;
}
