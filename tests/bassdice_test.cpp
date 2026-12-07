#include "core/FractalucBassPresets.h"
#include "core/BassDice.h"
#include <cassert>
#include <cstdio>
#include <map>
using namespace psy;
int main()
{
    const auto lib = bassdice::library (bassPresets());
    assert (lib.size() > 200);
    std::map<int, int> cats;
    for (auto& e : lib) cats[e.cat]++;
    std::printf ("Kategorien: Rolling %d, Offbeat %d, Triolen %d, Komplex %d\n", cats[0], cats[1], cats[2], cats[3]);
    std::mt19937 rng (3);
    int sameCat = 0, total = 0;
    for (const auto& e : lib)
    {
        for (bool free : { false, true })
        {
            auto p = e.pattern;
            if (p.length() > 1) p.steps[1].locked = true;
            const auto r = bassdice::vary (p, e.rate, free, lib, rng);
            assert (r.pattern.length() == p.length());
            if (p.length() > 1) { assert (r.pattern.steps[1].on == p.steps[1].on && r.pattern.steps[1].degree == p.steps[1].degree); }   // gesperrt bleibt
            for (auto& s : r.pattern.steps) if (s.on) assert (std::abs (s.ratchet) <= 1 || s.ratchet == p.steps[(size_t) (&s - &r.pattern.steps[0])].ratchet);   // keine neuen Glitches
            // Längen kommen aus Presets (nicht verändert): jede Länge existiert so in einem Preset oder im Original
            if (! free) { ++total; if (bassdice::classify (r.pattern, e.rate) == e.cat) ++sameCat; }
        }
    }
    std::printf ("Ähnlich bleibt in der Kategorie: %d von %d\n", sameCat, total);
    assert (sameCat * 10 >= total * 9);
    // leeres Pattern -> ganzes Preset
    Pattern empty; empty.steps.assign (32, {});
    auto r = bassdice::vary (empty, 3, false, lib, rng);
    int notes = 0; for (auto& s : r.pattern.steps) notes += s.on;
    assert (notes > 0);
    std::printf ("bassdice ok\n");
}
