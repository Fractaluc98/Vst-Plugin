#pragma once
// GEOMETRIE-STERN („The Secret Pattern of Music“, Methode nach Áureo Puerta Carreño) – reine Mathematik, ohne JUCE.
//
// Konstruktion (aus dem Video nachvollzogen, eigene Herleitung, siehe docs/GEOMETRY-ENGINE.md):
//  - Sechseck-Raster (Spitzen links/rechts, „flat-top“), axiale Koordinaten (q, r), y nach unten.
//  - Die chromatische Tonleiter wird Ton für Ton aufgewickelt („always rising“). Umlauf k (1..24) ist der Umriss
//    eines sechszackigen Sterns: 12 Ecken k·d[e] (e = 0..11, im Wechsel innere Ecke / Zacke), zwischen zwei Ecken
//    k Schritte. Umlauf k hat also 12·k Zellen; 24 Umläufe = 12·300 = 3600 Zellen (jeder Ton 300-mal).
//  - Zelle von Umlauf k, Kante e, Position j (0..k-1):  p = k·d[e] + j·(d[e+1] - d[e]),  Ton = (e·k + j) mod 12.
//  - Folgerung (geprüft in tests/stargeometry_test.cpp): Auf dem Strahl vom Zentrum in Richtung d[e] steigt der Ton
//    pro Umlauf um genau e Halbtöne -> die 12 „Mutter-Sequenzen“: 0 Unisono, 1 chromatisch, 2 Ganzton, 3 vermindert,
//    4 übermäßig, 5 Quarten, 6 Tritonus, 7 Quinten, 8..11 die abwärts gerichteten Gegenstücke.
//  - Spiegelung an der senkrechten Achse (Unisono–Tritonus) bildet Ton x auf -x ab (Umkehrung um C):
//    Quinten <-> Quarten, Dur-Dreiklang <-> Moll-Dreiklang.
//  - Alle Ecken von Umlauf 12 und 24 sind C -> die 19 Kreise der Blume des Lebens (Radius = 12 Umläufe) haben ihre
//    Mittelpunkte auf C.
// Alles ganzzahlig und deterministisch (gleich auf Windows und Mac). Keine Speicheranforderung in den Abfragen.
#include <array>
#include <cstdint>
#include <cmath>
#include <vector>

