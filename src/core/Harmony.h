#pragma once
// AKKORDE OHNE THEORIE: passende Akkorde der Skala, Stimmungs-Folgen, Zufalls-Folgen (6 Bauweisen),
// Mutation, Farben (sus/7/add9), weiche Stimmführung und Akkord-Rhythmen.
// Alles in Skalenstufen gedacht -> passt automatisch zu Tonart und Skala oben.
#include "Muster.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>
#include <string>
#include <vector>

namespace psy::harmony
{
// ---------------- Akkorde der Skala ----------------
// Dreiklang auf Stufe deg (Terzen in der Skala geschichtet)
inline bool allInScale (const Key& key, const Chord& c)
{
    for (int iv : chordIntervals (c)) if (! key.isInScale (c.root + iv)) return false;
    return true;
}

inline Chord diatonic (const Key& key, int deg)
{
    const int a = key.degreeToNote (deg), b = key.degreeToNote (deg + 2), c = key.degreeToNote (deg + 4);
    Chord ch;
    ch.root = posMod (a, 12);
    const int third = b - a, fifth = c - a;
    ch.minor = third <= 3;
    if (fifth == 6 && third == 3) ch.kind = 1;                 // vermindert
    else if (fifth == 8 && third == 4) ch.kind = 2;            // übermäßig
    if (allInScale (key, ch)) return ch;
    // Skalen mit weniger/mehr als 7 Tönen: passenden Akkord auf diesem Grundton suchen
    const int kinds[][2] = { { 0, 1 }, { 0, 0 }, { 4, 0 }, { 3, 0 }, { 1, 1 }, { 6, 0 }, { 5, 0 }, { 7, 0 } };
    for (auto& k : kinds)
    {
        Chord t; t.root = ch.root; t.kind = k[0]; t.minor = k[1] == 1;
        if (allInScale (key, t)) return t;
    }
    ch.kind = 7;
    return ch;
}

// Farbe aus der Skala: Septime bzw. None nur, wenn sie in der Skala liegt
inline void colourize (Chord& ch, const Key& key, int deg, int want)   // want: 0 nichts, 1 Septime, 2 add9, 3 sus
{
    if (want == 1)
    {
        const int sev = posMod (key.degreeToNote (deg + 6) - key.degreeToNote (deg), 12);
        ch.ext = (ch.kind == 0 || ch.kind == 1) ? (sev == 11 ? 3 : sev == 10 ? 1 : 0) : 0;
    }
    else if (want == 2)
    {
        if (ch.kind <= 4) ch.ext = 2;   // wird unten geprüft
    }
    else if (want == 3 && ch.kind == 0)
    {
        Chord t = ch; t.kind = 4;
        if (allInScale (key, t)) { ch.kind = 4; return; }
        t.kind = 3;
        if (allInScale (key, t)) ch.kind = 3;
    }
    if (ch.ext != 0)
    {
        Chord t = ch;
        if (! allInScale (key, t)) ch.ext = 0;
    }
}

// Stufen-Name (I, ii, ♭II …) relativ zur Tonart
inline std::string roman (const Key& key, const Chord& c)
{
    static const char* up[] = { "I", "bII", "II", "bIII", "III", "IV", "#IV", "V", "bVI", "VI", "bVII", "VII" };
    std::string r = up[posMod (c.root - key.root, 12)];
    const bool lower = c.minor || c.kind == 1;
    if (lower) for (auto& ch : r) if (ch != 'b' && ch != '#') ch = (char) std::tolower ((unsigned char) ch);
    if (c.kind == 1) r += "\xc2\xb0";
    if (c.kind == 2) r += "+";
    return r;
}

// Gefühl eines Akkords in der Tonart (für Farben und Beschriftung)
enum Feel { Home = 0, Dark, Motion, Light, Tension, Wide };
inline Feel feel (const Key& key, const Chord& c)
{
    switch (posMod (c.root - key.root, 12))
    {
        case 0:  return Home;
        case 1:  case 6: return Dark;
        case 2:  case 5: return Motion;
        case 3:  case 4: case 8: case 9: return Light;
        case 7:  case 11: return Tension;
        default: return Wide;
    }
}
inline const std::vector<const char*>& feelNames()
{
    static const std::vector<const char*> n = { "Zuhause", "Dunkel", "Bewegung", "Licht", "Spannung", "Weite" };
    return n;
}

// ---------------- Stimmungs-Folgen (in Stufen) ----------------
struct Mood { const char* name; std::vector<int> degrees; std::vector<int> lens; int colour; bool pedal; };
inline const std::vector<Mood>& moods()
{
    static const std::vector<Mood> m = {
        { "Dunkel & treibend",  { 0, 0, 1, 0 },       { 2, 2, 2, 2 }, 0, false },
        { "Hypnotisch",         { 0, 6, 0, 6 },       { 3, 3, 3, 3 }, 0, false },
        { "Psy-Pendel",         { 0, 1 },             { 3, 3 },       0, false },
        { "Spannung → Drop",    { 0, 3, 5, 4 },       { 2, 2, 2, 2 }, 1, false },
        { "Episch",             { 0, 5, 2, 6 },       { 3, 3, 3, 3 }, 0, false },
        { "Mystisch",           { 0, 1, 5, 1 },       { 2, 2, 2, 2 }, 3, false },
        { "Melancholisch",      { 0, 5, 3, 4 },       { 2, 2, 2, 2 }, 1, false },
        { "Schwebend",          { 0, 2, 0, 4 },       { 3, 3, 3, 3 }, 3, false },
        { "Orgelpunkt (Trance)",{ 0, 5, 3, 6 },       { 2, 2, 2, 2 }, 2, true },
        { "Aufstieg",           { 0, 1, 2, 3 },       { 2, 2, 2, 2 }, 0, false },
        { "Ritual",             { 0, 0, 6, 1 },       { 2, 2, 1, 1 }, 0, false },
        { "Weltraum",           { 0, 2, 4, 2 },       { 3, 3, 3, 3 }, 2, false },
    };
    return m;
}

inline std::vector<Chord> fromMood (const Key& key, int moodIndex, float colour, std::mt19937& rng)
{
    const auto& m = moods()[(size_t) std::clamp (moodIndex, 0, (int) moods().size() - 1)];
    std::uniform_real_distribution<float> uni (0.0f, 1.0f);
    std::vector<Chord> out;
    for (size_t i = 0; i < m.degrees.size(); ++i)
    {
        auto ch = diatonic (key, m.degrees[i]);
        int want = 0;
        if (m.colour > 0 && uni (rng) < 0.5f + colour * 0.5f) want = m.colour;
        else if (uni (rng) < colour * 0.6f) want = 1 + (int) (uni (rng) * 3.0f);
        colourize (ch, key, m.degrees[i], want);
        ch.len = m.lens[i % m.lens.size()];
        if (m.pedal) ch.bass = posMod (key.root, 12);
        out.push_back (ch);
    }
    return out;
}

// ---------------- Zufalls-Folgen ----------------
enum Method { MMood = 0, MPendulum, MFifths, MFilm, MPedal, MBorrow, NumMethods };
inline const std::vector<const char*>& methodNames()
{
    static const std::vector<const char*> n = { "Stimmung", "Psy-Pendel", "Quinten-Wanderung", "Filmisch (ein Ton bewegt sich)", "Orgelpunkt", "Ausflug" };
    return n;
}

struct RandomSettings
{
    float surprise = 0.5f;   // 0 = nah an der letzten Folge, 1 = komplett neu
    float colour = 0.2f;     // 0 = Dreiklänge, 1 = viele Farben
    float courage = 0.2f;    // 0 = streng in der Skala, 1 = Ausflüge erlaubt
    int forceMethod = -1;
    // Harmony Style (Phase 4): bevorzugte Stimmungen und Gewichte der Bauweisen. Leer bzw. 1 = wie bisher.
    std::vector<int> moodPool;
    float methodMul[6] = { 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f };
};

inline uint32_t progHash (const std::vector<Chord>& p)
{
    uint32_t h = 2166136261u;
    for (auto& c : p) { h ^= (uint32_t) (c.pack() & 0x3ff); h *= 16777619u; }
    return h;
}

// Längen-Muster für eine Folge mit n Akkorden
inline void randomLengths (std::vector<Chord>& p, std::mt19937& rng)
{
    const int n = (int) p.size();
    const int pick = (int) (rng() % 6u);
    for (int i = 0; i < n; ++i)
    {
        int l = 2;                                         // 1 Takt
        switch (pick)
        {
            case 1: l = 3; break;                          // alle 2 Takte
            case 2: l = (i == n - 1) ? 3 : 2; break;       // letzter länger
            case 3: l = (i % 2 == 0) ? 3 : 2; break;       // lang-kurz
            case 4: l = (n >= 4 && i >= n - 2) ? 1 : 2; break;   // am Ende schneller
            case 5: l = n <= 2 ? 4 : 2; break;             // Pendel: lange Flächen
            default: break;
        }
        if (! p[(size_t) i].locked) p[(size_t) i].len = l;
    }
}

inline std::vector<Chord> generate (const Key& key, const RandomSettings& s, std::mt19937& rng, int* methodOut = nullptr)
{
    std::uniform_real_distribution<float> uni (0.0f, 1.0f);
    const int sz = std::max (3, key.size());
    // Bauweise wählen (Mut erlaubt die freieren)
    std::vector<float> w = { 3.0f, 2.0f, 2.0f, 0.6f + 2.4f * s.courage, 1.5f, 0.3f + 2.0f * s.courage };
    for (size_t k = 0; k < w.size() && k < 6; ++k) w[k] *= s.methodMul[k];
    int method = s.forceMethod;
    if (method < 0)
    {
        float sum = 0.0f; for (float x : w) sum += x;
        float x = uni (rng) * sum;
        method = 0;
        for (int k = 0; k < (int) w.size(); ++k) if ((x -= w[(size_t) k]) <= 0.0f) { method = k; break; }
    }
    if (methodOut != nullptr) *methodOut = method;
    std::vector<Chord> out;
    auto addDeg = [&] (int deg)
    {
        auto ch = diatonic (key, deg);
        if (uni (rng) < s.colour * 0.7f) colourize (ch, key, deg, 1 + (int) (uni (rng) * 3.0f));
        out.push_back (ch);
    };
    switch (method)
    {
        case MMood:
            out = fromMood (key, s.moodPool.empty() ? (int) (rng() % moods().size()) : s.moodPool[(size_t) (rng() % (uint32_t) s.moodPool.size())], s.colour, rng);
            // leichte Variation: einen Akkord durch einen Nachbarn ersetzen
            if (out.size() > 2 && uni (rng) < 0.5f)
            {
                const int i = 1 + (int) (rng() % (out.size() - 1));
                const int deg = (int) (rng() % (uint32_t) sz);
                auto ch = diatonic (key, deg); ch.len = out[(size_t) i].len; ch.bass = out[(size_t) i].bass;
                out[(size_t) i] = ch;
            }
            break;
        case MPendulum:
        {
            // zwei bis drei Akkorde, die nah beieinander liegen (Halbton-Reibung bevorzugt)
            int other = 1;
            for (int d = 1; d < sz; ++d)
                if (posMod (key.degreeToNote (d) - key.degreeToNote (0), 12) == 1) { other = d; break; }
            if (uni (rng) < 0.4f) other = (uni (rng) < 0.5f) ? sz - 1 : 5 % sz;
            addDeg (0); addDeg (other);
            if (uni (rng) < 0.45f) { addDeg (0); addDeg ((other + (uni (rng) < 0.5f ? 1 : sz - 1)) % sz); }
            break;
        }
        case MFifths:
        {
            int deg = 0;
            const int n = 3 + (int) (rng() % 4u);
            for (int i = 0; i < n; ++i)
            {
                addDeg (deg);
                deg = posMod (deg + (uni (rng) < 0.65f ? 3 : 4) * (uni (rng) < 0.7f ? 1 : -1), sz);   // Quarte/Quinte in der Skala
            }
            break;
        }
        case MFilm:
        {
            // P/L/R-Kette: es bewegt sich immer nur ein Ton (verlässt die Skala manchmal – klingt magisch)
            Chord c = diatonic (key, 0);
            c.kind = 0; c.ext = 0;
            const int n = 3 + (int) (rng() % 4u);
            const char ops[] = { 'P', 'L', 'R' };
            for (int i = 0; i < n; ++i)
            {
                out.push_back (c);
                for (int tries = 0; tries < 6; ++tries)
                {
                    Chord nx = applyPLR (c, ops[rng() % 3u]);
                    bool inScale = true;
                    for (int iv : chordIntervals (nx)) if (! key.isInScale (nx.root + iv)) inScale = false;
                    if (inScale || uni (rng) < s.courage) { c = nx; break; }
                }
            }
            break;
        }
        case MPedal:
        {
            const int n = 3 + (int) (rng() % 3u);
            int deg = 0;
            for (int i = 0; i < n; ++i)
            {
                addDeg (deg);
                out.back().bass = posMod (key.root, 12);
                deg = posMod (deg + 1 + (int) (rng() % (uint32_t) (sz - 1)), sz);
            }
            break;
        }
        default:   // Ausflug: in der Skala, ein Akkord aus der Paralleltonart (Dur <-> Moll)
        {
            const int n = 4;
            for (int i = 0; i < n; ++i) addDeg (i == 0 ? 0 : (int) (rng() % (uint32_t) sz));
            const int i = 1 + (int) (rng() % 3u);
            auto& c = out[(size_t) i];
            if (c.kind == 0) c = applyPLR (c, 'P');
            break;
        }
    }
    if (out.empty()) addDeg (0);
    randomLengths (out, rng);
    return out;
}

// Ein (nicht gesperrter) Akkord wird gegen einen verwandten getauscht
inline void mutate (std::vector<Chord>& p, const Key& key, float courage, float colour, std::mt19937& rng)
{
    std::vector<int> free;
    for (int i = 0; i < (int) p.size(); ++i) if (! p[(size_t) i].locked) free.push_back (i);
    if (free.empty()) return;
    std::uniform_real_distribution<float> uni (0.0f, 1.0f);
    const int i = free[(size_t) (rng() % free.size())];
    auto& c = p[(size_t) i];
    const int len = c.len, bass = c.bass;
    const float r = uni (rng);
    if (r < 0.55f)
    {
        // Nachbar in der Skala (teilt zwei Töne: Terz darüber/darunter)
        const int deg = key.nearestDegree (c.root + 60) + (uni (rng) < 0.5f ? 2 : -2);
        c = diatonic (key, deg);
    }
    else if (r < 0.75f + 0.15f * courage)
    {
        const char ops[] = { 'P', 'L', 'R' };
        Chord base = c; base.kind = 0; base.ext = 0;
        c = applyPLR (base, ops[rng() % 3u]);
    }
    else
    {
        const int deg = key.nearestDegree (c.root + 60);
        c = diatonic (key, deg);
        colourize (c, key, deg, 1 + (int) (uni (rng) * 3.0f));
    }
    if (uni (rng) < colour * 0.5f && c.ext == 0) colourize (c, key, key.nearestDegree (c.root + 60), 1 + (int) (uni (rng) * 2.0f));
    c.len = len; c.bass = bass;
}

// ---------------- Stimmführung ----------------
// Wählt Lage/Umkehrung mit möglichst kleinen Bewegungen zum vorigen Akkord, um 'center' herum
inline std::vector<int> voiceLead (const Chord& c, const std::vector<int>& prev, int center)
{
    const auto iv = chordIntervals (c);
    std::vector<int> best;
    int bestCost = 1 << 30;
    for (int base = center - 14; base <= center + 2; ++base)
    {
        if (posMod (base - c.root, 12) != 0) continue;
        const int n = (int) iv.size();
        for (int inv = 0; inv < n; ++inv)
        {
            std::vector<int> v;
            for (int k = 0; k < n; ++k)
            {
                int note = base + iv[(size_t) ((k + inv) % n)];
                if (k + inv >= n) note += 12;
                v.push_back (note);
            }
            std::sort (v.begin(), v.end());
            if (v.front() < center - 9 || v.back() > center + 14) continue;
            int cost = 0;
            if (prev.empty()) { for (int x : v) cost += std::abs (x - center - 4); }
            else if (prev.size() == v.size()) { for (size_t q = 0; q < v.size(); ++q) cost += std::abs (v[q] - prev[q]); }
            else
                for (int x : v)
                {
                    int m = 1000;
                    for (int y : prev) m = std::min (m, std::abs (x - y));
                    cost += m;
                }
            if (cost < bestCost) { bestCost = cost; best = v; }
        }
    }
    if (best.empty()) best = chordNotes (c, center);
    return best;
}

// ---------------- Akkord-Rhythmus ----------------
enum Rhythm { Pad = 0, PsyStabs, TranceGate, Pump, Broken, ArpUp, ArpDown, Arp8, Stabs332, ArpRhythm,   // ArpRhythm = der ARP spielt die Akkorde
             // ab hier: Chord-Rhythm-Generator (neu, hinten angehängt -> alte Projekte unverändert)
             RQuarter, REighth, RSixteenth, RSyncopated, RDotted, RTriplets, RRandom, RAccentShift,
             RSkank, RSkankDouble, RSwellPad,   // 11.12.: Reggae-Skank (2 und 4), Skank doppelt (2+/4+), Atmosphäre (lange Fläche alle 2 Takte neu)
             RCallStab,                         // 11.12. abends: einzelner Stab am Akkord-Anfang (Frage & Antwort)
             NumRhythms };
constexpr int NumClassicRhythms = RAccentShift + 1;   // für die alten Zufalls-Funktionen (gleiches Verhalten wie vorher)
inline const std::vector<const char*>& rhythmNames()
{
    static const std::vector<const char*> n = { "Gehalten (Fläche)", "Psy-Stabs (Offbeat)", "Trance-Gate (16tel)", "Pumpen", "Gebrochen (auf und ab)",
                                                "Arpeggio aufwärts (16tel)", "Arpeggio abwärts (16tel)", "Arpeggio 8tel", "Stabs 3-3-2",
                                                "ARP (Arpeggiator spielt die Akkorde)",
                                                "Viertel", "Achtel", "Sechzehntel", "Synkopiert", "Punktiert (3/16)", "Triolen",
                                                "Zufalls-Rhythmus", "Akzent wandert",
                                                "Reggae-Skank (2 und 4)", "Skank doppelt (2+ und 4+)", "Atmosphäre (lange Fläche)",
                                                "Einzelner Stab (Frage & Antwort)" };
    return n;
}
struct Hit { double start; double len; int voice; float vel; };   // voice -1 = alle Töne
// Schläge innerhalb eines Akkords (Länge in Beats), relativ zum Akkord-Anfang
// seed: nur für Zufalls-Rhythmus / Akzent wandert (z. B. Akkord-Nummer + Runde); alle alten Rhythmen ignorieren ihn
inline std::vector<Hit> hits (int rhythm, double lenBeats, int voices, uint32_t seed = 0)
{
    std::vector<Hit> out;
    const int sixteenths = std::max (1, (int) std::lround (lenBeats * 4.0));
    auto mix = [] (uint32_t x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16; return x; };
    switch (rhythm)
    {
        case RQuarter:
            for (int i = 0; i < sixteenths; i += 4) out.push_back ({ i * 0.25, 0.8, -1, i % 16 == 0 ? 1.0f : 0.82f });
            break;
        case REighth:
            for (int i = 0; i < sixteenths; i += 2) out.push_back ({ i * 0.25, 0.4, -1, i % 4 == 0 ? 0.95f : 0.72f });
            break;
        case RSixteenth:
            for (int i = 0; i < sixteenths; ++i) out.push_back ({ i * 0.25, 0.19, -1, i % 4 == 0 ? 0.95f : (i % 2 == 0 ? 0.78f : 0.62f) });
            break;
        case RSyncopated:
        {
            static const int pos[] = { 0, 3, 6, 10, 12 };      // 16tel-Raster pro Takt: 1, 1e+, 2+, 3+ , 4
            for (int i = 0; i < sixteenths; ++i)
                for (int p : pos) if (i % 16 == p) out.push_back ({ i * 0.25, p == 0 ? 0.6 : 0.4, -1, p == 0 || p == 6 ? 1.0f : 0.8f });
            break;
        }
        case RDotted:
            for (int i = 0; i < sixteenths; i += 3) out.push_back ({ i * 0.25, 0.6, -1, i % 12 == 0 ? 1.0f : 0.8f });
            break;
        case RTriplets:
            for (int k = 0; k * (1.0 / 3.0) < lenBeats - 1e-6; ++k)
                out.push_back ({ k / 3.0, 0.26, -1, k % 3 == 0 ? 0.95f : 0.72f });
            break;
        case RRandom:
        {
            // immer auf der Eins, dazwischen 16tel mit wechselnder Dichte – pro seed (Akkord/Runde) gleich
            for (int i = 0; i < sixteenths; ++i)
            {
                const uint32_t h = mix (seed * 2654435761u + (uint32_t) i * 40503u + 17u);
                const float u = (float) (h & 0xffffu) / 65536.0f;
                const float p = i == 0 ? 1.0f : (i % 4 == 0 ? 0.7f : (i % 2 == 0 ? 0.45f : 0.28f));
                if (u < p) out.push_back ({ i * 0.25, (h >> 20) % 3u == 0u ? 0.45 : 0.2, -1, i % 4 == 0 ? 0.95f : 0.7f });
            }
            break;
        }
        case RAccentShift:
        {
            // 8tel-Puls, der Akzent wandert jede Runde/jeden Akkord eine 8tel weiter
            const int shift = (int) (seed % 8u);
            for (int i = 0; i < sixteenths; i += 2)
                out.push_back ({ i * 0.25, 0.35, -1, ((i / 2) % 8 == shift || (i / 2) % 8 == (shift + 3) % 8) ? 1.0f : 0.6f });
            break;
        }
        case PsyStabs:
            for (int i = 0; i < sixteenths; ++i) if (i % 4 == 2) out.push_back ({ i * 0.25, 0.18, -1, 0.9f });
            break;
        case RSkank:        // Reggae: kurzer Akkord auf 2 und 4
            for (int i = 0; i < sixteenths; ++i) if (i % 8 == 4) out.push_back ({ i * 0.25, 0.3, -1, 0.9f });
            if (out.empty()) out.push_back ({ std::min (0.5, lenBeats * 0.5), 0.3, -1, 0.9f });   // 17.12.: Akkord kürzer als 2 Beats blieb stumm -> Skank auf dem Offbeat
            break;
        case RSkankDouble:  // doppelter Skank: 2, 2+, 4, 4+
            for (int i = 0; i < sixteenths; ++i) if (i % 8 == 4 || i % 8 == 6) out.push_back ({ i * 0.25, 0.22, -1, i % 8 == 4 ? 0.9f : 0.7f });
            if (out.empty()) out.push_back ({ std::min (0.5, lenBeats * 0.5), 0.22, -1, 0.9f });   // 17.12.: kurzer Akkord blieb stumm
            break;
        case RCallStab:     // Frage & Antwort: ein kurzer Stab am Anfang des Akkords, danach Stille
            out.push_back ({ 0.0, std::min (1.5, lenBeats), -1, 1.0f });
            break;
        case RSwellPad:     // Atmosphäre: lange, leise Fläche, alle 2 Takte neu angeschlagen
            for (int i = 0; i < sixteenths; i += 32) out.push_back ({ i * 0.25, std::min (7.9, lenBeats - i * 0.25), -1, 0.55f });
            break;
        case TranceGate:
        {
            static const bool gate[16] = { 1, 1, 0, 1, 1, 0, 1, 1, 1, 1, 0, 1, 1, 0, 1, 0 };
            for (int i = 0; i < sixteenths; ++i) if (gate[i % 16]) out.push_back ({ i * 0.25, 0.16, -1, i % 4 == 0 ? 1.0f : 0.75f });
            break;
        }
        case Pump:
            for (int b = 0; b < (int) std::ceil (lenBeats - 1e-6); ++b) out.push_back ({ b + 0.25, 0.65, -1, 0.85f });
            break;
        case Broken:
        {
            const int n = std::max (1, voices);
            for (int i = 0; i < sixteenths; ++i)
            {
                const int per = std::max (1, 2 * n - 2);
                const int q = i % per;
                const int v = n == 1 ? 0 : (q < n ? q : per - q);
                out.push_back ({ i * 0.25, 0.22, v, i % 4 == 0 ? 0.95f : 0.72f });
            }
            break;
        }
        case ArpUp:
        case ArpDown:
        case Arp8:
        {
            const int n = std::max (1, voices);
            const int stepLen = rhythm == Arp8 ? 2 : 1;
            for (int i = 0, k = 0; i < sixteenths; i += stepLen, ++k)
            {
                const int v = rhythm == ArpDown ? n - 1 - (k % n) : k % n;
                out.push_back ({ i * 0.25, 0.22 * stepLen, v, i % 4 == 0 ? 0.95f : 0.75f });
            }
            break;
        }
        case Stabs332:
        {
            static const int pos[] = { 0, 3, 6 };   // 3+3+2 im 8tel-Raster pro Takt-Hälfte (16tel: 0, 3, 6 von 8)
            for (int i = 0; i < sixteenths; ++i)
                for (int p : pos) if (i % 8 == p) out.push_back ({ i * 0.25, 0.2, -1, p == 0 ? 1.0f : 0.82f });
            break;
        }
        default:
            out.push_back ({ 0.0, lenBeats * 0.97, -1, 0.85f });
            break;
    }
    return out;
}

inline double lenToBeats (int len, double defaultBeats)
{
    switch (len) { case 1: return 2.0; case 2: return 4.0; case 3: return 8.0; case 4: return 16.0;
                   case 5: return 1.0; case 6: return 3.0; case 7: return 6.0;   // neu (Code 5..7, passt in die gespeicherten 3 Bit)
                   default: return defaultBeats; }
}
inline const std::vector<const char*>& lenNames()
{
    static const std::vector<const char*> n = { "Standard (Knob)", "½ Takt", "1 Takt", "2 Takte", "4 Takte", "¼ Takt", "¾ Takt", "1½ Takte" };
    return n;
}
// Ganze Folge halb (factor 0.5) oder doppelt (2.0) so lang: jeder Akkord bekommt den Längen-Code mit genau der
// halben/doppelten Dauer. „Standard (Knob)“ wird über defaultBeats aufgelöst. Geht das nicht für alle Akkorde exakt
// (z. B. ¼ Takt halbieren), bleibt die Folge unverändert und es wird false geliefert.
inline bool scaleLens (std::vector<Chord>& prog, double factor, double defaultBeats)
{
    std::vector<int> codes;
    for (const auto& c : prog)
    {
        const double want = lenToBeats (c.len, defaultBeats) * factor;
        int found = -1;
        for (int code = 1; code <= 7 && found < 0; ++code)
            if (std::abs (lenToBeats (code, defaultBeats) - want) < 1e-9) found = code;
        if (found < 0) return false;
        codes.push_back (found);
    }
    for (size_t i = 0; i < prog.size(); ++i) prog[i].len = codes[i];
    return true;
}
} // namespace psy::harmony
