// MIDI-Modifier (15.12.): Länge/Velocity zufällig in Min..Max, Groove, reproduzierbar, keine Überlappung
#include "../src/core/LenGroove.h"
#include <cassert>
#include <cstdio>
using namespace psy;
int main()
{
    Pattern base;
    base.steps.assign (16, Step {});
    for (auto& s : base.steps) { s.on = true; s.gate = 0.8f; s.velocity = 0.5f; }   // durchgehend Sechzehntel
    using lengroove::Slot;
    // 1) beide Slots aus -> unverändert
    {
        auto p = base; Slot sl[2];
        lengroove::apply (p, sl, true, 4, 0.25, 1, false);
        assert (p.serialise() == base.serialise());
    }
    // 2) Länge -120..120 mit Groove: nie Überlappung, Beat im Schnitt länger als die 16tel dazwischen
    {
        double beat = 0, off = 0; int nb = 0, no = 0;
        for (uint32_t seed = 1; seed < 200; ++seed)
        {
            auto p = base; Slot sl[2]; sl[0] = { lengroove::Length, -120, 120 };
            lengroove::apply (p, sl, true, 4, 0.25, seed, false);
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
    // 3) reproduzierbar: gleicher Seed = gleiches Ergebnis
    {
        Slot sl[2]; sl[0] = { lengroove::Length, -60, 30 }; sl[1] = { lengroove::Velocity, -20, 20 };
        auto a = base, b = base;
        lengroove::apply (a, sl, false, 4, 0.25, 77, false);
        lengroove::apply (b, sl, false, 4, 0.25, 77, false);
        assert (a.serialise() == b.serialise());
    }
    // 4) Velocity mit „fest 100“: 100 + Bereich, begrenzt 1..127
    {
        auto p = base; Slot sl[2]; sl[1] = { lengroove::Velocity, 10, 10 };
        lengroove::apply (p, sl, false, 4, 0.25, 5, true);
        for (auto& s : p.steps) assert (std::lround (s.velocity * 127.0f) == 110);
        auto q = base; sl[1] = { lengroove::Velocity, 120, 120 };
        lengroove::apply (q, sl, false, 4, 0.25, 5, true);
        for (auto& s : q.steps) assert (std::lround (s.velocity * 127.0f) == 127);
    }
    std::puts ("midi-modifier ok");
}
