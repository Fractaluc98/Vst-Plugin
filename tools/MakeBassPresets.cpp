// Erzeugt src/core/BassPresets.h: 50 eigene Bassline-Presets aus dem gelernten Generator (BassStyles.h).
// Kein Original-Material – jedes Preset ist ein neu erzeugtes Pattern.
#include "../src/core/BassStyles.h"
#include <cstdio>
#include <set>
#include <string>
using namespace psy;

int main()
{
    const char* names[50] = {
        "Eiskristall Roller", "Fraktal Puls", "Nordlicht Drive", "Gletscher Stampf", "Kristall Gewitter",
        "Polar Motor", "Frostbiss", "Schneesturm Loop", "Prisma Roll", "Sonnenwind",
        "Tiefsee Pumpe", "Neon Zahnrad", "Quantenschritt", "Spiegelwelt", "Hexenkessel",
        "Turbinenherz", "Glasfaser", "Mondfinsternis", "Kometenschweif", "Eisbrecher",
        "Dunkle Materie", "Orbit Taumel", "Fraktal Treppe", "Sternenstaub", "Vulkan Unterboden",
        "Offbeat Atem", "Offbeat Schatten", "Offbeat Wüste", "Offbeat Frost", "Offbeat Pendel",
        "Offbeat Hypnose", "Broken Kristall", "Broken Signal", "Broken Spirale", "Broken Kaskade",
        "Broken Schaltkreis", "Broken Zickzack", "Broken Echo", "Broken Labyrinth", "Broken Gravitation",
        "Triole Galopp", "Triole Derwisch", "Triole Karussell", "Triole Sandsturm", "Triole Mantra",
        "Triole Nebel", "Triole Uhrwerk", "Triole Zauber", "Triole Raumschiff", "Triole Lawine" };
    const std::vector<std::vector<int>> scales {
        { 0, 1, 3, 5, 7, 8, 10 },    // Phrygisch
        { 0, 2, 3, 5, 7, 8, 11 },    // Harmonisch Moll
        { 0, 1, 4, 5, 7, 8, 10 },    // Phrygisch Dominant
        { 0, 2, 3, 6, 7, 8, 11 },    // Ungarisch Moll
        { 0, 2, 3, 5, 7, 8, 10 } };  // Natürlich Moll

    std::printf ("#pragma once\n// Automatisch erzeugt von tools/MakeBassPresets.cpp – eigene Presets aus dem gelernten Generator.\n");
    std::printf ("#include <vector>\nnamespace psy {\nstruct BassPreset { const char* name; int style; bool triplets; const char* pattern; };\n");
    std::printf ("inline const std::vector<BassPreset>& bassPresets()\n{\n    static const std::vector<BassPreset> p {\n");
    std::set<std::string> seen;
    uint32_t seed = 9001;
    for (int i = 0; i < 50; ++i)
    {
        BassSettings s;
        s.style = i < 25 ? 0 : i < 31 ? 1 : i < 40 ? 2 : 3;
        s.length = s.style == 3 ? 24 : 32;
        s.scaleSteps = scales[(size_t) (i % 5)];
        s.melody = 0.2f + 0.65f * (float) ((i * 37) % 10) / 9.0f;
        s.beatShift = (i % 4 == 1) ? 0.7f : (i % 4 == 3) ? 0.3f : 0.0f;
        s.ratchet = (i % 3 == 2) ? 0.6f : (i % 5 == 0) ? 0.25f : 0.0f;
        s.bar2 = (i % 3 == 0) ? 2 : 1;
        s.fillType = (i % 6 == 4) ? 1 : 0;
        s.velRandom = 0.15f;
        s.staccato = 0.2f;
        Pattern pat;
        std::string str;
        do { pat = bass::build (s, seed++); if (i % 7 == 3) applyGlideShare (pat, 0.35f, seed); str = pat.serialise(); }
        while (seen.count (str));
        seen.insert (str);
        std::printf ("        { \"%s\", %d, %s, \"%s\" },\n", names[i], s.style, s.style == 3 ? "true" : "false", str.c_str());
    }
    std::printf ("    };\n    return p;\n}\n} // namespace psy\n");
}
