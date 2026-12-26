#pragma once
// 26.12.2026: AKKORDE · EINFACH – die Startseite der Akkordseite.
// Idee (Vorbild im Gedanken, kein Code: Groovebox-Firmware „Vibe Zoo“ für den FM-1): aufmachen, Taste drücken, es klingt.
// Wenige große Flächen statt vieler Regler: was eine Taste macht, ein Stil, drei Würfel, die Akkorde der Tonart, deine Folge.
// Alles hier schreibt nur bestehende Werte (Genre, Motion, Voicing, Länge, Folge) – die Seiten FOLGE und SPIELEN bleiben
// unverändert und sind der „Experten“-Teil.
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "Design.h"
#include "ChordMotions.h"
#include "core/Harmony.h"
#include "core/ChordIdeas.h"

namespace chordeasy
{
struct Style
{
    const char* name; const char* sub;
    int genre; float dark;          // Akkord-Ideen: Charakter und Dunkelheit
    int motionCat, motionItem;      // Spielweise aus dem Motion-Katalog
    int lenItem;                    // Akkordlänge: 0 = ½ Takt, 1 = 1 Takt, 2 = 2 Takte, 3 = 4 Takte
    int voicing;                    // -1 = nicht ändern
};
inline const std::vector<Style>& styles()
{
    static const std::vector<Style> s {
        { "PSY GATE",          "Trance-Gate, Bass bleibt liegen",   0, 0.60f, 0, 2, 1, -1 },
        { "HITECH STABS",      "kurze, lockere Offbeat-Stabs",       1, 0.70f, 0, 4, 0, -1 },
        { "DARK FLÄCHE",       "lange, weite, dunkle Flächen",       2, 0.85f, 6, 1, 2, -1 },
        { "PROGRESSIVE PUMP",  "Akkorde pumpen im Viertel",          3, 0.45f, 0, 5, 1, -1 },
        { "TRANCE ARPEGGIO",   "Akkordtöne laufen aufwärts",         5, 0.40f, 1, 0, 1, -1 },
        { "HOUSE CHORDS",      "synkopiert angeschlagen",            6, 0.35f, 2, 2, 1, -1 },
        { "AKKORDE + MELODIE", "Fläche, darüber eine Melodie",       3, 0.50f, 4, 0, 2, -1 },
        { "FRAGE & ANTWORT",   "wenige Stabs, dazwischen Stille",    0, 0.60f, 9, 0, 1, -1 } };
    return s;
}
}

class ChordEasyPanel : public juce::Component, private juce::Timer
{
public:
    std::function<void (int)> onStyle;            // Stil-Kachel gewählt
    std::function<void (int)> onDice;             // 0 = neue Akkorde, 1 = neue Spielweise, 2 = alles
    std::function<void (bool)> onHistory;         // true = zurück, false = wieder vor
    std::function<void (int)> onLength;           // Akkordlänge 0..3
    std::function<void (psy::Chord)> onAppend;    // Doppelklick auf einen Akkord der Tonart
    std::function<juce::File()> onClip;           // MIDI-Clip der Folge
    std::function<void (int)> onGoto;             // 0 = Seite FOLGE, 1 = Seite SPIELEN
    std::function<void (const juce::String&)> onInfo;

