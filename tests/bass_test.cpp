#include "../src/core/BassStyles.h"
#include <cassert>
#include <cstdio>
#include <map>
using namespace psy;
int main()
{
    const char* NN[] = {"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
    for (int style = 0; style < 4; ++style)
    {
        BassSettings s; s.style = style; s.length = style == 3 ? 24 : 32; s.fillType = 0;
        auto p = bass::build (s, 1234 + style);
        std::printf ("%s:\n  ", bassStyleNames()[style]);
        for (int i = 0; i < p.length(); ++i)
        {
            auto& st = p.steps[i];
            if (st.on) { int semis = s.scaleSteps[posMod(st.degree,7)] + 12*floorDiv(st.degree,7); std::printf ("%s%d ", NN[semis%12], semis/12); }
            else std::printf (". ");
            if (i % (style==3?12:16) == (style==3?11:15)) std::printf ("|\n  ");
        }
        std::printf ("\n");
    }
    // Statistik: erste Note nach der Kick = Grundton
    int root = 0, total = 0; std::map<int,int> s2;
    for (uint32_t seed = 0; seed < 300; ++seed)
    {
        BassSettings s; auto p = bass::build (s, seed);
        for (int i = 1; i < 32; i += 4) { ++total; if (p.steps[i].degree == 0) ++root; }
        for (int i = 2; i < 32; i += 4) s2[p.steps[i].degree]++;
    }
    std::printf ("slot1 root %.0f%%\nslot2:", 100.0 * root / total);
    for (auto [d,c] : s2) std::printf (" %d:%d", d, c);
    std::printf ("\n");
    assert (root * 100 / total > 85);
    std::puts ("bass ok");
}
