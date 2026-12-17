#pragma once
// ============================================================================
// Zusätzliche Ansichten für die Akkord-Section (Dezember 2026):
//   VoicingView    – „Voicing-Kosmos“: zeigt live, wie der Spread die Akkordtöne im Raum verteilt
//   LibraryBrowser – Melody & Chord Preset Library (eigenständig, getrennt von den Bassline-Presets)
// Beide lesen nur aus dem Processor bzw. rufen seine öffentlichen Funktionen auf.
// ============================================================================
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include "ArpPages.h"

// ---------------------------------------------------------------------------- Voicing-Kosmos
class VoicingView : public juce::Component, private juce::Timer
{
public:
    explicit VoicingView (FractalKeysProcessor& p) : proc (p) { setInterceptsMouseClicks (false, false); }
    void visibilityChanged() override { if (isVisible()) startTimerHz (30); else stopTimer(); }

    void paint (juce::Graphics& g) override
    {
        using namespace ArpLook;
        auto r = getLocalBounds().toFloat();
        spaceBackground (g, r, 0.0f);
        const int idx = std::max (0, proc.playingChord.load());
        const auto now = proc.voicingPreview (idx);
        const auto ghost = proc.voicingPreview (idx, 0.5f);
        const float spread = proc.value ("progSpread");
        g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
        g.setColour (dimC);
        auto head = r.reduced (8.0f, 4.0f).removeFromTop (14.0f);
        g.drawText (juce::String::fromUTF8 ("VOICING-KOSMOS"), head, juce::Justification::centredLeft);
        g.setColour (juce::Colour (0xff6bea6b));
        g.drawText (std::abs (spread - 0.5f) < 0.01f ? juce::String::fromUTF8 ("Spread Mitte")
                                                     : juce::String::fromUTF8 (spread < 0.5f ? "Eng " : "Weit ") + juce::String (juce::roundToInt (std::abs (spread - 0.5f) * 200.0f)) + " %",
                    head, juce::Justification::centredRight);
        auto area = r.reduced (6.0f).withTrimmedTop (14.0f).withTrimmedBottom (12.0f);
        const auto c = area.getCentre();
        const float R = std::min (area.getWidth(), area.getHeight()) * 0.5f;
        // Oktav-Ringe (innen tief, außen hoch)
        for (int o = 0; o < 6; ++o)
        {
            const float rr = radiusOf (36 + o * 12, R);
            g.setColour (juce::Colour (0xff5b8cff).withAlpha (o % 2 == 0 ? 0.16f : 0.08f));
            g.drawEllipse (c.x - rr, c.y - rr, rr * 2.0f, rr * 2.0f, 1.0f);
        }
        // Quintenzirkel-Speichen
        for (int k = 0; k < 12; ++k)
        {
            const float a = angleOf (k * 7);
            g.setColour (Design::C::textDim.withAlpha (0.10f));
            g.drawLine (c.x, c.y, c.x + R * std::cos (a), c.y + R * std::sin (a), 0.6f);
        }
        if (now.empty())
        {
            g.setColour (dimC);
            g.drawText (juce::String::fromUTF8 ("Noch keine Akkorde"), area, juce::Justification::centred);
            return;
        }
        // Geister = Lage ohne Spread, Linien zeigen das Auseinanderziehen
        auto pos = [&] (int note) { const float a = angleOf (note), rr = radiusOf (note, R); return juce::Point<float> (c.x + rr * std::cos (a), c.y + rr * std::sin (a)); };
        for (int n : ghost)
        {
            const auto q = pos (n);
            g.setColour (juce::Colours::white.withAlpha (0.22f));
            g.drawEllipse (q.x - 4.0f, q.y - 4.0f, 8.0f, 8.0f, 1.0f);
        }
        std::vector<int> gs (ghost), ns (now);
        std::sort (gs.begin(), gs.end());
        std::sort (ns.begin(), ns.end());
        for (size_t k = 0; k < ns.size(); ++k)
        {
            // gleiche Tonklasse im Geister-Akkord suchen
            for (int gn : gs)
                if (psy::posMod (gn - ns[k], 12) == 0 && gn != ns[k])
                {
                    const auto a = pos (gn), b = pos (ns[k]);
                    g.setColour (juce::Colour (0xff6bea6b).withAlpha (0.45f));
                    g.drawArrow (juce::Line<float> (a, b), 1.0f, 5.0f, 5.0f);
                    break;
                }
        }
        // Akkord-Form
        juce::Path shape;
        for (size_t k = 0; k < ns.size(); ++k) { const auto q = pos (ns[k]); if (k == 0) shape.startNewSubPath (q); else shape.lineTo (q); }
        shape.closeSubPath();
        g.setColour (juce::Colour (0xff4fe3c1).withAlpha (0.10f));
        g.fillPath (shape);
        g.setColour (juce::Colour (0xff4fe3c1).withAlpha (0.55f));
        g.strokePath (shape, juce::PathStrokeType (1.2f));
        // Töne als Planeten (tief = groß und warm, hoch = klein und hell)
        for (int n : ns)
        {
            const auto q = pos (n);
            const float t = juce::jlimit (0.0f, 1.0f, (float) (n - 30) / 66.0f);
            const float sz = 9.0f - 3.5f * t;
            const auto col = juce::Colour (0xffffc857).interpolatedWith (Design::C::accent, t);
            g.setColour (col.withAlpha (0.25f));
            g.fillEllipse (q.x - sz, q.y - sz, sz * 2.0f, sz * 2.0f);
            g.setColour (col);
            g.fillEllipse (q.x - sz * 0.5f, q.y - sz * 0.5f, sz, sz);
            g.setColour (textC.withAlpha (0.85f));
            g.setFont (juce::FontOptions (9.0f));
            g.drawText (juce::String (noteName (n)) + juce::String (n / 12 - 1), juce::Rectangle<float> (q.x - 16.0f, q.y + sz * 0.5f, 32.0f, 11.0f), juce::Justification::centred);
        }
        g.setColour (dimC);
        g.setFont (juce::FontOptions (9.5f));
        const int span = ns.back() - ns.front();
        g.drawText (juce::String::fromUTF8 ("Umfang ") + juce::String (span / 12) + juce::String::fromUTF8 (" Okt. ") + juce::String (span % 12) + juce::String::fromUTF8 (" HT  ·  innen tief, außen hoch"),
                    r.reduced (8.0f, 2.0f).removeFromBottom (12.0f), juce::Justification::centred);
    }

private:
    static float angleOf (int note) { return juce::MathConstants<float>::twoPi * (float) psy::posMod (note * 7, 12) / 12.0f - juce::MathConstants<float>::halfPi; }
    static float radiusOf (int note, float R) { return R * juce::jlimit (0.10f, 0.98f, 0.10f + 0.88f * (float) (note - 30) / 66.0f); }
    void timerCallback() override
    {
        const int idx = std::max (0, proc.playingChord.load());
        const auto now = proc.voicingPreview (idx);
        int h = idx * 131 + proc.progVersion.load() * 7;
        for (int n : now) h = (int) ((uint32_t) h * 31u + (uint32_t) (n));
        if (h != lastHash) { lastHash = h; repaint(); }
    }
    FractalKeysProcessor& proc;
    int lastHash = 0;
};

