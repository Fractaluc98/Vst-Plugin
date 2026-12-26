#pragma once
// 26.12.2026: Werkzeuge der GENERATOR-Seite
//   MiniKeys   – kleine Klaviatur: zeigt, welche Töne FractalKeys gerade spielt
//   MemoryBox  – Live-Memory: die letzten Takte des Gespielten als MIDI-Clip herausziehen
//   CubeView   – Zauberwürfel (Kern: core/Cube.h): Seiten anklicken = drehen, das Pattern dreht sich mit
#include "PluginProcessor.h"
#include "Design.h"

class MiniKeys : public juce::Component, private juce::Timer
{
public:
    explicit MiniKeys (FractalKeysProcessor& p) : proc (p) { setInterceptsMouseClicks (false, false); startTimerHz (30); }
    void paint (juce::Graphics& g) override
    {
        using namespace Design;
        auto r = getLocalBounds().toFloat();
        g.setColour (C::bg.darker (0.3f)); g.fillRoundedRectangle (r, 4.0f);
        r = r.reduced (2.0f);
        const int lo = 24, hi = 96;   // C1 … C7
        int whites = 0;
        for (int n = lo; n <= hi; ++n) if (! juce::MidiMessage::isMidiNoteBlack (n)) ++whites;
        const float ww = r.getWidth() / (float) whites;
        auto lit = [this] (int n) { return (shown[(size_t) (n >> 5)] >> (n & 31)) & 1u; };
        const auto key = proc.currentKey();
        int wi = 0;
        for (int n = lo; n <= hi; ++n)
        {
            if (juce::MidiMessage::isMidiNoteBlack (n)) continue;
            juce::Rectangle<float> k (r.getX() + (float) wi * ww, r.getY(), ww - 1.0f, r.getHeight());
            const bool on = lit (n) != 0;
            const bool inScale = key.degreeToNote (key.nearestDegree (n)) == n;
            g.setColour (on ? C::accent : inScale ? juce::Colour (0xffe9edf2) : juce::Colour (0xff8d95a1));
            g.fillRoundedRectangle (k, 1.5f);
            if (n % 12 == 0)
            {
                g.setColour (on ? C::bg : juce::Colour (0xff59606b)); g.setFont (T::font (8.0f));
                g.drawText ("C" + juce::String (n / 12 - 2), k.withTrimmedTop (k.getHeight() - 10.0f).expanded (6.0f, 0.0f), juce::Justification::centred);
            }
            ++wi;
        }
        wi = 0;
        for (int n = lo; n <= hi; ++n)
        {
            if (! juce::MidiMessage::isMidiNoteBlack (n)) { ++wi; continue; }
            juce::Rectangle<float> k (r.getX() + (float) wi * ww - ww * 0.32f, r.getY(), ww * 0.64f, r.getHeight() * 0.6f);
            const bool on = lit (n) != 0;
            g.setColour (on ? C::accent.brighter (0.2f) : juce::Colour (0xff14171c));
            g.fillRoundedRectangle (k, 1.2f);
        }
        // Töne außerhalb der gezeigten fünf Oktaven: kleiner Pfeil am Rand
        bool below = false, above = false;
        for (int n = 0; n < lo; ++n) below = below || lit (n) != 0;
        for (int n = hi + 1; n < 128; ++n) above = above || lit (n) != 0;
        g.setColour (C::play);
        if (below) { juce::Path a; a.addTriangle (r.getX() + 1.0f, r.getCentreY(), r.getX() + 7.0f, r.getCentreY() - 5.0f, r.getX() + 7.0f, r.getCentreY() + 5.0f); g.fillPath (a); }
        if (above) { juce::Path a; a.addTriangle (r.getRight() - 1.0f, r.getCentreY(), r.getRight() - 7.0f, r.getCentreY() - 5.0f, r.getRight() - 7.0f, r.getCentreY() + 5.0f); g.fillPath (a); }
    }
private:
    void timerCallback() override
    {
        if (! isShowing()) return;
        std::array<uint32_t, 4> now {};
        for (size_t i = 0; i < 4; ++i) now[i] = proc.uiNotes[i].load (std::memory_order_relaxed);
        const auto k = proc.currentKey();
        const int kh = k.root * 64 + k.scale;
        if (now != shown || kh != keyHash) { shown = now; keyHash = kh; repaint(); }
    }
    FractalKeysProcessor& proc;
    std::array<uint32_t, 4> shown {};
    int keyHash = -1;
};

