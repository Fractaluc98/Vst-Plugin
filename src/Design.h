// FractalKeys Design-System (Masterplan V1.1, Phase 2; Werte nach Design-Vorschlag D1)
// Eine Quelle für Farben, Schrift, Abstände, Ecken und das Zeichnen der Bedienelemente.
// Regeln und Begründungen: docs/DESIGN.md. Zuerst nur auf der Musterseite EINSTELLUNGEN aktiv.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "WheelStep.h"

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
    // Zeichenstil: false = flach (D1/D2), true = Hardware (D1.1: Metall, 3D-Regler, warme LEDs)
    bool hardware = false;
    // 15.12.: Studio-Skins – Metall-Verlauf, Bürstung, Seitenteile aus Holz, LED-Farbe der Kippschalter
    juce::Colour metalTop      { 0xff26282d };
    juce::Colour metalBottom   { 0xff17181b };
    float brush = 0.010f;      // Stärke der senkrechten Bürstung
    bool woodCheeks = false;   // Holz-Seitenteile links und rechts (wie alte Moog/Roland)
    juce::Colour led           { 0xffff9a3a };
    juce::Colour capTop        { 0xffeeece8 };   // 15.12.: Regler-Kappe (Metall) hell / dunkel
    juce::Colour capBottom     { 0xff6d6b67 };
    juce::Colour accentLight   { 0xff9fdbeb };   // heller Akzent (Melodietöne) = accent gemischt mit text
    Skin& finish() { accentLight = accent.interpolatedWith (text, 0.45f); return *this; }

    // Freigegebener Standard (9.12.): Hardware-Stil „Graphit“ nach Entwurf D1.1
    static Skin graphit()
    {
        Skin k;
        k.name = "Graphit";
        k.bg = juce::Colour (0xff151619);  k.surface = juce::Colour (0xff1d1f23);  k.raised = juce::Colour (0xff24272c);
        k.track = juce::Colour (0xff2f333a);  k.borderStrong = juce::Colour (0xff3d424b);  k.text = juce::Colour (0xffe9e6df);
        k.textDim = juce::Colour (0xffa6a39b);  k.textMute = juce::Colour (0xff6f6c66);  k.hover = juce::Colour (0xff2b2e34);
        k.accent = juce::Colour (0xff4fd2e6);  k.mod = juce::Colour (0xffb59cff);  k.play = juce::Colour (0xffffb45a);
        k.danger = juce::Colour (0xffff6a55);
        k.hardware = true;
        return k.finish();
    }

    // 15.12.: gebürstetes Aluminium mit dunklen Holz-Seitenteilen (Studio-Hardware, alte Moog/Roland)
    static Skin aluminium()
    {
        Skin k = graphit();
        k.name = "Aluminium & Holz";
        k.bg = juce::Colour (0xff3a3d42);  k.surface = juce::Colour (0xff43464c);  k.raised = juce::Colour (0xff2c2e33);
        k.track = juce::Colour (0xff24262a);  k.borderStrong = juce::Colour (0xff1b1c1f);  k.text = juce::Colour (0xfff3f1ec);
        k.textDim = juce::Colour (0xffcfcbc2);  k.textMute = juce::Colour (0xff9c988f);  k.hover = juce::Colour (0xff34373c);
        k.accent = juce::Colour (0xff5fd8ea);  k.play = juce::Colour (0xffffb45a);
        k.metalTop = juce::Colour (0xff5a5e65);  k.metalBottom = juce::Colour (0xff383b40);  k.brush = 0.035f;
        k.woodCheeks = true;
        k.led = juce::Colour (0xffff9a3a);
        return k.finish();
    }

    // 15.12.: schwarzes Eloxal mit orange leuchtenden Anzeigen (Militär-/Raumfahrt-Technik)
    static Skin eloxal()
    {
        Skin k = graphit();
        k.name = "Schwarzes Eloxal";
        k.bg = juce::Colour (0xff0b0b0c);  k.surface = juce::Colour (0xff121213);  k.raised = juce::Colour (0xff19191b);
        k.track = juce::Colour (0xff222224);  k.borderStrong = juce::Colour (0xff2e2e31);  k.text = juce::Colour (0xffeeeae4);
        k.textDim = juce::Colour (0xffa9a49b);  k.textMute = juce::Colour (0xff6c6862);  k.hover = juce::Colour (0xff1f1f22);
        k.accent = juce::Colour (0xffff8a1e);  k.mod = juce::Colour (0xffffc27a);  k.play = juce::Colour (0xffffa53a);
        k.metalTop = juce::Colour (0xff161618);  k.metalBottom = juce::Colour (0xff0a0a0b);  k.brush = 0.006f;
        k.led = juce::Colour (0xffff7a10);
        return k.finish();
    }

    // 15.12.: Titan – kühles, blaugraues Titan mit eisblauem Licht
    static Skin titan()
    {
        Skin k = graphit();
        k.name = "Titan";
        k.bg = juce::Colour (0xff1e2328);  k.surface = juce::Colour (0xff252b31);  k.raised = juce::Colour (0xff2c333a);
        k.track = juce::Colour (0xff343c44);  k.borderStrong = juce::Colour (0xff141719);  k.text = juce::Colour (0xffeef2f5);
        k.textDim = juce::Colour (0xffaab4bd);  k.textMute = juce::Colour (0xff6e7a85);  k.hover = juce::Colour (0xff313940);
        k.accent = juce::Colour (0xff7fd6ff);  k.mod = juce::Colour (0xffb7a6ff);  k.play = juce::Colour (0xffbfe9ff);
        k.metalTop = juce::Colour (0xff4a525b);  k.metalBottom = juce::Colour (0xff262b31);  k.brush = 0.03f;
        k.led = juce::Colour (0xff6fd0ff);
        k.capTop = juce::Colour (0xffe4ebf1);  k.capBottom = juce::Colour (0xff5d6772);
        return k.finish();
    }
    // 15.12.: Rost & Kupfer – verwittertes Eisen, Kupfer-Regler, warmes Licht
    static Skin rost()
    {
        Skin k = graphit();
        k.name = "Rost & Kupfer";
        k.bg = juce::Colour (0xff2a1d17);  k.surface = juce::Colour (0xff33241c);  k.raised = juce::Colour (0xff3b2a20);
        k.track = juce::Colour (0xff4a3428);  k.borderStrong = juce::Colour (0xff160f0b);  k.text = juce::Colour (0xfff6e9dc);
        k.textDim = juce::Colour (0xffd2b8a2);  k.textMute = juce::Colour (0xff967a66);  k.hover = juce::Colour (0xff412e24);
        k.accent = juce::Colour (0xffff9b52);  k.mod = juce::Colour (0xff7fd4c1);  k.play = juce::Colour (0xffffc06e);
        k.metalTop = juce::Colour (0xff6a3f27);  k.metalBottom = juce::Colour (0xff2c1a12);  k.brush = 0.05f;
        k.led = juce::Colour (0xffff8a2a);
        k.capTop = juce::Colour (0xfff1c09b);  k.capBottom = juce::Colour (0xff7a3e1f);
        return k.finish();
    }
    // 15.12.: Psy Neon – tiefes Violett mit Magenta/Türkis (Psytrance-Bühnenlicht)
    static Skin neon()
    {
        Skin k = graphit();
        k.name = "Psy Neon";
        k.bg = juce::Colour (0xff120b1f);  k.surface = juce::Colour (0xff1a1029);  k.raised = juce::Colour (0xff221533);
        k.track = juce::Colour (0xff2e1d44);  k.borderStrong = juce::Colour (0xff0a0612);  k.text = juce::Colour (0xfff4eeff);
        k.textDim = juce::Colour (0xffbfaee0);  k.textMute = juce::Colour (0xff7d6aa0);  k.hover = juce::Colour (0xff2a1a3e);
        k.accent = juce::Colour (0xff35f2e0);  k.mod = juce::Colour (0xffff4fd8);  k.play = juce::Colour (0xffff5fd2);
        k.metalTop = juce::Colour (0xff2b1a44);  k.metalBottom = juce::Colour (0xff0e0818);  k.brush = 0.012f;
        k.led = juce::Colour (0xffff3fd0);
        k.capTop = juce::Colour (0xffd9d2ee);  k.capBottom = juce::Colour (0xff4a3d66);
        return k.finish();
    }

    static juce::StringArray names() { return { "Aluminium & Holz", "Schwarzes Eloxal", "Graphit", "Titan", "Rost & Kupfer", "Psy Neon" }; }
    static Skin byIndex (int i)
    {
        switch (i) { case 1: return eloxal(); case 2: return graphit(); case 3: return titan(); case 4: return rost(); case 5: return neon(); default: return aluminium(); }
    }
    // Auswahl gilt für alle Projekte: Datei im FractalKeys-Ordner (Dokumente)
    static juce::File settingsFile()
    {
        return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("FractalKeys").getChildFile ("skin.txt");
    }
    static int savedIndex()
    {
        const auto f = settingsFile();
        return f.existsAsFile() ? juce::jlimit (0, 5, f.loadFileAsString().trim().getIntValue()) : 0;   // Standard: Aluminium & Holz
    }
    static void saveIndex (int i)
    {
        const auto f = settingsFile();
        f.getParentDirectory().createDirectory();
        f.replaceWithText (juce::String (juce::jlimit (0, 5, i)));
    }
};

