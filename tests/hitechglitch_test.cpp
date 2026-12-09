// Hitech-Glitch (Vorlage Hitech_16): 64stel-Rolls mit durchgehender Rampe, Triller mit oberem Nachbarton, Format v5
#include "core/BassStyles.h"
#include <cassert>
#include <cstdio>
using namespace psy;
int main()
{
    Pattern p; p.steps.assign (32, Step {});
    for (int i = 0; i < 32; ++i) if (i % 4) { p.steps[(size_t) i].on = true; p.steps[(size_t) i].degree = 0; p.steps[(size_t) i].gate = 0.8f; }
    // altes Format bleibt exakt v3, solange kein Triller genutzt wird
    assert (p.serialise().rfind ("v3 ", 0) == 0);
    std::mt19937 r (5);
    bass::hitechGlitch (p, {}, r, 4);
    int trillBeats = 0;
    for (int b = 0; b < 8; ++b)
    {
        assert (! p.steps[(size_t) (b * 4)].on);   // Kick-Platz bleibt frei
        for (int k = 1; k < 4; ++k)
        {
            const auto& s = p.steps[(size_t) (b * 4 + k)];
            assert (s.on && s.ratchet == 4 && s.subSet);
        }
        // Rampe über den ganzen Beat wie in der Vorlage (15 … 106)
        assert (std::abs (p.steps[(size_t) (b * 4 + 1)].sub[0] * 127.0f - 15.0f) < 0.5f);
        assert (std::abs (p.steps[(size_t) (b * 4 + 3)].sub[3] * 127.0f - 106.0f) < 0.5f);
        trillBeats += p.steps[(size_t) (b * 4 + 1)].trill != 0;
    }
    // Triller: im Export abwechselnd oberer Nachbarton und Grundton (oben zuerst)
    Key key; key.root = 11; key.scale = 8;   // H Phrygisch wie in der Vorlage (H -> C)
    Pattern t; t.steps.assign (4, Step {});
    for (int k = 1; k < 4; ++k) { auto& s = t.steps[(size_t) k]; s.on = true; s.ratchet = 4; s.trill = 1; }
    const auto notes = patternToNotes (t, key, 0);
    assert (notes.size() == 12);
    for (size_t i = 0; i < notes.size(); ++i) assert ((notes[i].note - notes[1].note) == (i % 2 == 0 ? 1 : 0));
    // Format v5 nur mit Triller, und es liest sich verlustfrei zurück
    const auto str = t.serialise();
    assert (str.rfind ("v5 ", 0) == 0);
    Pattern back; assert (Pattern::deserialise (str, back) && back.steps[2].trill == 1);
    std::printf ("hitechglitch: ok (%d Triller-Beats)\n", trillBeats);
}
