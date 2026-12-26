#pragma once
// 26.12.2026 (nachts): Bildschirm der ARCADE-Spiele im XYZ-Pad (zweite Fassung). Kein eigenes Component – XyzPadView ruft
// layout / advance / draw / mouse auf. Die Spiele selbst stehen in core/XyzPlay.h.
// Grundsatz: das Spielfeld füllt IMMER den ganzen Bildschirm. Mittelpunkt und „Größe“ des Pads bestimmen nur noch den Bereich,
// den die Regler im Synth ablaufen – vorher verschoben sie auch das Bild, und das halbe Spiel konnte außerhalb liegen.
// Alles ist eigene Zeichnung (Vektor, kein fremdes Bild): Schlange, Alien, drei Jäger, Labyrinthe, Schiff.
// Sparsam: Hintergrund, Raster und Wände liegen als Bild vor, Leuchten kommt aus vorgerechneten Bildern.
#include <juce_gui_basics/juce_gui_basics.h>
#include <map>
#include <vector>
#include "Design.h"
#include "core/XyzPad.h"
#include "core/XyzPlay.h"

class ArcadeScreen
{
public:
    enum Game { GPong = 0, GAsteroids, GSnake, GMaze };
    enum Phase { Ready, Playing, Over };
    using V2 = psy::xyz::arcade::V2;
    using V3 = psy::xyz::arcade::V3;
    using Ev = psy::xyz::play::Ev;

    ArcadeScreen() { loadRecords(); parts.reserve (400); }

    // ---- Aufteilung: Kopfzeile, Spielfeld (quadratisch), links Y, unten X, rechts Z ----
    void layout (juce::Rectangle<float> a)
    {
        area = a;
        const float hud = 34.0f, gut = 28.0f, bottom = 26.0f;
        const float d = std::floor (std::min (a.getWidth() - 2.0f * gut, a.getHeight() - hud - bottom));
        field = { std::floor (a.getCentreX() - d * 0.5f), std::floor (a.getY() + hud), d, d };
        still = {};
    }
    juce::Rectangle<float> fieldBounds() const { return field; }
    juce::Rectangle<float> bounds() const { return area; }

    void select (int g) { if (g == game) return; game = g; phase = Ready; clearFx(); still = {}; hold = {}; }
    void toReady() { phase = Ready; clearFx(); }
    int current() const { return game; }
    Phase state() const { return phase; }
    bool running() const { return phase == Playing && ! paused; }
    bool isPaused() const { return phase == Playing && paused; }
    // 60 Bilder pro Sekunde; braucht der Rechner zu lange zum Zeichnen, 30 – das Spiel läuft gleich schnell weiter
    int framesPerSecond() { if (drawMs > 10.0f) slow = true; else if (drawMs < 5.0f) slow = false; return slow ? 30 : 60; }
    int score() const
    {
        switch (game) { case GPong: return pong.scoreL; case GAsteroids: return ast.score; case GSnake: return snake.score; default: return maze.score; }
    }
    int record (int g) const { return best[(size_t) juce::jlimit (0, 3, g)]; }

    // ---- Maus ----
    void setMouse (juce::Point<float> p)
    {
        mouse = { juce::jlimit (-1.0f, 1.0f, (p.x - field.getX()) / field.getWidth() * 2.0f - 1.0f), juce::jlimit (-1.0f, 1.0f, 1.0f - (p.y - field.getY()) / field.getHeight() * 2.0f) };
        inside = area.expanded (6.0f).contains (p);      // knapp neben dem Feld zählt noch: am Rand verliert man die Steuerung nicht
    }
    void setMouseUnits (float x, float y, bool in) { mouse = { x, y }; inside = in; }
    void setTrigger (bool down) { trigger = down; }
    // Klick ins Feld: startet das Spiel (oder die nächste Partie). true = der Klick wurde gebraucht
    bool click()
    {
        if (phase == Playing) return false;
        if (phase == Over && overFor < 0.6f) return true;     // nicht aus Versehen weiterklicken
        start ((uint32_t) juce::Random::getSystemRandom().nextInt());
        return true;
    }
    void start (uint32_t seed)
    {
        clearFx();
        switch (game) { case GPong: pong.reset (seed); break; case GAsteroids: ast.reset (seed); break; case GSnake: snake.reset (seed); break; default: maze.reset (seed); break; }
        phase = Playing; paused = false; outFor = 0.0f; resumeIn = 0.45f; newRecord = false; trigger = false;
        banner = game == GPong ? U ("BIS 7") : U ("LOS!"); bannerT = 0.0f;
    }

    // ---- ein Zeitschritt; liefert die Stellung für den Synth (-1..1) ----
    V3 advance (float dt, float beatsPerSecond)
    {
        dt = juce::jlimit (0.0f, 0.05f, dt);
        animate (dt, beatsPerSecond);
        if (phase == Over) overFor += dt;
        if (phase != Playing) return hold;
        outFor = inside ? 0.0f : outFor + dt;
        if (! paused && outFor > 0.7f) { paused = true; }
        else if (paused && inside) { paused = false; resumeIn = 0.45f; }
        if (paused) return hold;
        if (resumeIn > 0.0f) { resumeIn -= dt; return hold; }
        const float beats = dt * beatsPerSecond;
        switch (game)
        {
            case GPong:      pong.step (beats, dt, mouse.y); hold = pong.out(); handle (pong.fx, pong.over); break;
            case GAsteroids: ast.step (beats, dt, { (mouse.x + 1.0f) * 0.5f, (mouse.y + 1.0f) * 0.5f }, true, trigger); hold = ast.out(); handle (ast.fx, ast.over); break;
            case GSnake:     snake.step (beats, dt, mouse, true); hold = snake.out(); handle (snake.fx, snake.over); break;
            default:         maze.step (beats, dt, mouse, true); hold = maze.out(); handle (maze.fx, maze.over); break;
        }
        return hold;
    }

