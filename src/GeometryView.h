#pragma once
// KOSMOS · GEOMETRIE: Stern der aufgewickelten chromatischen Tonleiter und Blume des Lebens (Methode nach Áureo Puerta Carreño,
// „The Secret Pattern of Music“). Jede Zelle ist ein Ton: anklicken = hören und als Startpunkt wählen. 12 Mutter-Sequenzen
// (Richtungen) als Linien, Spiegeln, Dur-/Moll-Dreiklänge auf Quinten-/Quarten-Strahl, Kombination mehrerer Linien,
// Vorhören, „Taste halten spielt“, Ziehen in die DAW. Mathematik: src/core/StarGeometry.h (getestet).
#include "PluginProcessor.h"
#include "Design.h"
#include <set>

class GeometryView : public juce::Component, private juce::Timer
{
public:
    explicit GeometryView (FractalKeysProcessor& p) : proc (p)
    {
        using APVTS = juce::AudioProcessorValueTreeState;
        for (int e = 0; e < 12; ++e)
        {
            auto& b = dirBtn[(size_t) e];
            b.setButtonText (juce::String::fromUTF8 (psy::stargeo::dirName (e)));
            b.setClickingTogglesState (false);
            b.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff15120c));
            b.setColour (juce::TextButton::buttonOnColourId, dirColour (e).withAlpha (0.85f));
            b.setColour (juce::TextButton::textColourOffId, dirColour (e).brighter (0.2f));
            b.setColour (juce::TextButton::textColourOnId, juce::Colours::black);
            b.setTooltip (juce::String::fromUTF8 ("Mutter-Sequenz ") + juce::String::fromUTF8 (psy::stargeo::dirName (e))
                          + juce::String::fromUTF8 (": gerade Linie ab der gewählten Zelle. Vom Zentrum aus steigt jeder Schritt um ")
                          + juce::String (e) + juce::String::fromUTF8 (" Halbtöne. Klick = Linie an/aus (höchstens 3) und anhören."));
            b.onClick = [this, e] { toggleLine (e); };
            addAndMakeVisible (b);
        }
        for (auto* c : { &rootBox, &combineBox, &rhythmBox, &rateBox }) addAndMakeVisible (*c);
        auto fillBox = [this] (juce::ComboBox& b, const char* id)
        {
            if (auto* prm = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id)))
                for (int i = 0; i < prm->choices.size(); ++i) b.addItem (prm->choices[i], i + 1);
        };
        fillBox (rootBox, "gsRoot"); fillBox (combineBox, "gsCombine"); fillBox (rhythmBox, "gsRhythm"); fillBox (rateBox, "gsRate");
        rootAtt = std::make_unique<APVTS::ComboBoxAttachment> (proc.apvts, "gsRoot", rootBox);
        combineAtt = std::make_unique<APVTS::ComboBoxAttachment> (proc.apvts, "gsCombine", combineBox);
        rhythmAtt = std::make_unique<APVTS::ComboBoxAttachment> (proc.apvts, "gsRhythm", rhythmBox);
        rateAtt = std::make_unique<APVTS::ComboBoxAttachment> (proc.apvts, "gsRate", rateBox);
        for (auto* s : { &stepsKnob, &gateKnob, &octKnob })
        {
            s->setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            s->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 52, 15);
            addAndMakeVisible (*s);
        }
        stepsAtt = std::make_unique<APVTS::SliderAttachment> (proc.apvts, "gsSteps", stepsKnob);
        gateAtt = std::make_unique<APVTS::SliderAttachment> (proc.apvts, "gsGate", gateKnob);
        octAtt = std::make_unique<APVTS::SliderAttachment> (proc.apvts, "gsOct", octKnob);
        for (auto* t : { &mirrorBtn, &snapBtn, &melBtn, &playBtn }) addAndMakeVisible (*t);
        mirrorAtt = std::make_unique<APVTS::ButtonAttachment> (proc.apvts, "gsMirror", mirrorBtn);
        snapAtt = std::make_unique<APVTS::ButtonAttachment> (proc.apvts, "gsSnap", snapBtn);
        melAtt = std::make_unique<APVTS::ButtonAttachment> (proc.apvts, "gsMelEng", melBtn);
        playAtt = std::make_unique<APVTS::ButtonAttachment> (proc.apvts, "gsPlay", playBtn);
        for (auto* b : { &listenBtn, &diceBtn, &clearBtn, &viewStar, &viewFlower, &viewBoth, &resetViewBtn, &majBtn, &minBtn })
            addAndMakeVisible (*b);
        for (auto* b : { &viewStar, &viewFlower, &viewBoth, &majBtn, &minBtn })
        {
            b->setClickingTogglesState (false);
            b->setColour (juce::TextButton::buttonOnColourId, gold);
            b->setColour (juce::TextButton::textColourOnId, juce::Colours::black);
        }
        listenBtn.onClick = [this] { proc.gsAuditionPhrase(); };
        diceBtn.onClick = [this] { proc.gsVary(); chord = -1; repaint(); };
        clearBtn.onClick = [this] { proc.gsClear(); chord = -1; repaint(); };
        viewStar.onClick = [this] { setViewMode (0); };
        viewFlower.onClick = [this] { setViewMode (1); };
        viewBoth.onClick = [this] { setViewMode (2); };
        resetViewBtn.onClick = [this] { zoom = -1.0f; rot = 0.0f; pan = {}; repaint(); };
        majBtn.onClick = [this] { chordMinor = false; updateChordButtons(); repaint(); };
        minBtn.onClick = [this] { chordMinor = true; updateChordButtons(); repaint(); };
        for (int i = 0; i < 12; ++i)
        {
            auto& b = chordBtn[(size_t) i];
            b.setClickingTogglesState (false);
            b.setColour (juce::TextButton::buttonOnColourId, gold);
            b.setColour (juce::TextButton::textColourOnId, juce::Colours::black);
            b.onClick = [this, i] { pickChord (i); };
            addAndMakeVisible (b);
        }
        viewMode = juce::jlimit (0, 2, (int) proc.apvts.state.getProperty ("gsView", 2));
        mirrorBtn.setTooltip (juce::String::fromUTF8 ("Spiegelachse (senkrecht, Unisono–Tritonus): jede Linie wird gespiegelt. Musikalisch die Umkehrung um den Startton – Quinten werden Quarten, aufwärts wird abwärts, Dur wird Moll."));
        snapBtn.setTooltip (juce::String::fromUTF8 ("Aus = reine Geometrie (chromatisch). An = jeder Ton rastet auf die nächste Stufe der eingestellten Tonart (Grundton/Skala oben)."));
        melBtn.setTooltip (juce::String::fromUTF8 ("Die Geometrie-Phrase wird von der Melodie-Engine interpretiert – passend zur Akkordfolge und zum Profil der Seite MELODIE."));
        playBtn.setTooltip (juce::String::fromUTF8 ("An: Eine gehaltene Taste spielt die Geometrie-Phrase in Schleife. Die Taste ist der Grundton (transponiert alles)."));
        listenBtn.setTooltip (juce::String::fromUTF8 ("Die ganze Phrase einmal anhören (MIDI-Ausgang und Vorhören)."));
        diceBtn.setTooltip (juce::String::fromUTF8 ("Reproduzierbare Variation: 1–3 Linien mit Startpunkt aus einem Seed."));
        clearBtn.setTooltip (juce::String::fromUTF8 ("Alle Linien entfernen."));
        combineBox.setTooltip (juce::String::fromUTF8 ("Mehrere Linien: nacheinander (Frage/Antwort), gleichzeitig (mehrstimmig/Akkorde) oder verzahnt (Arpeggio)."));
        rhythmBox.setTooltip (juce::String::fromUTF8 ("Gerade = jeder Schritt ein Ton. Psy-Rollen = K-B-B-B (die Eins bleibt frei für die Kick). Punktiert = 3-3-2."));
        rootBox.setTooltip (juce::String::fromUTF8 ("Startton: Ton des Zentrums. Alle Zellen werden mit transponiert."));
        stepsKnob.setTooltip (juce::String::fromUTF8 ("Töne je Linie (Länge der Linie in Zellen)."));
        resetViewBtn.setTooltip (juce::String::fromUTF8 ("Ansicht zurücksetzen. Mausrad = zoomen, Ziehen = verschieben, Shift+Ziehen = drehen."));
        updateChordButtons();
        startTimerHz (10);
    }

    void resized() override
    {
        auto r = getLocalBounds();
        auto side = r.removeFromRight (300);
        r.removeFromRight (8);
        // Kopfzeile über dem Bild
        auto top = r.removeFromTop (26);
        viewStar.setBounds (top.removeFromLeft (70)); top.removeFromLeft (4);
        viewFlower.setBounds (top.removeFromLeft (70)); top.removeFromLeft (4);
        viewBoth.setBounds (top.removeFromLeft (70)); top.removeFromLeft (8);
        resetViewBtn.setBounds (top.removeFromLeft (90));
        infoRect = top.withTrimmedLeft (10);
        r.removeFromTop (4);
        // Akkord-Leiste unter dem Bild
        auto chords = r.removeFromBottom (26);
        r.removeFromBottom (4);
        majBtn.setBounds (chords.removeFromLeft (52)); chords.removeFromLeft (2);
        minBtn.setBounds (chords.removeFromLeft (52)); chords.removeFromLeft (6);
        const int cw = chords.getWidth() / 12;
        for (int i = 0; i < 12; ++i) chordBtn[(size_t) i].setBounds (chords.removeFromLeft (cw).reduced (1, 0));
        canvas = r;
        // rechte Spalte
        auto s = side;
        auto title = s.removeFromTop (16); seqTitle = title;
        for (int row = 0; row < 6; ++row)
        {
            auto line = s.removeFromTop (24);
            // links aufwärts (1..5 bzw. 0), rechts das Spiegelbild
            static const int leftE[6] = { 0, 1, 2, 3, 4, 5 };
            static const int rightE[6] = { 6, 11, 10, 9, 8, 7 };
            dirBtn[(size_t) leftE[row]].setBounds (line.removeFromLeft (line.getWidth() / 2).reduced (1, 1));
            dirBtn[(size_t) rightE[row]].setBounds (line.reduced (1, 1));
        }
        s.removeFromTop (8);
        auto row1 = s.removeFromTop (44);
        rootRect = row1.removeFromLeft (90); rootBox.setBounds (rootRect.withTrimmedTop (16));
        row1.removeFromLeft (6);
        rateRect = row1.removeFromLeft (80); rateBox.setBounds (rateRect.withTrimmedTop (16));
        row1.removeFromLeft (6);
        mirrorBtn.setBounds (row1.withTrimmedTop (16));
        s.removeFromTop (4);
        auto row2 = s.removeFromTop (44);
        combineRect = row2.removeFromLeft (row2.getWidth() / 2); combineBox.setBounds (combineRect.withTrimmedTop (16).withTrimmedRight (3));
        rhythmRect = row2; rhythmBox.setBounds (rhythmRect.withTrimmedTop (16).withTrimmedLeft (3));
        s.removeFromTop (4);
        auto knobs = s.removeFromTop (74);
        const int kw = knobs.getWidth() / 3;
        knobRects[0] = knobs.removeFromLeft (kw); stepsKnob.setBounds (knobRects[0].withTrimmedTop (14));
        knobRects[1] = knobs.removeFromLeft (kw); gateKnob.setBounds (knobRects[1].withTrimmedTop (14));
        knobRects[2] = knobs; octKnob.setBounds (knobRects[2].withTrimmedTop (14));
        s.removeFromTop (2);
        snapBtn.setBounds (s.removeFromTop (22));
        melBtn.setBounds (s.removeFromTop (22));
        playBtn.setBounds (s.removeFromTop (22));
        s.removeFromTop (6);
        auto btns = s.removeFromTop (28);
        const int bw = btns.getWidth() / 3;
        listenBtn.setBounds (btns.removeFromLeft (bw).reduced (2, 0));
        diceBtn.setBounds (btns.removeFromLeft (bw).reduced (2, 0));
        clearBtn.setBounds (btns.reduced (2, 0));
        s.removeFromTop (6);
        dragRect = s.removeFromTop (std::min (58, s.getHeight()));
        updateViewButtons();
    }

    void paint (juce::Graphics& g) override
    {
        const auto dim = Design::C::text.withAlpha (0.55f);
        g.setColour (dim);
        g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
        g.drawText (juce::String::fromUTF8 ("12 MUTTER-SEQUENZEN  ·  ↑ links, Spiegelbild rechts"), seqTitle, juce::Justification::centredLeft);
        g.setFont (juce::FontOptions (10.5f));
        g.drawText (juce::String::fromUTF8 ("Startton"), rootRect.withHeight (15), juce::Justification::centredLeft);
        g.drawText (juce::String::fromUTF8 ("Tempo"), rateRect.withHeight (15), juce::Justification::centredLeft);
        g.drawText (juce::String::fromUTF8 ("Linien kombinieren"), combineRect.withHeight (15), juce::Justification::centredLeft);
        g.drawText (juce::String::fromUTF8 ("Rhythmus"), rhythmRect.withHeight (15).withTrimmedLeft (3), juce::Justification::centredLeft);
        const char* kn[] = { "Töne", "Länge", "Oktave" };
        for (int i = 0; i < 3; ++i) g.drawText (juce::String::fromUTF8 (kn[i]), knobRects[(size_t) i].withHeight (14), juce::Justification::centred);
        // Ziehen-Feld
        g.setColour (gold.withAlpha (0.5f));
        g.drawRoundedRectangle (dragRect.toFloat().reduced (1.0f), 6.0f, 1.2f);
        g.setColour (Design::C::text.withAlpha (0.85f));
        g.setFont (juce::FontOptions (12.0f));
        g.drawFittedText (juce::String::fromUTF8 ("Geometrie-Phrase\nhierher ziehen → DAW"), dragRect, juce::Justification::centred, 2);
        // Info-Zeile
        g.setColour (dim);
        g.setFont (juce::FontOptions (11.0f));
        juce::String info = hoverText.isNotEmpty() ? hoverText : proc.gsInfo;
        if (info.isEmpty())
            info = juce::String::fromUTF8 ("Zelle anklicken = hören + Startpunkt · Mausrad = Zoom · Ziehen = verschieben · Shift+Ziehen = drehen");
        g.drawFittedText (info, infoRect, juce::Justification::centredLeft, 1);
        paintCanvas (g);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        dragging = false; dragStartPan = pan; dragStartRot = rot;
        if (dragRect.contains (e.getPosition())) return;
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragRect.contains (e.getMouseDownPosition()))
        {
            if (! exported && e.getDistanceFromDragStart() > 6)
            {
                exported = true;
                const auto f = proc.gsWriteMidi();
                if (f.existsAsFile()) juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
            }
            return;
        }
        if (! canvas.contains (e.getMouseDownPosition()) || e.getDistanceFromDragStart() < 4) return;
        dragging = true;
        if (e.mods.isShiftDown())
        {
            const auto c = canvas.getCentre().toFloat() + pan;
            const float a0 = std::atan2 (e.getMouseDownPosition().toFloat().y - c.y, e.getMouseDownPosition().toFloat().x - c.x);
            const float a1 = std::atan2 (e.position.y - c.y, e.position.x - c.x);
            rot = dragStartRot + (a1 - a0);
        }
        else pan = dragStartPan + (e.position - e.getMouseDownPosition().toFloat());
        repaint();
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        exported = false;
        if (dragging || ! canvas.contains (e.getPosition())) return;
        const auto h = cellAt (e.position);
        if (! psy::stargeo::locate (h).valid) return;
        proc.gsSetStart (h);
        // einzelne Zelle anhören
        const auto s = proc.gsSettings();
        int pcs[1] = { psy::stargeo::pcAt (h) }, pit[1] = { 60 };
        psy::stargeo::toPitches (pcs, 1, 0, s.root, s.lo, s.hi, pit);
        proc.gsAudition ({ { 0.0, 0.5, pit[0], 0.85f, 0 } });
        repaint();
    }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (canvas.contains (e.getPosition())) { zoom = -1.0f; rot = 0.0f; pan = {}; repaint(); }
    }
    void mouseMove (const juce::MouseEvent& e) override
    {
        juce::String t;
        if (canvas.contains (e.getPosition()))
        {
            const auto h = cellAt (e.position);
            const auto c = psy::stargeo::locate (h);
            if (c.valid)
                t = c.centre ? juce::String::fromUTF8 ("Zentrum · ") + noteName (0)
                             : juce::String::fromUTF8 ("Ton ") + noteName (c.pc) + juce::String::fromUTF8 ("  ·  Umlauf ") + juce::String (c.turn)
                               + juce::String::fromUTF8 ("  ·  Platz ") + juce::String (c.order + 1) + juce::String::fromUTF8 (" von 3600");
        }
        if (t != hoverText) { hoverText = t; repaint (infoRect); }
    }
    void mouseExit (const juce::MouseEvent&) override { if (hoverText.isNotEmpty()) { hoverText = {}; repaint (infoRect); } }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        if (! canvas.contains (e.getPosition())) return;
        const float before = currentZoom();
        const float after = juce::jlimit (fitZoom() * 0.7f, fitZoom() * 20.0f, before * std::pow (1.18f, w.deltaY * 6.0f));
        // um den Mauszeiger zoomen
        const auto c = canvas.getCentre().toFloat() + pan;
        pan += (e.position - c) * (1.0f - after / before);
        zoom = after;
        repaint();
    }

    // für Bildschirmaufnahmen/Tests: Zoom-Faktor relativ zur Gesamtansicht und Verschiebung in Pixel
    void zoomBy (float factor, juce::Point<float> panPx) { zoom = fitZoom() * factor; pan = panPx; repaint(); }

