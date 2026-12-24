#pragma once
// 24.12.2026: Seite XYZ-PAD – ein Punkt im Raum steuert drei MIDI-CCs (z. B. Serum: Wavetable-Position, Filter, FX).
// Links das Pad (Weltraum): X = links/rechts, Y = unten/oben, Z = Mausrad (Größe des Sterns). Der Punkt zieht eine
// Milchstraße hinter sich her. Rechts: Bewegung (Hand, Kreis, Lissajous, Planet, Sterne), Tempo im Songtempo, Größe, Form,
// die drei Achsen mit CC-Nummer und „LERNEN“ (nur diese Achse sendet – für MIDI-Learn im Synth).
// STERNE: Kugel wegschleudern, Sterne einsammeln – die eingesammelten Sterne werden in ihrer Reihenfolge zur Bahn.
// Kern: src/core/XyzPad.h (Test tests/xyzpad_test.cpp). Die Seite liegt über dem aktiven Modul, das Pattern spielt weiter.
#include "PluginProcessor.h"
#include "Design.h"
#include "ParamTag.h"
#include "Tooltips.h"

class XyzPadView : public juce::Component, private juce::Timer
{
public:
    explicit XyzPadView (FractalKeysProcessor& p) : proc (p)
    {
        setOpaque (true);
        setComponentID ("xyzPad");
        using APVTS = juce::AudioProcessorValueTreeState;

        onSwitch.setButtonText (U ("XYZ-PAD AN"));
        onAtt = fkAttach<APVTS::ButtonAttachment> (proc.apvts, "xyzOn", onSwitch);
        onSwitch.onClick = [this] { info (onSwitch.getToggleState() ? U ("XYZ-Pad an – X, Y und Z gehen als MIDI-CC an deinen Synth.") : U ("XYZ-Pad aus – es wird nichts gesendet.")); };
        addAndMakeVisible (onSwitch);

        for (int i = 0; i < psy::xyz::numModes; ++i)
        {
            auto& b = modeBtn[(size_t) i];
            b.setButtonText (U (psy::xyz::modeName (i)));
            b.setClickingTogglesState (false);
            b.onClick = [this, i] { setParam ("xyzMode", (float) i); modeInfo (i); };
            addAndMakeVisible (b);
        }
        modeBtn[0].setTooltip (U ("HAND: der Punkt bleibt, wo du ihn hinziehst. Mausrad = Z. Lässt sich in Cubase automatisieren."));
        modeBtn[1].setTooltip (U ("KREIS: der Punkt kreist im Songtempo. „Form“ macht aus dem Kreis eine schräge Ellipse."));
        modeBtn[2].setTooltip (U ("LISSAJOUS: Schleifen aus zwei Schwingungen. „Form“ wählt das Verhältnis (1:2, 2:3, 3:4 …)."));
        modeBtn[3].setTooltip (U ("PLANET: ein Planet mit Mond – es entstehen Rosetten. „Form“ wählt die Zahl der Blätter."));
        modeBtn[4].setTooltip (U ("STERNE: Kugel wegschleudern und Sterne einsammeln. Die eingesammelten Sterne werden deine Bahn."));

        addKnob ("xyzSize", U ("Größe"));
        addKnob ("xyzShape", U ("Form"));
        addKnob ("xyzZMove", U ("Z-Tiefe"));
        addKnob ("xyzGlide", U ("Glätten"));
        for (auto* id : { "xyzSize", "xyzZMove", "xyzGlide" })
            knobs[id].s->textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (v * 100.0)) + " %"; };
        knobs["xyzShape"].s->textFromValueFunction = [this] (double v) { return shapeText ((float) v); };
        for (auto& [id, k] : knobs) k.s->updateText();

        if (auto* ch = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter ("xyzRate"))) rateBox.addItemList (ch->choices, 1);
        rateAtt = fkAttach<APVTS::ComboBoxAttachment> (proc.apvts, "xyzRate", rateBox);
        addAndMakeVisible (rateBox);
        rateLabel.setText (U ("Eine Runde dauert"), juce::dontSendNotification);
        rateLabel.setFont (Design::T::font (Design::T::label));
        rateLabel.setColour (juce::Label::textColourId, Design::C::textDim);
        addAndMakeVisible (rateLabel);

        static const char* centreIds[3] = { "xyzX", "xyzY", "xyzZ" };
        static const char* ccIds[3] = { "xyzCcX", "xyzCcY", "xyzCcZ" };
        for (int i = 0; i < 3; ++i)
        {
            auto& a = axis[(size_t) i];
            a.centre.setSliderStyle (juce::Slider::LinearHorizontal);
            a.centre.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            a.centreAtt = fkAttach<APVTS::SliderAttachment> (proc.apvts, centreIds[i], a.centre);
            a.cc.setSliderStyle (juce::Slider::LinearBar);
            a.cc.setMouseDragSensitivity (320);
            a.ccAtt = std::make_unique<APVTS::SliderAttachment> (proc.apvts, ccIds[i], a.cc);
            a.cc.textFromValueFunction = [] (double v) { const int n = (int) std::lround (v); return n <= 0 ? juce::String ("aus") : "CC " + juce::String (n); };
            a.cc.valueFromTextFunction = [] (const juce::String& t) { return (double) t.retainCharacters ("0123456789").getIntValue(); };
            a.cc.updateText();
            a.learn.setButtonText (U ("LERNEN"));
            a.learn.setClickingTogglesState (false);
            a.learn.onClick = [this, i] { toggleLearn (i); };
            a.learn.setTooltip (U ("Für MIDI-Learn im Synth: nur diese Achse sendet und wandert langsam hin und her. Stoppt nach 10 Sekunden von selbst."));
            if (const char* t = fk::tooltipFor (centreIds[i])) a.centre.setTooltip (U (t));
            if (const char* t = fk::tooltipFor (ccIds[i])) a.cc.setTooltip (U (t));
            addAndMakeVisible (a.centre); addAndMakeVisible (a.cc); addAndMakeVisible (a.learn);
        }

        newStars.setButtonText (U ("✦  NEUE STERNE"));
        newStars.setTooltip (U ("Neues Sternenfeld. Deine Bahn beginnt von vorn."));
        newStars.onClick = [this] { newField (true); };
        clearRoute.setButtonText (U ("BAHN LEEREN"));
        clearRoute.setTooltip (U ("Löscht die Bahn – die Sterne liegen wieder frei."));
        clearRoute.onClick = [this] { route = {}; proc.setXyzRoute (route); curve.build (route); game.got.fill (false); game.flying = false; pathDirty = true; info (U ("Bahn geleert – schleuder die Kugel und sammle neue Sterne.")); };
        surprise.setButtonText (U ("🎲  ÜBERRASCH MICH"));
        surprise.setTooltip (U ("Würfelt eine neue Bewegung: Art, Form und Größe."));
        surprise.onClick = [this] { surpriseMe(); };
        for (auto* b : { &newStars, &clearRoute, &surprise }) addAndMakeVisible (*b);

        for (auto& [id, k] : knobs) if (const char* t = fk::tooltipFor (id.toStdString())) k.s->setTooltip (U (t));
        if (const char* t = fk::tooltipFor ("xyzRate")) rateBox.setTooltip (U (t));
        if (const char* t = fk::tooltipFor ("xyzOn")) onSwitch.setTooltip (U (t));

        route = proc.xyzRoute();
        curve.build (route);
        seed = (uint32_t) (int) proc.apvts.state.getProperty ("xyzSeed", 7);
        newField (false);
        lastTick = juce::Time::getMillisecondCounterHiRes();
        startTimerHz (30);
    }

    ~XyzPadView() override { proc.xyzLearnAxis = -1; endGesture(); }

    std::function<void (const juce::String&)> onInfo;   // Hinweiszeile im Editor

    // ---- Aufteilung ----
    void resized() override
    {
        auto r = getLocalBounds();
        const int side = juce::jlimit (300, 760, std::min (r.getHeight(), r.getWidth() - 430));
        padPanel = r.removeFromLeft (side);
        r.removeFromLeft (Design::S::betweenZones - 8);
        auto inner = padPanel.reduced (12).withTrimmedTop (30).withTrimmedBottom (20);
        zBar = inner.removeFromRight (16).toFloat();
        inner.removeFromRight (10);
        const int d = std::min (inner.getWidth(), inner.getHeight());
        pad = inner.withSizeKeepingCentre (d, d).toFloat();
        zBar = zBar.withY (pad.getY()).withHeight (pad.getHeight()).withX (pad.getRight() + 10.0f);
        bgImage = {};

        onSwitch.setBounds (padPanel.getRight() - 150, padPanel.getY() + 3, 138, 24);

        movePanel = r.removeFromTop (30 + 8 + 28 + 10 + 86 + 10);
        r.removeFromTop (8);
        axisPanel = r.removeFromTop (30 + 8 + 3 * 34 + 6);
        r.removeFromTop (8);
        starPanel = r.removeFromTop (30 + 8 + 30 + 10 + 44);
        r.removeFromTop (8);
        helpPanel = r;

        {
            auto c = movePanel.reduced (12, 0).withTrimmedTop (30 + 8);
            auto row = c.removeFromTop (28);
            const int w = (row.getWidth() - 4 * 4) / 5;
            for (int i = 0; i < psy::xyz::numModes; ++i) { modeBtn[(size_t) i].setBounds (i == 4 ? row : row.removeFromLeft (w)); row.removeFromLeft (4); }
            c.removeFromTop (10);
            auto krow = c.removeFromTop (86);
            auto rate = krow.removeFromLeft (128);
            rateLabel.setBounds (rate.removeFromTop (16));
            rate.removeFromTop (12);
            rateBox.setBounds (rate.removeFromTop (26));
            krow.removeFromLeft (8);
            const int kw = krow.getWidth() / 4;
            for (auto* id : { "xyzSize", "xyzShape", "xyzZMove", "xyzGlide" }) placeKnob (id, krow.removeFromLeft (kw));
        }
        {
            auto c = axisPanel.reduced (12, 0).withTrimmedTop (30 + 8);
            for (int i = 0; i < 3; ++i)
            {
                auto row = c.removeFromTop (30);
                c.removeFromTop (4);
                auto& a = axis[(size_t) i];
                a.chip = row.removeFromLeft (26);
                row.removeFromLeft (6);
                a.learn.setBounds (row.removeFromRight (64).reduced (0, 3));
                row.removeFromRight (6);
                a.cc.setBounds (row.removeFromRight (64).reduced (0, 3));
                row.removeFromRight (8);
                a.meter = row.removeFromRight (92).reduced (0, 9);
                row.removeFromRight (8);
                a.centre.setBounds (row.reduced (0, 3));
            }
        }
        {
            auto c = starPanel.reduced (12, 0).withTrimmedTop (30 + 8);
            auto row = c.removeFromTop (30);
            const int w = (row.getWidth() - 16) / 3;
            newStars.setBounds (row.removeFromLeft (w)); row.removeFromLeft (8);
            clearRoute.setBounds (row.removeFromLeft (w)); row.removeFromLeft (8);
            surprise.setBounds (row);
            c.removeFromTop (8);
            starText = c;
        }
        pathDirty = true;
    }

    // ---- Zeichnen ----
    void paint (juce::Graphics& g) override
    {
        using namespace Design;
        g.fillAll (C::bg);
        section (g, padPanel, U ("XYZ-PAD  ·  DREI ACHSEN FÜR DEINEN SYNTH"));
        section (g, movePanel, U ("BEWEGUNG"));
        section (g, axisPanel, U ("ACHSEN  →  MIDI-CC"));
        section (g, starPanel, U ("STERNE & WÜRFEL"));
        section (g, helpPanel, U ("SO KOMMT ES IN SERUM AN"));

        drawPad (g);
        drawZBar (g);
        drawAxisRows (g);

        g.setColour (C::textMute);
        g.setFont (T::font (T::caption));
        g.drawFittedText (padHint(), padPanel.withTop (padPanel.getBottom() - 22).reduced (12, 0), juce::Justification::centred, 1);

        g.setColour (C::textDim);
        g.setFont (T::font (T::body));
        g.drawFittedText (starLine(), starText, juce::Justification::topLeft, 2);

        auto h = helpPanel.reduced (12, 0).withTrimmedTop (30 + 8).withTrimmedBottom (8);
        g.setFont (T::font (T::body));
        static const char* steps[] = {
            "1.  XYZ-Pad einschalten (oben am Pad). Die Noten und die drei CCs laufen über dieselbe MIDI-Spur.",
            "2.  In Serum: Rechtsklick auf einen Regler (z. B. WT POS) → „MIDI Learn“.",
            "3.  Hier bei der Achse auf LERNEN klicken – nur diese Achse sendet. Fertig, nächste Achse.",
            "Mittelpunkt + Größe = in welchem Bereich sich der Regler im Synth bewegt." };
        for (int i = 0; i < 4 && h.getHeight() >= 18; ++i)
        {
            g.setColour (i == 3 ? C::textMute : C::textDim);
            g.drawFittedText (U (steps[i]), h.removeFromTop (i == 3 ? 30 : 34), juce::Justification::topLeft, 2);
        }
    }

    // ---- Pad bedienen ----
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (! pad.contains (e.position)) return;
        dragging = true;
        if (mode() == psy::xyz::Sterne)
        {
            aiming = true;
            aimFrom = shown;   // die Kugel startet am Punkt
            aimTo = toNorm (e.position);
        }
        else
        {
            beginGesture();
            movePointTo (e.position);
        }
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! dragging) return;
        if (aiming) { aimTo = toNorm (e.position); repaint (padPanel); }
        else movePointTo (e.position);
    }
    void mouseUp (const juce::MouseEvent&) override
    {
        if (aiming)
        {
            const auto v = aimVelocity();
            if (std::hypot (v.x, v.y) > 0.06f)
            {
                if (game.remaining() == 0) newField (true);
                game.shoot ({ aimFrom.x, aimFrom.y }, v);
                ballTrailN = 0;
                info (U ("Kugel fliegt – jeder Stern, den sie trifft, kommt in deine Bahn."));
            }
            aiming = false;
        }
        dragging = false;
        endGesture();
        repaint (padPanel);
    }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (! pad.contains (e.position) || mode() == psy::xyz::Sterne) return;
        beginGesture();
        setRaw ("xyzX", 0.5f); setRaw ("xyzY", 0.5f); setRaw ("xyzZ", 0.5f);
        endGesture();
        info (U ("Mittelpunkt zurück in die Mitte."));
    }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        if (! pad.contains (e.position) && ! zBar.expanded (8.0f).contains (e.position)) { Component::mouseWheelMove (e, w); return; }
        if (std::abs (w.deltaY) < 1.0e-6f) return;
        const float step = (w.deltaY > 0 ? 1.0f : -1.0f) * (e.mods.isShiftDown() ? 0.01f : 0.04f);
        const float z = juce::jlimit (0.0f, 1.0f, proc.apvts.getRawParameterValue ("xyzZ")->load() + step);
        setParam ("xyzZ", z);
        info (U ("Z: ") + juce::String (juce::roundToInt (z * 100.0f)) + " %");
    }

