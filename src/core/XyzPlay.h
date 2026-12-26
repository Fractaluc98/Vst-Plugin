#pragma once
// 26.12.2026 (abends): ARCADE SELBER SPIELEN – die vier Spiele des XYZ-Pads mit der Maus. Reines C++ ohne JUCE.
// Die Automatik (core/XyzArcade.h) bleibt: sie ist eine reine Funktion der Song-Position und läuft im Loop und beim
// Export jedes Mal gleich. Hier dagegen läuft ein echtes Spiel mit Zustand – es gehört dem Fenster des Plugins und
// spielt nur, solange das Fenster offen ist. Das Tempo der Spiele hängt am Songtempo (Schritte in Vierteln).
// Jedes Spiel liefert eine Szene zum Zeichnen und X, Y, Z in Einheiten -1..1 (wie die Formen in XyzPad.h).
// Test: tests/xyzplay_test.cpp.
#include "XyzArcade.h"

namespace psy::xyz::play
{
using arcade::V2;
using arcade::V3;

struct Rng
{
    uint32_t s = 1;
    float next() { s = arcade::hashU (s + 0x9e3779b9u); return (float) (s >> 8) / 16777216.0f; }
    int below (int n) { return std::min (n - 1, (int) (next() * (float) n)); }
};

// ---------------------------------------------------------------- Szenen (was gezeichnet wird)
struct PongScene { V2 ball; float padL = 0.0f, padR = 0.0f, flashL = 0.0f, flashR = 0.0f; int scoreL = 0, scoreR = 0; bool ballVisible = true; };

constexpr int maxRocks = 28, maxShots = 6;
struct RockView { V2 p; float radius = 0.05f; uint32_t id = 0; };
struct AsteroidsScene
{
    V2 ship { 0.5f, 0.5f }; float heading = 0.0f; bool shipVisible = true, shipSafe = false;
    std::array<RockView, maxRocks> rocks {}; int numRocks = 0;
    std::array<V2, maxShots> shots {}; int numShots = 0;
    float boom = 0.0f; V2 boomAt; int score = 0;
};

constexpr int snakeMaxBody = 160;
struct SnakeScene
{
    int grid = 12;
    std::array<V2, snakeMaxBody> body {};   // Zellen, Kopf zuerst
    int len = 0;
    std::array<V2, arcade::maxFood> food {}; int numFood = 0;
    bool dead = false; int score = 0;
};

struct MazeScene
{
    V2 player; V2 playerDir { 1.0f, 0.0f };
    std::array<V2, 2> hunter {}; int numHunters = 2;
    std::array<bool, arcade::mazeN * arcade::mazeN> dot {};
    bool dead = false; int score = 0, level = 1;
};

// ================================================================= PONG – du spielst den linken Schläger
struct PongGame
{
    static constexpr float half = 0.20f;          // halbe Schlägerhöhe (Feld -1..1)
    V2 ball, vel { -1.0f, 0.3f };
    float padL = 0.0f, padR = 0.0f, accent = 0.0f, pauseBeats = 1.0f, flashL = 0.0f, flashR = 0.0f;
    int scoreL = 0, scoreR = 0, rally = 0;
    Rng rng;

    void serve (int dir)
    {
        ball = {};
        const float a = rng.next() * 0.9f - 0.45f;
        vel = { (float) dir * std::cos (a), std::sin (a) };
        rally = 0;
        pauseBeats = 1.0f;
    }
    void reset (uint32_t seed) { rng.s = seed | 1u; scoreL = scoreR = 0; padL = padR = 0.0f; accent = 0.0f; flashL = flashR = 0.0f; serve (-1); }
    float speed() const { return 1.0f * std::min (1.9f, 1.0f + 0.06f * (float) rally); }   // Einheiten pro Viertel: einmal quer in zwei Vierteln

