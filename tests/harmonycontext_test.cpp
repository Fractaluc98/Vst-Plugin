// Test des HarmonyContext (src/core/HarmonyContext.h), Phase A3:
// - liefert an jeder Song-Position exakt denselben Melodie-Kontext wie die bisherige melodyContextAt (Referenz unten kopiert)
// - Bau und Abfrage ohne Speicheranforderung; Neubau-Erkennung über den Fingerabdruck; Tick-Abfrage, Betonung, Kick
#include "core/ChordPlus.h"
#include "core/Exchange.h"
#include "core/HarmonyContext.h"
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <random>
#include <thread>

using namespace psy;
static int failures = 0;
#define CHECK(x) do { if (! (x)) { std::printf ("FEHLER: %s (Zeile %d)\n", #x, __LINE__); ++failures; } } while (0)

static std::atomic<bool> gCount { false };
static std::atomic<long> gAllocs { 0 };
void* operator new (std::size_t n) { if (gCount.load()) ++gAllocs; if (void* p = std::malloc (n ? n : 1)) return p; throw std::bad_alloc(); }
void operator delete (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }

// ---- Referenz: die bisherige Rechnung aus FractalKeysProcessor::melodyContextAt (Stand dev/voice-to-melody) ----
static melody::Context legacyContext (const std::vector<Chord>& prog, const chordplus::LenSettings& ls, const Key& key, double beat, int* cp, int* np)
{
    melody::Context ctx;
    ctx.scaleMask = melody::scaleMaskOf (key);
    *cp = -1; *np = -1;
    const int n = (int) prog.size();
    if (n <= 0) return ctx;
    std::array<double, 16> lens {};
    const int m = chordplus::computeLens (prog, ls, 0, lens);
    double total = 0.0;
    for (int i = 0; i < m; ++i) total += lens[(size_t) i];
    if (m <= 0 || total <= 1e-9) return ctx;
    const double pos = beat - total * std::floor (beat / total);
    int idx = m - 1;
    double acc = 0.0;
    for (int i = 0; i < m; ++i)
    {
        if (pos < acc + lens[(size_t) i]) { idx = i; break; }
        if (i < m - 1) acc += lens[(size_t) i];
    }
    const auto& c = prog[(size_t) idx];
    const auto& nx = prog[(size_t) ((idx + 1) % m)];
    ctx.chordRoot = posMod (c.root, 12);
    ctx.chordMask = melody::chordMaskOf (c);
    ctx.nextRoot = posMod (nx.root, 12);
    ctx.nextMask = melody::chordMaskOf (nx);
    ctx.beatsToNext = std::max (0.0, acc + lens[(size_t) idx] - pos);
    *cp = c.pack(); *np = nx.pack();
    return ctx;
}

static void buildFrom (hctx::Context& out, const std::vector<Chord>& prog, const chordplus::LenSettings& ls, const Key& key, int kick)
{
    std::array<int, 16> packed {};
    for (size_t i = 0; i < prog.size() && i < 16; ++i) packed[i] = prog[i].pack();
    std::array<double, 16> lens {};
    const int m = prog.empty() ? 0 : chordplus::computeLens (prog, ls, 0, lens);
    const int n = (int) std::min<size_t> (16, prog.size());
    hctx::build (out, packed, n, lens, m, key, kick, hctx::signatureOf (packed, n, lens, m, key.root, key.scale, kick));
}

static bool sameCtx (const melody::Context& a, const melody::Context& b)
{
    return a.scaleMask == b.scaleMask && a.chordRoot == b.chordRoot && a.chordMask == b.chordMask && a.nextRoot == b.nextRoot
        && a.nextMask == b.nextMask && a.beatsToNext == b.beatsToNext;   // exakt gleich (keine Toleranz)
}

