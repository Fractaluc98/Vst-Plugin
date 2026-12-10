#pragma once
// VOICE-TO-MELODY: Bereich „STIMME → MIDI“ auf der Seite MELODIE (A0 + B).
// Eigenständige Komponente: Laden, neu analysieren, Original löschen, Speichern im Projekt an/aus,
// Wellenform, Tonhöhenkurve und erkannte Noten, MIDI-Clip ziehen. Liest nur getVoiceView() (GUI-Thread).
#include "PluginProcessor.h"
#include "Design.h"

class StimmeView : public juce::Component, private juce::Timer
{
public:
    explicit StimmeView (FractalKeysProcessor& p) : proc (p)
    {
        for (auto* b : { &loadBtn, &reBtn, &delBtn })
            addAndMakeVisible (*b);
        addAndMakeVisible (keepBtn);
        addAndMakeVisible (engBtn);
        engBtn.setTooltip (juce::String::fromUTF8 ("Erkannte Stimme mit den aktuellen Einstellungen der Melodie-Engine (Intelligent, Profil, Akkordfolge, Tonart) "
                                                   "verarbeiten und als MIDI speichern – Original und Ergebnis als zwei Spuren."));
        engBtn.onClick = [this]
        {
            chooser = std::make_unique<juce::FileChooser> (juce::String::fromUTF8 ("Stimme durch die Melodie-Engine – speichern als"),
                                                           juce::File::getSpecialLocation (juce::File::userDesktopDirectory).getChildFile ("Stimme FractalKeys.mid"), "*.mid");
            chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                                  [this] (const juce::FileChooser& fc)
                                  {
                                      const auto f = fc.getResult();
                                      if (f == juce::File()) return;
                                      engMsg = proc.interpretVoiceToFile (f.withFileExtension ("mid"));
                                      repaint();
                                  });
        };
        loadBtn.setTooltip (juce::String::fromUTF8 ("Gesummte Aufnahme laden (WAV, AIFF, FLAC; max. 2 Minuten). Du kannst die Datei auch aufs Plugin ziehen."));
        reBtn.setTooltip (juce::String::fromUTF8 ("Original erneut analysieren – ersetzt die erkannte Melodie."));
        delBtn.setTooltip (juce::String::fromUTF8 ("Original-Aufnahme löschen. Die erkannte Melodie bleibt erhalten."));
        keepBtn.setTooltip (juce::String::fromUTF8 ("Original-Aufnahme komprimiert im Projekt speichern. Aus = nur die erkannte Melodie wird gespeichert."));
        loadBtn.onClick = [this]
        {
            chooser = std::make_unique<juce::FileChooser> (juce::String::fromUTF8 ("Gesummte Aufnahme laden"), juce::File(), "*.wav;*.aif;*.aiff;*.flac");
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                  [this] (const juce::FileChooser& fc) { if (fc.getResult().existsAsFile()) proc.importVoiceFile (fc.getResult()); });
        };
        reBtn.onClick = [this] { proc.reanalyzeVoice(); };
        delBtn.onClick = [this] { proc.deleteVoiceAudio(); };
        keepBtn.onClick = [this] { proc.setVoiceKeepAudio (keepBtn.getToggleState()); };
        refresh();
        startTimerHz (15);
    }

    void resized() override
    {
        auto r = getLocalBounds();
        auto top = r.removeFromTop (26);
        dragRect = top.removeFromRight (150);
        loadBtn.setBounds (top.removeFromLeft (104)); top.removeFromLeft (4);
        reBtn.setBounds (top.removeFromLeft (118)); top.removeFromLeft (4);
        delBtn.setBounds (top.removeFromLeft (110));
        r.removeFromTop (4);
        {
            auto row = r.removeFromTop (22);
            keepBtn.setBounds (row.removeFromLeft (260));
            row.removeFromLeft (8);
            engBtn.setBounds (row.removeFromLeft (std::min (row.getWidth(), 230)));
        }
        infoRect = r.removeFromTop (18);
        r.removeFromTop (4);
        viewRect = r;
    }

    void paint (juce::Graphics& g) override
    {
        using namespace Design;
        const juce::Colour mc (0xffb48cff);
        // Ziehfeld
        {
            const bool ok = ! v.notes.empty();
            g.setColour (ok ? mc.withAlpha (0.18f) : C::track.withAlpha (0.4f));
            g.fillRoundedRectangle (dragRect.toFloat().reduced (1.0f), 4.0f);
            g.setColour (ok ? mc : C::textMute);
            g.drawRoundedRectangle (dragRect.toFloat().reduced (1.0f), 4.0f, 1.0f);
            g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
            g.drawText (juce::String::fromUTF8 ("MIDI-Clip Stimme ziehen"), dragRect, juce::Justification::centred);
        }
        // Info
        {
            juce::String info;
            if (v.name.isNotEmpty()) info << v.name << juce::String::fromUTF8 ("  ·  ");
            if (v.hasAudio) info << juce::String (v.seconds, 1) << " s  ·  ";
            info << juce::String ((int) v.notes.size()) << " Noten";
            if (std::abs (v.tuningCents) >= 1.0f) info << juce::String::fromUTF8 ("  ·  Stimmung ") << (v.tuningCents > 0 ? "+" : "") << juce::roundToInt (v.tuningCents) << " Cent";
            if (v.hasAudio && v.keepAudio && v.storedBytes > 0) info << juce::String::fromUTF8 ("  ·  im Projekt ") << juce::String ((int) (v.storedBytes / 1024)) << " KB";
            if (v.message.isNotEmpty()) info << juce::String::fromUTF8 ("  ·  ") << v.message;
            if (engMsg.isNotEmpty()) info << juce::String::fromUTF8 ("  ·  ") << engMsg;
            g.setColour (v.busy ? mc : C::textDim);
            g.setFont (juce::FontOptions (11.5f));
            g.drawText (info, infoRect, juce::Justification::centredLeft, true);
        }
        // Fläche
        auto r = viewRect.toFloat();
        g.setColour (C::bg.withAlpha (0.55f));
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (C::track);
        g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f);
        if (! v.hasAudio && v.notes.empty())
        {
            g.setColour (C::textDim);
            g.setFont (juce::FontOptions (13.0f));
            g.drawFittedText (juce::String::fromUTF8 ("Summe eine Melodie, nimm sie in der DAW auf und zieh die WAV-Datei hierher (oder „WAV laden …“).\nFractalKeys erkennt Tonhöhen, Anfänge und Längen und macht daraus MIDI."),
                              viewRect.reduced (16), juce::Justification::centred, 4);
            return;
        }
        const double total = std::max (0.5, v.hasAudio ? v.seconds : (v.notes.empty() ? 1.0 : v.notes.back().start + v.notes.back().length + 0.2));
        auto inner = r.reduced (6.0f, 4.0f);
        auto wave = inner.removeFromTop (std::min (34.0f, inner.getHeight() * 0.22f));
        inner.removeFromTop (4.0f);
        auto xAt = [&] (double t) { return inner.getX() + (float) (t / total) * inner.getWidth(); };
        // Wellenform
        if (! v.envelope.empty() && v.hasAudio)
        {
            g.setColour (C::textMute.withAlpha (0.6f));
            const float mid = wave.getCentreY(), h = wave.getHeight() * 0.5f;
            for (size_t i = 0; i < v.envelope.size(); ++i)
            {
                const float x = wave.getX() + (float) i / (float) v.envelope.size() * wave.getWidth();
                g.drawVerticalLine ((int) x, mid - v.envelope[i] * h, mid + v.envelope[i] * h);
            }
        }
        // Tonhöhen-Bereich
        float lo = 127.0f, hi = 0.0f;
        for (auto& n : v.notes) { lo = std::min (lo, (float) n.note); hi = std::max (hi, (float) n.note); }
        for (auto p : v.pitch) if (p >= 0.0f) { lo = std::min (lo, p); hi = std::max (hi, p); }
        if (lo > hi) { lo = 55.0f; hi = 72.0f; }
        lo = std::floor (lo) - 2.0f; hi = std::ceil (hi) + 2.0f;
        auto yAt = [&] (float m) { return inner.getBottom() - (m - lo + 0.5f) / (hi - lo + 1.0f) * inner.getHeight(); };
        const float rowH = inner.getHeight() / (hi - lo + 1.0f);
        // Raster: C-Linien
        g.setFont (juce::FontOptions (9.5f));
        for (int m = (int) lo; m <= (int) hi; ++m)
            if (m % 12 == 0)
            {
                g.setColour (C::track.withAlpha (0.8f));
                g.drawHorizontalLine ((int) yAt ((float) m), inner.getX(), inner.getRight());
                g.setColour (C::textMute);
                g.drawText (juce::MidiMessage::getMidiNoteName (m, true, true, 3), (int) inner.getX() + 2, (int) yAt ((float) m) - 11, 40, 10, juce::Justification::left);
            }
        // erkannte Noten
        for (auto& n : v.notes)
        {
            const float x0 = xAt (n.start), x1 = xAt (n.start + n.length);
            juce::Rectangle<float> nr (x0, yAt ((float) n.note) - rowH * 0.5f, std::max (2.0f, x1 - x0), std::max (3.0f, rowH));
            g.setColour (mc.withAlpha (0.35f + 0.55f * n.confidence));
            g.fillRoundedRectangle (nr, 2.0f);
            if (nr.getWidth() > 26.0f && rowH >= 9.0f)
            {
                g.setColour (C::bg);
                g.setFont (juce::FontOptions (std::min (11.0f, rowH), juce::Font::bold));
                g.drawText (juce::MidiMessage::getMidiNoteName (n.note, true, true, 3), nr.toNearestInt(), juce::Justification::centred, false);
            }
        }
        // Tonhöhenkurve der Stimme
        if (! v.pitch.empty())
        {
            juce::Path path;
            bool pen = false;
            for (size_t i = 0; i < v.pitch.size(); ++i)
            {
                const float p = v.pitch[i];
                if (p < 0.0f) { pen = false; continue; }
                const float x = xAt (v.firstFrameSec + (double) i * v.hopSec), y = yAt (p);
                if (! pen) { path.startNewSubPath (x, y); pen = true; } else path.lineTo (x, y);
            }
            g.setColour (C::text.withAlpha (0.85f));
            g.strokePath (path, juce::PathStrokeType (1.2f));
        }
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragging || ! dragRect.contains (e.getMouseDownPosition()) || e.getDistanceFromDragStart() < 6) return;
        dragging = true;
        const auto f = proc.writeVoiceMidiFile();
        if (f.existsAsFile()) juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
    }
    void mouseUp (const juce::MouseEvent&) override { dragging = false; }

private:
    void timerCallback() override
    {
        if (proc.voiceVersion.load() != seen) refresh();
    }
    void refresh()
    {
        seen = proc.voiceVersion.load();
        v = proc.getVoiceView();
        keepBtn.setToggleState (v.keepAudio, juce::dontSendNotification);
        reBtn.setEnabled (v.hasAudio && ! v.busy);
        delBtn.setEnabled (v.hasAudio && ! v.busy);
        repaint();
    }

    FractalKeysProcessor& proc;
    FractalKeysProcessor::VoiceView v;
    int seen = -1;
    bool dragging = false;
    juce::TextButton loadBtn { juce::String::fromUTF8 ("WAV laden …") }, reBtn { juce::String::fromUTF8 ("Neu analysieren") }, delBtn { juce::String::fromUTF8 ("Original löschen") };
    juce::ToggleButton keepBtn { juce::String::fromUTF8 ("Original im Projekt speichern") };
    juce::TextButton engBtn { juce::String::fromUTF8 ("Durch Melodie-Engine → MIDI …") };
    juce::String engMsg;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Rectangle<int> dragRect, infoRect, viewRect;
};
