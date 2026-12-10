#pragma once
// MELODIE-IDEEN (Melody Engine 2.0, Melodie-Seite „IDEEN“) – ohne JUCE, deterministisch (Seed), nur GUI-Thread.
// Erzeugt zu einer Akkordfolge eine Melodie-Idee mit musikalischer Form statt Zufallsnoten:
//   Takt 1: Motiv (Rhythmus + Kontur)  ·  Takt 2: Sequenz des Motivs  ·  Takt 3: Motiv wieder  ·  Takt 4: Antwort, Schluss auf dem Grundton-Dreiklang
// (für längere Folgen wiederholt sich die Form je 4 Takte mit Varianten).
// Harmonie: betonte Zählzeiten auf Akkordtönen (Spannung erlaubt mehr Durchgangstöne), unbetonte Töne in der Skala.
// Stil: Gehalten (lange Töne) · Melodisch (Achtel/Viertel) · Rhythmisch (Sechzehntel, Synkopen).
#include "Muster.h"
#include "Theory.h"
#include "ChordScore.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>
#include <vector>

namespace psy::ideas
{
enum Style { Sustained = 0, Melodic, Rhythmic, NumStyles };
inline const std::vector<const char*>& styleNames()
{
    static const std::vector<const char*> n = { "Gehalten (lange Töne)", "Melodisch (Achtel & Viertel)", "Rhythmisch (Sechzehntel, Synkopen)" };
    return n;
}

struct Settings
{
    int style = Melodic;
    float tension = 0.3f;   // 0 = betont nur Akkordtöne … 1 = viele Durchgangs-/Spannungstöne
    int centre = 72;        // Mitte der Lage (MIDI)
    int range = 9;          // halber Tonumfang um die Mitte (Halbtöne)
    uint32_t seed = 1;
};

struct Note { double start = 0.0, len = 0.5; int pitch = 72; float vel = 0.8f; };
struct Idea { std::vector<Note> notes; double lengthBeats = 16.0; uint32_t seed = 1; int style = Melodic; };

namespace detail
{
    // Rhythmus-Vorlagen für einen Takt (4 Schläge). Negative Werte = Pause.
    inline const std::vector<std::vector<double>>& rhythms (int style)
    {
        static const std::vector<std::vector<double>> sustained {
            { 2.0, 2.0 }, { 3.0, 1.0 }, { 1.5, 2.5 }, { 1.0, 3.0 }, { 2.5, 1.5 }, { -1.0, 3.0 }, { 2.0, 1.0, 1.0 } };
        static const std::vector<std::vector<double>> melodic {
            { 1.0, 0.5, 0.5, 1.0, 1.0 }, { 0.5, 0.5, 1.0, 0.5, 0.5, 1.0 }, { 1.5, 0.5, 1.0, 1.0 }, { 0.5, 1.0, 0.5, 2.0 },
            { 1.0, 1.0, 0.5, 0.5, 1.0 }, { -0.5, 0.5, 1.0, 0.5, 1.5 }, { 0.75, 0.75, 0.5, 2.0 } };
        static const std::vector<std::vector<double>> rhythmic {
            { 0.75, 0.75, 0.5, 0.75, 0.75, 0.5 }, { 0.5, 0.25, 0.25, 0.5, 0.5, 0.25, 0.25, 0.5, 1.0 }, { -0.5, 0.5, 0.25, 0.25, 0.5, -0.5, 0.5, 1.0 },
            { 0.25, 0.25, 0.5, 0.25, 0.25, 0.5, 0.75, 0.75, 0.5 }, { 0.5, 0.5, 0.25, 0.75, 0.5, 0.5, 1.0 }, { 0.75, 0.25, 0.5, 0.5, 0.75, 0.25, 1.0 } };
        return style == Sustained ? sustained : (style == Rhythmic ? rhythmic : melodic);
    }
    // nächster Ton (MIDI) mit einer Tonklasse aus der Maske, nahe an „near“
    inline int nearestWithMask (int near, int mask)
    {
        int best = near, bd = 99;
        for (int p = near - 12; p <= near + 12; ++p)
            if (p >= 0 && p <= 127 && ((mask >> posMod (p, 12)) & 1) != 0 && std::abs (p - near) < bd) { bd = std::abs (p - near); best = p; }
        return best;
    }
    // Ton in die Lage falten (Oktaven), ohne die Tonklasse zu ändern
    inline int fold (int p, int lo, int hi) { while (p < lo) p += 12; while (p > hi) p -= 12; return p; }
}

// Akkord an einem Zeitpunkt (Folge als Schleife)
inline int chordIndexAt (const std::vector<double>& lens, double beat)
{
    double total = 0.0; for (double l : lens) total += l;
    if (lens.empty() || total <= 0.0) return -1;
    double t = std::fmod (beat, total), acc = 0.0;
    for (size_t i = 0; i < lens.size(); ++i) { acc += lens[i]; if (t < acc - 1e-9) return (int) i; }
    return (int) lens.size() - 1;
}

inline Idea generate (const std::vector<Chord>& chords, const std::vector<double>& lensIn, const Key& key, const Settings& s)
{
    Idea idea; idea.seed = s.seed; idea.style = std::clamp (s.style, 0, (int) NumStyles - 1);
    std::mt19937 rng (s.seed * 2654435761u + 0x51ed27u);
    auto uni = [&] { return (float) (rng() % 100000u) / 100000.0f; };

    std::vector<Chord> prog = chords;
    std::vector<double> lens = lensIn;
    if (prog.empty()) { Chord c; c.root = key.root; c.minor = ! key.isInScale (key.root + 4); prog.push_back (c); lens = { 16.0 }; }
    lens.resize (prog.size(), 4.0);
    double total = 0.0; for (double l : lens) total += l;
    // Länge: ganze Takte, mindestens 4, höchstens 16 Takte (bei kurzen Folgen 4 Takte durch Wiederholung)
    const double bars = std::clamp (std::ceil (std::max (16.0, total) / 4.0), 4.0, 16.0);
    idea.lengthBeats = bars * 4.0;

    const auto& rs = detail::rhythms (idea.style);
    const auto rA = rs[rng() % rs.size()];
    auto rB = rs[rng() % rs.size()];
    // Kontur des Motivs in Skalenstufen (kleine Schritte, ein Sprung)
    std::vector<int> contour;
    {
        int d = 0;
        const int leapAt = (int) (rng() % std::max<size_t> (1, rA.size()));
        for (size_t i = 0; i < rA.size() + 2; ++i)
        {
            contour.push_back (d);
            int step = (int) (rng() % 3) - 1;                      // -1, 0, +1
            if ((int) i == leapAt) step = (rng() % 2 ? 3 : -2);    // ein Sprung (Terz/Quarte)
            if (step == 0 && uni() < 0.6f) step = (d > 0 ? -1 : 1);
            d = std::clamp (d + step, -4, 5);
        }
    }
    const int seqStep = (rng() % 2) ? 1 : -1;                     // Sequenz einen Ton höher oder tiefer
    const int tonicMask = (1 << posMod (key.degreeToNote (0), 12)) | (1 << posMod (key.degreeToNote (2), 12)) | (1 << posMod (key.degreeToNote (4), 12));
    const int lo = s.centre - s.range, hi = s.centre + s.range;
    const int anchorDeg = key.nearestDegree (s.centre);

    int prevPitch = -1;
    for (int bar = 0; bar < (int) bars; ++bar)
    {
        const int formBar = bar % 4;                               // 0 Motiv · 1 Sequenz · 2 Motiv · 3 Antwort
        const bool lastBar = bar == (int) bars - 1;
        const auto& rhythm = (formBar == 3) ? rB : rA;
        int degShift = 0;
        if (formBar == 1) degShift = seqStep;
        if (formBar == 2 && bar >= 4) degShift = (bar / 4) % 2 ? 2 : 0;   // spätere Durchläufe leicht versetzt
        double t = bar * 4.0;
        for (size_t i = 0; i < rhythm.size(); ++i)
        {
            const double dur = std::abs (rhythm[i]);
            const bool rest = rhythm[i] < 0.0;
            const double at = t;
            t += dur;
            if (rest) continue;
            const double inBar = at - bar * 4.0;
            int deg = anchorDeg + contour[i % contour.size()] + degShift;
            if (formBar == 3) deg = anchorDeg - contour[i % contour.size()] + seqStep;   // Antwort: Gegenbewegung
            int pitch = detail::fold (key.degreeToNote (deg), lo, hi);
            const int ci = chordIndexAt (lens, at);
            const int cmask = ci >= 0 ? chordscore::pcMask (prog[(size_t) ci]) : tonicMask;
            const bool isStrong = std::abs (inBar - std::round (inBar)) < 1e-6;   // auf einem Schlag
            const bool downbeat = std::abs (inBar) < 1e-6 || std::abs (inBar - 2.0) < 1e-6;
            // Harmonie: betonte Töne auf Akkordtöne (Spannung lässt einige Durchgangstöne stehen)
            if (downbeat || (isStrong && uni() >= s.tension * 0.6f))
                pitch = detail::nearestWithMask (pitch, cmask);
            else if (! key.isInScale (pitch))
                pitch = key.degreeToNote (key.nearestDegree (pitch));
            // große Sprünge glätten (über eine Sexte nur bei Spannung)
            if (prevPitch >= 0 && std::abs (pitch - prevPitch) > (s.tension > 0.6f ? 9 : 7)) pitch += pitch > prevPitch ? -12 : 12;
            pitch = detail::fold (pitch, lo - 3, hi + 3);
            Note n;
            n.start = at;
            n.len = std::max (0.1, dur * (idea.style == Sustained ? 0.95 : 0.85));
            n.pitch = pitch;
            n.vel = downbeat ? 0.95f : (isStrong ? 0.82f : 0.68f);
            idea.notes.push_back (n);
            prevPitch = pitch;
        }
        // Antwort-Takt am Ende einer Form oder am Schluss: letzter Ton ruhig auf dem Grundton-Dreiklang
        if ((formBar == 3 || lastBar) && ! idea.notes.empty())
        {
            auto& last = idea.notes.back();
            last.pitch = detail::nearestWithMask (last.pitch, lastBar ? tonicMask : (tonicMask | chordscore::pcMask (prog[(size_t) std::max (0, chordIndexAt (lens, last.start))])));
            last.len = std::max (last.len, std::min (2.0, (bar + 1) * 4.0 - last.start));
        }
    }
    return idea;
}

// Vier unterschiedliche Ideen (Seeds seed, seed+1, …); gleiche Rhythmen hintereinander werden übersprungen
inline std::vector<Idea> generateSet (const std::vector<Chord>& chords, const std::vector<double>& lens, const Key& key, Settings s, int count = 4)
{
    std::vector<Idea> out;
    uint32_t seed = s.seed;
    for (int tries = 0; (int) out.size() < count && tries < count * 6; ++tries, ++seed)
    {
        s.seed = seed;
        auto idea = generate (chords, lens, key, s);
        bool dup = false;
        for (auto& o : out)
            if (o.notes.size() == idea.notes.size())
            {
                bool same = true;
                for (size_t i = 0; same && i < o.notes.size(); ++i) same = o.notes[i].pitch == idea.notes[i].pitch && std::abs (o.notes[i].start - idea.notes[i].start) < 1e-9;
                dup |= same;
            }
        if (! dup) out.push_back (std::move (idea));
    }
    return out;
}

// Variieren: gleicher Rhythmus, einzelne Töne zu Nachbarn in der Skala, betonte Töne bleiben auf Akkordtönen; Schluss bleibt
inline Idea vary (const Idea& in, const std::vector<Chord>& chords, const std::vector<double>& lens, const Key& key, float amount, uint32_t seed)
{
    Idea v = in;
    std::mt19937 rng (seed * 2246822519u + 77u);
    auto uni = [&] { return (float) (rng() % 100000u) / 100000.0f; };
    for (size_t i = 0; i + 1 < v.notes.size(); ++i)
    {
        if (uni() > amount) continue;
        auto& n = v.notes[i];
        const int d = key.nearestDegree (n.pitch) + ((rng() % 2) ? 1 : -1) * (1 + (int) (rng() % 2));
        int p = key.degreeToNote (d);
        while (p - n.pitch > 7) p -= 12;
        while (n.pitch - p > 7) p += 12;
        const double inBar = n.start - 4.0 * std::floor (n.start / 4.0);
        if (std::abs (inBar - std::round (inBar)) < 1e-6 && ! chords.empty())
        {
            const int ci = chordIndexAt (lens, n.start);
            if (ci >= 0) p = detail::nearestWithMask (p, chordscore::pcMask (chords[(size_t) ci]));
        }
        n.pitch = std::clamp (p, 0, 127);
    }
    v.seed = seed;
    return v;
}
}
