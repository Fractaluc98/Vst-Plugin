// Alle Bassline-Presets (eigene + Generator) lassen sich laden; Skalen existieren; Raster gültig.
#include "core/Pattern.h"
#include "core/Scales.h"
#include "core/FractalucBassPresets.h"
#include <cassert>
#include <iostream>
using namespace psy;
int main()
{
    int own = (int) fractalucBassPresets().size(), withScale = 0;
    for (auto& bp : bassPresets())
    {
        Pattern p;
        if (! Pattern::deserialise (bp.pattern, p)) { std::cout << "defekt: " << bp.name << std::endl; assert (false); }
        assert (p.length() > 0);
        int on = 0; for (auto& s : p.steps) on += s.on ? 1 : 0;
        assert (on > 0);
        if (bp.scale != nullptr) { assert (scaleIndexByName (bp.scale) >= 0); ++withScale; }
        assert (bp.rate == -1 || bp.rate == 2 || bp.rate == 3 || bp.rate == 5);
    }
    assert (withScale == own);
    std::cout << own << " eigene + " << generatedBassPresets().size() << " Generator-Presets ok\n";
}
