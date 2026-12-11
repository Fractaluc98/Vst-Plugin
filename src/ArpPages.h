#pragma once
// Ansichten der Seite ARP & AKKORDE: Muster (Stern, Torus, Helix, Coltrane, Messiaen),
// Akkord-Kreis / Tonnetz, Akkordfolge und Terz-DNA. Eigener, "epischer" Look:
// tiefer Raum, leuchtende Linien, fraktale Waben-Ringe, Spiralarme.
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include "FractalArt.h"
#include "Design.h"
#include "core/ChordScore.h"
#include <cmath>

namespace ArpLook
{
    // D2: Grundfarben aus dem Design-System; die Strahlen-Farben der Muster bleiben (sie tragen musikalische Bedeutung)
    const juce::Colour space0 = Design::C::bg;
    const juce::Colour space1 = Design::C::surface;
    const juce::Colour textC  = Design::C::text;
    const juce::Colour dimC   = Design::C::textDim;

    // Farben der 8 Mutter-Muster (Strahlen)
    inline juce::Colour rayColour (int ray)
    {
        static const juce::Colour c[] = {
            juce::Colour (0xfff5f5ff),   // Unisono
            juce::Colour (0xffffc857),   // Chromatisch
            juce::Colour (0xff4fe3c1),   // Ganztöne
            juce::Colour (0xff5b8cff),   // Vermindert
            juce::Colour (0xff9b7bff),   // Übermäßig
            juce::Colour (0xff6bea6b),   // Quarten
            juce::Colour (0xffff5a6e),   // Tritonus
            juce::Colour (0xffffa23a) }; // Quinten
        return c[juce::jlimit (0, 7, ray)];
    }