private:
    static juce::Colour dirColour (int e)
    {
        static const juce::uint32 c[12] = { 0xffeeeeee, 0xff9b6cff, 0xff6f7dff, 0xff2ec7d6, 0xff3ccf6a, 0xff3f8cff,
                                            0xfff4f4f4, 0xffff8a2a, 0xffff4b4b, 0xffff6a3d, 0xffffc23a, 0xfff2e04a };
        return juce::Colour (c[((e % 12) + 12) % 12]);
    }
    juce::String noteName (int pc) const
    {
        static const char* n[12] = { "C", "D\xE2\x99\xAD", "D", "E\xE2\x99\xAD", "E", "F", "G\xE2\x99\xAD", "G", "A\xE2\x99\xAD", "A", "B\xE2\x99\xAD", "B" };
        return juce::String::fromUTF8 (n[(((pc + proc.param ("gsRoot")) % 12) + 12) % 12]);
    }
    float fitZoom() const { return (float) std::min (canvas.getWidth(), canvas.getHeight()) * 0.5f / 70.0f; }
    float currentZoom() const { return zoom > 0.0f ? zoom : fitZoom(); }
    juce::Point<float> toScreen (psy::stargeo::Hex h) const
    {
        double x, y; psy::stargeo::toXY (h, x, y);
        return toScreen ((float) x, (float) y);
    }
    juce::Point<float> toScreen (float x, float y) const
    {
        const float z = currentZoom(), cs = std::cos (rot), sn = std::sin (rot);
        const auto c = canvas.getCentre().toFloat() + pan;
        return { c.x + z * (x * cs - y * sn), c.y + z * (x * sn + y * cs) };
    }
    psy::stargeo::Hex cellAt (juce::Point<float> p) const
    {
        const float z = currentZoom(), cs = std::cos (rot), sn = std::sin (rot);
        const auto c = canvas.getCentre().toFloat() + pan;
        const float dx = (p.x - c.x) / z, dy = (p.y - c.y) / z;
        return psy::stargeo::fromXY (dx * cs + dy * sn, -dx * sn + dy * cs);
    }
    void setViewMode (int m) { viewMode = m; proc.apvts.state.setProperty ("gsView", m, nullptr); updateViewButtons(); repaint(); }
    void updateViewButtons()
    {
        viewStar.setToggleState (viewMode == 0, juce::dontSendNotification);
        viewFlower.setToggleState (viewMode == 1, juce::dontSendNotification);
        viewBoth.setToggleState (viewMode == 2, juce::dontSendNotification);
    }
    void updateChordButtons()
    {
        majBtn.setToggleState (! chordMinor, juce::dontSendNotification);
        minBtn.setToggleState (chordMinor, juce::dontSendNotification);
        for (int i = 0; i < 12; ++i)
        {
            // Dur in Quinten-Reihenfolge, Moll in Quarten-Reihenfolge (relativ zum Startton)
            const int x = chordMinor ? (5 * i) % 12 : (7 * i) % 12;
            chordBtn[(size_t) i].setButtonText (noteName (x) + (chordMinor ? "m" : ""));
            chordBtn[(size_t) i].setToggleState (chord == i, juce::dontSendNotification);
        }
    }
    void pickChord (int i)
    {
        chord = (chord == i) ? -1 : i;
        updateChordButtons();
        if (chord >= 0)
        {
            const auto s = proc.gsSettings();
            const int x = chordMinor ? (5 * i) % 12 : (7 * i) % 12;
            const int base = 60 + 12 * juce::jlimit (-2, 2, proc.param ("gsOct")) + ((x + s.root) % 12);
            const int third = chordMinor ? 3 : 4;
            proc.gsAudition ({ { 0.0, 1.5, base, 0.8f, 0 }, { 0.0, 1.5, base + third, 0.75f, 0 }, { 0.0, 1.5, base + 7, 0.75f, 0 } });
        }
        repaint();
    }
    void toggleLine (int e)
    {
        bool had = false;
        for (auto& l : proc.gsLines) had |= l.dir == e && l.start == proc.gsStart;
        proc.gsToggleLine (e);
        if (! had)
        {
            auto s = proc.gsSettings(); s.combine = psy::stargeo::Sequential;
            proc.gsAudition (psy::stargeo::compose ({ { proc.gsStart, e } }, s).notes);
        }
        repaint();
    }

    void paintCanvas (juce::Graphics& g)
    {
        using namespace psy::stargeo;
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (canvas);
        g.setColour (juce::Colour (0xff07060a));
        g.fillRoundedRectangle (canvas.toFloat(), 8.0f);
        const float z = currentZoom();
        const bool star = viewMode != 1, flower = viewMode != 0;
        // Sternumriss (Umlauf 24)
        {
            juce::Path outline;
            for (int e = 0; e <= 12; ++e)
            {
                const auto pt = toScreen ((int) 24 * dir (e));
                if (e == 0) outline.startNewSubPath (pt); else outline.lineTo (pt);
            }
            g.setColour (gold.withAlpha (star ? 0.10f : 0.05f));
            g.fillPath (outline);
            g.setColour (gold.withAlpha (0.35f));
            g.strokePath (outline, juce::PathStrokeType (1.0f));
        }
        // Zellen
        std::set<std::pair<int, int>> lineCells;
        for (auto l : proc.gsLines)
        {
            if (proc.flag ("gsMirror")) { l.start = mirror (l.start); l.dir = mirrorDir (l.dir); }
            Hex cells[48]; int pcs[48];
            const int n = readLine (l.start, l.dir, proc.param ("gsSteps"), cells, pcs, 48);
            for (int i = 0; i < n; ++i) lineCells.insert ({ cells[i].q, cells[i].r });
        }
        if (star)
        {
            const float cellPx = z * 1.0f;   // Abstand Mitte–Ecke in Pixel
            const bool labels = cellPx >= 7.5f;
            juce::Path hexShape;
            if (cellPx >= 3.0f)
                for (int k = 0; k < 6; ++k)
                {
                    const float a = juce::MathConstants<float>::pi / 3.0f * (float) k + rot;
                    const juce::Point<float> pt (std::cos (a) * cellPx * 0.94f, std::sin (a) * cellPx * 0.94f);
                    if (k == 0) hexShape.startNewSubPath (pt); else hexShape.lineTo (pt);
                }
            hexShape.closeSubPath();
            g.setFont (juce::FontOptions (juce::jlimit (6.0f, 15.0f, cellPx * 0.85f), juce::Font::bold));
            for (int q = -72; q <= 72; ++q)
                for (int r = -72; r <= 72; ++r)
                {
                    const Hex h { q, r };
                    const auto c = locate (h);
                    if (! c.valid) continue;
                    const auto pt = toScreen (h);
                    if (! canvas.toFloat().expanded (cellPx * 2.0f).contains (pt)) continue;
                    const bool isC = c.pc == 0;
                    const bool onLine = lineCells.count ({ q, r }) > 0;
                    if (cellPx >= 3.0f)
                    {
                        g.setColour (isC ? gold.withAlpha (0.55f) : juce::Colour (0xff2a2114).withAlpha (onLine ? 1.0f : 0.85f));
                        g.fillPath (hexShape, juce::AffineTransform::translation (pt));
                        if (labels)
                        {
                            g.setColour (isC ? juce::Colours::black : gold.withAlpha (onLine ? 1.0f : 0.6f));
                            g.drawText (c.centre ? noteName (0) : noteName (c.pc), juce::Rectangle<float> (pt.x - cellPx, pt.y - cellPx * 0.6f, cellPx * 2.0f, cellPx * 1.2f),
                                        juce::Justification::centred, false);
                        }
                    }
                    else if (isC)
                    {
                        g.setColour (gold.withAlpha (0.6f));
                        g.fillEllipse (pt.x - 1.0f, pt.y - 1.0f, 2.0f, 2.0f);
                    }
                }
        }
        // Blume des Lebens: 19 Kreise, Radius 12 Umläufe, Mittelpunkte auf C; dazu der umschließende Kreis
        if (flower)
        {
            const float R = z * (float) (std::sqrt (3.0) * kFlowerRadius);
            g.setColour (gold.withAlpha (0.75f));
            for (auto h : flowerCentres())
            {
                const auto pt = toScreen (h);
                g.drawEllipse (pt.x - R, pt.y - R, 2.0f * R, 2.0f * R, 1.2f);
            }
            const auto c0 = toScreen (Hex {});
            g.setColour (gold.withAlpha (0.45f));
            g.drawEllipse (c0.x - 3.0f * R, c0.y - 3.0f * R, 6.0f * R, 6.0f * R, 1.4f);
            g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
            for (auto h : flowerCentres())
            {
                const auto pt = toScreen (h);
                g.setColour (gold.withAlpha (0.25f));
                g.fillEllipse (pt.x - 9.0f, pt.y - 9.0f, 18.0f, 18.0f);
                g.setColour (gold.brighter (0.4f));
                g.drawText (noteName (0), juce::Rectangle<float> (pt.x - 10.0f, pt.y - 8.0f, 20.0f, 16.0f), juce::Justification::centred, false);
            }
        }
        // Linien (Mutter-Sequenzen ab der Startzelle); gespiegelt: Original dünn, Spiegelbild kräftig
        const bool mir = proc.flag ("gsMirror");
        auto drawLine = [&] (Line l, float alpha, float width)
        {
            Hex cells[48]; int pcs[48];
            const int n = readLine (l.start, l.dir, proc.param ("gsSteps"), cells, pcs, 48);
            if (n <= 0) return;
            juce::Path p;
            for (int i = 0; i < n; ++i) { const auto pt = toScreen (cells[i]); if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt); }
            const auto col = dirColour (l.dir).withAlpha (alpha);
            g.setColour (col.withAlpha (alpha * 0.35f));
            g.strokePath (p, juce::PathStrokeType (width * 3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (col);
            g.strokePath (p, juce::PathStrokeType (width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            const float d = std::max (3.0f, std::min (9.0f, z * 0.9f));
            for (int i = 0; i < n; ++i)
            {
                const auto pt = toScreen (cells[i]);
                g.fillEllipse (pt.x - d * 0.5f, pt.y - d * 0.5f, d, d);
            }
        };
        for (auto& l : proc.gsLines)
        {
            if (mir) drawLine (l, 0.35f, 1.2f);
            Line m = l; if (mir) { m.start = mirror (l.start); m.dir = mirrorDir (l.dir); }
            drawLine (m, 1.0f, 2.2f);
        }
        if (mir)
        {
            // Spiegelachse (senkrecht durch das Zentrum)
            const auto a = toScreen ((int) 26 * dir (0)), b = toScreen ((int) 26 * dir (6));
            g.setColour (juce::Colours::white.withAlpha (0.5f));
            const float dash[] = { 6.0f, 5.0f };
            g.drawDashedLine (juce::Line<float> (a, b), dash, 2, 1.2f);
        }
        // Dreiklang (Dur auf dem Quinten-Strahl, Moll auf dem Quarten-Strahl)
        if (chord >= 0)
        {
            const int x = chordMinor ? (5 * chord) % 12 : (7 * chord) % 12;
            Hex c[3]; if (chordMinor) minorTriadCells (x, c); else majorTriadCells (x, c);
            juce::Path tri;
            tri.startNewSubPath (toScreen (c[0])); tri.lineTo (toScreen (c[1])); tri.lineTo (toScreen (c[2])); tri.closeSubPath();
            const auto col = chordMinor ? dirColour (5) : dirColour (7);
            g.setColour (col.withAlpha (0.25f)); g.fillPath (tri);
            g.setColour (col); g.strokePath (tri, juce::PathStrokeType (2.0f));
            // Strahl, auf dem die Akkorde liegen
            const auto r0 = toScreen (Hex {}), r1 = toScreen ((int) 24 * dir (chordMinor ? 5 : 7));
            g.setColour (col.withAlpha (0.35f));
            g.drawLine (juce::Line<float> (r0, r1), 1.0f);
            g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
            for (int k = 0; k < 3; ++k)
            {
                const auto pt = toScreen (c[k]);
                g.setColour (col); g.fillEllipse (pt.x - 6.0f, pt.y - 6.0f, 12.0f, 12.0f);
            }
            const auto lp = toScreen (c[0]);
            g.setColour (juce::Colours::white);
            g.drawText (noteName (x) + (chordMinor ? "m" : ""), juce::Rectangle<float> (lp.x + 8.0f, lp.y - 18.0f, 60.0f, 16.0f), juce::Justification::centredLeft, false);
        }
        // Startzelle
        {
            const auto pt = toScreen (proc.gsStart);
            const float rr = std::max (6.0f, z * 1.1f);
            g.setColour (juce::Colours::white);
            g.drawEllipse (pt.x - rr, pt.y - rr, 2.0f * rr, 2.0f * rr, 1.8f);
        }
        if (proc.gsLines.empty())
        {
            g.setColour (Design::C::text.withAlpha (0.7f));
            g.setFont (juce::FontOptions (13.0f));
            g.drawFittedText (juce::String::fromUTF8 ("Rechts eine Mutter-Sequenz wählen – oder WÜRFELN."), canvas.withTrimmedTop (canvas.getHeight() - 30), juce::Justification::centred, 1);
        }
    }

    void timerCallback() override
    {
        // Regler geändert -> Phrase neu berechnen (GUI-Thread), damit „Taste halten“ und Export immer aktuell sind
        int h = 17;
        for (auto* id : { "gsRoot", "gsSteps", "gsRate", "gsOct", "gsCombine", "gsRhythm", "gsMirror", "gsSnap", "gsMelEng", "root", "scale" })
            h = h * 31 + proc.param (id);
        h = h * 31 + (int) std::lround (proc.value ("gsGate") * 1000.0f);
        if (h != lastHash)
        {
            const bool first = lastHash == 0;
            lastHash = h;
            if (! first) proc.gsRebuild();
            updateChordButtons();
            repaint();
        }
        const int v = proc.gsUiVersion.load();
        if (v != lastVersion)
        {
            lastVersion = v;
            for (int e = 0; e < 12; ++e)
            {
                bool on = false;
                for (auto& l : proc.gsLines) on |= l.dir == e && l.start == proc.gsStart;
                dirBtn[(size_t) e].setToggleState (on, juce::dontSendNotification);
            }
            repaint();
        }
    }

    FractalKeysProcessor& proc;
    const juce::Colour gold { 0xffd9b25a };
    std::array<juce::TextButton, 12> dirBtn, chordBtn;
    juce::ComboBox rootBox, combineBox, rhythmBox, rateBox;
    juce::Slider stepsKnob, gateKnob, octKnob;
    juce::ToggleButton mirrorBtn { juce::String::fromUTF8 ("Spiegeln") }, snapBtn { juce::String::fromUTF8 ("In Tonart einrasten") },
                       melBtn { juce::String::fromUTF8 ("Melodie-Engine interpretiert") }, playBtn { juce::String::fromUTF8 ("Taste halten spielt (Taste = Grundton)") };
    juce::TextButton listenBtn { juce::String::fromUTF8 ("▶ ANHÖREN") }, diceBtn { juce::String::fromUTF8 ("WÜRFELN") }, clearBtn { juce::String::fromUTF8 ("LEEREN") },
                     viewStar { juce::String::fromUTF8 ("STERN") }, viewFlower { juce::String::fromUTF8 ("BLUME") }, viewBoth { juce::String::fromUTF8 ("BEIDES") },
                     resetViewBtn { juce::String::fromUTF8 ("Ansicht ⟲") }, majBtn { juce::String::fromUTF8 ("Dur") }, minBtn { juce::String::fromUTF8 ("Moll") };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> rootAtt, combineAtt, rhythmAtt, rateAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> stepsAtt, gateAtt, octAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> mirrorAtt, snapAtt, melAtt, playAtt;
    juce::Rectangle<int> canvas, infoRect, seqTitle, rootRect, rateRect, combineRect, rhythmRect, dragRect;
    std::array<juce::Rectangle<int>, 3> knobRects {};
    juce::Point<float> pan, dragStartPan;
    float zoom = -1.0f, rot = 0.0f, dragStartRot = 0.0f;
    int viewMode = 2, chord = -1, lastHash = 0, lastVersion = -1;
    bool chordMinor = false, dragging = false, exported = false;
    juce::String hoverText;
};
