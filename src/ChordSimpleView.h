#pragma once
// AKKORDE – Hauptseite (Standard). Aufbau nach dem Vorbild von Scaler 3, eigene Optik, von oben nach unten:
//   ① IDEEN: Genre, Dunkelheit, Mut, Länge, Orgelpunkt -> „4 NEUE IDEEN“; Klick auf eine Karte = wird deine Folge
//   ② AKKORDE DER TONART: die Akkorde der Skala mit Stufe; Klick = anhören, ziehen = in die Folge, Doppelklick = hinten an
//   ③ DEINE FOLGE: frei bearbeitbar (Rand ziehen = Länge, ziehen = verschieben, Alt+ziehen = kopieren, X = löschen,
//      Rechtsklick = Farben/Länge/Ersatz), ↶ ↷, 💡 „Was passt als Nächstes?“, Ansicht Blöcke oder Piano Roll, Klaviatur
//   SO WIRD GESPIELT: Rhythmus mit ‹ › und Notenbild (nach Stil sortiert), Übergänge, Akkordlänge, Abwechslung, Wechsel, Voicing
// Alles schreibt auf die bestehenden Parameter und die bestehende Folge (max. 16 Akkorde, je bis 4 Takte = bis 64 Takte).
#include "PluginProcessor.h"
#include "Design.h"
#include "ChordPlusViews.h"
#include "ArpPages.h"
#include "ChordMotions.h"
#include "ChordEasyView.h"

// Rhythmus-Fenster (wie Scaler „Motions“): links Stile, rechts die Rhythmen mit Notenbild.
// Klick = wählen, gedrückt halten = mit deiner Folge vorhören.
class ChordRhythmBrowser : public juce::Component
{
public:
    struct Group { juce::String name; std::vector<int> items; };
    std::function<juce::String (int)> nameOf;
    std::function<void (int)> onPick, onAudition;
    std::function<void()> onClose;
    std::vector<Group> groups;
    int current = 0, group = 0;

    void paint (juce::Graphics& g) override
    {
        const auto accent = juce::Colour (0xff5be39b);
        g.fillAll (juce::Colours::black.withAlpha (0.55f));
        auto r = panel().toFloat();
        g.setColour (juce::Colour (0xff161b24)); g.fillRoundedRectangle (r, 10.0f);
        g.setColour (accent.withAlpha (0.5f)); g.drawRoundedRectangle (r.reduced (0.5f), 10.0f, 1.2f);
        auto in = panel().reduced (16, 12);
        auto head = in.removeFromTop (26);
        g.setColour (juce::Colours::white); g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
        g.drawText (juce::String::fromUTF8 ("RHYTHMUS WÄHLEN"), head, juce::Justification::centredLeft);
        g.setColour (juce::Colours::white.withAlpha (0.55f)); g.setFont (juce::FontOptions (11.5f));
        g.drawText (juce::String::fromUTF8 ("Klick = wählen  ·  gedrückt halten = mit deiner Folge vorhören"), head.withTrimmedLeft (170).withTrimmedRight (40), juce::Justification::centredLeft);
        g.setFont (juce::FontOptions (18.0f)); g.drawText ("x", closeRect(), juce::Justification::centred);
        in.removeFromTop (8);
        auto left = in.removeFromLeft (200);
        groupRects.clear();
        for (int i = 0; i < (int) groups.size(); ++i)
        {
            auto gr = left.removeFromTop (34); left.removeFromTop (4);
            groupRects.push_back (gr);
            g.setColour (i == group ? accent.withAlpha (0.3f) : juce::Colours::white.withAlpha (0.05f));
            g.fillRoundedRectangle (gr.toFloat(), 6.0f);
            g.setColour (juce::Colours::white); g.setFont (juce::FontOptions (13.0f, i == group ? juce::Font::bold : juce::Font::plain));
            g.drawText (groups[(size_t) i].name, gr.reduced (10, 0), juce::Justification::centredLeft);
        }
        in.removeFromLeft (14);
        itemRects.clear();
        if (group < 0 || group >= (int) groups.size()) return;
        for (int it : groups[(size_t) group].items)
        {
            auto row = in.removeFromTop (40); in.removeFromTop (4);
            itemRects.push_back ({ it, row });
            const bool sel = it == current, down = it == pressed;
            g.setColour (down ? accent.withAlpha (0.45f) : sel ? accent.withAlpha (0.22f) : juce::Colours::white.withAlpha (0.04f));
            g.fillRoundedRectangle (row.toFloat(), 6.0f);
            if (sel) { g.setColour (accent); g.drawRoundedRectangle (row.toFloat().reduced (0.5f), 6.0f, 1.2f); }
            auto name = row.removeFromLeft (220).reduced (10, 0);
            g.setColour (juce::Colours::white); g.setFont (juce::FontOptions (13.0f, sel ? juce::Font::bold : juce::Font::plain));
            g.drawText (nameOf ? nameOf (it) : juce::String (it), name, juce::Justification::centredLeft);
            paintPattern (g, it, row.reduced (8, 7).toFloat(), accent);
        }
    }
    static void paintPattern (juce::Graphics& g, int r, juce::Rectangle<float> pic, juce::Colour accent)
    {
        const float bw = pic.getWidth() / 16.0f;
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        for (int s = 0; s < 16; s += 4) g.fillRect (pic.getX() + (float) s * bw, pic.getY(), 1.0f, pic.getHeight());
        if (r == psy::harmony::ArpRhythm)
        {
            g.setColour (juce::Colours::white.withAlpha (0.55f)); g.setFont (juce::FontOptions (10.5f));
            g.drawText (juce::String::fromUTF8 ("der ARP spielt die Akkorde"), pic, juce::Justification::centredLeft);
            return;
        }
        for (auto& h : psy::harmony::hits (r, 4.0, 3, 1u))
        {
            const float x0 = pic.getX() + (float) (h.start / 0.25) * bw;
            const float w = std::max (2.0f, (float) (h.len / 0.25) * bw - 1.0f);
            g.setColour (accent.withAlpha (0.5f + 0.5f * h.vel));
            if (h.voice < 0) g.fillRect (x0, pic.getY(), w, pic.getHeight());
            else { const float rh = pic.getHeight() / 3.0f; g.fillRect (x0, pic.getBottom() - (float) (juce::jlimit (0, 2, h.voice) + 1) * rh, w, rh - 1.0f); }
        }
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto p = e.getPosition();
        if (closeRect().contains (p) || ! panel().contains (p)) { if (onClose) onClose(); return; }
        for (size_t i = 0; i < groupRects.size(); ++i) if (groupRects[i].contains (p)) { group = (int) i; repaint(); return; }
        for (auto& [it, rr] : itemRects)
            if (rr.contains (p))
            {
                pressed = it; repaint();
                pressStart = juce::Time::getMillisecondCounter();
                if (onAudition) onAudition (it);
                return;
            }
    }
    void mouseUp (const juce::MouseEvent&) override
    {
        if (pressed >= 0)
        {
            current = pressed;
            if (onPick) onPick (pressed);
            pressed = -1; repaint();
        }
    }
private:
    juce::Rectangle<int> panel() const { return getLocalBounds().reduced (60, 30); }
    juce::Rectangle<int> closeRect() const { auto p = panel(); return { p.getRight() - 40, p.getY() + 8, 28, 28 }; }
    std::vector<juce::Rectangle<int>> groupRects;
    std::vector<std::pair<int, juce::Rectangle<int>>> itemRects;
    int pressed = -1;
    uint32_t pressStart = 0;
};

// Kurze Einführung beim ersten Öffnen (4 Hinweise), Klick schließt sie
class ChordIntroOverlay : public juce::Component
{
public:
    std::function<void()> onClose;
    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colours::black.withAlpha (0.72f));
        auto r = getLocalBounds().withSizeKeepingCentre (std::min (720, getWidth() - 40), 330);
        g.setColour (juce::Colour (0xff161b24)); g.fillRoundedRectangle (r.toFloat(), 12.0f);
        g.setColour (juce::Colour (0xff5be39b)); g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 12.0f, 1.5f);
        auto in = r.reduced (26, 20);
        g.setColour (juce::Colours::white); g.setFont (juce::FontOptions (18.0f, juce::Font::bold));
        g.drawText (juce::String::fromUTF8 ("So funktioniert die Akkordseite"), in.removeFromTop (30), juce::Justification::centredLeft);
        static const char* tips[] = {
            "Eine Taste halten – es klingt sofort. Ohne Folge ist jede Taste ein Akkord deiner Tonart.",
            "STIL anklicken: neue Akkordfolge und passende Spielweise. Gefällt es nicht: WÜRFELN, der Pfeil holt den Stand zurück.",
            "„Die Folge spielt“ oder „Jede Taste = ein Akkord“ – ganz oben wählst du, was eine Taste macht.",
            "Mehr einstellen: Seite ② FOLGE (Akkorde bauen) und ③ SPIELEN (Motions, Voicing, Bass). Folge als MIDI-Clip in die DAW ziehen." };
        for (int i = 0; i < 4; ++i)
        {
            auto row = in.removeFromTop (58);
            auto b = row.removeFromLeft (34).withSizeKeepingCentre (26, 26).toFloat();
            g.setColour (juce::Colour (0xff5be39b).withAlpha (0.3f)); g.fillEllipse (b);
            g.setColour (juce::Colour (0xff5be39b)); g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
            g.drawText (juce::String (i + 1), b, juce::Justification::centred);
            g.setColour (juce::Colours::white.withAlpha (0.9f)); g.setFont (juce::FontOptions (14.0f));
            g.drawFittedText (juce::String::fromUTF8 (tips[i]), row.withTrimmedLeft (8), juce::Justification::centredLeft, 2);
        }
        g.setColour (juce::Colours::white.withAlpha (0.5f)); g.setFont (juce::FontOptions (12.0f));
        g.drawText (juce::String::fromUTF8 ("Klicken zum Schließen"), in, juce::Justification::centredRight);
    }
    void mouseDown (const juce::MouseEvent&) override { if (onClose) onClose(); }
};

class ChordSimpleView : public juce::Component, private juce::Timer
{
    struct Hist { std::vector<psy::Chord> prog; std::vector<float> vals; juce::var motionName, motionCat, motionItem, motionCR; };

public:
    std::function<void (int, juce::Component*)> onMenu;   // Bibliothek, Favoriten, Stimmung, Variation, Verwandeln (Editor-Funktionen)
    std::function<void (const juce::String&)> onInfo;

