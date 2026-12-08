// Phase 1: Bass-Velocity 100 % in der Ausgabe – Rolls behalten ihre Rampe, Töne/Längen/Presets unverändert
#include "core/FractalucBassPresets.h"
#include "core/Pattern.h"
#include <cassert>
#include <cmath>
#include <cstdio>
using namespace psy;
int main()
{
    int normal = 0, rolls = 0, presets = 0;
    for (const auto* list : { &fractalucBassPresets(), &generatedBassPresets() })
        for (const auto& bp : *list)
        {
            Pattern p;
            if (! Pattern::deserialise (bp.pattern, p)) continue;
            ++presets;
            const auto before = p.serialise();
            for (const auto& q : { withFullBassVelocity (p), withFullBassVelocity (withStandardBassLength (p)) })
            {
                assert (q.length() == p.length());
                for (int i = 0; i < p.length(); ++i)
                {
                    const auto& a = p.steps[(size_t) i];
                    const auto& b = q.steps[(size_t) i];
                    assert (a.on == b.on && a.degree == b.degree && a.ratchet == b.ratchet && a.legato == b.legato && a.subSet == b.subSet);
                    if (! a.on) continue;
                    if (std::abs (a.ratchet) <= 1) { assert (b.velocity == 1.0f); ++normal; }
                    else
                    {
                        assert (b.velocity == a.velocity);
                        for (int k = 0; k < std::abs (a.ratchet); ++k) assert (ratchetSubVelocity (q, i, k) == ratchetSubVelocity (p, i, k));   // Rampe identisch
                        ++rolls;
                    }
                }
            }
            assert (withFullBassVelocity (p).steps.size() == p.steps.size());
            assert (p.serialise() == before);   // Original-Pattern unverändert
        }
    // Gleiche Noten, Zeiten und Längen in der MIDI-Liste; nur Velocity normaler Noten = 1
    Pattern p;
    Pattern::deserialise (fractalucBassPresets().front().pattern, p);
    Key key;
    const auto a = patternToNotes (p, key, 7);
    const auto b = patternToNotes (withFullBassVelocity (p), key, 7);
    assert (a.size() == b.size());
    for (size_t i = 0; i < a.size(); ++i) assert (a[i].note == b[i].note && a[i].startSteps == b[i].startSteps && a[i].lengthSteps == b[i].lengthSteps);
    std::printf ("bassvelocity: %d Presets, %d normale Noten auf 100 %%, %d Roll-Noten unverändert\n", presets, normal, rolls);
    return 0;
}
