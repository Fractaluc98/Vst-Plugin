#include "../src/core/StepArp.h"
#include <cassert>
#include <cstdio>
using namespace psy;
int main()
{
    Key key; key.root = 0; key.scale = 0;  // C Dur
    ArpSettings s; s.numSteps = 4; s.globalBeats = 0.25;
    std::vector<int> pool { 60, 64, 67 };
    StepArpEngine e; e.reset (s);
    std::mt19937 rng (1);
    auto rb = [] (int) { return 0.125; };
    std::vector<int> got;
    for (int i = 0; i < 6; ++i) got.push_back (e.next (pool, s, key, rng, rb).notes.at (0));
    assert ((got == std::vector<int> { 60, 64, 67, 60, 64, 67 }));
    // Pause + Akkord + Oktave + eigenes Tempo
    s.steps[1].action = (int) ArpAction::Rest;
    s.steps[2].action = (int) ArpAction::Chord; s.steps[2].oct = 1; s.steps[2].rate = 5;
    e.reset (s);
    auto a = e.next (pool, s, key, rng, rb); auto b = e.next (pool, s, key, rng, rb); auto c = e.next (pool, s, key, rng, rb);
    assert (a.notes.size() == 1 && b.notes.empty() && c.notes.size() == 3 && c.notes[0] == 72 && c.lengthBeats == 0.125);
    // Transpose: +1 Stufe pro Durchlauf, Bereich 1
    ArpSettings t; t.numSteps = 1; t.shift = 1; t.range = 1;
    e.reset (t);
    std::vector<int> tr;
    for (int i = 0; i < 9; ++i) tr.push_back (e.next (pool, t, key, rng, rb).notes.at (0));
    std::printf ("trans:"); for (int v : tr) std::printf (" %d", v); std::printf ("\n");
    // Wiederholungen
    ArpSettings r; r.numSteps = 2; r.repeats = 2; e.reset (r);
    int count = 0; for (int i = 0; i < 10; ++i) { if (e.finished()) break; e.next (pool, r, key, rng, rb); ++count; }
    assert (count == 4);
    // Chance 0
    ArpSettings z; z.chance = 0.0f; e.reset (z);
    assert (e.next (pool, z, key, rng, rb).notes.empty());
    std::puts ("arp ok");
}
