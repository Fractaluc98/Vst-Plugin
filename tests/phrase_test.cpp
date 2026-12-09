// Test des gemeinsamen Phrase-Formats (src/core/Phrase.h), Phase A1
#include "core/Phrase.h"
#include "core/Rng.h"
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <thread>
#include <cstring>

#ifndef GOLDEN_HASH
#define GOLDEN_HASH 16940510318913022393ull
#endif

using namespace psy::phrase;
static int failures = 0;
#define CHECK(x) do { if (! (x)) { std::printf ("FEHLER: %s (Zeile %d)\n", #x, __LINE__); ++failures; } } while (0)

// Speicheranforderungen zählen (nur dieser Test)
static std::atomic<bool> gCount { false };
static std::atomic<long> gAllocs { 0 };
void* operator new (std::size_t n) { if (gCount.load()) ++gAllocs; if (void* p = std::malloc (n ? n : 1)) return p; throw std::bad_alloc(); }
void operator delete (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }

static bool same (const Phrase& a, const Phrase& b) { return hashOf (a) == hashOf (b) && serialise (a) == serialise (b); }

// Beispiel: Melodie + Bass + Akkord-Gruppe, ein Motiv mit Ableitung, Variante B
static Phrase sample()
{
    Phrase p;
    p.length = 8 * kPPQ;
    p.prov = { 3, 2, 123456789012345ull, 0xabcdefull, 2, 987654321ull };
    p.voices = { { Role::Melody, 0 }, { Role::Bass, 2 }, { Role::Chord, 3 } };
    p.motifs = { { 1, 0, 2 * kPPQ, 0, Transform::None }, { 2, 4 * kPPQ, 2 * kPPQ, 1, Transform::Invert } };
    auto add = [&p] (int64_t s, int32_t l, int pitch, int vel, int voice, uint8_t fl, Origin o, int prob, int deg, int motif, int group)
    {
        Note n; n.start = s; n.length = l; n.pitch = (uint8_t) pitch; n.velocity = (uint8_t) vel; n.voice = (uint8_t) voice; n.flags = fl;
        n.origin = o; n.prob = (uint8_t) prob; n.degree = (int8_t) deg; n.motif = (uint16_t) motif; n.group = (uint16_t) group;
        p.notes.push_back (n);
    };
    add (0, 240, 66, 100, 0, FLocked, Origin::Live, 255, 0, 1, 0);
    add (240, 240, 69, 90, 0, 0, Origin::Generated, 200, 2, 1, 0);
    add (480, 480, 73, 110, 0, FAccent | FGlide, Origin::Edited, 255, 4, 1, 0);
    add (0, 3840, 42, 127, 1, 0, Origin::Imported, 255, kNoDegree, 0, 0);
    add (0, 1920, 54, 80, 2, 0, Origin::Chord, 255, 0, 0, 7);
    add (0, 1920, 57, 80, 2, 0, Origin::Chord, 255, 2, 0, 7);
    add (0, 1920, 61, 80, 2, 0, Origin::Chord, 255, 4, 0, 7);
    add (3840, 240, 66, 100, 0, FOrnament, Origin::Voice, 128, -3, 2, 0);
    add (4080, 240, 63, 100, 0, FMuted | FTie, Origin::Generated, 255, -5, 2, 0);
    p.sort();
    return p;
}

