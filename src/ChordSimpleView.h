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
        fillFrom (voicingBox, "progVoicing"); fillFrom (transBox, "progTrans");
        genreAtt = std::make_unique<APVTS::ComboBoxAttachment> (proc.apvts, "ciChar", genreBox);
        countAtt = std::make_unique<APVTS::ComboBoxAttachment> (proc.apvts, "ciCount", countBox);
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
                                                               &redoBtn, &suggestBtn, &viewBtn, &expertBtn, &rhyPrev, &rhyNext, &lenBox, &varKnob,
                                                               &changeBox, &voicingBox, &transBox, &voicing, &arpOffBtn })
            addAndMakeVisible (*c);
        newBtn.onClick = [this] { pushUndo(); proc.cGenerate(); proc.cSelect (0, false); proc.cApply(); listenIfQuiet(); repaint(); };
        varyBtn.onClick = [this]
        {
            if (proc.cIdeas.empty() || proc.cIdeas[(size_t) proc.cSel].chords.empty()) return;
            pushUndo(); proc.cVary(); proc.cApply(); repaint();
        };
        undoBtn.onClick = [this] { stepHistory (undo, redo); };
        redoBtn.onClick = [this] { stepHistory (redo, undo); };
        suggestBtn.onClick = [this] { showSuggestMenu ((int) proc.getProgression().size() - 1, &suggestBtn); };
        roll = (bool) proc.apvts.state.getProperty ("chordRoll", false);   // Ansicht wird mit dem Projekt gemerkt
        viewBtn.setButtonText (juce::String::fromUTF8 (roll ? "BLÖCKE" : "PIANO ROLL"));
        viewBtn.onClick = [this]
        {
            roll = ! roll;
            proc.apvts.state.setProperty ("chordRoll", roll, nullptr);
            viewBtn.setButtonText (juce::String::fromUTF8 (roll ? "BLÖCKE" : "PIANO ROLL"));
            repaint();
        };
        expertBtn.onClick = [this] { if (onExpert) onExpert(); };
        rhyPrev.onClick = [this] { stepRhythm (-1); };
        rhyNext.onClick = [this] { stepRhythm (+1); };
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
        expertBtn.setTooltip (juce::String::fromUTF8 ("Alle Feinheiten: Pads, Quintenkreis, Längen-Modus, Harmonie & Stil, Kreativ, Varianten. Gleiche Folge, gleiche Werte."));
        rhyPrev.setTooltip (juce::String::fromUTF8 ("Vorheriger Rhythmus"));
        rhyNext.setTooltip (juce::String::fromUTF8 ("Nächster Rhythmus"));
        lenBox.setTooltip (juce::String::fromUTF8 ("Wie lange bleibt jeder Akkord stehen? Gilt für alle Akkorde – eigene Längen aus DEINE FOLGE werden dabei zurückgesetzt."));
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
        expertBtn.setBounds (top.removeFromRight (100).withTrimmedTop (18).withHeight (28)); top.removeFromRight (8);
        varyBtn.setBounds (top.removeFromRight (100).withTrimmedTop (18).withHeight (28)); top.removeFromRight (6);
        newBtn.setBounds (top.removeFromRight (150).withTrimmedTop (14).withHeight (36));
        s1.removeFromTop (4);
        const int cw = (s1.getWidth() - 30) / 4;
        for (int i = 0; i < 4; ++i) { cardRect[(size_t) i] = s1.removeFromLeft (cw); s1.removeFromLeft (10); }
        r.removeFromTop (8);
        // ② AKKORDE DER TONART
        sec2 = r.removeFromTop (18 + 40);
        chipsArea = sec2.withTrimmedTop (18);
        r.removeFromTop (8);
        // SO WIRD GESPIELT (unten)
        auto play = r.removeFromBottom (166);
        playRect = play;
        auto pin = play.reduced (10, 22);
        auto col = [&pin] (int w) { auto c = pin.removeFromLeft (w); pin.removeFromLeft (12); return c; };
        auto c1 = col (250);
        rhythmRect = c1.removeFromTop (64);
        {
            auto sel = rhythmRect.withTrimmedTop (16);
            rhyPrev.setBounds (sel.removeFromLeft (26));
            rhyNext.setBounds (sel.removeFromRight (26));
            rhythmSel = sel.reduced (3, 0);
        }
        c1.removeFromTop (6);
        transRect = c1.removeFromTop (46); transBox.setBounds (transRect.withTrimmedTop (16).withHeight (26));
        auto c2 = col (170);
        lenRect = c2.removeFromTop (46); lenBox.setBounds (lenRect.withTrimmedTop (16).withHeight (26));
        c2.removeFromTop (6);
        changeRect = c2.removeFromTop (46); changeBox.setBounds (changeRect.withTrimmedTop (16).withHeight (26));
        auto c3 = col (80);
        varRect = c3.removeFromTop (78); varKnob.setBounds (varRect.withTrimmedTop (16));
        auto c4 = col (190);
        voicingRect = c4.removeFromTop (46); voicingBox.setBounds (voicingRect.withTrimmedTop (16).withHeight (26));
        voicing.setBounds (pin);
        r.removeFromBottom (8);
        // ③ DEINE FOLGE + Klaviatur
        auto kb = r.removeFromBottom (56);
        keysRect = kb;
        r.removeFromBottom (6);
        folgeRect = r;
        auto bar = folgeRect.reduced (10, 0).removeFromTop (26).withTrimmedTop (2);
        bar.removeFromLeft (150);   // Platz für den Titel „③ DEINE FOLGE“
        undoBtn.setBounds (bar.removeFromLeft (34).withHeight (22)); bar.removeFromLeft (4);
        redoBtn.setBounds (bar.removeFromLeft (34).withHeight (22)); bar.removeFromLeft (10);
        lenInfoRect = bar.removeFromLeft (190).withHeight (22);
        expertGap = bar.removeFromRight (0);
        viewBtn.setBounds (bar.removeFromRight (100).withHeight (22)); bar.removeFromRight (8);
        suggestBtn.setBounds (bar.removeFromRight (210).withHeight (22));
        dragRect = folgeRect.withTrimmedLeft (folgeRect.getWidth() - 130).withTrimmedTop (30).withTrimmedBottom (30).reduced (6, 4);
        blocksArea = folgeRect.reduced (10, 0).withTrimmedTop (30).withTrimmedBottom (30).withTrimmedRight (130);
        auto warn = folgeRect.withTrimmedTop (folgeRect.getHeight() - 26).withTrimmedLeft (folgeRect.getWidth() - 110).reduced (4, 2);
        arpOffBtn.setBounds (warn);
    }

    void paint (juce::Graphics& g) override
    {
        const auto dim = Design::C::text.withAlpha (0.55f);
        auto label = [&] (juce::Rectangle<int> rr, const char* t, juce::Justification j = juce::Justification::centredLeft)
        {
            g.setColour (dim); g.setFont (juce::FontOptions (11.0f));
            g.drawText (juce::String::fromUTF8 (t), rr.withHeight (16), j);
        };
        sectionTitle (g, sec1, 1, "IDEEN", "Genre und Stimmung wählen, „4 NEUE IDEEN“ drücken – Klick auf eine Karte macht sie zu deiner Folge");
        label (genreRect, "GENRE");
        label (darkRect, "Dunkelheit", juce::Justification::centred);
        label (mutRect, "Mut", juce::Justification::centred);
        label (countRect, juce::String::fromUTF8 ("Länge").toRawUTF8());
        const int tonic = psy::posMod (proc.currentKey().root, 12);
        const auto prog = proc.getProgression();
        paintCards (g, prog);
        paintChips (g, tonic);
        paintFolge (g, prog, tonic);
        paintKeys (g);
        // SO WIRD GESPIELT
        g.setColour (Design::C::text.withAlpha (0.04f));
        g.fillRoundedRectangle (playRect.toFloat(), 7.0f);
        g.setColour (dim); g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
        g.drawText (juce::String::fromUTF8 ("SO WIRD GESPIELT"), playRect.reduced (10, 4).withHeight (16), juce::Justification::centredLeft);
        label (rhythmRect, "Rhythmus  (Klick auf den Namen = Liste nach Stil)");
        paintRhythm (g);
        label (transRect, juce::String::fromUTF8 ("Übergänge").toRawUTF8());
        label (lenRect, juce::String::fromUTF8 ("Akkordlänge (alle)").toRawUTF8());
        label (changeRect, "Wechsel");
        label (varRect, "Abwechslung", juce::Justification::centred);
        label (voicingRect, "Voicing (Lage der Töne)");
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
        // Rhythmus-Name: Liste nach Stil
        if (rhythmSel.contains (pos)) { showRhythmMenu(); return; }
        for (int i = 0; i < 4; ++i)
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
            const auto f = proc.writeMidiFile();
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
    enum DragMode { DragNone, DragResize, DragMove, DragChip };
    static constexpr int kMaxProg = 16;   // wie FractalKeysProcessor::maxProg (Folge: max. 16 Akkorde)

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
        g.setFont (juce::FontOptions (11.0f));
        if (arp)
        {
            g.setColour (juce::Colour (0xffffc857));
            g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
            g.drawText (juce::String::fromUTF8 ("Hinweis: Der ARP ist an – die Akkorde werden als schnelle Einzeltöne gespielt."),
                        folgeRect.reduced (12, 4).withTrimmedTop (folgeRect.getHeight() - 26).withTrimmedRight (120), juce::Justification::centredLeft);
        }
        else
        {
            g.setColour (dim);
            g.drawText (juce::String::fromUTF8 ("Taste halten = spielen · Klick = anhören · Rand ziehen = Länge · ziehen = verschieben (Alt = kopieren) · Rechtsklick = Farben, Länge, Ersatz · aus dem Plugin ziehen = einzeln in die DAW"),
                        folgeRect.reduced (12, 4).withTrimmedTop (folgeRect.getHeight() - 26), juce::Justification::centredLeft);
        }
    }

    // Piano Roll: die Töne jedes Akkords über die Zeit (Lage wie gespielt), Bass orange
    void paintRoll (juce::Graphics& g, const std::vector<psy::Chord>& prog, const std::vector<double>& lens, juce::Rectangle<int> main, double pxBeat, int playing)
    {
        std::vector<std::vector<int>> notes;
        std::vector<int> prev;
        int lo = 127, hi = 0;
        for (auto& c : prog)
        {
            auto v = psy::harmony::voiceLead (c, prev, 57);
            prev = v;
            if (c.bass >= 0 && ! v.empty()) { int b = v.front() - 12; b -= psy::posMod (b - c.bass, 12); v.insert (v.begin(), b); }
            for (int n : v) { lo = std::min (lo, n); hi = std::max (hi, n); }
            notes.push_back (v);
        }
        if (lo > hi) return;
        lo -= 2; hi += 2;
        const float rowH = (float) main.getHeight() / (float) (hi - lo + 1);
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
                g.setColour ((j == 0 ? juce::Colour (0xffff9a3c) : accent).withAlpha ((int) i == playing ? 1.0f : 0.75f));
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
        const auto prog = proc.getProgression();
        const auto key = proc.currentKey();
        psy::chordscore::Weights w; w.surprise = surprise; w.colour = colour; w.courage = courage;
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
        m.addItem (2, juce::String::fromUTF8 ("Was passt danach? …"), (int) prog.size() < kMaxProg);
        m.addSeparator();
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
            if (r == 3) prog.insert (prog.begin() + k + 1, c);
            else if (r >= 100 && r < 108)
            {
                static const int kk[] = { 0, 0, 1, 2, 3, 4, 5, 6 };
                static const bool mm[] = { false, true, true, false, false, false, false, false };
                c.kind = kk[r - 100]; c.minor = mm[r - 100];
                c.bass = -1;
            }
            else if (r >= 200 && r < 204) c.ext = r - 200;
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
    void pushUndo()
    {
        undo.push_back (proc.getProgression());
        if (undo.size() > 50) undo.erase (undo.begin());
        redo.clear();
    }
    void stepHistory (std::vector<std::vector<psy::Chord>>& from, std::vector<std::vector<psy::Chord>>& to)
    {
        if (from.empty()) return;
        to.push_back (proc.getProgression());
        proc.setProgression (from.back()); from.pop_back();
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
    juce::ComboBox genreBox, countBox, lenBox, changeBox, voicingBox, transBox;
    juce::Slider darkKnob, mutKnob, varKnob;
    juce::ToggleButton pedalBtn { juce::String::fromUTF8 ("Orgelpunkt (Bass bleibt)") };
    juce::TextButton newBtn { juce::String::fromUTF8 ("4 NEUE IDEEN") }, varyBtn { juce::String::fromUTF8 ("VARIIEREN") },
                     undoBtn { juce::String::fromUTF8 ("↶") }, redoBtn { juce::String::fromUTF8 ("↷") },
                     suggestBtn { juce::String::fromUTF8 ("💡 WAS PASST ALS NÄCHSTES?") }, viewBtn { juce::String::fromUTF8 ("PIANO ROLL") },
                     expertBtn { juce::String::fromUTF8 ("EXPERTE") }, rhyPrev { juce::String::fromUTF8 ("‹") }, rhyNext { juce::String::fromUTF8 ("›") },
                     arpOffBtn { juce::String::fromUTF8 ("ARP AUS") };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> genreAtt, countAtt, voicingAtt, transAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> darkAtt, mutAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> pedalAtt;
    std::array<juce::Rectangle<int>, 4> cardRect {};
    std::vector<juce::Rectangle<int>> blockRects, chipRects;
    juce::Rectangle<int> sec1, sec2, chipsArea, genreRect, darkRect, mutRect, countRect, folgeRect, blocksArea, plusRect, lenInfoRect, expertGap,
                         keysRect, playRect, dragRect, rhythmRect, rhythmSel, transRect, lenRect, changeRect, varRect, voicingRect;
    std::vector<std::vector<psy::Chord>> undo, redo;
    bool updating = false, dragStarted = false, roll = false, dropReplace = false;
    DragMode drag = DragNone;
    int dragIdx = -1, dropIndex = -1, hoverIdx = -1;
    double pxPerBeat = 1.0, resizeStartBeats = 4.0;
    psy::Chord dragChord;
    juce::Point<int> dragPos;
    uint32_t lastHash = 0;
};