// ---------------------------------------------------------------------------- kleine Notenansicht
class LibPreviewView : public juce::Component
{
public:
    void set (const psy::library::Preset* p) { has = p != nullptr; if (has) preset = *p; repaint(); }
    void paint (juce::Graphics& g) override
    {
        using namespace ArpLook;
        auto r = getLocalBounds().toFloat();
        g.setColour (space0.withAlpha (0.8f));
        g.fillRoundedRectangle (r, 6.0f);
        if (! has) return;
        const double len = std::max (1.0, preset.lengthBeats());
        int lo = 127, hi = 0;
        for (auto& n : preset.melody) { lo = std::min (lo, n.note); hi = std::max (hi, n.note); }
        std::vector<std::vector<int>> chordNotes;
        for (auto& c : preset.chords) { chordNotes.push_back (psy::harmony::voiceLead (c.chord, {}, 57)); for (int n : chordNotes.back()) { lo = std::min (lo, n); hi = std::max (hi, n); } }
        if (lo > hi) return;
        lo -= 2; hi += 2;
        auto in = r.reduced (6.0f);
        auto x = [&] (double b) { return in.getX() + (float) (b / len) * in.getWidth(); };
        auto y = [&] (int n) { return in.getBottom() - (float) (n - lo) / (float) std::max (1, hi - lo) * in.getHeight(); };
        for (double b = 0.0; b <= len + 1e-9; b += 4.0)
        {
            g.setColour (dimC.withAlpha (0.25f));
            g.drawVerticalLine ((int) x (b), in.getY(), in.getBottom());
        }
        const float nh = std::max (2.0f, in.getHeight() / (float) std::max (8, hi - lo) * 0.9f);
        double b0 = 0.0;
        for (size_t k = 0; k < preset.chords.size(); ++k)
        {
            for (int n : chordNotes[k])
            {
                g.setColour (juce::Colour (0xff6bea6b).withAlpha (0.45f));
                g.fillRoundedRectangle (x (b0), y (n) - nh * 0.5f, std::max (2.0f, x (b0 + preset.chords[k].beats) - x (b0) - 2.0f), nh, 2.0f);
            }
            b0 += preset.chords[k].beats;
        }
        for (auto& n : preset.melody)
        {
            g.setColour (juce::Colour (0xffffc857));
            g.fillRoundedRectangle (x (n.start), y (n.note) - nh * 0.5f, std::max (2.0f, x (n.start + n.len) - x (n.start) - 1.0f), nh, 2.0f);
        }
    }
private:
    psy::library::Preset preset;
    bool has = false;
};

