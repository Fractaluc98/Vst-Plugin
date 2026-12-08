// Rolling-Schutz beim Bass-Würfeln und Notenanzahl der Schnellen Melodie
#include "core/RhythmGuards.h"
#include <cassert>
#include <cstdio>
#include <random>
using namespace psy;
int main()
{
    std::mt19937 r (3);
    for (int t = 0; t < 300; ++t)
    {
        Pattern p; p.steps.assign (32, Step {});
        for (auto& s : p.steps) if (r() % 3) { s.on = true; s.degree = (int) (r() % 7); s.gate = 0.5f + (float) (r() % 8); }
        std::vector<int> degsBefore;
        for (auto& s : p.steps) if (s.on) degsBefore.push_back (s.degree);
        guards::rollingGuard (p);
        for (int i = 0; i < 32; ++i)
        {
            const auto& s = p.steps[(size_t) i];
            if (i % 4 == 0) assert (! s.on);                  // Kick-Platz frei
            else assert (s.on && s.gate <= 1.0f + 1e-6f);     // drei Sechzehntel, keine lange Note
        }
        // Töne stammen aus dem Würfel-Ergebnis
        for (auto& s : p.steps) if (s.on) assert (std::find (degsBefore.begin(), degsBefore.end(), s.degree) != degsBefore.end() || degsBefore.empty());
    }
    // reines Rolling bleibt unverändert
    {
        Pattern p; p.steps.assign (16, Step {});
        for (int i = 0; i < 16; ++i) if (i % 4) { p.steps[(size_t) i].on = true; p.steps[(size_t) i].degree = i; p.steps[(size_t) i].gate = 0.8f; }
        auto q = p; guards::rollingGuard (q);
        for (int i = 0; i < 16; ++i) assert (q.steps[(size_t) i].on == p.steps[(size_t) i].on && q.steps[(size_t) i].degree == p.steps[(size_t) i].degree && q.steps[(size_t) i].gate == p.steps[(size_t) i].gate);
    }
    // Notenanzahl
    for (float a : { 0.25f, 0.5f, 0.75f, 1.0f })
    {
        Pattern p; p.steps.assign (32, Step {});
        for (int i = 0; i < 32; i += 3) { p.steps[(size_t) i].on = true; p.steps[(size_t) i].degree = i % 5; p.steps[(size_t) i].gate = 2.0f; }
        guards::noteCount (p, a, 7);
        int c = 0; for (auto& s : p.steps) c += s.on;
        assert (c == (int) std::lround (a * 32));
        for (int i = 0; i < 32; ++i) if (p.steps[(size_t) i].on) assert (p.steps[(size_t) i].gate <= (float) p.distanceToNextNote (i) + 1e-4f);
    }
    { Pattern p; p.steps.assign (16, Step {}); p.steps[3].on = true; auto q = p; guards::noteCount (q, 0.0f, 1); assert (q.steps[3].on && q.steps[0].on == false); }   // 0 = Auto
    std::printf ("rhythmguards: ok\n");
}
