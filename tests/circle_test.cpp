// KREIS im LEAD (18.12.2026): Formen auf dem Kreis = Rhythmus, Töne aus dem LEAD, Ball-Fill als ein Knopf
#include "../src/core/Circle.h"
#include <cstdio>
#include <string>
using namespace psy;

static int fails = 0;
static void check (bool ok, const char* what) { std::printf ("%s  %s\n", ok ? "OK  " : "FAIL", what); if (! ok) ++fails; }

static std::string show (const Pattern& p)
{
    std::string s;
    for (auto& st : p.steps) s += st.on ? (st.ratchet == 2 ? 'r' : 'o') : '.';
    return s;
}

int main()
{
    LeadSettings ls; ls.length = 16; ls.phrase = 16; ls.tone = ToneMode::Single; ls.staccato = 0.35f; ls.velRandom = 0.0f;

    // 1. Anschläge = Ecken
    {
        circle::Settings c; c.corners = 3;
        check (circle::onsets (c) == std::vector<int> ({ 0, 5, 10 }), "Dreieck: Anschläge 0, 5, 10");
        c.rotate = 2;
        check (circle::onsets (c) == std::vector<int> ({ 2, 7, 12 }), "Dreieck um 2 gedreht: 2, 7, 12");
        c.rotate = 0; c.corners2 = 4;
        check (circle::onsets (c) == std::vector<int> ({ 0, 4, 5, 8, 10, 12 }), "Dreieck + Viereck: beide Formen zusammen (3 gegen 4)");
        check (circle::kindAt (c, 0) == 3 && circle::kindAt (c, 5) == 1 && circle::kindAt (c, 4) == 2 && circle::kindAt (c, 1) == 0, "Anzeige: welche Form auf welchem Platz");
    }

    // 2. Pattern: jede Ecke eine Note, sonst nichts; jeder Takt gleich; gedrehte Form beginnt nicht auf der Eins
    bool exact = true, kick = true, flat = true;
    for (int corners = 1; corners <= 16; ++corners)
        for (int rot = 0; rot < 16; ++rot)
            for (int c2 : { 0, 3, 7 })
            {
                circle::Settings c; c.corners = corners; c.rotate = rot; c.corners2 = c2; c.rotate2 = 1;
                LeadSettings s = ls; s.length = 32;
                const auto p = circle::build (c, s, 7, 99u);
                const auto on = circle::onsets (c);
                for (int i = 0; i < 32; ++i)
                {
                    const bool want = std::find (on.begin(), on.end(), i % 16) != on.end();
                    exact = exact && p.steps[(size_t) i].on == want;
                    if (! p.steps[(size_t) i].on) continue;
                    kick = kick && lead::kickSafe (i, (int) std::ceil (p.steps[(size_t) i].gate - 1.0e-4f));
                    flat = flat && p.steps[(size_t) i].degree == 0;
                }
            }
    check (exact, "Alle Formen/Drehungen: Noten genau auf den Ecken, in jedem Takt gleich");
    check (kick, "Kick-Regel: keine Note läuft über den nächsten Beat");
    check (flat, "Töne = Grundton: alles bleibt auf dem Grundton (nur Rhythmus)");
    {
        circle::Settings c; c.corners = 5;
        const auto p = circle::build (c, ls, 7, 1u);
        std::printf ("      Fünfeck: %s\n", show (p).c_str());
        check (show (p) == "o..o..o..o..o...", "Fünfeck = o..o..o..o..o...");
        LeadSettings s = ls; s.length = 8;
        check (circle::build (c, s, 7, 1u).length() == 8, "8 Steps: Pattern bleibt 8 Steps lang");
    }
    {
        // Töne = Skala: erste Note Grundton, gleiche Einstellungen + Seed = gleiches Pattern, tiefste Oktave wirkt
        circle::Settings c; c.corners = 7; c.corners2 = 3; c.rotate2 = 2;
        LeadSettings s = ls; s.tone = ToneMode::Melody; s.lowestOctave = 1;
        const auto a = circle::build (c, s, 7, 5u), b = circle::build (c, s, 7, 5u);
        check (a.serialise() == b.serialise(), "Gleicher Seed = gleiches Pattern");
        check (a.steps[0].on && a.steps[0].degree == 7, "Erste Note = Grundton in der tiefsten Oktave");
    }

    // 3. Ball-Fill: letzter halber Takt, wird schneller, endet mit Roll, fällt auf den Grundton; Rest bleibt
    {
        circle::Settings c; c.corners = 4;
        LeadSettings s = ls; s.length = 32;
        auto p = circle::build (c, s, 7, 1u);
        const auto before = p;
        const int w = circle::ballFill (p, 8, 2, 7, 0);
        std::printf ("      Ball: %s\n", show (p).c_str());
        bool same = true;
        for (int i = 0; i < 24; ++i) same = same && p.steps[(size_t) i].on == before.steps[(size_t) i].on;
        check (same, "Ball-Fill: alles vor dem letzten halben Takt bleibt");
        check (w >= 3 && p.steps[24].on, "Ball-Fill: beginnt am Anfang des Bereichs, mehrere Aufpralle");
        int lastGap = 99, prev = -1; bool faster = true;
        for (int i = 24; i < 32; ++i) if (p.steps[(size_t) i].on) { if (prev >= 0) { faster = faster && i - prev <= lastGap; lastGap = i - prev; } prev = i; }
        check (faster, "Ball-Fill: Abstände werden nie größer");
        check (p.steps[31].on && p.steps[31].ratchet == 2, "Ball-Fill: endet mit Zweiunddreißigstel-Roll");
        check (p.steps[31].degree == 0, "Ball-Fill: landet auf dem Grundton");
        bool kickOk = true;
        for (int i = 24; i < 32; ++i) if (p.steps[(size_t) i].on) kickOk = kickOk && lead::kickSafe (i, (int) std::ceil (p.steps[(size_t) i].gate - 1.0e-4f));
        check (kickOk, "Ball-Fill: Kick-Regel");
        // Grundton: flach
        auto q = before;
        circle::ballFill (q, 8, 0, 7, 0);
        bool allRoot = true;
        for (int i = 24; i < 32; ++i) if (q.steps[(size_t) i].on) allRoot = allRoot && q.steps[(size_t) i].degree == 0;
        check (allRoot, "Ball-Fill mit Töne = Grundton: bleibt auf dem Grundton");
        // gesperrte Note bleibt
        auto r = before;
        r.steps[28].on = true; r.steps[28].degree = 4; r.steps[28].locked = true; r.steps[28].gate = 1.0f;
        circle::ballFill (r, 8, 2, 7, 0);
        check (r.steps[28].on && r.steps[28].locked && r.steps[28].degree == 4, "Ball-Fill: gesperrte Note bleibt");
        // lange Note davor wird gekürzt
        auto l = before;
        l.steps[20].on = true; l.steps[20].gate = 8.0f;
        circle::ballFill (l, 8, 2, 7, 0);
        check (l.steps[20].gate <= 4.0f + 1.0e-4f, "Ball-Fill: Note davor läuft nicht in den Fill");
    }

    std::printf ("%s\n", fails == 0 ? "ALLE TESTS OK" : "FEHLER");
    return fails == 0 ? 0 : 1;
}
