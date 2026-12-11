#pragma once
// MOTIONS (11.12., Vorbild Scaler 3): fertige Spielweisen für die Akkordfolge, nach Charakter sortiert.
// Eine Motion ist nur eine Kombination bestehender Parameter (Rhythmus, Variation, Strum, Melodie aus Akkorden,
// Übergänge, Bass, Voicing, Chaos) – sie schreibt diese Werte, die Engine bleibt unverändert.
#include <juce_gui_basics/juce_gui_basics.h>
#include "core/Harmony.h"
#include <vector>

namespace motions
{
struct Motion
{
    const char* name;
    int rhythm;                 // psy::harmony::Rhythm
    float rhyVar = 0.0f;        // rhythmische Variation
    float strum = 0.0f; int strumDir = 0;
    int melody = 0, melMode = 0;   // Melodie aus Akkorden: 0 aus, 1 8tel, 2 16tel; Modus 0 über, 1 statt
    int trans = 0;              // Übergänge (0 aus)
    int pedal = -1;             // Bass (-1 = nicht ändern)
    int voicing = -1;           // Voicing (-1 = nicht ändern)
    float chaos = 0.0f;
    bool callResp = false;      // Frage & Antwort: verteilt die Akkorde als einzelne Stabs über den Loop (mit Pausen)
};
struct Category { const char* name; const char* hint; std::vector<Motion> items; };

inline const std::vector<Category>& catalog()
{
    using namespace psy::harmony;
    static const std::vector<Category> c {
        { "Treibend (Psy / Hitech)", "Gate, Stabs, Pumpen – der Motor im Track",
          { { "Trance-Gate", TranceGate }, { "Trance-Gate locker", TranceGate, 0.35f }, { "Trance-Gate + Orgelpunkt", TranceGate, 0.0f, 0, 0, 0, 0, 0, 2 },
            { "Psy-Stabs (Offbeat)", PsyStabs }, { "Psy-Stabs locker", PsyStabs, 0.4f }, { "Pumpen", Pump }, { "Stabs 3-3-2", Stabs332 },
            { "16tel hämmern", RSixteenth }, { "Akzent wandert", RAccentShift }, { "Zufalls-Rhythmus", RRandom, 0.2f } } },
        { "Arpeggios", "die Akkordtöne nacheinander",
          { { "Arpeggio aufwärts", ArpUp }, { "Arpeggio abwärts", ArpDown }, { "Arpeggio 8tel", Arp8 }, { "Gebrochen (auf und ab)", Broken },
            { "Arpeggio aufwärts locker", ArpUp, 0.3f }, { "ARP-Modul spielt die Akkorde", ArpRhythm } } },
        { "Strumming", "angeschlagen wie eine Gitarre",
          { { "Viertel angeschlagen", RQuarter, 0.0f, 0.5f, 1 }, { "Achtel wechselnd", REighth, 0.0f, 0.35f, 2 }, { "Synkopiert angeschlagen", RSyncopated, 0.0f, 0.4f, 2 },
            { "Punktiert angeschlagen", RDotted, 0.0f, 0.4f, 1 }, { "Triolen angeschlagen", RTriplets, 0.0f, 0.3f, 2 } } },
        { "Passagen (verziert)", "dezente Töne zwischen den Akkorden",
          { { "Fläche + Durchgangston", Pad, 0.0f, 0, 0, 0, 0, 1 }, { "Viertel + Annäherung", RQuarter, 0.0f, 0, 0, 0, 0, 2 },
            { "Vorbereitender Ton", Pad, 0.0f, 0, 0, 0, 0, 3 }, { "Achtel + Melodische Verbindung", REighth, 0.0f, 0, 0, 0, 0, 4 },
            { "Synkopiert + Fill", RSyncopated, 0.0f, 0, 0, 0, 0, 5 }, { "Gemischt", RQuarter, 0.2f, 0, 0, 0, 0, 6 } } },
        { "Akkorde + Melodie", "die Akkorde spielen, darüber eine Melodie",
          { { "Fläche + Melodie 8tel", Pad, 0.0f, 0, 0, 1, 0 }, { "Fläche + Melodie 16tel", Pad, 0.0f, 0, 0, 2, 0 }, { "Stabs + Melodie 16tel", PsyStabs, 0.0f, 0, 0, 2, 0 },
            { "Gate + Melodie 8tel", TranceGate, 0.0f, 0, 0, 1, 0 }, { "Viertel + Melodie 8tel", RQuarter, 0.0f, 0, 0, 1, 0 } } },
        { "Nur Melodie", "aus den Akkorden wird eine Melodie-Linie",
          { { "Melodie 8tel", Pad, 0.0f, 0, 0, 1, 1 }, { "Melodie 16tel", Pad, 0.0f, 0, 0, 2, 1 }, { "Melodie 16tel locker", Pad, 0.3f, 0, 0, 2, 1, 0, -1, -1, 0.15f } } },
        { "Atmosphäre", "lange, leise Flächen im Hintergrund",
          { { "Lange Fläche (alle 2 Takte)", RSwellPad, 0.0f, 0, 0, 0, 0, 0, -1, 2 }, { "Fläche weit", Pad, 0.0f, 0, 0, 0, 0, 0, -1, 2 },
            { "Fläche wandernd", Pad, 0.0f, 0, 0, 0, 0, 0, -1, 5 }, { "Fläche offen (Drop 2)", Pad, 0.0f, 0, 0, 0, 0, 0, -1, 1 } } },
        { "Offbeat / Reggae", "Akkorde auf den Nachschlägen – auch als Hintergrund",
          { { "Reggae-Skank (2 und 4)", RSkank }, { "Skank doppelt", RSkankDouble }, { "Psy-Offbeat", PsyStabs }, { "Skank + Orgelpunkt", RSkank, 0.0f, 0, 0, 0, 0, 0, 2 } } },
        { "Bass", "Bass unter der Folge",
          { { "Grundton liegt + Pumpen", Pump, 0.0f, 0, 0, 0, 0, 0, 2 }, { "Grundton + Gate", TranceGate, 0.0f, 0, 0, 0, 0, 0, 2 },
            { "Quinte + Stabs", PsyStabs, 0.0f, 0, 0, 0, 0, 0, 3 }, { "Grundton/Quinte + Achtel", REighth, 0.0f, 0, 0, 0, 0, 0, 4 }, { "Bass wie Folge", Pad, 0.0f, 0, 0, 0, 0, 0, 0 } } },
        { "Frage & Antwort", "wenige Akkorde im Loop, dazwischen Stille – sie antworten einander",
          { { "Frage & Antwort – Stabs", RCallStab, 0.0f, 0, 0, 0, 0, 0, -1, -1, 0.0f, true },
            { "Frage & Antwort – Flächen", Pad, 0.0f, 0, 0, 0, 0, 0, -1, -1, 0.0f, true },
            { "Frage & Antwort – Stab + Melodie", RCallStab, 0.0f, 0, 0, 1, 0, 0, -1, -1, 0.0f, true } } },
    };
    return c;
}
} // namespace motions

