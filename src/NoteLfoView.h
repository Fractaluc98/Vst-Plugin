#pragma once
// 26.12.2026 (2): NOTEN-LFO – das Feld neben dem Kreis im GENERATOR (Kern: core/NoteLfo.h).
// Eine Form wie in einem LFO einzeichnen: unten = tiefster Ton, oben = höchster Ton der Skala. Der Rhythmus kommt
// wie bisher von Würfel, Blöcken und Kreis; die Form gibt jeder Note ihre Tonhöhe.
//   STIFT  – frei mit der Maus malen
//   PUNKTE – wie in der eigenen Kurve der LFOs: Klick = Punkt setzen, ziehen = verschieben (Shift = Raster),
//            Doppelklick oder Rechtsklick auf einen Punkt = löschen
// Unten: fertige LFO-Formen, Runden pro Pattern (1×/2×/4×/8×), Übergang (Linie/Weich/Stufen).
// Jede Bewegung schreibt sofort ins Pattern (ein Rückgängig-Schritt pro Zug, gesperrte Noten bleiben).
#include "PluginProcessor.h"
#include "Design.h"

class NoteLfoView : public juce::Component, public juce::TooltipClient, private juce::Timer
{
public:
    enum Tool { Pen = 0, Points = 1 };

    explicit NoteLfoView (FractalKeysProcessor& p) : proc (p)
    {
        setComponentID ("noteLfoView");
        toolSel = juce::jlimit (0, 1, (int) proc.apvts.state.getProperty ("nlTool", 0));
        startTimerHz (30);
    }

    std::function<void (const juce::String&)> onChange;   // Hinweiszeile + Pianoroll neu zeichnen

    // für Tests und Screenshots
    juce::Rectangle<float> plotArea() const { return plot; }
    int tool() const { return toolSel; }
    void setTool (int t)
    {
        toolSel = juce::jlimit (0, 1, t);
        proc.apvts.state.setProperty ("nlTool", toolSel, nullptr);
        hoverPt = -1;
        repaint();
    }

    void resized() override
    {
        auto r = getLocalBounds();
        auto head = r.removeFromTop (16);
        auto tools = head.removeFromRight (98);
        penRect = tools.removeFromLeft (46);
        tools.removeFromLeft (2);
        pointsRect = tools;
        ledRect = head.removeFromLeft (14);
        titleRect = head;
        r.removeFromTop (4);
        auto foot = r.removeFromBottom (20);
        r.removeFromBottom (4);
        scope = r.toFloat();
        plot = scope.reduced (7.0f, 8.0f);
        modeRect = foot.removeFromRight (46);
        foot.removeFromRight (3);
        rateRect = foot.removeFromRight (30);
        foot.removeFromRight (3);
        const int iw = std::max (10, foot.getWidth() / psy::notelfo::numShapes);
        for (int i = 0; i < psy::notelfo::numShapes; ++i) iconRect[(size_t) i] = foot.removeFromLeft (iw).reduced (1, 0);
    }

