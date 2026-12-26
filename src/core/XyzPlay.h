#pragma once
// 26.12.2026 (nachts): ARCADE SELBER SPIELEN, zweite Fassung – vier richtige Spiele mit der Maus. Reines C++ ohne JUCE.
// Neu gegenüber der ersten Fassung: weiche Bewegung zwischen den Feldern, Leben, Level, Bonus, Power-Phase, Spielende.
// Die Automatik (core/XyzArcade.h) bleibt eine reine Funktion der Song-Position. Hier läuft ein Spiel mit Zustand, das dem
// Fenster des Plugins gehört. Das Tempo der Schritte ist immer eine Notenlänge (stepFor), aber nie zu schnell zum Spielen.
// Jedes Spiel liefert eine Szene zum Zeichnen, X, Y, Z in -1..1 (out) und Ereignisse für Funken und Punkte (fx).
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

// Länge eines Schritts in Vierteln: die kürzeste gerade oder triolische Note, die höchstens maxPerSecond Schritte ergibt
inline float stepFor (float beatsPerSecond, float maxPerSecond)
{
    for (float b : { 0.25f, 1.0f / 3.0f, 0.5f, 2.0f / 3.0f }) if (beatsPerSecond / b <= maxPerSecond) return b;
    return 1.0f;
}

// ---------------------------------------------------------------- Ereignisse eines Zeitschritts (Ort in -1..1, Y nach oben)
enum class Ev { None, Eat, Bonus, Power, Kill, Bounce, Point, Lost, Hurt, Level, ExtraLife, Over };
struct Fx { Ev type = Ev::None; V2 at; int points = 0; };
struct FxList
{
    std::array<Fx, 24> e {}; int n = 0;
    void clear() { n = 0; }
    void add (Ev t, V2 at, int points = 0) { if (n < (int) e.size()) e[(size_t) n++] = { t, at, points }; }
    bool has (Ev t) const { for (int i = 0; i < n; ++i) if (e[(size_t) i].type == t) return true; return false; }
};

// ---------------------------------------------------------------- Szenen (was gezeichnet wird)
struct PongScene { V2 ball, vel; float padL = 0.0f, padR = 0.0f, flashL = 0.0f, flashR = 0.0f; int scoreL = 0, scoreR = 0; bool ballVisible = true; };

constexpr int maxRocks = 32, maxShots = 10;
struct RockView { V2 p; float radius = 0.05f; uint32_t id = 0; };
struct AsteroidsScene
{
    V2 ship { 0.5f, 0.5f }; float heading = 0.0f, thrust = 0.0f; bool shipVisible = true, shipSafe = false;
    std::array<RockView, maxRocks> rocks {}; int numRocks = 0;
    struct ShotView { V2 p, v; };
    std::array<ShotView, maxShots> shots {}; int numShots = 0;
    bool ufoOn = false; V2 ufo;
    int score = 0, lives = 0, wave = 1;
};

constexpr int snakeMaxBody = 120, snakeMaxPoints = 160;
struct SnakeScene
{
    int grid = 16;
    std::array<V2, snakeMaxPoints> pt {}; int n = 0;      // Linienzug in Zellen, Kopf zuerst (weich zwischen den Feldern)
    V2 dir { 1.0f, 0.0f };
    std::array<V2, arcade::maxFood> food {}; int numFood = 0;
    bool bonusOn = false; V2 bonus; float bonusLeft = 0.0f;
    bool dead = false; float deadT = 0.0f; int score = 0, lives = 0, level = 1;
};

constexpr int numHunters = 3, numOrbs = 4;
struct MazeScene
{
    enum State { Hunt = 0, Scared, Eyes };
    int map = 0;
    V2 player; V2 playerDir { 1.0f, 0.0f };
    struct HunterView { V2 p, dir; int state = Hunt; };
    std::array<HunterView, numHunters> hunter {};
    std::array<bool, arcade::mazeN * arcade::mazeN> dot {};
    std::array<bool, numOrbs> orb {};
    float power = 0.0f;                                   // 0 = aus, 1 = gerade eingesammelt
    bool dead = false; float deadT = 0.0f; int score = 0, level = 1, lives = 0;
};
// Die vier Kraftkugeln liegen in jedem Labyrinth an denselben Stellen (Außengang, immer frei)
inline V2 orbCell (int i) { return { (i & 1) ? (float) (arcade::mazeN - 1) : 0.0f, (i & 2) ? (float) (arcade::mazeN - 3) : 2.0f }; }

// ================================================================= PONG – du spielst den linken Schläger, bis 7
struct PongGame
{
    static constexpr float half = 0.21f;          // halbe Schlägerhöhe (Feld -1..1)
    static constexpr int winAt = 7;
    V2 ball, vel { -1.0f, 0.3f };                 // vel.x ist immer ±1: jeder Weg von Schläger zu Schläger dauert gleich viele Schläge
    float padL = 0.0f, padR = 0.0f, accent = 0.0f, pauseBeats = 1.0f, flashL = 0.0f, flashR = 0.0f, aim = 0.0f;
    int scoreL = 0, scoreR = 0, rally = 0;
    bool over = false;
    Rng rng; FxList fx;

