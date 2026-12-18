#pragma once
// 18.12.2026: KREIS im LEAD-Generator – Geometrie nur noch für den Rhythmus, klein und sichtbar.
// Links der Kreis (ein Takt = 16 Punkte): Form 1 (Linie) und Form 2 (gestrichelt), die Kicks, der Playhead.
// Rechts: Ecken der beiden Formen (− / +) und BALL-FILL. Jede Bewegung schreibt den Rhythmus sofort ins Pattern
// (ein Rückgängig-Schritt pro Bewegung, gesperrte Noten bleiben). Töne kommen aus der Auswahl „Töne“ des LEAD.
// Kern: src/core/Circle.h. Ersetzt die Seite GEOMETRIE (OrbitView bleibt im Code, ist aber nicht mehr erreichbar).
#include "PluginProcessor.h"
#include "Design.h"

class LeadCircleView : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit LeadCircleView (FractalKeysProcessor& p) : proc (p)
    {
        for (auto* b : { &minus1, &plus1, &minus2, &plus2, &ballBtn }) addAndMakeVisible (*b);
        minus1.onClick = [this] { stepCorners (false, -1); };
        plus1.onClick  = [this] { stepCorners (false, 1); };
        minus2.onClick = [this] { stepCorners (true, -1); };
        plus2.onClick  = [this] { stepCorners (true, 1); };
        ballBtn.onClick = [this]
        {
            const auto msg = proc.leadBallFill();
            if (onChange) onChange (msg);
            repaint();
        };
        const auto tipForm = U ("Ecken der Form: jede Ecke ist ein Anschlag im Takt, gleichmäßig verteilt. Schreibt den Rhythmus sofort ins Pattern (↶ = zurück).");
        minus1.setTooltip (tipForm); plus1.setTooltip (tipForm);
        const auto tipForm2 = U ("Zweite Form dazu: zwei Formen übereinander = Polyrhythmus (z. B. Dreieck gegen Viereck). „aus“ = nur eine Form.");
        minus2.setTooltip (tipForm2); plus2.setTooltip (tipForm2);
        ballBtn.setTooltip (U ("Ball-Fill: der letzte halbe Takt wird zum fallenden Ball – die Noten kommen immer schneller, bis zum Roll. ↶ = zurück."));
        setTooltip (U ("Kreis = ein Takt. Ziehen = drehen (Rhythmus verschieben) · Mausrad = Ecken · Shift = zweite Form · Klick = ins Pattern."));
        startTimerHz (30);
    }

    ~LeadCircleView() override { if (editing) proc.endNoteEdit(); }

    std::function<void (const juce::String&)> onChange;   // Hinweiszeile + Pianoroll neu zeichnen

    void resized() override
    {
        auto r = getLocalBounds();
        const int d = std::min (r.getHeight(), r.getWidth() / 2);
        circle = r.removeFromLeft (d).toFloat().reduced (4.0f);
        r.removeFromLeft (8);
        titleRect = r.removeFromTop (16);
        r.removeFromTop (4);
        auto row = [&r] (juce::Rectangle<int>& label, juce::TextButton& minus, juce::TextButton& plus)
        {
            auto line = r.removeFromTop (24);
            r.removeFromTop (5);
            plus.setBounds (line.removeFromRight (24));
            line.removeFromRight (2);
            minus.setBounds (line.removeFromRight (24));
            line.removeFromRight (4);
            label = line;
        };
        row (form1Rect, minus1, plus1);
        row (form2Rect, minus2, plus2);
        ballBtn.setBounds (r.removeFromTop (26));
        r.removeFromTop (3);
        hintRect = r;
    }

    void paint (juce::Graphics& g) override
    {
        using namespace Design;
        const auto s = proc.circleSettings();
        g.setColour (C::textDim);
        g.setFont (T::font (11.0f, true).withExtraKerningFactor (0.14f));
        g.drawText (U ("KREIS · RHYTHMUS"), titleRect, juce::Justification::centredLeft);
        g.setFont (T::font (T::label));
        g.setColour (C::text);
        g.drawFittedText (U ("1: ") + U (psy::orbit::shapeName (s.corners)), form1Rect, juce::Justification::centredLeft, 1);
        g.setColour (s.corners2 > 0 ? C::text : C::textMute);
        g.drawFittedText (U ("2: ") + U (psy::orbit::shapeName (s.corners2)), form2Rect, juce::Justification::centredLeft, 1);
        g.setColour (C::textMute);
        g.setFont (T::font (T::caption));
        g.drawFittedText (U ("Ziehen = drehen"), hintRect, juce::Justification::centredLeft, 1);
        drawCircle (g, s);
    }

    // ---- Kreis bedienen ----
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (! circle.contains (e.position)) return;
        dragShapeB = e.mods.isShiftDown() && proc.param ("orbCorners2") > 0;
        dragStartAngle = angleAt (e.position);
        dragStartRot = proc.param (dragShapeB ? "orbRot2" : "orbRot");
        dragged = false;
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragStartAngle < -100.0f) return;
        float da = angleAt (e.position) - dragStartAngle;
        while (da > juce::MathConstants<float>::pi) da -= juce::MathConstants<float>::twoPi;
        while (da < -juce::MathConstants<float>::pi) da += juce::MathConstants<float>::twoPi;
        const int steps = (int) std::lround (da / (juce::MathConstants<float>::twoPi / 16.0f));
        const int v = ((dragStartRot + steps) % 16 + 16) % 16;
        const char* id = dragShapeB ? "orbRot2" : "orbRot";
        if (v == proc.param (id)) return;
        dragged = true;
        setParam (id, (float) v);
        write (dragShapeB ? U ("Zweite Form gedreht.") : U ("Form gedreht – der Rhythmus verschiebt sich."));
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        const bool click = dragStartAngle > -100.0f && ! dragged && circle.contains (e.position);
        dragStartAngle = -1000.0f;
        if (click) write (U ("Kreis-Rhythmus ist jetzt das Pattern."));
    }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        if (! circle.contains (e.position) || std::abs (w.deltaY) < 1.0e-4f) { juce::Component::mouseWheelMove (e, w); return; }
        stepCorners (e.mods.isShiftDown(), w.deltaY > 0 ? 1 : -1);
    }

