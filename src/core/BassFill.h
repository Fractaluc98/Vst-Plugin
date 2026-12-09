#pragma once
// Bass-Fill (Phase 2, 9.12.2026): eigenständige musikalische Fill-Logik für die Bassline.
// Rhythmus, Tonhöhe, Velocity und Spannung entstehen gemeinsam (nicht nur andere Tonhöhen für vorhandene Noten).
// Regeln:
//  - verändert ausschließlich die Steps im Bereich [begin, end) – davor und danach bleibt alles bitgleich
//  - Kick-Plätze (erster Step jedes Beats) werden nie belegt
//  - von Hand bearbeitete (manual) und gesperrte (locked) Noten bleiben unberührt
//  - Raster-unabhängig: Steps pro Beat kommen von außen (1/16 = 4, 1/32 = 8, Triolen = 3)
//  - gleicher Seed + gleiche Einstellungen = gleiches Ergebnis (Zufall nur über den Seed)
#include "Pattern.h"
#include <algorithm>
#include <cstdint>
#include <random>
#include <string>
#include <vector>

namespace psy
{
namespace bassfill
{
enum Character { Melodic = 0, Rhythmic, Rising, Falling, Octaves, Rolls, StopGo, kCharacters };

inline const char* characterName (int c)
{
    static const char* n[] = { "Melodisch", "Rhythmisch", "Steigend", "Fallend", "Oktavsprünge", "Rolls", "Stop-and-Go" };
    return n[std::clamp (c, 0, (int) kCharacters - 1)];
}

// Auswahlfeld „Bass-Fill“ (fillTypeNames): 0 Aus, 1 Zufall (nur auf ausdrücklichen Wunsch), 2..8 alte Namen, 9..15 neue Charaktere.
// Liefert den Charakter, -1 = Aus.
inline int characterFromFillType (int fillType, uint32_t seed)
{
    if (fillType <= 0) return -1;
    if (fillType >= 9) return std::clamp (fillType - 9, 0, (int) kCharacters - 1);
    if (fillType == 1) return (int) ((seed * 2654435761u >> 8) % (uint32_t) kCharacters);   // Zufall: bewusst gewählt, per Seed reproduzierbar
    static const int legacy[] = { Falling, Rising, Octaves, StopGo, Melodic, Falling, Rolls };   // Typ 2..8
    return legacy[std::clamp (fillType, 2, 8) - 2];
}

struct Params
{
    int character = Melodic;
    int stepsPerBeat = 4;     // aus dem Raster: 1/16 = 4, 1/32 = 8, 1/8-Triole = 3
    int scaleSize = 7;        // Töne pro Oktave der Skala
    int homeDegree = 0;       // Grundton (Stufe) der Bassline
    uint32_t seed = 1;
};

// Fill-Bereich „am Ende“: die letzten `beats` Beats eines Patterns (oder Takt-Endes)
inline int regionBegin (int endStep, int beats, int stepsPerBeat) { return std::max (0, endStep - std::max (1, beats) * std::max (1, stepsPerBeat)); }

struct Result { int notes = 0; int rolls = 0; std::string text; };

namespace detail
{
struct Rng
{
    std::mt19937 r;
    explicit Rng (uint32_t s) : r (s) {}
    float u() { return (float) (r() >> 8) / 16777216.0f; }
};
inline bool isKick (int i, int spb) { return i % spb == 0; }
}

// Fill in [begin, end) schreiben. Kick-Plätze, manual und locked bleiben unberührt.
inline Result apply (Pattern& p, int begin, int end, const Params& prm)
{
    Result res;
    const int spb = std::max (1, prm.stepsPerBeat);
    begin = std::clamp (begin, 0, p.length());
    end = std::clamp (end, begin, p.length());
    if (end - begin < 1) return res;
    const int n = std::max (1, prm.scaleSize);
    const int lo = prm.homeDegree;
    const int top = std::min (4, n - 1);
    const int total = end - begin;
    const int ch = std::clamp (prm.character, 0, (int) kCharacters - 1);
    detail::Rng rng (prm.seed ^ (uint32_t) (ch * 7919 + 17));

    // Slots = freie Steps (nicht Kick, nicht manuell/gesperrt); sie werden zuerst geleert
    std::vector<int> slots;
    for (int i = begin; i < end; ++i)
    {
        auto& s = p.steps[(size_t) i];
        if (detail::isKick (i, spb) || s.locked || s.manual) continue;
        s = Step {};
        slots.push_back (i);
    }
    if (slots.empty()) { res.text = "Fill: keine freien Plätze im Bereich (Kick/Handwerte geschützt)"; return res; }

    const int nb = (total + spb - 1) / spb;
    const int m = spb - 1;   // freie Plätze pro Beat (ohne Kick)

    // Reihenfolge, in der ein Beat sich füllt: zuerst die Offbeat-Mitte, dann zum Beatende hin
    std::vector<int> prio;
    if (m > 0)
    {
        const int mid = spb / 2;
        if (mid >= 1) prio.push_back (mid);
        for (int k = spb - 1; k >= 1; --k) if (k != mid) prio.push_back (k);
    }
    // Anzahl belegter Plätze im Beat b (Verdichtung nach hinten), je Charakter anderer Verlauf
    auto level = [&] (int b) -> int
    {
        if (m <= 0) return 0;
        const float u = nb > 1 ? (float) b / (float) (nb - 1) : 1.0f;
        float l;
        switch (ch)
        {
            case Rhythmic: l = 1.0f + u * (float) (m - 1); break;
            case Rising:   l = 1.0f + u * (float) (m - 1); break;
            case Falling:  l = 1.0f + u * (float) (m - 1); break;
            case Octaves:  l = (float) m; break;                    // durchgehend 16tel
            case Rolls:    l = 2.0f + 0.5f * u * (float) (m - 2); break;
            case StopGo:   l = (b % 2 == 0) ? (float) m : 2.0f; break;
            default:       l = 2.0f + 0.8f * u * (float) (m - 2); break;
        }
        return std::clamp ((int) std::lround (l), 1, m);
    };
    auto isOn = [&] (int b, int k)
    {
        if (k < 1 || k > m) return false;
        const int L = level (b);
        for (int x = 0; x < L && x < (int) prio.size(); ++x) if (prio[(size_t) x] == k) return true;
        return false;
    };

    // Noten-Plan: welche Slots spielen
    struct Note { int idx; int b; int k; float t; };
    std::vector<Note> plan;
    for (int i : slots)
    {
        const int j = i - begin, b = j / spb, k = j % spb;
        if (! isOn (b, k)) continue;
        plan.push_back ({ i, b, k, total > 1 ? (float) j / (float) (total - 1) : 1.0f });
    }
    if (plan.empty()) plan.push_back ({ slots.back(), (slots.back() - begin) / spb, (slots.back() - begin) % spb, 1.0f });

    // Stop-and-Go: nach je zwei Noten eine Pause, am Ende ein dichter Schlusslauf
    if (ch == StopGo)
    {
        std::vector<Note> q;
        int c = 0;
        for (auto& nt : plan)
        {
            const bool lastBeat = nt.b == nb - 1;
            if (! lastBeat && c % 3 == 2) { ++c; continue; }
            q.push_back (nt); ++c;
        }
        if (! q.empty()) plan = q;
    }

    // Töne
    std::vector<int> deg (plan.size(), lo);
    const int cnt = (int) plan.size();
    int cur = lo + (int) (rng.u() * 2.0f);
    for (int a = 0; a < cnt; ++a)
    {
        const float f = cnt > 1 ? (float) a / (float) (cnt - 1) : 1.0f;
        switch (ch)
        {
            case Rising:  deg[(size_t) a] = lo + (int) std::lround (f * (float) top); break;
            case Falling: deg[(size_t) a] = lo + (int) std::lround ((1.0f - f) * (float) top); break;
            case Octaves: deg[(size_t) a] = lo + ((a % 2 == 0) ? 0 : n); break;
            case Rhythmic: deg[(size_t) a] = lo + ((a % 3 == 2 && top >= 4) ? 4 : 0); break;
            case Rolls:   deg[(size_t) a] = lo + ((a >= cnt - 2 && top >= 2) ? 0 : (a % 2 == 0 ? 0 : std::min (top, 2))); break;
            case StopGo:  deg[(size_t) a] = lo + ((a % 2 == 0) ? 0 : std::min (top, 4)); break;
            default:
            {
                const float x = rng.u();
                cur += x < 0.45f ? 1 : x < 0.8f ? -1 : 0;
                cur = std::clamp (cur, lo, lo + top);
                deg[(size_t) a] = cur;
            }
        }
    }
    // Übergang zur Eins: letzte Note führt zum Grundton zurück (Leitton von oben bzw. unten, oder Grundton selbst)
    {
        const bool below = rng.u() < 0.35f;
        int& last = deg.back();
        switch (ch)
        {
            case Rising:  last = lo + top; break;                         // Spannung bleibt oben, löst sich auf der Eins
            case Octaves: last = lo; break;
            case Rolls:   last = lo; break;
            case Rhythmic: last = lo; break;
            default:      last = below ? lo - 1 : lo + std::min (1, top); break;
        }
    }

    // Schreiben
    const float stdGate = 0.925f;
    std::vector<int> rollIdx;
    for (int a = 0; a < cnt; ++a)
    {
        auto& s = p.steps[(size_t) plan[(size_t) a].idx];
        const auto& nt = plan[(size_t) a];
        s.on = true; s.degree = deg[(size_t) a]; s.gate = stdGate;
        s.velocity = std::clamp (0.72f + 0.28f * nt.t, 0.1f, 1.0f);
        const bool lastBeat = nt.b == nb - 1;
        if (ch == Rolls && nb >= 1 && lastBeat && nt.k >= 1) { s.ratchet = 4; rollIdx.push_back (nt.idx); }
        else if ((ch == Rhythmic || ch == Rising || ch == StopGo) && lastBeat && a == cnt - 1) { s.ratchet = 2; rollIdx.push_back (nt.idx); }
        else if (ch == Falling && lastBeat && a >= cnt - 2) { s.ratchet = -2; rollIdx.push_back (nt.idx); }
    }
    // Roll-Velocity: durchgehende Rampe über alle Roll-Noten (steigend, bei Falling fallend)
    {
        int total_ = 0;
        for (int i : rollIdx) total_ += std::abs (p.steps[(size_t) i].ratchet);
        int c = 0;
        for (int i : rollIdx)
        {
            auto& s = p.steps[(size_t) i];
            const int r = std::abs (s.ratchet);
            s.subSet = true;
            for (int k = 0; k < 4; ++k)
            {
                const int cc = std::min (c + std::min (k, r - 1), std::max (0, total_ - 1));
                const float t = total_ > 1 ? (float) cc / (float) (total_ - 1) : 1.0f;
                s.sub[(size_t) k] = s.ratchet < 0 ? 1.0f - 0.55f * t : 0.3f + 0.7f * t;
            }
            s.velocity = s.sub[(size_t) (r - 1)];
            c += r;
        }
    }
    res.notes = cnt; res.rolls = (int) rollIdx.size();
    res.text = std::string ("Fill ") + characterName (ch) + ": " + std::to_string (cnt) + " Noten" + (res.rolls ? ", " + std::to_string (res.rolls) + " Rolls" : std::string());
    return res;
}

// Platzierung: Takt-Enden nach „Fill wo“ (0 = am Ende, 1 = alle 2 Takte, 2 = jeder Takt). barSteps = Steps pro Takt.
inline std::vector<int> barEnds (int patternLength, int barSteps, int where)
{
    std::vector<int> out;
    const int bars = std::max (1, patternLength / std::max (1, barSteps));
    const int every = where == 2 ? 1 : where == 1 ? 2 : bars;
    for (int bar = every - 1; bar < bars; bar += every) out.push_back (std::min (patternLength, (bar + 1) * barSteps));
    return out;
}

// Alle Fills eines Patterns nach den Einstellungen (Fill-Länge 1..4 Beats; „Am Ende“ = nur der letzte Bereich)
inline Result applyAtBarEnds (Pattern& p, const Params& base, int beats, int barSteps, int where)
{
    Result all;
    for (int e : barEnds (p.length(), barSteps, where))
    {
        const int b = regionBegin (e, std::clamp (beats, 1, 4), base.stepsPerBeat);
        Params q = base; q.seed = base.seed + (uint32_t) e * 977u;
        const auto r = apply (p, b, e, q);
        all.notes += r.notes; all.rolls += r.rolls; all.text = r.text;
    }
    return all;
}
} // namespace bassfill
} // namespace psy
