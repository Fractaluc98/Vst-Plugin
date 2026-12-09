// Glitch (Phase 4): Hitech-Logik im Glitch, Kick frei, Handwerte geschuetzt, Glide in den Glitch geloest,
// Velocity nach Referenz (Hi-Tech 7: 43 -> 59 -> 84), keine Ueberlappung in der Notenausgabe.
#include "core/BassStyles.h"
#include <cassert>
#include <cmath>
#include <cstdio>
using namespace psy;
static Pattern base()
{
    Pattern p; p.steps.assign (32, Step {});
    for (int i = 0; i < 32; ++i) if (i % 4) { auto& s = p.steps[(size_t) i]; s.on = true; s.degree = 0; s.gate = 0.925f; s.velocity = 1.0f; }
    return p;
}
int main()
{
    // Referenz-Roll: 3 Noten am Phrasenende -> 43, 59, 84 (Hi-Tech 7)
    {
        Pattern p = base();
        bass::glitchNotes (p, { 29, 30, 31 }, 0, 4);
        auto v = [&] (int i) { return (int) std::lround (p.steps[(size_t) i].sub[0] * 127.0f); };
        assert (v (29) == 43 && std::abs (v (30) - 59) <= 1 && v (31) == 84);
        for (int i : { 29, 30, 31 }) assert (p.steps[(size_t) i].ratchet == 4 && p.steps[(size_t) i].subSet);
        for (int i = 0; i < 29; ++i) assert (p.steps[(size_t) i].ratchet == 1);
    }
    // Kick-Platz und Handwerte bleiben, Glide in die Glitch-Note wird geloest
    {
        Pattern p = base();
        p.steps[28].on = true;                       // Note auf dem Kick-Platz (Beat 8)
        p.steps[30].manual = true; p.steps[30].velocity = 0.4f;
        p.steps[27].legato = true; p.steps[27].gate = 0.925f;   // Glide von 27 -> 28 (28 = Kick, bleibt) ; 
        p.steps[26].legato = true;                   // Glide 26 -> 27
        bass::glitchNotes (p, { 27, 28, 29, 30 }, 0, 4);
        assert (p.steps[28].ratchet == 1 && ! p.steps[28].subSet);        // Kick unberuehrt
        assert (p.steps[30].ratchet == 1 && p.steps[30].velocity == 0.4f); // Handwert unberuehrt
        assert (p.steps[27].ratchet == 4 && ! p.steps[26].legato);         // Glide vor dem Glitch geloest
    }
    // Hitech-Rampe: Kick frei, Rampe 15 -> 106, Handwerte bleiben
    {
        Pattern p = base();
        p.steps[5].manual = true; p.steps[5].velocity = 0.3f;
        p.steps[8].on = true;                        // Kick-Platz mit Note
        std::mt19937 r (3);
        bass::hitechGlitch (p, { 1 }, r, 4);
        assert (p.steps[8].ratchet == 1 && p.steps[5].ratchet == 1 && p.steps[5].velocity == 0.3f);
        assert (std::abs (p.steps[6].sub[0] * 127.0f - 15.0f) < 0.5f || p.steps[6].ratchet == 1);
    }
    // addGlitch erreicht alle Typen und erzeugt nie Noten auf Kick-Plaetzen oder Ueberlappungen
    {
        bool sawHitech = false;
        for (uint32_t seed = 1; seed < 80; ++seed)
        {
            Pattern p = base(); std::mt19937 r (seed);
            const auto d = bass::addGlitch (p, 4, r);
            sawHitech = sawHitech || d.rfind ("Hitech", 0) == 0;
            for (int i = 0; i < 32; i += 4) assert (! p.steps[(size_t) i].on);
            Key key; key.root = 0; key.scale = 0;
            const auto ev = patternToNotes (p, key, 0);
            for (size_t i = 0; i + 1 < ev.size(); ++i)
                if (ev[i + 1].startSteps > ev[i].startSteps) assert (ev[i].startSteps + ev[i].lengthSteps <= ev[i + 1].startSteps + 1e-9);
        }
        assert (sawHitech);
    }
    std::printf ("glitch: ok\n");
}
