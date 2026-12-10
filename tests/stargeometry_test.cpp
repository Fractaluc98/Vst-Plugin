// Prüft die Geometrie-Stern-Konstruktion (src/core/StarGeometry.h) gegen das Video und die eigenen Herleitungen.
#include "core/StarGeometry.h"
#include <cstdio>
#include <map>
#include <set>
using namespace psy::stargeo;
static int fails = 0;
static void check (bool ok, const char* what) { std::printf ("%s  %s\n", ok ? "OK  " : "FEHL", what); if (! ok) ++fails; }
static bool adjacent (Hex a, Hex b)
{
    const Hex d = a - b;
    for (int e = 0; e < 12; e += 2) if (d == dir (e)) return true;
    return false;
}
int main()
{
    // 1) Umlauf 1 wie im Video: C unten, dann Db, D, Eb, E, F, F#, G, G#, A, A#, B gegen den Uhrzeigersinn
    bool t1 = true;
    for (int e = 0; e < 12; ++e) { const auto c = locate (dir (e)); t1 &= c.valid && c.turn == 1 && c.pc == e; }
    check (t1, "Umlauf 1: C Db D Eb E F F# G G# A A# B ringsum (wie im Video)");
    // 2) Wicklung: jede Zelle genau einmal, aufeinanderfolgende Zellen benachbart, Ton steigt um 1
    std::map<int, Hex> byOrder;
    int count = 0; bool uniq = true;
    for (int q = -80; q <= 80; ++q)
        for (int r = -80; r <= 80; ++r)
        {
            const auto c = locate ({ q, r });
            if (! c.valid || c.centre) continue;
            ++count;
            if (byOrder.count (c.order)) uniq = false;
            byOrder[c.order] = { q, r };
        }
    check (count == kCells && uniq, "24 Umläufe = 3600 Zellen, jede genau einmal");
    bool adj = true, rising = true;
    for (int i = 1; i < kCells; ++i)
    {
        adj &= adjacent (byOrder[i], byOrder[i - 1]);
        rising &= locate (byOrder[i]).pc == (locate (byOrder[i - 1]).pc + 1) % 12;
    }
    check (adj, "Wicklung ist lückenlos (jede Zelle grenzt an die vorige)");
    check (rising, "Wicklung steigt immer um einen Halbton (always rising)");
    int perPc[12] = {}; for (auto& kv : byOrder) ++perPc[locate (kv.second).pc];
    bool three = true; for (int x : perPc) three &= x == 300;
    check (three, "jeder der 12 Töne kommt genau 300-mal vor");
    // 3) Strahlen ab Zentrum: Schritt = e Halbtöne (12 Mutter-Sequenzen)
    bool rays = true;
    for (int e = 0; e < 12; ++e)
        for (int k = 1; k <= kTurns; ++k) rays &= locate (k * dir (e)).pc == (e * k) % 12;
    check (rays, "12 Mutter-Sequenzen: Strahl e steigt je Umlauf um e Halbtöne");
    // 4) Spiegelung = Umkehrung (Ton -> -Ton)
    bool mir = true;
    for (auto& kv : byOrder) { const auto m = locate (mirror (kv.second)); mir &= m.valid && m.pc == (12 - locate (kv.second).pc) % 12; }
    check (mir, "Spiegelachse: jede Zelle wird zur Umkehrung (x -> -x), Quinten <-> Quarten");
    // 5) Blume des Lebens: 19 Mittelpunkte auf C, alle im Stern
    bool fl = true; std::set<std::pair<int,int>> fs;
    for (auto h : flowerCentres()) { const auto c = locate (h); fl &= c.valid && c.pc == 0; fs.insert ({ h.q, h.r }); }
    check (fl && fs.size() == 19, "19 Kreise der Blume: alle Mittelpunkte sind C");
    bool vert = true;
    for (int e = 0; e < 12; ++e) vert &= locate (12 * dir (e)).pc == 0 && locate (24 * dir (e)).pc == 0;
    check (vert, "alle Ecken von Umlauf 12 und 24 sind C");
    // 6) Dreiklänge
    bool maj = true, min = true;
    for (int x = 0; x < 12; ++x)
    {
        Hex c[3]; majorTriadCells (x, c);
        maj &= pcAt (c[0]) == x && pcAt (c[1]) == (x + 4) % 12 && pcAt (c[2]) == (x + 7) % 12;
        minorTriadCells (x, c);
        min &= pcAt (c[0]) == x && pcAt (c[1]) == (x + 3) % 12 && pcAt (c[2]) == (x + 7) % 12 && locate (c[2]).valid;
    }
    check (maj, "12 Dur-Dreiklänge auf dem Quinten-Strahl (Zellen i, i+4, i+1)");
    check (min, "12 Moll-Dreiklänge auf dem Quarten-Strahl (Zellen i, i+3, i-1)");
    bool dual = true;
    for (int x = 0; x < 12; ++x)
    {
        Hex c[3]; majorTriadCells (x, c);
        std::set<int> m; for (auto h : c) m.insert (pcAt (mirror (h)));
        const int r = (12 - x + 12 - 7) % 12;   // Spiegelbild von Dur x ist Moll mit Grundton -x-7
        dual &= m == std::set<int> { r, (r + 3) % 12, (r + 7) % 12 };
    }
    check (dual, "Spiegelung macht aus jedem Dur-Dreiklang einen Moll-Dreiklang");
    // 7) Drehung um 60°: Richtung e -> e+2
    bool rot = true; for (int e = 0; e < 12; ++e) rot &= rotate60 (dir (e), 1) == dir (e + 2);
    check (rot, "Drehung um 60° verschiebt die Richtung um 2");
    // 8) fromXY/toXY
    bool xy = true;
    for (auto& kv : byOrder) { double x, y; toXY (kv.second, x, y); xy &= fromXY (x + 0.2, y - 0.3) == kv.second; }
    check (xy, "Zelle unter dem Mauszeiger wird richtig gefunden");
    // 9) Komponieren: Quinten ab Zentrum, deterministisch, im Bereich
    Settings s; s.steps = 12; s.lo = 48; s.hi = 72;
    auto a = compose ({ { { 0, 0 }, 7 } }, s), b = compose ({ { { 0, 0 }, 7 } }, s);
    bool det = a.notes.size() == 12 && a.notes.size() == b.notes.size();
    std::set<int> pcs; bool inRange = true;
    for (size_t i = 0; i < a.notes.size(); ++i) { det &= a.notes[i].pitch == b.notes[i].pitch; pcs.insert (a.notes[i].pitch % 12); inRange &= a.notes[i].pitch >= 48 && a.notes[i].pitch <= 72; }
    check (det && pcs.size() == 12 && inRange, "Quinten-Linie: 12 verschiedene Töne, reproduzierbar, im Tonbereich");
    bool fifths = true; for (size_t i = 1; i < a.notes.size(); ++i) fifths &= ((a.notes[i].pitch - a.notes[i - 1].pitch) % 12 + 12) % 12 == 7;
    check (fifths, "Quinten-Linie: jeder Schritt ist eine Quinte (Tonklasse +7)");
    s.mirror = true;
    auto m = compose ({ { { 0, 0 }, 7 } }, s);
    bool inv = m.notes.size() == 12; for (size_t i = 1; i < m.notes.size(); ++i) inv &= ((m.notes[i].pitch - m.notes[i - 1].pitch) % 12 + 12) % 12 == 5;
    check (inv, "gespiegelt: die Quinten-Linie wird zur Quarten-Linie");
    s.mirror = false; s.rhythm = Rolling;
    auto rl = compose ({ { { 0, 0 }, 1 } }, s);
    bool kickFree = true; for (auto& n : rl.notes) kickFree &= std::fmod (n.start, 1.0) > 1e-6;
    check (kickFree, "Psy-Rollen: keine Note auf der Eins eines Schlags (Platz für die Kick)");
    s.rhythm = Straight; s.combine = Together;
    auto tg = compose ({ { { 0, 0 }, 7 }, { { 0, 0 }, 5 } }, s);
    check (tg.notes.size() == 24 && tg.notes[0].start == tg.notes[1].start, "zwei Linien gleichzeitig: Zweistimmigkeit");
    auto v1 = variation (42), v2 = variation (42), v3 = variation (43);
    bool vd = v1.size() == v2.size(); for (size_t i = 0; i < v1.size() && vd; ++i) vd &= v1[i].dir == v2[i].dir && v1[i].start == v2[i].start;
    check (vd && ! v1.empty() && ! v3.empty(), "Variation: gleicher Seed = gleiches Ergebnis");
    std::printf ("Geometrie-Stern: %s (%d Fehler)\n", fails == 0 ? "alle bestanden" : "FEHLER", fails);
    return fails;
}
