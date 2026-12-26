#pragma once
#include "MidiLog.h"
#include "core/BassEvolve.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include "ParamTag.h"
#include "InstrumentHost.h"
#include "JamEngine.h"
#include "core/Melody.h"
#include "core/StepArp.h"
#include "core/Density.h"
#include "core/Relations.h"
#include "core/RhythmGuards.h"
#include "core/LeadBlocks.h"
#include "core/BassStyles.h"
#include "core/BassFill.h"
#include "core/FractalucBassPresets.h"
#include "core/Muster.h"
#include "core/MusterPlay.h"
#include "core/Geometry.h"
#include "core/ChordFx.h"
#include "core/BassDice.h"
#include "core/LeadVary.h"
#include "core/Journey.h"
#include "core/ArpBanks.h"
#include "core/Transform.h"
#include "core/Dialog.h"
#include "core/MelodyEngine.h"
#include "core/HarmonyContext.h"
#include "core/EngineApi.h"
#include "core/Motif.h"
#include "core/SmartVoicing.h"
#include "core/MelodyIdeas.h"
#include "core/StarGeometry.h"
#include "core/ChordIdeas.h"
#include "core/MelodyIntel.h"
#include "core/Exchange.h"
#include "core/VoiceTranscribe.h"
#include "core/Voices.h"
#include "core/VoiceEngine.h"
#include "core/Harmony.h"
#include "core/HarmonyStyles.h"
#include "core/ChordLayer.h"
#include "core/Lfo.h"
#include "core/MidiExport.h"
#include "core/Helix.h"
#include "core/Generators.h"
#include "core/ChordPlus.h"
#include "core/ChordLibrary.h"
#include "core/Orbit.h"
#include "core/Circle.h"
#include "core/XyzPad.h"
#include "core/PitchCurve.h"
#include "core/NoteLfo.h"
#include "core/XyzPlay.h"
#include "core/ToneDice.h"
#include "core/Cube.h"
#include "core/LiveMemory.h"
#include "core/Tonnetz.h"
#include "PreviewSynth.h"
#include <array>
#include <atomic>
#include <limits>

