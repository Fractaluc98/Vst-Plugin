#pragma once
// KOSMOS-SPIELER: macht aus einer mathematischen Struktur (Stern, Torus, Helix, Coltrane, Messiaen, Klassisch)
// eine eigenständige, lebendige Melodie – ganz ohne ARP. Eine Taste genügt.
//   Richtung  – hoch, runter, hoch-runter, runter-hoch, Spirale aus der Mitte, Pendel, Zufallsweg
//   Figur     – linear, Terzsprünge, 3er-Gruppen, 4er-Gruppen, Fraktal (Muster im Muster), Spiegel
//   Rhythmus  – gerade, Psy-Rolling (K-B-B-B), Galopp, Offbeat, Euklid 3/8, 5/8, 7/16, Zufall
//   Chaos     – Abweichung von Tönen und Rhythmus (jede Wiederholung etwas anders)
//   Entwicklung – jeder Durchlauf verwandelt das Motiv (transponieren, spiegeln, rotieren) und kehrt zurück
#include <algorithm>
#include <cmath>
#include <random>
#include <vector>

namespace psy::kosmos
{
inline const std::vector<const char*>& directionNames()
{
    static const std::vector<const char*> n = { "Hoch", "Runter (von oben)", "Hoch-Runter", "Runter-Hoch", "Spirale aus der Mitte", "Pendel", "Zufallsweg" };
    return n;
}
inline const std::vector<const char*>& figureNames()
{
    static const std::vector<const char*> n = { "Linear", "Terzsprünge", "3er-Gruppen", "4er-Gruppen", "Fraktal", "Spiegel", "Echo (Ton + Oktave)" };
    return n;
}
inline const std::vector<const char*>& rhythmNames()
{
    static const std::vector<const char*> n = { "Gerade", "Psy-Rolling (K-B-B-B)", "Galopp", "Offbeat", "Euklid 3/8", "Euklid 5/8", "Euklid 7/16", "Zufall" };
    return n;
}
inline const std::vector<const char*>& evolveNames()
{
    static const std::vector<const char*> n = { "Motiv", "transponiert", "gespiegelt", "rotiert" };
    return n;
}

struct Settings
{
    int direction = 0;
    int figure = 0;
    int rhythm = 0;
    int length = 16;        // Steps pro Durchlauf
    float chaos = 0.2f;     // 0..1
    float evolution = 0.5f; // 0..1
    float density = 1.0f;   // 0..1 – dünnt den Rhythmus aus
    float gate = 0.7f;
};

struct Step { int note = -1; float vel = 0.8f; };

namespace detail
{
    inline std::vector<bool> euclid (int hits, int steps)
    {
        std::vector<bool> r ((size_t) steps, false);
        for (int i = 0; i < steps; ++i) r[(size_t) i] = ((i * hits) % steps) < hits;
        return r;
    }
    // Reihenfolge der Strukturtöne (Indizes in den sortierten Pool)
    inline std::vector<int> order (int n, int dir, std::mt19937& rng)
    {
        std::vector<int> o;
        switch (dir)
        {
            case 1: for (int i = n - 1; i >= 0; --i) o.push_back (i); break;
            case 2: for (int i = 0; i < n; ++i) o.push_back (i); for (int i = n - 2; i > 0; --i) o.push_back (i); break;
            case 3: for (int i = n - 1; i >= 0; --i) o.push_back (i); for (int i = 1; i < n - 1; ++i) o.push_back (i); break;
            case 4:   // Spirale: aus der Mitte immer weiter nach außen, abwechselnd oben/unten
            {
                const int mid = n / 2;
                o.push_back (mid);
                for (int d = 1; (int) o.size() < n; ++d) { if (mid + d < n) o.push_back (mid + d); if (mid - d >= 0) o.push_back (mid - d); }
                break;
            }
            case 5:   // Pendel: 1-3-2-4-3-5 ...
                for (int i = 0; i + 2 < n; ++i) { o.push_back (i); o.push_back (i + 2); }
                if (o.empty()) for (int i = 0; i < n; ++i) o.push_back (i);
                break;
            case 6:   // Zufallsweg: kleine Schritte, Richtung wechselt zufällig
            {
                int p = 0;
                for (int i = 0; i < std::max (n, 8); ++i)
                {
                    o.push_back (p);
                    const int mv = std::uniform_int_distribution<int> (-2, 2) (rng);
                    p = std::clamp (p + (mv == 0 ? 1 : mv), 0, n - 1);
                }
                break;
            }
            default: for (int i = 0; i < n; ++i) o.push_back (i); break;
        }
        if (o.empty()) o.push_back (0);
        return o;
    }
    // Figur: macht aus der Reihenfolge eine Melodielinie (Indizes)
    inline std::vector<int> figure (const std::vector<int>& o, int fig, int n)
    {
        std::vector<int> f;
        const int m = (int) o.size();
        auto at = [&] (int i) { return o[(size_t) (((i % m) + m) % m)]; };
        switch (fig)
        {
            case 1: for (int i = 0; i < m; ++i) { f.push_back (at (i)); f.push_back (at (i + 2)); } break;          // Terzsprünge
            case 2: for (int i = 0; i < m; ++i) for (int k = 0; k < 3; ++k) f.push_back (at (i + k)); break;      // 1-2-3, 2-3-4
            case 3: for (int i = 0; i < m; ++i) for (int k = 0; k < 4; ++k) f.push_back (at (i + k)); break;
            case 4:   // Fraktal: das Muster wird mit sich selbst transponiert (Motiv x Motiv)
            {
                const int seg = std::min (m, 4);
                for (int a = 0; a < seg; ++a) for (int b = 0; b < seg; ++b) f.push_back (std::clamp (at (b) + at (a) - at (0), 0, n - 1));
                break;
            }
            case 5: for (int i = 0; i < m; ++i) f.push_back (at (i)); for (int i = m - 1; i >= 0; --i) f.push_back (n - 1 - at (i)); break;   // Spiegel
            case 6: for (int i = 0; i < m; ++i) { f.push_back (at (i)); f.push_back (1000 + at (i)); } break;   // Echo: Ton, dann Oktave (Marker 1000+)
            default: f = o; break;
        }
        if (f.empty()) f.push_back (0);
        return f;
    }
    inline std::vector<float> rhythm (int r, int len, std::mt19937& rng)
    {
        std::vector<float> acc ((size_t) len, 0.0f);   // 0 = Pause, sonst Betonung 0.6..1
        for (int i = 0; i < len; ++i)
        {
            bool on = true;
            switch (r)
            {
                case 1: on = (i % 4) != 0; break;                       // Psy-Rolling: Platz für die Kick
                case 2: on = (i % 4) != 2; break;                       // Galopp x x . x
                case 3: on = (i % 2) == 1; break;                       // Offbeat
                case 4: on = euclid (3, 8)[(size_t) (i % 8)]; break;
                case 5: on = euclid (5, 8)[(size_t) (i % 8)]; break;
                case 6: on = euclid (7, 16)[(size_t) (i % 16)]; break;
                case 7: on = i == 0 || std::uniform_real_distribution<float> (0.0f, 1.0f) (rng) < 0.65f; break;
                default: break;
            }
            acc[(size_t) i] = on ? (i % 4 == (r == 1 ? 1 : 0) ? 1.0f : (i % 2 == 0 ? 0.8f : 0.65f)) : 0.0f;
        }
        return acc;
    }
}

// Einen Durchlauf erzeugen. pool = Töne der Struktur (in der Reihenfolge der Struktur), cycle = Durchlauf-Nummer (Entwicklung), seed = Motiv
inline std::vector<Step> build (std::vector<int> pool, const Settings& s, int cycle, uint32_t seed)
{
    std::vector<Step> out;
    const int len = std::clamp (s.length, 2, 64);
    if (pool.empty()) { out.assign ((size_t) len, Step {}); return out; }
    // Reihenfolge der Struktur bleibt (der Weg durch den Stern ist die Melodie) – nur doppelte Töne fallen weg
    {
        std::vector<int> u;
        for (int n : pool) if (std::find (u.begin(), u.end(), n) == u.end()) u.push_back (n);
        pool.swap (u);
    }
    const int n = (int) pool.size();
    std::mt19937 motif (seed);                                   // fest pro Motiv
    std::mt19937 chaosRng (seed * 2654435761u + (uint32_t) cycle * 40503u + 7u);   // jeder Durchlauf anders
    auto uni = [&] (std::mt19937& r) { return std::uniform_real_distribution<float> (0.0f, 1.0f) (r); };

    auto line = detail::figure (detail::order (n, s.direction, motif), s.figure, n);
    auto acc = detail::rhythm (s.rhythm, len, motif);

    // Entwicklung: Durchlauf 0, 4, 8 … = Motiv; dazwischen transponiert / gespiegelt / rotiert (je nach Stärke)
    int evo = 0;
    if (s.evolution > 0.05f && cycle > 0)
    {
        const int stage = cycle % 4;
        evo = (s.evolution < 0.35f) ? (stage == 2 ? 1 : 0) : stage;
    }
    const int shift = evo == 1 ? std::max (1, n / 3) : 0;        // transponieren innerhalb der Struktur
    const int rot = evo == 3 ? 1 + cycle % std::max (1, (int) line.size()) : 0;
    int li = rot;
    for (int i = 0; i < len; ++i)
    {
        Step st;
        float a = acc[(size_t) i];
        // Chaos: Rhythmus kippen
        if (s.chaos > 0.0f && i > 0 && uni (chaosRng) < s.chaos * 0.3f) a = a > 0.0f ? 0.0f : 0.7f;
        // Dichte: schwache Zeiten auslassen
        if (a > 0.0f && a < 0.95f && uni (motif) > s.density) a = 0.0f;
        if (a <= 0.0f) { out.push_back (st); continue; }
        int idx = line[(size_t) (li++ % (int) line.size())];
        int octave = 0;
        if (idx >= 1000) { idx -= 1000; octave = 12; }
        if (evo == 2) idx = n - 1 - idx;                          // gespiegelt
        idx += shift;
        // Chaos: Nachbarton der Struktur statt des geplanten (Größe wächst mit Chaos), bei viel Chaos Oktavsprünge
        if (s.chaos > 0.0f && uni (chaosRng) < s.chaos * 0.55f)
        {
            const int amp = 1 + (int) std::lround (s.chaos * 3.0f);
            idx += std::uniform_int_distribution<int> (-amp, amp) (chaosRng);
            if (s.chaos > 0.6f && uni (chaosRng) < (s.chaos - 0.6f)) octave += uni (chaosRng) < 0.5f ? 12 : -12;
        }
        // über die Struktur hinaus = nächste Oktave (die Struktur wiederholt sich)
        const int wrap = (int) std::floor ((double) idx / n);
        idx = ((idx % n) + n) % n;
        st.note = std::clamp (pool[(size_t) idx] + 12 * wrap + octave, 0, 127);
        st.vel = a;
        out.push_back (st);
    }
    return out;
}
} // namespace psy::kosmos
