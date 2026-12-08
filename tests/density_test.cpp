// Phase 11: globale Dichte und zustandsloser Zufall
#include "core/Density.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>
using namespace psy::density;
int main()
{
    // Standard 1.0: jede Note bleibt (bisheriger Klang)
    for (int i = 0; i < 10000; ++i) assert (keeps (1.0, i * 0.25));
    // gleiche Position = gleiche Entscheidung (Akkordtöne, Live = Export, jeder Durchlauf)
    for (int i = 0; i < 2000; ++i) assert (keeps (0.5, i * 0.25) == keeps (0.5, i * 0.25 + 1e-6));
    // Anteil ungefähr wie eingestellt, und monoton: was bei 0.3 spielt, spielt auch bei 0.7
    for (double d : { 0.25, 0.5, 0.75 })
    {
        int kept = 0;
        for (int i = 0; i < 20000; ++i) kept += keeps (d, i * 0.25) ? 1 : 0;
        const double frac = kept / 20000.0;
        assert (std::abs (frac - d) < 0.02);
    }
    for (int i = 0; i < 5000; ++i) if (keeps (0.3, i * 0.25)) assert (keeps (0.7, i * 0.25));
    for (int i = 0; i < 1000; ++i) assert (! keeps (0.0, i * 0.25));
    // rand01 im Bereich, Zweck trennt die Zahlen
    int same = 0;
    for (int i = 0; i < 1000; ++i) { const double a = rand01 (1, i, 1), b = rand01 (1, i, 2); assert (a >= 0 && a < 1); same += a == b; }
    assert (same == 0);
    std::printf ("density: ok\n");
}
