#pragma once
// BASSLINE – gelernt aus der Analyse von 100 Basslines + 90 Grooves (Outerverse-Ordner des Nutzers).
// Es stecken nur Regeln/Häufigkeiten im Code, keine Original-Patterns.
//
//  Rolling (K-B-B-B): 3 Sechzehntel nach jeder Kick
//    1. Note nach der Kick = Grundton (96 %)
//    2. Note = "Melodie-Platz": Grundton, Oktave, Quinte, kl. Sexte, gr. Septime, kl. None, kl. Terz ...
//    3. Note = meist wieder Grundton (52 %), sonst Quinte, Oktave, Terz, Sexte
//  Takt 2: oft gleich (42 %), sonst ändert sich vor allem der letzte Beat (Positionen 14/15, dann 10, 6/7)
//  Grooves: Offbeat (Achtel zwischen den Kicks), Broken (Sechzehntel/Achtel gemischt, Lücken),
//           Triolen (2 Triolen-Achtel nach jeder Kick)
#include "Pattern.h"
#include <algorithm>
#include <random>
#include <utility>
#include <vector>
#include <string>

namespace psy
{
inline const std::vector<const char*>& bassStyleNames()
{
    static const std::vector<const char*> n = { "Rolling (K-B-B-B)", "Offbeat", "Broken", "Triolen" };
    return n;
}
inline const std::vector<const char*>& bassToneNames()
{
    static const std::vector<const char*> n = { "1 Flach (nur Grundton)", "2 Oktave Mitte", "3 Grundton-Quinte-Oktave",
                                                "4 Melodisch", "5 Beat-Wechsel" };
    return n;
}
inline const std::vector<const char*>& bassBar2Names()
{
    static const std::vector<const char*> n = { "Gleich", "Ende anders", "Mehr Variation" };
    return n;
}

struct BassSettings
{
    int style = 0;               // bassStyleNames
    int tone = 3;                // bassToneNames: 0 flach, 1 Oktave Mitte, 2 G-Q-O, 3 melodisch, 4 Beat-Wechsel
    int length = 32;             // Steps gesamt (bei Triolen: 1/8T-Steps)
    float melody = 0.5f;         // 0 = fast nur Grundton, 1 = viel Melodie
    int bar2 = 1;                // 0 gleich, 1 Ende anders, 2 mehr Variation
    bool evolve = true;          // jede 2-Takt-Phrase bekommt ein neues Ende
    int fillType = 0;            // wie fillTypeNames (0 = aus, 1 = Zufall)
    int fillBeats = 2;
    int fillWhere = 0;
    float legato = 0.0f;         // Glide bei Tonwechsel
    float beatShift = 0.15f;     // ganze Beats rücken auf einen Nachbar-Grundton (H H H | C C C | A A A)
    float ratchet = 0.15f;       // Roll: Noten in 32stel/64stel zerhacken (vor allem am Phrasenende)
    float staccato = 0.35f;
    float velRandom = 0.0f;
    int lowestOctave = 0;
    std::vector<int> scaleSteps { 0, 1, 3, 5, 7, 8, 10 };   // Halbtöne der Skala
};

namespace bass
{
using Table = std::vector<std::pair<int, float>>;   // Halbton über dem Grundton -> Häufigkeit

// Häufigkeiten aus den Dateien (Position im Beat nach der Kick)
inline const Table& slot1() { static const Table t { { 0, 772 }, { 3, 7 }, { 8, 6 }, { 2, 4 }, { 12, 3 }, { 7, 2 } }; return t; }
inline const Table& slot2()
{
    static const Table t { { 0, 180 }, { 12, 157 }, { 7, 90 }, { 8, 68 }, { 11, 60 }, { 13, 60 }, { 3, 59 }, { 10, 39 },
                           { 2, 22 }, { 5, 20 }, { 6, 12 }, { 15, 10 }, { -1, 7 }, { 1, 7 }, { 14, 4 }, { 4, 3 } };
    return t;
}
inline const Table& slot3()
{
    static const Table t { { 0, 416 }, { 7, 77 }, { 12, 72 }, { 3, 65 }, { 8, 48 }, { 11, 19 }, { 13, 19 }, { 10, 17 },
                           { 6, 16 }, { 2, 13 }, { 5, 9 }, { 15, 7 }, { -1, 6 }, { 1, 6 }, { 14, 6 }, { 4, 4 } };
    return t;
}
// Offbeat/Triolen bewegen sich mehr stufenweise in der Skala
inline const Table& offbeatTable()
{
    static const Table t { { 0, 40 }, { 2, 8 }, { 3, 10 }, { 5, 12 }, { 7, 12 }, { 8, 8 }, { 1, 5 }, { 10, 4 }, { 12, 6 } };
    return t;
}

// Beat-Wechsel (aus den VB-1-Dateien): kleine Sekunde hoch, Ganzton runter, Terz hoch ...
inline const Table& shiftTable() { static const Table t { { 1, 5 }, { -2, 4 }, { 3, 2 }, { 2, 2 }, { -1, 1 }, { 4, 1 } }; return t; }

// Halbton -> Skalen-Stufe (nur wenn der Ton in der Skala liegt)
inline bool toDegree (int semis, const std::vector<int>& steps, int& degree)
{
    const int n = (int) steps.size();
    if (n == 0) return false;
    const int oct = floorDiv (semis, 12);
    const int r = posMod (semis, 12);
    for (int d = 0; d < n; ++d)
        if (steps[(size_t) d] == r) { degree = oct * n + d; return true; }
    return false;
}

// Ton ziehen: Grundton-Gewicht abhängig vom Melodie-Anteil, Töne außerhalb der Skala fallen weg
inline int pick (const Table& t, const BassSettings& s, std::mt19937& r, bool allowRootBoost = true)
{
    std::vector<std::pair<int, float>> opts;
    float sum = 0.0f;
    for (auto [semis, w] : t)
    {
        int d = 0;
        if (! toDegree (semis, s.scaleSteps, d)) continue;
        float ww = w;
        if (allowRootBoost)
            ww *= (semis == 0) ? (1.6f - 1.3f * s.melody) : (0.25f + 1.5f * s.melody);
        opts.push_back ({ d, ww });
        sum += ww;
    }
    if (opts.empty() || sum <= 0.0f) return 0;
    float x = std::uniform_real_distribution<float> (0.0f, sum) (r);
    for (auto& [d, w] : opts) { if ((x -= w) <= 0.0f) return d; }
    return opts.back().first;
}

struct Note { int pos; float len; int slot; };   // slot 1..3 = Position nach der Kick

// Rhythmus eines Takts. stepsPerBeat = 4 (Sechzehntel) oder 3 (Triolen-Achtel)
inline std::vector<Note> barRhythm (int style, std::mt19937& r)
{
    std::vector<Note> out;
    std::uniform_real_distribution<float> uni (0.0f, 1.0f);
    for (int beat = 0; beat < 4; ++beat)
    {
        switch (style)
        {
            case 1:   // Offbeat: Achtel auf dem "und", manchmal ein Sechzehntel danach
                if (uni (r) < 0.15f) { out.push_back ({ beat * 4 + 2, 1.0f, 2 }); out.push_back ({ beat * 4 + 3, 1.0f, 3 }); }
                else out.push_back ({ beat * 4 + 2, 2.0f, 2 });
                break;
            case 2:   // Broken: Varianten aus den Grooves
            {
                static const std::vector<std::vector<std::pair<int, float>>> tpl {
                    { { 1, 1 }, { 2, 1 }, { 3, 1 } },   // wie Rolling
                    { { 1, 1 }, { 2, 2 } },             // kurz + Achtel
                    { { 2, 1 }, { 3, 1 } },             // Lücke nach der Kick
                    { { 2, 2 } },                       // nur Achtel
                    { { 1, 2 }, { 3, 1 } },             // Achtel + kurz
                    { { 1, 1 }, { 3, 1 } },             // kurz, Lücke, kurz
                    { { 1, 1 }, { 2, 1 } },             // zwei kurze, dann Pause
                    { { 3, 1 } },                       // nur der letzte Sechzehntel
                };
                // Gewichte gelernt aus Fractalucs Broken-Grooves (200 Beats): wie oft jede Zelle vorkommt
                static const float w[] = { 48.0f, 71.0f, 34.0f, 8.0f, 23.0f, 8.0f, 6.0f, 2.0f };
                constexpr int numCells = (int) (sizeof (w) / sizeof (w[0]));
                float sum = 0; for (float x : w) sum += x;
                float x = uni (r) * sum; int k = 0;
                while (k < numCells - 1 && (x -= w[k]) > 0.0f) ++k;
                for (auto [p, l] : tpl[(size_t) k]) out.push_back ({ beat * 4 + p, l, p });
                break;
            }
            case 3:   // Triolen: 2 Triolen-Achtel nach der Kick (Raster 3 pro Beat)
                out.push_back ({ beat * 3 + 1, 1.0f, 1 });
                out.push_back ({ beat * 3 + 2, 1.0f, 2 });
                break;
            default:  // Rolling K-B-B-B
                for (int p = 1; p <= 3; ++p) out.push_back ({ beat * 4 + p, 1.0f, p });
                break;
        }
    }
    return out;
}

inline int pitchFor (const Note& n, const BassSettings& s, std::mt19937& r, bool variation = false, int beat = 0)
{
    const int oct = std::max (1, (int) s.scaleSteps.size());
    std::uniform_real_distribution<float> uni (0.0f, 1.0f);
    int fifth = 0;
    toDegree (7, s.scaleSteps, fifth);
    switch (s.tone)
    {
        case 0:   // Flach: alles Grundton
            return 0;
        case 1:   // Oktave Mitte: nur die mittlere Bassnote springt eine Oktave hoch
        {
            const bool middle = (s.style == 1) ? (beat % 2 == 1) : (s.style == 3 ? n.slot == 2 : n.slot == 2);
            if (variation && n.slot != 1) return uni (r) < 0.5f ? oct : (uni (r) < 0.5f ? fifth + oct : 0);
            return middle ? oct : 0;
        }
        case 2:   // Grundton – Quinte – Oktave
        {
            if (n.slot == 1 && s.style != 1) return 0;
            static const Table t2 { { 12, 3 }, { 7, 2 }, { 0, 1 } };
            static const Table t3 { { 0, 4 }, { 7, 2 }, { 12, 2 } };
            return pick (n.slot == 2 || s.style == 1 ? t2 : t3, s, r, false);
        }
        default: break;   // melodisch / Beat-Wechsel: gelernte Häufigkeiten
    }
    if (s.style == 1) return pick (offbeatTable(), s, r);
    if (s.style == 3) return n.slot == 1 ? pick (slot1(), s, r) : pick (slot2(), s, r);
    if (s.style == 2 && n.len >= 2.0f) return pick (offbeatTable(), s, r);
    return n.slot == 1 ? pick (slot1(), s, r, false) : n.slot == 2 ? pick (slot2(), s, r) : pick (slot3(), s, r);
}

inline int fillDeg (int type, int b, int k, int beats, int n)
{
    const int top = std::min (4, n - 1);
    switch (type)
    {
        case 2: return std::max (0, std::min (top, beats + 1) - b);
        case 3: return std::min (top, top - beats + 1 + b);
        case 4: return (k % 2 == 0) ? 0 : n;
        case 5: return (k % 2 == 0) ? 1 : 0;
        case 6: return (b == beats - 1) ? -1 : (k % 2 == 0 ? 0 : -1);
        case 7: return (b % 2 == 0) ? top : top - n;
        case 8: { const int arp[3] = { top, std::min (2, top), 0 }; return arp[k % 3]; }
        default: return 0;
    }
}

inline Pattern build (const BassSettings& s, uint32_t seed)
{
    const int n = std::max (1, (int) s.scaleSteps.size());
    const int spb = s.style == 3 ? 3 : 4;              // Steps pro Beat
    const int barSteps = spb * 4;
    Pattern p;
    p.steps.assign ((size_t) std::max (barSteps, s.length), Step {});
    std::mt19937 rr (seed), pr (seed ^ 0x2545f491u), vr (seed ^ 0x68e31da4u);
    std::uniform_real_distribution<float> uni (0.0f, 1.0f);

    // Takt 1
    const auto rhythm = barRhythm (s.style, rr);
    std::vector<int> pitch;
    for (auto& nt : rhythm) pitch.push_back (pitchFor (nt, s, pr, false, nt.pos / spb));

    // Takt 2 = Antwort: gleich oder mit anderem Ende (wie in den Dateien: zuerst letzter Beat, dann Beat 3/2)
    auto makeBar2 = [&] (int mode, std::mt19937& r)
    {
        std::vector<int> b2 = pitch;
        if (mode == 0) return b2;
        for (size_t i = 0; i < rhythm.size(); ++i)
        {
            const int beat = rhythm[i].pos / spb;
            const bool slot1 = rhythm[i].slot == 1;
            float chance = beat == 3 ? 0.85f : beat == 2 ? 0.3f : beat == 1 ? 0.2f : 0.0f;
            if (mode == 2) chance = std::min (1.0f, chance + 0.35f);
            if (slot1 && s.style == 0) chance *= 0.1f;   // erste Note nach der Kick bleibt Grundton
            if (uni (r) < chance) b2[i] = pitchFor (rhythm[i], s, r, true, beat);
        }
        if (b2 == pitch)   // wirklich anders machen
            for (size_t i = rhythm.size(); i-- > 0;)
                if (rhythm[i].slot != 1 || s.style != 0) { b2[i] = pitchFor (rhythm[i], s, r, true, rhythm[i].pos / (s.style == 3 ? 3 : 4)); if (b2[i] != pitch[i]) break; }
        return b2;
    };

    // Beat-Wechsel: pro Beat (nicht der erste) evtl. auf einen Nachbar-Grundton rücken
    std::vector<int> shift (4, 0);
    if (s.style != 1 && s.tone == 4)   // nur in der Stufe "Beat-Wechsel"
        for (int b = 1; b < 4; ++b)
            if (uni (pr) < 0.25f + 0.75f * s.beatShift) shift[(size_t) b] = pick (shiftTable(), s, pr, false);

    const int bars = std::max (1, p.length() / barSteps);
    std::vector<int> bar2 = makeBar2 (s.bar2, pr);
    const int lo = s.lowestOctave * n;
    for (int bar = 0; bar < bars; ++bar)
    {
        if (s.evolve && bar >= 2 && bar % 2 == 1) bar2 = makeBar2 (std::max (1, s.bar2), pr);   // jede Phrase neues Ende
        const auto& pv = (bar % 2 == 1) ? bar2 : pitch;
        for (size_t i = 0; i < rhythm.size(); ++i)
        {
            const int pos = bar * barSteps + rhythm[i].pos;
            if (pos >= p.length()) continue;
            auto& st = p.steps[(size_t) pos];
            st.on = true;
            const int beatInBar = rhythm[i].pos / spb;
            st.degree = lo + pv[i] + shift[(size_t) beatInBar];
            st.gate = std::max (0.25f, rhythm[i].len * (1.0f - 0.6f * s.staccato));
            st.velocity = std::clamp (0.9f + (uni (vr) - 0.5f) * 0.4f * s.velRandom, 0.3f, 1.0f);
            st.ratchet = 1;
            // Rolls kommen nicht mehr zufällig – nur über den GLITCH-Knopf
        }
    }

    // Bass-Fills am Phrasenende
    if (s.fillType > 0 && s.fillType < 9 && bars >= 1)   // >= 9: neue Fill-Logik (BassFill.h, im Processor)
    {
        const int every = s.fillWhere == 2 ? 1 : s.fillWhere == 1 ? 2 : bars;
        for (int bar = every - 1; bar < bars; bar += every)
        {
            int type = s.fillType, beats = std::clamp (s.fillBeats, 1, 3);
            if (type == 1) { type = 2 + (int) (uni (rr) * 7.0f) % 7; beats = 1 + (int) (uni (rr) * 3.0f) % 3; }
            if (bar != bars - 1 && beats > 2) beats = 2;
            for (int b = 0; b < beats; ++b)
            {
                const int beat = (bar + 1) * 4 - beats + b;
                int k = 0;
                for (int i = beat * spb; i < (beat + 1) * spb && i < p.length(); ++i)
                    if (p.steps[(size_t) i].on) p.steps[(size_t) i].degree = lo + fillDeg (type, b, k++, beats, n);
            }
        }
    }

    // Glide bei Tonwechsel
    if (s.legato > 0.0f)
        for (int i = 0; i < p.length(); ++i)
        {
            auto& st = p.steps[(size_t) i];
            if (! st.on) continue;
            const int d = p.distanceToNextNote (i);
            if (p.steps[(size_t) ((i + d) % p.length())].degree != st.degree && uni (vr) < s.legato) st.legato = true;
        }
    return p;
}

// Ein Glide, der in eine zerhackte Note hineinläuft, würde mit den 64steln kollidieren (Überlappung) – lösen.
inline void releaseGlideInto (Pattern& p, int i)
{
    for (int j = 0; j < p.length(); ++j)
        if (p.steps[(size_t) j].on && p.steps[(size_t) j].legato && (j + p.distanceToNextNote (j)) % p.length() == i)
            p.steps[(size_t) j].legato = false;
}

// Bestimmte Noten in Rolls verwandeln (Referenz Hi-Tech 7/17: Phrasenende, Velocity steigt von Note zu Note).
// type 0 = Roll 64stel steigend (43 -> 84 nach der Referenz), 1 = Stotter 32stel, 2 = Roll 64stel fallend (Fade).
// kickSteps > 0: der erste Step jedes Beats gehört der Kick und bleibt unberührt; von Hand bearbeitete Noten bleiben.
inline std::string glitchNotes (Pattern& p, const std::vector<int>& idx, int type, int kickSteps = 0)
{
    const int r = type == 1 ? 2 : 4;
    std::vector<int> use;
    for (int i : idx)
    {
        const auto& s = p.steps[(size_t) i];
        if (! s.on || s.locked || s.manual) continue;
        if (kickSteps > 0 && i % kickSteps == 0) continue;
        use.push_back (i);
    }
    const int c = (int) use.size();
    const int total = c * r;
    int n = 0, j = 0;
    for (int i : use)
    {
        auto& st = p.steps[(size_t) i];
        releaseGlideInto (p, i);
        st.legato = false;
        st.ratchet = type == 2 ? -4 : r;
        st.subSet = true;
        for (int k = 0; k < 4; ++k)
        {
            float v;
            if (type == 0)
            {
                // Referenz: je Note eine Stufe, 43 -> 59 -> 84 bei drei Noten; bei einer Note steigt die Rampe innerhalb der Note
                const float t = c > 1 ? (float) j / (float) (c - 1) : (float) k / 3.0f;
                v = (43.0f + 41.0f * std::pow (t, 1.4f)) / 127.0f;
            }
            else
            {
                const float t = total > 1 ? (float) std::min (n + k, total - 1) / (float) (total - 1) : 1.0f;
                v = type == 1 ? 0.9f - 0.15f * (float) (k % 2) : 1.0f - 0.7f * t;
            }
            st.sub[(size_t) k] = v;
        }
        st.velocity = st.sub[(size_t) (r - 1)];
        n += r; ++j;
    }
    static const char* names[] = { "Roll 64stel (ansteigend)", "Stotter 32stel", "Roll 64stel (Fade)" };
    return names[type];
}

// GLITCH: einen Beat in Rolls verwandeln (wie in den VB-1-Dateien), bevorzugt am Phrasenende.
// type 0 = Roll 64stel steigend, 1 = Stotter 32stel, 2 = Roll 64stel fallend (Fade), 3 = Hitech-Rampe (Vorlage Hitech_16)
// Vorwärtsdeklaration: hitechGlitch steht weiter unten
inline std::string hitechGlitch (Pattern& p, const std::vector<int>& beats, std::mt19937& r, int stepsPerBeat);
inline std::string addGlitch (Pattern& p, int stepsPerBeat, std::mt19937& r)
{
    const int spb = std::max (1, stepsPerBeat);
    const int beats = p.length() / spb;
    std::vector<std::pair<int, float>> cand;
    float sum = 0.0f;
    for (int b = 0; b < beats; ++b)
    {
        bool hasNote = false, free = true;
        for (int i = b * spb; i < (b + 1) * spb; ++i)
            if (p.steps[(size_t) i].on) { hasNote = true; if (p.steps[(size_t) i].ratchet != 1) free = false; }
        if (! hasNote || ! free) continue;
        const float w = (b % 8 == 7) ? 6.0f : (b % 4 == 3) ? 2.5f : 0.6f;   // Phrasenende bevorzugt
        cand.push_back ({ b, w });
        sum += w;
    }
    if (cand.empty()) return {};
    float x = std::uniform_real_distribution<float> (0.0f, sum) (r);
    int beat = cand.back().first;
    for (auto [b, w] : cand) if ((x -= w) <= 0.0f) { beat = b; break; }

    const int type = std::uniform_int_distribution<int> (0, 3) (r);
    if (type == 3) return "Hitech: " + hitechGlitch (p, { beat }, r, spb) + " auf Beat " + std::to_string (beat % 4 + 1) + " in Takt " + std::to_string (beat / 4 + 1);
    std::vector<int> idx;
    for (int i = beat * spb; i < (beat + 1) * spb; ++i) if (p.steps[(size_t) i].on) idx.push_back (i);
    return glitchNotes (p, idx, type, spb) + " auf Beat " + std::to_string (beat % 4 + 1) + " in Takt " + std::to_string (beat / 4 + 1);
}

inline void removeGlitches (Pattern& p)
{
    for (auto& st : p.steps) { st.ratchet = 1; st.subSet = false; st.trill = 0; }
}

// Hitech-Glitch (Vorlage: Fractaluc „Hitech_16“): jeder Bass-Beat wird in 64stel zerhackt, die Velocity steigt
// über den ganzen Beat durchgehend an (12 Schläge bei K-B-B-B: 15 … 106). Einzelne Beats bekommen einen Triller mit
// dem oberen Nachbarton (oben, Grundton, oben, …) oder spielen ganz auf dem oberen Nachbarton – bevorzugt am Takt- und
// Phrasenende. Rhythmus und Töne der übrigen Beats bleiben; beats = Beat-Nummern (leer = alle).
inline std::string hitechGlitch (Pattern& p, const std::vector<int>& beats, std::mt19937& r, int stepsPerBeat)
{
    static const float ramp12[] = { 15, 33, 39, 48, 54, 64, 70, 76, 79, 88, 97, 106 };
    std::uniform_real_distribution<float> uni (0.0f, 1.0f);
    const int spb = std::max (1, stepsPerBeat);
    const int total = p.length() / spb;
    int done = 0, trills = 0, uppers = 0;
    for (int b = 0; b < total; ++b)
    {
        if (! beats.empty() && std::find (beats.begin(), beats.end(), b) == beats.end()) continue;
        std::vector<int> idx;
        for (int i = b * spb; i < (b + 1) * spb; ++i)
            if (p.steps[(size_t) i].on && ! p.steps[(size_t) i].locked && ! p.steps[(size_t) i].manual && i % spb != 0) idx.push_back (i);   // Kick-Platz und Handwerte bleiben
        if (idx.empty()) continue;
        const int hits = (int) idx.size() * 4;
        int h = 0;
        // Variante: am Taktende und in der zweiten Hälfte der Phrase häufiger Triller / oberer Nachbarton
        const int q = b % 4, inPhrase = b % 8;
        const float pTrill = q == 3 ? 0.55f : (inPhrase >= 4 && q == 2) ? 0.45f : 0.08f;
        const float pUpper = inPhrase == 7 ? 0.5f : 0.04f;
        const float x = uni (r);
        const int variant = x < pUpper ? 2 : x < pUpper + pTrill ? 1 : 0;
        for (int i : idx)
        {
            auto& st = p.steps[(size_t) i];
            releaseGlideInto (p, i);
            st.ratchet = 4; st.subSet = true; st.legato = false; st.gate = 1.0f;
            st.trill = variant == 1 ? 1 : 0;
            if (variant == 2) st.degree += 1;
            for (int k = 0; k < 4; ++k, ++h)
            {
                const float v = hits == 12 ? ramp12[h] : 15.0f + 91.0f * (float) h / (float) std::max (1, hits - 1);
                st.sub[(size_t) k] = v / 127.0f;
            }
            st.velocity = st.sub[3];
        }
        ++done; trills += variant == 1; uppers += variant == 2;
    }
    return std::to_string (done) + " Beats in 64stel, " + std::to_string (trills) + " Triller, " + std::to_string (uppers) + " auf dem oberen Nachbarton";
}

// Grundton-Tonhöhe einer importierten Bassline: häufigste Tonklasse, tiefstes Vorkommen
inline int guessRootNote (const std::vector<int>& notes)
{
    if (notes.empty()) return 36;
    int count[12] = {};
    for (int x : notes) ++count[posMod (x, 12)];
    const int pc = (int) (std::max_element (count, count + 12) - count);
    int lowest = 128;
    for (int x : notes) if (posMod (x, 12) == pc) lowest = std::min (lowest, x);
    return lowest;
}
} // namespace bass
} // namespace psy
