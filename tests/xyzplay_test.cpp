// ARCADE SELBER SPIELEN (26.12.2026, zweite Fassung): Pong, Asteroids, Snake, Maze als echte Spiele mit Maus-Steuerung
#include "../src/core/XyzPlay.h"
#include <cstdio>
using namespace psy::xyz;
using play::Ev;

static int fails = 0;
static void check (bool ok, const char* what) { std::printf ("%s  %s\n", ok ? "OK  " : "FAIL", what); if (! ok) ++fails; }
static bool inUnit (arcade::V3 v) { return v.x >= -1.0f && v.x <= 1.0f && v.y >= -1.0f && v.y <= 1.0f && v.z >= -1.0f && v.z <= 1.0f; }

int main()
{
    const float dt = 1.0f / 60.0f, beats = dt * 145.0f / 60.0f;
    // Schrittlänge: immer eine Notenlänge, bei jedem Songtempo spielbar
    {
        bool ok = true;
        for (int bpm = 60; bpm <= 220; ++bpm) for (float most : { 6.1f, 7.6f, 8.0f }) { const float r = (float) bpm / 60.0f, cells = r / play::stepFor (r, most); if (cells > most || cells < 3.6f) ok = false; }
        check (ok, "TEMPO: von 60 bis 220 BPM nie zu schnell und nie zu langsam");
    }
    // PONG
    {
        play::PongGame g; g.reset (7);
        int hits = 0, lost = 0; bool range = true, accent = false;
        for (int i = 0; i < 60 * 60 && ! g.over; ++i)
        {
            g.step (beats, dt, g.ball.y);
            if (g.fx.has (Ev::Eat)) { ++hits; accent = accent || g.out().z > 0.9f; }
            if (g.fx.has (Ev::Lost)) ++lost;
            range = range && inUnit (g.out());
        }
        check (hits > 15 && lost == 0 && range && accent && g.scoreR == 0, "PONG: Schlaeger am Ball -> kein Ball verloren, jeder Treffer setzt Z nach oben");
        // gleicher Abstand der Treffer = im Takt
        play::PongGame t; t.reset (3); double clock = 0.0, last = -1.0; bool even = true; int n = 0;
        for (int i = 0; i < 60 * 40 && n < 6; ++i) { const float cb = t.crossingBeats (145.0f / 60.0f); t.step (beats, dt, t.ball.y); clock += beats; if (t.fx.has (Ev::Eat)) { if (last > 0.0 && t.rally > 1 && std::abs (clock - last - cb) > 0.12) even = false; last = clock; ++n; } }
        check (even && n >= 2, "PONG: von Schlaeger zu Schlaeger vergehen immer ganze Schlaege");
        play::PongGame h; h.reset (7);
        for (int i = 0; i < 60 * 240 && ! h.over; ++i) h.step (beats, dt, -0.8f);
        check (h.over && h.scoreR == play::PongGame::winAt, "PONG: wer stehen bleibt, verliert bis 7 – dann ist Schluss");
        // ein guter Spieler gewinnt, der Computer bekommt aber auch Punkte: steil spielen (Ball am Schlaegerrand)
        int won = 0, conceded = 0;
        for (uint32_t sd = 1; sd <= 12; ++sd)
        {
            play::PongGame p; p.reset (sd * 77u); float y = 0.0f; play::Rng r; r.s = sd; float edge = 0.15f;
            for (int i = 0; i < 60 * 900 && ! p.over; ++i) { if (p.fx.has (Ev::Eat)) edge = 0.34f * (r.next() - 0.5f); y += std::clamp (p.ball.y + edge - y, -0.030f, 0.030f); p.step (beats, dt, y); }
            if (p.over && p.scoreL > p.scoreR) { ++won; }
            conceded += p.scoreR;
        }
        std::printf ("      Pong: %d von 12 gewonnen, %d Gegenpunkte\n", won, conceded);
        check (won >= 7, "PONG: ein ordentlicher Spieler gewinnt meistens");
    }
    // ASTEROIDS
    {
        play::AsteroidsGame g; g.reset (5);
        const int start = g.rocksAlive();
        for (auto& r : g.rocks) r.v = {};
        g.safeFor = 100.0f;
        for (int i = 0; i < 180; ++i) g.step (beats, dt, { 0.85f, 0.3f }, true, false);
        const float d = std::hypot (g.ship.x - 0.85f, g.ship.y - 0.3f);
        check (start == 3 && d < 0.14f, "ASTEROIDS: das Schiff fliegt zur Maus und haelt davor an");
        const auto before = g.ship;
        for (int i = 0; i < 60; ++i) g.step (beats, dt, { g.ship.x - 0.06f, g.ship.y }, true, false);
        check (std::hypot (g.ship.x - before.x, g.ship.y - before.y) < 0.05f && std::cos (g.heading) < -0.95f, "ASTEROIDS: Maus nah am Schiff -> es dreht sich im Stand und zielt");
        for (auto& r : g.rocks) r.size = 0;
        g.ship = { 0.3f, 0.5f }; g.vel = {}; g.heading = 0.0f; g.score = 0;
        g.addRock ({ 0.6f, 0.5f }, {}, 3);
        bool kill = false; float z = -1.0f;
        for (int i = 0; i < 60 && ! kill; ++i) { g.step (beats, dt, { 0.36f, 0.5f }, true, i < 3); if (g.fx.has (Ev::Kill)) { kill = true; z = g.out().z; } }
        int mids = 0; for (auto& r : g.rocks) if (r.size == 2) ++mids;
        check (kill && mids == 2 && g.score == 20 && z > 0.9f, "ASTEROIDS: Schuss trifft -> grosser Brocken wird zu zwei mittleren, Z schlaegt aus");
        for (auto& r : g.rocks) r.size = 0;
        g.safeFor = 0.0f; g.addRock (g.ship, {}, 3);
        g.step (beats, dt, g.ship, true, false);
        check (g.fx.has (Ev::Hurt) && g.lives == 2 && ! g.scene().shipVisible, "ASTEROIDS: Zusammenstoss kostet ein Leben");
        for (int i = 0; i < 90; ++i) g.step (beats, dt, { 0.5f, 0.5f }, true, false);
        check (g.scene().shipVisible && g.scene().shipSafe, "ASTEROIDS: das Schiff kommt wieder und ist kurz geschuetzt");
        for (auto& r : g.rocks) r.size = 0;
        g.step (beats, dt, g.ship, true, false);
        check (g.fx.has (Ev::Level) && g.rocksAlive() >= 4, "ASTEROIDS: Feld leer -> neue Welle mit mehr Brocken");
        bool range = true, over = false; int best = 0;
        { play::AsteroidsGame q; q.reset (3); int lost = 0; for (int i = 0; i < 60 * 600 && ! q.over; ++i) { q.step (beats, dt, {}, false, false); if (q.fx.has (Ev::Hurt)) ++lost; } over = q.over && lost == 3; }   // nichts tun = drei Leben weg
        for (uint32_t sd = 1; sd < 9; ++sd)
        {
            play::AsteroidsGame h; h.reset (sd);
            for (int i = 0; i < 60 * 300 && ! h.over; ++i)
            {
                play::V2 aim { 0.5f, 0.5f }; float bd = 9.0f;
                for (auto& r : h.rocks) if (r.size > 0) { const float q = std::hypot (r.p.x - h.ship.x, r.p.y - h.ship.y); if (q < bd) { bd = q; aim = r.p; } }
                const float k = 0.08f / std::max (0.01f, bd);
                h.step (beats, dt, { h.ship.x + (aim.x - h.ship.x) * k, h.ship.y + (aim.y - h.ship.y) * k }, true, true);
                range = range && inUnit (h.out());
            }
            best = std::max (best, h.score);
        }
        std::printf ("      Asteroids: bestes Ergebnis %d\n", best);
        check (range && over && best > 1000, "ASTEROIDS: ganze Partien bis zum Spielende, Werte im Bereich");
    }
    // SNAKE
    {
        play::SnakeGame g; g.reset (9);
        int eaten = 0;
        for (int i = 0; i < 1200 && eaten == 0; ++i) { g.step (beats, dt, play::SnakeGame::unitOf (g.food), true); if (g.fx.has (Ev::Eat)) ++eaten; }
        for (int i = 0; i < 40; ++i) g.step (beats, dt, play::SnakeGame::unitOf (g.food), true);
        check (eaten == 1 && g.len >= 6 && g.score >= 100 && g.out().z > -1.0f, "SNAKE: Maus auf dem Futter -> die Schlange holt es, wird laenger, Z steigt");
        // weich: der Kopf springt nie
        play::SnakeGame s; s.reset (4); auto prev = s.out(); bool smooth = true; int kinks = 0; int ldx = s.dx, ldy = s.dy;
        for (int i = 0; i < 900 && s.lives == 3; ++i)
        {
            s.step (beats, dt, play::SnakeGame::unitOf (s.food), true); const auto o = s.out();
            if (s.deadFor <= 0.0f && std::abs (o.x - prev.x) + std::abs (o.y - prev.y) > 0.03f) smooth = false;
            if (s.dx != ldx || s.dy != ldy) { ++kinks; ldx = s.dx; ldy = s.dy; } prev = o;
        }
        check (smooth, "SNAKE: der Kopf gleitet weich, ohne Spruenge");
        std::printf ("      Snake: %d Biegungen bei %d Futter\n", kinks, s.eaten);
        check (kinks <= 6 * (s.eaten + 1), "SNAKE: laeuft schraeg liegende Ziele in wenigen Zuegen an, kein Zickzack");
        play::SnakeGame b; b.reset (2);
        for (int i = 0; i < 300; ++i) b.step (beats, dt, play::SnakeGame::unit ((float) (b.body[0] % b.N - 6 * b.dx)) * 1.0f < -2.0f ? play::V2 {} : play::V2 { play::SnakeGame::unit ((float) (b.body[0] % b.N - 6 * b.dx)), play::SnakeGame::unit ((float) (b.body[0] / b.N - 6 * b.dy)) }, true);
        check (b.lives == 3, "SNAKE: Maus genau hinter dem Kopf -> sie wendet, statt in sich hineinzulaufen");
        play::SnakeGame w; w.reset (4);
        int hurt = 0; for (int i = 0; i < 60 * 60 && ! w.over; ++i) { w.step (beats, dt, {}, false); if (w.fx.has (Ev::Hurt)) ++hurt; }
        check (w.over && hurt == 3, "SNAKE: drei Leben, dann ist Schluss");
        bool range = true; int best = 0;
        for (uint32_t sd = 1; sd < 9; ++sd)
        {
            play::SnakeGame l; l.reset (sd);
            for (int i = 0; i < 60 * 900 && ! l.over; ++i) { l.step (beats, dt, play::SnakeGame::unitOf (l.bonus >= 0 ? l.bonus : l.food), true); range = range && inUnit (l.out()) && l.len <= play::snakeMaxBody && l.scene().n <= play::snakeMaxPoints; }
            best = std::max (best, l.eaten);
        }
        std::printf ("      Snake: meiste Futter %d\n", best);
        check (range && best >= 20, "SNAKE: ganze Partien, Werte im Bereich");
    }
    // MAZE
    {
        bool fine = true; int cleared = 0, kills = 0, overs = 0, bestLevel = 0;
        for (uint32_t sd = 1; sd <= 10; ++sd)
        {
            play::MazeGame g; g.reset (sd);
            auto prev = g.player.pos(); int lastLevel = 1; float bx = 7.0f, by = 10.0f;
            for (int i = 0; i < 60 * 600 && ! g.over; ++i)
            {
                if (! g.player.moving())
                {
                // Spieler: naechster Punkt, mit Umwegen um die Jaeger; Kraftkugel, wenn es eng wird
                auto field = [&g] (int sx, int sy) { std::array<int, 225> ds; ds.fill (999); std::array<int, 225> qu {}; int a = 0, e = 0; ds[(size_t) (sy * 15 + sx)] = 0; qu[(size_t) e++] = sy * 15 + sx;
                    while (a < e) { const int k = qu[(size_t) a++]; const int d4[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } }; for (auto& d : d4) { const int c = k % 15 + d[0], r = k / 15 + d[1]; if (g.open (c, r) && ds[(size_t) (r * 15 + c)] == 999) { ds[(size_t) (r * 15 + c)] = ds[(size_t) k] + 1; qu[(size_t) e++] = r * 15 + c; } } } return ds; };
                std::array<int, 225> theirs; theirs.fill (999);
                for (auto& h : g.hunter) if (h.state == play::MazeScene::Hunt) { const auto f = field (h.m.x, h.m.y); for (size_t k = 0; k < 225; ++k) theirs[k] = std::min (theirs[k], f[k]); }
                // Weg mit Umwegen um die Jaeger (Kosten steigen in ihrer Naehe); die Maus steht immer ein Feld weiter
                std::array<float, 225> cost; cost.fill (1.0e9f); std::array<int, 225> from; from.fill (-1); std::array<bool, 225> done {};
                const int start = g.player.y * 15 + g.player.x; cost[(size_t) start] = 0.0f; int goal = -1; float goalCost = 1.0e9f;
                for (int n = 0; n < 225; ++n)
                {
                    int k = -1; for (int q = 0; q < 225; ++q) if (! done[(size_t) q] && cost[(size_t) q] < 1.0e8f && (k < 0 || cost[(size_t) q] < cost[(size_t) k])) k = q;
                    if (k < 0) break;
                    done[(size_t) k] = true;
                    float want = g.dot[(size_t) k] ? 0.0f : 40.0f;
                    for (int o = 0; o < play::numOrbs; ++o) if (g.orb[(size_t) o] && (int) (play::orbCell (o).y * 15 + play::orbCell (o).x) == k) want = theirs[(size_t) start] < 7 ? -6.0f : 14.0f;
                    if (k != start && cost[(size_t) k] + want < goalCost) { goalCost = cost[(size_t) k] + want; goal = k; }
                    const int d4[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
                    for (auto& d : d4) { const int c = k % 15 + d[0], r = k / 15 + d[1]; if (! g.open (c, r)) continue; const int j = r * 15 + c; const float e = (float) theirs[(size_t) j]; const float w = 1.0f + (e < 6.0f ? 3.0f * (6.0f - e) * (6.0f - e) : 0.0f); if (cost[(size_t) k] + w < cost[(size_t) j]) { cost[(size_t) j] = cost[(size_t) k] + w; from[(size_t) j] = k; } }
                }
                while (goal >= 0 && from[(size_t) goal] >= 0 && from[(size_t) goal] != start) goal = from[(size_t) goal];
                if (goal < 0) goal = start;
                bx = (float) (goal % 15); by = (float) (goal / 15);
                }
                g.step (beats, dt, { arcade::mazeUnitX (bx), arcade::mazeUnitY (by) }, true);
                const auto q = g.player.pos();
                if (! arcade::mazeOpen ((int) std::lround (q.x), (int) std::lround (q.y), g.map())) fine = false;
                for (auto& h : g.hunter) { const auto e = h.m.pos(); if (! arcade::mazeOpen ((int) std::lround (e.x), (int) std::lround (e.y), g.map())) fine = false; }
                if (g.level == lastLevel && g.deadFor <= 0.0f && g.readyFor <= 0.0f && std::abs (q.x - prev.x) + std::abs (q.y - prev.y) > 0.3f) fine = false;
                if (g.fx.has (Ev::Level)) ++cleared;
                if (g.fx.has (Ev::Kill)) ++kills;
                if (! inUnit (g.out())) fine = false;
                int left = 0; for (bool b : g.dot) left += b ? 1 : 0; if (left != g.dotsLeft) fine = false;
                prev = q; lastLevel = g.level;
            }
            overs += g.over ? 1 : 0; bestLevel = std::max (bestLevel, g.level);
        }
        std::printf ("      Maze: 10 Partien, %d Labyrinthe geleert, %d Jaeger gefressen, %d Spielenden, hoechstes Level %d\n", cleared, kills, overs, bestLevel);
        check (fine, "MAZE: Alien und Jaeger bleiben in den Gaengen und bewegen sich weich, Punkte stimmen");
        check (cleared >= 3 && kills >= 3 && overs >= 5, "MAZE: Level sind schaffbar, Jaeger fressbar, und man kann verlieren");
        play::MazeGame c; c.reset (8); int hurt = 0; float z = -1.0f;
        for (int i = 0; i < 60 * 200 && ! c.over; ++i) { c.step (beats, dt, {}, false); z = std::max (z, c.out().z); if (c.fx.has (Ev::Hurt)) ++hurt; }
        check (c.over && hurt == 3 && z > 0.7f, "MAZE: stehen bleiben -> die Jaeger kommen, Z steigt, nach drei Leben ist Schluss");
        play::MazeGame o; o.reset (2); o.readyFor = 0.0f; o.player.place (0, 3); for (auto& h : o.hunter) h.wait = 100.0f;
        bool power = false; for (int i = 0; i < 60 && ! power; ++i) { o.step (beats, dt, { arcade::mazeUnitX (0.0f), arcade::mazeUnitY (2.0f) }, true); power = o.fx.has (Ev::Power); }
        check (power && o.out().z > 0.9f && o.hunter[0].state == play::MazeScene::Scared, "MAZE: Kraftkugel -> die Jaeger haben Angst, Z springt nach oben");
    }
    // Labyrinthe: alles verbunden, keine Sackgasse, wichtige Felder frei
    {
        bool ok = true;
        for (int m = 0; m < arcade::numMazes; ++m)
        {
            int open = 0, reached = 0; std::array<bool, 225> seen {}; std::array<int, 225> todo {}; int n = 0; todo[(size_t) n++] = 0; seen[0] = true;
            const int d[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
            for (int r = 0; r < 15; ++r) for (int c = 0; c < 15; ++c) if (arcade::mazeOpen (c, r, m)) { ++open; int e = 0; for (auto& q : d) e += arcade::mazeOpen (c + q[0], r + q[1], m); if (e < 2) ok = false; if (arcade::mazeOpen (14 - c, r, m) == false) ok = false; }
            while (n > 0) { const int k = todo[(size_t) --n]; ++reached; for (auto& q : d) { const int c = k % 15 + q[0], r = k / 15 + q[1]; if (arcade::mazeOpen (c, r, m) && ! seen[(size_t) (r * 15 + c)]) { seen[(size_t) (r * 15 + c)] = true; todo[(size_t) n++] = r * 15 + c; } } }
            if (open != reached || ! arcade::mazeOpen (7, 10, m) || ! arcade::mazeOpen (6, 6, m) || ! arcade::mazeOpen (8, 6, m)) ok = false;
        }
        check (ok, "MAZE: alle vier Labyrinthe zusammenhaengend, gespiegelt, ohne Sackgasse");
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
                const auto s = play::autoSnake (shape, ph); if (s.n < 2 || s.grid != arcade::grid) ok = false;
                const auto m = play::autoMaze (shape, ph);
                if (! arcade::mazeOpen ((int) std::lround (m.player.x), (int) std::lround (m.player.y))) ok = false;
                for (auto& h : m.hunter) if (! arcade::mazeOpen ((int) std::lround (h.p.x), (int) std::lround (h.p.y))) ok = false;
            }
        check (ok, "AUTOMATIK: alle Szenen bleiben im Feld");
    }
    std::printf (fails == 0 ? "ALLE OK\n" : "%d FEHLER\n", fails);
    return fails == 0 ? 0 : 1;
}