    inline const char* noteName (int pc)
    {
        static const char* n[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        return n[psy::posMod (pc, 12)];
    }

    inline void glowStroke (juce::Graphics& g, const juce::Path& p, juce::Colour c, float w, float glow = 1.0f)
    {
        g.setColour (c.withAlpha (0.10f * glow)); g.strokePath (p, juce::PathStrokeType (w * 6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (c.withAlpha (0.22f * glow)); g.strokePath (p, juce::PathStrokeType (w * 3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (c);                          g.strokePath (p, juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    inline void glowDot (juce::Graphics& g, juce::Point<float> p, float r, juce::Colour c, float glow = 1.0f)
    {
        g.setColour (c.withAlpha (0.12f * glow)); g.fillEllipse (p.x - r * 3.0f, p.y - r * 3.0f, r * 6.0f, r * 6.0f);
        g.setColour (c.withAlpha (0.30f * glow)); g.fillEllipse (p.x - r * 1.8f, p.y - r * 1.8f, r * 3.6f, r * 3.6f);
        g.setColour (c);                          g.fillEllipse (p.x - r, p.y - r, r * 2.0f, r * 2.0f);
    }

    inline juce::Path hexagon (juce::Point<float> c, float r, float rot = 0.0f)
    {
        juce::Path p;
        for (int i = 0; i < 6; ++i)
        {
            const float a = rot + juce::MathConstants<float>::twoPi * (float) i / 6.0f;
            const juce::Point<float> q (c.x + r * std::cos (a), c.y + r * std::sin (a));
            if (i == 0) p.startNewSubPath (q); else p.lineTo (q);
        }
        p.closeSubPath();
        return p;
    }

    // Raum-Hintergrund mit Sternen und fraktalem Waben-Ring (wiederholt sich in kleiner werdenden Kopien)
    inline void spaceBackground (juce::Graphics& g, juce::Rectangle<float> r, float phase)
    {
        g.setGradientFill (juce::ColourGradient (space1, r.getCentreX(), r.getCentreY(), space0, r.getX(), r.getY(), true));
        g.fillRoundedRectangle (r, 10.0f);
        juce::Random rnd (1234);
        for (int i = 0; i < 90; ++i)
        {
            const float x = r.getX() + rnd.nextFloat() * r.getWidth(), y = r.getY() + rnd.nextFloat() * r.getHeight();
            const float tw = 0.35f + 0.65f * (0.5f + 0.5f * std::sin (phase * 2.0f + (float) i));
            g.setColour (juce::Colours::white.withAlpha (0.08f + 0.25f * tw * rnd.nextFloat()));
            const float s = 0.6f + rnd.nextFloat() * 1.3f;
            g.fillEllipse (x, y, s, s);
        }
        // fraktale Waben: 6 Kinder um jede Wabe, 3 Ebenen tief
        std::function<void (juce::Point<float>, float, int)> frac = [&] (juce::Point<float> c, float rad, int depth)
        {
            g.setColour (juce::Colour (0xff6f7cff).withAlpha (0.035f + 0.02f * (float) depth));
            g.strokePath (hexagon (c, rad, phase * 0.05f * (float) (depth + 1)), juce::PathStrokeType (0.8f));
            if (depth == 0) return;
            for (int k = 0; k < 6; ++k)
            {
                const float a = juce::MathConstants<float>::twoPi * (float) k / 6.0f + phase * 0.03f;
                frac ({ c.x + rad * 1.6f * std::cos (a), c.y + rad * 1.6f * std::sin (a) }, rad * 0.42f, depth - 1);
            }
        };
        frac (r.getCentre(), std::min (r.getWidth(), r.getHeight()) * 0.30f, 3);
    }
}

// ============================================================================
//  MUSTER-ANSICHT
// ============================================================================
class MusterView : public juce::Component
{
public:
    explicit MusterView (FractalKeysProcessor& p) : proc (p) {}
    void tick() { phase += 0.033f; if (isShowing()) repaint(); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        // Klick in die Mitte = Pol umschalten (Spiegel)
        if (e.position.getDistanceFrom (getLocalBounds().toFloat().getCentre()) < 40.0f)
        {
            if (auto* prm = proc.apvts.getParameter ("musterPole"))
                prm->setValueNotifyingHost (proc.flag ("musterPole") ? 0.0f : 1.0f);
        }
    }

    void paint (juce::Graphics& g) override
    {
        using namespace ArpLook;
        const auto r = getLocalBounds().toFloat();
        spaceBackground (g, r, phase);
        // dezentes fraktales Mandala hinter der Struktur
        if (art.getWidth() != getWidth() || art.getHeight() != getHeight()) art = fractal::mandala (getWidth(), getHeight(), 8, 1.0f);
        g.setOpacity (0.28f);
        g.drawImageAt (art, 0, 0);
        g.setOpacity (1.0f);
        const auto ms = proc.currentMuster();
        const auto key = proc.currentKey();
        const int playing = proc.lastOutputNote.load();
        // Pol-Spiegel weich animieren
        const float targetFlip = ms.positivePole ? 1.0f : -1.0f;
        flip += (targetFlip - flip) * 0.18f;

        if (ms.muster == psy::Muster::Reise)
        {
            drawJourney (g, r, key);
            return;
        }
        if (ms.muster == psy::Muster::Geometrie)
        {
            drawGeometry (g, r);
            return;
        }
        switch (ms.muster)
        {
            case psy::Muster::Torus:    drawTorus (g, r, ms, key, playing); break;
            case psy::Muster::Helix:    drawHelix (g, r, ms, key, playing); break;
            case psy::Muster::Coltrane: drawCircleFigure (g, r, ms, key, playing, { 0, 4, 8 }, juce::Colour (0xff9b7bff)); break;
            case psy::Muster::Messiaen:
            {
                static const std::vector<std::vector<int>> pcs { { 0, 2, 4, 6, 8, 10 }, { 0, 1, 3, 4, 6, 7, 9, 10 }, { 0, 2, 3, 4, 6, 7, 8, 10, 11 } };
                drawCircleFigure (g, r, ms, key, playing, pcs[(size_t) juce::jlimit (0, 2, ms.messiaen)], juce::Colour (0xff4fe3c1));
                break;
            }
            default: drawStar (g, r, ms, key, playing); break;
        }

        // Titel + Pol
        g.setFont (juce::FontOptions (16.0f, juce::Font::bold));
        g.setColour (textC);
        juce::String title = juce::String::fromUTF8 (psy::musterNames()[(size_t) juce::jlimit (0, 5, (int) ms.muster)]).toUpperCase();
        if (ms.muster == psy::Muster::Stern || ms.muster == psy::Muster::Klassisch)
            title = ms.muster == psy::Muster::Stern ? juce::String::fromUTF8 ("STERN  ·  ") + juce::String::fromUTF8 (psy::rayNames()[(size_t) ms.ray]).toUpperCase() : title;
        if (proc.param ("arpMuster") == (int) psy::Muster::KosmosReise)
        {
            const int ch = proc.kzChapterUi.load();
            title = juce::String::fromUTF8 ("KOSMOS-REISE") + (ch >= 0 ? juce::String::fromUTF8 ("  ·  KAPITEL ") + juce::String (ch + 1) : juce::String()) + juce::String::fromUTF8 ("  ·  ") + title;
        }
        g.drawText (title, r.reduced (14.0f, 10.0f).removeFromTop (22.0f), juce::Justification::centredLeft);
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.setColour (ms.positivePole ? juce::Colour (0xffffc857) : juce::Colour (0xff5b8cff));
        g.drawText (ms.positivePole ? juce::String::fromUTF8 ("+ POL  ↑  (Mitte klicken = Spiegel)") : juce::String::fromUTF8 ("− POL  ↓  gespiegelt (Mitte klicken)"),
                    r.reduced (14.0f, 10.0f).removeFromTop (22.0f), juce::Justification::centredRight);
        g.setFont (juce::FontOptions (11.0f));
        g.setColour (dimC);
        static const char* modeText[] = { "Strict Mother Scale – die Struktur pur", "Constrain – nur Strukturtöne aus deiner Skala", "Hybrid – fremde Strukturtöne als Akzent" };
        g.drawText (juce::String::fromUTF8 (modeText[juce::jlimit (0, 2, ms.scaleMode)]),
                    r.reduced (14.0f, 8.0f).removeFromBottom (16.0f), juce::Justification::centredLeft);
    }

private:
    FractalKeysProcessor& proc;
    float phase = 0.0f, flip = 1.0f;
    juce::Image art;

    juce::Point<float> onCircle (juce::Point<float> c, float rad, int pc, int rootPc) const
    {
        // Grundton oben, im Uhrzeigersinn (Pol −: gespiegelt)
        const float a = -juce::MathConstants<float>::halfPi + flip * juce::MathConstants<float>::twoPi * (float) psy::posMod (pc - rootPc, 12) / 12.0f;
        return { c.x + rad * std::cos (a), c.y + rad * std::sin (a) };
    }

    void noteRing (juce::Graphics& g, juce::Point<float> c, float rad, const psy::Key& key, int playing, const std::vector<int>& active, juce::Colour col)
    {
        using namespace ArpLook;
        for (int pc = 0; pc < 12; ++pc)
        {
            const auto q = onCircle (c, rad, pc, key.root);
            const bool on = std::find (active.begin(), active.end(), pc) != active.end();
            const bool inKey = key.isInScale (pc);
            const bool isPlaying = playing >= 0 && psy::posMod (playing, 12) == pc;
            auto hex = hexagon (q, isPlaying ? 15.0f : 12.5f, juce::MathConstants<float>::pi / 6.0f);
            g.setColour ((on ? col.withAlpha (0.35f) : juce::Colour (0xff141a36)).withMultipliedAlpha (inKey ? 1.0f : 0.7f));
            g.fillPath (hex);
            g.setColour (isPlaying ? juce::Colours::white : on ? col : dimC.withAlpha (0.6f));
            g.strokePath (hex, juce::PathStrokeType (isPlaying ? 2.2f : 1.0f));
            if (isPlaying) glowDot (g, q, 4.0f, juce::Colours::white, 1.2f);
            g.setColour (on || isPlaying ? textC : dimC);
            g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
            g.drawText (noteName (pc), juce::Rectangle<float> (q.x - 14.0f, q.y - 7.0f, 28.0f, 14.0f), juce::Justification::centred);
        }
    }

    // ---------------- STERN-REISE ----------------
    // GEOMETRIE: die Form als leuchtende Linie, die gespielten Punkte darauf, der aktuelle Punkt glüht
    void drawGeometry (juce::Graphics& g, juce::Rectangle<float> r)
    {
        using namespace ArpLook;
        const auto gs = proc.currentGeoSettings();
        const int cycle = proc.kzCycleUi.load();
        const uint32_t seed = proc.kosmosSeed();
        const int cur = proc.kzStepUi.load();
        const auto area = r.reduced (16.0f, 34.0f);
        const auto c = area.getCentre();
        const float R = 0.44f * std::min (area.getWidth(), area.getHeight());
        static const juce::Colour cols[] = { juce::Colour (0xff2fd3c0), juce::Colour (0xffe8c37a), juce::Colour (0xff9b7bff), juce::Colour (0xff4fe3c1),
                                             juce::Colour (0xffff7ab8), juce::Colour (0xffe8c37a), juce::Colour (0xffffd166), juce::Colour (0xff2fd3c0),
                                             juce::Colour (0xffff8f5a), juce::Colour (0xffe8c37a), juce::Colour (0xff9b7bff), juce::Colour (0xff5b8cff), juce::Colour (0xff7be38a) };
        const auto col = cols[(size_t) juce::jlimit (0, psy::geo::NumForms - 1, gs.form)];
        auto toScreen = [&] (const psy::geo::Pt& p) { return juce::Point<float> (c.x + p.x * R, c.y - p.y * R); };

        // Oktav-Ringe als Orientierung
        g.setColour (dimC.withAlpha (0.18f));
        for (int o = 1; o <= std::max (1, gs.octaves); ++o)
        {
            const float rr = R * (float) o / (float) std::max (1, gs.octaves);
            g.drawEllipse (c.x - rr, c.y - rr, 2.0f * rr, 2.0f * rr, 1.0f);
        }
        const bool dotForm = gs.form == psy::geo::Fibonacci || gs.form == psy::geo::Primzahlen || gs.form == psy::geo::Zellautomat;
        // fein aufgelöste Form
        const auto fine = psy::geo::shape (gs, gs.form == psy::geo::Zellautomat ? gs.length : 420, cycle, seed);
        if (dotForm)
        {
            for (auto& p : fine.pts)
            {
                g.setColour (col.withAlpha (p.rest ? 0.12f : 0.5f));
                const auto q = toScreen (p);
                g.fillEllipse (q.x - 2.0f, q.y - 2.0f, 4.0f, 4.0f);
            }
        }
        else
        {
            juce::Path path;
            bool first = true;
            for (auto& p : fine.pts)
            {
                const auto q = toScreen (p);
                if (first || p.rest) { path.startNewSubPath (q); first = false; }
                else path.lineTo (q);
            }
            g.setColour (col.withAlpha (0.16f));
            g.strokePath (path, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (col.withAlpha (0.75f));
            g.strokePath (path, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        // gespielte Punkte (genau die Bahn der Melodie)
        const auto played = psy::geo::shape (gs, gs.length, cycle, seed);
        for (int i = 0; i < (int) played.pts.size(); ++i)
        {
            const auto& p = played.pts[(size_t) i];
            const auto q = toScreen (p);
            if (i == cur) glowDot (g, q, 6.0f, juce::Colours::white, 1.6f);
            else
            {
                g.setColour (p.rest ? dimC.withAlpha (0.35f) : col);
                g.fillEllipse (q.x - 3.0f, q.y - 3.0f, 6.0f, 6.0f);
            }
        }
        g.setColour (col.withAlpha (0.8f));
        g.fillEllipse (c.x - 2.5f, c.y - 2.5f, 5.0f, 5.0f);

        g.setFont (juce::FontOptions (16.0f, juce::Font::bold));
        g.setColour (textC);
        const int f = juce::jlimit (0, psy::geo::NumForms - 1, gs.form);
        g.drawText (juce::String::fromUTF8 ("GEOMETRIE  ·  ") + juce::String::fromUTF8 (psy::geo::formNames()[(size_t) f]).toUpperCase()
                        + (gs.symmetry > 1 ? juce::String::fromUTF8 ("  ·  ") + juce::String (gs.symmetry) + juce::String::fromUTF8 ("-fach") : juce::String()),
                    r.reduced (14.0f, 10.0f).removeFromTop (22.0f), juce::Justification::centredLeft);
        g.setFont (juce::FontOptions (11.0f));
        g.setColour (dimC);
        g.drawText (juce::String::fromUTF8 ("Durchlauf ") + juce::String (cycle + 1), r.reduced (14.0f, 8.0f).removeFromBottom (16.0f), juce::Justification::centredLeft);
    }

    void drawJourney (juce::Graphics& g, juce::Rectangle<float> r, const psy::Key& key)
    {
        using namespace ArpLook;
        const int chapter = proc.jChapter.load();
        const int idx = proc.jIndex.load(), count = std::max (1, proc.jCount.load());
        const int ray = proc.jRay.load(), pole = proc.jPole.load(), mask = proc.jMask.load();
        const int in = proc.lastInputNote.load();
        const int rootPc = in >= 0 ? psy::posMod (in, 12) : key.root;
        const bool idle = chapter < 0;
        const float progress = idle ? 1.0f : (float) (idx + 1) / (float) count;
        flip += ((pole < 0 ? -1.0f : 1.0f) - flip) * 0.12f;
        const auto c = r.getCentre();
        const float R = std::min (r.getWidth(), r.getHeight()) * 0.36f;
        const auto gold = juce::Colour (0xffffc857), blue = juce::Colour (0xff5b8cff);
        const auto poleCol = pole < 0 ? blue : gold;

        auto pcPoint = [&] (int pc, float rad) { return onCircle (c, rad, pc, rootPc); };
        auto star = [&] (int interval, float rad, juce::Colour col, float w, float glow, bool full)
        {
            juce::Path p;
            const int len = psy::cycleLength (interval);
            for (int i = 0; i <= (interval == 0 ? 0 : len); ++i)
            {
                const auto q = pcPoint (rootPc + interval * i, rad);
                if (i == 0) p.startNewSubPath (q); else p.lineTo (q);
            }
            if (interval == 0) { glowDot (g, pcPoint (rootPc, rad), 6.0f, col, glow); return; }
            if (full) glowStroke (g, p, col, w, glow);
            else { g.setColour (col.withAlpha (0.22f * glow)); g.strokePath (p, juce::PathStrokeType (w)); }
        };

        // die zwölf Strahlen (immer da, ganz leise)
        for (int pc = 0; pc < 12; ++pc)
        {
            juce::Path l;
            l.startNewSubPath (c);
            l.lineTo (pcPoint (rootPc + pc, R * 1.12f));
            g.setColour (rayColour (pc % 8).withAlpha (0.08f));
            g.strokePath (l, juce::PathStrokeType (1.0f));
        }

        switch (idle ? 0 : chapter)
        {
            case 0:   // chromatische Spirale windet sich vom Zentrum zum Stern
            {
                juce::Path sp;
                const int pts = 120;
                const int upto = idle ? pts : (int) (progress * (float) pts);
                for (int k = 0; k <= upto; ++k)
                {
                    const float t = (float) k / (float) pts;
                    const float a = -juce::MathConstants<float>::halfPi + flip * juce::MathConstants<float>::twoPi * t;
                    const float rad = R * (0.12f + 0.88f * t);
                    const juce::Point<float> q (c.x + rad * std::cos (a), c.y + rad * std::sin (a));
                    if (k == 0) sp.startNewSubPath (q); else sp.lineTo (q);
                }
                glowStroke (g, sp, juce::Colour (0xfff5f5ff), 1.6f, 1.0f);
                for (int ray2 = 1; ray2 < 8; ++ray2) star (ray2, R, rayColour (ray2), 0.8f, progress, false);
                break;
            }
            case 1: case 2:   // Mutter-Skalen: Strahl für Strahl, + Pol oben (gold), − Pol gespiegelt (blau)
            {
                for (int k = 0; k < 8; ++k)
                {
                    const bool done = k < ray, now = k == ray;
                    if (done || now) star (k, R, rayColour (k), now ? 2.4f : 1.0f, now ? 1.4f : 0.6f, now);
                }
                break;
            }
            case 3:   // Quarten steigen durch den + Pol, kreuzen die Mitte -> Quinten im − Pol
            {
                star (5, R, gold, pole > 0 ? 2.4f : 1.0f, pole > 0 ? 1.4f : 0.5f, pole > 0);
                star (7, R * 0.82f, blue, pole < 0 ? 2.4f : 1.0f, pole < 0 ? 1.4f : 0.5f, pole < 0);
                juce::Path cross;
                cross.startNewSubPath (pcPoint (rootPc, R));
                cross.lineTo (c);
                cross.lineTo (pcPoint (rootPc, R * 0.82f));
                glowStroke (g, cross, juce::Colours::white.withAlpha (0.6f), 1.0f, 0.6f);
                break;
            }
            case 4:   // jeder Dur-Akkord entlang der Quinten, dann jeder Moll-Akkord
            {
                const int done = pole > 0 ? idx : idx - 12;
                for (int k = 0; k <= std::max (0, done); ++k)
                {
                    const int root = pole > 0 ? psy::posMod (rootPc + 7 * k, 12) : psy::posMod (rootPc + 9 + 7 * k, 12);
                    const int third = pole > 0 ? 4 : 3;
                    juce::Path tri;
                    tri.addTriangle (pcPoint (root, R), pcPoint (root + third, R), pcPoint (root + 7, R));
                    const bool now = k == done;
                    g.setColour (poleCol.withAlpha (now ? 0.30f : 0.05f));
                    g.fillPath (tri);
                    if (now) glowStroke (g, tri, poleCol, 2.0f, 1.3f);
                    else { g.setColour (poleCol.withAlpha (0.25f)); g.strokePath (tri, juce::PathStrokeType (0.8f)); }
                }
                if (pole < 0) star (7, R, gold, 0.8f, 0.4f, false);
                break;
            }
            case 5:   // Terz-DNA: zwei Stränge winden sich umeinander zur Mitte
            {
                const int n = 14;
                const int pos = idx % 15;
                const auto area = r.reduced (r.getWidth() * 0.16f, r.getHeight() * 0.18f);
                juce::Path s1, s2;
                for (int k = 0; k <= 80; ++k)
                {
                    const float t = (float) k / 80.0f;
                    const float x = area.getX() + area.getWidth() * t;
                    const float ph = t * juce::MathConstants<float>::twoPi * 2.0f + phase * 0.8f * flip;
                    const float amp = area.getHeight() * 0.32f * (1.0f - 0.55f * t);   // windet sich zur Mitte
                    const juce::Point<float> a (x, area.getCentreY() + amp * std::sin (ph));
                    const juce::Point<float> b (x, area.getCentreY() - amp * std::sin (ph));
                    if (k == 0) { s1.startNewSubPath (a); s2.startNewSubPath (b); } else { s1.lineTo (a); s2.lineTo (b); }
                }
                glowStroke (g, s1, juce::Colour (0xff4fe3c1), 1.2f, 0.7f);
                glowStroke (g, s2, juce::Colour (0xff9b7bff), 1.2f, 0.7f);
                for (int k = 0; k < n; ++k)
                {
                    const float t = (float) k / (float) (n - 1);
                    const float x = area.getX() + area.getWidth() * t;
                    const float ph = t * juce::MathConstants<float>::twoPi * 2.0f + phase * 0.8f * flip;
                    const float amp = area.getHeight() * 0.32f * (1.0f - 0.55f * t);
                    const float y = area.getCentreY() + (k % 2 == 0 ? amp : -amp) * std::sin (ph);
                    int pc = rootPc;
                    for (int j = 0; j < k; ++j) pc += pole * (j % 2 == 0 ? 4 : 3);
                    const bool lit = k <= pos;
                    const auto col = k % 2 == 0 ? juce::Colour (0xff4fe3c1) : juce::Colour (0xff9b7bff);
                    auto hx = hexagon ({ x, y }, 13.0f, juce::MathConstants<float>::pi / 6.0f);
                    g.setColour (col.withAlpha (lit ? (k == pos ? 0.85f : 0.4f) : 0.08f));
                    g.fillPath (hx);
                    g.setColour (col.withAlpha (lit ? 1.0f : 0.3f));
                    g.strokePath (hx, juce::PathStrokeType (1.0f));
                    g.setColour (textC.withAlpha (lit ? 1.0f : 0.4f));
                    g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
                    g.drawText (noteName (pc), juce::Rectangle<float> (x - 13, y - 6, 26, 12), juce::Justification::centred);
                }
                // Vorzeichen: alle 2 Schritte ein neues
                const int acc = std::min (12, pos / 2);
                juce::String sig;
                if (acc <= 7) sig = juce::String (acc) + (pole > 0 ? U8s ("♯") : U8s ("♭"));
                else sig = U8s ("7") + (pole > 0 ? U8s ("♯ + ") : U8s ("♭ + ")) + juce::String (acc - 7) + (pole > 0 ? U8s (" Doppelkreuz") : U8s (" Doppel-b"));
                g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
                g.setColour (poleCol);
                g.drawText (sig, r.withTrimmedTop (40.0f).removeFromTop (30.0f), juce::Justification::centred);
                break;
            }
            case 7:   // Supernova: Ringe dehnen sich aus, Strahlen schießen nach außen
            {
                for (int k = 0; k < 5; ++k)
                {
                    const float rr = R * (0.15f + 0.2f * (float) k) * (0.6f + 0.6f * progress);
                    g.setColour (gold.withAlpha (0.5f - 0.08f * (float) k));
                    g.drawEllipse (c.x - rr, c.y - rr, rr * 2.0f, rr * 2.0f, 1.4f);
                }
                for (int k = 0; k < 24; ++k)
                {
                    const float a = juce::MathConstants<float>::twoPi * (float) k / 24.0f + phase * 0.1f;
                    const float len = R * (0.3f + 0.9f * progress) * (k % 2 == 0 ? 1.0f : 0.6f);
                    juce::Path l; l.startNewSubPath (c); l.lineTo (c.x + std::cos (a) * len, c.y + std::sin (a) * len);
                    glowStroke (g, l, k % 3 == 0 ? gold : juce::Colour (0xffff8a5c), 0.9f, 0.5f);
                }
                break;
            }
            case 8:   // Schwarzes Loch: alles windet sich in die dunkle Mitte
            {
                for (int arm = 0; arm < 3; ++arm)
                {
                    juce::Path sp;
                    for (int k = 0; k <= 140; ++k)
                    {
                        const float t = (float) k / 140.0f;
                        const float a = (float) arm * juce::MathConstants<float>::twoPi / 3.0f + t * 9.0f + phase * 0.6f;
                        const float rad = R * (1.05f - t) * (1.0f - 0.5f * progress) + 6.0f;
                        const juce::Point<float> q (c.x + rad * std::cos (a), c.y + rad * std::sin (a));
                        if (k == 0) sp.startNewSubPath (q); else sp.lineTo (q);
                    }
                    glowStroke (g, sp, arm == 0 ? juce::Colour (0xff9b7bff) : blue, 1.2f, 0.7f);
                }
                g.setColour (juce::Colours::black);
                g.fillEllipse (c.x - 16.0f, c.y - 16.0f, 32.0f, 32.0f);
                g.setColour (gold.withAlpha (0.7f));
                g.drawEllipse (c.x - 17.0f, c.y - 17.0f, 34.0f, 34.0f, 1.5f);
                break;
            }
            case 9:   // Pulsar: zwei Strahlen drehen sich, die Mitte blitzt im Takt
            {
                const float a = phase * 2.2f;
                for (float s2 : { 0.0f, juce::MathConstants<float>::pi })
                {
                    juce::Path beam;
                    beam.startNewSubPath (c);
                    beam.lineTo (c.x + std::cos (a + s2 - 0.08f) * R * 1.1f, c.y + std::sin (a + s2 - 0.08f) * R * 1.1f);
                    beam.lineTo (c.x + std::cos (a + s2 + 0.08f) * R * 1.1f, c.y + std::sin (a + s2 + 0.08f) * R * 1.1f);
                    beam.closeSubPath();
                    g.setColour (Design::C::accent.withAlpha (0.25f));
                    g.fillPath (beam);
                }
                glowDot (g, c, 6.0f + 6.0f * (float) std::abs (std::sin (phase * 6.0f)), Design::C::accent, 1.5f);
                break;
            }
            case 10:  // Komet: Schweif zieht über den Kreis
            {
                juce::Path tail;
                const float head = progress * juce::MathConstants<float>::twoPi * 1.5f;
                for (int k = 0; k <= 40; ++k)
                {
                    const float a = head - (float) k * 0.05f - juce::MathConstants<float>::halfPi;
                    const float rad = R * (0.55f + 0.45f * progress);
                    const juce::Point<float> q (c.x + rad * std::cos (a), c.y + rad * std::sin (a));
                    if (k == 0) tail.startNewSubPath (q); else tail.lineTo (q);
                }
                glowStroke (g, tail, Design::C::accent, 2.0f, 0.9f);
                const float ha = head - juce::MathConstants<float>::halfPi;
                const float hr = R * (0.55f + 0.45f * progress);
                glowDot (g, { c.x + hr * std::cos (ha), c.y + hr * std::sin (ha) }, 5.0f, juce::Colours::white, 1.4f);
                break;
            }
            case 11:  // Spiralnebel: goldene (logarithmische) Spirale
            {
                juce::Path sp;
                const int upto = (int) (progress * 200.0f) + 10;
                for (int k = 0; k <= upto; ++k)
                {
                    const float a = (float) k * 0.06f;
                    const float rad = 4.0f * std::exp (0.0306f * a * 10.0f);
                    if (rad > R * 1.1f) break;
                    const juce::Point<float> q (c.x + rad * std::cos (a + phase * 0.2f), c.y + rad * std::sin (a + phase * 0.2f));
                    if (k == 0) sp.startNewSubPath (q); else sp.lineTo (q);
                }
                glowStroke (g, sp, gold, 1.6f, 1.0f);
                break;
            }
            case 12:  // Mondphasen: die Scheibe wird voll und wieder schmal
            {
                const float mr = R * 0.45f;
                g.setColour (juce::Colour (0xff1a2040));
                g.fillEllipse (c.x - mr, c.y - mr, mr * 2.0f, mr * 2.0f);
                const float ph = (float) std::sin (progress * juce::MathConstants<float>::pi);   // 0 -> 1 -> 0
                juce::Path lit;
                lit.addEllipse (c.x - mr * ph, c.y - mr, mr * 2.0f * ph, mr * 2.0f);
                g.setColour (juce::Colour (0xfff3ead2).withAlpha (0.85f));
                g.fillPath (lit);
                glowStroke (g, [&] { juce::Path p2; p2.addEllipse (c.x - mr, c.y - mr, mr * 2.0f, mr * 2.0f); return p2; }(), gold, 1.2f, 0.8f);
                break;
            }
            default:  // Torus: die Spitzen der Pole verbinden sich – der Ring atmet
            {
                psy::MusterSettings ms;
                ms.muster = psy::Muster::Torus;
                ms.positivePole = pole > 0;
                ms.octaves = 2;
                drawTorus (g, r.withSizeKeepingCentre (r.getWidth() * (0.92f + 0.06f * std::sin (phase * 1.3f)),
                                                       r.getHeight() * (0.92f + 0.06f * std::sin (phase * 1.3f))), ms, key, proc.lastOutputNote.load());
                break;
            }
        }

        // Ring mit den gerade klingenden Tönen
        if (chapter != 6 && chapter != 5)
        {
            std::vector<int> active;
            for (int pc = 0; pc < 12; ++pc) if (mask & (1 << pc)) active.push_back (pc);
            psy::Key k2 = key; k2.root = rootPc;
            noteRing (g, c, R, k2, proc.lastOutputNote.load(), active, ray >= 0 ? rayColour (ray) : poleCol);
            glowDot (g, c, 4.0f + 2.0f * std::sin (phase * 3.0f), poleCol, 1.3f);
        }

        // Sternenkarte: der Weg der Reise (Reihenfolge der Kapitel in dieser Runde)
        {
            const int n = proc.jOrderCount.load();
            if (n > 1)
            {
                auto band = r.reduced (24.0f, 0.0f).removeFromBottom (46.0f).withTrimmedBottom (14.0f);
                std::vector<juce::Point<float>> pts;
                for (int k = 0; k < n; ++k)
                {
                    const float x = band.getX() + band.getWidth() * ((float) k + 0.5f) / (float) n;
                    const float y = band.getCentreY() + std::sin ((float) k * 1.7f) * band.getHeight() * 0.3f;
                    pts.push_back ({ x, y });
                }
                int curSlot = -1;
                for (int k = 0; k < n; ++k) if (proc.jOrder[(size_t) k].load() == chapter) curSlot = k;
                for (int k = 0; k + 1 < n; ++k)
                {
                    g.setColour ((k < curSlot ? gold : juce::Colours::white).withAlpha (k < curSlot ? 0.45f : 0.12f));
                    g.drawLine ({ pts[(size_t) k], pts[(size_t) k + 1] }, 1.0f);
                }
                for (int k = 0; k < n; ++k)
                {
                    const bool now = k == curSlot, done = k < curSlot;
                    if (now) glowDot (g, pts[(size_t) k], 4.5f, gold, 1.4f);
                    else { g.setColour ((done ? gold : juce::Colours::white).withAlpha (done ? 0.7f : 0.3f)); g.fillEllipse (pts[(size_t) k].x - 2.5f, pts[(size_t) k].y - 2.5f, 5.0f, 5.0f); }
                    if (now)
                    {
                        g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
                        g.setColour (textC);
                        g.drawText (juce::String (proc.jOrder[(size_t) k].load() + 1), juce::Rectangle<float> (pts[(size_t) k].x - 10.0f, pts[(size_t) k].y - 18.0f, 20.0f, 10.0f), juce::Justification::centred);
                    }
                }
            }
        }
        // Titel
        g.setFont (juce::FontOptions (16.0f, juce::Font::bold));
        g.setColour (textC);
        juce::String title = U8s ("STERN-REISE");
        if (proc.value ("journeyVar") > 0.001f) title << U8s ("  ·  ") << FractalKeysProcessor::journeyName (proc.jSeed.load()).toUpperCase();
        if (! idle)
        {
            title << U8s ("  ·  ") << juce::String (chapter + 1) << " " << U8s (psy::journey::chapterNames()[(size_t) chapter]).toUpperCase();
            if ((chapter == 1 || chapter == 2) && ray >= 0) title << U8s ("  ·  ") << U8s (psy::rayNames()[(size_t) ray]);
        }
        g.drawText (title, r.reduced (14.0f, 10.0f).removeFromTop (22.0f), juce::Justification::centredLeft);
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.setColour (poleCol);
        g.drawText (idle ? U8s ("Taste halten = die Reise beginnt auf diesem Ton") : (pole > 0 ? U8s ("+ POL") : U8s ("− POL  (Spiegel)")),
                    r.reduced (14.0f, 10.0f).removeFromTop (22.0f), juce::Justification::centredRight);
        // Fortschritt im Kapitel
        if (! idle)
        {
            auto bar = r.reduced (14.0f, 10.0f).removeFromBottom (4.0f);
            g.setColour (dimC.withAlpha (0.3f));
            g.fillRoundedRectangle (bar, 2.0f);
            g.setColour (poleCol);
            g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * progress), 2.0f);
        }
    }

    static juce::String U8s (const char* t) { return juce::String::fromUTF8 (t); }

    void drawStar (juce::Graphics& g, juce::Rectangle<float> r, const psy::MusterSettings& ms, const psy::Key& key, int playing)
    {
        using namespace ArpLook;
        const auto c = r.getCentre();
        const float R = std::min (r.getWidth(), r.getHeight()) * 0.40f;

        // Spiralarme: die chromatische Skala windet sich zum Stern (12 Arme, langsam drehend)
        for (int arm = 0; arm < 12; ++arm)
        {
            juce::Path sp;
            const int rayOfArm = arm % 8;
            for (int k = 0; k <= 40; ++k)
            {
                const float t = (float) k / 40.0f;
                const float a = -juce::MathConstants<float>::halfPi + flip * (juce::MathConstants<float>::twoPi * (float) arm / 12.0f
                                + (1.0f - t) * 1.9f + std::sin (phase * 0.4f) * 0.15f);
                const juce::Point<float> q (c.x + R * 0.95f * t * std::cos (a), c.y + R * 0.95f * t * std::sin (a));
                if (k == 0) sp.startNewSubPath (q); else sp.lineTo (q);
                if (k % 4 == 2)
                {
                    g.setColour (rayColour (rayOfArm).withAlpha (0.20f + 0.25f * t));
                    g.fillEllipse (q.x - 1.6f, q.y - 1.6f, 3.2f, 3.2f);
                }
            }
            g.setColour (rayColour (rayOfArm).withAlpha (0.07f));
            g.strokePath (sp, juce::PathStrokeType (1.2f));
        }

        // alle 8 Mutter-Muster als Sternpolygone, das gewählte leuchtet
        for (int ray = 1; ray < 8; ++ray)
        {
            const bool sel = ray == ms.ray;
            if (! sel && ms.muster == psy::Muster::Stern) continue;
            juce::Path star;
            const int len = psy::cycleLength (ray);
            for (int i = 0; i <= len; ++i)
            {
                const auto q = onCircle (c, R, key.root + ray * i, key.root);
                if (i == 0) star.startNewSubPath (q); else star.lineTo (q);
            }
            if (sel) glowStroke (g, star, rayColour (ray), 2.2f, 1.3f);
            else { g.setColour (rayColour (ray).withAlpha (0.18f)); g.strokePath (star, juce::PathStrokeType (1.0f)); }
        }
        if (ms.muster == psy::Muster::Stern)
            for (int ray = 1; ray < 8; ++ray)
                if (ray != ms.ray)
                {
                    juce::Path star;
                    const int len = psy::cycleLength (ray);
                    for (int i = 0; i <= len; ++i)
                    {
                        const auto q = onCircle (c, R * 0.995f, key.root + ray * i, key.root);
                        if (i == 0) star.startNewSubPath (q); else star.lineTo (q);
                    }
                    g.setColour (rayColour (ray).withAlpha (0.10f));
                    g.strokePath (star, juce::PathStrokeType (0.8f));
                }

        // Strahlen-Legende rund um den Stern
        for (int ray = 0; ray < 8; ++ray)
        {
            const float a = -juce::MathConstants<float>::halfPi + juce::MathConstants<float>::twoPi * ((float) ray + 0.5f) / 8.0f;
            const juce::Point<float> q (c.x + (R + 44.0f) * std::cos (a), c.y + (R + 34.0f) * std::sin (a));
            const bool sel = ray == ms.ray && ms.muster == psy::Muster::Stern;
            g.setFont (juce::FontOptions (sel ? 12.0f : 10.0f, sel ? juce::Font::bold : juce::Font::plain));
            g.setColour (rayColour (ray).withAlpha (sel ? 1.0f : 0.5f));
            g.drawText (juce::String::fromUTF8 (psy::rayNames()[(size_t) ray]), juce::Rectangle<float> (q.x - 50.0f, q.y - 8.0f, 100.0f, 16.0f), juce::Justification::centred);
        }

        // aktive Töne
        std::vector<int> active;
        for (int n : psy::musterSequence (60 + key.root, ms, key)) active.push_back (psy::posMod (n, 12));
        noteRing (g, c, R, key, playing, active, rayColour (ms.ray));

        // leere Mitte
        glowDot (g, c, 5.0f + 1.5f * std::sin (phase * 3.0f), ms.positivePole ? juce::Colour (0xffffc857) : juce::Colour (0xff5b8cff), 1.4f);
    }

    void drawCircleFigure (juce::Graphics& g, juce::Rectangle<float> r, const psy::MusterSettings& ms, const psy::Key& key, int playing,
                           const std::vector<int>& relPcs, juce::Colour col)
    {
        using namespace ArpLook;
        const auto c = r.getCentre();
        const float R = std::min (r.getWidth(), r.getHeight()) * 0.38f;
        // symmetrische Figur + ihre verschobenen Kopien (begrenzte Transposition)
        for (int copy = 0; copy < 3; ++copy)
        {
            juce::Path fig;
            for (size_t i = 0; i <= relPcs.size(); ++i)
            {
                const auto q = onCircle (c, R * (1.0f - 0.18f * (float) copy), key.root + relPcs[i % relPcs.size()] + copy, key.root);
                if (i == 0) fig.startNewSubPath (q); else fig.lineTo (q);
            }
            if (copy == 0) glowStroke (g, fig, col, 2.2f, 1.2f);
            else { g.setColour (col.withAlpha (0.15f / (float) copy)); g.strokePath (fig, juce::PathStrokeType (1.0f)); }
        }
        std::vector<int> active;
        for (int n : psy::musterSequence (60 + key.root, ms, key)) active.push_back (psy::posMod (n, 12));
        noteRing (g, c, R, key, playing, active, col);
        glowDot (g, c, 4.0f, col, 1.2f);
    }

    void drawTorus (juce::Graphics& g, juce::Rectangle<float> r, const psy::MusterSettings& ms, const psy::Key& key, int playing)
    {
        using namespace ArpLook;
        const auto c = r.getCentre();
        const float S = std::min (r.getWidth(), r.getHeight());
        const float R1 = S * 0.30f, R2 = S * 0.13f;
        const float tilt = 0.95f + 0.10f * std::sin (phase * 0.5f);
        const float spin = phase * 0.25f * flip;
        auto proj = [&] (float u, float v)
        {
            const float x = (R1 + R2 * std::cos (v)) * std::cos (u + spin);
            const float y = (R1 + R2 * std::cos (v)) * std::sin (u + spin);
            const float z = R2 * std::sin (v);
            const float yy = y * std::cos (tilt) - z * std::sin (tilt);
            const float zz = y * std::sin (tilt) + z * std::cos (tilt);
            return std::make_pair (juce::Point<float> (c.x + x, c.y + yy * 0.9f), zz);
        };
        // Breitenkreise
        for (int j = 0; j < 16; ++j)
        {
            juce::Path p;
            const float v = juce::MathConstants<float>::twoPi * (float) j / 16.0f;
            for (int k = 0; k <= 72; ++k)
            {
                const auto [q, z] = proj (juce::MathConstants<float>::twoPi * (float) k / 72.0f, v);
                if (k == 0) p.startNewSubPath (q); else p.lineTo (q);
            }
            g.setColour (juce::Colour (0xffc9a86a).withAlpha (0.16f));
            g.strokePath (p, juce::PathStrokeType (0.9f));
        }
        // 12 Meridiane = die 12 Töne (Quintenfolge um den Ring), farbig nach Strahl
        for (int i = 0; i < 12; ++i)
        {
            juce::Path p;
            const float u = juce::MathConstants<float>::twoPi * (float) i / 12.0f;
            for (int k = 0; k <= 36; ++k)
            {
                const auto [q, z] = proj (u, juce::MathConstants<float>::twoPi * (float) k / 36.0f);
                if (k == 0) p.startNewSubPath (q); else p.lineTo (q);
            }
            const int pc = psy::posMod (key.root + 7 * i, 12);
            const bool isPlaying = playing >= 0 && psy::posMod (playing, 12) == pc;
            g.setColour (rayColour (i % 8).withAlpha (isPlaying ? 0.9f : 0.32f));
            g.strokePath (p, juce::PathStrokeType (isPlaying ? 2.4f : 1.1f));
            const auto [lq, lz] = proj (u, 0.0f);
            g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
            g.setColour ((isPlaying ? juce::Colours::white : textC).withAlpha (lz > 0 ? 1.0f : 0.45f));
            g.drawText (noteName (pc), juce::Rectangle<float> (lq.x - 12.0f, lq.y - 7.0f, 24.0f, 14.0f), juce::Justification::centred);
            if (isPlaying) glowDot (g, lq, 4.0f, juce::Colours::white, 1.3f);
        }
        // der Weg des Arps über den Ring: jeder Dreiklang = kleines Dreieck um die Röhre,
        // die Dreiklänge wandern weich (L/R) um den Torus
        const auto seq = psy::musterSequence (60 + key.root, ms, key);
        juce::Path path;
        int tri = 0;
        for (size_t i = 0; i < seq.size(); ++i)
        {
            const int pc = psy::posMod (seq[i], 12);
            int fi = 0;
            for (int k = 0; k < 12; ++k) if (psy::posMod (key.root + 7 * k, 12) == pc) fi = k;
            // Winkel um den Ring: nah am gespielten Ton, aber Dreiklang für Dreiklang weiterlaufend
            const float u = juce::MathConstants<float>::twoPi * (float) fi / 12.0f;
            const float v = juce::MathConstants<float>::twoPi * ((float) (i % 3) / 3.0f) + 0.4f * (float) tri;
            const auto [q, z] = proj (u, v);
            if (i == 0) path.startNewSubPath (q); else path.lineTo (q);
            if (i % 3 == 2) ++tri;
            glowDot (g, q, 2.2f, ms.positivePole ? juce::Colour (0xffffc857) : juce::Colour (0xff5b8cff), z > 0 ? 0.9f : 0.35f);
        }
        path = path.createPathWithRoundedCorners (10.0f);
        glowStroke (g, path, (ms.positivePole ? juce::Colour (0xffffc857) : juce::Colour (0xff5b8cff)).withAlpha (0.8f), 1.1f, 0.6f);
    }

    // Helix-Generator: die Punkte sind genau die erzeugten Noten (A türkis, B violett), der gespielte Ton leuchtet
    void drawHelixEvents (juce::Graphics& g, juce::Rectangle<float> r)
    {
        using namespace ArpLook;
        auto hv = proc.getHelixView();
        int playingIdx = proc.hPlaying.load();
        if (hv.events.empty() || hv.root < 0) { hv.events = proc.renderHelix(); hv.root = proc.helixPreviewRoot(); playingIdx = -1; }
        if (hv.events.empty()) return;
        int lo = 127, hi = 0;
        for (auto& e : hv.events) { lo = std::min (lo, e.note); hi = std::max (hi, e.note); }
        const int base = hv.root - 12 * ((std::max (0, hv.root - lo) + 11) / 12);
        const int turns = std::max (2, (hi - base) / 12 + 1);
        const auto c = r.getCentre();
        const float H = r.getHeight() * 0.70f, W = std::min (r.getWidth(), r.getHeight()) * 0.28f;
        auto at = [&] (double semis)
        {
            const float t = (float) (semis / (12.0 * turns));
            const float a = juce::MathConstants<float>::twoPi * t * (float) turns + phase * 0.6f * flip;
            return std::make_pair (juce::Point<float> (c.x + W * std::cos (a), c.y + H * 0.5f - H * t + W * 0.25f * std::sin (a)), std::sin (a) > 0);
        };
        juce::Path p;
        for (int k = 0; k <= turns * 48; ++k)
        {
            const auto q = at (12.0 * turns * k / (turns * 48.0)).first;
            if (k == 0) p.startNewSubPath (q); else p.lineTo (q);
        }
        glowStroke (g, p, juce::Colour (0xff4fe3c1), 1.1f, 0.5f);
        // Verbindungslinie der Stimmen (Reihenfolge der Noten)
        for (int v = 0; v < 2; ++v)
        {
            juce::Path line; bool started = false;
            for (auto& e : hv.events)
            {
                if (e.voice != v) continue;
                const auto q = at (e.note - base).first;
                if (! started) { line.startNewSubPath (q); started = true; } else line.lineTo (q);
            }
            g.setColour ((v == 0 ? juce::Colour (0xff4fe3c1) : juce::Colour (0xffb9a8ff)).withAlpha (0.25f));
            g.strokePath (line, juce::PathStrokeType (1.0f));
        }
        std::vector<int> labelled;
        for (size_t i = 0; i < hv.events.size(); ++i)
        {
            const auto& e = hv.events[i];
            const auto [q, front] = at (e.note - base);
            const bool isPlaying = (int) i == playingIdx;
            const auto col = e.voice == 0 ? juce::Colour (0xff4fe3c1) : juce::Colour (0xffb9a8ff);
            glowDot (g, q, isPlaying ? 6.5f : 3.2f, (isPlaying ? juce::Colours::white : col).withAlpha (front ? 1.0f : 0.45f), isPlaying ? 1.8f : 0.6f);
            if (front && std::find (labelled.begin(), labelled.end(), e.note) == labelled.end())
            {
                labelled.push_back (e.note);
                g.setColour (textC.withAlpha (0.85f));
                g.setFont (juce::FontOptions (10.0f));
                g.drawText (noteName (psy::posMod (e.note, 12)) + juce::String (e.note / 12 - 2), juce::Rectangle<float> (q.x + 6.0f, q.y - 6.0f, 34.0f, 12.0f), juce::Justification::centredLeft);
            }
        }
        g.setColour (dimC);
        g.setFont (juce::FontOptions (11.0f));
        g.drawText (juce::String::fromUTF8 (psy::helix::modeNames()[(size_t) juce::jlimit (0, 3, proc.param ("helixMode"))]) + "  ·  "
                    + juce::String ((int) hv.events.size()) + juce::String::fromUTF8 (" Noten pro 4 Takte  ·  Punkte = echte MIDI-Noten"),
                    r.reduced (14.0f, 26.0f).removeFromTop (16.0f), juce::Justification::centredLeft);
    }

    void drawHelix (juce::Graphics& g, juce::Rectangle<float> r, const psy::MusterSettings& ms, const psy::Key& key, int playing)
    {
        if (proc.helixActive()) { drawHelixEvents (g, r); return; }
        using namespace ArpLook;
        const auto c = r.getCentre();
        const float H = r.getHeight() * 0.70f, W = std::min (r.getWidth(), r.getHeight()) * 0.28f;
        const int turns = std::max (2, ms.octaves + 1);
        juce::Path p;
        for (int k = 0; k <= turns * 48; ++k)
        {
            const float t = (float) k / (float) (turns * 48);
            const float a = juce::MathConstants<float>::twoPi * t * (float) turns + phase * 0.6f * flip;
            const juce::Point<float> q (c.x + W * std::cos (a), c.y + H * 0.5f - H * t + W * 0.25f * std::sin (a));
            if (k == 0) p.startNewSubPath (q); else p.lineTo (q);
        }
        glowStroke (g, p, juce::Colour (0xff4fe3c1), 1.3f, 0.8f);
        for (int o = 0; o < turns; ++o)
            for (int pc = 0; pc < 12; ++pc)
            {
                const float t = ((float) o + (float) pc / 12.0f) / (float) turns;
                const float a = juce::MathConstants<float>::twoPi * t * (float) turns + phase * 0.6f * flip;
                const juce::Point<float> q (c.x + W * std::cos (a), c.y + H * 0.5f - H * t + W * 0.25f * std::sin (a));
                const int note = psy::posMod (key.root + pc, 12);
                const bool inKey = key.isInScale (note);
                const bool front = std::sin (a) > 0;
                const bool isPlaying = playing >= 0 && psy::posMod (playing, 12) == note && (playing / 12 - 5 + 1) == o;
                if (inKey) glowDot (g, q, isPlaying ? 5.0f : 3.0f, (isPlaying ? juce::Colours::white : juce::Colour (0xff4fe3c1)).withAlpha (front ? 1.0f : 0.4f), isPlaying ? 1.5f : 0.6f);
                if (inKey && front)
                {
                    g.setColour (textC.withAlpha (0.8f));
                    g.setFont (juce::FontOptions (10.0f));
                    g.drawText (noteName (note), juce::Rectangle<float> (q.x + 6.0f, q.y - 6.0f, 24.0f, 12.0f), juce::Justification::centredLeft);
                }
            }
    }
};

// ============================================================================
//  AKKORD-KREIS / TONNETZ
// ============================================================================
class ChordWheel : public juce::Component
{
public:
    explicit ChordWheel (FractalKeysProcessor& p) : proc (p) {}
    bool tonnetz = false;
    std::function<void (const juce::String&)> onInfo;
    void tick() { phase += 0.033f; if (isShowing()) repaint(); }

    void paint (juce::Graphics& g) override
    {
        using namespace ArpLook;
        const auto r = getLocalBounds().toFloat();
        spaceBackground (g, r, phase);
        const auto prog = proc.getProgression();
        const int playing = proc.playingChord.load();
        if (tonnetz) paintTonnetz (g, r, prog, playing);
        else paintWheel (g, r, prog, playing);
        g.setFont (juce::FontOptions (11.0f));
        g.setColour (dimC);
        g.drawText (tonnetz ? juce::String::fromUTF8 ("Tonnetz: ▲ = Dur, ▼ = Moll – Nachbarn klingen weich hintereinander")
                            : juce::String::fromUTF8 ("Außen Dur (+ Pol), innen Moll (− Pol) – klicken = Akkord anhängen"),
                    r.reduced (10.0f, 6.0f).removeFromBottom (16.0f), juce::Justification::centred);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto hitChord = tonnetz ? hitTonnetz (e.position) : hitWheel (e.position);
        if (hitChord.root < 0) return;
        auto prog = proc.getProgression();
        if ((int) prog.size() >= 16) { if (onInfo) onInfo (juce::String::fromUTF8 ("Maximal 16 Akkorde.")); return; }
        prog.push_back ({ hitChord.root, hitChord.minor });
        proc.setProgression (prog);
        if (onInfo) onInfo (juce::String::fromUTF8 ("Akkord angehängt: ") + juce::String (psy::chordName ({ hitChord.root, hitChord.minor })));
        repaint();
    }

private:
    FractalKeysProcessor& proc;
    float phase = 0.0f;
    struct Hit { int root = -1; bool minor = false; };
    std::vector<std::pair<juce::Path, psy::Chord>> areas;

    void paintWheel (juce::Graphics& g, juce::Rectangle<float> r, const std::vector<psy::Chord>& prog, int playing)
    {
        using namespace ArpLook;
        areas.clear();
        const auto c = r.getCentre();
        const float R = std::min (r.getWidth(), r.getHeight()) * 0.44f;
        const auto key = proc.currentKey();
        for (int ring = 0; ring < 2; ++ring)   // 0 = Dur außen, 1 = Moll innen
        {
            const float r0 = ring == 0 ? R * 0.68f : R * 0.40f, r1 = ring == 0 ? R : R * 0.66f;
            for (int i = 0; i < 12; ++i)
            {
                const psy::Chord ch { ring == 0 ? psy::fifthsPos (i) : psy::posMod (psy::fifthsPos (i) + 9, 12), ring == 1 };
                const float a0 = -juce::MathConstants<float>::halfPi + juce::MathConstants<float>::twoPi * ((float) i - 0.5f) / 12.0f + 0.01f;
                const float a1 = a0 + juce::MathConstants<float>::twoPi / 12.0f - 0.02f;
                juce::Path seg;
                seg.addCentredArc (c.x, c.y, r1, r1, 0.0f, a0 + juce::MathConstants<float>::halfPi, a1 + juce::MathConstants<float>::halfPi, true);
                seg.addCentredArc (c.x, c.y, r0, r0, 0.0f, a1 + juce::MathConstants<float>::halfPi, a0 + juce::MathConstants<float>::halfPi, false);
                seg.closeSubPath();
                int inProg = -1;
                for (size_t k = 0; k < prog.size(); ++k) if (prog[k].root == ch.root && prog[k].minor == ch.minor) { inProg = (int) k; break; }
                const bool isPlaying = playing >= 0 && playing < (int) prog.size() && prog[(size_t) playing].root == ch.root && prog[(size_t) playing].minor == ch.minor;
                const bool diatonic = key.isInScale (ch.root) && key.isInScale (ch.root + (ch.minor ? 3 : 4)) && key.isInScale (ch.root + 7);
                const auto col = rayColour (ring == 0 ? 7 : 3);
                g.setColour ((isPlaying ? col.withAlpha (0.75f) : inProg >= 0 ? col.withAlpha (0.38f) : (diatonic ? col.withAlpha (0.16f) : Design::C::surface.withAlpha (0.35f))));
                g.fillPath (seg);
                g.setColour (diatonic ? col.withAlpha (0.8f) : dimC.withAlpha (0.35f));
                g.strokePath (seg, juce::PathStrokeType (isPlaying ? 2.0f : 1.0f));
                const float am = (a0 + a1) * 0.5f, rm = (r0 + r1) * 0.5f;
                const juce::Point<float> q (c.x + rm * std::cos (am), c.y + rm * std::sin (am));
                g.setFont (juce::FontOptions (ring == 0 ? 14.0f : 11.5f, juce::Font::bold));
                g.setColour (diatonic || inProg >= 0 ? textC : dimC.withAlpha (0.5f));
                g.drawText (juce::String (psy::chordName (ch)), juce::Rectangle<float> (q.x - 20.0f, q.y - 9.0f, 40.0f, 18.0f), juce::Justification::centred);
                if (inProg >= 0)
                {
                    g.setFont (juce::FontOptions (9.0f, juce::Font::bold));
                    g.setColour (juce::Colours::white);
                    g.drawText (juce::String (inProg + 1), juce::Rectangle<float> (q.x - 20.0f, q.y + 6.0f, 40.0f, 10.0f), juce::Justification::centred);
                }
                areas.push_back ({ seg, ch });
            }
        }
        // Verbindungslinien der Folge (wie Sternlinien)
        juce::Path link;
        for (size_t k = 0; k < prog.size(); ++k)
        {
            int pos = 0;
            for (int i = 0; i < 12; ++i)
                if ((! prog[k].minor && psy::fifthsPos (i) == prog[k].root) || (prog[k].minor && psy::posMod (psy::fifthsPos (i) + 9, 12) == prog[k].root)) pos = i;
            const float a = -juce::MathConstants<float>::halfPi + juce::MathConstants<float>::twoPi * (float) pos / 12.0f;
            const float rr = prog[k].minor ? R * 0.53f : R * 0.84f;
            const juce::Point<float> q (c.x + rr * std::cos (a), c.y + rr * std::sin (a));
            if (k == 0) link.startNewSubPath (q); else link.lineTo (q);
        }
        if (prog.size() > 1) glowStroke (g, link, juce::Colours::white.withAlpha (0.7f), 1.2f, 0.7f);
        // Mitte: Tonart + Vorzeichen
        const int sig = psy::keySignature (key.root, false);
        g.setFont (juce::FontOptions (18.0f, juce::Font::bold));
        g.setColour (textC);
        g.drawText (juce::String (noteName (key.root)), juce::Rectangle<float> (c.x - 40, c.y - 22, 80, 22), juce::Justification::centred);
        g.setFont (juce::FontOptions (11.0f));
        g.setColour (dimC);
        g.drawText (sig == 0 ? juce::String::fromUTF8 ("keine Vorzeichen") : juce::String (std::abs (sig)) + (sig > 0 ? juce::String::fromUTF8 (" ♯") : juce::String::fromUTF8 (" ♭")),
                    juce::Rectangle<float> (c.x - 60, c.y, 120, 16), juce::Justification::centred);
    }

    void paintTonnetz (juce::Graphics& g, juce::Rectangle<float> r, const std::vector<psy::Chord>& prog, int playing)
    {
        using namespace ArpLook;
        areas.clear();
        const auto key = proc.currentKey();
        const int cols = 7, rows = 4;
        const float cw = (r.getWidth() - 40.0f) / (float) cols, rh = (r.getHeight() - 50.0f) / (float) rows;
        auto nodePos = [&] (int col, int row) { return juce::Point<float> (r.getX() + 30.0f + cw * ((float) col + 0.5f * (float) row), r.getBottom() - 34.0f - rh * (float) row); };
        auto nodePc  = [&] (int col, int row) { return psy::posMod (key.root + 7 * (col - 3) + 4 * row, 12); };   // → Quinten, ↗ große Terzen
        for (int row = 0; row < rows - 1; ++row)
            for (int col = 0; col < cols - 1; ++col)
            {
                // Dreieck nach oben: Grundton, Quinte, große Terz = Dur
                const auto a = nodePos (col, row), b = nodePos (col + 1, row), cc = nodePos (col, row + 1);
                const psy::Chord maj { nodePc (col, row), false };
                // Dreieck nach unten: kleine Terz... (cc, b, d) = Moll mit Grundton cc - 4 ... Grundton = (col+1,row) - 7 + 3
                const auto d = nodePos (col + 1, row + 1);
                const psy::Chord minr { psy::posMod (nodePc (col, row + 1), 12), true };
                for (int t = 0; t < 2; ++t)
                {
                    juce::Path tri;
                    if (t == 0) tri.addTriangle (a, b, cc); else tri.addTriangle (cc, b, d);
                    const auto ch = t == 0 ? maj : minr;
                    int inProg = -1;
                    for (size_t k = 0; k < prog.size(); ++k) if (prog[k].root == ch.root && prog[k].minor == ch.minor) { inProg = (int) k; break; }
                    const bool isPlaying = playing >= 0 && playing < (int) prog.size() && prog[(size_t) playing].root == ch.root && prog[(size_t) playing].minor == ch.minor;
                    const auto col2 = rayColour (t == 0 ? 7 : 3);
                    g.setColour (isPlaying ? col2.withAlpha (0.7f) : inProg >= 0 ? col2.withAlpha (0.35f) : Design::C::surface.withAlpha (0.8f));
                    g.fillPath (tri);
                    g.setColour (col2.withAlpha (0.45f));
                    g.strokePath (tri, juce::PathStrokeType (1.0f));
                    const auto cen = t == 0 ? (a + b + cc) / 3.0f : (cc + b + d) / 3.0f;
                    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
                    g.setColour (textC.withAlpha (0.85f));
                    g.drawText (juce::String (psy::chordName (ch)), juce::Rectangle<float> (cen.x - 18, cen.y - 7, 36, 14), juce::Justification::centred);
                    areas.push_back ({ tri, ch });
                }
            }
        for (int row = 0; row < rows; ++row)
            for (int col = 0; col < cols; ++col)
            {
                const auto q = nodePos (col, row);
                if (q.x > r.getRight() - 10) continue;
                const int pc = nodePc (col, row);
                glowDot (g, q, 3.0f, key.isInScale (pc) ? juce::Colour (0xffffc857) : dimC, 0.6f);
                g.setColour (textC);
                g.setFont (juce::FontOptions (10.0f));
                g.drawText (noteName (pc), juce::Rectangle<float> (q.x - 12, q.y - 18, 24, 12), juce::Justification::centred);
            }
    }

    Hit hitWheel (juce::Point<float> p) const
    {
        for (auto& [path, ch] : areas) if (path.contains (p)) return { ch.root, ch.minor };
        return {};
    }
    Hit hitTonnetz (juce::Point<float> p) const { return hitWheel (p); }
};

// ============================================================================
//  AKKORDFOLGE + TERZ-DNA
// ============================================================================
class ProgressionStrip : public juce::Component
{
public:
    explicit ProgressionStrip (FractalKeysProcessor& p) : proc (p) {}
    std::function<void (const juce::String&)> onInfo;

    void paint (juce::Graphics& g) override
    {
        using namespace ArpLook;
        auto r = getLocalBounds().toFloat();
        g.setColour (space0.withAlpha (0.7f));
        g.fillRoundedRectangle (r, 8.0f);
        const auto prog = proc.getProgression();
        const int playing = proc.playingChord.load();
        const auto key = proc.currentKey();
        const bool tall = r.getHeight() > 120.0f;
        auto row = r.reduced (8.0f).removeFromTop (tall ? 56.0f : r.getHeight() - 16.0f);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.setColour (dimC);
        if (prog.empty())
            g.drawText (juce::String::fromUTF8 ("Noch keine Akkorde – RANDOM, eine Stimmung, ein Pad oder den Kreis anklicken"), row, juce::Justification::centredLeft);
        // Längen wie sie gerade klingen (Pro Akkord / Fest / Zufall / Muster / Progressiv)
        const auto lens = proc.chordLensForUi (prog);
        auto lenOf = [&] (size_t k) { return k < lens.size() ? lens[k] : proc.chordBeats (prog[k]); };
        double total = 0.0;
        for (size_t k = 0; k < prog.size(); ++k) total += lenOf (k);
        boxes.clear();
        float x = row.getX();
        static const juce::Colour feelCol[] = { juce::Colour (0xffffc857), juce::Colour (0xff9b7bff), juce::Colour (0xff5b8cff),
                                                juce::Colour (0xff4fe3c1), juce::Colour (0xffff5a6e), Design::C::accent };
        for (size_t k = 0; k < prog.size(); ++k)
        {
            const float w = total > 0.0 ? (float) (lenOf (k) / total) * row.getWidth() : 0.0f;
            auto b = juce::Rectangle<float> (x, row.getY(), std::max (8.0f, w - 4.0f), row.getHeight());
            x += w;
            const bool isPlaying = (int) k == playing;
            const auto col = feelCol[(int) psy::harmony::feel (key, prog[k])];
            g.setGradientFill (juce::ColourGradient (col.withAlpha (isPlaying ? 0.85f : 0.32f), b.getX(), b.getY(), col.withAlpha (0.06f), b.getX(), b.getBottom(), false));
            g.fillRoundedRectangle (b, 6.0f);
            g.setColour (isPlaying ? juce::Colours::white : col);
            g.drawRoundedRectangle (b, 6.0f, isPlaying ? 2.0f : 1.0f);
            g.setFont (juce::FontOptions (b.getWidth() > 60.0f ? 15.0f : 12.0f, juce::Font::bold));
            g.setColour (textC);
            g.drawFittedText (juce::String::fromUTF8 (psy::chordName (prog[k]).c_str()), b.withTrimmedBottom (14.0f).toNearestInt(), juce::Justification::centred, 1, 0.6f);
            g.setFont (juce::FontOptions (9.0f));
            g.setColour (dimC);
            {
                // Länge in Takten (z. B. 1, ½, 1½) unter dem Namen
                const double bars = lenOf (k) / 4.0;
                juce::String lt;
                if (std::abs (bars - std::round (bars)) < 1e-6) lt = juce::String ((int) std::lround (bars));
                else if (std::abs (bars * 2.0 - std::round (bars * 2.0)) < 1e-6) lt = (bars >= 1.0 ? juce::String ((int) bars) : juce::String()) + juce::String::fromUTF8 ("½");
                else if (std::abs (bars * 4.0 - std::round (bars * 4.0)) < 1e-6) lt = (bars >= 1.0 ? juce::String ((int) bars) + " " : juce::String()) + juce::String ((int) std::lround (std::fmod (bars, 1.0) * 4.0)) + "/4";
                else lt = juce::String (bars, 2);
                g.drawText (juce::String::fromUTF8 (psy::harmony::roman (key, prog[k]).c_str()) + juce::String::fromUTF8 ("  · ") + lt
                            + (prog[k].locked ? juce::String::fromUTF8 ("  · LOCK") : juce::String()),
                            b.removeFromBottom (14.0f), juce::Justification::centred);
            }
            boxes.push_back (juce::Rectangle<float> (x - w, row.getY(), w, row.getHeight()));
        }
        if (! tall) return;
        // Terz-DNA: Kette aus Terzen der Tonart mit Vorzeichen
        auto dna = r.reduced (8.0f).removeFromBottom (54.0f);
        const auto chain = psy::thirdChain (key.root, 9);
        const int sig = psy::keySignature (key.root, false);
        g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
        g.setColour (dimC);
        g.drawText (juce::String::fromUTF8 ("TERZ-DNA  ") + (sig == 0 ? juce::String ("0") : juce::String (std::abs (sig)) + (sig > 0 ? juce::String::fromUTF8 ("♯") : juce::String::fromUTF8 ("♭"))),
                    dna.removeFromLeft (84.0f), juce::Justification::centredLeft);
        const float hr = std::min (15.0f, dna.getWidth() / (float) chain.size() / 1.9f);
        for (size_t i = 0; i < chain.size(); ++i)
        {
            const juce::Point<float> q (dna.getX() + hr * 1.85f * (float) i + hr, dna.getCentreY() + (i % 2 ? hr * 0.75f : -hr * 0.75f));
            const bool inKey = key.isInScale (chain[i]);
            const auto col = i % 2 ? juce::Colour (0xff9b7bff) : juce::Colour (0xff4fe3c1);
            auto hx = hexagon (q, hr, juce::MathConstants<float>::pi / 6.0f);
            g.setColour (col.withAlpha (inKey ? 0.45f : 0.12f));
            g.fillPath (hx);
            g.setColour (col.withAlpha (inKey ? 1.0f : 0.4f));
            g.strokePath (hx, juce::PathStrokeType (1.0f));
            g.setColour (textC.withAlpha (inKey ? 1.0f : 0.5f));
            g.drawText (noteName (chain[i]), juce::Rectangle<float> (q.x - hr, q.y - 6, hr * 2, 12), juce::Justification::centred);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        pressed = -1; dragged = false;
        for (size_t k = 0; k < boxes.size(); ++k)
            if (boxes[k].contains (e.position))
            {
                if (e.mods.isPopupMenu()) { chordMenu ((int) k); return; }
                pressed = (int) k;   // Lock beim Loslassen (Ziehen = Akkord in die DAW)
                return;
            }
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (pressed < 0 || dragged || e.getDistanceFromDragStart() < 8) return;
        dragged = true;
        const auto f = proc.writeSingleChordMidiFile (pressed);
        if (f.existsAsFile())
        {
            if (onInfo) onInfo (juce::String::fromUTF8 ("Akkord als MIDI in die DAW ziehen …"));
            juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
        }
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        const int k = pressed; pressed = -1;
        if (k < 0 || dragged || k >= (int) boxes.size() || ! boxes[(size_t) k].contains (e.position)) return;
        // Klick = Lock an/aus (schützt vor RANDOM und MUTATE)
        auto prog = proc.getProgression();
        if (k < (int) prog.size())
        {
            prog[(size_t) k].locked = ! prog[(size_t) k].locked;
            proc.setProgression (prog);
            if (onInfo) onInfo (juce::String::fromUTF8 (prog[(size_t) k].locked ? "Akkord gesperrt – RANDOM und MUTATE lassen ihn stehen. Ziehen = in die DAW, Rechtsklick = mehr."
                                                                                : "Akkord wieder frei."));
            repaint();
        }
    }

private:
    void chordMenu (int k)
    {
        auto prog = proc.getProgression();
        if (k >= (int) prog.size()) return;
        juce::PopupMenu m, len, col;
        m.addSectionHeader (juce::String::fromUTF8 (psy::chordName (prog[(size_t) k]).c_str()));
        m.addItem (1, prog[(size_t) k].locked ? juce::String::fromUTF8 ("Entsperren") : juce::String::fromUTF8 ("Sperren (LOCK)"));
        m.addItem (2, juce::String::fromUTF8 ("Durch verwandten Akkord ersetzen"));
        // Passende Alternativen (ChordScore): beste Ersatzakkorde zwischen Vorgänger und Nachfolger, mit Begründung.
        // Die Folge läuft in Schleife, daher ist der Vorgänger des ersten Akkords der letzte (und umgekehrt).
        const auto alts = alternativesFor (prog, k);
        {
            juce::PopupMenu am;
            static const char* fn[] = { "Tonika", "Subdominante", "Dominante", "chromatisch" };
            for (size_t i = 0; i < alts.size(); ++i)
            {
                const auto& w = alts[i].why;
                juce::String t = juce::String::fromUTF8 (psy::chordName (alts[i].chord).c_str()) + "   ";
                t << w.common << juce::String::fromUTF8 (" gemeinsame Töne · Stimmführung ") << w.leading
                  << juce::String::fromUTF8 (" HT · ") << juce::String::fromUTF8 (fn[(int) w.func]);
                if (w.fit < 0.999f) t << juce::String::fromUTF8 (" · leitfremd");
                am.addItem (100 + (int) i, t);
            }
            m.addSubMenu (juce::String::fromUTF8 ("Passende Alternativen"), am, ! alts.empty());
            // Fortsetzung / Einfügen: Kandidaten zwischen diesem und dem nächsten Akkord (Folge als Schleife)
            const auto ins = insertCandidates (prog, k);
            juce::PopupMenu im;
            for (size_t i = 0; i < ins.size(); ++i)
            {
                const auto& w = ins[i].why;
                juce::String t = juce::String::fromUTF8 (psy::chordName (ins[i].chord).c_str()) + "   ";
                t << w.common << juce::String::fromUTF8 (" gemeinsame Töne · Stimmführung ") << w.leading
                  << juce::String::fromUTF8 (" HT · ") << juce::String::fromUTF8 (fn[(int) w.func]);
                if (w.fit < 0.999f) t << juce::String::fromUTF8 (" · leitfremd");
                im.addItem (200 + (int) i, t);
            }
            m.addSubMenu (juce::String::fromUTF8 ("Akkord dahinter einfügen"), im, ! ins.empty() && (int) prog.size() < 16);
            // Analyse der ganzen Folge (nur Anzeige)
            {
                const auto key = proc.currentKey();
                int scaleMask = 0;
                for (int st : key.steps()) scaleMask |= 1 << psy::posMod (key.root + st, 12);
                juce::PopupMenu em;
                for (const auto& l : psy::chordscore::explain (prog, scaleMask, key.root).lines)
                    em.addItem (juce::String::fromUTF8 (l.c_str()), false, false, nullptr);
                m.addSubMenu (juce::String::fromUTF8 ("Folge erklären"), em);
            }
        }
        for (int l : { 0, 5, 1, 6, 2, 7, 3, 4 })   // der Länge nach sortiert (Codes 5..7 sind neu)
            len.addItem (10 + l, juce::String::fromUTF8 (psy::harmony::lenNames()[(size_t) l]), true, prog[(size_t) k].len == l);
        m.addSubMenu (juce::String::fromUTF8 ("Länge"), len);
        const char* cols[] = { "Dreiklang", "mit Septime", "add9", "sus4", "sus2" };
        for (int c = 0; c < 5; ++c) col.addItem (20 + c, juce::String::fromUTF8 (cols[c]));
        m.addSubMenu (juce::String::fromUTF8 ("Farbe"), col);
        m.addItem (3, juce::String::fromUTF8 ("Entfernen"));
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [this, k] (int r)
        {
            auto p = proc.getProgression();
            if (k >= (int) p.size() || r == 0) return;
            auto& c = p[(size_t) k];
            if (r == 1) c.locked = ! c.locked;
            else if (r == 2)
            {
                std::mt19937 rng ((uint32_t) juce::Time::getMillisecondCounter());
                std::vector<psy::Chord> one { c };
                one[0].locked = false;
                psy::harmony::mutate (one, proc.currentKey(), 0.3f, 0.2f, rng);
                one[0].locked = c.locked;
                c = one[0];
            }
            else if (r == 3) p.erase (p.begin() + k);
            else if (r >= 200)
            {
                const auto ins = insertCandidates (p, k);   // gleiche Berechnung wie im Menü
                const size_t i = (size_t) (r - 200);
                if (i < ins.size() && p.size() < 16)
                {
                    auto nc = ins[i].chord; nc.locked = false; nc.len = c.len;
                    p.insert (p.begin() + k + 1, nc);
                    if (onInfo) onInfo (juce::String::fromUTF8 ("Eingefügt: ") + juce::String::fromUTF8 (psy::chordName (nc).c_str())
                                        + juce::String::fromUTF8 (" nach Akkord ") + juce::String (k + 1));
                }
            }
            else if (r >= 100)
            {
                const auto alts = alternativesFor (p, k);   // gleiche Berechnung wie im Menü (deterministisch)
                const size_t i = (size_t) (r - 100);
                if (i < alts.size())
                {
                    const bool lk = c.locked; const int ln = c.len;
                    c = alts[i].chord; c.locked = lk; c.len = ln;
                    if (onInfo) onInfo (juce::String::fromUTF8 ("Ersetzt durch ") + juce::String::fromUTF8 (psy::chordName (c).c_str())
                                        + juce::String::fromUTF8 (" (beste Bewertung an dieser Stelle: ") + juce::String (i + 1) + ")");
                }
            }
            else if (r >= 10 && r < 20) c.len = r - 10;
            else if (r >= 20)
            {
                c.ext = 0; if (c.kind == 3 || c.kind == 4) c.kind = 0;
                if (r == 21) c.ext = 1; else if (r == 22) c.ext = 2; else if (r == 23) c.kind = 4; else if (r == 24) c.kind = 3;
            }
            proc.setProgression (p);
            repaint();
        });
    }
    // Kandidaten für einen neuen Akkord zwischen Stelle k und k+1 (am Ende: zwischen letztem und erstem)
    std::vector<psy::chordscore::Candidate> insertCandidates (const std::vector<psy::Chord>& prog, int k) const
    {
        if (k < 0 || k >= (int) prog.size()) return {};
        const auto key = proc.currentKey();
        int scaleMask = 0;
        for (int st : key.steps()) scaleMask |= 1 << psy::posMod (key.root + st, 12);
        psy::chordscore::Weights w;
        w.surprise = proc.value ("progSurprise"); w.colour = proc.value ("progColor"); w.courage = proc.value ("progCourage");
        const int n = (int) prog.size();
        const psy::Chord& prev = prog[(size_t) k];
        const psy::Chord* next = n > 1 ? &prog[(size_t) ((k + 1) % n)] : nullptr;
        // „current“ = vorheriger Akkord: so wird er selbst nicht vorgeschlagen (kein bloßes Wiederholen)
        auto out = psy::chordscore::alternatives (&prev, prev, next, scaleMask, key.root, w, 9);
        if (next != nullptr) out.erase (std::remove_if (out.begin(), out.end(), [&] (const psy::chordscore::Candidate& c) { return c.chord.sameHarmony (*next); }), out.end());
        if (out.size() > 8) out.resize (8);
        return out;
    }

    std::vector<psy::chordscore::Candidate> alternativesFor (const std::vector<psy::Chord>& prog, int k) const
    {
        if (k < 0 || k >= (int) prog.size()) return {};
        const auto key = proc.currentKey();
        int scaleMask = 0;
        for (int st : key.steps()) scaleMask |= 1 << psy::posMod (key.root + st, 12);
        psy::chordscore::Weights w;
        w.surprise = proc.value ("progSurprise"); w.colour = proc.value ("progColor"); w.courage = proc.value ("progCourage");
        const int n = (int) prog.size();
        const psy::Chord* prev = n > 1 ? &prog[(size_t) ((k + n - 1) % n)] : nullptr;
        const psy::Chord* next = n > 1 ? &prog[(size_t) ((k + 1) % n)] : nullptr;
        auto out = psy::chordscore::alternatives (prev, prog[(size_t) k], next, scaleMask, key.root, w, 12);
        // Ein verminderter Akkord als Ersatz für eine Tonika klingt fast nie nach „Alternative“ – nach hinten (Reihenfolge sonst wie bewertet)
        if (psy::chordscore::function (prog[(size_t) k], key.root) == psy::chordscore::Tonic)
            std::stable_partition (out.begin(), out.end(), [] (const psy::chordscore::Candidate& c) { return c.chord.kind != 1; });
        if (out.size() > 8) out.resize (8);
        return out;
    }
public:

private:
    FractalKeysProcessor& proc;
    std::vector<juce::Rectangle<float>> boxes;
    int pressed = -1;
    bool dragged = false;
};

// Die Akkorde deiner Skala als große Pads: alles passt. Klick = anhängen, Farbe = Gefühl.
class ScalePads : public juce::Component
{
public:
    explicit ScalePads (FractalKeysProcessor& p) : proc (p) {}
    std::function<void (const juce::String&)> onInfo;
    void paint (juce::Graphics& g) override
    {
        using namespace ArpLook;
        const auto key = proc.currentKey();
        const int n = std::min (8, std::max (1, key.size()));
        const auto prog = proc.getProgression();
        const int playing = proc.playingChord.load();
        static const juce::Colour feelCol[] = { juce::Colour (0xffffc857), juce::Colour (0xff9b7bff), juce::Colour (0xff5b8cff),
                                                juce::Colour (0xff4fe3c1), juce::Colour (0xffff5a6e), Design::C::accent };
        auto r = getLocalBounds().toFloat();
        const float w = r.getWidth() / (float) n;
        pads.clear();
        for (int d = 0; d < n; ++d)
        {
            const auto ch = psy::harmony::diatonic (key, d);
            const auto f = psy::harmony::feel (key, ch);
            auto b = juce::Rectangle<float> (r.getX() + w * (float) d, r.getY(), w, r.getHeight()).reduced (3.0f, 1.0f);
            const bool now = playing >= 0 && playing < (int) prog.size() && prog[(size_t) playing].root == ch.root && prog[(size_t) playing].minor == ch.minor;
            const bool over = d == hover;
            g.setGradientFill (juce::ColourGradient (feelCol[f].withAlpha (now ? 0.75f : over ? 0.42f : 0.26f), b.getX(), b.getY(),
                                                     feelCol[f].withAlpha (0.05f), b.getX(), b.getBottom(), false));
            g.fillRoundedRectangle (b, 7.0f);
            g.setColour (now ? juce::Colours::white : feelCol[f].withAlpha (0.9f));
            g.drawRoundedRectangle (b, 7.0f, now ? 2.0f : 1.0f);
            g.setColour (textC);
            g.setFont (juce::FontOptions (16.0f, juce::Font::bold));
            g.drawFittedText (juce::String::fromUTF8 (psy::chordName (ch).c_str()), b.withTrimmedBottom (b.getHeight() * 0.42f).toNearestInt(), juce::Justification::centredBottom, 1, 0.6f);
            g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
            g.setColour (feelCol[f]);
            g.drawText (juce::String::fromUTF8 (psy::harmony::roman (key, ch).c_str()) + juce::String::fromUTF8 ("  ·  ") + juce::String::fromUTF8 (psy::harmony::feelNames()[(size_t) f]),
                        b.withTrimmedTop (b.getHeight() * 0.6f), juce::Justification::centredTop);
            pads.push_back (b);
        }
    }
    void mouseMove (const juce::MouseEvent& e) override { int h = -1; for (int k = 0; k < (int) pads.size(); ++k) if (pads[(size_t) k].contains (e.position)) h = k; if (h != hover) { hover = h; repaint(); } }
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        for (int d = 0; d < (int) pads.size(); ++d)
            if (pads[(size_t) d].contains (e.position))
            {
                auto prog = proc.getProgression();
                if ((int) prog.size() >= 16) { if (onInfo) onInfo (juce::String::fromUTF8 ("Maximal 16 Akkorde.")); return; }
                const auto key = proc.currentKey();
                auto ch = psy::harmony::diatonic (key, d);
                if (proc.value ("progColor") > 0.5f) psy::harmony::colourize (ch, key, d, 1);
                prog.push_back (ch);
                proc.setProgression (prog);
                if (onInfo) onInfo (juce::String::fromUTF8 ("Angehängt: ") + juce::String::fromUTF8 (psy::chordName (ch).c_str())
                                    + juce::String::fromUTF8 (" (") + juce::String::fromUTF8 (psy::harmony::feelNames()[(size_t) psy::harmony::feel (key, ch)]) + ")");
                repaint();
                return;
            }
    }
private:
    FractalKeysProcessor& proc;
    std::vector<juce::Rectangle<float>> pads;
    int hover = -1;
};

// ============================================================================
//  DIALOG-ANSICHT: deine Phrase oben, die Antwort darunter – oder die 4 Wege
// ============================================================================
class DialogView : public juce::Component
{
public:
    explicit DialogView (FractalKeysProcessor& p) : proc (p) {}
    void tick()
    {
        phase += 0.033f;
        if (proc.param ("dlgMode") == 2) tickParticles();
        if (isShowing()) repaint();
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (proc.param ("dlgMode") != 1) return;
        const int lane = juce::jlimit (0, 3, (int) ((e.position.y - lanesTop) / laneH));
        if (auto* prm = proc.apvts.getParameter ("dlgPath"))
            prm->setValueNotifyingHost (prm->convertTo0to1 ((float) (lane + 1)));
    }

    void paint (juce::Graphics& g) override
    {
        using namespace ArpLook;
        auto r = getLocalBounds().toFloat();
        spaceBackground (g, r, phase);
        const auto v = proc.getDialogView();
        const int mode = proc.param ("dlgMode");
        const auto key = proc.currentKey();
        const float chaos = proc.value ("dlgChaos");
        auto area = r.reduced (16.0f, 34.0f);

        g.setFont (juce::FontOptions (16.0f, juce::Font::bold));
        g.setColour (textC);
        static const char* titles[] = { "ANTWORT  ·  du spielst, das Plugin antwortet", "WEGE  ·  eine Note, vier Wege", "GEGENSTIMME LIVE" };
        g.drawText (juce::String::fromUTF8 (titles[juce::jlimit (0, 2, mode)]), r.reduced (14.0f, 8.0f).removeFromTop (22.0f), juce::Justification::centredLeft);
        // Intelligenz <-> Chaos als Farbverlauf
        {
            auto bar = r.reduced (14.0f, 12.0f).removeFromTop (14.0f).removeFromRight (220.0f);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4fe3c1), bar.getX(), 0, juce::Colour (0xffff5a6e), bar.getRight(), 0, false));
            g.fillRoundedRectangle (bar.withHeight (5.0f).withY (bar.getCentreY()), 2.5f);
            glowDot (g, { bar.getX() + bar.getWidth() * chaos, bar.getCentreY() + 2.5f }, 4.5f, juce::Colours::white, 1.0f);
            g.setFont (juce::FontOptions (10.0f));
            g.setColour (dimC);
            g.drawText (juce::String::fromUTF8 ("Intelligenz"), bar.withWidth (80.0f).translated (0, -12.0f), juce::Justification::centredLeft);
            g.drawText ("Chaos", bar.withTrimmedLeft (bar.getWidth() - 60.0f).translated (0, -12.0f), juce::Justification::centredRight);
        }

        if (mode == 1)
        {
            const int sel = proc.param ("dlgPath") - 1;
            const int step = proc.dlgPathStep.load();
            laneH = area.getHeight() / 4.0f;
            lanesTop = area.getY();
            static const juce::Colour cols[] = { juce::Colour (0xffffc857), juce::Colour (0xff6bea6b), juce::Colour (0xff4fe3c1), juce::Colour (0xffff5a6e) };
            for (int k = 0; k < 4; ++k)
            {
                auto lane = juce::Rectangle<float> (area.getX(), area.getY() + laneH * (float) k, area.getWidth(), laneH).reduced (0.0f, 4.0f);
                const bool isSel = k == sel;
                g.setColour (cols[k].withAlpha (isSel ? 0.14f : 0.04f));
                g.fillRoundedRectangle (lane, 8.0f);
                g.setColour (cols[k].withAlpha (isSel ? 0.9f : 0.3f));
                g.drawRoundedRectangle (lane, 8.0f, isSel ? 1.6f : 0.8f);
                g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
                g.drawText (juce::String (k + 1) + "  " + juce::String::fromUTF8 (psy::dialog::pathNames()[(size_t) k]), lane.removeFromLeft (150.0f).reduced (10.0f, 0.0f), juce::Justification::centredLeft);
                const auto& p = v.paths[(size_t) k];
                if (p.empty())
                {
                    g.setFont (juce::FontOptions (11.0f));
                    g.setColour (dimC);
                    g.drawText (juce::String::fromUTF8 ("eine Taste spielen …"), lane, juce::Justification::centredLeft);
                    continue;
                }
                int lo = 127, hi = 0;
                for (int n : p) { lo = std::min (lo, n); hi = std::max (hi, n); }
                lo -= 2; hi += 2;
                juce::Path line;
                const float dx = lane.getWidth() / (float) std::max (1, (int) p.size());
                for (size_t i = 0; i < p.size(); ++i)
                {
                    const float x = lane.getX() + dx * ((float) i + 0.5f);
                    const float y = lane.getBottom() - 6.0f - (lane.getHeight() - 12.0f) * (float) (p[i] - lo) / (float) std::max (1, hi - lo);
                    if (i == 0) line.startNewSubPath (x, y); else line.lineTo (x, y);
                }
                glowStroke (g, line, cols[k].withAlpha (isSel ? 0.9f : 0.4f), isSel ? 1.8f : 1.0f, isSel ? 1.0f : 0.4f);
                for (size_t i = 0; i < p.size(); ++i)
                {
                    const float x = lane.getX() + dx * ((float) i + 0.5f);
                    const float y = lane.getBottom() - 6.0f - (lane.getHeight() - 12.0f) * (float) (p[i] - lo) / (float) std::max (1, hi - lo);
                    const bool now = isSel && (int) i == step;
                    glowDot (g, { x, y }, now ? 5.5f : 3.2f, now ? juce::Colours::white : cols[k], now ? 1.4f : (isSel ? 0.8f : 0.3f));
                    g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
                    g.setColour ((key.isInScale (p[i]) ? textC : juce::Colour (0xffff5a6e)).withAlpha (isSel ? 1.0f : 0.5f));
                    g.drawText (noteName (p[i]), juce::Rectangle<float> (x - 14.0f, y - 20.0f, 28.0f, 12.0f), juce::Justification::centred);
                }
            }
            return;
        }

        if (mode == 2)
        {
            // rein visuell: fraktale Muster und fliegende Noten/Körner, die auf das Gespielte reagieren (Klang unverändert)
            paintFractal (g, area, chaos);
            paintParticles (g);
            g.setFont (juce::FontOptions (activity > 0.05f ? 11.0f : 13.0f));
            g.setColour (dimC.withAlpha (activity > 0.05f ? 0.55f : 1.0f));
            const auto hint = juce::String::fromUTF8 ("Spiel eine Note oder eine Melodie – eine zweite Stimme läuft im eingestellten Tempo in Gegenbewegung "
                                                      "(Terzen, Sexten, Quinten). Mit Chaos wird sie freier.");
            if (activity > 0.05f) g.drawFittedText (hint, area.removeFromBottom (30.0f).toNearestInt(), juce::Justification::centred, 2);
            else g.drawFittedText (hint, area.reduced (40.0f).toNearestInt(), juce::Justification::centred, 3);
            return;
        }

        // Antwort: zwei Bahnen
        const int st = proc.dlgState.load();
        const char* stateTxt[] = { "hört zu – spiel einfach ein paar Töne", "nimmt auf …", "antwortet" };
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.setColour (st == 2 ? juce::Colour (0xffffc857) : st == 1 ? juce::Colour (0xffff5a6e) : dimC);
        g.drawText (juce::String::fromUTF8 (stateTxt[juce::jlimit (0, 2, st)]), r.reduced (14.0f, 8.0f).removeFromBottom (18.0f), juce::Justification::centredLeft);
        auto top = area.removeFromTop (area.getHeight() * 0.5f).reduced (0.0f, 6.0f);
        auto bot = area.reduced (0.0f, 6.0f);
        double len = 1.0;
        for (auto& n : v.phrase) len = std::max (len, n.beat + n.length);
        for (auto& n : v.response) len = std::max (len, n.beat + n.length);
        len = std::ceil (len);
        auto drawLane = [&] (juce::Rectangle<float> lane, const juce::String& label, juce::Colour col, const auto& notes, int playing)
        {
            g.setColour (col.withAlpha (0.06f));
            g.fillRoundedRectangle (lane, 8.0f);
            g.setColour (col.withAlpha (0.5f));
            g.drawRoundedRectangle (lane, 8.0f, 1.0f);
            g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
            g.drawText (label, lane.removeFromLeft (110.0f).reduced (10.0f, 0.0f), juce::Justification::centredLeft);
            // Beat-Linien
            for (int b = 0; b <= (int) len; ++b)
            {
                const float x = lane.getX() + lane.getWidth() * (float) b / (float) len;
                g.setColour (juce::Colours::white.withAlpha (b % 4 == 0 ? 0.12f : 0.05f));
                g.drawVerticalLine ((int) x, lane.getY(), lane.getBottom());
            }
            if (notes.empty()) return;
            int lo = 127, hi = 0;
            for (auto& n : notes) { lo = std::min (lo, n.note); hi = std::max (hi, n.note); }
            lo -= 2; hi += 2;
            int i = 0;
            for (auto& n : notes)
            {
                const float x0 = lane.getX() + lane.getWidth() * (float) (n.beat / len);
                const float w = std::max (6.0f, lane.getWidth() * (float) (n.length / len) - 2.0f);
                const float y = lane.getBottom() - 8.0f - (lane.getHeight() - 16.0f) * (float) (n.note - lo) / (float) std::max (1, hi - lo);
                const bool now = i == playing;
                g.setColour (now ? juce::Colours::white : col.withAlpha (0.85f));
                g.fillRoundedRectangle (x0, y - 4.0f, w, 8.0f, 3.0f);
                g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
                g.setColour (textC.withAlpha (0.8f));
                g.drawText (noteName (n.note), juce::Rectangle<float> (x0 - 2.0f, y - 18.0f, 30.0f, 11.0f), juce::Justification::centredLeft);
                ++i;
            }
        };
        drawLane (top, juce::String::fromUTF8 ("DU"), juce::Colour (0xff4fe3c1), v.phrase, -1);
        drawLane (bot, juce::String::fromUTF8 ("ANTWORT"), juce::Colour (0xffffc857), v.response, proc.dlgPlaying.load());
    }

private:
    FractalKeysProcessor& proc;
    // ---------------- Gegenstimme live: Animation (nur Anzeige)
    struct Particle { float x, y, vx, vy, life, size, rot, spin; int note, kind; };
    std::vector<Particle> parts;
    std::array<uint32_t, 4> lastMask {};
    float activity = 0.0f;
    uint32_t prng = 12345u;
    float frand() { prng = prng * 1664525u + 1013904223u; return (float) (prng >> 8) / 16777216.0f; }
    static juce::Colour noteColour (int note) { return juce::Colour::fromHSV ((float) psy::posMod (note, 12) / 12.0f, 0.55f, 1.0f, 1.0f); }
    void tickParticles()
    {
        const auto area = getLocalBounds().toFloat().reduced (16.0f, 34.0f);
        const auto c = area.getCentre();
        int sounding = 0;
        for (int w = 0; w < 4; ++w)
        {
            const uint32_t m = proc.uiNotes[(size_t) w].load (std::memory_order_relaxed);
            const uint32_t fresh = m & ~lastMask[(size_t) w];
            lastMask[(size_t) w] = m;
            for (int b = 0; b < 32; ++b)
            {
                if ((m >> b) & 1u) ++sounding;
                if (((fresh >> b) & 1u) == 0u) continue;
                // neue Note: Ausbruch entlang einer Goldener-Winkel-Spirale (fraktale Blüte)
                const int note = w * 32 + b;
                const float base = frand() * juce::MathConstants<float>::twoPi;
                for (int k = 0; k < 14 && parts.size() < 400; ++k)
                {
                    const float a = base + (float) k * 2.39996f;
                    const float sp = 1.2f + 0.25f * (float) k + frand() * 1.5f;
                    parts.push_back ({ c.x, c.y, std::cos (a) * sp, std::sin (a) * sp, 1.0f, 2.0f + frand() * 3.0f,
                                       frand() * 6.28f, (frand() - 0.5f) * 0.3f, note, k % 3 });
                }
            }
        }
        // solange Töne klingen: feiner Körnerstrom (wie eine Grain Cloud)
        for (int k = 0; k < std::min (4, sounding * 2) && parts.size() < 400; ++k)
        {
            const float a = frand() * juce::MathConstants<float>::twoPi, sp = 0.5f + frand() * 2.0f;
            parts.push_back ({ c.x + std::cos (a) * 20.0f, c.y + std::sin (a) * 20.0f, std::cos (a) * sp, std::sin (a) * sp, 0.8f, 1.2f + frand() * 1.6f,
                               0.0f, 0.0f, proc.lastOutputNote.load(), 1 });
        }
        activity = juce::jlimit (0.0f, 1.0f, activity * 0.94f + (sounding > 0 ? 0.08f : 0.0f));
        for (auto& p : parts)
        {
            // leichte Wirbel um die Mitte (spiralförmig), langsam ausblenden
            const float dx = p.x - c.x, dy = p.y - c.y;
            p.vx += -dy * 0.0009f; p.vy += dx * 0.0009f;
            p.x += p.vx; p.y += p.vy; p.rot += p.spin;
            p.life -= p.kind == 1 ? 0.018f : 0.012f;
        }
        parts.erase (std::remove_if (parts.begin(), parts.end(), [&] (const Particle& p) { return p.life <= 0.0f || ! area.expanded (40.0f).contains (p.x, p.y); }), parts.end());
    }
    void branch (juce::Graphics& g, juce::Point<float> p, float ang, float len, int depth, float spread, juce::Colour col)
    {
        if (depth <= 0 || len < 2.0f) return;
        const juce::Point<float> q (p.x + std::cos (ang) * len, p.y + std::sin (ang) * len);
        g.setColour (col.withMultipliedAlpha (0.25f + 0.12f * (float) depth));
        g.drawLine (p.x, p.y, q.x, q.y, 0.5f + 0.35f * (float) depth);
        branch (g, q, ang - spread, len * 0.68f, depth - 1, spread, col);
        branch (g, q, ang + spread, len * 0.68f, depth - 1, spread, col);
    }
    void paintFractal (juce::Graphics& g, juce::Rectangle<float> area, float chaos)
    {
        const auto c = area.getCentre();
        const float a = 0.12f + 0.55f * activity;
        const int arms = 6;
        const float len = std::min (area.getWidth(), area.getHeight()) * (0.13f + 0.05f * activity);
        const float spread = 0.42f + 0.25f * std::sin (phase * 0.7f) + 0.3f * chaos;
        const auto col = noteColour (std::max (0, proc.lastOutputNote.load())).withAlpha (a);
        for (int i = 0; i < arms; ++i)
            branch (g, c, phase * 0.25f + (float) i * juce::MathConstants<float>::twoPi / (float) arms, len, 5, spread, col);
        // Mandala-Ringe
        for (int k = 1; k <= 3; ++k)
        {
            const float rr = len * (0.6f + 0.55f * (float) k) * (1.0f + 0.04f * std::sin (phase * 2.0f + (float) k));
            g.setColour (col.withMultipliedAlpha (0.35f));
            g.drawEllipse (c.x - rr, c.y - rr, rr * 2.0f, rr * 2.0f, 0.7f);
        }
    }
    void paintParticles (juce::Graphics& g)
    {
        for (auto& p : parts)
        {
            const auto col = noteColour (p.note).withAlpha (juce::jlimit (0.0f, 1.0f, p.life));
            if (p.kind == 1) { ArpLook::glowDot (g, { p.x, p.y }, p.size, col, p.life); continue; }
            if (p.kind == 2)
            {
                // kleiner Würfel
                juce::Path d; d.addRoundedRectangle (-p.size * 1.6f, -p.size * 1.6f, p.size * 3.2f, p.size * 3.2f, 1.5f);
                g.setColour (col.withMultipliedAlpha (0.8f));
                g.fillPath (d, juce::AffineTransform::rotation (p.rot).translated (p.x, p.y));
                continue;
            }
            g.setColour (col);
            g.setFont (juce::FontOptions (9.0f + p.size * 2.5f, juce::Font::bold));
            g.drawText (juce::String::fromUTF8 (p.note % 2 == 0 ? "♪" : "♫"), juce::Rectangle<float> (p.x - 12.0f, p.y - 12.0f, 24.0f, 24.0f), juce::Justification::centred);
        }
    }
    float phase = 0.0f, laneH = 40.0f, lanesTop = 0.0f;
};

// ============================================================================
//  STIMMEN-ANSICHT: 5 Bahnen, jedes Motiv als leuchtende Punkte, Abspielposition hell
// ============================================================================
class VoicesView : public juce::Component
{
public:
    explicit VoicesView (FractalKeysProcessor& p) : proc (p) {}
    void tick() { phase += 0.033f; if (isShowing()) repaint(); }
    void paint (juce::Graphics& g) override
    {
        using namespace ArpLook;
        auto r = getLocalBounds().toFloat();
        g.setColour (space0.withAlpha (0.8f));
        g.fillRoundedRectangle (r, 8.0f);
        const auto v = proc.getVoicesView();
        static const juce::Colour cols[] = { juce::Colour (0xffffc857), juce::Colour (0xff9b7bff), juce::Colour (0xff4fe3c1), juce::Colour (0xff6bea6b), juce::Colour (0xffff5a6e) };
        const float h = r.getHeight() / 5.0f;
        for (int k = 0; k < 5; ++k)
        {
            auto lane = juce::Rectangle<float> (r.getX(), r.getY() + h * (float) k, r.getWidth(), h).reduced (6.0f, 6.0f);
            const auto s = proc.voiceSettings (k);
            const bool act = ! v.running || ((v.activeMask >> k) & 1);
            g.setColour (cols[k].withAlpha (s.on ? (act ? 0.10f : 0.03f) : 0.02f));
            g.fillRoundedRectangle (lane, 6.0f);
            if (s.on && v.running && ! act)
            {
                g.setColour (dimC.withAlpha (0.6f));
                g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
                g.drawText (juce::String::fromUTF8 ("PAUSIERT"), lane.reduced (8.0f, 2.0f), juce::Justification::topRight);
            }
            if (proc.flag (("v" + juce::String (k + 1) + "Lock").toRawUTF8()))
            {
                g.setColour (juce::Colour (0xffffc857));
                g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
                g.drawText ("LOCK", lane.reduced (8.0f, 2.0f), juce::Justification::bottomRight);
            }
            const auto& m = v.motifs[(size_t) k];
            const int len = std::max (1, (int) (m.empty() ? s.loopLen : (int) m.size()));
            int lo = 127, hi = 0;
            for (int n : m) if (n >= 0) { lo = std::min (lo, n); hi = std::max (hi, n); }
            if (lo > hi) { lo = 60; hi = 72; }
            lo -= 1; hi += 1;
            const float dx = lane.getWidth() / (float) len;
            for (int i = 0; i < len; ++i)
            {
                const float x = lane.getX() + dx * (float) i;
                g.setColour (juce::Colours::white.withAlpha (i % 4 == 0 ? 0.08f : 0.03f));
                g.drawVerticalLine ((int) x, lane.getY(), lane.getBottom());
                if (i >= (int) m.size() || m[(size_t) i] < 0) continue;
                const float y = lane.getBottom() - 5.0f - (lane.getHeight() - 10.0f) * (float) (m[(size_t) i] - lo) / (float) std::max (1, hi - lo);
                const bool now = s.on && i == v.pos[(size_t) k];
                g.setColour ((now ? juce::Colours::white : cols[k]).withAlpha (s.on ? (act ? 0.9f : 0.3f) : 0.25f));
                g.fillRoundedRectangle (x + 1.0f, y - 3.0f, std::max (3.0f, dx - 2.0f), 6.0f, 2.5f);
                if (now) glowDot (g, { x + dx * 0.5f, y }, 3.0f, juce::Colours::white, 1.2f);
            }
            if (m.empty())
            {
                g.setFont (juce::FontOptions (11.0f));
                g.setColour (dimC);
                g.drawText (juce::String::fromUTF8 ("Taste halten …"), lane, juce::Justification::centred);
            }
        }
    }
private:
    FractalKeysProcessor& proc;
    float phase = 0.0f;
};


// ============================================================================
//  STIMMEN-NETZ: 5 Stimmen als Knoten (Fünfeck), Linien zwischen gleichzeitig aktiven Stimmen,
//  dezente fraktale Verzweigung im Hintergrund, Knoten leuchten beim Spielen
// ============================================================================
class VoiceNetwork : public juce::Component
{
public:
    explicit VoiceNetwork (FractalKeysProcessor& p) : proc (p) {}
    void tick() { phase += 0.02f; if (isShowing()) repaint(); }
    void resized() override { bgDirty = true; }
    void paint (juce::Graphics& g) override
    {
        using namespace ArpLook;
        auto r = getLocalBounds().toFloat();
        if (bgDirty || bg.getWidth() != getWidth() || bg.getHeight() != getHeight()) renderBackground();
        g.drawImageAt (bg, 0, 0);
        static const juce::Colour cols[] = { juce::Colour (0xffffc857), juce::Colour (0xff9b7bff), juce::Colour (0xff4fe3c1), juce::Colour (0xff6bea6b), juce::Colour (0xffff5a6e) };
        const auto v = proc.getVoicesView();
        const auto c = r.getCentre();
        const float rad = std::min (r.getWidth(), r.getHeight()) * 0.36f;
        juce::Point<float> pt[5];
        for (int k = 0; k < 5; ++k)
        {
            const float a = -juce::MathConstants<float>::halfPi + juce::MathConstants<float>::twoPi * (float) k / 5.0f;
            pt[k] = { c.x + rad * std::cos (a), c.y + rad * std::sin (a) };
        }
        int on = 0;
        for (int k = 0; k < 5; ++k) if (proc.voiceSettings (k).on) on |= 1 << k;
        const int act = v.running ? (v.activeMask & on) : on;
        // Verbindungen: aktive Stimmen sind verbunden, Punkte wandern entlang
        for (int a = 0; a < 5; ++a)
            for (int b = a + 1; b < 5; ++b)
            {
                const bool both = ((act >> a) & 1) && ((act >> b) & 1);
                g.setColour (juce::Colours::white.withAlpha (both ? 0.22f : 0.04f));
                g.drawLine ({ pt[a], pt[b] }, both ? 1.4f : 0.8f);
                if (both)
                {
                    const float f = std::fmod (phase * 0.6f + (float) (a * 5 + b) * 0.17f, 1.0f);
                    glowDot (g, pt[a] + (pt[b] - pt[a]) * f, 1.8f, cols[a].interpolatedWith (cols[b], f), 0.8f);
                }
            }
        // Knoten
        for (int k = 0; k < 5; ++k)
        {
            const auto s = proc.voiceSettings (k);
            const bool active = (act >> k) & 1;
            const double since = v.nowBeat - v.lastBeat[(size_t) k];
            const float pulse = (v.running && active && since >= 0.0) ? (float) std::exp (-since * 5.0) : 0.0f;
            const float nr = 15.0f + 6.0f * pulse;
            if (pulse > 0.02f) { g.setColour (cols[k].withAlpha (0.25f * pulse)); g.fillEllipse (pt[k].x - nr * 1.8f, pt[k].y - nr * 1.8f, nr * 3.6f, nr * 3.6f); }
            g.setColour (space0);
            g.fillEllipse (pt[k].x - nr, pt[k].y - nr, nr * 2, nr * 2);
            g.setColour (cols[k].withAlpha (s.on ? (active ? 1.0f : 0.35f) : 0.12f));
            g.drawEllipse (pt[k].x - nr, pt[k].y - nr, nr * 2, nr * 2, active ? 2.2f : 1.2f);
            g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
            g.drawText (juce::String (k + 1), juce::Rectangle<float> (pt[k].x - nr, pt[k].y - nr, nr * 2, nr * 2), juce::Justification::centred);
            const juce::String t = juce::String::fromUTF8 (psy::voices::typeNames()[(size_t) juce::jlimit (0, (int) psy::voices::typeNames().size() - 1, s.type)]);
            g.setFont (juce::FontOptions (10.0f));
            g.setColour (dimC.withAlpha (s.on ? 1.0f : 0.4f));
            const bool below = pt[k].y > c.y;
            g.drawText (t + (proc.flag (("v" + juce::String (k + 1) + "Lock").toRawUTF8()) ? juce::String::fromUTF8 ("  · LOCK") : juce::String()),
                        juce::Rectangle<float> (pt[k].x - 70.0f, below ? pt[k].y + nr + 2.0f : pt[k].y - nr - 15.0f, 140.0f, 13.0f), juce::Justification::centred);
            if (v.memory[(size_t) k] > 0)
                for (int q = 0; q < v.memory[(size_t) k]; ++q)        // Gedächtnis: kleine Punkte am Knoten
                {
                    const float qa = (float) q * 0.5f - 1.2f;
                    g.setColour (cols[k].withAlpha (0.5f));
                    g.fillEllipse (pt[k].x + (nr + 5.0f) * std::cos (qa) - 1.5f, pt[k].y + (nr + 5.0f) * std::sin (qa) - 1.5f, 3.0f, 3.0f);
                }
        }
        // Mitte: Modus
        g.setColour (textC);
        g.setFont (juce::FontOptions (12.5f, juce::Font::bold));
        g.drawText (juce::String::fromUTF8 (psy::voices::activityNames()[(size_t) juce::jlimit (0, 7, proc.param ("vgMode"))]),
                    juce::Rectangle<float> (c.x - 80.0f, c.y - 16.0f, 160.0f, 16.0f), juce::Justification::centred);
        g.setFont (juce::FontOptions (10.5f));
        g.setColour (dimC);
        int n = 0; for (int k = 0; k < 5; ++k) n += (act >> k) & 1;
        g.drawText (juce::String (n) + " von max. " + juce::String (proc.param ("vgMax")) + juce::String::fromUTF8 (" aktiv"),
                    juce::Rectangle<float> (c.x - 80.0f, c.y + 1.0f, 160.0f, 14.0f), juce::Justification::centred);
    }
private:
    FractalKeysProcessor& proc;
    float phase = 0.0f;
    juce::Image bg;
    bool bgDirty = true;
    void renderBackground()
    {
        bgDirty = false;
        bg = juce::Image (juce::Image::ARGB, std::max (1, getWidth()), std::max (1, getHeight()), true);
        juce::Graphics g (bg);
        auto r = getLocalBounds().toFloat();
        g.setColour (ArpLook::space0.withAlpha (0.85f));
        g.fillRoundedRectangle (r, 8.0f);
        // dezente fraktale Verzweigung (fest, ändert sich nicht)
        juce::Path p;
        std::function<void (juce::Point<float>, float, float, int)> branch = [&] (juce::Point<float> a, float ang, float len, int depth)
        {
            if (depth == 0 || len < 4.0f) return;
            const juce::Point<float> b (a.x + len * std::cos (ang), a.y + len * std::sin (ang));
            p.startNewSubPath (a); p.lineTo (b);
            branch (b, ang - 0.45f, len * 0.68f, depth - 1);
            branch (b, ang + 0.45f, len * 0.68f, depth - 1);
        };
        const auto c = r.getCentre();
        const float base = std::min (r.getWidth(), r.getHeight()) * 0.2f;
        for (int k = 0; k < 5; ++k)
            branch (c, -juce::MathConstants<float>::halfPi + juce::MathConstants<float>::twoPi * ((float) k + 0.5f) / 5.0f, base, 6);
        g.setColour (Design::C::accent.withAlpha (0.045f));
        g.strokePath (p, juce::PathStrokeType (1.0f));
        // feines Fünfeck-Raster
        for (int ring = 1; ring <= 3; ++ring)
        {
            juce::Path pg;
            const float rr = std::min (r.getWidth(), r.getHeight()) * 0.12f * (float) ring;
            for (int k = 0; k <= 5; ++k)
            {
                const float a = -juce::MathConstants<float>::halfPi + juce::MathConstants<float>::twoPi * (float) k / 5.0f;
                const juce::Point<float> q (c.x + rr * std::cos (a), c.y + rr * std::sin (a));
                if (k == 0) pg.startNewSubPath (q); else pg.lineTo (q);
            }
            g.setColour (juce::Colours::white.withAlpha (0.035f));
            g.strokePath (pg, juce::PathStrokeType (1.0f));
        }
    }
};

// ============================================================================
//  LFO-ANZEIGE: eine Periode der Form, leuchtender Punkt läuft mit; bei "Eigene" zeichnen
// ============================================================================
// Farbe je LFO (Ringe, Griffe, Matrix)
inline juce::Colour lfoColour (int i)
{
    // D2: alle LFOs in der Modulationsfarbe (vier Abstufungen, Nummer unterscheidet)
    static const juce::Colour c[] = { Design::C::mod, Design::C::mod.interpolatedWith (Design::C::text, 0.4f), Design::C::mod.interpolatedWith (Design::C::accent, 0.45f), Design::C::mod.darker (0.35f) };
    return c[(size_t) juce::jlimit (0, 3, i)];
}

// Kleiner Power-Schalter (an = leuchtet in der Farbe)
class PowerToggle : public juce::ToggleButton
{
public:
    juce::Colour colour { 0xff5b8cff };
    bool invert = false;          // true: "an" = Bypass (leuchtet, wenn NICHT gebypasst)
    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        const bool lit = invert ? ! getToggleState() : getToggleState();
        auto r = getLocalBounds().toFloat().reduced (2.0f);
        const float d = std::min (r.getWidth(), r.getHeight());
        auto c = r.withSizeKeepingCentre (d, d);
        g.setColour (lit ? colour.withAlpha (0.25f) : juce::Colours::black.withAlpha (over ? 0.35f : 0.2f));
        g.fillEllipse (c);
        g.setColour (lit ? colour : juce::Colour (0xff5a6285));
        juce::Path arc;
        arc.addCentredArc (c.getCentreX(), c.getCentreY(), d * 0.28f, d * 0.28f, 0.0f, 0.7f, 6.28f - 0.7f, true);
        g.strokePath (arc, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.drawLine (c.getCentreX(), c.getY() + d * 0.16f, c.getCentreX(), c.getCentreY(), 1.6f);
    }
};

// LFO-Kurve groß: Formen anzeigen, eigene Kurve mit Punkten bearbeiten (Serum-Stil)
//  Klick ins Leere = Punkt setzen · Punkt ziehen = verschieben · Doppelklick / Rechtsklick auf Punkt = löschen bzw. Art
//  Stift = frei zeichnen · andere Form anklicken = in eigene Kurve umwandeln
class LfoScope : public juce::Component
{
public:
    LfoScope (FractalKeysProcessor& p, int index) : proc (p), idx (index) {}
    bool pencil = false;
    std::function<void (const juce::String&)> onInfo;

    juce::Rectangle<float> inner() const { return getLocalBounds().toFloat().reduced (10.0f, 12.0f); }
    float yOf (float v01) const { auto r = inner(); return r.getBottom() - v01 * r.getHeight(); }

    void paint (juce::Graphics& g) override
    {
        using namespace ArpLook;
        auto r = getLocalBounds().toFloat();
        g.setColour (space0.withAlpha (0.9f));
        g.fillRoundedRectangle (r, 8.0f);
        const auto s = proc.lfoSettings (idx);
        const auto curve = proc.getLfoCurve (idx);
        const auto col = lfoColour (idx);
        auto in = inner();
        // Raster
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        for (int k = 1; k < 8; ++k) g.drawVerticalLine ((int) (in.getX() + in.getWidth() * k / 8.0f), in.getY(), in.getBottom());
        for (int k = 1; k < 4; ++k) g.drawHorizontalLine ((int) (in.getY() + in.getHeight() * k / 4.0f), in.getX(), in.getRight());
        g.setColour (juce::Colours::white.withAlpha (0.14f));
        g.drawHorizontalLine ((int) (s.unipolar ? in.getBottom() : in.getCentreY()), in.getX(), in.getRight());
        g.setFont (juce::FontOptions (9.5f));
        g.setColour (dimC);
        g.drawText (s.unipolar ? "1" : "+1", (int) in.getX() + 2, (int) in.getY(), 30, 12, juce::Justification::topLeft);
        g.drawText (s.unipolar ? "0" : "-1", (int) in.getX() + 2, (int) in.getBottom() - 12, 30, 12, juce::Justification::bottomLeft);
        g.drawText (s.unipolar ? "UNIPOLAR" : "BIPOLAR", in.toNearestInt().removeFromTop (12), juce::Justification::topRight);
        // Kurve (x = Position im Zyklus ohne Phase; die Phase verschiebt die Welle)
        juce::Path wave, fill;
        const bool random = psy::lfo::Engine::isRandom (s.shape);
        const float phNow = proc.lfoPhaseUi[(size_t) idx].load();                       // enthält die Phase
        const float xNow = phNow - s.phase - std::floor (phNow - s.phase);              // Position auf der x-Achse
        if (random) recordHistory (xNow, proc.lfoRawUi[(size_t) idx].load(), s.on);
        for (int k = 0; k <= 300; ++k)
        {
            const double ph = (double) k / 300.0;
            float v;
            if (random) v = history[(size_t) std::min (kHist - 1, (int) (ph * kHist))];   // echte, zuletzt gespielte Werte
            else v = psy::lfo::Engine::shapeAt (s.shape, ph + s.phase, curve, s.width);
            if (! random && s.quant >= 2) { const float q = (float) (s.quant - 1); v = std::round ((v + 1.0f) * 0.5f * q) / q * 2.0f - 1.0f; }
            const float x = in.getX() + in.getWidth() * (float) ph;
            const float y = yOf ((v + 1.0f) * 0.5f);
            if (k == 0) { wave.startNewSubPath (x, y); fill.startNewSubPath (x, in.getBottom()); fill.lineTo (x, y); }
            else { wave.lineTo (x, y); fill.lineTo (x, y); }
        }
        fill.lineTo (in.getRight(), in.getBottom());
        fill.closeSubPath();
        g.setGradientFill (juce::ColourGradient (col.withAlpha (0.28f), 0, in.getY(), col.withAlpha (0.02f), 0, in.getBottom(), false));
        g.fillPath (fill);
        glowStroke (g, wave, s.on ? col : col.withSaturation (0.1f), 2.0f, 0.9f);
        // Punkte der eigenen Kurve
        if (s.shape == psy::lfo::Custom)
        {
            for (int k = 0; k < curve.n; ++k)
            {
                const float x = in.getX() + in.getWidth() * curve.x[(size_t) k];
                const float y = yOf (curve.y[(size_t) k]);
                const bool hot = k == dragPoint || k == hoverPoint;
                g.setColour (Design::C::bg);
                g.fillEllipse (x - 5.5f, y - 5.5f, 11.0f, 11.0f);
                g.setColour (hot ? juce::Colours::white : col);
                g.drawEllipse (x - 5.0f, y - 5.0f, 10.0f, 10.0f, 2.0f);
                if (curve.interp[(size_t) k] != psy::lfo::Linear)
                {
                    g.setFont (juce::FontOptions (8.5f));
                    g.drawText (curve.interp[(size_t) k] == psy::lfo::Smooth ? "~" : "_", (int) x + 5, (int) y - 14, 12, 10, juce::Justification::centredLeft);
                }
            }
        }
        // laufender Punkt
        float dv;
        if (random) dv = proc.lfoRawUi[(size_t) idx].load();
        else
        {
            dv = psy::lfo::Engine::shapeAt (s.shape, phNow, curve, s.width);
            if (s.quant >= 2) { const float q = (float) (s.quant - 1); dv = std::round ((dv + 1.0f) * 0.5f * q) / q * 2.0f - 1.0f; }
        }
        if (s.on)
        {
            const float px = in.getX() + in.getWidth() * xNow;
            g.setColour (juce::Colours::white.withAlpha (0.18f));
            g.drawVerticalLine ((int) px, in.getY(), in.getBottom());
            glowDot (g, { px, yOf ((dv + 1.0f) * 0.5f) }, 4.5f, juce::Colours::white, 1.3f);
        }
        g.setFont (juce::FontOptions (10.0f));
        g.setColour (dimC);
        g.drawText (s.shape == psy::lfo::Custom ? juce::String::fromUTF8 (pencil ? "Stift: frei zeichnen" : "Klick = Punkt · ziehen = verschieben · Doppelklick = löschen · Rechtsklick = Art")
                                                : juce::String::fromUTF8 ("Klicken = als eigene Kurve bearbeiten"),
                    r.reduced (12.0f, 2.0f).toNearestInt(), juce::Justification::bottomRight);
    }

    // Zufallsformen: Verlauf der echten Werte über einen Zyklus (wird beim Malen fortgeschrieben)
    static constexpr int kHist = 256;
    std::array<float, kHist> history {};
    int histLast = -1;
    void recordHistory (float x01, float v, bool on)
    {
        const int cur = std::clamp ((int) (x01 * kHist), 0, kHist - 1);
        if (! on) { history.fill (0.0f); histLast = -1; return; }
        if (histLast < 0) { history[(size_t) cur] = v; histLast = cur; return; }
        int i = histLast;
        int guard = 0;
        while (i != cur && guard++ < kHist) { i = (i + 1) % kHist; history[(size_t) i] = v; }   // bis zur aktuellen Position auffüllen
        history[(size_t) cur] = v;
        histLast = cur;
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const int h = hitPoint (e.position);
        if (h != hoverPoint) { hoverPoint = h; repaint(); }
    }
    void mouseExit (const juce::MouseEvent&) override { hoverPoint = -1; repaint(); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        auto s = proc.lfoSettings (idx);
        if (s.shape != psy::lfo::Custom) { convertToCustom(); return; }
        auto c = proc.getLfoCurve (idx);
        const int h = hitPoint (e.position);
        if (e.mods.isPopupMenu())
        {
            if (h >= 0) pointMenu (h);
            return;
        }
        if (pencil) { paintAt (e.position); return; }
        if (h >= 0) { dragPoint = h; return; }
        const auto v = toValue (e.position);
        dragPoint = c.add (v.x, v.y, psy::lfo::Linear);
        if (dragPoint >= 0) proc.setLfoCurve (idx, c);
        else if (onInfo) onInfo (juce::String::fromUTF8 ("Maximal 32 Punkte."));
        repaint();
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (pencil && ! e.mods.isPopupMenu()) { paintAt (e.position); return; }
        if (dragPoint < 0) return;
        auto c = proc.getLfoCurve (idx);
        if (dragPoint >= c.n) return;
        const auto v = toValue (e.position);
        // x zwischen den Nachbarn halten (Reihenfolge bleibt), erster Punkt bleibt auf 0, wenn er dort war
        const float lo = dragPoint > 0 ? c.x[(size_t) dragPoint - 1] + 0.002f : 0.0f;
        const float hi = dragPoint + 1 < c.n ? c.x[(size_t) dragPoint + 1] - 0.002f : 0.999f;
        if (! (dragPoint == 0 && c.x[0] <= 0.0f)) c.x[(size_t) dragPoint] = juce::jlimit (lo, std::max (lo, hi), e.mods.isShiftDown() ? std::round (v.x * 16.0f) / 16.0f : v.x);
        c.y[(size_t) dragPoint] = e.mods.isShiftDown() ? std::round (v.y * 8.0f) / 8.0f : v.y;
        proc.setLfoCurve (idx, c);
        repaint();
    }
    void mouseUp (const juce::MouseEvent&) override { dragPoint = -1; lastPaintX = -1.0f; }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (proc.lfoSettings (idx).shape != psy::lfo::Custom) return;
        auto c = proc.getLfoCurve (idx);
        const int h = hitPoint (e.position);
        if (h >= 0 && c.n > 1) { c.remove (h); proc.setLfoCurve (idx, c); dragPoint = hoverPoint = -1; repaint(); }
    }

private:
    FractalKeysProcessor& proc;
    int idx;
    int dragPoint = -1, hoverPoint = -1;
    float lastPaintX = -1.0f;

    juce::Point<float> toValue (juce::Point<float> p) const
    {
        auto in = inner();
        return { juce::jlimit (0.0f, 0.999f, (p.x - in.getX()) / in.getWidth()), juce::jlimit (0.0f, 1.0f, (in.getBottom() - p.y) / in.getHeight()) };
    }
    int hitPoint (juce::Point<float> p) const
    {
        if (proc.lfoSettings (idx).shape != psy::lfo::Custom) return -1;
        const auto c = proc.getLfoCurve (idx);
        auto in = inner();
        int best = -1; float bd = 9.0f;
        for (int k = 0; k < c.n; ++k)
        {
            const float d = p.getDistanceFrom ({ in.getX() + in.getWidth() * c.x[(size_t) k], yOf (c.y[(size_t) k]) });
            if (d < bd) { bd = d; best = k; }
        }
        return best;
    }
    void paintAt (juce::Point<float> p)
    {
        // Stift: Raster 1/32, Punkte im Bereich ersetzen
        auto c = proc.getLfoCurve (idx);
        const auto v = toValue (p);
        const float gx = std::floor (v.x * 32.0f) / 32.0f;
        if (std::abs (gx - lastPaintX) < 1e-4f && false) return;
        lastPaintX = gx;
        for (int k = c.n - 1; k >= 0; --k) if (std::abs (c.x[(size_t) k] - gx) < 1.0f / 64.0f && c.n > 1) c.remove (k);
        if (c.add (gx, v.y, psy::lfo::Step) < 0) return;
        proc.setLfoCurve (idx, c);
        repaint();
    }
    void pointMenu (int k)
    {
        juce::PopupMenu m;
        m.addItem (1, juce::String::fromUTF8 ("Punkt löschen"), proc.getLfoCurve (idx).n > 1);
        m.addSeparator();
        m.addSectionHeader (juce::String::fromUTF8 ("Verlauf zum nächsten Punkt"));
        const int cur = proc.getLfoCurve (idx).interp[(size_t) k];
        m.addItem (10, "Linear", true, cur == psy::lfo::Linear);
        m.addItem (11, "Weich (Smooth)", true, cur == psy::lfo::Smooth);
        m.addItem (12, "Stufe (halten)", true, cur == psy::lfo::Step);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [this, k] (int r)
        {
            auto c = proc.getLfoCurve (idx);
            if (k >= c.n) return;
            if (r == 1) c.remove (k);
            else if (r >= 10) c.interp[(size_t) k] = (uint8_t) (r - 10);
            else return;
            proc.setLfoCurve (idx, c);
            repaint();
        });
    }
    void convertToCustom()
    {
        // aktuelle Form als 16 Punkte übernehmen und als eigene Kurve weiterbearbeiten
        const auto s = proc.lfoSettings (idx);
        const auto c0 = proc.getLfoCurve (idx);
        float v[16];
        for (int k = 0; k < 16; ++k)
        {
            const float w = psy::lfo::Engine::isRandom (s.shape) ? (k % 2 == 0 ? 0.8f : -0.4f) : psy::lfo::Engine::shapeAt (s.shape, k / 16.0, c0, s.width);
            v[k] = (w + 1.0f) * 0.5f;
        }
        proc.setLfoCurve (idx, psy::lfo::Curve::fromGrid (v, 16));
        if (auto* prm = proc.apvts.getParameter ("lfo" + juce::String (idx + 1) + "Shape"))
            prm->setValueNotifyingHost (prm->convertTo0to1 ((float) psy::lfo::Custom));
        if (onInfo) onInfo (juce::String::fromUTF8 ("Form als eigene Kurve übernommen – Punkte ziehen, Klick = neuer Punkt."));
        repaint();
    }
};

// Liste aller Regler zum Auswählen eines Modulationsziels (mit Suche)
class ParamPicker : public juce::Component, private juce::ListBoxModel
{
public:
    std::function<void (const juce::String&)> onPick;
    explicit ParamPicker (FractalKeysProcessor& p) : proc (p)
    {
        for (auto* prm : proc.getParameters())
            if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm))
            {
                const auto id = rp->getParameterID();
                if (id.length() > 1 && id[0] == 'm' && juce::CharacterFunctions::isDigit (id[1])) continue;   // Matrix selbst
                all.push_back ({ rp->getName (60), id });
            }
        std::sort (all.begin(), all.end(), [] (const auto& a, const auto& b) { return a.first.compareNatural (b.first) < 0; });
        search.setTextToShowWhenEmpty (juce::String::fromUTF8 ("Ziel suchen … (z. B. Chaos, Gate, LFO 2)"), Design::C::textDim);
        search.onTextChange = [this] { filter(); };
        search.onReturnKey = [this] { if (! shown.empty()) pick (0); };
        list.setModel (this);
        list.setRowHeight (22);
        list.setColour (juce::ListBox::backgroundColourId, Design::C::surface);
        addAndMakeVisible (search);
        addAndMakeVisible (list);
        filter();
        setSize (360, 380);
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced (6);
        search.setBounds (r.removeFromTop (28));
        r.removeFromTop (6);
        list.setBounds (r);
    }
    void visibilityChanged() override { if (isShowing()) search.grabKeyboardFocus(); }
private:
    FractalKeysProcessor& proc;
    juce::TextEditor search;
    juce::ListBox list;
    std::vector<std::pair<juce::String, juce::String>> all, shown;
    void filter()
    {
        shown.clear();
        const auto words = juce::StringArray::fromTokens (search.getText().toLowerCase(), " ", "");
        for (auto& p : all)
        {
            const auto t = (p.first + " " + p.second).toLowerCase();
            bool ok = true;
            for (auto& w : words) if (w.isNotEmpty() && ! t.contains (w)) { ok = false; break; }
            if (ok) shown.push_back (p);
        }
        list.updateContent();
        list.repaint();
    }
    void pick (int row) { if (row >= 0 && row < (int) shown.size() && onPick) onPick (shown[(size_t) row].second); }
    int getNumRows() override { return (int) shown.size(); }
    void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool sel) override
    {
        if (row < 0 || row >= (int) shown.size()) return;
        if (sel) { g.setColour (juce::Colour (0xff5b8cff).withAlpha (0.35f)); g.fillRect (0, 0, w, h); }
        g.setColour (Design::C::text);
        g.setFont (juce::FontOptions (12.5f));
        g.drawText (shown[(size_t) row].first, 8, 0, w - 16, h, juce::Justification::centredLeft);
    }
    void listBoxItemClicked (int row, const juce::MouseEvent&) override { pick (row); }
    void returnKeyPressed (int row) override { pick (row); }
};

