#pragma once
// MIDI-Modifier (15.12., Runde 3 neu gestaltet) – rechts unter dem MIDI-Clip, nach dem Vorbild der MIDI-Modifier in Cubase:
//   Modus AUS · WÜRFELN · LIVE (Segment-Schalter, der aktive leuchtet) · Random 1 und Random 2 (Ziel Länge/Velocity, Min/Max)
//   · Groove · Raster 1/32 (Mausrad/Ziehen) · Scatter (aus dem JAM-Fenster hierher) · Würfel = neue Zufallswerte.
// Jedes Feld: Mausrad = ±1 (Shift = ±10), ziehen hoch/runter, Doppelklick = Standard, Pfeile anklicken.
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include "Design.h"

namespace fkmod
{
// gemeinsame Basis: hängt an einem Parameter, zeichnet sich bei jeder Änderung neu
struct ParamComp : public juce::Component, public juce::SettableTooltipClient
{
    ParamComp (juce::RangedAudioParameter& p, std::function<void()> changed) : prm (p), onChanged (std::move (changed))
    {
        att = std::make_unique<juce::ParameterAttachment> (prm, [this] (float v) { value = v; repaint(); if (ready && onChanged) onChanged(); });
        att->sendInitialUpdate();
        ready = true;
    }
    void set (float v)
    {
        const auto r = prm.getNormalisableRange();
        v = juce::jlimit (r.start, r.end, v);
        if (std::abs (v - value) > 1e-6f) att->setValueAsCompleteGesture (v);
    }
    juce::RangedAudioParameter& prm;
    std::function<void()> onChanged;
    std::unique_ptr<juce::ParameterAttachment> att;
    float value = 0.0f;
    bool ready = false;
};

// Zahlenfeld: Name klein oben, Wert groß, Pfeile rechts
struct ValueBox : public ParamComp
{
    ValueBox (juce::RangedAudioParameter& p, juce::String name, float step, std::function<juce::String (float)> fmt, std::function<void()> changed)
        : ParamComp (p, std::move (changed)), label (std::move (name)), stepSize (step), format (std::move (fmt)) {}
    void paint (juce::Graphics& g) override
    {
        using namespace Design;
        const auto& k = activeSkin();
        auto r = getLocalBounds().toFloat().reduced (0.5f);
        const bool hot = isMouseOverOrDragging();
        g.setColour (k.bg.darker (0.35f));
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (hot ? k.accent.withAlpha (0.7f) : k.borderStrong);
        g.drawRoundedRectangle (r, 4.0f, 1.0f);
        auto arrows = r.removeFromRight (12.0f);
        g.setColour (hot ? k.accent : k.textMute);
        juce::Path up, dn;
        const float ax = arrows.getCentreX(), ay = arrows.getCentreY();
        up.addTriangle (ax - 3.0f, ay - 2.0f, ax + 3.0f, ay - 2.0f, ax, ay - 6.0f);
        dn.addTriangle (ax - 3.0f, ay + 2.0f, ax + 3.0f, ay + 2.0f, ax, ay + 6.0f);
        g.fillPath (up); g.fillPath (dn);
        r.removeFromLeft (5.0f);
        g.setColour (k.textMute);
        g.setFont (T::font (9.0f, true).withExtraKerningFactor (0.1f));
        g.drawText (label, r.withHeight (r.getHeight() * 0.42f), juce::Justification::centredLeft);
        g.setColour (isEnabled() ? k.text : k.textMute);
        g.setFont (T::font (13.0f, true));
        g.drawText (format (value), r.withTrimmedTop (r.getHeight() * 0.34f), juce::Justification::centredLeft);
    }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        const float dy = std::abs (w.deltaY) > std::abs (w.deltaX) ? w.deltaY : -w.deltaX;
        if (std::abs (dy) < 1e-4f) return;
        wheelAcc += dy * (w.isReversed ? -1.0f : 1.0f);
        int steps = 0;
        if (! w.isSmooth) steps = dy > 0 ? 1 : -1, wheelAcc = 0.0f;
        else { while (wheelAcc >= 0.08f) { ++steps; wheelAcc -= 0.08f; } while (wheelAcc <= -0.08f) { --steps; wheelAcc += 0.08f; } }
        if (steps != 0) nudge (steps * (e.mods.isShiftDown() || e.mods.isCommandDown() ? 10 : 1));
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        dragStart = value; dragY = e.position.y;
        if (e.position.x > (float) getWidth() - 13.0f) { nudge (e.position.y < (float) getHeight() * 0.5f ? 1 : -1); clickedArrow = true; }
        else clickedArrow = false;
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (clickedArrow) return;
        const float d = (dragY - e.position.y) / (e.mods.isShiftDown() ? 12.0f : 3.0f);
        set (dragStart + std::round (d) * stepSize);
    }
    void mouseDoubleClick (const juce::MouseEvent&) override { set (prm.convertFrom0to1 (prm.getDefaultValue())); }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void nudge (int n) { set (value + (float) n * stepSize); }
    juce::String label;
    float stepSize;
    std::function<juce::String (float)> format;
    float dragStart = 0.0f, dragY = 0.0f, wheelAcc = 0.0f;
    bool clickedArrow = false;
};

