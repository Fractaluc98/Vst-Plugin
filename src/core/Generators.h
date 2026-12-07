#pragma once
// MULTI-GENERATOR-ENGINE – mehrere musikalische Generatoren laufen gleichzeitig und unabhängig.
//
// Jeder Generator erzeugt aus seiner Struktur zwei Dinge:
//   Material  – eine Folge von Tonhöhen (Stufen im Tonraum) und
//   Puls      – wie stark jeder Schritt betont ist (0..1).
// Der Output-Modus macht daraus Musik:
//   Melody   – ein Ton pro Schritt entlang der Struktur
//   Arpeggio – drei/vier Töne der Struktur werden gebrochen gespielt
//   Rhythm   – Tonhöhe bleibt (Grundton/Quinte), die Struktur bestimmt das Timing
//   Harmony  – mehrere Strukturtöne gleichzeitig (Akkorde)
// Die Musical Intelligence (Intelligenz, Kreativität, Chaos, Evolution, Spannung, Dichte, Intervall-Bereich)
// wirkt auf alle Generatoren gleich. Globale Regler verschieben die Werte der Slots nur (Mitte = neutral).
//
// Zeit in Beats (Viertel). Ein Zyklus = 4 Takte (16 Beats); jeder Durchlauf (pass) entwickelt sich weiter.
#include "Theory.h"
#include <algorithm>
#include <cmath>
#include <numeric>
#include <random>
#include <vector>

namespace psy::gen
{
enum Type { GoldenSpiral = 0, MirrorStar, FractalBranches, ConcentricCircles, TriadGen, DualHelix, TorusWalk, StarMother,
            Coltrane, Messiaen, HelixEndless, StarJourney, TerzDNA, NumTypes };

// Reihenfolge der Karten in der Generator-Zentrale (Slot k spielt immer diesen Generator)
inline const std::vector<int>& centralOrder()
{
    static const std::vector<int> o = { StarMother, TorusWalk, HelixEndless, Coltrane, Messiaen, StarJourney, MirrorStar,
                                        TerzDNA, GoldenSpiral, FractalBranches, DualHelix, ConcentricCircles, TriadGen };
    return o;
}
// Generatoren mit eigener (chromatischer) Identität: sie verlassen die Skala, solange die Intelligenz nicht sehr hoch ist
inline bool chromaticType (int t) { return t == Coltrane || t == Messiaen || t == StarJourney; }

// Die Reise: 8 Abschnitte, die sich pro Durchlauf (bzw. alle 2/4 Durchläufe) abwechseln
inline const std::vector<const char*>& sectionNames()
{
    static const std::vector<const char*> n = { "A  Motiv", "A'  Variation", "B  neuer Bereich", "B'  Variation", "A''  Rückkehr",
                                                "C  Entwicklung", "C'  Gegenbewegung", "A  Ursprung" };
    return n;
}
inline const std::vector<const char*>& evoDivNames()
{
    static const std::vector<const char*> n = { "jeder Durchlauf", "alle 2 Durchläufe", "alle 4 Durchläufe" };
    return n;
}
// welcher Abschnitt bei Durchlauf "pass" – Evolution bestimmt, wie weit die Reise geht
inline int sectionFor (int pass, float evolution, int evoDiv)
{
    const int div = evoDiv <= 0 ? 1 : (evoDiv == 1 ? 2 : 4);
    const int p = std::max (0, pass) / div;
    if (evolution < 0.12f) return 0;                       // keine Reise: immer das Motiv
    if (evolution < 0.45f) { static const int s4[] = { 0, 1, 0, 2 }; return s4[p % 4]; }   // kurze Reise
    return p % 8;                                          // ganze Reise
}
enum Output { Melody = 0, Arpeggio, Rhythm, Harmony };
enum Combine { Independent = 0, Follow, Response, Evolution, Layer };
enum Space { StrictScale = 0, MotherScale, Hybrid };

inline const std::vector<const char*>& typeNames()
{
    static const std::vector<const char*> n = { "Golden Spiral", "Mirror / Spiegel", "Fractal Branches", "Concentric Circles",
                                                "Triad Generator", "Dual Helix", "Torus", "Klassischer Stern",
                                                "Coltrane-Dreieck", "Messiaen-Modus", "Helix / Endlos", "Stern-Reise", "Terz-DNA" };
    return n;
}
inline const std::vector<const char*>& outputNames()
{
    static const std::vector<const char*> n = { "Melody", "Arpeggio", "Rhythm", "Harmony" };
    return n;
}
inline const std::vector<const char*>& combineNames()
{
    static const std::vector<const char*> n = { "Independent", "Follow (folgt Slot davor)", "Response (antwortet)", "Evolution (gemeinsames Motiv)", "Layer (eigene Ebene)" };
    return n;
}
inline const std::vector<const char*>& spaceNames()
{
    static const std::vector<const char*> n = { "Strict Scale", "Mother Scale (chromatisch)", "Hybrid" };
    return n;
}
// Tempo: Notenwerte, Triolen, punktiert, frei in Hz
inline const std::vector<const char*>& rateNames()
{
    static const std::vector<const char*> n = { "1/1", "1/2", "1/4", "1/8", "1/16", "1/32", "1/64",
                                                "1/4 T", "1/8 T", "1/16 T", "1/32 T", "1/4 .", "1/8 .", "1/16 .", "Frei (Hz)" };
    return n;
}
inline double rateBeats (int i)
{
    static const double b[] = { 4.0, 2.0, 1.0, 0.5, 0.25, 0.125, 0.0625,
                                2.0 / 3.0, 1.0 / 3.0, 1.0 / 6.0, 1.0 / 12.0, 1.5, 0.75, 0.375, 0.25 };
    return b[std::clamp (i, 0, 14)];
}
inline const std::vector<const char*>& multNames()
{
    static const std::vector<const char*> n = { "0.25x", "0.5x", "1x", "2x", "4x" };
    return n;
}
inline double multFactor (int i) { static const double m[] = { 0.25, 0.5, 1.0, 2.0, 4.0 }; return m[std::clamp (i, 0, 4)]; }

// globale musikalische Intelligenz (0..1, 0.5 = neutral bei den "Global"-Reglern)
struct Intelligence
{
    float intelligence = 0.7f;   // hoch = harmonisch geführt, niedrig = frei/experimentell
    float creativity = 0.5f;     // globale Verschiebung
    float chaos = 0.5f;
    float evolution = 0.5f;
    float density = 0.5f;
    float tension = 0.3f;        // Spannungstöne auf schweren Zeiten
    int space = StrictScale;
};

struct Slot
{
    bool on = true;
    int type = GoldenSpiral;
    int output = Melody;
    double stepBeats = 0.25;
    int octave = 0;
    float velocity = 0.85f;
    float density = 0.75f;
    float prob = 1.0f;
    float creativity = 0.5f;
    float chaos = 0.3f;
    float intelligence = 0.7f;   // eigener Regler: wie musikalisch zusammenhängend die Veränderungen sind
    float evolution = 0.3f;
    int evoDiv = 0;              // Reise-Tempo: jeder / jeder 2. / jeder 4. Durchlauf
    int intervalRange = 4;       // größter Sprung in Stufen
    float gate = 0.6f;
    float swing = 0.0f;
    float humanize = 0.0f;
    double offsetBeats = 0.0;    // Startversatz
    float phase = 0.0f;          // Phasenverschiebung im Zyklus (0..1)
    int combine = Independent;
    uint32_t seed = 1;
    int pass = 0;
    double cycleBeats = 16.0;
};

struct Event { double start = 0.0, length = 0.25; std::vector<int> notes; float vel = 0.8f; };

// ---------------------------------------------------------------------------
namespace detail
{
    inline float uni (std::mt19937& r) { return std::uniform_real_distribution<float> (0.0f, 1.0f) (r); }
    inline int irand (std::mt19937& r, int lo, int hi) { return std::uniform_int_distribution<int> (lo, std::max (lo, hi)) (r); }
    inline float clamp01 (float v) { return std::clamp (v, 0.0f, 1.0f); }