// Eine Zeile der Modulations-Matrix (Serum-Stil): Quelle · Ziel · Stärke (±) · Kurve · Bypass · Springen · Entfernen
class MatrixRow : public juce::Component
{
public:
    std::function<void (int slot)> onPickParam, onJumpParam;
    std::function<void (int lfo)> onJumpLfo;
    std::function<void (const juce::String&)> onInfo;
    MatrixRow (FractalKeysProcessor& p, int index) : proc (p), idx (index)
    {
        const juce::String pre = "m" + juce::String (index + 1);
        src.addItemList (proc.apvts.getParameter (pre + "Src")->getAllValueStrings(), 1);
        srcAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, pre + "Src", src);
        src.onChange = [this] { checkFeedback(); repaint(); };
        // Phase 13: Skalierungsquelle – die Stärke folgt einem zweiten LFO (Aus = wie bisher)
        scl.addItemList (proc.apvts.getParameter (pre + "Scl")->getAllValueStrings(), 1);
        sclAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, pre + "Scl", scl);
        scl.setTooltip (juce::String::fromUTF8 ("Skalierung: die Stärke dieser Verbindung folgt einem zweiten LFO (0 bis 100 %). Aus = feste Stärke wie bisher."));
        cc.setSliderStyle (juce::Slider::IncDecButtons);
        cc.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 36, 22);
        ccAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, pre + "CC", cc);
        amt.setSliderStyle (juce::Slider::LinearBar);
        amtAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, pre + "Amt", amt);
        amt.textFromValueFunction = [] (double v) { return (v > 0 ? "+" : "") + juce::String (juce::roundToInt (v * 100)) + " %"; };
        amt.valueFromTextFunction = [] (const juce::String& t) { return t.retainCharacters ("-0123456789").getDoubleValue() / 100.0; };
        amt.updateText();
        amt.setDoubleClickReturnValue (true, 0.0);
        crv.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        crv.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        crvAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, pre + "Crv", crv);
        crv.setDoubleClickReturnValue (true, 0.0);
        crv.setTooltip (juce::String::fromUTF8 ("Kurve: links = schnell, Mitte = linear, rechts = langsam (Doppelklick = linear)"));
        byp.invert = true;
        bypAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, pre + "Byp", byp);
        byp.setTooltip (juce::String::fromUTF8 ("Bypass: Verbindung kurz aus, bleibt gespeichert"));
        byp.onClick = [this] { repaint(); };
        tgt.onClick = [this] { targetMenu(); };
        tgt.setTooltip (juce::String::fromUTF8 ("Ziel wählen"));
        jump.setTooltip (juce::String::fromUTF8 ("Zum Regler springen"));
        jump.onClick = [this] { if (onJumpParam) onJumpParam (idx); };
        lfoBtn.setTooltip (juce::String::fromUTF8 ("Zum LFO springen"));
        lfoBtn.onClick = [this] { const int s = proc.param (("m" + juce::String (idx + 1) + "Src").toRawUTF8()); if (s > 0 && onJumpLfo) onJumpLfo (s - 1); };
        del.setTooltip (juce::String::fromUTF8 ("Verbindung entfernen"));
        del.onClick = [this] { proc.removeSlot (idx); if (onInfo) onInfo (juce::String::fromUTF8 ("Verbindung entfernt.")); repaint(); };
        // Polarität dieser Zuweisung (wie Serum): Klick = Wie LFO -> Bipolar -> Unipolar
        pol.setTooltip (juce::String::fromUTF8 ("Polarität: BI = −100 … +100 % um den Reglerwert, UNI = 0 … +100 % (nur eine Richtung). "
                                                "Klick schaltet um: Wie LFO → Bipolar → Unipolar. Am Regler: Shift + Alt (Mac: Shift + Option) + Klick."));
        pol.onClick = [this]
        {
            const int cur = proc.param (("m" + juce::String (idx + 1) + "Pol").toRawUTF8());
            proc.setSlotPolarity (idx, (cur + 1) % 3);
            if (onInfo) onInfo (proc.slotIsBipolar (idx) ? juce::String::fromUTF8 ("Bipolar: −100 … +100 %") : juce::String::fromUTF8 ("Unipolar: 0 … +100 %"));
            repaint();
        };
        // Stärke-Balken zeichnet die Zeile selbst (von der Mitte aus, bipolar/unipolar sichtbar)
        amt.setColour (juce::Slider::backgroundColourId, juce::Colours::transparentBlack);
        amt.setColour (juce::Slider::trackColourId, juce::Colours::transparentBlack);
        for (auto* c : std::initializer_list<juce::Component*> { &src, &tgt, &cc, &amt, &crv, &byp, &jump, &lfoBtn, &del, &pol, &scl }) addAndMakeVisible (c);
    }
    bool active() const { return proc.param (("m" + juce::String (idx + 1) + "Src").toRawUTF8()) > 0; }
    juce::String describe() const
    {
        const int s = proc.param (("m" + juce::String (idx + 1) + "Src").toRawUTF8());
        return (s > 0 ? proc.lfoName (s - 1) : juce::String ("Aus")) + " " + targetText();
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced (0, 2);
        r.removeFromLeft (26);
        src.setBounds (r.removeFromLeft (92));
        r.removeFromLeft (4);
        tgt.setBounds (r.removeFromLeft (210));
        r.removeFromLeft (4);
        const bool isCC = tgtIndex() == 0;
        cc.setVisible (isCC);
        if (isCC) cc.setBounds (r.removeFromLeft (84)); else r.removeFromLeft (84);
        r.removeFromLeft (4);
        // D3 (Entscheidung 8.12.): Spalten Quelle · Ziel · Stärke · Polarität · Kurve · Skalierung · An/Aus · Löschen
        // (Sprung zum Ziel und LFO öffnen stehen als Hilfstasten vor dem Löschen)
        del.setBounds (r.removeFromRight (26));
        r.removeFromRight (2);
        lfoBtn.setBounds (r.removeFromRight (40));
        r.removeFromRight (2);
        jump.setBounds (r.removeFromRight (58));
        r.removeFromRight (6);
        byp.setBounds (r.removeFromRight (26));
        r.removeFromRight (6);
        scl.setBounds (r.removeFromRight (78));   // Phase 13
        r.removeFromRight (6);
        crv.setBounds (r.removeFromRight (26));
        r.removeFromRight (6);
        pol.setBounds (r.removeFromRight (40).reduced (0, 2));
        r.removeFromRight (6);
        meter = r.removeFromRight (54);
        r.removeFromRight (6);
        amt.setBounds (r);
    }
    void paint (juce::Graphics& g) override
    {
        const juce::String pre = "m" + juce::String (idx + 1);
        const int s = proc.param ((pre + "Src").toRawUTF8());
        const bool bypassed = proc.flag ((pre + "Byp").toRawUTF8());
        const auto col = s > 0 ? lfoColour (s - 1) : Design::C::borderStrong;
        g.setColour (Design::C::surface.withAlpha (s > 0 ? 0.9f : 0.5f));
        g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (0.0f, 1.0f), 5.0f);
        g.setColour (col.withAlpha (bypassed ? 0.35f : 1.0f));
        g.fillRoundedRectangle (2.0f, 4.0f, 4.0f, (float) getHeight() - 8.0f, 2.0f);
        g.setColour (ArpLook::dimC);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText (juce::String (idx + 1), 6, 0, 18, getHeight(), juce::Justification::centred);
        tgt.setButtonText (targetText());
        {
            // Stärke: Balken von der Mitte (0 %) aus; bipolar zusätzlich der Spiegel (± Bereich)
            const bool bi = proc.slotIsBipolar (idx);
            const int pv = proc.param ((pre + "Pol").toRawUTF8());
            pol.setButtonText (bi ? "BI" : "UNI");
            pol.setColour (juce::TextButton::buttonColourId, pv == 0 ? Design::C::raised : (bi ? juce::Colour (0xff23406e) : juce::Colour (0xff5a3d14)));
            pol.setColour (juce::TextButton::textColourOffId, pv == 0 ? ArpLook::dimC : ArpLook::textC);
            const auto ab = amt.getBounds().toFloat().reduced (0.0f, 3.0f);
            const float a = (float) amt.getValue();
            const float cx = ab.getCentreX(), hw = ab.getWidth() * 0.5f;
            g.setColour (ArpLook::space0.withAlpha (0.7f));
            g.fillRoundedRectangle (ab, 3.0f);
            if (bi)
            {
                g.setColour (col.withAlpha (bypassed ? 0.08f : 0.2f));
                g.fillRect (juce::Rectangle<float> (cx - hw * std::abs (a), ab.getY(), hw * 2.0f * std::abs (a), ab.getHeight()));
            }
            g.setColour (col.withAlpha (bypassed ? 0.15f : 0.6f));
            g.fillRect (juce::Rectangle<float> (std::min (cx, cx + hw * a), ab.getY(), hw * std::abs (a), ab.getHeight()));
            g.setColour (juce::Colours::white.withAlpha (0.35f));
            g.drawVerticalLine ((int) cx, ab.getY(), ab.getBottom());
            // Richtung
            if (std::abs (a) > 0.02f)
            {
                g.setColour (juce::Colours::white.withAlpha (0.7f));
                const float tx = cx + hw * a;
                juce::Path tri;
                tri.addTriangle (tx, ab.getCentreY() - 4.0f, tx, ab.getCentreY() + 4.0f, tx + (a > 0 ? 5.0f : -5.0f), ab.getCentreY());
                g.fillPath (tri);
            }
        }
        for (auto* c : std::initializer_list<juce::Component*> { &tgt, &cc, &amt, &crv, &jump, &lfoBtn, &scl })
            c->setAlpha (s > 0 && ! bypassed ? 1.0f : 0.45f);
        // Live-Anzeige
        auto m = meter.toFloat().reduced (0.0f, 7.0f);
        g.setColour (ArpLook::space0);
        g.fillRoundedRectangle (m, 3.0f);
        const float v = proc.slotValUi[(size_t) idx].load();
        const float cx = m.getCentreX();
        juce::Rectangle<float> bar (std::min (cx, cx + m.getWidth() * 0.5f * v), m.getY(), std::abs (m.getWidth() * 0.5f * v), m.getHeight());
        g.setColour (col);
        g.fillRoundedRectangle (bar, 3.0f);
        g.setColour (juce::Colours::white.withAlpha (0.3f));
        g.drawVerticalLine ((int) cx, m.getY(), m.getBottom());
        if (bypassed)
        {
            g.setColour (juce::Colour (0xffffc857));
            g.setFont (juce::FontOptions (9.0f, juce::Font::bold));
            g.drawText ("BYPASS", meter, juce::Justification::centred);
        }
    }