    // Rückgabe: 0 nichts, 1 Schläger getroffen, 2 Punkt für dich, 3 Punkt für den Computer
    int step (float beats, float seconds, float playerY)
    {
        int event = 0;
        accent *= std::exp (-seconds / 0.22f);
        flashL *= std::exp (-seconds / 0.15f); flashR *= std::exp (-seconds / 0.15f);
        padL = std::clamp (playerY, -1.0f + half, 1.0f - half);
        // Computer: läuft dem Ball nach, aber nur so schnell er kann – steile Bälle erwischt er nicht immer
        const float want = vel.x > 0.0f ? ball.y : 0.0f, maxMove = 0.82f * beats;
        padR = std::clamp (padR + std::clamp (want - padR, -maxMove, maxMove), -1.0f + half, 1.0f - half);
        if (pauseBeats > 0.0f) { pauseBeats -= beats; return 0; }
        const float dist = speed() * beats;
        const int sub = std::max (1, (int) std::ceil (dist / 0.02f));
        const float h = dist / (float) sub;
        for (int k = 0; k < sub; ++k)
        {
            ball.x += vel.x * h; ball.y += vel.y * h;
            if (ball.y > 1.0f)  { ball.y = 2.0f - ball.y;  vel.y = -std::abs (vel.y); }
            if (ball.y < -1.0f) { ball.y = -2.0f - ball.y; vel.y = std::abs (vel.y); }
            for (int side = 0; side < 2; ++side)
            {
                const bool left = side == 0;
                if (left ? (ball.x > -1.0f || vel.x >= 0.0f) : (ball.x < 1.0f || vel.x <= 0.0f)) continue;
                const float pad = left ? padL : padR;
                if (std::abs (ball.y - pad) <= half + 0.05f)
                {
                    // Treffer: je weiter außen am Schläger, desto steiler
                    const float off = std::clamp ((ball.y - pad) / half, -1.0f, 1.0f);
                    const float a = off * 0.95f;
                    vel = { (left ? 1.0f : -1.0f) * std::cos (a), std::sin (a) };
                    ball.x = left ? -1.0f : 1.0f;
                    ++rally; accent = 1.0f; (left ? flashL : flashR) = 1.0f;
                    event = 1;
                }
                else
                {
                    if (left) ++scoreR; else ++scoreL;
                    if (scoreL >= 9 || scoreR >= 9) { scoreL = scoreR = 0; }
                    serve (left ? -1 : 1);   // der Ball kommt wieder zu dem, der ihn verloren hat
                    accent = 0.0f;
                    return left ? 3 : 2;
                }
            }
        }
        return event;
    }
    V3 out() const { return { std::clamp (ball.x, -1.0f, 1.0f), std::clamp (ball.y, -1.0f, 1.0f), 2.0f * accent - 1.0f }; }
    PongScene scene() const { return { ball, padL, padR, flashL, flashR, scoreL, scoreR, pauseBeats <= 0.5f }; }
};

// ================================================================= ASTEROIDS – das Schiff fliegt der Maus nach, Klick = Schuss
struct AsteroidsGame
{
    struct Rock { V2 p, v; int size = 0; uint32_t id = 0; };     // size 0 = frei, 3 groß, 2 mittel, 1 klein
    struct Shot { V2 p, v; float life = 0.0f; };
    std::array<Rock, maxRocks> rocks {};
    std::array<Shot, maxShots> shots {};
    V2 ship { 0.5f, 0.5f }, vel, boomAt;
    float heading = 1.5708f, boom = 0.0f, deadFor = 0.0f, safeFor = 2.0f;
    int score = 0, wave = 0;
    uint32_t nextId = 1;
    Rng rng;