    explicit ChordSimpleView (FractalKeysProcessor& p) : proc (p), voicing (p), wheel (p)
    {
        using APVTS = juce::AudioProcessorValueTreeState;
        auto fillFrom = [this] (juce::ComboBox& b, const char* id)
        {
            if (auto* prm = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id)))
                for (int i = 0; i < prm->choices.size(); ++i) b.addItem (prm->choices[i], i + 1);
        };
        fillFrom (genreBox, "ciChar"); fillFrom (countBox, "ciCount");
        fillFrom (voicingBox, "progVoicing"); fillFrom (transBox, "progTrans"); fillFrom (bassBox, "progPedal");
        genreAtt = fkAttach<APVTS::ComboBoxAttachment> (proc.apvts, "ciChar", genreBox);
        countAtt = fkAttach<APVTS::ComboBoxAttachment> (proc.apvts, "ciCount", countBox);
        voicingAtt = fkAttach<APVTS::ComboBoxAttachment> (proc.apvts, "progVoicing", voicingBox);
        transAtt = fkAttach<APVTS::ComboBoxAttachment> (proc.apvts, "progTrans", transBox);
        bassAtt = fkAttach<APVTS::ComboBoxAttachment> (proc.apvts, "progPedal", bassBox);
        for (auto* k : { &darkKnob, &mutKnob, &varKnob })
        {
            k->setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            k->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 50, 15);
        }
        darkAtt = fkAttach<APVTS::SliderAttachment> (proc.apvts, "ciDark", darkKnob);
        mutAtt = fkAttach<APVTS::SliderAttachment> (proc.apvts, "ciMut", mutKnob);
        pedalAtt = fkAttach<APVTS::ButtonAttachment> (proc.apvts, "ciPedal", pedalBtn);
        varKnob.setRange (0.0, 1.0, 0.01);
        varKnob.onValueChange = [this] { if (! updating) setVariation ((float) varKnob.getValue()); };
        lenBox.addItemList ({ juce::String::fromUTF8 ("½ Takt"), "1 Takt", "2 Takte", "4 Takte" }, 1);
        lenBox.onChange = [this] { if (! updating) setLength (lenBox.getSelectedItemIndex()); };
        changeBox.addItemList ({ "Aus (Folge bleibt)", "Neue Folge alle 4 Takte", "Neue Folge alle 8 Takte", "Neue Folge alle 16 Takte",
                                 "Songform (Abschnitte)" }, 1);
        changeBox.onChange = [this] { if (! updating) setChange (changeBox.getSelectedItemIndex()); };
        for (auto* c : std::initializer_list<juce::Component*> { &genreBox, &countBox, &darkKnob, &mutKnob, &pedalBtn, &newBtn, &varyBtn, &undoBtn,
                                                               &redoBtn, &allDice, &allUndo, &allRedo, &suggestBtn, &suggestDice, &tonnetzBtn, &tonnetzStepsBtn, &motionInfoBtn, &penBtn, &muteBtn, &viewBtn, &libBtn, &libMoreBtn, &rhyPrev, &rhyNext, &lenBox, &varKnob,
                                                               &changeBox, &voicingBox, &transBox, &bassBox, &voicing, &arpOffBtn, &tabKey, &tabExplore, &tabWheel,
                                                               &clearBtn, &arrAdd })
            addAndMakeVisible (*c);
        for (auto& b : secBtn) addAndMakeVisible (b);
        addChildComponent (wheel);
        wheel.onInfo = [this] (const juce::String& t) { pushUndoQuiet(); if (onInfo) onInfo (t); repaint(); };
        newBtn.onClick = [this] { pushUndo(); proc.cGenerate(); proc.cSelect (0, false); proc.cApply(); listenIfQuiet(); repaint(); };
        varyBtn.onClick = [this]
        {
            if (proc.cIdeas.empty() || proc.cIdeas[(size_t) proc.cSel].chords.empty()) return;
            pushUndo(); proc.cVary(); proc.cApply(); repaint();
        };
        undoBtn.onClick = [this] { stepHistory (undo, redo); };
        redoBtn.onClick = [this] { stepHistory (redo, undo); };
        suggestBtn.onClick = [this] { showSuggestMenu ((int) proc.getProgression().size() - 1, &suggestBtn); };
        suggestDice.onClick = [this] { rollNext(); };
        suggestDice.setTooltip (juce::String::fromUTF8 ("Zufall: hängt einen passenden Akkord hinten an (meist sicher oder farbig, selten mutig)."));
        // 18.12.: Tonnetz-Würfel – hängt einen Nachbar-Akkord an (ein Ton wandert, zwei bleiben); Weite = wie viele Schritte
        tonnetzBtn.onClick = [this] { rollTonnetz(); };
        tonnetzBtn.setTooltip (juce::String::fromUTF8 ("Tonnetz-Würfel: hängt einen Akkord an, der über das Tonnetz mit dem letzten verbunden ist. Pro Schritt wandert nur ein Ton, die anderen zwei bleiben liegen – jeder Wechsel klingt verbunden. Kann die Tonart verlassen."));
        tonnetzStepsBtn.onClick = [this]
        {
            proc.apvts.state.setProperty ("tonnetzSteps", tonnetzSteps() % 4 + 1, nullptr);
            refreshTonnetzSteps();
            if (onInfo) onInfo (juce::String::fromUTF8 ("Tonnetz-Weite ") + juce::String (tonnetzSteps()) + juce::String::fromUTF8 (tonnetzSteps() == 1 ? ": der direkte Nachbar (zwei Töne bleiben)." : " Schritte: weiter weg, überraschender."));
        };
        tonnetzStepsBtn.setTooltip (juce::String::fromUTF8 ("Weite des Tonnetz-Würfels: ×1 = direkter Nachbar (zwei Töne bleiben), bis ×4 = vier Schritte weiter weg. Klick schaltet weiter."));
        refreshTonnetzSteps();
        motionInfoBtn.onClick = [this] { gotoPage (1); };
        allDice.onClick = [this] { rollEverything(); };
        allDice.setTooltip (juce::String::fromUTF8 ("Würfelt alles neu: Folge, Länge, Spielweise und Voicing. ↶ daneben = zurück."));
        allDice.setColour (juce::TextButton::buttonColourId, juce::Colour (0xffffc857).withAlpha (0.28f));
        allUndo.onClick = [this] { stepHistory (undo, redo); };
        allRedo.onClick = [this] { stepHistory (redo, undo); };
        allUndo.setTooltip (juce::String::fromUTF8 ("Rückgängig (Folge und Spielweise)"));
        allRedo.setTooltip (juce::String::fromUTF8 ("Wiederholen"));
        motionInfoBtn.setTooltip (juce::String::fromUTF8 ("Aktive Spielweise (Motion) – Klick öffnet die Seite SPIELEN."));
        roll = (bool) proc.apvts.state.getProperty ("chordRoll", false);   // Ansicht wird mit dem Projekt gemerkt
        viewBtn.setButtonText (juce::String::fromUTF8 (roll ? "BLÖCKE" : "PIANO ROLL"));
        viewBtn.onClick = [this]
        {
            roll = ! roll;
            proc.apvts.state.setProperty ("chordRoll", roll, nullptr);
            viewBtn.setButtonText (juce::String::fromUTF8 (roll ? "BLÖCKE" : "PIANO ROLL"));
            layoutFolge(); repaint();
        };
        // Piano Roll: Zeichnen nur mit dem Stift (sonst nur auswählen + anhören), Auswahl stumm schalten
        rollPen = (bool) proc.apvts.state.getProperty ("rollPen", false);
        penBtn.setClickingTogglesState (true);
        penBtn.setToggleState (rollPen, juce::dontSendNotification);
        penBtn.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffffc857).withAlpha (0.6f));
        penBtn.onClick = [this] { rollPen = penBtn.getToggleState(); proc.apvts.state.setProperty ("rollPen", rollPen, nullptr); repaint(); };
        penBtn.setTooltip (juce::String::fromUTF8 ("Stift: an = Töne zeichnen (Klick setzt/entfernt, ziehen verschiebt). Aus = Akkorde nur auswählen und anhören."));
        muteBtn.onClick = [this] { toggleRestAt (rollSel); };
        muteBtn.setTooltip (juce::String::fromUTF8 ("Gewählten Akkord stumm schalten (wird zur Pause) bzw. wieder hörbar machen."));
        libBtn.onClick = [this] { if (onMenu) onMenu (0, &libBtn); };   // öffnet direkt das Bibliotheks-Fenster
        libMoreBtn.onClick = [this] { showLibraryMenu(); };
        tabKey.onClick = [this] { setTab (0); };
        tabExplore.onClick = [this] { setTab (1); };
        tabWheel.onClick = [this] { setTab (2); };
        for (auto* b : { &tabKey, &tabExplore, &tabWheel }) { b->setClickingTogglesState (false); b->setColour (juce::TextButton::buttonOnColourId, accent.withAlpha (0.45f)); }
        clearBtn.onClick = [this]
        {
            auto prog = proc.getProgression();
            if (prog.size() <= 1) return;
            pushUndo(); prog.resize (1); proc.setProgression (prog); repaint();
        };
        section = juce::jlimit (0, 3, (int) proc.apvts.state.getProperty ("chordSection", 0));
        for (int i = 0; i < 4; ++i)
        {
            secBtn[(size_t) i].setButtonText (juce::String::charToString ((juce::juce_wchar) ('A' + i)));
            secBtn[(size_t) i].setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffffc857).withAlpha (0.55f));
            secBtn[(size_t) i].setTooltip (juce::String::fromUTF8 ("Abschnitt ") + juce::String::charToString ((juce::juce_wchar) ('A' + i))
                                           + juce::String::fromUTF8 (" (z. B. A = Strophe, B = Refrain): jeder Abschnitt hat seine eigene Folge. Klick = wechseln (auch live), die aktuelle Folge bleibt in ihrem Abschnitt."));
            secBtn[(size_t) i].onClick = [this, i] { switchSection (i); };
        }
        arrAdd.onClick = [this] { auto a = arrangement(); if (a.size() < 16) { a.add (juce::String::charToString ((juce::juce_wchar) ('A' + section))); setArrangement (a); } };
        arrAdd.setTooltip (juce::String::fromUTF8 ("Arrangement: fügt den aktuellen Abschnitt hinten an. Klick auf ein Feld = nächster Buchstabe, Rechtsklick = entfernen. Der MIDI-Clip enthält dann das ganze Arrangement."));
        clearBtn.setTooltip (juce::String::fromUTF8 ("Leeren: lässt nur den ersten Akkord stehen (↶ holt alles zurück)."));
        libBtn.setTooltip (juce::String::fromUTF8 ("Bibliothek öffnen: fertige Folgen nach Genre und Stimmung."));
        libMoreBtn.setTooltip (juce::String::fromUTF8 ("Mehr: Favoriten, Folge nach Stimmung, Variationen, Verwandeln."));
        tabKey.setTooltip (juce::String::fromUTF8 ("Die Akkorde deiner Tonart als Karten."));
        tabExplore.setTooltip (juce::String::fromUTF8 ("Explore-Karte: links dunkel, rechts hell, unten sicher, oben mutig. Klick = anhören, ziehen = in die Folge."));
        tabWheel.setTooltip (juce::String::fromUTF8 ("Quintenkreis: außen Dur, innen Moll. Klick = Akkord hinten an die Folge."));
        bassBox.setTooltip (juce::String::fromUTF8 ("Bass unter den Akkorden: wie die Folge, aus, Grundton liegen lassen (Orgelpunkt), Quinte oder im Wechsel. Gilt live und im MIDI-Clip."));
        tab = juce::jlimit (0, 2, (int) proc.apvts.state.getProperty ("chordTab", 0));
        // 17.12.: Einführung nur einmal pro Installation (vorher in jedem neuen Projekt wieder)
        introOn = ! (bool) proc.apvts.state.getProperty ("chordIntroSeen", false) && ! Design::globalFlag ("akkord-einfuehrung-gesehen.txt") && Design::skinOverride() < 0;
        arpOffBtn.onClick = [this] { if (auto* prm = proc.apvts.getParameter ("arpOn")) prm->setValueNotifyingHost (0.0f); };
        newBtn.setColour (juce::TextButton::buttonColourId, accent.withAlpha (0.35f));
        suggestBtn.setColour (juce::TextButton::buttonColourId, juce::Colour (0xffffc857).withAlpha (0.22f));
        // Hinweise in Alltagssprache
        genreBox.setTooltip (juce::String::fromUTF8 ("Welche Musikrichtung? Psytrance, Hitech, Darkpsy, Progressive folgen eigenen Psy-Regeln. Techno, Trance, Pop, Rock, Reggae und Jazz kommen aus der Statistik von rund 680 000 echten Songs."));
        darkKnob.setTooltip (juce::String::fromUTF8 ("Wie dunkel sollen die Akkorde klingen? Links hell und freundlich, rechts düster und bedrohlich."));
        mutKnob.setTooltip (juce::String::fromUTF8 ("Wie gewagt? Links sichere, typische Wechsel, rechts überraschende und seltene."));
        countBox.setTooltip (juce::String::fromUTF8 ("Wie viele Akkorde hat eine Idee?"));
        pedalBtn.setTooltip (juce::String::fromUTF8 ("Der Bass bleibt immer auf dem Grundton liegen, nur die Akkorde darüber wechseln – typisch für Psy und Hitech."));
        newBtn.setTooltip (juce::String::fromUTF8 ("Macht 4 neue Vorschläge und nimmt gleich den ersten als deine Folge. Ideen mit Stern bleiben."));
        varyBtn.setTooltip (juce::String::fromUTF8 ("Tauscht in der gewählten Idee einen Akkord aus. Der erste Akkord bleibt."));
        undoBtn.setTooltip (juce::String::fromUTF8 ("Rückgängig: holt deine vorige Folge zurück."));
        redoBtn.setTooltip (juce::String::fromUTF8 ("Wiederherstellen: nimmt das Rückgängig zurück."));
        suggestBtn.setTooltip (juce::String::fromUTF8 ("Zeigt Akkorde, die gut nach dem letzten Akkord passen – sicher, farbig oder mutig. Auswählen = hinten anhängen."));
        viewBtn.setTooltip (juce::String::fromUTF8 ("Wechselt zwischen Akkord-Blöcken und Piano Roll (Töne über die Zeit). Bearbeiten geht in beiden."));
        rhyPrev.setTooltip (juce::String::fromUTF8 ("Vorheriger Rhythmus"));
        rhyNext.setTooltip (juce::String::fromUTF8 ("Nächster Rhythmus"));
        lenBox.setTooltip (juce::String::fromUTF8 ("Wie lange bleibt jeder Akkord stehen? Gilt für alle Akkorde – eigene Längen aus DEINE FOLGE werden dabei zurückgesetzt."));
        varKnob.setTooltip (juce::String::fromUTF8 ("Abwechslung bei den Längen: 0 = alle Akkorde gleich lang, je höher, desto mehr werden manche kürzer oder länger."));
        changeBox.setTooltip (juce::String::fromUTF8 ("Soll sich die Folge beim Spielen von selbst ändern? Aus = sie bleibt immer gleich."));
        voicingBox.setTooltip (juce::String::fromUTF8 ("Wie liegen die Töne? Eng, weit, tief, hoch – oder „Intelligent“, dann sucht das Plugin die schönste Lage selbst."));
        transBox.setTooltip (juce::String::fromUTF8 ("Kleine Töne zwischen zwei Akkorden, die zum nächsten Akkord hinführen. Aus = keine."));
        arpOffBtn.setTooltip (juce::String::fromUTF8 ("Schaltet den ARP aus – dann klingen die Akkorde wieder als Akkorde."));
        // ---- Seiten FOLGE | SPIELEN
        // 26.12.: neue Startseite EINFACH (page 2) vor den beiden bisherigen Seiten FOLGE (0) und SPIELEN (1).
        // Neue Eigenschaft „chordPg“ (vorher „chordPage“): auch bestehende Projekte öffnen einmal auf der neuen Seite.
        page = juce::jlimit (0, 2, (int) proc.apvts.state.getProperty ("chordPg", 2));
        pageBtn[0].setButtonText (juce::String::fromUTF8 ("① EINFACH"));
        pageBtn[1].setButtonText (juce::String::fromUTF8 ("② FOLGE (bauen)"));
        pageBtn[2].setButtonText (juce::String::fromUTF8 ("③ SPIELEN (Motions & Klang)"));
        pageBtn[0].setTooltip (juce::String::fromUTF8 ("Die einfache Seite: Stil wählen, würfeln, Taste halten."));
        pageBtn[1].setTooltip (juce::String::fromUTF8 ("Für Fortgeschrittene: Folge finden und Akkord für Akkord bauen."));
        pageBtn[2].setTooltip (juce::String::fromUTF8 ("Für Fortgeschrittene: Motions, Voicing, Bass, Spannung."));
        for (int i = 0; i < 3; ++i)
        {
            pageBtn[(size_t) i].setColour (juce::TextButton::buttonOnColourId, accent.withAlpha (0.5f));
            pageBtn[(size_t) i].onClick = [this, i] { gotoPage (pageOfButton (i)); };
            addAndMakeVisible (pageBtn[(size_t) i]);
        }
        addChildComponent (easy);
        easy.onInfo = [this] (const juce::String& t) { if (onInfo) onInfo (t); };
        easy.onGoto = [this] (int pg) { gotoPage (pg); };
        easy.onHistory = [this] (bool back) { if (back) stepHistory (undo, redo); else stepHistory (redo, undo); };
        easy.onLength = [this] (int item) { setLength (item); updating = true; readBack(); updating = false; };
        easy.onClip = [this] { return writeClip(); };
        easy.onAppend = [this] (psy::Chord c) { c.len = 0; c.locked = false; appendChord (c); };
        easy.onDice = [this] (int what)
        {
            if (what == 2) { proc.apvts.state.setProperty ("chordStyle", -1, nullptr); rollEverything(); return; }
            if (what == 1)
            {
                // Stil gewählt: die neue Spielweise bleibt in der Familie des Stils (z. B. PSY GATE -> „Treibend“), sonst aus allem
                const int st = (int) proc.apvts.state.getProperty ("chordStyle", -1);
                const auto& sts = chordeasy::styles();
                if (st >= 0 && st < (int) sts.size())
                {
                    const bool wasScope = motionScopeBtn.getToggleState();
                    motionBrowser.cat = sts[(size_t) st].motionCat;
                    motionScopeBtn.setToggleState (true, juce::dontSendNotification);
                    rollMotion (true, sts[(size_t) st].motionCat == 9);
                    motionScopeBtn.setToggleState (wasScope, juce::dontSendNotification);
                }
                else rollMotion();
                return;
            }
            pushUndo(); proc.cGenerate(); proc.cSelect (juce::Random::getSystemRandom().nextInt (4), false); proc.cApply();
            const auto pr = proc.getProgression();
            proc.auditionChords (pr, pr.size() > 4 ? 2.0 : 4.0);
            if (onInfo) onInfo (juce::String::fromUTF8 ("Neue Akkorde – die Spielweise bleibt. Der Pfeil holt die vorige Folge zurück."));
            repaint();
        };
        easy.onStyle = [this] (int i) { applyStyle (i); };
        // ---- Motions
        addChildComponent (motionBrowser);
        motionBrowser.isFav = [this] (int c, int i) { return motionFavs().contains (favKey (c, i)); };
        motionBrowser.onFav = [this] (int c, int i)
        {
            auto f = motionFavs(); const auto k = favKey (c, i);
            if (f.contains (k)) f.removeString (k); else f.add (k);
            proc.apvts.state.setProperty ("motionFavs", f.joinIntoString (" "), nullptr);
        };
        motionBrowser.onPick = [this] (int c, int i) { applyMotion (c, i); };
        motionBrowser.onAudition = [this] (int c, int i) { auditionMotion (c, i); };
        motionBrowser.curCat = (int) proc.apvts.state.getProperty ("motionCat", -1);
        motionBrowser.curItem = (int) proc.apvts.state.getProperty ("motionItem", -1);
        if (motionBrowser.curCat >= 0) motionBrowser.cat = motionBrowser.curCat;
        motionOnBtn.setClickingTogglesState (true);
        motionOnBtn.getProperties().set ("role", "switch");   // Ein/Aus im Apple-Stil
        motionOnBtn.setColour (juce::TextButton::buttonOnColourId, accent.withAlpha (0.5f));
        motionOnBtn.setToggleState (proc.param ("progRhythm") != psy::harmony::Pad || proc.param ("progMelody") != 0, juce::dontSendNotification);
        motionOnBtn.onClick = [this] { setMotionOn (motionOnBtn.getToggleState()); };
        motionDice.onClick = [this] { rollMotion(); };
        motionScopeBtn.setClickingTogglesState (true);
        motionScopeBtn.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffffc857).withAlpha (0.45f));
        for (auto* c : std::initializer_list<juce::Component*> { &motionOnBtn, &motionDice, &motionScopeBtn, &crDice, &crDens }) addChildComponent (*c);
        crDice.onClick = [this] { buildCallResponse (true); };
        crDice.setTooltip (juce::String::fromUTF8 ("Frage & Antwort: Akkorde neu über den Loop verteilen."));
        crDens.setRange (0.0, 1.0, 0.0);
        crDens.setValue ((double) proc.apvts.state.getProperty ("crDens", 0.35), juce::dontSendNotification);
        crDens.setColour (juce::Slider::thumbColourId, accent);
        crDens.setColour (juce::Slider::trackColourId, accent.withAlpha (0.5f));
        crDens.onDragEnd = [this] { proc.apvts.state.setProperty ("crDens", crDens.getValue(), nullptr); buildCallResponse (false); };
        crDens.setTooltip (juce::String::fromUTF8 ("Dichte: links 2 Akkorde im Loop, rechts bis zu 6."));
        motionOnBtn.setTooltip (juce::String::fromUTF8 ("Motion an/aus. Aus = die Akkorde klingen einfach gehalten."));
        motionDice.setTooltip (juce::String::fromUTF8 ("Zufall: eine Motion aus dem ganzen Wissen des Plugins, leicht variiert – zum Inspirieren. Gefällt sie dir, mit ♥ merken."));
        motionScopeBtn.setTooltip (juce::String::fromUTF8 ("An: der Würfel bleibt in der links gewählten Kategorie (z. B. nur Psy oder nur Melodie)."));
        // ---- Voicing-Kosmos-Regler und Spannung
        using APVTS2 = juce::AudioProcessorValueTreeState;
        struct KDef { juce::Slider* k; const char* id; const char* tip; };
        const KDef kdefs[] = {
            { &spreadKnob, "progSpread", "Spread: wie weit die Töne auseinanderliegen – links eng, rechts weit." },
            { &colorKnob, "progVColor", "Farbe: mehr oder weniger Spannungstöne (7, 9 …) im intelligenten Voicing." },
            { &widthKnob, "progVWidth", "Breite: wie weit das intelligente Voicing gespreizt ist." },
            { &smoothKnob, "progVSmooth", "Glätte: wie wenig die Töne von Akkord zu Akkord springen." },
            { &tensionKnob, "progTension", "Spannung: baut über die Folge Spannung auf (Dominante, sus, verminderte, bII) – und löst am Ende auf." },
            { &evolveKnob, "progEvolve", "Entwicklung: die Folge verändert sich langsam über die Durchläufe." },
            { &chaosKnob, "progChaos", "Chaos: kleine Zufälle im Rhythmus und in der Lautstärke – lebendiger." } };
        for (auto& d : kdefs)
        {
            d.k->setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            d.k->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 50, 15);
            d.k->setTooltip (juce::String::fromUTF8 (d.tip));
            addChildComponent (*d.k);
            knobAtts.push_back (fkAttach<APVTS2::SliderAttachment> (proc.apvts, d.id, *d.k));
        }
        rhyPrev.onClick = [this] { stepMotion (-1); };
        rhyNext.onClick = [this] { stepMotion (+1); };
        rhyPrev.setTooltip (juce::String::fromUTF8 ("Vorherige Motion"));
        rhyNext.setTooltip (juce::String::fromUTF8 ("Nächste Motion"));
        if (introOn)
        {
            intro = std::make_unique<ChordIntroOverlay>();
            juce::Component::SafePointer<ChordSimpleView> self (this);
            intro->onClose = [this, self]
            {
                proc.apvts.state.setProperty ("chordIntroSeen", true, nullptr);
                Design::setGlobalFlag ("akkord-einfuehrung-gesehen.txt");
                juce::MessageManager::callAsync ([self] { if (self != nullptr) self->intro.reset(); });
            };
            addAndMakeVisible (*intro);
        }
        refreshSecButtons();
        startTimerHz (20);
        readBack();
    }

    void resized() override
    {
        auto r = getLocalBounds();
        // Seiten-Umschalter: FOLGE (finden + bauen) | SPIELEN (Motions, Voicing-Kosmos, Bass, Spannung)
        auto pb = r.removeFromTop (30);
        pageBar = pb;
        pageBtn[0].setBounds (pb.removeFromLeft (120).withTrimmedBottom (4)); pb.removeFromLeft (6);
        pageBtn[1].setBounds (pb.removeFromLeft (150).withTrimmedBottom (4)); pb.removeFromLeft (6);
        pageBtn[2].setBounds (pb.removeFromLeft (210).withTrimmedBottom (4));
        allRedo.setBounds (pb.removeFromRight (30).withTrimmedBottom (4)); pb.removeFromRight (3);
        allUndo.setBounds (pb.removeFromRight (30).withTrimmedBottom (4)); pb.removeFromRight (6);
        allDice.setBounds (pb.removeFromRight (170).withTrimmedBottom (4)); pb.removeFromRight (8);
        pageHint = pb.withTrimmedLeft (14).withTrimmedBottom (4);
        for (int i = 0; i < 3; ++i) pageBtn[(size_t) i].setToggleState (page == pageOfButton (i), juce::dontSendNotification);
        r.removeFromTop (4);
        // 26.12.: Seite EINFACH liegt über dem Bereich zwischen Seitenleiste und Klaviatur
        easy.setVisible (page == 2);
        allDice.setVisible (page != 2); allUndo.setVisible (page != 2); allRedo.setVisible (page != 2);
        if (page == 2)
        {
            auto er = r;
            keysRect = er.removeFromBottom (56);
            er.removeFromBottom (6);
            easy.setBounds (er);
            easy.toFront (false);
            if (intro != nullptr) intro->toFront (false);
        }

        const bool p0 = page == 0, p1 = page == 1;
        for (auto* c : std::initializer_list<juce::Component*> { &tabKey, &tabExplore, &tabWheel }) c->setVisible (p0);
        for (auto* c : std::initializer_list<juce::Component*> { &transBox, &lenBox, &changeBox, &varKnob, &voicingBox, &bassBox, &voicing, &rhyPrev, &rhyNext,
                                                              &motionOnBtn, &motionDice, &motionScopeBtn, &tensionKnob, &evolveKnob, &chaosKnob })
            c->setVisible (p1);
        motionBrowser.setVisible (p1);
        if (! p1) { crDice.setVisible (false); crDens.setVisible (false); }
        rhythmSel = {};

        // ③ DEINE FOLGE + Klaviatur unten (auf beiden Seiten gleich; auf SPIELEN kompakter)
        auto kb = r.removeFromBottom (56);
        keysRect = kb;
        r.removeFromBottom (6);
        if (p1)
        {
            folgeRect = r.removeFromBottom (std::min (170, r.getHeight() / 2));
            r.removeFromBottom (8);
            layoutFolge();
        }

        if (p0)
        {
            // ① IDEEN
            auto s1 = r.removeFromTop (18 + 58 + 78);
            sec1 = s1;
            s1.removeFromTop (18);
            auto top = s1.removeFromTop (58);
            auto lab = [] (juce::Rectangle<int>& row, int w) { return row.removeFromLeft (w); };
            genreRect = lab (top, 170); genreBox.setBounds (genreRect.withTrimmedTop (18).withHeight (28)); top.removeFromLeft (8);
            darkRect = lab (top, 70); darkKnob.setBounds (darkRect.withTrimmedTop (12)); top.removeFromLeft (4);
            mutRect = lab (top, 70); mutKnob.setBounds (mutRect.withTrimmedTop (12)); top.removeFromLeft (8);
            countRect = lab (top, 110); countBox.setBounds (countRect.withTrimmedTop (18).withHeight (28)); top.removeFromLeft (8);
            pedalBtn.setBounds (lab (top, 170).withTrimmedTop (20).withHeight (26));
            libMoreBtn.setBounds (top.removeFromRight (28).withTrimmedTop (18).withHeight (28)); top.removeFromRight (2);
            libBtn.setBounds (top.removeFromRight (100).withTrimmedTop (18).withHeight (28)); top.removeFromRight (8);
            varyBtn.setBounds (top.removeFromRight (100).withTrimmedTop (18).withHeight (28)); top.removeFromRight (6);
            newBtn.setBounds (top.removeFromRight (150).withTrimmedTop (14).withHeight (36));
            s1.removeFromTop (4);
            const int cw = (s1.getWidth() - 30) / 4;
            for (int i = 0; i < 4; ++i) { cardRect[(size_t) i] = s1.removeFromLeft (cw); s1.removeFromLeft (10); }
            r.removeFromTop (8);
            // ② AKKORDE DER TONART (Reiter: Tonart | Explore | Quintenkreis) – Explore und Quintenkreis nehmen den Platz von ① mit
            sec2 = r.removeFromTop (18 + 44);
            chipsArea = sec2.withTrimmedTop (18);
            bigArea = sec1.getUnion (sec2);
            auto tr = (tab != 0 ? bigArea : sec2).withHeight (18);
            tabWheel.setBounds (tr.removeFromRight (110));  tr.removeFromRight (4);
            tabExplore.setBounds (tr.removeFromRight (90)); tr.removeFromRight (4);
            tabKey.setBounds (tr.removeFromRight (80));
            exploreArea = bigArea.withTrimmedTop (22);
            wheel.setBounds (exploreArea.withSizeKeepingCentre (std::min (exploreArea.getWidth(), exploreArea.getHeight() * 2), exploreArea.getHeight()));
            tabKey.setToggleState (tab == 0, juce::dontSendNotification);
            tabExplore.setToggleState (tab == 1, juce::dontSendNotification);
            tabWheel.setToggleState (tab == 2, juce::dontSendNotification);
            r.removeFromTop (8);
            folgeRect = r;   // ③ DEINE FOLGE: der Rest unter ① und ②
            layoutFolge();
        }
        const bool ideasVisible = p0 && tab == 0;
        for (auto* c : std::initializer_list<juce::Component*> { &genreBox, &countBox, &darkKnob, &mutKnob, &pedalBtn, &newBtn, &varyBtn, &libBtn, &libMoreBtn })
            c->setVisible (ideasVisible);
        wheel.setVisible (p0 && tab == 2);

        if (p1)
        {
            // Motion-Leiste: an/aus · Name + Notenbild · ‹ › · 🎲 Zufall · Zufall nur in dieser Kategorie
            auto strip = r.removeFromTop (40);
            motionStrip = strip;
            auto st = strip.reduced (8, 5);
            motionOnBtn.setBounds (st.removeFromLeft (120)); st.removeFromLeft (8);
            rhyPrev.setBounds (st.removeFromLeft (26)); st.removeFromLeft (4);
            motionNameRect = st.removeFromLeft (300); st.removeFromLeft (4);
            rhyNext.setBounds (st.removeFromLeft (26)); st.removeFromLeft (12);
            motionDice.setBounds (st.removeFromLeft (130)); st.removeFromLeft (6);
            motionScopeBtn.setBounds (st.removeFromLeft (170));
            const bool cr = callRespActive();
            crDice.setVisible (cr); crDens.setVisible (cr);
            if (cr)
            {
                st.removeFromLeft (10);
                crDensLabel = st.removeFromLeft (52);
                crDens.setBounds (st.removeFromLeft (90));
                st.removeFromLeft (4);
                crDice.setBounds (st.removeFromLeft (130));
            }
            r.removeFromTop (8);
            // links: Motions-Browser · rechts: Voicing-Kosmos mit Reglern, darunter Bass, Übergänge, Längen, Spannung
            auto right = r.removeFromRight (std::min (500, r.getWidth() / 2));
            r.removeFromRight (8);
            motionBrowser.setBounds (r);
            playRect = right;
            auto rr = right.reduced (10, 8).withTrimmedTop (16);
            auto lower = rr.removeFromBottom (std::min (150, rr.getHeight() / 2));
            rr.removeFromBottom (6);
            // Kosmos + Voicing-Auswahl + Regler (Spread bzw. Farbe/Breite/Glätte)
            auto ctl = rr.removeFromLeft (170);
            rr.removeFromLeft (8);
            voicing.setBounds (rr);
            voicingRect = ctl.removeFromTop (46); voicingBox.setBounds (voicingRect.withTrimmedTop (16).withHeight (26));
            ctl.removeFromTop (4);
            const bool smart = proc.param ("progVoicing") == psy::chordplus::VSmart;
            spreadKnob.setVisible (! smart);
            for (auto* k : { &colorKnob, &widthKnob, &smoothKnob }) k->setVisible (smart);
            vKnobArea = ctl;
            if (smart)
            {
                auto row = ctl.removeFromTop (std::min (78, ctl.getHeight()));
                const int w = row.getWidth() / 3;
                colorKnob.setBounds (row.removeFromLeft (w).withTrimmedTop (16));
                widthKnob.setBounds (row.removeFromLeft (w).withTrimmedTop (16));
                smoothKnob.setBounds (row.withTrimmedTop (16));
            }
            else spreadKnob.setBounds (ctl.removeFromTop (std::min (78, ctl.getHeight())).withSizeKeepingCentre (70, std::min (78, ctl.getHeight())).withTrimmedTop (16));
            // untere Reihen: Bass · Übergänge · Akkordlänge · Wechsel | Abwechslung · Spannung · Entwicklung · Chaos
            auto row1 = lower.removeFromTop (46);
            const int w4 = (row1.getWidth() - 18) / 4;
            bassRect = row1.removeFromLeft (w4); bassBox.setBounds (bassRect.withTrimmedTop (16).withHeight (26)); row1.removeFromLeft (6);
            transRect = row1.removeFromLeft (w4); transBox.setBounds (transRect.withTrimmedTop (16).withHeight (26)); row1.removeFromLeft (6);
            lenRect = row1.removeFromLeft (w4); lenBox.setBounds (lenRect.withTrimmedTop (16).withHeight (26)); row1.removeFromLeft (6);
            changeRect = row1; changeBox.setBounds (changeRect.withTrimmedTop (16).withHeight (26));
            lower.removeFromTop (6);
            auto row2 = lower.removeFromTop (std::min (84, lower.getHeight()));
            const int k4 = row2.getWidth() / 4;
            varRect = row2.removeFromLeft (k4); varKnob.setBounds (varRect.withTrimmedTop (16));
            tensionRect = row2.removeFromLeft (k4); tensionKnob.setBounds (tensionRect.withTrimmedTop (16));
            evolveRect = row2.removeFromLeft (k4); evolveKnob.setBounds (evolveRect.withTrimmedTop (16));
            chaosRect = row2; chaosKnob.setBounds (chaosRect.withTrimmedTop (16));
        }
        else
        {
            spreadKnob.setVisible (false);
            for (auto* k : { &colorKnob, &widthKnob, &smoothKnob }) k->setVisible (false);
        }
        if (rhythmBrowser != nullptr) rhythmBrowser->setBounds (getLocalBounds());
        if (intro != nullptr) intro->setBounds (getLocalBounds());
    }

    void layoutFolge()
    {
        auto bar = folgeRect.reduced (10, 0).removeFromTop (26).withTrimmedTop (2);
        bar.removeFromLeft (128);   // Platz für den Titel „③ DEINE FOLGE“
        secLabelRect = bar.removeFromLeft (64).withHeight (22);
        for (auto& b : secBtn) { b.setBounds (bar.removeFromLeft (26).withHeight (22)); bar.removeFromLeft (2); }
        bar.removeFromLeft (12);
        undoBtn.setBounds (bar.removeFromLeft (30).withHeight (22)); bar.removeFromLeft (3);
        redoBtn.setBounds (bar.removeFromLeft (30).withHeight (22)); bar.removeFromLeft (3);
        clearBtn.setBounds (bar.removeFromLeft (62).withHeight (22)); bar.removeFromLeft (10);
        lenInfoRect = bar.removeFromLeft (170).withHeight (22);
        viewBtn.setBounds (bar.removeFromRight (100).withHeight (22)); bar.removeFromRight (8);
        penBtn.setVisible (roll); muteBtn.setVisible (roll);
        if (roll)
        {
            muteBtn.setBounds (bar.removeFromRight (70).withHeight (22)); bar.removeFromRight (3);
            penBtn.setBounds (bar.removeFromRight (80).withHeight (22)); bar.removeFromRight (8);
        }
        tonnetzStepsBtn.setBounds (bar.removeFromRight (30).withHeight (22)); bar.removeFromRight (1);
        tonnetzBtn.setBounds (bar.removeFromRight (34).withHeight (22)); bar.removeFromRight (6);
        suggestDice.setBounds (bar.removeFromRight (30).withHeight (22)); bar.removeFromRight (3);
        suggestBtn.setButtonText (juce::String::fromUTF8 (roll ? "💡 WAS PASST?" : "💡 WAS PASST ALS NÄCHSTES?"));
        suggestBtn.setBounds (bar.removeFromRight (roll ? 130 : 210).withHeight (22));
        dragRect = folgeRect.withTrimmedLeft (folgeRect.getWidth() - 130).withTrimmedTop (30).withTrimmedBottom (30).reduced (6, 4);
        blocksArea = folgeRect.reduced (10, 0).withTrimmedTop (30).withTrimmedBottom (30).withTrimmedRight (130);
        arpOffBtn.setBounds (folgeRect.withTrimmedTop (folgeRect.getHeight() - 26).withTrimmedLeft (folgeRect.getWidth() - 110).reduced (4, 2));
        arrRow = folgeRect.reduced (12, 0).withTrimmedTop (folgeRect.getHeight() - 27).withHeight (22).withTrimmedRight (120);
        layoutArrangement();
    }

    void paint (juce::Graphics& g) override
    {
        const auto dim = Design::C::text.withAlpha (0.55f);
        auto label = [&] (juce::Rectangle<int> rr, const char* t, juce::Justification j = juce::Justification::centredLeft)
        {
            g.setColour (dim); g.setFont (juce::FontOptions (11.0f));
            g.drawText (juce::String::fromUTF8 (t), rr.withHeight (16), j);
        };
        const int tonic = psy::posMod (proc.currentKey().root, 12);
        const auto prog = proc.getProgression();
        g.setColour (Design::C::text.withAlpha (0.5f)); g.setFont (juce::FontOptions (11.0f));
        g.drawText (page == 2 ? juce::String::fromUTF8 ("Taste halten – es klingt. Feinheiten auf ② und ③.")
                    : page == 0 ? juce::String::fromUTF8 ("Folge finden und bauen – wie sie gespielt wird, stellst du auf SPIELEN ein")
                              : juce::String::fromUTF8 ("Wie deine Folge gespielt wird: Motion wählen (oder 🎲), Voicing, Bass, Spannung"),
                    pageHint, juce::Justification::centredLeft);
        if (page == 2) { chipRects.clear(); exploreRects.clear(); paintKeys (g); return; }
        if (page == 0)
        {
            if (tab == 0)
            {
                sectionTitle (g, sec1, 1, "IDEEN", "Genre und Stimmung wählen, „4 NEUE IDEEN“ drücken – Klick auf eine Karte macht sie zu deiner Folge");
                label (genreRect, "GENRE");
                label (darkRect, "Mood", juce::Justification::centred);
                label (mutRect, "Surprise", juce::Justification::centred);
                label (countRect, juce::String::fromUTF8 ("Länge").toRawUTF8());
                paintCards (g, prog);
                paintChips (g, tonic);
            }
            else
            {
                chipRects.clear();
                g.setColour (Design::C::text.withAlpha (0.04f));
                g.fillRoundedRectangle (bigArea.toFloat(), 7.0f);
                if (tab == 1)
                {
                    sectionTitle (g, bigArea, 2, "EXPLORE", "links dunkel · rechts hell · unten sicher · oben mutig — Klick = anhören, ziehen = in deine Folge, Doppelklick = hinten an");
                    paintExplore (g, tonic);
                }
                else
                {
                    exploreRects.clear();
                    sectionTitle (g, bigArea, 2, "QUINTENKREIS", "außen Dur, innen Moll — Klick = Akkord hinten an deine Folge");
                }
            }
        }
        else
        {
            chipRects.clear(); exploreRects.clear();
            // Motion-Leiste
            g.setColour (Design::C::text.withAlpha (0.05f)); g.fillRoundedRectangle (motionStrip.toFloat(), 7.0f);
            paintMotionName (g);
            // rechte Spalte
            g.setColour (Design::C::text.withAlpha (0.04f)); g.fillRoundedRectangle (playRect.toFloat(), 7.0f);
            g.setColour (dim); g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
            g.drawText (juce::String::fromUTF8 ("VOICING-KOSMOS · BASS · SPANNUNG"), playRect.reduced (10, 4).withHeight (16), juce::Justification::centredLeft);
            label (voicingRect, "Voicing (Lage der Töne)");
            if (proc.param ("progVoicing") == psy::chordplus::VSmart)
            {
                const int w = vKnobArea.getWidth() / 3;
                label (vKnobArea.withWidth (w), "Farbe", juce::Justification::centred);
                label (vKnobArea.withTrimmedLeft (w).withWidth (w), "Breite", juce::Justification::centred);
                label (vKnobArea.withTrimmedLeft (2 * w), juce::String::fromUTF8 ("Glätte").toRawUTF8(), juce::Justification::centred);
            }
            else label (vKnobArea, "Spread (eng ↔ weit)", juce::Justification::centred);
            label (bassRect, "Bass");
            label (transRect, juce::String::fromUTF8 ("Übergänge").toRawUTF8());
            label (lenRect, juce::String::fromUTF8 ("Akkordlänge (alle)").toRawUTF8());
            label (changeRect, "Wechsel");
            label (varRect, "Abwechslung", juce::Justification::centred);
            label (tensionRect, "Tension", juce::Justification::centred);
            label (evolveRect, "Entwicklung", juce::Justification::centred);
            label (chaosRect, "Chaos", juce::Justification::centred);
        }
        paintFolge (g, prog, tonic);
        paintKeys (g);
    }

    void paintOverChildren (juce::Graphics& g) override
    {
        // Ziehen: Einfüge-Marke und der mitgezogene Akkord
        if (drag == DragChip || drag == DragMove)
        {
            if (dropIndex >= 0 && blocksArea.expanded (0, 20).contains (dragPos))
            {
                g.setColour (juce::Colour (0xffffc857));
                if (dropReplace && dropIndex < (int) blockRects.size()) g.drawRoundedRectangle (blockRects[(size_t) dropIndex].toFloat(), 6.0f, 3.0f);
                else g.fillRect (juce::Rectangle<float> ((float) insertX (dropIndex) - 2.0f, (float) blocksArea.getY(), 4.0f, (float) blocksArea.getHeight()));
            }
            auto r = juce::Rectangle<int> (0, 0, 64, 34).withCentre (dragPos);
            g.setColour (accent.withAlpha (0.85f)); g.fillRoundedRectangle (r.toFloat(), 6.0f);
            g.setColour (juce::Colours::black); g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
            g.drawText (juce::String::fromUTF8 (psy::chordName (dragChord).c_str()), r, juce::Justification::centred);
        }
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const int h = blockAt (e.getPosition());
        if (h != hoverIdx) { hoverIdx = h; repaint (blocksArea); }
        setMouseCursor (h >= 0 && nearRightEdge (h, e.getPosition()) ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
    }
    void mouseExit (const juce::MouseEvent&) override { if (hoverIdx >= 0) { hoverIdx = -1; repaint (blocksArea); } }

    void mouseDown (const juce::MouseEvent& e) override
    {
        dragStarted = false; drag = DragNone; dragIdx = -1;
        const auto pos = e.getPosition();
        // Rhythmus-Name: Fenster nach Stil, mit Vorhören
        if (rhythmSel.contains (pos)) { openRhythmBrowser(); return; }
        // Arrangement-Felder: Klick = nächster Abschnitt, Rechtsklick = entfernen
        for (size_t i = 0; i < arrRects.size(); ++i)
            if (arrRects[i].contains (pos))
            {
                auto a = arrangement();
                if (e.mods.isPopupMenu()) a.remove ((int) i);
                else if ((int) i < a.size()) a.set ((int) i, juce::String::charToString ((juce::juce_wchar) ('A' + ((a[(int) i][0] - 'A' + 1) % 4))));
                setArrangement (a);
                return;
            }
        // Explore-Karte: wie die Akkorde der Tonart
        for (size_t k = 0; k < exploreRects.size() && tab == 1; ++k)
            if (exploreRects[k].contains (pos))
            {
                const auto c = exploreChords[k];
                if (e.getNumberOfClicks() >= 2) { appendChord (c); return; }
                dragChord = c; drag = DragChip; dragIdx = (int) k;
                proc.auditionChords ({ c }, 2.0);
                return;
            }
        for (int i = 0; i < 4 && tab == 0; ++i)
        {
            if (starRect (i).contains (pos)) { proc.cToggleFav (i); repaint(); return; }
            if (cardRect[(size_t) i].contains (pos) && i < (int) proc.cIdeas.size() && ! proc.cIdeas[(size_t) i].chords.empty())
            {
                pushUndo(); proc.cSelect (i, false); proc.cApply(); listenIfQuiet(); repaint(); return;
            }
        }
        // ② Akkorde der Tonart
        for (size_t k = 0; k < chipRects.size(); ++k)
            if (chipRects[k].contains (pos))
            {
                const auto chips = scaleChords();
                if (k >= chips.size()) return;
                if (e.mods.isPopupMenu()) { showChipMenu (chips[k]); return; }
                if (e.getNumberOfClicks() >= 2) { appendChord (chips[k]); return; }
                dragChord = chips[k]; drag = DragChip; dragIdx = (int) k;
                proc.auditionChords ({ chips[k] }, 2.0);
                return;
            }
        // ③ Folge
        const auto prog = proc.getProgression();
        if (plusRect.contains (pos)) { showSuggestMenu ((int) prog.size() - 1, nullptr); return; }
        const int k = blockAt (pos);
        if (k < 0 || k >= (int) prog.size()) return;
        if (e.mods.isPopupMenu()) { showBlockMenu (k); return; }
        if (closeRect (k).contains (pos)) { removeChord (k); return; }
        if (! nearRightEdge (k, pos) && rollMouseDown (e, k)) return;   // Piano Roll: Ton setzen/verschieben/entfernen
        dragIdx = k;
        if (nearRightEdge (k, pos))
        {
            drag = DragResize;
            const auto lens = proc.chordLensForUi (prog);
            double total = 0.0; for (double L : lens) total += L;
            pxPerBeat = (double) blocksArea.getWidth() / std::max (1.0, total);
            resizeStartBeats = k < (int) lens.size() ? lens[(size_t) k] : 4.0;
            pushUndo();
            return;
        }
        drag = DragMove; dragChord = prog[(size_t) k];
        proc.auditionChords ({ prog[(size_t) k] }, 2.0);
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragStarted) return;
        const auto pos = e.getPosition();
        if (drag == DragRollNote) { rollMouseDrag (e); return; }
        if (drag == DragResize && dragIdx >= 0)
        {
            const double beats = resizeStartBeats + (double) e.getDistanceFromDragStartX() / std::max (1.0, pxPerBeat);
            setChordLen (dragIdx, beats, false);
            return;
        }
        if (e.getDistanceFromDragStart() < 6) return;
        // ganze Folge in die DAW
        if (dragRect.contains (e.getMouseDownPosition()))
        {
            const auto f = writeClip();   // mit Arrangement: alle Abschnitte hintereinander
            if (f.existsAsFile()) { dragStarted = true; juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this); }
            return;
        }
        if (drag == DragMove || drag == DragChip)
        {
            // aus dem Plugin hinaus gezogen: einzelner Akkord der Folge als MIDI in die DAW
            if (drag == DragMove && ! getLocalBounds().contains (pos))
            {
                const auto f = proc.writeSingleChordMidiFile (dragIdx);
                drag = DragNone; repaint();
                if (f.existsAsFile()) { dragStarted = true; juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this); }
                return;
            }
            dragPos = pos;
            computeDrop (pos);
            repaint();
        }
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        const auto mode = drag;
        drag = DragNone;
        if (mode == DragResize) { repaint(); return; }
        if (mode == DragRollNote) { rollMouseUp(); repaint(); return; }
        if ((mode == DragMove || mode == DragChip) && e.getDistanceFromDragStart() >= 6 && dropIndex >= 0 && blocksArea.expanded (0, 20).contains (e.getPosition()))
        {
            auto prog = proc.getProgression();
            pushUndo();
            if (mode == DragChip)
            {
                auto c = dragChord;
                if (dropReplace && dropIndex < (int) prog.size()) { c.len = prog[(size_t) dropIndex].len; c.locked = prog[(size_t) dropIndex].locked; prog[(size_t) dropIndex] = c; }
                else if ((int) prog.size() < kMaxProg) prog.insert (prog.begin() + juce::jlimit (0, (int) prog.size(), dropIndex), c);
            }
            else if (dragIdx >= 0 && dragIdx < (int) prog.size())
            {
                const auto c = prog[(size_t) dragIdx];
                const bool copy = e.mods.isAltDown() && (int) prog.size() < kMaxProg;
                if (dropReplace && dropIndex < (int) prog.size())
                {
                    if (copy) prog[(size_t) dropIndex] = c;
                    else std::swap (prog[(size_t) dropIndex], prog[(size_t) dragIdx]);
                }
                else
                {
                    int at = juce::jlimit (0, (int) prog.size(), dropIndex);
                    if (! copy) { prog.erase (prog.begin() + dragIdx); if (at > dragIdx) --at; }
                    prog.insert (prog.begin() + juce::jlimit (0, (int) prog.size(), at), c);
                }
            }
            proc.setProgression (prog);
        }
        dropIndex = -1;
        repaint();
    }