// Motions-Browser (inline auf der Seite SPIELEN): links Kategorien, rechts die Motions mit Notenbild.
// Klick = übernehmen, gedrückt halten = vorhören, Herz = Favorit.
class MotionBrowser : public juce::Component
{
public:
    std::function<void (int, int)> onPick, onAudition;   // (Kategorie, Motion)
    std::function<void (int, int)> onFav;
    std::function<bool (int, int)> isFav;
    int cat = 0, curCat = -1, curItem = -1;
    static constexpr int favCat = -2;

    void paint (juce::Graphics& g) override
    {
        const auto accent = juce::Colour (0xff5be39b);
        auto r = getLocalBounds();
        g.setColour (juce::Colours::white.withAlpha (0.04f)); g.fillRoundedRectangle (r.toFloat(), 7.0f);
        auto in = r.reduced (8);
        auto left = in.removeFromLeft (190); in.removeFromLeft (8);
        catRects.clear();
        const auto& cats = motions::catalog();
        auto catRow = [&] (int idx, const juce::String& name)
        {
            auto cr = left.removeFromTop (std::max (20, std::min (30, (r.getHeight() - 16) / ((int) cats.size() + 1) - 2))); left.removeFromTop (2);
            catRects.push_back ({ idx, cr });
            g.setColour (idx == cat ? accent.withAlpha (0.3f) : juce::Colours::white.withAlpha (0.05f)); g.fillRoundedRectangle (cr.toFloat(), 5.0f);
            g.setColour (juce::Colours::white); g.setFont (juce::FontOptions (12.0f, idx == cat ? juce::Font::bold : juce::Font::plain));
            g.drawText (name, cr.reduced (8, 0), juce::Justification::centredLeft);
        };
        catRow (favCat, juce::String::fromUTF8 ("♥ Favoriten"));
        for (int i = 0; i < (int) cats.size(); ++i) catRow (i, juce::String::fromUTF8 (cats[(size_t) i].name));
        // Einträge
        itemRects.clear();
        std::vector<std::pair<int, int>> list;
        if (cat == favCat) { for (int c = 0; c < (int) cats.size(); ++c) for (int i = 0; i < (int) cats[(size_t) c].items.size(); ++i) if (isFav && isFav (c, i)) list.push_back ({ c, i }); }
        else if (cat >= 0 && cat < (int) cats.size()) for (int i = 0; i < (int) cats[(size_t) cat].items.size(); ++i) list.push_back ({ cat, i });
        if (cat >= 0 && cat < (int) cats.size())
        {
            g.setColour (juce::Colours::white.withAlpha (0.5f)); g.setFont (juce::FontOptions (11.0f));
            g.drawText (juce::String::fromUTF8 (cats[(size_t) cat].hint) + juce::String::fromUTF8 ("  ·  Klick = übernehmen, gedrückt halten = vorhören"), in.removeFromTop (16), juce::Justification::centredLeft);
        }
        if (list.empty())
        {
            g.setColour (juce::Colours::white.withAlpha (0.5f)); g.setFont (juce::FontOptions (12.0f));
            g.drawText (juce::String::fromUTF8 ("Noch keine Favoriten – auf das Herz neben einer Motion klicken."), in, juce::Justification::centred);
            return;
        }
        const int rowH = std::max (22, std::min (34, (in.getHeight() - 4) / std::max (1, (int) list.size()) - 3));
        for (auto [c, i] : list)
        {
            if (in.getHeight() < rowH) break;
            auto row = in.removeFromTop (rowH); in.removeFromTop (3);
            const auto& m = cats[(size_t) c].items[(size_t) i];
            const bool sel = c == curCat && i == curItem, down = c == pressCat && i == pressItem;
            g.setColour (down ? accent.withAlpha (0.45f) : sel ? accent.withAlpha (0.22f) : juce::Colours::white.withAlpha (0.04f));
            g.fillRoundedRectangle (row.toFloat(), 5.0f);
            if (sel) { g.setColour (accent); g.drawRoundedRectangle (row.toFloat().reduced (0.5f), 5.0f, 1.2f); }
            auto heart = row.removeFromRight (26);
            itemRects.push_back ({ { c, i }, row, heart });
            const bool fav = isFav && isFav (c, i);
            g.setColour (fav ? juce::Colour (0xffff6b8b) : juce::Colours::white.withAlpha (0.35f)); g.setFont (juce::FontOptions (14.0f));
            g.drawText (juce::String::fromUTF8 (fav ? "♥" : "♡"), heart, juce::Justification::centred);
            auto name = row.removeFromLeft (std::min (220, row.getWidth() / 2)).reduced (8, 0);
            g.setColour (juce::Colours::white); g.setFont (juce::FontOptions (12.5f, sel ? juce::Font::bold : juce::Font::plain));
            g.drawText (juce::String::fromUTF8 (m.name), name, juce::Justification::centredLeft);
            paintMotion (g, m, row.reduced (6, 5).toFloat(), accent);
        }
    }

