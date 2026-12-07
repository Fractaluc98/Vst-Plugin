#include "core/ChordFx.h"
#include <cassert>
#include <cstdio>
using namespace psy;
int main()
{
    Key key; key.root = 6; key.scale = 1;
    std::mt19937 rng (5);
    // Fraktale Folgen: alle in der Tonart, nicht leer
    for (int f = 0; f < chordfx::NumFractals; ++f)
        for (int r = 0; r < 20; ++r)
        {
            auto p = chordfx::fractalProgression (key, f, 0.0f, rng);
            assert (! p.empty() && p.size() <= 8);
            for (auto& c : p) assert (harmony::allInScale (key, c));
        }
    // Transformationen: gesperrte Akkorde bleiben, Länge bleibt (außer Verdoppeln)
    for (int t = 0; t < chordfx::NumTransforms; ++t)
    {
        auto p = harmony::fromMood (key, 4, 0.0f, rng);
        p[1].locked = true;
        const auto lockedChord = p[1];
        const size_t n0 = p.size();
        chordfx::transform (p, key, t, 0.3f, 0.2f, rng);
        if (t != chordfx::TDouble) assert (p.size() == n0);
        else assert (p.size() == 2 * n0);
        assert (p[1].root == lockedChord.root && p[1].minor == lockedChord.minor);
    }
    // Rückwärts zweimal = Original
    {
        auto p = harmony::fromMood (key, 6, 0.0f, rng), q = p;
        chordfx::transform (q, key, chordfx::TReverse, 0, 0, rng);
        chordfx::transform (q, key, chordfx::TReverse, 0, 0, rng);
        for (size_t i = 0; i < p.size(); ++i) assert (p[i].root == q[i].root);
    }
    // Wiedergabe-Effekte: Standard = unverändert; sonst gültige Noten
    std::vector<int> v { 54, 57, 61 };
    chordfx::Fx none;
    assert (chordfx::apply (v, 6, 0, key, none, 3, 1) == v);
    for (float t : { 0.3f, 0.6f, 1.0f })
        for (int vo = 0; vo < chordfx::NumVoicings; ++vo)
            for (int cyc = 0; cyc < 5; ++cyc)
            {
                chordfx::Fx fx; fx.tension = t; fx.voicing = vo; fx.evolve = 0.8f; fx.chaos = 0.7f;
                auto out = chordfx::apply (v, 6, 0, key, fx, cyc, cyc % 3);
                assert (out.size() >= 2 && out.size() <= 8);
                for (int x : out) assert (x >= 0 && x <= 127);
            }
    { chordfx::Fx fx; fx.tension = 0.5f; auto out = chordfx::apply (v, 6, 0, key, fx, 0, 0); assert (out.size() > v.size()); }   // verträumt = mehr Töne
    // Melodie: Töne im Bereich, Akkordtöne auf schweren Zeiten
    int prev = -1, notes = 0;
    for (int st = 0; st < 64; ++st)
    {
        const int m = chordfx::melodyNote (v, prev, 0, key, st, 0, 0.3f);
        if (m >= 0) { assert (m <= 127 && m > 61); ++notes; prev = m; if (st % 2 == 0) { bool ct = false; for (int x : v) ct |= (m - x) % 12 == 0; assert (ct); } }
    }
    assert (notes > 20);
    // neue Rhythmen
    for (int r = harmony::ArpUp; r < harmony::NumRhythms; ++r) assert (! harmony::hits (r, 4.0, 3).empty());
    assert ((int) harmony::rhythmNames().size() == harmony::NumRhythms);
    std::printf ("chordfx ok\n");
}
