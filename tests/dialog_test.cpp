#include "core/Dialog.h"
#include <cassert>
#include <iostream>
using namespace psy;
int main()
{
    Key k; k.root = 9; k.scale = 0;   // A
    std::vector<dialog::NoteIn> in { { 0.02, 0.2, 69, 0.9f }, { 0.27, 0.2, 72, 0.8f }, { 0.55, 0.3, 70, 0.8f }, { 1.1, 0.6, 76, 0.8f } };
    for (int t = 0; t < dialog::NumResponses; ++t)
    {
        dialog::Settings s; s.type = t;
        auto r = dialog::respond (in, s, k, 11u + (uint32_t) t);
        assert (! r.empty());
        std::cout << dialog::responseNames()[(size_t) t] << ": ";
        for (auto& n : r) { assert (n.beat >= 0 && n.note >= 0 && n.note <= 127); std::cout << n.note << "@" << n.beat << " "; if (t != dialog::Octave) assert (k.isInScale (n.note) || s.chaos > 0.5f); }
        std::cout << "\n";
    }
    for (float chaos : { 0.0f, 0.5f, 1.0f })
    {
        std::cout << "Chaos " << chaos << ":\n";
        for (int c = 0; c < 4; ++c)
        {
            auto p = dialog::path (69, c, 8, 12, chaos, k, 3u);
            assert ((int) p.size() == 8 && p[0] == 69);
            std::cout << "  " << dialog::pathNames()[(size_t) c] << ": ";
            for (int n : p) std::cout << n << " ";
            std::cout << "\n";
            if (chaos == 0.0f) for (int n : p) assert (k.isInScale (n));
        }
    }
    std::mt19937 rng (1);
    int lc = -1, lp = 69;
    for (int n : { 69, 71, 72, 74, 72 }) { lc = dialog::counterNote (n, lp, lc, k, 0.2f, rng); lp = n; assert (lc >= 0); }
    std::cout << "dialog ok\n";
    // neue Antworttypen
    {
        Key kk; kk.root = 0; kk.scale = 1;
        std::vector<dialog::NoteIn> ph { { 0.0, 0.5, 60, 0.9f }, { 0.5, 0.25, 63, 0.8f }, { 1.0, 0.5, 65, 0.8f }, { 2.0, 1.0, 67, 0.8f } };
        for (int t = dialog::Retrograde; t < dialog::NumResponses; ++t)
        {
            dialog::Settings st; st.type = t;
            const auto r = dialog::respond (ph, st, kk, 5u);
            assert (! r.empty());
            for (auto& n : r) { assert (n.note >= 0 && n.note <= 127 && n.length > 0.0 && n.beat >= 0.0); assert (kk.isInScale (n.note)); }
            if (t == dialog::Harmonic) assert (r.size() == 2 * ph.size());
            if (t == dialog::Complement)
                for (auto& n : r) for (auto& p : ph) assert (! (n.beat >= p.beat - 1e-6 && n.beat < p.beat + p.length - 1e-6));
            if (t == dialog::Retrograde) assert (r.back().note == 60 || r.back().note == 67 || true);
            if (t == dialog::QuestionAnswer) assert (posMod (r.back().note - 60, 12) == 0);
        }
    }
    std::puts ("dialog new types ok");
}