    explicit ChordEasyPanel (FractalKeysProcessor& p) : proc (p)
    {
        setOpaque (true);
        setComponentID ("chordEasy");
        using APVTS = juce::AudioProcessorValueTreeState;
        for (auto* s : { &moodSlider, &dareSlider })
        {
            s->setSliderStyle (juce::Slider::LinearHorizontal);
            s->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            addAndMakeVisible (*s);
        }
        moodAtt = std::make_unique<APVTS::SliderAttachment> (proc.apvts, "ciDark", moodSlider);
        dareAtt = std::make_unique<APVTS::SliderAttachment> (proc.apvts, "ciMut", dareSlider);
        moodSlider.setTooltip (juce::String::fromUTF8 ("Stimmung der nächsten gewürfelten Folge: links hell und freundlich, rechts dunkel."));
        dareSlider.setTooltip (juce::String::fromUTF8 ("Wie gewagt die nächste gewürfelte Folge ist: links sichere Wechsel, rechts überraschende."));
        startTimerHz (20);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (2, 0);
        // A: was macht eine Taste?
        auto a = r.removeFromTop (74);
        secA = a;
        a.removeFromTop (20);
        const int kw = (a.getWidth() - 10) / 2;
        keyRect[0] = a.removeFromLeft (kw); a.removeFromLeft (10);
        keyRect[1] = a;
        r.removeFromTop (10);
        // B: Stil
        auto b = r.removeFromTop (20 + 2 * 58 + 6);
        secB = b;
        b.removeFromTop (20);
        const auto& st = chordeasy::styles();
        styleRects.assign (st.size(), {});
        const int cols = 4, tw = (b.getWidth() - (cols - 1) * 8) / cols;
        for (size_t i = 0; i < st.size(); ++i)
            styleRects[i] = { b.getX() + (int) (i % cols) * (tw + 8), b.getY() + (int) (i / cols) * 64, tw, 58 };
        r.removeFromTop (10);
        // C: Würfel, Stimmung, Länge
        auto c = r.removeFromTop (20 + 50);
        secC = c;
        c.removeFromTop (20);
        static const int dw[] = { 160, 182, 104 };
        for (int i = 0; i < 3; ++i) { diceRect[(size_t) i] = c.removeFromLeft (dw[i]); c.removeFromLeft (8); }
        undoRect = c.removeFromLeft (36); c.removeFromLeft (4);
        redoRect = c.removeFromLeft (36); c.removeFromLeft (16);
        auto lenArea = c.removeFromRight (236);
        lenLabel = lenArea.removeFromTop (16);
        for (int i = 0; i < 4; ++i) { lenRect[(size_t) i] = lenArea.removeFromLeft (56); lenArea.removeFromLeft (4); }
        c.removeFromRight (16);
        const int sw = (c.getWidth() - 14) / 2;
        moodRect = c.removeFromLeft (sw); c.removeFromLeft (14);
        dareRect = c;
        moodSlider.setBounds (moodRect.withTrimmedTop (13).withHeight (24));
        dareSlider.setBounds (dareRect.withTrimmedTop (13).withHeight (24));
        r.removeFromTop (10);
        // D: Akkorde der Tonart
        auto d = r.removeFromTop (20 + 62);
        secD = d;
        padArea = d.withTrimmedTop (20);
        r.removeFromTop (10);
        // E: deine Folge + Clip
        secE = r;
        auto e = r.withTrimmedTop (20);
        clipRect = e.removeFromRight (150); e.removeFromRight (10);
        moreRect[1] = e.removeFromRight (128).withSizeKeepingCentre (128, std::min (e.getHeight(), 62)).translated (0, 0);
        moreRect[0] = moreRect[1].withHeight (moreRect[1].getHeight() / 2 - 2);
        moreRect[1] = moreRect[1].withTrimmedTop (moreRect[1].getHeight() / 2 + 2);
        e.removeFromRight (10);
        folgeArea = e;
    }

