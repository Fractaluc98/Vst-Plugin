#pragma once
// 17.12.2026: Seite GEOMETRIE („Orbit“) – ein Pattern aus Formen auf dem Kreis, Schwerkraft und einem springenden Ball.
// Links der Kreis (ein Takt = 16 Punkte): Form A und B, Kicks, die Töne als Umlaufbahn, Playhead.
// Rechts wenige Regler. Jede Änderung schreibt sofort ins Pattern (Pianoroll, Ausgabe, MIDI-Clip) – ein Rückgängig-Schritt
// pro Bewegung. Gesperrte Noten bleiben. Kern: src/core/Orbit.h.
#include "PluginProcessor.h"
#include "Design.h"
#include "Tooltips.h"

class OrbitView : public juce::Component, private juce::Timer
{
public:
    explicit OrbitView (FractalKeysProcessor& p) : proc (p)
    {
        setOpaque (true);
        addKnob ("orbCorners", U ("Ecken"));
        addKnob ("orbRot", U ("Drehen"));
        addKnob ("orbCorners2", U ("Zweite Form"));
        addKnob ("orbRot2", U ("Drehen 2"));
        addKnob ("orbPrec", U ("Drehung/Takt"));
        addKnob ("orbGravity", U ("Schwerkraft"));
        addKnob ("orbEnergy", U ("Schwung"));
        addKnob ("orbLen", U ("Länge"));
        addCombo ("orbTones", U ("Töne"));
        addCombo ("orbBall", U ("Ball am Ende"));
        addCombo ("orbBars", U ("Länge Pattern"));
        addToggle ("orbBallUp", U ("Ball steigt"));
        addToggle ("orbKickFree", U ("Kick frei"));

        auto valueText = [] (juce::Slider& s, std::function<juce::String (double)> f) { s.textFromValueFunction = std::move (f); s.updateText(); };
        valueText (knob ("orbCorners"), [] (double v) { return U (psy::orbit::shapeName ((int) std::lround (v))); });
        valueText (knob ("orbCorners2"), [] (double v) { return U (psy::orbit::shapeName ((int) std::lround (v))); });
        for (auto* id : { "orbRot", "orbRot2", "orbPrec" })
            valueText (knob (id), [] (double v) { const int k = (int) std::lround (v); return k == 0 ? U ("0") : juce::String (k) + U ("/16"); });
        for (auto* id : { "orbGravity", "orbEnergy", "orbLen" })
            valueText (knob (id), [] (double v) { return juce::String (juce::roundToInt (v * 100.0)) + " %"; });

        newTones.setButtonText (U ("🎲  NEUE TÖNE"));
        newTones.setTooltip (U ("Gleiche Formen, neue Töne (neuer Stoß für die Schwerkraft)."));
        newTones.onClick = [this] { beginTouch(); proc.applyOrbit (true, false); afterTouch (U ("Neue Töne – Rhythmus bleibt.")); };
        surprise.setButtonText (U ("✦  ÜBERRASCH MICH"));
        surprise.setTooltip (U ("Würfelt eine neue Geometrie: Formen, Drehung, Schwerkraft, Ball."));
        surprise.onClick = [this] { surpriseMe(); };
        apply.setButtonText (U ("INS PATTERN"));
        apply.setTooltip (U ("Schreibt die Geometrie jetzt in die Pianoroll (passiert auch automatisch bei jeder Änderung)."));
        apply.onClick = [this] { beginTouch(); proc.applyOrbit (false, false); afterTouch (U ("Geometrie ist jetzt das Pattern.")); };
        for (auto* b : { &newTones, &surprise, &apply }) addAndMakeVisible (*b);
        apply.setColour (juce::TextButton::buttonColourId, Design::C::accent.withAlpha (0.22f));
        // Tooltips aus der zentralen Liste (erscheinen nur, wenn Tooltips in den Einstellungen an sind)
        for (auto& [id, k] : knobs) if (const char* t = fk::tooltipFor (id.toStdString())) k.s->setTooltip (U (t));
        for (auto& [id, c] : combos) if (const char* t = fk::tooltipFor (id.toStdString())) c.first->setTooltip (U (t));
        for (auto& [id, b] : toggles) if (const char* t = fk::tooltipFor (id.toStdString())) b->setTooltip (U (t));
        syncFromParams();
        startTimerHz (30);
    }

