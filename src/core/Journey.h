#pragma once
// STERN-REISE: eine gehaltene Taste spielt die Geschichte der zwei Pole als Klang.
//  1 Spirale         – die chromatische Skala windet sich zum Stern (12 Strahlen)
//  2 Mutter-Skalen + – Unisono, Chromatisch, Ganztöne, Vermindert, Übermäßig, Quarten, Tritonus, Quinten (aufwärts)
//  3 Spiegel −       – dieselben Mutter-Skalen gespiegelt (abwärts)
//  4 Quarten→Quinten – der Quartenkreis steigt durch den + Pol, kreuzt die leere Mitte und wird zum Quintenkreis
//  5 Dur & Moll      – entlang der Quinten jeder Dur-Akkord (+ Pol), im − Pol jeder Moll-Akkord
//  6 Terz-DNA        – zwei Terz-Stränge winden sich zur Mitte (♯), dann der Zwilling im Spiegel (♭)
//  7 Torus           – die Spitzen der Pole verbinden sich: weich atmende Dreiklänge, am Ende die leere Mitte
// Zeit in Beats (Viertel). Alles relativ zur gespielten Taste.
#include "Muster.h"
#include <cmath>
#include <vector>

namespace psy::journey
{
constexpr int numChapters = 7;

inline const std::vector<const char*>& chapterNames()
{
    static const std::vector<const char*> n = { "Spirale", "Mutter-Skalen", "Spiegel", "Quarten → Quinten", "Dur & Moll", "Terz-DNA", "Torus" };
    return n;
}

struct Event
{
    double start = 0.0;          // Beats
    double length = 0.25;        // Beats
    std::vector<int> notes;
    float velocity = 0.8f;       // 0..1 (wird auf Velocity Min/Max abgebildet)
    int chapter = 0;
    int ray = -1;                // 0..7 bei Mutter-Skalen
    int pole = 1;                // +1 / −1
    int index = 0;               // Position im Kapitel (für die Ansicht)
    int count = 1;               // Anzahl Ereignisse im Kapitel
    bool cluster = false;        // Zusammenklang
};

struct Settings
{
    double stepBeats = 0.5;      // Länge eines Schritts (1/8 = 0,5)
    int barsPerChapter = 0;      // 0 = natürliche Länge, sonst genau so viele Takte pro Kapitel
    unsigned chapterMask = 0x7f; // welche Kapitel laufen
    bool softCluster = true;     // Zusammenklänge auf höchstens 4 Töne begrenzen
    bool snap = false;           // in die Skala einrasten
};

namespace detail
{
    struct Raw { double steps; std::vector<int> notes; float vel; int ray; int pole; bool cluster; };

    inline std::vector<int> soft (std::vector<int> v, bool on)
    {
        if (! on || v.size() <= 4) return v;
        std::sort (v.begin(), v.end());
        std::vector<int> out;
        for (int k = 0; k < 4; ++k) out.push_back (v[(size_t) (k * (int) (v.size() - 1) / 3)]);
        out.erase (std::unique (out.begin(), out.end()), out.end());
        return out;
    }

    // Mutter-Skala als Zyklus-Folge: + Pol über der Taste, − Pol darunter (Spiegel)
    inline std::vector<int> motherScale (int root, int ray, int pole)
    {
        std::vector<int> out;
        const int len = cycleLength (ray);
        for (int i = 0; i < len; ++i)
        {
            const int pc = posMod (ray * i, 12);
            out.push_back (pole > 0 ? root + pc : root - pc);
        }
        out.push_back (root + pole * 12);   // zurück zum Ursprung, eine Oktave weiter
        return out;
    }

