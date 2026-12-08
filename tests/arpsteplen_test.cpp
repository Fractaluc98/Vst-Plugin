// Phase 7: Länge pro Step im Step-ARP. 0 = globales Gate (unverändert), sonst eigene Länge; Töne und Zeiten bleiben gleich.
#include "core/StepArp.h"
#include <cassert>
#include <cstdio>
using namespace psy;
int main()
{
    Key key;
    ArpSettings s; s.numSteps = 8; s.gate = 0.5; s.globalBeats = 0.25;
    for (int i = 0; i < 8; ++i) s.steps[i].action = 0;
    std::vector<int> pool { 60, 64, 67 };
    auto run = [&] (const ArpSettings& st, std::vector<ArpEvent>& out)
    {
        StepArpEngine e; e.reset (st); std::mt19937 rng (5);
        for (int k = 0; k < 32; ++k) out.push_back (e.next (pool, st, key, rng, [] (int) { return 0.25; }));
    };
    std::vector<ArpEvent> a, b;
    run (s, a);
    for (auto& ev : a) assert (std::abs (ev.gateBeats - 0.125) < 1e-9);   // Standard: wie bisher
    auto s2 = s; s2.steps[2].len = 1.2f; s2.steps[5].len = 0.1f;
    run (s2, b);
    assert (a.size() == b.size());
    for (size_t k = 0; k < a.size(); ++k)
    {
        assert (a[k].notes == b[k].notes && a[k].lengthBeats == b[k].lengthBeats && a[k].step == b[k].step);   // Töne und Raster gleich
        const double want = b[k].step == 2 ? 0.25 * 1.2 : b[k].step == 5 ? 0.25 * 0.1 : 0.125;
        assert (std::abs (b[k].gateBeats - want) < 1e-6);
    }
    std::printf ("arpsteplen: ok\n");
    return 0;
}
