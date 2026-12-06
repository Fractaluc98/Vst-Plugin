#pragma once
// Arp-Bänke (eigene Factory-Presets für den Step-Arp), gruppiert wie in Serum.
// Kurzschrift pro Step:  N = weiter, P = zurück, S = gleich, Z = Zufall, A = Akkord, - = Pause, _ = halten
//   Zusätze:  ^ / v = Oktave hoch / runter,  :32 :16 :8 :4 :16t :8t :32t = eigenes Tempo,  ?60 = Chance 60 %
#include "StepArp.h"
#include <sstream>
#include <string>
#include <vector>

namespace psy
{
struct ArpBank
{
    const char* category;
    const char* name;
    int shape;          // ArpMode (Hoch, Runter, ...)
    int rate;           // Index in die Tempo-Liste (1/4 .. 1/32 T)
    float gate;
    int shift, range, transMode;
    const char* steps;
};

inline const std::vector<ArpBank>& arpBanks()
{
    // rate: 0 1/4, 1 1/8, 2 1/8T, 3 1/16, 4 1/16T, 5 1/32, 6 1/32T
    static const std::vector<ArpBank> b = {
        { "Basis",           "Init",                0, 3, 0.50f, 0, 0, 0, "N N N N N N N N" },
        { "Basis",           "Hoch-Runter 16",      2, 3, 0.50f, 0, 0, 0, "N N N N N N N N N N N N N N N N" },
        { "Basis",           "5 Töne 8 Steps",      0, 3, 0.55f, 0, 0, 0, "N N N N N S P P" },
        { "Psy / Hitech",    "Rolling 16tel",       0, 3, 0.45f, 0, 0, 0, "N N N N N N N N N N N N N N N N" },
        { "Psy / Hitech",    "Offbeat-Pumpe",       0, 3, 0.40f, 0, 0, 0, "- N - N - N - N" },
        { "Psy / Hitech",    "Galopp",              0, 3, 0.45f, 0, 0, 0, "N - N N N - N N" },
        { "Psy / Hitech",    "Hitech-Stotter",      0, 3, 0.40f, 0, 0, 0, "N N:32 N:32 N - N:32 N:32 N" },
        { "Psy / Hitech",    "Fill-Wirbel",         0, 3, 0.40f, 0, 0, 0, "N:32 N:32 N:32 N:32 N N N N^" },
        { "Psy / Hitech",    "Triolen-Treppe",      0, 4, 0.50f, 0, 0, 0, "N N N N N N N N N N N N" },
        { "Psy / Hitech",    "Stotter-Kaskade",     1, 5, 0.40f, 1, 3, 0, "N N N N N N N N" },
        { "Melodisch",       "Pendel",              0, 3, 0.55f, 0, 0, 0, "N P N P N P N P" },
        { "Melodisch",       "Oktav-Funken",        0, 3, 0.45f, 0, 0, 0, "N N^ N N^ N Nv N N^" },
        { "Melodisch",       "Spiegel-Treppe",      2, 3, 0.50f, 0, 0, 0, "N N N N N N N N N N N N N N N N" },
        { "Melodisch",       "Treppauf (Shift)",    0, 3, 0.50f, 1, 4, 0, "N N N N" },
        { "Melodisch",       "Wellen (Shift)",      0, 3, 0.50f, 2, 3, 2, "N N N N N N" },
        { "Melodisch",       "Doppelschlag",        0, 3, 0.50f, 0, 0, 0, "S S N N S S N N" },
        { "Rhythmus",        "Akkord-Stabs",        0, 3, 0.30f, 0, 0, 0, "A - - A - A - -" },
        { "Rhythmus",        "Gitarren-Strum",      0, 3, 0.80f, 0, 0, 0, "N:32 N:32 N:32 N:32 _ _ - -" },
        { "Rhythmus",        "Echo-Halten",         0, 3, 0.60f, 0, 0, 0, "N _ N _ N _ N N" },
        { "Rhythmus",        "Zufalls-Funken",      0, 3, 0.40f, 0, 0, 0, "Z Z?60 Z Z?40 Z Z?70 Z Z?50" },
        { "Rhythmus",        "Morse",               5, 3, 0.35f, 0, 0, 0, "N N - N - - N N N - N - N - - -" },
    };
    return b;
}

inline int parseRateToken (const std::string& t)
{
    if (t == "4") return 0; if (t == "8") return 1; if (t == "8t") return 2; if (t == "16") return 3;
    if (t == "16t") return 4; if (t == "32") return 5; if (t == "32t") return 6;
    return -1;
}

// Kurzschrift -> Steps; liefert die Anzahl Steps
inline int parseArpSteps (const char* text, ArpStepDef* out)
{
    std::istringstream in (text);
    std::string tok;
    int n = 0;
    while (in >> tok && n < kMaxArpSteps)
    {
        ArpStepDef d;
        size_t i = 0;
        switch (tok[i++])
        {
            case 'N': d.action = (int) ArpAction::Next; break;
            case 'P': d.action = (int) ArpAction::Prev; break;
            case 'S': d.action = (int) ArpAction::Same; break;
            case 'Z': d.action = (int) ArpAction::Random; break;
            case 'A': d.action = (int) ArpAction::Chord; break;
            case '_': d.action = (int) ArpAction::Tie; break;
            default:  d.action = (int) ArpAction::Rest; break;
        }
        while (i < tok.size())
        {
            const char c = tok[i++];
            if (c == '^') d.oct += 1;
            else if (c == 'v') d.oct -= 1;
            else if (c == ':' || c == '?')
            {
                size_t j = i;
                while (j < tok.size() && tok[j] != ':' && tok[j] != '?' && tok[j] != '^' && tok[j] != 'v') ++j;
                const std::string v = tok.substr (i, j - i);
                if (c == ':') d.rate = parseRateToken (v);
                else d.chance = std::clamp (std::atoi (v.c_str()) / 100.0f, 0.0f, 1.0f);
                i = j;
            }
        }
        out[n++] = d;
    }
    return std::max (1, n);
}
} // namespace psy
