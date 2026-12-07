#include "core/Journey.h"
#include <cassert>
#include <iostream>
#include <set>
using namespace psy;
using namespace psy::journey;
static std::vector<int> pitches (const std::vector<Event>& ev) { std::vector<int> p; for (auto& e : ev) for (int n : e.notes) p.push_back (n); return p; }
int main()
{
    Key key; key.root = 6; key.scale = 0;
    // neue Kapitel: einzeln spielbar, Töne im MIDI-Bereich
    for (int c = classicChapters; c < numChapters; ++c)
    {
        Settings s; s.chapterMask = 1u << c;
        auto ev = build (66, s, key);
        assert (! ev.empty() && totalLength (ev) > 0.0);
        for (auto& e : ev) for (int n : e.notes) assert (n >= 0 && n <= 127);
        std::cout << chapterNames()[(size_t) c] << ": " << totalLength (ev) / 4.0 << " Takte\n";
    }
    // Standard: unverändert (Vielfalt/Bogen/Motiv aus)
    Settings s0; auto base = build (66, s0, key);
    Settings s1 = s0; s1.seed = 999; auto same = build (66, s1, key);
    assert (pitches (base) == pitches (same));
    // Vielfalt: verschiedene Seeds -> verschiedene Reisen
    std::set<std::vector<int>> seen;
    for (uint32_t seed = 1; seed <= 8; ++seed) { Settings v = s0; v.variety = 0.8f; v.seed = seed; seen.insert (pitches (build (66, v, key))); }
    assert (seen.size() >= 6);
    // Endlos: jede Runde anders
    Settings e = s0; e.variety = 0.6f; e.endless = true; e.seed = 3;
    Settings e2 = e; e2.pass = 1;
    assert (pitches (build (66, e, key)) != pitches (build (66, e2, key)));
    // Bogen & Leitmotiv laufen, bleiben gültig
    Settings a = s0; a.arc = 1.0f; a.motif = 1.0f; a.variety = 0.5f; a.seed = 7;
    auto ev = build (66, a, key);
    for (auto& x : ev) { for (int n : x.notes) assert (n >= 0 && n <= 127); assert (x.velocity > 0.0f && x.velocity <= 1.0f); }
    std::cout << "journey2 ok\n";
}
