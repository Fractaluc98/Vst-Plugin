#include "core/FractalucBassPresets.h"
#include "core/Pattern.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
using namespace psy;
int main()
{
    int changed = 0, kept = 0;
    for (const auto* list : { &fractalucBassPresets(), &generatedBassPresets() })
        for (const auto& bp : *list)
        {
            Pattern p;
            if (! Pattern::deserialise (bp.pattern, p)) continue;
            const auto q = withStandardBassLength (p);
            assert (q.length() == p.length());
            for (int i = 0; i < p.length(); ++i)
            {
                const auto& a = p.steps[(size_t) i];
                const auto& b = q.steps[(size_t) i];
                assert (a.on == b.on && a.degree == b.degree && a.velocity == b.velocity && a.ratchet == b.ratchet && a.legato == b.legato);
                if (! a.on) continue;
                const bool normal = std::abs (a.ratchet) <= 1 && ! a.legato && a.gate >= 0.85f - 1e-4f && a.gate <= 1.0f + 1e-4f;
                if (normal) { assert (std::abs (b.gate - kStandardBassGate) < 1e-6f); ++changed; }
                else { assert (b.gate == a.gate); ++kept; }   // kürzere/längere Noten, Rolls, Glides unverändert
            }
            if (std::strcmp (bp.name, "Hi-Tech 1") == 0)
                for (auto& s : q.steps) if (s.on) assert (std::abs (s.gate - 0.925f) < 1e-6f);   // Referenz bleibt exakt
        }
    std::printf ("basslength ok (%d angeglichen, %d unverändert)\n", changed, kept);
}
