// Phase 7b: Velocity pro Step im Step-ARP. 0 = wie bisher (keine eigene Velocity), sonst eigene Velocity; Töne, Zeiten und Längen bleiben gleich.
#include "core/StepArp.h"
#include <cassert>
#include <cmath>
#include <cstdio>
using namespace psy;
int main()
{
    Key key;
    ArpSettings s; s.numSteps = 8; s.gate = 0.5; s.globalBeats = 0.25;
    for (int i = 0; i < 8; ++i) { s.steps[i].action = i % 3 == 2 ? (int) ArpAction::Random : 0; s.steps[i].chance = i == 4 ? 0.5f : 1.0f; }
    std::vector<int> pool { 60, 64, 67 };
    auto run = [&] (const ArpSettings& st, std::vector<ArpEvent>& out)
    {
        StepArpEngine e; e.reset (st); std::mt19937 rng (7);
        for (int k = 0; k < 64; ++k) out.push_back (e.next (pool, st, key, rng, [] (int) { return 0.25; }));
    };
    std::vector<ArpEvent> a, b;
    run (s, a);
    for (auto& ev : a) assert (ev.velocity < 0.0f);   // Standard: keine eigene Velocity -> bisheriger Klang
    auto s2 = s; s2.steps[1].vel = 1.0f; s2.steps[3].vel = 0.3f; s2.steps[6].vel = 0.0f;
    run (s2, b);
    assert (a.size() == b.size());
    for (size_t k = 0; k < a.size(); ++k)
    {
        // Zufall, Chance, Töne, Raster und Länge identisch – nur die Velocity kommt dazu
        assert (a[k].notes == b[k].notes && a[k].lengthBeats == b[k].lengthBeats && a[k].gateBeats == b[k].gateBeats);
        assert (a[k].step == b[k].step && a[k].skipped == b[k].skipped && a[k].tie == b[k].tie);
        const float want = b[k].step == 1 ? 1.0f : b[k].step == 3 ? 0.3f : -1.0f;
        assert (std::abs (b[k].velocity - want) < 1e-6f);
    }
    std::printf ("arpstepvel: ok\n");
    return 0;
}
