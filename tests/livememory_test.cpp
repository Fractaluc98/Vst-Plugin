// LIVE-MEMORY (26.12.2026): die letzten Takte des Gespielten als Clip
#include "../src/core/LiveMemory.h"
#include <cstdio>
using namespace psy;

static int fails = 0;
static void check (bool ok, const char* what) { std::printf ("%s  %s\n", ok ? "OK  " : "FAIL", what); if (! ok) ++fails; }

int main()
{
    // 1. 40 Takte 16tel spielen, die letzten 8 Takte holen: genau 8 * 16 Noten, beginnend bei 0, nichts ragt über das Ende
    {
        livememory::Ring r;
        for (int i = 0; i < 40 * 16; ++i) { const double b = 0.25 * i; r.noteOn (b, 60 + (i % 12), 0.8f); r.noteOff (b + 0.2, 60 + (i % 12)); }
        const double now = 160.0;
        const auto sp = livememory::lastBars (now, 0.0, 8);
        const auto w = r.window (sp.from, sp.to, now);
        bool inside = true; for (auto& n : w) if (n.start < 0.0 || n.start + n.length > 32.0 + 1.0e-6) inside = false;
        check (sp.from == 128.0 && sp.to == 160.0 && w.size() == 128 && inside && w.front().start == 0.0, "Letzte 8 Takte: genau 128 Sechzehntel, Clip beginnt auf der Eins, nichts ragt hinaus");
        const auto w2 = r.window (livememory::lastBars (now, 0.0, 2).from, 160.0, now);
        check (w2.size() == 32, "Letzte 2 Takte: 32 Noten – zehn Minuten spielen ergibt trotzdem nur den gewaehlten Ausschnitt");
    }
    // 2. Taktlinien: mitten im Takt endet das Fenster an der letzten Taktlinie; fast fertiger Takt zählt mit; Anker verschoben
    {
        const auto a = livememory::lastBars (41.0, 0.0, 4), b = livememory::lastBars (43.5, 0.0, 4), c = livememory::lastBars (41.0, 1.5, 2);
        check (a.to == 40.0 && a.from == 24.0, "Mitten im Takt: Fenster endet an der letzten Taktlinie");
        check (b.to == 44.0 && b.from == 28.0, "Takt zu drei Vierteln gespielt: er zaehlt mit");
        check (c.to == 37.5 && c.from == 29.5, "Taktlinie liegt dort, wo der Song sie hat (Anker), nicht bei Null");
    }
    // 3. Ring läuft über: nur die neuesten Noten bleiben, nichts stürzt ab, offene Noten bleiben richtig
    {
        livememory::Ring r;
        for (int i = 0; i < livememory::capacity * 3; ++i) { r.noteOn (0.25 * i, 48 + (i % 24), 0.7f); r.noteOff (0.25 * i + 0.1, 48 + (i % 24)); }
        const double now = 0.25 * livememory::capacity * 3;
        const auto all = r.window (0.0, now + 1.0, now);
        check (r.count == livememory::capacity && (int) all.size() == livememory::capacity && r.firstBeat() == 0.25 * livememory::capacity * 2, "Ring voll: die aeltesten Noten fallen weg, die neuesten 4096 bleiben");
    }
    // 4. gehaltene Note ohne Note-Off endet bei „jetzt“; dieselbe Taste zweimal = zwei Noten; Note über das Fensterende wird gekürzt
    {
        livememory::Ring r;
        r.noteOn (1.0, 60, 0.9f);
        r.noteOn (2.0, 60, 0.9f);
        r.noteOn (3.5, 64, 0.5f); r.noteOff (9.0, 64);
        const auto w = r.window (0.0, 4.0, 3.0);
        check (w.size() == 3 && std::abs (w[0].length - 1.0) < 1.0e-9 && std::abs (w[1].length - 1.0) < 1.0e-9 && std::abs (w[2].length - 0.5) < 1.0e-9,
               "Gehaltene Note endet bei jetzt, neu angeschlagene Taste beendet die alte, lange Note wird am Clip-Ende gekuerzt");
        r.clear();
        check (r.window (0.0, 100.0, 50.0).empty(), "Leeren: nichts mehr im Speicher");
    }
    std::printf ("%s\n", fails == 0 ? "ALLE TESTS OK" : "FEHLER");
    return fails == 0 ? 0 : 1;
}
