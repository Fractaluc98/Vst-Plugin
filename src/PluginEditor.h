#pragma once
#include "StimmeView.h"
#include "IdeasView.h"
#include "GeometryView.h"
#include "OrbitView.h"
#include "XyzPadView.h"
#include "LeadCircleView.h"
#include "ChordSimpleView.h"
#include "GenTools.h"
#include <set>

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "ArpPages.h"
#include "ChordPlusViews.h"
#include "JamPanel.h"
#include "EvolvePanel.h"
#include "FractalArt.h"
#include "Design.h"
#include <map>

// D2: die alten Farbnamen zeigen jetzt auf die Rollen des Design-Systems (Design.h ist die einzige Quelle der Werte)
// 15.12.: Referenzen auf den aktiven Skin (vorher Kopien beim Laden) – so wirkt die Skin-Auswahl überall
namespace PsyColours
{
    inline const juce::Colour& bg       = Design::C::bg;
    inline const juce::Colour& bgTop    = Design::C::bg;
    inline const juce::Colour& panel    = Design::C::surface;
    inline const juce::Colour& panelHi  = Design::C::raised;
    inline const juce::Colour& line     = Design::C::borderStrong;
    inline const juce::Colour& text     = Design::C::text;
    inline const juce::Colour& dim      = Design::C::textDim;
    inline const juce::Colour& green    = Design::C::accent;                                         // Akzent (Wert, aktiv, Grundton)
    inline const juce::Colour& magenta  = Design::activeSkin().accentLight;   // heller Akzent (Melodietöne)
    inline const juce::Colour& cyan     = Design::C::text;                                           // Frostweiß -> Text
    inline const juce::Colour& gold     = Design::C::play;                                           // gespielt / ausgewählt
}

class PsyLook : public juce::LookAndFeel_V4
{
public:
    PsyLook();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float start, float end, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool over, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
    void drawLabel (juce::Graphics&, juce::Label&) override;
};

// ---------------------------------------------------------------------------
// Pianoroll für das Pattern
class StepView : public juce::Component
{
public:
    explicit StepView (FractalKeysProcessor& p) : proc (p) { setWantsKeyboardFocus (true); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;
    std::function<void (const juce::String&)> onInfo;   // Hinweise an die Kopfzeile
    std::function<void (int steps, bool fine)> onWheelLength;   // Mausrad über einer gewählten Note = Länge (9.12.)
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        bool edge = false;
        const int n = noteAt (e.position, proc.getPattern(), edge);
        (void) n;
        // 15.12.: mit ausgewählten Noten wirkt das Mausrad überall über der Pianoroll (vorher nur genau über einer gewählten Note)
        if (sel.empty() || ! onWheelLength) { juce::Component::mouseWheelMove (e, w); return; }
        const float dy = std::abs (w.deltaY) > std::abs (w.deltaX) ? w.deltaY : -w.deltaX;
        int steps = 0;
        if (! w.isSmooth) steps = dy > 0 ? 1 : (dy < 0 ? -1 : 0);
        else { wheelAccum += dy; while (wheelAccum >= 0.1f) { ++steps; wheelAccum -= 0.1f; } while (wheelAccum <= -0.1f) { --steps; wheelAccum += 0.1f; } }
        if (w.isReversed) steps = -steps;
        if (steps != 0) onWheelLength (steps, e.mods.isShiftDown());   // 1/32 pro Raste (Raster an) bzw. 1/16, Shift = 1 Tick
    }
    float wheelAccum = 0.0f;
    std::vector<int> selection() const { return { sel.begin(), sel.end() }; }
    void setSelection (const std::vector<int>& s) { sel = { s.begin(), s.end() }; repaint(); }
    void clearSelection() { sel.clear(); repaint(); }
    void randomVelocity (int lo, int hi, bool accent);
    // 13.12.: Schloss für die Auswahl – alle gewählten Noten sperren (oder entsperren, wenn schon alle gesperrt sind)
    juce::String toggleLockSelection();

private:
    FractalKeysProcessor& proc;
    enum class Drag { None, Move, Resize, Marquee, Pending, Velocity, Curve };
    // 26.12.: Tonhöhen-Kurve – liegt über der Pianoroll, Punkte ziehen = Tonhöhe (nur wenn „KURVE“ an ist)
    bool curveOn() const { return proc.flag ("pcOn"); }
    void curveDragTo (juce::Point<float> pos);
    void showCurveMenu();
    psy::pitchcurve::Curve curveEdit;
    int lastCurvePt = -1;
    float lastCurveVal = 0.0f;
    static constexpr float velLaneH = 46.0f;
    float rollH() const { return std::max (40.0f, (float) getHeight() - velLaneH - 4.0f); }
    void setVelocityAt (juce::Point<float> pos, bool commitNow);
    Drag drag = Drag::None;
    std::set<int> sel;          // ausgewählte Noten (Step-Indizes)
    std::set<int> origSel;
    int dragNote = -1;          // Note, an der gezogen wird
    int grabStep = 0, grabDegree = 0;
    bool duplicating = false;   // Option/Alt beim Ziehen = Kopie
    bool changed = false;
    float lastLength = 1.0f;    // Länge (in Steps) für neue Noten
    juce::Point<float> downPos;
    juce::Rectangle<float> marquee;
    int pendingStep = 0, pendingDegree = 0;
    psy::Pattern origPattern;
    // Variationen sichtbar (9.12.): Varianten des MIDI-Clips (Entwicklung im Clip) – zwischengespeichert
    std::vector<psy::Pattern> clipVars;
    int clipVarsKey = -1;

    void moveSelection (const psy::Pattern& from, const std::set<int>& which, int dStep, int dDeg, bool copy, psy::Pattern& out, std::set<int>& newSel) const;
    void selectRow (int degree, bool add);
    struct Geometry { int lo, hi, steps; float gutter, colW, rowH; };
    Geometry geometry (const psy::Pattern&) const;
    bool hit (const juce::MouseEvent&, const psy::Pattern&, int& step, int& degree) const;
    int noteAt (juce::Point<float> pos, const psy::Pattern&, bool& onRightEdge) const;
    void commit (const psy::Pattern& p, bool toHistory);
};

