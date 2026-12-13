#pragma once
// EVOLVE-Fenster (13.12.2026): flache Bassline fein variieren und über den Track aufbauen.
// Geöffnet über „EVOLVE“ in der Bassline-Leiste. Alle Einstellungen sind DAW-Parameter (bev…).
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include "Design.h"

class EvolvePanel : public juce::Component
{
public:
    explicit EvolvePanel (FractalKeysProcessor& p) : proc (p)
    {
        using U8 = juce::String;
        auto refresh = [this] { proc.setPattern (proc.getPattern(), false); if (onChanged) onChanged ({}); };   // Varianten neu berechnen
        auto combo = [this, refresh] (juce::ComboBox& c, const char* id, const char* tip)
        {
            if (auto* prm = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id)))
                c.addItemList (prm->choices, 1);
            c.setTooltip (U8::fromUTF8 (tip));
            addAndMakeVisible (c);
            cAtt.push_back (fkAttach<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, id, c));
            c.onChange = refresh;
        };
        auto slider = [this, refresh] (juce::Slider& s, const char* id, const char* tip)
        {
            s.setSliderStyle (juce::Slider::LinearHorizontal);
            s.setTextBoxStyle (juce::Slider::TextBoxRight, false, 34, 20);
            s.setTooltip (U8::fromUTF8 (tip));
            addAndMakeVisible (s);
            sAtt.push_back (fkAttach<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, s));
            s.onDragEnd = refresh;
        };
        auto sw = [this, refresh] (juce::ToggleButton& b, const char* id, const char* text, const char* tip)
        {
            b.setButtonText (U8::fromUTF8 (text)); b.setTooltip (U8::fromUTF8 (tip));
            addAndMakeVisible (b);
            bAtt.push_back (fkAttach<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, id, b));
            b.onClick = refresh;
        };
        slider (notesS, "bevNotes", "Wie viele Noten sich pro Stufe bewegen. 1 = ganz vorsichtig.");
        combo (moveC, "bevMove", "Wie weit eine Note sich bewegt: Halbton (ganz fein) bis Oktave.");
        combo (whereC, "bevWhere", "Welche Noten sich bewegen dürfen. Die erste Note jedes Beats (Grundton nach der Kick) und gesperrte Noten bleiben immer.");
        combo (dirC, "bevDir", "Richtung der Bewegung.");
        slider (growS, "bevGrow", "Aufbau: so viele Noten kommen pro weiterer Stufe dazu. 0 = jede Stufe gleich stark.");
        combo (holdC, "bevHold", "Wie oft jede Stufe wiederholt wird, bevor die nächste kommt.");
        sw (teaserSw, "bevTeaser", "Vorgeschmack", "Die letzte Wiederholung jeder Stufe kündigt die nächste an (1–2 Noten am Ende).");
        sw (onSw, "bevOn", "AUFBAU an", "An = „Entwicklung im Clip / live“ baut die Bassline Stufe für Stufe auf (mit diesen Einstellungen). Aus = bisherige Entwicklung.");
        sw (clipSw, "expEvolve", "im MIDI-Clip", "Der gezogene MIDI-Clip enthält die Entwicklung (Länge = Wiederholungen).");
        sw (liveSw, "liveEvolve", "live", "Beim Spielen entwickelt sich die Bassline von Durchlauf zu Durchlauf.");
        combo (loopsC, "expLoops", "Wiederholungen im MIDI-Clip – z. B. 16x für einen ganzen Part.");

        stepBtn.setButtonText (U8::fromUTF8 ("🎲 EVOLVE"));
        stepBtn.setTooltip (U8::fromUTF8 ("Eine kleine Variation auf die Bassline: genau so viele Noten, so weit und dort, wie oben eingestellt. Mehrmals drücken = nächste Stufe."));
        stepBtn.onClick = [this] { if (onChanged) onChanged (proc.bassEvolveStep (false)); };
        teaserBtn.setButtonText (U8::fromUTF8 ("Vorgeschmack"));
        teaserBtn.setTooltip (U8::fromUTF8 ("Nur 1–2 kleine Änderungen am Pattern-Ende – ein Hinweis darauf, was im nächsten Part passiert."));
        teaserBtn.onClick = [this] { if (onChanged) onChanged (proc.bassEvolveStep (true)); };
        baseBtn.setButtonText (U8::fromUTF8 ("↺ Zur Basis"));
        baseBtn.setTooltip (U8::fromUTF8 ("Die Bassline von vor dem ersten EVOLVE zurückholen."));
        baseBtn.onClick = [this] { if (onChanged) onChanged (proc.bassEvolveReset()); };
        for (auto* b : { &stepBtn, &teaserBtn, &baseBtn }) addAndMakeVisible (b);
        stepBtn.getProperties().set ("role", "primary");
        closeBtn.setButtonText (U8::fromUTF8 ("✕"));
        closeBtn.onClick = [this] { if (onClose) onClose(); };
        addAndMakeVisible (closeBtn);
    }

    std::function<void()> onClose;
    std::function<void (const juce::String&)> onChanged;   // Hinweis für die Kopfzeile (leer = nur neu zeichnen)

    void paint (juce::Graphics& g) override
    {
        using namespace Design;
        g.fillAll (juce::Colours::black.withAlpha (0.35f));
        g.setColour (juce::Colour (0xff15181f)); g.fillRoundedRectangle (panel.toFloat(), 10.0f);
        g.setColour (juce::Colour (0xff4fd1e0).withAlpha (0.8f)); g.drawRoundedRectangle (panel.toFloat().reduced (0.5f), 10.0f, 1.5f);
        g.setColour (C::text); g.setFont (juce::FontOptions (17.0f, juce::Font::bold));
        g.drawText (juce::String::fromUTF8 ("EVOLVE"), panel.getX() + 16, panel.getY() + 8, 90, 24, juce::Justification::centredLeft);
        g.setColour (C::textDim); g.setFont (juce::FontOptions (12.0f));
        g.drawText (juce::String::fromUTF8 ("Flach anfangen, Stück für Stück aufbauen. Gesperrte Noten (🔒) bleiben stehen."),
                    panel.getX() + 110, panel.getY() + 8, panel.getWidth() - 160, 24, juce::Justification::centredLeft);
        for (auto& sec : sections)
        {
            g.setColour (juce::Colour (0xff1d2129)); g.fillRoundedRectangle (sec.r.toFloat(), 7.0f);
            g.setColour (juce::Colour (0xff4fd1e0)); g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
            g.drawText (juce::String::fromUTF8 (sec.title), sec.r.reduced (10, 4).removeFromTop (18), juce::Justification::centredLeft);
        }
        g.setColour (C::text.withAlpha (0.8f)); g.setFont (juce::FontOptions (11.5f));
        for (auto& l : labels) g.drawText (juce::String::fromUTF8 (l.text), l.r, juce::Justification::centredLeft);
    }

    void resized() override
    {
        panel = getLocalBounds().withSizeKeepingCentre (std::min (getWidth() - 20, 760), std::min (getHeight() - 20, 270));
        sections.clear(); labels.clear();
        auto r = panel.reduced (12);
        auto top = r.removeFromTop (30);
        closeBtn.setBounds (top.removeFromRight (30).reduced (2));
        r.removeFromTop (6);
        const int gap = 10, w = (r.getWidth() - gap) / 2;
        auto s1 = r.removeFromLeft (w); r.removeFromLeft (gap);
        auto s2 = r;
        sections.push_back ({ s1, "FEIN WÜRFELN" });
        sections.push_back ({ s2, "AUFBAU ÜBER DEN TRACK" });
        auto row = [this] (juce::Rectangle<int>& a, const char* label, juce::Component& c)
        {
            auto line = a.removeFromTop (28);
            labels.push_back ({ line.removeFromLeft (118), label });
            c.setBounds (line.reduced (0, 3));
        };
        {
            auto a = s1.reduced (10, 6); a.removeFromTop (22);
            row (a, "Noten pro Stufe", notesS);
            row (a, "Wie weit", moveC);
            row (a, "Welche Noten", whereC);
            row (a, "Richtung", dirC);
            a.removeFromTop (6);
            auto b = a.removeFromTop (30);
            const int bw = (b.getWidth() - 8) / 3;
            stepBtn.setBounds (b.removeFromLeft (bw)); b.removeFromLeft (4);
            teaserBtn.setBounds (b.removeFromLeft (bw)); b.removeFromLeft (4);
            baseBtn.setBounds (b);
        }
        {
            auto a = s2.reduced (10, 6); a.removeFromTop (22);
            auto t = a.removeFromTop (28);
            onSw.setBounds (t.removeFromLeft (110)); teaserSw.setBounds (t);
            row (a, "Zuwachs pro Stufe", growS);
            row (a, "Wiederh. pro Stufe", holdC);
            row (a, "Clip-Länge", loopsC);
            auto e = a.removeFromTop (28);
            labels.push_back ({ e.removeFromLeft (118), "Entwicklung" });
            clipSw.setBounds (e.removeFromLeft (120)); liveSw.setBounds (e);
        }
    }

private:
    FractalKeysProcessor& proc;
    juce::Rectangle<int> panel;
    struct Section { juce::Rectangle<int> r; const char* title; };
    struct Label { juce::Rectangle<int> r; const char* text; };
    std::vector<Section> sections;
    std::vector<Label> labels;
    juce::Slider notesS, growS;
    juce::ComboBox moveC, whereC, dirC, holdC, loopsC;
    juce::ToggleButton teaserSw, onSw, clipSw, liveSw;
    juce::TextButton stepBtn, teaserBtn, baseBtn, closeBtn;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> sAtt;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>> cAtt;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> bAtt;
};