// ---------------------------------------------------------------------------- Library-Browser
class LibraryBrowser : public juce::Component, private juce::ListBoxModel, private juce::Timer
{
public:
    LibraryBrowser (FractalKeysProcessor& p, std::function<void (const juce::String&)> info, std::function<void()> closed)
        : proc (p), onInfo (std::move (info)), onClose (std::move (closed))
    {
        auto tb = [this] (juce::TextButton& b, const char* text, juce::Colour col)
        {
            b.setButtonText (juce::String::fromUTF8 (text));
            b.setColour (juce::TextButton::buttonColourId, col);
            addAndMakeVisible (b);
        };
        tb (tabMel, "MELODIEN", Design::C::raised);
        tb (tabChd, "AKKORDE", Design::C::raised);
        for (auto* t : { &tabMel, &tabChd })
        {
            t->setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff6bea6b));
            t->setColour (juce::TextButton::textColourOnId, ArpLook::space0);
        }
        tabMel.onClick = [this] { list = 0; refilter(); };
        tabChd.onClick = [this] { list = 1; refilter(); };
        tb (closeBtn, "X", juce::Colour (0xff4a1d27));
        closeBtn.onClick = [this] { proc.libPreviewStop(); if (onClose) onClose(); };
        tb (playBtn, "▶ VORSCHAU", juce::Colour (0xff1f6b5c));
        playBtn.onClick = [this] { togglePreview(); };
        tb (favBtn, "★ FAVORIT", juce::Colour (0xff3a3320));
        favBtn.onClick = [this] { toggleFav(); };
        tb (loadBtn, "LADEN", juce::Colour (0xff2b6e3a));
        closeBtn.getProperties().set ("role", "danger");   // D3: Rollen statt Einzelfarben (Hardware-Skin)
        loadBtn.getProperties().set ("role", "primary");
        loadBtn.onClick = [this] { loadAndClose(); };
        tb (prevBtn, "<", Design::C::raised);
        tb (nextBtn, ">", Design::C::raised);
        prevBtn.onClick = [this] { step (-1); };
        nextBtn.onClick = [this] { step (1); };
        tb (importBtn, "MIDI IMPORTIEREN …", Design::C::raised);
        importBtn.onClick = [this] { importMidi(); };
        tb (saveBtn, "AKTUELLES SPEICHERN", Design::C::raised);
        saveBtn.onClick = [this] { saveCurrent(); };
        tb (folderBtn, "ORDNER", Design::C::raised);
        folderBtn.onClick = [] { FractalKeysProcessor::chordLibraryFolder().startAsProcess(); };

        auto combo = [this] (juce::ComboBox& c, juce::StringArray items, int sel)
        {
            c.addItemList (items, 1);
            c.setSelectedItemIndex (sel, juce::dontSendNotification);
            c.onChange = [this] { refilter(); };
            addAndMakeVisible (c);
        };
        combo (genreBox, { juce::String::fromUTF8 ("Alle Genres") }, 0);
        juce::StringArray keys { juce::String::fromUTF8 ("Alle Tonarten") };
        for (int k = 0; k < 12; ++k) keys.add (ArpLook::noteName (k));
        combo (keyBox, keys, 0);
        combo (bpmBox, { juce::String::fromUTF8 ("Alle BPM"), "< 125", "125 - 139", "140 - 154", "155 +" }, 0);
        juce::StringArray moods { juce::String::fromUTF8 ("Alle Stimmungen") };
        for (auto* m : psy::library::moodNames()) moods.add (juce::String::fromUTF8 (m));
        combo (moodBox, moods, 0);
        favOnly.setButtonText (juce::String::fromUTF8 ("nur ★"));
        favOnly.onClick = [this] { refilter(); };
        addAndMakeVisible (favOnly);

        auto opt = [this] (juce::ComboBox& c, juce::StringArray items, int sel)
        {
            c.addItemList (items, 1);
            c.setSelectedItemIndex (sel, juce::dontSendNotification);
            addAndMakeVisible (c);
        };
        opt (whatBox, { juce::String::fromUTF8 ("Melodie + Akkorde"), juce::String::fromUTF8 ("Nur Melodie"), juce::String::fromUTF8 ("Nur Akkorde") }, 0);
        opt (keyModeBox, { juce::String::fromUTF8 ("In meine Tonart"), juce::String::fromUTF8 ("Original-Tonart übernehmen") }, 0);
        opt (octBox, { "-2 Okt", "-1 Okt", "Oktave 0", "+1 Okt", "+2 Okt" }, 2);
        opt (tempoBox, { juce::String::fromUTF8 ("Tempo wie Projekt"), juce::String::fromUTF8 ("Halbe Geschwindigkeit"), juce::String::fromUTF8 ("Doppelte Geschwindigkeit") }, 0);
        for (auto* l : { &lWhat, &lKey, &lOct, &lTempo })
        {
            l->setFont (juce::FontOptions (11.0f));
            l->setColour (juce::Label::textColourId, ArpLook::dimC);
            addAndMakeVisible (*l);
        }
        lWhat.setText (juce::String::fromUTF8 ("Laden"), juce::dontSendNotification);
        lKey.setText (juce::String::fromUTF8 ("Tonart"), juce::dontSendNotification);
        lOct.setText (juce::String::fromUTF8 ("Oktave"), juce::dontSendNotification);
        lTempo.setText (juce::String::fromUTF8 ("Tempo"), juce::dontSendNotification);
        nameEdit.setTextToShowWhenEmpty (juce::String::fromUTF8 ("Name für „Aktuelles speichern“"), ArpLook::dimC);
        addAndMakeVisible (nameEdit);
        status.setFont (juce::FontOptions (11.5f));
        status.setColour (juce::Label::textColourId, juce::Colour (0xffe8c37a));
        addAndMakeVisible (status);
        detail.setFont (juce::FontOptions (12.0f));
        detail.setColour (juce::Label::textColourId, ArpLook::textC);
        detail.setJustificationType (juce::Justification::topLeft);
        addAndMakeVisible (detail);
        addAndMakeVisible (preview);
        listBox.setModel (this);
        listBox.setRowHeight (24);
        listBox.setColour (juce::ListBox::backgroundColourId, ArpLook::space0.withAlpha (0.6f));
        addAndMakeVisible (listBox);
        reloadAll();
        refilter();
        startTimerHz (8);
        setWantsKeyboardFocus (true);
    }
    ~LibraryBrowser() override { proc.libPreviewStop(); }

    void paint (juce::Graphics& g) override
    {
        using namespace ArpLook;
        auto r = getLocalBounds().toFloat();
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.fillRect (r);
        auto box = panel.toFloat();
        if (Design::hw())   // D3: Hardware-Skin – Metall-Gehäuse mit graviertem Rand
        {
            Design::HW::metal (g, box);
            Design::HW::section (g, panel, {}, 0);
        }
        else
        {
            g.setGradientFill (juce::ColourGradient (space1, box.getCentreX(), box.getY(), space0, box.getCentreX(), box.getBottom(), false));
            g.fillRoundedRectangle (box, 12.0f);
            g.setColour (juce::Colour (0xff6bea6b).withAlpha (0.6f));
            g.drawRoundedRectangle (box, 12.0f, 1.5f);
        }
        g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
        g.setColour (textC);
        g.drawText (juce::String::fromUTF8 ("MELODY & CHORD LIBRARY"), box.reduced (16.0f, 10.0f).removeFromTop (22.0f), juce::Justification::centredLeft);
        g.setFont (juce::FontOptions (11.0f));
        g.setColour (dimC);
        g.drawText (juce::String::fromUTF8 ("eigenständig – getrennt von den Bassline-Presets  ·  Doppelklick = laden"),
                    box.reduced (16.0f, 10.0f).removeFromTop (22.0f).withTrimmedLeft (220.0f), juce::Justification::centredLeft);
    }

    void resized() override
    {
        panel = getLocalBounds().withSizeKeepingCentre (std::min (getWidth() - 20, 900), std::min (getHeight() - 20, 600));
        {
            // verschiebbar: an der Titelzeile ziehen (bleibt im Fenster)
            const int mx = (getWidth() - panel.getWidth()) / 2, my = (getHeight() - panel.getHeight()) / 2;
            dragOff.x = juce::jlimit (-mx, mx, dragOff.x); dragOff.y = juce::jlimit (-my, my, dragOff.y);
            panel.translate (dragOff.x, dragOff.y);
        }
        auto r = panel.reduced (14, 10);
        auto top = r.removeFromTop (24);
        closeBtn.setBounds (top.removeFromRight (30));
        r.removeFromTop (8);
        auto tabs = r.removeFromTop (28);
        tabMel.setBounds (tabs.removeFromLeft (120)); tabs.removeFromLeft (4);
        tabChd.setBounds (tabs.removeFromLeft (120)); tabs.removeFromLeft (16);
        genreBox.setBounds (tabs.removeFromLeft (180)); tabs.removeFromLeft (6);
        keyBox.setBounds (tabs.removeFromLeft (110)); tabs.removeFromLeft (6);
        bpmBox.setBounds (tabs.removeFromLeft (100)); tabs.removeFromLeft (6);
        moodBox.setBounds (tabs.removeFromLeft (130)); tabs.removeFromLeft (6);
        favOnly.setBounds (tabs);
        r.removeFromTop (8);
        auto bottom = r.removeFromBottom (22);
        status.setBounds (bottom);
        r.removeFromBottom (6);
        auto row2 = r.removeFromBottom (28);
        importBtn.setBounds (row2.removeFromLeft (160)); row2.removeFromLeft (6);
        folderBtn.setBounds (row2.removeFromLeft (80)); row2.removeFromLeft (16);
        nameEdit.setBounds (row2.removeFromLeft (220)); row2.removeFromLeft (6);
        saveBtn.setBounds (row2.removeFromLeft (180));
        r.removeFromBottom (8);
        auto row1 = r.removeFromBottom (46);
        auto lab = [] (juce::Label& l, juce::Component& c, juce::Rectangle<int> b) { l.setBounds (b.removeFromTop (16)); c.setBounds (b.removeFromTop (26)); };
        lab (lWhat, whatBox, row1.removeFromLeft (150)); row1.removeFromLeft (6);
        lab (lKey, keyModeBox, row1.removeFromLeft (190)); row1.removeFromLeft (6);
        lab (lOct, octBox, row1.removeFromLeft (90)); row1.removeFromLeft (6);
        lab (lTempo, tempoBox, row1.removeFromLeft (180)); row1.removeFromLeft (10);
        auto btns = row1.withTrimmedTop (16);
        prevBtn.setBounds (btns.removeFromLeft (30)); btns.removeFromLeft (4);
        loadBtn.setBounds (btns.removeFromLeft (90)); btns.removeFromLeft (4);
        nextBtn.setBounds (btns.removeFromLeft (30));
        r.removeFromBottom (8);
        auto right = r.removeFromRight (300);
        r.removeFromRight (10);
        listBox.setBounds (r);
        detail.setBounds (right.removeFromTop (92));
        right.removeFromTop (4);
        auto pb = right.removeFromTop (30);
        playBtn.setBounds (pb.removeFromLeft (pb.getWidth() / 2).withTrimmedRight (3));
        favBtn.setBounds (pb.withTrimmedLeft (3));
        right.removeFromTop (6);
        preview.setBounds (right);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        dragging = false;
        if (! panel.contains (e.getPosition())) { proc.libPreviewStop(); if (onClose) onClose(); return; }
        if (e.getPosition().y < panel.getY() + 34) { dragging = true; dragStart = dragOff; }
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! dragging) return;
        dragOff = dragStart + e.getOffsetFromDragStart();
        resized(); repaint();
    }
    void mouseMove (const juce::MouseEvent& e) override
    {
        setMouseCursor (panel.contains (e.getPosition()) && e.getPosition().y < panel.getY() + 34 ? juce::MouseCursor::DraggingHandCursor
                                                                                                 : juce::MouseCursor::NormalCursor);
    }

