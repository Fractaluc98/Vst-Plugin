#include "core/Helix.h"
#include "core/Scales.h"
#include <cassert>
#include <iostream>
#include <set>
using namespace psy;
int main()
{
    Key k; k.root = 0; k.scale = scaleIndexByName ("Phrygisch");
    for (int mode = 1; mode <= 3; ++mode)
        for (int dir = 0; dir < 4; ++dir)
            for (uint32_t seed = 1; seed < 30; ++seed)
            {
                helix::Settings s; s.mode = mode; s.direction = dir; s.seed = seed; s.octRange = 2;
                const auto ev = helix::render (48, s, k);
                assert (! ev.empty());
                std::set<int> pitches;
                for (auto& e : ev)
                {
                    assert (k.isInScale (e.note));
                    assert (e.start >= 0.0 && e.start < s.cycleBeats + 0.5 && e.length > 0.0);
                    assert (e.note >= 48 - 12 * 3 && e.note <= 48 + 12 * 3);
                    pitches.insert (e.note);
                }
                if (mode == helix::Rhythmic) assert (pitches.size() == 1 && *pitches.begin() == 48);   // Tonhöhe bleibt
                if (mode == helix::Pitch) assert (pitches.size() >= 3);                               // Tonhöhe wandert
                if (mode == helix::Dual)
                {
                    int above = 0, below = 0;
                    for (auto& e : ev) { if (e.voice == 0 && e.note >= 48) ++above; if (e.voice == 1 && e.note <= 48) ++below; }
                    assert (above > 0 && below > 0);                                                   // gegenläufig
                    for (auto& e : ev) { if (e.voice == 0) assert (e.note >= 48); else assert (e.note <= 48); }
                }
                // keine überlappenden gleichen Töne
                for (size_t i = 0; i < ev.size(); ++i)
                    for (size_t j = i + 1; j < ev.size(); ++j)
                        if (ev[j].note == ev[i].note && ev[j].start < ev[i].start + ev[i].length - 1e-9) assert (false);
            }
    // Noten-Wahrscheinlichkeit 0 -> nur der erste Schritt
    helix::Settings z; z.noteProb = 0.0f; assert (helix::render (60, z, k).size() == 1);
    // Wiederholung 1 -> Pitch bleibt auf dem Grundton
    helix::Settings w; w.repetition = 1.0f; for (auto& e : helix::render (60, w, k)) assert (e.note == 60);
    // anderer Durchlauf -> andere Melodie (endlos)
    helix::Settings a; a.pass = 0; auto b = a; b.pass = 1;
    const auto x = helix::render (60, a, k), y = helix::render (60, b, k);
    bool differ = x.size() != y.size(); for (size_t i = 0; ! differ && i < x.size(); ++i) differ = x[i].note != y[i].note;
    assert (differ);
    std::cout << "helix ok\n";
}
