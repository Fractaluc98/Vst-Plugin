#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include <map>

namespace PsyColours
{
    const juce::Colour bg       { 0xff0c0a12 };
    const juce::Colour panel    { 0xff16121f };
    const juce::Colour panelHi  { 0xff201a2d };
    const juce::Colour line     { 0xff2c2440 };
    const juce::Colour text     { 0xffd9d3e8 };
    const juce::Colour dim      { 0xff8a82a0 };
    const juce::Colour green    { 0xff39ff88 };
    const juce::Colour magenta  { 0xffff3dbb };
    const juce::Colour cyan     { 0xff3de0ff };
    const juce::Colour gold     { 0xffffc23d };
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
};

// ---------------------------------------------------------------------------
// Pianoroll für das Pattern
class StepView : public juce::Component
{
public:
    explicit StepView (FractalKeysProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    FractalKeysProcessor& proc;
    int dragStep = -1;
    bool dragChanged = false;
    psy::Pattern dragPattern;

    struct Geometry { int lo, hi, steps; float gutter, colW, rowH; };
    Geometry geometry (const psy::Pattern&) const;
    bool hit (const juce::MouseEvent&, const psy::Pattern&, int& step, int& degree) const;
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
class FractalKeysEditor : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    explicit FractalKeysEditor (FractalKeysProcessor&);
    ~FractalKeysEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    // MIDI-Dateien direkt aufs Plugin ziehen
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dropHighlight = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dropHighlight = false; repaint(); }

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
    std::map<juce::String, Ctrl> ctrls;

    juce::TextButton modeButtons[4];
    juce::TextButton catButtons[3];
    int lastCategory = -1;
    void setCategory (int c);
    void showCtrl (const juce::String& id, bool visible);
    void setCtrlLabel (const juce::String& id, const juce::String& text);
    juce::TextButton diceButton { juce::String::fromUTF8 ("WÜRFELN") };
    juce::TextButton rhythmButton { "Nur Rhythmus" };
    juce::TextButton notesButton { juce::String::fromUTF8 ("Nur Töne") };
    juce::TextButton backButton { "<" }, fwdButton { ">" };
    juce::TextButton unlockButton { juce::String::fromUTF8 ("Sperren lösen") };
    juce::TextButton clearButton { juce::String::fromUTF8 ("Leeren") };
    juce::TextButton saveButton { "MIDI speichern..." };
    juce::TextButton varyButton { "Variieren" };
    juce::TextButton importButton { "MIDI laden..." };
    juce::TextButton savePresetButton { "Preset speichern..." };
    juce::ComboBox presetBox;
    juce::Label infoLabel;
    juce::Array<juce::File> userPresetFiles;
    bool dropHighlight = false;
    int lastGenHash = 0;
    void refreshPresetList();
    void showInfo (const juce::String& text);
    juce::Label historyLabel;
    juce::Label statusLabel;
    StepView stepView;
    MidiDragBox dragBox;
    std::unique_ptr<juce::FileChooser> chooser;

    juce::Rectangle<int> panelChords, panelArp, panelPattern, panelGen, header;
    int lastVersion = -1, lastStep = -2, lastIn = -2, lastOut = -2;

    void addCombo (const juce::String& id, const juce::String& text);
    void addKnob (const juce::String& id, const juce::String& text);
    void addToggle (const juce::String& id, const juce::String& text);
    void place (const juce::String& id, juce::Rectangle<int> r);
    void drawPanel (juce::Graphics&, juce::Rectangle<int>, const juce::String& title, juce::Colour accent);
    void setMode (int m);
    void timerCallback() override;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FractalKeysEditor)
};
