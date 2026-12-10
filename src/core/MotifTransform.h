#pragma once
// MOTIV-UMFORMUNGEN (Melody Engine 2.0, Entwicklungsplan Phase C2) – ohne JUCE, noch ohne Wirkung auf bestehende Ausgaben.
// Arbeitet auf einer einstimmigen Notenfolge (phrase::Note, Ticks). Alle Umformungen sind diatonisch (in der Tonart),
// chromatische Abweichungen eines Tons bleiben als Versatz erhalten. Deterministisch, ganzzahlig.
//   sequence   – um n Skalenstufen verschieben (Sequenz)
//   invert     – Umkehrung um den ersten Ton (Stufen spiegeln)
//   retrograde – Krebs (Tonhöhen rückwärts, Rhythmus rückwärts)
//   stretch    – Augmentation/Diminution (Zeit × num/den)
//   fragment   – die ersten n Töne
//   answer     – Antwort: Rhythmus behalten, zweite Hälfte in Gegenbewegung, Schluss auf dem nächstgelegenen stabilen Ton
#include "Phrase.h"
#include "Theory.h"
#include <algorithm>
#include <cstdint>
#include <vector>

namespace psy::motif
{
using Notes = std::vector<phrase::Note>;

namespace detail
{
    // Ton -> (Stufe, chromatischer Versatz zur Stufe)
    inline void split (const Key& k, int pitch, int& degree, int& offset) { degree = k.nearestDegree (pitch); offset = pitch - k.degreeToNote (degree); }
    inline uint8_t clampPitch (int p) { return (uint8_t) std::clamp (p, 0, 127); }
}

inline Notes sequence (Notes n, const Key& k, int steps)
{
    for (auto& x : n) { int d, o; detail::split (k, x.pitch, d, o); x.pitch = detail::clampPitch (k.degreeToNote (d + steps) + o); x.degree = phrase::kNoDegree; }
    return n;
}

inline Notes invert (Notes n, const Key& k)
{
    if (n.empty()) return n;
    int d0, o0; detail::split (k, n.front().pitch, d0, o0);
    for (auto& x : n) { int d, o; detail::split (k, x.pitch, d, o); x.pitch = detail::clampPitch (k.degreeToNote (2 * d0 - d) - o); x.degree = phrase::kNoDegree; }
    return n;
}

inline Notes retrograde (Notes n)
{
    if (n.size() < 2) return n;
    const int64_t s0 = n.front().start, end = n.back().start;
    std::vector<int64_t> starts; for (auto& x : n) starts.push_back (x.start);
    Notes out (n.rbegin(), n.rend());
    // Rhythmus rückwärts: neuer Einsatz = s0 + (end - alter Einsatz)
    for (size_t i = 0; i < out.size(); ++i) out[i].start = s0 + (end - starts[n.size() - 1 - i]);
    for (size_t i = 0; i + 1 < out.size(); ++i) out[i].length = (int32_t) std::max<int64_t> (1, std::min<int64_t> (out[i].length, out[i + 1].start - out[i].start));
    return out;
}

inline Notes stretch (Notes n, int num, int den)
{
    if (n.empty() || num <= 0 || den <= 0) return n;
    const int64_t s0 = n.front().start;
    for (auto& x : n)
    {
        x.start = s0 + (x.start - s0) * num / den;
        x.length = (int32_t) std::max<int64_t> (1, (int64_t) x.length * num / den);
    }
    return n;
}

inline Notes fragment (Notes n, size_t count) { if (n.size() > count) n.resize (count); return n; }

// Antwort auf eine Frage: gleicher Rhythmus; erste Hälfte wie die Frage, zweite Hälfte in Gegenbewegung (Stufen gespiegelt
// um den Mittelton); letzter Ton = nächstgelegener stabiler Ton (stableMask: 12-Bit-Tonklassen, z. B. Akkordtöne der Tonika).
inline Notes answer (Notes q, const Key& k, int stableMask)
{
    if (q.size() < 2) return q;
    const size_t half = q.size() / 2;
    int dm, om; detail::split (k, q[half].pitch, dm, om);
    for (size_t i = half + 1; i < q.size(); ++i)
    {
        int d, o; detail::split (k, q[i].pitch, d, o);
        q[i].pitch = detail::clampPitch (k.degreeToNote (2 * dm - d));
        q[i].degree = phrase::kNoDegree;
    }
    auto& last = q.back();
    if (stableMask != 0)
    {
        int best = last.pitch, bestDist = 1000;
        for (int p = std::max (0, (int) last.pitch - 12); p <= std::min (127, (int) last.pitch + 12); ++p)
            if (((stableMask >> posMod (p, 12)) & 1) != 0 && std::abs (p - (int) last.pitch) < bestDist) { bestDist = std::abs (p - (int) last.pitch); best = p; }
        last.pitch = (uint8_t) best;
    }
    last.length = std::max (last.length, (int32_t) (phrase::kPPQ / 2));   // Schluss darf ausklingen
    return q;
}

// Alles in eine Zeitposition verschieben (z. B. Antwort hinter die Frage setzen)
inline Notes shiftTo (Notes n, int64_t start)
{
    if (n.empty()) return n;
    const int64_t d = start - n.front().start;
    for (auto& x : n) x.start += d;
    return n;
}
}