    void serve (int dir)
    {
        ball = {};
        vel = { (float) dir, (rng.next() * 0.9f - 0.45f) };
        rally = 0; pauseBeats = 1.0f;
    }
    void reset (uint32_t seed) { *this = {}; rng.s = seed * 2u + 1u; serve (-1); }
    // Schläge pro Weg: am Anfang gemütlich, mit jedem langen Ballwechsel eine Stufe schneller – immer ganze Schläge, damit Treffer im Takt bleiben
    float crossingBeats (float beatsPerSecond) const
    {
        const float minSeconds = std::max (0.55f, 1.15f - 0.045f * (float) rally);
        for (float b : { 1.0f, 2.0f, 3.0f, 4.0f }) if (b / beatsPerSecond >= minSeconds) return b;
        return 5.0f;
    }
    void step (float beats, float seconds, float playerY)
    {
        fx.clear();
        if (over || seconds <= 0.0f || beats <= 0.0f) return;
        accent *= std::exp (-seconds / 0.22f);
        flashL *= std::exp (-seconds / 0.15f); flashR *= std::exp (-seconds / 0.15f);
        padL = std::clamp (playerY, -1.0f + half, 1.0f - half);
        const float dist = 2.0f * beats / crossingBeats (beats / seconds);
        // Computer: läuft dem Ball nach, aber nur so schnell er kann; wird mit jedem deiner Punkte etwas besser
        const float want = vel.x > 0.0f && pauseBeats <= 0.0f ? ball.y + aim * half : 0.0f;
        const float maxMove = dist * (0.40f + 0.055f * (float) scoreL);
        padR = std::clamp (padR + std::clamp (want - padR, -maxMove, maxMove), -1.0f + half, 1.0f - half);
        if (pauseBeats > 0.0f) { pauseBeats -= beats; return; }
        const int sub = std::max (1, (int) std::ceil (dist / 0.02f));
        const float h = dist / (float) sub;
        for (int k = 0; k < sub; ++k)
        {
            ball.x += vel.x * h; ball.y += vel.y * h;
            if (ball.y > 1.0f)  { ball.y = 2.0f - ball.y;  vel.y = -std::abs (vel.y); fx.add (Ev::Bounce, { ball.x, 1.0f }); }
            if (ball.y < -1.0f) { ball.y = -2.0f - ball.y; vel.y = std::abs (vel.y);  fx.add (Ev::Bounce, { ball.x, -1.0f }); }
            for (int side = 0; side < 2; ++side)
            {
                const bool left = side == 0;
                if (left ? (ball.x > -1.0f || vel.x >= 0.0f) : (ball.x < 1.0f || vel.x <= 0.0f)) continue;
                const float pad = left ? padL : padR;
                if (std::abs (ball.y - pad) <= half + 0.05f)
                {
                    const float off = std::clamp ((ball.y - pad) / half, -1.0f, 1.0f);   // je weiter außen, desto steiler
                    vel = { left ? 1.0f : -1.0f, off * 1.15f + 0.12f * (rng.next() - 0.5f) };
                    ball.x = left ? -1.0f : 1.0f;
                    ++rally; accent = 1.0f; (left ? flashL : flashR) = 1.0f;
                    if (left) aim = rng.next() * 1.4f - 0.7f;                            // womit der Computer den nächsten Ball treffen will
                    fx.add (Ev::Eat, ball);
                }
                else
                {
                    fx.add (left ? Ev::Lost : Ev::Point, ball, 1);
                    if (left) ++scoreR; else ++scoreL;
                    accent = 0.0f;
                    if (scoreL >= winAt || scoreR >= winAt) { over = true; fx.add (Ev::Over, {}); return; }
                    serve (left ? -1 : 1);   // der Ball kommt wieder zu dem, der ihn verloren hat
                    return;
                }
            }
        }
    }
    V3 out() const { return { std::clamp (ball.x, -1.0f, 1.0f), std::clamp (ball.y, -1.0f, 1.0f), 2.0f * accent - 1.0f }; }
    PongScene scene() const { return { ball, vel, padL, padR, flashL, flashR, scoreL, scoreR, ! over }; }
};

// ================================================================= ASTEROIDS – das Schiff dreht sich zur Maus und fliegt hin, Taste halten = Feuer
struct AsteroidsGame
{
    struct Rock { V2 p, v; int size = 0; uint32_t id = 0; };     // size 0 = frei, 3 groß, 2 mittel, 1 klein
    struct Shot { V2 p, v; float life = 0.0f; };
    std::array<Rock, maxRocks> rocks {};
    std::array<Shot, maxShots> shots {};
    V2 ship { 0.5f, 0.5f }, vel, ufo, ufoVel;
    float heading = 1.5708f, boom = 0.0f, deadFor = 0.0f, safeFor = 2.0f, reload = 0.0f, thrust = 0.0f, ufoIn = 14.0f;
    int score = 0, wave = 0, lives = 3, extraAt = 3000;
    bool over = false, ufoOn = false;
    uint32_t nextId = 1;
    Rng rng; FxList fx;

