// Tests für die Akkord-Erweiterungen (ChordPlus.h)
#include "core/ChordPlus.h"
#include <cassert>
#include <cstdio>
#include <set>
using namespace psy;
using namespace psy::chordplus;

static std::set<int> pcs (const std::vector<int>& v) { std::set<int> s; for (int x : v) s.insert (posMod (x, 12)); return s; }

int main()
{
    Key key; key.root = 6; key.scale = 1;   // F# Moll
    std::mt19937 rng (7);
    auto prog = harmony::fromMood (key, 4, 0.0f, rng);
    assert (prog.size() >= 3);

    // ---------- Längen ----------
    // Knob-Stufen und alte Auswahl
    assert (std::abs (knobToBeats (stepToKnob (5)) - 4.0) < 1e-9);
    assert (stepOfOldChoice (0) == 3 && stepOfOldChoice (1) == 5 && stepOfOldChoice (2) == 7);
    for (int st = 0; st < numLenSteps; ++st) assert (knobToStep (stepToKnob (st)) == st);
    // neue Längen-Codes 5..7
    assert (harmony::lenToBeats (5, 4.0) == 1.0 && harmony::lenToBeats (6, 4.0) == 3.0 && harmony::lenToBeats (7, 4.0) == 6.0);
    assert (harmony::lenToBeats (0, 4.0) == 4.0 && harmony::lenToBeats (2, 99.0) == 4.0);   // alte Codes unverändert
    assert ((int) harmony::lenNames().size() == 8);
    for (int c = 1; c <= 7; ++c) assert (codeForBeats (harmony::lenToBeats (c, 4.0)) == c);
    {
        // Pro Akkord = exakt wie bisher
        std::array<double, 64> L {};
        LenSettings s; s.mode = LPerChord; s.knobBeats = 4.0;
        auto p = prog; p[0].len = 1; p[1].len = 3;
        const int n = computeLens (p, s, 0, L);
        assert (n == (int) p.size());
        for (int i = 0; i < n; ++i) assert (L[(size_t) i] == harmony::lenToBeats (p[(size_t) i].len, 4.0));
        // Fest: alle = Knob, außer gesperrte mit eigener Länge
        s.mode = LFixed; s.knobBeats = 3.0; p[1].locked = true;
        computeLens (p, s, 0, L);
        assert (L[0] == 3.0 && L[1] == 8.0);
        for (int i = 2; i < n; ++i) assert (L[(size_t) i] == 3.0);
    }
    {
        // Zufall: innerhalb Min..Max, quantisiert, jede Runde neu (oder gleich, wenn „jede Runde neu“ aus)
        LenSettings s; s.mode = LRandom; s.minStep = 3; s.maxStep = 7; s.intensity = 1.0f; s.quant = 2; s.seed = 99;
        std::set<double> seen;
        bool differs = false;
        std::array<double, 64> a {}, b {};
        for (int cyc = 0; cyc < 40; ++cyc)
        {
            computeLens (prog, s, cyc, a);
            computeLens (prog, s, cyc, b);
            for (size_t i = 0; i < prog.size(); ++i)
            {
                assert (a[i] == b[i]);                                     // deterministisch
                assert (a[i] >= 2.0 - 1e-9 && a[i] <= 8.0 + 1e-9);         // ½ Takt .. 2 Takte
                assert (std::abs (a[i] - std::round (a[i])) < 1e-9);       // auf Schläge quantisiert
                seen.insert (a[i]);
            }
            std::array<double, 64> c0 {};
            computeLens (prog, s, 0, c0);
            for (size_t i = 0; i < prog.size(); ++i) if (c0[i] != a[i]) differs = true;
        }
        assert (seen.size() >= 3 && differs);
        s.vary = false;
        std::array<double, 64> x {}, y {};
        computeLens (prog, s, 1, x); computeLens (prog, s, 17, y);
        for (size_t i = 0; i < prog.size(); ++i) assert (x[i] == y[i]);
        // Intensität 0: alles = Knob
        s.intensity = 0.0f; s.knobBeats = 4.0;
        computeLens (prog, s, 3, x);
        for (size_t i = 0; i < prog.size(); ++i) assert (x[i] == 4.0);
    }
    {
        // Muster und Progressiv: gültig, Progressiv fällt von lang nach kurz
        LenSettings s; s.mode = LPattern; s.knobBeats = 4.0; s.minStep = 1; s.maxStep = 9;
        std::array<double, 64> L {};
        for (int cyc = 0; cyc < 12; ++cyc) { computeLens (prog, s, cyc, L); for (size_t i = 0; i < prog.size(); ++i) assert (L[i] >= 1.0 && L[i] <= 16.0); }
        s.mode = LProgressive; s.vary = false;
        computeLens (prog, s, 0, L);
        for (size_t i = 1; i < prog.size(); ++i) assert (L[i] <= L[i - 1] + 1e-9);
        assert (L[0] > L[prog.size() - 1]);
    }
    {
        // Zufalls-Längen-Codes: gesperrte bleiben, Rest im Bereich
        auto p = prog; p[0].locked = true; p[0].len = 4;
        randomLenCodes (p, 3, 7, rng);
        assert (p[0].len == 4);
        for (size_t i = 1; i < p.size(); ++i) { const double b = harmony::lenToBeats (p[i].len, 4.0); assert (b >= 2.0 && b <= 8.0); }
        for (int k = 0; k < 30; ++k) { assert (mutateLenCode (p, 4.0, rng)); assert (p[0].len == 4); }
    }

    // ---------- Voicing / Spread ----------
    {
        const std::vector<int> v { 54, 57, 61, 64 };
        assert (applySpread (v, 0.5f) == v);                                       // Mitte = unverändert
        assert (postVoicing (v, 0, 0.5f, {}, 0, 0) == v);                          // alte Voicings + Spread Mitte = unverändert
        auto wide = applySpread (v, 1.0f), close = applySpread (v, 0.0f);
        assert (pcs (wide) == pcs (v) && pcs (close) == pcs (v));                  // Harmonie bleibt
        assert (wide.back() - wide.front() > v.back() - v.front());
        assert (close.back() - close.front() < 12);
        // monoton: je höher der Spread, desto weiter
        int last = -1;
        for (float s = 0.0f; s <= 1.001f; s += 0.05f)
        {
            auto r = applySpread (v, s);
            assert (pcs (r) == pcs (v));
            const int span = r.back() - r.front();
            assert (span >= last);
            last = span;
            for (int x : r) assert (x >= 0 && x <= 127);
        }
        // neue Voicing-Arten
        assert ((int) allVoicingNames().size() == NumAllVoicings + 1);   // + „Intelligent“ (VSmart), bewusst nicht in NumAllVoicings
        auto cl = postVoicing ({ 40, 59, 76 }, VClose, 0.5f, {}, 0, 0);
        assert (cl.back() - cl.front() < 12 && pcs (cl) == pcs ({ 40, 59, 76 }));
        for (int c = 0; c < 20; ++c) { auto r = postVoicing (v, VRandom, 0.5f, {}, c, c % 4); assert (pcs (r) == pcs (v)); }
        // Voice Leading streng: kleine Bewegung zum vorigen Klang
        const std::vector<int> prev { 60, 64, 67 };
        auto lt = postVoicing ({ 41, 57, 72 }, VLeadTight, 0.5f, prev, 0, 0);     // F-Dur weit -> eng bei C-Dur
        int move = 0;
        for (size_t k = 0; k < lt.size(); ++k) move += std::abs (lt[k] - prev[std::min (k, prev.size() - 1)]);
        assert (move <= 6);
    }

    // ---------- Melodie ----------
    {
        const std::vector<int> ch { 54, 57, 61 };
        MelSettings def;
        // Standard = exakt die bisherige Funktion
        int pa = -1, pb = -1;
        for (int st = 0; st < 64; ++st)
        {
            const int a = melodyNote (ch, 6, pa, 0, key, st, 1, 0.2f, def);
            const int b = chordfx::melodyNote (ch, pb, 0, key, st, 1, 0.2f);
            assert (a == b);
            if (a >= 0) pa = a;
            if (b >= 0) pb = b;
        }
        // Grundton-Auswahl: auf schweren Zeiten nur Grundtöne
        MelSettings m; m.tones = 1;
        int prev = -1;
        for (int st = 0; st < 64; st += 2)
        {
            const int n = melodyNote (ch, 6, prev, 0, key, st, 0, 0.0f, m);
            if (n >= 0) { assert (posMod (n, 12) == 6); prev = n; }
        }
        // Aufwärts: schwere Zeiten steigen (bis zum Ende des Tonraums)
        m = {}; m.dir = 1; m.density = 0.999f;
        prev = 60; int ups = 0, downs = 0;
        for (int st = 0; st < 64; st += 2)
        {
            const int n = melodyNote (ch, 6, prev, 0, key, st, 0, 0.0f, m);
            if (n < 0) continue;
            (n > prev ? ups : downs)++;
            prev = n;
        }
        assert (ups > downs);
        // Dichte 0: viele Pausen
        m = {}; m.density = 0.0f;
        int rests = 0;
        for (int st = 1; st < 129; ++st) if (melodyNote (ch, 6, 62, 0, key, st, 0, 0.0f, m) < 0) ++rests;
        assert (rests > 50);
        // alles in 0..127
        for (int t = 0; t < 6; ++t)
            for (int d = 0; d < 5; ++d)
            {
                MelSettings x; x.tones = t; x.dir = d; x.jump = 1.0f; x.rhythm = 1.0f; x.density = 0.5f;
                int pv = -1;
                for (int st = 0; st < 64; ++st) { const int n = melodyNote (ch, 6, pv, 0, key, st, st / 16, 0.5f, x); if (n >= 0) { assert (n <= 127); pv = n; } }
            }
    }

    // ---------- Rhythmen ----------
    {
        for (int r = harmony::RQuarter; r < harmony::NumRhythms; ++r)
            for (double L : { 1.0, 2.0, 3.0, 4.0, 6.0, 8.0 })
            {
                auto h = harmony::hits (r, L, 3, 5u);
                assert (! h.empty());
                const bool skank = r == harmony::RSkank || r == harmony::RSkankDouble;   // Reggae: bewusst ohne die Eins
                assert (skank || std::abs (h.front().start) < 1e-9);       // die Eins ist immer da
                for (auto& e : h) assert (e.start >= 0.0 && e.start < L && e.len > 0.0);
            }
        // Triolen liegen auf Dritteln
        for (auto& e : harmony::hits (harmony::RTriplets, 4.0, 3)) assert (std::abs (e.start * 3.0 - std::round (e.start * 3.0)) < 1e-9);
        assert ((int) harmony::hits (harmony::RTriplets, 4.0, 3).size() == 12);
        // Zufalls-Rhythmus: pro Seed gleich, verschiedene Seeds unterschiedlich
        auto a = harmony::hits (harmony::RRandom, 4.0, 3, 1u), b = harmony::hits (harmony::RRandom, 4.0, 3, 1u);
        assert (a.size() == b.size());
        bool diff = false;
        for (uint32_t sd = 2; sd < 12; ++sd) if (harmony::hits (harmony::RRandom, 4.0, 3, sd).size() != a.size()) diff = true;
        assert (diff);
        // alte Rhythmen: Seed ändert nichts
        for (int r = 0; r < harmony::RQuarter; ++r) assert (harmony::hits (r, 4.0, 3, 0).size() == harmony::hits (r, 4.0, 3, 77).size());
    }

    // ---------- Übergänge ----------
    {
        const std::vector<int> cur { 54, 57, 61 }, next { 52, 56, 59 };
        assert (transition (TOff, 1.0f, cur, next, key, 0, 0, 0, 4.0).empty());
        for (int t = 1; t < NumTransitions; ++t)
            for (int cyc = 0; cyc < 10; ++cyc)
                for (auto& n : transition (t, 1.0f, cur, next, key, 0, cyc, 1, 4.0))
                {
                    assert (n.before > 0.0 && n.before <= 1.0 + 1e-9);
                    assert (n.note >= 0 && n.note <= 127 && n.len > 0.0);
                }
        // Chromatische Annäherung: Halbton neben dem Zielton
        auto c = transition (TChromatic, 0.5f, cur, next, key, 0, 0, 0, 4.0);
        assert (c.size() == 1 && std::abs (c[0].note - (next.back() + 12)) == 1);
        // zu kurzer Akkord: keine Übergänge
        assert (transition (TPassing, 1.0f, cur, next, key, 0, 0, 0, 0.5).empty());
        // Wahrscheinlichkeit 0: nie
        for (int cyc = 0; cyc < 20; ++cyc) assert (transition (TPassing, 0.0f, cur, next, key, 0, cyc, 0, 4.0).empty());
    }

    // ---------- Harmonische Reise ----------
    {
        assert (journey (0, 5).phase == -1);
        for (int sel = 1; sel <= 3; ++sel)
        {
            const int N = journeyRounds (sel);
            int lastPhase = -1;
            float peak = 0.0f;
            for (int c = 0; c < N; ++c)
            {
                auto j = journey (sel, c);
                assert (j.phase >= lastPhase && j.phase <= 3);
                assert (j.curve >= 0.0f && j.curve <= 1.0f);
                peak = std::max (peak, j.curve);
                lastPhase = j.phase;
                assert (j.lastRound == (c == N - 1));
            }
            assert (peak == 1.0f);
            assert (journey (sel, 0).curve < 0.2f);                // ruhig am Anfang
            assert (journey (sel, N - 1).curve < 0.05f);           // Auflösung am Ende
            assert (journey (sel, N).phase == 0);                  // beginnt von vorn
        }
    }

    // ---------- Variationen ----------
    {
        for (int k = 0; k < 4; ++k)
            for (int r = 0; r < 30; ++r)
            {
                auto p = prog; p[1].locked = true;
                const auto lockedChord = p[1];
                auto alt = alternative (p, key, k, rng);
                assert (! alt.empty());
                bool found = false;
                for (auto& c : alt) if (c.locked && c.sameHarmony (lockedChord)) found = true;
                assert (found);
            }
        auto p = prog;
        for (auto& c : p) c.locked = false;
        p[0].locked = true;
        const auto first = p[0];
        for (int r = 0; r < 30; ++r) { changeAdjacent (p, key, 0.5f, 0.3f, rng); assert (p[0].sameHarmony (first)); }
        for (auto& c : p) c.locked = true;
        assert (! changeAdjacent (p, key, 0.5f, 0.3f, rng));
    }
    std::puts ("chordplus ok");
}
