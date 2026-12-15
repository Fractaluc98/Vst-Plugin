#pragma once
// MIDI-Bearbeitung ausgewählter Noten (9.12.2026, Referenz: Cubase-Info-Zeile mit dem Mausrad).
// Reine Funktionen ohne JUCE: Länge, Velocity und Tonhöhe der ausgewählten Steps ändern.
//  - Länge: Cubase-Format Takt.Beat.16tel.Tick (120 Ticks pro 16tel). Das Mausrad ändert die Stelle unter der Maus.
//    Nur das Ende ändert sich, nie der Start. Ohne vorhandenen Glide endet die Note spätestens an der nächsten Note.
//  - Velocity: 1..127, relativ für alle ausgewählten Noten.
//  - Tonhöhe: Skalenbindung an = eine Skalenstufe pro Raste; aus = ein Halbton pro Raste (Töne außerhalb der Skala möglich).
// Länge und Velocity markieren die Note als „von Hand“ (Vorrang vor den Bassline-Ausgaberegeln).
#include "Pattern.h"
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace psy::noteedit
{
constexpr int kTicksPer16th = 120;                    // Cubase: 480 Ticks pro Viertel
constexpr double kTickBeats = 1.0 / 480.0;

// Länge in Beats -> "Takt.Beat.16tel.Tick" (4/4)
inline std::string lengthText (double beats)
{
    long ticks = std::lround (std::max (0.0, beats) * 480.0);
    const long bars = ticks / 1920; ticks %= 1920;
    const long bts = ticks / 480;   ticks %= 480;
    const long six = ticks / 120;   ticks %= 120;
    return std::to_string (bars) + "." + std::to_string (bts) + "." + std::to_string (six) + "." + std::to_string (ticks);
}

// Text -> Beats. "Takt.Beat.16tel.Tick" (auch kürzer, von hinten gelesen nicht – von vorne: 0.0.1.0) oder eine Zahl in Steps.
inline bool parseLength (const std::string& text, double stepBeats, double& beatsOut)
{
    std::vector<long> parts; std::string cur;
    int dots = 0;
    for (char c : text) { if (c == '.') ++dots; }
    if (dots < 2)   // einfache Zahl = Steps (bisheriges Verhalten der Info-Leiste)
    {
        try { beatsOut = std::stod (text) * stepBeats; } catch (...) { return false; }
        return beatsOut > 0.0;
    }
    for (char c : text)
    {
        if (c == '.') { if (cur.empty()) cur = "0"; parts.push_back (std::stol (cur)); cur.clear(); }
        else if (c >= '0' && c <= '9') cur += c;
        else if (c != ' ') return false;
    }
    parts.push_back (cur.empty() ? 0 : std::stol (cur));
    while (parts.size() < 4) parts.push_back (0);
    const long t = parts[0] * 1920 + parts[1] * 480 + parts[2] * 120 + parts[3];
    beatsOut = (double) t / 480.0;
    return beatsOut > 0.0;
}

// Stelle 0 = Takt, 1 = Beat, 2 = 16tel, 3 = Tick -> Schritt in Beats
inline double segmentBeats (int segment)
{
    static const double b[4] = { 4.0, 1.0, 0.25, kTickBeats };
    return b[std::clamp (segment, 0, 3)];
}

// Vor einer relativen Änderung: noch nicht bearbeitete Noten übernehmen den GESPIELTEN Wert (Bassline-Regeln
// wie Velocity 127 / Länge 0,925), damit das Mausrad – wie in Cubase – vom angezeigten Wert aus zählt.
inline void adoptPlayed (Pattern& p, const Pattern& played, const std::vector<int>& sel, bool velocity, bool length)
{
    for (int i : sel)
    {
        if (i < 0 || i >= p.length() || i >= played.length() || p.steps[(size_t) i].manual) continue;
        if (velocity) p.steps[(size_t) i].velocity = played.steps[(size_t) i].velocity;
        if (length)   p.steps[(size_t) i].gate = played.steps[(size_t) i].gate;
    }
}

// Länge aller ausgewählten Noten um deltaBeats ändern (relativ, wie Cubase bei Mehrfachauswahl)
inline int changeLength (Pattern& p, const std::vector<int>& sel, double deltaBeats, double stepBeats)
{
    int changed = 0;
    if (stepBeats <= 0.0) return 0;
    for (int i : sel)
    {
        if (i < 0 || i >= p.length() || ! p.steps[(size_t) i].on) continue;
        auto& s = p.steps[(size_t) i];
        const double minSteps = kTickBeats / stepBeats;
        double maxSteps = 16.0;
        if (! s.legato) maxSteps = std::min (maxSteps, (double) p.distanceToNextNote (i));   // kein ungewollter Glide
        const double now = (double) s.gate;
        const double next = std::clamp (now + deltaBeats / stepBeats, minSteps, std::max (minSteps, maxSteps));
        if (std::abs (next - now) < 1e-9) continue;
        s.gate = (float) next;
        s.manual = true;
        ++changed;
    }
    return changed;
}

// 15.12.: Länge in Rasterschritten ändern und dabei auf das Raster einrasten (z. B. 1/32 = 0.125 Beats)
inline int changeLengthGrid (Pattern& p, const std::vector<int>& sel, int notches, double gridBeats, double stepBeats)
{
    int changed = 0;
    if (stepBeats <= 0.0 || gridBeats <= 0.0 || notches == 0) return 0;
    const double q = gridBeats / stepBeats;   // Raster in Steps
    for (int i : sel)
    {
        if (i < 0 || i >= p.length() || ! p.steps[(size_t) i].on) continue;
        auto& s = p.steps[(size_t) i];
        double maxSteps = 16.0;
        if (! s.legato) maxSteps = std::min (maxSteps, (double) p.distanceToNextNote (i));
        const double now = (double) s.gate;
        double next = (std::round (now / q) + notches) * q;
        next = std::clamp (next, q, std::max (q, maxSteps));
        if (std::abs (next - now) < 1e-9) continue;
        s.gate = (float) next;
        s.manual = true;
        ++changed;
    }
    return changed;
}

// Länge aller ausgewählten Noten auf einen Wert setzen (Eingabe in der Info-Leiste)
inline int setLength (Pattern& p, const std::vector<int>& sel, double beats, double stepBeats)
{
    int changed = 0;
    for (int i : sel)
    {
        if (i < 0 || i >= p.length() || ! p.steps[(size_t) i].on || stepBeats <= 0.0) continue;
        auto& s = p.steps[(size_t) i];
        s.gate = (float) std::clamp (beats / stepBeats, kTickBeats / stepBeats, 16.0);
        s.manual = true;
        ++changed;
    }
    return changed;
}

inline int velocity127 (float v) { return std::clamp ((int) std::lround (v * 127.0f), 1, 127); }

// Velocity relativ ändern (1..127); Roll-Unterwerte werden mitverschoben
inline int changeVelocity (Pattern& p, const std::vector<int>& sel, int delta)
{
    int changed = 0;
    for (int i : sel)
    {
        if (i < 0 || i >= p.length() || ! p.steps[(size_t) i].on) continue;
        auto& s = p.steps[(size_t) i];
        const int now = velocity127 (s.velocity);
        const int next = std::clamp (now + delta, 1, 127);
        if (next != now || ! s.manual)
        {
            s.velocity = (float) next / 127.0f;
            if (s.subSet)
                for (auto& v : s.sub) v = std::clamp (v + (float) (next - now) / 127.0f, 1.0f / 127.0f, 1.0f);
            s.manual = true;
            ++changed;
        }
    }
    return changed;
}

inline int setVelocity (Pattern& p, const std::vector<int>& sel, int value)
{
    int changed = 0;
    for (int i : sel)
        if (i >= 0 && i < p.length() && p.steps[(size_t) i].on)
        {
            auto& s = p.steps[(size_t) i];
            s.velocity = (float) std::clamp (value, 1, 127) / 127.0f;
            s.manual = true;
            ++changed;
        }
    return changed;
}

// MIDI-Note eines Steps
inline int noteOf (const Step& s, const Key& key, int baseDegree) { return key.degreeToNote (baseDegree + s.degree) + s.chroma; }

// Größte Skalenstufe, deren Ton <= midi ist
inline int floorDegree (const Key& key, int midi)
{
    int d = key.nearestDegree (midi);
    while (key.degreeToNote (d) > midi) --d;
    while (key.degreeToNote (d + 1) <= midi) ++d;
    return d;
}

// Step auf eine MIDI-Note setzen. Skalenton -> chroma 0; sonst nächste Stufe darunter + Halbton-Versatz.
inline void setNote (Step& s, const Key& key, int baseDegree, int midi)
{
    const int d = floorDegree (key, midi);
    s.degree = d - baseDegree;
    s.chroma = midi - key.degreeToNote (d);
}

// Tonhöhe relativ ändern. scaleLock an: eine Skalenstufe pro Raste (ein Halbton-Ton springt auf den nächsten Skalenton
// in Drehrichtung); aus: ein Halbton pro Raste. Grenzen 0..127 – wer anstößt, bleibt stehen.
inline int changePitch (Pattern& p, const std::vector<int>& sel, int dir, bool scaleLock, const Key& key, int baseDegree)
{
    int changed = 0;
    if (dir == 0) return 0;
    for (int i : sel)
    {
        if (i < 0 || i >= p.length() || ! p.steps[(size_t) i].on) continue;
        auto& s = p.steps[(size_t) i];
        const int now = noteOf (s, key, baseDegree);
        int target = now;
        if (scaleLock)
        {
            const int steps = std::abs (dir), sign = dir > 0 ? 1 : -1;
            int d = s.chroma == 0 ? baseDegree + s.degree : (sign > 0 ? floorDegree (key, now) : floorDegree (key, now) + 1);
            // aus einem Halbton-Ton zählt schon der erste Skalenton in Drehrichtung als Schritt
            int k = s.chroma == 0 ? 0 : 1;
            if (s.chroma != 0 && sign > 0) d += 1;
            if (s.chroma != 0 && sign < 0) d -= 1;
            for (; k < steps; ++k) d += sign;
            target = key.degreeToNote (d);
        }
        else target = now + dir;
        if (target < 0 || target > 127 || target == now) continue;
        setNote (s, key, baseDegree, target);
        ++changed;
    }
    return changed;
}
}
