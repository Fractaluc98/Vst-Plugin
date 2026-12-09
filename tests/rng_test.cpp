// Test des plattformfesten Zufalls (src/core/Rng.h): feste Erwartungswerte (müssen auf jeder Plattform gleich sein),
// Verteilung, Reihenfolge-Unabhängigkeit, gewichtete Auswahl.
#include "core/Rng.h"
#include <cmath>
#include <cstdio>
#include <vector>

#ifndef GOLDEN_G0
#define GOLDEN_G0 6627826472578838230ull
#define GOLDEN_G1 730955931879470608ull
#define GOLDEN_R0 2
#define GOLDEN_D0 16830333785820693228ull
#endif

using namespace psy::rng;
static int failures = 0;
#define CHECK(x) do { if (! (x)) { std::printf ("FEHLER: %s (Zeile %d)\n", #x, __LINE__); ++failures; } } while (0)

int main (int argc, char**)
{
    // Golden-Werte: einmal erzeugt (Linux/gcc) und hier festgeschrieben. Abweichung auf Windows/Mac = Plattform-Unterschied.
    const uint64_t g0 = hash ({ 1, PTest, 0, 0 });
    const uint64_t g1 = hash ({ 42, PMelodyPick, 960, 3 });
    const int r0 = range ({ 7, PMutatePitch, 12, 0 }, -7, 7);
    const uint64_t d0 = derive (123456789ull, 2);
    if (argc > 1) { std::printf ("g0=%llu g1=%llu r0=%d d0=%llu\n", (unsigned long long) g0, (unsigned long long) g1, r0, (unsigned long long) d0); return 0; }
    CHECK (g0 == GOLDEN_G0);
    CHECK (g1 == GOLDEN_G1);
    CHECK (r0 == GOLDEN_R0);
    CHECK (d0 == GOLDEN_D0);

    // Reihenfolge-unabhängig: derselbe Schlüssel = derselbe Wert, egal was vorher gewürfelt wurde
    const double a = unit ({ 5, PMelodyPick, 100, 0 });
    for (int i = 0; i < 1000; ++i) (void) unit ({ 5, PMelodyPick, (int64_t) i, 1 });
    CHECK (unit ({ 5, PMelodyPick, 100, 0 }) == a);

    // Verteilung von unit / range / chance
    {
        double s = 0.0; int hist[10] = {};
        const int N = 200000;
        for (int i = 0; i < N; ++i) { const double u = unit ({ 9, PTest, i, 0 }); CHECK (u >= 0.0 && u < 1.0); s += u; ++hist[(int) (u * 10.0)]; }
        CHECK (std::abs (s / N - 0.5) < 0.005);
        for (int b = 0; b < 10; ++b) CHECK (std::abs (hist[b] - N / 10) < N / 100);
        int cnt[15] = {};
        for (int i = 0; i < N; ++i) { const int r = range ({ 9, PTest, i, 1 }, -7, 7); CHECK (r >= -7 && r <= 7); ++cnt[r + 7]; }
        for (int b = 0; b < 15; ++b) CHECK (std::abs (cnt[b] - N / 15) < N / 150);
        int c = 0; for (int i = 0; i < N; ++i) c += chance ({ 9, PTest, i, 2 }, 0.3) ? 1 : 0;
        CHECK (std::abs ((double) c / N - 0.3) < 0.005);
    }
    // gewichtete Auswahl
    {
        const double w[] = { 1.0, 0.0, 3.0, -2.0, 4.0 };
        int cnt[5] = {}; const int N = 80000;
        for (int i = 0; i < N; ++i) ++cnt[weighted ({ 3, PMelodyPick, i, 0 }, w, 5)];
        CHECK (cnt[1] == 0 && cnt[3] == 0);
        CHECK (std::abs ((double) cnt[0] / N - 0.125) < 0.01);
        CHECK (std::abs ((double) cnt[2] / N - 0.375) < 0.01);
        CHECK (std::abs ((double) cnt[4] / N - 0.5) < 0.01);
        const double z[] = { 0.0, 0.0 };
        CHECK (weighted ({ 1, PTest, 0, 0 }, z, 2) == 0);
    }
    // Varianten-Seeds: verschieden je Kind, reproduzierbar
    CHECK (derive (1, 0) != derive (1, 1));
    CHECK (derive (1, 3) == derive (1, 3));
    if (failures == 0) std::printf ("rng_test: alle Tests bestanden\n");
    return failures == 0 ? 0 : 1;
}
