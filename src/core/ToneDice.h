#pragma once
// 26.12.2026: TON-WÜRFEL – würfelt nur die Tonhöhen, der Rhythmus bleibt. Drei Arten:
//   Skala      – einige Noten wandern ein paar Stufen in der Skala
//   Oktaven    – einige Noten springen eine Oktave (gleicher Ton, andere Lage)
//   Halbtöne   – einige Noten rücken einen Halbton (Reibung, typisch Hitech)
// Vorher änderte „Nur Töne“ im LEAD nichts, wenn der Tonvorrat „Grundton“ war – dieser Würfel ändert immer mindestens eine Note.
// Reines C++ ohne JUCE, Test: tests/tonedice_test.cpp.
#include "Pattern.h"
#include <algorithm>
#include <cstdint>
#include <vector>

namespace psy::tonedice
{
enum Mode { Scale = 0, Octaves, Semitones, numModes };
inline const char* modeName (int m)
{
    static const char* n[] = { "Skala", "Nur Oktaven", "Nur Halbtöne" };
    return n[(size_t) std::clamp (m, 0, (int) numModes - 1)];
}
inline uint32_t hash (uint32_t v) { v ^= v >> 16; v *= 0x7feb352du; v ^= v >> 15; v *= 0x846ca68bu; v ^= v >> 16; return v; }
inline float unit (uint32_t seed, uint32_t i) { return (float) (hash (seed * 0x9e3779b9u + i * 0x85ebca6bu + 0x51ed27u) >> 8) / 16777216.0f; }

// amount 0..1: wie viele der freien Noten sich ändern (mindestens eine). lowest/range: erlaubter Bereich in Stufen,
// n = Töne der Skala pro Oktave. Gesperrte Noten und der Rhythmus bleiben unberührt.
inline Pattern roll (Pattern p, int mode, float amount, int lowest, int range, int n, uint32_t seed, int* changedOut = nullptr)
{
    std::vector<int> free;
    for (int i = 0; i < p.length(); ++i) if (p.steps[(size_t) i].on && ! p.steps[(size_t) i].locked) free.push_back (i);
    if (changedOut != nullptr) *changedOut = 0;
    if (free.empty() || n <= 0) return p;
    const int want = std::clamp ((int) std::lround (std::clamp (amount, 0.0f, 1.0f) * (float) free.size()), 1, (int) free.size());
    // Auswahl ohne Bibliotheks-Zufall (gleich auf allen Plattformen): nach Hash sortieren, die ersten „want“ nehmen
    std::vector<std::pair<uint32_t, int>> order;
    for (size_t k = 0; k < free.size(); ++k) order.push_back ({ hash (seed + (uint32_t) free[k] * 2654435761u), free[k] });
    std::sort (order.begin(), order.end());
    const int hi = lowest + std::max (range, mode == Octaves ? n : 1);   // Oktaven brauchen mindestens eine Oktave Platz
    int changed = 0;
    for (int k = 0; k < want; ++k)
    {
        auto& s = p.steps[(size_t) order[(size_t) k].second];
        const uint32_t id = (uint32_t) order[(size_t) k].second;
        const bool up = unit (seed + 11u, id) < 0.5f;
        if (mode == Octaves)
        {
            int d = s.degree + (up ? n : -n);
            if (d > hi || d < lowest) d = s.degree + (up ? -n : n);     // andere Richtung, wenn es nicht passt
            if (d > hi || d < lowest) d = s.degree + n;                  // sehr enger Bereich: eine Oktave hoch ist immer erlaubt
            s.degree = d;
        }
        else if (mode == Semitones)
        {
            s.chroma = s.chroma != 0 ? 0 : (up ? 1 : -1);               // rückt einen Halbton – beim nächsten Wurf wieder zurück
        }
        else
        {
            const int maxStep = 1 + (int) std::lround (std::clamp (amount, 0.0f, 1.0f) * 3.0f);   // 1..4 Stufen
            int step = 1 + (int) (unit (seed + 23u, id) * (float) maxStep);
            step = std::clamp (step, 1, maxStep);
            int d = s.degree + (up ? step : -step);
            if (d > hi || d < lowest) d = s.degree + (up ? -step : step);
            d = std::clamp (d, lowest, hi);
            if (d == s.degree) d = s.degree < hi ? s.degree + 1 : s.degree - 1;
            s.degree = d;
            s.chroma = 0;
        }
        ++changed;
    }
    if (changedOut != nullptr) *changedOut = changed;
    return p;
}
}