private:
    FractalKeysProcessor& proc;
    static juce::String U (const char* s) { return juce::String::fromUTF8 (s); }

    struct Knob { std::unique_ptr<juce::Slider> s; std::unique_ptr<juce::Label> l; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> a; };
    std::map<juce::String, Knob> knobs;
    struct Axis
    {
        juce::Slider centre, cc;
        juce::TextButton learn;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> centreAtt, ccAtt;
        juce::Rectangle<int> chip, meter;
    };
    std::array<Axis, 3> axis;
    std::array<juce::TextButton, psy::xyz::numModes> modeBtn;
    juce::ToggleButton onSwitch;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> onAtt;
    juce::ComboBox rateBox;
    juce::Label rateLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> rateAtt;
    juce::TextButton newStars, clearRoute, surprise;

    juce::Rectangle<int> padPanel, movePanel, axisPanel, starPanel, helpPanel, starText;
    juce::Rectangle<float> pad, zBar;
    juce::Image bgImage;
    int bgSkinHash = 0;

    // Zustand der Anzeige
    psy::xyz::Route route;
    psy::xyz::RouteCurve curve;
    psy::xyz::Game game;
    uint32_t seed = 7;
    psy::xyz::P3 shown;                     // wo der Punkt gerade gezeichnet wird
    double previewBeat = 0.0, lastTick = 0.0;
    float twinkle = 0.0f;
    bool dragging = false, aiming = false, gesture = false;
    psy::xyz::P3 aimFrom; psy::xyz::Pt aimTo;
    int learnAxis = -1; double learnUntil = 0.0;

    static constexpr int trailMax = 60;
    std::array<psy::xyz::P3, trailMax> trail {};
    int trailN = 0;
    static constexpr int ballTrailMax = 28;
    std::array<psy::xyz::Pt, ballTrailMax> ballTrail {};
    int ballTrailN = 0;
    struct Burst { psy::xyz::Pt p; float age = 9.0f; uint32_t seed = 0; };
    std::array<Burst, 6> bursts {};
    int burstNext = 0;

    juce::Path motionPath;
    bool pathDirty = true;
    uint64_t pathHash = 0;

    // ---- kleine Helfer ----
    int mode() const { return proc.param ("xyzMode"); }
    void info (const juce::String& t) { if (onInfo) onInfo (t); }
    void setParam (const char* id, float v)
    {
        if (auto* p = proc.apvts.getParameter (id)) { p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 (v)); p->endChangeGesture(); }
    }
    void setRaw (const char* id, float v) { if (auto* p = proc.apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (v)); }
    void beginGesture()
    {
        if (gesture) return;
        gesture = true;
        for (auto* id : { "xyzX", "xyzY", "xyzZ" }) if (auto* p = proc.apvts.getParameter (id)) p->beginChangeGesture();
    }
    void endGesture()
    {
        if (! gesture) return;
        gesture = false;
        for (auto* id : { "xyzX", "xyzY", "xyzZ" }) if (auto* p = proc.apvts.getParameter (id)) p->endChangeGesture();
    }
    juce::Point<float> toPad (float x, float y) const { return { pad.getX() + x * pad.getWidth(), pad.getBottom() - y * pad.getHeight() }; }
    psy::xyz::Pt toNorm (juce::Point<float> p) const
    {
        return { juce::jlimit (0.0f, 1.0f, (p.x - pad.getX()) / std::max (1.0f, pad.getWidth())),
                 juce::jlimit (0.0f, 1.0f, (pad.getBottom() - p.y) / std::max (1.0f, pad.getHeight())) };
    }
    void movePointTo (juce::Point<float> pos)
    {
        const auto n = toNorm (pos);
        setRaw ("xyzX", n.x); setRaw ("xyzY", n.y);
        info ((mode() == psy::xyz::Hand ? U ("X ") : U ("Mittelpunkt  X ")) + juce::String (juce::roundToInt (n.x * 100.0f)) + U (" %  ·  Y ") + juce::String (juce::roundToInt (n.y * 100.0f)) + " %");
    }
    psy::xyz::Pt aimVelocity() const   // Schleuder: je weiter weggezogen, desto schneller – Schuss geht in die Gegenrichtung
    {
        return { (aimFrom.x - aimTo.x) * 3.2f, (aimFrom.y - aimTo.y) * 3.2f };
    }
    juce::String shapeText (float v) const
    {
        switch (mode())
        {
            case psy::xyz::Kreis:     return v < 0.02f ? U ("Kreis") : U ("Ellipse ") + juce::String (juce::roundToInt (v * 100.0f)) + " %";
            case psy::xyz::Lissajous: { const auto q = psy::xyz::lissajousRatio (v); return juce::String (q.a) + " : " + juce::String (q.b); }
            case psy::xyz::Planet:    { const int k = psy::xyz::planetMoon (v); return juce::String (std::abs (k - 1)) + (k < 0 ? U (" Schleifen") : U (" Blätter")); }
            default:                  return U ("–");
        }
    }
    void modeInfo (int m)
    {
        static const char* t[] = {
            "HAND: zieh den Punkt, Mausrad = Z. Der Punkt bleibt, wo du ihn hinlegst.",
            "KREIS: der Punkt kreist im Songtempo. Ziehen im Pad verschiebt den Mittelpunkt.",
            "LISSAJOUS: Schleifen – mit „Form“ das Verhältnis wählen.",
            "PLANET: Planet mit Mond – mit „Form“ die Zahl der Blätter wählen.",
            "STERNE: im Pad ziehen und loslassen = Kugel schleudern. Eingesammelte Sterne werden deine Bahn." };
        info (U (t[(size_t) juce::jlimit (0, 4, m)]));
        for (auto& [id, k] : knobs) k.s->updateText();
        pathDirty = true;
    }
    juce::String padHint() const
    {
        if (mode() == psy::xyz::Sterne) return U ("Ziehen und loslassen = Kugel schleudern  ·  Mausrad = Z  ·  jeder getroffene Stern kommt in die Bahn");
        if (mode() == psy::xyz::Hand) return U ("Ziehen = X und Y  ·  Mausrad = Z  ·  Doppelklick = Mitte");
        return U ("Ziehen = Mittelpunkt verschieben  ·  Mausrad = Z  ·  Doppelklick = Mitte");
    }
    juce::String starLine() const
    {
        const int have = game.numStars - game.remaining();
        juce::String s = U ("Bahn: ") + juce::String (route.n) + (route.n == 1 ? U (" Stern") : U (" Sterne"));
        s << U ("   ·   im Feld eingesammelt: ") << have << U (" von ") << game.numStars;
        if (mode() != psy::xyz::Sterne) s << U ("\nBewegung „STERNE“ wählen, dann im Pad die Kugel schleudern.");
        else if (route.n < 2) s << U ("\nAb zwei Sternen läuft der Punkt deine Bahn ab – im Songtempo.");
        else if (route.n >= psy::xyz::maxRoute) s << U ("\nDie Bahn ist voll (12 Sterne). „BAHN LEEREN“ für eine neue.");
        else s << U ("\nDer Punkt fliegt deine Sterne in der Reihenfolge ab, in der du sie getroffen hast.");
        return s;
    }

    void addKnob (const char* id, const juce::String& name)
    {
        Knob k;
        k.s = std::make_unique<juce::Slider> (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow);
        k.s->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 84, 16);
        k.s->setColour (juce::Slider::rotarySliderFillColourId, Design::C::accent);
        k.a = fkAttach<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, *k.s);
        k.l = std::make_unique<juce::Label> (juce::String (id) + "_l", name);
        k.l->setFont (Design::T::font (Design::T::label));
        k.l->setJustificationType (juce::Justification::centred);
        k.l->setColour (juce::Label::textColourId, Design::C::textDim);
        addAndMakeVisible (*k.s); addAndMakeVisible (*k.l);
        knobs[id] = std::move (k);
    }
    void placeKnob (const char* id, juce::Rectangle<int> r)
    {
        auto& k = knobs[id];
        k.l->setBounds (r.removeFromTop (16));
        k.s->setBounds (r);
    }

    void toggleLearn (int i)
    {
        if (learnAxis == i) { learnAxis = -1; proc.xyzLearnAxis = -1; info (U ("Lernen beendet – alle Achsen senden wieder.")); return; }
        static const char* ids[3] = { "xyzCcX", "xyzCcY", "xyzCcZ" };
        if (proc.param (ids[i]) <= 0) { info (U ("Diese Achse ist aus – erst eine CC-Nummer einstellen.")); return; }
        learnAxis = i;
        proc.xyzLearnAxis = i;
        learnUntil = juce::Time::getMillisecondCounterHiRes() + 10000.0;
        static const char* n[3] = { "X", "Y", "Z" };
        info (U ("Nur Achse ") + n[i] + U (" sendet jetzt (CC ") + juce::String (proc.param (ids[i])) + U (") – im Synth „MIDI Learn“ wählen. Stoppt nach 10 Sekunden."));
    }

    void newField (bool fresh)
    {
        if (fresh)
        {
            seed = 1u + (uint32_t) juce::Random::getSystemRandom().nextInt (1 << 30);
            proc.apvts.state.setProperty ("xyzSeed", (int) seed, nullptr);
            route = {};
            proc.setXyzRoute (route);
            curve.build (route);
            info (U ("Neue Sterne – schleuder die Kugel und sammle deine Bahn."));
        }
        game.newField (seed, 9);
        markCollected();
        pathDirty = true;
        ballTrailN = 0;
    }
    void markCollected()   // Sterne, die schon in der Bahn sind, gelten als eingesammelt (z. B. nach dem Laden des Projekts)
    {
        game.got.fill (false);
        for (int i = 0; i < game.numStars; ++i)
            for (int k = 0; k < route.n; ++k)
                if (std::hypot (game.stars[(size_t) i].x - route.p[(size_t) k].x, game.stars[(size_t) i].y - route.p[(size_t) k].y) < 0.002f)
                    game.got[(size_t) i] = true;
    }
    void surpriseMe()
    {
        auto& rnd = juce::Random::getSystemRandom();
        const int m = 1 + rnd.nextInt (3);
        setParam ("xyzMode", (float) m);
        setParam ("xyzShape", (float) rnd.nextInt (8) / 7.0f);
        setParam ("xyzSize", 0.55f + 0.45f * rnd.nextFloat());
        setParam ("xyzZMove", 0.3f + 0.7f * rnd.nextFloat());
        setParam ("xyzRate", (float) (2 + rnd.nextInt (3)));
        setParam ("xyzX", 0.5f); setParam ("xyzY", 0.5f);
        for (auto& [id, k] : knobs) k.s->updateText();
        pathDirty = true;
        info (U ("Neue Bewegung: ") + U (psy::xyz::modeName (m)) + U (" · ") + shapeText (proc.apvts.getRawParameterValue ("xyzShape")->load()));
    }

    // ---- Uhr: Anzeige, Spiel, Lernen ----
    void timerCallback() override
    {
        const double now = juce::Time::getMillisecondCounterHiRes();
        const float dt = (float) juce::jlimit (0.0, 0.1, (now - lastTick) / 1000.0);
        lastTick = now;
        if (isShowing()) advance (dt);
    }