// Aktiver Skin (Standard seit 15.12. = Aluminium & Holz). Die gespeicherte Auswahl wird in createEditor()
// geladen, vor dem Aufbau des Fensters (keine Datei-Zugriffe beim Laden der Bibliothek).
inline Skin& activeSkin() { static Skin s = Skin::aluminium(); return s; }
inline void loadSavedSkin() { activeSkin() = Skin::byIndex (Skin::savedIndex()); }
inline bool hw() { return activeSkin().hardware; }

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

namespace HW { inline void section (juce::Graphics&, juce::Rectangle<int>, const juce::String&, int titleH); }
inline bool hw();

// Bereich mit Titel: ruhige Fläche, eine feine Linie, kein Ornament (Hardware-Skin: gravierter Bereich)
inline void panel (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& title)
{
    if (hw()) { HW::section (g, r, title, 30); return; }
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

// ---------------- Hardware-Stil (D1.1): Zeichen-Bausteine ----------------
namespace HW
{
    // Gebürstetes Graphit-Metall: Verlauf von oben nach unten, feine senkrechte Bürstung (zurückhaltend)
    inline void metal (juce::Graphics& g, juce::Rectangle<float> r)
    {
        const auto& k = activeSkin();
        g.setGradientFill (juce::ColourGradient (k.metalTop, r.getX(), r.getY(), k.metalBottom, r.getX(), r.getBottom(), false));
        g.fillRect (r);
        // Bürstung: feine senkrechte Linien, leicht unregelmäßig (wie echtes gebürstetes Metall)
        for (float x = r.getX(); x < r.getRight(); x += 2.0f)
        {
            const uint32_t h = ((uint32_t) (int) x * 1103515245u + 12345u) >> 16;
            const float a = k.brush * (0.4f + 0.6f * (float) (h & 255) / 255.0f);
            g.setColour (((h & 1) ? juce::Colours::white : juce::Colours::black).withAlpha (a));
            g.fillRect (x, r.getY(), 1.0f, r.getHeight());
        }
    }
    // 15.12.: Holz-Seitenteil (dunkles Nussbaum mit Maserung)
    inline void wood (juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4a2a17), r.getX(), 0, juce::Colour (0xff2a170c), r.getRight(), 0, false));
        g.fillRect (r);
        for (float y = r.getY(); y < r.getBottom(); y += 3.0f)
        {
            const uint32_t h = ((uint32_t) (int) y * 214013u + 2531011u) >> 16;
            const float wob = (float) ((h >> 3) & 7) - 3.5f;
            g.setColour (juce::Colour (0xff1a0d05).withAlpha (0.10f + 0.12f * (float) (h & 15) / 15.0f));
            g.drawLine (r.getX(), y, r.getRight(), y + wob * 0.6f, 1.0f);
        }
        g.setColour (juce::Colours::white.withAlpha (0.06f)); g.fillRect (r.getX(), r.getY(), 1.0f, r.getHeight());
        g.setColour (juce::Colours::black.withAlpha (0.55f)); g.fillRect (r.getRight() - 1.0f, r.getY(), 1.0f, r.getHeight());
    }
    // Seitenwange: eloxiertes Aluminium mit Rillen
    inline void cheek (juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a3e46), r.getX(), 0, juce::Colour (0xff1f2126), r.getRight(), 0, false));
        g.fillRect (r);
        g.setColour (juce::Colour (0xff33373e));
        for (float y = r.getY() + 6.0f; y < r.getBottom(); y += 7.0f) g.fillRect (r.getX(), y, r.getWidth(), 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.08f)); g.fillRect (r.getX(), r.getY(), 1.0f, r.getHeight());
        g.setColour (juce::Colours::black.withAlpha (0.6f));  g.fillRect (r.getRight() - 1.0f, r.getY(), 1.0f, r.getHeight());
    }
    // Leiste (Kopfzeile, Dock): leicht gewölbt
    inline void bar (juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2a2d33), 0, r.getY(), juce::Colour (0xff1f2126), 0, r.getBottom(), false));
        g.fillRect (r);
        g.setColour (juce::Colour (0xff0d0e10)); g.fillRect (r.getX(), r.getBottom() - 1.0f, r.getWidth(), 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.05f)); g.fillRect (r.getX(), r.getBottom(), r.getWidth(), 1.0f);
    }
    // Funktionsbereich: gravierter Rahmen, Titel mittig, Eck-Markierung in warmem Ton
    inline void section (juce::Graphics& g, juce::Rectangle<int> ri, const juce::String& title, int titleH)
    {
        const auto r = ri.toFloat();
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.025f), 0, r.getY(),
                                                 juce::Colours::black.withAlpha (0.08f), 0, r.getBottom(), false));
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (juce::Colour (0xff0d0e10));
        g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawHorizontalLine (ri.getY() + 1, r.getX() + 3.0f, r.getRight() - 3.0f);
        if (title.isNotEmpty())
        {
            g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.04f), 0, r.getY(),
                                                     juce::Colours::white.withAlpha (0.0f), 0, r.getY() + (float) titleH, false));
            g.fillRect (r.getX() + 1.0f, r.getY() + 1.0f, r.getWidth() - 2.0f, (float) titleH - 1.0f);
            g.setColour (juce::Colours::black.withAlpha (0.5f));
            g.drawHorizontalLine (ri.getY() + titleH, r.getX() + 1.0f, r.getRight() - 1.0f);
            g.setColour (juce::Colours::white.withAlpha (0.04f));
            g.drawHorizontalLine (ri.getY() + titleH + 1, r.getX() + 1.0f, r.getRight() - 1.0f);
            g.setColour (juce::Colour (0xffd9d5cc));
            g.setFont (T::font (11.5f, true).withExtraKerningFactor (0.18f));
            g.drawText (title.toUpperCase(), ri.getX() + 12, ri.getY() + 5, ri.getWidth() - 24, titleH - 10, juce::Justification::centredLeft);
        }
        // Eck-Markierung oben rechts
        g.setColour (activeSkin().play.withAlpha (0.35f));
        g.drawHorizontalLine (ri.getY() + 6, r.getRight() - 16.0f, r.getRight() - 6.0f);
        g.drawVerticalLine (ri.getRight() - 7, r.getY() + 6.0f, r.getY() + 16.0f);
    }
    // Eingelassene Fläche (Display, Feld)
    inline void inset (juce::Graphics& g, juce::Rectangle<float> r, float corner = 3.0f, juce::Colour fill = juce::Colour (0xff0f1012))
    {
        g.setColour (fill);
        g.fillRoundedRectangle (r, corner);
        g.setColour (juce::Colour (0xff0a0a0b));
        g.drawRoundedRectangle (r.reduced (0.5f), corner, 1.0f);
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.drawHorizontalLine ((int) r.getY() + 1, r.getX() + 2.0f, r.getRight() - 2.0f);
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.drawHorizontalLine ((int) r.getBottom(), r.getX() + 2.0f, r.getRight() - 2.0f);
    }
    // Metall-Taster mit Kante
    inline void key (juce::Graphics& g, juce::Rectangle<float> r, bool over, bool down, float alpha)
    {
        auto top = juce::Colour (0xff3a3d44), bot = juce::Colour (0xff2a2c31);
        if (over) { top = top.brighter (0.08f); bot = bot.brighter (0.08f); }
        if (down) std::swap (top, bot);
        g.setGradientFill (juce::ColourGradient (top.withMultipliedAlpha (alpha), 0, r.getY(), bot.withMultipliedAlpha (alpha), 0, r.getBottom(), false));
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (juce::Colour (0xff0c0d0f).withMultipliedAlpha (alpha));
        g.drawRoundedRectangle (r, 3.0f, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.12f * alpha));
        g.drawHorizontalLine ((int) r.getY() + 1, r.getX() + 2.0f, r.getRight() - 2.0f);
    }
    // Warme LED (rund, leuchtend)
    inline void led (juce::Graphics& g, juce::Point<float> c, float rad, bool on, float alpha = 1.0f)
    {
        if (on)
        {
            g.setColour (activeSkin().led.withAlpha (0.35f * alpha));
            g.fillEllipse (c.x - rad * 1.8f, c.y - rad * 1.8f, rad * 3.6f, rad * 3.6f);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xffffd39a).withMultipliedAlpha (alpha), c.x - rad * 0.3f, c.y - rad * 0.3f,
                                                     juce::Colour (0xffa35a14).withMultipliedAlpha (alpha), c.x + rad, c.y + rad, true));
        }
        else g.setColour (juce::Colour (0xff0f1012).withMultipliedAlpha (alpha));
        g.fillEllipse (c.x - rad, c.y - rad, rad * 2, rad * 2);
        g.setColour ((on ? juce::Colour (0xff6b3a10) : juce::Colour (0xff4a4d55)).withMultipliedAlpha (alpha));   // aus: sichtbare Fassung
        g.drawEllipse (c.x - rad, c.y - rad, rad * 2, rad * 2, 0.8f);
    }
    // 15.12.: Profi-Regler (Studio-Hardware): Skala mit Teilstrichen, leuchtender Wertebogen, Rock aus dunklem Metall,
    // gedrehte (konzentrisch gefräste) Kappe mit Lichtreflex, farbiger Zeiger. Farben der Kappe kommen aus dem Skin.
    inline void knob (juce::Graphics& g, juce::Rectangle<float> bounds, float angle, float start, float end, float from,
                      bool hot, float alpha)
    {
        const auto& k = activeSkin();
        const float r = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto c = bounds.getCentre();
        auto am = [alpha] (juce::Colour col) { return col.withMultipliedAlpha (alpha); };
        // Skala: 11 Teilstriche außen
        const float ar = r - 1.5f;
        for (int i = 0; i <= 10; ++i)
        {
            const float a = start + (end - start) * (float) i / 10.0f;
            const float r0 = ar - (i % 5 == 0 ? 3.2f : 2.0f);
            g.setColour (am (k.textMute.withAlpha (i % 5 == 0 ? 0.9f : 0.55f)));
            g.drawLine (c.x + std::sin (a) * r0, c.y - std::cos (a) * r0, c.x + std::sin (a) * ar, c.y - std::cos (a) * ar, 1.0f);
        }
        // Wertebogen (innen an der Skala), leuchtend
        const float vr = ar - 4.5f;
        juce::Path track;
        track.addCentredArc (c.x, c.y, vr, vr, 0.0f, start, end, true);
        g.setColour (am (juce::Colour (0xff08090a)));
        g.strokePath (track, juce::PathStrokeType (2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        if (std::abs (angle - from) > 0.01f)
        {
            juce::Path val;
            val.addCentredArc (c.x, c.y, vr, vr, 0.0f, juce::jmin (from, angle), juce::jmax (from, angle), true);
            g.setColour (am (k.accent.withAlpha (hot ? 0.38f : 0.24f)));
            g.strokePath (val, juce::PathStrokeType (5.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (am (k.accent));
            g.strokePath (val, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        // Rock (Skirt): Schatten + dunkles Metall mit Kante
        const float sr = vr - 4.0f;
        g.setColour (am (juce::Colours::black.withAlpha (0.55f)));
        g.fillEllipse (c.x - sr - 0.5f, c.y - sr + 2.0f, sr * 2 + 1.0f, sr * 2 + 1.0f);
        g.setGradientFill (juce::ColourGradient (am (juce::Colour (0xff3a3c41)), c.x, c.y - sr, am (juce::Colour (0xff0c0d0f)), c.x, c.y + sr, false));
        g.fillEllipse (c.x - sr, c.y - sr, sr * 2, sr * 2);
        g.setColour (am (juce::Colours::white.withAlpha (0.10f)));
        g.drawEllipse (c.x - sr + 0.5f, c.y - sr + 0.5f, sr * 2 - 1.0f, sr * 2 - 1.0f, 0.8f);
        // Kappe: gedrehtes Metall
        const float cr = sr * 0.78f;
        juce::ColourGradient cap (am (k.capTop), c.x - cr * 0.6f, c.y - cr * 0.8f, am (k.capBottom), c.x + cr * 0.5f, c.y + cr, false);
        cap.addColour (0.5, am (k.capTop.interpolatedWith (k.capBottom, hot ? 0.35f : 0.45f)));
        g.setGradientFill (cap);
        g.fillEllipse (c.x - cr, c.y - cr, cr * 2, cr * 2);
        for (float rr = cr * 0.18f; rr < cr; rr += 1.3f)   // konzentrische Fräsrillen
        {
            g.setColour (am ((((int) (rr * 10.0f)) % 2 ? juce::Colours::white : juce::Colours::black).withAlpha (0.045f)));
            g.drawEllipse (c.x - rr, c.y - rr, rr * 2, rr * 2, 0.6f);
        }
        g.setGradientFill (juce::ColourGradient (am (juce::Colours::white.withAlpha (0.45f)), c.x - cr * 0.35f, c.y - cr * 0.55f,
                                                 juce::Colours::transparentWhite, c.x + cr * 0.1f, c.y + cr * 0.1f, true));
        g.fillEllipse (c.x - cr, c.y - cr, cr * 2, cr * 2);   // Lichtreflex
        g.setColour (am (juce::Colour (0xff1b1c1f)));
        g.drawEllipse (c.x - cr, c.y - cr, cr * 2, cr * 2, 0.8f);
        // Zeiger: farbige Linie mit dunklem Rand
        const juce::Point<float> p0 (c.x + std::sin (angle) * cr * 0.30f, c.y - std::cos (angle) * cr * 0.30f);
        const juce::Point<float> p1 (c.x + std::sin (angle) * cr * 0.92f, c.y - std::cos (angle) * cr * 0.92f);
        g.setColour (am (juce::Colour (0xff101113)));
        g.drawLine ({ p0, p1 }, 3.4f);
        g.setColour (am (k.accent.brighter (0.2f)));
        g.drawLine ({ p0, p1 }, 1.8f);
    }
}

// ---------------- Ein/Aus-Schalter: Kippschalter wie an Studio-Hardware (15.12.) ----------------
// Metallplatte mit Mutter, verchromter Hebel: oben = an (dazu leuchtet die LED), unten = aus.
// Gleicher Platz wie der frühere Apple-Schalter (Breite = 1.75 x Höhe), damit kein Layout bricht.
inline float switchHeight (float avail) { return juce::jlimit (10.0f, 18.0f, avail); }
inline float switchWidth (float avail) { return switchHeight (avail) * 1.75f; }
inline void drawSwitch (juce::Graphics& g, juce::Rectangle<float> area, bool on, float alpha = 1.0f, bool over = false, bool centred = false)
{
    const float h = switchHeight (area.getHeight()), w = h * 1.75f;
    const float x = centred ? area.getCentreX() - w * 0.5f : area.getX();
    const juce::Rectangle<float> tr (x, area.getCentreY() - h * 0.5f, w, h);
    // Platte
    const auto plate = tr.withWidth (h * 1.05f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (over ? 0xff4b4e55 : 0xff3c3f45).withMultipliedAlpha (alpha), 0, plate.getY(),
                                             juce::Colour (0xff1c1d20).withMultipliedAlpha (alpha), 0, plate.getBottom(), false));
    g.fillRoundedRectangle (plate, 2.5f);
    g.setColour (juce::Colour (0xff0b0c0d).withMultipliedAlpha (alpha));
    g.drawRoundedRectangle (plate.reduced (0.5f), 2.5f, 1.0f);
    // Mutter
    const auto c = plate.getCentre();
    const float nr = h * 0.26f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffd8d6d1).withMultipliedAlpha (alpha), c.x - nr, c.y - nr,
                                             juce::Colour (0xff5f5e5b).withMultipliedAlpha (alpha), c.x + nr, c.y + nr, false));
    g.fillEllipse (c.x - nr, c.y - nr, nr * 2, nr * 2);
    g.setColour (juce::Colour (0xff1a1a1c).withMultipliedAlpha (alpha));
    g.drawEllipse (c.x - nr, c.y - nr, nr * 2, nr * 2, 0.7f);
    // Hebel (verchromt), mit Kugelkopf; Schatten auf der Platte
    const float tipY = on ? plate.getY() + h * 0.08f : plate.getBottom() - h * 0.08f;
    const float br = h * 0.15f;
    g.setColour (juce::Colours::black.withAlpha (0.35f * alpha));
    g.drawLine (c.x + 1.2f, c.y + 1.0f, c.x + 1.2f, tipY + 1.0f, h * 0.20f);
    juce::Path lever;
    lever.startNewSubPath (c.x, c.y);
    lever.lineTo (c.x, tipY);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff5f4f1).withMultipliedAlpha (alpha), c.x - br, 0,
                                             juce::Colour (0xff77767a).withMultipliedAlpha (alpha), c.x + br, 0, false));
    g.strokePath (lever, juce::PathStrokeType (h * 0.17f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.fillEllipse (c.x - br, tipY - br, br * 2, br * 2);
    // LED rechts daneben
    const float lr = h * 0.17f;
    const juce::Point<float> lc (tr.getRight() - lr - 1.5f, tr.getCentreY());
    if (on)
    {
        g.setColour (activeSkin().led.withAlpha (0.35f * alpha));
        g.fillEllipse (lc.x - lr * 1.9f, lc.y - lr * 1.9f, lr * 3.8f, lr * 3.8f);
        g.setColour (activeSkin().led.brighter (0.4f).withMultipliedAlpha (alpha));
    }
    else g.setColour (juce::Colour (0xff141416).withMultipliedAlpha (alpha));
    g.fillEllipse (lc.x - lr, lc.y - lr, lr * 2, lr * 2);
    g.setColour (juce::Colour (0xff4a4d55).withMultipliedAlpha (alpha));
    g.drawEllipse (lc.x - lr, lc.y - lr, lr * 2, lr * 2, 0.7f);
}
// Text-Taste mit Rolle „switch“: Hintergrund neutral, Schalter links, Text rechts davon
inline bool isSwitchButton (const juce::Button& b) { return b.getProperties()["role"].toString() == "switch"; }
inline void drawSwitchButton (juce::Graphics& g, juce::Button& b, bool over)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const float alpha = b.isEnabled() ? 1.0f : 0.4f;
    g.setColour ((over ? C::hover : C::raised).withMultipliedAlpha (alpha));
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (C::borderStrong.withMultipliedAlpha (alpha));
    g.drawRoundedRectangle (r, 4.0f, 1.0f);
    drawSwitch (g, r.reduced (6.0f, 4.0f), b.getToggleState(), alpha, over);
}
inline void drawSwitchButtonText (juce::Graphics& g, juce::TextButton& b)
{
    auto r = b.getLocalBounds().reduced (6, 2);
    r.removeFromLeft ((int) switchWidth ((float) b.getHeight() - 10.0f) + 6);
    g.setColour ((b.getToggleState() ? C::text : C::textDim).withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.4f));
    g.setFont (T::font (T::body, true));
    g.drawFittedText (b.getButtonText(), r, juce::Justification::centredLeft, 1, 0.8f);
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
        if (hw())
        {
            const float ang = start + pos * (end - start);
            const bool bip = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
            HW::knob (g, b.withSizeKeepingCentre (std::min (b.getWidth(), b.getHeight()), std::min (b.getWidth(), b.getHeight())),
                      ang, start, end, bip ? (start + end) * 0.5f : start, s.isMouseOverOrDragging(), s.isEnabled() ? 1.0f : 0.35f);
            return;
        }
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
        g.setColour ((isValue ? (hw() ? C::accent : C::text) : l.findColour (juce::Label::textColourId)).withMultipliedAlpha (alpha));
        g.setFont (getLabelFont (l));
        g.drawFittedText (l.getText(), l.getLocalBounds(), isValue ? juce::Justification::centred : l.getJustificationType(), 1, 1.0f);
    }

    // Tasten: flach, eine Linie; an = Teal-Rand und Teal-Schrift
    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override
    {
        if (isSwitchButton (b)) { drawSwitchButton (g, b, over); return; }
        auto r = b.getLocalBounds().toFloat().reduced (0.5f);
        const bool on = b.getToggleState();
        const float alpha = b.isEnabled() ? 1.0f : 0.35f;
        if (hw())
        {
            HW::key (g, r, over, down, alpha);
            if (on) { g.setColour (C::play.withAlpha (0.5f * alpha)); g.drawRoundedRectangle (r.reduced (1.0f), 2.5f, 1.0f); }
            return;
        }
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
        if (isSwitchButton (b)) { drawSwitchButtonText (g, b); return; }
        const float alpha = b.isEnabled() ? 1.0f : 0.35f;
        g.setColour ((b.getToggleState() ? (hw() ? C::play : C::accent) : C::text).withMultipliedAlpha (alpha));
        g.setFont (T::font (T::body));
        g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (S::sm, 0), juce::Justification::centred, 1, 1.0f);
    }

    // Schalter: Kippschalter (Hebel oben + LED = an), Text rechts daneben
    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool) override
    {
        const float alpha = b.isEnabled() ? 1.0f : 0.35f;
        const auto bounds = b.getLocalBounds().toFloat();
        const bool on = b.getToggleState();
        const float h = switchHeight (std::min (16.0f, bounds.getHeight() - 4.0f));
        drawSwitch (g, juce::Rectangle<float> (bounds.getX() + 1.0f, bounds.getCentreY() - h * 0.5f, bounds.getWidth() - 1.0f, h), on, alpha, over);
        g.setColour ((on ? C::text : C::textDim).withMultipliedAlpha (alpha));
        g.setFont (T::font (T::body));
        g.drawFittedText (b.getButtonText(), bounds.withTrimmedLeft (h * 1.75f + 1.0f + S::sm).toNearestInt(), juce::Justification::centredLeft, 1, 1.0f);
    }

    // Menü: wie eine Taste, Pfeil rechts
    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) override
    {
        const auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) w, (float) h).reduced (0.5f);
        const float alpha = box.isEnabled() ? 1.0f : 0.35f;
        if (hw())
        {
            HW::inset (g, r, 3.0f, box.isMouseOver (true) ? juce::Colour (0xff15171a) : juce::Colour (0xff0f1012));
            juce::Path a;
            const float ax = (float) w - 14.0f, ay = (float) h * 0.5f;
            a.addTriangle (ax - 4, ay - 2, ax + 4, ay - 2, ax, ay + 3);
            g.setColour (C::play.withMultipliedAlpha (alpha));
            g.fillPath (a);
            return;
        }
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