    static float radiusOf (int size) { return size >= 3 ? 0.085f : size == 2 ? 0.055f : 0.032f; }
    int rocksAlive() const { int n = 0; for (auto& r : rocks) if (r.size > 0) ++n; return n; }
    void addRock (V2 p, V2 v, int size)
    {
        for (auto& r : rocks) if (r.size == 0) { r = { p, v, size, nextId++ }; return; }
    }
    void newWave()
    {
        const int n = std::min (7, 3 + wave);
        for (int i = 0; i < n; ++i)
        {
            V2 p;
            for (int t = 0; t < 30; ++t) { p = { rng.next(), rng.next() }; if (arcade::wrapDist (p, ship) > 0.3f) break; }
            const float a = rng.next() * 6.2831853f, sp = (0.07f + 0.07f * rng.next()) * (1.0f + 0.12f * (float) wave);
            addRock (p, { std::cos (a) * sp, std::sin (a) * sp }, 3);
        }
        ++wave;
    }
    void reset (uint32_t seed)
    {
        rng.s = seed | 1u;
        for (auto& r : rocks) r.size = 0;
        for (auto& s : shots) s.life = 0.0f;
        ship = { 0.5f, 0.5f }; vel = {}; boom = 0.0f; deadFor = 0.0f; safeFor = 2.0f; score = 0; wave = 0;
        newWave();
    }
    // Schuss in Flugrichtung; false = Magazin leer oder Schiff gerade weg
    bool fire()
    {
        if (deadFor > 0.0f) return false;
        for (auto& s : shots)
            if (s.life <= 0.0f)
            {
                s = { { ship.x + std::cos (heading) * 0.03f, ship.y + std::sin (heading) * 0.03f }, { std::cos (heading) * 1.25f + vel.x, std::sin (heading) * 1.25f + vel.y }, 0.75f };
                return true;
            }
        return false;
    }
    // Rückgabe: 0 nichts, 1 Brocken zerschossen, 2 Schiff getroffen, 3 neue Welle
    int step (float seconds, V2 target, bool steer)
    {
        int event = 0;
        boom *= std::exp (-seconds / 0.35f);
        const int sub = std::max (1, (int) std::ceil (seconds / (1.0f / 120.0f)));
        const float h = seconds / (float) sub;
        for (int k = 0; k < sub; ++k)
        {
            if (deadFor > 0.0f)
            {
                deadFor -= h;
                if (deadFor <= 0.0f) { ship = steer ? target : V2 { 0.5f, 0.5f }; vel = {}; safeFor = 2.0f; }
            }
            else
            {
                safeFor = std::max (0.0f, safeFor - h);
                if (steer)
                {
                    // gefedert zur Maus: träge wie ein Raumschiff, aber ohne zu pendeln
                    vel.x += (22.0f * (target.x - ship.x) - 7.5f * vel.x) * h;
                    vel.y += (22.0f * (target.y - ship.y) - 7.5f * vel.y) * h;
                }
                else { vel.x *= std::exp (-1.5f * h); vel.y *= std::exp (-1.5f * h); }
                const float sp = std::sqrt (vel.x * vel.x + vel.y * vel.y);
                if (sp > 1.3f) { vel.x *= 1.3f / sp; vel.y *= 1.3f / sp; }
                ship.x = std::clamp (ship.x + vel.x * h, 0.0f, 1.0f); ship.y = std::clamp (ship.y + vel.y * h, 0.0f, 1.0f);
                if (sp > 0.06f) heading = std::atan2 (vel.y, vel.x);
            }
            for (auto& r : rocks)
            {
                if (r.size == 0) continue;
                r.p.x = (float) arcade::fracD ((double) (r.p.x + r.v.x * h)); r.p.y = (float) arcade::fracD ((double) (r.p.y + r.v.y * h));
            }
            for (auto& s : shots)
            {
                if (s.life <= 0.0f) continue;
                s.life -= h;
                s.p.x = (float) arcade::fracD ((double) (s.p.x + s.v.x * h)); s.p.y = (float) arcade::fracD ((double) (s.p.y + s.v.y * h));
                for (auto& r : rocks)
                {
                    if (r.size == 0 || arcade::wrapDist (s.p, r.p) > radiusOf (r.size)) continue;
                    s.life = 0.0f;
                    const int size = r.size; const V2 p = r.p, v = r.v;
                    r.size = 0;
                    score += size == 3 ? 20 : size == 2 ? 50 : 100;
                    boom = 1.0f; boomAt = p; event = std::max (event, 1);
                    if (size > 1)
                    {
                        const float sp = std::sqrt (v.x * v.x + v.y * v.y) * 1.35f + 0.03f, a = std::atan2 (v.y, v.x);
                        addRock (p, { std::cos (a + 0.9f) * sp, std::sin (a + 0.9f) * sp }, size - 1);
                        addRock (p, { std::cos (a - 0.9f) * sp, std::sin (a - 0.9f) * sp }, size - 1);
                    }
                    break;
                }
            }
            if (deadFor <= 0.0f && safeFor <= 0.0f)
                for (auto& r : rocks)
                    if (r.size > 0 && arcade::wrapDist (ship, r.p) < radiusOf (r.size) + 0.018f)
                    {
                        deadFor = 1.2f; boom = 1.0f; boomAt = ship; event = 2;
                        break;
                    }
        }
        if (rocksAlive() == 0) { newWave(); if (event == 0) event = 3; }
        return event;
    }
    float danger() const
    {
        float best = 0.0f;
        for (auto& r : rocks)
        {
            if (r.size == 0) continue;
            const float d = std::max (0.0f, arcade::wrapDist (ship, r.p) - radiusOf (r.size));
            best = std::max (best, std::clamp (1.0f - d / arcade::dangerRadius, 0.0f, 1.0f));
        }
        return best * best * (3.0f - 2.0f * best);
    }
    V3 out() const { return { 2.0f * ship.x - 1.0f, 2.0f * ship.y - 1.0f, 2.0f * std::max (danger(), boom) - 1.0f }; }
    AsteroidsScene scene() const
    {
        AsteroidsScene sc;
        sc.ship = ship; sc.heading = heading; sc.shipVisible = deadFor <= 0.0f; sc.shipSafe = safeFor > 0.0f;
        for (auto& r : rocks) if (r.size > 0 && sc.numRocks < maxRocks) sc.rocks[(size_t) sc.numRocks++] = { r.p, radiusOf (r.size), r.id };
        for (auto& s : shots) if (s.life > 0.0f && sc.numShots < maxShots) sc.shots[(size_t) sc.numShots++] = s.p;
        sc.boom = boom; sc.boomAt = boomAt; sc.score = score;
        return sc;
    }
};

// Richtung zur Maus für die Rasterspiele: die größere Strecke zuerst; „blocked“ sagt, wohin es nicht geht
template <typename Blocked>
inline bool steerTowards (int hx, int hy, int tx, int ty, int curDx, int curDy, Blocked blocked, int& outDx, int& outDy)
{
    const int dx = tx - hx, dy = ty - hy;
    if (dx == 0 && dy == 0) return false;
    const int sx = dx > 0 ? 1 : dx < 0 ? -1 : 0, sy = dy > 0 ? 1 : dy < 0 ? -1 : 0;
    const int cand[2][2] = { { std::abs (dx) >= std::abs (dy) ? sx : 0, std::abs (dx) >= std::abs (dy) ? 0 : sy },
                             { std::abs (dx) >= std::abs (dy) ? 0 : sx, std::abs (dx) >= std::abs (dy) ? sy : 0 } };
    for (auto& c : cand)
    {
        if (c[0] == 0 && c[1] == 0) continue;
        if (c[0] == -curDx && c[1] == -curDy && (curDx != 0 || curDy != 0)) continue;   // nicht in sich selbst zurück
        if (blocked (hx + c[0], hy + c[1])) continue;
        outDx = c[0]; outDy = c[1];
        return true;
    }
    return false;
}

// ================================================================= SNAKE – die Schlange biegt zur Maus ab
struct SnakeGame
{
    static constexpr int N = 12;
    static constexpr float stepBeats = 0.5f;      // ein Feld pro Achtel
    std::array<int, snakeMaxBody> body {};        // Zellen (x + y·N), Kopf zuerst
    int len = 3, dx = 1, dy = 0, food = 0, score = 0;
    float acc = 0.0f, deadFor = 0.0f;
    Rng rng;