    inline std::vector<Raw> chapter (int c, int r, const Settings& s)
    {
        std::vector<Raw> out;
        auto note = [&] (int n, double st, float v, int ray = -1, int pole = 1) { out.push_back ({ st, { n }, v, ray, pole, false }); };
        auto chord = [&] (std::vector<int> ns, double st, float v, int ray = -1, int pole = 1) { out.push_back ({ st, soft (ns, s.softCluster), v, ray, pole, true }); };
        switch (c)
        {
            case 0:   // Spirale
                for (int i = 0; i <= 12; ++i) note (r + i, 1.0, i == 0 || i == 12 ? 1.0f : 0.72f + 0.02f * (float) i);
                chord ({ r, r + 12 }, 2.0, 0.85f);
                break;
            case 1:   // Mutter-Skalen +
            case 2:   // Spiegel −
            {
                const int pole = c == 1 ? 1 : -1;
                for (int ray = 0; ray < 8; ++ray)
                {
                    const auto sc = motherScale (r, ray, pole);
                    for (size_t i = 0; i < sc.size(); ++i) note (sc[i], 1.0, i == 0 ? 1.0f : 0.78f, ray, pole);
                    chord (sc, 2.0, 0.9f, ray, pole);
                }
                break;
            }
            case 3:   // Quarten steigen durch den + Pol, kreuzen die Mitte, werden im − Pol zu Quinten
            {
                for (int i = 0; i < 12; ++i) note (r + posMod (5 * i, 12), 1.0, i == 0 ? 1.0f : 0.8f, 5, 1);
                chord ({ r }, 2.0, 0.95f, -1, 1);               // die leere Mitte
                for (int i = 0; i < 12; ++i) note (r - posMod (5 * i, 12), 1.0, i == 0 ? 1.0f : 0.8f, 7, -1);
                chord ({ r - 12, r }, 2.0, 0.9f, 7, -1);
                break;
            }
            case 4:   // jeder Dur-Akkord entlang der Quinten, dann jeder Moll-Akkord im − Pol
            {
                for (int i = 0; i < 12; ++i)
                {
                    const int root = posMod (r + 7 * i, 12);
                    chord (chordNotes ({ root, false }, r), 2.0, i == 0 ? 1.0f : 0.82f, 7, 1);
                }
                for (int i = 0; i < 12; ++i)
                {
                    const int root = posMod (r + 9 + 7 * i, 12);   // parallele Moll-Tonarten, ebenfalls in Quinten
                    chord (chordNotes ({ root, true }, r - 12), 2.0, i == 0 ? 1.0f : 0.8f, 7, -1);
                }
                break;
            }
            case 5:   // Terz-DNA: groß/klein im Wechsel, gefaltet in zwei Oktaven; dann der gespiegelte Zwilling
            {
                for (int pole : { 1, -1 })
                {
                    int n = r;
                    for (int i = 0; i < 14; ++i)
                    {
                        note (n, 1.0, i % 2 == 0 ? 0.95f : 0.72f, i % 2 == 0 ? 4 : 3, pole);
                        n += pole * (i % 2 == 0 ? 4 : 3);
                        if (pole > 0 && n > r + 24) n -= 12;
                        if (pole < 0 && n < r - 24) n += 12;
                    }
                    chord ({ r, r + pole * 7 }, 2.0, 0.85f, -1, pole);
                }
                break;
            }
            default:  // Torus: L/R-Kette (Nachbar-Dreiklänge teilen zwei Töne) – atmet auf und ab
            {
                MusterSettings ms;
                ms.muster = Muster::Torus;
                ms.octaves = 2;
                Key k {};
                const auto seq = musterSequence (r, ms, k);
                const int chords = (int) seq.size() / 3;
                for (int i = 0; i + 2 < (int) seq.size(); i += 3)
                {
                    const float breath = 0.65f + 0.35f * (float) std::sin (3.14159265 * (double) (i / 3) / std::max (1, chords - 1));
                    chord ({ seq[(size_t) i], seq[(size_t) i + 1], seq[(size_t) i + 2] }, 2.0, breath, -1, (i / 3) % 2 == 0 ? 1 : -1);
                }
                chord ({ r - 12, r }, 4.0, 0.9f, -1, 1);       // alles klingt aus der leeren Mitte
                break;
            }
        }
        return out;
    }
}

inline double naturalChapterSteps (int c, int root = 60)
{
    double t = 0.0;
    Settings s;
    for (auto& e : detail::chapter (c, root, s)) t += e.steps;
    return t;
}

// Die ganze Reise (bzw. die aktiven Kapitel) als Ereignisse in Beats
inline std::vector<Event> build (int rootNote, const Settings& s, const Key& key)
{
    std::vector<Event> out;
    double t = 0.0;
    for (int c = 0; c < numChapters; ++c)
    {
        if ((s.chapterMask & (1u << c)) == 0) continue;
        const auto raw = detail::chapter (c, rootNote, s);
        double steps = 0.0;
        for (auto& e : raw) steps += e.steps;
        double unit = s.stepBeats;
        if (s.barsPerChapter > 0 && steps > 0.0) unit = 4.0 * s.barsPerChapter / steps;
        // natürliche Länge: Kapitel auf ganze Takte auffüllen (letzter Klang hält länger) -> passt ins Arrangement
        double padSteps = 0.0;
        if (s.barsPerChapter <= 0)
        {
            const double barSteps = 4.0 / unit;
            padSteps = std::ceil (steps / barSteps - 1e-6) * barSteps - steps;
        }
        int idx = 0;
        for (auto& e : raw)
        {
            Event ev;
            ev.start = t;
            ev.length = (e.steps + (idx == (int) raw.size() - 1 ? padSteps : 0.0)) * unit;
            for (int n : e.notes)
            {
                const int m = snapToKey (n, key, s.snap);
                if (m >= 0 && m <= 127 && std::find (ev.notes.begin(), ev.notes.end(), m) == ev.notes.end()) ev.notes.push_back (m);
            }
            ev.velocity = e.vel;
            ev.chapter = c;
            ev.ray = e.ray;
            ev.pole = e.pole;
            ev.index = idx++;
            ev.count = (int) raw.size();
            ev.cluster = e.cluster;
            t += ev.length;
            out.push_back (ev);
        }
    }
    return out;
}

inline double totalLength (const std::vector<Event>& ev)
{
    return ev.empty() ? 0.0 : ev.back().start + ev.back().length;
}
} // namespace psy::journey
