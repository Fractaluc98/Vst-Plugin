#pragma once
// VERWANDLUNGEN: eine vorhandene Melodie (Pattern) musikalisch umformen.
// Arbeitet auf dem ganzen Pattern oder nur auf einem Bereich [lo, hi]. Ergebnis bleibt in der Skala.
//  Spiegel (Krebs)       – rückwärts gespielt, Rhythmus gespiegelt
//  Umkehrung             – jeder Intervallschritt in die Gegenrichtung (negative DNA), Achse = erster Ton
//  Transponieren ±       – um Skalen-Stufen verschieben
//  Quart-Verwandlung     – chromatisch x5: aus Halbtonschritten werden Quarten (Stern-Strahl), dann in die Skala
//  Quint-Verwandlung     – chromatisch x7: aus Halbtonschritten werden Quinten
//  Dehnen / Stauchen     – alle Intervalle zum ersten Ton verdoppeln bzw. halbieren
//  Verschieben ◀ / ▶     – rhythmisch um einen Step versetzen (Melodie rotiert)
//  Fragmentieren         – ein kurzes Motiv herausnehmen und wiederholen
//  Wiederholen+Variieren – erste Hälfte bleibt, zweite Hälfte = leicht veränderte Wiederholung
//  Skalen-Neukombination – Rhythmus bleibt, die Töne werden neu verteilt
#include "Pattern.h"
#include <algorithm>
#include <random>
#include <string>
#include <vector>

namespace psy::transform
{
enum Type { Mirror = 0, Invert, TransUp, TransDown, Fourths, Fifths, Expand, Contract, ShiftLeft, ShiftRight,
            Fragment, RepeatVary, Recombine, NumTypes };

inline const std::vector<const char*>& names()
{
    static const std::vector<const char*> n = {
        "Spiegel (Töne rückwärts)", "Umkehrung (negative DNA)", "Transponieren +1 Stufe", "Transponieren −1 Stufe",
        "Quart-Verwandlung (x5)", "Quint-Verwandlung (x7)", "Intervalle dehnen", "Intervalle stauchen",
        "Rhythmisch verschieben ◀", "Rhythmisch verschieben ▶", "Fragmentieren (Motiv wiederholen)",
        "Wiederholen + variieren", "Skalen-Neukombination" };
    return n;
}

namespace detail
{
    inline std::vector<int> notesIn (const Pattern& p, int lo, int hi)
    {
        std::vector<int> v;
        for (int i = lo; i <= hi; ++i) if (p.steps[(size_t) i].on) v.push_back (i);
        return v;
    }
}

// lo/hi = Bereich (inklusive). Liefert false, wenn nichts zu tun war.
inline bool apply (Pattern& p, int type, int lo, int hi, const Key& key, uint32_t seed)
{
    const int len = p.length();
    if (len == 0) return false;
    lo = std::clamp (lo, 0, len - 1);
    hi = std::clamp (hi, lo, len - 1);
    const auto idx = detail::notesIn (p, lo, hi);
    if (idx.empty() && type != ShiftLeft && type != ShiftRight) return false;
    std::mt19937 rng (seed);
    const int n = std::max (1, key.size());
    const int axis = idx.empty() ? 0 : p.steps[(size_t) idx.front()].degree;

    auto viaChromatic = [&] (int mult)
    {
        // Ton -> Halbtöne über dem ersten Ton -> x mult (mod 12, nahe gelegt) -> zurück in die Skala
        const int base = key.degreeToNote (axis);
        for (int i : idx)
        {
            auto& st = p.steps[(size_t) i];
            const int semi = key.degreeToNote (st.degree) - base;
            int t = posMod (semi * mult, 12);
            if (t > 6) t -= 12;                      // nächstgelegene Lage um den Achsenton
            t += 12 * floorDiv (semi, 12);           // Oktavlage beibehalten
            st.degree = key.nearestDegree (base + t);
        }
    };

    switch (type)
    {
        case Mirror:
        {
            // Krebs der Töne: Tonfolge rückwärts, der Rhythmus (Groove) bleibt auf dem Beat
            std::vector<int> degs;
            for (int i : idx) degs.push_back (p.steps[(size_t) i].degree);
            std::reverse (degs.begin(), degs.end());
            for (size_t k = 0; k < idx.size(); ++k) p.steps[(size_t) idx[k]].degree = degs[k];
            break;
        }
        case Invert:
            for (int i : idx) p.steps[(size_t) i].degree = axis - (p.steps[(size_t) i].degree - axis);
            break;
        case TransUp:   for (int i : idx) p.steps[(size_t) i].degree += 1; break;
        case TransDown: for (int i : idx) p.steps[(size_t) i].degree -= 1; break;
        case Fourths:   viaChromatic (5); break;
        case Fifths:    viaChromatic (7); break;
        case Expand:
            for (int i : idx) p.steps[(size_t) i].degree = axis + std::clamp ((p.steps[(size_t) i].degree - axis) * 2, -2 * n, 2 * n);
            break;
        case Contract:
            for (int i : idx)
            {
                const int d = p.steps[(size_t) i].degree - axis;
                p.steps[(size_t) i].degree = axis + (d >= 0 ? (d + 1) / 2 : -((-d + 1) / 2));
            }
            break;
        case ShiftLeft:
        case ShiftRight:
        {
            std::vector<Step> seg (p.steps.begin() + lo, p.steps.begin() + hi + 1);
            if (type == ShiftLeft) std::rotate (seg.begin(), seg.begin() + 1, seg.end());
            else std::rotate (seg.rbegin(), seg.rbegin() + 1, seg.rend());
            for (size_t k = 0; k < seg.size(); ++k) p.steps[(size_t) lo + k] = seg[k];
            break;
        }
        case Fragment:
        {
            // Motiv = die ersten 2 Notenstarts bis vor die 3. (mind. 2 Steps), dann über den Bereich wiederholen
            const int span = hi - lo + 1;
            int motif = span / 4;
            if (idx.size() >= 3) motif = idx[2] - lo;
            motif = std::clamp (motif, 2, std::max (2, span / 2));
            for (int i = lo + motif; i <= hi; ++i)
                p.steps[(size_t) i] = p.steps[(size_t) (lo + (i - lo) % motif)];
            break;
        }
        case RepeatVary:
        {
            const int half = (hi - lo + 1) / 2;
            if (half < 1) return false;
            std::uniform_int_distribution<int> pick (0, half - 1);
            for (int i = 0; i < half; ++i) p.steps[(size_t) (lo + half + i)] = p.steps[(size_t) (lo + i)];
            // 1-2 kleine Änderungen: ein Ton einen Schritt daneben, am Ende evtl. eine Antwort nach unten
            int changes = 1 + (int) (rng() % 2);
            for (int c = 0, guard = 0; c < changes && guard < 32; ++guard)
            {
                auto& st = p.steps[(size_t) (lo + half + pick (rng))];
                if (! st.on) continue;
                st.degree += (rng() % 2) ? 1 : -1;
                ++c;
            }
            break;
        }
        case Recombine:
        {
            std::vector<int> degs;
            for (int i : idx) degs.push_back (p.steps[(size_t) i].degree);
            const auto first = degs.front();
            std::shuffle (degs.begin(), degs.end(), rng);
            // der erste Ton bleibt als Anker, wenn möglich
            auto it = std::find (degs.begin(), degs.end(), first);
            if (it != degs.end()) std::iter_swap (degs.begin(), it);
            for (size_t k = 0; k < idx.size(); ++k) p.steps[(size_t) idx[k]].degree = degs[k];
            break;
        }
        default: return false;
    }
    // Glide nur, wo die Tonhöhe sich ändert
    for (int i = 0; i < len; ++i)
    {
        auto& st = p.steps[(size_t) i];
        if (st.on && st.legato)
        {
            const int nx = (i + p.distanceToNextNote (i)) % len;
            if (p.steps[(size_t) nx].degree == st.degree) st.legato = false;
        }
    }
    return true;
}
} // namespace psy::transform