    ~OrbitView() override { if (editing) proc.endNoteEdit(); }

    std::function<void (const juce::String&)> onInfo;   // Hinweiszeile im Editor

    void paint (juce::Graphics& g) override
    {
        using namespace Design;
        g.fillAll (C::bg);
        section (g, circlePanel, U ("GEOMETRIE · EIN TAKT = EIN KREIS"));
        section (g, formPanel, U ("FORM = RHYTHMUS"));
        section (g, gravPanel, U ("SCHWERKRAFT = TÖNE"));
        section (g, ballPanel, U ("BALL · KICK · LÄNGE"));
        section (g, rollPanel, U ("ERGEBNIS (PIANOROLL)"));
        drawCircle (g);
        drawRoll (g);
        g.setColour (C::textMute);
        g.setFont (T::font (T::caption));
        g.drawFittedText (U ("Ziehen = drehen  ·  Mausrad = Ecken  ·  Shift = zweite Form  ·  Doppelklick = neue Töne"),
                          circlePanel.withTop (circlePanel.getBottom() - 24).reduced (12, 0), juce::Justification::centred, 1);
        g.setColour (C::textDim);
        g.setFont (T::font (T::caption));
        g.drawFittedText (status, rollPanel.withTop (rollPanel.getBottom() - 20).reduced (12, 0), juce::Justification::centredLeft, 1);
    }

    void resized() override
    {
        auto r = getLocalBounds();
        const int side = std::min (r.getHeight(), r.getWidth() - 470);
        circlePanel = r.removeFromLeft (std::max (320, side));
        r.removeFromLeft (Design::S::betweenZones - 8);
        auto c = circlePanel.reduced (14).withTrimmedTop (30).withTrimmedBottom (22);
        const int d = std::min (c.getWidth(), c.getHeight());
        circle = c.withSizeKeepingCentre (d, d).toFloat();

        formPanel = r.removeFromTop (30 + 8 + 82 + 8);
        r.removeFromTop (8);
        gravPanel = r.removeFromTop (30 + 8 + 82 + 8);
        r.removeFromTop (8);
        ballPanel = r.removeFromTop (30 + 12 + 46 + 12);
        r.removeFromTop (8);
        auto btnRow = r.removeFromTop (34);
        r.removeFromTop (8);
        rollPanel = r;

        auto knobRow = [this] (juce::Rectangle<int> panel, std::initializer_list<const char*> ids)
        {
            auto row = panel.reduced (12, 0).withTrimmedTop (30 + 8).withHeight (82);
            const int w = row.getWidth() / 5;
            for (auto* id : ids) placeKnob (id, row.removeFromLeft (w));
            return row;
        };
        knobRow (formPanel, { "orbCorners", "orbRot", "orbCorners2", "orbRot2", "orbPrec" });
        auto rest = knobRow (gravPanel, { "orbGravity", "orbEnergy", "orbLen" });
        placeCombo ("orbTones", rest.reduced (6, 0).withTrimmedTop (14).withHeight (46));
        {
            auto row = ballPanel.reduced (12, 0).withTrimmedTop (30 + 8).withHeight (46);
            const int w = row.getWidth() / 4;
            placeCombo ("orbBall", row.removeFromLeft (w).reduced (4, 2));
            placeCombo ("orbBars", row.removeFromLeft (w).reduced (4, 2));
            toggles["orbBallUp"]->setBounds (row.removeFromLeft (w).withTrimmedTop (18).withHeight (24).reduced (4, 0));
            toggles["orbKickFree"]->setBounds (row.withTrimmedTop (18).withHeight (24).reduced (4, 0));
        }
        {
            const int w = (btnRow.getWidth() - 16) / 3;
            newTones.setBounds (btnRow.removeFromLeft (w)); btnRow.removeFromLeft (8);
            surprise.setBounds (btnRow.removeFromLeft (w)); btnRow.removeFromLeft (8);
            apply.setBounds (btnRow);
        }
        roll = rollPanel.reduced (12, 0).withTrimmedTop (30 + 8).withTrimmedBottom (24).toFloat();
    }

