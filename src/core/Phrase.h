#pragma once
// GEMEINSAMES PHRASE-FORMAT (Entwicklungsplan Phase A1) – ohne JUCE, für alle neuen Engines.
// - Ganzzahlige Zeit (kPPQ Ticks pro Viertel): plattformgleich, exakt vergleichbar, direkt MIDI-fähig.
// - Herkunft, Lock, Wahrscheinlichkeit, Stimme, Motiv- und Gruppen-Bezug je Note; Provenance (Engine, Seed, Parameter, Variante) je Phrase.
// - PhraseBuffer / PhraseExchange: feste Größe, ohne Speicheranforderung und ohne Sperre – für den Audio-Thread.
// - Versioniertes Textformat nur aus Ganzzahlen; unbekannte Satzarten und zusätzliche Felder späterer Versionen werden ignoriert.
// Bestehende Notenformate (Pattern, ArpEvent, …) bleiben unverändert; Übersetzer folgen in A2.
#include "Density.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <string>
#include <type_traits>
#include <vector>

namespace psy::phrase
{
constexpr int kPPQ = 960;                 // Ticks pro Viertel
constexpr uint16_t kFormatVersion = 1;
constexpr int8_t kNoDegree = -128;        // Note ohne Skalenstufe (chromatisch / unbekannt)
constexpr uint8_t kAlways = 255;          // Wahrscheinlichkeit: spielt immer

// Herkunft einer Note – nur hinten anhängen (gespeicherte Projekte)
enum class Origin : uint8_t { Generated = 0, Edited, Imported, Voice, Live, Chord, NumOrigins };

// Rolle einer Stimme – nur hinten anhängen
enum class Role : uint8_t { Melody = 0, Bass, Chord, Counter, Pad, Percussion, Other, NumRoles };

// Bits in Note::flags – nur neue Bits dazunehmen, nie umdeuten
enum Flag : uint8_t
{
    FLocked   = 1 << 0,   // beim Neu-Erzeugen/Mutieren behalten
    FGlide    = 1 << 1,   // gleitet in die nächste Note
    FAccent   = 1 << 2,
    FOrnament = 1 << 3,   // von einer Engine hinzugefügte Verzierung
    FTie      = 1 << 4,   // gehört zur vorigen Note (gebunden)
    FMuted    = 1 << 5    // vorhanden, klingt aber nicht (z. B. ausgeblendet im Vergleich)
};

struct Note
{
    int64_t  start = 0;        // Ticks ab Phrasenbeginn
    int32_t  length = kPPQ / 4;
    uint8_t  pitch = 60;       // MIDI, absolut (das, was klingt)
    uint8_t  velocity = 100;   // 1..127
    uint8_t  voice = 0;        // Index in Phrase::voices (0 = Hauptstimme)
    uint8_t  flags = 0;
    Origin   origin = Origin::Generated;
    uint8_t  prob = kAlways;   // Spielwahrscheinlichkeit 0..255
    int8_t   degree = kNoDegree;   // Skalenstufe (für Neu-Harmonisierung), kNoDegree = chromatisch
    uint8_t  reserved = 0;     // für spätere Erweiterung (Ausrichtung)
    uint16_t motif = 0;        // 0 = keinem Motiv zugeordnet, sonst MotifSpan::id
    uint16_t group = 0;        // 0 = keine Gruppe, sonst gleiche Zahl = ein Ereignis (z. B. ein Akkord)

    bool locked() const { return (flags & FLocked) != 0; }
    int64_t end() const { return start + length; }
};
static_assert (std::is_trivially_copyable<Note>::value, "Note muss ohne Speicheranforderung kopierbar sein");
static_assert (sizeof (Note) <= 24, "Note bleibt kompakt (PhraseBuffer im Audio-Thread)");

struct VoiceInfo
{
    Role role = Role::Melody;
    uint8_t channel = 0;       // 0 = Kanal des Plugins, sonst 1..16
};

// Motiv-Abschnitt (Phase C füllt Signaturen); Umformung als Code, Bezug auf das Ursprungs-Motiv
enum class Transform : uint8_t { None = 0, Repeat, Sequence, Invert, Retrograde, Augment, Diminish, Fragment, Answer, NumTransforms };
struct MotifSpan
{
    uint16_t id = 0;           // > 0
    int64_t  start = 0;
    int32_t  length = 0;
    uint16_t source = 0;       // 0 = eigenständig, sonst id des Ursprungs-Motivs
    Transform transform = Transform::None;
};

// Woher die ganze Phrase kommt – macht jedes Ergebnis nachvollziehbar und neu erzeugbar
struct Provenance
{
    uint32_t engine = 0;           // 0 = unbekannt / von Hand; Nummern werden zentral vergeben
    uint16_t engineVersion = 0;
    uint64_t seed = 0;
    uint64_t paramsHash = 0;
    uint8_t  variant = 0;          // 0 = keine, 1..4 = A..D
    uint64_t parentSeed = 0;       // Seed der Eltern-Variante (Weiterentwickeln), 0 = keine
};

struct Phrase
{
    uint16_t formatVersion = kFormatVersion;
    int64_t length = 4 * kPPQ;     // Länge der Phrase (Loop-Länge), Ticks
    Provenance prov;
    std::vector<VoiceInfo> voices { VoiceInfo {} };
    std::vector<Note> notes;
    std::vector<MotifSpan> motifs;