    // Tonraum: Skala (Strict/Hybrid) oder chromatisch (Mother Scale)
    struct Tonraum
    {
        int root = 0;
        std::vector<int> steps;
        int size() const { return (int) steps.size(); }
        int note (int d) const { const int n = size(); return root + 12 * floorDiv (d, n) + steps[(size_t) posMod (d, n)]; }
        int degree (int noteNum) const
        {
            const int n = size(), guess = floorDiv (noteNum - root, 12) * n;
            int best = guess, bd = 1000;
            for (int d = guess - n; d <= guess + 2 * n; ++d) { const int dist = std::abs (note (d) - noteNum); if (dist < bd) { bd = dist; best = d; } }
            return best;
        }
    };
    inline Tonraum makeSpace (const Key& key, int space)
    {
        Tonraum t; t.root = key.root;
        if (space == MotherScale) { for (int i = 0; i < 12; ++i) t.steps.push_back (i); }
        else t.steps = key.steps();
        return t;
    }

    inline int fib (int i) { int a = 1, b = 1; for (int k = 0; k < i; ++k) { const int c = a + b; a = b; b = c; } return a; }

    // Material (Stufen relativ zum Grundton) + Puls je Schritt
    struct Material { std::vector<int> deg; std::vector<float> pulse; std::vector<std::vector<int>> chord; };

    inline std::vector<int> motif (int len, int maxStep, float creativity, std::mt19937& r)
    {
        std::vector<int> m { 0 };
        for (int i = 1; i < len; ++i)
        {
            const int stepMax = std::max (1, (int) std::lround (1 + creativity * (maxStep - 1)));
            int mv = irand (r, 1, stepMax) * (uni (r) < 0.5f ? -1 : 1);
            if (uni (r) < 0.25f * (1.0f - creativity)) mv = 0;
            m.push_back (std::clamp (m.back() + mv, -maxStep * 2, maxStep * 2));
        }
        return m;
    }

