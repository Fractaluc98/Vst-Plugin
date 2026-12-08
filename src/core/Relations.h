#pragma once
// Beziehungs-Engine (Stufe 1): wie Bass, Lead, Kick, Akkorde und Energie zusammenhängen.
// Alles ist standardmäßig aus; aus = Ausgabe unverändert. Plattformunabhängig und getestet (tests/relations_test.cpp).
#include <cmath>
#include <vector>
#include <algorithm>

namespace psy::relations
{
// ---------------- Kick-Raster (intern, keine Audio-Analyse) ----------------
// Reihenfolge nicht ändern (gespeicherte Projekte) – neue Einträge nur hinten anhängen
enum KickGrid { KickFour = 0, KickHalf, KickBreak };
inline const std::vector<const char*>& kickGridNames()
{
    static const std::vector<const char*> n = { "4/4 (jeder Schlag)", "Halftime (Schlag 1 und 3)", "Breakbeat (1, 2+, 3+)" };
    return n;
}
enum KickRule { KickRuleOff = 0, KickAvoid, KickOnly };
inline const std::vector<const char*>& kickRuleNames()
{
    static const std::vector<const char*> n = { "Aus", "Bass nie auf der Kick", "Bass nur auf der Kick" };
    return n;
}
// Liegt 'beat' (in Vierteln) auf einer Kick? Toleranz 1/32 Beat.
inline bool isKick (double beat, int grid)
{
    const double tol = 1.0 / 32.0;
    const double inBar = beat - 4.0 * std::floor (beat / 4.0);
    auto near = [&] (double x) { return std::abs (inBar - x) < tol || std::abs (inBar - x - 4.0) < tol; };
    switch (grid)
    {
        case KickHalf:  return near (0.0) || near (2.0);
        case KickBreak: return near (0.0) || near (1.5) || near (2.5);
        default:        return std::abs (beat - std::round (beat)) < tol;
    }
}
// Darf eine Bassnote an 'beat' klingen?
inline bool bassAllowed (double beat, int rule, int grid)
{
    if (rule == KickAvoid) return ! isKick (beat, grid);
    if (rule == KickOnly)  return isKick (beat, grid);
    return true;
}

// ---------------- Energieverlauf über N Takte ----------------
enum EnergyShape { EnergyOff = 0, EnergyBuild, EnergyDrop, EnergyWave, EnergyBreakdown };
inline const std::vector<const char*>& energyNames()
{
    static const std::vector<const char*> n = { "Aus", "Aufbau", "Drop (voll, dann ruhiger)", "Welle", "Breakdown (Mitte leer)" };
    return n;
}
inline const std::vector<const char*>& energyBarsNames()
{
    static const std::vector<const char*> n = { "8 Takte", "16 Takte", "32 Takte" };
    return n;
}
inline double energyBars (int idx) { return idx <= 0 ? 8.0 : idx == 1 ? 16.0 : 32.0; }
// Energie 0..1 an der Song-Position 'beat'; der Verlauf wiederholt sich alle 'bars' Takte
inline double energyAt (int shape, double beat, double bars)
{
    if (shape == EnergyOff) return 1.0;
    const double len = std::max (4.0, bars * 4.0);
    const double p = (beat - len * std::floor (beat / len)) / len;   // 0..1
    switch (shape)
    {
        case EnergyBuild:     return 0.15 + 0.85 * p;
        case EnergyDrop:      return p < 0.5 ? 1.0 : 1.0 - 0.6 * (p - 0.5) * 2.0;
        case EnergyWave:      return 0.5 - 0.5 * std::cos (p * 2.0 * 3.14159265358979);
        case EnergyBreakdown: return (p > 0.375 && p < 0.625) ? 0.15 : 1.0;
        default:              return 1.0;
    }
}
// Wirkung der Energie (Stärke 0..1): Dichte- und Velocity-Faktor
inline double energyDensity (double e, double amount)  { return 1.0 - amount * (1.0 - (0.25 + 0.75 * e)); }
inline double energyVelocity (double e, double amount) { return 1.0 - amount * (1.0 - (0.7 + 0.3 * e)); }

// ---------------- Lead ↔ Bass (Lead-Partner zur Bassline) ----------------
enum DuoMode { DuoGaps = 0, DuoAccents, DuoFree };
inline const std::vector<const char*>& duoModeNames()
{
    static const std::vector<const char*> n = { "In die Lücken des Basses", "Auf die Bass-Akzente", "Frei (eigener Rhythmus)" };
    return n;
}
// Spielt der Lead-Step? bassOn/bassAccent: Zustand des Bass-Steps an derselben Position
inline bool duoPlays (int mode, bool leadOn, bool bassOn, bool bassAccent)
{
    if (! leadOn) return false;
    if (mode == DuoGaps)    return ! bassOn;
    if (mode == DuoAccents) return bassOn && bassAccent;
    return true;
}

// ---------------- Bass ↔ Akkorde ----------------
// Skalenstufe (relativ zur Tonika, -3..+3), deren Ton dem Akkord-Grundton (Tonklasse) am nächsten liegt
template <typename KeyT>
inline int degreeForRoot (const KeyT& key, int rootPc)
{
    const int n = key.size();
    int best = 0, bestDist = 99;
    for (int d = -(n / 2); d <= n / 2; ++d)
    {
        const int pc = ((key.degreeToNote (d) % 12) + 12) % 12;
        int dist = std::abs (pc - ((rootPc % 12) + 12) % 12);
        dist = std::min (dist, 12 - dist);
        if (dist < bestDist || (dist == bestDist && std::abs (d) < std::abs (best))) { bestDist = dist; best = d; }
    }
    return best;
}
} // namespace psy::relations
