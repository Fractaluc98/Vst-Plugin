// 15.12.: gesperrte Noten bleiben beim Neu-Erzeugen exakt erhalten
#include "../src/core/Pattern.h"
#include "../src/core/NoteEdit.h"
#include <cassert>
#include <cstdio>
using namespace psy;
int main()
{
    Pattern a; a.steps.assign (16, Step {});
    a.steps[4] = Step {}; a.steps[4].on = true; a.steps[4].degree = 5; a.steps[4].gate = 3.0f; a.steps[4].locked = true;
    Pattern b; b.steps.assign (16, Step {});
    for (auto& s : b.steps) { s.on = true; s.degree = 0; s.gate = 0.8f; }
    b.steps[3].gate = 2.5f;                       // ragt in die gesperrte Note hinein
    keepLockedNotes (a, b);
    assert (b.steps[4].on && b.steps[4].locked && b.steps[4].degree == 5 && b.steps[4].gate == 3.0f);
    assert (! b.steps[5].on && ! b.steps[6].on);  // innerhalb der gesperrten Note frei
    assert (b.steps[7].on);
    assert (b.steps[3].gate < 1.0f);              // gekürzt
    Pattern c = b, d = b; keepLockedNotes (Pattern {}, c);   // ohne Sperren: unverändert
    assert (c.serialise() == d.serialise());
    // Raster 1/32 (Mausrad): 0.8 Steps -> eine Raste kürzer = 0.5 Steps (1/32), eine länger = 1.0 Steps
    {
        Pattern q; q.steps.assign (16, Step {});
        q.steps[0].on = true; q.steps[0].gate = 0.8f; q.steps[4].on = true;
        noteedit::changeLengthGrid (q, { 0 }, -1, 0.125, 0.25);
        assert (std::abs (q.steps[0].gate - 0.5f) < 1e-5f);
        noteedit::changeLengthGrid (q, { 0 }, 1, 0.125, 0.25);
        assert (std::abs (q.steps[0].gate - 1.0f) < 1e-5f);
        noteedit::changeLengthGrid (q, { 0 }, -5, 0.125, 0.25);
        assert (std::abs (q.steps[0].gate - 0.5f) < 1e-5f);   // nie kürzer als 1/32
    }
    std::puts ("locks ok");
}