// ---------------------------------------------------------------------------
// Phase 7: Infoleiste der Piano-Roll. Erscheint bei Auswahl; gemischte Werte = „–“; Klick auf einen Wert = eintippen.
class NoteInfoBar : public juce::Component
{
public:
    enum Field { FStart = 0, FEnd, FLength, FPitch, FVelocity, FProb, FVelVar, NumFields };
    std::function<void (int field, const juce::String& text)> onEdit;
    // Mausrad wie in der Cubase-Info-Zeile (9.12.): Feld, Stelle (nur Länge: 0 Takt, 1 Beat, 2 16tel, 3 Tick), Rasten, Shift
    std::function<void (int field, int segment, int steps, bool shift)> onWheel;
    std::function<void (bool)> onScaleLock;
    void setScaleLock (bool on) { lockBtn.setToggleState (on, juce::dontSendNotification); }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        const auto pos = e.getEventRelativeTo (this).position.toInt();
        for (int i = 0; i < NumFields; ++i)
        {
            if (! val[i].getBounds().contains (pos) || val[i].isBeingEdited()) continue;
            if (i != FStart && i != FEnd && i != FLength && i != FPitch && i != FVelocity) return;
            // eine Raste = ein Schritt; Trackpads liefern kleine Werte -> sammeln
            int steps = 0;
            const float dy = std::abs (w.deltaY) > std::abs (w.deltaX) ? w.deltaY : -w.deltaX;
            if (! w.isSmooth) steps = dy > 0 ? 1 : (dy < 0 ? -1 : 0);
            else { wheelAccum += dy; while (wheelAccum >= 0.1f) { ++steps; wheelAccum -= 0.1f; } while (wheelAccum <= -0.1f) { --steps; wheelAccum += 0.1f; } }
            if (w.isReversed) steps = -steps;
            if (steps == 0 || ! onWheel) return;
            int segment = 3;
            if (i == FLength) segment = segmentAt (val[i], pos.x - val[i].getX());
            onWheel (i, segment, steps, e.mods.isShiftDown());
            return;
        }
    }
    NoteInfoBar()
    {
        lockBtn.setButtonText (juce::String::fromUTF8 ("Skala"));
        lockBtn.setClickingTogglesState (true);
        lockBtn.setToggleState (true, juce::dontSendNotification);
        lockBtn.setTooltip (juce::String::fromUTF8 ("Skalenbindung für die Tonhöhe: an = Mausrad springt von Skalenton zu Skalenton, aus = in Halbtönen (auch Töne außerhalb der Skala). Ändert keine vorhandenen Noten."));
        lockBtn.onClick = [this] { if (onScaleLock) onScaleLock (lockBtn.getToggleState()); };
        addAndMakeVisible (lockBtn);
        const char* names[] = { "Start", "Ende", "Länge", "Ton", "Vel.", "Chance", "Streu." };
        const char* tips[] = { "Start-Step: Mausrad oder hoch/runter ziehen verschiebt die Auswahl um je einen Step. Doppelklick = eintippen.",
                               "Ende in Steps: Mausrad oder ziehen ändert die Länge um je einen Step (Shift = Viertel-Step). Doppelklick = eintippen.",
                               "Länge wie in Cubase: Takt.Beat.16tel.Tick. Auf eine Stelle zeigen und nach oben/unten ziehen oder Mausrad (Shift = feiner). Doppelklick = eintippen.",
                               "Tonhöhe: ziehen oder Mausrad (Shift = Oktave beim Rad), Doppelklick = eintippen, z. B. F#3",
                               "Velocity 1–127: ziehen oder Mausrad (Shift = 10er-Schritte beim Rad), Doppelklick = eintippen",
                               "Play Probability: wie oft die Note spielt (100 % = immer). Beim MIDI-Export einmal ausgewürfelt.",
                               "Velocity Variance: zufällige Lautstärke-Streuung um den Wert (0 % = fest)" };
        for (int i = 0; i < NumFields; ++i)
        {
            name[i].setText (juce::String::fromUTF8 (names[i]), juce::dontSendNotification);
            name[i].setFont (juce::FontOptions (10.0f));
            name[i].setColour (juce::Label::textColourId, Design::C::textDim);
            name[i].setJustificationType (juce::Justification::centredRight);
            addAndMakeVisible (name[i]);
            // wie Cubase: Länge/Tonhöhe/Velocity per Ziehen (hoch = mehr) oder Mausrad, Doppelklick = eintippen
            const bool draggable = i == FStart || i == FEnd || i == FLength || i == FPitch || i == FVelocity;
            val[i].setEditable (! draggable, true, false);
            if (draggable)
            {
                val[i].addMouseListener (this, false);
                val[i].setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
            }
            val[i].setFont (juce::FontOptions (11.5f, juce::Font::bold));
            val[i].setColour (juce::Label::textColourId, Design::C::text);
            val[i].setColour (juce::Label::backgroundColourId, juce::Colour (0xff0d1527));
            val[i].setColour (juce::Label::outlineColourId, Design::C::borderStrong);
            val[i].setJustificationType (juce::Justification::centred);
            val[i].setMinimumHorizontalScale (0.8f);
            val[i].setBorderSize (juce::BorderSize<int> (0, 2, 0, 2));
            val[i].setTooltip (juce::String::fromUTF8 (tips[i]));
            val[i].onTextChange = [this, i] { if (onEdit && ! updating) onEdit (i, val[i].getText()); };
            addAndMakeVisible (val[i]);
        }
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        dragField = -1;
        for (int i : { (int) FStart, (int) FEnd, (int) FLength, (int) FPitch, (int) FVelocity })
            if (e.eventComponent == &val[i] && ! val[i].isBeingEdited())
            {
                dragField = i;
                dragSeg = i == FLength ? segmentAt (val[i], e.getEventRelativeTo (&val[i]).getPosition().x) : 3;
                dragLastY = e.getEventRelativeTo (this).position.y;
                dragAccum = 0.0f;
                if (onWheel) val[i].setColour (juce::Label::outlineColourId, Design::C::accent);
            }
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragField < 0 || ! onWheel) return;
        const float y = e.getEventRelativeTo (this).position.y;
        dragAccum += dragLastY - y;            // nach oben ziehen = größer (wie Cubase)
        dragLastY = y;
        const float px = (dragField == FStart || dragField == FEnd ? 12.0f : 6.0f) * (e.mods.isShiftDown() ? 2.5f : 1.0f);   // Shift = feiner
        int steps = 0;
        while (dragAccum >= px) { ++steps; dragAccum -= px; }
        while (dragAccum <= -px) { --steps; dragAccum += px; }
        if (steps != 0) onWheel (dragField, dragSeg, steps, dragField == FEnd && e.mods.isShiftDown());
    }
    void mouseUp (const juce::MouseEvent&) override
    {
        if (dragField >= 0) val[dragField].setColour (juce::Label::outlineColourId, Design::C::borderStrong);
        dragField = -1;
    }
    void setValue (int i, const juce::String& t)
    {
        if (val[i].isBeingEdited() || val[i].getText() == t) return;
        updating = true; val[i].setText (t, juce::dontSendNotification); updating = false;
    }
    void resized() override
    {
        auto r = getLocalBounds();
        lockBtn.setBounds (r.removeFromLeft (48).reduced (1, 0));
        r.removeFromLeft (4);
        // Länge bekommt am meisten Platz (Takt.Beat.16tel.Tick soll ganz lesbar und gut greifbar sein)
        static const float weight[NumFields] = { 0.95f, 0.95f, 1.9f, 0.8f, 0.7f, 1.1f, 1.1f };
        float total = 0.0f;
        int nameW[NumFields], namesTotal = 0;
        for (int i = 0; i < NumFields; ++i)
        {
            total += weight[i];
            nameW[i] = juce::roundToInt (juce::GlyphArrangement::getStringWidth (name[i].getFont(), name[i].getText())) + 12;
            namesTotal += nameW[i] + 3;
        }
        const int valSpace = std::max (0, r.getWidth() - namesTotal - NumFields * 4);
        for (int i = 0; i < NumFields; ++i)
        {
            const int vw = juce::roundToInt ((float) valSpace * weight[i] / total);
            auto c = r.removeFromLeft (nameW[i] + 3 + vw + 4);
            name[i].setBounds (c.removeFromLeft (nameW[i]));
            c.removeFromLeft (3);
            val[i].setBounds (c.withTrimmedRight (4));
        }
    }
private:
    // welche Stelle von "Takt.Beat.16tel.Tick" liegt unter x (Text ist zentriert)?
    static int segmentAt (const juce::Label& l, int x)
    {
        const auto t = l.getText();
        const auto f = l.getFont();
        const float total = juce::GlyphArrangement::getStringWidth (f, t);
        float start = ((float) l.getWidth() - total) * 0.5f;
        int seg = 0;
        for (int k = 0; k < t.length(); ++k)
        {
            const float cw = juce::GlyphArrangement::getStringWidth (f, t.substring (k, k + 1));
            if ((float) x < start + cw) return std::min (seg, 3);
            if (t[k] == '.') ++seg;
            start += cw;
        }
        return std::min (seg, 3);
    }
    juce::Label name[NumFields], val[NumFields];
    juce::TextButton lockBtn;
    float wheelAccum = 0.0f;
    bool updating = false;
    int dragField = -1, dragSeg = 3;
    float dragLastY = 0.0f, dragAccum = 0.0f;
};

