// Bass-Fill (Phase 2): eigenständige Fill-Logik – Bereich exakt, Kick frei, Handwerte geschützt, Charaktere unterscheidbar,
// raster-unabhängig, reproduzierbar, keine Überlappungen. Gemessen auch an der echten Notenausgabe (patternToNotes).
#include "core/BassFill.h"
#include <cassert>
#include <cstdio>
#include <set>
using namespace psy;

static Pattern bassBase (int len, int spb)
{
    Pattern p; p.steps.assign ((size_t) len, Step {});
    for (int i = 0; i < len; ++i)
        if (i % spb) { auto& s = p.steps[(size_t) i]; s.on = true; s.degree = (i * 5) % 3; s.gate = 0.925f; s.velocity = 1.0f; }
    return p;
}
static bool sameStep (const Step& a, const Step& b)
{
    return a.on == b.on && a.degree == b.degree && a.velocity == b.velocity && a.gate == b.gate && a.legato == b.legato
        && a.locked == b.locked && a.ratchet == b.ratchet && a.subSet == b.subSet && a.sub == b.sub && a.trill == b.trill
        && a.chroma == b.chroma && a.manual == b.manual && a.prob == b.prob && a.velVar == b.velVar;
}
static std::string sig (const Pattern& p, int from, int to)
{
    std::string s;
    for (int i = from; i < to; ++i) { const auto& t = p.steps[(size_t) i]; s += t.on ? ("[" + std::to_string (t.degree) + "r" + std::to_string (t.ratchet) + "]") : "."; }
    return s;
}

int main()
{
    for (int spb : { 4, 8, 3 })
    {
        const int len = spb * 8;
        for (int beats = 1; beats <= 4; ++beats)
            for (int c = 0; c < bassfill::kCharacters; ++c)
            {
                Pattern base = bassBase (len, spb), p = base;
                bassfill::Params prm; prm.character = c; prm.stepsPerBeat = spb; prm.scaleSize = 7; prm.homeDegree = 0; prm.seed = 99;
                const int b0 = bassfill::regionBegin (len, beats, spb);
                assert (b0 == len - beats * spb);
                const auto r = bassfill::apply (p, b0, len, prm);
                assert (r.notes > 0);
                for (int i = 0; i < b0; ++i) assert (sameStep (p.steps[(size_t) i], base.steps[(size_t) i]));   // nichts davor
                for (int i = b0; i < len; ++i) if (i % spb == 0) assert (! p.steps[(size_t) i].on);            // Kick frei
                // reproduzierbar
                Pattern q = base; bassfill::apply (q, b0, len, prm);
                assert (sig (p, 0, len) == sig (q, 0, len));
                // Notenausgabe: keine Überlappung, nichts über das Pattern-Ende
                Key key; key.root = 0; key.scale = 0;
                const auto ev = patternToNotes (p, key, 0);
                for (size_t i = 0; i < ev.size(); ++i)
                {
                    assert (ev[i].startSteps + ev[i].lengthSteps <= len + 1e-9);
                    if (i + 1 < ev.size() && ev[i + 1].startSteps > ev[i].startSteps)
                        assert (ev[i].startSteps + ev[i].lengthSteps <= ev[i + 1].startSteps + 1e-9);
                }
                for (auto& s : p.steps) assert (! s.on || s.velocity > 0.0f);
            }
    }
    // Charaktere sind in der Notenausgabe deutlich verschieden (4 Beats, 1/16)
    {
        std::set<std::string> sigs;
        for (int c = 0; c < bassfill::kCharacters; ++c)
        {
            Pattern p = bassBase (32, 4);
            bassfill::Params prm; prm.character = c; prm.seed = 7;
            bassfill::apply (p, 16, 32, prm);
            sigs.insert (sig (p, 16, 32));
        }
        assert ((int) sigs.size() == bassfill::kCharacters);
    }
    // Verdichtung: Steigend wird zum Ende dichter; Rolls entstehen nur im letzten Beat und mit Rampe
    {
        Pattern p = bassBase (32, 4);
        bassfill::Params prm; prm.character = bassfill::Rising; prm.seed = 3;
        bassfill::apply (p, 16, 32, prm);
        int first = 0, last = 0;
        for (int i = 16; i < 20; ++i) first += p.steps[(size_t) i].on;
        for (int i = 28; i < 32; ++i) last += p.steps[(size_t) i].on;
        assert (last >= first);
        Pattern r = bassBase (32, 4);
        prm.character = bassfill::Rolls;
        bassfill::apply (r, 16, 32, prm);
        int rolls = 0;
        for (int i = 0; i < 28; ++i) assert (std::abs (r.steps[(size_t) i].ratchet) <= 1);
        for (int i = 28; i < 32; ++i) if (r.steps[(size_t) i].ratchet == 4) { ++rolls; assert (r.steps[(size_t) i].subSet); }
        assert (rolls >= 1);
    }
    // Handwerte und gesperrte Noten bleiben
    {
        Pattern p = bassBase (32, 4);
        p.steps[25].manual = true; p.steps[25].velocity = 0.37f; p.steps[25].degree = 3;
        p.steps[26].locked = true; p.steps[26].degree = 2;
        const Step m = p.steps[25], l = p.steps[26];
        bassfill::Params prm; prm.character = bassfill::Octaves; prm.seed = 5;
        bassfill::apply (p, 24, 32, prm);
        assert (sameStep (p.steps[25], m) && sameStep (p.steps[26], l));
    }
    // Kick-Platz mit vorhandener Note bleibt unberührt (wird nie angefasst)
    {
        Pattern p = bassBase (32, 4);
        p.steps[28].on = true; p.steps[28].degree = 4;
        const Step k = p.steps[28];
        bassfill::Params prm; prm.character = bassfill::Rising; prm.seed = 5;
        bassfill::apply (p, 24, 32, prm);
        assert (sameStep (p.steps[28], k));
    }
    // Platzierung: „Am Ende“ = nur der letzte Bereich; „Jeder Takt“ / „Alle 2 Takte“ nur bewusst
    {
        assert (bassfill::barEnds (64, 16, 0) == std::vector<int> ({ 64 }));
        assert (bassfill::barEnds (64, 16, 1) == std::vector<int> ({ 32, 64 }));
        assert (bassfill::barEnds (64, 16, 2) == std::vector<int> ({ 16, 32, 48, 64 }));
        Pattern base = bassBase (64, 4), p = base;
        bassfill::Params prm; prm.character = bassfill::Melodic; prm.seed = 11;
        bassfill::applyAtBarEnds (p, prm, 2, 16, 0);
        for (int i = 0; i < 56; ++i) assert (sameStep (p.steps[(size_t) i], base.steps[(size_t) i]));
    }
    // Zuordnung Auswahlfeld
    assert (bassfill::characterFromFillType (0, 1) == -1);
    assert (bassfill::characterFromFillType (9, 1) == bassfill::Melodic && bassfill::characterFromFillType (15, 1) == bassfill::StopGo);
    assert (bassfill::characterFromFillType (1, 42) == bassfill::characterFromFillType (1, 42));
    std::printf ("bassfill: ok\n");
}
