#pragma once
// ============================================================================
// Melody & Chord Preset Library – eigenständig, getrennt von der Bassline-Bibliothek.
//
//  - Werks-Presets: eigene Kompositionen (Fractaluc / FractalKeys), frei mitlieferbar.
//  - MIDI-Analyse: erkennt Melodie, Akkorde und Basslines in MIDI-Spuren;
//    Basslines werden aussortiert und landen nie in dieser Bibliothek.
//  - Ohne JUCE (nur Daten + Logik), damit alles getestet werden kann.
// ============================================================================
#include "ChordDetect.h"
#include "ChordPlus.h"
#include "Muster.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>

namespace psy::library
{
struct LNote { double start = 0.0, len = 0.25; int note = 60; float vel = 0.85f; };
struct LChord { Chord chord; double beats = 4.0; };

enum Kind { KMelody = 0, KChords, KBoth };

struct Preset
{
    std::string name, genre, mood;
    int root = 0;              // Tonart (Tonklasse)
    bool minor = true;
    std::string scale;         // Skalen-Name aus allScales() (für „Original-Tonart“)
    int bpm = 140;
    int kind = KMelody;
    std::vector<LNote> melody;
    std::vector<LChord> chords;
    int rhythm = -1;           // Vorschlag für den Akkord-Rhythmus (-1 = nicht ändern)
    bool factory = true;
    double lengthBeats() const
    {
        double e = 0.0;
        for (auto& n : melody) e = std::max (e, n.start + n.len);
        double c = 0.0;
        for (auto& ch : chords) c += ch.beats;
        return std::max (e, c);
    }
};

inline const std::vector<const char*>& melodyGenres()
{
    static const std::vector<const char*> g { "Melodien", "Motive", "Arpeggios", "Psytrance", "Hi-Tech / Darkpsy", "Forest Psytrance",
                                              "Progressive Psytrance", "Melodic Techno", "Trance", "Dark & Atmospheric", "Cinematic",
                                              "Classical & Traditional", "Experimental" };
    return g;
}
inline const std::vector<const char*>& chordGenres()
{
    static const std::vector<const char*> g { "Einzelne Akkorde", "Chord Progressions", "Psytrance Chords", "Hi-Tech / Darkpsy", "Forest Psytrance",
                                              "Progressive Psytrance", "Techno", "Melodic Techno", "Trance", "Reggae", "Jazz", "Pop", "Rock",
                                              "Dark Chords", "Cinematic Chords", "Emotional Chords", "Experimental Chords", "Complex Harmonies",
                                              "Arpeggiated Chords", "Extended Chords" };
    return g;
}
inline const std::vector<const char*>& moodNames()
{
    static const std::vector<const char*> m { "Treibend", "Dunkel", "Hypnotisch", "Euphorisch", "Melancholisch", "Episch", "Mystisch", "Verspielt" };
    return m;
}

// ---------------------------------------------------------------- Hilfen zum Notieren
// {Note, Länge in 16teln}; Note < 0 = Pause
inline std::vector<LNote> line (std::initializer_list<std::pair<int, int>> nl, float vel = 0.85f)
{
    std::vector<LNote> out;
    int pos = 0;
    for (auto& p : nl)
    {
        if (p.first >= 0) out.push_back ({ pos * 0.25, std::max (1, p.second) * 0.25 * (p.second == 1 ? 0.9 : 0.95), p.first, vel });
        pos += p.second;
    }
    // leichte Betonung auf den Schlägen
    for (auto& n : out) if (std::abs (n.start - std::round (n.start)) < 1e-9) n.vel = std::min (1.0f, vel + 0.1f);
    return out;
}
// 16tel-Raster: jeder Wert = eine 16tel (-1 = Pause)
inline std::vector<LNote> grid (std::initializer_list<int> notes, float vel = 0.85f)
{
    std::vector<LNote> out;
    int pos = 0;
    for (int n : notes)
    {
        if (n >= 0) out.push_back ({ pos * 0.25, 0.22, n, (pos % 4 == 0) ? std::min (1.0f, vel + 0.1f) : (pos % 2 == 0 ? vel : vel - 0.12f) });
        ++pos;
    }
    return out;
}
inline Chord mk (int root, bool minor, int kind = 0, int ext = 0) { Chord c; c.root = root; c.minor = minor; c.kind = kind; c.ext = ext; return c; }
inline LChord lc (Chord c, double beats) { c.len = chordplus::codeForBeats (beats); return { c, beats }; }

} // namespace psy::library
#include "ChordLibraryGen.h"
namespace psy::library
{
// ---------------------------------------------------------------- Werks-Presets
// Alle Melodien und Akkordfolgen sind eigene Kompositionen für FractalKeys (bzw. gemeinfreie Volksweisen).
inline const std::vector<Preset>& factoryPresets()
{
    enum { Fs = 6, G = 7, A = 9, B = 11, C = 0, Cs = 1, D = 2, Ds = 3, E = 4, F = 5, Gs = 8, As = 10 };
    static const std::vector<Preset> p = [] {
        std::vector<Preset> v;
        auto mel = [&v] (const char* name, const char* genre, const char* mood, int root, bool minor, const char* scale, int bpm, std::vector<LNote> notes)
        {
            Preset x; x.name = name; x.genre = genre; x.mood = mood; x.root = root; x.minor = minor; x.scale = scale; x.bpm = bpm;
            x.kind = KMelody; x.melody = std::move (notes); v.push_back (x);
        };
        auto chd = [&v] (const char* name, const char* genre, const char* mood, int root, bool minor, const char* scale, int bpm, std::vector<LChord> ch, int rhythm)
        {
            Preset x; x.name = name; x.genre = genre; x.mood = mood; x.root = root; x.minor = minor; x.scale = scale; x.bpm = bpm;
            x.kind = KChords; x.chords = std::move (ch); x.rhythm = rhythm; v.push_back (x);
        };
        auto cat = [] (std::vector<LNote> a, const std::vector<LNote>& b, double offset)
        {
            for (auto n : b) { n.start += offset; a.push_back (n); }
            return a;
        };
        const int _ = -1;

        // ---------------- Melodien ----------------
        mel ("Phrygische Treppe", "Psytrance", "Treibend", Fs, true, "Phrygisch", 145,
             cat (grid ({ 66, _, 78, 66,  67, _, 66, 73,  66, _, 78, 66,  74, 73, 67, 66 }),
                  grid ({ 66, _, 78, 66,  67, _, 66, 73,  76, 74, 73, 74,  73, 67, 66, 64 }), 4.0));
        mel ("Neuron-Spirale", "Hi-Tech / Darkpsy", "Dunkel", Fs, true, "Phrygisch", 180,
             cat (grid ({ 66, 78, 67, 66,  73, 66, 79, 78,  66, 67, 66, 78,  74, 66, 73, 67 }, 0.8f),
                  grid ({ 66, 78, 67, 66,  73, 66, 79, 78,  81, 79, 78, 74,  73, 67, 66, _ }, 0.8f), 4.0));
        mel ("Moosgeflüster", "Forest Psytrance", "Mystisch", E, false, "Phrygisch-Dur", 150,
             cat (grid ({ 64, _, 65, _,  68, _, 65, 64,  _, 76, _, 72,  71, _, 68, 65 }),
                  grid ({ 64, _, 65, _,  68, 69, 71, 72,  71, _, 68, _,  65, _, 64, _ }), 4.0));
        mel ("Lichtbogen", "Progressive Psytrance", "Euphorisch", A, true, "Moll (Aeolisch)", 138,
             line ({ { 76, 4 }, { 74, 2 }, { 72, 2 }, { 71, 4 }, { 72, 4 },
                     { 69, 6 }, { 72, 2 }, { 76, 4 }, { 79, 4 },
                     { 77, 4 }, { 76, 2 }, { 74, 2 }, { 72, 4 }, { 74, 4 },
                     { 76, 12 }, { _, 4 } }));
        mel ("Nachtfahrt", "Melodic Techno", "Hypnotisch", D, true, "Moll (Aeolisch)", 124,
             cat (grid ({ 62, 65, 69, 74,  69, 65, 62, 65,  69, 74, 77, 74,  69, 65, 69, 74 }, 0.75f),
                  grid ({ 58, 62, 65, 70,  65, 62, 58, 62,  65, 70, 74, 70,  65, 62, 65, 70 }, 0.75f), 4.0));
        mel ("Uplift", "Trance", "Euphorisch", B, true, "Moll (Aeolisch)", 138,
             line ({ { 78, 2 }, { 78, 1 }, { 76, 1 }, { 74, 2 }, { 73, 2 }, { 74, 2 }, { 76, 2 }, { 78, 2 }, { 81, 2 },
                     { 78, 2 }, { 76, 2 }, { 74, 2 }, { 73, 2 }, { 71, 4 }, { 73, 2 }, { 74, 2 } }));
        mel ("Nebelkammer", "Dark & Atmospheric", "Dunkel", Cs, true, "Moll (Aeolisch)", 120,
             line ({ { 73, 8 }, { 76, 4 }, { 75, 4 },  { 73, 12 }, { 68, 4 },  { 69, 8 }, { 68, 4 }, { 64, 4 },  { 66, 16 } }, 0.75f));
        mel ("Aufbruch", "Cinematic", "Episch", D, true, "Moll (Aeolisch)", 90,
             line ({ { 62, 4 }, { 69, 4 }, { 67, 2 }, { 65, 2 }, { 64, 4 },  { 65, 6 }, { 67, 2 }, { 69, 8 },
                     { 70, 4 }, { 69, 4 }, { 67, 4 }, { 65, 4 },  { 64, 8 }, { 62, 8 } }));
        mel ("Moll-Kaskade", "Arpeggios", "Treibend", G, true, "Moll (Aeolisch)", 140,
             cat (grid ({ 67, 70, 74, 79,  74, 70, 67, 70,  74, 79, 82, 79,  74, 70, 74, 79 }, 0.78f),
                  grid ({ 63, 67, 70, 75,  70, 67, 63, 67,  70, 75, 79, 75,  70, 67, 70, 75 }, 0.78f), 4.0));
        mel ("Bruder Jakob (Volksweise)", "Classical & Traditional", "Verspielt", F, false, "Dur (Ionisch)", 110,
             line ({ { 65, 4 }, { 67, 4 }, { 69, 4 }, { 65, 4 },  { 65, 4 }, { 67, 4 }, { 69, 4 }, { 65, 4 },
                     { 69, 4 }, { 70, 4 }, { 72, 8 },  { 69, 4 }, { 70, 4 }, { 72, 8 } }));
        mel ("Ganzton-Drift", "Experimental", "Mystisch", C, false, "Ganzton", 132,
             line ({ { 60, 3 }, { 66, 3 }, { 64, 2 }, { 70, 3 }, { 62, 3 }, { 68, 2 },
                     { 72, 3 }, { 66, 3 }, { 68, 2 }, { 62, 3 }, { 70, 3 }, { 64, 2 } }, 0.8f));
        mel ("Ruf und Echo", "Motive", "Hypnotisch", A, true, "Moll (Aeolisch)", 140,
             grid ({ 69, _, 72, 76,  _, 74, _, 72,  69, _, _, _,  _, _, _, _,
                     69, _, 72, 76,  _, 79, _, 77,  76, _, _, _,  _, _, _, _ }));

        // ---------------- Akkordfolgen ----------------
        chd ("Phrygische Spannung", "Psytrance Chords", "Dunkel", Fs, true, "Phrygisch", 145,
             { lc (mk (Fs, true), 4), lc (mk (G, false), 4), lc (mk (Fs, true), 4), lc (mk (E, false), 4) }, 1);
        chd ("Dunkler Abstieg", "Dark Chords", "Dunkel", Cs, true, "Harmonisch Moll", 130,
             { lc (mk (Cs, true), 4), lc (mk (A, false), 4), lc (mk (Fs, true), 4), lc (mk (Gs, false, 4), 2), lc (mk (Gs, false), 2) }, 0);
        chd ("Epischer Horizont", "Cinematic Chords", "Episch", D, true, "Moll (Aeolisch)", 90,
             { lc (mk (D, true), 8), lc (mk (As, false), 8), lc (mk (F, false), 8), lc (mk (C, false), 8) }, 0);
        chd ("Sehnsucht", "Emotional Chords", "Melancholisch", A, true, "Moll (Aeolisch)", 128,
             { lc (mk (A, true), 4), lc (mk (F, false), 4), lc (mk (C, false), 4), lc (mk (G, false), 4) }, 0);
        chd ("Chromatische Mediante", "Experimental Chords", "Mystisch", E, true, "Moll (Aeolisch)", 120,
             { lc (mk (E, true), 4), lc (mk (C, false), 4), lc (mk (Gs, false), 4), lc (mk (E, true), 4) }, 0);
        chd ("Jazz-Färbung", "Complex Harmonies", "Verspielt", C, false, "Dur (Ionisch)", 110,
             { lc (mk (D, true, 0, 1), 4), lc (mk (G, false, 0, 1), 4), lc (mk (C, false, 0, 3), 4), lc (mk (A, true, 0, 1), 4) }, 0);
        chd ("Schwebende Flächen", "Extended Chords", "Mystisch", C, false, "Dur (Ionisch)", 124,
             { lc (mk (F, false, 0, 3), 4), lc (mk (A, true, 0, 1), 4), lc (mk (C, false, 3), 4), lc (mk (G, false, 4), 4) }, 0);
        chd ("Trance-Hymne", "Chord Progressions", "Euphorisch", B, true, "Moll (Aeolisch)", 138,
             { lc (mk (B, true), 4), lc (mk (G, false), 4), lc (mk (D, false), 4), lc (mk (A, false), 4) }, 2);
        chd ("Kaskaden-Arp", "Arpeggiated Chords", "Treibend", E, true, "Moll (Aeolisch)", 140,
             { lc (mk (E, true), 4), lc (mk (C, false), 4), lc (mk (G, false), 4), lc (mk (D, false), 4) }, 5);
        chd ("Progressive Puls", "Psytrance Chords", "Hypnotisch", A, true, "Moll (Aeolisch)", 138,
             { lc (mk (A, true), 8), lc (mk (F, false), 4), lc (mk (G, false), 4) }, 1);
        chd ("Moll-Quinte (Einzelakkord)", "Einzelne Akkorde", "Dunkel", Fs, true, "Moll (Aeolisch)", 145,
             { lc (mk (Fs, true, 0, 1), 16) }, 0);

        // ---------------- Melodie + Akkorde ----------------
        {
            Preset x; x.name = "Psy-Hymne (Melodie + Akkorde)"; x.genre = "Psytrance"; x.mood = "Euphorisch"; x.root = Fs; x.minor = true;
            x.scale = "Moll (Aeolisch)"; x.bpm = 142; x.kind = KBoth; x.rhythm = 1;
            x.chords = { lc (mk (Fs, true), 4), lc (mk (D, false), 4), lc (mk (A, false), 4), lc (mk (E, false), 4) };
            x.melody = line ({ { 73, 2 }, { 69, 2 }, { 66, 2 }, { 69, 2 }, { 73, 4 }, { 76, 4 },
                               { 74, 2 }, { 69, 2 }, { 66, 2 }, { 69, 2 }, { 74, 4 }, { 78, 4 },
                               { 76, 2 }, { 73, 2 }, { 69, 2 }, { 73, 2 }, { 76, 4 }, { 81, 4 },
                               { 80, 4 }, { 76, 4 }, { 71, 4 }, { 68, 4 } });
            v.push_back (x);
        }
        {
            Preset x; x.name = "Filmmoment (Melodie + Akkorde)"; x.genre = "Cinematic"; x.mood = "Melancholisch"; x.root = D; x.minor = true;
            x.scale = "Moll (Aeolisch)"; x.bpm = 100; x.kind = KBoth; x.rhythm = 0;
            x.chords = { lc (mk (D, true), 8), lc (mk (As, false), 4), lc (mk (C, false), 4) };
            x.melody = line ({ { 69, 8 }, { 74, 8 },  { 72, 4 }, { 69, 4 }, { 65, 8 },  { 70, 6 }, { 69, 2 }, { 65, 8 },  { 67, 4 }, { 64, 4 }, { 72, 8 } });
            v.push_back (x);
        }
        gen::appendGenerated (v);   // 11.12.: viele weitere eigene Folgen und Melodien, für alle Genres
        return v;
    }();
    return p;
}

// ---------------------------------------------------------------- Analyse
// Tonart aus Tonhöhen (Dauer gewichtet), Krumhansl-Profile
struct KeyGuess { int root = 0; bool minor = true; };
inline KeyGuess guessKey (const std::vector<LNote>& notes)
{
    static const double maj[12] = { 6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88 };
    static const double mnr[12] = { 6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17 };
    std::array<double, 12> h {};
    for (auto& n : notes) h[(size_t) posMod (n.note, 12)] += std::max (0.05, n.len);
    KeyGuess best;
    double bs = -1e18;
    for (int r = 0; r < 12; ++r)
        for (int m = 0; m < 2; ++m)
        {
            double s = 0.0;
            for (int k = 0; k < 12; ++k) s += h[(size_t) posMod (r + k, 12)] * (m ? mnr[k] : maj[k]);
            if (s > bs) { bs = s; best.root = r; best.minor = m == 1; }
        }
    return best;
}

inline bool detectToChord (const chord::Result& r, Chord& out)
{
    if (r.root < 0 || r.quality == 11) return false;
    out = Chord();
    out.root = r.root;
    switch (r.quality)
    {
        case 1: out.minor = true; break;
        case 2: out.kind = 1; out.minor = true; break;
        case 3: out.kind = 2; break;
        case 4: out.kind = 3; break;
        case 5: out.kind = 4; break;
        case 6: out.ext = 1; break;
        case 7: out.ext = 3; break;
        case 8: out.minor = true; out.ext = 1; break;
        case 9: out.kind = 1; out.minor = true; out.ext = 1; break;
        case 10: out.kind = 5; break;
        default: break;
    }
    if (r.bass >= 0 && r.bass != r.root) out.bass = r.bass;
    return true;
}

enum TrackRole { RMelody = 0, RChords, RBass, RArp, REmpty };
inline const char* roleName (int r)
{
    static const char* n[] = { "Melodie", "Akkorde", "Bassline (aussortiert)", "Arpeggio", "leer" };
    return n[std::clamp (r, 0, 4)];
}

struct TrackInfo { int role = REmpty; int notes = 0; double avgPitch = 0.0; double poly = 0.0; };

// Rolle einer Spur: viele gleichzeitige Töne = Akkorde; einstimmig und tief = Bassline; einstimmig + schnelle Akkordtöne = Arpeggio
inline TrackInfo classify (const std::vector<LNote>& t)
{
    TrackInfo info;
    info.notes = (int) t.size();
    if (t.empty()) return info;
    double sum = 0.0;
    for (auto& n : t) sum += n.note;
    info.avgPitch = sum / (double) t.size();
    // Polyphonie: Anteil Noten, die zusammen mit mind. zwei anderen starten
    int inChord = 0;
    for (size_t i = 0; i < t.size(); ++i)
    {
        int same = 0;
        for (size_t j = 0; j < t.size(); ++j) if (i != j && std::abs (t[i].start - t[j].start) < 0.07) ++same;
        if (same >= 2) ++inChord;
    }
    info.poly = (double) inChord / (double) t.size();
    if (info.poly >= 0.5) { info.role = RChords; return info; }
    int lo = 127, hi = 0;
    for (auto& n : t) { lo = std::min (lo, n.note); hi = std::max (hi, n.note); }
    if (info.avgPitch < 52.0 && hi < 64) { info.role = RBass; return info; }
    // Arpeggio: kurze, gleichmäßige Noten
    double shortN = 0;
    for (auto& n : t) if (n.len <= 0.3) shortN += 1;
    info.role = (shortN / (double) t.size() > 0.8 && t.size() >= 12) ? RArp : RMelody;
    return info;
}

// Akkorde aus einer mehrstimmigen Spur: Gruppen gleichzeitig startender Noten
inline std::vector<LChord> chordsFrom (const std::vector<LNote>& t)
{
    std::vector<LNote> s (t);
    std::sort (s.begin(), s.end(), [] (const LNote& a, const LNote& b) { return a.start < b.start; });
    struct Grp { double start; std::vector<int> notes; double end; };
    std::vector<Grp> g;
    for (auto& n : s)
    {
        if (! g.empty() && std::abs (n.start - g.back().start) < 0.07) { g.back().notes.push_back (n.note); g.back().end = std::max (g.back().end, n.start + n.len); }
        else g.push_back ({ n.start, { n.note }, n.start + n.len });
    }
    std::vector<LChord> out;
    for (size_t i = 0; i < g.size(); ++i)
    {
        if (g[i].notes.size() < 2) continue;
        Chord c;
        if (! detectToChord (chord::detect (g[i].notes), c)) continue;
        double next = i + 1 < g.size() ? g[i + 1].start : g[i].end;
        double beats = std::max (0.5, next - g[i].start);
        beats = std::max (0.5, std::round (beats * 2.0) / 2.0);
        // gleicher Akkord direkt wiederholt (z. B. Stabs): zusammenfassen
        if (! out.empty() && out.back().chord.sameHarmony (c) && out.back().beats < 16.0) { out.back().beats += beats; continue; }
        out.push_back ({ c, beats });
    }
    for (auto& c : out) c.chord.len = chordplus::codeForBeats (c.beats);
    if (out.size() > 16) out.resize (16);
    return out;
}

struct Analysis
{
    std::vector<TrackInfo> tracks;
    std::vector<LNote> melody;
    std::vector<LChord> chords;
    int bassTracks = 0;
    KeyGuess key;
    bool hasMelody() const { return ! melody.empty(); }
    bool hasChords() const { return ! chords.empty(); }
};

// mehrere Spuren -> Melodie (höchste einstimmige Spur bzw. Arpeggio), Akkorde (mehrstimmige Spur), Bass aussortiert
inline Analysis analyze (const std::vector<std::vector<LNote>>& tracks)
{
    Analysis a;
    int melT = -1, chT = -1;
    double melPitch = -1.0;
    for (size_t i = 0; i < tracks.size(); ++i)
    {
        auto info = classify (tracks[i]);
        a.tracks.push_back (info);
        if (info.role == RBass) { ++a.bassTracks; continue; }
        if (info.role == RChords && chT < 0) chT = (int) i;
        if ((info.role == RMelody || info.role == RArp) && info.avgPitch > melPitch) { melPitch = info.avgPitch; melT = (int) i; }
    }
    if (chT >= 0) a.chords = chordsFrom (tracks[(size_t) chT]);
    if (melT >= 0) a.melody = tracks[(size_t) melT];
    else if (chT >= 0)
    {
        // nur eine Akkordspur: Oberstimme als Melodie anbieten
        auto s = tracks[(size_t) chT];
        std::sort (s.begin(), s.end(), [] (const LNote& x, const LNote& y) { return x.start != y.start ? x.start < y.start : x.note > y.note; });
        for (size_t i = 0; i < s.size(); ++i) if (a.melody.empty() || std::abs (s[i].start - a.melody.back().start) > 0.07) a.melody.push_back (s[i]);
        if (a.melody.size() < 4) a.melody.clear();
    }
    std::vector<LNote> all;
    for (size_t i = 0; i < tracks.size(); ++i) if (a.tracks[i].role != RBass) all.insert (all.end(), tracks[i].begin(), tracks[i].end());
    a.key = guessKey (all);
    // auf den Anfang schieben (erster Takt)
    double first = 1e18;
    for (auto& n : a.melody) first = std::min (first, n.start);
    if (first < 1e17) { const double bar = std::floor (first / 4.0) * 4.0; for (auto& n : a.melody) n.start -= bar; }
    return a;
}

// ---------------------------------------------------------------- Laden (Transponieren / Tempo)
struct LoadOptions
{
    int transpose = 0;       // Halbtöne
    int octave = 0;          // Oktaven (nur Melodie)
    double timeScale = 1.0;  // 0.5 = doppelt so schnell, 2 = halb so schnell
};

// kürzeste Verschiebung von einer Tonart in die andere (-5..+6)
inline int shiftTo (int fromRoot, int toRoot) { int d = posMod (toRoot - fromRoot, 12); return d > 6 ? d - 12 : d; }

inline std::vector<LNote> melodyFor (const Preset& p, const LoadOptions& o)
{
    std::vector<LNote> out;
    for (auto n : p.melody)
    {
        n.note = std::clamp (n.note + o.transpose + 12 * o.octave, 0, 127);
        n.start *= o.timeScale;
        n.len *= o.timeScale;
        out.push_back (n);
    }
    return out;
}

inline std::vector<Chord> chordsFor (const Preset& p, const LoadOptions& o)
{
    std::vector<Chord> out;
    for (auto c : p.chords)
    {
        Chord ch = c.chord;
        ch.root = posMod (ch.root + o.transpose, 12);
        if (ch.bass >= 0) ch.bass = posMod (ch.bass + o.transpose, 12);
        ch.len = chordplus::codeForBeats (c.beats * o.timeScale);
        ch.locked = false;
        out.push_back (ch);
    }
    return out;
}

// ---------------------------------------------------------------- Filter
struct Filter
{
    int list = 0;               // 0 = Melodien, 1 = Akkorde
    std::string genre;          // leer = alle
    std::string mood;           // leer = alle
    int keyRoot = -1;           // -1 = alle
    int bpmBand = 0;            // 0 alle, 1 < 125, 2 125-139, 3 140-154, 4 155+
    bool favOnly = false;
};
inline bool inBpmBand (int bpm, int band)
{
    switch (band)
    {
        case 1: return bpm < 125;
        case 2: return bpm >= 125 && bpm < 140;
        case 3: return bpm >= 140 && bpm < 155;
        case 4: return bpm >= 155;
        default: return true;
    }
}
inline bool matches (const Preset& p, const Filter& f, bool isFav)
{
    const bool forList = f.list == 0 ? (p.kind == KMelody || p.kind == KBoth) : (p.kind == KChords || p.kind == KBoth);
    if (! forList) return false;
    if (! f.genre.empty() && p.genre != f.genre) return false;
    if (! f.mood.empty() && p.mood != f.mood) return false;
    if (f.keyRoot >= 0 && p.root != f.keyRoot) return false;
    if (! inBpmBand (p.bpm, f.bpmBand)) return false;
    if (f.favOnly && ! isFav) return false;
    return true;
}
} // namespace psy::library
