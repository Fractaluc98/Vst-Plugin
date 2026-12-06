#pragma once
#include <set>

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "ArpPages.h"
#include <map>

// Farbwelt "Eiskristall im Gegenlicht": Nachtblau, Eisblau, Frostweiß, Prisma-Lavendel, Sonnengold
namespace PsyColours
{
    const juce::Colour bg       { 0xff060a14 };   // Nachthimmel
    const juce::Colour bgTop    { 0xff0d1a33 };   // Himmelblau oben
    const juce::Colour panel    { 0xd90d1527 };   // leicht durchscheinend
    const juce::Colour panelHi  { 0xff16223b };
    const juce::Colour line     { 0xff263856 };
    const juce::Colour text     { 0xffe8f3ff };
    const juce::Colour dim      { 0xff7f93b4 };
    const juce::Colour green    { 0xff8fe3ff };   // Eisblau (Hauptakzent, Grundton)
    const juce::Colour magenta  { 0xffb9a8ff };   // Prisma-Lavendel (Melodietöne)
    const juce::Colour cyan     { 0xffd9f6ff };   // Frostweiß
    const juce::Colour gold     { 0xffffd47a };   // Sonne (Sperren, Fast-Kategorie)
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
    explicit StepView (FractalKeysProcessor& p) : proc (p) { setWantsKeyboardFocus (true); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;
    std::function<void (const juce::String&)> onInfo;   // Hinweise an die Kopfzeile
    std::vector<int> selection() const { return { sel.begin(), sel.end() }; }
    void randomVelocity (int lo, int hi, bool accent);

private:
    FractalKeysProcessor& proc;
    enum class Drag { None, Move, Resize, Marquee, Pending, Velocity };
    static constexpr float velLaneH = 46.0f;
    float rollH() const { return std::max (40.0f, (float) getHeight() - velLaneH - 4.0f); }
    void setVelocityAt (juce::Point<float> pos, bool commitNow);
    Drag drag = Drag::None;
    std::set<int> sel;          // ausgewählte Noten (Step-Indizes)
    std::set<int> origSel;
    int dragNote = -1;          // Note, an der gezogen wird
    int grabStep = 0, grabDegree = 0;
    bool duplicating = false;   // Option/Alt beim Ziehen = Kopie
    bool changed = false;
    float lastLength = 1.0f;    // Länge (in Steps) für neue Noten
    juce::Point<float> downPos;
    juce::Rectangle<float> marquee;
    int pendingStep = 0, pendingDegree = 0;
    psy::Pattern origPattern;

    void moveSelection (const psy::Pattern& from, const std::set<int>& which, int dStep, int dDeg, bool copy, psy::Pattern& out, std::set<int>& newSel) const;
    void selectRow (int degree, bool add);
    struct Geometry { int lo, hi, steps; float gutter, colW, rowH; };
    Geometry geometry (const psy::Pattern&) const;
    bool hit (const juce::MouseEvent&, const psy::Pattern&, int& step, int& degree) const;
    int noteAt (juce::Point<float> pos, const psy::Pattern&, bool& onRightEdge) const;
    void commit (const psy::Pattern& p, bool toHistory);
};

// ---------------------------------------------------------------------------
// Arp-Sequenzer: Steps mit Aktion, Tempo, Chance und Oktave + Vorschau der Noten
class ArpStepView : public juce::Component
{
public:
    explicit ArpStepView (FractalKeysProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    std::function<void (const juce::String&)> onInfo;

private:
    FractalKeysProcessor& proc;
    enum Row { RowNumber, RowAction, RowRate, RowChance, RowOct, RowPreview, RowNone };
    struct Layout { float colW, x0; juce::Rectangle<float> rows[6]; };
    Layout layout() const;
    Row rowAt (juce::Point<float>, int& col) const;
    void setStepParam (int step, const char* field, float value);
    float stepParam (int step, const char* field) const;
    int dragCol = -1;
    Row dragRow = RowNone;
    float dragStartVal = 0.0f;
    float dragStartY = 0.0f;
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
    void mouseEnter (const juce::MouseEvent&) override;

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

    juce::TextButton modeButtons[3];
    juce::TextButton pageButtons[2];                 // Seiten wie in Serum: GENERATOR | ARP & AKKORDE
    int page = 0;
    juce::Rectangle<int> tabBar;
    void setPage (int p);
    juce::TextButton arpButton { "ARP" };
    std::unique_ptr<APVTS::ButtonAttachment> arpButtonAtt;
    juce::Rectangle<int> panelArpSeq;
    int lastModeShown = -1;
    int arpTick = 0;
    juce::TextButton catButtons[3];
    int lastCategory = -1;
    void setCategory (int c);
    void showCtrl (const juce::String& id, bool visible);
    void setCtrlLabel (const juce::String& id, const juce::String& text);
    juce::TextButton diceButton { juce::String::fromUTF8 ("WÜRFELN") };
    juce::TextButton rhythmButton { "Nur Rhythmus" };
    juce::TextButton swapButton { juce::String::fromUTF8 ("Blöcke tauschen") };
    juce::TextButton splitButton { "Teilen" };
    juce::TextButton glitchButton { "GLITCH" };
    juce::TextButton flatButton { "FLAT" };
    juce::Slider velMinSlider, velMaxSlider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> velMinAtt, velMaxAtt;
    juce::TextButton velRandomButton { "Random" };
    juce::ToggleButton velAccentToggle { "Beat betonen" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> velAccentAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> flatAtt;
    juce::TextButton mergeButton { juce::String::fromUTF8 ("Zusammenfügen") };
    juce::TextButton notesButton { juce::String::fromUTF8 ("Nur Töne") };
    juce::TextButton backButton { juce::String::fromUTF8 ("↶ Undo") }, fwdButton { juce::String::fromUTF8 ("Redo ↷") };
    juce::TextButton presetPrev { juce::String::fromUTF8 ("◀") }, presetNext { juce::String::fromUTF8 ("▶") };
    void stepPreset (int dir);
    juce::TextButton unlockButton { juce::String::fromUTF8 ("Sperren lösen") };
    juce::TextButton clearButton { juce::String::fromUTF8 ("Leeren") };
    juce::TextButton saveButton { "MIDI speichern..." };
    juce::TextButton varyButton { "Variieren" };
    juce::TextButton importButton { "MIDI laden..." };
    juce::TextButton savePresetButton { "Preset speichern..." };
    juce::ComboBox presetBox;
    juce::ComboBox libraryBox;                       // Bassline-Bibliothek (eigener Ordner)
    juce::TextButton libFolderButton { juce::String::fromUTF8 ("Ordner…") };
    juce::Array<juce::File> libraryList;
    void refreshLibrary();
    juce::Label infoLabel;
    juce::Array<juce::File> userPresetFiles;
    bool dropHighlight = false;
    int lastGenHash = 0;
    void refreshPresetList();
    bool regenPending = false, regenCommit = false, suppressRegen = false;
    void requestRegen (bool commit);
    juce::String describe (const juce::String& id) const;
    void showInfo (const juce::String& text);
    juce::Label historyLabel;
    juce::Label statusLabel;
    StepView stepView;
    ArpStepView arpView;
    MusterView musterView;
    ChordWheel chordWheel;
    ProgressionStrip progStrip;
    juce::TextButton subTabs[3];
    int subPage = 0;
    juce::TextButton plrButtons[3];
    juce::TextButton progBack { juce::String::fromUTF8 ("Letzten löschen") }, progClear { "Leeren" }, wheelToggle { "Tonnetz" };
    void setSubPage (int s);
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
