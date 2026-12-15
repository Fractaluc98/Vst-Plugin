#pragma once
// Zufalls-Notenlänge wie der MIDI-Modifier in Cubase (15.12.):
//  - Bereich Min..Max in Ticks (480 Ticks = eine Viertel, also 120 Ticks = eine Sechzehntel), je -120 .. +120.
//  - Wirkt immer auf die Grundlage (die Längen vor dem ersten Random), nicht aufeinander gestapelt.
//  - Groove an: nicht rein zufällig, sondern nach Position gewichtet – Noten auf dem Beat eher lang (Richtung Max),
//    auf der Achtel dazwischen mittel, die Sechzehntel dazwischen eher kurz (Richtung Min). Dazu etwas Streuung.
//  - Eine Note wird nie länger als bis zur nächsten Note (keine Überlappung, kein Glide aus Versehen),
//    Glide-Noten (legato) bleiben unverändert.
#include "Pattern.h"
#include <algorithm>
#include <random>
#include <set>

namespace psy::lengroove
{
inline constexpr int ticksPerQuarter = 480;

// Gewicht 0..1 (0 = Richtung Min, 1 = Richtung Max) für einen Step innerhalb des Beats
inline float positionWeight (int posInBeat, int stepsPerBeat)
{
    if (posInBeat == 0) return 0.80f;                                              // Zählzeit
    if (stepsPerBeat % 2 == 0 && posInBeat == stepsPerBeat / 2) return 0.55f;     // Achtel dazwischen
    return 0.22f;                                                                  // Sechzehntel dazwischen
}

// base: Grundlage (gleiche Länge wie p). sel leer = alle Noten. Rückgabe: Anzahl geänderter Noten.
inline int apply (Pattern& p, const Pattern& base, int minTicks, int maxTicks, bool groove,
                  int stepsPerBeat, double stepBeats, uint32_t seed, const std::set<int>& sel = {})
{
    if (minTicks > maxTicks) std::swap (minTicks, maxTicks);
    minTicks = std::clamp (minTicks, -120, 120);
    maxTicks = std::clamp (maxTicks, -120, 120);
    stepsPerBeat = std::max (1, stepsPerBeat);
    const double ticksPerStep = std::max (1.0, (double) ticksPerQuarter * stepBeats);
    std::mt19937 r (seed);
    std::uniform_real_distribution<float> uni (0.0f, 1.0f);
    int count = 0;
    for (int i = 0; i < p.length(); ++i)
    {
        const float u = uni (r);   // immer ziehen: gleiche Seeds -> gleiche Werte pro Position
        auto& st = p.steps[(size_t) i];
        if (! st.on || st.legato) continue;
        if (! sel.empty() && sel.count (i) == 0) continue;
        const bool hasBase = i < base.length() && base.steps[(size_t) i].on;
        const float g0 = hasBase ? base.steps[(size_t) i].gate : st.gate;
        float t = u;
        if (groove) t = std::clamp (positionWeight (i % stepsPerBeat, stepsPerBeat) + (u - 0.5f) * 0.5f, 0.0f, 1.0f);
        const double ticks = (double) minTicks + (double) t * (double) (maxTicks - minTicks);
        float g = (float) ((double) g0 + ticks / ticksPerStep);
        const float room = (float) p.distanceToNextNote (i) - 0.05f;   // nie in die nächste Note hinein
        g = std::clamp (g, 0.1f, std::max (0.1f, room));
        st.gate = g;
        ++count;
    }
    return count;
}
} // namespace psy::lengroove
