// Test der Engine-Schnittstelle, des Bewerters und der Engine-Einstellungen (Phase A4/A5):
// - explainMelody: Gesamtwert exakt = melody::rate(), Teilwerte ergeben die Summe (bis auf Rundung)
// - MelodyInterpretEngine offline = melody::Engine Anschlag für Anschlag (wie live), deterministisch, Begründung passt
// - Evaluator: Gewichte in Promille wirken linear, Gewicht 0 schaltet ein Kriterium ab
// - EngineSettings: Speicherformat, Golden-Zeile, Vorwärts-/Rückwärtskompatibilität, Grenzen
#include "core/ChordPlus.h"
#include "core/EngineApi.h"
#include <cstdio>
#include <random>

using namespace psy;
static int failures = 0;
#define CHECK(x) do { if (! (x)) { std::printf ("FEHLER: %s (Zeile %d)\n", #x, __LINE__); ++failures; } } while (0)

static hctx::Context makeHarmony (const std::vector<Chord>& prog, const Key& key)
{
    std::array<int, 16> packed {}; std::array<double, 16> lens {};
    for (size_t i = 0; i < prog.size(); ++i) packed[i] = prog[i].pack();
    const int m = chordplus::computeLens (prog, chordplus::LenSettings {}, 0, lens);
    hctx::Context c; hctx::build (c, packed, (int) prog.size(), lens, m, key, 0, 1);
    return c;
}

