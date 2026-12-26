// TON-WÜRFEL (26.12.2026): nur Tonhöhen würfeln – Skala, nur Oktaven, nur Halbtöne
#include "../src/core/ToneDice.h"
#include <cstdio>
using namespace psy;

static int fails = 0;
static void check (bool ok, const char* what) { std::printf ("%s  %s\n", ok ? "OK  " : "FAIL", what); if (! ok) ++fails; }

static Pattern flat16()
{
    Pattern p; p.steps.assign (16, {});
    for (int i : { 0, 2, 3, 5, 6, 8, 10, 11, 13, 14 }) { p.steps[(size_t) i].on = true; p.steps[(size_t) i].degree = 0; p.steps[(size_t) i].gate = 0.5f; }
    return p;
}
static bool sameRhythm (const Pattern& a, const Pattern& b)
{
    if (a.length() != b.length()) return false;
    for (int i = 0; i < a.length(); ++i)
        if (a.steps[(size_t) i].on != b.steps[(size_t) i].on || a.steps[(size_t) i].gate != b.steps[(size_t) i].gate || a.steps[(size_t) i].velocity != b.steps[(size_t) i].velocity) return false;
    return true;
}

int main()
{
    const auto base = flat16();   // alles auf dem Grundton – genau der Fall, in dem „Nur Töne“ früher nichts änderte
    for (int mode = 0; mode < tonedice::numModes; ++mode)
    {
        bool always = true, rhythm = true, rule = true; int minChanged = 99, maxChanged = 0;
        for (uint32_t seed = 1; seed <= 200; ++seed)
        {
            int changed = 0;
            const auto q = tonedice::roll (base, mode, 0.3f, 0, 7, 7, seed, &changed);
            int diff = 0;
            for (int i = 0; i < 16; ++i)
            {
                const auto& a = base.steps[(size_t) i]; const auto& b = q.steps[(size_t) i];
                if (! a.on) continue;
                if (a.degree != b.degree || a.chroma != b.chroma) ++diff;
                if (mode == tonedice::Octaves && (b.degree - a.degree) % 7 != 0) rule = false;
                if (mode == tonedice::Octaves && b.chroma != 0) rule = false;
                if (mode == tonedice::Semitones && (b.degree != a.degree || std::abs (b.chroma) > 1)) rule = false;
                if (mode == tonedice::Scale && (b.degree < 0 || b.degree > 7 || b.chroma != 0)) rule = false;
            }
            if (diff < 1) always = false;
            if (diff != changed) rule = false;
            if (! sameRhythm (base, q)) rhythm = false;
            minChanged = std::min (minChanged, diff); maxChanged = std::max (maxChanged, diff);
        }
        char t[200];
        std::snprintf (t, sizeof t, "%s: aendert bei jedem Wurf mindestens eine Note, auch wenn alles auf dem Grundton liegt (%d..%d von 10)", tonedice::modeName (mode), minChanged, maxChanged);
        check (always && minChanged == 3 && maxChanged == 3, t);
        std::snprintf (t, sizeof t, "%s: Rhythmus bleibt exakt, die Regel der Art wird eingehalten", tonedice::modeName (mode));
        check (rhythm && rule, t);
    }
    // Stärke: wenig = eine Note, viel = alle
    {
        int c0 = 0, c1 = 0;
        tonedice::roll (base, tonedice::Scale, 0.0f, 0, 7, 7, 5u, &c0);
        tonedice::roll (base, tonedice::Scale, 1.0f, 0, 7, 7, 5u, &c1);
        check (c0 == 1 && c1 == 10, "Staerke 0 = genau eine Note, Staerke 100 % = alle Noten");
    }
    // gesperrte Noten bleiben
    {
        auto p = base; for (int i : { 0, 2, 3, 5 }) p.steps[(size_t) i].locked = true;
        bool kept = true;
        for (uint32_t seed = 1; seed <= 50; ++seed)
            for (int mode = 0; mode < tonedice::numModes; ++mode)
            {
                const auto q = tonedice::roll (p, mode, 1.0f, 0, 7, 7, seed);
                for (int i : { 0, 2, 3, 5 }) if (q.steps[(size_t) i].degree != 0 || q.steps[(size_t) i].chroma != 0) kept = false;
            }
        check (kept, "Gesperrte Noten bleiben bei allen drei Arten unberuehrt");
    }
    // gleicher Seed = gleiches Ergebnis; Halbton zweimal = wieder zurück möglich; leeres Pattern ändert nichts
    {
        const auto a = tonedice::roll (base, tonedice::Scale, 0.5f, 0, 7, 7, 42u), b = tonedice::roll (base, tonedice::Scale, 0.5f, 0, 7, 7, 42u);
        bool same = true; for (int i = 0; i < 16; ++i) if (a.steps[(size_t) i].degree != b.steps[(size_t) i].degree) same = false;
        const auto h1 = tonedice::roll (base, tonedice::Semitones, 1.0f, 0, 7, 7, 9u), h2 = tonedice::roll (h1, tonedice::Semitones, 1.0f, 0, 7, 7, 9u);
        bool back = true; for (auto& s : h2.steps) if (s.chroma != 0) back = false;
        Pattern empty; empty.steps.assign (8, {});
        int ch = -1; tonedice::roll (empty, tonedice::Scale, 1.0f, 0, 7, 7, 1u, &ch);
        check (same && back && ch == 0, "Gleicher Seed = gleiches Ergebnis; Halbton rueckt beim zweiten Wurf zurueck; leeres Pattern bleibt leer");
    }
    // Oktaven bei engem Bereich (Umfang 0): eine Oktave hoch ist erlaubt, nie tiefer als der tiefste Ton
    {
        bool ok = true;
        for (uint32_t seed = 1; seed <= 100; ++seed)
        {
            const auto q = tonedice::roll (base, tonedice::Octaves, 1.0f, 0, 0, 7, seed);
            for (auto& s : q.steps) if (s.on && s.degree != 7) ok = false;
        }
        check (ok, "Nur Oktaven bei Umfang 0: die Noten springen eine Oktave hoch, nie unter den tiefsten Ton");
    }
    std::printf ("%s\n", fails == 0 ? "ALLE TESTS OK" : "FEHLER");
    return fails == 0 ? 0 : 1;
}