class FractalKeysProcessor : public juce::AudioProcessor,
                            private juce::AudioProcessorValueTreeState::Listener
{
public:
    FractalKeysProcessor();
    ~FractalKeysProcessor() override;

    // --- AudioProcessor ---
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override { flushRequest = true; }   // Host hat die Verarbeitung angehalten -> beim nächsten Block alle Noten beenden
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    // Unendlicher Tail: Cubase darf das Plugin nie "schlafen legen", sonst gehen Note-Offs verloren
    double getTailLengthSeconds() const override { return std::numeric_limits<double>::infinity(); }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // --- Parameter ---
    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    // --- Pattern / Generator (nur vom GUI-Thread aufrufen) ---
    psy::Pattern getPattern() const;
    void setPattern (const psy::Pattern& p, bool addToHistory);
    // 17.12.: GEOMETRIE (Orbit) und Grundton = Clip-Note
    psy::orbit::Settings orbitSettings() const;
    void applyOrbit (bool newSeed, bool addToHistory = true);
    // 18.12.: KREIS im LEAD (Formen auf dem Kreis = Rhythmus, Töne aus dem LEAD) und Ball-Fill als ein Knopf
    psy::circle::Settings circleSettings() const;
    juce::String applyCircle (bool addToHistory = true);
    juce::String leadBallFill();
    // 24.12.: XYZ-PAD – eine Bewegung auf drei Achsen geht als MIDI-CC an den Synth (Kern: core/XyzPad.h)
    psy::xyz::Settings xyzSettings() const;
    psy::xyz::Route xyzRoute() const;                 // Bahn durch die eingesammelten Sterne (GUI-Thread)
    void setXyzRoute (const psy::xyz::Route& r);      // GUI-Thread; wird im Projekt gespeichert
    psy::xyz::Recording xyzRecording() const;         // 26.12.: aufgenommene Mausbewegung (GUI-Thread)
    void setXyzRecording (const psy::xyz::Recording& r);
    void loadXyzRecFromState();
    std::atomic<int> xyzRecVersion { 0 };             // zählt bei jeder neuen Aufnahme (Anzeige holt sie dann neu)
    std::atomic<double> xyzUiBeat { 0.0 };            // Anzeige: Song-Position des Pads (für „Überblenden im Takt“)
    std::atomic<float> xyzUiX { 0.5f }, xyzUiY { 0.5f }, xyzUiZ { 0.5f }, xyzUiPhase { 0.0f };   // Anzeige: wo der Punkt gerade ist
    std::array<std::atomic<int>, 9> xyzUiCc {};       // Anzeige: zuletzt gesendeter CC-Wert (-1 = nichts; im Konstruktor gesetzt)
    double tempoForUi() const { return lastBpm.load(); }   // zuletzt bekanntes Songtempo (für die Vorschau im Pad)
    // 26.12. (abends): ARCADE selber spielen – das Fenster spielt das Spiel und legt hier die Stellung ab (0..1); nur solange
    // xyzGameLive gesetzt ist (Fenster offen, „Selber spielen“). Sonst gilt die Automatik (reine Funktion der Song-Position).
    std::atomic<bool> xyzGameLive { false };
    std::atomic<float> xyzGameX { 0.5f }, xyzGameY { 0.5f }, xyzGameZ { 0.5f };
    std::atomic<int> xyzLearnAxis { -1 };             // MIDI-Learn-Hilfe: nur diese Achse (0..2) sendet und wandert langsam; -1 = normal
    void syncFollowRoot();
    std::atomic<int> followRoot { -1 };   // Audio-Thread setzt, Nachrichten-Thread zieht den Grundton-Regler nach
    // MIDI-Bearbeitung von Hand (Mausrad/Info-Leiste, 9.12.): begin -> beliebig viele apply -> end = ein Rückgängig-Schritt
    void beginNoteEdit();
    void applyNoteEdit (const psy::Pattern& p);
    void endNoteEdit();
    bool pitchScaleLock() const { return (bool) apvts.state.getProperty ("pitchSnap", true); }
    void setPitchScaleLock (bool on) { apvts.state.setProperty ("pitchSnap", on, nullptr); }
    void dice();
    static int patternDifference (const psy::Pattern& a, const psy::Pattern& b);
    bool regeneratePreview();      // Live-Vorschau beim Drehen (gleicher Zufallswert)
    void commitPreview();          // Ergebnis in den Verlauf übernehmen
    bool patternFromImport = false; // geladene Melodie -> Regler überschreiben sie nicht
    void diceRhythm();
    void diceNotes();
    juce::String leadBlockAction (int which);   // 0 = tauschen, 1 = teilen, 2 = zusammenfügen
    psy::LeadSettings currentLeadSettings() const;
    bool isLead() const;
    bool isBass() const;
    // Home/Base (9.12.): Bassline mit „Taste startet nur“ – die Taste steuert nur Start/Stop, die Tonhöhe kommt
    // ausschließlich aus der Pianoroll (gleiche Grundstufe wie Anzeige und MIDI-Export), die Position aus der Song-Position.
    bool homeBassActive (int mode) const;
    // Was wirklich gespielt/exportiert/angezeigt wird: Bassline mit 1/16 = einheitliche Standardlänge
    bool usesStandardBassLength() const;
    psy::Pattern outputPattern (const psy::Pattern& p) const;
    juce::String lastBassDiceInfo;
    psy::Pattern withGlide (psy::Pattern p, bool full = true, bool fitVelocity = true) const;   // Glide-Anteil anwenden (+ Velocity-Fit, genau einmal pro neuem Pattern)
    // 13.12.: Bass-Evolve
    psy::BassEvolveSettings bassEvolveSettings() const;
    psy::Pattern cycleVariant (const psy::Pattern& p, int cycle, bool bass, uint32_t seed) const;
    juce::String bassEvolveStep (bool teaserOnly);
    juce::String bassEvolveReset();
    psy::Pattern withGlideOnly (psy::Pattern p) const { return withGlide (std::move (p), false, false); }   // nur Glide: Velocity, Länge, Tonhöhe bleiben unberührt
    void applyGlideToCurrent();
    psy::BassSettings currentBassSettings() const;
    // Bassline-Bibliothek (eigener MIDI-Ordner, bleibt auf dem Rechner)
    static juce::File libraryFolder();
    static void setLibraryFolder (const juce::File& dir);
    static juce::Array<juce::File> libraryFiles();
    juce::String loadLibraryFile (const juce::File& file);
    juce::String loadBassPreset (int index);
    juce::String loadArpBank (int index);
    juce::String glitch (bool remove, const std::vector<int>& selection = {}, bool wholeHitech = false);
    juce::String splitNotes (const std::vector<int>& selection);
    juce::String mergeNotes (const std::vector<int>& selection);
    juce::String leadVariation (const std::vector<int>& selection);
    juce::String leadVariationOriginal();
    juce::String leadVariationKnob (float amount);   // 15.12.: Variation-Regler im Lead
    psy::Pattern withLocks (psy::Pattern p) const;   // 15.12.: gesperrte Noten behalten
    std::atomic<uint32_t> modSeed { 0x5eed1234u };     // 15.12.: MIDI-Modifier – Zufall neu würfeln = neuer Seed
    bool fixedVel100() const;
    uint32_t modifierKey() const;
    void applyModifier (psy::Pattern& p, uint32_t seed) const;
    psy::Pattern liveModified (const psy::Pattern& p, int64_t cycle) const;
    psy::Pattern liveModPat;                      // Audio-Thread: Modifier-LIVE für den aktuellen Durchlauf
    int64_t liveModCycle = -1;
    uint32_t liveModKey = 0;
    int liveModVersion = -1, liveModVar = -2;
    psy::Pattern leadVaryBase;
    bool leadVaryHasBase = false;
    int leadVaryVersion = -1;
    // Akkordfolge & Muster (Seite ARP & AKKORDE)
    std::vector<psy::Chord> getProgression() const;
    void fillProgression (std::vector<psy::Chord>& out) const;   // 17.12.: ohne neue Speicheranforderung
    void setProgression (const std::vector<psy::Chord>& prog);
    void setProgressionRt (const std::vector<psy::Chord>& prog);
    juce::String progressionString() const;
    static std::vector<psy::Chord> progressionFromString (const juce::String& t);
    static juce::String progressionToString (const std::vector<psy::Chord>& prog);   // gleiches Format wie progressionString()
    psy::harmony::RandomSettings chordRandomSettings() const;
    std::vector<psy::Chord> makeNewProgression (const std::vector<psy::Chord>& current, std::mt19937& rng, juce::String* label);
    juce::String randomProgression();        // RANDOM-Knopf (Message-Thread)
    void mutateProgression();
    void smartMutateProgression();
    void seedProgressionRng (uint32_t s) { progRngUi.seed (s); }
    // Phase 6: Akkord-Ebene (0 Stern, 1 Torus, 2 Geometrie, 3 Helix, 4 Generator-Zentrale)
    enum LayerTarget { LayerStern = 0, LayerTorus, LayerGeo, LayerHelix, LayerZentrale, LayerReise, NumLayerTargets };   // LayerReise: Stern-Reise (Parameter hinten angehängt)
    psy::chordlayer::Settings chordLayerSettings (int target) const;
    static const char* layerPrefix (int target) { static const char* p[] = { "clSt", "clTo", "clGe", "clHe", "clZe", "clRe" }; return p[juce::jlimit (0, 5, target)]; }   // nur für Tests/Messwerkzeug: reproduzierbares RANDOM           // Phase 4: Smart Mutation (Identität bleibt)
    bool applyHarmonyStyle (int style);     // Phase 4: Startwerte eines Harmony Styles setzen (nur bei echtem Wechsel)
    void moodProgression (int mood);
    double chordBeats (const psy::Chord& c) const;
    // ---- Akkord-Erweiterungen (ChordPlus) ----
    psy::chordplus::LenSettings lenSettings() const;
    std::vector<double> chordLensForUi (const std::vector<psy::Chord>& prog) const;   // so lang klingen die Akkorde gerade
    std::atomic<int> progCycleUi { 0 }, progJourneyPhaseUi { -1 };
    std::atomic<uint32_t> progLenSeed { 1 };
    std::atomic<uint32_t> midiInCount { 0 }, midiOutCount { 0 };   // nur Anzeige (MIDI-LEDs in der Kopfzeile)
    juce::String newLenSeed();
    // RANDOM/MUTATE gezielt: 0 Akkorde, 1 Längen, 2 Voicing, 3 Rhythmus, 4 Melodie, 5 Alles
    static juce::StringArray diceTargetNames();
    juce::String diceTarget (int target, bool mutate);
    // Variationen: 0 einen Akkord tauschen, 1 zwei benachbarte, 2..5 Alternative (siehe chordplus::altNames)
    juce::String chordVariation (int op);
    juce::String makeAltVersions();          // Varianten B/C/D aus A (Original bleibt)
    std::vector<int> voicingPreview (int idx, float spreadOverride = -1.0f) const;   // für die Voicing-Ansicht (Message-Thread)
    // ---- Melody & Chord Library (getrennt von den Bassline-Presets) ----
    static juce::File chordLibraryFolder();
    std::vector<psy::library::Preset> userLibraryPresets() const;
    juce::String saveLibraryPreset (const psy::library::Preset& p) const;
    juce::String loadLibraryPreset (const psy::library::Preset& p, int what, bool ownKey, int octave, double timeScale);
    juce::String importLibraryMidi (const juce::File& file, psy::library::Analysis* out, std::vector<psy::library::Preset>* made);
    psy::library::Preset currentAsLibraryPreset (int kind) const;
    static juce::StringArray libraryFavourites();
    static void setLibraryFavourite (const juce::String& name, bool fav);
    void libPreviewStart (const psy::library::Preset& p, int what);
    void libPreviewStop() { libPrevStopReq = true; }
    std::atomic<bool> libPreviewing { false };
    int chordFollowShift() const;
    std::atomic<int> progVersion { 0 }, progCurrentRoot { -1 };
    // Stern-Reise 2.0
    std::atomic<bool> jWarpReq { false };
    std::array<std::atomic<int>, 16> jOrder {};      // Reihenfolge der Kapitel dieser Runde (Sternenkarte)
    std::atomic<int> jOrderCount { 0 };
    void journeyNewTrip();
    void journeyReload() { jRebuild = true; }
    static juce::String journeyName (uint32_t seed);
    // Kosmos-Reise: was gerade läuft (für die Ansicht)
    std::atomic<int> kzViewMuster { 1 }, kzViewRay { 5 }, kzViewMessiaen { 1 }, kzChapterUi { -1 };
    std::atomic<int> kzStepUi { -1 }, kzCycleUi { 0 };          // Geometrie: aktueller Punkt / Durchlauf (Anzeige)
    psy::geo::Settings currentGeoSettings() const;
    bool geometryActive() const;
    uint32_t kosmosSeed() const { return kzSeed.load(); }
    std::atomic<bool> kzViewPole { true };
    psy::MusterSettings currentMuster() const;
    bool progressionActive() const;
    // 26.12.: GENERATOR – Tonhöhen-Kurve, Ton-Würfel, Zauberwürfel, Live-Memory (alles GUI-Thread, außer dem Mitschreiben)
    psy::pitchcurve::Curve pitchCurve() const;
    void setPitchCurve (const psy::pitchcurve::Curve& c, bool addToHistory);
    // 26.12. (2): fit = beim Einschalten legt sich die Form an das Pattern (nur solange noch nichts gezeichnet ist);
    // das NOTEN-LFO-Feld schaltet mit fit = false ein, damit die gezeichnete Form bleibt
    juce::String setPitchCurveOn (bool on, bool fit = true);
    // 26.12. (2): NOTEN-LFO – frei gezeichnete Form (Stift oder Punkte); sie gibt die Töne vor, sobald „pcOn“ an ist
    psy::notelfo::Shape noteLfo() const;
    void setNoteLfo (const psy::notelfo::Shape& s, bool addToHistory);
    int pcLowest() const;
    int pcRange() const;
    juce::String diceTones();
    psy::cube::State cubeState();
    int cubeMoveCount();
    juce::String cubeTurn (int move);
    juce::String cubeScramble (int count);
    juce::String cubeBack();
    juce::String cubeSolve();
    int memoryBars() const;
    std::vector<psy::livememory::Note> memoryNotes (int bars) const;
    juce::File writeMemoryMidiFile() const;
    void clearMemory();
    int progKeyMode() const;   // 26.12.: 0 Folge spielt, 1 Taste bestimmt die Lage (alt), 2 jede Taste = ein Akkord (auch: keine Folge vorhanden)
    bool journeyActive() const;
    // ---- MULTI-GENERATOR-ENGINE ----
    static constexpr int kNumGen = 13;   // ein Slot pro Generator der Zentrale (feste Reihenfolge psy::gen::centralOrder)
    bool generatorsActive() const;
    psy::gen::Intelligence currentIntelligence() const;
    psy::gen::Slot generatorSlot (int k) const;
    std::vector<std::vector<psy::gen::Event>> renderGenerators (int rootNote, int pass, bool fromStart = false) const;
    struct GenView { std::vector<std::vector<psy::gen::Event>> events; int root = -1; };
    GenView getGenView() const { const juce::SpinLock::ScopedLockType sl (gLock); return gView; }
    std::atomic<double> gPlayPos { -1.0 };
    std::atomic<uint32_t> gSeed { 1 };
    void generatorsDice();
    // Zentrale: Start / Stop / Reset pro Generator, Reise-Stand für die Anzeige
    void genStart (int k);
    void genStop (int k);
    void genReset (int k);
    bool genIsRunning (int k) const { return gRun[(size_t) k].load(); }
    int genPassOf (int k) const { return std::max (0, gPassUi.load() - gPassBase[(size_t) k].load()); }
    std::array<std::atomic<bool>, kNumGen> gRun;
    std::array<std::atomic<int>, kNumGen> gPassBase;
    std::atomic<int> gPassUi { 0 };
    // A/B-Vergleich + Variationen (betrifft die Motive aller Generatoren)
    juce::String abNewVariation();
    juce::String abToggle();
    juce::String abAccept();
    juce::String abDiscard();
    juce::String abOriginal();
    juce::String abStep (int dir);
    juce::String abStatus() const;
    std::atomic<uint32_t> abSeedA { 0 }, abSeedOrig { 0 };
    std::vector<uint32_t> abVariations;
    int abIndex = -1;
    bool abOnB = false;
    int generatorUiHash() const { return generatorHash(); }
    juce::File writeGeneratorsMidiFile() const;
    // ---- HELIX ----
    bool helixActive() const;
    bool kosmosActive() const;
    void kosmosDice();
    static juce::StringArray kosmosRateNames();
    static double kosmosRateBeats (int index);
    psy::helix::Settings currentHelixSettings() const;
    std::vector<psy::helix::Event> renderHelix() const;
    int helixPreviewRoot() const { return 60 + currentKey().root + (baseOctave() - 3) * 12; }
    struct HelixView { std::vector<psy::helix::Event> events; int root = -1; };
    HelixView getHelixView() const { const juce::SpinLock::ScopedLockType sl (hLock); return hView; }
    std::atomic<int> hPlaying { -1 };
    std::atomic<uint32_t> hSeed { 1 };
    void helixDice();
    psy::journey::Settings currentJourneySettings() const;
    std::vector<psy::NoteEvent> renderJourney() const;
    void journeyDice();                         // Stern-Reise: NEU WÜRFELN (Chaos-Melodie)
    std::atomic<uint32_t> jSeed { 1 };
    // Zustand der Stern-Reise für die Ansicht
    std::atomic<int> jChapter { -1 }, jIndex { 0 }, jCount { 1 }, jRay { -1 }, jPole { 1 }, jMask { 0 };
    std::atomic<bool> jCluster { false };
    juce::String diceSelection (const std::vector<int>& selection);
    juce::String fillSelection (const std::vector<int>& selection);
    juce::String transformPattern (int type, const std::vector<int>& selection);
    // ---- DIALOG ----
    // Exklusive Musik-Module: genau eins ist aktiv (0 Generator, 1 Kosmos, 2 Dialog, 3 Stimmen, 4 Akkorde, 5 Melodie)
    enum Module { ModGenerator = 0, ModKosmos, ModDialog, ModVoices, ModChords, ModMelody };   // neue Module nur hinten anhängen
    int activeModule() const { return param ("module"); }
    // ARP aktiv: Power an – oder im AKKORDE-Modul mit Rhythmus „ARP“
    bool arpEngaged() const { return flag ("arpOn") || (activeModule() == ModChords && param ("progRhythm") == psy::harmony::ArpRhythm); }
    bool dialogActive() const { return activeModule() == ModDialog; }
    struct DialogView { std::vector<psy::dialog::NoteIn> phrase; std::vector<psy::dialog::NoteOut> response; std::array<std::vector<int>, 4> paths;
                       double phraseShift = 0.0, respStart = 0.0; };   // Zeiten für den Export (ab Taktanfang der Phrase)
    DialogView getDialogView() const { const juce::SpinLock::ScopedLockType sl (dlgLock); return dlgView; }
    std::atomic<int> dlgPlaying { -1 }, dlgPathStep { -1 }, dlgState { 0 };   // 0 hört zu, 1 nimmt auf, 2 antwortet
    std::atomic<double> dlgNowBeatUi { 0.0 };
    std::vector<psy::NoteEvent> renderDialog() const;
    void regenerateDialog();      // GUI: Antwort/Wege neu würfeln
    void dialogDemo();            // nur für Screenshots
    // ---- MELODIE (Intelligent Melody Engine, Phase 1) – eigenständig, siehe docs/MELODY-ENGINE.md ----
    bool melodyActive() const { return activeModule() == ModMelody; }
    // Anzeige (Audio-Thread schreibt, Oberfläche liest): letzte Anschläge als Paare und aktueller/nächster Akkord
    static constexpr int melUiPairsN = 8;
    std::array<std::atomic<int>, melUiPairsN> melUiPairs {};   // gepackt: Taste | Original << 8 | Melodie << 16 (je +1, 0 = keine)
    std::atomic<int> melUiPairCount { 0 };
    std::atomic<int> melUiChord { -1 }, melUiNext { -1 };      // Chord::pack(), -1 = keine Akkordfolge
    std::atomic<float> melUiToNext { 0.0f };
    std::atomic<int> melUiWhy { 0 };   // Phase B: letzte Entscheidung: Grund1 | Grund2 << 8 | behalten << 16 | gültig << 17                    // Viertel bis zum nächsten Akkord
    // Motiv-Gedächtnis für die Anzeige: id (0 = noch keins), wie oft, Form (-1 = neu, 0 gleich, 1 Umkehrung, 2 Krebs, 3 Krebs-Umkehrung), Ähnlichkeit, belegte Plätze
    std::atomic<int> motUiId { 0 }, motUiCount { 0 }, motUiForm { -1 }, motUiScore { 0 }, motUiUsed { 0 }, motUiSeq { 0 };
    // Aufnahme der letzten Darbietung = genau die gesendeten Noten (für den Export, Live = Export)
    struct MelodyCapNote { double start = 0.0, length = 0.0; int note = 60; float vel = 0.8f; bool generated = false; };
    std::vector<MelodyCapNote> melodyCaptureNotes() const;         // GUI-Thread: geschlossene Noten der letzten Aufnahme (ab Taktanfang)
    juce::File writeMelodyMidiFile() const;
    // ---- VOICE-TO-MELODY (A0 WAV-Import + B Transkription) – nur GUI-/Hintergrund-Thread, nie im Audio-Thread ----
    struct VoiceView
    {
        juce::String name, message;
        double seconds = 0.0;
        bool hasAudio = false, keepAudio = true, busy = false;
        std::vector<psy::voice::Note> notes;     // erkannte Melodie (bleibt auch ohne Audio erhalten)
        std::vector<float> pitch, levelDb;        // Tonhöhenkurve und Pegel je Fenster (nur mit Audio)
        std::vector<float> envelope;              // Wellenform-Übersicht (Spitzen, 0..1)
        double hopSec = 0.005, firstFrameSec = 0.0;
        float tuningCents = 0.0f;
        size_t storedBytes = 0;                   // so viel Platz braucht die Original-Aufnahme im Projekt
    };
    VoiceView getVoiceView() const;
    std::atomic<int> voiceVersion { 0 };         // ändert sich, sobald es Neues zum Anzeigen gibt
    static constexpr double voiceMaxSeconds = 120.0;
    void importVoiceFile (const juce::File& file);   // lädt im Hintergrund, analysiert danach
    void reanalyzeVoice();                            // Original erneut analysieren (ersetzt die erkannte Melodie)
    void deleteVoiceAudio();                          // Original löschen, erkannte Melodie bleibt
    void setVoiceKeepAudio (bool keep);               // Original im Projekt speichern ja/nein
    juce::File writeVoiceMidiFile() const;
    bool waitForVoiceIdle (int timeoutMs) const;      // Tests: bis die Hintergrund-Arbeit fertig ist
    void getPresetState (juce::MemoryBlock& dest);    // wie getStateInformation, aber ohne Stimm-Aufnahme (Presets, Standard)
    // ---- STIMMEN ----
    bool voicesActive() const { return activeModule() == ModVoices; }
    psy::voices::Settings voiceSettings (int v) const;
    struct VoicesView
    {
        std::array<std::vector<int>, 5> motifs; std::array<int, 5> pos {};
        std::array<int, 5> lastNote { { -1, -1, -1, -1, -1 } }; std::array<double, 5> lastBeat { { -100, -100, -100, -100, -100 } };
        std::array<int, 5> memory {};
        int activeMask = 31; double nowBeat = 0.0; bool running = false;
    };
    std::atomic<bool> vReqDice { false }, vReqMutate { false }, vReqEvolve { false }, vReqReset { false };
    VoicesView getVoicesView() const { const juce::SpinLock::ScopedLockType sl (vLock); return vView; }
    std::vector<psy::NoteEvent> renderVoices (double beats) const;
    std::vector<std::vector<psy::NoteEvent>> renderVoiceTracks (double beats) const;
    std::atomic<bool> voicesReseed { false };
    void voicesDemo();   // nur für Screenshots
    // ---- LFOs ----
    psy::lfo::Settings lfoSettings (int i) const;
    psy::lfo::Curve getLfoCurve (int i) const;
    void setLfoCurve (int i, const psy::lfo::Curve& c);
    juce::String lfoName (int i) const;
    void setLfoName (int i, const juce::String& n);
    static const juce::StringArray& lfoParamSuffixes();
    juce::ValueTree lfoToTree (int i) const;
    void lfoFromTree (int i, const juce::ValueTree& t, bool withName);
    void resetLfo (int i);
    void resetAllToDefaults();
    std::atomic<bool> lfoSyncReq { false };          // alle LFOs gemeinsam neu starten (Einstellungen)
    std::array<std::atomic<float>, psy::lfo::numLfos> lfoValUi, lfoPhaseUi;
    std::array<std::atomic<float>, psy::lfo::numLfos> lfoRawUi;   // Welle vor Depth/Offset (für die Kurven-Anzeige)
    std::array<std::atomic<float>, psy::lfo::numSlots> slotValUi;
    std::atomic<bool> dlgRegen { false };
    double chordLenBeats() const;
    std::vector<int> progressionChordNotes (int idx, int transpose) const;
    std::vector<int> smartChordNotes (int idx, int transpose) const;      // Voicing „Intelligent“ ohne laufende Wiedergabe
    psy::smartvoicing::Settings smartVoicingSettings() const;
    static int smartPcs (const std::vector<int>& notes, int rootPc, int* pcs);
    // ---- Melodie-Seite IDEEN (GUI-Thread) ----
    std::vector<psy::ideas::Idea> ideas;             // 4 Plätze
    int ideasCount() const { int n = 0; for (auto& i : ideas) n += i.notes.empty() ? 0 : 1; return n; }
    std::array<bool, 4> ideaFav {};
    int ideaSel = 0;
    uint32_t ideaSeedCounter = 0;
    std::atomic<int> ideaUiVersion { 0 };
    void ideasGenerate();
    void ideasVary();
    void ideasSelect (int i);
    void ideasToggleFav (int i);
    void ideasPublish();
    void ideasRestore();
    juce::File ideasWriteMidi (int i, bool withChords);
    void ideaInputs (std::vector<psy::Chord>& prog, std::vector<double>& lens) const;
    psy::ideas::Settings ideaSettings (uint32_t seed) const;
    // KOSMOS · GEOMETRIE (Stern/Blume nach Carreño): Linien, Startzelle, Ergebnis (GUI-Thread), Vorhören, Export
    std::vector<psy::stargeo::Line> gsLines;
    psy::stargeo::Hex gsStart {};
    uint32_t gsSeedCounter = 0;
    std::vector<psy::stargeo::Note> gsNotes;       // fertige Phrase (absolute Tonhöhen), für Anzeige und Export
    double gsLength = 0.0;
    juce::String gsInfo;                           // kurze Beschreibung für die Anzeige
    std::atomic<int> gsUiVersion { 0 };
    void gsRebuild();                              // Phrase neu berechnen, an den Audio-Thread geben, im Projekt speichern
    void gsRestore();
    void gsToggleLine (int dir);                   // Mutter-Sequenz (Richtung) an/aus, höchstens 3 Linien
    void gsSetStart (psy::stargeo::Hex h);
    void gsVary();
    void gsClear();
    void gsAudition (const std::vector<psy::stargeo::Note>& notes);   // einmal über MIDI-Ausgang und Vorhören
    void gsAuditionPhrase() { gsAudition (gsNotes); }
    juce::File gsWriteMidi();
    psy::stargeo::Settings gsSettings() const;
    // AKKORDE · IDEEN: 4 Akkordfolgen nach Charakter und Dunkelheit (GUI-Thread)
    std::vector<psy::chordideas::Idea> cIdeas;
    std::array<bool, 4> cFav {};
    int cSel = 0;
    uint32_t cSeed = 0;
    std::atomic<int> cUiVersion { 0 };
    psy::chordideas::Settings cSettings (uint32_t seed) const;
    void cGenerate();
    void cVary();
    void cSelect (int i, bool listen);
    void cToggleFav (int i);
    void cApply();                                 // gewählte Folge wird die Akkordfolge
    void cAudition (int i);
    juce::File cWriteMidi (int i);
    void cStore();
    void cRestore();
    std::vector<std::vector<int>> cVoicings (int i) const;   // Lagen (inkl. Bass) wie beim Vorhören/Export
    std::vector<std::vector<int>> voicingsFor (const std::vector<psy::Chord>& chords) const;   // Lagen mit Bass, für Anzeige/Vorhören
    void auditionChords (const std::vector<psy::Chord>& chords, double beatsEach);
    std::atomic<double> hostLoopBeats { 0.0 };
    JamSettings jamSettings() const;
    juce::String sliceShuffle();   // JAM: Muster an den Noten zerschneiden und neu ordnen
    void setJamMacroTarget (int m, int paramIndex);   // -1 = keiner
    bool jamLooping() const { return jam.isLooping(); }   // Länge des DAW-Loops (Cycle) in Vierteln, 0 = kein Loop aktiv
    std::array<std::atomic<uint32_t>, 4> uiNotes {};   // nur Anzeige: gerade klingende Töne (Bit je MIDI-Note)
    std::atomic<bool> patternHasGlide { false };
    std::atomic<int> playingChord { -1 };
    std::atomic<int> progKeyDegUi { -1 };      // 26.12.: Anzeige – welche Stufe der Skala gerade als Akkord klingt (Jede Taste = ein Akkord)
    void historyBack();
    void historyForward();
    bool canHistoryBack() const    { return history.canBack(); }
    bool canHistoryForward() const { return history.canForward(); }
    juce::String historyLabel() const { return juce::String (history.position()) + "/" + juce::String (history.count()); }

    psy::Key currentKey() const;
    psy::GeneratorSettings currentGeneratorSettings() const;
    double stepLengthBeats (const juce::String& rateParamId) const;
    int exportBaseDegree() const;
    int baseOctave() const;
    // ---- Engine-Einstellungen und Offline-Engine (Phase A4/A5) – nur Nachrichten-/GUI-Thread ----
    void setEngineSettings (const psy::engine::EngineSettings& s);
    psy::engine::EngineSettings engineSettings() const { return engDetail; }
    psy::engine::EngineSettings effectiveEngineSettings() const;
    psy::engine::EngineSettings effectiveEngineSettingsRt() const;   // dasselbe im Audio-Thread (aus der lock-freien Kopie)   // Details + Host-Parameter (Modus, Eingriff, Mut, Seed)
    psy::engine::Result melodyInterpretOffline (const psy::phrase::Phrase& src);   // Melodie Phase 1 offline über eine Phrase (GUI-Thread)
    // Phase B4: MIDI-Datei -> höchste Linie -> Melodie-Engine (aktuelle Einstellungen, Akkordfolge, Tonart) -> neue Datei
    // neben der Quelle („<Name> (FractalKeys).mid“, Original + Ergebnis als zwei Spuren). GUI-Thread. Liefert eine Meldung.
    juce::String interpretMidiFile (const juce::File& in, juce::File* written = nullptr);
    juce::String interpretVoiceToFile (const juce::File& target);   // B4: erkannte Stimme durch die Melodie-Engine -> Datei (GUI-Thread)
    bool interpretPhraseToTracks (const psy::phrase::Phrase& src, std::vector<std::pair<juce::String, std::vector<psy::NoteEvent>>>& tracks,
                                  juce::String& how, int& changed);
    int masterNote (int note) const;            // Master Oktave (Exporte), −1 = außerhalb 0..127
    juce::uint8 masterVelocity (float vel) const;   // Master Velocity (Exporte)
    float noteLengthFactor() const;

    // MIDI-Import, Variieren, Presets (GUI-Thread)
    juce::String importMelody (const std::vector<psy::MelodyNote>& notes, const psy::Key* forcedKey, const juce::String& name);
    juce::String importMidiFile (const juce::File& file);
    juce::String loadFactoryMelody (int index);
    void vary();
    static juce::File presetFolder();
    static juce::Array<juce::File> userPresets();
    bool saveUserPreset (const juce::File& target);
    juce::String loadUserPreset (const juce::File& file);
    juce::String lastPresetName;
    juce::File writeMidiFile() const;
    juce::File writeSingleChordMidiFile (int idx) const;   // ein Akkord der Folge (wie im Export, mit Strum), zum Ziehen in die DAW
    juce::File writeDialogMidiFile() const;
    juce::File writeHelixMidiFile() const;
    juce::File writeTracksFile (const std::vector<std::pair<juce::String, std::vector<psy::NoteEvent>>>& tracks, const juce::String& fileStem,
                               const std::vector<int>& channels = {}) const;

    // Notfall: alle Noten aus (GUI-Knopf PANIC)
    void panic() { panicRequest = true; }

    // Anzeige
    std::atomic<int> playingStep { -1 };
    std::atomic<int> liveCycleUi { -1 };
    std::array<uint8_t, 128> retrigLateOff {};   // 16.12.: DAW-Loop – Taste neu angeschlagen, bevor ihr altes Note-Off kam; dieses späte Note-Off wird verschluckt
    std::array<uint8_t, 128> homeExtraOn {};   // Home: zusätzliche Note-Ons derselben Taste (überlappende Clip-Noten), Note-Offs werden damit verrechnet   // Entwicklung live: welche Variante gerade klingt (-1 = Original), nur Anzeige
    // Variationen sichtbar machen: Varianten, die beim Abspielen bzw. im MIDI-Clip anders klingen als die Pianoroll
    psy::Pattern liveCycleForUi (int c) const;
    std::vector<psy::Pattern> clipVariantsForUi() const;
    std::atomic<int> lastInputNote { -1 };
    std::atomic<int> chordRoot { -1 }, chordQuality { 0 }, chordBass { -1 }, chordInv { 0 };   // erkannter Akkord (für die Anzeige)
    std::atomic<int> lastOutputNote { -1 };
    std::atomic<int> patternVersion { 0 };

    int  param (const char* id) const;
    bool flag (const char* id) const;
    float value (const char* id) const;
    float modulated (const char* id) const;
    // LFO -> beliebiger Regler (per Maus hingezogen)
    int assignLfoToParam (int lfo, const juce::String& paramId);
    void refreshParamMods();
    juce::String modParamName (int slot) const;
    std::array<std::atomic<std::atomic<float>*>, psy::lfo::numSlots> modRaw {};
    std::array<std::atomic<juce::RangedAudioParameter*>, psy::lfo::numSlots> modParam {};
    std::array<std::atomic<float>, psy::lfo::numSlots> modOffset {}, modSmoothed {};
    float modulatedRaw (std::atomic<float>* raw) const;
    struct ModInfo { int slot = 0; int lfo = 0; float amt = 0; float now = 0; bool bypass = false; bool bipolar = true; int pol = 0; };
    // Polarität pro Zuweisung (0 = wie LFO, 1 = bipolar, 2 = unipolar) – Shift+Alt am Regler schaltet um
    bool slotIsBipolar (int slot) const;
    void setSlotPolarity (int slot, int pol);
    std::vector<std::pair<juce::String, float>> initUndo;   // Werte vor dem letzten Init
    std::vector<std::pair<juce::String, juce::var>> initUndoProps;
    std::vector<psy::lfo::Curve> initUndoCurves;
    int initUndoArea = -1;
    juce::String toggleParamPolarity (const juce::String& paramId);
    int paramMods (const juce::String& paramId, ModInfo* out, int maxOut) const;
    juce::String slotParamId (int slot) const;
    static int lfoOfParam (const juce::String& id);
    bool wouldFeedback (int lfo, const juce::String& paramId, int ignoreSlot) const;
    void removeSlot (int slot);
    void setSlotBypass (int slot, bool b);
    void setSlotAmount (int slot, float a);
    bool setSlotSource (int slot, int lfo);
    bool setSlotParam (int slot, const juce::String& paramId);
    std::atomic<bool> anyParamMod { false };
    void setParamIndex (const char* id, int index);

    psy::ArpSettings currentArpSettings() const;
    std::vector<psy::NoteEvent> renderArp (double totalBeats, uint32_t seed) const;   // Vorschau / Export
    std::atomic<int> playingArpStep { -1 };
    std::array<std::atomic<int>, psy::kMaxArpSteps> arpStepResult {};   // letzter Durchlauf: 0 aus/–, 1 gespielt, 2 durch Chance übersprungen
    bool arpIsPlaying() const { return playingArpStep.load() >= 0; }
    juce::String arpRandomize();
    // Beziehungs-Engine (Stufe 1)
    void refreshDuo (bool newSeed = false);       // Lead-Partner neu berechnen (GUI-Thread)
    int progRootAtBeat (double beat) const;       // Grundton (Tonklasse) der Akkordfolge an dieser Position, -1 = keine Folge
    double relDensityAt (double beat, float& velMul) const;   // Dichte global x Energieverlauf, dazu der Velocity-Faktor
    // Init: einen Bereich auf die Startwerte setzen (mit Rückgängig). Inhalte wie Pattern und Akkordfolge bleiben.
    enum InitArea { InitArp = 0, InitLfo, InitMatrix, InitGenerator, InitKosmos, InitDialog, InitStimmen, InitAkkorde, InitMelodie, NumInitAreas };
    static const char* initAreaName (int a);
    static bool initAreaContains (int area, const juce::String& paramId);
    juce::String initArea (int area);
    juce::String undoInit();
    bool canUndoInit() const { return ! initUndo.empty(); }
    int lastInitArea() const { return initUndoArea; }
    juce::String arpEvolve();
    juce::String arpTool (int op, int step = 0);
    std::vector<std::vector<psy::ArpStepDef>> arpUndo;
    psy::ArpStepDef arpClipboard;
    bool arpHasClip = false;
    void writeArpStep (int i, const psy::ArpStepDef& d);

    static juce::StringArray rateNames();
    static double rateToBeats (int index);

private:
    // ---- Pattern-Daten (GUI <-> Audio) ----
    mutable juce::SpinLock patternLock;
    psy::Pattern pattern;
    psy::Pattern audioPattern;
    psy::Pattern duoPattern, audioDuo;          // Beziehungs-Engine: Lead-Partner zur Bassline (GUI schreibt unter Lock)
    std::vector<psy::Pattern> patternCycles;   // Varianten für "Entwicklung live" (GUI schreibt, unter Lock)
    psy::Pattern evolveBase;            // 13.12.: Basis für EVOLVE / „Zur Basis“
    std::string evolveLast;             // Pattern nach dem letzten EVOLVE (erkennt andere Änderungen)
    int evolveStage = 0;
    uint32_t cyclesSeed = 1;                   // Seed der Varianten – MIDI-Clip mit Entwicklung nutzt denselben, damit Anzeige und Clip übereinstimmen
    std::vector<psy::Pattern> audioCycles;     // Kopie für den Audio-Thread
    static constexpr int numLiveCycles = 8;
    int audioPatternVersion = -1;
    psy::Generator generator { (uint32_t) juce::Time::currentTimeMillis() };
    psy::PatternHistory history;
    uint32_t genSeed = 1;
    uint32_t leadRhythmSeed = 11, leadPitchSeed = 23, leadAnswerSeed = 37;
    psy::lead::Blocks leadOverride;
    int leadOverrideLevel = 0, leadOverridePhrase = 0;
    psy::Pattern makeLeadPattern();
    psy::Pattern makeBassPattern();
    uint32_t bassSeed = 77;
    uint32_t glideSeed = 4242;
    int lastGlideCC = -1;
    // 24.12.: XYZ-PAD
    void runXyz (double blockBeat, int numSamples, double spb, int channel);
    void loadXyzRouteFromState();
    mutable juce::SpinLock xyzLock;
    psy::xyz::Route xyzRouteShared;                   // unter xyzLock
    std::atomic<bool> xyzRouteDirty { true };
    psy::xyz::RouteCurve xyzCurve;                    // nur Audio-Thread
    psy::xyz::Recording xyzRecShared;                 // unter xyzLock (26.12.)
    psy::xyz::Recording xyzRec;                       // nur Audio-Thread
    std::atomic<bool> xyzRecDirty { true };
    std::array<float, 3> xyzSmooth { { 0.5f, 0.5f, 0.5f } };
    bool xyzSmoothInit = false, xyzWasOn = false;
    double xyzLearnPos = 0.0;
    std::array<int, 9> xyzLastVal { { -1, -1, -1, -1, -1, -1, -1, -1, -1 } }, xyzLastNum { { -1, -1, -1, -1, -1, -1, -1, -1, -1 } };

    // ---- Live-Zustand (nur Audio-Thread) ----
    struct HeldKey { int inNote; int degree; float velocity; bool mapped; };
    int inputRootNote (const std::vector<HeldKey>& keys) const;
    void updateDetectedChord();
    std::vector<HeldKey> held;                     // in Anschlag-Reihenfolge
    std::vector<HeldKey> latched;                  // für "Halten"
    std::array<std::vector<int>, 128> directOut;   // Noten-/Akkord-Modus: Eingang -> Ausgangsnoten
    std::array<int, 128> refCount {};              // Ausgangsnoten (direkt)
    struct PendingOff { int note; int64_t time; };
    std::vector<PendingOff> pendingOffs;           // Sequenzer-Noten
    struct PendingOn { int note; float vel; double lengthSamples; int64_t time; };
    std::vector<PendingOn> pendingOns;             // Roll/Ratchet: spätere Wiederholungen
    std::array<bool, 128> seqSounding {};

    std::vector<int> arpSeq;
    bool arpSeqDirty = true;
    int arpIndex = 0;
    int64_t patIndex = 0;
    bool restartSeq = false;
    psy::StepArpEngine arpEngine;
    std::mt19937 arpRng { 12345u };
    double arpNextBeat = 0.0;
    double arpBarAnchor = 0.0;
    std::vector<int> journeyNotes;      // was die Stern-Reise gerade "hält" (Quelle für den Arp)
    bool arpRunning = false;
    static constexpr int maxProg = 64;   // 11.12.: bis 64 Akkorde (Arrangement bis 64 Takte im Clip)
    std::array<std::atomic<int>, maxProg> progData {};
    std::array<std::array<std::atomic<int>, 8>, maxProg> progNoteData {};   // eigene Töne pro Akkord (Piano Roll)
    std::array<std::atomic<int>, maxProg> progNoteN {};
    std::atomic<int> progLen { 0 };
    int progIndex = 0;
    double progStartBeat = 0.0, progNextBeat = 0.0, progAutoStart = 0.0;
    bool progRunning = false;
    bool progCatchUp = false;   // Start mitten im Akkord/kurz neben dem Raster: laufende Anschläge sofort nachholen
    int progLastIdx = -1, progSongStep = 0;
    std::vector<int> progVoicing;
    std::vector<int> progPlay;                 // gespielte Stimmen (nach Spannung/Voicing/Evolution/Chaos)
    // 26.12.: Tonhöhen-Kurve / Zauberwürfel (GUI-Thread)
    psy::pitchcurve::Curve pcCurve = psy::pitchcurve::flat (0.0f, 9);
    psy::notelfo::Shape pcShape;               // 26.12. (2): die Form, die wirklich gilt (pcCurve bleibt für ältere Aufrufe)
    bool pcBypass = false;
    std::vector<int> cubeMoves;
    psy::Pattern cubeBase;
    size_t cubeHash = 0;
    void cubeSync();
    void cubeStore();
    void cubeApply (bool addToHistory);
    // 26.12.: Live-Memory
    mutable juce::SpinLock memLock;
    psy::livememory::Ring memRing;                 // unter memLock
    std::array<psy::livememory::Note, 256> memSpill {};   // Audio-Thread: Noten, die während des Auslesens kamen
    int memSpillN = 0;
    double memBeat = 0.0;                          // fortlaufender Beat-Zähler (springt nie zurück)
    std::atomic<double> memNowUi { 0.0 }, memAnchorUi { 0.0 };
    std::vector<int> progKeepBuf;              // 26.12.: Stimmen über einen Tastenwechsel behalten (Jede Taste = ein Akkord)
    int progKeyDeg = -100000;                  // 26.12.: Stufe der zuletzt gespielten Taste (Jede Taste = ein Akkord)
    // Akkord-Erweiterungen (Audio-Thread)
    double progCycleStart = 0.0;
    int progCycle = 0;
    std::array<double, maxProg> progLens {};
    int progLensN = 0;
    std::vector<int> progPrevPlayed;          // vorher gespielter Klang (Voice Leading streng)
    std::array<std::atomic<float>*, psy::lfo::numSlots> slotPol {};
    std::array<std::atomic<float>*, psy::lfo::numSlots> slotScl {};   // Phase 13: Skalierungsquelle (0 = aus)
    int progLastTransIdx = -1;
    void computeProgLens (const std::vector<psy::Chord>& prog, int cycle);
    // Library-Vorschau (eigener kleiner Spieler, unabhängig von den Sequenzern)
    struct LibPrevNote { double start, len; int note; float vel; };
    juce::SpinLock libPrevLock;
    std::vector<LibPrevNote> libPrevPending, libPrevNotes;
    std::atomic<bool> libPrevNew { false }, libPrevStopReq { false };
    double libPrevPos = 0.0, libPrevEnd = 0.0;
    size_t libPrevNext = 0;
    struct LibPrevOff { int note; int64_t time; };
    std::vector<LibPrevOff> libPrevOffs;
    void runLibPreview (int numSamples, double spb, int channel, bool killAll);
    // alte Auswahl „Länge pro Akkord“ (auch per Host-Automation) stellt den Chord-Length-Knob ein
    void parameterChanged (const juce::String& id, float newValue) override;
    int progLastCycle = -1, progMelPrev = -1;
    int audioPatternNorm = -1;
    int lastModule = -1;                 // Bass-Standardlänge an/aus beim letzten Kopieren
    std::vector<psy::Chord> progSongA, progSongB;
    std::vector<psy::Chord> progRtBuf;           // AKKORDE im Audio-Thread: im Konstruktor auf maxProg reserviert (keine Allokation pro Block)
    std::mt19937 progRngRt { 4711u }, progRngUi { (uint32_t) juce::Time::getMillisecondCounter() };
    std::array<uint32_t, 12> recentProg {};
    int recentProgPos = 0;
    // Stern-Reise
    std::vector<psy::journey::Event> jEvents;
    double jStartBeat = 0.0, jTotal = 0.0;
    size_t jNext = 0;
    bool jRunning = false;
    int jRootNote = 60, jPass = 0;
    // Generatoren (Audio-Thread)
    std::vector<std::vector<psy::gen::Event>> gEvents = std::vector<std::vector<psy::gen::Event>> (kNumGen);
    std::array<size_t, kNumGen> gNext {};
    double gCycleStart = 0.0;
    bool gRunning = false, lastGenMaster = false;
    int gRoot = -1, gPass = 0, gHash = 0;
    struct GenOff { int ch; int note; int64_t time; };
    std::vector<GenOff> genOffs;
    std::array<std::array<bool, 128>, 16> genSounding {};
    mutable juce::SpinLock gLock;
    GenView gView;
    void runGenerators (double beatFrom, double beatTo, int sampleFrom, double spb, bool hostPlaying);
    void genNoteOn (int ch, int note, float vel, double lengthSamples, int sample);
    void emitGenOffs (int fromSample, int toSample);
    void genAllOff (int sample);
    int generatorHash() const;
    void publishGenView (int root);
    std::vector<std::atomic<float>*> genParamPtrs;
    // Helix (Audio-Thread)
    std::vector<psy::helix::Event> hEvents;
    double hStart = 0.0;
    size_t hNext = 0;
    bool hRunning = false;
    int hRoot = 60, hPass = 0, hHash = 0;
    mutable juce::SpinLock hLock;
    HelixView hView;
    void runHelix (double beatFrom, double beatTo, int sampleFrom, double spb, int channel);
    // KOSMOS-Spieler (Audio-Thread)
    std::vector<psy::kosmos::Step> kzSteps;
    double kzStart = 0.0;
    int64_t kzIdx = 0;
    double kzReiseStart = 0.0;
    int kzChapter = -1;
    int kzCycle = 0, kzHash = 0;
    bool kzRunning = false;
    std::atomic<uint32_t> kzSeed { 1u };
    void runKosmos (double beatFrom, double beatTo, int sampleFrom, double spb, int channel);
    std::vector<int> kosmosPool (const std::vector<HeldKey>& keys) const;
    int kosmosHash (const std::vector<int>& pool) const;
    int helixHash() const;
    void publishHelixView();
    float jLastChaos = 0.0f;
    std::atomic<bool> jRebuild { false };
    std::atomic<double> lastBpm { 140.0 };
    void runJourney (double beatFrom, double beatTo, int sampleFrom, double spb, int channel);
    void runDialog (double beatFrom, double beatTo, int sampleFrom, double spb, int channel);
    void dialogNoteOn (int note, float vel);
    void dialogNoteOff (int note);
    psy::dialog::Settings currentDialogSettings() const;
    // Dialog-Zustand (Audio-Thread)
    std::vector<psy::dialog::NoteIn> dlgRec;
    std::array<int, 128> dlgRecIdx {};
    double dlgNowBeat = 0.0, dlgLastRelease = -1.0, dlgPhraseStart = 0.0;
    std::vector<psy::dialog::NoteOut> dlgEvents, dlgPrevResp, dlgLastPhraseResp;
    std::vector<psy::dialog::NoteIn> dlgLastPhrase;
    double dlgPhraseShift = 0.0, dlgRespStart = 0.0;
    size_t dlgNext = 0;
    std::array<std::vector<int>, 4> dlgPaths;
    int dlgPathPos = 0, dlgLastPlayed = -1, dlgLastCounter = -1, dlgCounterPrev = -1;
    double dlgTickBeat = 0.0;
    bool dlgTicking = false;
    uint32_t dlgSeed = 1;
    std::mt19937 dlgRng { 7u };
    mutable juce::SpinLock dlgLock;
    DialogView dlgView;
    void publishDialogView();
    // Stimmen (Audio-Thread)
    void runVoices (double beatFrom, double beatTo, int sampleFrom, double spb, int channel);
    void runLfos (double blockBeat, int numSamples, double spb, int channel);
    std::array<psy::lfo::Engine, psy::lfo::numLfos> lfoEng;
    std::array<double, psy::lfo::numLfos> lfoHzPos {}, lfoFreePos {};
    double lfoReleaseBeat = -1000.0;
    struct LfoPtrs { std::atomic<float> *shape, *sync, *hzMode, *hz, *smooth, *rise, *delay, *phase, *mode, *on, *uni, *depth, *offset, *width, *fall, *rand, *quant; };
    struct SlotPtrs { std::atomic<float> *src, *tgt, *cc, *amt, *byp, *crv; };
    std::array<LfoPtrs, psy::lfo::numLfos> lfoPtr {};
    // ARP-Schritt-Parameter (arpS<i>A/R/C/O/E/L/V), im Konstruktor einmal aufgelöst: kein String-Bau im Audio-Thread
    struct ArpStepPtrs { std::atomic<float>* a = nullptr; std::atomic<float>* r = nullptr; std::atomic<float>* c = nullptr;
                         std::atomic<float>* o = nullptr; std::atomic<float>* e = nullptr; std::atomic<float>* l = nullptr; std::atomic<float>* v = nullptr; };
    std::array<ArpStepPtrs, psy::kMaxArpSteps> arpStepPtr {};
    // STIMMEN-Parameter v1..v5 (On/Type/Len/…/Rate), im Konstruktor aufgelöst; gelesen über modulatedRaw (LFO wirkt wie bisher)
    struct VoicePtrs { std::atomic<float>* on = nullptr; std::atomic<float>* type = nullptr; std::atomic<float>* len = nullptr;
                       std::atomic<float>* prob = nullptr; std::atomic<float>* dens = nullptr; std::atomic<float>* chaos = nullptr;
                       std::atomic<float>* iv = nullptr; std::atomic<float>* oct = nullptr; std::atomic<float>* solo = nullptr;
                       std::atomic<float>* mute = nullptr; std::atomic<float>* lock = nullptr; std::atomic<float>* ch = nullptr;
                       std::atomic<float>* vel = nullptr; std::atomic<float>* rate = nullptr; };
    std::array<VoicePtrs, 5> voicePtr {};
    // Modus „Akkorde“ mit Stimmführung: zuletzt gespielte Lage (Audio-Thread, feste Größe)
    std::array<int, 8> chordLeadPrev {};
    // IDEEN vorhören (Audio-Thread): feste Puffer
    struct IdeaNoteRt { double start = 0.0, len = 0.5; int pitch = 60; float vel = 0.8f; };
    struct IdeaChordRt { double start = 0.0, len = 4.0; std::array<int, 6> pitch {}; int count = 0; };
    struct IdeaRt { std::array<IdeaNoteRt, 256> notes {}; int n = 0; std::array<IdeaChordRt, 64> chords {}; int nc = 0; double lengthBeats = 0.0; int version = 0; };
    psy::Exchange<IdeaRt> ideaToAudio;
    int ideaPubVersion = 0;
    bool ideaRunning = false, ideaRestart = false; int ideaVersion = -1, ideaNoteNext = 0, ideaChordNext = 0; double ideaLoopStart = 0.0;
    void runIdeas (double beatFrom, double beatTo, int sampleFrom, double spb, int channel);
    // GEOMETRIE: Phrase in Schleife, solange eine Taste gehalten wird (Taste = Grundton), feste Puffer
    struct GsRt { std::array<IdeaNoteRt, 512> notes {}; int n = 0; double lengthBeats = 0.0; int rootMidi = 60; int version = 0; };
    psy::Exchange<GsRt> gsToAudio;
    int gsPubVersion = 0;
    bool gsRunning = false, gsRestartReq = false; int gsVersion = -1, gsNext = 0, gsOffset = 0; double gsLoopStart = 0.0;
    void runGeometry (double beatFrom, double beatTo, int sampleFrom, double spb, int channel);
    bool gsActive() const { return activeModule() == ModKosmos && flag ("gsPlay"); }
    // Melody 2.0 C1 live: Motiv-Gedächtnis aus dem Spiel (nur Anzeige, Audio-Thread, feste Größe)
    psy::motif::Memory motMem;
    std::array<int64_t, psy::motif::kMaxNotes> motStart {};
    std::array<int, psy::motif::kMaxNotes> motPitch {};
    int motN = 0;
    void motifClose();
    static double strumDelay (const std::vector<int>& chord, size_t i, bool down, double step);
    int chordLeadPrevN = 0;
    std::array<SlotPtrs, psy::lfo::numSlots> slotPtr {};
    std::atomic<float> *gRateAll = nullptr, *gSpread = nullptr, *gModDepth = nullptr, *gModSlew = nullptr;
    std::array<psy::lfo::Curve, psy::lfo::numLfos> lfoCurves, curveCache;
    mutable juce::SpinLock curveLock;
    std::atomic<bool> curvesDirty { true };
    struct InEvent { int sample; juce::MidiMessage msg; };
    std::vector<InEvent> inEvents;
    double lfoTrigBeat = -1000.0;
    bool lfoRetrig = false;
    float modVel = 0.0f, modLen = 0.0f, modDens = 0.0f, modOct = 0.0f;
    double thinBlockBeat = 0.0, thinSpb = 1.0;   // Phase 11: Song-Position für die globale Dichte
    juce::Random lfoThinRng { 1234 };
    std::array<int, 128> lastLfoCC;
    int lastLfoPB = -1;
    struct VoiceRt
    {
        std::vector<int> motif, orig;                 // aktuelles Motiv, Original (RESET)
        std::vector<std::vector<int>> memory;         // frühere Motive (Evolution)
        int pos = 0, cycles = 0, lastNote = -1;
        double next = 0.0, lastBeat = -100.0;
        uint32_t hash = 0;
    };
    struct VoiceGlobals
    {
        int mode = 0, maxActive = 5, rotate = 0, memory = 4, recursion = 1, method = 0, oct = 0;
        double segBeats = 4.0;
        float chaos = 0, density = 0.5f, rest = 0, noteProb = 1, overlap = 1, silence = 0, densEvo = 0, harmony = 0, tension = 0.3f;
        float evoSpeed = 0, mutProb = 0.5f, complexity = 0.5f, repeat = 0.3f, variation = 0.4f, rhythm = 0, gate = 1, vel = 1;
        std::array<bool, 5> audible {}, locked {};
        std::array<int, 5> ch {};
        std::array<float, 5> vvel {};
        std::array<double, 5> rate {};
        VoiceGlobals withRepeat (float r) const { auto c = *this; c.repeat = r; return c; }
    };
    struct VoiceStep { int note = -1; float vel = 0; double len = 0; int ratchet = 1; int ch = 0; };
    VoiceGlobals voiceGlobals() const;
    int voiceMaskFor (long long seg, const VoiceGlobals& g, uint32_t seed, int enabled) const;
    static void voiceEvolveStep (VoiceRt& rt, int root, const psy::Key& key, const VoiceGlobals& g, std::mt19937& rng, float amount);
    VoiceStep voiceStep (int v, double t, std::array<VoiceRt, 5>& rts, std::mt19937& rng, int root, const psy::Key& key, const VoiceGlobals& g,
                         const psy::voices::Settings& s, int mask, const std::vector<int>& chordPcs, long long seg) const;
    long long vSegIdx = -1000;
    int vMask = 31;
    std::array<VoiceRt, 5> vRt;
    bool vRunning = false;
    int vRoot = -1;
    uint32_t vSeed = 11;
    std::mt19937 vRng { 99u };
    mutable juce::SpinLock vLock;
    VoicesView vView;
    psy::Pattern freshDicePattern();
    bool lastArpOn = false;
    std::vector<int> lastArpNotes;

    double sr = 44100.0;
    int64_t sampleClock = 0;
    double freeBeatAtBlockStart = 0.0;
    bool wasHostPlaying = false;
    // 16.12.: Loop-Sprung der DAW – kurz danach dürfen späte Note-Offs / Alle-Noten-aus die neu angeschlagene Taste nicht beenden
    double lastBlockEndPpq = -1.0e9;
    int64_t loopJumpSample = -1, loopGraceUntil = -1, lastOutNoteSample = 0;
    std::array<int64_t, 128> keyOnSample {};
    std::array<bool, 128> ignoredOff {};
    bool silentLogged = false;
    bool rootFollowActive (int mode) const;
    struct RootSync : juce::Timer
    {
        FractalKeysProcessor& p;
        explicit RootSync (FractalKeysProcessor& o) : p (o) { startTimerHz (15); }
        void timerCallback() override { p.syncFollowRoot(); }
    };
    // 17.12.: Ausgabe mitschreiben (Noten pro Takt, hängende Ausgabe-Noten) – zeigt, ob FractalKeys selbst stumm wird
    int64_t logBar = -1; int logBarOns = 0;
    std::vector<int64_t> outOnSample = std::vector<int64_t> (16 * 128, 0);   // im Heap: das Processor-Objekt bleibt klein
    std::vector<uint8_t> outHangLogged = std::vector<uint8_t> (16 * 128, 0);
    int lastMode = -1;
    int lastChannel = 1;
    juce::Random random;

    PreviewSynth preview;
public:
    MidiLog midiLog;   // 17.12.: Mitschreiben (öffentlich: Editor zeigt den Status)
    RootSync rootSync { *this };   // 17.12.: Grundton-Regler folgt der Clip-Note (Nachrichten-Thread)
    InstrumentHost host;   // geladenes Instrument (VST3), spielt die erzeugten Noten direkt
    JamEngine jam;         // JAM: Loop, Glitch, Scatter, Tonsprünge, CC-Zufall, Audio-Glitch, Pan-Jitter
private:

    // Hilfsfunktionen Audio
    struct OutEvent { int sample; int order; juce::MidiMessage msg; };
    std::vector<OutEvent> outEvents;

    // Buchhaltung über alles, was wirklich an den Synth rausgeht (pro Kanal und Note).
    // Garantiert: zu jedem Note-On kommt genau ein Note-Off, nie ein doppeltes Note-On.
    std::array<std::array<uint8_t, 128>, 16> outActive {};
    std::array<std::array<uint8_t, 128>, 16> outCount {};   // Master Oktave: wie viele Quell-Noten halten eine gesendete Tonhöhe (Verschiebung geändert -> zwei Quellen, eine Tonhöhe)
    std::array<std::array<int16_t, 128>, 16> outPitch {};   // Master Oktave: gesendete Tonhöhe je Quell-Note (−1 = nicht gesendet), im Konstruktor auf −1
    std::array<int16_t, 16> ccSent {};                      // Master MIDI-Lautstärke: zuletzt gesendeter CC7 je Kanal (−1 = Kanal noch nicht benutzt)
    std::atomic<bool> panicRequest { false }, flushRequest { false };
    bool wasBypassed = false;
    void resetLiveState();
    void writeOutput (juce::MidiBuffer& midi, int numSamples, bool killAll, bool sendPanicCC);


    void handleNoteOn  (int note, float vel, int sample, int mode, int channel);
    void handleNoteOff (int note, int sample, int mode, int channel);
    void directNoteOn  (int note, float vel, int sample, int channel);
    void directNoteOff (int note, int sample, int channel);
    void seqNoteOn (int note, float vel, double lengthSamples, int sample, int channel);
    void emitPendingOffs (int fromSample, int toSample, int channel);
    void emitPendingOns (int fromSample, int toSample, int channel);
    void allNotesOff (int sample, int channel);
    void runSequencer (double beatFrom, double beatTo, int sampleFrom, double samplesPerBeat,
                       bool hostPlaying, int mode, int channel);
    std::vector<int> notesForArp() const;
    std::vector<int> arpPool (const std::vector<int>& notes) const;
    void runArp (double beatFrom, double beatTo, int sampleFrom, double samplesPerBeat, int channel);
    void runProgression (double beatFrom, double beatTo, int sampleFrom, double samplesPerBeat, int channel, bool hear);
    const std::vector<HeldKey>& activeKeys() const;

    // ---- MELODIE: eigene Zustandsverwaltung (nur Audio-Thread), feste Speicher – keine Allokation im Echtzeitpfad ----
    psy::melody::Engine melEngine;
    // Phase A5: Detail-Einstellungen der Engines (Nachrichten-Thread, im Projektzustand „engSettings“) und lock-freie Kopie im Audio-Thread
    psy::engine::EngineSettings engDetail;
    psy::Exchange<psy::engine::EngineSettings> engToAudio;
    psy::engine::EngineSettings engRt;
    psy::mintel::State melIntelState;                   // Phase B: Zustand der intelligenten Melodie (Audio-Thread)
    psy::hctx::Context harmonyCtx;                      // Phase A3: harmonische Zeitachse (Audio-Thread)
    psy::Exchange<psy::hctx::Context> harmonyForGui;    // lock-freie Kopie für die GUI
    std::vector<psy::Chord> melProgBuf;          // im Konstruktor auf maxProg reserviert (danach keine Allokation)
    int melLastMode = -1;
    bool melNewTake = true;
    double melLastReleaseBeat = -1.0e9, melLastEventBeat = -1.0e9;
    bool melBeatValid = false;                   // Beat dieses Blocks schon bekannt (für Aufnahme-Zeitpunkte)
    int melKillPending = 0;                      // „alles aus“ am Blockanfang: Sample + 1, Zeitpunkt wird nachgetragen, sobald der Beat bekannt ist
    std::atomic<bool> melResetRequest { false }; // Preset/Projekt geladen -> alle Melodie-Noten beenden
    std::atomic<double> melNowBeat { 0.0 };
    psy::melody::Settings melodySettings() const;
    psy::melody::Context melodyContextAt (double beat, int* chordPacked = nullptr, int* nextPacked = nullptr);
    void melodyNoteOn (int key, int pitch, float vel, int sample, int channel, bool wasEmpty);
    void melodyNoteOff (int key, int sample, int channel);
    void melodyAllOff (int sample, int channel);
    void melodyOut (int note, float vel, bool on, bool generated, int sample, int channel, double beat);
    // Aufnahme: lock-freier Puffer aus Atomics, Generationszähler gegen Lesen während des Zurücksetzens
    static constexpr int melCapMax = 4096;
    std::array<std::atomic<double>, melCapMax> melCapBeat {};
    std::array<std::atomic<uint32_t>, melCapMax> melCapData {};   // Tonhöhe | Velocity << 7 | Art << 14 (0 an, 1 aus, 2 alles aus) | erzeugt << 16
    std::atomic<int> melCapCount { 0 };
    std::atomic<uint32_t> melCapGen { 0 };
    void melCapture (double beat, int note, int vel127, int type, bool generated);
    void melCaptureReset();

    // ---- VOICE-TO-MELODY: Daten (geschützt durch voiceLock; nie im Audio-Thread) ----
    mutable juce::CriticalSection voiceLock;
    std::vector<float> voiceAudio;               // Original, Mono, 16 kHz
    juce::String voiceName, voiceMsg, voiceAudioB64;   // B64 = FLAC-komprimiert, einmal berechnet (schnelles Speichern)
    bool voiceKeep = true;
    psy::voice::Result voiceResult;              // Tonhöhenkurve + erkannte Noten
    std::vector<float> voiceEnv;
    std::atomic<int> voiceJobs { 0 };
    bool voiceInState = true;
    void voiceSetAudio (std::vector<float> audio16k, const juce::String& name, bool analyse, bool keepNotes);
    static juce::String voiceEncode (const std::vector<float>& audio16k);
    static std::vector<float> voiceDecode (const juce::String& b64);
    static juce::String voiceNotesToString (const std::vector<psy::voice::Note>& notes);
    static std::vector<psy::voice::Note> voiceNotesFromString (const juce::String& s);
    juce::ThreadPool voicePool { 1 };            // zuletzt deklariert: wird zuerst beendet (wartet auf laufende Analyse)

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FractalKeysProcessor)
};