    static float radiusOf (int size) { return size >= 3 ? 0.085f : size == 2 ? 0.055f : 0.032f; }
    static V2 unit (V2 p) { return { 2.0f * p.x - 1.0f, 2.0f * p.y - 1.0f }; }
    int rocksAlive() const { int n = 0; for (auto& r : rocks) if (r.size > 0) ++n; return n; }
    void addRock (V2 p, V2 v, int size) { for (auto& r : rocks) if (r.size == 0) { r = { p, v, size, nextId++ }; return; } }
    void newWave()
    {
        const int n = std::min (7, 3 + wave);
        for (int i = 0; i < n; ++i)
        {
            V2 p;
            for (int t = 0; t < 60; ++t) { p = { rng.next(), rng.next() }; if (arcade::wrapDist (p, ship) > 0.34f) break; }
            const float a = rng.next() * 6.2831853f, sp = (0.06f + 0.06f * rng.next()) * std::min (2.0f, 1.0f + 0.12f * (float) wave);
            addRock (p, { std::cos (a) * sp, std::sin (a) * sp }, 3);
        }
        ++wave;
    }
    void reset (uint32_t seed) { *this = {}; rng.s = seed * 2u + 1u; newWave(); }
    void addScore (int pts, V2 at, Ev type)
    {
        score += pts; fx.add (type, unit (at), pts);
        if (score >= extraAt) { extraAt += 3000; if (lives < 5) { ++lives; fx.add (Ev::ExtraLife, unit (ship)); } }
    }
    bool fire (float reloadSeconds = 0.12f)
    {
        if (deadFor > 0.0f || over || reload > 0.0f) return false;
        for (auto& s : shots)
            if (s.life <= 0.0f)
            {
                const float c = std::cos (heading), n = std::sin (heading);
                s = { { ship.x + c * 0.035f, ship.y + n * 0.035f }, { c * 1.35f + vel.x * 0.5f, n * 1.35f + vel.y * 0.5f }, 0.62f };
                reload = reloadSeconds;
                return true;
            }
        return false;
    }
    void destroy (Rock& r)
    {
        const int size = r.size; const V2 p = r.p, v = r.v;
        r.size = 0; boom = 1.0f;
        addScore (size == 3 ? 20 : size == 2 ? 50 : 100, p, Ev::Kill);
        if (size > 1)
        {
            const float sp = std::min (0.34f, std::sqrt (v.x * v.x + v.y * v.y) * 1.3f + 0.03f), a = std::atan2 (v.y, v.x);
            addRock (p, { std::cos (a + 0.9f) * sp, std::sin (a + 0.9f) * sp }, size - 1);
            addRock (p, { std::cos (a - 0.9f) * sp, std::sin (a - 0.9f) * sp }, size - 1);
        }
    }
    void hurt()
    {
        fx.add (Ev::Hurt, unit (ship));
        --lives; deadFor = 1.3f; boom = 1.0f; vel = {}; thrust = 0.0f;
        if (lives <= 0) { over = true; fx.add (Ev::Over, {}); }
    }
    void step (float beats, float seconds, V2 target, bool steer, bool trigger)
    {
        fx.clear();
        if (over || seconds <= 0.0f) return;
        boom *= std::exp (-seconds / 0.30f);
        const float rapid = stepFor (std::max (0.5f, beats / seconds), 8.0f) * seconds / std::max (1.0e-6f, beats);   // Dauerfeuer im Raster des Songs
        const int sub = std::max (1, (int) std::ceil (seconds / (1.0f / 120.0f)));
        const float h = seconds / (float) sub;
        for (int k = 0; k < sub; ++k)
        {
            reload = std::max (0.0f, reload - h);
            if (deadFor > 0.0f)
            {
                deadFor -= h;
                if (deadFor <= 0.0f) { ship = { 0.5f, 0.5f }; vel = {}; safeFor = 2.5f; }
            }
            else
            {
                safeFor = std::max (0.0f, safeFor - h);
                float dx = target.x - ship.x, dy = target.y - ship.y;
                const float d = std::sqrt (dx * dx + dy * dy);
                float want = 0.0f;
                if (steer && d > 0.012f)
                {
                    // Nase zur Maus (schnell, aber nicht sofort); fliegen erst, wenn die Maus weiter weg ist – so kann man im Stand zielen
                    float turn = std::atan2 (dy, dx) - heading;
                    while (turn > 3.14159265f) turn -= 6.2831853f;
                    while (turn < -3.14159265f) turn += 6.2831853f;
                    heading += turn * (1.0f - std::exp (-16.0f * h));
                    if (d > 0.10f) want = std::min (0.80f, (d - 0.10f) * 3.4f);
                }
                const float a = 1.0f - std::exp (-(want > 0.0f ? 4.5f : 2.2f) * h);
                vel.x += ((d > 0.0f ? dx / d : 0.0f) * want - vel.x) * a; vel.y += ((d > 0.0f ? dy / d : 0.0f) * want - vel.y) * a;
                thrust += (std::min (1.0f, want * 2.0f) - thrust) * (1.0f - std::exp (-10.0f * h));
                ship.x = std::clamp (ship.x + vel.x * h, 0.02f, 0.98f); ship.y = std::clamp (ship.y + vel.y * h, 0.02f, 0.98f);
                if (trigger) fire (rapid);
            }
            for (auto& r : rocks)
                if (r.size > 0) { r.p.x = (float) arcade::fracD ((double) (r.p.x + r.v.x * h)); r.p.y = (float) arcade::fracD ((double) (r.p.y + r.v.y * h)); }
            // Besucher: ab der zweiten Welle fliegt ab und zu eine Untertasse durch – 500 Punkte
            if (ufoOn) { ufo.x += ufoVel.x * h; ufo.y = 0.5f + ufoVel.y + 0.10f * std::sin (ufo.x * 14.0f); if (ufo.x < -0.06f || ufo.x > 1.06f) { ufoOn = false; ufoIn = 12.0f + 8.0f * rng.next(); } }
            else if (wave >= 2 && (ufoIn -= h) <= 0.0f)
            {
                const bool fromLeft = rng.next() < 0.5f;
                ufoOn = true; ufo = { fromLeft ? -0.05f : 1.05f, 0.5f }; ufoVel = { fromLeft ? 0.16f : -0.16f, 0.6f * rng.next() - 0.3f };
            }
            for (auto& s : shots)
            {
                if (s.life <= 0.0f) continue;
                s.life -= h;
                s.p.x = (float) arcade::fracD ((double) (s.p.x + s.v.x * h)); s.p.y = (float) arcade::fracD ((double) (s.p.y + s.v.y * h));
                if (ufoOn && std::hypot (s.p.x - ufo.x, s.p.y - ufo.y) < 0.045f) { s.life = 0.0f; ufoOn = false; ufoIn = 16.0f; boom = 1.0f; addScore (500, ufo, Ev::Bonus); continue; }
                for (auto& r : rocks)
                    if (r.size > 0 && arcade::wrapDist (s.p, r.p) <= radiusOf (r.size) + 0.006f) { s.life = 0.0f; destroy (r); break; }
            }
            if (deadFor <= 0.0f && safeFor <= 0.0f)
            {
                bool hit = ufoOn && std::hypot (ship.x - ufo.x, ship.y - ufo.y) < 0.05f;
                for (auto& r : rocks) hit = hit || (r.size > 0 && arcade::wrapDist (ship, r.p) < radiusOf (r.size) * 0.86f + 0.016f);
                if (hit) { hurt(); if (over) return; }
            }
        }
        if (rocksAlive() == 0) { newWave(); safeFor = std::max (safeFor, 1.0f); fx.add (Ev::Level, {}, wave); }
    }
    float danger() const
    {
        float best = 0.0f;
        for (auto& r : rocks)
            if (r.size > 0) best = std::max (best, std::clamp (1.0f - std::max (0.0f, arcade::wrapDist (ship, r.p) - radiusOf (r.size)) / arcade::dangerRadius, 0.0f, 1.0f));
        return best * best * (3.0f - 2.0f * best);
    }
    V3 out() const { return { 2.0f * ship.x - 1.0f, 2.0f * ship.y - 1.0f, 2.0f * std::max (danger(), boom) - 1.0f }; }
    AsteroidsScene scene() const
    {
        AsteroidsScene sc;
        sc.ship = ship; sc.heading = heading; sc.thrust = thrust; sc.shipVisible = deadFor <= 0.0f && ! over; sc.shipSafe = safeFor > 0.0f;
        for (auto& r : rocks) if (r.size > 0) sc.rocks[(size_t) sc.numRocks++] = { r.p, radiusOf (r.size), r.id };
        for (auto& s : shots) if (s.life > 0.0f) sc.shots[(size_t) sc.numShots++] = { s.p, s.v };
        sc.ufoOn = ufoOn; sc.ufo = ufo; sc.score = score; sc.lives = lives; sc.wave = wave;
        return sc;
    }
};

