// Phase 6 (Masterplan V1.1): optionale Akkord-Ebene für Stern, Torus, Geometrie, Helix und die Generator-Zentrale.
// Der Generator erzeugt seine Note wie bisher; die Ebene fügt nur Töne hinzu. Rhythmus, Tonfolge und Grundnoten
// bleiben unverändert. Aus = keine zusätzlichen Töne (bit-identische Ausgabe).
#pragma once
#include "Theory.h"
#include <cmath>
#include <vector>

namespace psy::chordlayer
{
enum Type { Triad = 0, Fifth, Sus4, Sus2, Seventh, NumTypes };
inline const std::vector<const char*>& typeNames()
{
    static const std::vector<const char*> n = { "Dreiklang (Dur/Moll aus der Skala)", "Quinte", "Sus4", "Sus2", "Septakkord" };
    return n;
}
enum Density { Every = 0, OnBeats, BarStart, NumDensities };
inline const std::vector<const char*>& densityNames()
{
    static const std::vector<const char*> n = { "Jede Note", "Nur betonte (Viertel)", "Nur Taktanfang" };
    return n;
}
inline const std::vector<const char*>& positionNames()
{
    static const std::vector<const char*> n = { "Über der Note", "Unter der Note" };
    return n;
}

struct Settings { bool on = false; int type = Triad; int density = Every; int position = 0; };

// Betonte Stelle? (Zeit in Vierteln seit Start des Spielers)
inline bool shouldLayer (const Settings& s, double beat)
{
    if (! s.on) return false;
    auto onGrid = [beat] (double grid) { const double r = std::fmod (beat, grid); return r < 1e-3 || grid - r < 1e-3; };
    switch (s.density)
    {
        case OnBeats:  return onGrid (1.0);
        case BarStart: return onGrid (4.0);
        default:       return true;
    }
}

// Zusätzliche Töne zur Note. Liegt die Note in der Skala, kommen die Akkordtöne aus der Skala (Dur/Moll passt sich an);
// sonst (chromatische Generatoren) feste Intervalle. Lage über oder unter der Note.
inline std::vector<int> addedNotes (const Key& key, int note, const Settings& s)
{
    std::vector<int> add;
    if (! s.on || note < 0 || note > 127) return add;
    const bool inScale = key.isInScale (note);
    const int d = key.nearestDegree (note);
    auto scaleUp = [&] (int steps) { return note + (key.degreeToNote (d + steps) - key.degreeToNote (d)); };
    switch (s.type)
    {
        case Fifth:   add = inScale ? std::vector<int> { scaleUp (4) } : std::vector<int> { note + 7 }; break;
        case Sus4:    add = inScale ? std::vector<int> { scaleUp (3), scaleUp (4) } : std::vector<int> { note + 5, note + 7 }; break;
        case Sus2:    add = inScale ? std::vector<int> { scaleUp (1), scaleUp (4) } : std::vector<int> { note + 2, note + 7 }; break;
        case Seventh: add = inScale ? std::vector<int> { scaleUp (2), scaleUp (4), scaleUp (6) } : std::vector<int> { note + 4, note + 7, note + 10 }; break;
        default:      add = inScale ? std::vector<int> { scaleUp (2), scaleUp (4) } : std::vector<int> { note + 4, note + 7 }; break;
    }
    if (s.position == 1) for (auto& n : add) while (n >= note) n -= 12;   // ganz unter die Note (auch bei Skalen mit weniger Tönen)
    std::vector<int> out;
    for (int n : add) if (n >= 0 && n <= 127 && n != note) out.push_back (n);
    return out;
}
} // namespace psy::chordlayer
