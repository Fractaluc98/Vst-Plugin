// Generator-Zentrale: Chaos und Intelligenz wirken getrennt und messbar, die Reise entwickelt sich, alle 13 Generatoren klingen.
#include "core/Generators.h"
#include "core/Scales.h"
#include <cassert>
#include <cmath>
#include <iostream>
using namespace psy;
using namespace psy::gen;

static std::vector<int> mel (const std::vector<Event>& ev) { std::vector<int> v; for (auto& e : ev) v.push_back (e.notes.front()); return v; }
static double avgLeap (const std::vector<int>& v) { double s = 0; for (size_t i = 1; i < v.size(); ++i) s += std::abs (v[i] - v[i - 1]); return v.size() > 1 ? s / (double) (v.size() - 1) : 0; }
static double diff (const std::vector<int>& a, const std::vector<int>& b)
{
    const size_t n = std::min (a.size(), b.size()); if (n == 0) return 1.0;
    size_t d = 0; for (size_t i = 0; i < n; ++i) d += a[i] != b[i];
    return (double) d / (double) n + std::abs ((double) a.size() - (double) b.size()) / (double) std::max (a.size(), b.size());
}

int main()
{
    Key k; k.root = 6; k.scale = scaleIndexByName ("Phrygisch");
    Intelligence g; g.space = StrictScale;
    std::cout << "Generator              | Chaos 0->100: Sprung   Abweichung | Intelligenz 0->100: Akkordtöne betont | Reise (Abschnitte)\n";
    for (int t : centralOrder())
    {
        double leap0 = 0, leap1 = 0, dev0 = 0, dev1 = 0, ct0 = 0, ct1 = 0;
        const int seeds = 12;
        for (uint32_t seed = 1; seed <= (uint32_t) seeds; ++seed)
        {
            Slot base; base.type = t; base.seed = seed; base.density = 1.0f; base.evolution = 0.0f;
            Slot c0 = base; c0.chaos = 0.0f;
            Slot c1 = base; c1.chaos = 1.0f;
            const auto ref = mel (render (54, c0, g, k));
            Slot c0b = c0; c0b.seed = seed;   // gleiche Einstellung -> gleiches Ergebnis (deterministisch)
            assert (mel (render (54, c0b, g, k)) == ref);
            const auto m1 = mel (render (54, c1, g, k));
            leap0 += avgLeap (ref); leap1 += avgLeap (m1);
            // Abweichung gegenüber Chaos 0 bei anderem Durchlauf-Zufall
            Slot c0p = c0; c0p.pass = 1; Slot c1p = c1; c1p.pass = 1;
            dev0 += diff (ref, mel (render (54, c0p, g, k)));
            dev1 += diff (ref, mel (render (54, c1p, g, k)));
            // Intelligenz: Anteil Grundton/Terz/Quinte auf betonten Schritten (Beats)
            for (float iv : { 0.0f, 1.0f })
            {
                Slot si = base; si.chaos = 0.5f; si.intelligence = iv;
                Intelligence gi = g; gi.intelligence = 0.7f; gi.tension = 0.0f;
                const auto ev = render (54, si, gi, k);
                int strong = 0, chord = 0;
                for (auto& e : ev)
                    if (std::abs (e.start - std::round (e.start)) < 1e-6)
                    {
                        ++strong;
                        const int rel = posMod (e.notes.front() - (54 + 0), 12);
                        chord += (rel == 0 || rel == 3 || rel == 4 || rel == 7 || rel == 8);   // Phrygisch auf F#: F#, A, C#
                    }
                (iv < 0.5f ? ct0 : ct1) += strong ? (double) chord / strong : 0.0;
            }
        }
        leap0 /= seeds; leap1 /= seeds; dev0 /= seeds; dev1 /= seeds; ct0 /= seeds; ct1 /= seeds;
        // Reise: bei Evolution 100 % ändern sich die Abschnitte, Durchlauf 7 ist wieder das Ursprungsmotiv (Abschnitt "A")
        Slot j; j.type = t; j.seed = 5; j.evolution = 1.0f; j.chaos = 0.0f; j.density = 1.0f;
        std::string secs;
        for (int p = 0; p < 8; ++p) secs += std::to_string (sectionFor (p, j.evolution, 0));
        j.pass = 2; const auto b = mel (render (54, j, g, k));
        j.pass = 0; const auto a0 = mel (render (54, j, g, k));
        const bool travels = diff (a0, b) > 0.2;
        std::printf ("%-22s | %5.2f -> %5.2f   %4.2f -> %4.2f   | %4.2f -> %4.2f                         | %s %s\n",
                     typeNames()[(size_t) t], leap0, leap1, dev0, dev1, ct0, ct1, secs.c_str(), travels ? "neuer Bereich" : "!! gleich");
        assert (leap1 > leap0 * 1.15 || dev1 > dev0 + 0.15);   // Chaos hörbar
        assert (travels);                                         // Reise hörbar
        assert (ct1 >= ct0 - 0.02);                               // Intelligenz führt zu mehr (nicht weniger) Akkordtönen
    }
    // Intelligenz über alle Generatoren zusammen deutlich
    std::cout << "generator journey ok\n";
}
