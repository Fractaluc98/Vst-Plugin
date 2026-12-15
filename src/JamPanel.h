#pragma once
// JAM-Fenster (12.12.): Ideen aus Rhythmizer 5 / R-Konnekt / RK-Cell in FractalKeys.
// Wird über „JAM“ in der unteren Leiste geöffnet (gilt für alle Seiten), verschiebbar an der Titelzeile.
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include "Design.h"

class JamPanel : public juce::Component, private juce::Timer
{
public:
    explicit JamPanel (FractalKeysProcessor& p) : proc (p)
    {
        using U8 = juce::String;
        auto knob = [this] (juce::Slider& s, const char* id, const char* tip)
        {
            s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            s.setTooltip (U8::fromUTF8 (tip));
            s.onValueChange = [this] { repaint(); };
            addAndMakeVisible (s);
            sAtt.push_back (fkAttach<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, s));
        };
        auto sw = [this] (juce::ToggleButton& b, const char* id, const char* text, const char* tip)
        {
            b.setButtonText (U8::fromUTF8 (text)); b.setTooltip (U8::fromUTF8 (tip));
            addAndMakeVisible (b);
            bAtt.push_back (fkAttach<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, id, b));
        };
        auto combo = [this] (juce::ComboBox& c, const char* id, const char* tip)
        {
            if (auto* prm = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id)))
                c.addItemList (prm->choices, 1);
            c.setTooltip (U8::fromUTF8 (tip));
            addAndMakeVisible (c);
            cAtt.push_back (fkAttach<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, id, c));
        };
        sw (loopSw, "jamLoop", "LOOP festhalten",
            "Hält die letzten Takte fest, die FractalKeys gespielt hat, und wiederholt sie, solange LOOP an ist. Aus = es geht live weiter.");
        combo (loopLen, "jamLoopLen", "Wie viel festgehalten wird.");
        knob (glitchK, "jamGlitch", "MIDI-Glitch: auf dem 16tel-Raster zufällig schnelle Wiederholungen der klingenden Noten. Wenig = sauber im Raster, viel = wilder (Triolen, 64tel).");
        knob (scatterK, "jamScatter", "Scatter: Noten leicht verzögert (bis 40 ms) – lockerer, menschlicher.");
        knob (jumpK, "jamJump", "Tonsprünge: einzelne Noten springen zufällig (Oktave / Quinte).");
        combo (jumpMode, "jamJumpMode", "Wohin die Tonsprünge gehen.");
        sw (ccSw, "jamCcOn", "CC-ZUFALL an",
            "Schickt zufällige Controller-Werte im Raster an den Synth (z. B. CC 74 = Filter bei Serum per MIDI Learn bzw. im geladenen Instrument).");
        combo (ccNum, "jamCcNum", "Welcher Controller.");
        combo (ccRate, "jamCcRate", "Wie oft ein neuer Wert kommt.");
        knob (ccAmt, "jamCcAmt", "Stärke: wie weit die Werte streuen.");
        knob (ccBase, "jamCcBase", "Mitte: um welchen Wert herum.");
        knob (ccGlide, "jamCcGlide", "Gleiten: weich zum nächsten Wert (0 = springt).");
        knob (aGlitchK, "jamAGlitch", "Audio-Glitch (nur Klang aus dem Plugin: geladenes Instrument / Vorhören): kurze Stücke werden im Raster wiederholt (Stutter). Viel = auch halbe/doppelte Tonhöhe.");
        knob (panK, "jamPan", "Pan-Jitter: jede 16tel eine neue Stereo-Position (nur Klang aus dem Plugin).");
        for (int m = 0; m < 4; ++m)
        {
            const std::string id = "jamM" + std::to_string (m + 1);
            macroK[(size_t) m].onValueChange = [this] { repaint(); };
            knob (macroK[(size_t) m], id.c_str(), "Makro: steuert den gewählten Parameter des geladenen Instruments (Ziel darunter wählen). Automatisierbar in der DAW.");
            auto& b = macroBtn[(size_t) m];
            b.setTooltip (U8::fromUTF8 ("Parameter des geladenen Instruments für dieses Makro wählen."));
            b.onClick = [this, m] { chooseMacroTarget (m); };
            addAndMakeVisible (b);
        }
        closeBtn.setButtonText (U8::fromUTF8 ("✕"));
        closeBtn.onClick = [this] { if (onClose) onClose(); };
        addAndMakeVisible (closeBtn);
        updateMacroNames();
        startTimerHz (5);
    }

    std::function<void()> onClose;

    void paint (juce::Graphics& g) override
    {
        using namespace Design;
        g.fillAll (juce::Colours::black.withAlpha (0.35f));
        g.setColour (juce::Colour (0xff15181f)); g.fillRoundedRectangle (panel.toFloat(), 10.0f);
        g.setColour (juce::Colour (0xffff7a3d).withAlpha (0.8f)); g.drawRoundedRectangle (panel.toFloat().reduced (0.5f), 10.0f, 1.5f);
        g.setColour (C::text); g.setFont (juce::FontOptions (17.0f, juce::Font::bold));
        g.drawText (juce::String::fromUTF8 ("JAM"), panel.getX() + 16, panel.getY() + 8, 80, 24, juce::Justification::centredLeft);
        g.setColour (C::textDim); g.setFont (juce::FontOptions (12.0f));
        g.drawText (juce::String::fromUTF8 ("Eine Taste halten, Regler drehen – gilt für alle Seiten. Alles auf 0/aus = Klang wie vorher."),
                    panel.getX() + 70, panel.getY() + 8, panel.getWidth() - 140, 24, juce::Justification::centredLeft);
        for (auto& sec : sections)
        {
            g.setColour (juce::Colour (0xff1d2129)); g.fillRoundedRectangle (sec.r.toFloat(), 7.0f);
            g.setColour (juce::Colour (0xffff7a3d)); g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
            g.drawText (juce::String::fromUTF8 (sec.title), sec.r.reduced (10, 4).removeFromTop (18), juce::Justification::centredLeft);
            if (sec.note != nullptr)
            {
                g.setColour (C::textDim.withAlpha (0.8f)); g.setFont (juce::FontOptions (10.5f));
                g.drawFittedText (juce::String::fromUTF8 (sec.note), sec.r.reduced (10, 4).removeFromBottom (16), juce::Justification::centredLeft, 1);
            }
        }
        g.setColour (C::text.withAlpha (0.8f)); g.setFont (juce::FontOptions (11.0f));
        for (auto& l : labels)
        {
            g.setColour (C::text.withAlpha (0.8f)); g.setFont (juce::FontOptions (11.0f));
            g.drawText (juce::String::fromUTF8 (l.text), l.r.withHeight (15), juce::Justification::centredTop);
            g.setColour (juce::Colour (0xff4fd1e0)); g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
            g.drawText (juce::String ((int) std::lround (l.s->getValue() * 100.0)) + "%", l.r.withTrimmedTop (15), juce::Justification::centredTop);
        }
        if (proc.jamLooping())
        {
            g.setColour (juce::Colour (0xff34c759)); g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
            g.drawText (juce::String::fromUTF8 ("● LOOP LÄUFT"), loopInfo, juce::Justification::centredLeft);
        }
    }

    void resized() override
    {
        panel = getLocalBounds().withSizeKeepingCentre (std::min (getWidth() - 20, 980), std::min (getHeight() - 20, 300));
        const int mx = (getWidth() - panel.getWidth()) / 2, my = (getHeight() - panel.getHeight()) / 2;
        dragOff.x = juce::jlimit (-mx, mx, dragOff.x); dragOff.y = juce::jlimit (-my, my, dragOff.y);
        panel.translate (dragOff.x, dragOff.y);
        sections.clear(); labels.clear();
        auto r = panel.reduced (12);
        auto top = r.removeFromTop (30);
        closeBtn.setBounds (top.removeFromRight (30).reduced (2));
        r.removeFromTop (6);
        const int gap = 10;
        const int w = (r.getWidth() - 3 * gap) / 4;
        auto s1 = r.removeFromLeft (w); r.removeFromLeft (gap);
        auto s2 = r.removeFromLeft (w); r.removeFromLeft (gap);
        auto s3 = r.removeFromLeft (w); r.removeFromLeft (gap);
        auto s4 = r;
        sections.push_back ({ s1, "MIDI-JAM", nullptr });
        sections.push_back ({ s2, "CC-ZUFALL  →  SYNTH", nullptr });
        sections.push_back ({ s3, "INSTRUMENT-JAM", "wirkt auf den Klang aus dem Plugin" });
        sections.push_back ({ s4, "MAKROS  →  INSTRUMENT", "Ziel = Parameter des geladenen Instruments" });
        auto knobRow = [this] (juce::Rectangle<int> row, std::initializer_list<std::pair<juce::Slider*, const char*>> ks)
        {
            const int kw = row.getWidth() / (int) ks.size();
            for (auto& k : ks)
            {
                auto c = row.removeFromLeft (kw);
                k.first->setBounds (c.removeFromTop (std::min (c.getHeight() - 30, 58)).withSizeKeepingCentre (54, 54));
                labels.push_back ({ c.removeFromTop (30), k.second, k.first });
            }
        };
        {   // MIDI-JAM
            auto a = s1.reduced (10, 6); a.removeFromTop (22);
            loopSw.setBounds (a.removeFromTop (26));
            auto lr = a.removeFromTop (26);
            loopLen.setBounds (lr.removeFromLeft (110).reduced (0, 2));
            loopInfo = lr.withTrimmedLeft (8);
            a.removeFromTop (12);
            knobRow (a.removeFromTop (88), { { &glitchK, "MIDI-Glitch" }, { &jumpK, "Tonsprünge" } });   // 15.12.: Scatter ist jetzt im MIDI-Modifier
            scatterK.setVisible (false);
            jumpMode.setBounds (a.removeFromTop (26).removeFromRight (a.getWidth() / 2 + 20).reduced (0, 2));
        }
        {   // CC
            auto a = s2.reduced (10, 6); a.removeFromTop (22);
            ccSw.setBounds (a.removeFromTop (26));
            auto row = a.removeFromTop (28);
            ccNum.setBounds (row.removeFromLeft (row.getWidth() * 3 / 5).reduced (0, 2)); row.removeFromLeft (4);
            ccRate.setBounds (row.reduced (0, 2));
            a.removeFromTop (12);
            knobRow (a.removeFromTop (88), { { &ccAmt, "Stärke" }, { &ccBase, "Mitte" }, { &ccGlide, "Gleiten" } });
        }
        {   // Instrument-Jam
            auto a = s3.reduced (10, 6); a.removeFromTop (22);
            a.removeFromTop (54);
            knobRow (a.removeFromTop (88), { { &aGlitchK, "Audio-Glitch" }, { &panK, "Pan-Jitter" } });
        }
        {   // Makros
            auto a = s4.reduced (10, 6); a.removeFromTop (26);
            auto row = a.removeFromTop (150);
            const int kw = row.getWidth() / 2;
            for (int m = 0; m < 4; ++m)
            {
                auto c = juce::Rectangle<int> (row.getX() + (m % 2) * kw, row.getY() + (m / 2) * 75, kw, 75);
                macroK[(size_t) m].setBounds (c.removeFromTop (46).withSizeKeepingCentre (44, 44));
                macroBtn[(size_t) m].setBounds (c.removeFromTop (24).reduced (3, 0));
            }
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        dragging = false;
        if (! panel.contains (e.getPosition())) { if (onClose) onClose(); return; }
        if (e.getPosition().y < panel.getY() + 36) { dragging = true; dragStart = dragOff; }
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! dragging) return;
        dragOff = dragStart + e.getOffsetFromDragStart();
        resized(); repaint();
    }

