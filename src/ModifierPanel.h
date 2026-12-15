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
        // Modus-Wahlschalter: AUS · WÜRFELN · LIVE (der aktive leuchtet)
        static const char* modeNames[] = { "AUS", "WÜRFELN", "LIVE" };
        static const char* modeTips[] = { "Aus: Längen und Velocity bleiben genau wie gezeichnet.",
                                          "Beim Würfeln: jeder Wurf bekommt neue Längen/Velocity aus Min..Max – danach bleiben sie so (sichtbar in der Pianoroll).",
                                          "Live: Längen/Velocity ändern sich bei jedem Durchlauf neu – live und im gezogenen MIDI-Clip." };
        for (int i = 0; i < 3; ++i)
        {
            auto& b = modeBtn[(size_t) i];
            b.setButtonText (juce::String::fromUTF8 (modeNames[i]));
            b.setTooltip (juce::String::fromUTF8 (modeTips[i]));
            b.setClickingTogglesState (false);
            b.setColour (juce::TextButton::buttonOnColourId, Design::activeSkin().led.darker (0.25f));
            b.setColour (juce::TextButton::textColourOnId, juce::Colour (0xff120a04));
            b.onClick = [this, i] { if (modeAtt != nullptr) modeAtt->setValueAsCompleteGesture ((float) i); };
            addAndMakeVisible (b);
        }
        if (auto* prm = proc.apvts.getParameter ("modMode"))
        {
            modeAtt = std::make_unique<juce::ParameterAttachment> (*prm, [this] (float v)
            {
                const int m = juce::roundToInt (v);
                for (int i = 0; i < 3; ++i) modeBtn[(size_t) i].setToggleState (i == m, juce::dontSendNotification);
                static const char* info[] = { "MIDI-Modifier AUS – Längen und Velocity wie gezeichnet.",
                                              "MIDI-Modifier BEIM WÜRFELN – ab dem nächsten Wurf neue Längen/Velocity, die dann bleiben.",
                                              "MIDI-Modifier LIVE – Längen/Velocity ändern sich bei jedem Durchlauf." };
                if (ready) changed (juce::String::fromUTF8 (info[juce::jlimit (0, 2, m)]));
                repaint();
            });
            modeAtt->sendInitialUpdate();
        }
        ready = true;

        dice.setButtonText (juce::String::fromUTF8 ("⚄"));
        dice.setTooltip (juce::String::fromUTF8 ("Zufall neu würfeln (gleiche Einstellungen, neue Werte)"));
        dice.onClick = [this]
        {
            proc.modSeed = (uint32_t) juce::Random::getSystemRandom().nextInt();
            if (proc.param ("modMode") == 1 && proc.regeneratePreview()) proc.commitPreview();   // Beim Würfeln: sofort neue Werte
            changed (juce::String::fromUTF8 ("MIDI-Modifier: neue Zufallswerte."));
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
        const int mode = proc.param ("modMode");
        const bool on = mode != 0;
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
        // Titel + LEDs über den Modus-Tasten
        g.setColour (on ? C::text : C::textDim);
        g.setFont (T::font (10.5f, true));
        g.drawText ("MIDI-MODIFIER", titleR, juce::Justification::centredLeft);
        for (int i = 0; i < 3; ++i)
        {
            const auto b = modeBtn[(size_t) i].getBounds().toFloat();
            HW::led (g, { b.getRight() - 6.0f, b.getY() + 5.0f }, 2.4f, i == mode && i != 0);
        }
        if (! on)
        {
            g.setColour (juce::Colour (0xff111214).withAlpha (0.35f));   // aus = sichtbar abgedunkelt
            g.fillRoundedRectangle (r.reduced (1.0f).withTrimmedTop ((float) modeBtn[0].getBottom() + 2.0f), 4.0f);
        }
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (6, 4);
        const int rowH = juce::jlimit (14, 22, (r.getHeight() - 12) / 9);
        auto top = r.removeFromTop (rowH);
        dice.setBounds (top.removeFromRight (rowH + 4));
        titleR = top;
        auto mr = r.removeFromTop (rowH + 2);
        const int bw = mr.getWidth() / 3;
        for (int i = 0; i < 3; ++i) modeBtn[(size_t) i].setBounds ((i < 2 ? mr.removeFromLeft (bw) : mr).reduced (1, 0));
        r.removeFromTop (3);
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
    juce::ToggleButton groove, snap;
    std::array<juce::TextButton, 3> modeBtn;
    std::unique_ptr<juce::ParameterAttachment> modeAtt;
    juce::Rectangle<int> titleR;
    bool ready = false;
    juce::TextButton dice;
    std::array<Slot, 2> slots;
    juce::Slider scatter;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> grooveAtt, snapAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> scatterAtt;
};
