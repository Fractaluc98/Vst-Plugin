// Umfang Okt. (Schnelle Melodie + Lead, 9.12.2026): Umfang 1 = exakt das bisherige Verhalten (Fingerabdruck vom Stand a7f7085),
// Umfang 2-4 = gelegentliche hoehere Spitzen, ueberwiegend unten, nie ueber den Umfang hinaus; Sprünge steuert die Haeufigkeit.
#include "core/Pattern.h"
#include "core/LeadBlocks.h"
#include <cassert>
#include <cstdio>
using namespace psy;
struct R { uint64_t hash; long notes, high, over; int maxDeg; };
static R fast (int range, float jump)
{
    R r { 1469598103934665603ull, 0, 0, 0, -99 };
    for (int seed = 1; seed <= 200; ++seed)
    {
        Generator g (seed); GeneratorSettings gs; gs.rhythm = RhythmMode::FastMelody; gs.length = 32; gs.phraseSteps = 16;
        gs.density = 0.8f; gs.rangeOctaves = range; gs.jumpiness = jump; gs.lowestOctave = 3;
        for (auto& s : g.generate (gs, 7).steps)
        {
            r.hash ^= (uint64_t) s.on; r.hash *= 1099511628211ull;
            if (! s.on) continue;
            r.hash ^= (uint64_t) (s.degree + 1000); r.hash *= 1099511628211ull;
            ++r.notes; r.maxDeg = std::max (r.maxDeg, s.degree);
            if (s.degree > 3 * 7 + 7) ++r.high;
            if (s.degree > 3 * 7 + range * 7) ++r.over;
        }
    }
    return r;
}
static R leadRun (int range, float jump)
{
    R r { 1469598103934665603ull, 0, 0, 0, -99 };
    for (int seed = 1; seed <= 200; ++seed)
    {
        std::mt19937 rg (seed); auto b = lead::makeBlocks (16, 0, 4, true, rg);
        LeadSettings s; s.rangeOctaves = range; s.jumpiness = jump; s.tone = ToneMode::Melody; s.lowestOctave = 3;
        for (int v : lead::pitchesFor (b, s, 7, rg))
        {
            r.hash ^= (uint64_t) (v + 1000); r.hash *= 1099511628211ull;
            ++r.notes; r.maxDeg = std::max (r.maxDeg, v);
            if (v > 3 * 7 + 7) ++r.high;
            if (v > 3 * 7 + range * 7) ++r.over;
        }
    }
    return r;
}
int main()
{
    assert (fast (1, 0.3f).hash == 0xa93ed685e647e0f3ull);   // Umfang 1 = bisheriges Verhalten
    assert (leadRun (1, 0.3f).hash == 0x7c297ff960c9e146ull);   // 16.12.: neuer Lead-Rhythmus (Zellen-Bibliothek)
    for (int range = 2; range <= 4; ++range)
    {
        const R f = fast (range, 0.3f), l = leadRun (range, 0.3f);
        assert (f.over == 0 && l.over == 0);                         // nie ueber den eingestellten Umfang
        assert (f.maxDeg > 3 * 7 + 7 && l.maxDeg > 3 * 7 + 7);       // echte Spitzen ueber der ersten Oktave
        assert (f.high * 100 < f.notes * 30 && l.high * 100 < l.notes * 15);   // ueberwiegend unten
    }
    assert (fast (4, 0.8f).high > fast (4, 0.0f).high);              // Sprünge = Häufigkeit
    assert (leadRun (4, 0.8f).high > leadRun (4, 0.0f).high);
    assert (leadRun (4, 0.3f).maxDeg > leadRun (2, 0.3f).maxDeg);          // Umfang = wie weit nach oben
    std::printf ("range: ok\n");
}
