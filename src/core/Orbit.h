#pragma once
// GEOMETRIE (17.12.2026) – „Orbit“: ein Pattern aus Formen auf dem Kreis, Schwerkraft und einem springenden Ball.
//
//  Rhythmus:   Der Takt ist ein Kreis mit 16 Punkten (Sechzehntel). Eine Form mit N Ecken (Dreieck, Viereck, Fünfeck …)
//              liegt gleichmäßig auf dem Kreis: Ecke i sitzt auf floor(i·16/N). Das ist die gleichmäßigste Verteilung
//              von N Schlägen auf 16 Plätze (dieselbe Mathematik wie „euklidische Rhythmen“). Drehen = Rhythmus verschieben.
//              Zweite Form (optional): ihre Ecken sind die Antwort (eine Oktave höher); wo sich beide Formen treffen,
//              zieht die Schwerkraft auf den Grundton. Präzession: die Form dreht sich jeden Takt ein Stück weiter.
//  Tonhöhe:    Ein Körper im Schwerefeld des Grundtons. Jeder Schlag gibt ihm einen Stoß (Schwung), die Schwerkraft
//              zieht ihn zurück (Feder zum Grundton, gedämpft). Viel Schwerkraft = bleibt am Grundton (flacher Hitech-Lead),
//              wenig = wandert weit (Melodie). Ergebnis wird auf den Tonvorrat gerundet (Grundton / + Quinte / Skala).
//  Ball:       Fill am Pattern-Ende wie ein fallender Ball: jeder Aufprall kommt schneller (Abstand × Rückprall),
//              bis zum Zweiunddreißigstel-Roll; die Tonhöhe fällt dabei Schritt für Schritt auf den Grundton (oder steigt).
//  Kick-Regel: keine Note beginnt vor einem Beat und läuft über ihn (wie im Lead seit 16.12.).
//
// Reines C++, ganzzahliger Zufall mit Seed -> auf Windows und Mac identisch.
#include "Pattern.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace psy::orbit
{

constexpr int kRing = 16;   // Punkte auf dem Kreis = Sechzehntel pro Takt

struct Settings
{
    int bars = 1;            // 1, 2 oder 4 Takte
    int corners = 5;         // Form A: 1..16 Ecken
    int rotate = 0;          // Drehung Form A in Sechzehnteln (0..15)
    int corners2 = 0;        // Form B: 0 = aus, sonst 1..16 Ecken
    int rotate2 = 0;         // Drehung Form B
    int precess = 0;         // Präzession: zusätzliche Drehung pro Takt (0..15)
    float gravity = 0.6f;    // 0..1 Schwerkraft zum Grundton
    float energy = 0.5f;     // 0..1 Schwung (wie weit ein Stoß trägt)
    int tones = 2;           // 0 = Grundton (Oktaven), 1 = Grundton + Quinte, 2 = Skala
    float length = 0.85f;    // 0.15..1 Anteil der Note bis zur nächsten Ecke
    int ball = 0;            // 0 = aus, 1 = letzter halber Takt, 2 = letzter Takt
    bool ballUp = false;     // Ball-Töne steigen statt zu fallen
    bool kickFree = false;   // Ecken auf der Kick eine Sechzehntel später setzen
    uint32_t seed = 1;
};

// kleiner, plattformgleicher Zufall (xorshift32)
struct Rand
{
    uint32_t s;
    explicit Rand (uint32_t seed) : s (seed == 0 ? 0x9e3779b9u : seed) {}
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float uni() { return (float) (next() >> 8) * (1.0f / 16777216.0f); }   // 0..1
    float bi() { return uni() * 2.0f - 1.0f; }                             // -1..1
};

inline const char* shapeName (int corners)
{
    static const char* names[] = { "aus", "Punkt", "Linie", "Dreieck", "Viereck", "Fünfeck", "Sechseck", "Siebeneck", "Achteck",
                                   "Neuneck", "Zehneck", "Elfeck", "Zwölfeck", "13-Eck", "14-Eck", "15-Eck", "16-Eck" };
    return names[std::clamp (corners, 0, 16)];
}

inline int posMod16 (int x) { return ((x % kRing) + kRing) % kRing; }

// Ecken einer Form auf dem Kreis (Positionen 0..15, aufsteigend), Drehung schon eingerechnet
inline std::vector<int> cornerPositions (int corners, int rotation)
{
    std::vector<int> out;
    corners = std::clamp (corners, 0, kRing);
    for (int i = 0; i < corners; ++i) out.push_back (posMod16 ((i * kRing) / corners + rotation));
    std::sort (out.begin(), out.end());
    out.erase (std::unique (out.begin(), out.end()), out.end());
    return out;
}

inline int rotationA (const Settings& s, int bar) { return s.rotate + bar * s.precess; }
inline int rotationB (const Settings& s, int bar) { return s.rotate2 + bar * s.precess; }

// Art eines Schlags: 1 = nur Form A, 2 = nur Form B (Antwort), 3 = beide (Kreuzung -> Grundton)
struct Hit { int step; int kind; };

inline std::vector<Hit> hitsForBar (const Settings& s, int bar)
{
    int kinds[kRing] = {};
    for (int p : cornerPositions (s.corners, rotationA (s, bar))) kinds[p] |= 1;
    if (s.corners2 > 0)
        for (int p : cornerPositions (s.corners2, rotationB (s, bar))) kinds[p] |= 2;
    if (s.kickFree)
    {
        // Ecke auf der Kick -> eine Sechzehntel später, falls dort frei (sonst bleibt sie, es fällt nie eine Note weg)
        for (int p = 0; p < kRing; p += 4)
            if (kinds[p] != 0 && kinds[p + 1] == 0) { kinds[p + 1] = kinds[p]; kinds[p] = 0; }
    }
    std::vector<Hit> out;
    for (int p = 0; p < kRing; ++p) if (kinds[p] != 0) out.push_back ({ bar * kRing + p, kinds[p] });
    return out;
}

// Tonvorrat in Skalenstufen (n = Töne der Skala), Bereich eine Oktave unter bis zwei über dem Grundton
inline std::vector<int> palette (int tones, int n)
{
    std::vector<int> pal;
    n = std::max (1, n);
    const int fifth = std::clamp ((int) std::lround (n * 7.0 / 12.0), 1, std::max (1, n - 1));
    for (int o = -1; o <= 2; ++o)
    {
        if (tones <= 0) pal.push_back (o * n);
        else if (tones == 1) { pal.push_back (o * n); if (o < 2) pal.push_back (o * n + fifth); }
        else for (int d = 0; d < n; ++d) if (o < 2 || d == 0) pal.push_back (o * n + d);
    }
    std::sort (pal.begin(), pal.end());
    return pal;
}

inline int nearestIn (const std::vector<int>& pal, float x)
{
    int best = pal.front(); float bd = 1.0e9f;
    for (int d : pal) { const float dd = std::abs ((float) d - x); if (dd < bd - 1.0e-4f) { bd = dd; best = d; } }
    return best;
}

// Index im Tonvorrat (für Ball-Schritte)
inline int indexIn (const std::vector<int>& pal, int d)
{
    for (int i = 0; i < (int) pal.size(); ++i) if (pal[(size_t) i] == d) return i;
    return 0;
}

// Kick-Regel: Note, die nicht auf dem Beat beginnt, endet spätestens auf dem nächsten Beat
inline float kickCap (int step, float len)
{
    const int inBeat = step % 4;
    if (inBeat == 0) return len;
    return std::min (len, (float) (4 - inBeat));
}

// Ball: Aufprall-Zeitpunkte in Zweiunddreißigsteln ab Beginn des Bereichs (Länge len32).
// Abstände bilden eine geometrische Reihe (Rückprall r): erster Abstand = len32 · (1 − r), damit die Summe genau
// den Bereich füllt – der Ball „kommt“ am Ende des Bereichs zur Ruhe (dort Zweiunddreißigstel bis zum Schluss).
inline std::vector<int> ballTimes32 (int len32, float gravity)
{
    std::vector<int> t;
    const double r = 0.68 - 0.16 * (double) std::clamp (gravity, 0.0f, 1.0f);   // mehr Schwerkraft = schneller dichter
    double gap = len32 * (1.0 - r), pos = 0.0;
    int guard = 0;
    while ((int) std::lround (pos) < len32 && guard++ < 96)
    {
        const int p = (int) std::lround (pos);
        if (t.empty() || p > t.back()) t.push_back (p);
        pos += std::max (1.0, gap);
        gap *= r;
    }
    return t;
}

// Das ganze Pattern bauen (Stufen relativ zum Grundton; Länge = bars · 16 Sechzehntel)
inline Pattern build (const Settings& sIn, int scaleSize)
{
    Settings s = sIn;
    s.bars = std::clamp (s.bars, 1, 4);
    const int n = std::max (1, scaleSize);
    const int len = s.bars * kRing;
    Pattern p;
    p.steps.assign ((size_t) len, Step {});

    std::vector<Hit> hits;
    for (int b = 0; b < s.bars; ++b) { auto h = hitsForBar (s, b); hits.insert (hits.end(), h.begin(), h.end()); }

    // Ball-Bereich am Ende freiräumen
    const int ballLen = s.ball == 1 ? 8 : s.ball == 2 ? 16 : 0;
    const int ballStart = len - ballLen;
    if (ballLen > 0) hits.erase (std::remove_if (hits.begin(), hits.end(), [&] (const Hit& h) { return h.step >= ballStart; }), hits.end());

    const auto pal = palette (s.tones, n);
    Rand r (s.seed * 2654435761u + 12345u);

    // Schwerkraft: Feder zum Grundton, gedämpft; Stoß pro Schlag
    float x = 0.0f, v = 0.0f;
    const float g = std::clamp (s.gravity, 0.0f, 1.0f), e = std::clamp (s.energy, 0.0f, 1.0f);
    int lastA = 0;
    for (size_t i = 0; i < hits.size(); ++i)
    {
        const auto& h = hits[i];
        int deg;
        if (i == 0) { deg = 0; x = 0.0f; v = 0.0f; }   // Anker: das Pattern beginnt auf dem Grundton
        else
        {
            v = 0.55f * v + e * (float) n * 0.9f * r.bi() - g * 0.85f * x;
            x = std::clamp (x + v, (float) pal.front(), (float) pal.back());
            deg = nearestIn (pal, x);
        }
        if (h.kind == 3 && i != 0) { deg = 0; x *= 0.3f; v = 0.0f; }   // Kreuzung beider Formen: Grundton
        if (h.kind == 2) deg = std::min (lastA + n, pal.back());       // nur Form B: Antwort eine Oktave höher
        else lastA = deg;

        auto& st = p.steps[(size_t) h.step];
        st.on = true;
        st.degree = deg;
        st.velocity = h.kind == 1 ? 0.8f : 0.9f;
        const int next = (i + 1 < hits.size()) ? hits[i + 1].step : (ballLen > 0 ? ballStart : len + (hits.empty() ? 0 : hits.front().step));
        const float room = (float) std::max (1, next - h.step);
        float gl = std::max (0.5f, room * std::clamp (s.length, 0.15f, 1.0f));
        gl = std::min (gl, room);            // nie in die nächste Ecke hinein
        st.gate = kickCap (h.step, gl);
    }

    // Ball-Fill
    if (ballLen > 0)
    {
        const auto t32 = ballTimes32 (ballLen * 2, g);
        // Aufpralle pro Sechzehntel: einer = Note, zwei = Zweiunddreißigstel-Roll
        std::vector<int> stepsHit, cnt;
        for (int t : t32)
        {
            const int stp = ballStart + t / 2;
            if (stp >= len) break;
            if (! stepsHit.empty() && stepsHit.back() == stp) ++cnt.back();
            else { stepsHit.push_back (stp); cnt.push_back (1); }
        }
        const int rootIdx = indexIn (pal, 0);
        const int k = (int) stepsHit.size();
        // Tonhöhe: oben anfangen und pro Aufprall eine Stufe Richtung Grundton fallen (bzw. vom Grundton steigen)
        int idx = s.ballUp ? rootIdx : std::min ((int) pal.size() - 1, rootIdx + std::min (std::max (0, k - 1), 7));
        for (int i = 0; i < k; ++i)
        {
            auto& st = p.steps[(size_t) stepsHit[(size_t) i]];
            st = Step {};
            st.on = true;
            st.degree = pal[(size_t) std::clamp (idx, 0, (int) pal.size() - 1)];
            st.velocity = 0.85f;
            st.ratchet = cnt[(size_t) i] >= 2 ? 2 : 1;
            const int next = i + 1 < k ? stepsHit[(size_t) i + 1] : len;
            st.gate = cnt[(size_t) i] >= 2 ? 1.0f : kickCap (stepsHit[(size_t) i], (float) std::max (1, next - stepsHit[(size_t) i]) * 0.9f);
            if (s.ballUp) idx = std::min ((int) pal.size() - 1, idx + 1);
            else if (idx > rootIdx) --idx;
        }
    }
    return p;
}

// Anzahl Noten (für Anzeige und Tests)
inline int noteCount (const Pattern& p) { int c = 0; for (auto& st : p.steps) c += st.on ? 1 : 0; return c; }

} // namespace psy::orbit
