// FractalKeys Design-System (Masterplan V1.1, Phase 2; Werte nach Design-Vorschlag D1)
// Eine Quelle für Farben, Schrift, Abstände, Ecken und das Zeichnen der Bedienelemente.
// Regeln und Begründungen: docs/DESIGN.md. Zuerst nur auf der Musterseite EINSTELLUNGEN aktiv.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace Design
{
// ---------------- Farben (D1): ein kühles Grau in 6 Stufen + 4 Signalfarben mit fester Bedeutung ----------------
// Regel: Farbwerte stehen NUR hier. Komponenten benutzen Rollen, nie eigene Werte.
// Skin (Vorbereitung Skin-System): Ein Skin ändert NUR die Optik, nie Funktionen oder Verhalten.
// Alle Farbwerte liegen in einem Skin-Objekt; C:: verweist auf den aktiven Skin.
// Komponenten lesen ihre Farben beim Aufbau – ein Skin-Wechsel braucht später einen Neuaufbau des Editors.
struct Skin
{
    juce::String name { "Standard" };
    // Neutral – Helligkeitsstufen
    juce::Colour bg            { 0xff0c0f14 };   // N0 Hintergrund
    juce::Colour surface       { 0xff12161d };   // N1 Fläche eines Bereichs
    juce::Colour raised        { 0xff181d26 };   // N2 Titelzeile, Bedienfläche (Taste, Menü, Feld)
    juce::Colour track         { 0xff232a35 };   // N3 Regler-Spur, feine Linie
    juce::Colour borderStrong  { 0xff2e3643 };   // N4 Rand von Bedienelementen
    juce::Colour text          { 0xffe6eaf0 };   // N5 Text, Werte
    juce::Colour textDim       { 0xff9aa4b5 };   // Regler-Namen, Bereichstitel
    juce::Colour textMute      { 0xff5f6a7b };   // Hinweise, Beschriftung von Feldern
    juce::Colour hover         { 0xff1e242e };   // Bedienfläche unter der Maus (eine Stufe heller)
    // Signalfarben – jede bedeutet überall dasselbe (ein Skin darf den Ton ändern, nicht die Bedeutung)
    juce::Colour accent        { 0xff45c7f0 };   // Wert, aktiv, an
    juce::Colour mod           { 0xffa78bfa };   // nur Modulation und ihre Quellen (LFO)
    juce::Colour play          { 0xffffb648 };   // klingt gerade / Playhead
    juce::Colour danger        { 0xfff2605c };   // nur PANIC, Löschen, Fehler
};

// Aktiver Skin (Standard = Werte oben). Wird vor dem Aufbau des Editors gesetzt.
inline Skin& activeSkin() { static Skin s; return s; }

// ---------------- Farben: Rollen, die auf den aktiven Skin zeigen ----------------
// Regel: Farbwerte stehen NUR im Skin. Komponenten benutzen Rollen, nie eigene Werte.
namespace C
{
    inline const juce::Colour& bg           = activeSkin().bg;
    inline const juce::Colour& surface      = activeSkin().surface;
    inline const juce::Colour& raised       = activeSkin().raised;
    inline const juce::Colour& track        = activeSkin().track;
    inline const juce::Colour& borderStrong = activeSkin().borderStrong;
    inline const juce::Colour& text         = activeSkin().text;
    inline const juce::Colour& textDim      = activeSkin().textDim;
    inline const juce::Colour& textMute     = activeSkin().textMute;
    inline const juce::Colour& hover        = activeSkin().hover;
    inline const juce::Colour& border       = activeSkin().track;   // feine Linie
    inline const juce::Colour& accent       = activeSkin().accent;
    inline const juce::Colour& mod          = activeSkin().mod;
    inline const juce::Colour& play         = activeSkin().play;
    inline const juce::Colour& danger       = activeSkin().danger;
    inline const juce::Colour& gold         = activeSkin().play;    // (alter Name, Phase 2)
    // Zustände
    inline juce::Colour disabled (juce::Colour c) { return c.withSaturation (c.getSaturation() * 0.2f).withAlpha (0.4f); }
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

// ---------------- Abstände und Maße (D1): Grundeinheit 4 px ----------------
// Abstände nur: 4 in der Gruppe, 8 zwischen Gruppen, 16 zwischen Hauptzonen; Innenrand eines Bereichs 12.
namespace S
{
    constexpr int unit = 4;
    constexpr int xs = 4, sm = 8, md = 12, lg = 16, xl = 24;
    constexpr int inGroup = xs, betweenGroups = sm, betweenZones = lg, padding = md;
    constexpr int controlH = 26;      // Taste, Menü, Schalter, Zahlfeld
    constexpr int rowH = 64;          // einheitliche Reglerzeile (Name + Regler + Wert)
    constexpr int labelH = 16;        // Regler-Name
    constexpr int knob = 40;          // Regler-Durchmesser (einheitlich)
    constexpr int knobSmall = 32;     // nur in sehr engen Zeilen
    constexpr int valueH = 16;        // Wert unter dem Regler (mit Einheit)
    constexpr int titleH = 30;        // Titelzeile eines Bereichs
    constexpr int maxKnobsPerSection = 8;   // mehr -> „Mehr“-Bereich
    constexpr float rControl = 4.0f;  // Ecken von Bedienelementen
    constexpr float rPanel = 6.0f;    // Ecken von Bereichen
    constexpr float minFont = 11.0f;  // Mindest-Schriftgröße bei 100 %
}

// Bereich mit Titel: ruhige Fläche, eine feine Linie, kein Ornament
inline void panel (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& title)
{
    const auto rf = r.toFloat();
    g.setColour (C::surface);
    g.fillRoundedRectangle (rf, S::rPanel);
    if (title.isNotEmpty())
    {
        // Titelzeile: eine Stufe heller, feine Linie darunter (D1)
        juce::Path tb;
        tb.addRoundedRectangle (rf.getX(), rf.getY(), rf.getWidth(), (float) S::titleH, S::rPanel, S::rPanel, true, true, false, false);
        g.setColour (C::raised);
        g.fillPath (tb);
        g.setColour (C::border);
        g.drawHorizontalLine (r.getY() + S::titleH, rf.getX(), rf.getRight());
    }
    g.setColour (C::border);
    g.drawRoundedRectangle (rf.reduced (0.5f), S::rPanel, 1.0f);
    if (title.isNotEmpty())
    {
        g.setColour (C::text);
        g.setFont (T::titleFont());
        g.drawText (title.toUpperCase(), r.getX() + S::md, r.getY(), r.getWidth() - 2 * S::md, S::titleH, juce::Justification::centredLeft);
    }
}

// Innenfläche eines Bereichs (unter dem Titel)
inline juce::Rectangle<int> panelContent (juce::Rectangle<int> r)
{
    return r.withTrimmedTop (S::titleH + S::sm).reduced (S::md, 0).withTrimmedBottom (S::md);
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
