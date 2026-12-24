// XYZ-PAD (24.12.2026): Bewegungen als reine Funktion der Song-Position, Bahn durch Sterne, Sternenspiel
#include "../src/core/XyzPad.h"
#include <cstdio>
using namespace psy;

static int fails = 0;
static void check (bool ok, const char* what) { std::printf ("%s  %s\n", ok ? "OK  " : "FAIL", what); if (! ok) ++fails; }
static bool near (float a, float b, float eps = 1.0e-4f) { return std::abs (a - b) < eps; }

int main()
{
    xyz::RouteCurve none; none.build ({});

    // 1. HAND: Position = Regler, zu jeder Zeit
    {
        xyz::Settings s; s.mode = xyz::Hand; s.x = 0.2f; s.y = 0.9f; s.z = 0.4f;
        const auto a = xyz::position (s, none, 0.0), b = xyz::position (s, none, 13.37);
        check (near (a.x, 0.2f) && near (a.y, 0.9f) && near (a.z, 0.4f) && near (b.x, 0.2f) && near (b.y, 0.9f), "HAND: bleibt, wo es liegt");
    }
    // 2. Jede Bewegung: nach einer Runde wieder am Anfang, immer im Bereich 0..1, und sie bewegt sich wirklich
    for (int m = xyz::Kreis; m <= xyz::Planet; ++m)
        for (int sh = 0; sh <= 7; ++sh)
        {
            xyz::Settings s; s.mode = m; s.shape = (float) sh / 7.0f; s.size = 1.0f; s.zMove = 1.0f; s.beats = 8.0;
            bool inRange = true, loops = true;
            float minX = 1, maxX = 0, minY = 1, maxY = 0, minZ = 1, maxZ = 0, maxJump = 0;
            xyz::P3 prev = xyz::position (s, none, 0.0);
            for (int i = 0; i <= 3200; ++i)
            {
                const double beat = (double) i / 200.0;
                const auto p = xyz::position (s, none, beat);
                const auto q = xyz::position (s, none, beat + 8.0);
                if (p.x < 0 || p.x > 1 || p.y < 0 || p.y > 1 || p.z < 0 || p.z > 1) inRange = false;
                if (! near (p.x, q.x, 1.0e-3f) || ! near (p.y, q.y, 1.0e-3f) || ! near (p.z, q.z, 1.0e-3f)) loops = false;
                minX = std::min (minX, p.x); maxX = std::max (maxX, p.x); minY = std::min (minY, p.y); maxY = std::max (maxY, p.y);
                minZ = std::min (minZ, p.z); maxZ = std::max (maxZ, p.z);
                maxJump = std::max (maxJump, std::max (std::abs (p.x - prev.x), std::abs (p.y - prev.y)));
                prev = p;
            }
            char t[160];
            std::snprintf (t, sizeof t, "%s Form %d: im Bereich, Runde schließt sich", xyz::modeName (m), sh);
            check (inRange && loops, t);
            std::snprintf (t, sizeof t, "%s Form %d: nutzt das Pad (X %.2f, Y %.2f, Z %.2f), keine Sprünge (%.3f)", xyz::modeName (m), sh, maxX - minX, maxY - minY, maxZ - minZ, maxJump);
            // schmale Ellipsen/Rosetten nutzen in einer Richtung weniger – verlangt wird: mindestens eine Achse weit, Z läuft mit
            check (std::max (maxX - minX, maxY - minY) > 0.7f && maxZ - minZ > 0.7f && maxJump < 0.05f, t);
        }
    // 3. Größe 0 = keine Bewegung, Mittelpunkt verschiebt die Bahn
    {
        xyz::Settings s; s.mode = xyz::Kreis; s.size = 0.0f; s.x = 0.3f; s.y = 0.6f;
        const auto p = xyz::position (s, none, 3.21);
        check (near (p.x, 0.3f) && near (p.y, 0.6f) && near (p.z, 0.5f), "Größe 0: Punkt steht im Mittelpunkt");
        s.size = 0.4f; s.shape = 0.0f;
        float minX = 1, maxX = 0;
        for (int i = 0; i < 800; ++i) { const auto q = xyz::position (s, none, i * 0.01); minX = std::min (minX, q.x); maxX = std::max (maxX, q.x); }
        check (near (minX, 0.1f, 0.01f) && near (maxX, 0.5f, 0.01f), "Größe + Mittelpunkt = Wertebereich der Achse (0,3 ± 0,2)");
        s.zMove = 0.0f;
        check (near (xyz::position (s, none, 1.7).z, 0.5f), "Z-Tiefe 0: Z bleibt stehen");
    }
    // 4. Tempo: halbe Rundenlänge = doppelt so schnell
    {
        xyz::Settings a; a.mode = xyz::Kreis; a.beats = 8.0; a.shape = 0.0f;
        xyz::Settings b = a; b.beats = 4.0;
        const auto p = xyz::position (a, none, 2.0), q = xyz::position (b, none, 1.0);
        check (near (p.x, q.x) && near (p.y, q.y), "Tempo: 1 Takt läuft doppelt so schnell wie 2 Takte");
        check (xyz::beatsForRate (0) == 1.0 && xyz::beatsForRate (3) == 8.0 && xyz::beatsForRate (6) == 64.0, "Tempo-Tabelle: ¼ Takt … 16 Takte");
    }
    // 5. Bahn durch Sterne
    {
        xyz::Route r; r.n = 4;
        r.p[0] = { 0.2f, 0.2f }; r.p[1] = { 0.8f, 0.25f }; r.p[2] = { 0.75f, 0.8f }; r.p[3] = { 0.2f, 0.7f };
        xyz::RouteCurve rc; rc.build (r);
        xyz::Settings s; s.mode = xyz::Sterne; s.size = 1.0f; s.beats = 8.0;
        // läuft durch jeden Stern
        bool through = true;
        for (int k = 0; k < 4; ++k)
        {
            float best = 9.0f;
            for (int i = 0; i < 4000; ++i)
            {
                const auto p = xyz::position (s, rc, 8.0 * i / 4000.0);
                best = std::min (best, std::hypot (p.x - r.p[(size_t) k].x, p.y - r.p[(size_t) k].y));
            }
            if (best > 0.004f) through = false;
        }
        check (through, "STERNE: die Bahn läuft genau durch jeden eingesammelten Stern");
        // gleichmäßiges Tempo: größter Schritt höchstens 1,6-mal der kleinste
        float lo = 9.0f, hi = 0.0f;
        auto prev = xyz::position (s, rc, 0.0);
        for (int i = 1; i <= 800; ++i)
        {
            const auto p = xyz::position (s, rc, 8.0 * i / 800.0);
            const float d = std::hypot (p.x - prev.x, p.y - prev.y);
            lo = std::min (lo, d); hi = std::max (hi, d);
            prev = p;
        }
        char t[120];
        std::snprintf (t, sizeof t, "STERNE: gleichmäßiges Tempo (Schritt %.5f … %.5f)", lo, hi);
        check (lo > 0.0f && hi / lo < 1.6f, t);
        const auto a = xyz::position (s, rc, 0.0), b = xyz::position (s, rc, 8.0);
        check (near (a.x, b.x, 1.0e-3f) && near (a.y, b.y, 1.0e-3f), "STERNE: Runde schließt sich");
        check (near (a.x, 0.2f, 1.0e-3f) && near (a.y, 0.2f, 1.0e-3f), "STERNE: Start beim ersten Stern");
        // Größe 0 = Schwerpunkt der Sterne
        s.size = 0.0f;
        const auto c = xyz::position (s, rc, 2.5);
        check (near (c.x, (0.2f + 0.8f + 0.75f + 0.2f) / 4.0f, 1.0e-3f), "STERNE: Größe 0 = Mitte der Sterne");
        // weniger als zwei Sterne: keine Bewegung
        xyz::Route one; one.n = 1; one.p[0] = { 0.9f, 0.9f };
        xyz::RouteCurve rc1; rc1.build (one);
        s.size = 1.0f; s.x = 0.4f; s.y = 0.6f;
        const auto h = xyz::position (s, rc1, 1.0);
        check (near (h.x, 0.4f) && near (h.y, 0.6f), "STERNE: mit nur einem Stern bleibt der Punkt liegen");
        // zwei Sterne: hin und zurück, im Bereich
        xyz::Route two; two.n = 2; two.p[0] = { 0.1f, 0.5f }; two.p[1] = { 0.9f, 0.5f };
        xyz::RouteCurve rc2; rc2.build (two);
        const auto m0 = xyz::position (s, rc2, 0.0), m1 = xyz::position (s, rc2, 4.0);
        check (near (m0.x, 0.1f, 2.0e-3f) && near (m1.x, 0.9f, 2.0e-3f), "STERNE: zwei Sterne = hin und zurück");
        // Text-Speicherung
        int buf[2 * xyz::maxRoute];
        const int cnt = xyz::routeToInts (r, buf, 2 * xyz::maxRoute);
        const auto back = xyz::routeFromInts (buf, cnt);
        check (cnt == 8 && back == r, "Bahn speichern und laden: gleich");
    }
    // 6. CC-Umrechnung
    check (xyz::toCc (0.0f) == 0 && xyz::toCc (1.0f) == 127 && xyz::toCc (0.5f) == 64 && xyz::toCc (-3.0f) == 0 && xyz::toCc (9.0f) == 127, "CC: 0..1 wird 0..127, nie außerhalb");

    // 7. Sternenspiel
    {
        xyz::Game g; g.newField (7u, 9);
        bool apart = true, inside = true;
        for (int i = 0; i < g.numStars; ++i)
        {
            if (g.stars[(size_t) i].x < 0.09f || g.stars[(size_t) i].x > 0.91f || g.stars[(size_t) i].y < 0.09f || g.stars[(size_t) i].y > 0.91f) inside = false;
            for (int j = 0; j < i; ++j)
                if (std::hypot (g.stars[(size_t) i].x - g.stars[(size_t) j].x, g.stars[(size_t) i].y - g.stars[(size_t) j].y) < 0.12f) apart = false;
        }
        check (g.numStars == 9 && apart && inside, "Spiel: 9 Sterne, nicht am Rand, nicht übereinander");
        xyz::Game g2; g2.newField (7u, 9);
        bool same = true;
        for (int i = 0; i < 9; ++i) if (g.stars[(size_t) i].x != g2.stars[(size_t) i].x) same = false;
        xyz::Game g3; g3.newField (8u, 9);
        check (same && g3.stars[0].x != g.stars[0].x, "Spiel: gleicher Seed = gleiches Feld, neuer Seed = neues Feld");
        // direkter Schuss auf einen Stern sammelt ihn ein
        const auto target = g.stars[3];
        xyz::Pt from { 0.5f, 0.5f };
        const float dx = target.x - from.x, dy = target.y - from.y, d = std::hypot (dx, dy);
        g.shoot (from, { dx / d * 1.2f, dy / d * 1.2f });
        int collected = 0; bool first3 = false; bool inPad = true;
        for (int i = 0; i < 2000 && g.flying; ++i)
        {
            const int hit = g.step (1.0f / 30.0f);
            if (hit >= 0) { if (collected == 0 && hit == 3) first3 = true; ++collected; }
            if (g.ball.x < 0 || g.ball.x > 1 || g.ball.y < 0 || g.ball.y > 1) inPad = false;
        }
        check (first3, "Spiel: gezielter Schuss sammelt den Stern ein");
        check (! g.flying && inPad, "Spiel: die Kugel bleibt im Pad und kommt zur Ruhe");
        // kein Schuss ohne Zug
        xyz::Game g4; g4.newField (3u, 9); g4.shoot ({ 0.5f, 0.5f }, { 0.0f, 0.0f });
        check (! g4.flying && g4.step (0.03f) == -1, "Spiel: ohne Zug kein Schuss");
        // sehr starker Schuss wird begrenzt und endet
        xyz::Game g5; g5.newField (11u, 12); g5.shoot ({ 0.5f, 0.5f }, { 50.0f, 31.0f });
        int steps = 0; while (g5.flying && steps < 5000) { g5.step (1.0f / 30.0f); ++steps; }
        check (! g5.flying && steps < 200, "Spiel: jeder Schuss endet (höchstens 6 Sekunden)");
    }

    std::printf ("%s\n", fails == 0 ? "ALLE TESTS OK" : "FEHLER");
    return fails == 0 ? 0 : 1;
}