public:
    // Ein Schritt der Anzeige (Uhr ruft das 30-mal pro Sekunde; das Screenshot-Werkzeug ruft es direkt)
    void advance (float dt)
    {
        const double now = juce::Time::getMillisecondCounterHiRes();
        twinkle += dt;

        const int m = mode();
        for (int i = 0; i < psy::xyz::numModes; ++i) modeBtn[(size_t) i].setToggleState (i == m, juce::dontSendNotification);
        for (int i = 0; i < 3; ++i) axis[(size_t) i].learn.setToggleState (learnAxis == i, juce::dontSendNotification);
        knobs["xyzShape"].s->setEnabled (m >= psy::xyz::Kreis && m <= psy::xyz::Planet);
        knobs["xyzSize"].s->setEnabled (m != psy::xyz::Hand);
        knobs["xyzZMove"].s->setEnabled (m != psy::xyz::Hand);
        rateBox.setEnabled (m != psy::xyz::Hand);
        if (learnAxis >= 0 && now > learnUntil) { learnAxis = -1; proc.xyzLearnAxis = -1; info (U ("Lernen beendet – alle Achsen senden wieder.")); }

        // Bahn von außen geändert (Projekt geladen, Preset)
        if (! game.flying)
        {
            const auto r = proc.xyzRoute();
            if (r != route) { route = r; curve.build (route); seed = (uint32_t) (int) proc.apvts.state.getProperty ("xyzSeed", (int) seed); game.newField (seed, 9); markCollected(); pathDirty = true; }
        }

        const auto s = proc.xyzSettings();
        const bool live = proc.flag ("xyzOn") || learnAxis >= 0;
        if (live) shown = { proc.xyzUiX.load(), proc.xyzUiY.load(), proc.xyzUiZ.load() };
        else
        {
            // aus: Vorschau im Tempo des Songs, damit man die Bewegung schon sieht (es wird nichts gesendet)
            previewBeat += (double) dt * proc.tempoForUi() / 60.0;
            shown = psy::xyz::position (s, curve, previewBeat);
        }
        if (trailN < trailMax) trail[(size_t) trailN++] = shown;
        else { std::rotate (trail.begin(), trail.begin() + 1, trail.end()); trail[(size_t) (trailMax - 1)] = shown; ++trailSerial; }   // Staub wandert mit dem Schweif mit, statt zu flimmern
        if (! game.flying && ballTrailN > 0) { std::rotate (ballTrail.begin(), ballTrail.begin() + 1, ballTrail.begin() + ballTrailN); --ballTrailN; }   // Schweif der Kugel verglüht

        // Spiel
        if (game.flying)
        {
            const int hit = game.step (dt);
            if (ballTrailN < ballTrailMax) ballTrail[(size_t) ballTrailN++] = game.ball;
            else { std::rotate (ballTrail.begin(), ballTrail.begin() + 1, ballTrail.end()); ballTrail[(size_t) (ballTrailMax - 1)] = game.ball; }
            if (hit >= 0)
            {
                bursts[(size_t) burstNext] = { game.stars[(size_t) hit], 0.0f, (uint32_t) (hit * 977 + (int) (now)) };
                burstNext = (burstNext + 1) % (int) bursts.size();
                if (route.n < psy::xyz::maxRoute)
                {
                    route.p[(size_t) route.n++] = game.stars[(size_t) hit];
                    proc.setXyzRoute (route);
                    curve.build (route);
                    pathDirty = true;
                    info (route.n < 2 ? U ("Erster Stern! Noch einer, dann läuft deine Bahn.")
                                      : U ("Stern ") + juce::String (route.n) + U (" – deine Bahn hat jetzt ") + juce::String (route.n) + U (" Sterne."));
                }
            }
            if (! game.flying)
            {
                if (game.remaining() == 0) info (U ("Alle Sterne eingesammelt! „NEUE STERNE“ für ein neues Feld – deine Bahn bleibt, bis du sie leerst."));
                else if (route.n == 0) info (U ("Daneben – zieh weiter zurück oder ziel näher an einen Stern."));
            }
        }
        for (auto& b : bursts) b.age += dt;

        // Bahn-Linie neu berechnen, wenn sich etwas geändert hat
        uint64_t h = (uint64_t) 1469598103934665603ull;
        for (float v : { s.x, s.y, s.z, s.size, s.shape, s.zMove }) h = (h ^ (uint64_t) (int64_t) std::lround (v * 2000.0f)) * (uint64_t) 1099511628211ull;
        h = (h ^ (uint64_t) (int64_t) (s.mode * 31 + route.n)) * (uint64_t) 1099511628211ull;
        if (h != pathHash) { pathHash = h; pathDirty = true; for (auto& [id, k] : knobs) if (id == "xyzShape") k.s->updateText(); }
        repaint (padPanel);
        repaint (axisPanel);
        if (game.flying || pathDirty) repaint (starPanel);
    }

    // Für Tests und Screenshots: Kugel schleudern wie mit der Maus
    void shootForTest (psy::xyz::Pt from, psy::xyz::Pt velocity) { game.shoot (from, velocity); ballTrailN = 0; }
    int routeLength() const { return route.n; }
    const psy::xyz::Game& gameState() const { return game; }

