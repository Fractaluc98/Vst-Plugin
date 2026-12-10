#pragma once
// MOTIV-KERN (Melody Engine 2.0, Entwicklungsplan Phase C1) – ohne JUCE, ohne Wirkung auf bestehende Ausgaben.
// - Signatur: Intervalle (Halbtöne und Skalenstufen), Rhythmus (Abstände relativ zum mittleren Abstand), Kontur.
// - Ähnlichkeit 0..1000 (Ganzzahl, plattformgleich): gewichtete Edit-Distanz, unabhängig von Transposition und Tempo;
//   erkennt zusätzlich Umkehrung und Krebs und meldet, welche Form am besten passt.
// - Gedächtnis: feste Größe (16 Motive), zählt Wiederholungen, ersetzt das am wenigsten genutzte.
// - Segmentierung einer Phrase in Motive (Pause oder lange Note = Grenze, höchstens kMaxNotes Töne).
// Signature und Memory sind trivial kopierbar und fordern keinen Speicher an (Audio-Thread geeignet).
#include "Phrase.h"
#include "Theory.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <type_traits>
#include <vector>

namespace psy::motif
{
constexpr int kMaxNotes = 16;
constexpr int kMinNotes = 3;      // kürzere Gruppen sind kein Motiv
constexpr int kMemSlots = 16;

struct Signature
{
    int8_t  n = 0;                                  // Zahl der Töne (Intervalle = n - 1)
    std::array<int8_t, kMaxNotes - 1>  semis {};   // Intervall in Halbtönen zum vorigen Ton
    std::array<int8_t, kMaxNotes - 1>  degs {};    // Intervall in Skalenstufen
    std::array<int16_t, kMaxNotes - 1> rhy {};     // Einsatzabstand relativ zum mittleren Abstand, Promille (1000 = Mittel)
    int32_t meanIoi = 0;                            // mittlerer Einsatzabstand in Ticks (für Augmentation/Diminution)
    int8_t  firstPitch = 0;                         // nur Information, geht nicht in die Ähnlichkeit ein

    int intervals() const { return std::max (0, (int) n - 1); }
    bool valid() const { return n >= kMinNotes; }
    // Kontur je Intervall: -1, 0, +1
    int contour (int i) const { return semis[(size_t) i] > 0 ? 1 : (semis[(size_t) i] < 0 ? -1 : 0); }
};
static_assert (std::is_trivially_copyable<Signature>::value, "Signature ohne Speicheranforderung kopierbar");

// Signatur aus Tönen (Einsatz in Ticks, Tonhöhe); nimmt höchstens kMaxNotes Töne, Akkorde: höchster Ton zählt
inline Signature fromNotes (const int64_t* starts, const int* pitches, int count, const Key& key)
{
    Signature s;
    count = std::clamp (count, 0, kMaxNotes);
    s.n = (int8_t) count;
    if (count == 0) return s;
    s.firstPitch = (int8_t) std::clamp (pitches[0], 0, 127);
    if (count < 2) return s;
    const int64_t span = starts[count - 1] - starts[0];
    const int64_t mean = std::max<int64_t> (1, span / (count - 1));
    s.meanIoi = (int32_t) mean;
    for (int i = 1; i < count; ++i)
    {
        const int d = std::clamp (pitches[i] - pitches[i - 1], -127, 127);
        s.semis[(size_t) i - 1] = (int8_t) d;
        s.degs[(size_t) i - 1] = (int8_t) std::clamp (key.nearestDegree (pitches[i]) - key.nearestDegree (pitches[i - 1]), -127, 127);
        const int64_t ioi = std::max<int64_t> (0, starts[i] - starts[i - 1]);
        s.rhy[(size_t) i - 1] = (int16_t) std::clamp<int64_t> ((ioi * 1000 + mean / 2) / mean, 0, 8000);
    }
    return s;
}

// Signatur aus einem Abschnitt einer Phrase (eine Stimme, Noten [first, last) in Phrase-Reihenfolge, Gruppen = ein Ton)
inline Signature fromPhrase (const phrase::Phrase& p, int voice, size_t first, size_t last, const Key& key)
{
    int64_t st[kMaxNotes]; int pi[kMaxNotes]; int c = 0;
    for (size_t i = first; i < last && i < p.notes.size(); ++i)
    {
        const auto& nt = p.notes[i];
        if (nt.voice != voice || (nt.flags & phrase::FMuted) != 0) continue;
        if (c > 0 && st[c - 1] == nt.start) { pi[c - 1] = std::max (pi[c - 1], (int) nt.pitch); continue; }   // Akkord: oberster Ton
        if (c == kMaxNotes) break;
        st[c] = nt.start; pi[c] = nt.pitch; ++c;
    }
    return fromNotes (st, pi, c, key);
}

// Form, in der ein Motiv im anderen wiedererkannt wurde
enum class Form : uint8_t { Same = 0, Inverted, Retrograde, RetroInverted };

struct Match
{
    int score = 0;               // 0..1000
    Form form = Form::Same;
    int transposeSemis = 0;      // Abstand der ersten Töne (nur Information)
    int tempoPermille = 1000;    // b.meanIoi / a.meanIoi in Promille (2000 = doppelt so langsam)
};

namespace detail
{
    // Kosten zweier Intervalle (0..100): Stufe gleich und Halbton gleich = 0; nur Stufe gleich (anderer Modus) = 15;
    // gleiche Richtung = 40 + Abstand; Gegenrichtung = 100
    inline int intervalCost (int sa, int da, int sb, int db)
    {
        if (sa == sb) return 0;
        if (da == db) return 15;
        const int ca = sa > 0 ? 1 : (sa < 0 ? -1 : 0), cb = sb > 0 ? 1 : (sb < 0 ? -1 : 0);
        if (ca != cb) return 100;
        return std::min (90, 40 + 8 * std::abs (sa - sb));
    }
    inline int rhythmCost (int ra, int rb) { return std::min (100, std::abs (ra - rb) / 10); }

