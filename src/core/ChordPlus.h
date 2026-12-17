#pragma once
// ============================================================================
// Akkord-Section – Erweiterungen (Dezember 2026)
//
// Alles hier ist ZUSÄTZLICH zur bestehenden Akkord-Engine (Harmony.h, ChordFx.h).
// Jede Funktion ist so gebaut, dass die Standardwerte exakt den bisherigen Klang ergeben:
//   - Längen-Modus „Pro Akkord“      = bisherige Längen (Standard-Länge = Chord-Length-Knob)
//   - Spread 50 %                     = Voicing unverändert
//   - Melodie-Regler auf Standard     = bisherige „Melodie aus Akkorden“
//   - Übergänge „Aus“, Reise „Aus“    = nichts kommt dazu
// ============================================================================
#include "ChordFx.h"
#include "Harmony.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <random>
#include <vector>

namespace psy::chordplus
{
using chordfx::hash;
using chordfx::unit;

// ---------------------------------------------------------------- Längen
// Musikalische Längen (in Beats/Vierteln) für den stufenlosen Chord-Length-Knob und Min/Max
inline const std::array<double, 10>& lenSteps()
{
    static const std::array<double, 10> s { 0.5, 1.0, 1.5, 2.0, 3.0, 4.0, 6.0, 8.0, 12.0, 16.0 };
    return s;
}
inline const std::vector<const char*>& lenStepNames()
{
    static const std::vector<const char*> n { "1/8 Takt", "¼ Takt", "⅜ Takt", "½ Takt", "¾ Takt", "1 Takt", "1½ Takte", "2 Takte", "3 Takte", "4 Takte" };
    return n;
}
constexpr int numLenSteps = 10;
inline int knobToStep (float norm) { return std::clamp ((int) std::lround (norm * (numLenSteps - 1)), 0, numLenSteps - 1); }
inline float stepToKnob (int step) { return (float) std::clamp (step, 0, numLenSteps - 1) / (float) (numLenSteps - 1); }
inline double knobToBeats (float norm) { return lenSteps()[(size_t) knobToStep (norm)]; }
// alte Auswahl „Länge pro Akkord“ (½ Takt / 1 Takt / 2 Takte) -> Knob-Stufe
inline int stepOfOldChoice (int choice) { static const int m[] = { 3, 5, 7 }; return m[std::clamp (choice, 0, 2)]; }
// Beats -> nächster Längen-Code einer Akkordbox (1..7, siehe harmony::lenToBeats)
inline int codeForBeats (double beats)
{
    static const int codes[] = { 5, 1, 6, 2, 7, 3, 4 };
    int best = 2; double bd = 1e9;
    for (int c : codes) { const double d = std::abs (std::log2 (harmony::lenToBeats (c, 4.0) / std::max (0.25, beats))); if (d < bd) { bd = d; best = c; } }
    return best;
}

enum LenMode { LPerChord = 0, LFixed, LRandom, LPattern, LProgressive, NumLenModes };
inline const std::vector<const char*>& lenModeNames()
{
    static const std::vector<const char*> n { "Pro Akkord (wie eingestellt)", "Fest (alle gleich)", "Zufall", "Muster", "Progressiv" };
    return n;
}
inline const std::vector<const char*>& quantNames()
{
    static const std::vector<const char*> n { "1/16", "1/8", "¼ Takt (Schlag)", "½ Takt", "1 Takt" };
    return n;
}
inline double quantBeats (int q) { static const double b[] = { 0.25, 0.5, 1.0, 2.0, 4.0 }; return b[std::clamp (q, 0, 4)]; }

struct LenSettings
{
    int mode = LPerChord;
    double knobBeats = 4.0;   // Standard-Länge (Chord-Length-Knob)
    int minStep = 3, maxStep = 7;
    float intensity = 0.6f;   // Zufall: 0 = alle wie der Knob, 1 = frei zwischen Min und Max
    int quant = 2;            // Quantisierung (Index quantNames)
    bool vary = true;         // jede Runde neu
    uint32_t seed = 1;
};

inline double quantize (double beats, double q, double lo, double hi)
{
    double b = std::max (q, std::round (beats / q) * q);
    // Grenzen ebenfalls auf das Raster legen
    const double qlo = std::max (q, std::ceil (lo / q - 1e-9) * q), qhi = std::max (qlo, std::floor (hi / q + 1e-9) * q);
    return std::clamp (b, qlo, qhi);
}

// Längen aller Akkorde für eine bestimmte Runde (cycle). Gesperrte Akkorde behalten ihre eigene Länge.
// Ergebnis in Beats; deterministisch (gleiche Eingaben -> gleiche Längen).
template <size_t N>
inline int computeLens (const std::vector<Chord>& prog, const LenSettings& s, int cycle, std::array<double, N>& out)
{
    const int n = std::min ((int) prog.size(), (int) N);
    double lo = lenSteps()[(size_t) std::clamp (std::min (s.minStep, s.maxStep), 0, numLenSteps - 1)];
    double hi = lenSteps()[(size_t) std::clamp (std::max (s.minStep, s.maxStep), 0, numLenSteps - 1)];
    const double q = quantBeats (s.quant);
    const uint32_t cyc = s.vary ? (uint32_t) std::max (0, cycle) : 0u;
    for (int i = 0; i < n; ++i)
    {
        const auto& c = prog[(size_t) i];
        const double own = harmony::lenToBeats (c.len, s.knobBeats);
        double L = own;
        if (s.mode == LPerChord || (c.locked && c.len != 0)) { out[(size_t) i] = own; continue; }
        switch (s.mode)
        {
            case LFixed: L = s.knobBeats; break;
            case LRandom:
            {
                const uint32_t h = hash (s.seed * 2246822519u + cyc * 3266489917u + (uint32_t) i * 668265263u + 7u);
                if (unit (h) < s.intensity)
                {
                    // musikalisch: bevorzugt Stufen aus der Längen-Liste zwischen Min und Max
                    std::array<double, numLenSteps> cand {};
                    int nc = 0;
                    for (double b : lenSteps()) if (b >= lo - 1e-9 && b <= hi + 1e-9) cand[(size_t) nc++] = b;
                    L = nc > 0 ? cand[(size_t) ((h >> 8) % (uint32_t) nc)] : s.knobBeats;
                }
                else L = s.knobBeats;
                L = quantize (L, q, lo, hi);
                break;
            }
            case LPattern:
            {
                // rhythmische Muster relativ zum Knob (1 = Knob-Länge), z. B. lang-lang-kurz-kurz
                static const double pats[][4] = { { 1.0, 1.0, 0.5, 0.5 }, { 2.0, 1.0, 0.5, 0.5 }, { 1.5, 1.5, 1.0, 1.0 },
                                                  { 1.0, 0.5, 0.5, 1.0 }, { 0.5, 0.5, 1.0, 2.0 }, { 1.5, 1.5, 1.5, 0.5 } };
                const int which = (int) ((s.seed * 97u + 13u + cyc * 31u) % 6u);
                L = quantize (s.knobBeats * pats[which][i % 4], q, lo, hi);
                break;
            }
            case LProgressive:
            {
                // im Verlauf der Folge von lang nach kurz (jede 2. Runde zurück), geometrisch zwischen Max und Min
                const double t = n <= 1 ? 0.0 : (double) i / (double) (n - 1);
                const bool back = s.vary && (cyc % 2u) == 1u;
                const double tt = back ? 1.0 - t : t;
                L = quantize (hi * std::pow (lo / hi, tt), q, lo, hi);
                break;
            }
            default: break;
        }
        out[(size_t) i] = std::max (0.25, L);
    }
    return n;
}

// ---------------------------------------------------------------- Voicing
// neue Voicing-Arten werden hinter den bisherigen angehängt (Index 6, 7, 8)
enum ExtraVoicing { VClose = chordfx::NumVoicings, VRandom, VLeadTight, NumAllVoicings };
// „Intelligent“ (SmartVoicing: Farbe/Breite/Glätte) hinter allen bisherigen – bewusst NICHT in NumAllVoicings,
// damit die Würfel-Funktion (Zufall über NumAllVoicings) unverändert bleibt
constexpr int VSmart = NumAllVoicings;
inline const std::vector<const char*>& allVoicingNames()
{
    static const std::vector<const char*> n = [] {
        std::vector<const char*> v (chordfx::voicingNames());
        v.push_back ("Eng (Close Voicing)");
        v.push_back ("Zufall (jeder Akkord anders)");
        v.push_back ("Voice Leading streng (kleinste Bewegung)");
        v.push_back ("Intelligent (Farbe · Breite · Glätte)");
        return v;
    }();
    return n;
}

inline void sortUnique (std::vector<int>& v)
{
    std::sort (v.begin(), v.end());
    v.erase (std::unique (v.begin(), v.end()), v.end());
}

// Eng: alle Töne innerhalb einer Oktave über dem tiefsten Ton (Tonklassen bleiben)
inline std::vector<int> closeVoicing (std::vector<int> v)
{
    if (v.size() < 2) return v;
    std::sort (v.begin(), v.end());
    const int low = v.front();
    for (auto& x : v) while (x - low >= 12) x -= 12;
    sortUnique (v);
    return v;
}

// Stimmen so legen, dass sie sich vom vorigen Klang möglichst wenig bewegen (gleiche Tonklassen)
inline std::vector<int> leadTight (std::vector<int> v, const std::vector<int>& prev)
{
    if (v.empty() || prev.empty()) return v;
    std::sort (v.begin(), v.end());
    std::vector<int> ps (prev);
    std::sort (ps.begin(), ps.end());
    const int lo = ps.front() - 8, hi = ps.back() + 8;
    // pro Ton die Oktavlagen im Bereich des vorigen Klangs, dann alle Kombinationen (max. 8 Töne x 3 Lagen)
    std::vector<std::vector<int>> opts;
    for (int x : v)
    {
        std::vector<int> o;
        for (int c = x - 48; c <= x + 48; c += 12) if (c >= lo && c <= hi && c >= 24 && c <= 108) o.push_back (c);
        if (o.empty()) o.push_back (x);
        if (o.size() > 3) o.resize (3);
        opts.push_back (o);
    }
    if (opts.size() > 8) return v;
    std::vector<int> best (v), cur (v.size()), idx (v.size(), 0);
    int64_t bestCost = (int64_t) 1 << 40;   // 17.12.: int64_t statt long (Windows: long = 32 Bit, 1L << 40 ungültig)
    while (true)
    {
        for (size_t k = 0; k < v.size(); ++k) cur[k] = opts[k][(size_t) idx[k]];
        std::vector<int> sc (cur);
        std::sort (sc.begin(), sc.end());
        if (std::adjacent_find (sc.begin(), sc.end()) == sc.end())
        {
            int64_t cost = 0;
            for (size_t k = 0; k < sc.size(); ++k)
            {
                const size_t j = sc.size() == ps.size() ? k : (size_t) std::lround ((double) k * (double) (ps.size() - 1) / std::max<double> (1.0, (double) sc.size() - 1));
                cost += std::abs (sc[k] - ps[std::min (j, ps.size() - 1)]);
            }
            if (cost < bestCost) { bestCost = cost; best = sc; }
        }
        size_t k = 0;
        while (k < v.size() && ++idx[k] >= (int) opts[k].size()) { idx[k] = 0; ++k; }
        if (k == v.size()) break;
    }
    sortUnique (best);
    return best;
}

// Spread: 0 = eng (Close), 0.5 = unverändert, 1 = weit auseinander (äußere Stimmen zuerst, in Oktaven)
inline std::vector<int> applySpread (std::vector<int> v, float spread)
{
    if (v.size() < 2 || std::abs (spread - 0.5f) < 0.01f) return v;
    std::sort (v.begin(), v.end());
    const int n = (int) v.size();
    if (spread < 0.5f)
    {
        const float a = (0.5f - spread) * 2.0f;                      // 0..1
        const auto cl = closeVoicing (v);
        if (cl.size() != v.size()) return cl;
        // nacheinander rutschen die obersten Stimmen in die enge Lage
        const int moved = (int) std::lround (a * (float) (n - 1));
        std::vector<int> out (v);
        for (int k = 0; k < moved; ++k) out[(size_t) (n - 1 - k)] = cl[(size_t) (n - 1 - k)];
        sortUnique (out);
        return out;
    }
    const float a = (spread - 0.5f) * 2.0f;                          // 0..1
    std::vector<int> out;
    for (int k = 0; k < n; ++k)
    {
        const float r = n == 1 ? 0.0f : 2.0f * (float) k / (float) (n - 1) - 1.0f;   // -1 unten .. +1 oben
        const int oct = (int) std::floor (std::abs (r) * a * 2.2f + 0.5f) * (r < 0.0f ? -1 : 1);
        int x = v[(size_t) k] + 12 * oct;
        while (x < 28) x += 12;
        while (x > 108) x -= 12;
        out.push_back (x);
    }
    sortUnique (out);
    return out;
}

// Nach chordfx::apply: neue Voicing-Arten, dann Spread
inline std::vector<int> postVoicing (std::vector<int> notes, int voicing, float spread, const std::vector<int>& prevPlayed, int cycle, int idx)
{
    switch (voicing)
    {
        case VClose: notes = closeVoicing (notes); break;
        case VRandom:
        {
            const uint32_t h = hash ((uint32_t) cycle * 2654435761u + (uint32_t) idx * 2246822519u + 91u);
            std::sort (notes.begin(), notes.end());
            switch (h % 5u)
            {
                case 0: notes = closeVoicing (notes); break;
                case 1: if (notes.size() >= 3) { notes[notes.size() - 2] -= 12; } break;           // Drop 2
                case 2: notes.front() += 12; break;                                                  // Umkehrung höher
                case 3: notes.back() -= 12; break;                                                   // Umkehrung tiefer
                default: notes = applySpread (notes, 0.85f); break;                                  // weit
            }
            sortUnique (notes);
            break;
        }
        case VLeadTight: notes = leadTight (notes, prevPlayed); break;
        default: break;
    }
    notes = applySpread (notes, spread);
    for (auto& x : notes) x = std::clamp (x, 0, 127);
    sortUnique (notes);
    return notes;
}

// ---------------------------------------------------------------- Melodie aus Akkorden
enum MelMode { MOver = 0, MInstead };
inline const std::vector<const char*>& melModeNames()   { static const std::vector<const char*> n { "Über den Akkorden", "Statt der Akkorde (nur Melodie)" }; return n; }
inline const std::vector<const char*>& melToneNames()   { static const std::vector<const char*> n { "Alle Akkordtöne", "Grundton", "Terz", "Quinte", "Septime", "Grundton + Quinte" }; return n; }
inline const std::vector<const char*>& melDirNames()    { static const std::vector<const char*> n { "Wie bisher (Phrase)", "Aufwärts", "Abwärts", "Abwechselnd", "Zufall" }; return n; }
inline const std::vector<const char*>& melLenNames()    { static const std::vector<const char*> n { "Raster (Gate)", "Legato (bis zum nächsten Ton)", "Gemischt lang/kurz" }; return n; }

struct MelSettings
{
    int tones = 0;            // melToneNames
    int dir = 0;              // melDirNames
    float density = 1.0f;     // 1 = wie bisher
    float jump = 0.0f;        // Intervall-Sprünge
    float rhythm = 0.0f;      // rhythmische Variation
    bool isDefault() const { return tones == 0 && dir == 0 && density > 0.995f && jump < 0.005f && rhythm < 0.005f; }
};

// Tonklassen-Filter: welche Akkordtöne darf die Melodie auf schweren Zeiten nehmen
inline bool toneAllowed (int note, int rootPc, int which)
{
    const int iv = posMod (note - rootPc, 12);
    switch (which)
    {
        case 1: return iv == 0;
        case 2: return iv == 3 || iv == 4;
        case 3: return iv == 7 || iv == 6 || iv == 8;
        case 4: return iv == 10 || iv == 11;
        case 5: return iv == 0 || iv == 7;
        default: return true;
    }
}

// Nächste Melodienote (oder -1 = Pause). Standard-Einstellungen = exakt chordfx::melodyNote.
inline int melodyNote (const std::vector<int>& chordNotes, int rootPc, int prev, int transpose, const Key& key, int step, int cycle, float chaos, const MelSettings& m)
{
    if (m.isDefault()) return chordfx::melodyNote (chordNotes, prev, transpose, key, step, cycle, chaos);
    if (chordNotes.empty()) return -1;
    const int top = *std::max_element (chordNotes.begin(), chordNotes.end());
    const uint32_t h = hash ((uint32_t) step * 7919u + (uint32_t) cycle * 104729u + 3u);
    const uint32_t h2 = hash (h ^ 0x9e3779b9u);
    bool strong = (step % 2) == 0;
    if (m.rhythm > 0.001f && unit (h2) < m.rhythm * 0.35f) strong = ! strong;          // Synkopen
    const float rest = strong ? (1.0f - m.density) * 0.45f + m.rhythm * 0.1f
                              : 0.25f + chaos * 0.2f + (1.0f - m.density) * 0.6f + m.rhythm * 0.15f;
    if (step > 0 && unit (h) < rest) return -1;
    // Tonvorrat: Akkordtöne über dem Akkord (zwei Oktaven Spielraum), gefiltert
    std::vector<int> tones;
    std::vector<int> pcsSource (chordNotes);
    if (m.tones == 4)   // Septime: wenn der Akkord keine hat, die skaleneigene dazudenken
    {
        bool has7 = false;
        for (int x : chordNotes) { const int iv = posMod (x - rootPc, 12); if (iv == 10 || iv == 11) has7 = true; }
        if (! has7) { const int d = key.nearestDegree (rootPc + 60 - transpose); pcsSource.push_back (key.degreeToNote (d + 6) + transpose); }
    }
    for (int x : pcsSource)
    {
        if (! toneAllowed (x, rootPc, m.tones)) continue;
        for (int o = -12; o <= 24; o += 12)
        {
            int t = x + o;
            while (t <= top - 5) t += 12;
            if (t <= top + 19 && t >= top - 4) tones.push_back (t);
        }
    }
    if (tones.empty()) for (int x : chordNotes) tones.push_back (x + 12);
    sortUnique (tones);
    if (prev < 0) return tones[tones.size() / 2];
    int dir = 0;   // +1 auf, -1 ab, 0 = wie bisher
    switch (m.dir)
    {
        case 1: dir = 1; break;
        case 2: dir = -1; break;
        case 3: dir = ((step / 2) % 2 == 0) ? 1 : -1; break;
        case 4: dir = ((h >> 13) & 1u) ? 1 : -1; break;
        default: dir = (((step / 8) + (int) (h >> 20) % 2) % 2 == 0) ? 1 : -1; break;
    }
    if (strong)
    {
        // Sprung-Weite: 0 = nächster Akkordton, 1 = gern zwei, drei Akkordtöne weiter
        const int skip = (int) std::floor (m.jump * 2.4f * unit (hash (h + 5u)) + m.jump * 0.6f);
        std::vector<int> cand;
        for (int t : tones) if ((dir > 0 && t > prev) || (dir < 0 && t < prev)) cand.push_back (t);
        if (dir < 0) std::reverse (cand.begin(), cand.end());
        if (cand.empty())
        {
            // Ende des Tonraums: umdrehen (Pendel) bzw. bei „Aufwärts“ unten neu beginnen
            if (m.dir == 1) return tones.front();
            if (m.dir == 2) return tones.back();
            for (int t : tones) if (t != prev) cand.push_back (t);
            if (cand.empty()) return prev;
            std::sort (cand.begin(), cand.end(), [prev] (int a, int b) { return std::abs (a - prev) < std::abs (b - prev); });
        }
        if (m.dir == 4 && m.jump > 0.3f) return tones[(size_t) ((h >> 5) % (uint32_t) tones.size())];
        return cand[(size_t) std::min ((int) cand.size() - 1, skip)];
    }
    // Durchgangston in der Skala
    const int d = key.nearestDegree (prev - transpose);
    const int by = unit (hash (h)) < chaos * 0.3f + m.jump * 0.4f ? 2 * dir : dir;
    return std::clamp (key.degreeToNote (d + by) + transpose, 0, 127);
}

// ---------------------------------------------------------------- Übergänge zwischen Akkorden
enum Transition { TOff = 0, TPassing, TChromatic, TAnticipate, TMelodic, TFill, TMixed, NumTransitions };
inline const std::vector<const char*>& transitionNames()
{
    static const std::vector<const char*> n { "Aus", "Durchgangston", "Chromatische Annäherung", "Vorbereitender Ton (Antizipation)",
                                              "Melodische Verbindung", "Rhythmischer Fill", "Gemischt" };
    return n;
}
struct TNote { double before; double len; int note; float vel; };   // before = Beats vor dem nächsten Akkord

// Übergangsnoten zum nächsten Akkord. Die Akkordfolge selbst bleibt unverändert.
inline std::vector<TNote> transition (int type, float amount, const std::vector<int>& cur, const std::vector<int>& next,
                                      const Key& key, int transpose, int cycle, int idx, double chordLen)
{
    std::vector<TNote> out;
    if (type <= TOff || cur.empty() || next.empty() || chordLen < 0.99) return out;
    const uint32_t h = hash ((uint32_t) cycle * 1597334677u + (uint32_t) idx * 3812015801u + 29u);
    if (unit (h) > amount) return out;
    if (type == TMixed) type = 1 + (int) ((h >> 9) % 5u);
    const int curTop = *std::max_element (cur.begin(), cur.end());
    const int nextTop = *std::max_element (next.begin(), next.end());
    const int target = nextTop + 12 <= 108 ? nextTop + 12 : nextTop;   // eine Oktave über dem Akkord: hörbar als Linie
    const int from = curTop + 12 <= 108 ? curTop + 12 : curTop;
    auto degOf = [&] (int n) { return key.nearestDegree (n - transpose); };
    auto note = [&] (int deg) { return std::clamp (key.degreeToNote (deg) + transpose, 0, 127); };
    switch (type)
    {
        case TPassing:
        {
            const int d0 = degOf (from), d1 = degOf (target);
            const int mid = d0 == d1 ? d1 + 1 : (d0 + d1) / 2 == d1 ? d1 + (d0 < d1 ? -1 : 1) : (d0 + d1) / 2;
            out.push_back ({ 0.25, 0.22, note (mid), 0.7f });
            break;
        }
        case TChromatic:
        {
            const int dir = target >= from ? -1 : 1;   // von unten bzw. oben einen Halbton an den Zielton
            if (amount > 0.6f) out.push_back ({ 0.5, 0.22, std::clamp (target + 2 * dir, 0, 127), 0.62f });
            out.push_back ({ 0.25, 0.22, std::clamp (target + dir, 0, 127), 0.72f });
            break;
        }
        case TAnticipate:
            out.push_back ({ 0.25, 0.24, std::clamp (target, 0, 127), 0.78f });
            break;
        case TMelodic:
        {
            // Skalenlauf vom aktuellen zum nächsten Spitzenton (max. 4 16tel)
            const int d0 = degOf (from), d1 = degOf (target);
            const int dist = std::clamp (std::abs (d1 - d0), 1, 4);
            const int dir = d1 >= d0 ? 1 : -1;
            for (int k = 1; k <= dist; ++k)
            {
                const int deg = d1 - dir * (dist - k + 1);
                out.push_back ({ 0.25 * (dist - k + 1), 0.22, note (deg), 0.62f + 0.04f * (float) k });
            }
            break;
        }
        case TFill:
        {
            // 32tel-Stabs des aktuellen Akkords vor dem Wechsel (wie ein Drum-Fill), lauter werdend
            const int n = amount > 0.6f ? 4 : 2;
            for (int k = 0; k < n; ++k)
                for (int x : cur) out.push_back ({ 0.125 * (double) (n - k), 0.1, x, 0.55f + 0.1f * (float) k });
            break;
        }
        default: break;
    }
    return out;
}

// ---------------------------------------------------------------- Harmonische Reise
enum JourneyPhase { JCalm = 0, JBuild, JPeak, JResolve };
inline const std::vector<const char*>& journeyNames() { static const std::vector<const char*> n { "Aus", "4 Runden", "8 Runden", "16 Runden" }; return n; }
inline const std::vector<const char*>& journeyPhaseNames() { static const std::vector<const char*> n { "Anfang (ruhig)", "Entwicklung", "Höhepunkt", "Auflösung" }; return n; }
inline int journeyRounds (int sel) { static const int r[] = { 0, 4, 8, 16 }; return r[std::clamp (sel, 0, 3)]; }

struct JourneyState { int phase = -1; float curve = 0.0f; bool lastRound = false; };
inline JourneyState journey (int sel, int cycle)
{
    JourneyState s;
    const int N = journeyRounds (sel);
    if (N <= 0) return s;
    const int c = std::max (0, cycle) % N;
    const float p = (float) c / (float) N;   // 0..1
    s.phase = std::min (3, (int) (p * 4.0f));
    const float q = (float) N / 4.0f;              // Runden pro Abschnitt
    const float done = (float) (c + 1);            // Runden inkl. der aktuellen
    switch (s.phase)
    {
        case JCalm:  s.curve = 0.12f; break;
        case JBuild: s.curve = 0.12f + 0.88f * (done - q) / q; break;
        case JPeak:  s.curve = 1.0f; break;
        default:     s.curve = 1.0f - (done - 3.0f * q) / q; break;
    }
    s.curve = std::clamp (s.curve, 0.0f, 1.0f);
    s.lastRound = c == N - 1;
    return s;
}

// ---------------------------------------------------------------- Variationen der Folge
// Alle Funktionen lassen gesperrte Akkorde unverändert.
inline std::vector<int> freeIdx (const std::vector<Chord>& p)
{
    std::vector<int> f;
    for (int i = 0; i < (int) p.size(); ++i) if (! p[(size_t) i].locked) f.push_back (i);
    return f;
}

// zwei benachbarte, freie Akkorde verändern
inline bool changeAdjacent (std::vector<Chord>& p, const Key& key, float courage, float colour, std::mt19937& rng)
{
    std::vector<int> starts;
    for (int i = 0; i + 1 < (int) p.size(); ++i) if (! p[(size_t) i].locked && ! p[(size_t) i + 1].locked) starts.push_back (i);
    if (starts.empty()) return false;
    const int i = starts[(size_t) (rng() % starts.size())];
    for (int k = 0; k < 2; ++k)
    {
        std::vector<Chord> one { p[(size_t) (i + k)] };
        for (int tries = 0; tries < 4 && one[0].sameHarmony (p[(size_t) (i + k)]); ++tries) harmony::mutate (one, key, courage, colour, rng);
        p[(size_t) (i + k)] = one[0];
    }
    return true;
}

enum AltKind { AltHarmonic = 0, AltTension, AltExperimental, AltDevelop };
inline const std::vector<const char*>& altNames()
{
    static const std::vector<const char*> n { "Harmonische Variation", "Mehr Spannung", "Experimentelle Variation", "Harmonisch weiterentwickeln" };
    return n;
}

inline std::vector<Chord> alternative (const std::vector<Chord>& src, const Key& key, int kind, std::mt19937& rng)
{
    std::vector<Chord> p (src);
    if (p.empty()) return p;
    std::uniform_real_distribution<float> uni (0.0f, 1.0f);
    const auto fr = freeIdx (p);
    auto keepMeta = [] (Chord& c, const Chord& old) { c.len = old.len; c.bass = old.bass; c.locked = old.locked; };
    switch (kind)
    {
        case AltHarmonic:
            // Stellvertreter: Terzverwandte (teilen zwei Töne) – Funktion bleibt ähnlich
            for (int i : fr)
                if (uni (rng) < 0.45f || fr.size() == 1)
                {
                    const Chord old = p[(size_t) i];
                    const int deg = key.nearestDegree (old.root + 60) + (uni (rng) < 0.5f ? 2 : -2);
                    p[(size_t) i] = harmony::diatonic (key, deg);
                    keepMeta (p[(size_t) i], old);
                }
            break;
        case AltTension:
            // Septimen/Optionstöne, vorletzter Akkord wird Dominante (V7) bzw. sus4
            for (int i : fr)
            {
                const Chord old = p[(size_t) i];
                const int deg = key.nearestDegree (old.root + 60);
                if (p[(size_t) i].ext == 0) harmony::colourize (p[(size_t) i], key, deg, uni (rng) < 0.7f ? 1 : 2);
                keepMeta (p[(size_t) i], old);
            }
            if (p.size() >= 2 && ! p[p.size() - 2].locked)
            {
                const Chord old = p[p.size() - 2];
                Chord d = harmony::diatonic (key, 4);
                if (d.minor) { d.minor = false; }      // Moll: Dominante als Dur (harmonisch Moll)
                d.ext = 1;
                p[p.size() - 2] = d;
                keepMeta (p[p.size() - 2], old);
            }
            break;
        case AltExperimental:
            for (int i : fr)
            {
                const Chord old = p[(size_t) i];
                const float r = uni (rng);
                if (r < 0.35f) { static const char ops[] = { 'P', 'L', 'R' }; Chord b = old; b.kind = 0; b.ext = 0; p[(size_t) i] = applyPLR (b, ops[rng() % 3u]); }
                else if (r < 0.6f) { Chord c = old; c.root = posMod (c.root + (uni (rng) < 0.5f ? 4 : 8), 12); c.kind = 0; p[(size_t) i] = c; }   // chromatische Mediante
                else if (r < 0.75f) { Chord c = old; c.kind = uni (rng) < 0.5f ? 6 : 3; c.ext = 0; p[(size_t) i] = c; }                          // Quarten / sus2
                keepMeta (p[(size_t) i], old);
            }
            break;
        case AltDevelop:
        default:
        {
            // erster und letzter Akkord bleiben (Anker), dazwischen geht es im Quintenzirkel weiter;
            // kurze Folgen bekommen einen verbindenden Akkord dazu
            for (int i : fr)
            {
                if (i == 0 || i == (int) p.size() - 1) continue;
                const Chord old = p[(size_t) i];
                const int deg = key.nearestDegree (old.root + 60) + (uni (rng) < 0.6f ? 3 : 4);   // Quarte/Quinte weiter
                p[(size_t) i] = harmony::diatonic (key, deg);
                keepMeta (p[(size_t) i], old);
            }
            if (p.size() < 6 && p.size() >= 2)
            {
                const int at = 1 + (int) (rng() % (uint32_t) (p.size() - 1));
                const int d0 = key.nearestDegree (p[(size_t) at - 1].root + 60);
                Chord link = harmony::diatonic (key, d0 + 2);
                link.len = p[(size_t) at - 1].len;
                p.insert (p.begin() + at, link);
            }
            break;
        }
    }
    return p;
}

// Zufällige Längen-Codes pro Akkord (für RANDOM auf „Längen“), gesperrte bleiben
inline void randomLenCodes (std::vector<Chord>& p, int minStep, int maxStep, std::mt19937& rng)
{
    const double lo = lenSteps()[(size_t) std::clamp (std::min (minStep, maxStep), 0, numLenSteps - 1)];
    const double hi = lenSteps()[(size_t) std::clamp (std::max (minStep, maxStep), 0, numLenSteps - 1)];
    std::vector<int> codes;
    for (int c = 1; c <= 7; ++c) { const double b = harmony::lenToBeats (c, 4.0); if (b >= lo - 1e-9 && b <= hi + 1e-9) codes.push_back (c); }
    if (codes.empty()) codes.push_back (codeForBeats (std::sqrt (lo * hi)));
    for (auto& c : p) if (! c.locked) c.len = codes[(size_t) (rng() % codes.size())];
}

// einen freien Akkord eine Längen-Stufe länger oder kürzer (MUTATE auf „Längen“)
inline bool mutateLenCode (std::vector<Chord>& p, double defaultBeats, std::mt19937& rng)
{
    const auto fr = freeIdx (p);
    if (fr.empty()) return false;
    auto& c = p[(size_t) fr[(size_t) (rng() % fr.size())]];
    static const int order[] = { 5, 1, 6, 2, 7, 3, 4 };   // 1, 2, 3, 4, 6, 8, 16 Beats
    const int cur = codeForBeats (harmony::lenToBeats (c.len, defaultBeats));
    int pos = 0;
    for (int k = 0; k < 7; ++k) if (order[k] == cur) pos = k;
    pos = std::clamp (pos + ((rng() & 1u) ? 1 : -1), 0, 6);
    c.len = order[pos];
    return true;
}
} // namespace psy::chordplus