    // ---- Zeichnen. autoRun = Automatik: Bild aus der Song-Position (shape, ph), marks = Stellung fürs Lineal (-1..1) ----
    void draw (juce::Graphics& g, bool autoRun, float shape, double ph, double beat, V3 marks, float zValue, bool live)
    {
        namespace pl = psy::xyz::play;
        if (field.isEmpty()) return;
        const double t0 = juce::Time::getMillisecondCounterHiRes();
        pulse = (float) std::exp (-4.0 * psy::xyz::frac (beat));
        const int map = game == GMaze && ! autoRun && phase != Ready ? maze.map() : 0;
        const float scale = juce::jlimit (1.0f, 3.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
        if (still.isNull() || map != stillMap || std::abs (scale - stillScale) > 0.01f || still.getWidth() != juce::roundToInt (screen().getWidth() * scale)) renderStill (map, scale);
        g.drawImage (still, screen());

        const bool demo = ! autoRun && phase == Ready;
        const float sh = autoRun ? shape : 2.0f / 7.0f;
        const double p = autoRun ? ph : psy::xyz::frac (demoBeat / 16.0);
        {
            juce::Graphics::ScopedSaveState save (g);
            g.reduceClipRegion (field.toNearestInt());      // rechteckig: ein runder Ausschnitt würde jeden Strich verlangsamen
            if (shake > 0.01f) g.addTransform (juce::AffineTransform::translation (std::sin (time * 91.0f) * 7.0f * shake, std::cos (time * 77.0f) * 7.0f * shake));
            const bool fromSong = autoRun || demo;
            if (demo) g.beginTransparencyLayer (0.45f);
            switch (game)
            {
                case GPong:      drawPong (g, fromSong ? pl::autoPong (sh, p) : pong.scene(), ! fromSong); break;
                case GAsteroids: drawAsteroids (g, fromSong ? pl::autoAsteroids (sh, p) : ast.scene(), ! fromSong); break;
                case GSnake:     drawSnake (g, fromSong ? pl::autoSnake (sh, p) : snake.scene()); break;
                default:         drawMaze (g, fromSong ? pl::autoMaze (sh, p) : maze.scene()); break;
            }
            if (demo) g.endTransparencyLayer();
            if (! fromSong) { drawFx (g); drawAim (g); }
            if (! autoRun) drawOverlay (g);
        }
        // Rahmen: atmet leise im Takt, blitzt bei einem Treffer
        g.setColour (accent().withAlpha (juce::jlimit (0.0f, 1.0f, 0.22f + 0.16f * pulse + 0.6f * flash)));
        g.drawRoundedRectangle (field.expanded (1.0f), 10.0f, 1.3f + 1.6f * flash);
        drawHud (g, autoRun);
        drawRulers (g, demo ? V3 { 0.0f, 0.0f, 0.0f } : marks, zValue, live);
        drawMs += 0.05f * ((float) (juce::Time::getMillisecondCounterHiRes() - t0) - drawMs);
    }

    // Für Tests und Bilder: eine Hand, die einfach spielt
    void autopilotForTest()
    {
        namespace pl = psy::xyz::play;
        inside = true;
        if (game == GPong) mouse = { 0.0f, pong.ball.y + 0.10f * std::sin (time * 1.3f) };
        else if (game == GSnake) mouse = pl::SnakeGame::unitOf (snake.bonus >= 0 ? snake.bonus : snake.food);
        else if (game == GAsteroids)
        {
            float bd = 9.0f; V2 aim { 0.5f, 0.5f };
            for (auto& r : ast.rocks) if (r.size > 0) { const float d = std::hypot (r.p.x - ast.ship.x, r.p.y - ast.ship.y); if (d < bd) { bd = d; aim = r.p; } }
            const float k = std::min (1.0f, 0.16f / std::max (0.01f, bd));
            mouse = { 2.0f * (ast.ship.x + (aim.x - ast.ship.x) * k) - 1.0f, 2.0f * (ast.ship.y + (aim.y - ast.ship.y) * k) - 1.0f }; trigger = true;
        }
        else if (! maze.player.moving())
        {
            float bd = 1.0e9f; int bx = 7, by = 7;
            for (int r = 0; r < maze.N; ++r) for (int c = 0; c < maze.N; ++c)
            {
                if (! maze.dot[(size_t) (r * maze.N + c)]) continue;
                float d = (float) (std::abs (c - maze.player.x) + std::abs (r - maze.player.y));
                for (auto& h : maze.hunter) if (h.state == pl::MazeScene::Hunt) d += std::max (0.0f, 6.0f - (float) (std::abs (c - h.m.x) + std::abs (r - h.m.y))) * 5.0f;
                if (d < bd) { bd = d; bx = c; by = r; }
            }
            mouse = { psy::xyz::arcade::mazeUnitX ((float) bx), psy::xyz::arcade::mazeUnitY ((float) by) };
        }
    }
    int sparksForTest() const { return (int) parts.size(); }

private:
    using C4 = juce::Colour;
    static juce::String U (const char* s) { return juce::String::fromUTF8 (s); }
    juce::Rectangle<float> area, field;
    int game = GSnake; Phase phase = Ready;
    bool paused = false, inside = false, trigger = false, newRecord = false;
    float outFor = 0.0f, resumeIn = 0.0f, overFor = 0.0f, time = 0.0f, pulse = 0.0f, shake = 0.0f, flash = 0.0f, bannerT = 9.0f;
    double demoBeat = 0.0;
    juce::String banner;
    V2 mouse; V3 hold;
    psy::xyz::play::PongGame pong; psy::xyz::play::AsteroidsGame ast; psy::xyz::play::SnakeGame snake; psy::xyz::play::MazeGame maze;
    std::array<int, 4> best { { 0, 0, 0, 0 } };

    struct Part { V2 p, v; float age = 0.0f, life = 0.5f, size = 2.0f; C4 col; };
    struct Ring { V2 p; float age = 0.0f, life = 0.5f, reach = 0.2f; C4 col; };
    struct Pop  { V2 p; float age = 0.0f; juce::String text; C4 col; };
    std::vector<Part> parts; std::vector<Ring> rings; std::vector<Pop> pops;
    std::array<V2, 16> tail {}; int tailN = 0;          // Schweif von Ball und Alien
    juce::Image still; int stillMap = -1; float stillScale = 0.0f;
    std::map<juce::uint32, juce::Image> glows;
    juce::Random rnd;
    float drawMs = 0.0f; bool slow = false;

    // ---- Farben: jedes Spiel hat seine eigene ----
    static C4 mint()  { return C4 (0xff48efb0); }
    static C4 lime()  { return C4 (0xffc2f25b); }
    static C4 gold()  { return C4 (0xffffc95c); }
    static C4 coral() { return C4 (0xffff7a66); }
    static C4 lilac() { return C4 (0xffb58cff); }
    static C4 sky()   { return C4 (0xff62cdff); }
    static C4 ice()   { return C4 (0xffe9f4ff); }
    C4 accent() const { return game == GPong ? sky() : game == GAsteroids ? coral() : game == GSnake ? mint() : lime(); }
    static const char* name (int g) { static const char* n[] = { "PONG", "ASTEROIDS", "SNAKE", "ALIEN-LABYRINTH" }; return n[juce::jlimit (0, 3, g)]; }

    juce::Point<float> at (V2 u) const { return { field.getX() + (u.x + 1.0f) * 0.5f * field.getWidth(), field.getY() + (1.0f - u.y) * 0.5f * field.getHeight() }; }

    // ---- Rekorde (eine kleine Datei im FractalKeys-Ordner, gilt für alle Projekte) ----
    static juce::File recordFile() { return Design::globalFlagFile ("arcade-rekorde.txt"); }
    void loadRecords()
    {
        const auto t = juce::StringArray::fromTokens (recordFile().loadFileAsString(), " ", "");
        for (int i = 0; i < 4 && i < t.size(); ++i) best[(size_t) i] = std::max (0, t[i].getIntValue());
    }
    void saveRecord()
    {
        const int s = score();
        const auto mine = best;
        loadRecords();                                   // ein zweites offenes Plugin kann inzwischen einen Rekord geschrieben haben
        for (int i = 0; i < 4; ++i) best[(size_t) i] = std::max (best[(size_t) i], mine[(size_t) i]);
        newRecord = game != GPong && s > best[(size_t) game];
        if (! newRecord) return;
        best[(size_t) game] = s;
        auto f = recordFile(); f.getParentDirectory().createDirectory();
        f.replaceWithText (juce::String (best[0]) + " " + juce::String (best[1]) + " " + juce::String (best[2]) + " " + juce::String (best[3]));
    }

    // ---- Funken, Ringe, Punkte ----
    void clearFx() { parts.clear(); rings.clear(); pops.clear(); tailN = 0; shake = flash = 0.0f; bannerT = 9.0f; }
    void burst (V2 p, C4 col, int n, float speed, float life = 0.55f)
    {
        for (int i = 0; i < n && parts.size() < 380; ++i)
        {
            const float a = rnd.nextFloat() * 6.2831853f, s = speed * (0.25f + 0.75f * rnd.nextFloat());
            parts.push_back ({ p, { std::cos (a) * s, std::sin (a) * s }, 0.0f, life * (0.6f + 0.6f * rnd.nextFloat()), 1.4f + 2.4f * rnd.nextFloat(), col });
        }
    }
    void ring (V2 p, C4 col, float reach, float life = 0.5f) { if (rings.size() < 24) rings.push_back ({ p, 0.0f, life, reach, col }); }
    void pop (V2 p, const juce::String& t, C4 col) { if (pops.size() < 12) pops.push_back ({ p, 0.0f, t, col }); }
    void handle (const psy::xyz::play::FxList& fx, bool over)
    {
        for (int i = 0; i < fx.n; ++i)
        {
            const auto& e = fx.e[(size_t) i];
            switch (e.type)
            {
                case Ev::Eat:
                    if (game == GMaze) burst (e.at, gold(), 3, 0.16f, 0.25f);
                    else { burst (e.at, game == GSnake ? gold() : sky(), game == GSnake ? 22 : 12, 0.55f); ring (e.at, game == GSnake ? gold() : sky(), game == GSnake ? 0.20f : 0.12f); flash = std::max (flash, 0.45f); if (game == GSnake) pop (e.at, "+" + juce::String (e.points), gold()); }
                    break;
                case Ev::Bonus: burst (e.at, lilac(), 40, 0.8f, 0.8f); ring (e.at, lilac(), 0.34f, 0.7f); pop (e.at, "+" + juce::String (e.points), lilac()); flash = 1.0f; shake = std::max (shake, 0.35f); break;
                case Ev::Power: burst (e.at, lilac(), 34, 0.8f, 0.7f); ring (e.at, lilac(), 0.55f, 0.8f); flash = 1.0f; shake = std::max (shake, 0.3f); break;
                case Ev::Kill:
                {
                    const auto col = game == GMaze ? sky() : gold();
                    burst (e.at, col, 12 + std::min (18, e.points / 5), 0.75f, 0.7f); ring (e.at, col, 0.24f, 0.5f);
                    pop (e.at, "+" + juce::String (e.points), col); flash = std::max (flash, 0.6f); shake = std::max (shake, 0.35f);
                    break;
                }
                case Ev::Bounce: burst (e.at, ice(), 5, 0.3f, 0.3f); break;
                case Ev::Point:  burst (e.at, sky(), 36, 0.9f, 0.8f); ring (e.at, sky(), 0.4f, 0.7f); setBanner (U ("PUNKT!")); flash = 1.0f; tailN = 0; break;
                case Ev::Lost:   burst (e.at, coral(), 30, 0.8f, 0.7f); shake = 0.6f; tailN = 0; break;
                case Ev::Hurt:   burst (e.at, coral(), 50, 1.0f, 1.0f); burst (e.at, accent(), 30, 0.7f, 0.9f); ring (e.at, coral(), 0.5f, 0.8f); shake = 1.0f; flash = 1.0f; tailN = 0; break;
                case Ev::Level:  setBanner ((game == GAsteroids ? U ("WELLE ") : U ("LEVEL ")) + juce::String (e.points)); flash = 1.0f; tailN = 0; break;
                case Ev::ExtraLife: pop (e.at, U ("+1 LEBEN"), mint()); break;
                case Ev::Over:   break;
                case Ev::None:   break;
            }
        }
        if (over && phase == Playing) { phase = Over; overFor = 0.0f; bannerT = 9.0f; saveRecord(); }
        const V2 head { hold.x, hold.y };
        if (game == GPong || game == GMaze)
        {
            if (tailN < (int) tail.size()) tail[(size_t) tailN++] = head;
            else { std::rotate (tail.begin(), tail.begin() + 1, tail.end()); tail.back() = head; }
        }
    }
    void setBanner (const juce::String& t) { banner = t; bannerT = 0.0f; }
    void animate (float dt, float bps)
    {
        time += dt; demoBeat += (double) (dt * bps); bannerT += dt;
        shake *= std::exp (-dt / 0.13f); flash *= std::exp (-dt / 0.16f);
        const float drag = std::exp (-2.6f * dt);
        for (auto& p : parts) { p.age += dt; p.p.x += p.v.x * dt; p.p.y += p.v.y * dt; p.v.x *= drag; p.v.y *= drag; }
        for (auto& r : rings) r.age += dt;
        for (auto& p : pops) p.age += dt;
        parts.erase (std::remove_if (parts.begin(), parts.end(), [] (const Part& p) { return p.age >= p.life; }), parts.end());
        rings.erase (std::remove_if (rings.begin(), rings.end(), [] (const Ring& r) { return r.age >= r.life; }), rings.end());
        pops.erase (std::remove_if (pops.begin(), pops.end(), [] (const Pop& p) { return p.age >= 0.9f; }), pops.end());
    }

    // ---- Leuchten: ein weicher Fleck je Farbe, einmal gerechnet ----
    void glow (juce::Graphics& g, juce::Point<float> c, float rad, C4 col, float alpha)
    {
        if (alpha < 0.01f) return;
        auto& im = glows[col.getARGB()];
        if (im.isNull())
        {
            im = juce::Image (juce::Image::ARGB, 96, 96, true);
            juce::Graphics q (im);
            juce::ColourGradient gr (col, 48.0f, 48.0f, col.withAlpha (0.0f), 96.0f, 48.0f, true);
            for (float t : { 0.15f, 0.3f, 0.45f, 0.6f, 0.8f }) gr.addColour ((double) t, col.withAlpha ((1.0f - t) * (1.0f - t)));
            q.setGradientFill (gr); q.fillEllipse (0.0f, 0.0f, 96.0f, 96.0f);
        }
        g.setOpacity (std::min (1.0f, alpha));
        g.drawImage (im, { c.x - rad, c.y - rad, 2.0f * rad, 2.0f * rad });
        g.setOpacity (1.0f);
    }
    static void dot (juce::Graphics& g, juce::Point<float> c, float r) { g.fillEllipse (c.x - r, c.y - r, 2.0f * r, 2.0f * r); }
    static void circle (juce::Graphics& g, juce::Point<float> c, float r, float w) { g.drawEllipse (c.x - r, c.y - r, 2.0f * r, 2.0f * r, w); }

    juce::Rectangle<float> screen() const { return field.expanded (4.0f); }
    // ---- Stehendes Bild: Bildschirm, Raster, Sterne, Wände ----
    void renderStill (int map, float scale)
    {
        stillMap = map; stillScale = scale;
        still = juce::Image (juce::Image::ARGB, std::max (8, juce::roundToInt (screen().getWidth() * scale)), std::max (8, juce::roundToInt (screen().getHeight() * scale)), true);
        juce::Graphics g (still);
        g.addTransform (juce::AffineTransform::translation (-screen().getX(), -screen().getY()).scaled (scale));
        const auto ac = accent();
        const C4 deep = C4 (0xff080c12);
        g.setColour (C4 (0xff030508)); g.fillRoundedRectangle (field.expanded (3.0f), 12.0f);
        juce::Path clip; clip.addRoundedRectangle (field, 9.0f);
        g.reduceClipRegion (clip);
        juce::ColourGradient bg (deep.interpolatedWith (ac, 0.11f), field.getCentreX(), field.getCentreY(), deep.interpolatedWith (ac, 0.015f), field.getX(), field.getY(), true);
        g.setGradientFill (bg); g.fillRect (field);
        const float w = field.getWidth();
        if (game == GSnake)
        {
            const int n = psy::xyz::play::SnakeGame::N; const float c = w / (float) n;
            for (int i = 1; i < n; ++i)
            {
                g.setColour (ac.withAlpha (i % 4 == 0 ? 0.11f : 0.045f));
                g.fillRect (field.getX() + c * (float) i - 0.5f, field.getY(), 1.0f, w); g.fillRect (field.getX(), field.getY() + c * (float) i - 0.5f, w, 1.0f);
            }
            g.setColour (ac.withAlpha (0.30f));
            for (int i = 4; i < n; i += 4) for (int k = 4; k < n; k += 4) dot (g, { field.getX() + c * (float) i, field.getY() + c * (float) k }, 1.5f);
        }
        else if (game == GMaze)
        {
            namespace arc = psy::xyz::arcade;
            const float c = w / (float) arc::mazeN;
            // jedes Labyrinth hat seinen Farbton
            static const juce::uint32 hue[] = { 0xff5b8dff, 0xffb58cff, 0xff3fd6c0, 0xffff8fb0 };
            const C4 tone (hue[(size_t) juce::jlimit (0, 3, map)]);
            auto pt = [&] (int x, int y) { return juce::Point<float> (field.getX() + ((float) x + 0.5f) * c, field.getY() + ((float) y + 0.5f) * c); };
            juce::Path walls;
            for (int y = 0; y < arc::mazeN; ++y)
                for (int x = 0; x < arc::mazeN; ++x)
                {
                    if (arc::mazeOpen (x, y, map)) continue;
                    if (x + 1 < arc::mazeN && ! arc::mazeOpen (x + 1, y, map)) { walls.startNewSubPath (pt (x, y)); walls.lineTo (pt (x + 1, y)); }
                    if (y + 1 < arc::mazeN && ! arc::mazeOpen (x, y + 1, map)) { walls.startNewSubPath (pt (x, y)); walls.lineTo (pt (x, y + 1)); }
                }
            auto stroke = [&] (float width, C4 col) { g.setColour (col); g.strokePath (walls, juce::PathStrokeType (width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); };
            const C4 base = deep.interpolatedWith (tone, 0.10f);
            stroke (c * 0.92f, base);                                        // weicher Schein
            stroke (c * 0.70f, deep.interpolatedWith (tone, 0.62f));         // Kante
            stroke (c * 0.70f - 3.0f, deep.interpolatedWith (tone, 0.20f));  // Fläche
            stroke (c * 0.26f, deep.interpolatedWith (tone, 0.29f));         // Licht in der Mitte
            stroke (1.2f, deep.interpolatedWith (tone, 0.55f));
        }
        else if (game == GAsteroids)
        {
            for (juce::uint32 i = 0; i < 170; ++i)
            {
                const float b = psy::xyz::rnd01 (31u, i), s = 0.7f + 1.5f * b * b;
                g.setColour ((i % 7 == 0 ? ac : ice()).withAlpha (0.10f + 0.5f * b * b * b));
                dot (g, { field.getX() + w * psy::xyz::rnd01 (32u, i), field.getY() + w * psy::xyz::rnd01 (33u, i) }, s * 0.5f);
            }
        }
        else
        {
            g.setColour (ac.withAlpha (0.05f));
            for (int i = 1; i < 12; ++i) { g.fillRect (field.getX() + w * (float) i / 12.0f, field.getY(), 1.0f, w); g.fillRect (field.getX(), field.getY() + w * (float) i / 12.0f, w, 1.0f); }
            g.setColour (ac.withAlpha (0.30f));
            for (int i = 0; i < 17; ++i) g.fillRoundedRectangle (field.getCentreX() - 1.5f, field.getY() + w * ((float) i + 0.25f) / 17.0f, 3.0f, w * 0.5f / 17.0f, 1.5f);
            circle (g, field.getCentre(), w * 0.13f, 1.5f);
        }
        g.setGradientFill (juce::ColourGradient (juce::Colours::transparentBlack, field.getCentreX(), field.getCentreY(), juce::Colours::black.withAlpha (0.38f), field.getX(), field.getY(), true));
        g.fillRect (field);
    }

    // ================================================================= SNAKE
    void drawSnake (juce::Graphics& g, const psy::xyz::play::SnakeScene& s)
    {
        const float c = field.getWidth() / (float) s.grid;
        auto cp = [&] (V2 q) { return juce::Point<float> (field.getX() + (q.x + 0.5f) * c, field.getBottom() - (q.y + 0.5f) * c); };
        const float k = std::min (c, field.getWidth() / 13.0f);              // Figurengröße (in der Automatik sind die Felder größer)
        // Futter: ein Kristall mit Umlaufbahn, pulst im Takt
        for (int i = s.numFood - 1; i >= 0; --i)
        {
            const auto p = cp (s.food[(size_t) i]); const float a = i == 0 ? 1.0f : 0.35f, r = k * (0.27f + 0.05f * pulse);
            glow (g, p, k * (1.25f + 0.35f * pulse), gold(), 0.50f * a);
            gem (g, p, r, gold(), a, time * 1.4f);
            g.setColour (gold().withAlpha (0.55f * a)); circle (g, p, k * 0.44f, 1.1f);
            const float o = time * 3.2f; g.setColour (ice().withAlpha (0.9f * a)); dot (g, { p.x + std::cos (o) * k * 0.44f, p.y + std::sin (o) * k * 0.44f }, 1.8f);
        }
        if (s.bonusOn && (s.bonusLeft > 0.25f || std::fmod (time * 6.0f, 1.0f) < 0.6f))
        {
            const auto p = cp (s.bonus);
            glow (g, p, k * 1.8f, lilac(), 0.65f); gem (g, p, k * 0.36f, lilac(), 1.0f, -time * 2.0f);
            juce::Path arcP; arcP.addCentredArc (p.x, p.y, k * 0.58f, k * 0.58f, 0.0f, 0.0f, 6.2831853f * s.bonusLeft, true);
            g.setColour (lilac()); g.strokePath (arcP, juce::PathStrokeType (2.0f));
        }
        if (s.n < 2 || (s.dead && s.deadT > 0.85f)) return;
        // Körper: Linienzug weich abrunden (Mittel über ein kurzes Stück), dann vom Schwanz zum Kopf dicker und heller werdende Scheiben
        std::array<float, psy::xyz::play::snakeMaxPoints> cum {}; float total = 0.0f;
        for (int i = 1; i < s.n; ++i) { total += std::hypot (s.pt[(size_t) i].x - s.pt[(size_t) (i - 1)].x, s.pt[(size_t) i].y - s.pt[(size_t) (i - 1)].y); cum[(size_t) i] = total; }
        auto raw = [&] (float d, int& seg)
        {
            d = juce::jlimit (0.0f, total, d);
            while (seg > 0 && cum[(size_t) seg] > d) --seg;
            while (seg < s.n - 2 && cum[(size_t) (seg + 1)] < d) ++seg;
            const float len = cum[(size_t) (seg + 1)] - cum[(size_t) seg], t = len > 1.0e-5f ? (d - cum[(size_t) seg]) / len : 0.0f;
            const V2 a = s.pt[(size_t) seg], b = s.pt[(size_t) (seg + 1)];
            return V2 { a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t };
        };
        int s0 = 0, s1 = 0, s2 = 0;
        auto smooth = [&] (float d)
        {
            const float w = std::min ({ 0.34f, d, total - d });
            const V2 a = raw (d - w, s0), b = raw (d, s1), e = raw (d + w, s2);
            return V2 { (a.x + b.x + e.x) / 3.0f, (a.y + b.y + e.y) / 3.0f };
        };
        const float fade = s.dead ? 1.0f - s.deadT : 1.0f;
        const C4 hot = s.dead ? coral() : mint(), cold = s.dead ? C4 (0xff5a2230) : C4 (0xff0f6f78);
        const float unitLen = k / c;                                          // eine Figurenbreite in Feldern (Automatik: größere Felder)
        const float stepD = 0.16f * unitLen; const int n = std::max (2, (int) (total / stepD));
        juce::Path spine;
        for (int i = 0; i <= n; ++i) { const auto p = cp (smooth (total * (float) i / (float) n)); if (i == 0) spine.startNewSubPath (p); else spine.lineTo (p); }
        const auto curved = juce::PathStrokeType::curved; const auto round = juce::PathStrokeType::rounded;
        for (float gw : { 1.70f, 1.45f, 1.20f, 0.98f, 0.82f }) { g.setColour (hot.withAlpha (0.035f * fade)); g.strokePath (spine, juce::PathStrokeType (k * gw, curved, round)); }
        s0 = s1 = s2 = 0;
        std::array<juce::Point<float>, 1024> pts; const int m = std::min (1023, n);
        for (int i = 0; i <= m; ++i) pts[(size_t) i] = cp (smooth (total * (float) i / (float) m));
        auto width = [&] (float d) { return k * 0.35f * std::min (1.0f, 0.30f + (total - d) / (3.2f * unitLen)) * (1.0f + 0.05f * std::sin (d * 2.4f - time * 9.0f)); };
        g.setColour (C4 (0xff04100f).withAlpha (fade));
        for (int i = m; i >= 0; --i) dot (g, pts[(size_t) i], width (total * (float) i / (float) m) + 1.6f);
        for (int i = m; i >= 0; --i)
        {
            const float d = total * (float) i / (float) m, f = std::exp (-d / 9.0f);
            // eine Lichtwelle läuft vom Kopf zum Schwanz, wenn im Takt gefressen wird
            const float wave = std::max (0.0f, 1.0f - std::abs (std::fmod (d - time * 7.0f + 700.0f, 7.0f) - 3.5f) / 1.1f);
            g.setColour (cold.interpolatedWith (hot, juce::jlimit (0.0f, 1.0f, 0.22f + 0.72f * f + 0.25f * wave)).withAlpha (fade));
            dot (g, pts[(size_t) i], width (d));
        }
        for (float d = 0.9f * unitLen; d < total - 0.35f * unitLen; d += 0.5f * unitLen)                    // Schuppen: kleine helle Rauten auf dem Rücken
        {
            const auto p = pts[(size_t) juce::jlimit (0, m, (int) (d / std::max (0.01f, total) * (float) m))];
            const float r = width (d) * 0.42f;
            juce::Path q; q.startNewSubPath (p.x, p.y - r); q.lineTo (p.x + r, p.y); q.lineTo (p.x, p.y + r); q.lineTo (p.x - r, p.y); q.closeSubPath();
            g.setColour (C4 (0xffd8fff0).withAlpha (fade * (0.20f + 0.45f * std::exp (-d / 10.0f)))); g.fillPath (q);
        }
        // Kopf
        const auto h = pts[0]; const auto b = pts[(size_t) std::min (m, 3)];
        const float ang = h.getDistanceFrom (b) > 0.5f ? std::atan2 (h.y - b.y, h.x - b.x) : std::atan2 (-s.dir.y, s.dir.x);
        glow (g, h, k * 2.1f, hot, 0.42f * fade);
        juce::Graphics::ScopedSaveState st (g);
        g.addTransform (juce::AffineTransform::scale (k).rotated (ang).translated (h.x, h.y));
        g.setOpacity (fade);
        if (std::fmod (time, 1.7f) < 0.28f)                                   // Zunge
        {
            juce::Path t; t.startNewSubPath (0.42f, 0.0f); t.lineTo (0.72f, 0.0f); t.lineTo (0.86f, -0.09f); t.startNewSubPath (0.72f, 0.0f); t.lineTo (0.86f, 0.09f);
            g.setColour (coral().withAlpha (fade)); g.strokePath (t, juce::PathStrokeType (0.05f));
        }
        juce::Path headP; headP.startNewSubPath (-0.42f, -0.28f); headP.quadraticTo (0.0f, -0.56f, 0.34f, -0.27f); headP.quadraticTo (0.58f, 0.0f, 0.34f, 0.27f); headP.quadraticTo (0.0f, 0.56f, -0.42f, 0.28f); headP.closeSubPath();
        g.setColour (C4 (0xff04100f).withAlpha (fade)); g.strokePath (headP, juce::PathStrokeType (0.10f));
        g.setGradientFill (juce::ColourGradient (C4 (0xffd6fff0).withAlpha (fade), 0.12f, -0.10f, hot.withAlpha (fade), -0.35f, 0.35f, true)); g.fillPath (headP);
        const bool blink = std::fmod (time, 3.3f) < 0.10f;
        for (float e : { -1.0f, 1.0f })
        {
            g.setColour (C4 (0xff06201c).withAlpha (fade));
            if (blink) g.fillEllipse (0.02f, e * 0.22f - 0.02f, 0.24f, 0.04f);
            else { g.fillEllipse (0.01f, e * 0.22f - 0.13f, 0.26f, 0.26f); g.setColour (juce::Colours::white.withAlpha (fade)); g.fillEllipse (0.14f, e * 0.22f - 0.09f, 0.09f, 0.09f); }
        }
    }
    static void gem (juce::Graphics& g, juce::Point<float> p, float r, C4 col, float a, float spin)
    {
        const float w = r * (0.62f + 0.30f * std::abs (std::cos (spin)));     // dreht sich um die Hochachse
        juce::Path l, q; l.startNewSubPath (p.x, p.y - r); l.lineTo (p.x - w, p.y); l.lineTo (p.x, p.y + r); l.closeSubPath();
        q.startNewSubPath (p.x, p.y - r); q.lineTo (p.x + w, p.y); q.lineTo (p.x, p.y + r); q.closeSubPath();
        g.setColour (col.brighter (0.7f).withAlpha (a)); g.fillPath (l);
        g.setColour (col.withAlpha (a)); g.fillPath (q);
    }

    // ================================================================= MAZE
    void drawMaze (juce::Graphics& g, const psy::xyz::play::MazeScene& s)
    {
        namespace arc = psy::xyz::arcade; namespace pl = psy::xyz::play;
        const float c = field.getWidth() / (float) arc::mazeN;
        auto cp = [&] (V2 q) { return juce::Point<float> (field.getX() + (q.x + 0.5f) * c, field.getY() + (q.y + 0.5f) * c); };
        const float dr = c * (0.062f + 0.012f * pulse);
        juce::Path dots;
        for (int r = 0; r < arc::mazeN; ++r) for (int x = 0; x < arc::mazeN; ++x)
            if (s.dot[(size_t) (r * arc::mazeN + x)]) { const auto p = cp ({ (float) x, (float) r }); dots.addEllipse (p.x - dr, p.y - dr, 2.0f * dr, 2.0f * dr); }
        g.setColour (C4 (0xffffe3a0)); g.fillPath (dots);
        for (int i = 0; i < pl::numOrbs; ++i)
        {
            if (! s.orb[(size_t) i]) continue;
            const auto p = cp (pl::orbCell (i));
            glow (g, p, c * (0.95f + 0.45f * pulse), lilac(), 0.75f);
            g.setColour (C4 (0xffe9dcff)); dot (g, p, c * (0.17f + 0.03f * pulse));
            g.setColour (lilac()); circle (g, p, c * 0.31f, 1.4f);
            for (int k = 0; k < 3; ++k) { const float a = time * 2.4f + 2.0944f * (float) k; dot (g, { p.x + std::cos (a) * c * 0.31f, p.y + std::sin (a) * c * 0.31f }, 1.9f); }
        }
        const bool powered = s.power > 0.0f;
        // Schweif des Aliens
        if (! s.dead && tailN > 2 && phase != Ready)
            for (int i = 0; i < tailN - 1; i += 2) { const float f = (float) i / (float) tailN; g.setColour ((powered ? lilac() : lime()).withAlpha (0.20f * f * f)); dot (g, at (tail[(size_t) i]), c * 0.34f * f); }
        for (int i = 0; i < pl::numHunters; ++i) drawHunter (g, i, cp (s.hunter[(size_t) i].p), c, s.hunter[(size_t) i], s.power, s.player);
        if (! s.dead || s.deadT < 0.5f) drawAlien (g, cp (s.player), c * (s.dead ? 1.0f - 2.0f * s.deadT : 1.0f), s.playerDir, s.dead, powered);
    }
    // Das Alien: runder Kopf mit zwei großen schrägen Augen, Fühler, drei kleine Beine. Der Mund kaut beim Laufen.
    void drawAlien (juce::Graphics& g, juce::Point<float> p, float c, V2 dir, bool dead, bool powered)
    {
        if (c < 1.0f) return;
        const C4 body = dead ? coral() : lime();
        glow (g, p, c * (powered ? 1.75f : 1.25f), powered ? lilac() : body, powered ? 0.75f : 0.45f);
        juce::Graphics::ScopedSaveState st (g);
        const float hop = std::abs (std::sin (time * 13.0f)) * 0.05f;
        g.addTransform (juce::AffineTransform::scale (c * 0.96f).rotated (dir.x * 0.10f).translated (p.x, p.y - hop * c));
        const C4 dark = C4 (0xff17240a);
        for (int i = -1; i <= 1; ++i) { const float s = std::sin (time * 13.0f + (float) i * 2.1f) * 0.05f; g.setColour (body.darker (0.35f)); g.fillRoundedRectangle ((float) i * 0.19f - 0.065f + s, 0.20f, 0.13f, 0.24f, 0.06f); }
        for (float e : { -1.0f, 1.0f })
        {
            juce::Path a; a.startNewSubPath (e * 0.13f, -0.28f); a.quadraticTo (e * 0.17f, -0.46f, e * 0.31f + std::sin (time * 7.0f) * 0.03f - dir.x * 0.05f, -0.50f);
            g.setColour (body); g.strokePath (a, juce::PathStrokeType (0.05f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (powered ? C4 (0xffe9dcff) : ice()); g.fillEllipse (e * 0.31f + std::sin (time * 7.0f) * 0.03f - dir.x * 0.05f - 0.06f, -0.56f, 0.12f, 0.12f);
        }
        juce::Path h; h.startNewSubPath (-0.37f, 0.02f); h.cubicTo (-0.37f, -0.48f, 0.37f, -0.48f, 0.37f, 0.02f); h.cubicTo (0.37f, 0.40f, -0.37f, 0.40f, -0.37f, 0.02f); h.closeSubPath();
        g.setColour (dark); g.strokePath (h, juce::PathStrokeType (0.09f));
        g.setGradientFill (juce::ColourGradient (body.brighter (0.8f), -0.08f, -0.25f, body.darker (0.12f), 0.20f, 0.40f, true)); g.fillPath (h);
        const float ex = dir.x * 0.07f, ey = -dir.y * 0.0f + (dir.y > 0.5f ? 0.05f : dir.y < -0.5f ? -0.05f : 0.0f);
        for (float e : { -1.0f, 1.0f })
        {
            juce::Path eye; eye.addEllipse (-0.105f, -0.145f, 0.21f, 0.29f); eye.applyTransform (juce::AffineTransform::rotation (e * -0.42f).translated (e * 0.165f + ex, -0.07f + ey));
            g.setColour (dark); g.fillPath (eye);
            g.setColour (juce::Colours::white); g.fillEllipse (e * 0.165f + ex + 0.0f, -0.15f + ey, 0.075f, 0.075f);
        }
        const float chew = 0.03f + 0.07f * std::abs (std::sin (time * 13.0f));
        g.setColour (dark); g.fillEllipse (ex - 0.07f, 0.17f - chew * 0.5f + ey, 0.14f, chew);
    }
    // Drei Jäger mit eigener Gestalt: Untertasse, Qualle, Stachelkugel
    void drawHunter (juce::Graphics& g, int i, juce::Point<float> p, float c, const psy::xyz::play::MazeScene::HunterView& h, float power, V2 target)
    {
        using MS = psy::xyz::play::MazeScene;
        const bool scared = h.state == MS::Scared, eyes = h.state == MS::Eyes;
        const bool blink = scared && power < 0.28f && std::fmod (time * 6.0f, 1.0f) < 0.5f;
        const C4 own = i == 0 ? coral() : i == 1 ? C4 (0xffff8be0) : C4 (0xff5fe3ff);
        const C4 col = scared ? (blink ? ice() : C4 (0xff4a6bff)) : own;
        const C4 dark = C4 (0xff0c0d1c);
        const float lx = juce::jlimit (-1.0f, 1.0f, (target.x - h.p.x) * 0.5f), ly = juce::jlimit (-1.0f, 1.0f, (target.y - h.p.y) * 0.5f);
        if (! eyes) glow (g, p, c * 1.2f, scared ? C4 (0xff4a6bff) : own, scared ? 0.35f : 0.55f);
        juce::Graphics::ScopedSaveState st (g);
        g.addTransform (juce::AffineTransform::scale (c * 0.96f).translated (p.x + (scared ? std::sin (time * 40.0f) * 0.8f : 0.0f), p.y + std::sin (time * 5.0f + (float) i * 2.0f) * c * 0.03f));
        auto eyeBall = [&] (float x, float y, float r)
        {
            g.setColour (juce::Colours::white); g.fillEllipse (x - r, y - r, 2.0f * r, 2.0f * r);
            g.setColour (dark); g.fillEllipse (x + lx * r * 0.42f - r * 0.55f, y + ly * r * 0.42f - r * 0.55f, r * 1.1f, r * 1.1f);
        };
        if (eyes) { g.setOpacity (0.9f); eyeBall (-0.13f, -0.04f, 0.11f); eyeBall (0.13f, -0.04f, 0.11f); return; }
        auto fill = [&] (const juce::Path& q) { g.setColour (dark); g.strokePath (q, juce::PathStrokeType (0.09f)); g.setGradientFill (juce::ColourGradient (col.brighter (0.6f), -0.1f, -0.3f, col.darker (0.25f), 0.2f, 0.4f, true)); g.fillPath (q); };
        juce::Path q;
        if (i == 0)
        {
            juce::Path dome; dome.addEllipse (-0.22f, -0.38f, 0.44f, 0.46f);
            g.setColour (dark); g.strokePath (dome, juce::PathStrokeType (0.08f)); g.setColour (ice().withAlpha (0.92f)); g.fillPath (dome);
            if (! scared) { g.setColour (dark); g.fillEllipse (-0.09f + lx * 0.07f, -0.24f + ly * 0.04f, 0.18f, 0.18f); g.setColour (own); g.fillEllipse (-0.04f + lx * 0.09f, -0.19f + ly * 0.05f, 0.08f, 0.08f); }
            q.addEllipse (-0.44f, -0.08f, 0.88f, 0.34f); fill (q);
            for (int k = 0; k < 5; ++k) { const bool on = ((int) (time * 8.0f) + k) % 5 < 2; g.setColour (on ? gold() : dark.withAlpha (0.7f)); g.fillEllipse (-0.34f + 0.145f * (float) k, 0.045f + 0.03f * (2.0f - std::abs ((float) k - 2.0f)), 0.10f, 0.10f); }
        }
        else if (i == 1)
        {
            for (int k = 0; k < 4; ++k)
            {
                juce::Path t; const float x = -0.24f + 0.16f * (float) k; t.startNewSubPath (x, 0.08f);
                for (int j = 1; j <= 5; ++j) t.lineTo (x + std::sin (time * 9.0f + (float) j * 1.1f + (float) k) * 0.045f, 0.08f + 0.075f * (float) j);
                g.setColour (col.withAlpha (0.9f)); g.strokePath (t, juce::PathStrokeType (0.065f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
            q.startNewSubPath (-0.38f, 0.10f); q.cubicTo (-0.40f, -0.52f, 0.40f, -0.52f, 0.38f, 0.10f); q.quadraticTo (0.19f, 0.20f, 0.0f, 0.10f); q.quadraticTo (-0.19f, 0.20f, -0.38f, 0.10f); q.closeSubPath(); fill (q);
        }
        else
        {
            for (int k = 0; k < 20; ++k) { const float a = 6.2831853f * (float) k / 20.0f + time * 1.3f, r = k % 2 == 0 ? 0.45f : 0.29f; const juce::Point<float> e (std::cos (a) * r, std::sin (a) * r); if (k == 0) q.startNewSubPath (e); else q.lineTo (e); }
            q.closeSubPath(); fill (q);
        }
        if (scared)
        {
            const C4 ink = blink ? coral() : ice(); const float y = i == 0 ? -0.19f : -0.08f;
            g.setColour (i == 0 ? dark : ink); g.fillEllipse (-0.16f, y - 0.05f, 0.10f, 0.10f); g.fillEllipse (0.06f, y - 0.05f, 0.10f, 0.10f);
            if (i != 0) { juce::Path z; z.startNewSubPath (-0.18f, 0.08f); for (int k = 1; k <= 6; ++k) z.lineTo (-0.18f + 0.06f * (float) k, k % 2 ? 0.02f : 0.08f); g.strokePath (z, juce::PathStrokeType (0.04f)); }
        }
        else if (i == 1) { eyeBall (-0.13f, -0.10f, 0.105f); eyeBall (0.13f, -0.10f, 0.105f); }
        else if (i == 2) eyeBall (0.0f, 0.0f, 0.17f);
    }

    // ================================================================= ASTEROIDS
    void drawAsteroids (juce::Graphics& g, const psy::xyz::play::AsteroidsScene& s, bool self)
    {
        namespace arc = psy::xyz::arcade;
        const float w = field.getWidth();
        auto fp = [&] (V2 p) { return juce::Point<float> (field.getX() + p.x * w, field.getBottom() - p.y * w); };
        for (int i = 0; i < s.numRocks; ++i)
        {
            const auto& rk = s.rocks[(size_t) i];
            const float rad = rk.radius * w, spin = time * (0.25f + 0.12f * (float) (rk.id % 3u)) * (rk.id % 2u == 0 ? 1.0f : -1.0f);
            for (int ox = -1; ox <= 1; ++ox) for (int oy = -1; oy <= 1; ++oy)       // am Rand auch gegenüber, damit nichts plötzlich auftaucht
            {
                const V2 p { rk.p.x + (float) ox, rk.p.y + (float) oy };
                if (p.x < -rk.radius || p.x > 1.0f + rk.radius || p.y < -rk.radius || p.y > 1.0f + rk.radius) continue;
                const auto c = fp (p);
                juce::Path rock; const int n = 13;
                for (int k = 0; k < n; ++k)
                {
                    const float a = spin + 6.2831853f * (float) k / (float) n, rr = rad * (0.78f + 0.26f * arc::rnd (rk.id * 31u + 7u, (juce::uint32) k));
                    const juce::Point<float> q (c.x + std::cos (a) * rr, c.y + std::sin (a) * rr);
                    if (k == 0) rock.startNewSubPath (q); else rock.lineTo (q);
                }
                rock.closeSubPath();
                const C4 stone = C4 (0xff8f7f9c).interpolatedWith (coral(), 0.25f * arc::rnd (rk.id, 3u));
                glow (g, c, rad * 1.9f, coral(), 0.10f);
                g.setGradientFill (juce::ColourGradient (stone.darker (0.55f), c.x - rad * 0.5f, c.y - rad * 0.6f, C4 (0xff14101c), c.x + rad * 0.7f, c.y + rad * 0.8f, false)); g.fillPath (rock);
                for (juce::uint32 k = 0; k < 3; ++k)
                {
                    const float a = spin + 6.28f * arc::rnd (rk.id + 9u, k), d = rad * (0.2f + 0.35f * arc::rnd (rk.id + 10u, k)), r = rad * (0.12f + 0.10f * arc::rnd (rk.id + 11u, k));
                    const juce::Point<float> q (c.x + std::cos (a) * d, c.y + std::sin (a) * d);
                    g.setColour (juce::Colours::black.withAlpha (0.35f)); dot (g, q, r); g.setColour (stone.withAlpha (0.45f)); circle (g, q, r, 1.0f);
                }
                g.setColour (stone.brighter (0.45f)); g.strokePath (rock, juce::PathStrokeType (1.7f, juce::PathStrokeType::curved));
            }
        }
        if (s.ufoOn)
        {
            const auto p = fp (s.ufo); glow (g, p, w * 0.075f, lilac(), 0.7f);
            juce::Graphics::ScopedSaveState st (g); g.addTransform (juce::AffineTransform::scale (w * 0.075f).translated (p.x, p.y));
            g.setColour (ice()); g.fillEllipse (-0.24f, -0.36f, 0.48f, 0.5f); g.setColour (lilac()); g.fillEllipse (-0.5f, -0.12f, 1.0f, 0.36f);
            for (int k = 0; k < 4; ++k) { g.setColour (((int) (time * 8.0f) + k) % 4 == 0 ? gold() : C4 (0xff2a1c48)); g.fillEllipse (-0.35f + 0.19f * (float) k, 0.0f, 0.12f, 0.12f); }
        }
        for (int i = 0; i < s.numShots; ++i)
        {
            const auto p = fp (s.shots[(size_t) i].p); const auto v = s.shots[(size_t) i].v; const float l = std::max (0.01f, std::hypot (v.x, v.y));
            glow (g, p, w * 0.028f, gold(), 0.8f);
            g.setColour (C4 (0xfffff4d0)); g.drawLine ({ p, { p.x - v.x / l * w * 0.022f, p.y + v.y / l * w * 0.022f } }, 2.6f);
        }
        if (! s.shipVisible) return;
        const auto c = fp (s.ship); const float len = w * 0.030f;
        glow (g, c, len * 2.8f, sky(), 0.40f);
        if (s.shipSafe) { g.setColour (sky().withAlpha (0.35f + 0.3f * std::sin (time * 12.0f))); circle (g, c, len * 1.7f, 1.6f); }
        juce::Graphics::ScopedSaveState st (g);
        g.addTransform (juce::AffineTransform::scale (len).rotated (-s.heading).translated (c.x, c.y));
        if (s.thrust > 0.05f)
        {
            const float f = s.thrust * (0.8f + 0.35f * std::sin (time * 50.0f));
            juce::Path fl; fl.startNewSubPath (-0.5f, -0.30f); fl.lineTo (-0.6f - 1.1f * f, 0.0f); fl.lineTo (-0.5f, 0.30f); fl.closeSubPath();
            g.setGradientFill (juce::ColourGradient (C4 (0xfffff1b8), -0.5f, 0.0f, coral().withAlpha (0.1f), -0.6f - 1.1f * f, 0.0f, false)); g.fillPath (fl);
        }
        juce::Path hull; hull.startNewSubPath (1.15f, 0.0f); hull.lineTo (-0.80f, -0.78f); hull.lineTo (-0.45f, 0.0f); hull.lineTo (-0.80f, 0.78f); hull.closeSubPath();
        g.setGradientFill (juce::ColourGradient (ice(), 0.6f, -0.3f, C4 (0xff2b6f9c), -0.6f, 0.5f, false)); g.fillPath (hull);
        g.setColour (self ? sky() : ice()); g.strokePath (hull, juce::PathStrokeType (0.13f, juce::PathStrokeType::curved));
        g.setColour (C4 (0xff0c2236)); g.fillEllipse (-0.10f, -0.17f, 0.50f, 0.34f);
    }

    // ================================================================= PONG
    void drawPong (juce::Graphics& g, const psy::xyz::play::PongScene& s, bool self)
    {
        const float w = field.getWidth(), pw = w * 0.020f, ph = w * psy::xyz::play::PongGame::half, br = w * 0.017f;
        // das Spielfeld -1..1 liegt etwas innen, damit Schläger und Ball ganz zu sehen sind
        const float inX = pw * 1.7f + br, inY = br;
        auto pp = [&] (V2 u) { return juce::Point<float> (field.getX() + inX + (u.x + 1.0f) * 0.5f * (w - 2.0f * inX), field.getBottom() - inY - (u.y + 1.0f) * 0.5f * (w - 2.0f * inY)); };
        g.setFont (Design::T::font (w * 0.19f, true));
        g.setColour (sky().withAlpha (0.20f));
        g.drawText (juce::String (s.scoreL), juce::Rectangle<float> (field.getX(), field.getY() + w * 0.05f, w * 0.5f, w * 0.2f), juce::Justification::centred);
        g.setColour (coral().withAlpha (0.20f));
        g.drawText (juce::String (s.scoreR), juce::Rectangle<float> (field.getCentreX(), field.getY() + w * 0.05f, w * 0.5f, w * 0.2f), juce::Justification::centred);
        for (int side = 0; side < 2; ++side)
        {
            const float y = pp ({ 0.0f, side == 0 ? s.padL : s.padR }).y, x = side == 0 ? field.getX() + pw * 1.1f : field.getRight() - pw * 1.1f, f = side == 0 ? s.flashL : s.flashR;
            const C4 col = (side == 0 ? sky() : coral());
            glow (g, { x, y }, ph * (0.85f + 0.3f * f), col, 0.40f + 0.5f * f);
            const juce::Rectangle<float> r (x - pw * 0.5f, y - ph * 0.5f, pw, ph);
            g.setGradientFill (juce::ColourGradient (col.brighter (0.5f + f), r.getX(), y, col, r.getRight(), y, false)); g.fillRoundedRectangle (r, pw * 0.5f);
        }
        if (! s.ballVisible) return;
        const auto b = pp (s.ball);
        if (self)
            for (int i = 1; i < tailN; ++i) { const float f = (float) i / (float) tailN; g.setColour (sky().interpolatedWith (ice(), f).withAlpha (0.30f * f * f)); dot (g, pp (tail[(size_t) i]), br * (0.35f + 0.6f * f)); }
        glow (g, b, br * 4.6f, sky(), 0.75f);
        g.setColour (juce::Colours::white); dot (g, b, br);
    }

    // ---- Funken, Ringe, aufsteigende Punkte ----
    void drawFx (juce::Graphics& g)
    {
        const float w = field.getWidth();
        for (auto& r : rings)
        {
            const float t = r.age / r.life, e = 1.0f - (1.0f - t) * (1.0f - t);
            g.setColour (r.col.withAlpha (0.8f * (1.0f - t))); circle (g, at (r.p), w * 0.5f * r.reach * e + 2.0f, 2.6f * (1.0f - t) + 0.4f);
        }
        for (auto& p : parts)
        {
            const float t = p.age / p.life; const auto c = at (p.p); const float s = p.size * (1.0f - t) + 0.4f;
            g.setColour (p.col.interpolatedWith (juce::Colours::white, 0.45f * (1.0f - t)).withAlpha (1.0f - t)); g.fillRect (c.x - s * 0.5f, c.y - s * 0.5f, s, s);
        }
        g.setFont (Design::T::font (15.0f, true));
        for (auto& p : pops)
        {
            const float t = p.age / 0.9f; auto c = at (p.p); c.y -= 14.0f + 26.0f * t;
            c.x = juce::jlimit (field.getX() + 40.0f, field.getRight() - 40.0f, c.x); c.y = std::max (field.getY() + 12.0f, c.y);
            const auto r = juce::Rectangle<float> (100.0f, 20.0f).withCentre (c);
            g.setColour (juce::Colours::black.withAlpha (0.7f * (1.0f - t))); g.drawText (p.text, r.translated (1.0f, 1.0f), juce::Justification::centred);
            g.setColour (p.col.withAlpha (1.0f - t * t)); g.drawText (p.text, r, juce::Justification::centred);
        }
    }
    void drawAim (juce::Graphics& g)      // wohin die Maus zeigt
    {
        if (phase != Playing || paused || game == GPong) return;
        const auto p = at (mouse); g.setColour (accent().withAlpha (0.55f));
        const float r = 7.0f; circle (g, p, r, 1.2f);
        for (int k = 0; k < 4; ++k) { const float a = 1.5707963f * (float) k; g.drawLine ({ { p.x + std::cos (a) * (r - 2.0f), p.y + std::sin (a) * (r - 2.0f) }, { p.x + std::cos (a) * (r + 4.0f), p.y + std::sin (a) * (r + 4.0f) } }, 1.2f); }
    }

    // ---- Start, Pause, Ende, Level ----
    void text (juce::Graphics& g, const juce::String& t, float y, float size, C4 col, bool bold = true, float kern = 0.06f)
    {
        g.setFont (Design::T::font (size, bold).withExtraKerningFactor (kern));
        const auto r = juce::Rectangle<float> (field.getX() + 10.0f, y - size, field.getWidth() - 20.0f, size * 2.0f);
        g.setColour (juce::Colours::black.withAlpha (0.55f * col.getFloatAlpha())); g.drawText (t, r.translated (0.0f, 1.5f), juce::Justification::centred);
        g.setColour (col); g.drawText (t, r, juce::Justification::centred);
    }
    void button (juce::Graphics& g, const juce::String& t, float y)
    {
        const auto r = juce::Rectangle<float> (field.getWidth() * 0.46f, 40.0f).withCentre ({ field.getCentreX(), y });
        glow (g, r.getCentre(), r.getWidth() * 0.62f, accent(), 0.20f + 0.18f * pulse);
        g.setColour (accent().withAlpha (0.88f + 0.12f * pulse)); g.fillRoundedRectangle (r, 20.0f);
        g.setColour (C4 (0xff0a1014)); g.setFont (Design::T::font (15.0f, true).withExtraKerningFactor (0.08f)); g.drawText (t, r, juce::Justification::centred);
    }
    void drawOverlay (juce::Graphics& g)
    {
        const float cy = field.getCentreY(), w = field.getWidth();
        if (phase == Ready)
        {
            static const char* how[][2] = { { "Maus rauf und runter = dein Schläger (links).", "Wer zuerst 7 Punkte hat, gewinnt." },
                                            { "Das Schiff fliegt zur Maus. Maustaste halten = Feuer.", "Maus nah am Schiff = im Stand zielen." },
                                            { "Die Schlange biegt zur Maus ab.", "Kristalle fressen, nicht in dich selbst laufen." },
                                            { "Das Alien läuft durch die Gänge zur Maus.", "Lila Kugel = jetzt jagst du die Jäger." } };
            g.setColour (C4 (0xff05080c).withAlpha (0.50f)); g.fillRoundedRectangle (field, 9.0f);
            glow (g, { field.getCentreX(), cy - w * 0.16f }, w * 0.42f, accent(), 0.22f);
            text (g, U (name (game)), cy - w * 0.17f, game == GMaze ? w * 0.082f : w * 0.115f, accent(), true, 0.10f);
            text (g, U (how[game][0]), cy - w * 0.035f, 14.5f, ice(), false, 0.0f);
            text (g, U (how[game][1]), cy + w * 0.010f, 14.5f, ice().withAlpha (0.8f), false, 0.0f);
            button (g, U ("KLICK = START"), cy + w * 0.12f);
            if (game != GPong && record (game) > 0) text (g, U ("REKORD  ") + juce::String (record (game)), cy + w * 0.21f, 13.0f, gold());
        }
        else if (phase == Over)
        {
            const float a = std::min (1.0f, overFor * 2.5f);
            g.setColour (C4 (0xff05080c).withAlpha (0.66f * a)); g.fillRoundedRectangle (field, 9.0f);
            const bool won = game == GPong && pong.scoreL > pong.scoreR;
            text (g, game == GPong ? (won ? U ("GEWONNEN!") : U ("VERLOREN")) : U ("GAME OVER"), cy - w * 0.17f, w * 0.095f, (won ? mint() : coral()).withAlpha (a), true, 0.08f);
            text (g, game == GPong ? juce::String (pong.scoreL) + " : " + juce::String (pong.scoreR) : juce::String (score()), cy - w * 0.045f, w * 0.075f, ice().withAlpha (a));
            if (newRecord) text (g, U ("NEUER REKORD!"), cy + w * 0.035f, 16.0f, gold().withAlpha (a * (0.6f + 0.4f * std::sin (time * 9.0f))));
            else if (game != GPong) text (g, U ("REKORD  ") + juce::String (record (game)), cy + w * 0.035f, 13.0f, gold().withAlpha (a * 0.85f));
            if (overFor > 0.6f) button (g, U ("KLICK = NOCHMAL"), cy + w * 0.13f);
        }
        else if (paused)
        {
            g.setColour (C4 (0xff05080c).withAlpha (0.60f)); g.fillRoundedRectangle (field, 9.0f);
            text (g, U ("PAUSE"), cy - 18.0f, w * 0.085f, ice(), true, 0.12f);
            text (g, U ("Maus zurück ins Feld = weiter"), cy + w * 0.055f, 14.5f, accent(), false, 0.0f);
        }
        else if (bannerT < 1.1f)
        {
            const float t = bannerT / 1.1f, a = t < 0.65f ? 1.0f : (1.0f - t) / 0.35f, in = 1.0f - std::exp (-t * 14.0f);
            text (g, banner, cy, w * 0.085f * (1.5f - 0.5f * in), accent().withAlpha (a * in), true, 0.10f);
        }
    }

    // ---- Kopfzeile ----
    static juce::Path heart (juce::Point<float> c, float r)
    {
        juce::Path p; p.startNewSubPath (c.x, c.y + r * 0.95f);
        p.cubicTo (c.x - r * 1.7f, c.y - r * 0.15f, c.x - r * 0.75f, c.y - r * 1.35f, c.x, c.y - r * 0.40f);
        p.cubicTo (c.x + r * 0.75f, c.y - r * 1.35f, c.x + r * 1.7f, c.y - r * 0.15f, c.x, c.y + r * 0.95f); p.closeSubPath(); return p;
    }
    void drawHud (juce::Graphics& g, bool autoRun)
    {
        const auto r = juce::Rectangle<float> (field.getX(), area.getY(), field.getWidth(), field.getY() - area.getY() - 5.0f);
        g.setFont (Design::T::font (14.0f, true).withExtraKerningFactor (0.08f)); g.setColour (accent());
        g.drawText (U (name (game)), r, juce::Justification::centredLeft);
        if (autoRun)
        {
            g.setColour (ice().withAlpha (0.6f)); g.setFont (Design::T::font (11.0f, true).withExtraKerningFactor (0.08f));
            g.drawText (U ("LÄUFT IM TAKT  ·  KLICK = SELBER SPIELEN"), r, juce::Justification::centredRight);
            return;
        }
        if (phase == Ready) return;
        if (game == GPong)
        {
            g.setFont (Design::T::font (13.0f, true)); g.setColour (ice());
            g.drawText (U ("DU  ") + juce::String (pong.scoreL) + "  :  " + juce::String (pong.scoreR) + U ("  COMPUTER"), r, juce::Justification::centredRight);
            return;
        }
        // Mitte: Punkte (Zahlen fester Breite), dazu Level und Power-Balken
        const float cx = r.getCentreX() + 16.0f;
        g.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 17.0f, juce::Font::bold))); g.setColour (ice());
        g.drawText (juce::String (score()).paddedLeft ('0', 6), juce::Rectangle<float> (90.0f, r.getHeight()).withCentre ({ cx, r.getCentreY() }), juce::Justification::centred);
        const int lv = game == GAsteroids ? ast.wave : game == GSnake ? snake.level() : maze.level, lives = game == GAsteroids ? ast.lives : game == GSnake ? snake.lives : maze.lives;
        const float power = game == GMaze ? maze.powerBeats / maze.powerTime() : 0.0f;
        const auto side = juce::Rectangle<float> (cx + 52.0f, r.getY(), 100.0f, r.getHeight());
        if (power > 0.0f)
            for (int k = 0; k < 4; ++k)
            {
                const auto b = juce::Rectangle<float> (14.0f, 6.0f).withCentre ({ side.getX() + 10.0f + 17.0f * (float) k, side.getCentreY() });
                g.setColour (lilac().withAlpha (0.20f)); g.fillRoundedRectangle (b, 3.0f);
                const float f = juce::jlimit (0.0f, 1.0f, power * 4.0f - (float) k); if (f > 0.02f) { g.setColour (lilac()); g.fillRoundedRectangle (b.withWidth (std::max (5.0f, b.getWidth() * f)), 3.0f); }
            }
        else { g.setFont (Design::T::font (11.0f, true)); g.setColour (ice().withAlpha (0.55f)); g.drawText ((game == GAsteroids ? U ("WELLE ") : U ("LEVEL ")) + juce::String (lv), side, juce::Justification::centredLeft); }
        for (int k = 0; k < std::max (3, lives); ++k)
        {
            const auto h = heart ({ r.getRight() - 9.0f - 19.0f * (float) k, r.getCentreY() }, 6.2f);
            if (k < lives) { g.setColour (accent()); g.fillPath (h); } else { g.setColour (accent().withAlpha (0.30f)); g.strokePath (h, juce::PathStrokeType (1.1f)); }
        }
    }

    // ---- Lineale: X unten, Y links, Z rechts – der Knopf wandert mit der Figur ----
    void drawRulers (juce::Graphics& g, V3 u, float z, bool live)
    {
        using namespace Design;
        const float a = live ? 1.0f : 0.45f;
        const C4 cx = C::accent, cy = C::mod, cz = C::play;
        const float yb = field.getBottom() + 15.0f, xl = field.getX() - 15.0f, xr = field.getRight() + 15.0f;
        auto knob = [&] (juce::Point<float> p, C4 col, const char* t)
        {
            glow (g, p, 17.0f, col, 0.45f * a); g.setColour (col.withMultipliedAlpha (a)); dot (g, p, 8.0f);
            g.setColour (C4 (0xff0b1016)); g.setFont (T::font (10.5f, true)); g.drawText (t, juce::Rectangle<float> (16.0f, 16.0f).withCentre (p), juce::Justification::centred);
        };
        auto line = [&] (juce::Point<float> p, juce::Point<float> q, C4 col)
        {
            g.setColour (col.withAlpha (0.35f * a)); g.drawLine ({ p, q }, 1.4f);
            for (int i = 0; i <= 4; ++i) { const auto m = p + (q - p) * ((float) i * 0.25f); g.setColour (col.withAlpha (0.6f * a)); dot (g, m, 1.5f); }
        };
        line ({ field.getX(), yb }, { field.getRight(), yb }, cx); line ({ xl, field.getBottom() }, { xl, field.getY() }, cy); line ({ xr, field.getBottom() }, { xr, field.getY() }, cz);
        const auto p = at ({ juce::jlimit (-1.0f, 1.0f, u.x), juce::jlimit (-1.0f, 1.0f, u.y) });
        const float zy = field.getBottom() - juce::jlimit (0.0f, 1.0f, z) * field.getHeight();
        g.setColour (cz.withAlpha (0.85f * a)); g.drawLine (xr, field.getBottom(), xr, zy, 2.4f);
        knob ({ p.x, yb }, cx, "X"); knob ({ xl, p.y }, cy, "Y"); knob ({ xr, zy }, cz, "Z");
    }
};
