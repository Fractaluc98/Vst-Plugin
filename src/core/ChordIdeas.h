#pragma once
// AKKORD-IDEENSTUDIO: 4 Akkordfolgen zur Tonart – nach Charakter (Psy, Hitech, Darkpsy, Progressive) und Dunkelheit.
// Ablauf: viele Kandidaten-Folgen (gewichteter Zufallsweg mit Seed) -> Bewertung (Stimmführung, gemeinsame Töne,
// Helligkeit mit Richtung auf der Quintenachse, Charakter, Kadenz zurück zum Anfang) -> die besten 4 verschiedenen.
// Helligkeit (Idee aus ChordNova, eigene Umsetzung): jeder Ton bekommt seinen Platz auf der Quintenachse relativ zum
// Grundton (Quinte +1, Quarte -1, kleine Terz -3, kleine Sekunde -5, Tritonus -6); Mittelwert = Helligkeit des Akkords.
// Kein JUCE, deterministisch (eigener Ganzzahl-Zufall), nur im GUI-Thread benutzt. Ändert nichts an bestehenden Funktionen.
#include "ChordScore.h"
#include "ChordGenreStats.h"
#include "Theory.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace psy::chordideas
{
// Genres 0–3 nach eigenen Regeln (Psy-Wissen), 4–9 aus der Statistik echter Songs (ChordGenreStats.h)
enum Character { Psy = 0, Hitech, Darkpsy, Progressive, Techno, Trance, Pop, Rock, Reggae, Jazz, NumCharacters };
constexpr int kRuleCharacters = 4;
inline std::vector<const char*> characterNames()
{
    return { "Psytrance", "Hitech", "Darkpsy", "Progressive", "Techno", "Trance", "Pop", "Rock", "Reggae", "Jazz" };
}
inline bool isData (int character) { return character >= kRuleCharacters; }

struct Entry { int iv; bool minor; int kind; int ext; float w[kRuleCharacters]; const char* tag; };

// Akkord-Vorrat relativ zum Grundton (Moll-Zentrum, wie im Psy üblich). Gewichte je Charakter (eigene Festlegung).
inline const std::vector<Entry>& pool()
{
    static const std::vector<Entry> p {
        {  0, true,  0, 0, { 3.0f, 3.0f, 3.0f, 3.0f }, "Grundton" },
        {  0, true,  0, 2, { 1.5f, 1.0f, 0.5f, 2.0f }, "Grundton add9" },
        {  0, false, 3, 0, { 1.0f, 1.5f, 0.5f, 1.0f }, "sus2" },
        {  0, false, 4, 0, { 0.8f, 1.2f, 0.5f, 0.8f }, "sus4" },
        {  0, true,  0, 1, { 0.8f, 0.5f, 0.8f, 1.5f }, "m7" },
        {  0, false, 5, 0, { 0.5f, 2.0f, 0.8f, 0.2f }, "Quinte" },
        {  0, false, 6, 0, { 0.5f, 1.2f, 0.6f, 0.6f }, "Quarten" },
        {  1, false, 0, 0, { 2.0f, 1.5f, 2.5f, 0.5f }, "phrygisch" },
        {  1, false, 0, 3, { 0.6f, 0.3f, 0.8f, 0.8f }, "phrygisch maj7" },
        {  2, false, 1, 0, { 0.5f, 0.3f, 1.5f, 0.4f }, "vermindert" },
        {  3, false, 0, 0, { 1.0f, 0.6f, 0.6f, 1.8f }, "Dur-Parallele" },
        {  5, true,  0, 0, { 1.5f, 1.0f, 1.5f, 1.8f }, "Subdominante" },
        {  5, true,  0, 1, { 0.5f, 0.2f, 0.5f, 1.2f }, "Subdominante m7" },
        {  5, false, 0, 0, { 0.4f, 0.3f, 0.2f, 1.2f }, "dorisch" },
        {  6, false, 1, 0, { 0.3f, 0.4f, 1.8f, 0.1f }, "Tritonus" },
        {  7, true,  0, 0, { 1.2f, 0.8f, 1.0f, 1.2f }, "Moll-Dominante" },
        {  7, false, 0, 0, { 0.8f, 0.4f, 1.0f, 1.0f }, "Dominante" },
        {  8, false, 0, 0, { 2.0f, 1.0f, 1.5f, 2.0f }, "bVI" },
        {  8, false, 0, 3, { 0.6f, 0.2f, 0.4f, 1.5f }, "bVI maj7" },
        {  8, false, 2, 0, { 0.2f, 0.2f, 1.2f, 0.3f }, "übermäßig" },
        { 10, false, 0, 0, { 1.8f, 1.0f, 0.8f, 2.0f }, "bVII" },
        { 11, false, 1, 0, { 0.3f, 0.2f, 1.2f, 0.3f }, "Leitton vermindert" },
    };
    return p;
}

inline Chord chordOf (const Entry& e, int tonic, bool pedal)
{
    Chord c;
    c.root = posMod (tonic + e.iv, 12); c.minor = e.minor; c.kind = e.kind; c.ext = e.ext;
    if (pedal && e.iv != 0) c.bass = posMod (tonic, 12);
    return c;
}

// Platz eines Tons auf der Quintenachse relativ zum Grundton: -6..5 (dunkel <- 0 -> hell)
inline int fifthPos (int pc, int tonic)
{
    const int f = posMod ((pc - tonic) * 7, 12);
    return f <= 5 ? f : f - 12;
}
inline float brightness (const Chord& c, int tonic)
{
    const int m = chordscore::pcMask (c);
    float s = 0.0f; int n = 0;
    for (int pc = 0; pc < 12; ++pc) if ((m >> pc) & 1) { s += (float) fifthPos (pc, tonic); ++n; }
    return n > 0 ? s / (float) n : 0.0f;
}
inline float targetBrightness (float darkness) { return 1.0f - 3.5f * std::clamp (darkness, 0.0f, 1.0f); }

struct Settings
{
    int tonic = 9; int scaleMask = 0xFFF; int character = Psy; float darkness = 0.6f; int count = 4; bool pedal = true; uint32_t seed = 1;
    float mut = 0.3f;        // 0 = sicher/typisch … 1 = gewagt/überraschend
    bool minorMode = true;   // Tonart Moll (b3) oder Dur – wählt die passende Statistik
};

// ---- Statistik-Genres: Vokabular = die häufigsten Akkorde des Genres relativ zur Tonart ----
inline const chordstats::Table& table (const Settings& s) { return chordstats::table (s.character - kRuleCharacters, s.minorMode ? 1 : 0); }
inline Chord chordFromStats (int rel, int qual, int tonic, bool pedal)
{
    Chord c;
    c.root = posMod (tonic + rel, 12);
    switch (qual)
    {
        case 1: c.minor = true; break;
        case 2: c.kind = 1; break;
        case 3: c.kind = 2; break;
        case 4: c.kind = 3; break;
        case 5: c.kind = 4; break;
        case 6: c.ext = 1; break;
        case 7: c.ext = 3; break;
        case 8: c.minor = true; c.ext = 1; break;
        case 9: c.kind = 5; break;
        default: break;
    }
    if (pedal && rel != 0) c.bass = posMod (tonic, 12);
    return c;
}

struct Idea
{
    std::vector<Chord> chords;
    std::vector<int> entries;   // Index in pool()
    float score = 0.0f;
    float meanBright = 0.0f;
    float avgMove = 0.0f;       // mittlere Stimmbewegung in Halbtönen
    float typical = 0.0f;       // Statistik-Genres: mittlere log-Wahrscheinlichkeit der Wechsel
    std::string why;
    uint32_t seed = 0;
    int character = Psy;
};

struct Rng
{
    uint32_t x;
    explicit Rng (uint32_t s) : x (s * 2654435761u + 0x6D2B79F5u) { if (x == 0) x = 1; }
    uint32_t next() { x ^= x << 13; x ^= x >> 17; x ^= x << 5; return x; }
    float unit() { return (float) (next() % 100000u) / 100000.0f; }
};

inline bool isTonicFamily (int entry) { return pool()[(size_t) entry].iv == 0; }

// Statistik: Wahrscheinlichkeit des Übergangs a -> b (geglättet), als Logarithmus
inline float logP (const chordstats::Table& t, int a, int b)
{
    double row = 0.0, uniSum = 0.0;
    for (int k = 0; k < t.n; ++k) { row += t.bi[a][k]; uniSum += t.uni[k]; }
    const double p = ((double) t.bi[a][b] + 1.0 + 0.02 * (double) t.uni[b] / std::max (1.0, uniSum) * (double) t.n * 50.0)
                   / (row + (double) t.n + 50.0);
    return (float) std::log (std::max (1e-9, p));
}

inline float scoreData (Idea& d, const Settings& s)
{
    const auto& t = table (s);
    const int n = (int) d.entries.size();
    float lp = 0.0f, bright = 0.0f, move = 0.0f;
    int dup = 0;
    for (int i = 0; i < n; ++i)
    {
        const int a = d.entries[(size_t) i], b = d.entries[(size_t) ((i + 1) % n)];
        lp += logP (t, a, b);
        bright += brightness (d.chords[(size_t) i], s.tonic);
        move += (float) chordscore::voiceLeading (d.chords[(size_t) i], d.chords[(size_t) ((i + 1) % n)]);
        if (a == b) ++dup;
    }
    lp /= (float) n; bright /= (float) n; move /= (float) n;
    int distinct = 0;
    for (int i = 0; i < n; ++i) { bool seen = false; for (int j = 0; j < i; ++j) seen |= d.entries[(size_t) j] == d.entries[(size_t) i]; distinct += seen ? 0 : 1; }
    float sc = 2.0f * lp;                                                   // typisch für das Genre
    sc -= 0.6f * std::abs (bright - targetBrightness (s.darkness));        // Dunkelheit (schwächer als bei Psy)
    sc -= 2.5f * (float) dup;
    if (distinct < std::min (n, 3)) sc -= 3.0f;
    sc -= 0.15f * move;
    if (s.character == Jazz) for (int e : d.entries) if (t.qual[e] >= 6 && t.qual[e] <= 8) sc += 0.5f;
    d.score = sc; d.meanBright = bright; d.avgMove = move; d.typical = lp;
    return sc;
}

// Bewertung einer ganzen Folge (als Schleife)
inline float scoreIdea (Idea& d, const Settings& s)
{
    if (isData (s.character)) return scoreData (d, s);
    const auto& P = pool();
    const int n = (int) d.entries.size();
    if (n == 0) return -1e9f;
    float sc = 0.0f, bright = 0.0f, move = 0.0f, common = 0.0f;
    int dup = 0, tonics = 0;
    for (int i = 0; i < n; ++i)
    {
        const auto& e = P[(size_t) d.entries[(size_t) i]];
        sc += 0.6f * e.w[s.character];
        bright += brightness (d.chords[(size_t) i], s.tonic);
        sc += 0.4f * chordscore::scaleFit (d.chords[(size_t) i], s.scaleMask);
        const auto& a = d.chords[(size_t) i];
        const auto& b = d.chords[(size_t) ((i + 1) % n)];
        move += (float) chordscore::voiceLeading (a, b);
        common += (float) chordscore::commonTones (a, b);
        if (d.entries[(size_t) i] == d.entries[(size_t) ((i + 1) % n)]) ++dup;
        if (isTonicFamily (d.entries[(size_t) i])) ++tonics;
    }
    bright /= (float) n; move /= (float) n; common /= (float) n;
    static const float vlW[NumCharacters] = { 0.9f, 1.2f, 0.5f, 0.6f };
    sc -= vlW[s.character] * move / 3.0f;
    sc += 0.3f * common;
    sc -= 1.4f * std::abs (bright - targetBrightness (s.darkness)) * (float) n / 4.0f;
    sc -= 2.5f * (float) dup;
    int distinct = 0;
    for (int i = 0; i < n; ++i)
    {
        bool seen = false;
        for (int j = 0; j < i; ++j) seen |= d.entries[(size_t) j] == d.entries[(size_t) i];
        distinct += seen ? 0 : 1;
    }
    if (distinct < std::min (n, 3)) sc -= 3.0f;
    // Charakter
    if (s.character == Hitech) sc += 0.6f * (float) tonics;                        // kehrt oft zum Grundton zurück
    else sc -= 1.2f * (float) std::max (0, tonics - n / 2);                          // sonst: nicht nur auf dem Grundton kleben
    if (s.character == Progressive) sc += 0.5f * (float) distinct - 0.4f * (float) std::max (0, tonics - 1);
    if (s.character == Psy || s.character == Darkpsy)
        for (int i = 0; i < n; ++i)
        {
            const int a = P[(size_t) d.entries[(size_t) i]].iv, b = P[(size_t) d.entries[(size_t) ((i + 1) % n)]].iv;
            if ((a == 0 && b == 1) || (a == 1 && b == 0)) sc += 0.7f;                // i <-> bII (phrygisch)
            if (s.character == Darkpsy && (b == 6 || P[(size_t) d.entries[(size_t) ((i + 1) % n)]].kind == 1)) sc += 0.4f;
        }
    // Rückweg zum Anfang: letzter Akkord führt zum ersten (Dominante, bVII, bII, iv)
    {
        const int last = P[(size_t) d.entries.back()].iv;
        if (last == 7 || last == 10 || last == 1 || last == 5 || last == 11) sc += 0.8f;
    }
    d.score = sc; d.meanBright = bright; d.avgMove = move;
    return sc;
}

inline std::string roman (const Chord& c, int tonic)
{
    std::string r = chordscore::roman (c, tonic);
    if (c.kind == 3) r += "sus2";
    if (c.kind == 4) r += "sus4";
    if (c.kind == 5) r += "5";
    if (c.kind == 6) r += "(4)";
    if (c.kind == 2) r += "+";
    if (c.ext == 1) r += "7";
    if (c.ext == 2) r += "add9";
    if (c.ext == 3) r += "maj7";
    return r;
}

inline void describe (Idea& d, const Settings& s)
{
    std::string w;
    for (size_t i = 0; i < d.chords.size(); ++i) { if (i) w += " - "; w += roman (d.chords[i], s.tonic); }
    std::vector<std::string> facts;
    bool phryg = false, tri = false;
    for (auto& c : d.chords) { const int iv = posMod (c.root - s.tonic, 12); phryg |= iv == 1; tri |= iv == 6 || c.kind == 1; }
    if (isData (s.character))
        facts.push_back (d.typical > -1.6f ? std::string ("typisch ") + characterNames()[(size_t) s.character]
                         : d.typical > -2.4f ? std::string ("gängig ") + characterNames()[(size_t) s.character] : std::string ("ungewöhnlich"));
    if (phryg) facts.push_back ("phrygische bII");
    if (tri) facts.push_back ("verminderte Spannung");
    facts.push_back (d.meanBright < -1.5f ? "sehr dunkel" : d.meanBright < -0.5f ? "dunkel" : d.meanBright < 0.5f ? "neutral" : "hell");
    char mv[64]; std::snprintf (mv, sizeof (mv), "%.1f HT Bewegung", d.avgMove);
    facts.push_back (mv);
    if (s.pedal) facts.push_back ("Orgelpunkt");
    w += "\n";
    for (size_t i = 0; i < facts.size(); ++i) { if (i) w += " · "; w += facts[i]; }
    d.why = w;
}

inline int vocabSize (const Settings& s) { return isData (s.character) ? table (s).n : (int) pool().size(); }
inline Chord chordFor (const Settings& s, int e, bool pedal)
{
    if (isData (s.character)) { const auto& t = table (s); return chordFromStats (t.rel[e], t.qual[e], s.tonic, pedal); }
    return chordOf (pool()[(size_t) e], s.tonic, pedal);
}

inline void build (Idea& d, const Settings& s)
{
    d.chords.clear();
    for (int e : d.entries) d.chords.push_back (chordFor (s, std::clamp (e, 0, std::max (0, vocabSize (s) - 1)), s.pedal));
    scoreIdea (d, s);
    describe (d, s);
}

// Statistik-Genre: Markov-Weg über die Übergänge des Genres, Mut = Temperatur
inline Idea walkData (const Settings& s, uint32_t seed)
{
    const auto& t = table (s);
    Rng r (seed);
    Idea d; d.seed = seed; d.character = s.character;
    const int n = std::clamp (s.count, 2, 8);
    int start = 0;   // Grundton-Akkord passend zum Modus, sonst der häufigste
    for (int k = 0; k < t.n; ++k)
        if (t.rel[k] == 0 && (s.minorMode ? (t.qual[k] == 1 || t.qual[k] == 8) : (t.qual[k] == 0 || t.qual[k] == 6 || t.qual[k] == 7))) { start = k; break; }
    d.entries.push_back (start);
    const float temp = 0.7f + 1.3f * std::clamp (s.mut, 0.0f, 1.0f);
    const float target = targetBrightness (s.darkness);
    for (int i = 1; i < n; ++i)
    {
        const int a = d.entries.back();
        std::vector<float> w ((size_t) t.n, 0.0f);
        float sum = 0.0f;
        for (int k = 0; k < t.n; ++k)
        {
            if (k == a) continue;
            const float b = brightness (chordFromStats (t.rel[k], t.qual[k], s.tonic, false), s.tonic);
            float x = std::exp (logP (t, a, k) / temp) * std::exp (-std::abs (b - target) / 3.0f);
            if (s.character == Jazz && (t.qual[k] >= 6 && t.qual[k] <= 8)) x *= 3.0f;   // Jazz: Septakkorde (in Tabs oft weggelassen)
            w[(size_t) k] = x; sum += x;
        }
        float u = r.unit() * sum; int k = 0;
        while (k + 1 < t.n && u > w[(size_t) k]) { u -= w[(size_t) k]; ++k; }
        d.entries.push_back (k);
    }
    build (d, s);
    return d;
}

// Ein Kandidat: Start auf dem Grundton, dann gewichteter Weg (Charakter × weiche Stimmführung × Richtung Ziel-Helligkeit)
inline Idea walk (const Settings& s, uint32_t seed)
{
    if (isData (s.character)) return walkData (s, seed);
    const auto& P = pool();
    Rng r (seed);
    Idea d; d.seed = seed; d.character = s.character;
    const int n = std::clamp (s.count, 2, 8);
    // Startakkord: Grundton-Familie
    {
        std::vector<int> t; std::vector<float> w;
        for (int i = 0; i < (int) P.size(); ++i) if (P[(size_t) i].iv == 0) { t.push_back (i); w.push_back (P[(size_t) i].w[s.character] * (P[(size_t) i].kind == 0 && P[(size_t) i].ext == 0 ? 2.0f : 1.0f)); }
        float sum = 0.0f; for (float x : w) sum += x;
        float u = r.unit() * sum; size_t k = 0;
        while (k + 1 < t.size() && u > w[k]) { u -= w[k]; ++k; }
        d.entries.push_back (t[k]);
    }
    const float target = targetBrightness (s.darkness);
    for (int i = 1; i < n; ++i)
    {
        const Chord prev = chordOf (P[(size_t) d.entries.back()], s.tonic, false);
        std::vector<float> w (P.size(), 0.0f);
        float sum = 0.0f;
        for (size_t k = 0; k < P.size(); ++k)
        {
            if ((int) k == d.entries.back()) continue;
            const Chord c = chordOf (P[k], s.tonic, false);
            const float vl = (float) chordscore::voiceLeading (prev, c);
            const float b = brightness (c, s.tonic);
            float x = P[k].w[s.character] * std::exp (-vl / 6.0f) * std::exp (-std::abs (b - target) / 2.0f);
            x = std::pow (x, 1.0f - 0.6f * std::clamp (s.mut, 0.0f, 1.0f));   // Mut: seltenere Wege werden wahrscheinlicher
            if (P[k].iv == 0 && i < n - 1 && s.character != Hitech) x *= 0.5f;
            w[k] = x; sum += x;
        }
        float u = r.unit() * sum; size_t k = 0;
        while (k + 1 < P.size() && u > w[k]) { u -= w[k]; ++k; }
        d.entries.push_back ((int) k);
    }
    build (d, s);
    return d;
}

inline bool sameSequence (const Idea& a, const Idea& b)
{
    if (a.entries.size() != b.entries.size()) return false;
    int diff = 0;
    for (size_t i = 0; i < a.entries.size(); ++i) diff += a.entries[i] != b.entries[i];
    return diff < 2;   // „verschieden“ = mindestens 2 Akkorde anders
}

// count Ideen: aus 96 Kandidaten die besten, untereinander verschieden
inline std::vector<Idea> generateSet (const Settings& s, int count = 4, const std::vector<Idea>& keep = {})
{
    std::vector<Idea> cand;
    for (uint32_t k = 0; k < 96; ++k) cand.push_back (walk (s, s.seed * 977u + k * 7919u + 13u));
    // Mut: nicht nur die sichersten nehmen – Rangfolge mit reproduzierbarem Zufall auflockern
    Rng jr (s.seed * 31u + 7u);
    std::vector<float> key (cand.size());
    for (size_t k = 0; k < cand.size(); ++k) key[k] = cand[k].score + 4.0f * std::clamp (s.mut, 0.0f, 1.0f) * jr.unit();
    std::vector<size_t> order (cand.size());
    for (size_t k = 0; k < order.size(); ++k) order[k] = k;
    std::stable_sort (order.begin(), order.end(), [&key] (size_t a, size_t b) { return key[a] > key[b]; });
    { std::vector<Idea> sorted; for (auto k : order) sorted.push_back (cand[k]); cand.swap (sorted); }
    std::vector<Idea> out;
    for (auto& c : cand)
    {
        if ((int) out.size() >= count) break;
        bool dup = false;
        for (auto& o : out) dup |= sameSequence (o, c);
        for (auto& o : keep) dup |= sameSequence (o, c);
        if (! dup) out.push_back (c);
    }
    for (size_t i = 0; (int) out.size() < count && i < cand.size(); ++i) out.push_back (cand[i]);
    return out;
}

// Variieren: einen Akkord (nicht den ersten) durch die beste andere Wahl ersetzen
inline Idea vary (const Idea& in, const Settings& s, uint32_t seed)
{
    if (in.entries.size() < 2) return in;
    Rng r (seed);
    Idea best = in; float bestScore = -1e9f;
    const size_t pos = 1 + r.next() % (in.entries.size() - 1);
    for (size_t k = 0; k < (size_t) vocabSize (s); ++k)
    {
        if ((int) k == in.entries[pos]) continue;
        Idea t = in; t.entries[pos] = (int) k;
        build (t, s);
        const float jitter = 0.6f * r.unit();
        if (t.score + jitter > bestScore) { bestScore = t.score + jitter; best = t; }
    }
    best.seed = seed;
    return best;
}
} // namespace psy::chordideas