private:
    // ---- Zeichnen: Bereiche ----
    static void section (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& title)
    {
        using namespace Design;
        if (r.isEmpty()) return;
        if (hw()) { HW::section (g, r, title, 30); return; }
        const auto rf = r.toFloat();
        g.setColour (C::surface);
        g.fillRoundedRectangle (rf, S::rPanel);
        g.setColour (C::border);
        g.drawHorizontalLine (r.getY() + 30, rf.getX() + 10.0f, rf.getRight() - 10.0f);
        g.drawRoundedRectangle (rf.reduced (0.5f), S::rPanel, 1.0f);
        g.setColour (C::textDim);
        g.setFont (T::titleFont());
        g.drawText (title, r.withHeight (30).reduced (12, 0), juce::Justification::centredLeft);
    }

    juce::Colour axisColour (int i) const { return i == 0 ? Design::C::accent : i == 1 ? Design::C::mod : Design::C::play; }

    // Weltraum als Bild (wird nur neu gemalt, wenn sich Größe oder Skin ändert)
    void renderBackground()
    {
        using namespace Design;
        const int w = std::max (8, (int) pad.getWidth()), h = std::max (8, (int) pad.getHeight());
        bgImage = juce::Image (juce::Image::RGB, w, h, false);
        juce::Graphics g (bgImage);
        const auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h);
        const juce::Colour deep (0xff04050b);
        g.setGradientFill (juce::ColourGradient (deep.interpolatedWith (C::accent, 0.10f), w * 0.5f, h * 0.5f, deep, 0.0f, 0.0f, true));
        g.fillRect (r);
        // Nebel: große, weiche Flecken in den Farben des Skins
        auto blob = [&] (float cx, float cy, float rad, juce::Colour c, float a)
        {
            g.setGradientFill (juce::ColourGradient (c.withAlpha (a), cx * w, cy * h, c.withAlpha (0.0f), cx * w + rad * w, cy * h, true));
            g.fillEllipse (cx * w - rad * w, cy * h - rad * w, 2.0f * rad * w, 2.0f * rad * w);
        };
        blob (0.28f, 0.70f, 0.42f, C::mod, 0.16f);
        blob (0.72f, 0.30f, 0.38f, C::accent, 0.13f);
        blob (0.55f, 0.52f, 0.26f, C::play, 0.06f);
        // Milchstraße: ein schräges Lichtband (gedrehte, flach gedrückte Leuchtscheibe) mit hellem Kern …
        {
            juce::Graphics::ScopedSaveState st (g);
            g.addTransform (juce::AffineTransform::scale (1.0f, 0.23f).rotated (-0.7853982f).translated (w * 0.5f, h * 0.5f));
            const float R = (float) w * 0.80f;
            juce::ColourGradient band (C::text.interpolatedWith (C::accent, 0.55f).withAlpha (0.30f), 0.0f, 0.0f, C::accent.withAlpha (0.0f), R, 0.0f, true);
            band.addColour (0.35, C::accent.interpolatedWith (C::mod, 0.5f).withAlpha (0.13f));
            g.setGradientFill (band);
            g.fillEllipse (-R, -R, 2.0f * R, 2.0f * R);
        }
        blob (0.5f, 0.5f, 0.13f, C::play.interpolatedWith (C::text, 0.5f), 0.13f);
        // … und darin sehr viele feine Punkte, zur Mitte des Bandes hin dichter
        const uint32_t sd = 20261224u;
        for (uint32_t i = 0; i < 4200; ++i)
        {
            const float t = psy::xyz::rnd01 (sd, i * 3u);
            const float u1 = psy::xyz::rnd01 (sd, i * 3u + 1u), u2 = psy::xyz::rnd01 (sd, i * 3u + 2u);
            const float off = (u1 + u2 - 1.0f) * 0.20f * (0.35f + std::sin (t * 3.14159f));   // Dreiecksverteilung = weiches Band
            const float along = t * 1.3f - 0.15f;
            const float x = (along + off * 0.7f) * w, y = (1.0f - along + off * 0.7f) * h;
            const float b = psy::xyz::rnd01 (sd + 9u, i);
            g.setColour ((b > 0.7f ? C::text : C::accent.interpolatedWith (b > 0.35f ? C::mod : C::play, u1)).withAlpha (0.08f + 0.42f * b * b));
            const float sz = 0.6f + 1.5f * b * b;
            g.fillEllipse (x, y, sz, sz);
        }
        // einzelne helle Sterne im Hintergrund
        for (uint32_t i = 0; i < 150; ++i)
        {
            const float x = psy::xyz::rnd01 (sd + 1u, i) * w, y = psy::xyz::rnd01 (sd + 2u, i) * h, b = psy::xyz::rnd01 (sd + 3u, i);
            g.setColour (C::text.withAlpha (0.10f + 0.5f * b * b * b));
            const float sz = 0.8f + 1.6f * b * b;
            g.fillEllipse (x - sz * 0.5f, y - sz * 0.5f, sz, sz);
        }
        // feines Messraster: Mitte und Ringe
        g.setColour (C::text.withAlpha (0.055f));
        g.drawVerticalLine (w / 2, 0.0f, (float) h);
        g.drawHorizontalLine (h / 2, 0.0f, (float) w);
        for (float q : { 0.25f, 0.5f })
            g.drawEllipse (w * (0.5f - q), h * (0.5f - q), w * 2.0f * q, h * 2.0f * q, 1.0f);
        // Rand dunkler (Vignette)
        g.setGradientFill (juce::ColourGradient (juce::Colours::transparentBlack, w * 0.5f, h * 0.5f, juce::Colours::black.withAlpha (0.55f), 0.0f, 0.0f, true));
        g.fillRect (r);
        bgSkinHash = (int) (C::accent.getARGB() ^ (C::mod.getARGB() * 3u) ^ (C::play.getARGB() * 7u));
    }

    // Stern als Lichtpunkt mit Strahlen (kein gezeichneter „Kinderstern“)
    static void glint (juce::Graphics& g, juce::Point<float> c, float rad, juce::Colour col, float alpha, float spin = 0.0f)
    {
        if (alpha <= 0.01f || rad <= 0.2f) return;
        g.setGradientFill (juce::ColourGradient (col.withAlpha (0.55f * alpha), c.x, c.y, col.withAlpha (0.0f), c.x + rad * 3.2f, c.y, true));
        g.fillEllipse (c.x - rad * 3.2f, c.y - rad * 3.2f, rad * 6.4f, rad * 6.4f);
        auto ray = [&] (float ang, float len, float wid, float a)
        {
            juce::Path p;
            const float ca = std::cos (ang), sa = std::sin (ang);
            p.startNewSubPath (c.x + ca * len, c.y + sa * len);
            p.lineTo (c.x - sa * wid, c.y + ca * wid);
            p.lineTo (c.x - ca * len, c.y - sa * len);
            p.lineTo (c.x + sa * wid, c.y - ca * wid);
            p.closeSubPath();
            g.setColour (juce::Colours::white.interpolatedWith (col, 0.35f).withAlpha (a * alpha));
            g.fillPath (p);
        };
        ray (spin, rad * 4.6f, rad * 0.22f, 0.85f);
        ray (spin + 1.5707963f, rad * 4.6f, rad * 0.22f, 0.85f);
        ray (spin + 0.7853982f, rad * 2.0f, rad * 0.16f, 0.45f);
        ray (spin + 2.3561945f, rad * 2.0f, rad * 0.16f, 0.45f);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (alpha), c.x, c.y, col.withAlpha (0.0f), c.x + rad * 1.1f, c.y, true));
        g.fillEllipse (c.x - rad * 1.1f, c.y - rad * 1.1f, rad * 2.2f, rad * 2.2f);
    }

    void rebuildPath (const psy::xyz::Settings& s)
    {
        motionPath.clear();
        pathDirty = false;
        if (s.mode == psy::xyz::Hand || (s.mode == psy::xyz::Sterne && route.n < 2)) return;
        const int n = 360;
        for (int i = 0; i <= n; ++i)
        {
            const auto p = psy::xyz::position (s, curve, s.beats * (double) i / (double) n);
            const auto q = toPad (p.x, p.y);
            if (i == 0) motionPath.startNewSubPath (q); else motionPath.lineTo (q);
        }
    }

    void drawPad (juce::Graphics& g)
    {
        using namespace Design;
        if (pad.isEmpty()) return;
        const int skinHash = (int) (C::accent.getARGB() ^ (C::mod.getARGB() * 3u) ^ (C::play.getARGB() * 7u));
        if (bgImage.isNull() || skinHash != bgSkinHash) renderBackground();
        const auto s = proc.xyzSettings();
        if (pathDirty) rebuildPath (s);
        const bool live = proc.flag ("xyzOn") || learnAxis >= 0;
        const float dim = live ? 1.0f : 0.55f;
        const float u = pad.getWidth() / 560.0f;   // Maßstab: alles wächst mit dem Pad

        juce::Graphics::ScopedSaveState save (g);
        juce::Path clip; clip.addRoundedRectangle (pad, 10.0f);
        g.reduceClipRegion (clip);
        g.drawImage (bgImage, pad);

        // Bahn: breites weiches Band + helle Linie (in STERNE die „Milchstraße“ zwischen deinen Sternen)
        if (! motionPath.isEmpty())
        {
            const bool starsMode = s.mode == psy::xyz::Sterne;
            g.setColour (C::accent.interpolatedWith (C::mod, 0.5f).withAlpha ((starsMode ? 0.10f : 0.07f) * dim));
            g.strokePath (motionPath, juce::PathStrokeType ((starsMode ? 26.0f : 14.0f) * u, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (C::accent.withAlpha (0.13f * dim));
            g.strokePath (motionPath, juce::PathStrokeType (6.0f * u, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (C::text.withAlpha (0.20f * dim));
            g.strokePath (motionPath, juce::PathStrokeType (1.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // Sterne des Spiels
        if (s.mode == psy::xyz::Sterne)
        {
            for (int i = 0; i < game.numStars; ++i)
            {
                if (game.got[(size_t) i]) continue;
                const auto c = toPad (game.stars[(size_t) i].x, game.stars[(size_t) i].y);
                const float tw = 0.75f + 0.25f * std::sin (twinkle * (1.6f + 0.23f * (float) i) + (float) i * 1.7f);
                glint (g, c, 4.2f * u * tw, C::play.interpolatedWith (C::text, 0.45f), 0.95f, 0.12f * std::sin (twinkle * 0.5f + (float) i));
            }
            // eingesammelt = Knoten der Bahn, nummeriert in der Reihenfolge
            g.setFont (T::font (std::max (9.5f, 10.5f * u), true));
            for (int k = 0; k < route.n; ++k)
            {
                const auto c = toPad (route.p[(size_t) k].x, route.p[(size_t) k].y);
                glint (g, c, 3.0f * u, C::accent.interpolatedWith (C::text, 0.3f), 0.9f * dim, 0.7853982f);
                g.setColour (C::accent.withAlpha (0.55f * dim));
                g.drawEllipse (juce::Rectangle<float> (20.0f * u, 20.0f * u).withCentre (c), 1.0f);
                g.setColour (C::text.withAlpha (0.8f * dim));
                g.drawText (juce::String (k + 1), juce::Rectangle<float> (22.0f, 14.0f).withCentre (c.translated (14.0f * u, -13.0f * u)), juce::Justification::centred);
            }
        }

        // Milchstraße hinter dem Punkt: ein Lichtband, das nach hinten breiter und blasser wird, voller Sternenstaub;
        // nur ganz vorn ein dünner heller Kern (wie der Kopf eines Kometen)
        if (trailN > 2)
        {
            const auto round = juce::PathStrokeType::rounded;
            auto seg = [&] (int i) { juce::Path p; p.startNewSubPath (toPad (trail[(size_t) (i - 1)].x, trail[(size_t) (i - 1)].y)); p.lineTo (toPad (trail[(size_t) i].x, trail[(size_t) i].y)); return p; };
            for (int i = 1; i < trailN; ++i)   // 1. weiches Band
            {
                const float fresh = (float) i / (float) (trailN - 1), age = 1.0f - fresh;
                g.setColour (C::mod.interpolatedWith (C::accent, fresh).withAlpha (0.045f * (0.25f + fresh) * dim));
                g.strokePath (seg (i), juce::PathStrokeType ((9.0f + 30.0f * age) * u, juce::PathStrokeType::curved, round));
            }
            for (int i = 1; i < trailN; ++i)   // 2. Sternenstaub
            {
                const float fresh = (float) i / (float) (trailN - 1), age = 1.0f - fresh;
                const auto a = toPad (trail[(size_t) (i - 1)].x, trail[(size_t) (i - 1)].y), b = toPad (trail[(size_t) i].x, trail[(size_t) i].y);
                const auto d = b - a;
                const float len = std::max (0.001f, d.getDistanceFromOrigin());
                const juce::Point<float> nrm (-d.y / len, d.x / len);
                for (uint32_t k = 0; k < 18; ++k)
                {
                    const uint32_t id = (uint32_t) ((trailSerial + (uint32_t) i) * 18u + k);
                    const float along = psy::xyz::rnd01 (11u, id), br = psy::xyz::rnd01 (14u, id), tint = psy::xyz::rnd01 (15u, id);
                    const float side = psy::xyz::rnd01 (12u, id) + psy::xyz::rnd01 (13u, id) - 1.0f;   // zur Mitte des Bandes dichter
                    const auto q = a + d * along + nrm * (side * (2.5f + 24.0f * age) * u);
                    const juce::Colour col = tint > 0.86f ? C::play.interpolatedWith (juce::Colours::white, 0.4f)
                                           : tint > 0.5f ? juce::Colours::white.interpolatedWith (C::accent, 0.25f)
                                                         : C::accent.interpolatedWith (C::mod, age);
                    const float al = (0.16f + 0.84f * br * br) * (0.12f + 0.88f * fresh * fresh) * dim;
                    const float sz = (0.7f + 2.1f * br * br * br) * (0.75f + 0.5f * fresh) * u;
                    g.setColour (col.withAlpha (al));
                    g.fillEllipse (q.x - sz * 0.5f, q.y - sz * 0.5f, sz, sz);
                    if (br > 0.975f && fresh > 0.3f)   // ganz vereinzelt ein funkelnder Stern im Staub
                    {
                        g.setColour (col.withAlpha (0.22f * al));
                        g.fillEllipse (q.x - sz * 1.8f, q.y - sz * 1.8f, sz * 3.6f, sz * 3.6f);
                        g.setColour (juce::Colours::white.withAlpha (0.4f * al));
                        g.fillRect (q.x - sz * 1.9f, q.y - 0.25f, sz * 3.8f, 0.5f);
                        g.fillRect (q.x - 0.25f, q.y - sz * 1.9f, 0.5f, sz * 3.8f);
                    }
                }
            }
            for (int i = std::max (1, trailN - trailN / 3); i < trailN; ++i)   // 3. heller Kern, nur das vorderste Drittel
            {
                const float f = (float) (i - (trailN - trailN / 3)) / (float) std::max (1, trailN / 3);
                g.setColour (C::accent.interpolatedWith (juce::Colours::white, 0.5f).withAlpha (0.22f * f * dim));
                g.strokePath (seg (i), juce::PathStrokeType ((2.0f + 5.0f * f) * u, juce::PathStrokeType::curved, round));
                g.setColour (juce::Colours::white.withAlpha (0.75f * f * f * dim));
                g.strokePath (seg (i), juce::PathStrokeType ((0.8f + 1.6f * f) * u, juce::PathStrokeType::curved, round));
            }
        }

        // Fadenkreuz zum Punkt: X und Y in ihren Farben
        const auto pc = toPad (shown.x, shown.y);
        g.setColour (axisColour (0).withAlpha (0.28f * dim));
        g.drawVerticalLine ((int) pc.x, pad.getY(), pad.getBottom());
        g.setColour (axisColour (1).withAlpha (0.28f * dim));
        g.drawHorizontalLine ((int) pc.y, pad.getX(), pad.getRight());

        // der Punkt: je größer Z, desto größer und heller der Stern; Ring in der Z-Farbe
        const float zr = (3.6f + 6.0f * shown.z) * u;
        g.setColour (axisColour (2).withAlpha ((0.35f + 0.4f * shown.z) * dim));
        g.drawEllipse (juce::Rectangle<float> (zr * 5.2f, zr * 5.2f).withCentre (pc), 1.2f);
        glint (g, pc, zr, C::accent.interpolatedWith (juce::Colours::white, 0.35f), dim, twinkle * 0.35f);

        // Kugel im Flug mit Schweif
        if (game.flying || ballTrailN > 0)
        {
            for (int i = 1; i < ballTrailN; ++i)
            {
                const float f = (float) i / (float) ballTrailN;
                g.setColour (C::play.interpolatedWith (juce::Colours::white, f * 0.6f).withAlpha (0.5f * f * f));
                g.drawLine ({ toPad (ballTrail[(size_t) (i - 1)].x, ballTrail[(size_t) (i - 1)].y), toPad (ballTrail[(size_t) i].x, ballTrail[(size_t) i].y) }, (1.0f + 5.0f * f) * u);
            }
            if (game.flying) glint (g, toPad (game.ball.x, game.ball.y), 3.4f * u, C::play.interpolatedWith (juce::Colours::white, 0.5f), 1.0f, twinkle * 2.0f);
        }

        // Funken beim Einsammeln
        for (auto& b : bursts)
        {
            if (b.age > 0.9f) continue;
            const float t = b.age / 0.9f;
            const auto c = toPad (b.p.x, b.p.y);
            g.setColour (C::play.interpolatedWith (juce::Colours::white, 0.5f).withAlpha (0.7f * (1.0f - t)));
            g.drawEllipse (juce::Rectangle<float> (2.0f, 2.0f).withCentre (c).expanded ((6.0f + 46.0f * t) * u), 1.6f * (1.0f - t) + 0.4f);
            for (uint32_t k = 0; k < 16; ++k)
            {
                const float ang = psy::xyz::rnd01 (b.seed, k) * 6.2831853f, sp = 0.4f + psy::xyz::rnd01 (b.seed + 1u, k);
                const float rr = (8.0f + 62.0f * sp * (1.0f - (1.0f - t) * (1.0f - t))) * u;
                const float sz = (2.4f * (1.0f - t) + 0.5f) * u;
                g.setColour (juce::Colours::white.interpolatedWith (k % 2 ? C::play : C::accent, 0.5f).withAlpha (0.9f * (1.0f - t)));
                g.fillEllipse (c.x + std::cos (ang) * rr - sz * 0.5f, c.y + std::sin (ang) * rr - sz * 0.5f, sz, sz);
            }
        }

        // Zielen: Gummiband zurück, gepunktete Flugbahn nach vorn
        if (aiming)
        {
            const auto from = toPad (aimFrom.x, aimFrom.y), to = toPad (aimTo.x, aimTo.y);
            g.setColour (C::text.withAlpha (0.35f));
            g.drawLine ({ from, to }, 1.2f);
            g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre (to));
            auto sim = game;
            if (sim.remaining() == 0) sim.got.fill (false);
            sim.shoot ({ aimFrom.x, aimFrom.y }, aimVelocity());
            for (int i = 0; i < 46 && sim.flying; ++i)
            {
                const int hit = sim.step (1.0f / 30.0f);
                const auto q = toPad (sim.ball.x, sim.ball.y);
                const float f = 1.0f - (float) i / 46.0f;
                g.setColour (C::play.withAlpha (0.75f * f));
                const float sz = (2.0f + 2.2f * f) * u;
                g.fillEllipse (juce::Rectangle<float> (sz, sz).withCentre (q));
                if (hit >= 0) { g.setColour (C::play.withAlpha (0.8f)); g.drawEllipse (juce::Rectangle<float> (26.0f * u, 26.0f * u).withCentre (toPad (sim.stars[(size_t) hit].x, sim.stars[(size_t) hit].y)), 1.4f); }
            }
        }

        // Achsen-Beschriftung am Rand
        g.setFont (T::font (T::caption, true));
        g.setColour (axisColour (0).withAlpha (0.85f));
        g.drawText ("X", juce::Rectangle<float> (pad.getRight() - 22.0f, pad.getBottom() - 20.0f, 16.0f, 14.0f), juce::Justification::centredRight);
        g.setColour (axisColour (1).withAlpha (0.85f));
        g.drawText ("Y", juce::Rectangle<float> (pad.getX() + 7.0f, pad.getY() + 6.0f, 16.0f, 14.0f), juce::Justification::centredLeft);
        if (! live)
        {
            g.setColour (C::text.withAlpha (0.55f));
            g.setFont (T::font (T::body, true).withExtraKerningFactor (0.1f));
            g.drawText (U ("VORSCHAU  ·  AUS – ES WIRD NICHTS GESENDET"), pad.withHeight (26.0f).translated (0.0f, 4.0f), juce::Justification::centred);
        }
        else if (learnAxis >= 0)
        {
            static const char* n[3] = { "X", "Y", "Z" };
            g.setColour (axisColour (learnAxis));
            g.setFont (T::font (T::body, true).withExtraKerningFactor (0.1f));
            g.drawText (U ("LERNEN  ·  NUR ACHSE ") + n[learnAxis] + U (" SENDET"), pad.withHeight (26.0f).translated (0.0f, 4.0f), juce::Justification::centred);
        }
        g.setColour (C::borderStrong);
        g.drawRoundedRectangle (pad.reduced (0.5f), 10.0f, 1.0f);
    }

    void drawZBar (juce::Graphics& g)
    {
        using namespace Design;
        if (zBar.isEmpty()) return;
        const auto s = proc.xyzSettings();
        HW::inset (g, zBar, 4.0f);
        const auto in = zBar.reduced (3.0f);
        // Bereich, in dem sich Z bewegt
        if (s.mode != psy::xyz::Hand)
        {
            const float half = 0.5f * s.size * s.zMove;
            const float lo = juce::jlimit (0.0f, 1.0f, s.z - half), hi = juce::jlimit (0.0f, 1.0f, s.z + half);
            g.setColour (axisColour (2).withAlpha (0.18f));
            g.fillRoundedRectangle (in.getX(), in.getBottom() - hi * in.getHeight(), in.getWidth(), std::max (2.0f, (hi - lo) * in.getHeight()), 2.0f);
        }
        const float y = in.getBottom() - shown.z * in.getHeight();
        g.setColour (axisColour (2));
        g.fillRoundedRectangle (in.getX(), y - 2.5f, in.getWidth(), 5.0f, 2.0f);
        g.setFont (T::font (T::caption, true));
        g.drawText ("Z", zBar.withY (zBar.getY() - 16.0f).withHeight (14.0f).expanded (4.0f, 0.0f), juce::Justification::centred);
    }

    void drawAxisRows (juce::Graphics& g)
    {
        using namespace Design;
        static const char* n[3] = { "X", "Y", "Z" };
        const float vals[3] = { shown.x, shown.y, shown.z };
        const bool live = proc.flag ("xyzOn") || learnAxis >= 0;
        for (int i = 0; i < 3; ++i)
        {
            const auto& a = axis[(size_t) i];
            const auto col = axisColour (i);
            const auto chip = a.chip.toFloat().reduced (0.0f, 4.0f);
            g.setColour (col.withAlpha (0.18f));
            g.fillRoundedRectangle (chip, 4.0f);
            g.setColour (col);
            g.drawRoundedRectangle (chip.reduced (0.5f), 4.0f, 1.0f);
            g.setFont (T::font (T::body, true));
            g.drawText (n[i], a.chip, juce::Justification::centred);
            // Anzeige: was gerade gesendet wird (Balken + Zahl daneben)
            auto mr = a.meter;
            const auto num = mr.removeFromRight (30);
            const auto m = mr.toFloat();
            HW::inset (g, m, 3.0f);
            const int sent = proc.xyzUiCc[(size_t) i].load();
            const bool sending = live && sent >= 0 && (learnAxis < 0 || learnAxis == i);
            const float v = sending ? (float) sent / 127.0f : vals[i];
            g.setColour (col.withAlpha (sending ? 0.9f : 0.3f));
            g.fillRoundedRectangle (m.reduced (2.0f).withWidth (std::max (2.0f, (m.getWidth() - 4.0f) * v)), 2.0f);
            g.setColour (C::text.withAlpha (sending ? 0.95f : 0.45f));
            g.setFont (T::font (T::value, true));
            g.drawText (sending ? juce::String (sent) : U ("–"), num, juce::Justification::centredRight);
        }
    }

    uint32_t trailSerial = 0;
};