    inline Material build (int type, int N, const Slot& s, int n, std::mt19937& r)
    {
        Material M;
        M.deg.assign ((size_t) N, 0);
        M.pulse.assign ((size_t) N, 0.5f);
        M.chord.assign ((size_t) N, {});
        const int maxStep = std::clamp (s.intervalRange, 1, 7);
        const float cr = s.creativity;
        auto metric = [&] (int i)   // metrische Grundbetonung im 16tel-Raster der Schrittlänge
        {
            const double t = i * s.stepBeats;
            if (std::abs (t - std::round (t)) < 1e-6) return std::fmod (t, 4.0) < 1e-6 ? 1.0f : 0.85f;
            if (std::abs (t * 2.0 - std::round (t * 2.0)) < 1e-6) return 0.6f;
            return 0.45f;
        };
        switch (type)
        {
            case GoldenSpiral:
            {
                // Fibonacci-Intervalle, der Tonumfang wächst entlang der Spirale und kehrt zum Grundmotiv zurück
                const double phi = 1.6180339887;
                int d = 0, turn = 0;
                for (int i = 0; i < N; ++i)
                {
                    const int f = fib (i % 9);
                    const int span = std::max (2, maxStep + turn);
                    const int mv = (f % (2 * span + 1)) - span;
                    d = (i % 13 == 0) ? 0 : std::clamp (d + mv / 2 + (mv > 0 ? 1 : -1) * (int) (cr * 1.5f), -span * 2, span * 2);
                    if (i % 13 == 12) turn = (turn + 1) % (1 + (int) (cr * 4));
                    M.deg[(size_t) i] = d;
                    // Fibonacci-Wort (Sturmsche Folge): goldene Rhythmus-Verteilung
                    const bool hit = (int) std::floor ((i + 2) / phi) - (int) std::floor ((i + 1) / phi) == 1;
                    M.pulse[(size_t) i] = hit ? std::max (0.7f, metric (i)) : 0.25f + 0.2f * metric (i);
                    M.chord[(size_t) i] = { d, d + fib (2 + i % 3) % n, d + fib (3 + i % 4) % (n + 1) };
                }
                break;
            }
            case MirrorStar:
            {
                // Motiv, dann gespiegelt (Umkehrung), rückwärts (Krebs) und Krebs-Umkehrung – Spiegelachse = Grundton
                const int L = std::clamp (4 + (int) (cr * 4), 4, 8);
                const auto m = motif (L, maxStep, cr, r);
                std::vector<float> rh (L);
                for (int i = 0; i < L; ++i) rh[(size_t) i] = i == 0 ? 1.0f : (uni (r) < 0.6f ? 0.8f : 0.3f);
                for (int i = 0; i < N; ++i)
                {
                    const int block = (i / L) % 4, k = i % L;
                    int d = 0; float p = 0.5f;
                    switch (block)
                    {
                        case 0: d = m[(size_t) k];              p = rh[(size_t) k]; break;            // Original
                        case 1: d = -m[(size_t) k];             p = rh[(size_t) k]; break;            // Pitch-Spiegel
                        case 2: d = m[(size_t) (L - 1 - k)];    p = rh[(size_t) (L - 1 - k)]; break;  // Krebs + Rhythmus-Spiegel
                        default: d = -m[(size_t) (L - 1 - k)];  p = rh[(size_t) (L - 1 - k)]; break;  // Krebs-Umkehrung
                    }
                    M.deg[(size_t) i] = d;
                    M.pulse[(size_t) i] = std::max (p, k == 0 ? 0.9f : 0.0f);
                    M.chord[(size_t) i] = { d, -d, d + (n * 4 + 3) / 7 };
                }
                break;
            }
            case FractalBranches:
            {
                // Ein Motiv verzweigt sich: jede Generation erzeugt Varianten (Transposition + Abweichung)
                const int L = 4;
                std::vector<std::vector<int>> gen { motif (L, maxStep, cr, r) };
                const int generations = 1 + (int) std::lround (s.evolution * 3.0f);
                const int branches = cr > 0.6f ? 3 : 2;
                std::vector<std::vector<int>> all = gen;
                for (int g = 0; g < generations; ++g)
                {
                    std::vector<std::vector<int>> next;
                    for (auto& par : gen)
                        for (int b = 0; b < branches && (int) next.size() < 16; ++b)
                        {
                            auto v = par;
                            const int shift = irand (r, -maxStep, maxStep) / 2;
                            for (auto& x : v) x += shift;
                            if (uni (r) > 1.0f - s.chaos * 0.8f - 0.2f) v[(size_t) irand (r, 1, L - 1)] += irand (r, -2, 2);   // Abweichung
                            if (uni (r) < 0.3f * (1.0f - cr)) v = par;                                                       // Wiederholung
                            next.push_back (v);
                        }
                    all.insert (all.end(), next.begin(), next.end());
                    gen = next;
                }
                for (int i = 0; i < N; ++i)
                {
                    const auto& br = all[(size_t) ((i / L) % (int) all.size())];
                    M.deg[(size_t) i] = br[(size_t) (i % L)];
                    M.pulse[(size_t) i] = (i % L == 0) ? 0.95f : metric (i);
                    M.chord[(size_t) i] = { br[0], br[1 % L], br[2 % L] };
                }
                break;
            }
            case ConcentricCircles:
            {
                // drei Kreise (3, 4, 5 Schritte) mit eigener Intervall-Schrittweite und Lage -> Polyrhythmus
                const int lens[3] = { 3, 4 + (cr > 0.5f ? 1 : 0), 5 + (int) (cr * 2) };
                const int stepsIv[3] = { 2, 1 + maxStep / 3, maxStep };
                const int oct[3] = { 0, n, -n };
                for (int i = 0; i < N; ++i)
                {
                    std::vector<int> active;
                    float p = 0.25f;
                    int lead = 0;
                    for (int c = 2; c >= 0; --c)
                        if (i % lens[c] == 0)
                        {
                            const int pos = (i / lens[c]) % 7;
                            active.push_back (oct[c] + (pos * stepsIv[c]) % (n + 1));
                            p = std::max (p, 0.6f + 0.15f * (float) c);
                            lead = active.back();
                        }
                    if (active.empty()) active.push_back (M.deg[(size_t) std::max (0, i - 1)]);
                    M.deg[(size_t) i] = active.empty() ? 0 : lead;
                    M.pulse[(size_t) i] = p;
                    M.chord[(size_t) i] = active;
                }
                break;
            }
            case TriadGen:
            {
                // Dreiklänge aus der Skala; Art je nach Kreativität: diatonisch, vermindert, übermäßig, Quarten, Quinten, offen, erweitert
                static const int prog[] = { 0, 5, 3, 4, 0, 3, 6, 4 };   // i  VI  iv  V ...
                const int chordLen = std::max (1, (int) std::lround (2.0 / s.stepBeats));
                for (int i = 0; i < N; ++i)
                {
                    const int ci = i / chordLen;
                    const int root = s.chaos > 0.6f && (ci % 2) ? irand (r, 0, n - 1) : prog[ci % 8] % n;
                    const int kind = cr < 0.3f ? 0 : cr < 0.5f ? (ci % 3 == 2 ? 1 : 0) : cr < 0.7f ? (ci % 4) : 3 + (ci % 4);
                    std::vector<int> c;
                    switch (kind)
                    {
                        case 0: c = { root, root + 2, root + 4 }; break;             // diatonischer Dreiklang
                        case 1: c = { root, root + 2, root + 4, root + 6 }; break;   // Septakkord
                        case 2: c = { root, root + 3, root + 6 }; break;             // Quarten
                        case 3: c = { root, root + 4, root + 8 }; break;             // Quinten
                        case 4: c = { root, root + 4, root + 9 }; break;             // offen (Grundton, Quinte, Dezime)
                        case 5: c = { root, root + 2, root + 4, root + 8 }; break;   // erweitert (add9)
                        default: c = { root, root + 1, root + 4 }; break;            // Cluster / sus2
                    }
                    const int k = i % chordLen;
                    M.chord[(size_t) i] = c;
                    M.deg[(size_t) i] = c[(size_t) (k % (int) c.size())];
                    M.pulse[(size_t) i] = k == 0 ? 1.0f : metric (i);
                }
                break;
            }
            case DualHelix:
            {
                // zwei Stränge: A steigt und fällt sinusförmig, B gespiegelt; Abstand wächst und schrumpft
                for (int i = 0; i < N; ++i)
                {
                    const double ph = 2.0 * 3.14159265 * (double) i / std::max (4.0, 8.0 + 8.0 * (1.0 - cr));
                    const int a = (int) std::lround (maxStep * std::sin (ph));
                    const int dist = 2 + (int) std::lround ((maxStep + 1) * (0.5 + 0.5 * std::sin (ph * 0.5)));
                    const int b = -a - dist / 2;
                    M.deg[(size_t) i] = (i % 2 == 0) ? a : b;                  // Melody: abwechselnd A / B
                    M.pulse[(size_t) i] = (i % 2 == 0) ? std::max (0.7f, metric (i)) : 0.55f;   // rhythmische Gegenbewegung
                    M.chord[(size_t) i] = { a, b };
                }
                break;
            }
            case TorusWalk:
            {
                // Weg über das Tonnetz (Quinten × Terzen) – Nachbar-Dreiklänge teilen zwei Töne
                int root = 0; bool minor = false;
                const int chordLen = std::max (1, (int) std::lround (1.0 / s.stepBeats));
                std::vector<int> cur;
                for (int i = 0; i < N; ++i)
                {
                    if (i % chordLen == 0)
                    {
                        if (i > 0)
                        {
                            const int op = uni (r) < s.chaos ? irand (r, 0, 2) : ((i / chordLen) % 2);
                            if (op == 0) { root += minor ? 3 : -3; minor = ! minor; }        // R
                            else if (op == 1) { root += minor ? -4 : 4; minor = ! minor; }  // L
                            else minor = ! minor;                                            // P
                            while (root > 7) root -= 12;
                            while (root < -7) root += 12;
                        }
                        // Halbtöne -> Stufen im Tonraum (n Stufen pro Oktave)
                        auto toDeg = [&] (int semis) { return (int) std::lround ((double) semis * n / 12.0); };
                        cur = { toDeg (root), toDeg (root + (minor ? 3 : 4)), toDeg (root + 7) };
                    }
                    const int k = i % chordLen;
                    M.chord[(size_t) i] = cur;
                    M.deg[(size_t) i] = cur[(size_t) (k % 3)];
                    M.pulse[(size_t) i] = k == 0 ? 1.0f : metric (i) * 0.9f;
                }
                break;
            }
            case Coltrane:
            {
                // drei Tonzentren im Abstand großer Terzen (Giant Steps): jedes Zentrum mit Dur-Dreiklang,
                // dazwischen der Weg über die Dominante (Quinte darunter) – die Melodie wandert zwischen den Zentren
                const int bar = std::max (1, (int) std::lround (2.0 / s.stepBeats));    // ein Zentrum pro halbem Takt
                auto toDeg = [&] (int semis) { return (int) std::lround ((double) semis * n / 12.0); };
                for (int i = 0; i < N; ++i)
                {
                    const int c = (i / bar) % 3;
                    const int centre = c * 4;                                          // 0, +4, +8 Halbtöne
                    const bool approach = (i % bar) >= bar - std::max (1, bar / 4);    // am Ende: Dominante des nächsten Zentrums
                    const int next = ((c + 1) % 3) * 4;
                    const int base = approach ? next + 7 : centre;
                    static const int arp[] = { 0, 4, 7, 11, 7, 4 };
                    const int k = i % bar;
                    const int semis = base + arp[(k + (int) (cr * 3)) % 6] - (base > 7 ? 12 : 0);
                    M.deg[(size_t) i] = toDeg (semis);
                    M.pulse[(size_t) i] = k == 0 ? 1.0f : (approach ? 0.7f : metric (i));
                    M.chord[(size_t) i] = { toDeg (base - (base > 7 ? 12 : 0)), toDeg (base + 4 - (base > 7 ? 12 : 0)), toDeg (base + 7 - (base > 7 ? 12 : 0)) };
                }
                break;
            }
            case Messiaen:
            {
                // Modus 2 (Halbton/Ganzton, symmetrisch): Melodie läuft in Gruppen aus 3 Tönen durch den Modus,
                // jede Gruppe beginnt eine kleine Terz höher (die Symmetrie des Modus wird hörbar)
                static const int mode2[] = { 0, 1, 3, 4, 6, 7, 9, 10 };
                auto toDeg = [&] (int semis) { return (int) std::lround ((double) semis * n / 12.0); };
                const int grp = 3 + (cr > 0.5f ? 1 : 0);
                for (int i = 0; i < N; ++i)
                {
                    const int g = i / grp, k = i % grp;
                    const int idx = (g * 2 + k * (1 + (g % 2))) % 8;
                    const int oct = ((g * 2 + k) / 8) % 2;
                    const int semis = mode2[idx] + 12 * oct - (g % 4 == 3 ? 12 : 0);
                    M.deg[(size_t) i] = toDeg (semis);
                    M.pulse[(size_t) i] = k == 0 ? 0.95f : metric (i) * 0.85f;
                    M.chord[(size_t) i] = { toDeg (mode2[idx]), toDeg (mode2[(idx + 2) % 8]), toDeg (mode2[(idx + 4) % 8]) };
                }
                break;
            }
            case HelixEndless:
            {
                // endlose Spirale: Sequenz 1-3-2-4 ... steigt stufenweise, nach 2 Oktaven beginnt sie unten neu (wie eine Shepard-Treppe)
                static const int pat[] = { 0, 2, 1, 3 };
                const int top = 2 * n;
                for (int i = 0; i < N; ++i)
                {
                    const int g = i / 4, k = i % 4;
                    int d = (g + pat[k] + (int) (cr * 2) * (k == 3 ? 1 : 0)) % top;
                    M.deg[(size_t) i] = d - n / 2;
                    M.pulse[(size_t) i] = k == 0 ? 0.95f : metric (i);
                    M.chord[(size_t) i] = { d - n / 2, d - n / 2 + 2, d - n / 2 + 4 };
                }
                break;
            }
            case StarJourney:
            {
                // Reise durch die Strahlen des Sterns: jeder Durchlauf ein anderer Strahl (Mutter-Skala),
                // erst aufwärts (+ Pol), dann gespiegelt abwärts (− Pol)
                static const int rays[] = { 5, 7, 2, 3, 4, 1, 6, 5 };   // Quarten, Quinten, Ganzton, vermindert, übermäßig, chromatisch, Tritonus
                const int iv = rays[s.pass % 8];
                const int cyc = 12 / std::max (1, std::gcd (12, iv));
                auto toDeg = [&] (int semis) { return (int) std::lround ((double) semis * n / 12.0); };
                for (int i = 0; i < N; ++i)
                {
                    const int k = i % std::max (1, cyc + 1);
                    const int semis = (iv * k) % 12;
                    const int pole = (i / std::max (1, cyc + 1)) % 2 ? -1 : 1;
                    M.deg[(size_t) i] = pole * toDeg (semis);
                    M.pulse[(size_t) i] = k == 0 ? 1.0f : metric (i) * 0.9f;
                    M.chord[(size_t) i] = { 0, pole * toDeg (iv % 12), pole * toDeg ((2 * iv) % 12) };
                }
                break;
            }
            case TerzDNA:
            {
                // zwei Terz-Stränge (groß/klein im Wechsel) winden sich umeinander; alle 2 Terzen eine Quinte weiter
                for (int i = 0; i < N; ++i)
                {
                    const int pair = i / 2;
                    const int a = (pair * 2) % (2 * n) - n / 2;                 // Strang A: Terzen aufwärts
                    const int b = a + ((pair % 2) ? 2 : -2) + (i % 4 == 3 ? 1 : 0);   // Strang B windet sich um A
                    M.deg[(size_t) i] = (i % 2 == 0) ? a : b;
                    M.pulse[(size_t) i] = (i % 2 == 0) ? std::max (0.75f, metric (i)) : 0.5f;
                    M.chord[(size_t) i] = { a, a + 2, a + 4 };
                }
                break;
            }
            default:   // Stern (Mutter-Skala): Intervall-Zyklus des Strahls
            {
                const int iv = std::clamp (maxStep, 1, 7);
                for (int i = 0; i < N; ++i)
                {
                    const int cyc = 12 / std::max (1, std::gcd (12, iv));
                    const int semis = (iv * (i % std::max (1, cyc))) % 12;
                    const int d = (int) std::lround ((double) semis * n / 12.0);
                    M.deg[(size_t) i] = (i / std::max (1, cyc)) % 2 ? -d : d;   // + Pol, dann − Pol (Spiegel)
                    M.pulse[(size_t) i] = (i % std::max (1, cyc)) == 0 ? 1.0f : metric (i);
                    M.chord[(size_t) i] = { d, (int) std::lround ((double) ((semis + iv) % 12) * n / 12.0) };
                }
                break;
            }
        }
        return M;
    }