// ================================================================= SNAKE – die Schlange biegt zur Maus ab
struct SnakeGame
{
    static constexpr int N = 16, startLen = 5;
    std::array<int, snakeMaxBody> body {};        // Zellen (x + y·N), Kopf zuerst; der Kopf ist unterwegs von body[1] nach body[0]
    int len = startLen, prevTail = 0, dx = 1, dy = 0, food = 0, bonus = -1, grow = 0;
    int score = 0, eaten = 0, lives = 3;
    float acc = 0.0f, stepBeats = 0.5f, deadFor = 0.0f, bonusBeats = 0.0f;
    bool over = false;
    Rng rng; FxList fx;
    static constexpr float bonusTime = 20.0f;     // Schläge, die der Bonus liegen bleibt

    int level() const { return 1 + eaten / 6; }
    static float unit (float cell) { return (cell + 0.5f) / (float) N * 2.0f - 1.0f; }
    static V2 unitOf (int cell) { return { unit ((float) (cell % N)), unit ((float) (cell / N)) }; }
    bool occupied (int cell, int upTo) const { for (int i = 0; i < upTo; ++i) if (body[(size_t) i] == cell) return true; return false; }
    int freeCell()
    {
        for (int t = 0; t < 600; ++t)
        {
            const int c = rng.below (N * N), x = c % N, y = c / N;
            if (t < 300 && (x == 0 || y == 0 || x == N - 1 || y == N - 1)) continue;   // lieber nicht direkt am Rand
            if (! occupied (c, len) && c != food && c != bonus) return c;
        }
        return 0;
    }
    void spawn()
    {
        len = startLen; grow = 0; dx = 1; dy = 0; acc = 0.0f; deadFor = 0.0f; bonus = -1;
        for (int i = 0; i < len; ++i) body[(size_t) i] = (N / 2 - i) + (N / 2) * N;
        prevTail = body[(size_t) (len - 1)] - 1;
        if (occupied (food, len)) food = freeCell();
    }
    void reset (uint32_t seed) { *this = {}; rng.s = seed * 2u + 1u; food = -1; spawn(); food = freeCell(); }
    bool blocked (int x, int y) const { return x < 0 || y < 0 || x >= N || y >= N || occupied (x + y * N, len - 1); }
    // Richtung zur Maus. Umgebogen wird erst, wenn die Maus deutlich seitlich liegt (über 58 Grad) – sonst liefe sie im Zickzack.
    void steerTo (float tx, float ty)
    {
        const float vx = tx - (float) (body[0] % N), vy = ty - (float) (body[0] / N);
        if (std::abs (vx) < 0.6f && std::abs (vy) < 0.6f) return;
        const float ahead = vx * (float) dx + vy * (float) dy, side = vx * (float) -dy + vy * (float) dx;
        if (ahead > 0.0f && std::abs (side) <= 1.6f * ahead) return;
        if (std::abs (side) < 0.6f && ahead > -0.6f) return;
        int s = side >= 0.0f ? 1 : -1;
        if (std::abs (side) < 0.6f && blocked (body[0] % N - dy * s, body[0] / N + dx * s)) s = -s;   // Maus genau hinter dem Kopf: zur freien Seite
        const int nx = -dy * s, ny = dx * s;
        if (! blocked (body[0] % N + nx, body[0] / N + ny)) { dx = nx; dy = ny; }
    }
    // Hilfe: geht es geradeaus nicht weiter, weicht sie zur Seite aus, wo mehr Platz ist
    int room (int x, int y, int rx, int ry) const { int n = 0; while (! blocked (x + rx * (n + 1), y + ry * (n + 1))) ++n; return n; }
    void avoid()
    {
        const int hx = body[0] % N, hy = body[0] / N;
        if (! blocked (hx + dx, hy + dy)) return;
        const int a = room (hx, hy, -dy, dx), b = room (hx, hy, dy, -dx);
        if (a == 0 && b == 0) return;
        const int nx = a >= b ? -dy : dy, ny = a >= b ? dx : -dx;
        dx = nx; dy = ny;
    }
    void eatAt (Ev type, int pts, int more) { score += pts; grow += more; fx.add (type, unitOf (body[0]), pts); }
    void step (float beats, float seconds, V2 mouse, bool steer)
    {
        fx.clear();
        if (over || seconds <= 0.0f || beats <= 0.0f) return;
        if (deadFor > 0.0f)
        {
            deadFor -= seconds;
            if (deadFor <= 0.0f) { if (lives <= 0) { over = true; deadFor = 0.0001f; fx.add (Ev::Over, {}); } else spawn(); }
            return;
        }
        if (bonus >= 0 && (bonusBeats -= beats) <= 0.0f) bonus = -1;
        const float tx = (mouse.x + 1.0f) * 0.5f * (float) N - 0.5f, ty = (mouse.y + 1.0f) * 0.5f * (float) N - 0.5f;
        acc += beats / stepBeats;
        while (acc >= 1.0f)
        {
            acc -= 1.0f;
            // angekommen: liegt hier etwas?
            if (body[0] == food)
            {
                eatAt (Ev::Eat, 100, 1); ++eaten;
                if (eaten % 6 == 0) { fx.add (Ev::Level, {}, level()); if (lives < 5 && eaten % 18 == 0) { ++lives; fx.add (Ev::ExtraLife, unitOf (body[0])); } }
                food = freeCell();
                if (eaten % 4 == 0) { bonus = freeCell(); bonusBeats = bonusTime; }
            }
            if (body[0] == bonus) { eatAt (Ev::Bonus, 500, 0); bonus = -1; }
            // nächstes Feld
            stepBeats = stepFor (beats / seconds, std::min (10.5f, 6.1f + 0.45f * (float) (level() - 1)));
            if (steer) { steerTo (tx, ty); avoid(); }
            const int nx = body[0] % N + dx, ny = body[0] / N + dy;
            if (blocked (nx, ny)) { acc = 1.0f; --lives; deadFor = 1.1f; fx.add (Ev::Hurt, unitOf (body[0])); return; }
            prevTail = body[(size_t) (len - 1)];
            if (grow > 0 && len < snakeMaxBody) { ++len; --grow; }
            for (int i = len - 1; i > 0; --i) body[(size_t) i] = body[(size_t) (i - 1)];
            body[0] = nx + ny * N;
        }
    }
    static V2 mix (int a, int b, float t) { return { (float) (a % N) + ((float) (b % N) - (float) (a % N)) * t, (float) (a / N) + ((float) (b / N) - (float) (a / N)) * t }; }
    V2 head() const { return mix (body[1], body[0], std::clamp (acc, 0.0f, 1.0f)); }
    V3 out() const { const auto h = head(); return { unit (h.x), unit (h.y), 2.0f * std::min (1.0f, (float) (len - startLen) / 24.0f) - 1.0f }; }
    SnakeScene scene() const
    {
        SnakeScene sc; sc.grid = N;
        sc.pt[(size_t) sc.n++] = head();
        for (int i = 1; i < len; ++i) sc.pt[(size_t) sc.n++] = { (float) (body[(size_t) i] % N), (float) (body[(size_t) i] / N) };
        sc.pt[(size_t) sc.n++] = mix (prevTail, body[(size_t) (len - 1)], std::clamp (acc, 0.0f, 1.0f));
        sc.dir = { (float) (body[0] % N - body[1] % N), (float) (body[0] / N - body[1] / N) };
        sc.food[0] = { (float) (food % N), (float) (food / N) }; sc.numFood = 1;
        sc.bonusOn = bonus >= 0; if (sc.bonusOn) { sc.bonus = { (float) (bonus % N), (float) (bonus / N) }; sc.bonusLeft = std::clamp (bonusBeats / bonusTime, 0.0f, 1.0f); }
        sc.dead = deadFor > 0.0f; sc.deadT = sc.dead ? std::clamp (1.0f - deadFor / 1.1f, 0.0f, 1.0f) : 0.0f;
        sc.score = score; sc.lives = lives; sc.level = level();
        return sc;
    }
};

