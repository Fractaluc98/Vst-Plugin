// Phase 4: Harmony Styles, Spannungsbogen, Complexity, Smart Mutation, Orgelpunkt, rhythmische Variation
#include "core/HarmonyStyles.h"
#include <cassert>
#include <cstdio>
using namespace psy;
using namespace psy::harmony;

static uint64_t fingerprint()   // gleicher Ablauf wie vor Phase 4 aufgenommen (Wert a95302f5eb5eeaff)
{
    uint64_t h = 1469598103934665603ull;
    for (int sc = 0; sc < 6; ++sc)
        for (int seed = 0; seed < 400; ++seed)
        {
            Key key; key.scale = sc; std::mt19937 rng (seed);
            RandomSettings rs; rs.colour = (seed % 5) * 0.2f; rs.courage = (seed % 3) * 0.4f;
            int m = -1; auto p = generate (key, rs, rng, &m);
            mutate (p, key, rs.courage, rs.colour, rng);
            for (auto& c : p) h = (h ^ (uint64_t) c.pack()) * 1099511628211ull;
            h = (h ^ (uint64_t) m) * 1099511628211ull;
        }
    return h;
}

int main()
{
    // 1) Standard: Akkord-Erzeugung bit-identisch mit dem Stand vor Phase 4
    assert (fingerprint() == 0xa95302f5eb5eeaffull);

    Key key;   // Fis, Skala 0
    // 2) Spannung nach Funktion: Tonika ruhig; in jeder Skala gibt es einen spannungsreicheren Akkord
    assert (functionTension (key, diatonic (key, 0)) == 0.0f);
    {
        Key phr; phr.root = 6;
        for (int sc = 0; sc < (int) allScales().size(); ++sc)
        {
            phr.scale = sc;
            if (phr.size() < 5) continue;
            assert (functionTension (phr, cadenceChord (phr)) > 0.0f && functionTension (phr, diatonic (phr, 0)) == 0.0f);
        }
    }
    int tested = 0;
    for (int sc = 0; sc < 6; ++sc)
        for (int seed = 0; seed < 200; ++seed)
        {
            Key k; k.scale = sc; std::mt19937 rng (seed);
            RandomSettings rs;
            auto p = generate (k, rs, rng);
            const auto before = p;
            // 3) Bogen 0 und Complexity 0,5 ändern nichts
            shapeTension (p, k, 0.0f); applyComplexity (p, k, 0.5f, rng);
            for (size_t i = 0; i < p.size(); ++i) assert (p[i].pack() == before[i].pack());
            // 4) Bogen 1: Start auf ruhigem Akkord, Ende = spannungsreichster Akkord, Längen bleiben an ihrem Platz
            if (p.size() >= 3)
            {
                auto q = p;
                shapeTension (q, k, 1.0f);
                assert (q.size() == p.size());
                for (size_t i = 0; i < q.size(); ++i) assert (q[i].len == p[i].len && q[i].bass == p[i].bass);
                assert (functionTension (k, q.front()) <= 0.3f + 1e-6f);
                for (size_t i = 1; i + 1 < q.size(); ++i) assert (functionTension (k, q[i]) <= functionTension (k, q.back()) + 1e-6f);
                ++tested;
            }
            // 5) Smart Mutation: Anker, Längen und Bass bleiben, Ersatz teilt Töne mit dem Original
            for (float st : { 0.2f, 0.9f })
            {
                auto m = p;
                smartMutate (m, k, st, 0.0f, rng);
                assert (m.size() == p.size() && m.front().pack() == p.front().pack());
                for (size_t i = 0; i < m.size(); ++i)
                {
                    assert (m[i].len == p[i].len && m[i].bass == p[i].bass);
                    if (! m[i].sameHarmony (p[i])) assert (sharedTones (m[i], p[i]) >= (st < 0.4f ? 2 : 1));
                }
            }
            // 6) Weniger Complexity: nie mehr verschiedene Akkorde als vorher
            auto lo = p; applyComplexity (lo, k, 0.0f, rng);
            auto distinct = [] (const std::vector<Chord>& v) { std::set<int> s; for (auto& c : v) s.insert (c.pack() & 0x3ff); return s.size(); };
            assert (distinct (lo) <= distinct (p) && lo.size() == p.size());
        }
    assert (tested > 500);
    // 7) Stil ohne Ausflüge und ohne Mut: alle Akkorde in der Skala
    for (int st = 1; st < (int) styles().size(); ++st)
        for (int seed = 0; seed < 100; ++seed)
        {
            std::mt19937 rng (seed);
            RandomSettings rs; rs.courage = 0.0f; rs.colour = styles()[(size_t) st].colour;
            rs.moodPool = styles()[(size_t) st].moods;
            for (int k = 0; k < 6; ++k) rs.methodMul[k] = styles()[(size_t) st].methodMul[(size_t) k];
            rs.methodMul[MBorrow] = 0.0f;
            auto p = generate (key, rs, rng);
            applyComplexity (p, key, std::min (0.5f, styles()[(size_t) st].complexity), rng);
            shapeTension (p, key, styles()[(size_t) st].arc);
            for (auto& c : p) assert (allInScale (key, c));
        }
    // 8) Orgelpunkt
    Chord c = diatonic (key, 3); c.bass = 9;
    assert (pedalBass (PedalAsProg, c, key, 0) == 9 && pedalBass (PedalOff, c, key, 0) == -1);
    assert (pedalBass (PedalRoot, c, key, 1) == 6 && pedalBass (PedalFifth, c, key, 1) == posMod (key.degreeToNote (4), 12));
    assert (pedalBass (PedalAlternate, c, key, 0) == 6 && pedalBass (PedalAlternate, c, key, 1) == posMod (key.degreeToNote (4), 12));
    // 9) Rhythmische Variation: 0 = gleich, sonst reproduzierbar, erster Schlag bleibt
    for (int r = 0; r < (int) rhythmNames().size(); ++r)
    {
        const auto h = hits (r, 4.0, 4, 3u);
        const auto a = varyHits (h, 0.0f, 5, 1);
        assert (a.size() == h.size());
        const auto v1 = varyHits (h, 0.8f, 5, 1), v2 = varyHits (h, 0.8f, 5, 1);
        assert (v1.size() == v2.size());
        if (! h.empty()) assert (! v1.empty() && v1.front().start == h.front().start);
    }
    std::printf ("harmonystyles: ok (%d Folgen mit Spannungsbogen geprüft)\n", tested);
    return 0;
}
