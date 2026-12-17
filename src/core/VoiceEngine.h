#pragma once
// STIMMEN 2.0 – Intelligenz für die 5 Stimmen:
//  * Aktivität: welche Stimmen in welchem Abschnitt spielen (max. aktive Stimmen, 8 Modi)
//  * Mutation: musikalisch kontrolliertes Verändern eines Motivs (in Skalenstufen, mit Rhythmus, Oktavlage, Struktur)
//    – mit wählbarem mathematischem Verfahren (Zufall/Verteilung, Markov, Fibonacci, Fraktal-Rekursion, Zellautomat, Modulo, Chaos)
//  * Harmonie: eine Stimme hört auf die anderen (Skala, Intervalle, Stimmführung, Oktavverteilung, Akkord, Spannung)
// Alles deterministisch über Seeds, damit Export und Wiedergabe gleich klingen.
#include "Theory.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <random>
#include <vector>

namespace psy::voices
{
// ---------------- Aktivität ----------------
enum Activity { AllTogether = 0, Alternating, RandomVoice, Sequential, CallResponse, Sparse, Layered, FractalAct, NumActivities };

inline const std::vector<const char*>& activityNames()
{
    static const std::vector<const char*> n = { "Alle zusammen", "Abwechselnd", "Zufällige Stimme", "Nacheinander", "Ruf & Antwort",
                                                "Sparsam", "Schichten (aufbauen)", "Fraktal" };
    return n;
}
inline const std::vector<const char*>& segmentNames()
{
    static const std::vector<const char*> n = { "1/2 Takt", "1 Takt", "2 Takte", "4 Takte" };
    return n;
}
inline double segmentBeats (int i) { static const double b[] = { 2.0, 4.0, 8.0, 16.0 }; return b[std::clamp (i, 0, 3)]; }

inline uint32_t hash32 (uint32_t x)
{
    x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16;
    return x;
}
inline float unit (uint32_t h) { return (float) (hash32 (h) & 0xffffff) / 16777216.0f; }

inline int popCount (int m) { int c = 0; for (int i = 0; i < 5; ++i) c += (m >> i) & 1; return c; }

// Welche Stimmen spielen im Abschnitt seg? enabled = Bitmaske der eingeschalteten Stimmen.
// rotate verschiebt die Auswahl (z. B. per LFO), sparseProb = Wahrscheinlichkeit pro Stimme im Modus "Sparsam".
inline int activeMask (int mode, long long seg, int maxActive, int enabled, uint32_t seed, int rotate = 0, float sparseProb = 0.4f)
{
    // 17.12.: feste Felder statt std::vector (wird im Audio-Thread für jeden Step aufgerufen – keine Speicheranforderung)
    std::array<int, 5> en {};
    int n = 0;
    for (int i = 0; i < 5; ++i) if ((enabled >> i) & 1) en[(size_t) n++] = i;
    if (n == 0) return 0;
    maxActive = std::clamp (maxActive, 1, 5);
    const uint32_t s = seed ^ (uint32_t) (seg * 2654435761LL);
    auto at = [&] (long long k) { return en[(size_t) (((k % n) + n) % n)]; };
    int mask = 0;
    auto add = [&] (int v) { if (popCount (mask) < maxActive) mask |= 1 << v; };
    switch (mode)
    {
        case Alternating:                            // zwei Gruppen im Wechsel
            for (int k = 0; k < n; ++k) if ((k + seg + rotate) % 2 == 0) add (en[(size_t) k]);
            if (mask == 0) add (at (seg + rotate));
            break;
        case RandomVoice:                            // zufällige Auswahl, aber pro Abschnitt fest
        {
            std::array<int, 5> order = en;
            std::mt19937 r (s);
            std::shuffle (order.begin(), order.begin() + n, r);
            for (int k = 0; k < n; ++k) add (order[(size_t) k]);
            break;
        }
        case Sequential:                             // ein Fenster wandert durch die Stimmen
            for (int k = 0; k < maxActive && k < n; ++k) add (at (seg + rotate + k));
            break;
        case CallResponse:                           // Ruf (erste Stimme) – Antwort (die anderen)
            if ((seg + rotate) % 2 == 0) add (en[0]);
            else for (int k = 1; k < n; ++k) add (en[(size_t) k]);
            if (mask == 0) add (en[0]);
            break;
        case Sparse:
            for (int k = 0; k < n; ++k) if (unit (s + (uint32_t) k * 977u) < sparseProb) add (at (k + rotate));
            if (mask == 0) add (at ((long long) (unit (s ^ 0xabcdu) * (float) n) + rotate));
            break;
        case Layered:                                // aufbauen 1, 2, … max, dann wieder von vorn
        {
            const int count = 1 + (int) (((seg % maxActive) + maxActive) % maxActive);
            const long long cycle = seg >= 0 ? seg / maxActive : (seg - maxActive + 1) / maxActive;   // jede Runde beginnt mit der nächsten Stimme
            for (int k = 0; k < count; ++k) add (at (k + rotate + cycle));
            break;
        }
        case FractalAct:                             // Lineal-Folge: 1,2,1,3,1,2,1,4 … aktive Stimmen (selbstähnlich)
        {
            long long x = std::llabs (seg) + 1;
            int tz = 0;
            while ((x & 1) == 0 && tz < 5) { x >>= 1; ++tz; }
            const int count = std::min (maxActive, 1 + tz);
            for (int k = 0; k < count; ++k) add (at (seg / 2 + k + rotate));
            break;
        }
        default:                                     // alle zusammen (bis max)
            for (int k = 0; k < n; ++k) add (at (k + rotate));
            break;
    }
    return mask;
}

// ---------------- Mutation ----------------
enum Method { MProbability = 0, MMarkov, MFibonacci, MFractal, MCellular, MModulo, MChaos, NumMethods };

inline const std::vector<const char*>& methodNames()
{
    static const std::vector<const char*> n = { "Wahrscheinlichkeit (Gauß)", "Markov-Kette", "Fibonacci", "Fraktale Rekursion",
                                                "Zellautomat (Regel 90)", "Modulo-Arithmetik", "Chaos (logistische Abbildung)" };
    return n;
}

struct MutateSettings
{
    float amount = 0.3f;       // wie viel sich ändert (0..1)
    float complexity = 0.5f;   // Struktur: kleine Schritte (0) .. größere Sprünge / mehr Abschnitte (1)
    int recursion = 1;         // 0..3 – fraktale Tiefe
    int method = MProbability;
    int rangeLo = 24, rangeHi = 108;
};

namespace detail
{
    inline int degOf (const Key& key, int note) { return key.nearestDegree (note); }
    inline int noteOf (const Key& key, int deg, int lo, int hi)
    {
        int n = key.degreeToNote (deg);
        while (n < lo) n += 12;
        while (n > hi) n -= 12;
        return std::clamp (n, 0, 127);
    }
    inline int fib (int k) { int a = 1, b = 1; for (int i = 0; i < k; ++i) { const int c = a + b; a = b; b = c; } return a; }
}

// Ein Motiv (Tonhöhe pro Step, -1 = Pause) kontrolliert verändern. Der erste Step (Anker) bleibt.
inline void mutate (std::vector<int>& m, int root, const Key& key, const MutateSettings& ms, uint32_t seed)
{
    const int len = (int) m.size();
    if (len < 2) return;
    std::mt19937 rng (seed);
    std::uniform_real_distribution<float> uni (0.0f, 1.0f);
    const int sz = std::max (1, key.size());
    const int rootDeg = detail::degOf (key, root);
    const int ops = std::max (1, (int) std::lround (ms.amount * (float) len * (0.25f + 0.35f * ms.complexity)));
    const int maxStep = 1 + (int) std::lround (ms.complexity * 3.0f);

    // Positionen und Schrittgrößen je nach Verfahren
    std::vector<int> positions;
    std::vector<int> steps;
    switch (ms.method)
    {
        case MFibonacci:
            for (int k = 0; (int) positions.size() < ops && k < 40; ++k)
            {
                const int p = detail::fib (k + (int) (seed % 3u)) % len;
                if (p > 0) positions.push_back (p);
                steps.push_back (((detail::fib (k) % (2 * maxStep + 1)) - maxStep));
            }
            break;
        case MChaos:
        {
            const double r = 3.57 + 0.43 * std::clamp ((double) ms.amount, 0.0, 1.0);
            double x = 0.1 + 0.8 * uni (rng);
            for (int k = 0; k < ops; ++k)
            {
                x = r * x * (1.0 - x);
                positions.push_back (1 + (int) (x * (len - 1)) % (len - 1));
                x = r * x * (1.0 - x);
                steps.push_back ((int) std::lround ((x - 0.5) * 2.0 * maxStep));
            }
            break;
        }
        case MModulo:
        {
            const int a = 1 + (int) (seed % 5u), b = (int) ((seed >> 3) % (uint32_t) sz);
            for (int k = 0; k < ops; ++k)
            {
                positions.push_back (1 + (a * (k + 1) + b) % (len - 1));
                steps.push_back (((a * k + b) % (2 * maxStep + 1)) - maxStep);
            }
            break;
        }
        default:
        {
            std::normal_distribution<float> nd (0.0f, 0.6f + (float) maxStep * 0.5f);
            for (int k = 0; k < ops; ++k)
            {
                positions.push_back (1 + (int) (rng() % (uint32_t) (len - 1)));
                int st = (int) std::lround (nd (rng));
                if (st == 0) st = uni (rng) < 0.5f ? -1 : 1;
                steps.push_back (std::clamp (st, -maxStep, maxStep));
            }
            break;
        }
    }

    if (ms.method == MMarkov)
    {
        // Übergänge (Stufen-Schritte) aus dem Motiv selbst lernen und daraus neue Schritte ziehen
        std::vector<int> deg;
        for (int n : m) if (n >= 0) deg.push_back (detail::degOf (key, n));
        std::vector<int> moves;
        for (size_t i = 1; i < deg.size(); ++i) moves.push_back (std::clamp (deg[i] - deg[i - 1], -4, 4));
        if (moves.empty()) moves = { 1, -1, 2 };
        for (int k = 0; k < ops; ++k)
        {
            const int p = 1 + (int) (rng() % (uint32_t) (len - 1));
            int prev = -1;
            for (int q = p - 1; q >= 0; --q) if (m[(size_t) q] >= 0) { prev = m[(size_t) q]; break; }
            if (prev < 0) prev = root;
            // Übergang wählen, der auf den vorigen Schritt folgt (1. Ordnung)
            int last = 0;
            for (int q = p - 1; q > 0; --q)
                if (m[(size_t) q] >= 0 && m[(size_t) (q - 1)] >= 0) { last = std::clamp (detail::degOf (key, m[(size_t) q]) - detail::degOf (key, m[(size_t) (q - 1)]), -4, 4); break; }
            std::vector<int> follow;
            for (size_t i = 0; i + 1 < moves.size(); ++i) if (moves[i] == last) follow.push_back (moves[i + 1]);
            const auto& pool = follow.empty() ? moves : follow;
            const int mv = pool[(size_t) (rng() % pool.size())];
            m[(size_t) p] = detail::noteOf (key, detail::degOf (key, prev) + mv, ms.rangeLo, ms.rangeHi);
        }
    }
    else if (ms.method == MFractal)
    {
        // Selbstähnlichkeit: das erste Stück des Motivs erscheint transponiert in den anderen Stücken, rekursiv kleiner
        int segLen = std::max (2, len / 4);
        for (int depth = 0; depth <= std::clamp (ms.recursion, 0, 3) && segLen >= 1; ++depth)
        {
            const int shiftSet[] = { 0, 2, 4, -1, 3 };
            for (int s0 = segLen; s0 + segLen <= len; s0 += segLen)
            {
                if (uni (rng) > 0.35f + 0.6f * ms.amount) continue;
                const int sh = shiftSet[(s0 / segLen + depth) % 5];
                for (int i = 0; i < segLen; ++i)
                {
                    const int src = m[(size_t) i];
                    m[(size_t) (s0 + i)] = src < 0 ? -1 : detail::noteOf (key, detail::degOf (key, src) + sh, ms.rangeLo, ms.rangeHi);
                }
            }
            segLen /= 2;
        }
    }
    else if (ms.method == MCellular)
    {
        // Rhythmus: Regel 90 über die Steps (Note/Pause), Generationen = Stärke
        std::vector<int> cell ((size_t) len);
        for (int i = 0; i < len; ++i) cell[(size_t) i] = m[(size_t) i] >= 0 ? 1 : 0;
        const int gens = 1 + (int) std::lround (ms.amount * 3.0f);
        for (int g = 0; g < gens; ++g)
        {
            std::vector<int> nx ((size_t) len);
            for (int i = 0; i < len; ++i) nx[(size_t) i] = cell[(size_t) ((i + len - 1) % len)] ^ cell[(size_t) ((i + 1) % len)];
            cell = nx;
        }
        cell[0] = 1;
        int prev = m[0] >= 0 ? m[0] : root;
        for (int i = 0; i < len; ++i)
        {
            if (m[(size_t) i] >= 0) prev = m[(size_t) i];
            if (cell[(size_t) i] && m[(size_t) i] < 0) m[(size_t) i] = prev;            // Lücke füllen: Ton halten/wiederholen
            else if (! cell[(size_t) i] && i > 0 && uni (rng) < 0.5f + 0.4f * ms.amount) m[(size_t) i] = -1;
        }
        // dazu ein paar Tonschritte
        for (size_t k = 0; k < positions.size() && k < 2; ++k)
        {
            const int p = positions[k];
            if (m[(size_t) p] >= 0) m[(size_t) p] = detail::noteOf (key, detail::degOf (key, m[(size_t) p]) + steps[k], ms.rangeLo, ms.rangeHi);
        }
    }
    else
    {
        // Tonschritte in der Skala, gelegentlich Rhythmus- und Oktav-Änderungen und Struktur (Umkehrung, Rotation)
        for (size_t k = 0; k < positions.size(); ++k)
        {
            const int p = std::clamp (positions[k], 1, len - 1);
            const float r = uni (rng);
            if (r < 0.62f || ms.method != MProbability)
            {
                const int base = m[(size_t) p] >= 0 ? m[(size_t) p] : (m[(size_t) (p - 1)] >= 0 ? m[(size_t) (p - 1)] : root);
                m[(size_t) p] = detail::noteOf (key, detail::degOf (key, base) + steps[k], ms.rangeLo, ms.rangeHi);
            }
            else if (r < 0.77f)  m[(size_t) p] = m[(size_t) p] >= 0 ? -1 : (m[(size_t) (p - 1)] >= 0 ? m[(size_t) (p - 1)] : root);   // Rhythmus
            else if (r < 0.87f)  { if (m[(size_t) p] >= 0) m[(size_t) p] = std::clamp (m[(size_t) p] + (m[(size_t) p] > root ? -12 : 12), ms.rangeLo, ms.rangeHi); }   // Oktavlage
            else if (r < 0.94f)                                                                                                   // Umkehrung um den Grundton
            {
                if (m[(size_t) p] >= 0) m[(size_t) p] = detail::noteOf (key, 2 * rootDeg - detail::degOf (key, m[(size_t) p]), ms.rangeLo, ms.rangeHi);
            }
            else if (len >= 8 && ms.complexity > 0.3f)                                                                            // Abschnitt rückwärts
            {
                const int a = 1 + (int) (rng() % (uint32_t) (len - 4));
                std::reverse (m.begin() + a, m.begin() + a + 3);
            }
        }
    }
    // Anker: erster Step bleibt Grundton-nah und hörbar
    if (m[0] < 0) m[0] = detail::noteOf (key, rootDeg, ms.rangeLo, ms.rangeHi);
    for (auto& x : m) if (x != -1) x = std::clamp (x, 0, 127);
}

// ---------------- Harmonie ----------------
struct HarmonyContext
{
    std::array<int, 5> others { { -1, -1, -1, -1, -1 } };   // zuletzt klingende Töne der anderen Stimmen (-1 = keiner)
    std::vector<int> chordPcs;                               // Tonklassen eines gehaltenen Akkords (leer = keiner)
    int prevOwn = -1;                                        // vorheriger Ton dieser Stimme (Stimmführung)
    bool strongBeat = false;
};

inline bool isDissonant (int a, int b)
{
    const int iv = ((std::abs (a - b)) % 12);
    return iv == 1 || iv == 11 || iv == 6 || iv == 2 || iv == 10;
}
inline int roughness (int a, int b)
{
    const int iv = std::abs (a - b) % 12;
    switch (iv) { case 1: case 11: return 3; case 6: return 2; case 2: case 10: return 1; default: return 0; }
}

// Ton n an die anderen Stimmen anpassen. harmony 0..1 = wie stark, tension 0..1 = erlaubte Reibung (auf leichten Zeiten).
inline int harmonize (int n, const Key& key, const HarmonyContext& c, float harmony, float tension, float rnd)
{
    if (n < 0 || harmony <= 0.001f) return n;
    // 1) Skala (fremde Töne – z. B. aus Chaos – einrasten)
    if (! key.isInScale (n) && rnd < harmony) n = key.degreeToNote (key.nearestDegree (n));
    // 2) Kandidaten in der Nähe (±2 Stufen + Oktave) bewerten
    const int d0 = key.nearestDegree (n);
    int best = n;
    float bestScore = 1e9f;
    for (int dd = -2; dd <= 2; ++dd)
        for (int oct : { 0, -12, 12 })
        {
            const int cand = key.degreeToNote (d0 + dd) + oct;
            if (cand < 12 || cand > 115) continue;
            float score = (float) std::abs (dd) * 1.2f + (oct != 0 ? 2.5f : 0.0f);       // nah am Motiv bleiben
            int rough = 0, unison = 0;
            for (int o : c.others)
            {
                if (o < 0) continue;
                rough += roughness (cand, o);
                if (std::abs (cand - o) <= 1) ++unison;                                   // Oktavverteilung: nicht aufeinander
            }
            const float allowed = c.strongBeat ? tension * 0.4f : tension;               // Spannung: auf leichten Zeiten mehr Reibung
            score += (float) rough * 2.0f * (1.0f - allowed) + (float) unison * 3.0f;
            if (! c.chordPcs.empty() && c.strongBeat)                                    // Akkord: auf schweren Zeiten Akkordtöne
            {
                bool chordTone = false;
                for (int pc : c.chordPcs) if (((cand % 12) + 12) % 12 == pc) chordTone = true;
                if (! chordTone) score += 2.0f;
            }
            if (c.prevOwn >= 0) score += std::max (0, std::abs (cand - c.prevOwn) - 7) * 0.4f;   // Stimmführung: große Sprünge vermeiden
            if (score < bestScore) { bestScore = score; best = cand; }
        }
    // Stärke: bei wenig Harmonie meist das Original lassen
    return rnd < harmony ? best : n;
}
} // namespace psy::voices
