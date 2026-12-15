#pragma once
// MIDI-Modifier wie in Cubase (15.12.): zwei Random-Slots, je Ziel (Länge oder Velocity) mit Min/Max.
//  - Länge in Ticks (480 Ticks = eine Viertel, 120 = eine Sechzehntel), Velocity in MIDI-Werten, je -120 .. +120.
//  - Wirkt auf die Ausgabe (live, Clip und Anzeige), das Pattern selbst bleibt unverändert – aus = exakt wie vorher.
//  - Groove: nicht rein zufällig, sondern nach Position gewichtet – auf dem Beat eher Max, Achtel dazwischen mittel,
//    Sechzehntel dazwischen eher Min. Dazu etwas Streuung.
//  - Reproduzierbar über den Seed (gleicher Seed = gleiche Werte), neuer Seed = neu gewürfelt.
//  - Eine Note wird nie länger als bis zur nächsten (keine Überlappung), Glide-Noten bleiben unverändert.
#include "Pattern.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace psy::lengroove
{
inline constexpr int ticksPerQuarter = 480;
enum Target { Off = 0, Length, Velocity };

struct Slot { int target = Off; int minV = 0; int maxV = 0; };

// Gewicht 0..1 (0 = Richtung Min, 1 = Richtung Max) für einen Step innerhalb des Beats
inline float positionWeight (int posInBeat, int stepsPerBeat)
{
    if (posInBeat == 0) return 0.80f;                                              // Zählzeit
    if (stepsPerBeat % 2 == 0 && posInBeat == stepsPerBeat / 2) return 0.55f;     // Achtel dazwischen
    return 0.22f;                                                                  // Sechzehntel dazwischen
}

inline float hash01 (uint32_t seed, int i, int slot)
{
    uint32_t h = seed ^ ((uint32_t) (i + 1) * 2246822519u) ^ ((uint32_t) (slot + 3) * 3266489917u);
    h ^= h >> 15; h *= 2654435761u; h ^= h >> 13; h *= 2246822519u; h ^= h >> 16;
    return (float) (h & 0xffffff) / (float) 0xffffff;
}

// fixedVel100: Velocity-Grundwert 100 (Einstellung „fest 100“), sonst die Velocity der Note
inline void apply (Pattern& p, const Slot slots[2], bool groove, int stepsPerBeat, double stepBeats, uint32_t seed, bool fixedVel100)
{
    stepsPerBeat = std::max (1, stepsPerBeat);
    const double ticksPerStep = std::max (1.0, (double) ticksPerQuarter * stepBeats);
    const Pattern src = p;
    for (int i = 0; i < p.length(); ++i)
    {
        auto& st = p.steps[(size_t) i];
        if (! st.on) continue;
        for (int k = 0; k < 2; ++k)
        {
            const auto& sl = slots[k];
            if (sl.target == Off) continue;
            int lo = std::clamp (std::min (sl.minV, sl.maxV), -120, 120), hi = std::clamp (std::max (sl.minV, sl.maxV), -120, 120);
            const float u = hash01 (seed, i, k);
            const float t = groove ? std::clamp (positionWeight (i % stepsPerBeat, stepsPerBeat) + (u - 0.5f) * 0.5f, 0.0f, 1.0f) : u;
            const double v = (double) lo + (double) t * (double) (hi - lo);
            if (sl.target == Length)
            {
                if (st.legato || src.overlapsNext (i)) continue;   // Glide / gewollte Überlappung bleibt
                const float room = (float) src.distanceToNextNote (i) - 0.05f;
                st.gate = std::clamp ((float) ((double) st.gate + v / ticksPerStep), 0.1f, std::max (0.1f, room));
            }
            else if (sl.target == Velocity)
            {
                const double base = fixedVel100 ? 100.0 : (double) st.velocity * 127.0;
                st.velocity = (float) std::clamp (std::round (base + v), 1.0, 127.0) / 127.0f;
            }
        }
    }
}

inline bool hasVelocity (const Slot slots[2]) { return slots[0].target == Velocity || slots[1].target == Velocity; }
} // namespace psy::lengroove
