#pragma once
// MELODIE-Seite, Ansicht IDEEN: 4 Melodie-Ideen zur Akkordfolge (Karten), große Ansicht der gewählten Idee mit Akkord-Spur,
// Stil · Spannung · Oktave · Akkorde mithören · Vorhören (Taste halten) · 4 NEUE IDEEN · VARIIEREN · Stern = behalten · Ziehen in die DAW.
#include "PluginProcessor.h"
#include "Design.h"

class IdeasView : public juce::Component, private juce::Timer
{
public:
    explicit IdeasView (FractalKeysProcessor& p) : proc (p)
    {
        using APVTS = juce::AudioProcessorValueTreeState;
        for (auto* n : psy::ideas::styleNames()) styleBox.addItem (juce::String::fromUTF8 (n), styleBox.getNumItems() + 1);
        styleAtt = std::make_unique<APVTS::ComboBoxAttachment> (proc.apvts, "ideaStyle", styleBox);
        for (auto* s : { &tension, &octave })
        {
            s->setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            s->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 60, 16);
            addAndMakeVisible (*s);
        }
        tensionAtt = std::make_unique<APVTS::SliderAttachment> (proc.apvts, "ideaTension", tension);
        octaveAtt = std::make_unique<APVTS::SliderAttachment> (proc.apvts, "ideaOct", octave);
        chordsAtt = std::make_unique<APVTS::ButtonAttachment> (proc.apvts, "ideaChords", chordsBtn);
        playAtt = std::make_unique<APVTS::ButtonAttachment> (proc.apvts, "ideaPlay", playBtn);
        for (auto* c : std::initializer_list<juce::Component*> { &styleBox, &chordsBtn, &playBtn, &newBtn, &varyBtn })
            addAndMakeVisible (*c);
        newBtn.onClick = [this] { proc.ideasGenerate(); repaint(); };
        varyBtn.onClick = [this] { proc.ideasVary(); repaint(); };
        styleBox.setTooltip (juce::String::fromUTF8 ("Charakter der Ideen: lange Töne, Achtel/Viertel oder rhythmische Sechzehntel."));
        tension.setTooltip (juce::String::fromUTF8 ("0 = auf den Zählzeiten nur Akkordtöne (ruhig) … 1 = mehr Durchgangs- und Spannungstöne."));
        octave.setTooltip (juce::String::fromUTF8 ("Lage der Melodie in Oktaven (auch beim Ziehen)."));
        chordsBtn.setTooltip (juce::String::fromUTF8 ("Beim Vorhören die Akkordfolge mitspielen (und beim Ziehen als zweite Spur)."));
        playBtn.setTooltip (juce::String::fromUTF8 ("An: Eine gehaltene Taste spielt die gewählte Idee in Schleife (statt der Live-Melodie)."));
        newBtn.setTooltip (juce::String::fromUTF8 ("4 neue Ideen zur Akkordfolge. Ideen mit Stern bleiben."));
        varyBtn.setTooltip (juce::String::fromUTF8 ("Gewählte Idee leicht verändern: gleicher Rhythmus, einige Töne anders, Schluss bleibt."));
        startTimerHz (15);
    }

    void resized() override
    {
        auto r = getLocalBounds();
        auto bar = r.removeFromTop (92);
        styleBox.setBounds (bar.removeFromLeft (260).withSizeKeepingCentre (260, 30).withY (bar.getY() + 26));
        bar.removeFromLeft (10);
        tension.setBounds (bar.removeFromLeft (80).withTrimmedTop (18));
        octave.setBounds (bar.removeFromLeft (80).withTrimmedTop (18));
        bar.removeFromLeft (10);
        auto tg = bar.removeFromLeft (220);
        chordsBtn.setBounds (tg.removeFromTop (46).removeFromBottom (24));
        playBtn.setBounds (tg.removeFromTop (28));
        auto dragArea = bar.removeFromRight (190).reduced (0, 8);
        dragRect = dragArea;
        bar.removeFromRight (10);
        auto bb = bar.removeFromRight (170);
        newBtn.setBounds (bb.removeFromTop (46).reduced (0, 6));
        varyBtn.setBounds (bb.removeFromTop (40).reduced (0, 4));
        r.removeFromTop (8);
        auto cards = r.removeFromTop (96);
        const int cw = (cards.getWidth() - 3 * 10) / 4;
        for (int i = 0; i < 4; ++i) { cardRect[(size_t) i] = cards.removeFromLeft (cw); cards.removeFromLeft (10); }
        r.removeFromTop (10);
        rollRect = r;
    }

    void paint (juce::Graphics& g) override
    {
        const auto accent = juce::Colour (0xffb48cff);
        const auto dim = Design::C::text.withAlpha (0.55f);
        g.setColour (dim);
        g.setFont (juce::FontOptions (11.0f));
        g.drawText (juce::String::fromUTF8 ("STIL"), styleBox.getBounds().translated (0, -18).withHeight (16), juce::Justification::centredLeft);
        g.drawText (juce::String::fromUTF8 ("Spannung"), tension.getBounds().translated (0, -17).withHeight (15), juce::Justification::centred);
        g.drawText (juce::String::fromUTF8 ("Oktave"), octave.getBounds().translated (0, -17).withHeight (15), juce::Justification::centred);
        // Ziehen-Feld
        g.setColour (Design::C::text.withAlpha (0.35f));
        g.drawRoundedRectangle (dragRect.toFloat().reduced (1.0f), 6.0f, 1.2f);
        g.setColour (Design::C::text.withAlpha (0.8f));
        g.setFont (juce::FontOptions (12.5f));
        g.drawFittedText (juce::String::fromUTF8 ("Gewählte Idee\nhierher ziehen → DAW"), dragRect, juce::Justification::centred, 2);

        std::vector<psy::Chord> prog; std::vector<double> lens;
        proc.ideaInputs (prog, lens);
        const auto& ideas = proc.ideas;
        if (ideas.empty() || std::all_of (ideas.begin(), ideas.end(), [] (const psy::ideas::Idea& i) { return i.notes.empty(); }))
        {
            g.setColour (dim);
            g.setFont (juce::FontOptions (14.0f));
            g.drawFittedText (juce::String::fromUTF8 (prog.empty()
                                  ? "Noch keine Akkordfolge – die Ideen entstehen über der Tonart. Drück „4 NEUE IDEEN“."
                                  : "Drück „4 NEUE IDEEN“: vier Melodien passend zu deiner Akkordfolge."),
                              rollRect.reduced (20), juce::Justification::centred, 3);
        }
        // Karten
        for (int i = 0; i < 4; ++i)
        {
            const auto c = cardRect[(size_t) i].toFloat();
            const bool sel = i == proc.ideaSel;
            g.setColour (sel ? accent.withAlpha (0.22f) : Design::C::text.withAlpha (0.05f));
            g.fillRoundedRectangle (c, 7.0f);
            g.setColour (sel ? accent : Design::C::text.withAlpha (0.25f));
            g.drawRoundedRectangle (c.reduced (0.5f), 7.0f, sel ? 1.8f : 1.0f);
            g.setColour (Design::C::text);
            g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
            g.drawText ("Idee " + juce::String (i + 1), c.reduced (10, 6).toNearestInt().removeFromTop (18), juce::Justification::centredLeft);
            const auto star = starRect (i);
            const bool fav = i < (int) proc.ideaFav.size() && proc.ideaFav[(size_t) i];
            g.setColour (fav ? juce::Colour (0xffffc857) : Design::C::text.withAlpha (0.35f));
            g.setFont (juce::FontOptions (18.0f));
            g.drawText (juce::String::fromUTF8 (fav ? "★" : "☆"), star, juce::Justification::centred);
            if (i < (int) ideas.size())
                drawMini (g, ideas[(size_t) i], c.reduced (10, 6).withTrimmedTop (22), sel ? accent : Design::C::text.withAlpha (0.7f));
        }
        // große Ansicht der gewählten Idee
        if (proc.ideaSel >= 0 && proc.ideaSel < (int) ideas.size() && ! ideas[(size_t) proc.ideaSel].notes.empty())
            drawRoll (g, ideas[(size_t) proc.ideaSel], prog, lens, accent);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        dragged = false;
        for (int i = 0; i < 4; ++i)
        {
            if (starRect (i).contains (e.getPosition())) { proc.ideasToggleFav (i); repaint(); return; }
            if (cardRect[(size_t) i].contains (e.getPosition())) { proc.ideasSelect (i); repaint(); return; }
        }
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragged || ! dragRect.contains (e.getMouseDownPosition()) || e.getDistanceFromDragStart() < 6) return;
        dragged = true;
        const auto f = proc.ideasWriteMidi (proc.ideaSel, proc.flag ("ideaChords"));
        if (f.existsAsFile()) juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
    }