namespace psy::stargeo
{
constexpr int kTurns = 24;                 // Umläufe wie im Video
constexpr int kCells = 12 * kTurns * (kTurns + 1) / 2;   // 3600 (ohne Zentrum)
constexpr int kFlowerRadius = 12;          // Radius der Blume in Umläufen

struct Hex { int q = 0, r = 0; };
inline bool operator== (Hex a, Hex b) { return a.q == b.q && a.r == b.r; }
inline Hex operator+ (Hex a, Hex b) { return { a.q + b.q, a.r + b.r }; }
inline Hex operator- (Hex a, Hex b) { return { a.q - b.q, a.r - b.r }; }
inline Hex operator* (int k, Hex a) { return { k * a.q, k * a.r }; }

// Die 12 Richtungen ab „unten“ gegen den Uhrzeigersinn in 30°-Schritten (gerade e = Nachbar, ungerade e = Zacke).
inline Hex dir (int e)
{
    static const Hex d[12] = { { 0, 1 }, { 1, 1 }, { 1, 0 }, { 2, -1 }, { 1, -1 }, { 1, -2 },
                               { 0, -1 }, { -1, -1 }, { -1, 0 }, { -2, 1 }, { -1, 1 }, { -1, 2 } };
    return d[((e % 12) + 12) % 12];
}

// Bildschirm-Position (Zellgröße 1 = Abstand Mitte–Ecke), y nach unten
inline void toXY (Hex p, double& x, double& y)
{
    x = 1.5 * p.q;
    y = std::sqrt (3.0) * (p.r + 0.5 * p.q);
}

// Zelle unter einem Punkt (Umkehrung von toXY mit Rundung auf die nächste Sechseck-Mitte)
inline Hex fromXY (double x, double y)
{
    const double qf = x / 1.5;
    const double rf = y / std::sqrt (3.0) - 0.5 * qf;
    // Würfel-Rundung
    double cx = qf, cz = rf, cy = -cx - cz;
    double rx = std::round (cx), ry = std::round (cy), rz = std::round (cz);
    const double dx = std::abs (rx - cx), dy = std::abs (ry - cy), dz = std::abs (rz - cz);
    if (dx > dy && dx > dz) rx = -ry - rz;
    else if (dy <= dz) rz = -rx - ry;
    return { (int) rx, (int) rz };
}

struct Cell
{
    bool valid = false;   // innerhalb der 24 Umläufe (oder Zentrum)
    bool centre = false;  // Zentrum: kein Ton der Wicklung; hier als C (0) geführt
    int turn = 0, edge = 0, offset = 0;
    int pc = 0;           // Tonklasse 0..11 (0 = C), vor Transposition
    int order = -1;       // Platz in der Wicklung 0..3599 (Zentrum -1)
};

inline Cell locate (Hex p, int maxTurns = kTurns)
{
    Cell c;
    if (p.q == 0 && p.r == 0) { c.valid = true; c.centre = true; return c; }
    for (int e = 0; e < 12; ++e)
    {
        // p = a·d[e] + b·d[e+1]; die Determinante ist immer ±1 (Nachbar-Dreieck) -> ganzzahlig eindeutig
        const Hex u = dir (e), v = dir (e + 1);
        const int det = u.q * v.r - u.r * v.q;
        const int a = (p.q * v.r - p.r * v.q) * det;   // det = ±1 -> 1/det = det
        const int b = (u.q * p.r - u.r * p.q) * det;
        if (a >= 1 && b >= 0)
        {
            const int k = a + b;
            if (k > maxTurns) return c;
            c.valid = true; c.turn = k; c.edge = e; c.offset = b;
            c.pc = (e * k + b) % 12;
            c.order = 12 * k * (k - 1) / 2 + e * k + b;
            return c;
        }
    }
    return c;
}

inline int pcAt (Hex p) { return locate (p).pc; }

// Spiegelung an der senkrechten Achse durch das Zentrum
inline Hex mirror (Hex p) { return { -p.q, p.r + p.q }; }
inline int mirrorDir (int e) { return (12 - (e % 12)) % 12; }

// Drehung um 60° (Sechseck-Symmetrie) – n Schritte gegen den Uhrzeigersinn
inline Hex rotate60 (Hex p, int n)
{
    n = ((n % 6) + 6) % 6;
    for (int i = 0; i < n; ++i)
    {
        // axial -> Würfel (x=q, z=r, y=-q-r); 60° gegen den Uhrzeigersinn: (x,y,z) -> (-y,-z,-x)
        p = { p.q + p.r, -p.q };
    }
    return p;
}

// Nennschritt der Richtung als Intervall mit Vorzeichen (aufwärts 0..6, abwärts -5..-1)
inline int nominalStep (int e) { e = ((e % 12) + 12) % 12; return e <= 6 ? e : e - 12; }

inline const char* dirName (int e)
{
    static const char* n[12] = { "Unisono", "Chromatisch \xE2\x86\x91", "Ganzton \xE2\x86\x91", "Vermindert \xE2\x86\x91",
                                 "\xC3\x9C" "berm\xC3\xA4" "\xC3\x9F" "ig \xE2\x86\x91", "Quarten", "Tritonus", "Quinten",
                                 "\xC3\x9C" "berm\xC3\xA4" "\xC3\x9F" "ig \xE2\x86\x93", "Vermindert \xE2\x86\x93",
                                 "Ganzton \xE2\x86\x93", "Chromatisch \xE2\x86\x93" };
    return n[((e % 12) + 12) % 12];
}

// Eine gerade Linie lesen: Start + i·d[e], i = 0..steps-1, nur solange innerhalb des Sterns.
// Liefert die Anzahl gelesener Zellen (Ausgabe in festen Arrays).
inline int readLine (Hex start, int e, int steps, Hex* cells, int* pcs, int maxOut)
{
    int n = 0;
    for (int i = 0; i < steps && n < maxOut; ++i)
    {
        const Hex p = start + i * dir (e);
        const auto c = locate (p);
        if (! c.valid) break;
        cells[n] = p; pcs[n] = c.pc; ++n;
    }
    return n;
}

// Tonklassen -> Tonhöhen: erster Ton nahe der Mitte des Bereichs, dann je Schritt das Intervall, das dem Nennschritt
// der Richtung am nächsten liegt; Oktav-Faltung an den Bereichsgrenzen (Tonklassen sind zyklisch).
inline void toPitches (const int* pcs, int n, int e, int root, int lo, int hi, int* out)
{
    if (n <= 0) return;
    if (hi - lo < 12) hi = lo + 12;
    const int mid = (lo + hi) / 2;
    int p = mid - 6 + ((((pcs[0] + root) - (mid - 6)) % 12) + 12) % 12;
    out[0] = p;
    const int nom = nominalStep (e);
    for (int i = 1; i < n; ++i)
    {
        const int d = (((pcs[i] - pcs[i - 1]) % 12) + 12) % 12;
        const int s = std::abs (d - nom) <= std::abs (d - 12 - nom) ? d : d - 12;
        p += s;
        while (p > hi) p -= 12;
        while (p < lo) p += 12;
        out[i] = p;
    }
}

// Dreiklänge auf den Strahlen (ab Zentrum): Dur auf dem Quinten-Strahl (e=7): Zellen i, i+1, i+4;
// Moll auf dem Quarten-Strahl (e=5): Zellen i-1, i, i+3. Grundton x (relativ zum Startton).
inline void majorTriadCells (int x, Hex out[3])
{
    const int i = ((7 * x) % 12 + 12) % 12;          // 7·7 ≡ 1 (mod 12)
    out[0] = i * dir (7); out[1] = (i + 4) * dir (7); out[2] = (i + 1) * dir (7);
}
inline void minorTriadCells (int x, Hex out[3])
{
    int i = ((5 * x) % 12 + 12) % 12;                // 5·5 ≡ 1 (mod 12)
    if (i == 0) i = 12;
    out[0] = i * dir (5); out[1] = (i + 3) * dir (5); out[2] = (i - 1) * dir (5);
}

// Mittelpunkte der 19 Kreise der Blume des Lebens (alle auf C): Zentrum, 6 × Radius, 6 × 2·Radius, 6 × Zacken-Richtung
inline std::array<Hex, 19> flowerCentres (int radius = kFlowerRadius)
{
    std::array<Hex, 19> c {};
    int n = 0;
    c[(size_t) n++] = { 0, 0 };
    for (int e = 0; e < 12; e += 2) c[(size_t) n++] = radius * dir (e);
    for (int e = 0; e < 12; e += 2) c[(size_t) n++] = (2 * radius) * dir (e);
    for (int e = 1; e < 12; e += 2) c[(size_t) n++] = radius * dir (e);
    return c;
}

// ---------------------------------------------------------------- Komponieren (GUI-Thread)
enum Combine { Sequential = 0, Together, Interleaved, NumCombine };
enum Rhythm  { Straight = 0, Rolling, Dotted, NumRhythm };

struct Line { Hex start; int dir = 7; };

struct Settings
{
    int root = 0;          // Startton (Tonklasse, transponiert alle Beschriftungen)
    int steps = 12;        // Töne je Linie
    double stepBeats = 0.25;
    double gate = 0.6;
    int lo = 48, hi = 72;  // Tonbereich (MIDI)
    int combine = Sequential;
    int rhythm = Straight;
    bool mirror = false;
};

struct Note { double start = 0.0, len = 0.25; int pitch = 60; float vel = 0.8f; int line = 0; };

struct Result { std::vector<Note> notes; double lengthBeats = 0.0; };

inline Result compose (const std::vector<Line>& linesIn, const Settings& s)
{
    Result res;
    const int steps = std::max (1, std::min (48, s.steps));
    std::vector<std::vector<int>> mel;
    for (auto ln : linesIn)
    {
        if (s.mirror) { ln.start = mirror (ln.start); ln.dir = mirrorDir (ln.dir); }
        Hex cells[48]; int pcs[48]; int pit[48];
        const int n = readLine (ln.start, ln.dir, steps, cells, pcs, 48);
        toPitches (pcs, n, ln.dir, s.root, s.lo, s.hi, pit);
        mel.emplace_back (pit, pit + n);
    }
    if (mel.empty()) return res;
    // Rhythmus: Liste der Schlag-Positionen, an denen ein Ton beginnt
    auto slotBeat = [&] (int slot)
    {
        if (s.rhythm == Rolling)   // Psy-Rollen: K-B-B-B – die Eins jedes Schlags bleibt frei (Platz für die Kick)
            return ((slot / 3) * 4 + 1 + slot % 3) * s.stepBeats;
        if (s.rhythm == Dotted)    // punktiert: 3+3+2
        {
            static const int pos[3] = { 0, 3, 6 };
            return ((slot / 3) * 8 + pos[slot % 3]) * s.stepBeats;
        }
        return slot * s.stepBeats;
    };
    auto slotLen = [&] (int slot)
    {
        if (s.rhythm == Dotted) return (slot % 3 == 2 ? 2 : 3) * s.stepBeats;
        return s.stepBeats;
    };
    int slot = 0;
    auto push = [&] (int pitch, int line, int atSlot, float vel)
    {
        res.notes.push_back ({ slotBeat (atSlot), std::max (0.03, slotLen (atSlot) * s.gate), pitch, vel, line });
    };
    if (s.combine == Together)
    {
        size_t maxN = 0; for (auto& m : mel) maxN = std::max (maxN, m.size());
        for (size_t i = 0; i < maxN; ++i)
        {
            for (size_t l = 0; l < mel.size(); ++l) if (i < mel[l].size()) push (mel[l][i], (int) l, slot, i == 0 ? 0.95f : 0.8f);
            ++slot;
        }
    }
    else if (s.combine == Interleaved)
    {
        size_t maxN = 0; for (auto& m : mel) maxN = std::max (maxN, m.size());
        for (size_t i = 0; i < maxN; ++i)
            for (size_t l = 0; l < mel.size(); ++l)
                if (i < mel[l].size()) push (mel[l][i], (int) l, slot++, l == 0 ? 0.9f : 0.7f);
    }
    else
    {
        for (size_t l = 0; l < mel.size(); ++l)
            for (size_t i = 0; i < mel[l].size(); ++i) push (mel[l][i], (int) l, slot++, i == 0 ? 0.95f : 0.8f);
    }
    // Länge: auf ganze Schläge aufrunden (Schleife bleibt im Takt-Raster)
    const double end = slot > 0 ? slotBeat (slot - 1) + slotLen (slot - 1) : 1.0;
    res.lengthBeats = std::max (1.0, std::ceil (end - 1e-9));
    return res;
}

// Reproduzierbare Variation: aus einem Seed 1–3 Linien mit Startzellen (plattformgleicher Ganzzahl-Zufall)
inline std::vector<Line> variation (uint32_t seed)
{
    uint32_t x = seed * 2654435761u + 0x9E3779B9u;
    auto next = [&x] (uint32_t m) { x ^= x << 13; x ^= x >> 17; x ^= x << 5; return m == 0 ? 0u : x % m; };
    std::vector<Line> l;
    const int n = 1 + (int) next (3);
    const Hex start = (int) next (4) * dir ((int) next (12));
    for (int i = 0; i < n; ++i)
    {
        int e = (int) next (12);
        for (auto& o : l) if (o.dir == e) e = (e + 5) % 12;
        l.push_back ({ start, e });
    }
    return l;
}
} // namespace psy::stargeo
