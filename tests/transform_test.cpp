#include "core/Transform.h"
#include <cassert>
#include <iostream>
using namespace psy;
int main()
{
    Key k; k.root = 9; k.scale = 0;
    Pattern p; p.steps.assign (16, Step {});
    int degs[] = { 0, 1, 2, 4 };
    for (int i = 0; i < 4; ++i) { p.steps[(size_t) i * 4].on = true; p.steps[(size_t) i * 4].degree = degs[i]; p.steps[(size_t) i * 4].gate = 1.0f; }
    for (int t = 0; t < transform::NumTypes; ++t)
    {
        auto q = p;
        bool ok = transform::apply (q, t, 0, 15, k, 42u);
        int on = 0; std::string s;
        for (auto& st : q.steps) { if (st.on) { ++on; s += std::to_string (st.degree) + " "; } else s += ". "; }
        std::cout << transform::names()[(size_t) t] << ": " << s << "\n";
        assert (ok); assert (on >= 1); assert ((int) q.steps.size() == 16);
    }
    auto q = p; transform::apply (q, transform::Invert, 0, 15, k, 1);
    assert (q.steps[4].degree == -1 && q.steps[12].degree == -4);
    q = p; transform::apply (q, transform::Mirror, 0, 15, k, 1);
    assert (q.steps[3].on || q.steps[0].on);
    q = p; transform::apply (q, transform::TransUp, 4, 8, k, 1);   // nur Bereich
    assert (q.steps[0].degree == 0 && q.steps[4].degree == 2 && q.steps[12].degree == 4);
    {   // Intervall-Engine: nur Quarten/Quinten erlaubt
        Pattern r; r.steps.assign (16, Step {});
        for (int i = 0; i < 16; i += 2) { r.steps[(size_t) i].on = true; r.steps[(size_t) i].degree = (i / 2) % 3; }
        const float w[6] = { 0, 0, 0, 1, 1, 0 };
        intervals::apply (r, w, 0, 14, 7, 5u);
        int prev = -100;
        for (auto& st : r.steps) if (st.on) { if (prev > -100) { const int d = std::abs (st.degree - prev); assert (d == 3 || d == 4 || d == 0); } prev = st.degree; assert (st.degree >= 0 && st.degree <= 14); }
    }
    // Phase 8: Rhythmus-Werkzeuge – Notenzahl bleibt (außer Ghost: mehr, Poly: anders), Töne in der Skala, Länge gleich
    {
        Key k2; k2.root = 0; k2.scale = 0;
        Pattern base; base.steps.assign (16, Step {});
        const int on[] = { 0, 3, 6, 8, 11, 14 };
        for (int i : on) { base.steps[(size_t) i].on = true; base.steps[(size_t) i].degree = i % 5; base.steps[(size_t) i].gate = 1.0f; }
        auto count = [] (const Pattern& q) { int c = 0; for (auto& st : q.steps) c += st.on ? 1 : 0; return c; };
        for (int t = transform::Retrograde; t < transform::NumTypes; ++t)
        {
            auto q = base;
            const bool ok = transform::apply (q, t, 0, 15, k2, 99u);
            assert (ok && q.length() == 16);
            if (t == transform::Retrograde || t == transform::Euclid || t == transform::Fibonacci || t == transform::Accents
                || t == transform::VelVary || t == transform::Ratchets || t == transform::PitchVary || t == transform::Syncopate)
                assert (count (q) == count (base));
            if (t == transform::Ghost) assert (count (q) >= count (base));
            for (auto& st : q.steps) if (st.on) assert (st.velocity > 0.0f && st.velocity <= 1.0f && st.gate > 0.0f);
        }
        auto e = base; transform::apply (e, transform::Euclid, 0, 15, k2, 1u);
        std::vector<int> pos; for (int i = 0; i < 16; ++i) if (e.steps[(size_t) i].on) pos.push_back (i);
        for (size_t i = 1; i < pos.size(); ++i) assert (pos[i] - pos[i - 1] == 2 || pos[i] - pos[i - 1] == 3);   // gleichmäßig
        auto r = base; transform::apply (r, transform::Retrograde, 0, 15, k2, 1u);
        assert (r.steps[15].on && r.steps[15].degree == base.steps[0].degree);   // erste Note jetzt am Ende
    }
    std::cout << "transform ok\n";
}