private:
    juce::Rectangle<int> starRect (int i) const { return cardRect[(size_t) i].withTrimmedLeft (cardRect[(size_t) i].getWidth() - 30).removeFromTop (28); }

    static void drawMini (juce::Graphics& g, const psy::ideas::Idea& idea, juce::Rectangle<float> r, juce::Colour col)
    {
        if (idea.notes.empty() || idea.lengthBeats <= 0.0) return;
        int lo = 127, hi = 0; for (auto& n : idea.notes) { lo = std::min (lo, n.pitch); hi = std::max (hi, n.pitch); }
        const float span = (float) std::max (6, hi - lo + 2);
        g.setColour (col);
        for (auto& n : idea.notes)
        {
            const float x = r.getX() + (float) (n.start / idea.lengthBeats) * r.getWidth();
            const float w = std::max (2.0f, (float) (n.len / idea.lengthBeats) * r.getWidth());
            const float y = r.getBottom() - ((float) (n.pitch - lo + 1) / span) * r.getHeight();
            g.fillRoundedRectangle (x, y - 2.0f, w, 3.5f, 1.5f);
        }
    }

    void drawRoll (juce::Graphics& g, const psy::ideas::Idea& idea, const std::vector<psy::Chord>& prog, const std::vector<double>& lens, juce::Colour accent)
    {
        auto r = rollRect.toFloat();
        g.setColour (Design::C::text.withAlpha (0.04f));
        g.fillRoundedRectangle (r, 6.0f);
        auto lane = r.removeFromTop (24.0f);
        const double L = idea.lengthBeats;
        const int oct = 12 * juce::jlimit (-2, 2, proc.param ("ideaOct"));
        int lo = 127, hi = 0; for (auto& n : idea.notes) { lo = std::min (lo, n.pitch + oct); hi = std::max (hi, n.pitch + oct); }
        lo -= 2; hi += 2;
        const float rows = (float) std::max (12, hi - lo + 1);
        auto xAt = [&] (double b) { return r.getX() + (float) (b / L) * r.getWidth(); };
        // Akkord-Spur (Folge als Schleife)
        if (! prog.empty())
        {
            double t = 0.0; size_t i = 0;
            g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
            while (t < L - 1e-9 && i < 64)
            {
                const size_t k = i % prog.size();
                const double len = std::min (lens[k], L - t);
                const juce::Rectangle<float> cr (xAt (t) + 1.0f, lane.getY() + 2.0f, xAt (t + len) - xAt (t) - 2.0f, lane.getHeight() - 4.0f);
                g.setColour (accent.withAlpha (0.25f));
                g.fillRoundedRectangle (cr, 4.0f);
                g.setColour (Design::C::text);
                g.drawText (juce::String::fromUTF8 (psy::chordName (prog[k]).c_str()), cr.reduced (6.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft);
                t += len; ++i;
            }
        }
        // Takt- und Schlaglinien
        for (int b = 0; b <= (int) L; ++b)
        {
            g.setColour (Design::C::text.withAlpha (b % 4 == 0 ? 0.22f : 0.07f));
            g.drawVerticalLine ((int) xAt (b), r.getY(), r.getBottom());
        }
        // Noten mit Namen
        g.setFont (juce::FontOptions (10.5f));
        for (auto& n : idea.notes)
        {
            const int p = n.pitch + oct;
            const float y = r.getY() + (float) (hi - p) / rows * r.getHeight();
            const float h = std::max (6.0f, r.getHeight() / rows - 1.0f);
            const juce::Rectangle<float> nr (xAt (n.start) + 1.0f, y, std::max (4.0f, xAt (n.start + n.len) - xAt (n.start) - 1.0f), h);
            g.setColour (accent.withAlpha (0.35f + 0.6f * n.vel));
            g.fillRoundedRectangle (nr, 2.5f);
            if (nr.getWidth() > 22.0f)
            {
                g.setColour (juce::Colours::black.withAlpha (0.75f));
                g.drawText (juce::MidiMessage::getMidiNoteName (p, true, true, 3), nr.toNearestInt().reduced (3, 0), juce::Justification::centredLeft);
            }
        }
    }

    void timerCallback() override
    {
        const int v = proc.ideaUiVersion.load();
        if (v != lastVersion) { lastVersion = v; repaint(); }
    }

    FractalKeysProcessor& proc;
    juce::ComboBox styleBox;
    juce::Slider tension, octave;
    juce::ToggleButton chordsBtn { juce::String::fromUTF8 ("Akkorde mithören") }, playBtn { juce::String::fromUTF8 ("Vorhören (Taste halten)") };
    juce::TextButton newBtn { juce::String::fromUTF8 ("4 NEUE IDEEN") }, varyBtn { juce::String::fromUTF8 ("VARIIEREN") };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> styleAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> tensionAtt, octaveAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> chordsAtt, playAtt;
    std::array<juce::Rectangle<int>, 4> cardRect {};
    juce::Rectangle<int> rollRect, dragRect;
    bool dragged = false;
    int lastVersion = -1;
};