int main()
{
    std::mt19937 rng (77);   // nur Testdaten
    // ---- 1) Erklärung = Bewertung ----
    {
        long n = 0, exact = 0, near = 0;
        for (int i = 0; i < 200000; ++i)
        {
            melody::Context ctx; ctx.scaleMask = (uint16_t) (rng() & 0xfff); ctx.chordMask = (uint16_t) (rng() % 3 == 0 ? 0 : rng() & 0xfff); ctx.chordRoot = (int) (rng() % 12);
            const int played = 30 + (int) (rng() % 60);
            melody::Candidate c { played + (int) (rng() % 19) - 9, played, rng() % 4 == 0 ? -1 : 30 + (int) (rng() % 60), rng() % 4 == 0 ? -1 : 30 + (int) (rng() % 60), rng() % 3 == 0 ? played - 4 + (int) (rng() % 9) : -1 };
            const auto d = engine::explainMelody (c, ctx);
            ++n;
            if (d.score == melody::rate (c, ctx)) ++exact;
            if (std::abs (d.sumTerms() - d.score) < 1e-3f) ++near;
        }
        std::printf ("engineapi_test: %ld Kandidaten, Gesamtwert exakt %ld, Teilwerte passend %ld\n", n, exact, near);
        CHECK (exact == n && near == n);
    }
    // ---- 2) Offline-Engine = Anschlag für Anschlag ----
    {
        Key key; key.root = 6; key.scale = 0;
        const auto hc = makeHarmony ({ { 6, true }, { 2, false }, { 4, false }, { 1, false } }, key);
        int runs = 0, same = 0;
        for (int mode = 0; mode < (int) melody::NumInputModes; ++mode)
            for (int trial = 0; trial < 60; ++trial)
            {
                phrase::Phrase src; src.length = 16 * 960;
                int64_t t = 0;
                while (t < src.length - 240)
                {
                    phrase::Note n; n.start = t; n.length = 120 + (int32_t) (rng() % 4) * 120; n.pitch = (uint8_t) (50 + rng() % 20); n.velocity = (uint8_t) (60 + rng() % 60);
                    if (trial % 3 == 0 && rng() % 3 == 0) { auto m2 = n; m2.pitch = (uint8_t) (n.pitch + 3 + rng() % 5); src.notes.push_back (m2); }   // auch mehrstimmig
                    src.notes.push_back (n);
                    t += 120 * (1 + (int64_t) (rng() % 4));
                }
                src.sort();
                engine::MelodyInterpretEngine eng;
                eng.melSettings.mode = mode; eng.melSettings.genOct = (int) (rng() % 3) - 1; eng.melSettings.seed = 1 + (uint32_t) trial;
                engine::Request rq; rq.source = &src; rq.harmony = &hc;
                const auto r1 = eng.process (rq), r2 = eng.process (rq);
                // Referenz: melody::Engine direkt, gleiche Reihenfolge wie die Ausgabeschicht (Note-Offs vor Note-Ons)
                melody::Engine ref;
                std::vector<std::pair<int64_t, int>> ev;   // (tick*2 + art, index)
                for (size_t i = 0; i < src.notes.size(); ++i) { ev.push_back ({ src.notes[i].start * 2 + 1, (int) i }); ev.push_back ({ (src.notes[i].start + src.notes[i].length) * 2, (int) i }); }
                std::stable_sort (ev.begin(), ev.end(), [] (auto& a, auto& b) { return a.first < b.first; });
                std::vector<std::pair<int64_t, int>> gens;
                for (auto& [k, i] : ev)
                {
                    const auto& n = src.notes[(size_t) i];
                    if ((k & 1) == 0) { ref.noteOff (n.pitch); continue; }
                    const auto o = ref.noteOn (n.pitch, n.pitch, n.velocity / 127.0f, hc.melodyContextAtBeat (n.start / 960.0), eng.melSettings);
                    if (o.gen >= 0) gens.push_back ({ n.start, o.gen });
                }
                std::vector<std::pair<int64_t, int>> got;
                for (auto& n : r1.phrase.notes) if (n.voice == 1) got.push_back ({ n.start, n.pitch });
                std::sort (gens.begin(), gens.end()); std::sort (got.begin(), got.end());
                bool ok = r1.ok && gens == got && phrase::hashOf (r1.phrase) == phrase::hashOf (r2.phrase) && r1.decisions.size() == gens.size()
                          && phrase::validate (r1.phrase) == phrase::Ok;
                for (auto& d : r1.decisions) ok = ok && d.chosen >= 0 && d.numTerms >= 2 && std::abs (d.sumTerms() - d.score) < 1e-3f;
                ++runs; if (ok) ++same;
            }
        std::printf ("engineapi_test: Offline-Engine %d Laeufe, %d identisch\n", runs, same);
        CHECK (runs == same);
    }
    // ---- 3) Evaluator mit Gewichten ----
    {
        struct C { int v; }; struct X { int k; };
        engine::Evaluator<C, X> ev;
        ev.add (engine::CScale, engine::RScaleTone, [] (const C& c, const X&) { return (float) c.v; });
        ev.add (engine::CDistance, engine::RDistance, [] (const C&, const X& x) { return -(float) x.k; });
        engine::EngineSettings s;
        engine::Decision d;
        CHECK (ev.score ({ 5 }, { 2 }, s, &d) == 3.0f && d.numTerms == 2 && d.mainReason == engine::RScaleTone);
        s.weights[engine::CScale] = 2000; CHECK (ev.score ({ 5 }, { 2 }, s) == 8.0f);
        s.weights[engine::CDistance] = 0; CHECK (ev.score ({ 5 }, { 2 }, s) == 10.0f);
    }
    // ---- 4) Einstellungen: Speicherformat ----
    {
        engine::EngineSettings s;
        CHECK (engine::serialise (s) == "ES 1 1 500 0 1 9 1000 1000 1000 1000 1000 1000 1000 1000 1000");   // Golden-Zeile Version 1
        s.profile = 2; s.strength = 730; s.courage = 120; s.seed = 4242; s.weights[3] = 1500;
        engine::EngineSettings b;
        CHECK (engine::parse (engine::serialise (s), b) && b == s && engine::hashOf (b) == engine::hashOf (s));
        CHECK (engine::hashOf (s) != engine::hashOf (engine::EngineSettings {}));
        engine::EngineSettings c;
        CHECK (engine::parse ("ES 1 0 100", c) && c.profile == 0 && c.strength == 100 && c.courage == 0 && c.weights[0] == 1000);   // fehlende Werte = Standard
        CHECK (engine::parse ("ES 3 1 500 0 7 12 1 2 3 4 5 6 7 8 9 10 11 12 neu", c) && c.seed == 7 && c.weights[8] == 9);         // neuere Version: Rest ignoriert
        CHECK (engine::parse ("ES 1 9 5000 -3 0 9 -5 9000", c) && c.profile == 2 && c.strength == 1000 && c.courage == 0 && c.seed == 1 && c.weights[0] == 0 && c.weights[1] == 4000);
        engine::EngineSettings keep; keep.strength = 333;
        CHECK (! engine::parse ("", keep) && ! engine::parse ("XY 1 2", keep) && ! engine::parse ("ES x", keep) && keep.strength == 333);
        static_assert (std::is_trivially_copyable<engine::EngineSettings>::value, "lock-frei austauschbar");
    }
    if (failures == 0) std::printf ("engineapi_test: alle Tests bestanden\n");
    return failures == 0 ? 0 : 1;
}
