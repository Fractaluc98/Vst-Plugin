#pragma once
// Akkord-Erweiterungen (alles optional, Standardwerte = Klang wie bisher):
//   - Fraktale Akkordfolgen (Fibonacci, Goldener Schnitt, Selbstähnlich, Sierpinski, Stern-Polygon, Terz-Spirale)
//   - Transformationen einer bestehenden Folge (rückwärts, spiegeln, Dur<->Moll, Stufe hoch/tief, Ersatzakkorde, verdoppeln)
//   - Wiedergabe-Effekte: Spannung (harmonisch -> verträumt -> dissonant), Voicing, Evolution, Chaos
//   - Melodie aus den gespielten Akkorden
// Die Wiedergabe-Effekte verändern die gespeicherte Folge nie – sie wirken nur beim Abspielen.
#include "Harmony.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>
#include <vector>

namespace psy::chordfx
{
inline uint32_t hash (uint32_t x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16; return x; }
inline float unit (uint32_t h) { return (float) (h & 0xffffffu) / 16777216.0f; }

// Stufe (0..size-1) eines Akkord-Grundtons in der Tonart, -1 wenn außerhalb
inline int degreeOf (const Key& key, int rootPc)
{
    for (int d = 0; d < key.size(); ++d) if (posMod (key.degreeToNote (d), 12) == posMod (rootPc, 12)) return d;
    return -1;
}

// ---------------- Fraktale Akkordfolgen ----------------
enum Fractal { FFibonacci = 0, FGolden, FSelfSimilar, FSierpinski, FStar, FSpiral, NumFractals };
inline const std::vector<const char*>& fractalNames()
{
    static const std::vector<const char*> n = { "Fibonacci", "Goldener Schnitt", "Selbstähnlich (A B A A B …)", "Sierpinski-Dreieck",
                                                "Stern-Polygon", "Terz-Spirale" };
    return n;
}

inline std::vector<Chord> fractalProgression (const Key& key, int which, float colour, std::mt19937& rng)
{
    std::uniform_real_distribution<float> uni (0.0f, 1.0f);
    const int sz = std::max (3, key.size());
    std::vector<int> degs, lens;
    switch (which)
    {
        case FFibonacci:
        {
            // Fibonacci-Zahlen modulo Skala: 0 1 1 2 3 5 8 13 … – wächst, faltet sich zurück
            const int n = uni (rng) < 0.5f ? 4 : 8;
            const int off = (int) (rng() % 3u);
            long a = 0, b = 1;
            for (int i = 0; i < off; ++i) { const long t = a + b; a = b; b = t; }
            for (int i = 0; i < n; ++i) { degs.push_back ((int) (a % sz)); const long t = a + b; a = b; b = t % 1000; }
            degs[0] = 0;
            for (int i = 0; i < n; ++i) lens.push_back (n == 4 ? 2 : 1);
            break;
        }
        case FGolden:
        {
            // Beatty-Folge: Stufe = ⌊i·φ·k⌋ mod Skala – gleichmäßig verteilt, nie periodisch
            const double phi = 1.6180339887;
            const int k = 1 + (int) (rng() % 3u);
            const int n = 4 + 2 * (int) (rng() % 3u);
            for (int i = 0; i < n; ++i) degs.push_back ((int) std::floor ((double) i * phi * (double) k) % sz);
            for (int i = 0; i < n; ++i) lens.push_back (i % 2 == 0 ? 2 : 1);
            break;
        }
        case FSelfSimilar:
        {
            // Thue-Morse: das Muster enthält sich selbst (A B B A B A A B) – Teil 2 eine Stufe versetzt
            const int a = 0, b = 1 + (int) (rng() % (uint32_t) (sz - 1));
            const int shift = (int) (rng() % 3u) + 2;
            for (int i = 0; i < 8; ++i)
            {
                int bits = 0; for (int x = i; x > 0; x >>= 1) bits += x & 1;
                degs.push_back (((bits & 1) ? b : a) + (i >= 4 ? shift : 0));
                lens.push_back (1);
            }
            break;
        }
        case FSierpinski:
        {
            // Pascal-Dreieck modulo 2: ungerade = Terz-Sprung, gerade = Schritt – Muster im Muster
            const int row = 4 + (int) (rng() % 4u);
            long c = 1;
            int deg = 0;
            for (int k = 0; k <= row && (int) degs.size() < 8; ++k)
            {
                degs.push_back (deg);
                deg += (c & 1) ? 2 : 1;
                c = c * (row - k) / (k + 1);
            }
            for (size_t i = 0; i < degs.size(); ++i) lens.push_back (degs.size() <= 4 ? 2 : 1);
            break;
        }
        case FStar:
        {
            // Stern-Polygon {n/k}: in festen Sprüngen durch die Skala, bis der Stern sich schließt
            const int k = uni (rng) < 0.5f ? 2 : 3;
            const int n = std::min (sz, 8);
            for (int i = 0; i < n; ++i) degs.push_back ((i * k) % sz);
            for (int i = 0; i < n; ++i) lens.push_back (n <= 4 ? 2 : 1);
            break;
        }
        default:
        {
            // Terz-Spirale: in Terzen aufwärts, die Längen schrumpfen wie eine Spirale (4 3 2 2 1 1 …)
            static const int sl[] = { 3, 3, 2, 2, 1, 1 };
            const int n = 4 + (int) (rng() % 3u);
            for (int i = 0; i < n; ++i) { degs.push_back ((i * 2) % sz); lens.push_back (sl[std::min (i, 5)]); }
            break;
        }
    }
    std::vector<Chord> out;
    for (size_t i = 0; i < degs.size(); ++i)
    {
        const int d = posMod (degs[i], sz);
        auto ch = harmony::diatonic (key, d);
        if (uni (rng) < colour * 0.7f) harmony::colourize (ch, key, d, 1 + (int) (uni (rng) * 3.0f));
        ch.len = lens[i];
        out.push_back (ch);
    }
    return out;
}

// ---------------- Transformationen ----------------
enum Transform { TReverse = 0, TMirror, TParallel, TUp, TDown, TSubstitute, TDouble, NumTransforms };
inline const std::vector<const char*>& transformNames()
{
    static const std::vector<const char*> n = { "Rückwärts", "Spiegeln (um den Grundton)", "Dur ↔ Moll tauschen", "Eine Stufe höher", "Eine Stufe tiefer",
                                                "Ersatzakkorde (verwandte Akkorde)", "Verdoppeln + leicht variieren" };
    return n;
}

inline void transform (std::vector<Chord>& p, const Key& key, int which, float courage, float colour, std::mt19937& rng)
{
    if (p.empty()) return;
    const int sz = std::max (3, key.size());
    auto shiftChord = [&] (Chord& c, int by)
    {
        const int d = degreeOf (key, c.root);
        if (d < 0) return;
        auto n = harmony::diatonic (key, posMod (d + by, sz));
        n.len = c.len; n.bass = c.bass; n.locked = c.locked;
        c = n;
    };
    switch (which)
    {
        case TReverse:
        {
            // gesperrte Akkorde bleiben an ihrem Platz
            std::vector<int> freeIdx;
            for (int i = 0; i < (int) p.size(); ++i) if (! p[(size_t) i].locked) freeIdx.push_back (i);
            std::vector<Chord> vals;
            for (int i : freeIdx) vals.push_back (p[(size_t) i]);
            std::reverse (vals.begin(), vals.end());
            for (size_t k = 0; k < freeIdx.size(); ++k) p[(size_t) freeIdx[k]] = vals[k];
            break;
        }
        case TMirror:
            for (auto& c : p)
            {
                if (c.locked) continue;
                const int d = degreeOf (key, c.root);
                if (d > 0) shiftChord (c, posMod (-d, sz) - d);
            }
            break;
        case TParallel:
            for (auto& c : p) if (! c.locked && c.kind == 0) { const int len = c.len, bass = c.bass; c = psy::applyPLR (c, 'P'); c.len = len; c.bass = bass; }
            break;
        case TUp:   for (auto& c : p) if (! c.locked) shiftChord (c, 1); break;
        case TDown: for (auto& c : p) if (! c.locked) shiftChord (c, -1); break;
        case TSubstitute:
        {
            std::uniform_real_distribution<float> uni (0.0f, 1.0f);
            for (size_t i = 1; i < p.size(); ++i)
            {
                auto& c = p[i];
                if (c.locked || c.kind != 0 || uni (rng) > 0.5f) continue;
                const int len = c.len, bass = c.bass;
                c = psy::applyPLR (c, uni (rng) < 0.6f ? 'R' : 'L');
                c.len = len; c.bass = bass;
            }
            break;
        }
        default:   // Verdoppeln + variieren
        {
            if (p.size() > 8) break;
            auto second = p;
            for (auto& c : second) c.locked = false;
            harmony::mutate (second, key, courage, colour, rng);
            p.insert (p.end(), second.begin(), second.end());
            break;
        }
    }
}

// ---------------- Wiedergabe-Effekte ----------------
enum Voicing { VAsIs = 0, VOpen, VWide, VInvUp, VInvDown, VWander, NumVoicings };
inline const std::vector<const char*>& voicingNames()
{
    static const std::vector<const char*> n = { "Wie bisher", "Offen (Drop 2)", "Weit (Bass tief, Spitze hoch)", "Umkehrung höher", "Umkehrung tiefer", "Wandernd (jede Runde anders)" };
    return n;
}

struct Fx
{
    float tension = 0.0f;   // 0 = wie bisher, 0.5 = verträumt, 1 = dissonant
    int voicing = 0;
    float evolve = 0.0f;    // Veränderung pro Wiederholung
    float chaos = 0.0f;     // kontrollierte Zufälligkeit
    bool active() const { return tension > 0.001f || voicing != 0 || evolve > 0.001f || chaos > 0.001f; }
};

// notes = Stimmen nach der Stimmführung (absolut). rootPc = Akkord-Grundton (Tonklasse, schon transponiert),
// transpose = Verschiebung gegenüber der Tonart (für skaleneigene Zusatztöne), cycle = Wiederholung, idx = Akkord in der Folge
inline std::vector<int> apply (std::vector<int> notes, int rootPc, int transpose, const Key& key, const Fx& fx, int cycle, int idx)
{
    if (notes.empty() || ! fx.active()) return notes;
    std::sort (notes.begin(), notes.end());
    const int n = (int) notes.size();
    auto rotateUp   = [&] { notes.front() += 12; std::sort (notes.begin(), notes.end()); };
    auto rotateDown = [&] { notes.back() -= 12;  std::sort (notes.begin(), notes.end()); };
    // 1) Voicing
    switch (fx.voicing)
    {
        case VOpen:    if (n >= 3) { notes[(size_t) n - 2] -= 12; std::sort (notes.begin(), notes.end()); } break;
        case VWide:    if (n >= 3) { notes.front() -= 12; notes.back() += 12; } break;
        case VInvUp:   rotateUp(); break;
        case VInvDown: rotateDown(); break;
        case VWander:  { const int r = posMod (cycle + idx, std::max (1, n)); for (int k = 0; k < r; ++k) rotateUp(); if (r > 0 && notes.front() > 72) for (auto& x : notes) x -= 12; break; }
        default: break;
    }
    // 2) Evolution: ab der 2. Runde kleine, wiederholbare Veränderungen
    const uint32_t h = hash ((uint32_t) cycle * 2654435761u + (uint32_t) idx * 97u + 11u);
    if (cycle > 0 && unit (h) < fx.evolve * 0.7f)
    {
        switch ((h >> 8) % 4u)
        {
            case 0: rotateUp(); break;
            case 1: rotateDown(); break;
            case 2: notes.push_back (notes.back() + 12 - posMod (notes.back() - notes.front(), 12)); break;   // Grundton oben verdoppeln
            default: if (notes.size() >= 4) notes.erase (notes.begin() + 1); break;                          // ausdünnen
        }
    }
    // Grundton im Voicing finden (für Zusatztöne)
    int rootNote = notes.front();
    for (int x : notes) if (posMod (x - rootPc, 12) == 0) { rootNote = x; break; }
    auto scaleAbove = [&] (int from, int steps)
    {
        // Ton 'steps' Skalenstufen über 'from' (in der Tonart, dann wieder transponiert)
        const int d = key.nearestDegree (from - transpose);
        return key.degreeToNote (d + steps) + transpose;
    };
    // 3) Spannung: 0..0.5 verträumt (9, 7, sus4/11), 0.5..1 dissonant (b9, #11, Cluster)
    if (fx.tension > 0.001f)
    {
        const float dream = std::min (1.0f, fx.tension * 2.0f);
        const float dis = std::max (0.0f, fx.tension * 2.0f - 1.0f);
        if (dream > 0.2f) notes.push_back (scaleAbove (rootNote, 8));    // None
        if (dream > 0.55f) notes.push_back (scaleAbove (rootNote, 6));   // Septime
        if (dream > 0.85f) notes.push_back (scaleAbove (rootNote, 10));  // Undezime
        if (dis > 0.2f) notes.push_back (rootNote + 13);                 // kleine None (Reibung)
        if (dis > 0.5f) notes.push_back (rootNote + 18);                 // übermäßige Quarte
        if (dis > 0.8f) notes.push_back (notes.back() + 1);              // Cluster oben
    }
    // 4) Chaos: eine Mittelstimme weicht aus, manchmal springt die Spitze
    const uint32_t hc = hash (h ^ 0x51edu);
    if (fx.chaos > 0.001f && notes.size() >= 3)
    {
        if (unit (hc) < fx.chaos * 0.45f)
        {
            const size_t k = 1 + (size_t) ((hc >> 4) % (uint32_t) (notes.size() - 2));
            notes[k] = scaleAbove (notes[k], ((hc >> 12) & 1u) ? 1 : -1);
        }
        if (unit (hash (hc)) < fx.chaos * 0.2f) notes.back() += 12;
    }
    std::sort (notes.begin(), notes.end());
    notes.erase (std::unique (notes.begin(), notes.end()), notes.end());
    for (auto& x : notes) x = std::clamp (x, 0, 127);
    if (notes.size() > 8) notes.resize (8);
    return notes;
}

// ---------------- Melodie aus Akkorden ----------------
// Liefert die nächste Melodienote (oder -1 = Pause). Auf schweren Zeiten Akkordtöne, dazwischen Durchgangstöne in der Skala.
inline int melodyNote (const std::vector<int>& chordNotes, int prev, int transpose, const Key& key, int step, int cycle, float chaos)
{
    if (chordNotes.empty()) return -1;
    const int top = *std::max_element (chordNotes.begin(), chordNotes.end());
    const uint32_t h = hash ((uint32_t) step * 7919u + (uint32_t) cycle * 104729u + 3u);
    const bool strong = (step % 2) == 0;
    if (! strong && unit (h) < 0.25f + chaos * 0.2f) return -1;   // Atem
    // Akkordtöne über dem Akkord (eine Oktave Spielraum)
    std::vector<int> tones;
    for (int x : chordNotes)
        for (int o = 0; o <= 24; o += 12)
        {
            int t = x + o;
            while (t <= top) t += 12;
            if (t <= top + 14) tones.push_back (t);
        }
    std::sort (tones.begin(), tones.end());
    tones.erase (std::unique (tones.begin(), tones.end()), tones.end());
    if (tones.empty()) return -1;
    if (prev < 0) return tones[tones.size() / 2];
    if (strong)
    {
        // nächster Akkordton, Richtung aus der Phrase (auf und ab)
        const bool up = ((step / 8) + (int) (h >> 20) % 2) % 2 == 0;
        int best = tones.front(), bestCost = 1 << 20;
        for (int t : tones)
        {
            int cost = std::abs (t - prev) * 2;
            if (t == prev) cost += 3;
            if ((t > prev) != up) cost += 2;
            if (cost < bestCost) { bestCost = cost; best = t; }
        }
        return best;
    }
    // Durchgangston: eine Skalenstufe weiter (gelegentlich Sprung bei Chaos)
    const int d = key.nearestDegree (prev - transpose);
    const int dir = ((h >> 9) & 1u) ? 1 : -1;
    const int by = unit (hash (h)) < chaos * 0.3f ? 2 * dir : dir;
    return std::clamp (key.degreeToNote (d + by) + transpose, 0, 127);
}
}