// ================================================================= MAZE – das Alien läuft zur Maus, frisst Punkte, drei Jäger sind hinter ihm her
struct MazeGame
{
    static constexpr int N = arcade::mazeN;
    struct Mover
    {
        int x = 0, y = 0, px = 0, py = 0; float t = 1.0f;          // unterwegs von (px, py) nach (x, y), t = 0..1
        bool moving() const { return t < 1.0f; }
        V2 pos() const { const float k = std::clamp (t, 0.0f, 1.0f); return { (float) px + (float) (x - px) * k, (float) py + (float) (y - py) * k }; }
        void go (int dx, int dy) { px = x; py = y; x += dx; y += dy; }
        void place (int cx, int cy) { x = px = cx; y = py = cy; t = 1.0f; }
    };
    struct Hunter { Mover m; int state = MazeScene::Hunt; float wait = 0.0f; };
    Mover player; V2 playerDir { 1.0f, 0.0f };
    std::array<Hunter, numHunters> hunter {};
    std::array<bool, N * N> dot {};
    std::array<bool, numOrbs> orb {};
    int dotsLeft = 0, score = 0, level = 1, lives = 3, chain = 0, extraAt = 5000;
    float deadFor = 0.0f, powerBeats = 0.0f, clock = 0.0f, readyFor = 0.0f;
    bool over = false;
    Rng rng; FxList fx;

