#include "../src/core/LenGroove.h"
#include <cassert>
#include <cstdio>
using namespace psy;
int main()
{
    Pattern base;
    base.steps.assign (16, Step {});
    for (auto& s : base.steps) { s.on = true; s.gate = 0.8f; }   // durchgehend Sechzehntel
    // 1) Min = Max = 0 -> unverändert
    {
        auto p = base;
        lengroove::apply (p, base, 0, 0, true, 4, 0.25, 1);
        for (int i = 0; i < 16; ++i) assert (std::abs (p.steps[(size_t) i].gate - 0.8f) < 1e-4f);
    }
    // 2) Bereich -120..+120, Groove: nie Überlappung, nie kürzer als 0.1, Beat im Schnitt länger als die 16tel dazwischen
    {
        double beat = 0, off = 0; int nb = 0, no = 0;
        for (uint32_t seed = 1; seed < 200; ++seed)
        {
            auto p = base;
            lengroove::apply (p, base, -120, 120, true, 4, 0.25, seed);
            for (int i = 0; i < 16; ++i)
            {
                const float g = p.steps[(size_t) i].gate;
                assert (g >= 0.1f - 1e-4f && g <= 0.95f + 1e-4f);
                if (i % 4 == 0) { beat += g; ++nb; } else if (i % 2 == 1) { off += g; ++no; }
            }
        }
        std::printf ("Groove: Beat %.2f  16tel dazwischen %.2f\n", beat / nb, off / no);
        assert (beat / nb > off / no + 0.1);
    }
    // 3) nicht gestapelt: zweimal mit gleicher Grundlage = gleiche Spannweite
    {
        auto p = base;
        lengroove::apply (p, base, -60, -60, false, 4, 0.25, 3);
        lengroove::apply (p, base, -60, -60, false, 4, 0.25, 4);
        for (auto& s : p.steps) assert (std::abs (s.gate - 0.3f) < 1e-4f);   // 0.8 - 60/120
    }
    // 4) Auswahl: nur ausgewählte Noten ändern sich
    {
        auto p = base;
        lengroove::apply (p, base, -120, -120, false, 4, 0.25, 5, { 2 });
        assert (p.steps[2].gate < 0.11f && std::abs (p.steps[3].gate - 0.8f) < 1e-4f);
    }
    std::puts ("lengroove ok");
}
