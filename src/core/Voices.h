#pragma once
#include <algorithm>
// STIMMEN: bis zu 5 gleichzeitige Melodie-Schichten mit eigenem Tempo und eigener Loop-Länge (Polyrhythmus/Polymeter).
// Jede Stimme baut beim Tastendruck ein Motiv (Struktur!) und verändert es bei jeder Wiederholung ein wenig (Entwicklung).
//  Schnelle Melodie – Schritte/Terzen um deine Note, bewertet wie im Dialog (Intelligenz <-> Chaos)
//  Spiegel          – Stimme 1 gespiegelt um deine Note (negative DNA)
//  Parallel         – Stimme 1 im Intervall (Terz, Quarte, Quinte, Sexte, Oktave) darüber
//  Echo             – Stimme 1, ein paar Steps versetzt
//  Begleitung       – Dreiklang deiner Note, ruhig gebrochen
//  Puls             – Grundton-Puls (Rolling), Dichte = wie viele Steps
#include "Dialog.h"
#include <random>
#include <vector>

namespace psy::voices
{
constexpr int numVoices = 5;

enum Type { FastMelody = 0, Mirror, Parallel, Echo, Accomp, Pulse, NumTypes };

inline const std::vector<const char*>& typeNames()
{
    static const std::vector<const char*> n = { "Schnelle Melodie", "Spiegel von 1", "Parallel zu 1", "Echo von 1", "Begleitung", "Puls (Grundton)" };
    return n;
}
inline const std::vector<const char*>& intervalNames()
{
    static const std::vector<const char*> n = { "Terz", "Quarte", "Quinte", "Sexte", "Oktave" };
    return n;
}

struct Settings
{
    bool on = true;
    int type = FastMelody;
    int loopLen = 16;       // Steps pro Loop (Polymeter: z. B. 16 gegen 12)
    float prob = 1.0f;      // Wahrscheinlichkeit pro Note
    float density = 0.8f;   // wie viele Steps eine Note bekommen
    float chaos = 0.3f;
    int interval = 0;       // für Parallel
    int octave = 0;
};

// Motiv: Tonhöhen pro Step, -1 = Pause
inline std::vector<int> buildMotif (int root, const Settings& s, const Key& key, uint32_t seed, const std::vector<int>& lead)
{
    std::mt19937 rng (seed);
    std::uniform_real_distribution<float> uni (0.0f, 1.0f);
    const int len = std::max (1, s.loopLen);
    std::vector<int> m ((size_t) len, -1);
    auto restAt = [&] (int i)
    {
        if (i == 0) return false;                                  // auf der Eins immer ein Ton
        return uni (rng) > s.density;
    };
    switch (s.type)
    {
        case FastMelody:
        {
            int prev = root;
            for (int i = 0; i < len; ++i)
            {
                if (restAt (i)) continue;
                const bool last = i == len - 1;
                prev = i == 0 ? root : dialog::nextNote (prev, root, 0, key, 9, last, s.chaos, rng, 1, 7);
                m[(size_t) i] = prev;
            }
            // Struktur: zweite Hälfte = leicht veränderte Wiederholung der ersten
            if (len >= 8)
                for (int i = len / 2; i < len; ++i)
                    if (uni (rng) > 0.35f + 0.5f * s.chaos) m[(size_t) i] = m[(size_t) (i - len / 2)];
            break;
        }
        case Mirror:
        case Parallel:
        case Echo:
        {
            if (lead.empty()) break;
            static const int ivDeg[] = { 2, 3, 4, 5, 7 };
            for (int i = 0; i < len; ++i)
            {
                const int src = s.type == Echo ? lead[(size_t) ((i - 3 + (int) lead.size() * 8) % (int) lead.size())]
                                               : lead[(size_t) (i % (int) lead.size())];
                if (src < 0) continue;
                if (s.type == Mirror)
                    m[(size_t) i] = key.degreeToNote (2 * key.nearestDegree (root) - key.nearestDegree (src));
                else if (s.type == Parallel)
                    m[(size_t) i] = key.degreeToNote (key.nearestDegree (src) + ivDeg[std::clamp (s.interval, 0, 4)]);
                else
                    m[(size_t) i] = src;
                if (uni (rng) > s.density + 0.15f && i > 0) m[(size_t) i] = -1;
            }
            break;
        }
        case Accomp:
        {
            const int d = key.nearestDegree (root);
            const int tones[] = { key.degreeToNote (d), key.degreeToNote (d + 2), key.degreeToNote (d + 4), key.degreeToNote (d + 2) };
            for (int i = 0; i < len; ++i)
            {
                if (restAt (i)) continue;
                m[(size_t) i] = tones[i % 4];
            }
            break;
        }
        default:   // Puls
            for (int i = 0; i < len; ++i)
            {
                if (restAt (i) || (i % 4 == 0 && i > 0 && uni (rng) < 0.6f)) continue;   // Platz für die Kick
                m[(size_t) i] = root + ((uni (rng) < s.chaos * 0.4f) ? 12 : 0);
            }
            break;
    }
    for (auto& x : m) if (x != -1) x = std::clamp (x, 0, 127);   // Rand des MIDI-Bereichs (Taste ganz unten/oben)
    return m;
}

// Entwicklung: bei jeder Wiederholung ein paar Töne ändern (Stärke ~ Chaos), der Anfang bleibt als Anker
inline void evolve (std::vector<int>& m, int root, const Settings& s, const Key& key, std::mt19937& rng)
{
    if (s.type != FastMelody || m.size() < 2) return;
    std::uniform_real_distribution<float> uni (0.0f, 1.0f);
    const int changes = (int) std::round (1.0f + 3.0f * s.chaos);
    for (int c = 0; c < changes; ++c)
    {
        const size_t i = 1 + rng() % (m.size() - 1);
        if (m[i] < 0) { if (uni (rng) < s.density * 0.5f) m[i] = m[i - 1] >= 0 ? m[i - 1] : root; continue; }
        int prev = root;
        for (size_t k = i; k-- > 0;) if (m[k] >= 0) { prev = m[k]; break; }
        m[i] = std::clamp (dialog::nextNote (prev, root, 0, key, 9, i + 1 == m.size(), s.chaos, rng, 1, 5), 0, 127);
    }
}
} // namespace psy::voices
