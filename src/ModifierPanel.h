#pragma once
// MIDI-Modifier (15.12.) – rechts unter dem MIDI-Clip, aufgebaut wie die MIDI-Modifier in Cubase:
//   Kippschalter + LED (an/aus) · Random 1 und Random 2 (Ziel Länge/Velocity, Max/Min mit Pfeilen) · Groove · Raster 1/32 ·
//   Scatter (aus dem JAM-Fenster hierher, gleicher Parameter) · Würfel = Zufall neu.
// Wirkt nur auf die Ausgabe (live, Clip, Anzeige in der Pianoroll). Aus = exakt wie vorher.
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include "ParamTag.h"
#include "Design.h"

class ModifierPanel : public juce::Component
{
public:
    ModifierPanel (FractalKeysProcessor& p, std::function<void (const juce::String&)> info) : proc (p), onInfo (std::move (info))
    {
        using APVTS = juce::AudioProcessorValueTreeState;
        power.setButtonText ("MIDI-MODIFIER");
        powerAtt = fkAttach<APVTS::ButtonAttachment> (proc.apvts, "modOn", power);
        power.setTooltip (juce::String::fromUTF8 ("MIDI-Modifier an/aus – wirkt auf die Ausgabe (live und im Clip), das Pattern selbst bleibt unverändert."));
        power.onClick = [this] { changed (power.getToggleState() ? juce::String::fromUTF8 ("MIDI-Modifier an.") : juce::String::fromUTF8 ("MIDI-Modifier aus – Ausgabe wie gezeichnet.")); };
        addAndMakeVisible (power);

        dice.setButtonText (juce::String::fromUTF8 ("⚄"));
        dice.setTooltip (juce::String::fromUTF8 ("Zufall neu würfeln (gleiche Einstellungen, neue Werte)"));
        dice.onClick = [this]
        {
            proc.modSeed = (uint32_t) juce::Random::getSystemRandom().nextInt();
            changed (juce::String::fromUTF8 ("MIDI-Modifier: neu gewürfelt."));
        };
        addAndMakeVisible (dice);

        for (int k = 0; k < 2; ++k)
        {
            const juce::String n (k + 1);
            auto& sl = slots[(size_t) k];
            sl.target.addItemList ({ "Aus", juce::String::fromUTF8 ("Länge"), "Velocity" }, 1);
            sl.targetAtt = fkAttach<APVTS::ComboBoxAttachment> (proc.apvts, "mod" + n + "T", sl.target);
            sl.target.onChange = [this] { changed ({}); };
            addAndMakeVisible (sl.target);
            for (auto* s : { &sl.maxS, &sl.minS })
            {
                s->setSliderStyle (juce::Slider::IncDecButtons);
                s->setIncDecButtonsMode (juce::Slider::incDecButtonsDraggable_Vertical);
                s->setTextBoxStyle (juce::Slider::TextBoxLeft, false, 44, 18);
                s->onValueChange = [this] { changed ({}); };
                addAndMakeVisible (*s);
            }
            sl.maxAtt = fkAttach<APVTS::SliderAttachment> (proc.apvts, "mod" + n + "Max", sl.maxS);
            sl.minAtt = fkAttach<APVTS::SliderAttachment> (proc.apvts, "mod" + n + "Min", sl.minS);
            sl.maxS.setTooltip (juce::String::fromUTF8 ("Max. Wert: Länge in Ticks (120 = eine Sechzehntel) bzw. Velocity, -120 … +120"));
            sl.minS.setTooltip (juce::String::fromUTF8 ("Min. Wert: Länge in Ticks (120 = eine Sechzehntel) bzw. Velocity, -120 … +120"));
        }

        groove.setButtonText ("Groove");
        grooveAtt = fkAttach<APVTS::ButtonAttachment> (proc.apvts, "modGroove", groove);
        groove.setTooltip (juce::String::fromUTF8 ("Groove: auf dem Beat eher Max, die Sechzehntel dazwischen eher Min – statt reinem Zufall."));
        groove.onClick = [this] { changed ({}); };
        addAndMakeVisible (groove);

        snap.setButtonText ("1/32");
        snapAtt = fkAttach<APVTS::ButtonAttachment> (proc.apvts, "lenSnap32", snap);
        snap.setTooltip (juce::String::fromUTF8 ("Raster 1/32: Notenlänge rastet beim Ziehen, Mausrad und Staccato auf Zweiunddreißigstel ein."));
        snap.onClick = [this] { proc.regeneratePreview(); changed (snap.getToggleState() ? juce::String::fromUTF8 ("Raster 1/32 an: Längen rasten auf Zweiunddreißigstel ein.")
                                                                                      : juce::String::fromUTF8 ("Raster 1/32 aus.")); };
        addAndMakeVisible (snap);

        scatter.setSliderStyle (juce::Slider::LinearBar);
        scatter.setTextBoxIsEditable (false);
        scatterAtt = fkAttach<APVTS::SliderAttachment> (proc.apvts, "jamScatter", scatter);
        scatter.textFromValueFunction = [] (double v) { return "Scatter " + juce::String (juce::roundToInt (v * 40.0)) + " ms"; };
        scatter.updateText();
        scatter.setTooltip (juce::String::fromUTF8 ("Scatter: Noten leicht verzögert (bis 40 ms) – lockerer, menschlicher. Wirkt auf alle Seiten."));
        addAndMakeVisible (scatter);
    }

