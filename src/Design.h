// FractalKeys Design-System (Masterplan V1.1, Phase 2)
// Eine Quelle für Farben, Schrift, Abstände, Ecken und das Zeichnen der Bedienelemente.
// Regeln und Begründungen: docs/DESIGN.md. Zuerst nur auf der Musterseite EINSTELLUNGEN aktiv.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace Design
{
// ---------------- Farben: Nachtblau als Grund, Teal als Akzent, Gold nur für „ausgewählt“ ----------------
namespace C
{
    const juce::Colour bg            { 0xff070b16 };   // Seitenhintergrund
    const juce::Colour surface       { 0xff0c1324 };   // Bereich (Panel)
    const juce::Colour raised        { 0xff141d33 };   // Bedienfläche (Taste, Menü, Knopf)
    const juce::Colour hover         { 0xff1b2641 };   // Bedienfläche unter der Maus
    const juce::Colour border        { 0xff1d2942 };   // feine Linie
    const juce::Colour borderStrong  { 0xff2d3d60 };   // Linie von Bedienelementen, Regler-Spur
    const juce::Colour text          { 0xffe6eefb };   // Werte, Beschriftung von Tasten
    const juce::Colour textDim       { 0xff8b9ab8 };   // Regler-Namen, Bereichstitel
    const juce::Colour textMute      { 0xff5f6d8a };   // Hinweise
    const juce::Colour accent        { 0xff6fd6e4 };   // Teal: Wert, aktiv, an
    const juce::Colour gold          { 0xffffcf6e };   // ausgewählte Seite / Auswahl
    const juce::Colour danger        { 0xffe0566a };   // PANIC, Löschen
}

// ---------------- Schrift ----------------
namespace T
{
    constexpr float caption = 10.5f;   // Hinweise
    constexpr float label   = 11.0f;   // Regler-Namen
    constexpr float value   = 12.0f;   // Werte unter Reglern
    constexpr float body    = 12.5f;   // Tasten, Menüs, Schalter
    constexpr float title   = 11.0f;   // Bereichstitel (fett, Großbuchstaben, gesperrt)
    inline juce::Font font (float size, bool bold = false) { return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain)); }
    inline juce::Font titleFont() { return font (title, true).withExtraKerningFactor (0.08f); }
}

// ---------------- Abstände und Maße (4er-Raster) ----------------
namespace S
{
    constexpr int xs = 4, sm = 8, md = 12, lg = 16, xl = 24;
    constexpr int controlH = 26;      // Taste, Menü, Schalter
    constexpr int labelH = 16;        // Regler-Name über dem Regler
    constexpr int knob = 52;          // Regler-Durchmesser (Standard)
    constexpr int knobSmall = 40;     // kleiner Regler
    constexpr int valueH = 16;        // Wert unter dem Regler
    constexpr int titleH = 30;        // Kopfzeile eines Bereichs
    constexpr float rControl = 5.0f;  // Ecken von Bedienelementen
    constexpr float rPanel = 8.0f;    // Ecken von Bereichen
}

// Bereich mit Titel: ruhige Fläche, eine feine Linie, kein Ornament
inline void panel (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& title)
{
    const auto rf = r.toFloat();
    g.setColour (C::surface);
    g.fillRoundedRectangle (rf, S::rPanel);
    g.setColour (C::border);
    g.drawRoundedRectangle (rf.reduced (0.5f), S::rPanel, 1.0f);
    if (title.isNotEmpty())
    {
        g.setColour (C::textDim);
        g.setFont (T::titleFont());
        g.drawText (title.toUpperCase(), r.getX() + S::md, r.getY(), r.getWidth() - 2 * S::md, S::titleH, juce::Justification::centredLeft);
    }
}

// Innenfläche eines Bereichs (unter dem Titel)
inline juce::Rectangle<int> panelContent (juce::Rectangle<int> r)
{
    return r.withTrimmedTop (S::titleH).reduced (S::md, 0).withTrimmedBottom (S::md);
}

// Hinweistext (klein, gedämpft)
inline void hint (juce::Graphics& g, const juce::String& t, juce::Rectangle<int> r, int lines = 3)
{
    g.setColour (C::textMute);
    g.setFont (T::font (T::caption));
    g.drawFittedText (t, r, juce::Justification::topLeft, lines, 1.0f);
}

