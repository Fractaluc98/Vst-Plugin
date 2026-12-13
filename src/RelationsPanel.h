#pragma once
// Beziehungs-Engine (Stufe 1): Ausklapp-Panel ZUSAMMENSPIEL auf der GENERATOR-Seite.
// Erstes Bauteil komplett im Design-System (Design.h): Farben, Abstände und Bedienelemente nur aus den Tokens.
#include "PluginProcessor.h"
#include "Design.h"

class RelationsPanel : public juce::Component
{
public:
    RelationsPanel (FractalKeysProcessor& p, std::function<void (const juce::String&)> info) : proc (p), onInfo (std::move (info))
    {
        setLookAndFeel (&look);
        addCombo ("relKick", "Bass und Kick");
        addCombo ("relKickGrid", "Kick-Raster");
        addToggle ("relChord", juce::String::fromUTF8 ("Bass folgt der Akkordfolge"));
        addToggle ("relDuo", juce::String::fromUTF8 ("Lead-Partner zur Bassline"));
        addCombo ("relDuoMode", "Partner spielt");
        addNumber ("relDuoCh", "MIDI-Kanal");
        addNumber ("relDuoOct", "Oktaven über dem Bass");
        addCombo ("relEnergy", "Energieverlauf");
        addCombo ("relEnergyBars", juce::String::fromUTF8 ("Länge"));
        addNumber ("relEnergyAmt", juce::String::fromUTF8 ("Stärke"), true);
        newPartner.setButtonText (juce::String::fromUTF8 ("Partner neu würfeln"));
        newPartner.onClick = [this] { proc.refreshDuo (true); if (onInfo) onInfo (juce::String::fromUTF8 ("Lead-Partner neu gewürfelt – die Bassline bleibt.")); };
        addAndMakeVisible (newPartner);
        if (auto* t = toggles["relDuo"])
            t->onClick = [this]
            {
                proc.refreshDuo();
                if (onInfo) onInfo (proc.flag ("relDuo") ? juce::String::fromUTF8 ("Lead-Partner an: zweite Stimme auf eigenem MIDI-Kanal (in Cubase/Ableton an einen zweiten Synth leiten).")
                                                         : juce::String::fromUTF8 ("Lead-Partner aus."));
                resized(); repaint();
            };
        setSize (460, 484);
    }
    ~RelationsPanel() override { setLookAndFeel (nullptr); }

    void paint (juce::Graphics& g) override
    {
        using namespace Design;
        g.fillAll (C::bg);
        for (int i = 0; i < 3; ++i) panel (g, sections[i], titles[i]);
        hint (g, juce::String::fromUTF8 ("Wirkt nur bei Kategorie BASSLINE. Akkordfolge auf der Seite AKKORDE festlegen – sie muss dafür nicht klingen."), hintBass, 2);
        hint (g, juce::String::fromUTF8 ("Wirkt auf alles, was das Plugin spielt (alle Seiten), und im Export. Aus = wie bisher."), hintEnergy, 2);
    }