    void paint (juce::Graphics& g) override
    {
        using namespace Design;
        const auto r = getLocalBounds().toFloat();
        const bool on = proc.flag ("modOn");
        HW::inset (g, r, 4.0f, juce::Colour (0xff111214));
        g.setColour ((on ? activeSkin().led : C::borderStrong).withAlpha (on ? 0.55f : 1.0f));
        g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, on ? 1.4f : 1.0f);
        g.setFont (T::font (10.5f, true));
        for (int k = 0; k < 2; ++k)
        {
            const auto& sl = slots[(size_t) k];
            if (sl.header.isEmpty()) continue;
            g.setColour (on ? C::play : C::textDim);
            g.drawText ("RANDOM " + juce::String (k + 1), sl.header, juce::Justification::centredLeft);
            g.setColour (C::textDim);
            g.setFont (T::font (10.5f));
            g.drawText ("Max", sl.maxL, juce::Justification::centredLeft);
            g.drawText ("Min", sl.minL, juce::Justification::centredLeft);
            g.setFont (T::font (10.5f, true));
        }
        if (! getLocalBounds().isEmpty() && ! on)
        {
            g.setColour (juce::Colour (0xff111214).withAlpha (0.35f));   // aus = sichtbar abgedunkelt
            g.fillRoundedRectangle (r.reduced (1.0f).withTrimmedTop ((float) power.getBottom()), 4.0f);
        }
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (6, 4);
        const int rowH = juce::jlimit (15, 22, (r.getHeight() - 8) / 8);
        auto top = r.removeFromTop (rowH + 2);
        dice.setBounds (top.removeFromRight (rowH + 4));
        power.setBounds (top);
        r.removeFromTop (2);
        for (auto& sl : slots)
        {
            auto h = r.removeFromTop (rowH);
            sl.header = h.removeFromLeft (h.getWidth() / 2 - 2);
            h.removeFromLeft (4);
            sl.target.setBounds (h);
            auto mm = r.removeFromTop (rowH);
            const int half = mm.getWidth() / 2;
            auto a = mm.removeFromLeft (half - 2), b = mm.withTrimmedLeft (2);
            sl.maxL = a.removeFromLeft (26); sl.maxS.setBounds (a);
            sl.minL = b.removeFromLeft (24); sl.minS.setBounds (b);
            r.removeFromTop (2);
        }
        auto opt = r.removeFromTop (rowH);
        groove.setBounds (opt.removeFromLeft (opt.getWidth() / 2));
        snap.setBounds (opt);
        r.removeFromTop (2);
        scatter.setBounds (r.removeFromTop (rowH));
    }

private:
    void changed (const juce::String& msg)
    {
        if (onInfo) onInfo (msg);
        repaint();
    }

    struct Slot
    {
        juce::ComboBox target;
        juce::Slider maxS, minS;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> targetAtt;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> maxAtt, minAtt;
        juce::Rectangle<int> header, maxL, minL;
    };
    FractalKeysProcessor& proc;
    std::function<void (const juce::String&)> onInfo;
    juce::ToggleButton power, groove, snap;
    juce::TextButton dice;
    std::array<Slot, 2> slots;
    juce::Slider scatter;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> powerAtt, grooveAtt, snapAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> scatterAtt;
};