    // feste Reihenfolge: Start, Stimme, Tonhöhe (stabil) – Voraussetzung für Vergleich und Hash
    void sort()
    {
        std::stable_sort (notes.begin(), notes.end(), [] (const Note& a, const Note& b)
        {
            if (a.start != b.start) return a.start < b.start;
            if (a.voice != b.voice) return a.voice < b.voice;
            return a.pitch < b.pitch;
        });
    }
    int lockedCount() const { int n = 0; for (auto& x : notes) n += x.locked() ? 1 : 0; return n; }
};

// ---------------- Prüfen ----------------
// Liefert 0 = gültig, sonst Fehlercode (erste gefundene Verletzung)
enum Problem { Ok = 0, BadLength, BadNoteLength, BadPitch, BadVelocity, BadVoice, BadOrigin, BadMotif, Unsorted };
inline int validate (const Phrase& p)
{
    if (p.length <= 0) return BadLength;
    for (size_t i = 0; i < p.notes.size(); ++i)
    {
        const auto& n = p.notes[i];
        if (n.length <= 0) return BadNoteLength;
        if (n.pitch > 127) return BadPitch;
        if (n.velocity < 1 || n.velocity > 127) return BadVelocity;
        if (n.voice >= p.voices.size()) return BadVoice;
        if ((uint8_t) n.origin >= (uint8_t) Origin::NumOrigins) return BadOrigin;
        if (n.motif != 0 && std::none_of (p.motifs.begin(), p.motifs.end(), [&] (const MotifSpan& m) { return m.id == n.motif; })) return BadMotif;
        if (i > 0)
        {
            const auto& a = p.notes[i - 1];
            if (a.start > n.start || (a.start == n.start && (a.voice > n.voice || (a.voice == n.voice && a.pitch > n.pitch)))) return Unsorted;
        }
    }
    return Ok;
}

// ---------------- Fingerabdruck (Regressionstests, Vergleich von Varianten) ----------------
inline uint64_t hashOf (const Phrase& p)
{
    using psy::density::mix;
    uint64_t h = mix (0x504852415345ull ^ (uint64_t) p.formatVersion);
    auto add = [&h] (uint64_t v) { h = mix (h ^ v); };
    add ((uint64_t) p.length);
    add (p.prov.engine); add (p.prov.engineVersion); add (p.prov.seed); add (p.prov.paramsHash); add (p.prov.variant); add (p.prov.parentSeed);
    for (auto& v : p.voices) add ((uint64_t) v.role | ((uint64_t) v.channel << 8));
    for (auto& n : p.notes)
    {
        add ((uint64_t) n.start); add ((uint64_t) (uint32_t) n.length);
        add ((uint64_t) n.pitch | ((uint64_t) n.velocity << 8) | ((uint64_t) n.voice << 16) | ((uint64_t) n.flags << 24)
             | ((uint64_t) n.origin << 32) | ((uint64_t) n.prob << 40) | ((uint64_t) (uint8_t) n.degree << 48));
        add ((uint64_t) n.motif | ((uint64_t) n.group << 16));
    }
    for (auto& m : p.motifs) { add (m.id); add ((uint64_t) m.start); add ((uint64_t) (uint32_t) m.length); add (m.source | ((uint64_t) m.transform << 16)); }
    return h;
}

// ---------------- Speicherformat (Text, nur Ganzzahlen) ----------------
// Zeilen:  P <ver> <length> <engine> <engVer> <seed> <paramsHash> <variant> <parentSeed>
//          V <role> <channel>
//          M <id> <start> <length> <source> <transform>
//          N <start> <length> <pitch> <vel> <voice> <flags> <origin> <prob> <degree> <motif> <group>
// Spätere Versionen dürfen Felder hinten anhängen und neue Satzarten einführen; ältere Leser ignorieren beides.
inline std::string serialise (const Phrase& p)
{
    std::string s;
    char buf[256];
    std::snprintf (buf, sizeof buf, "P %u %lld %u %u %llu %llu %u %llu\n", (unsigned) p.formatVersion, (long long) p.length,
                   (unsigned) p.prov.engine, (unsigned) p.prov.engineVersion, (unsigned long long) p.prov.seed,
                   (unsigned long long) p.prov.paramsHash, (unsigned) p.prov.variant, (unsigned long long) p.prov.parentSeed);
    s += buf;
    for (auto& v : p.voices) { std::snprintf (buf, sizeof buf, "V %u %u\n", (unsigned) v.role, (unsigned) v.channel); s += buf; }
    for (auto& m : p.motifs)
    {
        std::snprintf (buf, sizeof buf, "M %u %lld %ld %u %u\n", (unsigned) m.id, (long long) m.start, (long) m.length, (unsigned) m.source, (unsigned) m.transform);
        s += buf;
    }
    for (auto& n : p.notes)
    {
        std::snprintf (buf, sizeof buf, "N %lld %ld %u %u %u %u %u %u %d %u %u\n", (long long) n.start, (long) n.length, (unsigned) n.pitch,
                       (unsigned) n.velocity, (unsigned) n.voice, (unsigned) n.flags, (unsigned) n.origin, (unsigned) n.prob,
                       (int) n.degree, (unsigned) n.motif, (unsigned) n.group);
        s += buf;
    }
    return s;
}

namespace detail
{
    // liest bis zu 'maxN' Ganzzahlen aus einer Zeile (ab Position 'pos'); gibt die Anzahl zurück
    inline int readInts (const std::string& line, size_t pos, long long* out, int maxN)
    {
        int n = 0;
        while (pos < line.size() && n < maxN)
        {
            while (pos < line.size() && line[pos] == ' ') ++pos;
            if (pos >= line.size()) break;
            bool neg = false;
            if (line[pos] == '-') { neg = true; ++pos; }
            if (pos >= line.size() || line[pos] < '0' || line[pos] > '9') return n;   // keine Zahl: Rest ignorieren
            unsigned long long v = 0;
            while (pos < line.size() && line[pos] >= '0' && line[pos] <= '9') { v = v * 10 + (unsigned long long) (line[pos] - '0'); ++pos; }
            out[n++] = neg ? -(long long) v : (long long) v;
        }
        return n;
    }
    template <typename T> T clampTo (long long v, long long lo, long long hi) { return (T) std::min (hi, std::max (lo, v)); }
}

// Liest eine Phrase. Gibt false zurück, wenn der Kopf fehlt oder die Version neuer ist als dieser Leser in seinen
// Pflichtfeldern versteht (heute: jede Version >= 1 wird gelesen; neue Felder hinten werden ignoriert).
inline bool parse (const std::string& text, Phrase& out)
{
    Phrase p;
    p.voices.clear();
    bool head = false;
    size_t i = 0;
    while (i < text.size())
    {
        size_t e = text.find ('\n', i);
        if (e == std::string::npos) e = text.size();
        const std::string line = text.substr (i, e - i);
        i = e + 1;
        if (line.size() < 2 || line[1] != ' ') continue;   // leere oder unbekannte Zeile
        long long v[16] {};
        const int n = detail::readInts (line, 2, v, 16);
        using detail::clampTo;
        switch (line[0])
        {
            case 'P':
                if (n < 2) return false;
                p.formatVersion = clampTo<uint16_t> (v[0], 1, 65535);
                p.length = std::max (1LL, v[1]);
                if (n > 2) p.prov.engine = (uint32_t) v[2];
                if (n > 3) p.prov.engineVersion = clampTo<uint16_t> (v[3], 0, 65535);
                if (n > 4) p.prov.seed = (uint64_t) v[4];
                if (n > 5) p.prov.paramsHash = (uint64_t) v[5];
                if (n > 6) p.prov.variant = clampTo<uint8_t> (v[6], 0, 4);
                if (n > 7) p.prov.parentSeed = (uint64_t) v[7];
                head = true;
                break;
            case 'V':
            {
                VoiceInfo vi;
                if (n > 0) vi.role = (Role) clampTo<uint8_t> (v[0], 0, (long long) Role::NumRoles - 1);
                if (n > 1) vi.channel = clampTo<uint8_t> (v[1], 0, 16);
                if (p.voices.size() < 255) p.voices.push_back (vi);
                break;
            }
            case 'M':
            {
                if (n < 3) break;
                MotifSpan m;
                m.id = clampTo<uint16_t> (v[0], 1, 65535); m.start = v[1]; m.length = clampTo<int32_t> (v[2], 0, 0x7fffffff);
                if (n > 3) m.source = clampTo<uint16_t> (v[3], 0, 65535);
                if (n > 4) m.transform = (Transform) clampTo<uint8_t> (v[4], 0, (long long) Transform::NumTransforms - 1);
                p.motifs.push_back (m);
                break;
            }
            case 'N':
            {
                if (n < 4) break;   // Pflicht: Start, Länge, Tonhöhe, Velocity
                Note x;
                x.start = v[0];
                x.length = clampTo<int32_t> (v[1], 1, 0x7fffffff);
                x.pitch = clampTo<uint8_t> (v[2], 0, 127);
                x.velocity = clampTo<uint8_t> (v[3], 1, 127);
                if (n > 4) x.voice = clampTo<uint8_t> (v[4], 0, 254);
                if (n > 5) x.flags = clampTo<uint8_t> (v[5], 0, 255);
                if (n > 6) x.origin = (Origin) clampTo<uint8_t> (v[6], 0, (long long) Origin::NumOrigins - 1);
                if (n > 7) x.prob = clampTo<uint8_t> (v[7], 0, 255);
                if (n > 8) x.degree = clampTo<int8_t> (v[8], -128, 127);
                if (n > 9) x.motif = clampTo<uint16_t> (v[9], 0, 65535);
                if (n > 10) x.group = clampTo<uint16_t> (v[10], 0, 65535);
                p.notes.push_back (x);
                break;
            }
            default: break;   // unbekannte Satzart einer späteren Version
        }
    }
    if (! head) return false;
    if (p.voices.empty()) p.voices.push_back ({});
    for (auto& x : p.notes) if (x.voice >= p.voices.size()) x.voice = 0;   // Stimme ohne V-Zeile -> Hauptstimme
    for (auto& x : p.notes)
        if (x.motif != 0 && std::none_of (p.motifs.begin(), p.motifs.end(), [&] (const MotifSpan& m) { return m.id == x.motif; })) x.motif = 0;
    p.sort();
    out = std::move (p);
    return true;
}

// ---------------- Echtzeit: feste Größe, keine Speicheranforderung ----------------
template <int N>
struct PhraseBuffer
{
    std::array<Note, N> notes {};
    int count = 0;
    int64_t length = 4 * kPPQ;
    Provenance prov {};
    uint32_t version = 0;      // wird beim Befüllen hochgezählt (Erkennung neuer Inhalte)
    bool truncated = false;    // mehr als N Noten -> abgeschnitten (sichtbar machen, nie still)