// ---------------- LookAndFeel: einheitliche Regler, Tasten, Menüs, Schalter ----------------
class Look : public juce::LookAndFeel_V4
{
public:
    Look()
    {
        setColour (juce::Label::textColourId, C::textDim);
        setColour (juce::ComboBox::backgroundColourId, C::raised);
        setColour (juce::ComboBox::textColourId, C::text);
        setColour (juce::ComboBox::outlineColourId, C::borderStrong);
        setColour (juce::ComboBox::arrowColourId, C::textDim);
        setColour (juce::PopupMenu::backgroundColourId, C::surface);
        setColour (juce::PopupMenu::textColourId, C::text);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, C::accent.withAlpha (0.18f));
        setColour (juce::PopupMenu::highlightedTextColourId, C::text);
        setColour (juce::TextButton::buttonColourId, C::raised);
        setColour (juce::TextButton::buttonOnColourId, C::accent);
        setColour (juce::TextButton::textColourOffId, C::text);
        setColour (juce::TextButton::textColourOnId, C::accent);
        setColour (juce::Slider::textBoxTextColourId, C::text);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxHighlightColourId, C::accent.withAlpha (0.3f));
        setColour (juce::TextEditor::textColourId, C::text);
        setColour (juce::TextEditor::backgroundColourId, C::raised);
        setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
        setColour (juce::TextEditor::focusedOutlineColourId, C::accent);
        setColour (juce::ToggleButton::textColourId, C::text);
    }

    // Regler: Spur, Wert-Bogen in Teal (bipolar ab der Mitte), flacher Knopf, Zeiger-Strich
    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider& s) override
    {
        const auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (6.0f);
        const float r = std::min (b.getWidth(), b.getHeight()) * 0.5f;
        const auto c = b.getCentre();
        const float angle = start + pos * (end - start);
        const bool hot = s.isMouseOverOrDragging();
        const float alpha = s.isEnabled() ? 1.0f : 0.35f;
        const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
        const float from = bipolar ? start + (float) s.valueToProportionOfLength (0.0) * (end - start) : start;

        juce::Path track;
        track.addCentredArc (c.x, c.y, r, r, 0.0f, start, end, true);
        g.setColour (C::borderStrong.withMultipliedAlpha (alpha));
        g.strokePath (track, juce::PathStrokeType (2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        juce::Path val;
        val.addCentredArc (c.x, c.y, r, r, 0.0f, std::min (from, angle), std::max (from, angle), true);
        if (hot)
        {
            g.setColour (C::accent.withAlpha (0.18f * alpha));
            g.strokePath (val, juce::PathStrokeType (7.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        g.setColour (C::accent.withMultipliedAlpha (alpha));
        g.strokePath (val, juce::PathStrokeType (2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const float kr = r - 6.0f;
        g.setColour ((hot ? C::hover : C::raised).withMultipliedAlpha (alpha));
        g.fillEllipse (c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f);
        g.setColour (C::borderStrong.withMultipliedAlpha (alpha));
        g.drawEllipse (c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f, 1.0f);

        juce::Path ptr;
        ptr.startNewSubPath (c.x + std::sin (angle) * kr * 0.35f, c.y - std::cos (angle) * kr * 0.35f);
        ptr.lineTo (c.x + std::sin (angle) * kr * 0.85f, c.y - std::cos (angle) * kr * 0.85f);
        g.setColour (C::text.withMultipliedAlpha (alpha));
        g.strokePath (ptr, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // Wert unter dem Regler: nur Text, kein Kasten
    juce::Font getLabelFont (juce::Label& l) override
    {
        return T::font (dynamic_cast<juce::Slider*> (l.getParentComponent()) != nullptr ? T::value : T::label);
    }
    void drawLabel (juce::Graphics& g, juce::Label& l) override
    {
        if (l.isBeingEdited()) return;
        const bool isValue = dynamic_cast<juce::Slider*> (l.getParentComponent()) != nullptr;
        const float alpha = l.isEnabled() ? 1.0f : 0.35f;
        g.setColour ((isValue ? C::text : l.findColour (juce::Label::textColourId)).withMultipliedAlpha (alpha));
        g.setFont (getLabelFont (l));
        g.drawFittedText (l.getText(), l.getLocalBounds(), isValue ? juce::Justification::centred : l.getJustificationType(), 1, 1.0f);
    }

    // Tasten: flach, eine Linie; an = Teal-Rand und Teal-Schrift
    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (0.5f);
        const bool on = b.getToggleState();
        const float alpha = b.isEnabled() ? 1.0f : 0.35f;
        auto fill = over ? C::hover : C::raised;
        if (down) fill = fill.darker (0.15f);
        g.setColour (fill.withMultipliedAlpha (alpha));
        g.fillRoundedRectangle (r, S::rControl);
        if (on)
        {
            g.setColour (C::accent.withAlpha (0.14f * alpha));
            g.fillRoundedRectangle (r, S::rControl);
        }
        g.setColour ((on ? C::accent : C::borderStrong).withMultipliedAlpha (alpha));
        g.drawRoundedRectangle (r, S::rControl, 1.0f);
    }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return T::font (T::body); }
    void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool) override
    {
        const float alpha = b.isEnabled() ? 1.0f : 0.35f;
        g.setColour ((b.getToggleState() ? C::accent : C::text).withMultipliedAlpha (alpha));
        g.setFont (T::font (T::body));
        g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (S::sm, 0), juce::Justification::centred, 1, 1.0f);
    }

    // Schalter: kleines Kästchen, an = Teal gefüllt mit Haken
    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool) override
    {
        const float alpha = b.isEnabled() ? 1.0f : 0.35f;
        const auto bounds = b.getLocalBounds().toFloat();
        const float bs = 15.0f;
        const juce::Rectangle<float> box (bounds.getX() + 1.0f, bounds.getCentreY() - bs * 0.5f, bs, bs);
        const bool on = b.getToggleState();
        g.setColour ((on ? C::accent : (over ? C::hover : C::raised)).withMultipliedAlpha (alpha));
        g.fillRoundedRectangle (box, 3.0f);
        g.setColour ((on ? C::accent : C::borderStrong).withMultipliedAlpha (alpha));
        g.drawRoundedRectangle (box.reduced (0.5f), 3.0f, 1.0f);
        if (on)
        {
            juce::Path tick;
            tick.startNewSubPath (box.getX() + bs * 0.25f, box.getCentreY());
            tick.lineTo (box.getX() + bs * 0.43f, box.getY() + bs * 0.70f);
            tick.lineTo (box.getX() + bs * 0.76f, box.getY() + bs * 0.30f);
            g.setColour (C::bg);
            g.strokePath (tick, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        g.setColour (C::text.withMultipliedAlpha (alpha));
        g.setFont (T::font (T::body));
        g.drawFittedText (b.getButtonText(), bounds.withTrimmedLeft (bs + S::sm).toNearestInt(), juce::Justification::centredLeft, 1, 1.0f);
    }

    // Menü: wie eine Taste, Pfeil rechts
    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) override
    {
        const auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) w, (float) h).reduced (0.5f);
        const float alpha = box.isEnabled() ? 1.0f : 0.35f;
        g.setColour ((box.isMouseOver (true) ? C::hover : C::raised).withMultipliedAlpha (alpha));
        g.fillRoundedRectangle (r, S::rControl);
        g.setColour (C::borderStrong.withMultipliedAlpha (alpha));
        g.drawRoundedRectangle (r, S::rControl, 1.0f);
        juce::Path arrow;
        const float ax = (float) w - 16.0f, ay = (float) h * 0.5f;
        arrow.startNewSubPath (ax - 4.0f, ay - 2.0f);
        arrow.lineTo (ax, ay + 2.0f);
        arrow.lineTo (ax + 4.0f, ay - 2.0f);
        g.setColour (C::textDim.withMultipliedAlpha (alpha));
        g.strokePath (arrow, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    juce::Font getComboBoxFont (juce::ComboBox&) override { return T::font (T::body); }
    void positionComboBoxText (juce::ComboBox& box, juce::Label& l) override
    {
        l.setBounds (S::sm, 0, box.getWidth() - 30, box.getHeight());
        l.setFont (getComboBoxFont (box));
        l.setColour (juce::Label::textColourId, C::text);
    }
    juce::Font getPopupMenuFont() override { return T::font (T::body); }
};
} // namespace Design
