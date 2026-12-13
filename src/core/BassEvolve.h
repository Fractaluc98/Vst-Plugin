#pragma once
// Bass-Evolve (13.12.2026): eine flache Bassline Schritt für Schritt aufbauen.
//  - fein einstellbar: wie viele Noten sich bewegen, wie weit (Halbton … Oktave), welche (mittlere, Offbeats, Taktende …),
//    Richtung
//  - jede Stufe baut auf der vorherigen auf (wie die „Turing Machine“ aus VCV Rack), bleibt aber in der Nähe der Basis
//  - Vorgeschmack: nur 1–2 kleine Änderungen am Pattern-Ende – kündigt die nächste Stufe an
//  - gesperrte Noten, von Hand bearbeitete Noten und die erste Note jedes Beats (Grundton nach der Kick) bleiben stehen
// Nur neue Funktionen; bestehende Generatoren, Presets und evolveCycle() bleiben unverändert.
#include "Pattern.h"
#include <algorithm>
#include <cstdint>
#include <random>
#include <vector>

namespace psy
{

struct BassEvolveSettings
{
    enum Move  { Semitone = 0, ScaleStep, Third, Fifth, Octave };
    enum Where { Anywhere = 0, Middle, Offbeats, BarEnd, PatternEnd };
    enum Dir   { Both = 0, Up, Down };
    int notes = 1;        // Noten pro Stufe (1..16)
    int move = ScaleStep; // wie weit
    int where = Middle;   // welche Noten
    int dir = Both;
    int grow = 1;         // zusätzliche Noten pro weiterer Stufe (0..8)
    int hold = 2;         // Wiederholungen pro Stufe (1, 2, 4)
    bool teaser = true;   // letzte Wiederholung einer Stufe kündigt die nächste an
};

namespace bassevolve
{
    inline int beatSteps() { return 4; }   // 16tel-Raster: 4 Steps pro Beat

    // erste gespielte Note im Beat (Grundton nach der Kick) – bleibt stehen
    inline bool firstInBeat (const Pattern& p, int i)
    {
        const int b0 = (i / beatSteps()) * beatSteps();
        for (int k = b0; k < i; ++k) if (p.steps[(size_t) k].on) return false;
        return true;
    }
    inline bool lastInBeat (const Pattern& p, int i)
    {
        const int b1 = std::min (p.length(), (i / beatSteps() + 1) * beatSteps());
        for (int k = i + 1; k < b1; ++k) if (p.steps[(size_t) k].on) return false;
        return true;
    }

    inline bool movable (const Pattern& base, const Pattern& p, int i)
    {
        const auto& s = p.steps[(size_t) i];
        return s.on && ! s.locked && ! s.manual && base.steps[(size_t) i].on && ! firstInBeat (base, i);
    }

    inline std::vector<int> candidates (const Pattern& base, const Pattern& p, int where)
    {
        std::vector<int> all, pick;
        const int len = p.length();
        for (int i = 0; i < len; ++i) if (movable (base, p, i)) all.push_back (i);
        for (int i : all)
        {
            bool ok = true;
            switch (where)
            {
                case BassEvolveSettings::Middle:     ok = ! lastInBeat (base, i); break;
                case BassEvolveSettings::Offbeats:   ok = (i % beatSteps()) == 2; break;
                case BassEvolveSettings::BarEnd:     ok = (i % 16) >= 12; break;
                case BassEvolveSettings::PatternEnd: ok = i >= len - beatSteps(); break;
                default: break;
            }
            if (ok) pick.push_back (i);
        }
        if (pick.empty() && where == BassEvolveSettings::Middle) return all;   // z. B. nur 2 Noten pro Beat
        return pick;
    }

