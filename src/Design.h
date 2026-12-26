// FractalKeys Design-System (Masterplan V1.1, Phase 2; Werte nach Design-Vorschlag D1)
// Eine Quelle für Farben, Schrift, Abstände, Ecken und das Zeichnen der Bedienelemente.
// Regeln und Begründungen: docs/DESIGN.md. Zuerst nur auf der Musterseite EINSTELLUNGEN aktiv.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "WheelStep.h"

#include "Ornaments.h"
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
    int ornament = 0;          // 26.12.: Muster-Welt des Skins (ornaments::Kind), 0 = keine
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

    // 15.12. (Runde 3): moderne Skins – flache, ruhige Flächen, eine leuchtende Akzentfarbe, keine Textur.
    // Jeder Skin ändert Flächen, Akzent, Regler-Kappe, LED und Würfel; Funktionen bleiben gleich.
    static Skin make (const char* name, juce::uint32 bg, juce::uint32 surface, juce::uint32 raised, juce::uint32 track, juce::uint32 border,
                      juce::uint32 text, juce::uint32 dim, juce::uint32 mute, juce::uint32 accent, juce::uint32 mod, juce::uint32 play,
                      juce::uint32 led, juce::uint32 capTop, juce::uint32 capBottom)
    {
        Skin k;
        k.name = juce::String::fromUTF8 (name);
        k.bg = juce::Colour (bg); k.surface = juce::Colour (surface); k.raised = juce::Colour (raised); k.track = juce::Colour (track);
        k.borderStrong = juce::Colour (border); k.text = juce::Colour (text); k.textDim = juce::Colour (dim); k.textMute = juce::Colour (mute);
        k.hover = k.raised.brighter (0.12f);
        k.accent = juce::Colour (accent); k.mod = juce::Colour (mod); k.play = juce::Colour (play); k.danger = juce::Colour (0xffff5a5f);
        k.metalTop = k.bg.brighter (0.10f); k.metalBottom = k.bg.darker (0.25f); k.brush = 0.0f;
        k.led = juce::Colour (led); k.capTop = juce::Colour (capTop); k.capBottom = juce::Colour (capBottom);
        k.hardware = true;
        return k.finish();
    }
    static Skin midnight()     { return make ("Midnight",      0xff0d1117, 0xff141a23, 0xff1b2330, 0xff263041, 0xff2b3547, 0xffeef3fa, 0xff9fb0c6, 0xff5d6b80, 0xff3fd0ff, 0xffa58bff, 0xffffb347, 0xff3fd0ff, 0xff2a3344, 0xff121821); }
    static Skin carbon()       { return make ("Carbon Orange", 0xff0b0b0c, 0xff131314, 0xff1a1a1c, 0xff26262a, 0xff2c2c30, 0xfff2efe9, 0xffa9a39a, 0xff66625c, 0xffff7a1a, 0xffffc27a, 0xffffa53a, 0xffff7a1a, 0xff2e2e32, 0xff141416); }
    static Skin aurora()       { return make ("Aurora",        0xff100e18, 0xff171424, 0xff1f1b30, 0xff2b2640, 0xff332d4b, 0xfff3efff, 0xffb4abd3, 0xff6f6790, 0xff9b7bff, 0xff38e8c6, 0xff38e8c6, 0xff9b7bff, 0xff2f2a45, 0xff15121f); }
    static Skin walnut()
    {
        auto k = make ("Studio Walnut", 0xff1b1916, 0xff23201c, 0xff2b2722, 0xff38332c, 0xff3e382f, 0xfff6efe4, 0xffc7b9a4, 0xff857865, 0xfff2a33a, 0xff8fd3c0, 0xffffc46b, 0xfff2a33a, 0xff3a342c, 0xff1a1713);
        k.woodCheeks = true;
        return k;
    }
    static Skin neon()         { return make ("Psy Neon",      0xff0e0918, 0xff160f24, 0xff1e1530, 0xff2c1f45, 0xff36264f, 0xfff7f1ff, 0xffc3b2e6, 0xff7c6aa2, 0xff35f2e0, 0xffff4fd8, 0xffff5fd2, 0xffff3fd0, 0xff2e2346, 0xff130c1f); }
    static Skin ice()          { return make ("Ice",           0xff0e1416, 0xff141c1f, 0xff1a2427, 0xff253235, 0xff2a383c, 0xffeefaf6, 0xff9fbdb5, 0xff5e7a73, 0xff5cf2b5, 0xff7fb8ff, 0xffb8f7e0, 0xff5cf2b5, 0xff283538, 0xff111819); }

    // 17.12.: Obsidian Black mit goldenen Akzenten (hinten angehängt – gespeicherte Skin-Nummern bleiben gültig)
    static Skin obsidian()     { return make ("Obsidian Gold", 0xff08080a, 0xff0f0f12, 0xff17161a, 0xff25242a, 0xff302e35, 0xfff5f0e4, 0xffb3a88f, 0xff6f685a, 0xffe2b54d, 0xffb59cff, 0xff62e3d2, 0xffe2b54d, 0xff2b2924, 0xff121113); }

    // 26.12.: vier Skins mit eigenem Ornament (hinten angehängt). Die Muster sind eigene Zeichnungen (src/Ornaments.h).
    static Skin blackwork()
    {
        auto k = make ("Blackwork", 0xff070707, 0xff0e0e0e, 0xff161616, 0xff262626, 0xff333333, 0xfff4f1ea, 0xffb5b1a8, 0xff737068, 0xffece7dc, 0xff9aa6b0, 0xffe0483a, 0xffece7dc, 0xff2a2a2a, 0xff0c0c0c);
        k.ornament = ornaments::Blackwork;
        return k;
    }
    static Skin sacred()
    {
        auto k = make ("Heilige Geometrie", 0xff090b1a, 0xff0f1226, 0xff161a33, 0xff232848, 0xff2e3458, 0xfff5f1e2, 0xffb9b6cf, 0xff737396, 0xffe6c56a, 0xffa58cff, 0xff5fe0d0, 0xffe6c56a, 0xff2a2d4a, 0xff0e1020);
        k.ornament = ornaments::Sacred;
        return k;
    }
    static Skin labyrinth()
    {
        auto k = make ("Labyrinth", 0xff0e0a0f, 0xff16101a, 0xff1e1623, 0xff2e2233, 0xff3a2b40, 0xfffaf0e1, 0xffc9b8ae, 0xff85736f, 0xffff9a3c, 0xffff4fa3, 0xff3fe0c5, 0xffff9a3c, 0xff33263a, 0xff120c15);
        k.ornament = ornaments::Labyrinth;
        return k;
    }
    static Skin shaman()
    {
        auto k = make ("Schamane", 0xff120e0a, 0xff1a140e, 0xff231b13, 0xff35291d, 0xff433423, 0xfff6ead6, 0xffc4b094, 0xff85745c, 0xffe3a43c, 0xff58bfae, 0xffe5653c, 0xffe3a43c, 0xff3a2d1f, 0xff150f0a);
        k.ornament = ornaments::Shaman;
        return k;
    }

    static juce::StringArray names()
    {
        return { "Midnight", "Carbon Orange", "Aurora", "Studio Walnut", "Psy Neon", "Ice", "Graphit (klassisch)", "Obsidian Gold",
                 "Blackwork", "Heilige Geometrie", "Labyrinth", "Schamane" };
    }
    static Skin byIndex (int i)
    {
        switch (i)
        {
            case 1: return carbon(); case 2: return aurora(); case 3: return walnut(); case 4: return neon(); case 5: return ice(); case 6: return graphit(); case 7: return obsidian();
            case 8: return blackwork(); case 9: return sacred(); case 10: return labyrinth(); case 11: return shaman();
            default: return midnight();
        }
    }
    // Auswahl gilt für alle Projekte: Datei im FractalKeys-Ordner (Dokumente)
    static juce::File settingsFile()
    {
        return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("FractalKeys").getChildFile ("skin2.txt");   // neue Skin-Liste (Runde 3)
    }
    static int savedIndex()
    {
        const auto f = settingsFile();
        return f.existsAsFile() ? juce::jlimit (0, names().size() - 1, f.loadFileAsString().trim().getIntValue()) : 0;   // Standard: Midnight
    }
    static void saveIndex (int i)
    {
        const auto f = settingsFile();
        f.getParentDirectory().createDirectory();
        f.replaceWithText (juce::String (juce::jlimit (0, names().size() - 1, i)));   // 26.12.: vorher auf 6 begrenzt – „Obsidian Gold“ (7) wurde als Graphit gespeichert
    }
};

