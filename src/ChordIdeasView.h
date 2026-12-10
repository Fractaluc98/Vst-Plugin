#pragma once
// AKKORDE, Ansicht IDEEN: 4 Akkordfolgen als Karten (Charakter · Dunkelheit · Anzahl · Orgelpunkt), Stern = behalten,
// Klick = auswählen und hören, VARIIEREN, ÜBERNEHMEN (wird die Akkordfolge), Ziehen in die DAW (Akkorde + Bass).
// Große Ansicht der gewählten Folge mit Stufen, Funktion, Lage und Helligkeits-Kurve. Kern: src/core/ChordIdeas.h.
#include "PluginProcessor.h"
#include "Design.h"

class ChordIdeasView : public juce::Component, private juce::Timer
{
public:
    explicit ChordIdeasView (FractalKeysProcessor& p) : proc (p)
    {
        using APVTS = juce::AudioProcessorValueTreeState;
        for (auto* n : psy::chordideas::characterNames()) charBox.addItem (juce::String::fromUTF8 (n), charBox.getNumItems() + 1);
        countBox.addItem (juce::String::fromUTF8 ("4 Akkorde"), 1);
        countBox.addItem (juce::String::fromUTF8 ("8 Akkorde"), 2);
        charAtt = std::make_unique<APVTS::ComboBoxAttachment> (proc.apvts, "ciChar", charBox);
        countAtt = std::make_unique<APVTS::ComboBoxAttachment> (proc.apvts, "ciCount", countBox);
        dark.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        dark.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 60, 16);
        darkAtt = std::make_unique<APVTS::SliderAttachment> (proc.apvts, "ciDark", dark);
        pedalAtt = std::make_unique<APVTS::ButtonAttachment> (proc.apvts, "ciPedal", pedalBtn);
        for (auto* c : std::initializer_list<juce::Component*> { &charBox, &countBox, &dark, &pedalBtn, &newBtn, &varyBtn, &applyBtn })
            addAndMakeVisible (*c);
        newBtn.onClick = [this] { proc.cGenerate(); proc.cAudition (proc.cSel); repaint(); };
        varyBtn.onClick = [this] { proc.cVary(); repaint(); };
        applyBtn.onClick = [this] { proc.cApply(); applied = juce::Time::getMillisecondCounter(); repaint(); };
        charBox.setTooltip (juce::String::fromUTF8 ("Psytrance: dunkel, phrygische bII, Farben über dem Grundton. Hitech: kehrt ständig zum Grundton zurück, Quinten/Quarten. Darkpsy: verminderte und Tritonus-Spannung. Progressive: längere, offenere Bögen."));
        dark.setTooltip (juce::String::fromUTF8 ("0 = hell (Töne auf der Kreuz-Seite des Quintenkreises) … 1 = sehr dunkel (b-Seite: bII, bVI, Tritonus)."));
        countBox.setTooltip (juce::String::fromUTF8 ("Länge der Folgen."));
        pedalBtn.setTooltip (juce::String::fromUTF8 ("Orgelpunkt: Der Bass bleibt auf dem Grundton liegen, darüber wechseln die Farben – typisch für Psy und Hitech."));
        newBtn.setTooltip (juce::String::fromUTF8 ("4 neue Folgen (aus 96 Kandidaten die besten). Folgen mit Stern bleiben."));
        varyBtn.setTooltip (juce::String::fromUTF8 ("Gewählte Folge: einen Akkord austauschen, der Anfang bleibt."));
        applyBtn.setTooltip (juce::String::fromUTF8 ("Gewählte Folge wird deine Akkordfolge (Ansicht FOLGE)."));
        startTimerHz (10);
    }

    void resized() override
    {
        auto r = getLocalBounds();
        auto bar = r.removeFromTop (84);
        charRect = bar.removeFromLeft (200); charBox.setBounds (charRect.withTrimmedTop (22).withHeight (30));
        bar.removeFromLeft (10);
        darkRect = bar.removeFromLeft (84); dark.setBounds (darkRect.withTrimmedTop (16));
        bar.removeFromLeft (10);
        countRect = bar.removeFromLeft (130); countBox.setBounds (countRect.withTrimmedTop (22).withHeight (30));
        bar.removeFromLeft (10);
        pedalBtn.setBounds (bar.removeFromLeft (150).withTrimmedTop (24).withHeight (26));
        dragRect = bar.removeFromRight (170).reduced (0, 6);
        bar.removeFromRight (10);
        auto bb = bar.removeFromRight (160);
        newBtn.setBounds (bb.removeFromTop (42).reduced (0, 5));
        auto b2 = bb.removeFromTop (40).reduced (0, 4);
        varyBtn.setBounds (b2.removeFromLeft (b2.getWidth() / 2).withTrimmedRight (3));
        applyBtn.setBounds (b2.withTrimmedLeft (3));
        r.removeFromTop (8);
        auto cards = r.removeFromTop (110);
        const int cw = (cards.getWidth() - 3 * 10) / 4;
        for (int i = 0; i < 4; ++i) { cardRect[(size_t) i] = cards.removeFromLeft (cw); cards.removeFromLeft (10); }
        r.removeFromTop (10);
        bigRect = r;
    }

    void paint (juce::Graphics& g) override
    {
        const auto accent = juce::Colour (0xff5be39b);
        const auto dim = Design::C::text.withAlpha (0.55f);
        g.setColour (dim);
        g.setFont (juce::FontOptions (11.0f));
        g.drawText (juce::String::fromUTF8 ("CHARAKTER"), charRect.withHeight (16), juce::Justification::centredLeft);
        g.drawText (juce::String::fromUTF8 ("Dunkelheit"), darkRect.withHeight (15), juce::Justification::centred);
        g.drawText (juce::String::fromUTF8 ("Länge"), countRect.withHeight (16), juce::Justification::centredLeft);
        g.setColour (accent.withAlpha (0.45f));
        g.drawRoundedRectangle (dragRect.toFloat().reduced (1.0f), 6.0f, 1.2f);
        g.setColour (Design::C::text.withAlpha (0.85f));
        g.setFont (juce::FontOptions (12.0f));
        g.drawFittedText (juce::String::fromUTF8 ("Gewählte Folge\nhierher ziehen → DAW"), dragRect, juce::Justification::centred, 2);

        const auto& ideas = proc.cIdeas;
        const bool none = ideas.empty() || std::all_of (ideas.begin(), ideas.end(), [] (const psy::chordideas::Idea& d) { return d.chords.empty(); });
        if (none)
        {
            g.setColour (dim);
            g.setFont (juce::FontOptions (14.0f));
            g.drawFittedText (juce::String::fromUTF8 ("Charakter und Dunkelheit wählen, dann „4 NEUE FOLGEN“. Klick auf eine Karte = hören, ÜBERNEHMEN = wird deine Akkordfolge."),
                              bigRect.reduced (30), juce::Justification::centred, 3);
        }
        const int tonic = psy::posMod (proc.currentKey().root, 12);
        for (int i = 0; i < 4; ++i)
        {
            const auto c = cardRect[(size_t) i].toFloat();
            const bool sel = i == proc.cSel;
            g.setColour (sel ? accent.withAlpha (0.18f) : Design::C::text.withAlpha (0.05f));
            g.fillRoundedRectangle (c, 7.0f);
            g.setColour (sel ? accent : Design::C::text.withAlpha (0.25f));
            g.drawRoundedRectangle (c.reduced (0.5f), 7.0f, sel ? 1.8f : 1.0f);
            auto in = c.reduced (10, 6).toNearestInt();
            g.setColour (Design::C::text);
            g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
            g.drawText ("Folge " + juce::String (i + 1), in.removeFromTop (18), juce::Justification::centredLeft);
            const bool fav = proc.cFav[(size_t) i];
            g.setColour (fav ? juce::Colour (0xffffc857) : Design::C::text.withAlpha (0.35f));
            g.setFont (juce::FontOptions (18.0f));
            g.drawText (juce::String::fromUTF8 (fav ? "★" : "☆"), starRect (i), juce::Justification::centred);
            if (i >= (int) ideas.size() || ideas[(size_t) i].chords.empty()) continue;
            const auto& d = ideas[(size_t) i];
            juce::StringArray names;
            for (auto& ch : d.chords) names.add (chordLabel (ch));
            g.setColour (sel ? accent.brighter (0.3f) : Design::C::text);
            g.setFont (juce::FontOptions (d.chords.size() > 4 ? 12.0f : 15.0f, juce::Font::bold));
            g.drawFittedText (names.joinIntoString ("  "), in.removeFromTop (d.chords.size() > 4 ? 34 : 24), juce::Justification::centredLeft, 2);
            g.setColour (dim);
            g.setFont (juce::FontOptions (10.5f));
            g.drawFittedText (juce::String::fromUTF8 (d.why.c_str()), in, juce::Justification::topLeft, 3);
            juce::ignoreUnused (tonic);
        }
        if (proc.cSel >= 0 && proc.cSel < (int) ideas.size() && ! ideas[(size_t) proc.cSel].chords.empty())
            drawBig (g, ideas[(size_t) proc.cSel], tonic, accent);
        if (applied != 0 && juce::Time::getMillisecondCounter() - applied < 2500)
        {
            g.setColour (accent);
            g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
            g.drawText (juce::String::fromUTF8 ("✓ Übernommen – die Folge ist jetzt deine Akkordfolge (Ansicht FOLGE)."), bigRect.withTrimmedTop (bigRect.getHeight() - 22), juce::Justification::centred);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        dragged = false;
        for (int i = 0; i < 4; ++i)
        {
            if (starRect (i).contains (e.getPosition())) { proc.cToggleFav (i); repaint(); return; }
            if (cardRect[(size_t) i].contains (e.getPosition())) { proc.cSelect (i, true); repaint(); return; }
        }
        // Klick auf einen Akkord in der großen Ansicht = diesen Akkord hören
        for (size_t k = 0; k < chordRects.size(); ++k)
            if (chordRects[k].contains (e.getPosition()))
            {
                const auto vs = proc.cVoicings (proc.cSel);
                if (k < vs.size())
                {
                    std::vector<psy::stargeo::Note> n;
                    for (size_t j = 0; j < vs[k].size(); ++j) n.push_back ({ 0.0, 2.0, vs[k][j], 0.75f, 0 });
                    proc.gsAudition (n);
                }
                return;
            }
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragged || ! dragRect.contains (e.getMouseDownPosition()) || e.getDistanceFromDragStart() < 6) return;
        dragged = true;
        const auto f = proc.cWriteMidi (proc.cSel);
        if (f.existsAsFile()) juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
    }