private:
    // ---------------- Liste
    int getNumRows() override { return (int) shown.size(); }
    void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected) override
    {
        using namespace ArpLook;
        if (row < 0 || row >= (int) shown.size()) return;
        const auto& p = all[(size_t) shown[(size_t) row]];
        if (selected) { g.setColour ((Design::hw() ? Design::C::accent : juce::Colour (0xff6bea6b)).withAlpha (0.22f)); g.fillRect (0, 0, w, h); }
        const bool fav = favs.contains (juce::String::fromUTF8 (p.name.c_str()));
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.setColour (fav ? juce::Colour (0xffffc857) : dimC.withAlpha (0.4f));
        g.drawText (juce::String::fromUTF8 ("★"), 4, 0, 18, h, juce::Justification::centred);
        g.setColour (textC);
        g.drawText (juce::String::fromUTF8 (p.name.c_str()), 26, 0, w - 330, h, juce::Justification::centredLeft, true);
        g.setFont (juce::FontOptions (11.0f));
        g.setColour (dimC);
        const juce::String kind = p.kind == psy::library::KBoth ? juce::String::fromUTF8 ("M + A") : p.kind == psy::library::KMelody ? juce::String::fromUTF8 ("Melodie") : juce::String::fromUTF8 ("Akkorde");
        g.drawText (juce::String::fromUTF8 (p.genre.c_str()), w - 300, 0, 150, h, juce::Justification::centredLeft, true);
        g.drawText (juce::String (ArpLook::noteName (p.root)) + (p.minor ? "m" : ""), w - 146, 0, 40, h, juce::Justification::centredLeft);
        g.drawText (juce::String (p.bpm), w - 104, 0, 36, h, juce::Justification::centredLeft);
        g.setColour (p.factory ? juce::Colour (0xff4fe3c1) : juce::Colour (0xff9b7bff));
        g.drawText (p.factory ? kind : kind + juce::String::fromUTF8 (" · eigen"), w - 66, 0, 64, h, juce::Justification::centredLeft, true);
    }
    void selectedRowsChanged (int) override { showDetail(); }
    void listBoxItemDoubleClicked (int, const juce::MouseEvent&) override { loadAndClose(); }

    const psy::library::Preset* selected() const
    {
        const int r = listBox.getSelectedRow();
        if (r < 0 || r >= (int) shown.size()) return nullptr;
        return &all[(size_t) shown[(size_t) r]];
    }

    void reloadAll()
    {
        all = psy::library::factoryPresets();
        for (auto& p : proc.userLibraryPresets()) all.push_back (p);
        favs = FractalKeysProcessor::libraryFavourites();
    }

    void refilter()
    {
        // Genre-Auswahl passt sich der Liste an (Melodien / Akkorde)
        const auto keepGenre = genreBox.getSelectedItemIndex() > 0 ? genreBox.getText() : juce::String();
        if (lastList != list)
        {
            genreBox.clear (juce::dontSendNotification);
            genreBox.addItem (juce::String::fromUTF8 ("Alle Genres"), 1);
            // nur Genres, die in dieser Liste auch Einträge haben (keine leeren Ordner)
            juce::StringArray gs;
            psy::library::Filter lf; lf.list = list;
            auto has = [&] (const std::string& g) { for (auto& p : all) if (p.genre == g && psy::library::matches (p, lf, false)) return true; return false; };
            for (auto* x : (list == 0 ? psy::library::melodyGenres() : psy::library::chordGenres())) if (has (x)) gs.addIfNotAlreadyThere (juce::String::fromUTF8 (x));
            for (auto& p : all) if (psy::library::matches (p, lf, false)) gs.addIfNotAlreadyThere (juce::String::fromUTF8 (p.genre.c_str()));
            genreBox.addItemList (gs, 2);
            genreBox.setSelectedItemIndex (0, juce::dontSendNotification);
            lastList = list;
        }
        psy::library::Filter f;
        f.list = list;
        if (genreBox.getSelectedItemIndex() > 0) f.genre = genreBox.getText().toStdString();
        if (moodBox.getSelectedItemIndex() > 0) f.mood = moodBox.getText().toStdString();
        f.keyRoot = keyBox.getSelectedItemIndex() - 1;
        f.bpmBand = std::max (0, bpmBox.getSelectedItemIndex());
        f.favOnly = favOnly.getToggleState();
        shown.clear();
        for (size_t i = 0; i < all.size(); ++i)
            if (psy::library::matches (all[i], f, favs.contains (juce::String::fromUTF8 (all[i].name.c_str())))) shown.push_back ((int) i);
        juce::ignoreUnused (keepGenre);
        tabMel.setToggleState (list == 0, juce::dontSendNotification);
        tabChd.setToggleState (list == 1, juce::dontSendNotification);
        listBox.updateContent();
        listBox.selectRow (shown.empty() ? -1 : 0);
        showDetail();
        repaint();
        status.setText (juce::String ((int) shown.size()) + juce::String::fromUTF8 (list == 0 ? " Melodien" : " Akkord-Presets") + juce::String::fromUTF8 (" · Tipp: < > schaltet durch und lädt sofort"), juce::dontSendNotification);
    }

    void showDetail()
    {
        const auto* p = selected();
        preview.set (p);
        if (p == nullptr) { detail.setText ({}, juce::dontSendNotification); return; }
        juce::String t = juce::String::fromUTF8 (p->name.c_str()) + "\n" + juce::String::fromUTF8 (p->genre.c_str());
        if (! p->mood.empty()) t << juce::String::fromUTF8 (" · ") << juce::String::fromUTF8 (p->mood.c_str());
        t << "\n" << ArpLook::noteName (p->root) << " " << juce::String::fromUTF8 (p->scale.c_str()) << juce::String::fromUTF8 (" · ") << p->bpm << " BPM";
        t << "\n" << juce::String (p->lengthBeats() / 4.0, 1) << juce::String::fromUTF8 (" Takte");
        if (! p->chords.empty())
        {
            juce::StringArray names;
            for (auto& c : p->chords) names.add (juce::String::fromUTF8 (psy::chordName (c.chord).c_str()));
            t << "\n" << names.joinIntoString (juce::String::fromUTF8 (" – "));
        }
        detail.setText (t, juce::dontSendNotification);
        whatBox.setEnabled (p->kind == psy::library::KBoth);
        favBtn.setButtonText (favs.contains (juce::String::fromUTF8 (p->name.c_str())) ? juce::String::fromUTF8 ("★ ENTFERNEN") : juce::String::fromUTF8 ("★ FAVORIT"));
    }

    int whatToLoad (const psy::library::Preset& p) const
    {
        if (p.kind == psy::library::KMelody) return 0;
        if (p.kind == psy::library::KChords) return 1;
        const int w = whatBox.getSelectedItemIndex();
        return w == 1 ? 0 : w == 2 ? 1 : 2;
    }

    void loadSelected()
    {
        const auto* p = selected();
        if (p == nullptr) return;
        static const double ts[] = { 1.0, 2.0, 0.5 };
        const auto msg = proc.loadLibraryPreset (*p, whatToLoad (*p), keyModeBox.getSelectedItemIndex() == 0, octBox.getSelectedItemIndex() - 2,
                                                 ts[juce::jlimit (0, 2, tempoBox.getSelectedItemIndex())]);
        status.setText (msg, juce::dontSendNotification);
        if (onInfo) onInfo (msg);
    }

    void loadAndClose()
    {
        if (selected() == nullptr) return;
        loadSelected();
        proc.libPreviewStop();
        if (onClose) onClose();   // nach „Laden“ zurück zur Folge
    }

    void step (int dir)
    {
        if (shown.empty()) return;
        const int r = juce::jlimit (0, (int) shown.size() - 1, listBox.getSelectedRow() + dir);
        listBox.selectRow (r);
        loadSelected();
    }

    void togglePreview()
    {
        if (proc.libPreviewing.load()) { proc.libPreviewStop(); return; }
        const auto* p = selected();
        if (p == nullptr) return;
        proc.libPreviewStart (*p, p->kind == psy::library::KBoth ? (whatToLoad (*p) == 0 ? 0 : whatToLoad (*p) == 1 ? 1 : 2) : p->kind);
        status.setText (juce::String::fromUTF8 ("Vorschau läuft über den MIDI-Ausgang (und „Vorhören“, falls an)."), juce::dontSendNotification);
    }

    void toggleFav()
    {
        const auto* p = selected();
        if (p == nullptr) return;
        const auto name = juce::String::fromUTF8 (p->name.c_str());
        const bool now = ! favs.contains (name);
        FractalKeysProcessor::setLibraryFavourite (name, now);
        favs = FractalKeysProcessor::libraryFavourites();
        listBox.repaint();
        showDetail();
    }

    void importMidi()
    {
        chooser = std::make_unique<juce::FileChooser> (juce::String::fromUTF8 ("MIDI-Datei für die Melody & Chord Library"), juce::File(), "*.mid;*.midi");
        juce::Component::SafePointer<LibraryBrowser> safe (this);
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe] (const juce::FileChooser& fc)
        {
            if (safe == nullptr) return;
            const auto f = fc.getResult();
            if (! f.existsAsFile()) return;
            psy::library::Analysis a;
            std::vector<psy::library::Preset> made;
            const auto msg = safe->proc.importLibraryMidi (f, &a, &made);
            safe->reloadAll();
            safe->lastList = -1;
            safe->list = a.hasMelody() ? 0 : 1;
            safe->refilter();
            safe->status.setText (msg, juce::dontSendNotification);
            if (safe->onInfo) safe->onInfo (msg);
        });
    }

    void saveCurrent()
    {
        auto p = proc.currentAsLibraryPreset (list == 0 ? psy::library::KMelody : psy::library::KChords);
        auto name = nameEdit.getText().trim();
        if (name.isEmpty()) name = (list == 0 ? juce::String::fromUTF8 ("Eigene Melodie ") : juce::String::fromUTF8 ("Eigene Akkorde ")) + juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H-%M");
        p.name = name.toStdString();
        if ((list == 0 && p.melody.empty()) || (list == 1 && p.chords.empty()))
        {
            status.setText (juce::String::fromUTF8 (list == 0 ? "Kein Pattern zum Speichern (GENERATOR)." : "Keine Akkordfolge zum Speichern."), juce::dontSendNotification);
            return;
        }
        const auto msg = proc.saveLibraryPreset (p);
        reloadAll();
        refilter();
        status.setText (msg, juce::dontSendNotification);
    }

    void timerCallback() override
    {
        const bool on = proc.libPreviewing.load();
        if (on != lastPlaying)
        {
            lastPlaying = on;
            playBtn.setButtonText (juce::String::fromUTF8 (on ? "■ STOP" : "▶ VORSCHAU"));
        }
    }

    FractalKeysProcessor& proc;
    std::function<void (const juce::String&)> onInfo;
    std::function<void()> onClose;
    std::vector<psy::library::Preset> all;
    std::vector<int> shown;
    juce::StringArray favs;
    int list = 0, lastList = -1;
    bool lastPlaying = false;
    juce::Rectangle<int> panel;
    juce::Point<int> dragOff, dragStart;
    bool dragging = false;
    juce::TextButton tabMel, tabChd, closeBtn, playBtn, favBtn, loadBtn, prevBtn, nextBtn, importBtn, saveBtn, folderBtn;
    fk::StepComboBox genreBox, keyBox, bpmBox, moodBox, whatBox, keyModeBox, octBox, tempoBox;
    juce::Label lWhat, lKey, lOct, lTempo, status, detail;
    juce::ToggleButton favOnly;
    juce::TextEditor nameEdit;
    juce::ListBox listBox;
    LibPreviewView preview;
    std::unique_ptr<juce::FileChooser> chooser;
};