// Aktiver Skin (Standard seit 15.12. = Aluminium & Holz). Die gespeicherte Auswahl wird in createEditor()
// geladen, vor dem Aufbau des Fensters (keine Datei-Zugriffe beim Laden der Bibliothek).
inline Skin& activeSkin() { static Skin s = Skin::midnight(); return s; }
inline int& skinOverride() { static int v = -1; return v; }   // Screenshot-Werkzeug: bestimmten Skin erzwingen
inline void loadSavedSkin() { activeSkin() = Skin::byIndex (skinOverride() >= 0 ? skinOverride() : Skin::savedIndex()); }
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
// 17.12.: Großschreibung mit Umlauten (juce::String::toUpperCase lässt ä/ö/ü klein -> „HöREN“)
inline juce::String upperDE (const juce::String& t)
{
    return t.toUpperCase().replace (juce::String::fromUTF8 ("ä"), juce::String::fromUTF8 ("Ä"))
                          .replace (juce::String::fromUTF8 ("ö"), juce::String::fromUTF8 ("Ö"))
                          .replace (juce::String::fromUTF8 ("ü"), juce::String::fromUTF8 ("Ü"));
}

// 17.12.: Einstellungen, die für die ganze Installation gelten (nicht pro Projekt) – kleine Merker-Dateien wie skin2.txt
inline juce::File globalFlagFile (const juce::String& name)
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("FractalKeys").getChildFile (name);
}
inline bool globalFlag (const juce::String& name) { return globalFlagFile (name).existsAsFile(); }
inline void setGlobalFlag (const juce::String& name) { auto f = globalFlagFile (name); f.getParentDirectory().createDirectory(); f.replaceWithText ("1"); }
inline void clearGlobalFlag (const juce::String& name) { globalFlagFile (name).moveToTrash(); }   // nichts löschen: in den Papierkorb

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
        g.drawText (upperDE (title), r.getX() + S::md, r.getY(), r.getWidth() - 2 * S::md, S::titleH, juce::Justification::centredLeft);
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
    // 15.12. (Runde 3): Hintergrund – ruhiger Verlauf, keine Linien
    inline void metal (juce::Graphics& g, juce::Rectangle<float> r)
    {
        const auto& k = activeSkin();
        g.setGradientFill (juce::ColourGradient (k.metalTop, r.getX(), r.getY(), k.metalBottom, r.getX(), r.getBottom(), false));
        g.fillRect (r);
        // sehr weiches Akzent-Licht oben links (Tiefe ohne Textur)
        g.setGradientFill (juce::ColourGradient (k.accent.withAlpha (0.05f), r.getX() + r.getWidth() * 0.2f, r.getY(),
                                                 juce::Colours::transparentBlack, r.getX() + r.getWidth() * 0.2f, r.getY() + r.getHeight() * 0.6f, true));
        g.fillRect (r);
    }
    // Holz-Seitenteil (Studio Walnut): Nussbaum mit sichtbarer, weicher Maserung
    inline void wood (juce::Graphics& g, juce::Rectangle<float> r)
    {
        juce::ColourGradient wg (juce::Colour (0xff6b3f22), r.getX(), 0, juce::Colour (0xff3a2112), r.getRight(), 0, false);
        wg.addColour (0.45, juce::Colour (0xff5a331b));
        g.setGradientFill (wg);
        g.fillRect (r);
        for (int i = 0; i < 9; ++i)   // Maserung: lange, weiche Wellen
        {
            juce::Path p;
            const float x0 = r.getX() + r.getWidth() * (0.1f + 0.1f * (float) i);
            p.startNewSubPath (x0, r.getY());
            for (float y = r.getY(); y <= r.getBottom(); y += 24.0f)
                p.lineTo (x0 + std::sin (y * 0.013f + (float) i * 1.7f) * r.getWidth() * 0.08f, y);
            g.setColour (juce::Colour (0xff2a160a).withAlpha (0.18f + 0.04f * (float) (i % 3)));
            g.strokePath (p, juce::PathStrokeType (0.9f + 0.4f * (float) (i % 2)));
        }
        g.setColour (juce::Colours::white.withAlpha (0.07f)); g.fillRect (r.getX(), r.getY(), 1.0f, r.getHeight());
        g.setColour (juce::Colours::black.withAlpha (0.6f));  g.fillRect (r.getRight() - 1.0f, r.getY(), 1.0f, r.getHeight());
    }
    inline void cheek (juce::Graphics& g, juce::Rectangle<float> r) { wood (g, r); }
    // Kopfzeile / Leiste
    inline void bar (juce::Graphics& g, juce::Rectangle<float> r)
    {
        const auto& k = activeSkin();
        g.setGradientFill (juce::ColourGradient (k.surface.brighter (0.04f), 0, r.getY(), k.surface, 0, r.getBottom(), false));
        g.fillRect (r);
        g.setColour (k.borderStrong); g.fillRect (r.getX(), r.getBottom() - 1.0f, r.getWidth(), 1.0f);
        g.setGradientFill (juce::ColourGradient (k.accent.withAlpha (0.0f), r.getX(), 0, k.accent.withAlpha (0.0f), r.getRight(), 0, false));
        juce::ColourGradient line (k.accent.withAlpha (0.0f), r.getX(), 0, k.accent.withAlpha (0.0f), r.getRight(), 0, false);
        line.addColour (0.5, k.accent.withAlpha (0.45f));
        g.setGradientFill (line);
        g.fillRect (r.getX(), r.getBottom() - 1.0f, r.getWidth(), 1.0f);   // feine Akzent-Linie, zur Mitte hin leuchtend
    }
    // Funktionsbereich: Karte mit weichem Verlauf, feinem Rand und Titel mit Akzent-Punkt
    inline void section (juce::Graphics& g, juce::Rectangle<int> ri, const juce::String& title, int titleH)
    {
        const auto& k = activeSkin();
        const auto r = ri.toFloat();
        g.setColour (juce::Colours::black.withAlpha (0.25f));
        g.fillRoundedRectangle (r.translated (0.0f, 1.5f), 8.0f);
        g.setGradientFill (juce::ColourGradient (k.surface.brighter (0.03f), 0, r.getY(), k.surface.darker (0.08f), 0, r.getBottom(), false));
        g.fillRoundedRectangle (r, 8.0f);
        g.setColour (k.borderStrong);
        g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.035f));
        g.drawHorizontalLine (ri.getY() + 1, r.getX() + 8.0f, r.getRight() - 8.0f);
        if (title.isNotEmpty())
        {
            g.setColour (k.borderStrong.withAlpha (0.7f));
            g.drawHorizontalLine (ri.getY() + titleH, r.getX() + 10.0f, r.getRight() - 10.0f);
            g.setColour (k.accent);
            g.fillEllipse (r.getX() + 12.0f, r.getY() + (float) titleH * 0.5f - 2.5f, 5.0f, 5.0f);
            g.setColour (k.textDim);
            g.setFont (T::font (11.0f, true).withExtraKerningFactor (0.14f));
            g.drawText (upperDE (title), ri.getX() + 24, ri.getY() + 4, ri.getWidth() - 36, titleH - 8, juce::Justification::centredLeft);
            // 26.12.: Skins mit Ornament – kleines Motiv am rechten Ende der Titelzeile (nur wenn dort Platz ist)
            if (k.ornament != 0 && ri.getWidth() > 520)
                ornaments::titleStrip (g, juce::Rectangle<float> (r.getRight() - 112.0f, r.getY() + 5.0f, 100.0f, (float) titleH - 10.0f), k.ornament, k.accent.interpolatedWith (k.textDim, 0.5f));
        }
    }
    // Eingelassene Fläche (Display, Feld)
    inline void inset (juce::Graphics& g, juce::Rectangle<float> r, float corner = 3.0f, juce::Colour fill = juce::Colour (0xff0f1012))
    {
        const auto& k = activeSkin();
        (void) fill;
        const auto well = k.bg.darker (0.35f);
        g.setColour (well);
        g.fillRoundedRectangle (r, corner + 1.0f);
        g.setColour (k.borderStrong);
        g.drawRoundedRectangle (r.reduced (0.5f), corner + 1.0f, 1.0f);
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.drawHorizontalLine ((int) r.getY() + 1, r.getX() + 3.0f, r.getRight() - 3.0f);
    }
    // 16.12. (Serum-Stil): Taste dunkel und flach, feine Lichtkante oben, Rand nur angedeutet
    inline void key (juce::Graphics& g, juce::Rectangle<float> r, bool over, bool down, float alpha)
    {
        const auto& k = activeSkin();
        auto fill = k.raised.interpolatedWith (k.surface, 0.35f);
        if (over) fill = fill.brighter (0.18f);
        if (down) fill = fill.darker (0.25f);
        g.setColour (fill.withMultipliedAlpha (alpha));
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (k.bg.darker (0.3f).withMultipliedAlpha (alpha));
        g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f);
        if (! down)
        {
            g.setColour (juce::Colours::white.withAlpha (over ? 0.10f : 0.06f).withMultipliedAlpha (alpha));
            g.drawHorizontalLine ((int) r.getY() + 1, r.getX() + 3.0f, r.getRight() - 3.0f);
        }
    }
    // 16.12.: aktive Taste – Akzent-Fläche (leicht), Akzent-Rand, leuchtende Linie unten
    inline void keyOn (juce::Graphics& g, juce::Rectangle<float> r, float alpha)
    {
        const auto& k = activeSkin();
        g.setColour (k.accent.withAlpha (0.16f * alpha));
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (k.accent.withAlpha (0.65f * alpha));
        g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f);
        g.setColour (k.accent.withAlpha (0.9f * alpha));
        g.fillRoundedRectangle (r.getX() + r.getWidth() * 0.25f, r.getBottom() - 2.5f, r.getWidth() * 0.5f, 1.6f, 0.8f);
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
    // 16.12. (Serum-Stil): schmaler leuchtender Wertebogen mit Abstand zur Kappe, matte Kappe mit Lichtkante,
    // heller Zeiger bis an den Rand. Ruhig, präzise, keine dicken Ringe.
    inline void knob (juce::Graphics& g, juce::Rectangle<float> bounds, float angle, float start, float end, float from,
                      bool hot, float alpha)
    {
        const auto& k = activeSkin();
        const float r = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto c = bounds.getCentre();
        auto am = [alpha] (juce::Colour col) { return col.withMultipliedAlpha (alpha); };
        const float rr = r - 2.0f;               // Bogen
        const float sw = juce::jlimit (2.0f, 3.0f, r * 0.11f);
        juce::Path track;
        track.addCentredArc (c.x, c.y, rr, rr, 0.0f, start, end, true);
        g.setColour (am (k.track.brighter (0.1f)));
        g.strokePath (track, juce::PathStrokeType (sw, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        if (std::abs (angle - from) > 0.01f)
        {
            juce::Path val;
            val.addCentredArc (c.x, c.y, rr, rr, 0.0f, juce::jmin (from, angle), juce::jmax (from, angle), true);
            g.setColour (am (k.accent.withAlpha (hot ? 0.28f : 0.16f)));
            g.strokePath (val, juce::PathStrokeType (sw * 3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));   // Glow
            g.setColour (am (k.accent.brighter (hot ? 0.25f : 0.1f)));
            g.strokePath (val, juce::PathStrokeType (sw, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        const float dr = rr - sw - 4.0f;         // Kappe
        // Schatten
        g.setColour (am (juce::Colours::black.withAlpha (0.55f)));
        g.fillEllipse (c.x - dr - 1.0f, c.y - dr + 1.5f, dr * 2 + 2.0f, dr * 2 + 2.0f);
        // Rand (dunkel) + Körper (matt, von oben beleuchtet)
        const auto body = k.raised.interpolatedWith (k.text, hot ? 0.48f : 0.40f);   // helle, matte Kappe wie bei Serum
        g.setColour (am (k.bg.darker (0.5f)));
        g.fillEllipse (c.x - dr, c.y - dr, dr * 2, dr * 2);
        const float br = dr - 1.2f;
        g.setGradientFill (juce::ColourGradient (am (body), c.x, c.y - br, am (k.raised.interpolatedWith (k.text, 0.12f)), c.x, c.y + br, false));
        g.fillEllipse (c.x - br, c.y - br, br * 2, br * 2);
        // Lichtkante oben
        juce::Path rim;
        rim.addCentredArc (c.x, c.y, br - 0.6f, br - 0.6f, 0.0f, -2.2f, 2.2f, true);
        g.setColour (am (juce::Colours::white.withAlpha (0.16f)));
        g.strokePath (rim, juce::PathStrokeType (1.0f));
        // Zeiger: vom inneren Drittel bis an die Kante
        const juce::Point<float> p0 (c.x + std::sin (angle) * br * 0.30f, c.y - std::cos (angle) * br * 0.30f);
        const juce::Point<float> p1 (c.x + std::sin (angle) * br * 0.92f, c.y - std::cos (angle) * br * 0.92f);
        g.setColour (am (juce::Colours::black.withAlpha (0.35f)));
        g.drawLine ({ p0, p1 }, 3.6f);
        g.setColour (am (juce::Colours::white.withAlpha (0.95f)));
        g.drawLine ({ p0, p1 }, 1.8f);
    }
}

// ---------------- Ein/Aus: Power-Taster (16.12., Serum-Stil) ----------------
// Kleines quadratisches Feld: an = leuchtet voll in der Akzentfarbe (mit Glow), aus = dunkel eingelassen.
// Gleicher Platz wie früher (Breite = 1.75 x Höhe), damit kein Layout bricht; das Feld sitzt links darin.
inline float switchHeight (float avail) { return juce::jlimit (10.0f, 18.0f, avail); }
inline float switchWidth (float avail) { return switchHeight (avail) * 1.75f; }
inline void drawSwitch (juce::Graphics& g, juce::Rectangle<float> area, bool on, float alpha = 1.0f, bool over = false, bool centred = false)
{
    const auto& k = activeSkin();
    const float h = switchHeight (area.getHeight()), w = h * 1.75f;
    const float x = centred ? area.getCentreX() - w * 0.5f : area.getX();
    const float sz = h;
    const juce::Rectangle<float> box (x + (w - sz) * 0.5f, area.getCentreY() - sz * 0.5f, sz, sz);
    auto am = [alpha] (juce::Colour c) { return c.withMultipliedAlpha (alpha); };
    const float rad = sz * 0.22f;
    if (on)
    {
        g.setColour (am (k.accent.withAlpha (0.25f)));
        g.fillRoundedRectangle (box.expanded (2.5f), rad + 2.0f);
        g.setGradientFill (juce::ColourGradient (am (k.accent.brighter (0.35f)), box.getX(), box.getY(),
                                                 am (k.accent.darker (0.2f)), box.getX(), box.getBottom(), false));
        g.fillRoundedRectangle (box, rad);
        g.setColour (am (juce::Colours::white.withAlpha (0.35f)));
        g.drawHorizontalLine ((int) box.getY() + 1, box.getX() + 2.0f, box.getRight() - 2.0f);
        // Power-Punkt in der Mitte
        const float d = sz * 0.28f;
        g.setColour (am (k.bg.withAlpha (0.75f)));
        g.fillEllipse (box.getCentreX() - d * 0.5f, box.getCentreY() - d * 0.5f, d, d);
    }
    else
    {
        g.setColour (am (k.bg.darker (0.45f)));
        g.fillRoundedRectangle (box, rad);
        g.setColour (am (over ? k.accent.withAlpha (0.6f) : k.borderStrong.brighter (0.15f)));
        g.drawRoundedRectangle (box.reduced (0.5f), rad, 1.0f);
        const float d = sz * 0.28f;
        g.setColour (am (k.track.brighter (0.2f)));
        g.fillEllipse (box.getCentreX() - d * 0.5f, box.getCentreY() - d * 0.5f, d, d);
    }
}
// Text-Taste mit Rolle „switch“: Hintergrund neutral, Schalter links, Text rechts davon
inline bool isSwitchButton (const juce::Button& b) { return b.getProperties()["role"].toString() == "switch"; }
inline void drawSwitchButton (juce::Graphics& g, juce::Button& b, bool over)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const float alpha = b.isEnabled() ? 1.0f : 0.4f;
    if (hw()) HW::key (g, r, over, false, alpha);
    else
    {
        g.setColour ((over ? C::hover : C::raised).withMultipliedAlpha (alpha));
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (C::borderStrong.withMultipliedAlpha (alpha));
        g.drawRoundedRectangle (r, 4.0f, 1.0f);
    }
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
            if (on) HW::keyOn (g, r, alpha);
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
        g.setColour ((b.getToggleState() ? (hw() ? C::accent.brighter (0.3f) : C::accent) : (hw() ? C::text.withAlpha (0.86f) : C::text)).withMultipliedAlpha (alpha));
        g.setFont (T::font (T::body, hw()));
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
            a.startNewSubPath (ax - 3.5f, ay - 1.5f);
            a.lineTo (ax, ay + 2.0f);
            a.lineTo (ax + 3.5f, ay - 1.5f);
            g.setColour ((box.isMouseOver (true) ? C::accent : C::textDim).withMultipliedAlpha (alpha));
            g.strokePath (a, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            if (box.isMouseOver (true)) { g.setColour (C::accent.withAlpha (0.45f * alpha)); g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f); }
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
