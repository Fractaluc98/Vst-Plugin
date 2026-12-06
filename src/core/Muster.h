#pragma once
// Geometrische Muster der Musik – Kern für die Seite ARP & AKKORDE.
//
//  STERN:    die chromatische Skala als 12 Strahlen. Ein "Mutter-Muster" ist ein Intervall-Zyklus:
//            Unisono 0, Chromatisch 1, Ganzton 2, Vermindert 3, Übermäßig 4, Quarten 5, Tritonus 6, Quinten 7.
//            Pol + läuft aufwärts, Pol − ist das Spiegelbild (abwärts) – Quarten aufwärts = Quinten abwärts.
//  TORUS:    Stern + Spiegel verbunden. Der Weg läuft über das Tonnetz (Quinten × Terzen) – jeder Schritt ein
//            Dreiklang, Nachbar-Dreiklänge teilen zwei Töne (L/R-Kette). Man hört den Ring "atmen".
//  HELIX:    Tonleiter-Spirale, die immer weiter steigt (bzw. fällt) und sich jede Oktave neu windet.
//  COLTRANE: drei Tonzentren im Abstand großer Terzen (Dreieck im Kreis), je mit ihrem Dreiklang.
//  MESSIAEN: symmetrische Modi (Ganzton, Halbton-Ganzton, 2-1-1).
//
//  AKKORDE:  Quintenkreis (+ Pol = Dur, − Pol = Moll), Tonnetz, Neo-Riemann P / L / R, Terz-"DNA" (♯/♭).
#include "Theory.h"
#include <algorithm>
#include <numeric>
#include <string>
#include <vector>

