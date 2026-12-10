#pragma once
// AKKORDE – einfache Ansicht (Standard). Von oben nach unten wie ein Rezept:
//   1. IDEEN: Genre/Charakter, Dunkelheit, Mut -> „4 NEUE IDEEN“; Klick auf eine Karte = wird sofort deine Folge
//   2. DEINE FOLGE: Akkorde mit Stufe, der gerade klingende leuchtet; Klick = anhören, Ziehen = in die DAW; Klaviatur
//   3. SO WIRD GESPIELT: Rhythmus, Akkordlänge, Abwechslung, Wechsel, Voicing (mit Voicing-Kosmos), Übergänge
// Alles schreibt auf die bestehenden Parameter – die Experten-Ansicht zeigt dieselben Werte mit allen Feinheiten.
#include "PluginProcessor.h"
#include "Design.h"
#include "ChordPlusViews.h"

class ChordSimpleView : public juce::Component, private juce::Timer
{
public:
    std::function<void()> onExpert;   // Wechsel zur Experten-Ansicht

    explicit ChordSimpleView (FractalKeysProcessor& p) : proc (p), voicing (p)
    {
        using APVTS = juce::AudioProcessorValueTreeState;
        auto fillFrom = [this] (juce::ComboBox& b, const char* id)
        {
            if (auto* prm = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id)))
                for (int i = 0; i < prm->choices.size(); ++i) b.addItem (prm->choices[i], i + 1);
        };
        fillFrom (genreBox, "ciChar"); fillFrom (countBox, "ciCount");
        fillFrom (rhythmBox, "progRhythm"); fillFrom (voicingBox, "progVoicing"); fillFrom (transBox, "progTrans");
        genreAtt = std::make_unique<APVTS::ComboBoxAttachment> (proc.apvts, "ciChar", genreBox);
        countAtt = std::make_unique<APVTS::ComboBoxAttachment> (proc.apvts, "ciCount", countBox);
        rhythmAtt = std::make_unique<APVTS::ComboBoxAttachment> (proc.apvts, "progRhythm", rhythmBox);
        voicingAtt = std::make_unique<APVTS::ComboBoxAttachment> (proc.apvts, "progVoicing", voicingBox);
        transAtt = std::make_unique<APVTS::ComboBoxAttachment> (proc.apvts, "progTrans", transBox);
        for (auto* k : { &darkKnob, &mutKnob, &varKnob })
        {
            k->setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            k->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 50, 15);
        }
        darkAtt = std::make_unique<APVTS::SliderAttachment> (proc.apvts, "ciDark", darkKnob);
        mutAtt = std::make_unique<APVTS::SliderAttachment> (proc.apvts, "ciMut", mutKnob);
        pedalAtt = std::make_unique<APVTS::ButtonAttachment> (proc.apvts, "ciPedal", pedalBtn);
        varKnob.setRange (0.0, 1.0, 0.01);
        varKnob.onValueChange = [this] { if (! updating) setVariation ((float) varKnob.getValue()); };
        lenBox.addItemList ({ juce::String::fromUTF8 ("½ Takt"), "1 Takt", "2 Takte", "4 Takte" }, 1);
        lenBox.onChange = [this] { if (! updating) setLength (lenBox.getSelectedItemIndex()); };
        changeBox.addItemList ({ "Aus (Folge bleibt)", "Neue Folge alle 4 Takte", "Neue Folge alle 8 Takte", "Neue Folge alle 16 Takte",
                                 "Songform (Abschnitte)" }, 1);
        changeBox.onChange = [this] { if (! updating) setChange (changeBox.getSelectedItemIndex()); };
        for (auto* c : std::initializer_list<juce::Component*> { &genreBox, &countBox, &darkKnob, &mutKnob, &pedalBtn, &newBtn, &varyBtn, &undoBtn,
                                                               &expertBtn, &rhythmBox, &lenBox, &varKnob, &changeBox, &voicingBox, &transBox,
                                                               &voicing, &arpOffBtn })
            addAndMakeVisible (*c);
        newBtn.onClick = [this] { pushUndo(); proc.cGenerate(); proc.cSelect (0, false); proc.cApply(); listenIfQuiet(); repaint(); };
        varyBtn.onClick = [this]
        {
            if (proc.cIdeas.empty() || proc.cIdeas[(size_t) proc.cSel].chords.empty()) return;
            pushUndo(); proc.cVary(); proc.cApply(); repaint();
        };
        undoBtn.onClick = [this]
        {
            if (undo.empty()) return;
            proc.setProgression (undo.back()); undo.pop_back(); repaint();
        };
        expertBtn.onClick = [this] { if (onExpert) onExpert(); };
        arpOffBtn.onClick = [this] { if (auto* prm = proc.apvts.getParameter ("arpOn")) prm->setValueNotifyingHost (0.0f); };
        newBtn.setColour (juce::TextButton::buttonColourId, accent.withAlpha (0.35f));
        // Hinweise in Alltagssprache
        genreBox.setTooltip (juce::String::fromUTF8 ("Welche Musikrichtung? Psytrance, Hitech, Darkpsy, Progressive folgen eigenen Psy-Regeln. Techno, Trance, Pop, Rock, Reggae und Jazz kommen aus der Statistik von rund 680 000 echten Songs."));
        darkKnob.setTooltip (juce::String::fromUTF8 ("Wie dunkel sollen die Akkorde klingen? Links hell und freundlich, rechts düster und bedrohlich."));
        mutKnob.setTooltip (juce::String::fromUTF8 ("Wie gewagt? Links sichere, typische Wechsel, rechts überraschende und seltene."));
        countBox.setTooltip (juce::String::fromUTF8 ("Wie viele Akkorde hat eine Idee?"));
        pedalBtn.setTooltip (juce::String::fromUTF8 ("Der Bass bleibt immer auf dem Grundton liegen, nur die Akkorde darüber wechseln – typisch für Psy und Hitech."));
        newBtn.setTooltip (juce::String::fromUTF8 ("Macht 4 neue Vorschläge und nimmt gleich den ersten als deine Folge. Ideen mit Stern bleiben."));
        varyBtn.setTooltip (juce::String::fromUTF8 ("Tauscht in der gewählten Idee einen Akkord aus. Der erste Akkord bleibt."));
        undoBtn.setTooltip (juce::String::fromUTF8 ("Holt deine vorige Folge zurück."));
        expertBtn.setTooltip (juce::String::fromUTF8 ("Alle Feinheiten: Pads, Quintenkreis, Längen-Modus, Harmonie & Stil, Kreativ, Varianten. Gleiche Folge, gleiche Werte."));
        rhythmBox.setTooltip (juce::String::fromUTF8 ("Wie werden die Akkorde angeschlagen? „Gehalten“ = Fläche. Alles andere zerhackt die Akkorde im Takt (z. B. Trance-Gate, Off-Beat)."));
        lenBox.setTooltip (juce::String::fromUTF8 ("Wie lange bleibt jeder Akkord stehen?"));
        varKnob.setTooltip (juce::String::fromUTF8 ("Abwechslung bei den Längen: 0 = alle Akkorde gleich lang, je höher, desto mehr werden manche kürzer oder länger."));
        changeBox.setTooltip (juce::String::fromUTF8 ("Soll sich die Folge beim Spielen von selbst ändern? Aus = sie bleibt immer gleich."));
        voicingBox.setTooltip (juce::String::fromUTF8 ("Wie liegen die Töne? Eng, weit, tief, hoch – oder „Intelligent“, dann sucht das Plugin die schönste Lage selbst."));
        transBox.setTooltip (juce::String::fromUTF8 ("Kleine Töne zwischen zwei Akkorden, die zum nächsten Akkord hinführen. Aus = keine."));
        arpOffBtn.setTooltip (juce::String::fromUTF8 ("Schaltet den ARP aus – dann klingen die Akkorde wieder als Akkorde."));
        startTimerHz (20);
        readBack();
    }

    void resized() override
    {
        auto r = getLocalBounds();
        // 1) Ideen-Leiste
        auto top = r.removeFromTop (62);
        auto lab = [] (juce::Rectangle<int>& row, int w) { return row.removeFromLeft (w); };
        genreRect = lab (top, 170); genreBox.setBounds (genreRect.withTrimmedTop (20).withHeight (28)); top.removeFromLeft (8);
        darkRect = lab (top, 70); darkKnob.setBounds (darkRect.withTrimmedTop (14)); top.removeFromLeft (4);
        mutRect = lab (top, 70); mutKnob.setBounds (mutRect.withTrimmedTop (14)); top.removeFromLeft (8);
        countRect = lab (top, 110); countBox.setBounds (countRect.withTrimmedTop (20).withHeight (28)); top.removeFromLeft (8);
        pedalBtn.setBounds (lab (top, 170).withTrimmedTop (22).withHeight (26));
        expertBtn.setBounds (top.removeFromRight (100).withTrimmedTop (20).withHeight (28)); top.removeFromRight (8);
        undoBtn.setBounds (top.removeFromRight (90).withTrimmedTop (20).withHeight (28)); top.removeFromRight (6);
        varyBtn.setBounds (top.removeFromRight (100).withTrimmedTop (20).withHeight (28)); top.removeFromRight (6);
        newBtn.setBounds (top.removeFromRight (150).withTrimmedTop (16).withHeight (36));
        r.removeFromTop (6);
        // Karten
        auto cards = r.removeFromTop (86);
        const int cw = (cards.getWidth() - 30) / 4;
        for (int i = 0; i < 4; ++i) { cardRect[(size_t) i] = cards.removeFromLeft (cw); cards.removeFromLeft (10); }
        r.removeFromTop (10);
        // 3) unten: SO WIRD GESPIELT
        auto play = r.removeFromBottom (150);
        playRect = play;
        auto pin = play.reduced (10, 22);
        auto col = [&pin] (int w) { auto c = pin.removeFromLeft (w); pin.removeFromLeft (12); return c; };
        auto c1 = col (200);
        rhythmRect = c1.removeFromTop (46); rhythmBox.setBounds (rhythmRect.withTrimmedTop (16).withHeight (26));
        c1.removeFromTop (6);
        transRect = c1.removeFromTop (46); transBox.setBounds (transRect.withTrimmedTop (16).withHeight (26));
        auto c2 = col (170);
        lenRect = c2.removeFromTop (46); lenBox.setBounds (lenRect.withTrimmedTop (16).withHeight (26));
        c2.removeFromTop (6);
        changeRect = c2.removeFromTop (46); changeBox.setBounds (changeRect.withTrimmedTop (16).withHeight (26));
        auto c3 = col (80);
        varRect = c3.removeFromTop (78); varKnob.setBounds (varRect.withTrimmedTop (16));
        auto c4 = col (200);
        voicingRect = c4.removeFromTop (46); voicingBox.setBounds (voicingRect.withTrimmedTop (16).withHeight (26));
        voicing.setBounds (pin.withTrimmedLeft (0));
        r.removeFromBottom (8);
        // 2) Deine Folge + Klaviatur
        auto kb = r.removeFromBottom (64);
        keysRect = kb;
        r.removeFromBottom (6);
        folgeRect = r;
        auto warn = folgeRect.withTrimmedTop (folgeRect.getHeight() - 26).withTrimmedLeft (folgeRect.getWidth() - 110).reduced (4, 2);
        arpOffBtn.setBounds (warn);
        dragRect = folgeRect.withTrimmedLeft (folgeRect.getWidth() - 130).withTrimmedTop (24).withTrimmedBottom (30).reduced (6, 4);
    }

    void paint (juce::Graphics& g) override
    {
        const auto dim = Design::C::text.withAlpha (0.55f);
        auto label = [&] (juce::Rectangle<int> rr, const char* t, juce::Justification j = juce::Justification::centredLeft)
        {
            g.setColour (dim); g.setFont (juce::FontOptions (11.0f));
            g.drawText (juce::String::fromUTF8 (t), rr.withHeight (16), j);
        };
        label (genreRect, "GENRE");
        label (darkRect, "Dunkelheit", juce::Justification::centred);
        label (mutRect, "Mut", juce::Justification::centred);
        label (countRect, juce::String::fromUTF8 ("Länge").toRawUTF8());
        // Karten
        const int tonic = psy::posMod (proc.currentKey().root, 12);
        const auto prog = proc.getProgression();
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
            g.drawFittedText (names.joinIntoString ("  "), in.removeFromTop (d.chords.size() > 4 ? 32 : 22).withTrimmedRight (24), juce::Justification::centredLeft, 2);
            g.setColour (dim); g.setFont (juce::FontOptions (10.5f));
            g.drawFittedText (juce::String::fromUTF8 (psy::chordideas::characterNames()[(size_t) juce::jlimit (0, 9, d.character)]) + " · "
                              + juce::String::fromUTF8 (d.why.c_str()).replace ("\n", " · "), in, juce::Justification::topLeft, 3);
        }
        // Deine Folge
        paintFolge (g, prog, tonic);
        paintKeys (g);
        // SO WIRD GESPIELT
        g.setColour (Design::C::text.withAlpha (0.04f));
        g.fillRoundedRectangle (playRect.toFloat(), 7.0f);
        g.setColour (dim); g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
        g.drawText (juce::String::fromUTF8 ("SO WIRD GESPIELT"), playRect.reduced (10, 4).withHeight (16), juce::Justification::centredLeft);
        label (rhythmRect, "Rhythmus");
        label (transRect, juce::String::fromUTF8 ("Übergänge").toRawUTF8());
        label (lenRect, juce::String::fromUTF8 ("Akkordlänge").toRawUTF8());
        label (changeRect, "Wechsel");
        label (varRect, "Abwechslung", juce::Justification::centred);
        label (voicingRect, "Voicing (Lage der Töne)");
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        dragStarted = false;
        for (int i = 0; i < 4; ++i)
        {
            if (starRect (i).contains (e.getPosition())) { proc.cToggleFav (i); repaint(); return; }
            if (cardRect[(size_t) i].contains (e.getPosition()) && i < (int) proc.cIdeas.size() && ! proc.cIdeas[(size_t) i].chords.empty())
            {
                pushUndo(); proc.cSelect (i, false); proc.cApply(); listenIfQuiet(); repaint(); return;
            }
        }
        for (size_t k = 0; k < blockRects.size(); ++k)
            if (blockRects[k].contains (e.getPosition()))
            {
                const auto prog = proc.getProgression();
                if (k < prog.size()) proc.auditionChords ({ prog[k] }, 2.0);
                return;
            }
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragStarted || e.getDistanceFromDragStart() < 6) return;
        juce::File f;
        if (dragRect.contains (e.getMouseDownPosition())) f = proc.writeMidiFile();
        else
            for (size_t k = 0; k < blockRects.size(); ++k)
                if (blockRects[k].contains (e.getMouseDownPosition())) f = proc.writeSingleChordMidiFile ((int) k);
        if (f.existsAsFile())
        {
            dragStarted = true;
            juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
        }
    }

