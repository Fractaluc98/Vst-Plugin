// Stimmführung für Ein-Finger-Akkorde: kleine Bewegung, kein Abwandern, deterministisch, ohne Speicheranforderung
#include "core/VoiceLead.h"
#include "core/Theory.h"
#include <cstdio>
#include <vector>
using namespace psy;

int main()
{
    int fails = 0;
    auto check = [&] (bool ok, const char* what) { std::printf ("%s %s\n", ok ? "OK  " : "FEHL", what); if (! ok) ++fails; };
    Key k; k.root = 11; k.scale = 1;   // h-Moll
    ChordSettings cs;
    // Folge i - VII - III - VI (Bm A D G) als Stufen 0, 6, 2, 5 – ohne Stimmführung springt jeder Akkord in Grundstellung
    const int degs[] = { 0, 6, 2, 5, 0, 3, 4, 0 };
    int prev[voicelead::kMax], np = 0;
    int moveLead = 0, moveRaw = 0, maxDrift = 0;
    std::vector<int> rawPrev;
    const auto first = buildChord (k, degs[0], cs);
    int c0 = 0; for (int x : first) c0 += x; c0 /= (int) first.size();
    for (int rep = 0; rep < 4; ++rep)
        for (int d : degs)
        {
            auto raw = buildChord (k, d, cs);
            int c[voicelead::kMax]; const int n = (int) raw.size();
            for (int i = 0; i < n; ++i) c[i] = raw[(size_t) i];
            moveLead += voicelead::lead (c, n, prev, np);
            if (! rawPrev.empty()) moveRaw += voicelead::movement (raw.data(), n, rawPrev.data(), (int) rawPrev.size());
            rawPrev = raw;
            int mean = 0, rmean = 0; for (int i = 0; i < n; ++i) { mean += c[i]; rmean += raw[(size_t) i]; } mean /= n; rmean /= n;
            maxDrift = std::max (maxDrift, std::abs (mean - rmean));   // Bezug: Mitte der Grundstellung desselben Akkords
            (void) c0;
            for (int i = 0; i < n; ++i) prev[i] = c[i];
            np = n;
            // Tonklassen bleiben dieselben
            bool same = true;
            for (int i = 0; i < n; ++i) { bool f = false; for (int x : raw) f |= posMod (x - c[i], 12) == 0; same &= f; }
            if (! same) { check (false, "Tonklassen unveraendert"); return 1; }
        }
    std::printf ("      32 Akkorde: Bewegung mit Stimmfuehrung %d HT, ohne %d HT, groesste Abweichung der Mitte %d HT\n", moveLead, moveRaw, maxDrift);
    check (moveLead * 2 < moveRaw, "Stimmfuehrung halbiert die Bewegung mindestens");
    check (maxDrift <= 7, "kein Abwandern: Mitte hoechstens 7 HT von der Grundstellung entfernt");

    // erster Akkord bleibt wie er ist (np = 0)
    int a[3] = { 71, 74, 78 }; voicelead::lead (a, 3, prev, 0);
    check (a[0] == 71 && a[1] == 74 && a[2] == 78, "ohne Vorgaenger: Lage unveraendert");
    // C-Dur nach a-Moll (A C E): C E G in Lage mit C und E liegen geblieben
    int am[3] = { 57, 60, 64 }, cd[3] = { 60, 64, 67 };
    const int mv = voicelead::lead (cd, 3, am, 3);
    std::printf ("      Am -> C: %d %d %d (Bewegung %d)\n", cd[0], cd[1], cd[2], mv);
    check (cd[0] == 55 || cd[0] == 60, "Am -> C: Nachbarlage gewaehlt");
    check (mv <= 4, "Am -> C: Bewegung hoechstens 4 HT");
    // Determinismus
    int x1[4] = { 62, 65, 69, 72 }, x2[4] = { 62, 65, 69, 72 }, pv[3] = { 60, 64, 67 };
    voicelead::lead (x1, 4, pv, 3); voicelead::lead (x2, 4, pv, 3);
    check (std::equal (x1, x1 + 4, x2), "deterministisch");
    // Grenzen: sehr hohe Lage bleibt im MIDI-Bereich
    int hi[3] = { 120, 124, 127 }, hp[3] = { 118, 122, 125 };
    voicelead::lead (hi, 3, hp, 3);
    check (hi[0] >= 0 && hi[2] <= 127, "MIDI-Bereich eingehalten");
    std::printf ("voicelead: %s (%d Fehler)\n", fails == 0 ? "alle bestanden" : "FEHLER", fails);
    return fails;
}