    void paint (juce::Graphics& g) override
    {
        using namespace Design;
        const bool on = proc.flag ("pcOn");
        const auto s = current();
        const int lowest = proc.pcLowest(), range = std::max (1, proc.pcRange());
        const auto key = proc.currentKey();

        // ---- Kopf: Lampe, Titel, Werkzeug
        const auto led = juce::Rectangle<float> (9.0f, 9.0f).withCentre (ledRect.toFloat().getCentre().translated (-1.0f, 0.0f));
        if (on) { g.setColour (C::accent.withAlpha (0.30f)); g.fillEllipse (led.expanded (2.5f)); }
        g.setColour (on ? C::accent : C::track); g.fillEllipse (led);
        g.setColour (on ? C::accent.brighter (0.4f) : C::borderStrong.brighter (0.2f)); g.drawEllipse (led, 1.0f);
        g.setColour (on ? C::text : C::textDim);
        g.setFont (T::font (11.0f, true).withExtraKerningFactor (0.14f));
        g.drawText (U ("NOTEN-LFO"), titleRect.withTrimmedLeft (3), juce::Justification::centredLeft);
        chip (g, penRect, U ("STIFT"), toolSel == Pen, hoverZone == ZPen);
        chip (g, pointsRect, U ("PUNKTE"), toolSel == Points, hoverZone == ZPoints);

        // ---- Feld
        g.setColour (C::bg.darker (0.25f)); g.fillRoundedRectangle (scope, 5.0f);
        g.setColour (on ? C::accent.withAlpha (0.45f) : C::borderStrong); g.drawRoundedRectangle (scope.reduced (0.5f), 5.0f, 1.0f);
        for (int i = 1; i < 8; ++i)
        {
            const float x = plot.getX() + plot.getWidth() * (float) i / 8.0f;
            g.setColour (C::track.withAlpha (i % 2 == 0 ? 0.9f : 0.4f));
            g.fillRect (x, scope.getY() + 2.0f, 1.0f, scope.getHeight() - 4.0f);
        }
        const int octaves = std::max (1, range / std::max (1, key.size()));
        for (int k = 0; k <= octaves; ++k)
        {
            const float y = yOf ((float) k / (float) octaves);
            g.setColour (C::track.withAlpha (k == 0 || k == octaves ? 0.9f : 0.6f));
            g.fillRect (scope.getX() + 2.0f, y, scope.getWidth() - 4.0f, 1.0f);
        }
        g.setColour (C::textMute); g.setFont (T::font (9.0f));
        const int base = proc.exportBaseDegree();
        g.drawText (noteName (key.degreeToNote (base + lowest + range)), juce::Rectangle<float> (scope.getRight() - 34.0f, scope.getY() + 1.0f, 30.0f, 10.0f), juce::Justification::centredRight);
        g.drawText (noteName (key.degreeToNote (base + lowest)), juce::Rectangle<float> (scope.getRight() - 34.0f, scope.getBottom() - 11.0f, 30.0f, 10.0f), juce::Justification::centredRight);

        // ---- Form: Fläche, Schein, Linie
        const auto col = on ? C::accent : C::textMute.brighter (0.35f);
        juce::Path line, area;
        const int steps = std::max (8, (int) plot.getWidth());
        for (int i = 0; i <= steps; ++i)
        {
            const double u = (double) i / (double) steps;
            const float v = penDown ? tableValue (u) : psy::notelfo::valueInCycle (s, u);
            const juce::Point<float> q (xOf ((float) u), yOf (v));
            if (i == 0) { line.startNewSubPath (q); area.startNewSubPath (q.x, plot.getBottom()); area.lineTo (q); } else { line.lineTo (q); area.lineTo (q); }
        }
        area.lineTo (plot.getRight(), plot.getBottom()); area.closeSubPath();
        g.setGradientFill (juce::ColourGradient (col.withAlpha (on ? 0.26f : 0.10f), 0.0f, plot.getY(), col.withAlpha (0.02f), 0.0f, plot.getBottom(), false));
        g.fillPath (area);
        if (on) { g.setColour (col.withAlpha (0.20f)); g.strokePath (line, juce::PathStrokeType (5.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); }
        g.setColour (col); g.strokePath (line, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // ---- die Noten, die daraus entstehen (jede klingende Note sitzt auf ihrer Stufe)
        const auto pat = proc.getPattern();
        const int len = pat.length();
        const int playing = proc.playingStep.load();
        const int now = (playing >= 0 && len > 0) ? playing % len : -1;
        const int cyc = psy::notelfo::clampCycles (s.cycles);
        auto fold = [cyc] (double pos) { const double u = pos * (double) cyc; return (float) (u - std::floor (u)); };
        if (now >= 0)
        {
            g.setColour (C::play.withAlpha (0.55f));
            g.fillRect (xOf (fold (psy::pitchcurve::stepPos (now, len))) - 0.5f, scope.getY() + 2.0f, 1.2f, scope.getHeight() - 4.0f);
        }
        for (int i = 0; i < len; ++i)
        {
            const auto& st = pat.steps[(size_t) i];
            if (! st.on || st.locked) continue;
            const double pos = psy::pitchcurve::stepPos (i, len);
            const int deg = psy::pitchcurve::degreeFor (penDown ? tableValue (fold (pos)) : psy::notelfo::valueAt (s, pos), lowest, range);
            const float vq = (float) (deg - lowest) / (float) range;
            const bool hot = i == now;
            const auto nr = juce::Rectangle<float> (hot ? 8.0f : 6.0f, hot ? 5.0f : 4.0f).withCentre ({ xOf (fold (pos)), yOf (vq) });
            g.setColour (hot ? C::play : on ? C::text.withAlpha (0.92f) : C::textMute.brighter (0.2f));
            g.fillRoundedRectangle (nr, 1.2f);
        }

        // ---- Punkte
        if (! penDown)
            for (int i = 0; i < s.n; ++i)
            {
                const juce::Point<float> q (xOf (s.p[(size_t) i].x), yOf (s.p[(size_t) i].y));
                const bool hot = toolSel == Points && (i == hoverPt || i == dragPt);
                const float d = toolSel == Points ? (hot ? 10.0f : 7.0f) : 3.5f;
                g.setColour (C::bg); g.fillEllipse (juce::Rectangle<float> (d + 2.0f, d + 2.0f).withCentre (q));
                g.setColour (hot ? C::text : col); g.fillEllipse (juce::Rectangle<float> (d, d).withCentre (q));
            }
        if (! on && psy::notelfo::isFlatLow (s))
        {
            g.setColour (C::textDim); g.setFont (T::font (10.5f));
            g.drawFittedText (toolSel == Pen ? U ("Form einzeichnen = Noten") : U ("Klick = Punkt setzen"), scope.toNearestInt().reduced (8, 4), juce::Justification::centred, 1);
        }

        // ---- Fuß: fertige Formen, Runden, Übergang
        for (int i = 0; i < psy::notelfo::numShapes; ++i)
        {
            const auto r = iconRect[(size_t) i].toFloat();
            const bool over = hoverZone == ZIcon0 + i;
            g.setColour (over ? C::hover : C::raised); g.fillRoundedRectangle (r, 3.0f);
            g.setColour (C::borderStrong); g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 1.0f);
            const auto sh = psy::notelfo::shape (i, 3);
            const auto ir = r.reduced (4.0f, 5.0f);
            juce::Path ip;
            for (int k = 0; k <= 24; ++k)
            {
                const double u = (double) k / 24.0;
                const juce::Point<float> q (ir.getX() + (float) u * ir.getWidth(), ir.getBottom() - psy::notelfo::valueInCycle (sh, u) * ir.getHeight());
                if (k == 0) ip.startNewSubPath (q); else ip.lineTo (q);
            }
            g.setColour (over ? C::text : C::textDim); g.strokePath (ip, juce::PathStrokeType (1.3f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
        }
        chip (g, rateRect, juce::String (cyc) + U ("×"), cyc > 1, hoverZone == ZRate);
        chip (g, modeRect, U (s.mode == psy::notelfo::Smooth ? "WEICH" : s.mode == psy::notelfo::Steps ? "STUFEN" : "LINIE"), false, hoverZone == ZMode);
    }

    juce::String getTooltip() override
    {
        switch (hoverZone)
        {
            case ZPower:  return U ("Noten-LFO an/aus. An = die Töne im Pattern kommen aus der Form; der Würfel und der Kreis machen den Rhythmus. Aus = das Pattern bleibt, wie es gerade ist.");
            case ZPen:    return U ("STIFT: die Form frei mit der Maus malen. Nur das gemalte Stück ändert sich.");
            case ZPoints: return U ("PUNKTE: Klick = Punkt setzen · ziehen = verschieben (Shift = Raster) · Doppelklick oder Rechtsklick auf einen Punkt = löschen.");
            case ZRate:   return U ("Runden: wie oft die Form im Pattern durchläuft (1×, 2×, 4×, 8×). Klick = weiter, Rechtsklick = zurück.");
            case ZMode:   return U ("Übergang zwischen den Punkten: Linie (gerade), Weich (rund) oder Stufen (springt von Punkt zu Punkt).");
            case ZScope:  return U ("Unten = tiefster Ton, oben = höchster Ton der Skala. Die kleinen Balken sind die Noten, die entstehen. Rechtsklick = Menü.");
            default: break;
        }
        if (hoverZone >= ZIcon0 && hoverZone < ZIcon0 + psy::notelfo::numShapes)
            return U ("Fertige LFO-Form: ") + U (psy::notelfo::shapeName (hoverZone - ZIcon0)) + (hoverZone - ZIcon0 == 6 ? U (" – jeder Klick würfelt neue Stufen.") : juce::String());
        return {};
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const int z = zoneAt (e.position);
        const int hp = (z == ZScope && toolSel == Points) ? pointAt (current(), e.position) : -1;
        if (z != hoverZone || hp != hoverPt) { hoverZone = z; hoverPt = hp; repaint(); }
    }
    void mouseExit (const juce::MouseEvent&) override { if (hoverZone != ZNone || hoverPt >= 0) { hoverZone = ZNone; hoverPt = -1; repaint(); } }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const int z = zoneAt (e.position);
        hoverZone = z;
        if (z == ZPower) { say (proc.setPitchCurveOn (! proc.flag ("pcOn"))); return; }
        if (z == ZPen)    { setTool (Pen); say (U ("Noten-LFO, STIFT: Form frei mit der Maus malen.")); return; }
        if (z == ZPoints) { setTool (Points); say (U ("Noten-LFO, PUNKTE: Klick = Punkt setzen · ziehen = verschieben (Shift = Raster) · Doppelklick auf einen Punkt = löschen.")); return; }
        if (z == ZRate)
        {
            auto s = proc.noteLfo();
            const bool back = e.mods.isPopupMenu() || e.mods.isShiftDown();
            s.cycles = back ? (s.cycles <= 1 ? 8 : s.cycles / 2) : (s.cycles >= 8 ? 1 : s.cycles * 2);
            write (s, U ("Noten-LFO: die Form läuft ") + juce::String (s.cycles) + U ("× durch das Pattern."));
            return;
        }
        if (z == ZMode)
        {
            auto s = proc.noteLfo();
            s.mode = (s.mode + 1) % 3;
            write (s, U ("Noten-LFO, Übergang: ") + U (s.mode == psy::notelfo::Smooth ? "Weich" : s.mode == psy::notelfo::Steps ? "Stufen" : "Linie"));
            return;
        }
        if (z >= ZIcon0 && z < ZIcon0 + psy::notelfo::numShapes)
        {
            auto s = psy::notelfo::shape (z - ZIcon0, (uint32_t) juce::Random::getSystemRandom().nextInt());
            s.cycles = proc.noteLfo().cycles;
            write (s, U ("Noten-LFO: ") + U (psy::notelfo::shapeName (z - ZIcon0)));
            return;
        }
        if (z != ZScope) return;

        edit = proc.noteLfo();
        if (e.mods.isPopupMenu())
        {
            const int k = toolSel == Points ? pointAt (edit, e.position) : -1;
            if (k >= 0) { if (psy::notelfo::removePoint (edit, k)) write (edit, U ("Noten-LFO: Punkt gelöscht.")); else say (U ("Noten-LFO: die beiden Enden bleiben – sie lassen sich nur in der Höhe ziehen.")); }
            else showMenu();
            return;
        }
        changed = false;
        if (toolSel == Pen)
        {
            penDown = true;
            table = psy::notelfo::toTable (edit);
            lastU = uAt (e.position); lastV = vAt (e.position);
            psy::notelfo::paint (table, lastU, lastV, lastU, lastV);
            pushLive();
        }
        else
        {
            dragPt = pointAt (edit, e.position);
            if (dragPt < 0)   // Klick ins Freie = neuer Punkt, der sich gleich weiterziehen lässt
            {
                dragPt = psy::notelfo::insertPoint (edit, snapU (e), snapV (e));
                if (dragPt < 0) { say (U ("Noten-LFO: mehr Punkte gehen nicht.")); return; }
                pushLive();
            }
        }
        repaint();
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (zoneAt (e.position) != ZScope || toolSel != Points || e.mods.isPopupMenu()) return;
        edit = proc.noteLfo();
        const int k = pointAt (edit, e.position);
        if (k < 0) return;
        dragPt = -1;
        if (psy::notelfo::removePoint (edit, k)) write (edit, U ("Noten-LFO: Punkt gelöscht."));
        else say (U ("Noten-LFO: die beiden Enden bleiben – sie lassen sich nur in der Höhe ziehen."));
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (penDown)
        {
            const float u = uAt (e.position), v = vAt (e.position);
            psy::notelfo::paint (table, lastU, lastV, u, v);
            lastU = u; lastV = v;
            pushLive();
            repaint();
        }
        else if (dragPt >= 0)
        {
            psy::notelfo::movePoint (edit, dragPt, snapU (e), snapV (e));
            pushLive();
            repaint();
        }
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        if (penDown)
        {
            penDown = false;
            edit = psy::notelfo::fromTable (table);
            edit.cycles = proc.noteLfo().cycles;
            proc.setNoteLfo (edit, true);   // ein Rückgängig-Schritt pro Strich
            say (noteHint (U ("Noten-LFO: Form gemalt")));
        }
        else if (dragPt >= 0)
        {
            if (changed) { proc.setNoteLfo (edit, true); say (noteHint (U ("Noten-LFO: Punkt gesetzt"))); }
            dragPt = -1;
        }
        repaint();
    }

private:
    enum Zone { ZNone = 0, ZPower, ZPen, ZPoints, ZScope, ZRate, ZMode, ZIcon0 };
    static juce::String U (const char* s) { return juce::String::fromUTF8 (s); }
    static juce::String noteName (int midi) { return juce::MidiMessage::getMidiNoteName (juce::jlimit (0, 127, midi), true, true, 3); }

    float xOf (float u) const { return plot.getX() + juce::jlimit (0.0f, 1.0f, u) * plot.getWidth(); }
    float yOf (float v) const { return plot.getBottom() - juce::jlimit (0.0f, 1.0f, v) * plot.getHeight(); }
    float uAt (juce::Point<float> p) const { return juce::jlimit (0.0f, 1.0f, (p.x - plot.getX()) / std::max (1.0f, plot.getWidth())); }
    float vAt (juce::Point<float> p) const { return juce::jlimit (0.0f, 1.0f, (plot.getBottom() - p.y) / std::max (1.0f, plot.getHeight())); }
    // Shift = Raster: seitlich auf Sechzehntel einer Runde, in der Höhe auf die Töne der Skala
    float snapU (const juce::MouseEvent& e) const { const float u = uAt (e.position); return e.mods.isShiftDown() ? std::round (u * 16.0f) / 16.0f : u; }
    float snapV (const juce::MouseEvent& e) const
    {
        const float v = vAt (e.position);
        const float range = (float) std::max (1, proc.pcRange());
        return e.mods.isShiftDown() ? std::round (v * range) / range : v;
    }
    float tableValue (double u) const
    {
        const double f = juce::jlimit (0.0, 1.0, u) * (double) psy::notelfo::tableRes;
        const int i = std::min (psy::notelfo::tableRes - 1, (int) std::floor (f));
        const float t = (float) (f - (double) i);
        return table[(size_t) i] + (table[(size_t) (i + 1)] - table[(size_t) i]) * t;
    }
    psy::notelfo::Shape current() const { return (penDown || dragPt >= 0) ? edit : proc.noteLfo(); }

    int zoneAt (juce::Point<float> p) const
    {
        const auto q = p.toInt();
        if (ledRect.contains (q) || titleRect.contains (q)) return ZPower;
        if (penRect.contains (q)) return ZPen;
        if (pointsRect.contains (q)) return ZPoints;
        if (scope.contains (p)) return ZScope;
        if (rateRect.contains (q)) return ZRate;
        if (modeRect.contains (q)) return ZMode;
        for (int i = 0; i < psy::notelfo::numShapes; ++i) if (iconRect[(size_t) i].contains (q)) return ZIcon0 + i;
        return ZNone;
    }
    // nächster Punkt unter der Maus (höchstens 10 Pixel entfernt)
    int pointAt (const psy::notelfo::Shape& s, juce::Point<float> p) const
    {
        int best = -1; float bestD = 10.0f;
        for (int i = 0; i < s.n; ++i)
        {
            const float d = p.getDistanceFrom ({ xOf (s.p[(size_t) i].x), yOf (s.p[(size_t) i].y) });
            if (d < bestD) { bestD = d; best = i; }
        }
        return best;
    }

    void chip (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& text, bool active, bool over) const
    {
        using namespace Design;
        const auto f = r.toFloat();
        g.setColour (active ? C::accent.withAlpha (0.90f) : over ? C::hover : C::raised); g.fillRoundedRectangle (f, 3.0f);
        g.setColour (active ? C::accent : C::borderStrong); g.drawRoundedRectangle (f.reduced (0.5f), 3.0f, 1.0f);
        g.setColour (active ? C::bg : over ? C::text : C::textDim);
        g.setFont (T::font (9.5f, true).withExtraKerningFactor (0.06f));
        g.drawText (text, r, juce::Justification::centred);
    }

    void say (const juce::String& t) { if (onChange) onChange (t); repaint(); }
    juce::String noteHint (const juce::String& head) const
    {
        int notes = 0;
        for (auto& st : proc.getPattern().steps) if (st.on && ! st.locked) ++notes;
        if (notes == 0) return head + U (" – das Pattern ist noch leer: erst würfeln, der Würfel macht den Rhythmus.");
        return head + U ("  ·  ") + juce::String (notes) + U (notes == 1 ? " Note folgt der Form." : " Noten folgen der Form.");
    }
    // Zeichnen schaltet den Noten-LFO ein – die gezeichnete Form bleibt (kein Anlegen an das Pattern)
    void ensureOn (const psy::notelfo::Shape& s)
    {
        if (proc.flag ("pcOn")) return;
        proc.setNoteLfo (s, false);
        proc.setPitchCurveOn (true, false);
    }
    // während des Ziehens: sofort hören und sehen, noch kein Rückgängig-Schritt
    void pushLive()
    {
        changed = true;
        auto s = penDown ? psy::notelfo::fromTable (table) : edit;
        s.cycles = proc.noteLfo().cycles;
        if (penDown) edit = s;
        ensureOn (s);
        proc.setNoteLfo (s, false);
        if (onChange) onChange (noteHint (U ("Noten-LFO")));
    }
    // fertige Änderung (Knopf, Menü): ein Rückgängig-Schritt
    void write (const psy::notelfo::Shape& s, const juce::String& msg)
    {
        ensureOn (s);
        proc.setNoteLfo (s, true);
        say (noteHint (msg));
    }
    void showMenu()
    {
        juce::PopupMenu m;
        m.addSectionHeader (U ("NOTEN-LFO"));
        m.addItem (1, U ("Form an das Pattern anlegen"));
        m.addItem (2, U ("Flach (alles auf den tiefsten Ton)"));
        m.addSeparator();
        m.addItem (3, U ("Ausschalten (Pattern bleibt)"), proc.flag ("pcOn"));
        juce::Component::SafePointer<NoteLfoView> self (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [self] (int r)
        {
            if (self == nullptr || r <= 0) return;
            auto& pr = self->proc;
            if (r == 1) self->write (psy::notelfo::fromPattern (pr.getPattern(), pr.pcLowest(), pr.pcRange()), U ("Noten-LFO: Form liegt jetzt auf dem Pattern"));
            else if (r == 2) { auto s = psy::notelfo::shape (7); s.cycles = pr.noteLfo().cycles; self->write (s, U ("Noten-LFO: Flach")); }
            else if (r == 3) self->say (pr.setPitchCurveOn (false));
        });
    }
    void timerCallback() override
    {
        if (! isShowing()) return;
        const auto k = proc.currentKey();
        uint64_t h = 1469598103934665603ull;
        for (int v : { proc.playingStep.load(), proc.patternVersion.load(), proc.flag ("pcOn") ? 1 : 0, k.root * 64 + k.scale, proc.pcLowest(), proc.pcRange() })
            h = (h ^ (uint64_t) (v + 4096)) * (uint64_t) 1099511628211ull;
        if (h != seen) { seen = h; repaint(); }
    }

    FractalKeysProcessor& proc;
    juce::Rectangle<int> ledRect, titleRect, penRect, pointsRect, rateRect, modeRect;
    std::array<juce::Rectangle<int>, psy::notelfo::numShapes> iconRect {};
    juce::Rectangle<float> scope, plot;
    psy::notelfo::Shape edit;
    psy::notelfo::Table table {};
    int toolSel = Pen, hoverZone = ZNone, hoverPt = -1, dragPt = -1;
    bool penDown = false, changed = false;
    float lastU = 0.0f, lastV = 0.0f;
    uint64_t seen = 0;
};
