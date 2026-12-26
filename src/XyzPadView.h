#pragma once
// 24.12.2026: Seite XYZ-PAD – ein Punkt im Raum steuert drei MIDI-CCs (z. B. Serum: Wavetable-Position, Filter, FX).
// Links das Pad (Weltraum): X = links/rechts, Y = unten/oben, Z = Mausrad (Größe des Sterns). Der Punkt zieht eine
// Milchstraße hinter sich her. Rechts: Bewegung (Hand, Kreis, Lissajous, Planet, Sterne), Tempo im Songtempo, Größe, Form,
// die drei Achsen mit CC-Nummer und „LERNEN“ (nur diese Achse sendet – für MIDI-Learn im Synth).
// STERNE: Kugel wegschleudern, Sterne einsammeln – die eingesammelten Sterne werden in ihrer Reihenfolge zur Bahn.
// Kern: src/core/XyzPad.h (Test tests/xyzpad_test.cpp). Die Seite liegt über dem aktiven Modul, das Pattern spielt weiter.
// 26.12.2026: neue Formen (Torus, Blume, Stern, Spirale), Kippen/Drehen im Raum, Überblenden zur zweiten Form, eigene
// Bewegung aufnehmen, je Achse drei Ziele mit Stärke und Richtung, Z als großer leuchtender Kreis, zweite Welt „Zen-Garten“.
// Zeichnen sparsamer: Hintergrund und Bahn liegen als Bilder vor, neu gezeichnet wird nur das Pad und nur, wenn sich etwas bewegt.
#include "PluginProcessor.h"
#include <cstring>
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
        modeBtn[5].setTooltip (U ("TORUS: der Punkt wickelt sich um einen Ring. Vorn kommt er auf dich zu (Z groß), hinten taucht er weg. „Form“ wählt die Wicklungen."));
        modeBtn[6].setTooltip (U ("BLUME des Lebens: Kreise, die alle durch die Mitte gehen. In der Mitte atmet Z auf. „Form“ wählt die Zahl der Blätter."));
        modeBtn[7].setTooltip (U ("STERN: Pentagramm, Dreieck, Quadrat, Sieben-, Acht- und Zwölfstern. Gerade Kanten, Z pulst an jeder Ecke."));
        modeBtn[8].setTooltip (U ("SPIRALE: aus der Mitte hinaus und wieder hinein. „Form“ wählt die Zahl der Windungen."));
        modeBtn[9].setTooltip (U ("AUFNAHME: spielt deine eigene Bewegung als Loop. Erst unten AUFNEHMEN drücken und im Pad ziehen."));
        // 26.12. (3): ARCADE – drei Spiele, die von selbst im Songtempo laufen
        modeBtn[10].setTooltip (U ("PONG: der Ball prallt zwischen zwei Schlägern. X und Y sind der Ball, Z springt bei jedem Treffer nach oben (Akzent). „Form“ wählt den Winkel."));
        modeBtn[11].setTooltip (U ("ASTEROIDS: das Schiff fliegt durchs Feld und kommt am Rand gegenüber wieder heraus (X und Y springen dort). Z = Gefahr: je näher ein Brocken, desto höher. „Form“ wählt den Kurs."));
        modeBtn[12].setTooltip (U ("SNAKE: die Schlange läuft im Raster von Futter zu Futter. X und Y sind der Kopf, Z ist die Länge – mit jedem Futter eine Stufe höher. „Form“ wählt das Feld."));
        modeBtn[13].setTooltip (U ("MAZE: ein Alien frisst die Punkte im Labyrinth, zwei UFOs jagen es. X und Y sind das Alien, Z steigt, wenn ein UFO näher kommt."));
        // 26.12. (abends): selber spielen (Maus) oder Automatik (läuft im Songtempo, im Loop und beim Export immer gleich)
        selfPlay = (bool) proc.apvts.state.getProperty ("xyzSelfPlay", true);
        playBtn.setClickingTogglesState (false);
        playBtn.setTooltip (U ("SELBER SPIELEN: du steuerst das Spiel mit der Maus im Pad – X, Y und Z kommen aus deinem Spiel. AUTOMATIK: das Spiel läuft von selbst im Songtempo und ist im Loop und beim Export jedes Mal gleich."));
        playBtn.onClick = [this]
        {
            selfPlay = ! selfPlay;
            proc.apvts.state.setProperty ("xyzSelfPlay", selfPlay, nullptr);
            gameSeen = -1;
            refreshPlayButton();
            info (selfPlay ? U ("SELBER SPIELEN: Maus ins Pad – du steuerst. Was du spielst, geht als X, Y, Z an den Synth.")
                           : U ("AUTOMATIK: das Spiel läuft von selbst im Songtempo – im Loop und beim Export jedes Mal gleich."));
        };
        addChildComponent (playBtn);
        refreshPlayButton();

        addKnob ("xyzSize", U ("Größe"));
        addKnob ("xyzShape", U ("Form"));
        addKnob ("xyzZMove", U ("Z-Tiefe"));
        addKnob ("xyzGlide", U ("Glätten"));
        for (auto* id : { "xyzSize", "xyzZMove", "xyzGlide" })
            knobs[id].s->textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (v * 100.0)) + " %"; };
        knobs["xyzShape"].s->textFromValueFunction = [this] (double v) { return shapeText ((float) v); };
        for (auto& [id, k] : knobs) k.s->updateText();

        // 26.12.: Raum und Überblenden – kleine Balken und zwei Auswahlfelder
        struct BarDef { juce::Slider* s; const char* id; };
        for (auto d : { BarDef { &tiltBar, "xyzTilt" }, BarDef { &turnBar, "xyzTurn" }, BarDef { &morphBar, "xyzMorph" } })
        {
            d.s->setSliderStyle (juce::Slider::LinearBar);
            d.s->setMouseDragSensitivity (220);
            barAtts.push_back (fkAttach<APVTS::SliderAttachment> (proc.apvts, d.id, *d.s));
            if (const char* t = fk::tooltipFor (d.id)) d.s->setTooltip (U (t));
            addAndMakeVisible (*d.s);
        }
        tiltBar.textFromValueFunction = turnBar.textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (v * 90.0)) + juce::String::fromUTF8 ("°"); };
        morphBar.textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (v * 100.0)) + " %"; };
        for (auto* b : { &tiltBar, &turnBar, &morphBar }) b->updateText();
        if (auto* ch = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter ("xyzMode2")))
            for (int i = 0; i < ch->choices.size(); ++i) mode2Box.addItem (U (psy::xyz::modeName (i)), i + 1);
        mode2Att = fkAttach<APVTS::ComboBoxAttachment> (proc.apvts, "xyzMode2", mode2Box);
        if (auto* ch = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter ("xyzMorphRate"))) morphRateBox.addItemList (ch->choices, 1);
        morphRateAtt = fkAttach<APVTS::ComboBoxAttachment> (proc.apvts, "xyzMorphRate", morphRateBox);
        if (const char* t = fk::tooltipFor ("xyzMode2")) mode2Box.setTooltip (U (t));
        if (const char* t = fk::tooltipFor ("xyzMorphRate")) morphRateBox.setTooltip (U (t));
        addAndMakeVisible (mode2Box); addAndMakeVisible (morphRateBox);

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
            // 26.12.: Ziel 2 und 3 (CC-Nummer) und die Stärke aller drei Ziele (-100 … +100 %, negativ = umgekehrt)
            static const char* axName[3] = { "X", "Y", "Z" };
            for (int t = 0; t < 3; ++t)
            {
                const juce::String sfx = t == 0 ? juce::String() : juce::String (t + 1);
                auto& am = a.amt[(size_t) t];
                am.setSliderStyle (juce::Slider::LinearBar);
                am.setMouseDragSensitivity (260);
                a.amtAtt[(size_t) t] = std::make_unique<APVTS::SliderAttachment> (proc.apvts, juce::String ("xyzAmt") + axName[i] + sfx, am);
                am.textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (v * 100.0)) + " %"; };
                am.valueFromTextFunction = [] (const juce::String& tx) { return tx.retainCharacters ("-0123456789").getDoubleValue() / 100.0; };
                am.updateText();
                am.setTooltip (U ("Stärke dieses Ziels: 100 % = voller Weg, 50 % = halber Weg um die Mitte, negativ = umgekehrte Richtung. Doppelklick = 100 %."));
                am.setDoubleClickReturnValue (true, 1.0);
                addAndMakeVisible (am);
                if (t == 0) continue;
                auto& c2 = a.ccMore[(size_t) (t - 1)];
                c2.setSliderStyle (juce::Slider::LinearBar);
                c2.setMouseDragSensitivity (320);
                a.ccMoreAtt[(size_t) (t - 1)] = std::make_unique<APVTS::SliderAttachment> (proc.apvts, juce::String ("xyzCc") + axName[i] + sfx, c2);
                c2.textFromValueFunction = [] (double v) { const int n = (int) std::lround (v); return n <= 0 ? juce::String ("aus") : "CC " + juce::String (n); };
                c2.valueFromTextFunction = [] (const juce::String& tx) { return (double) tx.retainCharacters ("0123456789").getIntValue(); };
                c2.updateText();
                c2.setTooltip (U ("Weiteres Ziel dieser Achse: zweite CC-Nummer für einen anderen Regler im Synth. „aus“ = nicht benutzt."));
                addAndMakeVisible (c2);
            }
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
        recBtn.setButtonText (U ("●  AUFNEHMEN"));
        recBtn.setTooltip (U ("Eigene Bewegung aufnehmen: drücken, dann im Pad ziehen (Mausrad = Z). Loslassen = fertig, sie läuft als Loop im Takt."));
        recBtn.onClick = [this] { armRecording (! recArmed); };
        worldBtn.setTooltip (U ("Welt des Pads umschalten: Galaxie oder Zen-Garten mit Koi-Teich. Ändert nur das Bild, nicht die Bewegung."));
        worldBtn.onClick = [this] { setWorld (world == 0 ? 1 : 0); };
        helpBtn.setButtonText (U ("?  SERUM"));
        helpBtn.setTooltip (U ("Zeigt in drei Schritten, wie die Achsen in Serum ankommen."));
        helpBtn.onClick = [this] { helpOpen = ! helpOpen; repaint(); };
        for (auto* b : { &newStars, &clearRoute, &surprise, &recBtn, &worldBtn, &helpBtn }) addAndMakeVisible (*b);
        world = juce::jlimit (0, 1, (int) proc.apvts.state.getProperty ("xyzWorld", 0));
        refreshWorldButton();

        for (auto& [id, k] : knobs) if (const char* t = fk::tooltipFor (id.toStdString())) k.s->setTooltip (U (t));
        if (const char* t = fk::tooltipFor ("xyzRate")) rateBox.setTooltip (U (t));
        if (const char* t = fk::tooltipFor ("xyzOn")) onSwitch.setTooltip (U (t));

        route = proc.xyzRoute();
        curve.build (route);
        rec = proc.xyzRecording(); recVersionSeen = proc.xyzRecVersion.load();
        recSamples.reserve (4096);
        seed = (uint32_t) (int) proc.apvts.state.getProperty ("xyzSeed", 7);
        newField (false);
        lastTick = juce::Time::getMillisecondCounterHiRes();
        startTimerHz (30);
    }

    ~XyzPadView() override { proc.xyzLearnAxis = -1; proc.xyzGameLive = false; endGesture(); }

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
        playBtn.setBounds (padPanel.getRight() - 150 - 8 - 168, padPanel.getY() + 3, 168, 24);

        movePanel = r.removeFromTop (30 + 8 + 28 + 4 + 28 + 4 + 28 + 8 + 80 + 6 + 42 + 8);   // 26.12. (3): dritte Zeile für die Spiele
        r.removeFromTop (8);
        axisPanel = r.removeFromTop (30 + 8 + 3 * 56 - 2);
        r.removeFromTop (8);
        starPanel = r;
        helpPanel = {};

        {
            auto c = movePanel.reduced (12, 0).withTrimmedTop (30 + 8);
            for (int rowNo = 0; rowNo < 2; ++rowNo)
            {
                auto row = c.removeFromTop (28);
                const int w = (row.getWidth() - 4 * 4) / 5;
                for (int i = 0; i < 5; ++i) { modeBtn[(size_t) (rowNo * 5 + i)].setBounds (i == 4 ? row : row.removeFromLeft (w)); row.removeFromLeft (4); }
                c.removeFromTop (4);
            }
            {   // 26.12. (3): dritte Zeile – ARCADE (Pong, Asteroids, Snake)
                auto row = c.removeFromTop (28);
                arcadeLabel = row.removeFromLeft (62);
                const int w = (row.getWidth() - 3 * 4) / 4;
                for (int i = 0; i < 4; ++i) { modeBtn[(size_t) (psy::xyz::Pong + i)].setBounds (i == 3 ? row : row.removeFromLeft (w)); row.removeFromLeft (4); }
                c.removeFromTop (8);
            }
            auto krow = c.removeFromTop (80);
            auto rate = krow.removeFromLeft (118);
            rateLabel.setBounds (rate.removeFromTop (16));
            rate.removeFromTop (10);
            rateBox.setBounds (rate.removeFromTop (26));
            krow.removeFromLeft (6);
            const int kw = krow.getWidth() / 4;
            for (auto* id : { "xyzSize", "xyzShape", "xyzZMove", "xyzGlide" }) placeKnob (id, krow.removeFromLeft (kw));
            c.removeFromTop (6);
            auto mrow = c.removeFromTop (42);
            const int gap = 6, cw = (mrow.getWidth() - 4 * gap) / 5;
            juce::Component* cells[5] = { &tiltBar, &turnBar, &mode2Box, &morphBar, &morphRateBox };
            for (int i = 0; i < 5; ++i)
            {
                auto cell = i == 4 ? mrow : mrow.removeFromLeft (cw);
                mrow.removeFromLeft (gap);
                miniLabel[(size_t) i] = cell.removeFromTop (15);
                cells[i]->setBounds (cell.withHeight (24));
            }
        }
        {
            auto c = axisPanel.reduced (12, 0).withTrimmedTop (30 + 8);
            for (int i = 0; i < 3; ++i)
            {
                auto row = c.removeFromTop (26);
                c.removeFromTop (2);
                auto row2 = c.removeFromTop (22);
                c.removeFromTop (6);
                auto& a = axis[(size_t) i];
                a.chip = row.removeFromLeft (26);
                row.removeFromLeft (6);
                a.learn.setBounds (row.removeFromRight (64).reduced (0, 1));
                row.removeFromRight (8);
                a.meter = row.removeFromRight (104).reduced (0, 7);
                row.removeFromRight (8);
                a.centre.setBounds (row.reduced (0, 1));
                // Zeile 2: drei Ziele, je CC-Nummer + Stärke
                a.targetLabel = row2.removeFromLeft (32);
                const int tg = 8, tw = (row2.getWidth() - 2 * tg) / 3;
                for (int t = 0; t < 3; ++t)
                {
                    auto cell = t == 2 ? row2 : row2.removeFromLeft (tw);
                    row2.removeFromLeft (tg);
                    auto ccR = cell.removeFromLeft (cell.getWidth() * 54 / 100);
                    cell.removeFromLeft (2);
                    (t == 0 ? a.cc : a.ccMore[(size_t) (t - 1)]).setBounds (ccR);
                    a.amt[(size_t) t].setBounds (cell);
                }
            }
        }
        {
            auto c = starPanel.reduced (12, 0).withTrimmedTop (30 + 8);
            auto row = c.removeFromTop (28);
            const int w = (row.getWidth() - 16) / 3;
            newStars.setBounds (row.removeFromLeft (w)); row.removeFromLeft (8);
            clearRoute.setBounds (row.removeFromLeft (w)); row.removeFromLeft (8);
            surprise.setBounds (row);
            c.removeFromTop (6);
            row = c.removeFromTop (28);
            recBtn.setBounds (row.removeFromLeft (w)); row.removeFromLeft (8);
            worldBtn.setBounds (row.removeFromLeft (w)); row.removeFromLeft (8);
            helpBtn.setBounds (row);
            c.removeFromTop (6);
            starText = c.withTrimmedBottom (6);
        }
        pathImage = {};
        pathDirty = true;
    }

    // ---- Zeichnen ----
    void paint (juce::Graphics& g) override
    {
        using namespace Design;
        g.fillAll (C::bg);
        section (g, padPanel, mode() >= psy::xyz::Pong ? U ("XYZ-PAD  ·  ARCADE") : U ("XYZ-PAD  ·  DREI ACHSEN FÜR DEINEN SYNTH"));   // 26.12.: kurzer Titel, daneben sitzt der Schalter SELBER SPIELEN / AUTOMATIK
        section (g, movePanel, U ("BEWEGUNG  ·  FORM IM RAUM"));
        section (g, axisPanel, U ("ACHSEN  →  MIDI-CC  (BIS ZU DREI ZIELE JE ACHSE)"));
        section (g, starPanel, U ("STERNE · AUFNAHME · WELT"));

        drawPad (g);
        drawZBar (g);
        drawAxisRows (g);

        g.setColour (C::textMute);
        g.setFont (T::font (T::caption));
        g.drawFittedText (padHint(), padPanel.withTop (padPanel.getBottom() - 22).reduced (12, 0), juce::Justification::centred, 1);

        g.setColour (C::play.withAlpha (0.9f));
        g.setFont (T::font (11.0f, true).withExtraKerningFactor (0.14f));
        g.drawText (U ("ARCADE"), arcadeLabel, juce::Justification::centredLeft);
        static const char* ml[5] = { "Kippen", "Drehen", "Form 2", "Überblenden", "im Takt" };
        g.setColour (C::textDim);
        g.setFont (T::font (T::label));
        for (int i = 0; i < 5; ++i) g.drawText (U (ml[i]), miniLabel[(size_t) i], juce::Justification::centredLeft);

        g.setColour (C::textDim);
        g.setFont (T::font (T::body));
        g.drawFittedText (starLine(), starText, juce::Justification::topLeft, 3);
    }

    // ---- Pad bedienen ----
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (helpOpen) { helpOpen = false; repaint(); return; }
        if (! pad.contains (e.position)) return;
        if (playing() && ! recArmed)   // 26.12.: im Spiel gehört die Maus dem Spiel
        {
            setGameMouse (e.position);
            if (mode() == psy::xyz::Asteroids && astGame.fire()) shotFlash = 1.0f;
            return;
        }
        dragging = true;
        if (recArmed) { startRecording (e.position); return; }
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
    void mouseMove (const juce::MouseEvent& e) override { if (playing()) setGameMouse (e.position); }
    void mouseExit (const juce::MouseEvent&) override { mouseInPad = false; }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (playing() && ! dragging) { setGameMouse (e.position); return; }
        if (! dragging) return;
        if (aiming) { aimTo = toNorm (e.position); repaintPad(); }
        else movePointTo (e.position);
        if (recording) pushRecSample();
    }
    void mouseUp (const juce::MouseEvent&) override
    {
        if (recording) { dragging = false; endGesture(); finishRecording(); return; }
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
        repaintPad();
    }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (! pad.contains (e.position) || mode() == psy::xyz::Sterne || playing()) return;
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
        juce::Rectangle<int> chip, meter, targetLabel;
        std::array<juce::Slider, 2> ccMore;      // Ziel 2 und 3: CC-Nummer
        std::array<juce::Slider, 3> amt;         // Stärke der Ziele 1–3
        std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 2> ccMoreAtt;
        std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 3> amtAtt;
    };
    std::array<Axis, 3> axis;
    std::array<juce::TextButton, psy::xyz::numModes> modeBtn;
    juce::ToggleButton onSwitch;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> onAtt;
    juce::ComboBox rateBox;
    juce::Label rateLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> rateAtt;
    juce::TextButton newStars, clearRoute, surprise, recBtn, worldBtn, helpBtn;
    juce::Slider tiltBar, turnBar, morphBar;
    juce::ComboBox mode2Box, morphRateBox;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> barAtts;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> mode2Att, morphRateAtt;
    std::array<juce::Rectangle<int>, 5> miniLabel;

    juce::Rectangle<int> padPanel, movePanel, axisPanel, starPanel, helpPanel, starText;
    juce::Rectangle<float> pad, zBar;
    juce::Image bgImage, pathImage;
    juce::Rectangle<int> arcadeLabel;
    // 26.12. (abends): ARCADE selber spielen (Kern: core/XyzPlay.h). Die Spiele gehören diesem Fenster.
    juce::TextButton playBtn;
    bool selfPlay = true, mouseInPad = false;
    int gameSeen = -1;                         // welches Spiel zuletzt gestartet wurde (-1 = keins)
    juce::Point<float> gameMouse { 0.0f, 0.0f };   // Maus im Spielfeld, Einheiten -1..1 (Y nach oben)
    float shotFlash = 0.0f, hitFlash = 0.0f;
    psy::xyz::play::PongGame pongGame;
    psy::xyz::play::AsteroidsGame astGame;
    psy::xyz::play::SnakeGame snakeGame;
    psy::xyz::play::MazeGame mazeGame;
    int bgSkinHash = 0, bgWorld = -1;
    int world = 0;                          // 0 = Galaxie, 1 = Zen-Garten (nur das Bild)
    bool helpOpen = false;

    // Aufnahme der eigenen Bewegung
    psy::xyz::Recording rec;
    int recVersionSeen = -1;
    bool recArmed = false, recording = false;
    int recPrevMode = psy::xyz::Hand;
    double recStartMs = 0.0;
    std::vector<psy::xyz::RecSample> recSamples;

    // sparsames Neuzeichnen
    psy::xyz::P3 lastDrawn { -1.0f, -1.0f, -1.0f };
    int quietTicks = 0, slowTick = 0;
    std::array<int, 9> lastCcShown { { -2, -2, -2, -2, -2, -2, -2, -2, -2 } };

    // Zustand der Anzeige
    psy::xyz::Route route;
    psy::xyz::RouteCurve curve;
    psy::xyz::Game game;
    uint32_t seed = 7;
    psy::xyz::P3 shown;                     // wo der Punkt gerade gezeichnet wird
    double previewBeat = 0.0, lastTick = 0.0, shownBeat = 0.0;
    float twinkle = 0.0f;
    bool dragging = false, aiming = false, gesture = false;
    psy::xyz::P3 aimFrom; psy::xyz::Pt aimTo;
    int learnAxis = -1; double learnUntil = 0.0;

    static constexpr int trailMax = 44;   // 26.12.: kürzerer Schweif, weniger Staub pro Stück (CPU)
    std::array<psy::xyz::P3, trailMax> trail {};
    int trailN = 0;
    static constexpr int ballTrailMax = 28;
    std::array<psy::xyz::Pt, ballTrailMax> ballTrail {};
    int ballTrailN = 0;
    struct Burst { psy::xyz::Pt p; float age = 9.0f; uint32_t seed = 0; };
    std::array<Burst, 6> bursts {};
    int burstNext = 0;

    std::vector<psy::xyz::P3> pathPts;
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
    // ---- ARCADE selber spielen ----
    bool arcadeMode() const { return mode() >= psy::xyz::Pong; }
    bool playing() const { return arcadeMode() && selfPlay; }
    void refreshPlayButton()
    {
        playBtn.setButtonText (selfPlay ? U ("● SELBER SPIELEN") : U ("AUTOMATIK"));
        playBtn.setColour (juce::TextButton::buttonColourId, selfPlay ? Design::C::play.withAlpha (0.35f) : Design::C::raised);
    }
    // Spielfeld = Mittelpunkt ± halbe Größe (wie bei allen Bewegungen); Maus -> Einheiten -1..1
    void setGameMouse (juce::Point<float> pos)
    {
        const auto s = proc.xyzSettings();
        const float r = std::max (0.05f, 0.5f * psy::xyz::clamp01 (s.size));
        const auto n = toNorm (pos);
        gameMouse = { juce::jlimit (-1.0f, 1.0f, (n.x - psy::xyz::clamp01 (s.x)) / r), juce::jlimit (-1.0f, 1.0f, (n.y - psy::xyz::clamp01 (s.y)) / r) };
        mouseInPad = pad.contains (pos);
    }
    // Ein Zeitschritt des laufenden Spiels; legt die Stellung für den Synth ab
    void stepGame (const psy::xyz::Settings& s, float dt)
    {
        namespace pl = psy::xyz::play;
        const int m = mode();
        if (m != gameSeen)
        {
            gameSeen = m;
            const auto seed = (uint32_t) juce::Random::getSystemRandom().nextInt();
            if (m == psy::xyz::Pong) pongGame.reset (seed);
            else if (m == psy::xyz::Asteroids) astGame.reset (seed);
            else if (m == psy::xyz::Snake) snakeGame.reset (seed);
            else mazeGame.reset (seed);
        }
        const float beats = dt * (float) juce::jlimit (60.0, 220.0, proc.tempoForUi()) / 60.0f;
        psy::xyz::arcade::V3 out;
        int event = 0;
        if (m == psy::xyz::Pong)
        {
            event = pongGame.step (beats, dt, gameMouse.y);
            out = pongGame.out();
            if (event == 2) info (U ("PONG: Punkt für dich!  ") + juce::String (pongGame.scoreL) + " : " + juce::String (pongGame.scoreR));
            if (event == 3) info (U ("PONG: Punkt für den Computer.  ") + juce::String (pongGame.scoreL) + " : " + juce::String (pongGame.scoreR));
        }
        else if (m == psy::xyz::Asteroids)
        {
            event = astGame.step (dt, { (gameMouse.x + 1.0f) * 0.5f, (gameMouse.y + 1.0f) * 0.5f }, mouseInPad);
            out = astGame.out();
            if (event == 2) info (U ("ASTEROIDS: getroffen! Das Schiff kommt gleich wieder.  Punkte: ") + juce::String (astGame.score));
            if (event == 3) info (U ("ASTEROIDS: Welle ") + juce::String (astGame.wave) + U (" – mehr Brocken, etwas schneller."));
        }
        else if (m == psy::xyz::Snake)
        {
            const int n = pl::SnakeGame::N;
            event = snakeGame.step (beats, dt, juce::jlimit (0, n - 1, (int) ((gameMouse.x + 1.0f) * 0.5f * (float) n)), juce::jlimit (0, n - 1, (int) ((gameMouse.y + 1.0f) * 0.5f * (float) n)), mouseInPad);
            out = snakeGame.out();
            if (event == 3) info (U ("SNAKE: aus! Länge ") + juce::String (snakeGame.len) + U (" – gleich geht es neu los."));
        }
        else
        {
            const int n = psy::xyz::arcade::mazeN;
            const int col = juce::jlimit (0, n - 1, (int) ((gameMouse.x + 1.0f) * 0.5f * (float) n)), row = juce::jlimit (0, n - 1, (int) ((1.0f - gameMouse.y) * 0.5f * (float) n));
            event = mazeGame.step (beats, dt, mouseInPad ? col : mazeGame.player.x, mouseInPad ? row : mazeGame.player.y, true);
            out = mazeGame.out();
            if (event == 2) info (U ("MAZE: erwischt! Punkte: ") + juce::String (mazeGame.score));
            if (event == 3) info (U ("MAZE: Labyrinth leer – Level ") + juce::String (mazeGame.level) + U (", die UFOs werden schneller."));
        }
        if (event >= 2 || (event == 1 && m != psy::xyz::Snake)) hitFlash = 1.0f;
        const float r = 0.5f * psy::xyz::clamp01 (s.size), zr = r * psy::xyz::clamp01 (s.zMove);
        shown = { psy::xyz::clamp01 (psy::xyz::clamp01 (s.x) + r * out.x), psy::xyz::clamp01 (psy::xyz::clamp01 (s.y) + r * out.y), psy::xyz::clamp01 (psy::xyz::clamp01 (s.z) + zr * out.z) };
        proc.xyzGameX = shown.x; proc.xyzGameY = shown.y; proc.xyzGameZ = shown.z;
        proc.xyzGameLive = true;
    }
    bool trailJump (int a, int b) const
    {
        if (a < 0 || b < 0 || a >= trailN || b >= trailN) return false;
        return std::abs (trail[(size_t) a].x - trail[(size_t) b].x) > 0.3f || std::abs (trail[(size_t) a].y - trail[(size_t) b].y) > 0.3f;
    }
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
            case psy::xyz::Torus:     { const auto q = psy::xyz::torusKnot (v); return juce::String (q.a) + U (" × ") + juce::String (q.b); }
            case psy::xyz::Blume:     return juce::String (psy::xyz::flowerPetals (v)) + U (" Blätter");
            case psy::xyz::Stern:
            {
                const auto q = psy::xyz::starPolygon (v);
                return q.b == 1 ? (q.a == 3 ? U ("Dreieck") : q.a == 4 ? U ("Quadrat") : U ("Sechseck")) : q.a == 5 ? U ("Pentagramm") : juce::String (q.a) + U ("-Stern");
            }
            case psy::xyz::Spirale:   return juce::String (psy::xyz::spiralTurns (v)) + U (" Windungen");
            case psy::xyz::Pong:      return juce::String (psy::xyz::arcade::pongHitsPerRound (v)) + U (" Treffer");
            case psy::xyz::Asteroids: { const auto q = psy::xyz::arcade::shipCourse (v); return U ("Kurs ") + juce::String (q.a) + " : " + juce::String (q.b); }
            case psy::xyz::Snake:     return juce::String (psy::xyz::arcade::snakeFoodCount (v)) + U (" Futter");
            case psy::xyz::Maze:      return U ("Weg ") + juce::String (psy::xyz::arcade::shapeIndex (v) + 1);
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
            "STERNE: im Pad ziehen und loslassen = Kugel schleudern. Eingesammelte Sterne werden deine Bahn.",
            "TORUS: der Punkt wickelt sich um einen Ring – vorn groß, hinten klein. Mit „Kippen“ wandert die Bewegung auf eine andere Achse.",
            "BLUME des Lebens: jedes Blatt führt durch die Mitte zurück – dort atmet Z auf. „Form“ = Zahl der Blätter.",
            "STERN: gerade Kanten von Ecke zu Ecke, Z pulst an jeder Ecke. „Form“ wählt Pentagramm, Dreieck, Sieben-Stern …",
            "SPIRALE: aus der Mitte hinaus und wieder hinein. „Form“ = Zahl der Windungen.",
            "AUFNAHME: spielt deine eigene Bewegung als Loop. Noch keine? Unten AUFNEHMEN drücken und im Pad ziehen.",
            "PONG: der Ball läuft von selbst im Songtempo. Jeder Schlägertreffer ist ein Akzent auf Z. „Form“ = Winkel, „Eine Runde dauert“ = Tempo.",
            "ASTEROIDS: das Schiff fliegt von selbst. Am Rand springt es auf die andere Seite – X und Y springen mit. Z steigt, wenn ein Brocken nah kommt.",
            "SNAKE: die Schlange frisst sich von selbst durchs Feld. Mit jedem Futter wird sie länger und Z steigt eine Stufe. „Form“ = anderes Feld.",
            "MAZE: das Alien frisst die Punkte im Labyrinth, zwei UFOs sind hinter ihm her. Je näher ein UFO, desto höher Z." };
        static const char* playText[] = {
            "PONG: Maus rauf und runter = dein Schläger (links). Jeder Treffer ist ein Akzent auf Z. Oben am Pad: SELBER SPIELEN / AUTOMATIK.",
            "ASTEROIDS: das Schiff fliegt der Maus nach, Klick = Schuss. Z steigt, wenn ein Brocken nah kommt oder zerplatzt.",
            "SNAKE: die Schlange biegt zur Maus ab. Futter = länger und Z eine Stufe höher. Wand oder eigener Schwanz = neuer Anfang.",
            "MAZE: das Alien läuft durch die Gänge zur Maus und frisst die Punkte. Zwei UFOs jagen es – je näher, desto höher Z." };
        if (m >= psy::xyz::Pong && selfPlay) info (U (playText[(size_t) juce::jlimit (0, 3, m - (int) psy::xyz::Pong)]));
        else info (U (t[(size_t) juce::jlimit (0, (int) psy::xyz::numModes - 1, m)]));
        for (auto& [id, k] : knobs) k.s->updateText();
        pathDirty = true;
    }
    juce::String padHint() const
    {
        if (recording) return U ("AUFNAHME LÄUFT  ·  ziehen = X und Y  ·  Mausrad = Z  ·  loslassen = fertig");
        if (recArmed) return U ("BEREIT: jetzt im Pad ziehen – die Bewegung wird aufgenommen und läuft danach als Loop");
        if (mode() == psy::xyz::Sterne) return U ("Ziehen und loslassen = Kugel schleudern  ·  Mausrad = Z  ·  jeder getroffene Stern kommt in die Bahn");
        if (mode() == psy::xyz::Hand) return U ("Ziehen = X und Y  ·  Mausrad = Z  ·  Doppelklick = Mitte");
        if (mode() >= psy::xyz::Pong && selfPlay)
        {
            static const char* h[] = { "Maus rauf/runter = dein Schläger (links)  ·  Treffer = Akzent auf Z",
                                       "Das Schiff fliegt der Maus nach  ·  Klick = Schuss  ·  Z = Gefahr und Treffer",
                                       "Die Schlange biegt zur Maus ab  ·  Futter = länger, Z steigt  ·  Wand = neuer Anfang",
                                       "Das Alien läuft zur Maus  ·  Punkte fressen  ·  UFOs ausweichen – je näher, desto höher Z" };
            return U (h[(size_t) juce::jlimit (0, 3, mode() - (int) psy::xyz::Pong)]);
        }
        if (mode() >= psy::xyz::Pong) return U ("AUTOMATIK: das Spiel läuft von selbst im Songtempo  ·  Ziehen = Spielfeld verschieben  ·  „Form“ = Variante  ·  oben: SELBER SPIELEN");
        return U ("Ziehen = Mittelpunkt verschieben  ·  Mausrad = Z  ·  Doppelklick = Mitte");
    }
    juce::String starLine() const
    {
        const int have = game.numStars - game.remaining();
        juce::String s = U ("Bahn: ") + juce::String (route.n) + (route.n == 1 ? U (" Stern") : U (" Sterne"));
        s << U ("   ·   eingesammelt: ") << have << U (" von ") << game.numStars;
        s << U ("   ·   Aufnahme: ") << (rec.n >= 2 ? U ("vorhanden") : U ("keine"));
        if (recording) s << U ("\nAufnahme läuft: ") << juce::String (recBeatsNow() / 4.0, 1) << U (" Takte – loslassen, dann läuft sie als Loop.");
        else if (mode() == psy::xyz::Aufnahme) s << (rec.n >= 2 ? U ("\nDeine Bewegung läuft als Loop. „Größe“ macht sie kleiner oder größer, Ziehen im Pad verschiebt sie.")
                                                               : U ("\nNoch keine Aufnahme: AUFNEHMEN drücken, dann im Pad ziehen (Mausrad = Z)."));
        else if (mode() == psy::xyz::Maze) s << U ("\nMAZE: X und Y = das Alien, Z = Gefahr (je näher ein UFO, desto höher).");
        else if (mode() == psy::xyz::Pong) s << U ("\nPONG: X und Y = Ball, Z = Akzent bei jedem Schlägertreffer. Tipp: Z auf Filter oder Wavetable legen.");
        else if (mode() == psy::xyz::Asteroids) s << (selfPlay ? U ("\nASTEROIDS: X und Y = dein Schiff, Z = Gefahr und Treffer. Klick = Schuss.")
                                                                : U ("\nASTEROIDS: X und Y springen am Rand (wie ein Sägezahn), Z = Gefahr. „Glätten“ macht die Sprünge weich."));
        else if (mode() == psy::xyz::Snake) s << U ("\nSNAKE: X und Y = Kopf der Schlange, Z = Länge – steigt mit jedem Futter eine Stufe.");
        else if (mode() != psy::xyz::Sterne) s << U ("\nBewegung „STERNE“ wählen, dann im Pad die Kugel schleudern.");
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
    // ---- 26.12.: eigene Bewegung aufnehmen ----
    void armRecording (bool on)
    {
        recArmed = on;
        recBtn.setButtonText (on ? U ("●  BEREIT …") : U ("●  AUFNEHMEN"));
        if (on) recBtn.setColour (juce::TextButton::buttonColourId, Design::C::danger.withAlpha (0.55f));
        else recBtn.removeColour (juce::TextButton::buttonColourId);
        info (on ? U ("Aufnahme bereit: jetzt im Pad ziehen (Mausrad = Z). Loslassen = fertig. Höchstens 16 Takte.")
                 : U ("Aufnahme abgebrochen."));
        repaint();
    }
    double recBeatsNow() const { return (juce::Time::getMillisecondCounterHiRes() - recStartMs) / 1000.0 * proc.tempoForUi() / 60.0; }
    void startRecording (juce::Point<float> pos)
    {
        recPrevMode = mode();
        setParam ("xyzMode", (float) psy::xyz::Hand);   // während der Aufnahme folgt der Punkt der Maus (und sendet schon)
        recSamples.clear();
        recStartMs = juce::Time::getMillisecondCounterHiRes();
        recording = true;
        beginGesture();
        movePointTo (pos);
        pushRecSample();
    }
    void pushRecSample()
    {
        if (! recording || recSamples.size() >= 4000) return;
        const psy::xyz::P3 p { proc.apvts.getRawParameterValue ("xyzX")->load(), proc.apvts.getRawParameterValue ("xyzY")->load(), proc.apvts.getRawParameterValue ("xyzZ")->load() };
        recSamples.push_back ({ recBeatsNow(), p });
    }
    void finishRecording()
    {
        if (! recording) return;
        pushRecSample();
        recording = false;
        const double total = recSamples.empty() ? 0.0 : recSamples.back().beat;
        recArmed = false;
        recBtn.setButtonText (U ("●  AUFNEHMEN"));
        recBtn.removeColour (juce::TextButton::buttonColourId);
        if (total < 0.5 || recSamples.size() < 8)
        {
            setParam ("xyzMode", (float) recPrevMode);
            info (U ("Zu kurz – für eine Aufnahme mindestens einen halben Schlag lang ziehen."));
            repaint();
            return;
        }
        rec = psy::xyz::buildRecording (recSamples.data(), (int) recSamples.size(), total);
        proc.setXyzRecording (rec);
        recVersionSeen = proc.xyzRecVersion.load();
        const int rate = psy::xyz::rateIndexForBeats (total);
        setParam ("xyzRate", (float) rate);
        setParam ("xyzX", 0.5f); setParam ("xyzY", 0.5f); setParam ("xyzZ", 0.5f);
        setParam ("xyzSize", 0.8f); setParam ("xyzZMove", 0.5f);
        setParam ("xyzMode", (float) psy::xyz::Aufnahme);
        pathDirty = true;
        for (auto& [id, k] : knobs) k.s->updateText();
        info (U ("Aufgenommen: ") + juce::String (total / 4.0, 1) + U (" Takte – läuft jetzt als Loop über ") + rateBox.getItemText (rate) + U (". Das Ende gleitet weich zum Anfang."));
        repaint();
    }
    // ---- 26.12.: Welt (nur das Bild) ----
    void refreshWorldButton() { worldBtn.setButtonText (world == 0 ? U ("WELT: GALAXIE") : U ("WELT: ZEN-GARTEN")); }
    void setWorld (int w)
    {
        world = juce::jlimit (0, 1, w);
        proc.apvts.state.setProperty ("xyzWorld", world, nullptr);
        refreshWorldButton();
        bgImage = {}; pathImage = {}; pathDirty = true;
        info (world == 0 ? U ("Welt Galaxie: der Punkt ist ein Stern und zieht eine Milchstraße hinter sich her.")
                         : U ("Welt Zen-Garten: der Punkt ist ein Koi im Teich – je größer Z, desto näher an der Oberfläche."));
        repaint();
    }
    void repaintPad() { repaint (pad.getUnion (zBar.expanded (8.0f, 18.0f)).expanded (2.0f).getSmallestIntegerContainer()); }

    void surpriseMe()
    {
        auto& rnd = juce::Random::getSystemRandom();
        static const int pick[] = { psy::xyz::Kreis, psy::xyz::Lissajous, psy::xyz::Planet, psy::xyz::Torus, psy::xyz::Blume, psy::xyz::Stern, psy::xyz::Spirale };
        const int m = pick[rnd.nextInt (7)];
        setParam ("xyzMode", (float) m);
        setParam ("xyzShape", (float) rnd.nextInt (8) / 7.0f);
        setParam ("xyzSize", 0.55f + 0.45f * rnd.nextFloat());
        setParam ("xyzZMove", 0.3f + 0.7f * rnd.nextFloat());
        setParam ("xyzRate", (float) (2 + rnd.nextInt (3)));
        setParam ("xyzX", 0.5f); setParam ("xyzY", 0.5f);
        setParam ("xyzTilt", rnd.nextFloat() < 0.5f ? 0.0f : (float) juce::roundToInt ((rnd.nextFloat() * 1.4f - 0.7f) * 20.0f) / 20.0f);
        setParam ("xyzTurn", rnd.nextFloat() < 0.6f ? 0.0f : (float) juce::roundToInt ((rnd.nextFloat() * 1.4f - 0.7f) * 20.0f) / 20.0f);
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
        else proc.xyzGameLive = false;   // 26.12.: Seite nicht sichtbar = das Spiel ruht, es gilt die Automatik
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
        knobs["xyzShape"].s->setEnabled ((m >= psy::xyz::Kreis && m <= psy::xyz::Planet) || (m >= psy::xyz::Torus && m <= psy::xyz::Spirale) || m >= psy::xyz::Pong);
        for (auto* c : std::initializer_list<juce::Component*> { &tiltBar, &turnBar, &morphBar, &mode2Box, &morphRateBox }) c->setEnabled (m != psy::xyz::Hand);
        if (recording) { pushRecSample(); if (recBeatsNow() >= 64.0) { dragging = false; endGesture(); finishRecording(); } }
        if (const int rv = proc.xyzRecVersion.load(); rv != recVersionSeen) { recVersionSeen = rv; rec = proc.xyzRecording(); pathDirty = true; }
        if (const int w = juce::jlimit (0, 1, (int) proc.apvts.state.getProperty ("xyzWorld", world)); w != world) { world = w; refreshWorldButton(); bgImage = {}; pathImage = {}; }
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
        if (live) { shown = { proc.xyzUiX.load(), proc.xyzUiY.load(), proc.xyzUiZ.load() }; shownBeat = proc.xyzUiBeat.load(); }
        else
        {
            // aus: Vorschau im Tempo des Songs, damit man die Bewegung schon sieht (es wird nichts gesendet)
            previewBeat += (double) dt * proc.tempoForUi() / 60.0;
            shown = psy::xyz::position (s, curve, previewBeat, &rec);
            shownBeat = previewBeat;
        }
        // 26.12. (abends): ARCADE – selber spielen: das Spiel läuft hier im Fenster und gibt die Stellung vor
        playBtn.setVisible (m >= psy::xyz::Pong);
        shotFlash = std::max (0.0f, shotFlash - dt * 6.0f); hitFlash = std::max (0.0f, hitFlash - dt * 4.0f);
        if (playing() && ! recording) stepGame (s, dt);
        else { proc.xyzGameLive = false; gameSeen = -1; }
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
        for (float v : { s.x, s.y, s.z, s.size, s.shape, s.zMove, s.tilt, s.turn, s.morph }) h = (h ^ (uint64_t) (int64_t) std::lround (v * 2000.0f)) * (uint64_t) 1099511628211ull;
        h = (h ^ (uint64_t) (int64_t) (s.mode * 31 + route.n + s.mode2 * 977 + s.morphRounds * 7919 + recVersionSeen * 131)) * (uint64_t) 1099511628211ull;
        if (s.morphRounds > 0 && s.morph > 0.0f) h = (h ^ (uint64_t) (int64_t) std::lround (psy::xyz::morphAt (s, shownBeat) * 48.0f)) * (uint64_t) 1099511628211ull;   // Form wandert im Takt: Bahn in 48 Stufen nachziehen
        if (h != pathHash) { pathHash = h; pathDirty = true; for (auto& [id, k] : knobs) if (id == "xyzShape") k.s->updateText(); }

        // 26.12.: nur neu zeichnen, wenn sich etwas bewegt. Steht alles still, genügt das Funkeln fünfmal pro Sekunde.
        const bool moved = std::abs (shown.x - lastDrawn.x) > 0.0006f || std::abs (shown.y - lastDrawn.y) > 0.0006f || std::abs (shown.z - lastDrawn.z) > 0.002f;
        bool burstOn = false; for (auto& b : bursts) burstOn = burstOn || b.age < 1.0f;
        const bool busy = moved || game.flying || ballTrailN > 0 || burstOn || aiming || recording || pathDirty || m >= psy::xyz::Pong;
        quietTicks = busy ? 0 : quietTicks + 1;
        const bool settle = quietTicks < trailMax + 4;            // der Schweif läuft noch aus
        if (busy || settle || (++slowTick % 6) == 0) { lastDrawn = shown; repaintPad(); }
        bool ccChanged = false;
        for (int i = 0; i < 9; ++i) { const int v = proc.xyzUiCc[(size_t) i].load(); if (v != lastCcShown[(size_t) i]) { lastCcShown[(size_t) i] = v; ccChanged = true; } }
        if (ccChanged || moved) for (auto& a : axis) repaint (a.meter);
        if (game.flying || pathDirty || recording) repaint (starPanel);
    }

    // Für Tests: Pad-Fläche und Aufnahme-Knopf
    juce::Rectangle<float> padBounds() const { return pad; }
    void armRecordingForTest() { armRecording (true); }
    // Für Tests und Screenshots: Maus im Spielfeld (Einheiten -1..1), Schuss, Automatik/Selber spielen
    void gameMouseForTest (float ux, float uy, bool inside) { gameMouse = { ux, uy }; mouseInPad = inside; }
    void setSelfPlayForTest (bool on) { selfPlay = on; gameSeen = -1; refreshPlayButton(); }
    bool fireForTest() { return astGame.fire(); }
    int gameScoreForTest() const { const int m = mode(); return m == psy::xyz::Pong ? pongGame.scoreL + pongGame.scoreR + pongGame.rally : m == psy::xyz::Asteroids ? astGame.score : m == psy::xyz::Snake ? snakeGame.score : mazeGame.score; }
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
        bgWorld = world;
        juce::Graphics g (bgImage);
        const auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h);
        if (world == 1) { renderZenGarden (g, (float) w, (float) h); bgSkinHash = (int) (C::accent.getARGB() ^ (C::mod.getARGB() * 3u) ^ (C::play.getARGB() * 7u)); return; }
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

    // ---- 26.12.: Welt „Zen-Garten“ – Teich von oben, geharkter Sand, Steine, Seerosen, ein Ahorn am Ufer (eigene Zeichnung) ----
    static juce::Colour zenWater() { return juce::Colour (0xff0f3a3d); }
    static juce::Colour zenSand()  { return juce::Colour (0xffcfc6ad); }
    static juce::Colour zenKoi()   { return juce::Colour (0xffff7a2e); }
    void renderZenGarden (juce::Graphics& g, float w, float h)
    {
        const auto r = juce::Rectangle<float> (0, 0, w, h);
        // Sand mit geharkten Linien: feine Bögen um die Mitte
        g.setColour (zenSand().darker (0.55f));
        g.fillRect (r);
        g.setColour (zenSand().withAlpha (0.16f));
        for (int i = 0; i < 46; ++i)
        {
            const float rad = w * (0.36f + 0.016f * (float) i);
            g.drawEllipse (w * 0.5f - rad, h * 0.52f - rad * 0.94f, 2.0f * rad, 1.88f * rad, 1.1f);
        }
        // Teich: weiche, unregelmäßige Form
        juce::Path pond;
        const int np = 14;
        for (int i = 0; i <= np + 2; ++i)
        {
            const float a = 6.2831853f * (float) (i % np) / (float) np;
            const float rr = 0.455f + 0.03f * std::sin (3.0f * a + 0.6f) + 0.018f * std::sin (5.0f * a + 2.1f);
            const juce::Point<float> q (w * (0.5f + rr * std::cos (a)), h * (0.52f + rr * 0.96f * std::sin (a)));
            if (i == 0) pond.startNewSubPath (q); else pond.lineTo (q);
        }
        pond.closeSubPath();
        pond = pond.createPathWithRoundedCorners (w * 0.12f);
        g.setColour (juce::Colour (0xff3a342a));                                     // feuchter Uferrand
        g.strokePath (pond, juce::PathStrokeType (w * 0.022f));
        {
            juce::Graphics::ScopedSaveState st (g);
            g.reduceClipRegion (pond);
            g.setGradientFill (juce::ColourGradient (zenWater().brighter (0.25f), w * 0.42f, h * 0.40f, zenWater().darker (0.75f), w * 0.95f, h * 1.0f, true));
            g.fillRect (r);
            // Lichtflecken auf dem Wasser
            auto blob = [&] (float cx, float cy, float rad, juce::Colour c, float a)
            {
                g.setGradientFill (juce::ColourGradient (c.withAlpha (a), cx * w, cy * h, c.withAlpha (0.0f), cx * w + rad * w, cy * h, true));
                g.fillEllipse (cx * w - rad * w, cy * h - rad * w, 2.0f * rad * w, 2.0f * rad * w);
            };
            blob (0.34f, 0.36f, 0.30f, juce::Colour (0xff7fd6c8), 0.13f);
            blob (0.68f, 0.66f, 0.26f, juce::Colour (0xff3f8f9a), 0.12f);
            // feine Wellenlinien
            g.setColour (juce::Colours::white.withAlpha (0.035f));
            for (uint32_t i = 0; i < 70; ++i)
            {
                const float x = psy::xyz::rnd01 (41u, i) * w, y = psy::xyz::rnd01 (42u, i) * h, len = (8.0f + 26.0f * psy::xyz::rnd01 (43u, i)) * w / 560.0f;
                g.drawLine (x, y, x + len, y + len * 0.08f, 1.0f);
            }
            // Messraster: Mitte und Ringe (sehr leise)
            g.setColour (juce::Colours::white.withAlpha (0.05f));
            g.drawVerticalLine ((int) (w * 0.5f), 0.0f, h);
            g.drawHorizontalLine ((int) (h * 0.5f), 0.0f, w);
            for (float q : { 0.25f, 0.5f }) g.drawEllipse (w * (0.5f - q), h * (0.5f - q), w * 2.0f * q, h * 2.0f * q, 1.0f);
            // Seerosenblätter
            for (uint32_t i = 0; i < 9; ++i)
            {
                const float a = 6.2831853f * psy::xyz::rnd01 (51u, i), rr = 0.30f + 0.13f * psy::xyz::rnd01 (52u, i);
                const float cx = w * (0.5f + rr * std::cos (a)), cy = h * (0.52f + rr * std::sin (a)), rad = w * (0.022f + 0.02f * psy::xyz::rnd01 (53u, i));
                juce::Path leaf;
                const float cut = 6.2831853f * psy::xyz::rnd01 (54u, i);
                leaf.addPieSegment (cx - rad, cy - rad, 2.0f * rad, 2.0f * rad, cut + 0.22f, cut + 6.2831853f - 0.22f, 0.0f);
                g.setColour (juce::Colour (0xff2f6b3c).interpolatedWith (juce::Colour (0xff4f8f4a), psy::xyz::rnd01 (55u, i)).withAlpha (0.9f));
                g.fillPath (leaf);
                g.setColour (juce::Colour (0xff1c4026).withAlpha (0.8f));
                g.strokePath (leaf, juce::PathStrokeType (1.0f));
                if (i % 3 == 0)   // Blüte
                {
                    for (int k = 0; k < 6; ++k)
                    {
                        const float pa = 6.2831853f * (float) k / 6.0f;
                        g.setColour (juce::Colour (0xfff7c6d8).withAlpha (0.95f));
                        g.fillEllipse (cx + std::cos (pa) * rad * 0.38f - rad * 0.26f, cy + std::sin (pa) * rad * 0.38f - rad * 0.26f, rad * 0.52f, rad * 0.52f);
                    }
                    g.setColour (juce::Colour (0xffffe08a)); g.fillEllipse (cx - rad * 0.16f, cy - rad * 0.16f, rad * 0.32f, rad * 0.32f);
                }
            }
        }
        // Steine am Ufer
        for (uint32_t i = 0; i < 11; ++i)
        {
            const float a = 6.2831853f * ((float) i + 0.35f * psy::xyz::rnd01 (61u, i)) / 11.0f;
            const float cx = w * (0.5f + 0.475f * std::cos (a)), cy = h * (0.52f + 0.46f * std::sin (a));
            const float rx = w * (0.022f + 0.03f * psy::xyz::rnd01 (62u, i)), ry = rx * (0.6f + 0.3f * psy::xyz::rnd01 (63u, i));
            g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillEllipse (cx - rx + 2.0f, cy - ry + 3.0f, 2.0f * rx, 2.0f * ry);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff8b8d8a), cx - rx * 0.4f, cy - ry * 0.6f, juce::Colour (0xff3c3f40), cx + rx, cy + ry, true));
            g.fillEllipse (cx - rx, cy - ry, 2.0f * rx, 2.0f * ry);
        }
        // Ahorn oben links: Stamm und Äste, darüber rote Blattwolken; ein paar Blätter liegen auf dem Wasser
        {
            juce::Path trunk;
            trunk.startNewSubPath (w * 0.02f, h * 0.02f);
            trunk.quadraticTo (w * 0.10f, h * 0.10f, w * 0.13f, h * 0.20f);
            trunk.quadraticTo (w * 0.16f, h * 0.27f, w * 0.25f, h * 0.29f);
            juce::Path b1; b1.startNewSubPath (w * 0.11f, h * 0.14f); b1.quadraticTo (w * 0.20f, h * 0.12f, w * 0.28f, h * 0.15f);
            juce::Path b2; b2.startNewSubPath (w * 0.13f, h * 0.20f); b2.quadraticTo (w * 0.10f, h * 0.30f, w * 0.12f, h * 0.38f);
            g.setColour (juce::Colour (0xff2a1c14));
            g.strokePath (trunk, juce::PathStrokeType (w * 0.020f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.strokePath (b1, juce::PathStrokeType (w * 0.010f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.strokePath (b2, juce::PathStrokeType (w * 0.009f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            for (uint32_t i = 0; i < 260; ++i)
            {
                const uint32_t cl = i % 5u;
                static const float ccx[5] = { 0.10f, 0.22f, 0.29f, 0.12f, 0.19f }, ccy[5] = { 0.08f, 0.11f, 0.24f, 0.33f, 0.22f }, cr[5] = { 0.10f, 0.09f, 0.08f, 0.07f, 0.08f };
                const float a = 6.2831853f * psy::xyz::rnd01 (71u, i), d = cr[cl] * std::sqrt (psy::xyz::rnd01 (72u, i));
                const float x = w * (ccx[cl] + d * std::cos (a)), y = h * (ccy[cl] + d * std::sin (a)), sz = w * (0.008f + 0.012f * psy::xyz::rnd01 (73u, i));
                const float t = psy::xyz::rnd01 (74u, i);
                g.setColour (juce::Colour (0xff8e1f1f).interpolatedWith (juce::Colour (0xffe8662e), t).withAlpha (0.78f));
                g.fillEllipse (x - sz * 0.5f, y - sz * 0.5f, sz, sz * 0.8f);
            }
            for (uint32_t i = 0; i < 14; ++i)
            {
                const float x = w * (0.16f + 0.5f * psy::xyz::rnd01 (81u, i)), y = h * (0.2f + 0.55f * psy::xyz::rnd01 (82u, i)), sz = w * 0.011f;
                g.setColour (juce::Colour (0xffd8492a).withAlpha (0.75f));
                g.fillEllipse (x, y, sz, sz * 0.6f);
            }
        }
        // Steinlaterne unten rechts (von oben: Quadrat mit Dach und Licht)
        {
            const float cx = w * 0.90f, cy = h * 0.90f, sz = w * 0.055f;
            g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (cx - sz + 3.0f, cy - sz + 4.0f, 2.0f * sz, 2.0f * sz, 3.0f);
            g.setColour (juce::Colour (0xff6d6f6c)); g.fillRoundedRectangle (cx - sz, cy - sz, 2.0f * sz, 2.0f * sz, 3.0f);
            g.setColour (juce::Colour (0xff4a4c4a)); g.drawRoundedRectangle (cx - sz * 0.62f, cy - sz * 0.62f, sz * 1.24f, sz * 1.24f, 2.0f, 1.5f);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xffffd98a).withAlpha (0.9f), cx, cy, juce::Colour (0xffffb347).withAlpha (0.0f), cx + sz * 1.6f, cy, true));
            g.fillEllipse (cx - sz * 1.6f, cy - sz * 1.6f, sz * 3.2f, sz * 3.2f);
        }
        // Rand dunkler (Vignette)
        g.setGradientFill (juce::ColourGradient (juce::Colours::transparentBlack, w * 0.5f, h * 0.5f, juce::Colours::black.withAlpha (0.5f), 0.0f, 0.0f, true));
        g.fillRect (r);
    }

    // Koi von oben: Körper in Schwimmrichtung, weiß-orange gefleckt, Schwanzflosse schlägt
    void drawKoi (juce::Graphics& g, juce::Point<float> c, float len, float angle, float alpha, float wag) const
    {
        juce::Graphics::ScopedSaveState st (g);
        g.addTransform (juce::AffineTransform::rotation (angle).translated (c.x, c.y));
        const float wd = len * 0.30f;
        g.setColour (juce::Colours::black.withAlpha (0.22f * alpha));
        g.fillEllipse (-len * 0.5f + 2.0f, -wd * 0.5f + 4.0f, len, wd);
        juce::Path tail;
        const float tw = std::sin (wag) * len * 0.16f;
        tail.startNewSubPath (-len * 0.38f, 0.0f);
        tail.quadraticTo (-len * 0.62f, tw - wd * 0.55f, -len * 0.80f, tw - wd * 0.42f);
        tail.quadraticTo (-len * 0.66f, tw, -len * 0.80f, tw + wd * 0.42f);
        tail.quadraticTo (-len * 0.62f, tw + wd * 0.55f, -len * 0.38f, 0.0f);
        g.setColour (zenKoi().interpolatedWith (juce::Colours::white, 0.35f).withAlpha (0.85f * alpha));
        g.fillPath (tail);
        juce::Path fins;
        fins.addTriangle (len * 0.10f, -wd * 0.40f, -len * 0.08f, -wd * 1.0f, -len * 0.10f, -wd * 0.30f);
        fins.addTriangle (len * 0.10f, wd * 0.40f, -len * 0.08f, wd * 1.0f, -len * 0.10f, wd * 0.30f);
        g.setColour (juce::Colours::white.withAlpha (0.55f * alpha)); g.fillPath (fins);
        juce::Path body;
        body.startNewSubPath (len * 0.5f, 0.0f);
        body.quadraticTo (len * 0.36f, -wd * 0.62f, 0.0f, -wd * 0.52f);
        body.quadraticTo (-len * 0.30f, -wd * 0.34f, -len * 0.42f, 0.0f);
        body.quadraticTo (-len * 0.30f, wd * 0.34f, 0.0f, wd * 0.52f);
        body.quadraticTo (len * 0.36f, wd * 0.62f, len * 0.5f, 0.0f);
        g.setColour (juce::Colour (0xfffff6ea).withAlpha (alpha)); g.fillPath (body);
        {
            juce::Graphics::ScopedSaveState st2 (g);
            g.reduceClipRegion (body);
            g.setColour (zenKoi().withAlpha (alpha));
            g.fillEllipse (len * 0.12f, -wd * 0.7f, len * 0.36f, wd * 1.0f);
            g.fillEllipse (-len * 0.26f, -wd * 0.2f, len * 0.30f, wd * 0.9f);
            g.setColour (juce::Colour (0xff1d1d1f).withAlpha (0.85f * alpha));
            g.fillEllipse (-len * 0.04f, -wd * 0.55f, len * 0.12f, wd * 0.4f);
        }
        g.setColour (juce::Colour (0xff1d1d1f).withAlpha (alpha));
        g.fillEllipse (len * 0.34f, -wd * 0.30f, len * 0.045f, len * 0.045f);
        g.fillEllipse (len * 0.34f, wd * 0.30f - len * 0.045f, len * 0.045f, len * 0.045f);
    }
    // Lotusblüte (Zen-Garten: die Sterne des Spiels)
    static void drawLotus (juce::Graphics& g, juce::Point<float> c, float rad, float alpha, bool open)
    {
        for (int ring = 0; ring < 2; ++ring)
            for (int k = 0; k < 8; ++k)
            {
                const float a = 6.2831853f * ((float) k + 0.5f * (float) ring) / 8.0f, rr = rad * (ring == 0 ? 0.62f : 0.34f), sz = rad * (ring == 0 ? 0.62f : 0.5f);
                g.setColour ((ring == 0 ? juce::Colour (0xfff2a9c4) : juce::Colour (0xfffbe3ec)).withAlpha ((open ? 0.95f : 0.6f) * alpha));
                g.fillEllipse (c.x + std::cos (a) * rr - sz * 0.5f, c.y + std::sin (a) * rr - sz * 0.5f, sz, sz);
            }
        g.setColour (juce::Colour (0xffffd76a).withAlpha (alpha)); g.fillEllipse (c.x - rad * 0.2f, c.y - rad * 0.2f, rad * 0.4f, rad * 0.4f);
    }

    // Bahn als Bild: einmal rechnen, wenn sich die Form ändert. Die Tiefe (Z) macht die Linie vorn heller und dicker.
    void rebuildPath (const psy::xyz::Settings& s)
    {
        using namespace Design;
        pathDirty = false;
        pathPts.clear();
        const int w = std::max (8, (int) pad.getWidth()), h = std::max (8, (int) pad.getHeight());
        pathImage = juce::Image (juce::Image::ARGB, w, h, true);
        if (s.mode == psy::xyz::Hand || (s.mode == psy::xyz::Sterne && route.n < 2 && s.morph <= 0.0f) || (s.mode == psy::xyz::Aufnahme && rec.n < 2 && s.morph <= 0.0f)) return;
        auto fixed = s; fixed.morphRounds = 0;                 // gezeichnet wird die Form, wie sie gerade überblendet ist
        if (s.morphRounds > 0) fixed.morph = psy::xyz::morphAt (s, shownBeat);
        const int n = 420;
        pathPts.reserve ((size_t) n + 1);
        for (int i = 0; i <= n; ++i) pathPts.push_back (psy::xyz::position (fixed, curve, s.beats * (double) i / (double) n, &rec));
        juce::Graphics g (pathImage);
        const float u = (float) w / 560.0f;
        const bool starsMode = s.mode == psy::xyz::Sterne;
        const auto glow = world == 1 ? juce::Colours::white : C::accent.interpolatedWith (C::mod, 0.5f);
        const auto core = world == 1 ? juce::Colours::white : C::text;
        auto pt = [&] (const psy::xyz::P3& q) { return juce::Point<float> (q.x * (float) w, (1.0f - q.y) * (float) h); };
        // 26.12. (3): Sprung (ASTEROIDS: über den Rand) = die Linie setzt neu an, statt quer durchs Pad zu laufen
        auto jump = [] (const psy::xyz::P3& a, const psy::xyz::P3& b) { return std::abs (a.x - b.x) > 0.3f || std::abs (a.y - b.y) > 0.3f; };
        juce::Path whole;
        for (size_t i = 0; i < pathPts.size(); ++i) { if (i == 0 || jump (pathPts[i - 1], pathPts[i])) whole.startNewSubPath (pt (pathPts[i])); else whole.lineTo (pt (pathPts[i])); }
        g.setColour (glow.withAlpha (starsMode ? 0.10f : 0.07f));
        g.strokePath (whole, juce::PathStrokeType ((starsMode ? 26.0f : 14.0f) * u, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        // in 28 Stücken: vorn (Z groß) hell und kräftig, hinten dünn und blass
        const int chunks = 28, per = n / chunks;
        for (int c = 0; c < chunks; ++c)
        {
            juce::Path part; float zsum = 0.0f;
            for (int k = 0; k <= per; ++k)
            {
                const int qi = std::min (n, c * per + k);
                const auto& q = pathPts[(size_t) qi];
                zsum += q.z;
                if (k == 0 || jump (pathPts[(size_t) (qi - 1)], q)) part.startNewSubPath (pt (q)); else part.lineTo (pt (q));
            }
            const float z = zsum / (float) (per + 1);
            g.setColour ((world == 1 ? juce::Colours::white : C::accent).withAlpha (0.06f + 0.16f * z));
            g.strokePath (part, juce::PathStrokeType ((3.0f + 6.0f * z) * u, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (core.withAlpha (0.10f + 0.30f * z));
            g.strokePath (part, juce::PathStrokeType (0.8f + 1.0f * z, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }

    void drawPad (juce::Graphics& g)
    {
        using namespace Design;
        if (pad.isEmpty()) return;
        const int skinHash = (int) (C::accent.getARGB() ^ (C::mod.getARGB() * 3u) ^ (C::play.getARGB() * 7u));
        if (bgImage.isNull() || skinHash != bgSkinHash || bgWorld != world) { renderBackground(); pathImage = {}; }
        const auto s = proc.xyzSettings();
        if (pathDirty || pathImage.isNull()) rebuildPath (s);
        const bool live = proc.flag ("xyzOn") || learnAxis >= 0;
        const float dim = live ? 1.0f : 0.55f;
        const float u = pad.getWidth() / 560.0f;   // Maßstab: alles wächst mit dem Pad
        const bool zen = world == 1;

        juce::Graphics::ScopedSaveState save (g);
        juce::Path clip; clip.addRoundedRectangle (pad, 10.0f);
        g.reduceClipRegion (clip);
        // 26.12. (abends): ARCADE = eigener Retro-Bildschirm – keine Galaxie, kein Schweif, kein Koi
        const bool retro = s.mode >= psy::xyz::Pong;
        if (retro) drawRetro (g, s, u, live);
        if (! retro)
        {
        g.drawImageAt (bgImage, (int) pad.getX(), (int) pad.getY());
        g.setOpacity (dim);
        g.drawImageAt (pathImage, (int) pad.getX(), (int) pad.getY());
        g.setOpacity (1.0f);

        // Sterne des Spiels (Zen-Garten: Lotusblüten)
        if (s.mode == psy::xyz::Sterne)
        {
            for (int i = 0; i < game.numStars; ++i)
            {
                if (game.got[(size_t) i]) continue;
                const auto c = toPad (game.stars[(size_t) i].x, game.stars[(size_t) i].y);
                const float tw = 0.75f + 0.25f * std::sin (twinkle * (1.6f + 0.23f * (float) i) + (float) i * 1.7f);
                if (zen) drawLotus (g, c, 11.0f * u * (0.9f + 0.1f * tw), 0.95f, true);
                else glint (g, c, 4.2f * u * tw, C::play.interpolatedWith (C::text, 0.45f), 0.95f, 0.12f * std::sin (twinkle * 0.5f + (float) i));
            }
            // eingesammelt = Knoten der Bahn, nummeriert in der Reihenfolge
            g.setFont (T::font (std::max (9.5f, 10.5f * u), true));
            for (int k = 0; k < route.n; ++k)
            {
                const auto c = toPad (route.p[(size_t) k].x, route.p[(size_t) k].y);
                if (zen) drawLotus (g, c, 7.0f * u, 0.8f * dim, false);
                else glint (g, c, 3.0f * u, C::accent.interpolatedWith (C::text, 0.3f), 0.9f * dim, 0.7853982f);
                g.setColour ((zen ? juce::Colours::white : C::accent).withAlpha (0.55f * dim));
                g.drawEllipse (juce::Rectangle<float> (20.0f * u, 20.0f * u).withCentre (c), 1.0f);
                g.setColour ((zen ? juce::Colours::white : C::text).withAlpha (0.8f * dim));
                g.drawText (juce::String (k + 1), juce::Rectangle<float> (22.0f, 14.0f).withCentre (c.translated (14.0f * u, -13.0f * u)), juce::Justification::centred);
            }
        }

        const auto pc = toPad (shown.x, shown.y);
        if (zen)
        {
            // Spur des Koi: Wellenringe, die größer und blasser werden
            for (int i = 2; i < trailN; i += 5)
            {
                const float fresh = (float) i / (float) std::max (1, trailN - 1), age = 1.0f - fresh;
                const auto c = toPad (trail[(size_t) i].x, trail[(size_t) i].y);
                const float rad = (4.0f + 30.0f * age) * u;
                g.setColour (juce::Colours::white.withAlpha (0.20f * fresh * dim));
                g.drawEllipse (c.x - rad, c.y - rad * 0.9f, 2.0f * rad, 1.8f * rad, 1.0f + 0.8f * fresh);
            }
            if (trailN > 2)
            {
                juce::Path wake;
                for (int i = std::max (0, trailN - 14); i < trailN; ++i) { const auto q = toPad (trail[(size_t) i].x, trail[(size_t) i].y); if (wake.isEmpty() || trailJump (i - 1, i)) wake.startNewSubPath (q); else wake.lineTo (q); }
                g.setColour (juce::Colours::white.withAlpha (0.14f * dim));
                g.strokePath (wake, juce::PathStrokeType (5.0f * u, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
            // fallende Ahornblätter treiben langsam über das Wasser
            for (uint32_t i = 0; i < 7; ++i)
            {
                const float ph = psy::xyz::frac ((double) twinkle * (0.012 + 0.006 * psy::xyz::rnd01 (91u, i)) + psy::xyz::rnd01 (92u, i));
                const float x = pad.getX() + pad.getWidth() * (0.12f + 0.76f * psy::xyz::rnd01 (93u, i) + 0.05f * std::sin (twinkle * 0.3f + (float) i));
                const float y = pad.getY() + pad.getHeight() * (0.05f + 0.9f * ph);
                juce::Graphics::ScopedSaveState st (g);
                g.addTransform (juce::AffineTransform::rotation (twinkle * 0.2f + (float) i, x, y));
                g.setColour (juce::Colour (0xffe0562c).withAlpha (0.8f * std::sin (3.14159f * ph)));
                g.fillEllipse (x - 4.5f * u, y - 2.6f * u, 9.0f * u, 5.2f * u);
            }
        }
        else if (trailN > 2)
        {
            // Milchstraße hinter dem Punkt: ein Lichtband, das nach hinten breiter und blasser wird, voller Sternenstaub;
            // nur ganz vorn ein dünner heller Kern (wie der Kopf eines Kometen). 26.12.: Band in Doppelschritten, halb so viel Staub.
            const auto round = juce::PathStrokeType::rounded;
            auto seg = [&] (int a, int b) { juce::Path p; p.startNewSubPath (toPad (trail[(size_t) a].x, trail[(size_t) a].y)); p.lineTo (toPad (trail[(size_t) b].x, trail[(size_t) b].y)); return p; };
            for (int i = 2; i < trailN; i += 2)   // 1. weiches Band
            {
                if (trailJump (i - 2, i - 1) || trailJump (i - 1, i)) continue;   // 26.12. (3): kein Band quer durchs Pad, wenn der Punkt springt
                const float fresh = (float) i / (float) (trailN - 1), age = 1.0f - fresh;
                g.setColour (C::mod.interpolatedWith (C::accent, fresh).withAlpha (0.07f * (0.25f + fresh) * dim));
                g.strokePath (seg (i - 2, i), juce::PathStrokeType ((9.0f + 30.0f * age) * u, juce::PathStrokeType::curved, round));
            }
            for (int i = 1; i < trailN; ++i)   // 2. Sternenstaub
            {
                if (trailJump (i - 1, i)) continue;
                const float fresh = (float) i / (float) (trailN - 1), age = 1.0f - fresh;
                const auto a = toPad (trail[(size_t) (i - 1)].x, trail[(size_t) (i - 1)].y), b = toPad (trail[(size_t) i].x, trail[(size_t) i].y);
                const auto d = b - a;
                const float len = std::max (0.001f, d.getDistanceFromOrigin());
                const juce::Point<float> nrm (-d.y / len, d.x / len);
                for (uint32_t k = 0; k < 9; ++k)
                {
                    const uint32_t id = (uint32_t) ((trailSerial + (uint32_t) i) * 18u + k);
                    const float along = psy::xyz::rnd01 (11u, id), br = psy::xyz::rnd01 (14u, id), tint = psy::xyz::rnd01 (15u, id);
                    const float side = psy::xyz::rnd01 (12u, id) + psy::xyz::rnd01 (13u, id) - 1.0f;   // zur Mitte des Bandes dichter
                    const auto q = a + d * along + nrm * (side * (2.5f + 24.0f * age) * u);
                    const juce::Colour col = tint > 0.86f ? C::play.interpolatedWith (juce::Colours::white, 0.4f)
                                           : tint > 0.5f ? juce::Colours::white.interpolatedWith (C::accent, 0.25f)
                                                         : C::accent.interpolatedWith (C::mod, age);
                    const float al = (0.2f + 0.8f * br * br) * (0.12f + 0.88f * fresh * fresh) * dim;
                    const float sz = (0.9f + 2.3f * br * br * br) * (0.75f + 0.5f * fresh) * u;
                    g.setColour (col.withAlpha (al));
                    g.fillRect (q.x - sz * 0.5f, q.y - sz * 0.5f, sz, sz);
                    if (br > 0.96f && fresh > 0.3f)   // ganz vereinzelt ein funkelnder Stern im Staub
                    {
                        g.setColour (juce::Colours::white.withAlpha (0.4f * al));
                        g.fillRect (q.x - sz * 1.9f, q.y - 0.25f, sz * 3.8f, 0.5f);
                        g.fillRect (q.x - 0.25f, q.y - sz * 1.9f, 0.5f, sz * 3.8f);
                    }
                }
            }
            for (int i = std::max (1, trailN - trailN / 3); i < trailN; ++i)   // 3. heller Kern, nur das vorderste Drittel
            {
                if (trailJump (i - 1, i)) continue;
                const float f = (float) (i - (trailN - trailN / 3)) / (float) std::max (1, trailN / 3);
                g.setColour (C::accent.interpolatedWith (juce::Colours::white, 0.5f).withAlpha (0.22f * f * dim));
                g.strokePath (seg (i - 1, i), juce::PathStrokeType ((2.0f + 5.0f * f) * u, juce::PathStrokeType::curved, round));
                g.setColour (juce::Colours::white.withAlpha (0.75f * f * f * dim));
                g.strokePath (seg (i - 1, i), juce::PathStrokeType ((0.8f + 1.6f * f) * u, juce::PathStrokeType::curved, round));
            }
        }

        // Fadenkreuz zum Punkt: X und Y in ihren Farben
        g.setColour (axisColour (0).withAlpha (0.28f * dim));
        g.drawVerticalLine ((int) pc.x, pad.getY(), pad.getBottom());
        g.setColour (axisColour (1).withAlpha (0.28f * dim));
        g.drawHorizontalLine ((int) pc.y, pad.getX(), pad.getRight());

        // 26.12.: Z als großer Kreis – er wächst deutlich mit Z (12 bis 64 Pixel Radius bei normaler Größe) und leuchtet heller.
        const float zRad = (12.0f + 52.0f * shown.z) * u;
        const auto zCol = axisColour (2);
        g.setGradientFill (juce::ColourGradient (zCol.withAlpha ((0.05f + 0.22f * shown.z) * dim), pc.x, pc.y, zCol.withAlpha (0.0f), pc.x + zRad, pc.y, true));
        g.fillEllipse (pc.x - zRad, pc.y - zRad, 2.0f * zRad, 2.0f * zRad);
        g.setColour (zCol.withAlpha ((0.35f + 0.6f * shown.z) * dim));
        g.drawEllipse (pc.x - zRad, pc.y - zRad, 2.0f * zRad, 2.0f * zRad, 1.2f + 1.6f * shown.z);
        if (zen)
        {
            float ang = 0.0f;
            if (trailN > 3)
            {
                const auto a = toPad (trail[(size_t) (trailN - 4)].x, trail[(size_t) (trailN - 4)].y);
                if (a.getDistanceFrom (pc) > 0.5f) koiAngle = std::atan2 (pc.y - a.y, pc.x - a.x);
            }
            ang = koiAngle;
            drawKoi (g, pc, (30.0f + 34.0f * shown.z) * u, ang, (0.6f + 0.4f * shown.z) * (live ? 1.0f : 0.75f), twinkle * 7.0f);
        }
        else
        {
            const float zr = (3.6f + 6.0f * shown.z) * u;
            glint (g, pc, zr, C::accent.interpolatedWith (juce::Colours::white, 0.35f), dim, twinkle * 0.35f);
        }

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

        }   // Ende: nicht ARCADE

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
        if (recording || recArmed)
        {
            const bool blink = recording && std::fmod (twinkle, 1.0f) < 0.5f;
            g.setColour (C::danger.withAlpha (recording ? (blink ? 1.0f : 0.55f) : 0.9f));
            g.setFont (T::font (T::body, true).withExtraKerningFactor (0.1f));
            g.drawText (recording ? U ("●  AUFNAHME  ·  ") + juce::String (recBeatsNow() / 4.0, 1) + U (" TAKTE") : U ("●  BEREIT – JETZT IM PAD ZIEHEN"),
                        pad.withHeight (26.0f).translated (0.0f, 4.0f), juce::Justification::centred);
            g.setColour (C::danger.withAlpha (0.8f));
            g.drawRoundedRectangle (pad.reduced (1.5f), 10.0f, 2.0f);
        }
        else if (! live)
        {
            g.setColour ((zen ? juce::Colours::white : C::text).withAlpha (0.6f));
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
        if (helpOpen)
        {
            g.setColour (juce::Colours::black.withAlpha (0.78f));
            g.fillRoundedRectangle (pad, 10.0f);
            auto hr = pad.reduced (28.0f * u, 40.0f * u).toNearestInt();
            g.setColour (C::text); g.setFont (T::font (16.0f, true));
            g.drawText (U ("So kommt es in Serum an"), hr.removeFromTop (34), juce::Justification::centredLeft);
            static const char* steps[] = {
                "1.  XYZ-Pad einschalten (oben am Pad). Die Noten und die CCs laufen über dieselbe MIDI-Spur.",
                "2.  In Serum: Rechtsklick auf einen Regler (z. B. WT POS) → „MIDI Learn“.",
                "3.  Hier bei der Achse auf LERNEN klicken – nur diese Achse sendet. Fertig, nächste Achse.",
                "4.  Mehrere Regler mit einer Achse: in der Zeile „Ziele“ eine zweite oder dritte CC-Nummer einstellen und im Synth genauso lernen. Die Prozentzahl daneben ist die Stärke – negativ dreht die Richtung um.",
                "Mittelpunkt + Größe = in welchem Bereich sich der Regler im Synth bewegt." };
            g.setFont (T::font (13.5f));
            for (int i = 0; i < 5 && hr.getHeight() >= 20; ++i)
            {
                g.setColour (i == 4 ? C::textDim : C::text.withAlpha (0.92f));
                g.drawFittedText (U (steps[i]), hr.removeFromTop (i == 3 ? 76 : 48), juce::Justification::topLeft, 4);
            }
            g.setColour (C::textMute); g.setFont (T::font (T::caption));
            g.drawText (U ("Klick schließt"), pad.reduced (16.0f).toNearestInt(), juce::Justification::bottomRight);
        }
        g.setColour (C::borderStrong);
        g.drawRoundedRectangle (pad.reduced (0.5f), 10.0f, 1.0f);
    }

    // 26.12. (abends): ARCADE im Retro-Look. Gezeichnet wird eine Szene (core/XyzPlay.h): beim Selberspielen aus dem laufenden
    // Spiel, in der Automatik aus der Stelle im Song. Schwarzer Bildschirm, klare Kanten, Bildzeilen wie an einem alten Automaten.
    static juce::Font retroFont (float size) { return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), size, juce::Font::bold)); }
    // kleines Pixelbild (Zeilen aus 'X' und '.'), mittig auf c, ein Pixel = px
    static void sprite (juce::Graphics& g, const char* const* rows, int numRows, juce::Point<float> c, float px)
    {
        const int cols = (int) std::strlen (rows[0]);
        const float x0 = c.x - px * (float) cols * 0.5f, y0 = c.y - px * (float) numRows * 0.5f;
        for (int r = 0; r < numRows; ++r)
            for (int k = 0; k < cols; ++k)
                if (rows[r][k] == 'X') g.fillRect (x0 + px * (float) k, y0 + px * (float) r, px + 0.3f, px + 0.3f);
    }
    void drawRetro (juce::Graphics& g, const psy::xyz::Settings& s, float u, bool live)
    {
        using namespace Design;
        namespace arc = psy::xyz::arcade;
        namespace pl = psy::xyz::play;
        const bool self = playing();
        const double ph = psy::xyz::frac (shownBeat / std::max (0.25, s.beats));
        const float r = std::max (0.05f, 0.5f * psy::xyz::clamp01 (s.size));
        const float cx = psy::xyz::clamp01 (s.x), cy = psy::xyz::clamp01 (s.y);
        auto unit = [&] (float ux, float uy) { return toPad (cx + r * ux, cy + r * uy); };
        const float fieldPx = 2.0f * r * pad.getWidth();
        const auto tl = unit (-1.0f, 1.0f);
        const juce::Rectangle<float> field (tl.x, tl.y, fieldPx, fieldPx);
        const float dim = live ? 1.0f : 0.8f;
        const auto white = juce::Colour (0xfff2f2ea), green = juce::Colour (0xff6cf25a), red = juce::Colour (0xffff4a3d), amber = juce::Colour (0xffffc23d), violet = juce::Colour (0xffb06cff);

        g.setColour (juce::Colour (0xff040506)); g.fillRect (pad);
        g.setColour (juce::Colour (0xff0a0d10)); g.fillRect (field);
        g.setColour (white.withAlpha (0.22f * dim)); g.drawRect (field.expanded (1.0f), 1.0f);
        int score = 0;
        const char* title = "";

        if (s.mode == psy::xyz::Pong)
        {
            title = "PONG";
            const auto sc = self ? pongGame.scene() : pl::autoPong (s.shape, ph);
            g.setColour (white.withAlpha (0.55f * dim));
            g.fillRect (field.getX(), field.getY(), fieldPx, 3.0f);
            g.fillRect (field.getX(), field.getBottom() - 3.0f, fieldPx, 3.0f);
            const float dash = fieldPx / 31.0f;
            for (int i = 0; i < 16; ++i) g.fillRect (field.getCentreX() - 1.5f, field.getY() + dash * (float) (i * 2), 3.0f, dash);
            const float pw = std::max (5.0f, fieldPx * 0.018f), phh = fieldPx * pl::PongGame::half;
            for (int side = 0; side < 2; ++side)
            {
                const auto c = unit (side == 0 ? -1.0f : 1.0f, side == 0 ? sc.padL : sc.padR);
                const float f = side == 0 ? sc.flashL : sc.flashR;
                g.setColour ((side == 0 && self ? green : white).interpolatedWith (amber, f).withAlpha (dim));
                g.fillRect (juce::Rectangle<float> (pw, phh).withCentre ({ c.x + (side == 0 ? -1.0f : 1.0f) * (pw * 0.5f + 2.0f), c.y }));
            }
            if (sc.ballVisible)
            {
                const float bs = std::max (6.0f, fieldPx * 0.022f);
                g.setColour (white.withAlpha (dim));
                g.fillRect (juce::Rectangle<float> (bs, bs).withCentre (unit (sc.ball.x, sc.ball.y)));
            }
            g.setColour (white.withAlpha (0.55f * dim));
            g.setFont (retroFont (std::max (16.0f, fieldPx * 0.11f)));
            const float sw = fieldPx * 0.2f, sy = field.getY() + fieldPx * 0.04f, sh = fieldPx * 0.12f;
            g.drawText (juce::String (sc.scoreL), juce::Rectangle<float> (field.getCentreX() - sw - fieldPx * 0.06f, sy, sw, sh), juce::Justification::centredRight);
            g.drawText (juce::String (sc.scoreR), juce::Rectangle<float> (field.getCentreX() + fieldPx * 0.06f, sy, sw, sh), juce::Justification::centredLeft);
            score = -1;
        }
        else if (s.mode == psy::xyz::Asteroids)
        {
            title = "ASTEROIDS";
            const auto sc = self ? astGame.scene() : pl::autoAsteroids (s.shape, ph);
            score = self ? sc.score : -1;
            auto fieldPt = [&] (arc::V2 p) { return unit (2.0f * p.x - 1.0f, 2.0f * p.y - 1.0f); };
            juce::Graphics::ScopedSaveState st (g);
            g.reduceClipRegion (field.toNearestInt());
            for (int i = 0; i < sc.numRocks; ++i)
            {
                const auto& rk = sc.rocks[(size_t) i];
                const float rad = rk.radius * fieldPx;
                const float spin = twinkle * (0.2f + 0.1f * (float) (rk.id % 3u)) * (rk.id % 2u == 0 ? 1.0f : -1.0f);
                // am Rand auch die Kopie gegenüber zeichnen, damit der Brocken nicht plötzlich auftaucht
                for (int ox = -1; ox <= 1; ++ox) for (int oy = -1; oy <= 1; ++oy)
                {
                    const arc::V2 p { rk.p.x + (float) ox, rk.p.y + (float) oy };
                    if (p.x < -rk.radius || p.x > 1.0f + rk.radius || p.y < -rk.radius || p.y > 1.0f + rk.radius) continue;
                    const auto c = fieldPt (p);
                    juce::Path rock;
                    for (uint32_t k = 0; k < 10; ++k)
                    {
                        const float a = spin + 6.2831853f * (float) k / 10.0f, rr = rad * (0.66f + 0.34f * arc::rnd (rk.id * 31u + 7u, k));
                        const juce::Point<float> q (c.x + std::cos (a) * rr, c.y + std::sin (a) * rr);
                        if (k == 0) rock.startNewSubPath (q); else rock.lineTo (q);
                    }
                    rock.closeSubPath();
                    g.setColour (white.withAlpha (0.9f * dim)); g.strokePath (rock, juce::PathStrokeType (1.6f));
                }
            }
            g.setColour (white.withAlpha (dim));
            for (int i = 0; i < sc.numShots; ++i) g.fillRect (juce::Rectangle<float> (3.5f, 3.5f).withCentre (fieldPt (sc.shots[(size_t) i])));
            const auto ship = fieldPt (sc.ship);
            if (sc.shipVisible && (! sc.shipSafe || std::fmod (twinkle * 8.0f, 1.0f) < 0.6f))
            {
                const float len = std::max (9.0f, fieldPx * 0.032f);
                const juce::Point<float> dir (std::cos (sc.heading), -std::sin (sc.heading)), nrm (-dir.y, dir.x);
                juce::Path p;
                p.startNewSubPath (ship + dir * len);
                p.lineTo (ship - dir * (len * 0.8f) + nrm * (len * 0.65f));
                p.lineTo (ship - dir * (len * 0.45f));
                p.lineTo (ship - dir * (len * 0.8f) - nrm * (len * 0.65f));
                p.closeSubPath();
                g.setColour (juce::Colour (0xff0a0d10)); g.fillPath (p);
                g.setColour ((self ? green : white).withAlpha (dim)); g.strokePath (p, juce::PathStrokeType (1.8f));
                if (std::fmod (twinkle * 11.0f, 1.0f) < 0.55f) { g.setColour (amber.withAlpha (dim)); g.drawLine ({ ship - dir * (len * 0.6f), ship - dir * (len * 1.35f) }, 2.0f); }
            }
            if (sc.boom > 0.05f)
            {
                const auto c = fieldPt (sc.boomAt);
                const float t = 1.0f - sc.boom;
                g.setColour (amber.withAlpha (sc.boom * dim));
                for (uint32_t k = 0; k < 10; ++k)
                {
                    const float a = 6.2831853f * arc::rnd (55u, k), rr = fieldPx * (0.02f + 0.10f * t) * (0.5f + arc::rnd (56u, k));
                    g.fillRect (juce::Rectangle<float> (3.0f, 3.0f).withCentre ({ c.x + std::cos (a) * rr, c.y + std::sin (a) * rr }));
                }
            }
        }
        else if (s.mode == psy::xyz::Snake)
        {
            title = "SNAKE";
            const auto sc = self ? snakeGame.scene() : pl::autoSnake (s.shape, ph);
            score = sc.score;
            const float cell = fieldPx / (float) sc.grid;
            auto cellRect = [&] (arc::V2 c, float fill) { return juce::Rectangle<float> (cell * fill, cell * fill).withCentre ({ field.getX() + (c.x + 0.5f) * cell, field.getBottom() - (c.y + 0.5f) * cell }); };
            g.setColour (green.withAlpha (0.06f * dim));
            for (int i = 1; i < sc.grid; ++i) { g.fillRect (field.getX() + cell * (float) i, field.getY(), 1.0f, fieldPx); g.fillRect (field.getX(), field.getY() + cell * (float) i, fieldPx, 1.0f); }
            for (int k = 0; k < sc.numFood; ++k)
            {
                const bool blink = std::fmod (twinkle * 3.0f + (float) k * 0.3f, 1.0f) < 0.75f;
                g.setColour (red.withAlpha ((k == 0 ? (blink ? 1.0f : 0.55f) : 0.5f) * dim));
                g.fillRect (cellRect (sc.food[(size_t) k], k == 0 ? 0.62f : 0.42f));
            }
            const bool flashDead = sc.dead && std::fmod (twinkle * 8.0f, 1.0f) < 0.5f;
            for (int i = sc.len - 1; i >= 0; --i)
            {
                g.setColour ((flashDead ? red : i == 0 ? green.brighter (0.6f) : green).withAlpha (dim));
                g.fillRect (cellRect (sc.body[(size_t) i], i == 0 ? 0.92f : 0.80f));
            }
        }
        else
        {
            title = "MAZE";
            const auto sc = self ? mazeGame.scene() : pl::autoMaze (s.shape, ph);
            score = sc.score;
            const int n = arc::mazeN;
            const float cell = fieldPx / (float) n;
            auto cellPt = [&] (arc::V2 c) { return juce::Point<float> (field.getX() + (c.x + 0.5f) * cell, field.getY() + (c.y + 0.5f) * cell); };
            for (int row = 0; row < n; ++row)
                for (int col = 0; col < n; ++col)
                {
                    const auto cr = juce::Rectangle<float> (field.getX() + cell * (float) col, field.getY() + cell * (float) row, cell, cell);
                    if (! arc::mazeOpen (col, row))
                    {
                        g.setColour (violet.withAlpha (0.20f * dim)); g.fillRect (cr.reduced (cell * 0.10f));
                        g.setColour (violet.withAlpha (0.95f * dim)); g.drawRect (cr.reduced (cell * 0.10f), std::max (1.5f, cell * 0.06f));
                    }
                    else if (sc.dot[(size_t) (row * n + col)])
                    {
                        g.setColour (amber.withAlpha (0.9f * dim));
                        g.fillRect (juce::Rectangle<float> (cell * 0.16f, cell * 0.16f).withCentre (cr.getCentre()));
                    }
                }
            // UFOs (Jäger) und das Alien: eigene Pixelfiguren
            static const char* ufo[] = { "...XXX...", "..X...X..", ".XXXXXXX.", "XX.X.X.XX", ".XXXXXXX.", "..X...X.." };
            static const char* alienA[] = { "...XXX...", "..XXXXX..", ".XXXXXXX.", ".XX...XX.", ".XX.X.XX.", ".XXXXXXX.", "..X.X.X..", ".X..X..X." };
            static const char* alienB[] = { "...XXX...", "..XXXXX..", ".XXXXXXX.", ".XX...XX.", ".XX.X.XX.", ".XXXXXXX.", "..X.X.X..", "..X.X.X.." };
            const float px = cell * 0.085f;
            for (int i = 0; i < sc.numHunters; ++i)
            {
                g.setColour ((i == 0 ? red : juce::Colour (0xffff8a2a)).withAlpha (dim));
                sprite (g, ufo, 6, cellPt (sc.hunter[(size_t) i]).translated (0.0f, std::sin (twinkle * 6.0f + (float) i) * cell * 0.04f), px);
            }
            if (! sc.dead || std::fmod (twinkle * 8.0f, 1.0f) < 0.5f)
            {
                g.setColour ((sc.dead ? red : green).withAlpha (dim));
                sprite (g, std::fmod (twinkle * 5.0f, 1.0f) < 0.5f ? alienA : alienB, 8, cellPt (sc.player), px);
            }
        }

        // Kopfzeile: Name, Punkte, wer spielt
        g.setFont (retroFont (std::max (11.0f, 13.0f * u)));
        g.setColour (white.withAlpha (0.75f * dim));
        const auto top = pad.withHeight (22.0f * u + 6.0f).reduced (12.0f * u, 0.0f).translated (0.0f, pad.getHeight() - 26.0f * u - 6.0f);
        g.drawText (juce::String (title) + (score >= 0 ? "   " + juce::String (score).paddedLeft ('0', 5) : juce::String()), top, juce::Justification::centredLeft);
        g.setColour ((self ? green : amber).withAlpha (0.9f * dim));
        g.drawText (self ? U ("1 SPIELER") : U ("AUTOMATIK"), top, juce::Justification::centredRight);
        if (self && ! mouseInPad && std::fmod (twinkle * 1.5f, 1.0f) < 0.6f)
        {
            g.setColour (white.withAlpha (0.9f)); g.setFont (retroFont (std::max (12.0f, 15.0f * u)));
            g.drawText (U ("MAUS INS FELD = SPIELEN"), field.withSizeKeepingCentre (fieldPx, 24.0f), juce::Justification::centred);
        }
        // Treffer: der Rand blitzt kurz
        if (hitFlash > 0.02f) { g.setColour (amber.withAlpha (0.8f * hitFlash)); g.drawRect (field.expanded (1.0f), 2.0f + 3.0f * hitFlash); }
        // Bildzeilen wie auf einer Röhre
        g.setColour (juce::Colours::black.withAlpha (0.22f));
        for (float y = pad.getY(); y < pad.getBottom(); y += 3.0f) g.fillRect (pad.getX(), y, pad.getWidth(), 1.0f);
        // die gesendete Stellung als kleines Kreuz, wenn sie nicht auf der Spielfigur liegt (Kippen, Drehen, Überblenden)
        if (! self && (s.tilt != 0.0f || s.turn != 0.0f || psy::xyz::morphAt (s, shownBeat) > 0.0f))
        {
            const auto pc = toPad (shown.x, shown.y);
            g.setColour (amber.withAlpha (0.9f));
            g.fillRect (pc.x - 6.0f, pc.y - 0.75f, 12.0f, 1.5f); g.fillRect (pc.x - 0.75f, pc.y - 6.0f, 1.5f, 12.0f);
        }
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
            g.setColour (C::textMute); g.setFont (T::font (T::caption));
            g.drawText (U ("Ziele"), a.targetLabel, juce::Justification::centredLeft);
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
    float koiAngle = 0.0f;
};
