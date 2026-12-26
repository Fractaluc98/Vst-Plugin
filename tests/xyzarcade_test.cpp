// ARCADE im XYZ-PAD (26.12.2026): PONG, ASTEROIDS, SNAKE – laufen von selbst, jede Runde schließt sich
#include "../src/core/XyzPad.h"
#include <cstdio>
#include <vector>
using namespace psy;

static int fails = 0;
static void check (bool ok, const char* what) { std::printf ("%s  %s\n", ok ? "OK  " : "FAIL", what); if (! ok) ++fails; }
static bool near (float a, float b, float tol) { return std::abs (a - b) <= tol; }

int main()
{
    xyz::RouteCurve none;
    // 1. alle drei Spiele, alle 8 Formen: im Bereich, gleiche Stelle im Song = gleiche Stellung, X, Y und Z bewegen sich
    for (int m = xyz::Pong; m <= xyz::Maze; ++m)
    {
        bool allOk = true;
        for (int sh = 0; sh <= 7; ++sh)
        {
            xyz::Settings s; s.mode = m; s.shape = (float) sh / 7.0f; s.size = 1.0f; s.zMove = 1.0f; s.beats = 8.0;
            bool inRange = true, loops = true;
            float minX = 1, maxX = 0, minY = 1, maxY = 0, minZ = 1, maxZ = 0;
            for (int i = 0; i < 3200; ++i)
            {
                const double beat = ((double) i + 0.37) / 400.0;   // nicht genau auf den Sprungstellen messen
                const auto p = xyz::position (s, none, beat), q = xyz::position (s, none, beat + 8.0), r = xyz::position (s, none, beat + 64.0);
                if (p.x < 0 || p.x > 1 || p.y < 0 || p.y > 1 || p.z < 0 || p.z > 1) inRange = false;
                if (! near (p.x, q.x, 2.0e-3f) || ! near (p.y, q.y, 2.0e-3f) || ! near (p.z, q.z, 2.0e-3f) || ! near (p.x, r.x, 4.0e-3f) || ! near (p.y, r.y, 4.0e-3f)) loops = false;
                minX = std::min (minX, p.x); maxX = std::max (maxX, p.x); minY = std::min (minY, p.y); maxY = std::max (maxY, p.y);
                minZ = std::min (minZ, p.z); maxZ = std::max (maxZ, p.z);
            }
            if (! (inRange && loops && maxX - minX > 0.6f && maxY - minY > 0.6f && maxZ - minZ > 0.5f)) { allOk = false; std::printf ("      %s Form %d: Bereich %d, Runde %d, X %.2f Y %.2f Z %.2f\n", xyz::modeName (m), sh, inRange, loops, maxX - minX, maxY - minY, maxZ - minZ); }
        }
        char t[160]; std::snprintf (t, sizeof t, "%s: alle 8 Formen bleiben in 0..1, schliessen sich nach einer Runde, bewegen X, Y und Z", xyz::modeName (m));
        check (allOk, t);
    }
    // 2. PONG: der Ball läuft ohne Sprung; an jedem Schlägertreffer steht er am Rand, der Schläger genau am Ball, Z ist oben
    {
        bool smooth = true, hitsOk = true;
        for (int sh = 0; sh <= 7; ++sh)
        {
            const float shape = (float) sh / 7.0f;
            auto prev = xyz::arcade::pong (shape, 0.0);
            for (int i = 1; i <= 4000; ++i)
            {
                const auto p = xyz::arcade::pong (shape, (double) i / 4000.0);
                if (std::abs (p.x - prev.x) > 0.03f || std::abs (p.y - prev.y) > 0.03f) smooth = false;
                prev = p;
            }
            const int hits = xyz::arcade::pongHitsPerRound (shape);
            for (int k = 0; k < hits; ++k)
            {
                const double ph = (double) k / (double) hits;
                const auto p = xyz::arcade::pong (shape, ph + 1.0e-7);
                const int side = k % 2;   // 0 = links
                if (! near (p.x, side == 0 ? -1.0f : 1.0f, 1.0e-3f) || p.z < 0.99f) hitsOk = false;
                if (! near (xyz::arcade::pongPaddleY (shape, ph + 1.0e-7, side), p.y, 1.0e-3f)) hitsOk = false;
                if (xyz::arcade::pong (shape, ph - 1.0e-4).z > -0.9f && hits <= 16) hitsOk = false;   // kurz vor dem Treffer ist Z unten
            }
            if (xyz::arcade::pongHitsSoFar (shape, 0.0) != 1 || xyz::arcade::pongHitsSoFar (shape, 0.999999) != hits) hitsOk = false;
        }
        check (smooth, "PONG: der Ball fliegt gerade Linien ohne Sprung (alle 8 Winkel)");
        check (hitsOk, "PONG: bei jedem Treffer steht der Ball am Schlaeger, der Schlaeger am Ball, und Z springt nach oben");
    }
    // 3. ASTEROIDS: Z (Gefahr) läuft ohne Sprung, auch wenn das Schiff über den Rand geht; Start in der Mitte ohne Brocken
    {
        bool zSmooth = true, wraps = false, startFree = true, closeCall = true;
        for (int sh = 0; sh <= 7; ++sh)
        {
            const float shape = (float) sh / 7.0f;
            auto prev = xyz::arcade::asteroids (shape, 0.0);
            float maxDanger = 0.0f;
            for (int i = 1; i <= 8000; ++i)
            {
                const auto p = xyz::arcade::asteroids (shape, (double) i / 8000.0);
                if (std::abs (p.z - prev.z) > 0.05f) zSmooth = false;
                if (std::abs (p.x - prev.x) > 1.0f || std::abs (p.y - prev.y) > 1.0f) wraps = true;
                maxDanger = std::max (maxDanger, p.z);
                prev = p;
            }
            const auto s0 = xyz::arcade::shipPos (shape, 0.0);
            if (! near (s0.x, 0.5f, 1.0e-4f) || ! near (s0.y, 0.5f, 1.0e-4f)) startFree = false;
            for (int k = 0; k < xyz::arcade::numRocks; ++k) if (xyz::arcade::wrapDist (s0, xyz::arcade::rock (shape, k, 0.0).p) < 0.12f) startFree = false;
            if (maxDanger < 0.2f) closeCall = false;
        }
        check (zSmooth, "ASTEROIDS: die Gefahr (Z) laeuft ohne Sprung, auch ueber den Rand");
        check (wraps, "ASTEROIDS: das Schiff kommt am Rand auf der anderen Seite wieder heraus");
        check (startFree, "ASTEROIDS: Start in der Mitte, kein Brocken direkt am Start");
        check (closeCall, "ASTEROIDS: in jeder Form kommt das Schiff mindestens einmal nah an einen Brocken");
    }
    // 4. SNAKE: nur rechte Winkel, nie zurück in sich selbst, Kopf läuft gleichmäßig, Z steigt Stufe für Stufe
    {
        bool rightAngles = true, noReverse = true, steady = true, stairs = true, foodOnPath = true;
        for (int sh = 0; sh <= 7; ++sh)
        {
            const float shape = (float) sh / 7.0f;
            const auto& r = xyz::arcade::snakeRoute (shape);
            if (r.n < 5 || r.foods != xyz::arcade::snakeFoodCount (shape) || r.total < 8.0f) rightAngles = false;
            if (r.pt[0].x != r.pt[(size_t) (r.n - 1)].x || r.pt[0].y != r.pt[(size_t) (r.n - 1)].y) rightAngles = false;
            for (int i = 0; i + 1 < r.n; ++i)
            {
                const float dx = r.pt[(size_t) (i + 1)].x - r.pt[(size_t) i].x, dy = r.pt[(size_t) (i + 1)].y - r.pt[(size_t) i].y;
                if ((dx != 0.0f) == (dy != 0.0f)) rightAngles = false;   // genau eine Richtung, Länge > 0
                const int j = (i + 1) % (r.n - 1);
                const float ex = r.pt[(size_t) (j + 1)].x - r.pt[(size_t) j].x, ey = r.pt[(size_t) (j + 1)].y - r.pt[(size_t) j].y;
                if (dx * ex + dy * ey != 0.0f) noReverse = false;        // jede Ecke ist ein rechter Winkel
            }
            auto prev = xyz::arcade::snake (shape, 0.0);
            int ups = 0;
            for (int i = 1; i < 4000; ++i)
            {
                const auto p = xyz::arcade::snake (shape, (double) i / 4000.0);
                const float step = std::abs (p.x - prev.x) + std::abs (p.y - prev.y);
                if (step > 2.0f * r.total / 4000.0f * 0.26f + 1.0e-4f) steady = false;   // eine Zelle = 0,25 Einheiten
                if (p.z < prev.z - 1.0e-4f) stairs = false;
                if (p.z > prev.z + 1.0e-4f) ++ups;
                prev = p;
            }
            if (ups != r.foods || ! near (xyz::arcade::snake (shape, 0.0).z, -1.0f, 1.0e-4f) || ! near (prev.z, 1.0f, 1.0e-4f)) stairs = false;
            for (int k = 0; k < r.foods; ++k)
            {
                const auto h = xyz::arcade::snakeAt (r, r.foodAt[(size_t) k]);
                if (! near (h.x, r.food[(size_t) k].x, 1.0e-3f) || ! near (h.y, r.food[(size_t) k].y, 1.0e-3f)) foodOnPath = false;
            }
        }
        check (rightAngles, "SNAKE: der Weg ist geschlossen und laeuft nur waagrecht oder senkrecht");
        check (noReverse, "SNAKE: an jeder Ecke ein rechter Winkel – die Schlange laeuft nie in sich selbst zurueck");
        check (steady, "SNAKE: der Kopf laeuft gleichmaessig schnell");
        check (foodOnPath, "SNAKE: jedes Futter liegt auf dem Weg");
        check (stairs, "SNAKE: Z beginnt unten und steigt mit jedem Futter eine Stufe bis ganz oben");
    }
    // 4b. MAZE: alle Gänge hängen zusammen, keine Sackgasse, der Rundweg läuft nur durch offene Gänge und ohne Sprung
    {
        namespace arc = xyz::arcade;
        int open = 0, deadEnds = 0; std::array<bool, 225> seen {}; std::vector<int> todo { 0 }; seen[0] = true; int reached = 0;
        for (int r = 0; r < arc::mazeN; ++r) for (int c = 0; c < arc::mazeN; ++c)
            if (arc::mazeOpen (c, r)) { ++open; const int n = arc::mazeOpen (c + 1, r) + arc::mazeOpen (c - 1, r) + arc::mazeOpen (c, r + 1) + arc::mazeOpen (c, r - 1); if (n < 2) ++deadEnds; }
        while (! todo.empty())
        {
            const int k = todo.back(); todo.pop_back(); ++reached;
            const int c = k % arc::mazeN, r = k / arc::mazeN;
            const int nb[4][2] = { { c + 1, r }, { c - 1, r }, { c, r + 1 }, { c, r - 1 } };
            for (auto& q : nb) if (arc::mazeOpen (q[0], q[1]) && ! seen[(size_t) (q[1] * arc::mazeN + q[0])]) { seen[(size_t) (q[1] * arc::mazeN + q[0])] = true; todo.push_back (q[1] * arc::mazeN + q[0]); }
        }
        check (arc::mazeOpen (0, 0) && reached == open && deadEnds == 0 && ! arc::mazeOpen (5, 5) && ! arc::mazeOpen (-1, 0) && ! arc::mazeOpen (0, arc::mazeN), "MAZE: alle Gaenge haengen zusammen, keine Sackgasse");
        bool routeOpen = true, smooth = true;
        const float total = arc::mazeRouteLength();
        auto prev = arc::mazeAt (0.0f);
        for (int i = 1; i <= 4000; ++i)
        {
            const auto q = arc::mazeAt (total * (float) i / 4000.0f);
            if (! arc::mazeOpen ((int) std::lround (q.x), (int) std::lround (q.y))) routeOpen = false;
            if (std::abs (q.x - prev.x) + std::abs (q.y - prev.y) > 0.05f) smooth = false;
            prev = q;
        }
        check (routeOpen && smooth && total > 30.0f, "MAZE: der Rundweg der Automatik laeuft nur durch offene Gaenge, ohne Sprung");
    }
    // 5. die bisherigen Bewegungen sind unverändert (Stichprobe: Kreis und Torus an festen Stellen)
    {
        xyz::Settings s; s.mode = xyz::Kreis; s.size = 1.0f; s.zMove = 1.0f; s.beats = 8.0; s.shape = 0.0f;
        const auto a = xyz::position (s, none, 2.0);
        s.mode = xyz::Torus; s.shape = 1.0f / 7.0f;
        const auto b = xyz::position (s, none, 1.0);
        check (near (a.x, 0.5f, 1.0e-4f) && near (a.y, 1.0f, 1.0e-4f) && near (a.z, 1.0f, 1.0e-4f) && b.x >= 0.0f && b.x <= 1.0f && xyz::numModes == 14,
               "bisherige Bewegungen: Kreis steht nach einer Viertelrunde oben; 14 Bewegungen insgesamt");
    }
    std::printf (fails == 0 ? "ALLE OK\n" : "%d FEHLER\n", fails);
    return fails == 0 ? 0 : 1;
}
