#pragma once
// Skalen-Bibliothek – reines C++, ohne JUCE.
#include <array>
#include <string>
#include <vector>

namespace psy
{

struct Scale
{
    const char* name;
    std::vector<int> steps; // Halbtöne ab Grundton, aufsteigend, beginnt mit 0
};

inline const std::vector<Scale>& allScales()
{
    static const std::vector<Scale> scales = {
        // --- Gängige Skalen ---
        { "Dur (Ionisch)",              { 0, 2, 4, 5, 7, 9, 11 } },
        { "Moll (Aeolisch)",            { 0, 2, 3, 5, 7, 8, 10 } },
        { "Moll-Pentatonik",            { 0, 3, 5, 7, 10 } },
        { "Dur-Pentatonik",             { 0, 2, 4, 7, 9 } },
        { "Blues",                      { 0, 3, 5, 6, 7, 10 } },
        { "Dur-Blues",                  { 0, 2, 3, 4, 7, 9 } },
        { "Harmonisch Moll",            { 0, 2, 3, 5, 7, 8, 11 } },
        { "Melodisch Moll",             { 0, 2, 3, 5, 7, 9, 11 } },
        // --- Kirchentonarten (Psy-Favorit: Phrygisch) ---
        { "Phrygisch",                  { 0, 1, 3, 5, 7, 8, 10 } },
        { "Phrygisch-Dur",              { 0, 1, 4, 5, 7, 8, 10 } },
        { "Dorisch",                    { 0, 2, 3, 5, 7, 9, 10 } },
        { "Lydisch",                    { 0, 2, 4, 6, 7, 9, 11 } },
        { "Mixolydisch",                { 0, 2, 4, 5, 7, 9, 10 } },
        { "Lokrisch",                   { 0, 1, 3, 5, 6, 8, 10 } },
        // --- Psy / Orientalisch / Exotisch ---
        { "Ungarisch Moll",             { 0, 2, 3, 6, 7, 8, 11 } },
        { "Doppelt Harmonisch",         { 0, 1, 4, 5, 7, 8, 11 } },
        { "Persisch",                   { 0, 1, 4, 5, 6, 8, 11 } },
        { "Neapolitanisch Moll",        { 0, 1, 3, 5, 7, 8, 11 } },
        { "Arabisch (Maqam Hijaz)",     { 0, 1, 4, 5, 7, 8, 10 } },
        { "Jüdisch (Ahava Raba)",       { 0, 1, 4, 5, 7, 8, 10 } },
        { "Zigeuner-Moll (Rumänisch)",  { 0, 2, 3, 6, 7, 9, 10 } },
        { "Spanisch 8-Ton",             { 0, 1, 3, 4, 5, 6, 8, 10 } },
        { "Orientalisch",               { 0, 1, 4, 5, 6, 9, 10 } },
        { "Ungarisch Dur",              { 0, 3, 4, 6, 7, 9, 10 } },
        { "Enigmatisch",                { 0, 1, 4, 6, 8, 10, 11 } },
        { "Neapolitanisch Dur",         { 0, 1, 3, 5, 7, 9, 11 } },
        { "Harmonisch Dur",             { 0, 2, 4, 5, 7, 8, 11 } },
        // --- Modi von Harmonisch & Melodisch Moll ---
        { "Lokrisch #6",                { 0, 1, 3, 5, 6, 9, 10 } },
        { "Ionisch #5",                 { 0, 2, 4, 5, 8, 9, 11 } },
        { "Dorisch #4 (Ukrainisch)",    { 0, 2, 3, 6, 7, 9, 10 } },
        { "Lydisch #2",                 { 0, 3, 4, 6, 7, 9, 11 } },
        { "Superlokrisch bb7",          { 0, 1, 3, 4, 6, 8, 9 } },
        { "Dorisch b2",                 { 0, 1, 3, 5, 7, 9, 10 } },
        { "Lydisch Übermäßig",          { 0, 2, 4, 6, 8, 9, 11 } },
        { "Lydisch Dominant",           { 0, 2, 4, 6, 7, 9, 10 } },
        { "Mixolydisch b6",             { 0, 2, 4, 5, 7, 8, 10 } },
        { "Lokrisch #2",                { 0, 2, 3, 5, 6, 8, 10 } },
        { "Alteriert (Superlokrisch)",  { 0, 1, 3, 4, 6, 8, 10 } },
        // --- Pentatonik-Varianten & Japanisch ---
        { "Ägyptisch (Sus-Pent.)",      { 0, 2, 5, 7, 10 } },
        { "Hirajoshi",                  { 0, 2, 3, 7, 8 } },
        { "In-Sen",                     { 0, 1, 5, 7, 10 } },
        { "Iwato",                      { 0, 1, 5, 6, 10 } },
        { "Kumoi",                      { 0, 2, 3, 7, 9 } },
        { "Balinesisch (Pelog)",        { 0, 1, 3, 7, 8 } },
        // --- Symmetrisch & Sonstige ---
        { "Ganzton",                    { 0, 2, 4, 6, 8, 10 } },
        { "Vermindert (HT-GT)",         { 0, 1, 3, 4, 6, 7, 9, 10 } },
        { "Vermindert (GT-HT)",         { 0, 2, 3, 5, 6, 8, 9, 11 } },
        { "Übermäßig",                  { 0, 3, 4, 7, 8, 11 } },
        { "Bebop Dominant",             { 0, 2, 4, 5, 7, 9, 10, 11 } },
        { "Chromatisch",                { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 } },
    };
    return scales;
}

// Index einer Skala über ihren Namen (für Standardwerte und Presets), -1 wenn unbekannt
inline int scaleIndexByName (const std::string& name)
{
    const auto& s = allScales();
    for (size_t i = 0; i < s.size(); ++i)
        if (name == s[i].name) return (int) i;
    return -1;
}

inline const std::array<const char*, 12>& noteNames()
{
    static const std::array<const char*, 12> names = { "C", "C#/Db", "D", "D#/Eb", "E", "F",
                                                       "F#/Gb", "G", "G#/Ab", "A", "A#/Bb", "B" };
    return names;
}

inline std::string midiNoteName (int note)
{
    static const char* n[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    if (note < 0 || note > 127) return "-";
    return std::string (n[note % 12]) + std::to_string (note / 12 - 2); // Cubase: C3 = 60
}

} // namespace psy
