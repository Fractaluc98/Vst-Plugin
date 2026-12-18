#pragma once
// KREIS (18.12.2026) – Geometrie nur noch für den Rhythmus, direkt im LEAD-Generator.
//
//  Der Takt ist ein Kreis mit 16 Punkten (Sechzehntel). Eine Form mit N Ecken liegt gleichmäßig darauf
//  (gleichmäßigste Verteilung von N Schlägen auf 16 Plätze, „euklidischer Rhythmus“). Drehen = Rhythmus verschieben.
//  Zweite Form (optional): ihre Ecken kommen dazu – zwei Formen übereinander = Polyrhythmus.
//  Die Ecken sind die Anschläge. Töne, Staccato, Velocity und Kick-Regel kommen unverändert aus dem LEAD
//  (psy::lead::pitchesFor / writeBlocks) – der Kreis bestimmt nur, WANN eine Note beginnt.
//
//  Ball-Fill: ein Knopf. Die letzten Steps des Patterns werden zum fallenden Ball (Aufpralle immer schneller,
//  bis zum Zweiunddreißigstel-Roll); die Tonhöhe fällt dabei auf den Grundton (bei „Grundton“ bleibt sie dort).
//
//  Die Mathematik (Ecken, Ball-Zeiten) kommt aus Orbit.h und bleibt dort unverändert.
#include "LeadBlocks.h"
#include "Orbit.h"
#include <algorithm>
#include <cstdint>
#include <random>
#include <vector>

namespace psy::circle
{

struct Settings
{
    int corners = 5;     // Form 1: 1..16 Ecken
    int rotate = 0;      // Drehung Form 1 in Sechzehnteln (0..15)
    int corners2 = 0;    // Form 2: 0 = aus, sonst 1..16 Ecken
    int rotate2 = 0;     // Drehung Form 2
};

// Anschläge im Takt (Positionen 0..15, aufsteigend): Ecken von Form 1 und Form 2 zusammen
inline std::vector<int> onsets (const Settings& s)
{
    auto a = orbit::cornerPositions (std::clamp (s.corners, 1, orbit::kRing), s.rotate);
    if (s.corners2 > 0)
    {
        const auto b = orbit::cornerPositions (s.corners2, s.rotate2);
        a.insert (a.end(), b.begin(), b.end());
        std::sort (a.begin(), a.end());
        a.erase (std::unique (a.begin(), a.end()), a.end());
    }
    return a;
}

// Welche Form sitzt auf einem Platz? 0 = keine, 1 = Form 1, 2 = Form 2, 3 = beide (für die Anzeige)
inline int kindAt (const Settings& s, int pos)
{
    int k = 0;
    for (int p : orbit::cornerPositions (std::clamp (s.corners, 1, orbit::kRing), s.rotate)) if (p == pos) k |= 1;
    if (s.corners2 > 0)
        for (int p : orbit::cornerPositions (s.corners2, s.rotate2)) if (p == pos) k |= 2;
    return k;
}

// Kreis -> Lead-Pattern. Jeder Takt bekommt denselben Rhythmus; Töne wie im LEAD (Auswahl „Töne“), pro Takt gleich.
inline Pattern build (const Settings& c, const LeadSettings& s, int n, uint32_t pitchSeed)
{
    Pattern p;
    p.steps.assign ((size_t) std::max (1, s.length), Step {});
    const auto on = onsets (c);
    if (on.empty()) return p;
    lead::Blocks blocks;
    for (size_t i = 0; i < on.size(); ++i)
        blocks.push_back ((i + 1 < on.size() ? on[i + 1] : orbit::kRing) - on[i]);
    std::mt19937 pr (pitchSeed), vr (pitchSeed ^ 0x51ed27u);
    const auto deg = lead::pitchesFor (blocks, s, std::max (1, n), pr, on.front());
    for (int bar = 0; bar * orbit::kRing < p.length(); ++bar)
        lead::writeBlocks (p, bar * orbit::kRing + on.front(), blocks, deg, s, vr);
    return p;
}

// Ball-Fill über die letzten `span` Steps (8 = halber Takt, 16 = ganzer Takt).
// tones: 0 = Grundton (bleibt flach), 1 = Grundton + Quinte, 2 = Skala. home = Stufe des Grundtons (tiefste Oktave · n).
// Gesperrte Noten im Bereich bleiben stehen; es entsteht dort dann kein Ball-Schlag.
inline int ballFill (Pattern& p, int span, int tones, int n, int home)
{
    const int len = p.length();
    span = std::clamp (span, 2, len);
    const int start = len - span;
    n = std::max (1, n);

    // Bereich freiräumen (gesperrte Noten bleiben), Note davor nicht in den Fill hineinlaufen lassen
    for (int i = start; i < len; ++i)
        if (! p.steps[(size_t) i].locked) p.steps[(size_t) i] = Step {};
    for (int j = start - 1; j >= 0; --j)
    {
        auto& st = p.steps[(size_t) j];
        if (! st.on) continue;
        if (! st.locked && (float) j + st.gate > (float) start) { st.gate = (float) (start - j); st.legato = false; }
        break;
    }

    // Aufpralle pro Sechzehntel: einer = Note, zwei = Zweiunddreißigstel-Roll
    const auto t32 = orbit::ballTimes32 (span * 2, 0.6f);
    std::vector<int> stepsHit, cnt;
    for (int t : t32)
    {
        const int stp = start + t / 2;
        if (stp >= len) break;
        if (! stepsHit.empty() && stepsHit.back() == stp) ++cnt.back();
        else { stepsHit.push_back (stp); cnt.push_back (1); }
    }
    const auto pal = orbit::palette (tones, n);
    const int rootIdx = orbit::indexIn (pal, 0);
    const int k = (int) stepsHit.size();
    int idx = tones <= 0 ? rootIdx : std::min ((int) pal.size() - 1, rootIdx + std::min (std::max (0, k - 1), 7));
    int written = 0;
    for (int i = 0; i < k; ++i)
    {
        auto& st = p.steps[(size_t) stepsHit[(size_t) i]];
        const int degree = home + pal[(size_t) std::clamp (idx, 0, (int) pal.size() - 1)];
        if (idx > rootIdx) --idx;
        if (st.locked) continue;
        st = Step {};
        st.on = true;
        st.degree = degree;
        st.velocity = 0.8f;
        const bool roll = cnt[(size_t) i] >= 2;
        st.ratchet = roll ? 2 : 1;
        const int next = i + 1 < k ? stepsHit[(size_t) i + 1] : len;
        st.gate = roll ? 1.0f : orbit::kickCap (stepsHit[(size_t) i], (float) std::max (1, next - stepsHit[(size_t) i]) * 0.9f);
        ++written;
    }
    return written;
}

} // namespace psy::circle