private:
    FractalKeysProcessor& proc;
    int idx;
    fk::StepComboBox src;
    fk::StepComboBox scl;   // Phase 13: Skalierungsquelle
    juce::TextButton tgt, jump { "Regler" }, lfoBtn { "LFO" }, del { "X" }, pol { "BI" };
    juce::Slider cc, amt, crv;
    PowerToggle byp;
    juce::Rectangle<int> meter;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> srcAtt, sclAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> ccAtt, amtAtt, crvAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypAtt;
    int tgtIndex() const { return proc.param (("m" + juce::String (idx + 1) + "Tgt").toRawUTF8()); }
    juce::String targetText() const
    {
        const int t = tgtIndex();
        if (t == 6) return proc.modParamName (idx);
        return juce::String::fromUTF8 (psy::lfo::targetNames()[(size_t) juce::jlimit (0, 5, t)]);
    }
    void checkFeedback()
    {
        const int s = proc.param (("m" + juce::String (idx + 1) + "Src").toRawUTF8());
        if (s > 0 && tgtIndex() == 6 && proc.wouldFeedback (s - 1, proc.slotParamId (idx), idx))
        {
            proc.setSlotSource (idx, -1);
            if (onInfo) onInfo (juce::String::fromUTF8 ("Nicht möglich: das wäre eine Rückkopplung (ein LFO würde sich über Umwege selbst steuern)."));
        }
    }
    void targetMenu()
    {
        juce::PopupMenu m;
        const auto& names = psy::lfo::targetNames();
        for (int i = 0; i < 6; ++i) m.addItem (i + 1, juce::String::fromUTF8 (names[(size_t) i]), true, tgtIndex() == i);
        m.addSeparator();
        m.addItem (100, juce::String::fromUTF8 ("Plugin-Regler wählen …"), true, tgtIndex() == 6);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&tgt), [this] (int r)
        {
            if (r >= 1 && r <= 6)
            {
                if (auto* prm = proc.apvts.getParameter ("m" + juce::String (idx + 1) + "Tgt")) prm->setValueNotifyingHost (prm->convertTo0to1 ((float) (r - 1)));
                resized(); repaint();
            }
            else if (r == 100 && onPickParam) onPickParam (idx);
        });
    }
};

