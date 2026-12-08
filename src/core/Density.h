#pragma once
// Phase 11: globaler Dichte-Regler und reproduzierbarer Zufall (Prinzip aus Stochas, eigene Umsetzung).
// Zufall ohne Zustand: die Zahl hängt nur von (Seed, Position, Zweck) ab. Dadurch klingt jeder Durchlauf
// an derselben Song-Position gleich (Bounce, Loop, Sprung), und Export und Live entscheiden gleich.
#include <cstdint>
#include <cmath>

namespace psy::density
{
inline uint64_t mix (uint64_t x)
{
    x += 0x9e3779b97f4a7c15ull;
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ull;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebull;
    return x ^ (x >> 31);
}
// 0..1, nur abhängig von Seed, Position-Slot und Zweck
inline double rand01 (uint32_t seed, int64_t slot, uint32_t purpose)
{
    const uint64_t h = mix (mix ((uint64_t) seed * 0x100000001b3ull ^ (uint64_t) slot) ^ ((uint64_t) purpose << 32));
    return (double) (h >> 11) * (1.0 / 9007199254740992.0);
}
// Position in Beats -> Slot (1/96 Beat); gleiche Zeit = gleicher Slot (Akkordtöne bleiben zusammen)
inline int64_t slotOf (double beat) { return (int64_t) std::llround (beat * 96.0); }

constexpr uint32_t kDensitySeed = 0x46524b44u;   // fest: Dichte entscheidet überall gleich
constexpr uint32_t kPurposeThin = 1;

// Dichte 1 = alles spielt (wie bisher), 0 = nichts. Eine Note zur Zeit 'beat' bleibt, wenn der Zufall darunter liegt.
inline bool keeps (double density, double beat)
{
    if (density >= 0.999) return true;
    if (density <= 0.001) return false;
    return rand01 (kDensitySeed, slotOf (beat), kPurposeThin) < density;
}
} // namespace psy::density
