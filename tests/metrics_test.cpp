// Messwerkzeug: Kennzahlen an bekannten Beispielen prüfen
#include "../tools/Metrics.h"
#include <cassert>
#include <cstdio>
using namespace metrics;
int main()
{
    psy::Key key;                 // Fis (Standard), Skala 0
    std::vector<Note> loop;       // 4 Takte, jeder Takt gleich: Grundton auf jedem Viertel
    for (int b = 0; b < 16; ++b) loop.push_back ({ b * 1.0, 0.5, key.degreeToNote (14), 100 });
    auto r = analyse (loop, key, 4);
    assert (r.notes == 16 && r.inScale == 1.0 && r.overlapSame == 0.0 && r.maxPoly == 1);
    assert (r.rhythmDistinct == 0.25 && r.barChange == 0.0 && r.ioiEntropy == 0.0 && r.tension == 0.0);
    // eine Note außerhalb der Skala und eine überlappende gleiche Note
    auto bad = loop;
    bad.push_back ({ 0.25, 1.0, key.degreeToNote (14), 90 });
    bad.push_back ({ 2.0, 0.25, key.degreeToNote (14) + 1, 90 });
    r = analyse (bad, key, 4);
    assert (r.inScale < 1.0 && r.overlapSame > 0.0 && r.editEffort > 0.0);
    // Abstand: gleich = 0, verschieden > 0
    assert (distance (loop, loop, 4) == 0.0 && distance (loop, bad, 4) > 0.0);
    std::printf ("metrics: ok\n");
    return 0;
}
