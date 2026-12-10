// Test der Melody Engine, Phase 1 (src/core/MelodyEngine.h): Eingabemodi, Note-On/Off, Polyphonie, Akkordwechsel, Reproduzierbarkeit
#include "core/MelodyEngine.h"
#include <cstdio>
#include <random>
#include <set>
#include <vector>

using namespace psy;
using namespace psy::melody;

static int failures = 0;
#define CHECK(x) do { if (! (x)) { std::printf ("FEHLER: %s (Zeile %d)\n", #x, __LINE__); ++failures; } } while (0)

static Chord mk (int root, bool minor, int kind = 0, int ext = 0, int bass = -1) { Chord c; c.root = root; c.minor = minor; c.kind = kind; c.ext = ext; c.bass = bass; return c; }
static bool has (uint16_t m, int pc) { return ((m >> posMod (pc, 12)) & 1u) != 0; }

static Context ctxFor (int keyRoot, int scale, const Chord* c)
{
    Key k; k.root = keyRoot; k.scale = scale;
    Context x;
    x.scaleMask = scaleMaskOf (k);
    if (c != nullptr) { x.chordRoot = c->root; x.chordMask = chordMaskOf (*c); }
    return x;
}

int main()
{
    // ---- Masken ----
    {
        Key c; c.root = 0; c.scale = 0;
        CHECK (scaleMaskOf (c) == ((1<<0)|(1<<2)|(1<<4)|(1<<5)|(1<<7)|(1<<9)|(1<<11)));
        const auto am = chordMaskOf (mk (9, true));
        CHECK (has (am, 9) && has (am, 0) && has (am, 4) && __builtin_popcount (am) == 3);
        const auto g7 = chordMaskOf (mk (7, false, 0, 1));            // G7: G H D F
        CHECK (has (g7, 7) && has (g7, 11) && has (g7, 2) && has (g7, 5) && __builtin_popcount (g7) == 4);
        const auto slash = chordMaskOf (mk (0, false, 0, 0, 4));      // C/E
        CHECK (has (slash, 4) && __builtin_popcount (slash) == 3);
        const auto dSlashFs = chordMaskOf (mk (2, false, 0, 0, 1));   // D mit Bass C#
        CHECK (has (dSlashFs, 1) && __builtin_popcount (dSlashFs) == 4);
    }

    const Chord Am = mk (9, true), F = mk (5, false), C = mk (0, false), G = mk (7, false);

    // ---- ORIGINAL: unverändert durch, keine erzeugte Note ----
    {
        Engine e; Settings s; s.mode = Original;
        const auto ctx = ctxFor (9, 1, &Am);
        for (int p : { 61, 66, 70, 36, 100 })   // auch Töne außerhalb der Skala
        {
            const auto r = e.noteOn (p, p, 0.63f, ctx, s);
            CHECK (r.orig == p && r.origVel == 0.63f && r.gen == -1);
            const auto o = e.noteOff (p);
            CHECK (o.orig == p && o.gen == -1);
            CHECK (e.soundingCount (p) == 0);
        }
    }

    // ---- INTERPRETATION: Original nie hörbar, genau eine Note pro Anschlag, Skala + Akkord ----
    {
        Engine e; Settings s; s.mode = Interpretation;
        const auto ctx = ctxFor (9, 1, &Am);   // A-Moll, Akkord Am
        for (int p = 48; p <= 84; ++p)
        {
            const auto r = e.noteOn (p, p, 0.8f, ctx, s);
            CHECK (r.orig == -1);
            CHECK (r.gen >= 0 && std::abs (r.gen - p) <= 7);
            CHECK (has (ctx.scaleMask, r.gen));
            CHECK (std::abs (r.gen - p) <= 2);                                 // bleibt nah an der gespielten Note
            CHECK (r.genVel == 0.8f);
            const auto o = e.noteOff (p);
            CHECK (o.orig == -1 && o.gen == r.gen);
        }
        // ohne Akkordfolge: nur Skala (und nah an der gespielten Note)
        Engine e2; const auto noChord = ctxFor (9, 1, nullptr);
        for (int p = 50; p <= 80; ++p)
        {
            const auto r = e2.noteOn (p, p, 0.8f, noChord, s);
            CHECK (has (noChord.scaleMask, r.gen) && std::abs (r.gen - p) <= 2);
            e2.noteOff (p);
        }
        // Ton außerhalb der Skala, gleich weit von zwei Skalentönen: der Akkordton gewinnt (frische Engine = ohne Kontur)
        { Engine f; CHECK (f.noteOn (56, 56, 0.8f, ctx, s).gen == 57); }                         // G# unter Am -> A
        { Engine f; const auto cC = ctxFor (9, 1, &C); CHECK (f.noteOn (54, 54, 0.8f, cC, s).gen == 55); }   // F# unter C -> G
        // Ton in der Skala ohne Vorgeschichte bleibt, wie er ist
        { Engine f; CHECK (f.noteOn (62, 62, 0.8f, ctx, s).gen == 62); }
        // Oktave der Melodie
        Engine e3; Settings so = s; so.genOct = 1;
        const auto r = e3.noteOn (57, 57, 0.8f, ctx, so);
        CHECK (r.gen == 69);
    }

    // ---- Kontur: aufwärts bleibt aufwärts, abwärts bleibt abwärts, Wiederholung bleibt Wiederholung ----
    {
        Settings s; s.mode = Interpretation;
        const auto ctx = ctxFor (9, 1, &Am);
        Engine e;
        std::vector<int> up { 57, 59, 60, 62, 64, 65, 67, 69, 71, 72 }, gens;
        for (int p : up) { gens.push_back (e.noteOn (p, p, 0.8f, ctx, s).gen); e.noteOff (p); }
        int ups = 0; for (size_t i = 1; i < gens.size(); ++i) if (gens[i] > gens[i - 1]) ++ups;
        CHECK (ups == (int) gens.size() - 1);
        Engine d; gens.clear();
        for (auto it = up.rbegin(); it != up.rend(); ++it) { gens.push_back (d.noteOn (*it, *it, 0.8f, ctx, s).gen); d.noteOff (*it); }
        int downs = 0; for (size_t i = 1; i < gens.size(); ++i) if (gens[i] < gens[i - 1]) ++downs;
        CHECK (downs == (int) gens.size() - 1);
        // chromatisch aufwärts (schneller Lauf): nie abwärts, bleibt nah an der Eingabe
        Engine ch; gens.clear();
        for (int p = 50; p <= 74; ++p) { const int g = ch.noteOn (p, p, 0.8f, ctx, s).gen; CHECK (std::abs (g - p) <= 2); gens.push_back (g); ch.noteOff (p); }
        for (size_t i = 1; i < gens.size(); ++i) CHECK (gens[i] >= gens[i - 1]);
        Engine chd; gens.clear();
        for (int p = 74; p >= 50; --p) { gens.push_back (chd.noteOn (p, p, 0.8f, ctx, s).gen); chd.noteOff (p); }
        for (size_t i = 1; i < gens.size(); ++i) CHECK (gens[i] <= gens[i - 1]);
        Engine w; gens.clear();
        for (int i = 0; i < 6; ++i) { gens.push_back (w.noteOn (62, 62, 0.8f, ctx, s).gen); w.noteOff (62); }
        for (size_t i = 1; i < gens.size(); ++i) CHECK (gens[i] == gens[0]);
    }

    // ---- KOMBINATION: Original + erzeugte Note, nie gleich, keine Sekunde, Anteile ----
    {
        Settings s; s.mode = Combination; s.origVel = 0.5f; s.genVel = 0.75f;
        const auto ctx = ctxFor (9, 1, &Am);
        Engine e;
        for (int p = 50; p <= 80; ++p)
        {
            const auto r = e.noteOn (p, p, 0.8f, ctx, s);
            CHECK (r.orig == p && std::abs (r.origVel - 0.4f) < 1e-6f);
            CHECK (r.gen >= 0 && r.gen != p && std::abs (r.gen - p) > 2 && std::abs (r.gen - p) <= 9);
            CHECK (has (ctx.scaleMask, r.gen));
            CHECK (std::abs (r.genVel - 0.6f) < 1e-6f);
            const auto o = e.noteOff (p);
            CHECK (o.orig == p && o.gen == r.gen);
        }
        Settings s0 = s; s0.origVel = 0.0f;
        Engine e0; auto r0 = e0.noteOn (60, 60, 0.8f, ctx, s0);
        CHECK (r0.orig == -1 && r0.gen >= 0 && r0.gen != 60);
        CHECK (e0.noteOff (60).gen == r0.gen);
        Settings s1 = s; s1.genVel = 0.0f;
        Engine e1; auto r1 = e1.noteOn (60, 60, 0.8f, ctx, s1);
        CHECK (r1.orig == 60 && r1.gen == -1);
        const auto o1 = e1.noteOff (60);
        CHECK (o1.orig == 60 && o1.gen == -1);
        CHECK (! e1.active (60));
    }

    // ---- Gleichzeitige Tasten: jede Taste eigenes Paar, keine doppelte erzeugte Tonhöhe ----
    {
        for (int mode : { (int) Interpretation, (int) Combination })
        {
            Settings s; s.mode = mode;
            const auto ctx = ctxFor (9, 1, &Am);
            Engine e;
            std::set<int> gens;
            const int keys[] = { 57, 60, 64, 65, 67 };   // Akkord gegriffen
            for (int k : keys)
            {
                const auto r = e.noteOn (k, k, 0.8f, ctx, s);
                CHECK (r.gen >= 0);
                CHECK (gens.insert (r.gen).second);                     // nie doppelt
                if (mode == Combination) CHECK (r.gen != k);
            }
            for (int k : { 64, 57, 67, 60, 65 }) e.noteOff (k);       // beliebige Reihenfolge
            for (int n = 0; n < 128; ++n) CHECK (e.soundingCount (n) == 0);
        }
    }

    // ---- Akkordwechsel: gleiche Taste, anderer Akkord -> passender Akkordton; Klingendes bleibt ----
    {
        Settings s; s.mode = Interpretation;
        Engine e;
        const auto ctxAm = ctxFor (9, 1, &Am), ctxF = ctxFor (9, 1, &F), ctxC = ctxFor (9, 1, &C), ctxG = ctxFor (9, 1, &G);
        const int k = 56;   // G# – nicht in A-Moll: der Akkord entscheidet
        const auto rAm = e.noteOn (k, k, 0.8f, ctxAm, s);
        CHECK (rAm.gen == 57);
        // Akkordwechsel während die Taste gehalten wird: kein neues Ereignis, die Note bleibt (Note-Off liefert dieselbe)
        const auto o = e.noteOff (k);
        CHECK (o.gen == rAm.gen);
        for (const auto* cx : { &ctxF, &ctxC, &ctxG })
        {
            Engine f;
            const auto r = f.noteOn (k, k, 0.8f, *cx, s);
            CHECK (has (cx->chordMask, r.gen) && std::abs (r.gen - k) == 1);
        }
    }

    // ---- Reproduzierbar: gleiche Folge + gleiche Einstellungen + gleicher Seed = gleiche Noten ----
    {
        auto play = [] (uint32_t seed, int mode)
        {
            Settings s; s.mode = mode; s.seed = seed;
            const Chord prog[] = { mk (9, true), mk (5, false), mk (0, false), mk (7, false) };
            Engine e;
            std::mt19937 rng (77);
            std::vector<int> out;
            std::vector<int> down;
            for (int i = 0; i < 400; ++i)
            {
                const auto ctx = ctxFor (9, 1, &prog[(i / 16) % 4]);
                const int p = 45 + (int) (rng() % 40);
                if (! down.empty() && rng() % 3 == 0) { const int k = down.front(); down.erase (down.begin()); const auto o = e.noteOff (k); out.push_back (o.orig); out.push_back (o.gen); }
                if (e.active (p)) continue;
                const auto r = e.noteOn (p, p, 0.7f, ctx, s);
                out.push_back (r.orig); out.push_back (r.gen);
                down.push_back (p);
            }
            return out;
        };
        for (int mode : { (int) Original, (int) Interpretation, (int) Combination })
        {
            CHECK (play (5, mode) == play (5, mode));
            CHECK (play (123456, mode) == play (123456, mode));
        }
        // nach reset() wieder exakt dasselbe
        Engine e; Settings s; s.mode = Interpretation;
        const auto ctx = ctxFor (9, 1, &Am);
        std::vector<int> a, b;
        for (int p : { 57, 60, 62, 64, 67 }) { a.push_back (e.noteOn (p, p, 0.8f, ctx, s).gen); e.noteOff (p); }
        e.reset();
        for (int p : { 57, 60, 62, 64, 67 }) { b.push_back (e.noteOn (p, p, 0.8f, ctx, s).gen); e.noteOff (p); }
        CHECK (a == b);
    }

    // ---- Dauertest: zufällige Tasten in allen Modi – jedes Note-On hat genau ein Note-Off, nichts bleibt hängen ----
    {
        for (int mode : { (int) Original, (int) Interpretation, (int) Combination })
        {
            Settings s; s.mode = mode; s.seed = 9; s.genOct = mode == Combination ? 0 : 0;
            Engine e;
            std::mt19937 rng (1234 + (unsigned) mode);
            std::array<int, 128> outCount {};   // simulierte Ausgabeschicht (Zählung je Tonhöhe)
            bool ok = true, noDupGen = true;
            for (int i = 0; i < 20000; ++i)
            {
                const int k = 30 + (int) (rng() % 70);
                const Chord ch = mk ((int) (rng() % 12), rng() % 2 == 0);
                const auto ctx = ctxFor ((int) (rng() % 12), (int) (rng() % 8), &ch);
                if (e.active (k))
                {
                    const auto o = e.noteOff (k);
                    if (o.orig >= 0) { if (--outCount[(size_t) o.orig] < 0) ok = false; }
                    if (o.gen >= 0)  { if (--outCount[(size_t) o.gen] < 0) ok = false; }
                }
                else
                {
                    const auto r = e.noteOn (k, k, 0.5f + 0.5f * unit01 (rng()), ctx, s);
                    if (r.gen >= 0 && e.soundingCount (r.gen) != 1 + (r.orig == r.gen ? 1 : 0)) noDupGen = false;
                    if (r.orig >= 0) ++outCount[(size_t) r.orig];
                    if (r.gen >= 0) ++outCount[(size_t) r.gen];
                }
            }
            e.releaseAll ([&] (int o, int g) { if (o >= 0) --outCount[(size_t) o]; if (g >= 0) --outCount[(size_t) g]; });
            for (int n = 0; n < 128; ++n) { if (outCount[(size_t) n] != 0) ok = false; CHECK (e.soundingCount (n) == 0); }
            CHECK (ok);
            CHECK (noDupGen);
            for (int k = 0; k < 128; ++k) CHECK (! e.active (k));
        }
    }

    // ---- Grenzen: Tonhöhen am Rand, gleiche Taste ohne Note-Off ----
    {
        Engine e; Settings s; s.mode = Interpretation; s.genOct = 2;
        const auto ctx = ctxFor (9, 1, &Am);
        const auto r = e.noteOn (125, 125, 0.8f, ctx, s);
        CHECK (r.gen == -1 || (r.gen >= 0 && r.gen <= 127));
        const auto r2 = e.noteOn (125, 125, 0.8f, ctx, s);   // ohne Note-Off: keine zweite Ausgabe
        CHECK (r2.orig == -1 && r2.gen == -1);
        e.noteOff (125);
        CHECK (! e.active (125));
        Settings lo = s; lo.genOct = -2;
        const auto r3 = e.noteOn (2, 2, 0.8f, ctx, lo);
        CHECK (r3.gen == -1 || (r3.gen >= 0 && r3.gen <= 127));
        e.noteOff (2);
    }

    if (failures == 0) std::printf ("melodyengine_test: alle Tests bestanden\n");
    return failures == 0 ? 0 : 1;
}
