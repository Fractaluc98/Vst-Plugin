// Stabilität: zufällige und extreme Einstellungen (Grenzwerte, Grundton 0/127, alle Skalen)
// dürfen nie abstürzen und liefern immer gültige MIDI-Daten.
#include "core/Generators.h"
#include "core/Helix.h"
#include "core/ChordDetect.h"
#include "core/Journey.h"
#include "core/Voices.h"
#include "core/Scales.h"
#include <cassert>
#include <iostream>
#include <random>
#include <cstdlib>
using namespace psy;
int main()
{
    std::mt19937 r (99);
    auto u = [&] { return std::uniform_real_distribution<float> (0.0f, 1.0f) (r); };
    auto pick = [&] (int n) { return (int) (r() % (unsigned) n); };
    const int nScales = (int) allScales().size();
    const double steps[] = { 1.0 / 16, 1.0 / 12, 0.125, 0.25, 0.5, 1.0, 2.0, 4.0, 0.37 };
    long notes = 0;
    for (int it = 0; it < 4000; ++it)
    {
        Key k; k.root = pick (12); k.scale = pick (nScales);
        const int root = (it % 7 == 0) ? 0 : (it % 7 == 1) ? 127 : 24 + pick (80);
        gen::Intelligence g; g.intelligence = u(); g.creativity = u(); g.chaos = u(); g.evolution = u(); g.density = u(); g.tension = u(); g.space = pick (3);
        std::vector<gen::Slot> slots (4);
        for (auto& s : slots)
        {
            s.on = u() > 0.2f; s.type = pick (gen::NumTypes); s.output = pick (4); s.stepBeats = steps[pick (9)];
            s.octave = pick (7) - 3; s.velocity = u(); s.density = u(); s.prob = u(); s.creativity = u(); s.chaos = u(); s.evolution = u();
            s.intervalRange = 1 + pick (12); s.gate = u(); s.swing = u() * 0.5f; s.humanize = u(); s.offsetBeats = u() * 4.0; s.phase = u();
            s.combine = pick (5); s.seed = r(); s.pass = pick (50);
        }
        const std::vector<bool> mute { u() > 0.8f, false, u() > 0.8f, false }, solo { false, u() > 0.9f, false, false };
        for (auto& tr : gen::renderAll (root, slots, mute, solo, g, k))
            for (auto& e : tr)
            {
                assert (e.length > 0.0 && e.start >= 0.0 && e.vel > 0.0f && e.vel <= 1.0f);
                for (int x : e.notes) { assert (x >= 0 && x <= 127); ++notes; }
            }
        helix::Settings h; h.mode = pick (4); h.direction = pick (4); h.octRange = 1 + pick (4); h.interval = 1 + pick (8);
        h.noteProb = u(); h.repetition = u(); h.density = u(); h.stepBeats = steps[pick (9)]; h.gate = u(); h.swing = u() * 0.5f;
        h.velCurve = u(); h.rhythmProb = u(); h.stepBeatsB = steps[pick (9)]; h.octA = pick (5) - 2; h.octB = pick (5) - 2; h.intervalB = 1 + pick (8);
        h.seed = r(); h.pass = pick (50);
        for (auto& e : helix::render (root, h, k)) { assert (e.note >= 0 && e.note <= 127 && e.length > 0.0 && e.vel > 0.0f && e.vel <= 1.0f); ++notes; }
        // Stern-Reise mit allen Skalen-Modi, Chaos und Durchläufen
        journey::Settings js; js.stepBeats = steps[pick (9)]; js.barsPerChapter = pick (5); js.chapterMask = 1u + (unsigned) pick (127);
        js.scaleMode = pick (3); js.chaos = u(); js.seed = r(); js.pass = pick (30); js.softCluster = u() > 0.5f;
        if (it % 8 == 0)
            for (auto& e : journey::build (root, js, k)) { assert (e.length > 0.0 && e.start >= 0.0); for (int x : e.notes) { assert (x >= 0 && x <= 127); ++notes; } }
        // Stimmen: Motiv + viele Evolutionsschritte
        std::vector<int> lead;
        for (int v = 0; v < 5; ++v)
        {
            voices::Settings vs; vs.type = pick (voices::NumTypes); vs.loopLen = 2 + pick (31); vs.prob = u(); vs.density = u(); vs.chaos = u();
            vs.interval = pick ((int) voices::intervalNames().size()); vs.octave = pick (5) - 2;
            auto m = voices::buildMotif (root, vs, k, r(), lead);
            assert (! m.empty());
            if (v == 0) lead = m;
            for (int e = 0; e < 6; ++e) voices::evolve (m, root, vs, k, r);
            for (int x : m) assert (x == -1 || (x >= 0 && x <= 127));
        }
        std::vector<int> held; const int nh = pick (7);
        for (int i = 0; i < nh; ++i) held.push_back (pick (128));
        const auto c = chord::detect (held);
        assert (nh == 0 ? c.root == -1 : (c.root >= 0 && c.root < 12));
        (void) chord::name (c);
    }
    std::cout << "stress ok, " << notes << " Noten geprüft\n";
}