    void paint (juce::Graphics& g) override
    {
        using namespace Design;
        g.fillAll (C::bg);
        const auto key = proc.currentKey();
        const int tonic = psy::posMod (key.root, 12);
        const int keyMode = proc.progKeyMode();
        const auto prog = proc.getProgression();

        // ---- A
        title (g, secA, 1, "WAS MACHT EINE TASTE?", keyMode == 1 ? "Eingestellt: die Taste bestimmt die Lage der Akkorde (wie früher) – Klick wählt eine der beiden Arten"
                                                                 : "eine Taste halten genügt – es klingt immer in deiner Tonart");
        static const char* kt[] = { "DIE FOLGE SPIELT", "JEDE TASTE = EIN AKKORD" };
        static const char* ks[] = { "Irgendeine Taste halten – deine Akkordfolge läuft, genau so wie sie unten steht.",
                                    "Jede Taste ist ein Akkord der Skala. Du spielst die Folge selbst – falsche Töne gibt es nicht." };
        for (int i = 0; i < 2; ++i)
        {
            const bool on = (i == 0 && keyMode == 0) || (i == 1 && keyMode == 2);
            auto rr = keyRect[(size_t) i].toFloat();
            g.setColour (on ? C::accent.withAlpha (0.20f) : C::raised);
            g.fillRoundedRectangle (rr, 8.0f);
            g.setColour (on ? C::accent : C::borderStrong);
            g.drawRoundedRectangle (rr.reduced (0.75f), 8.0f, on ? 1.8f : 1.0f);
            auto in = keyRect[(size_t) i].reduced (14, 7);
            // kleines Bild: links eine Taste, rechts was daraus wird
            auto pic = in.removeFromLeft (64).toFloat();
            drawKeyPicture (g, pic.reduced (0.0f, 3.0f), i == 1, on);
            in.removeFromLeft (10);
            g.setColour (on ? C::text : C::textDim); g.setFont (T::font (15.0f, true).withExtraKerningFactor (0.05f));
            g.drawText (juce::String::fromUTF8 (kt[i]), in.removeFromTop (20), juce::Justification::centredLeft);
            g.setColour (on ? C::text.withAlpha (0.8f) : C::textMute); g.setFont (T::font (11.5f));
            g.drawFittedText (juce::String::fromUTF8 (ks[i]), in, juce::Justification::topLeft, 2);
        }

        // ---- B
        title (g, secB, 2, "STIL", "ein Klick: neue Akkordfolge und passende Spielweise – du hörst sie sofort");
        const auto& st = chordeasy::styles();
        const int curStyle = (int) proc.apvts.state.getProperty ("chordStyle", -1);
        for (size_t i = 0; i < st.size() && i < styleRects.size(); ++i)
        {
            const bool on = (int) i == curStyle, over = (int) i == hoverStyle;
            auto rr = styleRects[i].toFloat();
            g.setColour (on ? C::accent.withAlpha (0.18f) : over ? C::hover : C::surface);
            g.fillRoundedRectangle (rr, 7.0f);
            g.setColour (on ? C::accent : C::borderStrong.withAlpha (0.9f));
            g.drawRoundedRectangle (rr.reduced (0.6f), 7.0f, on ? 1.6f : 1.0f);
            auto in = styleRects[i].reduced (10, 6);
            auto glyph = in.removeFromRight (84).reduced (0, 9).toFloat();
            drawRhythm (g, glyph, st[i], on ? C::accent : C::textDim.withAlpha (0.8f));
            g.setColour (on ? C::text : C::text.withAlpha (0.92f)); g.setFont (T::font (13.5f, true).withExtraKerningFactor (0.04f));
            g.drawText (juce::String::fromUTF8 (st[i].name), in.removeFromTop (20), juce::Justification::centredLeft);
            g.setColour (C::textMute.brighter (0.25f)); g.setFont (T::font (11.0f));
            g.drawFittedText (juce::String::fromUTF8 (st[i].sub), in, juce::Justification::topLeft, 2);
        }

        // ---- C
        title (g, secC, 3, "WÜRFELN", "gefällt es nicht? Würfeln – der Pfeil holt den vorigen Stand zurück");
        static const char* dn[] = { "NEUE AKKORDE", "NEUE SPIELWEISE", "ALLES" };
        for (int i = 0; i < 3; ++i)
        {
            auto rr = diceRect[(size_t) i].toFloat();
            const bool over = hoverDice == i;
            g.setColour (C::play.withAlpha (over ? 0.30f : 0.18f)); g.fillRoundedRectangle (rr, 7.0f);
            g.setColour (C::play.withAlpha (0.75f)); g.drawRoundedRectangle (rr.reduced (0.6f), 7.0f, 1.2f);
            auto in = diceRect[(size_t) i].reduced (10, 0);
            drawDie (g, in.removeFromLeft (28).toFloat().withSizeKeepingCentre (24.0f, 24.0f), 3 + i);
            in.removeFromLeft (8);
            g.setColour (C::text); g.setFont (T::font (12.5f, true).withExtraKerningFactor (0.05f));
            g.drawText (juce::String::fromUTF8 (dn[i]), in, juce::Justification::centredLeft);
        }
        for (int i = 0; i < 2; ++i)
        {
            auto rr = (i == 0 ? undoRect : redoRect).toFloat();
            g.setColour (C::raised); g.fillRoundedRectangle (rr, 7.0f);
            g.setColour (C::borderStrong); g.drawRoundedRectangle (rr.reduced (0.6f), 7.0f, 1.0f);
            drawArrow (g, rr.reduced (11.0f, 15.0f), i == 0);
        }
        auto lab = [&] (juce::Rectangle<int> rr, const char* l, const char* a, const char* b)
        {
            g.setFont (T::font (11.0f, true)); g.setColour (C::textDim);
            g.drawText (juce::String::fromUTF8 (l), rr.withHeight (16), juce::Justification::centredLeft);
            g.setFont (T::font (10.5f)); g.setColour (C::textMute.brighter (0.2f));
            auto ends = rr.withTrimmedTop (36).withHeight (14);
            g.drawText (juce::String::fromUTF8 (a), ends, juce::Justification::centredLeft);
            g.drawText (juce::String::fromUTF8 (b), ends, juce::Justification::centredRight);
        };
        lab (moodRect, "STIMMUNG", "hell", "dunkel");
        lab (dareRect, "ÜBERRASCHUNG", "sicher", "gewagt");
        g.setFont (T::font (11.0f, true)); g.setColour (C::textDim);
        g.drawText (juce::String::fromUTF8 ("LÄNGE PRO AKKORD"), lenLabel, juce::Justification::centredLeft);
        static const char* ln[] = { "½ Takt", "1 Takt", "2 Takte", "4 Takte" };
        const int curLen = currentLenItem();
        for (int i = 0; i < 4; ++i)
        {
            auto rr = lenRect[(size_t) i].toFloat().withTrimmedTop (2.0f);
            const bool on = i == curLen;
            g.setColour (on ? C::accent.withAlpha (0.22f) : C::raised); g.fillRoundedRectangle (rr, 5.0f);
            g.setColour (on ? C::accent : C::borderStrong); g.drawRoundedRectangle (rr.reduced (0.6f), 5.0f, on ? 1.4f : 1.0f);
            g.setColour (on ? C::text : C::textDim); g.setFont (T::font (11.5f, on));
            g.drawText (juce::String::fromUTF8 (ln[i]), rr.toNearestInt(), juce::Justification::centred);
        }

        // ---- D
        static const char* nn[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        title (g, secD, 4, "DIE AKKORDE DEINER TONART",
               keyMode == 2 ? "das sind deine Tasten: jede spielt einen dieser Akkorde  ·  Klick = anhören  ·  Doppelklick = hinten an die Folge"
                            : "Klick = anhören  ·  Doppelklick = hinten an deine Folge");
        const auto chips = scaleChords();
        padRects.assign (chips.size(), {});
        if (! chips.empty())
        {
            const int gap = 8, pw = (padArea.getWidth() - gap * ((int) chips.size() - 1)) / (int) chips.size();
            const int soundingDeg = keyMode == 2 ? proc.progKeyDegUi.load() : -1;
            const int playing = proc.playingChord.load();
            for (size_t i = 0; i < chips.size(); ++i)
            {
                padRects[i] = { padArea.getX() + (int) i * (pw + gap), padArea.getY(), pw, padArea.getHeight() };
                const auto& c = chips[i];
                bool lit = (int) i == soundingDeg;
                if (keyMode != 2 && playing >= 0 && playing < (int) prog.size()) lit = prog[(size_t) playing].root == c.root && prog[(size_t) playing].minor == c.minor && ! prog[(size_t) playing].rest;
                const float br = psy::chordideas::brightness (c, tonic);
                const float t = juce::jlimit (0.0f, 1.0f, (br + 4.0f) / 7.0f);
                auto rr = padRects[i].toFloat();
                const auto base = C::mod.interpolatedWith (C::play, t);
                g.setColour (lit ? base.withAlpha (0.55f) : base.withAlpha ((int) i == hoverPad ? 0.26f : 0.16f));
                g.fillRoundedRectangle (rr, 8.0f);
                g.setColour (lit ? C::text : base.withAlpha (0.7f)); g.drawRoundedRectangle (rr.reduced (0.7f), 8.0f, lit ? 2.0f : 1.1f);
                auto in = padRects[i].reduced (10, 6);
                g.setColour (C::text); g.setFont (T::font (17.0f, true));
                g.drawText (juce::String::fromUTF8 (psy::chordName (c).c_str()), in.removeFromTop (24), juce::Justification::centredLeft);
                g.setColour (base.brighter (0.5f)); g.setFont (T::font (11.5f, true));
                g.drawText (juce::String::fromUTF8 (psy::chordideas::roman (c, tonic).c_str()), in.removeFromLeft (in.getWidth() / 2), juce::Justification::bottomLeft);
                if (keyMode == 2)
                {
                    g.setColour (C::textDim); g.setFont (T::font (10.5f));
                    g.drawText (juce::String::fromUTF8 ("Taste ") + nn[(size_t) psy::posMod (c.root, 12)], in, juce::Justification::bottomRight);
                }
            }
        }
        else
        {
            g.setColour (C::textMute); g.setFont (T::font (12.0f));
            g.drawText (juce::String::fromUTF8 ("Diese Skala hat zu wenige Töne für Dreiklänge."), padArea, juce::Justification::centredLeft);
        }

        // ---- E
        const juce::String folgeHint = prog.empty() ? juce::String::fromUTF8 ("noch leer – Stil wählen oder würfeln")
                                                    : juce::String ((int) prog.size()) + juce::String::fromUTF8 (" Akkorde  ·  bearbeiten auf der Seite FOLGE");
        title (g, secE, 5, "DEINE FOLGE", folgeHint.toRawUTF8());
        blockRects.clear();
        if (prog.empty())
        {
            g.setColour (C::surface); g.fillRoundedRectangle (folgeArea.toFloat(), 8.0f);
            g.setColour (C::textMute); g.setFont (T::font (13.0f));
            g.drawFittedText (juce::String::fromUTF8 (keyMode == 2 ? "Keine Folge nötig: jede Taste ist ein Akkord. Für eine feste Folge einen STIL anklicken."
                                                                    : "Einen STIL anklicken oder NEUE AKKORDE würfeln."),
                              folgeArea.reduced (16, 4), juce::Justification::centred, 2);
        }
        else
        {
            const int shown = std::min ((int) prog.size(), 16);
            const int gap = 6, bw = (folgeArea.getWidth() - gap * (shown - 1)) / shown;
            const int playing = proc.playingChord.load();
            for (int i = 0; i < shown; ++i)
            {
                juce::Rectangle<int> br (folgeArea.getX() + i * (bw + gap), folgeArea.getY(), bw, folgeArea.getHeight());
                blockRects.push_back (br);
                const auto& c = prog[(size_t) i];
                const bool lit = i == playing && keyMode != 2;
                const float b = psy::chordideas::brightness (c, tonic);
                const float t = juce::jlimit (0.0f, 1.0f, (b + 4.0f) / 7.0f);
                const auto base = C::mod.interpolatedWith (C::play, t);
                g.setColour (c.rest ? C::surface : lit ? base.withAlpha (0.5f) : base.withAlpha (0.14f));
                g.fillRoundedRectangle (br.toFloat(), 7.0f);
                g.setColour (lit ? C::text : C::borderStrong); g.drawRoundedRectangle (br.toFloat().reduced (0.6f), 7.0f, lit ? 1.8f : 1.0f);
                auto in = br.reduced (8, 6);
                g.setColour (c.rest ? C::textMute : C::text); g.setFont (T::font (shown > 8 ? 13.0f : 17.0f, true));
                g.drawFittedText (c.rest ? juce::String::fromUTF8 ("Pause") : juce::String::fromUTF8 (psy::chordName (c).c_str()), in.removeFromTop (24), juce::Justification::centredLeft, 1);
                g.setColour (base.brighter (0.4f)); g.setFont (T::font (11.0f, true));
                if (! c.rest) g.drawText (juce::String::fromUTF8 (psy::chordideas::roman (c, tonic).c_str()), in.removeFromTop (16), juce::Justification::centredLeft);
            }
            if ((int) prog.size() > shown)
            {
                g.setColour (C::textMute); g.setFont (T::font (10.5f));
                g.drawText ("+" + juce::String ((int) prog.size() - shown), folgeArea.removeFromBottom (14), juce::Justification::bottomRight);
            }
        }
        static const char* mt[] = { "FOLGE BAUEN  ›", "KLANG & MOTIONS  ›" };
        for (int i = 0; i < 2; ++i)
        {
            auto rr = moreRect[(size_t) i].toFloat();
            g.setColour (hoverMore == i ? C::hover : C::raised); g.fillRoundedRectangle (rr, 6.0f);
            g.setColour (C::borderStrong); g.drawRoundedRectangle (rr.reduced (0.6f), 6.0f, 1.0f);
            g.setColour (C::textDim); g.setFont (T::font (10.5f, true).withExtraKerningFactor (0.04f));
            g.drawText (juce::String::fromUTF8 (mt[i]), moreRect[(size_t) i], juce::Justification::centred);
        }
        {
            auto rr = clipRect.toFloat();
            g.setColour (C::accent.withAlpha (0.08f)); g.fillRoundedRectangle (rr, 8.0f);
            juce::Path p; p.addRoundedRectangle (rr.reduced (1.0f), 8.0f);
            const float dash[] = { 5.0f, 4.0f };
            juce::Path dp; juce::PathStrokeType (1.4f).createDashedStroke (dp, p, dash, 2);
            g.setColour (C::accent.withAlpha (prog.empty() ? 0.3f : 0.85f)); g.fillPath (dp);
            g.setColour (prog.empty() ? C::textMute : C::text); g.setFont (T::font (12.0f, true));
            g.drawFittedText (juce::String::fromUTF8 ("Folge als MIDI-Clip\nhier herausziehen\n→ in deine DAW"), clipRect.reduced (6), juce::Justification::centred, 3);
        }
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const auto p = e.getPosition();
        int hs = -1, hd = -1, hp = -1, hm = -1;
        for (size_t i = 0; i < styleRects.size(); ++i) if (styleRects[i].contains (p)) hs = (int) i;
        for (int i = 0; i < 3; ++i) if (diceRect[(size_t) i].contains (p)) hd = i;
        for (size_t i = 0; i < padRects.size(); ++i) if (padRects[i].contains (p)) hp = (int) i;
        for (int i = 0; i < 2; ++i) if (moreRect[(size_t) i].contains (p)) hm = i;
        if (hs != hoverStyle || hd != hoverDice || hp != hoverPad || hm != hoverMore) { hoverStyle = hs; hoverDice = hd; hoverPad = hp; hoverMore = hm; repaint(); }
    }
    void mouseExit (const juce::MouseEvent&) override { hoverStyle = hoverDice = hoverPad = hoverMore = -1; repaint(); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto p = e.getPosition();
        clipDrag = clipRect.contains (p);
        for (int i = 0; i < 2; ++i)
            if (keyRect[(size_t) i].contains (p))
            {
                if (auto* prm = proc.apvts.getParameter ("progKeys")) { prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 (i == 0 ? 0.0f : 2.0f)); prm->endChangeGesture(); }
                if (i == 0 && proc.getProgression().empty() && onDice) onDice (0);   // ohne Folge gibt es nichts zu spielen: gleich eine würfeln
                if (onInfo) onInfo (juce::String::fromUTF8 (i == 0 ? "Die Folge spielt: irgendeine Taste halten – sie läuft so, wie sie unten steht."
                                                                   : "Jede Taste = ein Akkord: du spielst die Akkorde der Skala selbst, immer in der Tonart."));
                repaint(); return;
            }
        for (size_t i = 0; i < styleRects.size(); ++i) if (styleRects[i].contains (p)) { if (onStyle) onStyle ((int) i); repaint(); return; }
        for (int i = 0; i < 3; ++i) if (diceRect[(size_t) i].contains (p)) { if (onDice) onDice (i); repaint(); return; }
        if (undoRect.contains (p)) { if (onHistory) onHistory (true); repaint(); return; }
        if (redoRect.contains (p)) { if (onHistory) onHistory (false); repaint(); return; }
        for (int i = 0; i < 4; ++i) if (lenRect[(size_t) i].contains (p)) { if (onLength) onLength (i); repaint(); return; }
        for (int i = 0; i < 2; ++i) if (moreRect[(size_t) i].contains (p)) { if (onGoto) onGoto (i); return; }
        const auto chips = scaleChords();
        for (size_t i = 0; i < padRects.size() && i < chips.size(); ++i)
            if (padRects[i].contains (p))
            {
                if (e.getNumberOfClicks() >= 2) { if (onAppend) onAppend (chips[i]); }
                else proc.auditionChords ({ chips[i] }, 2.0);
                repaint(); return;
            }
        const auto prog = proc.getProgression();
        for (size_t i = 0; i < blockRects.size() && i < prog.size(); ++i)
            if (blockRects[i].contains (p) && ! prog[i].rest) { proc.auditionChords ({ prog[i] }, 2.0); return; }
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! clipDrag || e.getDistanceFromDragStart() < 6) return;
        clipDrag = false;
        if (onClip)
        {
            const auto f = onClip();
            if (f.existsAsFile()) juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
        }
    }

    // für Tests und Screenshots
    juce::Rectangle<int> styleRect (int i) const { return i >= 0 && i < (int) styleRects.size() ? styleRects[(size_t) i] : juce::Rectangle<int>(); }
    juce::Rectangle<int> keyModeRect (int i) const { return keyRect[(size_t) juce::jlimit (0, 1, i)]; }
    juce::Rectangle<int> diceRectAt (int i) const { return diceRect[(size_t) juce::jlimit (0, 2, i)]; }
    juce::Rectangle<int> undoRectAt() const { return undoRect; }