    void resized() override
    {
        using namespace Design;
        auto r = getLocalBounds().reduced (S::md);
        const int rowH = S::labelH + S::controlH;
        auto twoCols = [&] (juce::Rectangle<int> row, const char* a, const char* b)
        {
            const int w = (row.getWidth() - S::sm) / 2;
            place (a, row.removeFromLeft (w));
            row.removeFromLeft (S::sm);
            place (b, row);
        };
        // Bass
        sections[0] = r.removeFromTop (S::titleH + S::sm + rowH + S::sm + S::controlH + S::xs + 28 + S::md);
        {
            auto c = panelContent (sections[0]);
            twoCols (c.removeFromTop (rowH), "relKick", "relKickGrid");
            c.removeFromTop (S::sm);
            toggles["relChord"]->setBounds (c.removeFromTop (S::controlH));
            c.removeFromTop (S::xs);
            hintBass = c.removeFromTop (28);
        }
        r.removeFromTop (S::sm);
        // Lead-Partner
        sections[1] = r.removeFromTop (S::titleH + S::sm + S::controlH + S::sm + rowH + S::sm + S::controlH + S::md);
        {
            auto c = panelContent (sections[1]);
            toggles["relDuo"]->setBounds (c.removeFromTop (S::controlH));
            c.removeFromTop (S::sm);
            auto row = c.removeFromTop (rowH);
            place ("relDuoMode", row.removeFromLeft (200));
            row.removeFromLeft (S::sm);
            place ("relDuoCh", row.removeFromLeft (90));
            row.removeFromLeft (S::sm);
            place ("relDuoOct", row);
            c.removeFromTop (S::sm);
            newPartner.setBounds (c.removeFromTop (S::controlH).removeFromLeft (170));
        }
        r.removeFromTop (S::sm);
        // Energie
        sections[2] = r;
        {
            auto c = panelContent (sections[2]);
            auto row = c.removeFromTop (rowH);
            place ("relEnergy", row.removeFromLeft (200));
            row.removeFromLeft (S::sm);
            place ("relEnergyBars", row.removeFromLeft (100));
            row.removeFromLeft (S::sm);
            place ("relEnergyAmt", row);
            c.removeFromTop (S::xs);
            hintEnergy = c.removeFromTop (28);
        }
        const bool duo = proc.flag ("relDuo");
        for (auto* id : { "relDuoMode", "relDuoCh", "relDuoOct" }) setEnabledId (id, duo);
        newPartner.setEnabled (duo);
    }

private:
    FractalKeysProcessor& proc;
    std::function<void (const juce::String&)> onInfo;
    Design::Look look;
    juce::Rectangle<int> sections[3], hintBass, hintEnergy;
    const char* titles[3] = { "Bass", "Lead-Partner", "Energieverlauf" };
    std::map<juce::String, std::unique_ptr<juce::Label>> labels;
    std::map<juce::String, std::unique_ptr<fk::StepComboBox>> combos;
    std::map<juce::String, std::unique_ptr<juce::Slider>> sliders;
    std::map<juce::String, juce::ToggleButton*> toggles;
    juce::OwnedArray<juce::ToggleButton> toggleOwn;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::ComboBoxAttachment> comboAtts;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::SliderAttachment> sliderAtts;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::ButtonAttachment> buttonAtts;
    juce::TextButton newPartner;

    void addLabel (const char* id, const juce::String& name)
    {
        auto l = std::make_unique<juce::Label> (juce::String(), name);
        l->setFont (Design::T::font (Design::T::label));
        l->setColour (juce::Label::textColourId, Design::C::textDim);
        addAndMakeVisible (*l);
        labels[id] = std::move (l);
    }
    void addCombo (const char* id, const juce::String& name)
    {
        addLabel (id, name);
        auto c = std::make_unique<fk::StepComboBox>();
        if (auto* prm = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id))) c->addItemList (prm->choices, 1);
        addAndMakeVisible (*c);
        fkTag (*c, id);
        comboAtts.add (new juce::AudioProcessorValueTreeState::ComboBoxAttachment (proc.apvts, id, *c));
        combos[id] = std::move (c);
    }
    void addNumber (const char* id, const juce::String& name, bool percent = false)
    {
        addLabel (id, name);
        auto s = std::make_unique<juce::Slider> (percent ? juce::Slider::LinearBar : juce::Slider::IncDecButtons, juce::Slider::TextBoxLeft);
        addAndMakeVisible (*s);
        fkTag (*s, id);
        sliderAtts.add (new juce::AudioProcessorValueTreeState::SliderAttachment (proc.apvts, id, *s));
        if (percent)
        {
            s->textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (v * 100.0)) + " %"; };
            s->valueFromTextFunction = [] (const juce::String& t) { return t.retainCharacters ("0123456789").getDoubleValue() / 100.0; };
            s->updateText();
        }
        sliders[id] = std::move (s);
    }
    void addToggle (const char* id, const juce::String& name)
    {
        auto* t = toggleOwn.add (new juce::ToggleButton (name));
        addAndMakeVisible (t);
        fkTag (*t, id);
        buttonAtts.add (new juce::AudioProcessorValueTreeState::ButtonAttachment (proc.apvts, id, *t));
        toggles[id] = t;
    }
    void place (const char* id, juce::Rectangle<int> r)
    {
        if (auto it = labels.find (id); it != labels.end()) it->second->setBounds (r.removeFromTop (Design::S::labelH));
        if (auto it = combos.find (id); it != combos.end()) it->second->setBounds (r.removeFromTop (Design::S::controlH));
        if (auto it = sliders.find (id); it != sliders.end()) it->second->setBounds (r.removeFromTop (Design::S::controlH));
    }
    void setEnabledId (const char* id, bool on)
    {
        if (auto it = combos.find (id); it != combos.end()) it->second->setEnabled (on);
        if (auto it = sliders.find (id); it != sliders.end()) it->second->setEnabled (on);
        if (auto it = labels.find (id); it != labels.end()) it->second->setAlpha (on ? 1.0f : 0.4f);
    }
};