    // Die Reise: Abschnitt anwenden. Jeder Generator hat seine eigene "Bewegung" in einen neuen Bereich.
    inline int identityMove (int type, int n)
    {
        switch (type)
        {
            case TorusWalk:     return (int) std::lround (4.0 * n / 7.0);   // Quinte: nächster Akkord im Tonnetz
            case Coltrane:      return (int) std::lround (4.0 * n / 12.0);  // große Terz: nächstes Zentrum
            case Messiaen:      return (int) std::lround (3.0 * n / 12.0);  // kleine Terz: Symmetrie des Modus
            case HelixEndless:  return 2;                                   // Spirale dreht eine Terz weiter
            case TerzDNA:       return (int) std::lround (4.0 * n / 7.0);   // Quinte = ein Vorzeichen mehr
            case TriadGen:      return (int) std::lround (3.0 * n / 7.0);   // Subdominante
            case StarMother:    return (int) std::lround (3.0 * n / 7.0);   // Quarte (nächster Strahl)
            case GoldenSpiral:  return (int) std::lround (5.0 * n / 7.0);   // goldene Verschiebung
            default:            return 2;
        }
    }

    inline void journey (Material& M, const Slot& s, int section, int n, std::mt19937& r)
    {
        const int N = (int) M.deg.size();
        if (N == 0) return;
        auto invert = [&] { const int ax = M.deg[0]; for (auto& d : M.deg) d = ax - (d - ax); };
        switch (section)
        {
            case 2: case 3:   // B: neuer Bereich in der Bewegung des Generators
            {
                if (s.type == MirrorStar || s.type == DualHelix) invert();
                else if (s.type == ConcentricCircles) std::rotate (M.deg.begin(), M.deg.begin() + N / 3, M.deg.end());
                else if (s.type == FractalBranches) { for (int i = 0; i < N; ++i) M.deg[(size_t) i] += (i / 4) % 2 ? 1 : -1; }
                else
                {
                    const int mv = identityMove (s.type, n);
                    for (auto& d : M.deg) d += mv;
                    for (auto& c : M.chord) for (auto& x : c) x += mv;
                }
                break;
            }
            case 4:           // A'': Rückkehr, aber rhythmisch verschoben (Pulse einen Schritt versetzt)
                std::rotate (M.pulse.begin(), M.pulse.begin() + 1, M.pulse.end());
                M.pulse[0] = 1.0f;
                break;
            case 5: case 6:   // C: Entwicklung – das Kernmotiv (erstes Viertel) wird sequenziert, C' in Gegenbewegung
            {
                const int L = std::max (2, N / 4);
                std::vector<int> core (M.deg.begin(), M.deg.begin() + L);
                std::vector<float> corePulse (M.pulse.begin(), M.pulse.begin() + L);
                for (int i = 0; i < N; ++i)
                {
                    const int rep = i / L, k = i % L;
                    int d = core[(size_t) k] + rep * (section == 5 ? 1 : -1);
                    if (section == 6) d = core[0] - (core[(size_t) k] - core[0]) - rep;
                    M.deg[(size_t) i] = d;
                    M.pulse[(size_t) i] = corePulse[(size_t) k];
                }
                break;
            }
            default: break;   // 0 = Motiv, 7 = Ursprung, 1 = Variation (über evolve)
        }
        (void) r;
    }

