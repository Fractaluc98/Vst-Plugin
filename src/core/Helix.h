#pragma once
// HELIX – musikalischer Generator auf der Tonleiter-Spirale. Eine gehaltene Taste ist der Grundton.
//  Spirale  – wie bisher: die Tonleiter als Arp-Vorrat (nur mit ARP).
//  Pitch    – jeder Schritt kann einen neuen Skalenton spielen (Intervall-Bereich, Richtung, Oktav-Bereich,
//             Noten-Wahrscheinlichkeit, Wiederholung, Dichte).
//  Rhythmic – die Tonhöhe bleibt, der Rhythmus wandert (Tempo, Gate, Swing, Velocity-Welle, Rolls, Wahrscheinlichkeit).
//  Dual     – Stimme A läuft die Helix hinauf, Stimme B die gespiegelte hinunter (eigenes Tempo, Oktave, Intervall).
// Zeit in Beats. Ein Zyklus = 4 Takte; jeder weitere Durchlauf (pass) windet sich neu weiter.
#include "Theory.h"
#include <algorithm>
#include <cmath>
#include <random>
#include <vector>

namespace psy::helix
{
enum Mode { Spiral = 0, Pitch, Rhythmic, Dual };

inline const std::vector<const char*>& modeNames()
{
    static const std::vector<const char*> n = { "Spirale (wie bisher, mit ARP)", "Pitch Helix", "Rhythmic Helix", "Dual Helix" };
    return n;
}
inline const std::vector<const char*>& directionNames()
{
    static const std::vector<const char*> n = { "Aufwärts", "Abwärts", "Pendel", "Zufall" };
    return n;
}

struct Settings
{
    int mode = Pitch;
    int direction = 0;          // 0 auf, 1 ab, 2 Pendel, 3 Zufall
    int octRange = 2;           // 1..4
    int interval = 3;           // größter Schritt in Skalen-Stufen (Stimme A)
    float noteProb = 1.0f;      // Chance, dass eine Note wirklich klingt
    float repetition = 0.2f;    // Pitch/Dual: Ton bleibt gleich · Rhythmic: Rolls
    float density = 0.75f;      // Anteil der Schritte mit Note
    double stepBeats = 0.25;    // Tempo Stimme A
    float gate = 0.6f;          // Anteil der Schrittlänge
    float swing = 0.0f;         // 0..0.5 Schritt
    float velCurve = 0.5f;      // Velocity-Welle entlang der Helix
    float rhythmProb = 0.8f;    // Rhythmic: Chance pro Schritt
    // Dual: Stimme B
    double stepBeatsB = 0.5;
    int octA = 0, octB = 0;
    int intervalB = 2;
    uint32_t seed = 1;
    int pass = 0;
    double cycleBeats = 16.0;
};

struct Event { double start = 0.0, length = 0.25; int note = 60; float vel = 0.8f; int voice = 0; int ratchet = 1; };

namespace detail
{
    inline float uni (std::mt19937& r) { return std::uniform_real_distribution<float> (0.0f, 1.0f) (r); }