// LFO in der Liste links: Farbe, Name (Doppelklick = umbenennen), an/aus, Live-Wert
class LfoListRow : public juce::Component, public juce::SettableTooltipClient
{
public:
    std::function<void()> onSelect;
    bool selected = false;
    LfoListRow (FractalKeysProcessor& p, int index) : proc (p), idx (index)
    {
        name.setEditable (false, true, false);
        name.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        name.setColour (juce::Label::textColourId, Design::C::text);
        name.onTextChange = [this] { proc.setLfoName (idx, name.getText()); name.setText (proc.lfoName (idx), juce::dontSendNotification); };
        name.setInterceptsMouseClicks (false, false);
        power.colour = lfoColour (index);
        powerAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "lfo" + juce::String (index + 1) + "On", power);
        power.setTooltip (juce::String::fromUTF8 ("LFO an/aus"));
        addAndMakeVisible (name);
        addAndMakeVisible (power);
        setTooltip (juce::String::fromUTF8 ("Anklicken = auswählen · Doppelklick = umbenennen"));
    }
    void refresh() { if (! name.isBeingEdited()) name.setText (proc.lfoName (idx), juce::dontSendNotification); repaint(); }
    void resized() override
    {
        auto r = getLocalBounds().reduced (6, 4);
        r.removeFromLeft (8);
        power.setBounds (r.removeFromRight (24));
        r.removeFromRight (16);
        name.setBounds (r);
    }
    void paint (juce::Graphics& g) override
    {
        const auto col = lfoColour (idx);
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (selected ? col.withAlpha (0.22f) : Design::C::surface);
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (selected ? col : col.withAlpha (0.35f));
        g.drawRoundedRectangle (r, 6.0f, selected ? 1.6f : 1.0f);
        g.fillRoundedRectangle (r.getX() + 3.0f, r.getY() + 5.0f, 4.0f, r.getHeight() - 10.0f, 2.0f);
        auto m = getLocalBounds().toFloat().reduced (6.0f, 8.0f).removeFromRight (40.0f).removeFromLeft (8.0f);
        g.setColour (juce::Colours::black.withAlpha (0.4f));
        g.fillRoundedRectangle (m, 2.0f);
        const float v = proc.lfoValUi[(size_t) idx].load();
        g.setColour (col);
        const float h = m.getHeight() * 0.5f * std::abs (v);
        g.fillRect (m.getX(), v >= 0 ? m.getCentreY() - h : m.getCentreY(), m.getWidth(), h);
        // Anzahl Ziele + Polarität (UNI-Schalter des LFO) als kleine Marke
        int n = 0;
        for (int j = 0; j < psy::lfo::numSlots; ++j)
            if (proc.param (("m" + juce::String (j + 1) + "Src").toRawUTF8()) == idx + 1) ++n;
        const bool uni = proc.flag (("lfo" + juce::String (idx + 1) + "Uni").toRawUTF8());
        g.setFont (juce::FontOptions (9.0f, juce::Font::bold));
        g.setColour (col.withAlpha (0.85f));
        auto tag = getLocalBounds().toFloat().reduced (6.0f, 4.0f).removeFromRight (78.0f).removeFromLeft (36.0f);
        g.drawText ((uni ? juce::String ("UNI") : juce::String ("BI")) + (n > 0 ? " " + juce::String (n) : juce::String()), tag, juce::Justification::centredRight);
    }
    void mouseDown (const juce::MouseEvent&) override { if (onSelect) onSelect(); }
    void mouseDoubleClick (const juce::MouseEvent&) override { name.showEditor(); }