private:
    enum DragMode { DragNone, DragResize, DragMove, DragChip, DragRollNote };
    static constexpr int kMaxProg = 32;   // Akkorde pro Abschnitt
    static constexpr int kMaxArr = 64;   // = FractalKeysProcessor::maxProg: ganzes Arrangement im Clip

    // ---------------------------------------------------------------- Zeichnen
    void sectionTitle (juce::Graphics& g, juce::Rectangle<int> sec, int num, const char* title, const char* hint)
    {
        auto row = sec.removeFromTop (18);
        auto badge = row.removeFromLeft (18).toFloat().reduced (1.0f);
        g.setColour (accent.withAlpha (0.25f)); g.fillEllipse (badge);
        g.setColour (accent); g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText (juce::String (num), badge, juce::Justification::centred);
        row.removeFromLeft (6);
        g.setColour (Design::C::text.withAlpha (0.9f)); g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        const auto t = juce::String::fromUTF8 (title);
        const int tw = juce::GlyphArrangement::getStringWidthInt (juce::Font (juce::FontOptions (12.0f, juce::Font::bold)), t) + 12;
        g.drawText (t, row.removeFromLeft (tw), juce::Justification::centredLeft);
        g.setColour (Design::C::text.withAlpha (0.45f)); g.setFont (juce::FontOptions (10.5f));
        g.drawText (juce::String::fromUTF8 (hint), row, juce::Justification::centredLeft);
    }

    void paintCards (juce::Graphics& g, const std::vector<psy::Chord>& prog)
    {
        const auto dim = Design::C::text.withAlpha (0.55f);
        for (int i = 0; i < 4; ++i)
        {
            const auto c = cardRect[(size_t) i].toFloat();
            const bool has = i < (int) proc.cIdeas.size() && ! proc.cIdeas[(size_t) i].chords.empty();
            const bool sel = has && i == proc.cSel && sameAsProg (proc.cIdeas[(size_t) i].chords, prog);
            g.setColour (sel ? accent.withAlpha (0.20f) : Design::C::text.withAlpha (0.05f));
            g.fillRoundedRectangle (c, 7.0f);
            g.setColour (sel ? accent : Design::C::text.withAlpha (0.22f));
            g.drawRoundedRectangle (c.reduced (0.5f), 7.0f, sel ? 1.8f : 1.0f);
            const bool fav = proc.cFav[(size_t) i];
            g.setColour (fav ? juce::Colour (0xffffc857) : Design::C::text.withAlpha (0.35f));
            g.setFont (juce::FontOptions (18.0f));
            g.drawText (juce::String::fromUTF8 (fav ? "★" : "☆"), starRect (i), juce::Justification::centred);
            auto in = c.reduced (10, 6).toNearestInt();
            if (! has)
            {
                g.setColour (dim); g.setFont (juce::FontOptions (12.0f));
                g.drawFittedText (juce::String::fromUTF8 ("Idee ") + juce::String (i + 1) + juce::String::fromUTF8 (" – „4 NEUE IDEEN“ drücken"), in, juce::Justification::centredLeft, 2);
                continue;
            }
            const auto& d = proc.cIdeas[(size_t) i];
            juce::StringArray names;
            for (auto& ch : d.chords) names.add (juce::String::fromUTF8 (psy::chordName (ch).c_str()));
            g.setColour (sel ? accent.brighter (0.3f) : Design::C::text);
            g.setFont (juce::FontOptions (d.chords.size() > 4 ? 12.0f : 15.0f, juce::Font::bold));
            g.drawFittedText (names.joinIntoString ("  "), in.removeFromTop (d.chords.size() > 4 ? 30 : 22).withTrimmedRight (24), juce::Justification::centredLeft, 2);
            // Stimmungswörter gut lesbar, Begründung klein darunter
            g.setColour (juce::Colour (0xffffc857).withAlpha (0.9f)); g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
            g.drawText (juce::String::fromUTF8 (psy::chordideas::characterNames()[(size_t) juce::jlimit (0, 9, d.character)]), in.removeFromTop (16), juce::Justification::centredLeft);
            g.setColour (dim); g.setFont (juce::FontOptions (10.5f));
            g.drawFittedText (juce::String::fromUTF8 (d.why.c_str()).replace ("\n", " · "), in, juce::Justification::topLeft, 2);
        }
    }

    // Die Akkorde der aktuellen Tonart/Skala (Stufe für Stufe, Dreiklänge aus der Skala)
    std::vector<psy::Chord> scaleChords() const
    {
        const auto key = proc.currentKey();
        const auto& st = key.steps();
        const int n = (int) st.size();
        std::vector<psy::Chord> out;
        if (n < 5) return out;
        for (int i = 0; i < n && i < 9; ++i)
        {
            auto at = [&] (int d) { return st[(size_t) (d % n)] + 12 * (d / n); };
            const int third = at (i + 2) - at (i), fifth = at (i + 4) - at (i);
            psy::Chord c; c.root = psy::posMod (key.root + st[(size_t) i], 12);
            c.minor = third == 3;
            if (third == 3 && fifth == 6) c.kind = 1;          // vermindert
            else if (third == 4 && fifth == 8) c.kind = 2;     // übermäßig
            else if (third == 2 && fifth == 7) c.kind = 3;     // sus2
            else if (third == 5 && fifth == 7) c.kind = 4;     // sus4
            out.push_back (c);
        }
        return out;
    }

    void paintChips (juce::Graphics& g, int tonic)
    {
        const auto key = proc.currentKey();
        static const char* nn[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        const auto& sc = psy::allScales()[(size_t) juce::jlimit (0, (int) psy::allScales().size() - 1, key.scale)];
        const auto hint = juce::String ("(") + nn[psy::posMod (key.root, 12)] + " " + juce::String::fromUTF8 (sc.name)
                          + juce::String::fromUTF8 (")   Klick = anhören · in DEINE FOLGE ziehen = einfügen/ersetzen · Doppelklick = hinten anhängen");
        sectionTitle (g, sec2, 2, "AKKORDE DER TONART", hint.toRawUTF8());
        const auto chips = scaleChords();
        chipRects.clear();
        auto row = chipsArea;
        const int cw = chips.empty() ? 0 : std::min (110, (row.getWidth() - 6 * (int) chips.size()) / std::max (1, (int) chips.size()));
        for (auto& c : chips)
        {
            auto cr = row.removeFromLeft (cw); row.removeFromLeft (6);
            chipRects.push_back (cr);
            const float b = psy::chordideas::brightness (c, tonic);
            const float t = juce::jlimit (0.0f, 1.0f, (b + 4.0f) / 7.0f);
            g.setColour (juce::Colour (0xff1b2a44).interpolatedWith (juce::Colour (0xff6a5a2a), t).withAlpha (0.8f));
            g.fillRoundedRectangle (cr.toFloat(), 6.0f);
            g.setColour (accent.withAlpha (0.35f)); g.drawRoundedRectangle (cr.toFloat().reduced (0.5f), 6.0f, 1.0f);
            auto in = cr.reduced (8, 3);
            g.setColour (juce::Colours::white); g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
            g.drawText (juce::String::fromUTF8 (psy::chordName (c).c_str()), in.removeFromTop (19), juce::Justification::centredLeft);
            g.setColour (accent.brighter (0.2f)); g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
            g.drawText (juce::String::fromUTF8 (psy::chordideas::roman (c, tonic).c_str()), in, juce::Justification::centredLeft);
        }
        if (chips.empty())
        {
            g.setColour (Design::C::text.withAlpha (0.5f)); g.setFont (juce::FontOptions (12.0f));
            g.drawText (juce::String::fromUTF8 ("Diese Skala hat zu wenige Töne für Dreiklänge."), chipsArea, juce::Justification::centredLeft);
        }
    }

    void paintFolge (juce::Graphics& g, const std::vector<psy::Chord>& prog, int tonic)
    {
        const auto dim = Design::C::text.withAlpha (0.55f);
        auto r = folgeRect.toFloat();
        g.setColour (Design::C::text.withAlpha (0.04f));
        g.fillRoundedRectangle (r, 7.0f);
        sectionTitle (g, folgeRect.reduced (10, 4), 3, "DEINE FOLGE", "");
        g.setColour (Design::C::text.withAlpha (0.55f)); g.setFont (juce::FontOptions (11.0f));
        g.drawText (juce::String::fromUTF8 ("Abschnitt"), secLabelRect, juce::Justification::centredRight);
        // Länge der Folge
        const auto lens = proc.chordLensForUi (prog);
        double total = 0.0; for (double L : lens) total += L;
        g.setColour (Design::C::text.withAlpha (0.8f)); g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText (juce::String::fromUTF8 ("Länge: ") + barsText (total) + "  ·  " + juce::String ((int) prog.size()) + "/" + juce::String (kMaxProg)
                        + juce::String::fromUTF8 (" Akkorde"), lenInfoRect, juce::Justification::centredLeft);
        // Ziehen-Feld für die ganze Folge
        g.setColour (accent.withAlpha (0.45f));
        g.drawRoundedRectangle (dragRect.toFloat(), 6.0f, 1.2f);
        g.setColour (Design::C::text.withAlpha (0.85f)); g.setFont (juce::FontOptions (12.0f));
        g.drawFittedText (juce::String::fromUTF8 ("Ganze Folge\nals MIDI-Clip\nhierher ziehen\n→ DAW"), dragRect, juce::Justification::centred, 4);
        blockRects.clear();
        plusRect = {};
        auto area = blocksArea;
        if (prog.empty())
        {
            g.setColour (dim); g.setFont (juce::FontOptions (14.0f));
            g.drawFittedText (juce::String::fromUTF8 ("Noch keine Folge – oben „4 NEUE IDEEN“ drücken oder Akkorde aus ② hierher ziehen."), area, juce::Justification::centred, 2);
            return;
        }
        // Platz für das „+“-Feld am Ende (solange noch Akkorde dazu passen)
        const bool canAdd = (int) prog.size() < kMaxProg;
        auto main = area;
        if (canAdd) { plusRect = main.removeFromRight (44).reduced (3, 0); main.removeFromRight (2); }
        const int playing = anySounding() ? proc.playingChord.load() : -1;
        // Takt-Raster (dünne Linien pro Takt), damit lange Folgen lesbar bleiben
        const double pxBeat = (double) main.getWidth() / std::max (1e-6, total);
        g.setColour (Design::C::text.withAlpha (0.07f));
        for (int bar = 1; bar * 4.0 < total - 1e-6; ++bar)
        {
            const float x = (float) main.getX() + (float) (bar * 4.0 * pxBeat);
            g.drawVerticalLine ((int) x, (float) main.getY() - 3.0f, (float) main.getBottom() + 3.0f);
        }
        if (roll)
        {
            // Piano Roll: Name/Stufe oben in einem eigenen Streifen, Länge unten, die Töne dazwischen
            g.setColour (juce::Colours::black.withAlpha (0.25f));
            g.fillRect (main.withHeight (38));
            paintRoll (g, prog, lens, main.withTrimmedTop (40).withTrimmedBottom (16), pxBeat, playing);
        }
        float x = (float) main.getX();
        static const char* fn[] = { "Tonika", "Subdominante", "Dominante", "Farbe" };
        for (size_t i = 0; i < prog.size(); ++i)
        {
            const float w = (float) (pxBeat * (i < lens.size() ? lens[i] : 4.0));
            auto cr = juce::Rectangle<float> (x, (float) main.getY(), w, (float) main.getHeight()).reduced (2.0f, 0.0f);
            x += w;
            blockRects.push_back (cr.toNearestInt());
            const bool on = (int) i == playing;
            const bool dragging = (drag == DragMove && (int) i == dragIdx);
            const bool isRest = prog[i].rest;
            if (roll && (int) i == rollSel)
            {
                g.setColour (juce::Colour (0xffffc857).withAlpha (0.18f)); g.fillRoundedRectangle (cr, 6.0f);
                g.setColour (juce::Colour (0xffffc857)); g.drawRoundedRectangle (cr.reduced (1.0f), 6.0f, 2.0f);
            }
            if (isRest)
            {
                // Pause: gestrichelter, leerer Block
                g.setColour (juce::Colours::black.withAlpha (0.25f));
                g.fillRoundedRectangle (cr, 6.0f);
                juce::Path pth; pth.addRoundedRectangle (cr.reduced (1.0f), 6.0f);
                juce::Path dashed; const float dl[] = { 5.0f, 4.0f };
                juce::PathStrokeType (1.2f).createDashedStroke (dashed, pth, dl, 2);
                g.setColour (Design::C::text.withAlpha (0.35f)); g.fillPath (dashed);
                g.setColour (Design::C::text.withAlpha (on ? 0.9f : 0.55f));
                g.setFont (juce::FontOptions (cr.getWidth() < 70.0f ? 12.0f : 16.0f, juce::Font::bold));
                const auto orig = prog[i]; auto tmp = orig; tmp.rest = false;
                g.drawFittedText (juce::String::fromUTF8 ("Pause"), cr.reduced (6.0f, 4.0f).toNearestInt().removeFromTop (22), juce::Justification::centredLeft, 1);
                g.setFont (juce::FontOptions (10.5f));
                g.setColour (Design::C::text.withAlpha (0.45f));
                g.drawFittedText (juce::String::fromUTF8 ("stumm: ") + juce::String::fromUTF8 (psy::chordName (tmp).c_str()), cr.reduced (6.0f, 4.0f).toNearestInt().withTrimmedTop (22).removeFromTop (14), juce::Justification::centredLeft, 1);
                g.setColour (Design::C::text.withAlpha (0.55f));
                g.drawText (barsText (i < lens.size() ? lens[i] : 4.0), cr.toNearestInt().reduced (6, 3).removeFromBottom (14), juce::Justification::centredLeft);
                if (on) { g.setColour (accent); g.drawRoundedRectangle (cr, 6.0f, 2.5f); }
                continue;
            }
            if (! roll)
            {
                const float b = psy::chordideas::brightness (prog[i], tonic);
                const float t = juce::jlimit (0.0f, 1.0f, (b + 4.0f) / 7.0f);
                g.setColour (juce::Colour (0xff1b2a44).interpolatedWith (juce::Colour (0xff6a5a2a), t).withAlpha (dragging ? 0.35f : (on ? 1.0f : 0.75f)));
                g.fillRoundedRectangle (cr, 6.0f);
            }
            g.setColour (on ? accent : accent.withAlpha ((int) i == hoverIdx ? 0.7f : 0.35f));
            g.drawRoundedRectangle (cr, 6.0f, on ? 2.5f : 1.0f);
            auto in = cr.reduced (6.0f, 4.0f).toNearestInt();
            const bool narrow = cr.getWidth() < 70.0f;
            g.setColour (juce::Colours::white);
            g.setFont (juce::FontOptions (narrow ? 12.0f : (roll ? 14.0f : 19.0f), juce::Font::bold));
            g.drawFittedText (juce::String::fromUTF8 (psy::chordName (prog[i]).c_str()), in.removeFromTop (narrow || roll ? 17 : 24), juce::Justification::centredLeft, 1);
            g.setColour (accent.brighter (0.2f));
            g.setFont (juce::FontOptions (narrow ? 10.5f : 12.5f, juce::Font::bold));
            g.drawText (juce::String::fromUTF8 (psy::chordideas::roman (prog[i], tonic).c_str()), in.removeFromTop (16), juce::Justification::centredLeft);
            if (! roll && ! narrow)
            {
                g.setColour (Design::C::text.withAlpha (0.6f));
                g.setFont (juce::FontOptions (10.5f));
                g.drawText (juce::String::fromUTF8 (fn[(int) psy::chordscore::function (prog[i], tonic)]), in.removeFromTop (14), juce::Justification::centredLeft);
            }
            // Länge unten im Block, eigene Länge (fest) markiert
            g.setColour (prog[i].locked && prog[i].len != 0 ? juce::Colour (0xffffc857) : Design::C::text.withAlpha (0.55f));
            g.setFont (juce::FontOptions (10.5f));
            g.drawText (barsText (i < lens.size() ? lens[i] : 4.0), cr.toNearestInt().reduced (6, 3).removeFromBottom (14), juce::Justification::centredLeft);
            // Griff am rechten Rand (Länge ziehen) und X (löschen) beim Darüberfahren
            if ((int) i == hoverIdx || (drag == DragResize && (int) i == dragIdx))
            {
                g.setColour (accent.withAlpha (0.8f));
                g.fillRoundedRectangle (cr.getRight() - 5.0f, cr.getCentreY() - 12.0f, 3.0f, 24.0f, 1.5f);
                const auto xr = closeRect ((int) i).toFloat();
                g.setColour (juce::Colours::black.withAlpha (0.5f)); g.fillEllipse (xr);
                g.setColour (juce::Colours::white); g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
                g.drawText ("x", xr, juce::Justification::centred);
            }
        }
        if (canAdd)
        {
            g.setColour (Design::C::text.withAlpha (0.35f));
            const float dl[] = { 4.0f, 4.0f };
            juce::Path p; p.addRoundedRectangle (plusRect.toFloat(), 6.0f);
            juce::PathStrokeType (1.0f).createDashedStroke (p, p, dl, 2);
            g.fillPath (p);
            g.setColour (Design::C::text.withAlpha (0.7f)); g.setFont (juce::FontOptions (20.0f));
            g.drawText ("+", plusRect, juce::Justification::centred);
        }
        // ARP-Hinweis (häufigste Überraschung: „dü dü dü“ statt Akkorde)
        const bool arp = proc.flag ("arpOn");
        arpOffBtn.setVisible (arp);
        if (arrAdd.isVisible() == arp && page == 0) arrAdd.setVisible (! arp);   // 17.12.: „+“ des Arrangements lag über dem ARP-Hinweis
        g.setFont (juce::FontOptions (11.0f));
        if (arp)
        {
            g.setColour (juce::Colour (0xffffc857));
            g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
            g.drawText (juce::String::fromUTF8 ("Hinweis: Der ARP ist an – die Akkorde werden als schnelle Einzeltöne gespielt."),
                        folgeRect.reduced (12, 4).withTrimmedTop (folgeRect.getHeight() - 26).withTrimmedRight (120), juce::Justification::centredLeft);
        }
        else paintArrangement (g);
    }

    // Piano Roll: die Töne jedes Akkords über die Zeit (Lage wie gespielt), Bass orange
    void paintRoll (juce::Graphics& g, const std::vector<psy::Chord>& prog, const std::vector<double>& lens, juce::Rectangle<int> main, double pxBeat, int playing)
    {
        const auto notes = rollNotesFor (prog);
        int lo = 127, hi = 0;
        for (auto& v : notes) for (int n : v) { lo = std::min (lo, n); hi = std::max (hi, n); }
        if (lo > hi) return;
        lo -= 3; hi += 3;
        if (hi - lo < 18) { const int mid = (lo + hi) / 2; lo = mid - 9; hi = mid + 9; }
        const float rowH = (float) main.getHeight() / (float) (hi - lo + 1);
        rollArea = main; rollLo = lo; rollHi = hi; rollRowH = rowH;
        static const bool black[12] = { 0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0 };
        for (int n = lo; n <= hi; ++n)
        {
            const float y = (float) main.getBottom() - (float) (n - lo + 1) * rowH;
            g.setColour (black[n % 12] ? juce::Colours::black.withAlpha (0.18f) : Design::C::text.withAlpha (0.03f));
            g.fillRect ((float) main.getX(), y, (float) main.getWidth(), rowH);
        }
        float x = (float) main.getX();
        for (size_t i = 0; i < prog.size(); ++i)
        {
            const float w = (float) (pxBeat * (i < lens.size() ? lens[i] : 4.0));
            for (size_t j = 0; j < notes[i].size(); ++j)
            {
                const int n = notes[i][j];
                const float y = (float) main.getBottom() - (float) (n - lo + 1) * rowH;
                const bool own = prog[i].nNotes > 0;   // eigene Töne (von Hand) -> gelb
                g.setColour ((j == 0 ? juce::Colour (0xffff9a3c) : own ? juce::Colour (0xffffc857) : accent).withAlpha ((int) i == playing ? 1.0f : 0.8f));
                g.fillRoundedRectangle (x + 3.0f, y + 0.5f, std::max (2.0f, w - 6.0f), std::max (2.0f, rowH - 1.0f), 2.0f);
            }
            x += w;
        }
    }

    void paintRhythm (juce::Graphics& g)
    {
        const int r = proc.param ("progRhythm");
        auto box = rhythmSel.toFloat();
        g.setColour (Design::C::text.withAlpha (0.06f)); g.fillRoundedRectangle (box, 5.0f);
        g.setColour (accent.withAlpha (0.4f)); g.drawRoundedRectangle (box.reduced (0.5f), 5.0f, 1.0f);
        auto in = rhythmSel.reduced (6, 3);
        g.setColour (Design::C::text); g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawFittedText (rhythmName (r), in.removeFromTop (16), juce::Justification::centredLeft, 1);
        // Mini-Notenbild: ein Takt, 16tel-Raster; ganze Akkorde = volle Säule, Einzeltöne = Stufe nach Stimme
        auto pic = in.toFloat().reduced (0.0f, 2.0f);
        const auto hs = psy::harmony::hits (r, 4.0, 3, 1u);
        const float bw = pic.getWidth() / 16.0f;
        g.setColour (Design::C::text.withAlpha (0.08f));
        for (int s = 0; s < 16; s += 4) g.fillRect (pic.getX() + (float) s * bw, pic.getY(), 1.0f, pic.getHeight());
        if (r == psy::harmony::ArpRhythm)
        {
            g.setColour (Design::C::text.withAlpha (0.55f)); g.setFont (juce::FontOptions (10.5f));
            g.drawText (juce::String::fromUTF8 ("der ARP spielt die Akkorde"), pic, juce::Justification::centredLeft);
            return;
        }
        for (auto& h : hs)
        {
            const float x0 = pic.getX() + (float) (h.start / 0.25) * bw;
            const float w = std::max (2.0f, (float) (h.len / 0.25) * bw - 1.0f);
            if (h.voice < 0) { g.setColour (accent.withAlpha (0.5f + 0.5f * h.vel)); g.fillRect (x0, pic.getY(), w, pic.getHeight()); }
            else
            {
                const float rh = pic.getHeight() / 3.0f;
                g.setColour (accent.withAlpha (0.5f + 0.5f * h.vel));
                g.fillRect (x0, pic.getBottom() - (float) (juce::jlimit (0, 2, h.voice) + 1) * rh, w, rh - 1.0f);
            }
        }
    }

    void paintKeys (juce::Graphics& g)
    {
        // Klaviatur C2–C7: gerade klingende Töne leuchten, der tiefste (Bass) orange
        const int lo = 36, hi = 96;
        uint32_t w[4];
        for (int i = 0; i < 4; ++i) w[i] = proc.uiNotes[(size_t) i].load (std::memory_order_relaxed);
        auto on = [&w] (int n) { return n >= 0 && n < 128 && ((w[n >> 5] >> (n & 31)) & 1u) != 0; };
        int lowest = -1; for (int n = 0; n < 128; ++n) if (on (n)) { lowest = n; break; }
        auto r = keysRect.toFloat();
        static const bool black[12] = { 0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0 };
        int whites = 0; for (int n = lo; n <= hi; ++n) whites += black[n % 12] ? 0 : 1;
        const float ww = r.getWidth() / (float) whites;
        const auto bassCol = juce::Colour (0xffff9a3c);
        float x = r.getX();
        std::vector<std::pair<int, float>> blacks;
        for (int n = lo; n <= hi; ++n)
        {
            if (black[n % 12]) { blacks.push_back ({ n, x }); continue; }
            auto k = juce::Rectangle<float> (x, r.getY(), ww, r.getHeight()).reduced (0.5f, 0.0f);
            g.setColour (on (n) ? (n == lowest ? bassCol : accent) : juce::Colour (0xffd8d8d8));
            g.fillRoundedRectangle (k, 2.0f);
            if (n % 12 == 0)
            {
                g.setColour (juce::Colours::black.withAlpha (0.55f)); g.setFont (juce::FontOptions (9.0f));
                g.drawText ("C" + juce::String (n / 12 - 2), k.withTrimmedTop (k.getHeight() - 14), juce::Justification::centred);
            }
            x += ww;
        }
        for (auto& [n, bx] : blacks)
        {
            auto k = juce::Rectangle<float> (bx - ww * 0.32f, r.getY(), ww * 0.64f, r.getHeight() * 0.6f);
            g.setColour (on (n) ? (n == lowest ? bassCol : accent) : juce::Colour (0xff1a1a1a));
            g.fillRoundedRectangle (k, 2.0f);
        }
    }

    // ---------------------------------------------------------------- Rhythmus
    // Nach Stil sortiert (Reihenfolge für ‹ › und die Liste); die Werte bleiben die bestehenden Parameter-Werte
    struct RGroup { const char* name; std::vector<int> items; };
    static const std::vector<RGroup>& rhythmGroups()
    {
        using namespace psy::harmony;
        static const std::vector<RGroup> gr {
            { "Psy / Hitech (treibend)", { PsyStabs, TranceGate, Pump, Stabs332, RSixteenth, RAccentShift } },
            { "Arpeggio (Einzeltöne)",   { ArpUp, ArpDown, Arp8, Broken, ArpRhythm } },
            { "Grooves",                 { RQuarter, REighth, RSyncopated, RDotted, RTriplets, RRandom } },
            { juce::CharPointer_UTF8 ("Fläche").getAddress(), { Pad } } };
        return gr;
    }
    static std::vector<int> rhythmOrder()
    {
        std::vector<int> o;
        for (auto& g : rhythmGroups()) for (int i : g.items) o.push_back (i);
        return o;
    }
    juce::String rhythmName (int r) const
    {
        if (auto* prm = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter ("progRhythm")))
            if (r >= 0 && r < prm->choices.size()) return prm->choices[r];
        return {};
    }
    void stepRhythm (int dir)
    {
        const auto o = rhythmOrder();
        const int cur = proc.param ("progRhythm");
        int at = 0;
        for (int i = 0; i < (int) o.size(); ++i) if (o[(size_t) i] == cur) at = i;
        setP ("progRhythm", (float) o[(size_t) psy::posMod (at + dir, (int) o.size())]);
        repaint();
    }
    void showRhythmMenu()
    {
        juce::PopupMenu m;
        const int cur = proc.param ("progRhythm");
        for (auto& gr : rhythmGroups())
        {
            m.addSectionHeader (juce::String::fromUTF8 (gr.name));
            for (int i : gr.items) m.addItem (i + 1, rhythmName (i), true, i == cur);
        }
        juce::Component::SafePointer<ChordSimpleView> sp (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (rhythmSel)), [sp] (int r)
        {
            if (sp == nullptr || r <= 0) return;
            sp->setP ("progRhythm", (float) (r - 1)); sp->repaint();
        });
    }

    // ---------------------------------------------------------------- Folge bearbeiten
    static juce::String barsText (double beats)
    {
        const double bars = beats / 4.0;
        if (std::abs (bars - std::round (bars)) < 1e-6) return juce::String ((int) std::round (bars)) + (std::round (bars) == 1.0 ? " Takt" : " Takte");
        if (std::abs (bars * 4.0 - std::round (bars * 4.0)) < 1e-6)
        {
            static const char* frac[] = { "", juce::CharPointer_UTF8 ("¼").getAddress(), juce::CharPointer_UTF8 ("½").getAddress(), juce::CharPointer_UTF8 ("¾").getAddress() };
            const int whole = (int) std::floor (bars), q = (int) std::lround ((bars - whole) * 4.0) % 4;
            return (whole > 0 ? juce::String (whole) : juce::String()) + juce::String::fromUTF8 (frac[q]) + (bars <= 1.0 ? " Takt" : " Takte");
        }
        return juce::String (bars, 2) + " Takte";
    }
    // erlaubte Längen einer Akkordbox (Code -> Beats, siehe harmony::lenToBeats)
    static int codeForBeatsSnap (double beats)
    {
        static const int codes[] = { 5, 1, 6, 2, 7, 3, 4 };   // 1, 2, 3, 4, 6, 8, 16 Beats
        int best = 2; double bd = 1e9;
        for (int c : codes) { const double d = std::abs (psy::harmony::lenToBeats (c, 4.0) - beats); if (d < bd) { bd = d; best = c; } }
        return best;
    }
    void setChordLen (int k, double beats, bool withUndo)
    {
        auto prog = proc.getProgression();
        if (k < 0 || k >= (int) prog.size()) return;
        const int code = codeForBeatsSnap (beats);
        if (prog[(size_t) k].len == code && prog[(size_t) k].locked) return;
        if (withUndo) pushUndo();
        prog[(size_t) k].len = code; prog[(size_t) k].locked = true;
        proc.setProgression (prog);
        repaint();
    }
    void removeChord (int k)
    {
        auto prog = proc.getProgression();
        if (k < 0 || k >= (int) prog.size() || prog.size() <= 1) return;
        pushUndo();
        prog.erase (prog.begin() + k);
        proc.setProgression (prog);
        hoverIdx = -1;
        repaint();
    }
    void appendChord (psy::Chord c)
    {
        auto prog = proc.getProgression();
        if ((int) prog.size() >= kMaxProg) return;
        pushUndo();
        c.len = 0; c.locked = false;
        prog.push_back (c);
        proc.setProgression (prog);
        proc.auditionChords ({ c }, 2.0);
        repaint();
    }
    int blockAt (juce::Point<int> p) const
    {
        for (size_t k = 0; k < blockRects.size(); ++k) if (blockRects[k].contains (p)) return (int) k;
        return -1;
    }
    bool nearRightEdge (int k, juce::Point<int> p) const
    {
        return k >= 0 && k < (int) blockRects.size() && p.x >= blockRects[(size_t) k].getRight() - 8 && blockRects[(size_t) k].contains (p);
    }
    juce::Rectangle<int> closeRect (int k) const
    {
        if (k < 0 || k >= (int) blockRects.size()) return {};
        const auto b = blockRects[(size_t) k];
        return { b.getRight() - 22, b.getY() + 4, 15, 15 };
    }
    int insertX (int idx) const
    {
        if (blockRects.empty()) return blocksArea.getX();
        if (idx <= 0) return blockRects.front().getX();
        if (idx >= (int) blockRects.size()) return blockRects.back().getRight();
        return blockRects[(size_t) idx].getX();
    }
    // Ablegen: auf das mittlere Drittel eines Blocks = ersetzen, sonst davor/danach einfügen
    void computeDrop (juce::Point<int> p)
    {
        dropIndex = -1; dropReplace = false;
        if (! blocksArea.expanded (0, 20).contains (p)) return;
        if (blockRects.empty()) { dropIndex = 0; return; }
        for (size_t k = 0; k < blockRects.size(); ++k)
        {
            const auto b = blockRects[k];
            if (p.x < b.getX()) { dropIndex = (int) k; return; }
            if (p.x <= b.getRight())
            {
                const int third = std::max (6, b.getWidth() / 3);
                if (p.x < b.getX() + third) dropIndex = (int) k;
                else if (p.x > b.getRight() - third) dropIndex = (int) k + 1;
                else { dropIndex = (int) k; dropReplace = true; }
                return;
            }
        }
        dropIndex = (int) blockRects.size();
    }

    int scaleMaskNow() const
    {
        const auto key = proc.currentKey();
        int m = 0;
        for (int st : key.steps()) m |= 1 << psy::posMod (key.root + st, 12);
        return m;
    }
    // Vorschläge nach Akkord k (am Ende: zwischen letztem und erstem), drei Stile
    std::vector<psy::chordscore::Candidate> nextCandidates (int k, float surprise, float colour, float courage, size_t count) const
    {
        return nextCandidatesFor (proc.getProgression(), k, surprise, colour, courage, count);
    }
    std::vector<psy::chordscore::Candidate> nextCandidatesFor (std::vector<psy::Chord> prog, int k, float surprise, float colour, float courage, size_t count) const
    {
        const auto key = proc.currentKey();
        psy::chordscore::Weights w; w.surprise = surprise; w.colour = colour; w.courage = courage;
        // Pausen zählen nicht: der Vorgänger ist der letzte klingende Akkord
        for (int i = (int) prog.size() - 1; i >= 0; --i)
            if (prog[(size_t) i].rest) { prog.erase (prog.begin() + i); if (k >= i) --k; }
        if (prog.empty())
        {
            psy::Chord t; t.root = psy::posMod (key.root, 12); t.minor = (scaleMaskNow() >> psy::posMod (key.root + 3, 12)) & 1;
            return psy::chordscore::alternatives (nullptr, t, nullptr, scaleMaskNow(), key.root, w, count);
        }
        const int n = (int) prog.size();
        k = juce::jlimit (0, n - 1, k);
        const psy::Chord& prev = prog[(size_t) k];
        const psy::Chord* next = n > 1 ? &prog[(size_t) ((k + 1) % n)] : nullptr;
        auto out = psy::chordscore::alternatives (&prev, prev, next, scaleMaskNow(), key.root, w, count + 2);
        if (next != nullptr) out.erase (std::remove_if (out.begin(), out.end(), [&] (const psy::chordscore::Candidate& c) { return c.chord.sameHarmony (*next); }), out.end());
        if (out.size() > count) out.resize (count);
        for (auto& c : out) c.chord.rest = false;
        return out;
    }
    // 💡 Was passt als Nächstes? – Auswahl wird nach Akkord k eingefügt
    void showSuggestMenu (int k, juce::Component* target)
    {
        auto prog = proc.getProgression();
        if ((int) prog.size() >= kMaxProg) return;
        const int tonic = psy::posMod (proc.currentKey().root, 12);
        juce::PopupMenu m;
        std::vector<psy::Chord> pick;
        struct Style { const char* name; float s, c, m; };
        static const Style styles[] = { { "Sicher – passt sofort", 0.15f, 0.05f, 0.05f },
                                        { "Farbig – mit Erweiterungen", 0.35f, 0.85f, 0.3f },
                                        { "Mutig – überraschend", 0.95f, 0.4f, 0.95f } };
        m.addItem (999, juce::String::fromUTF8 ("Pause (Stille, 1 Takt)"));
        for (auto& st : styles)
        {
            m.addSectionHeader (juce::String::fromUTF8 (st.name));
            for (auto& c : nextCandidates (k, st.s, st.c, st.m, 5))
            {
                bool dup = false; for (auto& q : pick) dup = dup || q.sameHarmony (c.chord);
                if (dup) continue;
                pick.push_back (c.chord);
                m.addItem ((int) pick.size(), juce::String::fromUTF8 (psy::chordName (c.chord).c_str()) + "   "
                                                 + juce::String::fromUTF8 (psy::chordideas::roman (c.chord, tonic).c_str()));
            }
        }
        juce::Component::SafePointer<ChordSimpleView> sp (this);
        auto opt = juce::PopupMenu::Options();
        opt = target != nullptr ? opt.withTargetComponent (target) : opt.withMousePosition();
        m.showMenuAsync (opt, [sp, pick, k] (int r)
        {
            if (sp != nullptr && r == 999)
            {
                auto prog = sp->proc.getProgression();
                if ((int) prog.size() >= kMaxProg) return;
                sp->pushUndo();
                psy::Chord p; if (! prog.empty()) p = prog[(size_t) juce::jlimit (0, (int) prog.size() - 1, k)];
                p.rest = true; p.nNotes = 0; p.len = 2; p.locked = true;
                prog.insert (prog.begin() + juce::jlimit (0, (int) prog.size(), k + 1), p);
                sp->proc.setProgression (prog);
                sp->repaint();
                return;
            }
            if (sp == nullptr || r <= 0 || r > (int) pick.size()) return;
            auto prog = sp->proc.getProgression();
            if ((int) prog.size() >= kMaxProg) return;
            sp->pushUndo();
            auto c = pick[(size_t) (r - 1)]; c.len = 0; c.locked = false;
            prog.insert (prog.begin() + juce::jlimit (0, (int) prog.size(), k + 1), c);
            sp->proc.setProgression (prog);
            sp->proc.auditionChords ({ c }, 2.0);
            sp->repaint();
        });
    }

    void showChipMenu (psy::Chord c)
    {
        juce::PopupMenu m;
        m.addItem (1, juce::String::fromUTF8 ("Hinten an die Folge anhängen"));
        m.addItem (2, juce::String::fromUTF8 ("Anhören"));
        juce::Component::SafePointer<ChordSimpleView> sp (this);
        m.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [sp, c] (int r)
        {
            if (sp == nullptr) return;
            if (r == 1) sp->appendChord (c);
            if (r == 2) sp->proc.auditionChords ({ c }, 2.0);
        });
    }

    // Rechtsklick auf einen Akkord der Folge: „Farben“ (Art, Erweiterung, Bass/Umkehrung), Länge, Ersatz, Nachfolger, Kopieren, Löschen
    void showBlockMenu (int k)
    {
        const auto prog = proc.getProgression();
        if (k < 0 || k >= (int) prog.size()) return;
        const auto c = prog[(size_t) k];
        const int tonic = psy::posMod (proc.currentKey().root, 12);
        juce::PopupMenu m, kindM, extM, bassM, lenM, altM, nextM;
        // Art
        struct KindItem { const char* name; int kind; bool minor; };
        static const KindItem kinds[] = { { "Dur", 0, false }, { "Moll", 0, true }, { "vermindert", 1, true }, { juce::CharPointer_UTF8 ("übermäßig").getAddress(), 2, false },
                                          { "sus2", 3, false }, { "sus4", 4, false }, { "Power (Grundton + Quinte)", 5, false }, { "Quarten", 6, false } };
        for (int i = 0; i < 8; ++i) kindM.addItem (100 + i, juce::String::fromUTF8 (kinds[i].name), true, c.kind == kinds[i].kind && (kinds[i].kind != 0 || c.minor == kinds[i].minor));
        static const char* exts[] = { "keine", "7 (kleine Septime)", "add9", "maj7 (große Septime)" };
        for (int i = 0; i < 4; ++i) extM.addItem (200 + i, juce::String::fromUTF8 (exts[i]), true, c.ext == i);
        // Bass / Umkehrung (Bass-Ton des Akkords)
        const auto iv = psy::chordIntervals (c);
        bassM.addItem (300, juce::String::fromUTF8 ("Grundton im Bass"), true, c.bass < 0);
        if (iv.size() > 1) bassM.addItem (301, juce::String::fromUTF8 ("1. Umkehrung (Terz im Bass)"), true, c.bass == psy::posMod (c.root + iv[1], 12));
        if (iv.size() > 2) bassM.addItem (302, juce::String::fromUTF8 ("2. Umkehrung (Quinte im Bass)"), true, c.bass == psy::posMod (c.root + iv[2], 12));
        // Länge
        static const int lenCodes[] = { 5, 1, 6, 2, 7, 3, 4 };
        for (int i = 0; i < 7; ++i)
            lenM.addItem (400 + i, barsText (psy::harmony::lenToBeats (lenCodes[i], 4.0)), true, c.locked && c.len == lenCodes[i]);
        lenM.addSeparator();
        lenM.addItem (410, juce::String::fromUTF8 ("Doppelt so lang"));
        lenM.addItem (411, juce::String::fromUTF8 ("Halb so lang"));
        lenM.addItem (412, juce::String::fromUTF8 ("Automatisch (wie „Akkordlänge“ unten)"), true, ! c.locked || c.len == 0);
        // Ersatz-Akkorde (passend zwischen Nachbarn)
        std::vector<psy::Chord> alts;
        {
            const auto key = proc.currentKey();
            psy::chordscore::Weights w; w.surprise = 0.4f; w.colour = 0.3f; w.courage = 0.3f;
            const int n = (int) prog.size();
            const psy::Chord* pv = n > 1 ? &prog[(size_t) ((k + n - 1) % n)] : nullptr;
            const psy::Chord* nx = n > 1 ? &prog[(size_t) ((k + 1) % n)] : nullptr;
            for (auto& a : psy::chordscore::alternatives (pv, c, nx, scaleMaskNow(), key.root, w, 8)) alts.push_back (a.chord);
        }
        for (size_t i = 0; i < alts.size(); ++i)
            altM.addItem (500 + (int) i, juce::String::fromUTF8 (psy::chordName (alts[i]).c_str()) + "   " + juce::String::fromUTF8 (psy::chordideas::roman (alts[i], tonic).c_str()));
        m.addSectionHeader (juce::String::fromUTF8 (psy::chordName (c).c_str()) + "  ·  " + juce::String::fromUTF8 (psy::chordideas::roman (c, tonic).c_str()));
        m.addItem (1, juce::String::fromUTF8 ("Anhören"));
        m.addSeparator();
        m.addSubMenu (juce::String::fromUTF8 ("Art (Dur, Moll, sus …)"), kindM);
        m.addSubMenu (juce::String::fromUTF8 ("Erweiterung (7, 9, maj7)"), extM);
        m.addSubMenu (juce::String::fromUTF8 ("Umkehrung / Bass-Ton"), bassM);
        m.addSubMenu (juce::String::fromUTF8 ("Länge"), lenM);
        m.addSubMenu (juce::String::fromUTF8 ("Ersetzen durch …"), altM, ! alts.empty());
        juce::PopupMenu plrM;
        plrM.addItem (600, juce::String::fromUTF8 ("P – Dur ↔ Moll (gleicher Grundton)"));
        plrM.addItem (601, juce::String::fromUTF8 ("L – Leittonwechsel"));
        plrM.addItem (602, juce::String::fromUTF8 ("R – Paralleltonart (C ↔ a)"));
        m.addSubMenu (juce::String::fromUTF8 ("Verwandeln (P / L / R)"), plrM);
        if (c.nNotes > 0) m.addItem (5, juce::String::fromUTF8 ("Eigene Töne zurücksetzen (wie Akkord)"));
        m.addItem (2, juce::String::fromUTF8 ("Was passt danach? …"), (int) prog.size() < kMaxProg);
        m.addSeparator();
        m.addItem (700, c.rest ? juce::String::fromUTF8 ("Wieder hörbar machen") : juce::String::fromUTF8 ("Stumm schalten (wird zur Pause)"));
        m.addItem (701, juce::String::fromUTF8 ("Pause danach einfügen"), (int) prog.size() < kMaxProg);
        m.addItem (3, juce::String::fromUTF8 ("Duplizieren"), (int) prog.size() < kMaxProg);
        m.addItem (4, juce::String::fromUTF8 ("Löschen"), prog.size() > 1);
        juce::Component::SafePointer<ChordSimpleView> sp (this);
        m.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [sp, k, alts] (int r)
        {
            if (sp == nullptr || r <= 0) return;
            auto prog = sp->proc.getProgression();
            if (k >= (int) prog.size()) return;
            auto& c = prog[(size_t) k];
            if (r == 1) { sp->proc.auditionChords ({ c }, 2.0); return; }
            if (r == 2) { sp->showSuggestMenu (k, nullptr); return; }
            if (r == 4) { sp->removeChord (k); return; }
            sp->pushUndo();
            if (r == 5) { c.nNotes = 0; }
            if (r == 700) { c.rest = ! c.rest; sp->proc.setProgression (prog); sp->repaint(); return; }
            if (r == 701) { psy::Chord p = c; p.rest = true; p.nNotes = 0; prog.insert (prog.begin() + k + 1, p); sp->proc.setProgression (prog); sp->repaint(); return; }
            if (r >= 600 && r <= 602) { static const char ops[] = { 'P', 'L', 'R' }; auto t = psy::applyPLR (c, ops[r - 600]); t.len = c.len; t.locked = c.locked; c = t; }
            if (r == 3) prog.insert (prog.begin() + k + 1, c);
            else if (r >= 100 && r < 108)
            {
                static const int kk[] = { 0, 0, 1, 2, 3, 4, 5, 6 };
                static const bool mm[] = { false, true, true, false, false, false, false, false };
                c.kind = kk[r - 100]; c.minor = mm[r - 100];
                c.bass = -1; c.nNotes = 0;
            }
            else if (r >= 200 && r < 204) { c.ext = r - 200; c.nNotes = 0; }
            else if (r >= 300 && r < 303)
            {
                const auto iv = psy::chordIntervals (c);
                c.bass = r == 300 || (int) iv.size() <= r - 300 ? -1 : psy::posMod (c.root + iv[(size_t) (r - 300)], 12);
            }
            else if (r >= 400 && r < 407) { static const int lc[] = { 5, 1, 6, 2, 7, 3, 4 }; c.len = lc[r - 400]; c.locked = true; }
            else if (r == 410 || r == 411)
            {
                const auto lens = sp->proc.chordLensForUi (prog);
                const double cur = k < (int) lens.size() ? lens[(size_t) k] : 4.0;
                c.len = codeForBeatsSnap (r == 410 ? cur * 2.0 : cur * 0.5); c.locked = true;
            }
            else if (r == 412) { c.len = 0; c.locked = false; }
            else if (r >= 500 && r - 500 < (int) alts.size())
            {
                auto a = alts[(size_t) (r - 500)]; a.len = c.len; a.locked = c.locked; c = a;
            }
            sp->proc.setProgression (prog);
            sp->proc.auditionChords ({ prog[(size_t) juce::jmin (k, (int) prog.size() - 1)] }, 2.0);
            sp->repaint();
        });
    }

    // ---------------------------------------------------------------- Piano Roll: Töne pro Akkord (eigene Töne oder Voicing)
    static std::vector<std::vector<int>> rollNotesFor (const std::vector<psy::Chord>& prog)
    {
        std::vector<std::vector<int>> out;
        std::vector<int> prev;
        for (auto& c : prog)
        {
            std::vector<int> v;
            if (c.rest) { out.push_back (v); continue; }   // Pause: keine Töne
            if (c.nNotes > 0) { for (int j = 0; j < c.nNotes; ++j) v.push_back (c.notes[(size_t) j]); std::sort (v.begin(), v.end()); prev = v; }
            else
            {
                v = psy::harmony::voiceLead (c, prev, 57);
                prev = v;
                if (c.bass >= 0 && ! v.empty()) { int b = v.front() - 12; b -= psy::posMod (b - c.bass, 12); v.insert (v.begin(), b); }
            }
            out.push_back (v);
        }
        return out;
    }
    int rollNoteAt (juce::Point<int> p) const
    {
        if (rollRowH <= 0.0f || ! rollArea.contains (p)) return -1;
        return rollLo + (int) std::floor ((float) (rollArea.getBottom() - p.y) / rollRowH);
    }
    // eigene Töne für Akkord k setzen (leere Liste = zurück zum normalen Voicing)
    void setOwnNotes (int k, std::vector<int> v)
    {
        auto prog = proc.getProgression();
        if (k < 0 || k >= (int) prog.size()) return;
        std::sort (v.begin(), v.end());
        v.erase (std::unique (v.begin(), v.end()), v.end());
        auto& c = prog[(size_t) k];
        c.nNotes = (int) std::min<size_t> (8, v.size());
        for (int j = 0; j < c.nNotes; ++j) c.notes[(size_t) j] = (int8_t) juce::jlimit (0, 127, v[(size_t) j]);
        proc.setProgression (prog);
        repaint();
    }
    void toggleRestAt (int k)
    {
        auto prog = proc.getProgression();
        if (k < 0 || k >= (int) prog.size()) { if (onInfo) onInfo (juce::String::fromUTF8 ("Erst einen Akkord anklicken, dann STUMM.")); return; }
        pushUndo();
        prog[(size_t) k].rest = ! prog[(size_t) k].rest;
        proc.setProgression (prog);
        repaint();
    }
    bool rollMouseDown (const juce::MouseEvent& e, int k)
    {
        if (roll && k >= 0) { rollSel = k; repaint(); }
        if (! roll || k < 0 || ! rollPen) return false;   // ohne Stift: nur auswählen (und wie gewohnt verschieben/anhören)
        const int note = rollNoteAt (e.getPosition());
        if (note < 0) return false;
        const auto prog = proc.getProgression();
        auto notes = rollNotesFor (prog);
        if (k >= (int) notes.size()) return false;
        auto v = notes[(size_t) k];
        pushUndo();
        const auto it = std::find (v.begin(), v.end(), note);
        if (it != v.end()) { rollDragK = k; rollDragNote = note; rollMoved = false; drag = DragRollNote; return true; }
        if (v.size() >= 8) { if (onInfo) onInfo (juce::String::fromUTF8 ("Höchstens 8 Töne pro Akkord.")); return true; }
        v.push_back (note);
        setOwnNotes (k, v);
        proc.gsAudition ({ { 0.0, 0.6, juce::jlimit (0, 127, note + (proc.baseOctave() - 3) * 12), 0.8f, 0 } });
        return true;
    }
    void rollMouseDrag (const juce::MouseEvent& e)
    {
        const int note = juce::jlimit (rollLo, rollHi, rollNoteAt (e.getPosition().withX (rollArea.getCentreX())));
        if (note == rollDragNote || note < 0) return;
        auto notes = rollNotesFor (proc.getProgression());
        if (rollDragK >= (int) notes.size()) return;
        auto v = notes[(size_t) rollDragK];
        auto it = std::find (v.begin(), v.end(), rollDragNote);
        if (it == v.end() || std::find (v.begin(), v.end(), note) != v.end()) return;
        *it = note;
        rollDragNote = note; rollMoved = true;
        setOwnNotes (rollDragK, v);
    }
    void rollMouseUp()
    {
        if (! rollMoved && rollDragK >= 0)
        {
            auto notes = rollNotesFor (proc.getProgression());
            if (rollDragK < (int) notes.size())
            {
                auto v = notes[(size_t) rollDragK];
                if (v.size() > 1) { v.erase (std::remove (v.begin(), v.end(), rollDragNote), v.end()); setOwnNotes (rollDragK, v); }
            }
        }
        rollDragK = -1; rollDragNote = -1;
    }

    // ---------------------------------------------------------------- Explore-Karte (wie Scaler „Explore“)
    // Kandidaten: alle Dur-/Moll-Akkorde, verminderte und sus4 der Skala, Septakkorde der Stufen.
    // x = Helligkeit (dunkel -> hell), y = Mut (sicher unten -> mutig oben: Töne außerhalb der Skala, Erweiterungen)
    struct ExplorePoint { psy::Chord chord; float x = 0.0f, y = 0.0f; int outside = 0; };
    std::vector<ExplorePoint> explorePoints (int tonic) const
    {
        const int mask = scaleMaskNow();
        std::vector<psy::Chord> cands;
        for (int r = 0; r < 12; ++r) for (bool mi : { false, true }) { psy::Chord c; c.root = r; c.minor = mi; cands.push_back (c); }
        for (auto c : scaleChords())
        {
            if (c.kind != 0) cands.push_back (c);
            auto s4 = c; s4.kind = 4; s4.minor = false; cands.push_back (s4);
            auto e7 = c; e7.ext = c.minor ? 1 : 3; if (c.kind == 0) cands.push_back (e7);   // m7 bzw. maj7 der Stufe
        }
        std::vector<ExplorePoint> pts;
        for (auto& c : cands)
        {
            bool dup = false; for (auto& q : pts) dup = dup || (q.chord.sameHarmony (c));
            if (dup) continue;
            int outside = 0;
            for (int iv : psy::chordIntervals (c)) if (((mask >> psy::posMod (c.root + iv, 12)) & 1) == 0) ++outside;
            ExplorePoint p; p.chord = c; p.outside = outside;
            const float b = psy::chordideas::brightness (c, tonic);
            p.x = juce::jlimit (0.0f, 1.0f, (b + 4.0f) / 8.0f);
            // drei Zonen: sicher (leitereigener Dreiklang), farbig (Erweiterung/sus oder ein fremder Ton), mutig (zwei fremde Töne)
            const bool plain = c.ext == 0 && (c.kind == 0 || c.kind == 1);
            const int zone = outside == 0 ? (plain ? 0 : 1) : outside == 1 ? (plain ? 1 : 2) : 2;
            p.y = ((float) zone + 0.5f) / 3.0f;
            if (outside >= 3) continue;
            pts.push_back (p);
        }
        return pts;
    }
    void paintExplore (juce::Graphics& g, int tonic)
    {
        auto area = exploreArea.reduced (14, 6).withTrimmedBottom (14);
        // Hintergrund: Farbverlauf dunkel -> hell, Zonen sicher / farbig / mutig
        juce::ColourGradient grad (juce::Colour (0xff141d33), (float) area.getX(), 0.0f, juce::Colour (0xff4a3f1c), (float) area.getRight(), 0.0f, false);
        g.setGradientFill (grad); g.fillRoundedRectangle (area.toFloat(), 8.0f);
        static const char* zones[] = { "sicher", "farbig", "mutig" };
        for (int z = 0; z < 3; ++z)
        {
            const float y = (float) area.getBottom() - (float) area.getHeight() * (float) (z + 1) / 3.0f;
            g.setColour (juce::Colours::white.withAlpha (0.06f)); g.drawHorizontalLine ((int) y, (float) area.getX(), (float) area.getRight());
            g.setColour (juce::Colours::white.withAlpha (0.35f)); g.setFont (juce::FontOptions (10.5f));
            g.drawText (zones[z], juce::Rectangle<float> ((float) area.getRight() - 66.0f, y + 2.0f, 60.0f, 14.0f), juce::Justification::centredRight);
        }
        g.setColour (juce::Colours::white.withAlpha (0.45f)); g.setFont (juce::FontOptions (10.5f));
        g.drawText (juce::String::fromUTF8 ("← dunkel"), exploreArea.reduced (16, 0).removeFromBottom (14), juce::Justification::centredLeft);
        g.drawText (juce::String::fromUTF8 ("hell →"), exploreArea.reduced (16, 0).removeFromBottom (14), juce::Justification::centredRight);
        // Punkte: in Zellen sortiert, damit sich nichts überdeckt
        auto pts = explorePoints (tonic);
        exploreRects.clear(); exploreChords.clear();
        const int cols = 12, rows = 3;
        std::vector<std::vector<int>> cell ((size_t) (cols * rows));
        for (int i = 0; i < (int) pts.size(); ++i)
        {
            const int cx = juce::jlimit (0, cols - 1, (int) (pts[(size_t) i].x * cols)), cy = juce::jlimit (0, rows - 1, (int) (pts[(size_t) i].y * rows));
            cell[(size_t) (cy * cols + cx)].push_back (i);
        }
        const float cw = (float) area.getWidth() / (float) cols, ch = (float) area.getHeight() / (float) rows;
        const auto prog = proc.getProgression();
        for (int cy = 0; cy < rows; ++cy)
            for (int cx = 0; cx < cols; ++cx)
            {
                auto& list = cell[(size_t) (cy * cols + cx)];
                const int n = (int) list.size();
                const int pc = n > 3 ? 2 : 1, pr = (n + pc - 1) / std::max (1, pc);   // volle Zellen: zwei Spalten
                for (int k = 0; k < n; ++k)
                {
                    const auto& p = pts[(size_t) list[(size_t) k]];
                    const float bw = std::min ((cw - 4.0f) / (float) pc - 2.0f, 66.0f), bh = std::min (24.0f, (ch - 6.0f) / (float) std::max (1, pr) - 2.0f);
                    const float x = (float) area.getX() + cw * (float) cx + (cw - (bw + 2.0f) * (float) pc) * 0.5f + (float) (k % pc) * (bw + 2.0f);
                    const float y = (float) area.getBottom() - ch * (float) (cy + 1) + 4.0f + (float) (k / pc) * (bh + 2.0f);
                    auto r = juce::Rectangle<float> (x, y, bw, bh);
                    bool inProg = false; for (auto& q : prog) inProg = inProg || q.sameHarmony (p.chord);
                    const auto col = p.outside == 0 ? accent : p.outside == 1 ? juce::Colour (0xffffc857) : juce::Colour (0xffff7a6b);
                    const bool isTonic = p.chord.root == tonic && p.chord.kind == 0 && p.chord.ext == 0 && p.outside == 0;
                    g.setColour (col.withAlpha (inProg ? 0.55f : 0.22f)); g.fillRoundedRectangle (r, 5.0f);
                    g.setColour (col.withAlpha (isTonic ? 1.0f : 0.7f)); g.drawRoundedRectangle (r, 5.0f, isTonic ? 2.0f : 1.0f);
                    g.setColour (juce::Colours::white); g.setFont (juce::FontOptions (juce::jlimit (10.0f, 12.5f, bh - 6.0f), juce::Font::bold));
                    g.drawFittedText (juce::String::fromUTF8 (psy::chordName (p.chord).c_str()), r.toNearestInt(), juce::Justification::centred, 1);
                    exploreRects.push_back (r.toNearestInt());
                    exploreChords.push_back (p.chord);
                }
            }
        g.setColour (juce::Colours::white.withAlpha (0.5f)); g.setFont (juce::FontOptions (10.5f));
        g.drawText (juce::String::fromUTF8 ("grün = in deiner Skala · gelb = ein fremder Ton (geborgt) · rot = zwei fremde Töne · dicker Rand = Tonika · hell gefüllt = schon in deiner Folge"),
                    exploreArea.reduced (90, 0).removeFromBottom (14), juce::Justification::centred);
    }

    void setTab (int t)
    {
        tab = juce::jlimit (0, 2, t);
        proc.apvts.state.setProperty ("chordTab", tab, nullptr);
        resized(); repaint();
    }

    // ---------------------------------------------------------------- Abschnitte A–D und Arrangement
    juce::String secKey (int i) const { return "progVar" + juce::String (i); }
    void switchSection (int i)
    {
        if (i == section) { refreshSecButtons(); return; }
        proc.apvts.state.setProperty (secKey (section), proc.progressionString(), nullptr);   // aktuelle Folge bleibt in ihrem Abschnitt
        const auto stored = proc.apvts.state.getProperty (secKey (i)).toString();
        section = i;
        proc.apvts.state.setProperty ("chordSection", section, nullptr);
        if (stored.isNotEmpty()) { undo.clear(); redo.clear(); proc.setProgression (FractalKeysProcessor::progressionFromString (stored)); }
        else if (onInfo) onInfo (juce::String::fromUTF8 ("Abschnitt ") + juce::String::charToString ((juce::juce_wchar) ('A' + i))
                                 + juce::String::fromUTF8 (" ist neu – er startet mit einer Kopie. Verändere sie (Rechtsklick, Ideen, ②)."));
        proc.apvts.state.setProperty (secKey (i), proc.progressionString(), nullptr);
        refreshSecButtons();
        repaint();
    }
    void refreshSecButtons()
    {
        for (int i = 0; i < 4; ++i)
        {
            secBtn[(size_t) i].setToggleState (i == section, juce::dontSendNotification);
            const bool used = i == section || proc.apvts.state.getProperty (secKey (i)).toString().isNotEmpty();
            secBtn[(size_t) i].setAlpha (used ? 1.0f : 0.55f);
        }
    }
    juce::StringArray arrangement() const
    {
        juce::StringArray a; a.addTokens (proc.apvts.state.getProperty ("chordArr").toString(), " ", "");
        a.removeEmptyStrings(); return a;
    }
    void setArrangement (const juce::StringArray& a)
    {
        proc.apvts.state.setProperty ("chordArr", a.joinIntoString (" "), nullptr);
        layoutArrangement(); repaint();
    }
    void layoutArrangement()
    {
        arrRects.clear();
        auto r = arrRow;
        // aktive Spielweise (nur Seite FOLGE): rechts in der Arrangement-Zeile, Klick = Seite SPIELEN
        motionInfoBtn.setVisible (page == 0);
        motionInfoBtn.setBounds (r.removeFromRight (std::min (260, r.getWidth() / 3)));
        updateMotionInfo();
        r.removeFromRight (6);
        r.removeFromLeft (92);
        for (int i = 0; i < arrangement().size(); ++i) { arrRects.push_back (r.removeFromLeft (24).reduced (1, 1)); r.removeFromLeft (2); }
        arrAdd.setBounds (r.removeFromLeft (26).reduced (1, 1));
        arrHintRect = r.withTrimmedLeft (10);
    }
    void paintArrangement (juce::Graphics& g)
    {
        g.setColour (Design::C::text.withAlpha (0.6f)); g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText (juce::String::fromUTF8 ("ARRANGEMENT"), arrRow.withWidth (90), juce::Justification::centredLeft);
        const auto a = arrangement();
        for (int i = 0; i < (int) arrRects.size() && i < a.size(); ++i)
        {
            const bool cur = a[i] == juce::String::charToString ((juce::juce_wchar) ('A' + section));
            g.setColour (juce::Colour (0xffffc857).withAlpha (cur ? 0.6f : 0.25f)); g.fillRoundedRectangle (arrRects[(size_t) i].toFloat(), 4.0f);
            g.setColour (juce::Colours::white); g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
            g.drawText (a[i], arrRects[(size_t) i], juce::Justification::centred);
        }
        g.setColour (Design::C::text.withAlpha (0.5f)); g.setFont (juce::FontOptions (10.5f));
        g.drawFittedText (a.size() >= 2 ? juce::String::fromUTF8 ("MIDI-Clip = ganzes Arrangement · Klick auf ein Feld = nächster Abschnitt, Rechtsklick = weg")
                                        : juce::String::fromUTF8 ("+ = Abschnitt anhängen (z. B. A A B A) – Rand ziehen = Länge · Rechtsklick auf Akkord = Farben, Ersatz, Töne"),
                          arrHintRect, juce::Justification::centredLeft, 1);
    }
    // ganze Arrangement-Folge (aktueller Abschnitt frisch, die anderen aus ihren Speichern), max. 16 Akkorde
    std::vector<psy::Chord> arrangementProgression (bool& cut) const
    {
        std::vector<psy::Chord> out;
        cut = false;
        for (auto& l : arrangement())
        {
            const int i = juce::jlimit (0, 3, (int) (l[0] - 'A'));
            const auto part = i == section ? proc.getProgression()
                                           : FractalKeysProcessor::progressionFromString (proc.apvts.state.getProperty (secKey (i)).toString());
            for (auto& c : part) { if ((int) out.size() >= kMaxArr) { cut = true; break; } out.push_back (c); }
        }
        return out;
    }
    juce::File writeClip()
    {
        if (arrangement().size() < 2) return proc.writeMidiFile();
        bool cut = false;
        const auto full = arrangementProgression (cut);
        if (full.empty()) return proc.writeMidiFile();
        const auto keep = proc.getProgression();
        proc.setProgressionRt (full);
        const auto f = proc.writeMidiFile();
        proc.setProgressionRt (keep);
        if (cut && onInfo) onInfo (juce::String::fromUTF8 ("Arrangement hat mehr als 64 Akkorde – der Clip enthält die ersten 64."));
        return f;
    }

    // ---------------------------------------------------------------- Bibliothek-Menü (frühere Experten-Funktionen)
    void showLibraryMenu()
    {
        juce::PopupMenu m;
        m.addItem (1, juce::String::fromUTF8 ("Bibliothek öffnen (fertige Folgen) …"));
        m.addItem (2, juce::String::fromUTF8 ("Meine Favoriten …"));
        m.addItem (3, juce::String::fromUTF8 ("Aktuelle Folge als Favorit speichern"));
        m.addSeparator();
        m.addItem (4, juce::String::fromUTF8 ("Folge nach Stimmung …"));
        m.addItem (5, juce::String::fromUTF8 ("Variationen der Folge …"));
        m.addItem (6, juce::String::fromUTF8 ("Ganze Folge verwandeln (auch halbe/doppelte Geschwindigkeit) …"));
        juce::Component::SafePointer<ChordSimpleView> sp (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&libMoreBtn), [sp] (int r)
        {
            if (sp == nullptr || r <= 0) return;
            static const int map[] = { -1, 0, 1, 2, 3, 4, 5 };
            sp->pushUndo();
            if (sp->onMenu) sp->onMenu (map[r], &sp->libBtn);
            sp->repaint();
        });
    }

    // ---------------------------------------------------------------- Rhythmus-Fenster
    void openRhythmBrowser()
    {
        rhythmBrowser = std::make_unique<ChordRhythmBrowser>();
        auto& b = *rhythmBrowser;
        for (auto& gr : rhythmGroups()) b.groups.push_back ({ juce::String::fromUTF8 (gr.name), gr.items });
        b.current = proc.param ("progRhythm");
        for (int i = 0; i < (int) b.groups.size(); ++i)
            for (int it : b.groups[(size_t) i].items) if (it == b.current) b.group = i;
        b.nameOf = [this] (int r) { return rhythmName (r); };
        b.onPick = [this] (int r) { setP ("progRhythm", (float) r); repaint(); };
        b.onAudition = [this] (int r) { auditionRhythm (r); };
        juce::Component::SafePointer<ChordSimpleView> self (this);
        b.onClose = [self] { juce::MessageManager::callAsync ([self] { if (self != nullptr) { self->rhythmBrowser.reset(); self->repaint(); } }); };
        addAndMakeVisible (b);
        b.setBounds (getLocalBounds());
    }
    // Vorhören: die ersten Akkorde deiner Folge (bis 2 Takte) mit diesem Rhythmus
    void auditionRhythm (int r)
    {
        auto prog = proc.getProgression();
        if (prog.empty()) { psy::Chord t; t.root = psy::posMod (proc.currentKey().root, 12); prog.push_back (t); }
        if (prog.size() > 2) prog.resize (2);
        const auto vs = proc.voicingsFor (prog);
        std::vector<psy::stargeo::Note> notes;
        for (size_t k = 0; k < vs.size(); ++k)
        {
            const double t0 = 4.0 * (double) k;
            if (r == psy::harmony::Pad || r == psy::harmony::ArpRhythm)
            {
                for (size_t j = 0; j < vs[k].size(); ++j) notes.push_back ({ t0, 3.8, vs[k][j], j == 0 ? 0.85f : 0.7f, 0 });
                continue;
            }
            for (auto& h : psy::harmony::hits (r, 4.0, (int) vs[k].size() - 1, (uint32_t) k + 1u))
            {
                if (h.voice < 0) { for (int n : vs[k]) notes.push_back ({ t0 + h.start, h.len, n, 0.8f * h.vel, 0 }); }
                else if (h.voice + 1 < (int) vs[k].size()) notes.push_back ({ t0 + h.start, h.len, vs[k][(size_t) h.voice + 1], 0.8f * h.vel, 0 });
            }
        }
        proc.gsAudition (notes);
    }

    // ---------------------------------------------------------------- Motions
    static juce::String favKey (int c, int i) { return juce::String (c) + ":" + juce::String (i); }
    juce::StringArray motionFavs() const
    {
        juce::StringArray a; a.addTokens (proc.apvts.state.getProperty ("motionFavs").toString(), " ", "");
        a.removeEmptyStrings(); return a;
    }
    void applyMotionValues (const motions::Motion& m)
    {
        setP ("progRhythm", (float) m.rhythm);
        setP ("progRhyVar", m.rhyVar);
        setP ("progStrum", m.strum);
        setP ("progStrumDir", (float) m.strumDir);
        setP ("progMelody", (float) m.melody);
        if (m.melody > 0) setP ("progMelMode", (float) m.melMode);
        setP ("progTrans", (float) m.trans);
        if (m.pedal >= 0) setP ("progPedal", (float) m.pedal);
        if (m.voicing >= 0) setP ("progVoicing", (float) m.voicing);
        setP ("progChaos", m.chaos);
        motionOnBtn.setToggleState (true, juce::dontSendNotification);
        motionOnBtn.setButtonText (juce::String::fromUTF8 ("MOTION AN"));
    }
    // ---------------------------------------------------------------- Frage & Antwort
    // Loop-Länge in Takten: aus dem Cycle der DAW, sonst 8 Takte
    int loopBars() const
    {
        const double lb = proc.hostLoopBeats.load (std::memory_order_relaxed);
        return lb > 0.0 ? juce::jlimit (2, 32, (int) std::lround (lb / 4.0)) : 8;
    }
    bool callRespActive() const { return (bool) proc.apvts.state.getProperty ("motionCallResp", false); }
    // verteilt wenige Akkorde als Stabs über den Loop, dazwischen Pausen. Material = deine Folge (ohne Pausen);
    // fehlen Akkorde, kommen passende „sichere“ Nachfolger dazu, damit die Akkorde einander antworten.
    void buildCallResponse (bool reroll, bool undoStep = true)
    {
        auto cur = proc.getProgression();
        const auto curStr = FractalKeysProcessor::progressionToString (cur);
        // Material: das Original vor dem ersten Verteilen (damit Würfeln/Dichte nicht das eigene Ergebnis weiterverarbeiten)
        std::vector<psy::Chord> src;
        if (curStr == proc.apvts.state.getProperty ("crOut").toString())
            src = FractalKeysProcessor::progressionFromString (proc.apvts.state.getProperty ("crSource").toString());
        if (src.empty())
        {
            for (auto c : cur) if (! c.rest) { c.len = 0; c.locked = false; src.push_back (c); }
            proc.apvts.state.setProperty ("crSource", FractalKeysProcessor::progressionToString (src), nullptr);
        }
        if (src.empty()) { psy::Chord t; t.root = psy::posMod (proc.currentKey().root, 12); src.push_back (t); }
        const int bars = loopBars();
        const float dens = (float) (double) proc.apvts.state.getProperty ("crDens", 0.35);
        const int stabs = juce::jlimit (2, std::max (2, bars / 2 + (bars > 2 ? 1 : 0)), 2 + (int) std::lround (dens * 4.0));
        uint32_t seed = (uint32_t) (int) proc.apvts.state.getProperty ("crSeed", 1);
        if (reroll) { seed = (uint32_t) juce::Random::getSystemRandom().nextInt (1 << 30) + 1u; proc.apvts.state.setProperty ("crSeed", (int) seed, nullptr); }
        std::mt19937 rng (seed);
        // Positionen: Takt 1 immer (Frage), die anderen zufällig, bevorzugt auf geraden Takten (Antwort klingt „auf Zeit“)
        std::vector<int> pos { 0 };
        std::vector<int> pool;
        for (int b = 1; b < bars; ++b) { pool.push_back (b); if (b % 2 == 0) pool.push_back (b); if (b % 4 == 0) pool.push_back (b); }
        while ((int) pos.size() < stabs && ! pool.empty())
        {
            const int b = pool[(size_t) (rng() % pool.size())];
            pool.erase (std::remove (pool.begin(), pool.end(), b), pool.end());
            pos.push_back (b);
        }
        std::sort (pos.begin(), pos.end());
        // Akkorde: erst die eigenen, dann passende Nachfolger
        std::vector<psy::Chord> chords;
        for (size_t j = 0; j < pos.size(); ++j)
        {
            if (j < src.size()) { chords.push_back (src[j]); continue; }
            psy::Chord next = src[j % src.size()];
            const auto cands = nextCandidatesFor (chords, (int) chords.size() - 1, 0.15f, 0.25f, 0.1f, 4);   // nach dem bisher Gesetzten
            if (! cands.empty()) next = cands[(size_t) (rng() % cands.size())].chord;
            next.len = 0; next.locked = false;
            chords.push_back (next);
        }
        // Folge bauen: Stab = 1 Takt, Rest = Pausen (4/2/1 Takte)
        std::vector<psy::Chord> out;
        auto addRest = [&] (int nBars, const psy::Chord& like)
        {
            while (nBars > 0)
            {
                psy::Chord r = like; r.rest = true; r.nNotes = 0; r.locked = true;
                const int take = nBars >= 4 ? 4 : nBars >= 2 ? 2 : 1;
                r.len = take == 4 ? 4 : take == 2 ? 3 : 2;   // Längen-Code: 4 = 4 Takte, 3 = 2 Takte, 2 = 1 Takt
                out.push_back (r);
                nBars -= take;
            }
        };
        for (size_t j = 0; j < pos.size(); ++j)
        {
            auto c = chords[j]; c.rest = false; c.len = 2; c.locked = true;
            out.push_back (c);
            const int nextBar = j + 1 < pos.size() ? pos[j + 1] : bars;
            addRest (nextBar - pos[j] - 1, c);
        }
        if ((int) out.size() > kMaxProg) out.resize ((size_t) kMaxProg);
        if (undoStep) pushUndo();
        proc.setProgression (out);
        proc.apvts.state.setProperty ("crOut", FractalKeysProcessor::progressionToString (out), nullptr);
        if (onInfo) onInfo (juce::String::fromUTF8 ("Frage & Antwort: ") + juce::String ((int) pos.size()) + juce::String::fromUTF8 (" Akkorde über ")
                            + juce::String (bars) + juce::String::fromUTF8 (" Takte verteilt")
                            + (proc.hostLoopBeats.load() > 0.0 ? juce::String::fromUTF8 (" (Loop aus der DAW)") : juce::String::fromUTF8 (" (kein Loop aktiv – 8 Takte)")));
        repaint();
    }
    void applyMotion (int c, int i)
    {
        const auto& cats = motions::catalog();
        if (c < 0 || c >= (int) cats.size() || i < 0 || i >= (int) cats[(size_t) c].items.size()) return;
        const auto& m = cats[(size_t) c].items[(size_t) i];
        pushUndo();
        applyMotionValues (m);
        proc.apvts.state.setProperty ("motionCallResp", m.callResp, nullptr);
        if (m.callResp) buildCallResponse (false, false);
        proc.apvts.state.setProperty ("motionCat", c, nullptr);
        proc.apvts.state.setProperty ("motionItem", i, nullptr);
        proc.apvts.state.setProperty ("motionName", juce::String::fromUTF8 (m.name), nullptr);
        motionBrowser.curCat = c; motionBrowser.curItem = i; motionBrowser.repaint();
        resized(); repaint();
    }
    void setMotionOn (bool on)
    {
        if (on)
        {
            const int c = (int) proc.apvts.state.getProperty ("motionCat", 0), i = (int) proc.apvts.state.getProperty ("motionItem", 0);
            applyMotion (juce::jmax (0, c), juce::jmax (0, i));
            return;
        }
        setP ("progRhythm", (float) psy::harmony::Pad); setP ("progMelody", 0.0f); setP ("progTrans", 0.0f); setP ("progStrum", 0.0f);
        proc.apvts.state.setProperty ("motionCallResp", false, nullptr);
        motionOnBtn.setButtonText (juce::String::fromUTF8 ("MOTION AUS"));
        resized(); repaint();
    }
    void stepMotion (int dir)
    {
        const auto& cats = motions::catalog();
        int c = juce::jlimit (0, (int) cats.size() - 1, motionBrowser.curCat >= 0 ? motionBrowser.curCat : juce::jmax (0, motionBrowser.cat));
        int i = motionBrowser.curItem + dir;
        if (i < 0) { c = psy::posMod (c - 1, (int) cats.size()); i = (int) cats[(size_t) c].items.size() - 1; }
        else if (i >= (int) cats[(size_t) c].items.size()) { c = (c + 1) % (int) cats.size(); i = 0; }
        motionBrowser.cat = c;
        applyMotion (c, i);
    }
    // 🎲 Zufall: Motion aus dem ganzen Katalog (oder nur der gewählten Kategorie), dazu kleine Variationen
    void rollMotion (bool audition = true, bool allowCallResp = true)
    {
        const auto& cats = motions::catalog();
        auto& rnd = juce::Random::getSystemRandom();
        int c = motionScopeBtn.getToggleState() && motionBrowser.cat >= 0 ? motionBrowser.cat : rnd.nextInt ((int) cats.size());
        c = juce::jlimit (0, (int) cats.size() - 1, c);
        int i = rnd.nextInt ((int) cats[(size_t) c].items.size());
        for (int guard = 0; ! allowCallResp && guard < 50 && (cats[(size_t) c].items[(size_t) i].callResp || cats[(size_t) c].items[(size_t) i].rhythm == psy::harmony::ArpRhythm); ++guard)
        {
            c = rnd.nextInt ((int) cats.size());
            i = rnd.nextInt ((int) cats[(size_t) c].items.size());
        }
        auto m = cats[(size_t) c].items[(size_t) i];
        if (m.rhythm != psy::harmony::ArpRhythm)
        {
            m.rhyVar = juce::jlimit (0.0f, 0.7f, m.rhyVar + rnd.nextFloat() * 0.4f);
            m.chaos = rnd.nextFloat() * 0.2f;
            if (m.trans == 0 && rnd.nextFloat() < 0.3f) m.trans = 1 + rnd.nextInt (6);
            if (m.strum > 0.0f) m.strum = juce::jlimit (0.1f, 0.8f, m.strum + (rnd.nextFloat() - 0.5f) * 0.3f);
            if (m.voicing < 0 && rnd.nextFloat() < 0.25f) m.voicing = rnd.nextInt (6);
        }
        pushUndo();
        applyMotionValues (m);
        proc.apvts.state.setProperty ("motionCallResp", m.callResp, nullptr);
        if (m.callResp) buildCallResponse (true, false);
        motionBrowser.cat = c; motionBrowser.curCat = c; motionBrowser.curItem = i;
        proc.apvts.state.setProperty ("motionCat", c, nullptr);
        proc.apvts.state.setProperty ("motionItem", i, nullptr);
        proc.apvts.state.setProperty ("motionName", juce::String::fromUTF8 ("🎲 ") + juce::String::fromUTF8 (m.name) + juce::String::fromUTF8 (" (variiert)"), nullptr);
        if (audition) auditionMotionValues (m);
        motionBrowser.repaint(); resized(); repaint();
    }
    void auditionMotion (int c, int i)
    {
        const auto& cats = motions::catalog();
        if (c < 0 || c >= (int) cats.size() || i < 0 || i >= (int) cats[(size_t) c].items.size()) return;
        auditionMotionValues (cats[(size_t) c].items[(size_t) i]);
    }
    // Vorhören einer Motion mit deiner Folge (erste zwei Akkorde, je 1 Takt): Rhythmus wie live und – bei Melodie-Motions –
    // die echte Melodie aus den Akkorden (gleicher Melodie-Algorithmus wie live)
    void auditionMotionValues (const motions::Motion& m)
    {
        auto prog = proc.getProgression();
        prog.erase (std::remove_if (prog.begin(), prog.end(), [] (const psy::Chord& x) { return x.isRest(); }), prog.end());
        if (prog.empty()) { psy::Chord t; t.root = psy::posMod (proc.currentKey().root, 12); prog.push_back (t); }
        if (prog.size() > 2) prog.resize (2);
        const auto vs = proc.voicingsFor (prog);
        const bool melInstead = m.melody > 0 && m.melMode == 1;
        std::vector<psy::stargeo::Note> notes;
        int prev = -1;
        for (size_t k = 0; k < vs.size(); ++k)
        {
            const double t0 = 4.0 * (double) k;
            std::vector<int> upper (vs[k].begin() + (vs[k].size() > 1 ? 1 : 0), vs[k].end());
            if (! melInstead)
            {
                if (m.rhythm == psy::harmony::Pad || m.rhythm == psy::harmony::ArpRhythm)
                    for (size_t j = 0; j < vs[k].size(); ++j) notes.push_back ({ t0, 3.8, vs[k][j], j == 0 ? 0.85f : 0.7f, 0 });
                else
                    for (auto& h : psy::harmony::hits (m.rhythm, 4.0, (int) upper.size(), (uint32_t) k + 1u))
                    {
                        if (h.voice < 0) { for (int nn : vs[k]) notes.push_back ({ t0 + h.start, h.len, nn, 0.8f * h.vel, 0 }); }
                        else if (h.voice < (int) upper.size()) notes.push_back ({ t0 + h.start, h.len, upper[(size_t) h.voice], 0.8f * h.vel, 0 });
                    }
            }
            if (m.melody > 0)
            {
                const int rate = m.melody;   // 1 = 8tel, 2 = 16tel
                for (int s16 = 0; s16 < 16; s16 += (rate == 1 ? 2 : 1))
                {
                    const int gs = (int) k * 16 + s16;
                    const int step = rate == 1 ? gs / 2 : gs;
                    const int mn = psy::chordplus::melodyNote (upper.empty() ? vs[k] : upper, psy::posMod (prog[k].root, 12), prev, 0, proc.currentKey(), step, 0, m.chaos, {});
                    if (mn < 0) continue;
                    prev = mn;
                    notes.push_back ({ t0 + s16 * 0.25, rate == 1 ? 0.45 : 0.22, mn, step % 2 == 0 ? 0.9f : 0.72f, 0 });
                }
            }
        }
        proc.gsAudition (notes);
    }
    // 🎲 ALLES: neue Folge (Ideen), Länge, Spielweise (Motion) und Voicing auf einmal – ein Schritt zurück mit ↶
    void rollEverything()
    {
        auto& rnd = juce::Random::getSystemRandom();
        pushUndo();
        suppressUndo = true;
        proc.cGenerate();
        proc.cSelect (rnd.nextInt (4), false);
        proc.cApply();
        static const int lenPick[] = { 0, 1, 1, 1, 2, 2, 3 };   // meist 1–2 Takte
        setLength (lenPick[rnd.nextInt (7)]);
        rollMotion (false, false);
        setP ("progVoicing", (float) rnd.nextInt (6));
        suppressUndo = false;
        updating = true; readBack(); updating = false;
        proc.auditionChords (proc.getProgression(), proc.getProgression().size() > 4 ? 2.0 : 4.0);
        if (onInfo) onInfo (juce::String::fromUTF8 ("Alles gewürfelt: Folge, Länge, Spielweise und Voicing – ↶ holt den vorigen Stand zurück."));
        resized(); repaint();
    }
    // Seite FOLGE: aktive Spielweise anzeigen
    void updateMotionInfo()
    {
        auto name = proc.apvts.state.getProperty ("motionName").toString();
        if (name.isEmpty()) name = rhythmName (proc.param ("progRhythm"));
        const bool off = proc.param ("progRhythm") == psy::harmony::Pad && proc.param ("progMelody") == 0;
        const auto t = juce::String::fromUTF8 ("▶ Spielweise: ") + (off ? juce::String::fromUTF8 ("gehalten") : name);
        if (motionInfoBtn.getButtonText() != t) motionInfoBtn.setButtonText (t);
    }
    // ein Klick = sofort zur Seite SPIELEN
    void gotoPage (int p) { page = p; proc.apvts.state.setProperty ("chordPg", page, nullptr); resized(); repaint(); }
    // Würfel neben „Was passt als Nächstes?“: meist sicher/farbig, selten mutig – hängt hinten an
    void rollNext()
    {
        auto prog = proc.getProgression();
        if ((int) prog.size() >= kMaxProg) return;
        auto& rnd = juce::Random::getSystemRandom();
        const float r = rnd.nextFloat();
        const auto cands = r < 0.45f ? nextCandidates ((int) prog.size() - 1, 0.15f, 0.05f, 0.05f, 5)
                         : r < 0.9f  ? nextCandidates ((int) prog.size() - 1, 0.35f, 0.85f, 0.3f, 5)
                                     : nextCandidates ((int) prog.size() - 1, 0.95f, 0.4f, 0.95f, 5);
        if (cands.empty()) return;
        pushUndo();
        auto ch = cands[(size_t) rnd.nextInt ((int) cands.size())].chord; ch.len = 0; ch.locked = false;
        prog.push_back (ch);
        proc.setProgression (prog);
        proc.auditionChords ({ ch }, 2.0);
        repaint();
    }
    // 18.12.: Tonnetz-Würfel (Kern: core/Tonnetz.h). Start = letzter Akkord der Folge (leere Folge: Tonika, die zuerst dazukommt).
    int tonnetzSteps() const { return juce::jlimit (1, 4, (int) proc.apvts.state.getProperty ("tonnetzSteps", 1)); }
    void refreshTonnetzSteps() { tonnetzStepsBtn.setButtonText (juce::String::fromUTF8 ("×") + juce::String (tonnetzSteps())); }
    void rollTonnetz()
    {
        auto prog = proc.getProgression();
        psy::Chord from;
        bool have = false;
        for (int i = (int) prog.size() - 1; i >= 0 && ! have; --i)
            if (! prog[(size_t) i].isRest()) { from = prog[(size_t) i]; have = true; }
        const bool addTonic = ! have;
        if (addTonic) { from = psy::harmony::diatonic (proc.currentKey(), 0); from.len = 0; from.locked = false; }
        if ((int) prog.size() + (addTonic ? 2 : 1) > kMaxProg) return;
        const int steps = tonnetzSteps();
        const auto start = psy::tonnetz::triadOf (from);
        psy::tonnetz::Result res;
        for (int attempt = 0; attempt < 6; ++attempt)   // nicht denselben Akkord wie der Start (z. B. Am7 -> Am)
        {
            res = psy::tonnetz::walk (from, steps, (uint32_t) juce::Random::getSystemRandom().nextInt());
            if (! res.chord.sameHarmony (from)) break;
        }
        pushUndo();
        if (addTonic) prog.push_back (from);
        prog.push_back (res.chord);
        proc.setProgression (prog);
        proc.auditionChords ({ res.chord }, 2.0);
        if (onInfo)
        {
            static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
            auto txt = juce::String::fromUTF8 ("Tonnetz: ") + juce::String::fromUTF8 (psy::chordName (from).c_str()) + juce::String::fromUTF8 (" → ")
                       + juce::String::fromUTF8 (psy::chordName (res.chord).c_str());
            const int common = psy::tonnetz::commonTones (start, res.chord);
            const auto mv = psy::tonnetz::movedTone (start, res.chord);
            if (common == 2 && mv[0] >= 0 && mv[1] >= 0)
                txt << juce::String::fromUTF8 (" · ein Ton wandert (") << names[mv[0]] << juce::String::fromUTF8 (" → ") << names[mv[1]] << juce::String::fromUTF8 ("), zwei bleiben liegen.");
            else
                txt << juce::String::fromUTF8 (" · ") << (int) res.path.size() << juce::String::fromUTF8 (" Schritte, ") << common << juce::String::fromUTF8 (common == 1 ? " Ton bleibt liegen." : " Töne bleiben liegen.");
            onInfo (txt);
        }
        repaint();
    }
    void paintMotionName (juce::Graphics& g)
    {
        if (crDens.isVisible())
        {
            g.setColour (Design::C::text.withAlpha (0.6f)); g.setFont (juce::FontOptions (11.0f));
            g.drawText (juce::String::fromUTF8 ("Dichte"), crDensLabel.withTrimmedBottom (crDensLabel.getHeight() / 2), juce::Justification::bottomRight);
            g.setColour (accent.withAlpha (0.8f)); g.setFont (juce::FontOptions (10.0f));
            g.drawText (juce::String (loopBars()) + juce::String::fromUTF8 (" Takte"), crDensLabel.withTrimmedTop (crDensLabel.getHeight() / 2), juce::Justification::topRight);
        }
        auto box = motionNameRect.toFloat();
        g.setColour (Design::C::text.withAlpha (0.06f)); g.fillRoundedRectangle (box, 5.0f);
        g.setColour (accent.withAlpha (0.4f)); g.drawRoundedRectangle (box.reduced (0.5f), 5.0f, 1.0f);
        auto in = motionNameRect.reduced (8, 2);
        const bool on = motionOnBtn.getToggleState();
        auto name = proc.apvts.state.getProperty ("motionName").toString();
        if (name.isEmpty()) name = rhythmName (proc.param ("progRhythm"));
        g.setColour (on ? Design::C::text : Design::C::text.withAlpha (0.5f)); g.setFont (juce::FontOptions (12.5f, juce::Font::bold));
        g.drawFittedText (on ? name : juce::String::fromUTF8 ("Motion aus – Akkorde gehalten"), in.removeFromLeft (in.getWidth() / 2), juce::Justification::centredLeft, 1);
        motions::Motion cur { "", proc.param ("progRhythm"), 0.0f, 0.0f, 0, proc.param ("progMelody"), proc.param ("progMelMode"), proc.param ("progTrans"), proc.param ("progPedal") };
        if (on) MotionBrowser::paintMotion (g, cur, in.reduced (4, 4).toFloat(), accent);
    }

    // ---------------------------------------------------------------- Hilfen
    juce::Rectangle<int> starRect (int i) const { return cardRect[(size_t) i].withTrimmedLeft (cardRect[(size_t) i].getWidth() - 30).removeFromTop (26); }

    static bool sameAsProg (const std::vector<psy::Chord>& a, const std::vector<psy::Chord>& b)
    {
        if (a.size() != b.size()) return false;
        for (size_t i = 0; i < a.size(); ++i) if (! a[i].sameHarmony (b[i]) || a[i].bass != b[i].bass) return false;
        return true;
    }

    bool anySounding() const
    {
        for (auto& w : proc.uiNotes) if (w.load (std::memory_order_relaxed) != 0) return true;
        return false;
    }
    void listenIfQuiet()
    {
        // spielt gerade nichts (keine Taste gehalten), die neue Folge einmal anhören
        if (anySounding()) return;
        const auto prog = proc.getProgression();
        proc.auditionChords (prog, prog.size() > 4 ? 2.0 : 4.0);
    }
    void pushUndoQuiet()   // für Änderungen, die schon passiert sind (Quintenkreis): Stand vor dem Klick
    {
        undo.push_back (snapshot (prevSnapshot));
        if (undo.size() > 50) undo.erase (undo.begin());
        redo.clear();
    }
    void pushUndo()
    {
        if (suppressUndo) return;
        undo.push_back (snapshot (proc.getProgression()));
        if (undo.size() > 50) undo.erase (undo.begin());
        redo.clear();
    }
    void stepHistory (std::vector<Hist>& from, std::vector<Hist>& to)
    {
        if (from.empty()) return;
        to.push_back (snapshot (proc.getProgression()));
        restore (from.back()); from.pop_back();
        repaint();
    }

    void setP (const char* id, float plainValue)
    {
        if (auto* prm = proc.apvts.getParameter (id)) prm->setValueNotifyingHost (prm->convertTo0to1 (plainValue));
    }
    // Akkordlänge: ½/1/2/4 Takte -> Knob-Stufe; „Pro Akkord“ wird zu „Fest“, damit die Länge wirklich für alle gilt.
    // Eigene Längen aus DEINE FOLGE werden dabei zurückgesetzt (sonst würde die Auswahl scheinbar nichts tun).
    void setLength (int item)
    {
        static const int steps[] = { 3, 5, 7, 9 };
        const int st = steps[juce::jlimit (0, 3, item)];
        if (auto* prm = proc.apvts.getParameter ("progLenK")) prm->setValueNotifyingHost (psy::chordplus::stepToKnob (st));
        if (proc.param ("progLenMode") == 0) setP ("progLenMode", 1.0f);
        auto prog = proc.getProgression();
        bool any = false;
        for (auto& c : prog) if (c.locked && c.len != 0) { any = true; c.locked = false; c.len = 0; }
        if (any) { pushUndo(); proc.setProgression (prog); }
        setVariation ((float) varKnob.getValue());
    }
    // Abwechslung: 0 = alle gleich lang (Fest), sonst Zufall zwischen halber und doppelter Länge
    void setVariation (float v)
    {
        const int st = psy::chordplus::knobToStep (proc.value ("progLenK"));
        if (v < 0.02f) { setP ("progLenMode", 1.0f); return; }
        setP ("progLenMode", 2.0f);
        setP ("progLenRand", v);
        setP ("progLenMin", (float) juce::jmax (0, st - 2));
        setP ("progLenMax", (float) juce::jmin (psy::chordplus::numLenSteps - 1, st + 2));
        setP ("progLenVary", 1.0f);
    }
    void setChange (int item)
    {
        if (item <= 0) setP ("progAuto", 0.0f);
        else if (item == 4) setP ("progAuto", 2.0f);
        else { setP ("progAuto", 1.0f); setP ("progAutoBars", (float) (item - 1)); }
    }
    // Anzeige aus den echten Parametern (auch wenn in der Experten-Ansicht geändert)
    void readBack()
    {
        updating = true;
        const int st = psy::chordplus::knobToStep (proc.value ("progLenK"));
        lenBox.setSelectedItemIndex (st <= 3 ? 0 : st <= 5 ? 1 : st <= 7 ? 2 : 3, juce::dontSendNotification);
        varKnob.setValue (proc.param ("progLenMode") == 2 ? proc.value ("progLenRand") : 0.0, juce::dontSendNotification);
        const int au = proc.param ("progAuto");
        changeBox.setSelectedItemIndex (au == 0 ? 0 : au == 2 ? 4 : 1 + juce::jlimit (0, 2, proc.param ("progAutoBars")), juce::dontSendNotification);
        undoBtn.setEnabled (! undo.empty()); redoBtn.setEnabled (! redo.empty());
        updating = false;
    }

    void timerCallback() override
    {
        readBack();
        if (tab == 2) wheel.tick();
        {
            const bool smart = proc.param ("progVoicing") == psy::chordplus::VSmart;
            if (smart != lastSmart) { lastSmart = smart; if (page == 1) { resized(); repaint(); } }
        }
        updateMotionInfo();
        if (roll)
        {
            const auto pr = proc.getProgression();
            if (rollSel >= (int) pr.size()) rollSel = -1;
            const auto mt = juce::String::fromUTF8 (rollSel >= 0 && pr[(size_t) rollSel].rest ? "HÖRBAR" : "STUMM");
            if (muteBtn.getButtonText() != mt) muteBtn.setButtonText (mt);
        }
        if (drag == DragNone) prevSnapshot = proc.getProgression();
        if (drag != DragNone) return;
        // nur neu zeichnen, wenn sich etwas Sichtbares geändert hat
        const auto key = proc.currentKey();
        uint32_t h = (uint32_t) proc.playingChord.load() * 2654435761u + (uint32_t) proc.cUiVersion.load() * 97u + (proc.flag ("arpOn") ? 7u : 0u)
                     + (uint32_t) (key.root * 131 + key.scale * 7919) + (uint32_t) proc.param ("progRhythm") * 1543u;
        for (auto& x : proc.uiNotes) h = h * 31u + x.load (std::memory_order_relaxed);
        const auto prog = proc.getProgression();
        for (auto& c : prog) h = h * 131u + (uint32_t) (c.root * 64 + (c.minor ? 32 : 0) + c.kind * 4 + c.ext + (c.bass + 1) * 1000 + c.len * 77 + (c.locked ? 5 : 0));
        h = h * 31u + (uint32_t) proc.param ("progLenMode") * 7u + (uint32_t) psy::chordplus::knobToStep (proc.value ("progLenK"));
        if (h != lastHash) { lastHash = h; repaint(); }
    }

    FractalKeysProcessor& proc;
    VoicingView voicing;
    const juce::Colour accent { 0xff5be39b };
    juce::ComboBox genreBox, countBox, lenBox, changeBox, voicingBox, transBox, bassBox;
    juce::Slider darkKnob, mutKnob, varKnob;
    juce::ToggleButton pedalBtn { juce::String::fromUTF8 ("Orgelpunkt (Bass bleibt)") };
    juce::TextButton newBtn { juce::String::fromUTF8 ("4 NEUE IDEEN") }, varyBtn { juce::String::fromUTF8 ("VARIIEREN") },
                     undoBtn { juce::String::fromUTF8 ("↶") }, redoBtn { juce::String::fromUTF8 ("↷") },
                     suggestBtn { juce::String::fromUTF8 ("💡 WAS PASST ALS NÄCHSTES?") }, suggestDice { juce::String::fromUTF8 ("🎲") }, tonnetzBtn { juce::String::fromUTF8 ("△") }, tonnetzStepsBtn { juce::String::fromUTF8 ("×1") }, motionInfoBtn, allDice { juce::String::fromUTF8 ("🎲 ALLES WÜRFELN") }, allUndo { juce::String::fromUTF8 ("↶") }, allRedo { juce::String::fromUTF8 ("↷") }, penBtn { juce::String::fromUTF8 ("✎ STIFT") }, muteBtn { juce::String::fromUTF8 ("STUMM") }, viewBtn { juce::String::fromUTF8 ("PIANO ROLL") },
                     libBtn { juce::String::fromUTF8 ("BIBLIOTHEK") }, libMoreBtn { juce::String::fromUTF8 ("▾") }, tabKey { juce::String::fromUTF8 ("TONART") },
                     tabExplore { juce::String::fromUTF8 ("EXPLORE") }, tabWheel { juce::String::fromUTF8 ("QUINTENKREIS") },
                     clearBtn { juce::String::fromUTF8 ("LEEREN") }, arrAdd { "+" }, rhyPrev { juce::String::fromUTF8 ("‹") }, rhyNext { juce::String::fromUTF8 ("›") },
                     arpOffBtn { juce::String::fromUTF8 ("ARP AUS") };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> genreAtt, countAtt, voicingAtt, transAtt, bassAtt;
    ChordWheel wheel;
    std::array<juce::TextButton, 4> secBtn;
    std::unique_ptr<ChordRhythmBrowser> rhythmBrowser;
    std::array<juce::TextButton, 3> pageBtn;
    ChordEasyPanel easy { proc };
    static int pageOfButton (int i) { return i == 0 ? 2 : i - 1; }   // Knöpfe: EINFACH, FOLGE, SPIELEN -> Seiten 2, 0, 1
    // 26.12.: Stil der Seite EINFACH – Genre, neue Folge, Spielweise und Länge in einem Schritt (ein Rückgängig-Schritt)
    void applyStyle (int i)
    {
        const auto& st = chordeasy::styles();
        if (i < 0 || i >= (int) st.size()) return;
        const auto& s = st[(size_t) i];
        pushUndo();
        suppressUndo = true;
        setP ("ciChar", (float) s.genre);
        setP ("ciDark", s.dark);
        proc.cGenerate();
        proc.cSelect (0, false);
        proc.cApply();
        setLength (s.lenItem);
        applyMotion (s.motionCat, s.motionItem);
        if (s.voicing >= 0) setP ("progVoicing", (float) s.voicing);
        suppressUndo = false;
        proc.apvts.state.setProperty ("chordStyle", i, nullptr);
        updating = true; readBack(); updating = false;
        const auto pr = proc.getProgression();
        proc.auditionChords (pr, pr.size() > 4 ? 2.0 : 4.0);
        if (onInfo) onInfo (juce::String::fromUTF8 ("Stil ") + juce::String::fromUTF8 (s.name) + juce::String::fromUTF8 (": neue Folge mit passender Spielweise. Taste halten – sie läuft. Der Pfeil holt den vorigen Stand zurück."));
        resized(); repaint();
    }
    MotionBrowser motionBrowser;
    juce::TextButton motionOnBtn { juce::String::fromUTF8 ("MOTION AN") }, motionDice { juce::String::fromUTF8 ("🎲 ZUFALL") },
                     motionScopeBtn { juce::String::fromUTF8 ("🎲 nur diese Kategorie") },
                     crDice { juce::String::fromUTF8 ("🎲 NEU VERTEILEN") };
    juce::Slider crDens { juce::Slider::LinearHorizontal, juce::Slider::NoTextBox };
    juce::Slider spreadKnob, colorKnob, widthKnob, smoothKnob, tensionKnob, evolveKnob, chaosKnob;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> knobAtts;
    juce::Rectangle<int> pageBar, pageHint, motionStrip, motionNameRect, vKnobArea, tensionRect, evolveRect, chaosRect;
    int page = 0;
    bool lastSmart = false;
    std::unique_ptr<ChordIntroOverlay> intro;
    std::vector<juce::Rectangle<int>> exploreRects, arrRects;
    std::vector<psy::Chord> exploreChords, prevSnapshot;
    juce::Rectangle<int> bigArea, exploreArea, arrRow, arrHintRect, secLabelRect, bassRect, rollArea;
    int tab = 0, section = 0, rollLo = 48, rollHi = 72, rollDragK = -1, rollDragNote = -1;
    float rollRowH = 0.0f;
    bool introOn = false, rollMoved = false;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> darkAtt, mutAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> pedalAtt;
    std::array<juce::Rectangle<int>, 4> cardRect {};
    std::vector<juce::Rectangle<int>> blockRects, chipRects;
    juce::Rectangle<int> crDensLabel;
    juce::Rectangle<int> sec1, sec2, chipsArea, genreRect, darkRect, mutRect, countRect, folgeRect, blocksArea, plusRect, lenInfoRect, expertGap,
                         keysRect, playRect, dragRect, rhythmRect, rhythmSel, transRect, lenRect, changeRect, varRect, voicingRect;
    // Rückgängig/Wiederholen auf der Akkordseite: Folge + Spielweise (Motion, Voicing, Längen, Regler)
    static const std::vector<const char*>& histParams()
    {
        static const std::vector<const char*> ids { "progRhythm", "progRhyVar", "progStrum", "progStrumDir", "progMelody", "progMelMode", "progTrans",
                                                    "progPedal", "progVoicing", "progChaos", "progTension", "progEvolve", "progSpread",
                                                    "progLenK", "progLenMode", "progLenRand" };
        return ids;
    }
    Hist snapshot (const std::vector<psy::Chord>& prog) const
    {
        Hist h; h.prog = prog;
        for (auto* id : histParams()) h.vals.push_back (proc.apvts.getParameter (id) != nullptr ? proc.apvts.getParameter (id)->getValue() : 0.0f);
        h.motionName = proc.apvts.state.getProperty ("motionName"); h.motionCat = proc.apvts.state.getProperty ("motionCat");
        h.motionItem = proc.apvts.state.getProperty ("motionItem"); h.motionCR = proc.apvts.state.getProperty ("motionCallResp");
        return h;
    }
    void restore (const Hist& h)
    {
        proc.setProgression (h.prog);
        const auto& ids = histParams();
        for (size_t i = 0; i < ids.size() && i < h.vals.size(); ++i)
            if (auto* prm = proc.apvts.getParameter (ids[i])) if (std::abs (prm->getValue() - h.vals[i]) > 1e-6f) prm->setValueNotifyingHost (h.vals[i]);
        proc.apvts.state.setProperty ("motionName", h.motionName, nullptr); proc.apvts.state.setProperty ("motionCat", h.motionCat, nullptr);
        proc.apvts.state.setProperty ("motionItem", h.motionItem, nullptr); proc.apvts.state.setProperty ("motionCallResp", h.motionCR, nullptr);
        motionBrowser.curCat = (int) h.motionCat; motionBrowser.curItem = (int) h.motionItem; motionBrowser.repaint();
        resized();
    }
    std::vector<Hist> undo, redo;
    bool suppressUndo = false;
    bool updating = false, dragStarted = false, roll = false, dropReplace = false, rollPen = false;
    int rollSel = -1;
    DragMode drag = DragNone;
    int dragIdx = -1, dropIndex = -1, hoverIdx = -1;
    double pxPerBeat = 1.0, resizeStartBeats = 4.0;
    psy::Chord dragChord;
    juce::Point<int> dragPos;
    uint32_t lastHash = 0;
};