private:
    juce::Rectangle<int> starRect (int i) const { return cardRect[(size_t) i].withTrimmedLeft (cardRect[(size_t) i].getWidth() - 30).removeFromTop (28); }

    static juce::String chordLabel (const psy::Chord& c) { return juce::String::fromUTF8 (psy::chordName (c).c_str()); }   // inkl. „/Bass“

    void drawBig (juce::Graphics& g, const psy::chordideas::Idea& d, int tonic, juce::Colour accent)
    {
        auto r = bigRect.toFloat();
        g.setColour (Design::C::text.withAlpha (0.04f));
        g.fillRoundedRectangle (r, 6.0f);
        r = r.reduced (10.0f, 8.0f);
        auto curve = r.removeFromBottom (std::min (90.0f, r.getHeight() * 0.35f));
        r.removeFromBottom (8.0f);
        const auto vs = proc.cVoicings (proc.cSel);
        const int n = (int) d.chords.size();
        const float w = r.getWidth() / (float) n;
        chordRects.clear();
        static const char* fn[] = { "Tonika", "Subdominante", "Dominante", "Farbe" };
        for (int i = 0; i < n; ++i)
        {
            auto cr = juce::Rectangle<float> (r.getX() + w * (float) i, r.getY(), w, r.getHeight()).reduced (4.0f, 0.0f);
            chordRects.push_back (cr.toNearestInt());
            const float b = psy::chordideas::brightness (d.chords[(size_t) i], tonic);
            const float t = juce::jlimit (0.0f, 1.0f, (b + 4.0f) / 7.0f);   // dunkel -> hell
            g.setColour (juce::Colour (0xff1b2a44).interpolatedWith (juce::Colour (0xff6a5a2a), t).withAlpha (0.85f));
            g.fillRoundedRectangle (cr, 6.0f);
            g.setColour (accent.withAlpha (0.5f));
            g.drawRoundedRectangle (cr, 6.0f, 1.0f);
            auto in = cr.reduced (8.0f, 6.0f).toNearestInt();
            g.setColour (juce::Colours::white);
            g.setFont (juce::FontOptions (n > 4 ? 17.0f : 22.0f, juce::Font::bold));
            g.drawFittedText (chordLabel (d.chords[(size_t) i]), in.removeFromTop (30), juce::Justification::centredLeft, 1);
            g.setColour (accent.brighter (0.2f));
            g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
            g.drawText (juce::String::fromUTF8 (psy::chordideas::roman (d.chords[(size_t) i], tonic).c_str()), in.removeFromTop (20), juce::Justification::centredLeft);
            g.setColour (Design::C::text.withAlpha (0.6f));
            g.setFont (juce::FontOptions (11.0f));
            g.drawText (juce::String::fromUTF8 (fn[(int) psy::chordscore::function (d.chords[(size_t) i], tonic)]), in.removeFromTop (16), juce::Justification::centredLeft);
            if ((size_t) i < vs.size())
            {
                juce::StringArray nn;
                for (int x : vs[(size_t) i]) nn.add (juce::MidiMessage::getMidiNoteName (x, true, true, 3));
                g.setColour (Design::C::text.withAlpha (0.8f));
                g.setFont (juce::FontOptions (11.5f));
                g.drawFittedText (nn.joinIntoString (" "), in.removeFromTop (34), juce::Justification::topLeft, 2);
            }
        }
        // Helligkeits-Kurve (oben hell, unten dunkel) mit Ziel-Linie des Reglers
        g.setColour (Design::C::text.withAlpha (0.05f));
        g.fillRoundedRectangle (curve, 5.0f);
        auto yAt = [&] (float b) { return curve.getBottom() - (juce::jlimit (-5.0f, 3.0f, b) + 5.0f) / 8.0f * curve.getHeight(); };
        const float target = psy::chordideas::targetBrightness (proc.value ("ciDark"));
        g.setColour (Design::C::text.withAlpha (0.3f));
        const float dash[] = { 4.0f, 4.0f };
        g.drawDashedLine (juce::Line<float> (curve.getX(), yAt (target), curve.getRight(), yAt (target)), dash, 2, 1.0f);
        juce::Path p;
        for (int i = 0; i < n; ++i)
        {
            const float x = curve.getX() + w * ((float) i + 0.5f);
            const float y = yAt (psy::chordideas::brightness (d.chords[(size_t) i], tonic));
            if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
            g.setColour (accent); g.fillEllipse (x - 4.0f, y - 4.0f, 8.0f, 8.0f);
        }
        g.strokePath (p, juce::PathStrokeType (2.0f));
        g.setColour (Design::C::text.withAlpha (0.55f));
        g.setFont (juce::FontOptions (10.5f));
        g.drawText (juce::String::fromUTF8 ("hell"), curve.toNearestInt().reduced (6, 2), juce::Justification::topLeft);
        g.drawText (juce::String::fromUTF8 ("dunkel"), curve.toNearestInt().reduced (6, 2), juce::Justification::bottomLeft);
        g.drawText (juce::String::fromUTF8 ("- - - Ziel (Regler Dunkelheit)"), curve.toNearestInt().reduced (6, 2), juce::Justification::topRight);
    }

    void timerCallback() override
    {
        // Tonart oder Orgelpunkt geändert -> gespeicherte Ideen mit der neuen Tonart neu bauen
        const int h = proc.param ("root") * 1000 + proc.param ("scale") * 10 + (proc.flag ("ciPedal") ? 1 : 0);
        if (h != lastKeyHash) { const bool first = lastKeyHash == -1; lastKeyHash = h; if (! first) proc.cRestore(); repaint(); }
        const int v = proc.cUiVersion.load();
        if (v != lastVersion) { lastVersion = v; repaint(); }
        if (applied != 0 && juce::Time::getMillisecondCounter() - applied < 3000) repaint();
    }

    FractalKeysProcessor& proc;
    juce::ComboBox charBox, countBox;
    juce::Slider dark;
    juce::ToggleButton pedalBtn { juce::String::fromUTF8 ("Orgelpunkt (Bass bleibt)") };
    juce::TextButton newBtn { juce::String::fromUTF8 ("4 NEUE FOLGEN") }, varyBtn { juce::String::fromUTF8 ("VARIIEREN") },
                     applyBtn { juce::String::fromUTF8 ("ÜBERNEHMEN") };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> charAtt, countAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> darkAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> pedalAtt;
    std::array<juce::Rectangle<int>, 4> cardRect {};
    std::vector<juce::Rectangle<int>> chordRects;
    juce::Rectangle<int> bigRect, dragRect, charRect, darkRect, countRect;
    bool dragged = false;
    int lastVersion = -1, lastKeyHash = -1;
    juce::uint32 applied = 0;
};