// Auswahl (Ziel, Modus): Segmente nebeneinander, das aktive leuchtet in der Akzentfarbe; Klick oder Mausrad wählt
struct Segments : public ParamComp
{
    Segments (juce::RangedAudioParameter& p, juce::StringArray items, std::function<void()> changed)
        : ParamComp (p, std::move (changed)), names (std::move (items)) {}
    int index() const { return juce::roundToInt (value); }
    void paint (juce::Graphics& g) override
    {
        using namespace Design;
        const auto& k = activeSkin();
        auto r = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (k.bg.darker (0.35f));
        g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        g.setColour (k.borderStrong);
        g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.0f);
        const float w = r.getWidth() / (float) names.size();
        for (int i = 0; i < names.size(); ++i)
        {
            auto s = juce::Rectangle<float> (r.getX() + w * (float) i, r.getY(), w, r.getHeight()).reduced (1.5f);
            const bool on = i == index();
            if (on)
            {
                g.setColour (k.accent.withAlpha (0.25f));
                g.fillRoundedRectangle (s.expanded (1.0f), s.getHeight() * 0.5f);
                g.setColour (i == 0 && names.size() == 3 && dimFirst ? k.textMute : k.accent);
                g.fillRoundedRectangle (s, s.getHeight() * 0.5f);
            }
            g.setColour (on ? (i == 0 && dimFirst ? k.text : k.bg.darker (0.5f)) : (hoverIdx == i ? k.text : k.textDim));
            g.setFont (T::font (10.5f, true));
            g.drawFittedText (names[i], s.toNearestInt(), juce::Justification::centred, 1, 0.7f);
        }
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const int i = juce::jlimit (0, names.size() - 1, (int) (e.position.x / ((float) getWidth() / (float) names.size())));
        set ((float) i);
    }
    void mouseMove (const juce::MouseEvent& e) override { hoverIdx = (int) (e.position.x / ((float) getWidth() / (float) names.size())); repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hoverIdx = -1; repaint(); }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
    {
        const float dy = std::abs (w.deltaY) > std::abs (w.deltaX) ? w.deltaY : -w.deltaX;
        if (std::abs (dy) < 1e-4f) return;
        set ((float) juce::jlimit (0, names.size() - 1, index() + (dy > 0 ? 1 : -1)));
    }
    juce::StringArray names;
    int hoverIdx = -1;
    bool dimFirst = false;   // erstes Segment = „Aus“: grau statt Akzentfarbe
};

// LED-Taster mit Text (an = Leuchtbalken links + Akzent-Rand)
struct LedToggle : public ParamComp
{
    LedToggle (juce::RangedAudioParameter& p, juce::String text, std::function<void()> changed) : ParamComp (p, std::move (changed)), label (std::move (text)) {}
    bool on() const { return value > 0.5f; }
    void paint (juce::Graphics& g) override
    {
        using namespace Design;
        const auto& k = activeSkin();
        auto r = getLocalBounds().toFloat().reduced (0.5f);
        const bool hot = isMouseOver();
        g.setColour (k.bg.darker (0.35f));
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (on() ? k.accent.withAlpha (0.75f) : (hot ? k.textMute : k.borderStrong));
        g.drawRoundedRectangle (r, 4.0f, 1.0f);
        auto bar = r.removeFromLeft (14.0f).reduced (4.5f, r.getHeight() * 0.28f);
        if (on()) { g.setColour (k.accent.withAlpha (0.3f)); g.fillRoundedRectangle (bar.expanded (2.0f), 2.5f); }
        g.setColour (on() ? k.accent.brighter (0.3f) : k.track);
        g.fillRoundedRectangle (bar, 1.5f);
        g.setColour (on() ? k.text : k.textDim);
        g.setFont (T::font (10.5f, true));
        g.drawFittedText (label, r.toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
    }
    void mouseDown (const juce::MouseEvent&) override { set (on() ? 0.0f : 1.0f); }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
    {
        const float dy = std::abs (w.deltaY) > std::abs (w.deltaX) ? w.deltaY : -w.deltaX;
        if (std::abs (dy) > 1e-4f) set (dy > 0 ? 1.0f : 0.0f);
    }
    juce::String label;
};
} // namespace fkmod