    // Notenbild einer Motion (ein Takt): Rhythmus, dazu Melodie-Punkte / Übergänge / Bass angedeutet
    static void paintMotion (juce::Graphics& g, const motions::Motion& m, juce::Rectangle<float> pic, juce::Colour accent)
    {
        const float bw = pic.getWidth() / 16.0f;
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        for (int s = 0; s < 16; s += 4) g.fillRect (pic.getX() + (float) s * bw, pic.getY(), 1.0f, pic.getHeight());
        if (m.rhythm == psy::harmony::ArpRhythm)
        {
            g.setColour (juce::Colours::white.withAlpha (0.55f)); g.setFont (juce::FontOptions (10.5f));
            g.drawText (juce::String::fromUTF8 ("der ARP spielt die Akkorde"), pic, juce::Justification::centredLeft);
            return;
        }
        const bool melOnly = m.melody > 0 && m.melMode == 1;
        auto chordArea = pic.withTrimmedTop (m.melody > 0 && ! melOnly ? pic.getHeight() * 0.4f : 0.0f).withTrimmedBottom (m.pedal >= 2 ? 4.0f : 0.0f);
        if (! melOnly)
            for (auto& h : psy::harmony::hits (m.rhythm, 4.0, 3, 1u))
            {
                const float x0 = pic.getX() + (float) (h.start / 0.25) * bw;
                const float w = std::max (2.0f, (float) (std::min (4.0, h.len) / 0.25) * bw - 1.0f);
                g.setColour (accent.withAlpha (0.45f + 0.5f * h.vel));
                if (h.voice < 0) g.fillRect (x0, chordArea.getY(), w, chordArea.getHeight());
                else { const float rh = chordArea.getHeight() / 3.0f; g.fillRect (x0, chordArea.getBottom() - (float) (juce::jlimit (0, 2, h.voice) + 1) * rh, w, rh - 1.0f); }
            }
        if (m.melody > 0)
        {
            const int step = m.melody == 1 ? 2 : 1;
            static const int contour[16] = { 2, 4, 5, 4, 6, 5, 3, 4, 2, 3, 5, 6, 4, 3, 2, 1 };
            auto ma = melOnly ? pic : pic.withHeight (pic.getHeight() * 0.38f);
            g.setColour (juce::Colour (0xffb48cff));
            for (int i = 0; i < 16; i += step)
                g.fillRect (pic.getX() + (float) i * bw, ma.getBottom() - (float) contour[i] / 7.0f * ma.getHeight(), bw * (float) step - 1.0f, 2.5f);
        }
        if (m.trans > 0)
        {
            g.setColour (juce::Colour (0xffffc857));
            g.fillEllipse (pic.getRight() - bw * 1.2f, pic.getCentreY() - 2.0f, 4.0f, 4.0f);
        }
        if (m.pedal >= 2)
        {
            g.setColour (juce::Colour (0xffff9a3c));
            g.fillRect (pic.getX(), pic.getBottom() - 3.0f, pic.getWidth(), 3.0f);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto p = e.getPosition();
        for (auto& [idx, cr] : catRects) if (cr.contains (p)) { cat = idx; repaint(); return; }
        for (auto& it : itemRects)
        {
            if (it.heart.contains (p)) { if (onFav) onFav (it.ci.first, it.ci.second); repaint(); return; }
            if (it.row.contains (p))
            {
                pressCat = it.ci.first; pressItem = it.ci.second; repaint();
                if (onAudition) onAudition (pressCat, pressItem);
                return;
            }
        }
    }
    void mouseUp (const juce::MouseEvent&) override
    {
        if (pressCat < 0) return;
        curCat = pressCat; curItem = pressItem;
        if (onPick) onPick (pressCat, pressItem);
        pressCat = pressItem = -1;
        repaint();
    }

private:
    struct ItemRect { std::pair<int, int> ci; juce::Rectangle<int> row, heart; };
    std::vector<std::pair<int, juce::Rectangle<int>>> catRects;
    std::vector<ItemRect> itemRects;
    int pressCat = -1, pressItem = -1;
};
