#pragma once
// AKKORD-BEWERTUNG (Grundlage für den Akkord-Ausbau, docs/AKKORDE-AUSBAU.md).
// Reine Mathematik, ohne Zustand und ohne JUCE: Wie gut passt ein Akkord zwischen Vorgänger und Nachfolger?
// Messgrößen: gemeinsame Töne, Stimmführungs-Abstand (Halbtöne), Quintenkreis-Abstand, Funktion (T/S/D),
// Spannung (Intervallklassen), Skalen-Treue. Gewichte = die Regler Überraschung, Farbig, Mut.
// Noch von keiner Funktion des Plugins benutzt – ändert nichts am Klang.
#include "Muster.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>
#include <string>
#include <vector>

namespace psy::chordscore
{
// Tonklassen eines Akkords als 12-Bit-Maske
inline int pcMask (const Chord& c)
{
    int m = 0;
    for (int i : chordIntervals (c)) m |= 1 << posMod (c.root + i, 12);
    return m;
}
inline int popcount12 (int m) { int n = 0; for (int i = 0; i < 12; ++i) n += (m >> i) & 1; return n; }
inline std::vector<int> pcsOf (int mask) { std::vector<int> v; for (int i = 0; i < 12; ++i) if ((mask >> i) & 1) v.push_back (i); return v; }

// Gemeinsame Töne
inline int commonTones (const Chord& a, const Chord& b) { return popcount12 (pcMask (a) & pcMask (b)); }

// Kürzester Weg zwischen zwei Tonklassen (0..6 Halbtöne)
inline int pcDist (int a, int b) { const int d = posMod (a - b, 12); return std::min (d, 12 - d); }

// Stimmführungs-Abstand: kleinste Summe der Halbtonbewegungen, wenn jede Stimme von a zu einem Ton von b geht.
// Ungleiche Tonzahl: Stimmen dürfen sich teilen bzw. zusammenlaufen (kleinste Wege von beiden Seiten).
inline int voiceLeading (const Chord& a, const Chord& b)
{
    auto pa = pcsOf (pcMask (a)), pb = pcsOf (pcMask (b));
    if (pa.empty() || pb.empty()) return 0;
    if (pa.size() == pb.size() && pa.size() <= 6)
    {
        int best = 1 << 30;
        std::sort (pb.begin(), pb.end());
        do
        {
            int s = 0;
            for (size_t i = 0; i < pa.size(); ++i) s += pcDist (pa[i], pb[i]);
            best = std::min (best, s);
        } while (std::next_permutation (pb.begin(), pb.end()));
        return best;
    }
    int s1 = 0, s2 = 0;
    for (int x : pa) { int m = 12; for (int y : pb) m = std::min (m, pcDist (x, y)); s1 += m; }
    for (int y : pb) { int m = 12; for (int x : pa) m = std::min (m, pcDist (x, y)); s2 += m; }
    return std::max (s1, s2);
}

// Abstand der Grundtöne im Quintenkreis (0..6)
inline int fifthsDistance (int rootA, int rootB)
{
    const int steps = posMod ((rootB - rootA) * 7, 12);   // Anzahl Quinten von A nach B
    return std::min (steps, 12 - steps);
}

// Spannung 0..1 aus den Intervallklassen aller Tonpaare (kleine Sekunde und Tritonus am stärksten)
inline float tension (const Chord& c)
{
    static const float w[7] = { 0.0f, 1.0f, 0.45f, 0.1f, 0.1f, 0.0f, 0.8f };   // Intervallklasse 0..6
    const auto p = pcsOf (pcMask (c));
    if (p.size() < 2) return 0.0f;
    float s = 0.0f; int n = 0;
    for (size_t i = 0; i < p.size(); ++i)
        for (size_t j = i + 1; j < p.size(); ++j) { s += w[pcDist (p[i], p[j])]; ++n; }
    return std::clamp (s / (float) n * 1.6f, 0.0f, 1.0f);
}

// Anteil der Akkordtöne in der Skala (scaleMask: 12-Bit-Maske der Skalen-Tonklassen)
inline float scaleFit (const Chord& c, int scaleMask)
{
    const int m = pcMask (c);
    const int n = popcount12 (m);
    return n == 0 ? 1.0f : (float) popcount12 (m & scaleMask) / (float) n;
}

// Funktion relativ zur Tonika: 0 Tonika, 1 Subdominante, 2 Dominante, 3 andere (chromatisch)
enum Function { Tonic = 0, Subdominant, Dominant, Other };
inline Function function (const Chord& c, int tonic)
{
    switch (posMod (c.root - tonic, 12))
    {
        case 0: case 4: case 9: case 3: case 8: return Tonic;          // I, iii, vi (auch Moll: i, bIII, bVI)
        case 5: case 2: case 10:            return Subdominant;    // IV, ii, bVII
        case 7: case 11: case 1:            return Dominant;       // V, vii°, bII (phrygisch)
        default:                            return Other;
    }
}

// Gewichte = die Regler der Akkordfolge (je 0..1)
struct Weights
{
    float surprise = 0.5f;   // Überraschung: belohnt Abstand im Quintenkreis und Funktionswechsel
    float colour   = 0.2f;   // Farbig: belohnt Erweiterungen und Töne außerhalb der Skala
    float courage  = 0.2f;   // Mut: erlaubt mehr Spannung und weitere Stimmbewegung
};

// Warum ein Akkord passt – für die spätere Anzeige („2 gemeinsame Töne · Stimmführung 3 HT“)
struct Reason { int common = 0, leading = 0, fifths = 0; float fit = 1.0f, tension = 0.0f; Function func = Other; };

struct Candidate { Chord chord; float score = 0.0f; Reason why; };

// Bewertung eines Kandidaten zwischen prev und next (hasPrev/hasNext = ob es die Nachbarn gibt)
inline Candidate rate (const Chord& cand, const Chord* prev, const Chord* next, int scaleMask, int tonic, const Weights& w)
{
    Candidate out; out.chord = cand;
    auto& r = out.why;
    r.fit = scaleFit (cand, scaleMask);
    r.tension = tension (cand);
    r.func = function (cand, tonic);
    float s = 0.0f;
    int neighbours = 0;
    for (const Chord* nb : { prev, next })
    {
        if (nb == nullptr) continue;
        ++neighbours;
        const int ct = commonTones (cand, *nb), vl = voiceLeading (cand, *nb), fd = fifthsDistance (nb->root, cand.root);
        r.common += ct; r.leading += vl; r.fifths = std::max (r.fifths, fd);
        const float smooth = 1.0f - w.courage * 0.7f;                         // wenig Mut = weiche Stimmführung wichtig
        s += smooth * (0.35f * (float) ct - 0.12f * (float) vl);
        s += w.surprise * (0.25f * (float) fd - (fd == 0 ? 0.8f : 0.0f));     // Überraschung: weiter weg im Quintenkreis
        if (function (*nb, tonic) != r.func) s += 0.3f * (0.5f + w.surprise); // Funktionswechsel bringt Bewegung
    }
    if (neighbours == 0) s += r.func == Tonic ? 0.5f : 0.0f;
    // Funktions-Fluss T -> S -> D -> T (Kadenz) wird belohnt, mit viel Überraschung weniger
    auto forward = [] (Function a, Function b) { return (a == Tonic && b == Subdominant) || (a == Subdominant && b == Dominant) || (a == Dominant && b == Tonic); };
    const float flow = 0.9f * (1.0f - 0.5f * w.surprise);
    if (prev != nullptr && forward (function (*prev, tonic), r.func)) s += flow;
    if (next != nullptr && forward (r.func, function (*next, tonic))) s += flow;
    s += (r.fit - 1.0f) * (5.0f - 4.6f * w.colour);                          // fremde Töne nur mit „Farbig“
    s += w.colour * (cand.ext != 0 ? 0.5f : 0.0f);
    s += (1.0f - w.colour) * ((cand.kind == 0 ? 0.5f : 0.0f) - (cand.ext != 0 ? 0.3f : 0.0f));   // wenig Farbe = klare Dreiklänge
    s -= r.tension * (1.2f - w.courage);                                      // Spannung nur mit „Mut“
    out.score = s;
    return out;
}

// Alle Ersatz-Akkorde für die Stelle zwischen prev und next, beste zuerst.
// Kandidaten: 12 Grundtöne × Dur/Moll/vermindert/sus2/sus4 × ohne/7/add9/maj7. Der aktuelle Akkord ist ausgeschlossen.
inline std::vector<Candidate> alternatives (const Chord* prev, const Chord& current, const Chord* next,
                                            int scaleMask, int tonic, const Weights& w, size_t maxCount = 12)
{
    std::vector<Candidate> all;
    for (int root = 0; root < 12; ++root)
        for (int k = 0; k < 6; ++k)
            for (int ext = 0; ext < 4; ++ext)
            {
                Chord c; c.root = root;
                c.minor = k == 1; c.kind = k <= 1 ? 0 : (k == 2 ? 1 : (k == 3 ? 3 : (k == 4 ? 4 : 0)));
                if (k == 5) continue;
                c.ext = ext; c.len = current.len;
                if (c.sameHarmony (current)) continue;
                all.push_back (rate (c, prev, next, scaleMask, tonic, w));
            }
    std::stable_sort (all.begin(), all.end(), [] (const Candidate& a, const Candidate& b) { return a.score > b.score; });
    if (all.size() > maxCount) all.resize (maxCount);
    return all;
}

// Zufall mit Begründung: wählt gewichtet unter den besten Kandidaten (gleicher Seed = gleiches Ergebnis).
// spread 0 = immer der beste, 1 = breit verteilt
inline size_t pick (const std::vector<Candidate>& c, uint32_t seed, float spread)
{
    if (c.empty() || spread <= 0.001f) return 0;
    std::mt19937 rng (seed);
    const float t = 0.05f + 2.0f * std::clamp (spread, 0.0f, 1.0f);
    std::vector<double> wts;
    for (auto& x : c) wts.push_back (std::exp ((x.score - c.front().score) / t));
    std::discrete_distribution<size_t> d (wts.begin(), wts.end());
    return d (rng);
}

// ---------------------------------------------------------------- Folge erklären (Roadmap #24)
// Stufe relativ zur Tonart als römische Zahl (Moll klein, vermindert mit °), z. B. „i“, „bVII“, „V“.
inline std::string roman (const Chord& c, int tonic)
{
    static const char* up[12] = { "I", "bII", "II", "bIII", "III", "IV", "#IV", "V", "bVI", "VI", "bVII", "VII" };
    static const char* lo[12] = { "i", "bii", "ii", "biii", "iii", "iv", "#iv", "v", "bvi", "vi", "bvii", "vii" };
    const int d = posMod (c.root - tonic, 12);
    std::string r = (c.minor || c.kind == 1) ? lo[d] : up[d];
    if (c.kind == 1) r += "°";
    return r;
}
inline const char* functionName (Function f)
{
    static const char* n[] = { "Tonika", "Subdominante", "Dominante", "chromatisch" };
    return n[(int) f];
}

struct Explanation
{
    std::vector<std::string> lines;   // eine Zeile je Akkord, dann Zusammenfassung
    int avgLeading10 = 0;             // mittlere Stimmführung ×10 (Halbtöne) über alle Übergänge inkl. Schleife
    int avgCommon10 = 0;              // mittlere gemeinsame Töne ×10
    bool hasDominant = false, cadenceToTonic = false;
    int outOfKey = 0;                 // Akkorde mit leitfremden Tönen
};

inline Explanation explain (const std::vector<Chord>& prog, int scaleMask, int tonic)
{
    Explanation e;
    const int n = (int) prog.size();
    if (n == 0) return e;
    int sumL = 0, sumC = 0, transitions = 0;
    for (int i = 0; i < n; ++i)
    {
        const auto& c = prog[(size_t) i];
        const auto f = function (c, tonic);
        const bool fits = scaleFit (c, scaleMask) > 0.999f;
        e.hasDominant |= f == Dominant;
        e.outOfKey += fits ? 0 : 1;
        std::string line = std::to_string (i + 1) + ". " + chordName (c) + "  " + roman (c, tonic) + "  " + functionName (f);
        if (! fits) line += "  (leitfremd)";
        if (n > 1)
        {
            const auto& nx = prog[(size_t) ((i + 1) % n)];
            const int ct = commonTones (c, nx), vl = voiceLeading (c, nx);
            sumL += vl; sumC += ct; ++transitions;
            line += "  -> " + std::to_string (ct) + " gem. Töne, " + std::to_string (vl) + " HT";
            if (f == Dominant && function (nx, tonic) == Tonic && posMod (nx.root - tonic, 12) == 0) e.cadenceToTonic = true;
        }
        e.lines.push_back (line);
    }
    if (transitions > 0) { e.avgLeading10 = (sumL * 10 + transitions / 2) / transitions; e.avgCommon10 = (sumC * 10 + transitions / 2) / transitions; }
    std::string sum = "Stimmführung im Mittel " + std::to_string (e.avgLeading10 / 10) + "," + std::to_string (e.avgLeading10 % 10)
                      + " HT, " + std::to_string (e.avgCommon10 / 10) + "," + std::to_string (e.avgCommon10 % 10) + " gemeinsame Töne";
    e.lines.push_back (sum);
    if (e.cadenceToTonic) e.lines.push_back ("Kadenz: Dominante löst zur Tonika auf");
    else if (! e.hasDominant) e.lines.push_back ("Ohne Dominante: schwebend, modal (typisch für Trance/Deep)");
    else e.lines.push_back ("Dominante vorhanden, löst aber nicht direkt zur Tonika auf");
    if (e.outOfKey > 0) e.lines.push_back (std::to_string (e.outOfKey) + " Akkord(e) mit leitfremden Tönen (Farbe/Spannung)");
    return e;
}
}
