// Test der Melodie-Intelligenz (src/core/MelodyIntel.h), Phase B1/B2/B3:
// - gute Melodien bleiben erhalten (Behalt-Rate), eingebaute Fehler werden korrigiert, richtige Noten selten verändert
// - Änderungsrate steigt monoton mit Profil/Stärke; Mut 0 deterministisch, Mut > 0 reproduzierbar per Seed
// - Mut wählt nie schlechter als Original + Schwelle; ohne Speicheranforderung; Zeit pro Entscheidung
#include "core/ChordPlus.h"
#include "core/HarmonyContext.h"
#include "core/MelodyIntel.h"
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <random>
#include <vector>

using namespace psy;
static int failures = 0;
#define CHECK(x) do { if (! (x)) { std::printf ("FEHLER: %s (Zeile %d)\n", #x, __LINE__); ++failures; } } while (0)
static std::atomic<bool> gCount { false };
static std::atomic<long> gAllocs { 0 };
void* operator new (std::size_t n) { if (gCount.load()) ++gAllocs; if (void* p = std::malloc (n ? n : 1)) return p; throw std::bad_alloc(); }
void operator delete (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }

struct N { int64_t tick; int pitch; };
struct Setup { Key key; hctx::Context hc; };

static Setup makeSetup (int root, int scale, const std::vector<Chord>& prog)
{
    Setup s; s.key.root = root; s.key.scale = scale;
    std::array<int, 16> packed {}; std::array<double, 16> lens {};
    for (size_t i = 0; i < prog.size(); ++i) packed[i] = prog[i].pack();
    const int m = chordplus::computeLens (prog, chordplus::LenSettings {}, 0, lens);
    hctx::build (s.hc, packed, (int) prog.size(), lens, m, s.key, 0, 1);
    return s;
}

static std::vector<int> run (const std::vector<N>& mel, const Setup& su, const engine::EngineSettings& es, int forbidMode = 0)
{
    mintel::State st; std::vector<int> out;
    for (auto& n : mel)
    {
        const auto ctx = su.hc.melodyContextAtBeat (n.tick / 960.0);
        const auto f = mintel::frameFor (ctx, n.tick, su.key.root, ctx.scaleMask, ctx.chordRoot);
        const auto c = mintel::decide (n.pitch, 0, forbidMode ? n.pitch : -1, f, st, es, [] (int) { return false; });
        out.push_back (c.pitch);
        mintel::advance (st, n.pitch, c.pitch);
    }
    return out;
}

// „gute“ Melodie: Akkordtöne auf den Vierteln, Skalenschritte dazwischen (Achtel)
static std::vector<N> goodMelody (const Setup& su, std::mt19937& rng, int bars)
{
    std::vector<N> v;
    int last = 69;
    for (int64_t t = 0; t < (int64_t) bars * 3840; t += 480)
    {
        const auto ctx = su.hc.melodyContextAtBeat (t / 960.0);
        int best = last, bestD = 99;
        const bool onBeat = t % 960 == 0;
        for (int p = 57; p <= 81; ++p)
        {
            const int pc = posMod (p, 12);
            const bool ok = onBeat ? ((ctx.chordMask >> pc) & 1) : ((ctx.scaleMask >> pc) & 1) && ! ((ctx.chordMask >> posMod (pc - 1, 12)) & 1);
            if (! ok) continue;
            const int d = std::abs (p - last) + (int) (rng() % 3);
            if (d > 0 && d < bestD) { bestD = d; best = p; }
        }
        last = best;
        v.push_back ({ t, best });
    }
    return v;
}

