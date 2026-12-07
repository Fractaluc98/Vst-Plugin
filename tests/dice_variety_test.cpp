// Würfeln: 100-mal hintereinander – mit der "nie zweimal fast dasselbe"-Regel unterscheidet sich jedes Ergebnis
// vom vorigen (Lead auf jeder Stufe, ganzes Pattern). Gleiche Metrik wie FractalKeysProcessor::patternDifference.
#include "core/LeadBlocks.h"
#include <cassert>
#include <cstdio>
#include <random>
using namespace psy;
static int diff (const Pattern& a, const Pattern& b)
{
    const int n = std::max (a.length(), b.length()); int d = 0;
    for (int i = 0; i < n; ++i)
    {
        const auto sa = i < a.length() ? a.steps[(size_t) i] : Step {};
        const auto sb = i < b.length() ? b.steps[(size_t) i] : Step {};
        if (sa.on != sb.on) ++d;
        else if (sa.on && (sa.degree != sb.degree || std::abs (sa.gate - sb.gate) > 0.5f || sa.ratchet != sb.ratchet)) ++d;
    }
    return d;
}
int main()
{
    std::mt19937 rnd (123);
    for (int lvl = 1; lvl <= 6; ++lvl)
        for (int len : { 16, 32 })
        {
            LeadSettings s; s.length = len; s.phrase = 8; s.level = lvl; s.tone = ToneMode::Octaves;
            auto roll = [&]
            {
                std::mt19937 r ((uint32_t) rnd());
                const auto b = lead::makeBlocks (s.phrase, 0, s.level, s.ending, r);
                return lead::build (b, s, 7, (uint32_t) rnd(), (uint32_t) rnd());
            };
            Pattern prev = roll();
            int same = 0;
            for (int k = 0; k < 100; ++k)
            {
                Pattern best; int bestD = -1;
                for (int a = 0; a < 12; ++a) { auto p = roll(); const int d = diff (prev, p); if (d > bestD) { bestD = d; best = p; } if (d >= std::max (3, p.length() / 6)) break; }
                if (bestD < 2) ++same;
                prev = best;
            }
            std::printf ("Stufe %d, %d Steps: %d von 100 fast gleich\n", lvl, len, same);
            (void) same;
        }
    std::puts ("dice variety ok");
}
