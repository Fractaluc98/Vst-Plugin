#pragma once
// Tonleiter-Logik, Tasten-Mapping, Akkorde und Arp-Reihenfolge – reines C++.
#include "Scales.h"
#include <algorithm>
#include <cstdlib>
#include <random>
#include <vector>

namespace psy
{

inline int floorDiv (int a, int b) { return (a >= 0) ? a / b : -((-a + b - 1) / b); }
inline int posMod (int a, int b)   { int m = a % b; return m < 0 ? m + b : m; }

// Tonart = Grundton (0..11) + Skala. Stufe 0 = Grundton in MIDI-Oktave 0 (Note = root).
struct Key
{
    int root = 6;      // F#
    int scale = 0;     // Index in allScales()

    const std::vector<int>& steps() const
    {
        const auto& s = allScales();
        return s[(size_t) std::clamp (scale, 0, (int) s.size() - 1)].steps;
    }
    int size() const { return (int) steps().size(); }

    // Stufe (beliebig, auch negativ) -> MIDI-Note
    int degreeToNote (int degree) const
    {
        const int n = size();
        return root + 12 * floorDiv (degree, n) + steps()[(size_t) posMod (degree, n)];
    }

    // Nächstgelegene Skalen-Stufe zu einer MIDI-Note (bei Gleichstand: nach unten)
    int nearestDegree (int note) const
    {
        const int n = size();
        int guess = floorDiv (note - root, 12) * n;
        int best = guess, bestDist = 1000;
        for (int d = guess - n; d <= guess + 2 * n; ++d)
        {
            const int dist = std::abs (degreeToNote (d) - note);
            if (dist < bestDist) { bestDist = dist; best = d; }
        }
        return best;
    }

