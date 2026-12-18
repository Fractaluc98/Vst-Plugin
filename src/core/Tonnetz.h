#pragma once
// TONNETZ-WÜRFEL (18.12.2026) – Akkord-Würfel, der über das Tonnetz wandert.
//
//  Ein Schritt = eine Neo-Riemann-Bewegung (P, R oder L, siehe applyPLR in Muster.h): von den drei Tönen des
//  Dreiklangs bewegt sich genau einer, die anderen zwei bleiben liegen. Deshalb klingt jeder Wechsel verbunden.
//  Weite 1 = Nachbar-Akkord, Weite 2..4 = so viele Schritte weiter weg (weniger gemeinsame Töne, mehr Überraschung).
//  Derselbe Schritt wird nie zweimal hintereinander gegangen (das wäre der Weg zurück).
//
//  Das Ergebnis ist ein reiner Dur-/Moll-Dreiklang. Akkorde anderer Art (sus, vermindert, Quinte …) starten von
//  ihrem Grundton als Dur bzw. Moll. Reines C++, Zufall über einen Seed -> auf Windows und Mac identisch.
#include "Muster.h"
#include <array>
#include <cstdint>
#include <string>

namespace psy::tonnetz
{

// kleiner, plattformgleicher Zufall (xorshift32)
struct Rand
{
    uint32_t s;
    explicit Rand (uint32_t seed) : s (seed == 0 ? 0x9e3779b9u : seed) {}
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
};

// Startpunkt auf dem Tonnetz: Grundton + Dur/Moll des Akkords, ohne Zusätze
inline Chord triadOf (const Chord& c)
{
    Chord t;
    t.root = posMod (c.root, 12);
    t.minor = c.kind == 1 ? true : c.minor;   // vermindert startet als Moll
    return t;
}

inline std::array<int, 3> tones (const Chord& c)
{
    const int r = posMod (c.root, 12);
    return { r, posMod (r + (c.minor ? 3 : 4), 12), posMod (r + 7, 12) };
}

inline int commonTones (const Chord& a, const Chord& b)
{
    int n = 0;
    for (int x : tones (a)) for (int y : tones (b)) if (x == y) ++n;
    return n;
}

struct Result
{
    Chord chord;
    std::string path;   // z. B. "RL"
};

// steps Schritte über das Tonnetz (1..4)
inline Result walk (const Chord& from, int steps, uint32_t seed)
{
    static const char ops[] = { 'P', 'R', 'L' };
    steps = std::clamp (steps, 1, 4);
    Rand r (seed * 2654435761u + 977u);
    const Chord start = triadOf (from);
    Result res;
    res.chord = start;
    char last = 0;
    for (int i = 0; i < steps; ++i)
    {
        char op = ops[r.next() % 3u];
        if (op == last) op = ops[(size_t) ((op == 'P' ? 1 : op == 'R' ? 2 : 0))];   // nicht denselben Schritt zurück
        res.chord = applyPLR (res.chord, op);
        res.path += op;
        last = op;
    }
    if (res.chord.root == start.root && res.chord.minor == start.minor)   // nie wieder beim Start landen
    {
        const char op = last == 'P' ? 'R' : 'P';
        res.chord = applyPLR (res.chord, op);
        res.path += op;
    }
    return res;
}

// Welcher Ton wandert bei einem einzelnen Schritt? (für die Hinweiszeile) -> { von, nach } als Tonklassen, -1 wenn keiner
inline std::array<int, 2> movedTone (const Chord& a, const Chord& b)
{
    int from = -1, to = -1;
    const auto ta = tones (a), tb = tones (b);
    for (int x : ta) { bool in = false; for (int y : tb) in = in || x == y; if (! in) from = x; }
    for (int y : tb) { bool in = false; for (int x : ta) in = in || x == y; if (! in) to = y; }
    return { from, to };
}

} // namespace psy::tonnetz