int main()
{
    // ---- Grundlagen ----
    CHECK (sizeof (Note) == 24);
    {
        auto p = sample();
        CHECK (validate (p) == Ok);
        CHECK (p.lockedCount() == 1);
        CHECK (p.notes.front().start == 0 && p.notes.back().start == 4080);
        // sort ist stabil und deterministisch: Start, Stimme, Tonhöhe
        CHECK (p.notes[0].voice == 0 && p.notes[1].voice == 1 && p.notes[2].voice == 2 && p.notes[2].pitch == 54);
    }
    // ---- Rundreise: speichern -> laden = identisch ----
    {
        const auto p = sample();
        Phrase q;
        CHECK (parse (serialise (p), q));
        CHECK (same (p, q));
        CHECK (validate (q) == Ok);
        Phrase e; e.notes.clear();
        Phrase eq; CHECK (parse (serialise (e), eq) && same (e, eq));   // leere Phrase
    }
    // ---- Fingerabdruck: festgeschrieben (Regression) und empfindlich für jedes Feld ----
    {
        const auto p = sample();
        const uint64_t h = hashOf (p);
#ifdef PRINT_GOLDEN
        std::printf ("golden=%llu\n", (unsigned long long) h);
#endif
        CHECK (h == GOLDEN_HASH);
        auto q = p; q.notes[3].prob = 254;            CHECK (hashOf (q) != h);
        q = p; q.notes[0].flags = 0;                  CHECK (hashOf (q) != h);
        q = p; q.prov.variant = 3;                    CHECK (hashOf (q) != h);
        q = p; q.notes[5].group = 8;                  CHECK (hashOf (q) != h);
        q = p; q.motifs[1].transform = Transform::Retrograde; CHECK (hashOf (q) != h);
    }
    // ---- Vorwärts-Kompatibilität: neuere Version mit Zusatzfeldern und unbekannten Satzarten ----
    {
        const std::string future =
            "P 7 3840 5 1 42 0 1 0 999 888\n"           // Version 7, zwei unbekannte Felder hinten
            "V 0 0 77\n"
            "X irgendein neues Ding 1 2 3\n"            // unbekannte Satzart
            "N 0 480 60 100 0 1 0 255 0 0 0 55 66 77\n" // drei unbekannte Felder hinten
            "Q\n"
            "N 480 480 62 100\n";                       // ältere/minimale Note: nur Pflichtfelder
        Phrase q;
        CHECK (parse (future, q));
        CHECK (q.formatVersion == 7 && q.length == 3840 && q.prov.engine == 5 && q.prov.seed == 42 && q.prov.variant == 1);
        CHECK (q.notes.size() == 2);
        CHECK (q.notes[0].locked() && q.notes[0].prob == 255);
        CHECK (q.notes[1].prob == kAlways && q.notes[1].degree == kNoDegree && q.notes[1].origin == Origin::Generated && q.notes[1].voice == 0);
        CHECK (validate (q) == Ok);
    }
    // ---- Robustheit: kaputte Eingaben ----
    {
        Phrase q;
        CHECK (! parse ("", q));
        CHECK (! parse ("N 0 480 60 100\n", q));                  // ohne Kopf
        CHECK (parse ("P 1 0\nN -5 0 300 0 9 0 99 0 0 5 0\n", q)); // Werte werden begrenzt, Stimme/Motiv bereinigt
        CHECK (q.length == 1 && q.notes.size() == 1);
        CHECK (q.notes[0].length == 1 && q.notes[0].pitch == 127 && q.notes[0].velocity == 1 && q.notes[0].voice == 0 && q.notes[0].motif == 0);
        CHECK ((uint8_t) q.notes[0].origin < (uint8_t) Origin::NumOrigins);
        CHECK (parse ("P 1 960\nN 0 abc\nN 0 120 60 90\n", q) && q.notes.size() == 1);   // unvollständige Note übersprungen
    }
    // ---- Prüfen erkennt Fehler ----
    {
        auto p = sample(); p.notes[0].length = 0;     CHECK (validate (p) == BadNoteLength);
        p = sample(); p.notes[0].velocity = 0;        CHECK (validate (p) == BadVelocity);
        p = sample(); p.notes[0].voice = 9;           CHECK (validate (p) == BadVoice);
        p = sample(); p.notes[1].motif = 42;          CHECK (validate (p) == BadMotif);
        p = sample(); std::swap (p.notes[0], p.notes.back()); CHECK (validate (p) == Unsorted);
        p = sample(); p.length = 0;                   CHECK (validate (p) == BadLength);
    }
    // ---- PhraseBuffer: ohne Speicheranforderung, Abschneiden sichtbar, Suche ----
    {
        auto* pb = new PhraseBuffer<8>();
        const auto p = sample();
        gAllocs = 0; gCount = true;
        pb->assign (p);
        const int i0 = pb->firstAtOrAfter (0), i1 = pb->firstAtOrAfter (241), i2 = pb->firstAtOrAfter (99999);
        gCount = false;
        CHECK (gAllocs.load() == 0);
        CHECK (pb->count == 8 && pb->truncated && pb->version == 1);
        CHECK (i0 == 0 && pb->notes[(size_t) i1].start == 480 && i2 == pb->count);
        PhraseBuffer<64> big; big.assign (p);
        CHECK (big.count == (int) p.notes.size() && ! big.truncated);
        for (int i = 0; i < big.count; ++i) CHECK (std::memcmp (&big.notes[(size_t) i], &p.notes[(size_t) i], sizeof (Note)) == 0);
        delete pb;
    }
    // ---- PhraseExchange: zwei Threads, der Leser sieht nur vollständige Puffer, ohne Speicheranforderung ----
    {
        auto* ex = new PhraseExchange<256>();
        CHECK (ex->isLockFree());
        std::atomic<bool> stop { false };
        std::atomic<long> torn { 0 }, reads { 0 }, readerAllocs { 0 };
        std::thread reader ([&]
        {
            uint32_t lastVersion = 0;
            while (! stop.load())
            {
                const auto& b = ex->read();
                // Jeder veröffentlichte Puffer: alle Noten tragen dieselbe Kennung (velocity) und count passt zu length
                if (b.count > 0)
                {
                    const uint8_t tag = b.notes[0].velocity;
                    for (int i = 0; i < b.count; ++i) if (b.notes[(size_t) i].velocity != tag) { ++torn; break; }
                    if (b.length != (int64_t) b.count * 10) ++torn;
                }
                if (b.version != lastVersion) lastVersion = b.version;
                ++reads;
            }
        });
        Phrase src;
        src.notes.reserve (256);
        for (int k = 0; k < 20000; ++k)
        {
            src.notes.clear();
            const int n = 1 + k % 200;
            const uint8_t tag = (uint8_t) (1 + k % 127);
            for (int i = 0; i < n; ++i) { Note x; x.start = i; x.velocity = tag; src.notes.push_back (x); }
            src.length = (int64_t) n * 10;
            ex->writeBuffer().assign (src);
            ex->publish();
        }
        stop = true;
        reader.join();
        CHECK (torn.load() == 0);
        CHECK (reads.load() > 0);
        // Lesen im „Audio-Thread“ fordert keinen Speicher an
        gAllocs = 0; gCount = true;
        for (int i = 0; i < 1000; ++i) (void) ex->read();
        gCount = false;
        CHECK (gAllocs.load() == 0);
        const auto& last = ex->read();
        CHECK (last.count == 1 + 19999 % 200);   // der zuletzt veröffentlichte Inhalt kommt an
        delete ex;
        (void) readerAllocs;
    }
    // ---- Erweiterbarkeit: Motive, Varianten, Stimmen, Akkord-Gruppen ----
    {
        auto p = sample();
        // Varianten A–D: gleiche Noten, andere Provenance -> anderer Fingerabdruck, gleicher Inhalt
        auto b = p; b.prov.variant = 2; b.prov.seed = psy::rng::derive (p.prov.seed, 2); b.prov.parentSeed = p.prov.seed;
        CHECK (hashOf (b) != hashOf (p));
        // gesperrte Noten über Varianten hinweg finden: über (start, voice, pitch) und Lock-Bit
        int lockedInB = 0; for (auto& n : b.notes) lockedInB += n.locked() ? 1 : 0;
        CHECK (lockedInB == p.lockedCount());
        // Akkord-Gruppe: alle Noten mit group 7 gehören zu einem Ereignis
        int g7 = 0; for (auto& n : p.notes) g7 += n.group == 7 ? 1 : 0;
        CHECK (g7 == 3);
        // mehr als 16 Stimmen möglich (z. B. Generator-Slots + Akkord + Bass)
        Phrase many; many.voices.assign (40, VoiceInfo {});
        Note x; x.voice = 39; many.notes.push_back (x);
        CHECK (validate (many) == Ok);
        Phrase mr; CHECK (parse (serialise (many), mr) && mr.notes[0].voice == 39 && mr.voices.size() == 40);
    }

    if (failures == 0) std::printf ("phrase_test: alle Tests bestanden\n");
    return failures == 0 ? 0 : 1;
}