class MemoryBox : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    std::function<void (const juce::String&)> onInfo;
    explicit MemoryBox (FractalKeysProcessor& p) : proc (p) { startTimerHz (4); }
    void paint (juce::Graphics& g) override
    {
        using namespace Design;
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        const bool has = count > 0;
        g.setColour (isMouseOver() && has ? C::play.withAlpha (0.20f) : C::raised);
        g.fillRoundedRectangle (r, 6.0f);
        juce::Path border; border.addRoundedRectangle (r, 6.0f);
        const float dash[] = { 5.0f, 4.0f };
        juce::Path dashed; juce::PathStrokeType (1.4f).createDashedStroke (dashed, border, dash, 2);
        g.setColour (C::play.withAlpha (has ? 0.95f : 0.35f)); g.fillPath (dashed);
        g.setColour (has ? C::text : C::textMute); g.setFont (T::font (11.5f, true));
        g.drawFittedText (has ? juce::String::fromUTF8 ("MEMORY ziehen → DAW  ·  ") + juce::String (count) + juce::String::fromUTF8 (count == 1 ? " Note" : " Noten")
                              : juce::String::fromUTF8 ("MEMORY – spiel etwas, es wird gemerkt"),
                          getLocalBounds().reduced (6, 2), juce::Justification::centred, 1);
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragging || e.getDistanceFromDragStart() < 6) return;
        dragging = true;
        const auto f = proc.writeMemoryMidiFile();
        if (f.existsAsFile()) juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
        else if (onInfo) onInfo (juce::String::fromUTF8 ("Live-Memory ist noch leer – erst etwas spielen, dann herausziehen."));
    }
    void mouseUp (const juce::MouseEvent&) override { dragging = false; }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
private:
    void timerCallback() override
    {
        if (! isShowing()) return;
        const int n = (int) proc.memoryNotes (proc.memoryBars()).size();
        if (n != count) { count = n; repaint(); }
    }
    FractalKeysProcessor& proc;
    int count = 0;
    bool dragging = false;
};

class CubeView : public juce::Component, private juce::Timer
{
public:
    std::function<void (const juce::String&)> onInfo;
    std::function<void()> onClose;