    // GUI/Hintergrund-Thread: aus einer Phrase füllen (kopiert nur, fordert keinen Speicher an)
    void assign (const Phrase& p) noexcept
    {
        const int n = (int) std::min<size_t> ((size_t) N, p.notes.size());
        for (int i = 0; i < n; ++i) notes[(size_t) i] = p.notes[(size_t) i];
        count = n;
        length = p.length;
        prov = p.prov;
        truncated = p.notes.size() > (size_t) N;
        ++version;
    }
    // erste Note mit start >= t (binäre Suche; Noten sind sortiert)
    int firstAtOrAfter (int64_t t) const noexcept
    {
        int lo = 0, hi = count;
        while (lo < hi) { const int mid = (lo + hi) / 2; if (notes[(size_t) mid].start < t) lo = mid + 1; else hi = mid; }
        return lo;
    }
};

// Austausch GUI/Hintergrund -> Audio-Thread ohne Sperre: drei Puffer, ein atomarer Index mit „neu“-Bit.
// Schreiber füllt seinen Puffer und tauscht ihn mit dem mittleren; der Leser holt den mittleren, wenn er neu ist.
// Keiner wartet auf den anderen, keiner liest einen halb geschriebenen Puffer.
template <int N>
class PhraseExchange
{
public:
    // nur Schreiber-Thread
    PhraseBuffer<N>& writeBuffer() noexcept { return buf[(size_t) w]; }
    void publish() noexcept
    {
        const int old = middle.exchange (w | kNew, std::memory_order_acq_rel);
        w = old & kIdx;
    }
    // nur Leser-Thread (Audio)
    const PhraseBuffer<N>& read() noexcept
    {
        if ((middle.load (std::memory_order_relaxed) & kNew) != 0)
        {
            const int old = middle.exchange (r, std::memory_order_acq_rel);
            r = old & kIdx;
        }
        return buf[(size_t) r];
    }
    bool isLockFree() const noexcept { return middle.is_lock_free(); }

private:
    static constexpr int kIdx = 3, kNew = 4;
    std::array<PhraseBuffer<N>, 3> buf {};
    std::atomic<int> middle { 1 };
    int w = 0, r = 2;
};
} // namespace psy::phrase