    bool occupied (int cell, int upTo) const { for (int i = 0; i < upTo; ++i) if (body[(size_t) i] == cell) return true; return false; }
    void placeFood()
    {
        for (int t = 0; t < 400; ++t) { const int c = rng.below (N * N); if (! occupied (c, len)) { food = c; return; } }
    }
    void restart()
    {
        len = 3; dx = 1; dy = 0; acc = 0.0f; deadFor = 0.0f; score = 0;
        for (int i = 0; i < len; ++i) body[(size_t) i] = (N / 2 - i) + (N / 2) * N;
        placeFood();
    }
    void reset (uint32_t seed) { rng.s = seed | 1u; restart(); }
    // target = Zelle unter der Maus. Rückgabe: 0 nichts, 1 Schritt, 2 Futter, 3 aus (Wand oder Schwanz)
    int step (float beats, float seconds, int targetX, int targetY, bool steer)
    {
        if (deadFor > 0.0f) { deadFor -= seconds; if (deadFor <= 0.0f) restart(); return 0; }
        acc += beats;
        int event = 0;
        while (acc >= stepBeats && deadFor <= 0.0f)
        {
            acc -= stepBeats;
            const int hx = body[0] % N, hy = body[0] / N;
            if (steer)
            {
                int ndx = dx, ndy = dy;
                // Wand und eigener Körper gelten als versperrt, damit die Schlange nicht von selbst hineinläuft
                auto blocked = [this] (int x, int y) { return x < 0 || y < 0 || x >= N || y >= N || occupied (x + y * N, len - 1); };
                if (steerTowards (hx, hy, targetX, targetY, dx, dy, blocked, ndx, ndy)) { dx = ndx; dy = ndy; }
                // kleine Hilfe: geht es geradeaus nicht weiter, weicht sie zur Seite aus, wenn dort Platz ist (zur Maus hin zuerst)
                if (blocked (hx + dx, hy + dy))
                {
                    const int sx = -dy, sy = dx;   // quer zur Laufrichtung
                    const bool firstPositive = (targetX - hx) * sx + (targetY - hy) * sy >= 0;
                    for (int k = 0; k < 2; ++k)
                    {
                        const int sign = (k == 0) == firstPositive ? 1 : -1;
                        if (! blocked (hx + sx * sign, hy + sy * sign)) { dx = sx * sign; dy = sy * sign; break; }
                    }
                }
            }
            const int nx = hx + dx, ny = hy + dy;
            if (nx < 0 || ny < 0 || nx >= N || ny >= N || occupied (nx + ny * N, len - 1)) { deadFor = 1.0f; return 3; }
            const bool eat = nx + ny * N == food;
            if (eat && len < snakeMaxBody) ++len;
            for (int i = len - 1; i > 0; --i) body[(size_t) i] = body[(size_t) (i - 1)];
            body[0] = nx + ny * N;
            event = std::max (event, 1);
            if (eat) { ++score; placeFood(); event = 2; }
        }
        return event;
    }
    static float unit (int cell) { return ((float) cell + 0.5f) / (float) N * 2.0f - 1.0f; }
    V3 out() const { return { unit (body[0] % N), unit (body[0] / N), 2.0f * std::min (1.0f, (float) (len - 3) / 20.0f) - 1.0f }; }
    SnakeScene scene() const
    {
        SnakeScene sc; sc.grid = N; sc.len = std::min (len, snakeMaxBody);
        for (int i = 0; i < sc.len; ++i) sc.body[(size_t) i] = { (float) (body[(size_t) i] % N), (float) (body[(size_t) i] / N) };
        sc.food[0] = { (float) (food % N), (float) (food / N) }; sc.numFood = 1;
        sc.dead = deadFor > 0.0f; sc.score = score;
        return sc;
    }
};

// ================================================================= MAZE – das Alien läuft zur Maus, frisst Punkte, zwei Jäger sind hinter ihm her
struct MazeGame
{
    static constexpr int N = arcade::mazeN;
    struct Mover { int x = 0, y = 0, px = 0, py = 0, dx = 0, dy = 0; float acc = 0.0f; };
    Mover player; std::array<Mover, 2> hunter {};
    std::array<bool, N * N> dot {};
    int dotsLeft = 0, score = 0, level = 1;
    float deadFor = 0.0f;
    Rng rng;