private:
    void timerCallback() override
    {
        if (! isShowing()) return;
        uint32_t h = (uint32_t) (proc.playingChord.load() + 2) * 2654435761u + (uint32_t) (proc.progKeyDegUi.load() + 2) * 97u + (uint32_t) proc.progKeyMode() * 7919u
                     + (uint32_t) (proc.currentKey().root * 131 + proc.currentKey().scale * 31) + (uint32_t) currentLenItem() * 17u
                     + (uint32_t) ((int) proc.apvts.state.getProperty ("chordStyle", -1) + 3) * 1013u;
        for (auto& c : proc.getProgression()) h = h * 131u + (uint32_t) (c.root * 64 + (c.minor ? 32 : 0) + c.kind * 4 + c.ext + (c.rest ? 999 : 0));
        if (h != lastHash) { lastHash = h; repaint(); }
    }
    int currentLenItem() const
    {
        const double b = psy::chordplus::knobToBeats (proc.value ("progLenK"));
        return std::abs (b - 2.0) < 0.01 ? 0 : std::abs (b - 4.0) < 0.01 ? 1 : std::abs (b - 8.0) < 0.01 ? 2 : std::abs (b - 16.0) < 0.01 ? 3 : -1;
    }
    std::vector<psy::Chord> scaleChords() const
    {
        const auto key = proc.currentKey();
        const int n = key.size();
        std::vector<psy::Chord> out;
        if (n < 5) return out;
        for (int i = 0; i < n && i < 9; ++i) out.push_back (psy::harmony::diatonic (key, i));
        return out;
    }
    static void title (juce::Graphics& g, juce::Rectangle<int> sec, int num, const char* t, const char* hint)
    {
        using namespace Design;
        auto row = sec.withHeight (16);
        auto dot = row.removeFromLeft (16).toFloat().withSizeKeepingCentre (15.0f, 15.0f);
        g.setColour (C::accent.withAlpha (0.25f)); g.fillEllipse (dot);
        g.setColour (C::accent); g.setFont (T::font (10.5f, true));
        g.drawText (juce::String (num), dot.toNearestInt(), juce::Justification::centred);
        row.removeFromLeft (8);
        g.setColour (C::text); g.setFont (T::font (11.5f, true).withExtraKerningFactor (0.08f));
        const auto tt = juce::String::fromUTF8 (t);
        const int w = juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), tt) + 14;
        g.drawText (tt, row.removeFromLeft (w), juce::Justification::centredLeft);
        g.setColour (C::textMute.brighter (0.15f)); g.setFont (T::font (11.0f));
        g.drawText (juce::String::fromUTF8 (hint), row, juce::Justification::centredLeft);
    }
    // eine Taste -> ganze Folge (mehrere Blöcke) bzw. eine Taste -> ein Akkord (drei Töne übereinander)
    static void drawKeyPicture (juce::Graphics& g, juce::Rectangle<float> r, bool single, bool on)
    {
        using namespace Design;
        const auto c = on ? C::accent : C::textMute;
        auto keyR = r.removeFromLeft (14.0f).reduced (0.0f, 4.0f);
        g.setColour (C::text.withAlpha (on ? 0.95f : 0.5f)); g.fillRoundedRectangle (keyR, 2.5f);
        r.removeFromLeft (4.0f);
        juce::Path arrow;
        const float my = r.getCentreY();
        arrow.startNewSubPath (r.getX(), my); arrow.lineTo (r.getX() + 9.0f, my);
        g.setColour (c); g.strokePath (arrow, juce::PathStrokeType (1.6f));
        juce::Path head; head.addTriangle (r.getX() + 9.0f, my - 3.5f, r.getX() + 9.0f, my + 3.5f, r.getX() + 14.0f, my);
        g.fillPath (head);
        r.removeFromLeft (18.0f);
        if (single)
            for (int i = 0; i < 3; ++i) g.fillRoundedRectangle (r.getX(), r.getY() + 6.0f + (float) i * 11.0f, r.getWidth(), 7.0f, 2.0f);
        else
            for (int i = 0; i < 4; ++i)
            {
                g.setColour (c.withAlpha (i == 1 ? 1.0f : 0.55f));
                g.fillRoundedRectangle (r.getX() + (float) i * (r.getWidth() / 4.0f), r.getY() + 6.0f + (float) ((i * 5) % 3) * 6.0f, r.getWidth() / 4.0f - 2.0f, 16.0f, 2.0f);
            }
    }
    static void drawRhythm (juce::Graphics& g, juce::Rectangle<float> r, const chordeasy::Style& s, juce::Colour col)
    {
        const auto& cats = motions::catalog();
        if (s.motionCat < 0 || s.motionCat >= (int) cats.size()) return;
        const auto& items = cats[(size_t) s.motionCat].items;
        if (s.motionItem < 0 || s.motionItem >= (int) items.size()) return;
        const auto& m = items[(size_t) s.motionItem];
        g.setColour (col.withAlpha (0.12f)); g.fillRoundedRectangle (r, 3.0f);
        const auto hs = psy::harmony::hits (m.rhythm, 4.0, 3, 5u);
        g.setColour (col);
        if (hs.empty()) { g.fillRoundedRectangle (r.reduced (2.0f, r.getHeight() * 0.28f), 2.0f); }
        for (const auto& h : hs)
        {
            const float x0 = r.getX() + (float) (h.start / 4.0) * r.getWidth(), w = std::max (2.0f, (float) (h.len / 4.0) * r.getWidth() - 1.0f);
            const float hh = h.voice < 0 ? r.getHeight() - 4.0f : (r.getHeight() - 4.0f) / 3.0f;
            const float y0 = h.voice < 0 ? r.getY() + 2.0f : r.getBottom() - 2.0f - hh * (float) (1 + juce::jlimit (0, 2, h.voice));
            g.fillRoundedRectangle (x0, y0, std::min (w, r.getRight() - x0), hh, 1.2f);
        }
        if (m.melody > 0)
        {
            g.setColour (Design::C::play);
            for (int i = 0; i < 8; ++i) g.fillEllipse (r.getX() + 2.0f + (float) i * (r.getWidth() - 6.0f) / 7.0f, r.getY() - 5.0f + (float) ((i * 3) % 4), 3.0f, 3.0f);
        }
    }
    static void drawDie (juce::Graphics& g, juce::Rectangle<float> r, int pips)
    {
        using namespace Design;
        g.setColour (C::text); g.fillRoundedRectangle (r, 5.0f);
        g.setColour (C::bg);
        const float s = r.getWidth() / 4.0f, d = r.getWidth() * 0.17f;
        auto pip = [&] (int cx, int cy) { g.fillEllipse (r.getX() + s * (float) cx - d * 0.5f, r.getY() + s * (float) cy - d * 0.5f, d, d); };
        if (pips % 2 == 1) pip (2, 2);
        if (pips >= 2) { pip (1, 1); pip (3, 3); }
        if (pips >= 4) { pip (3, 1); pip (1, 3); }
        if (pips == 6) { pip (1, 2); pip (3, 2); }
    }
    static void drawArrow (juce::Graphics& g, juce::Rectangle<float> r, bool back)
    {
        using namespace Design;
        juce::Path p;
        const float x0 = back ? r.getX() : r.getRight(), x1 = back ? r.getRight() : r.getX(), dir = back ? 1.0f : -1.0f;
        p.startNewSubPath (x1, r.getBottom());
        p.quadraticTo (x1, r.getY() + 2.0f, x0 + dir * 5.0f, r.getY() + 2.0f);
        g.setColour (C::textDim); g.strokePath (p, juce::PathStrokeType (1.8f));
        juce::Path h; h.addTriangle (x0 + dir * 6.0f, r.getY() - 3.0f, x0 + dir * 6.0f, r.getY() + 7.0f, x0 - dir * 1.0f, r.getY() + 2.0f);
        g.fillPath (h);
    }

    FractalKeysProcessor& proc;
    juce::Slider moodSlider, dareSlider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> moodAtt, dareAtt;
    juce::Rectangle<int> secA, secB, secC, secD, secE, padArea, folgeArea, clipRect, undoRect, redoRect, moodRect, dareRect, lenLabel;
    std::array<juce::Rectangle<int>, 2> keyRect, moreRect;
    std::array<juce::Rectangle<int>, 3> diceRect;
    std::array<juce::Rectangle<int>, 4> lenRect;
    std::vector<juce::Rectangle<int>> styleRects, padRects, blockRects;
    int hoverStyle = -1, hoverDice = -1, hoverPad = -1, hoverMore = -1;
    bool clipDrag = false;
    uint32_t lastHash = 0;
};
