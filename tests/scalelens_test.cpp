// Akkordfolge halb/doppelt so schnell: exakte Längen-Codes, sonst unverändert
#include "core/Harmony.h"
#include <cassert>
#include <cstdio>
using namespace psy;
int main()
{
    std::vector<Chord> p (4);
    p[0].len = 2; p[1].len = 3; p[2].len = 0; p[3].len = 7;   // 1 Takt, 2 Takte, Standard (= 1 Takt), 1½ Takte
    auto q = p;
    assert (harmony::scaleLens (q, 0.5, 4.0));
    assert (q[0].len == 1 && q[1].len == 2 && q[2].len == 1 && q[3].len == 6);   // ½, 1, ½, ¾
    assert (harmony::scaleLens (q, 2.0, 4.0));
    assert (q[0].len == 2 && q[1].len == 3 && q[2].len == 2 && q[3].len == 7);   // zurück (Standard wird zu „1 Takt“)
    auto r = p; r[0].len = 5;   // ¼ Takt lässt sich nicht halbieren
    assert (! harmony::scaleLens (r, 0.5, 4.0));
    assert (r[0].len == 5 && r[1].len == 3 && r[3].len == 7);   // unverändert
    auto d = p; d[1].len = 4;   // 4 Takte lassen sich nicht verdoppeln
    assert (! harmony::scaleLens (d, 2.0, 4.0) && d[1].len == 4);
    std::printf ("scalelens ok\n");
}