// ---------------------------------------------------------------------------
// Arp-Sequenzer: Steps mit Aktion, Tempo, Chance und Oktave + Vorschau der Noten
// Leuchtender Schalter: als Pille mit LED und Text oder als runder Power-Knopf
class GlowSwitch : public juce::Button
{
public:
    GlowSwitch (juce::String onText, juce::String offText, juce::Colour c, bool powerIcon = false)
        : juce::Button (onText), tOn (onText), tOff (offText), col (c), icon (powerIcon) { setClickingTogglesState (true); }
    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const bool on = getToggleState();
        auto r = getLocalBounds().toFloat().reduced (1.5f);
        const auto c = on ? col : juce::Colour (0xff4a5270);
        if (icon)
        {
            // Ein/Aus im Apple-Stil (statt Power-Symbol)
            Design::drawSwitch (g, r, on, 1.0f, over, true);
            juce::ignoreUnused (down);
            return;
        }
        if (false)
        {
            const float d = std::min (r.getWidth(), r.getHeight());
            auto cr = r.withSizeKeepingCentre (d, d);
            if (on) { g.setColour (col.withAlpha (0.25f)); g.fillEllipse (cr.expanded (3.0f)); }
            g.setColour (juce::Colour (0xff0a0f1e).withMultipliedBrightness (down ? 0.8f : 1.0f));
            g.fillEllipse (cr);
            g.setColour (c.withMultipliedBrightness (over ? 1.2f : 1.0f));
            g.drawEllipse (cr, 1.4f);
            juce::Path p;
            const auto ctr = cr.getCentre();
            const float rr = d * 0.27f;
            p.addCentredArc (ctr.x, ctr.y, rr, rr, 0.0f, 0.6f, juce::MathConstants<float>::twoPi - 0.6f, true);
            p.startNewSubPath (ctr.x, ctr.y - rr * 1.25f);
            p.lineTo (ctr.x, ctr.y - rr * 0.15f);
            if (on) { g.setColour (col.withAlpha (0.35f)); g.strokePath (p, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); }
            g.setColour (on ? juce::Colours::white : c);
            g.strokePath (p, juce::PathStrokeType (1.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            return;
        }
        const float rad = r.getHeight() * 0.5f;
        if (on) { g.setColour (col.withAlpha (0.18f)); g.fillRoundedRectangle (r.expanded (2.5f), rad + 2.5f); }
        juce::ColourGradient grad (on ? col.withAlpha (0.55f) : juce::Colour (0xff141a30), r.getX(), r.getY(),
                                   on ? col.withAlpha (0.20f) : juce::Colour (0xff0c1022), r.getX(), r.getBottom(), false);
        g.setGradientFill (grad);
        g.fillRoundedRectangle (r, rad);
        g.setColour (c.withMultipliedBrightness (over ? 1.25f : 1.0f));
        g.drawRoundedRectangle (r, rad, on ? 1.6f : 1.0f);
        // LED
        const float led = rad * 0.75f;
        const juce::Point<float> lp (r.getX() + rad + 2.0f, r.getCentreY());
        if (on) { g.setColour (col.withAlpha (0.35f)); g.fillEllipse (lp.x - led, lp.y - led, led * 2.0f, led * 2.0f); }
        g.setColour (on ? juce::Colours::white : juce::Colour (0xff2a3150));
        g.fillEllipse (lp.x - led * 0.45f, lp.y - led * 0.45f, led * 0.9f, led * 0.9f);
        g.setColour (on ? juce::Colours::white : Design::C::textDim);
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText (on ? tOn : tOff, r.withTrimmedLeft (rad * 2.0f + 4.0f).withTrimmedRight (6.0f), juce::Justification::centred);
    }
private:
    juce::String tOn, tOff;
    juce::Colour col;
    bool icon;
};

// ---------------------------------------------------------------------------
// GENERATOR-ZENTRALE: eine Karte pro Generator – ON, Start/Stop/Reset, die 6 Hauptregler und eine Mini-Anzeige
class GenCard : public juce::Component
{
public:
    GenCard (FractalKeysProcessor& p, int slot, juce::Colour c) : proc (p), k (slot), col (c)
    {
        const juce::String pre = "g" + juce::String (k + 1);
        onAtt = fkAttach<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, pre + "On", onSw);
        addAndMakeVisible (onSw);
        auto styleBtn = [this] (juce::TextButton& b, const char* t, const char* tip)
        {
            b.setButtonText (juce::String::fromUTF8 (t));
            b.setTooltip (juce::String::fromUTF8 (tip));
            b.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff141b33));
            b.setColour (juce::TextButton::textColourOffId, Design::C::text);
            addAndMakeVisible (b);
        };
        styleBtn (startB, "▶", "Start: die Reise beginnt von vorn");
        styleBtn (stopB, "■", "Stop: dieser Generator pausiert");
        styleBtn (resetB, "↺", "Reset: zurück zum Ausgangsmotiv");
        styleBtn (detailB, "DETAIL", "Alle Einstellungen und große Ansicht");
        detailB.setColour (juce::TextButton::buttonColourId, c.withAlpha (0.25f));
        startB.onClick = [this] { proc.genStart (k); repaint(); };
        stopB.onClick  = [this] { proc.genStop (k); repaint(); };
        resetB.onClick = [this] { proc.genReset (k); repaint(); };
        detailB.onClick = [this] { if (onDetail) onDetail (k); };
        struct S { const char* suf; const char* name; };
        const S sl[] = { { "Chaos", "Chaos" }, { "Intel", "Intelligenz" }, { "Evo", "Evolution" }, { "Dens", "Dichte" }, { "Oct", "Oktave" } };
        for (int i = 0; i < 5; ++i)
        {
            auto& x = sliders[i];
            x.setSliderStyle (juce::Slider::LinearBar);
            x.setColour (juce::Slider::trackColourId, col.withAlpha (0.45f));
            x.setColour (juce::Slider::textBoxTextColourId, juce::Colours::white);
            x.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
            atts[i] = fkAttach<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, pre + sl[i].suf, x);
            const juce::String nm = juce::String::fromUTF8 (sl[i].name);
            const bool pct = i < 4;
            x.textFromValueFunction = [nm, pct] (double v) { return nm + "  " + (pct ? juce::String (juce::roundToInt (v * 100.0)) + " %" : (v > 0 ? "+" : "") + juce::String ((int) std::lround (v))); };
            x.updateText();
            addAndMakeVisible (x);
        }
        rate.addItemList (proc.apvts.getParameter (pre + "Rate")->getAllValueStrings(), 1);
        rateAtt = fkAttach<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, pre + "Rate", rate);
        rate.setTooltip (juce::String::fromUTF8 ("Tempo dieses Generators (unabhängig von den anderen)"));
        addAndMakeVisible (rate);
    }
    std::function<void (int)> onDetail;
    const std::vector<psy::gen::Event>* events = nullptr;   // vom Editor gesetzt (live oder Vorschau)
    double playPos = -1.0;

    void resized() override
    {
        auto r = getLocalBounds().reduced (7, 5);
        auto head = r.removeFromTop (20);
        onSw.setBounds (head.removeFromRight (22));
        head.removeFromRight (4);
        detailB.setBounds (head.removeFromRight (46).reduced (0, 1));
        nameArea = head;
        r.removeFromTop (3);
        auto btns = r.removeFromTop (20);
        startB.setBounds (btns.removeFromLeft (24)); btns.removeFromLeft (2);
        stopB.setBounds (btns.removeFromLeft (24)); btns.removeFromLeft (2);
        resetB.setBounds (btns.removeFromLeft (24)); btns.removeFromLeft (4);
        rate.setBounds (btns);
        r.removeFromTop (3);
        const int sh = juce::jlimit (12, 16, (r.getHeight() - 26) / 5 - 1);
        auto sl = r.removeFromBottom (5 * (sh + 1));
        for (auto& x : sliders) { x.setBounds (sl.removeFromTop (sh)); sl.removeFromTop (1); }
        r.removeFromBottom (3);
        view = r;
    }

    void paint (juce::Graphics& g) override
    {
        const bool on = proc.flag (("g" + juce::String (k + 1) + "On").toRawUTF8());
        const bool running = proc.genIsRunning (k);
        auto b = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (Design::C::surface);
        g.fillRoundedRectangle (b, 8.0f);
        g.setColour (on && running ? col : Design::C::borderStrong);
        g.drawRoundedRectangle (b, 8.0f, on && running ? 1.6f : 1.0f);
        const auto s = proc.generatorSlot (k);
        g.setColour (on ? juce::Colours::white : Design::C::textDim);
        g.setFont (juce::FontOptions (12.5f, juce::Font::bold));
        g.drawFittedText (juce::String::fromUTF8 (psy::gen::typeNames()[(size_t) s.type]), nameArea, juce::Justification::centredLeft, 1, 0.8f);
        // Mini-Anzeige: die Noten dieses Durchlaufs, Abspielposition, Abschnitt der Reise
        auto v = view.toFloat();
        g.setColour (juce::Colour (0xff050914));
        g.fillRoundedRectangle (v, 4.0f);
        if (events != nullptr && ! events->empty())
        {
            int lo = 127, hi = 0;
            for (auto& e : *events) for (int x : e.notes) { lo = std::min (lo, x); hi = std::max (hi, x); }
            const float rowH = (v.getHeight() - 4.0f) / (float) std::max (8, hi - lo + 1);
            for (auto& e : *events)
                for (int x : e.notes)
                {
                    const float nx = v.getX() + 2.0f + (float) (e.start / 16.0) * (v.getWidth() - 4.0f);
                    const float nw = std::max (1.5f, (float) (e.length / 16.0) * (v.getWidth() - 4.0f));
                    const float ny = v.getBottom() - 2.0f - (float) (x - lo + 1) * rowH;
                    const bool now = playPos >= 0.0 && playPos >= e.start && playPos < e.start + e.length;
                    g.setColour (now ? juce::Colours::white : col.withAlpha (on && running ? 0.95f : 0.3f));
                    g.fillRect (nx, ny, nw, std::max (1.5f, rowH - 0.5f));
                }
        }
        if (playPos >= 0.0 && on && running)
        {
            g.setColour (juce::Colours::white.withAlpha (0.6f));
            g.drawVerticalLine ((int) (v.getX() + 2.0f + (float) (playPos / 16.0) * (v.getWidth() - 4.0f)), v.getY(), v.getBottom());
        }
        // Reise-Status
        juce::String st;
        if (! on) st = juce::String::fromUTF8 ("aus");
        else if (! running) st = juce::String::fromUTF8 ("gestoppt");
        else if (playPos < 0.0) st = juce::String::fromUTF8 ("bereit – Taste halten");
        else
        {
            const int pass = proc.genPassOf (k);
            const int sec = psy::gen::sectionFor (pass, s.evolution, s.evoDiv);
            st = juce::String::fromUTF8 (psy::gen::sectionNames()[(size_t) sec]) + "  ·  #" + juce::String (pass + 1);
        }
        g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
        g.setColour (on && running && playPos >= 0.0 ? col : Design::C::textDim);
        g.drawText (st, v.reduced (4.0f, 2.0f), juce::Justification::topRight);
    }
