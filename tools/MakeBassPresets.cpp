// Erzeugt src/core/BassPresets.h: eigene Bassline-Presets aus dem gelernten Generator (BassStyles.h),
// sortiert in Unterkategorien von einfach nach komplex. Kein Original-Material.
#include "../src/core/BassStyles.h"
#include <cstdio>
#include <set>
#include <string>
using namespace psy;

struct Cat { const char* name; int count; int style; int tone; };

int main()
{
    const Cat cats[] = {
        { "Rolling - Flach",           6, 0, 0 },
        { "Rolling - Oktave Mitte",    8, 0, 1 },
        { "Rolling - Quinte & Oktave", 6, 0, 2 },
        { "Rolling - Melodisch",       8, 0, 3 },
        { "Rolling - Beat-Wechsel",    6, 0, 4 },
        { "Offbeat",                   6, 1, -1 },
        { "Broken",                    6, 2, -1 },
        { "Triolen",                   6, 3, -1 },
        { "Glitch",                    4, 0, -2 } };
    const char* names[] = {
        "Eiskristall Roller", "Gletscher Stampf", "Polar Motor", "Eisbrecher", "Tiefsee Pumpe", "Turbinenherz",
        "Fraktal Puls", "Nordlicht Drive", "Frostbiss", "Schneesturm Loop", "Kristallherz", "Neon Zahnrad", "Glasfaser", "Frostfunke",
        "Sonnenwind", "Spiegelwelt", "Mondfinsternis", "Kometenschweif", "Sternenstaub", "Aurora Puls",
        "Kristall Gewitter", "Prisma Roll", "Quantenschritt", "Hexenkessel", "Dunkle Materie", "Orbit Taumel", "Vulkan Unterboden", "Nebelwand",
        "Fraktal Treppe", "Schattenläufer", "Wüstenwind", "Planetenbahn", "Zeitsprung", "Lichtbrecher",
        "Atem", "Schatten", "Wüste", "Frost", "Pendel", "Hypnose",
        "Kristall", "Signal", "Spirale", "Kaskade", "Schaltkreis", "Zickzack",
        "Galopp", "Derwisch", "Karussell", "Sandsturm", "Mantra", "Uhrwerk",
        "Glitch Gewitter", "Glitch Raumschiff", "Glitch Lawine", "Glitch Labyrinth" };
    const std::vector<std::vector<int>> scales {
        { 0, 1, 3, 5, 7, 8, 10 },    // Phrygisch
        { 0, 2, 3, 5, 7, 8, 11 },    // Harmonisch Moll
        { 0, 1, 4, 5, 7, 8, 10 },    // Phrygisch Dominant
        { 0, 2, 3, 6, 7, 8, 11 },    // Ungarisch Moll
        { 0, 2, 3, 5, 7, 8, 10 } };  // Natürlich Moll

    std::printf ("#pragma once\n// Automatisch erzeugt von tools/MakeBassPresets.cpp – eigene Presets aus dem gelernten Generator.\n");
    std::printf ("#include <vector>\nnamespace psy {\nstruct BassPreset { const char* category; const char* name; int style; int tone; bool triplets; const char* pattern; const char* scale = nullptr; int rate = -1; };\n");
    std::printf ("inline const std::vector<BassPreset>& generatedBassPresets()\n{\n    static const std::vector<BassPreset> p {\n");
    std::set<std::string> seen;
    uint32_t seed = 5150;
    int ni = 0;
    for (const auto& c : cats)
        for (int k = 0; k < c.count; ++k, ++ni)
        {
            BassSettings s;
            s.style = c.style;
            s.length = s.style == 3 ? 24 : 32;
            s.scaleSteps = scales[(size_t) ((ni + k) % 5)];
            s.tone = c.tone >= 0 ? c.tone : (c.tone == -2 ? (k % 2 ? 1 : 3) : std::min (3, k % 4));   // Grooves: einfach -> komplex
            s.melody = 0.25f + 0.6f * (float) k / (float) std::max (1, c.count - 1);
            s.beatShift = 0.2f + 0.15f * (float) k;
            s.bar2 = k < c.count / 2 ? 1 : 2;
            s.staccato = 0.2f;
            s.velRandom = 0.1f;
            s.fillType = 0;
            if (c.tone == 0)   // Flach: Unterschied über Fills und Länge
            {
                static const int fills[] = { 0, 2, 4, 0, 6, 7 };
                s.fillType = fills[k];
                s.fillBeats = 1;
                s.bar2 = 0;
                if (k == 3) s.staccato = 0.65f;
            }
            else if (k % 4 == 3 && c.style != 3) { s.fillType = 2 + (k % 7); s.fillBeats = 1 + k % 2; }

            Pattern pat;
            std::string str;
            int guard = 0;
            do
            {
                pat = bass::build (s, seed++);
                if (c.tone == -2)
                {
                    std::mt19937 r (seed);
                    bass::addGlitch (pat, 4, r);
                    if (k >= 2) bass::addGlitch (pat, 4, r);
                }
                if (c.tone == 3 && (k == 5 || k == 7)) applyGlideShare (pat, 0.5f, seed);
                str = pat.serialise();
            } while (seen.count (str) && ++guard < 50);
            seen.insert (str);
            std::printf ("        { \"%s\", \"%s\", %d, %d, %s, \"%s\" },\n", c.name, names[ni], s.style, s.tone,
                         s.style == 3 ? "true" : "false", str.c_str());
        }
    std::printf ("    };\n    return p;\n}\n} // namespace psy\n");
    std::fprintf (stderr, "presets: %d, unique: %zu\n", ni, seen.size());
}
