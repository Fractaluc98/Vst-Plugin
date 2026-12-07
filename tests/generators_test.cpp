// Multi-Generator-Engine: jeder Generator × jeder Output-Modus × jeder Tonraum liefert gültige MIDI-Daten,
// Tempi sind unabhängig, Kombi-Modi wirken, keine doppelten/überlappenden gleichen Töne.
#include "core/Generators.h"
#include "core/Scales.h"
#include <cassert>
#include <iostream>
#include <set>
using namespace psy;
using namespace psy::gen;
static void checkClean (const std::vector<Event>& ev, double cycle)
{
    for (size_t i = 0; i < ev.size(); ++i)
    {
        assert (! ev[i].notes.empty() && ev[i].length > 0.0 && ev[i].start >= 0.0 && ev[i].start < cycle + 1e-9);
        assert (ev[i].vel > 0.0f && ev[i].vel <= 1.0f);
        for (int x : ev[i].notes) assert (x >= 0 && x <= 127);
        for (size_t j = i + 1; j < ev.size(); ++j)
            for (int x : ev[j].notes)
                if (std::find (ev[i].notes.begin(), ev[i].notes.end(), x) != ev[i].notes.end())
                    assert (ev[j].start >= ev[i].start + ev[i].length - 1e-9);
    }
}
int main()
{
    Key k; k.root = 6; k.scale = scaleIndexByName ("Phrygisch");
    Intelligence g;
    int total = 0;
    for (int space = 0; space < 3; ++space)
        for (int type = 0; type < NumTypes; ++type)
            for (int out = 0; out < 4; ++out)
                for (uint32_t seed = 1; seed < 6; ++seed)
                    for (int pass = 0; pass < 3; ++pass)
                    {
                        g.space = space;
                        Slot s; s.type = type; s.output = out; s.seed = seed; s.pass = pass;
                        const auto ev = render (54, s, g, k);
                        assert (! ev.empty());
                        checkClean (ev, s.cycleBeats);
                        if (space == StrictScale && ! chromaticType (type))
                            for (auto& e : ev) for (int x : e.notes) assert (k.isInScale (x));
                        if (out == Harmony) { bool chord = false; for (auto& e : ev) chord |= e.notes.size() >= 2; assert (chord); }
                        if (out == Rhythm) { std::set<int> pcs; for (auto& e : ev) for (int x : e.notes) pcs.insert (posMod (x, 12)); assert (pcs.size() <= 3); }
                        total += (int) ev.size();
                    }
    // eigene Geschwindigkeit: 1/32 hat mehr Noten als 1/4
    Slot fast; fast.stepBeats = rateBeats (5); fast.density = 1.0f; Slot slow = fast; slow.stepBeats = rateBeats (2);
    g.space = StrictScale;
    assert (render (54, fast, g, k).size() > render (54, slow, g, k).size() * 3);
    // 1/64 bleibt begrenzt (max. 1024 Schritte)
    Slot ff; ff.stepBeats = rateBeats (6) * multFactor (0); assert (render (54, ff, g, k).size() <= 1024);
    // Mute/Solo + Response: antwortet nur in den Pausen des Slots davor
    std::vector<Slot> slots (4);
    for (int i = 0; i < 4; ++i) { slots[(size_t) i].type = i; slots[(size_t) i].seed = 3 + i; }
    slots[1].combine = Response; slots[1].stepBeats = 0.125;
    auto all = renderAll (54, slots, { false, false, false, false }, { false, false, false, false }, g, k);
    for (auto& e : all[1])
        for (auto& l : all[0]) assert (! (e.start >= l.start - 1e-9 && e.start < l.start + l.length - 1e-6));
    auto muted = renderAll (54, slots, { false, false, true, false }, { false, false, false, false }, g, k);
    assert (muted[2].empty() && ! muted[0].empty());
    auto solo = renderAll (54, slots, { false, false, false, false }, { false, false, false, true }, g, k);
    assert (solo[0].empty() && solo[1].empty() && solo[2].empty() && ! solo[3].empty());
    // Follow: Tonhöhe folgt dem Slot davor
    slots[1].combine = Follow;
    auto fol = renderAll (54, slots, { false, false, false, false }, { false, false, false, false }, g, k);
    assert (! fol[1].empty());
    // Evolution: andere Durchläufe -> anderes Ergebnis, Durchlauf 4 bei wenig Evolution = Original
    Slot ev0; ev0.evolution = 0.8f; Slot ev1 = ev0; ev1.pass = 2;
    g.evolution = 0.5f;
    const auto a = render (54, ev0, g, k), b = render (54, ev1, g, k);
    bool differ = a.size() != b.size(); for (size_t i = 0; ! differ && i < a.size(); ++i) differ = a[i].notes != b[i].notes;
    assert (differ);
    std::cout << "generators ok (" << total << " Noten geprüft)\n";
}
