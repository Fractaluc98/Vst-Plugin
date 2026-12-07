#include "core/Geometry.h"
#include <cassert>
#include <cstdio>
#include <set>
using namespace psy;
int main()
{
    Key key; key.root = 6; key.scale = 1;
    std::set<std::vector<int>> melodies;
    for (int f = 0; f < geo::NumForms; ++f)
    {
        for (int cyc = 0; cyc < 6; ++cyc)
            for (float c : { 0.0f, 0.5f, 1.0f })
                for (int sym : { 1, 3, 8 })
                {
                    geo::Settings s; s.form = f; s.complexity = c; s.symmetry = sym; s.length = 16; s.octaves = 2;
                    s.rotation = 0.3f; s.distort = 0.4f; s.expand = 0.5f; s.chaos = 0.3f;
                    auto st = geo::build (54, key, s, cyc, 1234u);
                    assert ((int) st.size() == 16);
                    int notes = 0;
                    for (auto& x : st)
                    {
                        if (x.note >= 0) { ++notes; assert (x.note <= 127 && x.vel > 0.0f && x.vel <= 1.0f); }
                        if (x.note2 >= 0) assert (x.note2 <= 127);
                    }
                    assert (notes >= 2);
                }
        geo::Settings s; s.form = f;
        auto st = geo::build (54, key, s, 0, 7u);
        std::vector<int> m; for (auto& x : st) m.push_back (x.note);
        melodies.insert (m);
        // Regler verändern hörbar etwas
        geo::Settings r = s; r.rotation = 0.37f; r.symmetry = 3; r.distort = 0.6f;
        auto st2 = geo::build (54, key, r, 0, 7u);
        int diff = 0; for (size_t i = 0; i < st.size(); ++i) diff += st[i].note != st2[i].note;
        assert (diff > 0);
        // Formen für die Anzeige
        auto sh = geo::shape (s, 300, 0, 7u);
        assert (sh.pts.size() == 300);
    }
    assert ((int) melodies.size() == geo::NumForms);   // jede Form spielt etwas anderes
    std::printf ("geometry ok\n");
}
