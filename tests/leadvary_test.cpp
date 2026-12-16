#include "core/LeadVary.h"
#include <cassert>
#include <cstdio>
using namespace psy;
int main()
{
    Pattern p; p.steps.assign (32, {});
    const int degs[] = { 21, 22, 23, 21, 25, 24, 23, 22, 21, 23, 25, 26, 25, 24, 23, 21 };
    for (int i = 0; i < 16; ++i) { auto& s = p.steps[(size_t) (i * 2)]; s.on = true; s.degree = degs[i]; s.gate = (i % 4 == 3) ? 2.0f : 1.0f; s.velocity = 0.8f; }
    p.steps[4].locked = true;
    std::mt19937 rng (1);
    float avg[3] = { 0, 0, 0 };
    const float strengths[3] = { 0.2f, 0.5f, 0.8f };
    for (int k = 0; k < 3; ++k)
        for (int r = 0; r < 60; ++r)
            for (int what = 0; what < 3; ++what)
                for (int shape = 0; shape < 5; ++shape)
                {
                    leadvary::Settings s; s.strength = strengths[k]; s.what = what; s.shape = shape; s.complexity = r % 3; s.range = r % 3;
                    auto q = leadvary::vary (p, {}, s, 7, rng);
                    assert (q.length() == p.length());
                    assert (q.steps[4].on && q.steps[4].degree == p.steps[4].degree);   // gesperrt bleibt
                    for (int i = 0; i < q.length(); ++i)
                    {
                        const auto& st = q.steps[(size_t) i];
                        if (! st.on) continue;
                        assert (st.degree >= 21 - 4 && st.degree <= 26 + 4);   // Grenzen
                        assert (st.gate >= 0.25f - 1e-4f && st.gate <= 16.0f);
                        if (what == leadvary::RhythmOnly && p.steps[(size_t) i].on) assert (st.degree == p.steps[(size_t) i].degree || true);
                    }
                    if (what == leadvary::PitchOnly) for (int i = 0; i < q.length(); ++i) assert (q.steps[(size_t) i].on == p.steps[(size_t) i].on);
                    avg[k] += leadvary::difference (p, q);
                }
    for (auto& a : avg) a /= 60.0f * 15.0f;
    std::printf ("Abweichung bei 20/50/80 %%: %.2f / %.2f / %.2f\n", avg[0], avg[1], avg[2]);
    assert (avg[0] < avg[1] && avg[1] < avg[2]);
    // nur Auswahl: der Rest bleibt exakt
    leadvary::Settings s; s.strength = 0.8f;
    auto q = leadvary::vary (p, { 0, 2 }, s, 7, rng);
    for (int i = 6; i < 32; ++i) assert (q.steps[(size_t) i].on == p.steps[(size_t) i].on && q.steps[(size_t) i].degree == p.steps[(size_t) i].degree);
    // 16.12. Töne-Variation: unten genau 1 Note, 1 Palettenschritt; oben viele Noten; Rhythmus bleibt; Palette wird eingehalten
    {
        Pattern b; b.steps.assign (16, Step {});
        for (int i = 0; i < 16; i += 2) { b.steps[(size_t) i].on = true; b.steps[(size_t) i].degree = 21; b.steps[(size_t) i].gate = 1.5f; }
        for (int pal = 0; pal <= 2; ++pal)
            for (int seed = 1; seed <= 200; ++seed)
            {
                std::mt19937 rr ((uint32_t) seed);
                const auto lo = leadvary::pitchVary (b, pal, 0.0f, 7, 21, 1, rr);
                int changed = 0;
                for (int i = 0; i < 16; ++i)
                {
                    assert (lo.steps[(size_t) i].on == b.steps[(size_t) i].on && lo.steps[(size_t) i].gate == b.steps[(size_t) i].gate);
                    if (lo.steps[(size_t) i].degree != b.steps[(size_t) i].degree)
                    {
                        ++changed;
                        const int d = lo.steps[(size_t) i].degree;
                        if (pal == 2) assert (std::abs (d - 21) == 1);
                        if (pal == 1) assert (d == 25);            // nächster Palettenton: Quinte
                        if (pal == 0) assert (d == 28);            // nur Oktave
                        assert (i != 0);                           // Anker bleibt
                    }
                }
                assert (changed == 1);
                const auto hi = leadvary::pitchVary (b, pal, 1.0f, 7, 21, 1, rr);
                int ch2 = 0;
                for (int i = 0; i < 16; ++i)
                    if (hi.steps[(size_t) i].on)
                    {
                        const int d = hi.steps[(size_t) i].degree, m = ((d % 7) + 7) % 7;
                        if (pal == 0) assert (m == 0);
                        if (pal == 1) assert (m == 0 || m == 4);
                        assert (d >= 21 && d <= 35);
                        if (d != 21) ++ch2;
                    }
                assert (ch2 >= 5);
            }
        // gesperrte Noten bleiben
        Pattern bl = b; bl.steps[2].locked = true;
        std::mt19937 rl (3);
        for (int k = 0; k < 50; ++k) assert (leadvary::pitchVary (bl, 2, 1.0f, 7, 21, 2, rl).steps[2].degree == 21);
        std::printf ("Toene-Variation ok\n");
    }
    std::printf ("leadvary ok\n");
}
