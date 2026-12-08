// Phase 6: Akkord-Ebene – aus = nichts, an = nur zusätzliche Töne, in der Skala bei Skalentönen
#include "core/ChordLayer.h"
#include <cassert>
#include <cstdio>
using namespace psy;
using namespace psy::chordlayer;
int main()
{
    int checked = 0;
    for (int sc = 0; sc < (int) allScales().size(); ++sc)
    {
        Key key; key.scale = sc;
        for (int note = 30; note < 100; ++note)
        {
            Settings off;
            assert (addedNotes (key, note, off).empty());
            for (int t = 0; t < NumTypes; ++t)
                for (int pos = 0; pos < 2; ++pos)
                {
                    Settings s; s.on = true; s.type = t; s.position = pos;
                    const auto a = addedNotes (key, note, s);
                    assert (! a.empty());
                    for (int n : a)
                    {
                        assert (n != note);
                        if (pos == 0) assert (n > note); else assert (n < note);
                        if (key.isInScale (note)) assert (key.isInScale (n));
                    }
                    ++checked;
                }
        }
    }
    Settings s; s.on = true;
    s.density = Every;    assert (shouldLayer (s, 0.25) && shouldLayer (s, 1.0));
    s.density = OnBeats;  assert (! shouldLayer (s, 0.25) && shouldLayer (s, 3.0));
    s.density = BarStart; assert (! shouldLayer (s, 3.0) && shouldLayer (s, 8.0));
    s.on = false;         assert (! shouldLayer (s, 0.0));
    std::printf ("chordlayer: ok (%d Fälle)\n", checked);
    return 0;
}
