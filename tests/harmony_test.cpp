#include "core/Harmony.h"
#include <cassert>
#include <iostream>
#include <set>
using namespace psy;
using namespace psy::harmony;
int main()
{
    // Packen: alte Werte bleiben gleich, neue Felder überleben
    for (int v = 0; v < 24; ++v) { auto c = Chord::unpack (v); assert (c.pack() == v); }
    Chord x; x.root = 6; x.minor = true; x.kind = 0; x.ext = 1; x.len = 3; x.locked = true; x.bass = 1;
    auto y = Chord::unpack (x.pack());
    assert (y.root == 6 && y.minor && y.ext == 1 && y.len == 3 && y.locked && y.bass == 1);
    for (int sc = 0; sc < 8; ++sc)
    {
        Key key; key.root = 6; key.scale = sc;
        // Skalen-Akkorde: alle Töne in der Skala
        for (int d = 0; d < key.size(); ++d)
        {
            auto c = diatonic (key, d);
            for (int n : chordNotes (c, 60)) assert (key.isInScale (n));
            for (int w = 1; w <= 3; ++w) { auto cc = c; colourize (cc, key, d, w); for (int n : chordNotes (cc, 60)) assert (key.isInScale (n)); }
        }
        // Stimmungen: in der Skala
        std::mt19937 r (3);
        for (int m = 0; m < (int) moods().size(); ++m)
            for (auto& c : fromMood (key, m, 0.5f, r)) for (int n : chordNotes (c, 60)) assert (key.isInScale (n));
        // Zufall: viele verschiedene Folgen, bei Mut 0 in der Skala
        std::set<uint32_t> seen;
        for (int i = 0; i < 60; ++i)
        {
            RandomSettings rs; rs.courage = 0.0f; rs.colour = 0.4f;
            std::mt19937 rr ((uint32_t) i * 77u + 1u);
            int meth = -1;
            auto p = generate (key, rs, rr, &meth);
            assert (! p.empty() && p.size() <= 8);
            seen.insert (progHash (p));
            if (meth != MFilm && meth != MBorrow)
                for (auto& c : p) for (int n : chordNotes (c, 60)) assert (key.isInScale (n));
            mutate (p, key, 0.3f, 0.3f, rr);
        }
        assert (seen.size() > 30);
    }
    // Stimmführung: kleine Bewegung
    Key key; key.root = 6; key.scale = 0;
    auto a = voiceLead (diatonic (key, 0), {}, 60);
    auto b = voiceLead (diatonic (key, 1), a, 60);
    int move = 0; for (size_t i = 0; i < std::min (a.size(), b.size()); ++i) move += std::abs (a[i] - b[i]);
    assert (move <= 7);
    // Rhythmen
    for (int rh = 0; rh < NumRhythms; ++rh) { auto h = hits (rh, 4.0, 3); assert (! h.empty()); for (auto& e : h) assert (e.start < 4.0); }
    // Gesperrte Akkorde bleiben
    std::mt19937 rr (5);
    auto p = fromMood (key, 0, 0.0f, rr);
    for (auto& c : p) c.locked = true;
    auto q = p; mutate (q, key, 1.0f, 1.0f, rr);
    for (size_t i = 0; i < p.size(); ++i) assert (p[i].pack() == q[i].pack());
    std::cout << "harmony ok\n";
}
