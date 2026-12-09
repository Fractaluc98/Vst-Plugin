#pragma once
// ENGINE-EINSTELLUNGEN (Entwicklungsplan Phase A5): gemeinsame Einstellungen aller neuen Engines.
// - Modus (Profil), Eingriffsstärke, Mut und Seed sind Host-Parameter (meProfile, meStrength, meCourage, meSeed);
//   die Detail-Einstellungen (Gewichte der Bewertungskriterien) liegen versioniert im Projektzustand („engSettings“).
// - Feste Größe, ohne Speicheranforderung kopierbar (Übergabe an den Audio-Thread über psy::Exchange).
// - Speicherformat: eine Textzeile nur aus Ganzzahlen (Gewichte in Promille) -> auf allen Plattformen gleich.
// Phase A: noch ohne Wirkung auf die Ausgabe (Melody Engine Phase 1 bleibt unverändert); Wirkung ab Phase B.
#include "Density.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <sstream>
#include <string>

namespace psy::engine
{
enum Profile { Preserve = 0, Interpret, Transform, NumProfiles };
inline const char* const* profileNames() { static const char* n[] = { "Bewahren", "Interpretieren", "Verwandeln" }; return n; }

// Bewertungskriterien (Reihenfolge = Speicherformat, neue nur hinten anhängen)
enum Criterion { CScale = 0, CChord, CDistance, CContour, CInterval, CVoicing, CMetric, CTension, CRepeat, NumCriteria };

constexpr int kSettingsVersion = 1;

struct EngineSettings
{
    int profile = Interpret;
    int strength = 500;   // Promille (0..1000), Eingriffsstärke innerhalb des Profils
    int courage = 0;      // Promille (0..1000), Mut: Zufall/Abweichung erlaubt
    uint32_t seed = 1;
    std::array<int, NumCriteria> weights { 1000, 1000, 1000, 1000, 1000, 1000, 1000, 1000, 1000 };   // Promille, 0..4000

    bool operator== (const EngineSettings& o) const
    {
        return profile == o.profile && strength == o.strength && courage == o.courage && seed == o.seed && weights == o.weights;
    }
    bool operator!= (const EngineSettings& o) const { return ! (*this == o); }
    bool isDefault() const { return *this == EngineSettings {}; }
    double strength01() const { return strength / 1000.0; }
    double courage01() const { return courage / 1000.0; }
};

inline EngineSettings clamped (EngineSettings s)
{
    s.profile = std::clamp (s.profile, 0, (int) NumProfiles - 1);
    s.strength = std::clamp (s.strength, 0, 1000);
    s.courage = std::clamp (s.courage, 0, 1000);
    s.seed = std::max<uint32_t> (1u, s.seed);
    for (auto& w : s.weights) w = std::clamp (w, 0, 4000);
    return s;
}

inline uint64_t hashOf (const EngineSettings& s)
{
    using psy::density::mix;
    uint64_t h = mix (0x454e47ull ^ (uint64_t) kSettingsVersion);
    h = mix (h ^ (uint64_t) s.profile); h = mix (h ^ (uint64_t) s.strength); h = mix (h ^ (uint64_t) s.courage); h = mix (h ^ (uint64_t) s.seed);
    for (int w : s.weights) h = mix (h ^ (uint64_t) (uint32_t) w);
    return h;
}

// "ES <version> <profil> <stärke> <mut> <seed> <anzahl> <gewicht>..."
inline std::string serialise (const EngineSettings& s)
{
    std::string out = "ES " + std::to_string (kSettingsVersion) + ' ' + std::to_string (s.profile) + ' ' + std::to_string (s.strength) + ' '
                      + std::to_string (s.courage) + ' ' + std::to_string (s.seed) + ' ' + std::to_string ((int) NumCriteria);
    for (int w : s.weights) out += ' ' + std::to_string (w);
    return out;
}

// tolerant: fehlende Werte = Standard, unbekannte zusätzliche Gewichte (neuere Version) werden ignoriert, alles begrenzt.
// false = kein gültiger Datensatz (dann bleibt out unverändert)
inline bool parse (const std::string& text, EngineSettings& out)
{
    std::istringstream in (text);
    std::string tag; int version = 0;
    if (! (in >> tag >> version) || tag != "ES" || version < 1) return false;
    EngineSettings s;
    long long seed = 1;
    int n = 0;
    if (in >> s.profile >> s.strength >> s.courage >> seed) s.seed = (uint32_t) std::clamp<long long> (seed, 1, 0xffffffffLL);
    if (in >> n)
        for (int i = 0; i < n; ++i)
        {
            int w = 0;
            if (! (in >> w)) break;
            if (i < NumCriteria) s.weights[(size_t) i] = w;
        }
    out = clamped (s);
    return true;
}
} // namespace psy::engine