class ModifierPanel : public juce::Component
{
public:
    ModifierPanel (FractalKeysProcessor& p, std::function<void (const juce::String&)> info) : proc (p), onInfo (std::move (info))
    {
        auto P = [this] (const char* id) -> juce::RangedAudioParameter& { return *proc.apvts.getParameter (id); };
        mode = std::make_unique<fkmod::Segments> (P ("modMode"), juce::StringArray { "AUS", juce::String::fromUTF8 ("WÜRFELN"), "LIVE" }, [this]
        {
            static const char* info[] = { "MIDI-Modifier AUS – Längen und Velocity wie gezeichnet.",
                                          "MIDI-Modifier WÜRFELN – jeder Wurf bekommt neue Längen/Velocity aus Min..Max, danach bleiben sie so.",
                                          "MIDI-Modifier LIVE – Längen/Velocity ändern sich bei jedem Durchlauf (live und im Clip)." };
            changed (juce::String::fromUTF8 (info[juce::jlimit (0, 2, mode->index())]));
        });
        mode->dimFirst = true;
        mode->setTooltip (juce::String::fromUTF8 ("AUS: wie gezeichnet · WÜRFELN: neue Werte bei jedem Wurf, die dann bleiben · LIVE: neue Werte bei jedem Durchlauf"));
        addAndMakeVisible (*mode);

        dice.setButtonText (juce::String::fromUTF8 ("⚄"));
        dice.setTooltip (juce::String::fromUTF8 ("Neue Zufallswerte (gleiche Einstellungen)"));
        dice.onClick = [this]
        {
            proc.modSeed = (uint32_t) juce::Random::getSystemRandom().nextInt();
            if (proc.param ("modMode") == 1 && proc.regeneratePreview()) proc.commitPreview();   // Würfeln-Modus: sofort neue Werte
            changed (juce::String::fromUTF8 ("MIDI-Modifier: neue Zufallswerte."));
        };
        addAndMakeVisible (dice);

        for (int i = 0; i < 2; ++i)
        {
            const juce::String n (i + 1);
            auto& s = slots[(size_t) i];
            s.target = std::make_unique<fkmod::Segments> (P (("mod" + n + "T").toRawUTF8()),
                                                          juce::StringArray { "AUS", juce::String::fromUTF8 ("LÄNGE"), "VELOCITY" }, [this] { changed ({}); });
            s.target->dimFirst = true;
            s.target->setTooltip (juce::String::fromUTF8 ("Ziel: Länge (in Ticks, 120 = eine Sechzehntel) oder Velocity"));
            const int idx = i;
            auto fmt = [this, idx] (float v)
            {
                const int t = proc.param (idx == 0 ? "mod1T" : "mod2T");
                const int iv = juce::roundToInt (v);
                return (iv > 0 ? "+" : "") + juce::String (iv) + (t == 1 ? " t" : "");
            };
            s.minV = std::make_unique<fkmod::ValueBox> (P (("mod" + n + "Min").toRawUTF8()), "MIN", 1.0f, fmt, [this] { changed ({}); });
            s.maxV = std::make_unique<fkmod::ValueBox> (P (("mod" + n + "Max").toRawUTF8()), "MAX", 1.0f, fmt, [this] { changed ({}); });
            for (auto* c : { (juce::Component*) s.target.get(), (juce::Component*) s.minV.get(), (juce::Component*) s.maxV.get() }) addAndMakeVisible (c);
            s.minV->setTooltip (juce::String::fromUTF8 ("Min: Mausrad ±1, Shift ±10, ziehen, Doppelklick = Standard. Länge in Ticks (120 = 1/16), Velocity in MIDI-Werten."));
            s.maxV->setTooltip (s.minV->getTooltip());
        }
        groove = std::make_unique<fkmod::LedToggle> (P ("modGroove"), "GROOVE", [this] { changed ({}); });
        groove->setTooltip (juce::String::fromUTF8 ("Groove: auf dem Beat eher Max, die Sechzehntel dazwischen eher Min – statt reinem Zufall."));
        snap = std::make_unique<fkmod::LedToggle> (P ("lenSnap32"), "1/32", [this]
        {
            changed (proc.flag ("lenSnap32") ? juce::String::fromUTF8 ("Raster 1/32 an: Mausrad und Ziehen rasten auf Zweiunddreißigstel ein.")
                                             : juce::String::fromUTF8 ("Raster 1/32 aus: Mausrad 1/16, Ziehen fein."));
        });
        snap->setTooltip (juce::String::fromUTF8 ("Raster 1/32 für die Notenlänge beim Mausrad und beim Ziehen (Staccato bleibt stufenlos)."));
        scatter = std::make_unique<fkmod::ValueBox> (P ("jamScatter"), "SCATTER", 1.0f / 40.0f,
                                                     [] (float v) { return juce::String (juce::roundToInt (v * 40.0f)) + " ms"; }, [this] { changed ({}); });
        scatter->setTooltip (juce::String::fromUTF8 ("Scatter: Noten leicht verzögert (bis 40 ms) – lockerer, menschlicher. Wirkt auf alle Seiten."));
        for (auto* c : { (juce::Component*) groove.get(), (juce::Component*) snap.get(), (juce::Component*) scatter.get() }) addAndMakeVisible (c);
    }