    int map() const { return (level - 1) % arcade::numMazes; }
    bool open (int c, int r) const { return arcade::mazeOpen (c, r, map()); }
    float powerTime() const { return std::max (9.0f, 17.0f - (float) level); }          // Dauer der Power-Phase in Schlägen
    static V2 unitOf (V2 c) { return { arcade::mazeUnitX (c.x), arcade::mazeUnitY (c.y) }; }

    void placeActors()
    {
        player.place (7, 10); playerDir = { 1.0f, 0.0f };
        for (int i = 0; i < numHunters; ++i) { hunter[(size_t) i] = {}; hunter[(size_t) i].m.place (6 + i, 6); hunter[(size_t) i].wait = 0.8f + 2.6f * (float) i; }
        if (! open (7, 6)) hunter[1].m.place (6, 6);
        deadFor = 0.0f; powerBeats = 0.0f; clock = 0.0f; readyFor = 0.7f; chain = 0;
    }
    void fillDots()
    {
        dotsLeft = 0; orb.fill (true);
        for (int r = 0; r < N; ++r)
            for (int c = 0; c < N; ++c)
            {
                bool d = open (c, r) && ! (c == 7 && r == 10);
                for (int i = 0; i < numOrbs; ++i) if ((int) orbCell (i).x == c && (int) orbCell (i).y == r) d = false;
                dot[(size_t) (r * N + c)] = d; if (d) ++dotsLeft;
            }
    }
    void reset (uint32_t seed) { *this = {}; rng.s = seed * 2u + 1u; fillDots(); placeActors(); }

