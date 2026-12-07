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
#include <cmath>
#include <random>
#include <string>
#include <vector>

namespace psy::transform
{
enum Type { Mirror = 0, Invert, TransUp, TransDown, Fourths, Fifths, Expand, Contract, ShiftLeft, ShiftRight,
            Fragment, RepeatVary, Recombine,
            // Rhythmus-Werkzeuge (Phase 8) – immer hinten anhängen
            Retrograde, Euclid, Fibonacci, Poly3, Poly5, Ghost, Syncopate, Accents, Ratchets, VelVary, PitchVary, Mutate,
            NumTypes };

inline const std::vector<const char*>& names()
{
    static const std::vector<const char*> n = {
        "Spiegel (Töne rückwärts)", "Umkehrung (negative DNA)", "Transponieren +1 Stufe", "Transponieren −1 Stufe",
        "Quart-Verwandlung (x5)", "Quint-Verwandlung (x7)", "Intervalle dehnen", "Intervalle stauchen",
        "Rhythmisch verschieben ◀", "Rhythmisch verschieben ▶", "Fragmentieren (Motiv wiederholen)",
        "Wiederholen + variieren", "Skalen-Neukombination",
        "Krebs komplett (Töne + Rhythmus rückwärts)", "Euklid-Rhythmus (Noten gleichmäßig verteilt)", "Fibonacci-Rhythmus (goldene Verteilung)",
        "Polymeter 3 gegen 4", "Polymeter 5 gegen 4", "Ghost Notes (leise Zwischennoten)", "Synkopieren (Beats vorziehen)",
        "Akzente (Beats betonen)", "Ratchets (Rolls auf kurzen Noten)", "Velocity-Variation", "Tonhöhen-Variation (±1 Stufe)",
        "Mutation (kontrollierter Zufall)" };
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
        case Retrograde:
        {
            // Töne UND Rhythmus rückwärts: eine Note, die bei i beginnt und g Steps lang ist, endet jetzt dort, wo sie begann
            std::vector<std::pair<int, Step>> notes;
            for (int i : idx) notes.push_back ({ i, p.steps[(size_t) i] });
            for (int i = lo; i <= hi; ++i) p.steps[(size_t) i].on = false;
            for (auto& [i, st] : notes)
            {
                const int len = std::max (1, (int) std::ceil (st.gate - 1e-4f));
                const int j = std::clamp (lo + hi - (i + len - 1), lo, hi);
                auto nst = st;
                nst.legato = false;
                p.steps[(size_t) j] = nst;
            }
            break;
        }
        case Euclid:
        case Fibonacci:
        {
            // Töne bleiben in ihrer Reihenfolge, nur die Einsätze werden neu verteilt
            std::vector<Step> notes;
            for (int i : idx) notes.push_back (p.steps[(size_t) i]);
            const int span = hi - lo + 1, k = std::min ((int) notes.size(), span);
            std::vector<bool> hit ((size_t) span, false);
            if (type == Euclid)
                for (int i = 0; i < span; ++i) hit[(size_t) i] = ((i * k) % span) < k;              // Bresenham = Euklid
            else
            {
                const double phi = 1.6180339887;
                int placed = 0;
                for (int i = 0; i < span && placed < k; ++i)
                    if ((int) std::floor ((i + 2) / phi) - (int) std::floor ((i + 1) / phi) == 1 || span - i <= k - placed) { hit[(size_t) i] = true; ++placed; }
            }
            for (int i = lo; i <= hi; ++i) p.steps[(size_t) i].on = false;
            int ni = 0;
            for (int i = 0; i < span && ni < (int) notes.size(); ++i)
                if (hit[(size_t) i]) { auto st = notes[(size_t) ni++]; st.gate = 1.0f; st.legato = false; p.steps[(size_t) (lo + i)] = st; }
            break;
        }
        case Poly3:
        case Poly5:
        {
            const int m = type == Poly3 ? 3 : 5;
            if (hi - lo + 1 <= m) return false;
            for (int i = lo + m; i <= hi; ++i) p.steps[(size_t) i] = p.steps[(size_t) (lo + (i - lo) % m)];
            break;
        }
        case Ghost:
        {
            int last = idx.front();
            for (int i = lo; i <= hi; ++i)
            {
                auto& st = p.steps[(size_t) i];
                if (st.on) { last = i; continue; }
                const bool covered = i > 0 && p.steps[(size_t) last].on && last + p.steps[(size_t) last].gate > i - 0.01;
                if (! covered && i % 2 == 1 && (rng() % 100) < 45)
                {
                    st = p.steps[(size_t) last];
                    st.velocity = 0.32f; st.gate = 0.4f; st.legato = false; st.ratchet = 1; st.locked = false;
                }
            }
            break;
        }
        case Syncopate:
            for (int i = std::max (lo, 1); i <= hi; ++i)
                if (i % 4 == 0 && p.steps[(size_t) i].on && ! p.steps[(size_t) i - 1].on && i - 1 >= lo)
                {
                    p.steps[(size_t) i - 1] = p.steps[(size_t) i];
                    p.steps[(size_t) i - 1].gate += 1.0f;
                    p.steps[(size_t) i].on = false;
                }
            break;
        case Accents:
            for (int i : idx) p.steps[(size_t) i].velocity = (i % 4 == 0) ? 1.0f : (i % 2 == 0 ? 0.78f : 0.62f);
            break;
        case Ratchets:
            for (int i : idx)
                if (p.steps[(size_t) i].gate <= 1.01f && (rng() % 100) < 30) p.steps[(size_t) i].ratchet = 2 + (int) (rng() % 2);
            break;
        case VelVary:
            for (int i : idx) p.steps[(size_t) i].velocity = std::clamp (p.steps[(size_t) i].velocity * (0.85f + 0.3f * (float) (rng() % 1000) / 1000.0f), 0.1f, 1.0f);
            break;
        case PitchVary:
            for (size_t k = 1; k < idx.size(); ++k)
                if ((rng() % 100) < 25) p.steps[(size_t) idx[k]].degree += (rng() % 2) ? 1 : -1;
            break;
        case Mutate:
        {
            // ~20 % der Noten: Ton daneben oder Einsatz einen Step versetzt – das Motiv bleibt erkennbar
            for (size_t k = 1; k < idx.size(); ++k)
            {
                if ((rng() % 100) >= 20) continue;
                const int i = idx[k];
                if (rng() % 2) p.steps[(size_t) i].degree += (rng() % 2) ? 1 : -1;
                else
                {
                    const int j = i + ((rng() % 2) ? 1 : -1);
                    if (j >= lo && j <= hi && ! p.steps[(size_t) j].on) { p.steps[(size_t) j] = p.steps[(size_t) i]; p.steps[(size_t) i].on = false; }
                }
            }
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