namespace psy
{
enum class Muster { Klassisch = 0, Stern, Torus, Helix, Coltrane, Messiaen, Reise };

inline const std::vector<const char*>& musterNames()
{
    static const std::vector<const char*> n = { "Klassisch (gehaltene Töne)", "Stern", "Torus", "Helix (endlos)", "Coltrane-Dreieck", "Messiaen-Modus", "Stern-Reise (eine Taste = ganze Geschichte)" };
    return n;
}

// Die 8 Strahlen des Sterns (Intervall in Halbtönen)
inline const std::vector<const char*>& rayNames()
{
    static const std::vector<const char*> n = { "Unisono", "Chromatisch", "Ganztöne", "Vermindert", "Übermäßig", "Quarten", "Tritonus", "Quinten" };
    return n;
}

inline const std::vector<const char*>& messiaenNames()
{
    static const std::vector<const char*> n = { "Modus 1 – Ganzton", "Modus 2 – Halbton/Ganzton", "Modus 3 – 2·1·1" };
    return n;
}

inline int cycleLength (int interval)
{
    interval = posMod (interval, 12);
    return interval == 0 ? 1 : 12 / std::gcd (12, interval);
}

// Ton in die Skala einrasten (wenn gewünscht)
inline int snapToKey (int note, const Key& key, bool snap)
{
    return snap ? key.degreeToNote (key.nearestDegree (note)) : note;
}

struct MusterSettings
{
    Muster muster = Muster::Stern;
    int ray = 5;            // 0..7 (Intervall)
    bool positivePole = true;
    bool snap = false;      // in die Skala einrasten
    int octaves = 1;        // 1..4
    int messiaen = 1;
};

// Tonfolge für den Arp: beginnt auf rootNote (gespielte Taste)
inline std::vector<int> musterSequence (int rootNote, const MusterSettings& s, const Key& key)
{
    std::vector<int> out;
    const int dir = s.positivePole ? 1 : -1;
    const int oct = std::clamp (s.octaves, 1, 4);
    auto push = [&] (int n)
    {
        n = snapToKey (n, key, s.snap);
        if (n >= 0 && n <= 127 && (out.empty() || out.back() != n)) out.push_back (n);
    };
    switch (s.muster)
    {
        case Muster::Stern:
        {
            // Intervall-Zyklus, in den Tonraum von "oct" Oktaven gefaltet (bleibt bei der Taste)
            const int iv = std::clamp (s.ray, 0, 7);
            const int len = cycleLength (iv);
            for (int o = 0; o < oct; ++o)
                for (int i = 0; i < std::max (len, iv == 0 ? 2 : 1); ++i)
                {
                    const int pc = posMod (dir * iv * i, 12);
                    push (rootNote + (dir > 0 ? pc : pc - 12) + dir * 12 * o);
                }
            break;
        }
        case Muster::Torus:
        {
            // L/R-Kette über das Tonnetz: Dur -> (R) Moll -> (L) Dur ... jeder Dreiklang teilt zwei Töne mit dem nächsten
            int root = rootNote, minor = s.positivePole ? 0 : 1;
            const int steps = 4 + 4 * oct;
            for (int k = 0; k < steps; ++k)
            {
                const int third = minor ? 3 : 4;
                push (root); push (root + third); push (root + 7);
                // nächster Dreiklang: abwechselnd R und L (bleibt nah, wandert um den Ring)
                if (! minor) { if (k % 2 == 0) { root -= 3; } else { root += 4; } }    // R: C -> a,  L: C -> e
                else         { if (k % 2 == 0) { root += 3; } else { root -= 4; } }
                if (k % 2 == 0) minor = 1 - minor; else minor = 1 - minor;
                while (root > rootNote + 9) root -= 12;
                while (root < rootNote - 5) root += 12;
            }
            break;
        }
        case Muster::Helix:
        {
            // Tonleiter-Spirale über alle Oktaven (endlos: der Arp läuft im Kreis weiter)
            const int startDeg = key.nearestDegree (rootNote);
            const int n = key.size();
            for (int i = 0; i < n * oct + 1; ++i)
                push (key.degreeToNote (startDeg + dir * i));
            break;
        }
        case Muster::Coltrane:
        {
            // drei Tonzentren im Abstand großer Terzen, jedes mit Dur-Dreiklang (bzw. Moll beim − Pol)
            const int third = s.positivePole ? 4 : 3;
            for (int o = 0; o < oct; ++o)
                for (int c = 0; c < 3; ++c)
                {
                    const int r = rootNote + dir * 4 * c + 12 * o * dir;
                    push (r); push (r + third); push (r + 7);
                }
            break;
        }
        case Muster::Messiaen:
        {
            static const std::vector<std::vector<int>> modes { { 2, 2, 2, 2, 2, 2 }, { 1, 2, 1, 2, 1, 2, 1, 2 }, { 2, 1, 1, 2, 1, 1, 2, 1, 1 } };
            const auto& m = modes[(size_t) std::clamp (s.messiaen, 0, 2)];
            int n = rootNote;
            for (int o = 0; o < oct; ++o)
                for (int step : m) { push (n); n += dir * step; }
            push (n);
            break;
        }
        default: push (rootNote); break;
    }
    return out;
}

// ---------------- Akkorde ----------------
struct Chord { int root = 0; bool minor = false; };   // root = Tonklasse 0..11

inline std::vector<int> chordNotes (const Chord& c, int baseNote)
{
    // Grundton in die Oktave von baseNote (z. B. C3 = 60) legen
    const int r = baseNote + posMod (c.root - baseNote, 12);
    return { r, r + (c.minor ? 3 : 4), r + 7 };
}

inline std::string chordName (const Chord& c)
{
    static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    std::string n = names[posMod (c.root, 12)];
    if (c.minor) { n[0] = (char) std::tolower ((unsigned char) n[0]); n += "m"; }
    return n;
}

// Neo-Riemann: es bewegt sich immer nur ein Ton
inline Chord applyPLR (Chord c, char op)
{
    switch (op)
    {
        case 'P': c.minor = ! c.minor; break;                                   // C <-> c
        case 'R': c.root = posMod (c.root + (c.minor ? 3 : -3), 12); c.minor = ! c.minor; break;   // C <-> a
        case 'L': c.root = posMod (c.root + (c.minor ? -4 : 4), 12); c.minor = ! c.minor; break;   // C <-> e
        default: break;
    }
    return c;
}

// Quintenkreis: Position 0..11 -> Tonklasse (C G D A E B F# C# G# D# A# F)
inline int fifthsPos (int i) { return posMod (i * 7, 12); }

// Terz-DNA: Anzahl Vorzeichen der Dur-Tonart (positiv = Kreuze, negativ = Bes)
inline int keySignature (int rootPc, bool minor)
{
    int pc = minor ? posMod (rootPc + 3, 12) : posMod (rootPc, 12);   // Moll -> parallele Dur-Tonart
    static const int sig[12] = { 0, -5, 2, -3, 4, -1, 6, 1, -4, 3, -2, 5 };   // C Db D Eb E F F# G Ab A Bb B
    return sig[pc];
}

// Kette aus Terzen (abwechselnd groß/klein) – die "DNA"
inline std::vector<int> thirdChain (int rootPc, int length)
{
    std::vector<int> out { posMod (rootPc, 12) };
    for (int i = 1; i < length; ++i) out.push_back (posMod (out.back() + (i % 2 ? 4 : 3), 12));
    return out;
}
} // namespace psy
