#include "PluginEditor.h"
#include "core/ChordDetect.h"
#include "core/NoteEdit.h"
#include "core/LenGroove.h"
#include "ModifierPanel.h"
#include "Tooltips.h"
#include "RelationsPanel.h"

using namespace psy;
using namespace PsyColours;

static juce::String U (const char* s) { return juce::String::fromUTF8 (s); }

// ============================================================================
//  Look & Feel
// ============================================================================
PsyLook::PsyLook()
{
    // D2: einheitliche Bedienelemente nach dem Design-System – flach, ruhig, Akzent nur für Wert/aktiv
    using namespace Design;
    setColour (juce::ResizableWindow::backgroundColourId, C::bg);
    setColour (juce::Label::textColourId, C::text);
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
    setColour (juce::Slider::rotarySliderFillColourId, C::accent);
    setColour (juce::ToggleButton::textColourId, C::text);
    setColour (juce::TooltipWindow::backgroundColourId, C::raised);
    setColour (juce::TooltipWindow::textColourId, C::text);
    setColour (juce::TooltipWindow::outlineColourId, C::borderStrong);
}

void PsyLook::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                float start, float end, juce::Slider& s)
{
    using namespace Design;
    const auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.0f);
    const float r = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto c = bounds.getCentre();
    const float angle = start + pos * (end - start);
    const float alpha = s.isEnabled() ? 1.0f : 0.4f;
    const bool hot = s.isMouseOverOrDragging();
    if (Design::hw())
    {
        const bool bip = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
        Design::HW::knob (g, bounds, angle, start, end, bip ? (start + end) * 0.5f : start, hot, alpha);
        return;
    }

    // Spur und Wert-Bogen (bipolare Regler von der Mitte aus)
    juce::Path track;
    track.addCentredArc (c.x, c.y, r - 2, r - 2, 0.0f, start, end, true);
    g.setColour (C::track.withMultipliedAlpha (alpha));
    g.strokePath (track, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
    const float from = bipolar ? (start + end) * 0.5f : start;
    if (std::abs (angle - from) > 0.01f)
    {
        juce::Path val;
        val.addCentredArc (c.x, c.y, r - 2, r - 2, 0.0f, juce::jmin (from, angle), juce::jmax (from, angle), true);
        g.setColour ((hot ? C::accent.brighter (0.15f) : C::accent).withMultipliedAlpha (alpha));
        g.strokePath (val, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    // Knopf: ruhige Fläche mit feinem Rand, Zeiger als Linie
    const float kr = r - 7.0f;
    g.setColour ((hot ? C::hover : C::raised).withMultipliedAlpha (alpha));
    g.fillEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2);
    g.setColour (C::borderStrong.withMultipliedAlpha (alpha));
    g.drawEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2, 1.0f);
    const juce::Point<float> tip (c.x + std::sin (angle) * (kr - 3.0f), c.y - std::cos (angle) * (kr - 3.0f));
    const juce::Point<float> base (c.x + std::sin (angle) * kr * 0.25f, c.y - std::cos (angle) * kr * 0.25f);
    g.setColour (C::text.withMultipliedAlpha (alpha));
    g.drawLine ({ base, tip }, 2.0f);
}

void PsyLook::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    using namespace Design;
    if (isSwitchButton (b)) { drawSwitchButton (g, b, over); return; }
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool on = b.getToggleState();
    const float alpha = b.isEnabled() ? 1.0f : 0.4f;
    const auto role = b.getProperties()["role"].toString();   // "danger" (PANIC, Löschen) oder "primary" (Hauptaktion)
    juce::Colour fill = over ? C::hover : C::raised, edge = C::borderStrong;
    if (on)                         { fill = C::accent.withAlpha (over ? 0.22f : 0.14f); edge = C::accent; }
    else if (role == "primary")     { fill = over ? C::accent.brighter (0.1f) : C::accent; edge = C::accent; }
    else if (role == "danger")      { fill = over ? C::danger.withAlpha (0.18f) : C::raised; edge = C::danger; }
    if (hw())
    {
        if (role == "primary" && ! on)   // 16.12.: Hauptaktion = Akzent-Fläche (kein Orange mehr)
        {
            g.setGradientFill (juce::ColourGradient (C::accent.brighter (over ? 0.35f : 0.2f).withMultipliedAlpha (alpha), 0, r.getY(),
                                                     C::accent.darker (0.15f).withMultipliedAlpha (alpha), 0, r.getBottom(), false));
            g.fillRoundedRectangle (r, 4.0f);
            g.setColour (C::accent.darker (0.5f).withMultipliedAlpha (alpha));
            g.drawRoundedRectangle (r, 4.0f, 1.0f);
            return;
        }
        if (role == "danger" && ! on)
        {
            HW::key (g, r, over, down, alpha);
            g.setColour (C::danger.withAlpha ((over ? 0.75f : 0.45f) * alpha));
            g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f);
            return;
        }
        HW::key (g, r, over, down, alpha);
        if (on) HW::keyOn (g, r, alpha);   // 16.12.: an = Akzent (einheitlich, kein Orange)
        return;
    }
    if (down) fill = fill.darker (0.2f);
    g.setColour (fill.withMultipliedAlpha (alpha));
    g.fillRoundedRectangle (r, S::rControl);
    g.setColour (edge.withMultipliedAlpha (alpha));
    g.drawRoundedRectangle (r, S::rControl, 1.0f);
}

// Wertfelder unter Reglern: ruhige Fläche ohne hellen Rahmen (beim Tippen Akzent-Rahmen)
juce::Label* PsyLook::createSliderTextBox (juce::Slider& s)
{
    auto* l = juce::LookAndFeel_V4::createSliderTextBox (s);
    l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    l->setColour (juce::Label::backgroundColourId, Design::hw() ? juce::Colours::transparentBlack : Design::C::raised);
    l->setColour (juce::Label::textColourId, Design::hw() ? Design::C::accent : Design::C::text);
    l->setColour (juce::Label::outlineWhenEditingColourId, Design::C::accent);
    l->setColour (juce::Label::backgroundWhenEditingColourId, Design::C::bg);
    return l;
}

// Hardware-Stil: Wert unter einem Regler = kleines eingelassenes Display mit Cyan-Schrift (ohne hellen Rahmen).
// Alle anderen Beschriftungen und der flache Stil bleiben beim Standard-Zeichnen.
void PsyLook::drawLabel (juce::Graphics& g, juce::Label& l)
{
    auto* sl = dynamic_cast<juce::Slider*> (l.getParentComponent());
    if (! Design::hw() || sl == nullptr || ! sl->isRotary() || l.isBeingEdited())
    {
        juce::LookAndFeel_V4::drawLabel (g, l);
        return;
    }
    const float alpha = l.isEnabled() ? 1.0f : 0.4f;
    const auto acc = Design::C::accent;
    g.setFont (l.getFont());
    g.setColour (acc.withMultipliedAlpha (alpha));
    g.drawFittedText (l.getText(), l.getLocalBounds(), juce::Justification::centred, 1, 1.0f);
}

// Schrift auf Tasten: Farbe nur aus der Rolle (an = Akzent, Hauptaktion = dunkel auf Akzent, Warnung = rot), nie aus Einzelfarben
void PsyLook::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    using namespace Design;
    if (isSwitchButton (b)) { drawSwitchButtonText (g, b); return; }
    const auto role = b.getProperties()["role"].toString();
    juce::Colour c = C::text;
    if (b.getToggleState())      c = hw() ? C::accent.brighter (0.3f) : C::accent;
    else if (role == "primary")  c = hw() ? C::bg.darker (0.5f) : C::bg;
    else if (hw())               c = C::text.withAlpha (0.88f);
    else if (role == "danger")   c = C::danger;
    g.setColour (c.withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.4f));
    g.setFont (T::font (T::body, hw() || role == "primary" || role == "danger"));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (4, 2), juce::Justification::centred, 2);
}

void PsyLook::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool)
{
    // Ein/Aus als Kippschalter (15.12., überall gleich, in jedem Skin)
    using namespace Design;
    auto r = b.getLocalBounds().toFloat();
    const bool on = b.getToggleState();
    const float alpha = b.isEnabled() ? 1.0f : 0.4f;
    const float h = switchHeight (std::min (16.0f, r.getHeight() - 4.0f));
    drawSwitch (g, r.withTrimmedLeft (2.0f).withSizeKeepingCentre (r.getWidth() - 2.0f, h), on, alpha, over);
    g.setColour ((on ? C::text : C::textDim).withMultipliedAlpha (alpha));
    g.setFont (T::font (T::body));
    g.drawFittedText (b.getButtonText(), r.toNearestInt().withTrimmedLeft ((int) (h * 1.75f) + 8), juce::Justification::centredLeft, 2);
}

void PsyLook::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    using namespace Design;
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    const bool hot = box.hasKeyboardFocus (false) || box.isMouseOver (true);
    if (hw())
    {
        HW::inset (g, r, 3.0f);
        if (hot) { g.setColour (C::accent.withAlpha (0.5f)); g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f); }
        juce::Path a;   // 16.12.: schlanker Pfeil statt orangem Dreieck
        const float ax = (float) w - 13.0f, ay = (float) h * 0.5f;
        a.startNewSubPath (ax - 3.5f, ay - 1.5f);
        a.lineTo (ax, ay + 2.0f);
        a.lineTo (ax + 3.5f, ay - 1.5f);
        g.setColour (hot ? C::accent : C::textDim);
        g.strokePath (a, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        return;
    }
    g.setColour (hot ? C::hover : C::raised);
    g.fillRoundedRectangle (r, S::rControl);
    g.setColour (hot ? C::accent : C::borderStrong);
    g.drawRoundedRectangle (r, S::rControl, 1.0f);
    juce::Path arrow;
    const float ax = (float) w - 14.0f, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 4, ay - 2, ax + 4, ay - 2, ax, ay + 3);
    g.setColour (C::textDim);
    g.fillPath (arrow);
}

// ============================================================================
//  StepView – Pianoroll
// ============================================================================
StepView::Geometry StepView::geometry (const Pattern& p) const
{
    const auto key = proc.currentKey();
    const auto gs = proc.currentGeneratorSettings();
    const int n = key.size();
    int lo = gs.lowestOctave * n;
    int hi = lo + gs.rangeOctaves * n + (gs.tone == ToneMode::RootFifthOctave ? 4 : 0);
    for (auto& s : p.steps)
        if (s.on) { lo = std::min (lo, s.degree); hi = std::max (hi, s.degree); }
    lo -= 1; hi += 1;
    if (hi - lo > 40) hi = lo + 40;

    Geometry geo;
    geo.lo = lo; geo.hi = hi; geo.steps = std::max (1, p.length());
    geo.gutter = 46.0f;
    geo.colW = ((float) getWidth() - geo.gutter) / (float) geo.steps;
    geo.rowH = rollH() / (float) (hi - lo + 1);
    return geo;
}

void StepView::paint (juce::Graphics& g)
{
    const auto p = proc.getPattern();
    const auto shownPat = proc.outputPattern (p);   // so lang, wie es klingt (Bass: Standardlänge)
    const auto geo = geometry (p);
    const auto key = proc.currentKey();
    const int n = key.size();
    const int base = proc.exportBaseDegree();
    const float w = (float) getWidth(), h = rollH();
    const float lenFactor = proc.noteLengthFactor();

    g.setGradientFill (juce::ColourGradient (bgTop.withAlpha (0.9f), 0, 0, bg, 0, h, false));
    g.fillAll();

    // Zeilen
    for (int d = geo.lo; d <= geo.hi; ++d)
    {
        const float y = h - (float) (d - geo.lo + 1) * geo.rowH;
        const bool root = posMod (d, n) == 0;
        if (root)
        {
            g.setColour (green.withAlpha (0.07f));
            g.fillRect (geo.gutter, y, w - geo.gutter, geo.rowH);
        }
        else if (posMod (d, 2) == 0)
        {
            g.setColour (juce::Colours::white.withAlpha (0.015f));
            g.fillRect (geo.gutter, y, w - geo.gutter, geo.rowH);
        }
        // Tasten links: klickbar, wählt alle Noten dieser Tonhöhe aus
        bool rowSelected = false;
        for (int i : sel)
            if (i < p.length() && p.steps[(size_t) i].on && p.steps[(size_t) i].degree == d) { rowSelected = true; break; }
        const bool black = juce::MidiMessage::isMidiNoteBlack (key.degreeToNote (base + d));
        g.setColour (rowSelected ? cyan.withAlpha (0.45f) : black ? juce::Colour (0xff0b1120) : juce::Colour (0xff1a2540));
        g.fillRect (1.0f, y + 0.5f, geo.gutter - 3.0f, geo.rowH - 1.0f);
        g.setColour (rowSelected ? juce::Colours::white : root ? green : dim);
        g.setFont (juce::jmin (12.0f, geo.rowH * 0.8f));
        g.drawText (juce::String (midiNoteName (key.degreeToNote (base + d))),
                    juce::Rectangle<float> (2, y, geo.gutter - 6, geo.rowH), juce::Justification::centredRight);
    }

    // Spalten-Linien (Beat / Takt – passt sich dem Raster an, z. B. Triolen = 3 pro Beat)
    const int spb = std::max (1, juce::roundToInt (1.0 / FractalKeysProcessor::rateToBeats (proc.param ("patRate"))));
    for (int i = 0; i <= geo.steps; ++i)
    {
        const float x = geo.gutter + (float) i * geo.colW;
        g.setColour (i % (spb * 4) == 0 ? cyan.withAlpha (0.35f) : i % spb == 0 ? line.brighter (0.35f) : line.withAlpha (0.45f));
        g.drawVerticalLine ((int) x, 0.0f, h);
    }

    // Abspielposition
    const int playing = proc.playingStep.load();
    if (playing >= 0 && playing < geo.steps)
    {
        g.setGradientFill (juce::ColourGradient (cyan.withAlpha (0.22f), 0, 0, cyan.withAlpha (0.04f), 0, h, false));
        g.fillRect (geo.gutter + (float) playing * geo.colW, 0.0f, geo.colW, h);
    }

    auto centreY = [&] (int degree) { return h - ((float) (degree - geo.lo) + 0.5f) * geo.rowH; };

    // Noten
    for (int i = 0; i < p.length(); ++i)
    {
        const auto& s = p.steps[(size_t) i];
        if (s.locked)
        {
            g.setColour (gold.withAlpha (0.07f));
            g.fillRect (geo.gutter + (float) i * geo.colW, 0.0f, geo.colW, h);
        }
        if (! s.on) continue;
        const float x = geo.gutter + (float) i * geo.colW;
        float y = h - (float) (s.degree - geo.lo + 1) * geo.rowH;
        if (s.chroma != 0)   // Halbton außerhalb der Skala: zwischen den Skalen-Zeilen, anteilig nach Halbtönen
        {
            const auto k = proc.currentKey();
            const int d = proc.exportBaseDegree() + s.degree;
            const int gap = std::max (1, k.degreeToNote (d + (s.chroma > 0 ? 1 : 0)) - k.degreeToNote (d - (s.chroma > 0 ? 0 : 1)));
            y -= (float) s.chroma / (float) gap * geo.rowH;
        }
        const float len = (float) shownPat.lengthWithFactor (i, lenFactor) * geo.colW;
        auto r = juce::Rectangle<float> (x + 1, y + 1.5f, std::max (3.0f, len - 2), geo.rowH - 3);
        const bool isRoot = posMod (s.degree, n) == 0;
        auto c = (isRoot ? green : magenta).withMultipliedBrightness (0.55f + 0.45f * s.velocity);
        if (i == playing) c = juce::Colours::white;

        if (std::abs (s.ratchet) > 1)
        {
            // Roll/Glitch: jede kleine Note einzeln, Helligkeit = ihre Velocity
            const int rr = std::abs (s.ratchet);
            const float sw = geo.colW / (float) rr;
            for (int k = 0; k < rr; ++k)
            {
                const float v = ratchetSubVelocity (p, i, k);
                auto sr = juce::Rectangle<float> (x + 1.0f + (float) k * sw, r.getY(), std::max (2.0f, sw - 1.5f), r.getHeight());
                const auto sc = (isRoot ? green : magenta).withMultipliedBrightness (0.45f + 0.55f * v);
                g.setColour (sc.withAlpha (0.3f));
                g.fillRoundedRectangle (sr.expanded (1.0f), 2.0f);
                g.setColour (i == playing ? juce::Colours::white : sc);
                g.fillRoundedRectangle (sr, 1.5f);
            }
            if (sel.count (i) > 0)
            {
                g.setColour (juce::Colours::white);
                g.drawRoundedRectangle (r.withWidth (geo.colW - 1.0f).expanded (1.0f), 3.0f, 1.5f);
            }
            continue;
        }
        g.setColour (c.withAlpha (0.25f));                     // Frost-Leuchten
        g.fillRoundedRectangle (r.expanded (1.5f), 4.0f);
        g.setGradientFill (juce::ColourGradient (c.brighter (0.35f), r.getX(), r.getY(), c.darker (0.15f), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (juce::Colours::white.withAlpha (0.35f));  // Glanzkante oben
        g.drawHorizontalLine ((int) r.getY() + 1, r.getX() + 2, r.getRight() - 2);
        if (std::abs (s.ratchet) > 1)   // Roll: Unterteilungen sichtbar machen
        {
            const int rr = std::abs (s.ratchet);
            g.setColour (bg.withAlpha (0.8f));
            for (int k = 1; k < rr; ++k)
                g.drawVerticalLine ((int) (x + geo.colW * (float) k / (float) rr), r.getY() + 1.5f, r.getBottom() - 1.5f);
        }
        if (s.locked)
        {
            g.setColour (gold);
            g.drawRoundedRectangle (r, 3.0f, 1.6f);
            // 13.12.: kleines Schloss-Symbol, damit gesperrte Noten auf einen Blick erkennbar sind
            const float sz = juce::jmin (10.0f, r.getHeight() - 2.0f, r.getWidth() - 2.0f);
            if (sz >= 6.0f)
            {
                const auto ic = juce::Rectangle<float> (r.getX() + 2.0f, r.getY() + 1.0f, sz, sz);
                const auto body = ic.withTrimmedTop (sz * 0.45f);
                juce::Path shackle;
                shackle.addCentredArc (ic.getCentreX(), body.getY(), sz * 0.27f, sz * 0.32f, 0.0f,
                                       -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, true);
                g.setColour (bg.withAlpha (0.9f));
                g.fillRoundedRectangle (body.expanded (1.0f), 1.5f);
                g.setColour (gold);
                g.strokePath (shackle, juce::PathStrokeType (1.3f));
                g.fillRoundedRectangle (body, 1.0f);
            }
        }
        if (sel.count (i) > 0)
        {
            g.setColour (juce::Colours::white);
            g.drawRoundedRectangle (r.expanded (1.0f), 3.5f, 2.0f);
            g.fillRect (r.getRight() - 3.0f, r.getY() + 2.0f, 2.0f, r.getHeight() - 4.0f);   // Griff zum Verlängern
        }
    }

    // Variationen sichtbar machen (9.12.): Was anders klingt als die Pianoroll, wird bernsteinfarben umrandet.
    // Entwicklung live: die gerade klingende Variante. Entwicklung im Clip: alle Töne, die in späteren Wiederholungen anders sind.
    {
        const int lc = proc.liveCycleUi.load();
        std::vector<psy::Pattern> shown;
        juce::String label;
        if (lc > 0 && playing >= 0)
        {
            shown.push_back (proc.liveCycleForUi (lc));
            label = juce::String::fromUTF8 ("Entwicklung live · Variante ") + juce::String (lc + 1);
        }
        else
        {
            const int key = proc.patternVersion.load() * 64 + proc.param ("expLoops") * 2 + (proc.flag ("expEvolve") ? 1 : 0);
            if (key != clipVarsKey) { clipVars = proc.clipVariantsForUi(); clipVarsKey = key; }
            shown = clipVars;
            if (! shown.empty()) label = juce::String::fromUTF8 ("VARIATIONEN an · umrandet = Töne, die in späteren Wiederholungen anders klingen (Zahl = Wiederholung) – live und im Clip gleich");
        }
        bool any = false;
        const auto amber = juce::Colour (0xffffb45a);
        for (size_t vi = 0; vi < shown.size(); ++vi)
            for (int i = 0; i < std::min (shown[vi].length(), p.length()); ++i)
            {
                const auto& v = shown[vi];
                const auto& a = v.steps[(size_t) i];
                const auto& o = p.steps[(size_t) i];
                if (! a.on || (o.on && o.degree == a.degree)) continue;
                any = true;
                const float x = geo.gutter + (float) i * geo.colW;
                const float y = h - (float) (a.degree - geo.lo + 1) * geo.rowH;
                auto r = juce::Rectangle<float> (x + 1, y + 1.5f, std::max (3.0f, geo.colW - 2), geo.rowH - 3);
                g.setColour (amber.withAlpha (lc > 0 ? 0.35f : 0.12f));
                g.fillRoundedRectangle (r, 3.0f);
                g.setColour (amber.withAlpha (lc > 0 ? 1.0f : 0.7f));
                g.drawRoundedRectangle (r, 3.0f, 1.3f);
                if (lc <= 0 && r.getHeight() >= 9.0f && r.getWidth() >= 8.0f)
                {
                    // in welcher Wiederholung diese Variante kommt (2, 3, …)
                    g.setFont (juce::FontOptions (std::min (10.0f, r.getHeight() - 1.0f), juce::Font::bold));
                    g.drawText (juce::String ((int) vi + 2), r, juce::Justification::centred);
                }
            }
        if (label.isEmpty() && proc.isBass() && proc.flag ("relChord"))   // versteckte Transposition sichtbar machen
        {
            label = juce::String::fromUTF8 ("ZUSAMMENSPIEL aktiv: Bass folgt der Akkordfolge – der Grundton wechselt mit den Akkorden");
            any = true;
        }
        if (label.isNotEmpty())
        {
            g.setColour (amber.withAlpha (any ? 0.9f : 0.5f));
            g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
            g.drawText (label, juce::Rectangle<float> (geo.gutter + 6.0f, 3.0f, (float) getWidth() - geo.gutter - 12.0f, 14.0f), juce::Justification::centredRight);
        }
    }

    // Glide / Slide: geschwungene Pitch-Linie von der Note in die nächste – wie eine Pitch-Modulation
    for (int i = 0; i < p.length(); ++i)
    {
        const auto& s = p.steps[(size_t) i];
        if (! s.on || ! s.legato) continue;
        const int dist = p.distanceToNextNote (i);
        const int nx = (i + dist) % p.length();
        if (p.steps[(size_t) nx].degree == s.degree) continue;   // gleiche Tonhöhe: kein Glide möglich
        const float gt = juce::jlimit (0.0f, 1.0f, proc.value ("genGlide"));
        const float x0 = geo.gutter + ((float) i + (float) dist * (0.9f - 0.75f * gt)) * geo.colW;   // längere Glide-Zeit = früher losgleiten
        float x1 = geo.gutter + (float) (i + dist) * geo.colW + 2.0f;
        const float y0 = centreY (s.degree);
        const float y1 = centreY (p.steps[(size_t) nx].degree);
        x1 = std::min (x1, w - 2.0f);
        juce::Path glide;
        glide.startNewSubPath (x0, y0);
        const float mid = (x0 + x1) * 0.5f;
        glide.cubicTo (mid, y0, mid, y1, x1, y1);
        g.setColour (cyan.withAlpha (0.25f));
        g.strokePath (glide, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (juce::Colours::white.withAlpha (0.95f));
        g.strokePath (glide, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.fillEllipse (x1 - 2.5f, y1 - 2.5f, 5.0f, 5.0f);
    }

    // ---- Velocity-Spur unten (wie in Cubase) ----
    {
        const float top = rollH() + 4.0f;
        const float vh = (float) getHeight() - top - 2.0f;
        g.setColour (bg.withAlpha (0.85f));
        g.fillRect (0.0f, top - 2.0f, w, (float) getHeight() - top + 2.0f);
        g.setColour (line.brighter (0.2f));
        g.drawHorizontalLine ((int) top - 2, 0.0f, w);
        g.setColour (dim);
        g.setFont (juce::FontOptions (10.5f));
        g.drawText ("Velocity", juce::Rectangle<float> (2.0f, top, geo.gutter - 4.0f, 14.0f), juce::Justification::centredLeft);
        for (float lvl : { 0.5f, 1.0f })
        {
            g.setColour (line.withAlpha (0.5f));
            g.drawHorizontalLine ((int) (top + vh * (1.0f - lvl)), geo.gutter, w);
        }
        for (int i = 0; i < p.length(); ++i)
        {
            const auto& s = p.steps[(size_t) i];
            if (! s.on) continue;
            const float x = geo.gutter + (float) i * geo.colW;
            const float bh = vh * juce::jlimit (0.0f, 1.0f, s.velocity);
            const bool isSel = sel.count (i) > 0;
            const auto c = isSel ? juce::Colours::white : (posMod (s.degree, n) == 0 ? green : magenta);
            if (std::abs (s.ratchet) > 1)
            {
                const int rr = std::abs (s.ratchet);
                for (int k = 0; k < rr; ++k)
                {
                    const float sx = x + geo.colW * (float) k / (float) rr;
                    const float sh = vh * ratchetSubVelocity (p, i, k);
                    g.setColour (c.withAlpha (0.9f));
                    g.fillRect (sx + 0.5f, top + vh - sh, 1.8f, sh);
                    g.fillEllipse (sx - 0.8f, top + vh - sh - 2.0f, 4.0f, 4.0f);
                }
                continue;
            }
            g.setColour (c.withAlpha (0.85f));
            g.fillRect (x + 1.0f, top + vh - bh, 2.5f, bh);                     // Stiel wie in Cubase
            g.fillEllipse (x - 0.5f, top + vh - bh - 2.5f, 5.5f, 5.5f);
            g.setColour (c.withAlpha (0.18f));
            g.fillRect (x + 3.5f, top + vh - bh, std::max (0.0f, geo.colW * 0.6f - 3.0f), bh);
        }
    }

    // 26.12.: Tonhöhen-Kurve über dem Pattern – die Linie gibt die Tonhöhe vor, die Noten liegen darauf
    if (curveOn())
    {
        const auto cv = drag == Drag::Curve ? curveEdit : proc.pitchCurve();
        const float lowest = (float) proc.pcLowest(), range = (float) proc.pcRange();
        auto yOf = [&] (float v) { return h - (((lowest + v * range) - (float) geo.lo) + 0.5f) * geo.rowH; };
        const float x0 = geo.gutter, x1 = w - 1.0f;
        juce::Path line, area;
        for (int i = 0; i <= 240; ++i)
        {
            const double pos = (double) i / 240.0;
            const juce::Point<float> q (x0 + (float) pos * (x1 - x0), yOf (psy::pitchcurve::valueAt (cv, pos)));
            if (i == 0) { line.startNewSubPath (q); area.startNewSubPath (q.x, h); area.lineTo (q); } else { line.lineTo (q); area.lineTo (q); }
        }
        area.lineTo (x1, h); area.closeSubPath();
        const auto cc = Design::C::play;
        g.setGradientFill (juce::ColourGradient (cc.withAlpha (0.16f), 0.0f, 0.0f, cc.withAlpha (0.02f), 0.0f, h, false));
        g.fillPath (area);
        g.setColour (cc.withAlpha (0.22f)); g.strokePath (line, juce::PathStrokeType (7.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (cc); g.strokePath (line, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        for (int k = 0; k < cv.n; ++k)
        {
            const float x = juce::jlimit (x0 + 5.0f, x1 - 5.0f, x0 + (float) k / (float) (cv.n - 1) * (x1 - x0)), y = yOf (cv.v[(size_t) k]);
            g.setColour (Design::C::bg); g.fillEllipse (x - 5.5f, y - 5.5f, 11.0f, 11.0f);
            g.setColour (k == lastCurvePt && drag == Drag::Curve ? juce::Colours::white : cc); g.drawEllipse (x - 4.5f, y - 4.5f, 9.0f, 9.0f, 2.0f);
        }
        g.setColour (cc.withAlpha (0.9f)); g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
        g.drawText (U ("KURVE AN  ·  Punkte ziehen = Tonhöhe  ·  Rechtsklick = Formen"), juce::Rectangle<float> (geo.gutter + 6.0f, 3.0f, w - geo.gutter - 12.0f, 14.0f), juce::Justification::centredRight);
    }

    if (drag == Drag::Marquee && ! marquee.isEmpty())
    {
        g.setColour (cyan.withAlpha (0.12f));
        g.fillRect (marquee);
        g.setColour (cyan.withAlpha (0.8f));
        g.drawRect (marquee, 1.0f);
    }

    g.setColour (line.brighter (0.2f));
    g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 4.0f, 1.0f);
}

bool StepView::hit (const juce::MouseEvent& e, const Pattern& p, int& step, int& degree) const
{
    const auto geo = geometry (p);
    if (e.position.x < geo.gutter) return false;
    step = juce::jlimit (0, geo.steps - 1, (int) ((e.position.x - geo.gutter) / geo.colW));
    const int row = (int) ((rollH() - e.position.y) / geo.rowH);
    degree = juce::jlimit (geo.lo, geo.hi, geo.lo + row);
    return true;
}

int StepView::noteAt (juce::Point<float> pos, const Pattern& p, bool& onRightEdge) const
{
    const auto geo = geometry (p);
    const float h = rollH();
    const float lenFactor = proc.noteLengthFactor();
    const auto shownPat = proc.outputPattern (p);
    onRightEdge = false;
    for (int i = p.length() - 1; i >= 0; --i)
    {
        const auto& s = p.steps[(size_t) i];
        if (! s.on) continue;
        const float x = geo.gutter + (float) i * geo.colW;
        const float y = h - (float) (s.degree - geo.lo + 1) * geo.rowH;
        const float len = std::max (4.0f, (float) shownPat.lengthWithFactor (i, lenFactor) * geo.colW);
        // Trefferfläche: mindestens eine ganze Rasterzelle (kurze Noten sind sonst kaum zu treffen), etwas Toleranz in der Höhe
        const float hitLen = std::max (len, geo.colW * 0.95f);
        const float tol = std::min (2.0f, geo.rowH * 0.2f);
        if (pos.x >= x && pos.x <= x + hitLen && pos.y >= y - tol && pos.y <= y + geo.rowH + tol)
        {
            onRightEdge = len >= 14.0f ? pos.x >= x + len - std::max (5.0f, std::min (9.0f, len * 0.3f)) : pos.x > x + len;
            return i;
        }
    }
    return -1;
}

void StepView::commit (const Pattern& p, bool toHistory)
{
    proc.setPattern (p, toHistory);
    proc.patternFromImport = true;   // von Hand bearbeitet -> Regler-Vorschau überschreibt es nicht
    repaint();
}

void StepView::mouseMove (const juce::MouseEvent& e)
{
    if (curveOn() && e.position.y <= rollH() && e.position.x >= 46.0f) { setMouseCursor (juce::MouseCursor::UpDownResizeCursor); return; }
    bool edge = false;
    const int n = noteAt (e.position, proc.getPattern(), edge);
    setMouseCursor (n < 0 ? juce::MouseCursor::NormalCursor
                          : edge ? juce::MouseCursor::LeftRightResizeCursor
                                 : juce::MouseCursor::DraggingHandCursor);
}

void StepView::moveSelection (const Pattern& from, const std::set<int>& which, int dStep, int dDeg,
                              bool copy, Pattern& out, std::set<int>& newSel) const
{
    out = from;
    newSel.clear();
    if (which.empty()) return;
    // Verschiebung so begrenzen, dass alle Noten im Pattern bleiben
    const int first = *which.begin(), last = *which.rbegin();
    dStep = juce::jlimit (-first, from.length() - 1 - last, dStep);
    if (! copy)
        for (int i : which) out.steps[(size_t) i] = {};
    for (int i : which)
    {
        Step s = from.steps[(size_t) i];
        s.degree += dDeg;
        if (copy) s.locked = false;
        out.steps[(size_t) (i + dStep)] = s;
        newSel.insert (i + dStep);
    }
}

void StepView::selectRow (int degree, bool add)
{
    const auto p = proc.getPattern();
    if (! add) sel.clear();
    int count = 0;
    for (int i = 0; i < p.length(); ++i)
        if (p.steps[(size_t) i].on && p.steps[(size_t) i].degree == degree) { sel.insert (i); ++count; }
    if (onInfo)
    {
        const auto key = proc.currentKey();
        onInfo (juce::String (count) + juce::String::fromUTF8 (" Noten auf ")
                + juce::String (midiNoteName (key.degreeToNote (proc.exportBaseDegree() + degree)))
                + juce::String::fromUTF8 (" ausgewählt. Shift = dazunehmen. Ziehen/Pfeile verschiebt alle."));
    }
    repaint();
}

void StepView::mouseDown (const juce::MouseEvent& e)
{
    grabKeyboardFocus();
    auto p = proc.getPattern();
    const auto geo = geometry (p);
    changed = false;
    drag = Drag::None;
    origPattern = p;
    downPos = e.position;

    // Velocity-Spur: klicken/ziehen setzt die Lautstärke (über mehrere Noten ziehen = malen)
    if (e.position.y > rollH() && e.position.x >= geo.gutter)
    {
        drag = Drag::Velocity;
        setVelocityAt (e.position, false);
        return;
    }

    // 26.12.: Tonhöhen-Kurve an = in der Pianoroll wird die Kurve gezogen (Noten einzeln bearbeiten: Kurve ausschalten)
    if (curveOn() && e.position.x >= geo.gutter)
    {
        if (e.mods.isPopupMenu()) { showCurveMenu(); return; }
        drag = Drag::Curve;
        curveEdit = proc.pitchCurve();
        lastCurvePt = -1;
        curveDragTo (e.position);
        return;
    }

    // Klick auf die Tasten links: alle Noten dieser Tonhöhe auswählen
    if (e.position.x < geo.gutter)
    {
        const int row = (int) ((rollH() - e.position.y) / geo.rowH);
        selectRow (juce::jlimit (geo.lo, geo.hi, geo.lo + row), e.mods.isShiftDown() || e.mods.isCommandDown());
        return;
    }

    int step, degree;
    if (! hit (e, p, step, degree)) return;
    bool edge = false;
    const int note = noteAt (e.position, p, edge);

    if (e.mods.isPopupMenu())                       // Rechtsklick: Step sperren
    {
        const int idx = note >= 0 ? note : step;
        if (note >= 0 && sel.count (note) > 0 && sel.size() > 1)   // 13.12.: Rechtsklick in eine Auswahl = ganze Auswahl
        {
            const auto msg = toggleLockSelection();
            if (onInfo) onInfo (msg);
            return;
        }
        p.steps[(size_t) idx].locked = ! p.steps[(size_t) idx].locked;
        commit (p, true);
        return;
    }
    if (e.mods.isShiftDown() && note >= 0 && ! e.mods.isCommandDown())   // Shift+Klick: Glide an/aus
    {
        const int nx = (note + p.distanceToNextNote (note)) % p.length();
        if (p.steps[(size_t) nx].degree == p.steps[(size_t) note].degree)
        {
            if (onInfo) onInfo (juce::String::fromUTF8 ("Glide geht nur zu einer anderen Tonhöhe – die nächste Note ist gleich hoch."));
            return;
        }
        p.steps[(size_t) note].legato = ! p.steps[(size_t) note].legato;
        commit (p, true);
        return;
    }

    if (note >= 0)
    {
        if (e.mods.isCommandDown())                 // Cmd+Klick: zur Auswahl dazu / weg
        {
            if (sel.count (note)) sel.erase (note); else sel.insert (note);
            repaint();
            return;
        }
        if (sel.count (note) == 0) { sel.clear(); sel.insert (note); }
        origSel = sel;
        dragNote = note;
        grabStep = step;
        grabDegree = degree;
        duplicating = e.mods.isAltDown();
        drag = edge ? Drag::Resize : Drag::Move;
        lastLength = p.steps[(size_t) note].gate;
        if (onInfo) onInfo (edge ? juce::String::fromUTF8 ("Länge ändern: nach links/rechts ziehen (Cmd = stufenlos).")
                                 : duplicating ? juce::String::fromUTF8 ("Kopie: an die neue Stelle ziehen.")
                                               : juce::String (sel.size()) + juce::String::fromUTF8 (" Note(n) verschieben. Cmd+D = duplizieren, Entf = löschen."));
        repaint();
        return;
    }

    // leere Stelle: ziehen = Auswahlrahmen, nur klicken = neue Note
    drag = Drag::Pending;
    pendingStep = step;
    pendingDegree = degree;
    origSel = (e.mods.isShiftDown() || e.mods.isCommandDown()) ? sel : std::set<int>();
}

void StepView::setVelocityAt (juce::Point<float> pos, bool)
{
    auto p = proc.getPattern();
    const auto geo = geometry (p);
    const float top = rollH() + 4.0f;
    const float vh = (float) getHeight() - top - 2.0f;
    const int step = (int) std::floor ((pos.x - geo.gutter) / geo.colW);
    if (step < 0 || step >= p.length()) return;
    // Note an diesem Step, sonst die Note, die hier gerade klingt
    int idx = -1;
    for (int k = step; k >= 0 && k >= step - 16; --k)
        if (p.steps[(size_t) k].on) { idx = k; break; }
    if (idx < 0) return;
    const float v = juce::jlimit (0.05f, 1.0f, (top + vh - pos.y) / vh);
    auto& target = p.steps[(size_t) idx];
    if (std::abs (target.ratchet) > 1)
    {
        // Roll-Note: genau die kleine Note unter der Maus bekommt ihre eigene Velocity
        bakeSubVelocities (p);
        const int rr = std::abs (target.ratchet);
        const float x0 = geo.gutter + (float) idx * geo.colW;
        const int k = juce::jlimit (0, rr - 1, (int) std::floor ((pos.x - x0) / (geo.colW / (float) rr)));
        target.sub[(size_t) k] = v;
        target.subSet = true;
        changed = true;
        if (onInfo) onInfo ("Roll-Note " + juce::String (k + 1) + "/" + juce::String (rr) + ": Velocity " + juce::String (juce::roundToInt (v * 127.0f)));
        commit (p, false);
        return;
    }
    // ausgewählte Note -> alle ausgewählten bekommen die Änderung
    if (sel.count (idx) > 0 && sel.size() > 1)
    {
        const float delta = v - p.steps[(size_t) idx].velocity;
        for (int i : sel)
            if (i < p.length() && p.steps[(size_t) i].on)
                p.steps[(size_t) i].velocity = juce::jlimit (0.05f, 1.0f, p.steps[(size_t) i].velocity + delta);
    }
    else
        p.steps[(size_t) idx].velocity = v;
    changed = true;
    if (onInfo) onInfo ("Velocity " + juce::String (juce::roundToInt (v * 127.0f)));
    commit (p, false);
}

void StepView::randomVelocity (int lo, int hi, bool accent)
{
    auto p = proc.getPattern();
    if (lo > hi) std::swap (lo, hi);
    auto& rnd = juce::Random::getSystemRandom();
    const int spb = std::max (1, juce::roundToInt (1.0 / FractalKeysProcessor::rateToBeats (proc.param ("patRate"))));
    auto randVel = [&] (bool strong)
    {
        int a = lo, b = hi;
        if (accent) { const int third = (hi - lo) / 3; if (strong) a = hi - third; else b = hi - third; }
        return (float) (a + rnd.nextInt (std::max (1, b - a + 1))) / 127.0f;
    };
    int count = 0;
    for (int i = 0; i < p.length(); ++i)
    {
        auto& st = p.steps[(size_t) i];
        if (! st.on || (! sel.empty() && sel.count (i) == 0)) continue;
        const bool strong = (i % spb == 0) || (i % spb == 1 && ! p.steps[(size_t) (i - 1)].on);   // Beat bzw. erste Note nach der Kick
        st.velocity = randVel (strong);
        if (std::abs (st.ratchet) > 1)
        {
            // Roll bleibt ein Roll: zufällige Werte, aber sortiert (steigend bzw. fallend)
            std::array<float, 4> v {};
            for (auto& x : v) x = randVel (false);
            std::sort (v.begin(), v.end());
            if (st.ratchet < 0) std::reverse (v.begin(), v.end());
            st.sub = v;
            st.subSet = true;
        }
        ++count;
    }
    commit (p, true);
    if (onInfo) onInfo ("Velocity zufällig " + juce::String (lo) + "–" + juce::String (hi) + (accent ? " (Beat betont)" : "") + " bei "
                        + juce::String (count) + (sel.empty() ? " Noten (alle)" : " ausgewählten Noten"));
}

// 26.12.: Tonhöhen-Kurve mit der Maus ziehen. Über mehrere Punkte ziehen = malen (Punkte dazwischen werden mitgenommen).
void StepView::curveDragTo (juce::Point<float> pos)
{
    const auto geo = geometry (proc.getPattern());
    const float w = (float) getWidth(), h = rollH();
    const int n = juce::jlimit (2, psy::pitchcurve::maxPts, curveEdit.n);
    const double pos01 = juce::jlimit (0.0, 1.0, (double) (pos.x - geo.gutter) / (double) std::max (1.0f, w - 1.0f - geo.gutter));
    const int k = juce::jlimit (0, n - 1, (int) std::lround (pos01 * (double) (n - 1)));
    const float lowest = (float) proc.pcLowest(), range = (float) std::max (1, proc.pcRange());
    const float deg = (h - pos.y) / geo.rowH - 0.5f + (float) geo.lo;
    const float v = juce::jlimit (0.0f, 1.0f, (deg - lowest) / range);
    if (lastCurvePt >= 0 && std::abs (k - lastCurvePt) > 1)
        for (int j = std::min (k, lastCurvePt) + 1; j < std::max (k, lastCurvePt); ++j)
        {
            const float t = (float) (j - lastCurvePt) / (float) (k - lastCurvePt);
            curveEdit.v[(size_t) j] = lastCurveVal + (v - lastCurveVal) * t;
        }
    curveEdit.v[(size_t) k] = v;
    lastCurvePt = k; lastCurveVal = v;
    proc.setPitchCurve (curveEdit, false);
    if (onInfo)
    {
        const auto key = proc.currentKey();
        const int d = psy::pitchcurve::degreeFor (v, proc.pcLowest(), proc.pcRange());
        onInfo (U ("Kurve, Punkt ") + juce::String (k + 1) + U (": ") + juce::String (midiNoteName (key.degreeToNote (proc.exportBaseDegree() + d)))
                + (v <= 0.001f ? U ("  (tiefster Ton)") : v >= 0.999f ? U ("  (höchster Ton)") : juce::String()));
    }
    repaint();
}

void StepView::showCurveMenu()
{
    juce::PopupMenu m, shapes, pts;
    for (int i = 0; i < 8; ++i) shapes.addItem (100 + i, U (psy::pitchcurve::shapeName (i)));
    const int n = proc.pitchCurve().n;
    pts.addItem (205, U ("5 Punkte (grob)"), true, n == 5);
    pts.addItem (209, U ("9 Punkte"), true, n == 9);
    pts.addItem (216, U ("16 Punkte (fein)"), true, n == 16);
    m.addSectionHeader (U ("TONHÖHEN-KURVE"));
    m.addSubMenu (U ("Form"), shapes);
    m.addSubMenu (U ("Punkte"), pts);
    m.addItem (1, U ("Kurve an das Pattern anlegen"));
    m.addSeparator();
    m.addItem (2, U ("Kurve ausschalten (Pattern bleibt)"));
    juce::Component::SafePointer<StepView> self (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [self] (int r)
    {
        if (self == nullptr || r <= 0) return;
        auto& pr = self->proc;
        if (r >= 100 && r < 108) { pr.setPitchCurve (psy::pitchcurve::shape (r - 100, pr.pitchCurve().n), true); if (self->onInfo) self->onInfo (U ("Kurve: ") + U (psy::pitchcurve::shapeName (r - 100))); }
        else if (r >= 200)
        {
            const auto old = pr.pitchCurve();
            psy::pitchcurve::Curve c; c.n = r - 200;
            for (int i = 0; i < c.n; ++i) c.v[(size_t) i] = psy::pitchcurve::valueAt (old, (double) i / (double) (c.n - 1));
            pr.setPitchCurve (c, true);
        }
        else if (r == 1) { pr.setPitchCurve (psy::pitchcurve::fromPattern (pr.getPattern(), pr.pcLowest(), pr.pcRange(), pr.pitchCurve().n), true); }
        else if (r == 2) { if (self->onInfo) self->onInfo (pr.setPitchCurveOn (false)); }
        self->repaint();
    });
}

void StepView::mouseDrag (const juce::MouseEvent& e)
{
    if (drag == Drag::Curve) { curveDragTo (e.position); return; }
    if (drag == Drag::Velocity) { setVelocityAt (e.position, false); return; }
    if (drag == Drag::Pending && e.position.getDistanceFrom (downPos) > 4.0f)
        drag = Drag::Marquee;

    if (drag == Drag::Marquee)
    {
        marquee = juce::Rectangle<float> (downPos, e.position);
        const auto geo = geometry (origPattern);
        const float h = rollH();
        const float lenFactor = proc.noteLengthFactor();
        const auto shownPat = proc.outputPattern (origPattern);
        sel = origSel;
        for (int i = 0; i < origPattern.length(); ++i)
        {
            const auto& s = origPattern.steps[(size_t) i];
            if (! s.on) continue;
            const float x = geo.gutter + (float) i * geo.colW;
            const float y = h - (float) (s.degree - geo.lo + 1) * geo.rowH;
            const float len = std::max (4.0f, (float) shownPat.lengthWithFactor (i, lenFactor) * geo.colW);
            if (marquee.intersects (juce::Rectangle<float> (x, y, len, geo.rowH))) sel.insert (i);
        }
        repaint();
        return;
    }

    if ((drag != Drag::Move && drag != Drag::Resize) || dragNote < 0 || dragNote >= origPattern.length()) return;
    const auto geo = geometry (origPattern);
    Pattern p = origPattern;

    if (drag == Drag::Move)
    {
        int step, degree;
        if (! hit (e, p, step, degree)) return;
        const int dStep = step - grabStep, dDeg = degree - grabDegree;
        if (dStep == 0 && dDeg == 0 && ! changed) return;
        std::set<int> newSel;
        moveSelection (origPattern, origSel, dStep, dDeg, duplicating, p, newSel);
        sel = newSel;
    }
    else // Resize: alle ausgewählten Noten bekommen dieselbe Längenänderung
    {
        const float lenFactor = std::max (0.1f, proc.noteLengthFactor());
        float endSteps = (e.position.x - geo.gutter) / geo.colW - (float) dragNote;
        if (! e.mods.isCommandDown())
        {
            // 15.12.: Raster 1/32 an = auf Zweiunddreißigstel einrasten, sonst wie bisher auf 1/4 Step
            const double sb = FractalKeysProcessor::rateToBeats (proc.param ("patRate"));
            const float q = proc.flag ("lenSnap32") && sb > 0.0 ? (float) (0.125 / sb) : 0.25f;
            endSteps = std::max (q, std::round (endSteps / q) * q);
        }
        const float shown = juce::jlimit (0.25f, (float) (p.length() - dragNote) + 1.0f, endSteps);
        const float dist = (float) origPattern.distanceToNextNote (dragNote);
        // über die nächste Note hinaus gezogen = Überlappung (wird nicht vom Notenlängen-Regler gekürzt)
        const float newGate = juce::jlimit (0.05f, 16.0f, shown >= dist - 0.02f ? shown : shown / lenFactor);
        const float delta = newGate - origPattern.steps[(size_t) dragNote].gate;
        for (int i : origSel)
        {
            auto& s = p.steps[(size_t) i];
            s.gate = juce::jlimit (0.05f, 16.0f, origPattern.steps[(size_t) i].gate + delta);
            // Überlappung zu einer anderen Tonhöhe = Glide, zurückgezogen = kein Glide
            const int nx = (i + p.distanceToNextNote (i)) % p.length();
            const double dNext = p.distanceToNextNote (i);
            const bool over = (double) s.gate >= dNext - 0.02;
            s.legato = over && p.steps[(size_t) nx].degree != s.degree;
            // bis an/über die nächste Note gezogen = sicher überlappen (sonst trifft Note-Aus genau auf Note-An -> kein Glide)
            if (s.legato) s.gate = std::max (s.gate, (float) dNext + 0.25f);
        }
        lastLength = newGate;
        if (onInfo && shown >= dist - 0.02f)
            onInfo (juce::String::fromUTF8 ("Überlappt die nächste Note – bei anderer Tonhöhe = Glide (Serum: Mono + Legato + Porta)."));
    }
    changed = true;
    commit (p, false);
}

void StepView::mouseUp (const juce::MouseEvent&)
{
    if (drag == Drag::Curve)
    {
        proc.setPitchCurve (curveEdit, true);   // ein Rückgängig-Schritt pro Zug
        drag = Drag::None; lastCurvePt = -1;
        repaint();
        return;
    }
    if (drag == Drag::Pending && sel.size() > 1 && origSel.empty())   // Klick ins Leere hebt Mehrfachauswahl auf
    {
        sel.clear();
    }
    else if (drag == Drag::Pending)                 // nur geklickt: neue Note setzen
    {
        auto p = proc.getPattern();
        auto& s = p.steps[(size_t) pendingStep];
        s.on = true;
        s.degree = pendingDegree;
        s.gate = juce::jlimit (0.25f, 16.0f, lastLength);
        s.velocity = 0.85f;
        s.legato = false;
        sel.clear();
        sel.insert (pendingStep);
        commit (p, true);
    }
    else if (changed)
        commit (proc.getPattern(), true);
    if (drag == Drag::Marquee && onInfo)
        onInfo (juce::String ((int) sel.size()) + juce::String::fromUTF8 (" Noten ausgewählt. Ziehen/Pfeile = verschieben, Cmd+D = duplizieren, Entf = löschen."));
    drag = Drag::None;
    marquee = {};
    changed = false;
    duplicating = false;
    repaint();
}

void StepView::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (curveOn()) return;   // Kurve an: Noten werden nicht einzeln gesetzt oder gelöscht
    auto p = proc.getPattern();
    bool edge = false;
    const int note = noteAt (e.position, p, edge);
    if (note < 0) return;
    p.steps[(size_t) note].on = false;           // Doppelklick löscht die Note
    sel.erase (note);
    drag = Drag::None;
    commit (p, true);
}

juce::String StepView::toggleLockSelection()
{
    auto p = proc.getPattern();
    std::vector<int> idx;
    for (int i : sel) if (i >= 0 && i < p.length() && p.steps[(size_t) i].on) idx.push_back (i);
    if (idx.empty())
        return juce::String::fromUTF8 ("Erst Noten auswählen (Rechteck ziehen oder anklicken), dann 🔒 drücken.");
    bool allLocked = true;
    for (int i : idx) allLocked = allLocked && p.steps[(size_t) i].locked;
    for (int i : idx) p.steps[(size_t) i].locked = ! allLocked;
    commit (p, true);
    return allLocked ? juce::String (idx.size()) + juce::String::fromUTF8 (" Noten entsperrt.")
                     : juce::String (idx.size()) + juce::String::fromUTF8 (" Noten gesperrt – Würfeln, Evolve, Fill und Slice lassen sie stehen.");
}

bool StepView::keyPressed (const juce::KeyPress& key)
{
    auto p = proc.getPattern();
    if (key == juce::KeyPress ('a', juce::ModifierKeys::commandModifier, 0))      // Cmd+A: alles
    {
        sel.clear();
        for (int i = 0; i < p.length(); ++i) if (p.steps[(size_t) i].on) sel.insert (i);
        repaint();
        return true;
    }
    if (key == juce::KeyPress::escapeKey) { sel.clear(); repaint(); return true; }
    if (key == juce::KeyPress ('z', juce::ModifierKeys::commandModifier, 0)) { proc.historyBack(); sel.clear(); repaint(); return true; }
    if (key == juce::KeyPress ('z', juce::ModifierKeys::commandModifier | juce::ModifierKeys::shiftModifier, 0)) { proc.historyForward(); sel.clear(); repaint(); return true; }

    // nur gültige, noch vorhandene Noten behalten
    for (auto it = sel.begin(); it != sel.end();)
        it = (*it < p.length() && p.steps[(size_t) *it].on) ? std::next (it) : sel.erase (it);
    if (sel.empty()) return false;
    const int n = std::max (1, proc.currentKey().size());

    if (key.getTextCharacter() == 'l' || key.getTextCharacter() == 'L')   // 13.12.: L = Auswahl sperren/entsperren
    {
        const auto msg = toggleLockSelection();
        if (onInfo) onInfo (msg);
        return true;
    }
    if (key.getTextCharacter() == 'r' || key.getTextCharacter() == 'R')
    {
        // Roll: 1 -> 2 -> 3 -> 4 -> 1
        const int next = std::abs (p.steps[(size_t) *sel.begin()].ratchet) % 4 + 1;
        for (int i : sel) { p.steps[(size_t) i].ratchet = next; p.steps[(size_t) i].subSet = false; }
        bakeSubVelocities (p);
        commit (p, true);
        if (onInfo) onInfo (next == 1 ? juce::String ("Roll aus") : "Roll: Note " + juce::String (next) + "x zerhackt");
        return true;
    }
    if (key == juce::KeyPress::deleteKey || key == juce::KeyPress::backspaceKey)
    {
        for (int i : sel) p.steps[(size_t) i].on = false;
        sel.clear();
        commit (p, true);
        return true;
    }
    if (key == juce::KeyPress ('d', juce::ModifierKeys::commandModifier, 0))
    {
        // Duplizieren: Kopie der Auswahl direkt dahinter
        const int first = *sel.begin(), last = *sel.rbegin();
        const int span = (last - first) + std::max (1, (int) std::ceil (p.steps[(size_t) last].gate - 1e-3f));
        if (last + span < p.length())
        {
            Pattern out; std::set<int> newSel;
            moveSelection (p, sel, span, 0, true, out, newSel);
            sel = newSel;
            commit (out, true);
        }
        return true;
    }
    auto shift = [&] (int dStep, int dDeg)
    {
        Pattern out; std::set<int> newSel;
        moveSelection (p, sel, dStep, dDeg, false, out, newSel);
        sel = newSel;
        commit (out, true);
        return true;
    };
    const int oct = key.getModifiers().isShiftDown() ? n : 1;
    if (key.getKeyCode() == juce::KeyPress::upKey)    return shift (0, oct);
    if (key.getKeyCode() == juce::KeyPress::downKey)  return shift (0, -oct);
    if (key.getKeyCode() == juce::KeyPress::leftKey)  return shift (-1, 0);
    if (key.getKeyCode() == juce::KeyPress::rightKey) return shift (1, 0);
    return false;
}

// ============================================================================
//  Arp-Sequenzer
// ============================================================================
ArpStepView::Layout ArpStepView::layout() const
{
    Layout L;
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    L.x0 = r.getX() + 72.0f;                  // links: Zeilen-Beschriftung
    L.colW = (r.getRight() - L.x0) / (float) psy::kMaxArpSteps;
    float heights[] = { 22.0f, 20.0f, 16.0f, 40.0f, 22.0f, 62.0f, 22.0f, 40.0f, 36.0f };   // letzte: VELOCITY (Phase 7b)
    {   // D3: Reicht die Höhe nicht (ARP-Leiste), werden die Zeilen ab AKTION gestaucht, damit LÄNGE und VELOCITY sichtbar bleiben
        float need = 9.0f * 3.0f;
        for (float h : heights) need += h;
        const float avail = r.getHeight() - 24.0f;   // 17.12.: Platz für die Zeile VORSCHAU freihalten (war abgeschnitten)
        if (avail < need)
        {
            float fixed = 9.0f * 3.0f, flex = 0.0f;
            for (int i = 0; i < 9; ++i) (i < 3 ? fixed : flex) += heights[i];
            const float f = juce::jmax (0.45f, (avail - fixed) / flex);
            for (int i = 3; i < 9; ++i) heights[i] = std::floor (heights[i] * f);
        }
    }
    for (int i = 0; i < 9; ++i) { L.rows[i] = r.removeFromTop (heights[i]); r.removeFromTop (3.0f); }
    L.rows[RowPreview] = r;
    return L;
}

ArpStepView::StatusLayout ArpStepView::statusLayout() const
{
    StatusLayout S;
    auto r = layout().rows[RowStatus].withTrimmedLeft (4.0f).withTrimmedRight (2.0f).reduced (0.0f, 1.0f);
    S.amount = r.removeFromRight (78.0f); r.removeFromRight (4.0f);
    S.evolve = r.removeFromRight (84.0f); r.removeFromRight (4.0f);
    S.randomize = r.removeFromRight (66.0f); r.removeFromRight (4.0f);
    S.tools = r.removeFromRight (96.0f); r.removeFromRight (10.0f);
    const float w = (r.getWidth() - 6.0f * 4.0f) / 7.0f;
    for (auto& c : S.chips) { c = r.removeFromLeft (w); r.removeFromLeft (4.0f); }
    return S;
}

namespace StepCol   // eindeutige Zustandsfarben für die Step-Schalter
{
    const juce::Colour on      { 0xff4ade80 };   // grün: aktiv
    const juce::Colour off     { 0xff3a4660 };   // grau: aus
    const juce::Colour playing { 0xffffd23f };   // gelb: spielt gerade
    const juce::Colour skipped { 0xffff5a5a };   // rot: durch Chance übersprungen
}
static const juce::Colour velCol { 0xffb18cff };   // Phase 7b: VELOCITY-Zeile

// Phase 7b: Höhe in der VELOCITY-Zeile -> Wert 0.05..1 (in 1/20-Schritten)
float ArpStepView::velocityAt (float y) const
{
    const auto r = layout().rows[RowVelocity].reduced (0.0f, 4.0f);
    return juce::jlimit (0.05f, 1.0f, std::round ((r.getBottom() - y) / r.getHeight() * 20.0f) / 20.0f);
}

float ArpStepView::stepParam (int step, const char* field) const
{
    return proc.apvts.getRawParameterValue ("arpS" + juce::String (step) + field)->load();
}

void ArpStepView::setStepParam (int step, const char* field, float v)
{
    if (auto* prm = proc.apvts.getParameter ("arpS" + juce::String (step) + field))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 (v));
        prm->endChangeGesture();
    }
    repaint();
}

ArpStepView::Row ArpStepView::rowAt (juce::Point<float> pos, int& col) const
{
    const auto L = layout();
    col = (int) std::floor ((pos.x - L.x0) / L.colW);
    if (pos.y >= L.rows[RowStatus].getY() && pos.y < L.rows[RowStatus].getBottom()) return RowStatus;
    if (col < 0 || col >= psy::kMaxArpSteps) return RowNone;
    for (int i = 0; i < numRows; ++i)
        if (pos.y >= L.rows[i].getY() && pos.y < L.rows[i].getBottom()) return (Row) i;
    return RowNone;
}

void ArpStepView::paint (juce::Graphics& g)
{
    const auto L = layout();
    const int numSteps = proc.param ("arpSteps");
    const int playing = proc.playingArpStep.load();
    const bool on = proc.flag ("arpOn");
    const auto rates = FractalKeysProcessor::rateNames();
    const auto full = getLocalBounds().toFloat();

    // Grund: dunkles Glas mit feinem Raster
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff0b1430), 0, 0, juce::Colour (0xff04070f), 0, full.getHeight(), false));
    g.fillRoundedRectangle (full, 8.0f);
    g.setColour (cyan.withAlpha (0.05f));
    for (float y = 6.0f; y < full.getHeight(); y += 12.0f) g.drawHorizontalLine ((int) y, L.x0, full.getRight() - 4.0f);
    g.setColour (cyan.withAlpha (0.25f));
    g.drawRoundedRectangle (full.reduced (0.5f), 8.0f, 1.0f);

    // ---- Statusleiste: zeigt immer den echten Zustand der Engine ----
    {
        const auto S = statusLayout();
        const bool hz = proc.flag ("arpHzMode");
        const int muster = proc.param ("arpMuster");
        const int shift = proc.param ("arpShift");
        const int retrig = proc.param ("arpRetrig");
        static const char* retrigShort[] = { "Launch", "jede Note", "1 Takt", "2 Takte", "4 Takte" };
        // eine klare Zeile statt vieler Lämpchen: was der Arp gerade macht
        juce::ignoreUnused (hz, muster);
        juce::String sum;
        if (! on) sum = juce::String::fromUTF8 ("ARP aus");
        else
        {
            sum << juce::String::fromUTF8 (proc.apvts.getParameter ("arpMode")->getCurrentValueAsText().toRawUTF8())
                << juce::String::fromUTF8 ("  ·  ") << proc.apvts.getParameter (proc.flag ("arpHzMode") ? "arpHz" : "arpRate")->getCurrentValueAsText()
                << juce::String::fromUTF8 ("  ·  ") << juce::String (proc.param ("arpOct")) << (proc.param ("arpOct") == 1 ? " Oktave" : " Oktaven");
            if (shift != 0) sum << juce::String::fromUTF8 ("  ·  Transpose ") << (shift > 0 ? "+" : "") << juce::String (shift);
            if (retrig != 0) sum << juce::String::fromUTF8 ("  ·  Retrigger ") << retrigShort[juce::jlimit (0, 4, retrig)];
            if (proc.flag ("latch")) sum << juce::String::fromUTF8 ("  ·  Halten");
            if (! proc.flag ("arpStepsOn")) sum << juce::String::fromUTF8 ("  ·  Steps aus");
        }
        auto chipArea = S.chips[0].getUnion (S.chips[6]);
        g.setColour (on ? StepCol::on : StepCol::off);
        g.fillEllipse (chipArea.getX() + 4.0f, chipArea.getCentreY() - 4.0f, 8.0f, 8.0f);
        g.setColour (on ? juce::Colours::white : dim);
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawFittedText (sum, chipArea.withTrimmedLeft (18.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.85f);
        auto button = [&] (juce::Rectangle<float> b, const juce::String& t, juce::Colour col)
        {
            g.setColour (col.withAlpha (0.25f));
            g.fillRoundedRectangle (b, 4.0f);
            g.setColour (col);
            g.drawRoundedRectangle (b.reduced (0.5f), 4.0f, 1.2f);
            g.setColour (juce::Colours::white);
            g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
            g.drawText (t, b, juce::Justification::centred);
        };
        button (S.tools, juce::String::fromUTF8 ("WERKZEUGE ▾"), cyan);
        button (S.randomize, juce::String::fromUTF8 ("ZUFALL"), magenta);
        button (S.evolve, juce::String::fromUTF8 ("ENTWICKELN"), gold);
        const float amt = proc.value ("arpEvoAmt");
        g.setColour (juce::Colour (0xff10182c));
        g.fillRoundedRectangle (S.amount, 4.0f);
        g.setColour (gold.withAlpha (0.35f));
        g.fillRoundedRectangle (S.amount.withWidth (S.amount.getWidth() * amt), 4.0f);
        g.setColour (text);
        g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
        g.drawText (juce::String::fromUTF8 ("Stärke ") + juce::String (juce::roundToInt (amt * 100.0f)) + " %", S.amount, juce::Justification::centred);
    }

    // Zeilen-Beschriftung mit Akzent
    const char* rowNames[] = { "", "STEP", "AN / AUS", "AKTION", "TEMPO", "CHANCE", "OKTAVE", "LÄNGE", "VELOCITY", "VORSCHAU" };
    const juce::Colour rowCol[] = { dim, dim, StepCol::on, cyan, text, magenta, green, cyan, velCol, gold };
    for (int i = 1; i < numRows; ++i)
    {
        const auto rr = L.rows[i];
        g.setColour (rowCol[i].withAlpha (0.9f));
        g.fillRoundedRectangle (5.0f, rr.getY() + 3.0f, 2.5f, std::min (16.0f, rr.getHeight() - 6.0f), 1.0f);
        g.setColour (dim);
        g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
        g.drawText (juce::String::fromUTF8 (rowNames[i]), juce::Rectangle<float> (11.0f, rr.getY(), L.x0 - 12.0f, std::min (22.0f, rr.getHeight())),
                    juce::Justification::centredLeft);
    }

    for (int c = 0; c < psy::kMaxArpSteps; ++c)
    {
        const bool enabled = stepParam (c, "E") > 0.5f;
        const bool active = c < numSteps && enabled;
        const float x = L.x0 + (float) c * L.colW;
        const bool isPlaying = on && active && c == playing;
        auto cell = [&] (int row) { return juce::Rectangle<float> (x + 2.5f, L.rows[row].getY(), L.colW - 5.0f, L.rows[row].getHeight()); };
        const float alpha = active ? 1.0f : 0.22f;

        // Pad-Hintergrund über alle Zeilen (Aktion bis Oktave)
        auto pad = cell (RowAction).getUnion (cell (RowOct)).expanded (1.5f, 3.0f);
        if (isPlaying)
        {
            g.setColour (cyan.withAlpha (0.16f));
            g.fillRoundedRectangle (pad.expanded (3.0f), 8.0f);
        }
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff15214a).withAlpha (0.85f * alpha), pad.getX(), pad.getY(),
                                                 juce::Colour (0xff0a1024).withAlpha (0.85f * alpha), pad.getX(), pad.getBottom(), false));
        g.fillRoundedRectangle (pad, 6.0f);
        g.setColour ((isPlaying ? cyan : line.brighter (0.25f)).withAlpha (isPlaying ? 0.9f : 0.5f * alpha));
        g.drawRoundedRectangle (pad, 6.0f, isPlaying ? 1.6f : 0.8f);

        // LED + Nummer
        {
            auto rn = cell (RowNumber);
            const float d = 6.0f;
            const auto led = juce::Rectangle<float> (rn.getCentreX() - d * 0.5f, rn.getBottom() - d - 1.0f, d, d);
            g.setColour (isPlaying ? cyan : (active ? cyan.withAlpha (0.25f) : line.withAlpha (0.4f)));
            g.fillEllipse (led);
            if (isPlaying) { g.setColour (cyan.withAlpha (0.35f)); g.fillEllipse (led.expanded (4.0f)); }
            g.setColour ((isPlaying ? juce::Colours::white : dim).withAlpha (alpha));
            g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
            g.drawText (juce::String (c + 1), rn.withTrimmedBottom (d + 1.0f), juce::Justification::centred);
        }

        // Step an/aus: grün aktiv, grau aus, gelb spielt, rot durch Chance übersprungen
        {
            auto re = cell (RowEnable).reduced (3.0f, 2.0f);
            const int result = proc.arpStepResult[(size_t) c].load();
            const auto col = ! enabled ? StepCol::off
                           : isPlaying ? (result == 2 ? StepCol::skipped : StepCol::playing)
                           : (on && c < numSteps && result == 2) ? StepCol::skipped
                           : c < numSteps ? StepCol::on : StepCol::off.withAlpha (0.6f);
            g.setColour (col.withAlpha (enabled ? 0.9f : 0.55f));
            g.fillRoundedRectangle (re, re.getHeight() * 0.5f);
            g.setColour (enabled ? Design::C::bg : dim);
            g.setFont (juce::FontOptions (8.5f, juce::Font::bold));
            g.drawText (enabled ? "ON" : "OFF", re, juce::Justification::centred);
        }

        // Aktion: großes Symbol + Name
        const int act = (int) std::lround (stepParam (c, "A"));
        const juce::Colour actCol = act == (int) psy::ArpAction::Rest ? dim
                                  : act == (int) psy::ArpAction::Chord ? gold
                                  : act == (int) psy::ArpAction::Random ? magenta
                                  : act == (int) psy::ArpAction::Tie ? green
                                  : act >= (int) psy::ArpAction::Skip ? gold : cyan;
        {
            auto rA = cell (RowAction).reduced (1.0f);
            g.setGradientFill (juce::ColourGradient (actCol.withAlpha ((isPlaying ? 0.55f : 0.22f) * alpha), rA.getX(), rA.getY(),
                                                     actCol.withAlpha (0.05f * alpha), rA.getX(), rA.getBottom(), false));
            g.fillRoundedRectangle (rA, 4.0f);
            auto ic = rA.removeFromTop (rA.getHeight() * 0.58f).withSizeKeepingCentre (12.0f, 10.0f);
            juce::Path sym;
            switch (act)
            {
                case 0: sym.addTriangle (ic.getX(), ic.getBottom(), ic.getRight(), ic.getBottom(), ic.getCentreX(), ic.getY()); break;
                case 1: sym.addTriangle (ic.getX(), ic.getY(), ic.getRight(), ic.getY(), ic.getCentreX(), ic.getBottom()); break;
                case 2: sym.addRoundedRectangle (ic.reduced (1.0f, 2.5f), 1.5f); break;
                case 3: for (int k = 0; k < 3; ++k) sym.addEllipse (ic.getX() + (float) k * 4.0f, ic.getY() + (k == 1 ? 0.0f : 5.0f), 3.6f, 3.6f); break;
                case 4: for (int k = 0; k < 3; ++k) sym.addRoundedRectangle (ic.getX(), ic.getY() + (float) k * 3.6f, ic.getWidth(), 2.0f, 1.0f); break;
                case 5: sym.addEllipse (ic.reduced (2.0f)); break;
                case 7: sym.addTriangle (ic.getX(), ic.getBottom(), ic.getCentreX(), ic.getBottom(), ic.getX() + ic.getWidth() * 0.25f, ic.getY());
                        sym.addTriangle (ic.getCentreX(), ic.getBottom(), ic.getRight(), ic.getBottom(), ic.getX() + ic.getWidth() * 0.75f, ic.getY()); break;
                case 8: sym.addTriangle (ic.getX(), ic.getCentreY(), ic.getRight(), ic.getCentreY(), ic.getCentreX(), ic.getY() - 1.0f);
                        sym.addRectangle (ic.getX(), ic.getBottom() - 2.0f, ic.getWidth(), 2.0f); break;
                case 9: sym.addTriangle (ic.getX(), ic.getCentreY(), ic.getRight(), ic.getCentreY(), ic.getCentreX(), ic.getBottom() + 1.0f);
                        sym.addRectangle (ic.getX(), ic.getY(), ic.getWidth(), 2.0f); break;
                case 10: sym.addTriangle (ic.getX(), ic.getY(), ic.getCentreX() - 1.0f, ic.getCentreY(), ic.getX(), ic.getBottom());
                         sym.addTriangle (ic.getRight(), ic.getY(), ic.getCentreX() + 1.0f, ic.getCentreY(), ic.getRight(), ic.getBottom()); break;
                default: sym.addRoundedRectangle (ic.getX() - 2.0f, ic.getCentreY() - 1.2f, ic.getWidth() + 4.0f, 2.4f, 1.2f); break;
            }
            g.setColour (actCol.withAlpha (alpha));
            if (act == 5) g.strokePath (sym, juce::PathStrokeType (1.4f)); else g.fillPath (sym);
            g.setFont (juce::FontOptions (L.colW < 46.0f ? 8.5f : 9.5f, juce::Font::bold));
            g.setColour ((isPlaying ? juce::Colours::white : text).withAlpha (0.9f * alpha));
            g.drawText (juce::String::fromUTF8 (psy::arpActionShort()[(size_t) juce::jlimit (0, (int) psy::arpActionShort().size() - 1, act)]).toUpperCase(), rA,
                        juce::Justification::centred);
        }

        // Tempo-Pille
        {
            const int rate = (int) std::lround (stepParam (c, "R"));
            auto rr = cell (RowRate).reduced (2.0f, 3.0f);
            g.setColour ((rate == 0 ? Design::C::surface : cyan.withAlpha (0.28f)).withMultipliedAlpha (alpha));
            g.fillRoundedRectangle (rr, rr.getHeight() * 0.5f);
            g.setColour ((rate == 0 ? dim : juce::Colours::white).withAlpha (alpha));
            g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
            g.drawText (rate == 0 ? juce::String::fromUTF8 ("—") : rates[rate - 1], rr, juce::Justification::centred);
        }

        // Chance: Verlaufsbalken mit leuchtender Kante
        {
            const float ch = stepParam (c, "C");
            auto rC = cell (RowChance).reduced (4.0f, 2.0f);
            g.setColour (Design::C::bg.withAlpha (alpha));
            g.fillRoundedRectangle (rC, 3.0f);
            auto fill = rC.reduced (2.0f);
            fill = fill.removeFromBottom (fill.getHeight() * ch);
            g.setGradientFill (juce::ColourGradient (magenta.withAlpha (alpha), 0, fill.getY(), cyan.withAlpha (0.55f * alpha), 0, fill.getBottom(), false));
            g.fillRoundedRectangle (fill, 2.0f);
            if (ch > 0.01f)
            {
                g.setColour (juce::Colours::white.withAlpha (0.85f * alpha));
                g.fillRoundedRectangle (fill.getX(), fill.getY() - 1.0f, fill.getWidth(), 2.0f, 1.0f);
                g.setColour (magenta.withAlpha (0.3f * alpha));
                g.fillRoundedRectangle (fill.getX() - 1.0f, fill.getY() - 3.0f, fill.getWidth() + 2.0f, 6.0f, 3.0f);
            }
            g.setColour (text.withAlpha (0.85f * alpha));
            g.setFont (juce::FontOptions (9.0f));
            g.drawText (juce::String (juce::roundToInt (ch * 100.0f)), rC.removeFromTop (13.0f), juce::Justification::centred);
        }

        // Oktave-Pille mit Pfeil
        {
            const int oct = (int) std::lround (stepParam (c, "O"));
            auto ro = cell (RowOct).reduced (2.0f, 2.0f);
            const auto oc = oct > 0 ? green : oct < 0 ? magenta : Design::C::surface;
            g.setColour ((oct == 0 ? oc : oc.withAlpha (0.35f)).withMultipliedAlpha (alpha));
            g.fillRoundedRectangle (ro, ro.getHeight() * 0.5f);
            g.setColour ((oct == 0 ? dim : juce::Colours::white).withAlpha (alpha));
            g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
            g.drawText (oct == 0 ? juce::String ("0") : juce::String::fromUTF8 (oct > 0 ? "▲" : "▼") + juce::String (std::abs (oct)),
                        ro, juce::Justification::centred);
        }
    }

    // Phase 7: Länge pro Step als Balken (leer gestrichelt = globales Gate). Ziehen = Länge, Doppelklick/Rechtsklick = zurück auf global
    {
        const float globalGate = proc.value ("arpGate");
        for (int c = 0; c < psy::kMaxArpSteps; ++c)
        {
            const float alpha = c < numSteps ? 1.0f : 0.3f;
            auto rl = juce::Rectangle<float> (L.x0 + (float) c * L.colW, L.rows[RowLength].getY(), L.colW, L.rows[RowLength].getHeight()).reduced (4.0f, 2.0f);
            g.setColour (Design::C::bg.withAlpha (alpha));
            g.fillRoundedRectangle (rl, 3.0f);
            const float len = stepParam (c, "L");
            const bool own = len > 0.001f;
            const float v = juce::jlimit (0.0f, 1.0f, (own ? len : globalGate) / 1.5f);
            auto bar = rl.reduced (2.0f);
            bar = bar.removeFromLeft (std::max (2.0f, bar.getWidth() * v));
            if (own)
            {
                g.setColour (cyan.withAlpha (0.75f * alpha));
                g.fillRoundedRectangle (bar, 2.0f);
            }
            else
            {
                juce::Path p; p.addRoundedRectangle (bar, 2.0f);
                juce::Path d; const float dl[] = { 3.0f, 3.0f };
                juce::PathStrokeType (1.0f).createDashedStroke (d, p, dl, 2);
                g.setColour (dim.withAlpha (0.8f * alpha));
                g.fillPath (d);
            }
            g.setColour ((own ? juce::Colours::white : dim).withAlpha (alpha));
            g.setFont (juce::FontOptions (9.0f, juce::Font::bold));
            g.drawText (own ? juce::String (juce::roundToInt (len * 100.0f)) : juce::String ("G"), rl, juce::Justification::centred);
        }
    }

    // Phase 7b: Velocity pro Step als senkrechter Balken (wie beim Virus). Leer gestrichelt = wie bisher (Anschlag der Taste).
    // Klick/Ziehen = Höhe (über mehrere Steps malen), Doppelklick/Rechtsklick = zurück auf „wie bisher“
    for (int c = 0; c < psy::kMaxArpSteps; ++c)
    {
        const float alpha = c < numSteps ? 1.0f : 0.3f;
        auto rv = juce::Rectangle<float> (L.x0 + (float) c * L.colW, L.rows[RowVelocity].getY(), L.colW, L.rows[RowVelocity].getHeight()).reduced (4.0f, 2.0f);
        g.setColour (Design::C::bg.withAlpha (alpha));
        g.fillRoundedRectangle (rv, 3.0f);
        const float vel = stepParam (c, "V");
        auto inner = rv.reduced (2.0f);
        if (vel > 0.001f)
        {
            g.setColour (velCol.withAlpha (0.8f * alpha));
            g.fillRoundedRectangle (inner.removeFromBottom (std::max (2.0f, inner.getHeight() * vel)), 2.0f);
            g.setColour (juce::Colours::white.withAlpha (alpha));
            g.setFont (juce::FontOptions (9.0f, juce::Font::bold));
            g.drawText (juce::String (juce::roundToInt (vel * 127.0f)), rv, juce::Justification::centredTop);
        }
        else
        {
            juce::Path p; p.addRoundedRectangle (inner, 2.0f);
            juce::Path d; const float dl[] = { 3.0f, 3.0f };
            juce::PathStrokeType (1.0f).createDashedStroke (d, p, dl, 2);
            g.setColour (dim.withAlpha (0.6f * alpha));
            g.fillPath (d);
            g.setColour (dim.withAlpha (alpha));
            g.setFont (juce::FontOptions (9.0f, juce::Font::bold));
            g.drawText ("-", rv, juce::Justification::centred);
        }
    }

    // Vorschau wie ein Oszilloskop: was der Arp aus Grundton/Grundakkord macht (2 Takte)
    auto pr = L.rows[RowPreview].withTrimmedTop (4.0f).withTrimmedBottom (2.0f);
    pr.setX (L.x0 + 2.0f);
    pr.setRight (full.getRight() - 4.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff02050c), 0, pr.getY(), juce::Colour (0xff07102a), 0, pr.getBottom(), false));
    g.fillRoundedRectangle (pr, 6.0f);
    g.setColour (gold.withAlpha (0.25f));
    g.drawRoundedRectangle (pr, 6.0f, 1.0f);
    const double beats = 8.0;
    for (int b = 0; b <= (int) beats * 4; ++b)
    {
        const float x = pr.getX() + (float) (b / (beats * 4.0)) * pr.getWidth();
        g.setColour (b % 16 == 0 ? gold.withAlpha (0.35f) : b % 4 == 0 ? cyan.withAlpha (0.12f) : cyan.withAlpha (0.04f));
        g.drawVerticalLine ((int) x, pr.getY() + 2.0f, pr.getBottom() - 2.0f);
    }
    const auto notes = proc.renderArp (beats, 7u);
    if (! notes.empty())
    {
        int lo = 127, hi = 0;
        for (auto& n : notes) { lo = std::min (lo, n.note); hi = std::max (hi, n.note); }
        lo -= 1; hi += 1;
        const float rowH = (pr.getHeight() - 8.0f) / (float) (hi - lo + 1);
        for (int pass = 0; pass < 2; ++pass)
            for (auto& n : notes)
            {
                const float x = pr.getX() + (float) (n.startSteps / beats) * pr.getWidth();
                const float w = std::max (3.0f, (float) (n.lengthSteps / beats) * pr.getWidth() - 1.0f);
                const float y = pr.getBottom() - 4.0f - (float) (n.note - lo + 1) * rowH;
                const auto col = posMod (n.note - proc.currentKey().root, 12) == 0 ? gold : cyan;
                auto r = juce::Rectangle<float> (x, y + 0.5f, std::min (w, pr.getRight() - x - 1.0f), std::max (2.5f, rowH - 1.5f));
                if (pass == 0) { g.setColour (col.withAlpha (on ? 0.22f : 0.08f)); g.fillRoundedRectangle (r.expanded (2.5f), 3.5f); }
                else { g.setColour (col.withAlpha (on ? 0.95f : 0.35f)); g.fillRoundedRectangle (r, 2.0f); }
            }
    }
    if (! on)
    {
        g.setColour (bg.withAlpha (0.55f));
        g.fillRoundedRectangle (pr, 6.0f);
        g.setColour (text);
        g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        g.drawText (juce::String::fromUTF8 ("ARP ist aus  –  Power-Knopf am ARP-Reiter oder ON links oben"), pr, juce::Justification::centred);
    }
    else if (! proc.flag ("arpStepsOn"))
    {
        g.setColour (bg.withAlpha (0.45f));
        g.fillRoundedRectangle (getLocalBounds().toFloat().withBottom (pr.getY() - 2.0f), 6.0f);
        g.setColour (text);
        g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        g.drawText (juce::String::fromUTF8 ("Steps aus  –  der Arp läuft gleichmäßig durch die Töne"),
                    getLocalBounds().toFloat().withBottom (pr.getY() - 2.0f), juce::Justification::centred);
    }
}

void ArpStepView::mouseDown (const juce::MouseEvent& e)
{
    int col = -1;
    const Row row = rowAt (e.position, col);
    dragCol = -1; dragRow = RowNone;
    if (row == RowNone) return;

    if (row == RowStatus)
    {
        const auto S = statusLayout();
        if (S.tools.contains (e.position))
        {
            juce::PopupMenu m;
            m.addItem (1, juce::String::fromUTF8 ("Umkehren (Reverse)"));
            m.addItem (2, juce::String::fromUTF8 ("Rotieren ◀"));
            m.addItem (3, juce::String::fromUTF8 ("Rotieren ▶"));
            m.addItem (4, juce::String::fromUTF8 ("Spiegeln (Richtung + Oktaven)"));
            m.addItem (5, juce::String::fromUTF8 ("Humanize (Chance leicht variieren)"));
            m.addSeparator();
            m.addItem (8, juce::String::fromUTF8 ("Zurück (Undo)"), ! proc.arpUndo.empty());
            m.addItem (9, juce::String::fromUTF8 ("INIT: Sequencer auf Startwerte"));
            m.addSectionHeader (juce::String::fromUTF8 ("Rechtsklick auf einen Step = kopieren / einfügen"));
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [this] (int r)
            {
                if (r <= 0) return;
                if (r == 9) { if (onInfo) onInfo (proc.initArea (FractalKeysProcessor::InitArp)); repaint(); return; }
                const auto t = proc.arpTool (r == 8 ? 7 : r - 1);
                if (onInfo) onInfo (t);
                repaint();
            });
        }
        else if (S.randomize.contains (e.position)) { const auto t = proc.arpRandomize(); if (onInfo) onInfo (t); repaint(); }
        else if (S.evolve.contains (e.position)) { const auto t = proc.arpEvolve(); if (onInfo) onInfo (t); repaint(); }
        else if (S.amount.contains (e.position))
        {
            dragRow = RowStatus; dragCol = 0;
            setParamValue ("arpEvoAmt", juce::jlimit (0.0f, 1.0f, (e.position.x - S.amount.getX()) / S.amount.getWidth()));
            if (onInfo) onInfo (juce::String::fromUTF8 ("Evolution: wie viel EVOLVE verändert – 0 % = nichts, 100 % = fast neu. Der Rest der Struktur bleibt."));
        }
        return;
    }
    if (e.mods.isPopupMenu() && row != RowNumber)
    {
        juce::PopupMenu m;
        m.addItem (1, "Step " + juce::String (col + 1) + " kopieren");
        m.addItem (2, "In Step " + juce::String (col + 1) + juce::String::fromUTF8 (" einfügen"), proc.arpHasClip);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [this, col] (int r)
        {
            if (r <= 0) return;
            const auto t = proc.arpTool (r == 1 ? 5 : 6, col);
            if (onInfo) onInfo (t);
            repaint();
        });
        return;
    }
    if (row == RowEnable)
    {
        const bool now = stepParam (col, "E") > 0.5f;
        if (e.mods.isAltDown()) for (int st = 0; st < psy::kMaxArpSteps; ++st) setStepParam (st, "E", now ? 0.0f : 1.0f);
        else setStepParam (col, "E", now ? 0.0f : 1.0f);
        if (onInfo) onInfo (juce::String ("Step ") + juce::String (col + 1) + (now ? juce::String::fromUTF8 (" aus – spielt keine Noten.") : juce::String::fromUTF8 (" an.")));
        return;
    }

    if (row == RowNumber)   // Klick auf die Nummer = Anzahl Steps
    {
        if (auto* prm = proc.apvts.getParameter ("arpSteps"))
        {
            prm->beginChangeGesture();
            prm->setValueNotifyingHost (prm->convertTo0to1 ((float) (col + 1)));
            prm->endChangeGesture();
        }
        if (onInfo) onInfo (juce::String::fromUTF8 ("Arp läuft jetzt über ") + juce::String (col + 1) + " Steps.");
        repaint();
        return;
    }
    if (row == RowAction || row == RowRate)
    {
        juce::PopupMenu m;
        const int cur = (int) std::lround (stepParam (col, row == RowAction ? "A" : "R"));
        if (row == RowAction)
        {
            static const char* help[] = { "nächster Ton", "voriger Ton", "Ton wiederholen", "zufälliger Ton",
                                          "alle Töne zusammen", "nichts spielen", "vorige Note weiterklingen",
                                          "einen Ton überspringen", "nächster Ton eine Oktave höher", "nächster Ton eine Oktave tiefer",
                                          "Ton von der Gegenseite (gespiegelt)" };
            for (int i = 0; i < (int) psy::arpActionNames().size(); ++i)
                m.addItem (i + 1, juce::String::fromUTF8 (psy::arpActionNames()[(size_t) i]) + juce::String::fromUTF8 ("  –  ") + juce::String::fromUTF8 (help[i]), true, i == cur);
        }
        else
        {
            m.addItem (1, juce::String::fromUTF8 ("Global (Arp-Tempo)"), true, cur == 0);
            const auto rates = FractalKeysProcessor::rateNames();
            for (int i = 0; i < rates.size(); ++i) m.addItem (i + 2, rates[i], true, cur == i + 1);
        }
        const bool isAction = row == RowAction;
        const bool allSteps = e.mods.isAltDown();
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(),
                         [this, col, isAction, allSteps] (int r)
                         {
                             if (r <= 0) return;
                             if (allSteps)
                                 for (int s = 0; s < psy::kMaxArpSteps; ++s) setStepParam (s, isAction ? "A" : "R", (float) (r - 1));
                             else
                                 setStepParam (col, isAction ? "A" : "R", (float) (r - 1));
                         });
        return;
    }
    if (row == RowLength)
    {
        if (e.mods.isPopupMenu() || e.getNumberOfClicks() > 1) { setStepParam (col, "L", 0.0f); if (onInfo) onInfo (juce::String::fromUTF8 ("Step ") + juce::String (col + 1) + juce::String::fromUTF8 (": Länge wieder global (Gate)")); return; }
        dragCol = col; dragRow = row;
        const auto L = layout();
        auto rl = juce::Rectangle<float> (L.x0 + (float) col * L.colW, L.rows[RowLength].getY(), L.colW, L.rows[RowLength].getHeight()).reduced (6.0f, 4.0f);
        const float v = juce::jlimit (0.05f, 1.5f, std::round ((e.position.x - rl.getX()) / rl.getWidth() * 1.5f * 20.0f) / 20.0f);
        setStepParam (col, "L", v);
        dragStartVal = v; dragStartY = e.position.y;
        if (onInfo) onInfo (juce::String::fromUTF8 ("Step ") + juce::String (col + 1) + juce::String::fromUTF8 (" Länge: ") + juce::String (juce::roundToInt (v * 100.0f)) + juce::String::fromUTF8 (" % der Step-Länge (Doppelklick = global)"));
        return;
    }
    if (row == RowVelocity)
    {
        if (e.mods.isPopupMenu() || e.getNumberOfClicks() > 1) { setStepParam (col, "V", 0.0f); if (onInfo) onInfo (juce::String::fromUTF8 ("Step ") + juce::String (col + 1) + juce::String::fromUTF8 (": Velocity wie bisher (Anschlag)")); return; }
        dragCol = col; dragRow = row;
        setStepParam (col, "V", velocityAt (e.position.y));
        if (onInfo) onInfo (juce::String::fromUTF8 ("Step ") + juce::String (col + 1) + juce::String::fromUTF8 (" Velocity: ") + juce::String (juce::roundToInt (stepParam (col, "V") * 127.0f)) + juce::String::fromUTF8 (" (Doppelklick = wie bisher)"));
        return;
    }
    if (row == RowChance || row == RowOct)
    {
        dragCol = col; dragRow = row;
        dragStartY = e.position.y;
        dragStartVal = stepParam (col, row == RowChance ? "C" : "O");
        if (row == RowChance)   // Klick setzt direkt die Höhe
        {
            const auto L = layout();
            const auto r = L.rows[RowChance].reduced (0, 3.0f);
            setStepParam (col, "C", juce::jlimit (0.0f, 1.0f, (r.getBottom() - e.position.y) / r.getHeight()));
            dragStartVal = stepParam (col, "C");
        }
    }
}

void ArpStepView::setParamValue (const char* id, float v)
{
    if (auto* prm = proc.apvts.getParameter (id))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 (v));
        prm->endChangeGesture();
    }
    repaint();
}

void ArpStepView::mouseDrag (const juce::MouseEvent& e)
{
    if (dragCol < 0) return;
    if (dragRow == RowStatus)
    {
        const auto S = statusLayout();
        setParamValue ("arpEvoAmt", std::round (juce::jlimit (0.0f, 1.0f, (e.position.x - S.amount.getX()) / S.amount.getWidth()) * 20.0f) / 20.0f);
        return;
    }
    if (dragRow == RowChance)
    {
        const auto L = layout();
        const auto r = L.rows[RowChance].reduced (0, 3.0f);
        // über mehrere Steps ziehen = Chance "malen"
        int col = (int) std::floor ((e.position.x - L.x0) / L.colW);
        col = juce::jlimit (0, psy::kMaxArpSteps - 1, col);
        const float v = juce::jlimit (0.0f, 1.0f, (r.getBottom() - e.position.y) / r.getHeight());
        setStepParam (col, "C", std::round (v * 20.0f) / 20.0f);
    }
    else if (dragRow == RowVelocity)
    {
        // über mehrere Steps ziehen = Velocity "malen"
        const auto L = layout();
        const int col = juce::jlimit (0, psy::kMaxArpSteps - 1, (int) std::floor ((e.position.x - L.x0) / L.colW));
        setStepParam (col, "V", velocityAt (e.position.y));
    }
    else if (dragRow == RowLength)
    {
        // seitlich ziehen = Balken länger/kürzer (wie beim Klick)
        const auto L = layout();
        auto rl = juce::Rectangle<float> (L.x0 + (float) dragCol * L.colW, L.rows[RowLength].getY(), L.colW, L.rows[RowLength].getHeight()).reduced (6.0f, 4.0f);
        const float v = juce::jlimit (0.05f, 1.5f, std::round ((e.position.x - rl.getX()) / rl.getWidth() * 1.5f * 20.0f) / 20.0f);
        setStepParam (dragCol, "L", v);
    }
    else if (dragRow == RowOct)
    {
        const int delta = (int) std::round ((dragStartY - e.position.y) / 18.0f);
        setStepParam (dragCol, "O", (float) juce::jlimit (-2, 2, (int) dragStartVal + delta));
    }
}

void ArpStepView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    int col = -1;
    const Row row = rowAt (e.position, col);
    const int dir = w.deltaY > 0 ? 1 : -1;
    if (row == RowStatus && statusLayout().amount.contains (e.position))
        setParamValue ("arpEvoAmt", juce::jlimit (0.0f, 1.0f, proc.value ("arpEvoAmt") + 0.05f * (float) dir));
    else if (row == RowAction)
        setStepParam (col, "A", (float) posMod ((int) std::lround (stepParam (col, "A")) + dir, (int) psy::arpActionNames().size()));
    else if (row == RowRate)
        setStepParam (col, "R", (float) juce::jlimit (0, 7, (int) std::lround (stepParam (col, "R")) + dir));
    else if (row == RowOct)
        setStepParam (col, "O", (float) juce::jlimit (-2, 2, (int) std::lround (stepParam (col, "O")) + dir));
    else if (row == RowChance)
        setStepParam (col, "C", juce::jlimit (0.0f, 1.0f, stepParam (col, "C") + 0.05f * (float) dir));
    else if (row == RowVelocity)
    {
        const float cur = stepParam (col, "V");
        setStepParam (col, "V", juce::jlimit (0.05f, 1.0f, (cur > 0.001f ? cur : 0.8f) + 0.05f * (float) dir));
    }
    else if (row == RowLength)
    {
        const float cur = stepParam (col, "L");
        setStepParam (col, "L", juce::jlimit (0.05f, 1.5f, (cur > 0.001f ? cur : proc.value ("arpGate")) + 0.05f * (float) dir));
    }
}

// ============================================================================
//  MIDI-Drag-Feld
// ============================================================================
void MidiDragBox::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    const bool over = isMouseOver();
    g.setColour (over ? cyan.withAlpha (0.18f) : panelHi);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (cyan);
    const float dash[] = { 5.0f, 4.0f };
    juce::Path border;
    border.addRoundedRectangle (r, 6.0f);
    juce::Path dashed;
    juce::PathStrokeType (1.5f).createDashedStroke (dashed, border, dash, 2);
    g.fillPath (dashed);
    g.setFont (13.0f);
    g.drawFittedText (U ("MIDI-Clip\nhierher ziehen  →  Cubase"), getLocalBounds().reduced (6), juce::Justification::centred, 2);
}

void MidiDragBox::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || e.getDistanceFromDragStart() < 6) return;
    dragging = true;
    const auto file = proc.writeMidiFile();
    if (file.existsAsFile())
        juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this);
}

// ============================================================================
//  Editor
// ============================================================================
FractalKeysEditor::FractalKeysEditor (FractalKeysProcessor& p)
    : AudioProcessorEditor (&p), proc (p), stepView (p), arpView (p), musterView (p), chordWheel (p), progStrip (p), dialogView (p), voicesView (p), dragBox (p)
{
    setLookAndFeel (&look);

    // Allgemein
    addCombo ("root", "Grundton");
    addCombo ("scale", "Skala");
    addCombo ("keymap", "Tasten");
    addCombo ("inRoot", U ("Grundton aus"));
    addKnob ("channel", "Kanal");
    addToggle ("preview", U ("Vorhören"));
    if (proc.flag ("preview")) if (auto* pr = proc.apvts.getParameter ("preview")) pr->setValueNotifyingHost (0.0f);   // 15.12.: Vorhören entfernt
    addToggle ("vel100", U ("Fest 100"));
    addKnob ("noteLen", U ("Notenlänge"));
    addKnob ("octShift", "Oktave");
    addKnob ("densAll", "Dichte");   // Phase 11
    if (auto* sl = dynamic_cast<juce::Slider*> (ctrls["densAll"].comp.get()))   // Werte mit Einheit (Design-Regel)
    {
        sl->textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (v * 100.0)) + " %"; };
        sl->valueFromTextFunction = [] (const juce::String& t) { return t.retainCharacters ("0123456789").getDoubleValue() / 100.0; };
        sl->updateText();
    }
    addKnob ("previewVol", "Lautst.");
    addKnob ("masterVol", "MIDI-Vol");   // Master: CC7 (−1 = aus)
    if (auto* sl = dynamic_cast<juce::Slider*> (ctrls["masterVol"].comp.get()))
    {
        sl->textFromValueFunction = [] (double v) { return v < 0.0 ? juce::String ("Aus") : juce::String (juce::roundToInt (v)); };
        sl->valueFromTextFunction = [] (const juce::String& t) { return t.containsAnyOf ("0123456789") ? t.getDoubleValue() : -1.0; };
        sl->updateText();
    }
    addKnob ("masterVel", "Velocity");   // Master: Velocity-Skalierung
    if (auto* sl = dynamic_cast<juce::Slider*> (ctrls["masterVel"].comp.get()))
    {
        sl->textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (v * 100.0)) + " %"; };
        sl->valueFromTextFunction = [] (const juce::String& t) { return t.retainCharacters ("0123456789").getDoubleValue() / 100.0; };
        sl->updateText();
    }

    const char* modeNames[] = { "NOTEN", "AKKORDE", "PATTERN" };
    for (int i = 0; i < 3; ++i)
    {
        modeButtons[i].setButtonText (modeNames[i]);
        modeButtons[i].setClickingTogglesState (false);
        modeButtons[i].onClick = [this, i] { setMode (i); };
        addAndMakeVisible (modeButtons[i]);
    }
    arpButton.setClickingTogglesState (true);
    arpButton.setColour (juce::TextButton::buttonOnColourId, StepCol::on);
    arpButton.setColour (juce::TextButton::textColourOnId, bg);
    arpButton.setColour (juce::TextButton::buttonColourId, StepCol::off);
    arpButton.setColour (juce::TextButton::textColourOffId, dim);
    // ARP MASTER: zeigt immer den echten Zustand (Text + Farbe)
    arpButton.onStateChange = [this]
    {
        const auto t = arpButton.getToggleState() ? U ("ARP ON") : U ("ARP OFF");
        if (arpButton.getButtonText() != t) arpButton.setButtonText (t);
        const auto t2 = arpButton.getToggleState() ? U ("ON") : U ("OFF");
        if (arpPower.getButtonText() != t2) arpPower.setButtonText (t2);
    };
    arpButtonAtt = fkAttach<APVTS::ButtonAttachment> (proc.apvts, "arpOn", arpButton);
    arpButton.setButtonText (arpButton.getToggleState() ? U ("ARP ON") : U ("ARP OFF"));
    arpButton.onClick = [this]
    {
        showInfo (arpButton.getToggleState() ? U ("ARP an: gehaltene Noten bzw. Akkorde werden arpeggiert (in NOTEN und AKKORDE).")
                                             : U ("ARP aus."));
    };
    addChildComponent (arpButton);   // Arp wird jetzt auf der ARP-Seite / am ARP-Reiter geschaltet
    stepsSwitchAtt = fkAttach<APVTS::ButtonAttachment> (proc.apvts, "arpStepsOn", stepsSwitch);
    stepsSwitch.setTooltip (U ("Step-Sequenzer an/aus – aus: der Arp läuft gleichmäßig im Tempo durch die Töne"));
    stepsSwitch.onClick = [this]
    {
        showInfo (stepsSwitch.getToggleState() ? U ("Step-Sequenzer an – der Arp folgt den Steps.")
                                               : U ("Step-Sequenzer aus – der Arp läuft gleichmäßig (Shape, Tempo, Oktaven, Transpose gelten weiter)."));
        arpView.repaint();
    };
    addChildComponent (stepsSwitch);
    arpMore = (bool) proc.apvts.state.getProperty ("arpMore", false);
    arpMoreButton.setTooltip (U ("Profi-Regler ein-/ausblenden: Launch Quant, Hz/Triole/Punktiert, Transpose-Richtung, Thru, Offset, Repeats, Retrigger, Swing"));
    arpMoreButton.onClick = [this] { arpMore = ! arpMore; proc.apvts.state.setProperty ("arpMore", arpMore, nullptr); resized(); repaint(); };
    addChildComponent (arpMoreButton);
    arpTabPowerAtt = fkAttach<APVTS::ButtonAttachment> (proc.apvts, "arpOn", arpTabPower);
    arpTabPower.setTooltip (U ("Arp an/aus"));
    arpTabPower.onClick = [this] { showInfo (arpTabPower.getToggleState() ? U ("ARP an.") : U ("ARP aus.")); arpView.repaint(); };

    const char* pageNames[] = { "GENERATOR", "GEOMETRIE", "ARP", "DIALOG", "STIMMEN", "LFO", "GENERATOREN" };   // 17.12.: Platz 1 = GEOMETRIE (KOSMOS ausgeblendet)
    for (int i = 0; i < 7; ++i)
    {
        pageButtons[i].setButtonText (pageNames[i]);
        pageButtons[i].setClickingTogglesState (false);
        pageButtons[i].setColour (juce::TextButton::buttonOnColourId, i == 0 ? gold : i == 1 ? cyan : i == 2 ? magenta : i == 3 ? green : i == 4 ? juce::Colour (0xffff8a5c) : i == 5 ? juce::Colour (0xff5b8cff) : juce::Colour (0xff4fe3c1));
        pageButtons[i].setColour (juce::TextButton::textColourOnId, bg);
        pageButtons[i].onClick = [this, i] { setPage (i); };
        addAndMakeVisible (pageButtons[i]);
    }
    melodyPageBtn.setClickingTogglesState (false);
    melodyPageBtn.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffb48cff));
    melodyPageBtn.setColour (juce::TextButton::textColourOnId, bg);
    melodyPageBtn.setTooltip (U ("MELODIE: du spielst frei, die Engine macht daraus eine Melodie (Original, Interpretation oder Kombination)."));
    melodyPageBtn.onClick = [this] { setPage (10); };
    addAndMakeVisible (melodyPageBtn);
    stimmeView = std::make_unique<StimmeView> (proc);
    ideasView = std::make_unique<IdeasView> (proc);
    addChildComponent (*ideasView);
    melShowIdeas = false;   // 14.12.: IDEEN-Karten ausgeblendet (Code bleibt); Auto-Melodie + 🎲 nutzen die Ideen weiter
    melShowChordMel = (bool) proc.apvts.state.getProperty ("melChordView", false);
    for (auto* b : { &melViewPlay, &melViewIdeas, &melViewChordMel })
    {
        b->setClickingTogglesState (false);
        b->setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffb48cff));
        b->setColour (juce::TextButton::textColourOnId, juce::Colours::black);
        addChildComponent (*b);
    }
    melViewPlay.setButtonText (U ("SPIELEN"));
    melViewIdeas.setButtonText (U ("IDEEN"));
    melViewPlay.setTooltip (U ("Melodie live spielen: Eingabe, Intelligenz, Kombination, Stimme."));
    melViewIdeas.setTooltip (U ("4 Melodie-Ideen zur Akkordfolge erzeugen, vorhören, variieren und in die DAW ziehen."));
    melViewChordMel.setButtonText (U ("AUS AKKORDEN"));
    melViewChordMel.setTooltip (U ("Melodie aus Akkorden: aus der Akkordfolge eine Melodie spielen lassen (Raster, Töne, Richtung, Dichte …). Zu hören auf der Seite AKKORDE."));
    melGoChords.setButtonText (U ("ZUR AKKORDSEITE (ANHÖREN)"));
    melGoChords.setTooltip (U ("Die Melodie aus Akkorden klingt mit der Akkordfolge – auf der Seite AKKORDE eine Taste halten."));
    melGoChords.onClick = [this] { setPage (7); };
    melAutoBtn.setButtonText (U ("AUTO-MELODIE: TASTE HALTEN = SPIELT"));
    melAutoBtn.setClickingTogglesState (true);
    melAutoBtn.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffb48cff).withAlpha (0.6f));
    melAutoBtn.setTooltip (U ("An: Hältst du eine Taste, spielt FractalKeys selbst eine Melodie – in deiner Tonart, passend zur Akkordfolge. Höhere/tiefere Taste = höhere/tiefere Lage. Aus: die Seite korrigiert nur deine gespielten Töne (wie bisher)."));
    melAutoBtn.onClick = [this]
    {
        const bool on = melAutoBtn.getToggleState();
        if (on && proc.ideasCount() == 0) { proc.ideasGenerate(); proc.ideasSelect (0); }
        if (auto* prm = proc.apvts.getParameter ("ideaPlay")) prm->setValueNotifyingHost (on ? 1.0f : 0.0f);
        showInfo (on ? U ("Auto-Melodie an: eine Taste halten – FractalKeys spielt die Melodie. Mit 🎲 eine neue.") : U ("Auto-Melodie aus: die Seite korrigiert deine gespielten Töne."));
        repaint();
    };
    melDiceBtn.setButtonText (U ("🎲 NEUE MELODIE"));
    melDiceBtn.setTooltip (U ("Erzeugt eine neue Melodie zu deiner Akkordfolge."));
    melDiceBtn.onClick = [this]
    {
        proc.ideasGenerate(); proc.ideasSelect (0);
        if (auto* prm = proc.apvts.getParameter ("ideaPlay")) prm->setValueNotifyingHost (1.0f);
        melAutoBtn.setToggleState (true, juce::dontSendNotification);
        showInfo (U ("Neue Melodie – eine Taste halten zum Hören."));
        repaint();
    };
    addChildComponent (melAutoBtn); addChildComponent (melDiceBtn);
    addChildComponent (melGoChords);
    auto setView = [this] (int v)
    {
        melShowIdeas = v == 1; melShowChordMel = v == 2;
        proc.apvts.state.setProperty ("melIdeasView", melShowIdeas, nullptr);
        proc.apvts.state.setProperty ("melChordView", melShowChordMel, nullptr);
        resized(); pageBg.repaint(); repaint();
    };
    melViewPlay.onClick = [setView] { setView (0); };
    melViewIdeas.onClick = [setView] { setView (0); };
    melViewChordMel.onClick = [setView] { setView (2); };
    // KOSMOS: Umschalter MUSTER | GEOMETRIE
    geometryView = std::make_unique<GeometryView> (proc);
    addChildComponent (*geometryView);
    orbitView = std::make_unique<OrbitView> (proc);   // 17.12.: Seite GEOMETRIE
    orbitView->onInfo = [this] (const juce::String& t) { showInfo (t); };
    addChildComponent (*orbitView);
    xyzView = std::make_unique<XyzPadView> (proc);   // 24.12.: Seite XYZ-PAD
    xyzView->onInfo = [this] (const juce::String& t) { showInfo (t); };
    addChildComponent (*xyzView);
    xyzPage = (bool) proc.apvts.state.getProperty ("xyzPage", false);
    // Platz 1 der Seiten-Leiste (früher KOSMOS / GEOMETRIE) = XYZ-PAD: ein Klick öffnet, noch ein Klick schließt
    pageButtons[1].setButtonText ("XYZ-PAD");
    pageButtons[1].setTooltip (U ("XYZ-PAD: ein Punkt im Raum steuert drei MIDI-CCs für deinen Synth (z. B. Serum). Die Musik spielt weiter."));
    pageButtons[1].onClick = [this]
    {
        xyzPage = ! xyzPage;
        proc.apvts.state.setProperty ("xyzPage", xyzPage, nullptr);
        showInfo (xyzPage ? U ("XYZ-PAD: Punkt ziehen, Mausrad = Z. Oben am Pad einschalten – dann gehen X, Y und Z als MIDI-CC an deinen Synth.")
                          : U ("XYZ-PAD geschlossen – es läuft weiter, solange es eingeschaltet ist."));
        resized();
        repaint();
    };
    leadCircle = std::make_unique<LeadCircleView> (proc);   // 18.12.: KREIS im LEAD (ersetzt die Seite GEOMETRIE)
    leadCircle->onChange = [this] (const juce::String& t) { showInfo (t); stepView.repaint(); };
    addChildComponent (*leadCircle);
    kosShowGeo = (bool) proc.apvts.state.getProperty ("kosGeoView", false);
    for (auto* b : { &kosViewMuster, &kosViewGeo })
    {
        b->setClickingTogglesState (false);
        b->setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffd9b25a));
        b->setColour (juce::TextButton::textColourOnId, juce::Colours::black);
        addChildComponent (*b);
    }
    kosViewMuster.setButtonText (U ("MUSTER"));
    kosViewGeo.setButtonText (U ("GEOMETRIE"));
    kosViewMuster.setTooltip (U ("Die KOSMOS-Muster (Stern, Torus, Helix, Stern-Reise …)."));
    kosViewGeo.setTooltip (U ("Geometrie-Engine: Stern der chromatischen Tonleiter und Blume des Lebens – Linien anklicken, hören, kombinieren, in die DAW ziehen."));
    auto setKos = [this] (bool geo) { kosShowGeo = geo; proc.apvts.state.setProperty ("kosGeoView", geo, nullptr); resized(); pageBg.repaint(); repaint(); };
    kosViewMuster.onClick = [setKos] { setKos (false); };
    kosViewGeo.onClick = [setKos] { setKos (true); };
    // AKKORDE: einfache Ansicht (Standard); EXPERTE zeigt die volle Seite
    chordSimpleView = std::make_unique<ChordSimpleView> (proc);
    addChildComponent (*chordSimpleView);
    // Eine einzige Akkordseite: die frühere Experten-Ansicht gibt es nicht mehr – ihre musikalisch sinnvollen
    // Funktionen öffnet die Hauptseite über diese Anker-Menüs (gleiche Funktionen wie bisher)
    chordSimpleView->onMenu = [this] (int which, juce::Component* anchor)
    {
        menuAnchor = anchor;
        switch (which)
        {
            case 0: showChordLibrary(); break;
            case 1: chordFavMenuShow(); break;
            case 2: if (chordFav.onClick) chordFav.onClick(); break;
            case 3: moodMenuShow(); break;
            case 4: chordVariationMenu(); break;
            case 5: chordTransformMenu(); break;
            default: break;
        }
    };
    chordSimpleView->onInfo = [this] (const juce::String& t) { showInfo (t); };
    addChildComponent (*stimmeView);
    page = juce::jlimit (0, 6, (int) proc.apvts.state.getProperty ("page", 0));
    if (page == 2 || page == 5) page = 1;            // ARP / LFO sind jetzt unten in der Leiste
    if (page == 6) page = 0;                         // Generatoren-Seite entfernt
    if (page == 1 || page == 3) page = 0;            // 14.12.: KOSMOS und DIALOG ausgeblendet
    dock = juce::jlimit (0, 5, (int) proc.apvts.state.getProperty ("dock", 0));
    if (dock >= 3) dock = 0;   // AKKORDE / MATRIX / EINSTELLUNGEN sind jetzt eigene Seiten
    view = (int) proc.apvts.state.getProperty ("view", page);
    if (view != 7 && view != 8 && view != 9 && view != 10) view = page;
    {
        // Seite passend zum aktiven Modul (das Modul im Processor ist maßgeblich)
        const int m = proc.activeModule();
        if (m == FractalKeysProcessor::ModChords) { if (view != 8 && view != 9) view = 7; }
        else
        {
            const int mp = m == FractalKeysProcessor::ModVoices ? 4 : 0;
            if (view == 10) view = 0;   // 15.12.: Seite MELODIE ausgeblendet
            if (m == FractalKeysProcessor::ModKosmos || m == FractalKeysProcessor::ModDialog || m == FractalKeysProcessor::ModMelody)
            {   // 14.12./15.12.: KOSMOS / DIALOG / MELODIE sind ausgeblendet – ein altes Projekt mit diesem Modul läuft auf GENERATOR weiter
                for (auto id : { "dlgOn", "kosmosOn" })
                    if (auto* prm = proc.apvts.getParameter (id)) prm->setValueNotifyingHost (0.0f);
                if (auto* prm = proc.apvts.getParameter ("module"))
                    prm->setValueNotifyingHost (prm->convertTo0to1 ((float) FractalKeysProcessor::ModGenerator));
            }
            page = mp;
            if (view != 8 && view != 9) view = mp;
        }
    }
    if (auto* gm = proc.apvts.getParameter ("genMaster")) gm->setValueNotifyingHost (0.0f);
    orbitPage = false;   // 18.12.: Seite GEOMETRIE ausgeblendet (Code bleibt) – der Kreis sitzt jetzt im LEAD-Generator
    // 15.12.: GENERATOR beim Öffnen = PATTERN an (außer sichtbar ausgeschaltet)
    if (view == 0 && page == 0 && ! (bool) proc.apvts.state.getProperty ("genPatternOff", false) && proc.param ("mode") != 2) setMode (2);
    // Untere Leiste
    {
        const juce::Colour dc[] = { magenta, juce::Colour (0xff5b8cff), green, juce::Colour (0xff4fe3c1), Design::C::text };
        for (int i = 0; i < 5; ++i)
        {
            dockTabs[i].setClickingTogglesState (false);
            dockTabs[i].setColour (juce::TextButton::buttonOnColourId, dc[i]);
            dockTabs[i].setColour (juce::TextButton::textColourOnId, bg);
            dockTabs[i].onClick = [this, i] { setDock (i + 1); };
            addAndMakeVisible (dockTabs[i]);
        }
        dockBg.painter = [this] (juce::Graphics& g) { paintDock (g); };
        addChildComponent (dockBg);
        pageBg.painter = [this] (juce::Graphics& g) { paintDockContent (g, fullDock(), pageRect); };
        addChildComponent (pageBg);
        for (int i = 0; i < 4; ++i)
        {
            auto& h = lfoHandles[i];
            h.index = i;
            h.setTooltip (U ("Anklicken = LFO bearbeiten · mit der Maus auf einen beliebigen Regler ziehen = modulieren"));
            h.onSelect = [this, i] { lfoSel = i; if (dock != 2) setDock (2); else { resized(); repaint(); } };
            h.onDragMove = [this, i] (juce::Point<int> sp)
            {
                lfoDrag = i; lfoDragPos = sp;
                ctrlIdAt (sp, &lfoDragTarget);
                repaint();
            };
            h.onDrop = [this, i] (juce::Point<int> sp) { dropLfo (i, sp); };
            addAndMakeVisible (h);
        }
    }

    // Akkorde
    addCombo ("chordType", "Akkord");
    addKnob ("chordInv", "Umkehrung");
    addToggle ("chordSpread", "Offene Lage");
    addToggle ("chordBass", "Bass dazu");
    addToggle ("chordLead", juce::String::fromUTF8 ("Stimmführung"));

    // Arp
    addKnob ("arpRate", "Tempo");
    addCombo ("arpMode", "Richtung");
    addKnob ("arpOct", "Oktaven");
    addKnob ("arpGate", U ("Länge"));
    addToggle ("arpOn", "Arp an");
    addKnob ("arpSteps", "Steps");
    addKnob ("arpChance", "Chance");
    addKnob ("arpRepeats", "Repeats");
    addKnob ("arpOffset", "Offset");
    addKnob ("arpShift", "Transpose");
    addKnob ("arpRange", "Range");
    addToggle ("latch", "Halten (Latch)");
    addCombo ("arpTrans", U ("Richtung"));
    addToggle ("arpThru", U ("Thru"));
    addCombo ("arpRetrig", U ("Retrigger"));
    addCombo ("arpLaunchQ", U ("Launch Quant"));
    addToggle ("arpTrip", U ("Triole"));
    addToggle ("arpDot", U ("Punktiert"));
    addToggle ("arpHzMode", U ("Hz statt BPM"));
    addKnob ("arpHz", U ("Hz"));
    // Arp-Bänke (eigene Factory-Presets) in Untermenüs
    {
        auto* root = arpBankBox.getRootMenu();
        std::map<std::string, juce::PopupMenu> cats;
        std::vector<std::string> order;
        const auto& banks = psy::arpBanks();
        for (int i = 0; i < (int) banks.size(); ++i)
        {
            if (! cats.count (banks[(size_t) i].category)) order.push_back (banks[(size_t) i].category);
            cats[banks[(size_t) i].category].addItem (i + 1, U (banks[(size_t) i].name));
        }
        for (auto& c : order) root->addSubMenu (U ("Factory › ") + U (c.c_str()), cats[c]);
        arpBankBox.setTextWhenNothingSelected (U ("Bank wählen…"));
        const int cur = (int) proc.apvts.state.getProperty ("arpBank", -1);
        if (cur >= 0) arpBankBox.setSelectedId (cur + 1, juce::dontSendNotification);
        arpBankBox.onChange = [this] { const int id = arpBankBox.getSelectedId(); if (id > 0) { showInfo (proc.loadArpBank (id - 1)); arpView.repaint(); } };
        addChildComponent (arpBankBox);
        auto stepBank = [this] (int dir)
        {
            const int n = (int) psy::arpBanks().size();
            const int cur2 = std::max (0, arpBankBox.getSelectedId() - 1);
            arpBankBox.setSelectedId (psy::posMod (cur2 + dir, n) + 1, juce::sendNotification);
        };
        arpBankPrev.onClick = [stepBank] { stepBank (-1); };
        arpBankNext.onClick = [stepBank] { stepBank (1); };
        arpShapePrev.onClick = [this] { stepParam ("arpMode", -1); };
        arpShapeNext.onClick = [this] { stepParam ("arpMode", 1); };
        for (auto* b : { &arpBankPrev, &arpBankNext, &arpShapePrev, &arpShapeNext }) addChildComponent (*b);
        arpPower.setClickingTogglesState (true);
    arpPower.getProperties().set ("role", "switch");   // Ein/Aus im Apple-Stil
        arpPower.setColour (juce::TextButton::buttonOnColourId, StepCol::on);
        arpPower.setColour (juce::TextButton::buttonColourId, StepCol::off);
        arpPower.setColour (juce::TextButton::textColourOffId, dim);
        arpPower.setColour (juce::TextButton::textColourOnId, bg);
        arpPower.setTooltip (U ("Arp an/aus – arbeitet mit Tasten, Akkorden, Akkordfolge und der Stern-Reise"));
        arpPowerAtt = fkAttach<APVTS::ButtonAttachment> (proc.apvts, "arpOn", arpPower);
        addChildComponent (arpPower);
    }

    // Pattern live
    addKnob ("patRate", "Tempo");
    addKnob ("patOct", "Oktave");
    addKnob ("swing", "Swing");
    addToggle ("patAuto", "Auto-Play mit Song");
    addToggle ("patRetrig", "Neustart bei Taste");
    addToggle ("rootFollow", U ("Grundton = Clip-Note"));   // 17.12.

    // Generator
    addCombo ("genRhythm", "Rhythmus");
    addKnob ("genMotif", "Motiv-Länge");
    addKnob ("genNoteAmt", "Notenanzahl");   // Schnelle Melodie: statt Motiv-Länge (0 = Auto, wie gewürfelt)
    if (auto* sl = dynamic_cast<juce::Slider*> (ctrls["genNoteAmt"].comp.get()))
    {
        sl->textFromValueFunction = [] (double v) { return v < 0.005 ? juce::String ("Auto") : juce::String (juce::roundToInt (v * 100.0)) + " %"; };
        sl->valueFromTextFunction = [] (const juce::String& t) { return t.containsIgnoreCase ("auto") ? 0.0 : t.retainCharacters ("0123456789").getDoubleValue() / 100.0; };
        sl->updateText();
    }
    addCombo ("genContour", "Motiv-Richtung");
    addToggle ("expEvolve", "VARIATIONEN");   // 9.12.: Standard aus = Clip spielt genau die Pianoroll
    if (auto* tb = dynamic_cast<juce::Button*> (ctrls["expEvolve"].comp.get()))
        tb->onStateChange = [this] { stepView.repaint(); };
    addToggle ("liveEvolve", "Entwicklung live");   // 11.12.: in VARIATIONEN aufgegangen (wird nicht mehr angezeigt)
    addToggle ("bassHome", "Taste startet nur");   // Home/Base: Bassline spielt immer die Pianoroll, die Taste startet/stoppt nur

    for (int i = 0; i < 3; ++i)
    {
        catButtons[i].setButtonText (U (categoryNames()[(size_t) i]));
        catButtons[i].setColour (juce::TextButton::buttonOnColourId, i == 0 ? green : i == 1 ? magenta : gold);
        catButtons[i].onClick = [this, i] { setCategory (i); };
        addAndMakeVisible (catButtons[i]);
    }
    addCombo ("genComplex", U ("Komplexität"));
    addCombo ("genPhrase", "Phrase");
    addCombo ("genAnswer", "Wiederholung");
    addKnob ("genLevel", "Stufe");
    if (auto* sl = dynamic_cast<juce::Slider*> (ctrls["genLevel"].comp.get())) sl->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 88, 16);   // 17.12.: „7 Alles 16tel“ war abgeschnitten
    addKnob ("lvAmount", U ("Variation"));   // 15.12.: ersetzt VARIATION ▾ und VERWANDELN im Lead
    if (auto* lvs = dynamic_cast<juce::Slider*> (ctrls["lvAmount"].comp.get()))
    {
        lvs->onDragEnd = [this, lvs] { showInfo (proc.leadVariationKnob ((float) lvs->getValue())); stepView.repaint(); };
        lvs->setTooltip (U ("Variation: wie viele Töne sich ändern und wie weit (unten 1 Note 1 Schritt, oben viele Noten bis Oktaven), mit den Tönen aus „Töne“. Bei FLAT nur der Rhythmus. Immer aus dem Original, 0 = Original."));
    }
    addCombo ("genLength", U ("Länge"));
    addCombo ("genStructure", "Struktur");
    addCombo ("genTone", U ("Töne"));
    addToggle ("genEnding", "Abschluss");
    addCombo ("genRoll", "Bass-Stil");
    addCombo ("genBar2", "Takt 2");
    addCombo ("genBassTone", U ("Töne"));
    addKnob ("genShift", "Beat-Wechsel");
    addKnob ("genRatchet", "Roll");
    addKnob ("genTension", "Spannung");
    addToggle ("genEvolve", "Entwicklung");
    addCombo ("genFill", "Bass-Fill");
    addKnob ("genFillLen", U ("Fill-Länge"));
    addCombo ("genFillWhere", "Fill wo");
    addKnob ("genStaccato", "Staccato");
    addKnob ("genDensity", "Dichte");
    addKnob ("genRange", "Umfang Okt.");
    addKnob ("genLowOct", "Tiefste Okt.");
    addKnob ("genJump", "Flach / Wild");
    addKnob ("genAnchor", "Anker Kick");
    addKnob ("genVelRand", "Vel.-Zufall");
    addKnob ("genAccent", "Akzente");
    addKnob ("genGateRand", U ("Längen-Zuf."));
    addKnob ("genLegato", "Glide-Anteil");
    addKnob ("genGlide", "Glide");
    addCombo ("expLoops", "Wiederh.");

    // Generator-Buttons
    expert = (bool) proc.apvts.state.getProperty ("expert", false);
    expertButton.setClickingTogglesState (true);
    expertButton.setToggleState (expert, juce::dontSendNotification);
    expertButton.setButtonText (expert ? U ("EXPERTE ▾") : U ("EXPERTE ▸"));
    expertButton.setColour (juce::TextButton::buttonOnColourId, magenta.darker (0.3f));
    expertButton.onClick = [this]
    {
        expert = expertButton.getToggleState();
        expertButton.setButtonText (expert ? U ("EXPERTE ▾") : U ("EXPERTE ▸"));
        proc.apvts.state.setProperty ("expert", expert, nullptr);
        showInfo (expert ? U ("Experten-Modus: Blöcke tauschen / teilen / zusammenfügen, nur Rhythmus, nur Töne, variieren.")
                         : U ("Experten-Modus zu."));
        resized(); repaint();
    };
    addAndMakeVisible (expertButton);
    diceButton.label = {};   // nur das Würfel-Symbol
    leadVaryButton.setColour (juce::TextButton::buttonColourId, cyan.darker (0.55f));
    leadVaryButton.setTooltip (U ("Variationen aus deiner Melodie: Stärke, was sich ändert, Form, Komplexität, Grenzen. Mit Auswahl nur diese Noten."));
    leadVaryButton.onClick = [this] { showLeadVaryPanel(); };
    addChildComponent (leadVaryButton);
    relButton.setButtonText (U ("ZUSAMMENSPIEL"));
    relButton.setTooltip (U ("Beziehungen: Bass und Kick, Bass folgt der Akkordfolge, Lead-Partner zur Bassline, Energieverlauf. Alles aus = wie bisher."));
    relButton.onClick = [this] { showRelationsPanel(); };
    addChildComponent (relButton);
    diceButton.setTooltip (U ("Würfeln – neue Variation (gesperrte Noten bleiben). Nur die Auswahl: ⌥/Alt + Klick."));
    backButton.setTooltip (U ("Undo – einen Schritt zurück"));
    fwdButton.setTooltip (U ("Redo – wieder vor"));
    addToggle ("bassDiceFree", U ("Frei"));
    diceButton.onClick = [this]
    {
        // WÜRFELN = immer das ganze Pattern (gesperrte Noten bleiben). Nur die Auswahl: ⌥/Alt-Klick.
        const auto sel = stepView.selection();
        const bool onlySelection = juce::ModifierKeys::getCurrentModifiers().isAltDown() && ! sel.empty();
        if (onlySelection) showInfo (proc.diceSelection (sel));
        else
        {
            proc.dice();
            if (proc.isBass())
                showInfo (U ("Neu gewürfelt: ") + proc.lastBassDiceInfo + U (". „Frei“ an = Kategorien mischen."));
            else
                showInfo (proc.flag ("genFlat") ? U ("Neu gewürfelt – FLAT ist an: alle Noten bleiben auf dem Grundton, nur der Rhythmus ändert sich.")
                                                : U ("Neu gewürfelt (ganzes Pattern). Nur die Auswahl neu: ⌥/Alt + WÜRFELN."));
        }
        stepView.clearSelection();
        stepView.repaint();
    };
    fillButton.setColour (juce::TextButton::buttonColourId, cyan.darker (0.6f));
    fillButton.setTooltip (U ("Bass-Fill in den markierten Bereich setzen (Art: Regler Bass-Fill, Zufall = jedes Mal anders)"));
    fillButton.onClick = [this] { showInfo (proc.fillSelection (stepView.selection())); stepView.repaint(); };
    addChildComponent (fillButton);
    transformButton.setColour (juce::TextButton::buttonColourId, magenta.darker (0.55f));
    transformButton.setTooltip (U ("Melodie verwandeln: Spiegel, Umkehrung, Quart/Quint, dehnen … (mit Auswahl nur der markierte Bereich)"));
    transformButton.onClick = [this]
    {
        juce::PopupMenu m;
        const auto& names = psy::transform::names();
        m.addSectionHeader (stepView.selection().empty() ? U ("Ganzes Pattern verwandeln") : U ("Auswahl verwandeln"));
        for (int i = 0; i < (int) names.size(); ++i)
        {
            if (i == 2 || i == 4 || i == 6 || i == 8 || i == 10) m.addSeparator();
            if (i == (int) psy::transform::Retrograde) m.addSectionHeader (U ("Rhythmus & Variation"));
            m.addItem (i + 1, U (names[(size_t) i]));
        }
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&transformButton), [this] (int r)
        {
            if (r <= 0) return;
            showInfo (proc.transformPattern (r - 1, stepView.selection()));
            stepView.repaint();
        });
    };
    addChildComponent (transformButton);
    intervalButton.setTooltip (U ("Intervall-Engine: welche Intervalle (Terz, Quarte, Quinte, Oktave …) die Melodie benutzen darf"));
    intervalButton.onClick = [this]
    {
        auto panel = std::make_unique<IntervalPanel> (proc.apvts, [this]
        {
            requestRegen (true);
            showInfo (proc.flag ("ivOn") ? U ("Intervall-Engine an – Melodie benutzt die gewählten Intervalle (wirkt beim Würfeln und auf Regler).")
                                         : U ("Intervall-Engine aus."));
        });
        juce::CallOutBox::launchAsynchronously (std::move (panel), intervalButton.getScreenBounds(), nullptr);
    };
    addChildComponent (intervalButton);
    rhythmButton.onClick = [this] { proc.diceRhythm(); };
    swapButton.onClick  = [this] { showInfo (proc.leadBlockAction (0)); };
    splitButton.onClick = [this]
    {
        const auto sel = stepView.selection();
        showInfo (sel.empty() ? proc.leadBlockAction (1) + U ("  (Tipp: Noten auswählen = genau diese teilen)") : proc.splitNotes (sel));
        stepView.clearSelection();
    };
    glitchButton.setColour (juce::TextButton::buttonColourId, magenta.darker (0.55f));
    glitchButton.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    glitchButton.setTooltip (U ("Glitch: macht einen Beat (oder die Auswahl) zu schnellen Rolls mit steigender Velocity, auch Hitech-Rampe mit Triller. Strg/Cmd = Hitech auf alles, Shift = Glitches entfernen."));
    glitchButton.onClick = [this]
    {
        const auto mods = juce::ModifierKeys::currentModifiers;
        showInfo (proc.glitch (mods.isShiftDown(), stepView.selection(), mods.isCommandDown()));
        stepView.repaint();
    };
    for (auto* sl : { &velMinSlider, &velMaxSlider })
    {
        sl->setSliderStyle (juce::Slider::LinearBar);
        sl->setTextBoxIsEditable (true);
        sl->setColour (juce::Slider::trackColourId, magenta.withAlpha (0.45f));
        sl->setColour (juce::Slider::textBoxTextColourId, text);
        addAndMakeVisible (*sl);
    }
    if (const char* t = fk::tooltipFor ("velMin")) velMinSlider.setTooltip (juce::String::fromUTF8 (t));
    if (const char* t = fk::tooltipFor ("velMax")) velMaxSlider.setTooltip (juce::String::fromUTF8 (t));
    velMinAtt = fkAttach<APVTS::SliderAttachment> (proc.apvts, "velMin", velMinSlider);
    velMaxAtt = fkAttach<APVTS::SliderAttachment> (proc.apvts, "velMax", velMaxSlider);
    velMinSlider.textFromValueFunction = [] (double v) { return "Min " + juce::String ((int) v); };
    velMaxSlider.textFromValueFunction = [] (double v) { return "Max " + juce::String ((int) v); };
    velMinSlider.valueFromTextFunction = [] (const juce::String& t) { return (double) t.retainCharacters ("0123456789").getIntValue(); };
    velMaxSlider.valueFromTextFunction = velMinSlider.valueFromTextFunction;
    velMinSlider.updateText(); velMaxSlider.updateText();
    // Min/Max wirken sofort auf das Pattern (wie die anderen Generator-Regler), nicht erst beim nächsten Würfeln
    for (auto* sl : { &velMinSlider, &velMaxSlider })
    {
        // nicht bei Bassline: dort klingt jede Note mit 100 % (Phase 1), und geladene Bass-Presets bleiben unangetastet
        sl->onValueChange = [this] { if (! suppressRegen && proc.param ("cat") != 1) requestRegen (false); };
        sl->onDragEnd = [this] { if (! suppressRegen && proc.param ("cat") != 1) requestRegen (true); };
    }
    velAccentAtt = fkAttach<APVTS::ButtonAttachment> (proc.apvts, "velAccent", velAccentToggle);
    addAndMakeVisible (velAccentToggle);
    velRandomButton.setColour (juce::TextButton::buttonColourId, magenta.darker (0.5f));
    velRandomButton.onClick = [this]
    {
        stepView.randomVelocity (proc.param ("velMin"), proc.param ("velMax"), proc.flag ("velAccent"));
    };
    addAndMakeVisible (velRandomButton);
    // 15.12.: MIDI-Modifier (ersetzt die Länge-Zeile und den Längen-Zufall im Lead)
    // 15.12.: PATTERN-Schalter im Generator – an = das Pattern spielt (Standard), aus = sichtbar aus
    patternSwitch.setButtonText ("PATTERN");
    patternSwitch.setTooltip (U ("PATTERN an: der Generator spielt dein Pattern, sobald du eine Taste hältst. Aus: die Tasten spielen normale Noten."));
    patternSwitch.onClick = [this]
    {
        const bool on = patternSwitch.getToggleState();
        proc.apvts.state.setProperty ("genPatternOff", ! on, nullptr);
        setMode (on ? 2 : 0);
        showInfo (on ? U ("PATTERN an – Taste halten, der Generator spielt.") : U ("PATTERN aus – die Tasten spielen normale Noten."));
    };
    patternSwitch.setToggleState (proc.param ("mode") == 2, juce::dontSendNotification);
    addChildComponent (patternSwitch);
    modifierPanel = std::make_unique<ModifierPanel> (proc, [this] (const juce::String& t) { showInfo (t); stepView.repaint(); });
    addAndMakeVisible (*modifierPanel);
    flatButton.setClickingTogglesState (true);
    flatButton.setColour (juce::TextButton::buttonOnColourId, gold);
    flatButton.setColour (juce::TextButton::textColourOnId, bg);
    flatAtt = fkAttach<APVTS::ButtonAttachment> (proc.apvts, "genFlat", flatButton);
    flatButton.onClick = [this]
    {
        if (flatButton.getToggleState())
        {
            proc.applyGlideToCurrent();   // sofort flach machen
            showInfo (U ("FLAT an: alle Noten auf dem Grundton – WÜRFELN ändert nur noch den Rhythmus."));
        }
        else
        {
            if (! proc.regeneratePreview()) showInfo (U ("FLAT aus – geladene/bearbeitete Patterns bleiben flach, WÜRFELN bringt die Töne zurück."));
            else { proc.commitPreview(); showInfo (U ("FLAT aus: die Töne sind zurück.")); }
        }
        stepView.repaint();
    };
    mergeButton.onClick = [this]
    {
        const auto sel = stepView.selection();
        showInfo (sel.empty() ? proc.leadBlockAction (2) + U ("  (Tipp: Noten auswählen = genau diese verbinden)") : proc.mergeNotes (sel));
        stepView.clearSelection();
    };
    swapButton.setColour (juce::TextButton::buttonColourId, panelHi.brighter (0.15f));
    notesButton.onClick = [this] { proc.diceNotes(); };
    varyButton.onClick = [this] { proc.vary(); showInfo (U ("Variation: Rhythmus bleibt, einige Töne bewegen sich in der Skala.")); };
    importButton.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("MIDI-Datei laden",
            juce::File::getSpecialLocation (juce::File::userHomeDirectory), "*.mid;*.midi");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc)
                              {
                                  auto f = fc.getResult();
                                  const juce::ScopedValueSetter<bool> svs (suppressRegen, true);
                                  if (f.existsAsFile()) showInfo (proc.importMidiFile (f));
                              });
    };
    instrumentBtn.setTooltip (U ("Instrument im Plugin laden (z. B. Serum): FractalKeys spielt es direkt, der Klang kommt aus dieser Spur – ohne MIDI-Routing. Wird mit dem Projekt gespeichert."));
    instrumentBtn.onClick = [this] { instrumentMenuShow(); };
    addAndMakeVisible (instrumentBtn);
    updateInstrumentBtn();
        savePresetButton.onClick = [this]
    {
        const auto suggested = proc.lastPresetName.isNotEmpty() ? proc.lastPresetName : juce::String ("Mein Preset");
        chooser = std::make_unique<juce::FileChooser> ("Preset speichern",
            FractalKeysProcessor::presetFolder().getChildFile (juce::File::createLegalFileName (suggested) + ".fkpreset"), "*.fkpreset");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                | juce::FileBrowserComponent::warnAboutOverwriting,
                              [this] (const juce::FileChooser& fc)
                              {
                                  auto f = fc.getResult();
                                  if (f == juce::File()) return;
                                  showInfo (proc.saveUserPreset (f) ? U ("Preset gespeichert: ") + f.getFileNameWithoutExtension()
                                                                     + (proc.host.hasInstrument() ? U (" (mit Instrument ") + proc.host.currentName() + U (" – lädt beides)") : juce::String())
                                                                    : U ("Preset konnte nicht gespeichert werden."));
                                  refreshPresetList();
                              });
    };
    presetBox.setTextWhenNothingSelected (U ("Preset wählen…"));
    presetBox.onChange = [this]
    {
        const int id = presetBox.getSelectedId();
        if (id <= 0) return;
        const juce::ScopedValueSetter<bool> svs (suppressRegen, true);
        if (id >= 500 && id < 1000)
            showInfo (proc.loadBassPreset (id - 500));
        else if (id < 500)
            showInfo (proc.loadFactoryMelody (id - 1));
        else if (id - 1000 < userPresetFiles.size())
            showInfo (proc.loadUserPreset (userPresetFiles[id - 1000]));
    };
    addAndMakeVisible (presetBox);
    refreshPresetList();
    libraryBox.setTextWhenNothingSelected (U ("Bibliothek: Bassline wählen…"));
    libraryBox.onChange = [this]
    {
        const int id = libraryBox.getSelectedId();
        if (id <= 0 || id - 1 >= libraryList.size()) return;
        const juce::ScopedValueSetter<bool> svs (suppressRegen, true);
        showInfo (proc.loadLibraryFile (libraryList[id - 1]));
    };
    libFolderButton.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> (U ("Ordner mit Bassline-MIDIs wählen"),
                                                       FractalKeysProcessor::libraryFolder().isDirectory() ? FractalKeysProcessor::libraryFolder()
                                                           : juce::File::getSpecialLocation (juce::File::userDesktopDirectory));
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                              [this] (const juce::FileChooser& fc)
                              {
                                  const auto d = fc.getResult();
                                  if (! d.isDirectory()) return;
                                  FractalKeysProcessor::setLibraryFolder (d);
                                  refreshLibrary();
                                  showInfo (juce::String (libraryList.size()) + U (" Basslines gefunden – oben im Feld auswählen."));
                              });
    };
    addAndMakeVisible (libraryBox);
    addAndMakeVisible (libFolderButton);
    refreshLibrary();
    infoLabel.setColour (juce::Label::textColourId, cyan);
    infoLabel.setFont (juce::FontOptions (12.5f));
    addAndMakeVisible (infoLabel);
    showInfo (U ("Tipp: MIDI-Datei einfach aufs Plugin ziehen – Tonart wird erkannt."));
    backButton.onClick = [this] { proc.historyBack(); showInfo (U ("Undo – einen Schritt zurück (auch Cmd + Z in der Pianoroll).")); };
    fwdButton.onClick = [this] { proc.historyForward(); showInfo (U ("Redo – wieder vor (Cmd + Shift + Z).")); };
    panicButton.onClick = [this] { proc.panic(); showInfo (U ("PANIC: alle Noten aus – hängende Töne sind beendet.")); };
    panicButton.setTooltip (U ("Alle Noten aus (falls im Synth ein Ton hängen bleibt)"));
    panicButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff7a1f2b));
    panicButton.getProperties().set ("role", "danger");   // D2: Warnfarbe nur für PANIC und Löschen
    setClearMods.getProperties().set ("role", "danger");
    setFactory.getProperties().set ("role", "danger");
    panicButton.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    addAndMakeVisible (panicButton);
    initButton.setTooltip (U ("Einen Bereich auf die Startwerte setzen. Inhalte wie Pattern und Akkordfolge bleiben; Rückgängig im selben Menü."));
    initButton.onClick = [this] { showInitMenu(); };
    addAndMakeVisible (initButton);
    presetPrev.onClick = [this] { stepPreset (-1); };
    presetNext.onClick = [this] { stepPreset (+1); };
    addAndMakeVisible (presetPrev);
    addAndMakeVisible (presetNext);
    lockButton.setTooltip (U ("Gewählte Noten sperren (🔒): Würfeln, Evolve, Fill und Slice lassen sie stehen. Nochmal drücken = entsperren. Taste L oder Rechtsklick in die Auswahl geht auch."));
    lockButton.onClick = [this] { showInfo (stepView.toggleLockSelection()); stepView.grabKeyboardFocus(); };
    unlockButton.setTooltip (U ("Alle Sperren im Pattern lösen."));
    unlockButton.onClick = [this]
    {
        auto pat = proc.getPattern();
        for (auto& s : pat.steps) s.locked = false;
        proc.setPattern (pat, true);
    };
    clearButton.onClick = [this]
    {
        auto pat = proc.getPattern();
        for (auto& s : pat.steps) if (! s.locked) s.on = false;
        proc.setPattern (pat, true);
    };
    sliceButton.setButtonText (U ("✂ SLICE"));
    sliceButton.setTooltip (U ("Schere: im LEAD zufällig einzelne Noten in kürzere teilen (es fällt nie eine Note weg). Sonst: Muster an den Noten zerschneiden und neu ordnen. ↶ = zurück."));
    sliceButton.onClick = [this] { showInfo (proc.sliceShuffle()); stepView.repaint(); };
    // 26.12.: GENERATOR – Tonhöhen-Kurve, Zauberwürfel, Ton-Würfel, Klaviatur, Live-Memory
    curveButton.setButtonText (U ("∿ KURVE"));
    curveButton.setTooltip (U ("Tonhöhen-Kurve: eine Linie wie ein LFO liegt über dem Pattern. Unten = tiefe Töne, nach oben gezogen = höhere Töne der Skala – der Würfel macht den Rhythmus, die Kurve die Melodie."));
    curveButton.setColour (juce::TextButton::buttonOnColourId, Design::C::play.withAlpha (0.55f));
    curveButton.onClick = [this] { showInfo (proc.setPitchCurveOn (! proc.flag ("pcOn"))); curveButton.setToggleState (proc.flag ("pcOn"), juce::dontSendNotification); stepView.clearSelection(); stepView.repaint(); };
    cubeButton.setComponentID ("cubeButton"); curveButton.setComponentID ("curveButton"); stepView.setComponentID ("stepView");
    cubeButton.setButtonText (U ("ZAUBERWÜRFEL"));
    cubeButton.setTooltip (U ("Zauberwürfel: dein Pattern sitzt in acht Blöcken auf den Ecken eines Würfels. Seiten drehen = Blöcke tauschen und verdrehen. Gelöst = dein Original."));
    cubeButton.setColour (juce::TextButton::buttonOnColourId, Design::C::play.withAlpha (0.55f));
    cubeButton.onClick = [this] { cubeOpen = ! cubeOpen; resized(); repaint(); };
    toneDiceButton.setButtonText (U ("TON-WÜRFEL"));
    toneDiceButton.setTooltip (U ("Würfelt nur die Tonhöhen, der Rhythmus bleibt. Die Auswahl daneben bestimmt wie: in der Skala, nur Oktaven oder nur Halbtöne. Der Regler VARIATION bestimmt, wie viele Noten sich ändern."));
    toneDiceButton.onClick = [this] { showInfo (proc.diceTones()); stepView.repaint(); };
    toneDiceButton.setColour (juce::TextButton::buttonColourId, Design::C::play.withAlpha (0.22f));
    if (auto* ch = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter ("toneDice"))) toneDiceBox.addItemList (ch->choices, 1);
    toneDiceAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "toneDice", toneDiceBox);
    toneDiceBox.setTooltip (U ("Was der Ton-Würfel ändert: Skala = Töne wandern in der Skala. Nur Oktaven = gleicher Ton, andere Lage. Nur Halbtöne = ein Halbton daneben."));
    if (auto* ch = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter ("memBars"))) memBarsBox.addItemList (ch->choices, 1);
    memBarsAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "memBars", memBarsBox);
    memBarsBox.setTooltip (U ("Live-Memory: wie viele der zuletzt gespielten Takte im Clip landen. Auch nach zehn Minuten Spielen bekommst du nur diesen Ausschnitt."));
    miniKeys = std::make_unique<MiniKeys> (proc);
    memoryBox = std::make_unique<MemoryBox> (proc);
    memoryBox->onInfo = [this] (const juce::String& t) { showInfo (t); };
    memoryBox->setTooltip (U ("Live-Memory: FractalKeys merkt sich, was gespielt wurde. Hier herausziehen = die letzten Takte als MIDI-Clip in deine DAW."));
    cubeView = std::make_unique<CubeView> (proc);
    cubeView->onInfo = [this] (const juce::String& t) { showInfo (t); stepView.repaint(); };
    cubeView->onClose = [this] { cubeOpen = false; resized(); repaint(); };
    for (auto* c : std::initializer_list<juce::Component*> { &curveButton, &cubeButton, &toneDiceButton, &toneDiceBox, &memBarsBox, miniKeys.get(), memoryBox.get() }) addChildComponent (*c);
    addChildComponent (*cubeView);
    evolveButton.setButtonText (U ("EVOLVE"));
    evolveButton.setTooltip (U ("EVOLVE: flache Bassline fein variieren (wie viele Noten, wie weit, welche) und über den Track Stufe für Stufe aufbauen."));
    evolveButton.onClick = [this] { showEvolvePanel(); };
    jamBtn.setButtonText (U ("JAM  ▴"));
    jamBtn.setTooltip (U ("JAM: Loop festhalten, MIDI-Glitch, Scatter, Tonsprünge, CC-Zufall, Audio-Glitch, Pan-Jitter und Makros fürs geladene Instrument."));
    jamBtn.onClick = [this] { showJamPanel(); };
    addAndMakeVisible (jamBtn);
    jamLoopQuick.setButtonText (U ("LOOP"));
    jamLoopQuick.setTooltip (U ("LOOP festhalten: wiederholt die letzten Takte, solange an (Länge im JAM-Fenster). Auch per DAW automatisierbar."));
    addAndMakeVisible (jamLoopQuick);
    jamLoopAtt = fkAttach<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "jamLoop", jamLoopQuick);
    melInterpretBtn.setButtonText (U ("MIDI-Datei interpretieren …"));
    melInterpretBtn.setTooltip (U ("Wählt eine MIDI-Datei, nimmt die höchste Linie als Melodie und schickt sie mit den aktuellen Einstellungen "
                                   "durch die Melodie-Engine. Das Ergebnis (Original + Ergebnis als zwei Spuren) liegt danach neben der Datei."));
    addChildComponent (melInterpretBtn);
    melInterpretBtn.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> (U ("MIDI-Datei für die Melodie-Engine"), juce::File(), "*.mid;*.midi");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc)
                              {
                                  const auto f = fc.getResult();
                                  if (f.existsAsFile()) showInfo (proc.interpretMidiFile (f));
                              });
    };
    saveButton.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("MIDI speichern",
            juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("FractalKeys Lead.mid"), "*.mid");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                | juce::FileBrowserComponent::warnAboutOverwriting,
                              [this] (const juce::FileChooser& fc)
                              {
                                  auto target = fc.getResult();
                                  if (target == juce::File()) return;
                                  proc.writeMidiFile().copyFileTo (target.withFileExtension ("mid"));
                              });
    };
    for (auto* b : { &glitchButton, &flatButton, &rhythmButton, &swapButton, &splitButton, &mergeButton, &notesButton, &varyButton, &backButton, &fwdButton, &lockButton, &unlockButton, &clearButton, &sliceButton, &evolveButton,
                     &saveButton, &importButton, &savePresetButton })
        addAndMakeVisible (b);
    addAndMakeVisible (diceButton);
    diceButton.setTooltip (juce::String::fromUTF8 ("Neues Pattern würfeln (Velocity im Bereich Min..Max)"));

    historyLabel.setJustificationType (juce::Justification::centred);
    historyLabel.setColour (juce::Label::textColourId, dim);
    addAndMakeVisible (historyLabel);

    statusLabel.setJustificationType (juce::Justification::centredRight);
    statusLabel.setColour (juce::Label::textColourId, dim);
    addAndMakeVisible (statusLabel);

    addAndMakeVisible (stepView);
    addChildComponent (noteInfo);
    noteInfo.onEdit = [this] (int f, const juce::String& t) { applyNoteInfo (f, t); };
    noteInfo.onWheel = [this] (int f, int seg, int steps, bool shift) { wheelNoteEdit (f, seg, steps, shift); };
    noteInfo.setScaleLock (proc.pitchScaleLock());
    noteInfo.onScaleLock = [this] (bool on)
    {
        proc.setPitchScaleLock (on);   // nur die Bedienung – vorhandene Noten bleiben unverändert
        showInfo (on ? U ("Skalenbindung an: Mausrad auf der Tonhöhe springt von Skalenton zu Skalenton.")
                     : U ("Skalenbindung aus: Mausrad auf der Tonhöhe geht in Halbtönen – auch Töne außerhalb der Skala."));
    };
    stepView.onWheelLength = [this] (int steps, bool shift)
    {
        // 15.12.: Raster 1/32 an = jede Raste eine Zweiunddreißigstel, eingerastet; Shift = 1 Tick (frei)
        if (! shift && proc.flag ("lenSnap32")) wheelNoteEdit (NoteInfoBar::FLength, 4, steps, false);
        else wheelNoteEdit (NoteInfoBar::FLength, shift ? 3 : 2, steps, false);
    };
    addAndMakeVisible (arpView);
    addChildComponent (musterView);
    addChildComponent (chordWheel);
    addChildComponent (progStrip);
    addChildComponent (dialogView);
    addChildComponent (voicesView);
    for (int i = 1; i <= 4; ++i)
    {
        const juce::String p = "lfo" + juce::String (i);
        addCombo (p + "Shape", U ("Form"));
        addCombo (p + "Rate", U ("Tempo (alt)"));
        addKnob (p + "Sync", U ("Tempo"));
        addKnob (p + "Hz", U ("Hz"));
        addToggle (p + "HzMode", U ("Hz"));
        addToggle (p + "Uni", U ("Unipolar"));
        addCombo (p + "Retrig", U ("Modus"));
        addKnob (p + "Depth", U ("Depth"));
        addKnob (p + "Offset", U ("Offset"));
        addKnob (p + "Phase", U ("Phase"));
        addKnob (p + "Width", U ("Skew/Breite"));
        addKnob (p + "Smooth", U ("Smooth"));
        addKnob (p + "Delay", U ("Delay"));
        addKnob (p + "Rise", U ("Fade-in"));
        addKnob (p + "Fall", U ("Fall"));
        addKnob (p + "Rand", U ("Zufall"));
        addKnob (p + "Quant", U ("Stufen"));
        if (auto* sl = dynamic_cast<juce::Slider*> (ctrls[p + "Phase"].comp.get()))
        {
            sl->textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (v * 360.0)) + U ("°"); };
            sl->valueFromTextFunction = [] (const juce::String& t) { return t.retainCharacters ("0123456789.").getDoubleValue() / 360.0; };
            sl->updateText();
        }
        if (auto* sl = dynamic_cast<juce::Slider*> (ctrls[p + "Quant"].comp.get()))
        {
            sl->textFromValueFunction = [] (double v) { return v < 2 ? U ("aus") : juce::String (juce::roundToInt (v)); };
            sl->updateText();
        }
        lfoScopes.push_back (std::make_unique<LfoScope> (proc, i - 1));
        lfoScopes.back()->onInfo = [this] (const juce::String& t) { showInfo (t); };
        addChildComponent (*lfoScopes.back());
        lfoRows.push_back (std::make_unique<LfoListRow> (proc, i - 1));
        lfoRows.back()->onSelect = [this, i] { selectLfo (i - 1); };
        addChildComponent (*lfoRows.back());
    }
    for (int j = 0; j < psy::lfo::numSlots; ++j)
    {
        matrixRows.push_back (std::make_unique<MatrixRow> (proc, j));
        auto& mr = *matrixRows.back();
        mr.onInfo = [this] (const juce::String& t) { showInfo (t); layoutMatrixRows(); repaint(); };
        mr.onPickParam = [this, j] (int) { pickParamForSlot (j, matrixRows[(size_t) j].get()); };
        mr.onJumpParam = [this] (int slot) { const auto id = proc.slotParamId (slot); if (proc.param (("m" + juce::String (slot + 1) + "Tgt").toRawUTF8()) == 6 && id.isNotEmpty()) showParam (id); else showInfo (U ("Dieses Ziel ist kein Regler im Plugin (MIDI CC, Pitchbend …).")); };
        mr.onJumpLfo = [this] (int lfo) { lfoSel = lfo; dock = 0; setDock (2); };
        matrixContent.addAndMakeVisible (mr);
    }
    matrixView.setViewedComponent (&matrixContent, false);
    matrixView.setScrollBarsShown (true, false);
    addChildComponent (matrixView);
    matrixFilter.setTextToShowWhenEmpty (U ("Suchen: Quelle oder Ziel …"), dim);
    matrixFilter.onTextChange = [this] { layoutMatrixRows(); };
    matrixOnlyActive.setToggleState (true, juce::dontSendNotification);
    matrixOnlyActive.onClick = [this] { layoutMatrixRows(); };
    matrixAdd.onClick = [this]
    {
        for (int j = 0; j < psy::lfo::numSlots; ++j)
            if (proc.param (("m" + juce::String (j + 1) + "Src").toRawUTF8()) == 0)
            {
                proc.setSlotSource (j, lfoSel);
                if (auto* prm = proc.apvts.getParameter ("m" + juce::String (j + 1) + "Byp")) prm->setValueNotifyingHost (0.0f);
                layoutMatrixRows();
                pickParamForSlot (j, &matrixAdd);
                return;
            }
        showInfo (U ("Alle 16 Plätze belegt."));
    };
    for (auto* c : std::initializer_list<juce::Component*> { &matrixFilter, &matrixOnlyActive, &matrixAdd }) addChildComponent (c);
    // LFO-Werkzeuge
    lfoPencil.setClickingTogglesState (true);
    lfoPencil.onClick = [this] { for (auto& sc : lfoScopes) sc->pencil = lfoPencil.getToggleState(); showInfo (lfoPencil.getToggleState() ? U ("Stift: in die Kurve malen (Stufen auf 1/32).") : U ("Stift aus.")); };
    lfoMirror.onClick = [this] { curveTool (0); };
    lfoInvert.onClick = [this] { curveTool (1); };
    lfoReverse.onClick = [this] { curveTool (2); };
    lfoRepeat.onClick = [this] { curveTool (3); };
    lfoCopy.onClick = [this] { juce::SystemClipboard::copyTextToClipboard (proc.lfoToTree (lfoSel).toXmlString()); showInfo (proc.lfoName (lfoSel) + U (" kopiert.")); };
    lfoPaste.onClick = [this]
    {
        if (auto xml = juce::parseXML (juce::SystemClipboard::getTextFromClipboard()))
        {
            const auto t = juce::ValueTree::fromXml (*xml);
            if (t.hasType ("FractalKeysLFO")) { proc.lfoFromTree (lfoSel, t, false); showInfo (U ("In ") + proc.lfoName (lfoSel) + U (" eingefügt.")); resized(); return; }
        }
        showInfo (U ("Zwischenablage enthält keinen LFO – zuerst „Kopieren“."));
    };
    lfoReset.onClick = [this] { proc.resetLfo (lfoSel); showInfo (proc.lfoName (lfoSel) + U (" zurückgesetzt.")); resized(); };
    lfoPresets.onClick = [this] { lfoPresetMenu(); };
    lfoTargets.setFont (juce::FontOptions (11.0f));
    lfoTargets.setColour (juce::Label::textColourId, dim);
    for (auto* c : std::initializer_list<juce::Component*> { &lfoPencil, &lfoMirror, &lfoInvert, &lfoReverse, &lfoRepeat, &lfoCopy, &lfoPaste, &lfoReset, &lfoPresets, &lfoTargets })
        addChildComponent (c);
    // Einstellungen
    addToggle ("hostSync", U ("Tempo vom Host (DAW)"));
    addToggle ("arpStable", U ("ARP-Zufall fest (jeder Durchlauf gleich)"));   // Phase 11
    addKnob ("freeBpm", U ("Eigenes Tempo"));
    addKnob ("lfoRateAll", U ("LFO-Tempo ×"));
    addKnob ("lfoSpread", U ("Phasen-Versatz"));
    addKnob ("modDepthAll", U ("Gesamt-Stärke"));
    addKnob ("modSlew", U ("Glätten"));
    setSyncAll.onClick = [this] { proc.lfoSyncReq = true; showInfo (U ("Alle LFOs starten gemeinsam neu.")); };
    setClearMods.onClick = [this]
    {
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, U ("Alle Modulationen entfernen?"),
                                            U ("Alle 16 Verbindungen der Matrix werden gelöscht."), U ("Entfernen"), U ("Abbrechen"), this,
                                            juce::ModalCallbackFunction::create ([this] (int r)
                                            {
                                                if (r == 0) return;
                                                for (int j = 0; j < psy::lfo::numSlots; ++j) proc.removeSlot (j);
                                                showInfo (U ("Alle Modulationen entfernt.")); resized(); repaint();
                                            }));
    };
    setSaveStd.onClick = [this]
    {
        juce::MemoryBlock mb;
        proc.getPresetState (mb);   // Standard ohne Stimm-Aufnahme
        auto f = standardFile();
        f.getParentDirectory().createDirectory();
        showInfo (f.replaceWithData (mb.getData(), mb.getSize()) ? U ("Als Standard gespeichert: ") + f.getFullPathName() : U ("Konnte nicht speichern."));
    };
    setLoadStd.onClick = [this]
    {
        juce::MemoryBlock mb;
        if (standardFile().loadFileAsData (mb) && mb.getSize() > 0)
        {
            proc.setStateInformation (mb.getData(), (int) mb.getSize());
            showInfo (U ("Standard geladen."));
            resized(); repaint();
        }
        else showInfo (U ("Noch kein Standard gespeichert."));
    };
    setFactory.onClick = [this]
    {
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::WarningIcon, U ("Werkseinstellungen?"),
                                            U ("Alle Regler, LFOs und Modulationen gehen auf den Anfangszustand zurück."), U ("Zurücksetzen"), U ("Abbrechen"), this,
                                            juce::ModalCallbackFunction::create ([this] (int r)
                                            {
                                                if (r == 0) return;
                                                proc.resetAllToDefaults();
                                                showInfo (U ("Werkseinstellungen geladen.")); resized(); repaint();
                                            }));
    };
    uiScaleBox.addItemList ({ "75 %", "90 %", "100 %", "115 %", "130 %", "150 %" }, 1);
    {
        static const float sc[] = { 0.75f, 0.9f, 1.0f, 1.15f, 1.3f, 1.5f };
        const float cur = (float) (double) proc.apvts.state.getProperty ("uiScale", 1.0);
        int sel = 2;
        for (int k = 0; k < 6; ++k) if (std::abs (sc[k] - cur) < 0.01f) sel = k;
        uiScaleBox.setSelectedItemIndex (sel, juce::dontSendNotification);
        uiScaleBox.onChange = [this]
        {
            static const float s2[] = { 0.75f, 0.9f, 1.0f, 1.15f, 1.3f, 1.5f };
            const float f = s2[juce::jlimit (0, 5, uiScaleBox.getSelectedItemIndex())];
            proc.apvts.state.setProperty ("uiScale", f, nullptr);
            setScaleFactor (f);
        };
    }
    // 15.12.: Skin – Optik für alle Projekte (Datei im FractalKeys-Ordner). Ganz übernommen beim nächsten Öffnen des Fensters.
    skinBox.addItemList (Design::Skin::names(), 1);
    skinBox.setSelectedItemIndex (Design::Skin::savedIndex(), juce::dontSendNotification);
    skinBox.setTooltip (U ("Optik des Plugins. Neu: Blackwork, Heilige Geometrie, Labyrinth und Schamane mit eigenen Mustern. Ändert nur das Aussehen."));
    skinBox.onChange = [this]
    {
        const int i = juce::jlimit (0, Design::Skin::names().size() - 1, skinBox.getSelectedItemIndex());
        Design::Skin::saveIndex (i);
        Design::activeSkin() = Design::Skin::byIndex (i);
        showInfo (U ("Skin „") + Design::Skin::names()[i] + U ("“ gewählt – ganz übernommen, sobald du das Plugin-Fenster schließt und wieder öffnest."));
        repaint();
    };
    for (auto* c : std::initializer_list<juce::Component*> { &setSyncAll, &setClearMods, &setSaveStd, &setLoadStd, &setFactory, &uiScaleBox, &skinBox })
        addChildComponent (c);
    // Phase 8: Tooltips – erscheinen nach kurzem Hover, verschwinden beim Verlassen; Texte aus der zentralen Liste describe()
    addChildComponent (tipsToggle);
    // 17.12.: Die Wahl gilt auch für neue Projekte (vorher waren Tooltips in jedem neuen Projekt wieder an)
    tipsToggle.setToggleState ((bool) proc.apvts.state.getProperty ("tooltipsOn", ! Design::globalFlag ("tooltips-aus.txt")), juce::dontSendNotification);
    tipsToggle.onClick = [this]
    {
        proc.apvts.state.setProperty ("tooltipsOn", tipsToggle.getToggleState(), nullptr);
        if (tipsToggle.getToggleState()) Design::clearGlobalFlag ("tooltips-aus.txt"); else Design::setGlobalFlag ("tooltips-aus.txt");
        applyTooltips (tipsToggle.getToggleState());
        showInfo (tipsToggle.getToggleState() ? U ("Tooltips an: kurz über einem Regler verweilen.") : U ("Tooltips aus."));
    };
    // Musterseite EINSTELLUNGEN im neuen Design (Design.h)
    setSyncAll.setButtonText (U ("Alle LFOs synchronisieren"));
    setClearMods.setButtonText (U ("Alle Modulationen entfernen"));
    setSaveStd.setButtonText (U ("Als Standard speichern"));
    setLoadStd.setButtonText (U ("Standard laden"));
    setFactory.setButtonText (U ("Werkseinstellungen"));
    for (auto* c : designComps()) c->setLookAndFeel (&designLook);
    for (int v = 1; v <= 5; ++v)
    {
        const juce::String p = "v" + juce::String (v);
        addToggle (p + "On", U ("Stimme ") + juce::String (v));
        addCombo (p + "Type", U ("Art"));
        addCombo (p + "Rate", U ("Tempo"));
        addCombo (p + "Iv", U ("Intervall"));
        addKnob (p + "Len", U ("Länge"));
        addKnob (p + "Oct", U ("Oktave"));
        addKnob (p + "Dens", U ("Dichte"));
        addKnob (p + "Prob", U ("Wahrsch."));
        addKnob (p + "Chaos", U ("Chaos"));
        addKnob (p + "Vel", U ("Velocity"));
        addKnob (p + "Ch", U ("Kanal (0=Haupt)"));
        addToggle (p + "Mute", U ("Mute"));
        addToggle (p + "Solo", U ("Solo"));
        addToggle (p + "Lock", U ("Lock"));
    }
    addToggle ("voicesThru", U ("Eigene Noten hören"));
    addToggle ("vTracks", U ("Export: 1 Spur/Stimme"));
    voicesPower.setClickingTogglesState (true);
    voicesPower.getProperties().set ("role", "switch");   // Ein/Aus im Apple-Stil
    voicesPower.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffff8a5c));
    voicesPower.setColour (juce::TextButton::textColourOnId, bg);
    voicesPowerAtt = fkAttach<APVTS::ButtonAttachment> (proc.apvts, "voicesOn", voicesPower);
    voicesNew.onClick = [this] { proc.voicesReseed = true; showInfo (U ("Alle Stimmen neu gewürfelt (wirkt sofort, solange du eine Taste hältst).")); };
    addChildComponent (voicesPower);
    addChildComponent (voicesNew);
    // ---- STIMMEN 2.0 ----
    addCombo ("vgMode", U ("Stimmen-Aktivität"));
    addCombo ("vgRateMul", U ("Tempo aller Stimmen"));
    addCombo ("vgSeg", U ("Wechsel alle"));
    addKnob ("vgMax", U ("Max. Stimmen"));
    addKnob ("vgRotate", U ("Auswahl"));
    addKnob ("vgChaos", U ("Chaos"));
    addKnob ("vgDens", U ("Dichte"));
    addKnob ("vgRest", U ("Pausen"));
    addKnob ("vgNoteProb", U ("Noten-Chance"));
    addKnob ("vgOverlap", U ("Überlappung"));
    addKnob ("vgSilence", U ("Stille"));
    addKnob ("vgDensEvo", U ("Dichte-Welle"));
    addKnob ("vgHarm", U ("Harmonie"));
    addKnob ("vgTension", U ("Spannung"));
    addKnob ("vgEvoSpeed", U ("Evolution"));
    addKnob ("vgMutProb", U ("Mutation"));
    addKnob ("vgComplex", U ("Komplexität"));
    addKnob ("vgRepeat", U ("Wiederholung"));
    addKnob ("vgVariation", U ("Variation"));
    addKnob ("vgMemory", U ("Gedächtnis"));
    addKnob ("vgRecursion", U ("Rekursion"));
    addCombo ("vgMethod", U ("Mathematisches Verfahren"));
    addKnob ("vgRhythm", U ("Rhythmus"));
    addKnob ("vgGate", U ("Notenlänge"));
    addKnob ("vgVel", U ("Velocity"));
    addKnob ("vgOct", U ("Oktave"));
    voiceDice.label = "DICE";
    voiceDice.setTooltip (U ("DICE: neue Motive (gesperrte Stimmen bleiben) · Shift-Klick: auch Tempo, Länge, Dichte und Oktave würfeln"));
    voiceDice.onClick = [this]
    {
        if (juce::ModifierKeys::getCurrentModifiers().isShiftDown()) { diceVoiceParams(); return; }
        proc.voicesReseed = true;
        showInfo (U ("DICE: neue Variante – gesperrte Stimmen (LOCK) bleiben. Shift-Klick würfelt auch Tempo, Länge, Dichte und Oktave."));
    };
    voiceMutate.setTooltip (U ("Bestehende Melodien kontrolliert verändern (Stärke = Chaos, Verfahren unter ADVANCED → EVOLUTION)"));
    voiceMutate.onClick = [this] { proc.vReqMutate = true; showInfo (U ("MUTATE: einige Stimmen verändern sich – in der Skala, mit Struktur. RESET holt das Original zurück.")); };
    voiceEvolve.setTooltip (U ("Einen Entwicklungsschritt für alle freien Stimmen – frühere Motive können wiederkommen"));
    voiceEvolve.onClick = [this] { proc.vReqEvolve = true; showInfo (U ("EVOLVE: ein Schritt weiter. Automatisch: Regler „Evolution“.")); };
    voiceReset.onClick = [this] { proc.vReqReset = true; showInfo (U ("RESET: zurück zur ursprünglichen Variante.")); };
    voiceLfo.onClick = [this] { voiceLfoMenu(); };
    for (auto* b : { &voiceMutate, &voiceEvolve, &voiceReset })
        b->setColour (juce::TextButton::buttonColourId, juce::Colour (0xff2a2346));
    const char* vmn[] = { "CREATIVE", "ADVANCED" };
    for (int i = 0; i < 2; ++i)
    {
        voiceModeBtn[i].setButtonText (vmn[i]);
        voiceModeBtn[i].setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffff8a5c));
        voiceModeBtn[i].setColour (juce::TextButton::textColourOnId, bg);
        voiceModeBtn[i].onClick = [this, i] { setVoiceUi (i == 0 ? 0 : std::max (1, voiceUi)); };
        addChildComponent (voiceModeBtn[i]);
    }
    const char* vsn[] = { "STIMMEN", "DICHTE & HARMONIE", "EVOLUTION", "RHYTHMUS & AUSDRUCK" };
    for (int i = 0; i < 4; ++i)
    {
        voiceSubTabs[i].setButtonText (U (vsn[i]));
        voiceSubTabs[i].setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffff8a5c).withAlpha (0.8f));
        voiceSubTabs[i].setColour (juce::TextButton::textColourOnId, bg);
        voiceSubTabs[i].onClick = [this, i] { setVoiceUi (i + 1); };
        addChildComponent (voiceSubTabs[i]);
    }
    voiceUi = juce::jlimit (0, 4, (int) proc.apvts.state.getProperty ("vUi", 0));
    for (auto* c : std::initializer_list<juce::Component*> { &voiceDice, &voiceMutate, &voiceEvolve, &voiceReset, &voiceLfo, &voiceNet })
        addChildComponent (c);
    addCombo ("dlgMode", U ("Modus"));
    addCombo ("dlgType", U ("Antwort-Art"));
    addCombo ("dlgLen", U ("Phrasen-Länge"));
    addCombo ("dlgRate", U ("Tempo / Raster"));
    addKnob ("dlgClean", U ("Aufräumen"));
    addKnob ("dlgChaos", U ("Intellig.↔Chaos"));
    addKnob ("dlgEvolve", U ("Entwicklung"));
    addKnob ("dlgOct", U ("Oktave"));
    addKnob ("dlgPath", U ("Weg"));
    addKnob ("dlgPathLen", U ("Weg-Länge"));
    addKnob ("dlgDist", U ("Entfernung"));
    addToggle ("dlgFreeze", U ("Einfrieren"));
    addCombo ("dlgExport", U ("MIDI-Export / Ziehen"));
    addToggle ("dlgTwoTracks", U ("2 Spuren (User / Response)"));
    addToggle ("dlgThru", U ("Eigene Noten hören"));
    // MELODIE (Phase 1)
    addCombo ("meInMode", U ("Eingabe"));
    addKnob ("meOrigVel", U ("Anteil Original"));
    addKnob ("meGenVel", U ("Anteil Melodie"));
    addKnob ("meGenOct", U ("Oktave Melodie"));
    addKnob ("meSeed", U ("Seed"));
    // Phase B: intelligente Engine
    addToggle ("meIntel", U ("Intelligent"));
    addCombo ("meProfile", U ("Modus"));
    addKnob ("meStrength", U ("Eingriff"));
    addKnob ("meCourage", U ("Mut"));
    for (auto* id : { "meStrength", "meCourage" })
        if (auto* sl = dynamic_cast<juce::Slider*> (ctrls[id].comp.get()))
        {
            sl->textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (v * 100.0)) + " %"; };
            sl->valueFromTextFunction = [] (const juce::String& t) { return t.retainCharacters ("0123456789").getDoubleValue() / 100.0; };
            sl->updateText();
        }
    addToggle ("dlgThruCv", U ("Eigene Noten hören"));
    dlgPower.setClickingTogglesState (true);
    dlgPower.getProperties().set ("role", "switch");   // Ein/Aus im Apple-Stil
    dlgPower.setColour (juce::TextButton::buttonOnColourId, green);
    dlgPower.setColour (juce::TextButton::textColourOnId, bg);
    dlgPowerAtt = fkAttach<APVTS::ButtonAttachment> (proc.apvts, "dlgOn", dlgPower);
    dlgNew.onClick = [this] { proc.regenerateDialog(); showInfo (proc.param ("dlgMode") == 1 ? U ("Neue Wege gewürfelt.") : U ("Neue Antwort auf deine letzte Phrase – kommt beim nächsten Beat.")); };
    addChildComponent (dlgPower);
    addChildComponent (dlgNew);
    chordWheel.onInfo = [this] (const juce::String& t) { showInfo (t); progStrip.repaint(); };
    progStrip.onInfo = [this] (const juce::String& t) { showInfo (t); chordWheel.repaint(); };
    addCombo ("arpMuster", "Muster");
    addCombo ("musterRay", "Stern-Strahl (Mutter-Skala)");
    addCombo ("musterMessiaen", "Messiaen-Modus");
    addToggle ("musterPole", U ("+ Pol (aufwärts) / aus = − Pol gespiegelt"));
    addCombo ("musterMode", U ("Skalen-Modus"));
    addKnob ("journeyRate", U ("Reise-Tempo"));
    // KOSMOS-Spieler
    addToggle ("kzThru", U ("Eigene Taste hören"));
    // Phase 6: Akkord-Ebene für Stern, Torus, Geometrie und Helix (Generator-Zentrale ist im Plugin derzeit nicht erreichbar)
    for (int t : { (int) FractalKeysProcessor::LayerStern, (int) FractalKeysProcessor::LayerTorus, (int) FractalKeysProcessor::LayerGeo,
                   (int) FractalKeysProcessor::LayerHelix, (int) FractalKeysProcessor::LayerReise })
    {
        const juce::String pre (FractalKeysProcessor::layerPrefix (t));
        addToggle (pre + "On", U ("Akkord-Ebene"));
        addCombo (pre + "Type", U ("Akkord-Art"));
        addCombo (pre + "Dens", U ("Dichte"));
        addCombo (pre + "Pos", U ("Lage"));
        if (auto* b = dynamic_cast<juce::Button*> (ctrls[pre + "On"].comp.get()))
        {
            b->setTooltip (U ("Fügt jeder Note Akkordtöne hinzu. Melodie, Rhythmus und Längen bleiben unverändert."));
            b->onClick = [this, b] { showInfo (b->getToggleState() ? U ("Akkord-Ebene an: zusätzliche Akkordtöne, die Melodie bleibt gleich.") : U ("Akkord-Ebene aus.")); resized(); };
        }
        for (auto* suf : { "On", "Type", "Dens", "Pos" }) showCtrl (pre + suf, false);
    }
    // GEOMETRIE
    addCombo ("geoForm", U ("Form"));
    addCombo ("geoSym", U ("Symmetrie"));
    addKnob ("geoRot", U ("Rotation"));
    addKnob ("geoExp", U ("Ausdehnen"));
    addKnob ("geoDist", U ("Verzerren"));
    addKnob ("geoCplx", U ("Komplexität"));
    addKnob ("geoEvo", U ("Evolution"));
    addKnob ("mzRate", U ("Tempo"));
    addCombo ("mzDir", U ("Richtung"));
    addCombo ("mzFig", U ("Figur"));
    addCombo ("mzRhy", U ("Rhythmus"));
    addKnob ("mzChaos", U ("Chaos"));
    addKnob ("mzEvo", U ("Entwicklung"));
    addKnob ("mzDens", U ("Dichte"));
    addKnob ("mzLen", U ("Länge"));
    addKnob ("mzGate", U ("Gate"));
    addKnob ("mzOct", U ("Oktaven"));
    addKnob ("mzSwing", U ("Swing"));
    kzDiceButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff1f6b5c));
    kzDiceButton.setTooltip (U ("Neues Motiv aus derselben Struktur würfeln"));
    kzDiceButton.onClick = [this] { proc.kosmosDice(); showInfo (U ("Neues Motiv – gleiche Struktur, gleiche Regler.")); };
    addChildComponent (kzDiceButton);
    addKnob ("journeyMs", U ("Frei (ms)"));
    addCombo ("journeyBars", U ("Länge pro Kapitel"));
    addKnob ("journeyOct", U ("Oktave"));
    addToggle ("journeySoft", U ("Cluster weich (max. 4 Töne)"));
    addKnob ("journeyChaos", U ("Intellig.↔Chaos"));
    addCombo ("helixMode", U ("Helix-Modus"));
    addCombo ("helixDir", U ("Richtung"));
    addCombo ("helixRate", U ("Tempo (Stimme A)"));
    addCombo ("helixRateB", U ("Tempo Stimme B"));
    addKnob ("helixOct", U ("Okt.-Bereich"));
    addKnob ("helixInt", U ("Intervall"));
    addKnob ("helixProb", U ("Noten-Chance"));
    addKnob ("helixRep", U ("Wiederholung"));
    addKnob ("helixDens", U ("Dichte"));
    addKnob ("helixGate", U ("Gate"));
    addKnob ("helixSwing", U ("Swing"));
    addKnob ("helixVel", U ("Velocity-Welle"));
    addKnob ("helixRProb", U ("Rhythmus-Chance"));
    addKnob ("helixOctA", U ("Oktave A"));
    addKnob ("helixOctB", U ("Oktave B"));
    addKnob ("helixIntB", U ("Intervall B"));
    addToggle ("helixTwoTracks", U ("Export: 2 Spuren (A / B)"));
    hDiceButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff1f6b5c));
    hDiceButton.setTooltip (U ("Neue Helix-Melodie würfeln (gleiche Einstellungen)"));
    hDiceButton.onClick = [this] { proc.helixDice(); showInfo (U ("Helix neu gewürfelt – gilt ab sofort, auch beim MIDI-Export.")); musterView.repaint(); };
    addChildComponent (hDiceButton);

    // ---- Seite GENERATOREN ----
    addCombo ("gSpace", U ("Tonraum"));
    addKnob ("gIntel", U ("Intelligenz"));
    addKnob ("gCrea", U ("Kreativität"));
    addKnob ("gChaos", U ("Chaos"));
    addKnob ("gEvo", U ("Evolution"));
    addKnob ("gDens", U ("Dichte"));
    addKnob ("gTension", U ("Spannung"));
    addToggle ("gAuto", U ("Mit Song spielen (ohne Taste)"));
    addToggle ("gThru", U ("Eigene Taste hören"));
    addToggle ("gTracks", U ("Export: 1 Spur pro Generator"));
    genMasterBtn.setClickingTogglesState (true);
    genMasterBtn.setColour (juce::TextButton::buttonOnColourId, StepCol::on);
    genMasterBtn.setColour (juce::TextButton::textColourOnId, bg);
    genMasterBtn.setColour (juce::TextButton::buttonColourId, StepCol::off);
    genMasterBtn.setColour (juce::TextButton::textColourOffId, dim);
    genMasterBtn.onStateChange = [this] { const auto t = genMasterBtn.getToggleState() ? U ("MASTER ON") : U ("MASTER OFF"); if (genMasterBtn.getButtonText() != t) genMasterBtn.setButtonText (t); };
    genMasterAtt = fkAttach<APVTS::ButtonAttachment> (proc.apvts, "genMaster", genMasterBtn);
    genMasterBtn.setButtonText (genMasterBtn.getToggleState() ? U ("MASTER ON") : U ("MASTER OFF"));
    genMasterBtn.onClick = [this] { showInfo (genMasterBtn.getToggleState() ? U ("Generatoren AN – eine gehaltene Taste ist der Grundton, alle aktiven Generatoren spielen gleichzeitig.") : U ("Generatoren AUS – das Plugin arbeitet wieder wie vorher.")); resized(); };
    addChildComponent (genMasterBtn);
    genDiceBtn.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff1f6b5c));
    genDiceBtn.onClick = [this] { proc.generatorsDice(); showInfo (U ("Alle Generatoren neu gewürfelt (Einstellungen bleiben).")); genRoll.repaint(); };
    addChildComponent (genDiceBtn);
    addChildComponent (genRoll);
    genRoll.onSelect = [this] (int k) { setGenSelection (k); };
    for (int k = 0; k < FractalKeysProcessor::kNumGen; ++k)
    {
        const juce::String p = "g" + juce::String (k + 1);
        addCombo (p + "EvoDiv", U ("Reise-Tempo"));
        addKnob (p + "Intel", U ("Intelligenz"));
        if (k >= 4)
        {
            // weitere Generatoren der Zentrale: nur die Regler für die Detailansicht
            addCombo (p + "Out", U ("Output"));
            addCombo (p + "Rate", U ("Tempo"));
            addCombo (p + "Mult", U ("Faktor"));
            addCombo (p + "Comb", U ("Kombination"));
            const std::pair<const char*, const char*> kn[] = { { "Oct", "Oktave" }, { "Dens", "Dichte" }, { "Prob", "Chance" }, { "Ch", "Kanal" },
                { "Vel", "Velocity" }, { "Crea", "Kreativität" }, { "Chaos", "Chaos" }, { "Evo", "Evolution" }, { "Int", "Intervall" },
                { "Gate", "Gate" }, { "Swing", "Swing" }, { "Hum", "Humanize" }, { "Off", "Start (16tel)" }, { "Phase", "Phase" }, { "Hz", "Hz (frei)" } };
            for (auto& [suf, name] : kn) addKnob (p + suf, U (name));
            continue;
        }
        addCombo (p + "Type", "G" + juce::String (k + 1) + U (" Generator"));
        addCombo (p + "Out", U ("Output"));
        addCombo (p + "Rate", U ("Tempo"));
        addCombo (p + "Mult", U ("Faktor"));
        addCombo (p + "Comb", U ("Kombination"));
        addKnob (p + "Oct", U ("Oktave"));
        addKnob (p + "Dens", U ("Dichte"));
        addKnob (p + "Prob", U ("Chance"));
        addKnob (p + "Ch", U ("Kanal"));
        addKnob (p + "Vel", U ("Velocity"));
        addKnob (p + "Crea", U ("Kreativität"));
        addKnob (p + "Chaos", U ("Chaos"));
        addKnob (p + "Evo", U ("Evolution"));
        addKnob (p + "Int", U ("Intervall"));
        addKnob (p + "Gate", U ("Gate"));
        addKnob (p + "Swing", U ("Swing"));
        addKnob (p + "Hum", U ("Humanize"));
        addKnob (p + "Off", U ("Start (16tel)"));
        addKnob (p + "Phase", U ("Phase"));
        addKnob (p + "Hz", U ("Hz (frei)"));
        struct B { juce::TextButton* b; const char* text; const char* suf; juce::Colour on; };
        for (auto bd : { B { &gOnBtn[k], "ON", "On", StepCol::on }, B { &gMuteBtn[k], "M", "Mute", juce::Colour (0xffff9f43) },
                         B { &gSoloBtn[k], "S", "Solo", juce::Colour (0xff5b8cff) } })
        {
            bd.b->setButtonText (bd.text);
            bd.b->setClickingTogglesState (true);
            bd.b->setColour (juce::TextButton::buttonOnColourId, bd.on);
            bd.b->setColour (juce::TextButton::textColourOnId, bg);
            bd.b->setColour (juce::TextButton::buttonColourId, StepCol::off);
            bd.b->setColour (juce::TextButton::textColourOffId, dim);
            gBtnAtts.push_back (fkAttach<APVTS::ButtonAttachment> (proc.apvts, p + bd.suf, *bd.b));
            addChildComponent (*bd.b);
        }
        gEditBtn[k].setButtonText ("G" + juce::String (k + 1));
        gEditBtn[k].setColour (juce::TextButton::buttonOnColourId, StepCol::playing);   // gelb = ausgewählt
        gEditBtn[k].setColour (juce::TextButton::textColourOnId, bg);
        gEditBtn[k].setTooltip (U ("Details dieses Generators unten anzeigen"));
        gEditBtn[k].onClick = [this, k] { setGenSelection (k); };
        addChildComponent (gEditBtn[k]);
    }
    setGenSelection (juce::jlimit (0, 3, (int) proc.apvts.state.getProperty ("genSel", 0)));
    // ---- Generator-Zentrale ----
    {
        static const juce::Colour cardCol[] = { juce::Colour (0xffffc857), juce::Colour (0xffc9a86a), juce::Colour (0xff4fe3c1), juce::Colour (0xff9b7bff),
                                                juce::Colour (0xff4fe3c1), juce::Colour (0xffffa23a), juce::Colour (0xffb9a8ff), juce::Colour (0xff6bea6b),
                                                juce::Colour (0xffffd23f), Design::C::accent, juce::Colour (0xffff5a6e), juce::Colour (0xff5b8cff),
                                                juce::Colour (0xffff8a5c) };
        for (int k = 0; k < FractalKeysProcessor::kNumGen; ++k)
        {
            genCards.push_back (std::make_unique<GenCard> (proc, k, cardCol[k % 13]));
            genCards.back()->onDetail = [this] (int s) { showGenDetail (s); };
            addChildComponent (*genCards.back());
        }
        genBackBtn.onClick = [this] { showGenDetail (-1); };
        genGlobalBtn.onClick = [this]
        {
            juce::CallOutBox::launchAsynchronously (std::make_unique<GenGlobalPanel> (proc.apvts), genGlobalBtn.getScreenBounds(), nullptr);
        };
        auto ab = [this] (juce::TextButton& b, std::function<juce::String()> fn, juce::Colour c)
        {
            b.setColour (juce::TextButton::buttonColourId, c);
            b.onClick = [this, fn] { showInfo (fn()); abLabel.setText (proc.abStatus(), juce::dontSendNotification); abBtn.setButtonText (proc.abOnB ? "B" : "A"); };
            addChildComponent (b);
        };
        ab (abBtn,       [this] { return proc.abToggle(); },        juce::Colour (0xff2a3a6a));
        ab (abNewBtn,    [this] { return proc.abNewVariation(); },  juce::Colour (0xff5a3d8a));
        ab (abPrevBtn,   [this] { return proc.abStep (-1); },       Design::C::raised);
        ab (abNextBtn,   [this] { return proc.abStep (1); },        Design::C::raised);
        ab (abAcceptBtn, [this] { return proc.abAccept(); },        juce::Colour (0xff1f6b3c));
        ab (abDiscardBtn,[this] { return proc.abDiscard(); },       juce::Colour (0xff6b2a2a));
        ab (abOrigBtn,   [this] { return proc.abOriginal(); },      Design::C::raised);
        abBtn.setTooltip (U ("Zwischen A (gemerktes Motiv) und B (Variation) wechseln"));
        abLabel.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        abLabel.setColour (juce::Label::textColourId, Design::C::text);
        abLabel.setText (proc.abStatus(), juce::dontSendNotification);
        addChildComponent (abLabel);
        addChildComponent (genBackBtn);
        addChildComponent (genGlobalBtn);
        for (auto* b : { &gMuteDetail, &gSoloDetail })
        {
            b->setClickingTogglesState (true);
            b->setColour (juce::TextButton::buttonColourId, StepCol::off);
            b->setColour (juce::TextButton::textColourOnId, bg);
            addChildComponent (*b);
        }
        gMuteDetail.setButtonText ("MUTE");
        gMuteDetail.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffff9f43));
        gSoloDetail.setButtonText ("SOLO");
        gSoloDetail.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff5b8cff));
        genDetail = juce::jlimit (-1, FractalKeysProcessor::kNumGen - 1, (int) proc.apvts.state.getProperty ("genDetail", -1));
        if (genDetail >= 0)
        {
            const juce::String p = "g" + juce::String (genDetail + 1);
            gDetailAtts.push_back (fkAttach<APVTS::ButtonAttachment> (proc.apvts, p + "Mute", gMuteDetail));
            gDetailAtts.push_back (fkAttach<APVTS::ButtonAttachment> (proc.apvts, p + "Solo", gSoloDetail));
            genRoll.only = genDetail;
        }
    }
    addToggle ("journeyEvolve", U ("Entwickeln (jeder Durchlauf neu)"));
    jDiceButton.setTooltip (U ("Neue Melodie aus der Reise würfeln (wirkt, sobald Chaos über 0 steht)"));
    jDiceButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff5a3d8a));
    jDiceButton.onClick = [this]
    {
        proc.journeyDice();
        showInfo (proc.value ("journeyChaos") > 0.001f ? U ("Neue Melodie gewürfelt – immer in deiner Skala.")
                                                       : U ("Neu gewürfelt – dreh „Intelligenz ↔ Chaos“ hoch, damit du es hörst."));
    };
    addChildComponent (jDiceButton);
    for (int c = 0; c < psy::journey::numChapters; ++c)
    {
        chapterButtons[c].setButtonText (juce::String (c + 1) + " " + U (psy::journey::chapterNames()[(size_t) c]));
        chapterButtons[c].setClickingTogglesState (true);
        chapterButtons[c].setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffffc857));
        chapterButtons[c].setColour (juce::TextButton::textColourOnId, bg);
        chapterButtons[c].setTooltip (U ("Kapitel an/aus – nur eins an = dieses Kapitel in Schleife"));
        chapterAtts.push_back (fkAttach<APVTS::ButtonAttachment> (proc.apvts, "jCh" + juce::String (c), chapterButtons[c]));
        addChildComponent (chapterButtons[c]);
    }
    addToggle ("progOn", U ("Akkordfolge spielen (Taste halten)"));
    // ---- AKKORDE 2.0 ----
    addToggle ("progHear", U ("Akkorde hören"));
    addToggle ("progFollow", U ("Melodien folgen den Akkorden"));
    addCombo ("progRhythm", U ("Akkord-Rhythmus"));
    addCombo ("progAuto", U ("Auto-Wechsel"));
    addCombo ("progAutoBars", U ("alle"));
    addKnob ("progSurprise", U ("Überraschung"));
    addKnob ("progColor", U ("Farbig"));
    addKnob ("progCourage", U ("Mut"));
    scalePads.onInfo = [this] (const juce::String& t) { showInfo (t); };
    addChildComponent (scalePads);
    chordRandom.label = "RANDOM";
    chordRandom.setTooltip (U ("Neue Akkordfolge – passt immer zu deiner Skala. „Überraschung“: wie anders, „Mut“: Ausflüge, „Farbig“: sus/7/add9"));
    chordRandom.onClick = [this]
    {
        if (diceTgt() != 0)
        {
            // RANDOM gezielt (Längen / Voicing / Rhythmus / Melodie / Alles) – Ziel im Menü VARIATION ▾
            showInfo (proc.diceTarget (diceTgt(), false));
            if (! proc.flag ("progOn")) if (auto* p = proc.apvts.getParameter ("progOn")) p->setValueNotifyingHost (1.0f);
            repaint();
            return;
        }
        const auto label = proc.randomProgression();
        if (! proc.flag ("progOn")) if (auto* p = proc.apvts.getParameter ("progOn")) p->setValueNotifyingHost (1.0f);
        showInfo (U ("RANDOM: ") + label + U (" – ") + juce::String (proc.getProgression().size()) + U (" Akkorde. Taste halten zum Hören, < > blättert zurück."));
        repaint();
    };
    chordMutate.setTooltip (U ("Einen Akkord gegen einen verwandten tauschen (gesperrte bleiben)"));
    chordMutate.onClick = [this]
    {
        if (diceTgt() != 0) { showInfo (proc.diceTarget (diceTgt(), true)); repaint(); return; }
        proc.mutateProgression(); showInfo (U ("MUTATE: ein Akkord wurde getauscht.")); repaint();
    };
    chordPrev.onClick = [this] { chordHistoryStep (-1); };
    chordNext.onClick = [this] { chordHistoryStep (1); };
    chordFav.setTooltip (U ("Diese Folge als Favorit speichern (gilt für alle Projekte)"));
    chordFav.onClick = [this]
    {
        const auto codes = proc.progressionString();
        if (codes.isEmpty()) { showInfo (U ("Noch keine Akkordfolge.")); return; }
        juce::StringArray names;
        for (auto& c : proc.getProgression()) names.add (juce::String::fromUTF8 (psy::chordName (c).c_str()));
        auto f = userFile ("Akkordfolgen.txt");
        f.getParentDirectory().createDirectory();
        f.appendText (names.joinIntoString (" - ") + "|" + codes + "\n");
        showInfo (U ("Favorit gespeichert: ") + names.joinIntoString (" – "));
    };
    chordFavMenu.onClick = [this] { chordFavMenuShow(); };
    chordMoods.onClick = [this] { moodMenuShow(); };
    // ---- Akkorde: Power am Reiter + KREATIV ----
    chordTabPowerAtt = fkAttach<APVTS::ButtonAttachment> (proc.apvts, "progOn", chordTabPower);
    chordTabPower.setTooltip (U ("Akkordfolge an/aus"));
    chordTabPower.onClick = [this] { showInfo (chordTabPower.getToggleState() ? U ("AKKORDE an – laufen auch zu STIMMEN mit.") : U ("AKKORDE aus.")); repaint(); };
    addChildComponent (chordTabPower);   // Akkorde haben keinen eigenen Ausschalter mehr (Seite = an)
    addToggle ("progThru", U ("Eigene Noten hören"));
    addKnob ("progTension", U ("Spannung"));
    addKnob ("progEvolve", U ("Evolution"));
    addKnob ("progChaos", U ("Chaos"));
    addCombo ("progVoicing", U ("Voicing"));
    addCombo ("progMelody", U ("Melodie aus Akkorden"));
    setCtrlLabel ("progMelody", U ("Melodie (Raster)"));
    chordFractal.setTooltip (U ("Akkordfolge aus einem mathematischen Muster (Fibonacci, Goldener Schnitt, Sierpinski …)"));
    chordFractal.onClick = [this] { chordFractalMenu(); };
    chordTransform.setTooltip (U ("Die aktuelle Folge verändern: rückwärts, spiegeln, Dur/Moll, Stufe hoch/tief … (gesperrte Akkorde bleiben)"));
    chordTransform.onClick = [this] { chordTransformMenu(); };
    for (int i = 0; i < 4; ++i)
    {
        chordVar[i].setButtonText (juce::String::charToString ((juce::juce_wchar) ('A' + i)));
        chordVar[i].setTooltip (U ("Variante ") + juce::String::charToString ((juce::juce_wchar) ('A' + i))
                                + U (": leer = aktuelle Folge speichern, sonst laden zum Vergleichen. Rechtsklick = speichern/löschen."));
        chordVar[i].setClickingTogglesState (false);
        chordVar[i].setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff6bea6b));
        chordVar[i].setColour (juce::TextButton::textColourOnId, bg);
        chordVar[i].onClick = [this, i] { chordVarClick (i, juce::ModifierKeys::getCurrentModifiers().isPopupMenu()); };
        addChildComponent (chordVar[i]);
    }
    for (auto* c : std::initializer_list<juce::Component*> { &chordFractal, &chordTransform }) addChildComponent (c);
    chordLabel.setFont (juce::FontOptions (11.0f));
    chordLabel.setColour (juce::Label::textColourId, dim);
    for (auto* c : std::initializer_list<juce::Component*> { &chordRandom, &chordMutate, &chordPrev, &chordNext, &chordFav, &chordFavMenu, &chordMoods, &chordLabel })
        addChildComponent (c);
    // ---- Akkord-Erweiterungen ----
    addKnob ("progSpread", U ("Spread"));
    addKnob ("progVColor", U ("Farbe"));
    addKnob ("progVWidth", U ("Breite"));
    addKnob ("progVSmooth", U ("Glätte"));
    addCombo ("progJourney", U ("Harmonische Reise"));
    addCombo ("progTrans", U ("Übergänge"));
    addKnob ("progTransAmt", U ("Stärke"));
    addKnob ("progLenK", U ("Chord Length"));
    addCombo ("progLenMode", U ("Längen-Modus"));
    addCombo ("progLenMin", U ("Minimum"));
    addCombo ("progLenMax", U ("Maximum"));
    addKnob ("progLenRand", U ("Zufall"));
    addCombo ("progLenQ", U ("Raster"));
    addToggle ("progLenVary", U ("Jede Runde neu"));
    addCombo ("progMelMode", U ("Modus"));
    addCombo ("progMelTones", U ("Töne"));
    addCombo ("progMelDir", U ("Richtung"));
    addCombo ("progMelLen", U ("Notenlänge"));
    addKnob ("progMelDens", U ("Dichte"));
    addKnob ("progMelJump", U ("Sprünge"));
    addKnob ("progMelRhy", U ("Rhythmik"));
    addKnob ("progMelGate", U ("Gate"));
    for (auto* id : chordPlusIds()) showCtrl (id, false);
    addChildComponent (voicingView);
    chordVariationBtn.setTooltip (U ("Variationen der Folge (nur freie Akkorde) und worauf RANDOM / MUTATE wirken"));
    chordVariationBtn.onClick = [this] { chordVariationMenu(); };
    chordLibBtn.setTooltip (U ("Melody & Chord Library: Melodien und Akkordfolgen durchsuchen, vorhören, laden, MIDI importieren"));
    chordLibBtn.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff2b4a37));
    chordLibBtn.onClick = [this] { showChordLibrary(); };
    chordLenNew.setTooltip (U ("Neue Zufalls-/Muster-Längen würfeln (gesperrte Akkorde behalten ihre Länge)"));
    chordLenNew.onClick = [this] { showInfo (proc.newLenSeed()); progStrip.repaint(); };
    const char* lowNames[] = { "AKKORD-LÄNGEN", "MELODIE AUS AKKORDEN", "HARMONIE & STIL" };
    for (int i = 0; i < 3; ++i)
    {
        chordLowTabs[i].setButtonText (U (lowNames[i]));
        chordLowTabs[i].setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff6bea6b));
        chordLowTabs[i].setColour (juce::TextButton::textColourOnId, bg);
        chordLowTabs[i].onClick = [this, i] { chordLowTab = i; proc.apvts.state.setProperty ("chordLowTab", i, nullptr); resized(); };
    }
    chordLowTab = juce::jlimit (0, 2, (int) proc.apvts.state.getProperty ("chordLowTab", 0));
    for (auto* c : std::initializer_list<juce::Component*> { &chordVariationBtn, &chordLibBtn, &chordLenNew, &chordLowTabs[0], &chordLowTabs[1], &chordLowTabs[2], &chordSmart })
        addChildComponent (c);
    // Phase 4: Harmony Style, Complexity, Spannungsbogen, Orgelpunkt, rhythmische Variation, Smart Mutation
    addCombo ("progStyle", U ("Harmony Style"));
    addCombo ("progPedal", U ("Orgelpunkt"));
    addKnob ("progComplex", U ("Complexity"));
    addKnob ("progArc", U ("Spannungsbogen"));
    addKnob ("progRhyVar", U ("Rhythmus-Var."));
    addKnob ("progStrum", U ("Strum"));
    addCombo ("progStrumDir", U ("Strum-Richtung"));
    addKnob ("progMutStr", U ("Mutation"));
    for (auto* id : { "progStyle", "progPedal", "progComplex", "progArc", "progRhyVar", "progMutStr", "progStrum", "progStrumDir" }) showCtrl (id, false);
    if (auto* cb = dynamic_cast<juce::ComboBox*> (ctrls["progStyle"].comp.get()))
        cb->onChange = [this, cb]
        {
            if (proc.applyHarmonyStyle (cb->getSelectedItemIndex()))
                showInfo (U ("Harmony Style „") + cb->getText() + U ("“: Startwerte gesetzt (Farbe, Mut, Spannung, Complexity, Bogen, Orgelpunkt, Rhythmus). RANDOM folgt jetzt dem Stil."));
        };
    chordSmart.setTooltip (U ("Smart Mutation: verändert die Folge, ohne ihren Charakter zu verlieren – erster Akkord, Längen und Bass bleiben, Ersatz mit ähnlicher Funktion"));
    chordSmart.onClick = [this] { proc.smartMutateProgression(); showInfo (U ("SMART MUTATION: Folge verändert, Charakter bleibt.")); repaint(); };
    chordExpert = false;   // nur noch eine Akkordseite (die frühere Experten-Ansicht ist in die Hauptseite gewandert)
    proc.apvts.state.removeProperty ("chordExpert", nullptr);
    chordExpertBtn.setButtonText (chordExpert ? U ("← EINFACH") : U ("EXPERTE"));
    chordExpertBtn.setClickingTogglesState (true);
    chordExpertBtn.setToggleState (chordExpert, juce::dontSendNotification);
    chordExpertBtn.setTooltip (U ("Zurück zur einfachen Ansicht (Hauptseite mit Ideen, Akkorden der Tonart und deiner Folge). Alle Werte bleiben gleich."));
    chordExpertBtn.onClick = [this]
    {
        chordExpert = chordExpertBtn.getToggleState();
        proc.apvts.state.setProperty ("chordExpert", chordExpert, nullptr);
        showInfo (chordExpert ? U ("AKKORDE: Experten-Ansicht (alle Funktionen).") : U ("AKKORDE: Easy-Ansicht – Folge, RANDOM, Stil, Rhythmus und wichtigste Regler. Nichts geht verloren."));
        chordExpertBtn.setButtonText (chordExpert ? U ("← EINFACH") : U ("EXPERTE"));
        resized(); repaint();
    };
    addChildComponent (chordExpertBtn);
    updateDiceLabels();
    // ---- STERN-REISE 2.0 ----
    addKnob ("journeyVar", U ("Vielfalt"));
    addKnob ("journeyArc", U ("Bogen"));
    addKnob ("journeyMotif", U ("Leitmotiv"));
    addToggle ("journeyEndless", U ("Endlos"));
    addToggle ("journeyHold", U ("Kapitel halten"));
    addCombo ("mrBars", U ("Kapitel-Länge"));
    addKnob ("mrArc", U ("Bogen"));
    addKnob ("mzVary", U ("Varianten"));
    jNewTrip.setTooltip (U ("Eine komplett neue Reise: andere Kapitel-Reihenfolge, Strahlen, Rhythmen, Tempo und Oktaven"));
    jNewTrip.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff6b5320));
    jNewTrip.onClick = [this]
    {
        proc.journeyNewTrip();
        rememberTrip();
        showInfo (U ("Neue Reise: ") + FractalKeysProcessor::journeyName (proc.jSeed.load()) + U ("  ·  „Vielfalt“ = wie anders, < > blättert zurück, FAV + merkt sie dir."));
        resized(); repaint();
    };
    jWarp.setTooltip (U ("Sofort (ab dem nächsten Schlag) ins nächste Kapitel springen"));
    jWarp.onClick = [this] { proc.jWarpReq = true; showInfo (U ("WARP – nächstes Kapitel.")); };
    jPrev.onClick = [this] { tripHistoryStep (-1); };
    jNext.onClick = [this] { tripHistoryStep (1); };
    jFav.onClick = [this]
    {
        auto f = userFile ("Reisen.txt");
        f.getParentDirectory().createDirectory();
        f.appendText (FractalKeysProcessor::journeyName (proc.jSeed.load()) + "|" + juce::String ((juce::int64) proc.jSeed.load()) + "|" + juce::String (proc.value ("journeyVar"), 2) + "\n");
        showInfo (U ("Reise gemerkt: ") + FractalKeysProcessor::journeyName (proc.jSeed.load()));
    };
    jFavMenu.onClick = [this] { tripFavMenuShow(); };
    jTripName.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    jTripName.setColour (juce::Label::textColourId, juce::Colour (0xffe8c37a));
    jTripName.setJustificationType (juce::Justification::centred);
    for (auto* c : std::initializer_list<juce::Component*> { &jNewTrip, &jWarp, &jPrev, &jNext, &jFav, &jFavMenu, &jTripName })
        addChildComponent (c);
    addCombo ("chordLen", U ("Länge pro Akkord"));
    if (auto* box = dynamic_cast<juce::ComboBox*> (ctrls["chordLen"].comp.get()))
    {
        // Die alte Auswahl „Länge pro Akkord“ bleibt als Schnellwahl: sie stellt jetzt den stufenlosen Chord-Length-Knob ein.
        // (eigene Steuerung statt Attachment, damit ein geladenes Preset den Knob nie überschreibt)
        ctrls["chordLen"].ca.reset();
        box->onChange = [this, box]
        {
            const int i = box->getSelectedItemIndex();
            if (i < 0) return;
            setParamNotify ("chordLen", (float) i);
            setParamNotify ("progLenK", psy::chordplus::stepToKnob (psy::chordplus::stepOfOldChoice (i)));
            progStrip.repaint();
        };
        syncChordLenBox();
    }
    const char* subNames[] = { "MUSTER / STERN", "AKKORDE", "" };
    for (int i = 0; i < 3; ++i)
    {
        subTabs[i].setButtonText (subNames[i]);
        subTabs[i].setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffffc857));
        subTabs[i].setColour (juce::TextButton::textColourOnId, bg);
        subTabs[i].onClick = [this, i] { setSubPage (i); };
        addChildComponent (subTabs[i]);
    }
    subPage = juce::jlimit (0, 1, (int) proc.apvts.state.getProperty ("arpSub", 0));
    const char* plr[] = { "P", "L", "R" };
    const char* plrHelp[] = { "P – Dur ↔ Moll (gleicher Grundton)", "L – Leittonwechsel (ein Ton rückt um einen Halbton)", "R – Paralleltonart (C ↔ a)" };
    for (int i = 0; i < 3; ++i)
    {
        plrButtons[i].setButtonText (plr[i]);
        plrButtons[i].setTooltip (U (plrHelp[i]));
        plrButtons[i].onClick = [this, i]
        {
            auto prog = proc.getProgression();
            psy::Chord last = prog.empty() ? psy::Chord { proc.currentKey().root, false } : prog.back();
            if (prog.empty()) prog.push_back (last);
            const char ops[] = { 'P', 'L', 'R' };
            if ((int) prog.size() < 16) prog.push_back (psy::applyPLR (last, ops[i]));
            proc.setProgression (prog);
            showInfo (juce::String (ops[i]) + U (": ") + juce::String (psy::chordName (last)) + U (" → ") + juce::String (psy::chordName (prog.back()))
                      + U ("  – es bewegt sich nur ein Ton."));
            chordWheel.repaint(); progStrip.repaint();
        };
        addChildComponent (plrButtons[i]);
    }
    progBack.onClick = [this] { auto pr = proc.getProgression(); if (! pr.empty()) pr.pop_back(); proc.setProgression (pr); chordWheel.repaint(); progStrip.repaint(); };
    progClear.onClick = [this] { proc.setProgression ({}); chordWheel.repaint(); progStrip.repaint(); showInfo (U ("Akkordfolge geleert.")); };
    wheelToggle.setClickingTogglesState (true);
    wheelToggle.onClick = [this] { chordWheel.tonnetz = wheelToggle.getToggleState(); wheelToggle.setButtonText (chordWheel.tonnetz ? U ("Quintenkreis") : U ("Tonnetz")); chordWheel.repaint(); };
    for (auto* b : { &progBack, &progClear, &wheelToggle }) addChildComponent (*b);
    arpView.onInfo = [this] (const juce::String& t) { showInfo (t); };
    stepView.onInfo = [this] (const juce::String& t) { showInfo (t); };
    addAndMakeVisible (dragBox);

    setSize (1120, 836);
    {
        const float f = (float) (double) proc.apvts.state.getProperty ("uiScale", 1.0);
        if (std::abs (f - 1.0f) > 0.01f) setScaleFactor (f);
    }
    startTimerHz (30);
    applyTooltips ((bool) proc.apvts.state.getProperty ("tooltipsOn", ! Design::globalFlag ("tooltips-aus.txt")));   // Phase 8
}

FractalKeysEditor::~FractalKeysEditor()
{
    stopTimer();
    tipWindow.reset();
    jamPanel.reset();
    evolvePanel.reset();
    for (auto* c : designComps()) c->setLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
}

std::vector<juce::Component*> FractalKeysEditor::designComps()
{
    std::vector<juce::Component*> v { &setSaveStd, &setLoadStd, &setFactory, &uiScaleBox, &tipsToggle, &skinBox };
    for (auto* id : { "hostSync", "freeBpm", "arpStable" })
    {
        auto it = ctrls.find (id);
        if (it == ctrls.end()) continue;
        if (it->second.comp != nullptr) v.push_back (it->second.comp.get());
        if (it->second.label != nullptr) v.push_back (it->second.label.get());
    }
    return v;
}

void FractalKeysEditor::addCombo (const juce::String& id, const juce::String& textLabel)
{
    Ctrl c;
    auto box = std::make_unique<ModCombo>();
    {
        auto* bx = box.get();
        box->onModMouseDown = [this, id, bx] (const juce::MouseEvent& e) { return modMouseDown (id, bx, e); };
    }
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id)))
        box->addItemList (choice->choices, 1);
    c.ca = fkAttach<APVTS::ComboBoxAttachment> (proc.apvts, id, *box);
    if (id.startsWith ("gen"))
        box->onChange = [this] { if (! suppressRegen) requestRegen (true); };
    box->addMouseListener (this, true);
    c.label = std::make_unique<juce::Label> (id + "_l", textLabel);
    c.label->setFont (juce::FontOptions (12.0f));
    c.label->setColour (juce::Label::textColourId, dim);
    addAndMakeVisible (*box);
    addAndMakeVisible (*c.label);
    c.comp = std::move (box);
    ctrls[id] = std::move (c);
}

void FractalKeysEditor::addKnob (const juce::String& id, const juce::String& textLabel)
{
    Ctrl c;
    auto s = std::make_unique<ModSlider> (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow);
    {
        auto* ms = s.get();
        s->onModMouseDown = [this, id, ms] (const juce::MouseEvent& e) { return modMouseDown (id, ms, e); };
        s->onModDrag = [this] (const juce::MouseEvent& e)
        {
            if (modDragSlot < 0) return;
            const float a = juce::jlimit (-1.0f, 1.0f, modDragStart - (float) e.getDistanceFromDragStartY() / 120.0f + (float) e.getDistanceFromDragStartX() / 240.0f);
            proc.setSlotAmount (modDragSlot, a);
            showInfo (U ("Modulationsstärke ") + proc.lfoName (proc.param (("m" + juce::String (modDragSlot + 1) + "Src").toRawUTF8()) - 1)
                      + U (": ") + (a > 0 ? "+" : "") + juce::String (juce::roundToInt (a * 100)) + " %");
            repaint();
        };
        s->onModUp = [this, id] (const juce::MouseEvent& e)
        {
            // Klick auf den Mod-Griff ohne Ziehen = Polarität umschalten
            if (modHandleClick && modDragSlot >= 0 && e.getDistanceFromDragStart() < 3)
            {
                const bool toUni = proc.slotIsBipolar (modDragSlot);
                proc.setSlotPolarity (modDragSlot, toUni ? 2 : 1);
                showInfo (toUni ? U ("Modulation UNIPOLAR: 0 … +100 %.") : U ("Modulation BIPOLAR: −100 … +100 % um den Reglerwert."));
                repaint();
            }
            modHandleClick = false;
            modDragSlot = -1;
        };
    }
    s->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 60, 16);
    s->setColour (juce::Slider::rotarySliderFillColourId, id.startsWith ("gen") ? magenta : green);
    c.sa = fkAttach<APVTS::SliderAttachment> (proc.apvts, id, *s);
    auto* sl = s.get();
    s->onValueChange = [this, sl, id]
    {
        if (! sl->isMouseOverOrDragging()) return;            // nur echte Bewegungen durch dich
        showInfo (describe (id) + U ("   [") + sl->getTextFromValue (sl->getValue()) + U ("]"));
        if (id == "genLegato") { proc.applyGlideToCurrent(); stepView.repaint(); }        // Glide-Anteil: sofort sichtbar, auch bei geladenen Patterns
        else if (id == "genGlide") { proc.applyGlideToCurrent(); stepView.repaint(); }   // Glide: an/aus + Stärke (Linie + CC 5)
        else if (id.startsWith ("gen") && ! suppressRegen) requestRegen (false);
        if (id == "noteLen" || id == "octShift") stepView.repaint();
    };
    s->onDragEnd = [this, id] { if ((id.startsWith ("gen") && ! proc.patternFromImport) || id == "genLegato" || id == "genGlide") proc.commitPreview(); };
    s->addMouseListener (this, true);
    c.label = std::make_unique<juce::Label> (id + "_l", textLabel);
    c.label->setFont (juce::FontOptions (12.0f));
    c.label->setJustificationType (juce::Justification::centred);
    c.label->setColour (juce::Label::textColourId, dim);
    addAndMakeVisible (*s);
    addAndMakeVisible (*c.label);
    c.comp = std::move (s);
    ctrls[id] = std::move (c);
}

void FractalKeysEditor::addToggle (const juce::String& id, const juce::String& textLabel)
{
    Ctrl c;
    auto b = std::make_unique<juce::ToggleButton> (textLabel);
    c.ba = fkAttach<APVTS::ButtonAttachment> (proc.apvts, id, *b);
    if (id.startsWith ("gen"))
        b->onClick = [this] { requestRegen (true); };
    b->addMouseListener (this, true);
    addAndMakeVisible (*b);
    c.comp = std::move (b);
    ctrls[id] = std::move (c);
}

// Platziert ein Control; Label kommt über Combos bzw. unter Knobs
void FractalKeysEditor::place (const juce::String& id, juce::Rectangle<int> r)
{
    auto it = ctrls.find (id);
    if (it == ctrls.end()) return;
    auto& c = it->second;
    if (c.ca != nullptr || (c.label != nullptr && dynamic_cast<juce::ComboBox*> (c.comp.get()) != nullptr))
    {
        c.label->setBounds (r.removeFromTop (16));
        c.comp->setBounds (r.removeFromTop (26));
    }
    else if (c.sa != nullptr)
    {
        c.label->setBounds (r.removeFromTop (16));
        c.comp->setBounds (r);
    }
    else
        c.comp->setBounds (r.removeFromTop (24));
}

void FractalKeysEditor::setSubPage (int sp)
{
    subPage = juce::jlimit (0, 1, sp);
    proc.apvts.state.setProperty ("arpSub", subPage, nullptr);
    if (auto* prm = proc.apvts.getParameter ("progOn"))
    {
        if (subPage == 0) prm->setValueNotifyingHost (0.0f);
        if (subPage == 1 && ! proc.getProgression().empty()) prm->setValueNotifyingHost (1.0f);
    }
    if (subPage == 0 && proc.param ("arpMuster") == 0)
        if (auto* prm = proc.apvts.getParameter ("arpMuster")) prm->setValueNotifyingHost (prm->convertTo0to1 (1.0f));
    static const char* hints[] = {
        "MUSTER: Stern, Torus, Helix, Coltrane, Messiaen – der Arp läuft das Muster ab deiner Taste ab (NOTEN/AKKORDE + ARP an).",
        "AKKORDE: im Kreis oder Tonnetz klicken, P/L/R für Wechsel – „Akkordfolge spielen“ an, Taste halten.",
        "SEQUENZER: die Steps des Arps (Aktion, Tempo, Chance, Oktave)." };
    showInfo (U (hints[subPage]));
    resized();
    repaint();
}

void FractalKeysEditor::stepParam (const char* id, int dir)
{
    if (auto* prm = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id)))
    {
        const int n = prm->choices.size();
        const int v = psy::posMod (prm->getIndex() + dir, n);
        prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 ((float) v)); prm->endChangeGesture();
    }
}

// INIT-Menü: der Bereich der aktuellen Seite steht oben, alle anderen darunter
void FractalKeysEditor::showInitMenu()
{
    using P = FractalKeysProcessor;
    const int here = dock == 1 ? P::InitArp : dock == 2 ? P::InitLfo
                   : view == 1 ? P::InitKosmos : view == 3 ? P::InitDialog : view == 4 ? P::InitStimmen
                   : view == 7 ? P::InitAkkorde : view == 8 ? P::InitMatrix : view == 10 ? P::InitMelodie : P::InitGenerator;
    juce::PopupMenu m;
    m.addSectionHeader (U ("Auf Startwerte setzen (Inhalte bleiben)"));
    m.addItem (100 + here, U ("INIT ") + U (P::initAreaName (here)) + U ("  (diese Seite)"));
    m.addSeparator();
    for (int a = 0; a < P::NumInitAreas; ++a)
        if (a != here) m.addItem (100 + a, U ("INIT ") + U (P::initAreaName (a)));
    m.addSeparator();
    m.addItem (1, proc.canUndoInit() ? U ("Rückgängig: ") + U (P::initAreaName (proc.lastInitArea())) : U ("Rückgängig"), proc.canUndoInit());
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&initButton), [this] (int r)
    {
        if (r <= 0) return;
        showInfo (r == 1 ? proc.undoInit() : proc.initArea (r - 100));
        resized();
        repaint();
    });
}

void FractalKeysEditor::setPage (int p)
{
    if (p == 2) { if (dock != 1) setDock (1); return; }   // ARP / LFO: untere Leiste
    if (p == 5) { if (dock != 2) setDock (2); return; }
    if (p == 6) p = 0;
    if (xyzPage) { xyzPage = false; proc.apvts.state.setProperty ("xyzPage", false, nullptr); }   // 24.12.: eine andere Seite schließt das XYZ-PAD
    // 17.12.: Platz 1 = GEOMETRIE – liegt über dem GENERATOR (gleiches Modul, Pattern spielt), alle anderen Seiten schließen sie
    if (p != 2 && p != 5)
    {
        orbitPage = false;   // 18.12.: Seite GEOMETRIE ausgeblendet (Code bleibt); altes Projekt mit offener Seite läuft auf GENERATOR weiter
        proc.apvts.state.setProperty ("orbitPage", false, nullptr);
    }
    if (p == 1 || p == 3) p = 0;   // 14.12.: KOSMOS und DIALOG ausgeblendet (Code bleibt)
    if (p == 10) p = 0;            // 15.12.: MELODIE ausgeblendet (Code bleibt)
    auto setP = [this] (const char* id, float v)
    {
        if (auto* prm = proc.apvts.getParameter (id)) { prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 (v)); prm->endChangeGesture(); }
    };
    const int mode = juce::roundToInt (proc.apvts.getRawParameterValue ("mode")->load());
    if (p == 8 || p == 9)
    {
        // Werkzeug-Seiten: das zuletzt gewählte Musik-Modul läuft weiter
        view = p;
        proc.apvts.state.setProperty ("view", view, nullptr);
        showInfo (p == 8 ? U ("MATRIX: alle Modulationen – das aktive Modul läuft weiter, du hörst jede Änderung.")
                         : U ("EINSTELLUNGEN: Tempo-Quelle, globale LFO-/Modulations-Werte, Fenstergröße – das aktive Modul läuft weiter."));
        resized();
        repaint();
        return;
    }
    if (p == 7)
    {
        // AKKORDE: eigenes Musik-Modul – alle anderen Module aus
        view = 7;
        proc.apvts.state.setProperty ("view", view, nullptr);
        setP ("module", (float) FractalKeysProcessor::ModChords);
        setP ("dlgOn", 0.0f); setP ("voicesOn", 0.0f); setP ("kosmosOn", 0.0f);
        if (mode == 2) { modeBeforeArp = 2; setMode (0); }
        showInfo (U ("AKKORDE: Taste halten – es klingt. Seite EINFACH: Stil wählen oder würfeln; ② und ③ sind für Feinheiten."));
        resized();
        repaint();
        return;
    }
    if (p == 10)
    {
        // MELODIE: eigenes Musik-Modul – alle anderen Module aus
        view = 10;
        proc.apvts.state.setProperty ("view", view, nullptr);
        setP ("module", (float) FractalKeysProcessor::ModMelody);
        setP ("dlgOn", 0.0f); setP ("voicesOn", 0.0f); setP ("kosmosOn", 0.0f);
        if (mode == 2) { modeBeforeArp = 2; setMode (0); }
        showInfo (U ("MELODIE: spiel frei – Original, Interpretation (nur die neue Melodie) oder Kombination (beides). Alles passiert ohne Verzögerung beim Anschlag."));
        resized();
        repaint();
        return;
    }
    page = juce::jlimit (0, 4, p);
    view = page;
    proc.apvts.state.setProperty ("page", page, nullptr);
    proc.apvts.state.setProperty ("view", view, nullptr);
    setP ("module", (float) (page == 1 ? FractalKeysProcessor::ModKosmos : page == 3 ? FractalKeysProcessor::ModDialog
                             : page == 4 ? FractalKeysProcessor::ModVoices : FractalKeysProcessor::ModGenerator));
    setP ("dlgOn", page == 3 ? 1.0f : 0.0f);   // Dialog läuft auf seiner Seite
    setP ("voicesOn", page == 4 ? 1.0f : 0.0f);
    setP ("kosmosOn", page == 1 ? 1.0f : 0.0f);
    if (page == 4)
    {
        if (mode == 2) { modeBeforeArp = 2; setMode (0); }
        showInfo (U ("STIMMEN: Taste halten – bis zu 5 Melodien laufen gleichzeitig, jede mit eigenem Tempo und eigener Länge."));
    }
    else if (page == 3)
    {
        if (mode == 2) { modeBeforeArp = 2; setMode (0); }
        showInfo (U ("DIALOG: spiel einfach ein paar Töne – nach einer kurzen Pause antwortet das Plugin. Modus oben: Antwort, Wege oder Gegenstimme."));
    }
    else if (page == 1)
    {
        if (mode == 2) { modeBeforeArp = 2; setMode (0); }
        showInfo (U ("KOSMOS: eine Taste halten – das Muster spielt sich selbst. Unten: Tempo, Richtung, Figur, Rhythmus, Chaos, Entwicklung."));
    }
    else if (page == 0 && ! (bool) proc.apvts.state.getProperty ("genPatternOff", false))
    {
        // 15.12.: auf GENERATOR spielt das Pattern immer, außer es wurde sichtbar ausgeschaltet (Schalter PATTERN)
        if (mode != 2) setMode (2);
        modeBeforeArp = -1;
    }
    else if (modeBeforeArp == 2)
    {
        setMode (2);
        modeBeforeArp = -1;
    }
    resized();
    repaint();
}

void FractalKeysEditor::setMode (int m)
{
    if (auto* prm = proc.apvts.getParameter ("mode"))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 ((float) m));
        prm->endChangeGesture();
    }
}

void FractalKeysEditor::drawPanel (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& title, juce::Colour)
{
    // D2: alle Bereiche im Stil des Design-Systems – Fläche, Titelzeile eine Stufe heller, feine Linie, keine Ornamente
    using namespace Design;
    if (hw()) { HW::section (g, r, title, 30); return; }
    const auto rf = r.toFloat();
    g.setColour (C::surface);
    g.fillRoundedRectangle (rf, S::rPanel);
    juce::Path tb;
    tb.addRoundedRectangle (rf.getX(), rf.getY(), rf.getWidth(), 30.0f, S::rPanel, S::rPanel, true, true, false, false);
    g.setColour (C::raised);
    g.fillPath (tb);
    g.setColour (C::border);
    g.drawHorizontalLine (r.getY() + 30, rf.getX(), rf.getRight());
    g.drawRoundedRectangle (rf.reduced (0.5f), S::rPanel, 1.0f);
    g.setColour (C::text);
    g.setFont (T::titleFont());
    g.drawText (Design::upperDE (title), r.getX() + 12, r.getY() + 5, r.getWidth() - 24, 20, juce::Justification::centredLeft);
}

// Fraktal-Logo: 5 sich verzweigende Ranken (selbstähnlich, wie die Ornamente) um eine goldene Mitte
[[maybe_unused]] static void drawFractalLogo (juce::Graphics& g, juce::Point<float> c, float radius, juce::Colour col, float thickness)   // 26.12.: altes Zeichen (Code bleibt)
{
    juce::Path lines, dots;
    for (int arm = 0; arm < 5; ++arm)
    {
        const float a = juce::MathConstants<float>::twoPi * (float) arm / 5.0f - juce::MathConstants<float>::halfPi;
        fractal::curl (lines, dots, c + juce::Point<float> (std::cos (a), std::sin (a)) * radius * 0.16f, a, radius * 1.05f, 1.15f, 3);
    }
    g.setColour (col.withAlpha (0.22f));
    g.strokePath (lines, juce::PathStrokeType (thickness * 3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (col);
    g.strokePath (lines, juce::PathStrokeType (thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (fractal::gold);
    g.fillPath (dots);
    g.setColour (fractal::gold.withAlpha (0.35f));
    g.fillEllipse (c.x - radius * 0.24f, c.y - radius * 0.24f, radius * 0.48f, radius * 0.48f);
    g.setColour (fractal::gold);
    g.fillEllipse (c.x - radius * 0.12f, c.y - radius * 0.12f, radius * 0.24f, radius * 0.24f);
}

void FractalKeysEditor::paint (juce::Graphics& g)
{
    const float W = (float) getWidth(), H = (float) getHeight();

    // D2: ruhiger, flacher Hintergrund (keine Sonne, keine Mandalas – die Fraktal-Ansichten selbst bleiben die Signatur)
    g.fillAll (Design::C::bg);
    if (Design::hw())
    {
        Design::HW::metal (g, getLocalBounds().toFloat());
        if (Design::activeSkin().woodCheeks)   // 15.12.: Holz-Seitenteile (Aluminium & Holz)
        {
            Design::HW::wood (g, getLocalBounds().toFloat().removeFromLeft (18.0f));
            Design::HW::wood (g, getLocalBounds().toFloat().removeFromRight (18.0f));
        }
        Design::HW::bar (g, header.toFloat());
        // 26.12.: Skins mit Ornament – das Muster liegt als Bild hinter allem (einmal gezeichnet, dann nur noch kopiert)
        if (const int orn = Design::activeSkin().ornament; orn != 0)
        {
            if (ornamentImage.isNull() || ornamentImage.getWidth() != getWidth() || ornamentImage.getHeight() != getHeight() || ornamentKind != orn)
            {
                ornamentImage = juce::Image (juce::Image::ARGB, std::max (1, getWidth()), std::max (1, getHeight()), true);
                juce::Graphics og (ornamentImage);
                ornaments::background (og, getLocalBounds().toFloat(), orn, Design::C::accent, Design::C::mod);
                ornamentKind = orn;
            }
            g.drawImageAt (ornamentImage, 0, 0);
        }
    }
    else
    {
        // Kopfzeile: eine Fläche, feine Linie darunter
        g.setColour (Design::C::surface);
        g.fillRect (header);
        g.setColour (line);
        g.drawHorizontalLine (header.getBottom() - 1, 0.0f, W);
    }
    (void) H;

    // 26.12.: neues Zeichen für Fractaluc – Koch-Schneeflocke (Fraktal) mit der Saat des Lebens in der Mitte (src/Ornaments.h)
    ornaments::logo (g, { (float) header.getX() + 30.0f, (float) header.getY() + 31.0f }, 17.0f, Design::C::accent, Design::C::play);
    g.setColour (text);
    g.setFont (juce::Font (juce::FontOptions (20.0f, juce::Font::bold)).withExtraKerningFactor (0.03f));
    g.drawText ("FRACTALKEYS", header.getX() + 56, header.getY() + 11, 160, 26, juce::Justification::centredLeft);
    {
        g.setFont (juce::Font (juce::FontOptions (10.0f)));
        g.setColour (dim);
        g.drawText ("by", header.getX() + 57, header.getY() + 35, 16, 14, juce::Justification::centredLeft);
        g.setFont (juce::Font (juce::FontOptions (10.5f, juce::Font::bold)).withExtraKerningFactor (0.22f));
        g.setColour (Design::C::play);
        g.drawText ("FRACTALUC", header.getX() + 72, header.getY() + 35, 140, 14, juce::Justification::centredLeft);
    }
    // 17.12.: Versionsnummer + Mitschreib-Status (Klick = Ordner mit MIDI-Log.txt öffnen)
    {
        const auto& lg = proc.midiLog;
        const juce::String st = lg.writeFailed.load() ? U ("Log: FEHLER beim Schreiben") : U ("Log: ") + juce::String (lg.linesWritten.load()) + U (" Zeilen");
        g.setColour (Design::C::accent.withAlpha (0.85f));
        g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
        g.drawText (U ("Build ") + U (FK_BUILD_NO) + U (" · ") + U (FK_BUILD_DATE) + U ("  ·  ") + st,
                    header.getX() + 55, header.getY() + 50, 260, 13, juce::Justification::centredLeft);
    }

    // Seiten-Leiste
    {
        // D2: aktiver Reiter = Akzentlinie darunter (eine Farbe für alle Seiten)
        auto active = (xyzPage ? pageButtons[1] : view == 10 ? melodyPageBtn : view >= 7 ? dockTabs[view - 5] : (view == 0 && orbitPage) ? pageButtons[1] : pageButtons[page]).getBounds().toFloat();
        if (Design::hw())
        {
            g.setColour (Design::C::bg.darker (0.35f));   // 16.12.: Reiterleiste aus dem Skin statt fester Farbe
            g.fillRect (tabBar.toFloat().withTrimmedBottom (0));
        }
        g.setColour (Design::C::accent);
        g.fillRect (active.getX() + 4.0f, (float) tabBar.getBottom() - 2.0f, active.getWidth() - 8.0f, 2.0f);
        g.setColour (line.brighter (0.15f));
        g.drawHorizontalLine (tabBar.getBottom(), (float) tabBar.getX(), (float) tabBar.getRight());
    }
    if (! midiLeds.isEmpty())   // D3: MIDI-Anzeige – leuchtet, wenn Noten ankommen (IN) bzw. das Plugin Noten sendet (OUT)
    {
        auto lr = midiLeds.reduced (0, 5);
        g.setFont (Design::T::font (9.5f, true));
        for (int k = 0; k < 2; ++k)
        {
            auto row = k == 0 ? lr.removeFromTop (lr.getHeight() / 2) : lr;
            const bool on = (k == 0 ? ledInHold : ledOutHold) > 0;
            const auto c = row.removeFromLeft (12).toFloat().getCentre();
            if (Design::hw()) Design::HW::led (g, c, 3.2f, on);
            else { g.setColour (on ? Design::C::accent : Design::C::track); g.fillEllipse (c.x - 3, c.y - 3, 6, 6); }
            g.setColour (on ? Design::C::text : Design::C::textMute);
            g.drawText (k == 0 ? "IN" : "OUT", row, juce::Justification::centredLeft);
        }
    }
    if (! panelChords.isEmpty()) drawPanel (g, panelChords, "AKKORDE", green);
    if (! panelArp.isEmpty())    drawPanel (g, panelArp, U ("ARP  ·  Richtung, Tempo, Länge"), cyan);
    if (! panelPattern.isEmpty()) drawPanel (g, panelPattern, "PATTERN LIVE  (Taste halten)", magenta);
    if (! panelPattern.isEmpty() && miniKeys != nullptr && miniKeys->isVisible())
    {
        g.setColour (Design::C::textMute.brighter (0.2f)); g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
        g.drawText (U ("SPIELT GERADE  ·  LIVE-MEMORY"), genKeysLabel, juce::Justification::centredLeft);
    }
    const bool genView = (page == 0);
    if (page == 6)
    {
        drawPanel (g, genPanels[0], U ("GENERATOR-ZENTRALE  ·  Master, Variationen A/B, Export"), juce::Colour (0xff4fe3c1));
        if (genDetail < 0)
        {
            drawPanel (g, genPanels[1], U ("13 GENERATOREN  ·  ON wählen, Taste halten – jeder geht seine eigene Reise"), juce::Colour (0xff4fe3c1));
            auto info = genPanels[2].toFloat();
            g.setColour (Design::C::surface);
            g.fillRoundedRectangle (info, 8.0f);
            g.setColour (Design::C::borderStrong);
            g.drawRoundedRectangle (info, 8.0f, 1.0f);
            g.setColour (text);
            g.setFont (juce::FontOptions (12.0f));
            g.drawFittedText (U ("So funktioniert's\n"
                                 "1. MASTER an, bei einem oder mehreren Generatoren ON.\n"
                                 "2. Taste halten = Grundton. Jeder Durchlauf (4 Takte) ist ein Abschnitt der Reise:\n"
                                 "   A Motiv · A' Variation · B neuer Bereich · B' · A'' Rückkehr · C Entwicklung · C' · A Ursprung.\n"
                                 "Chaos = wie stark sich die Musik verändert.  Intelligenz = wie musikalisch zusammenhängend.\n"
                                 "Evolution = wie weit die Reise geht (wenig = bleibt beim Motiv).\n"
                                 "▶ startet die Reise neu, ■ pausiert, ↺ zurück zum Motiv. Der ARP ist hier nicht nötig."),
                              info.reduced (12.0f, 8.0f).toNearestInt(), juce::Justification::topLeft, 10);
        }
        else
        {
            const auto s = proc.generatorSlot (genDetail);
            const int pass = proc.genPassOf (genDetail);
            drawPanel (g, genPanels[1], U (psy::gen::typeNames()[(size_t) s.type]) + U ("  ·  DETAIL  ·  Reise: ")
                       + U (psy::gen::sectionNames()[(size_t) psy::gen::sectionFor (pass, s.evolution, s.evoDiv)]) + "  (#" + juce::String (pass + 1) + ")",
                       juce::Colour (0xffffd23f));
        }
    }
    if (page == 5)
    {
        for (int i = 0; i < 4; ++i) drawPanel (g, lfoCards[i], "LFO " + juce::String (i + 1), juce::Colour (0xff5b8cff));
        drawPanel (g, matrixPanel, U ("MATRIX  ·  Quelle → Ziel → Stärke   (Serum: Ziel MIDI CC + MIDI Learn)"), juce::Colour (0xff5b8cff));
    }
    else if (page == 4)
    {
        drawPanel (g, panelGen, U ("STIMMEN  ·  5 Stimmen, die aufeinander hören und sich selbst entwickeln"), juce::Colour (0xffff8a5c));
        const char* vt[] = { "STEUERUNG", "", "DICHTE & RAUM  ·  HARMONIE", "EVOLUTION  ·  GEDÄCHTNIS  ·  VERFAHREN", "AKTIVITÄT  ·  RHYTHMUS & AUSDRUCK" };
        if (! voicePanels[0].isEmpty()) drawPanel (g, voicePanels[0], U (vt[juce::jlimit (0, 4, voiceUi)]), juce::Colour (0xffff8a5c));
    }
    else if (page == 3)
    {
        drawPanel (g, dlgPanels[0], "DIALOG", green);
        drawPanel (g, dlgPanels[1], U ("INTELLIGENZ  ·  ENTWICKLUNG  ·  WEGE"), green);
        drawPanel (g, panelGen, U ("DIALOG"), green);
    }
    else if (page == 2)
    {
        const char* t[] = { "GLOBAL", "PATTERN", "TRANSPOSE", "PLAYBACK", "RETRIGGER" };
        for (int i = 0; i < 5; ++i) if (! arpPanels[i].isEmpty()) drawPanel (g, arpPanels[i], t[i], magenta);
        drawPanel (g, panelGen, U ("ARP  ·  STEPS"), magenta);
    }
    else
    {
        drawPanel (g, panelGen, genView ? U ("GENERATOR  ·  Kategorie:") : U ("KOSMOS  ·  Strukturen, die sich selbst spielen"), genView ? gold : cyan);
        if (page == 1 && ! kzLeftCol.isEmpty())   // D3: KOSMOS – linke Spalte als eigener Bereich, Akkord-Ebene mit Trenner
        {
            const auto lc = kzLeftCol.toFloat();
            if (Design::hw()) Design::HW::inset (g, lc, 4.0f, juce::Colours::black.withAlpha (0.18f));
            else { g.setColour (Design::C::bg.withAlpha (0.35f)); g.fillRoundedRectangle (lc, 4.0f); g.setColour (Design::C::track); g.drawRoundedRectangle (lc.reduced (0.5f), 4.0f, 1.0f); }
            if (! kzLayerRect.isEmpty())
            {
                const int y = kzLayerRect.getY() + 4;
                g.setColour (juce::Colours::black.withAlpha (0.5f));
                g.drawHorizontalLine (y, lc.getX() + 6.0f, lc.getRight() - 6.0f);
                g.setColour (juce::Colours::white.withAlpha (0.05f));
                g.drawHorizontalLine (y + 1, lc.getX() + 6.0f, lc.getRight() - 6.0f);
            }
        }
        if (genView && ! genLowerTitle.isEmpty())   // D3: Unterbereich RHYTHMUS & TÖNE – gravierte Trennlinie mit Titel
        {
            const auto t = genLowerTitle.withX (panelGen.getX() + 1).withWidth (panelGen.getWidth() - 2);
            const int y = t.getY() + 1;
            g.setColour (juce::Colours::black.withAlpha (0.5f));
            g.drawHorizontalLine (y, (float) t.getX(), (float) t.getRight());
            g.setColour (juce::Colours::white.withAlpha (0.05f));
            g.drawHorizontalLine (y + 1, (float) t.getX(), (float) t.getRight());
            g.setColour (Design::C::textDim);
            g.setFont (Design::T::font (10.5f, true).withExtraKerningFactor (0.18f));
            g.drawText (juce::String::fromUTF8 ("RHYTHMUS & TÖNE"), t.withTrimmedLeft (11).withTrimmedTop (3), juce::Justification::centredLeft);
        }
        if (page == 1 && ! kzInfo.isEmpty())
        {
            const int mu = proc.param ("arpMuster");
            const char* t = mu == (int) psy::Muster::KosmosReise ? "KOSMOS-REISE\nAlle Muster wandern endlos durch Kapitel: Stern, Torus, Helix, Coltrane, Messiaen. Jedes Kapitel hat eigene Richtung, Figur und Rhythmus. Der Bogen baut Spannung auf und ab.\n\nUnten: Kapitel-Länge, Bogen, NEUE REISE."
                          : mu == (int) psy::Muster::Klassisch ? "KLASSISCH\nSpielt deine gehaltenen Töne. Eine Taste = Terzen deiner Skala.\n\nUnten: Richtung, Figur, Rhythmus und Varianten."
                          : "Unten im KOSMOS-SPIELER: Richtung, Figur, Rhythmus, Tempo, Chaos – und Varianten, damit sich das Muster über die Zeit verändert.";
            juce::String txt = U (t);
            if (mu == (int) psy::Muster::Geometrie)
            {
                const int f = juce::jlimit (0, psy::geo::NumForms - 1, proc.param ("geoForm"));
                txt = U (psy::geo::formNames()[(size_t) f]).toUpperCase() + "\n" + U (psy::geo::formInfo()[(size_t) f])
                    + U ("\n\nRotation, Ausdehnen, Verzerren, Symmetrie und Komplexität verändern die Form – Evolution lässt sie sich mit jedem Durchlauf weiterbewegen.");
            }
            g.setColour (dim);
            g.setFont (juce::FontOptions (11.5f));
            g.drawFittedText (txt, kzInfo.reduced (2, 0), juce::Justification::topLeft, 14);
        }
        if (! kzPanel.isEmpty())
        {
            drawPanel (g, kzPanel, proc.flag ("arpOn") ? U ("KOSMOS-SPIELER  ·  ARP ist an – der Arp spielt das Muster (ARP aus = Spieler)")
                                                     : U ("KOSMOS-SPIELER  ·  eine Taste genügt"), cyan);
        }
    }

    g.setColour (dim);
    g.setFont (juce::FontOptions (11.5f));
    if (genView && ! noteInfo.isVisible())
    g.drawText (U ("Klick: Note · Rahmen/Taste links: Auswahl · Rand ziehen: Länge (über die nächste = Glide) · ⌥ kopieren · Entf löschen · R: Roll · Cmd+Z: Undo"),
                stepView.getX(), stepView.getBottom() + 2, stepView.getWidth() - 380, 16, juce::Justification::centredLeft);

    if (dropHighlight)
    {
        g.setColour (cyan.withAlpha (0.12f));
        g.fillRect (getLocalBounds());
        g.setColour (cyan);
        g.drawRect (getLocalBounds(), 3);
        g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
        g.drawText (U ("MIDI-Datei loslassen zum Laden"), getLocalBounds(), juce::Justification::centred);
    }
}

void FractalKeysEditor::resized()
{
    genLowerTitle = {};
    if (libBrowser != nullptr) { libBrowser->setBounds (getLocalBounds()); libBrowser->toFront (false); }
    if (jamPanel != nullptr) { jamPanel->setBounds (getLocalBounds()); jamPanel->toFront (false); }
    if (evolvePanel != nullptr) { evolvePanel->setBounds (getLocalBounds()); evolvePanel->toFront (false); }
    auto area = getLocalBounds();
    if (Design::activeSkin().woodCheeks) area.reduce (18, 0);   // Studio Walnut: Holz-Seitenteile frei lassen
    header = area.removeFromTop (106);

    // ---- Kopfzeile, Reihe 1: Tonart & globale Regler ----
    {
        auto h = header.reduced (10, 6);
        auto row1 = h.removeFromTop (58);
        row1.removeFromLeft (190);
        place ("root", row1.removeFromLeft (100).withTrimmedRight (8));
        place ("scale", row1.removeFromLeft (140).withTrimmedRight (8));   // Master-Regler: etwas schmaler
        place ("keymap", row1.removeFromLeft (114).withTrimmedRight (10));
        place ("noteLen", row1.removeFromLeft (60));
        place ("octShift", row1.removeFromLeft (54));
        place ("densAll", row1.removeFromLeft (54));   // Phase 11
        place ("inRoot", row1.removeFromLeft (110).withTrimmedLeft (6));

        place ("previewVol", row1.removeFromRight (52));
        showCtrl ("vel100", false); showCtrl ("preview", false);   // 15.12.: „Fest 100“ und „Vorhören“ entfernt (Velocity regelt der MIDI-Modifier)
        place ("masterVel", row1.removeFromRight (54));   // Master Velocity
        place ("masterVol", row1.removeFromRight (54));   // Master MIDI-Lautstärke (CC7)
        place ("channel", row1.removeFromRight (52));

        // ---- Reihe 2: Modus & Presets ----
        h.removeFromTop (4);
        auto row2 = h.removeFromTop (32);
        auto modes = row2.removeFromLeft (330);
        const int mw = modes.getWidth() / 3;
        for (int i = 0; i < 3; ++i) modeButtons[i].setBounds (modes.removeFromLeft (mw).reduced (2, 0));
        row2.removeFromLeft (16);
        presetPrev.setBounds (row2.removeFromLeft (28).reduced (0, 3));
        row2.removeFromLeft (2);
        presetBox.setBounds (row2.removeFromLeft (250).reduced (0, 3));
        row2.removeFromLeft (2);
        presetNext.setBounds (row2.removeFromLeft (28).reduced (0, 3));
        row2.removeFromLeft (6);
        importButton.setBounds (row2.removeFromLeft (110).reduced (0, 2));
        row2.removeFromLeft (4);
        savePresetButton.setBounds (row2.removeFromLeft (130).reduced (0, 2));
        row2.removeFromLeft (6);
        instrumentBtn.setBounds (row2.removeFromLeft (190).reduced (0, 2));
        row2.removeFromLeft (8);
        infoLabel.setBounds (row2);
    }

    area.reduce (10, 6);

    // ---- Seiten-Leiste (wie in Serum) ----
    tabBar = area.removeFromTop (34);
    {
        auto t = tabBar.reduced (0, 3);
        // Seiten: GENERATOR | KOSMOS | DIALOG | STIMMEN  (ARP, LFO und AKKORDE sind unten in der Leiste)
        // 14.12.: KOSMOS und DIALOG ausgeblendet – oben nur noch GENERATOR | STIMMEN | MELODIE
        // 17.12.: GENERATOR | GEOMETRIE | STIMMEN
        // 18.12.: GENERATOR | STIMMEN – Seite GEOMETRIE ausgeblendet (der Kreis sitzt im LEAD-Generator)
        const int order[] = { 0, 4, 1 };   // 24.12.: + XYZ-PAD (Platz 1)
        const int pw[] = { 100, 88, 84 };
        for (int i = 0; i < 3; ++i) { pageButtons[order[i]].setBounds (t.removeFromLeft (pw[i])); pageButtons[order[i]].setVisible (true); t.removeFromLeft (6); }
        melodyPageBtn.setVisible (false);   // 15.12.: Seite MELODIE ausgeblendet (Code bleibt)
        for (int i : { 2, 3, 5, 6 }) pageButtons[i].setVisible (false);
        panicButton.setBounds (t.removeFromRight (76));
        t.removeFromRight (6);
        initButton.setBounds (t.removeFromRight (52));
        t.removeFromRight (6);
        relButton.setBounds (t.removeFromRight (116));   // D3: ZUSAMMENSPIEL in der Kopfzeile (auf allen Seiten)
        relButton.setVisible (true);
        t.removeFromRight (4);
        midiLeds = t.removeFromRight (40);
        for (int i = 0; i < 7; ++i) pageButtons[i].setToggleState (i == view, juce::dontSendNotification);
        if (view == 0) { pageButtons[0].setToggleState (! orbitPage, juce::dontSendNotification); pageButtons[1].setToggleState (orbitPage, juce::dontSendNotification); }
        if (xyzPage) { for (int i = 0; i < 7; ++i) pageButtons[i].setToggleState (i == 1, juce::dontSendNotification); }
        else pageButtons[1].setToggleState (false, juce::dontSendNotification);
        // rechts neben den Seiten: AKKORDE · MATRIX · EINSTELLUNGEN
        t.removeFromLeft (12);
        const int topOrder[] = { 2, 3, 4 };
        const int topW[] = { 90, 76, 124 };
        const char* topNames[] = { "AKKORDE", "MATRIX", "EINSTELLUNGEN" };
        for (int k = 0; k < 3; ++k)
        {
            const int i = topOrder[k];
            dockTabs[i].setBounds (t.removeFromLeft (topW[k]));
            t.removeFromLeft (6);
            dockTabs[i].setToggleState (view == i + 5, juce::dontSendNotification);
            dockTabs[i].setButtonText (U (topNames[k]));
        }
    }
    area.removeFromTop (6);

    // ---- Untere Leiste (immer da): ARP | LFO + die 4 LFO-Griffe zum Ziehen ----
    dockBar = area.removeFromBottom (30);
    area.removeFromBottom (6);
    {
        auto b = dockBar.reduced (4, 2);
        // Unten: ARP · LFO (MATRIX, AKKORDE, EINSTELLUNGEN sind oben neben den Seiten)
        const int order[] = { 0, 1 };
        const int tw[] = { 112, 80 };
        const char* names[] = { "ARP", "LFO" };
        for (int k = 0; k < 2; ++k)
        {
            const int i = order[k];
            auto r = b.removeFromLeft (tw[k]);
            dockTabs[i].setBounds (r);
            dockTabs[i].setToggleState (dock == i + 1, juce::dontSendNotification);
            dockTabs[i].setButtonText (juce::String (names[k]) + (dock == i + 1 ? U ("  ▾") : U ("  ▴")));
            if (i == 0)
            {
                arpTabPower.setBounds (r.removeFromRight (40).reduced (3, 4).translated (-2, 0));   // Apple-Schalter
                if (arpTabPower.getParentComponent() == nullptr) addAndMakeVisible (arpTabPower);
                arpTabPower.toFront (false);
            }
            b.removeFromLeft (6);
        }
        // JAM + LOOP-Schnelltaste (gilt für alle Seiten)
        jamBtn.setBounds (b.removeFromLeft (80));
        b.removeFromLeft (6);
        jamLoopQuick.setBounds (b.removeFromLeft (84).reduced (0, 2));
        b.removeFromLeft (6);
        auto hz = b.removeFromRight (4 * 88);
        for (int i = 0; i < 4; ++i)
        {
            lfoHandles[i].label = proc.lfoName (i);
            lfoHandles[i].setBounds (hz.removeFromLeft (88).reduced (3, 0));
            lfoHandles[i].selected = (dock == 2 && lfoSel == i);
        }
    }
    pageRect = fullDock() > 0 ? area : juce::Rectangle<int>();
    dockRect = {};
    if (dock > 0)
    {
        const int dh = dock == 1 ? (arpMore ? 548 : 502) : dock == 2 ? 346 : dock == 4 ? 360 : dock == 5 ? 250 : 532;
        dockRect = area.withTop (std::max (area.getY() + 40, area.getBottom() - dh));
    }
    layoutMain (area);
    layoutDock();
    // 17.12.: GEOMETRIE liegt über dem GENERATOR (die untere Leiste ARP/LFO bleibt frei)
    if (orbitView != nullptr)
    {
        const bool show = orbitPage && view == 0 && page == 0;
        orbitView->setVisible (show);
        if (show)
        {
            orbitView->setBounds (dock > 0 && ! dockRect.isEmpty() ? area.withBottom (dockRect.getY() - 6) : area);
            orbitView->toFront (false);
            for (juce::Component* ov : { (juce::Component*) libBrowser.get(), (juce::Component*) jamPanel.get(), (juce::Component*) evolvePanel.get() })
                if (ov != nullptr) ov->toFront (false);   // Fenster (Bibliothek, JAM, EVOLVE) bleiben oben
        }
    }
    // 24.12.: XYZ-PAD liegt über dem aktiven Modul (die untere Leiste ARP/LFO bleibt frei – so lassen sich LFOs auf die Pad-Regler ziehen)
    if (xyzView != nullptr)
    {
        xyzView->setVisible (xyzPage);
        if (xyzPage)
        {
            xyzView->setBounds (dock > 0 && ! dockRect.isEmpty() ? area.withBottom (dockRect.getY() - 6) : area);
            xyzView->toFront (false);
            for (juce::Component* ov : { (juce::Component*) libBrowser.get(), (juce::Component*) jamPanel.get(), (juce::Component*) evolvePanel.get() })
                if (ov != nullptr) ov->toFront (false);
        }
    }
}

void FractalKeysEditor::setDock (int d)
{
    if (d >= 3) { setPage (d + 4); return; }   // AKKORDE / MATRIX / EINSTELLUNGEN = eigene Seiten
    dock = (dock == d) ? 0 : juce::jlimit (0, 2, d);
    proc.apvts.state.setProperty ("dock", dock, nullptr);
    if (dock == 1) showInfo (U ("ARP: Power-Knopf am Reiter. Arpeggiert deine Tasten, Akkorde, die Akkordfolge oder das KOSMOS-Muster."));
    if (dock == 2) showInfo (U ("LFO: einen der 4 LFO-Griffe (unten rechts) mit der Maus auf einen beliebigen Regler ziehen = modulieren. Anklicken = LFO bearbeiten."));
    if (dock == 3) showInfo (U ("AKKORDE: Akkord-Art für deine Tasten, rechts eine Akkordfolge bauen (Kreis anklicken) und „Akkordfolge spielen“."));
    if (dock == 4) showInfo (U ("MATRIX: alle Modulationen. Stärke ziehen (Doppelklick = 0), Bypass, Ziel wählen, zum Regler oder LFO springen."));
    if (dock == 5) showInfo (U ("EINSTELLUNGEN: Tempo-Quelle, globale LFO- und Modulations-Werte, Fenstergröße, Standard & Werkseinstellungen."));
    resized();
    repaint();
}

void FractalKeysEditor::layoutDock()
{
    dockFront.clear();
    dockBg.setVisible (dock > 0);
    pageBg.setVisible (fullDock() > 0);
    pageFront.clear();
    arpPanels[0] = arpPanels[1] = arpPanels[2] = arpPanels[3] = arpPanels[4] = {};
    panelArpSeq = {};
    for (auto& r : lfoCards) r = {};
    matrixPanel = lfoListPanel = lfoKnobPanel = {};
    for (auto& r : setPanels) r = {};
    lfoGlobalRect = matrixGlobalRect = {};
    for (auto& lr : lfoRows) lr->setVisible (false);
    for (auto* c : std::initializer_list<juce::Component*> { &lfoPencil, &lfoMirror, &lfoInvert, &lfoReverse, &lfoRepeat, &lfoCopy, &lfoPaste, &lfoReset, &lfoPresets, &lfoTargets,
                                                             &matrixFilter, &matrixOnlyActive, &matrixAdd, &matrixView,
                                                             &setSyncAll, &setClearMods, &setSaveStd, &setLoadStd, &setFactory, &uiScaleBox, &tipsToggle, &skinBox,
                                                             &scalePads, &chordRandom, &chordMutate, &chordPrev, &chordNext, &chordFav, &chordFavMenu, &chordMoods, &chordLabel,
                                                             &chordFractal, &chordTransform, &chordVar[0], &chordVar[1], &chordVar[2], &chordVar[3],
                                                             &chordVariationBtn, &chordLibBtn, &chordLenNew, &chordLowTabs[0], &chordLowTabs[1], &chordLowTabs[2], &chordSmart, &voicingView, &chordExpertBtn })
        c->setVisible (false);
    for (auto* id : chordPlusIds()) showCtrl (id, false);
    showCtrl ("progMelody", false);
    for (auto* id : { "meInMode", "meOrigVel", "meGenVel", "meGenOct", "meSeed", "meIntel", "meProfile", "meStrength", "meCourage" }) showCtrl (id, false);
    for (auto& r : melPanels) r = {};
    if (stimmeView != nullptr) stimmeView->setVisible (false);
    melInterpretBtn.setVisible (false);
    if (ideasView != nullptr) ideasView->setVisible (false);
    melViewPlay.setVisible (false); melViewIdeas.setVisible (false); melViewChordMel.setVisible (false); melGoChords.setVisible (false);
    melAutoBtn.setVisible (false); melDiceBtn.setVisible (false); melAutoRect = {};
    melChordPanel = {};
    if (chordSimpleView != nullptr) chordSimpleView->setVisible (false);
    chordLowRect = {};
    for (auto& r : chordPanels) r = {};
    // ganze Seite (AKKORDE / MATRIX / EINSTELLUNGEN), darüber ggf. das aufgeklappte Werkzeug (ARP / LFO)
    layoutDockContent (fullDock(), pageRect, pageBg, pageFront);
    layoutDockContent (dock, dockRect, dockBg, dockFront);
    if (fullDock() > 0) { pageBg.toFront (false); for (auto* c : pageFront) c->toFront (false); }
    dockBg.toFront (false);
    for (auto* c : dockFront) c->toFront (false);
    repaint();
}

void FractalKeysEditor::layoutDockContent (int which, juce::Rectangle<int> rect, juce::Component& bg, std::vector<juce::Component*>& frontList)
{
    auto front = [&frontList] (juce::Component* c) { if (c != nullptr && c->isVisible()) frontList.push_back (c); };
    auto frontId = [this, &front] (const juce::String& id)
    {
        auto it = ctrls.find (id);
        if (it == ctrls.end()) return;
        front (it->second.comp.get());
        front (it->second.label.get());
    };
    if (which == 0) return;
    bg.setBounds (rect);
    auto area = rect.reduced (8, 6).withTrimmedTop (4);
    if (which == 1)
    {
        // ARP wie in Serum: GLOBAL | PATTERN | TRANSPOSE | PLAYBACK (+ RETRIGGER unter "MEHR")
        auto top = area.removeFromTop (arpMore ? 178 : 132);
        arpMoreButton.setBounds (top.getRight() - 96, top.getY() + 4, 92, 20);
        arpMoreButton.setButtonText (arpMore ? U ("WENIGER ▴") : U ("MEHR ▸"));
        const int w[] = { 220, arpMore ? 270 : 330, 200, 0, 160 };
        arpPanels[0] = top.removeFromLeft (w[0]); top.removeFromLeft (6);
        arpPanels[1] = top.removeFromLeft (w[1]); top.removeFromLeft (6);
        arpPanels[2] = top.removeFromLeft (w[2]); top.removeFromLeft (6);
        if (arpMore) { arpPanels[4] = top.removeFromRight (w[4]); top.removeFromRight (6); }
        arpPanels[3] = top;
        const bool hz = proc.flag ("arpHzMode");
        {
            auto r = arpPanels[0].reduced (12).withTrimmedTop (22);
            auto row = r.removeFromTop (26);
            arpBankNext.setBounds (row.removeFromRight (24));
            arpBankPrev.setBounds (row.removeFromRight (24));
            arpBankBox.setBounds (row.withTrimmedRight (3));
            r.removeFromTop (8);
            auto row2 = r.removeFromTop (28);
            arpPower.setBounds (row2.removeFromLeft (64).reduced (0, 1));
            row2.removeFromLeft (8);
            place ("latch", row2);
            if (arpMore) { r.removeFromTop (2); place ("arpLaunchQ", r.removeFromTop (46).withWidth (150)); }
        }
        {
            auto r = arpPanels[1].reduced (12).withTrimmedTop (22);
            auto row = arpMore ? r.removeFromTop (46) : r.withHeight (46).withWidth (r.getWidth() - 166);
            if (! arpMore) r.removeFromLeft (r.getWidth() - 166);
            arpShapeNext.setBounds (row.removeFromRight (24).withTrimmedTop (18));
            arpShapePrev.setBounds (row.removeFromRight (24).withTrimmedTop (18));
            place ("arpMode", row.withTrimmedRight (4));
            if (arpMore) r.removeFromTop (4);
            auto row2 = r.removeFromTop (84);
            place (hz ? "arpHz" : "arpRate", row2.removeFromLeft (80));
            place ("arpOct", row2.removeFromLeft (80));
            if (arpMore)
            {
                auto tg = row2.withTrimmedLeft (6);
                place ("arpHzMode", tg.removeFromTop (26));
                place ("arpTrip", tg.removeFromTop (26));
                place ("arpDot", tg.removeFromTop (26));
            }
        }
        {
            auto r = arpPanels[2].reduced (12).withTrimmedTop (22);
            if (arpMore) { place ("arpTrans", r.removeFromTop (46)); r.removeFromTop (4); }
            auto row = r.removeFromTop (arpMore ? 84 : 84);
            place ("arpShift", row.removeFromLeft (90));
            place ("arpRange", row.removeFromLeft (90));
        }
        {
            auto r = arpPanels[3].reduced (10).withTrimmedTop (22);
            if (arpMore) place ("arpThru", r.removeFromTop (24).withWidth (120));
            auto row = r.removeFromTop (84);
            if (arpMore)
            {
                const int kw = row.getWidth() / 4;
                for (auto* id : { "arpOffset", "arpRepeats", "arpGate", "arpChance" }) place (id, row.removeFromLeft (kw));
            }
            else
            {
                const int kw = std::min (96, row.getWidth() / 2);
                for (auto* id : { "arpGate", "arpChance" }) place (id, row.removeFromLeft (kw));
            }
        }
        if (arpMore)
        {
            auto r = arpPanels[4].reduced (12).withTrimmedTop (22);
            place ("arpRetrig", r.removeFromTop (46));
            place ("swing", r.removeFromTop (84).withWidth (80));
        }
        // sichtbar: Wichtiges immer, Profi-Regler nur mit MEHR
        static const char* basicIds[] = { "latch", "arpMode", "arpOct", "arpShift", "arpRange", "arpGate", "arpChance" };
        static const char* moreIds[]  = { "arpLaunchQ", "arpHzMode", "arpTrip", "arpDot", "arpTrans", "arpThru", "arpOffset", "arpRepeats", "arpRetrig" };
        if (arpMore) showCtrl ("swing", true);
        for (auto* id : basicIds) showCtrl (id, true);
        for (auto* id : moreIds) showCtrl (id, arpMore);
        showCtrl ("arpRate", ! hz);
        showCtrl ("arpHz", hz);
        showCtrl ("arpOn", false);
        showCtrl ("arpSteps", true);
    
        // Steps-Sequenzer darunter
        area.removeFromTop (6);
        panelArpSeq = area;
        auto a = panelArpSeq.reduced (12, 8).withTrimmedTop (22);
        stepsSwitch.setBounds (panelArpSeq.getX() + 150, panelArpSeq.getY() + 5, 118, 24);
        auto stepsCol = a.removeFromRight (84);
        a.removeFromRight (8);
        arpView.setBounds (a.withTrimmedBottom (16));
        place ("arpSteps", stepsCol.removeFromTop (84));
        arpView.setVisible (true);
        stepsSwitch.setVisible (true);
        arpMoreButton.setVisible (true);
        for (auto* c : std::initializer_list<juce::Component*> { &arpBankBox, &arpBankPrev, &arpBankNext, &arpShapePrev, &arpShapeNext, &arpPower })
            c->setVisible (true);
        for (auto* id : { "arpMode", "latch", "arpRate", "arpHz", "arpOct", "arpGate", "arpTrans", "arpThru", "arpRetrig", "arpLaunchQ", "arpTrip",
                          "arpDot", "arpHzMode", "arpShift", "arpRange", "arpChance", "arpRepeats", "arpOffset", "arpSteps", "swing" })
            if (juce::String (id) != "swing" || arpMore) frontId (id);
        for (auto* c : std::initializer_list<juce::Component*> { &arpBankBox, &arpBankPrev, &arpBankNext, &arpShapePrev, &arpShapeNext, &arpPower,
                                                                 &arpMoreButton, &stepsSwitch, &arpView })
            front (c);
    }
    else if (which == 2)
    {
        // Serum-Stil: links die 4 LFOs, Mitte die große Kurve, rechts alle Regler des gewählten LFO
        const int i = lfoSel;
        const juce::String p = "lfo" + juce::String (i + 1);
        lfoListPanel = area.removeFromLeft (190);
        area.removeFromLeft (8);
        lfoKnobPanel = area.removeFromRight (340);
        area.removeFromRight (8);
        lfoCards[i] = area;
        {
            auto r = lfoListPanel.reduced (8).withTrimmedTop (20);
            for (int k = 0; k < 4; ++k)
            {
                lfoRows[(size_t) k]->setBounds (r.removeFromTop (38));
                r.removeFromTop (4);
                lfoRows[(size_t) k]->selected = (k == i);
                lfoRows[(size_t) k]->refresh();
                lfoRows[(size_t) k]->setVisible (true);
                front (lfoRows[(size_t) k].get());
            }
            r.removeFromTop (4);
            auto b1 = r.removeFromTop (26);
            lfoCopy.setBounds (b1.removeFromLeft (b1.getWidth() / 2).reduced (1, 0));
            lfoPaste.setBounds (b1.reduced (1, 0));
            r.removeFromTop (4);
            auto b2 = r.removeFromTop (26);
            lfoReset.setBounds (b2.removeFromLeft (b2.getWidth() / 2).reduced (1, 0));
            lfoPresets.setBounds (b2.reduced (1, 0));
            // Phase 3: LFO global (früher in EINSTELLUNGEN)
            lfoGlobalRect = r.removeFromBottom (std::min (r.getHeight(), 84 + 30 + 20));
            auto g = lfoGlobalRect.withTrimmedTop (18);
            setSyncAll.setBounds (g.removeFromBottom (26).reduced (1, 0));
            g.removeFromBottom (4);
            place ("lfoRateAll", g.removeFromLeft (g.getWidth() / 2));
            place ("lfoSpread", g);
            for (auto* id : { "lfoRateAll", "lfoSpread" }) { showCtrl (id, true); frontId (id); }
            setSyncAll.setVisible (true);
            front (&setSyncAll);
        }
        {
            auto r = lfoCards[i].reduced (10, 8).withTrimmedTop (18);
            auto top = r.removeFromTop (44);
            place (p + "Shape", top.removeFromLeft (190));
            top.removeFromLeft (8);
            place (p + "Retrig", top.removeFromLeft (170));
            top.removeFromLeft (10);
            place (p + "HzMode", top.removeFromLeft (56).withTrimmedTop (18));
            place (p + "Uni", top.removeFromLeft (100).withTrimmedTop (18));
            r.removeFromTop (4);
            lfoTargets.setBounds (r.removeFromBottom (16));
            auto tools = r.removeFromBottom (26);
            r.removeFromBottom (4);
            const int tw = tools.getWidth() / 5;
            for (auto* b : { &lfoPencil, &lfoMirror, &lfoInvert, &lfoReverse, &lfoRepeat }) b->setBounds (tools.removeFromLeft (tw).reduced (2, 0));
            lfoScopes[(size_t) i]->setBounds (r);
            lfoScopes[(size_t) i]->setVisible (true);
            front (lfoScopes[(size_t) i].get());
            // Ziele dieses LFO
            juce::StringArray t;
            for (int j = 0; j < psy::lfo::numSlots; ++j)
                if (proc.param (("m" + juce::String (j + 1) + "Src").toRawUTF8()) == i + 1)
                {
                    const int tg = proc.param (("m" + juce::String (j + 1) + "Tgt").toRawUTF8());
                    const float am = proc.value (("m" + juce::String (j + 1) + "Amt").toRawUTF8());
                    const bool bi = proc.slotIsBipolar (j);
                    t.add ((tg == 6 ? proc.modParamName (j) : U (psy::lfo::targetNames()[(size_t) juce::jlimit (0, 5, tg)]))
                           + U (" ") + (bi ? U ("±") : (am >= 0 ? U ("+") : U ("−"))) + juce::String (juce::roundToInt (std::abs (am) * 100.0f)) + U ("% ")
                           + (bi ? U ("BI") : U ("UNI")) + (proc.flag (("m" + juce::String (j + 1) + "Byp").toRawUTF8()) ? U (" (aus)") : juce::String()));
                }
            lfoTargets.setText (t.isEmpty() ? U ("Ziele: noch keine – Griff „") + proc.lfoName (i) + U ("“ unten rechts auf einen Regler ziehen")
                                             : U ("Ziele (") + juce::String (t.size()) + U ("): ") + t.joinIntoString ("  ·  ") + U ("   ·  Shift+Alt+Klick am Regler = BI/UNI"),
                                juce::dontSendNotification);
        }
        {
            auto r = lfoKnobPanel.reduced (8).withTrimmedTop (18);
            const bool hz = proc.lfoSettings (i).hz;
            const int kw = r.getWidth() / 4;
            const juce::String rows[3][4] = { { hz ? p + "Hz" : p + "Sync", p + "Depth", p + "Offset", p + "Phase" },
                                              { p + "Width", p + "Smooth", p + "Delay", p + "Rise" },
                                              { p + "Fall", p + "Rand", p + "Quant", "" } };
            const int rh = std::min (92, r.getHeight() / 3);
            for (auto& row : rows)
            {
                auto rr = r.removeFromTop (rh);
                for (auto& id : row)
                {
                    auto cell = rr.removeFromLeft (kw).reduced (3, 0).withTrimmedBottom (8);   // D3: Luft zwischen Wert und nächster Beschriftung
                    if (id.isEmpty()) continue;
                    place (id, cell);
                    showCtrl (id, true);
                    frontId (id);
                }
            }
            showCtrl (hz ? p + "Sync" : p + "Hz", false);
        }
        for (auto* suf : { "Shape", "Retrig", "HzMode", "Uni" }) { showCtrl (p + suf, true); frontId (p + suf); }
        for (auto* c : std::initializer_list<juce::Component*> { &lfoPencil, &lfoMirror, &lfoInvert, &lfoReverse, &lfoRepeat, &lfoCopy, &lfoPaste, &lfoReset, &lfoPresets, &lfoTargets })
        { c->setVisible (true); front (c); }
        lfoPencil.setToggleState (lfoScopes[(size_t) i]->pencil, juce::dontSendNotification);
    }
    else if (which == 4)
    {
        matrixPanel = area;
        auto r = matrixPanel.reduced (10, 8).withTrimmedTop (20);
        auto top = r.removeFromTop (28);
        matrixFilter.setBounds (top.removeFromLeft (280));
        top.removeFromLeft (10);
        matrixOnlyActive.setBounds (top.removeFromLeft (110));
        matrixAdd.setBounds (top.removeFromRight (150).reduced (0, 1));
        r.removeFromTop (4);
        // Phase 3: Modulation global (früher in EINSTELLUNGEN) unten in der Matrix
        matrixGlobalRect = r.removeFromBottom (90);
        {
            auto g = matrixGlobalRect.withTrimmedTop (6);
            g.removeFromLeft (150);   // Platz für die Beschriftung
            place ("modDepthAll", g.removeFromLeft (90));
            place ("modSlew", g.removeFromLeft (90));
            g.removeFromLeft (16);
            setClearMods.setBounds (g.removeFromLeft (230).withSizeKeepingCentre (230, 28));
            for (auto* id : { "modDepthAll", "modSlew" }) { showCtrl (id, true); frontId (id); }
            setClearMods.setVisible (true);
            front (&setClearMods);
        }
        r.removeFromBottom (6);
        // Spaltenköpfe
        r.removeFromTop (14);
        matrixView.setBounds (r);
        for (auto* c : std::initializer_list<juce::Component*> { &matrixFilter, &matrixOnlyActive, &matrixAdd, &matrixView }) { c->setVisible (true); front (c); }
        layoutMatrixRows();
    }
    else if (which == 5)
    {
        // Musterseite im Design-System: Bereiche so hoch wie ihr Inhalt, oben ausgerichtet, 4er-Raster
        using namespace Design;
        area.reduce (S::lg, S::lg);
        const int gap = S::md;
        const int pw = (area.getWidth() - 2 * gap) / 3;
        const int knobBlock = S::labelH + S::knob + S::valueH;          // Name + Regler + Wert
        const int ph = S::titleH + S::controlH + S::md + knobBlock + S::sm + S::controlH + S::sm + 44 + S::md;
        // Phase 3: „LFO global“ ist jetzt auf der LFO-Seite, „Modulation global“ in der MATRIX
        for (int k = 0; k < 5; ++k) { setPanels[k] = {}; setHints[k] = {}; }
        for (int k : { 0, 3, 4 }) { setPanels[k] = area.removeFromLeft (pw).withHeight (ph); area.removeFromLeft (gap); }
        auto knobAt = [&] (const char* id, juce::Rectangle<int> r) { place (id, r.withSizeKeepingCentre (std::min (r.getWidth(), 96), knobBlock)); };
        {
            auto r = panelContent (setPanels[0]);
            place ("hostSync", r.removeFromTop (S::controlH));
            r.removeFromTop (S::md);
            knobAt ("freeBpm", r.removeFromTop (knobBlock));
            r.removeFromTop (S::sm);
            place ("arpStable", r.removeFromTop (S::controlH));   // Phase 11
            r.removeFromTop (S::sm);
            setHints[0] = r;
        }
        {
            auto r = panelContent (setPanels[3]);
            setHints[3] = r.removeFromTop (S::labelH);
            uiScaleBox.setBounds (r.removeFromTop (S::controlH));
            r.removeFromTop (S::md);
            tipsToggle.setBounds (r.removeFromTop (S::controlH));
            r.removeFromTop (S::md);
            skinHint = r.removeFromTop (S::labelH);
            skinBox.setBounds (r.removeFromTop (S::controlH));
        }
        {
            auto r = panelContent (setPanels[4]);
            setSaveStd.setBounds (r.removeFromTop (S::controlH)); r.removeFromTop (S::sm);
            setLoadStd.setBounds (r.removeFromTop (S::controlH)); r.removeFromTop (S::sm);
            setFactory.setBounds (r.removeFromTop (S::controlH)); r.removeFromTop (S::md);
            setHints[4] = r;
        }
        for (auto* id : { "hostSync", "freeBpm", "arpStable" }) { showCtrl (id, true); frontId (id); }
        for (auto* c : std::initializer_list<juce::Component*> { &setSaveStd, &setLoadStd, &setFactory, &uiScaleBox, &tipsToggle, &skinBox }) { c->setVisible (true); front (c); }
    }
    else if (which == 6)
    {
        // MELODIE: Umschalter SPIELEN | IDEEN, darunter Eingabe · Kombination/Ausgabe · Export · Live (bzw. die Ideen)
        {
            auto sw = area.removeFromTop (28);
            melViewPlay.setBounds (sw.removeFromLeft (130));
            sw.removeFromLeft (6);
            melViewChordMel.setBounds (sw.removeFromLeft (150));
            melViewPlay.setToggleState (! melShowIdeas && ! melShowChordMel, juce::dontSendNotification);
            melViewIdeas.setToggleState (melShowIdeas && ! melShowChordMel, juce::dontSendNotification);
            melViewChordMel.setToggleState (melShowChordMel, juce::dontSendNotification);
            for (auto* b : { &melViewPlay, &melViewChordMel }) { b->setVisible (true); front (b); }
            melViewIdeas.setVisible (false);   // 14.12.: IDEEN ausgeblendet
            area.removeFromTop (6);
        }
        if (melShowChordMel)
        {
            // MELODIE AUS AKKORDEN (unverändert, nur umgezogen): Raster, über/statt, Töne, Richtung, Notenlänge + Dichte, Sprünge, Rhythmik, Gate
            for (auto& mp : melPanels) mp = {};
            if (stimmeView != nullptr) stimmeView->setVisible (false);
            for (auto* id : { "meInMode", "meIntel", "meProfile", "meStrength", "meCourage", "meOrigVel", "meGenVel", "meGenOct", "meSeed" }) showCtrl (id, false);
            dragBox.setVisible (false); saveButton.setVisible (false); melInterpretBtn.setVisible (false);
            melChordPanel = area.withHeight (std::min (area.getHeight(), 250));
            auto lr = melChordPanel.reduced (12).withTrimmedTop (26);
            auto top = lr.removeFromTop (46);
            const int cw = top.getWidth() / 5;
            place ("progMelody", top.removeFromLeft (cw).withTrimmedRight (6));
            place ("progMelMode", top.removeFromLeft (cw).withTrimmedRight (6));
            place ("progMelTones", top.removeFromLeft (cw).withTrimmedRight (6));
            place ("progMelDir", top.removeFromLeft (cw).withTrimmedRight (6));
            place ("progMelLen", top.withTrimmedRight (2));
            lr.removeFromTop (6);
            auto knobs = lr.removeFromTop (std::min (84, lr.getHeight()));
            for (auto* id : { "progMelDens", "progMelJump", "progMelRhy", "progMelGate" }) place (id, knobs.removeFromLeft (80));
            knobs.removeFromLeft (20);
            melGoChords.setBounds (knobs.removeFromLeft (260).withSizeKeepingCentre (260, 30));
            melGoChords.setVisible (true);
            front (&melGoChords);
            for (auto* id : { "progMelody", "progMelMode", "progMelTones", "progMelDir", "progMelLen", "progMelDens", "progMelJump", "progMelRhy", "progMelGate" })
            { showCtrl (id, true); frontId (id); }
            return;
        }
        if (! melShowIdeas)
        {
            // AUTO-MELODIE (11.12.): Taste halten = FractalKeys spielt selbst eine Melodie (passend zu Tonart und Akkordfolge)
            auto strip = area.removeFromTop (40);
            melAutoRect = strip;
            auto sr = strip.reduced (10, 6);
            melAutoBtn.setBounds (sr.removeFromLeft (300)); sr.removeFromLeft (8);
            melDiceBtn.setBounds (sr.removeFromLeft (170));
            melAutoHint = sr.withTrimmedLeft (12);
            melAutoBtn.setToggleState (proc.flag ("ideaPlay"), juce::dontSendNotification);
            for (auto* b : { &melAutoBtn, &melDiceBtn }) { b->setVisible (true); front (b); }
            area.removeFromTop (6);
        }
        if (melShowIdeas)
        {
            for (auto& mp : melPanels) mp = {};
            ideasView->setBounds (area);
            ideasView->setVisible (true);
            front (ideasView.get());
            if (stimmeView != nullptr) stimmeView->setVisible (false);
            for (auto* id : { "meInMode", "meIntel", "meProfile", "meStrength", "meCourage", "meOrigVel", "meGenVel", "meGenOct", "meSeed" }) showCtrl (id, false);
            dragBox.setVisible (false); saveButton.setVisible (false); melInterpretBtn.setVisible (false);
            return;
        }
        auto top = area.removeFromTop (196);
        melPanels[0] = top.removeFromLeft (360); top.removeFromLeft (6);
        melPanels[1] = top.removeFromLeft (440); top.removeFromLeft (6);
        melPanels[2] = top;
        area.removeFromTop (6);
        melPanels[3] = area.removeFromLeft (560);
        area.removeFromLeft (6);
        melPanels[4] = area;
        if (stimmeView != nullptr)
        {
            stimmeView->setBounds (melPanels[4].reduced (12).withTrimmedTop (26));
            stimmeView->setVisible (true);
            front (stimmeView.get());
        }
        {
            auto r = melPanels[0].reduced (12).withTrimmedTop (22);
            auto top = r.removeFromTop (46);
            place ("meInMode", top.removeFromLeft (230));
            showCtrl ("meInMode", true);
            frontId ("meInMode");
            top.removeFromLeft (8);
            place ("meIntel", top.withTrimmedTop (18));   // Phase B: intelligente Engine an/aus
            showCtrl ("meIntel", true);
            frontId ("meIntel");
            r.removeFromTop (4);
            auto row = r.removeFromTop (84);
            const bool intel = proc.flag ("meIntel");
            place ("meProfile", row.removeFromLeft (128).withHeight (46));
            row.removeFromLeft (8);
            place ("meStrength", row.removeFromLeft (96));
            place ("meCourage", row.removeFromLeft (96));
            for (auto* id : { "meProfile", "meStrength", "meCourage" }) { showCtrl (id, intel); frontId (id); }
        }
        {
            auto r = melPanels[1].reduced (12).withTrimmedTop (22);
            auto row = r.removeFromTop (84);
            for (auto* id : { "meOrigVel", "meGenVel", "meGenOct", "meSeed" })
            {
                place (id, row.removeFromLeft (100));
                showCtrl (id, true);
                frontId (id);
            }
        }
        {
            auto r = melPanels[2].reduced (12).withTrimmedTop (22);
            dragBox.setBounds (r.removeFromTop (76));
            r.removeFromTop (6);
            saveButton.setBounds (r.removeFromTop (28));
            r.removeFromTop (6);
            melInterpretBtn.setBounds (r.removeFromTop (28));
            dragBox.setVisible (true);
            saveButton.setVisible (true);
            melInterpretBtn.setVisible (true);
            front (&dragBox);
            front (&saveButton);
            front (&melInterpretBtn);
        }
    }
    else
    {
        // AKKORDE: links Tasten-Akkord + Wiedergabe, Mitte die Akkordfolge (RANDOM, Pads, Folge, Regler), rechts der Quintenkreis
        // unten: KREATIV (Spannung, Evolution, Chaos, Voicing, Melodie, Fraktal, Transformieren, Varianten A–D)
        chordPanels[3] = {};
        voicingPanel = {};
        if (! chordExpert)
        {
            // einfache Ansicht: alles in einer Komponente, die Experten-Bedienelemente bleiben ausgeblendet
            for (auto& r : chordPanels) r = {};
            panelChords = {};
            chordLowRect = {};
            dragBox.setVisible (false);   // die einfache Ansicht hat ihr eigenes Ziehfeld
            chordSimpleView->setBounds (area);
            chordSimpleView->setVisible (true);
            front (chordSimpleView.get());
            return;
        }
        juce::Rectangle<int> leftFull;
        if (chordExpert)
        {
        // D3: linke Spalte über die ganze Höhe – unten der Bereich VOICING (Kosmos mit seinen Reglern in einem Bereich)
        leftFull = area.removeFromLeft (230);
        area.removeFromLeft (8);
        chordPanels[3] = area.removeFromBottom (104);
        area.removeFromBottom (8);
        {
            auto r = chordPanels[3].reduced (12, 6).withTrimmedTop (16);
            for (auto* id : { "progTension", "progEvolve", "progChaos" }) { place (id, r.removeFromLeft (76)); showCtrl (id, true); frontId (id); }
            r.removeFromLeft (8);
            auto col2 = r.removeFromLeft (170);
            place ("progJourney", col2.withHeight (46).withY (col2.getY() + 16));
            for (auto* id : { "progJourney" }) { showCtrl (id, true); frontId (id); }
            r.removeFromLeft (12);
            auto bcol = r.removeFromLeft (150);
            chordFractal.setBounds (bcol.removeFromTop (bcol.getHeight() / 2).reduced (0, 4));
            chordTransform.setBounds (bcol.reduced (0, 4));
            r.removeFromLeft (14);
            auto vr = r.removeFromLeft (4 * 40).withSizeKeepingCentre (4 * 40, 34).translated (0, 8);
            const auto current = proc.progressionString();
            for (int i = 0; i < 4; ++i)
            {
                chordVar[i].setBounds (vr.removeFromLeft (40).reduced (2, 0));
                const auto stored = proc.apvts.state.getProperty ("progVar" + juce::String (i)).toString();
                chordVar[i].setToggleState (stored.isNotEmpty() && stored == current, juce::dontSendNotification);
                chordVar[i].setColour (juce::TextButton::buttonColourId, stored.isNotEmpty() ? juce::Colour (0xff2b4a37) : Design::C::raised);
            }
            for (auto* c : std::initializer_list<juce::Component*> { &chordFractal, &chordTransform, &chordVar[0], &chordVar[1], &chordVar[2], &chordVar[3] })
            { c->setVisible (true); front (c); }
        }
        }   // Ende Experte: KREATIV
        auto left = chordExpert ? leftFull : area.removeFromLeft (230);
        if (! chordExpert) area.removeFromLeft (8);
        auto right = area.removeFromRight (std::min (270, area.getHeight()));
        area.removeFromRight (8);
        panelChords = {};
        if (chordExpert) { panelChords = left.removeFromTop (196); left.removeFromTop (8); }   // Easy: Tasten-Akkord ausgeblendet
        if (chordExpert)
        {
            voicingPanel = left.removeFromBottom (std::max (200, left.getHeight() - 190));
            left.removeFromBottom (8);
            auto r = voicingPanel.reduced (12, 8).withTrimmedTop (18);
            auto top = r.removeFromTop (72);
            const bool smart = proc.param ("progVoicing") == psy::chordplus::VSmart;
            for (auto* id : { "progVColor", "progVWidth", "progVSmooth" }) showCtrl (id, false);
            if (smart)
            {
                // Voicing „Intelligent“: Farbe, Breite, Glätte statt Spread (Spread wirkt hier nicht)
                showCtrl ("progSpread", false);
                place ("progVoicing", top.withHeight (46).withY (top.getY() + 8));   // Auswahl über die ganze Breite
                showCtrl ("progVoicing", true); frontId ("progVoicing");
                auto knobs = r.removeFromTop (72);                                     // darunter Farbe · Breite · Glätte
                for (auto* id : { "progVColor", "progVWidth", "progVSmooth" }) { place (id, knobs.removeFromLeft (66)); showCtrl (id, true); frontId (id); }
            }
            else
            {
                place ("progSpread", top.removeFromRight (70));
                top.removeFromRight (6);
                place ("progVoicing", top.withHeight (46).withY (top.getY() + 8));
                for (auto* id : { "progVoicing", "progSpread" }) { showCtrl (id, true); frontId (id); }
            }
            r.removeFromTop (4);
            voicingView.setBounds (r);
            voicingView.setVisible (true);
            front (&voicingView);
        }
        chordPanels[0] = left;                                 // Wiedergabe
        chordPanels[1] = area;                                 // Akkordfolge
        chordPanels[2] = right;                                // Kreis
        if (chordExpert)
        {
            auto r = panelChords.reduced (12, 8).withTrimmedTop (18);
            place ("chordType", r.removeFromTop (46));
            r.removeFromTop (2);
            auto tg = r.removeFromLeft (r.getWidth() - 92);
            place ("chordSpread", tg.removeFromTop (26));
            place ("chordBass", tg.removeFromTop (26));
            place ("chordLead", tg.removeFromTop (26));
            place ("chordInv", r.removeFromTop (84));
            for (auto* id : { "chordType", "chordSpread", "chordBass", "chordLead", "chordInv" }) { showCtrl (id, true); frontId (id); }
        }
        {
            auto r = chordPanels[0].reduced (12, 8).withTrimmedTop (18);
            // AKKORDE ist ein eigenes Modul (Seite = an): kein Ein/Aus, kein „hören/folgen“ mehr – nur Rhythmus und Eingangsnote
            place ("progRhythm", r.removeFromTop (46));
            r.removeFromTop (4);
            place ("progThru", r.removeFromTop (24));
            r.removeFromTop (4);
            if (chordExpert)
            {
                auto tr = r.removeFromTop (76);
                place ("progTransAmt", tr.removeFromRight (64));
                place ("progTrans", tr.withTrimmedRight (6).withHeight (46).withY (tr.getY() + 8));
                for (auto* id : { "progTrans", "progTransAmt" }) { showCtrl (id, true); frontId (id); }
            }
            else
            {
                // Easy: Stil und Orgelpunkt direkt hier
                place ("progStyle", r.removeFromTop (46)); r.removeFromTop (4);
                place ("progPedal", r.removeFromTop (46));
                for (auto* id : { "progStyle", "progPedal" }) { showCtrl (id, true); frontId (id); }
            }
            for (auto* id : { "progRhythm", "progThru" }) { showCtrl (id, true); frontId (id); }
            r.removeFromTop (6);
            if (! chordExpert)   // Easy: Kosmos wie bisher unter der Wiedergabe (Experte: eigener Bereich VOICING)
            {
                voicingView.setBounds (r);
                voicingView.setVisible (r.getHeight() > 60);
                front (&voicingView);
            }
        }
        {
            auto r = chordPanels[1].reduced (12, 8).withTrimmedTop (18);
            auto row = r.removeFromTop (30);
            chordRandom.setBounds (row.removeFromLeft (130).reduced (0, 1));
            row.removeFromLeft (6);
            chordMutate.setBounds (row.removeFromLeft (84).reduced (0, 1));
            row.removeFromLeft (10);
            chordPrev.setBounds (row.removeFromLeft (28).reduced (0, 2));
            chordNext.setBounds (row.removeFromLeft (28).reduced (0, 2));
            row.removeFromLeft (6);
            chordFav.setBounds (row.removeFromLeft (64).reduced (0, 1));
            row.removeFromLeft (4);
            chordFavMenu.setBounds (row.removeFromLeft (108).reduced (0, 1));
            row.removeFromLeft (4);
            chordMoods.setBounds (row.removeFromLeft (108).reduced (0, 1));
            row.removeFromLeft (8);
            chordLabel.setBounds (row);
            r.removeFromTop (6);
            scalePads.setBounds (r.removeFromTop (58));
            r.removeFromTop (6);
            progStrip.setBounds (r.removeFromTop (60));
            r.removeFromTop (6);
            auto row3 = r.removeFromTop (28);
            for (int i = 0; i < 3; ++i) { plrButtons[i].setBounds (row3.removeFromLeft (40).reduced (0, 1)); row3.removeFromLeft (4); }
            row3.removeFromLeft (8);
            progBack.setBounds (row3.removeFromLeft (118).reduced (0, 1));
            row3.removeFromLeft (4);
            progClear.setBounds (row3.removeFromLeft (70).reduced (0, 1));
            chordLibBtn.setBounds (row3.removeFromRight (90).reduced (0, 1));
            row3.removeFromRight (6);
            chordVariationBtn.setBounds (row3.removeFromRight (std::min (130, std::max (60, row3.getWidth() - 8))).reduced (0, 1));
            r.removeFromTop (4);
            // unten: AKKORD-LÄNGEN | MELODIE AUS AKKORDEN | HARMONIE & STIL (umschaltbar) – nur in der Experten-Ansicht
            chordLowRect = chordExpert ? r.removeFromBottom (std::min (196, std::max (0, r.getHeight() - 92))) : juce::Rectangle<int>();
            auto row4 = r;
            const int kw = 80;
            for (auto* id : { "progSurprise", "progColor", "progCourage" }) { place (id, row4.removeFromLeft (kw).withHeight (std::min (84, row4.getHeight()))); }
            if (! chordExpert)
            {
                // Easy: fünf Regler in einer Reihe, die Auswahlfelder darunter in voller Breite
                for (auto* id : { "progComplex", "progArc" }) { place (id, row4.removeFromLeft (kw).withHeight (std::min (84, row4.getHeight()))); showCtrl (id, true); frontId (id); }
                row4 = r.withTrimmedTop (std::min (r.getHeight(), 92)).withHeight (46);
            }
            else
                row4.removeFromLeft (10);
            const int cw = row4.getWidth() / 3;
            place ("progAuto", row4.removeFromLeft (cw).withTrimmedRight (6).withHeight (46));
            place ("progAutoBars", row4.removeFromLeft (cw).withTrimmedRight (6).withHeight (46));
            place ("chordLen", row4.removeFromLeft (cw).withTrimmedRight (6).withHeight (46));
            for (auto* id : { "progSurprise", "progColor", "progCourage", "progAuto", "progAutoBars", "chordLen" }) { showCtrl (id, true); frontId (id); }
            syncChordLenBox();
            if (chordExpert)
            {
            // ---- unterer Bereich ----
            auto lr = chordLowRect.reduced (0, 2);
            auto tabsRow = lr.removeFromTop (24);
            // „Melodie aus Akkorden“ ist auf die Seite MELODIE umgezogen (Ansicht AUS AKKORDEN) – hier nur noch Längen und Harmonie & Stil
            if (chordLowTab == 1) chordLowTab = 0;
            for (int i : { 0, 2 })
            {
                chordLowTabs[i].setBounds (tabsRow.removeFromLeft (170).reduced (0, 1));
                tabsRow.removeFromLeft (6);
                chordLowTabs[i].setToggleState (chordLowTab == i, juce::dontSendNotification);
            }
            chordLowTabs[1].setVisible (false);
            lr.removeFromTop (6);
            if (chordLowTab == 0)
            {
                // Längen: Knob, Modus, Raster, Min/Max, Zufall, jede Runde neu, neu würfeln
                auto k = lr.removeFromLeft (84);
                place ("progLenK", k.withHeight (std::min (84, k.getHeight())));
                lr.removeFromLeft (6);
                auto c1 = lr.removeFromLeft (170);
                place ("progLenMode", c1.removeFromTop (46));
                c1.removeFromTop (4);
                place ("progLenQ", c1.removeFromTop (46));
                lr.removeFromLeft (6);
                auto c2 = lr.removeFromLeft (110);
                place ("progLenMin", c2.removeFromTop (46));
                c2.removeFromTop (4);
                place ("progLenMax", c2.removeFromTop (46));
                lr.removeFromLeft (6);
                auto k2 = lr.removeFromLeft (76);
                place ("progLenRand", k2.withHeight (std::min (84, k2.getHeight())));
                lr.removeFromLeft (6);
                auto c3 = lr;
                place ("progLenVary", c3.removeFromTop (24));
                c3.removeFromTop (8);
                chordLenNew.setBounds (c3.removeFromTop (28).withWidth (std::min (c3.getWidth(), 130)));
                for (auto* id : { "progLenK", "progLenMode", "progLenQ", "progLenMin", "progLenMax", "progLenRand", "progLenVary" }) { showCtrl (id, true); frontId (id); }
                chordLenNew.setVisible (true);
                front (&chordLenNew);
            }
            else if (chordLowTab == 2)
            {
                // Harmonie & Stil (Phase 4): Stil und Orgelpunkt oben, darunter Complexity, Bogen, Rhythmus-Variation, Smart Mutation
                auto top = lr.removeFromTop (46);
                place ("progStyle", top.removeFromLeft (200).withTrimmedRight (6));
                place ("progPedal", top.removeFromLeft (220).withTrimmedRight (6));
                place ("progStrumDir", top.removeFromLeft (150).withTrimmedRight (6));
                lr.removeFromTop (4);
                for (auto* id : { "progComplex", "progArc", "progRhyVar", "progMutStr", "progStrum" }) place (id, lr.removeFromLeft (80).withHeight (std::min (84, lr.getHeight())));
                lr.removeFromLeft (8);
                chordSmart.setBounds (lr.removeFromTop (std::min (lr.getHeight(), 60)).withSizeKeepingCentre (std::min (lr.getWidth(), 150), 30));
                chordSmart.setVisible (true);
                front (&chordSmart);
                for (auto* id : { "progStyle", "progPedal", "progComplex", "progArc", "progRhyVar", "progMutStr", "progStrum", "progStrumDir" }) { showCtrl (id, true); frontId (id); }
            }
            else
            {
                // Melodie aus Akkorden: Raster, über/statt, Töne, Richtung, Notenlänge + Dichte, Sprünge, Rhythmik, Gate
                auto top = lr.removeFromTop (46);
                const int cw = top.getWidth() / 5;
                place ("progMelody", top.removeFromLeft (cw).withTrimmedRight (6));
                place ("progMelMode", top.removeFromLeft (cw).withTrimmedRight (6));
                place ("progMelTones", top.removeFromLeft (cw).withTrimmedRight (6));
                place ("progMelDir", top.removeFromLeft (cw).withTrimmedRight (6));
                place ("progMelLen", top.withTrimmedRight (2));
                lr.removeFromTop (4);
                for (auto* id : { "progMelDens", "progMelJump", "progMelRhy", "progMelGate" }) place (id, lr.removeFromLeft (80).withHeight (std::min (84, lr.getHeight())));
                for (auto* id : { "progMelody", "progMelMode", "progMelTones", "progMelDir", "progMelLen", "progMelDens", "progMelJump", "progMelRhy", "progMelGate" })
                { showCtrl (id, true); frontId (id); }
            }
            }
            for (auto* c : std::initializer_list<juce::Component*> { &chordVariationBtn, &chordLibBtn }) { c->setVisible (true); front (c); }
            if (chordExpert) for (auto* c : std::initializer_list<juce::Component*> { &chordLowTabs[0], &chordLowTabs[2] }) { c->setVisible (true); front (c); }
        }
        {
            auto r = chordPanels[2].reduced (8, 8).withTrimmedTop (18);
            auto bottom = r.removeFromBottom (26);
            chordExpertBtn.setBounds (bottom.removeFromLeft (92).reduced (0, 1));
            chordExpertBtn.setToggleState (chordExpert, juce::dontSendNotification);
            wheelToggle.setBounds (bottom.withSizeKeepingCentre (120, 24));
            if (chordExpert)
            {
                // Experte: ganze Akkordfolge als MIDI-Clip in die DAW ziehen (wie auf der einfachen Seite)
                dragBox.setBounds (r.removeFromBottom (50));
                r.removeFromBottom (4);
                dragBox.setVisible (true);
                front (&dragBox);
            }
            chordWheel.setBounds (r);
            chordExpertBtn.setVisible (true);
            front (&chordExpertBtn);
        }
        for (auto* c : std::initializer_list<juce::Component*> { &chordWheel, &progStrip, &plrButtons[0], &plrButtons[1], &plrButtons[2], &progBack, &progClear, &wheelToggle,
                                                                 &scalePads, &chordRandom, &chordMutate, &chordPrev, &chordNext, &chordFav, &chordFavMenu, &chordMoods, &chordLabel })
        { c->setVisible (true); front (c); }
    }
}

void FractalKeysEditor::paintDock (juce::Graphics& g) { paintDockContent (g, dock, dockRect); }

void FractalKeysEditor::paintDockContent (juce::Graphics& g, int which, juce::Rectangle<int> rect)
{
    g.addTransform (juce::AffineTransform::translation ((float) -rect.getX(), (float) -rect.getY()));
    const auto accent = which == 1 ? magenta : which == 2 ? lfoColour (lfoSel) : which == 4 ? juce::Colour (0xff4fe3c1) : which == 5 ? Design::C::text
                      : which == 6 ? juce::Colour (0xffb48cff) : green;
    g.setColour (which == 5 ? Design::C::bg : bg);
    g.fillRect (rect);
    if (which != 5)
    {
        g.setColour (accent.withAlpha (0.6f));
        g.fillRect (rect.getX(), rect.getY(), rect.getWidth(), 2);
    }
    if (which == 1)
    {
        const char* t[] = { "GLOBAL", "PATTERN", "TRANSPOSE", "PLAYBACK", "RETRIGGER" };
        for (int i = 0; i < 5; ++i) if (! arpPanels[i].isEmpty()) drawPanel (g, arpPanels[i], t[i], magenta);
        drawPanel (g, panelArpSeq, U ("ARP  ·  STEPS"), magenta);
        g.setColour (dim);
        g.setFont (juce::FontOptions (11.0f));
        g.drawText (U ("Aktion/Tempo: klicken (⌥ = alle Steps) oder Mausrad · Chance: Balken ziehen · Oktave: hoch/runter ziehen · Länge: Balken ziehen, Doppelklick = global · Nummer klicken = Anzahl Steps"),
                    arpView.getX(), arpView.getBottom() + 1, arpView.getWidth(), 14, juce::Justification::centredLeft);
    }
    else if (which == 2)
    {
        drawPanel (g, lfoListPanel, "LFOs", lfoColour (lfoSel));
        drawPanel (g, lfoCards[lfoSel], proc.lfoName (lfoSel) + U ("  ·  Kurve"), lfoColour (lfoSel));
        drawPanel (g, lfoKnobPanel, U ("REGLER"), lfoColour (lfoSel));
        if (! lfoGlobalRect.isEmpty())
        {
            g.setColour (line);
            g.drawHorizontalLine (lfoGlobalRect.getY(), (float) lfoGlobalRect.getX(), (float) lfoGlobalRect.getRight());
            g.setColour (dim);
            g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
            g.drawText (U ("LFO GLOBAL  ·  alle LFOs"), lfoGlobalRect.withHeight (18).translated (0, 2), juce::Justification::centredLeft);
        }
    }
    else if (which == 4)
    {
        drawPanel (g, matrixPanel, U ("MODULATIONS-MATRIX  ·  Quelle → Ziel → Stärke (±)  ·  alle Verbindungen"), juce::Colour (0xff4fe3c1));
        if (! matrixGlobalRect.isEmpty())
        {
            g.setColour (line);
            g.drawHorizontalLine (matrixGlobalRect.getY(), (float) matrixGlobalRect.getX(), (float) matrixGlobalRect.getRight());
            g.setColour (dim);
            g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
            g.drawText (U ("MODULATION GLOBAL"), matrixGlobalRect.withWidth (150).withTrimmedTop (8).withHeight (18), juce::Justification::centredLeft);
            g.setFont (juce::FontOptions (10.0f));
            g.drawFittedText (U ("wirkt auf alle Verbindungen"), matrixGlobalRect.withWidth (140).withTrimmedTop (28).withHeight (30), juce::Justification::topLeft, 2);
        }
        auto h = matrixView.getBounds().withHeight (14).translated (0, -15);
        g.setColour (dim);
        g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
        auto col = [&] (int x, int w, const char* t) { g.drawText (U (t), h.getX() + x, h.getY(), w, 14, juce::Justification::centredLeft); };
        const int right = std::max (300, matrixView.getWidth() - matrixView.getScrollBarThickness() - 2);
        auto colC = [&] (int x, int w, const char* t) { g.drawText (U (t), h.getX() + x, h.getY(), w, 14, juce::Justification::centred); };
        col (26, 92, "QUELLE"); col (122, 210, "ZIEL"); col (336, 84, "CC"); col (424, 120, "STÄRKE");
        // D3: Spalten wie MatrixRow::resized (Stärke · Polarität · Kurve · Skalierung · An/Aus · Löschen)
        colC (right - 382, 54, "LIVE"); colC (right - 322, 40, "POL"); colC (right - 283, 40, "KURVE"); colC (right - 244, 78, "SKALIERUNG");
        colC (right - 164, 34, "AN"); colC (right - 128, 128, "SPRINGEN / ENTFERNEN");
    }
    else if (which == 5)
    {
        const char* t[] = { "Tempo / Host", "LFO global", "Modulation", "Oberfläche", "Standard" };
        for (int k = 0; k < 5; ++k) if (! setPanels[k].isEmpty()) Design::panel (g, setPanels[k], U (t[k]));
        g.setColour (Design::C::textDim);
        g.setFont (Design::T::font (Design::T::label));
        g.drawText (U ("Größe des Fensters"), setHints[3], juce::Justification::centredLeft);
        g.drawText (U ("Skin (Optik)"), skinHint, juce::Justification::centredLeft);
        Design::hint (g, U ("Aus = eigenes Tempo statt Host-BPM. Der Transport kommt weiter vom Host."), setHints[0]);
        Design::hint (g, U ("Standard = dein gespeicherter Zustand. Werkseinstellungen setzen alles zurück."), setHints[4]);
    }
    else if (which == 6)
    {
        const juce::Colour mc (0xffb48cff);
        if (! melAutoRect.isEmpty())
        {
            g.setColour (mc.withAlpha (0.10f)); g.fillRoundedRectangle (melAutoRect.toFloat(), 7.0f);
            Design::hint (g, proc.flag ("ideaPlay") ? U ("Taste halten = FractalKeys spielt die Melodie · Lage über die Taste · 🎲 = neue Melodie")
                                                    : U ("Aus: deine gespielten Töne werden in die Skala korrigiert"), melAutoHint);
        }
                if (melShowChordMel && ! melChordPanel.isEmpty())
        {
            drawPanel (g, melChordPanel, U ("MELODIE AUS AKKORDEN  ·  AUS DER AKKORDFOLGE WIRD EINE MELODIE"), mc);
            Design::hint (g, U ("Klingt zusammen mit der Akkordfolge auf der Seite AKKORDE (Taste halten). „Melodie (Raster)“ = Aus schaltet sie ab."),
                          melChordPanel.reduced (14).removeFromBottom (20));
        }
        drawPanel (g, melPanels[0], U ("EINGABE"), mc);
        drawPanel (g, melPanels[1], U ("KOMBINATION  ·  AUSGABE"), mc);
        drawPanel (g, melPanels[2], U ("EXPORT  ·  LETZTE DARBIETUNG"), mc);
        drawPanel (g, melPanels[3], U ("LIVE  ·  WAS DIE ENGINE GERADE SPIELT"), mc);
        drawPanel (g, melPanels[4], U ("STIMME → MIDI  ·  SUMMEN WIRD MELODIE"), mc);
        static const char* desc[] = {
            "Deine Noten gehen unverändert raus. Es wird nichts erzeugt – zum Vergleichen.",
            "Deine Noten werden nicht gesendet. Jede Taste erzeugt genau eine neue Note: passend zu Skala und Akkord, mit deiner Richtung (aufwärts bleibt aufwärts, Wiederholung bleibt Wiederholung).",
            "Deine Noten plus die neue Melodie als zweite Stimme (Terz, Quarte, Quinte – nie dieselbe Note, keine Sekunde). Die Lautstärke jedes Stroms stellst du rechts ein." };
        const int mm = juce::jlimit (0, 2, proc.param ("meInMode"));
        {
            auto r = melPanels[0].reduced (12).withTrimmedTop (22 + 46 + 10);
            // Entscheidend ist, ob die Regler Modus/Eingriff/Mut gerade sichtbar sind (nicht nur der Parameter):
            // so überdeckt der Text sie nie, auch wenn im Host zwischen Umschalten und Neuzeichnen ein Takt liegt.
            const auto itProf = ctrls.find ("meProfile");
            const bool intelShown = proc.flag ("meIntel") || (itProf != ctrls.end() && itProf->second.comp->isVisible());
            if (intelShown)
            {
                // Phase B: hier stehen Modus, Eingriff und Mut – nur eine Zeile unten
                g.setColour (dim);
                g.setFont (juce::FontOptions (11.0f));
                g.drawText (U ("Intelligent: ändert nur, wenn es besser passt · keine Verzögerung"), r.removeFromBottom (16), juce::Justification::centredLeft);
            }
            else
            {
                g.setColour (Design::C::text);
                g.setFont (juce::FontOptions (12.5f));
                g.drawFittedText (U (desc[mm]), r.removeFromTop (70), juce::Justification::topLeft, 5);
                g.setColour (dim);
                g.setFont (juce::FontOptions (11.0f));
                g.drawText (U ("Entscheidung beim Anschlag · keine Verzögerung"), r.removeFromTop (16), juce::Justification::centredLeft);
            }
        }
        {
            auto r = melPanels[1].reduced (12).withTrimmedTop (22 + 84 + 8);
            g.setColour (dim);
            g.setFont (juce::FontOptions (11.5f));
            g.drawFittedText (U ("Die beiden Anteile wirken nur in KOMBINATION (0 = dieser Strom wird nicht gesendet). Oktave und Seed gelten für die erzeugte Melodie."),
                              r.removeFromTop (44), juce::Justification::topLeft, 3);
        }
        {
            auto r = melPanels[2].reduced (12).withTrimmedTop (22 + 76 + 6 + 28 + 6);
            g.setColour (dim);
            g.setFont (juce::FontOptions (11.0f));
            g.drawFittedText (U ("Ziehen = die letzte Darbietung, genau wie gesendet (Spuren „Original“ und „Melodie“). Nach 2 Takten Pause beginnt eine neue Aufnahme."),
                              r, juce::Justification::topLeft, 4);
        }
        {
            auto r = melPanels[3].reduced (14).withTrimmedTop (24);
            auto left = r.removeFromLeft (200);
            r.removeFromLeft (14);
            auto chordName = [] (int packed) { return juce::String::fromUTF8 (psy::chordName (psy::Chord::unpack (packed)).c_str()); };
            const int cp = proc.melUiChord.load(), np = proc.melUiNext.load();
            g.setColour (dim);
            g.setFont (juce::FontOptions (11.5f));
            g.drawText (U ("AKKORD JETZT"), left.removeFromTop (16), juce::Justification::centredLeft);
            g.setColour (cp >= 0 ? mc : Design::C::text);
            g.setFont (juce::FontOptions (cp >= 0 ? 30.0f : 15.0f, juce::Font::bold));
            g.drawFittedText (cp >= 0 ? chordName (cp) : U ("keine Akkordfolge – nur Skala"), left.removeFromTop (38), juce::Justification::centredLeft, 2);
            left.removeFromTop (6);
            if (cp >= 0 && np >= 0)
            {
                g.setColour (dim);
                g.setFont (juce::FontOptions (11.5f));
                g.drawText (U ("NÄCHSTER AKKORD"), left.removeFromTop (16), juce::Justification::centredLeft);
                g.setColour (Design::C::text);
                g.setFont (juce::FontOptions (17.0f, juce::Font::bold));
                const int tn = juce::jmax (0, (int) std::ceil (proc.melUiToNext.load() - 1e-3));
                g.drawText (chordName (np) + U ("   in ") + juce::String (tn) + (tn == 1 ? U (" Viertel") : U (" Vierteln")), left.removeFromTop (24), juce::Justification::centredLeft);
            }
            left.removeFromTop (10);
            g.setColour (dim);
            g.setFont (juce::FontOptions (11.0f));
            const int why = proc.melUiWhy.load();
            if (proc.flag ("meIntel") && (why & (1 << 17)) != 0)
            {
                // Phase B: Begründung der letzten Entscheidung
                g.drawText (U ("LETZTE ENTSCHEIDUNG"), left.removeFromTop (16), juce::Justification::centredLeft);
                g.setColour (Design::C::text);
                g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
                juce::String t = (why & (1 << 16)) ? U ("behalten · ") : U ("geändert · ");
                t += juce::String::fromUTF8 (psy::mintel::whyText (why & 0xff));
                if (((why >> 8) & 0xff) != 0 && ((why >> 8) & 0xff) != (why & 0xff)) t += U (" · ") + juce::String::fromUTF8 (psy::mintel::whyText ((why >> 8) & 0xff));
                g.drawFittedText (t, left.removeFromTop (54), juce::Justification::topLeft, 3);
            }
            else
                g.drawFittedText (U ("Die Akkorde kommen aus der Akkordfolge (Seite AKKORDE), auch wenn dort nichts spielt. Klingende Noten ändern sich beim Akkordwechsel nicht."),
                                  left.removeFromTop (70), juce::Justification::topLeft, 5);

            // Melody 2.0: Motiv-Gedächtnis (erkennt wiederkehrende Motive im Spiel, auch transponiert, umgekehrt, rückwärts)
            if (proc.motUiId.load() != 0)
            {
                g.setColour (dim);
                g.setFont (juce::FontOptions (11.0f));
                g.drawText (U ("MOTIV-GEDÄCHTNIS"), left.removeFromTop (16), juce::Justification::centredLeft);
                g.setColour (Design::C::text);
                g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
                static const char* formTxt[] = { "wiedererkannt", "als Umkehrung erkannt", "rückwärts erkannt", "rückwärts + umgekehrt erkannt" };
                const int fm = proc.motUiForm.load(), cnt = proc.motUiCount.load();
                juce::String t = U ("Motiv ") + juce::String (proc.motUiId.load()) + U (" · ");
                t += fm < 0 ? U ("neu") : U (formTxt[juce::jlimit (0, 3, fm)]) + U (" (") + juce::String (proc.motUiScore.load() / 10) + U (" %)");
                if (cnt > 1) t += U (" · ") + juce::String (cnt) + U ("× gespielt");
                t += U (" · ") + juce::String (proc.motUiUsed.load()) + U (" im Gedächtnis");
                g.drawFittedText (t, left.removeFromTop (38), juce::Justification::topLeft, 2);
            }

            // letzte Anschläge (neueste oben)
            auto nn = [] (int n) { return n < 0 ? juce::String (U ("–")) : juce::MidiMessage::getMidiNoteName (n, true, true, 3); };
            auto head = r.removeFromTop (18);
            g.setColour (dim);
            g.setFont (juce::FontOptions (11.5f));
            const int cw = 102;
            g.drawText (U ("TASTE"), head.removeFromLeft (cw), juce::Justification::centredLeft);
            g.drawText (U ("ORIGINAL"), head.removeFromLeft (cw), juce::Justification::centredLeft);
            g.drawText (U ("MELODIE"), head.removeFromLeft (cw), juce::Justification::centredLeft);
            g.setColour (dim.withAlpha (0.4f));
            g.drawHorizontalLine (head.getBottom() + 1, (float) r.getX(), (float) (r.getX() + 3 * cw));
            r.removeFromTop (4);
            const int count = proc.melUiPairCount.load (std::memory_order_acquire);
            if (count == 0)
            {
                g.setColour (dim);
                g.setFont (juce::FontOptions (12.5f));
                g.drawText (U ("Spiel ein paar Töne – hier siehst du, was aus jeder Taste wird."), r.removeFromTop (24), juce::Justification::centredLeft);
            }
            for (int k = 0; k < juce::jmin (count, FractalKeysProcessor::melUiPairsN); ++k)
            {
                const int v = proc.melUiPairs[(size_t) ((count - 1 - k) % FractalKeysProcessor::melUiPairsN)].load (std::memory_order_relaxed);
                const int key = (v & 255) - 1, orig = ((v >> 8) & 255) - 1, gen = ((v >> 16) & 255) - 1;
                auto row = r.removeFromTop (22);
                const float a = k == 0 ? 1.0f : 0.75f;
                g.setFont (juce::FontOptions (14.0f, k == 0 ? juce::Font::bold : juce::Font::plain));
                g.setColour (dim.withAlpha (a));
                g.drawText (nn (key), row.removeFromLeft (cw), juce::Justification::centredLeft);
                g.setColour (Design::C::text.withAlpha (a));
                g.drawText (nn (orig), row.removeFromLeft (cw), juce::Justification::centredLeft);
                g.setColour (mc.withAlpha (a));
                g.drawText (nn (gen), row.removeFromLeft (cw), juce::Justification::centredLeft);
            }
        }
    }
    else
    {
        if (! panelChords.isEmpty()) drawPanel (g, panelChords, U ("TASTEN-AKKORD"), green);
        drawPanel (g, chordPanels[0], chordExpert ? U ("WIEDERGABE") : U ("WIEDERGABE & STIL  ·  EASY"), green);
        drawPanel (g, chordPanels[1], U ("AKKORDFOLGE  ·  alle Pads passen zu deiner Skala"), green);
        if (! chordLowRect.isEmpty())
        {
            auto lb = chordLowRect.toFloat().expanded (6.0f, 2.0f).withTrimmedTop (28.0f);
            g.setColour (Design::C::bg.withAlpha (0.35f));
            g.fillRoundedRectangle (lb, 6.0f);
            g.setColour (green.withAlpha (0.25f));
            g.drawRoundedRectangle (lb, 6.0f, 1.0f);
            g.setColour (dim);
            g.setFont (juce::FontOptions (10.0f));
            g.drawText (chordLowTab == 0 ? U ("LOCK = Länge bleibt") : chordLowTab == 1 ? U ("„Statt“ = nur Melodie") : U ("Stil setzt nur Startwerte"),
                        chordLowRect.getX() + 540, chordLowRect.getY() + 4, std::max (0, chordLowRect.getWidth() - 540), 16, juce::Justification::centredRight);
        }
        drawPanel (g, chordPanels[2], U ("QUINTENKREIS"), green);
        if (! voicingPanel.isEmpty()) drawPanel (g, voicingPanel, U ("VOICING"), green);
        if (! chordPanels[3].isEmpty())
        {
            drawPanel (g, chordPanels[3], U ("KREATIV  ·  wirkt nur beim Abspielen – die Folge selbst bleibt"), green);
            if (auto it = ctrls.find ("progJourney"); it != ctrls.end() && it->second.comp->isVisible())
            {
                const int ph = proc.progJourneyPhaseUi.load();
                if (proc.param ("progJourney") > 0)
                {
                    g.setColour (juce::Colour (0xffe8c37a));
                    g.setFont (juce::FontOptions (10.0f));
                    auto b = it->second.comp->getBounds();
                    g.drawText (ph >= 0 ? U ("Phase: ") + U (psy::chordplus::journeyPhaseNames()[(size_t) ph]) : U ("startet mit der ersten Taste"),
                                b.getX(), b.getBottom() + 2, b.getWidth(), 13, juce::Justification::centredLeft);
                }
            }
            g.setColour (dim);
            g.setFont (juce::FontOptions (10.5f));
            g.drawText (U ("VARIANTEN"), chordVar[0].getX(), chordVar[0].getY() - 18, 160, 14, juce::Justification::centredLeft);
        }
    }
}

juce::String FractalKeysEditor::ctrlIdAt (juce::Point<int> screenPos, juce::Component** compOut)
{
    auto* c = getComponentAt (getLocalPoint (nullptr, screenPos));
    while (c != nullptr && c != this)
    {
        for (auto& kv : ctrls)
            if (kv.second.comp.get() == c || kv.second.label.get() == c)
            {
                if (compOut != nullptr) *compOut = kv.second.comp.get();
                return kv.first;
            }
        // 13.12.: jeder andere an einen Parameter angebundene Regler (Akkordseite, JAM, EVOLVE, ARP, KOSMOS …)
        const auto tagged = c->getProperties()["fkParamId"].toString();
        if (tagged.isNotEmpty() && proc.apvts.getParameter (tagged) != nullptr)
        {
            if (compOut != nullptr) *compOut = c;
            return tagged;
        }
        c = c->getParentComponent();
    }
    // Ersatz: über die Fläche suchen (falls die Treffer-Prüfung nichts liefert)
    const auto lp = getLocalPoint (nullptr, screenPos);
    for (auto& kv : ctrls)
    {
        auto* comp = kv.second.comp.get();
        if (comp == nullptr || ! comp->isVisible() || ! comp->getBounds().contains (lp)) continue;
        if (dock > 0 && dockRect.contains (lp) && std::find (dockFront.begin(), dockFront.end(), comp) == dockFront.end()) continue;
        if (fullDock() > 0 && pageRect.contains (lp) && std::find (pageFront.begin(), pageFront.end(), comp) == pageFront.end()
            && std::find (dockFront.begin(), dockFront.end(), comp) == dockFront.end()) continue;
        if (compOut != nullptr) *compOut = comp;
        return kv.first;
    }
    if (compOut != nullptr) *compOut = nullptr;
    return {};
}

void FractalKeysEditor::dropLfo (int lfo, juce::Point<int> screenPos)
{
    lfoDrag = -1;
    lfoDragTarget = nullptr;
    const auto id = ctrlIdAt (screenPos);
    if (id.isEmpty())
        showInfo (U ("LFO zum Modulieren direkt auf einen Regler (Knopf, Auswahl, Schalter) ziehen und loslassen."));
    else
    {
        const int slot = proc.assignLfoToParam (lfo, id);
        if (slot == -2) showInfo (U ("Nicht möglich: das wäre eine Rückkopplung (ein LFO würde sich selbst steuern)."));
        else if (slot < 0) showInfo (U ("Matrix ist voll (16 Plätze) – in der MATRIX eine Verbindung entfernen."));
        else
        {
            auto* prm = proc.apvts.getParameter (id);
            showInfo (proc.lfoName (lfo) + U (" → ") + (prm != nullptr ? prm->getName (40) : id)
                      + U ("   ·  Alt + ziehen am Regler = Stärke  ·  Rechtsklick = Bypass, Entfernen, Matrix"));
        }
    }
    for (auto& mr : matrixRows) { mr->resized(); mr->repaint(); }
    layoutMatrixRows();
    repaint();
}

void FractalKeysEditor::paintOverChildren (juce::Graphics& g)
{
    const juce::Colour lc (Design::C::mod);   // D2: Modulation = eine Farbe
    // Modulations-Ringe auf allen Reglern, auf die ein LFO gezogen wurde (eine Farbe je LFO, Bypass gestrichelt)
    if (proc.anyParamMod.load())
    {
        FractalKeysProcessor::ModInfo mi[psy::lfo::numSlots];
        for (auto& kv : ctrls)
        {
            auto* comp = kv.second.comp.get();
            if (comp == nullptr || ! comp->isVisible()) continue;
            const int n = proc.paramMods (kv.first, mi, psy::lfo::numSlots);
            if (n == 0) continue;
            // von der aufgeklappten Leiste verdeckt?
            if (dock > 0 && comp->getBounds().intersects (dockRect) && std::find (dockFront.begin(), dockFront.end(), comp) == dockFront.end()) continue;
            if (fullDock() > 0 && comp->getBounds().intersects (pageRect) && std::find (pageFront.begin(), pageFront.end(), comp) == pageFront.end()
                && std::find (dockFront.begin(), dockFront.end(), comp) == dockFront.end()) continue;
            if (auto* sl = dynamic_cast<juce::Slider*> (comp))
            {
                auto kb = sl->getBounds().toFloat();
                kb.removeFromBottom (16.0f);
                const float rad0 = std::min (kb.getWidth(), kb.getHeight()) * 0.5f - 1.0f;
                const auto ctr = kb.getCentre();
                const auto rp = sl->getRotaryParameters();
                const float v0 = (float) sl->valueToProportionOfLength (sl->getValue());
                auto ang = [&] (float v) { v = juce::jlimit (0.0f, 1.0f, v); return rp.startAngleRadians + v * (rp.endAngleRadians - rp.startAngleRadians); };
                for (int k = 0; k < n; ++k)
                {
                    const float rad = rad0 + 1.5f + 3.5f * (float) k;
                    const auto col = lfoColour (mi[k].lfo);
                    juce::Path arc;
                    // bipolar: Bogen nach beiden Seiten um den Reglerwert, unipolar: nur in eine Richtung
                    const float lo = mi[k].bipolar ? v0 - std::abs (mi[k].amt) : std::min (v0, v0 + mi[k].amt);
                    const float hi = mi[k].bipolar ? v0 + std::abs (mi[k].amt) : std::max (v0, v0 + mi[k].amt);
                    arc.addCentredArc (ctr.x, ctr.y, rad, rad, 0.0f, ang (lo), ang (hi), true);
                    if (mi[k].bypass)
                    {
                        juce::Path dashed;
                        const float dl[] = { 3.0f, 3.0f };
                        juce::PathStrokeType (2.0f).createDashedStroke (dashed, arc, dl, 2);
                        g.setColour (col.withAlpha (0.35f));
                        g.fillPath (dashed);
                        continue;
                    }
                    g.setColour (col.withAlpha (0.9f));
                    g.strokePath (arc, juce::PathStrokeType (2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                    {   // Phase 3: Mod-Griff am Ende des Bogens (ziehen = Stärke, Klick = Polarität)
                        const float ah = ang (mi[k].bipolar ? v0 + std::abs (mi[k].amt) : v0 + mi[k].amt);
                        const juce::Point<float> hp (ctr.x + rad * std::sin (ah), ctr.y - rad * std::cos (ah));
                        g.setColour (Design::C::bg);
                        g.fillEllipse (hp.x - 4.0f, hp.y - 4.0f, 8.0f, 8.0f);
                        g.setColour (col);
                        g.drawEllipse (hp.x - 3.5f, hp.y - 3.5f, 7.0f, 7.0f, 1.6f);
                    }
                    const float a = ang (v0 + mi[k].now);
                    g.setColour (juce::Colours::white);
                    g.fillEllipse (ctr.x + rad * std::sin (a) - 3.0f, ctr.y - rad * std::cos (a) - 3.0f, 6.0f, 6.0f);
                    g.setColour (col);
                    g.drawEllipse (ctr.x + rad * std::sin (a) - 3.0f, ctr.y - rad * std::cos (a) - 3.0f, 6.0f, 6.0f, 1.2f);
                }
            }
            else
            {
                auto b0 = comp->getBounds().toFloat().expanded (2.0f);
                for (int k = 0; k < n; ++k)
                {
                    const auto col = lfoColour (mi[k].lfo);
                    g.setColour (col.withAlpha (mi[k].bypass ? 0.25f : 0.45f + 0.45f * std::abs (mi[k].now)));
                    g.drawRoundedRectangle (b0.expanded ((float) k * 2.5f), 5.0f, mi[k].bypass ? 1.0f : 1.8f);
                }
            }
        }
    }
    // gesuchter Regler kurz aufleuchten lassen
    if (flashComp != nullptr && juce::Time::getMillisecondCounter() < flashUntil && flashComp->isVisible())
    {
        const float t = (float) (flashUntil - juce::Time::getMillisecondCounter()) / 1500.0f;
        g.setColour (juce::Colour (0xffffc857).withAlpha (0.4f + 0.6f * std::abs (std::sin (t * 12.0f))));
        g.drawRoundedRectangle (flashComp->getBounds().toFloat().expanded (5.0f), 8.0f, 3.0f);
    }
    // gerade gezogener LFO: Linie zum Ziel
    if (lfoDrag >= 0)
    {
        const auto from = lfoHandles[lfoDrag].getBounds().getCentre().toFloat();
        const auto to = getLocalPoint (nullptr, lfoDragPos).toFloat();
        g.setColour (lc);
        g.drawLine ({ from, to }, 2.0f);
        g.fillEllipse (to.x - 5.0f, to.y - 5.0f, 10.0f, 10.0f);
        if (lfoDragTarget != nullptr)
        {
            g.setColour (juce::Colour (0xff4fe3c1));
            g.drawRoundedRectangle (lfoDragTarget->getBounds().toFloat().expanded (3.0f), 6.0f, 2.0f);
        }
    }
}

// ======================= LFO / MATRIX / MODULATION (Serum-Stil) =======================
void FractalKeysEditor::selectLfo (int i)
{
    lfoSel = juce::jlimit (0, 3, i);
    if (dock != 2) { dock = 0; setDock (2); return; }
    resized();
    repaint();
}

void FractalKeysEditor::curveTool (int tool)
{
    auto c = proc.getLfoCurve (lfoSel);
    const char* names[] = { "gespiegelt", "invertiert", "umgekehrt", "wiederholt (2× pro Zyklus)" };
    if (tool == 0) c.mirror();
    else if (tool == 1) c.invert();
    else if (tool == 2) c.reverse();
    else
    {
        if (c.n * 2 > psy::lfo::maxCurvePoints) { showInfo (U ("Zu viele Punkte zum Wiederholen (max. 32).")); return; }
        c.repeat();
    }
    proc.setLfoCurve (lfoSel, c);
    if (proc.lfoSettings (lfoSel).shape != psy::lfo::Custom)
        if (auto* prm = proc.apvts.getParameter ("lfo" + juce::String (lfoSel + 1) + "Shape"))
            prm->setValueNotifyingHost (prm->convertTo0to1 ((float) psy::lfo::Custom));
    showInfo (U ("Eigene Kurve ") + U (names[tool]) + ".");
    lfoScopes[(size_t) lfoSel]->repaint();
}

juce::File FractalKeysEditor::lfoPresetFolder() const
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("FractalKeys").getChildFile ("LFO Presets");
}

juce::File FractalKeysEditor::standardFile() const
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("FractalKeys").getChildFile ("Standard.fkstate");
}

void FractalKeysEditor::lfoPresetMenu()
{
    juce::PopupMenu m;
    m.addItem (1, U ("Als Preset speichern …"));
    m.addItem (2, U ("Preset-Datei laden …"));
    auto files = lfoPresetFolder().findChildFiles (juce::File::findFiles, false, "*.fklfo");
    files.sort();
    if (! files.isEmpty())
    {
        m.addSeparator();
        m.addSectionHeader (U ("Gespeicherte LFOs"));
        for (int k = 0; k < files.size() && k < 60; ++k) m.addItem (100 + k, files[k].getFileNameWithoutExtension());
    }
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&lfoPresets), [this, files] (int r)
    {
        auto loadFile = [this] (const juce::File& f)
        {
            if (auto xml = juce::parseXML (f))
            {
                proc.lfoFromTree (lfoSel, juce::ValueTree::fromXml (*xml), false);
                showInfo (U ("LFO-Preset „") + f.getFileNameWithoutExtension() + U ("“ geladen."));
                resized(); repaint();
            }
        };
        if (r >= 100 && r - 100 < files.size()) loadFile (files[r - 100]);
        else if (r == 1)
        {
            lfoPresetFolder().createDirectory();
            chooser = std::make_unique<juce::FileChooser> (U ("LFO-Preset speichern"), lfoPresetFolder().getChildFile (proc.lfoName (lfoSel) + ".fklfo"), "*.fklfo");
            chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                                  [this] (const juce::FileChooser& fc)
                                  {
                                      auto f = fc.getResult();
                                      if (f == juce::File()) return;
                                      f = f.withFileExtension ("fklfo");
                                      if (f.replaceWithText (proc.lfoToTree (lfoSel).toXmlString())) showInfo (U ("LFO gespeichert: ") + f.getFileName());
                                  });
        }
        else if (r == 2)
        {
            chooser = std::make_unique<juce::FileChooser> (U ("LFO-Preset laden"), lfoPresetFolder(), "*.fklfo");
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                  [loadFile] (const juce::FileChooser& fc) { if (fc.getResult().existsAsFile()) loadFile (fc.getResult()); });
        }
    });
}

void FractalKeysEditor::layoutMatrixRows()
{
    const auto f = matrixFilter.getText().trim().toLowerCase();
    const bool onlyActive = matrixOnlyActive.getToggleState();
    const int w = std::max (300, matrixView.getWidth() - matrixView.getScrollBarThickness() - 2);
    int y = 0, shown = 0;
    for (int j = 0; j < (int) matrixRows.size(); ++j)
    {
        auto& mr = *matrixRows[(size_t) j];
        bool vis = ! onlyActive || mr.active() || j == matrixHighlight;
        if (vis && f.isNotEmpty()) vis = mr.describe().toLowerCase().contains (f);
        mr.setVisible (vis);
        if (! vis) continue;
        mr.setBounds (0, y, w, 30);
        y += 32;
        ++shown;
    }
    matrixContent.setSize (w, std::max (y, 10));
    matrixContent.repaint();
    if (shown == 0 && (dock == 4 || fullDock() == 4))
        showInfo (onlyActive ? U ("Noch keine Modulation: einen LFO-Griff (unten rechts) auf einen Regler ziehen – oder „+ VERBINDUNG“.")
                             : U ("Nichts gefunden."));
}

void FractalKeysEditor::pickParamForSlot (int slot, juce::Component* anchor)
{
    auto picker = std::make_unique<ParamPicker> (proc);
    auto* raw = picker.get();
    juce::Component::SafePointer<FractalKeysEditor> safe (this);
    raw->onPick = [safe, slot, raw] (const juce::String& id)
    {
        if (safe == nullptr) return;
        if (! safe->proc.setSlotParam (slot, id))
            safe->showInfo (U ("Nicht möglich: das wäre eine Rückkopplung (ein LFO würde sich selbst steuern)."));
        else if (auto* prm = safe->proc.apvts.getParameter (id))
            safe->showInfo (U ("Ziel: ") + prm->getName (50));
        safe->layoutMatrixRows();
        safe->repaint();
        if (auto* box = raw->findParentComponentOfClass<juce::CallOutBox>()) box->dismiss();
    };
    const auto area = anchor != nullptr ? getLocalArea (anchor->getParentComponent(), anchor->getBounds()) : getLocalBounds().withSizeKeepingCentre (10, 10);
    juce::CallOutBox::launchAsynchronously (std::move (picker), area, this);
}

void FractalKeysEditor::showInMatrix (int slot)
{
    matrixHighlight = slot;
    if (view != 8) setPage (8);
    layoutMatrixRows();
    if (slot >= 0 && slot < (int) matrixRows.size() && matrixRows[(size_t) slot]->isVisible())
    {
        matrixView.setViewPosition (0, std::max (0, matrixRows[(size_t) slot]->getY() - 10));
        flashComp = nullptr;
    }
}

// Regler finden (Seite / Leiste wechseln) und kurz aufleuchten lassen
void FractalKeysEditor::showParam (const juce::String& id)
{
    auto it = ctrls.find (id);
    juce::Component* comp = it != ctrls.end() ? it->second.comp.get() : nullptr;
    auto visibleHere = [&] { juce::Component* top = nullptr; return comp != nullptr && comp->isVisible() && ctrlIdAt (localPointToGlobal (comp->getBounds().getCentre()), &top) == id; };
    const int lfo = FractalKeysProcessor::lfoOfParam (id);
    if (lfo >= 0) { lfoSel = lfo; dock = 0; setDock (2); }
    else if (id.startsWith ("arp") || id == "latch") { dock = 0; setDock (1); }
    else if (id.startsWith ("chord") || id == "progOn") { dock = 0; setDock (3); }
    else if (id == "lfoRateAll" || id == "lfoSpread") { dock = 0; setDock (2); }
    else if (id == "modDepthAll" || id == "modSlew") { dock = 0; setDock (4); }
    else if (id == "hostSync" || id == "freeBpm") { dock = 0; setDock (5); }
    else
    {
        if (dock != 0) setDock (dock);   // Leiste zu, damit die Seite sichtbar ist
        if (! visibleHere())
            for (int pg : { page, 0, 4 }) { setPage (pg); if (visibleHere()) break; }
    }
    if (comp != nullptr && comp->isVisible())
    {
        flashComp = comp;
        flashUntil = juce::Time::getMillisecondCounter() + 1500;
        repaint();
    }
    else showInfo (U ("Dieser Regler ist auf keiner Seite direkt sichtbar (nur in der Matrix einstellbar)."));
}

bool FractalKeysEditor::modMouseDown (const juce::String& id, juce::Component* comp, const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) { showModMenu (id, comp); return true; }
    if (e.mods.isAltDown() && e.mods.isShiftDown())
    {
        // Shift + Alt (Mac: Shift + Option): Polarität der Modulation umschalten – bipolar (−100…+100 %) / unipolar (0…+100 %)
        FractalKeysProcessor::ModInfo mi[psy::lfo::numSlots];
        if (proc.paramMods (id, mi, psy::lfo::numSlots) == 0) return false;   // ohne Modulation: normales Verhalten
        showInfo (proc.toggleParamPolarity (id));
        repaint();
        return true;
    }
    if (e.mods.isAltDown())
    {
        FractalKeysProcessor::ModInfo mi[psy::lfo::numSlots];
        const int n = proc.paramMods (id, mi, psy::lfo::numSlots);
        if (n == 0) return false;
        int k = 0;
        for (int q = 0; q < n; ++q) if (! mi[q].bypass) { k = q; break; }
        modDragSlot = mi[k].slot;
        modDragStart = mi[k].amt;
        return true;
    }
    // Phase 3: Griff am Modulationsring ohne Taste anfassen = Stärke ziehen (Klick = Polarität)
    if (! e.mods.isAnyModifierKeyDown())
    {
        const int k = modHandleHit (id, comp, e.position);
        if (k >= 0)
        {
            FractalKeysProcessor::ModInfo mi[psy::lfo::numSlots];
            proc.paramMods (id, mi, psy::lfo::numSlots);
            modDragSlot = mi[k].slot;
            modDragStart = mi[k].amt;
            modHandleClick = true;
            return true;
        }
    }
    return false;
}

int FractalKeysEditor::modHandleHit (const juce::String& id, juce::Component* comp, juce::Point<float> local) const
{
    auto* sl = dynamic_cast<juce::Slider*> (comp);
    if (sl == nullptr) return -1;
    FractalKeysProcessor::ModInfo mi[psy::lfo::numSlots];
    const int n = proc.paramMods (id, mi, psy::lfo::numSlots);
    if (n == 0) return -1;
    // gleiche Geometrie wie die Ringe in paintOverChildren (dort in Editor-Koordinaten, hier im Regler)
    auto kb = sl->getLocalBounds().toFloat();
    kb.removeFromBottom (16.0f);
    const float rad0 = std::min (kb.getWidth(), kb.getHeight()) * 0.5f - 1.0f;
    const auto ctr = kb.getCentre();
    const auto rp = sl->getRotaryParameters();
    const float v0 = (float) sl->valueToProportionOfLength (sl->getValue());
    for (int k = 0; k < n; ++k)
    {
        const float rad = rad0 + 1.5f + 3.5f * (float) k;
        const float hi = mi[k].bipolar ? v0 + std::abs (mi[k].amt) : v0 + mi[k].amt;
        const float a = rp.startAngleRadians + juce::jlimit (0.0f, 1.0f, hi) * (rp.endAngleRadians - rp.startAngleRadians);
        const juce::Point<float> h (ctr.x + rad * std::sin (a), ctr.y - rad * std::cos (a));
        if (h.getDistanceFrom (local) <= 7.0f) return k;
    }
    return -1;
}

void FractalKeysEditor::showModMenu (const juce::String& id, juce::Component* comp)
{
    FractalKeysProcessor::ModInfo mi[psy::lfo::numSlots];
    const int n = proc.paramMods (id, mi, psy::lfo::numSlots);
    auto* prm = proc.apvts.getParameter (id);
    juce::PopupMenu m;
    m.addSectionHeader (prm != nullptr ? prm->getName (50) : id);
    // jede Verbindung einzeln
    for (int k = 0; k < n; ++k)
    {
        juce::PopupMenu sub;
        const int base = 1000 + k * 20;
        sub.addItem (base + 1, U ("Bypass (kurz aus, bleibt gespeichert)"), true, mi[k].bypass);
        sub.addItem (base + 2, U ("Entfernen"));
        sub.addItem (base + 3, U ("Stärke bearbeiten …"));
        sub.addItem (base + 4, U ("In Matrix zeigen"));
        juce::PopupMenu srcMenu;
        for (int L = 0; L < 4; ++L)
            srcMenu.addItem (base + 10 + L, proc.lfoName (L), L != mi[k].lfo && ! proc.wouldFeedback (L, id, mi[k].slot), L == mi[k].lfo);
        sub.addSubMenu (U ("Quelle ändern"), srcMenu);
        sub.addItem (base + 5, U ("Zum LFO springen"));
        sub.addSeparator();
        sub.addItem (base + 6, U ("Bipolar  (−100 … +100 %)"), true, mi[k].pol == 1);
        sub.addItem (base + 7, U ("Unipolar  (0 … +100 %)"), true, mi[k].pol == 2);
        sub.addItem (base + 8, U ("Wie der LFO (") + (mi[k].bipolar ? U ("jetzt bipolar") : U ("jetzt unipolar")) + U (")"), true, mi[k].pol == 0);
        const int pct = juce::roundToInt (mi[k].amt * 100.0f);
        m.addSubMenu (proc.lfoName (mi[k].lfo) + U ("   ") + (mi[k].bipolar ? U ("±") : (pct > 0 ? U ("+") : juce::String())) + juce::String (std::abs (pct)) + " %"
                      + (mi[k].bipolar ? U ("  BI") : U ("  UNI")) + (mi[k].bypass ? U ("   (Bypass)") : juce::String()), sub, true);
    }
    if (n > 0)
    {
        m.addSeparator();
        m.addItem (2, U ("Stärke bearbeiten …"));
        m.addItem (3, U ("In Matrix zeigen"));
        bool anyOn = false;
        for (int k = 0; k < n; ++k) anyOn = anyOn || ! mi[k].bypass;
        m.addItem (5, anyOn ? U ("Alle bypassen") : U ("Alle wieder aktivieren"));
        m.addItem (4, U ("Alle Modulationen dieses Reglers entfernen"));
        m.addItem (6, U ("Polarität umschalten (Shift + Alt / Shift + Option + Klick)"));
        m.addSeparator();
    }
    juce::PopupMenu add;
    for (int L = 0; L < 4; ++L)
        add.addItem (100 + L, proc.lfoName (L), ! proc.wouldFeedback (L, id, -1));
    m.addSubMenu (n > 0 ? U ("Weiteren LFO hinzufügen") : U ("Modulieren mit"), add);
    std::vector<int> slots;
    for (int k = 0; k < n; ++k) slots.push_back (mi[k].slot);
    std::vector<int> lfos;
    for (int k = 0; k < n; ++k) lfos.push_back (mi[k].lfo);
    juce::Component::SafePointer<juce::Component> sc (comp);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (comp), [this, id, slots, lfos, sc, anyBypassAll = n] (int r)
    {
        if (r == 0) return;
        if (r >= 1000)
        {
            const int k = (r - 1000) / 20, a = (r - 1000) % 20;
            if (k >= (int) slots.size()) return;
            const int slot = slots[(size_t) k];
            if (a == 1) { const bool b = proc.flag (("m" + juce::String (slot + 1) + "Byp").toRawUTF8()); proc.setSlotBypass (slot, ! b); showInfo (b ? U ("Modulation wieder aktiv.") : U ("Modulation gebypasst – Verbindung bleibt gespeichert.")); }
            else if (a == 2) { proc.removeSlot (slot); showInfo (U ("Modulation entfernt.")); }
            else if (a == 3) { if (sc != nullptr) editModDepth (id, sc.getComponent()); }
            else if (a == 4) showInMatrix (slot);
            else if (a == 5) { lfoSel = lfos[(size_t) k]; dock = 0; setDock (2); }
            else if (a >= 6 && a <= 8) { proc.setSlotPolarity (slot, a == 6 ? 1 : a == 7 ? 2 : 0); showInfo (a == 6 ? U ("Bipolar: −100 … +100 %.") : a == 7 ? U ("Unipolar: 0 … +100 %.") : U ("Polarität wie der LFO.")); }
            else if (a >= 10 && a < 14) { if (! proc.setSlotSource (slot, a - 10)) showInfo (U ("Nicht möglich: Rückkopplung.")); }
        }
        else if (r == 2) { if (sc != nullptr) editModDepth (id, sc.getComponent()); }
        else if (r == 3) { if (! slots.empty()) showInMatrix (slots.front()); }
        else if (r == 4) { for (int sl : slots) proc.removeSlot (sl); showInfo (U ("Alle Modulationen dieses Reglers entfernt.")); }
        else if (r == 6) showInfo (proc.toggleParamPolarity (id));
        else if (r == 5)
        {
            bool anyOn = false;
            for (int sl : slots) anyOn = anyOn || ! proc.flag (("m" + juce::String (sl + 1) + "Byp").toRawUTF8());
            for (int sl : slots) proc.setSlotBypass (sl, anyOn);
            showInfo (anyOn ? U ("Alle gebypasst.") : U ("Alle wieder aktiv."));
        }
        else if (r >= 100 && r < 104)
        {
            const int slot = proc.assignLfoToParam (r - 100, id);
            showInfo (slot == -2 ? U ("Nicht möglich: Rückkopplung.") : slot < 0 ? U ("Matrix ist voll (16 Plätze).")
                                 : proc.lfoName (r - 100) + U (" moduliert jetzt diesen Regler – Alt + ziehen = Stärke."));
        }
        juce::ignoreUnused (anyBypassAll);
        layoutMatrixRows();
        repaint();
    });
}

// Stärke aller Verbindungen eines Reglers (Callout direkt am Regler)
void FractalKeysEditor::editModDepth (const juce::String& id, juce::Component* comp)
{
    struct DepthEditor : public juce::Component
    {
        DepthEditor (FractalKeysProcessor& p, const juce::String& pid)
        {
            FractalKeysProcessor::ModInfo mi[psy::lfo::numSlots];
            const int n = p.paramMods (pid, mi, psy::lfo::numSlots);
            for (int k = 0; k < n; ++k)
            {
                const juce::String pre = "m" + juce::String (mi[k].slot + 1);
                auto* lab = labels.add (new juce::Label ({}, p.lfoName (mi[k].lfo)));
                lab->setColour (juce::Label::textColourId, lfoColour (mi[k].lfo));
                lab->setFont (juce::FontOptions (12.0f, juce::Font::bold));
                auto* sl = sliders.add (new juce::Slider (juce::Slider::LinearBar, juce::Slider::TextBoxRight));
                sl->setColour (juce::Slider::trackColourId, lfoColour (mi[k].lfo).withAlpha (0.5f));
                atts.add (new juce::AudioProcessorValueTreeState::SliderAttachment (p.apvts, pre + "Amt", *sl));
                sl->textFromValueFunction = [] (double v) { return (v > 0 ? "+" : "") + juce::String (juce::roundToInt (v * 100)) + " %"; };
                sl->updateText();
                sl->setDoubleClickReturnValue (true, 0.0);
                auto* b = toggles.add (new PowerToggle());
                b->colour = lfoColour (mi[k].lfo);
                b->invert = true;
                batts.add (new juce::AudioProcessorValueTreeState::ButtonAttachment (p.apvts, pre + "Byp", *b));
                for (auto* c : std::initializer_list<juce::Component*> { lab, sl, b }) addAndMakeVisible (c);
            }
            setSize (300, std::max (40, n * 30 + 8));
        }
        void resized() override
        {
            auto r = getLocalBounds().reduced (4);
            for (int k = 0; k < sliders.size(); ++k)
            {
                auto row = r.removeFromTop (30).reduced (0, 3);
                labels[k]->setBounds (row.removeFromLeft (80));
                toggles[k]->setBounds (row.removeFromRight (26));
                sliders[k]->setBounds (row.withTrimmedRight (4));
            }
        }
        juce::OwnedArray<juce::Label> labels;
        juce::OwnedArray<juce::Slider> sliders;
        juce::OwnedArray<PowerToggle> toggles;
        juce::OwnedArray<juce::AudioProcessorValueTreeState::SliderAttachment> atts;
        juce::OwnedArray<juce::AudioProcessorValueTreeState::ButtonAttachment> batts;
    };
    if (comp == nullptr) return;
    juce::CallOutBox::launchAsynchronously (std::make_unique<DepthEditor> (proc, id), getLocalArea (comp->getParentComponent(), comp->getBounds()), this);
}

// ======================= LEAD-VARIATION (Fenster) =======================
void FractalKeysEditor::showRelationsPanel()
{
    auto panel = std::make_unique<RelationsPanel> (proc, [this] (const juce::String& t) { showInfo (t); });
    juce::CallOutBox::launchAsynchronously (std::move (panel), relButton.getBounds(), this);
}

void FractalKeysEditor::showLeadVaryPanel()
{
    struct Panel : public juce::Component
    {
        Panel (FractalKeysProcessor& p, std::function<std::vector<int>()> getSel, std::function<void (const juce::String&)> info, std::function<void()> done)
            : proc (p), selection (std::move (getSel)), onInfo (std::move (info)), onDone (std::move (done))
        {
            const char* ids[] = { "lvStrength", "lvWhat", "lvShape", "lvCplx", "lvRange" };
            const char* names[] = { "Stärke", "Was ändert sich", "Form", "Komplexität", "Grenzen" };
            for (int i = 0; i < 5; ++i)
            {
                auto* l = labels.add (new juce::Label ({}, juce::String::fromUTF8 (names[i])));
                l->setFont (juce::FontOptions (11.5f));
                l->setColour (juce::Label::textColourId, Design::C::textDim);
                addAndMakeVisible (l);
                auto* c = combos.add (new fk::StepComboBox());
                if (auto* prm = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (ids[i])))
                    c->addItemList (prm->choices, 1);
                addAndMakeVisible (c);
                atts.add (new juce::AudioProcessorValueTreeState::ComboBoxAttachment (proc.apvts, ids[i], *c));
            }
            make.setButtonText (juce::String::fromUTF8 ("VARIATION ERZEUGEN"));
            make.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff1f6b5c));
            make.onClick = [this] { if (onInfo) onInfo (proc.leadVariation (selection())); if (onDone) onDone(); };
            orig.setButtonText ("ORIGINAL");
            orig.onClick = [this] { if (onInfo) onInfo (proc.leadVariationOriginal()); if (onDone) onDone(); };
            addAndMakeVisible (make);
            addAndMakeVisible (orig);
            hint.setText (juce::String::fromUTF8 ("Jede Variation entsteht neu aus dem Original. Noten ausgewählt = nur diese ändern sich. Tonart und Skala bleiben."),
                          juce::dontSendNotification);
            hint.setFont (juce::FontOptions (11.0f));
            hint.setColour (juce::Label::textColourId, Design::C::textDim);
            hint.setJustificationType (juce::Justification::topLeft);
            addAndMakeVisible (hint);
            setSize (300, 5 * 46 + 100);
        }
        void resized() override
        {
            auto r = getLocalBounds().reduced (10);
            for (int i = 0; i < 5; ++i)
            {
                auto row = r.removeFromTop (46);
                labels[i]->setBounds (row.removeFromTop (18));
                combos[i]->setBounds (row.removeFromTop (24));
            }
            r.removeFromTop (6);
            auto b = r.removeFromTop (30);
            make.setBounds (b.removeFromLeft (170).reduced (0, 1));
            b.removeFromLeft (8);
            orig.setBounds (b.reduced (0, 1));
            r.removeFromTop (4);
            hint.setBounds (r);
        }
        FractalKeysProcessor& proc;
        std::function<std::vector<int>()> selection;
        std::function<void (const juce::String&)> onInfo;
        std::function<void()> onDone;
        juce::OwnedArray<juce::Label> labels;
        juce::OwnedArray<fk::StepComboBox> combos;
        juce::OwnedArray<juce::AudioProcessorValueTreeState::ComboBoxAttachment> atts;
        juce::TextButton make, orig;
        juce::Label hint;
    };
    auto panel = std::make_unique<Panel> (proc, [this] { return stepView.selection(); },
                                          [this] (const juce::String& t) { showInfo (t); },
                                          [this] { stepView.repaint(); });
    juce::CallOutBox::launchAsynchronously (std::move (panel), leadVaryButton.getBounds(), this);
}

// ======================= AKKORDE 2.0 / STERN-REISE 2.0 =======================
juce::File FractalKeysEditor::userFile (const juce::String& name) const
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("FractalKeys").getChildFile (name);
}

void FractalKeysEditor::chordHistoryStep (int dir)
{
    if (chordHist.isEmpty()) { showInfo (U ("Noch kein Verlauf – RANDOM drücken.")); return; }
    chordHistPos = juce::jlimit (0, chordHist.size() - 1, chordHistPos + dir);
    chordNav = true;
    proc.setProgression (FractalKeysProcessor::progressionFromString (chordHist[chordHistPos]));
    showInfo (U ("Verlauf ") + juce::String (chordHistPos + 1) + " / " + juce::String (chordHist.size()));
    repaint();
}

void FractalKeysEditor::chordFractalMenu()
{
    juce::PopupMenu m;
    m.addSectionHeader (U ("Akkordfolge aus einem mathematischen Muster – immer in deiner Skala"));
    for (int k = 0; k < psy::chordfx::NumFractals; ++k) m.addItem (1 + k, U (psy::chordfx::fractalNames()[(size_t) k]));
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&chordFractal), [this] (int r)
    {
        if (r <= 0) return;
        std::mt19937 rng ((uint32_t) juce::Time::getMillisecondCounter());
        proc.setProgression (psy::chordfx::fractalProgression (proc.currentKey(), r - 1, proc.value ("progColor"), rng));
        if (! proc.flag ("progOn")) if (auto* p = proc.apvts.getParameter ("progOn")) p->setValueNotifyingHost (1.0f);
        showInfo (U ("Fraktal: ") + U (psy::chordfx::fractalNames()[(size_t) (r - 1)]) + U (" – nochmal wählen = neue Variante."));
        resized();
    });
}

void FractalKeysEditor::chordTransformMenu()
{
    if (proc.getProgression().empty()) { showInfo (U ("Noch keine Akkordfolge – zuerst RANDOM, STIMMUNG oder FRAKTAL.")); return; }
    juce::PopupMenu m;
    m.addSectionHeader (U ("Folge verändern (gesperrte Akkorde bleiben) – < > geht zurück"));
    for (int k = 0; k < psy::chordfx::NumTransforms; ++k) m.addItem (1 + k, U (psy::chordfx::transformNames()[(size_t) k]));
    m.addSeparator();
    m.addItem (1001, U ("Halbe Geschwindigkeit (alle Akkorde doppelt so lang)"));
    m.addItem (1002, U ("Doppelte Geschwindigkeit (alle Akkorde halb so lang)"));
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (menuAnchor != nullptr ? menuAnchor : (juce::Component*) &chordTransform), [this] (int r)
    {
        if (r <= 0) return;
        if (r == 1001 || r == 1002)
        {
            auto p = proc.getProgression();
            if (psy::harmony::scaleLens (p, r == 1001 ? 2.0 : 0.5, proc.chordLenBeats()))
            {
                proc.setProgression (p);
                showInfo ((r == 1001 ? U ("Halbe Geschwindigkeit: jeder Akkord dauert doppelt so lang.")
                                     : U ("Doppelte Geschwindigkeit: jeder Akkord dauert halb so lang."))
                          + (proc.param ("progLenMode") != 0 ? U (" Hörbar im Längen-Modus „Pro Akkord“.") : juce::String()));
            }
            else
                showInfo (r == 1001 ? U ("Geht nicht: mindestens ein Akkord ist schon 4 Takte lang.")
                                    : U ("Geht nicht: mindestens ein Akkord ist schon so kurz wie möglich (¼ Takt) oder hat keine halbe Länge."));
            resized();
            return;
        }
        auto p = proc.getProgression();
        std::mt19937 rng ((uint32_t) juce::Time::getMillisecondCounter());
        psy::chordfx::transform (p, proc.currentKey(), r - 1, proc.value ("progCourage"), proc.value ("progColor"), rng);
        proc.setProgression (p);
        showInfo (U ("Transformiert: ") + U (psy::chordfx::transformNames()[(size_t) (r - 1)]));
        resized();
    });
}

void FractalKeysEditor::chordVarClick (int slot, bool menu)
{
    const juce::Identifier key ("progVar" + juce::String (slot));
    const auto stored = proc.apvts.state.getProperty (key).toString();
    const auto name = juce::String::charToString ((juce::juce_wchar) ('A' + slot));
    auto save = [this, key, name]
    {
        const auto cur = proc.progressionString();
        if (cur.isEmpty()) { showInfo (U ("Noch keine Akkordfolge zum Speichern.")); return; }
        proc.apvts.state.setProperty (key, cur, nullptr);
        showInfo (U ("Variante ") + name + U (" gespeichert (wird mit dem Projekt gesichert)."));
        resized();
    };
    if (menu)
    {
        juce::PopupMenu m;
        m.addItem (1, U ("Aktuelle Folge als ") + name + U (" speichern"));
        m.addItem (2, U ("Variante ") + name + U (" löschen"), stored.isNotEmpty());
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&chordVar[slot]), [this, key, name, save] (int r)
        {
            if (r == 1) save();
            if (r == 2) { proc.apvts.state.removeProperty (key, nullptr); showInfo (U ("Variante ") + name + U (" gelöscht.")); resized(); }
        });
        return;
    }
    if (stored.isEmpty()) { save(); return; }
    proc.setProgression (FractalKeysProcessor::progressionFromString (stored));
    showInfo (U ("Variante ") + name + U (" geladen – A/B/C/D anklicken zum Vergleichen."));
    resized();
}

void FractalKeysEditor::moodMenuShow()
{
    juce::PopupMenu m;
    m.addSectionHeader (U ("Stimmung – passt immer zu deiner Skala"));
    for (int i = 0; i < (int) psy::harmony::moods().size(); ++i) m.addItem (1 + i, U (psy::harmony::moods()[(size_t) i].name));
    m.addSeparator();
    m.addSectionHeader (U ("Zufall mit einer bestimmten Bauweise"));
    for (int k = 0; k < psy::harmony::NumMethods; ++k) m.addItem (100 + k, U (psy::harmony::methodNames()[(size_t) k]));
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (menuAnchor != nullptr ? menuAnchor : (juce::Component*) &chordMoods), [this] (int r)
    {
        if (r >= 1 && r < 100)
        {
            proc.moodProgression (r - 1);
            showInfo (U ("Stimmung: ") + U (psy::harmony::moods()[(size_t) (r - 1)].name));
        }
        else if (r >= 100)
        {
            auto rs = proc.chordRandomSettings();
            rs.forceMethod = r - 100;
            std::mt19937 rng ((uint32_t) juce::Time::getMillisecondCounter());
            proc.setProgression (psy::harmony::generate (proc.currentKey(), rs, rng));
            showInfo (U ("Zufall: ") + U (psy::harmony::methodNames()[(size_t) (r - 100)]));
        }
        else return;
        if (! proc.flag ("progOn")) if (auto* p = proc.apvts.getParameter ("progOn")) p->setValueNotifyingHost (1.0f);
        repaint();
    });
}

void FractalKeysEditor::chordFavMenuShow()
{
    juce::PopupMenu m;
    juce::StringArray lines;
    lines.addLines (userFile ("Akkordfolgen.txt").loadFileAsString());
    lines.removeEmptyStrings();
    if (lines.isEmpty()) m.addItem (-1, U ("Noch keine Favoriten – FAV + speichert die laufende Folge"), false);
    for (int i = lines.size() - 1; i >= 0 && i >= lines.size() - 40; --i) m.addItem (1 + i, lines[i].upToFirstOccurrenceOf ("|", false, false));
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (menuAnchor != nullptr ? menuAnchor : (juce::Component*) &chordFavMenu), [this, lines] (int r)
    {
        if (r < 1 || r > lines.size()) return;
        proc.setProgression (FractalKeysProcessor::progressionFromString (lines[r - 1].fromFirstOccurrenceOf ("|", false, false)));
        if (! proc.flag ("progOn")) if (auto* p = proc.apvts.getParameter ("progOn")) p->setValueNotifyingHost (1.0f);
        showInfo (U ("Favorit geladen: ") + lines[r - 1].upToFirstOccurrenceOf ("|", false, false));
        repaint();
    });
}

void FractalKeysEditor::rememberTrip()
{
    const uint32_t seed = proc.jSeed.load();
    if (! jHist.empty() && jHist.back() == seed) return;
    jHist.push_back (seed);
    if (jHist.size() > 40) jHist.erase (jHist.begin());
    jHistPos = (int) jHist.size() - 1;
}

void FractalKeysEditor::tripHistoryStep (int dir)
{
    if (jHist.empty()) { showInfo (U ("Noch kein Verlauf – NEUE REISE drücken.")); return; }
    jHistPos = juce::jlimit (0, (int) jHist.size() - 1, jHistPos + dir);
    proc.jSeed = jHist[(size_t) jHistPos];
    proc.apvts.state.setProperty ("jSeed", (int) proc.jSeed.load(), nullptr);
    proc.journeyReload();
    showInfo (U ("Reise ") + juce::String (jHistPos + 1) + " / " + juce::String ((int) jHist.size()) + ": " + FractalKeysProcessor::journeyName (proc.jSeed.load()));
    resized(); repaint();
}

void FractalKeysEditor::tripFavMenuShow()
{
    juce::PopupMenu m;
    juce::StringArray lines;
    lines.addLines (userFile ("Reisen.txt").loadFileAsString());
    lines.removeEmptyStrings();
    if (lines.isEmpty()) m.addItem (-1, U ("Noch keine gemerkten Reisen – FAV + merkt die laufende"), false);
    for (int i = lines.size() - 1; i >= 0 && i >= lines.size() - 40; --i) m.addItem (1 + i, lines[i].upToFirstOccurrenceOf ("|", false, false));
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&jFavMenu), [this, lines] (int r)
    {
        if (r < 1 || r > lines.size()) return;
        const auto parts = juce::StringArray::fromTokens (lines[r - 1], "|", "");
        if (parts.size() < 2) return;
        proc.jSeed = (uint32_t) parts[1].getLargeIntValue();
        proc.apvts.state.setProperty ("jSeed", (int) proc.jSeed.load(), nullptr);
        if (parts.size() >= 3) if (auto* p = proc.apvts.getParameter ("journeyVar")) p->setValueNotifyingHost (p->convertTo0to1 (parts[2].getFloatValue()));
        proc.journeyReload();
        rememberTrip();
        showInfo (U ("Reise geladen: ") + parts[0]);
        resized(); repaint();
    });
}

// ======================= STIMMEN 2.0 =======================
void FractalKeysEditor::setVoiceUi (int u)
{
    voiceUi = juce::jlimit (0, 4, u);
    proc.apvts.state.setProperty ("vUi", voiceUi, nullptr);
    const char* hints[] = { "CREATIVE: Chaos, Dichte, max. Stimmen, Aktivität – DICE / MUTATE / EVOLVE. Für alle Einzelregler: ADVANCED.",
                            "ADVANCED · STIMMEN: jede Stimme einzeln (Art, Tempo, Länge, Oktave, Dichte, Chance, Chaos, Velocity, Kanal, Lock).",
                            "ADVANCED · DICHTE & HARMONIE: Pausen, Überlappung, Stille-Abschnitte – und wie stark die Stimmen aufeinander hören.",
                            "ADVANCED · EVOLUTION: wie oft und wie stark sich die Stimmen verändern, Gedächtnis für frühere Motive, mathematisches Verfahren.",
                            "ADVANCED · AKTIVITÄT & AUSDRUCK: welche Stimmen wann spielen, Rhythmus-Variation, Notenlänge, Velocity, Oktave." };
    showInfo (U (hints[voiceUi]));
    resized();
    repaint();
}

void FractalKeysEditor::voiceLfoMenu()
{
    struct T { const char* name; const char* id; };
    static const T targets[] = { { "Aktive Stimmen (max.)", "vgMax" }, { "Stimmen-Auswahl (Wechsel)", "vgRotate" }, { "Dichte", "vgDens" },
                                 { "Noten-Wahrscheinlichkeit", "vgNoteProb" }, { "Notenlänge", "vgGate" }, { "Velocity", "vgVel" },
                                 { "Oktave", "vgOct" }, { "Rhythmus", "vgRhythm" }, { "Mutation (Chaos)", "vgChaos" }, { "Harmonie", "vgHarm" } };
    juce::PopupMenu m;
    m.addSectionHeader (U ("LFO auf ein STIMMEN-Ziel legen"));
    int id = 1;
    std::vector<std::pair<int, juce::String>> map;
    for (auto& t : targets)
    {
        juce::PopupMenu sub;
        for (int L = 0; L < 4; ++L) { sub.addItem (id, proc.lfoName (L)); map.push_back ({ L, t.id }); ++id; }
        m.addSubMenu (U (t.name), sub);
    }
    juce::PopupMenu vp;
    for (int v = 1; v <= 5; ++v)
    {
        juce::PopupMenu sub;
        for (int L = 0; L < 4; ++L) { sub.addItem (id, proc.lfoName (L)); map.push_back ({ L, "v" + juce::String (v) + "Prob" }); ++id; }
        vp.addSubMenu (U ("Stimme ") + juce::String (v), sub);
    }
    m.addSubMenu (U ("Stimmen-Wahrscheinlichkeit"), vp);
    m.addSeparator();
    m.addItem (999, U ("Tipp: jeden Regler auch per LFO-Griff (unten rechts) ziehen"), false);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&voiceLfo), [this, map] (int r)
    {
        if (r < 1 || r > (int) map.size()) return;
        const auto& e = map[(size_t) (r - 1)];
        const int slot = proc.assignLfoToParam (e.first, e.second);
        auto* prm = proc.apvts.getParameter (e.second);
        showInfo (slot < 0 ? U ("Matrix ist voll (16 Plätze).")
                           : proc.lfoName (e.first) + U (" → ") + (prm != nullptr ? prm->getName (40) : e.second) + U ("  ·  Stärke: Alt + ziehen am Regler oder in der MATRIX"));
        repaint();
    });
}

// DICE mit Shift: auch Tempo, Länge, Dichte und Oktave der freien Stimmen würfeln (musikalische Bereiche)
void FractalKeysEditor::diceVoiceParams()
{
    auto& rnd = juce::Random::getSystemRandom();
    auto setP = [this] (const juce::String& id, float v)
    {
        if (auto* prm = proc.apvts.getParameter (id)) { prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 (v)); prm->endChangeGesture(); }
    };
    static const int rates[] = { 1, 3, 3, 5, 0, 4 };          // 1/8, 1/16, 1/16, 1/32, 1/4, 1/16 T
    static const int lens[] = { 4, 6, 8, 12, 16, 16, 24, 32 };
    for (int v = 1; v <= 5; ++v)
    {
        const juce::String p = "v" + juce::String (v);
        if (proc.flag ((p + "Lock").toRawUTF8())) continue;
        setP (p + "Rate", (float) rates[rnd.nextInt (6)]);
        setP (p + "Len", (float) lens[rnd.nextInt (8)]);
        setP (p + "Dens", 0.45f + 0.5f * rnd.nextFloat());
        setP (p + "Oct", (float) (rnd.nextInt (3) - 1));
    }
    proc.voicesReseed = true;
    showInfo (U ("DICE+: Motive und Regler der freien Stimmen neu gewürfelt (LOCK schützt)."));
}

void FractalKeysEditor::layoutMain (juce::Rectangle<int> area)
{
    if (page != 0) { showCtrl ("bassDiceFree", false); leadVaryButton.setVisible (false); }   // nur im Generator
    // KOSMOS · GEOMETRIE: zuerst ausblenden, die KOSMOS-Seite blendet sie wieder ein
    if (geometryView != nullptr) geometryView->setVisible (false);
    kosViewMuster.setVisible (false); kosViewGeo.setVisible (false);
    // KOSMOS-Spieler gehört nur auf die KOSMOS-Seite: beim Seitenwechsel immer zuerst ausblenden (die KOSMOS-Seite blendet ihn wieder ein)
    if (page != 1)
    {
        for (auto* id : { "mzRate", "mzDir", "mzFig", "mzRhy", "mzChaos", "mzEvo", "mzDens", "mzLen", "mzGate", "mzOct", "mzSwing", "mzVary", "kzThru",
                          "geoForm", "geoSym", "geoRot", "geoExp", "geoDist", "geoCplx", "geoEvo" }) showCtrl (id, false);
        kzDiceButton.setVisible (false);
        for (auto* c : std::initializer_list<juce::Component*> { &jNewTrip, &jWarp, &jPrev, &jNext, &jFav, &jFavMenu, &jTripName }) c->setVisible (false);
        kzPanel = {};
        kzInfo = {};
        kosmosPlayerShown = false;
    }

    const bool genView = (page == 0);
    static const char* chordIds[] = { "chordType", "chordSpread", "chordBass", "chordLead", "chordInv" };
    static const char* arpTopIds[] = { "arpMode", "arpOn", "latch", "arpRate", "arpOct", "arpGate", "arpTrans", "arpThru", "arpRetrig",
                                       "arpLaunchQ", "arpTrip", "arpDot", "arpHzMode", "arpHz", "arpShift", "arpRange", "arpChance",
                                       "arpRepeats", "arpOffset", "arpSteps" };
    static const char* patIds[]   = { "patAuto", "patRetrig", "liveEvolve", "patRate", "patOct", "swing", "rootFollow" };
    for (auto* id : chordIds) showCtrl (id, false);
    for (auto* id : { "progOn", "progThru", "progHear", "progFollow", "progRhythm", "progAuto", "progAutoBars", "progSurprise", "progColor", "progCourage",
                      "progTension", "progEvolve", "progChaos", "progVoicing", "progMelody", "progVColor", "progVWidth", "progVSmooth",
                      "progStyle", "progPedal", "progComplex", "progArc", "progRhyVar", "progMutStr", "progStrum", "progStrumDir",
                      "journeyVar", "journeyArc", "journeyMotif", "journeyEndless", "journeyHold", "mrBars", "mrArc", "mzVary" }) showCtrl (id, false);
    for (auto* id : chordPlusIds()) showCtrl (id, false);
    for (int t : { (int) FractalKeysProcessor::LayerStern, (int) FractalKeysProcessor::LayerTorus, (int) FractalKeysProcessor::LayerGeo,
                   (int) FractalKeysProcessor::LayerHelix, (int) FractalKeysProcessor::LayerReise })
        for (auto* suf : { "On", "Type", "Dens", "Pos" }) showCtrl (juce::String (FractalKeysProcessor::layerPrefix (t)) + suf, false);
    for (auto* c : std::initializer_list<juce::Component*> { &jNewTrip, &jWarp, &jPrev, &jNext, &jFav, &jFavMenu, &jTripName }) c->setVisible (false);
    for (auto* id : arpTopIds) showCtrl (id, false);
    for (auto* id : patIds)   showCtrl (id, genView);
    showCtrl ("bassHome", genView && proc.isBass());
    stepsSwitch.setVisible (false);
    arpMoreButton.setVisible (false);
    for (auto* c : std::initializer_list<juce::Component*> { &arpBankBox, &arpBankPrev, &arpBankNext, &arpShapePrev, &arpShapeNext, &arpPower })
        c->setVisible (false);
    panelChords = panelArp = panelPattern = {};
    for (auto& r : arpPanels) r = {};
    static const char* dlgIds[] = { "dlgMode", "dlgType", "dlgLen", "dlgRate", "dlgClean", "dlgChaos", "dlgEvolve", "dlgOct",
                                    "dlgPath", "dlgPathLen", "dlgDist", "dlgFreeze", "dlgThru", "dlgThruCv", "dlgExport", "dlgTwoTracks" };
    for (auto* id : dlgIds) showCtrl (id, false);
    for (auto* c : std::initializer_list<juce::Component*> { &dlgNew, &dialogView }) c->setVisible (page == 3);
    dlgPower.setVisible (false);
    for (auto* c : std::initializer_list<juce::Component*> { &voicesView }) c->setVisible (page == 4);
    voicesPower.setVisible (false);
    voicesNew.setVisible (false);
    for (auto* c : std::initializer_list<juce::Component*> { &voiceDice, &voiceMutate, &voiceEvolve, &voiceReset, &voiceLfo, &voiceNet,
                                                             &voiceModeBtn[0], &voiceModeBtn[1], &voiceSubTabs[0], &voiceSubTabs[1], &voiceSubTabs[2], &voiceSubTabs[3] })
        c->setVisible (false);
    for (auto* id : { "vgRateMul", "vgMode", "vgSeg", "vgMax", "vgRotate", "vgChaos", "vgDens", "vgRest", "vgNoteProb", "vgOverlap", "vgSilence", "vgDensEvo",
                      "vgHarm", "vgTension", "vgEvoSpeed", "vgMutProb", "vgComplex", "vgRepeat", "vgVariation", "vgMemory", "vgRecursion", "vgMethod",
                      "vgRhythm", "vgGate", "vgVel", "vgOct" }) showCtrl (id, false);
    for (auto& r : voicePanels) r = {};
    for (int v = 1; v <= 5; ++v)
        for (auto* suf : { "On", "Type", "Rate", "Iv", "Len", "Oct", "Dens", "Prob", "Chaos", "Vel", "Ch", "Mute", "Solo" })
            showCtrl ("v" + juce::String (v) + suf, false);
    for (int v = 1; v <= 5; ++v) showCtrl ("v" + juce::String (v) + "Lock", false);
    showCtrl ("voicesThru", false);
    showCtrl ("vTracks", false);
    for (int i = 1; i <= 4; ++i)
    {
        showCtrl ("lfo" + juce::String (i) + "Rate", false);
        for (auto& suf : FractalKeysProcessor::lfoParamSuffixes()) showCtrl ("lfo" + juce::String (i) + suf, false);
    }
    for (auto* id : { "hostSync", "freeBpm", "arpStable", "lfoRateAll", "lfoSpread", "modDepthAll", "modSlew" }) showCtrl (id, false);
    for (const auto& id : genCtrlIds()) showCtrl (id, false);
    for (int k = 0; k < 4; ++k) for (auto* b : { &gOnBtn[k], &gMuteBtn[k], &gSoloBtn[k], &gEditBtn[k] }) b->setVisible (false);
    for (auto* c : std::initializer_list<juce::Component*> { &genMasterBtn, &genDiceBtn, &genGlobalBtn, &abBtn, &abNewBtn, &abPrevBtn, &abNextBtn,
                                                             &abAcceptBtn, &abDiscardBtn, &abOrigBtn, &abLabel }) c->setVisible (false);
    genRoll.setVisible (false);
    for (auto& c : genCards) c->setVisible (false);
    for (auto* c : std::initializer_list<juce::Component*> { &genBackBtn, &gMuteDetail, &gSoloDetail }) c->setVisible (false);
    for (auto& r : genPanels) r = {};
    for (auto& sc : lfoScopes) sc->setVisible (false);
    for (auto& mr : matrixRows) mr->setVisible (false);
    for (auto& r : lfoCards) r = {};
    matrixPanel = {};
    for (auto& r : dlgPanels) r = {};

    if (genView)
    {
        // Pattern live: schmale Leiste über dem Generator
        panelPattern = area.removeFromTop (112);
        auto r = panelPattern.reduced (12, 8).withTrimmedTop (20);
        auto toggles = r.removeFromLeft (560);
        place ("patAuto", toggles.removeFromLeft (140).withTrimmedTop (22));
        place ("patRetrig", toggles.removeFromLeft (140).withTrimmedTop (22));
        showCtrl ("liveEvolve", false);   // „Entwicklung live“ ist jetzt Teil von VARIATIONEN
        place ("rootFollow", toggles.removeFromLeft (160).withTrimmedTop (22));   // 17.12.: Clip-Note in Cubase = Grundton
        place ("bassHome", toggles.removeFromLeft (140).withTrimmedTop (22));   // nur bei Bassline sichtbar
        place ("patRate", r.removeFromLeft (80));
        place ("patOct", r.removeFromLeft (80));
        place ("swing", r.removeFromLeft (80));
        // 26.12.: rechts daneben – Klaviatur (was gerade klingt) und Live-Memory
        r.removeFromLeft (14);
        auto live = r.withTrimmedTop (-14);
        genKeysLabel = live.removeFromTop (13);
        if (miniKeys != nullptr) miniKeys->setBounds (live.removeFromTop (36));
        live.removeFromTop (5);
        auto mrow = live.removeFromTop (26);
        memBarsBox.setBounds (mrow.removeFromLeft (92).reduced (0, 1));
        mrow.removeFromLeft (6);
        if (memoryBox != nullptr) memoryBox->setBounds (mrow);
    }
    else if (page == 3)
    {
        auto top = area.removeFromTop (178);
        dlgPanels[0] = top.removeFromLeft (top.getWidth() / 2 - 3);
        top.removeFromLeft (6);
        dlgPanels[1] = top;
        const int dm = proc.param ("dlgMode");
        {
            auto r = dlgPanels[0].reduced (12).withTrimmedTop (22);
            auto row = r.removeFromTop (28);
            dlgPower.setVisible (false);   // Seite = an (exklusive Module)
            dlgNew.setButtonText (dm == 1 ? U ("NEUE WEGE") : U ("NEU ANTWORTEN"));
            dlgNew.setBounds (row.removeFromLeft (130).reduced (0, 1));
            row.removeFromLeft (8);
            place (dm == 2 ? "dlgThruCv" : "dlgThru", row);
            r.removeFromTop (6);
            auto row2 = r.removeFromTop (46);
            place ("dlgMode", row2.removeFromLeft (190).withTrimmedRight (6));
            if (dm == 0) place ("dlgType", row2.removeFromLeft (200).withTrimmedRight (6));
            r.removeFromTop (6);
            auto row3 = r.removeFromTop (46);
            place ("dlgRate", row3.removeFromLeft (130).withTrimmedRight (6));
            if (dm == 0) place ("dlgLen", row3.removeFromLeft (130).withTrimmedRight (6));
            if (dm == 0) place ("dlgFreeze", row3.withTrimmedTop (20));
            for (auto* id : { "dlgMode", "dlgRate" }) showCtrl (id, true);
            showCtrl ("dlgThru", dm == 0);
            showCtrl ("dlgThruCv", dm == 2);
            for (auto* id : { "dlgType", "dlgLen", "dlgFreeze" }) showCtrl (id, dm == 0);
        }
        {
            auto r = dlgPanels[1].reduced (12).withTrimmedTop (22);
            auto row = r.removeFromTop (84);
            std::vector<const char*> ks { "dlgChaos" };
            if (dm == 0) { ks.push_back ("dlgClean"); ks.push_back ("dlgEvolve"); }
            if (dm == 1) { ks.push_back ("dlgPath"); ks.push_back ("dlgPathLen"); ks.push_back ("dlgDist"); }
            ks.push_back ("dlgOct");
            for (auto* id : ks) { place (id, row.removeFromLeft (92)); showCtrl (id, true); }
            // Export der Antwort-Seite: nur du / nur Antwort / beides (1 oder 2 Spuren) – gilt auch fürs Ziehen
            auto ex = r.removeFromTop (46);
            if (dm == 0)
            {
                place ("dlgExport", ex.removeFromLeft (230).withTrimmedRight (8));
                place ("dlgTwoTracks", ex.withTrimmedTop (18).withHeight (26));
            }
            showCtrl ("dlgExport", dm == 0);
            showCtrl ("dlgTwoTracks", dm == 0 && proc.param ("dlgExport") == 2);
        }
    }
    else if (page == 4 || page == 1)
    {
    }
    area.removeFromTop (8);

    // ---- Unten: Generator (Seite GENERATOR) oder Arp-Sequenzer (Seite ARP) ----
    for (auto* c : std::initializer_list<juce::Component*> { &catButtons[0], &catButtons[1], &catButtons[2], &diceButton, &expertButton, &rhythmButton,
                                                             &notesButton, &varyButton, &backButton, &fwdButton, &historyLabel,
                                                             &lockButton, &unlockButton, &clearButton, &sliceButton, &stepView, &glitchButton, &flatButton, &transformButton, &intervalButton,
                                                             &velMinSlider, &velMaxSlider, &velRandomButton, &velAccentToggle, modifierPanel.get(), &patternSwitch })
        c->setVisible (genView);
    for (auto* c : std::initializer_list<juce::Component*> { &curveButton, &cubeButton, &memBarsBox, miniKeys.get(), memoryBox.get() }) c->setVisible (genView);   // 26.12.
    toneDiceButton.setVisible (false); toneDiceBox.setVisible (false);
    if (cubeView != nullptr) cubeView->setVisible (genView && cubeOpen);
    curveButton.setToggleState (proc.flag ("pcOn"), juce::dontSendNotification);
    cubeButton.setToggleState (cubeOpen, juce::dontSendNotification);
    const bool leadView = genView && juce::roundToInt (proc.apvts.getRawParameterValue ("cat")->load()) == 0;
    for (auto* c : { &swapButton, &splitButton, &mergeButton }) c->setVisible (leadView);
    if (leadCircle != nullptr) leadCircle->setVisible (leadView);   // 18.12.: KREIS nur im LEAD
    const bool bassView = genView && juce::roundToInt (proc.apvts.getRawParameterValue ("cat")->load()) == 1;
    fillButton.setVisible (bassView);
    evolveButton.setVisible (bassView);
    libraryBox.setVisible (bassView);
    libFolderButton.setVisible (bassView);
    rhythmButton.setVisible (genView && ! leadView);
    varyButton.setVisible (genView && ! leadView);
    arpView.setVisible (false);
    dragBox.setVisible (true);
    saveButton.setVisible (true);
    if (page == 4)
    {
        panelGen = area;
        auto a = panelGen.reduced (12).withTrimmedTop (24);
        statusLabel.setBounds (panelGen.getRight() - 290, panelGen.getY() + 6, 270, 22);
        // Kopfzeile: Power · DICE · MUTATE · EVOLVE · RESET · LFO-Ziele … CREATIVE | ADVANCED
        auto head = a.removeFromTop (32);
        voicesPower.setVisible (false);   // Seite = an (exklusive Module)
        head.removeFromLeft (8);
        voiceDice.setBounds (head.removeFromLeft (124).reduced (0, 1));
        head.removeFromLeft (6);
        for (auto* b : { &voiceMutate, &voiceEvolve, &voiceReset }) { b->setBounds (head.removeFromLeft (84).reduced (0, 1)); head.removeFromLeft (4); }
        head.removeFromLeft (6);
        voiceLfo.setBounds (head.removeFromLeft (118).reduced (0, 1));
        auto mb = head.removeFromRight (220);
        for (int i = 0; i < 2; ++i)
        {
            voiceModeBtn[i].setBounds (mb.removeFromLeft (110).reduced (1, 1));
            voiceModeBtn[i].setToggleState (i == 0 ? voiceUi == 0 : voiceUi > 0, juce::dontSendNotification);
            voiceModeBtn[i].setVisible (true);
        }
        head.removeFromRight (8);
        place ("voicesThru", head.removeFromRight (190).withTrimmedTop (4));
        showCtrl ("voicesThru", true);
        for (auto* c : std::initializer_list<juce::Component*> { &voiceDice, &voiceMutate, &voiceEvolve, &voiceReset, &voiceLfo }) c->setVisible (true);
        a.removeFromTop (6);
        auto right = a.removeFromRight (150);
        dragBox.setBounds (right.removeFromTop (76));
        right.removeFromTop (4);
        saveButton.setBounds (right.removeFromTop (28));
        right.removeFromTop (4);
        place ("expLoops", right.removeFromTop (46));
        showCtrl ("expLoops", true);
        place ("vTracks", right.removeFromTop (26));
        showCtrl ("vTracks", true);
        right.removeFromTop (10);
        place ("vgRateMul", right.removeFromTop (46));   // gemeinsames Tempo – in jeder Ansicht sichtbar
        showCtrl ("vgRateMul", true);
        a.removeFromRight (8);
        if (voiceUi > 0)
        {
            auto tabs = a.removeFromTop (28);
            const int tw = std::min (190, tabs.getWidth() / 4);
            for (int i = 0; i < 4; ++i)
            {
                voiceSubTabs[i].setBounds (tabs.removeFromLeft (tw).reduced (2, 1));
                voiceSubTabs[i].setToggleState (voiceUi == i + 1, juce::dontSendNotification);
                voiceSubTabs[i].setVisible (true);
            }
            a.removeFromTop (6);
        }
        if (voiceUi != 1)
        {
            // Oben: Regler (je nach Ansicht) + Stimmen-Netz; unten: die 5 Stimmen
            auto top = a.removeFromTop (voiceUi == 0 ? 250 : 236);
            a.removeFromTop (8);
            voicePanels[0] = top.removeFromLeft (420);
            top.removeFromLeft (8);
            voiceNet.setBounds (top);
            voiceNet.setVisible (true);
            auto r = voicePanels[0].reduced (10, 6).withTrimmedTop (20);
            std::vector<const char*> combos, knobs;
            if (voiceUi == 0) { combos = { "vgMode", "vgSeg" };   knobs = { "vgChaos", "vgDens", "vgMax", "vgHarm", "vgEvoSpeed", "vgRest", "vgTension", "vgVariation" }; }
            if (voiceUi == 2) { combos = {};                       knobs = { "vgDens", "vgRest", "vgNoteProb", "vgOverlap", "vgSilence", "vgDensEvo", "vgHarm", "vgTension" }; }
            if (voiceUi == 3) { combos = { "vgMethod" };           knobs = { "vgEvoSpeed", "vgMutProb", "vgComplex", "vgRepeat", "vgVariation", "vgMemory", "vgRecursion", "vgChaos" }; }
            if (voiceUi == 4) { combos = { "vgMode", "vgSeg" };   knobs = { "vgMax", "vgRotate", "vgRhythm", "vgGate", "vgVel", "vgOct" }; }
            if (! combos.empty())
            {
                auto cr = r.removeFromTop (46);
                const int cw = cr.getWidth() / (int) combos.size();
                for (auto* id : combos) { place (id, cr.removeFromLeft (cw).withTrimmedRight (8)); showCtrl (id, true); }
                r.removeFromTop (4);
            }
            const int kw = r.getWidth() / 4;
            const int rows = ((int) knobs.size() + 3) / 4;
            const int rh = std::min (88, r.getHeight() / std::max (1, rows));
            for (int k = 0; k < (int) knobs.size(); ++k)
            {
                if (k % 4 == 0 && k > 0) r.removeFromTop (rh);
                place (knobs[(size_t) k], juce::Rectangle<int> (r.getX() + kw * (k % 4), r.getY(), kw, rh).reduced (4, 0));
                showCtrl (knobs[(size_t) k], true);
            }
            // Stimmen: An · Lock · Mute · Solo + Spuren
            const int laneH = a.getHeight() / 5;
            voicesView.setBounds (a.withTrimmedLeft (262));
            for (int v = 1; v <= 5; ++v)
            {
                const juce::String p = "v" + juce::String (v);
                auto lane = a.removeFromTop (laneH).withWidth (256).reduced (0, 2);
                auto c1 = lane.removeFromLeft (94).withSizeKeepingCentre (94, 24);
                place (p + "On", c1);
                auto c2 = lane.withSizeKeepingCentre (lane.getWidth(), 24);
                place (p + "Lock", c2.removeFromLeft (54));
                place (p + "Mute", c2.removeFromLeft (54));
                place (p + "Solo", c2.removeFromLeft (54));
                for (auto* suf : { "On", "Lock", "Mute", "Solo" }) showCtrl (p + suf, true);
            }
        }
        else
        {
        // ADVANCED · STIMMEN: alle Einzelregler wie bisher (+ Lock)
        const int laneH = a.getHeight() / 5;
        auto viewArea = a.withTrimmedLeft (772);
        voicesView.setBounds (viewArea);
        for (int v = 1; v <= 5; ++v)
        {
            const juce::String p = "v" + juce::String (v);
            auto lane = a.removeFromTop (laneH).withWidth (768).reduced (0, 2);
            auto col = lane.removeFromLeft (84);
            auto c0 = col.withTrimmedTop (std::max (0, laneH / 2 - 50));
            place (p + "On", c0.removeFromTop (24));
            place (p + "Lock", c0.removeFromTop (22));
            place (p + "Mute", c0.removeFromTop (22));
            place (p + "Solo", c0.removeFromTop (22));
            showCtrl (p + "Mute", true); showCtrl (p + "Solo", true); showCtrl (p + "Lock", true);
            auto combos = lane.removeFromLeft (230);
            auto c1 = combos.removeFromTop (46);
            place (p + "Type", c1.removeFromLeft (140).withTrimmedRight (4));
            place (p + "Rate", c1.withTrimmedRight (4));
            const bool par = proc.voiceSettings (v - 1).type == psy::voices::Parallel;
            if (par) place (p + "Iv", combos.removeFromTop (46).withWidth (140));
            for (auto* suf : { "On", "Type", "Rate", "Len", "Oct", "Dens", "Prob", "Chaos" }) showCtrl (p + suf, true);
            showCtrl (p + "Iv", par);
            for (auto* suf : { "Len", "Oct", "Dens", "Prob", "Chaos", "Vel", "Ch" }) place (p + suf, lane.removeFromLeft (64).withHeight (std::min (84, laneH - 4)));
            showCtrl (p + "Vel", true); showCtrl (p + "Ch", true);
        }
        }
        for (int i = 0; i < 3; ++i) subTabs[i].setVisible (false);
        static const char* musterIds2[] = { "arpMuster", "musterRay", "musterMessiaen", "musterPole", "musterMode", "progOn", "chordLen" };
        for (auto* id : musterIds2) showCtrl (id, false);
        for (auto* id : { "journeyRate", "journeyMs", "journeyBars", "journeyOct", "journeySoft", "journeyChaos", "journeyEvolve",
                          "helixMode", "helixDir", "helixRate", "helixRateB", "helixOct", "helixInt", "helixProb", "helixRep", "helixDens",
                          "helixGate", "helixSwing", "helixVel", "helixRProb", "helixOctA", "helixOctB", "helixIntB", "helixTwoTracks" }) showCtrl (id, false);
        for (auto& b : chapterButtons) b.setVisible (false);
        jDiceButton.setVisible (false);
    hDiceButton.setVisible (false);
        hDiceButton.setVisible (false);
        musterView.setVisible (false); chordWheel.setVisible (false); progStrip.setVisible (false); dialogView.setVisible (false);
        for (auto* b : { &plrButtons[0], &plrButtons[1], &plrButtons[2], &progBack, &progClear, &wheelToggle }) b->setVisible (false);
        static const char* allGenIds[] = { "genRhythm", "genComplex", "genPhrase", "genLength", "genStructure", "genTone", "genRoll",
                                           "genEnding", "genEvolve", "genFill", "genFillWhere", "genContour",
                                           "genStaccato", "genDensity", "genRange", "genLowOct", "genJump", "genAnchor",
                                           "genTension", "genFillLen", "genVelRand", "genAccent", "genGateRand", "genLegato", "genMotif",
                                           "genLevel", "genAnswer", "genBar2", "genShift", "genRatchet", "genGlide", "genBassTone", "genNoteAmt", "lvAmount" };
        for (auto* id : allGenIds) showCtrl (id, false);
        return;
    }
    if (page == 3)
    {
        panelGen = area;
        auto a = panelGen.reduced (12).withTrimmedTop (20);
        auto side = a.removeFromRight (150);
        a.removeFromRight (10);
        dragBox.setBounds (side.removeFromTop (76));
        side.removeFromTop (4);
        saveButton.setBounds (side.removeFromTop (28));
        dialogView.setBounds (a);
        static const char* hideGen[] = { "expLoops" };
        for (auto* id : hideGen) showCtrl (id, false);
        for (int i = 0; i < 3; ++i) subTabs[i].setVisible (false);
        static const char* musterIds2[] = { "arpMuster", "musterRay", "musterMessiaen", "musterPole", "musterMode", "progOn", "chordLen" };
        for (auto* id : musterIds2) showCtrl (id, false);
        for (auto* id : { "journeyRate", "journeyMs", "journeyBars", "journeyOct", "journeySoft", "journeyChaos", "journeyEvolve",
                          "helixMode", "helixDir", "helixRate", "helixRateB", "helixOct", "helixInt", "helixProb", "helixRep", "helixDens",
                          "helixGate", "helixSwing", "helixVel", "helixRProb", "helixOctA", "helixOctB", "helixIntB", "helixTwoTracks" }) showCtrl (id, false);
        for (auto& b : chapterButtons) b.setVisible (false);
        jDiceButton.setVisible (false);
    hDiceButton.setVisible (false);
        hDiceButton.setVisible (false);
        musterView.setVisible (false); chordWheel.setVisible (false); progStrip.setVisible (false);
        for (auto* b : { &plrButtons[0], &plrButtons[1], &plrButtons[2], &progBack, &progClear, &wheelToggle }) b->setVisible (false);
        static const char* allGenIds[] = { "genRhythm", "genComplex", "genPhrase", "genLength", "genStructure", "genTone", "genRoll",
                                           "genEnding", "genEvolve", "genFill", "genFillWhere", "genContour",
                                           "genStaccato", "genDensity", "genRange", "genLowOct", "genJump", "genAnchor",
                                           "genTension", "genFillLen", "genVelRand", "genAccent", "genGateRand", "genLegato", "genMotif",
                                           "genLevel", "genAnswer", "genBar2", "genShift", "genRatchet", "genGlide", "genBassTone", "genNoteAmt", "lvAmount" };
        for (auto* id : allGenIds) showCtrl (id, false);
        statusLabel.setBounds (panelGen.getRight() - 290, panelGen.getY() + 6, 270, 22);
        return;
    }
    showCtrl ("expEvolve", genView);

    // ---- Generator ----
    panelGen = area;
    static const char* musterIds[] = { "arpMuster", "musterRay", "musterMessiaen", "musterPole", "musterMode" };
    static const char* chordIdsB[] = { "progOn", "chordLen" };
    for (int i = 0; i < 3; ++i) subTabs[i].setVisible (false);
    for (auto* id : musterIds) showCtrl (id, page == 1);
    for (auto* id : { "journeyRate", "journeyMs", "journeyBars", "journeyOct", "journeySoft", "journeyChaos", "journeyEvolve",
                          "helixMode", "helixDir", "helixRate", "helixRateB", "helixOct", "helixInt", "helixProb", "helixRep", "helixDens",
                          "helixGate", "helixSwing", "helixVel", "helixRProb", "helixOctA", "helixOctB", "helixIntB", "helixTwoTracks" }) showCtrl (id, false);
    for (auto& b : chapterButtons) b.setVisible (false);
    jDiceButton.setVisible (false);
    hDiceButton.setVisible (false);
    for (auto* id : chordIdsB) showCtrl (id, false);
    musterView.setVisible (page == 1);
    chordWheel.setVisible (false);
    progStrip.setVisible (false);
    for (auto* b : { &plrButtons[0], &plrButtons[1], &plrButtons[2], &progBack, &progClear, &wheelToggle }) b->setVisible (false);
    static const char* kzIds[] = { "mzRate", "mzDir", "mzFig", "mzRhy", "mzChaos", "mzEvo", "mzDens", "mzLen", "mzGate", "mzOct", "mzSwing", "kzThru",
                                   "geoForm", "geoSym", "geoRot", "geoExp", "geoDist", "geoCplx", "geoEvo" };
    for (auto* id : kzIds) showCtrl (id, false);
    kzDiceButton.setVisible (false);
    kzPanel = {};
    kzInfo = {};
    kzLeftCol = kzLayerRect = {};
    kosmosPlayerShown = false;
    if (! genView)
    {
        auto a = panelGen.reduced (12).withTrimmedTop (28);
        statusLabel.setBounds (panelGen.getRight() - 290, panelGen.getY() + 6, 270, 22);
        auto side = a.removeFromRight (150);
        a.removeFromRight (10);
        dragBox.setBounds (side.removeFromTop (76));
        side.removeFromTop (4);
        saveButton.setBounds (side.removeFromTop (28));
        side.removeFromTop (4);
        place ("expLoops", side.removeFromTop (46));
        static const char* allGenIds[] = { "genRhythm", "genComplex", "genPhrase", "genLength", "genStructure", "genTone", "genRoll",
                                           "genEnding", "genEvolve", "genFill", "genFillWhere", "genContour",
                                           "genStaccato", "genDensity", "genRange", "genLowOct", "genJump", "genAnchor",
                                           "genTension", "genFillLen", "genVelRand", "genAccent", "genGateRand", "genLegato", "genMotif",
                                           "genLevel", "genAnswer", "genBar2", "genShift", "genRatchet", "genGlide", "genBassTone", "genNoteAmt", "lvAmount" };
        for (auto* id : allGenIds) showCtrl (id, false);

        if (page == 1)
        {
            // Umschalter MUSTER | GEOMETRIE über dem KOSMOS-Bereich
            {
                auto full = panelGen.reduced (12).withTrimmedTop (28);
                auto sw = full.removeFromTop (26);
                kosViewMuster.setBounds (sw.removeFromLeft (120));
                sw.removeFromLeft (6);
                kosViewGeo.setBounds (sw.removeFromLeft (120));
                kosViewMuster.setToggleState (! kosShowGeo, juce::dontSendNotification);
                kosViewGeo.setToggleState (kosShowGeo, juce::dontSendNotification);
                kosViewMuster.setVisible (true); kosViewGeo.setVisible (true);
                kosViewMuster.toFront (false); kosViewGeo.toFront (false);
                full.removeFromTop (6);
                if (kosShowGeo)
                {
                    for (auto* id : { "arpMuster", "musterRay", "musterMessiaen", "musterPole", "musterMode", "expLoops" }) showCtrl (id, false);
                    musterView.setVisible (false);
                    dragBox.setVisible (false); saveButton.setVisible (false);
                    geometryView->setBounds (full);
                    geometryView->setVisible (true);
                    geometryView->toFront (false);
                    return;
                }
                a.removeFromTop (32);
            }
            dragBox.setVisible (true); saveButton.setVisible (true);
            const bool reise = proc.journeyActive();
            const int mu = proc.param ("arpMuster");
            const bool helix = mu == (int) psy::Muster::Helix;
            const bool kreise = mu == (int) psy::Muster::KosmosReise;
            const bool klassisch = mu == (int) psy::Muster::Klassisch;
            const int hm = proc.param ("helixMode");
            // KOSMOS-SPIELER: eigene Regler für alle Muster außer Stern-Reise / Helix-Modi mit eigenem Motor
            const bool geom = mu == (int) psy::Muster::Geometrie;
            if (geom)
            {
                // GEOMETRIE: zwei Regler-Reihen – die Form (Rotation … Evolution) und das Spiel (Tempo … Swing)
                kosmosPlayerShown = true;
                kzPanel = a.removeFromBottom (214);
                a.removeFromBottom (8);
                auto k = kzPanel.reduced (10, 6).withTrimmedTop (20);
                auto rowA = k.removeFromTop (84);
                const char* formKnobs[] = { "geoRot", "geoExp", "geoDist", "geoCplx", "geoEvo" };
                const int kwA = std::min (96, rowA.getWidth() / 7);
                for (auto* id : formKnobs) { place (id, rowA.removeFromLeft (kwA).reduced (3, 0)); showCtrl (id, true); }
                rowA.removeFromLeft (10);
                place ("geoSym", rowA.removeFromLeft (150).withSizeKeepingCentre (150, 46));
                showCtrl ("geoSym", true);
                rowA.removeFromLeft (10);
                kzDiceButton.setButtonText (U ("NEUES MOTIV"));
                kzDiceButton.setBounds (rowA.removeFromLeft (140).withSizeKeepingCentre (140, 30));
                kzDiceButton.setVisible (true);
                k.removeFromTop (6);
                const char* playKnobs[] = { "mzRate", "mzChaos", "mzDens", "mzLen", "mzGate", "mzOct", "mzSwing" };
                const int kwB = k.getWidth() / 7;
                for (auto* id : playKnobs) { place (id, k.removeFromLeft (kwB).reduced (3, 0)); showCtrl (id, true); }
            }
            else if (! reise && ! (helix && hm != psy::helix::Spiral))
            {
                kosmosPlayerShown = true;
                kzPanel = a.removeFromBottom (166);
                a.removeFromBottom (8);
                auto k = kzPanel.reduced (10, 6).withTrimmedTop (20);
                auto row1 = k.removeFromTop (46);
                kzDiceButton.setButtonText (kreise ? U ("NEUE REISE") : U ("NEUES MOTIV"));
                kzDiceButton.setBounds (row1.removeFromRight (130).withTrimmedTop (16).reduced (0, 1));
                row1.removeFromRight (10);
                // in der Kosmos-Reise wählt jedes Kapitel Richtung/Figur/Rhythmus selbst -> diese Auswahl ausblenden
                if (! kreise)
                {
                    const int cw = row1.getWidth() / 3;
                    for (auto* id : { "mzDir", "mzFig", "mzRhy" }) { place (id, row1.removeFromLeft (cw).withTrimmedRight (8)); showCtrl (id, true); }
                }
                else
                {
                    place ("mrBars", row1.removeFromLeft (180).withTrimmedRight (8));
                    showCtrl ("mrBars", true);
                }
                k.removeFromTop (6);
                std::vector<const char*> knobs { "mzRate", "mzChaos", "mzEvo", "mzDens", "mzLen", "mzGate", "mzOct", "mzSwing" };
                knobs.push_back (kreise ? "mrArc" : "mzVary");
                const int kw = k.getWidth() / (int) knobs.size();
                for (auto* id : knobs) { place (id, k.removeFromLeft (kw).reduced (3, 0)); showCtrl (id, true); }
                kzDiceButton.setVisible (true);
            }
            // nur zeigen, was beim gewählten Muster hörbar etwas ändert
            showCtrl ("musterRay", false);   // ändert im Original-Klang nichts Hörbares
            showCtrl ("musterMessiaen", mu == (int) psy::Muster::Messiaen);
            showCtrl ("musterPole", ! reise && ! klassisch && ! kreise && ! geom);
            showCtrl ("musterMode", ! klassisch && ! helix && ! kreise && ! geom);
            for (auto* id : { "journeyRate", "journeyMs", "journeyBars", "journeyOct", "journeySoft", "journeyChaos", "journeyEvolve" }) showCtrl (id, reise);
            showCtrl ("journeyHold", false);
            for (auto* id : { "journeyVar", "journeyArc", "journeyMotif", "journeyEndless" }) showCtrl (id, reise);   // Reise 2.0: freiwillig, 0 = Original
            for (auto& b : chapterButtons) b.setVisible (reise);
            jDiceButton.setVisible (reise);
            for (auto* c : std::initializer_list<juce::Component*> { &jNewTrip, &jWarp, &jPrev, &jNext, &jFav, &jFavMenu, &jTripName }) c->setVisible (false);
            auto left = a.removeFromLeft (250);
            a.removeFromLeft (10);
            kzLeftCol = left;                     // D3: Rahmen „MUSTER“ (nur Zeichnung)
            left = left.reduced (8, 0).withTrimmedTop (6);   // Abstand zum Rahmen
            // Phase 6: Akkord-Ebene (eingeklappt: nur der Schalter; an: Art, Dichte, Lage)
            auto placeLayer = [this] (int t, juce::Rectangle<int>& col)
            {
                const juce::String pre (FractalKeysProcessor::layerPrefix (t));
                kzLayerRect = col.removeFromTop (12);   // D3: Trennlinie vor der Akkord-Ebene (nur Zeichnung)
                place (pre + "On", col.removeFromTop (26));
                showCtrl (pre + "On", true);
                const bool on = proc.flag ((pre + "On").toRawUTF8());
                if (! on) return;
                place (pre + "Type", col.removeFromTop (46));
                auto row = col.removeFromTop (46);
                place (pre + "Dens", row.removeFromLeft (row.getWidth() / 2).withTrimmedRight (4));
                place (pre + "Pos", row);
                for (auto* suf : { "Type", "Dens", "Pos" }) showCtrl (pre + suf, true);
            };
            place ("arpMuster", left.removeFromTop (46));
            left.removeFromTop (6);
            if (reise)
            {
                // Stern-Reise wie im Original (Klassik): Länge, Tempo, Oktave, Chaos, NEU WÜRFELN, Entwickeln, Cluster weich, 7 Kapitel
                place ("journeyBars", left.removeFromTop (46));
                left.removeFromTop (6);
                auto kn = left.removeFromTop (84);
                place ("journeyRate", kn.removeFromLeft (92));
                if (proc.param ("journeyRate") >= 6) place ("journeyMs", kn.removeFromLeft (92));
                else { showCtrl ("journeyMs", false); place ("journeyOct", kn.removeFromLeft (92)); }
                left.removeFromTop (4);
                auto kc = left.removeFromTop (84);
                place ("journeyChaos", kc.removeFromLeft (92));
                if (proc.param ("journeyRate") >= 6) place ("journeyOct", kc.removeFromLeft (92));
                left.removeFromTop (4);
                jDiceButton.setBounds (left.removeFromTop (30).reduced (0, 1));
                left.removeFromTop (2);
                place ("journeyEvolve", left.removeFromTop (26));
                place ("journeySoft", left.removeFromTop (26));
                place ("musterMode", left.removeFromTop (46));
                placeLayer (FractalKeysProcessor::LayerReise, left);   // Akkord-Ebene der Stern-Reise
                auto chap = a.removeFromBottom (30);
                a.removeFromBottom (6);
                // Reise 2.0 über der Kapitel-Leiste: Vielfalt, Bogen, Leitmotiv, Endlos (alles 0/aus = Original-Klang)
                auto r2 = a.removeFromBottom (84);
                a.removeFromBottom (6);
                for (auto* id : { "journeyVar", "journeyArc", "journeyMotif" }) place (id, r2.removeFromLeft (92));
                place ("journeyEndless", r2.removeFromLeft (130).withSizeKeepingCentre (130, 26));
                const int cw = chap.getWidth() / psy::journey::classicChapters;
                for (int c = 0; c < psy::journey::numChapters; ++c)
                {
                    chapterButtons[c].setVisible (c < psy::journey::classicChapters);
                    if (c < psy::journey::classicChapters) chapterButtons[c].setBounds (chap.removeFromLeft (cw).reduced (2, 0));
                }
            }
            else if (helix)
            {
                // HELIX: Modus + Richtung/Tempo links, Regler-Reihe unter dem Bild
                place ("helixMode", left.removeFromTop (46));
                left.removeFromTop (6);
                std::vector<const char*> leftIds, knobs;
                if (hm == psy::helix::Pitch)    { leftIds = { "helixDir", "helixRate" }; knobs = { "helixOct", "helixInt", "helixProb", "helixRep", "helixDens", "helixGate", "helixSwing" }; }
                if (hm == psy::helix::Rhythmic) { leftIds = { "helixRate" };             knobs = { "helixGate", "helixSwing", "helixVel", "helixRep", "helixRProb", "helixProb" }; }
                if (hm == psy::helix::Dual)     { leftIds = { "helixRate", "helixRateB" }; knobs = { "helixOct", "helixInt", "helixOctA", "helixIntB", "helixOctB", "helixDens", "helixRep", "helixGate" }; }
                for (auto* id : leftIds) { place (id, left.removeFromTop (46)); left.removeFromTop (6); showCtrl (id, true); }
                if (hm == psy::helix::Dual) { place ("helixTwoTracks", left.removeFromTop (26)); showCtrl ("helixTwoTracks", true); }
                if (hm != psy::helix::Spiral)
                {
                    hDiceButton.setVisible (true);
                    hDiceButton.setBounds (left.removeFromTop (30).reduced (0, 2));
                    left.removeFromTop (6);
                }
                place ("musterPole", left.removeFromTop (26));
                place ("musterMode", left.removeFromTop (46));
                showCtrl ("helixMode", true);
                if (hm != psy::helix::Spiral) placeLayer (FractalKeysProcessor::LayerHelix, left);   // Spirale läuft über den KOSMOS-Spieler
                if (! knobs.empty())
                {
                    auto kr = a.removeFromBottom (84);
                    a.removeFromBottom (6);
                    const int kw = std::min (92, kr.getWidth() / (int) knobs.size());
                    for (auto* id : knobs) { place (id, kr.removeFromLeft (kw)); showCtrl (id, true); }
                }
            }
            else if (geom)
            {
                place ("geoForm", left.removeFromTop (46));
                showCtrl ("geoForm", true);
                left.removeFromTop (6);
                place ("kzThru", left.removeFromTop (26));
                showCtrl ("kzThru", true);
                placeLayer (FractalKeysProcessor::LayerGeo, left);
                kzInfo = left.removeFromTop (220).withTrimmedTop (10);
            }
            else
            {
                if (mu == (int) psy::Muster::Messiaen) { place ("musterMessiaen", left.removeFromTop (46)); left.removeFromTop (6); }
                if (! klassisch && ! kreise) { left.removeFromTop (4); place ("musterPole", left.removeFromTop (26)); }
                if (! klassisch && ! kreise) place ("musterMode", left.removeFromTop (46));
                left.removeFromTop (6);
                place ("kzThru", left.removeFromTop (26));
                showCtrl ("kzThru", kosmosPlayerShown);
                if (mu == (int) psy::Muster::Stern) placeLayer (FractalKeysProcessor::LayerStern, left);
                if (mu == (int) psy::Muster::Torus) placeLayer (FractalKeysProcessor::LayerTorus, left);
                kzInfo = left.removeFromTop (220).withTrimmedTop (10);
            }
            musterView.setBounds (a);
        }
        return;
    }
    {
        auto cats = panelGen.withTrimmedLeft (330).withHeight (34).reduced (0, 5).withWidth (480);
        const int cwid = cats.getWidth() / 3;
        for (int i = 0; i < 3; ++i) catButtons[i].setBounds (cats.removeFromLeft (cwid).reduced (3, 0));
        // 26.12.: rechts in der Titelzeile – Tonhöhen-Kurve und Zauberwürfel
        auto tr = panelGen.withHeight (34).reduced (0, 5).withTrimmedRight (12);
        cubeButton.setBounds (tr.removeFromRight (126));
        tr.removeFromRight (6);
        curveButton.setBounds (tr.removeFromRight (86));
    }
    auto g = panelGen.reduced (12).withTrimmedTop (24);

    auto buttons = g.removeFromTop (34);
    patternSwitch.setBounds (buttons.removeFromLeft (104).reduced (0, 4));   // 15.12.: PATTERN an/aus
    buttons.removeFromLeft (6);
    diceButton.setBounds (buttons.removeFromLeft (64).reduced (0, 2));
    showCtrl ("bassDiceFree", bassView);
    if (bassView)
    {
        buttons.removeFromLeft (2);
        place ("bassDiceFree", buttons.removeFromLeft (62).reduced (0, 4));
    }
    buttons.removeFromLeft (4);
    glitchButton.setVisible (! leadView);   // 15.12.: im Lead ausgeblendet (Bassline behält GLITCH)
    if (! leadView) glitchButton.setBounds (buttons.removeFromLeft (70).reduced (0, 2));
    fillButton.setVisible (bassView);
    if (bassView)
    {
        buttons.removeFromLeft (4);
        fillButton.setBounds (buttons.removeFromLeft (52).reduced (0, 2));
    }
    buttons.removeFromLeft (4);
    flatButton.setBounds (buttons.removeFromLeft (56).reduced (0, 2));
    leadVaryButton.setVisible (false);   // 15.12.: steckt jetzt im Regler VARIATION (Code bleibt)
    buttons.removeFromLeft (8);
    expertButton.setBounds (buttons.removeFromLeft (96).reduced (0, 2));
    buttons.removeFromLeft (6);
    for (auto* c : { &swapButton, &splitButton, &mergeButton, &notesButton, &rhythmButton, &varyButton }) c->setVisible (false);
    // Experten-Werkzeuge in einer eigenen, zweiten Zeile
    // 15.12.: VERWANDELN und INTERVALLE im Lead ausgeblendet (zu kompliziert; Code bleibt)
    transformButton.setVisible (expert && ! leadView);
    intervalButton.setVisible (expert && ! leadView);
    juce::Rectangle<int> ex;
    if (expert) ex = g.removeFromTop (32);
    if (expert && ! leadView)
    {
        transformButton.setBounds (ex.removeFromLeft (130).reduced (0, 2));
        ex.removeFromLeft (4);
        intervalButton.setBounds (ex.removeFromLeft (120).reduced (0, 2));
        intervalButton.setColour (juce::TextButton::buttonColourId, proc.flag ("ivOn") ? cyan.darker (0.4f) : panelHi);
        ex.removeFromLeft (8);
    }
    if (expert && leadView)
    {
        for (auto* c : { &swapButton, &splitButton, &mergeButton, &notesButton }) c->setVisible (true);
        swapButton.setBounds (ex.removeFromLeft (124).reduced (0, 2));
        ex.removeFromLeft (4);
        splitButton.setBounds (ex.removeFromLeft (66).reduced (0, 2));
        ex.removeFromLeft (4);
        mergeButton.setBounds (ex.removeFromLeft (112).reduced (0, 2));
        ex.removeFromLeft (4);
        notesButton.setBounds (ex.removeFromLeft (86).reduced (0, 2));
    }
    else if (expert)
    {
        for (auto* c : { &rhythmButton, &notesButton, &varyButton }) c->setVisible (true);
        rhythmButton.setBounds (ex.removeFromLeft (110).reduced (0, 2));
        ex.removeFromLeft (4);
        notesButton.setBounds (ex.removeFromLeft (90).reduced (0, 2));
        ex.removeFromLeft (4);
        varyButton.setBounds (ex.removeFromLeft (80).reduced (0, 2));
        if (bassView)
        {
            // 26.12.: Bassline – der Ton-Würfel sitzt in der Experten-Zeile (oben ist kein Platz)
            ex.removeFromLeft (10);
            toneDiceButton.setBounds (ex.removeFromLeft (104).reduced (0, 2));
            ex.removeFromLeft (4);
            toneDiceBox.setBounds (ex.removeFromLeft (122).reduced (0, 4));
            toneDiceButton.setVisible (true); toneDiceBox.setVisible (true);
        }
    }
    buttons.removeFromLeft (12);
    backButton.setBounds (buttons.removeFromLeft (40).reduced (0, 2));
    buttons.removeFromLeft (4);
    fwdButton.setBounds (buttons.removeFromLeft (40).reduced (0, 2));
    historyLabel.setVisible (false);   // Zähler „x von y“ vorerst ausgeblendet
    buttons.removeFromLeft (12);
    lockButton.setBounds (buttons.removeFromLeft (92).reduced (0, 2));
    buttons.removeFromLeft (4);
    unlockButton.setBounds (buttons.removeFromLeft (84).reduced (0, 2));
    buttons.removeFromLeft (4);
    clearButton.setBounds (buttons.removeFromLeft (70).reduced (0, 2));
    buttons.removeFromLeft (4);
    sliceButton.setBounds (buttons.removeFromLeft (76).reduced (0, 2));
    if (! bassView)
    {
        // 26.12.: Ton-Würfel (nur Tonhöhen) mit Art-Auswahl – im LEAD und in der Schnellen Melodie immer sichtbar
        buttons.removeFromLeft (10);
        toneDiceButton.setBounds (buttons.removeFromLeft (104).reduced (0, 2));
        buttons.removeFromLeft (4);
        toneDiceBox.setBounds (buttons.removeFromLeft (122).reduced (0, 4));
        toneDiceButton.setVisible (true); toneDiceBox.setVisible (true);
    }
    if (bassView)
    {
        buttons.removeFromLeft (4);
        evolveButton.setBounds (buttons.removeFromLeft (76).reduced (0, 2));
        buttons.removeFromLeft (10);
        libraryBox.setBounds (buttons.removeFromLeft (std::min (250, buttons.getWidth() - 80)).reduced (0, 3));
        buttons.removeFromLeft (4);
        libFolderButton.setBounds (buttons.removeFromLeft (72).reduced (0, 2));
    }
    statusLabel.setBounds (buttons);

    g.removeFromTop (expert ? 2 : 6);
    auto rollRow = g.removeFromTop (expert ? 228 : 262);
    auto side = rollRow.removeFromRight (196);   // 15.12.: breiter für den MIDI-Modifier
    rollRow.removeFromRight (10);
    stepView.setBounds (rollRow);
    noteInfo.setBounds (rollRow.getX(), rollRow.getBottom() + 1, rollRow.getWidth(), 18);
    if (cubeView != nullptr && cubeOpen)
    {
        // 26.12.: Zauberwürfel als Fenster über dem rechten Teil der Pianoroll (das Pattern links bleibt sichtbar)
        cubeView->setBounds (rollRow.getRight() - 150, rollRow.getY() - 2, 150 + 10 + 196, 356);
        cubeView->toFront (false);
    }
    // 15.12.: Velocity Min/Max/Random ausgeblendet – Velocity ist fest 100, Zufall macht jetzt der MIDI-Modifier (Code bleibt)
    for (auto* c : std::initializer_list<juce::Component*> { &velMinSlider, &velMaxSlider, &velRandomButton, &velAccentToggle }) c->setVisible (false);
    {
        // Velocity Min / Max / Random – rechts unter der Pianoroll (wie im Cubase Drum Rack)
        auto vr = juce::Rectangle<int> (rollRow.getRight() - 328, rollRow.getBottom() + 1, 328, 18);
        velMinSlider.setBounds (vr.removeFromLeft (68));
        vr.removeFromLeft (4);
        velMaxSlider.setBounds (vr.removeFromLeft (68));
        vr.removeFromLeft (4);
        velRandomButton.setBounds (vr.removeFromLeft (62));
        vr.removeFromLeft (6);
        velAccentToggle.setBounds (vr);
    }
    dragBox.setBounds (side.removeFromTop (50));
    side.removeFromTop (4);
    {
        // 15.12.: Speichern und Wiederholungen nebeneinander, darunter der MIDI-Modifier
        auto row = side.removeFromTop (40);
        saveButton.setBounds (row.removeFromLeft (92).withTrimmedTop (14));
        row.removeFromLeft (6);
        place ("expLoops", row);
    }
    side.removeFromTop (4);
    showCtrl ("expEvolve", ! leadView);   // Lead: Wiederholung/Antwort ist im Pattern
    if (! leadView) { place ("expEvolve", side.removeFromTop (22)); side.removeFromTop (2); }
    if (modifierPanel != nullptr) modifierPanel->setBounds (side.withBottom (side.getBottom() + 19));

    // ---- Regler je nach Kategorie ----
    const int cat = juce::roundToInt (proc.apvts.getRawParameterValue ("cat")->load());
    static const char* allGen[] = { "genRhythm", "genComplex", "genPhrase", "genLength", "genStructure", "genTone", "genRoll",
                                    "genEnding", "genEvolve", "genFill", "genFillWhere", "genContour",
                                    "genStaccato", "genDensity", "genRange", "genLowOct", "genJump", "genAnchor",
                                    "genTension", "genFillLen", "genVelRand", "genAccent", "genGateRand", "genLegato", "genMotif",
                                    "genLevel", "genAnswer", "genBar2", "genShift", "genRatchet", "genGlide", "genBassTone", "genNoteAmt", "lvAmount" };
    for (auto* id : allGen) showCtrl (id, false);

    std::vector<const char*> comboIds, toggleIds, knobIdList;
    if (cat == 1)        // BASSLINE
    {
        comboIds   = { "genRoll", "genBassTone", "genLength", "genBar2", "genFill", "genFillWhere" };
        toggleIds  = { "genEvolve" };
        knobIdList = { "genJump", "genShift", "genGlide", "genLegato", "genFillLen", "genLowOct", "genStaccato", "genGateRand" };
        setCtrlLabel ("genJump", U ("Melodie-Anteil"));
        setCtrlLabel ("genLegato", U ("Glide-Anteil"));
    }
    else if (cat == 2)   // SCHNELLE MELODIE
    {
        comboIds   = { "genLength", "genPhrase", "genStructure", "genContour" };
        toggleIds  = {};
        knobIdList = { "genNoteAmt", "genDensity", "genJump", "genTension", "genRange", "genLowOct", "genStaccato",
                       "genAccent", "genGlide", "genLegato" };
        setCtrlLabel ("genJump", U ("Sprünge"));
        setCtrlLabel ("genLegato", U ("Glide-Anteil"));
    }
    else                 // LEAD
    {
        comboIds   = { "genPhrase", "genLength", "genAnswer", "genTone" };
        toggleIds  = { "genEnding" };
        // 15.12.: nur was im Lead wirkt – Akzente und Längen-Zufall raus (Velocity/Länge macht der MIDI-Modifier)
        knobIdList = { "genLevel", "lvAmount", "genStaccato", "genJump", "genRange", "genLowOct", "genGlide", "genLegato" };
        setCtrlLabel ("genJump", U ("Sprünge"));
        setCtrlLabel ("genLegato", U ("Glide-Anteil"));
    }
    // 16.12.: im LEAD ist „Oktaven“ keine Töne-Auswahl mehr (Oktavsprünge macht der Variation-Regler)
    if (auto* tc = dynamic_cast<juce::ComboBox*> (ctrls["genTone"].comp.get()))
        tc->setItemEnabled (2, ! proc.isLead());

    g.removeFromTop (20);                    // Hinweiszeile unter dem Pattern
    genLowerTitle = g.removeFromTop (16);   // D3: Trennlinie mit Titel „RHYTHMUS & TÖNE“ (nur Zeichnung)
    auto combos = g.removeFromTop (46);
    const int cw = std::min (190, combos.getWidth() / 7);
    for (auto* id : comboIds)
    {
        const int w = juce::String (id).startsWith ("genFill") && juce::String (id) == "genFill" ? cw + 50 : cw;
        showCtrl (id, true);
        place (id, combos.removeFromLeft (w).withTrimmedRight (8));
    }
    for (auto* id : toggleIds)
    {
        showCtrl (id, true);
        place (id, combos.removeFromLeft (130).withTrimmedTop (18));
    }

    const int lowerTop = combos.getY();
    g.removeFromTop (10);
    auto knobs = g.removeFromTop (82);
    // 18.12.: im LEAD sitzt rechts der KREIS (Formen = Rhythmus, Ball-Fill); die Regler teilen sich den Platz links davon
    juce::Rectangle<int> circleRect;
    if (cat == 0 && leadCircle != nullptr && knobs.getWidth() >= 900)
    {
        circleRect = knobs.removeFromRight (268).withTop (lowerTop).withTrimmedLeft (10);
        combos.removeFromRight (268);
    }
    if (leadCircle != nullptr)
    {
        leadCircle->setVisible (leadCircle->isVisible() && ! circleRect.isEmpty());
        if (! circleRect.isEmpty()) leadCircle->setBounds (circleRect);
    }
    const int kw = std::min (96, knobs.getWidth() / std::max (1, (int) knobIdList.size()));
    for (auto* id : knobIdList)
    {
        showCtrl (id, true);
        place (id, knobs.removeFromLeft (kw));
    }
}

void FractalKeysEditor::refreshLibrary()
{
    libraryBox.clear (juce::dontSendNotification);
    libraryList = FractalKeysProcessor::libraryFiles();
    const auto root = FractalKeysProcessor::libraryFolder();
    juce::String lastGroup;
    for (int i = 0; i < libraryList.size(); ++i)
    {
        const auto& f = libraryList[i];
        const auto group = f.getParentDirectory().getRelativePathFrom (root);
        if (group != lastGroup) { libraryBox.addSectionHeading (group == "." ? root.getFileName() : group); lastGroup = group; }
        libraryBox.addItem (f.getFileNameWithoutExtension(), i + 1);
    }
    if (libraryList.isEmpty())
        libraryBox.setTextWhenNothingSelected (U ("Bibliothek: erst „Ordner…“ wählen"));
    else
        libraryBox.setTextWhenNothingSelected (U ("Bibliothek: ") + juce::String (libraryList.size()) + U (" Basslines…"));
}

void FractalKeysEditor::stepPreset (int dir)
{
    // alle wählbaren Einträge der Liste (auch in Untermenüs) der Reihe nach
    std::vector<int> ids;
    for (int i = 0; i < presetBox.getNumItems(); ++i)
    {
        const int id = presetBox.getItemId (i);
        if (id > 0 && id != 999 && presetBox.isItemEnabled (id)) ids.push_back (id);
    }
    if (ids.empty()) return;
    const int cur = presetBox.getSelectedId();
    auto it = std::find (ids.begin(), ids.end(), cur);
    int idx = it == ids.end() ? (dir > 0 ? -1 : 0) : (int) (it - ids.begin());
    idx = (idx + dir + (int) ids.size()) % (int) ids.size();
    presetBox.setSelectedId (ids[(size_t) idx], juce::sendNotificationSync);
}

void FractalKeysEditor::refreshPresetList()
{
    presetBox.clear (juce::dontSendNotification);
    const bool bassCat = juce::roundToInt (proc.apvts.getRawParameterValue ("cat")->load()) == 1;
    auto* root = presetBox.getRootMenu();
    if (bassCat)
    {
        // Nur Bassline-Presets, in Unterkategorien (einfach -> komplex)
        presetBox.addSectionHeading (U ("Fractaluc – eigene Basslines"));
        const auto& all = bassPresets();
        const int ownCount = (int) psy::fractalucBassPresets().size();
        juce::String current;
        juce::PopupMenu sub;
        int countInSub = 0;
        auto flush = [&]
        {
            if (current.isNotEmpty())
                root->addSubMenu (current + "  (" + juce::String (countInSub) + ")", sub);
            sub = juce::PopupMenu(); countInSub = 0;
        };
        for (int i = 0; i < (int) all.size(); ++i)
        {
            const auto cat = U (all[(size_t) i].category);
            if (cat != current) { flush(); current = cat; }
            if (i == ownCount && i > 0) presetBox.addSectionHeading (U ("Generator-Presets"));
            ++countInSub;
            sub.addItem (500 + i, juce::String (countInSub).paddedLeft ('0', 2) + "  " + U (all[(size_t) i].name));
        }
        flush();
    }
    else
    {
        // 11.12.: Werks-Presets mit gemeinfreien Melodien (Ode an die Freude, Alle meine Entchen …) ausgeblendet –
        // sie passen nicht zu FractalKeys. Die Daten bleiben im Code, die Liste zeigt sie nicht mehr.
    }
    userPresetFiles = FractalKeysProcessor::userPresets();
    presetBox.addSectionHeading (U ("Eigene Presets"));
    if (userPresetFiles.isEmpty())
        presetBox.addItem (U ("(noch keine – „Preset speichern…“)"), 999);
    for (int i = 0; i < userPresetFiles.size(); ++i)
    {
        // Kombi-Preset (wie R-Konnekt): enthält das Preset ein Instrument, steht es dabei („♪ Serum“) – Laden lädt beides
        juce::String inst;
        juce::MemoryBlock mb;
        if (userPresetFiles[i].getSize() < 64 * 1024 * 1024 && userPresetFiles[i].loadFileAsData (mb))
            if (auto xml = juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize()))
                if (xml->hasAttribute ("hostDesc"))
                    if (auto d = juce::XmlDocument::parse (xml->getStringAttribute ("hostDesc")))
                        inst = d->getStringAttribute ("name");
        presetBox.addItem (userPresetFiles[i].getFileNameWithoutExtension() + (inst.isNotEmpty() ? U ("   ♪ ") + inst : juce::String()), 1000 + i);
    }
    presetBox.setItemEnabled (999, false);
}

void FractalKeysEditor::showInfo (const juce::String& text)
{
    infoLabel.setText (text, juce::dontSendNotification);
}

bool FractalKeysEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files)
        if (f.endsWithIgnoreCase (".mid") || f.endsWithIgnoreCase (".midi")) return true;
    for (auto& f : files)   // Voice-to-Melody: gesummte Aufnahme
        if (f.endsWithIgnoreCase (".wav") || f.endsWithIgnoreCase (".aif") || f.endsWithIgnoreCase (".aiff") || f.endsWithIgnoreCase (".flac")) return true;
    return false;
}

void FractalKeysEditor::filesDropped (const juce::StringArray& files, int, int)
{
    dropHighlight = false;
    repaint();
    for (auto& f : files)
        if (f.endsWithIgnoreCase (".mid") || f.endsWithIgnoreCase (".midi"))
        {
            const juce::ScopedValueSetter<bool> svs (suppressRegen, true);
            showInfo (proc.importMidiFile (juce::File (f)));
            return;
        }
    for (auto& f : files)
        if (f.endsWithIgnoreCase (".wav") || f.endsWithIgnoreCase (".aif") || f.endsWithIgnoreCase (".aiff") || f.endsWithIgnoreCase (".flac"))
        {
            proc.importVoiceFile (juce::File (f));
            showInfo (U ("Stimme wird geladen und analysiert – Ergebnis auf der Seite MELODIE unter „STIMME → MIDI“."));
            return;
        }
}

void FractalKeysEditor::showCtrl (const juce::String& id, bool visible)
{
    auto it = ctrls.find (id);
    if (it == ctrls.end()) return;
    it->second.comp->setVisible (visible);
    if (it->second.label != nullptr) it->second.label->setVisible (visible);
}

void FractalKeysEditor::setCtrlLabel (const juce::String& id, const juce::String& text)
{
    auto it = ctrls.find (id);
    if (it != ctrls.end() && it->second.label != nullptr)
        it->second.label->setText (text, juce::dontSendNotification);
}

void FractalKeysEditor::setCategory (int c)
{
    {
        const juce::ScopedValueSetter<bool> svs (suppressRegen, true);
        proc.setParamIndex ("cat", c);
        if (c == 1 && proc.param ("genLength") < 2) proc.setParamIndex ("genLength", 2);   // Bass: 2-Takt-Phrasen
    }
    proc.dice();   // sofort ein passendes Pattern für die neue Kategorie
    static const char* hints[] = {
        "LEAD: erst Rhythmus, dann Töne – Stufe wählen, WÜRFELN, Blöcke tauschen/teilen; Töne kommen danach.",
        "BASSLINE: gelernt aus deinen Basslines – Stil wählen, WÜRFELN. Rechts: eigene Bibliothek (Ordner…).",
        "SCHNELLE MELODIE: kurzes Motiv in 1/16 oder 1/32, wandert durch die Skala." };
    showInfo (U (hints[juce::jlimit (0, 2, c)]));
}

void FractalKeysEditor::requestRegen (bool commit)
{
    regenPending = true;
    regenCommit = regenCommit || commit;
}

juce::String FractalKeysEditor::describe (const juce::String& id) const
{
    const int cat = juce::roundToInt (proc.apvts.getRawParameterValue ("cat")->load());
    static const std::map<juce::String, const char*> d = {
        { "root",        "Grundton: der Ton, um den sich alles dreht (Tonart)." },
        { "scale",       "Skala: welche Töne erlaubt sind – alle erzeugten und gespielten Noten bleiben darin." },
        { "keymap",      "Tasten: Einrasten = falsche Töne werden korrigiert, Nur weiße Tasten = C3 ist der Grundton." },
        { "noteLen",     "Notenlänge: alle erzeugten Noten kürzer (links) oder länger (rechts) – siehst du direkt in der Pianoroll." },
        { "journeyChaos",  "Intelligenz ↔ Chaos: 0 = die Reise wie gebaut, Mitte = neue Melodien aus den Sternen-Tönen, 100 % = ganz neu mit Ratchets – immer in deiner Skala." },
        { "journeyEvolve", "Entwickeln: mit Chaos über 0 klingt jeder Durchlauf der Reise ein Stück anders." },
        { "musterMode",  "Skalen-Modus: Strict = die Mutter-Skala pur · Constrain = nur Strukturtöne aus deiner Skala (fremde fallen weg, Grundton und prägendes Intervall bleiben) · Hybrid = fremde Strukturtöne als Akzent auf der leichten Zählzeit." },
        { "dlgExport",   "Dialog-Export (Speichern und Ziehen nach Cubase): ORIGINAL = deine gespielten Noten, RESPONSE = die Antwort, COMPLETE = beides mit den echten Abständen." },
        { "dlgTwoTracks", "COMPLETE als zwei Spuren: Spur 1 User Input, Spur 2 Generated Response. Aus = alles auf einer Spur." },
        { "helixMode",   "Helix: Spirale = wie bisher (Tonleiter für den ARP) · Pitch = jeder Schritt ein neuer Skalenton · Rhythmic = Ton bleibt, Rhythmus wandert · Dual = Stimme A hinauf, Stimme B gespiegelt hinunter." },
        { "helixInt",    "Intervall-Bereich: größter Schritt in Skalen-Stufen (1 = nur Nachbartöne, 7 = bis zur Oktave)." },
        { "helixProb",   "Noten-Chance: wie wahrscheinlich eine Note wirklich klingt." },
        { "helixRep",    "Wiederholung: Pitch/Dual = Ton bleibt gleich · Rhythmic = schnelle Rolls." },
        { "helixDens",   "Dichte: Anteil der Schritte mit Note (Zählzeiten fast immer)." },
        { "helixVel",    "Velocity-Welle: die Lautstärke folgt der Drehung der Helix (eine Umdrehung pro Takt)." },
        { "helixRProb",  "Rhythmus-Chance: wie viele Schritte im Rhythmus angeschlagen werden." },
        { "octShift",    "Oktave: verschiebt die gesamte MIDI-Ausgabe aller Module um ganze Oktaven (−4 bis +4)." },
        { "masterVol",   "MIDI-Vol: sendet CC7 (Lautstärke) an das externe Instrument. Aus = nichts senden." },
        { "masterVel",   "Velocity: skaliert die Anschlagstärke aller neuen Noten." },
        { "vel100",      "Fest 100 (Standard): alle Noten mit Velocity 100, wie in Cubase gezeichnet – auch Bassline-Presets. Aus = Dynamik und Groove der Generatoren (Akzente, Zufall)." },
        { "channel",     "MIDI-Kanal, auf dem FractalKeys sendet." },
        { "previewVol",  "Lautstärke des eingebauten Vorhör-Sounds." },
        { "chordInv",    "Umkehrung: welcher Akkordton unten liegt – gleiche Töne, andere Klangfarbe." },
        { "arpOct",      "Arp-Oktaven: über wie viele Oktaven der Arp läuft." },
        { "arpSteps",    "Steps: wie viele Arp-Steps im Kreis laufen (1–16)." },
        { "arpChance",   "Chance: Wahrscheinlichkeit für jede Arp-Note – unter 100 % wird es lebendiger." },
        { "arpRepeats",  "Repeats: wie oft die Steps durchlaufen, danach Stille – ∞ = endlos." },
        { "arpOffset",   "Offset: bei welchem Step der Arp beginnt." },
        { "arpShift",    "Transpose: nach jedem Durchlauf durch die Töne um so viele Skalen-Stufen höher/tiefer." },
        { "arpRange",    "Range: nach wie vielen Durchläufen das Transponieren wieder bei 0 beginnt (0 = immer weiter)." },
        { "arpOn",       "Arp an/aus: arpeggiert gehaltene Noten (NOTEN) oder Akkorde (AKKORDE)." },
        { "arpGate",     "Arp-Länge: wie lang jede Arp-Note klingt." },
        { "patOct",      "Pattern-Oktave: verschiebt das live gespielte Pattern." },
        { "arpRate",     "Arp-Tempo: Notenwert pro Arp-Ton – 1/16 typisch, 1/32 für schnelle Hitech-Läufe, T = Triolen." },
        { "patRate",     "Pattern-Tempo: Notenwert pro Step – 1/16 typisch, 1/32 doppelt so schnell, T = Triolen." },
        { "genComplex",  "Komplexität: wie stark der Rhythmus aufgeteilt wird – von einer Note pro Kick bis „wie Sprache“." },
        { "genPhrase",   "Phrase: Länge eines rhythmischen Satzes (2 Beats wie im Video, 1 Takt oder 2 Takte), der sich wiederholt." },
        { "genLevel",    "Stufe: 1 eine Note pro Kick · 2 ein Viertel geteilt · 3 Achtel · 4 mit Sechzehnteln · 5 „Wörter“ · 6 „Fallen“ (neben dem Beat, groovig) · 7 alles Sechzehntel (durchgehend)." },
        { "lvAmount",    "Variation: wie viele Töne sich ändern und wie weit – unten eine Note einen Schritt, oben viele Noten bis zu Oktaven. Immer aus dem Original, 0 = Original. Bei FLAT nur der Rhythmus." },
        { "genAnswer",   "Wiederholung: Gleich = jede Phrase identisch. Antwort = jede zweite Phrase behält den Anfang und endet anders." },
        { "genLength",   "Länge: Gesamtlänge des Patterns (16 Steps = 1 Takt bei 1/16)." },
        { "genStructure","Struktur: wie Phrasen sich wiederholen – gleich, Frage-Antwort oder leicht verändert." },
        { "genTone",     "Töne: welche Töne erlaubt sind – Grundton, Grundton + Quinte oder die ganze Skala. Wie viel sich ändert, sagt der Variation-Regler." },
        { "genRhythm",   "Rhythmus: Zellen nach der „erst Rhythmus“-Methode oder Zufall pro Step." },
        { "genEnding",   "Abschluss: die Phrase endet mit einer längeren Note – nach dem „Fallen“ kommt wieder Balance." },
        { "genStaccato", "Staccato: links lange Noten, rechts kurze, knackige Noten." },
        { "genDensity",  "Dichte: links mehr Pausen, rechts mehr Noten." },
        { "genRange",    "Umfang: über wie viele Oktaven sich die Töne bewegen dürfen." },
        { "genLowOct",   "Tiefste Oktave: schiebt den Tonbereich nach unten oder oben." },
        { "genAnchor",   "Anker Kick: wie oft die Note auf der Kick auf dem Grundton bleibt." },
        { "genTension",  "Spannung: Spannungstöne vor der Rückkehr zum Grundton – hält den Hörer bei der Stange." },
        { "genFillLen",  "Fill-Länge: wie viele Beats der Bass-Fill am Ende dauert." },
        { "genVelRand",  "Velocity-Zufall: wie unterschiedlich laut die Noten sind." },
        { "genAccent",   "Akzente: betonte Noten auf den Beats." },
        { "genGateRand", "Längen-Zufall: wie unterschiedlich lang die Noten sind." },
        { "genRoll",     "Bass-Stil: Rolling (K-B-B-B), Offbeat, Broken oder Triolen – gelernt aus deinen Basslines." },
        { "genBassTone", "Töne: 1 Flach (nur Grundton) · 2 Oktave Mitte (mittlere Bassnote eine Oktave höher) · 3 Grundton-Quinte-Oktave · 4 Melodisch (wie in deinen Dateien) · 5 Beat-Wechsel. WÜRFELN bleibt in dieser Stufe." },
        { "genBar2",     "Takt 2: gleich wie Takt 1, anderes Ende (wie meist in deinen Dateien) oder mehr Variation." },
        { "genShift",    "Beat-Wechsel (nur bei Töne = 5): wie oft ganze Beats auf einen Nachbar-Grundton rücken (H H H | C C C | A A A)." },
        { "genRatchet",  "Roll: Noten werden in schnelle 32stel/64stel zerhackt, vor allem am Phrasenende. Taste R in der Pianoroll = Roll für ausgewählte Noten." },
        { "genFill",     "Bass-Fill: Übergang am Takt-/Phrasenende – bei „Zufall“ jedes Würfeln anders." },
        { "genFillWhere","Fill wo: nur am Ende, alle 2 Takte oder in jedem Takt." },
        { "genEvolve",   "Entwicklung: am Anfang statisch, gegen Ende mehr Bewegung." },
        { "genMotif",    "Motiv-Länge: wie viele Töne das kleine Motiv hat, das durch die Skala wandert." },
        { "genContour",  "Motiv-Richtung: wohin das Motiv wandert – aufwärts, abwärts, Welle, Pendel oder Zufall." },
        { "expLoops",    "Wiederholungen: wie oft das Pattern im exportierten MIDI-Clip steht." },
        { "expEvolve",   "Variationen im Clip: an = jede Wiederholung des MIDI-Clips bekommt andere Töne (in der Pianoroll bernsteinfarben umrandet). Aus = der Clip spielt genau die Pianoroll." },
        { "liveEvolve",  "Entwicklung live: beim Spielen/Auto-Play laufen 8 Varianten nacheinander." },
        { "bassHome",    "Taste startet nur: die Bassline spielt immer genau die Pianoroll – die Taste startet und stoppt nur, transponiert nichts. Aus = die Taste bestimmt den Grundton." },
    };
    if (id == "genJump")
        return U (cat == 1 ? "Melodie-Anteil: wie oft die Bassline nach oben in die Melodie springt."
                 : cat == 2 ? "Sprünge: wie oft Oktav-Spitzen und größere Sprünge vorkommen."
                            : "Flach / Wild: links kleine Schritte und Wiederholungen, rechts große Sprünge.");
    if (id == "genGlide")
        return U ("Glide: 0 = aus. Aufdrehen = Töne gleiten ineinander, je weiter, desto länger (die Linie zeigt es). Wird auch als MIDI-CC 5 gesendet – in Serum Porta per MIDI Learn auf CC 5 legen.");
    if (id == "genLegato")
        return U ("Glide-Anteil: bei wie vielen Noten der Glide zufällig angewendet wird – voll = alle, halb = 50 %. Wirkt, sobald Glide aufgedreht ist.");
    auto it = d.find (id);
    return it != d.end() ? U (it->second) : juce::String();
}

void FractalKeysEditor::mouseEnter (const juce::MouseEvent& e)
{
    for (auto& [id, c] : ctrls)
        if (c.comp.get() == e.eventComponent || (c.comp != nullptr && c.comp->isParentOf (e.eventComponent)))
        {
            const auto text = describe (id);
            if (text.isNotEmpty()) showInfo (text);
            return;
        }
}

void FractalKeysEditor::mouseUp (const juce::MouseEvent& e)
{
    const juce::Rectangle<int> buildLine (header.getX() + 50, header.getY() + 48, 270, 17);
    if (e.eventComponent == this && buildLine.contains (e.getPosition()))
    {
        const auto f = MidiLog::logFile();
        if (f.existsAsFile()) f.revealToUser();
        else { f.getParentDirectory().createDirectory(); f.getParentDirectory().startAsProcess(); }
    }
}

void FractalKeysEditor::timerCallback()
{
    {   // 17.12.: Build-Zeile mit Log-Status etwa jede Sekunde neu zeichnen
        static thread_local int tick = 0;
        if (++tick % 20 == 0) repaint (header.getX() + 50, header.getY() + 48, 270, 17);
        if (const bool pc = proc.flag ("pcOn"); pc != curveButton.getToggleState()) { curveButton.setToggleState (pc, juce::dontSendNotification); stepView.repaint(); }   // 26.12.: Kurve wurde woanders umgeschaltet (Menü, Preset geladen)
    }
    {   // Instrument-Knopf aktuell halten (z. B. nach dem Laden eines Projekts)
        static thread_local juce::String lastInst ("\x01");
        const auto n = proc.host.currentName();
        if (n != lastInst) { lastInst = n; updateInstrumentBtn(); }
        updateJamBtn();
    }
    if (noteEditActive && juce::Time::getMillisecondCounter() - noteEditTime > 450)   // Mausrad ruht -> ein Rückgängig-Schritt
    {
        proc.endNoteEdit();
        noteEditActive = false;
    }
    {   // ZUSAMMENSPIEL sichtbar: Taste leuchtet, sobald eine Funktion darin aktiv ist (z. B. Bass folgt der Akkordfolge)
        const bool relOn = proc.param ("relKick") > 0 || proc.flag ("relChord") || proc.flag ("relDuo") || proc.param ("relEnergy") > 0;
        if (relButton.getToggleState() != relOn)
        {
            relButton.setToggleState (relOn, juce::dontSendNotification);
            relButton.setTooltip (relOn ? U ("ZUSAMMENSPIEL ist aktiv – mindestens eine Beziehung verändert die Ausgabe (z. B. Bass folgt der Akkordfolge). Klicken zum Ansehen/Ausschalten.")
                                        : U ("Beziehungen: Bass und Kick, Bass folgt der Akkordfolge, Lead-Partner zur Bassline, Energieverlauf. Alles aus = wie bisher."));
            stepView.repaint();
        }
    }
    {   // MIDI-LEDs: leuchten kurz nach, wenn Noten ein- oder ausgehen
        const auto in = proc.midiInCount.load (std::memory_order_relaxed), out = proc.midiOutCount.load (std::memory_order_relaxed);
        const int oldIn = ledInHold, oldOut = ledOutHold;
        if (in != seenIn)   { seenIn = in;   ledInHold = 4; }  else if (ledInHold > 0)  --ledInHold;
        if (out != seenOut) { seenOut = out; ledOutHold = 4; } else if (ledOutHold > 0) --ledOutHold;
        if ((oldIn > 0) != (ledInHold > 0) || (oldOut > 0) != (ledOutHold > 0)) repaint (midiLeds);
    }
    if (view == 10 && ! melPanels[3].isEmpty())
    {   // MELODIE: Live-Bereich nur neu zeichnen, wenn sich etwas geändert hat
        const int pc = proc.melUiPairCount.load(), ch = proc.melUiChord.load(), nx = proc.melUiNext.load();
        const int tn = (int) std::ceil (proc.melUiToNext.load() - 1e-3), mm = proc.param ("meInMode");
        if (mm != melSeenMode) { melSeenMode = mm; pageBg.repaint(); }
        if (pc != melSeenPairs || ch != melSeenChord || nx != melSeenNext || tn != melSeenToNext)
        {
            melSeenPairs = pc; melSeenChord = ch; melSeenNext = nx; melSeenToNext = tn;
            pageBg.repaint (melPanels[3].translated (-pageBg.getX(), -pageBg.getY()));
        }
    }
    syncChordLenBox();
    updateNoteInfo();
    if (regenPending)
    {
        regenPending = false;
        if (proc.regeneratePreview())
        {
            if (regenCommit) proc.commitPreview();
        }
        else
            showInfo (U ("Geladene Melodie bleibt erhalten – die Regler wirken beim nächsten WÜRFELN. Zum Verändern: Variieren / Nur Töne."));
        regenCommit = false;
    }

    if (page == 6)
    {
        if (genDetail < 0) { if ((++genCardTick % 2) == 0) refreshGenCards(); }
        else genRoll.repaint();
    }

    int voiceTypes = 0;
    for (int v = 0; v < 5; ++v) voiceTypes = voiceTypes * 2 + (proc.voiceSettings (v).type == psy::voices::Parallel ? 1 : 0);
    int lfoHz = 0;
    for (int i = 0; i < 4; ++i) lfoHz = lfoHz * 2 + (proc.lfoSettings (i).hz ? 1 : 0);
    const int musterNow = lfoHz * 100000 + voiceTypes * 1000 + (juce::roundToInt (proc.apvts.getRawParameterValue ("arpMuster")->load()) * 2 + (proc.flag ("arpHzMode") ? 1 : 0)) * 4 + proc.param ("dlgMode") + proc.param ("dlgExport") * 10 + proc.param ("helixMode") * 10000000;
    if (musterNow != lastMusterShown)
    {
        lastMusterShown = musterNow;
        if (page >= 1) { resized(); repaint(); }
    }
    {   // Voicing „Intelligent“: Farbe/Breite/Glätte statt Spread zeigen
        const int smartNow = proc.param ("progVoicing") == psy::chordplus::VSmart ? 1 : 0;
        if (smartNow != lastSmartShown) { lastSmartShown = smartNow; resized(); pageBg.repaint(); repaint(); voicingView.repaint(); }
    }
    {   // Phase B: Regler der intelligenten Melodie-Engine nur zeigen, wenn sie an ist
        const int intelNow = proc.flag ("meIntel") ? 1 : 0;
        if (intelNow != lastIntelShown)
        {
            lastIntelShown = intelNow;
            resized();
            pageBg.repaint(); dockBg.repaint();   // Hintergrund mit dem Beschreibungstext ausdrücklich neu zeichnen
            repaint();
        }
    }

    const int cat = juce::roundToInt (proc.apvts.getRawParameterValue ("cat")->load());
    if (cat != lastCategory)
    {
        lastCategory = cat;
        for (int i = 0; i < 3; ++i) catButtons[i].setToggleState (i == cat, juce::dontSendNotification);
        refreshPresetList();
        resized();
        repaint();
    }

    const int mode = juce::roundToInt (proc.apvts.getRawParameterValue ("mode")->load());
    if ((mode == 2) != (lastModeShown == 2) || lastModeShown < 0)
    {
        lastModeShown = mode;
        resized();
        repaint();
    }
    lastModeShown = mode;
    if (arpView.isVisible() && (++arpTick % 2) == 0) arpView.repaint();
    if (musterView.isVisible()) musterView.tick();
    if (dialogView.isVisible()) dialogView.tick();
    if (voicesView.isVisible()) voicesView.tick();
    if (voiceNet.isVisible()) voiceNet.tick();
    if (proc.progVersion.load() != lastProgVersion)
    {
        lastProgVersion = proc.progVersion.load();
        const auto cur = proc.progressionString();
        if (! chordNav && cur.isNotEmpty() && (chordHist.isEmpty() || chordHist[chordHist.size() - 1] != cur))
        {
            chordHist.add (cur);
            if (chordHist.size() > 40) chordHist.remove (0);
            chordHistPos = chordHist.size() - 1;
        }
        chordNav = false;
        if (scalePads.isVisible()) { scalePads.repaint(); progStrip.repaint(); chordWheel.repaint(); }
        juce::StringArray names;
        for (auto& c : proc.getProgression()) names.add (juce::String::fromUTF8 (psy::chordName (c).c_str()));
        chordLabel.setText (names.joinIntoString (U ("  ·  ")), juce::dontSendNotification);
    }
    if (scalePads.isVisible() && proc.playingChord.load() != lastPlayingChordUi) { lastPlayingChordUi = proc.playingChord.load(); scalePads.repaint(); progStrip.repaint(); }
    if (dock == 2) { lfoScopes[(size_t) lfoSel]->repaint(); for (auto& lr : lfoRows) lr->repaint(); }
    if (fullDock() == 4) for (auto& mr : matrixRows) if (mr->isVisible()) mr->repaint();
    if (flashComp != nullptr)
    {
        repaint (flashComp->getBounds().expanded (10));
        if (juce::Time::getMillisecondCounter() > flashUntil) { repaint (flashComp->getBounds().expanded (10)); flashComp = nullptr; }
    }
    for (int i = 0; i < 4; ++i)
    {
        const float lv = proc.lfoValUi[(size_t) i].load();
        if (std::abs (lv - lfoHandles[i].level) > 0.01f) { lfoHandles[i].level = lv; lfoHandles[i].repaint(); }
    }
    if (proc.anyParamMod.load())
    {
        FractalKeysProcessor::ModInfo mi[2];
        for (auto& kv : ctrls)
            if (kv.second.comp != nullptr && kv.second.comp->isVisible() && proc.paramMods (kv.first, mi, 1) > 0)
                repaint (kv.second.comp->getBounds().expanded (4 + 4 * 4));
    }
    if (chordWheel.isVisible()) { chordWheel.tick(); if (arpTick % 3 == 0) progStrip.repaint(); }
    for (int i = 0; i < 3; ++i)
        if (modeButtons[i].getToggleState() != (i == mode))
            modeButtons[i].setToggleState (i == mode, juce::dontSendNotification);
    if (patternSwitch.getToggleState() != (mode == 2)) { patternSwitch.setToggleState (mode == 2, juce::dontSendNotification); patternSwitch.repaint(); }

    const int v = proc.patternVersion.load();
    const int st = proc.playingStep.load();
    if (v != lastVersion || st != lastStep)
    {
        lastVersion = v; lastStep = st;
        stepView.repaint();
        historyLabel.setText (proc.historyLabel(), juce::dontSendNotification);
        backButton.setEnabled (proc.canHistoryBack());
        fwdButton.setEnabled (proc.canHistoryForward());
    }

    const int in = proc.lastInputNote.load(), out = proc.lastOutputNote.load();
    const int chordKey = proc.chordRoot.load() < 0 ? -1 : proc.chordRoot.load() * 1000 + proc.chordQuality.load() * 20 + proc.chordBass.load();
    if (in != lastIn || out != lastOut || chordKey != lastChordKey)
    {
        lastIn = in; lastOut = out; lastChordKey = chordKey;
        juce::String chordTxt;
        if (chordKey >= 0)
        {
            psy::chord::Result r; r.root = proc.chordRoot.load(); r.quality = proc.chordQuality.load(); r.bass = proc.chordBass.load(); r.inversion = proc.chordInv.load();
            chordTxt = U ("   ·   Akkord: ") + juce::String (psy::chord::name (r));
        }
        statusLabel.setText ((in < 0 ? U ("Spiel eine Taste…")
                                     : U ("Taste ") + juce::String (midiNoteName (in)) + U ("  →  ") + juce::String (midiNoteName (out))) + chordTxt,
                             juce::dontSendNotification);
    }

    // Generator-Regler sofort sichtbar machen (Raster passt sich an)
    const auto gs = proc.currentGeneratorSettings();
    const int hash = gs.rangeOctaves * 31 + gs.lowestOctave * 7 + (int) gs.tone * 3 + (int) gs.rhythm * 1009
                   + proc.baseOctave() * 131 + proc.currentKey().scale * 17 + proc.currentKey().root * 4001;
    if (hash != lastGenHash) { lastGenHash = hash; stepView.repaint(); }
}


void FractalKeysEditor::setGenSelection (int k)
{
    genSel = juce::jlimit (0, FractalKeysProcessor::kNumGen - 1, k);
    proc.apvts.state.setProperty ("genSel", genSel, nullptr);
    for (int i = 0; i < 4; ++i) gEditBtn[i].setToggleState (i == genSel, juce::dontSendNotification);

    genRoll.selected = genSel;
    if (page == 6) { resized(); repaint(); }
}

void FractalKeysEditor::showGenDetail (int k)
{
    genDetail = juce::jlimit (-1, FractalKeysProcessor::kNumGen - 1, k);
    proc.apvts.state.setProperty ("genDetail", genDetail, nullptr);
    gDetailAtts.clear();
    if (genDetail >= 0)
    {
        const juce::String p = "g" + juce::String (genDetail + 1);
        gDetailAtts.push_back (fkAttach<APVTS::ButtonAttachment> (proc.apvts, p + "Mute", gMuteDetail));
        gDetailAtts.push_back (fkAttach<APVTS::ButtonAttachment> (proc.apvts, p + "Solo", gSoloDetail));
        genRoll.only = genDetail;
    }
    else genRoll.only = -1;
    resized();
    repaint();
}

void FractalKeysEditor::refreshGenCards()
{
    // live: was gerade gespielt wird; sonst Vorschau aus den aktuellen Einstellungen
    auto gv = proc.getGenView();
    const double pos = proc.gPlayPos.load();
    const std::vector<std::vector<psy::gen::Event>>* src = &gv.events;
    std::vector<std::vector<psy::gen::Event>> live;
    if (gv.events.empty() || pos < 0.0)
    {
        const int h = proc.generatorUiHash();
        if (h != genPreviewHash || genPreview.empty())
        {
            genPreview = proc.renderGenerators (60 + proc.currentKey().root + (proc.baseOctave() - 3) * 12, 0, true);
            genPreviewHash = h;
        }
        src = &genPreview;
    }
    else live = gv.events, src = &live;
    static std::vector<std::vector<psy::gen::Event>> holder;
    holder = *src;
    for (int k = 0; k < (int) genCards.size(); ++k)
    {
        genCards[(size_t) k]->events = k < (int) holder.size() ? &holder[(size_t) k] : nullptr;
        genCards[(size_t) k]->playPos = pos;
        genCards[(size_t) k]->repaint();
    }
}

const std::vector<juce::String>& FractalKeysEditor::genCtrlIds()
{
    static const std::vector<juce::String> ids = []
    {
        std::vector<juce::String> v { "gSpace", "gIntel", "gCrea", "gChaos", "gEvo", "gDens", "gTension", "gAuto", "gThru", "gTracks" };
        for (int k = 1; k <= FractalKeysProcessor::kNumGen; ++k)
        {
            for (auto* suf : { "Out", "Rate", "Mult", "Comb", "Oct", "Dens", "Prob", "Ch", "Vel", "Crea", "Chaos", "Evo", "Int",
                               "Gate", "Swing", "Hum", "Off", "Phase", "Hz", "Intel", "EvoDiv" })
                v.push_back ("g" + juce::String (k) + suf);
            if (k <= 4) v.push_back ("g" + juce::String (k) + "Type");
        }
        return v;
    }();
    return ids;
}


// ============================================================================
//  Akkord-Erweiterungen: Hilfen im Editor
// ============================================================================
void FractalKeysEditor::setParamNotify (const juce::String& id, float value)
{
    if (auto* prm = proc.apvts.getParameter (id))
    {
        const float n = prm->convertTo0to1 (value);
        if (std::abs (prm->getValue() - n) < 1e-6f) return;
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (n);
        prm->endChangeGesture();
    }
}

// Schnellwahl „Länge pro Akkord“ zeigt, welcher Wert gerade am Chord-Length-Knob steht (½ / 1 / 2 Takte, sonst leer = frei)
void FractalKeysEditor::syncChordLenBox()
{
    auto it = ctrls.find ("chordLen");
    if (it == ctrls.end()) return;
    auto* box = dynamic_cast<juce::ComboBox*> (it->second.comp.get());
    if (box == nullptr || box->isPopupActive()) return;
    const int st = psy::chordplus::knobToStep (proc.value ("progLenK"));
    const int sel = st == 3 ? 0 : st == 5 ? 1 : st == 7 ? 2 : -1;
    if (sel >= 0) { if (box->getSelectedItemIndex() != sel) box->setSelectedItemIndex (sel, juce::dontSendNotification); }
    else if (box->getText() != U ("frei (Knob)")) box->setText (U ("frei (Knob)"), juce::dontSendNotification);
}

const std::vector<const char*>& FractalKeysEditor::chordPlusIds()
{
    static const std::vector<const char*> ids { "progSpread", "progJourney", "progTrans", "progTransAmt", "progLenK", "progLenMode", "progLenMin", "progLenMax",
                                                "progLenRand", "progLenQ", "progLenVary", "progMelMode", "progMelTones", "progMelDir", "progMelLen",
                                                "progMelDens", "progMelJump", "progMelRhy", "progMelGate" };
    return ids;
}

void FractalKeysEditor::updateDiceLabels()
{
    const int t = diceTgt();
    chordRandom.label = t == 0 ? U ("RANDOM") : U ("RANDOM · ") + FractalKeysProcessor::diceTargetNames()[t];
    chordMutate.setButtonText (t == 0 ? U ("MUTATE") : U ("MUTATE ·"));
    chordMutate.setTooltip (t == 0 ? U ("Einen Akkord gegen einen verwandten tauschen (gesperrte bleiben)")
                                   : U ("MUTATE wirkt auf: ") + FractalKeysProcessor::diceTargetNames()[t] + U (" (kleine Änderung, gesperrte Akkorde bleiben)"));
    chordRandom.repaint();
}

void FractalKeysEditor::chordVariationMenu()
{
    juce::PopupMenu m, tgt;
    m.addSectionHeader (U ("Variationen – nur freie (nicht gesperrte) Akkorde"));
    m.addItem (1, U ("Nur einen Akkord austauschen"));
    m.addItem (2, U ("Zwei benachbarte Akkorde verändern"));
    m.addSeparator();
    for (int k = 0; k < 4; ++k) m.addItem (10 + k, U (psy::chordplus::altNames()[(size_t) k]));
    m.addSeparator();
    m.addItem (20, U ("Varianten B / C / D automatisch aus A erzeugen (A = Original)"));
    const auto names = FractalKeysProcessor::diceTargetNames();
    for (int t = 0; t < names.size(); ++t) tgt.addItem (100 + t, names[t], true, diceTgt() == t);
    m.addSeparator();
    m.addSubMenu (U ("RANDOM / MUTATE wirken auf …"), tgt);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (menuAnchor != nullptr ? menuAnchor : (juce::Component*) &chordVariationBtn), [this] (int r)
    {
        if (r == 0) return;
        if (r == 1) showInfo (proc.chordVariation (0));
        else if (r == 2) showInfo (proc.chordVariation (1));
        else if (r >= 10 && r < 14) showInfo (proc.chordVariation (2 + r - 10));
        else if (r == 20) showInfo (proc.makeAltVersions());
        else if (r >= 100)
        {
            proc.apvts.state.setProperty ("progDiceTgt", r - 100, nullptr);
            updateDiceLabels();
            showInfo (U ("RANDOM / MUTATE wirken jetzt auf: ") + FractalKeysProcessor::diceTargetNames()[r - 100]
                      + (r == 100 ? U (" (wie bisher)") : U (" – die Akkordfolge selbst bleibt.")));
        }
        chordWheel.repaint();
        progStrip.repaint();
        resized();
    });
}

void FractalKeysEditor::showJamPanel()
{
    if (jamPanel != nullptr) { jamPanel.reset(); return; }
    juce::Component::SafePointer<FractalKeysEditor> safe (this);
    jamPanel = std::make_unique<JamPanel> (proc);
    jamPanel->onClose = [safe] { juce::MessageManager::callAsync ([safe] { if (safe != nullptr) { safe->jamPanel.reset(); safe->repaint(); } }); };
    addAndMakeVisible (*jamPanel);
    jamPanel->setBounds (getLocalBounds());
    jamPanel->toFront (true);
}

void FractalKeysEditor::showEvolvePanel()
{
    if (evolvePanel != nullptr) { evolvePanel.reset(); return; }
    juce::Component::SafePointer<FractalKeysEditor> safe (this);
    evolvePanel = std::make_unique<EvolvePanel> (proc);
    evolvePanel->onClose = [safe] { juce::MessageManager::callAsync ([safe] { if (safe != nullptr) { safe->evolvePanel.reset(); safe->repaint(); } }); };
    evolvePanel->onChanged = [safe] (const juce::String& t)
    {
        if (safe == nullptr) return;
        if (t.isNotEmpty()) safe->showInfo (t);
        safe->stepView.repaint();
    };
    addAndMakeVisible (*evolvePanel);
    evolvePanel->setBounds (getLocalBounds());
    evolvePanel->toFront (true);
}

void FractalKeysEditor::showChordLibrary()
{
    if (libBrowser != nullptr) { libBrowser.reset(); return; }
    juce::Component::SafePointer<FractalKeysEditor> safe (this);
    libBrowser = std::make_unique<LibraryBrowser> (proc, [this] (const juce::String& t) { showInfo (t); chordWheel.repaint(); progStrip.repaint(); },
                                                   [safe] { juce::MessageManager::callAsync ([safe] { if (safe != nullptr) { safe->libBrowser.reset(); safe->resized(); } }); });
    addAndMakeVisible (*libBrowser);
    libBrowser->setBounds (getLocalBounds());
    libBrowser->toFront (true);
}


// ============================================================================
//  Phase 7: Infoleiste der Piano-Roll
// ============================================================================
void FractalKeysEditor::updateNoteInfo()
{
    const bool genView = stepView.isShowing() && fullDock() == 0 && dock == 0;   // nicht unter Seiten oder aufgeklappten Leisten
    std::vector<int> sel;
    const auto p = proc.getPattern();
    for (int i : stepView.selection()) if (i >= 0 && i < p.length() && p.steps[(size_t) i].on) sel.push_back (i);
    const bool show = genView && ! sel.empty();
    if (noteInfo.isVisible() != show) { noteInfo.setVisible (show); repaint(); }
    if (! show) return;
    const auto key = proc.currentKey();
    const int base = proc.exportBaseDegree();
    auto same = [&] (auto get, auto fmt) -> juce::String
    {
        const auto v0 = get (sel.front());
        for (int i : sel) if (std::abs ((double) get (i) - (double) v0) > 1e-4) return juce::String::fromUTF8 ("–");
        return fmt (v0);
    };
    auto stepTxt = [] (double v) { return juce::String (v, 2); };
    noteInfo.setValue (NoteInfoBar::FStart, same ([&] (int i) { return (double) i + 1.0; }, stepTxt));
    noteInfo.setValue (NoteInfoBar::FEnd, same ([&] (int i) { return (double) i + 1.0 + p.steps[(size_t) i].gate; }, stepTxt));
    // Länge, Tonhöhe, Velocity wie in der Cubase-Info-Zeile: Wert der ersten gewählten Note, so wie er GESPIELT wird
    // (Bassline-Regeln für nicht bearbeitete Noten eingerechnet); Länge als Takt.Beat.16tel.Tick
    {
        const auto played = proc.outputPattern (p);
        const auto& st = played.steps[(size_t) sel.front()];
        const double stepBeats = proc.stepLengthBeats ("patRate");
        noteInfo.setValue (NoteInfoBar::FLength, juce::String (psy::noteedit::lengthText ((double) st.gate * stepBeats)));
        noteInfo.setValue (NoteInfoBar::FPitch, juce::String (psy::midiNoteName (psy::noteedit::noteOf (st, key, base))));
        noteInfo.setValue (NoteInfoBar::FVelocity, juce::String (psy::noteedit::velocity127 (st.velocity)));
    }
    noteInfo.setValue (NoteInfoBar::FProb, same ([&] (int i) { return (double) juce::roundToInt (p.steps[(size_t) i].prob * 100.0f); },
                                                 [] (double v) { return juce::String ((int) v) + " %"; }));
    noteInfo.setValue (NoteInfoBar::FVelVar, same ([&] (int i) { return (double) juce::roundToInt (p.steps[(size_t) i].velVar * 100.0f); },
                                                   [] (double v) { return juce::String ((int) v) + " %"; }));
}

void FractalKeysEditor::wheelNoteEdit (int field, int segment, int steps, bool shift)
{
    auto p = proc.getPattern();
    std::vector<int> sel;
    for (int i : stepView.selection()) if (i >= 0 && i < p.length() && p.steps[(size_t) i].on) sel.push_back (i);
    if (sel.empty() || steps == 0) return;
    if (! noteEditActive) { proc.beginNoteEdit(); noteEditActive = true; }
    noteEditTime = juce::Time::getMillisecondCounter();
    psy::noteedit::adoptPlayed (p, proc.outputPattern (p), sel, field == NoteInfoBar::FVelocity, field == NoteInfoBar::FLength);   // vom angezeigten Wert aus
    int changed = 0;
    juce::String what;
    if (field == NoteInfoBar::FStart)
    {
        // wie eingetippt: erste gewählte Note auf neuen Step, Auswahl gemeinsam verschieben
        applyNoteInfo (NoteInfoBar::FStart, juce::String (sel.front() + 1 + steps));
        return;
    }
    if (field == NoteInfoBar::FEnd)
    {
        const double sb = proc.stepLengthBeats ("patRate");
        changed = psy::noteedit::changeLength (p, sel, steps * sb * (shift ? 0.25 : 1.0), sb);
        what = U ("Ende ") + (steps > 0 ? "+" : "") + (shift ? juce::String (steps * 0.25, 2) : juce::String (steps)) + U (" Step");
    }
    else if (field == NoteInfoBar::FLength)
    {
        static const char* segNames[] = { "Takt", "Beat", "16tel", "Tick", "32tel" };
        if (segment == 4) changed = psy::noteedit::changeLengthGrid (p, sel, steps, 0.125, proc.stepLengthBeats ("patRate"));   // 15.12.: Raster 1/32
        else changed = psy::noteedit::changeLength (p, sel, steps * psy::noteedit::segmentBeats (segment), proc.stepLengthBeats ("patRate"));
        what = U ("Länge ") + (steps > 0 ? "+" : "") + juce::String (steps) + " " + segNames[juce::jlimit (0, 4, segment)];
    }
    else if (field == NoteInfoBar::FVelocity)
    {
        const int d = steps * (shift ? 10 : 1);
        changed = psy::noteedit::changeVelocity (p, sel, d);
        what = U ("Velocity ") + (d > 0 ? "+" : "") + juce::String (d);
    }
    else if (field == NoteInfoBar::FPitch)
    {
        const bool lock = proc.pitchScaleLock();
        const auto key = proc.currentKey();
        const int d = steps * (shift ? (lock ? key.size() : 12) : 1);   // Shift = eine Oktave
        changed = psy::noteedit::changePitch (p, sel, d, lock, key, proc.exportBaseDegree());
        what = (lock ? U ("Tonhöhe (Skala) ") : U ("Tonhöhe (Halbton) ")) + (d > 0 ? "+" : "") + juce::String (d);
    }
    if (changed == 0) { showInfo (what + U (" – Grenze erreicht")); return; }
    proc.applyNoteEdit (p);
    stepView.repaint();
    updateNoteInfo();
    showInfo (what + U ("  (") + juce::String (changed) + U (" Note(n))"));
}

void FractalKeysEditor::applyNoteInfo (int field, const juce::String& text)
{
    auto p = proc.getPattern();
    std::vector<int> sel;
    for (int i : stepView.selection()) if (i >= 0 && i < p.length() && p.steps[(size_t) i].on) sel.push_back (i);
    if (sel.empty()) return;
    const auto t = text.trim().replace (",", ".").replace ("%", "").trim();
    if (t.isEmpty() || t == juce::String::fromUTF8 ("–")) return;
    const double num = t.getDoubleValue();
    juce::String msg;
    if (field == NoteInfoBar::FStart)
    {
        // gemeinsam verschieben: neuer Start der ersten gewählten Note
        const int delta = juce::roundToInt (num) - 1 - sel.front();
        if (delta == 0) return;
        auto q = p;
        for (int i : sel) q.steps[(size_t) i] = {};
        std::vector<int> moved;
        for (int i : sel)
        {
            const int j = i + delta;
            if (j < 0 || j >= p.length() || (q.steps[(size_t) j].on))
            { showInfo (U ("Verschieben nicht möglich: Ziel außerhalb des Patterns oder belegt.")); updateNoteInfo(); return; }
            q.steps[(size_t) j] = p.steps[(size_t) i];
            moved.push_back (j);
        }
        p = q;
        stepView.setSelection (moved);
        msg = U ("Auswahl verschoben");
    }
    else if (field == NoteInfoBar::FLength)
    {
        double beats = 0.0;
        const double sb = proc.stepLengthBeats ("patRate");
        if (! psy::noteedit::parseLength (t.toStdString(), sb, beats))
        { showInfo (U ("Länge bitte als Takt.Beat.16tel.Tick (z. B. 0.0.1.0) oder in Steps eingeben.")); updateNoteInfo(); return; }
        psy::noteedit::setLength (p, sel, beats, sb);
        msg = U ("Länge geändert");
    }
    else if (field == NoteInfoBar::FEnd)
    {
        for (int i : sel)
        {
            const double len = num - 1.0 - (double) i;
            p.steps[(size_t) i].gate = (float) juce::jlimit (0.1, 16.0, len);
            p.steps[(size_t) i].manual = true;
        }
        msg = U ("Länge geändert");
    }
    else if (field == NoteInfoBar::FPitch)
    {
        // Notenname wie F#3 (Cubase: C3 = 60) -> nächste Skalenstufe
        static const char* nm[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        auto u = t.toUpperCase().replace ("DB", "C#").replace ("EB", "D#").replace ("GB", "F#").replace ("AB", "G#").replace ("BB", "A#");
        int pc = -1, len = 0;
        for (int k = 0; k < 12; ++k)
            if (u.startsWith (nm[k]) && (int) strlen (nm[k]) > len) { pc = k; len = (int) strlen (nm[k]); }
        if (pc < 0) { showInfo (U ("Tonhöhe bitte als Notenname eingeben, z. B. F#3")); updateNoteInfo(); return; }
        const int oct = u.substring (len).getIntValue();
        const int midi = juce::jlimit (0, 127, (oct + 2) * 12 + pc);
        const auto key = proc.currentKey();
        const int base = proc.exportBaseDegree();
        for (int i : sel)
        {
            auto& st = p.steps[(size_t) i];
            if (proc.pitchScaleLock()) { st.degree = key.nearestDegree (midi) - base; st.chroma = 0; }   // rastet auf die Skala ein
            else psy::noteedit::setNote (st, key, base, midi);                                            // exakt, auch außerhalb der Skala
        }
        msg = U ("Tonhöhe geändert");
    }
    else if (field == NoteInfoBar::FVelocity)
    {
        psy::noteedit::setVelocity (p, sel, juce::roundToInt (juce::jlimit (1.0, 127.0, num)));
        msg = U ("Velocity geändert");
    }
    else if (field == NoteInfoBar::FProb)
    {
        for (int i : sel) p.steps[(size_t) i].prob = (float) juce::jlimit (0.0, 100.0, num) / 100.0f;
        msg = U ("Wahrscheinlichkeit geändert (beim Export einmal ausgewürfelt)");
    }
    else if (field == NoteInfoBar::FVelVar)
    {
        for (int i : sel) p.steps[(size_t) i].velVar = (float) juce::jlimit (0.0, 100.0, num) / 100.0f;
        msg = U ("Velocity-Streuung geändert");
    }
    if (noteEditActive) { proc.endNoteEdit(); noteEditActive = false; }
    proc.beginNoteEdit();
    proc.applyNoteEdit (p);
    proc.endNoteEdit();          // Eingabe = ein Rückgängig-Schritt
    stepView.repaint();
    showInfo (msg + U (" (") + juce::String ((int) sel.size()) + U (" Note(n))"));
    updateNoteInfo();
}


// Phase 8: Tooltip-System. Ein Fenster für das ganze Plugin (800 ms Hover-Verzögerung, verschwindet beim Verlassen).
// Regler bekommen ihren Text aus der zentralen Liste describe(); Regler ohne Eintrag bleiben ohne Tooltip.
void FractalKeysEditor::applyTooltips (bool on)
{
    if (! on) { tipWindow.reset(); return; }
    if (tipWindow == nullptr) tipWindow = std::make_unique<juce::TooltipWindow> (this, 800);
    // Teil 2: Texte aus der zentralen Liste (Tooltips.h); selbsterklärende Regler bleiben ohne Tooltip
    for (auto& kv : ctrls)
    {
        auto* tc = dynamic_cast<juce::SettableTooltipClient*> (kv.second.comp.get());
        if (tc == nullptr) continue;
        const std::string id = kv.first.toStdString();
        if (fk::tooltipSuppressed (id)) { tc->setTooltip ({}); continue; }
        if (const char* t = fk::tooltipFor (id)) tc->setTooltip (juce::String::fromUTF8 (t));
    }
}


// ============================================================================
//  Instrument im Plugin (VST3-Host, wie Scaler „Sounds“)
// ============================================================================
void FractalKeysEditor::updateJamBtn()
{
    {   // JAM-Knopf leuchtet, wenn etwas davon an ist
        const auto js = proc.jamSettings();
        const bool on = ! js.midiNeutral() || js.audioGlitch > 0.0f || js.pan > 0.0f;
        const auto col = on ? juce::Colour (0xffb8552a) : juce::Colour (0xff2a2f3a);
        if (jamBtn.findColour (juce::TextButton::buttonColourId) != col) jamBtn.setColour (juce::TextButton::buttonColourId, col);
        const auto t = jamPanel != nullptr ? U ("JAM  ▾") : U ("JAM  ▴");
        if (jamBtn.getButtonText() != t) jamBtn.setButtonText (t);
    }
}

void FractalKeysEditor::updateInstrumentBtn()
{
    const auto n = proc.host.currentName();
    instrumentBtn.setButtonText (n.isEmpty() ? U ("INSTRUMENT: KEINS ▾") : U ("♪ ") + n + U (" ▾"));
    instrumentBtn.setColour (juce::TextButton::buttonColourId, n.isEmpty() ? juce::Colour (0xff2a2f3a) : juce::Colour (0xff2f5a45));
}

void FractalKeysEditor::instrumentMenuShow()
{
    auto& h = proc.host;
    if (! h.supported()) { showInfo (U ("Instrumente laden ist in dieser Version nicht verfügbar.")); return; }
    juce::Component::SafePointer<FractalKeysEditor> safe (this);
    auto afterScan = [safe]
    {
        if (safe == nullptr) return;
        safe->showInfo (safe->proc.host.scanStatus() + U (" – auf INSTRUMENT klicken und eins wählen."));
    };
    const auto all = h.instruments();
    juce::PopupMenu m, favM, byMaker, az;
    const auto cur = h.currentName();
    m.addSectionHeader (cur.isEmpty() ? U ("Kein Instrument geladen – FractalKeys sendet nur MIDI") : U ("Geladen: ") + cur);
    m.addItem (1, U ("Fenster des Instruments öffnen"), cur.isNotEmpty());
    m.addItem (2, U ("Kein Instrument (nur MIDI ausgeben)"), cur.isNotEmpty());
    std::vector<juce::PluginDescription> pick;
    auto add = [&pick, &h, &cur] (juce::PopupMenu& menu, const juce::PluginDescription& d, bool withMaker)
    {
        pick.push_back (d);
        menu.addItem (1000 + (int) pick.size() - 1, (h.isFavourite (d) ? U ("♥ ") : juce::String()) + d.name
                                                     + (withMaker && d.manufacturerName.isNotEmpty() ? U ("  ·  ") + d.manufacturerName : juce::String()),
                      true, d.name == cur);
    };
    for (auto& d : all) if (h.isFavourite (d)) add (favM, d, true);
    juce::StringArray makers;
    for (auto& d : all) makers.addIfNotAlreadyThere (d.manufacturerName.isEmpty() ? U ("(ohne Hersteller)") : d.manufacturerName);
    makers.sort (true);
    for (auto& mk : makers)
    {
        juce::PopupMenu sub;
        for (auto& d : all) if ((d.manufacturerName.isEmpty() ? U ("(ohne Hersteller)") : d.manufacturerName) == mk) add (sub, d, false);
        byMaker.addSubMenu (mk, sub);
    }
    for (auto& d : all) add (az, d, true);
    m.addSeparator();
    m.addSectionHeader (U ("Instrument wählen"));
    {   // 13.12.: zuletzt benutzt direkt oben – ein Klick
        const auto rec = h.recent();
        for (auto& d : rec) add (m, d, true);
    }
    m.addItem (5, U ("Instrument-Datei wählen … (.vst3, ohne Gesamt-Suche)"));
    if (favM.getNumItems() > 0) m.addSubMenu (U ("♥ Favoriten"), favM);
    if (! all.empty())
    {
        m.addSubMenu (U ("Nach Hersteller"), byMaker);
        m.addSubMenu (U ("Alle (A–Z)"), az);
    }
    m.addSeparator();
    if (cur.isNotEmpty())
    {
        juce::PluginDescription curD;
        for (auto& d : all) if (d.name == cur) curD = d;
        m.addItem (3, h.isFavourite (curD) ? U ("♥ Aus den Favoriten nehmen") : U ("♡ Zu den Favoriten"));
    }
    m.addItem (4, h.scanning() ? h.scanStatus() : U ("Instrumente neu suchen (VST3-Ordner scannen)"), ! h.scanning());
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&instrumentBtn), [safe, pick, afterScan, all] (int r)
    {
        if (safe == nullptr || r <= 0) return;
        auto& h = safe->proc.host;
        auto done = [safe] (const juce::String& t)
        {
            if (safe == nullptr) return;
            safe->updateInstrumentBtn();
            safe->showInfo (t);
            if (safe->proc.host.hasInstrument()) safe->proc.host.showWindow();
        };
        if (r == 1) h.showWindow();
        else if (r == 2) { h.unload(); safe->updateInstrumentBtn(); safe->showInfo (U ("Kein Instrument – FractalKeys sendet nur MIDI (wie bisher).")); }
        else if (r == 3) { for (auto& d : all) if (d.name == h.currentName()) h.toggleFavourite (d); }
        else if (r == 4) { h.startScan (afterScan); safe->showInfo (U ("Suche Instrumente in den VST3-Ordnern … (das kann bei vielen Plugins dauern)")); }
        else if (r == 5)
        {
            safe->instrumentChooser = std::make_unique<juce::FileChooser> (U ("Instrument wählen (.vst3)"),
                juce::VST3PluginFormat().getDefaultLocationsToSearch().getNumPaths() > 0
                    ? juce::File (juce::VST3PluginFormat().getDefaultLocationsToSearch()[0]) : juce::File(), "*.vst3");
            safe->instrumentChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles
                                                  | juce::FileBrowserComponent::canSelectDirectories,
                                                  [safe, done] (const juce::FileChooser& fc)
            {
                if (safe == nullptr) return;
                const auto f = fc.getResult();
                if (f == juce::File()) return;
                const auto found = safe->proc.host.addFromFile (f);
                if (found.empty()) { safe->showInfo (U ("In „") + f.getFileName() + U ("“ wurde kein Instrument gefunden.")); return; }
                safe->showInfo (U ("Lade ") + found.front().name + U (" …"));
                safe->proc.host.load (found.front(), {}, done);
            });
        }
        else if (r >= 1000 && r - 1000 < (int) pick.size())
        {
            safe->showInfo (U ("Lade ") + pick[(size_t) (r - 1000)].name + U (" …"));
            h.load (pick[(size_t) (r - 1000)], {}, done);
        }
    });
}