private:
    void timerCallback() override { updateMacroNames(); repaint (loopInfo); }
    void updateMacroNames()
    {
        for (int m = 0; m < 4; ++m)
        {
            const int idx = proc.host.macroTargetOf (m);
            auto t = juce::String::fromUTF8 ("M") + juce::String (m + 1) + ": "
                     + (! proc.host.hasInstrument() ? juce::String::fromUTF8 ("kein Instrument")
                        : idx < 0 ? juce::String::fromUTF8 ("Ziel ▾") : proc.host.parameterName (idx));
            if (macroBtn[(size_t) m].getButtonText() != t) macroBtn[(size_t) m].setButtonText (t);
        }
    }
    void chooseMacroTarget (int m)
    {
        if (! proc.host.hasInstrument())
        {
            juce::PopupMenu info;
            info.addItem (1, juce::String::fromUTF8 ("Erst oben bei INSTRUMENT ein Instrument laden (z. B. Serum)."), false);
            info.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&macroBtn[(size_t) m]));
            return;
        }
        const auto names = proc.host.parameterNames();
        juce::PopupMenu menu;
        menu.addItem (1, juce::String::fromUTF8 ("— kein Ziel —"), true, proc.host.macroTargetOf (m) < 0);
        // lange Listen (Serum: Hunderte) in Blöcke zu 40 teilen
        const int per = 40;
        for (int b = 0; b * per < names.size(); ++b)
        {
            juce::PopupMenu sub;
            for (int i = b * per; i < std::min (names.size(), (b + 1) * per); ++i)
                sub.addItem (100 + i, names[i].isEmpty() ? juce::String (i) : names[i], true, proc.host.macroTargetOf (m) == i);
            if (names.size() <= per) { menu.addSubMenu (juce::String::fromUTF8 ("Parameter"), sub); break; }
            menu.addSubMenu (names[b * per] + juce::String::fromUTF8 (" … ") + names[std::min (names.size(), (b + 1) * per) - 1], sub);
        }
        juce::Component::SafePointer<JamPanel> self (this);
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&macroBtn[(size_t) m]), [self, m] (int r)
        {
            if (self == nullptr || r <= 0) return;
            self->proc.setJamMacroTarget (m, r == 1 ? -1 : r - 100);
            self->updateMacroNames();
        });
    }

    struct Section { juce::Rectangle<int> r; const char* title; const char* note; };
    struct Label { juce::Rectangle<int> r; const char* text; juce::Slider* s; };
    FractalKeysProcessor& proc;
    juce::Rectangle<int> panel, loopInfo;
    juce::Point<int> dragOff, dragStart;
    bool dragging = false;
    std::vector<Section> sections;
    std::vector<Label> labels;
    juce::ToggleButton loopSw, ccSw;
    juce::ComboBox loopLen, jumpMode, ccNum, ccRate;
    juce::Slider glitchK, scatterK, jumpK, ccAmt, ccBase, ccGlide, aGlitchK, panK;
    std::array<juce::Slider, 4> macroK;
    std::array<juce::TextButton, 4> macroBtn;
    juce::TextButton closeBtn;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> sAtt;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> bAtt;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>> cAtt;
};