private:
    FractalKeysProcessor& proc;
    int idx;
    juce::Label name;
    PowerToggle power;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> powerAtt;
};

// ============================================================================
//  GENERATOREN – Übersicht: jede Spur zeigt die echten Noten des Generators (4 Takte), Playhead, Auswahl gelb
// ============================================================================
class GenRollView : public juce::Component
{
public:
    explicit GenRollView (FractalKeysProcessor& p) : proc (p) {}
    std::function<void (int)> onSelect;
    int selected = 0;
    int only = -1;   // >= 0: nur dieser Generator, groß (Detailansicht)

    void mouseDown (const juce::MouseEvent& e) override
    {
        const int lane = juce::jlimit (0, FractalKeysProcessor::kNumGen - 1, (int) (e.position.y / ((float) getHeight() / (float) FractalKeysProcessor::kNumGen)));
        if (onSelect) onSelect (lane);
    }

    void paint (juce::Graphics& g) override
    {
        using namespace ArpLook;
        const auto full = getLocalBounds().toFloat();
        g.setColour (space0);
        g.fillRoundedRectangle (full, 6.0f);
        // Daten: live (während gespielt wird) oder Vorschau aus den aktuellen Einstellungen
        auto gv = proc.getGenView();
        const int hash = proc.generatorUiHash();
        if (gv.events.empty() || proc.gPlayPos.load() < 0.0)
        {
            if (hash != cachedHash) { cached = proc.renderGenerators (60 + proc.currentKey().root + (proc.baseOctave() - 3) * 12, 0); cachedHash = hash; }
            gv.events = cached;
        }
        static const juce::Colour laneCol[] = { juce::Colour (0xff4fe3c1), juce::Colour (0xffb9a8ff), juce::Colour (0xffffc857), Design::C::accent };
        const int L = only >= 0 ? 1 : FractalKeysProcessor::kNumGen;
        const float lh = full.getHeight() / (float) L;
        const double cycle = 16.0;
        for (int b = 0; b <= 16; ++b)
        {
            const float x = full.getX() + (float) (b / cycle) * full.getWidth();
            g.setColour (b % 4 == 0 ? juce::Colour (0x33ffffff) : juce::Colour (0x12ffffff));
            g.drawVerticalLine ((int) x, full.getY(), full.getBottom());
        }
        for (int k = 0; k < FractalKeysProcessor::kNumGen && k < (int) gv.events.size(); ++k)
        {
            if (only >= 0 && k != only) continue;
            const int laneIdx = only >= 0 ? 0 : k;
            auto lane = juce::Rectangle<float> (full.getX(), full.getY() + lh * (float) laneIdx, full.getWidth(), lh).reduced (2.0f, 2.0f);
            const juce::String p = "g" + juce::String (k + 1);
            const bool on = proc.flag ((p + "On").toRawUTF8());
            if (only < 0 && k == selected) { g.setColour (juce::Colour (0xffffd23f).withAlpha (0.10f)); g.fillRoundedRectangle (lane, 4.0f); g.setColour (juce::Colour (0xffffd23f)); g.drawRoundedRectangle (lane, 4.0f, 1.2f); }
            else { g.setColour (juce::Colour (0x18ffffff)); g.drawRoundedRectangle (lane, 4.0f, 0.8f); }
            const auto& ev = gv.events[(size_t) k];
            int lo = 127, hi = 0;
            for (auto& e : ev) for (int x : e.notes) { lo = std::min (lo, x); hi = std::max (hi, x); }
            if (lo > hi) { lo = 60; hi = 72; }
            const float rowH = (lane.getHeight() - 4.0f) / (float) std::max (6, hi - lo + 1);
            const auto col = laneCol[k % 4].withAlpha (on ? 1.0f : 0.25f);
            if (only >= 0)
            {
                // Abschnitte der Reise als Hintergrund-Beschriftung + Tonnamen-Raster
                for (int x = lo; x <= hi; ++x)
                    if (psy::posMod (x - proc.currentKey().root, 12) == 0)
                    {
                        const float ny = lane.getBottom() - 2.0f - (float) (x - lo + 1) * ((lane.getHeight() - 4.0f) / (float) std::max (6, hi - lo + 1));
                        g.setColour (juce::Colour (0x22ffc857));
                        g.fillRect (lane.getX(), ny, lane.getWidth(), std::max (1.0f, (lane.getHeight() - 4.0f) / (float) std::max (6, hi - lo + 1)));
                    }
            }
            for (auto& e : ev)
                for (int x : e.notes)
                {
                    const float nx = lane.getX() + (float) (e.start / cycle) * lane.getWidth();
                    const float nw = std::max (2.0f, (float) (e.length / cycle) * lane.getWidth());
                    const float ny = lane.getBottom() - 2.0f - (float) (x - lo + 1) * rowH;
                    g.setColour (col);
                    g.fillRoundedRectangle (nx, ny, std::min (nw, lane.getRight() - nx), std::max (2.0f, rowH - 0.5f), 1.5f);
                }
            g.setColour (textC.withAlpha (on ? 0.85f : 0.4f));
            g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
            const auto s = proc.generatorSlot (k);
            g.drawText ("G" + juce::String (k + 1) + "  " + juce::String::fromUTF8 (psy::gen::typeNames()[(size_t) juce::jlimit (0, psy::gen::NumTypes - 1, s.type)])
                        + "  ·  " + psy::gen::outputNames()[(size_t) juce::jlimit (0, 3, s.output)] + "  ·  " + juce::String ((int) ev.size()) + " Ereignisse",
                        lane.reduced (6.0f, 2.0f).removeFromTop (14.0f), juce::Justification::centredLeft);
        }
        const double pos = proc.gPlayPos.load();
        if (pos >= 0.0)
        {
            const float x = full.getX() + (float) (pos / cycle) * full.getWidth();
            g.setColour (juce::Colours::white.withAlpha (0.8f));
            g.drawVerticalLine ((int) x, full.getY(), full.getBottom());
        }
    }

private:
    FractalKeysProcessor& proc;
    std::vector<std::vector<psy::gen::Event>> cached;
    int cachedHash = 0;
};