    // Gewichtete Edit-Distanz über Intervall-Folgen; b wird nach Form gelesen (Krebs: rückwärts, Umkehrung: negiert)
    inline int distance (const Signature& a, const Signature& b, Form f)
    {
        const int na = a.intervals(), nb = b.intervals();
        constexpr int kGap = 100;
        int dp[kMaxNotes][kMaxNotes];
        auto bAt = [&] (int j, int& s, int& d, int& r)
        {
            const bool retro = f == Form::Retrograde || f == Form::RetroInverted;
            const bool inv = f == Form::Inverted || f == Form::RetroInverted;
            const int k = retro ? nb - 1 - j : j;
            s = b.semis[(size_t) k]; d = b.degs[(size_t) k];
            if (retro) { s = -s; d = -d; }   // rückwärts gelesen kehrt sich jede Richtung um
            if (inv) { s = -s; d = -d; }
            // Rhythmus im Krebs: Abstände rückwärts (gehört zum Intervall davor)
            r = b.rhy[(size_t) k];
        };
        for (int i = 0; i <= na; ++i) dp[i][0] = i * kGap;
        for (int j = 0; j <= nb; ++j) dp[0][j] = j * kGap;
        for (int i = 1; i <= na; ++i)
            for (int j = 1; j <= nb; ++j)
            {
                int s, d, r; bAt (j - 1, s, d, r);
                const int sub = (3 * intervalCost (a.semis[(size_t) i - 1], a.degs[(size_t) i - 1], s, d)
                                 + rhythmCost (a.rhy[(size_t) i - 1], r)) / 4;   // Tonhöhe zählt dreifach
                dp[i][j] = std::min ({ dp[i - 1][j - 1] + sub, dp[i - 1][j] + kGap, dp[i][j - 1] + kGap });
            }
        return dp[na][nb];
    }
}

// Ähnlichkeit 0..1000 und beste Form. Umkehrung/Krebs kosten einen kleinen Abschlag (sie sind „verwandt“, nicht gleich).
inline Match compare (const Signature& a, const Signature& b, bool allowForms = true)
{
    Match m;
    if (! a.valid() || ! b.valid()) return m;
    const int len = std::max (a.intervals(), b.intervals());
    static constexpr int penalty[4] = { 0, 60, 80, 100 };
    int best = -1;
    for (int f = 0; f < (allowForms ? 4 : 1); ++f)
    {
        const int d = detail::distance (a, b, (Form) f);
        const int sc = std::max (0, 1000 - (d * 1000) / (len * 100) - penalty[f]);
        if (sc > best) { best = sc; m.form = (Form) f; }
    }
    m.score = best;
    m.transposeSemis = (int) b.firstPitch - (int) a.firstPitch;
    m.tempoPermille = a.meanIoi > 0 ? (int) std::clamp<int64_t> ((int64_t) b.meanIoi * 1000 / a.meanIoi, 0, 100000) : 1000;
    return m;
}

// Motiv-Gedächtnis: feste Größe, ohne Speicheranforderung
struct Memory
{
    struct Slot { Signature sig; uint16_t id = 0; uint16_t count = 0; uint32_t lastSeen = 0; };
    std::array<Slot, kMemSlots> slots {};
    uint32_t clock = 0;
    uint16_t nextId = 1;
    int threshold = 780;   // ab hier gilt ein Motiv als „dasselbe“ (verwandte Form eingeschlossen)

