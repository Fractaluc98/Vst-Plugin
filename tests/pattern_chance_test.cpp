// Phase 7: Play Probability und Velocity Variance im Pattern – Format bleibt abwärtskompatibel
#include "core/FractalucBassPresets.h"
#include "core/Pattern.h"
#include <cassert>
#include <cstdio>
using namespace psy;
int main()
{
    // 1) Alle Presets: Standard schreibt weiterhin exakt v3 (gleiche Strings wie vorher, Roundtrip identisch)
    int n = 0;
    for (const auto& bp : bassPresets())
    {
        Pattern p;
        assert (Pattern::deserialise (bp.pattern, p));
        const auto s = p.serialise();
        assert (s.rfind ("v3 ", 0) == 0);
        Pattern q; assert (Pattern::deserialise (s, q) && q.serialise() == s);
        ++n;
    }
    // 2) Alte Formate (ohne Tag, v2) bleiben lesbar
    Pattern old;
    assert (Pattern::deserialise ("2 1 0 0.8 1 0 0 0 0 0.8 1 0 0", old) && old.length() == 2 && old.steps[0].prob == 1.0f);
    assert (Pattern::deserialise ("v2 1 1 3 0.7 0.5 0 0 2", old) && old.steps[0].ratchet == 2 && old.steps[0].velVar == 0.0f);
    // 3) v4: Wahrscheinlichkeit/Streuung werden gespeichert und gelesen
    Pattern p; p.steps.assign (16, {});
    for (int i = 0; i < 16; ++i) { p.steps[(size_t) i].on = true; p.steps[(size_t) i].gate = 0.5f; p.steps[(size_t) i].velocity = 0.8f; }
    p.steps[3].prob = 0.0f; p.steps[5].prob = 0.5f; p.steps[7].velVar = 0.5f;
    const auto s4 = p.serialise();
    assert (s4.rfind ("v4 ", 0) == 0);
    Pattern r; assert (Pattern::deserialise (s4, r));
    assert (r.steps[3].prob == 0.0f && std::abs (r.steps[5].prob - 0.5f) < 1e-6f && std::abs (r.steps[7].velVar - 0.5f) < 1e-6f);
    // 4) Export: Wahrscheinlichkeit 0 spielt nie, 0,5 etwa jedes zweite Mal; gleicher Seed = gleiches Ergebnis
    Key key;
    const auto a = patternToNotes (p, key, 7, 64, 1.0, 1234u), b = patternToNotes (p, key, 7, 64, 1.0, 1234u);
    assert (a.size() == b.size());
    int s3 = 0, s5 = 0, varied = 0;
    for (size_t i = 0; i < a.size(); ++i)
    {
        assert (a[i].startSteps == b[i].startSteps && a[i].velocity == b[i].velocity);
        const int step = (int) a[i].startSteps % 16;
        if (step == 3) ++s3;
        if (step == 5) ++s5;
        if (step == 7 && std::abs (a[i].velocity - 0.8f) > 1e-4f) ++varied;
        if (step != 7) assert (a[i].velocity == 0.8f);
    }
    assert (s3 == 0 && s5 > 16 && s5 < 48 && varied > 40);
    // 5) ohne Wahrscheinlichkeit: Seed egal, Ergebnis wie bisher
    Pattern plain = p; plain.steps[3].prob = plain.steps[5].prob = 1.0f; plain.steps[7].velVar = 0.0f;
    assert (patternToNotes (plain, key, 7, 4, 1.0, 1u).size() == patternToNotes (plain, key, 7, 4).size());
    std::printf ("pattern_chance: ok (%d Presets unverändert)\n", n);
    return 0;
}
