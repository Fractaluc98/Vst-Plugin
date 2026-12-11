#pragma once
// ============================================================================
// Werks-Bibliothek, Teil 2 (11.12.): eigene Akkordfolgen und Melodien für alle Genres der Bibliothek.
// Alles hier ist regelbasiert für FractalKeys geschrieben (Stufen-Folgen + eigene Melodie-Muster),
// keine Folgen oder Melodien aus Songs. Wird an factoryPresets() angehängt (alte Einträge bleiben vorne).
// ============================================================================
#include "Scales.h"
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <sstream>

namespace psy::library::gen
{
// Stufen-Notation: [b|#]Roman[Zusatz][:Beats]  – Großbuchstaben = Dur, klein = Moll
// Zusätze: 7 (kleine Septime), maj7, add9, sus2, sus4, dim, aug, 5 (Quinte), q (Quarten)
inline bool parseDegree (const std::string& tok, int keyRoot, Chord& out, double& beats)
{
    std::string t = tok;
    beats = 4.0;
    if (auto c = t.find (':'); c != std::string::npos) { beats = std::atof (t.c_str() + c + 1); t = t.substr (0, c); }
    int acc = 0; size_t i = 0;
    while (i < t.size() && (t[i] == 'b' || t[i] == '#')) { acc += t[i] == 'b' ? -1 : 1; ++i; }
    static const char* romans[] = { "VII", "VI", "IV", "V", "III", "II", "I" };
    static const int semis[] = { 11, 9, 5, 7, 4, 2, 0 };
    int semi = -1; bool upper = true; size_t len = 0;
    for (int k = 0; k < 7 && semi < 0; ++k)
    {
        const std::string r = romans[k];
        if (t.size() - i < r.size()) continue;
        std::string part = t.substr (i, r.size()), up = part;
        for (auto& ch : up) ch = (char) std::toupper ((unsigned char) ch);
        if (up != r) continue;
        const bool allUp = part == r;
        std::string low = r; for (auto& ch : low) ch = (char) std::tolower ((unsigned char) ch);
        if (! allUp && part != low) continue;
        semi = semis[k]; upper = allUp; len = r.size();
    }
    if (semi < 0) return false;
    const std::string suf = t.substr (i + len);
    Chord c; c.root = posMod (keyRoot + semi + acc, 12); c.minor = ! upper;
    if (suf == "7") c.ext = 1;
    else if (suf == "maj7") c.ext = 3;
    else if (suf == "add9") c.ext = 2;
    else if (suf == "sus2") { c.kind = 3; c.minor = false; }
    else if (suf == "sus4") { c.kind = 4; c.minor = false; }
    else if (suf == "dim") { c.kind = 1; c.minor = true; }
    else if (suf == "aug") { c.kind = 2; c.minor = false; }
    else if (suf == "5") { c.kind = 5; c.minor = false; }
    else if (suf == "q") { c.kind = 6; c.minor = false; }
    else if (! suf.empty()) return false;
    out = c;
    return true;
}
inline std::vector<LChord> parseProg (const char* prog, int keyRoot)
{
    std::vector<LChord> out;
    std::istringstream in (prog);
    std::string tok;
    while (in >> tok)
    {
        Chord c; double b = 4.0;
        if (parseDegree (tok, keyRoot, c, b)) out.push_back (lc (c, b));
    }
    return out;
}
inline std::vector<int> scaleSteps (const char* name)
{
    for (auto& s : allScales()) if (std::string (s.name) == name) return s.steps;
    return { 0, 2, 3, 5, 7, 8, 10 };
}
inline bool scaleIsMinor (const std::vector<int>& st) { return std::find (st.begin(), st.end(), 3) != st.end() && std::find (st.begin(), st.end(), 4) == st.end(); }

// ---------------- Akkordfolgen
struct ChordSpec { const char* name; const char* genre; const char* mood; int root; const char* scale; int bpm; const char* prog; int rhythm; };
inline const std::vector<ChordSpec>& chordSpecs()
{
    enum { C = 0, Cs, D, Ds, E, F, Fs, G, Gs, A, As, B };
    static const std::vector<ChordSpec> s {
        // Psytrance
        { "Psy-Motor", "Psytrance Chords", "Treibend", Fs, "Phrygisch", 145, "i:4 bII:4 i:4 bVII:4", 2 },
        { "Orgelpunkt-Reise", "Psytrance Chords", "Hypnotisch", A, "Phrygisch", 145, "i:8 bII:4 bVII:4", 1 },
        { "Vollmond-Stabs", "Psytrance Chords", "Euphorisch", E, "Moll (Aeolisch)", 143, "i:4 bVI:4 bVII:4 i:4", 1 },
        { "Phrygische Welle", "Psytrance Chords", "Mystisch", G, "Phrygisch", 144, "i:2 bII:2 i:2 bIII:2 i:2 bII:2 bVII:4", 8 },
        // Hi-Tech / Darkpsy
        { "Neuronen-Gewitter", "Hi-Tech / Darkpsy", "Dunkel", Fs, "Phrygisch", 180, "i:2 bII:2 i:2 vdim:2", 12 },
        { "Schattenspirale", "Hi-Tech / Darkpsy", "Dunkel", D, "Harmonisch Moll", 175, "i:4 bVI:2 V:2 i:4 bII:4", 2 },
        { "Lokrische Tiefe", "Hi-Tech / Darkpsy", "Mystisch", E, "Lokrisch", 185, "idim:4 bII:4 biii:4 bII:4", 1 },
        { "Säure-Puls", "Hi-Tech / Darkpsy", "Treibend", C, "Phrygisch", 178, "i5:4 bII5:4 i5:4 bVII5:4", 12 },
        { "Dunkler Kanal", "Hi-Tech / Darkpsy", "Hypnotisch", Gs, "Phrygisch-Dur", 172, "I:4 bII:4 I:4 iv:4", 17 },
        { "Glitch-Kathedrale", "Hi-Tech / Darkpsy", "Episch", B, "Ungarisch Moll", 180, "i:4 #ivdim:4 V:4 i:4", 2 },
        // Forest
        { "Moosgrund", "Forest Psytrance", "Mystisch", E, "Phrygisch", 152, "i:4 bII:2 bIII:2 i:4 bII:4", 1 },
        { "Pilzlichtung", "Forest Psytrance", "Verspielt", A, "Harmonisch Moll", 150, "i:4 iv:4 V:4 i:4", 2 },
        { "Nebelwald", "Forest Psytrance", "Mystisch", D, "Phrygisch-Dur", 154, "I:4 bII:4 iv:4 I:4", 0 },
        { "Wurzelwerk", "Forest Psytrance", "Dunkel", C, "Phrygisch", 150, "i:8 bII:8", 20 },
        // Progressive
        { "Sonnenaufgang", "Progressive Psytrance", "Euphorisch", A, "Moll (Aeolisch)", 138, "i:4 bVI:4 bIII:4 bVII:4", 2 },
        { "Gleitflug", "Progressive Psytrance", "Hypnotisch", Fs, "Moll (Aeolisch)", 138, "i:8 bVI:4 bVII:4", 3 },
        { "Weite", "Progressive Psytrance", "Episch", D, "Dorisch", 136, "i7:4 IV:4 i7:4 bVII:4", 1 },
        { "Zeitlupe", "Progressive Psytrance", "Melancholisch", B, "Harmonisch Moll", 137, "i:4 bVII:4 bVI:4 V:4", 2 },
        // Techno / Melodic Techno
        { "Lagerhalle", "Techno", "Treibend", A, "Moll (Aeolisch)", 130, "i7:8 bVII:8", 13 },
        { "Stroboskop", "Techno", "Hypnotisch", F, "Moll (Aeolisch)", 132, "i:8 bVI:4 bVII:4", 10 },
        { "Hypno-Schleife", "Techno", "Hypnotisch", C, "Dorisch", 128, "i7:4 IV7:4", 11 },
        { "Betonblock", "Techno", "Dunkel", G, "Phrygisch", 130, "i5:8 bII5:8", 12 },
        { "Rave-Akkord", "Techno", "Treibend", E, "Moll (Aeolisch)", 130, "i7:16", 1 },
        { "Nachtfluss", "Melodic Techno", "Melancholisch", D, "Moll (Aeolisch)", 123, "i:4 bVI:4 bIII:4 bVII:4", 7 },
        { "Kristallstadt", "Melodic Techno", "Episch", A, "Moll (Aeolisch)", 122, "iadd9:4 bVImaj7:4 bIIImaj7:4 bVII:4", 5 },
        { "Dämmerung", "Melodic Techno", "Hypnotisch", F, "Dorisch", 124, "i7:8 IV:8", 4 },
        { "Ferne Lichter", "Melodic Techno", "Melancholisch", Cs, "Moll (Aeolisch)", 123, "i:4 bVII:4 bVI:4 bVII:4", 6 },
        // Trance
        { "Hymnen-Gate", "Trance", "Euphorisch", B, "Moll (Aeolisch)", 138, "i:4 bVI:4 bIII:4 bVII:4", 2 },
        { "Euphorie", "Trance", "Euphorisch", G, "Moll (Aeolisch)", 138, "bVI:4 bVII:4 i:8", 2 },
        { "Breakdown-Fläche", "Trance", "Episch", E, "Moll (Aeolisch)", 138, "i:8 bVI:8 bIII:8 bVII:8", 0 },
        { "Aufwärts", "Trance", "Euphorisch", F, "Moll (Aeolisch)", 140, "i:4 bVII:4 bVI:4 bVII:4", 3 },
        { "Uplifting-Kreis", "Trance", "Euphorisch", C, "Dur (Ionisch)", 138, "vi:4 IV:4 I:4 V:4", 2 },
        // Reggae
        { "Inselwind", "Reggae", "Verspielt", G, "Dur (Ionisch)", 80, "I:4 IV:4 I:4 V:4", 18 },
        { "Roots-Moll", "Reggae", "Melancholisch", A, "Moll (Aeolisch)", 76, "i:4 iv:4 i:4 v:4", 18 },
        { "One-Drop-Kreis", "Reggae", "Verspielt", D, "Dur (Ionisch)", 78, "I:4 vi:4 IV:4 V:4", 18 },
        { "Dub-Schatten", "Reggae", "Hypnotisch", E, "Dorisch", 72, "i:8 bVII:8", 19 },
        { "Skank-Wechsel", "Reggae", "Verspielt", C, "Dur (Ionisch)", 85, "I:2 IV:2 V:2 IV:2", 19 },
        // Jazz
        { "Zwei-Fünf-Eins", "Jazz", "Verspielt", C, "Dur (Ionisch)", 110, "ii7:4 V7:4 Imaj7:8", 10 },
        { "Moll-Kadenz", "Jazz", "Melancholisch", A, "Harmonisch Moll", 100, "iv7:4 V7:4 i7:8", 10 },
        { "Turnaround", "Jazz", "Verspielt", F, "Dur (Ionisch)", 120, "Imaj7:4 vi7:4 ii7:4 V7:4", 13 },
        { "Modale Fläche", "Jazz", "Mystisch", D, "Dorisch", 104, "i7:8 IV7:8", 0 },
        { "Sonntag", "Jazz", "Melancholisch", G, "Dur (Ionisch)", 96, "Imaj7:4 iii7:4 vi7:4 ii7:2 V7:2", 15 },
        // Pop / Rock
        { "Vier Akkorde", "Pop", "Euphorisch", C, "Dur (Ionisch)", 120, "I:4 V:4 vi:4 IV:4", 11 },
        { "Sommer", "Pop", "Verspielt", G, "Dur (Ionisch)", 110, "vi:4 IV:4 I:4 V:4", 10 },
        { "Nostalgie", "Pop", "Melancholisch", D, "Dur (Ionisch)", 100, "I:4 vi:4 IV:4 V:4", 0 },
        { "Moll-Pop", "Pop", "Melancholisch", A, "Moll (Aeolisch)", 118, "i:4 bVI:4 bIII:4 bVII:4", 11 },
        { "Brücke", "Pop", "Episch", E, "Dur (Ionisch)", 115, "IV:4 V:4 iii:4 vi:4", 10 },
        { "Riff-Basis", "Rock", "Treibend", E, "Mixolydisch", 130, "I5:4 bVII5:4 IV5:4 I5:4", 11 },
        { "Stadion", "Rock", "Episch", D, "Dur (Ionisch)", 120, "I:4 bVII:4 IV:4 I:4", 10 },
        { "Moll-Rock", "Rock", "Dunkel", A, "Moll (Aeolisch)", 125, "i:4 bVII:4 bVI:4 bVII:4", 11 },
        { "Power-Treppe", "Rock", "Treibend", G, "Dur (Ionisch)", 140, "I5:2 bIII5:2 IV5:2 I5:2", 12 },
        { "Ballade", "Rock", "Melancholisch", C, "Dur (Ionisch)", 90, "I:4 iii:4 IV:4 V:4", 0 },
        // Ergänzungen der bestehenden Kategorien
        { "Gruft", "Dark Chords", "Dunkel", Cs, "Harmonisch Moll", 128, "i:4 bII:4 V:4 i:4", 1 },
        { "Abgrund", "Dark Chords", "Dunkel", F, "Phrygisch", 135, "i:8 bII:4 bVII:4", 0 },
        { "Ritual", "Dark Chords", "Mystisch", B, "Harmonisch Moll", 120, "i:4 bVI:4 iv:4 V:4", 3 },
        { "Erinnerung", "Emotional Chords", "Melancholisch", E, "Moll (Aeolisch)", 120, "i:4 bVI:4 bIII:4 bVII:4", 0 },
        { "Heimweg", "Emotional Chords", "Melancholisch", D, "Dur (Ionisch)", 100, "I:4 V:4 vi:4 iii:4 IV:4 I:4 IV:4 V:4", 0 },
        { "Tränen", "Emotional Chords", "Melancholisch", G, "Moll (Aeolisch)", 90, "i:4 iv:4 bVII:4 bIII:4", 4 },
        { "Ganzton-Nebel", "Experimental Chords", "Mystisch", C, "Ganzton", 120, "Iaug:4 IIaug:4 Iaug:4 bVIIaug:4", 0 },
        { "Tritonus-Tanz", "Experimental Chords", "Dunkel", A, "Moll (Aeolisch)", 125, "i:4 #IV:4 i:4 bII:4", 16 },
        { "Quarten-Raum", "Experimental Chords", "Mystisch", D, "Dorisch", 110, "iq:4 IVq:4 bVIIq:4 iq:4", 17 },
        { "Spiralen", "Arpeggiated Chords", "Treibend", A, "Moll (Aeolisch)", 140, "i:4 bVI:4 bIII:4 bVII:4", 5 },
        { "Fallende Sterne", "Arpeggiated Chords", "Mystisch", Fs, "Phrygisch", 145, "i:4 bII:4 bVII:4 i:4", 6 },
        { "Achtel-Kreis", "Arpeggiated Chords", "Hypnotisch", D, "Harmonisch Moll", 132, "i:4 bVII:4 bVI:4 V:4", 7 },
        { "Neun-Farben", "Extended Chords", "Verspielt", C, "Dur (Ionisch)", 118, "Iadd9:4 vi7:4 IVmaj7:4 Vsus4:4", 0 },
        { "Moll-Schimmer", "Extended Chords", "Melancholisch", E, "Moll (Aeolisch)", 122, "i7:4 bVImaj7:4 bIIImaj7:4 bVII:4", 0 },
        { "Chromatik", "Complex Harmonies", "Mystisch", C, "Dur (Ionisch)", 110, "Imaj7:4 bIIImaj7:4 bVImaj7:4 bIImaj7:4", 0 },
        { "Rückung", "Complex Harmonies", "Episch", A, "Moll (Aeolisch)", 120, "i7:4 IV7:4 bVII7:4 bIIImaj7:4", 0 },
        { "Weltraumflug", "Cinematic Chords", "Episch", D, "Moll (Aeolisch)", 90, "i:8 bVI:8 bIII:8 bVII:8", 0 },
        { "Heldenmut", "Cinematic Chords", "Episch", C, "Dur (Ionisch)", 95, "I:8 bVI:8 bVII:8 I:8", 0 },
        { "Klassiker Moll", "Chord Progressions", "Melancholisch", A, "Moll (Aeolisch)", 128, "i:4 iv:4 bVII:4 bIII:4", 0 },
        { "Kreisel", "Chord Progressions", "Verspielt", F, "Dur (Ionisch)", 120, "I:4 vi:4 ii:4 V:4", 10 },
    };
    return s;
}

// ---------------- Melodien (eigene Muster über einer Stufen-Folge)
enum Style { SRolling = 0, SRollingDark, SArp, SMotif, SPad, STrance, SExperimental };
struct MelSpec { const char* name; const char* genre; const char* mood; int root; const char* scale; int bpm; const char* prog; int style; uint32_t seed; };
inline const std::vector<MelSpec>& melSpecs()
{
    enum { C = 0, Cs, D, Ds, E, F, Fs, G, Gs, A, As, B };
    static const std::vector<MelSpec> s {
        { "Rollender Grundton", "Psytrance", "Treibend", Fs, "Phrygisch", 145, "i:4 i:4 bII:4 i:4", SRolling, 11 },
        { "Mitternachts-Roll", "Psytrance", "Hypnotisch", A, "Moll (Aeolisch)", 144, "i:4 bVI:4 bVII:4 i:4", SRolling, 12 },
        { "Sternen-Sequenz", "Psytrance", "Euphorisch", E, "Phrygisch", 146, "i:4 bII:4 bVII:4 i:4", STrance, 13 },
        { "Synapsen-Feuer", "Hi-Tech / Darkpsy", "Dunkel", Fs, "Phrygisch", 180, "i:4 bII:4 i:4 vdim:4", SRollingDark, 21 },
        { "Quecksilber", "Hi-Tech / Darkpsy", "Treibend", D, "Harmonisch Moll", 178, "i:4 bVI:4 V:4 i:4", SRollingDark, 22 },
        { "Fraktal-Splitter", "Hi-Tech / Darkpsy", "Mystisch", B, "Lokrisch", 185, "idim:4 bII:4 idim:4 bIII:4", SExperimental, 23 },
        { "Pilzkreis", "Forest Psytrance", "Mystisch", E, "Phrygisch", 152, "i:4 bII:4 i:4 bIII:4", SRolling, 31 },
        { "Laubrascheln", "Forest Psytrance", "Verspielt", A, "Harmonisch Moll", 150, "i:4 iv:4 V:4 i:4", SMotif, 32 },
        { "Horizont-Linie", "Progressive Psytrance", "Euphorisch", A, "Moll (Aeolisch)", 138, "i:4 bVI:4 bIII:4 bVII:4", STrance, 41 },
        { "Gleiter", "Progressive Psytrance", "Hypnotisch", Fs, "Moll (Aeolisch)", 138, "i:8 bVI:4 bVII:4", SArp, 42 },
        { "Neonregen", "Melodic Techno", "Melancholisch", D, "Moll (Aeolisch)", 123, "i:4 bVI:4 bIII:4 bVII:4", SArp, 51 },
        { "Spiegelglas", "Melodic Techno", "Hypnotisch", A, "Dorisch", 122, "i7:4 IV:4 i7:4 bVII:4", SMotif, 52 },
        { "Hymnen-Lead", "Trance", "Euphorisch", B, "Moll (Aeolisch)", 138, "i:4 bVI:4 bIII:4 bVII:4", STrance, 61 },
        { "Höhenflug", "Trance", "Euphorisch", G, "Moll (Aeolisch)", 138, "bVI:4 bVII:4 i:4 i:4", STrance, 62 },
        { "Kalter Atem", "Dark & Atmospheric", "Dunkel", Cs, "Harmonisch Moll", 120, "i:8 bVI:8", SPad, 71 },
        { "Ferne Glocken", "Dark & Atmospheric", "Mystisch", F, "Phrygisch", 115, "i:8 bII:8", SPad, 72 },
        { "Weites Land", "Cinematic", "Episch", D, "Moll (Aeolisch)", 92, "i:8 bVI:8 bIII:8 bVII:8", SPad, 81 },
        { "Treppe nach oben", "Arpeggios", "Treibend", A, "Moll (Aeolisch)", 140, "i:4 bVI:4 bIII:4 bVII:4", SArp, 91 },
        { "Phrygischer Kreisel", "Arpeggios", "Hypnotisch", Fs, "Phrygisch", 145, "i:4 bII:4 i:4 bVII:4", SArp, 92 },
        { "Dur-Fontäne", "Arpeggios", "Euphorisch", C, "Dur (Ionisch)", 128, "I:4 V:4 vi:4 IV:4", SArp, 93 },
        { "Harmonische Kaskade", "Arpeggios", "Episch", E, "Harmonisch Moll", 138, "i:4 iv:4 V:4 i:4", SArp, 94 },
        { "Frage und Antwort", "Motive", "Verspielt", A, "Moll (Aeolisch)", 140, "i:4 i:4 bVII:4 i:4", SMotif, 101 },
        { "Drei Töne", "Motive", "Hypnotisch", E, "Phrygisch", 145, "i:4 bII:4 i:4 i:4", SMotif, 102 },
        { "Echo-Motiv", "Motive", "Mystisch", D, "Dorisch", 128, "i:4 IV:4 i:4 bVII:4", SMotif, 103 },
        { "Stolper-Motiv", "Motive", "Treibend", G, "Harmonisch Moll", 138, "i:4 V:4 i:4 bVI:4", SMotif, 104 },
        { "Schwebeteilchen", "Experimental", "Mystisch", C, "Ganzton", 125, "Iaug:4 IIaug:4 Iaug:4 bVIIaug:4", SExperimental, 111 },
        { "Zufallsfeld", "Experimental", "Verspielt", A, "Ungarisch Moll", 132, "i:4 V:4 i:4 bVI:4", SExperimental, 112 },
        { "Abendlied", "Melodien", "Melancholisch", D, "Dur (Ionisch)", 100, "I:4 vi:4 IV:4 V:4", STrance, 121 },
        { "Morgentau", "Melodien", "Verspielt", G, "Dur (Ionisch)", 110, "I:4 IV:4 vi:4 V:4", SMotif, 122 },
    };
    return s;
}

inline uint32_t mix32 (uint32_t x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16; return x; }

// Ton der Skala (Stufe beliebig, auch negativ/über die Oktave) ab base
inline int scaleNote (int base, const std::vector<int>& st, int degree)
{
    const int n = (int) st.size();
    const int oct = (int) std::floor ((double) degree / n);
    return base + oct * 12 + st[(size_t) posMod (degree, n)];
}
// Akkordtöne (aufsteigend) über dem Grundton im Bereich ab lo
inline std::vector<int> chordTones (const Chord& c, int lo)
{
    std::vector<int> t;
    for (int iv : chordIntervals (c)) t.push_back (lo + posMod (c.root - lo, 12) + iv);
    std::sort (t.begin(), t.end());
    return t;
}

inline std::vector<LNote> makeMelody (const MelSpec& m)
{
    const auto st = scaleSteps (m.scale);
    const auto chords = parseProg (m.prog, m.root);
    int base = 60 + m.root; if (base > 66) base -= 12;   // Lage um C4
    std::vector<LNote> out;
    double t0 = 0.0;
    uint32_t h = m.seed * 2654435761u + 7u;
    auto rnd = [&h] () { h = mix32 (h + 0x9e3779b9u); return h; };
    // Motiv (für SMotif): 4 Töne aus Akkord-/Skalenstufen, wird je Akkord versetzt und am Ende beantwortet
    int motif[4] = { 0, 2, 4, 3 };
    for (auto& x : motif) x = (int) (rnd() % 5u);
    int ci = 0;
    for (auto& lchord : chords)
    {
        const auto& c = lchord.chord;
        const double L = lchord.beats;
        const int steps = (int) std::lround (L * 4.0);
        const auto tones = chordTones (c, base);
        const int rootNote = base + posMod (c.root - base, 12);
        switch (m.style)
        {
            case SRolling:
            case SRollingDark:
            {
                // Psy-Roll: Grundton auf den Zählzeiten, dazwischen Oktave, Akkord- und Skalentöne; Dark: kleine Sekunde und Offbeat-Sprünge
                for (int s = 0; s < steps; ++s)
                {
                    int n;
                    const int ph = s % 4;
                    if (ph == 0) n = rootNote - 12;
                    else if (ph == 2) n = (s / 4) % 2 == 0 ? rootNote : tones[(size_t) ((s / 8) % tones.size())];
                    else
                    {
                        const uint32_t r = rnd();
                        if (m.style == SRollingDark && r % 5u == 0u) n = rootNote + 1;                       // kleine Sekunde (Phrygisch-Farbe)
                        else n = r % 3u == 0u ? rootNote - 12 : scaleNote (base, st, (int) (r % 7u) + (m.style == SRollingDark ? 2 : 0));
                    }
                    if (m.style == SRollingDark && ph == 3 && rnd() % 4u == 0u) continue;                    // Lücke für Groove
                    out.push_back ({ t0 + s * 0.25, 0.2, n, ph == 0 ? 0.95f : (ph == 2 ? 0.85f : 0.72f) });
                }
                break;
            }
            case SArp:
            {
                // auf- und abwärts über zwei Oktaven, 16tel
                std::vector<int> run = tones;
                for (int x : tones) run.push_back (x + 12);
                const bool down = ci % 2 == 1;
                for (int s = 0; s < steps; ++s)
                {
                    const int k = s % (int) (run.size() * 2 - 2);
                    int idx = k < (int) run.size() ? k : (int) run.size() * 2 - 2 - k;
                    if (down) idx = (int) run.size() - 1 - idx;
                    out.push_back ({ t0 + s * 0.25, 0.22, run[(size_t) idx], s % 4 == 0 ? 0.95f : 0.75f });
                }
                break;
            }
            case SMotif:
            {
                // Frage (1. Hälfte) – Antwort (2. Hälfte, letzter Ton zur Grundstufe des Akkords); dazwischen Stille
                static const double rhythm[4] = { 0.0, 0.75, 1.5, 2.5 };
                const int shift = (int) ((tones.front() - base) * 7 / 12);   // Motiv folgt dem Akkord
                for (double half : { 0.0, L * 0.5 })
                {
                    if (half > 0.0 && L < 4.0) break;
                    for (int k = 0; k < 4; ++k)
                    {
                        int deg = motif[k] + shift;
                        if (half > 0.0 && k == 3) deg = shift;   // Antwort löst auf
                        out.push_back ({ t0 + half + rhythm[k], k == 3 ? 0.9 : 0.4, scaleNote (base, st, deg) + 12, k == 0 ? 0.95f : 0.82f });
                    }
                }
                break;
            }
            case SPad:
            {
                // lange Töne: Akkordton oben, schrittweise zum nächsten
                const int top = tones.back() + (rnd() % 2u == 0u ? 0 : 12);
                out.push_back ({ t0, L * 0.5 - 0.05, top, 0.75f });
                out.push_back ({ t0 + L * 0.5, L * 0.5 - 0.05, scaleNote (base, st, (int) (rnd() % 7u)) + 12, 0.7f });
                break;
            }
            case STrance:
            {
                // 8tel-Lead: Akkordtöne mit Durchgangstönen, Phrase steigt pro Akkord
                for (int s = 0; s < steps; s += 2)
                {
                    const uint32_t r = rnd();
                    int n = tones[(size_t) ((s / 2 + ci) % tones.size())] + 12;
                    if (s % 4 == 2 && r % 3u == 0u) n = scaleNote (base, st, (int) (r % 7u)) + 12;
                    const bool longNote = s % 8 == 6 && r % 2u == 0u;
                    out.push_back ({ t0 + s * 0.25, longNote ? 0.9 : 0.42, n, s % 4 == 0 ? 0.95f : 0.8f });
                    if (longNote) s += 2;
                }
                break;
            }
            default:   // SExperimental: verstreute Töne mit Pausen und Sprüngen
            {
                for (int s = 0; s < steps; ++s)
                {
                    const uint32_t r = rnd();
                    if (r % 3u != 0u) continue;
                    const int n = scaleNote (base, st, (int) (r % 14u) - 3) + 12;
                    out.push_back ({ t0 + s * 0.25, (r >> 8) % 3u == 0u ? 0.6 : 0.2, n, 0.65f + (float) ((r >> 4) % 30u) / 100.0f });
                }
                break;
            }
        }
        t0 += L;
        ++ci;
    }
    return out;
}

inline void appendGenerated (std::vector<Preset>& v)
{
    for (auto& s : chordSpecs())
    {
        Preset x; x.name = s.name; x.genre = s.genre; x.mood = s.mood; x.root = s.root; x.scale = s.scale; x.bpm = s.bpm;
        x.minor = scaleIsMinor (scaleSteps (s.scale)) || std::string (s.scale) == "Phrygisch" || std::string (s.scale) == "Lokrisch";
        x.kind = KChords; x.chords = parseProg (s.prog, s.root); x.rhythm = s.rhythm;
        if (! x.chords.empty()) v.push_back (x);
    }
    for (auto& s : melSpecs())
    {
        Preset x; x.name = s.name; x.genre = s.genre; x.mood = s.mood; x.root = s.root; x.scale = s.scale; x.bpm = s.bpm;
        x.minor = scaleIsMinor (scaleSteps (s.scale)) || std::string (s.scale) == "Phrygisch" || std::string (s.scale) == "Lokrisch";
        x.kind = KMelody; x.melody = makeMelody (s);
        if (! x.melody.empty()) v.push_back (x);
    }
}
} // namespace psy::library::gen