private:
    static juce::String U (const char* s) { return juce::String::fromUTF8 (s); }

    FractalKeysProcessor& proc;
    juce::TextButton minus1 { juce::String::fromUTF8 ("−") }, plus1 { "+" }, minus2 { juce::String::fromUTF8 ("−") }, plus2 { "+" },
                     ballBtn { juce::String::fromUTF8 ("● BALL-FILL") };
    juce::Rectangle<float> circle;
    juce::Rectangle<int> titleRect, form1Rect, form2Rect, hintRect;
    float dragStartAngle = -1000.0f;
    int dragStartRot = 0;
    bool dragShapeB = false, dragged = false;
    bool editing = false;
    juce::uint32 lastTouch = 0;
    int seenStep = -2; uint64_t seenHash = 0;

    void setParam (const char* id, float v)
    {
        if (auto* p = proc.apvts.getParameter (id)) { p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 (v)); p->endChangeGesture(); }
    }
    void stepCorners (bool second, int dir)
    {
        const char* id = second ? "orbCorners2" : "orbCorners";
        const int v = juce::jlimit (second ? 0 : 1, 16, proc.param (id) + dir);
        if (v == proc.param (id)) return;
        setParam (id, (float) v);
        write (juce::String (second ? U ("Zweite Form: ") : U ("Form: ")) + U (psy::orbit::shapeName (v)));
    }
    // Eine Bewegung = ein Rückgängig-Schritt: vor der ersten Änderung merken, nach 0,45 s Ruhe abschließen
    void write (const juce::String& msg)
    {
        if (! editing) { proc.beginNoteEdit(); editing = true; }
        lastTouch = juce::Time::getMillisecondCounter();
        proc.applyCircle (false);
        const auto pat = proc.getPattern();
        if (onChange) onChange (msg + U ("  ·  ") + juce::String (psy::orbit::noteCount (pat)) + U (" Noten · Töne kommen aus „Töne“ und dem Variation-Regler."));
        repaint();
    }
    void timerCallback() override
    {
        if (editing && juce::Time::getMillisecondCounter() - lastTouch > 450) { proc.endNoteEdit(); editing = false; }
        if (! isShowing()) return;
        const int st = proc.playingStep.load();
        uint64_t h = 1469598103934665603ull;
        for (auto* id : { "orbCorners", "orbRot", "orbCorners2", "orbRot2" }) h = (h ^ (uint64_t) (proc.param (id) + 31)) * (uint64_t) 1099511628211ull;
        if (st != seenStep || h != seenHash) { seenStep = st; seenHash = h; repaint(); }
    }

    float angleAt (juce::Point<float> p) const
    {
        const auto c = circle.getCentre();
        return std::atan2 (p.y - c.y, p.x - c.x);
    }
    // Platz auf dem Ring (0 = oben, im Uhrzeigersinn)
    juce::Point<float> onRing (float t, float radius) const
    {
        const float a = juce::MathConstants<float>::twoPi * t / 16.0f - juce::MathConstants<float>::halfPi;
        return circle.getCentre() + juce::Point<float> (std::cos (a), std::sin (a)) * radius;
    }

    void drawCircle (juce::Graphics& g, const psy::circle::Settings& s)
    {
        using namespace Design;
        const float R = circle.getWidth() * 0.5f;
        const auto ctr = circle.getCentre();
        const float ring = R * 0.84f;

        g.setGradientFill (juce::ColourGradient (C::accent.withAlpha (0.08f), ctr.x, ctr.y, C::bg.withAlpha (0.0f), ctr.x + R, ctr.y, true));
        g.fillEllipse (circle);
        g.setColour (C::borderStrong);
        g.drawEllipse (juce::Rectangle<float> (ring * 2, ring * 2).withCentre (ctr), 1.1f);
        // 16 Plätze, Kicks größer
        for (int i = 0; i < 16; ++i)
        {
            const bool beat = i % 4 == 0;
            g.setColour (beat ? C::textDim : C::track.brighter (0.3f));
            const float d = beat ? 5.5f : 3.0f;
            g.fillEllipse (juce::Rectangle<float> (d, d).withCentre (onRing ((float) i, ring)));
        }
        auto polygon = [&] (const std::vector<int>& pos)
        {
            juce::Path p;
            for (size_t i = 0; i < pos.size(); ++i)
            {
                const auto q = onRing ((float) pos[i], ring);
                if (i == 0) p.startNewSubPath (q); else p.lineTo (q);
            }
            if (pos.size() > 2) p.closeSubPath();
            return p;
        };
        const auto posA = psy::orbit::cornerPositions (std::clamp (s.corners, 1, 16), s.rotate);
        const auto pA = polygon (posA);
        g.setColour (C::accent.withAlpha (0.10f)); g.fillPath (pA);
        g.setColour (C::accent.withAlpha (0.9f)); g.strokePath (pA, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        std::vector<int> posB;
        if (s.corners2 > 0)
        {
            posB = psy::orbit::cornerPositions (s.corners2, s.rotate2);
            juce::Path d; const float dash[] = { 5.0f, 3.5f };
            juce::PathStrokeType (1.4f).createDashedStroke (d, polygon (posB), dash, 2);
            g.setColour (activeSkin().accentLight.withAlpha (0.85f)); g.fillPath (d);
        }
        // Ecken = Anschläge; der gerade gespielte Platz leuchtet
        const int step = proc.playingStep.load();
        const int len = proc.getPattern().length();
        const int now = (step >= 0 && len > 0) ? step % len % 16 : -1;
        for (int p : posB)
            if (std::find (posA.begin(), posA.end(), p) == posA.end())
            {
                g.setColour (p == now ? C::play : activeSkin().accentLight);
                g.drawEllipse (juce::Rectangle<float> (8, 8).withCentre (onRing ((float) p, ring)), 1.8f);
            }
        for (int p : posA)
        {
            const bool hot = p == now;
            g.setColour (hot ? C::play : C::accent);
            const float d = hot ? 11.0f : 8.0f;
            g.fillEllipse (juce::Rectangle<float> (d, d).withCentre (onRing ((float) p, ring)));
        }
        if (now >= 0)
        {
            g.setColour (C::play.withAlpha (0.55f));
            g.drawLine (juce::Line<float> (ctr, onRing ((float) now, ring * 0.92f)), 1.2f);
        }
    }
};