private:
    FractalKeysProcessor& proc;
    int k;
    juce::Colour col;
    GlowSwitch onSw { "ON", "OFF", juce::Colour (0xff4ade80), true };
    juce::TextButton startB, stopB, resetB, detailB;
    juce::Slider sliders[5];
    fk::StepComboBox rate;
    juce::Rectangle<int> view, nameArea;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> onAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> atts[5];
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> rateAtt;
};

// Globale Musical-Intelligence-Regler (aufklappbar)
class GenGlobalPanel : public juce::Component
{
public:
    explicit GenGlobalPanel (juce::AudioProcessorValueTreeState& st)
    {
        const char* ids[] = { "gIntel", "gCrea", "gChaos", "gEvo", "gDens", "gTension" };
        const char* nm[]  = { "Intelligenz (global)", "Kreativität (global)", "Chaos (global)", "Evolution (global)", "Dichte (global)", "Spannung" };
        for (int i = 0; i < 6; ++i)
        {
            sl[i].setSliderStyle (juce::Slider::LinearBar);
            sl[i].setColour (juce::Slider::trackColourId, juce::Colour (0xff4fe3c1).withAlpha (0.5f));
            at[i] = fkAttach<juce::AudioProcessorValueTreeState::SliderAttachment> (st, ids[i], sl[i]);
            const juce::String n = juce::String::fromUTF8 (nm[i]);
            sl[i].textFromValueFunction = [n] (double v) { return n + "  " + juce::String (juce::roundToInt (v * 100.0)) + " %"; };
            sl[i].updateText();
            addAndMakeVisible (sl[i]);
        }
        hint.setText (juce::String::fromUTF8 ("Verschiebt alle Generatoren gemeinsam (Mitte = neutral). Jede Karte hat ihre eigenen Regler."), juce::dontSendNotification);
        hint.setFont (juce::FontOptions (11.0f));
        hint.setColour (juce::Label::textColourId, Design::C::textDim);
        addAndMakeVisible (hint);
        setSize (340, 6 * 26 + 40);
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced (10);
        hint.setBounds (r.removeFromBottom (22));
        for (auto& x : sl) { x.setBounds (r.removeFromTop (22)); r.removeFromTop (4); }
    }
private:
    juce::Slider sl[6];
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> at[6];
    juce::Label hint;
};

class ArpStepView : public juce::Component
{
public:
    explicit ArpStepView (FractalKeysProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    std::function<void (const juce::String&)> onInfo;

private:
    FractalKeysProcessor& proc;
    enum Row { RowStatus, RowNumber, RowEnable, RowAction, RowRate, RowChance, RowOct, RowLength, RowVelocity, RowPreview, RowNone };   // RowLength: Phase 7, RowVelocity: Phase 7b
    static constexpr int numRows = 10;
    struct Layout { float colW, x0; juce::Rectangle<float> rows[numRows]; };
    // Statusleiste: 7 Anzeigen + RANDOMIZE / EVOLVE / Evolution-Anteil
    struct StatusLayout { juce::Rectangle<float> chips[7], tools, randomize, evolve, amount; };
    StatusLayout statusLayout() const;
    Layout layout() const;
    Row rowAt (juce::Point<float>, int& col) const;
    void setStepParam (int step, const char* field, float value);
    void setParamValue (const char* id, float value);
    float stepParam (int step, const char* field) const;
    float velocityAt (float y) const;   // Phase 7b
    int dragCol = -1;
    Row dragRow = RowNone;
    float dragStartVal = 0.0f;
    float dragStartY = 0.0f;
};

// ---------------------------------------------------------------------------
// Feld, aus dem man das Pattern als MIDI-Clip nach Cubase zieht
class MidiDragBox : public juce::Component
{
public:
    explicit MidiDragBox (FractalKeysProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { dragging = false; }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { repaint(); }

private:
    FractalKeysProcessor& proc;
    bool dragging = false;
};

// ---------------------------------------------------------------------------
// Aufklapp-Fenster der Intervall-Engine
class IntervalPanel : public juce::Component
{
public:
    IntervalPanel (juce::AudioProcessorValueTreeState& st, std::function<void()> changed)
    {
        onToggle.setButtonText (juce::String::fromUTF8 ("Intervall-Engine an"));
        addAndMakeVisible (onToggle);
        toggleAtt = fkAttach<juce::AudioProcessorValueTreeState::ButtonAttachment> (st, "ivOn", onToggle);
        onToggle.onClick = changed;
        const char* ids[] = { "ivSame", "ivSecond", "ivThird", "ivFourth", "ivFifth", "ivOctave" };
        const char* names[] = { "Gleich", "Sekunde", "Terz", "Quarte", "Quinte", "Oktave" };
        for (int i = 0; i < 6; ++i)
        {
            auto& sl = sliders[i];
            sl.setSliderStyle (juce::Slider::LinearBarVertical);
            sl.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            sl.setColour (juce::Slider::trackColourId, juce::Colour (0xffb9a8ff).withAlpha (0.75f));
            addAndMakeVisible (sl);
            atts[i] = fkAttach<juce::AudioProcessorValueTreeState::SliderAttachment> (st, ids[i], sl);
            sl.onDragEnd = changed;
            labels[i].setText (juce::String::fromUTF8 (names[i]), juce::dontSendNotification);
            labels[i].setJustificationType (juce::Justification::centred);
            labels[i].setFont (juce::FontOptions (11.0f));
            addAndMakeVisible (labels[i]);
        }
        hint.setText (juce::String::fromUTF8 ("Wie oft darf die Melodie welches Intervall benutzen? Hoch/Runter bleibt erhalten."), juce::dontSendNotification);
        hint.setFont (juce::FontOptions (11.0f));
        hint.setColour (juce::Label::textColourId, Design::C::textDim);
        addAndMakeVisible (hint);
        setSize (380, 200);
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced (10);
        onToggle.setBounds (r.removeFromTop (24));
        hint.setBounds (r.removeFromBottom (18));
        auto lab = r.removeFromBottom (16);
        const int w = r.getWidth() / 6;
        for (int i = 0; i < 6; ++i)
        {
            sliders[i].setBounds (r.removeFromLeft (w).reduced (8, 4));
            labels[i].setBounds (lab.removeFromLeft (w));
        }
    }
private:
    juce::ToggleButton onToggle;
    juce::Slider sliders[6];
    juce::Label labels[6], hint;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> toggleAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> atts[6];
};

// LFO-Griff: anklicken = LFO bearbeiten, mit der Maus auf einen beliebigen Regler ziehen = modulieren
class LfoHandle : public juce::Component, public juce::SettableTooltipClient
{
public:
    int index = 0;
    bool selected = false;
    float level = 0.0f;
    juce::String label;                                   // aktueller LFO-Wert (-1..1) für die Mini-Anzeige
    std::function<void()> onSelect;
    std::function<void (juce::Point<int>)> onDragMove, onDrop;
    LfoHandle() { setMouseCursor (juce::MouseCursor::DraggingHandCursor); setRepaintsOnMouseActivity (true); }
    void paint (juce::Graphics& g) override
    {
        static const juce::Colour cs[] = { Design::C::mod, Design::C::mod.interpolatedWith (Design::C::text, 0.4f), Design::C::mod.interpolatedWith (Design::C::accent, 0.45f), Design::C::mod.darker (0.35f) };   // D2: Modulationsfarbe
        const juce::Colour c = cs[index & 3];
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (selected ? c.withAlpha (0.9f) : c.withAlpha (isMouseOver() ? 0.32f : 0.18f));
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (c.brighter (0.4f));
        g.drawRoundedRectangle (r, 6.0f, 1.2f);
        // Griff-Punkte
        auto grip = r.removeFromLeft (16.0f).reduced (5.0f, 6.0f);
        g.setColour (selected ? Design::C::bg : juce::Colours::white.withAlpha (0.7f));
        for (int y = 0; y < 3; ++y) for (int x = 0; x < 2; ++x)
            g.fillEllipse (grip.getX() + (float) x * 4.0f, grip.getY() + (float) y * (grip.getHeight() / 2.0f) - 1.0f, 2.4f, 2.4f);
        // Mini-Welle (Live-Wert)
        auto meter = r.removeFromRight (8.0f).reduced (1.0f, 4.0f);
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillRoundedRectangle (meter, 2.0f);
        const float h = meter.getHeight() * 0.5f * std::abs (level);
        g.setColour (juce::Colour (0xff4fe3c1));
        g.fillRect (meter.getX(), level >= 0 ? meter.getCentreY() - h : meter.getCentreY(), meter.getWidth(), h);
        g.setColour (selected ? Design::C::bg : juce::Colours::white);
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawFittedText (label.isNotEmpty() ? label : "LFO " + juce::String (index + 1), r.toNearestInt(), juce::Justification::centred, 1, 0.7f);
    }
    void mouseDown (const juce::MouseEvent&) override { dragging = false; }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (e.getDistanceFromDragStart() > 5) dragging = true;
        if (dragging && onDragMove) onDragMove (e.getScreenPosition());
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (dragging) { if (onDrop) onDrop (e.getScreenPosition()); }
        else if (onSelect) onSelect();
        dragging = false;
    }
private:
    bool dragging = false;
};

// Regler mit Modulations-Funktionen: Rechtsklick = Modulations-Menü, Alt + Ziehen = Modulationsstärke
class ModSlider : public juce::Slider
{
public:
    using juce::Slider::Slider;
    std::function<bool (const juce::MouseEvent&)> onModMouseDown;     // true = Ereignis übernommen
    std::function<void (const juce::MouseEvent&)> onModDrag, onModUp;
    void mouseDown (const juce::MouseEvent& e) override
    {
        modDragging = false;
        if (onModMouseDown && onModMouseDown (e)) { modDragging = ! e.mods.isPopupMenu(); return; }
        juce::Slider::mouseDown (e);
    }
    void mouseDrag (const juce::MouseEvent& e) override { if (modDragging) { if (onModDrag) onModDrag (e); return; } juce::Slider::mouseDrag (e); }
    void mouseUp (const juce::MouseEvent& e) override { if (modDragging) { modDragging = false; if (onModUp) onModUp (e); return; } juce::Slider::mouseUp (e); }
private:
    bool modDragging = false;
};

class ModCombo : public fk::StepComboBox
{
public:
    std::function<bool (const juce::MouseEvent&)> onModMouseDown;
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (onModMouseDown && onModMouseDown (e)) return;
        juce::ComboBox::mouseDown (e);
    }
};