    // ---- Kreis bedienen ----
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (! circle.contains (e.position)) return;
        dragShapeB = e.mods.isShiftDown();
        dragStartAngle = angleAt (e.position);
        dragStartRot = proc.param (dragShapeB ? "orbRot2" : "orbRot");
        beginTouch();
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
        if (v != proc.param (id)) { setParam (id, (float) v); proc.applyOrbit (false, false); afterTouch (dragShapeB ? U ("Zweite Form gedreht.") : U ("Form gedreht – der Rhythmus verschiebt sich.")); }
    }
    void mouseUp (const juce::MouseEvent&) override { dragStartAngle = -1000.0f; }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (! circle.contains (e.position)) return;
        beginTouch(); proc.applyOrbit (true, false); afterTouch (U ("Neue Töne – Rhythmus bleibt."));
    }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        if (! circle.contains (e.position) || std::abs (w.deltaY) < 1.0e-4f) return;
        const bool b = e.mods.isShiftDown();
        const char* id = b ? "orbCorners2" : "orbCorners";
        const int v = juce::jlimit (b ? 0 : 1, 16, proc.param (id) + (w.deltaY > 0 ? 1 : -1));
        if (v == proc.param (id)) return;
        beginTouch();
        setParam (id, (float) v);
        proc.applyOrbit (false, false);
        afterTouch (juce::String (b ? U ("Zweite Form: ") : U ("Form: ")) + U (psy::orbit::shapeName (v)));
    }

