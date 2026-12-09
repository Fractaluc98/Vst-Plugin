// Glide / Velocity (Phase 1+3, 9.12.2026): Glide-Regler und Glide-Anteil dürfen Velocity, Gate, Position,
// Tonhöhe und Notenanzahl nicht verändern. Der Velocity-Fit läuft genau einmal pro erzeugtem Pattern.
#include "core/Pattern.h"
#include <cassert>
#include <cmath>
#include <cstdio>
using namespace psy;

static Pattern makePattern()
{
    Pattern p; p.steps.assign (32, Step {});
    for (int i = 0; i < 32; ++i)
        if (i % 4)
        {
            auto& s = p.steps[(size_t) i];
            s.on = true; s.degree = (i * 3) % 5; s.gate = 0.925f;
            s.velocity = 0.2f + 0.8f * (float) ((i * 7) % 11) / 10.0f;   // 0,2 … 1,0 wie der Generator
        }
    return p;
}
static bool sameNotes (const Pattern& a, const Pattern& b, bool withLen)
{
    Key key; key.root = 0; key.scale = 0;
    const auto x = patternToNotes (a, key, 0), y = patternToNotes (b, key, 0);
    if (x.size() != y.size()) return false;
    for (size_t i = 0; i < x.size(); ++i)
        if (x[i].startSteps != y[i].startSteps || x[i].note != y[i].note || x[i].velocity != y[i].velocity
            || (withLen && x[i].lengthSteps != y[i].lengthSteps)) return false;
    return true;
}

int main()
{
    // 1) Fehler reproduziert: ALTES Verhalten = nach jeder Glide-Änderung erneut fitVelocities -> Velocity wandert
    {
        Pattern base = makePattern();
        fitVelocities (base, 20, 125);            // Würfeln: genau einmal
        Pattern old = base;
        const float shares[] = { 0.3f, 0.8f, 0.5f, 1.0f };
        for (float sh : shares) { applyGlideShare (old, sh, 1234u); fitVelocities (old, 20, 125); }
        bool drift = false;
        for (size_t i = 0; i < old.steps.size(); ++i) if (old.steps[i].on && std::abs (old.steps[i].velocity - base.steps[i].velocity) > 1e-4f) drift = true;
        assert (drift && "alter Ablauf muss die Velocity verändern (Fehler reproduziert)");
    }
    // 2) NEU: nur Glide -> Velocity, Gate, Position, Tonhöhe, Anzahl bleiben bitgleich (Live = patternToNotes = Export)
    {
        Pattern base = makePattern();
        fitVelocities (base, 20, 125);
        Pattern cur = base;
        const float shares[] = { 0.3f, 0.8f, 0.0f, 0.5f, 1.0f, 0.2f };
        for (float sh : shares)
        {
            applyGlideShare (cur, sh, 1234u, 4);
            for (size_t i = 0; i < cur.steps.size(); ++i)
            {
                assert (cur.steps[i].on == base.steps[i].on);
                assert (cur.steps[i].velocity == base.steps[i].velocity);
                assert (cur.steps[i].gate == base.steps[i].gate);
                assert (cur.steps[i].degree == base.steps[i].degree);
                assert (cur.steps[i].ratchet == base.steps[i].ratchet);
            }
            assert (sameNotes (cur, base, false));
        }
        applyGlideShare (cur, 0.0f, 1234u, 4);
        assert (sameNotes (cur, base, true));      // Glide aus = auch die Längen wie vorher
    }
    // 3) Handwerte bleiben beim Velocity-Fit unberührt
    {
        Pattern p = makePattern();
        p.steps[5].manual = true; p.steps[5].velocity = 0.33f;
        p.steps[6].manual = true; p.steps[6].velocity = 0.91f;
        fitVelocities (p, 40, 100);
        assert (p.steps[5].velocity == 0.33f && p.steps[6].velocity == 0.91f);
        float mx = 0; for (auto& s : p.steps) if (s.on && ! s.manual) mx = std::max (mx, s.velocity);
        assert (std::abs (mx * 127.0f - 100.0f) < 0.6f);   // lauteste freie Note = Max
    }
    // 4) Glide-Überlappung: aus/0,25 = bisheriger Wert, sonst feiner und monoton; Glide-Note endet nie nach der nächsten Note
    {
        assert (glideOverlapFor (0.0f) == 0.3 && std::abs (glideOverlapFor (0.25f) - 0.3) < 1e-9);
        assert (glideOverlapFor (0.1f) < glideOverlapFor (0.5f) && glideOverlapFor (0.5f) < glideOverlapFor (1.0f));
        Pattern p; p.steps.assign (8, Step {});
        for (int i : { 0, 2 }) { auto& s = p.steps[(size_t) i]; s.on = true; s.gate = 0.5f; s.degree = i; }
        p.steps[0].legato = true;
        p.glideOverlap = 0.3;  const double base = p.playedLength (0);
        assert (std::abs (base - 2.3) < 1e-9);
        p.glideOverlap = glideOverlapFor (1.0f);
        const double len = p.playedLength (0);
        assert (len > base && len <= 2.0 + 0.9 * 0.5 + 1e-9);   // begrenzt durch die Länge der nächsten Note
        p.glideOverlap = glideOverlapFor (0.1f);
        assert (p.playedLength (0) < base && p.playedLength (0) > 2.0);   // bleibt eine echte Überlappung
    }
    std::printf ("glide_velocity: ok\n");
}