    int used() const { int u = 0; for (auto& s : slots) u += s.id != 0 ? 1 : 0; return u; }

    // bestes bekanntes Motiv zu einer Signatur (id 0 = keins)
    struct Found { uint16_t id = 0; Match match; };
    Found best (const Signature& sig) const
    {
        Found f;
        for (auto& s : slots)
            if (s.id != 0)
            {
                const auto m = compare (s.sig, sig);
                if (m.score > f.match.score) { f.match = m; f.id = s.id; }
            }
        return f;
    }

    // Motiv beobachten: bekannt -> Zähler erhöhen; neu -> freien oder am wenigsten genutzten Platz belegen. Liefert die id.
    uint16_t observe (const Signature& sig)
    {
        if (! sig.valid()) return 0;
        ++clock;
        const auto f = best (sig);
        if (f.id != 0 && f.match.score >= threshold)
            for (auto& s : slots)
                if (s.id == f.id) { if (s.count < 0xffff) ++s.count; s.lastSeen = clock; return s.id; }
        // Platz wählen: frei, sonst kleinster Zähler, bei Gleichstand ältester
        size_t pick = 0;
        for (size_t i = 0; i < slots.size(); ++i)
        {
            const auto& s = slots[i]; const auto& p = slots[pick];
            if (s.id == 0) { pick = i; break; }
            if (s.count < p.count || (s.count == p.count && s.lastSeen < p.lastSeen)) pick = i;
        }
        auto& s = slots[pick];
        s.sig = sig; s.id = nextId; s.count = 1; s.lastSeen = clock;
        nextId = (uint16_t) (nextId == 0xffff ? 1 : nextId + 1);
        return s.id;
    }

    void clear() { *this = Memory {}; }
};
static_assert (std::is_trivially_copyable<Memory>::value, "Memory ohne Speicheranforderung kopierbar");

// Phrase einer Stimme in Motive zerlegen: Grenze bei einer Pause >= restTicks zwischen Ende und nächstem Einsatz,
// nach einem Ton, der >= longTicks dauert, oder nach kMaxNotes Tönen. Liefert [first, last)-Indizes in p.notes.
struct Segment { size_t first = 0, last = 0; };
inline std::vector<Segment> segment (const phrase::Phrase& p, int voice, int64_t restTicks = phrase::kPPQ / 2,
                                     int64_t longTicks = phrase::kPPQ * 2)
{
    std::vector<Segment> out;
    size_t first = SIZE_MAX; int count = 0; int64_t lastStart = -1, lastEnd = 0; size_t lastIdx = 0;
    auto close = [&] (size_t endIdx) { if (first != SIZE_MAX && count >= kMinNotes) out.push_back ({ first, endIdx }); first = SIZE_MAX; count = 0; };
    for (size_t i = 0; i < p.notes.size(); ++i)
    {
        const auto& n = p.notes[i];
        if (n.voice != voice || (n.flags & phrase::FMuted) != 0) continue;
        if (n.start == lastStart) { lastEnd = std::max (lastEnd, n.end()); lastIdx = i; continue; }   // Akkordton
        if (first != SIZE_MAX && (n.start - lastEnd >= restTicks || count >= kMaxNotes)) close (lastIdx + 1);
        if (first == SIZE_MAX) first = i;
        ++count; lastStart = n.start; lastEnd = n.end(); lastIdx = i;
        if (n.length >= longTicks) close (i + 1);
    }
    close (lastIdx + 1);
    return out;
}
}
