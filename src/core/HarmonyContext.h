#pragma once
// HARMONY CONTEXT (Entwicklungsplan Phase A3): gemeinsame, vorberechnete harmonische Zeitachse für alle neuen Engines.
// - Akkord-Spannen (Start, Länge in Beats und Ticks, Akkord, Grundton, Akkordtöne, Funktion), Tonart/Skala, Kick-Raster.
// - Feste Größe, ohne Speicheranforderung kopier- und baubar -> im Audio-Thread nutzbar, über psy::Exchange an die GUI.
// - Die Abfrage nach Beats rechnet exakt wie die bisherige melodyContextAt (gleiche Gleitkomma-Reihenfolge),
//   damit die Melody Engine Phase 1 bit-identisch bleibt (Test: tests/harmonycontext_test.cpp).
#include "ChordScore.h"
#include "MelodyEngine.h"
#include "Muster.h"
#include "Phrase.h"
#include "Relations.h"
#include "Theory.h"
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace psy::hctx
{
constexpr int kMaxSpans = 16;   // = maxProg im Processor

struct Span
{
    double startBeat = 0.0, lenBeat = 0.0;
    int64_t startTick = 0, lenTick = 0;
    int packed = 0;            // psy::Chord::pack()
    int root = 0;              // Tonklasse
    uint16_t chordMask = 0;    // Akkordtöne (Tonklassen)
    uint8_t function = 3;      // chordscore::Function (Tonic, Subdominant, Dominant, Other)
};

struct Context
{
    uint64_t signature = 0;    // Fingerabdruck der Eingaben (Neubau nur bei Änderung)
    uint32_t generation = 0;   // zählt Neubauten
    int keyRoot = 0;
    int scale = 0;
    uint16_t scaleMask = 0x0fff;
    int kickGrid = 0;          // relations::KickGrid
    int count = 0;             // 0 = keine Akkordfolge
    double totalBeats = 0.0;
    int64_t totalTicks = 0;
    std::array<Span, kMaxSpans> spans {};

    bool hasChords() const { return count > 0 && totalBeats > 1e-9; }

    // Index der Spanne an einer Song-Position (zyklisch); -1 = keine Akkordfolge.
    // Exakt dieselbe Rechnung wie die bisherige melodyContextAt.
    int spanAtBeat (double beat, double* posOut = nullptr) const
    {
        if (! hasChords()) return -1;
        const double pos = beat - totalBeats * std::floor (beat / totalBeats);
        if (posOut != nullptr) *posOut = pos;
        for (int i = 0; i < count; ++i)
            if (pos < spans[(size_t) i].startBeat + spans[(size_t) i].lenBeat) return i;
        return count - 1;
    }
    int spanAtTick (int64_t tick) const
    {
        if (! hasChords() || totalTicks <= 0) return -1;
        int64_t pos = tick % totalTicks;
        if (pos < 0) pos += totalTicks;
        for (int i = 0; i < count; ++i)
            if (pos < spans[(size_t) i].startTick + spans[(size_t) i].lenTick) return i;
        return count - 1;
    }
    int nextSpan (int i) const { return count > 0 ? (i + 1) % count : -1; }

    // Kontext für die Melody Engine (Phase 1) – identisch zur bisherigen Berechnung
    melody::Context melodyContextAtBeat (double beat, int* chordPacked = nullptr, int* nextPacked = nullptr) const
    {
        melody::Context ctx;
        ctx.scaleMask = scaleMask;
        if (chordPacked != nullptr) *chordPacked = -1;
        if (nextPacked != nullptr) *nextPacked = -1;
        double pos = 0.0;
        const int idx = spanAtBeat (beat, &pos);
        if (idx < 0) return ctx;
        const auto& c = spans[(size_t) idx];
        const auto& nx = spans[(size_t) nextSpan (idx)];
        ctx.chordRoot = c.root;
        ctx.chordMask = c.chordMask;
        ctx.nextRoot = nx.root;
        ctx.nextMask = nx.chordMask;
        ctx.beatsToNext = std::max (0.0, c.startBeat + c.lenBeat - pos);
        if (chordPacked != nullptr) *chordPacked = c.packed;
        if (nextPacked != nullptr) *nextPacked = nx.packed;
        return ctx;
    }

    bool isScaleTone (int pitch) const { return ((scaleMask >> posMod (pitch, 12)) & 1u) != 0; }
    bool isChordToneAtBeat (int pitch, double beat) const
    {
        const int i = spanAtBeat (beat);
        return i >= 0 && ((spans[(size_t) i].chordMask >> posMod (pitch, 12)) & 1u) != 0;
    }
    // metrische Betonung im 4/4 (Takt 1,0 · Schlag 3 0,75 · Schläge 0,5 · Achtel 0,25 · Sechzehntel 0,125 · sonst 0,0625)
    static float metricWeight (int64_t tick)
    {
        const int64_t bar = 4 * phrase::kPPQ;
        int64_t t = tick % bar; if (t < 0) t += bar;
        if (t == 0) return 1.0f;
        if (t == 2 * phrase::kPPQ) return 0.75f;
        if (t % phrase::kPPQ == 0) return 0.5f;
        if (t % (phrase::kPPQ / 2) == 0) return 0.25f;
        if (t % (phrase::kPPQ / 4) == 0) return 0.125f;
        return 0.0625f;
    }
    bool isKickAtTick (int64_t tick) const { return relations::isKick ((double) tick / phrase::kPPQ, kickGrid); }
};

// Fingerabdruck der Eingaben (ohne Speicheranforderung)
inline uint64_t signatureOf (const std::array<int, kMaxSpans>& packed, int n, const std::array<double, kMaxSpans>& lens, int m,
                             int keyRoot, int scale, int kickGrid)
{
    using psy::density::mix;
    uint64_t h = mix (0x48435458ull ^ (uint64_t) (n & 0xff) ^ ((uint64_t) (m & 0xff) << 8));
    for (int i = 0; i < n; ++i) h = mix (h ^ (uint64_t) (uint32_t) packed[(size_t) i]);
    for (int i = 0; i < m; ++i)
    {
        uint64_t bits = 0;
        const double d = lens[(size_t) i];
        static_assert (sizeof (double) == sizeof (uint64_t), "double 64 Bit");
        std::memcpy (&bits, &d, sizeof bits);
        h = mix (h ^ bits);
    }
    return mix (h ^ (uint64_t) (keyRoot & 0xff) ^ ((uint64_t) (scale & 0xffff) << 8) ^ ((uint64_t) (kickGrid & 0xff) << 24));
}

// Baut den Kontext. chords: die Akkordfolge (n Einträge, gepackt), lens: Längen in Beats (m Einträge, aus chordplus::computeLens).
// Ohne Speicheranforderung; Summen in derselben Reihenfolge wie bisher.
inline void build (Context& out, const std::array<int, kMaxSpans>& packed, int n, const std::array<double, kMaxSpans>& lens, int m,
                   const Key& key, int kickGrid, uint64_t signature)
{
    out.signature = signature;
    ++out.generation;
    out.keyRoot = posMod (key.root, 12);
    out.scale = key.scale;
    out.scaleMask = melody::scaleMaskOf (key);
    out.kickGrid = kickGrid;
    out.count = 0;
    out.totalBeats = 0.0;
    out.totalTicks = 0;
    const int cnt = std::min ({ n, m, kMaxSpans });
    double total = 0.0;
    for (int i = 0; i < cnt; ++i) total += lens[(size_t) i];
    if (cnt <= 0 || total <= 1e-9) return;
    double acc = 0.0;
    int64_t accT = 0;
    for (int i = 0; i < cnt; ++i)
    {
        auto& s = out.spans[(size_t) i];
        const Chord c = Chord::unpack (packed[(size_t) i]);
        s.startBeat = acc;
        s.lenBeat = lens[(size_t) i];
        s.startTick = accT;
        s.lenTick = (int64_t) std::llround (lens[(size_t) i] * phrase::kPPQ);
        s.packed = c.pack();   // wie bisher: aus dem entpackten Akkord neu gepackt
        s.root = posMod (c.root, 12);
        s.chordMask = melody::chordMaskOf (c);
        s.function = (uint8_t) chordscore::function (c, out.keyRoot);
        if (i < cnt - 1) acc += lens[(size_t) i];
        accT += s.lenTick;
    }
    out.count = cnt;
    out.totalBeats = total;
    out.totalTicks = accT;
}
} // namespace psy::hctx