    bool isInScale (int note) const
    {
        const int pc = posMod (note - root, 12);
        for (int s : steps()) if (s == pc) return true;
        return false;
    }
};

// ---------- Tasten-Mapping ----------
enum class KeyMapMode { Off = 0, Snap, WhiteKeys };

inline bool isWhiteKey (int note)
{
    switch (posMod (note, 12)) { case 1: case 3: case 6: case 8: case 10: return false; default: return true; }
}

inline int whiteKeyIndex (int note) // fortlaufender Index aller weißen Tasten
{
    static const int idx[12] = { 0, 0, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6 };
    return floorDiv (note, 12) * 7 + idx[posMod (note, 12)];
}

// Liefert die Skalen-Stufe für eine gespielte Taste, oder false wenn die Taste stumm bleiben soll.
inline bool mapKeyToDegree (const Key& key, KeyMapMode mode, int inNote, int& outDegree)
{
    switch (mode)
    {
        case KeyMapMode::Off:   // für Akkord/Pattern trotzdem die nächste Stufe nehmen
        case KeyMapMode::Snap:
            outDegree = key.nearestDegree (inNote);
            return true;
        case KeyMapMode::WhiteKeys:
        {
            if (! isWhiteKey (inNote)) return false;
            // C3 (MIDI 60) = Grundton in Oktave 3, danach jede weiße Taste = nächste Skalen-Stufe
            outDegree = (whiteKeyIndex (inNote) - whiteKeyIndex (60)) + 5 * key.size();
            return true;
        }
    }
    return false;
}

// ---------- Akkorde ----------
enum class ChordType { Triad = 0, Seventh, Sus2, Sus4, Add9, Ninth, Power, Octave, Sixth, Eleventh };

inline const std::vector<const char*>& chordTypeNames()
{
    static const std::vector<const char*> n = { "Dreiklang", "Septakkord", "Sus2", "Sus4", "Add9",
                                                "Nonenakkord", "Power (1-5-8)", "Oktaven", "Sext", "Undezime" };
    return n;
}

// Stufen relativ zum Akkord-Grundton (in Skalen-Stufen -> immer tonleitereigen)
inline std::vector<int> chordDegrees (ChordType t, int scaleSize)
{
    const int n = scaleSize;
    switch (t)
    {
        case ChordType::Triad:    return { 0, 2, 4 };
        case ChordType::Seventh:  return { 0, 2, 4, 6 };
        case ChordType::Sus2:     return { 0, 1, 4 };
        case ChordType::Sus4:     return { 0, 3, 4 };
        case ChordType::Add9:     return { 0, 2, 4, n + 1 };
        case ChordType::Ninth:    return { 0, 2, 4, 6, n + 1 };
        case ChordType::Power:    return { 0, 4, n };
        case ChordType::Octave:   return { 0, n };
        case ChordType::Sixth:    return { 0, 2, 4, 5 };
        case ChordType::Eleventh: return { 0, 2, 4, 6, n + 3 };
    }
    return { 0 };
}

struct ChordSettings
{
    ChordType type = ChordType::Triad;
    int inversion = 0;   // 0..3
    bool spread = false; // offene Lage
    bool addBass = false;// Grundton eine Oktave tiefer dazu
};

inline std::vector<int> buildChord (const Key& key, int rootDegree, const ChordSettings& cs)
{
    std::vector<int> notes;
    for (int d : chordDegrees (cs.type, key.size()))
        notes.push_back (key.degreeToNote (rootDegree + d));

    std::sort (notes.begin(), notes.end());
    const int inv = std::clamp (cs.inversion, 0, (int) notes.size() - 1);
    for (int i = 0; i < inv; ++i) notes[(size_t) i] += 12;
    std::sort (notes.begin(), notes.end());

    if (cs.spread && notes.size() >= 3)
    {
        notes[1] += 12; // zweite Stimme eine Oktave hoch -> offene Lage
        std::sort (notes.begin(), notes.end());
    }
    if (cs.addBass)
        notes.insert (notes.begin(), key.degreeToNote (rootDegree) - 12);

    notes.erase (std::remove_if (notes.begin(), notes.end(), [] (int n) { return n < 0 || n > 127; }), notes.end());
    notes.erase (std::unique (notes.begin(), notes.end()), notes.end());
    return notes;
}

// ---------- Arpeggiator-Reihenfolge ----------
// neue Modi immer hinten anhängen (gespeicherte Projekte)
enum class ArpMode { Up = 0, Down, UpDown, DownUp, Random, AsPlayed, Converge, PingPongOct,
                     Mirror, Inversion, Fractal, Fibonacci, Spiral, Pendulum, Euclid, Probability };

inline const std::vector<const char*>& arpModeNames()
{
    static const std::vector<const char*> n = { "Hoch", "Runter", "Hoch-Runter", "Runter-Hoch",
                                                "Zufall", "Wie gespielt", "Zusammenlaufend", "Oktav-Pingpong",
                                                "Spiegel", "Umkehrung", "Fraktal", "Fibonacci", "Spirale", "Pendel", "Euklid", "Wahrscheinlichkeit" };
    return n;
}

// notesInOrder: Noten in Anschlag-Reihenfolge (für "Wie gespielt")
// -1 in der Folge = Pause (Euklid, Wahrscheinlichkeit)
inline std::vector<int> buildArpSequence (const std::vector<int>& notesInOrder, ArpMode mode, int octaves, uint32_t seed = 1)
{
    std::vector<int> base = notesInOrder;
    if (base.empty()) return {};
    octaves = std::clamp (octaves, 1, 4);

    std::vector<int> sorted = base;
    std::sort (sorted.begin(), sorted.end());
    sorted.erase (std::unique (sorted.begin(), sorted.end()), sorted.end());

    auto expand = [octaves] (const std::vector<int>& v)
    {
        std::vector<int> out;
        for (int o = 0; o < octaves; ++o)
            for (int n : v) if (n + 12 * o <= 127) out.push_back (n + 12 * o);
        return out;
    };

    std::vector<int> up = expand (sorted);
    std::vector<int> seq;

    switch (mode)
    {
        case ArpMode::Up:       seq = up; break;
        case ArpMode::Down:     seq.assign (up.rbegin(), up.rend()); break;
        case ArpMode::UpDown:
            seq = up;
            for (int i = (int) up.size() - 2; i >= 1; --i) seq.push_back (up[(size_t) i]);
            break;
        case ArpMode::DownUp:
            seq.assign (up.rbegin(), up.rend());
            for (int i = 1; i < (int) up.size() - 1; ++i) seq.push_back (up[(size_t) i]);
            break;
        case ArpMode::Random:   seq = up; break; // Zufall wird beim Abspielen gezogen
        case ArpMode::AsPlayed: seq = expand (base); break;
        case ArpMode::Converge:
        {
            int lo = 0, hi = (int) up.size() - 1;
            while (lo <= hi)
            {
                seq.push_back (up[(size_t) lo++]);
                if (lo <= hi) seq.push_back (up[(size_t) hi--]);
            }
            break;
        }
        case ArpMode::PingPongOct:
            for (int n : up) { seq.push_back (n); if (n + 12 <= 127) seq.push_back (n + 12); }
            break;
        case ArpMode::Mirror:
        {
            // hinauf, dann am tiefsten Ton gespiegelt hinunter
            seq = up;
            const int low = up.front();
            for (size_t i = 1; i < up.size(); ++i) { const int m = 2 * low - up[i]; if (m >= 0) seq.push_back (m); }
            break;
        }
        case ArpMode::Inversion:
        {
            // wie gespielt, dann jede Bewegung umgekehrt (Achse = erster Ton)
            const auto played = expand (base);
            seq = played;
            const int axis = played.front();
            for (size_t i = 1; i < played.size(); ++i) { const int m = 2 * axis - played[i]; if (m >= 0 && m <= 127) seq.push_back (m); }
            break;
        }
        case ArpMode::Fractal:
        {
            // selbstähnlich (Lineal-Folge 0 1 0 2 0 1 0 3 …): der tiefe Ton kehrt immer wieder
            const int k = (int) up.size();
            for (int i = 1; i <= 2 * k + 4 && i <= 32; ++i)
            {
                int z = 0, v = i;
                while (v % 2 == 0) { v /= 2; ++z; }
                seq.push_back (up[(size_t) std::min (z, k - 1)]);
            }
            break;
        }
        case ArpMode::Fibonacci:
        {
            const int k = (int) up.size();
            int a = 1, b = 1;
            for (int i = 0; i < std::max (8, 2 * k); ++i) { seq.push_back (up[(size_t) (a % k)]); const int c = (a + b) % 1000; a = b; b = c; }
            break;
        }
        case ArpMode::Spiral:
        {
            // 0 1 · 0 1 2 · 0 1 2 3 … – jede Runde ein Ton weiter nach oben
            const int k = (int) up.size();
            for (int r = 2; r <= k; ++r) for (int i = 0; i < r; ++i) seq.push_back (up[(size_t) i]);
            if (k < 2) seq = up;
            break;
        }
        case ArpMode::Pendulum:
        {
            // von der Mitte nach außen schwingen
            const int k = (int) up.size(), c = k / 2;
            seq.push_back (up[(size_t) c]);
            for (int d = 1; d <= k; ++d)
            {
                if (c + d < k) seq.push_back (up[(size_t) (c + d)]);
                if (c - d >= 0) seq.push_back (up[(size_t) (c - d)]);
            }
            break;
        }
        case ArpMode::Euclid:
        {
            // Töne gleichmäßig auf ein Raster verteilt, dazwischen Pausen
            const int k = (int) up.size();
            const int slots = std::max (k + 2, (k * 3 + 1) / 2);
            int ni = 0;
            for (int i = 0; i < slots; ++i)
                seq.push_back (((i * k) % slots) < k ? up[(size_t) (ni++ % k)] : -1);
            break;
        }
        case ArpMode::Probability:
        {
            // jede Runde andere Töne: ~70 % spielen, Rest Pause (der erste Ton immer)
            std::mt19937 r (seed);
            for (int rep = 0; rep < 2; ++rep)
                for (size_t i = 0; i < up.size(); ++i)
                    seq.push_back ((i == 0 && rep == 0) || (r() % 100) < 70 ? up[i] : -1);
            break;
        }
    }
    if (seq.empty()) seq = up;
    return seq;
}

} // namespace psy
