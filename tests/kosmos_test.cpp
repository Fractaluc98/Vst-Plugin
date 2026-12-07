#include "core/MusterPlay.h"
#include <cassert>
#include <iostream>
#include <set>
using namespace psy::kosmos;
int main()
{
    const std::vector<int> pool { 62, 65, 69, 72, 74, 77 };
    for (int d = 0; d < 7; ++d) for (int f = 0; f < 7; ++f) for (int r = 0; r < 8; ++r)
    {
        Settings s; s.direction = d; s.figure = f; s.rhythm = r; s.chaos = 0.5f;
        for (int c = 0; c < 6; ++c)
        {
            auto v = build (pool, s, c, 9u);
            assert ((int) v.size() == s.length);
            int on = 0; for (auto& st : v) { if (st.note >= 0) { ++on; assert (st.note <= 127); } }
            assert (on >= 1);
        }
    }
    // Chaos 0 + Entwicklung 0: jeder Durchlauf gleich; Chaos 1: verschieden
    Settings s0; s0.chaos = 0; s0.evolution = 0; Settings s1 = s0; s1.chaos = 1.0f;
    auto a = build (pool, s0, 0, 3u), b = build (pool, s0, 5, 3u);
    for (size_t i = 0; i < a.size(); ++i) assert (a[i].note == b[i].note);
    auto c = build (pool, s1, 0, 3u), d = build (pool, s1, 1, 3u);
    int diff = 0; for (size_t i = 0; i < c.size(); ++i) diff += c[i].note != d[i].note;
    assert (diff >= 3);
    // Runter beginnt oben
    Settings dn; dn.direction = 1; dn.chaos = 0;
    assert (build (pool, dn, 0, 1u)[0].note == 77);
    // Entwicklung: Durchlauf 1..3 anders als 0, Durchlauf 4 wieder Motiv
    Settings ev; ev.chaos = 0; ev.evolution = 1.0f;
    auto e0 = build (pool, ev, 0, 2u), e1 = build (pool, ev, 1, 2u), e4 = build (pool, ev, 4, 2u);
    int d01 = 0; for (size_t i = 0; i < e0.size(); ++i) d01 += e0[i].note != e1[i].note;
    assert (d01 > 0);
    for (size_t i = 0; i < e0.size(); ++i) assert (e0[i].note == e4[i].note);
    std::cout << "kosmos ok\n";
}