private:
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
    void pushUndo()
    {
        undo.push_back (proc.getProgression());
        if (undo.size() > 30) undo.erase (undo.begin());
    }

    void setP (const char* id, float plainValue)
    {
        if (auto* prm = proc.apvts.getParameter (id)) prm->setValueNotifyingHost (prm->convertTo0to1 (plainValue));
    }
    // Akkordlänge: ½/1/2/4 Takte -> Knob-Stufe; „Pro Akkord“ wird zu „Fest“, damit die Länge wirklich für alle gilt
    void setLength (int item)
    {
        static const int steps[] = { 3, 5, 7, 9 };
        const int st = steps[juce::jlimit (0, 3, item)];
        if (auto* prm = proc.apvts.getParameter ("progLenK")) prm->setValueNotifyingHost (psy::chordplus::stepToKnob (st));
        if (proc.param ("progLenMode") == 0) setP ("progLenMode", 1.0f);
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
        updating = false;
    }

    void paintFolge (juce::Graphics& g, const std::vector<psy::Chord>& prog, int tonic)
    {
        const auto dim = Design::C::text.withAlpha (0.55f);
        auto r = folgeRect.toFloat();
        g.setColour (Design::C::text.withAlpha (0.04f));
        g.fillRoundedRectangle (r, 7.0f);
        g.setColour (dim); g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
        g.drawText (juce::String::fromUTF8 ("DEINE FOLGE  ·  Taste halten = spielen  ·  Klick auf einen Akkord = anhören, ziehen = einzeln in die DAW"),
                    folgeRect.reduced (10, 4).withHeight (16), juce::Justification::centredLeft);
        // Ziehen-Feld für die ganze Folge
        g.setColour (accent.withAlpha (0.45f));
        g.drawRoundedRectangle (dragRect.toFloat(), 6.0f, 1.2f);
        g.setColour (Design::C::text.withAlpha (0.85f)); g.setFont (juce::FontOptions (12.0f));
        g.drawFittedText (juce::String::fromUTF8 ("Ganze Folge\nhierher ziehen\n→ DAW"), dragRect, juce::Justification::centred, 3);
        auto area = folgeRect.reduced (10, 0).withTrimmedTop (24).withTrimmedBottom (30).withTrimmedRight (130);
        blockRects.clear();
        if (prog.empty())
        {
            g.setColour (dim); g.setFont (juce::FontOptions (14.0f));
            g.drawFittedText (juce::String::fromUTF8 ("Noch keine Folge – oben „4 NEUE IDEEN“ drücken."), area, juce::Justification::centred, 1);
        }
        else
        {
            const auto lens = proc.chordLensForUi (prog);
            double total = 0.0; for (double L : lens) total += L;
            const int playing = anySounding() ? proc.playingChord.load() : -1;
            float x = (float) area.getX();
            static const char* fn[] = { "Tonika", "Subdominante", "Dominante", "Farbe" };
            for (size_t i = 0; i < prog.size(); ++i)
            {
                const float w = (float) area.getWidth() * (float) ((i < lens.size() ? lens[i] : 4.0) / std::max (1e-6, total));
                auto cr = juce::Rectangle<float> (x, (float) area.getY(), w, (float) area.getHeight()).reduced (3.0f, 0.0f);
                x += w;
                blockRects.push_back (cr.toNearestInt());
                const bool on = (int) i == playing;
                const float b = psy::chordideas::brightness (prog[i], tonic);
                const float t = juce::jlimit (0.0f, 1.0f, (b + 4.0f) / 7.0f);
                g.setColour (juce::Colour (0xff1b2a44).interpolatedWith (juce::Colour (0xff6a5a2a), t).withAlpha (on ? 1.0f : 0.75f));
                g.fillRoundedRectangle (cr, 6.0f);
                g.setColour (on ? accent : accent.withAlpha (0.35f));
                g.drawRoundedRectangle (cr, 6.0f, on ? 2.5f : 1.0f);
                auto in = cr.reduced (8.0f, 6.0f).toNearestInt();
                g.setColour (juce::Colours::white);
                g.setFont (juce::FontOptions (cr.getWidth() < 90.0f ? 14.0f : 20.0f, juce::Font::bold));
                g.drawFittedText (juce::String::fromUTF8 (psy::chordName (prog[i]).c_str()), in.removeFromTop (26), juce::Justification::centredLeft, 1);
                g.setColour (accent.brighter (0.2f));
                g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
                g.drawText (juce::String::fromUTF8 (psy::chordideas::roman (prog[i], tonic).c_str()), in.removeFromTop (18), juce::Justification::centredLeft);
                g.setColour (Design::C::text.withAlpha (0.6f));
                g.setFont (juce::FontOptions (10.5f));
                g.drawText (juce::String::fromUTF8 (fn[(int) psy::chordscore::function (prog[i], tonic)]), in.removeFromTop (14), juce::Justification::centredLeft);
            }
        }
        // ARP-Hinweis (häufigste Überraschung: „dü dü dü“ statt Akkorde)
        const bool arp = proc.flag ("arpOn");
        arpOffBtn.setVisible (arp);
        if (arp)
        {
            g.setColour (juce::Colour (0xffffc857));
            g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
            g.drawText (juce::String::fromUTF8 ("Hinweis: Der ARP ist an – die Akkorde werden als schnelle Einzeltöne gespielt."),
                        folgeRect.reduced (12, 4).withTrimmedTop (folgeRect.getHeight() - 30).withTrimmedRight (120), juce::Justification::centredLeft);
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

    void timerCallback() override
    {
        readBack();
        // nur neu zeichnen, wenn sich etwas Sichtbares geändert hat
        uint32_t h = (uint32_t) proc.playingChord.load() * 2654435761u + (uint32_t) proc.cUiVersion.load() * 97u + (proc.flag ("arpOn") ? 7u : 0u);
        for (auto& x : proc.uiNotes) h = h * 31u + x.load (std::memory_order_relaxed);
        const auto prog = proc.getProgression();
        for (auto& c : prog) h = h * 131u + (uint32_t) (c.root * 64 + (c.minor ? 32 : 0) + c.kind * 4 + c.ext + (c.bass + 1) * 1000 + c.len * 77);
        h = h * 31u + (uint32_t) proc.param ("progLenMode") * 7u + (uint32_t) psy::chordplus::knobToStep (proc.value ("progLenK"));
        if (h != lastHash) { lastHash = h; repaint(); }
    }

    FractalKeysProcessor& proc;
    VoicingView voicing;
    const juce::Colour accent { 0xff5be39b };
    juce::ComboBox genreBox, countBox, rhythmBox, lenBox, changeBox, voicingBox, transBox;
    juce::Slider darkKnob, mutKnob, varKnob;
    juce::ToggleButton pedalBtn { juce::String::fromUTF8 ("Orgelpunkt (Bass bleibt)") };
    juce::TextButton newBtn { juce::String::fromUTF8 ("4 NEUE IDEEN") }, varyBtn { juce::String::fromUTF8 ("VARIIEREN") },
                     undoBtn { juce::String::fromUTF8 ("↶ ZURÜCK") }, expertBtn { juce::String::fromUTF8 ("EXPERTE") },
                     arpOffBtn { juce::String::fromUTF8 ("ARP AUS") };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> genreAtt, countAtt, rhythmAtt, voicingAtt, transAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> darkAtt, mutAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> pedalAtt;
    std::array<juce::Rectangle<int>, 4> cardRect {};
    std::vector<juce::Rectangle<int>> blockRects;
    juce::Rectangle<int> genreRect, darkRect, mutRect, countRect, folgeRect, keysRect, playRect, dragRect,
                         rhythmRect, transRect, lenRect, changeRect, varRect, voicingRect;
    std::vector<std::vector<psy::Chord>> undo;
    bool updating = false, dragStarted = false;
    uint32_t lastHash = 0;
};
