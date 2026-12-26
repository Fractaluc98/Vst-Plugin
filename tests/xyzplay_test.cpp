// ARCADE SELBER SPIELEN (26.12.2026): Pong, Asteroids, Snake, Maze als echte Spiele mit Maus-Steuerung
#include "../src/core/XyzPlay.h"
#include <cstdio>
using namespace psy::xyz;

static int fails = 0;
static void check (bool ok, const char* what) { std::printf ("%s  %s\n", ok ? "OK  " : "FAIL", what); if (! ok) ++fails; }
static bool inUnit (arcade::V3 v) { return v.x >= -1.0f && v.x <= 1.0f && v.y >= -1.0f && v.y <= 1.0f && v.z >= -1.0f && v.z <= 1.0f; }

int main()
{
    const float dt = 1.0f / 30.0f, beats = dt * 145.0f / 60.0f;
    // PONG: wer dem Ball folgt, verliert keinen Ball; Treffer = Akzent auf Z; wer wegbleibt, kassiert Punkte
    {
        play::PongGame g; g.reset (7);
        int hits = 0, lost = 0; bool range = true, accent = false;
        for (int i = 0; i < 30 * 60; ++i)
        {
            const int e = g.step (beats, dt, g.ball.y);
            if (e == 1) { ++hits; if (g.out().z > 0.9f) accent = true; }
            if (e == 3) ++lost;
            if (! inUnit (g.out())) range = false;
        }
        check (hits > 20 && lost == 0 && range, "PONG: Schlaeger am Ball -> viele Treffer, kein Ball verloren, Werte im Bereich");
        check (accent && g.scene().scoreR == 0, "PONG: jeder Treffer setzt Z nach oben");
        play::PongGame h; h.reset (7);
        int lost2 = 0; float zAfter = 1.0f;
        for (int i = 0; i < 30 * 60; ++i) { const int e = h.step (beats, dt, -0.8f); if (e == 3) { ++lost2; zAfter = h.out().z; } }
        check (lost2 >= 3 && zAfter < -0.9f, "PONG: Schlaeger bleibt unten stehen -> Baelle gehen verloren, der Computer punktet");
        play::PongGame a, b; a.reset (3); b.reset (3);
        bool same = true;
        for (int i = 0; i < 900; ++i) { a.step (beats, dt, 0.1f); b.step (beats, dt, 0.1f); if (a.ball.x != b.ball.x || a.ball.y != b.ball.y) same = false; }
        check (same, "PONG: gleicher Start + gleiche Bewegung = gleiches Spiel");
    }
    // ASTEROIDS: Schiff folgt der Maus; Schuss zerlegt einen grossen Brocken in zwei mittlere; Zusammenstoss = Schiff weg, kommt wieder
    {
        play::AsteroidsGame g; g.reset (5);
        const int start = g.rocksAlive();
        for (int i = 0; i < 60; ++i) g.step (dt, { 0.8f, 0.3f }, true);
        check (std::abs (g.ship.x - 0.8f) < 0.03f && std::abs (g.ship.y - 0.3f) < 0.03f && start == 3, "ASTEROIDS: das Schiff fliegt zur Maus und bleibt dort");
        // Brocken genau vor das Schiff legen und schießen
        for (auto& r : g.rocks) r.size = 0;
        g.ship = { 0.3f, 0.5f }; g.vel = {}; g.heading = 0.0f; g.safeFor = 0.0f;
        g.addRock ({ 0.6f, 0.5f }, { 0.0f, 0.0f }, 3);
        const bool fired = g.fire();
        int event = 0; for (int i = 0; i < 30 && event == 0; ++i) event = g.step (dt, g.ship, true);
        int mids = 0; for (auto& r : g.rocks) if (r.size == 2) ++mids;
        check (fired && event == 1 && mids == 2 && g.score == 20 && g.out().z > 0.9f, "ASTEROIDS: Schuss trifft -> grosser Brocken wird zu zwei mittleren, Z schlaegt aus");
        for (auto& r : g.rocks) r.size = 0;
        g.addRock (g.ship, { 0.0f, 0.0f }, 3);
        const int e2 = g.step (dt, g.ship, true);
        check (e2 == 2 && ! g.scene().shipVisible, "ASTEROIDS: Zusammenstoss -> das Schiff ist weg");
        for (auto& r : g.rocks) r.size = 0;
        g.addRock ({ 0.9f, 0.9f }, { 0.0f, 0.0f }, 1);
        for (int i = 0; i < 45; ++i) g.step (dt, { 0.2f, 0.2f }, true);
        check (g.scene().shipVisible && g.scene().shipSafe, "ASTEROIDS: nach kurzer Pause kommt das Schiff wieder (kurz geschuetzt)");
        for (auto& r : g.rocks) r.size = 0;
        const int e3 = g.step (dt, g.ship, true);
        check (e3 == 3 && g.rocksAlive() >= 4, "ASTEROIDS: Feld leer -> neue Welle mit mehr Brocken");
        bool range = true; play::AsteroidsGame h; h.reset (11);
        for (int i = 0; i < 3000; ++i) { if (i % 7 == 0) h.fire(); h.step (dt, { 0.5f + 0.4f * std::sin (i * 0.02f), 0.5f + 0.4f * std::cos (i * 0.031f) }, true); if (! inUnit (h.out())) range = false; }
        check (range && h.score > 0, "ASTEROIDS: langes Spiel bleibt im Bereich, Punkte kommen dazu");
    }
    // SNAKE: läuft zur Maus, frisst, wächst; Wand = aus und neu
    {
        play::SnakeGame g; g.reset (9);
        const int fx = g.food % g.N, fy = g.food / g.N;
        int eaten = 0;
        for (int i = 0; i < 600 && eaten == 0; ++i) if (g.step (beats, dt, fx, fy, true) == 2) ++eaten;
        check (eaten == 1 && g.len == 4 && g.score == 1 && g.out().z > -1.0f, "SNAKE: Maus auf dem Futter -> die Schlange holt es, wird laenger, Z steigt");
        bool noReverse = true; play::SnakeGame r; r.reset (2);
        for (int i = 0; i < 200; ++i) { const int hx = r.body[0] % r.N; r.step (beats, dt, 0, r.body[0] / r.N, true); if (r.deadFor > 0.0f) noReverse = false; (void) hx; }
        check (noReverse, "SNAKE: Maus genau hinter dem Kopf -> die Schlange laeuft nicht in sich selbst zurueck");
        play::SnakeGame w; w.reset (4);
        int dead = 0; for (int i = 0; i < 400; ++i) if (w.step (beats, dt, 0, 0, false) == 3) ++dead;
        check (dead >= 1 && w.len == 3, "SNAKE: ohne Steuern laeuft sie in die Wand -> aus, neuer Anfang");
        bool range = true; play::SnakeGame l; l.reset (6);
        for (int i = 0; i < 6000; ++i) { l.step (beats, dt, l.food % l.N, l.food / l.N, true); if (! inUnit (l.out()) || l.len > play::snakeMaxBody) range = false; }
        check (range && l.scene().len >= 3, "SNAKE: langes Spiel bleibt im Bereich");
    }
    // MAZE: Alien bleibt in den Gängen, frisst Punkte, Jäger erwischen es, wenn es stehen bleibt; leeres Labyrinth = nächstes Level
    {
        play::MazeGame g; g.reset (3);
        const int total = g.dotsLeft;
        bool inMaze = true; int eaten = 0;
        for (int i = 0; i < 900; ++i)
        {
            const int e = g.step (beats, dt, 0, 10, true);   // Maus unten links
            if (e == 1) ++eaten;
            if (! arcade::mazeOpen (g.player.x, g.player.y)) inMaze = false;
            for (auto& h : g.hunter) if (! arcade::mazeOpen (h.x, h.y)) inMaze = false;
            if (! inUnit (g.out())) inMaze = false;
        }
        int left = 0; for (bool d : g.dot) left += d ? 1 : 0;
        check (inMaze && eaten >= 4 && total - g.dotsLeft >= eaten && left == g.dotsLeft && total > 60, "MAZE: Alien und Jaeger bleiben in den Gaengen, Punkte werden gefressen");
        play::MazeGame c; c.reset (8);
        int caught = 0; float zMax = -1.0f;
        for (int i = 0; i < 30 * 120 && caught == 0; ++i) { if (c.step (beats, dt, c.player.x, c.player.y, true) == 2) ++caught; zMax = std::max (zMax, c.out().z); }
        check (caught == 1 && zMax > 0.5f && c.scene().dead, "MAZE: stehen bleiben -> ein Jaeger kommt naeher (Z steigt) und erwischt das Alien");
        for (int i = 0; i < 60; ++i) c.step (beats, dt, 5, 8, true);
        check (! c.scene().dead && c.player.x == 5 && c.player.y == 8, "MAZE: nach dem Erwischen geht es am Start weiter");
        play::MazeGame l; l.reset (1);
        for (auto& d : l.dot) d = false;
        l.dotsLeft = 0;
        check (l.step (beats, dt, 5, 8, true) == 3 && l.level == 2 && l.dotsLeft == total, "MAZE: alle Punkte gefressen -> naechstes Level, Punkte wieder da");
    }
    // Szenen der Automatik: alles im Feld
    {
        bool ok = true;
        for (int sh = 0; sh <= 7; ++sh)
            for (int i = 0; i < 200; ++i)
            {
                const float shape = (float) sh / 7.0f; const double ph = (double) i / 200.0;
                const auto p = play::autoPong (shape, ph); if (std::abs (p.ball.x) > 1.0f || std::abs (p.padL) > 0.8f) ok = false;
                const auto a = play::autoAsteroids (shape, ph); if (a.numRocks != arcade::numRocks) ok = false;
                const auto s = play::autoSnake (shape, ph); if (s.len < 2 || s.grid != arcade::grid) ok = false;
                const auto m = play::autoMaze (shape, ph);
                if (! arcade::mazeOpen ((int) std::lround (m.player.x), (int) std::lround (m.player.y)) || ! arcade::mazeOpen ((int) std::lround (m.hunter[0].x), (int) std::lround (m.hunter[0].y))) ok = false;
            }
        check (ok, "Automatik: die Bilder aller vier Spiele bleiben im Feld");
    }
    std::printf (fails == 0 ? "ALLE OK\n" : "%d FEHLER\n", fails);
    return fails == 0 ? 0 : 1;
}