private:
    static juce::String U (const char* s) { return juce::String::fromUTF8 (s); }
    static juce::String upper (juce::String t)   // toUpperCase kennt keine Umlaute
    {
        return t.toUpperCase().replace (U ("ä"), U ("Ä")).replace (U ("ö"), U ("Ö")).replace (U ("ü"), U ("Ü"));
    }

    FractalKeysProcessor& proc;
    struct Knob { std::unique_ptr<juce::Slider> s; std::unique_ptr<juce::Label> l; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> a; };
    std::map<juce::String, Knob> knobs;
    std::map<juce::String, std::pair<std::unique_ptr<juce::ComboBox>, std::unique_ptr<juce::Label>>> combos;
    std::map<juce::String, std::unique_ptr<juce::ToggleButton>> toggles;
    juce::TextButton newTones, surprise, apply;
    juce::Rectangle<int> circlePanel, formPanel, gravPanel, ballPanel, rollPanel;
    juce::Rectangle<float> circle, roll;
    float dragStartAngle = -1000.0f;
    int dragStartRot = 0;
    bool dragShapeB = false;
    bool editing = false;
    juce::uint32 lastTouch = 0;
    juce::String status { juce::String::fromUTF8 ("Dreh an einem Regler – die Geometrie wird sofort zum Pattern. Gesperrte Noten bleiben.") };
    int seenStep = -2; uint64_t seenHash = 0;

    juce::Slider& knob (const char* id) { return *knobs[id].s; }

    void addKnob (const char* id, const juce::String& name)
    {
        Knob k;
        k.s = std::make_unique<juce::Slider> (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow);
        k.s->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 78, 16);
        k.s->setColour (juce::Slider::rotarySliderFillColourId, Design::C::accent);
        k.a = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, *k.s);
        auto* sl = k.s.get();
        sl->onDragStart = [this] { beginTouch(); };
        sl->onValueChange = [this, sl, id]
        {
            if (! sl->isMouseOverOrDragging()) return;   // nur echte Bewegungen (nicht Automation/Laden)
            beginTouch();
            proc.applyOrbit (false, false);
            afterTouch (juce::String (proc.apvts.getParameter (id)->getName (64)).fromFirstOccurrenceOf (": ", false, false) + ": " + sl->getTextFromValue (sl->getValue()));
        };
        k.l = std::make_unique<juce::Label> (juce::String (id) + "_l", name);
        k.l->setFont (Design::T::font (Design::T::label));
        k.l->setJustificationType (juce::Justification::centred);
        k.l->setColour (juce::Label::textColourId, Design::C::textDim);
        addAndMakeVisible (*k.s); addAndMakeVisible (*k.l);
        knobs[id] = std::move (k);
    }
    void addCombo (const char* id, const juce::String& name)
    {
        auto box = std::make_unique<juce::ComboBox>();
        if (auto* ch = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id))) box->addItemList (ch->choices, 1);
        auto* bx = box.get();
        box->onChange = [this, bx, id]
        {
            const int idx = bx->getSelectedItemIndex();
            if (idx < 0 || idx == proc.param (id)) return;
            beginTouch(); setParam (id, (float) idx); proc.applyOrbit (false, false);
            afterTouch (paramName (id) + ": " + bx->getText());
        };
        auto lab = std::make_unique<juce::Label> (juce::String (id) + "_l", name);
        lab->setFont (Design::T::font (Design::T::label));
        lab->setColour (juce::Label::textColourId, Design::C::textDim);
        addAndMakeVisible (*box); addAndMakeVisible (*lab);
        combos[id] = { std::move (box), std::move (lab) };
    }
    void addToggle (const char* id, const juce::String& text)
    {
        auto b = std::make_unique<juce::ToggleButton> (text);
        auto* bp = b.get();
        b->onClick = [this, bp, id]
        {
            beginTouch(); setParam (id, bp->getToggleState() ? 1.0f : 0.0f); proc.applyOrbit (false, false);
            afterTouch (bp->getButtonText() + (bp->getToggleState() ? U (": an") : U (": aus")));
        };
        addAndMakeVisible (*b);
        toggles[id] = std::move (b);
    }
    juce::String paramName (const char* id) const
    {
        if (auto* p = proc.apvts.getParameter (id)) return p->getName (64).fromFirstOccurrenceOf (": ", false, false);
        return {};
    }
    void placeKnob (const char* id, juce::Rectangle<int> r)
    {
        auto& k = knobs[id];
        k.l->setBounds (r.removeFromTop (16));
        k.s->setBounds (r);
    }
    void placeCombo (const char* id, juce::Rectangle<int> r)
    {
        auto& c = combos[id];
        c.second->setBounds (r.removeFromTop (16));
        c.first->setBounds (r.removeFromTop (26));
    }
    void setParam (const char* id, float v)
    {
        if (auto* p = proc.apvts.getParameter (id)) { p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 (v)); p->endChangeGesture(); }
    }
    void syncFromParams()
    {
        for (auto& [id, c] : combos) if (c.first->getSelectedItemIndex() != proc.param (id.toRawUTF8())) c.first->setSelectedItemIndex (proc.param (id.toRawUTF8()), juce::dontSendNotification);
        for (auto& [id, t] : toggles) if (t->getToggleState() != proc.flag (id.toRawUTF8())) t->setToggleState (proc.flag (id.toRawUTF8()), juce::dontSendNotification);
    }

    // Eine Bewegung = ein Rückgängig-Schritt: vor der ersten Änderung merken, nach 0,45 s Ruhe abschließen
    void beginTouch()
    {
        if (! editing) { proc.beginNoteEdit(); editing = true; }
        lastTouch = juce::Time::getMillisecondCounter();
    }
    void afterTouch (const juce::String& msg)
    {
        lastTouch = juce::Time::getMillisecondCounter();
        const auto pat = proc.getPattern();
        status = msg + U ("   ·   ") + juce::String (psy::orbit::noteCount (pat)) + U (" Noten, ") + juce::String (pat.length() / 16) + (pat.length() / 16 == 1 ? U (" Takt") : U (" Takte"));
        if (onInfo) onInfo (msg);
        repaint();
    }
    void timerCallback() override
    {
        if (editing && juce::Time::getMillisecondCounter() - lastTouch > 450) { proc.endNoteEdit(); editing = false; }
        syncFromParams();
        // neu zeichnen bei Playhead-Bewegung oder Änderung von außen (Automation, Rückgängig)
        const int st = proc.playingStep.load();
        uint64_t h = 1469598103934665603ull;
        for (auto* id : { "orbCorners", "orbRot", "orbCorners2", "orbRot2", "orbPrec", "orbTones", "orbBall", "orbBars", "orbBallUp", "orbKickFree", "root", "scale" })
            h = (h ^ (uint64_t) (proc.param (id) + 31)) * 1099511628211ull;
        for (auto* id : { "orbGravity", "orbEnergy", "orbLen" }) h = (h ^ (uint64_t) std::lround (proc.value (id) * 1000.0f)) * 1099511628211ull;
        h ^= (uint64_t) proc.patternVersion.load() * 0x9e3779b97f4a7c15ull;
        if (st != seenStep || h != seenHash) { seenStep = st; seenHash = h; repaint(); }
    }

    void surpriseMe()
    {
        auto& rnd = juce::Random::getSystemRandom();
        static const int formA[] = { 3, 5, 7, 9, 11, 13, 6, 10, 12 };
        static const int formB[] = { 0, 0, 0, 3, 4, 5, 2, 7 };
        beginTouch();
        setParam ("orbCorners", (float) formA[rnd.nextInt (9)]);
        setParam ("orbRot", (float) rnd.nextInt (16));
        setParam ("orbCorners2", (float) formB[rnd.nextInt (8)]);
        setParam ("orbRot2", (float) rnd.nextInt (16));
        setParam ("orbPrec", (float) (rnd.nextInt (3) == 0 ? 1 + rnd.nextInt (3) : 0));
        setParam ("orbGravity", 0.3f + 0.65f * rnd.nextFloat());
        setParam ("orbEnergy", 0.25f + 0.6f * rnd.nextFloat());
        setParam ("orbLen", 0.5f + 0.5f * rnd.nextFloat());
        setParam ("orbTones", (float) (rnd.nextInt (4) == 0 ? 1 : 2));
        setParam ("orbBall", (float) (rnd.nextInt (3) == 0 ? 1 + rnd.nextInt (2) : 0));
        setParam ("orbBallUp", rnd.nextInt (4) == 0 ? 1.0f : 0.0f);
        setParam ("orbKickFree", rnd.nextBool() ? 1.0f : 0.0f);
        proc.applyOrbit (true, false);
        syncFromParams();
        const int a = proc.param ("orbCorners"), b = proc.param ("orbCorners2");
        afterTouch (U ("Überraschung: ") + U (psy::orbit::shapeName (a)) + (b > 0 ? U (" + ") + U (psy::orbit::shapeName (b)) : juce::String()));
    }

    // ---- Zeichnen ----
    static void section (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& title)
    {
        using namespace Design;
        if (r.isEmpty()) return;
        if (hw()) { HW::section (g, r, title, 30); return; }   // Titel kommen schon in Großbuchstaben (auch Umlaute)
        const auto rf = r.toFloat();
        g.setColour (C::surface);
        g.fillRoundedRectangle (rf, S::rPanel);
        g.setColour (C::border);
        g.drawHorizontalLine (r.getY() + 30, rf.getX() + 10.0f, rf.getRight() - 10.0f);
        g.drawRoundedRectangle (rf.reduced (0.5f), S::rPanel, 1.0f);
        g.setColour (C::accent);
        g.fillEllipse (rf.getX() + 12.0f, rf.getY() + 12.5f, 5.0f, 5.0f);
        g.setColour (C::textDim);
        g.setFont (T::font (11.0f, true).withExtraKerningFactor (0.14f));
        g.drawText (title, r.getX() + 24, r.getY() + 4, r.getWidth() - 36, 22, juce::Justification::centredLeft);
    }

    float angleAt (juce::Point<float> p) const
    {
        const auto c = circle.getCentre();
        return std::atan2 (p.y - c.y, p.x - c.x);
    }
    // Winkel eines Platzes (0 = oben, im Uhrzeigersinn), t in Sechzehnteln (auch Bruchteile)
    juce::Point<float> onRing (float t, float radius) const
    {
        const float a = juce::MathConstants<float>::twoPi * t / 16.0f - juce::MathConstants<float>::halfPi;
        return circle.getCentre() + juce::Point<float> (std::cos (a), std::sin (a)) * radius;
    }

    void drawCircle (juce::Graphics& g)
    {
        using namespace Design;
        const auto s = proc.orbitSettings();
        const auto key = proc.currentKey();
        const int n = key.size();
        const auto pat = psy::orbit::build (s, n);   // Vorschau = exakt das, was die Geometrie ins Pattern schreibt
        const float R = circle.getWidth() * 0.5f;
        const auto ctr = circle.getCentre();
        const float ring = R * 0.86f;

        // Hintergrund: weiches Leuchten, Ringe für die Tonhöhe
        g.setGradientFill (juce::ColourGradient (C::accent.withAlpha (0.07f), ctr.x, ctr.y, C::bg.withAlpha (0.0f), ctr.x + R, ctr.y, true));
        g.fillEllipse (circle);
        const float rRoot = R * 0.50f;
        const float perDeg = R * 0.30f / (float) std::max (1, 2 * n);
        auto radiusFor = [&] (int deg) { return juce::jlimit (R * 0.14f, R * 0.80f, rRoot + (float) deg * perDeg); };
        g.setColour (C::track);
        for (int o = -1; o <= 2; ++o)
        {
            const float rr = radiusFor (o * n);
            if (o == 0) continue;
            g.drawEllipse (juce::Rectangle<float> (rr * 2, rr * 2).withCentre (ctr), 0.8f);
        }
        {   // Grundton-Ring (gestrichelt) = Zentrum der Schwerkraft
            juce::Path p; p.addEllipse (juce::Rectangle<float> (rRoot * 2, rRoot * 2).withCentre (ctr));
            juce::Path d; const float dash[] = { 4.0f, 5.0f };
            juce::PathStrokeType (1.2f).createDashedStroke (d, p, dash, 2);
            g.setColour (C::textDim.withAlpha (0.55f)); g.fillPath (d);
            g.setFont (T::font (T::caption));
            g.drawText (U ("Grundton"), juce::Rectangle<float> (80, 14).withCentre (ctr.translated (0, -rRoot - 9)), juce::Justification::centred);
        }

        // äußerer Ring mit 16 Punkten, Kicks auf 1–4
        g.setColour (C::borderStrong);
        g.drawEllipse (juce::Rectangle<float> (ring * 2, ring * 2).withCentre (ctr), 1.2f);
        for (int i = 0; i < 16; ++i)
        {
            const bool beat = i % 4 == 0;
            const auto p = onRing ((float) i, ring);
            g.setColour (beat ? C::textDim : C::track.brighter (0.3f));
            const float d = beat ? 7.0f : 3.5f;
            g.fillEllipse (juce::Rectangle<float> (d, d).withCentre (p));
            if (beat)
            {
                g.setFont (T::font (T::caption, true));
                g.setColour (C::textMute);
                g.drawText (juce::String (i / 4 + 1), juce::Rectangle<float> (20, 14).withCentre (onRing ((float) i, ring + 16.0f)), juce::Justification::centred);
            }
        }

        // Ball-Bereich auf dem Ring
        const int ballLen = s.ball == 1 ? 8 : s.ball == 2 ? 16 : 0;
        if (ballLen > 0)
        {
            juce::Path arc;
            const float a0 = juce::MathConstants<float>::twoPi * (float) (16 - ballLen) / 16.0f, a1 = juce::MathConstants<float>::twoPi;
            arc.addCentredArc (ctr.x, ctr.y, ring + 7.0f, ring + 7.0f, 0.0f, a0, a1, true);
            g.setColour (C::accent.withAlpha (0.55f));
            g.strokePath (arc, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // Formen: spätere Takte (Präzession) als Schatten, Takt 1 kräftig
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
        for (int b = s.bars - 1; b >= 1; --b)
            if (s.precess != 0)
            {
                g.setColour (C::accent.withAlpha (0.10f + 0.06f / (float) b));
                g.strokePath (polygon (psy::orbit::cornerPositions (s.corners, psy::orbit::rotationA (s, b))), juce::PathStrokeType (1.0f));
            }
        const auto posA = psy::orbit::cornerPositions (s.corners, psy::orbit::rotationA (s, 0));
        const auto pA = polygon (posA);
        g.setColour (C::accent.withAlpha (0.10f)); g.fillPath (pA);
        g.setColour (C::accent.withAlpha (0.85f)); g.strokePath (pA, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        std::vector<int> posB;
        if (s.corners2 > 0)
        {
            posB = psy::orbit::cornerPositions (s.corners2, psy::orbit::rotationB (s, 0));
            juce::Path d; const float dash[] = { 6.0f, 4.0f };
            juce::PathStrokeType (1.6f).createDashedStroke (d, polygon (posB), dash, 2);
            g.setColour (activeSkin().accentLight.withAlpha (0.8f)); g.fillPath (d);
        }

        // Ecken (Takt 1): Kreuzung beider Formen = Ring
        const int step = proc.playingStep.load();
        const int len = pat.length();
        const int nowInBar = (step >= 0 && len > 0) ? step % len % 16 : -1;
        for (int p : posA)
        {
            const bool cross = std::find (posB.begin(), posB.end(), p) != posB.end();
            const auto q = onRing ((float) p, ring);
            const bool hot = p == nowInBar;
            g.setColour (hot ? C::play : C::accent);
            g.fillEllipse (juce::Rectangle<float> (hot ? 13.0f : 10.0f, hot ? 13.0f : 10.0f).withCentre (q));
            if (cross) { g.setColour (C::text); g.drawEllipse (juce::Rectangle<float> (17, 17).withCentre (q), 1.4f); }
        }
        for (int p : posB)
            if (std::find (posA.begin(), posA.end(), p) == posA.end())
            {
                const auto q = onRing ((float) p, ring);
                g.setColour (p == nowInBar ? C::play : activeSkin().accentLight);
                g.drawEllipse (juce::Rectangle<float> (10, 10).withCentre (q), 2.0f);
            }

        // Töne als Umlaufbahn: Abstand zur Mitte = Tonhöhe, Linie = Reihenfolge
        juce::Path orbitPath;
        bool first = true;
        struct Dot { juce::Point<float> p; int idx; int bar; bool roll; };
        std::vector<Dot> dots;
        for (int i = 0; i < len; ++i)
        {
            const auto& st = pat.steps[(size_t) i];
            if (! st.on) continue;
            const auto q = onRing ((float) (i % 16) + 0.0f, radiusFor (st.degree));
            dots.push_back ({ q, i, i / 16, std::abs (st.ratchet) > 1 });
            if (first) { orbitPath.startNewSubPath (q); first = false; }
            else orbitPath.lineTo (q);
        }
        if (! dots.empty()) orbitPath.lineTo (dots.front().p);
        g.setColour (activeSkin().accentLight.withAlpha (0.22f));
        g.strokePath (orbitPath, juce::PathStrokeType (1.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        for (auto& d : dots)
        {
            const bool hot = step >= 0 && len > 0 && d.idx == step % len;
            const float sz = hot ? 11.0f : 6.5f;
            if (hot)
            {
                g.setColour (C::play.withAlpha (0.25f));
                g.fillEllipse (juce::Rectangle<float> (24, 24).withCentre (d.p));
            }
            g.setColour (hot ? C::play : C::text.withAlpha (d.bar == 0 ? 0.95f : 0.55f));
            g.fillEllipse (juce::Rectangle<float> (sz, sz).withCentre (d.p));
            if (d.roll) { g.setColour (C::text.withAlpha (0.7f)); g.drawEllipse (juce::Rectangle<float> (sz + 5, sz + 5).withCentre (d.p), 1.0f); }
        }

        // Playhead: Zeiger von der Mitte
        if (nowInBar >= 0)
        {
            g.setColour (C::play.withAlpha (0.7f));
            g.drawLine (juce::Line<float> (ctr, onRing ((float) nowInBar, ring)), 1.5f);
        }

        // Mitte: Name der Form(en)
        g.setColour (C::bg.withAlpha (0.75f));
        g.fillEllipse (juce::Rectangle<float> (R * 0.40f, R * 0.40f).withCentre (ctr));
        g.setColour (C::text);
        g.setFont (T::font (std::max (13.0f, R * 0.075f), true));
        g.drawFittedText (upper (U (psy::orbit::shapeName (s.corners))), juce::Rectangle<int> ((int) (R * 0.36f), 22).withCentre (ctr.translated (0, s.corners2 > 0 ? -12.0f : -6.0f).toInt()), juce::Justification::centred, 1);
        g.setColour (C::textDim);
        g.setFont (T::font (T::caption));
        juce::String sub = juce::String (posA.size()) + U (" Schläge");
        if (s.corners2 > 0) sub = U ("+ ") + U (psy::orbit::shapeName (s.corners2));
        g.drawFittedText (sub, juce::Rectangle<int> ((int) (R * 0.36f), 16).withCentre (ctr.translated (0, 10.0f).toInt()), juce::Justification::centred, 1);
        float yLine = 24.0f;
        if (s.corners2 > 0)
        {
            g.drawFittedText (juce::String (psy::orbit::hitsForBar (s, 0).size()) + U (" Schläge"), juce::Rectangle<int> ((int) (R * 0.36f), 16).withCentre (ctr.translated (0, yLine).toInt()), juce::Justification::centred, 1);
            yLine += 14.0f;
        }
        if (ballLen > 0)
        {
            g.setColour (C::accent);
            g.drawFittedText (s.ball == 1 ? U ("Ball: ½ Takt") : U ("Ball: 1 Takt"), juce::Rectangle<int> ((int) (R * 0.36f), 16).withCentre (ctr.translated (0, yLine).toInt()), juce::Justification::centred, 1);
        }
    }

    void drawRoll (juce::Graphics& g)
    {
        using namespace Design;
        if (roll.isEmpty()) return;
        const auto pat = proc.getPattern();   // was wirklich spielt (inkl. gesperrter Noten / Handarbeit)
        const int len = std::max (1, pat.length());
        HW::inset (g, roll, 3.0f);
        int lo = 1000, hi = -1000;
        for (auto& st : pat.steps) if (st.on) { lo = std::min (lo, st.degree); hi = std::max (hi, st.degree); }
        if (hi < lo) { lo = 0; hi = 0; }
        lo -= 1; hi += 1;
        const float cw = roll.getWidth() / (float) len, rh = roll.getHeight() / (float) std::max (1, hi - lo + 1);
        // Takt- und Beat-Linien
        for (int i = 0; i <= len; i += 4)
        {
            g.setColour (i % 16 == 0 ? C::borderStrong : C::track.withAlpha (0.6f));
            g.drawVerticalLine ((int) (roll.getX() + i * cw), roll.getY(), roll.getBottom());
        }
        {   // Grundton-Zeile
            const float y = roll.getBottom() - (float) (0 - lo + 1) * rh;
            g.setColour (C::accent.withAlpha (0.08f));
            g.fillRect (juce::Rectangle<float> (roll.getX(), y, roll.getWidth(), rh));
        }
        const int step = proc.playingStep.load();
        for (int i = 0; i < len; ++i)
        {
            const auto& st = pat.steps[(size_t) i];
            if (! st.on) continue;
            const float y = roll.getBottom() - (float) (st.degree - lo + 1) * rh;
            auto r = juce::Rectangle<float> (roll.getX() + i * cw + 1.0f, y + 1.0f, std::max (2.0f, (float) st.gate * cw - 2.0f), std::max (2.0f, rh - 2.0f));
            const bool hot = step >= 0 && i == step % len;
            g.setColour (hot ? C::play : st.locked ? C::play.withAlpha (0.7f) : C::accent);
            g.fillRoundedRectangle (r, 2.0f);
            if (std::abs (st.ratchet) > 1) { g.setColour (C::bg.withAlpha (0.8f)); g.drawVerticalLine ((int) r.getCentreX(), r.getY(), r.getBottom()); }
        }
        if (step >= 0)
        {
            g.setColour (C::play.withAlpha (0.5f));
            g.drawVerticalLine ((int) (roll.getX() + (float) (step % len) * cw), roll.getY(), roll.getBottom());
        }
    }
};