    explicit CubeView (FractalKeysProcessor& p) : proc (p)
    {
        setOpaque (false);
        setComponentID ("cubeView");
        auto setup = [this] (juce::TextButton& b, const char* text, const char* tip, std::function<void()> fn)
        {
            b.setButtonText (juce::String::fromUTF8 (text));
            b.setTooltip (juce::String::fromUTF8 (tip));
            b.onClick = [this, fn] { fn(); refresh(); };
            addAndMakeVisible (b);
        };
        setup (leftBtn, "LINKS", "Dreht die linke Seite (nicht sichtbar). Shift-Klick = andere Richtung.", [this] { turn (psy::cube::L); });
        setup (backBtn, "HINTEN", "Dreht die hintere Seite (nicht sichtbar). Shift-Klick = andere Richtung.", [this] { turn (psy::cube::B); });
        setup (downBtn, "UNTEN", "Dreht die untere Seite: sortiert nur die zweite Hälfte des Patterns um. Shift-Klick = andere Richtung.", [this] { turn (psy::cube::D); });
        setup (scrambleBtn, "VERDREHEN", "Drei zufällige Drehungen – eine neue Variation aus deinem eigenen Material.", [this] { say (proc.cubeScramble (3)); });
        setup (undoBtn, "ZURÜCK", "Dreht die letzte Drehung zurück – Schritt für Schritt Richtung Original.", [this] { say (proc.cubeBack()); });
        setup (solveBtn, "LÖSEN", "Würfel lösen: das Pattern ist wieder dein Original.", [this] { say (proc.cubeSolve()); });
        setup (closeBtn, "×", "Würfel schließen. Das Pattern bleibt, wie es gerade ist.", [this] { if (onClose) onClose(); });
        scrambleBtn.setColour (juce::TextButton::buttonColourId, Design::C::play.withAlpha (0.28f));
        startTimerHz (8);
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced (10);
        auto top = r.removeFromTop (22);
        closeBtn.setBounds (top.removeFromRight (24));
        titleRect = top;
        auto bottom = r.removeFromBottom (26);
        const int w3 = (bottom.getWidth() - 8) / 3;
        scrambleBtn.setBounds (bottom.removeFromLeft (w3)); bottom.removeFromLeft (4);
        undoBtn.setBounds (bottom.removeFromLeft (w3)); bottom.removeFromLeft (4);
        solveBtn.setBounds (bottom);
        r.removeFromBottom (4);
        auto hidden = r.removeFromBottom (22);
        hiddenLabel = hidden.removeFromLeft (82);
        const int hw = (hidden.getWidth() - 8) / 3;
        leftBtn.setBounds (hidden.removeFromLeft (hw)); hidden.removeFromLeft (4);
        backBtn.setBounds (hidden.removeFromLeft (hw)); hidden.removeFromLeft (4);
        downBtn.setBounds (hidden);
        r.removeFromBottom (4);
        orderRect = r.removeFromBottom (34);
        r.removeFromBottom (2);
        cubeRect = r.toFloat();
    }
    void paint (juce::Graphics& g) override
    {
        using namespace Design;
        const auto full = getLocalBounds().toFloat();
        g.setColour (juce::Colours::black.withAlpha (0.45f)); g.fillRoundedRectangle (full.translated (0.0f, 3.0f), 10.0f);
        g.setColour (C::surface.brighter (0.03f)); g.fillRoundedRectangle (full.reduced (1.0f), 10.0f);
        g.setColour (C::play.withAlpha (0.8f)); g.drawRoundedRectangle (full.reduced (1.5f), 10.0f, 1.3f);
        g.setColour (C::text); g.setFont (T::font (12.0f, true).withExtraKerningFactor (0.08f));
        g.drawText (juce::String::fromUTF8 ("ZAUBERWÜRFEL"), titleRect, juce::Justification::centredLeft);
        g.setColour (C::textMute.brighter (0.2f)); g.setFont (T::font (10.5f));
        const int moves = proc.cubeMoveCount();
        g.drawText (moves == 0 ? juce::String::fromUTF8 ("gelöst = dein Original") : juce::String (moves) + juce::String::fromUTF8 (moves == 1 ? " Drehung vom Original" : " Drehungen vom Original"),
                    titleRect, juce::Justification::centredRight);

        const auto st = proc.cubeState();
        // ---- Würfel isometrisch: OBEN (y+), links VORN (z+), rechts RECHTS (x+)
        const float unit = std::min (cubeRect.getWidth() / 5.6f, cubeRect.getHeight() / 6.4f);
        const juce::Point<float> o (cubeRect.getCentreX(), cubeRect.getCentreY() + unit * 0.05f);
        auto proj = [&] (float x, float y, float z) { return juce::Point<float> (o.x + (x - z) * 0.866f * unit, o.y + (-y + (x + z) * 0.5f) * unit); };
        const juce::Colour cols[6] = { C::accent, C::textMute.brighter (0.35f), juce::Colour (0xff5be39b), C::mod, C::play, C::danger };
        quads.clear();
        for (int face : { psy::cube::U, psy::cube::F, psy::cube::R })
            for (int row = 0; row < 3; ++row)
                for (int col = 0; col < 3; ++col)
                {
                    juce::Point<float> c[4];
                    const float a0 = (float) col - 1.5f, a1 = a0 + 1.0f;
                    if (face == psy::cube::U)
                    {
                        const float z0 = (float) row - 1.5f, z1 = z0 + 1.0f;
                        c[0] = proj (a0, 1.5f, z0); c[1] = proj (a1, 1.5f, z0); c[2] = proj (a1, 1.5f, z1); c[3] = proj (a0, 1.5f, z1);
                    }
                    else if (face == psy::cube::F)
                    {
                        const float y1 = 1.5f - (float) row, y0 = y1 - 1.0f;
                        c[0] = proj (a0, y1, 1.5f); c[1] = proj (a1, y1, 1.5f); c[2] = proj (a1, y0, 1.5f); c[3] = proj (a0, y0, 1.5f);
                    }
                    else
                    {
                        const float y1 = 1.5f - (float) row, y0 = y1 - 1.0f, z1 = 1.5f - (float) col, z0 = z1 - 1.0f;
                        c[0] = proj (1.5f, y1, z1); c[1] = proj (1.5f, y1, z0); c[2] = proj (1.5f, y0, z0); c[3] = proj (1.5f, y0, z1);
                    }
                    // Aufkleber etwas kleiner als das Feld (schwarze Fugen)
                    const auto mid = (c[0] + c[1] + c[2] + c[3]) * 0.25f;
                    juce::Path q;
                    for (int i = 0; i < 4; ++i) { const auto pt = mid + (c[i] - mid) * 0.88f; if (i == 0) q.startNewSubPath (pt); else q.lineTo (pt); }
                    q.closeSubPath();
                    juce::Path cell;
                    for (int i = 0; i < 4; ++i) { if (i == 0) cell.startNewSubPath (c[i]); else cell.lineTo (c[i]); }
                    cell.closeSubPath();
                    g.setColour (juce::Colour (0xff07080a)); g.fillPath (cell);
                    int home = -1;
                    const int colour = st.sticker (face, row, col, &home);
                    const float shade = face == psy::cube::U ? 1.0f : face == psy::cube::F ? 0.82f : 0.66f;
                    const bool over = hoverFace == face;
                    auto cc = (colour >= 0 ? cols[colour] : C::track).withMultipliedBrightness (shade * (over ? 1.12f : 1.0f));
                    g.setColour (cc); g.fillPath (q.createPathWithRoundedCorners (unit * 0.10f));
                    if (home >= 0)
                    {
                        g.setColour (juce::Colours::black.withAlpha (0.75f)); g.setFont (T::font (std::max (9.0f, unit * 0.34f), true));
                        g.drawText (juce::String (home + 1), juce::Rectangle<float> (unit * 0.8f, unit * 0.5f).withCentre (mid), juce::Justification::centred);
                    }
                    quads.push_back ({ cell, face });
                }
        // Seitennamen
        g.setFont (T::font (9.5f, true).withExtraKerningFactor (0.08f));
        g.setColour (C::textDim);
        g.drawText (juce::String::fromUTF8 ("OBEN"), juce::Rectangle<float> (80.0f, 12.0f).withCentre (proj (0.0f, 1.5f, 0.0f).translated (0.0f, -unit * 2.05f)), juce::Justification::centred);
        g.drawText (juce::String::fromUTF8 ("VORN"), juce::Rectangle<float> (80.0f, 12.0f).withCentre (proj (-0.2f, -1.5f, 1.5f).translated (-unit * 0.5f, unit * 0.62f)), juce::Justification::centred);
        g.drawText (juce::String::fromUTF8 ("RECHTS"), juce::Rectangle<float> (80.0f, 12.0f).withCentre (proj (1.5f, -1.5f, -0.2f).translated (unit * 0.5f, unit * 0.62f)), juce::Justification::centred);

        // ---- Reihenfolge der acht Blöcke (so wird jetzt gespielt)
        std::array<int, 8> src {}, tw {};
        st.corners (src, tw);
        auto ob = orderRect;
        g.setColour (C::textMute.brighter (0.2f)); g.setFont (T::font (9.5f));
        g.drawText (juce::String::fromUTF8 ("so wird gespielt (Block · ↑ = Terz, ↑↑ = Quinte höher):"), ob.removeFromTop (13), juce::Justification::centredLeft);
        const float bw = (float) ob.getWidth() / 8.0f;
        for (int i = 0; i < 8; ++i)
        {
            auto br = juce::Rectangle<float> ((float) ob.getX() + (float) i * bw + (i >= 4 ? 3.0f : 0.0f), (float) ob.getY() + 1.0f, bw - 4.0f, (float) ob.getHeight() - 2.0f);
            const bool moved = src[(size_t) i] != i || tw[(size_t) i] != 0;
            g.setColour (moved ? C::play.withAlpha (0.25f) : C::raised); g.fillRoundedRectangle (br, 3.0f);
            g.setColour (moved ? C::play : C::borderStrong); g.drawRoundedRectangle (br.reduced (0.5f), 3.0f, 1.0f);
            g.setColour (C::text); g.setFont (T::font (11.0f, true));
            g.drawText (juce::String (src[(size_t) i] + 1) + (tw[(size_t) i] == 1 ? juce::String::fromUTF8 ("↑") : tw[(size_t) i] == 2 ? juce::String::fromUTF8 ("↑↑") : juce::String()), br, juce::Justification::centred);
        }
        g.setColour (C::textMute.brighter (0.2f)); g.setFont (T::font (10.0f));
        g.drawText (juce::String::fromUTF8 ("verdeckt:"), hiddenLabel, juce::Justification::centredLeft);
    }
    void mouseMove (const juce::MouseEvent& e) override
    {
        const int f = faceAt (e.position);
        if (f != hoverFace) { hoverFace = f; repaint(); }
    }
    void mouseExit (const juce::MouseEvent&) override { if (hoverFace >= 0) { hoverFace = -1; repaint(); } }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const int f = faceAt (e.position);
        if (f < 0) return;
        const bool ccw = e.mods.isPopupMenu() || e.mods.isShiftDown() || e.mods.isAltDown();
        say (proc.cubeTurn (f * 2 + (ccw ? 1 : 0)));
        refresh();
    }
    void refresh() { lastMoves = -1; repaint(); }
    // für Tests und Screenshots
    juce::Rectangle<float> cubeArea() const { return cubeRect; }

private:
    void turn (int face) { say (proc.cubeTurn (face * 2 + (juce::ModifierKeys::getCurrentModifiers().isShiftDown() ? 1 : 0))); }
    void say (const juce::String& t) { if (onInfo) onInfo (t); }
    int faceAt (juce::Point<float> p) const { for (auto& q : quads) if (q.path.contains (p)) return q.face; return -1; }
    void timerCallback() override
    {
        if (! isShowing()) return;
        const int m = proc.cubeMoveCount() * 1000 + (int) (proc.patternVersion.load() & 0xff);
        if (m != lastMoves) { lastMoves = m; repaint(); }
    }
    struct Quad { juce::Path path; int face; };
    FractalKeysProcessor& proc;
    juce::TextButton leftBtn, backBtn, downBtn, scrambleBtn, undoBtn, solveBtn, closeBtn;
    juce::Rectangle<int> titleRect, orderRect, hiddenLabel;
    juce::Rectangle<float> cubeRect;
    std::vector<Quad> quads;
    int hoverFace = -1, lastMoves = -1;
};