    // eine Stimme: Schritte im Raster, Tonhöhe wandert in Skalen-Stufen auf der Spirale
    inline void voice (std::vector<Event>& out, int rootNote, const Key& key, const Settings& s, int v,
                       double step, int dir, int maxInt, int octShift, bool movePitch, std::mt19937& r)
    {
        const int n = std::max (1, key.size());
        const int rootDeg = key.nearestDegree (rootNote + 12 * octShift);
        const int span = std::clamp (s.octRange, 1, 4) * n;
        // Spirale: bei aufwärts von Grundton bis span, abwärts gespiegelt
        const int lo = dir < 0 ? rootDeg - span : rootDeg;
        const int hi = dir < 0 ? rootDeg : rootDeg + span;
        int deg = dir < 0 ? hi : lo;
        int pend = dir < 0 ? -1 : 1;
        const int steps = std::max (1, (int) std::floor (s.cycleBeats / step + 1e-6));
        maxInt = std::clamp (maxInt, 1, 7);
        for (int i = 0; i < steps; ++i)
        {
            const double t = i * step;
            const bool onBeat = std::abs (t - std::round (t)) < 1e-6;
            // Dichte: auf Zählzeiten fast immer, sonst nach Regler
            const float dens = movePitch ? s.density : s.rhythmProb;
            const bool sound = (i == 0) || uni (r) < (onBeat ? std::min (1.0f, dens + 0.25f) : dens);
            if (! sound) continue;
            if (movePitch && i > 0 && uni (r) >= s.repetition)
            {
                const int mv = 1 + (int) (uni (r) * (float) maxInt) % maxInt;
                int d = s.direction == 3 && v == 0 ? (uni (r) < 0.5f ? 1 : -1) : (s.direction == 2 && v == 0 ? pend : (dir < 0 ? -1 : 1));
                int nd = deg + d * mv;
                if (s.direction == 2 && v == 0)
                {
                    if (nd > hi) { pend = -1; nd = hi - (nd - hi); }
                    if (nd < lo) { pend = 1;  nd = lo + (lo - nd); }
                }
                // Spirale: oben angekommen -> neu winden (eine Spannweite zurück)
                while (nd > hi) nd -= span;
                while (nd < lo) nd += span;
                deg = std::clamp (nd, lo, hi);
            }
            if (uni (r) >= s.noteProb && i > 0) continue;   // Noten-Wahrscheinlichkeit
            Event e;
            e.start = t;
            if (s.swing > 0.0f && (i % 2) == 1) e.start += s.swing * step;
            e.length = std::max (0.02, step * std::clamp ((double) s.gate, 0.05, 1.0));
            e.note = std::clamp (key.degreeToNote (deg), 0, 127);
            // Velocity-Welle: folgt der Drehung der Helix (eine Umdrehung pro Takt)
            const float wave = 0.5f + 0.5f * (float) std::sin (2.0 * 3.14159265 * t / 4.0);
            e.vel = std::clamp ((onBeat ? 0.95f : 0.8f) * (1.0f - 0.5f * s.velCurve + 0.5f * s.velCurve * wave), 0.1f, 1.0f);
            e.voice = v;
            if (! movePitch && uni (r) < s.repetition * 0.6f) e.ratchet = 2 + (int) (uni (r) * 3.0f) % 3;   // Rolls
            out.push_back (e);
        }
    }
}

inline std::vector<Event> render (int rootNote, const Settings& s, const Key& key)
{
    std::vector<Event> out;
    if (s.mode == Spiral) return out;
    std::mt19937 r (s.seed * 2246822519u + (uint32_t) s.pass * 3266489917u + 7u);
    const int dirA = s.direction == 1 ? -1 : 1;
    switch (s.mode)
    {
        case Pitch:    detail::voice (out, rootNote, key, s, 0, s.stepBeats, dirA, s.interval, 0, true, r); break;
        case Rhythmic: detail::voice (out, rootNote, key, s, 0, s.stepBeats, 1, 1, 0, false, r); break;
        default:       // Dual: A hinauf, B gespiegelt hinunter
            detail::voice (out, rootNote, key, s, 0, s.stepBeats, 1, s.interval, s.octA, true, r);
            detail::voice (out, rootNote, key, s, 1, s.stepBeatsB, -1, s.intervalB, s.octB, true, r);
            break;
    }
    std::stable_sort (out.begin(), out.end(), [] (const Event& a, const Event& b) { return a.start < b.start; });
    // gleiche Tonhöhe darf sich nicht überlappen (keine hängenden/doppelten Noten)
    for (size_t i = 0; i < out.size(); ++i)
        for (size_t j = i + 1; j < out.size() && out[j].start < out[i].start + out[i].length; ++j)
            if (out[j].note == out[i].note && out[i].length > 0.0)
            {
                if (out[j].start - out[i].start < 1e-6) { out[j].length = 0.0; out[j].start = out[i].start; }   // doppelt: einmal spielen
                else out[i].length = out[j].start - out[i].start;
            }
    out.erase (std::remove_if (out.begin(), out.end(), [] (const Event& e) { return e.length <= 0.0; }), out.end());
    return out;
}
} // namespace psy::helix