    // Der kürzeste Weg durch die Gänge: erster Schritt zum Ziel (steht das Ziel auf einer Wand, gilt der nächste Gang).
    // Das Labyrinth hat nur 225 Felder – die Suche läuft bei jedem Schritt neu, ohne Speicher anzufordern.
    void pathStep (int px, int py, float ftx, float fty, int& dx, int& dy) const
    {
        dx = dy = 0;
        float best = 1.0e9f; int tx = px, ty = py;
        for (int r = 0; r < N; ++r) for (int c = 0; c < N; ++c)
            if (open (c, r)) { const float d = ((float) c - ftx) * ((float) c - ftx) + ((float) r - fty) * ((float) r - fty); if (d < best) { best = d; tx = c; ty = r; } }
        if (px == tx && py == ty) return;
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
                if (! open (nc, nr) || dist[(size_t) (nr * N + nc)] >= 0) continue;
                dist[(size_t) (nr * N + nc)] = dist[(size_t) k] + 1; queue[(size_t) tail++] = nr * N + nc;
            }
        }
        int bestD = 1 << 20;
        for (auto& d : dirs)
        {
            const int nc = px + d[0], nr = py + d[1];
            if (! open (nc, nr)) continue;
            int v = dist[(size_t) (nr * N + nc)] * 4 + 1;
            if (d[0] == (int) playerDir.x && d[1] == (int) playerDir.y) --v;      // gleich lange Wege: lieber geradeaus weiter
            if (v < bestD) { bestD = v; dx = d[0]; dy = d[1]; }
        }
    }
    void addScore (int pts) { score += pts; if (score >= extraAt) { extraAt += 5000; if (lives < 5) { ++lives; fx.add (Ev::ExtraLife, unitOf (player.pos())); } } }
    void arrive()
    {
        auto& d = dot[(size_t) (player.y * N + player.x)];
        if (d) { d = false; --dotsLeft; addScore (10); fx.add (Ev::Eat, unitOf ({ (float) player.x, (float) player.y }), 10); }
        for (int i = 0; i < numOrbs; ++i)
            if (orb[(size_t) i] && (int) orbCell (i).x == player.x && (int) orbCell (i).y == player.y)
            {
                orb[(size_t) i] = false; powerBeats = powerTime(); chain = 0; addScore (50);
                fx.add (Ev::Power, unitOf (orbCell (i)), 50);
                for (auto& h : hunter) if (h.state == MazeScene::Hunt) h.state = MazeScene::Scared;
            }
    }
    void stepPlayer (float cells, float tx, float ty, bool steer)
    {
        float left = cells;
        for (int guard = 0; guard < 6; ++guard)
        {
            if (player.moving())
            {
                // unterwegs umdrehen: sofort, wenn der Weg zur Maus zurückführt
                if (steer && guard == 0)
                {
                    int dx, dy; pathStep (player.x, player.y, tx, ty, dx, dy);
                    if ((dx != 0 || dy != 0) && player.x + dx == player.px && player.y + dy == player.py)
                    { std::swap (player.x, player.px); std::swap (player.y, player.py); player.t = 1.0f - player.t; playerDir = { (float) dx, (float) dy }; }
                }
                const float use = std::min (left, 1.0f - player.t);
                player.t += use; left -= use;
                if (player.t < 0.9999f) return;
                player.t = 1.0f; arrive();
            }
            if (! steer || left <= 0.0f) return;
            int dx, dy; pathStep (player.x, player.y, tx, ty, dx, dy);
            if (dx == 0 && dy == 0) return;
            playerDir = { (float) dx, (float) dy };
            player.go (dx, dy); player.t = 0.0f;
        }
    }
    void hunterChoose (int i)
    {
        auto& h = hunter[(size_t) i]; auto& m = h.m;
        const int lx = m.x - m.px, ly = m.y - m.py;
        if (h.state == MazeScene::Eyes)
        {
            if (m.x == 6 && m.y == 6) { h.state = MazeScene::Hunt; h.wait = 0.6f; return; }
            int dx, dy; pathStep (m.x, m.y, 6.0f, 6.0f, dx, dy); m.go (dx, dy); m.t = 0.0f; return;
        }
        // jeder Jäger hat seine Art: 1 läuft direkt nach, 2 schneidet den Weg ab, 3 ist launisch und verzieht sich, wenn er nah ist.
        // Dazwischen lassen alle kurz locker und laufen in ihre Ecke.
        static const float corner[numHunters][2] = { { 14.0f, 0.0f }, { 0.0f, 0.0f }, { 14.0f, 14.0f } };
        const float cyc = std::fmod (clock, 26.0f);
        const bool relax = cyc < 4.0f;
        float tx = (float) player.x, ty = (float) player.y;
        if (i == 1) { tx += playerDir.x * 4.0f; ty += playerDir.y * 4.0f; }
        if (relax || (i == 2 && std::hypot ((float) m.x - tx, (float) m.y - ty) < 4.5f)) { tx = corner[i][0]; ty = corner[i][1]; }
        static const int dirs[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
        int best = -1; float bestD = 1.0e9f;
        for (int k = 0; k < 4; ++k)
        {
            if ((lx != 0 || ly != 0) && dirs[k][0] == -lx && dirs[k][1] == -ly) continue;      // nie umdrehen (das Labyrinth hat keine Sackgassen)
            const int nx = m.x + dirs[k][0], ny = m.y + dirs[k][1];
            if (! open (nx, ny)) continue;
            float d = std::hypot ((float) nx - tx, (float) ny - ty);
            if (h.state == MazeScene::Scared) d = rng.next() * 6.0f - std::hypot ((float) (nx - player.x), (float) (ny - player.y));
            if (d < bestD) { bestD = d; best = k; }
        }
        if (best < 0) { m.place (m.x, m.y); return; }
        m.go (dirs[best][0], dirs[best][1]); m.t = 0.0f;
    }
    float hunterSpeed (const Hunter& h) const   // Felder pro Feld des Aliens
    {
        if (h.state == MazeScene::Eyes) return 1.9f;
        if (h.state == MazeScene::Scared) return 0.52f;
        return std::min (0.97f, 0.76f + 0.035f * (float) (level - 1));
    }
    // mouse in -1..1 (Y nach oben)
    void step (float beats, float seconds, V2 mouse, bool steer)
    {
        fx.clear();
        if (over || seconds <= 0.0f || beats <= 0.0f) return;
        if (deadFor > 0.0f)
        {
            deadFor -= seconds;
            if (deadFor <= 0.0f) { if (lives <= 0) { over = true; deadFor = 0.0001f; fx.add (Ev::Over, {}); } else placeActors(); }
            return;
        }
        if (readyFor > 0.0f) { readyFor -= seconds; return; }
        clock += seconds;
        const float cells = beats / stepFor (beats / seconds, 7.6f);
        const float tx = (mouse.x + 1.0f) * 0.5f * (float) N - 0.5f, ty = (1.0f - mouse.y) * 0.5f * (float) N - 0.5f;
        stepPlayer (cells, tx, ty, steer);
        if (powerBeats > 0.0f && (powerBeats -= beats) <= 0.0f)
        {
            powerBeats = 0.0f;
            for (auto& h : hunter) if (h.state == MazeScene::Scared) h.state = MazeScene::Hunt;
        }
        for (int i = 0; i < numHunters; ++i)
        {
            auto& h = hunter[(size_t) i];
            float left = cells * hunterSpeed (h);
            for (int guard = 0; guard < 6 && left > 0.0f; ++guard)
            {
                if (! h.m.moving())
                {
                    if (h.wait > 0.0f) { h.wait -= seconds; break; }
                    hunterChoose (i);
                    if (! h.m.moving()) break;
                }
                const float use = std::min (left, 1.0f - h.m.t);
                h.m.t += use; left -= use;
                if (h.m.t > 0.9999f) h.m.t = 1.0f;
            }
            // Zusammenstoß: so, wie man es sieht
            const V2 p = player.pos(), q = h.m.pos();
            if (h.state == MazeScene::Eyes || std::hypot (p.x - q.x, p.y - q.y) > 0.62f) continue;
            if (h.state == MazeScene::Scared)
            {
                const int pts = 200 << std::min (chain++, 3);
                h.state = MazeScene::Eyes; addScore (pts); fx.add (Ev::Kill, unitOf (q), pts);
            }
            else { --lives; deadFor = 1.3f; fx.add (Ev::Hurt, unitOf (p)); return; }
        }
        if (dotsLeft <= 0) { addScore (500); ++level; fillDots(); placeActors(); readyFor = 1.2f; fx.add (Ev::Level, {}, level); }
    }
    float danger() const
    {
        const V2 p = player.pos();
        float best = 0.0f;
        for (auto& h : hunter) if (h.state == MazeScene::Hunt) { const V2 q = h.m.pos(); best = std::max (best, std::clamp (1.0f - (std::hypot (p.x - q.x, p.y - q.y) - 0.6f) / 7.0f, 0.0f, 1.0f)); }
        return best;
    }
    // Z: Gefahr – je näher ein Jäger, desto höher. In der Power-Phase springt Z ganz nach oben und fällt mit der restlichen Zeit.
    V3 out() const { const V2 u = unitOf (player.pos()); return { u.x, u.y, 2.0f * (powerBeats > 0.0f ? powerBeats / powerTime() : danger()) - 1.0f }; }
    MazeScene scene() const
    {
        MazeScene sc;
        sc.map = map(); sc.player = player.pos(); sc.playerDir = playerDir;
        for (int i = 0; i < numHunters; ++i)
        {
            const auto& h = hunter[(size_t) i];
            sc.hunter[(size_t) i] = { h.m.pos(), { (float) (h.m.x - h.m.px), (float) (h.m.y - h.m.py) }, h.state };
        }
        sc.dot = dot; sc.orb = orb; sc.power = powerBeats / powerTime();
        sc.dead = deadFor > 0.0f; sc.deadT = sc.dead ? std::clamp (1.0f - deadFor / 1.3f, 0.0f, 1.0f) : 0.0f;
        sc.score = score; sc.level = level; sc.lives = lives;
        return sc;
    }
};

