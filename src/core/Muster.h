#pragma once
#include <array>
#include <cstdint>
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
enum class Muster { Klassisch = 0, Stern, Torus, Helix, Coltrane, Messiaen, Reise, KosmosReise, Geometrie };

inline const std::vector<const char*>& musterNames()
{
    static const std::vector<const char*> n = { "Klassisch (gehaltene Töne)", "Stern", "Torus", "Helix (endlos)", "Coltrane-Dreieck", "Messiaen-Modus", "Stern-Reise (eine Taste = ganze Geschichte)",
                                                "Kosmos-Reise (alle Muster wandern endlos)", "Geometrie (Formen & Mathematik)" };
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

// ---------------- Skalen-Modus: wie die Mutter-Skala mit deiner Skala zusammenlebt ----------------
//  Strict    – die Struktur pur, kein Ton wird verändert.
//  Constrain – Strukturtöne in deiner Skala bleiben, fremde fallen weg (nie verschoben).
//              Grundton und das prägende Intervall (erster Schritt) bleiben immer.
//  Hybrid    – fremde Strukturtöne bleiben als Akzent auf der leichten Zählzeit,
//              davor steht jeweils der nächste Skalenton auf der schweren.
enum class ScaleMode { Strict = 0, Constrain, Hybrid };

inline const std::vector<const char*>& scaleModeNames()
{
    static const std::vector<const char*> n = { "Strict Mother Scale", "Constrain to Selected Scale", "Hybrid (Struktur-Akzente)" };
    return n;
}

inline std::vector<int> applyScaleMode (const std::vector<int>& raw, const Key& key, int mode, const std::vector<int>& protect)
{
    std::vector<int> out;
    auto add = [&] (int n) { if (n >= 0 && n <= 127 && (out.empty() || out.back() != n)) out.push_back (n); };
    if (mode == (int) ScaleMode::Strict) { for (int n : raw) add (n); return out; }
    auto isProt = [&] (int n) { return std::find (protect.begin(), protect.end(), n) != protect.end(); };
    for (int n : raw)
    {
        if (key.isInScale (n) || isProt (n)) { add (n); continue; }
        if (mode == (int) ScaleMode::Hybrid)
        {
            if (out.size() % 2 == 0) add (snapToKey (n, key, true));   // schwere Zählzeit: der nächste Skalenton
            if (out.size() % 2 == 1) add (n);                           // leichte Zählzeit: der Strukturton als Akzent
        }
    }
    // zu wenig übrig: mit dem nächsten Skalenton eines weggefallenen Strukturtons auffüllen
    std::vector<int> distinct = out;
    std::sort (distinct.begin(), distinct.end());
    distinct.erase (std::unique (distinct.begin(), distinct.end()), distinct.end());
    if (distinct.size() < 2)
        for (int n : raw)
        {
            const int m = snapToKey (n, key, true);
            if (std::find (out.begin(), out.end(), m) == out.end()) { out.push_back (m); break; }
        }
    return out;
}

struct MusterSettings
{
    Muster muster = Muster::Stern;
    int ray = 5;            // 0..7 (Intervall)
    bool positivePole = true;
    int scaleMode = 0;      // ScaleMode
    int octaves = 1;        // 1..4
    int messiaen = 1;
};

// Tonfolge für den Arp: beginnt auf rootNote (gespielte Taste)
inline std::vector<int> musterSequence (int rootNote, const MusterSettings& s, const Key& key)
{
    std::vector<int> out;
    const int dir = s.positivePole ? 1 : -1;
    const int oct = std::clamp (s.octaves, 1, 4);
    std::vector<int> protect { rootNote };   // Grundton bleibt immer
    auto push = [&] (int n)
    {
        if (n >= 0 && n <= 127 && (out.empty() || out.back() != n)) out.push_back (n);
    };
    switch (s.muster)
    {
        case Muster::Stern:
        {
            // Intervall-Zyklus, in den Tonraum von "oct" Oktaven gefaltet (bleibt bei der Taste)
            const int iv = std::clamp (s.ray, 0, 7);
            const int len = cycleLength (iv);
            protect.push_back (rootNote + (dir > 0 ? iv : -iv));   // das prägende Intervall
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
            protect.push_back (rootNote + dir * m[0]);
            int n = rootNote;
            for (int o = 0; o < oct; ++o)
                for (int step : m) { push (n); n += dir * step; }
            push (n);
            break;
        }
        default: push (rootNote); break;
    }
    if (s.muster == Muster::Helix) return out;   // läuft ohnehin auf deiner Tonleiter
    return applyScaleMode (out, key, s.scaleMode, protect);
}

// ---------------- Akkorde ----------------
// Akkord der Folge. kind: 0 Dur/Moll (minor), 1 vermindert, 2 übermäßig, 3 sus2, 4 sus4, 5 Quinte, 6 Quarten, 7 Oktave
// ext: 0 keine, 1 kleine Septime, 2 add9, 3 große Septime · len: 0 = Standard, 1 = ½ Takt, 2 = 1, 3 = 2, 4 = 4 Takte
// bass: -1 = Grundton, sonst Tonklasse (Orgelpunkt) · locked: von RANDOM/MUTATE geschützt
struct Chord
{
    int root = 0; bool minor = false;
    int kind = 0, ext = 0, len = 0; bool locked = false; int bass = -1;
    bool rest = false;   // Pause (leerer Platzhalter): spielt nichts, hat nur eine Länge
    // eigene Töne (Piano Roll, „von Hand“): nNotes > 0 -> genau diese MIDI-Noten statt des Voicings (pack() speichert sie nicht)
    std::array<int8_t, 8> notes {}; int nNotes = 0;
    // kompakt speichern (alte Projekte: nur root*2+minor -> gleiches Ergebnis)
    int pack() const
    {
        return posMod (root, 12) * 2 + (minor ? 1 : 0) + (std::clamp (kind, 0, 7) << 5) + (std::clamp (ext, 0, 3) << 8)
               + (std::clamp (len, 0, 7) << 10) + ((locked ? 1 : 0) << 13) + ((bass < 0 ? 0 : posMod (bass, 12) + 1) << 14)
               + ((rest ? 1 : 0) << 19);
    }
    static Chord unpack (int v)
    {
        Chord c;
        c.root = (v & 31) / 2; c.minor = (v & 1) == 1;
        c.kind = (v >> 5) & 7; c.ext = (v >> 8) & 3; c.len = (v >> 10) & 7; c.locked = ((v >> 13) & 1) == 1;
        const int b = (v >> 14) & 31; c.bass = b == 0 ? -1 : b - 1;
        c.rest = ((v >> 19) & 1) == 1;
        return c;
    }
    bool sameHarmony (const Chord& o) const { return root == o.root && minor == o.minor && kind == o.kind && ext == o.ext && rest == o.rest; }
    bool isRest() const { return rest; }
};

// Intervalle über dem Grundton
inline std::vector<int> chordIntervals (const Chord& c)
{
    std::vector<int> iv;
    switch (c.kind)
    {
        case 1:  iv = { 0, 3, 6 }; break;
        case 2:  iv = { 0, 4, 8 }; break;
        case 3:  iv = { 0, 2, 7 }; break;
        case 4:  iv = { 0, 5, 7 }; break;
        case 5:  iv = { 0, 7, 12 }; break;       // Quinte (Power)
        case 6:  iv = { 0, 5, 10 }; break;       // Quarten-Akkord
        case 7:  iv = { 0, 12 }; break;          // Oktave
        default: iv = { 0, c.minor ? 3 : 4, 7 }; break;
    }
    if (c.ext == 1) iv.push_back (10);
    if (c.ext == 2) iv.push_back (14);
    if (c.ext == 3) iv.push_back (11);
    return iv;
}

inline std::vector<int> chordNotes (const Chord& c, int baseNote)
{
    // Grundton in die Oktave von baseNote (z. B. C3 = 60) legen
    const int r = baseNote + posMod (c.root - baseNote, 12);
    std::vector<int> out;
    for (int i : chordIntervals (c)) out.push_back (r + i);
    return out;
}

inline std::string chordName (const Chord& c)
{
    if (c.rest) return "Pause";
    static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    std::string n = names[posMod (c.root, 12)];
    switch (c.kind)
    {
        case 1: n += "\xc2\xb0"; break;          // °
        case 2: n += "+"; break;
        case 3: n += "sus2"; break;
        case 4: n += "sus4"; break;
        case 5: n += "5"; break;
        case 6: n += "q"; break;
        case 7: n += "(8)"; break;
        default: if (c.minor) n += "m"; break;
    }
    if (c.ext == 1) n += "7";
    if (c.ext == 2) n += "add9";
    if (c.ext == 3) n += "maj7";
    if (c.bass >= 0 && posMod (c.bass - c.root, 12) != 0) n += std::string ("/") + names[posMod (c.bass, 12)];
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