    void paint (juce::Graphics& g) override
    {
        using namespace Design;
        const auto& k = activeSkin();
        const auto r = getLocalBounds().toFloat();
        const bool on = proc.param ("modMode") != 0;
        g.setGradientFill (juce::ColourGradient (k.surface.brighter (0.04f), 0, r.getY(), k.surface.darker (0.1f), 0, r.getBottom(), false));
        g.fillRoundedRectangle (r, 7.0f);
        g.setColour (on ? k.accent.withAlpha (0.6f) : k.borderStrong);
        g.drawRoundedRectangle (r.reduced (0.5f), 7.0f, 1.0f);
        g.setColour (on ? k.accent : k.textMute);
        g.fillEllipse ((float) titleR.getX(), (float) titleR.getCentreY() - 2.5f, 5.0f, 5.0f);
        g.setColour (on ? k.text : k.textDim);
        g.setFont (T::font (10.5f, true).withExtraKerningFactor (0.12f));
        g.drawText ("MIDI-MODIFIER", titleR.withTrimmedLeft (10), juce::Justification::centredLeft);
        g.setFont (T::font (9.5f, true).withExtraKerningFactor (0.1f));
        for (int i = 0; i < 2; ++i)
        {
            g.setColour (k.textMute);
            g.drawText ("RANDOM " + juce::String (i + 1), slots[(size_t) i].head, juce::Justification::centredLeft);
        }
        if (! on)   // aus = Felder sichtbar abgedunkelt
        {
            g.setColour (k.surface.withAlpha (0.0f));
        }
    }
    void paintOverChildren (juce::Graphics& g) override
    {
        if (proc.param ("modMode") != 0) return;
        const auto& k = Design::activeSkin();
        g.setColour (k.surface.withAlpha (0.45f));
        g.fillRect (getLocalBounds().withTop (mode->getBottom() + 3).withBottom (groove->getY() - 2).reduced (3, 0));
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (7, 5);
        const int H = r.getHeight();
        const int rowH = juce::jlimit (15, 20, H / 9);
        const int valH = juce::jlimit (22, 28, H / 6);
        auto top = r.removeFromTop (rowH);
        dice.setBounds (top.removeFromRight (rowH + 6));
        titleR = top;
        r.removeFromTop (3);
        mode->setBounds (r.removeFromTop (rowH));
        r.removeFromTop (4);
        auto bottom = r.removeFromBottom (rowH + 2);
        r.removeFromBottom (3);
        for (auto& s : slots)
        {
            auto h = r.removeFromTop (rowH);
            s.head = h.removeFromLeft (64);
            s.target->setBounds (h);
            r.removeFromTop (2);
            auto v = r.removeFromTop (valH);
            const int half = (v.getWidth() - 4) / 2;
            s.minV->setBounds (v.removeFromLeft (half));
            v.removeFromLeft (4);
            s.maxV->setBounds (v);
            r.removeFromTop (3);
        }
        const int third = (bottom.getWidth() - 8) / 3;
        groove->setBounds (bottom.removeFromLeft (third + 6));
        bottom.removeFromLeft (4);
        snap->setBounds (bottom.removeFromLeft (third - 10));
        bottom.removeFromLeft (4);
        scatter->setBounds (bottom);
    }

private:
    void changed (const juce::String& msg)
    {
        if (onInfo) onInfo (msg);
        repaint();
        for (auto& s : slots) { s.minV->repaint(); s.maxV->repaint(); }
    }
    struct Slot
    {
        std::unique_ptr<fkmod::Segments> target;
        std::unique_ptr<fkmod::ValueBox> minV, maxV;
        juce::Rectangle<int> head;
    };
    FractalKeysProcessor& proc;
    std::function<void (const juce::String&)> onInfo;
    std::unique_ptr<fkmod::Segments> mode;
    std::array<Slot, 2> slots;
    std::unique_ptr<fkmod::LedToggle> groove, snap;
    std::unique_ptr<fkmod::ValueBox> scatter;
    juce::TextButton dice;
    juce::Rectangle<int> titleR;
};
