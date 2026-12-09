#pragma once
// Mausrad für Auswahlfelder (Phase 5, 9.12.2026): eine Raste = genau ein Eintrag.
// Reines C++ (testbar). Ergebnis: -1 = vorheriger Eintrag (Rad nach oben), +1 = nächster Eintrag, 0 = noch nichts.
#include <cmath>

namespace psy
{
struct WheelStepper
{
    float acc = 0.0f;
    // deltaY > 0 = Rad nach oben. smooth = Trackpad/hochauflösend (viele kleine Werte), inertial = Nachlaufen (ignorieren)
    int feed (float deltaY, bool smooth, bool reversed, bool inertial = false)
    {
        if (inertial || deltaY == 0.0f) return 0;
        const float d = reversed ? -deltaY : deltaY;
        if (! smooth) { acc = 0.0f; return d > 0.0f ? -1 : 1; }    // normales Rad: jede Raste = ein Eintrag, egal wie groß der Wert ist
        if ((acc > 0.0f) != (d > 0.0f)) acc = 0.0f;                 // Richtungswechsel verwirft den Rest
        acc += d;
        if (std::fabs (acc) < kSmoothThreshold) return 0;
        const int s = acc > 0.0f ? -1 : 1;
        acc = 0.0f;                                                 // ein Schritt pro Schwelle, nie mehrere auf einmal
        return s;
    }
    static constexpr float kSmoothThreshold = 0.3f;
};
}
