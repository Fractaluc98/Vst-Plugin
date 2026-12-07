#pragma once
// Lead-VARIATION: aus einer Original-Melodie kontrollierte Varianten erzeugen.
//   Stärke  – wie viele Noten sich ändern dürfen (20 / 50 / 80 %)
//   Bereich – nur ausgewählte Noten (Rest bleibt exakt)
//   Was     – Töne, Rhythmus oder beides
//   Form    – frei, aufwärts, abwärts, Bogen, Welle (die Melodie wird sanft zu dieser Kontur gezogen)
//   Komplexität – einfach (kleine Schritte, Akkordtöne), harmonisch (Akkordtöne, Terzsprünge), komplex (alle Stufen, größere Sprünge)
//   Grenzen – Tonumfang und Notenlängen wie im Original, eng oder weit
// Alle Töne sind Skalen-Stufen: Tonart und Skala bleiben immer erhalten.
#include "Pattern.h"
#include <algorithm>
#include <cmath>
#include <random>
#include <set>
#include <vector>

namespace psy::leadvary
{
enum What { Both = 0, PitchOnly, RhythmOnly };
enum Shape { Free = 0, Up, Down, Arch, Wave };
enum Complexity { Simple = 0, Harmonic, Complex };
enum Range { AsOriginal = 0, Narrow, Wide };

struct Settings
{
    float strength = 0.5f;
    int what = Both;
    int shape = Free;
    int complexity = Harmonic;
    int range = AsOriginal;
};

inline float shapeAt (int shape, float t)   // 0..1
{
    switch (shape)
    {
        case Up:   return t;
        case Down: return 1.0f - t;
        case Arch: return std::sin (t * 3.14159265f);
        case Wave: return 0.5f + 0.5f * std::sin (t * 6.2831853f * 2.0f - 1.5707963f);
        default:   return 0.5f;
    }
}

// n = Töne pro Oktave der Skala
inline Pattern vary (const Pattern& original, const std::set<int>& selection, const Settings& s, int n, std::mt19937& rng)
{
    Pattern p = original;
    const int len = p.length();
    if (len == 0 || n <= 0) return p;
    std::uniform_real_distribution<float> uni (0.0f, 1.0f);

    // Grenzen aus dem Original
    int lo = 1 << 20, hi = -(1 << 20);
    float minGate = 16.0f, maxGate = 0.0f;
    std::vector<int> notes;
    for (int i = 0; i < len; ++i)
    {
        const auto& st = p.steps[(size_t) i];
        if (! st.on) continue;
        lo = std::min (lo, st.degree); hi = std::max (hi, st.degree);
        minGate = std::min (minGate, st.gate); maxGate = std::max (maxGate, st.gate);
        if (! st.locked && (selection.empty() || selection.count (i))) notes.push_back (i);
    }
    if (notes.empty()) return p;
    if (s.range == Narrow) { const int mid = (lo + hi) / 2; lo = std::max (lo, mid - n / 2); hi = std::min (hi, lo + n); }
    if (s.range == Wide) { lo -= n / 2; hi += n / 2; }
    if (hi - lo < 2) hi = lo + 2;
    minGate = std::max (0.25f, minGate);
    maxGate = std::max (minGate, std::min (16.0f, maxGate));

    const int count = std::max (1, (int) std::lround (std::clamp (s.strength, 0.0f, 1.0f) * (float) notes.size()));
    std::vector<int> chosen = notes;
    std::shuffle (chosen.begin(), chosen.end(), rng);
    chosen.resize ((size_t) std::min ((int) chosen.size(), count));
    std::sort (chosen.begin(), chosen.end());

    auto isChordTone = [n] (int d) { const int m = ((d % n) + n) % n; return m == 0 || m == 2 || m == 4; };
    const int maxJump = s.complexity == Simple ? 1 : s.complexity == Harmonic ? 3 : 5;

    // --- Töne ---
    if (s.what != RhythmOnly)
        for (int i : chosen)
        {
            auto& st = p.steps[(size_t) i];
            if (! st.on) continue;
            const float t = (float) i / (float) std::max (1, len - 1);
            int target = st.degree;
            if (s.shape != Free)
            {
                const int contour = lo + (int) std::lround (shapeAt (s.shape, t) * (float) (hi - lo));
                target = (int) std::lround ((float) st.degree + (float) (contour - st.degree) * (0.4f + 0.6f * s.strength));
            }
            // Bewegung um das Ziel (Komplexität bestimmt Sprungweite und erlaubte Stufen)
            int best = target, bestScore = -1000;
            for (int d = target - maxJump; d <= target + maxJump; ++d)
            {
                if (d < lo || d > hi) continue;
                int score = -std::abs (d - target) * 2;
                if (d == original.steps[(size_t) i].degree) score -= 4;                   // wirklich etwas ändern
                if (s.complexity != Complex && isChordTone (d)) score += s.complexity == Harmonic ? 4 : 2;
                if (s.complexity == Harmonic && ! isChordTone (d)) score -= 3;
                score += (int) (uni (rng) * (s.complexity == Complex ? 6.0f : 3.0f));
                if (score > bestScore) { bestScore = score; best = d; }
            }
            st.degree = best;
        }

    // --- Rhythmus --- (teilen, verlängern bis zur nächsten Note, verschieben, Pause)
    if (s.what != PitchOnly)
        for (int i : chosen)
        {
            auto& st = p.steps[(size_t) i];
            if (! st.on || st.locked) continue;
            const float r = uni (rng);
            const int dist = p.distanceToNextNote (i);
            if (r < 0.35f && st.gate >= 2.0f * minGate && st.gate >= 1.5f)
            {
                // teilen (wie „Split“): zweite Hälfte als eigene Note, Tonhöhe ein Nachbarton
                const int half = std::max (1, (int) std::floor (st.gate / 2.0f + 0.25f));
                if (i + half < len && ! p.steps[(size_t) (i + half)].on)
                {
                    auto t2 = st;
                    t2.gate = std::max (minGate, st.gate - (float) half);
                    if (s.what == Both) t2.degree = std::clamp (st.degree + (uni (rng) < 0.5f ? 1 : -1), lo, hi);
                    t2.locked = false;
                    p.steps[(size_t) (i + half)] = t2;
                    st.gate = (float) half;
                }
            }
            else if (r < 0.6f && dist > 1)
            {
                // verlängern („Tie“): bis kurz vor die nächste Note, innerhalb der erlaubten Längen
                st.gate = std::clamp ((float) dist * 0.95f, minGate, std::max (maxGate, minGate));
            }
            else if (r < 0.8f)
            {
                // um einen Step verschieben, wenn frei
                const int dir = uni (rng) < 0.5f ? -1 : 1;
                const int j = i + dir;
                if (j >= 0 && j < len && ! p.steps[(size_t) j].on && ! p.steps[(size_t) j].locked)
                {
                    auto moved = st;
                    moved.gate = std::clamp (moved.gate, minGate, maxGate);
                    p.steps[(size_t) j] = moved;
                    st = {};
                }
            }
            else if (notes.size() > 4 && s.complexity != Simple)
            {
                st = {};   // Pause (Atem)
            }
        }
    // Überlappungen kürzen (außer Glides)
    for (int i = 0; i < len; ++i)
    {
        auto& st = p.steps[(size_t) i];
        if (! st.on || st.legato) continue;
        const int d = p.distanceToNextNote (i);
        if (d > 0 && st.gate > (float) d) st.gate = std::max (0.25f, (float) d);
    }
    return p;
}

// Wie stark weicht die Variante ab (Anteil geänderter Noten)?
inline float difference (const Pattern& a, const Pattern& b)
{
    int on = 0, diff = 0;
    for (int i = 0; i < std::min (a.length(), b.length()); ++i)
    {
        const auto& x = a.steps[(size_t) i];
        const auto& y = b.steps[(size_t) i];
        if (! x.on && ! y.on) continue;
        ++on;
        if (x.on != y.on || x.degree != y.degree || std::abs (x.gate - y.gate) > 0.2f) ++diff;
    }
    return on > 0 ? (float) diff / (float) on : 0.0f;
}
}
