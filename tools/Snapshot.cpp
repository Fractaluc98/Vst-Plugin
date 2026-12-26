// Rendert die FractalKeys-Oberfläche als PNG (für die Design-Kontrolle im CI).
#include "../src/PluginProcessor.h"
#include "../src/PluginEditor.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include "RegressionDump.h"
#include "Metrics.h"
#include "../src/core/NoteEdit.h"
#include "../src/core/Rng.h"
#include "../src/core/VoiceLead.h"
#include <cstdio>
#include <map>
#include <set>
#include <functional>
#include <cstdlib>
#include <new>
#include <atomic>
#include <chrono>
#include <random>

static void setFloat (FractalKeysProcessor& p, const char* id, float v)
{
    if (auto* prm = p.apvts.getParameter (id)) prm->setValueNotifyingHost (prm->convertTo0to1 (v));
}

// ---------------- MIDI-Tests mit dem echten Processor (laufen im CI) ----------------
// Test-Playhead: laufender Song (wie Cubase/Ableton bei Wiedergabe), PPQ läuft mit
struct TestPlayHead : juce::AudioPlayHead
{
    bool playing = true; double bpm = 140.0, sr = 48000.0; int64_t samples = 0;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        p.setIsPlaying (playing);
        p.setBpm (bpm);
        p.setPpqPosition ((double) samples / sr * bpm / 60.0);
        p.setTimeInSamples (samples);
        return p;
    }
};

struct MidiRun
{
    FractalKeysProcessor& proc;
    int ons = 0, offs = 0;
    std::set<int> sounding;
    std::vector<int> onNotes, onVels;
    explicit MidiRun (FractalKeysProcessor& p) : proc (p) {}
    void block (const std::vector<juce::MidiMessage>& in = {})
    {
        juce::AudioBuffer<float> buf (2, 512);
        juce::MidiBuffer midi;
        for (auto& m : in) midi.addEvent (m, 0);
        proc.processBlock (buf, midi);
        for (const auto meta : midi)
        {
            const auto m = meta.getMessage();
            if (m.isNoteOn()) { ++ons; onNotes.push_back (m.getNoteNumber()); onVels.push_back (m.getVelocity()); sounding.insert (m.getNoteNumber()); }
            else if (m.isNoteOff()) { ++offs; sounding.erase (m.getNoteNumber()); }
        }
    }
    void run (int n) { for (int i = 0; i < n; ++i) block(); }
    void reset() { ons = offs = 0; onNotes.clear(); onVels.clear(); }
};



// Voice-to-Melody: künstliche „gesummte“ Aufnahme als WAV (Grundton + Obertöne, leichtes Vibrato, Pausen)
static juce::File makeHumWav (const std::vector<std::pair<int, double>>& notes, double sr, const juce::String& name, double pauseSec = 0.12)
{
    juce::AudioBuffer<float> buf (1, 1);
    std::vector<float> x;
    double ph = 0.0;
    for (int i = 0; i < (int) (0.25 * sr); ++i) x.push_back (0.0f);
    for (auto& [m, len] : notes)
    {
        const int n = (int) (len * sr);
        for (int i = 0; i < n; ++i)
        {
            const double t = i / sr;
            const double hz = 440.0 * std::pow (2.0, (m - 69.0 + 0.2 * std::sin (2.0 * juce::MathConstants<double>::pi * 5.0 * t)) / 12.0);
            ph += 2.0 * juce::MathConstants<double>::pi * hz / sr;
            const double env = std::min ({ 1.0, t / 0.02, (len - t) / 0.03 });
            x.push_back ((float) (0.2 * env * (std::sin (ph) + 0.5 * std::sin (2 * ph) + 0.3 * std::sin (3 * ph))));
        }
        for (int i = 0; i < (int) (pauseSec * sr); ++i) x.push_back (0.0f);
    }
    buf.setSize (1, (int) x.size());
    std::copy (x.begin(), x.end(), buf.getWritePointer (0));
    auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile (name + ".wav");
    f.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> os = std::make_unique<juce::FileOutputStream> (f);
    if (auto w = wav.createWriterFor (os, juce::AudioFormatWriterOptions{}.withSampleRate (sr).withNumChannels (1).withBitsPerSample (24)))
    {
        const float* ch[] = { buf.getReadPointer (0) };
        w->writeFromFloatArrays (ch, 1, buf.getNumSamples());
    }
    return f;
}

// Phase 2: Musterkarte des Design-Systems (nur Screenshot, nicht im Plugin)
struct DesignGallery : juce::Component
{
    Design::Look look;
    juce::Slider k1, k2, k3, k4;
    juce::Label l1, l2, l3, l4;
    juce::TextButton b1 { "Standard laden" }, b2 { "Aktiv" }, b3 { "Aus" };
    juce::ToggleButton t1 { "Schalter aus" }, t2 { "Schalter an" }, t3 { juce::String::fromUTF8 ("Nicht verfügbar") };
    juce::ComboBox cb;
    DesignGallery()
    {
        setLookAndFeel (&look);
        int i = 0;
        for (auto* k : { &k1, &k2, &k3, &k4 })
        {
            k->setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            k->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 60, 16);
            k->setRange (i == 1 ? -1.0 : 0.0, 1.0, 0.01);
            k->setValue (i == 0 ? 0.65 : i == 1 ? -0.4 : i == 2 ? 0.3 : 0.8);
            addAndMakeVisible (k);
            ++i;
        }
        k3.setEnabled (false);
        const char* names[] = { "Regler", "Bipolar", "Aus", "Moduliert" };
        i = 0;
        for (auto* l : { &l1, &l2, &l3, &l4 }) { l->setText (names[i++], juce::dontSendNotification); l->setJustificationType (juce::Justification::centred); addAndMakeVisible (l); }
        b2.setClickingTogglesState (true); b2.setToggleState (true, juce::dontSendNotification);
        b3.setEnabled (false);
        t2.setToggleState (true, juce::dontSendNotification);
        t3.setEnabled (false);
        cb.addItemList ({ "100 %", "115 %", "130 %" }, 1); cb.setSelectedId (1);
        for (auto* c : std::initializer_list<juce::Component*> { &b1, &b2, &b3, &t1, &t2, &t3, &cb }) addAndMakeVisible (c);
        setSize (900, 440);
    }
    ~DesignGallery() override { setLookAndFeel (nullptr); }
    juce::Rectangle<int> pKnobs, pControls, pColours;
    void resized() override
    {
        using namespace Design;
        auto a = getLocalBounds().reduced (S::lg);
        auto row = a.removeFromTop (S::titleH + 3 * S::controlH + 2 * S::md + S::md);
        pKnobs = row.removeFromLeft (420); row.removeFromLeft (S::md); pControls = row;
        a.removeFromTop (S::md); pColours = a;
        auto k = panelContent (pKnobs);
        const int w = k.getWidth() / 4;
        juce::Slider* ks[] = { &k1, &k2, &k3, &k4 }; juce::Label* ls[] = { &l1, &l2, &l3, &l4 };
        for (int j = 0; j < 4; ++j)
        {
            auto c = k.removeFromLeft (w).withSizeKeepingCentre (90, S::labelH + S::knob + S::valueH);
            ls[j]->setBounds (c.removeFromTop (S::labelH));
            ks[j]->setBounds (c);
        }
        auto c = panelContent (pControls);
        auto r1 = c.removeFromTop (S::controlH); const int bw = (r1.getWidth() - 2 * S::sm) / 3;
        b1.setBounds (r1.removeFromLeft (bw)); r1.removeFromLeft (S::sm); b2.setBounds (r1.removeFromLeft (bw)); r1.removeFromLeft (S::sm); b3.setBounds (r1);
        c.removeFromTop (S::md);
        auto r2 = c.removeFromTop (S::controlH);
        t1.setBounds (r2.removeFromLeft (bw)); r2.removeFromLeft (S::sm); t2.setBounds (r2.removeFromLeft (bw)); r2.removeFromLeft (S::sm); t3.setBounds (r2);
        c.removeFromTop (S::md);
        cb.setBounds (c.removeFromTop (S::controlH).removeFromLeft (bw));
    }
    void paint (juce::Graphics& g) override
    {
        using namespace Design;
        g.fillAll (C::bg);
        panel (g, pKnobs, "Regler");
        panel (g, pControls, juce::String::fromUTF8 ("Tasten, Schalter, Menü"));
        panel (g, pColours, "Farben");
        // Modulationsring wie im Plugin (LFO-Farbe) um den vierten Regler
        {
            auto kb = k4.getBounds().toFloat(); kb.removeFromBottom (16.0f);
            const float rad = std::min (kb.getWidth(), kb.getHeight()) * 0.5f + 0.5f;
            const auto ctr = kb.getCentre();
            const auto rp = k4.getRotaryParameters();
            auto ang = [&] (float v) { return rp.startAngleRadians + v * (rp.endAngleRadians - rp.startAngleRadians); };
            juce::Path arc; arc.addCentredArc (ctr.x, ctr.y, rad, rad, 0.0f, ang (0.6f), ang (1.0f), true);
            const juce::Colour lc (Design::C::mod);
            g.setColour (lc.withAlpha (0.9f)); g.strokePath (arc, juce::PathStrokeType (2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        struct Sw { const char* n; juce::Colour c; };
        const Sw sw[] = { { "Hintergrund", C::bg }, { "Flaeche", C::surface }, { "Titel/Feld", C::raised }, { "Spur", C::track }, { "Rand", C::borderStrong },
                          { "Text", C::text }, { "Text gedaempft", C::textDim }, { "Hinweis", C::textMute }, { "Akzent", C::accent }, { "Modulation", C::mod },
                          { "Gespielt", C::play }, { "Warnung", C::danger } };
        auto a = panelContent (pColours);
        const int w = a.getWidth() / 6;
        for (int j = 0; j < 12; ++j)
        {
            auto cell = juce::Rectangle<int> (a.getX() + (j % 6) * w, a.getY() + (j / 6) * 70, w - S::sm, 62);
            g.setColour (sw[j].c); g.fillRoundedRectangle (cell.removeFromTop (34).toFloat(), S::rControl);
            g.setColour (C::textDim); g.setFont (T::font (T::label));
            g.drawText (sw[j].n, cell.withTrimmedTop (4), juce::Justification::topLeft);
        }
    }
};

// 17.12.: JAM allein – zufälliger, in sich ausgeglichener Notenstrom (wie ihn writeOutput liefert: Neuanschlag = Off und On an derselben
// Stelle), verschiedene Blockgrößen, Scatter an. Am Ende darf nichts klingen.
static int runJamFuzz (bool verbose)
{
    int fails = 0;
    if (std::getenv ("FK_JAMONE") != nullptr)
    {
        JamEngine jam; jam.prepare (48000.0); JamSettings js; js.scatter = 0.4f; int64_t clock = 0;
        for (int b = 0; b < 40; ++b)
        {
            juce::MidiBuffer midi;
            if (b == 2) midi.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 10);
            if (b == 10) midi.addEvent (juce::MidiMessage::noteOff (1, 60), 10);
            jam.processMidi (midi, 512, (double) clock / 20571.0, 20571.0, clock, js, false, 1);
            for (const auto meta : midi) std::printf ("Block %d Sample %d: %s\n", b, meta.samplePosition, meta.getMessage().getDescription().toRawUTF8());
            clock += 512;
        }
        return 0;
    }
    for (uint32_t seed = 1; seed <= 60; ++seed)
    {
        JamEngine jam; jam.prepare (48000.0);
        JamSettings js; js.scatter = 0.2f + 0.2f * (float) (seed % 4);
        psy::orbit::Rand rnd (seed * 2654435761u);
        std::array<int, 128> src {}; std::array<int, 128> cnt {};   // src: klingt in der Quelle; cnt: klingt am Ausgang
        int64_t clock = 0; int dbl = 0;
        static const int sizes[] = { 1, 16, 64, 128, 256, 441, 512, 1024 };
        auto block = [&] (bool quiet)
        {
            const int n = sizes[rnd.next() % 8];
            juce::MidiBuffer midi;
            if (! quiet)
                for (int k = 0, sPos = 0; k < 3 && sPos < n; ++k)   // Ereignisse in zeitlicher Reihenfolge
                {
                    const uint32_t r = rnd.next() % 100;
                    const int note = 60 + (int) (rnd.next() % 4);
                    sPos += (int) (rnd.next() % (uint32_t) std::max (1, n / 2));   // auch 0: mehrere Ereignisse an derselben Stelle (sehr kurze Noten)
                    if (sPos >= n) break;
                    if (r < 12 && ! src[(size_t) note]) { midi.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 100), sPos); src[(size_t) note] = 1; }
                    else if (r < 24 && src[(size_t) note]) { midi.addEvent (juce::MidiMessage::noteOff (1, note), sPos); src[(size_t) note] = 0; }
                    else if (r < 34 && src[(size_t) note]) { midi.addEvent (juce::MidiMessage::noteOff (1, note), sPos); midi.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 100), sPos); }
                }
            else
                for (int note = 0; note < 128; ++note) if (src[(size_t) note]) { midi.addEvent (juce::MidiMessage::noteOff (1, note), 0); src[(size_t) note] = 0; }
            const bool dbg = std::getenv ("FK_JAMDBG") != nullptr && seed == 1;
            if (dbg) for (const auto meta : midi) if (meta.getMessage().getNoteNumber() == 60) std::printf ("  ein  %lld %s\n", (long long) clock + meta.samplePosition, meta.getMessage().isNoteOn() ? "ON" : "OFF");
            jam.processMidi (midi, n, (double) clock / 20571.0, 20571.0, clock, js, false, 1);
            for (const auto meta : midi)
            {
                const auto m = meta.getMessage();
                if (! m.isNoteOnOrOff()) continue;
                if (dbg && m.getNoteNumber() == 60) std::printf ("  aus  %lld %s\n", (long long) clock + meta.samplePosition, m.isNoteOn() ? "ON" : "OFF");
                auto& c = cnt[(size_t) m.getNoteNumber()];
                if (m.isNoteOn()) { if (c > 0) ++dbl; ++c; } else if (c > 0) --c;
            }
            clock += n;
        };
        for (int b = 0; b < 4000; ++b) block (false);
        for (int b = 0; b < 300; ++b) block (true);
        int hang = 0; for (int c : cnt) hang += c;
        if (hang != 0 || dbl != 0) { ++fails; if (verbose) std::printf ("      JAM-Fuzz Seed %u: haengend %d, doppelt %d\n", seed, hang, dbl); }
    }
    return fails;
}

static int runJamTests()
{
    int fails = 0;
    auto check = [&fails] (bool ok, const char* what) { std::printf ("%s  %s\n", ok ? "OK  " : "FAIL", what); if (! ok) ++fails; };
    auto fresh = [] (FractalKeysProcessor& p) { p.prepareToPlay (48000.0, 512); };
    {   // 12.12.: JAM (Loop, Glitch, Scatter, Tonsprünge, CC-Zufall, Audio-Glitch, Slice & Shuffle)
        struct Ev { int64_t t; juce::MidiMessage m; };
        auto runJam = [&] (std::function<void (FractalKeysProcessor&)> setup, double beats, std::function<void (FractalKeysProcessor&, double)> during = {}) -> std::vector<Ev>
        {
            FractalKeysProcessor p; fresh (p);
            TestPlayHead ph; ph.bpm = 140.0; p.setPlayHead (&ph);
            setup (p);
            const double spb = 48000.0 * 60.0 / ph.bpm;
            std::vector<Ev> out;
            const int blocks = (int) (beats * spb / 512.0);
            for (int b = 0; b < blocks; ++b)
            {
                juce::AudioBuffer<float> buf (2, 512); buf.clear();
                juce::MidiBuffer midi;
                if (b == 1) midi.addEvent (juce::MidiMessage::noteOn (1, 57, (juce::uint8) 100), 0);
                if (b == blocks - 40) midi.addEvent (juce::MidiMessage::noteOff (1, 57), 0);
                if (during) during (p, (double) ph.samples / spb);
                p.processBlock (buf, midi);
                for (const auto meta : midi) out.push_back ({ ph.samples + meta.samplePosition, meta.getMessage() });
                ph.samples += 512;
            }
            p.setPlayHead (nullptr);
            return out;
        };
        auto balanced = [] (const std::vector<Ev>& ev)
        {
            int open[16][128] = {};
            for (auto& e : ev)
                if (e.m.isNoteOn()) open[e.m.getChannel() - 1][e.m.getNoteNumber()] = 1;
                else if (e.m.isNoteOff()) open[e.m.getChannel() - 1][e.m.getNoteNumber()] = 0;
            for (auto& c : open) for (int v : c) if (v) return false;
            return true;
        };
        auto ons = [] (const std::vector<Ev>& ev) { int n = 0; for (auto& e : ev) n += e.m.isNoteOn() ? 1 : 0; return n; };
        auto base = [] (FractalKeysProcessor& p) { p.apvts.getRawParameterValue ("vel100")->store (0.0f); p.setParamIndex ("module", 0); p.setParamIndex ("mode", 2); };
        const auto plain = runJam (base, 24.0);
        {
            int open[16][128] = {};
            for (auto& e : plain) { if (e.m.isNoteOn()) open[e.m.getChannel() - 1][e.m.getNoteNumber()] = 1; else if (e.m.isNoteOff()) open[e.m.getChannel() - 1][e.m.getNoteNumber()] = 0; }
            for (int c = 0; c < 16; ++c) for (int n = 0; n < 128; ++n) if (open[c][n]) std::printf ("      offen: Kanal %d Note %d\n", c + 1, n);
            std::printf ("      Noten: %d, letztes Ereignis bei Beat %.2f\n", ons (plain), plain.empty() ? 0.0 : (double) plain.back().t / (48000.0 * 60.0 / 140.0));
        }
        check (ons (plain) > 10 && balanced (plain), "JAM aus: Generator spielt normal, nichts haengt");
        const auto jump = runJam ([&] (FractalKeysProcessor& p) { base (p); p.apvts.getRawParameterValue ("jamJump")->store (1.0f); }, 24.0);
        int jumped = 0;
        for (auto& e : jump) if (e.m.isNoteOn()) { bool same = false; for (auto& q : plain) same = same || (q.m.isNoteOn() && q.t == e.t && q.m.getNoteNumber() == e.m.getNoteNumber()); jumped += same ? 0 : 1; }
        check (jumped > 0 && balanced (jump), "JAM Tonspruenge: einzelne Noten springen, kein Haenger");
        const auto gl = runJam ([&] (FractalKeysProcessor& p) { base (p); p.apvts.getRawParameterValue ("jamGlitch")->store (1.0f); }, 24.0);
        check (ons (gl) > ons (plain) && balanced (gl), "JAM MIDI-Glitch: zusaetzliche schnelle Wiederholungen, kein Haenger");
        const auto sc = runJam ([&] (FractalKeysProcessor& p) { base (p); p.apvts.getRawParameterValue ("jamScatter")->store (1.0f); }, 24.0);
        int64_t maxShift = 0; int shifted = 0;
        {
            std::vector<int64_t> a, b;
            for (auto& e : plain) if (e.m.isNoteOn()) a.push_back (e.t);
            for (auto& e : sc) if (e.m.isNoteOn()) b.push_back (e.t);
            for (size_t i = 0; i < std::min (a.size(), b.size()); ++i) { maxShift = std::max (maxShift, b[i] - a[i]); shifted += b[i] != a[i] ? 1 : 0; }
        }
        check (shifted > 0 && maxShift <= (int64_t) (0.041 * 48000) + 512 && balanced (sc), "JAM Scatter: Noten bis 40 ms spaeter, kein Haenger");
        const auto cc = runJam ([&] (FractalKeysProcessor& p) { base (p); p.apvts.getRawParameterValue ("jamCcOn")->store (1.0f); }, 12.0);
        int ccs = 0; for (auto& e : cc) ccs += (e.m.isController() && e.m.getControllerNumber() == 74) ? 1 : 0;
        check (ccs > 5, "JAM CC-Zufall: CC 74 wird gesendet");
        // LOOP: nach 8 Beats festhalten (1 Takt), danach muss sich die Ausgabe exakt alle 4 Beats wiederholen
        const double spb = 48000.0 * 60.0 / 140.0;
        const auto lp = runJam ([&] (FractalKeysProcessor& p) { base (p); p.setParamIndex ("jamLoopLen", 0);
                                  auto pat = p.getPattern();
                                  for (int i = 0; i < pat.length(); ++i) { pat.steps[(size_t) i].on = i % 2 == 0; pat.steps[(size_t) i].degree = i / 2; pat.steps[(size_t) i].prob = 1.0f; }
                                  p.setPattern (pat, false); },
                                40.0, [] (FractalKeysProcessor& p, double beat) { p.apvts.getRawParameterValue ("jamLoop")->store (beat >= 8.0 && beat < 30.0 ? 1.0f : 0.0f); });
        std::vector<std::pair<int64_t, int>> r1, r2, l1, l2;
        for (auto& e : lp)
            if (e.m.isNoteOn())
            {
                const double b = (double) e.t / spb;
                // ½ Takt festgehalten: die Ausgabe wiederholt sich alle 2 Beats (das Muster selbst hat 4 Beats)
                if (b >= 12.0 && b < 14.0) r1.push_back ({ (int64_t) std::llround ((b - 12.0) * 100.0), e.m.getNoteNumber() });
                if (b >= 22.0 && b < 24.0) r2.push_back ({ (int64_t) std::llround ((b - 22.0) * 100.0), e.m.getNoteNumber() });
                if (b >= 2.0 && b < 4.0) l1.push_back ({ (int64_t) std::llround ((b - 2.0) * 100.0), e.m.getNoteNumber() });
                if (b >= 4.0 && b < 6.0) l2.push_back ({ (int64_t) std::llround ((b - 4.0) * 100.0), e.m.getNoteNumber() });
            }
        std::printf ("      LOOP: Takt A %d Noten, Takt B %d Noten, sauber %d\n", (int) r1.size(), (int) r2.size(), balanced (lp) ? 1 : 0);
        std::printf ("      vor dem LOOP: Halbtakte gleich = %d (sollte 0 sein, sonst ist der Test zu leicht)\n", l1 == l2 ? 1 : 0);
        check (! r1.empty() && r1 == r2 && balanced (lp), "JAM LOOP: festgehaltener Takt wiederholt sich exakt, kein Haenger");
        // Slice & Shuffle: gleiche Länge, gleich viele Noten
        {
            FractalKeysProcessor p; fresh (p);
            p.setParamIndex ("cat", 2);   // 16.12.: Slice & Shuffle gilt außerhalb des Leads (im Lead ist es die Schere)
            auto pat = p.getPattern();
            for (int i = 0; i < pat.length(); ++i) { pat.steps[(size_t) i].on = i % 3 == 0; pat.steps[(size_t) i].degree = i; }
            p.setPattern (pat, true);
            int before = 0; for (auto& st : p.getPattern().steps) before += st.on ? 1 : 0;
            p.sliceShuffle();
            int after = 0; for (auto& st : p.getPattern().steps) after += st.on ? 1 : 0;
            check (p.getPattern().length() == pat.length() && after == before, "JAM Slice & Shuffle: gleiche Laenge und Notenzahl");
        }
        {   // 16.12.: Lead-Schere – nie weniger Noten, gleiche Länge
            FractalKeysProcessor p; fresh (p);
            p.setParamIndex ("module", 0); p.setParamIndex ("mode", 2); p.setParamIndex ("cat", 0);
            p.dice();
            const int len = p.getPattern().length();
            int before = 0; for (auto& st : p.getPattern().steps) before += st.on ? 1 : 0;
            p.sliceShuffle();
            int after = 0; for (auto& st : p.getPattern().steps) after += st.on ? 1 : 0;
            check (p.getPattern().length() == len && after >= before, "Lead-Schere: gleiche Laenge, nie weniger Noten");
        }
        // Audio-Glitch: aus = unverändert, an = verändert, keine NaN
        {
            JamEngine je; je.prepare (48000.0);
            JamSettings off, on; on.audioGlitch = 1.0f; on.pan = 1.0f;
            bool same = true, changed = false, finite = true;
            for (int b = 0; b < 200; ++b)
            {
                juce::AudioBuffer<float> x (2, 512), y (2, 512);
                for (int i = 0; i < 512; ++i) { const float v = std::sin ((b * 512 + i) * 0.03f); x.setSample (0, i, v); x.setSample (1, i, v); }
                y.makeCopyOf (x);
                je.processAudio (y, b * 512 / 20571.4, 20571.4, b < 100 ? off : on);
                for (int i = 0; i < 512; ++i)
                {
                    const float d = std::abs (y.getSample (0, i) - x.getSample (0, i));
                    if (b < 100 && d > 1e-6f) same = false;
                    if (b >= 100 && d > 1e-3f) changed = true;
                    if (! std::isfinite (y.getSample (0, i))) finite = false;
                }
            }
            check (same && changed && finite, "JAM Audio-Glitch/Pan: aus = unveraendert, an = veraendert, sauber");
        }
    }
    return fails;
}

static int runLoopStressQuick();
static int runJamFuzz (bool);
static int runHostStress (bool);
static int runMidiTests()
{
    int fails = 0;
    auto check = [&fails] (bool ok, const char* what) { std::printf ("%s  %s\n", ok ? "OK  " : "FAIL", what); if (! ok) ++fails; };
    auto on  = [] (int n) { return juce::MidiMessage::noteOn (1, n, (juce::uint8) 100); };
    auto off = [] (int n) { return juce::MidiMessage::noteOff (1, n); };
    auto fresh = [] (FractalKeysProcessor& p) { p.prepareToPlay (48000.0, 512); };

    {   // 1) STIMMEN: Eingangsnote standardmäßig stumm, mit „Eigene Noten hören“ hörbar
        FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (p);
        p.setParamIndex ("module", FractalKeysProcessor::ModVoices);
        for (int v = 1; v <= 5; ++v) setFloat (p, ("v" + std::to_string (v) + "On").c_str(), 0.0f);
        MidiRun r (p);
        r.block ({ on (60) }); r.run (40);
        check (r.ons == 0, "Stimmen: gehaltene Taste ist nicht zu hoeren (Standard)");
        r.block ({ off (60) }); r.run (20); r.reset();
        setFloat (p, "voicesThru", 1.0f);
        r.block ({ on (62) }); r.run (20);
        check (r.ons == 1, "Stimmen: mit 'Eigene Noten hoeren' genau die Taste hoerbar");
        r.block ({ off (62) }); r.run (40);
        check (r.sounding.empty(), "Stimmen: Note-Off sauber");
    }
    {   // 2) AKKORDE ohne Folge: still; mit Folge: Akkorde; Wechsel zu DIALOG beendet alles
        FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (p);
        p.setParamIndex ("module", FractalKeysProcessor::ModChords);
        p.setProgression ({});
        MidiRun r (p);
        r.block ({ on (60) }); r.run (30);
        check (r.ons >= 3, "Akkorde ohne Folge: Taste klingt als Akkord der Skala (26.12., vorher still)");
        r.block ({ off (60) }); r.run (20); r.reset();
        p.setParamIndex ("progKeys", 1);
        r.block ({ on (60) }); r.run (30);
        check (r.ons == 0, "Akkorde ohne Folge, Tasten wie bisher (altes Projekt): Taste nicht hoerbar");
        p.setParamIndex ("progKeys", 0);
        r.block ({ off (60) }); r.run (20); r.reset();
        p.setProgression ({ { 6, true }, { 7, false }, { 2, false }, { 1, false } });
        r.block ({ on (60) }); r.run (40);
        check (r.ons >= 3, "Akkorde mit Folge: Akkord klingt");
        bool inputOnly = true; for (int n : r.onNotes) if (n != 60) inputOnly = false;
        check (! inputOnly, "Akkorde: es klingen Akkordtoene, nicht nur die Taste");
        // Modulwechsel bei gehaltener Taste
        p.setParamIndex ("module", FractalKeysProcessor::ModDialog);
        r.block(); r.reset();
        check (r.sounding.empty(), "Wechsel Akkorde -> Dialog: alle Akkordtoene beendet");
        r.run (40);
        check (r.ons == 0, "Nach dem Wechsel laufen keine Akkorde weiter");
        r.block ({ off (60) }); r.run (200);
        check (r.sounding.empty(), "Dialog: alle Noten wieder aus");
    }
    {   // 3) GENERATOR (Noten-Modus): eine eingeschaltete Akkordfolge spielt dort NICHT mit
        FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (p);
        p.setParamIndex ("module", FractalKeysProcessor::ModGenerator);
        p.setParamIndex ("mode", 0);
        setFloat (p, "arpOn", 0.0f);
        setFloat (p, "progOn", 1.0f);
        p.setProgression ({ { 6, true }, { 7, false } });
        MidiRun r (p);
        r.block ({ on (66) }); r.run (40);
        check (r.ons == 1, "Generator: nur die Note, keine Akkordfolge im Hintergrund");
        r.block ({ off (66) }); r.run (20);
        check (r.sounding.empty(), "Generator: Note-Off sauber");
    }
    {   // 4) KOSMOS: Taste stumm, Muster spielt; Wechsel zu STIMMEN (alle aus) = Stille
        FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (p);
        p.setParamIndex ("module", FractalKeysProcessor::ModKosmos);
        p.setParamIndex ("arpMuster", 1);
        setFloat (p, "arpOn", 0.0f);
        MidiRun r (p);
        r.block ({ on (66) }); r.run (60);
        check (r.ons >= 2, "Kosmos: Muster spielt");
        for (int v = 1; v <= 5; ++v) setFloat (p, ("v" + std::to_string (v) + "On").c_str(), 0.0f);
        p.setParamIndex ("module", FractalKeysProcessor::ModVoices);
        r.block(); r.reset();
        check (r.sounding.empty(), "Wechsel Kosmos -> Stimmen: Kosmos-Noten beendet");
        r.run (60);
        check (r.ons == 0, "Nach dem Wechsel spielt Kosmos nicht weiter");
        r.block ({ off (66) }); r.run (20);
    }
    {   // 5) STIMMEN: gemeinsamer Tempo-Faktor (2x = doppelt so viele Noten)
        auto count = [&] (int mul)
        {
            FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (p);
            p.setParamIndex ("module", FractalKeysProcessor::ModVoices);
            for (int v = 2; v <= 5; ++v) setFloat (p, ("v" + std::to_string (v) + "On").c_str(), 0.0f);
            setFloat (p, "v1On", 1.0f); setFloat (p, "v1Prob", 1.0f); setFloat (p, "v1Dens", 1.0f);
            setFloat (p, "vgRest", 0.0f); setFloat (p, "vgDens", 1.0f);
            p.setParamIndex ("vgRateMul", mul);
            MidiRun r (p);
            r.block ({ on (60) }); r.run (300);
            r.block ({ off (60) }); r.run (40);
            return r.ons;
        };
        const int a = count (3), b = count (5);
        std::printf ("      Stimmen-Noten bei 1x: %d, bei 2x: %d\n", a, b);
        check (a > 0 && b > (int) (a * 1.5) && b < a * 3, "Stimmen: Tempo-Faktor 2x spielt etwa doppelt so schnell");
    }
    // ---------------- Akkord-Erweiterungen (Dezember 2026) ----------------
    auto chordProc = [&] (FractalKeysProcessor& p)
    {
        fresh (p);
        p.setParamIndex ("module", FractalKeysProcessor::ModChords);
        setFloat (p, "progOn", 1.0f);
        p.setProgression ({ { 6, true }, { 7, false }, { 2, false }, { 1, false } });
    };
    {   // 6) Melodie STATT der Akkorde: nur eine Stimme gleichzeitig, sauberes Ende
        FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); chordProc (p);
        p.setParamIndex ("progMelMode", 1);
        p.setParamIndex ("progMelody", 2);
        MidiRun r (p);
        r.block ({ on (66) });
        size_t maxPoly = 0;
        for (int i = 0; i < 300; ++i) { r.block(); maxPoly = std::max (maxPoly, r.sounding.size()); }
        check (r.ons > 20, "Melodie statt Akkorde: Melodie spielt");
        check (maxPoly <= 2, "Melodie statt Akkorde: keine Akkord-Flaechen (max. 2 Toene gleichzeitig)");
        r.block ({ off (66) }); r.run (60);
        check (r.sounding.empty(), "Melodie statt Akkorde: Note-Off sauber");
    }
    {   // 7) Zufalls-Längen + Triolen + Übergänge + Reise: alles klingt, nichts bleibt hängen
        FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); chordProc (p);
        p.setParamIndex ("progLenMode", 2);
        setFloat (p, "progLenRand", 1.0f);
        p.setParamIndex ("progRhythm", psy::harmony::RTriplets);
        p.setParamIndex ("progTrans", 6);
        setFloat (p, "progTransAmt", 1.0f);
        p.setParamIndex ("progJourney", 1);
        setFloat (p, "progSpread", 0.9f);
        p.setParamIndex ("progVoicing", 8);
        MidiRun r (p);
        r.block ({ on (66) }); r.run (1200);
        check (r.ons > 100, "Zufalls-Laengen/Triolen/Uebergaenge/Reise: es klingt");
        r.block ({ off (66) }); r.run (80);
        check (r.sounding.empty(), "Zufalls-Laengen/Triolen/Uebergaenge/Reise: keine haengenden Noten");
    }
    {   // 8) Chord-Length-Knob: 1/4 Takt wechselt viel öfter als 4 Takte
        auto changes = [&] (float knob)
        {
            FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); chordProc (p);
            setFloat (p, "progLenK", knob);
            MidiRun r (p);
            r.block ({ on (66) });
            int ch = 0, last = -2;
            for (int i = 0; i < 600; ++i) { r.block(); if (p.playingChord.load() != last) { ++ch; last = p.playingChord.load(); } }
            r.block ({ off (66) }); r.run (40);
            return ch;
        };
        const int fast = changes (psy::chordplus::stepToKnob (1)), slow = changes (psy::chordplus::stepToKnob (9));
        std::printf ("      Akkordwechsel bei 1/4 Takt: %d, bei 4 Takten: %d\n", fast, slow);
        check (fast > slow * 4, "Chord Length Knob wirkt (kurz = viele Wechsel)");
        // alte Auswahl „Länge pro Akkord“ stellt den Knob ein
        FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (p);
        p.setParamIndex ("chordLen", 2);
        check (psy::chordplus::knobToBeats (p.value ("progLenK")) == 8.0, "Alte Auswahl 'Laenge pro Akkord' stellt den Knob (2 Takte)");
    }
    {   // 9) Library-Vorschau: spielt ohne Taste, STOP beendet alles
        FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (p);
        MidiRun r (p);
        p.libPreviewStart (psy::library::factoryPresets()[0], 0);
        r.run (200);   // ~2 Sekunden
        check (r.ons > 4, "Library-Vorschau spielt");
        p.libPreviewStop();
        r.run (4);
        check (r.sounding.empty(), "Library-Vorschau: STOP beendet alle Noten");
        // Laden: Akkorde in die Folge, Melodie ins Pattern, Bassline-Presets bleiben unberührt
        const auto& all = psy::library::factoryPresets();
        const psy::library::Preset* both = nullptr;
        for (auto& x : all) if (x.kind == psy::library::KBoth) { both = &x; break; }
        p.loadLibraryPreset (*both, 2, true, 0, 1.0);
        check (p.getProgression().size() == both->chords.size(), "Library: Akkorde geladen");
        int on = 0; for (auto& st : p.getPattern().steps) if (st.on) ++on;
        check (on > 4, "Library: Melodie im Pattern");
    }
    {   // 10) Polarität pro Zuweisung: unipolar bleibt >= 0, bipolar geht in beide Richtungen
        FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (p);
        const int slot = p.assignLfoToParam (0, "progSpread");
        setFloat (p, "lfo1Shape", 0.0f);
        float mn = 1.0f, mx = -1.0f;
        MidiRun r (p);
        p.setSlotPolarity (slot, 2);
        for (int i = 0; i < 400; ++i) { r.block(); mn = std::min (mn, p.modSmoothed[(size_t) slot].load()); }
        check (mn >= -1e-4f, "Unipolar: Modulation nie negativ");
        p.setSlotPolarity (slot, 1);
        for (int i = 0; i < 400; ++i) { r.block(); mn = std::min (mn, p.modSmoothed[(size_t) slot].load()); mx = std::max (mx, p.modSmoothed[(size_t) slot].load()); }
        check (mn < -0.05f && mx > 0.05f, "Bipolar: Modulation in beide Richtungen");
        p.toggleParamPolarity ("progSpread");
        check (! p.slotIsBipolar (slot), "Shift+Alt-Umschalten: bipolar -> unipolar");
    }
    {   // Phase 6: Akkord-Ebene – aus = unverändert; an = alle Grundnoten zur selben Zeit, nur zusätzliche Töne
        struct Ev { int64_t t; int n; bool operator< (const Ev& o) const { return t < o.t || (t == o.t && n < o.n); } };
        auto runLayer = [&] (int muster, int helixMode, const char* pre, bool on, std::multiset<Ev>& evs, bool& clean, psy::Key& key)
        {
            FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (p);
            setFloat (p, "hostSync", 0.0f); setFloat (p, "freeBpm", 140.0f);
            p.setParamIndex ("module", 1); setFloat (p, "kosmosOn", 1.0f);
            p.setParamIndex ("arpMuster", muster);
            if (helixMode >= 0) p.setParamIndex ("helixMode", helixMode);
            setFloat (p, (juce::String (pre) + "On").toRawUTF8(), on ? 1.0f : 0.0f);
            key = p.currentKey();
            int64_t clock = 0;
            std::set<int> snd;
            for (int b = 0; b < 500; ++b)
            {
                juce::AudioBuffer<float> buf (2, 512);
                juce::MidiBuffer midi;
                if (b == 0) midi.addEvent (juce::MidiMessage::noteOn (1, 66, (juce::uint8) 100), 0);
                if (b == 440) midi.addEvent (juce::MidiMessage::noteOff (1, 66), 0);
                p.processBlock (buf, midi);
                for (const auto meta : midi)
                {
                    const auto m = meta.getMessage();
                    if (m.isNoteOn()) { evs.insert ({ clock + meta.samplePosition, m.getNoteNumber() }); snd.insert (m.getNoteNumber()); }
                    else if (m.isNoteOff()) snd.erase (m.getNoteNumber());
                }
                clock += 512;
            }
            clean = snd.empty();
        };
        struct T { const char* name; int muster; int hm; const char* pre; };
        const T targets[] = { { "Stern", 1, -1, "clSt" }, { "Torus", 2, -1, "clTo" }, { "Geometrie", 8, -1, "clGe" }, { "Helix", 3, psy::helix::Pitch, "clHe" }, { "Stern-Reise", 6, -1, "clRe" } };
        for (const auto& t : targets)
        {
            std::multiset<Ev> a, b; bool ca = true, cb = true; psy::Key key;
            runLayer (t.muster, t.hm, t.pre, false, a, ca, key);
            runLayer (t.muster, t.hm, t.pre, true, b, cb, key);
            bool subset = true;
            auto bb = b;
            for (const auto& e : a) { auto it = bb.find (e); if (it == bb.end()) { subset = false; break; } bb.erase (it); }
            // Skalentöne der Grundnoten bekommen Skalentöne dazu: Anteil in der Skala darf nicht sinken
            auto share = [&key] (const std::multiset<Ev>& v) { int in = 0; for (auto& e : v) in += key.isInScale (e.n) ? 1 : 0; return v.empty() ? 1.0 : (double) in / (double) v.size(); };
            const bool inScale = share (bb) >= share (a) - 0.05;
            const std::string n (t.name);
            check (! a.empty() && subset, ("Akkord-Ebene " + n + ": alle Grundnoten zur selben Zeit erhalten").c_str());
            check (! bb.empty() && inScale, ("Akkord-Ebene " + n + ": zusaetzliche Toene in der Skala").c_str());
            check (ca && cb, ("Akkord-Ebene " + n + ": keine haengenden Noten").c_str());
        }
    }
    {   // Phase 4: Orgelpunkt und rhythmische Variation in der echten Ausgabe
        auto chordRun = [&] (int pedal, float rv, int& lowCount, int& ons, bool& clean)
        {
            FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (p);
            setFloat (p, "hostSync", 0.0f); setFloat (p, "freeBpm", 140.0f);
            p.setParamIndex ("module", FractalKeysProcessor::ModChords); setFloat (p, "progOn", 1.0f);
            std::vector<psy::Chord> pr { { 6, true }, { 7, false }, { 2, false }, { 1, false } };
            p.setProgression (pr);
            p.setParamIndex ("progPedal", pedal); setFloat (p, "progRhyVar", rv); setFloat (p, "progRhythm", 1.0f);
            MidiRun r (p);
            r.block ({ on (66) }); r.run (400);
            const int lowest = r.onNotes.empty() ? 0 : *std::min_element (r.onNotes.begin(), r.onNotes.end());
            lowCount = 0;
            for (int n : r.onNotes) if (n == lowest && psy::posMod (n - p.currentKey().degreeToNote (0), 12) == 0) ++lowCount;
            ons = r.ons;
            r.block ({ off (66) }); r.run (520);   // Orgelpunkt klingt bis zum Ende des Akkords aus (bis 2 Takte)
            clean = r.sounding.empty();
        };
        int lowRoot = 0, onsA = 0, lowOff = 0, onsB = 0, l3 = 0, onsV = 0, onsV0 = 0, l4 = 0; bool c1 = true, c2 = true, c3 = true, c4 = true;
        chordRun (psy::harmony::PedalRoot, 0.0f, lowRoot, onsA, c1);
        chordRun (psy::harmony::PedalOff, 0.0f, lowOff, onsB, c2);
        check (lowRoot >= 2 && onsA > onsB, "Orgelpunkt Grundton: tiefster Ton ist der Grundton, unter jedem Akkord");
        check (c1 && c2, "Orgelpunkt: keine haengenden Noten");
        chordRun (0, 0.0f, l3, onsV0, c3);
        chordRun (0, 0.9f, l4, onsV, c4);
        check (onsV != onsV0 && onsV > 0, "Rhythmische Variation veraendert den Rhythmus");
        check (c3 && c4, "Rhythmische Variation: keine haengenden Noten");
    }
    {   // Phase 1: Bass-Presets spielen normale Noten mit 100 % Velocity, Rolls behalten ihre Rampe
        int plain = -1, rolled = -1;
        const auto& bl = psy::bassPresets();
        for (int i = 0; i < (int) bl.size() && (plain < 0 || rolled < 0); ++i)
        {
            psy::Pattern pt;
            if (! psy::Pattern::deserialise (bl[(size_t) i].pattern, pt)) continue;
            bool roll = false;
            for (auto& st : pt.steps) if (st.on && std::abs (st.ratchet) > 1) roll = true;
            if (roll && rolled < 0) rolled = i;
            if (! roll && plain < 0) plain = i;
        }
        for (int which : { plain, rolled })
        {
            FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (p);
            setFloat (p, "hostSync", 0.0f); setFloat (p, "freeBpm", 140.0f);
            p.loadBassPreset (which);
            p.setParamIndex ("module", 0); p.setParamIndex ("mode", 2);
            MidiRun r (p);
            r.block ({ on (48) }); r.run (300);
            int full = 0, less = 0;
            for (int v : r.onVels) (v == 127 ? full : less)++;
            if (which == plain) check (r.ons > 0 && less == 0, "Bass: Preset ohne Rolls - alle Noten mit 100 % Velocity");
            else check (full > 0 && less > 0, "Bass: Preset mit Rolls - normale Noten 100 %, Roll-Rampe bleibt");
        }
        {   // Lead bleibt unverändert (nicht alles auf 127)
            FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (p);
            setFloat (p, "hostSync", 0.0f); setFloat (p, "freeBpm", 140.0f);
            p.setParamIndex ("module", 0); p.setParamIndex ("mode", 2); p.setParamIndex ("cat", 0);
            MidiRun r (p);
            r.block ({ on (60) }); r.run (300);
            bool anyLess = false;
            for (int v : r.onVels) if (v < 127) anyLess = true;
            check (r.ons > 0 && anyLess, "Lead: Velocity unveraendert (nicht auf 100 % gesetzt)");
        }
    }
    {   // 11.12. abends: Akkorde starten sofort mit der Note (auch knapp vor dem Raster und mitten im Akkord), Pausen, 64 Akkorde
        auto firstOn = [&] (double noteBeat, int rhythm, std::vector<psy::Chord> prog, double& atBeat) -> int
        {
            FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (p);
            TestPlayHead ph; ph.bpm = 140.0; p.setPlayHead (&ph);
            p.setParamIndex ("module", FractalKeysProcessor::ModChords);
            p.setProgression (prog);
            p.setParamIndex ("progRhythm", rhythm);
            const double spb = 48000.0 * 60.0 / ph.bpm;
            const int64_t s0 = (int64_t) std::llround (noteBeat * spb);
            int ons = 0; atBeat = -1.0;
            for (int b = 0; b < 300; ++b)
            {
                juce::AudioBuffer<float> buf (2, 512);
                juce::MidiBuffer midi;
                if (s0 >= ph.samples && s0 < ph.samples + 512) midi.addEvent (juce::MidiMessage::noteOn (1, 57, (juce::uint8) 100), (int) (s0 - ph.samples));
                p.processBlock (buf, midi);
                for (const auto meta : midi)
                    if (meta.getMessage().isNoteOn() && meta.getMessage().getNoteNumber() != 57)
                    {
                        if (atBeat < 0.0) atBeat = (double) (ph.samples + meta.samplePosition) / spb;
                        ++ons;
                    }
                ph.samples += 512;
            }
            p.setPlayHead (nullptr);
            return ons;
        };
        double at = 0.0;
        firstOn (4.0 - 20.0 / (48000.0 * 60.0 / 140.0), psy::harmony::Pad, { { 9, true, 0, 0, 2, true }, { 5, false, 0, 0, 2, true } }, at);
        check (at >= 0.0 && at < 4.05, "Akkorde: Note 20 Samples vor dem Takt -> Akkord sofort (nicht erst im naechsten Takt)");
        firstOn (5.5, psy::harmony::Pad, { { 9, true, 0, 0, 4, true }, { 5, false, 0, 0, 4, true } }, at);
        std::printf ("      Start 5.5: erster Akkordton bei Beat %.3f\n", at);
        check (at >= 0.0 && at < 5.6, "Akkorde: Start mitten im Akkord (Flaeche) -> klingt sofort");
        firstOn (6.1, psy::harmony::PsyStabs, { { 9, true, 0, 0, 2, true } }, at);
        check (at >= 0.0 && at < 6.8, "Akkorde: Start mitten im Takt (Stabs) -> naechster Stab, kein Warten auf den Takt");
        // Pause: im Clip keine Noten waehrend der Pause
        {
            FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (p);
            p.setParamIndex ("module", FractalKeysProcessor::ModChords);
            psy::Chord a { 9, true, 0, 0, 2, true }, r = a, f { 5, false, 0, 0, 2, true };
            r.rest = true;
            p.setProgression ({ a, r, f });
            check (p.getProgression().size() == 3 && p.getProgression()[1].rest, "Pause: wird gespeichert (Folge mit Pause)");
            const auto back = FractalKeysProcessor::progressionFromString (FractalKeysProcessor::progressionToString (p.getProgression()));
            check (back.size() == 3 && back[1].rest && ! back[0].rest, "Pause: Projekt speichern/laden behaelt die Pause");
            const auto file = p.writeMidiFile();
            juce::FileInputStream in (file); juce::MidiFile mf; mf.readFrom (in); mf.convertTimestampTicksToSeconds();
            int inRest = 0, total = 0;
            const double tpq = 960.0;
            juce::FileInputStream in2 (file); juce::MidiFile mt; mt.readFrom (in2);
            for (int t = 0; t < mt.getNumTracks(); ++t)
                for (auto* e : *mt.getTrack (t))
                    if (e->message.isNoteOn())
                    {
                        ++total;
                        const double beat = e->message.getTimeStamp() / tpq;
                        if (std::fmod (beat, 12.0) >= 4.0 - 1e-6 && std::fmod (beat, 12.0) < 8.0 - 1e-6) ++inRest;
                    }
            check (total > 0 && inRest == 0, "Pause: im MIDI-Clip ist der Pausen-Takt still");
        }
        {
            FractalKeysProcessor p; fresh (p);
            std::vector<psy::Chord> many;
            for (int i = 0; i < 40; ++i) many.push_back ({ (i * 5) % 12, (i % 2) == 0 });
            p.setProgression (many);
            check (p.getProgression().size() == 40, "Folge: mehr als 16 Akkorde moeglich (40 gespeichert)");
        }
        {
            const auto hs = psy::harmony::hits (psy::harmony::RCallStab, 4.0, 3, 1u);
            check (hs.size() == 1 && hs[0].start == 0.0, "Frage & Antwort: genau ein Stab am Akkord-Anfang");
        }
        {
            const auto& all = psy::library::factoryPresets();
            int emptyGenres = 0;
            for (auto* g : psy::library::chordGenres())
            {
                bool any = false;
                for (auto& pr : all) any = any || (pr.genre == g && pr.kind != psy::library::KMelody);
                if (! any) ++emptyGenres;
            }
            check (all.size() >= 100 && emptyGenres == 0, "Bibliothek: ueber 100 Werks-Eintraege, kein leeres Akkord-Genre");
        }
    }
    fails += runJamTests();
    {   // 11.12.: Standard „Velocity fest 100“ – Bassline und Akkorde im MIDI-Clip alle mit Velocity 100
        for (int what = 0; what < 2; ++what)
        {
            FractalKeysProcessor vp;   // vel100 bleibt an (Standard)
            if (what == 0) { vp.setParamIndex ("module", 0); vp.setParamIndex ("mode", 2); vp.setParamIndex ("cat", 1); vp.regeneratePreview(); vp.commitPreview(); }
            else { vp.setParamIndex ("module", FractalKeysProcessor::ModChords); vp.setProgression ({ { 9, true }, { 5, false } }); vp.setParamIndex ("progRhythm", psy::harmony::TranceGate); }
            const auto f = vp.writeMidiFile();
            juce::FileInputStream in (f); juce::MidiFile mf; mf.readFrom (in);
            int ons = 0, not100 = 0;
            for (int t = 0; t < mf.getNumTracks(); ++t)
                for (auto* e : *mf.getTrack (t))
                    if (e->message.isNoteOn()) { ++ons; if (e->message.getVelocity() != 100) ++not100; }
            check (ons > 0 && not100 == 0, what == 0 ? "Velocity fest 100: Bassline-Clip alle Noten Velocity 100" : "Velocity fest 100: Akkord-Clip (Trance-Gate) alle Noten Velocity 100");
        }
    }
    std::printf ("MIDI-Tests: %s (%d Fehler)\n", fails == 0 ? "alle bestanden" : "FEHLER", fails);
    {   // Phase 7b: Velocity pro ARP-Step. Ohne eigene Werte = Anschlag der Taste (wie bisher), mit Werten = eigene Velocity
        auto runArp = [&] (bool own)
        {
            FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (p);
            setFloat (p, "hostSync", 0.0f); setFloat (p, "freeBpm", 140.0f);
            p.setParamIndex ("module", FractalKeysProcessor::ModGenerator); p.setParamIndex ("mode", 0);
            setFloat (p, "arpOn", 1.0f); setFloat (p, "arpStepsOn", 1.0f); setFloat (p, "arpSteps", 4.0f);
            for (int i = 0; i < 4; ++i) { setFloat (p, ("arpS" + juce::String (i) + "A").toRawUTF8(), 0.0f); setFloat (p, ("arpS" + juce::String (i) + "C").toRawUTF8(), 1.0f); }
            if (own) { setFloat (p, "arpS0V", 1.0f); setFloat (p, "arpS2V", 0.3f); }
            MidiRun r (p);
            r.block ({ on (60) }); r.run (200);
            const auto vels = r.onVels;
            r.block ({ off (60) }); r.run (40);
            check (r.sounding.empty(), own ? "ARP-Velocity: Note-Off sauber (eigene Werte)" : "ARP-Velocity: Note-Off sauber (Standard)");
            return vels;
        };
        const auto a = runArp (false);
        bool allKey = ! a.empty();
        for (int v : a) if (v != a.front()) allKey = false;
        check (allKey, "ARP-Velocity: ohne eigene Werte alle Noten mit gleicher Velocity wie bisher");
        const auto b = runArp (true);
        int full = 0, soft = 0, same = 0;
        for (int v : b) { if (v == 127) ++full; else if (std::abs (v - 38) <= 1) ++soft; else if (! a.empty() && v == a.front()) ++same; }
        check (full > 0 && soft > 0 && same > 0 && full + soft + same == (int) b.size(), "ARP-Velocity: Step 1 = 127, Step 3 = 38, uebrige wie bisher");
    }
    {   // Phase 11: Dichte global (1 = wie bisher) und reproduzierbarer ARP-Zufall
        auto runGen = [&] (float dens)
        {
            FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (p);
            setFloat (p, "hostSync", 0.0f); setFloat (p, "freeBpm", 140.0f);
            p.setParamIndex ("module", 0); p.setParamIndex ("mode", 2); p.setParamIndex ("cat", 0);
            setFloat (p, "densAll", dens);
            MidiRun r (p);
            r.block ({ on (60) }); r.run (300);
            const int n = r.ons;
            r.block ({ off (60) }); r.run (60);
            check (r.sounding.empty(), "Dichte global: keine haengenden Noten");
            return n;
        };
        const int full = runGen (1.0f), half = runGen (0.5f), none = runGen (0.0f);
        check (full > 10 && half < full && half > full / 5 && none == 0, "Dichte global: 100 % = alles, 50 % = weniger, 0 % = still");
        auto runArp = [&]
        {
            FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (p);
            setFloat (p, "hostSync", 0.0f); setFloat (p, "freeBpm", 140.0f);
            p.setParamIndex ("module", FractalKeysProcessor::ModGenerator); p.setParamIndex ("mode", 0);
            setFloat (p, "arpOn", 1.0f); setFloat (p, "arpStepsOn", 1.0f); setFloat (p, "arpSteps", 8.0f); setFloat (p, "arpStable", 1.0f);
            for (int i = 0; i < 8; ++i)
            {
                setFloat (p, ("arpS" + juce::String (i) + "A").toRawUTF8(), (float) (i % 2 == 0 ? (int) psy::ArpAction::Random : 0));
                setFloat (p, ("arpS" + juce::String (i) + "C").toRawUTF8(), 0.5f);
            }
            MidiRun r (p);
            r.block ({ on (60) }); r.run (300);
            const auto first = r.onNotes;
            r.block ({ off (60) }); r.run (60); r.reset();
            r.block ({ on (60) }); r.run (300);   // zweiter Anschlag: Arp startet wieder bei Beat 0
            return std::make_pair (first, r.onNotes);
        };
        const auto ab = runArp();
        check (! ab.first.empty() && ab.first == ab.second, "ARP-Zufall: zweiter Anschlag spielt dieselbe Folge (reproduzierbar)");
    }
    {   // Phase 13: Skalierungsquelle. Aus = wie bisher; LFO 2 aus = Verbindung stumm; LFO 2 an = Stärke folgt LFO 2
        FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (p);
        const int slot = p.assignLfoToParam (0, "progSpread");
        setFloat (p, "lfo1Shape", 0.0f);
        MidiRun r (p);
        float mx = 0.0f;
        for (int i = 0; i < 400; ++i) { r.block(); mx = std::max (mx, std::abs (p.slotValUi[(size_t) slot].load())); }
        check (mx > 0.05f, "Skalierung aus: Modulation wie bisher");
        setFloat (p, ("m" + juce::String (slot + 1) + "Scl").toRawUTF8(), 2.0f);   // x LFO 2
        setFloat (p, "lfo2On", 0.0f);
        float mx2 = 0.0f;
        for (int i = 0; i < 400; ++i) { r.block(); mx2 = std::max (mx2, std::abs (p.slotValUi[(size_t) slot].load())); }
        check (mx2 < 1e-4f, "Skalierung mit ausgeschaltetem LFO 2: Verbindung stumm");
        setFloat (p, "lfo2On", 1.0f);
        float mx3 = 0.0f;
        for (int i = 0; i < 400; ++i) { r.block(); mx3 = std::max (mx3, std::abs (p.slotValUi[(size_t) slot].load())); }
        check (mx3 > 1e-3f && mx3 <= mx + 1e-4f, "Skalierung mit LFO 2: Staerke folgt LFO 2, nie groesser als ohne");
        p.removeSlot (slot);
        check (p.param (("m" + juce::String (slot + 1) + "Scl").toRawUTF8()) == 0, "Verbindung entfernen setzt die Skalierung zurueck");
    }
    {   // INIT: Bereich auf Startwerte, an/aus bleibt, Rückgängig stellt alles wieder her
        FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (p);
        setFloat (p, "arpOn", 1.0f); setFloat (p, "arpSteps", 12.0f); setFloat (p, "arpS3C", 0.3f); setFloat (p, "arpS2V", 0.7f);
        setFloat (p, "genDensity", 0.2f);
        p.initArea (FractalKeysProcessor::InitArp);
        check (p.param ("arpSteps") == 8 && std::abs (p.value ("arpS3C") - 1.0f) < 1e-3f && p.value ("arpS2V") < 1e-3f, "INIT ARP: Steps, Chance und Velocity auf Startwerte");
        check (p.flag ("arpOn") && std::abs (p.value ("genDensity") - 0.2f) < 0.011f, "INIT ARP: ARP bleibt an, andere Bereiche unveraendert");
        p.undoInit();
        check (p.param ("arpSteps") == 12 && std::abs (p.value ("arpS3C") - 0.3f) < 0.011f && std::abs (p.value ("arpS2V") - 0.7f) < 0.011f, "INIT ARP: Rueckgaengig stellt alles wieder her");
        const int slot = p.assignLfoToParam (0, "progSpread");
        p.initArea (FractalKeysProcessor::InitMatrix);
        check (p.param (("m" + juce::String (slot + 1) + "Src").toRawUTF8()) == 0, "INIT Matrix: Verbindungen entfernt");
        p.undoInit();
        check (p.param (("m" + juce::String (slot + 1) + "Src").toRawUTF8()) == 1, "INIT Matrix: Rueckgaengig stellt Verbindung wieder her");
        setFloat (p, "clReOn", 1.0f); setFloat (p, "mzChaos", 0.8f);
        p.initArea (FractalKeysProcessor::InitKosmos);
        check (! p.flag ("clReOn") && std::abs (p.value ("mzChaos") - 0.15f) < 0.011f, "INIT Kosmos: Akkord-Ebene und Regler auf Startwerte");
    }
    {   // Gezeichnete Note bei laufendem Song (DAW-Wiedergabe statt Keyboard): das Plugin muss genauso erzeugen
        struct M { const char* name; int module; int mode; bool arp; int cat; int muster; };
        const M ms[] = { { "Generator Lead", 0, 2, false, 0, -1 }, { "Generator Bassline", 0, 2, false, 1, -1 }, { "ARP", 0, 0, true, 0, -1 },
                         { "Kosmos Stern", 1, 0, false, 0, 1 }, { "Kosmos Stern-Reise", 1, 0, false, 0, 6 } };
        for (const auto& m : ms)
            for (int startBlock : { 0, 37 })   // Note am Songanfang und mitten im laufenden Song
            {
                FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (p);
                TestPlayHead ph; p.setPlayHead (&ph);
                p.setParamIndex ("module", m.module); p.setParamIndex ("mode", m.mode);
                if (m.cat >= 0) p.setParamIndex ("cat", m.cat);
                setFloat (p, "arpOn", m.arp ? 1.0f : 0.0f);
                if (m.muster >= 0) { setFloat (p, "kosmosOn", 1.0f); p.setParamIndex ("arpMuster", m.muster); }
                MidiRun r (p);
                for (int b = 0; b < startBlock; ++b) { r.block(); ph.samples += 512; }
                r.reset();
                r.block ({ on (54) }); ph.samples += 512;
                for (int b = 0; b < 300; ++b) { r.block(); ph.samples += 512; }
                std::set<int> distinct (r.onNotes.begin(), r.onNotes.end());
                const std::string n = std::string ("DAW-Wiedergabe ") + m.name + (startBlock == 0 ? " (Songanfang)" : " (mitten im Song)");
                check (r.ons >= 4 && ! (distinct.size() == 1 && *distinct.begin() == 54 && r.ons == 1), (n + ": Plugin erzeugt Noten aus der gezeichneten Note").c_str());
                r.block ({ off (54) }); ph.samples += 512;
                for (int b = 0; b < 60; ++b) { r.block(); ph.samples += 512; }
                ph.playing = false; r.run (4);
                check (r.sounding.empty(), (n + ": keine haengenden Noten").c_str());
                p.setPlayHead (nullptr);
            }
    }
    {   // Lead-Velocity: Velocity-Zufall und Akzente müssen hörbar wirken (vorher wurde jeder Unterschied auf Min..Max gedehnt)
        auto spread = [&] (float velRand, float accent)
        {
            FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (p);
            setFloat (p, "hostSync", 0.0f); setFloat (p, "freeBpm", 140.0f);
            p.setParamIndex ("module", 0); p.setParamIndex ("mode", 2); p.setParamIndex ("cat", 0);
            setFloat (p, "genVelRand", velRand); setFloat (p, "genAccent", accent);
            p.regeneratePreview();
            MidiRun r (p);
            r.block ({ on (60) }); r.run (300);
            int lo = 127, hi = 0;
            for (int v : r.onVels) { lo = std::min (lo, v); hi = std::max (hi, v); }
            return std::make_pair (lo, hi);
        };
        const auto flat = spread (0.0f, 0.0f), wild = spread (1.0f, 1.0f);
        check (flat.second - flat.first <= 4 && flat.second >= 120, "Lead-Velocity: ohne Zufall und Akzente alle Noten gleich laut (Max)");
        check (wild.second - wild.first >= 20, "Lead-Velocity: mit Zufall und Akzenten deutliche Unterschiede");
    }
    {   // Timing bei laufendem Song: jede Note liegt sample-genau auf ihrem 1/16-Schritt (Generator, ARP, Kosmos)
        struct M { const char* name; int module; int mode; bool arp; int muster; };
        const M ms[] = { { "Generator", 0, 2, false, -1 }, { "ARP", 0, 0, true, -1 }, { "Kosmos Stern", 1, 0, false, 1 } };
        for (const auto& m : ms)
        {
            FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (p);
            TestPlayHead ph; ph.bpm = 147.0; p.setPlayHead (&ph);   // krummes Tempo: Schritte fallen nicht auf Blockgrenzen
            p.setParamIndex ("module", m.module); p.setParamIndex ("mode", m.mode); p.setParamIndex ("cat", 0);
            setFloat (p, "arpOn", m.arp ? 1.0f : 0.0f);
            if (m.muster >= 0) { setFloat (p, "kosmosOn", 1.0f); p.setParamIndex ("arpMuster", m.muster); }
            const double spb = 48000.0 * 60.0 / ph.bpm, step = 0.25 * spb;
            int notes = 0; double worst = 0.0;
            const int64_t s0 = (int64_t) std::llround (2.0 * spb);   // gezeichnete Note auf Schlag 3 (wie im Raster der DAW)
            const int b0 = (int) (s0 / 512), o0 = (int) (s0 % 512);
            for (int b = 0; b < 400; ++b)
            {
                juce::AudioBuffer<float> buf (2, 512);
                juce::MidiBuffer midi;
                if (b == b0) midi.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), o0);
                p.processBlock (buf, midi);
                for (const auto meta : midi)
                    if (meta.getMessage().isNoteOn())
                    {
                        const double at = (double) (ph.samples + meta.samplePosition);
                        worst = std::max (worst, std::abs (at - std::round (at / step) * step));
                        ++notes;
                    }
                ph.samples += 512;
            }
            p.setPlayHead (nullptr);
            check (notes >= 8 && worst <= 1.0, (std::string ("Timing ") + m.name + ": alle Noten sample-genau auf dem 1/16-Raster").c_str());
            std::printf ("      (%d Noten, groesste Abweichung %.2f Samples)\n", notes, worst);
        }
    }
    {   // Beziehungs-Engine Stufe 1 (Bassline): Kick-Regel, Lead-Partner, Bass folgt Akkorden, Energieverlauf
        struct Hit { int64_t at; int ch, note; };
        auto runBass = [&] (std::function<void (FractalKeysProcessor&)> setup, int blocks = 600)
        {
            FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (p);
            TestPlayHead ph; p.setPlayHead (&ph);
            p.setParamIndex ("module", 0); p.setParamIndex ("mode", 2); p.setParamIndex ("cat", 1);
            setup (p);
            p.regeneratePreview();
            std::vector<Hit> hits; std::set<std::pair<int,int>> snd;
            for (int b = 0; b < blocks; ++b)
            {
                juce::AudioBuffer<float> buf (2, 512);
                juce::MidiBuffer midi;
                if (b == 0) midi.addEvent (juce::MidiMessage::noteOn (1, 42, (juce::uint8) 100), 0);
                if (b == blocks - 40) midi.addEvent (juce::MidiMessage::noteOff (1, 42), 0);
                if (b == blocks - 20) ph.playing = false;
                p.processBlock (buf, midi);
                for (const auto meta : midi)
                {
                    const auto m = meta.getMessage();
                    if (m.isNoteOn()) { hits.push_back ({ ph.samples + meta.samplePosition, m.getChannel(), m.getNoteNumber() }); snd.insert ({ m.getChannel(), m.getNoteNumber() }); }
                    else if (m.isNoteOff()) snd.erase ({ m.getChannel(), m.getNoteNumber() });
                }
                ph.samples += 512;
            }
            p.setPlayHead (nullptr);
            return std::make_pair (hits, snd.empty());
        };
        const double spb = 48000.0 * 60.0 / 140.0;
        auto onKick = [&] (int64_t at) { const double beat = (double) at / spb; return std::abs (beat - std::round (beat)) < 1.0 / 32.0; };
        const auto base = runBass ([] (FractalKeysProcessor&) {});
        const auto avoid = runBass ([] (FractalKeysProcessor& p) { p.setParamIndex ("relKick", 1); });
        const auto only = runBass ([] (FractalKeysProcessor& p) { p.setParamIndex ("relKick", 2); });
        bool avoidOk = ! avoid.first.empty(), onlyOk = only.first.size() < base.first.size();   // Rolling-Bass hat auf der Kick oft gar keine Note
        for (auto& h : avoid.first) if (onKick (h.at)) avoidOk = false;
        for (auto& h : only.first) if (! onKick (h.at)) onlyOk = false;
        check (avoidOk && avoid.second, "Zusammenspiel: Bass nie auf der Kick");
        check (onlyOk && only.second, "Zusammenspiel: Bass nur auf der Kick");
        const auto duo = runBass ([] (FractalKeysProcessor& p) { setFloat (p, "relDuo", 1.0f); p.setParamIndex ("relDuoMode", 0); });
        int ch1 = 0, ch2 = 0; bool together = false;
        std::set<int64_t> bassTimes;
        for (auto& h : duo.first) if (h.ch == 1) { ++ch1; bassTimes.insert (h.at); }
        for (auto& h : duo.first) if (h.ch == 2) { ++ch2; if (bassTimes.count (h.at)) together = true; }
        check (ch1 > 0 && ch2 > 0 && ! together && duo.second, "Zusammenspiel: Lead-Partner auf Kanal 2 spielt nur in die Luecken, Note-Offs sauber");
        check ((int) base.first.size() == ch1, "Zusammenspiel: Bassline mit Lead-Partner unveraendert");
        const auto follow = runBass ([] (FractalKeysProcessor& p) { setFloat (p, "relChord", 1.0f); p.setProgression ({ { 7, false } }); });
        std::map<int, int> pcBase, pcFollow;
        for (auto& h : base.first) ++pcBase[h.note % 12];
        for (auto& h : follow.first) ++pcFollow[h.note % 12];
        auto top = [] (const std::map<int, int>& m) { int best = -1, n = -1; for (auto& [k, v] : m) if (v > n) { n = v; best = k; } return best; };
        check (top (pcBase) == 6 && top (pcFollow) == 7 && base.first.size() == follow.first.size(), "Zusammenspiel: Bass folgt der Akkordfolge (F# -> G), Rhythmus gleich");
        const auto energy = runBass ([] (FractalKeysProcessor& p) { p.setParamIndex ("relEnergy", 4); p.setParamIndex ("relEnergyBars", 0); setFloat (p, "relEnergyAmt", 1.0f); }, 1600);
        const auto energyOff = runBass ([] (FractalKeysProcessor&) {}, 1600);
        check (energy.first.size() < energyOff.first.size() && energy.second, "Zusammenspiel: Energieverlauf (Breakdown) duennt aus, keine haengenden Noten");
    }
    {   // Bass-Würfel mit Stil Rolling: immer K-B-B-B, keine langen Noten (20x würfeln, auch „frei kombinieren“)
        FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (p);
        p.setParamIndex ("module", 0); p.setParamIndex ("mode", 2); p.setParamIndex ("cat", 1);
        p.setParamIndex ("genRoll", 0); p.setParamIndex ("patRate", 3);
        bool ok = true;
        for (int k = 0; k < 20; ++k)
        {
            setFloat (p, "bassDiceFree", k >= 10 ? 1.0f : 0.0f);
            p.dice();
            const auto pt = p.getPattern();
            for (int i = 0; i < pt.length(); ++i)
            {
                const auto& st = pt.steps[(size_t) i];
                if (i % 4 == 0 ? st.on : (! st.on || (! st.legato && st.gate > 1.0f + 1e-4f))) ok = false;
            }
        }
        check (ok, "Bass-Wuerfel Rolling: immer Kick-Bass-Bass-Bass, keine langen Noten");
    }
    {   // Schnelle Melodie: Notenanzahl 100 % = jeder Sechzehntel belegt, 50 % = die Hälfte, Auto = wie bisher
        auto count = [&] (float amt)
        {
            FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (p);
            p.setParamIndex ("module", 0); p.setParamIndex ("mode", 2); p.setParamIndex ("cat", 2);
            setFloat (p, "genNoteAmt", amt);
            p.regeneratePreview();
            const auto pt = p.getPattern();
            int c = 0; for (auto& st : pt.steps) c += st.on ? 1 : 0;
            return std::make_pair (c, pt.length());
        };
        const auto full = count (1.0f), half = count (0.5f);
        check (full.first == full.second && std::abs (half.first - half.second / 2) <= 1, "Schnelle Melodie: Notenanzahl 100 % = alle Sechzehntel, 50 % = die Haelfte");
    }
    {   // Hitech-Glitch (Vorlage Hitech_16): Bass-Beats in 64stel, Rampe 15 -> 106, Triller mit oberem Nachbarton, keine haengenden Noten
        FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (p);
        setFloat (p, "hostSync", 0.0f); setFloat (p, "freeBpm", 145.0f);
        p.setParamIndex ("module", 0); p.setParamIndex ("mode", 2); p.setParamIndex ("cat", 1);
        p.setParamIndex ("genRoll", 0); p.setParamIndex ("patRate", 3);
        p.regeneratePreview();
        const int before = [&] { int c = 0; for (auto& s : p.getPattern().steps) c += s.on; return c; }();
        p.glitch (false, {}, true);   // Hitech-Rampe auf die ganze Bassline (Strg/Cmd + GLITCH)
        MidiRun r (p);
        r.block ({ on (47) }); r.run (300);
        int lo = 127, hi = 0;
        for (int v : r.onVels) { lo = std::min (lo, v); hi = std::max (hi, v); }
        std::set<int> distinct (r.onNotes.begin(), r.onNotes.end());
        check (before > 0 && r.ons >= 60 && lo <= 20 && hi >= 100, "Hitech-Glitch: 64stel-Rolls mit Velocity-Rampe");
        r.block ({ off (47) }); r.run (60);
        check (r.sounding.empty(), "Hitech-Glitch: keine haengenden Noten");
    }
    {   // 9.12.: Bass-Fill (neue Logik) – nur die letzten Beats, Kick frei, Charaktere verschieden, Rest bitgleich
        FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (p);
        setFloat (p, "hostSync", 0.0f); setFloat (p, "freeBpm", 145.0f);
        p.setParamIndex ("module", 0); p.setParamIndex ("mode", 2); p.setParamIndex ("cat", 1);
        p.setParamIndex ("genRoll", 0); p.setParamIndex ("patRate", 3);
        p.setParamIndex ("genFill", 0); p.regeneratePreview();
        const auto none = p.getPattern();
        auto fillSig = [&] (int type, int beats)
        {
            p.setParamIndex ("genFill", type); setFloat (p, "genFillLen", (float) beats); p.regeneratePreview();
            return p.getPattern();
        };
        bool restSame = true, kickFree = true, changed = false;
        std::set<std::string> sigs;
        for (int type = 9; type <= 15; ++type)
            for (int beats = 1; beats <= 4; ++beats)
            {
                const auto q = fillSig (type, beats);
                const int len = q.length(), from = len - beats * 4;
                if (len != none.length()) { restSame = false; continue; }
                for (int i = 0; i < from; ++i)
                {
                    const auto &a = q.steps[(size_t) i], &b = none.steps[(size_t) i];
                    if (a.on != b.on || a.degree != b.degree || a.ratchet != b.ratchet || a.gate != b.gate) restSame = false;
                }
                for (int i = from; i < len; ++i)
                {
                    if (i % 4 == 0 && q.steps[(size_t) i].on && ! none.steps[(size_t) i].on) kickFree = false;
                    if (q.steps[(size_t) i].on != none.steps[(size_t) i].on || q.steps[(size_t) i].degree != none.steps[(size_t) i].degree) changed = true;
                }
                if (beats == 2) { std::string sg; for (int i = len - 8; i < len; ++i) sg += q.steps[(size_t) i].on ? std::to_string (q.steps[(size_t) i].degree) + "r" + std::to_string (q.steps[(size_t) i].ratchet) + " " : ". "; sigs.insert (sg); }
            }
        check (restSame, "Bass-Fill: nur der eingestellte Bereich am Ende aendert sich (1-4 Beats, alle Charaktere)");
        check (kickFree && changed, "Bass-Fill: Kick-Plaetze bleiben frei, im Fill-Bereich entsteht hoerbar etwas");
        check (sigs.size() >= 6, "Bass-Fill: Charaktere unterscheiden sich in der Ausgabe");
    }
    {   // 9.12.: Glide-Regler darf Velocity, Laenge, Position und Tonhoehe nicht veraendern (Pianoroll und MIDI-Ausgabe)
        FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (p);
        setFloat (p, "hostSync", 0.0f); setFloat (p, "freeBpm", 145.0f);
        p.setParamIndex ("module", 0); p.setParamIndex ("mode", 2); p.setParamIndex ("cat", 1);
        p.setParamIndex ("genRoll", 0); p.setParamIndex ("patRate", 3);
        p.regeneratePreview();
        const auto before = p.getPattern();
        auto play = [&] (FractalKeysProcessor& q) { MidiRun r (q); r.block ({ on (47) }); r.run (300); auto v = r.onVels; auto n = r.onNotes; r.block ({ off (47) }); r.run (60); return std::make_pair (v, n); };
        const auto ref = play (p);
        bool same = true;
        for (float gl : { 0.4f, 1.0f, 0.2f, 0.0f, 0.7f })
            for (float share : { 0.3f, 1.0f, 0.5f })
            {
                setFloat (p, "genGlide", gl); setFloat (p, "genLegato", share); p.applyGlideToCurrent();
                const auto now = p.getPattern();
                for (size_t i = 0; i < before.steps.size(); ++i)
                {
                    const auto &a = now.steps[i], &b = before.steps[i];
                    if (a.on != b.on || a.velocity != b.velocity || a.gate != b.gate || a.degree != b.degree || a.ratchet != b.ratchet) same = false;
                }
            }
        check (same, "Glide/Glide-Anteil aendern Velocity, Laenge, Position und Tonhoehe nicht (Pianoroll)");
        setFloat (p, "genGlide", 0.0f); p.applyGlideToCurrent();
        const auto after = play (p);
        check (after.first == ref.first && after.second == ref.second, "Glide-Regler: MIDI-Ausgabe (Velocity und Toene) nach mehreren Aenderungen identisch");
    }
    {   // 9.12.: Flache Bassline – der MIDI-Clip spielt genau die Pianoroll (Variationen im Clip Standard aus)
        FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (p);
        p.setParamIndex ("module", 0); p.setParamIndex ("mode", 2); p.setParamIndex ("cat", 1);
        p.setParamIndex ("expLoops", 2);   // 4x
        p.regeneratePreview(); p.commitPreview();
        auto pitchesPerLoop = [&p]
        {
            std::vector<std::vector<int>> loops (4);
            const auto f = p.writeMidiFile();
            juce::FileInputStream in (f);
            juce::MidiFile mf; mf.readFrom (in);
            std::vector<std::pair<double, int>> ev;
            for (int t = 0; t < mf.getNumTracks(); ++t)
                for (auto* e : *mf.getTrack (t))
                    if (e->message.isNoteOn()) ev.push_back ({ e->message.getTimeStamp(), e->message.getNoteNumber() });
            std::sort (ev.begin(), ev.end());
            if (ev.size() % 4 != 0) return loops;   // ungleich verteilt -> Prüfung schlägt fehl
            const size_t per = ev.size() / 4;
            for (size_t i = 0; i < ev.size(); ++i) loops[i / per].push_back (ev[i].second);
            return loops;
        };
        const auto a = pitchesPerLoop();
        bool same = ! a[0].empty();
        for (int l = 1; l < 4; ++l) same = same && a[(size_t) l] == a[0];
        check (same && p.clipVariantsForUi().empty(), "Flache Bassline: alle 4 Wiederholungen im Clip = Pianoroll (Variationen aus)");
        setFloat (p, "expEvolve", 1.0f);
        const auto vars = p.clipVariantsForUi();
        check (vars.size() == 3, "Variationen im Clip an: 3 Varianten fuer die Anzeige");
    }
    {   // ===== Home/Base (9.12.): Bassline tonhöhenstabil – Ausgabe = Pianoroll = MIDI-Export =====
        auto presetIndex = [] (const char* name) { const auto& v = psy::bassPresets(); for (size_t i = 0; i < v.size(); ++i) if (std::string (v[i].name) == name) return (int) i; return 0; };
        auto setupBass = [&] (FractalKeysProcessor& p, int preset, int root)
        {
            fresh (p);
            setFloat (p, "hostSync", 0.0f); setFloat (p, "freeBpm", 140.0f);
            p.setParamIndex ("module", 0); p.setParamIndex ("mode", 2);
            p.loadBassPreset (preset);
            p.setParamIndex ("root", root);
            p.setParamIndex ("expLoops", 0);
        };
        auto exportPitches = [] (FractalKeysProcessor& p)
        {
            std::vector<std::pair<double, int>> ev;
            const auto f = p.writeMidiFile();
            juce::FileInputStream in (f);
            juce::MidiFile mf; mf.readFrom (in);
            for (int t = 0; t < mf.getNumTracks(); ++t)
                for (auto* e : *mf.getTrack (t))
                    if (e->message.isNoteOn()) ev.push_back ({ e->message.getTimeStamp(), e->message.getNoteNumber() });
            std::sort (ev.begin(), ev.end());
            std::vector<int> out; for (auto& x : ev) out.push_back (x.second);
            return out;
        };
        const int flat = presetIndex ("Hi-Tech 1"), melodic = 3;
        bool defaultOn = false;
        { FractalKeysProcessor p; fresh (p); defaultOn = p.flag ("bassHome"); }
        check (defaultOn, "Home: neue Instanz hat \"Taste startet nur\" an");
        // Tasten C1, F#1 und eine Note ausserhalb der Skala; Grundton C und F#; flaches und melodisches Preset
        struct Case { int preset; int root; int key; const char* name; };
        const Case cases[] = { { flat, 0, 36, "Hi-Tech 1, Grundton C, Taste C1" },     { flat, 6, 42, "Hi-Tech 1, Grundton F#, Taste F#1" },
                               { flat, 6, 36, "Hi-Tech 1, Grundton F#, Taste C1 (nicht in der Skala)" },
                               { melodic, 0, 38, "melodisches Preset, Grundton C, Taste D1 (nicht in Phrygisch)" },
                               { melodic, 6, 42, "melodisches Preset, Grundton F#, Taste F#1" } };
        for (const auto& c : cases)
        {
            FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); setupBass (p, c.preset, c.root);
            const auto ex = exportPitches (p);
            MidiRun r (p);
            r.block ({ on (c.key) });
            const int need = (int) ex.size() * 3;
            for (int b = 0; b < 4000 && (int) r.onNotes.size() < need; ++b) r.block();
            bool same = ! ex.empty() && (int) r.onNotes.size() >= need;
            for (int i = 0; same && i < need; ++i) same = r.onNotes[(size_t) i] == ex[(size_t) i % ex.size()];
            check (same, (std::string ("Home: ") + c.name + " -> Ausgabe = Pianoroll = Export, 3 Durchlaeufe identisch").c_str());
            if (c.preset == flat && c.root == 0)
                check (! ex.empty() && ex.front() == 36 && r.onNotes.front() == 36, "Home: Hi-Tech 1 mit Grundton C spielt C1 (MIDI 36, DAW-Zaehlung C3 = 60)");
            if (c.preset == flat && c.root == 6)
                check (! ex.empty() && ex.front() == 42 && r.onNotes.front() == 42, "Home: Hi-Tech 1 mit Grundton F# spielt F#1 (MIDI 42), auch bei Taste C1");
            r.block ({ off (c.key) }); r.run (40);
            check (r.sounding.empty(), (std::string ("Home: ") + c.name + " -> keine haengenden Noten").c_str());
        }
        // DAW-Loop: 5 Takte ab Takt 89, 150 BPM (Loop-Ende faellt auf eine Blockgrenze), Clip-Note C1, 10 Neustarts
        // Neustart abwechselnd: Note-Off vor Note-On / Note-On vor Note-Off (ueberlappende Note) / beides im selben Block
        {
            FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); setupBass (p, melodic, 6);
            setFloat (p, "hostSync", 1.0f);
            setFloat (p, "rootFollow", 0.0f);   // 17.12.: dieser Test prüft „Taste transponiert nicht“ (Grundton = Clip-Note aus)
            TestPlayHead ph; ph.bpm = 150.0; p.setPlayHead (&ph);
            const int64_t spBeat = 19200, loopStart = 352 * spBeat, loopLen = 20 * spBeat;
            const auto ex = exportPitches (p);
            MidiRun r (p);
            std::vector<std::vector<int>> loops;
            for (int l = 0; l < 10; ++l)
            {
                ph.samples = loopStart;
                r.reset();
                const int kind = l % 3;
                if (l == 0)           { r.block ({ on (36) }); ph.samples += 512; }
                else if (kind == 0)   { r.block ({ off (36), on (36) }); ph.samples += 512; }
                else if (kind == 1)   { r.block ({ on (36) }); ph.samples += 512; r.block ({ off (36) }); ph.samples += 512; }   // Off der alten Note kommt zu spaet
                else                  { r.block ({ on (36), off (36) }); ph.samples += 512; }   // gleicher Zeitpunkt, falsche Reihenfolge
                while (ph.samples < loopStart + loopLen) { r.block(); ph.samples += 512; }
                loops.push_back (r.onNotes);
            }
            bool same = loops[0].size() >= ex.size() && loops[0].size() > 0;
            for (size_t l = 1; l < loops.size(); ++l) same = same && loops[l] == loops[0];
            bool matches = same;
            for (size_t i = 0; matches && i < ex.size(); ++i) matches = loops[0][i] == ex[i];
            check (same, "Home DAW-Loop: 10 Neustarts (Off/On, ueberlappend, gleicher Zeitpunkt) spielen jede Runde exakt dieselben Noten");
            check (matches, "Home DAW-Loop: jede Runde beginnt exakt mit der Pianoroll (Clip-Note C1 transponiert nicht)");
            r.block ({ off (36) }); ph.samples += 512; ph.playing = false; r.run (40);
            check (r.sounding.empty(), "Home DAW-Loop: keine haengenden Noten");
            p.setPlayHead (nullptr);
        }
        // 16.12.: LEAD im DAW-Loop (8 Takte, Cubase-Cycle), Neustart mit „Neustart bei Taste“ an und aus.
        // Die Clip-Note überlappt den Loop: Note-On der neuen Runde kommt vor dem Note-Off der alten -> darf nie stumm werden.
        for (int retrig = 0; retrig <= 1; ++retrig)
        {
            FractalKeysProcessor p; p.prepareToPlay (48000.0, 512); p.apvts.getRawParameterValue ("vel100")->store (0.0f);
            p.setParamIndex ("module", 0); p.setParamIndex ("mode", 2); p.setParamIndex ("cat", 0);
            setFloat (p, "patRetrig", (float) retrig);
            setFloat (p, "hostSync", 1.0f);
            p.dice();
            TestPlayHead ph; ph.bpm = 145.0; p.setPlayHead (&ph);
            const int64_t spBeat = (int64_t) std::lround (48000.0 * 60.0 / 145.0);
            const int64_t loopStart = 960 * spBeat, loopLen = 32 * spBeat;
            MidiRun r (p);
            std::vector<int> perLoop;
            for (int l = 0; l < 12; ++l)
            {
                ph.samples = loopStart;
                r.reset();
                const int kind = l % 4;
                if (l == 0)           { r.block ({ on (48) }); ph.samples += 512; }
                else if (kind == 0)   { r.block ({ off (48), on (48) }); ph.samples += 512; }
                else if (kind == 1)   { r.block ({ on (48) }); ph.samples += 512; r.block ({ off (48) }); ph.samples += 512; }   // altes Off zu spät
                else if (kind == 2)   { r.block ({ on (48), off (48) }); ph.samples += 512; }
                else                  { r.block ({ off (48), on (48) }); ph.samples += 512;                                     // Alle-Noten-aus zu spät
                                        r.block ({ juce::MidiMessage::allNotesOff (1) }); ph.samples += 512; }
                while (ph.samples < loopStart + loopLen) { r.block(); ph.samples += 512; }
                perLoop.push_back (r.ons);
            }
            bool alive = perLoop[0] > 8;
            for (int n : perLoop) alive = alive && n >= perLoop[0] - 2;
            check (alive, retrig ? "Lead DAW-Loop (Neustart bei Taste): 12 Runden, nie stumm, auch bei spaetem Note-Off / Alle-Noten-aus"
                                 : "Lead DAW-Loop (Song-Position): 12 Runden, nie stumm, auch bei spaetem Note-Off / Alle-Noten-aus");
            r.block ({ off (48) }); ph.samples += 512; ph.playing = false; r.block(); r.run (40);
            check (r.sounding.empty(), "Lead DAW-Loop: nach dem Loslassen keine haengenden Noten");
            p.setPlayHead (nullptr);
        }
        // 17.12.: Grundton = Clip-Note – G1 im Clip spielt das Pattern in G ab G1, C4 ab C4 (Lead und Bassline)
        for (int cat : { 0, 1 })
            for (int key : { 43, 36, 72, 55 })
            {
                auto pp = std::make_unique<FractalKeysProcessor>(); auto& p = *pp; p.prepareToPlay (48000.0, 512);   // Heap (MSVC-Stack)
                p.setParamIndex ("module", 0); p.setParamIndex ("mode", 2); p.setParamIndex ("cat", cat);
                p.setParamIndex ("root", 6);   // F#
                setFloat (p, "hostSync", 1.0f);
                if (cat == 1) setFloat (p, "bassHome", 1.0f);
                p.dice();
                TestPlayHead ph; ph.bpm = 145.0; ph.samples = 0; p.setPlayHead (&ph);
                MidiRun r (p);
                r.block ({ on (key) }); ph.samples += 512;
                for (int b = 0; b < 300 && r.onNotes.empty(); ++b) { r.block(); ph.samples += 512; }
                const auto pat = p.getPattern();
                int firstDeg = 0; for (auto& st : pat.steps) if (st.on) { firstDeg = st.degree; break; }
                const int rootAfter = p.currentKey().root;
                p.syncFollowRoot();
                const bool knob = p.param ("root") == key % 12 && p.followRoot.load() < 0;
                // erste Pattern-Note = Stufe firstDeg über der Clip-Note (Lead: Taste = Oktave; Bassline Home: Oktave 1 der Pianoroll)
                const int expect = (cat == 0 || key / 12 - 2 == 1) ? p.currentKey().degreeToNote ((key / 12) * p.currentKey().size() + firstDeg) : -1;
                const bool ok = rootAfter == key % 12 && knob && ! r.onNotes.empty() && (expect < 0 || r.onNotes.front() == expect);
                char msg[200];
                std::snprintf (msg, sizeof msg, "Grundton = Clip-Note: %s, Clip-Note %s -> Grundton %s, Regler nachgezogen, Pattern ab der Note",
                               cat == 0 ? "Lead" : "Bassline", juce::MidiMessage::getMidiNoteName (key, true, true, 3).toRawUTF8(),
                               juce::MidiMessage::getMidiNoteName (key, true, false, 3).toRawUTF8());
                check (ok, msg);
                r.block ({ off (key) }); ph.playing = false; r.block(); r.run (200);
                check (r.sounding.empty(), "Grundton = Clip-Note: keine haengenden Noten");
                p.setPlayHead (nullptr);
            }
        {
            // ohne laufende DAW (live am Keyboard) und mit Schalter aus: Grundton bleibt
            for (int variant = 0; variant < 2; ++variant)
            {
                auto pp = std::make_unique<FractalKeysProcessor>(); auto& p = *pp; p.prepareToPlay (48000.0, 512);
                p.setParamIndex ("module", 0); p.setParamIndex ("mode", 2); p.setParamIndex ("cat", 0); p.setParamIndex ("root", 6);
                p.dice();
                TestPlayHead ph; ph.playing = variant == 1; p.setPlayHead (&ph);
                if (variant == 1) setFloat (p, "rootFollow", 0.0f);
                MidiRun r (p);
                r.block(); r.block ({ on (43) }); r.run (50);
                p.syncFollowRoot();
                check (p.param ("root") == 6 && p.currentKey().root == 6, variant == 0 ? "Grundton = Clip-Note: live ohne DAW bleibt der Grundton (Taste transponiert wie bisher)"
                                                                                       : "Grundton = Clip-Note aus: Grundton bleibt");
                r.block ({ off (43) }); r.run (100);
                p.setPlayHead (nullptr);
            }
        }
        {   // 17.12.: GEOMETRIE -> Pattern: Länge, Noten, gesperrte Noten bleiben, Rückgängig, spielt in der DAW
            auto pp = std::make_unique<FractalKeysProcessor>(); auto& p = *pp; p.prepareToPlay (48000.0, 512);
            p.setParamIndex ("module", 0); p.setParamIndex ("mode", 2); p.setParamIndex ("cat", 0);
            p.dice();
            auto before = p.getPattern();
            int lockIdx = -1;
            for (int i = 0; i < before.length(); ++i) if (before.steps[(size_t) i].on && i % 16 == 2) { lockIdx = i; break; }
            if (lockIdx < 0) { before.steps[2].on = true; before.steps[2].degree = 3; before.steps[2].gate = 1.0f; lockIdx = 2; }
            before.steps[(size_t) lockIdx].locked = true;
            p.setPattern (before, true);
            p.setParamIndex ("orbCorners", 5); p.setParamIndex ("orbBars", 1);
            p.beginNoteEdit(); p.applyOrbit (false, false); p.endNoteEdit();
            const auto after = p.getPattern();
            const auto& L = after.steps[(size_t) lockIdx];
            const auto& B = before.steps[(size_t) lockIdx];
            check (after.length() == 32, "GEOMETRIE: 2 Takte = 32 Steps im Pattern");
            check (L.on && L.locked && L.degree == B.degree, "GEOMETRIE: gesperrte Note bleibt beim Übernehmen");
            int ons = 0; for (auto& st : after.steps) ons += st.on ? 1 : 0;
            check (ons >= 10, "GEOMETRIE: Fünfeck über 2 Takte = mindestens 10 Noten im Pattern");
            TestPlayHead ph; ph.bpm = 145.0; p.setPlayHead (&ph);
            setFloat (p, "patAuto", 1.0f);
            MidiRun r (p);
            for (int b = 0; b < 400; ++b) { r.block(); ph.samples += 512; }
            check (r.ons >= 10, "GEOMETRIE: Pattern spielt in der DAW");
            ph.playing = false; r.run (400);
            check (r.sounding.empty(), "GEOMETRIE: keine haengenden Noten");
            p.setPlayHead (nullptr);
        }
        {   // 18.12.: KREIS im LEAD -> Pattern: Noten auf den Ecken, gesperrte Note bleibt, Rückgängig, Ball-Fill, spielt in der DAW
            auto pp = std::make_unique<FractalKeysProcessor>(); auto& p = *pp; p.prepareToPlay (48000.0, 512);
            p.setParamIndex ("module", 0); p.setParamIndex ("mode", 2); p.setParamIndex ("cat", 0);
            p.dice();
            auto before = p.getPattern();
            before.steps[2] = psy::Step {}; before.steps[2].on = true; before.steps[2].degree = 3; before.steps[2].gate = 1.0f; before.steps[2].locked = true;
            p.setPattern (before, true);
            const auto withLock = p.getPattern().serialise();
            p.setParamIndex ("orbCorners", 5); p.setParamIndex ("orbRot", 0); p.setParamIndex ("orbCorners2", 0);
            p.beginNoteEdit(); p.applyCircle (false); p.endNoteEdit();
            const auto after = p.getPattern();
            check (after.length() == before.length(), "KREIS: Länge des Patterns bleibt");
            check (after.steps[2].on && after.steps[2].locked && after.steps[2].degree == 3, "KREIS: gesperrte Note bleibt");
            bool corners = true;
            for (int i = 0; i < after.length(); ++i)
            {
                const int q = i % 16;
                const bool want = q == 0 || q == 3 || q == 6 || q == 9 || q == 12;
                if (i == 2 || i == 3) continue;   // gesperrte Note und die Ecke direkt dahinter
                corners = corners && after.steps[(size_t) i].on == want;
            }
            check (corners, "KREIS: Fünfeck = Noten auf 0, 3, 6, 9, 12 in jedem Takt");
            p.historyBack();
            check (p.getPattern().serialise() == withLock, "KREIS: ein Rückgängig-Schritt holt das Pattern zurück");
            p.beginNoteEdit(); p.applyCircle (false); p.endNoteEdit();
            const auto circ = p.getPattern();
            p.leadBallFill();
            const auto ball = p.getPattern();
            const int len = ball.length();
            bool headSame = true;
            for (int i = 0; i < len - 8; ++i) headSame = headSame && ball.steps[(size_t) i].on == circ.steps[(size_t) i].on;
            check (headSame && ball.steps[(size_t) (len - 1)].on && ball.steps[(size_t) (len - 1)].ratchet == 2, "BALL-FILL: nur der letzte halbe Takt ändert sich, endet mit Roll");
            p.historyBack();
            check (p.getPattern().serialise() == circ.serialise(), "BALL-FILL: ein Rückgängig-Schritt");
            p.leadBallFill();
            TestPlayHead ph; ph.bpm = 145.0; p.setPlayHead (&ph);
            setFloat (p, "patAuto", 1.0f);
            MidiRun r (p);
            for (int b = 0; b < 400; ++b) { r.block(); ph.samples += 512; }
            check (r.ons >= 10, "KREIS + BALL-FILL: Pattern spielt in der DAW");
            ph.playing = false; r.run (400);
            check (r.sounding.empty(), "KREIS + BALL-FILL: keine haengenden Noten");
            p.setPlayHead (nullptr);
        }
        {   // 24.12.: XYZ-PAD – drei MIDI-CCs aus einer Bewegung, an die Song-Position gebunden
            struct CcRun
            {
                FractalKeysProcessor& p; TestPlayHead& ph;
                std::map<int, std::vector<int>> cc;   // CC-Nummer -> gesendete Werte in Reihenfolge
                std::vector<int> notes; std::set<int> channels;
                void run (int blocks)
                {
                    for (int b = 0; b < blocks; ++b)
                    {
                        juce::AudioBuffer<float> buf (2, 512); juce::MidiBuffer midi;
                        p.processBlock (buf, midi);
                        for (const auto meta : midi)
                        {
                            const auto m = meta.getMessage();
                            if (m.isController()) { cc[m.getControllerNumber()].push_back (m.getControllerValue()); channels.insert (m.getChannel()); }
                            else if (m.isNoteOn()) notes.push_back (m.getNoteNumber());
                        }
                        ph.samples += 512;
                    }
                }
                int lo (int n) { return cc[n].empty() ? -1 : *std::min_element (cc[n].begin(), cc[n].end()); }
                int hi (int n) { return cc[n].empty() ? -1 : *std::max_element (cc[n].begin(), cc[n].end()); }
            };
            auto make = [] (TestPlayHead& ph)
            {
                auto pp = std::make_unique<FractalKeysProcessor>(); pp->prepareToPlay (48000.0, 512);
                pp->setParamIndex ("module", 0); pp->setParamIndex ("mode", 2); pp->setParamIndex ("cat", 0);
                pp->dice();
                ph.bpm = 120.0; pp->setPlayHead (&ph);
                setFloat (*pp, "patAuto", 1.0f);
                setFloat (*pp, "xyzGlide", 0.0f); setFloat (*pp, "xyzSize", 1.0f); setFloat (*pp, "xyzShape", 0.0f);
                pp->setParamIndex ("xyzMode", psy::xyz::Kreis); pp->setParamIndex ("xyzRate", 2);   // 1 Takt = 2 s bei 120 BPM
                return pp;
            };
            std::vector<int> notesOff, notesOn;
            psy::Pattern samePattern;   // beide Läufe spielen dasselbe Pattern (dice() würfelt je Instanz neu)
            {   // aus: nichts wird gesendet
                TestPlayHead ph; auto pp = make (ph); CcRun r { *pp, ph, {}, {}, {} };
                samePattern = pp->getPattern();
                r.run (400);
                check (r.cc[20].empty() && r.cc[21].empty() && r.cc[22].empty(), "XYZ-PAD aus: kein CC 20/21/22 in der Ausgabe");
                notesOff = r.notes;
                pp->setPlayHead (nullptr);
            }
            {   // an: Kreis nutzt den ganzen Bereich, Z halb, Start an der Song-Position 0 = rechts Mitte
                TestPlayHead ph; auto pp = make (ph); setFloat (*pp, "xyzOn", 1.0f); CcRun r { *pp, ph, {}, {}, {} };
                pp->setPattern (samePattern, false);
                r.run (400);
                notesOn = r.notes;
                check (r.lo (20) <= 1 && r.hi (20) >= 126 && r.lo (21) <= 1 && r.hi (21) >= 126, "XYZ-PAD Kreis: X und Y laufen über den ganzen Bereich 0..127");
                check (r.lo (22) >= 30 && r.lo (22) <= 34 && r.hi (22) >= 93 && r.hi (22) <= 97, "XYZ-PAD Kreis: Z läuft mit halber Tiefe (ca. 32..95)");
                check (! r.cc[20].empty() && r.cc[20].front() == 127 && r.cc[21].front() == 64, "XYZ-PAD: Song-Anfang = rechts in der Mitte (X 127, Y 64)");
                bool smooth = true;
                for (int n : { 20, 21, 22 }) for (size_t i = 1; i < r.cc[n].size(); ++i) if (std::abs (r.cc[n][i] - r.cc[n][i - 1]) > 2) smooth = false;
                check (smooth, "XYZ-PAD: Werte laufen in kleinen Schritten (kein Springen)");
                check (r.channels.size() == 1, "XYZ-PAD: alle CCs auf einem Kanal");
                check (notesOn == notesOff && ! notesOn.empty(), "XYZ-PAD an/aus: die Noten des Patterns sind exakt gleich");
                // gleiche Song-Position = gleicher Wert: nach genau einem Takt (187,5 Blöcke -> 375 Blöcke = 2 Takte)
                TestPlayHead ph2; auto p2 = make (ph2); setFloat (*p2, "xyzOn", 1.0f); CcRun r2 { *p2, ph2, {}, {}, {} };
                ph2.samples = 375 * 512;
                r2.run (1);
                check (! r2.cc[20].empty() && r2.cc[20].front() == 127 && r2.cc[21].front() == 64, "XYZ-PAD: zwei Takte später dieselbe Position (im Loop stabil)");
                // andere CC-Nummer: sofort neu, alte Nummer schweigt; 0 = aus
                r.cc.clear();
                pp->setParamIndex ("xyzCcX", 74); pp->setParamIndex ("xyzCcZ", 0);
                r.run (200);
                check (! r.cc[74].empty() && r.cc[20].empty(), "XYZ-PAD: neue CC-Nummer für X wird sofort benutzt, die alte schweigt");
                check (r.cc[22].empty() && r.cc[0].empty(), "XYZ-PAD: CC 0 = Achse aus (kein Bank-Select)");
                // Lernen: nur eine Achse sendet und wandert
                r.cc.clear();
                pp->xyzLearnAxis = 1;
                r.run (300);
                check (r.cc[74].empty() && ! r.cc[21].empty() && r.hi (21) - r.lo (21) > 100, "XYZ-PAD LERNEN: nur Y sendet und wandert über den Bereich");
                pp->xyzLearnAxis = -1;
                r.cc.clear();
                r.run (2);
                check (! r.cc[74].empty() && ! r.cc[21].empty(), "XYZ-PAD: nach dem Lernen senden X und Y sofort wieder");
                p2->setPlayHead (nullptr); pp->setPlayHead (nullptr);
            }
            {   // HAND: ein Wert, keine Wiederholung; STERNE: Bahn aus dem Projekt
                TestPlayHead ph; auto pp = make (ph); setFloat (*pp, "xyzOn", 1.0f);
                pp->setParamIndex ("xyzMode", psy::xyz::Hand); setFloat (*pp, "xyzX", 0.25f); setFloat (*pp, "xyzY", 1.0f); setFloat (*pp, "xyzZ", 0.0f);
                CcRun r { *pp, ph, {}, {}, {} };
                r.run (200);
                check (r.cc[20] == std::vector<int> ({ 32 }) && r.cc[21] == std::vector<int> ({ 127 }) && r.cc[22] == std::vector<int> ({ 0 }), "XYZ-PAD HAND: genau ein Wert pro Achse, nichts wird wiederholt");
                setFloat (*pp, "xyzX", 0.5f);
                r.run (4);
                check (r.cc[20] == std::vector<int> ({ 32, 64 }), "XYZ-PAD HAND: neuer Wert kommt sofort");
                psy::xyz::Route rt; rt.n = 3; rt.p[0] = { 0.2f, 0.3f }; rt.p[1] = { 0.8f, 0.4f }; rt.p[2] = { 0.5f, 0.9f };
                pp->setXyzRoute (rt);
                pp->setParamIndex ("xyzMode", psy::xyz::Sterne);
                r.cc.clear(); ph.samples = 0;
                r.run (1);
                check (! r.cc[20].empty() && r.cc[20].front() == 25 && r.cc[21].front() == 38, "XYZ-PAD STERNE: die Bahn startet am ersten Stern (X 25, Y 38)");
                r.run (400);
                check (r.hi (20) >= 100 && r.lo (20) <= 26 && r.hi (21) >= 112, "XYZ-PAD STERNE: der Punkt fliegt alle Sterne ab");
                juce::MemoryBlock mb; pp->getStateInformation (mb);
                TestPlayHead ph3; auto p3 = make (ph3);
                p3->setStateInformation (mb.getData(), (int) mb.getSize());
                check (p3->xyzRoute() == rt && p3->param ("xyzMode") == psy::xyz::Sterne && p3->flag ("xyzOn"), "XYZ-PAD: Bahn, Bewegung und An/Aus werden im Projekt gespeichert");
                p3->setPlayHead (nullptr); pp->setPlayHead (nullptr);
            }
            {   // 26.12.: mehrere Ziele pro Achse mit Stärke und Richtung
                TestPlayHead ph; auto pp = make (ph); setFloat (*pp, "xyzOn", 1.0f);
                pp->setParamIndex ("xyzCcX2", 74); setFloat (*pp, "xyzAmtX2", -1.0f);
                pp->setParamIndex ("xyzCcX3", 75); setFloat (*pp, "xyzAmtX3", 0.5f);
                CcRun r { *pp, ph, {}, {}, {} };
                r.run (400);
                bool mirror = r.cc[20].size() == r.cc[74].size() && ! r.cc[20].empty();
                for (size_t i = 0; mirror && i < r.cc[20].size(); ++i) mirror = std::abs (r.cc[74][i] - (127 - r.cc[20][i])) <= 1;
                check (mirror, "XYZ-PAD Ziele: zweites Ziel mit -100 % läuft genau umgekehrt zum ersten");
                check (r.lo (75) >= 30 && r.lo (75) <= 33 && r.hi (75) >= 94 && r.hi (75) <= 97, "XYZ-PAD Ziele: drittes Ziel mit 50 % läuft den halben Weg um die Mitte (ca. 32..95)");
                check (r.lo (20) <= 1 && r.hi (20) >= 126 && r.cc[76].empty(), "XYZ-PAD Ziele: das erste Ziel bleibt wie bisher, nicht eingestellte Ziele senden nichts");
                setFloat (*pp, "xyzAmtX", 0.25f);
                r.cc.clear(); r.run (400);
                check (r.lo (20) >= 46 && r.hi (20) <= 81 && r.hi (20) - r.lo (20) >= 28, "XYZ-PAD Ziele: Stärke 25 % am ersten Ziel = kleiner Bereich um die Mitte");
                pp->setPlayHead (nullptr);
            }
            {   // 26.12.: neue Formen an die Song-Position gebunden, gekippt, überblendet
                TestPlayHead ph; auto pp = make (ph); setFloat (*pp, "xyzOn", 1.0f);
                pp->setParamIndex ("xyzMode", psy::xyz::Torus); setFloat (*pp, "xyzShape", 1.0f / 7.0f); setFloat (*pp, "xyzZMove", 1.0f);
                CcRun r { *pp, ph, {}, {}, {} };
                r.run (188);
                const auto x1 = r.cc[20], z1 = r.cc[22];
                TestPlayHead ph2; auto p2 = make (ph2); setFloat (*p2, "xyzOn", 1.0f);
                p2->setParamIndex ("xyzMode", psy::xyz::Torus); setFloat (*p2, "xyzShape", 1.0f / 7.0f); setFloat (*p2, "xyzZMove", 1.0f);
                ph2.samples = 4 * 96000;
                CcRun r2 { *p2, ph2, {}, {}, {} };
                r2.run (188);
                check (! x1.empty() && x1 == r2.cc[20] && z1 == r2.cc[22] && r.hi (22) >= 126 && r.lo (22) <= 1, "XYZ-PAD TORUS: Z nutzt die ganze Tiefe, vier Takte später exakt dieselben Werte");
                setFloat (*pp, "xyzTilt", 1.0f);
                r.cc.clear(); ph.samples = 0; r.run (188);
                check (r.cc[21].size() > 20 && r.hi (21) >= 126 && r.lo (21) <= 1, "XYZ-PAD Kippen: die Tiefe des Torus liegt jetzt auf Y (ganzer Bereich)");
                setFloat (*pp, "xyzTilt", 0.0f); setFloat (*pp, "xyzMorph", 1.0f); pp->setParamIndex ("xyzMode2", psy::xyz::Kreis); setFloat (*pp, "xyzZMove", 0.5f);
                r.cc.clear(); ph.samples = 0; r.run (188);
                TestPlayHead ph4; auto p4 = make (ph4); setFloat (*p4, "xyzOn", 1.0f); setFloat (*p4, "xyzShape", 1.0f / 7.0f);
                CcRun r4 { *p4, ph4, {}, {}, {} };
                r4.run (188);
                check (! r.cc[20].empty() && r.cc[20] == r4.cc[20] && r.cc[21] == r4.cc[21], "XYZ-PAD Überblenden 100 %: genau die zweite Form (Kreis)");
                p2->setPlayHead (nullptr); p4->setPlayHead (nullptr); pp->setPlayHead (nullptr);
            }
            {   // 26.12.: Aufnahme – eigene Bewegung als Loop, im Projekt gespeichert
                TestPlayHead ph; auto pp = make (ph); setFloat (*pp, "xyzOn", 1.0f);
                std::vector<psy::xyz::RecSample> in;
                for (int i = 0; i <= 100; ++i) { const float t = (float) i / 100.0f; in.push_back ({ 4.0 * t, { 0.1f + 0.8f * t, 0.5f, 0.2f + 0.6f * t } }); }
                const auto rec = psy::xyz::buildRecording (in.data(), (int) in.size(), 4.0);
                pp->setXyzRecording (rec);
                pp->setParamIndex ("xyzMode", psy::xyz::Aufnahme); setFloat (*pp, "xyzSize", 0.8f); setFloat (*pp, "xyzZMove", 0.5f);
                CcRun r { *pp, ph, {}, {}, {} };
                r.run (1);
                check (! r.cc[20].empty() && std::abs (r.cc[20].front() - 13) <= 2 && std::abs (r.cc[22].front() - 25) <= 2, "XYZ-PAD AUFNAHME: startet am Anfang der Aufnahme (X ca. 13, Z ca. 25)");
                r.run (165);
                check (r.hi (20) >= 95 && r.hi (22) >= 88 && r.cc[21].size() <= 2, "XYZ-PAD AUFNAHME: X und Z laufen wie aufgenommen, Y bleibt stehen");
                juce::MemoryBlock mb; pp->getStateInformation (mb);
                TestPlayHead ph3; auto p3 = make (ph3);
                p3->setStateInformation (mb.getData(), (int) mb.getSize());
                check (p3->xyzRecording() == rec && p3->param ("xyzMode") == psy::xyz::Aufnahme, "XYZ-PAD AUFNAHME: wird im Projekt gespeichert und geladen");
                p3->setPlayHead (nullptr); pp->setPlayHead (nullptr);
            }
        }
        {   // 17.12.: ARP außerhalb von KOSMOS spielt die Akkordtöne (vorher Muster „Stern“: Quarten-Kette durch alle 12 Töne)
            for (int chordsMod = 0; chordsMod <= 1; ++chordsMod)
            {
                auto pp = std::make_unique<FractalKeysProcessor>(); auto& p = *pp; p.prepareToPlay (48000.0, 512);
                setFloat (p, "hostSync", 0.0f); setFloat (p, "freeBpm", 140.0f);
                if (chordsMod) { p.setParamIndex ("module", FractalKeysProcessor::ModChords); setFloat (p, "progOn", 1.0f); p.setProgression ({ { 6, true }, { 7, false }, { 9, false }, { 11, true } }); p.setParamIndex ("progRhythm", psy::harmony::ArpRhythm); }
                else { p.setParamIndex ("module", 0); p.setParamIndex ("mode", 0); setFloat (p, "arpOn", 1.0f); }
                MidiRun r (p);
                r.block(); r.block ({ on (54) });
                if (! chordsMod) r.block ({ on (57), on (61) });
                r.run (700);
                const auto key = p.currentKey();
                bool all = r.onNotes.size() > 20;
                for (int n : r.onNotes) all = all && key.isInScale (n);
                check (all, chordsMod ? "ARP auf der Akkordseite (leitereigene Folge): alle Toene in der Skala" : "ARP im Noten-Modus (F#m gehalten): nur die gehaltenen Toene, alle in der Skala");
                r.block ({ off (54), off (57), off (61) }); r.run (300);
                check (r.sounding.empty(), "ARP: keine haengenden Noten");
            }
        }
        {   // 17.12.: Projekt speichern/laden – neue Einstellungen (GEOMETRIE, Grundton = Clip-Note) und das Pattern bleiben erhalten
            auto a = std::make_unique<FractalKeysProcessor>(); a->prepareToPlay (48000.0, 512);
            a->setParamIndex ("module", 0); a->setParamIndex ("mode", 2); a->setParamIndex ("cat", 0);
            a->setParamIndex ("orbCorners", 7); a->setParamIndex ("orbCorners2", 3); a->setParamIndex ("orbRot", 5); a->setParamIndex ("orbBall", 2);
            a->setParamIndex ("orbBars", 2); setFloat (*a, "orbGravity", 0.25f); setFloat (*a, "rootFollow", 0.0f);
            a->applyOrbit (true);
            juce::MemoryBlock mb; a->getStateInformation (mb);
            auto b = std::make_unique<FractalKeysProcessor>(); b->prepareToPlay (48000.0, 512);
            b->setStateInformation (mb.getData(), (int) mb.getSize());
            bool same = b->getPattern().serialise() == a->getPattern().serialise();
            for (auto* id : { "orbCorners", "orbCorners2", "orbRot", "orbBall", "orbBars" }) same = same && a->param (id) == b->param (id);
            same = same && std::abs (b->value ("orbGravity") - 0.25f) < 0.011f && ! b->flag ("rootFollow");
            same = same && (int) b->apvts.state.getProperty ("orbSeed", 0) == (int) a->apvts.state.getProperty ("orbSeed", -1);
            const auto before = b->getPattern().serialise();
            b->applyOrbit (false);   // gleiche Einstellungen + gleicher Seed = exakt dasselbe Pattern
            check (same, "Speichern/Laden: GEOMETRIE-Einstellungen, Seed, Grundton = Clip-Note und Pattern bleiben erhalten");
            check (b->getPattern().serialise() == before, "GEOMETRIE nach dem Laden: gleiche Einstellungen ergeben exakt dasselbe Pattern");
        }
        // 17.12.: JAM-Scatter mit sehr kurzen Noten und Host-Stress (Blockgrößen 1–2048, Tempowechsel, Stop/Start, Bypass, Modulwechsel)
        check (runJamFuzz (true) == 0, "JAM Scatter: 60 Zufallslaeufe mit sehr kurzen Noten und Neuanschlaegen, nichts bleibt haengen");
        check (runHostStress (false) == 0, "Host-Stress (7 Module x 12 Laeufe: Blockgroessen 1-2048, Tempo, Stop/Start, Sprung, Bypass, Modul-/Preset-Wechsel): nichts haengt, keine doppelten Noten");
        // 17.12.: DAW-Loop wie in Cubase (Loop-Bereich, Blockgrenzen nicht auf dem Loop-Ende, verschiedene Note-Off-Reihenfolgen)
        check (runLoopStressQuick() == 0, "DAW-Loop wie Cubase (Lead/Bassline, Block geteilt/ungeteilt, 4 Note-Off-Varianten, 8 Runden): nie stumm, nichts haengt");
        // Aus = bisheriges Verhalten: die Taste bestimmt den Grundton
        {
            auto firstNote = [&] (bool home, int key)
            {
                FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); setupBass (p, flat, 0);
                setFloat (p, "bassHome", home ? 1.0f : 0.0f);
                MidiRun r (p); r.block ({ on (key) }); r.run (40);
                return r.onNotes.empty() ? -1 : r.onNotes.front();
            };
            check (firstNote (false, 36) != firstNote (false, 43) && firstNote (true, 36) == firstNote (true, 43),
                   "Home aus = Taste transponiert wie bisher; Home an = Taste transponiert nicht");
        }
        // Alte Projekte (ohne den neuen Parameter) behalten ihr Verhalten
        {
            FractalKeysProcessor a; a.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (a);
            juce::MemoryBlock mb; a.getStateInformation (mb);
            auto xml = juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize());
            bool removed = false;
            if (xml != nullptr)
                for (auto* c = xml->getFirstChildElement(); c != nullptr; c = c->getNextElement())
                    if (c->getStringAttribute ("id") == "bassHome") { xml->removeChildElement (c, true); removed = true; break; }
            juce::MemoryBlock old; juce::AudioProcessor::copyXmlToBinary (*xml, old);
            FractalKeysProcessor b; b.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (b); b.setStateInformation (old.getData(), (int) old.getSize());
            check (removed && ! b.flag ("bassHome"), "Home: alte Projekte laden mit \"Taste startet nur\" aus (Verhalten unveraendert)");
            juce::MemoryBlock cur; a.getStateInformation (cur);
            FractalKeysProcessor c2; c2.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (c2); c2.setStateInformation (cur.getData(), (int) cur.getSize());
            check (c2.flag ("bassHome"), "Home: neue Projekte speichern und laden die Einstellung");
        }
    }
    {   // ===== MIDI-Bearbeitung von Hand (9.12.): Vorrang manueller Werte, Halbton, Live = Export, Undo/Redo =====
        namespace ne = psy::noteedit;
        auto presetIndex = [] (const char* name) { const auto& v = psy::bassPresets(); for (size_t i = 0; i < v.size(); ++i) if (std::string (v[i].name) == name) return (int) i; return 0; };
        FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (p);
        setFloat (p, "hostSync", 0.0f); setFloat (p, "freeBpm", 140.0f);
        p.setParamIndex ("module", 0); p.setParamIndex ("mode", 2);
        p.loadBassPreset (presetIndex ("Hi-Tech 1"));
        p.setParamIndex ("expLoops", 0);
        const auto original = p.getPattern();
        std::vector<int> ons; for (int i = 0; i < original.length(); ++i) if (original.steps[(size_t) i].on) ons.push_back (i);
        const std::vector<int> sel { ons[0], ons[1] };             // zwei Noten von Hand bearbeiten
        auto pat = original;
        const auto key = p.currentKey(); const int base = p.exportBaseDegree();
        p.beginNoteEdit();
        ne::adoptPlayed (pat, p.outputPattern (pat), sel, true, true);   // wie im Editor: vom gespielten Wert aus (127 / 0,925)
        ne::changeVelocity (pat, sel, -46);  p.applyNoteEdit (pat);   // 3 Mausrad-Bewegungen in einer Geste
        ne::changePitch (pat, { ons[1] }, 1, false, key, base); p.applyNoteEdit (pat);   // Halbton ohne Skalenbindung
        ne::changeLength (pat, { ons[0] }, -ne::segmentBeats (3) * 10, p.stepLengthBeats ("patRate")); p.applyNoteEdit (pat);
        p.endNoteEdit();
        const auto edited = p.getPattern();
        // Export lesen (Tonhöhe, Velocity, Start, Länge)
        struct N { double t, len; int note, vel; };
        auto exportNotes = [&p]
        {
            std::vector<N> ev;
            const auto f = p.writeMidiFile();
            juce::FileInputStream in2 (f); juce::MidiFile raw; raw.readFrom (in2);
            const double tpq = raw.getTimeFormat();
            for (int t = 0; t < raw.getNumTracks(); ++t)
            {
                juce::MidiMessageSequence seq (*raw.getTrack (t)); seq.updateMatchedPairs();
                for (int i = 0; i < seq.getNumEvents(); ++i)
                    if (auto* e = seq.getEventPointer (i); e->message.isNoteOn())
                        ev.push_back ({ e->message.getTimeStamp() / tpq, e->noteOffObject != nullptr ? (e->noteOffObject->message.getTimeStamp() - e->message.getTimeStamp()) / tpq : 0.0,
                                        e->message.getNoteNumber(), e->message.getVelocity() });
            }
            std::sort (ev.begin(), ev.end(), [] (const N& a, const N& b) { return a.t < b.t || (a.t == b.t && a.note < b.note); });
            return ev;
        };
        const auto ex = exportNotes();
        const double sb = p.stepLengthBeats ("patRate");
        auto findAt = [&] (int step) { for (auto& n : ex) if (std::abs (n.t - step * sb) < 1e-6) return n; return N { -1, 0, -1, -1 }; };
        const auto n0 = findAt (ons[0]), n1 = findAt (ons[1]), n2 = findAt (ons[2]);
        check (n0.vel == 81 && n1.vel == 81 && n2.vel == 127, "Hand: bearbeitete Velocity (81) exakt im Export, andere Noten behalten die Bassline-Regel (127)");
        check (n1.note == n2.note + 1 && n0.note == n2.note, "Hand: Halbton ohne Skalenbindung exakt im Export (eine Note +1 Halbton, Rest unveraendert)");
        check (std::abs (n0.len - (psy::kStandardBassGate * sb - 10.0 / 480.0)) < 1e-3 && std::abs (n0.t - ons[0] * sb) < 1e-9,
               "Hand: Laenge -10 Ticks exakt im Export, Startzeit unveraendert");
        check (std::abs (n2.len - psy::kStandardBassGate * sb) < 1e-3, "Hand: nicht bearbeitete Noten behalten die Standardlaenge 0,925");
        // Live = Export (Tonhoehen und Velocities einer Runde)
        {
            MidiRun r (p);
            r.block ({ on (36) });
            for (int b = 0; b < 3000 && r.onNotes.size() < ex.size(); ++b) r.block();
            bool same = r.onNotes.size() >= ex.size();
            for (size_t i = 0; same && i < ex.size(); ++i) same = r.onNotes[i] == ex[i].note && r.onVels[i] == ex[i].vel;
            check (same, "Hand: Live-Ausgabe = MIDI-Export (Tonhoehe und Velocity jeder Note)");
            r.block ({ off (36) }); r.run (40);
            check (r.sounding.empty(), "Hand: keine haengenden Noten");
        }
        // Undo / Redo: eine Geste = ein Schritt
        p.historyBack();
        check (p.getPattern().serialise() == original.serialise(), "Hand: Rueckgaengig stellt den Zustand vor der Mausrad-Geste exakt wieder her");
        p.historyForward();
        check (p.getPattern().serialise() == edited.serialise(), "Hand: Wiederherstellen bringt die bearbeitete Fassung exakt zurueck");
        // Speichern/Laden behält Halbton und Handmarkierung
        {
            juce::MemoryBlock mb; p.getStateInformation (mb);
            FractalKeysProcessor q; q.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (q); q.setStateInformation (mb.getData(), (int) mb.getSize());
            check (q.getPattern().serialise() == edited.serialise(), "Hand: Projekt speichern und laden behaelt Halbton und Handwerte");
        }
    }
    {   // ===== Glide-Schutz (9.12.): neu erzeugte Basslines gleiten nie ueber den Kick-Platz, auch bei 100 % Glide-Anteil =====
        FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (p);
        p.setParamIndex ("module", 0); p.setParamIndex ("mode", 2); p.setParamIndex ("cat", 1);
        p.setParamIndex ("patRate", 3);
        setFloat (p, "genGlide", 1.0f); setFloat (p, "genLegato", 1.0f);
        int glides = 0; bool crosses = false;
        for (int k = 0; k < 20; ++k)
        {
            p.dice();
            const auto pt = p.getPattern();
            for (int i = 0; i < pt.length(); ++i)
                if (pt.steps[(size_t) i].on && pt.steps[(size_t) i].legato) { ++glides; crosses |= psy::glideCrossesKick (pt, i, 4); }
        }
        check (glides > 0 && ! crosses, "Glide-Schutz: 20 gewuerfelte Basslines mit 100 % Glide-Anteil – Glides vorhanden, keiner ueber den Kick-Platz");
    }
    // ===== MELODIE (Intelligent Melody Engine, Phase 1): Eingabemodi, Note-On/Off, Polyphonie, Umschalten, Akkordwechsel, Live = Export =====
    {
        auto onV = [] (int n, int v) { return juce::MidiMessage::noteOn (1, n, (juce::uint8) v); };
        auto melProc = [&] (FractalKeysProcessor& q, int inMode)
        {
            fresh (q);
            q.setParamIndex ("module", FractalKeysProcessor::ModMelody);
            q.setParamIndex ("meInMode", inMode);
            q.setProgression ({});
        };
        psy::Key fsPhryg; fsPhryg.root = 6; fsPhryg.scale = 0;
        {
            FractalKeysProcessor q; q.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (q);
            fsPhryg.scale = q.param ("scale");
            check (! q.melodyActive() && q.activeModule() == FractalKeysProcessor::ModGenerator, "Melodie: neue Instanz – Modul ist aus (Generator aktiv)");
        }
        {   // ORIGINAL: unverändert, gleiche Velocity, genau ein Note-Off
            FractalKeysProcessor q; q.apvts.getRawParameterValue ("vel100")->store (0.0f); melProc (q, 0);
            MidiRun r (q);
            r.block ({ on (61), on (66) }); r.run (4);
            std::multiset<int> ons (r.onNotes.begin(), r.onNotes.end());
            check (r.ons == 2 && ons.count (61) == 1 && ons.count (66) == 1 && r.onVels[0] == 100 && r.onVels[1] == 100,
                   "Melodie ORIGINAL: beide Tasten unveraendert (auch Ton ausserhalb der Skala), Velocity unveraendert");
            r.block ({ off (61), off (66) }); r.run (4);
            check (r.offs == 2 && r.sounding.empty(), "Melodie ORIGINAL: genau zwei Note-Offs, nichts haengt");
        }
        {   // INTERPRETATION: Original nie hörbar, genau eine neue Note pro Taste, in der Skala
            FractalKeysProcessor q; q.apvts.getRawParameterValue ("vel100")->store (0.0f); melProc (q, 1);
            MidiRun r (q);
            r.block ({ on (60) }); r.run (4);
            const int g = r.onNotes.empty() ? -1 : r.onNotes[0];
            check (r.ons == 1 && g != 60 && fsPhryg.isInScale (g) && std::abs (g - 60) <= 2,
                   "Melodie INTERPRETATION: C (nicht in F# Phrygisch) -> genau eine Note, nicht das Original, in der Skala, nah dran");
            r.block ({ off (60) }); r.run (4);
            check (r.offs == 1 && r.sounding.empty(), "Melodie INTERPRETATION: Note-Off der Taste beendet genau die erzeugte Note");
        }
        {   // KOMBINATION: Original (Velocity x 0,8) + zweite Stimme (nie gleich, keine Sekunde)
            FractalKeysProcessor q; q.apvts.getRawParameterValue ("vel100")->store (0.0f); melProc (q, 2);
            MidiRun r (q);
            r.block ({ on (66) }); r.run (4);
            int orig = -1, gen = -1, vo = 0, vg = 0;
            for (size_t i = 0; i < r.onNotes.size(); ++i) { if (r.onNotes[i] == 66) { orig = 66; vo = r.onVels[i]; } else { gen = r.onNotes[i]; vg = r.onVels[i]; } }
            check (r.ons == 2 && orig == 66 && gen >= 0 && std::abs (gen - 66) > 2 && fsPhryg.isInScale (gen),
                   "Melodie KOMBINATION: Original + zweite Stimme (nicht gleich, keine Sekunde, in der Skala)");
            check (vo == 80 && vg == 100, "Melodie KOMBINATION: Anteil Original 0,8 -> Velocity 80, Anteil Melodie 1,0 -> 100");
            r.block ({ off (66) }); r.run (4);
            check (r.offs == 2 && r.sounding.empty(), "Melodie KOMBINATION: Taste los -> beide Noten aus");
            setFloat (q, "meOrigVel", 0.0f);
            r.reset();
            r.block ({ on (66) }); r.run (4);
            check (r.ons == 1 && r.onNotes[0] != 66, "Melodie KOMBINATION: Anteil Original 0 -> Original wird gar nicht gesendet");
            r.block ({ off (66) }); r.run (4);
            check (r.sounding.empty(), "Melodie KOMBINATION: danach nichts haengend");
        }
        {   // Gleichzeitige Tasten: 5 Tasten -> 5 verschiedene Noten, Loslassen in anderer Reihenfolge
            for (int mode : { 1, 2 })
            {
                FractalKeysProcessor q; q.apvts.getRawParameterValue ("vel100")->store (0.0f); melProc (q, mode);
                MidiRun r (q);
                r.block ({ on (54), on (57), on (61), on (64), on (66) }); r.run (4);
                std::set<int> uniq (r.onNotes.begin(), r.onNotes.end());
                check ((int) uniq.size() == r.ons && (mode == 1 ? r.ons == 5 : r.ons >= 5),
                       mode == 1 ? "Melodie INTERPRETATION: 5 Tasten -> 5 verschiedene Noten" : "Melodie KOMBINATION: 5 Tasten -> keine Tonhoehe doppelt angeschlagen");
                r.block ({ off (61) }); r.block ({ off (54), off (66) }); r.block ({ off (57) }); r.block ({ off (64) }); r.run (4);
                check (r.sounding.empty() && r.offs == r.ons, mode == 1 ? "Melodie INTERPRETATION: jede Note genau ein Note-Off" : "Melodie KOMBINATION: jede Note genau ein Note-Off");
            }
        }
        {   // gleiche Taste ohne Note-Off erneut
            FractalKeysProcessor q; q.apvts.getRawParameterValue ("vel100")->store (0.0f); melProc (q, 2);
            MidiRun r (q);
            r.block ({ on (61) }); r.block ({ on (61) }); r.run (4);
            r.block ({ off (61) }); r.run (4);
            check (r.sounding.empty() && r.offs == r.ons, "Melodie: gleiche Taste zweimal ohne Note-Off -> altes Paar beendet, nichts haengt");
        }
        {   // Umschalten bei gehaltenen Tasten: Eingabemodus, Modulwechsel, PANIC, Preset laden
            for (int what = 0; what < 4; ++what)
            {
                FractalKeysProcessor q; q.apvts.getRawParameterValue ("vel100")->store (0.0f); melProc (q, 2);
                MidiRun r (q);
                r.block ({ on (57), on (61) }); r.run (4);
                const int onsBefore = r.ons;
                if (what == 0) q.setParamIndex ("meInMode", 1);
                if (what == 1) q.setParamIndex ("module", FractalKeysProcessor::ModDialog);
                if (what == 2) q.panic();
                if (what == 3) { juce::MemoryBlock mb; q.getStateInformation (mb); q.setStateInformation (mb.getData(), (int) mb.getSize()); }
                r.run (4);
                const bool silent = r.sounding.empty() && r.ons == onsBefore;
                const int offsAfterSwitch = r.offs;
                r.block ({ off (57), off (61) }); r.run (8);
                static const char* names[] = { "Eingabemodus gewechselt", "Modul gewechselt", "PANIC", "Preset/Projekt geladen" };
                check (silent && r.offs == offsAfterSwitch && r.sounding.empty(),
                       (juce::String ("Melodie: ") + names[what] + " bei gehaltenen Tasten -> alles sofort aus, danach kein ungewolltes Note-Off").toRawUTF8());
            }
        }
        {   // Akkordwechsel: klingende Note bleibt; der nächste Anschlag nutzt den neuen Akkord (Song-Position aus dem Host)
            FractalKeysProcessor q; q.apvts.getRawParameterValue ("vel100")->store (0.0f); melProc (q, 1);
            q.setProgression ({ { 6, true }, { 2, false }, { 4, false }, { 1, false } });   // F#m D E C#
            TestPlayHead ph; q.setPlayHead (&ph);
            MidiRun r (q);
            auto beatNow = [&] { return (double) ph.samples / ph.sr * ph.bpm / 60.0; };
            auto step = [&] (std::vector<juce::MidiMessage> in = {}) { r.block (in); ph.samples += 512; };
            step ({ on (62) });
            const int c1 = q.melUiChord.load();
            const int root1 = q.progRootAtBeat (beatNow() - 512.0 / ph.sr * ph.bpm / 60.0);
            const int onsHeld = r.ons;
            // bis über den nächsten Akkordwechsel weiterlaufen, Taste gehalten
            int guard = 0;
            while (q.progRootAtBeat (beatNow()) == root1 && guard++ < 4000) step();
            for (int b = 0; b < 20; ++b) step();
            check (r.ons == onsHeld && r.offs == 0 && ! r.sounding.empty(), "Melodie: Akkordwechsel bei gehaltener Taste -> klingende Note bleibt unveraendert");
            step ({ off (62) });
            const double bOn = beatNow();
            step ({ on (62) });
            const int c2 = q.melUiChord.load();
            check (c1 >= 0 && c2 >= 0 && psy::Chord::unpack (c1).root == root1 && psy::Chord::unpack (c2).root == q.progRootAtBeat (bOn) && c1 != c2,
                   "Melodie: naechster Anschlag nutzt den neuen Akkord (gleiche Zeitachse wie die Akkordfolge)");
            step ({ off (62) }); for (int b = 0; b < 4; ++b) step();
            check (r.sounding.empty(), "Melodie: nach dem Akkordwechsel-Test nichts haengend");
            q.setPlayHead (nullptr);
        }
        {   // Live = Export und Reproduzierbarkeit: gleiche Darbietung zweimal, Mitschnitt der gesendeten Noten == Export
            struct Ev { double beat; int note, vel; bool on; };
            auto perform = [&] (int mode, std::vector<Ev>& sent, std::vector<FractalKeysProcessor::MelodyCapNote>& cap)
            {
                FractalKeysProcessor q; q.apvts.getRawParameterValue ("vel100")->store (0.0f); melProc (q, mode);
                q.setProgression ({ { 6, true }, { 2, false }, { 4, false }, { 1, false } });
                setFloat (q, "meSeed", 42.0f);
                TestPlayHead ph; ph.bpm = 147.0; q.setPlayHead (&ph);
                std::mt19937 rng (2024);
                std::vector<int> down;
                for (int b = 0; b < 700; ++b)
                {
                    std::vector<juce::MidiMessage> in;
                    if (b % 7 == 3 && down.size() < 3) { const int n = 52 + (int) (rng() % 24); if (std::find (down.begin(), down.end(), n) == down.end()) { in.push_back (onV (n, 60 + (int) (rng() % 60))); down.push_back (n); } }
                    if (b % 11 == 5 && ! down.empty()) { in.push_back (off (down.front())); down.erase (down.begin()); }
                    juce::AudioBuffer<float> buf (2, 512);
                    juce::MidiBuffer midi;
                    for (auto& m : in) midi.addEvent (m, 0);
                    q.processBlock (buf, midi);
                    for (const auto meta : midi)
                    {
                        const auto m = meta.getMessage();
                        const double at = (double) (ph.samples + meta.samplePosition) / ph.sr * ph.bpm / 60.0;
                        if (m.isNoteOn()) sent.push_back ({ at, m.getNoteNumber(), m.getVelocity(), true });
                        else if (m.isNoteOff()) sent.push_back ({ at, m.getNoteNumber(), 0, false });
                    }
                    ph.samples += 512;
                }
                for (int n : down)
                {
                    juce::AudioBuffer<float> buf (2, 512); juce::MidiBuffer midi; midi.addEvent (off (n), 0);
                    q.processBlock (buf, midi);
                    for (const auto meta : midi) { const auto m = meta.getMessage(); if (m.isNoteOff()) sent.push_back ({ (double) ph.samples / ph.sr * ph.bpm / 60.0, m.getNoteNumber(), 0, false }); }
                    ph.samples += 512;
                }
                cap = q.melodyCaptureNotes();
                q.setPlayHead (nullptr);
            };
            for (int mode : { 0, 1, 2 })
            {
                std::vector<Ev> s1, s2; std::vector<FractalKeysProcessor::MelodyCapNote> c1, c2;
                perform (mode, s1, c1);
                perform (mode, s2, c2);
                bool same = s1.size() == s2.size();
                for (size_t i = 0; same && i < s1.size(); ++i) same = s1[i].note == s2[i].note && s1[i].on == s2[i].on && s1[i].vel == s2[i].vel && std::abs (s1[i].beat - s2[i].beat) < 1e-9;
                static const char* mn[] = { "ORIGINAL", "INTERPRETATION", "KOMBINATION" };
                check (same && ! s1.empty(), (juce::String ("Melodie ") + mn[mode] + ": gleiche Darbietung + gleicher Seed -> identische Ausgabe").toRawUTF8());
                // gesendete Noten paaren
                std::vector<FractalKeysProcessor::MelodyCapNote> live;
                std::array<int, 128> openAt; openAt.fill (-1);
                for (size_t i = 0; i < s1.size(); ++i)
                {
                    const auto& e = s1[i];
                    if (e.on) openAt[(size_t) e.note] = (int) i;
                    else if (openAt[(size_t) e.note] >= 0) { const auto& o = s1[(size_t) openAt[(size_t) e.note]]; live.push_back ({ o.beat, e.beat - o.beat, e.note, (float) o.vel / 127.0f, false }); openAt[(size_t) e.note] = -1; }
                }
                std::sort (live.begin(), live.end(), [] (const auto& a, const auto& b) { return a.start != b.start ? a.start < b.start : a.note < b.note; });
                bool match = ! live.empty() && live.size() == c1.size();
                const double shift = match ? live.front().start - c1.front().start : 0.0;
                int genCount = 0;
                for (size_t i = 0; match && i < live.size(); ++i)
                {
                    match = live[i].note == c1[i].note && std::abs (live[i].start - shift - c1[i].start) < 1e-6 && std::abs (live[i].length - c1[i].length) < 1e-6
                            && juce::roundToInt (live[i].vel * 127.0f) == juce::roundToInt (c1[i].vel * 127.0f);
                    if (c1[i].generated) ++genCount;
                }
                match = match && std::abs (shift - std::floor (shift / 4.0 + 1e-9) * 4.0) < 1e-6;   // Export beginnt am Taktanfang
                check (match, (juce::String ("Melodie ") + mn[mode] + ": Export = exakt die gesendeten Noten (Tonhoehe, Start, Laenge, Velocity)").toRawUTF8());
                check (mode == 0 ? genCount == 0 : genCount > 0, (juce::String ("Melodie ") + mn[mode] + ": Export trennt Original und erzeugte Noten").toRawUTF8());
            }
        }
    }
    // ===== VOICE-TO-MELODY A0 + B: WAV-Import, Transkription, Speichern im Projekt, Original löschen, Presets =====
    {
        const std::vector<std::pair<int, double>> tune { { 60, 0.4 }, { 62, 0.4 }, { 64, 0.6 }, { 67, 0.4 }, { 64, 0.8 } };
        const auto wavFile = makeHumWav (tune, 44100.0, "fk_hum_test");
        auto notesOk = [&] (const std::vector<psy::voice::Note>& ns)
        {
            if (ns.size() != tune.size()) return false;
            for (size_t i = 0; i < ns.size(); ++i) if (ns[i].note != tune[i].first) return false;
            return true;
        };
        auto stateOf = [] (FractalKeysProcessor& q) { juce::MemoryBlock mb; q.getStateInformation (mb); return mb; };
        FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (p);
        p.importVoiceFile (wavFile);
        const bool idle = p.waitForVoiceIdle (30000);
        auto v = p.getVoiceView();
        check (idle && v.hasAudio && std::abs (v.seconds - 3.35) < 0.2, "Stimme: WAV (44,1 kHz, 24 Bit) geladen und auf 16 kHz gewandelt");
        check (notesOk (v.notes), "Stimme: gesummte Melodie C D E G E exakt erkannt (mit Vibrato)");
        if (! notesOk (v.notes)) for (auto& n : v.notes) std::printf ("      erkannt: %d  %.3f s  %.3f s\n", n.note, n.start, n.length);
        // MIDI-Export der erkannten Melodie
        {
            const auto mf = p.writeVoiceMidiFile();
            juce::MidiFile file; juce::FileInputStream in (mf);
            bool ok = mf.existsAsFile() && file.readFrom (in) && file.getNumTracks() == 1;
            int cnt = 0;
            if (ok) for (auto* e : *file.getTrack (0)) if (e->message.isNoteOn()) { ok = ok && cnt < (int) tune.size() && e->message.getNoteNumber() == tune[(size_t) cnt].first; ++cnt; }
            check (ok && cnt == (int) tune.size(), "Stimme: MIDI-Export enthaelt genau die erkannten Noten");
        }
        // Phase B4: erkannte Stimme durch die Melodie-Engine (zwei Spuren: Original + Ergebnis)
        {
            setFloat (p, "meIntel", 1.0f);
            const auto target = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("fk_b4_stimme.mid");
            target.deleteFile();
            const auto msg = p.interpretVoiceToFile (target);
            juce::MidiFile file; int tracks = 0, ons0 = 0, ons1 = 0;
            if (juce::FileInputStream in (target); in.openedOk() && file.readFrom (in))
            {
                tracks = file.getNumTracks();
                for (int t = 0; t < tracks; ++t) for (auto* e : *file.getTrack (t)) if (e->message.isNoteOn()) (t == tracks - 2 ? ons0 : ons1) += 1;
            }
            std::printf ("      B4 Stimme: %s\n", msg.toRawUTF8());
            check (target.existsAsFile() && tracks >= 2 && ons0 == (int) tune.size() && ons1 == (int) tune.size(),
                   "B4 Stimme: Original und Ergebnis als zwei Spuren, gleiche Tonzahl");
            target.deleteFile();
            setFloat (p, "meIntel", 0.0f);
        }
        // Speichern und Laden (Projekt schließen / öffnen)
        const auto st = stateOf (p);
        std::printf ("INFO  Stimme: Projektzustand mit Original (3,4 s) = %d KB\n", (int) (st.getSize() / 1024));
        {
            FractalKeysProcessor q; q.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (q);
            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            q.setStateInformation (st.getData(), (int) st.getSize());
            const auto t1 = juce::Time::getMillisecondCounterHiRes();
            q.waitForVoiceIdle (30000);
            const auto w = q.getVoiceView();
            std::printf ("INFO  Stimme: Laden des Zustands %.1f ms\n", t1 - t0);
            check (w.hasAudio && std::abs (w.seconds - v.seconds) < 0.01 && notesOk (w.notes) && ! w.pitch.empty(),
                   "Stimme: nach Schliessen/Oeffnen sind Original, erkannte Melodie und Tonhoehenkurve wieder da");
            q.reanalyzeVoice(); q.waitForVoiceIdle (30000);
            check (notesOk (q.getVoiceView().notes), "Stimme: geladenes Original erneut analysiert -> gleiche Melodie");
            // Preset laden aendert die Stimm-Aufnahme nicht; Presets enthalten keine Aufnahme
            juce::MemoryBlock pre; q.getPresetState (pre);
            check (pre.toString().indexOf ("vtmAudio") < 0 && pre.toString().indexOf ("vtmNotes") < 0, "Stimme: Presets/Standard speichern keine Aufnahme");
            q.setStateInformation (pre.getData(), (int) pre.getSize());
            q.waitForVoiceIdle (30000);
            check (q.getVoiceView().hasAudio && notesOk (q.getVoiceView().notes), "Stimme: Preset laden laesst Aufnahme und Melodie unveraendert");
        }
        // Original nicht speichern
        {
            p.setVoiceKeepAudio (false);
            const auto st2 = stateOf (p);
            FractalKeysProcessor q; q.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (q);
            q.setStateInformation (st2.getData(), (int) st2.getSize()); q.waitForVoiceIdle (30000);
            const auto w = q.getVoiceView();
            check (! w.hasAudio && notesOk (w.notes) && st2.getSize() < st.getSize(), "Stimme: 'Original speichern' aus -> nur die Melodie im Projekt, Projekt kleiner");
            p.setVoiceKeepAudio (true);
        }
        // Original löschen, Melodie bleibt
        {
            p.deleteVoiceAudio();
            const auto w = p.getVoiceView();
            check (! w.hasAudio && notesOk (w.notes), "Stimme: Original geloescht -> erkannte Melodie bleibt");
            const auto st3 = stateOf (p);
            FractalKeysProcessor q; q.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (q);
            q.setStateInformation (st3.getData(), (int) st3.getSize()); q.waitForVoiceIdle (30000);
            check (! q.getVoiceView().hasAudio && notesOk (q.getVoiceView().notes), "Stimme: nach Loeschen + Speichern/Laden bleibt die Melodie erhalten");
        }
        // MIDI-Eingabe laeuft waehrend einer Analyse normal weiter
        {
            FractalKeysProcessor q; q.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (q);
            q.setParamIndex ("module", FractalKeysProcessor::ModMelody); q.setParamIndex ("meInMode", 0);
            q.importVoiceFile (wavFile);
            MidiRun r (q);
            r.block ({ on (61) }); r.run (2);
            const bool heard = r.ons == 1 && r.onNotes[0] == 61;
            r.block ({ off (61) }); r.run (2);
            q.waitForVoiceIdle (30000);
            check (heard && r.sounding.empty(), "Stimme: waehrend der Analyse kommt die Keyboard-Eingabe sofort und unveraendert durch");
        }
        // 2 Minuten: Projektgroesse und Zeiten (Information fuer die Doku)
        {
            std::vector<std::pair<int, double>> longTune;
            juce::Random rnd (5);
            double tot = 0.0;
            while (tot < 118.0) { const double len = 0.25 + 0.05 * rnd.nextInt (8); longTune.push_back ({ 52 + rnd.nextInt (15), len }); tot += len + 0.12; }
            const auto big = makeHumWav (longTune, 48000.0, "fk_hum_long");
            FractalKeysProcessor q; q.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (q);
            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            q.importVoiceFile (big); q.waitForVoiceIdle (120000);
            const auto t1 = juce::Time::getMillisecondCounterHiRes();
            const auto stBig = stateOf (q);
            FractalKeysProcessor r2; r2.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (r2);
            const auto t2 = juce::Time::getMillisecondCounterHiRes();
            r2.setStateInformation (stBig.getData(), (int) stBig.getSize());
            const auto t3 = juce::Time::getMillisecondCounterHiRes();
            const auto w = q.getVoiceView();
            int okN = 0;
            for (size_t i = 0; i < std::min (w.notes.size(), longTune.size()); ++i) if (w.notes[i].note == longTune[i].first) ++okN;
            std::printf ("INFO  Stimme 2 min: Import+Analyse %.0f ms, Projektzustand %d KB, Laden %.0f ms, %d/%d Noten exakt\n",
                         t1 - t0, (int) (stBig.getSize() / 1024), t3 - t2, okN, (int) longTune.size());
            check (w.notes.size() == longTune.size() && okN == (int) longTune.size(), "Stimme: 2 Minuten Summen -> alle Noten exakt erkannt");
            check (stBig.getSize() < 6 * 1024 * 1024 && t3 - t2 < 2000.0, "Stimme: 2 Minuten im Projekt < 6 MB, Laden < 2 s");
            r2.waitForVoiceIdle (120000);
            big.deleteFile();
        }
        wavFile.deleteFile();
    }
    // ---------------- MASTER OKTAVE und MASTER MIDI-LAUTSTÄRKE (zentral am Ausgang) ----------------
    {
        struct Ev { int ch, note, val; char kind; int b = 0; };   // 'n' Note-On, 'f' Note-Off, 'c' Controller (note = CC-Nummer), b = Block
        using Setup = std::function<void (FractalKeysProcessor&)>;
        using Input = std::function<std::vector<juce::MidiMessage> (int)>;
        const int blocks = 500;
        auto held = [&] (int note) -> Input { return [=] (int b) { std::vector<juce::MidiMessage> v; if (b == 2) v.push_back (on (note)); if (b == blocks - 60) v.push_back (off (note)); return v; }; };
        auto chordIn = [&] (std::vector<int> ns) -> Input { return [=] (int b) { std::vector<juce::MidiMessage> v; for (int n : ns) { if (b == 2) v.push_back (on (n)); if (b == blocks - 60) v.push_back (off (n)); } return v; }; };
        Input playing = [&] (int b)
        {
            std::vector<juce::MidiMessage> v;
            static const int seq[] = { 54, 57, 61, 59, 62, 61, 57, 54 };
            if (b < blocks - 60 && b % 6 == 0) v.push_back (on (seq[(b / 6) % 8]));
            if (b % 6 == 5 && b - 5 < blocks - 60) v.push_back (off (seq[(b / 6) % 8]));
            return v;
        };
        // läuft eine Szenario-Instanz durch; extra wird vor jedem Block aufgerufen (Regler während der Wiedergabe bewegen)
        auto runSc = [&] (const Setup& setup, const Input& in, const std::function<void (FractalKeysProcessor&, int)>& extra)
        {
            std::vector<Ev> out;
            juce::Random::getSystemRandom().setSeed (20261209);   // Module mit Zufalls-Start (z. B. STIMMEN) reproduzierbar machen
            FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); p.prepareToPlay (48000.0, 512);
            TestPlayHead ph; ph.bpm = 140.0; ph.sr = 48000.0; p.setPlayHead (&ph);
            setup (p);
            juce::AudioBuffer<float> buf (2, 512);
            for (int b = 0; b < blocks; ++b)
            {
                if (extra) extra (p, b);
                juce::MidiBuffer midi;
                for (auto& m : in (b)) midi.addEvent (m, 0);
                p.processBlock (buf, midi);
                for (const auto meta : midi)
                {
                    const auto m = meta.getMessage();
                    if (m.isNoteOn()) out.push_back ({ m.getChannel(), m.getNoteNumber(), m.getVelocity(), 'n', b });
                    else if (m.isNoteOff()) out.push_back ({ m.getChannel(), m.getNoteNumber(), 0, 'f', b });
                    else if (m.isController()) out.push_back ({ m.getChannel(), m.getControllerNumber(), m.getControllerValue(), 'c', b });
                }
                ph.samples += 512;
            }
            p.setPlayHead (nullptr);
            return out;
        };
        // kein Note-On ohne Note-Off, kein doppeltes Note-On, alles im MIDI-Bereich, am Ende nichts hängend
        auto clean = [] (const std::vector<Ev>& ev)
        {
            std::set<std::pair<int, int>> snd;
            for (auto& e : ev)
            {
                if (e.kind == 'n') { if (e.note < 0 || e.note > 127 || snd.count ({ e.ch, e.note })) return false; snd.insert ({ e.ch, e.note }); }
                if (e.kind == 'f') { if (! snd.count ({ e.ch, e.note })) return false; snd.erase ({ e.ch, e.note }); }
            }
            return snd.empty();
        };
        auto onsOf = [] (const std::vector<Ev>& ev) { std::vector<Ev> r; for (auto& e : ev) if (e.kind == 'n') r.push_back (e); return r; };
        const std::vector<psy::Chord> prog { { 6, true }, { 2, false }, { 4, false }, { 1, false } };
        struct Sc { const char* name; Setup setup; Input in; };
        std::vector<Sc> sc {
            { "Generator Noten (Taste)", [] (FractalKeysProcessor& p) { p.setParamIndex ("mode", 0); setFloat (p, "arpOn", 0.0f); }, chordIn ({ 54, 58, 61 }) },
            { "Generator ARP", [] (FractalKeysProcessor& p) { p.setParamIndex ("mode", 0); setFloat (p, "arpOn", 1.0f); }, chordIn ({ 54, 58, 61 }) },
            { "Generator Bassline Hi-Tech 1 (Pattern)", [] (FractalKeysProcessor& p) { p.setParamIndex ("mode", 2); p.setParamIndex ("cat", 1); p.loadBassPreset (0); }, held (54) },
            { "KOSMOS", [] (FractalKeysProcessor& p) { p.setParamIndex ("module", FractalKeysProcessor::ModKosmos); }, held (54) },
            { "AKKORDE mit Folge + ARP", [prog] (FractalKeysProcessor& p) { p.setParamIndex ("module", FractalKeysProcessor::ModChords); p.setProgression (prog); setFloat (p, "arpOn", 1.0f); }, held (54) },
            { "DIALOG Gegenstimme", [] (FractalKeysProcessor& p) { p.setParamIndex ("module", FractalKeysProcessor::ModDialog); p.setParamIndex ("dlgMode", 2); }, held (54) },
            { "STIMMEN", [] (FractalKeysProcessor& p) { p.setParamIndex ("module", FractalKeysProcessor::ModVoices); for (int v = 1; v <= 5; ++v) setFloat (p, ("v" + std::to_string (v) + "On").c_str(), 1.0f); }, held (54) },
            { "MELODIE Kombination", [prog] (FractalKeysProcessor& p) { p.setParamIndex ("module", FractalKeysProcessor::ModMelody); p.setParamIndex ("meInMode", 2); p.setProgression (prog); }, playing },
            { "Bassline + Lead-Partner (2 Kanaele)", [] (FractalKeysProcessor& p) { p.setParamIndex ("mode", 2); p.setParamIndex ("cat", 1); p.loadBassPreset (0); setFloat (p, "relDuo", 1.0f); }, held (54) },
        };
        // Verschiebung k gegen den Lauf mit 0 vergleichen: jede darstellbare Note genau +12k, nicht darstellbare fehlen
        auto shiftedOk = [&] (const Setup& setup, const Input& in, const std::vector<Ev>& base, int k)
        {
            const auto ev = runSc ([&] (FractalKeysProcessor& p) { setup (p); setFloat (p, "octShift", (float) k); }, in, {});
            std::vector<Ev> expect;
            for (auto& e : onsOf (base)) if (e.note + 12 * k >= 0 && e.note + 12 * k <= 127) expect.push_back ({ e.ch, e.note + 12 * k, e.val, 'n' });
            const auto got = onsOf (ev);
            bool same = got.size() == expect.size() && clean (ev);
            for (size_t i = 0; same && i < got.size(); ++i) same = got[i].ch == expect[i].ch && got[i].note == expect[i].note && got[i].val == expect[i].val;
            return std::make_pair (same, std::make_pair (got.size(), expect.size()));
        };
        int octBad = 0, octChecked = 0;
        for (auto& c : sc)
        {
            const auto base = runSc (c.setup, c.in, {});
            const auto b0 = onsOf (base);
            bool cc7 = false; for (auto& e : base) if (e.kind == 'c' && e.note == 7) cc7 = true;
            check (! b0.empty() && clean (base) && ! cc7, (std::string ("Master Standard: ") + c.name + " spielt, sauber, kein CC7").c_str());
            // gesamter Bereich -4..+4: jede Note genau um k Oktaven verschoben, nicht darstellbare fehlen, sonst identisch
            for (int k = -4; k <= 4; ++k)
            {
                if (k == 0) continue;
                const auto r = shiftedOk (c.setup, c.in, base, k);
                ++octChecked;
                if (! r.first) { ++octBad; std::printf ("      Master Oktave %+d bei %s: %zu statt %zu Noten oder falsche Tonhoehe\n", k, c.name, r.second.first, r.second.second); }
            }
        }
        check (octBad == 0, ("Master Oktave -4..+4: alle Module exakt verschoben, Note-Offs sauber (" + std::to_string (octChecked) + " Laeufe)").c_str());
        {   // Grenzen: höchste/tiefste Tasten (Tonart-Einrasten wie gewohnt), Verschiebung um 1 und 10 Oktaven;
            // was über 127 / unter 0 läge, fehlt (kein Note-On, kein Note-Off), der Rest exakt verschoben
            const Setup noteMode = [] (FractalKeysProcessor& p) { p.setParamIndex ("mode", 0); setFloat (p, "arpOn", 0.0f); };
            int edgeBad = 0, missing = 0;
            for (auto in : { chordIn ({ 118, 122, 127 }), chordIn ({ 0, 4, 9 }) })
            {
                const auto base = runSc (noteMode, in, {});
                for (int k : { -4, -1, 1, 4 })
                {
                    const auto r = shiftedOk (noteMode, in, base, k);
                    if (! r.first) ++edgeBad;
                    missing += (int) (onsOf (base).size() - r.second.second);
                }
            }
            check (edgeBad == 0 && missing > 0, "Master Oktave an den Grenzen 0/127: darstellbare Noten exakt, nicht darstellbare ohne Note-On/Off");
        }
        {   // Regler waehrend gehaltener Noten bewegen: Note-Off immer auf der gesendeten Tonhoehe, nichts haengt
            for (auto& c : sc)
            {
                const auto ev = runSc (c.setup, c.in, [] (FractalKeysProcessor& p, int b) { if (b % 37 == 0) setFloat (p, "octShift", (float) ((b / 37) % 7 - 3)); });
                check (clean (ev), (std::string ("Master Oktave waehrend der Wiedergabe bewegt: ") + c.name + " ohne haengende Noten").c_str());
            }
        }
        {   // Export: gleiche Verschiebung wie live (Bassline-Preset, ohne Zufall)
            auto exportNotes = [&] (int k)
            {
                FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (p);
                p.setParamIndex ("mode", 2); p.setParamIndex ("cat", 1); p.loadBassPreset (0); setFloat (p, "octShift", (float) k);
                std::vector<int> ns;
                juce::FileInputStream in (p.writeMidiFile());
                juce::MidiFile mf; if (in.openedOk() && mf.readFrom (in))
                    for (int t = 0; t < mf.getNumTracks(); ++t)
                        for (auto* e : *mf.getTrack (t)) if (e->message.isNoteOn()) ns.push_back (e->message.getNoteNumber());
                return ns;
            };
            const auto e0 = exportNotes (0), e2 = exportNotes (2), eMax = exportNotes (12);   // 12 wird auf den Bereich (+4) begrenzt
            bool ok = ! e0.empty() && e0.size() == e2.size();
            for (size_t i = 0; ok && i < e0.size(); ++i) ok = e2[i] == e0[i] + 24;
            size_t inRange = 0; for (int n : e0) if (n + 48 <= 127) ++inRange;
            bool okMax = eMax.size() == inRange;
            for (size_t i = 0, j = 0; okMax && i < e0.size(); ++i) if (e0[i] + 48 <= 127) okMax = eMax[j++] == e0[i] + 48;
            check (ok && okMax, "Master Oktave im MIDI-Export: +2 Oktaven = +24, Hoechstwert +4 = +48 (Bereich -4..+4)");
        }
        // ---- Master MIDI-Lautstaerke (CC7) ----
        {
            // zwei Kanäle: Noten-Modus, ab Block 150 sendet FractalKeys auf Kanal 3 (Kanal 1 bleibt benutzt)
            const Setup noteMode = [] (FractalKeysProcessor& p) { p.setParamIndex ("mode", 0); setFloat (p, "arpOn", 0.0f); };
            const auto chSwitch = [] (FractalKeysProcessor& p, int b) { if (b == 150) setFloat (p, "channel", 3.0f); };
            const auto base = runSc (noteMode, playing, chSwitch);
            const auto ev = runSc ([&] (FractalKeysProcessor& p) { noteMode (p); setFloat (p, "masterVol", 100.0f); }, playing,
                                   [&] (FractalKeysProcessor& p, int b) { chSwitch (p, b); if (b == 300) setFloat (p, "masterVol", 64.0f); });
            std::map<int, std::vector<Ev>> cc7;   // Kanal -> gesendete CC7
            std::set<int> noteCh; bool ccBeforeNote = true;
            for (auto& e : ev)
            {
                if (e.kind == 'c' && e.note == 7) cc7[e.ch].push_back (e);
                if (e.kind == 'n') { if (cc7[e.ch].empty()) ccBeforeNote = false; noteCh.insert (e.ch); }
            }
            // je Kanal: vor Block 300 nur 100, ab 300 nur 64, nie zweimal derselbe Wert hintereinander, zuletzt 64
            bool perCh = noteCh.size() >= 2;
            for (int ch : noteCh)
            {
                const auto& v = cc7[ch];
                perCh = perCh && ! v.empty() && v.back().val == 64;
                for (size_t i = 0; perCh && i < v.size(); ++i)
                    perCh = v[i].val == (v[i].b < 300 ? 100 : 64) && (i == 0 || v[i].val != v[i - 1].val);
            }
            for (auto& [ch, v] : cc7) if (! v.empty() && ! noteCh.count (ch)) perCh = false;
            if (! perCh) for (auto& [ch, v] : cc7) { std::printf ("      CC7 Kanal %d:", ch); for (auto& e : v) std::printf (" %d@%d", e.val, e.b); std::printf ("\n"); }
            check (perCh && ccBeforeNote, "Master MIDI-Vol: CC7 auf jedem benutzten Kanal vor der ersten Note, nur bei Aenderung (100, ab Block 300 64)");
            // Noten, Note-Offs und andere Controller unveraendert
            std::vector<Ev> a, b2;
            for (auto& e : base) if (! (e.kind == 'c' && e.note == 7)) a.push_back (e);
            for (auto& e : ev) if (! (e.kind == 'c' && e.note == 7)) b2.push_back (e);
            bool same = a.size() == b2.size() && clean (ev);
            for (size_t i = 0; same && i < a.size(); ++i) same = a[i].ch == b2[i].ch && a[i].note == b2[i].note && a[i].val == b2[i].val && a[i].kind == b2[i].kind;
            check (same, "Master MIDI-Vol: Noten, Note-Offs und andere Controller unveraendert");
        }
        // ---- Master Velocity ----
        {
            int bad = 0;
            for (auto& c : sc)
            {
                const auto base = runSc (c.setup, c.in, {});
                const auto ev = runSc ([&] (FractalKeysProcessor& p) { c.setup (p); setFloat (p, "masterVel", 0.5f); }, c.in, {});
                const auto b0 = onsOf (base), b1 = onsOf (ev);
                bool ok = b0.size() == b1.size() && clean (ev);
                for (size_t i = 0; ok && i < b0.size(); ++i)
                    ok = b1[i].note == b0[i].note && b1[i].ch == b0[i].ch && b1[i].val == juce::jlimit (1, 127, (int) std::lround (b0[i].val * 0.5f));
                if (! ok) { ++bad; std::printf ("      Master Velocity bei %s abweichend\n", c.name); }
            }
            check (bad == 0, "Master Velocity 50 %: alle Module halbe Anschlagstaerke, gleiche Noten, Note-Offs sauber");
        }
    }
    // ---------------- PHASE A5: Engine-Einstellungen im Projektzustand, alte Projekte ----------------
    {
        auto stateOf = [] (FractalKeysProcessor& p) { juce::MemoryBlock mb; p.getStateInformation (mb); return mb; };
        FractalKeysProcessor a; a.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (a);
        const auto s0 = stateOf (a);
        check (! s0.toString().contains ("engSettings"), "Engine-Einstellungen: unveraendertes Projekt speichert kein engSettings (Zustand wie bisher)");
        psy::engine::EngineSettings es; es.weights[2] = 1700; es.seed = 99;
        a.setEngineSettings (es);
        setFloat (a, "meStrength", 0.8f); a.setParamIndex ("meProfile", 2);
        const auto s1 = stateOf (a);
        FractalKeysProcessor b; b.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (b);
        b.setStateInformation (s1.getData(), (int) s1.getSize());
        const auto eff = b.effectiveEngineSettings();
        check (b.engineSettings() == psy::engine::clamped (es) && eff.profile == 2 && eff.strength == 800,
               "Engine-Einstellungen: Details und Host-Parameter ueberstehen Speichern/Laden");
        b.setStateInformation (s0.getData(), (int) s0.getSize());
        check (b.engineSettings().isDefault(), "Engine-Einstellungen: Projekt ohne engSettings laedt Standardwerte");
        // altes Projekt ohne die neuen Parameter (Master, Engine) -> Standardwerte, Oktave bleibt erhalten
        FractalKeysProcessor c; c.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (c); setFloat (c, "octShift", 1.0f);
        auto xml = juce::AudioProcessor::getXmlFromBinary (stateOf (c).getData(), (int) stateOf (c).getSize());
        if (xml != nullptr)
            for (auto* id : { "masterVol", "masterVel", "meProfile", "meStrength", "meCourage" })
                if (auto* e = xml->getChildByAttribute ("id", id)) xml->removeChildElement (e, true);
        juce::MemoryBlock old; if (xml != nullptr) juce::AudioProcessor::copyXmlToBinary (*xml, old);
        FractalKeysProcessor d; d.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (d);
        setFloat (d, "masterVol", 50.0f); setFloat (d, "masterVel", 0.3f); d.setParamIndex ("meProfile", 0);
        d.setStateInformation (old.getData(), (int) old.getSize());
        check (d.param ("masterVol") == -1 && std::abs (d.value ("masterVel") - 1.0f) < 1e-6f && d.param ("meProfile") == 1 && d.param ("octShift") == 1,
               "Altes Projekt ohne neue Parameter: Master-Vol aus, Velocity 100 %, Engine-Modus Standard, Oktave erhalten");
    }
    // ---------------- PHASE B: intelligente Melodie-Engine – live = offline, keine hängenden Noten ----------------
    {
        const std::vector<psy::Chord> prog { { 6, true }, { 2, false }, { 4, false }, { 1, false } };
        auto liveVsOffline = [&] (int inMode, int profile, float strength, float courage, int seed, int& liveCount, bool& clean)
        {
            FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (p);
            TestPlayHead ph; ph.bpm = 140.0; ph.sr = 48000.0; p.setPlayHead (&ph);
            p.setParamIndex ("module", FractalKeysProcessor::ModMelody); p.setParamIndex ("meInMode", inMode); p.setProgression (prog);
            p.setParamIndex ("keymap", 0);   // Tasten frei: die Engine bekommt die gespielte Tonhöhe (offline genauso)
            setFloat (p, "meIntel", 1.0f); p.setParamIndex ("meProfile", profile);
            setFloat (p, "meStrength", strength); setFloat (p, "meCourage", courage); setFloat (p, "meSeed", (float) seed);
            static const int seq[] = { 54, 57, 61, 59, 62, 61, 57, 54, 66, 64, 61, 59, 55, 60, 63, 58 };
            psy::phrase::Phrase src;
            std::vector<int> liveGen;
            std::set<int> snd;
            clean = true;
            juce::AudioBuffer<float> buf (2, 512);
            const double beatsPerBlock = 512.0 / 48000.0 * 140.0 / 60.0;
            int k = 0;
            for (int b = 0; b < 900; ++b)
            {
                juce::MidiBuffer midi;
                const bool start = b % 30 == 4 && k < 16, stop = b % 30 == 22 && k > 0 && (int) src.notes.size() == k;
                if (start) midi.addEvent (on (seq[k]), 0);
                if (stop) midi.addEvent (off (seq[k - 1]), 0);
                p.processBlock (buf, midi);
                for (const auto meta : midi)
                {
                    const auto m = meta.getMessage();
                    if (m.isNoteOn()) { if (snd.count (m.getNoteNumber())) clean = false; snd.insert (m.getNoteNumber()); }
                    if (m.isNoteOff()) { if (! snd.count (m.getNoteNumber())) clean = false; snd.erase (m.getNoteNumber()); }
                }
                if (start)
                {
                    psy::phrase::Note n; n.start = (int64_t) std::llround (b * beatsPerBlock * 960.0); n.length = (int32_t) std::llround (18 * beatsPerBlock * 960.0);
                    n.pitch = (uint8_t) seq[k]; n.velocity = 100; src.notes.push_back (n); ++k;
                }
                ph.samples += 512;
            }
            if (! snd.empty()) clean = false;
            p.setPlayHead (nullptr);
            src.length = 64 * 960;
            const auto r = p.melodyInterpretOffline (src);
            std::vector<int> offGen; for (auto& n : r.phrase.notes) if (n.voice == 1) offGen.push_back (n.pitch);
            // live: erzeugte Noten aus der Aufnahme (Kombination: Original + Melodie) – Vergleich über die Melodie-Spur
            for (auto& c : p.melodyCaptureNotes()) if (c.generated) liveGen.push_back (c.note);
            liveCount = (int) liveGen.size();
            if (offGen != liveGen && std::getenv ("FK_DEBUG") != nullptr)
            {
                std::printf ("      live:"); for (int x : liveGen) std::printf (" %d", x);
                std::printf ("\n      offl:"); for (int x : offGen) std::printf (" %d", x); std::printf ("\n");
            }
            return r.ok && offGen == liveGen;
        };
        int runs = 0, same = 0, cleanRuns = 0, total = 0;
        for (int mode : { 1, 2 })
            for (int prof : { 0, 1, 2 })
                for (float st : { 0.25f, 0.75f })
                    for (float cr : { 0.0f, 0.6f })
                    {
                        int cnt = 0; bool cl = false;
                        ++runs; if (liveVsOffline (mode, prof, st, cr, 7, cnt, cl)) ++same;
                        if (cl) ++cleanRuns;
                        total += cnt;
                    }
        std::printf ("      Intelligente Engine: %d Laeufe, %d live = offline, %d ohne haengende Noten, %d erzeugte Noten\n", runs, same, cleanRuns, total);
        check (runs == same && total > runs * 10, "Melodie INTELLIGENT: live = offline fuer alle Modi, Profile, Staerken, Mut (16 Anschlaege je Lauf)");
        check (runs == cleanRuns, "Melodie INTELLIGENT: keine doppelten Note-Ons, keine haengenden Noten");
    }
    // ---------------- PHASE A4: Melodie offline = live ----------------
    {
        const std::vector<psy::Chord> prog { { 6, true }, { 2, false }, { 4, false }, { 1, false } };
        FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (p);
        TestPlayHead ph; ph.bpm = 140.0; ph.sr = 48000.0; p.setPlayHead (&ph);
        p.setParamIndex ("module", FractalKeysProcessor::ModMelody); p.setParamIndex ("meInMode", 1); p.setProgression (prog);
        static const int seq[] = { 54, 57, 61, 59, 62, 61, 57, 54, 66, 64, 61, 59 };
        psy::phrase::Phrase src;
        std::vector<int> liveGen;
        juce::AudioBuffer<float> buf (2, 512);
        const double beatsPerBlock = 512.0 / 48000.0 * 140.0 / 60.0;
        int k = 0;
        for (int b = 0; b < 600; ++b)
        {
            juce::MidiBuffer midi;
            const bool start = b % 40 == 4 && k < 12, stop = b % 40 == 30 && k > 0 && (int) src.notes.size() == k;
            if (start) midi.addEvent (on (seq[k]), 0);
            if (stop) midi.addEvent (off (seq[k - 1]), 0);
            p.processBlock (buf, midi);
            for (const auto meta : midi) if (meta.getMessage().isNoteOn()) liveGen.push_back (meta.getMessage().getNoteNumber());
            if (start)
            {
                psy::phrase::Note n; n.start = (int64_t) std::llround (b * beatsPerBlock * 960.0); n.length = (int32_t) std::llround (26 * beatsPerBlock * 960.0);
                n.pitch = (uint8_t) seq[k]; n.velocity = 100; src.notes.push_back (n); ++k;
            }
            ph.samples += 512;
        }
        p.setPlayHead (nullptr);
        src.length = 4 * 4 * 960 * 4;
        const auto r = p.melodyInterpretOffline (src);
        std::vector<int> offGen; for (auto& n : r.phrase.notes) if (n.voice == 1) offGen.push_back (n.pitch);
        check (r.ok && liveGen.size() == 12 && offGen == liveGen && r.decisions.size() == 12,
               "Melodie INTERPRETATION: Offline-Engine ueber die Phrase = Live-Ausgabe (12 Noten, gleiche Entscheidungen)");
    }
    // ---------------- STERN-REISE: Tempo bei laufendem Host (180 BPM), Reise-Tempo 1/4 ----------------
    {
        // Abstand der Anschläge in Schlägen messen; erwartet: 1/4 = 1 Schlag (Cluster zählen einmal)
        auto measure = [&] (int rateIdx, int oct, int muster, const char* what, int barsIdx = 0)
        {
            FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (p);
            TestPlayHead ph; ph.bpm = 180.0; ph.sr = 48000.0; p.setPlayHead (&ph);
            p.setParamIndex ("module", FractalKeysProcessor::ModKosmos); setFloat (p, "kosmosOn", 1.0f);
            setFloat (p, "arpOn", 0.0f);
            p.setParamIndex ("arpMuster", muster);
            p.setParamIndex ("journeyRate", rateIdx);
            p.setParamIndex ("journeyBars", barsIdx);   // 0 = Natürlich; feste Kapitel-Länge hält seit dev/engine ebenfalls das Reise-Tempo
            setFloat (p, "journeyChaos", 0.0f);
            setFloat (p, "journeyOct", -1.0f);
            setFloat (p, "octShift", (float) oct);
            juce::AudioBuffer<float> buf (2, 512);
            std::vector<double> onBeats;
            const double beatsPerSample = 180.0 / 60.0 / 48000.0;
            for (int b = 0; b < 1200; ++b)
            {
                juce::MidiBuffer midi;
                if (b == 2) midi.addEvent (on (53), 0);
                p.processBlock (buf, midi);
                for (const auto meta : midi)
                    if (meta.getMessage().isNoteOn())
                    {
                        const double beat = (double) (ph.samples + meta.samplePosition) * beatsPerSample;
                        if (onBeats.empty() || beat - onBeats.back() > 1e-6) onBeats.push_back (beat);
                    }
                ph.samples += 512;
            }
            p.setPlayHead (nullptr);
            std::vector<double> d;
            for (size_t i = 1; i < onBeats.size(); ++i) d.push_back (onBeats[i] - onBeats[i - 1]);
            std::sort (d.begin(), d.end());
            const double med = d.empty() ? 0.0 : d[d.size() / 2];
            std::printf ("      %s: %zu Anschlaege in %.1f Schlaegen, Median-Abstand %.3f Schlaege\n", what, onBeats.size(),
                         1200.0 * 512.0 * beatsPerSample, med);
            return med;
        };
        const double q0 = measure (0, 0, 6, "Stern-Reise 1/4, Oktave 0");
        const double q1 = measure (0, -1, 6, "Stern-Reise 1/4, Oktave -1");
        const double e0 = measure (1, 0, 6, "Stern-Reise 1/8, Oktave 0");
        const double k0 = measure (0, 0, 7, "Kosmos-Reise 1/4, Oktave 0");
        check (std::abs (q0 - 1.0) < 0.02 && std::abs (q1 - 1.0) < 0.02 && std::abs (e0 - 0.5) < 0.02,
               "Stern-Reise (Natuerlich) bei 180 BPM: 1/4 = 1 Schlag, 1/8 = 1/2 Schlag, unabhaengig von der Master-Oktave");
        (void) k0;
        // feste Kapitel-Länge (1 Takt / 4 Takte): Reise-Tempo bleibt, dichte Kapitel werden verlängert statt gestaucht
        const double b1 = measure (1, 0, 6, "Stern-Reise 1/8, Kapitel 1 Takt", 1);
        const double b4 = measure (1, 0, 6, "Stern-Reise 1/8, Kapitel 4 Takte", 3);
        check (std::abs (b1 - 0.5) < 0.02 && std::abs (b4 - 0.5) < 0.02,
               "Stern-Reise mit fester Kapitel-Laenge (1 und 4 Takte): Reise-Tempo 1/8 bleibt 1/2 Schlag (keine Stauchung)");
    }
    // ---------------- Modus „Akkorde“ (eine Taste = Akkord): Stimmführung ----------------
    {
        auto play = [&] (bool lead, std::vector<std::vector<int>>& chords)
        {
            FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (p);
            p.setParamIndex ("mode", 1);
            setFloat (p, "arpOn", 0.0f);
            setFloat (p, "chordLead", lead ? 1.0f : 0.0f);
            MidiRun r (p);
            r.run (2);
            for (int k : { 60, 69, 65, 67, 60, 64, 65, 67, 60 })
            {
                r.reset(); r.block ({ on (k) }); r.run (4);
                std::vector<int> c (r.onNotes); std::sort (c.begin(), c.end()); chords.push_back (c);
                r.block ({ off (k) }); r.run (4);
            }
            return r.sounding.empty();
        };
        std::vector<std::vector<int>> a, b;
        const bool cleanA = play (false, a), cleanB = play (true, b);
        auto pcs = [] (const std::vector<int>& c) { std::set<int> s; for (int n : c) s.insert (((n % 12) + 12) % 12); return s; };
        bool sameTones = a.size() == b.size() && ! a.empty();
        for (size_t i = 0; sameTones && i < a.size(); ++i) sameTones = ! a[i].empty() && pcs (a[i]) == pcs (b[i]) && a[i].size() == b[i].size();
        int mA = 0, mB = 0;
        for (size_t i = 1; i < a.size() && sameTones; ++i)
        {
            mA += psy::voicelead::movement (a[i].data(), (int) a[i].size(), a[i - 1].data(), (int) a[i - 1].size());
            mB += psy::voicelead::movement (b[i].data(), (int) b[i].size(), b[i - 1].data(), (int) b[i - 1].size());
        }
        std::printf ("      Akkorde (Taste) 9 Akkorde: Bewegung ohne Stimmfuehrung %d HT, mit %d HT\n", mA, mB);
        check (cleanA && cleanB && sameTones, "Akkorde (Taste) Stimmfuehrung: gleiche Akkordtoene, gleiche Zahl, Note-Off sauber");
        check (sameTones && mB * 2 <= mA, "Akkorde (Taste) Stimmfuehrung: Bewegung mindestens halbiert");
    }
    // ---------------- Akkordfolge: Strum ----------------
    {
        auto onsets = [&] (float strum, int dir, std::vector<std::pair<double, int>>& ev)
        {
            FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (p);
            TestPlayHead ph; ph.bpm = 140.0; ph.sr = 48000.0; p.setPlayHead (&ph);
            p.setParamIndex ("module", FractalKeysProcessor::ModChords);
            p.setProgression ({ { 6, true }, { 2, false }, { 4, false }, { 1, false } });
            setFloat (p, "progRhythm", 0.0f);
            setFloat (p, "progStrum", strum); p.setParamIndex ("progStrumDir", dir);
            juce::AudioBuffer<float> buf (2, 512);
            const double bpb = 512.0 / 48000.0 * 140.0 / 60.0;
            std::set<int> snd; bool clean = true;
            for (int b = 0; b < 400; ++b)
            {
                juce::MidiBuffer midi;
                if (b == 2) midi.addEvent (on (54), 0);
                if (b == 380) midi.addEvent (off (54), 0);
                p.processBlock (buf, midi);
                for (const auto meta : midi)
                {
                    const auto m = meta.getMessage();
                    if (m.isNoteOn()) { ev.push_back ({ b * bpb + meta.samplePosition / 512.0 * bpb, m.getNoteNumber() }); snd.insert (m.getNoteNumber()); }
                    if (m.isNoteOff()) snd.erase (m.getNoteNumber());
                }
                ph.samples += 512;
            }
            for (int b = 0; b < 100; ++b) { juce::MidiBuffer midi; p.processBlock (buf, midi); for (const auto meta : midi) if (meta.getMessage().isNoteOff()) snd.erase (meta.getMessage().getNoteNumber()); }
            p.setPlayHead (nullptr);
            return clean && snd.empty();
        };
        std::vector<std::pair<double, int>> e0, eUp, eDown;
        const bool c0 = onsets (0.0f, 0, e0), c1 = onsets (1.0f, 0, eUp), c2 = onsets (1.0f, 1, eDown);
        // erster Akkord: Töne der ersten 0,3 Schläge nach dem ersten Anschlag
        auto first = [] (const std::vector<std::pair<double, int>>& e) { std::vector<std::pair<double, int>> f; for (auto& x : e) if (x.first < e.front().first + 0.3) f.push_back (x); return f; };
        const auto f0 = first (e0), fu = first (eUp), fd = first (eDown);
        bool together = f0.size() >= 3; for (auto& x : f0) together &= std::abs (x.first - f0.front().first) < 1e-3;
        bool up = fu.size() == f0.size(); for (size_t i = 1; i < fu.size(); ++i) up &= fu[i].first > fu[i - 1].first + 0.05 && fu[i].second > fu[i - 1].second;
        bool down = fd.size() == f0.size(); for (size_t i = 1; i < fd.size(); ++i) down &= fd[i].first > fd[i - 1].first + 0.05 && fd[i].second < fd[i - 1].second;
        std::printf ("      Strum: %zu Toene, Abstand Auf %.4f Schlaege\n", fu.size(), fu.size() > 1 ? fu[1].first - fu[0].first : 0.0);
        check (c0 && c1 && c2 && together, "Strum 0: Akkordtoene gleichzeitig (wie bisher), Note-Off sauber");
        check (up && down && e0.size() == eUp.size(), "Strum: Auf = tief nach hoch, Ab = hoch nach tief, gleiche Notenzahl");
    }
    // ---------------- Einzelnen Akkord als MIDI (Ziehen in die DAW) ----------------
    {
        FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (p);
        p.setParamIndex ("module", FractalKeysProcessor::ModChords);
        p.setProgression ({ { 6, true }, { 2, false }, { 4, false }, { 1, false } });
        const auto f = p.writeSingleChordMidiFile (1);
        juce::MidiFile mf; int ons = 0; std::set<int> pcs;
        if (juce::FileInputStream in (f); in.openedOk() && mf.readFrom (in))
            for (int t = 0; t < mf.getNumTracks(); ++t)
                for (auto* e : *mf.getTrack (t)) if (e->message.isNoteOn()) { ++ons; pcs.insert (e->message.getNoteNumber() % 12); }
        const auto expect = p.progressionChordNotes (1, (p.baseOctave() - 3) * 12);
        std::set<int> epcs; for (int n : expect) epcs.insert (n % 12);
        check (f.existsAsFile() && ons == (int) expect.size() && pcs == epcs && pcs.count (2) == 1,
               "Einzelner Akkord (D) als MIDI-Datei: gleiche Toene wie im Export");
        check (! p.writeSingleChordMidiFile (9).existsAsFile(), "Einzelner Akkord: ungueltige Stelle = keine Datei");
    }
    // ---------------- Phase B4: MIDI-Datei interpretieren (Ergebnis neben der Datei) ----------------
    {
        const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("fk_b4_test");
        dir.deleteRecursively(); dir.createDirectory();
        const auto src = dir.getChildFile ("Lied.mid");
        {
            juce::MidiMessageSequence seq;
            static const int mel[] = { 66, 69, 73, 71, 74, 73, 69, 66, 78, 76, 73, 71, 67, 72, 75, 70 };
            for (int i = 0; i < 16; ++i)
            {
                seq.addEvent (juce::MidiMessage::noteOn (1, mel[i], (juce::uint8) 100), i * 480.0);
                seq.addEvent (juce::MidiMessage::noteOff (1, mel[i]), i * 480.0 + 440.0);
                if (i % 4 == 0) for (int c : { 54, 57, 61 })   // Begleit-Akkord darunter (darf nicht in die Melodie)
                { seq.addEvent (juce::MidiMessage::noteOn (1, c, (juce::uint8) 70), i * 480.0); seq.addEvent (juce::MidiMessage::noteOff (1, c), i * 480.0 + 1900.0); }
            }
            seq.updateMatchedPairs();
            juce::MidiFile mf; mf.setTicksPerQuarterNote (480); mf.addTrack (seq);
            juce::FileOutputStream os (src); mf.writeTo (os);
        }
        FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (p);
        p.setParamIndex ("module", FractalKeysProcessor::ModMelody);
        p.setProgression ({ { 6, true }, { 2, false }, { 4, false }, { 1, false } });
        setFloat (p, "meIntel", 1.0f); p.setParamIndex ("meProfile", 1);
        juce::File out1, out2;
        const auto msg = p.interpretMidiFile (src, &out1);
        p.interpretMidiFile (src, &out2);
        std::printf ("      B4: %s\n", msg.toRawUTF8());
        juce::MidiFile r; int tracks = 0, origOns = 0, resOns = 0;
        if (juce::FileInputStream in (out1); in.openedOk() && r.readFrom (in))
        {
            tracks = r.getNumTracks();
            for (int t = 0; t < tracks; ++t) for (auto* e : *r.getTrack (t)) if (e->message.isNoteOn()) (t == tracks - 2 ? origOns : resOns) += 1;
        }
        check (out1.existsAsFile() && out1.getParentDirectory() == dir && src.existsAsFile(), "B4: Ergebnis liegt neben der Quelle, Quelle unveraendert vorhanden");
        check (tracks >= 2 && origOns == 16 && resOns == 16, "B4: zwei Spuren, Original = 16 Melodietoene (Begleitung nicht dabei), Ergebnis 16 Toene");
        check (out2.existsAsFile() && out2 != out1, "B4: zweiter Lauf ueberschreibt nichts (neuer Name)");
        dir.deleteRecursively();
    }
    // ---------------- Melody 2.0 C1 live: Motiv-Gedächtnis (nur Anzeige) ----------------
    {
        FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (p);
        TestPlayHead ph; ph.bpm = 120.0; ph.sr = 48000.0; p.setPlayHead (&ph);
        p.setParamIndex ("module", FractalKeysProcessor::ModMelody);
        p.setParamIndex ("keymap", 0);
        p.setParamIndex ("root", 9); p.setParamIndex ("scale", 1);   // a-Moll (die Erkennung arbeitet in der eingestellten Tonart)
        juce::AudioBuffer<float> buf (2, 512);
        const double bpb = 512.0 / 48000.0 * 120.0 / 60.0;
        // Motiv a-Moll: A C B A E, dann transponiert (+12), dann umgekehrt; je 1/2 Schlag, dazwischen 2 Schläge Pause
        std::vector<std::vector<int>> takes { { 69, 72, 71, 69, 64 }, { 81, 84, 83, 81, 76 }, { 69, 65, 67, 69, 74 } };   // 3. = diatonisch umgekehrt
        std::vector<std::pair<double, juce::MidiMessage>> ev;
        double t = 1.0;
        for (auto& tk : takes)
        {
            for (int n : tk) { ev.push_back ({ t, juce::MidiMessage::noteOn (1, n, (juce::uint8) 100) }); ev.push_back ({ t + 0.4, juce::MidiMessage::noteOff (1, n) }); t += 0.5; }
            t += 2.0;
        }
        std::sort (ev.begin(), ev.end(), [] (auto& a, auto& b) { return a.first < b.first; });
        size_t k = 0;
        std::vector<int> ids, forms, counts; int lastSeq = 0;
        for (int b = 0; b < 900; ++b)
        {
            juce::MidiBuffer midi;
            while (k < ev.size() && ev[k].first < (b + 1) * bpb) { midi.addEvent (ev[k].second, juce::jlimit (0, 511, (int) ((ev[k].first - b * bpb) / bpb * 512.0))); ++k; }
            p.processBlock (buf, midi);
            if (p.motUiSeq.load() != lastSeq) { lastSeq = p.motUiSeq.load(); ids.push_back (p.motUiId.load()); forms.push_back (p.motUiForm.load()); counts.push_back (p.motUiCount.load()); }
            ph.samples += 512;
        }
        p.setPlayHead (nullptr);
        std::printf ("      Motiv-Gedaechtnis: %zu Motive erkannt", ids.size());
        for (size_t i = 0; i < ids.size(); ++i) std::printf ("  [id %d, Form %d, %dx]", ids[i], forms[i], counts[i]);
        std::printf ("\n");
        check (ids.size() == 3 && ids[0] == ids[1] && ids[1] == ids[2] && forms[0] == -1 && forms[1] == 0 && forms[2] == 1 && counts[2] == 3,
               "Motiv-Gedaechtnis live: Motiv, transponiert und umgekehrt = ein Motiv (neu, gleich, Umkehrung), 3x gezaehlt");
    }
    // ---------------- Voicing „Intelligent“ (Farbe/Breite/Glätte) ----------------
    {
        auto playChords = [&] (int voicing, float colour, std::vector<std::vector<int>>& chords)
        {
            FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (p);
            TestPlayHead ph; ph.bpm = 140.0; ph.sr = 48000.0; p.setPlayHead (&ph);
            p.setParamIndex ("module", FractalKeysProcessor::ModChords);
            p.setProgression ({ { 11, true }, { 9, false }, { 2, false }, { 7, false } });   // Bm A D G
            p.setParamIndex ("progKeys", 1);   // 26.12.: dieser Test prüft den Weg „Taste transponiert die Folge“ (Taste H2)
            setFloat (p, "progRhythm", 0.0f);
            p.setParamIndex ("progVoicing", voicing);
            setFloat (p, "progVColor", colour);
            juce::AudioBuffer<float> buf (2, 512);
            const double bpb = 512.0 / 48000.0 * 140.0 / 60.0;
            std::vector<int> cur; double curBeat = -1.0;
            for (int b = 0; b < 1700; ++b)
            {
                juce::MidiBuffer midi;
                if (b == 2) midi.addEvent (on (59), 0);
                p.processBlock (buf, midi);
                for (const auto meta : midi)
                {
                    const auto m = meta.getMessage();
                    if (! m.isNoteOn()) continue;
                    const double beat = b * bpb + meta.samplePosition / 512.0 * bpb;
                    if (beat - curBeat > 0.05) { if (! cur.empty()) { std::sort (cur.begin(), cur.end()); chords.push_back (cur); } cur.clear(); curBeat = beat; }
                    cur.push_back (m.getNoteNumber());
                }
                ph.samples += 512;
            }
            if (! cur.empty()) { std::sort (cur.begin(), cur.end()); chords.push_back (cur); }
            p.setPlayHead (nullptr);
            return p.smartChordNotes (1, 59 - (60 + p.currentKey().root));   // gleicher Weg wie Export/Ziehen, mit der Transposition der gedrückten Taste
        };
        auto movement = [] (const std::vector<std::vector<int>>& c) { int m = 0; for (size_t i = 1; i < c.size(); ++i) m += psy::voicelead::movement (c[i].data(), (int) c[i].size(), c[i - 1].data(), (int) c[i - 1].size()); return m; };
        auto mean = [] (const std::vector<std::vector<int>>& c) { double t = 0; int n = 0; for (auto& x : c) for (int v : x) { t += v; ++n; } return n ? t / n : 0.0; };
        std::vector<std::vector<int>> std0, smart, dark, bright;
        playChords (0, 0.5f, std0);
        const auto exp1 = playChords (psy::chordplus::VSmart, 0.5f, smart);
        playChords (psy::chordplus::VSmart, 0.0f, dark);
        playChords (psy::chordplus::VSmart, 1.0f, bright);
        bool pcsSame = std0.size() == smart.size() && smart.size() >= 8;
        for (size_t i = 0; pcsSame && i < smart.size(); ++i)
        {
            std::set<int> a, b; for (int n : std0[i]) a.insert (n % 12); for (int n : smart[i]) b.insert (n % 12);
            pcsSame = a == b;
        }
        std::printf ("      Voicing Intelligent: %zu Akkorde, Bewegung %d HT (Standard %d), Mitte dunkel %.1f / hell %.1f\n",
                     smart.size(), movement (smart), movement (std0), mean (dark), mean (bright));
        if (std::getenv ("FK_DEBUG")) { for (auto* c : { &std0, &smart }) { for (auto& x : *c) { std::printf ("["); for (int v : x) std::printf ("%d ", v); std::printf ("] "); } std::printf ("\n"); } std::printf ("exp: "); for (int v : exp1) std::printf ("%d ", v); std::printf ("\n"); }
        check (pcsSame, "Voicing Intelligent: gleiche Akkordtoene wie Standard");
        check (movement (smart) <= movement (std0), "Voicing Intelligent: nicht mehr Bewegung als die Standard-Stimmfuehrung");
        check (mean (bright) - mean (dark) >= 8.0, "Voicing Intelligent: Farbe hell liegt deutlich hoeher als dunkel");
        // Live = Export: Akkord 2 der zweiten Runde wie im Export-Weg (smartChordNotes)
        // 11.12.: der erste Akkord klingt jetzt sofort mit der Taste (vorher blieb er stumm) -> derselbe Akkord der 2. Runde steht eine Stelle später
        check (smart.size() > 6 && smart[6] == exp1, "Voicing Intelligent: live (2. Runde) = Export/Ziehen");
    }
    // ---------------- Akkordfolge wie in Ableton: Transport steht, Taste E3 drücken/loslassen, Blockgrößen 64..1024 ----------------
    {
        const int nr = (int) psy::harmony::rhythmNames().size();
        int bad = 0;
        for (int variant = 0; variant < 5; ++variant)
        for (int bs : { 64, 128, 256, 512, 1024 })
            for (int rh = 0; rh < nr; ++rh)
                for (int playing = 0; playing < 2; ++playing)
                {
                    FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); p.prepareToPlay (48000.0, bs);
                    juce::Random::getSystemRandom().setSeed (20261210);
                    TestPlayHead ph; ph.bpm = 180.0; ph.sr = 48000.0; ph.playing = playing == 1; ph.samples = 4704000; p.setPlayHead (&ph);
                    p.setParamIndex ("root", 0); p.setParamIndex ("scale", 14);   // C Ungarisch Moll
                    p.setParamIndex ("module", FractalKeysProcessor::ModChords);
                    p.setProgression ({ { 0, true }, { 2, false }, { 3, false }, { 10, false } });
                    p.setParamIndex ("progRhythm", rh);
                    setFloat (p, "progThru", 0.0f);
                    if (variant == 1)   // Einstellungen aus den Aufnahmen von Lucas
                    {
                        setFloat (p, "progTension", 0.3f); setFloat (p, "progChaos", 0.1f);
                        p.setParamIndex ("progVoicing", psy::chordplus::VSmart);
                        p.setParamIndex ("progLenMode", 2); setFloat (p, "progLenRand", 0.0f); setFloat (p, "progLenVary", 1.0f);
                        setFloat (p, "progColor", 0.1f); setFloat (p, "progCourage", 0.25f);
                    }
                    if (variant == 2) setFloat (p, "progStrum", 0.5f);
                    if (variant == 4) { setFloat (p, "progTension", 0.3f); setFloat (p, "progChaos", 0.1f); p.setParamIndex ("progVoicing", psy::chordplus::VSmart); setFloat (p, "progStrum", 0.5f); }
                    juce::AudioBuffer<float> buf (2, bs);
                    std::map<int, int> snd; int ons = 0;
                    const int blocks = 48000 * 6 / bs;
                    for (int b = 0; b < blocks; ++b)
                    {
                        juce::MidiBuffer midi;
                        if (variant < 3)
                        {
                            if (b == blocks / 10) midi.addEvent (on (52), bs / 3);
                            if (b == blocks / 2) midi.addEvent (off (52), bs / 2);
                        }
                        else
                        {
                            // Tippen wie auf der Computer-Tastatur: überlappende Tasten, schnelle Wiederholung, Loslassen in anderer Reihenfolge
                            const int t = b * bs;   // Samples
                            auto at = [&] (int smp, const juce::MidiMessage& m) { if (smp >= t && smp < t + bs) midi.addEvent (m, smp - t); };
                            const int u = 48000 / 8;
                            at (2 * u, on (52)); at (3 * u, on (53)); at (4 * u, off (52)); at (5 * u, on (55)); at (6 * u, off (53));
                            at (6 * u + 10, on (52)); at (6 * u + 200, off (52)); at (7 * u, on (52)); at (9 * u, off (55)); at (10 * u, off (52));
                            at (12 * u, on (57)); at (12 * u + 1, on (52)); at (13 * u, off (57)); at (13 * u + 1, off (52));
                            at (20 * u, on (52)); at (20 * u + 64, off (52)); at (21 * u, on (52)); at (27 * u, off (52));
                        }
                        p.processBlock (buf, midi);
                        for (const auto meta : midi)
                        {
                            const auto m = meta.getMessage();
                            if (m.isNoteOn()) { ++snd[m.getNoteNumber()]; ++ons; }
                            else if (m.isNoteOff() && snd[m.getNoteNumber()] > 0) --snd[m.getNoteNumber()];
                        }
                        if (playing == 1) ph.samples += bs;   // steht der Transport, bleibt die Position stehen (wie Live)
                    }
                    int hanging = 0; for (auto& kv : snd) hanging += kv.second;
                    if (hanging != 0 || ons == 0)
                    {
                        ++bad;
                        if (bad <= 12) std::printf ("      Variante %d Block %4d Rhythmus %2d %-26s Transport %s: %d Noten, %d haengend\n", variant, bs, rh,
                                                    psy::harmony::rhythmNames()[(size_t) rh], playing ? "laeuft" : "steht", ons, hanging);
                    }
                    p.setPlayHead (nullptr);
                }
        check (bad == 0, "Akkordfolge wie in Ableton (Transport steht/laeuft, Bloecke 64..1024, alle Rhythmen): jede Note hat ein Note-Off");
    }
    // ---------------- MELODIE · IDEEN: Vorhören = genau die gewählte Idee (+ Akkorde), Loslassen beendet ----------------
    {
        FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (p);
        TestPlayHead ph; ph.bpm = 120.0; ph.sr = 48000.0; p.setPlayHead (&ph);
        p.setParamIndex ("root", 9); p.setParamIndex ("scale", 1);
        p.setProgression ({ { 9, true }, { 5, false }, { 0, false }, { 7, false } });
        p.setParamIndex ("module", FractalKeysProcessor::ModMelody);
        p.ideasGenerate();
        p.ideasSelect (2);
        setFloat (p, "ideaPlay", 1.0f); setFloat (p, "ideaChords", 0.0f);
        juce::AudioBuffer<float> buf (2, 512);
        const double bpb = 512.0 / 48000.0 * 120.0 / 60.0;
        const auto& idea = p.ideas[2];
        std::vector<std::pair<double, int>> got; std::map<int, int> snd; double startBeat = -1.0;
        const int blocks = (int) std::ceil (idea.lengthBeats / bpb) + 40;
        for (int b = 0; b < blocks + 200; ++b)
        {
            juce::MidiBuffer midi;
            if (b == 10) { midi.addEvent (on (57), 0); startBeat = b * bpb; }
            if (b == blocks) midi.addEvent (off (57), 0);
            p.processBlock (buf, midi);
            for (const auto meta : midi)
            {
                const auto m = meta.getMessage();
                if (m.isNoteOn()) { got.push_back ({ b * bpb + meta.samplePosition / 512.0 * bpb - startBeat, m.getNoteNumber() }); ++snd[m.getNoteNumber()]; }
                else if (m.isNoteOff() && snd[m.getNoteNumber()] > 0) --snd[m.getNoteNumber()];
            }
            ph.samples += 512;
        }
        p.setPlayHead (nullptr);
        bool same = got.size() >= idea.notes.size();
        for (size_t i = 0; same && i < idea.notes.size(); ++i)
            same = got[i].second == idea.notes[i].pitch && std::abs (got[i].first - idea.notes[i].start) < 0.03;
        int hanging = 0; for (auto& kv : snd) hanging += kv.second;
        bool keyHeard = false; for (auto& gnt : got) keyHeard |= gnt.second == 57 && false;
        std::printf ("      Ideen-Vorhoeren: %zu Noten der Idee, %zu gespielt bis Loslassen, haengend %d\n", idea.notes.size(), got.size(), hanging);
        check (same, "Ideen vorhoeren: gehaltene Taste spielt genau die gewaehlte Idee (Ton und Zeit)");
        check (hanging == 0, "Ideen vorhoeren: nach dem Loslassen klingt nichts nach");
        (void) keyHeard;
        // mit Akkorden: zusätzliche Akkordtöne am Anfang jedes Akkords
        FractalKeysProcessor q; q.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (q);
        TestPlayHead qh; qh.bpm = 120.0; qh.sr = 48000.0; q.setPlayHead (&qh);
        q.setProgression ({ { 9, true }, { 5, false }, { 0, false }, { 7, false } });
        q.setParamIndex ("module", FractalKeysProcessor::ModMelody);
        q.ideasGenerate();
        setFloat (q, "ideaPlay", 1.0f); setFloat (q, "ideaChords", 1.0f);
        int onsQ = 0;
        for (int b = 0; b < blocks; ++b)
        {
            juce::MidiBuffer midi;
            if (b == 10) midi.addEvent (on (57), 0);
            q.processBlock (buf, midi);
            for (const auto meta : midi) onsQ += meta.getMessage().isNoteOn() ? 1 : 0;
            qh.samples += 512;
        }
        q.setPlayHead (nullptr);
        check (onsQ >= (int) q.ideas[0].notes.size() + 4 * 3, "Ideen vorhoeren mit Akkorden: Melodie + Akkorde (je Akkord mind. 3 Toene)");
        // ziehen: MIDI-Datei mit Melodie (und Akkorden)
        const auto f = q.ideasWriteMidi (0, true);
        juce::MidiFile mf; int tracks = 0;
        if (juce::FileInputStream in (f); in.openedOk() && mf.readFrom (in)) tracks = mf.getNumTracks();
        check (f.existsAsFile() && tracks >= 2, "Idee in die DAW ziehen: MIDI-Datei mit Melodie- und Akkord-Spur");
    }
    // ---------------- KOSMOS · GEOMETRIE: Taste halten spielt die Phrase, Taste = Grundton, Loslassen beendet ----------------
    {
        FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (p);
        TestPlayHead ph; ph.bpm = 140.0; ph.sr = 48000.0; p.setPlayHead (&ph);
        p.setParamIndex ("module", FractalKeysProcessor::ModKosmos);
        setFloat (p, "kosmosOn", 1.0f);
        p.gsLines = { { {}, 7 }, { {}, 5 } };   // Quinten, dann Quarten ab dem Zentrum
        p.gsRebuild();
        const auto ref = p.gsNotes;
        setFloat (p, "gsPlay", 1.0f);
        juce::AudioBuffer<float> buf (2, 256);
        const double bpb = 256.0 / 48000.0 * 140.0 / 60.0;
        std::vector<std::pair<double, int>> got; std::map<int, int> snd; double startBeat = -1.0;
        const int blocks = (int) std::ceil (p.gsLength / bpb) + 8;
        for (int b = 0; b < blocks + 300; ++b)
        {
            juce::MidiBuffer midi;
            if (b == 5) { midi.addEvent (on (62), 0); startBeat = b * bpb; }   // D4: zwei Halbtöne über C4
            if (b == blocks) midi.addEvent (off (62), 0);
            p.processBlock (buf, midi);
            for (const auto meta : midi)
            {
                const auto m = meta.getMessage();
                if (m.isNoteOn()) { got.push_back ({ b * bpb + meta.samplePosition / 256.0 * bpb - startBeat, m.getNoteNumber() }); ++snd[m.getNoteNumber()]; }
                else if (m.isNoteOff() && snd[m.getNoteNumber()] > 0) --snd[m.getNoteNumber()];
            }
            ph.samples += 256;
        }
        p.setPlayHead (nullptr);
        bool same = got.size() >= ref.size() && ! ref.empty();
        for (size_t i = 0; same && i < ref.size(); ++i)
            same = got[i].second == ref[i].pitch + 2 && std::abs (got[i].first - ref[i].start) < 0.03;
        int hanging = 0; for (auto& kv : snd) hanging += kv.second;
        bool keyHeard = false; for (auto& gp : got) keyHeard |= gp.second == 62 && false;
        std::printf ("      Geometrie: %zu Noten der Phrase, %zu gespielt, haengend %d\n", ref.size(), got.size(), hanging);
        check (same, "Geometrie: gehaltene Taste spielt die Phrase ton- und zeitgenau, transponiert auf die Taste");
        check (hanging == 0, "Geometrie: nach dem Loslassen klingt nichts nach");
        (void) keyHeard;
        const auto f = p.gsWriteMidi();
        juce::MidiFile mf; int notes = 0;
        if (juce::FileInputStream in (f); in.openedOk() && mf.readFrom (in))
            for (int t = 0; t < mf.getNumTracks(); ++t) for (auto* ev : *mf.getTrack (t)) notes += ev->message.isNoteOn() ? 1 : 0;
        check (notes == (int) ref.size(), "Geometrie in die DAW ziehen: MIDI-Datei mit allen Tönen der Phrase");
        // aus: KOSMOS verhält sich wie bisher (Geometrie greift nicht ein)
        FractalKeysProcessor q; q.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (q);
        check (! q.flag ("gsPlay"), "Geometrie ist standardmaessig aus");
        // Melodie-Engine: interpretiert die Geometrie-Phrase (gleiche Anzahl Töne, gleicher Rhythmus)
        q.setProgression ({ { 9, true }, { 5, false }, { 0, false }, { 7, false } });
        q.gsLines = { { {}, 1 } };
        q.gsRebuild();
        const auto raw = q.gsNotes;
        setFloat (q, "gsMelEng", 1.0f); setFloat (q, "meIntel", 1.0f);
        q.gsRebuild();
        bool rhythm = raw.size() == q.gsNotes.size() && ! raw.empty();
        int diff = 0;
        for (size_t i = 0; rhythm && i < raw.size(); ++i) { rhythm = std::abs (raw[i].start - q.gsNotes[i].start) < 1e-6; diff += raw[i].pitch != q.gsNotes[i].pitch; }
        std::printf ("      Geometrie + Melodie-Engine: %d von %zu Toenen veraendert (%s)\n", diff, raw.size(), q.gsInfo.toRawUTF8());
        check (rhythm, "Geometrie + Melodie-Engine: gleiche Töne an gleicher Stelle, Tonhöhen interpretiert");
    }
    // ---------------- AKKORDE · IDEEN: Übernehmen = Akkordfolge, Export mit Bass, Orgelpunkt klingt ----------------
    {
        FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (p);
        p.setParamIndex ("root", 6);
        p.cGenerate();
        check (p.cIdeas.size() == 4 && ! p.cIdeas[0].chords.empty(), "Akkord-Ideen: 4 Folgen erzeugt");
        p.cSelect (1, false);
        const auto want = p.cIdeas[1].chords;
        p.cApply();
        const auto got = p.getProgression();
        bool same = got.size() == want.size();
        for (size_t i = 0; same && i < got.size(); ++i) same = got[i].sameHarmony (want[i]) && got[i].bass == want[i].bass;
        check (same, "Akkord-Ideen: ÜBERNEHMEN macht die gewählte Folge zur Akkordfolge (inkl. Orgelpunkt-Bass)");
        const auto f = p.cWriteMidi (1);
        juce::MidiFile mf; int tracks = 0, bassNotes = 0;
        if (juce::FileInputStream in (f); in.openedOk() && mf.readFrom (in))
        {
            tracks = mf.getNumTracks();
            for (int t = 0; t < tracks; ++t) for (auto* ev : *mf.getTrack (t)) if (ev->message.isNoteOn() && ev->message.getNoteNumber() < 48) ++bassNotes;
        }
        check (tracks >= 2 && bassNotes == (int) want.size(), "Akkord-Ideen: Ziehen in die DAW mit Akkord- und Bass-Spur");
        // Zustand speichern/laden
        juce::MemoryBlock mb; p.getStateInformation (mb);
        FractalKeysProcessor q; q.apvts.getRawParameterValue ("vel100")->store (0.0f); q.setStateInformation (mb.getData(), (int) mb.getSize());
        bool restored = q.cIdeas.size() == 4;
        for (size_t i = 0; restored && i < 4; ++i) restored = q.cIdeas[i].entries == p.cIdeas[i].entries;
        check (restored, "Akkord-Ideen: werden mit dem Projekt gespeichert und geladen");
    }
    // ---------------- 26.12.: Akkordseite – Tasten-Verhalten (Folge spielt / Taste transponiert / Jede Taste = ein Akkord) ----------------
    {
        auto pcsOf = [&] (int keyMode, int note, std::vector<psy::Chord> prog, int blocks)
        {
            FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (p);
            p.setParamIndex ("root", 6);
            p.setParamIndex ("module", FractalKeysProcessor::ModChords);
            p.setParamIndex ("progKeys", keyMode);
            p.setProgression (prog);
            MidiRun r (p);
            r.block ({ on (note) }); r.run (blocks);
            auto notes = r.onNotes;
            r.block ({ off (note) }); r.run (400);
            return std::make_tuple (notes, r.sounding.empty());
        };
        const std::vector<psy::Chord> pr { { 6, true }, { 7, false } };
        const auto [a66, ca] = pcsOf (0, 66, pr, 60);
        const auto [a60, cb] = pcsOf (0, 60, pr, 60);
        const auto [a31, cc] = pcsOf (0, 31, pr, 60);
        check (! a66.empty() && a66 == a60 && a66 == a31 && ca && cb && cc, "Akkorde, Tasten = Folge spielt: jede Taste (F#3, C3, G1) spielt genau dieselben Toene");
        const auto [t66, cd] = pcsOf (1, 66, pr, 60);
        const auto [t60, ce] = pcsOf (1, 60, pr, 60);
        bool shifted = t66.size() == t60.size() && ! t66.empty();
        {   // gleiche Harmonie (Tonklassen), aber tiefere Lage – so war es bis 24.12.
            std::set<int> p66, p60; int s66 = 0, s60 = 0;
            for (int n : t66) { p66.insert (n % 12); s66 += n; }
            for (int n : t60) { p60.insert (n % 12); s60 += n; }
            shifted = shifted && p66 == p60 && s60 < s66;
        }
        check (shifted && t66 == a66 && cd && ce, "Akkorde, Tasten = Taste bestimmt die Lage (wie bisher): C3 spielt dieselben Akkorde tiefer als F#3");
    }
    {
        FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (p);
        p.setParamIndex ("root", 6);
        p.setParamIndex ("module", FractalKeysProcessor::ModChords);
        p.setParamIndex ("progKeys", 2);
        p.setProgression ({});
        const auto key = p.currentKey();
        auto inScale = [&] (const std::vector<int>& v) { for (int n : v) if (key.degreeToNote (key.nearestDegree (n)) != n) return false; return ! v.empty(); };
        MidiRun r (p);
        r.block ({ on (66) }); r.run (30);
        const auto first = r.onNotes;
        check (first.size() >= 3 && inScale (first), "Akkorde, Jede Taste = ein Akkord: Taste klingt sofort als Akkord der Skala (auch ohne Folge)");
        r.reset();
        r.block ({ on (69) }); r.run (30);   // zweite Taste dazu: neuer Akkord, der alte endet
        const auto second = r.onNotes;
        std::set<int> want (second.begin(), second.end());
        check (second.size() >= 3 && inScale (second) && second != first && r.sounding == want, "Jede Taste = ein Akkord: neue Taste = neuer Akkord, der alte ist beendet");
        r.reset();
        r.block ({ off (69) }); r.run (30);   // letzte Taste los, erste noch gehalten: zurueck zum ersten Akkord
        std::set<int> pcA, pcB; for (int n : first) pcA.insert (n % 12); for (int n : r.onNotes) pcB.insert (n % 12);
        check (pcA == pcB, "Jede Taste = ein Akkord: Taste loslassen -> Akkord der noch gehaltenen Taste");
        r.block ({ off (66) }); r.run (400);
        check (r.sounding.empty(), "Jede Taste = ein Akkord: alle Tasten los -> nichts klingt weiter");
        // schwarze und weisse Tasten, tiefe und hohe: immer in der Skala
        bool allIn = true; int played = 0;
        for (int n = 40; n <= 84; ++n)
        {
            r.reset();
            r.block ({ on (n) }); r.run (6);
            if (! inScale (r.onNotes)) { std::printf ("      Taste %d: ", n); for (int x : r.onNotes) std::printf ("%d ", x); std::printf ("\n"); }
            allIn = allIn && inScale (r.onNotes); played += (int) r.onNotes.size();
            r.block ({ off (n) }); r.run (30);
        }
        std::printf ("      alle Tasten: %d Toene, in Skala %d, klingend %d\n", played, (int) allIn, (int) r.sounding.size());
        check (allIn && played > 100 && r.sounding.empty(), "Jede Taste = ein Akkord: alle Tasten von E1 bis C5 spielen nur Toene der Skala");
        // mit Rhythmus (Trance-Gate): mehrere Anschlaege pro Akkord, Note-Off sauber
        p.setParamIndex ("progRhythm", 2);
        r.reset();
        r.block ({ on (66) }); r.run (120);
        const int gateOns = r.ons;
        r.block ({ off (66) }); r.run (400);
        check (gateOns > (int) first.size() * 2 && r.sounding.empty(), "Jede Taste = ein Akkord: der gewaehlte Rhythmus laeuft auf dem Akkord, Note-Off sauber");
    }
    {   // Jede Taste = ein Akkord / Folge spielt: wildes Spielen (Zufall), alle Rhythmen – nichts hängt, nichts stapelt sich
        int hanging = 0, pileUp = 0, silent = 0;
        for (int keyMode : { 0, 2 })
            for (int rhythm : { 0, 1, 2, 5, 8, 12 })
            {
                FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); fresh (p);
                p.setParamIndex ("root", 6);
                p.setParamIndex ("module", FractalKeysProcessor::ModChords);
                p.setParamIndex ("progKeys", keyMode);
                p.setParamIndex ("progRhythm", rhythm);
                p.setProgression ({ { 6, true }, { 7, false }, { 2, false }, { 1, false } });
                MidiRun r (p);
                uint32_t rs = 777u + (uint32_t) (keyMode * 31 + rhythm);
                std::set<int> down;
                for (int b = 0; b < 1500; ++b)
                {
                    std::vector<juce::MidiMessage> ev;
                    rs = rs * 1664525u + 1013904223u;
                    if ((rs >> 24) % 9u == 0u)
                    {
                        const int key = 48 + (int) ((rs >> 8) % 30u);
                        if (down.count (key)) { ev.push_back (off (key)); down.erase (key); }
                        else if (down.size() < 3) { ev.push_back (on (key)); down.insert (key); }
                    }
                    r.block (ev);
                    if (r.sounding.size() > 12) ++pileUp;
                }
                if (r.ons < 20) ++silent;
                std::vector<juce::MidiMessage> rel; for (int k : down) rel.push_back (off (k));
                r.block (rel); r.run (40);
                if (! r.sounding.empty()) ++hanging;
            }
        check (hanging == 0 && pileUp == 0 && silent == 0, "Akkordseite wild gespielt (2 Tasten-Arten x 6 Rhythmen, Zufall): nichts haengt, nie mehr als 12 Toene gleichzeitig, es klingt immer");
    }
    {   // Projekt von vor dem 26.12. (ohne den neuen Schalter): lädt mit „Folge spielt“ – der gemeldete Fehler ist auch dort behoben
        FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f);
        check (p.param ("progKeys") == 0, "Akkorde, Tasten: neues Projekt startet mit 'Folge spielt'");
        juce::MemoryBlock mb; p.getStateInformation (mb);
        auto xml = juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize());
        bool removed = false;
        if (xml != nullptr)
            for (auto* e = xml->getFirstChildElement(); e != nullptr; e = e->getNextElement())
                if (e->getStringAttribute ("id") == "progKeys") { xml->removeChildElement (e, true); removed = true; break; }
        juce::MemoryBlock mb2; if (xml != nullptr) juce::AudioProcessor::copyXmlToBinary (*xml, mb2);
        FractalKeysProcessor q; q.setStateInformation (mb2.getData(), (int) mb2.getSize());
        FractalKeysProcessor q2; q2.setParamIndex ("progKeys", 2);
        juce::MemoryBlock mb3; q2.getStateInformation (mb3);
        FractalKeysProcessor q3; q3.setStateInformation (mb3.getData(), (int) mb3.getSize());
        check (removed && q.param ("progKeys") == 0 && q3.param ("progKeys") == 2, "Akkorde, Tasten: aelteres Projekt laedt 'Folge spielt', ein gewaehlter Wert wird gespeichert und geladen");
    }
    // ---------------- 26.12.: GENERATOR – Tonhöhen-Kurve, Ton-Würfel, Zauberwürfel, Live-Memory ----------------
    {
        auto pp = std::make_unique<FractalKeysProcessor>(); auto& p = *pp; fresh (p);
        p.setParamIndex ("mode", 2); p.setParamIndex ("cat", 0);
        p.dice();
        auto rhythmOf = [] (const psy::Pattern& q) { std::vector<int> r; for (int i = 0; i < q.length(); ++i) if (q.steps[(size_t) i].on) r.push_back (i); return r; };
        auto rising = [] (const psy::Pattern& q) { int prev = -1000; for (auto& st : q.steps) if (st.on) { if (st.degree < prev) return false; prev = st.degree; } return true; };
        const auto before = p.getPattern();
        p.setPitchCurveOn (true);
        check (rhythmOf (p.getPattern()) == rhythmOf (before) && p.flag ("pcOn"), "Kurve einschalten: der Rhythmus bleibt, die Kurve ist an");
        p.setPitchCurve (psy::pitchcurve::shape (1, 9), true);
        const auto up = p.getPattern();
        int lo = 1000, hi = -1000; for (auto& st : up.steps) if (st.on) { lo = std::min (lo, st.degree); hi = std::max (hi, st.degree); }
        check (rising (up) && rhythmOf (up) == rhythmOf (before) && lo == p.pcLowest() && hi > lo + 3, "Kurve aufwaerts: Toene steigen vom tiefsten Ton an, Rhythmus unveraendert");
        p.setPitchCurve (psy::pitchcurve::flat (0.0f, 9), true);
        bool allLow = true; for (auto& st : p.getPattern().steps) if (st.on && st.degree != p.pcLowest()) allLow = false;
        check (allLow, "Kurve flach unten: nur der tiefste Ton");
        p.setPitchCurve (psy::pitchcurve::shape (1, 9), true);
        bool diceFollows = true; int rhythmChanged = 0;
        for (int i = 0; i < 6; ++i) { p.dice(); if (! rising (p.getPattern())) diceFollows = false; if (rhythmOf (p.getPattern()) != rhythmOf (up)) ++rhythmChanged; }
        check (diceFollows && rhythmChanged >= 3, "Kurve an + Wuerfeln: neuer Rhythmus, die Toene folgen weiter der Kurve");
        const auto afterDice = p.getPattern();
        p.setPitchCurve (psy::pitchcurve::shape (2, 9), true);
        p.historyBack();
        bool undone = p.getPattern().length() == afterDice.length();
        for (int i = 0; undone && i < afterDice.length(); ++i) undone = p.getPattern().steps[(size_t) i].degree == afterDice.steps[(size_t) i].degree && p.getPattern().steps[(size_t) i].on == afterDice.steps[(size_t) i].on;
        check (undone, "Kurve: Rueckgaengig holt genau das vorige Pattern zurueck");
        juce::MemoryBlock mb; p.getStateInformation (mb);
        auto qq = std::make_unique<FractalKeysProcessor>(); qq->setStateInformation (mb.getData(), (int) mb.getSize());
        check (qq->flag ("pcOn") && qq->pitchCurve() == p.pitchCurve() && rhythmOf (qq->getPattern()) == rhythmOf (p.getPattern()), "Kurve: wird mit dem Projekt gespeichert und geladen");
        const auto keep = p.getPattern();
        p.setPitchCurveOn (false);
        bool same = true; for (int i = 0; i < keep.length(); ++i) if (p.getPattern().steps[(size_t) i].degree != keep.steps[(size_t) i].degree) same = false;
        check (same && ! p.flag ("pcOn"), "Kurve ausschalten: das Pattern bleibt, wie es ist");
    }
    {
        auto pp = std::make_unique<FractalKeysProcessor>(); auto& p = *pp; fresh (p);
        p.setParamIndex ("mode", 2); p.setParamIndex ("cat", 0);
        p.setParamIndex ("genTone", 0);   // Tonvorrat „Grundton“: hier änderte „Nur Töne“ vorher nichts
        p.dice();
        bool allModes = true, rhythmKept = true;
        for (int mode = 0; mode < 3; ++mode)
        {
            p.setParamIndex ("toneDice", mode);
            const auto a = p.getPattern();
            p.diceTones();
            const auto b = p.getPattern();
            int diff = 0;
            for (int i = 0; i < a.length() && i < b.length(); ++i)
            {
                if (a.steps[(size_t) i].on != b.steps[(size_t) i].on) rhythmKept = false;
                if (a.steps[(size_t) i].on && (a.steps[(size_t) i].degree != b.steps[(size_t) i].degree || a.steps[(size_t) i].chroma != b.steps[(size_t) i].chroma)) ++diff;
            }
            if (diff < 1) allModes = false;
        }
        check (allModes && rhythmKept, "Ton-Wuerfel im LEAD mit Tonvorrat 'Grundton': Skala, Oktaven und Halbtoene aendern jeweils Noten, der Rhythmus bleibt");
        p.setParamIndex ("toneDice", 1);
        p.setParamIndex ("genTone", 0); p.dice();
        const int n = p.currentKey().size();
        const auto a = p.getPattern(); p.diceTones(); const auto b = p.getPattern();
        bool octOnly = true; for (int i = 0; i < a.length(); ++i) if (a.steps[(size_t) i].on && (b.steps[(size_t) i].degree - a.steps[(size_t) i].degree) % n != 0) octOnly = false;
        check (octOnly, "Ton-Wuerfel 'Nur Oktaven': jede Note bleibt derselbe Ton, nur die Lage wechselt");
    }
    {
        auto pp = std::make_unique<FractalKeysProcessor>(); auto& p = *pp; fresh (p);
        p.setParamIndex ("mode", 2); p.setParamIndex ("cat", 0); p.setParamIndex ("genLevel", 4);
        p.dice();
        const auto orig = p.getPattern();
        auto eq = [] (const psy::Pattern& a, const psy::Pattern& b)
        {
            if (a.length() != b.length()) return false;
            for (int i = 0; i < a.length(); ++i) if (a.steps[(size_t) i].on != b.steps[(size_t) i].on || (a.steps[(size_t) i].on && a.steps[(size_t) i].degree != b.steps[(size_t) i].degree)) return false;
            return true;
        };
        auto ons = [] (const psy::Pattern& a) { int c = 0; for (auto& st : a.steps) if (st.on) ++c; return c; };
        p.cubeTurn (psy::cube::R * 2);
        const bool changed = ! eq (p.getPattern(), orig) && ons (p.getPattern()) == ons (orig) && p.cubeMoveCount() == 1;
        for (int i = 0; i < 3; ++i) p.cubeTurn (psy::cube::R * 2);
        check (changed && eq (p.getPattern(), orig) && p.cubeMoveCount() == 0, "Zauberwuerfel: eine Drehung veraendert das Pattern (keine Note geht verloren), viermal dieselbe = Original");
        p.cubeScramble (3);
        const bool scrambled = p.cubeMoveCount() > 0;
        juce::MemoryBlock mb; p.getStateInformation (mb);
        auto qq = std::make_unique<FractalKeysProcessor>(); qq->setStateInformation (mb.getData(), (int) mb.getSize());
        const bool loaded = qq->cubeMoveCount() == p.cubeMoveCount() && eq (qq->getPattern(), p.getPattern());
        qq->cubeSolve();
        check (scrambled && loaded && eq (qq->getPattern(), orig), "Zauberwuerfel: Zustand wird mit dem Projekt gespeichert; LOESEN nach dem Laden holt das Original");
        p.cubeBack(); p.cubeBack(); p.cubeBack(); p.cubeBack();
        check (eq (p.getPattern(), orig) && p.cubeMoveCount() == 0, "Zauberwuerfel: ZURUECK dreht Schritt fuer Schritt bis zum Original");
        p.cubeTurn (psy::cube::F * 2);
        p.dice();
        check (p.cubeMoveCount() == 0 && p.cubeState().solved(), "Zauberwuerfel: neu gewuerfelt = das neue Pattern ist das Original, der Wuerfel ist wieder geloest");
    }
    {   // Live-Memory: 14 Takte Pattern spielen, die letzten 8 Takte als Clip
        auto pp = std::make_unique<FractalKeysProcessor>(); auto& p = *pp; p.prepareToPlay (48000.0, 512);
        p.setParamIndex ("mode", 2); p.setParamIndex ("cat", 0); p.dice();
        setFloat (p, "patAuto", 1.0f);
        TestPlayHead ph; ph.bpm = 120.0; p.setPlayHead (&ph);
        int onsLast8 = 0;
        const int blocksPerBar = 187, total = 14 * 96000 / 512;   // 2 s pro Takt bei 120 BPM
        (void) blocksPerBar;
        for (int b = 0; b < total; ++b)
        {
            juce::AudioBuffer<float> buf (2, 512); juce::MidiBuffer midi;
            p.processBlock (buf, midi);
            for (const auto meta : midi)
                if (meta.getMessage().isNoteOn())
                {
                    const double beat = ((double) ph.samples + meta.samplePosition) / 24000.0;
                    if (beat >= 24.0 - 1.0e-6 && beat < 56.0 - 1.0e-6) ++onsLast8;
                }
            ph.samples += 512;
        }
        p.setParamIndex ("memBars", 2);
        const auto notes = p.memoryNotes (8);
        bool inside = true; for (auto& nn : notes) if (nn.start < -1.0e-6 || nn.start + nn.length > 32.0 + 1.0e-6) inside = false;
        std::printf ("      Live-Memory: %d Noten im Ausschnitt, erwartet %d\n", (int) notes.size(), onsLast8);
        check (onsLast8 > 20 && (int) notes.size() == onsLast8 && inside, "Live-Memory: die letzten 8 Takte enthalten genau die gespielten Noten, nichts ragt hinaus");
        const auto f = p.writeMemoryMidiFile();
        juce::MidiFile mf; int fileOns = 0; double lastTick = 0.0;
        if (f.existsAsFile()) { juce::FileInputStream in (f); if (in.openedOk() && mf.readFrom (in)) for (int t = 0; t < mf.getNumTracks(); ++t) for (auto* ev : *mf.getTrack (t)) { if (ev->message.isNoteOn()) ++fileOns; if (ev->message.isNoteOff()) lastTick = std::max (lastTick, ev->message.getTimeStamp()); } }
        check (f.existsAsFile() && fileOns == onsLast8 && lastTick <= 32.0 * 960.0 + 1.0, "Live-Memory: der MIDI-Clip enthaelt dieselben Noten und ist hoechstens 8 Takte lang");
        p.setParamIndex ("memBars", 0);
        check ((int) p.memoryNotes (p.memoryBars()).size() < onsLast8 / 2 && p.memoryBars() == 2, "Live-Memory: 2 Takte gewaehlt = entsprechend weniger Noten");
        p.clearMemory();
        check (p.memoryNotes (8).empty() && ! p.writeMemoryMidiFile().existsAsFile(), "Live-Memory: nach dem Leeren gibt es keinen Clip");
        p.setPlayHead (nullptr);
    }
    std::printf ("MIDI-Tests gesamt: %s (%d Fehler)\n", fails == 0 ? "alle bestanden" : "FEHLER", fails);
    return fails;
}




// ---------------- Plattform-Check: FractalKeysSnapshot --platform (Phase 0.5) ----------------
// Feste Erwartungswerte des plattformfesten Zufalls (tests/rng_test.cpp). Muss auf Windows und Mac gleich sein.
static int runPlatformCheck()
{
    using namespace psy::rng;
    const bool ok = hash ({ 1, PTest, 0, 0 }) == 6627826472578838230ull
                 && hash ({ 42, PMelodyPick, 960, 3 }) == 730955931879470608ull
                 && range ({ 7, PMutatePitch, 12, 0 }, -7, 7) == 2
                 && derive (123456789ull, 2) == 16830333785820693228ull;
    std::printf ("PLATFORM: Rng.h %s\n", ok ? "identisch mit den Erwartungswerten" : "ABWEICHUNG");
    return ok ? 0 : 1;
}

// ---------------- Hörtest-Paket: FractalKeysSnapshot --hoertest <Ordner> ----------------
// Schreibt MIDI-Dateien zum direkten Vergleich in der DAW (gleicher Eingang, verschiedene Einstellungen).
// Nur Werkzeug: ändert nichts am Plugin. Alles bei 140 BPM, 960 Ticks pro Viertel, Kanal 1.
namespace hoer
{
struct In { double beat; int note; bool on; };
static void writeMid (const juce::File& f, const std::vector<std::pair<double, juce::MidiMessage>>& ev)
{
    juce::MidiMessageSequence seq;
    seq.addEvent (juce::MidiMessage::tempoMetaEvent (60000000 / 140), 0.0);
    for (auto& e : ev) { auto m = e.second; m.setChannel (1); seq.addEvent (m, std::round (e.first * 960.0)); }
    seq.updateMatchedPairs();
    juce::MidiFile mf; mf.setTicksPerQuarterNote (960); mf.addTrack (seq);
    f.deleteFile();
    juce::FileOutputStream os (f);
    if (os.openedOk()) mf.writeTo (os);
}
// Prozessor mit Einstellungen laufen lassen, Eingabe-Ereignisse in Schlägen, Ausgabe (Noten) in Schlägen aufzeichnen
static std::vector<std::pair<double, juce::MidiMessage>> capture (const std::function<void (FractalKeysProcessor&)>& setup,
                                                                  const std::vector<In>& input, double beats)
{
    FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); p.prepareToPlay (48000.0, 512);
    TestPlayHead ph; ph.bpm = 140.0; ph.sr = 48000.0; p.setPlayHead (&ph);
    juce::Random::getSystemRandom().setSeed (20261210);
    setup (p);
    juce::AudioBuffer<float> buf (2, 512);
    const double bpb = 512.0 / 48000.0 * 140.0 / 60.0;   // Schläge pro Block
    std::vector<std::pair<double, juce::MidiMessage>> out;
    size_t k = 0;
    const int blocks = (int) std::ceil (beats / bpb) + 40;
    for (int b = 0; b < blocks; ++b)
    {
        juce::MidiBuffer midi;
        const double b0 = b * bpb, b1 = (b + 1) * bpb;
        while (k < input.size() && input[k].beat < b1)
        {
            const int pos = juce::jlimit (0, 511, (int) std::floor ((input[k].beat - b0) / bpb * 512.0));
            midi.addEvent (input[k].on ? juce::MidiMessage::noteOn (1, input[k].note, (juce::uint8) 100) : juce::MidiMessage::noteOff (1, input[k].note), pos);
            ++k;
        }
        p.processBlock (buf, midi);
        for (const auto meta : midi)
        {
            const auto m = meta.getMessage();
            if (m.isNoteOnOrOff()) out.push_back ({ b0 + meta.samplePosition / 512.0 * bpb, m });
        }
        ph.samples += 512;
    }
    p.setPlayHead (nullptr);
    return out;
}
static std::vector<In> notes (const std::vector<std::pair<double, int>>& ns, double len)
{
    std::vector<In> v;
    for (auto& n : ns) { v.push_back ({ n.first, n.second, true }); v.push_back ({ n.first + len, n.second, false }); }
    std::stable_sort (v.begin(), v.end(), [] (const In& a, const In& b) { return a.beat < b.beat || (a.beat == b.beat && ! a.on && b.on); });
    return v;
}
}

static int runHoertest (const juce::String& dirName)
{
    using namespace hoer;
    juce::File dir = juce::File::getCurrentWorkingDirectory().getChildFile (dirName);
    dir.createDirectory();
    juce::String readme;
    readme << "FractalKeys Hoertest-Paket (" << juce::Time::getCurrentTime().toString (true, true) << ")\n"
           << "Alle Dateien 140 BPM. In die DAW ziehen, auf Spuren mit gleichem Klang legen und vergleichen.\n\n";
    auto put = [&] (const char* name, const char* what, const std::vector<std::pair<double, juce::MidiMessage>>& ev)
    {
        writeMid (dir.getChildFile (name), ev);
        int ons = 0; for (auto& e : ev) ons += e.second.isNoteOn() ? 1 : 0;
        readme << name << "  (" << ons << " Noten)\n    " << juce::String::fromUTF8 (what) << "\n";
        std::printf ("HOERTEST: %-44s %4d Noten\n", name, ons);
    };

    // 1) MELODIE: gleiche gespielte Linie (mit ein paar „falschen“ Tönen) über f#m – D – E – C#
    {
        const std::vector<psy::Chord> prog { { 6, true }, { 2, false }, { 4, false }, { 1, false } };
        std::vector<std::pair<double, int>> line;
        static const int seq[] = { 54, 57, 61, 59, 62, 61, 57, 54, 66, 64, 61, 59, 55, 60, 63, 58, 54, 57, 61, 64, 66, 65, 61, 57, 59, 62, 64, 66, 65, 63, 61, 54 };
        for (int i = 0; i < 32; ++i) line.push_back ({ 0.5 * i * 2.0, seq[i] });   // Viertel
        const auto in = notes (line, 0.9);
        {
            std::vector<std::pair<double, juce::MidiMessage>> ev;
            for (auto& e : in) ev.push_back ({ e.beat, e.on ? juce::MidiMessage::noteOn (1, e.note, (juce::uint8) 100) : juce::MidiMessage::noteOff (1, e.note) });
            put ("01_Melodie_Eingabe.mid", "Die gespielte Linie selbst (enthaelt bewusst einige leiterfremde Toene).", ev);
        }
        auto mel = [&] (bool intel, int profile, float strength, float courage)
        {
            return [=] (FractalKeysProcessor& p)
            {
                p.setParamIndex ("module", FractalKeysProcessor::ModMelody); p.setProgression (prog);
                p.setParamIndex ("keymap", 0);
                setFloat (p, "meIntel", intel ? 1.0f : 0.0f); p.setParamIndex ("meProfile", profile);
                setFloat (p, "meStrength", strength); setFloat (p, "meCourage", courage);
            };
        };
        put ("02_Melodie_Phase1_ohne_Intelligenz.mid", "Melodie-Seite wie bisher (Intelligent aus).", capture (mel (false, 1, 0.5f, 0.0f), in, 70));
        put ("03_Melodie_Bewahren.mid", "Intelligent, Bewahren, Eingriff 50 %: nur klare Fehler werden korrigiert.", capture (mel (true, 0, 0.5f, 0.0f), in, 70));
        put ("04_Melodie_Interpretieren.mid", "Intelligent, Interpretieren, Eingriff 50 %.", capture (mel (true, 1, 0.5f, 0.0f), in, 70));
        put ("05_Melodie_Verwandeln.mid", "Intelligent, Verwandeln, Eingriff 75 %.", capture (mel (true, 2, 0.75f, 0.0f), in, 70));
        put ("06_Melodie_Verwandeln_Mut.mid", "Intelligent, Verwandeln, Eingriff 75 %, Mut 60 %.", capture (mel (true, 2, 0.75f, 0.6f), in, 70));
    }
    // 2) AKKORDE (eine Taste = Akkord): gleiche Tastenfolge ohne/mit Stimmführung
    {
        std::vector<std::pair<double, int>> keys;
        static const int ks[] = { 60, 69, 65, 67, 60, 64, 65, 67, 69, 65, 60, 67, 62, 65, 67, 60 };
        for (int i = 0; i < 16; ++i) keys.push_back ({ 4.0 * i, ks[i] });
        const auto in = notes (keys, 3.8);
        auto ch = [] (bool lead) { return [=] (FractalKeysProcessor& p) { p.setParamIndex ("mode", 1); setFloat (p, "arpOn", 0.0f); setFloat (p, "chordLead", lead ? 1.0f : 0.0f); }; };
        put ("07_Akkorde_Taste_ohne_Stimmfuehrung.mid", "Modus Akkorde, 16 Akkorde (je 1 Takt), Lagen wie bisher.", capture (ch (false), in, 66));
        put ("08_Akkorde_Taste_mit_Stimmfuehrung.mid", "Gleiche Tasten, Schalter Stimmfuehrung an: kleinste Bewegung zwischen den Akkorden.", capture (ch (true), in, 66));
    }
    // 3) STERN-REISE: Reise-Tempo 1/8, Kapitel „Natürlich“ und „1 Takt“ (seit dev/engine gleiches Tempo)
    {
        const auto in = notes ({ { 0.0, 53 } }, 120.0);
        auto st = [] (int bars) { return [=] (FractalKeysProcessor& p)
        {
            p.setParamIndex ("module", FractalKeysProcessor::ModKosmos); setFloat (p, "kosmosOn", 1.0f); setFloat (p, "arpOn", 0.0f);
            p.setParamIndex ("arpMuster", 6); p.setParamIndex ("journeyRate", 1); p.setParamIndex ("journeyBars", bars);
            setFloat (p, "journeyChaos", 0.0f);
        }; };
        put ("09_SternReise_Natuerlich.mid", "Stern-Reise 1/8, Kapitel-Laenge Natuerlich.", capture (st (0), in, 120));
        put ("10_SternReise_4Takte.mid", "Stern-Reise 1/8, Kapitel-Laenge 4 Takte: gleiches Tempo wie Natuerlich, Kapitel auf 4/8/12 Takte aufgefuellt (frueher gestaucht). 1 Takt klingt jetzt wie Natuerlich.", capture (st (3), in, 120));
    }
    // 4) AKKORDFOLGE: f#m – D – E – C# als Block, ohne und mit Strum
    {
        const auto in = notes ({ { 0.0, 54 } }, 64.0);
        auto pr = [] (float strum, int dir) { return [=] (FractalKeysProcessor& p)
        {
            p.setParamIndex ("module", FractalKeysProcessor::ModChords);
            p.setProgression ({ { 6, true }, { 2, false }, { 4, false }, { 1, false } });
            setFloat (p, "progStrum", strum); p.setParamIndex ("progStrumDir", dir);
        }; };
        put ("11_Akkordfolge_ohne_Strum.mid", "Akkordfolge f#m D E C#, Rhythmus wie eingestellt (Standard), alle Toene gleichzeitig.", capture (pr (0.0f, 0), in, 66));
        put ("12_Akkordfolge_Strum_wechselnd.mid", "Gleiche Folge mit Strum 70 %, Richtung wechselnd.", capture (pr (0.7f, 2), in, 66));
    }
    dir.getChildFile ("LIESMICH.txt").replaceWithText (readme);
    std::printf ("HOERTEST: geschrieben nach %s\n", dir.getFullPathName().toRawUTF8());
    return 0;
}

// ---------------- Messbank: FractalKeysSnapshot --bench (Phase 0.4) ----------------
// CPU-Zeit pro processBlock je Szenario (Mittel, 99 %, Maximum) und Speicheranforderungen im Audio-Thread.
// Nur Messung, ändert nichts am Plugin. Zählt Allokationen über einen globalen operator new (nur in diesem Werkzeug).
static std::atomic<bool> gCountAllocs { false };
static std::atomic<long long> gAllocs { 0 };
// 17.12.: FK_ALLOCTRACE=1 (nur Linux) schreibt für jede gezählte Speicheranforderung die Aufrufstelle nach stderr
#if defined (__linux__)
 #include <execinfo.h>
 static std::atomic<bool> gTraceAllocs { false };
 static thread_local bool gInTrace = false;
 static void traceAlloc()
 {
     if (! gTraceAllocs.load (std::memory_order_relaxed) || gInTrace) return;
     gInTrace = true;
     void* bt[12]; const int n = backtrace (bt, 12);
     backtrace_symbols_fd (bt, n, 2);
     static const char sep[] = "----\n"; (void) ! write (2, sep, sizeof (sep) - 1);
     gInTrace = false;
 }
#else
 static void traceAlloc() {}
#endif
void* operator new (std::size_t n)
{
    if (gCountAllocs.load (std::memory_order_relaxed)) { gAllocs.fetch_add (1, std::memory_order_relaxed); traceAlloc(); }
    if (void* p = std::malloc (n == 0 ? 1 : n)) return p;
    throw std::bad_alloc();
}
void operator delete (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }
void* operator new[] (std::size_t n)
{
    if (gCountAllocs.load (std::memory_order_relaxed)) gAllocs.fetch_add (1, std::memory_order_relaxed);
    if (void* p = std::malloc (n == 0 ? 1 : n)) return p;
    throw std::bad_alloc();
}
void operator delete[] (void* p) noexcept { std::free (p); }
void operator delete[] (void* p, std::size_t) noexcept { std::free (p); }
// 17.12.: auch die nothrow-Varianten zählen (std::stable_sort holt seinen Hilfspuffer darüber – wurde bisher nicht gezählt)
void* operator new (std::size_t n, const std::nothrow_t&) noexcept
{
    if (gCountAllocs.load (std::memory_order_relaxed)) { gAllocs.fetch_add (1, std::memory_order_relaxed); traceAlloc(); }
    return std::malloc (n == 0 ? 1 : n);
}
void* operator new[] (std::size_t n, const std::nothrow_t&) noexcept
{
    if (gCountAllocs.load (std::memory_order_relaxed)) { gAllocs.fetch_add (1, std::memory_order_relaxed); traceAlloc(); }
    return std::malloc (n == 0 ? 1 : n);
}
void operator delete (void* p, const std::nothrow_t&) noexcept { std::free (p); }
void operator delete[] (void* p, const std::nothrow_t&) noexcept { std::free (p); }

static int runBench()
{
    const double sr = 48000.0; const int bs = 512; const int blocks = 2000;   // ca. 21 s Musik je Szenario
    const double blockMs = 1000.0 * bs / sr;
    auto on  = [] (int n) { return juce::MidiMessage::noteOn (1, n, (juce::uint8) 100); };
    auto off = [] (int n) { return juce::MidiMessage::noteOff (1, n); };
    struct Scenario { const char* name; std::function<void (FractalKeysProcessor&)> setup; std::function<std::vector<juce::MidiMessage> (int)> midi; };
    auto held = [&] (int note) { return [=] (int b) { std::vector<juce::MidiMessage> v; if (b == 2) v.push_back (on (note)); if (b == blocks - 5) v.push_back (off (note)); return v; }; };
    auto playing = [&] (int b)   // Melodie-Spiel: alle 6 Blöcke eine neue Note, kurze Überlappung
    {
        std::vector<juce::MidiMessage> v;
        static const int seq[] = { 54, 57, 61, 59, 62, 61, 57, 54 };
        if (b % 6 == 0) v.push_back (on (seq[(b / 6) % 8]));
        if (b % 6 == 5) v.push_back (off (seq[(b / 6) % 8]));
        return v;
    };
    const std::vector<psy::Chord> prog { { 6, true }, { 2, false }, { 4, false }, { 1, false } };
    std::vector<Scenario> sc {
        { "Leerlauf (Generator, keine Taste)", [] (FractalKeysProcessor&) {}, [] (int) { return std::vector<juce::MidiMessage>(); } },
        { "Bassline Preset Hi-Tech 1 (Pattern)", [] (FractalKeysProcessor& p) { p.setParamIndex ("mode", 2); p.setParamIndex ("cat", 1); p.loadBassPreset (0); }, held (54) },
        { "Lead gewuerfelt (Pattern)", [] (FractalKeysProcessor& p) { p.setParamIndex ("mode", 2); p.setParamIndex ("cat", 0); p.dice(); }, held (54) },
        { "KOSMOS", [] (FractalKeysProcessor& p) { p.setParamIndex ("module", FractalKeysProcessor::ModKosmos); }, held (54) },
        { "KOSMOS Stern-Reise 1/16, Chaos 1", [] (FractalKeysProcessor& p) { p.setParamIndex ("module", FractalKeysProcessor::ModKosmos); setFloat (p, "kosmosOn", 1.0f);
              p.setParamIndex ("arpMuster", 6); p.setParamIndex ("journeyRate", 3); setFloat (p, "journeyChaos", 1.0f); }, held (52) },
        { "KOSMOS Torus 1/16, Chaos/Entw./Dichte 1, Laenge 8", [] (FractalKeysProcessor& p) { p.setParamIndex ("module", FractalKeysProcessor::ModKosmos); setFloat (p, "kosmosOn", 1.0f);
              p.setParamIndex ("arpMuster", 2); p.setParamIndex ("mzRate", 3); setFloat (p, "mzChaos", 1.0f); setFloat (p, "mzEvo", 1.0f); setFloat (p, "mzDens", 1.0f);
              setFloat (p, "mzLen", 8.0f); setFloat (p, "mzOct", 2.0f); }, held (52) },
        { "KOSMOS Messiaen 1/16, Chaos/Entw./Dichte 1, Laenge 8", [] (FractalKeysProcessor& p) { p.setParamIndex ("module", FractalKeysProcessor::ModKosmos); setFloat (p, "kosmosOn", 1.0f);
              p.setParamIndex ("arpMuster", 5); p.setParamIndex ("mzRate", 3); setFloat (p, "mzChaos", 1.0f); setFloat (p, "mzEvo", 1.0f); setFloat (p, "mzDens", 1.0f);
              setFloat (p, "mzLen", 8.0f); setFloat (p, "mzOct", 2.0f); }, held (52) },
        { "KOSMOS Geometrie Rose 1/16, Chaos 1", [] (FractalKeysProcessor& p) { p.setParamIndex ("module", FractalKeysProcessor::ModKosmos); setFloat (p, "kosmosOn", 1.0f);
              p.setParamIndex ("arpMuster", 8); p.setParamIndex ("mzRate", 3); setFloat (p, "mzChaos", 1.0f); setFloat (p, "geoEvo", 0.92f); setFloat (p, "geoCplx", 1.0f); }, held (52) },
        { "AKKORDE mit Folge + ARP", [prog] (FractalKeysProcessor& p) { p.setParamIndex ("module", FractalKeysProcessor::ModChords); p.setProgression (prog); setFloat (p, "arpOn", 1.0f); }, held (54) },
        { "DIALOG Gegenstimme", [] (FractalKeysProcessor& p) { p.setParamIndex ("module", FractalKeysProcessor::ModDialog); p.setParamIndex ("dlgMode", 2); }, held (54) },
        { "STIMMEN (5 Stimmen)", [] (FractalKeysProcessor& p) { p.setParamIndex ("module", FractalKeysProcessor::ModVoices); for (int v = 1; v <= 5; ++v) setFloat (p, ("v" + std::to_string (v) + "On").c_str(), 1.0f); }, held (54) },
        { "MELODIE Kombination (gespielt)", [prog] (FractalKeysProcessor& p) { p.setParamIndex ("module", FractalKeysProcessor::ModMelody); p.setParamIndex ("meInMode", 2); p.setProgression (prog); }, playing },
        { "MELODIE intelligent, Verwandeln + Mut (gespielt)", [prog] (FractalKeysProcessor& p) { p.setParamIndex ("module", FractalKeysProcessor::ModMelody); p.setParamIndex ("meInMode", 2); p.setProgression (prog);
              setFloat (p, "meIntel", 1.0f); p.setParamIndex ("meProfile", 2); setFloat (p, "meCourage", 0.6f); }, playing },
        { "GEOMETRIE (Fuenfeck + Dreieck + Ball), Auto-Play", [] (FractalKeysProcessor& p) { p.setParamIndex ("mode", 2); p.setParamIndex ("cat", 0);
              p.setParamIndex ("orbCorners2", 3); p.setParamIndex ("orbBall", 1); p.applyOrbit (false); setFloat (p, "patAuto", 1.0f); }, [] (int) { return std::vector<juce::MidiMessage>(); } },
        { "Lead + MIDI-Modifier LIVE + Scatter", [] (FractalKeysProcessor& p) { p.setParamIndex ("mode", 2); p.setParamIndex ("cat", 0); p.dice();
              p.setParamIndex ("modMode", 2); setFloat (p, "jamScatter", 0.5f); }, held (55) },
        { "AKKORDE mit Folge, Voicing Intelligent", [prog] (FractalKeysProcessor& p) { p.setParamIndex ("module", FractalKeysProcessor::ModChords); p.setProgression (prog);
              p.setParamIndex ("progVoicing", psy::chordplus::VSmart); }, held (54) },
        { "Bassline + ZUSAMMENSPIEL (Akkordfolge, Energie) + 2 LFOs", [prog] (FractalKeysProcessor& p) {
              p.setParamIndex ("mode", 2); p.setParamIndex ("cat", 1); p.loadBassPreset (0); p.setProgression (prog);
              setFloat (p, "relChord", 1.0f); p.setParamIndex ("relEnergy", 1);
              p.assignLfoToParam (0, "densAll"); p.assignLfoToParam (1, "genGlide"); }, held (54) },
    };
    std::printf ("BENCH: %d Bloecke a %d Samples bei %.0f Hz (Blockdauer %.2f ms), Host laeuft mit 140 BPM\n", blocks, bs, sr, blockMs);
    std::printf ("BENCH: %-55s %9s %9s %9s %8s %10s %10s\n", "Szenario", "Mittel us", "99% us", "Max us", "CPU %", "Alloc/Bl.", "Alloc max");
    const char* traceName = std::getenv ("FK_ALLOCTRACE");   // Teil des Szenario-Namens: Aufrufstellen der Speicheranforderungen ausgeben
    for (auto& s : sc)
    {
        auto procPtr = std::make_unique<FractalKeysProcessor>(); auto& p = *procPtr; p.apvts.getRawParameterValue ("vel100")->store (0.0f);
        p.prepareToPlay (sr, bs);
       #if defined (__linux__)
        const bool traceThis = traceName != nullptr && std::string (s.name).find (traceName) != std::string::npos;
       #else
        const bool traceThis = false; (void) traceName;
       #endif
        TestPlayHead ph; ph.bpm = 140.0; ph.sr = sr; p.setPlayHead (&ph);
        s.setup (p);
        juce::AudioBuffer<float> buf (2, bs);
        std::vector<double> t; t.reserve ((size_t) blocks);
        long long allocTotal = 0, allocMax = 0;
        for (int b = 0; b < blocks; ++b)
        {
            juce::MidiBuffer midi;
            for (auto& m : s.midi (b)) midi.addEvent (m, 0);
            gAllocs = 0;
           #if defined (__linux__)
            gTraceAllocs = traceThis && b >= 10;
           #endif
            gCountAllocs = true;
            const auto t0 = std::chrono::high_resolution_clock::now();
            p.processBlock (buf, midi);
            const auto t1 = std::chrono::high_resolution_clock::now();
            gCountAllocs = false;
           #if defined (__linux__)
            gTraceAllocs = false;
           #endif
            if (b >= 10)   // Einschwingen nicht mitzählen
            {
                t.push_back (std::chrono::duration<double, std::micro> (t1 - t0).count());
                allocTotal += gAllocs.load(); allocMax = std::max (allocMax, gAllocs.load());
            }
            ph.samples += bs;
        }
        p.setPlayHead (nullptr);
        std::vector<double> sorted (t);
        std::sort (sorted.begin(), sorted.end());
        double sum = 0.0; for (double v : t) sum += v;
        const double mean = sum / (double) t.size();
        const double p99 = sorted[(size_t) (0.99 * (double) (sorted.size() - 1))];
        std::printf ("BENCH: %-55s %9.1f %9.1f %9.1f %8.3f %10.2f %10lld\n", s.name, mean, p99, sorted.back(),
                     100.0 * mean / (blockMs * 1000.0), (double) allocTotal / (double) t.size(), allocMax);
    }
    return 0;
}

// ---------------- Messwerkzeug: FractalKeysSnapshot --metrics ----------------
// Gleiche Bedingungen für alle Konfigurationen: 140 BPM, Taste Fis gehalten, 16 Takte.
static std::vector<metrics::Note> mtRender (FractalKeysProcessor& p, int bars, int key = 66)
{
    const double bpm = 140.0, sr = 48000.0;
    const int64_t total = (int64_t) (bars * 4 * 60.0 / bpm * sr);
    std::vector<metrics::Note> out;
    std::map<int, size_t> open;
    int64_t clock = 0;
    bool first = true;
    while (clock < total + 512 * 40)
    {
        juce::AudioBuffer<float> buf (2, 512);
        juce::MidiBuffer midi;
        if (first) midi.addEvent (juce::MidiMessage::noteOn (1, key, (juce::uint8) 100), 0);
        if (clock >= total && clock < total + 512) midi.addEvent (juce::MidiMessage::noteOff (1, key), 0);
        first = false;
        p.processBlock (buf, midi);
        for (const auto meta : midi)
        {
            const auto m = meta.getMessage();
            const double beats = (double) (clock + meta.samplePosition) / sr * bpm / 60.0;
            if (m.isNoteOn())
            {
                if (beats >= bars * 4.0) continue;
                if (auto it = open.find (m.getNoteNumber()); it != open.end()) out[it->second].len = beats - out[it->second].start;
                open[m.getNoteNumber()] = out.size();
                out.push_back ({ beats, 0.25, m.getNoteNumber(), m.getVelocity() });
            }
            else if (m.isNoteOff())
                if (auto it = open.find (m.getNoteNumber()); it != open.end()) { out[it->second].len = std::max (0.001, beats - out[it->second].start); open.erase (it); }
        }
        clock += 512;
    }
    return out;
}

static uint64_t mtHash (const std::vector<metrics::Note>& n)
{
    uint64_t h = 1469598103934665603ull;
    for (const auto& x : n) h = (h ^ ((uint64_t) std::llround (x.start * 960) * 31 + (uint64_t) x.pitch * 7 + (uint64_t) x.vel)) * 1099511628211ull;
    return h;
}

struct MtCfg { std::string name; std::function<void (FractalKeysProcessor&)> setup; std::function<void (FractalKeysProcessor&)> dice; };

static int runMetrics()
{
    auto base = [] (FractalKeysProcessor& p) { p.prepareToPlay (48000.0, 512); setFloat (p, "hostSync", 0.0f); setFloat (p, "freeBpm", 140.0f); };
    auto kos = [base] (int muster) { return [base, muster] (FractalKeysProcessor& p) { base (p); p.setParamIndex ("module", 1); setFloat (p, "kosmosOn", 1.0f); p.setParamIndex ("arpMuster", muster); }; };
    auto gen = [base] (int cat) { return [base, cat] (FractalKeysProcessor& p) { base (p); p.setParamIndex ("module", 0); p.setParamIndex ("mode", 2); p.setParamIndex ("cat", cat); if (cat == 1) p.loadBassPreset (3); }; };
    auto chords = [base] (int rhythm) { return [base, rhythm] (FractalKeysProcessor& p)
    {
        base (p); p.setParamIndex ("module", FractalKeysProcessor::ModChords); setFloat (p, "progOn", 1.0f);
        std::vector<psy::Chord> pr { { 6, true }, { 7, false }, { 2, false }, { 1, false } };
        if (std::getenv ("FK_INSCALE") != nullptr) pr = { { 6, true }, { 7, false }, { 9, false }, { 11, true } };   // 17.12.: nur leitereigene Akkorde (F#m G A Bm)
        p.setProgression (pr); setFloat (p, "progRhythm", (float) rhythm);
    }; };
    const std::vector<MtCfg> cfgs = {
        { "Generator Lead",   gen (0), [] (FractalKeysProcessor& p) { p.dice(); } },
        { "Generator Bass",   gen (1), [] (FractalKeysProcessor& p) { p.dice(); } },
        { "Generator Schnell", gen (2), [] (FractalKeysProcessor& p) { p.dice(); } },
        { "Kosmos Stern",     kos (1), [] (FractalKeysProcessor& p) { p.kosmosDice(); } },
        { "Kosmos Torus",     kos (2), [] (FractalKeysProcessor& p) { p.kosmosDice(); } },
        { "Kosmos Helix",     kos (3), [] (FractalKeysProcessor& p) { p.kosmosDice(); } },
        { "Kosmos Geometrie", kos (8), [] (FractalKeysProcessor& p) { p.kosmosDice(); } },
        { "Stern-Reise",      [kos] (FractalKeysProcessor& p) { kos (6) (p); p.setParamIndex ("journeyBars", 1); }, [] (FractalKeysProcessor& p) { p.journeyDice(); } },
        { "Akkorde Block",    chords (1), nullptr },
        { "Akkorde ARP",      chords (psy::harmony::ArpRhythm), nullptr },
    };
    // Phase 4: je Harmony Style eine RANDOM-Folge (reproduzierbar) im Stil-Rhythmus
    auto cfgsAll = cfgs;
    for (int st = 1; st < (int) psy::harmony::styles().size(); ++st)
    {
        auto setupStyle = [base, st] (FractalKeysProcessor& p)
        {
            base (p); p.setParamIndex ("module", FractalKeysProcessor::ModChords); setFloat (p, "progOn", 1.0f);
            p.setParamIndex ("progStyle", st); p.applyHarmonyStyle (st);
            p.seedProgressionRng (1000u + (uint32_t) st); p.randomProgression();
        };
        cfgsAll.push_back ({ std::string ("Stil ") + psy::harmony::styles()[(size_t) st].name, setupStyle,
                             [] (FractalKeysProcessor& p) { p.randomProgression(); } });
    }
    const int bars = 16;
    std::printf ("%-18s %5s %6s %6s %6s %6s %5s %6s %6s %6s %6s %6s %5s\n", "Konfiguration", "Noten", "Skala", "Rhyth", "IOI", "Ueber", "Poly", "TaktV", "Spann", "Aufl", "Nacha", "Varia", "Repro");
    for (const auto& c : cfgsAll)
    {
        juce::Random::getSystemRandom().setSeed (4242);
        FractalKeysProcessor p; p.apvts.getRawParameterValue ("vel100")->store (0.0f); c.setup (p);
        const auto notes = mtRender (p, bars);
        juce::Random::getSystemRandom().setSeed (4242);
        FractalKeysProcessor p2; p2.apvts.getRawParameterValue ("vel100")->store (0.0f); c.setup (p2);
        const bool repro = mtHash (notes) == mtHash (mtRender (p2, bars));
        double varia = -1;
        if (c.dice)
        {
            std::vector<std::vector<metrics::Note>> vs;
            juce::Random::getSystemRandom().setSeed (777);
            for (int k = 0; k < 5; ++k) { FractalKeysProcessor q; c.setup (q); for (int d = 0; d <= k; ++d) c.dice (q); vs.push_back (mtRender (q, 8)); }
            double s = 0; int n = 0;
            for (size_t a = 0; a < vs.size(); ++a) for (size_t b = a + 1; b < vs.size(); ++b) { s += metrics::distance (vs[a], vs[b], 8); ++n; }
            varia = n > 0 ? s / n : 0;
        }
        const auto r = metrics::analyse (notes, p.currentKey(), bars);
        std::printf ("%-18s %5d %6.2f %6.2f %6.2f %6.2f %5d %6.2f %6.2f %6.2f %6.2f %6s %5s\n", c.name.c_str(), r.notes, r.inScale, r.rhythmDistinct, r.ioiEntropy,
                     r.overlapSame, r.maxPoly, r.barChange, r.tension, r.resolved, r.editEffort, varia < 0 ? "-" : juce::String (varia, 2).toRawUTF8(), repro ? "ja" : "NEIN");
    }
    std::printf ("Skala=Anteil Toene in der Skala  Rhyth=verschiedene Taktmuster/Takte  IOI=Vielfalt der Abstaende (Bit)  Ueber=gleiche Toene ueberlappen\n"
                 "Poly=max. gleichzeitige Toene  TaktV=Veraenderung Takt zu Takt  Spann=mittlere Spannung  Aufl=Phrasen, die entspannter enden\n"
                 "Nacha=Anteil auffaelliger Noten (Naeherung Nachbearbeitung)  Varia=Unterschied zwischen 5x Wuerfeln  Repro=gleiche Einstellung -> gleiches Ergebnis\n");
    return 0;
}


// ---------------- 17.12.: DAW-Loop wie in Cubase (Cycle 8 Takte, Takt 241–249), viele Runden ----------------
// Realistischer als der Test vom 16.12.: Host meldet Loop-Bereich, Blockgrenzen fallen NICHT auf das Loop-Ende
// (Cubase teilt den Block am Cycle-Ende oder nicht), Clip-Note mit verschiedenen Enden, 40 Runden.
struct LoopHead : juce::AudioPlayHead
{
    bool playing = true; double bpm = 145.0, sr = 48000.0; double ppq = 0.0; double loopA = 0, loopB = 0;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        p.setIsPlaying (playing); p.setBpm (bpm); p.setPpqPosition (ppq);
        p.setTimeInSamples ((int64_t) std::llround (ppq * 60.0 / bpm * sr));
        p.setIsLooping (true); p.setLoopPoints (juce::AudioPlayHead::LoopPoints { loopA, loopB });
        return p;
    }
};

struct LoopCase
{
    const char* name; int cat; bool retrig; bool autoPlay; int modMode; int blockSize; double sr; bool split; int offKind; double noteEnd;   // noteEnd in Beats ab Loop-Start (32 = ganzer Loop)
};

// liefert Noten-Ons pro Runde; maxSound = höchste Anzahl gleichzeitig klingender Ausgabe-Noten (Mono-Lead: 1–2)
static std::vector<int> runLoopCase (const LoopCase& c, int rounds, int& maxSound, int& hangingAtEnd, std::string& logOut)
{
    auto pp = std::make_unique<FractalKeysProcessor>(); auto& p = *pp; p.prepareToPlay (c.sr, c.blockSize);
    p.setParamIndex ("module", 0); p.setParamIndex ("mode", 2); p.setParamIndex ("cat", c.cat);
    setFloat (p, "patRetrig", c.retrig ? 1.0f : 0.0f);
    setFloat (p, "patAuto", c.autoPlay ? 1.0f : 0.0f);
    setFloat (p, "hostSync", 1.0f);
    p.setParamIndex ("modMode", c.modMode);
    if (const char* sc = std::getenv ("FK_SCATTER")) setFloat (p, "jamScatter", (float) std::atof (sc));
    if (const char* gl = std::getenv ("FK_GLITCH")) setFloat (p, "jamGlitch", (float) std::atof (gl));
    p.dice();
    LoopHead ph; ph.sr = c.sr; ph.loopA = 960.0; ph.loopB = 992.0; p.setPlayHead (&ph);
    const double spb = c.sr * 60.0 / ph.bpm;
    const int note = c.cat == 1 ? 43 : 55;   // G1 bzw. G2
    std::set<int> sounding;
    std::vector<int> perRound;
    maxSound = 0;
    ph.ppq = ph.loopA - 4.0;   // Vorlauf: ein Takt vor dem Loop
    bool keyDown = false;
    int ons = 0, round = -1;
    auto process = [&] (int n, const std::vector<std::pair<int, juce::MidiMessage>>& ev)
    {
        juce::AudioBuffer<float> buf (2, n);
        juce::MidiBuffer midi;
        for (auto& e : ev) midi.addEvent (e.second, e.first);
        p.processBlock (buf, midi);
        for (const auto meta : midi)
        {
            const auto m = meta.getMessage();
            if (m.isNoteOn()) { ++ons; sounding.insert (m.getNoteNumber()); }
            else if (m.isNoteOff()) sounding.erase (m.getNoteNumber());
            if (std::getenv ("FK_LOOPDBG") != nullptr && (m.isNoteOnOrOff() || m.isAllNotesOff()))
                std::printf ("  dbg ppq %.4f s %d %s %d\n", ph.ppq, meta.samplePosition, m.isNoteOn() ? "ON " : m.isNoteOff() ? "OFF" : "ALL", m.getNoteNumber());
        }
        maxSound = std::max (maxSound, (int) sounding.size());
    };
    const double endPpq = ph.loopA + (double) rounds * (ph.loopB - ph.loopA);
    double virt = ph.ppq;   // fortlaufende Zeit (ohne Loop), daraus die Host-Position
    int guard = 0;
    while (virt < endPpq && guard++ < 2000000)
    {
        // Host-Position für diesen Block
        auto hostPos = [&] (double v) { if (v < ph.loopA) return v; const double L = ph.loopB - ph.loopA; return ph.loopA + std::fmod (v - ph.loopA, L); };
        const double startHost = hostPos (virt);
        int n = c.blockSize;
        const double blockBeats = n / spb;
        // Cubase teilt den Block am Cycle-Ende (split) – sonst läuft der Block über das Loop-Ende hinaus
        if (c.split && startHost < ph.loopB && startHost + blockBeats > ph.loopB + 1e-9 && virt >= ph.loopA - 1e-9)
            n = std::max (1, (int) std::floor ((ph.loopB - startHost) * spb + 1e-6));
        ph.ppq = startHost;
        const int curRound = virt >= ph.loopA ? (int) std::floor ((virt - ph.loopA) / (ph.loopB - ph.loopA) + 1e-9) : -1;
        if (curRound != round) { if (round >= 0) perRound.push_back (ons); ons = 0; round = curRound; }
        std::vector<std::pair<int, juce::MidiMessage>> ev;
        // Clip-Note in fortlaufender Zeit: beginnt bei jedem Loop-Start V_k = loopA + k·L, endet bei V_k + noteEnd
        const double L = ph.loopB - ph.loopA, v0 = virt, v1 = virt + n / spb;
        auto smp = [&] (double v) { return juce::jlimit (0, n - 1, (int) std::lround ((v - v0) * spb)); };
        for (int k = 0; k <= rounds; ++k)
        {
            const double Vk = ph.loopA + k * L;
            // Off der alten Runde im letzten Block VOR dem Sprung (Clip-Note genau bis zum Loop-Ende)
            if (keyDown && c.offKind == 3 && c.noteEnd >= 32.0 && k >= 1 && Vk > v0 + 1e-9 && Vk <= v1 + 1e-9)
            { ev.push_back ({ smp (Vk - 1.0 / spb), juce::MidiMessage::noteOff (1, note) }); keyDown = false; }
            if (Vk >= v0 - 1e-9 && Vk < v1 - 1e-9)
            {
                const int s0 = smp (Vk);
                if (keyDown)   // Note-Off der alten Runde noch offen (Clip-Note bis zum Loop-Ende)
                {
                    if (c.offKind == 0) { ev.push_back ({ s0, juce::MidiMessage::noteOff (1, note) }); ev.push_back ({ s0, juce::MidiMessage::noteOn (1, note, (juce::uint8) 100) }); }
                    else if (c.offKind == 1) { ev.push_back ({ s0, juce::MidiMessage::noteOn (1, note, (juce::uint8) 100) }); ev.push_back ({ s0, juce::MidiMessage::noteOff (1, note) }); }
                    else { ev.push_back ({ s0, juce::MidiMessage::noteOn (1, note, (juce::uint8) 100) }); ev.push_back ({ std::min (n - 1, s0 + 37), juce::MidiMessage::noteOff (1, note) }); }
                }
                else ev.push_back ({ s0, juce::MidiMessage::noteOn (1, note, (juce::uint8) 100) });
                keyDown = true;
            }
            const double Ek = Vk + c.noteEnd;
            if (c.noteEnd < 32.0 && keyDown && Ek >= v0 - 1e-9 && Ek < v1 - 1e-9) { ev.push_back ({ smp (Ek), juce::MidiMessage::noteOff (1, note) }); keyDown = false; }
        }
        process (n, ev);
        virt += n / spb;
        // nicht geteilter Block über das Loop-Ende: Host springt im nächsten Block zurück (virt läuft weiter)
    }
    perRound.push_back (ons);
    ph.playing = false; process (c.blockSize, { { 0, juce::MidiMessage::noteOff (1, note) } });
    for (int i = 0; i < 400; ++i) process (c.blockSize, {});
    hangingAtEnd = (int) sounding.size();
    logOut.clear();
    p.setPlayHead (nullptr);
    if (! perRound.empty()) perRound.erase (perRound.begin());   // Vorlauf
    return perRound;
}

// ---------------- 17.12.: Host-Stress – zufällige Blockgrößen, Tempowechsel, Stop/Start, Bypass, Modul- und Preset-Wechsel ----------------
// Prüft für jedes Musik-Modul: nie zwei Note-Ons derselben Tonhöhe ohne Note-Off dazwischen, keine Velocity 0, kein Ereignis
// außerhalb des Blocks, am Ende (Taste los, Transport steht) klingt nichts mehr.
struct StressHead : juce::AudioPlayHead
{
    bool playing = true; double bpm = 140.0; double ppq = 0.0;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p; p.setIsPlaying (playing); p.setBpm (bpm); p.setPpqPosition (ppq); return p;
    }
};

static int runHostStress (bool verbose)
{
    int fails = 0;
    const char* modNames[] = { "Lead (Pattern)", "Bassline (Pattern)", "AKKORDE", "AKKORDE + ARP", "STIMMEN", "Noten + ARP", "GEOMETRIE (Auto-Play)" };
    const int onlyMod = std::getenv ("FK_HS_MOD") ? std::atoi (std::getenv ("FK_HS_MOD")) : -1;
    const int onlySeed = std::getenv ("FK_HS_SEED") ? std::atoi (std::getenv ("FK_HS_SEED")) : -1;
    for (int mod = 0; mod < 7; ++mod)
        for (uint32_t seed = 1; seed <= 12; ++seed)
        {
            if ((onlyMod >= 0 && mod != onlyMod) || (onlySeed >= 0 && (int) seed != onlySeed)) continue;
            auto pp = std::make_unique<FractalKeysProcessor>(); auto& p = *pp;
            const double sr = (seed % 3 == 0) ? 44100.0 : (seed % 3 == 1) ? 48000.0 : 96000.0;
            p.prepareToPlay (sr, 2048);
            setFloat (p, "hostSync", 1.0f);
            auto setup = [&]
            {
                switch (mod)
                {
                    case 0: p.setParamIndex ("module", 0); p.setParamIndex ("mode", 2); p.setParamIndex ("cat", 0); p.dice(); break;
                    case 1: p.setParamIndex ("module", 0); p.setParamIndex ("mode", 2); p.setParamIndex ("cat", 1); p.loadBassPreset ((int) (seed % 40)); break;
                    case 2: p.setParamIndex ("module", FractalKeysProcessor::ModChords); p.setProgression ({ { 6, true }, { 7, false }, { 9, false }, { 11, true } }); p.setParamIndex ("progRhythm", (int) (seed % 9)); break;
                    case 3: p.setParamIndex ("module", FractalKeysProcessor::ModChords); p.setProgression ({ { 6, true }, { 7, false }, { 9, false }, { 11, true } }); p.setParamIndex ("progRhythm", psy::harmony::ArpRhythm); break;
                    case 4: p.setParamIndex ("module", FractalKeysProcessor::ModVoices); setFloat (p, "voicesOn", 1.0f); break;
                    case 5: p.setParamIndex ("module", 0); p.setParamIndex ("mode", 0); setFloat (p, "arpOn", 1.0f); break;
                    default: p.setParamIndex ("module", 0); p.setParamIndex ("mode", 2); p.setParamIndex ("cat", 0); p.setParamIndex ("orbCorners", 3 + (int) (seed % 9)); p.setParamIndex ("orbBall", (int) (seed % 3)); p.applyOrbit (true); setFloat (p, "patAuto", 1.0f); break;
                }
                if (seed % 4 == 0)   // Modifier LIVE + Scatter
                {
                    if (std::getenv ("FK_HS_NOMOD") == nullptr) p.setParamIndex ("modMode", 2);
                    if (std::getenv ("FK_HS_NOSCATTER") == nullptr) setFloat (p, "jamScatter", 0.4f);
                }
                if (seed % 5 == 0) setFloat (p, "genGlide", 0.5f);
            };
            setup();
            StressHead ph; p.setPlayHead (&ph);
            psy::orbit::Rand rnd (seed * 7919u + (uint32_t) mod * 104729u);
            std::array<std::array<int, 128>, 16> cnt {};
            int ons = 0, dbl = 0, vel0 = 0, outside = 0; bool keyDown = false; bool bypass = false;
            struct Rec { int block; int note; int kind; }; std::vector<Rec> rec; int blockNo = 0;   // kind: 1 on, 0 off, 10+ = Host-Ereignis
            const int note = mod == 1 ? 42 : 54;
            auto run = [&] (int n, const std::vector<juce::MidiMessage>& in)
            {
                juce::AudioBuffer<float> buf (2, n); juce::MidiBuffer midi;
                for (auto& m : in) midi.addEvent (m, (int) (rnd.next() % (uint32_t) n));
                if (bypass) p.processBlockBypassed (buf, midi); else p.processBlock (buf, midi);
                for (const auto meta : midi)
                {
                    const auto m = meta.getMessage();
                    if (meta.samplePosition < 0 || meta.samplePosition >= n) ++outside;
                    if (! m.isNoteOnOrOff()) continue;
                    auto& c = cnt[(size_t) (juce::jlimit (1, 16, m.getChannel()) - 1)][(size_t) m.getNoteNumber()];
                    if (m.isNoteOn()) { ++ons; if (m.getVelocity() == 0) ++vel0; if (c > 0) ++dbl; ++c; }
                    else if (c > 0) --c;
                    rec.push_back ({ blockNo, m.getNoteNumber(), m.isNoteOn() ? 1 : 0 });
                }
                ++blockNo;
                if (ph.playing) ph.ppq += (double) n / sr * ph.bpm / 60.0;
            };
            static const int sizes[] = { 1, 7, 32, 64, 128, 256, 441, 512, 1024, 2048 };
            for (int b = 0; b < 1500; ++b)
            {
                const int n = sizes[rnd.next() % 10];
                std::vector<juce::MidiMessage> in;
                uint32_t ev = rnd.next() % 400;
                if (const char* sk = std::getenv ("FK_HS_SKIP")) { const std::string list = std::string (",") + sk + ","; if (list.find ("," + std::to_string (ev) + ",") != std::string::npos) ev = 399; }
                if (! keyDown && (b == 2 || ev < 6)) { in.push_back (juce::MidiMessage::noteOn (1, note, (juce::uint8) 100)); keyDown = true; }
                else if (keyDown && ev < 3) { in.push_back (juce::MidiMessage::noteOff (1, note)); keyDown = false; }
                else if (ev == 10) ph.bpm = 90.0 + (double) (rnd.next() % 110);            // Tempowechsel
                else if (ev == 11) ph.playing = ! ph.playing;                             // Stop / Start
                else if (ev == 12) ph.ppq = (double) (rnd.next() % 64) * 4.0;             // Sprung im Song
                else if (ev == 13) bypass = ! bypass;                                     // Bypass
                else if (ev == 14 && mod <= 1) p.dice();                                  // neues Pattern während der Wiedergabe
                else if (ev == 15) { p.setParamIndex ("module", FractalKeysProcessor::ModChords); }   // Modulwechsel …
                else if (ev == 16) setup();                                               // … und zurück
                else if (ev == 17) in.push_back (juce::MidiMessage::allNotesOff (1));
                else if (ev == 18) p.setParamIndex ("octShift", (int) (rnd.next() % 5) - 2);          // Master Oktave bewegen
                if (ev >= 10 && ev <= 18) rec.push_back ({ blockNo, -1, (int) ev + (ev == 13 ? (bypass ? 100 : 200) : 0) });
                run (n, in);
            }
            const int endBlock = blockNo;
            bypass = false; ph.playing = false; p.setParamIndex ("octShift", 0);
            run (512, { juce::MidiMessage::noteOff (1, note) });
            for (int i = 0; i < 600; ++i) run (512, {});
            int hang = 0; for (auto& row : cnt) for (int c : row) hang += c;
            if (hang > 0 && std::getenv ("FK_HS_WHICH") != nullptr)
                for (int c = 0; c < 16; ++c) for (int n = 0; n < 128; ++n) if (cnt[(size_t) c][(size_t) n] > 0)
                {
                    std::printf ("      haengt: Kanal %d Note %d (Ende der Zufallsphase bei Block %d)\n      ", c + 1, n, endBlock);
                    int lastOn = 0; for (auto& r : rec) if (r.note == n && r.kind == 1) lastOn = r.block;
                    for (auto& r : rec) if (r.block >= lastOn - 60 && (r.note == n || r.note < 0)) std::printf ("[%d:%s%d] ", r.block, r.note < 0 ? "EV" : r.kind ? "ON" : "OFF", r.note < 0 ? r.kind : 0);
                    std::printf ("\n");
                }
            const bool ok = hang == 0 && dbl == 0 && vel0 == 0 && outside == 0;   // (0 Noten ist erlaubt: der Zufall kann die Wiedergabe früh anhalten)
            if (! ok || verbose)
                std::printf ("%s  Host-Stress %s, Seed %u: %d Noten, haengend %d, doppelt %d, Velocity 0: %d, ausserhalb Block %d\n",
                             ok ? "      " : "FAIL  ", modNames[mod], seed, ons, hang, dbl, vel0, outside);
            if (! ok) ++fails;
            p.setPlayHead (nullptr);
        }
    return fails;
}

// 17.12.: Probe – was spielt der ARP auf der Akkordseite / im Noten-Modus mit Standard-Einstellungen? (Anteil Töne in der Skala)
static int runArpProbe()
{
    for (int variant = 0; variant < 4; ++variant)
    {
        auto pp = std::make_unique<FractalKeysProcessor>(); auto& p = *pp; p.prepareToPlay (48000.0, 512);
        setFloat (p, "hostSync", 0.0f); setFloat (p, "freeBpm", 140.0f);
        const bool chordsMod = variant < 2;
        if (chordsMod) { p.setParamIndex ("module", FractalKeysProcessor::ModChords); setFloat (p, "progOn", 1.0f); p.setProgression ({ { 6, true }, { 7, false }, { 9, false }, { 11, true } }); p.setParamIndex ("progRhythm", psy::harmony::ArpRhythm); }
        else { p.setParamIndex ("module", 0); p.setParamIndex ("mode", 0); setFloat (p, "arpOn", 1.0f); }
        if (variant % 2 == 1) p.setParamIndex ("arpMuster", 0);
        MidiRun r (p);
        r.block(); r.block ({ juce::MidiMessage::noteOn (1, 54, (juce::uint8) 100) });
        if (! chordsMod) r.block ({ juce::MidiMessage::noteOn (1, 57, (juce::uint8) 100), juce::MidiMessage::noteOn (1, 61, (juce::uint8) 100) });
        r.run (700);
        const auto key = p.currentKey();
        int in = 0; for (int n : r.onNotes) in += key.isInScale (n) ? 1 : 0;
        std::printf ("%s, Muster %s: %zu Noten, %d %% in der Skala, erste: ", chordsMod ? "AKKORDE + ARP" : "NOTEN + ARP (F#m gehalten)",
                     psy::musterNames()[(size_t) p.param ("arpMuster")], r.onNotes.size(), r.onNotes.empty() ? 0 : (int) (100 * in / (int) r.onNotes.size()));
        for (size_t i = 0; i < std::min<size_t> (16, r.onNotes.size()); ++i) std::printf ("%s ", juce::MidiMessage::getMidiNoteName (r.onNotes[i], true, true, 3).toRawUTF8());
        std::printf ("\n");
    }
    return 0;
}

static int runLoopStressQuick()
{
    int fails = 0;
    for (int cat : { 0, 1 })
        for (int split = 0; split <= 1; ++split)
            for (int offKind = 0; offKind <= 3; ++offKind)
            {
                LoopCase c { "", cat, true, false, 2, 441, 48000.0, split != 0, offKind, 32.0 };
                int maxS = 0, hang = 0; std::string log;
                const auto pr = runLoopCase (c, 8, maxS, hang, log);
                int mn = 1 << 30, mx = 0;
                for (size_t i = 0; i + 1 < pr.size(); ++i) { mn = std::min (mn, pr[i]); mx = std::max (mx, pr[i]); }
                if (! (mn > 0 && mn >= mx * 0.7 && hang == 0 && maxS <= 3))
                { ++fails; std::printf ("      Loop cat=%d split=%d off=%d: min %d max %d gleichzeitig %d haengend %d\n", cat, split, offKind, mn, mx, maxS, hang); }
            }
    return fails;
}

static int runLoopStress()
{
    if (const char* one = std::getenv ("FK_LOOPONE"))
    {
        int v[9] = {}; std::sscanf (one, "%d,%d,%d,%d,%d,%d,%d,%d,%d", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6], &v[7], &v[8]);
        LoopCase c { "", v[0], v[1] != 0, v[2] != 0, v[3], v[4], 48000.0, v[5] != 0, v[6], (double) v[7] };
        int maxS = 0, hang = 0; std::string log;
        const auto pr = runLoopCase (c, v[8] > 0 ? v[8] : 2, maxS, hang, log);
        std::printf ("haengend %d, gleichzeitig %d\n", hang, maxS);
        return 0;
    }
    int fails = 0;
    const int cats[] = { 0, 1 };
    int idx = 0;
    for (int cat : cats)
        for (int retrig = 0; retrig <= 1; ++retrig)
            for (int autoP = 0; autoP <= 1; ++autoP)
                for (int mm : { 0, 2 })
                    for (int bs : { 512, 441 })
                        for (double sr : { 48000.0 })
                            for (int split = 0; split <= 1; ++split)
                                for (int offKind = 0; offKind <= 3; ++offKind)
                                    for (double ne : { 32.0, 31.0, 16.0 })
                                    {
                                        if (ne < 32.0 && offKind > 0) continue;
                                        ++idx;
                                        LoopCase c { "", cat, retrig != 0, autoP != 0, mm, bs, sr, split != 0, offKind, ne };
                                        int maxS = 0, hang = 0; std::string log;
                                        const auto pr = runLoopCase (c, 12, maxS, hang, log);
                                        int mn = 1 << 30, mx = 0;
                                        for (size_t i = 0; i + 1 < pr.size(); ++i) { mn = std::min (mn, pr[i]); mx = std::max (mx, pr[i]); }   // letzte Runde evtl. unvollständig
                                        const bool ok = mn > 0 && mn >= mx * 0.7 && hang == 0 && maxS <= 3;
                                        if (! ok)
                                        {
                                            ++fails;
                                            std::printf ("FAIL  Loop cat=%d retrig=%d auto=%d mod=%d block=%d sr=%.0f split=%d off=%d end=%.0f: Noten/Runde min %d max %d, gleichzeitig max %d, haengend %d  [",
                                                         cat, retrig, autoP, mm, bs, sr, split, offKind, ne, mn, mx, maxS, hang);
                                            for (int v : pr) std::printf ("%d ", v);
                                            std::printf ("]\n");
                                        }
                                    }
    std::printf ("Loop-Stress: %d Faelle, %d Fehler\n", idx, fails);
    return fails;
}

// 26.12.: Screenshots der Nacht-Runde (Akkordseite ohne Einführung, beide Unterseiten, optional ein Skin)
static void nightShot (FractalKeysProcessor& proc, const juce::File& f, float scale = 1.0f)
{
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    ed->setVisible (true);
    ed->resized();
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, scale);
    f.deleteFile();
    if (auto os = f.createOutputStream()) juce::PNGImageFormat().writeImageToStream (img, *os);
    std::cout << "geschrieben: " << f.getFullPathName() << std::endl;
}
static int runNightShots (const juce::File& outDir, int skin)
{
    outDir.createDirectory();
    Design::skinOverride() = skin;
    {   // Seite EINFACH ohne Folge: jede Taste ist ein Akkord
        auto procPtr = std::make_unique<FractalKeysProcessor>(); auto& proc = *procPtr;
        proc.setParamIndex ("root", 6);
        proc.setParamIndex ("module", FractalKeysProcessor::ModChords);
        proc.apvts.state.setProperty ("view", 7, nullptr);
        proc.apvts.state.setProperty ("chordIntroSeen", true, nullptr);
        proc.progKeyDegUi = 3;
        nightShot (proc, outDir.getChildFile ("akkorde_einfach_leer_s" + juce::String (skin) + ".png"));
    }
    for (int pg = 0; pg < 3; ++pg)
    {
        auto procPtr = std::make_unique<FractalKeysProcessor>(); auto& proc = *procPtr;
        proc.setParamIndex ("root", 6);
        proc.setParamIndex ("module", FractalKeysProcessor::ModChords);
        proc.apvts.state.setProperty ("view", 7, nullptr);
        proc.apvts.state.setProperty ("chordIntroSeen", true, nullptr);
        proc.apvts.state.setProperty ("chordPg", pg, nullptr);
        if (pg != 1) { proc.cGenerate(); proc.cSelect (0, false); proc.cApply(); }
        if (pg == 2) proc.apvts.state.setProperty ("chordStyle", 0, nullptr);
        proc.playingChord = 1;
        nightShot (proc, outDir.getChildFile ("akkorde_" + juce::String (pg) + "_s" + juce::String (skin) + ".png"));
    }
    if (skin == 0)
    {   // Fractaluc-Zeichen groß, auf dunklem Grund, mit Schriftzug (zum Ansehen)
        juce::Image img (juce::Image::ARGB, 900, 420, true);
        juce::Graphics g (img);
        g.fillAll (juce::Colour (0xff0a0c12));
        ornaments::logo (g, { 210.0f, 210.0f }, 130.0f, Design::C::accent, Design::C::play);
        g.setColour (juce::Colours::white);
        g.setFont (juce::Font (juce::FontOptions (64.0f, juce::Font::bold)).withExtraKerningFactor (0.03f));
        g.drawText ("FRACTALKEYS", 420, 130, 470, 70, juce::Justification::centredLeft);
        g.setColour (juce::Colour (0xff9fb0c6)); g.setFont (juce::Font (juce::FontOptions (26.0f)));
        g.drawText ("by", 424, 214, 40, 32, juce::Justification::centredLeft);
        g.setColour (Design::C::play); g.setFont (juce::Font (juce::FontOptions (28.0f, juce::Font::bold)).withExtraKerningFactor (0.22f));
        g.drawText ("FRACTALUC", 464, 214, 420, 32, juce::Justification::centredLeft);
        auto f = outDir.getChildFile ("logo_fractaluc.png");
        f.deleteFile();
        if (auto os = f.createOutputStream()) juce::PNGImageFormat().writeImageToStream (img, *os);
        std::cout << "geschrieben: " << f.getFullPathName() << std::endl;
    }
    // GENERATOR: Lead mit Tonhöhen-Kurve, Zauberwürfel offen und verdreht, Bassline
    for (int v = 0; v < 5; ++v)
    {
        auto procPtr = std::make_unique<FractalKeysProcessor>(); auto& proc = *procPtr;
        proc.prepareToPlay (48000.0, 512);
        proc.setParamIndex ("root", 6);
        proc.setParamIndex ("mode", 2); proc.setParamIndex ("cat", v == 3 ? 1 : v == 4 ? 2 : 0);
        proc.setParamIndex ("genLevel", 4);
        proc.dice();
        if (v == 1)   // 26.12. (2): NOTEN-LFO – Sinus, zwei Runden, Werkzeug PUNKTE
        {
            auto sh = psy::notelfo::shape (0); sh.cycles = 2;
            proc.setNoteLfo (sh, false);
            proc.setPitchCurveOn (true, false);
            proc.apvts.state.setProperty ("nlTool", 1, nullptr);
        }
        if (v == 2) { proc.cubeTurn (psy::cube::R * 2); proc.cubeTurn (psy::cube::U * 2); proc.cubeTurn (psy::cube::F * 2 + 1); }
        proc.playingStep = 5;
        for (int i = 0; i < 4; ++i) proc.uiNotes[(size_t) i] = 0;
        proc.uiNotes[2] = (1u << (66 - 64)) | (1u << (73 - 64));
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        ed->setVisible (true);
        ed->resized();
        if (v == 2) if (auto* b = dynamic_cast<juce::Button*> (ed->findChildWithID ("cubeButton"))) if (b->onClick) b->onClick();
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        static const char* nm[] = { "lead", "kurve", "wuerfel", "bass", "melodie" };
        auto f = outDir.getChildFile (juce::String ("gen_") + nm[v] + "_s" + juce::String (skin) + ".png");
        f.deleteFile();
        if (auto os = f.createOutputStream()) juce::PNGImageFormat().writeImageToStream (img, *os);
        std::cout << "geschrieben: " << f.getFullPathName() << std::endl;
    }
    // XYZ-PAD: neue Formen, gekippt, Überblenden, Zen-Garten
    struct XyzShot { const char* name; int mode; float shape, tilt, turn, morph; int mode2, world; float z; };
    const XyzShot xs[] = { { "torus", psy::xyz::Torus, 1.0f / 7.0f, 0.0f, 0.0f, 0.0f, 1, 0, 0.5f },
                           { "torus_gekippt", psy::xyz::Torus, 4.0f / 7.0f, 0.6f, 0.3f, 0.0f, 1, 0, 0.5f },
                           { "blume", psy::xyz::Blume, 0.0f, 0.0f, 0.0f, 0.0f, 1, 0, 0.8f },
                           { "stern", psy::xyz::Stern, 4.0f / 7.0f, 0.0f, 0.0f, 0.0f, 1, 0, 0.2f },
                           { "morph", psy::xyz::Torus, 1.0f / 7.0f, 0.0f, 0.0f, 0.5f, psy::xyz::Blume, 0, 0.5f },
                           { "zen_blume", psy::xyz::Blume, 0.0f, 0.0f, 0.0f, 0.0f, 1, 1, 0.6f },
                           { "zen_spirale", psy::xyz::Spirale, 2.0f / 7.0f, 0.0f, 0.0f, 0.0f, 1, 1, 0.9f },
                           // 26.12. (3): ARCADE
                           { "pong", psy::xyz::Pong, 0.0f, 0.0f, 0.0f, 0.0f, 1, 0, 0.5f },
                           { "asteroids", psy::xyz::Asteroids, 1.0f / 7.0f, 0.0f, 0.0f, 0.0f, 1, 0, 0.5f },
                           { "snake", psy::xyz::Snake, 2.0f / 7.0f, 0.0f, 0.0f, 0.0f, 1, 0, 0.5f },
                           { "maze", psy::xyz::Maze, 0.0f, 0.0f, 0.0f, 0.0f, 1, 0, 0.5f },
                           // selbst gespielt (Name beginnt mit „spiel_“): die Maus wird nachgestellt
                           { "start_maze", psy::xyz::Maze, 0.0f, 0.0f, 0.0f, 0.0f, 1, 0, 0.5f },
                           { "start_snake", psy::xyz::Snake, 0.0f, 0.0f, 0.0f, 0.0f, 1, 0, 0.5f },
                           { "spiel_ende_maze", psy::xyz::Maze, 0.0f, 0.0f, 0.0f, 0.0f, 1, 0, 0.5f },
                           { "spiel_pause_maze", psy::xyz::Maze, 0.0f, 0.0f, 0.0f, 0.0f, 1, 0, 0.5f },
                           { "spiel_pong", psy::xyz::Pong, 0.0f, 0.0f, 0.0f, 0.0f, 1, 0, 0.5f },
                           { "spiel_asteroids", psy::xyz::Asteroids, 0.0f, 0.0f, 0.0f, 0.0f, 1, 0, 0.5f },
                           { "spiel_snake", psy::xyz::Snake, 0.0f, 0.0f, 0.0f, 0.0f, 1, 0, 0.5f },
                           { "spiel_maze", psy::xyz::Maze, 0.0f, 0.0f, 0.0f, 0.0f, 1, 0, 0.5f } };
    for (const auto& x : xs)
    {
        auto procPtr = std::make_unique<FractalKeysProcessor>(); auto& proc = *procPtr;
        proc.prepareToPlay (48000.0, 512);
        proc.setParamIndex ("mode", 2); proc.setParamIndex ("cat", 0);
        proc.apvts.state.setProperty ("xyzPage", true, nullptr);
        proc.apvts.state.setProperty ("xyzWorld", x.world, nullptr);
        setFloat (proc, "xyzOn", 1.0f);
        proc.setParamIndex ("xyzMode", x.mode);
        proc.setParamIndex ("xyzMode2", x.mode2);
        setFloat (proc, "xyzShape", x.shape); setFloat (proc, "xyzTilt", x.tilt); setFloat (proc, "xyzTurn", x.turn); setFloat (proc, "xyzMorph", x.morph);
        setFloat (proc, "xyzSize", 0.9f); setFloat (proc, "xyzZMove", 0.8f); setFloat (proc, "xyzZ", x.z);
        proc.setParamIndex ("xyzRate", 3);
        proc.setParamIndex ("xyzCcX2", 74); setFloat (proc, "xyzAmtX2", -0.3f);
        TestPlayHead ph; ph.bpm = 145.0; proc.setPlayHead (&ph);
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        ed->setVisible (true);
        ed->resized();
        if (auto* view = dynamic_cast<XyzPadView*> (ed->findChildWithID ("xyzPad")))
        {
            const bool self = juce::String (x.name).startsWith ("spiel_");
            view->setSelfPlayForTest (self || juce::String (x.name).startsWith ("start_"));
            auto& arc = view->arcadeForTest();
            if (self) { view->advance (0.016f); arc.start (11); }
            for (int t = 0; t < (self ? 2600 : 220); ++t)
            {
                juce::AudioBuffer<float> buf (2, 512); juce::MidiBuffer midi;
                for (int b = 0; b < (t % 2 ? 1 : 2); ++b) { midi.clear(); proc.processBlock (buf, midi); ph.samples += 512; }
                const juce::String nm (x.name);
                if (self && nm.contains ("ende_")) { if (t < 700) arc.autopilotForTest(); else arc.setMouseUnits (0.0f, 0.0f, true); }
                else if (self && nm.contains ("pause_") && t > 900) { arc.setMouseUnits (0.0f, 0.0f, false); if (t > 980) break; }
                else if (self) { arc.autopilotForTest(); if (t > 900 && arc.sparksForTest() > 14) break; }   // Bild mitten in der Aktion
                view->advance (0.016f);
            }
        }
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        auto f = outDir.getChildFile (juce::String ("xyz_") + x.name + "_s" + juce::String (skin) + ".png");
        f.deleteFile();
        if (auto os = f.createOutputStream()) juce::PNGImageFormat().writeImageToStream (img, *os);
        std::cout << "geschrieben: " << f.getFullPathName() << std::endl;
        proc.setPlayHead (nullptr);
        ed.reset();
    }
    return 0;
}

// 26.12.: Bedienung mit der Maus nachstellen (Klicks und Ziehen auf den neuen Flächen) – findet Abstürze und tote Flächen
static juce::Component* findById (juce::Component& root, const juce::String& id)
{
    if (root.getComponentID() == id) return &root;
    for (auto* c : root.getChildren()) if (auto* f = findById (*c, id)) return f;
    return nullptr;
}
static juce::MouseEvent mouseAt (juce::Component& c, juce::Point<float> p, juce::Point<float> down, int clicks = 1, bool dragged = false,
                                 juce::ModifierKeys mods = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier))
{
    const auto t = juce::Time::getCurrentTime();
    return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), p, mods, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, t, down, t, clicks, dragged);
}
static void clickAt (juce::Component& c, juce::Point<float> p, int clicks = 1) { c.mouseDown (mouseAt (c, p, p, clicks)); c.mouseUp (mouseAt (c, p, p, clicks)); }
static int runClickTests()
{
    int fails = 0;
    auto check = [&fails] (bool ok, const char* what) { std::printf ("%s  %s\n", ok ? "OK  " : "FAIL", what); if (! ok) ++fails; };
    for (int m = psy::xyz::Pong; m <= psy::xyz::Maze; ++m)
    {   // 26.12. (nachts): ARCADE mit echter Maus – auch wenn Mittelpunkt und Größe des Pads ganz woanders stehen
        auto procPtr = std::make_unique<FractalKeysProcessor>(); auto& proc = *procPtr;
        proc.prepareToPlay (48000.0, 512);
        proc.apvts.state.setProperty ("xyzPage", true, nullptr);
        setFloat (proc, "xyzOn", 1.0f);
        setFloat (proc, "xyzX", 0.95f); setFloat (proc, "xyzY", 0.05f); setFloat (proc, "xyzSize", 1.0f); setFloat (proc, "xyzZMove", 1.0f); setFloat (proc, "xyzGlide", 0.0f);
        proc.setParamIndex ("xyzMode", m);
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        ed->setVisible (true); ed->resized();
        auto* view = dynamic_cast<XyzPadView*> (ed->findChildWithID ("xyzPad"));
        if (view == nullptr) { check (false, "ARCADE: Seite da"); continue; }
        view->setSelfPlayForTest (true); view->advance (0.016f);
        auto& arc = view->arcadeForTest(); const auto f = arc.fieldBounds();
        check (view->getLocalBounds().toFloat().contains (f) && f.getWidth() > 480.0f, "ARCADE: das Spielfeld ist ganz zu sehen, egal wo der Mittelpunkt steht");
        check (arc.state() == ArcadeScreen::Ready, "ARCADE: wartet auf den Klick");
        clickAt (*view, f.getCentre());
        check (arc.state() == ArcadeScreen::Playing, "ARCADE: Klick ins Feld startet");
        std::array<int, 3> lo { { 127, 127, 127 } }, hi { { 0, 0, 0 } };
        bool sawOver = false, restarted = false;
        for (int t = 0; t < 60 * 90; ++t)
        {
            arc.autopilotForTest(); view->advance (0.016f);
            if (arc.state() == ArcadeScreen::Over) { sawOver = true; for (int k = 0; k < 60; ++k) view->advance (0.016f); clickAt (*view, f.getCentre()); restarted = arc.state() == ArcadeScreen::Playing; }
            juce::AudioBuffer<float> buf (2, 512); juce::MidiBuffer midi; proc.processBlock (buf, midi);
            for (const auto md : midi) { const auto msg = md.getMessage(); if (msg.isController()) for (int a = 0; a < 3; ++a) if (msg.getControllerNumber() == 20 + a) { lo[(size_t) a] = std::min (lo[(size_t) a], msg.getControllerValue()); hi[(size_t) a] = std::max (hi[(size_t) a], msg.getControllerValue()); } }
        }
        std::printf ("      Spiel %d: X %d..%d  Y %d..%d  Z %d..%d  Punkte %d  Ende gesehen %d\n", m - (int) psy::xyz::Pong, lo[0], hi[0], lo[1], hi[1], lo[2], hi[2], arc.score(), (int) sawOver);
        check (hi[0] - lo[0] > 60 && hi[1] - lo[1] > 60 && hi[2] - lo[2] > 20, "ARCADE: X, Y und Z kommen als CC an und nutzen einen weiten Bereich");
        check (! sawOver || restarted, "ARCADE: nach dem Ende startet ein Klick die naechste Partie");
        if (arc.state() != ArcadeScreen::Playing) arc.start (3);
        for (int k = 0; k < 60; ++k) { arc.autopilotForTest(); view->advance (0.016f); }
        view->mouseMove (mouseAt (*view, { f.getRight() + 200.0f, f.getCentreY() }, {}));
        for (int k = 0; k < 60; ++k) view->advance (0.016f);
        check (arc.isPaused(), "ARCADE: Maus aus dem Feld = Pause");
        view->mouseMove (mouseAt (*view, f.getCentre(), {}));
        for (int k = 0; k < 3; ++k) view->advance (0.016f);
        check (arc.running(), "ARCADE: Maus zurueck = weiter");
        view->setSelfPlayForTest (false); view->advance (0.016f);
        check (! proc.xyzGameLive.load(), "ARCADE: Automatik uebernimmt wieder");
        proc.setParamIndex ("xyzMode", psy::xyz::Kreis); view->advance (0.016f);
        auto img = view->createComponentSnapshot (view->getLocalBounds(), true, 1.0f); (void) img;
        ed.reset();
    }
    {   // Akkordseite EINFACH
        auto procPtr = std::make_unique<FractalKeysProcessor>(); auto& proc = *procPtr;
        proc.prepareToPlay (48000.0, 512);
        proc.setParamIndex ("root", 6);
        proc.setParamIndex ("module", FractalKeysProcessor::ModChords);
        proc.apvts.state.setProperty ("view", 7, nullptr);
        proc.apvts.state.setProperty ("chordIntroSeen", true, nullptr);
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        ed->setVisible (true); ed->resized();
        auto* easy = dynamic_cast<ChordEasyPanel*> (findById (*ed, "chordEasy"));
        check (easy != nullptr && easy->isVisible() && proc.getProgression().empty() && proc.progKeyMode() == 2, "Klick-Test: Akkordseite oeffnet auf EINFACH; ohne Folge ist jede Taste ein Akkord");
        if (easy != nullptr)
        {
            clickAt (*easy, easy->styleRect (1).getCentre().toFloat());
            const auto afterStyle = proc.getProgression();
            check (afterStyle.size() >= 3 && (int) proc.apvts.state.getProperty ("chordStyle", -1) == 1 && proc.param ("progRhythm") == psy::harmony::PsyStabs && proc.progKeyMode() == 0,
                   "Klick-Test: Stil HITECH STABS -> neue Folge, Psy-Stabs, 'Die Folge spielt'");
            clickAt (*easy, easy->keyModeRect (1).getCentre().toFloat());
            const bool k2 = proc.param ("progKeys") == 2;
            clickAt (*easy, easy->keyModeRect (0).getCentre().toFloat());
            check (k2 && proc.param ("progKeys") == 0, "Klick-Test: Umschalten 'Jede Taste = ein Akkord' und zurueck");
            bool changedOnce = false;
            for (int i = 0; i < 4 && ! changedOnce; ++i)
            {
                clickAt (*easy, easy->diceRectAt (0).getCentre().toFloat());
                const auto now = proc.getProgression();
                changedOnce = now.size() != afterStyle.size();
                for (size_t k = 0; ! changedOnce && k < now.size(); ++k) changedOnce = now[k].root != afterStyle[k].root || now[k].minor != afterStyle[k].minor || now[k].ext != afterStyle[k].ext;
            }
            const int rhythmBefore = proc.param ("progRhythm");
            clickAt (*easy, easy->diceRectAt (1).getCentre().toFloat());
            clickAt (*easy, easy->diceRectAt (2).getCentre().toFloat());
            clickAt (*easy, easy->undoRectAt().getCentre().toFloat());
            check (changedOnce && rhythmBefore == psy::harmony::PsyStabs && ! proc.getProgression().empty(), "Klick-Test: Wuerfel NEUE AKKORDE / NEUE SPIELWEISE / ALLES und Rueckgaengig laufen durch");
            // Seite neu zeichnen (mit Folge)
            auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
            check (img.isValid(), "Klick-Test: Akkordseite zeichnet sich nach den Klicks");
        }
    }
    {   // Generator: Kurve ziehen, Zauberwürfel anklicken
        auto procPtr = std::make_unique<FractalKeysProcessor>(); auto& proc = *procPtr;
        proc.prepareToPlay (48000.0, 512);
        proc.setParamIndex ("mode", 2); proc.setParamIndex ("cat", 0); proc.dice();
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        ed->setVisible (true); ed->resized();
        auto* curveBtn = dynamic_cast<juce::Button*> (findById (*ed, "curveButton"));
        auto* cubeBtn = dynamic_cast<juce::Button*> (findById (*ed, "cubeButton"));
        auto* sv = findById (*ed, "stepView");
        check (curveBtn != nullptr && cubeBtn != nullptr && sv != nullptr, "Klick-Test: Knoepfe KURVE und ZAUBERWUERFEL und die Pianoroll sind da");
        if (curveBtn != nullptr && cubeBtn != nullptr && sv != nullptr)
        {
            // 26.12. (2): gezeichnet wird im NOTEN-LFO-Feld neben dem Kreis (Stift und Punkte); die Pianoroll zeigt die Linie nur an
            auto* lv = dynamic_cast<NoteLfoView*> (findById (*ed, "noteLfoView"));
            check (lv != nullptr && lv->isVisible() && lv->getWidth() >= 200 && lv->getHeight() >= 120, "Klick-Test: Feld NOTEN-LFO ist da und gross genug");
            if (lv != nullptr)
            {
                auto degreesOf = [&proc] { std::vector<int> d; for (auto& st : proc.getPattern().steps) if (st.on) d.push_back (st.degree); return d; };
                auto isRising = [] (const std::vector<int>& d) { for (size_t i = 1; i < d.size(); ++i) if (d[i] < d[i - 1]) return false; return true; };
                auto rhythmOf = [&proc] { std::vector<int> r; const auto q = proc.getPattern(); for (int i = 0; i < q.length(); ++i) if (q.steps[(size_t) i].on) r.push_back (i); return r; };
                const auto rhythm0 = rhythmOf();
                // jede freie Note sitzt genau auf der Stufe, die die Form an ihrer Stelle vorgibt (unabhängig vom gewürfelten Rhythmus)
                auto onShape = [&proc]
                {
                    const auto q = proc.getPattern(); const auto sh = proc.noteLfo();
                    for (int i = 0; i < q.length(); ++i)
                    {
                        const auto& st = q.steps[(size_t) i];
                        if (st.on && ! st.locked && st.degree != psy::pitchcurve::degreeFor (psy::notelfo::valueAt (sh, psy::pitchcurve::stepPos (i, q.length())), proc.pcLowest(), proc.pcRange())) return false;
                    }
                    return true;
                };
                const auto pl = lv->plotArea();
                // STIFT: Feld ist aus -> von links unten nach rechts oben malen schaltet ein und ergibt eine aufsteigende Melodie
                lv->setTool (NoteLfoView::Pen);
                const juce::Point<float> a (pl.getX(), pl.getBottom()), b (pl.getRight(), pl.getY());
                lv->mouseDown (mouseAt (*lv, a, a));
                for (int i = 1; i <= 20; ++i) { const auto q = a + (b - a) * ((float) i / 20.0f); lv->mouseDrag (mouseAt (*lv, q, a, 1, true)); }
                lv->mouseUp (mouseAt (*lv, b, a, 1, true));
                const auto up = degreesOf();
                const auto drawn = proc.noteLfo();
                check (proc.flag ("pcOn") && isRising (up) && up.back() > up.front() && onShape() && rhythmOf() == rhythm0 && drawn.n <= 4
                       && drawn.p[0].y < 0.05f && drawn.p[(size_t) (drawn.n - 1)].y > 0.95f,
                       "Klick-Test: NOTEN-LFO, Stift von links unten nach rechts oben -> aufsteigende Melodie, Rhythmus bleibt");
                // PUNKTE: Klick in die Mitte oben = neuer Punkt -> Berg; Punkt ziehen; Doppelklick darauf = wieder weg
                lv->setTool (NoteLfoView::Points);
                proc.setNoteLfo (psy::notelfo::shape (7), true);
                const juce::Point<float> mid (pl.getCentreX(), pl.getY());
                clickAt (*lv, mid);
                const auto hill = proc.noteLfo();
                check (hill.n == 3 && std::abs (hill.p[1].x - 0.5f) < 0.02f && hill.p[1].y > 0.97f && onShape(),
                       "Klick-Test: NOTEN-LFO, Punkte: Klick setzt einen Punkt -> die Melodie steigt zur Mitte und faellt wieder");
                const juce::Point<float> low (pl.getCentreX() + pl.getWidth() * 0.2f, pl.getCentreY());
                lv->mouseDown (mouseAt (*lv, mid, mid));
                for (int i = 1; i <= 8; ++i) lv->mouseDrag (mouseAt (*lv, mid + (low - mid) * ((float) i / 8.0f), mid, 1, true));
                lv->mouseUp (mouseAt (*lv, low, mid, 1, true));
                const auto moved = proc.noteLfo();
                check (moved.n == 3 && std::abs (moved.p[1].x - 0.7f) < 0.03f && std::abs (moved.p[1].y - 0.5f) < 0.03f, "Klick-Test: NOTEN-LFO, Punkte: Punkt laesst sich frei ziehen (seitlich und in der Hoehe)");
                lv->mouseDown (mouseAt (*lv, low, low, 2));
                lv->mouseDoubleClick (mouseAt (*lv, low, low, 2));
                lv->mouseUp (mouseAt (*lv, low, low, 2));
                check (proc.noteLfo().n == 2, "Klick-Test: NOTEN-LFO, Punkte: Doppelklick auf einen Punkt loescht ihn");
                // Würfeln: neuer Rhythmus, die Töne folgen weiter der Form
                proc.setNoteLfo (drawn, true);
                bool follows = true; for (int i = 0; i < 4; ++i) { proc.dice(); if (! isRising (degreesOf())) follows = false; }
                check (follows, "Klick-Test: NOTEN-LFO an + Wuerfeln -> die Toene folgen weiter der gezeichneten Form");
                // aus und wieder an: die gezeichnete Form bleibt (kein Anlegen an das Pattern)
                if (curveBtn->onClick) curveBtn->onClick();
                check (! proc.flag ("pcOn"), "Klick-Test: Knopf KURVE schaltet den Noten-LFO aus");
                if (curveBtn->onClick) curveBtn->onClick();
                check (proc.flag ("pcOn") && proc.noteLfo() == drawn, "Klick-Test: wieder an -> die gezeichnete Form ist noch da");
                // Speichern und Laden
                juce::MemoryBlock mb; proc.getStateInformation (mb);
                auto q2 = std::make_unique<FractalKeysProcessor>(); q2->setStateInformation (mb.getData(), (int) mb.getSize());
                check (q2->flag ("pcOn") && q2->noteLfo() == drawn, "Klick-Test: NOTEN-LFO wird mit dem Projekt gespeichert und geladen");
                auto img1 = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
                check (img1.isValid(), "Klick-Test: Seite zeichnet sich mit Noten-LFO");
                // die Pianoroll zieht die Form nicht mehr: ein Zug dort ändert sie nicht
                const juce::Point<float> ra (60.0f, 20.0f), rb ((float) sv->getWidth() - 8.0f, 60.0f);
                sv->mouseDown (mouseAt (*sv, ra, ra));
                sv->mouseDrag (mouseAt (*sv, rb, ra, 1, true));
                sv->mouseUp (mouseAt (*sv, rb, ra, 1, true));
                check (proc.noteLfo() == drawn, "Klick-Test: Ziehen in der Pianoroll laesst die Form in Ruhe");
                if (curveBtn->onClick) curveBtn->onClick();
            }
            check (! proc.flag ("pcOn"), "Klick-Test: Kurve wieder aus");
            if (cubeBtn->onClick) cubeBtn->onClick();
            auto* cv = dynamic_cast<CubeView*> (findById (*ed, "cubeView"));
            check (cv != nullptr && cv->isVisible(), "Klick-Test: Zauberwuerfel oeffnet sich");
            if (cv != nullptr)
            {
                auto img0 = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);   // einmal zeichnen: legt die Klick-Flächen an
                (void) img0;
                const auto ca = cv->cubeArea();
                const auto before = proc.getPattern();
                clickAt (*cv, { ca.getCentreX(), ca.getCentreY() - ca.getHeight() * 0.22f });   // obere Seite
                const int after1 = proc.cubeMoveCount();
                clickAt (*cv, { ca.getCentreX() - ca.getWidth() * 0.12f, ca.getCentreY() + ca.getHeight() * 0.15f });   // vordere Seite (links)
                const int after2 = proc.cubeMoveCount();
                check (after1 == 1 && after2 == 2, "Klick-Test: Klick auf die obere und die vordere Seite des Wuerfels dreht je einmal");
                proc.cubeSolve();
                bool same = true; const auto now = proc.getPattern();
                for (int i = 0; i < before.length() && i < now.length(); ++i) if (before.steps[(size_t) i].on != now.steps[(size_t) i].on || before.steps[(size_t) i].degree != now.steps[(size_t) i].degree) same = false;
                check (same, "Klick-Test: LOESEN bringt das Pattern von vor den Klicks zurueck");
            }
        }
    }
    {   // XYZ-Pad: Aufnahme mit der Maus, Mausrad = Z
        auto procPtr = std::make_unique<FractalKeysProcessor>(); auto& proc = *procPtr;
        proc.prepareToPlay (48000.0, 512);
        proc.apvts.state.setProperty ("xyzPage", true, nullptr);
        setFloat (proc, "xyzOn", 1.0f);
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        ed->setVisible (true); ed->resized();
        auto* view = dynamic_cast<XyzPadView*> (ed->findChildWithID ("xyzPad"));
        check (view != nullptr, "Klick-Test: Seite XYZ-PAD ist da");
        if (view != nullptr)
        {
            const auto pad = view->padBounds();
            view->armRecordingForTest();
            const juce::Point<float> a (pad.getX() + pad.getWidth() * 0.2f, pad.getCentreY()), b (pad.getX() + pad.getWidth() * 0.8f, pad.getY() + pad.getHeight() * 0.2f);
            view->mouseDown (mouseAt (*view, a, a));
            for (int i = 1; i <= 24; ++i)
            {
                juce::Thread::sleep (25);
                const auto q = a + (b - a) * ((float) i / 24.0f);
                view->mouseDrag (mouseAt (*view, q, a, 1, true));
                view->advance (0.025f);
            }
            view->mouseUp (mouseAt (*view, b, a, 1, true));
            const auto rec = proc.xyzRecording();
            check (rec.n == psy::xyz::maxRec && proc.param ("xyzMode") == psy::xyz::Aufnahme && rec.p[0].x < 0.3f && rec.p[(size_t) (rec.n * 3 / 4)].x > 0.55f,
                   "Klick-Test: im Pad gezogen bei AUFNEHMEN -> Aufnahme mit 256 Punkten, Bewegung AUFNAHME ist gewaehlt");
            const float z0 = proc.apvts.getRawParameterValue ("xyzZ")->load();
            juce::MouseWheelDetails wd; wd.deltaX = 0.0f; wd.deltaY = 0.5f; wd.isReversed = false; wd.isSmooth = false; wd.isInertial = false;
            view->mouseWheelMove (mouseAt (*view, pad.getCentre(), pad.getCentre(), 1, false, juce::ModifierKeys()), wd);
            check (proc.apvts.getRawParameterValue ("xyzZ")->load() > z0, "Klick-Test: Mausrad ueber dem Pad macht Z groesser");
            for (int t = 0; t < 30; ++t) view->advance (0.032f);
            auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
            check (img.isValid(), "Klick-Test: XYZ-Pad zeichnet sich nach der Aufnahme");
        }
    }
    std::printf ("Klick-Tests gesamt: %s (%d Fehler)\n", fails == 0 ? "alle bestanden" : "FEHLER", fails);
    return fails;
}

// 26.12.: Messung – wie lange dauert es, das XYZ-Pad einmal zu zeichnen (Punkt in Bewegung, STERNE-Bahn bzw. Kreis)?
static int runPadBench()
{
    // 26.12. (nachts): zuerst die Spiele, nur der Spielbildschirm (laeuft mit 60 Bildern pro Sekunde), normal und doppelt aufgeloest
    for (int m = psy::xyz::Pong; m <= psy::xyz::Maze; ++m)
    {
        auto procPtr = std::make_unique<FractalKeysProcessor>(); auto& proc = *procPtr;
        proc.prepareToPlay (48000.0, 512);
        proc.apvts.state.setProperty ("xyzPage", true, nullptr);
        proc.setParamIndex ("xyzMode", m);
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        ed->setVisible (true); ed->resized();
        auto* view = dynamic_cast<XyzPadView*> (ed->findChildWithID ("xyzPad"));
        if (view == nullptr) return 1;
        view->setSelfPlayForTest (true); view->advance (0.016f);
        auto& arc = view->arcadeForTest(); arc.start (11);
        for (int t = 0; t < 900; ++t) { arc.autopilotForTest(); view->advance (0.016f); }
        const auto part = arc.bounds().getSmallestIntegerContainer();
        for (float sc : { 1.0f, 2.0f })
        {
            double sum = 0.0, worst = 0.0;
            for (int t = 0; t < 200; ++t)
            {
                arc.autopilotForTest(); view->advance (0.016f);
                const double t0 = juce::Time::getMillisecondCounterHiRes(); auto img = view->createComponentSnapshot (part, true, sc); (void) img;
                const double ms = juce::Time::getMillisecondCounterHiRes() - t0; sum += ms; if (t > 2) worst = std::max (worst, ms);
            }
            std::printf ("PADBENCH Spiel %d, Aufloesung %.0fx: %.2f ms pro Bild, laengstes %.2f ms\n", m - (int) psy::xyz::Pong, (double) sc, sum / 200.0, worst);
        }
        ed.reset();
    }
    for (int variant = 0; variant < 2; ++variant)
    {
        auto procPtr = std::make_unique<FractalKeysProcessor>(); auto& proc = *procPtr;
        proc.prepareToPlay (48000.0, 512);
        proc.setParamIndex ("mode", 2); proc.setParamIndex ("cat", 0);
        proc.apvts.state.setProperty ("xyzPage", true, nullptr);
        setFloat (proc, "xyzOn", 1.0f);
        proc.setParamIndex ("xyzMode", variant == 0 ? psy::xyz::Kreis : psy::xyz::Lissajous);
        setFloat (proc, "xyzSize", 0.9f);
        proc.setParamIndex ("xyzRate", 2);
        TestPlayHead ph; ph.bpm = 145.0; proc.setPlayHead (&ph);
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        ed->setVisible (true);
        ed->resized();
        auto* view = dynamic_cast<XyzPadView*> (ed->findChildWithID ("xyzPad"));
        if (view == nullptr) { std::printf ("kein Pad\n"); return 1; }
        auto step = [&]
        {
            juce::AudioBuffer<float> buf (2, 512); juce::MidiBuffer midi;
            for (int b = 0; b < 3; ++b) { midi.clear(); proc.processBlock (buf, midi); ph.samples += 512; }
            view->advance (0.032f);
        };
        for (int t = 0; t < 80; ++t) step();   // Schweif aufbauen
        const int frames = 200;
        const double t0 = juce::Time::getMillisecondCounterHiRes();
        for (int t = 0; t < frames; ++t) { step(); auto img = view->createComponentSnapshot (view->getLocalBounds(), true, 1.0f); (void) img; }
        const double ms = (juce::Time::getMillisecondCounterHiRes() - t0) / frames;
        std::printf ("PADBENCH %s: %.2f ms pro Bild (ganze Seite XYZ-PAD, %d Bilder)\n", variant == 0 ? "Kreis" : "Lissajous", ms, frames);
        const auto padOnly = juce::Rectangle<int> (0, 0, std::min (view->getWidth(), view->getHeight()), view->getHeight());
        const double t1 = juce::Time::getMillisecondCounterHiRes();
        for (int t = 0; t < frames; ++t) { step(); auto img = view->createComponentSnapshot (padOnly, true, 1.0f); (void) img; }
        std::printf ("PADBENCH %s: %.2f ms pro Bild (nur das Pad links)\n", variant == 0 ? "Kreis" : "Lissajous", (juce::Time::getMillisecondCounterHiRes() - t1) / frames);
        proc.setPlayHead (nullptr);
        ed.reset();
    }
    return 0;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc > 1 && juce::String (argv[1]) == "--padbench") return runPadBench();
    if (argc > 1 && juce::String (argv[1]) == "--klick") return runClickTests() == 0 ? 0 : 1;
    if (argc > 2 && juce::String (argv[1]) == "--nacht") return runNightShots (juce::File { juce::String (argv[2]) }, argc > 3 ? juce::String (argv[3]).getIntValue() : 0);
    if (argc > 2 && juce::String (argv[1]) == "--skins")
    {
        // 15.12.: Generator (Lead, 16tel, Modifier an) in jedem Skin, dazu ein 2x-Ausschnitt der rechten Seite
        const juce::File outDir { juce::String (argv[2]) };
        outDir.createDirectory();
        for (int sk = 0; sk < Design::Skin::names().size(); ++sk)
        {
            Design::skinOverride() = sk;
            FractalKeysProcessor proc;
            proc.setParamIndex ("mode", 2);
            proc.setParamIndex ("cat", 0);
            proc.setParamIndex ("genLevel", 6);
            proc.setParamIndex ("modMode", 2);
            proc.dice();
            proc.playingStep = 5;
            std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
            ed->setVisible (true);
            ed->resized();
            auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
            auto f = outDir.getChildFile ("skin_" + juce::String (sk) + ".png");
            f.deleteFile();
            if (auto os = f.createOutputStream()) juce::PNGImageFormat().writeImageToStream (img, *os);
            const auto b = ed->getLocalBounds();
            auto crop = ed->createComponentSnapshot (juce::Rectangle<int> (b.getWidth() - 560, 100, 560, 520).getIntersection (b), true, 2.0f);
            auto f2 = outDir.getChildFile ("skin_" + juce::String (sk) + "_rechts.png");
            f2.deleteFile();
            if (auto os = f2.createOutputStream()) juce::PNGImageFormat().writeImageToStream (crop, *os);
            std::cout << "geschrieben: " << f.getFullPathName() << std::endl;
            ed.reset();
        }
        // 18.12.: LEAD mit KREIS in jedem Skin (Dateiname bleibt geometrie_<n>.png)
        for (int sk = 0; sk < Design::Skin::names().size(); ++sk)
        {
            Design::skinOverride() = sk;
            auto procPtr = std::make_unique<FractalKeysProcessor>(); auto& proc = *procPtr;
            proc.setParamIndex ("mode", 2);
            proc.setParamIndex ("cat", 0);
            proc.setParamIndex ("orbCorners", 5); proc.setParamIndex ("orbCorners2", 3); proc.setParamIndex ("orbRot2", 2);
            proc.applyCircle (false);   // 18.12.: Seite GEOMETRIE ausgeblendet – der Kreis sitzt im LEAD-Generator
            proc.playingStep = 6;
            std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
            ed->setVisible (true);
            ed->resized();
            auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
            auto f = outDir.getChildFile ("geometrie_" + juce::String (sk) + ".png");
            f.deleteFile();
            if (auto os = f.createOutputStream()) juce::PNGImageFormat().writeImageToStream (img, *os);
            std::cout << "geschrieben: " << f.getFullPathName() << std::endl;
            ed.reset();
        }
        // 24.12.: Seite XYZ-PAD in jedem Skin (STERNE mit Bahn und Schweif, dazu eine Lissajous-Bewegung im ersten Skin)
        for (int sk = 0; sk < Design::Skin::names().size(); ++sk)
            for (int variant = 0; variant < (sk == 0 ? 3 : 1); ++variant)
            {
                Design::skinOverride() = sk;
                auto procPtr = std::make_unique<FractalKeysProcessor>(); auto& proc = *procPtr;
                proc.prepareToPlay (48000.0, 512);
                proc.setParamIndex ("mode", 2); proc.setParamIndex ("cat", 0);
                proc.apvts.state.setProperty ("xyzPage", true, nullptr);
                proc.apvts.state.setProperty ("xyzSeed", 7, nullptr);
                setFloat (proc, "xyzOn", 1.0f);
                proc.setParamIndex ("xyzMode", variant == 0 ? psy::xyz::Sterne : variant == 1 ? psy::xyz::Lissajous : psy::xyz::Planet);
                setFloat (proc, "xyzShape", variant == 1 ? 2.0f / 7.0f : 5.0f / 7.0f);
                setFloat (proc, "xyzSize", 0.9f);
                proc.setParamIndex ("xyzRate", 3);
                TestPlayHead ph; ph.bpm = 145.0; proc.setPlayHead (&ph);
                std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
                ed->setVisible (true);
                ed->resized();
                auto* view = dynamic_cast<XyzPadView*> (ed->findChildWithID ("xyzPad"));
                if (view != nullptr)
                {
                    if (variant == 0)
                    {
                        // zwei Schüsse wie mit der Maus: gezielt auf Sterne, die noch frei sind
                        for (int shot = 0; shot < 2; ++shot)
                        {
                            const auto& gm = view->gameState();
                            int target = -1;
                            for (int i = 0; i < gm.numStars; ++i) if (! gm.got[(size_t) i]) { target = i; break; }
                            if (target < 0) break;
                            const psy::xyz::Pt from { proc.xyzUiX.load(), proc.xyzUiY.load() };
                            const float dx = gm.stars[(size_t) target].x - from.x, dy = gm.stars[(size_t) target].y - from.y, d = std::max (0.01f, std::hypot (dx, dy));
                            view->shootForTest (from, { dx / d * 1.3f, dy / d * 1.3f });
                            for (int t = 0; t < 70; ++t)
                            {
                                juce::AudioBuffer<float> buf (2, 512); juce::MidiBuffer midi;
                                for (int b = 0; b < 3; ++b) { midi.clear(); proc.processBlock (buf, midi); ph.samples += 512; }
                                view->advance (0.032f);
                            }
                        }
                    }
                    for (int t = 0; t < 90; ++t)
                    {
                        juce::AudioBuffer<float> buf (2, 512); juce::MidiBuffer midi;
                        for (int b = 0; b < 3; ++b) { midi.clear(); proc.processBlock (buf, midi); ph.samples += 512; }
                        view->advance (0.032f);
                    }
                    if (variant == 0) std::cout << "XYZ-Screenshot: Bahn mit " << view->routeLength() << " Sternen" << std::endl;
                }
                auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
                auto f = outDir.getChildFile ("xyz_" + juce::String (sk) + (variant == 0 ? "" : variant == 1 ? "_lissajous" : "_planet") + ".png");
                f.deleteFile();
                if (auto os = f.createOutputStream()) juce::PNGImageFormat().writeImageToStream (img, *os);
                if (view != nullptr && sk == 0)
                {
                    auto crop = ed->createComponentSnapshot (view->getBounds().withWidth (std::min (view->getWidth(), view->getHeight())), true, 2.0f);
                    auto f2 = outDir.getChildFile ("xyz_" + juce::String (sk) + (variant == 0 ? "" : variant == 1 ? "_lissajous" : "_planet") + "_pad.png");
                    f2.deleteFile();
                    if (auto os = f2.createOutputStream()) juce::PNGImageFormat().writeImageToStream (crop, *os);
                }
                std::cout << "geschrieben: " << f.getFullPathName() << std::endl;
                proc.setPlayHead (nullptr);
                ed.reset();
            }
        return 0;
    }
    if (argc > 1 && juce::String (argv[1]) == "--arpprobe") return runArpProbe();
    if (argc > 1 && juce::String (argv[1]) == "--jamfuzz") { const int f = runJamFuzz (true); std::printf ("JAM-Fuzz: %d von 60 Seeds mit Fehler\n", f); return f == 0 ? 0 : 1; }
    if (argc > 1 && juce::String (argv[1]) == "--hoststress") { const int f = runHostStress (true); std::printf ("Host-Stress: %d Fehler\n", f); return f == 0 ? 0 : 1; }
    if (argc > 1 && juce::String (argv[1]) == "--loopstress") return runLoopStress() == 0 ? 0 : 1;
    if (argc > 1 && juce::String (argv[1]) == "--regdump") return runRegressionDump();
    if (argc > 1 && juce::String (argv[1]) == "--metrics") return runMetrics();
    if (argc > 1 && juce::String (argv[1]) == "--bench") return runBench();
    if (argc > 1 && juce::String (argv[1]) == "--hoertest") return runHoertest (argc > 2 ? juce::String (argv[2]) : juce::String ("hoertest"));
    if (argc > 1 && juce::String (argv[1]) == "--platform") return runPlatformCheck();
    if (argc > 1 && juce::String (argv[1]) == "--midi") return runMidiTests() == 0 ? 0 : 1;   // nur die MIDI-Tests (ohne Screenshots)
    if (argc > 1 && juce::String (argv[1]) == "--jam") return runJamTests() == 0 ? 0 : 1;     // nur die JAM-Tests   // nur die MIDI-Tests (ohne Screenshots)

    const juce::File outDir (argc > 1 ? juce::String (argv[1]) : juce::File::getCurrentWorkingDirectory().getFullPathName());
    outDir.createDirectory();

    for (int cat = 0; cat < 3; ++cat)
    {
        FractalKeysProcessor proc; proc.apvts.getRawParameterValue ("vel100")->store (0.0f);
        proc.setParamIndex ("mode", 2);
        proc.setParamIndex ("cat", cat);
        setFloat (proc, "genGlide", cat == 0 ? 0.0f : 0.5f);
        setFloat (proc, "genLegato", 0.4f);
        if (cat == 1) proc.setParamIndex ("genLength", 3);
        proc.dice();
        if (cat == 1) proc.glitch (false);
        if (cat != 1) proc.apvts.state.setProperty ("expert", true, nullptr);   // Experten-Zeile prüfen
        if (cat == 2) proc.transformPattern (psy::transform::Invert, {});
        proc.playingStep = 5;

        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        ed->setVisible (true);   // wie im Host (Treffer-Test für Modulations-Ringe)
        ed->resized();
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        auto f = outDir.getChildFile ("ui_" + juce::String (cat) + ".png");
        f.deleteFile();
        if (auto os = f.createOutputStream())
            juce::PNGImageFormat().writeImageToStream (img, *os);
        std::cout << "geschrieben: " << f.getFullPathName() << std::endl;
        ed.reset();
    }
    // Seite ARP & AKKORDE: Muster (Stern, Torus), Akkorde, Sequenzer
    struct Shot { const char* file; int sub; int muster; int ray; bool pole; int jc; int ji; int jcount; int jray; int jpole; };
    const Shot shots[] = { { "ui_3.png", 0, 1, 5, true, -1, 0, 1, -1, 1 }, { "ui_4.png", 1, 1, 5, true, -1, 0, 1, -1, 1 },
                           { "ui_5.png", 0, 6, 5, true, 1, 40, 68, 5, 1 }, { "ui_6.png", 0, 6, 5, true, 5, 9, 30, 4, 1 },
                           { "ui_7.png", 0, 6, 5, true, 4, 16, 24, 7, -1 }, { "ui_8.png", 9, 1, 5, true, -1, 0, 1, -1, 1 },
                           { "ui_9.png", 10, 1, 5, true, -1, 0, 1, -1, 1 }, { "ui_10.png", 11, 1, 5, true, -1, 0, 1, -1, 1 },
                           { "ui_11.png", 12, 1, 5, true, -1, 0, 1, -1, 1 }, { "ui_12.png", 13, 1, 5, true, -1, 0, 1, -1, 1 },
                           { "ui_13.png", 14, 1, 5, true, -1, 0, 1, -1, 1 }, { "ui_14.png", 15, 1, 5, true, -1, 0, 1, -1, 1 }, { "ui_15.png", 16, 1, 5, true, -1, 0, 1, -1, 1 }, { "ui_16.png", 17, 1, 5, true, -1, 0, 1, -1, 1 },
                           { "ui_17.png", 18, 6, 5, true, 7, 6, 12, -1, 1 }, { "ui_18.png", 19, 7, 5, true, -1, 0, 1, -1, 1 },
                           { "ui_19.png", 20, 8, 5, true, -1, 0, 1, -1, 1 }, { "ui_20.png", 21, 8, 5, true, -1, 0, 1, -1, 1 },
                           { "ui_21.png", 22, 1, 5, true, -1, 0, 1, -1, 1 }, { "ui_22.png", 23, 1, 5, true, -1, 0, 1, -1, 1 } };
    for (const auto& sh : shots)
    {
        FractalKeysProcessor proc; proc.apvts.getRawParameterValue ("vel100")->store (0.0f);
        proc.setParamIndex ("mode", 1);
        setFloat (proc, "arpOn", 1.0f);
        setFloat (proc, "arpSteps", 12.0f);
        setFloat (proc, "arpS3A", 5.0f);
        setFloat (proc, "arpS5A", 4.0f);
        setFloat (proc, "arpS8C", 0.5f);
        proc.setParamIndex ("arpMuster", sh.muster);
        proc.setParamIndex ("musterRay", sh.ray);
        setFloat (proc, "musterPole", sh.pole ? 1.0f : 0.0f);
        {
            std::vector<psy::Chord> pr { { 6, true }, { 7, false }, { 2, false }, { 1, false } };   // f#m G D C#
            pr[1].ext = 3; pr[2].len = 3; pr[3].locked = true; pr[0].bass = 6;
            proc.setProgression (pr);
        }
        setFloat (proc, "progOn", 1.0f);
        proc.playingChord = 1;
        proc.playingArpStep = 2;
        proc.lastOutputNote = 66 + 5;
        // Seiten: 1 KOSMOS, 3 DIALOG, 4 STIMMEN; Leiste: 9 = ARP, 13 = LFO, 1 = AKKORDE, 15 = MATRIX, 16 = EINSTELLUNGEN; 14 = KOSMOS mit Ringen
        proc.apvts.state.setProperty ("page", (sh.sub == 12 || sh.sub == 17) ? 4 : (sh.sub == 10 || sh.sub == 11) ? 3 : (sh.sub == 22 || sh.sub == 23) ? 0 : 1, nullptr);
        if (sh.sub == 22 || sh.sub == 23)
        {
            setFloat (proc, "arpOn", 0.0f); setFloat (proc, "progOn", 0.0f);
            proc.setParamIndex ("mode", 2);
            proc.setParamIndex ("cat", sh.sub == 22 ? 0 : 1);
            proc.apvts.state.setProperty ("expert", sh.sub == 22, nullptr);
            if (sh.sub == 23) proc.loadBassPreset (0); else proc.dice();
        }
        if (sh.sub == 19) { proc.kzViewMuster = 2; proc.kzChapterUi = 3; }
        proc.apvts.state.setProperty ("vUi", sh.sub == 17 ? 3 : 0, nullptr);
        proc.apvts.state.setProperty ("dock", sh.sub == 9 ? 1 : sh.sub == 13 ? 2 : 0, nullptr);
        {
            // aktives Modul passend zur Seite; AKKORDE / MATRIX / EINSTELLUNGEN sind eigene Seiten
            const int pg = (int) proc.apvts.state.getProperty ("page");
            int module = pg == 1 ? 1 : pg == 3 ? 2 : pg == 4 ? 3 : 0;
            int view = pg;
            if (sh.sub == 1) { module = 4; view = 7; }
            if (sh.sub == 15) view = 8;
            if (sh.sub == 16) view = 9;
            proc.setParamIndex ("module", module);
            proc.apvts.state.setProperty ("view", view, nullptr);
        }
        if (sh.sub == 0 || sh.sub == 14 || sh.sub == 18 || sh.sub == 19 || sh.sub >= 20) setFloat (proc, "arpOn", 0.0f);
        if (sh.sub == 20) { proc.setParamIndex ("geoForm", 1); setFloat (proc, "geoCplx", 0.5f); proc.kzStepUi = 5; setFloat (proc, "progOn", 0.0f); }
        if (sh.sub == 21) { proc.setParamIndex ("geoForm", 3); proc.setParamIndex ("geoSym", 2); setFloat (proc, "geoRot", 0.2f); setFloat (proc, "geoDist", 0.3f); proc.kzStepUi = 9; setFloat (proc, "progOn", 0.0f); }
        if (sh.sub == 18)
        {
            setFloat (proc, "journeyVar", 0.7f); setFloat (proc, "journeyArc", 0.8f); setFloat (proc, "journeyMotif", 0.5f);
            setFloat (proc, "journeyEndless", 1.0f);
            for (int c = 7; c < 13; ++c) setFloat (proc, ("jCh" + std::to_string (c)).c_str(), 1.0f);
            proc.jSeed = 4812u;
            proc.jOrderCount = 6;
            const int ord[] = { 3, 7, 0, 11, 5, 9 };
            for (int k = 0; k < 6; ++k) proc.jOrder[(size_t) k] = ord[k];
        }
        if (sh.sub == 1) proc.playingChord = 1;
        if (sh.sub == 14) { proc.setParamIndex ("arpMuster", 2); proc.setParamIndex ("mzDir", 4); proc.setParamIndex ("mzRhy", 1); }
        if (sh.sub == 13 || sh.sub == 14 || sh.sub == 15)
        {
            proc.assignLfoToParam (0, "mzChaos");
            proc.assignLfoToParam (1, "mzChaos");
            proc.assignLfoToParam (2, "mzRate");
            proc.assignLfoToParam (3, "noteLen");
            proc.assignLfoToParam (0, "lfo2Hz");
            proc.setSlotBypass (2, true);
            proc.setSlotAmount (1, -0.5f);
            proc.modSmoothed[0] = 0.25f; proc.modSmoothed[1] = -0.2f; proc.modSmoothed[3] = 0.3f;
        }
        if (sh.sub == 13)
        {
            proc.setParamIndex ("lfo1Shape", 8); setFloat (proc, "lfo3HzMode", 1.0f);
            proc.setLfoName (1, "Filter-Wobble");
            for (int i = 0; i < 4; ++i) { proc.lfoValUi[(size_t) i] = 0.6f - 0.4f * (float) i; proc.lfoPhaseUi[(size_t) i] = 0.2f * (float) (i + 1); }
            proc.slotValUi[0] = 0.4f; proc.slotValUi[1] = -0.3f;
        }
        proc.apvts.state.setProperty ("arpSub", sh.sub >= 9 ? 0 : sh.sub, nullptr);
        if (sh.sub == 12 || sh.sub == 17)
        {
            setFloat (proc, "voicesOn", 1.0f);
            proc.setParamIndex ("vgMode", 4); proc.setParamIndex ("vgMax", 3);
            setFloat (proc, "v2Lock", 1.0f);
            setFloat (proc, "vgHarm", 0.7f); setFloat (proc, "vgChaos", 0.35f);
            proc.voicesDemo();
        }
        else if (sh.sub >= 14) {}
        else if (sh.sub >= 10) { setFloat (proc, "dlgOn", 1.0f); proc.setParamIndex ("dlgMode", sh.sub == 10 ? 0 : 1); proc.dialogDemo(); }
        if (sh.sub == 9) proc.loadArpBank (6);
        proc.jChapter = sh.jc; proc.jIndex = sh.ji; proc.jCount = sh.jcount; proc.jRay = sh.jray; proc.jPole = sh.jpole;
        proc.jMask = (1 << 6) | (1 << 11) | (1 << 4);
        proc.lastInputNote = 66;
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        ed->resized();
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        auto f = outDir.getChildFile (sh.file);
        f.deleteFile();
        if (auto os = f.createOutputStream())
            juce::PNGImageFormat().writeImageToStream (img, *os);
        std::cout << "geschrieben: " << f.getFullPathName() << std::endl;
    }
    // Akkord-Erweiterungen: Längen- und Melodie-Bereich, Library-Browser
    for (int lt = 0; lt < 4; ++lt)
    {
        FractalKeysProcessor proc; proc.apvts.getRawParameterValue ("vel100")->store (0.0f);
        {
            std::vector<psy::Chord> pr { { 6, true }, { 7, false }, { 2, false }, { 1, false } };
            pr[1].ext = 3; pr[2].len = 3; pr[3].locked = true; pr[0].len = 5;
            proc.setProgression (pr);
        }
        setFloat (proc, "progOn", 1.0f);
        proc.setParamIndex ("module", 4);
        proc.apvts.state.setProperty ("view", 7, nullptr);
        proc.apvts.state.setProperty ("page", 1, nullptr);
        proc.apvts.state.setProperty ("chordLowTab", lt, nullptr);
        if (lt >= 2) { proc.setParamIndex ("progStyle", 1); proc.applyHarmonyStyle (1); }
        if (lt == 3) proc.apvts.state.setProperty ("chordExpert", false, nullptr);
        setFloat (proc, "progSpread", 0.85f);
        proc.setParamIndex ("progLenMode", lt == 0 ? 2 : 0);
        proc.setParamIndex ("progJourney", 2);
        proc.setParamIndex ("progTrans", 4);
        if (lt == 1) { proc.setParamIndex ("progMelody", 1); proc.setParamIndex ("progMelMode", 1); }
        proc.assignLfoToParam (0, "progSpread");
        proc.assignLfoToParam (1, "progLenK");
        proc.setSlotPolarity (1, 2);
        proc.playingChord = 1;
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        ed->setVisible (true);
        ed->resized();
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        auto f = outDir.getChildFile ("ui_" + juce::String (lt == 3 ? 28 : lt == 2 ? 27 : 23 + lt) + ".png");
        f.deleteFile();
        if (auto os = f.createOutputStream()) juce::PNGImageFormat().writeImageToStream (img, *os);
        std::cout << "geschrieben: " << f.getFullPathName() << std::endl;
    }
    {
        DesignGallery dg;
        auto img = dg.createComponentSnapshot (dg.getLocalBounds(), true, 1.0f);
        auto f = outDir.getChildFile ("ui_26.png");
        f.deleteFile();
        if (auto os = f.createOutputStream()) juce::PNGImageFormat().writeImageToStream (img, *os);
        std::cout << "geschrieben: " << f.getFullPathName() << std::endl;
    }
    {
        FractalKeysProcessor proc; proc.apvts.getRawParameterValue ("vel100")->store (0.0f);
        LibraryBrowser lb (proc, nullptr, nullptr);
        lb.setSize (1120, 836);
        auto img = lb.createComponentSnapshot (lb.getLocalBounds(), true, 1.0f);
        auto f = outDir.getChildFile ("ui_25.png");
        f.deleteFile();
        if (auto os = f.createOutputStream()) juce::PNGImageFormat().writeImageToStream (img, *os);
        std::cout << "geschrieben: " << f.getFullPathName() << std::endl;
    }
    {   // MELODIE-Seite (Phase 1): Kombination, Akkordfolge, einige Anschläge
        FractalKeysProcessor proc; proc.apvts.getRawParameterValue ("vel100")->store (0.0f);
        const std::vector<psy::Chord> pr { { 6, true }, { 2, false }, { 4, false }, { 1, false } };
        proc.setProgression (pr);
        proc.setParamIndex ("module", FractalKeysProcessor::ModMelody);
        proc.setParamIndex ("meInMode", 2);
        proc.melUiChord = pr[0].pack(); proc.melUiNext = pr[1].pack(); proc.melUiToNext = 3.0f;
        const int pairs[][3] = { { 54, 54, 57 }, { 56, 56, 61 }, { 57, 57, 61 }, { 59, 59, 62 }, { 61, 61, 66 } };
        int k = 0;
        for (auto& pa : pairs) proc.melUiPairs[(size_t) k++].store ((pa[0] + 1) | ((pa[1] + 1) << 8) | ((pa[2] + 1) << 16));
        proc.melUiPairCount = k;
        const auto hum = makeHumWav ({ { 54, 0.35 }, { 57, 0.35 }, { 61, 0.5 }, { 59, 0.3 }, { 57, 0.3 }, { 54, 0.7 } }, 44100.0, "fk_hum_shot");
        proc.importVoiceFile (hum);
        proc.waitForVoiceIdle (30000);
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        ed->setVisible (true);
        ed->resized();
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        auto f = outDir.getChildFile ("ui_29.png");
        f.deleteFile();
        if (auto os = f.createOutputStream()) juce::PNGImageFormat().writeImageToStream (img, *os);
        std::cout << "geschrieben: " << f.getFullPathName() << std::endl;
    }
    {   // Generator-Infozeile mit typischen Werten (Breite der Felder prüfen)
        FractalKeysProcessor proc; proc.apvts.getRawParameterValue ("vel100")->store (0.0f);
        proc.setParamIndex ("mode", 2);
        proc.dice();
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        ed->setVisible (true);
        ed->resized();
        NoteInfoBar* bar = nullptr;
        std::function<void (juce::Component&)> find = [&] (juce::Component& c)
        { for (auto* k : c.getChildren()) { if (auto* b = dynamic_cast<NoteInfoBar*> (k)) bar = b; else find (*k); } };
        find (*ed);
        if (bar != nullptr)
        {
            const char* v[] = { "14.00", "16.01", "0.0.3.119", "C#5", "127", "100 %", "100 %" };
            for (int i = 0; i < NoteInfoBar::NumFields; ++i) bar->setValue (i, v[i]);
            bar->setVisible (true);
            auto area = bar->getBounds().expanded (0, 12).withX (0).withWidth (ed->getWidth());
            auto img = ed->createComponentSnapshot (area, true, 2.0f);
            auto f = outDir.getChildFile ("ui_34.png");
            f.deleteFile();
            if (auto os = f.createOutputStream()) juce::PNGImageFormat().writeImageToStream (img, *os);
            std::cout << "geschrieben: " << f.getFullPathName() << std::endl;
        }
    }
    for (int gv = 0; gv < 2; ++gv)
    {   // KOSMOS · GEOMETRIE: Stern + Blume mit Quinten- und Quarten-Linie (ui_35), gezoomt mit Spiegelung (ui_36)
        FractalKeysProcessor proc; proc.apvts.getRawParameterValue ("vel100")->store (0.0f);
        proc.setParamIndex ("module", FractalKeysProcessor::ModKosmos);
        setFloat (proc, "kosmosOn", 1.0f);
        proc.apvts.state.setProperty ("kosGeoView", true, nullptr);
        proc.gsLines = { { {}, 7 }, { {}, 5 }, { {}, 1 } };
        if (gv == 1) { setFloat (proc, "gsMirror", 1.0f); proc.apvts.state.setProperty ("gsView", 0, nullptr); proc.gsLines = { { {}, 7 }, { {}, 2 } }; }
        proc.gsRebuild();
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        ed->setVisible (true);
        ed->resized();
        if (gv == 1)
        {
            std::function<void (juce::Component&)> find = [&] (juce::Component& c)
            { for (auto* k : c.getChildren()) { if (auto* v = dynamic_cast<GeometryView*> (k)) v->zoomBy (3.2f, { 60.0f, -40.0f }); else find (*k); } };
            find (*ed);
        }
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        auto f = outDir.getChildFile (gv == 0 ? "ui_35.png" : "ui_36.png");
        f.deleteFile();
        if (auto os = f.createOutputStream()) juce::PNGImageFormat().writeImageToStream (img, *os);
        std::cout << "geschrieben: " << f.getFullPathName() << std::endl;
    }
    {   // AKKORDE · FOLGE (Easy-Ansicht wie beim Nutzer) – ui_38
        FractalKeysProcessor proc; proc.apvts.getRawParameterValue ("vel100")->store (0.0f);
        proc.setParamIndex ("root", 6);
        proc.setParamIndex ("module", FractalKeysProcessor::ModChords);
        proc.apvts.state.setProperty ("view", 7, nullptr);
        proc.setProgression ({ { 6, true }, { 7, false }, { 4, true }, { 4, true } });
        proc.apvts.state.setProperty ("chordExpert", true, nullptr);   // Experten-Ansicht
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        ed->setVisible (true);
        ed->resized();
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        auto f = outDir.getChildFile ("ui_38.png");
        f.deleteFile();
        if (auto os = f.createOutputStream()) juce::PNGImageFormat().writeImageToStream (img, *os);
        std::cout << "geschrieben: " << f.getFullPathName() << std::endl;
    }
    {   // AKKORDE · IDEEN: 4 Folgen, F# phrygisch, Psytrance, Dunkelheit 0.6 (ui_37)
        FractalKeysProcessor proc; proc.apvts.getRawParameterValue ("vel100")->store (0.0f);
        proc.setParamIndex ("root", 6);
        proc.setParamIndex ("module", FractalKeysProcessor::ModChords);
        proc.apvts.state.setProperty ("view", 7, nullptr);
        proc.cGenerate();
        proc.cSelect (0, false); proc.cApply();
        proc.cToggleFav (2);
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        ed->setVisible (true);
        ed->resized();
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        auto f = outDir.getChildFile ("ui_37.png");
        f.deleteFile();
        if (auto os = f.createOutputStream()) juce::PNGImageFormat().writeImageToStream (img, *os);
        std::cout << "geschrieben: " << f.getFullPathName() << std::endl;
    }
    {   // MELODIE · IDEEN: 4 Ideen zu Am F C G
        FractalKeysProcessor proc; proc.apvts.getRawParameterValue ("vel100")->store (0.0f);
        proc.setParamIndex ("root", 9); proc.setParamIndex ("scale", 1);
        proc.setProgression ({ { 9, true }, { 5, false }, { 0, false }, { 7, false } });
        proc.setParamIndex ("module", FractalKeysProcessor::ModMelody);
        proc.apvts.state.setProperty ("melIdeasView", true, nullptr);
        proc.ideasGenerate();
        proc.ideasToggleFav (1);
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        ed->setVisible (true);
        ed->resized();
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        auto f = outDir.getChildFile ("ui_33.png");
        f.deleteFile();
        if (auto os = f.createOutputStream()) juce::PNGImageFormat().writeImageToStream (img, *os);
        std::cout << "geschrieben: " << f.getFullPathName() << std::endl;
    }
    {   // KOSMOS Stern-Reise mit Reise 2.0 (Vielfalt, Bogen, Leitmotiv, Endlos)
        FractalKeysProcessor proc; proc.apvts.getRawParameterValue ("vel100")->store (0.0f);
        proc.setParamIndex ("module", FractalKeysProcessor::ModKosmos);
        setFloat (proc, "kosmosOn", 1.0f);
        proc.setParamIndex ("arpMuster", 6);
        setFloat (proc, "journeyVar", 0.6f); setFloat (proc, "journeyEndless", 1.0f);
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        ed->setVisible (true);
        ed->resized();
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        auto f = outDir.getChildFile ("ui_32.png");
        f.deleteFile();
        if (auto os = f.createOutputStream()) juce::PNGImageFormat().writeImageToStream (img, *os);
        std::cout << "geschrieben: " << f.getFullPathName() << std::endl;
    }
    {   // AKKORDE-Seite mit Voicing „Intelligent“ (Regler Farbe/Breite/Glätte statt Spread)
        FractalKeysProcessor proc; proc.apvts.getRawParameterValue ("vel100")->store (0.0f);
        proc.setProgression ({ { 11, true }, { 9, false }, { 2, false }, { 7, false } });
        proc.setParamIndex ("module", FractalKeysProcessor::ModChords);
        proc.setParamIndex ("progVoicing", psy::chordplus::VSmart);
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        ed->setVisible (true);
        ed->resized();
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        auto f = outDir.getChildFile ("ui_31.png");
        f.deleteFile();
        if (auto os = f.createOutputStream()) juce::PNGImageFormat().writeImageToStream (img, *os);
        std::cout << "geschrieben: " << f.getFullPathName() << std::endl;
    }
    {   // MELODIE-Seite mit „Intelligent“ an, Eingabe Interpretation (Regler Modus/Eingriff/Mut dürfen nicht überdeckt werden)
        FractalKeysProcessor proc; proc.apvts.getRawParameterValue ("vel100")->store (0.0f);
        proc.setProgression ({ { 6, true }, { 2, false }, { 4, false }, { 1, false } });
        proc.setParamIndex ("module", FractalKeysProcessor::ModMelody);
        proc.setParamIndex ("meInMode", 1);
        setFloat (proc, "meIntel", 1.0f); proc.setParamIndex ("meProfile", 2);
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        ed->setVisible (true);
        ed->resized();
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        auto f = outDir.getChildFile ("ui_30.png");
        f.deleteFile();
        if (auto os = f.createOutputStream()) juce::PNGImageFormat().writeImageToStream (img, *os);
        std::cout << "geschrieben: " << f.getFullPathName() << std::endl;
    }
    const int midiFails = runMidiTests();
    return midiFails == 0 ? 0 : 1;
}