    // Größe einer Bewegung in Skalenstufen (Halbton = 0, geht über chroma)
    inline int moveDegrees (int move, int scaleSize)
    {
        const int n = std::max (1, scaleSize);
        switch (move)
        {
            case BassEvolveSettings::ScaleStep: return 1;
            case BassEvolveSettings::Third:     return std::max (1, (2 * n + 3) / 7);
            case BassEvolveSettings::Fifth:     return std::max (1, (4 * n + 3) / 7);
            case BassEvolveSettings::Octave:    return n;
            default: return 0;
        }
    }

}

// Eine Evolve-Stufe auf „p“ anwenden. „base“ = die Ausgangs-Bassline (Bewegungen bleiben in ihrer Nähe).
// count = wie viele Noten sich bewegen. Gleicher Seed = gleiches Ergebnis.
inline Pattern bassEvolveOnce (const Pattern& p, const Pattern& base, const BassEvolveSettings& s, int count, int scaleSize, uint32_t seed)
{
    using namespace bassevolve;
    Pattern out = p;
    if (p.length() != base.length() || count <= 0) return out;
    std::mt19937 rng (seed);
    auto cand = candidates (base, p, s.where);
    std::shuffle (cand.begin(), cand.end(), rng);
    if ((int) cand.size() > count) cand.resize ((size_t) count);
    std::uniform_real_distribution<float> uni (0.0f, 1.0f);
    const int deg = moveDegrees (s.move, scaleSize);
    for (int i : cand)
    {
        auto& st = out.steps[(size_t) i];
        const auto& b = base.steps[(size_t) i];
        const bool changed = st.degree != b.degree || st.chroma != b.chroma;
        if (changed && uni (rng) < 0.3f) { st.degree = b.degree; st.chroma = b.chroma; continue; }   // zurück zur Basis (Wiedererkennung)
        int sign = s.dir == BassEvolveSettings::Up ? 1 : s.dir == BassEvolveSettings::Down ? -1 : (uni (rng) < 0.5f ? 1 : -1);
        if (s.move == BassEvolveSettings::Semitone)
        {
            int c = st.chroma + sign;
            if (std::abs (c - b.chroma) > 2) c = b.chroma + sign;   // höchstens 2 Halbtöne weg von der Basis
            st.chroma = c;
        }
        else
        {
            int d = st.degree + sign * deg;
            if (std::abs (d - b.degree) > 2 * deg) d = b.degree + sign * deg;   // höchstens 2 Bewegungen weg von der Basis
            st.degree = d;
            st.chroma = b.chroma;
        }
    }
    return out;
}

// Stufe k der Kette (0 = Basis). Jede Stufe baut auf der vorherigen auf.
inline Pattern bassEvolveStage (const Pattern& base, int stage, const BassEvolveSettings& s, int scaleSize, uint32_t seed)
{
    Pattern p = base;
    for (int k = 1; k <= stage; ++k)
        p = bassEvolveOnce (p, base, s, std::clamp (s.notes, 1, 16) + (k - 1) * std::clamp (s.grow, 0, 8), scaleSize, seed + (uint32_t) k * 7919u);
    return p;
}

// Vorgeschmack: von der nächsten Stufe nur 1–2 Änderungen im letzten Beat übernehmen.
inline Pattern bassEvolveTeaser (const Pattern& current, const Pattern& next)
{
    Pattern out = current;
    const int len = std::min (current.length(), next.length());
    int taken = 0;
    for (int i = len - 1; i >= std::max (0, len - 2 * bassevolve::beatSteps()) && taken < 2; --i)
    {
        const auto& a = current.steps[(size_t) i];
        const auto& b = next.steps[(size_t) i];
        if (a.on && b.on && ! a.locked && (a.degree != b.degree || a.chroma != b.chroma))
        {
            out.steps[(size_t) i].degree = b.degree; out.steps[(size_t) i].chroma = b.chroma; ++taken;
        }
    }
    return out;
}

// Durchlauf „cycle“ des Clips (0 = Basis): Stufe = cycle / hold; die letzte Wiederholung einer Stufe
// bekommt (wenn eingeschaltet) den Vorgeschmack auf die nächste.
inline Pattern bassEvolveCycle (const Pattern& base, int cycle, const BassEvolveSettings& s, int scaleSize, uint32_t seed)
{
    if (cycle <= 0 || base.length() == 0) return base;
    const int hold = std::max (1, s.hold);
    const int stage = cycle / hold;
    auto p = bassEvolveStage (base, stage, s, scaleSize, seed);
    if (s.teaser && hold > 1 && cycle % hold == hold - 1)
        p = bassEvolveTeaser (p, bassEvolveStage (base, stage + 1, s, scaleSize, seed));
    return p;
}

} // namespace psy