int main()
{
    std::mt19937 rng (5);   // nur Testdaten
    const auto am = makeSetup (9, 1, { Chord { 9, true }, Chord { 5, false }, Chord { 0, false }, Chord { 7, false } });
    const auto fs = makeSetup (6, 1, { Chord { 6, true }, Chord { 2, false }, Chord { 1, false }, Chord { 6, true } });
    // ---- G1: gute Melodien bleiben erhalten ----
    {
        long notes = 0, kept = 0;
        for (const auto* su : { &am, &fs })
            for (int trial = 0; trial < 20; ++trial)
            {
                const auto mel = goodMelody (*su, rng, 4);
                for (int prof : { engine::Preserve, engine::Interpret })
                {
                    engine::EngineSettings es; es.profile = prof; es.strength = 250;
                    const auto out = run (mel, *su, es);
                    for (size_t i = 0; i < mel.size(); ++i) { ++notes; if (out[i] == mel[i].pitch) ++kept; }
                }
            }
        const double rate = (double) kept / (double) notes;
        std::printf ("melodyintel_test: G1 gute Melodien: %ld Noten, behalten %.1f %%\n", notes, 100.0 * rate);
        CHECK (rate >= 0.98);
    }
    // ---- G2: Fehler eingebaut (skalenfremd, kleine None auf Zählzeit): korrigiert, richtige Noten bleiben ----
    {
        long errs = 0, fixed = 0, goods = 0, wrongChanged = 0;
        for (const auto* su : { &am, &fs })
            for (int trial = 0; trial < 20; ++trial)
            {
                auto mel = goodMelody (*su, rng, 4);
                std::vector<bool> bad (mel.size(), false);
                for (size_t i = 0; i < mel.size(); ++i)
                    if (rng() % 100 < 15)
                    {
                        const auto ctx = su->hc.melodyContextAtBeat (mel[i].tick / 960.0);
                        for (int d : { 1, -1, 2, -2 })
                        {
                            const int p = mel[i].pitch + d, pc = posMod (p, 12);
                            const bool outScale = ! ((ctx.scaleMask >> pc) & 1);
                            const bool b9 = mel[i].tick % 960 == 0 && ! ((ctx.chordMask >> pc) & 1) && ((ctx.chordMask >> posMod (pc - 1, 12)) & 1);
                            if (outScale || b9) { mel[i].pitch = p; bad[i] = true; break; }
                        }
                    }
                engine::EngineSettings es; es.profile = engine::Interpret; es.strength = 500;
                const auto out = run (mel, *su, es);
                for (size_t i = 0; i < mel.size(); ++i)
                {
                    const auto ctx = su->hc.melodyContextAtBeat (mel[i].tick / 960.0);
                    const int pc = posMod (out[i], 12);
                    const bool okNow = ((ctx.scaleMask >> pc) & 1) && ! (mel[i].tick % 960 == 0 && ! ((ctx.chordMask >> pc) & 1) && ((ctx.chordMask >> posMod (pc - 1, 12)) & 1));
                    if (bad[i]) { ++errs; if (okNow && out[i] != mel[i].pitch) ++fixed; }
                    else { ++goods; if (out[i] != mel[i].pitch) ++wrongChanged; }
                }
            }
        std::printf ("melodyintel_test: G2 Fehler: %ld eingebaut, %ld korrigiert (%.1f %%), richtige Noten geaendert %.1f %%\n",
                     errs, fixed, 100.0 * fixed / std::max (1L, errs), 100.0 * wrongChanged / std::max (1L, goods));
        CHECK (fixed >= errs * 9 / 10);
        CHECK (wrongChanged * 100 <= goods * 3);
    }
    // ---- Monotonie: Änderungsrate steigt mit der Position Bewahren -> Verwandeln ----
    {
        std::vector<N> mel;
        for (int i = 0; i < 400; ++i) mel.push_back ({ (int64_t) i * 240, 55 + (int) (rng() % 24) });   // zufällige Eingabe
        double prev = -1.0; bool mono = true;
        std::printf ("melodyintel_test: Aenderungsrate:");
        for (int pos = 0; pos <= 2000; pos += 250)
        {
            engine::EngineSettings es; es.profile = std::min (2, (pos + 500) / 1000); es.strength = pos - es.profile * 1000 + 500;
            const auto out = run (mel, am, es);
            long ch = 0; for (size_t i = 0; i < mel.size(); ++i) ch += out[i] != mel[i].pitch;
            const double r = (double) ch / mel.size();
            std::printf (" %.2f", r);
            if (r + 0.02 < prev) mono = false;
            prev = std::max (prev, r);
        }
        std::printf ("\n");
        CHECK (mono);
    }
    // ---- Determinismus, Mut, Seed ----
    {
        std::vector<N> mel;
        for (int i = 0; i < 128; ++i) mel.push_back ({ (int64_t) i * 240, 55 + (int) (rng() % 24) });
        engine::EngineSettings es; es.profile = engine::Transform; es.strength = 800;
        CHECK (run (mel, am, es) == run (mel, am, es));
        es.courage = 700; es.seed = 11;
        const auto a = run (mel, am, es), b = run (mel, am, es);
        CHECK (a == b);
        es.seed = 12;
        const auto c = run (mel, am, es);
        int diff = 0; for (size_t i = 0; i < a.size(); ++i) diff += a[i] != c[i];
        std::printf ("melodyintel_test: Mut 0,7: Seed 11 vs 12 unterscheiden sich in %d von %zu Noten\n", diff, a.size());
        CHECK (diff > 0);
        // Mut wählt nie schlechter als Original + θ (wenn geändert)
        mintel::State st; bool okFloor = true;
        for (auto& n : mel)
        {
            const auto ctx = am.hc.melodyContextAtBeat (n.tick / 960.0);
            const auto f = mintel::frameFor (ctx, n.tick, am.key.root, ctx.scaleMask, ctx.chordRoot);
            const auto ch = mintel::decide (n.pitch, 0, -1, f, st, es, [] (int) { return false; });
            if (! ch.kept && ch.score < ch.scoreOrig + mintel::weightsFor (es).theta) okFloor = false;
            mintel::advance (st, n.pitch, ch.pitch);
        }
        CHECK (okFloor);
    }
    // ---- KOMBINATION: zweite Stimme nie Prime/Sekunde zum Original, überwiegend Terz/Sexte/Quarte/Quinte ----
    {
        const auto mel = goodMelody (fs, rng, 8);
        engine::EngineSettings es;
        const auto out = run (mel, fs, es, 1);
        int bad = 0, cons = 0;
        for (size_t i = 0; i < mel.size(); ++i)
        {
            const int iv = std::abs (out[i] - mel[i].pitch) % 12;
            if (std::abs (out[i] - mel[i].pitch) <= 2) ++bad;
            if (iv == 3 || iv == 4 || iv == 5 || iv == 7 || iv == 8 || iv == 9) ++cons;
        }
        CHECK (bad == 0 && cons * 10 >= (int) mel.size() * 8);
    }
    // ---- Auflösung: Dominante E -> Am, kurz vor dem Wechsel landet die Note auf dem Leitton G# oder einem Ton von Am (Verwandeln) ----
    {
        const auto su = makeSetup (9, 1, { Chord { 4, false }, Chord { 9, true } });   // E-Dur -> a-Moll
        int lead = 0, tries = 0;
        for (int p : { 66, 67, 68, 69 })
        {
            engine::EngineSettings es; es.profile = engine::Transform; es.strength = 700;
            const int64_t t = (int64_t) (su.hc.spans[0].lenBeat * 960.0) - 240;   // Sechzehntel vor dem Wechsel
            const auto ctx = su.hc.melodyContextAtBeat (t / 960.0);
            const auto f = mintel::frameFor (ctx, t, su.key.root, ctx.scaleMask, ctx.chordRoot);
            mintel::State st;
            const auto ch = mintel::decide (p, 0, -1, f, st, es, [] (int) { return false; });
            ++tries; { const int pc = posMod (ch.pitch, 12); if (pc == 8 || pc == 9 || pc == 0 || pc == 4) ++lead; }   // Leitton oder Ton des nächsten Akkords
        }
        std::printf ("melodyintel_test: vor dem Wechsel E -> Am: %d von %d auf Leitton oder Am-Akkordton\n", lead, tries);
        CHECK (lead == tries);
    }
    // ---- ohne Speicheranforderung, Zeit pro Entscheidung ----
    {
        const auto mel = goodMelody (am, rng, 16);
        engine::EngineSettings es; es.profile = engine::Transform; es.courage = 500;
        mintel::State st; long sum = 0;
        gAllocs = 0; gCount = true;
        const auto t0 = std::chrono::steady_clock::now();
        for (int rep = 0; rep < 20; ++rep)
            for (auto& n : mel)
            {
                const auto ctx = am.hc.melodyContextAtBeat (n.tick / 960.0);
                const auto f = mintel::frameFor (ctx, n.tick, am.key.root, ctx.scaleMask, ctx.chordRoot);
                const auto ch = mintel::decide (n.pitch, 0, -1, f, st, es, [] (int) { return false; });
                sum += ch.pitch; mintel::advance (st, n.pitch, ch.pitch);
            }
        const auto t1 = std::chrono::steady_clock::now();
        gCount = false;
        const double us = std::chrono::duration<double, std::micro> (t1 - t0).count() / (20.0 * mel.size());
        std::printf ("melodyintel_test: %.2f us pro Entscheidung, %ld Speicheranforderungen (Summe %ld)\n", us, gAllocs.load(), sum);
        CHECK (gAllocs.load() == 0);
        CHECK (us < 20.0);
    }
    if (failures == 0) std::printf ("melodyintel_test: alle Tests bestanden\n");
    return failures == 0 ? 0 : 1;
}
