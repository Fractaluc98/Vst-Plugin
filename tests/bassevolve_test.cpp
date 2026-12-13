// Bass-Evolve (13.12.): flache Bassline Stufe für Stufe aufbauen – Anzahl, Weite, Auswahl, Sperren, Vorgeschmack, reproduzierbar
#include "core/BassEvolve.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
using namespace psy;

static Pattern flatRolling (int bars)
{
    Pattern p; p.steps.assign ((size_t) (16 * bars), Step {});
    for (int i = 0; i < p.length(); ++i)
        if (i % 4 != 0) { auto& s = p.steps[(size_t) i]; s.on = true; s.degree = 0; s.gate = 0.9f; s.velocity = 1.0f; }   // Kick frei, 3 Bassnoten
    return p;
}
static int diffs (const Pattern& a, const Pattern& b)
{
    int d = 0;
    for (int i = 0; i < a.length(); ++i) if (a.steps[(size_t) i].degree != b.steps[(size_t) i].degree || a.steps[(size_t) i].chroma != b.steps[(size_t) i].chroma) ++d;
    return d;
}
int main()
{
    const auto base = flatRolling (2);
    BassEvolveSettings s;
    // 1 Note, Halbton, mittlere Noten: genau eine Note bewegt sich um ±1 Halbton, nur mittlere Note im Beat
    s.notes = 1; s.move = BassEvolveSettings::Semitone; s.where = BassEvolveSettings::Middle;
    for (uint32_t seed = 1; seed < 200; ++seed)
    {
        const auto p = bassEvolveOnce (base, base, s, 1, 7, seed);
        assert (diffs (p, base) == 1);
        for (int i = 0; i < p.length(); ++i)
            if (p.steps[(size_t) i].chroma != 0)
            {
                assert (i % 4 == 2);                       // mittlere Note (Step 2 von 1,2,3)
                assert (std::abs (p.steps[(size_t) i].chroma) == 1 && p.steps[(size_t) i].degree == 0);
            }
        for (int i = 0; i < p.length(); ++i) assert (p.steps[(size_t) i].on == base.steps[(size_t) i].on);   // Rhythmus bleibt
    }
    // erste Note im Beat bleibt immer Grundton, Sperren und Handwerte bleiben
    {
        auto b = base; b.steps[3].locked = true; b.steps[7].manual = true;
        BassEvolveSettings w; w.notes = 16; w.move = BassEvolveSettings::Octave; w.where = BassEvolveSettings::Anywhere;
        for (uint32_t seed = 1; seed < 100; ++seed)
        {
            const auto p = bassEvolveStage (b, 4, w, 7, seed);
            for (int i = 0; i < p.length(); ++i)
                if (i % 4 == 1 || i == 3 || i == 7) assert (p.steps[(size_t) i].degree == 0 && p.steps[(size_t) i].chroma == 0);
            for (int i = 0; i < p.length(); ++i) assert (std::abs (p.steps[(size_t) i].degree) <= 14);   // max. 2 Oktaven weg
        }
    }
    // Richtung: nur hoch
    {
        BassEvolveSettings u; u.notes = 4; u.move = BassEvolveSettings::ScaleStep; u.dir = BassEvolveSettings::Up; u.where = BassEvolveSettings::Anywhere;
        const auto p = bassEvolveOnce (base, base, u, 4, 7, 42);
        for (auto& st : p.steps) assert (st.degree >= 0);
        assert (diffs (p, base) == 4);
    }
    // Aufbau: mehr Stufen = mehr Veränderung (im Mittel), reproduzierbar
    {
        BassEvolveSettings c; c.notes = 1; c.grow = 1; c.move = BassEvolveSettings::ScaleStep; c.where = BassEvolveSettings::Anywhere;
        long d1 = 0, d4 = 0;
        for (uint32_t seed = 1; seed < 200; ++seed)
        {
            d1 += diffs (bassEvolveStage (base, 1, c, 7, seed), base);
            d4 += diffs (bassEvolveStage (base, 4, c, 7, seed), base);
            assert (bassEvolveStage (base, 3, c, 7, seed).serialise() == bassEvolveStage (base, 3, c, 7, seed).serialise());
        }
        assert (d4 > 2 * d1);
        assert (bassEvolveCycle (base, 0, c, 7, 5).serialise() == base.serialise());
    }
    // Vorgeschmack: höchstens 2 Änderungen, nur am Ende
    {
        BassEvolveSettings t; t.notes = 6; t.move = BassEvolveSettings::ScaleStep; t.where = BassEvolveSettings::Anywhere; t.hold = 2; t.teaser = true;
        for (uint32_t seed = 1; seed < 100; ++seed)
        {
            const auto plain = bassEvolveStage (base, 0, t, 7, seed);
            const auto teased = bassEvolveCycle (base, 1, t, 7, seed);   // Stufe 0, letzte Wiederholung
            assert (diffs (teased, plain) <= 2);
            for (int i = 0; i < base.length() - 8; ++i) assert (teased.steps[(size_t) i].degree == base.steps[(size_t) i].degree);
        }
    }
    std::printf ("bassevolve: alle Prüfungen bestanden\n");
    return 0;
}
