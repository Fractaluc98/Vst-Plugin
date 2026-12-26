#pragma once
// 26.12.2026 (3): ARCADE im XYZ-PAD – drei Spiele, die von selbst im Songtempo laufen. Reines C++ ohne JUCE.
// Wie alle Bewegungen des Pads ist jede Stellung eine reine Funktion der Runde (ph = 0..1): gleiche Stelle im Song =
// gleiche Stellung, auch im Cubase-Loop und beim Export. Jedes Spiel ist nach genau einer Runde wieder am Anfang.
// Alle Werte in Einheiten -1..1 (ux, uy, uz), wie die anderen Formen in XyzPad.h. Test: tests/xyzarcade_test.cpp.
//
//   PONG      – der Ball prallt zwischen zwei Schlägern und den Wänden. X und Y sind der Ball, Z springt bei jedem
//               Schlägertreffer nach oben und klingt ab (Akzent). „Form“ wählt den Winkel (Treffer pro Runde).
//   ASTEROIDS – das Schiff fliegt durchs Feld und kommt am Rand auf der anderen Seite wieder heraus (X und Y springen
//               dort wie ein Sägezahn). Z ist die Gefahr: je näher ein Brocken, desto höher. „Form“ wählt den Kurs.
//   SNAKE     – die Schlange läuft im Raster von Futter zu Futter, nur rechte Winkel. X und Y sind der Kopf, Z ist die
//               Länge: mit jedem Futter eine Stufe höher, am Anfang der Runde wieder kurz. „Form“ wählt das Feld.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace psy::xyz::arcade
{
struct V2 { float x = 0.0f, y = 0.0f; };
struct V3 { float x = 0.0f, y = 0.0f, z = 0.0f; };

inline double fracD (double v) { return v - std::floor (v); }
inline int shapeIndex (float shape) { return std::clamp ((int) std::lround (shape * 7.0f), 0, 7); }
inline uint32_t hashU (uint32_t v) { v ^= v >> 16; v *= 0x7feb352du; v ^= v >> 15; v *= 0x846ca68bu; v ^= v >> 16; return v; }
inline float rnd (uint32_t seed, uint32_t i) { return (float) (hashU (seed * 0x9e3779b9u + i * 0x85ebca6bu + 0x51ed27u) >> 8) / 16777216.0f; }
// Dreieck: -1 bei t = 0, +1 bei t = ½, -1 bei t = 1
inline double tri (double t) { return 1.0 - 4.0 * std::abs (fracD (t) - 0.5); }

// ================================================================= PONG
struct Ratio { int a, b; };
// a = wie oft der Ball pro Runde hin und zurück läuft (2·a Schlägertreffer), b = Auf-und-ab an den Wänden
inline Ratio pongRatio (float shape)
{
    static const Ratio t[] = { { 2, 3 }, { 1, 2 }, { 3, 4 }, { 3, 5 }, { 2, 5 }, { 4, 5 }, { 4, 7 }, { 5, 8 } };
    return t[(size_t) shapeIndex (shape)];
}
inline int pongHitsPerRound (float shape) { return 2 * pongRatio (shape).a; }
inline double pongBallY (float shape, double ph) { return tri ((double) pongRatio (shape).b * ph + 0.25); }
// Treffer bis zu dieser Stelle der Runde (der Treffer links bei ph = 0 zählt mit)
inline int pongHitsSoFar (float shape, double ph) { return 1 + (int) std::floor (2.0 * (double) pongRatio (shape).a * fracD (ph) + 1.0e-9); }
inline V3 pong (float shape, double ph)
{
    const auto q = pongRatio (shape);
    const double sinceHit = fracD (2.0 * (double) q.a * ph);          // 0 direkt am Schläger, 1 kurz vor dem nächsten
    return { (float) tri ((double) q.a * ph), (float) pongBallY (shape, ph), (float) (2.0 * std::exp (-5.0 * sinceHit) - 1.0) };
}
// Schläger (side 0 = links, 1 = rechts): er steht beim Treffer genau am Ball und gleitet dazwischen weich zum nächsten Treffpunkt
inline float pongPaddleY (float shape, double ph, int side)
{
    const double a = (double) pongRatio (shape).a;
    const double v = a * fracD (ph) - (side == 0 ? 0.0 : 0.5);         // ganze Zahl = Treffer auf dieser Seite
    const double k = std::floor (v), t = v - k;
    const double off = side == 0 ? 0.0 : 0.5;
    const double y0 = pongBallY (shape, (k + off) / a), y1 = pongBallY (shape, (k + 1.0 + off) / a);
    const double s = t * t * (3.0 - 2.0 * t);
    return (float) (y0 + (y1 - y0) * s);
}

// ================================================================= ASTEROIDS
constexpr int numRocks = 6;
// Kurs des Schiffs: so oft läuft es pro Runde waagrecht (a) und senkrecht (b) durchs Feld; negativ = andere Richtung
inline Ratio shipCourse (float shape)
{
    static const Ratio t[] = { { 1, 1 }, { 2, 1 }, { 1, 2 }, { 1, -1 }, { 3, 1 }, { 2, -1 }, { 3, 2 }, { 2, 3 } };
    return t[(size_t) shapeIndex (shape)];
}
// Ort im Feld 0..1 (mit Rand-Umlauf). Das Schiff startet in der Mitte und fliegt leichte Bögen.
inline V2 shipPos (float shape, double ph)
{
    const auto q = shipCourse (shape);
    const double p = fracD (ph), w = 6.283185307179586 * p;
    return { (float) fracD (0.5 + (double) q.a * p + 0.06 * std::sin (2.0 * w)), (float) fracD (0.5 + (double) q.b * p + 0.06 * std::sin (3.0 * w)) };
}
// Flugrichtung (für die Zeichnung des Schiffs), Winkel in Bogenmaß, 0 = nach rechts, Y nach oben
inline float shipHeading (float shape, double ph)
{
    const auto q = shipCourse (shape);
    const double w = 6.283185307179586 * fracD (ph);
    const double vx = (double) q.a + 0.06 * 2.0 * 6.283185307179586 * std::cos (2.0 * w), vy = (double) q.b + 0.06 * 3.0 * 6.283185307179586 * std::cos (3.0 * w);
    return (float) std::atan2 (vy, vx);
}
struct Rock { V2 p; float radius = 0.05f; };
// Brocken i: treibt langsam durchs Feld (ganze Umläufe pro Runde, damit sich die Runde schließt)
inline Rock rock (float shape, int i, double ph)
{
    const uint32_t seed = 700u + (uint32_t) shapeIndex (shape) * 37u, k = (uint32_t) i;
    static const int dirs[8][2] = { { 1, 0 }, { 0, 1 }, { -1, 0 }, { 0, -1 }, { 1, 1 }, { -1, 1 }, { 1, -1 }, { -1, -1 } };
    const int* d = dirs[(size_t) (hashU (seed + k * 13u) % 8u)];
    const double p = fracD (ph);
    // Start nicht in der Mitte (dort startet das Schiff)
    float x = rnd (seed, k * 3u), y = rnd (seed, k * 3u + 1u);
    if (std::abs (x - 0.5f) < 0.18f && std::abs (y - 0.5f) < 0.18f) x = (float) fracD ((double) x + 0.4);
    return { { (float) fracD ((double) x + (double) d[0] * p), (float) fracD ((double) y + (double) d[1] * p) }, 0.035f + 0.045f * rnd (seed, k * 3u + 2u) };
}
// Abstand im Feld mit Rand-Umlauf
inline float wrapDist (V2 a, V2 b)
{
    float dx = std::abs (a.x - b.x), dy = std::abs (a.y - b.y);
    dx = std::min (dx, 1.0f - dx); dy = std::min (dy, 1.0f - dy);
    return std::sqrt (dx * dx + dy * dy);
}
constexpr float dangerRadius = 0.34f;
// Gefahr 0..1 und der nächste Brocken
inline float danger (float shape, double ph, int* nearest = nullptr)
{
    const V2 s = shipPos (shape, ph);
    float best = 0.0f; int bi = -1;
    for (int i = 0; i < numRocks; ++i)
    {
        const auto r = rock (shape, i, ph);
        const float d = std::max (0.0f, wrapDist (s, r.p) - r.radius);
        const float v = std::clamp (1.0f - d / dangerRadius, 0.0f, 1.0f);
        if (v > best) { best = v; bi = i; }
    }
    if (nearest != nullptr) *nearest = bi;
    return best * best * (3.0f - 2.0f * best);
}
inline V3 asteroids (float shape, double ph)
{
    const V2 s = shipPos (shape, ph);
    return { 2.0f * s.x - 1.0f, 2.0f * s.y - 1.0f, 2.0f * danger (shape, ph) - 1.0f };
}

// ================================================================= SNAKE
constexpr int grid = 8;                 // Feld 8 × 8
constexpr int maxFood = 8;
constexpr int maxCorners = maxFood * 2 + 3;
struct SnakeRoute
{
    std::array<V2, maxCorners> pt {};        // Ecken des Wegs in Zellen (0..7), geschlossen: letzter Punkt = erster
    std::array<float, maxCorners> cum {};    // Weglänge bis zur Ecke (in Zellen)
    int n = 0;
    float total = 0.0f;
    std::array<V2, maxFood> food {};
    std::array<float, maxFood> foodAt {};    // Weglänge, bei der das Futter gefressen wird
    int foods = 0;
};
inline int snakeFoodCount (float shape)
{
    static const int t[] = { 4, 5, 6, 7, 8, 5, 6, 8 };
    return t[(size_t) shapeIndex (shape)];
}
inline SnakeRoute buildSnakeFrom (int shapeIdx, uint32_t seed)
{
    SnakeRoute r;
    static const int counts[] = { 4, 5, 6, 7, 8, 5, 6, 8 };
    r.foods = counts[(size_t) std::clamp (shapeIdx, 0, 7)];
    const V2 start { 1.0f, 1.0f };
    // Futter: verschiedene Zellen, nicht auf dem Start, jedes in einer neuen Zeile UND Spalte gegenüber dem vorigen
    // (so hat jeder Abschnitt ein waagrechtes und ein senkrechtes Stück)
    V2 prev = start;
    uint32_t tries = 0;
    for (int i = 0; i < r.foods; ++i)
    {
        V2 c;
        for (int attempt = 0; attempt < 200; ++attempt, ++tries)
        {
            c = { (float) (hashU (seed + tries * 2u) % (uint32_t) grid), (float) (hashU (seed + tries * 2u + 1u) % (uint32_t) grid) };
            bool ok = c.x != prev.x && c.y != prev.y && ! (c.x == start.x && c.y == start.y);
            if (i == r.foods - 1 && (c.x == start.x || c.y == start.y)) ok = false;   // auch der Heimweg braucht beide Richtungen
            for (int j = 0; ok && j < i; ++j) if (r.food[(size_t) j].x == c.x && r.food[(size_t) j].y == c.y) ok = false;
            if (ok) { ++tries; break; }
        }
        r.food[(size_t) i] = c;
        prev = c;
    }
    // Weg: Start -> Futter 1 -> … -> Futter n -> Start. Jeder Abschnitt läuft erst waagrecht, dann senkrecht: die Schlange
    // kommt senkrecht am Futter an und geht waagrecht weiter – sie biegt also immer ab und läuft nie in sich selbst zurück.
    auto add = [&r] (V2 p)
    {
        if (r.n > 0)
        {
            const V2 q = r.pt[(size_t) (r.n - 1)];
            r.total += std::abs (p.x - q.x) + std::abs (p.y - q.y);
        }
        r.cum[(size_t) r.n] = r.total;
        r.pt[(size_t) r.n++] = p;
    };
    add (start);
    V2 at = start;
    for (int i = 0; i <= r.foods; ++i)
    {
        const V2 to = i < r.foods ? r.food[(size_t) i] : start;
        add (V2 { to.x, at.y });
        add (to);
        if (i < r.foods) r.foodAt[(size_t) i] = r.total;
        at = to;
    }
    return r;
}
// Feld je Form: das erste, dessen Futter das Pad gut ausnutzt (mindestens 7 von 8 Spalten und Zeilen)
inline SnakeRoute buildSnake (int shapeIdx)
{
    SnakeRoute best;
    for (uint32_t v = 0; v < 400u; ++v)
    {
        const auto r = buildSnakeFrom (shapeIdx, 4100u + (uint32_t) shapeIdx * 53u + v * 7919u);
        float minX = 99.0f, maxX = -1.0f, minY = 99.0f, maxY = -1.0f;
        for (int i = 0; i < r.n; ++i) { minX = std::min (minX, r.pt[(size_t) i].x); maxX = std::max (maxX, r.pt[(size_t) i].x); minY = std::min (minY, r.pt[(size_t) i].y); maxY = std::max (maxY, r.pt[(size_t) i].y); }
        if (v == 0) best = r;
        if (maxX - minX >= 6.0f && maxY - minY >= 6.0f) return r;
    }
    return best;
}
inline const SnakeRoute& snakeRoute (float shape)
{
    static const std::array<SnakeRoute, 8> all = [] { std::array<SnakeRoute, 8> a; for (int i = 0; i < 8; ++i) a[(size_t) i] = buildSnake (i); return a; }();
    return all[(size_t) shapeIndex (shape)];
}
// Ort auf dem Weg (Weglänge in Zellen, läuft im Kreis) -> Zellen-Koordinaten 0..7
inline V2 snakeAt (const SnakeRoute& r, float dist)
{
    if (r.n < 2 || r.total <= 0.0f) return {};
    float d = dist - r.total * std::floor (dist / r.total);
    int i = 0;
    while (i < r.n - 2 && r.cum[(size_t) (i + 1)] <= d) ++i;
    const float span = r.cum[(size_t) (i + 1)] - r.cum[(size_t) i];
    const float t = span > 1.0e-6f ? std::clamp ((d - r.cum[(size_t) i]) / span, 0.0f, 1.0f) : 0.0f;
    const V2 a = r.pt[(size_t) i], b = r.pt[(size_t) (i + 1)];
    return { a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t };
}
inline int snakeEaten (const SnakeRoute& r, double ph)
{
    const float d = (float) (fracD (ph) * (double) r.total);
    int n = 0;
    for (int i = 0; i < r.foods; ++i) if (r.foodAt[(size_t) i] <= d + 1.0e-4f) ++n;
    return n;
}
// Länge des Körpers in Zellen: kurz am Anfang, mit jedem Futter länger
inline float snakeLength (const SnakeRoute& r, double ph) { return 1.5f + 1.25f * (float) snakeEaten (r, ph); }
// Zelle -> Einheit -1..1 (Zellenmitte)
inline float cellToUnit (float c) { return (c + 0.5f) / (float) grid * 2.0f - 1.0f; }
inline V3 snake (float shape, double ph)
{
    const auto& r = snakeRoute (shape);
    const V2 h = snakeAt (r, (float) (fracD (ph) * (double) r.total));
    const float len = (float) snakeEaten (r, ph) / (float) std::max (1, r.foods);
    return { cellToUnit (h.x), cellToUnit (h.y), 2.0f * len - 1.0f };
}

// ================================================================= MAZE (26.12. abends, 26.12. nachts größer)
// Vier eigene Labyrinthe 15 × 15 (Zeile 0 = oben). '#' = Wand. Links-rechts gespiegelt, ohne Sackgassen, alle Gänge hängen
// zusammen, der Außengang ist immer frei. Das Spiel wechselt mit jedem Level; die Automatik benutzt Labyrinth 0.
constexpr int mazeN = 15, numMazes = 4;
inline bool mazeOpen (int col, int row, int map = 0)
{
    static const char* const m[numMazes][mazeN] = {
        { "...............",
          ".#.###.#.###.#.",
          ".#...#.#.#...#.",
          ".###.#.#.#.###.",
          "...#.#.#.#.#...",
          ".#.#.#.#.#.#.#.",
          ".#...........#.",
          ".#.#.#####.#.#.",
          ".#.#...#...#.#.",
          ".#.###.#.###.#.",
          ".#...#...#...#.",
          ".#.#.#.#.#.#.#.",
          "...#...#...#...",
          ".###.#####.###.",
          "..............." },
        { "...............",
          ".#.#.#.#.#.#.#.",
          ".#.#.#.#.#.#.#.",
          ".#.#.#.#.#.#.#.",
          ".#.#.#.#.#.#.#.",
          ".#.#.#.#.#.#.#.",
          ".#.#.#...#.#.#.",
          ".#.#.#.#.#.#.#.",
          ".......#.......",
          ".###.#####.###.",
          "...#.......#...",
          ".#.###.#.###.#.",
          ".#.....#.....#.",
          ".#####.#.#####.",
          "..............." },
        { "...............",
          ".###.#####.###.",
          ".#...........#.",
          ".#.###.#.###.#.",
          ".#.....#.....#.",
          ".#.#.#####.#.#.",
          "...#.......#...",
          ".###.#####.###.",
          ".......#.......",
          ".#####.#.#####.",
          ".#...........#.",
          ".#.#.#####.#.#.",
          "...#...#...#...",
          ".#####.#.#####.",
          "..............." },
        { "...............",
          ".###.#####.###.",
          ".......#.......",
          ".#####.#.#####.",
          "...#.......#...",
          ".#.#.#####.#.#.",
          ".#...........#.",
          ".#####.#.#####.",
          ".......#.......",
          ".###.#####.###.",
          ".#...........#.",
          ".#.###.#.###.#.",
          ".#.#...#...#.#.",
          ".#.#.#####.#.#.",
          "..............." } };
    return col >= 0 && col < mazeN && row >= 0 && row < mazeN && m[(size_t) std::clamp (map, 0, numMazes - 1)][row][col] == '.';
}
inline float mazeUnitX (float col) { return (col + 0.5f) / (float) mazeN * 2.0f - 1.0f; }
inline float mazeUnitY (float row) { return 1.0f - (row + 0.5f) / (float) mazeN * 2.0f; }
// Rundweg der Automatik: geschlossen, nur durch offene Gänge
constexpr int mazeRouteN = 16;
inline V2 mazeRoutePoint (int i)
{
    static const int w[mazeRouteN][2] = { { 6, 6 }, { 4, 6 }, { 4, 8 }, { 6, 8 }, { 6, 10 }, { 8, 10 }, { 8, 8 }, { 10, 8 },
                                          { 10, 6 }, { 12, 6 }, { 12, 4 }, { 14, 4 }, { 14, 0 }, { 8, 0 }, { 8, 6 }, { 6, 6 } };
    const int k = ((i % (mazeRouteN - 1)) + (mazeRouteN - 1)) % (mazeRouteN - 1);
    return { (float) w[k][0], (float) w[k][1] };
}
inline float mazeRouteLength()
{
    float t = 0.0f;
    for (int i = 0; i + 1 < mazeRouteN; ++i) { const V2 a = mazeRoutePoint (i), b = mazeRoutePoint (i + 1); t += std::abs (a.x - b.x) + std::abs (a.y - b.y); }
    return t;
}
// Ort auf dem Rundweg (Weglänge in Zellen, läuft im Kreis) -> Spalte/Zeile
inline V2 mazeAt (float dist)
{
    const float total = mazeRouteLength();
    float d = dist - total * std::floor (dist / total);
    for (int i = 0; i + 1 < mazeRouteN; ++i)
    {
        const V2 a = mazeRoutePoint (i), b = mazeRoutePoint (i + 1);
        const float len = std::abs (a.x - b.x) + std::abs (a.y - b.y);
        if (d <= len) { const float t = len > 0.0f ? d / len : 0.0f; return { a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t }; }
        d -= len;
    }
    return mazeRoutePoint (0);
}
// „Form“: Startpunkt auf dem Rundweg (vier Stellen) und Laufrichtung
inline float mazeDistance (float shape, double ph)
{
    const int idx = shapeIndex (shape);
    const float total = mazeRouteLength();
    const float start = total * (float) (idx / 2) / 4.0f;
    const float run = (float) (fracD (ph) * (double) total);
    return (idx % 2) == 0 ? start + run : start - run;
}
// X und Y = die Figur auf dem Rundweg, Z = wie viel schon eingesammelt ist (steigt über die Runde von unten nach oben)
inline V3 maze (float shape, double ph)
{
    const V2 c = mazeAt (mazeDistance (shape, ph));
    return { mazeUnitX (c.x), mazeUnitY (c.y), (float) (2.0 * fracD (ph) - 1.0) };
}
}