// ================================================================= Szenen der Automatik (aus den reinen Funktionen in XyzArcade.h)
inline PongScene autoPong (float shape, double ph)
{
    PongScene sc;
    const auto b = arcade::pong (shape, ph), b2 = arcade::pong (shape, ph + 0.002);
    sc.ball = { b.x, b.y }; sc.vel = { b2.x >= b.x ? 1.0f : -1.0f, b2.y >= b.y ? 0.6f : -0.6f };
    sc.padL = std::clamp (arcade::pongPaddleY (shape, ph, 0), -1.0f + PongGame::half, 1.0f - PongGame::half);
    sc.padR = std::clamp (arcade::pongPaddleY (shape, ph, 1), -1.0f + PongGame::half, 1.0f - PongGame::half);
    const int hits = arcade::pongHitsSoFar (shape, ph);
    const float flash = (float) std::exp (-6.0 * arcade::fracD ((double) arcade::pongHitsPerRound (shape) * ph));
    ((hits - 1) % 2 == 0 ? sc.flashL : sc.flashR) = flash;
    sc.scoreL = (hits + 1) / 2; sc.scoreR = hits / 2;
    return sc;
}
inline AsteroidsScene autoAsteroids (float shape, double ph)
{
    AsteroidsScene sc;
    sc.ship = arcade::shipPos (shape, ph); sc.heading = arcade::shipHeading (shape, ph); sc.thrust = 0.8f;
    for (int i = 0; i < arcade::numRocks; ++i) { const auto r = arcade::rock (shape, i, ph); sc.rocks[(size_t) sc.numRocks++] = { r.p, r.radius, 900u + (uint32_t) i }; }
    return sc;
}
inline SnakeScene autoSnake (float shape, double ph)
{
    SnakeScene sc; sc.grid = arcade::grid;
    const auto& rt = arcade::snakeRoute (shape);
    const float head = (float) (arcade::fracD (ph) * (double) rt.total), len = arcade::snakeLength (rt, ph);
    for (float d = 0.0f; d <= len && sc.n < snakeMaxPoints; d += 0.25f) sc.pt[(size_t) sc.n++] = arcade::snakeAt (rt, head - d);
    const V2 ahead = arcade::snakeAt (rt, head + 0.05f);
    sc.dir = { ahead.x - sc.pt[0].x, ahead.y - sc.pt[0].y };
    for (int k = arcade::snakeEaten (rt, ph); k < rt.foods; ++k) sc.food[(size_t) sc.numFood++] = rt.food[(size_t) k];
    sc.score = 100 * arcade::snakeEaten (rt, ph);
    return sc;
}
inline MazeScene autoMaze (float shape, double ph)
{
    MazeScene sc;
    const float dist = arcade::mazeDistance (shape, ph), total = arcade::mazeRouteLength();
    const float dir = (arcade::shapeIndex (shape) % 2) == 0 ? 1.0f : -1.0f;
    auto heading = [&] (float d) { const V2 a = arcade::mazeAt (d), b = arcade::mazeAt (d + dir * 0.1f); return V2 { b.x - a.x, b.y - a.y }; };
    sc.player = arcade::mazeAt (dist); sc.playerDir = heading (dist);
    const float behind[numHunters] = { 3.5f, 6.5f, total * 0.5f };          // zwei im Nacken, einer auf der anderen Seite
    for (int i = 0; i < numHunters; ++i) sc.hunter[(size_t) i] = { arcade::mazeAt (dist - dir * behind[i]), heading (dist - dir * behind[i]), MazeScene::Hunt };
    for (int r = 0; r < arcade::mazeN; ++r) for (int c = 0; c < arcade::mazeN; ++c) sc.dot[(size_t) (r * arcade::mazeN + c)] = arcade::mazeOpen (c, r);
    // was die Figur in dieser Runde schon abgelaufen hat, ist gefressen
    const float run = (float) (arcade::fracD (ph) * (double) total);
    for (float d = 0.0f; d <= run; d += 0.5f)
    {
        const V2 q = arcade::mazeAt (dist - dir * d);
        sc.dot[(size_t) ((int) std::lround (q.y) * arcade::mazeN + (int) std::lround (q.x))] = false;
    }
    sc.score = (int) run * 10;
    return sc;
}
}
