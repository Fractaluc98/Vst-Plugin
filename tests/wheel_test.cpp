// Mausrad-Logik (Phase 5): eine Raste = ein Eintrag; Trackpad sammelt; Nachlaufen ignoriert; Richtungswechsel verwirft Rest.
#include "core/WheelLogic.h"
#include <cassert>
#include <cstdio>
using namespace psy;
int main()
{
    WheelStepper w;
    assert (w.feed (0.1f, false, false) == -1 && w.feed (-0.1f, false, false) == 1);   // Rad hoch = zurück, runter = weiter
    assert (w.feed (5.0f, false, false) == -1);                                          // große Werte springen nicht über mehrere Einträge
    assert (w.feed (0.1f, false, true) == 1);                                            // natürliche Richtung umgekehrt
    int total = 0; for (int i = 0; i < 20; ++i) total += w.feed (-0.02f, true, false);    // Trackpad: 20 x 0,02 = 0,4 -> genau 1 Schritt
    assert (total == 1);
    assert (w.feed (-0.5f, true, false, true) == 0);                                      // Nachlaufen (inertial) ignoriert
    WheelStepper v;
    assert (v.feed (-0.29f, true, false) == 0 && v.feed (0.2f, true, false) == 0);        // Richtungswechsel verwirft den Rest
    assert (w.feed (0.0f, false, false) == 0);
    std::printf ("wheel: ok\n");
}
