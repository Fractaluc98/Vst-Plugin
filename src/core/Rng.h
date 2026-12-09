#pragma once
// Plattformfester, zustandsloser Zufall für alle NEUEN Funktionen (Phase 0.5, Entwicklungsplan Abschnitt 7).
// - Jede Zahl hängt nur von (Seed, Zweck, Position, Versuch) ab: unabhängig von der Reihenfolge der Würfe,
//   gleich live und im Export, gleich auf Windows (MSVC) und Mac (libc++).
// - Keine std::*_distribution (deren Umrechnung ist je Compiler-Bibliothek verschieden); alle Umrechnungen
//   sind hier selbst definiert und nur mit Ganzzahl-Arithmetik bzw. exakt darstellbaren Gleitkommawerten.
// - Bestehender Code (74 Stellen mit std::*_distribution) wird davon NICHT berührt.
#include "Density.h"
#include <cstddef>
#include <cstdint>

namespace psy::rng
{
// Zwecke als feste Zahlen (neue nur hinten anhängen, nie umnummerieren: sonst ändern sich alte Ergebnisse)
enum Purpose : uint32_t
{
    PTest = 0,
    PMelodyPick = 1,      // Kandidatenwahl der Melody Engine
    PMutatePitch = 2,
    PMutateRhythm = 3,
    PMutateSelect = 4,    // welche Entscheidungen bei einer Mutation neu gewürfelt werden
    PVariantSeed = 5,     // Seed einer neuen Variante aus Eltern-Seed
    POrnament = 6
};

struct Key
{
    uint64_t seed = 1;
    uint32_t purpose = PTest;
    int64_t position = 0;   // z. B. Ticks oder Noten-Index
    uint32_t attempt = 0;   // mehrere Würfe an derselben Stelle
};

// 64-Bit-Hash des Schlüssels (splitmix-Kette aus Density.h)
inline uint64_t hash (const Key& k)
{
    using psy::density::mix;
    uint64_t h = mix (k.seed ^ 0x6a09e667f3bcc909ull);
    h = mix (h ^ ((uint64_t) k.purpose * 0x9e3779b97f4a7c15ull));
    h = mix (h ^ (uint64_t) k.position);
    h = mix (h ^ ((uint64_t) k.attempt * 0xbf58476d1ce4e5b9ull));
    return h;
}

// [0, 1) mit 53 Bit Auflösung (exakt darstellbar, plattformgleich)
inline double unit (const Key& k) { return (double) (hash (k) >> 11) * (1.0 / 9007199254740992.0); }

// ganze Zahl in [lo, hi] (einschließlich), ohne Modulo-Schieflage (Multiplikations-Verfahren auf 32 Bit)
inline int range (const Key& k, int lo, int hi)
{
    if (hi <= lo) return lo;
    const uint64_t span = (uint64_t) ((int64_t) hi - (int64_t) lo + 1);
    const uint64_t r = (hash (k) >> 32) * span >> 32;
    return lo + (int) r;
}

inline bool chance (const Key& k, double p) { return unit (k) < p; }

// Gewichtete Auswahl: Index i mit Wahrscheinlichkeit w[i] / Summe (negative Gewichte zählen als 0).
// Summe 0 -> Index 0 (deterministisch). Feste Summationsreihenfolge -> plattformgleich.
inline size_t weighted (const Key& k, const double* w, size_t n)
{
    if (n == 0) return 0;
    double sum = 0.0;
    for (size_t i = 0; i < n; ++i) sum += w[i] > 0.0 ? w[i] : 0.0;
    if (sum <= 0.0) return 0;
    double x = unit (k) * sum;
    for (size_t i = 0; i < n; ++i)
    {
        const double wi = w[i] > 0.0 ? w[i] : 0.0;
        if (x < wi) return i;
        x -= wi;
    }
    for (size_t i = n; i-- > 0;) if (w[i] > 0.0) return i;   // Rundungsrest: letzter gültiger
    return 0;
}

// Seed einer abgeleiteten Variante (A–D, Weiterentwickeln): reproduzierbar aus Eltern-Seed und Nummer
inline uint64_t derive (uint64_t parentSeed, uint32_t child) { return hash ({ parentSeed, PVariantSeed, (int64_t) child, 0 }); }
} // namespace psy::rng
