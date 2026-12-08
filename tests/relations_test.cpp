// Beziehungs-Engine Stufe 1: Kick-Raster, Energie, Lead-Partner, Bass folgt Akkorden
#include "core/Relations.h"
#include "core/Theory.h"
#include <cassert>
#include <cstdio>
using namespace psy;
using namespace psy::relations;
int main()
{
    // Kick 4/4: jeder Schlag; Halftime: 1 und 3; Breakbeat
    assert (isKick (0.0, KickFour) && isKick (3.0, KickFour) && ! isKick (0.5, KickFour) && ! isKick (2.25, KickFour));
    assert (isKick (4.0, KickHalf) && isKick (6.0, KickHalf) && ! isKick (5.0, KickHalf));
    assert (isKick (1.5, KickBreak) && isKick (6.5, KickBreak) && ! isKick (1.0, KickBreak));
    // Regeln: aus = alles erlaubt
    for (int i = 0; i < 64; ++i) assert (bassAllowed (i * 0.25, KickRuleOff, KickFour));
    assert (! bassAllowed (1.0, KickAvoid, KickFour) && bassAllowed (1.25, KickAvoid, KickFour));
    assert (bassAllowed (1.0, KickOnly, KickFour) && ! bassAllowed (1.25, KickOnly, KickFour));
    // Energie: aus = 1 überall; Faktoren bei Stärke 0 = 1
    for (int i = 0; i < 200; ++i) assert (energyAt (EnergyOff, i * 0.37, 8) == 1.0);
    for (int s = 1; s <= 4; ++s)
        for (int i = 0; i < 300; ++i)
        {
            const double e = energyAt (s, i * 0.5, 8);
            assert (e >= 0.0 && e <= 1.0);
            assert (energyDensity (e, 0.0) == 1.0 && energyVelocity (e, 0.0) == 1.0);
            assert (energyDensity (e, 1.0) <= 1.0 && energyDensity (e, 1.0) >= 0.25 - 1e-9);
        }
    assert (energyAt (EnergyBuild, 0.0, 8) < energyAt (EnergyBuild, 31.0, 8));   // Aufbau steigt
    assert (energyAt (EnergyBreakdown, 16.0, 8) < 0.2 && energyAt (EnergyBreakdown, 2.0, 8) == 1.0);
    // Lead-Partner
    assert (duoPlays (DuoGaps, true, false, false) && ! duoPlays (DuoGaps, true, true, false));
    assert (duoPlays (DuoAccents, true, true, true) && ! duoPlays (DuoAccents, true, true, false) && ! duoPlays (DuoAccents, true, false, true));
    assert (duoPlays (DuoFree, true, true, true) && ! duoPlays (DuoFree, false, false, false));
    // Bass folgt Akkorden: Tonika -> 0; in F# Phrygisch: G (♭II) -> +1, E (♭VII) -> -1
    Key k; k.root = 6; k.scale = 8;   // Phrygisch
    assert (degreeForRoot (k, 6) == 0);
    const int dG = degreeForRoot (k, 7);
    assert (((k.degreeToNote (dG) % 12) + 12) % 12 == 7);
    std::printf ("relations: ok\n");
}
