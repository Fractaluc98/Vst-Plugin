// Intelligentes Voicing (Kern): weniger Bewegung als Grundstellung, Farbe/Breite wirken, Tonklassen bleiben, kein Mulm
#include "core/SmartVoicing.h"
#include <cassert>
#include <cstdio>
#include <set>
using namespace psy::smartvoicing;

static std::set<int> pcsOf (const Voicing& v) { std::set<int> s; for (int i = 0; i < v.count; ++i) s.insert (v.n[(size_t) i] % 12); return s; }

int main()
{
    int fails = 0;
    auto check = [&] (bool ok, const char* what) { std::printf ("%s %s\n", ok ? "OK  " : "FEHL", what); if (! ok) ++fails; };
    // h-Moll: Bm7 – Amaj7 – Dmaj7 – Gmaj7 (Tonklassen, erste = Grundton)
    const std::vector<std::vector<int>> prog { { 11, 2, 6, 9 }, { 9, 1, 4, 8 }, { 2, 6, 9, 1 }, { 7, 11, 2, 6 } };
    // Vergleich: Grundstellung eng ab dem Grundton in Oktave 3
    std::vector<Voicing> rootPos;
    for (auto& c : prog) { Voicing v; v.count = (int) c.size(); int prev = -1; for (int k = 0; k < v.count; ++k) { int x = 48 + ((c[(size_t) k] - 48 % 12) % 12 + 12) % 12; while (x <= prev) x += 12; v.n[(size_t) k] = x; prev = x; } rootPos.push_back (v); }
    Settings s;
    const auto pl = plan (prog, s);
    const int mRoot = totalMovement (rootPos), mPlan = totalMovement (pl);
    std::printf ("      Bewegung (Schleife): Grundstellung %d HT, geplant %d HT\n", mRoot, mPlan);
    for (auto& v : pl) { std::printf ("      "); for (int i = 0; i < v.count; ++i) std::printf ("%d ", v.n[(size_t) i]); std::printf ("\n"); }
    check (mPlan * 2 <= mRoot, "geplante Lagen: Bewegung hoechstens halb so gross wie Grundstellung");
    bool same = true; for (size_t i = 0; i < prog.size(); ++i) same &= pcsOf (pl[i]) == std::set<int> (prog[i].begin(), prog[i].end());
    check (same, "Tonklassen bleiben erhalten");
    bool noMud = true;
    for (size_t i = 0; i < pl.size(); ++i) for (int k = 0; k < pl[i].count; ++k) { const int rel = ((pl[i].n[(size_t) k] - prog[i][0]) % 12 + 12) % 12; if (pl[i].n[(size_t) k] < s.lowLimit && rel != 0 && rel != 7) noMud = false; }
    check (noMud, "keine Terz/Septime unter E3 (kein Mulm)");
    // Farbe: dunkel tiefer als hell
    Settings dark = s, bright = s; dark.colour = 0; bright.colour = 1000;
    auto avgCentre = [] (const std::vector<Voicing>& v) { int t = 0; for (auto& x : v) t += detail::centre (x); return t / (int) v.size(); };
    const int cd = avgCentre (plan (prog, dark)), cb = avgCentre (plan (prog, bright));
    std::printf ("      Mitte dunkel %d, hell %d\n", cd, cb);
    check (cb - cd >= 9, "Farbe: hell liegt deutlich hoeher als dunkel (>= 9 HT)");
    // Breite: weit breiter als eng
    Settings narrow = s, wide = s; narrow.width = 0; wide.width = 1000;
    auto avgSpan = [] (const std::vector<Voicing>& v) { int t = 0; for (auto& x : v) t += detail::span (x); return t / (int) v.size(); };
    const int sn = avgSpan (plan (prog, narrow)), sw = avgSpan (plan (prog, wide));
    std::printf ("      Breite eng %d, weit %d\n", sn, sw);
    check (sw - sn >= 5, "Breite: weit deutlich breiter als eng (>= 5 HT)");
    // Determinismus und Randfaelle
    const auto pl2 = plan (prog, s);
    bool det = true; for (size_t i = 0; i < pl.size(); ++i) det &= pl[i].n == pl2[i].n;
    check (det, "deterministisch");
    check (plan ({}, s).empty() && plan ({ { 0, 4, 7 } }, s).size() == 1, "Randfaelle: leer, ein Akkord");
    // Echtzeit-Variante: Kette ueber die Folge, weniger Bewegung als Grundstellung, Tonklassen erhalten, keine Speicheranforderung noetig
    {
        std::vector<Voicing> chain; Voicing prev; prev.count = 0;
        for (int rep = 0; rep < 2; ++rep)
            for (auto& c : prog)
            {
                const auto v = chooseNext (c.data(), (int) c.size(), prev.n.data(), prev.count, s);
                if (rep == 1) chain.push_back (v);
                prev = v;
            }
        bool pcsOk = true; for (size_t i = 0; i < prog.size(); ++i) pcsOk &= pcsOf (chain[i]) == std::set<int> (prog[i].begin(), prog[i].end());
        std::printf ("      Echtzeit-Kette: Bewegung %d HT (geplant %d, Grundstellung %d)\n", totalMovement (chain), mPlan, mRoot);
        check (pcsOk && totalMovement (chain) * 2 <= mRoot, "chooseNext: Tonklassen erhalten, Bewegung hoechstens halb so gross wie Grundstellung");
        const auto first = chooseNext (prog[0].data(), 4, nullptr, 0, s);
        check (first.count == 4, "chooseNext ohne Vorgaenger: Lage nach Farbe/Breite");
    }
    std::printf ("smartvoicing: %s (%d Fehler)\n", fails == 0 ? "alle bestanden" : "FEHLER", fails);
    return fails;
}
