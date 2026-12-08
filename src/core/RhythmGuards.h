#pragma once
// Rhythmus-Schutz nach dem Würfeln (der Würfel-Algorithmus selbst bleibt unverändert):
//  - rollingGuard: Bass-Stil „Rolling (K-B-B-B)“ bleibt beim Würfeln immer Kick-Bass-Bass-Bass
//    (Kick-Platz frei, drei Sechzehntel danach, keine langen Noten). Töne kommen aus dem Würfel-Ergebnis.
//  - noteCount: Schnelle Melodie „Notenanzahl“: 100 % = jeder Sechzehntel belegt, weniger = gezielt ausgedünnt.
#include "Pattern.h"
#include <algorithm>
#include <vector>
#include <cstdint>

namespace psy::guards
{
// stepsPerBeat = 4 (1/16-Raster). Gesperrte Steps bleiben wie sie sind.
inline void rollingGuard (Pattern& p)
{
    const int len = p.length();
    if (len < 4) return;
    int carry = 0;   // Tonstufe für neu gesetzte Noten: letzte Note davor (am Anfang die erste Note des Patterns)
    for (auto& st : p.steps) if (st.on) { carry = st.degree; break; }
    for (int b = 0; b * 4 < len; ++b)
    {
        // eine Note auf dem Kick-Platz gibt ihren Ton an die erste Bass-Note weiter
        auto& kick = p.steps[(size_t) (b * 4)];
        if (kick.on && ! kick.locked) { carry = kick.degree; kick = Step {}; }
        for (int k = 1; k < 4 && b * 4 + k < len; ++k)
        {
            auto& st = p.steps[(size_t) (b * 4 + k)];
            if (st.locked) { if (st.on) carry = st.degree; continue; }
            if (! st.on)
            {
                Step n;
                n.on = true; n.degree = carry; n.velocity = 0.9f; n.gate = 1.0f; n.ratchet = 1;
                st = n;
            }
            if (! st.legato) st.gate = std::min (st.gate, 1.0f);   // keine lange Note (Glide bleibt Glide)
            carry = st.degree;
        }
    }
}

// Notenanzahl 0..1: 0 = Auto (so wie gewürfelt), sonst Anteil belegter Sechzehntel (1 = alle).
// Weglassen: zuerst die schwächsten Positionen (4. Sechzehntel, dann 2., dann 3.), Zählzeiten bleiben zuletzt.
// Auffüllen: leere Steps bekommen den Ton der vorigen Note (wie Psy-Galopp), Länge 1 Step.
inline void noteCount (Pattern& p, float amount, uint32_t seed)
{
    const int len = p.length();
    if (len <= 0 || amount <= 0.001f) return;
    const int target = std::clamp ((int) std::lround (amount * (float) len), 1, len);
    auto weight = [] (int i) { const int k = i % 4; return k == 0 ? 3 : k == 2 ? 2 : k == 1 ? 1 : 0; };
    auto hash = [seed] (int i) { uint32_t h = seed ^ (uint32_t) (i * 2654435761u); h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; return h; };
    std::vector<int> order (len);
    for (int i = 0; i < len; ++i) order[(size_t) i] = i;
    int count = 0;
    for (auto& st : p.steps) count += st.on ? 1 : 0;
    if (count > target)
    {
        // schwächste zuerst entfernen
        std::sort (order.begin(), order.end(), [&] (int a, int b) { return weight (a) != weight (b) ? weight (a) < weight (b) : hash (a) < hash (b); });
        for (int i : order)
        {
            if (count <= target) break;
            auto& st = p.steps[(size_t) i];
            if (! st.on || st.locked || i == 0) continue;
            st = Step {};
            --count;
        }
    }
    else if (count < target)
    {
        // stärkste leere Positionen zuerst füllen
        std::sort (order.begin(), order.end(), [&] (int a, int b) { return weight (a) != weight (b) ? weight (a) > weight (b) : hash (a) < hash (b); });
        for (int i : order)
        {
            if (count >= target) break;
            auto& st = p.steps[(size_t) i];
            if (st.on || st.locked) continue;
            int prev = -1;
            for (int d = 1; d <= len; ++d) { const int j = ((i - d) % len + len) % len; if (p.steps[(size_t) j].on) { prev = j; break; } }
            Step n;
            n.on = true;
            n.degree = prev >= 0 ? p.steps[(size_t) prev].degree : 0;
            n.velocity = prev >= 0 ? p.steps[(size_t) prev].velocity * 0.9f : 0.8f;
            n.gate = 0.8f;
            st = n;
            ++count;
        }
    }
    // keine Note darf in die nächste hineinragen (sonst klingt es nicht nach einzelnen Sechzehnteln)
    for (int i = 0; i < len; ++i)
    {
        auto& st = p.steps[(size_t) i];
        if (st.on && ! st.legato) st.gate = std::min (st.gate, (float) p.distanceToNextNote (i));
    }
}
} // namespace psy::guards
