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
#include <algorithm>
#include <cmath>
#include <random>
#include <vector>

namespace psy::journey
{
constexpr int numChapters = 13;
constexpr int classicChapters = 7;   // 1–7 wie bisher, 8–13 neu (standardmäßig aus)

inline const std::vector<const char*>& chapterNames()
{
    static const std::vector<const char*> n = { "Spirale", "Mutter-Skalen", "Spiegel", "Quarten → Quinten", "Dur & Moll", "Terz-DNA", "Torus",
                                                "Supernova", "Schwarzes Loch", "Pulsar", "Komet", "Spiralnebel", "Mondphasen" };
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
    int scaleMode = 0;           // ScaleMode: Strict / Constrain / Hybrid
    // Intelligenz <-> Chaos: 0 = die Reise wie gebaut, höher = neue Melodien aus dem Material (immer in der Skala)
    float chaos = 0.0f;
    uint32_t seed = 1;           // NEU WÜRFELN
    int pass = 0;                // "Entwickeln": Nummer des Durchlaufs
    // Reise 2.0 (alles 0 = genau wie bisher)
    float variety = 0.0f;        // Vielfalt: Kapitel-Reihenfolge, Strahlen, Rhythmus, Tempo, Oktaven je Reise anders
    float arc = 0.0f;            // Bogen: Spannungsbogen über die Kapitel (ruhig -> Höhepunkt -> Breakdown -> Rückkehr)
    float motif = 0.0f;          // Leitmotiv: ein Motiv vom Anfang kommt verwandelt wieder
    bool endless = false;        // endlos: jede Runde entwickelt sich weiter (Reihenfolge, Material)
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
        std::mt19937 vr (s.seed * 7919u + (uint32_t) c * 104729u + (uint32_t) (s.endless ? s.pass : 0) * 31337u);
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
                std::vector<int> rays { 0, 1, 2, 3, 4, 5, 6, 7 };
                if (s.variety > 0.25f)
                {
                    std::shuffle (rays.begin() + 1, rays.end(), vr);
                    rays.resize ((size_t) std::max (4, 8 - (int) std::lround (s.variety * 4.0f)));
                }
                for (int ray : rays)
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
            case 7:   // Supernova: die Intervalle wachsen immer weiter, am Ende explodiert alles
            {
                int n = r;
                for (int i = 1; i <= 11; ++i)
                {
                    n = r + (i % 2 == 0 ? i : -i) + (i > 6 ? 12 : 0);
                    note (std::clamp (n, 0, 127), i > 8 ? 0.5 : 1.0, 0.6f + 0.035f * (float) i, -1, i % 2 == 0 ? 1 : -1);
                }
                chord ({ r - 12, r, r + 7, r + 16, r + 24 }, 3.0, 1.0f, -1, 1);
                break;
            }
            case 8:   // Schwarzes Loch: von weit außen zieht alles in die Mitte
            {
                for (int i = 0; i < 12; ++i)
                {
                    const int d = 24 - 2 * i;
                    note (r + (i % 2 == 0 ? d : -d), 1.0, 0.95f - 0.03f * (float) i, -1, i % 2 == 0 ? 1 : -1);
                }
                chord ({ r - 1, r, r + 1 }, 2.0, 0.7f, -1, 1);
                note (r, 2.0, 0.9f, -1, 1);
                break;
            }
            case 9:   // Pulsar: ein Ton als Signal – rhythmisch, mit Oktav-Blitzen
            {
                static const int pat[16] = { 1, 0, 0, 1, 0, 0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 0 };
                for (int rep = 0; rep < 2; ++rep)
                    for (int i = 0; i < 16; ++i)
                    {
                        if (! pat[i]) { out.push_back ({ 0.5, {}, 0.0f, -1, 1, false }); continue; }
                        const bool blitz = (i == 11 && rep == 1) || i == 6;
                        note (r + (blitz ? 12 : 0), 0.5, i == 0 ? 1.0f : 0.72f, -1, 1);
                    }
                break;
            }
            case 10:  // Komet: schneller Lauf über drei Oktaven, langsamer Schweif zurück
            {
                static const int sc[] = { 0, 2, 3, 5, 7, 8, 10 };
                for (int i = 0; i < 21; ++i) note (r - 12 + 12 * (i / 7) + sc[i % 7], 0.5, 0.7f + 0.012f * (float) i, -1, 1);
                note (r + 24, 1.0, 1.0f, -1, 1);
                for (int i = 0; i < 4; ++i) note (r + 19 - 7 * i, 1.5, 0.8f - 0.08f * (float) i, -1, -1);
                break;
            }
            case 11:  // Spiralnebel: Fibonacci-Schritte, die Spirale dreht sich durch die Oktaven
            {
                int a = 1, b = 1, n = r;
                for (int i = 0; i < 14; ++i)
                {
                    note (n, 1.0, 0.75f + 0.015f * (float) i, -1, i % 2 == 0 ? 1 : -1);
                    const int step = a % 12;
                    n = r + posMod (n - r + step, 24) - (i % 3 == 2 ? 12 : 0);
                    const int t = a + b; a = b; b = t;
                }
                chord ({ r, r + posMod (13, 12), r + posMod (21, 12) + 12 }, 2.0, 0.85f, -1, 1);
                break;
            }
            case 12:  // Mondphasen: Neumond, Sichel, Halbmond, Vollmond – und zurück (Klänge atmen)
            {
                const std::vector<std::vector<int>> phases { { r }, { r, r + 7 }, { r, r + 3, r + 7 }, { r - 12, r, r + 3, r + 7, r + 12 },
                                                             { r, r + 3, r + 7 }, { r, r + 7 }, { r } };
                for (size_t i = 0; i < phases.size(); ++i)
                {
                    note (phases[i].back(), 1.0, 0.7f, -1, i < 3 ? 1 : -1);
                    chord (phases[i], 2.0, 0.6f + 0.1f * (float) std::min (i, phases.size() - 1 - i), -1, i < 3 ? 1 : -1);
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

// ============================================================================
//  Intelligenz <-> Chaos: aus dem Material eines Kapitels neue Melodien bauen.
//  Regeln: nur Skalentöne, Akkordtöne auf schweren Zählzeiten, Motive mit Frage/Antwort,
//  keine Sprünge über eine Oktave, nach großem Sprung Gegenbewegung, Phrasenende auf Grundton/Quinte.
//  Die Länge jedes Kapitels bleibt gleich -> passt weiter ins Arrangement.
// ============================================================================
namespace chaos
{
    struct Step { bool on = false; int len = 1; int deg = 0; float vel = 0.8f; };

    inline int third (int n) { return (int) std::lround (2.0 * n / 7.0); }
    inline int fifth (int n) { return (int) std::lround (4.0 * n / 7.0); }
    inline bool chordTone (int d, int rootDeg, int n)
    {
        const int p = posMod (d - rootDeg, n);
        return p == 0 || p == third (n) || p == fifth (n);
    }
    inline int nearestChordTone (int d, int rootDeg, int n)
    {
        for (int k = 0; k <= n; ++k)
        {
            if (chordTone (d - k, rootDeg, n)) return d - k;   // bei Gleichstand nach unten (löst auf)
            if (chordTone (d + k, rootDeg, n)) return d + k;
        }
        return d;
    }
    // Grundton oder Quinte, nahe am letzten Ton
    inline int resolveTone (int d, int rootDeg, int n)
    {
        int best = d, bestDist = 1000;
        for (int o = -2; o <= 3; ++o)
            for (int t : { 0, fifth (n) })
            {
                const int c = rootDeg + o * n + t;
                if (std::abs (c - d) < bestDist) { bestDist = std::abs (c - d); best = c; }
            }
        return best;
    }
    inline int fold (int d, int lo, int hi, int n)
    {
        while (d < lo) d += n;
        while (d > hi) d -= n;
        return d;
    }

    struct Walker
    {
        std::mt19937& r; int n; int rootDeg; float chaos; int lo, hi;
        int lastMove = 0;
        float uni() { return std::uniform_real_distribution<float> (0.0f, 1.0f) (r); }

        int next (int prev, bool strong)
        {
            // Schritte bevorzugt, Sprünge mit mehr Chaos häufiger, nie mehr als eine Oktave
            struct Opt { int mv; float w; };
            std::vector<Opt> opts {
                { 0, 0.8f }, { 1, 5.0f }, { -1, 5.0f }, { 2, 3.0f }, { -2, 3.0f }, { 3, 1.2f }, { -3, 1.2f },
                { 4, 0.3f + 1.0f * chaos }, { -4, 0.3f + 1.0f * chaos }, { n, 0.6f * chaos }, { -n, 0.6f * chaos } };
            float sum = 0.0f;
            for (auto& o : opts)
            {
                if (std::abs (lastMove) >= 3 && o.mv * lastMove > 0) o.w = 0.0f;   // nach großem Sprung: Gegenbewegung
                const int c = prev + o.mv;
                if (c < lo || c > hi) o.w = 0.0f;
                sum += o.w;
            }
            int d = prev;
            if (sum > 0.0f)
            {
                float x = uni() * sum;
                for (auto& o : opts) if ((x -= o.w) <= 0.0f) { d = prev + o.mv; break; }
            }
            if (strong && ! chordTone (d, rootDeg, n) && uni() < 0.8f - 0.4f * chaos)
                d = nearestChordTone (d, rootDeg, n);
            d = fold (d, lo, hi, n);
            lastMove = d - prev;
            return d;
        }
    };

    // Eine Melodie-Strecke (nur Einzeltöne) neu erfinden. Raster u Beats, startBeat für schwere Zählzeiten.
    inline std::vector<Step> melody (const std::vector<Step>& orig, double u, double startBeat,
                                     int rootDeg, int n, float chaos, std::mt19937& r, int prevDeg = -100000)
    {
        const int N = (int) orig.size();
        std::vector<Step> out ((size_t) N);
        if (N == 0) return out;
        Walker w { r, n, rootDeg, chaos, rootDeg - n, rootDeg + 2 * n };
        auto uni = [&] { return w.uni(); };
        auto strongAt = [&] (int i) { const double b = startBeat + i * u; return std::abs (b - std::round (b)) < 1e-4; };

        const int stepsPerBeat = std::max (1, (int) std::lround (1.0 / u));
        const int M = std::max (1, std::min (N, stepsPerBeat * (N >= 8 * stepsPerBeat ? 4 : 2)));   // Motiv: 1 Takt (lange Strecken) bzw. 2 Viertel
        std::vector<Step> motif;                 // erstes neues Motiv (relativ zum ersten Ton)
        int prev = orig[0].deg;
        for (int s = 0, k = 0; s < N; s += M, ++k)
        {
            const int size = std::min (M, N - s);
            const bool fresh = uni() < chaos * 1.15f;
            if (! fresh)
            {
                // Variation des Originals: mit wenig Chaos nur leicht verändert
                for (int i = 0; i < size; ++i)
                {
                    auto st = orig[(size_t) (s + i)];
                    if (st.on && i > 0 && uni() < chaos * 0.3f) st.on = false;                       // Pause
                    if (st.on && uni() < chaos * 0.45f) st.deg = w.next (prev, strongAt (s + i));    // anderer Ton
                    else if (st.on && uni() < chaos * 0.2f) st.deg += (uni() < 0.5f ? n : -n);       // Oktave
                    if (st.on) { st.deg = fold (st.deg, w.lo, w.hi, n); prev = st.deg; }
                    out[(size_t) (s + i)] = st;
                }
            }
            else if (! motif.empty() && uni() < 0.55f)
            {
                // Motiv wiederholen (auf neuem Ton) – das Ende antwortet neu
                const int shift = prev - motif[0].deg + (uni() < 0.5f ? 0 : (uni() < 0.5f ? 1 : -1));
                const int keepTo = size - 1 - (int) (uni() * 2.0f);
                for (int i = 0; i < size; ++i)
                {
                    Step st = i < (int) motif.size() ? motif[(size_t) i] : Step {};
                    if (st.on)
                    {
                        st.deg = (i <= keepTo) ? fold (st.deg + shift, w.lo, w.hi, n) : w.next (prev, strongAt (s + i));
                        prev = st.deg;
                    }
                    out[(size_t) (s + i)] = st;
                }
            }
            else
            {
                // ganz neues Motiv
                std::vector<Step> blk ((size_t) size);
                const float density = 0.9f - 0.35f * chaos;
                for (int i = 0; i < size; ++i)
                {
                    Step st;
                    st.on = (i == 0) || strongAt (s + i) ? uni() < 0.95f || i == 0 : uni() < density;
                    if (st.on) { st.deg = w.next (prev, strongAt (s + i)); prev = st.deg; }
                    blk[(size_t) i] = st;
                }
                if (motif.empty()) motif = blk;
                for (int i = 0; i < size; ++i) out[(size_t) (s + i)] = blk[(size_t) i];
            }
        }
        if (! out[0].on) { out[0].on = true; out[0].deg = orig[0].deg; }

        // Längen: bis zum nächsten Ton (max. 2 Schritte, mit Chaos auch länger/kürzer)
        int lastOn = -1;
        for (int i = 0; i < N; ++i)
        {
            if (! out[(size_t) i].on) continue;
            int j = i + 1;
            while (j < N && ! out[(size_t) j].on) ++j;
            out[(size_t) i].len = std::max (1, std::min (j - i, uni() < chaos * 0.4f ? 4 : 2));
            out[(size_t) i].vel = strongAt (i) ? 1.0f : 0.74f + 0.12f * uni();
            lastOn = i;
        }
        // Phrasenende: Grundton oder Quinte
        if (lastOn >= 0)
        {
            auto& e = out[(size_t) lastOn];
            e.deg = resolveTone (e.deg, rootDeg, n);
            e.len = N - lastOn;
            e.vel = 0.95f;
        }
        // keine Sprünge über eine Oktave (auch nicht zum Ton davor)
        int p = prevDeg;
        for (auto& st : out)
            if (st.on)
            {
                if (p > -100000) { while (st.deg - p > n) st.deg -= n; while (p - st.deg > n) st.deg += n; }
                p = st.deg;
            }
        return out;
    }
}

namespace detail
{
    // Tonvorrat für den Chaos-Generator: deine Skala oder (Strict) die Töne der Struktur selbst
    struct PcSet
    {
        int root = 0;
        std::vector<int> steps { 0 };
        static PcSet fromKey (const Key& k) { return { k.root, k.steps() }; }
        static PcSet fromNotes (int rootNote, const std::vector<int>& notes)
        {
            PcSet p; p.root = posMod (rootNote, 12); p.steps = { 0 };
            for (int x : notes) p.steps.push_back (posMod (x - rootNote, 12));
            std::sort (p.steps.begin(), p.steps.end());
            p.steps.erase (std::unique (p.steps.begin(), p.steps.end()), p.steps.end());
            return p;
        }
        int size() const { return (int) steps.size(); }
        int degreeToNote (int d) const { const int n = size(); return root + 12 * floorDiv (d, n) + steps[(size_t) posMod (d, n)]; }
        int nearestDegree (int note) const
        {
            const int n = size();
            const int guess = floorDiv (note - root, 12) * n;
            int best = guess, bestDist = 1000;
            for (int d = guess - n; d <= guess + 2 * n; ++d)
            {
                const int dist = std::abs (degreeToNote (d) - note);
                if (dist < bestDist) { bestDist = dist; best = d; }
            }
            return best;
        }
    };

    inline void reimagine (std::vector<Event>& ev, int rootNote, const Settings& s, const Key& key)
    {
        if (s.chaos <= 0.001f || ev.empty()) return;
        const float ch = std::clamp (s.chaos, 0.0f, 1.0f);
        std::mt19937 r (s.seed * 2654435761u + (uint32_t) s.pass * 40503u + 977u);
        auto uni = [&] { return std::uniform_real_distribution<float> (0.0f, 1.0f) (r); };
        const PcSet keySet = PcSet::fromKey (key);
        const bool strict = s.scaleMode == (int) ScaleMode::Strict;
        const bool hybrid = s.scaleMode == (int) ScaleMode::Hybrid;
        static constexpr int none = -100000;   // static: MSVC braucht das in Lambdas ohne Capture
        auto fold = [] (int x, int ref) { if (ref == none) return x; while (x - ref > 12) x -= 12; while (ref - x > 12) x += 12; return std::clamp (x, 0, 127); };

        std::vector<Event> out;
        size_t i = 0;
        int lastNote = none, lastChapter = -1;
        while (i < ev.size())
        {
            if (ev[i].chapter != lastChapter) { lastNote = none; lastChapter = ev[i].chapter; }
            // Zusammenklang oder Pause: mit Chaos manchmal gebrochen (als Arpeggio), sonst Umkehrung
            if (ev[i].cluster || ev[i].notes.size() != 1)
            {
                auto e = ev[i++];
                if (e.notes.size() >= 2 && uni() < ch * 0.5f)
                {
                    auto ns = e.notes;
                    std::sort (ns.begin(), ns.end());
                    const double u = e.length >= 2.0 ? 0.5 : 0.25;
                    const int cnt = std::max (1, (int) std::floor (e.length / u + 1e-6));
                    const int shape = (int) (uni() * 3.0f);   // auf, ab, auf-ab
                    for (int k = 0; k < cnt; ++k)
                    {
                        int idx = k % (int) ns.size();
                        if (shape == 1) idx = (int) ns.size() - 1 - idx;
                        if (shape == 2) { const int per = 2 * ((int) ns.size() - 1); const int q = per > 0 ? k % per : 0; idx = q < (int) ns.size() ? q : per - q; }
                        Event a = e;
                        a.start = e.start + k * u;
                        a.length = (k == cnt - 1) ? e.start + e.length - a.start : u;
                        const int x = fold (ns[(size_t) idx], lastNote);   // nie mehr als eine Oktave
                        a.notes = { x };
                        lastNote = x;
                        a.cluster = false;
                        a.velocity = k == 0 ? e.velocity : e.velocity * 0.85f;
                        out.push_back (a);
                    }
                    continue;
                }
                if (e.notes.size() >= 2 && uni() < ch * 0.4f)
                {
                    std::sort (e.notes.begin(), e.notes.end());
                    if (e.notes.front() + 12 <= 127) { e.notes.push_back (e.notes.front() + 12); e.notes.erase (e.notes.begin()); }
                }
                out.push_back (e);
                if (e.notes.size() >= 2) lastNote = none;   // nach einem Zusammenklang darf die Melodie frei ansetzen (Pausen nicht)
                continue;
            }
            // eine zusammenhängende Strecke Einzeltöne desselben Kapitels
            size_t j = i;
            while (j < ev.size() && ! ev[j].cluster && ev[j].notes.size() == 1 && ev[j].chapter == ev[i].chapter) ++j;
            std::vector<int> runNotes;
            for (size_t k = i; k < j; ++k) runNotes.push_back (ev[k].notes[0]);
            const PcSet set = strict ? PcSet::fromNotes (rootNote, runNotes) : keySet;   // Strict: die Struktur selbst
            const int n = set.size();
            const int rootDeg = set.nearestDegree (rootNote);
            auto toNote = [&] (int d) { return std::clamp (set.degreeToNote (d), 0, 127); };

            // Raster aus den Einsätzen (nicht aus den Längen – Akzente sind kürzer als ihr Platz)
            const double t0 = ev[i].start;
            const double t1 = j < ev.size() ? ev[j].start : ev[j - 1].start + ev[j - 1].length;
            double u = t1 - t0;
            for (size_t k = i + 1; k < j; ++k) u = std::min (u, ev[k].start - ev[k - 1].start);
            u = std::max (u, 1e-3);
            const int N = std::max (1, (int) std::floor ((t1 - t0) / u + 1e-6));
            std::vector<chaos::Step> orig ((size_t) N);
            for (size_t k = i; k < j; ++k)
            {
                const int st = std::clamp ((int) std::lround ((ev[k].start - t0) / u), 0, N - 1);
                orig[(size_t) st] = { true, 1, set.nearestDegree (ev[k].notes[0]), ev[k].velocity };
            }
            int gapDeg = orig[0].deg;
            for (auto& o : orig) { if (o.on) gapDeg = o.deg; else o.deg = gapDeg; }   // Lücken: Ton des Vorgängers merken

            const auto mel = chaos::melody (orig, u, t0, rootDeg, n, ch, r, lastNote == none ? none : set.nearestDegree (lastNote));
            const size_t runStart = out.size();
            for (int k = 0; k < N; ++k)
            {
                const auto& st = mel[(size_t) k];
                if (! st.on) continue;
                const auto& src = ev[std::min (j - 1, i + (size_t) std::min (k, (int) (j - i) - 1))];
                const double start = t0 + k * u;
                double len = st.len * u;
                if (k + st.len >= N) len = t1 - start;   // letzter Ton füllt bis zum Ende der Strecke
                // Ratchet bei viel Chaos: lange Töne doppelt anschlagen
                if (ch > 0.6f && st.len >= 2 && uni() < (ch - 0.6f) * 1.2f)
                {
                    Event a = src; a.start = start; a.length = len * 0.5; a.notes = { toNote (st.deg) }; a.velocity = st.vel; a.cluster = false;
                    Event b = a; b.start = start + len * 0.5; b.length = len - a.length; b.velocity = st.vel * 0.72f;
                    out.push_back (a); out.push_back (b);
                    continue;
                }
                Event a = src;
                a.start = start; a.length = len; a.notes = { toNote (st.deg) }; a.velocity = st.vel; a.cluster = false;
                out.push_back (a);
            }
            // Hybrid: fremde Strukturtöne als Akzent auf leichten Zählzeiten – als Halbton/Ganzton zum nächsten Ton
            if (hybrid)
            {
                std::vector<int> foreign;
                for (int x : runNotes) if (! key.isInScale (x)) foreign.push_back (posMod (x, 12));
                for (size_t k = runStart; ! foreign.empty() && k + 1 < out.size(); ++k)
                {
                    auto& a = out[k];
                    const auto& nx = out[k + 1];
                    if (a.notes.size() != 1 || nx.notes.size() != 1) continue;
                    if (std::abs (a.start - std::round (a.start)) < 1e-4) continue;   // schwere Zählzeit bleibt Skalenton
                    if (uni() > 0.25f + 0.35f * ch) continue;
                    const int target = nx.notes[0];
                    for (int d : { -1, 1, -2, 2 })
                        if (std::find (foreign.begin(), foreign.end(), posMod (target + d, 12)) != foreign.end()
                            && std::abs (target + d - a.notes[0]) <= 12)
                        {
                            a.notes = { std::clamp (target + d, 0, 127) };
                            a.velocity *= 0.8f;
                            a.length = std::min (a.length, nx.start - a.start) * 0.6;
                            break;
                        }
                }
            }
            // nie mehr als eine Oktave Abstand (auch zum Ton vor der Strecke) – Tonklasse bleibt
            for (size_t k = runStart; k < out.size(); ++k)
                if (out[k].notes.size() == 1) { out[k].notes[0] = fold (out[k].notes[0], lastNote); lastNote = out[k].notes[0]; }
            i = j;
        }
        std::stable_sort (out.begin(), out.end(), [] (const Event& a, const Event& b) { return a.start < b.start; });
        // Position im Kapitel neu zählen (für die Ansicht)
        for (size_t k = 0; k < out.size();)
        {
            size_t m = k;
            while (m < out.size() && out[m].chapter == out[k].chapter) ++m;
            for (size_t q = k; q < m; ++q) { out[q].index = (int) (q - k); out[q].count = (int) (m - k); }
            k = m;
        }
        ev = std::move (out);
    }
}

inline double naturalChapterSteps (int c, int root = 60)
{
    double t = 0.0;
    Settings s;
    for (auto& e : detail::chapter (c, root, s)) t += e.steps;
    return t;
}

// Spannungsbogen über die Kapitel (wiederholt sich alle 8 Kapitel)
inline float arcIntensity (int globalChapter)
{
    static const float curve[8] = { 0.25f, 0.45f, 0.65f, 0.85f, 1.0f, 0.3f, 0.55f, 0.75f };
    return curve[posMod (globalChapter, 8)];
}

// Die ganze Reise (bzw. die aktiven Kapitel) als Ereignisse in Beats
inline std::vector<Event> build (int rootNote, const Settings& s, const Key& key)
{
    std::vector<Event> out;
    double t = 0.0;
    // Reihenfolge der Kapitel: wie gebaut, mit Vielfalt gemischt (endlos: jede Runde neu)
    std::vector<int> order;
    for (int c = 0; c < numChapters; ++c) if ((s.chapterMask & (1u << c)) != 0) order.push_back (c);
    std::mt19937 vr (s.seed * 2246822519u + (uint32_t) (s.endless ? s.pass : 0) * 3266489917u + 11u);
    auto uni = [&] { return std::uniform_real_distribution<float> (0.0f, 1.0f) (vr); };
    if (s.variety > 0.001f && order.size() > 2)
    {
        if (uni() < 0.35f + 0.65f * s.variety) std::shuffle (order.begin(), order.end(), vr);
    }
    std::vector<int> motifIv;                  // Leitmotiv: Intervalle der ersten Töne
    int slot = 0;
    for (int c : order)
    {
        const auto raw = detail::chapter (c, rootNote, s);
        double steps = 0.0;
        for (auto& e : raw) steps += e.steps;
        // Reise-Tempo gilt immer (auch bei fester Kapitel-Länge): früher wurde das Kapitel in die feste Länge
        // gestaucht/gedehnt (dichte Kapitel klangen dadurch plötzlich viel schneller). Jetzt wird stattdessen aufgefüllt bzw. verlängert.
        double unit = s.stepBeats;
        // Vielfalt: Tempo (halbe/doppelte Zeit), Oktave, Rhythmus pro Kapitel
        int octave = 0, rhythm = 0;
        if (s.variety > 0.001f)
        {
            const float x = uni();
            if (s.barsPerChapter <= 0 && x < s.variety * 0.25f) unit *= 0.5;
            else if (s.barsPerChapter <= 0 && x > 1.0f - s.variety * 0.15f) unit *= 2.0;
            const float o = uni();
            octave = o < s.variety * 0.18f ? -12 : (o > 1.0f - s.variety * 0.22f ? 12 : 0);
            rhythm = uni() < s.variety * 0.8f ? 1 + (int) (uni() * 3.0f) : 0;
        }
        // Bogen
        const int globalChapter = (s.endless ? s.pass * (int) order.size() : 0) + slot;
        const float inten = s.arc > 0.001f ? arcIntensity (globalChapter) : 0.6f;
        const float arcVel = 1.0f + s.arc * (inten - 0.6f) * 0.7f;
        if (s.arc > 0.5f && inten >= 0.99f) octave += 12;                        // Höhepunkt: eine Oktave höher
        const bool thin = s.arc > 0.001f && inten < 0.31f;                       // Breakdown: weniger Töne
        // Kapitel auf ein ganzes Raster auffüllen (letzter Klang hält länger) -> passt ins Arrangement.
        // Natürlich: Raster 1 Takt. Feste Länge (1/2/4/8 Takte): kurze Kapitel werden auf diese Länge aufgefüllt,
        // dichte Kapitel auf das nächste Vielfache verlängert – es wird kein Ton abgeschnitten und nichts gestaucht.
        double padSteps = 0.0;
        {
            const double gridSteps = 4.0 * (double) std::max (1, s.barsPerChapter) / unit;
            padSteps = std::ceil (steps / gridSteps - 1e-6) * gridSteps - steps;
        }
        int idx = 0, groupRay = -2, groupPole = 0, groupPos = 0, singles = 0;
        const size_t chapterStart = out.size();
        for (auto& e : raw)
        {
            Event ev;
            ev.start = t;
            ev.length = (e.steps + (idx == (int) raw.size() - 1 ? padSteps : 0.0)) * unit;
            // geschützt: Grundton und das prägende Intervall (die ersten zwei Töne jedes Strahls)
            if (e.cluster || e.ray != groupRay || e.pole != groupPole) { groupPos = 0; groupRay = e.ray; groupPole = e.pole; }
            const bool protectedStep = ! e.cluster && groupPos++ < 2;
            const bool strong = std::abs (t - std::round (t)) < 1e-6;
            for (int n : e.notes)
            {
                int m = n;
                const bool keep = s.scaleMode == (int) ScaleMode::Strict || key.isInScale (n)
                                  || protectedStep || posMod (n - rootNote, 12) == 0;
                if (! keep)
                {
                    if (s.scaleMode == (int) ScaleMode::Constrain) continue;           // fällt weg, wird nie verschoben
                    if (e.cluster || strong) m = snapToKey (n, key, true);              // Hybrid: schwere Zeit = Skalenton
                    else ev.velocity = -1.0f;                                           // Hybrid: Akzent (unten markiert)
                }
                m += octave;
                if (m >= 0 && m <= 127 && std::find (ev.notes.begin(), ev.notes.end(), m) == ev.notes.end()) ev.notes.push_back (m);
            }
            const double slotLen = ev.length;
            const bool accent = ev.velocity < 0.0f;
            ev.velocity = std::clamp ((accent ? e.vel * 0.8f : e.vel) * arcVel, 0.05f, 1.0f);
            if (accent) ev.length *= 0.6;
            ev.chapter = c;
            ev.ray = e.ray;
            ev.pole = e.pole;
            ev.index = idx++;
            ev.count = (int) raw.size();
            ev.cluster = e.cluster;
            t += slotLen;
            if (thin && ! e.cluster && ev.notes.size() == 1 && (singles++ % 2) == 1) ev.notes.clear();   // Breakdown: jeder zweite Ton Pause
            out.push_back (ev);
        }
        // Rhythmus-Variante für Einzeltöne: 1 punktiert, 2 Swing, 3 kurz & spitz
        if (rhythm > 0)
            for (size_t k = chapterStart; k + 1 < out.size(); k += 2)
            {
                auto& a = out[k]; auto& b = out[k + 1];
                if (a.cluster || b.cluster || a.notes.size() != 1 || b.notes.size() != 1) continue;
                const double u = b.start - a.start;
                if (std::abs (a.length - u) > 1e-6 || u <= 0.0) continue;
                if (rhythm == 1) { a.length = u * 1.5; b.start += u * 0.5; b.length = std::max (u * 0.5, b.length - u * 0.5); }
                else if (rhythm == 2) { b.start += u / 3.0; b.length = std::max (u / 3.0, b.length - u / 3.0); }
                else { a.length = u * 0.45; b.length = std::min (b.length, u * 0.45); }
            }
        // Leitmotiv: die ersten Töne des ersten Kapitels merken, in späteren Kapiteln verwandelt wiederholen
        if (s.motif > 0.001f)
        {
            std::vector<size_t> singleIdx;
            for (size_t k = chapterStart; k < out.size() && singleIdx.size() < 4; ++k)
                if (! out[k].cluster && out[k].notes.size() == 1) singleIdx.push_back (k);
            if (motifIv.empty() && singleIdx.size() >= 3)
                for (size_t q = 1; q < singleIdx.size(); ++q) motifIv.push_back (out[singleIdx[q]].notes[0] - out[singleIdx[0]].notes[0]);
            else if (! motifIv.empty() && slot % 2 == 1 && singleIdx.size() >= 2 && uni() < s.motif)
            {
                const int form = (int) (uni() * 3.0f);   // 0 gleich, 1 gespiegelt, 2 eine Oktave höher
                const int base = out[singleIdx[0]].notes[0];
                for (size_t q = 1; q < singleIdx.size() && q - 1 < motifIv.size(); ++q)
                {
                    int iv = motifIv[q - 1];
                    if (form == 1) iv = -iv;
                    int n = base + iv + (form == 2 ? 12 : 0);
                    if (s.scaleMode != (int) ScaleMode::Strict) n = snapToKey (n, key, true);
                    out[singleIdx[q]].notes[0] = std::clamp (n, 0, 127);
                }
            }
        }
        ++slot;
    }
    detail::reimagine (out, rootNote, s, key);
    return out;
}

inline double totalLength (const std::vector<Event>& ev)
{
    return ev.empty() ? 0.0 : ev.back().start + ev.back().length;
}
} // namespace psy::journey
