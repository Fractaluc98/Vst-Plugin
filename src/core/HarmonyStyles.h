// Phase 4 (Masterplan V1.1): Harmony Styles, Spannung nach Akkordfunktion, Complexity, Smart Mutation,
// Orgelpunkt und rhythmische Variation. Alles als neue Funktionen; bei Standardwerten bleibt die bestehende
// Akkord-Engine unverändert (Standard = Stil „Frei“, Complexity 0,5, Spannungsbogen 0, Orgelpunkt „wie Folge“,
// rhythmische Variation 0).
#pragma once
#include "Harmony.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <random>
#include <set>
#include <vector>

namespace psy::harmony
{
// ---------------- Spannung nach Akkordfunktion (tonart- und modus-bezogen) ----------------
// 0 = Ruhe (Tonika), 1 = größte Spannung. Gemessen an der Tonart: Wie wenig teilt der Akkord mit dem
// Tonika-Dreiklang, und wie viele seiner Töne liegen einen Halbton neben Grundton oder Quinte der Tonika
// (Leittöne, die dorthin auflösen wollen – in Phrygisch z. B. der ♭II-Akkord, in Moll die Dominante).
inline float functionTension (const Key& key, const Chord& c)
{
    // Tonika = der Akkord, den die Engine auf Stufe 1 baut (auch in Skalen mit weniger als 7 Tönen)
    const Chord tc = diatonic (key, 0);
    std::set<int> tonic;
    for (int iv : chordIntervals (tc)) tonic.insert (posMod (tc.root + iv, 12));
    const int t1 = posMod (tc.root, 12), t5 = tonic.count (posMod (tc.root + 7, 12)) ? posMod (tc.root + 7, 12) : t1;
    int n = 0, shared = 0, lead = 0;
    for (int iv : chordIntervals (c))
    {
        const int pc = posMod (c.root + iv, 12);
        ++n;
        if (tonic.count (pc)) { ++shared; continue; }
        if (posMod (pc - t1, 12) == 1 || posMod (t1 - pc, 12) == 1 || posMod (pc - t5, 12) == 1 || posMod (t5 - pc, 12) == 1) ++lead;
    }
    if (n == 0) return 0.0f;
    return 0.6f * (float) (n - shared) / (float) n + 0.4f * std::min (1.0f, 0.5f * (float) lead);
}

// Akkord mit der stärksten Auflösung zur Tonika (für das Ende einer Phrase)
inline Chord cadenceChord (const Key& key)
{
    const int sz = std::max (3, key.size());
    Chord best = diatonic (key, sz - 1);
    float bt = -1.0f;
    for (int d = 1; d < sz; ++d)
    {
        const auto c = diatonic (key, d);
        const float t = functionTension (key, c);
        if (t > bt + 1e-6f) { bt = t; best = c; }
    }
    return best;
}

// Spannungsbogen: 0 = aus (Folge unverändert). Je höher, desto klarer: Start auf der Tonika, Spannung steigt,
// der spannungsreichste Akkord steht am Ende und löst beim Wiederholen auf die Tonika auf. Gesperrte Akkorde bleiben.
inline void shapeTension (std::vector<Chord>& p, const Key& key, float amount)
{
    if (amount <= 0.001f || p.size() < 2) return;
    auto keep = [] (Chord& dst, Chord src) { src.len = dst.len; src.bass = dst.bass; src.locked = dst.locked; dst = src; };
    if (amount >= 0.25f && ! p.front().locked && functionTension (key, p.front()) > 0.3f) keep (p.front(), diatonic (key, 0));
    const size_t last = p.size() - 1;
    if (amount >= 0.5f)
    {
        // Mitte aufsteigend ordnen (nur freie Akkorde, Längen bleiben an ihrem Platz)
        std::vector<size_t> idx;
        for (size_t i = 1; i <= last; ++i) if (! p[i].locked) idx.push_back (i);
        std::vector<Chord> ch;
        for (size_t i : idx) ch.push_back (p[i]);
        std::stable_sort (ch.begin(), ch.end(), [&key] (const Chord& a, const Chord& b) { return functionTension (key, a) < functionTension (key, b); });
        for (size_t k = 0; k < idx.size(); ++k) keep (p[idx[k]], ch[k]);
    }
    if (amount >= 0.75f && ! p[last].locked && functionTension (key, p[last]) < 0.6f) keep (p[last], cadenceChord (key));
}

// ---------------- Complexity ----------------
// 0,5 = unverändert. Weniger: weniger Wechsel und Farben (Wiederholungen, reine Dreiklänge).
// Mehr: zusätzliche Farben, ein weiterer Akkord, gelegentlich ein Klangwechsel (P/L/R).
inline void applyComplexity (std::vector<Chord>& p, const Key& key, float complexity, std::mt19937& rng)
{
    if (std::abs (complexity - 0.5f) < 0.005f || p.empty()) return;
    std::uniform_real_distribution<float> uni (0.0f, 1.0f);
    if (complexity < 0.5f)
    {
        const float k = (0.5f - complexity) * 2.0f;
        for (size_t i = 0; i < p.size(); ++i)
        {
            if (p[i].locked) continue;
            if (uni (rng) < k) p[i].ext = 0;
            if (i > 0 && uni (rng) < k * 0.5f) { const int len = p[i].len, bass = p[i].bass; p[i] = p[i - 1]; p[i].len = len; p[i].bass = bass; p[i].locked = false; }
        }
        return;
    }
    const float k = (complexity - 0.5f) * 2.0f;
    for (auto& c : p)
        if (! c.locked && c.ext == 0 && uni (rng) < k * 0.6f) colourize (c, key, key.nearestDegree (c.root + 60), 1 + (int) (uni (rng) * 3.0f));
    if (p.size() < 8 && uni (rng) < k * 0.5f)
    {
        const size_t at = 1 + (size_t) (rng() % (uint32_t) p.size());
        Chord c = diatonic (key, key.nearestDegree (p[at - 1].root + 60) + 2);
        c.len = p[at - 1].len; c.bass = p[at - 1].bass;
        p.insert (p.begin() + (long) at, c);
    }
    if (uni (rng) < k * 0.3f)
    {
        std::vector<size_t> free;
        for (size_t i = 1; i < p.size(); ++i) if (! p[i].locked) free.push_back (i);
        if (! free.empty())
        {
            auto& c = p[free[rng() % free.size()]];
            const char ops[] = { 'P', 'L', 'R' };
            Chord b = c; b.kind = 0; b.ext = 0;
            Chord n = applyPLR (b, ops[rng() % 3u]);
            n.len = c.len; n.bass = c.bass;
            c = n;
        }
    }
}

// ---------------- Smart Mutation ----------------
// Verändert die Folge, ohne ihre Identität zu verlieren: Der erste Akkord bleibt als Anker, Längen und Bass bleiben,
// ersetzt wird nur durch Akkorde mit ähnlicher Funktion (ähnliche Spannung) und gemeinsamen Tönen.
// strength 0..1: wie viele Akkorde und wie weit entfernt.
inline int sharedTones (const Chord& a, const Chord& b)
{
    std::set<int> s;
    for (int iv : chordIntervals (a)) s.insert (posMod (a.root + iv, 12));
    int n = 0;
    for (int iv : chordIntervals (b)) n += (int) s.count (posMod (b.root + iv, 12));
    return n;
}

inline void smartMutate (std::vector<Chord>& p, const Key& key, float strength, float colour, std::mt19937& rng)
{
    std::vector<size_t> free;
    for (size_t i = 1; i < p.size(); ++i) if (! p[i].locked) free.push_back (i);
    if (free.empty()) return;
    std::shuffle (free.begin(), free.end(), rng);
    const size_t count = std::max<size_t> (1, (size_t) std::lround (strength * (float) free.size()));
    std::uniform_real_distribution<float> uni (0.0f, 1.0f);
    const int sz = std::max (3, key.size());
    for (size_t k = 0; k < count && k < free.size(); ++k)
    {
        auto& c = p[free[k]];
        const float t0 = functionTension (key, c);
        std::vector<Chord> cand;
        for (int d = 0; d < sz; ++d) cand.push_back (diatonic (key, d));
        if (strength > 0.6f) { Chord b = c; b.kind = 0; b.ext = 0; for (char op : { 'P', 'L', 'R' }) cand.push_back (applyPLR (b, op)); }
        // passende Kandidaten: nicht derselbe Akkord, Funktion nah, mit gemeinsamen Tönen (strenger bei kleiner Stärke)
        const float maxDiff = 0.15f + 0.45f * strength;
        const int minShared = strength < 0.4f ? 2 : 1;
        std::vector<Chord> ok;
        for (const auto& x : cand)
            if (! x.sameHarmony (c) && std::abs (functionTension (key, x) - t0) <= maxDiff && sharedTones (x, c) >= minShared) ok.push_back (x);
        if (ok.empty()) continue;
        Chord n = ok[rng() % ok.size()];
        if (uni (rng) < colour * 0.5f) colourize (n, key, key.nearestDegree (n.root + 60), 1 + (int) (uni (rng) * 2.0f));
        n.len = c.len; n.bass = c.bass;
        c = n;
    }
}

// ---------------- Orgelpunkt ----------------
enum PedalMode { PedalAsProg = 0, PedalOff, PedalRoot, PedalFifth, PedalAlternate, NumPedalModes };
inline const std::vector<const char*>& pedalNames()
{
    static const std::vector<const char*> n = { "Wie Folge", "Aus", "Grundton", "Quinte", "Grundton/Quinte im Wechsel" };
    return n;
}
// Tonklasse des Basstons unter dem Akkord (-1 = keiner)
inline int pedalBass (int mode, const Chord& c, const Key& key, int chordIndex)
{
    switch (mode)
    {
        case PedalOff:       return -1;
        case PedalRoot:      return posMod (key.degreeToNote (0), 12);
        case PedalFifth:     return posMod (key.degreeToNote (4), 12);
        case PedalAlternate: return posMod (key.degreeToNote (chordIndex % 2 == 0 ? 0 : 4), 12);
        default:             return c.bass;
    }
}

// ---------------- Rhythmische Variation ----------------
// 0 = Rhythmus unverändert. Sonst wechselt der Rhythmus pro Runde leicht: einzelne Schläge entfallen (nie der erste),
// manche werden geteilt, Betonungen wandern. Gleiche Runde und gleicher Akkord = gleiches Ergebnis.
inline uint32_t rvHash (uint32_t x) { x ^= x >> 16; x *= 2246822519u; x ^= x >> 13; x *= 3266489917u; x ^= x >> 16; return x; }
inline std::vector<Hit> varyHits (std::vector<Hit> h, float amount, int cycle, int chordIndex)
{
    if (amount <= 0.001f || h.empty()) return h;
    std::vector<Hit> out;
    for (size_t i = 0; i < h.size(); ++i)
    {
        const uint32_t r = rvHash ((uint32_t) cycle * 2654435761u + (uint32_t) chordIndex * 40503u + (uint32_t) i * 97u + 11u);
        const float u1 = (float) (r & 0xffff) / 65535.0f, u2 = (float) ((r >> 16) & 0xffff) / 65535.0f;
        auto x = h[i];
        if (i > 0 && u1 < amount * 0.25f) continue;                       // Schlag entfällt
        x.vel = std::clamp (x.vel * (1.0f - amount * 0.3f * u2 + (u2 > 0.8f ? amount * 0.2f : 0.0f)), 0.05f, 1.0f);
        if (x.len >= 0.5 && u2 < amount * 0.2f)                           // Schlag wird geteilt
        {
            auto a = x, b = x;
            a.len = x.len * 0.5; b.start = x.start + x.len * 0.5; b.len = x.len * 0.5; b.vel = x.vel * 0.8f;
            out.push_back (a); out.push_back (b);
            continue;
        }
        out.push_back (x);
    }
    return out;
}

// ---------------- Harmony Styles ----------------
// Ein Stil setzt Startwerte der Regler und lenkt RANDOM zu passenden Stimmungen und Bauweisen.
// Alle Regler bleiben danach frei veränderbar. Die Skala wird nicht verändert.
struct Style
{
    const char* name;
    float colour, courage, tension, complexity, arc, chaos, rhythmVar;
    int pedal, rhythm;
    std::vector<int> moods;                  // bevorzugte Stimmungen (Index in moods())
    std::array<float, NumMethods> methodMul; // Gewichte der Bauweisen (Stimmung, Pendel, Quinten, Filmisch, Orgelpunkt, Ausflug)
};

inline const std::vector<Style>& styles()
{
    static const std::vector<Style> s = {
        { "Frei (kein Stil)", 0.2f, 0.2f, 0.0f, 0.5f, 0.0f, 0.0f, 0.0f, PedalAsProg, Pad, {}, { 1, 1, 1, 1, 1, 1 } },
        { "Dark Psy",      0.10f, 0.25f, 0.30f, 0.35f, 0.60f, 0.10f, 0.15f, PedalRoot,      PsyStabs,   { 0, 2, 10, 5 },  { 1.0f, 3.0f, 0.5f, 0.5f, 2.0f, 0.5f } },
        { "Hypnotic",      0.15f, 0.10f, 0.10f, 0.20f, 0.30f, 0.00f, 0.20f, PedalRoot,      TranceGate, { 1, 2, 7 },      { 1.5f, 3.0f, 0.3f, 0.3f, 2.0f, 0.2f } },
        { "Euphoric",      0.45f, 0.20f, 0.25f, 0.60f, 0.80f, 0.00f, 0.10f, PedalAsProg,    Pump,       { 4, 9, 3 },      { 2.0f, 0.5f, 2.0f, 1.0f, 0.5f, 1.0f } },
        { "Experimental",  0.60f, 0.80f, 0.60f, 0.85f, 0.20f, 0.30f, 0.50f, PedalAsProg,    Broken,     { 5, 11 },        { 0.5f, 0.5f, 1.0f, 3.0f, 0.5f, 2.0f } },
        { "Psychedelic",   0.50f, 0.55f, 0.40f, 0.65f, 0.50f, 0.15f, 0.30f, PedalRoot,      PsyStabs,   { 5, 11, 7 },     { 1.0f, 1.5f, 0.5f, 2.0f, 1.0f, 1.0f } },
        { "Emotional",     0.50f, 0.20f, 0.30f, 0.55f, 0.70f, 0.00f, 0.05f, PedalAsProg,    Pad,        { 6, 4 },         { 2.0f, 0.5f, 1.5f, 1.0f, 0.5f, 1.0f } },
        { "Melodic",       0.30f, 0.15f, 0.20f, 0.50f, 0.60f, 0.00f, 0.10f, PedalAsProg,    ArpUp,      { 4, 6, 9 },      { 1.5f, 0.5f, 2.0f, 1.0f, 0.5f, 0.5f } },
        { "Atmospheric",   0.55f, 0.30f, 0.15f, 0.40f, 0.20f, 0.05f, 0.10f, PedalRoot,      Pad,        { 7, 11, 8 },     { 1.0f, 0.5f, 0.5f, 1.5f, 2.0f, 0.5f } },
        { "Hi-Tech",       0.10f, 0.35f, 0.45f, 0.30f, 0.50f, 0.10f, 0.35f, PedalRoot,      Stabs332,   { 0, 2, 10 },     { 1.0f, 3.0f, 0.5f, 0.5f, 1.5f, 0.5f } },
    };
    return s;
}
inline std::vector<const char*> styleNames()
{
    std::vector<const char*> n;
    for (auto& s : styles()) n.push_back (s.name);
    return n;
}
} // namespace psy::harmony
