#include "../src/core/StepArp.h"
#include <algorithm>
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
    // neue Aktionen: Skip, Oktave hoch/runter, Spiegel; Step aus; Chance-Sprung wird gemeldet
    {
        std::vector<int> pl { 60, 62, 64, 65, 67 };
        ArpSettings q; q.numSteps = 1;
        auto first = [&] (ArpAction a) { q.steps[0].action = (int) a; StepArpEngine en; en.reset (q); return en.next (pl, q, key, rng, rb); };
        assert (first (ArpAction::Skip).notes.at (0) == 62);       // 60 übersprungen -> 62
        assert (first (ArpAction::OctUp).notes.at (0) == 72);
        assert (first (ArpAction::OctDown).notes.at (0) == 48);
        assert (first (ArpAction::Mirror).notes.at (0) == 67);     // Position 0 gespiegelt = letzter Ton
        q.steps[0].action = (int) ArpAction::Next; q.steps[0].enabled = false;
        StepArpEngine en; en.reset (q);
        for (int i = 0; i < 5; ++i) { auto ev = en.next (pl, q, key, rng, rb); assert (ev.notes.empty() && ev.disabled && ! ev.skipped); }
        q.steps[0].enabled = true; q.steps[0].chance = 0.0f; en.reset (q);
        auto ev = en.next (pl, q, key, rng, rb);
        assert (ev.notes.empty() && ev.skipped && ! ev.disabled);
        // Skip läuft weiter durch den Pool (jeder zweite Ton)
        q.steps[0].chance = 1.0f; q.steps[0].action = (int) ArpAction::Skip; en.reset (q);
        std::vector<int> sk; for (int i = 0; i < 4; ++i) sk.push_back (en.next (pl, q, key, rng, rb).notes.at (0));
        assert ((sk == std::vector<int> { 62, 65, 60, 64 }));
    }
    // neue Arp-Modi: gültige Töne (oder -1 = Pause), Euklid hat Pausen, Spiegel/Umkehrung gehen unter den Grundton
    {
        const std::vector<int> ch { 60, 63, 67, 70 };
        for (int m = (int) ArpMode::Mirror; m <= (int) ArpMode::Probability; ++m)
        {
            const auto seq = buildArpSequence (ch, (ArpMode) m, 1, 42u);
            assert (! seq.empty());
            bool anyNote = false;
            for (int v : seq) { assert (v == -1 || (v >= 0 && v <= 127)); anyNote |= v >= 0; }
            assert (anyNote);
        }
        const auto eu = buildArpSequence (ch, ArpMode::Euclid, 1);
        assert (std::count (eu.begin(), eu.end(), -1) > 0);
        const auto mi = buildArpSequence (ch, ArpMode::Mirror, 1);
        assert (*std::min_element (mi.begin(), mi.end()) < 60);
        // Pause im Vorrat spielt nie (auch mit Oktave hoch)
        ArpSettings q; q.numSteps = 1; q.steps[0].action = (int) ArpAction::OctUp;
        StepArpEngine en; en.reset (q);
        const std::vector<int> pl { -1 };
        for (int i = 0; i < 4; ++i) assert (en.next (pl, q, key, rng, rb).notes.empty());
    }
    std::puts ("arp ok");
}