    static constexpr float playerBeats = 0.5f;
    float hunterBeats() const { return std::max (0.55f, 0.80f - 0.05f * (float) (level - 1)); }   // Jäger sind langsamer als du, je Level etwas schneller

    void placeActors()
    {
        player = { 5, 8, 5, 8, 0, 0, 0.0f };
        hunter[0] = { 4, 2, 4, 2, 0, 0, 0.0f };
        hunter[1] = { 6, 2, 6, 2, 0, 0, 0.0f };
        deadFor = 0.0f;
    }
    void fillDots()
    {
        dotsLeft = 0;
        for (int r = 0; r < N; ++r) for (int c = 0; c < N; ++c) { const bool d = arcade::mazeOpen (c, r) && ! (c == 5 && r == 8); dot[(size_t) (r * N + c)] = d; if (d) ++dotsLeft; }
    }
    void reset (uint32_t seed) { rng.s = seed | 1u; score = 0; level = 1; fillDots(); placeActors(); }
    // Der kürzeste Weg durch die Gänge zur Maus: erster Schritt dorthin (steht die Maus auf einer Wand, gilt der nächste Gang).
    // Das Labyrinth hat nur 121 Felder – die Suche läuft bei jedem Schritt neu, ohne Speicher anzufordern.
    static void pathStep (int px, int py, int tx, int ty, int& dx, int& dy)
    {
        tx = std::clamp (tx, 0, N - 1); ty = std::clamp (ty, 0, N - 1);
        if (! arcade::mazeOpen (tx, ty))
        {
            int best = 1 << 20, bx = px, by = py;
            for (int r = 0; r < N; ++r) for (int c = 0; c < N; ++c)
                if (arcade::mazeOpen (c, r)) { const int d = (c - tx) * (c - tx) + (r - ty) * (r - ty); if (d < best) { best = d; bx = c; by = r; } }
            tx = bx; ty = by;
        }
        if (px == tx && py == ty) { dx = 0; dy = 0; return; }
        std::array<int, N * N> dist; dist.fill (-1);
        std::array<int, N * N> queue {}; int head = 0, tail = 0;
        dist[(size_t) (ty * N + tx)] = 0; queue[(size_t) tail++] = ty * N + tx;
        static const int dirs[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
        while (head < tail)
        {
            const int k = queue[(size_t) head++], c = k % N, r = k / N;
            for (auto& d : dirs)
            {
                const int nc = c + d[0], nr = r + d[1];
                if (! arcade::mazeOpen (nc, nr) || dist[(size_t) (nr * N + nc)] >= 0) continue;
                dist[(size_t) (nr * N + nc)] = dist[(size_t) k] + 1; queue[(size_t) tail++] = nr * N + nc;
            }
        }
        int best = 1 << 20;
        for (auto& d : dirs)
        {
            const int nc = px + d[0], nr = py + d[1];
            if (! arcade::mazeOpen (nc, nr)) continue;
            const int v = dist[(size_t) (nr * N + nc)];
            if (v >= 0 && v < best) { best = v; dx = d[0]; dy = d[1]; }
        }
    }
    static void move (Mover& m) { m.px = m.x; m.py = m.y; if (arcade::mazeOpen (m.x + m.dx, m.y + m.dy)) { m.x += m.dx; m.y += m.dy; } else { m.dx = 0; m.dy = 0; } }
    bool caught() const
    {
        for (auto& h : hunter)
            if ((h.x == player.x && h.y == player.y) || (h.x == player.px && h.y == player.py && h.px == player.x && h.py == player.y)) return true;
        return false;
    }
    // target = Zelle unter der Maus (Spalte, Zeile). Rückgabe: 0 nichts, 1 Punkt gefressen, 2 erwischt, 3 Labyrinth leer (nächstes Level)
    int step (float beats, float seconds, int targetCol, int targetRow, bool steer)
    {
        if (deadFor > 0.0f) { deadFor -= seconds; if (deadFor <= 0.0f) placeActors(); return 0; }
        int event = 0;
        player.acc += beats;
        while (player.acc >= playerBeats)
        {
            player.acc -= playerBeats;
            if (steer) pathStep (player.x, player.y, targetCol, targetRow, player.dx, player.dy);
            move (player);
            auto& d = dot[(size_t) (player.y * N + player.x)];
            if (d) { d = false; --dotsLeft; score += 10; event = std::max (event, 1); }
            if (caught()) { deadFor = 1.2f; return 2; }
        }
        const float hb = hunterBeats();
        for (int i = 0; i < 2; ++i)
        {
            auto& h = hunter[(size_t) i];
            h.acc += beats;
            while (h.acc >= hb)
            {
                h.acc -= hb;
                // Jäger 1 läuft direkt auf dich zu, Jäger 2 zielt ein Stück vor dich; nie umdrehen, außer es geht nicht anders
                int tx = player.x, ty = player.y;
                if (i == 1) { tx += player.dx * 3; ty += player.dy * 3; }
                static const int dirs[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
                int best = -1, bestD = 1 << 20;
                const bool wander = rng.next() < 0.18f;
                for (int k = 0; k < 4; ++k)
                {
                    if (dirs[k][0] == -h.dx && dirs[k][1] == -h.dy && (h.dx != 0 || h.dy != 0)) continue;
                    const int nx = h.x + dirs[k][0], ny = h.y + dirs[k][1];
                    if (! arcade::mazeOpen (nx, ny)) continue;
                    const int dd = wander ? rng.below (100) : std::abs (nx - tx) + std::abs (ny - ty);
                    if (dd < bestD) { bestD = dd; best = k; }
                }
                if (best < 0) { h.dx = -h.dx; h.dy = -h.dy; } else { h.dx = dirs[best][0]; h.dy = dirs[best][1]; }
                move (h);
                if (caught()) { deadFor = 1.2f; return 2; }
            }
        }
        if (dotsLeft <= 0) { ++level; score += 200; fillDots(); placeActors(); return 3; }
        return event;
    }
    static V2 shown (const Mover& m, float stepBeats)
    {
        const float t = std::clamp (m.acc / stepBeats, 0.0f, 1.0f);
        return { (float) m.px + (float) (m.x - m.px) * t, (float) m.py + (float) (m.y - m.py) * t };
    }
    float danger() const
    {
        const V2 p = shown (player, playerBeats);
        float best = 0.0f;
        for (auto& h : hunter)
        {
            const V2 q = shown (h, hunterBeats());
            best = std::max (best, std::clamp (1.0f - (std::abs (p.x - q.x) + std::abs (p.y - q.y)) / 7.0f, 0.0f, 1.0f));
        }
        return best;
    }
    V3 out() const
    {
        const V2 p = shown (player, playerBeats);
        return { arcade::mazeUnitX (p.x), arcade::mazeUnitY (p.y), 2.0f * danger() - 1.0f };
    }
    MazeScene scene() const
    {
        MazeScene sc;
        sc.player = shown (player, playerBeats);
        if (player.dx != 0 || player.dy != 0) sc.playerDir = { (float) player.dx, (float) player.dy };
        for (int i = 0; i < 2; ++i) sc.hunter[(size_t) i] = shown (hunter[(size_t) i], hunterBeats());
        sc.dot = dot; sc.dead = deadFor > 0.0f; sc.score = score; sc.level = level;
        return sc;
    }
};

// ================================================================= Szenen der Automatik (aus den reinen Funktionen in XyzArcade.h)
inline PongScene autoPong (float shape, double ph)
{
    PongScene sc;
    const auto b = arcade::pong (shape, ph);
    sc.ball = { b.x, b.y };
    sc.padL = std::clamp (arcade::pongPaddleY (shape, ph, 0), -0.8f, 0.8f); sc.padR = std::clamp (arcade::pongPaddleY (shape, ph, 1), -0.8f, 0.8f);
    const int hits = arcade::pongHitsSoFar (shape, ph);
    const float flash = (float) std::exp (-6.0 * arcade::fracD ((double) arcade::pongHitsPerRound (shape) * ph));
    ((hits - 1) % 2 == 0 ? sc.flashL : sc.flashR) = flash;
    sc.scoreL = (hits + 1) / 2; sc.scoreR = hits / 2;
    return sc;
}
inline AsteroidsScene autoAsteroids (float shape, double ph)
{
    AsteroidsScene sc;
    sc.ship = arcade::shipPos (shape, ph); sc.heading = arcade::shipHeading (shape, ph);
    for (int i = 0; i < arcade::numRocks; ++i) { const auto r = arcade::rock (shape, i, ph); sc.rocks[(size_t) sc.numRocks++] = { r.p, r.radius, 900u + (uint32_t) i }; }
    return sc;
}
inline SnakeScene autoSnake (float shape, double ph)
{
    SnakeScene sc; sc.grid = arcade::grid;
    const auto& rt = arcade::snakeRoute (shape);
    const float head = (float) (arcade::fracD (ph) * (double) rt.total), len = arcade::snakeLength (rt, ph);
    for (float d = 0.0f; d <= len && sc.len < snakeMaxBody; d += 0.25f) sc.body[(size_t) sc.len++] = arcade::snakeAt (rt, head - d);
    for (int k = arcade::snakeEaten (rt, ph); k < rt.foods; ++k) sc.food[(size_t) sc.numFood++] = rt.food[(size_t) k];
    sc.score = arcade::snakeEaten (rt, ph);
    return sc;
}
inline MazeScene autoMaze (float shape, double ph)
{
    MazeScene sc;
    const float dist = arcade::mazeDistance (shape, ph), total = arcade::mazeRouteLength();
    const float dir = (arcade::shapeIndex (shape) % 2) == 0 ? 1.0f : -1.0f;
    sc.player = arcade::mazeAt (dist);
    const V2 ahead = arcade::mazeAt (dist + dir * 0.2f);
    sc.playerDir = { ahead.x - sc.player.x, ahead.y - sc.player.y };
    sc.hunter[0] = arcade::mazeAt (dist - dir * 4.0f);       // ein Jäger im Nacken, einer auf der anderen Seite
    sc.hunter[1] = arcade::mazeAt (dist + dir * total * 0.5f);
    for (int r = 0; r < arcade::mazeN; ++r) for (int c = 0; c < arcade::mazeN; ++c) sc.dot[(size_t) (r * arcade::mazeN + c)] = arcade::mazeOpen (c, r);
    // was die Figur in dieser Runde schon abgelaufen hat, ist gefressen
    const float run = (float) (arcade::fracD (ph) * (double) total);
    for (float d = 0.0f; d <= run; d += 0.5f)
    {
        const V2 q = arcade::mazeAt (dist - dir * d);
        sc.dot[(size_t) ((int) std::lround (q.y) * arcade::mazeN + (int) std::lround (q.x))] = false;
    }
    sc.score = (int) (run * 10.0f);
    return sc;
}
}
