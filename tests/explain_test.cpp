// „Folge erklären“: Stufen, Funktionen, Stimmführung, Kadenz
#include "core/ChordScore.h"
#include <cassert>
#include <cstdio>
using namespace psy;
int main()
{
    Key k; k.root = 11; k.scale = 1;   // h-Moll
    int mask = 0; for (int s : k.steps()) mask |= 1 << posMod (k.root + s, 12);
    std::vector<Chord> p (4); p[0].root = 11; p[0].minor = true; p[1].root = 9; p[2].root = 2; p[3].root = 7;
    const auto e = chordscore::explain (p, mask, k.root);
    for (auto& l : e.lines) std::printf ("%s\n", l.c_str());
    assert (chordscore::roman (p[0], 11) == "i" && chordscore::roman (p[1], 11) == "bVII" && chordscore::roman (p[2], 11) == "bIII" && chordscore::roman (p[3], 11) == "bVI");
    assert (e.lines.size() == 6 && ! e.hasDominant && ! e.cadenceToTonic && e.outOfKey == 0);
    // Dur-Kadenz C F G C in C-Dur
    Key c; c.root = 0; c.scale = 0; int cm = 0; for (int s : c.steps()) cm |= 1 << posMod (c.root + s, 12);
    std::vector<Chord> q (4); q[0].root = 0; q[1].root = 5; q[2].root = 7; q[3].root = 0;
    const auto f = chordscore::explain (q, cm, 0);
    assert (f.hasDominant && f.cadenceToTonic);
    assert (chordscore::explain ({}, cm, 0).lines.empty());
    std::printf ("explain ok\n");
}