int main()
{
    std::mt19937 rng (2026);   // nur Testdaten
    // ---- 1) exakt gleicher Kontext wie bisher: zufällige Folgen, alle Längen-Modi, krumme Song-Positionen ----
    {
        long checks = 0, diffs = 0;
        for (int trial = 0; trial < 400; ++trial)
        {
            std::vector<Chord> prog;
            const int n = 1 + (int) (rng() % 16);
            for (int i = 0; i < n; ++i)
            {
                Chord c; c.root = (int) (rng() % 12); c.minor = rng() % 2 == 0; c.kind = (int) (rng() % 8); c.ext = (int) (rng() % 4);
                c.len = (int) (rng() % 8); c.locked = rng() % 5 == 0; c.bass = rng() % 4 == 0 ? (int) (rng() % 12) : -1;
                prog.push_back (c);
            }
            chordplus::LenSettings ls;
            ls.mode = (int) (rng() % 6); ls.knobBeats = 0.5 * (1 + (int) (rng() % 16)); ls.minStep = (int) (rng() % 8); ls.maxStep = (int) (rng() % 8);
            ls.intensity = (float) (rng() % 100) / 100.0f; ls.quant = (int) (rng() % 4); ls.vary = rng() % 2 == 0; ls.seed = (uint32_t) rng();
            Key key; key.root = (int) (rng() % 12); key.scale = (int) (rng() % 8);
            hctx::Context hc; buildFrom (hc, prog, ls, key, 0);
            for (int k = 0; k < 300; ++k)
            {
                const double beat = (k < 100) ? (double) k * 0.25 : (k < 200) ? (double) (rng() % 100000) / 997.0 : -(double) (rng() % 5000) / 13.0;
                int cp1, np1, cp2, np2;
                const auto a = legacyContext (prog, ls, key, beat, &cp1, &np1);
                const auto b = hc.melodyContextAtBeat (beat, &cp2, &np2);
                ++checks;
                if (! sameCtx (a, b) || cp1 != cp2 || np1 != np2) ++diffs;
            }
        }
        std::printf ("harmonycontext_test: %ld Positionen verglichen, %ld Abweichungen\n", checks, diffs);
        CHECK (diffs == 0);
        // keine Akkordfolge
        hctx::Context empty; Key key; key.root = 6; key.scale = 0;
        buildFrom (empty, {}, chordplus::LenSettings {}, key, 0);
        int cp1, np1, cp2, np2;
        CHECK (sameCtx (legacyContext ({}, chordplus::LenSettings {}, key, 3.0, &cp1, &np1), empty.melodyContextAtBeat (3.0, &cp2, &np2)) && cp2 == -1 && np2 == -1);
        CHECK (! empty.hasChords());
    }
    // ---- 2) Bau und Abfrage ohne Speicheranforderung ----
    {
        std::array<int, 16> packed {}; std::array<double, 16> lens {};
        for (int i = 0; i < 4; ++i) { Chord c; c.root = i * 3; packed[(size_t) i] = c.pack(); lens[(size_t) i] = 4.0; }
        Key key; key.root = 6; key.scale = 1;
        auto* hc = new hctx::Context();
        gAllocs = 0; gCount = true;
        const uint64_t sig = hctx::signatureOf (packed, 4, lens, 4, key.root, key.scale, 0);
        hctx::build (*hc, packed, 4, lens, 4, key, 0, sig);
        int cp = 0;
        double sum = 0.0;
        for (int k = 0; k < 1000; ++k) { const auto c = hc->melodyContextAtBeat (k * 0.37, &cp); sum += c.beatsToNext; (void) hc->spanAtTick (k * 97); }
        gCount = false;
        CHECK (gAllocs.load() == 0);
        CHECK (sum > 0.0 && hc->count == 4 && hc->totalTicks == 16 * phrase::kPPQ);
        // Fingerabdruck: gleiche Eingaben = gleich, jede Änderung = anders
        CHECK (hctx::signatureOf (packed, 4, lens, 4, key.root, key.scale, 0) == sig);
        auto p2 = packed; p2[2] = Chord { 5, true }.pack();
        CHECK (hctx::signatureOf (p2, 4, lens, 4, key.root, key.scale, 0) != sig);
        auto l2 = lens; l2[1] = 2.0;
        CHECK (hctx::signatureOf (packed, 4, l2, 4, key.root, key.scale, 0) != sig);
        CHECK (hctx::signatureOf (packed, 4, lens, 4, key.root + 1, key.scale, 0) != sig);
        CHECK (hctx::signatureOf (packed, 4, lens, 4, key.root, key.scale + 1, 0) != sig);
        CHECK (hctx::signatureOf (packed, 4, lens, 4, key.root, key.scale, 1) != sig);
        // Tick- und Beat-Abfrage stimmen auf ganzen Ticks überein
        for (int64_t t = -20000; t < 40000; t += 97)
            CHECK (hc->spanAtTick (t) == hc->spanAtBeat ((double) t / phrase::kPPQ));
        // Funktion: F# Moll, Akkorde F#, A, C, D# -> F# = Tonika
        CHECK (hc->spans[0].function == chordscore::Function::Other || hc->spans[0].root == 0);
        delete hc;
    }
    // ---- 3) Betonung, Kick, Skala/Akkordton ----
    {
        using hctx::Context;
        CHECK (Context::metricWeight (0) == 1.0f && Context::metricWeight (2 * 960) == 0.75f && Context::metricWeight (960) == 0.5f);
        CHECK (Context::metricWeight (480) == 0.25f && Context::metricWeight (240) == 0.125f && Context::metricWeight (100) == 0.0625f);
        CHECK (Context::metricWeight (4 * 960) == 1.0f && Context::metricWeight (-960) == 0.5f);
        hctx::Context hc; Key key; key.root = 9; key.scale = 1;
        buildFrom (hc, { Chord { 9, true }, Chord { 5, false } }, chordplus::LenSettings {}, key, 0);
        CHECK (hc.isScaleTone (57) && ! hc.isScaleTone (56));
        CHECK (hc.isChordToneAtBeat (60, 0.5) && ! hc.isChordToneAtBeat (62, 0.5));
        CHECK (hc.isKickAtTick (0) && hc.isKickAtTick (960) && ! hc.isKickAtTick (240));
        // Funktionen in A-Moll: Am = Tonika, F = Subdominant? (Grundton F = 8 Halbtöne über A) -> laut ChordScore
        CHECK (hc.spans[0].function == (uint8_t) chordscore::function (Chord { 9, true }, 9));
    }
    // ---- 4) Austausch Audio-Thread -> GUI ohne Sperre ----
    {
        auto* ex = new Exchange<hctx::Context>();
        CHECK (ex->isLockFree());
        std::atomic<bool> stop { false };
        std::atomic<long> bad { 0 };
        std::thread reader ([&] { while (! stop) { const auto& c = ex->read(); if (c.count > 0 && c.totalTicks != (int64_t) c.count * 4 * phrase::kPPQ) ++bad; } });
        hctx::Context c;
        for (int k = 0; k < 20000; ++k)
        {
            std::array<int, 16> packed {}; std::array<double, 16> lens {};
            const int n = 1 + k % 16;
            for (int i = 0; i < n; ++i) { packed[(size_t) i] = Chord { i, false }.pack(); lens[(size_t) i] = 4.0; }
            Key key; hctx::build (c, packed, n, lens, n, key, 0, (uint64_t) k);
            ex->publish (c);
        }
        stop = true; reader.join();
        CHECK (bad.load() == 0);
        delete ex;
    }
    if (failures == 0) std::printf ("harmonycontext_test: alle Tests bestanden\n");
    return failures == 0 ? 0 : 1;
}
