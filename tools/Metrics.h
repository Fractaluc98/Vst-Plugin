// Messwerkzeug (Masterplan V1.1, vor Phase 4): objektive Kennzahlen für MIDI-Ergebnisse.
// Absichtlich klein. Die Werte prüfen Grundlagen – ob etwas gut klingt, entscheidet der Hörtest.
#pragma once
#include "../src/core/Theory.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace metrics
{
struct Note { double start = 0, len = 0; int pitch = 0, vel = 0; };   // Zeiten in Vierteln

struct Result
{
    int notes = 0, bars = 0;
    double inScale = 0;          // Anteil Töne in der Skala (0..1)
    double rhythmDistinct = 0;   // verschiedene Anschlag-Muster pro Takt / Takte (0..1)
    double ioiEntropy = 0;       // Vielfalt der Abstände zwischen Anschlägen (Bit)
    double overlapSame = 0;      // Anteil Noten, die eine gleich hohe Note überdecken
    int maxPoly = 0;             // höchste Zahl gleichzeitig klingender Töne
    double barChange = 0;        // mittlere Veränderung von Takt zu Takt (0 = Loop, 1 = alles neu)
    double tension = 0;          // mittlere Spannung (0..1)
    double resolved = 0;         // Anteil 4-Takt-Phrasen, die entspannter enden als sie im Mittel sind
    double editEffort = 0;       // Näherung Nachbearbeitung: Anteil auffälliger Noten
};

inline bool inKey (const psy::Key& k, int pitch)
{
    for (int d = 0; d < k.size(); ++d) if (psy::posMod (k.degreeToNote (d) - pitch, 12) == 0) return true;
    return false;
}

// Anschlag-Muster eines Takts auf dem 1/16-Raster
inline std::vector<std::set<int>> barGrid (const std::vector<Note>& n, int bars, bool withPitch)
{
    std::vector<std::set<int>> g ((size_t) bars);
    for (const auto& x : n)
    {
        const int slot = (int) std::floor (x.start * 4.0 + 1e-6);
        const int b = slot / 16;
        if (b >= 0 && b < bars) g[(size_t) b].insert ((slot % 16) * (withPitch ? 128 : 1) + (withPitch ? x.pitch : 0));
    }
    return g;
}

inline double setDistance (const std::set<int>& a, const std::set<int>& b)
{
    if (a.empty() && b.empty()) return 0.0;
    int common = 0;
    for (int v : a) common += (int) b.count (v);
    return 1.0 - (double) common / (double) (a.size() + b.size() - (size_t) common);
}

// Abstand zweier ganzer Ergebnisse (für die Variationsbreite): 0 = gleich, 1 = nichts gemeinsam
inline double distance (const std::vector<Note>& a, const std::vector<Note>& b, int bars)
{
    const auto ga = barGrid (a, bars, true), gb = barGrid (b, bars, true);
    double s = 0;
    for (int i = 0; i < bars; ++i) s += setDistance (ga[(size_t) i], gb[(size_t) i]);
    return bars > 0 ? s / bars : 0.0;
}

inline Result analyse (std::vector<Note> n, const psy::Key& key, int bars)
{
    Result r;
    r.bars = bars;
    std::sort (n.begin(), n.end(), [] (const Note& a, const Note& b) { return a.start < b.start || (a.start == b.start && a.pitch < b.pitch); });
    r.notes = (int) n.size();
    if (n.empty()) return r;

    int in = 0, overlap = 0, leaps = 0, tiny = 0, outScale = 0;
    for (size_t i = 0; i < n.size(); ++i)
    {
        if (inKey (key, n[i].pitch)) ++in; else ++outScale;
        if (n[i].len < 0.03) ++tiny;   // kürzer als etwa 1/128
        for (size_t j = i + 1; j < n.size() && n[j].start < n[i].start + n[i].len - 1e-6; ++j)
            if (n[j].pitch == n[i].pitch) { ++overlap; break; }
    }
    r.inScale = (double) in / n.size();
    r.overlapSame = (double) overlap / n.size();

    // Anschlag-Gruppen (gleichzeitig beginnende Noten)
    std::vector<std::vector<int>> groups;
    std::vector<double> gStart;
    for (const auto& x : n)
    {
        if (gStart.empty() || x.start > gStart.back() + 1e-3) { groups.push_back ({}); gStart.push_back (x.start); }
        groups.back().push_back (x.pitch);
    }
    // Sprünge über eine Oktave zwischen den obersten Tönen aufeinanderfolgender Gruppen
    for (size_t i = 1; i < groups.size(); ++i)
        if (std::abs (*std::max_element (groups[i].begin(), groups[i].end()) - *std::max_element (groups[i - 1].begin(), groups[i - 1].end())) > 12) ++leaps;
    r.editEffort = std::min (1.0, (double) (outScale + overlap + leaps + tiny) / n.size());

    // gleichzeitig klingende Töne
    for (const auto& x : n)
    {
        int poly = 0;
        for (const auto& y : n) if (y.start <= x.start + 1e-6 && y.start + y.len > x.start + 1e-6) ++poly;
        r.maxPoly = std::max (r.maxPoly, poly);
    }

    // Rhythmus: verschiedene Takt-Muster, Vielfalt der Abstände
    {
        const auto g = barGrid (n, bars, false);
        std::set<std::set<int>> distinct (g.begin(), g.end());
        r.rhythmDistinct = bars > 0 ? (double) distinct.size() / bars : 0.0;
        std::map<int, int> hist;
        for (size_t i = 1; i < gStart.size(); ++i) ++hist[(int) std::lround ((gStart[i] - gStart[i - 1]) * 4.0)];
        const double total = (double) std::max<size_t> (1, gStart.size() - 1);
        for (auto& kv : hist) { const double p = kv.second / total; r.ioiEntropy -= p * std::log2 (p); }
        const auto gp = barGrid (n, bars, true);
        double ch = 0;
        for (int b = 1; b < bars; ++b) ch += setDistance (gp[(size_t) b - 1], gp[(size_t) b]);
        r.barChange = bars > 1 ? ch / (bars - 1) : 0.0;
    }

    // Spannung je Anschlag-Gruppe: Reibungen (kleine Sekunde, Tritonus, große Septime) und Töne außerhalb des Tonika-Dreiklangs
    {
        std::set<int> tonic;
        for (int d : { 0, 2, 4 }) tonic.insert (psy::posMod (key.degreeToNote (d), 12));
        std::vector<double> t (groups.size());
        for (size_t i = 0; i < groups.size(); ++i)
        {
            const auto& g = groups[i];
            int pairs = 0, harsh = 0, outside = 0;
            for (size_t a = 0; a < g.size(); ++a)
            {
                if (! tonic.count (psy::posMod (g[a], 12))) ++outside;
                for (size_t b = a + 1; b < g.size(); ++b)
                {
                    const int iv = psy::posMod (g[b] - g[a], 12);
                    ++pairs;
                    if (iv == 1 || iv == 6 || iv == 11) ++harsh;
                }
            }
            const double outsideShare = (double) outside / g.size();
            t[i] = pairs > 0 ? 0.5 * outsideShare + 0.5 * (double) harsh / pairs : outsideShare;
            r.tension += t[i];
        }
        r.tension /= (double) groups.size();
        int phrases = 0, res = 0;
        for (int p = 0; p * 16 < bars * 4; ++p)
        {
            double sum = 0; int cnt = 0; double last = -1;
            for (size_t i = 0; i < groups.size(); ++i)
                if (gStart[i] >= p * 16.0 && gStart[i] < (p + 1) * 16.0) { sum += t[i]; ++cnt; last = t[i]; }
            if (cnt < 2) continue;
            ++phrases;
            if (last < sum / cnt - 1e-9) ++res;
        }
        r.resolved = phrases > 0 ? (double) res / phrases : 0.0;
    }
    return r;
}
} // namespace metrics