namespace psy::intervals
{
// INTERVALL-ENGINE: Die Melodie benutzt nur die gewünschten Intervalle (gewichtet).
// Die Kontur (hoch/runter) bleibt erhalten, der Tonraum bleibt in [lo, hi] (Skalen-Stufen).
// w = { Wiederholung, Sekunde, Terz, Quarte, Quinte, Oktave }
inline void apply (Pattern& p, const float (&w)[6], int lo, int hi, int scaleSize, uint32_t seed)
{
    const int n = std::max (1, scaleSize);
    const int size[6] = { 0, 1, 2, 3, 4, n };
    float total = 0.0f;
    for (float x : w) total += std::max (0.0f, x);
    if (total <= 0.0001f) return;
    std::mt19937 rng (seed ^ 0x9e3779b9u);
    std::uniform_real_distribution<float> uni (0.0f, 1.0f);
    int prevOrig = 0, prevNew = 0;
    bool first = true;
    for (auto& st : p.steps)
    {
        if (! st.on) continue;
        if (first) { first = false; prevOrig = st.degree; prevNew = std::clamp (st.degree, lo, hi); st.degree = prevNew; continue; }
        const int d = st.degree - prevOrig;
        prevOrig = st.degree;
        int dir = d > 0 ? 1 : d < 0 ? -1 : (uni (rng) < 0.5f ? 1 : -1);
        // Gewicht x Nähe zur ursprünglichen Schrittgröße -> Charakter bleibt, Intervalle werden "gefiltert"
        float cand[6];
        float sum = 0.0f;
        for (int k = 0; k < 6; ++k)
        {
            const float closeness = 1.0f / (1.0f + 0.6f * (float) std::abs (size[k] - std::abs (d)));
            cand[k] = std::max (0.0f, w[k]) * (0.35f + closeness);
            sum += cand[k];
        }
        float r = uni (rng) * sum;
        int pick = 0;
        for (int k = 0; k < 6; ++k) { r -= cand[k]; if (r <= 0.0f) { pick = k; break; } }
        int nd = prevNew + dir * size[pick];
        if (nd > hi || nd < lo) nd = prevNew - dir * size[pick];
        nd = std::clamp (nd, lo, hi);
        st.degree = nd;
        prevNew = nd;
    }
}
} // namespace psy::intervals
