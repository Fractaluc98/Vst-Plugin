#pragma once
// MIDI-Import, Tonart-Erkennung, Variieren und Werks-Presets – reines C++, ohne JUCE.
#include "Pattern.h"
#include <array>
#include <map>

namespace psy
{

// Eine Note mit absoluter Zeit in Beats (Viertelnoten)
struct MelodyNote
{
    double startBeats = 0.0;
    double lengthBeats = 0.25;
    int note = 60;
    float velocity = 0.8f;
};

// ---------------------------------------------------------------------------
// Tonart-Erkennung: welche Grundton/Skala-Kombination passt am besten?
// Gewichtung nach Notenlänge. Erste/letzte Note und häufigster Ton sind Kandidaten
// für den Grundton. Bei Gleichstand gewinnt die gängigere Skala (weiter oben in der Liste).
// ---------------------------------------------------------------------------
struct KeyGuess { Key key; double coverage = 0.0; int outOfScale = 0; };

inline KeyGuess detectKey (const std::vector<MelodyNote>& notes)
{
    KeyGuess best;
    if (notes.empty()) return best;

    double weight[12] = {};
    double total = 0.0;
    for (auto& n : notes)
    {
        const double w = std::max (0.05, n.lengthBeats);
        weight[posMod (n.note, 12)] += w;
        total += w;
    }

    // Grundton-Bonus: tiefste Note, letzte Note, erste Note, Schwerpunkt
    double rootBonus[12] = {};
    rootBonus[posMod (notes.back().note, 12)] += 0.05;
    rootBonus[posMod (notes.front().note, 12)] += 0.07;
    int lowest = notes.front().note;
    for (auto& n : notes) lowest = std::min (lowest, n.note);
    rootBonus[posMod (lowest, 12)] += 0.06;

    const auto& scales = allScales();
    double bestScore = -1e9;
    for (int root = 0; root < 12; ++root)
        for (int s = 0; s < (int) scales.size(); ++s)
        {
            if (scales[(size_t) s].steps.size() == 12) continue;   // Chromatisch nie automatisch wählen
            Key k { root, s };
            double in = 0.0;
            for (int pc = 0; pc < 12; ++pc)
                if (k.isInScale (pc)) in += weight[pc];
            const double coverage = in / std::max (1e-9, total);
            // Strafe für "leere" Skalentöne, damit kleine Skalen (Pentatonik) bevorzugt werden, wenn sie reichen
            int unused = 0;
            for (int st : scales[(size_t) s].steps) if (weight[posMod (root + st, 12)] <= 0.0) ++unused;
            const double score = coverage * 10.0
                               + rootBonus[root]
                               + weight[root] / std::max (1e-9, total) * 0.3
                               - unused * 0.015
                               - s * 0.0008                // gängige Skalen leicht bevorzugen
                               + (s <= 1 ? 0.06 : 0.0);    // Dur/Moll bei gleichen Tönen vor Kirchentonarten
            if (score > bestScore)
            {
                bestScore = score;
                best.key = k;
                best.coverage = coverage;
            }
        }

    for (auto& n : notes) if (! best.key.isInScale (n.note)) ++best.outOfScale;
    return best;
}

// ---------------------------------------------------------------------------
// Melodie -> Pattern. Pro Step bleibt die höchste Note (= Melodie), Töne werden auf die Skala gelegt.
// baseDegree: Stufe, die Pattern-Stufe 0 entspricht (Export-Oktave).
// ---------------------------------------------------------------------------
inline Pattern melodyToPattern (std::vector<MelodyNote> notes, const Key& key, double stepBeats,
                                int baseDegree, int maxSteps, bool alignToBar = true)
{
    Pattern p;
    if (notes.empty() || stepBeats <= 0.0) { p.steps.assign (16, {}); return p; }

    std::sort (notes.begin(), notes.end(), [] (auto& a, auto& b) { return a.startBeats < b.startBeats; });
    double offset = notes.front().startBeats;
    if (alignToBar) offset = std::floor (offset / 4.0) * 4.0;   // auf Taktanfang ausrichten

    double endBeats = 0.0;
    for (auto& n : notes) endBeats = std::max (endBeats, n.startBeats + n.lengthBeats - offset);
    int len = (int) std::ceil (endBeats / stepBeats - 1e-6);
    // auf volle Takte (16 Steps bei 1/16) runden
    const int barSteps = std::max (1, (int) std::lround (4.0 / stepBeats));
    len = ((len + barSteps - 1) / barSteps) * barSteps;
    len = std::clamp (len, std::min (barSteps, maxSteps), maxSteps);

    p.steps.assign ((size_t) len, {});
    std::vector<int> stepNote ((size_t) len, -1);

    for (auto& n : notes)
    {
        const int i = (int) std::lround ((n.startBeats - offset) / stepBeats);
        if (i < 0 || i >= len) continue;
        if (stepNote[(size_t) i] >= n.note) continue;          // höchste Note gewinnt
        stepNote[(size_t) i] = n.note;
        auto& s = p.steps[(size_t) i];
        s.on = true;
        s.degree = key.nearestDegree (n.note) - baseDegree;
        s.gate = (float) std::clamp (n.lengthBeats / stepBeats, 0.1, 16.0);
        s.velocity = std::clamp (n.velocity, 0.05f, 1.0f);
        s.legato = false;
        s.locked = false;
    }
    if (! p.steps[0].on)
    {
        // nichts verschieben – leere Steps am Anfang sind ein Auftakt-Rhythmus, das ist ok
    }
    return p;
}

// ---------------------------------------------------------------------------
// Variieren: Rhythmus bleibt, ein Teil der Töne bewegt sich um kleine Schritte
// (Grundton auf betonten Steps bleibt als Anker stehen).
// ---------------------------------------------------------------------------
inline Pattern varyPattern (const Pattern& src, int scaleSize, float amount, uint32_t seed)
{
    std::mt19937 rng (seed);
    std::uniform_real_distribution<float> uni (0.0f, 1.0f);
    const int n = std::max (1, scaleSize);
    Pattern p = src;
    for (int i = 0; i < p.length(); ++i)
    {
        auto& s = p.steps[(size_t) i];
        if (! s.on || s.locked) continue;
        const bool anchor = (i % 16 == 0) && posMod (s.degree, n) == 0;
        if (anchor || uni (rng) > amount) continue;
        const float r = uni (rng);
        int delta = r < 0.35f ? -1 : r < 0.7f ? 1 : r < 0.82f ? -2 : r < 0.94f ? 2 : (uni (rng) < 0.5f ? n : -n);
        s.degree += delta;
    }
    return p;
}

// ---------------------------------------------------------------------------
// Entwicklung über den Track: Durchlauf "cycle" von "cycles" bekommt eine eigene Variante.
//  - jeder 4. Durchlauf kommt nah ans Original zurück (Wiedererkennung)
//  - mit der Zeit mehr Veränderung, in der 2. Hälfte Oktav-Spitzen (Energie)
//  - vor jedem Wiedereinstieg (Durchlauf 4, 8, …) Spannung am Ende, die danach aufgelöst wird
// ---------------------------------------------------------------------------
inline Pattern evolveCycle (const Pattern& base, int cycle, int cycles, int scaleSize, bool bass, uint32_t seed)
{
    if (cycle <= 0 || base.length() == 0) return base;
    const int n = std::max (1, scaleSize);
    const float progress = cycles > 1 ? (float) cycle / (float) (cycles - 1) : 1.0f;
    const bool homecoming = (cycle % 4 == 0);
    const float amount = homecoming ? 0.06f : 0.10f + 0.28f * progress;

    Pattern p = varyPattern (base, n, bass ? amount * 0.6f : amount, seed + (uint32_t) cycle * 7919u);
    std::mt19937 rng (seed ^ (0x9E3779B9u * (uint32_t) (cycle + 1)));
    std::uniform_real_distribution<float> uni (0.0f, 1.0f);

    // Bass: erste Note nach der Kick bleibt immer Grundton – Variation nur auf den anderen Noten
    if (bass)
        for (int i = 0; i < p.length(); ++i)
        {
            bool first = true;
            for (int k = (i / 4) * 4; k < i; ++k) if (p.steps[(size_t) k].on) { first = false; break; }
            if (first && p.steps[(size_t) i].on) p.steps[(size_t) i].degree = base.steps[(size_t) i].degree;
        }

    // Energie in der zweiten Hälfte: einzelne Off-Beat-Noten eine Oktave höher
    if (progress > 0.45f && ! homecoming)
        for (int i = 0; i < p.length(); ++i)
        {
            auto& s = p.steps[(size_t) i];
            if (s.on && ! s.locked && i % 4 != 0 && uni (rng) < 0.12f * progress) s.degree += n;
        }

    // Spannung vor dem Wiedereinstieg: letzte Noten einen Skalenschritt hoch
    if ((cycle + 1) % 4 == 0)
    {
        int changed = 0;
        for (int i = p.length() - 1; i >= 0 && changed < 3; --i)
        {
            auto& s = p.steps[(size_t) i];
            if (s.on && ! s.locked) { s.degree += 1; ++changed; }
        }
    }
    return p;
}

// ---------------------------------------------------------------------------
// Werks-Presets: gemeinfreie Melodien (Komponisten > 70 Jahre tot bzw. traditionell),
// selbst notiert. Notenlänge/Position in Sechzehnteln.
// ---------------------------------------------------------------------------
struct FactoryMelody
{
    const char* name;
    int root;                 // 0 = C
    const char* scale;        // Name aus allScales()
    std::vector<std::array<int, 3>> notes; // { MIDI-Note, Start (16tel), Länge (16tel) }
    Category category = Category::Lead;   // passende Kategorie beim Laden
};

inline std::vector<std::array<int, 3>> seq (std::initializer_list<std::pair<int, int>> noteAndLen)
{
    // Hilfsfunktion: Noten nacheinander, {Note, Länge}; Note < 0 = Pause
    std::vector<std::array<int, 3>> out;
    int pos = 0;
    for (auto& nl : noteAndLen)
    {
        if (nl.first >= 0) out.push_back ({ nl.first, pos, nl.second });
        pos += nl.second;
    }
    return out;
}

inline const std::vector<FactoryMelody>& factoryMelodies()
{
    // Notennamen als MIDI-Nummern (C4 = 60 nach General-MIDI-Zählung)
    enum { D2 = 38, Fs2 = 42, G2 = 43, A2 = 45, B2 = 47, D3 = 50, A3 = 57, B3 = 59, C4 = 60, D4 = 62, Eb4 = 63,
           E4 = 64, F4 = 65, Fs4 = 66, G4 = 67, Gs4 = 68, A4 = 69, Bb4 = 70, B4 = 71,
           C5 = 72, Cs5 = 73, D5 = 74, Eb5 = 75, E5 = 76, F5 = 77, Fs5 = 78, G5 = 79, A5 = 81, Bb5 = 82 };

    static const std::vector<FactoryMelody> m = {
        { "Korobeiniki (Tetris-Thema, traditionell)", 9, "Moll (Aeolisch)",
          seq ({ {E5,4},{B4,2},{C5,2},{D5,4},{C5,2},{B4,2},
                 {A4,4},{A4,2},{C5,2},{E5,4},{D5,2},{C5,2},
                 {B4,6},{C5,2},{D5,4},{E5,4},
                 {C5,4},{A4,4},{A4,4},{-1,4} }) },

        { "Ode an die Freude (Beethoven)", 2, "Dur (Ionisch)",
          seq ({ {Fs4,4},{Fs4,4},{G4,4},{A4,4},  {A4,4},{G4,4},{Fs4,4},{E4,4},
                 {D4,4},{D4,4},{E4,4},{Fs4,4},   {Fs4,6},{E4,2},{E4,8},
                 {Fs4,4},{Fs4,4},{G4,4},{A4,4},  {A4,4},{G4,4},{Fs4,4},{E4,4},
                 {D4,4},{D4,4},{E4,4},{Fs4,4},   {E4,6},{D4,2},{D4,8} }) },

        { "Toccata d-Moll – Anfang (Bach)", 2, "Harmonisch Moll",
          seq ({ {A5,1},{G5,1},{A5,6},{-1,4},{G5,1},{F5,1},{E5,1},{D5,1},{Cs5,4},{D5,8},{-1,4} }) },

        { "Menuett in G (Petzold / Bach-Notenbüchlein)", 7, "Dur (Ionisch)",
          seq ({ {D5,4},{G4,2},{A4,2},{B4,2},{C5,2},  {D5,4},{G4,4},{G4,4},
                 {E5,4},{C5,2},{D5,2},{E5,2},{Fs5,2}, {G5,4},{G4,4},{G4,4},
                 {-1,16} }) },

        { "Alle meine Entchen (Volkslied)", 0, "Dur (Ionisch)",
          seq ({ {C4,2},{D4,2},{E4,2},{F4,2},{G4,4},{G4,4},
                 {A4,2},{A4,2},{A4,2},{A4,2},{G4,8},
                 {A4,2},{A4,2},{A4,2},{A4,2},{G4,8} }) },

        { "Eine kleine Nachtmusik (Mozart)", 7, "Dur (Ionisch)",
          seq ({ {G4,4},{-1,2},{D4,2},{G4,4},{-1,2},{D4,2},
                 {G4,2},{D4,2},{G4,2},{B4,2},{D5,4},{-1,4} }) },

        { "Rondo alla Turca – Anfang (Mozart)", 9, "Harmonisch Moll",
          seq ({ {B4,1},{A4,1},{Gs4,1},{A4,1},{C5,4},{-1,2},
                 {D5,1},{C5,1},{B4,1},{C5,1},{E5,4},{-1,2} }), Category::FastMelody },

        { "Sinfonie Nr. 40 – Thema (Mozart)", 7, "Moll (Aeolisch)",
          seq ({ {Eb5,2},{D5,2},{D5,4},{Eb5,2},{D5,2},{D5,4},
                 {Eb5,2},{D5,2},{D5,4},{Bb5,8},
                 {Bb5,2},{A5,2},{G5,4},{G5,2},{F5,2},{Eb5,4},
                 {Eb5,2},{D5,2},{C5,4},{C5,8} }) },

        { "Schicksalsmotiv – 5. Sinfonie (Beethoven)", 0, "Moll (Aeolisch)",
          seq ({ {-1,2},{G4,2},{G4,2},{G4,2},{Eb4,8},{-1,2},{F4,2},{F4,2},{F4,2},{D4,14} }) },

        { "Der Frühling – Anfang (Vivaldi)", 4, "Dur (Ionisch)",
          seq ({ {E4,4},{Gs4,2},{Gs4,2},{Gs4,2},{Fs4,1},{E4,1},{B4,8},
                 {B4,2},{A4,1},{Gs4,1},{Gs4,2},{Gs4,2},{Gs4,2},{Fs4,1},{E4,1},{B4,8} }) },

        { "Kanon in D – Bassline (Pachelbel)", 2, "Dur (Ionisch)",
          seq ({ {D3,4},{A2,4},{B2,4},{Fs2,4},{G2,4},{D2,4},{G2,4},{A2,4} }), Category::Bassline },
    };
    return m;
}

inline std::vector<MelodyNote> factoryMelodyNotes (const FactoryMelody& fm)
{
    std::vector<MelodyNote> out;
    for (auto& n : fm.notes)
        out.push_back ({ n[1] * 0.25, n[2] * 0.25, n[0], 0.85f });
    return out;
}

} // namespace psy
