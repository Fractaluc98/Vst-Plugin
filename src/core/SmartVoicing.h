#pragma once
// INTELLIGENTES VOICING (Roadmap 3.4, Etappe 2 – Kern, noch nicht eingebunden). Ohne JUCE, ganzzahlig, deterministisch.
// Plant die Lagen einer ganzen Akkordfolge auf einmal (Viterbi über die Schleife), statt Akkord für Akkord gierig:
//   - Kandidaten je Akkord: alle Umkehrungen × Oktavlagen, eng (close) und offen (Drop-2)
//   - Kosten: Stimmbewegung zum Vorgänger (GLÄTTE), Abstand der Mitte zum Ziel-Register (FARBE: dunkel tief ↔ hell hoch),
//     Abweichung der Breite vom Ziel (BREITE), Sprung der Oberstimme, Terz zu tief (Mulm unter E2+…)
// Die Folge läuft in Schleife: der Übergang vom letzten zum ersten Akkord zählt mit (zweimal planen, zweite Runde zählt).
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <vector>

namespace psy::smartvoicing
{
constexpr int kMaxTones = 6;

struct Settings
{
    int colour = 500;     // 0 = dunkel (tief) … 1000 = hell (hoch), Promille
    int width = 300;      // 0 = eng … 1000 = weit
    int smooth = 700;     // 0 = egal … 1000 = kleinste Bewegung zählt am meisten
    int lowLimit = 52;    // tiefster erlaubter Ton für Terzen/Septimen (E3 = 52); Grundton/Quinte dürfen tiefer
};

struct Voicing { std::array<int, kMaxTones> n {}; int count = 0; };

namespace detail
{
    inline int centre (const Voicing& v) { int s = 0; for (int i = 0; i < v.count; ++i) s += v.n[(size_t) i]; return v.count ? s / v.count : 60; }
    inline int span (const Voicing& v) { return v.count ? v.n[(size_t) v.count - 1] - v.n[0] : 0; }
    inline int move (const Voicing& a, const Voicing& b)
    {
        int s = 0;
        for (int i = 0; i < a.count; ++i) { int best = 99; for (int j = 0; j < b.count; ++j) best = std::min (best, std::abs (a.n[(size_t) i] - b.n[(size_t) j])); s += best; }
        for (int j = 0; j < b.count; ++j) { int best = 99; for (int i = 0; i < a.count; ++i) best = std::min (best, std::abs (a.n[(size_t) i] - b.n[(size_t) j])); s += best; }
        return s;
    }
    // Kandidaten aus Tonklassen (pcs[0] = Grundton): Umkehrungen × Oktaven, eng und Drop-2
    inline std::vector<Voicing> candidates (const std::vector<int>& pcs, int rootPc)
    {
        std::vector<Voicing> out;
        const int n = std::min ((int) pcs.size(), kMaxTones);
        if (n == 0) return out;
        for (int inv = 0; inv < n; ++inv)
            for (int base = 36; base <= 72; base += 12)
                for (int drop = 0; drop < (n >= 4 ? 2 : 1); ++drop)
                {
                    Voicing v; v.count = n;
                    int prev = -1;
                    for (int k = 0; k < n; ++k)
                    {
                        const int pc = pcs[(size_t) ((inv + k) % n)];
                        int x = base + ((pc - base % 12) % 12 + 12) % 12;
                        while (x <= prev) x += 12;
                        v.n[(size_t) k] = x; prev = x;
                    }
                    if (drop == 1) { v.n[(size_t) n - 2] -= 12; std::sort (v.n.begin(), v.n.begin() + n); }   // Drop-2: zweithöchste Stimme eine Oktave runter
                    if (v.n[0] < 28 || v.n[(size_t) n - 1] > 96) continue;
                    (void) rootPc;
                    out.push_back (v);
                }
        return out;
    }
    inline int staticCost (const Voicing& v, int rootPc, const Settings& s)
    {
        const int targetCentre = 52 + s.colour * 24 / 1000;          // 52 (E3) … 76 (E5)
        const int targetSpan = 7 + s.width * 17 / 1000;              // 7 … 24 Halbtöne
        int c = std::abs (centre (v) - targetCentre) * 6 + std::abs (span (v) - targetSpan) * 4;
        for (int i = 0; i < v.count; ++i)
        {
            const int pcRel = ((v.n[(size_t) i] - rootPc) % 12 + 12) % 12;
            if (v.n[(size_t) i] < s.lowLimit && pcRel != 0 && pcRel != 7) c += 40;   // Terz/Septime zu tief = Mulm
        }
        for (int i = 1; i < v.count; ++i) if (v.n[(size_t) i] - v.n[(size_t) i - 1] == 1 && v.n[(size_t) i] < 60) c += 30;   // tiefe kleine Sekunde
        return c;
    }
    inline int transitionCost (const Voicing& a, const Voicing& b, const Settings& s)
    {
        const int top = std::abs (a.n[(size_t) a.count - 1] - b.n[(size_t) b.count - 1]);
        return (move (a, b) * (2 + s.smooth * 18 / 1000)) + top * (1 + s.smooth * 4 / 1000);
    }
}

// chords: je Akkord die Tonklassen (erste = Grundton). Ergebnis: eine Lage je Akkord.
inline std::vector<Voicing> plan (const std::vector<std::vector<int>>& chords, const Settings& s)
{
    const size_t n = chords.size();
    std::vector<Voicing> result (n);
    if (n == 0) return result;
    std::vector<std::vector<Voicing>> cand (n);
    for (size_t i = 0; i < n; ++i) { cand[i] = detail::candidates (chords[i], chords[i].empty() ? 0 : chords[i][0]); if (cand[i].empty()) return result; }
    // Schleife: zwei Runden hintereinander planen, die Lagen der zweiten Runde nehmen (Übergang letzter -> erster zählt)
    const size_t total = n == 1 ? 1 : 2 * n;
    std::vector<std::vector<int64_t>> cost (total);   // 17.12.: int64_t statt long (long hat unter Windows nur 32 Bit; 1L << 50 war dort ungültig -> Voicing ohne Wirkung)
    std::vector<std::vector<int>> from (total);
    for (size_t t = 0; t < total; ++t)
    {
        const auto& cs = cand[t % n];
        const int root = chords[t % n][0];
        cost[t].assign (cs.size(), 0); from[t].assign (cs.size(), -1);
        for (size_t j = 0; j < cs.size(); ++j)
        {
            const int64_t st = detail::staticCost (cs[j], root, s);
            if (t == 0) { cost[t][j] = st; continue; }
            const auto& ps = cand[(t - 1) % n];
            int64_t best = (int64_t) 1 << 50; int arg = 0;
            for (size_t i = 0; i < ps.size(); ++i)
            {
                const int64_t c = cost[t - 1][i] + detail::transitionCost (ps[i], cs[j], s);
                if (c < best) { best = c; arg = (int) i; }
            }
            cost[t][j] = best + st; from[t][j] = arg;
        }
    }
    size_t last = total - 1;
    int arg = (int) (std::min_element (cost[last].begin(), cost[last].end()) - cost[last].begin());
    for (size_t t = total; t-- > 0;)
    {
        if (t + n >= total || n == 1) result[t % n] = cand[t % n][(size_t) arg];   // zweite Runde (bzw. einzige)
        if (t > 0) arg = from[t][(size_t) arg];
    }
    return result;
}

// Echtzeit-Variante (Audio-Thread, keine Speicheranforderung): nächste Lage zu einem gegebenen Vorgänger wählen.
// pcs/n: Tonklassen (pcs[0] = Grundton), höchstens kMaxTones. prev/prevN: zuletzt gespielte Lage (prevN = 0: nur Lagekosten).
// Gleiche Kosten wie plan(); ohne Vorausschau (der Akkord danach kann sich durch Spannung/Evolution noch ändern).
inline Voicing chooseNext (const int* pcs, int n, const int* prev, int prevN, const Settings& s)
{
    Voicing best; best.count = 0;
    n = std::min (n, kMaxTones);
    if (n <= 0) return best;
    Voicing pv; pv.count = std::min (prevN, kMaxTones);
    for (int i = 0; i < pv.count; ++i) pv.n[(size_t) i] = prev[i];
    std::sort (pv.n.begin(), pv.n.begin() + pv.count);
    int64_t bestCost = (int64_t) 1 << 50;   // 17.12.: siehe plan()
    for (int inv = 0; inv < n; ++inv)
        for (int base = 36; base <= 72; base += 12)
            for (int drop = 0; drop < (n >= 4 ? 2 : 1); ++drop)
            {
                Voicing v; v.count = n;
                int last = -1;
                for (int k = 0; k < n; ++k)
                {
                    const int pc = ((pcs[(inv + k) % n] % 12) + 12) % 12;
                    int x = base + ((pc - base % 12) % 12 + 12) % 12;
                    while (x <= last) x += 12;
                    v.n[(size_t) k] = x; last = x;
                }
                if (drop == 1) { v.n[(size_t) n - 2] -= 12; std::sort (v.n.begin(), v.n.begin() + n); }
                if (v.n[0] < 28 || v.n[(size_t) n - 1] > 96) continue;
                int64_t c = detail::staticCost (v, pcs[0], s);
                if (pv.count > 0) c += detail::transitionCost (pv, v, s);
                if (c < bestCost) { bestCost = c; best = v; }
            }
    return best;
}

// Kennzahlen für Tests und Anzeige
inline int totalMovement (const std::vector<Voicing>& v)
{
    int s = 0;
    for (size_t i = 0; i < v.size() && v.size() > 1; ++i) s += detail::move (v[i], v[(i + 1) % v.size()]);
    return s;
}
}
