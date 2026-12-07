// Mutter-Skalen: jede Struktur liefert ihre Töne; Strict verändert nichts, Constrain verschiebt nie,
// Grundton und prägendes Intervall bleiben geschützt, Hybrid setzt fremde Töne nur auf leichte Zählzeiten.
#include "core/Muster.h"
#include "core/Journey.h"
#include <cassert>
#include <iostream>
#include <set>
using namespace psy;
static std::set<int> pcs (const std::vector<int>& v) { std::set<int> s; for (int n : v) s.insert (posMod (n - 60, 12)); return s; }
int main()
{
    Key cMinor; cMinor.root = 0; cMinor.scale = scaleIndexByName ("Moll (Aeolisch)");
    MusterSettings m; m.muster = Muster::Stern; m.octaves = 1;
    const std::vector<std::set<int>> expect {
        { 0 }, { 0,1,2,3,4,5,6,7,8,9,10,11 }, { 0,2,4,6,8,10 }, { 0,3,6,9 }, { 0,4,8 },
        { 0,1,2,3,4,5,6,7,8,9,10,11 }, { 0,6 }, { 0,1,2,3,4,5,6,7,8,9,10,11 } };
    for (int ray = 0; ray < 8; ++ray)
        for (bool pole : { true, false })
        {
            m.ray = ray; m.positivePole = pole;
            // Strict: genau die Struktur
            m.scaleMode = (int) ScaleMode::Strict;
            const auto strict = musterSequence (60, m, cMinor);
            auto want = expect[(size_t) ray];
            if (! pole) { std::set<int> w; for (int p : want) w.insert (posMod (-p, 12)); want = w; }
            assert (pcs (strict) == want);
            // Constrain: Teilmenge der Struktur (nichts verschoben) + geschützt: Grundton und erster Schritt
            m.scaleMode = (int) ScaleMode::Constrain;
            const auto con = musterSequence (60, m, cMinor);
            const auto cp = pcs (con);
            const int firstStep = posMod (pole ? ray : -ray, 12);
            assert (cp.count (0) && cp.count (firstStep));
            if (cp.size() >= 2 && strict.size() >= 2)
                for (int p : cp) assert (want.count (p) || cMinor.isInScale (60 + p));
            for (int n : con) assert (cMinor.isInScale (n) || n == 60 || posMod (n - 60, 12) == firstStep);
            // Hybrid: fremde Töne nur auf ungeraden (leichten) Positionen, Grundton/erster Schritt ausgenommen
            m.scaleMode = (int) ScaleMode::Hybrid;
            const auto hy = musterSequence (60, m, cMinor);
            for (size_t i = 0; i < hy.size(); ++i)
                if (! cMinor.isInScale (hy[i]) && hy[i] != 60 && posMod (hy[i] - 60, 12) != firstStep) assert (i % 2 == 1);
        }
    // konkret: Ganzton auf C, Strict
    m.ray = 2; m.positivePole = true; m.scaleMode = 0;
    assert ((musterSequence (60, m, cMinor) == std::vector<int> { 60, 62, 64, 66, 68, 70 }));
    m.ray = 6; assert ((musterSequence (60, m, cMinor) == std::vector<int> { 60, 66 }));
    m.ray = 3; assert ((musterSequence (60, m, cMinor) == std::vector<int> { 60, 63, 66, 69 }));
    m.ray = 4; assert ((musterSequence (60, m, cMinor) == std::vector<int> { 60, 64, 68 }));
    // Constrain Ganzton in c-Moll: C D Ab Bb bleiben (in der Skala), E und F# fallen weg – nichts verschoben
    m.ray = 2; m.scaleMode = 1;
    assert ((musterSequence (60, m, cMinor) == std::vector<int> { 60, 62, 68, 70 }));
    // Hybrid: E und F# bleiben als Akzent nach ihrem Skalen-Nachbarn
    m.scaleMode = 2;
    assert ((musterSequence (60, m, cMinor) == std::vector<int> { 60, 62, 63, 64, 65, 66, 68, 70 }));
    // Stern-Reise: Strict = unverändert chromatisch, Constrain verschiebt nie
    journey::Settings js; js.scaleMode = 0;
    const auto raw = journey::build (60, js, cMinor);
    js.scaleMode = 1;
    const auto con = journey::build (60, js, cMinor);
    assert (raw.size() == con.size());
    for (size_t i = 0; i < raw.size(); ++i)
        for (int n : con[i].notes) assert (std::find (raw[i].notes.begin(), raw[i].notes.end(), n) != raw[i].notes.end());
    std::cout << "scale modes ok\n";
}
