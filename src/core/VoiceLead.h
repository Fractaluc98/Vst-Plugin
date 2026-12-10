#pragma once
// STIMMFÜHRUNG FÜR EIN-FINGER-AKKORDE (Roadmap 3.3) – ohne JUCE, ohne Speicheranforderung (feste Felder).
// Gegeben: die Töne eines Akkords (eine beliebige Lage) und der vorige Akkord.
// Gesucht: dieselben Tonklassen in der Lage (Umkehrung × Oktave), die sich am wenigsten bewegt,
// ohne aus dem Tonraum zu wandern (Bezug: Mitte der Ausgangslage).
// Gleichstand: kleinere Verschiebung, dann niedrigere Umkehrung – deterministisch, plattformgleich (nur Ganzzahlen).
#include <algorithm>
#include <cstdlib>

namespace psy::voicelead
{
constexpr int kMax = 8;

// Bewegung zwischen zwei Lagen: jede Stimme zum nächsten Ton der anderen Lage (beide Richtungen), in Halbtönen
inline int movement (const int* a, int na, const int* b, int nb)
{
    if (na == 0 || nb == 0) return 0;
    int sum = 0;
    for (int i = 0; i < na; ++i) { int best = 1000; for (int j = 0; j < nb; ++j) best = std::min (best, std::abs (a[i] - b[j])); sum += best; }
    for (int j = 0; j < nb; ++j) { int best = 1000; for (int i = 0; i < na; ++i) best = std::min (best, std::abs (a[i] - b[j])); sum += best; }
    return sum;
}

// notes/n: Akkord in Ausgangslage (wird ersetzt). prev/np: vorige Lage (np = 0 -> nichts ändern).
// maxDrift: so weit (Halbtöne) darf die Mitte der neuen Lage von der Mitte der Ausgangslage abweichen, ohne Strafe.
// Ergebnis: Anzahl Töne (gleich n), notes sortiert. Gibt die Bewegung zurück (für Tests / Anzeige).
inline int lead (int* notes, int n, const int* prev, int np, int maxDrift = 6)
{
    n = std::clamp (n, 0, kMax);
    if (n == 0 || np <= 0) { std::sort (notes, notes + n); return 0; }
    int base[kMax];
    std::copy (notes, notes + n, base);
    std::sort (base, base + n);
    int centreSum = 0; for (int i = 0; i < n; ++i) centreSum += base[i];
    int best[kMax], bestCost = 1 << 30, bestMove = 0;
    for (int inv = 0; inv < n; ++inv)
        for (int oct = -2; oct <= 2; ++oct)
        {
            int c[kMax];
            for (int i = 0; i < n; ++i) c[i] = base[i] + (i < inv ? 12 : 0) + 12 * oct;
            std::sort (c, c + n);
            if (c[0] < 0 || c[n - 1] > 127) continue;
            int sum = 0; for (int i = 0; i < n; ++i) sum += c[i];
            const int drift = std::abs (sum - centreSum) / n;               // Abstand der Mitten in Halbtönen
            const int move = movement (c, n, prev, np);
            const int cost = move * 10 + std::max (0, drift - maxDrift) * 60 + std::abs (oct) + inv;   // Bewegung zählt zuerst
            if (cost < bestCost) { bestCost = cost; bestMove = move; std::copy (c, c + n, best); }
        }
    if (bestCost == (1 << 30)) { std::sort (notes, notes + n); return 0; }
    std::copy (best, best + n, notes);
    return bestMove;
}
}