// Hintergrund der unteren Leiste (deckt die Seite darunter ab)
class DockBackground : public juce::Component
{
public:
    std::function<void (juce::Graphics&)> painter;
    DockBackground() { setOpaque (true); }
    void paint (juce::Graphics& g) override { if (painter) painter (g); }
};

class FractalKeysEditor : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    explicit FractalKeysEditor (FractalKeysProcessor&);
    ~FractalKeysEditor() override;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;   // 17.12.: Klick auf die Build-Zeile öffnet den Log-Ordner

    // MIDI-Dateien direkt aufs Plugin ziehen
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dropHighlight = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dropHighlight = false; repaint(); }
    void mouseEnter (const juce::MouseEvent&) override;

private:
    using APVTS = juce::AudioProcessorValueTreeState;

    struct Ctrl
    {
        std::unique_ptr<juce::Component> comp;
        std::unique_ptr<juce::Label> label;
        std::unique_ptr<APVTS::SliderAttachment> sa;
        std::unique_ptr<APVTS::ComboBoxAttachment> ca;
        std::unique_ptr<APVTS::ButtonAttachment> ba;
    };

    FractalKeysProcessor& proc;
    PsyLook look;
    Design::Look designLook;                       // Design-System (Phase 2): zuerst nur Musterseite EINSTELLUNGEN
    std::vector<juce::Component*> designComps() ;   // Bedienelemente der Musterseite
    std::map<juce::String, Ctrl> ctrls;

    juce::TextButton modeButtons[3];
    juce::TextButton pageButtons[7];                 // Seiten wie in Serum: GENERATOR | ARP & AKKORDE
    juce::TextButton melodyPageBtn { "MELODIE" };    // MELODIE (Ansicht 10): eigenes Modul, eigene Seite
    juce::Rectangle<int> melPanels[5];               // Eingabe · Kombination/Ausgabe · Export · Live · Stimme → MIDI
    std::unique_ptr<StimmeView> stimmeView;          // Voice-to-Melody (A0 + B)
    std::unique_ptr<IdeasView> ideasView;            // MELODIE · IDEEN (4 Ideen zur Akkordfolge)
    std::unique_ptr<GeometryView> geometryView;      // KOSMOS · GEOMETRIE (Stern/Blume nach Carreño)
    std::unique_ptr<OrbitView> orbitView;            // 17.12.: Seite GEOMETRIE (Formen auf dem Kreis, Schwerkraft, Ball) – liegt über dem GENERATOR
    bool orbitPage = false;
    std::unique_ptr<XyzPadView> xyzView;             // 24.12.: Seite XYZ-PAD (drei MIDI-CCs) – liegt über dem aktiven Modul, die Musik spielt weiter
    bool xyzPage = false;
    std::unique_ptr<LeadCircleView> leadCircle;      // 18.12.: KREIS im LEAD-Generator (Formen = Rhythmus, Ball-Fill) – ersetzt die Seite GEOMETRIE
    juce::TextButton kosViewMuster, kosViewGeo;      // Umschalter MUSTER | GEOMETRIE
    bool kosShowGeo = false;
    std::unique_ptr<ChordSimpleView> chordSimpleView; // AKKORDE – einfache Ansicht (Standard): Ideen, Folge, Klaviatur, Spielweise
    juce::TextButton melViewPlay, melViewIdeas;      // Umschalter SPIELEN | IDEEN
    juce::TextButton melViewChordMel, melGoChords;   // dritte Ansicht AUS AKKORDEN (früher Reiter auf der Akkord-Experten-Seite)
    juce::Rectangle<int> melChordPanel, melAutoRect, melAutoHint;
    juce::TextButton melAutoBtn, melDiceBtn;   // AUTO-MELODIE auf der Seite MELODIE
    bool melShowIdeas = false;
    bool melShowChordMel = false;
    int melSeenPairs = -1, melSeenChord = -2, melSeenNext = -2, melSeenToNext = -1, melSeenMode = -1;
    int page = 0;
    juce::Rectangle<int> tabBar;
    juce::Rectangle<int> midiLeds;
    juce::Rectangle<int> genLowerTitle;                // D3: Unterbereich „RHYTHMUS & TÖNE“ im Generator                     // D3: MIDI IN/OUT-Anzeige in der Seiten-Leiste
    uint32_t seenIn = 0, seenOut = 0;
    int ledInHold = 0, ledOutHold = 0;                 // Nachleuchten in Timer-Takten
    void setPage (int p);
    juce::TextButton arpButton { "ARP" };
    juce::TextButton panicButton { "PANIC" };
    juce::TextButton initButton { "INIT" };   // Bereich auf Startwerte (Menü)
    juce::TextButton relButton;               // Beziehungs-Engine: ZUSAMMENSPIEL (Ausklapp-Panel)
    void showRelationsPanel();
    void showInitMenu();
    bool arpMore = false;
    juce::TextButton arpMoreButton { juce::String::fromUTF8 ("MEHR ▸") };
    GlowSwitch stepsSwitch { juce::String::fromUTF8 ("STEPS AN"), juce::String::fromUTF8 ("STEPS AUS"), juce::Colour (0xffb9a8ff) };
    GlowSwitch arpTabPower { "ARP", "ARP", juce::Colour (0xff6bea6b), true };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> stepsSwitchAtt, arpTabPowerAtt;
    std::unique_ptr<APVTS::ButtonAttachment> arpButtonAtt;
    juce::Rectangle<int> panelArpSeq;
    int lastModeShown = -1;
    int arpTick = 0;
    juce::TextButton catButtons[3];
    int lastCategory = -1;
    void setCategory (int c);
    void showCtrl (const juce::String& id, bool visible);
    void setCtrlLabel (const juce::String& id, const juce::String& text);
    // 15.12.: Casino-Würfel (rot, durchscheinend, weiße Augen) – beim Klick rollen sie kurz und bleiben auf neuen Augen liegen
    struct DiceButton : public juce::Button, private juce::Timer
    {
        DiceButton() : juce::Button ("Würfeln") {}
        juce::String label { juce::String::fromUTF8 ("WÜRFELN") };
        int faceA = 5, faceB = 3, frame = 0;
        float rotA = -0.25f, rotB = 0.3f, hop = 0.0f;
        static constexpr int rollFrames = 16;
        void clicked() override { frame = rollFrames; startTimerHz (30); }
        void timerCallback() override
        {
            auto& rnd = juce::Random::getSystemRandom();
            faceA = 1 + rnd.nextInt (6); faceB = 1 + rnd.nextInt (6);
            const float t = (float) frame / (float) rollFrames;   // 1 -> 0
            rotA += 0.9f * t + 0.05f; rotB -= 0.8f * t + 0.05f;
            hop = std::abs (std::sin ((float) frame * 0.9f)) * 4.0f * t;
            if (--frame <= 0) { stopTimer(); hop = 0.0f; rotA = -0.25f + (rnd.nextFloat() - 0.5f) * 0.3f; rotB = 0.3f + (rnd.nextFloat() - 0.5f) * 0.3f; }
            repaint();
        }
        // 15.12. (Runde 3): Hightech-Würfel – Rauchglas mit leuchtender Kante, Augen leuchten in der Akzentfarbe des Skins
        static void drawDie (juce::Graphics& g, juce::Rectangle<float> d, float rot, int pips, float alpha)
        {
            const auto& k = Design::activeSkin();
            juce::Graphics::ScopedSaveState ss (g);
            g.addTransform (juce::AffineTransform::rotation (rot, d.getCentreX(), d.getCentreY()));
            const float cr = d.getWidth() * 0.22f;
            g.setColour (k.accent.withAlpha (0.18f * alpha));
            g.fillRoundedRectangle (d.expanded (2.5f), cr + 2.0f);                        // Glow
            g.setGradientFill (juce::ColourGradient (k.raised.brighter (0.35f).withAlpha (0.97f * alpha), d.getX(), d.getY(),
                                                     k.bg.darker (0.4f).withAlpha (0.97f * alpha), d.getRight(), d.getBottom(), false));
            g.fillRoundedRectangle (d, cr);
            g.setColour (k.accent.withAlpha (0.85f * alpha));
            g.drawRoundedRectangle (d.reduced (0.6f), cr, 1.2f);
            g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.18f * alpha), d.getX(), d.getY(),
                                                     juce::Colours::transparentWhite, d.getCentreX(), d.getCentreY(), false));
            g.fillRoundedRectangle (d.reduced (1.5f), cr * 0.8f);                         // Glanz
            const float pr = d.getWidth() * 0.085f;
            auto pip = [&] (float fx, float fy)
            {
                const float px = d.getX() + d.getWidth() * fx, py = d.getY() + d.getHeight() * fy;
                g.setColour (k.accent.withAlpha (0.35f * alpha));
                g.fillEllipse (px - pr * 1.8f, py - pr * 1.8f, pr * 3.6f, pr * 3.6f);
                g.setColour (k.accent.brighter (0.5f).withAlpha (alpha));
                g.fillEllipse (px - pr, py - pr, pr * 2, pr * 2);
            };
            const float lo = 0.27f, mid = 0.5f, hi = 0.73f;
            if (pips % 2 == 1) pip (mid, mid);
            if (pips >= 2) { pip (lo, lo); pip (hi, hi); }
            if (pips >= 4) { pip (hi, lo); pip (lo, hi); }
            if (pips == 6) { pip (lo, mid); pip (hi, mid); }
        }
        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            auto r = getLocalBounds().toFloat().reduced (1.0f);
            const float alpha = isEnabled() ? 1.0f : 0.4f;
            if (over || down)
            {
                g.setColour (Design::C::hover.withAlpha (down ? 0.9f : 0.6f));
                g.fillRoundedRectangle (r, 6.0f);
            }
            const float h = r.getHeight() * 0.62f;
            if (label.isEmpty()) r = r.withSizeKeepingCentre (h * 1.9f + 16.0f, r.getHeight());
            drawDie (g, { r.getX() + 8.0f, r.getCentreY() - h * 0.5f - 2.0f - hop, h, h }, rotA, faceA, alpha);
            drawDie (g, { r.getX() + 8.0f + h * 0.78f, r.getCentreY() - h * 0.5f + 3.0f - hop * 0.6f, h * 0.82f, h * 0.82f }, rotB, faceB, alpha);
            if (label.isEmpty()) return;   // nur das Würfel-Symbol
            g.setColour (Design::C::text);
            g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
            g.drawText (label, r.withTrimmedLeft (h * 1.9f + 8.0f), juce::Justification::centred);
        }
    };
    DiceButton diceButton;
    juce::TextButton leadVaryButton { juce::String::fromUTF8 ("VARIATION ▾") };
    void showLeadVaryPanel();
    juce::TextButton expertButton { juce::String::fromUTF8 ("EXPERTE ▸") };
    bool expert = false;
    int modeBeforeArp = -1;
    juce::TextButton rhythmButton { "Nur Rhythmus" };
    juce::TextButton swapButton { juce::String::fromUTF8 ("Blöcke tauschen") };
    juce::TextButton splitButton { "Teilen" };
    juce::TextButton glitchButton { "GLITCH" };
    juce::TextButton fillButton { "FILL" };
    juce::TextButton transformButton { juce::String::fromUTF8 ("VERWANDELN ▾") };
    juce::TextButton intervalButton { juce::String::fromUTF8 ("INTERVALLE ▾") };
    juce::TextButton chapterButtons[psy::journey::numChapters];
    juce::TextButton jDiceButton { juce::String::fromUTF8 ("NEU WÜRFELN") };
    juce::TextButton hDiceButton { juce::String::fromUTF8 ("HELIX WÜRFELN") };
    // ---- Seite GENERATOREN ----
    GenRollView genRoll { proc };
    juce::TextButton genMasterBtn { "MASTER" }, genDiceBtn { juce::String::fromUTF8 ("NEU WÜRFELN") };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> genMasterAtt;
    juce::TextButton gOnBtn[4], gMuteBtn[4], gSoloBtn[4], gEditBtn[4];
    // Zentrale
    std::vector<std::unique_ptr<GenCard>> genCards;
    std::vector<std::vector<psy::gen::Event>> genPreview;
    int genPreviewHash = 0;
    int genDetail = -1;
    int genCardTick = 0;                 // -1 = Übersicht, sonst Detail dieses Generators
    juce::TextButton genBackBtn { juce::String::fromUTF8 ("◀  ÜBERSICHT") }, genGlobalBtn { juce::String::fromUTF8 ("GLOBAL ▾") };
    juce::TextButton abBtn { "A" }, abNewBtn { juce::String::fromUTF8 ("NEUE VARIATION") }, abPrevBtn { "<" }, abNextBtn { ">" },
                     abAcceptBtn { juce::String::fromUTF8 ("ÜBERNEHMEN") }, abDiscardBtn { juce::String::fromUTF8 ("VERWERFEN") },
                     abOrigBtn { juce::String::fromUTF8 ("ORIGINAL") };
    juce::Label abLabel;
    juce::TextButton gMuteDetail, gSoloDetail;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> gDetailAtts;
    void showGenDetail (int k);
    void refreshGenCards();
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> gBtnAtts;
    int genSel = 0;
    juce::Rectangle<int> genPanels[3];
    void setGenSelection (int k);
    static const std::vector<juce::String>& genCtrlIds();
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> chapterAtts;
    int lastMusterShown = -1;
    int lastIntelShown = -1;
    int lastSmartShown = -1;   // Voicing „Intelligent“: Regler Farbe/Breite/Glätte   // Phase B: Regler der intelligenten Melodie-Engine ein/aus
    juce::TextButton flatButton { "FLAT" };
    juce::Slider velMinSlider, velMaxSlider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> velMinAtt, velMaxAtt;
    juce::TextButton velRandomButton { "Random" };
    juce::ToggleButton velAccentToggle { "Beat betonen" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> velAccentAtt;
    std::unique_ptr<juce::Component> modifierPanel;   // 15.12.: MIDI-Modifier rechts unter MIDI-Clip
    juce::ToggleButton patternSwitch;                  // 15.12.: PATTERN an/aus im Generator (Kippschalter)
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> flatAtt;
    juce::TextButton mergeButton { juce::String::fromUTF8 ("Zusammenfügen") };
    juce::TextButton notesButton { juce::String::fromUTF8 ("Nur Töne") };
    juce::TextButton backButton { juce::String::fromUTF8 ("↶") }, fwdButton { juce::String::fromUTF8 ("↷") };
    juce::TextButton presetPrev { juce::String::fromUTF8 ("◀") }, presetNext { juce::String::fromUTF8 ("▶") };
    void stepPreset (int dir);
    juce::TextButton lockButton { juce::String::fromUTF8 ("🔒 Sperren") };   // 13.12.: Auswahl sperren/entsperren
    juce::TextButton unlockButton { juce::String::fromUTF8 ("Alle lösen") };
    juce::TextButton clearButton { juce::String::fromUTF8 ("Leeren") };
    juce::TextButton saveButton { "MIDI speichern..." };
    juce::TextButton melInterpretBtn;   // Phase B4: MIDI-Datei durch die Melodie-Engine (Ergebnis neben der Datei)
    juce::TextButton varyButton { "Variieren" };
    juce::TextButton importButton { "MIDI laden..." };
    juce::TextButton savePresetButton { "Preset speichern..." };
    juce::TextButton instrumentBtn;   // Instrument im Plugin laden (VST3)
    // JAM (12.12.): Fenster über die untere Leiste, LOOP-Schnelltaste daneben, ✂ SLICE auf der Generator-Seite
    juce::TextButton jamBtn, sliceButton;
    // 26.12.: GENERATOR – Kurve, Zauberwürfel, Ton-Würfel, Klaviatur, Live-Memory
    juce::TextButton curveButton, cubeButton, toneDiceButton;
    juce::ComboBox toneDiceBox, memBarsBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> toneDiceAtt, memBarsAtt;
    std::unique_ptr<MiniKeys> miniKeys;
    std::unique_ptr<MemoryBox> memoryBox;
    std::unique_ptr<CubeView> cubeView;
    bool cubeOpen = false;
    juce::Rectangle<int> genKeysLabel;
    juce::ToggleButton jamLoopQuick;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> jamLoopAtt;
    std::unique_ptr<JamPanel> jamPanel;
    std::unique_ptr<EvolvePanel> evolvePanel;   // 13.12.: Bass-Evolve
    juce::TextButton evolveButton;
    void showEvolvePanel();
    std::unique_ptr<juce::FileChooser> instrumentChooser;   // 13.12.: Instrument-Datei direkt wählen
    void showJamPanel();
    void updateJamBtn();
    void instrumentMenuShow();
    juce::Component* menuAnchor = nullptr;   // Anker für Akkord-Menüs, die von der Hauptseite geöffnet werden
    void updateInstrumentBtn();
    fk::StepComboBox presetBox;
    fk::StepComboBox libraryBox;                       // Bassline-Bibliothek (eigener Ordner)
    juce::TextButton libFolderButton { juce::String::fromUTF8 ("Ordner…") };
    juce::Array<juce::File> libraryList;
    void refreshLibrary();
    juce::Label infoLabel;
    juce::Array<juce::File> userPresetFiles;
    bool dropHighlight = false;
    int lastGenHash = 0;
    void refreshPresetList();
    bool regenPending = false, regenCommit = false, suppressRegen = false;
    void requestRegen (bool commit);
    juce::String describe (const juce::String& id) const;
    void showInfo (const juce::String& text);
    juce::Label historyLabel;
    juce::Label statusLabel;
    StepView stepView;
    NoteInfoBar noteInfo;
    // Phase 3: Mod-Griff am Ring eines modulierten Reglers (ziehen = Stärke, Klick = Polarität)
    int modHandleHit (const juce::String& id, juce::Component* comp, juce::Point<float> local) const;
    bool modHandleClick = false;                         // Phase 7: Infoleiste der Piano-Roll
    void updateNoteInfo();
    void applyNoteInfo (int field, const juce::String& text);
    // Mausrad-Bearbeitung (Cubase-Info-Zeile, 9.12.): eine Bewegung = ein Rückgängig-Schritt
    void wheelNoteEdit (int field, int segment, int steps, bool shift);
    bool noteEditActive = false;
    juce::uint32 noteEditTime = 0;
    ArpStepView arpView;
    MusterView musterView;
    ChordWheel chordWheel;
    ProgressionStrip progStrip;
    DialogView dialogView;
    VoicesView voicesView;
    std::vector<std::unique_ptr<LfoScope>> lfoScopes;
    std::vector<std::unique_ptr<MatrixRow>> matrixRows;
    juce::Rectangle<int> lfoCards[4], matrixPanel;
    juce::TextButton voicesPower { "STIMMEN" }, voicesNew { juce::String::fromUTF8 ("NEU WÜRFELN") };
    // STIMMEN 2.0
    DiceButton voiceDice;
    juce::TextButton voiceMutate { "MUTATE" }, voiceEvolve { "EVOLVE" }, voiceReset { "RESET" }, voiceLfo { juce::String::fromUTF8 ("LFO-ZIELE ▾") };
    juce::TextButton voiceModeBtn[2], voiceSubTabs[4];
    VoiceNetwork voiceNet { proc };
    int voiceUi = 0;                                   // 0 Creative, 1..4 Advanced-Unterseiten
    juce::Rectangle<int> voicePanels[3];
    void setVoiceUi (int u);
    void voiceLfoMenu();
    void diceVoiceParams();
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> voicesPowerAtt;
    juce::TextButton dlgPower { "DIALOG" }, dlgNew { juce::String::fromUTF8 ("NEU ANTWORTEN") };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> dlgPowerAtt;
    juce::Rectangle<int> dlgPanels[2];
    juce::TextButton subTabs[3];
    int subPage = 0;
    juce::TextButton plrButtons[3];
    juce::TextButton progBack { juce::String::fromUTF8 ("Letzten löschen") }, progClear { "Leeren" }, wheelToggle { "Tonnetz" };
    void setSubPage (int s);
    MidiDragBox dragBox;
    std::unique_ptr<juce::FileChooser> chooser;

    juce::Rectangle<int> panelChords, panelArp, panelPattern, panelGen, header;
    juce::Image ornamentImage;   // 26.12.: Muster des Skins als Bild (Blackwork, Heilige Geometrie, Labyrinth, Schamane)
    int ornamentKind = 0;
    juce::Rectangle<int> arpPanels[5];
    fk::StepComboBox arpBankBox;
    juce::TextButton arpBankPrev { "<" }, arpBankNext { ">" };
    juce::TextButton arpShapePrev { "<" }, arpShapeNext { ">" };
    juce::TextButton arpPower { "ARP" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> arpPowerAtt;
    void stepParam (const char* id, int dir);
    int lastVersion = -1, lastStep = -2, lastIn = -2, lastOut = -2, lastChordKey = -2;

    // ---- AKKORDE 2.0 ----
    ScalePads scalePads { proc };
    DiceButton chordRandom;
    juce::TextButton chordMutate { "MUTATE" }, chordPrev { "<" }, chordNext { ">" }, chordFav { "FAV +" },
                     chordFavMenu { juce::String::fromUTF8 ("FAVORITEN ▾") }, chordMoods { juce::String::fromUTF8 ("STIMMUNG ▾") };
    juce::Label chordLabel;
    juce::StringArray chordHist;
    int chordHistPos = -1, lastProgVersion = -1, lastPlayingChordUi = -2;
    bool chordNav = false;
    juce::Rectangle<int> chordPanels[4];
    juce::Rectangle<int> voicingPanel;
    juce::Rectangle<int> kzLeftCol, kzLayerRect;       // D3: KOSMOS – linke Spalte als Bereich MUSTER, Trenner AKKORD-EBENE                 // D3: Bereich VOICING (Kosmos + Voicing + Spread, nur Experte)
    // Akkorde: Power am Reiter + KREATIV-Leiste (Fraktal, Transformieren, Varianten A–D)
    GlowSwitch chordTabPower { "AKK", "AKK", juce::Colour (0xff6bea6b), true };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> chordTabPowerAtt;
    juce::TextButton chordFractal { juce::String::fromUTF8 ("FRAKTAL ▾") }, chordTransform { juce::String::fromUTF8 ("TRANSFORMIEREN ▾") };
    juce::TextButton chordVar[4];
    void chordFractalMenu();
    void chordTransformMenu();
    void chordVarClick (int slot, bool menu);
    void chordFavMenuShow();
    void moodMenuShow();
    void chordHistoryStep (int dir);
    juce::File userFile (const juce::String& name) const;
    // ---- Akkord-Erweiterungen (Längen, Spread, Melodie, Übergänge, Reise, Variationen, Library) ----
    VoicingView voicingView { proc };
    juce::TextButton chordVariationBtn { juce::String::fromUTF8 ("VARIATION ▾") }, chordLibBtn { juce::String::fromUTF8 ("LIBRARY") },
                     chordLenNew { juce::String::fromUTF8 ("NEUE LÄNGEN") };
    juce::TextButton chordLowTabs[3];
    juce::TextButton chordSmart { "SMART MUTATION" };   // Phase 4
    juce::TextButton chordExpertBtn { "EXPERTE" };      // Phase 5: Easy/Expert der AKKORDE-Seite
    bool chordExpert = true;
    int chordLowTab = 0;
    juce::Rectangle<int> chordLowRect;
    std::unique_ptr<LibraryBrowser> libBrowser;
    void chordVariationMenu();
    void showChordLibrary();
    int diceTgt() const { return juce::jlimit (0, 5, (int) proc.apvts.state.getProperty ("progDiceTgt", 0)); }
    void updateDiceLabels();
    void setParamNotify (const juce::String& id, float value);
    void syncChordLenBox();
    static const std::vector<const char*>& chordPlusIds();
    // ---- STERN-REISE 2.0 ----
    juce::TextButton jNewTrip { "NEUE REISE" }, jWarp { juce::String::fromUTF8 ("WARP ▸") }, jPrev { "<" }, jNext { ">" },
                     jFav { "FAV +" }, jFavMenu { juce::String::fromUTF8 ("REISEN ▾") };
    juce::Label jTripName;
    std::vector<uint32_t> jHist;
    int jHistPos = -1;
    void tripHistoryStep (int dir);
    void tripFavMenuShow();
    void rememberTrip();
    // ---- Fraktales Design ----
    juce::Image bgArt, headerArt;

    // ---- Untere Leiste wie in Serum: ARP | LFO | AKKORDE – auf jeder Seite aufklappbar ----
    int dock = 0;                               // Werkzeug unten (aufklappbar): 0 zu, 1 ARP, 2 LFO
    // Seiten oben: 0 GENERATOR, 1 KOSMOS, 3 DIALOG, 4 STIMMEN (Hauptseiten) und 7 AKKORDE, 8 MATRIX, 9 EINSTELLUNGEN (ganze Seite)
    int view = 0;
    int fullDock() const { return view == 7 ? 3 : view == 8 ? 4 : view == 9 ? 5 : view == 10 ? 6 : 0; }
    juce::Rectangle<int> pageRect;
    std::vector<juce::Component*> pageFront;
    void layoutDockContent (int which, juce::Rectangle<int> rect, juce::Component& bg, std::vector<juce::Component*>& frontList);
    void paintDockContent (juce::Graphics& g, int which, juce::Rectangle<int> rect);
    juce::TextButton dockTabs[5];
    // LFO-Fenster
    std::vector<std::unique_ptr<LfoListRow>> lfoRows;
    juce::TextButton lfoPencil { "Stift" }, lfoMirror { "Spiegeln" }, lfoInvert { "Invertieren" }, lfoReverse { "Umkehren" }, lfoRepeat { "Wiederholen" },
                     lfoCopy { "Kopieren" }, lfoPaste { juce::String::fromUTF8 ("Einfügen") }, lfoReset { "Reset" }, lfoPresets { juce::String::fromUTF8 ("Presets ▾") };
    juce::Label lfoTargets;
    juce::Rectangle<int> lfoListPanel, lfoKnobPanel;
    void selectLfo (int i);
    void curveTool (int tool);
    void lfoPresetMenu();
    juce::File lfoPresetFolder() const;
    // MATRIX-Fenster
    juce::TextEditor matrixFilter;
    juce::ToggleButton matrixOnlyActive { "Nur aktive" };
    juce::TextButton matrixAdd { "+ VERBINDUNG" };
    juce::Viewport matrixView;
    juce::Component matrixContent;
    int matrixHighlight = -1;
    void layoutMatrixRows();
    void pickParamForSlot (int slot, juce::Component* anchor);
    // EINSTELLUNGEN-Fenster
    juce::Rectangle<int> setPanels[5];
    juce::Rectangle<int> setHints[5];
    juce::Rectangle<int> lfoGlobalRect, matrixGlobalRect;   // Phase 3
    juce::TextButton setSyncAll { "ALLE LFOs SYNCHRONISIEREN" }, setClearMods { "ALLE MODULATIONEN ENTFERNEN" },
                     setSaveStd { "ALS STANDARD SPEICHERN" }, setLoadStd { "STANDARD LADEN" }, setFactory { "WERKSEINSTELLUNGEN" };
    fk::StepComboBox uiScaleBox;
    fk::StepComboBox skinBox;            // 15.12.: Skin (Aluminium & Holz · Schwarzes Eloxal · Graphit)
    juce::Rectangle<int> skinHint;
    // Phase 8: zentrales Tooltip-System (Hover-Verzögerung, ein/aus in EINSTELLUNGEN)
    juce::ToggleButton tipsToggle { juce::String::fromUTF8 ("Tooltips anzeigen") };
    std::unique_ptr<juce::TooltipWindow> tipWindow;
    void applyTooltips (bool on);
    juce::File standardFile() const;
    // Modulation am Regler
    bool modMouseDown (const juce::String& id, juce::Component* comp, const juce::MouseEvent& e);
    void showModMenu (const juce::String& id, juce::Component* comp);
    void editModDepth (const juce::String& id, juce::Component* comp);
    void showParam (const juce::String& id);
    void showInMatrix (int slot);
    juce::String modDragId;
    int modDragSlot = -1;
    float modDragStart = 0.0f;
    juce::Component* flashComp = nullptr;
    juce::uint32 flashUntil = 0;
    juce::Rectangle<int> dockBar, dockRect;
    DockBackground dockBg, pageBg;
    LfoHandle lfoHandles[4];
    int lfoSel = 0;
    int lfoDrag = -1;
    juce::Point<int> lfoDragPos;
    juce::Component* lfoDragTarget = nullptr;
    void setDock (int d);
    void layoutMain (juce::Rectangle<int> area);
    void layoutDock();
    void paintDock (juce::Graphics& g);
    juce::String ctrlIdAt (juce::Point<int> screenPos, juce::Component** compOut = nullptr);
    void dropLfo (int lfo, juce::Point<int> screenPos);
    std::vector<juce::Component*> dockFront;
    // KOSMOS
    juce::TextButton kzDiceButton { juce::String::fromUTF8 ("NEUES MOTIV") };
    juce::Rectangle<int> kzPanel, kzInfo;
    bool kosmosPlayerShown = false;

    void addCombo (const juce::String& id, const juce::String& text);
    void addKnob (const juce::String& id, const juce::String& text);
    void addToggle (const juce::String& id, const juce::String& text);
    void place (const juce::String& id, juce::Rectangle<int> r);
    void drawPanel (juce::Graphics&, juce::Rectangle<int>, const juce::String& title, juce::Colour accent);
    void setMode (int m);
    void timerCallback() override;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FractalKeysEditor)
};