    // Evolution: jeder Durchlauf verändert einen Teil der Schritte – Motiv bleibt erkennbar, kehrt regelmäßig zurück
    inline void evolve (Material& M, const Slot& s, int maxStep, std::mt19937& r)
    {
        if (s.pass <= 0 || s.evolution <= 0.001f) return;
        const int sec = sectionFor (s.pass, s.evolution, s.evoDiv);
        if (sec == 0 || sec == 7) return;   // Motiv / Ursprung: unverändert
        const int changes = (int) std::lround (s.evolution * 0.35f * (float) M.deg.size() * std::min (3, s.pass));
        for (int k = 0; k < changes; ++k)
        {
            const size_t i = (size_t) irand (r, 0, (int) M.deg.size() - 1);
            if (uni (r) < 0.6f) M.deg[i] += irand (r, -std::min (2, maxStep), std::min (2, maxStep));
            else M.pulse[i] = std::clamp (M.pulse[i] + (uni (r) - 0.5f) * 0.6f, 0.0f, 1.0f);
        }
    }
}

// ---------------------------------------------------------------------------
// Einen Slot für einen Zyklus rendern. leader = Ereignisse des Slots davor (für Follow/Response/Evolution/Layer).
inline std::vector<Event> render (int rootNote, Slot s, const Intelligence& g, const Key& key,
                                  const std::vector<Event>* leader = nullptr)
{
    std::vector<Event> out;
    if (! s.on) return out;
    // globale Regler verschieben (Mitte = neutral), überschreiben aber nicht
    s.creativity = detail::clamp01 (s.creativity + (g.creativity - 0.5f));
    s.chaos      = detail::clamp01 (s.chaos + (g.chaos - 0.5f));
    s.evolution  = detail::clamp01 (s.evolution + (g.evolution - 0.5f));
    s.density    = detail::clamp01 (s.density + (g.density - 0.5f));
    const float intel = detail::clamp01 (s.intelligence + (g.intelligence - 0.7f));
    s.stepBeats = std::clamp (s.stepBeats, 1.0 / 64.0 / 4.0, 8.0);
    const int N = std::clamp ((int) std::floor (s.cycleBeats / s.stepBeats + 1e-6), 1, 1024);

    // Tonraum: Coltrane / Messiaen / Stern-Reise behalten ihre chromatische Identität, außer bei sehr hoher Intelligenz
    const int space = (chromaticType (s.type) && g.space == StrictScale && intel < 0.85f) ? (int) MotherScale : g.space;
    const auto T = detail::makeSpace (key, space);
    const int n = T.size();
    const int rootDeg = T.degree (rootNote + 12 * s.octave);
    // Chaos erlaubt größere Sprünge (bis 3x), Intelligenz hält sie zusammen
    const int baseStep = std::clamp (s.intervalRange, 1, 7) * (space == MotherScale ? 2 : 1);
    const int maxStep = std::max (1, (int) std::lround (baseStep * (1.0f + 2.0f * s.chaos * (1.0f - 0.5f * intel))));
    std::mt19937 r (s.seed * 2654435761u + (uint32_t) s.type * 97u + 13u);
    auto M = detail::build (s.type, N, s, n, r);
    // Kombi Evolution: gemeinsames Motiv – das Material des Slots davor wird weiterentwickelt
    if (s.combine == Evolution && leader && ! leader->empty())
    {
        for (int i = 0; i < N; ++i)
        {
            const double t = i * s.stepBeats;
            const Event* src = nullptr;
            for (auto& e : *leader) if (e.start <= t + 1e-6) src = &e; else break;
            if (src && ! src->notes.empty()) M.deg[(size_t) i] = T.degree (src->notes[0]) - T.degree (rootNote);
        }
    }
    const auto motifDeg = M.deg;   // Motivgedächtnis: das Ausgangsmotiv dieses Durchlaufs
    // Die Reise: Abschnitt dieses Durchlaufs (A, A', B, B', A'', C, C', A)
    const int section = sectionFor (s.pass, s.evolution, s.evoDiv);
    std::mt19937 jr (s.seed * 31337u + (uint32_t) s.pass * 7919u + 11u);
    detail::journey (M, s, section, n, jr);
    std::mt19937 er (s.seed * 40503u + (uint32_t) s.pass * 2246822519u + 5u);
    detail::evolve (M, s, std::clamp (s.intervalRange, 1, 7), er);
    // zwei Zufallsquellen: "rr" ist pro Motiv fest (Chaos 0 = jede Wiederholung gleich),
    // "cr" ändert sich jeden Durchlauf und wird nur vom Chaos benutzt
    std::mt19937 rr (s.seed * 69069u + 3u);
    std::mt19937 crr (s.seed * 69069u + (uint32_t) s.pass * 1013904223u + 3u);
    auto uni = [&] { return detail::uni (rr); };
    auto uniC = [&] { return detail::uni (crr); };

    // ---- Chaos: hörbare Veränderung von Rhythmus und Tönen ----
    if (s.chaos > 0.001f)
    {
        // Rhythmus: Betonungen tauschen/verschieben, schwache Zeiten auffüllen oder leeren
        for (int i = 1; i < N; ++i)
            if (uniC() < s.chaos * 0.45f)
            {
                const int j = detail::irand (crr, 1, N - 1);
                std::swap (M.pulse[(size_t) i], M.pulse[(size_t) j]);
            }
        if (s.chaos > 0.5f)
            for (int i = 1; i < N; ++i)
                if (uniC() < (s.chaos - 0.5f) * 0.5f) M.pulse[(size_t) i] = uniC() < 0.5f ? 0.15f : 0.9f;
    }

    // ---- Intelligenz: Akkordtöne auf schweren Zeiten, Sprünge auffangen, Motiv wiedererkennbar, Auflösung am Ende ----
    const auto chordTone = [&] (int d) { const int p = posMod (d, n); return p == 0 || p == (int) std::lround (2.0 * n / 7.0) || p == (int) std::lround (4.0 * n / 7.0); };
    int prev = rootDeg, prevMove = 0;
    for (int i = 0; i < N; ++i)
    {
        int d = rootDeg + M.deg[(size_t) i];
        const bool strong = M.pulse[(size_t) i] >= 0.85f;
        // Chaos: Überraschungen – Größe wächst mit Chaos (0 % nichts, 25 % kleine, 100 % große Sprünge)
        if (uniC() < s.chaos * 0.6f)
        {
            const int amp = 1 + (int) std::lround (s.chaos * 4.0f);
            d += detail::irand (crr, -amp, amp);
            if (s.chaos > 0.7f && ! strong && uniC() < (s.chaos - 0.7f)) d += (uniC() < 0.5f ? n : -n);   // Oktav-Sprung
        }
        // Intelligenz hoch: Motiv-Anker (Anfang jeder Gruppe) bleibt am Ausgangsmotiv -> wiedererkennbar
        if (intel > 0.5f && i % 4 == 0 && uni() < (intel - 0.5f) * 1.6f && section != 2 && section != 3)
            d = rootDeg + motifDeg[(size_t) i];
        // Akkordtöne auf schweren Zeiten
        if (strong && ! chordTone (d - rootDeg) && uni() < intel * (1.0f - g.tension))
            for (int k = 1; k <= n; ++k) { if (chordTone (d - k - rootDeg)) { d -= k; break; } if (chordTone (d + k - rootDeg)) { d += k; break; } }
        // nach einem großen Sprung in Gegenrichtung weiter (Melodie-Führung)
        if (intel > 0.4f && std::abs (prevMove) > 3 && uni() < intel)
        {
            const int mv = d - prev;
            if ((mv > 0) == (prevMove > 0) && mv != 0) d = prev - (prevMove > 0 ? 1 : -1) * std::min (2, std::abs (mv));
        }
        // Intelligenz niedrig: freiere Bewegung
        if (intel < 0.3f && uni() < (0.3f - intel) * 1.5f) d += detail::irand (rr, -2, 2);
        while (d - prev > maxStep * 2) d -= n;                                                // Intervall-Bereich
        while (prev - d > maxStep * 2) d += n;
        prevMove = d - prev;
        M.deg[(size_t) i] = d;
        prev = d;
    }
    // Auflösung: letzte betonte Note des Durchlaufs zum Grundton/Akkordton (Spannung -> Lösung)
    if (intel > 0.45f && N > 1)
    {
        int last = N - 1;
        while (last > 0 && M.pulse[(size_t) last] < 0.6f) --last;
        if (uni() < intel)
        {
            int& d = M.deg[(size_t) last];
            const int rel = posMod (d - rootDeg, n);
            if (rel != 0) d += (rel <= n / 2 ? -rel : n - rel);
        }
    }

    auto toNote = [&] (int d, int stepIndex)
    {
        int x = T.note (d);
        // Hybrid: leichte Zeiten dürfen chromatische Nachbartöne (Halbton zum nächsten Ton) spielen
        if (g.space == Hybrid && s.output != Rhythm && M.pulse[(size_t) stepIndex] < 0.6f && stepIndex + 1 < N && uni() < 0.25f)
        {
            const int nx = T.note (M.deg[(size_t) stepIndex + 1]);
            x = nx + (x > nx ? 1 : -1);
        }
        return std::clamp (x, 0, 127);
    };

    const double phaseShift = std::fmod ((double) s.phase, 1.0) * s.cycleBeats;
    for (int i = 0; i < N; ++i)
    {
        const float p = M.pulse[(size_t) i];
        // Dichte: starke Pulse fast immer, schwache nach Regler
        const float chance = (p >= 0.85f && s.density > 0.3f) ? 1.0f : std::clamp (s.density * (0.4f + 0.9f * p), 0.0f, 1.0f);
        const bool sound = i == 0 || uni() < chance;
        if (! sound || (i > 0 && uni() >= s.prob)) continue;
        Event e;
        e.start = i * s.stepBeats;
        if (s.swing > 0.0f && (i % 2) == 1) e.start += s.swing * s.stepBeats;
        e.length = std::max (0.02, s.stepBeats * std::clamp ((double) s.gate, 0.05, 1.0));
        e.vel = std::clamp (s.velocity * (0.75f + 0.25f * p), 0.05f, 1.0f);
        switch (s.output)
        {
            case Melody:   e.notes = { toNote (M.deg[(size_t) i], i) }; break;
            case Arpeggio:
            {
                const auto& c = M.chord[(size_t) i].empty() ? std::vector<int> { M.deg[(size_t) i] - rootDeg } : M.chord[(size_t) i];
                const int k = (int) c.size();
                const int idx = (i / 1) % (2 * std::max (1, k - 1));
                const int pick = idx < k ? idx : 2 * (k - 1) - idx;
                e.notes = { toNote (rootDeg + c[(size_t) std::clamp (pick, 0, k - 1)] + ((i / (2 * k)) % 2) * n, i) };
                break;
            }
            case Rhythm:
            {
                // Tonhöhe bleibt; starke Pulse: Grundton, sonst Oktave/Quinte je nach Struktur – Pulse als Akzent und Roll
                const int alt = M.deg[(size_t) i] - rootDeg;
                const int d = p >= 0.85f ? rootDeg : rootDeg + (alt > 0 ? n : (alt < 0 ? (int) std::lround (4.0 * n / 7.0) - n : 0));
                e.notes = { toNote (d, i) };
                e.vel = std::clamp (s.velocity * (0.55f + 0.45f * p), 0.05f, 1.0f);
                e.length = std::max (0.02, s.stepBeats * std::clamp ((double) s.gate * (0.5 + p), 0.05, 1.0));
                break;
            }
            default:   // Harmony: Akkord aus der Struktur, nur auf betonten Schritten neu
            {
                if (p < 0.85f && i > 0) continue;
                std::vector<int> c = M.chord[(size_t) i];
                if (c.empty()) c = { 0, 2, 4 };
                for (int x : c) { const int nn = toNote (rootDeg + x, i); if (std::find (e.notes.begin(), e.notes.end(), nn) == e.notes.end()) e.notes.push_back (nn); }
                // bis zur nächsten Betonung halten
                int j = i + 1;
                while (j < N && M.pulse[(size_t) j] < 0.85f) ++j;
                e.length = std::max (0.02, (j - i) * s.stepBeats * std::clamp ((double) s.gate + 0.3, 0.1, 1.0));
                break;
            }
        }
        if (s.humanize > 0.0f)
        {
            e.start += (uni() - 0.5f) * s.humanize * 0.04;            // bis ± 20 ms bei 175 BPM
            e.vel = std::clamp (e.vel * (1.0f + (uni() - 0.5f) * 0.25f * s.humanize), 0.05f, 1.0f);
        }
        e.start = std::fmod (std::max (0.0, e.start + s.offsetBeats + phaseShift), s.cycleBeats);
        out.push_back (e);
    }

    // Kombi: Follow (Tonhöhe folgt dem Slot davor, eine Terz/Quinte darüber), Response (spielt in dessen Pausen), Layer (eigene Oktave)
    if (leader && ! leader->empty() && (s.combine == Follow || s.combine == Response || s.combine == Layer))
    {
        auto leaderAt = [&] (double t) -> const Event* { const Event* f = nullptr; for (auto& e : *leader) { if (e.start <= t + 1e-6) f = &e; else break; } return f; };
        std::vector<Event> res;
        for (auto e : out)
        {
            const Event* l = leaderAt (e.start);
            if (s.combine == Follow && l && ! l->notes.empty())
            {
                const int above = s.creativity < 0.5f ? (int) std::lround (2.0 * n / 7.0) : (int) std::lround (4.0 * n / 7.0);
                for (auto& x : e.notes) x = std::clamp (T.note (T.degree (l->notes[0]) + above) + 12 * s.octave, 0, 127);
            }
            if (s.combine == Response && l && e.start < l->start + l->length - 1e-6) continue;   // nur in den Pausen antworten
            if (s.combine == Layer && l && ! l->notes.empty())
                for (auto& x : e.notes)
                {
                    // mindestens eine Oktave Abstand zum Leader – nach oben, und wenn dort kein Platz ist, nach unten
                    const int lead = l->notes[0];
                    if (std::abs (x - lead) >= 12) continue;
                    int up = x; while (up - lead < 12) up += 12;
                    if (up <= 127) { x = up; continue; }
                    int dn = x; while (lead - dn < 12) dn -= 12;
                    x = std::max (0, dn);
                }
            res.push_back (e);
        }
        out = res;
    }

    std::stable_sort (out.begin(), out.end(), [] (const Event& a, const Event& b) { return a.start < b.start; });
    // keine doppelten / überlappenden gleichen Töne
    for (size_t i = 0; i < out.size(); ++i)
        for (size_t j = i + 1; j < out.size() && out[j].start < out[i].start + out[i].length; ++j)
            for (int x : out[j].notes)
                if (std::find (out[i].notes.begin(), out[i].notes.end(), x) != out[i].notes.end())
                    out[i].length = std::max (0.0, out[j].start - out[i].start);
    out.erase (std::remove_if (out.begin(), out.end(), [] (const Event& e) { return e.length < 0.01 || e.notes.empty(); }), out.end());
    return out;
}

// Alle Slots rendern (Reihenfolge = Slot-Nummer, damit Follow/Response auf den Slot davor hören können). Solo/Mute beachten.
inline std::vector<std::vector<Event>> renderAll (int rootNote, std::vector<Slot> slots, const std::vector<bool>& mute,
                                                  const std::vector<bool>& solo, const Intelligence& g, const Key& key)
{
    std::vector<std::vector<Event>> res (slots.size());
    const bool anySolo = std::find (solo.begin(), solo.end(), true) != solo.end();
    std::vector<Event> prevEvents;
    for (size_t i = 0; i < slots.size(); ++i)
    {
        const bool leaderOk = i > 0 && slots[i].combine != Independent;
        auto ev = render (rootNote, slots[i], g, key, leaderOk ? &prevEvents : nullptr);
        if (slots[i].on) prevEvents = ev;   // der nächste Slot hört auf diesen (auch wenn er stumm ist)
        const bool audible = slots[i].on && ! (i < mute.size() && mute[i]) && (! anySolo || (i < solo.size() && solo[i]));
        if (audible) res[i] = ev;
    }
    return res;
}
} // namespace psy::gen
