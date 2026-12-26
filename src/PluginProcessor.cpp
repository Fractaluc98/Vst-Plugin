#include "PluginProcessor.h"
#include "core/BassEvolve.h"
#include "core/LenGroove.h"
#include "core/VoiceLead.h"
#include "core/SmartVoicing.h"
#include "core/MelodyIdeas.h"
#include "core/PhraseConvert.h"
#include <juce_audio_formats/juce_audio_formats.h>   // Voice-to-Melody: WAV/AIFF/FLAC lesen, FLAC fürs Projekt
#include "PluginEditor.h"
#include "core/ChordDetect.h"
#include "core/Harmony.h"

using namespace psy;

static juce::String U8 (const char* t) { return juce::String::fromUTF8 (t); }

// ============================================================================
//  Parameter
// ============================================================================
juce::StringArray FractalKeysProcessor::rateNames()
{
    return { "1/4", "1/8", "1/8 T", "1/16", "1/16 T", "1/32", "1/32 T", "1/2", "1/1" };
}

juce::StringArray FractalKeysProcessor::kosmosRateNames()
{
    return { "1/64", "1/32", "1/32 T", "1/16", "1/16 T", "1/8", "1/8 T", "1/4", "1/2", "1/1" };
}

double FractalKeysProcessor::kosmosRateBeats (int index)
{
    static const double b[] = { 1.0 / 16.0, 0.125, 1.0 / 12.0, 0.25, 1.0 / 6.0, 0.5, 1.0 / 3.0, 1.0, 2.0, 4.0 };
    return b[juce::jlimit (0, 9, index)];
}

double FractalKeysProcessor::rateToBeats (int index)
{
    static const double beats[] = { 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125, 1.0 / 12.0, 2.0, 4.0 };
    return beats[juce::jlimit (0, 8, index)];
}

static juce::StringArray toSA (const std::vector<const char*>& v)
{
    juce::StringArray a;
    for (auto* s : v) a.add (juce::String::fromUTF8 (s));
    return a;
}

juce::AudioProcessorValueTreeState::ParameterLayout FractalKeysProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;

    auto choice = [&l] (const char* id, const char* name, StringArray items, int def)
    { l.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, String::fromUTF8 (name), items, def)); };
    auto integer = [&l] (const char* id, const char* name, int lo, int hi, int def)
    { l.add (std::make_unique<AudioParameterInt> (ParameterID { id, 1 }, String::fromUTF8 (name), lo, hi, def)); };
    auto boolean = [&l] (const char* id, const char* name, bool def)
    { l.add (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, String::fromUTF8 (name), def)); };
    auto real = [&l] (const char* id, const char* name, float lo, float hi, float def)
    { l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, String::fromUTF8 (name), NormalisableRange<float> (lo, hi, 0.01f), def)); };

    StringArray roots;
    for (auto* n : noteNames()) roots.add (n);
    StringArray scales;
    for (auto& s : allScales()) scales.add (String::fromUTF8 (s.name));

    // Allgemein
    choice ("root",    "Grundton", roots, 6);
    choice ("scale",   "Skala", scales, std::max (0, scaleIndexByName ("Phrygisch")));
    choice ("keymap",  "Tasten", StringArray { String ("Aus (frei)"), String ("Einrasten"), String::fromUTF8 ("Nur weiße Tasten") }, 1);
    choice ("mode",    "Modus", { "Noten", "Akkorde", "Pattern" }, 0);
    integer ("channel", "MIDI-Kanal", 1, 16, 1);
    boolean ("preview", String::fromUTF8 ("Vorhören").toRawUTF8(), false);
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "noteLen", 1 }, String::fromUTF8 ("Notenlänge"),
                                                  NormalisableRange<float> (10.0f, 200.0f, 1.0f), 100.0f,
                                                  AudioParameterFloatAttributes().withLabel ("%")));
    integer ("octShift", "Oktave verschieben", -4, 4, 0);   // Master Oktave: zentral am Ausgang (writeOutput + Exporte)
    real ("previewVol", "Vorhör-Lautstärke", 0.0f, 1.0f, 0.6f);

    // Akkorde
    choice ("chordType", "Akkord-Typ", toSA (chordTypeNames()), 0);
    integer ("chordInv", "Umkehrung", 0, 3, 0);
    boolean ("chordSpread", "Offene Lage", false);
    boolean ("chordBass", "Bass-Note", false);

    // Arp
    choice ("arpRate", "Arp-Tempo", rateNames(), 3);
    choice ("arpMode", "Arp-Richtung", toSA (arpModeNames()), 0);
    integer ("arpOct", "Arp-Oktaven", 1, 4, 1);
    real ("arpGate", String::fromUTF8 ("Arp-Notenlänge").toRawUTF8(), 0.05f, 1.0f, 0.5f);
    boolean ("latch", "Halten (Latch)", false);
    boolean ("arpOn", "Arp an", false);
    integer ("arpSteps", "Arp-Steps", 1, kMaxArpSteps, 8);
    boolean ("arpStepsOn", "Arp: Step-Sequenzer an", true);
    real ("arpChance", "Arp-Chance", 0.0f, 1.0f, 1.0f);
    {
        StringArray reps { String::fromUTF8 ("∞") };
        for (int i = 1; i <= 16; ++i) reps.add (String (i));
        choice ("arpRepeats", "Arp-Wiederholungen", reps, 0);
    }
    integer ("arpOffset", "Arp-Versatz", 0, kMaxArpSteps - 1, 0);
    integer ("arpShift", "Arp-Transpose (Stufen)", -7, 7, 0);
    integer ("arpRange", "Arp-Transpose-Bereich", 0, 8, 0);
    choice ("arpTrans", "Arp-Transpose-Richtung", StringArray { "Hoch", "Runter", "Hoch-Runter", "Zufall" }, 0);
    boolean ("arpThru", "Arp: Thru (Originalnoten mitspielen)", false);
    choice ("arpRetrig", "Arp: Retrigger", StringArray { "Launch (neue Phrase)", "Jede neue Note", "Alle 1 Takt", "Alle 2 Takte", "Alle 4 Takte" }, 0);
    choice ("arpLaunchQ", "Arp: Launch Quant", StringArray { "Aus", "1/16", "1/8", "1/4", "1 Takt" }, 1);
    boolean ("arpTrip", "Arp: Triole", false);
    real ("arpEvoAmt", "Arp: Evolution", 0.0f, 1.0f, 0.3f);
    boolean ("arpDot", "Arp: Punktiert", false);
    boolean ("arpHzMode", "Arp: Hz statt BPM", false);
    real ("arpHz", "Arp-Tempo (Hz)", 0.5f, 32.0f, 8.0f);
    {
        StringArray stepRates { "Global" };
        stepRates.addArray (rateNames());
        for (int i = 0; i < kMaxArpSteps; ++i)
        {
            const String n (i + 1);
            l.add (std::make_unique<AudioParameterChoice> (ParameterID { "arpS" + String (i) + "A", 1 }, "Step " + n + " Aktion",
                                                           toSA (arpActionNames()), 0));
            l.add (std::make_unique<AudioParameterChoice> (ParameterID { "arpS" + String (i) + "R", 1 }, "Step " + n + " Tempo",
                                                           stepRates, 0));
            l.add (std::make_unique<AudioParameterFloat> (ParameterID { "arpS" + String (i) + "C", 1 }, "Step " + n + " Chance",
                                                          NormalisableRange<float> (0.0f, 1.0f, 0.01f), 1.0f));
            l.add (std::make_unique<AudioParameterInt> (ParameterID { "arpS" + String (i) + "O", 1 }, "Step " + n + " Oktave",
                                                        -2, 2, 0));
            l.add (std::make_unique<AudioParameterBool> (ParameterID { "arpS" + String (i) + "E", 1 }, "Step " + n + " an", true));
            // Phase 7: Notenlänge pro Step (0 = globales Gate)
            l.add (std::make_unique<AudioParameterFloat> (ParameterID { "arpS" + String (i) + "L", 1 }, String::fromUTF8 ("Step ") + n + String::fromUTF8 (" Länge"),
                                                          NormalisableRange<float> (0.0f, 1.5f, 0.01f), 0.0f));
        }
    }

    // Pattern (live)
    choice ("patRate", "Pattern-Tempo", rateNames(), 3);
    real ("swing", "Swing", 0.0f, 0.6f, 0.0f);
    choice ("module", "Aktives Modul", StringArray { "Generator", "Kosmos", "Dialog", "Stimmen", "Akkorde", "Melodie" }, 0);   // Module nur hinten anhängen
    boolean ("dlgOn", "Dialog an", false);
    boolean ("voicesOn", "Stimmen an", false);
    for (int i = 1; i <= psy::lfo::numLfos; ++i)
    {
        const String p = "lfo" + String (i);
        const String n = "LFO " + String (i) + " ";
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { p + "Shape", 1 }, n + "Form", toSA (psy::lfo::shapeNames()), i == 2 ? 6 : (i == 3 ? 2 : 0)));
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { p + "Rate", 1 }, n + "Tempo", toSA (psy::lfo::rateNames()), i == 1 ? 3 : (i == 2 ? 6 : 5)));
        l.add (std::make_unique<AudioParameterBool> (ParameterID { p + "HzMode", 1 }, n + "Hz statt BPM", false));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { p + "Hz", 1 }, n + "Hz", NormalisableRange<float> (0.05f, 20.0f, 0.01f, 0.4f), 1.0f));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { p + "Smooth", 1 }, n + "Smooth", NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.0f));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { p + "Rise", 1 }, n + "Rise (Beats)", NormalisableRange<float> (0.0f, 8.0f, 0.01f), 0.0f));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { p + "Delay", 1 }, n + "Delay (Beats)", NormalisableRange<float> (0.0f, 8.0f, 0.01f), 0.0f));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { p + "Phase", 1 }, n + "Phase", NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.0f));
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { p + "Retrig", 1 }, n + "Modus", toSA (psy::lfo::modeNames()), 0));
        // Erweiterung (Serum-Stil)
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { p + "Sync", 1 }, n + "Tempo (Notenwert)", toSA (psy::lfo::syncNames()), i == 1 ? 4 : (i == 2 ? 13 : 10)));
        l.add (std::make_unique<AudioParameterBool> (ParameterID { p + "On", 1 }, n + "an", true));
        l.add (std::make_unique<AudioParameterBool> (ParameterID { p + "Uni", 1 }, n + "Unipolar", false));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { p + "Depth", 1 }, n + "Depth", NormalisableRange<float> (0.0f, 1.0f, 0.01f), 1.0f));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { p + "Offset", 1 }, n + "Offset", NormalisableRange<float> (-1.0f, 1.0f, 0.01f), 0.0f));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { p + "Width", 1 }, n + "Skew / Pulsbreite", NormalisableRange<float> (0.02f, 0.98f, 0.01f), 0.5f));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { p + "Fall", 1 }, n + "Fall (Beats)", NormalisableRange<float> (0.0f, 8.0f, 0.01f), 0.0f));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { p + "Rand", 1 }, n + "Zufall", NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.0f));
        l.add (std::make_unique<AudioParameterInt> (ParameterID { p + "Quant", 1 }, n + "Quantisierung (Stufen)", 0, 16, 0));
    }
    for (int j = 1; j <= psy::lfo::numSlots; ++j)
    {
        const String p = "m" + String (j);
        const String n = "Matrix " + String (j) + " ";
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { p + "Src", 1 }, n + "Quelle", StringArray { "Aus", "LFO 1", "LFO 2", "LFO 3", "LFO 4" }, 0));
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { p + "Tgt", 1 }, n + "Ziel", toSA (psy::lfo::targetNames()), 0));
        l.add (std::make_unique<AudioParameterInt> (ParameterID { p + "CC", 1 }, n + "CC-Nummer", 1, 127, 20 + j));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { p + "Amt", 1 }, n + String::fromUTF8 ("Stärke"), NormalisableRange<float> (-1.0f, 1.0f, 0.01f), 0.5f));
        l.add (std::make_unique<AudioParameterBool> (ParameterID { p + "Byp", 1 }, n + "Bypass", false));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { p + "Crv", 1 }, n + "Kurve", NormalisableRange<float> (-1.0f, 1.0f, 0.01f), 0.0f));
    }
    // ---- Globale Einstellungen ----
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "hostSync", 1 }, "Tempo vom Host", true));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "freeBpm", 1 }, "Eigenes Tempo (BPM)", NormalisableRange<float> (60.0f, 220.0f, 0.1f), 140.0f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "lfoRateAll", 1 }, "LFO-Tempo global", NormalisableRange<float> (0.25f, 4.0f, 0.01f, 0.5f), 1.0f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "lfoSpread", 1 }, "LFO-Phasenversatz", NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.0f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "modDepthAll", 1 }, "Modulation global", NormalisableRange<float> (0.0f, 2.0f, 0.01f), 1.0f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "modSlew", 1 }, "Modulation glätten", NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.0f));
    boolean ("voicesThru", "Stimmen: eigene Noten hören", false);
    {
        //                     an    Art                         Tempo Länge Dichte Chaos Intervall
        const bool on[]    = { true, true, true, false, false };
        const int type[]   = { 0, 1, 5, 4, 3 };
        const int rate[]   = { 3, 1, 3, 0, 5 };
        const int len[]    = { 16, 12, 16, 4, 16 };
        const float dens[] = { 0.85f, 0.7f, 0.75f, 1.0f, 0.6f };
        for (int v = 0; v < 5; ++v)
        {
            const String p = "v" + String (v + 1);
            const String n = "Stimme " + String (v + 1) + " ";
            l.add (std::make_unique<AudioParameterBool> (ParameterID { p + "On", 1 }, n + "an", on[v]));
            l.add (std::make_unique<AudioParameterChoice> (ParameterID { p + "Type", 1 }, n + "Art", toSA (psy::voices::typeNames()), type[v]));
            l.add (std::make_unique<AudioParameterChoice> (ParameterID { p + "Rate", 1 }, n + "Tempo", rateNames(), rate[v]));
            l.add (std::make_unique<AudioParameterInt> (ParameterID { p + "Len", 1 }, n + String::fromUTF8 ("Länge"), 2, 32, len[v]));
            l.add (std::make_unique<AudioParameterFloat> (ParameterID { p + "Prob", 1 }, n + "Wahrscheinlichkeit", NormalisableRange<float> (0.0f, 1.0f, 0.01f), 1.0f));
            l.add (std::make_unique<AudioParameterFloat> (ParameterID { p + "Dens", 1 }, n + "Dichte", NormalisableRange<float> (0.0f, 1.0f, 0.01f), dens[v]));
            l.add (std::make_unique<AudioParameterFloat> (ParameterID { p + "Chaos", 1 }, n + "Chaos", NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.3f));
            l.add (std::make_unique<AudioParameterChoice> (ParameterID { p + "Iv", 1 }, n + "Intervall", toSA (psy::voices::intervalNames()), 0));
            l.add (std::make_unique<AudioParameterInt> (ParameterID { p + "Oct", 1 }, n + "Oktave", -2, 2, v == 2 ? -1 : (v == 3 ? -1 : 0)));
            l.add (std::make_unique<AudioParameterInt> (ParameterID { p + "Ch", 1 }, n + "MIDI-Kanal (0 = Haupt)", 0, 16, 0));
            l.add (std::make_unique<AudioParameterFloat> (ParameterID { p + "Vel", 1 }, n + "Velocity", NormalisableRange<float> (0.05f, 1.0f, 0.01f), 1.0f));
            l.add (std::make_unique<AudioParameterBool> (ParameterID { p + "Mute", 1 }, n + "Mute", false));
            l.add (std::make_unique<AudioParameterBool> (ParameterID { p + "Solo", 1 }, n + "Solo", false));
            l.add (std::make_unique<AudioParameterBool> (ParameterID { p + "Lock", 1 }, n + "Lock (geschützt)", false));
        }
    }
    // ---- STIMMEN 2.0: global ----
    choice ("vgRateMul", "Stimmen: Tempo aller Stimmen",
            StringArray { String::fromUTF8 ("¼ (4× langsamer)"), String::fromUTF8 ("½ (halb so schnell)"), String::fromUTF8 ("punktiert (⅔)"),
                          "1x (normal)", String::fromUTF8 ("triolisch (1½×)"), String::fromUTF8 ("2× schneller"), String::fromUTF8 ("4× schneller") }, 3);
    choice ("vgMode", "Stimmen: Aktivität", toSA (psy::voices::activityNames()), 0);
    integer ("vgMax", "Stimmen: max. aktiv", 1, 5, 5);
    choice ("vgSeg", "Stimmen: Wechsel alle", toSA (psy::voices::segmentNames()), 1);
    integer ("vgRotate", "Stimmen: Auswahl verschieben", 0, 4, 0);
    real ("vgChaos", "Stimmen: Chaos / Mutation", 0.0f, 1.0f, 0.0f);
    real ("vgDens", "Stimmen: Dichte", 0.0f, 1.0f, 0.5f);
    real ("vgRest", "Stimmen: Pausen", 0.0f, 1.0f, 0.0f);
    real ("vgNoteProb", "Stimmen: Noten-Wahrscheinlichkeit", 0.0f, 1.0f, 1.0f);
    real ("vgOverlap", "Stimmen: Überlappung", 0.0f, 1.0f, 1.0f);
    real ("vgSilence", "Stimmen: Stille-Abschnitte", 0.0f, 1.0f, 0.0f);
    real ("vgDensEvo", "Stimmen: Dichte-Welle", 0.0f, 1.0f, 0.0f);
    real ("vgHarm", "Stimmen: Harmonie-Intelligenz", 0.0f, 1.0f, 0.0f);
    real ("vgTension", "Stimmen: Spannung", 0.0f, 1.0f, 0.3f);
    real ("vgEvoSpeed", "Stimmen: Evolution Tempo", 0.0f, 1.0f, 0.0f);
    real ("vgMutProb", "Stimmen: Mutations-Wahrscheinlichkeit", 0.0f, 1.0f, 0.5f);
    real ("vgComplex", "Stimmen: Komplexität", 0.0f, 1.0f, 0.5f);
    real ("vgRepeat", "Stimmen: Wiederholung (Gedächtnis)", 0.0f, 1.0f, 0.3f);
    real ("vgVariation", "Stimmen: Variation", 0.0f, 1.0f, 0.4f);
    integer ("vgMemory", "Stimmen: Gedächtnis (Motive)", 1, 8, 4);
    integer ("vgRecursion", "Stimmen: Rekursionstiefe", 0, 3, 1);
    choice ("vgMethod", "Stimmen: Verfahren", toSA (psy::voices::methodNames()), 0);
    real ("vgRhythm", "Stimmen: Rhythmus-Variation", 0.0f, 1.0f, 0.0f);
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "vgGate", 1 }, "Stimmen: Notenlänge", NormalisableRange<float> (0.1f, 1.5f, 0.01f), 1.0f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "vgVel", 1 }, "Stimmen: Velocity", NormalisableRange<float> (0.1f, 1.0f, 0.01f), 1.0f));
    integer ("vgOct", "Stimmen: Oktave", -2, 2, 0);
    choice ("dlgMode", "Dialog-Modus", StringArray { "Antwort (Call & Response)", "Wege (aus einer Note)", "Gegenstimme live" }, 0);
    choice ("dlgType", "Antwort-Art", toSA (psy::dialog::responseNames()), 0);
    choice ("dlgLen", "Phrasen-Länge", StringArray { "Wie gespielt", "1 Takt", "2 Takte", "4 Takte" }, 0);
    real ("dlgClean", "Aufräumen", 0.0f, 1.0f, 0.75f);
    real ("dlgChaos", "Intelligenz <-> Chaos", 0.0f, 1.0f, 0.3f);
    real ("dlgEvolve", "Entwicklung", 0.0f, 1.0f, 0.4f);
    boolean ("dlgFreeze", "Einfrieren", false);
    choice ("dlgRate", "Dialog-Tempo", rateNames(), 3);
    integer ("dlgOct", "Antwort-Oktave", -2, 2, 0);
    boolean ("dlgThru", "Eigene Noten hören", true);
    boolean ("dlgThruCv", "Gegenstimme: eigene Noten hören", false);
    choice ("dlgExport", "Dialog-Export", toSA (psy::midiexport::dialogKindNames()), 1);
    boolean ("dlgTwoTracks", "Dialog-Export: 2 Spuren", true);
    integer ("dlgPath", "Weg", 1, 4, 1);
    integer ("dlgPathLen", "Weg-Länge", 3, 16, 8);
    integer ("dlgDist", "Entfernung (Halbtöne)", 2, 24, 12);
    boolean ("ivOn", "Intervall-Engine an", false);
    real ("ivSame", "Intervall: Wiederholung", 0.0f, 1.0f, 0.3f);
    real ("ivSecond", "Intervall: Sekunde", 0.0f, 1.0f, 0.8f);
    real ("ivThird", "Intervall: Terz", 0.0f, 1.0f, 0.6f);
    real ("ivFourth", "Intervall: Quarte", 0.0f, 1.0f, 0.5f);
    real ("ivFifth", "Intervall: Quinte", 0.0f, 1.0f, 0.5f);
    real ("ivOctave", "Intervall: Oktave", 0.0f, 1.0f, 0.3f);
    integer ("patOct", "Pattern-Oktave", -3, 3, 0);
    boolean ("patAuto", "Auto-Play", false);
    boolean ("patRetrig", "Neustart bei Taste", true);

    // Generator
    choice ("genLength", String::fromUTF8 ("Länge").toRawUTF8(), { "8 Steps", "16 Steps", "32 Steps", "64 Steps" }, 1);
    choice ("cat", "Kategorie", StringArray { "Lead", "Bassline", "Schnelle Melodie" }, 0);
    choice ("genRhythm", "Rhythmus-Art", StringArray { "Rhythmus-Zellen", "Zufall pro Step" }, 0);
    integer ("genMotif", "Motiv-Länge", 2, 8, 4);
    choice ("genContour", "Motiv-Richtung", toSA (contourNames()), 0);
    choice ("genComplex", String::fromUTF8 ("Komplexität").toRawUTF8(), toSA (complexityNames()), 2);
    choice ("genPhrase", "Phrase", { "2 Beats", "1 Takt", "2 Takte" }, 0);
    choice ("genLevel", "Stufe", toSA (leadLevelNames()), 3);
    choice ("genAnswer", "Wiederholung", toSA (leadAnswerNames()), 0);
    boolean ("genEnding", "Abschluss", true);
    real ("genStaccato", "Staccato", 0.0f, 1.0f, 0.35f);
    real ("genDensity", "Dichte", 0.0f, 1.0f, 0.75f);
    choice ("genTone", String::fromUTF8 ("Töne").toRawUTF8(), toSA (toneModeNames()), 0);
    integer ("genRange", "Tonumfang (Okt.)", 1, 4, 1);
    integer ("genLowOct", "Tiefste Oktave", -2, 2, 0);
    real ("genJump", String::fromUTF8 ("Flach / Wild").toRawUTF8(), 0.0f, 1.0f, 0.3f);
    real ("genAnchor", "Anker (Kick)", 0.0f, 1.0f, 0.5f);
    real ("genVelRand", "Velocity-Zufall", 0.0f, 1.0f, 0.3f);
    real ("genAccent", "Akzente", 0.0f, 1.0f, 0.3f);
    real ("genGateRand", String::fromUTF8 ("Längen-Zufall").toRawUTF8(), 0.0f, 1.0f, 0.15f);
    real ("genLegato", "Glide-Anteil", 0.0f, 1.0f, 1.0f);
    real ("genGlide", "Glide", 0.0f, 1.0f, 0.0f);
    boolean ("genFlat", "Flat (nur Grundton)", false);
    choice ("arpMuster", "Arp-Muster", toSA (musterNames()), 1);
    // ---- Multi-Generator-Engine (Seite GENERATOREN) ----
    boolean ("genMaster", "Generatoren: Master", false);
    real ("gIntel", "Generatoren: Intelligenz", 0.0f, 1.0f, 0.7f);
    real ("gCrea", "Generatoren: Global Kreativität", 0.0f, 1.0f, 0.5f);
    real ("gChaos", "Generatoren: Global Chaos", 0.0f, 1.0f, 0.5f);
    real ("gEvo", "Generatoren: Global Evolution", 0.0f, 1.0f, 0.5f);
    real ("gDens", "Generatoren: Global Dichte", 0.0f, 1.0f, 0.5f);
    real ("gTension", "Generatoren: Spannung", 0.0f, 1.0f, 0.3f);
    choice ("gSpace", "Generatoren: Tonraum", toSA (psy::gen::spaceNames()), 0);
    boolean ("gAuto", "Generatoren: spielen mit Song (ohne Taste)", false);
    boolean ("gThru", "Generatoren: eigene Taste hören", false);
    boolean ("gTracks", "Generatoren-Export: eine Spur pro Generator", true);
    boolean ("vTracks", "Stimmen-Export: eine Spur pro Stimme", true);
    choice ("inRoot", "Eingang: Grundton", { "Erste Taste", "Tiefste Taste", "Akkord-Grundton", "Letzte Taste" }, 0);
    for (int k = 1; k <= kNumGen; ++k)
    {
        const juce::String p = "g" + juce::String (k);
        const int defType = psy::gen::centralOrder()[(size_t) (k - 1)];
        // sinnvolle Startwerte je Generator: Akkord-Generatoren als Arpeggio/Harmonie, die anderen als Melodie
        const int defOutK = defType == psy::gen::TriadGen ? 1 : defType == psy::gen::ConcentricCircles ? 0 : 0;
        const int defRate = defType == psy::gen::TriadGen ? 3 : defType == psy::gen::ConcentricCircles ? 4 : (defType == psy::gen::HelixEndless || defType == psy::gen::TerzDNA) ? 5 : 4;
        auto id = [&] (const char* suf) { return (p + suf).toStdString(); };
        auto nm = [&] (const char* suf) { return ("Gen " + juce::String (k) + " " + suf).toStdString(); };
        boolean (id ("On").c_str(), nm ("an").c_str(), k == 2);   // Start: Torus an
        boolean (id ("Mute").c_str(), nm ("Mute").c_str(), false);
        boolean (id ("Solo").c_str(), nm ("Solo").c_str(), false);
        choice (id ("Type").c_str(), nm ("Generator").c_str(), toSA (psy::gen::typeNames()), defType);
        choice (id ("Out").c_str(), nm ("Output").c_str(), toSA (psy::gen::outputNames()), defOutK);
        choice (id ("Rate").c_str(), nm ("Tempo").c_str(), toSA (psy::gen::rateNames()), defRate);
        choice (id ("Mult").c_str(), nm ("Multiplikator").c_str(), toSA (psy::gen::multNames()), 2);
        real (id ("Hz").c_str(), nm ("Hz").c_str(), 0.25f, 32.0f, 8.0f);
        integer (id ("Oct").c_str(), nm ("Oktave").c_str(), -3, 3, 0);
        real (id ("Vel").c_str(), nm ("Velocity").c_str(), 0.05f, 1.0f, 0.85f);
        real (id ("Dens").c_str(), nm ("Dichte").c_str(), 0.0f, 1.0f, 0.75f);
        real (id ("Prob").c_str(), nm ("Chance").c_str(), 0.0f, 1.0f, 1.0f);
        real (id ("Crea").c_str(), nm ("Kreativität").c_str(), 0.0f, 1.0f, 0.5f);
        real (id ("Chaos").c_str(), nm ("Chaos").c_str(), 0.0f, 1.0f, 0.3f);
        real (id ("Evo").c_str(), nm ("Evolution").c_str(), 0.0f, 1.0f, 0.5f);
        real (id ("Intel").c_str(), nm ("Intelligenz").c_str(), 0.0f, 1.0f, 0.7f);
        choice (id ("EvoDiv").c_str(), nm ("Reise-Tempo").c_str(), toSA (psy::gen::evoDivNames()), 0);
        integer (id ("Int").c_str(), nm ("Intervall-Bereich").c_str(), 1, 7, 4);
        integer (id ("Ch").c_str(), nm ("MIDI-Kanal").c_str(), 1, 16, 1);
        integer (id ("Off").c_str(), nm ("Startversatz (16tel)").c_str(), 0, 15, 0);
        real (id ("Phase").c_str(), nm ("Phase").c_str(), 0.0f, 1.0f, 0.0f);
        real (id ("Gate").c_str(), nm ("Gate").c_str(), 0.05f, 1.0f, 0.6f);
        real (id ("Swing").c_str(), nm ("Swing").c_str(), 0.0f, 0.5f, 0.0f);
        real (id ("Hum").c_str(), nm ("Humanize").c_str(), 0.0f, 1.0f, 0.0f);
        choice (id ("Comb").c_str(), nm ("Kombination").c_str(), toSA (psy::gen::combineNames()), 0);
    }
    // ---- Helix ----
    choice ("helixMode", "Helix-Modus", toSA (psy::helix::modeNames()), 0);
    choice ("helixDir", "Helix: Richtung", toSA (psy::helix::directionNames()), 0);
    integer ("helixOct", "Helix: Oktav-Bereich", 1, 4, 2);
    integer ("helixInt", "Helix: Intervall-Bereich", 1, 7, 3);
    real ("helixProb", "Helix: Noten-Wahrscheinlichkeit", 0.0f, 1.0f, 1.0f);
    real ("helixRep", "Helix: Wiederholung", 0.0f, 1.0f, 0.2f);
    real ("helixDens", "Helix: Dichte", 0.0f, 1.0f, 0.75f);
    choice ("helixRate", "Helix: Tempo", rateNames(), 3);
    real ("helixGate", "Helix: Gate", 0.05f, 1.0f, 0.6f);
    real ("helixSwing", "Helix: Swing", 0.0f, 0.5f, 0.0f);
    real ("helixVel", "Helix: Velocity-Welle", 0.0f, 1.0f, 0.5f);
    real ("helixRProb", "Helix: Rhythmus-Wahrscheinlichkeit", 0.0f, 1.0f, 0.8f);
    choice ("helixRateB", "Helix: Tempo B", rateNames(), 1);
    integer ("helixOctA", "Helix: Oktave A", -2, 2, 0);
    integer ("helixOctB", "Helix: Oktave B", -2, 2, 0);
    integer ("helixIntB", "Helix: Intervall B", 1, 7, 2);
    boolean ("helixTwoTracks", "Helix-Export: 2 Spuren", true);
    // ---- KOSMOS-Spieler: Muster spielen ohne ARP ----
    boolean ("kosmosOn", "KOSMOS-Seite aktiv", false);
    boolean ("kzThru", "KOSMOS: eigene Taste hören", false);
    boolean ("bassDiceFree", "Bass-Würfel: frei kombinieren", false);
    // Lead-VARIATION
    choice ("lvStrength", "Variation: Stärke", StringArray { "20 %", "50 %", "80 %" }, 1);
    choice ("lvWhat", "Variation: was ändert sich", StringArray { String::fromUTF8 ("Töne + Rhythmus"), String::fromUTF8 ("Nur Töne"), "Nur Rhythmus" }, 0);
    choice ("lvShape", "Variation: Form", StringArray { "Frei", String::fromUTF8 ("Aufwärts"), String::fromUTF8 ("Abwärts"), "Bogen", "Welle" }, 0);
    choice ("lvCplx", "Variation: Komplexität", StringArray { "Einfach", "Harmonisch", "Komplex" }, 1);
    choice ("lvRange", "Variation: Grenzen", StringArray { "Wie Original", "Eng", "Weit" }, 0);
    choice ("mzRate", "Kosmos: Tempo", kosmosRateNames(), 3);
    choice ("mzDir", "Kosmos: Richtung", toSA (psy::kosmos::directionNames()), 0);
    choice ("mzFig", "Kosmos: Figur", toSA (psy::kosmos::figureNames()), 0);
    choice ("mzRhy", "Kosmos: Rhythmus", toSA (psy::kosmos::rhythmNames()), 0);
    integer ("mzLen", "Kosmos: Länge", 3, 32, 16);
    integer ("mzOct", "Kosmos: Oktaven", 1, 4, 2);
    real ("mzChaos", "Kosmos: Chaos", 0.0f, 1.0f, 0.15f);
    real ("mzEvo", "Kosmos: Entwicklung", 0.0f, 1.0f, 0.5f);
    real ("mzDens", "Kosmos: Dichte", 0.0f, 1.0f, 1.0f);
    real ("mzGate", "Kosmos: Gate", 0.05f, 1.0f, 0.6f);
    real ("mzSwing", "Kosmos: Swing", 0.0f, 0.5f, 0.0f);
    choice ("musterRay", "Stern-Strahl", toSA (rayNames()), 5);
    boolean ("musterPole", "Pol + (aufwärts)", true);
    boolean ("musterSnap", "In meiner Skala (alt)", false);   // nur noch für alte Projekte (-> musterMode)
    choice ("musterMode", "Skalen-Modus", toSA (scaleModeNames()), 0);
    choice ("musterMessiaen", "Messiaen-Modus", toSA (messiaenNames()), 1);
    boolean ("progOn", "Akkordfolge spielen", false);
    choice ("journeyRate", "Reise-Tempo", StringArray { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32", "Frei (ms)" }, 1);
    real ("journeyMs", "Reise-Tempo frei (ms)", 60.0f, 1200.0f, 320.0f);
    choice ("journeyBars", "Reise: Länge pro Kapitel", StringArray { String::fromUTF8 ("Natürlich"), "1 Takt", "2 Takte", "4 Takte", "8 Takte" }, 0);
    integer ("journeyOct", "Reise: Oktave", -2, 2, 0);
    boolean ("journeySoft", "Reise: Cluster weich", true);
    real ("journeyChaos", "Reise: Intelligenz <-> Chaos", 0.0f, 1.0f, 0.0f);
    boolean ("journeyEvolve", "Reise: Entwickeln", false);
    for (int c = 0; c < psy::journey::numChapters; ++c)
        boolean (("jCh" + juce::String (c)).toRawUTF8(), (String::fromUTF8 ("Reise-Kapitel ") + juce::String (c + 1)).toRawUTF8(), c < psy::journey::classicChapters);
    real ("journeyVar", "Reise: Vielfalt", 0.0f, 1.0f, 0.0f);
    real ("journeyArc", "Reise: Bogen", 0.0f, 1.0f, 0.0f);
    real ("journeyMotif", "Reise: Leitmotiv", 0.0f, 1.0f, 0.0f);
    boolean ("journeyEndless", "Reise: endlos weiterentwickeln", false);
    boolean ("journeyHold", "Reise: Kapitel halten", false);
    // ---- Akkordfolgen 2.0 ----
    boolean ("progHear", "Akkorde hören", true);
    boolean ("progThru", "Akkorde: eigene Noten hören", false);
    boolean ("progFollow", "Melodien folgen den Akkorden", true);
    choice ("progRhythm", "Akkord-Rhythmus", toSA (psy::harmony::rhythmNames()), 0);
    choice ("progAuto", "Auto-Wechsel", StringArray { "Aus", "Frei", "Song-Form" }, 0);
    choice ("progAutoBars", "Auto-Wechsel alle", StringArray { "4 Takte", "8 Takte", "16 Takte" }, 1);
    real ("progSurprise", "Akkorde: Überraschung", 0.0f, 1.0f, 0.5f);
    real ("progColor", "Akkorde: Farbig", 0.0f, 1.0f, 0.2f);
    real ("progCourage", "Akkorde: Mut", 0.0f, 1.0f, 0.2f);
    // Akkorde: kreative Erweiterungen (Standard = Klang wie bisher)
    real ("progTension", "Akkorde: Spannung", 0.0f, 1.0f, 0.0f);
    choice ("progVoicing", "Akkorde: Voicing", toSA (psy::chordplus::allVoicingNames()), 0);   // neue Arten hinten angehängt
    real ("progEvolve", "Akkorde: Evolution", 0.0f, 1.0f, 0.0f);
    real ("progChaos", "Akkorde: Chaos", 0.0f, 1.0f, 0.0f);
    choice ("progMelody", "Akkorde: Melodie aus Akkorden", StringArray { "Aus", "8tel", "16tel" }, 0);
    // Phase 4: Harmony Styles, Complexity, Spannungsbogen, Orgelpunkt, rhythmische Variation, Smart Mutation (Standard = wie bisher)
    // Phase 6: Akkord-Ebene je Generator (Standard aus = Ausgabe unverändert)
    for (int t = 0; t < LayerReise; ++t)   // Stern-Reise: siehe hinten
    {
        const String pre (layerPrefix (t));
        const char* nm[] = { "Stern", "Torus", "Geometrie", "Helix", "Generator-Zentrale" };
        const String n = String::fromUTF8 ("Akkord-Ebene ") + nm[t];
        boolean ((pre + "On").toRawUTF8(), (n + ": an").toRawUTF8(), false);
        choice ((pre + "Type").toRawUTF8(), (n + ": Art").toRawUTF8(), toSA (psy::chordlayer::typeNames()), 0);
        choice ((pre + "Dens").toRawUTF8(), (n + ": Dichte").toRawUTF8(), toSA (psy::chordlayer::densityNames()), 0);
        choice ((pre + "Pos").toRawUTF8(), (n + ": Lage").toRawUTF8(), toSA (psy::chordlayer::positionNames()), 0);
    }
    choice ("progStyle", "Akkorde: Harmony Style", toSA (psy::harmony::styleNames()), 0);
    real ("progComplex", "Akkorde: Complexity", 0.0f, 1.0f, 0.5f);
    real ("progArc", "Akkorde: Spannungsbogen", 0.0f, 1.0f, 0.0f);
    choice ("progPedal", "Akkorde: Orgelpunkt", toSA (psy::harmony::pedalNames()), 0);
    real ("progRhyVar", "Akkorde: Rhythmische Variation", 0.0f, 1.0f, 0.0f);
    real ("progMutStr", "Akkorde: Smart-Mutation-Stärke", 0.0f, 1.0f, 0.5f);
    // ---- Kosmos-Reise / Varianten ----
    choice ("mrBars", "Kosmos-Reise: Kapitel-Länge", StringArray { "1 Takt", "2 Takte", "4 Takte", "8 Takte" }, 2);
    real ("mrArc", "Kosmos-Reise: Bogen", 0.0f, 1.0f, 0.6f);
    real ("mzVary", "Kosmos: Varianten über die Zeit", 0.0f, 1.0f, 0.0f);
    // GEOMETRIE (Formen & Mathematik)
    choice ("geoForm", "Geometrie: Form", toSA (psy::geo::formNames()), 1);
    real ("geoRot", "Geometrie: Rotation", 0.0f, 1.0f, 0.0f);
    real ("geoExp", "Geometrie: Ausdehnen/Zusammenziehen", -1.0f, 1.0f, 0.0f);
    real ("geoDist", "Geometrie: Verzerren", 0.0f, 1.0f, 0.0f);
    choice ("geoSym", "Geometrie: Symmetrie", juce::StringArray { "1x (aus)", "2x", "3x", "4x", "5x", "6x", "7x", "8x" }, 0);
    real ("geoCplx", "Geometrie: Komplexität", 0.0f, 1.0f, 0.5f);
    real ("geoEvo", "Geometrie: Evolution", 0.0f, 1.0f, 0.3f);
    choice ("chordLen", "Akkord-Länge", StringArray { String::fromUTF8 ("½ Takt"), "1 Takt", "2 Takte" }, 1);
    integer ("velMin", "Velocity Min", 1, 127, 20);
    integer ("velMax", "Velocity Max", 1, 127, 125);
    boolean ("velAccent", "Velocity: Beat betonen", false);
    choice ("genStructure", "Struktur", toSA (structureNames()), 1);
    choice ("genRoll", "Bass-Stil", toSA (bassStyleNames()), 0);
    choice ("genBar2", "Takt 2", toSA (bassBar2Names()), 1);
    choice ("genBassTone", String::fromUTF8 ("Bass-Töne").toRawUTF8(), toSA (bassToneNames()), 1);
    real ("genShift", "Beat-Wechsel", 0.0f, 1.0f, 0.15f);
    real ("genRatchet", "Roll", 0.0f, 1.0f, 0.15f);
    real ("genTension", "Spannung", 0.0f, 1.0f, 0.5f);
    boolean ("genEvolve", "Entwicklung", true);
    choice ("genFill", "Bass-Fill", toSA (fillTypeNames()), 9);   // neue Instanzen: Melodisch (eindeutig, reproduzierbar); Zufall nur auf Wunsch
    integer ("genFillLen", "Fill-Länge (Beats)", 1, 4, 2);
    choice ("genFillWhere", "Fill wo", toSA (fillWhereNames()), 0);

    // Export
    choice ("expLoops", "Wiederholungen", { "1x", "2x", "4x", "8x", "16x" }, 2);
    boolean ("expEvolve", "Entwicklung im Clip", false);   // 9.12.: Standard aus – der Clip spielt genau die Pianoroll (an = Varianten, sichtbar markiert)
    boolean ("liveEvolve", "Entwicklung live", false);

    // ---- Akkord-Section: Erweiterungen (Dezember 2026) – alles hinten angehängt, Standard = Klang wie bisher ----
    {
        namespace cp = psy::chordplus;
        // Chord Length: stufenlos regelbar, rastet auf musikalische Längen ein (1/8 Takt … 4 Takte)
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { "progLenK", 1 }, String::fromUTF8 ("Akkorde: Chord Length"),
                                                      NormalisableRange<float> (0.0f, 1.0f, 0.001f), cp::stepToKnob (5),
                                                      AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
                                                      { return String::fromUTF8 (cp::lenStepNames()[(size_t) cp::knobToStep (v)]); })));
        choice ("progLenMode", "Akkorde: Längen-Modus", toSA (cp::lenModeNames()), 0);
        choice ("progLenMin", "Akkorde: Länge Minimum", toSA (cp::lenStepNames()), 3);
        choice ("progLenMax", "Akkorde: Länge Maximum", toSA (cp::lenStepNames()), 7);
        real ("progLenRand", "Akkorde: Zufalls-Intensität", 0.0f, 1.0f, 0.6f);
        choice ("progLenQ", "Akkorde: Längen-Raster", toSA (cp::quantNames()), 2);
        boolean ("progLenVary", "Akkorde: Längen jede Runde neu", true);
        // Voicing Spread: 0 = eng, 50 % = wie bisher, 100 % = weit
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { "progSpread", 1 }, String::fromUTF8 ("Akkorde: Voicing Spread"),
                                                      NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.5f,
                                                      AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
                                                      {
                                                          if (std::abs (v - 0.5f) < 0.01f) return String::fromUTF8 ("Mitte");
                                                          return (v < 0.5f ? String::fromUTF8 ("Eng ") : String::fromUTF8 ("Weit ")) + String (juce::roundToInt (std::abs (v - 0.5f) * 200.0f)) + "%";
                                                      })));
        // Melodie aus Akkorden: über oder statt der Akkorde + Feinheiten
        choice ("progMelMode", "Akkorde: Melodie-Modus", toSA (cp::melModeNames()), 0);
        choice ("progMelTones", "Akkorde: Melodie-Töne", toSA (cp::melToneNames()), 0);
        choice ("progMelDir", "Akkorde: Melodie-Richtung", toSA (cp::melDirNames()), 0);
        real ("progMelDens", "Akkorde: Melodie-Dichte", 0.0f, 1.0f, 1.0f);
        real ("progMelJump", "Akkorde: Melodie-Sprünge", 0.0f, 1.0f, 0.0f);
        real ("progMelRhy", "Akkorde: Melodie-Rhythmus-Variation", 0.0f, 1.0f, 0.0f);
        real ("progMelGate", "Akkorde: Melodie-Gate", 0.1f, 1.0f, 0.9f);
        choice ("progMelLen", "Akkorde: Melodie-Notenlänge", toSA (cp::melLenNames()), 0);
        // Übergänge und Harmonische Reise
        choice ("progTrans", "Akkorde: Übergänge", toSA (cp::transitionNames()), 0);
        real ("progTransAmt", "Akkorde: Übergänge Stärke", 0.0f, 1.0f, 0.7f);
        choice ("progJourney", "Akkorde: Harmonische Reise", toSA (cp::journeyNames()), 0);
    }
    // ---- Modulation: Polarität pro Zuweisung (wie Serum) – „Wie LFO“ = bisheriges Verhalten ----
    for (int j = 1; j <= psy::lfo::numSlots; ++j)
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { "m" + String (j) + "Pol", 1 }, "Matrix " + String (j) + String::fromUTF8 (" Polarität"),
                                                       StringArray { "Wie LFO", "Bipolar", "Unipolar" }, 0));
    // ---- Stern-Reise: Akkord-Ebene (Standard aus = Reise unverändert) – hinten angehängt ----
    {
        const String pre (layerPrefix (LayerReise));
        const String n = String::fromUTF8 ("Akkord-Ebene Stern-Reise");
        boolean ((pre + "On").toRawUTF8(), (n + ": an").toRawUTF8(), false);
        choice ((pre + "Type").toRawUTF8(), (n + ": Art").toRawUTF8(), toSA (psy::chordlayer::typeNames()), 0);
        choice ((pre + "Dens").toRawUTF8(), (n + ": Dichte").toRawUTF8(), toSA (psy::chordlayer::densityNames()), 0);
        choice ((pre + "Pos").toRawUTF8(), (n + ": Lage").toRawUTF8(), toSA (psy::chordlayer::positionNames()), 0);
    }
    // ---- Beziehungs-Engine Stufe 1 (alles aus = Ausgabe unverändert) – hinten angehängt ----
    choice ("relKick", "Zusammenspiel: Bass und Kick", toSA (psy::relations::kickRuleNames()), 0);
    choice ("relKickGrid", "Zusammenspiel: Kick-Raster", toSA (psy::relations::kickGridNames()), 0);
    boolean ("relChord", "Zusammenspiel: Bass folgt der Akkordfolge", false);
    boolean ("relDuo", "Zusammenspiel: Lead-Partner zur Bassline", false);
    choice ("relDuoMode", "Zusammenspiel: Lead-Partner spielt", toSA (psy::relations::duoModeNames()), 0);
    integer ("relDuoCh", "Zusammenspiel: Lead-Partner MIDI-Kanal", 1, 16, 2);
    integer ("relDuoOct", "Zusammenspiel: Lead-Partner Oktaven über dem Bass", 0, 3, 2);
    choice ("relEnergy", "Zusammenspiel: Energieverlauf", toSA (psy::relations::energyNames()), 0);
    choice ("relEnergyBars", "Zusammenspiel: Energieverlauf Länge", toSA (psy::relations::energyBarsNames()), 1);
    real ("relEnergyAmt", "Zusammenspiel: Energieverlauf Stärke", 0.0f, 1.0f, 0.7f);
    real ("genNoteAmt", "Schnelle Melodie: Notenanzahl (0 = Auto)", 0.0f, 1.0f, 0.0f);   // hinten angehängt
    // ---- Phase 13: Skalierungsquelle pro Matrix-Slot (Aus = wie bisher) – hinten angehängt ----
    for (int j = 1; j <= psy::lfo::numSlots; ++j)
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { "m" + String (j) + "Scl", 1 }, "Matrix " + String (j) + " Skalierung",
                                                       StringArray { "Skal. aus", String::fromUTF8 ("× LFO 1"), String::fromUTF8 ("× LFO 2"), String::fromUTF8 ("× LFO 3"), String::fromUTF8 ("× LFO 4") }, 0));
    // ---- Phase 11: Dichte global (1 = alles spielt wie bisher) – hinten angehängt ----
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "densAll", 1 }, "Dichte global", NormalisableRange<float> (0.0f, 1.0f, 0.01f), 1.0f));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "arpStable", 1 }, "ARP-Zufall fest", false));   // aus = bisheriger Zufall
    // ---- Phase 7b: Velocity pro ARP-Step (0 = wie bisher) – hinten angehängt ----
    for (int i = 0; i < psy::kMaxArpSteps; ++i)
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { "arpS" + String (i) + "V", 1 }, "Step " + String (i + 1) + " Velocity",
                                                      NormalisableRange<float> (0.0f, 1.0f, 0.01f), 0.0f));
    // ---- Home/Base (9.12.): Bassline – Taste startet nur, Tonhöhe = Pianoroll. Neue Instanzen an; alte Projekte laden „aus“ (siehe setStateInformation) ----
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bassHome", 1 }, String::fromUTF8 ("Bassline: Taste startet nur (Home-Note fest)"), true));
    // ---- MELODIE (Intelligent Melody Engine, Phase 1) – eigenes Modul, wirkt nur, wenn das Modul aktiv ist – hinten angehängt ----
    choice ("meInMode", "Melodie: Eingabe", toSA (psy::melody::inputModeNames()), (int) psy::melody::Interpretation);
    integer ("meGenOct", "Melodie: Oktave Melodie", -2, 2, 0);
    real ("meOrigVel", "Melodie: Anteil Original", 0.0f, 1.0f, 0.8f);
    real ("meGenVel", "Melodie: Anteil Melodie", 0.0f, 1.0f, 1.0f);
    integer ("meSeed", "Melodie: Seed", 1, 999, 1);
    // ---- MASTER (hinten angehängt): MIDI-Lautstärke als CC7 (−1 = aus, Standard) und Velocity-Skalierung neuer Noten ----
    integer ("masterVol", "Master: MIDI-Lautstärke (CC7)", -1, 127, -1);
    real ("masterVel", "Master: Velocity", 0.0f, 1.0f, 1.0f);
    boolean ("vel100", "Velocity fest 100", true);   // 11.12.: Standard wie Cubase – alle Noten mit Velocity 100; aus = Dynamik/Groove der Generatoren
    // ---- ENGINE-EINSTELLUNGEN (Entwicklungsplan Phase A5, hinten angehängt): Modus, Eingriffsstärke, Mut; Seed = meSeed.
    //      Phase A: noch ohne Wirkung auf die Ausgabe (Melody Engine Phase 1 unverändert) ----
    choice ("meProfile", "Melodie-Engine: Modus", { "Bewahren", "Interpretieren", "Verwandeln" }, (int) psy::engine::Interpret);
    real ("meStrength", "Melodie-Engine: Eingriff", 0.0f, 1.0f, 0.5f);
    real ("meCourage", "Melodie-Engine: Mut", 0.0f, 1.0f, 0.0f);
    // ---- PHASE B: Intelligente Melodie-Engine an/aus (Standard aus = Phase 1 unverändert), hinten angehängt ----
    boolean ("meIntel", "Melodie-Engine: Intelligent", false);
    // ---- Modus „Akkorde“ (eine Taste = Akkord): Stimmführung zum vorigen Akkord (Standard aus = unverändert), hinten angehängt ----
    boolean ("chordLead", "Akkorde (Taste): Stimmführung", false);
    // ---- Akkordfolge: Strum (versetzter Anschlag wie auf der Gitarre), Standard 0 = unverändert, hinten angehängt ----
    real ("progStrum", "Akkorde: Strum", 0.0f, 1.0f, 0.0f);
    choice ("progStrumDir", "Akkorde: Strum-Richtung", StringArray { "Auf", "Ab", "Wechselnd" }, 0);
    // ---- Voicing „Intelligent“ (nur wirksam, wenn Voicing = Intelligent), hinten angehängt ----
    real ("progVColor", "Akkorde: Voicing-Farbe", 0.0f, 1.0f, 0.5f);
    real ("progVWidth", "Akkorde: Voicing-Breite", 0.0f, 1.0f, 0.3f);
    real ("progVSmooth", "Akkorde: Voicing-Glätte", 0.0f, 1.0f, 0.7f);
    // ---- Melodie-Seite „IDEEN“ (4 Ideen zur Akkordfolge), hinten angehängt; Vorhören standardmäßig aus ----
    choice ("ideaStyle", "Ideen: Stil", toSA (psy::ideas::styleNames()), 1);
    real ("ideaTension", "Ideen: Spannung", 0.0f, 1.0f, 0.3f);
    integer ("ideaOct", "Ideen: Oktave", -2, 2, 0);
    boolean ("ideaChords", "Ideen: Akkorde mithören", true);
    boolean ("ideaPlay", "Ideen: Vorhören (Taste halten)", false);
    // ---- KOSMOS · GEOMETRIE (Stern/Blume nach Carreño), hinten angehängt; Spielen standardmäßig aus ----
    boolean ("gsPlay", "Geometrie: Taste halten spielt", false);
    choice ("gsRoot", "Geometrie: Startton", StringArray { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 0);
    integer ("gsSteps", "Geometrie: Töne je Linie", 3, 24, 12);
    choice ("gsRate", "Geometrie: Tempo", StringArray { "1/32", "1/16", "1/8", "1/4" }, 1);
    real ("gsGate", "Geometrie: Notenlänge", 0.1f, 1.0f, 0.6f);
    integer ("gsOct", "Geometrie: Oktave", -2, 2, 0);
    choice ("gsCombine", "Geometrie: Linien kombinieren", StringArray { "Nacheinander (Frage/Antwort)", "Gleichzeitig (mehrstimmig)", "Verzahnt (Arpeggio)" }, 0);
    choice ("gsRhythm", "Geometrie: Rhythmus", StringArray { "Gerade", "Psy-Rollen (K-B-B-B)", "Punktiert (3-3-2)" }, 0);
    boolean ("gsMirror", "Geometrie: Spiegeln", false);
    boolean ("gsSnap", "Geometrie: In Tonart einrasten", false);
    boolean ("gsMelEng", "Geometrie: Melodie-Engine", false);
    // ---- AKKORDE · IDEEN (Akkord-Ideenstudio), hinten angehängt; wirkt nur auf Knopfdruck ----
    choice ("ciChar", "Akkord-Ideen: Charakter", toSA (psy::chordideas::characterNames()), 0);
    real ("ciDark", "Akkord-Ideen: Dunkelheit", 0.0f, 1.0f, 0.6f);
    choice ("ciCount", "Akkord-Ideen: Anzahl", StringArray { "4 Akkorde", "8 Akkorde" }, 0);
    boolean ("ciPedal", "Akkord-Ideen: Orgelpunkt", true);
    real ("ciMut", "Akkord-Ideen: Mut", 0.0f, 1.0f, 0.3f);

    // ---- JAM (12.12., Ideen aus Rhythmizer 5): alles aus = Ausgabe exakt wie vorher
    boolean ("jamLoop", "JAM Loop festhalten", false);
    choice ("jamLoopLen", "JAM Loop-Länge", { String::fromUTF8 ("½ Takt"), "1 Takt", "2 Takte", "4 Takte" }, 1);
    real ("jamGlitch", "JAM MIDI-Glitch", 0.0f, 1.0f, 0.0f);
    real ("jamScatter", "JAM Scatter", 0.0f, 1.0f, 0.0f);
    real ("jamJump", "JAM Tonsprünge", 0.0f, 1.0f, 0.0f);
    choice ("jamJumpMode", "JAM Sprung-Art", { "Oktave", "Oktave + Quinte", "Quinte" }, 0);
    boolean ("jamCcOn", "JAM CC-Zufall", false);
    choice ("jamCcNum", "JAM CC-Nummer", { "CC 74 Cutoff", "CC 71 Resonanz", "CC 1 Mod Wheel", "CC 11 Expression", "CC 16", "CC 17", "CC 18", "CC 19" }, 0);
    choice ("jamCcRate", "JAM CC-Tempo", { "1/4", "1/8", "1/16", "1/32" }, 2);
    real ("jamCcAmt", "JAM CC-Stärke", 0.0f, 1.0f, 0.5f);
    real ("jamCcBase", "JAM CC-Mitte", 0.0f, 1.0f, 0.5f);
    real ("jamCcGlide", "JAM CC-Gleiten", 0.0f, 1.0f, 0.3f);
    real ("jamAGlitch", "JAM Audio-Glitch", 0.0f, 1.0f, 0.0f);
    real ("jamPan", "JAM Pan-Jitter", 0.0f, 1.0f, 0.0f);
    for (int m = 1; m <= 4; ++m)
        real (("jamM" + std::to_string (m)).c_str(), ("JAM Makro " + std::to_string (m)).c_str(), 0.0f, 1.0f, 0.5f);
    // 13.12.: Bass-Evolve (nur hinten angehängt; Standard = bisheriges Verhalten)
    boolean ("bevOn", "Bass-Aufbau (Evolve) im Clip/live", false);
    integer ("bevNotes", "Evolve: Noten pro Stufe", 1, 16, 1);
    choice ("bevMove", "Evolve: wie weit", { "Halbton", "Skalenschritt", "Terz", "Quinte", "Oktave" }, 1);
    choice ("bevWhere", "Evolve: welche Noten", { String::fromUTF8 ("Zufällig"), "Mittlere Noten", "Offbeats", "Taktende", "Pattern-Ende" }, 1);
    choice ("bevDir", "Evolve: Richtung", { "Hoch und runter", "Nur hoch", "Nur runter" }, 0);
    integer ("bevGrow", "Evolve: Zuwachs pro Stufe", 0, 8, 1);
    choice ("bevHold", "Evolve: Wiederholungen pro Stufe", { "1x", "2x", "4x" }, 1);
    boolean ("bevTeaser", "Evolve: Vorgeschmack", true);
    // 15.12.: MIDI-Modifier wie in Cubase (zwei Random-Slots, Ausgabe), Variation-Regler im Lead
    // Modus: Aus · Beim Würfeln (jeder Wurf bekommt neue Längen/Velocity, die dann bleiben) · Live (ändern sich bei jedem Durchlauf)
    choice ("modMode", "MIDI-Modifier: Modus", { "Aus", String::fromUTF8 ("Beim Würfeln"), "Live" }, 0);
    const StringArray modTargets { "Aus", String::fromUTF8 ("Länge"), "Velocity" };
    choice ("mod1T", "Modifier Random 1: Ziel", modTargets, 1);
    integer ("mod1Max", "Modifier Random 1: Max", -120, 120, 60);
    integer ("mod1Min", "Modifier Random 1: Min", -120, 120, -18);
    choice ("mod2T", "Modifier Random 2: Ziel", modTargets, 2);
    integer ("mod2Max", "Modifier Random 2: Max", -120, 120, 10);
    integer ("mod2Min", "Modifier Random 2: Min", -120, 120, -20);
    boolean ("modGroove", "Modifier: Groove", true);
    real ("lvAmount", "Lead: Variation", 0.0f, 1.0f, 0.0f);
    boolean ("lenSnap32", "Notenlänge: Raster 1/32", true);
    // 17.12.: Grundton folgt der Clip-Note (G1 im Cubase-Clip -> Pattern in G, ab G1). Nur bei laufender DAW im Pattern-Modus.
    boolean ("rootFollow", "Grundton = Clip-Note", true);
    // 17.12.: GEOMETRIE (Orbit) – Formen auf dem Kreis, Schwerkraft, Ball
    choice ("orbBars", "Geometrie: Takte", { "1 Takt", "2 Takte", "4 Takte" }, 1);
    integer ("orbCorners", "Geometrie: Ecken", 1, 16, 5);
    integer ("orbRot", "Geometrie: Drehen", 0, 15, 0);
    integer ("orbCorners2", "Geometrie: Zweite Form", 0, 16, 0);
    integer ("orbRot2", "Geometrie: Drehen 2", 0, 15, 2);
    integer ("orbPrec", "Geometrie: Drehung pro Takt", 0, 15, 0);
    real ("orbGravity", "Geometrie: Schwerkraft", 0.0f, 1.0f, 0.6f);
    real ("orbEnergy", "Geometrie: Schwung", 0.0f, 1.0f, 0.5f);
    choice ("orbTones", "Geometrie: Töne", { "Grundton", "Grundton + Quinte", "Skala" }, 2);
    real ("orbLen", "Geometrie: Länge", 0.15f, 1.0f, 0.85f);
    choice ("orbBall", "Geometrie: Ball", { "Aus", String::fromUTF8 ("½ Takt"), "1 Takt" }, 0);
    boolean ("orbBallUp", "Geometrie: Ball steigt", false);
    boolean ("orbKickFree", "Geometrie: Kick frei", false);
    // 24.12.: XYZ-PAD – drei Achsen als MIDI-CC an den Synth (hinten angehängt; aus = Ausgabe exakt wie vorher)
    boolean ("xyzOn", "XYZ-Pad an", false);
    choice ("xyzMode", "XYZ-Pad: Bewegung", { "Hand", "Kreis", "Lissajous", "Planet", "Sterne", "Torus", "Blume", "Stern", "Spirale", "Aufnahme", "Pong", "Asteroids", "Snake", "Maze" }, 1);   // 26.12.: neue Formen hinten angehängt
    choice ("xyzRate", "XYZ-Pad: Tempo", { String::fromUTF8 ("¼ Takt"), String::fromUTF8 ("½ Takt"), "1 Takt", "2 Takte", "4 Takte", "8 Takte", "16 Takte" }, 3);
    real ("xyzX", "XYZ-Pad: X", 0.0f, 1.0f, 0.5f);
    real ("xyzY", "XYZ-Pad: Y", 0.0f, 1.0f, 0.5f);
    real ("xyzZ", "XYZ-Pad: Z", 0.0f, 1.0f, 0.5f);
    real ("xyzSize", "XYZ-Pad: Größe", 0.0f, 1.0f, 0.8f);
    real ("xyzShape", "XYZ-Pad: Form", 0.0f, 1.0f, 0.0f);
    real ("xyzZMove", "XYZ-Pad: Z-Tiefe", 0.0f, 1.0f, 0.5f);
    real ("xyzGlide", "XYZ-Pad: Glätten", 0.0f, 1.0f, 0.15f);
    integer ("xyzCcX", "XYZ-Pad: CC X (0 = aus)", 0, 127, 20);
    integer ("xyzCcY", "XYZ-Pad: CC Y (0 = aus)", 0, 127, 21);
    integer ("xyzCcZ", "XYZ-Pad: CC Z (0 = aus)", 0, 127, 22);
    // 26.12.: Akkordseite – was eine gehaltene Taste macht (hinten angehängt)
    // 26.12.: XYZ-PAD – Form im Raum, Überblenden zwischen zwei Formen, mehrere Ziele pro Achse (Stärke -1..1 = auch umgekehrt)
    real ("xyzTilt", "XYZ-Pad: Kippen", -1.0f, 1.0f, 0.0f);
    real ("xyzTurn", "XYZ-Pad: Drehen", -1.0f, 1.0f, 0.0f);
    choice ("xyzMode2", "XYZ-Pad: Zweite Form", { "Hand", "Kreis", "Lissajous", "Planet", "Sterne", "Torus", "Blume", "Stern", "Spirale", "Aufnahme", "Pong", "Asteroids", "Snake", "Maze" }, 6);
    real ("xyzMorph", "XYZ-Pad: Überblenden", 0.0f, 1.0f, 0.0f);
    choice ("xyzMorphRate", "XYZ-Pad: Überblenden im Takt", { "Fest", "2 Runden", "4 Runden", "8 Runden", "16 Runden" }, 0);
    for (const char* ax : { "X", "Y", "Z" })
    {
        const String a (ax);
        const String st = String::fromUTF8 ("XYZ-Pad: Stärke ") + a, cc = "XYZ-Pad: CC " + a;
        real (("xyzAmt" + a).toRawUTF8(), (st + " Ziel 1").toRawUTF8(), -1.0f, 1.0f, 1.0f);
        integer (("xyzCc" + a + "2").toRawUTF8(), (cc + " Ziel 2 (0 = aus)").toRawUTF8(), 0, 127, 0);
        real (("xyzAmt" + a + "2").toRawUTF8(), (st + " Ziel 2").toRawUTF8(), -1.0f, 1.0f, 1.0f);
        integer (("xyzCc" + a + "3").toRawUTF8(), (cc + " Ziel 3 (0 = aus)").toRawUTF8(), 0, 127, 0);
        real (("xyzAmt" + a + "3").toRawUTF8(), (st + " Ziel 3").toRawUTF8(), -1.0f, 1.0f, 1.0f);
    }
    // 26.12.: GENERATOR – Tonhöhen-Kurve, Ton-Würfel, Live-Memory
    boolean ("pcOn", "Tonhöhen-Kurve an", false);
    choice ("toneDice", "Ton-Würfel: Art", { "Skala", "Nur Oktaven", String::fromUTF8 ("Nur Halbtöne") }, 0);
    choice ("memBars", "Live-Memory: Länge", { "2 Takte", "4 Takte", "8 Takte", "16 Takte", "32 Takte" }, 2);
    choice ("progKeys", "Akkorde: Tasten", { "Folge spielt (wie angezeigt)", "Taste bestimmt die Lage (wie bisher)", "Jede Taste = ein Akkord" }, 0);
    return l;
}

// ============================================================================
FractalKeysProcessor::FractalKeysProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "FractalKeys", createLayout())
{
    // MELODIE: feste Speicher jetzt anlegen (im Audio-Thread wird nichts mehr angefordert)
    melProgBuf.reserve ((size_t) maxProg);
    progRtBuf.reserve ((size_t) maxProg);
    for (auto& row : outPitch) row.fill (-1);
    engToAudio.publish (engDetail);
    ccSent.fill (-1);
    (void) psy::melody::chordShapes();
    // Generator-Parameter für die schnelle Änderungs-Erkennung (kein String-Vergleich im Audio-Thread)
    for (auto* prm : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm))
        {
            const auto pid = rp->getParameterID();
            const bool slotParam = pid.length() >= 3 && pid[0] == 'g' && juce::CharacterFunctions::isDigit (pid[1]);
            if ((slotParam || pid == "gIntel" || pid == "gCrea" || pid == "gChaos" || pid == "gEvo" || pid == "gDens"
                 || pid == "gTension" || pid == "gSpace" || pid == "root" || pid == "scale") && ! pid.endsWith ("Ch"))
                genParamPtrs.push_back (apvts.getRawParameterValue (pid));
        }
    // LFO-Startwerte: eigene Form = kleine Treppe (wie ein Psy-Gate), Anzeigen auf 0
    for (int a = 0; a < psy::lfo::numLfos; ++a)
    {
        lfoCurves[(size_t) a] = psy::lfo::Curve::standard();
        curveCache[(size_t) a] = lfoCurves[(size_t) a];
        lfoValUi[(size_t) a] = 0.0f;
        lfoPhaseUi[(size_t) a] = 0.0f;
        lfoRawUi[(size_t) a] = 0.0f;
        auto ptr = [this, a] (const char* suf) { return apvts.getRawParameterValue ("lfo" + juce::String (a + 1) + suf); };
        auto& L = lfoPtr[(size_t) a];
        L.shape = ptr ("Shape"); L.sync = ptr ("Sync"); L.hzMode = ptr ("HzMode"); L.hz = ptr ("Hz"); L.smooth = ptr ("Smooth");
        L.rise = ptr ("Rise"); L.delay = ptr ("Delay"); L.phase = ptr ("Phase"); L.mode = ptr ("Retrig"); L.on = ptr ("On");
        L.uni = ptr ("Uni"); L.depth = ptr ("Depth"); L.offset = ptr ("Offset"); L.width = ptr ("Width"); L.fall = ptr ("Fall");
        L.rand = ptr ("Rand"); L.quant = ptr ("Quant");
    }
    for (int v = 0; v < 5; ++v)
    {
        auto ptr = [this, v] (const char* suf) { return apvts.getRawParameterValue ("v" + juce::String (v + 1) + suf); };
        auto& V = voicePtr[(size_t) v];
        V.on = ptr ("On"); V.type = ptr ("Type"); V.len = ptr ("Len"); V.prob = ptr ("Prob"); V.dens = ptr ("Dens"); V.chaos = ptr ("Chaos");
        V.iv = ptr ("Iv"); V.oct = ptr ("Oct"); V.solo = ptr ("Solo"); V.mute = ptr ("Mute"); V.lock = ptr ("Lock"); V.ch = ptr ("Ch");
        V.vel = ptr ("Vel"); V.rate = ptr ("Rate");
        jassert (V.on && V.type && V.len && V.prob && V.dens && V.chaos && V.iv && V.oct && V.solo && V.mute && V.lock && V.ch && V.vel && V.rate);
    }
    for (int i = 0; i < psy::kMaxArpSteps; ++i)
    {
        auto ptr = [this, i] (const char* suf) { return apvts.getRawParameterValue ("arpS" + juce::String (i) + suf); };
        auto& P = arpStepPtr[(size_t) i];
        P.a = ptr ("A"); P.r = ptr ("R"); P.c = ptr ("C"); P.o = ptr ("O"); P.e = ptr ("E"); P.l = ptr ("L"); P.v = ptr ("V");
    }
    for (int j = 0; j < psy::lfo::numSlots; ++j)
    {
        auto ptr = [this, j] (const char* suf) { return apvts.getRawParameterValue ("m" + juce::String (j + 1) + suf); };
        auto& M = slotPtr[(size_t) j];
        M.src = ptr ("Src"); M.tgt = ptr ("Tgt"); M.cc = ptr ("CC"); M.amt = ptr ("Amt"); M.byp = ptr ("Byp"); M.crv = ptr ("Crv");
        slotPol[(size_t) j] = ptr ("Pol");
        slotScl[(size_t) j] = ptr ("Scl");
        modOffset[(size_t) j] = 0.0f;
        modSmoothed[(size_t) j] = 0.0f;
    }
    for (auto& v : slotValUi) v = 0.0f;
    gRateAll = apvts.getRawParameterValue ("lfoRateAll");
    gSpread = apvts.getRawParameterValue ("lfoSpread");
    gModDepth = apvts.getRawParameterValue ("modDepthAll");
    gModSlew = apvts.getRawParameterValue ("modSlew");
    inEvents.reserve (512);
    outEvents.reserve (2048);   // 17.12.: wuchs sonst im Audio-Thread
    lastArpNotes.reserve (psy::NoteList::kCap);
    for (auto& r : gRun) r = true;
    for (auto& b : gPassBase) b = 0;
    lastLfoCC.fill (-1);
    for (auto& v : xyzUiCc) v = -1;   // 24.12.: XYZ-PAD – noch nichts gesendet
    pattern = isLead() ? makeLeadPattern() : generator.generate (currentGeneratorSettings(), currentKey().size());
    history.push (pattern);
    patternVersion++;
    apvts.addParameterListener ("chordLen", this);
    gsRestore();   // KOSMOS · GEOMETRIE: Grundzustand (Quinten ab dem Zentrum), damit „Taste halten“ sofort etwas spielt
}

FractalKeysProcessor::~FractalKeysProcessor() { apvts.removeParameterListener ("chordLen", this); }

void FractalKeysProcessor::parameterChanged (const juce::String& id, float newValue)
{
    if (id != "chordLen") return;
    if (auto* k = apvts.getParameter ("progLenK"))
    {
        const float v = psy::chordplus::stepToKnob (psy::chordplus::stepOfOldChoice ((int) std::lround (newValue)));
        if (std::abs (k->convertFrom0to1 (k->getValue()) - v) > 0.0005f) k->setValueNotifyingHost (k->convertTo0to1 (v));
    }
}

bool FractalKeysProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void FractalKeysProcessor::prepareToPlay (double sampleRate, int blockSize)
{
    sr = sampleRate;
    midiLog.add (0, 0.0, MidiLog::Start, (int) sampleRate, blockSize, 0);   // 17.12.: Log-Datei entsteht, sobald die DAW das Plugin aktiviert
    host.prepare (sampleRate, blockSize);
    preview.prepare (sampleRate);
    jam.prepare (sampleRate);
    pendingOns.reserve (256);
    pendingOffs.reserve (256);
    for (auto& c : ccSent) if (c >= 0) c = -2;   // Master MIDI-Lautstärke nach Neustart der Wiedergabe erneut senden
}

// Master Oktave für Exporte: wie am Live-Ausgang (writeOutput); −1 = außerhalb 0..127, wird nicht exportiert
void FractalKeysProcessor::setEngineSettings (const psy::engine::EngineSettings& s)
{
    engDetail = psy::engine::clamped (s);
    engToAudio.publish (engDetail);   // ein Schreiber (Nachrichten-Thread), ein Leser (Audio-Thread)
}

psy::engine::EngineSettings FractalKeysProcessor::effectiveEngineSettings() const
{
    auto s = engDetail;
    s.profile = param ("meProfile");
    s.strength = (int) std::lround (value ("meStrength") * 1000.0f);
    s.courage = (int) std::lround (value ("meCourage") * 1000.0f);
    s.seed = (uint32_t) std::max (1, param ("meSeed"));
    return psy::engine::clamped (s);
}

psy::engine::EngineSettings FractalKeysProcessor::effectiveEngineSettingsRt() const
{
    auto s = engRt;
    s.profile = param ("meProfile");
    s.strength = (int) std::lround (value ("meStrength") * 1000.0f);
    s.courage = (int) std::lround (value ("meCourage") * 1000.0f);
    s.seed = (uint32_t) std::max (1, param ("meSeed"));
    return psy::engine::clamped (s);
}

psy::engine::Result FractalKeysProcessor::melodyInterpretOffline (const psy::phrase::Phrase& src)
{
    const auto hc = harmonyForGui.read();   // GUI-Thread ist der einzige Leser
    psy::engine::MelodyInterpretEngine eng;
    eng.melSettings = melodySettings();
    eng.intel = flag ("meIntel");
    eng.keyRoot = currentKey().root;
    psy::engine::Request rq;
    rq.source = &src; rq.harmony = &hc; rq.settings = effectiveEngineSettings(); rq.seed = rq.settings.seed;
    return eng.process (rq);
}

// Phase B4: Phrase (Stimme 0) mit den aktuellen Einstellungen durch die Melodie-Engine -> Spuren „Original“ und „FractalKeys <Profil>“
bool FractalKeysProcessor::interpretPhraseToTracks (const psy::phrase::Phrase& src, std::vector<std::pair<juce::String, std::vector<NoteEvent>>>& tracks,
                                                    juce::String& how, int& changed)
{
    // HarmonyContext frisch aus der aktuellen Akkordfolge (wie im Audio-Thread, aber hier im GUI-Thread gebaut)
    psy::hctx::Context hc;
    {
        const auto prog = getProgression();
        std::array<int, maxProg> packed {};
        std::array<double, maxProg> lens {};
        const int n = std::min ((int) prog.size(), maxProg);
        for (int i = 0; i < n; ++i) packed[(size_t) i] = prog[(size_t) i].pack();
        const int m = n > 0 ? psy::chordplus::computeLens (prog, lenSettings(), 0, lens) : 0;
        const auto key = currentKey();
        const int kg = param ("relKickGrid");
        psy::hctx::build (hc, packed, n, lens, m, key, kg, psy::hctx::signatureOf (packed, n, lens, m, key.root, key.scale, kg));
    }
    psy::engine::MelodyInterpretEngine eng;
    eng.melSettings = melodySettings();
    eng.intel = flag ("meIntel");
    eng.keyRoot = currentKey().root;
    psy::engine::Request rq;
    rq.source = &src; rq.harmony = &hc; rq.settings = effectiveEngineSettings(); rq.seed = rq.settings.seed;
    const auto r = eng.process (rq);
    if (! r.ok) return false;
    std::vector<NoteEvent> orig, res;
    for (auto& n : src.notes) orig.push_back ({ (double) n.start / psy::phrase::kPPQ, (double) n.length / psy::phrase::kPPQ, n.pitch, n.velocity / 127.0f });
    changed = 0;
    for (auto& n : r.phrase.notes)
        if (n.voice == 1) res.push_back ({ (double) n.start / psy::phrase::kPPQ, (double) n.length / psy::phrase::kPPQ, n.pitch, n.velocity / 127.0f });
    for (size_t i = 0; i < r.decisions.size(); ++i) changed += r.decisions[i].chosen != r.decisions[i].input ? 1 : 0;
    static const char* prof[] = { "Bewahren", "Interpretieren", "Verwandeln" };
    how = flag ("meIntel") ? juce::String::fromUTF8 (prof[juce::jlimit (0, 2, param ("meProfile"))]) : juce::String::fromUTF8 ("Phase 1");
    tracks = { { juce::String::fromUTF8 ("Original"), orig } };
    if (! res.empty()) tracks.push_back ({ "FractalKeys " + how, res });
    return true;
}

juce::String FractalKeysProcessor::interpretMidiFile (const juce::File& in, juce::File* written)
{
    juce::MidiFile mf;
    {
        juce::FileInputStream is (in);
        if (! is.openedOk() || ! mf.readFrom (is)) return juce::String::fromUTF8 ("Konnte die MIDI-Datei nicht lesen.");
    }
    const int tf = mf.getTimeFormat();
    if (tf <= 0) return juce::String::fromUTF8 ("Diese MIDI-Datei nutzt SMPTE-Zeit – bitte als normale MIDI-Datei (Takte) speichern.");
    std::vector<psy::phrase::RawNote> raw;
    for (int t = 0; t < mf.getNumTracks(); ++t)
    {
        juce::MidiMessageSequence seq (*mf.getTrack (t));
        seq.updateMatchedPairs();
        for (int i = 0; i < seq.getNumEvents(); ++i)
        {
            const auto* e = seq.getEventPointer (i);
            if (! e->message.isNoteOn() || e->noteOffObject == nullptr) continue;
            const auto conv = [tf] (double ticks) { return (int64_t) std::llround (ticks * psy::phrase::kPPQ / (double) tf); };
            const int64_t st = conv (e->message.getTimeStamp());
            raw.push_back ({ st, conv (e->noteOffObject->message.getTimeStamp()) - st, e->message.getNoteNumber(), e->message.getVelocity() });
        }
    }
    const auto src = psy::phrase::skylineMelody (raw);
    if (src.notes.empty()) return juce::String::fromUTF8 ("Keine Noten in der MIDI-Datei gefunden.");
    std::vector<std::pair<juce::String, std::vector<NoteEvent>>> tracks;
    juce::String how; int changed = 0;
    if (! interpretPhraseToTracks (src, tracks, how, changed)) return juce::String::fromUTF8 ("Die Melodie-Engine konnte die Datei nicht verarbeiten.");
    const auto tmp = writeTracksFile (tracks, in.getFileNameWithoutExtension() + " FractalKeys", { param ("channel"), param ("channel") });
    juce::File target = in.getSiblingFile (in.getFileNameWithoutExtension() + " (FractalKeys " + how + ").mid");
    for (int k = 2; target.exists() && k < 100; ++k)
        target = in.getSiblingFile (in.getFileNameWithoutExtension() + " (FractalKeys " + how + " " + juce::String (k) + ").mid");
    if (! tmp.existsAsFile() || ! tmp.copyFileTo (target)) return juce::String::fromUTF8 ("Konnte das Ergebnis nicht neben der Datei speichern.");
    if (written != nullptr) *written = target;
    return juce::String::fromUTF8 ("Fertig: ") + juce::String ((int) src.notes.size()) + juce::String::fromUTF8 (" Töne, ")
           + juce::String (changed) + juce::String::fromUTF8 (" verändert (") + how + juce::String::fromUTF8 (") → ") + target.getFileName();
}

juce::String FractalKeysProcessor::interpretVoiceToFile (const juce::File& target)
{
    std::vector<psy::voice::Note> notes;
    {
        const juce::ScopedLock sl (voiceLock);
        notes = voiceResult.notes;
    }
    if (notes.empty()) return juce::String::fromUTF8 ("Noch keine erkannte Stimme – zuerst eine WAV laden.");
    const auto src = psy::phrase::fromVoiceNotes (notes, juce::jlimit (20.0, 400.0, lastBpm.load()));
    std::vector<std::pair<juce::String, std::vector<NoteEvent>>> tracks;
    juce::String how; int changed = 0;
    if (! interpretPhraseToTracks (src, tracks, how, changed)) return juce::String::fromUTF8 ("Die Melodie-Engine konnte die Stimme nicht verarbeiten.");
    const auto tmp = writeTracksFile (tracks, "Stimme FractalKeys", { param ("channel"), param ("channel") });
    if (! tmp.existsAsFile() || ! tmp.copyFileTo (target)) return juce::String::fromUTF8 ("Konnte die Datei nicht speichern.");
    return juce::String::fromUTF8 ("Stimme interpretiert: ") + juce::String ((int) src.notes.size()) + juce::String::fromUTF8 (" Töne, ")
           + juce::String (changed) + juce::String::fromUTF8 (" verändert (") + how + juce::String::fromUTF8 (") → ") + target.getFileName();
}

int FractalKeysProcessor::masterNote (int note) const
{
    const int o = note + 12 * param ("octShift");
    return (o < 0 || o > 127) ? -1 : o;
}

// Master Velocity für Exporte: gleiche Rundung wie live (erst auf 7 Bit, dann skalieren)
juce::uint8 FractalKeysProcessor::masterVelocity (float vel) const
{
    const auto v8 = fixedVel100() ? (juce::uint8) 100 : juce::MidiMessage::floatValueToMidiByte (vel);   // fest 100 (Standard)
    const float k = value ("masterVel");
    return k >= 1.0f ? v8 : (juce::uint8) juce::jlimit (1, 127, (int) std::lround ((float) v8 * k));
}

// Werte lesen – mit LFO-Modulation, wenn ein LFO auf diesen Regler gezogen wurde
float FractalKeysProcessor::modulated (const char* id) const { return modulatedRaw (apvts.getRawParameterValue (id)); }

float FractalKeysProcessor::modulatedRaw (std::atomic<float>* raw) const
{
    float v = raw->load();
    if (! anyParamMod.load (std::memory_order_relaxed)) return v;
    for (size_t j = 0; j < modRaw.size(); ++j)
    {
        if (modRaw[j].load (std::memory_order_relaxed) != raw) continue;
        const float off = modSmoothed[j].load (std::memory_order_relaxed);
        if (off == 0.0f) continue;
        if (auto* prm = modParam[j].load (std::memory_order_relaxed))
        {
            const auto& rg = prm->getNormalisableRange();
            v = rg.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, rg.convertTo0to1 (v) + off));
        }
    }
    return v;
}
int   FractalKeysProcessor::param (const char* id) const { return (int) std::lround (modulated (id)); }
bool  FractalKeysProcessor::flag (const char* id) const  { return modulated (id) > 0.5f; }
float FractalKeysProcessor::value (const char* id) const { return modulated (id); }

// LFO per Maus auf einen Regler gezogen: freien Matrix-Platz belegen
static void setParamValue (juce::AudioProcessorValueTreeState& apvts, const juce::String& id, float v)
{
    if (auto* prm = apvts.getParameter (id)) { prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 (v)); prm->endChangeGesture(); }
}

int FractalKeysProcessor::lfoOfParam (const juce::String& id)
{
    if (id.length() > 3 && id.startsWith ("lfo") && juce::CharacterFunctions::isDigit (id[3])) return id[3] - '1';
    return -1;
}

bool FractalKeysProcessor::wouldFeedback (int lfo, const juce::String& paramId, int ignoreSlot) const
{
    const int b = lfoOfParam (paramId);
    if (b < 0) return false;
    std::array<std::array<bool, psy::lfo::numLfos>, psy::lfo::numLfos> edges {};
    for (int j = 0; j < psy::lfo::numSlots; ++j)
    {
        if (j == ignoreSlot) continue;
        const int src = (int) std::lround (slotPtr[(size_t) j].src->load()) - 1;
        if (src < 0 || (int) std::lround (slotPtr[(size_t) j].tgt->load()) != 6) continue;
        const int t = lfoOfParam (slotParamId (j));
        if (t >= 0 && t < psy::lfo::numLfos) edges[(size_t) src][(size_t) t] = true;
    }
    return psy::lfo::wouldCycle (edges, lfo, b);
}

juce::String FractalKeysProcessor::slotParamId (int j) const
{
    return apvts.state.getProperty ("m" + juce::String (j + 1) + "Param").toString();
}

int FractalKeysProcessor::assignLfoToParam (int lfo, const juce::String& paramId)
{
    auto* target = dynamic_cast<juce::RangedAudioParameter*> (apvts.getParameter (paramId));
    if (target == nullptr || (paramId.length() > 1 && paramId[0] == 'm' && juce::CharacterFunctions::isDigit (paramId[1]))) return -1;
    for (int j = 0; j < psy::lfo::numSlots; ++j)   // gleiche Verbindung gibt es schon?
        if ((int) std::lround (slotPtr[(size_t) j].src->load()) == lfo + 1 && (int) std::lround (slotPtr[(size_t) j].tgt->load()) == 6 && slotParamId (j) == paramId)
            return j;
    if (wouldFeedback (lfo, paramId, -1)) return -2;
    int slot = -1;
    for (int j = 0; j < psy::lfo::numSlots && slot < 0; ++j)
        if ((int) std::lround (slotPtr[(size_t) j].src->load()) == 0) slot = j;
    if (slot < 0) return -1;
    const juce::String pre = "m" + juce::String (slot + 1);
    apvts.state.setProperty (pre + "Param", paramId, nullptr);
    refreshParamMods();
    setParamValue (apvts, pre + "Tgt", 6.0f);
    setParamValue (apvts, pre + "Amt", 0.35f);
    setParamValue (apvts, pre + "Byp", 0.0f);
    setParamValue (apvts, pre + "Crv", 0.0f);
    setParamValue (apvts, pre + "Src", (float) (lfo + 1));
    return slot;
}

void FractalKeysProcessor::removeSlot (int j)
{
    if (j < 0 || j >= psy::lfo::numSlots) return;
    const juce::String pre = "m" + juce::String (j + 1);
    setParamValue (apvts, pre + "Src", 0.0f);
    setParamValue (apvts, pre + "Byp", 0.0f);
    setParamValue (apvts, pre + "Scl", 0.0f);   // Phase 13
    apvts.state.removeProperty (pre + "Param", nullptr);
    refreshParamMods();
}

void FractalKeysProcessor::setSlotBypass (int j, bool b) { setParamValue (apvts, "m" + juce::String (j + 1) + "Byp", b ? 1.0f : 0.0f); }
void FractalKeysProcessor::setSlotAmount (int j, float a) { setParamValue (apvts, "m" + juce::String (j + 1) + "Amt", juce::jlimit (-1.0f, 1.0f, a)); }

// Polarität einer Zuweisung: „Wie LFO“ folgt dem Unipolar-Schalter des LFO
bool FractalKeysProcessor::slotIsBipolar (int j) const
{
    if (j < 0 || j >= psy::lfo::numSlots) return true;
    const int pol = (int) std::lround (apvts.getRawParameterValue ("m" + juce::String (j + 1) + "Pol")->load());
    if (pol == 1) return true;
    if (pol == 2) return false;
    const int src = (int) std::lround (slotPtr[(size_t) j].src->load()) - 1;
    if (src < 0 || src >= psy::lfo::numLfos) return true;
    return lfoPtr[(size_t) src].uni->load() < 0.5f;
}

void FractalKeysProcessor::setSlotPolarity (int j, int pol) { setParamValue (apvts, "m" + juce::String (j + 1) + "Pol", (float) juce::jlimit (0, 2, pol)); }

// Shift + Alt (Mac: Shift + Option) am Regler: alle Zuweisungen dieses Reglers zwischen bipolar und unipolar umschalten
juce::String FractalKeysProcessor::toggleParamPolarity (const juce::String& paramId)
{
    ModInfo mi[psy::lfo::numSlots];
    const int n = paramMods (paramId, mi, psy::lfo::numSlots);
    if (n == 0) return U8 ("Keine Modulation auf diesem Regler – zuerst einen LFO daraufziehen.");
    const bool toUni = mi[0].bipolar;
    for (int k = 0; k < n; ++k) setSlotPolarity (mi[k].slot, toUni ? 2 : 1);
    return toUni ? U8 ("Modulation UNIPOLAR: 0 … +100 % (nur in eine Richtung).")
                 : U8 ("Modulation BIPOLAR: −100 … +100 % (um den Reglerwert herum).");
}

bool FractalKeysProcessor::setSlotSource (int j, int lfo)
{
    if (lfo >= 0 && (int) std::lround (slotPtr[(size_t) j].tgt->load()) == 6 && wouldFeedback (lfo, slotParamId (j), j)) return false;
    setParamValue (apvts, "m" + juce::String (j + 1) + "Src", (float) (lfo + 1));
    return true;
}

bool FractalKeysProcessor::setSlotParam (int j, const juce::String& paramId)
{
    const int src = (int) std::lround (slotPtr[(size_t) j].src->load()) - 1;
    if (src >= 0 && wouldFeedback (src, paramId, j)) return false;
    apvts.state.setProperty ("m" + juce::String (j + 1) + "Param", paramId, nullptr);
    refreshParamMods();
    setParamValue (apvts, "m" + juce::String (j + 1) + "Tgt", 6.0f);
    return true;
}

int FractalKeysProcessor::paramMods (const juce::String& paramId, ModInfo* out, int maxOut) const
{
    auto* raw = apvts.getRawParameterValue (paramId);
    if (raw == nullptr) return 0;
    int n = 0;
    for (int j = 0; j < psy::lfo::numSlots && n < maxOut; ++j)
    {
        if (modRaw[(size_t) j].load() != raw) continue;
        const auto& M = slotPtr[(size_t) j];
        const int src = (int) std::lround (M.src->load());
        if (src < 1 || std::lround (M.tgt->load()) != 6) continue;
        out[n].slot = j;
        out[n].lfo = src - 1;
        out[n].amt = M.amt->load();
        out[n].now = modSmoothed[(size_t) j].load();
        out[n].pol = (int) std::lround (apvts.getRawParameterValue ("m" + juce::String (j + 1) + "Pol")->load());
        out[n].bipolar = slotIsBipolar (j);
        out[n].bypass = M.byp->load() > 0.5f;
        ++n;
    }
    return n;
}

void FractalKeysProcessor::refreshParamMods()
{
    bool any = false;
    for (int j = 0; j < psy::lfo::numSlots; ++j)
    {
        const auto id = apvts.state.getProperty ("m" + juce::String (j + 1) + "Param").toString();
        auto* prm = id.isEmpty() ? nullptr : dynamic_cast<juce::RangedAudioParameter*> (apvts.getParameter (id));
        modParam[(size_t) j] = prm;
        modRaw[(size_t) j] = prm != nullptr ? apvts.getRawParameterValue (id) : nullptr;
        any = any || prm != nullptr;
    }
    anyParamMod = any;
}

// ---- LFO: Kurven, Namen, Kopieren, Presets ----
psy::lfo::Curve FractalKeysProcessor::getLfoCurve (int i) const
{
    const juce::SpinLock::ScopedLockType sl (curveLock);
    return lfoCurves[(size_t) juce::jlimit (0, psy::lfo::numLfos - 1, i)];
}

void FractalKeysProcessor::setLfoCurve (int i, const psy::lfo::Curve& c)
{
    if (i < 0 || i >= psy::lfo::numLfos) return;
    {
        const juce::SpinLock::ScopedLockType sl (curveLock);
        lfoCurves[(size_t) i] = c;
        curvesDirty = true;
    }
    apvts.state.setProperty ("lfoCurve" + juce::String (i + 1), juce::String (c.toString()), nullptr);
}

juce::String FractalKeysProcessor::lfoName (int i) const
{
    const auto n = apvts.state.getProperty ("lfoName" + juce::String (i + 1)).toString();
    return n.isNotEmpty() ? n : "LFO " + juce::String (i + 1);
}

void FractalKeysProcessor::setLfoName (int i, const juce::String& n)
{
    apvts.state.setProperty ("lfoName" + juce::String (i + 1), n.trim().substring (0, 24), nullptr);
}

const juce::StringArray& FractalKeysProcessor::lfoParamSuffixes()
{
    static const juce::StringArray s { "Shape", "Sync", "HzMode", "Hz", "Smooth", "Rise", "Delay", "Phase", "Retrig", "On", "Uni",
                                       "Depth", "Offset", "Width", "Fall", "Rand", "Quant" };
    return s;
}

juce::ValueTree FractalKeysProcessor::lfoToTree (int i) const
{
    juce::ValueTree t ("FractalKeysLFO");
    for (auto& suf : lfoParamSuffixes())
        t.setProperty (suf, apvts.getRawParameterValue ("lfo" + juce::String (i + 1) + suf)->load(), nullptr);
    t.setProperty ("curve", juce::String (getLfoCurve (i).toString()), nullptr);
    t.setProperty ("name", lfoName (i), nullptr);
    return t;
}

void FractalKeysProcessor::lfoFromTree (int i, const juce::ValueTree& t, bool withName)
{
    if (! t.hasType ("FractalKeysLFO")) return;
    for (auto& suf : lfoParamSuffixes())
        if (t.hasProperty (suf)) setParamValue (apvts, "lfo" + juce::String (i + 1) + suf, (float) t.getProperty (suf));
    if (t.hasProperty ("curve")) setLfoCurve (i, psy::lfo::Curve::fromString (t.getProperty ("curve").toString().toStdString()));
    if (withName && t.hasProperty ("name")) setLfoName (i, t.getProperty ("name").toString());
}

void FractalKeysProcessor::resetLfo (int i)
{
    for (auto& suf : lfoParamSuffixes())
        if (auto* prm = apvts.getParameter ("lfo" + juce::String (i + 1) + suf))
        { prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->getDefaultValue()); prm->endChangeGesture(); }
    setLfoCurve (i, psy::lfo::Curve::standard());
    apvts.state.removeProperty ("lfoName" + juce::String (i + 1), nullptr);
}

void FractalKeysProcessor::resetAllToDefaults()
{
    for (auto* p : getParameters())
        if (auto* prm = dynamic_cast<juce::RangedAudioParameter*> (p))
        { prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->getDefaultValue()); prm->endChangeGesture(); }
    for (int j = 0; j < psy::lfo::numSlots; ++j) apvts.state.removeProperty ("m" + juce::String (j + 1) + "Param", nullptr);
    for (int i = 0; i < psy::lfo::numLfos; ++i) { setLfoCurve (i, psy::lfo::Curve::standard()); apvts.state.removeProperty ("lfoName" + juce::String (i + 1), nullptr); }
    refreshParamMods();
}

juce::String FractalKeysProcessor::modParamName (int slot) const
{
    if (auto* prm = modParam[(size_t) juce::jlimit (0, psy::lfo::numSlots - 1, slot)].load()) return prm->getName (40);
    return juce::String::fromUTF8 ("(LFO auf einen Regler ziehen)");
}


Key FractalKeysProcessor::currentKey() const
{
    Key k;
    const int fr = followRoot.load (std::memory_order_relaxed);   // 17.12.: Clip-Note gibt den Grundton vor (bis der Regler nachgezogen ist)
    k.root = fr >= 0 ? fr : param ("root");
    k.scale = param ("scale");
    return k;
}

GeneratorSettings FractalKeysProcessor::currentGeneratorSettings() const
{
    GeneratorSettings g;
    static const int lengths[] = { 8, 16, 32, 64 };
    static const int phrases[] = { 8, 16, 32 };
    g.length       = lengths[juce::jlimit (0, 3, param ("genLength"))];
    switch ((Category) param ("cat"))
    {
        case Category::Bassline:   g.rhythm = RhythmMode::RollingBass; break;
        case Category::FastMelody: g.rhythm = RhythmMode::FastMelody; break;
        case Category::Lead:
        default:                   g.rhythm = param ("genRhythm") == 1 ? RhythmMode::RandomSteps : RhythmMode::Cells; break;
    }
    g.motifLen     = param ("genMotif");
    g.contour      = param ("genContour");
    g.complexity   = param ("genComplex") + 1;
    g.phraseSteps  = phrases[juce::jlimit (0, 2, param ("genPhrase"))];
    g.phraseEnding = flag ("genEnding");
    g.staccato     = value ("genStaccato");
    g.density      = value ("genDensity");
    g.tone         = (ToneMode) param ("genTone");
    g.rangeOctaves = param ("genRange");
    g.lowestOctave = param ("genLowOct");
    g.jumpiness    = value ("genJump");
    g.tonicPull    = value ("genAnchor");
    g.velRandom    = value ("genVelRand");
    g.accent       = value ("genAccent");
    g.gateRandom   = value ("genGateRand");
    g.legato       = 0.0f;   // Glide kommt separat über withGlide() (Glide-Anteil)
    g.structure    = (Structure) param ("genStructure");
    g.rollStyle    = param ("genRoll");
    g.tension      = value ("genTension");
    g.evolve       = flag ("genEvolve");
    g.fillType     = param ("genFill");
    g.fillBeats    = param ("genFillLen");
    g.fillWhere    = param ("genFillWhere");
    return g;
}

double FractalKeysProcessor::stepLengthBeats (const juce::String& rateParamId) const
{
    return rateToBeats (param (rateParamId.toRawUTF8()));
}

int FractalKeysProcessor::baseOctave() const
{
    // Bassline startet in Oktave 0 (z. B. G0 ~ 49 Hz), Leads in Oktave 3 (C3 = MIDI 60),
    // schnelle Melodien eine Oktave höher (4).
    int base = 3;
    switch ((Category) param ("cat"))
    {
        case Category::Bassline:   base = 0; break;
        case Category::FastMelody: base = 4; break;
        default:                   base = 3; break;
    }
    return base;   // Master Oktave wird zentral am Ausgang verschoben (masterNote), nicht mehr pro Modul
}

int FractalKeysProcessor::exportBaseDegree() const
{
    // Cubase/Ableton-Zählung: C3 = MIDI 60 -> Oktave o beginnt bei MIDI 12 * (o + 2)
    // Pattern-Bassline: Anzeige, Vorhören und MIDI-Clip in Oktave 1 (C1), keine automatische Verschiebung
    const int oct = isBass() ? 1 : baseOctave();   // ohne Master Oktave (zentral am Ausgang)
    return (oct + 2) * currentKey().size();
}

// ============================================================================
//  Pattern-Verwaltung (GUI-Thread)
// ============================================================================
bool FractalKeysProcessor::rootFollowActive (int mode) const
{
    // nur die Clip-Wiedergabe (DAW läuft) im reinen Pattern-Weg; live ohne DAW bleibt „Taste transponiert tonleitereigen“
    return mode == 2 && wasHostPlaying && flag ("rootFollow") && activeModule() == ModGenerator && ! generatorsActive()
           && ! dialogActive() && ! voicesActive() && ! melodyActive() && ! gsActive();
}

// Nachrichten-Thread: Grundton-Regler auf die Clip-Note nachziehen (sichtbar, wird mit dem Projekt gespeichert)
void FractalKeysProcessor::syncFollowRoot()
{
    int fr = followRoot.load (std::memory_order_relaxed);
    if (fr < 0) return;
    if (auto* prm = apvts.getParameter ("root"))
        if (param ("root") != fr) prm->setValueNotifyingHost (prm->convertTo0to1 ((float) fr));
    if (param ("root") == fr) followRoot.compare_exchange_strong (fr, -1);
}

psy::orbit::Settings FractalKeysProcessor::orbitSettings() const
{
    psy::orbit::Settings o;
    static const int bars[] = { 1, 2, 4 };
    o.bars = bars[juce::jlimit (0, 2, param ("orbBars"))];
    o.corners = param ("orbCorners");
    o.rotate = param ("orbRot");
    o.corners2 = param ("orbCorners2");
    o.rotate2 = param ("orbRot2");
    o.precess = param ("orbPrec");
    o.gravity = value ("orbGravity");
    o.energy = value ("orbEnergy");
    o.tones = param ("orbTones");
    o.length = value ("orbLen");
    o.ball = param ("orbBall");
    o.ballUp = flag ("orbBallUp");
    o.kickFree = flag ("orbKickFree");
    o.seed = (uint32_t) (int) apvts.state.getProperty ("orbSeed", 1);
    return o;
}

// GEOMETRIE -> Pattern (Pianoroll, Ausgabe, Clip). Gesperrte Noten bleiben. newSeed = neue Tonhöhen (Rhythmus bleibt).
void FractalKeysProcessor::applyOrbit (bool newSeed, bool addToHistory)
{
    if (newSeed) apvts.state.setProperty ("orbSeed", 1 + juce::Random::getSystemRandom().nextInt (1 << 30), nullptr);
    const auto before = getPattern();
    auto p = psy::orbit::build (orbitSettings(), currentKey().size());
    p.glideOverlap = before.glideOverlap;
    psy::keepLockedNotes (before, p);
    patternFromImport = true;   // Regler des Lead-Generators würfeln dieses Pattern nicht neu
    setPattern (p, addToHistory);
}

// 24.12.: XYZ-PAD – eine Bewegung auf drei Achsen, gesendet als MIDI-CC (z. B. an Serum per MIDI-Learn).
// Die Position hängt nur von der Song-Position ab (core/XyzPad.h): gleich im Loop, gleich beim Export.
psy::xyz::Settings FractalKeysProcessor::xyzSettings() const
{
    psy::xyz::Settings s;
    s.mode = param ("xyzMode");
    s.x = value ("xyzX"); s.y = value ("xyzY"); s.z = value ("xyzZ");
    s.size = value ("xyzSize");
    s.shape = value ("xyzShape");
    s.zMove = value ("xyzZMove");
    s.beats = psy::xyz::beatsForRate (param ("xyzRate"));
    s.tilt = value ("xyzTilt"); s.turn = value ("xyzTurn");
    s.mode2 = param ("xyzMode2");
    s.morph = value ("xyzMorph");
    static const int rounds[] = { 0, 2, 4, 8, 16 };
    s.morphRounds = rounds[juce::jlimit (0, 4, param ("xyzMorphRate"))];
    return s;
}

// 26.12.: Aufnahme der eigenen Mausbewegung (GUI-Thread schreibt, Audio-Thread übernimmt per TryLock; feste Größe)
psy::xyz::Recording FractalKeysProcessor::xyzRecording() const
{
    const juce::SpinLock::ScopedLockType sl (xyzLock);
    return xyzRecShared;
}
void FractalKeysProcessor::setXyzRecording (const psy::xyz::Recording& r)
{
    {
        const juce::SpinLock::ScopedLockType sl (xyzLock);
        xyzRecShared = r;
        xyzRecShared.finish();
    }
    xyzRecDirty = true;
    ++xyzRecVersion;
    std::vector<int> v ((size_t) (3 * psy::xyz::maxRec));
    const int n = psy::xyz::recToInts (r, v.data(), (int) v.size());
    juce::StringArray parts;
    for (int i = 0; i < n; ++i) parts.add (juce::String (v[(size_t) i]));
    apvts.state.setProperty ("xyzRec", parts.joinIntoString (" "), nullptr);
}
void FractalKeysProcessor::loadXyzRecFromState()
{
    juce::StringArray parts;
    parts.addTokens (apvts.state.getProperty ("xyzRec").toString(), " ", "");
    parts.removeEmptyStrings();
    std::vector<int> v;
    for (auto& t : parts) { if ((int) v.size() >= 3 * psy::xyz::maxRec) break; v.push_back (t.getIntValue()); }
    const auto r = psy::xyz::recFromInts (v.data(), (int) v.size());
    {
        const juce::SpinLock::ScopedLockType sl (xyzLock);
        xyzRecShared = r;
    }
    xyzRecDirty = true;
    ++xyzRecVersion;
}

psy::xyz::Route FractalKeysProcessor::xyzRoute() const
{
    const juce::SpinLock::ScopedLockType sl (xyzLock);
    return xyzRouteShared;
}

void FractalKeysProcessor::setXyzRoute (const psy::xyz::Route& r)
{
    {
        const juce::SpinLock::ScopedLockType sl (xyzLock);
        xyzRouteShared = r;
        xyzRouteShared.n = juce::jlimit (0, psy::xyz::maxRoute, r.n);
    }
    xyzRouteDirty = true;
    int v[2 * psy::xyz::maxRoute];
    const int n = psy::xyz::routeToInts (r, v, 2 * psy::xyz::maxRoute);
    juce::StringArray parts;
    for (int i = 0; i < n; ++i) parts.add (juce::String (v[i]));
    apvts.state.setProperty ("xyzRoute", parts.joinIntoString (" "), nullptr);
}

void FractalKeysProcessor::loadXyzRouteFromState()
{
    juce::StringArray parts;
    parts.addTokens (apvts.state.getProperty ("xyzRoute").toString(), " ", "");
    parts.removeEmptyStrings();
    int v[2 * psy::xyz::maxRoute];
    int n = 0;
    for (auto& t : parts) { if (n >= 2 * psy::xyz::maxRoute) break; v[n++] = t.getIntValue(); }
    const auto r = psy::xyz::routeFromInts (v, n);
    {
        const juce::SpinLock::ScopedLockType sl (xyzLock);
        xyzRouteShared = r;
    }
    xyzRouteDirty = true;
}

void FractalKeysProcessor::runXyz (double blockBeat, int numSamples, double spb, int channel)
{
    const int learn = xyzLearnAxis.load();
    if (learn >= 0 && learn < 3)
    {
        // MIDI-Learn-Hilfe: nur EINE Achse sendet und wandert langsam hin und her – der Synth lernt genau diesen CC
        static const char* ids[3] = { "xyzCcX", "xyzCcY", "xyzCcZ" };
        const int num = param (ids[learn]);
        xyzLearnPos += (double) numSamples / std::max (1.0, getSampleRate());
        const float tri = 1.0f - std::abs (2.0f * (float) psy::xyz::frac (xyzLearnPos * 0.7) - 1.0f);
        const int v = psy::xyz::toCc (tri);
        if (num > 0 && (v != xyzLastVal[(size_t) learn] || xyzLastNum[(size_t) learn] != num))
        {
            outEvents.push_back ({ 0, 2, juce::MidiMessage::controllerEvent (channel, num, v) });
            xyzLastVal[(size_t) learn] = v; xyzLastNum[(size_t) learn] = num;
        }
        for (int i = 0; i < 9; ++i) xyzUiCc[(size_t) i] = (i == learn && num > 0) ? v : -1;
        (learn == 0 ? xyzUiX : learn == 1 ? xyzUiY : xyzUiZ) = tri;
        xyzWasOn = false;   // danach alle drei Werte frisch senden
        return;
    }
    xyzLearnPos = 0.0;
    if (! flag ("xyzOn")) { xyzWasOn = false; return; }   // aus = es wird nichts gesendet (Ausgabe wie vorher)
    if (xyzRouteDirty.exchange (false))
    {
        const juce::SpinLock::ScopedTryLockType tl (xyzLock);
        if (tl.isLocked()) xyzCurve.build (xyzRouteShared);   // feste Größe, kein Speicher wird angefordert
        else xyzRouteDirty = true;
    }
    if (xyzRecDirty.exchange (false))
    {
        const juce::SpinLock::ScopedTryLockType tl (xyzLock);
        if (tl.isLocked()) xyzRec = xyzRecShared;              // feste Größe (256 Punkte), kein Speicher wird angefordert
        else xyzRecDirty = true;
    }
    if (! xyzWasOn) { xyzSmoothInit = false; xyzLastVal.fill (-1); xyzWasOn = true; }
    const auto s = xyzSettings();
    // 26.12.: je Achse bis zu drei Ziele (CC-Nummer + Stärke -1..1). Ziel 1 = die bisherigen Parameter, Stärke 100 % = wie vorher.
    static const char* ccIds[9] = { "xyzCcX", "xyzCcY", "xyzCcZ", "xyzCcX2", "xyzCcY2", "xyzCcZ2", "xyzCcX3", "xyzCcY3", "xyzCcZ3" };
    static const char* amtIds[9] = { "xyzAmtX", "xyzAmtY", "xyzAmtZ", "xyzAmtX2", "xyzAmtY2", "xyzAmtZ2", "xyzAmtX3", "xyzAmtY3", "xyzAmtZ3" };
    int nums[9]; float amts[9];
    for (int i = 0; i < 9; ++i) { nums[i] = param (ccIds[i]); amts[i] = value (amtIds[i]); }
    for (int i = 0; i < 9; ++i)
        if (nums[i] != xyzLastNum[(size_t) i]) { xyzLastNum[(size_t) i] = nums[i]; xyzLastVal[(size_t) i] = -1; }   // neue CC-Nummer: Wert sofort neu senden
    const float glide = value ("xyzGlide");
    const double sr = std::max (1.0, getSampleRate());
    const double safeSpb = std::max (1.0, spb);
    constexpr int stepLen = 128;   // CC-Auflösung: alle 128 Samples (ca. 3 ms) – auch bei großem Puffer flüssig
    psy::xyz::P3 p;
    for (int off = 0; off < std::max (1, numSamples); off += stepLen)
    {
        p = psy::xyz::position (s, xyzCurve, blockBeat + (double) off / safeSpb, &xyzRec);
        if (s.mode >= psy::xyz::Pong && xyzGameLive.load (std::memory_order_relaxed))   // 26.12.: selbst gespieltes Arcade-Spiel
            p = { xyzGameX.load (std::memory_order_relaxed), xyzGameY.load (std::memory_order_relaxed), xyzGameZ.load (std::memory_order_relaxed) };
        const float tgt[3] = { p.x, p.y, p.z };
        const double dt = (double) std::min (stepLen, std::max (1, numSamples) - off) / sr;
        const float a = glide > 0.001f ? (float) std::exp (-dt / (0.004 + 0.6 * (double) glide * (double) glide)) : 0.0f;
        for (int i = 0; i < 3; ++i)
        {
            auto& sm = xyzSmooth[(size_t) i];
            sm = xyzSmoothInit ? sm * a + tgt[i] * (1.0f - a) : tgt[i];
            for (int t = 0; t < 3; ++t)
            {
                const int k = t * 3 + i;
                if (nums[k] <= 0) continue;
                const int v = psy::xyz::toCc (amts[k] >= 0.9995f ? sm : psy::xyz::targetValue (sm, amts[k]));
                if (v != xyzLastVal[(size_t) k])
                {
                    outEvents.push_back ({ off, 2, juce::MidiMessage::controllerEvent (channel, nums[k], v) });
                    xyzLastVal[(size_t) k] = v;
                }
            }
        }
        xyzSmoothInit = true;
    }
    xyzUiX = xyzSmooth[0]; xyzUiY = xyzSmooth[1]; xyzUiZ = xyzSmooth[2];
    xyzUiPhase = (float) psy::xyz::frac (blockBeat / std::max (0.25, s.beats));
    xyzUiBeat = blockBeat;
    for (int i = 0; i < 9; ++i) xyzUiCc[(size_t) i] = nums[i] > 0 ? xyzLastVal[(size_t) i] : -1;
}

// 18.12.: KREIS im LEAD – nur der Rhythmus kommt aus der Geometrie (Form 1 + Form 2 auf dem Takt-Kreis).
psy::circle::Settings FractalKeysProcessor::circleSettings() const
{
    psy::circle::Settings c;
    c.corners = param ("orbCorners");
    c.rotate = param ("orbRot");
    c.corners2 = param ("orbCorners2");
    c.rotate2 = param ("orbRot2");
    return c;
}

// Kreis -> Pattern. Töne, Staccato, Velocity und Kick-Regel wie im LEAD; gesperrte Noten bleiben.
juce::String FractalKeysProcessor::applyCircle (bool addToHistory)
{
    if (! isLead()) return U8 ("Der Kreis gehört zum LEAD.");
    const auto p = psy::circle::build (circleSettings(), currentLeadSettings(), currentKey().size(), leadPitchSeed);
    const auto q = withLocks (withGlide (p));
    leadOverride.clear();
    patternFromImport = true;   // Regler des Lead-Generators würfeln den Kreis-Rhythmus nicht weg – WÜRFELN erzeugt Neues
    setPattern (q, addToHistory);
    return U8 ("Kreis-Rhythmus ist jetzt das Pattern.");
}

// Ball-Fill: der letzte halbe Takt des Patterns wird zum fallenden Ball (immer schneller, bis zum Roll).
juce::String FractalKeysProcessor::leadBallFill()
{
    if (! isLead()) return U8 ("Der Ball-Fill gehört zum LEAD.");
    auto p = getPattern();
    if (p.length() < 4) return U8 ("Das Pattern ist für einen Ball-Fill zu kurz.");
    const auto ls = currentLeadSettings();
    const int n = currentKey().size();
    const int tones = flag ("genFlat") ? 0 : ls.tone == ToneMode::Melody ? 2 : ls.tone == ToneMode::RootFifthOctave ? 1 : 0;
    const int span = p.length() >= 16 ? 8 : p.length() / 2;
    const int notes = psy::circle::ballFill (p, span, tones, n, ls.lowestOctave * n);
    patternFromImport = true;   // wie eine Handbearbeitung: Regler würfeln den Fill nicht weg
    setPattern (p, true);
    return U8 ("Ball-Fill über die letzten ") + juce::String (span) + U8 (" Steps: ") + juce::String (notes) + U8 (" Aufpralle, am Ende ein Roll. ↶ = zurück.");
}

bool FractalKeysProcessor::homeBassActive (int mode) const
{
    // nur der reine Pattern-Weg (Generator, Kategorie Bassline); andere Module behandeln die Taste selbst
    return mode >= 2 && isBass() && flag ("bassHome") && ! generatorsActive() && ! dialogActive() && ! voicesActive()
           && ! (kosmosActive() && ! arpEngaged() && ! progressionActive());
}

void FractalKeysProcessor::beginNoteEdit()
{
    // vor der ersten Änderung: aktueller Stand muss im Verlauf stehen (sonst springt Rückgängig zu weit)
    const auto cur = getPattern();
    const auto* top = history.current();
    if (top == nullptr || top->serialise() != cur.serialise()) history.push (cur);
}

void FractalKeysProcessor::applyNoteEdit (const psy::Pattern& p)
{
    setPattern (p, false);          // während der Mausrad-Bewegung: sofort sichtbar und hörbar, noch kein Verlaufsschritt
    patternFromImport = true;       // von Hand bearbeitet: Regler würfeln nicht neu
}

void FractalKeysProcessor::endNoteEdit()
{
    const auto cur = getPattern();
    const auto* top = history.current();
    if (top == nullptr || top->serialise() != cur.serialise()) history.push (cur);   // eine Bewegung = ein Rückgängig-Schritt
}

psy::Pattern FractalKeysProcessor::liveCycleForUi (int c) const
{
    const juce::SpinLock::ScopedLockType sl (patternLock);
    if (c < 0 || c >= (int) patternCycles.size()) return pattern;
    return patternCycles[(size_t) c];
}

std::vector<psy::Pattern> FractalKeysProcessor::clipVariantsForUi() const
{
    static const int loopCounts[] = { 1, 2, 4, 8, 16 };
    const int loops = loopCounts[juce::jlimit (0, 4, param ("expLoops"))];
    if (! flag ("expEvolve") || loops <= 1 || isLead()) return {};
    Pattern p; uint32_t s = 1;
    { const juce::SpinLock::ScopedLockType sl (patternLock); p = pattern; s = cyclesSeed; }
    const bool bass = (Category) param ("cat") == Category::Bassline;
    std::vector<Pattern> out;
    for (int l = 1; l < loops; ++l) out.push_back (cycleVariant (p, l, bass, s));
    return out;
}

// 13.12.: Variante für Durchlauf „cycle“ – Bass-Aufbau (Evolve), wenn eingeschaltet; sonst genau das bisherige evolveCycle
psy::BassEvolveSettings FractalKeysProcessor::bassEvolveSettings() const
{
    psy::BassEvolveSettings s;
    s.notes = param ("bevNotes"); s.move = param ("bevMove"); s.where = param ("bevWhere"); s.dir = param ("bevDir");
    static const int holds[] = { 1, 2, 4 };
    s.grow = param ("bevGrow"); s.hold = holds[juce::jlimit (0, 2, param ("bevHold"))]; s.teaser = flag ("bevTeaser");
    return s;
}

Pattern FractalKeysProcessor::cycleVariant (const Pattern& p, int cycle, bool bass, uint32_t seed) const
{
    if (bass && flag ("bevOn")) return psy::bassEvolveCycle (p, cycle, bassEvolveSettings(), currentKey().size(), seed);
    return evolveCycle (p, cycle % numLiveCycles, numLiveCycles, currentKey().size(), bass, seed);
}

// 13.12.: EVOLVE-Fenster – eine kleine Variation (oder nur einen Vorgeschmack) auf die aktuelle Bassline anwenden.
// Die Basis wird gemerkt, solange nur über EVOLVE geändert wird; „Zur Basis“ holt sie zurück. Rückgängig geht wie immer.
juce::String FractalKeysProcessor::bassEvolveStep (bool teaserOnly)
{
    auto cur = getPattern();
    if (cur.length() == 0) return juce::String::fromUTF8 ("Kein Pattern.");
    if (evolveBase.length() != cur.length() || cur.serialise() != evolveLast)
    {
        evolveBase = cur; evolveStage = 0;
    }
    const auto s = bassEvolveSettings();
    const uint32_t seed = (uint32_t) juce::Random::getSystemRandom().nextInt();
    const int count = std::clamp (s.notes, 1, 16) + evolveStage * std::clamp (s.grow, 0, 8);
    auto next = psy::bassEvolveOnce (cur, evolveBase, s, count, currentKey().size(), seed);
    if (teaserOnly) next = psy::bassEvolveTeaser (cur, next);
    else ++evolveStage;
    int changed = 0;
    for (int i = 0; i < cur.length(); ++i)
        if (cur.steps[(size_t) i].degree != next.steps[(size_t) i].degree || cur.steps[(size_t) i].chroma != next.steps[(size_t) i].chroma) ++changed;
    if (changed == 0)
        return juce::String::fromUTF8 ("Keine passende Note gefunden – andere Auswahl unter „Welche Noten“ probieren (gesperrte Noten und die erste Note im Beat bleiben immer).");
    setPattern (next, true);
    evolveLast = getPattern().serialise();
    return (teaserOnly ? juce::String::fromUTF8 ("Vorgeschmack: ") : juce::String::fromUTF8 ("Evolve Stufe ") + juce::String (evolveStage) + ": ")
           + juce::String (changed) + juce::String::fromUTF8 (changed == 1 ? " Note bewegt." : " Noten bewegt.");
}

juce::String FractalKeysProcessor::bassEvolveReset()
{
    if (evolveBase.length() == 0 || getPattern().serialise() != evolveLast)
        return juce::String::fromUTF8 ("Nichts zurückzuholen – die Bassline wurde seit dem letzten EVOLVE anders geändert (Rückgängig ↶ geht immer).");
    setPattern (evolveBase, true);
    evolveStage = 0;
    evolveLast = getPattern().serialise();
    return juce::String::fromUTF8 ("Zurück zur Basis-Bassline.");
}

Pattern FractalKeysProcessor::getPattern() const
{
    const juce::SpinLock::ScopedLockType sl (patternLock);
    return pattern;
}

void FractalKeysProcessor::setPattern (const Pattern& pIn, bool addToHistory)
{
    // 26.12.: Tonhöhen-Kurve an = jede neue Fassung des Patterns (Würfel, Blöcke, Kreis, Regler) bekommt ihre Töne von der Kurve.
    // Rückgängig/Wiederholen und das Laden eines Projekts setzen das Pattern unverändert (pcBypass).
    Pattern curved;
    const bool useCurve = ! pcBypass && flag ("pcOn");
    if (useCurve) curved = psy::notelfo::apply (pIn, pcShape, pcLowest(), pcRange());   // 26.12. (2): Form aus dem NOTEN-LFO
    const Pattern& p = useCurve ? curved : pIn;
    // Varianten für "Entwicklung live" vorberechnen (GUI-Thread, nicht im Audio-Thread)
    std::vector<Pattern> cycles;
    const bool bass = (Category) param ("cat") == Category::Bassline;
    (void) bass;
    const uint32_t seed = (uint32_t) juce::Random::getSystemRandom().nextInt();
    for (int c = 0; c < numLiveCycles; ++c)
        cycles.push_back (cycleVariant (p, c, bass, seed));
    psy::Pattern duo;   // Beziehungs-Engine: Lead-Partner zur Bassline (nur wenn eingeschaltet)
    if (bass && flag ("relDuo")) duo = makeLeadPattern();
    {
        const juce::SpinLock::ScopedLockType sl (patternLock);
        pattern = p;
        duoPattern = duo;
        patternCycles = std::move (cycles);
        cyclesSeed = seed;
        bool hasGlide = false;
        for (auto& st : p.steps) if (st.on && st.legato) hasGlide = true;
        patternHasGlide = hasGlide;
    }
    if (addToHistory) history.push (p);
    patternVersion++;
}

// ---------------------------------------------------------------- 26.12.: Tonhöhen-Kurve (GUI-Thread)
int FractalKeysProcessor::pcLowest() const { return currentGeneratorSettings().lowestOctave * currentKey().size(); }
int FractalKeysProcessor::pcRange() const { return std::max (1, currentGeneratorSettings().rangeOctaves) * currentKey().size(); }
psy::pitchcurve::Curve FractalKeysProcessor::pitchCurve() const { return pcCurve; }
void FractalKeysProcessor::setPitchCurve (const psy::pitchcurve::Curve& c, bool addToHistory)
{
    pcCurve = c;
    apvts.state.setProperty ("pitchCurve", juce::String (psy::pitchcurve::toString (c)), nullptr);
    setNoteLfo (psy::notelfo::fromCurve (c), addToHistory);   // 26.12. (2): gleiche Töne wie vorher, nur über die neue Form
}
psy::notelfo::Shape FractalKeysProcessor::noteLfo() const { return pcShape; }
void FractalKeysProcessor::setNoteLfo (const psy::notelfo::Shape& sIn, bool addToHistory)
{
    auto s = sIn;
    psy::notelfo::normalise (s);
    pcShape = s;
    apvts.state.setProperty ("noteLfo", juce::String (psy::notelfo::toString (s)), nullptr);
    if (! flag ("pcOn")) return;
    patternFromImport = true;   // wie eine Handbearbeitung: die Regler würfeln die Melodie aus der Form nicht weg
    setPattern (getPattern(), addToHistory);
}
juce::String FractalKeysProcessor::setPitchCurveOn (bool on, bool fit)
{
    // Solange noch nichts gezeichnet ist, legt sich die Form zuerst auf die vorhandene Melodie – beim Einschalten springt nichts.
    // Eine gezeichnete Form bleibt, wie sie ist.
    const bool fitted = on && fit && psy::notelfo::isFlatLow (pcShape);
    if (fitted)
    {
        pcCurve = psy::pitchcurve::fromPattern (getPattern(), pcLowest(), pcRange(), 9);
        apvts.state.setProperty ("pitchCurve", juce::String (psy::pitchcurve::toString (pcCurve)), nullptr);
        pcShape = psy::notelfo::fromCurve (pcCurve);
        apvts.state.setProperty ("noteLfo", juce::String (psy::notelfo::toString (pcShape)), nullptr);
    }
    setParamValue (apvts, "pcOn", on ? 1.0f : 0.0f);
    if (on) { patternFromImport = true; setPattern (getPattern(), true); }
    return on ? (fitted ? U8 ("Noten-LFO an: die Form liegt auf deinem Pattern. Jetzt im Feld unten zeichnen – unten = tiefe Töne, oben = hohe. Der Würfel macht den Rhythmus.")
                        : U8 ("Noten-LFO an: die Töne kommen aus deiner Form. Der Würfel macht den Rhythmus."))
              : U8 ("Noten-LFO aus: das Pattern bleibt, wie es jetzt ist, und lässt sich wieder Note für Note bearbeiten.");
}

// Ton-Würfel: nur Tonhöhen, Rhythmus bleibt. Art aus „toneDice“ (Skala / nur Oktaven / nur Halbtöne), Menge aus dem Regler VARIATION.
juce::String FractalKeysProcessor::diceTones()
{
    const auto p = getPattern();
    const int mode = param ("toneDice");
    const float amount = std::max (0.25f, value ("lvAmount"));
    int changed = 0;
    const auto q = psy::tonedice::roll (p, mode, amount, pcLowest(), pcRange(), currentKey().size(), (uint32_t) juce::Random::getSystemRandom().nextInt(), &changed);
    if (changed == 0) return U8 ("Ton-Würfel: keine freie Note im Pattern.");
    leadOverride.clear();
    patternFromImport = true;
    const juce::ScopedValueSetter<bool> svs (pcBypass, true);   // der Wurf soll hörbar sein, auch wenn die Kurve an ist
    setPattern (withGlide (q, false), true);
    return U8 ("Ton-Würfel (") + juce::String::fromUTF8 (psy::tonedice::modeName (mode)) + U8 ("): ") + juce::String (changed)
           + (changed == 1 ? U8 (" Note") : U8 (" Noten")) + U8 (" verändert, der Rhythmus bleibt. ↶ = zurück.");
}

// ---------------------------------------------------------------- 26.12.: Zauberwürfel (GUI-Thread)
static size_t patternHashOf (const psy::Pattern& p) { return std::hash<std::string>{} (p.serialise()); }
void FractalKeysProcessor::cubeSync()
{
    // Pattern wurde woanders geändert (Würfel, Regler, Hand): das ist ab jetzt das Original, der Würfel ist wieder gelöst
    const auto cur = getPattern();
    if (cubeBase.length() == 0 || patternHashOf (cur) != cubeHash) { cubeBase = cur; cubeMoves.clear(); cubeHash = patternHashOf (cur); cubeStore(); }
}
void FractalKeysProcessor::cubeStore()
{
    apvts.state.setProperty ("cubeMoves", juce::String (psy::cube::movesToString (cubeMoves)), nullptr);
    apvts.state.setProperty ("cubeBase", juce::String (cubeBase.serialise()), nullptr);
}
void FractalKeysProcessor::cubeApply (bool addToHistory)
{
    const auto q = psy::cube::apply (cubeBase, psy::cube::fromMoves (cubeMoves));
    leadOverride.clear();
    patternFromImport = true;
    setPattern (q, addToHistory);
    cubeHash = patternHashOf (getPattern());
    cubeStore();
}
psy::cube::State FractalKeysProcessor::cubeState()
{
    if (cubeBase.length() > 0 && patternHashOf (getPattern()) != cubeHash) return {};   // Pattern geändert: Würfel zeigt sich gelöst
    return psy::cube::fromMoves (cubeMoves);
}
int FractalKeysProcessor::cubeMoveCount()
{
    return (cubeBase.length() > 0 && patternHashOf (getPattern()) != cubeHash) ? 0 : (int) cubeMoves.size();
}
juce::String FractalKeysProcessor::cubeTurn (int move)
{
    if (getPattern().length() < 8) return U8 ("Der Zauberwürfel braucht ein Pattern mit mindestens 8 Steps.");
    cubeSync();
    cubeMoves.push_back (juce::jlimit (0, psy::cube::numMoves - 1, move));
    psy::cube::simplify (cubeMoves);
    cubeApply (true);
    return U8 ("Würfel: ") + juce::String::fromUTF8 (psy::cube::moveText (move).c_str()) + (cubeMoves.empty() ? U8 (" – wieder dein Original.") : U8 (" – ") + juce::String ((int) cubeMoves.size()) + U8 (" Drehungen vom Original entfernt."));
}
juce::String FractalKeysProcessor::cubeScramble (int count)
{
    if (getPattern().length() < 8) return U8 ("Der Zauberwürfel braucht ein Pattern mit mindestens 8 Steps.");
    cubeSync();
    auto& rnd = juce::Random::getSystemRandom();
    int last = -1;
    for (int i = 0; i < count; ++i)
    {
        int m = rnd.nextInt (psy::cube::numMoves);
        if (m / 2 == last / 2 && last >= 0) m = (m + 2) % psy::cube::numMoves;   // nicht zweimal dieselbe Seite hintereinander
        cubeMoves.push_back (m); last = m;
    }
    psy::cube::simplify (cubeMoves);
    if (cubeMoves.size() > 40) cubeMoves.erase (cubeMoves.begin(), cubeMoves.end() - 40);
    cubeApply (true);
    return U8 ("Würfel verdreht: ") + juce::String ((int) cubeMoves.size()) + U8 (" Drehungen vom Original. ZURÜCK dreht Schritt für Schritt, LÖSEN holt das Original.");
}
juce::String FractalKeysProcessor::cubeBack()
{
    cubeSync();
    if (cubeMoves.empty()) return U8 ("Der Würfel ist gelöst – das Pattern ist dein Original.");
    cubeMoves.pop_back();
    cubeApply (true);
    return cubeMoves.empty() ? U8 ("Würfel gelöst – wieder dein Original.") : U8 ("Eine Drehung zurück – noch ") + juce::String ((int) cubeMoves.size()) + U8 (" bis zum Original.");
}
juce::String FractalKeysProcessor::cubeSolve()
{
    cubeSync();
    if (cubeMoves.empty()) return U8 ("Der Würfel ist schon gelöst.");
    cubeMoves.clear();
    cubeApply (true);
    return U8 ("Würfel gelöst – wieder dein Original.");
}

// ---------------------------------------------------------------- 26.12.: Live-Memory (GUI-Thread liest)
int FractalKeysProcessor::memoryBars() const { static const int b[] = { 2, 4, 8, 16, 32 }; return b[juce::jlimit (0, 4, param ("memBars"))]; }
std::vector<psy::livememory::Note> FractalKeysProcessor::memoryNotes (int bars) const
{
    const juce::SpinLock::ScopedLockType sl (memLock);
    const double now = memNowUi.load();
    auto sp = psy::livememory::lastBars (now, memAnchorUi.load(), bars);
    auto notes = memRing.window (sp.from, sp.to, now);
    // im gewählten Ausschnitt nichts? Dann die letzten Takte bis genau jetzt (z. B. direkt nach dem ersten Takt)
    if (notes.empty()) { sp.to = std::ceil (now / 4.0) * 4.0; sp.from = sp.to - 4.0 * bars; notes = memRing.window (sp.from, sp.to, now); }
    return notes;
}
juce::File FractalKeysProcessor::writeMemoryMidiFile() const
{
    const int bars = memoryBars();
    auto notes = memoryNotes (bars);
    if (notes.empty()) return {};
    // führende leere Takte abschneiden (kurz gespielt = kurzer Clip, immer auf der Eins)
    const double firstBar = std::floor (notes.front().start / 4.0 + 1.0e-9) * 4.0;
    for (auto& n : notes) n.start -= firstBar;
    const int ppq = 960;
    const int ch = juce::jlimit (1, 16, param ("channel"));
    const double endTick = (4.0 * bars - firstBar) * ppq;
    juce::MidiFile file;
    file.setTicksPerQuarterNote (ppq);
    juce::MidiMessageSequence seq;
    auto name = juce::MidiMessage::textMetaEvent (3, juce::String ("FractalKeys Live-Memory"));
    name.setTimeStamp (0.0); seq.addEvent (name);
    auto tempo = juce::MidiMessage::tempoMetaEvent (juce::roundToInt (60000000.0 / juce::jlimit (20.0, 400.0, lastBpm.load())));
    tempo.setTimeStamp (0.0); seq.addEvent (tempo);
    auto sig = juce::MidiMessage::timeSignatureMetaEvent (4, 4);
    sig.setTimeStamp (0.0); seq.addEvent (sig);
    for (auto& n : notes)
    {
        const double on = n.start * ppq, off = (n.start + n.length) * ppq;
        auto mOn = juce::MidiMessage::noteOn (ch, juce::jlimit (0, 127, n.note), juce::jlimit (1.0f / 127.0f, 1.0f, n.vel));
        mOn.setTimeStamp (on);
        auto mOff = juce::MidiMessage::noteOff (ch, juce::jlimit (0, 127, n.note));
        mOff.setTimeStamp (std::min (std::max (on + 1.0, off), std::max (on + 1.0, endTick)));
        seq.addEvent (mOn); seq.addEvent (mOff);
    }
    auto end = juce::MidiMessage::endOfTrack();
    end.setTimeStamp (std::max (endTick, (double) ppq));
    seq.addEvent (end);
    seq.sort();
    seq.updateMatchedPairs();
    file.addTrack (seq);
    auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("FractalKeys");
    dir.createDirectory();
    auto f = dir.getChildFile (juce::File::createLegalFileName (juce::String ("FractalKeys Live-Memory ") + juce::String (bars) + " Takte "
                                                                + juce::String (juce::Time::getCurrentTime().toMilliseconds() % 100000) + ".mid"));
    f.deleteFile();
    if (auto out = f.createOutputStream()) file.writeTo (*out);
    return f;
}
void FractalKeysProcessor::clearMemory() { const juce::SpinLock::ScopedLockType sl (memLock); memRing.clear(); }

LeadSettings FractalKeysProcessor::currentLeadSettings() const
{
    const auto g = currentGeneratorSettings();
    LeadSettings s;
    s.length = g.length;
    s.phrase = std::min (g.phraseSteps, g.length);
    s.level = param ("genLevel") + 1;
    s.ending = flag ("genEnding");
    s.answer = param ("genAnswer");
    s.tone = g.tone == ToneMode::Octaves ? ToneMode::Single : g.tone;   // 16.12.: im Lead gibt es „Oktaven“ nicht mehr (macht jetzt der Variation-Regler)
    s.rangeOctaves = g.rangeOctaves;
    s.lowestOctave = g.lowestOctave;
    s.jumpiness = g.jumpiness;
    s.staccato = g.staccato;
    s.velRandom = g.velRandom;
    s.accent = g.accent;
    s.legato = g.legato;
    s.snapHalf = false;   // 15.12. (Runde 3): Staccato wieder stufenlos – das Raster 1/32 gilt nur für Mausrad und Ziehen
    return s;
}

BassSettings FractalKeysProcessor::currentBassSettings() const
{
    const auto g = currentGeneratorSettings();
    BassSettings s;
    s.style = param ("genRoll");
    s.length = s.style == 3 ? g.length * 3 / 4 : g.length;   // Triolen: 12 Steps pro Takt
    s.melody = g.jumpiness;
    s.bar2 = param ("genBar2");
    s.evolve = g.evolve;
    s.fillType = g.fillType;
    s.fillBeats = g.fillBeats;
    s.fillWhere = g.fillWhere;
    s.legato = g.legato;
    s.staccato = g.staccato;
    s.velRandom = g.velRandom;
    s.lowestOctave = g.lowestOctave;
    s.beatShift = value ("genShift");
    s.ratchet = 0.0f;                 // Rolls nur über den GLITCH-Knopf
    s.tone = param ("genBassTone");
    s.scaleSteps = currentKey().steps();
    return s;
}

bool FractalKeysProcessor::isBass() const { return (Category) param ("cat") == Category::Bassline; }
bool FractalKeysProcessor::usesStandardBassLength() const { return isBass() && param ("patRate") == 3; }   // 3 = 1/16
psy::Pattern FractalKeysProcessor::outputPattern (const psy::Pattern& p) const
{
    auto out = usesStandardBassLength() ? psy::withStandardBassLength (p) : p;
    out.glideOverlap = psy::glideOverlapFor (value ("genGlide"));   // Glide-Stärke bestimmt, wie weit die Noten überlappen
    if (isBass()) out = psy::withFullBassVelocity (out);
    return out;
}

// 15.12.: MIDI-Modifier mit eigenem Seed auf ein Pattern anwenden (gesperrte Noten bleiben unverändert)
void FractalKeysProcessor::applyModifier (psy::Pattern& p, uint32_t seed) const
{
    psy::lengroove::Slot sl[2];
    sl[0] = { param ("mod1T"), param ("mod1Min"), param ("mod1Max") };
    sl[1] = { param ("mod2T"), param ("mod2Min"), param ("mod2Max") };
    const double sb = stepLengthBeats ("patRate");
    const int spb = std::max (1, (int) std::lround (1.0 / std::max (1e-6, sb)));
    const auto before = p;
    psy::lengroove::apply (p, sl, flag ("modGroove"), spb, sb, seed, flag ("vel100"));
    if (isLead()) psy::lead::kickSafePattern (p, spb);   // 16.12.: Kick-Regel auch nach Random-Länge
    psy::keepLockedNotes (before, p);
}

// LIVE: jeder Durchlauf (cycle) bekommt eigene Werte – reproduzierbar, live und im Clip gleich
psy::Pattern FractalKeysProcessor::liveModified (const psy::Pattern& p, int64_t cycle) const
{
    auto q = p;
    applyModifier (q, modSeed.load() ^ (uint32_t) ((uint64_t) (cycle + 1) * 0x9E3779B1ull));
    return q;
}

// 15.12.: Fingerabdruck der Modifier-Einstellung (0 = nicht Live) – ändert er sich, rechnet der Audio-Thread neu
uint32_t FractalKeysProcessor::modifierKey() const
{
    if (param ("modMode") != 2) return 0;
    uint32_t h = modSeed.load() * 2654435761u + 1u;
    for (auto* id : { "mod1T", "mod1Min", "mod1Max", "mod2T", "mod2Min", "mod2Max", "modGroove", "vel100", "patRate" })
        h = (h ^ (uint32_t) (param (id) + 1000)) * 16777619u;
    return (h & 0x0fffffffu) | 1u;
}

// 15.12.: „fest 100“ gilt nicht, solange der MIDI-Modifier die Velocity verändert (er rechnet selbst von 100 aus)
bool FractalKeysProcessor::fixedVel100() const
{
    if (! flag ("vel100")) return false;
    if (param ("modMode") == 0) return true;
    return param ("mod1T") != psy::lengroove::Velocity && param ("mod2T") != psy::lengroove::Velocity;
}

Pattern FractalKeysProcessor::makeBassPattern()
{
    const auto s = currentBassSettings();
    // Triolen brauchen das 1/8-T-Raster, alles andere 1/16
    const int rate = param ("patRate");
    if (s.style == 3 && rate != 2) setParamIndex ("patRate", 2);
    if (s.style != 3 && rate == 2) setParamIndex ("patRate", 3);
    auto p = bass::build (s, bassSeed);
    // neue Fill-Logik (Auswahl ab „Melodisch“): genau der eingestellte Bereich, Kick frei, reproduzierbar über den Seed
    if (s.fillType >= 9)
    {
        const int spb = std::max (1, (int) std::lround (1.0 / std::max (1e-6, stepLengthBeats ("patRate"))));
        bassfill::Params bp;
        bp.character = bassfill::characterFromFillType (s.fillType, bassSeed);
        bp.stepsPerBeat = spb; bp.scaleSize = std::max (1, currentKey().size());
        bp.homeDegree = s.lowestOctave * bp.scaleSize; bp.seed = bassSeed;
        bassfill::applyAtBarEnds (p, bp, s.fillBeats, spb * 4, s.fillWhere);
    }
    return p;
}

juce::File FractalKeysProcessor::libraryFolder()
{
    auto f = presetFolder().getParentDirectory().getChildFile ("bassline-bibliothek.txt");
    const auto path = f.loadFileAsString().trim();
    return path.isNotEmpty() ? juce::File (path) : juce::File();
}

void FractalKeysProcessor::setLibraryFolder (const juce::File& dir)
{
    presetFolder().getParentDirectory().getChildFile ("bassline-bibliothek.txt").replaceWithText (dir.getFullPathName());
}

juce::Array<juce::File> FractalKeysProcessor::libraryFiles()
{
    juce::Array<juce::File> out;
    const auto dir = libraryFolder();
    if (dir.isDirectory())
        out = dir.findChildFiles (juce::File::findFiles, true, "*.mid;*.midi");
    std::sort (out.begin(), out.end(), [] (const juce::File& a, const juce::File& b)
               { return a.getFullPathName().compareNatural (b.getFullPathName()) < 0; });
    return out;
}

// Bassline aus der eigenen Bibliothek laden: in DEINE Tonart/Skala und Bass-Oktave umsetzen
juce::String FractalKeysProcessor::loadLibraryFile (const juce::File& file)
{
    juce::FileInputStream in (file);
    juce::MidiFile mf;
    if (! in.openedOk() || ! mf.readFrom (in) || mf.getTimeFormat() <= 0)
        return U8 ("Konnte die MIDI-Datei nicht lesen.");
    const int tpq = mf.getTimeFormat();
    std::vector<MelodyNote> notes;
    std::vector<int> pitches;
    for (int t = 0; t < mf.getNumTracks(); ++t)
    {
        juce::MidiMessageSequence sq (*mf.getTrack (t));
        sq.updateMatchedPairs();
        for (int i = 0; i < sq.getNumEvents(); ++i)
        {
            auto* ev = sq.getEventPointer (i);
            if (! ev->message.isNoteOn() || ev->message.getChannel() == 10) continue;
            const double st = ev->message.getTimeStamp() / tpq;
            double en = st + 0.25;
            if (ev->noteOffObject != nullptr) en = ev->noteOffObject->message.getTimeStamp() / tpq;
            notes.push_back ({ st, std::max (0.02, en - st), ev->message.getNoteNumber(), ev->message.getFloatVelocity() });
            pitches.push_back (ev->message.getNoteNumber());
        }
    }
    if (notes.empty()) return U8 ("Keine Noten gefunden.");

    // Triolen erkennen (Starts liegen auf Drittel-Beats)
    int trip = 0, six = 0;
    for (auto& n : notes)
    {
        const double x4 = n.startBeats * 4.0, x3 = n.startBeats * 3.0;
        if (std::abs (x3 - std::round (x3)) < 0.06 && std::abs (x4 - std::round (x4)) > 0.1) ++trip;
        if (std::abs (x4 - std::round (x4)) < 0.06) ++six;
    }
    const bool triplets = trip > six;
    setParamIndex ("patRate", triplets ? 2 : 3);

    // Grundton der Datei -> Grundton deiner Tonart in der Bass-Oktave
    const auto key = currentKey();
    const int n = key.size();
    const int base = exportBaseDegree();
    const int srcRoot = bass::guessRootNote (pitches);
    const int dstRoot = key.degreeToNote (base);
    for (auto& nt : notes) nt.note = nt.note - srcRoot + dstRoot;

    auto p = melodyToPattern (notes, key, stepLengthBeats ("patRate"), base, 128);
    if (flag ("pcOn")) setParamValue (apvts, "pcOn", 0.0f);   // 26.12.: geladenes Material bleibt exakt – die Tonhöhen-Kurve schaltet sich aus
    setPattern (p, true);
    patternFromImport = true;
    lastPresetName = file.getFileNameWithoutExtension();
    return file.getParentDirectory().getFileName() + " / " + file.getFileNameWithoutExtension()
           + U8 (" geladen – in ") + juce::String (noteNames()[(size_t) key.root]) + " " + U8 (allScales()[(size_t) key.scale].name)
           + (triplets ? U8 (" (Triolen, Tempo 1/8 T)") : juce::String());
}

Pattern FractalKeysProcessor::withGlide (Pattern p, bool full, bool fitVelocity) const
{
    // FLAT: alle Noten auf dem Grundton ("Zuhause") – Würfeln ändert dann nur den Rhythmus
    if (flag ("genFlat"))
    {
        const int home = currentGeneratorSettings().lowestOctave * currentKey().size();
        for (auto& st : p.steps) if (st.on) { st.degree = home; st.legato = false; }
    }
    // Intervall-Engine: nur die gewünschten Intervalle (Kontur bleibt)
    if (full && flag ("ivOn") && ! flag ("genFlat"))
    {
        const auto g = currentGeneratorSettings();
        const int n = currentKey().size();
        const float w[6] = { value ("ivSame"), value ("ivSecond"), value ("ivThird"), value ("ivFourth"), value ("ivFifth"), value ("ivOctave") };
        const int lo = g.lowestOctave * n;
        psy::intervals::apply (p, w, lo, lo + std::max (1, g.rangeOctaves) * n, n, glideSeed);
    }
    // Zufalls-Notenlänge (Lead/Bass; die schnelle Melodie macht das schon selbst)
    // 15.12.: im Lead übernimmt das der MIDI-Modifier (Längen-Zufall dort ausgeblendet und ohne Wirkung)
    if (full && (Category) param ("cat") != Category::FastMelody && ! isLead())
    {
        const float gr = value ("genGateRand");
        if (gr > 0.001f)
            for (int i = 0; i < p.length(); ++i)
            {
                auto& st = p.steps[(size_t) i];
                if (! st.on || st.legato || p.overlapsNext (i)) continue;
                uint32_t h = glideSeed ^ (uint32_t) (i + 7) * 2246822519u;
                h ^= h >> 13; h *= 3266489917u; h ^= h >> 16;
                const float u = (float) (h & 0xffff) / 65535.0f;
                st.gate = std::max (0.15f, st.gate * (1.0f - gr * 0.7f * u));
            }
    }
    // Schnelle Melodie: Notenanzahl (0 = Auto = so wie gewürfelt; 100 % = jeder Sechzehntel belegt)
    if (full && (Category) param ("cat") == Category::FastMelody) psy::guards::noteCount (p, value ("genNoteAmt"), genSeed);
    // Glide = an/aus + Stärke, Glide-Anteil = bei wie vielen Noten (zufällig verteilt)
    const float glide = value ("genGlide");
    // 9.12.: Bassline – kein Glide über den Kick-Platz (erster Step jedes Beats). Geladene Presets laufen nicht hier durch.
    const int kickSteps = isBass() ? std::max (1, (int) std::lround (1.0 / std::max (1e-6, stepLengthBeats ("patRate")))) : 0;
    applyGlideShare (p, glide > 0.001f ? value ("genLegato") : 0.0f, glideSeed, kickSteps);
    // Velocity in den Bereich Min..Max bringen – genau einmal pro erzeugtem Pattern (fitVelocities, Pattern.h).
    // Glide-Änderungen an einem vorhandenen Pattern laufen über withGlideOnly() und fassen die Velocity nicht an.
    if (fitVelocity) fitVelocities (p, param ("velMin"), param ("velMax"));
    return p;
}

void FractalKeysProcessor::applyGlideToCurrent()
{
    setPattern (withGlideOnly (getPattern()), false);
}

juce::String FractalKeysProcessor::loadArpBank (int index)
{
    const auto& all = arpBanks();
    if (index < 0 || index >= (int) all.size()) return {};
    const auto& b = all[(size_t) index];
    ArpStepDef d[kMaxArpSteps];
    const int n = parseArpSteps (b.steps, d);
    auto setP = [this] (const juce::String& id, float v)
    {
        if (auto* prm = apvts.getParameter (id)) { prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 (v)); prm->endChangeGesture(); }
    };
    setP ("arpSteps", (float) n);
    setP ("arpMode", (float) b.shape);
    setP ("arpRate", (float) b.rate);
    setP ("arpGate", b.gate);
    setP ("arpShift", (float) b.shift);
    setP ("arpRange", (float) b.range);
    setP ("arpTrans", (float) b.transMode);
    setP ("arpOffset", 0.0f);
    setP ("arpChance", 1.0f);
    setP ("arpTrip", 0.0f);
    setP ("arpDot", 0.0f);
    for (int i = 0; i < kMaxArpSteps; ++i)
    {
        const juce::String id = "arpS" + juce::String (i);
        const ArpStepDef st = i < n ? d[i] : ArpStepDef {};
        setP (id + "A", (float) st.action);
        setP (id + "R", (float) (st.rate + 1));
        setP (id + "C", st.chance);
        setP (id + "O", (float) st.oct);
        setP (id + "E", 1.0f);
    }
    apvts.state.setProperty ("arpBank", index, nullptr);
    return juce::String::fromUTF8 ("Arp-Bank geladen: ") + juce::String::fromUTF8 (b.name);
}

// ---- Arp: RANDOMIZE / EVOLVE (GUI-Thread) ----
static psy::ArpStepDef randomArpStep (juce::Random& r)
{
    psy::ArpStepDef d;
    // musikalisch gewichtet: meist Weiter, dazu Wiederholung, Sprünge, Pausen, selten Akkord
    static const int actions[] = { 0, 0, 0, 0, 0, 1, 1, 2, 2, 3, 5, 6, 7, 8, 9, 10, 4 };
    d.action = actions[r.nextInt ((int) (sizeof (actions) / sizeof (actions[0])))];
    const float t = r.nextFloat();
    d.rate = t < 0.75f ? -1 : t < 0.88f ? 5 : t < 0.95f ? 4 : 2;        // meist global, manchmal 1/32 bzw. Triolen
    d.chance = r.nextFloat() < 0.7f ? 1.0f : 0.5f + 0.05f * (float) r.nextInt (8);
    const float o = r.nextFloat();
    d.oct = o < 0.8f ? 0 : o < 0.92f ? 1 : -1;
    d.enabled = r.nextFloat() > 0.08f;
    return d;
}

void FractalKeysProcessor::writeArpStep (int i, const psy::ArpStepDef& d)
{
    auto setP = [this] (const juce::String& id, float v)
    {
        if (auto* prm = apvts.getParameter (id)) { prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 (v)); prm->endChangeGesture(); }
    };
    const juce::String id = "arpS" + juce::String (i);
    setP (id + "A", (float) d.action);
    setP (id + "R", (float) (d.rate + 1));
    setP (id + "C", d.chance);
    setP (id + "O", (float) d.oct);
    setP (id + "L", d.len);
    setP (id + "V", d.vel);
    setP (id + "E", d.enabled ? 1.0f : 0.0f);
}

juce::String FractalKeysProcessor::arpRandomize()
{
    { const auto s0 = currentArpSettings(); arpUndo.push_back (std::vector<psy::ArpStepDef> (s0.steps, s0.steps + psy::kMaxArpSteps)); }
    auto& r = juce::Random::getSystemRandom();
    const int n = juce::jlimit (1, kMaxArpSteps, param ("arpSteps"));
    for (int i = 0; i < kMaxArpSteps; ++i)
    {
        auto d = randomArpStep (r);
        d.len = apvts.getRawParameterValue ("arpS" + juce::String (i) + "L")->load();   // eigene Längen bleiben
        d.vel = apvts.getRawParameterValue ("arpS" + juce::String (i) + "V")->load();   // eigene Velocity bleibt
        if (i == 0) { d.action = 0; d.enabled = true; d.chance = 1.0f; }   // Step 1 trägt immer den Grundton
        writeArpStep (i, d);
    }
    return U8 ("RANDOMIZE: neues Step-Pattern über ") + juce::String (n) + U8 (" Steps.");
}

// ================= Beziehungs-Engine (Stufe 1) =================
int FractalKeysProcessor::progRootAtBeat (double beat) const
{
    // 17.12.: wird im Audio-Thread für jeden Bass-Step aufgerufen – Puffer pro Thread einmal anlegen statt bei jedem Aufruf
    static thread_local std::vector<Chord> prog;
    if (prog.capacity() < (size_t) maxProg) prog.reserve ((size_t) maxProg);
    fillProgression (prog);
    if (prog.empty()) return -1;
    std::array<double, maxProg> lens {};
    const int n = psy::chordplus::computeLens (prog, lenSettings(), 0, lens);
    double total = 0.0;
    for (int i = 0; i < n; ++i) total += lens[(size_t) i];
    if (n <= 0 || total <= 1e-9) return -1;
    double pos = beat - total * std::floor (beat / total);
    for (int i = 0; i < n; ++i)
    {
        if (pos < lens[(size_t) i]) return prog[(size_t) i].root;
        pos -= lens[(size_t) i];
    }
    return prog[(size_t) (n - 1)].root;
}

double FractalKeysProcessor::relDensityAt (double beat, float& velMul) const
{
    double dens = (double) value ("densAll");
    velMul = 1.0f;
    const int es = param ("relEnergy");
    if (es > 0)
    {
        namespace rel = psy::relations;
        const double e = rel::energyAt (es, beat, rel::energyBars (param ("relEnergyBars")));
        const double amt = (double) value ("relEnergyAmt");
        dens *= rel::energyDensity (e, amt);
        velMul = (float) rel::energyVelocity (e, amt);
    }
    return dens;
}

void FractalKeysProcessor::refreshDuo (bool newSeed)
{
    psy::Pattern d;
    if (isBass() && flag ("relDuo"))
    {
        if (newSeed)
        {
            leadRhythmSeed = (uint32_t) juce::Random::getSystemRandom().nextInt();
            leadPitchSeed = (uint32_t) juce::Random::getSystemRandom().nextInt();
            leadAnswerSeed = (uint32_t) juce::Random::getSystemRandom().nextInt();
            leadOverride.clear();
        }
        d = makeLeadPattern();
    }
    {
        const juce::SpinLock::ScopedLockType sl (patternLock);
        duoPattern = d;
    }
    ++patternVersion;
}

// ---- Init: Bereich auf Startwerte (GUI-Thread). Nur Einstellungen; Inhalte (Pattern, Akkordfolge, Library) bleiben. ----
const char* FractalKeysProcessor::initAreaName (int a)
{
    static const char* n[] = { "ARP-Sequencer", "LFOs", "Matrix", "Generator", "Kosmos", "Dialog", "Stimmen", "Akkorde", "Melodie" };
    return n[juce::jlimit (0, (int) NumInitAreas - 1, a)];
}

bool FractalKeysProcessor::initAreaContains (int area, const juce::String& id)
{
    auto starts = [&id] (std::initializer_list<const char*> pre) { for (auto* p : pre) if (id.startsWith (p)) return true; return false; };
    auto is = [&id] (std::initializer_list<const char*> ids) { for (auto* p : ids) if (id == p) return true; return false; };
    auto numbered = [&id] (const char* pre) { return id.startsWith (pre) && id.length() > (int) std::strlen (pre) && juce::CharacterFunctions::isDigit (id[(int) std::strlen (pre)]); };
    switch (area)
    {
        case InitArp:       return starts ({ "arp" }) && ! is ({ "arpOn", "arpMuster", "arpStable" });            // an/aus bleibt
        case InitLfo:       return numbered ("lfo") || is ({ "lfoRateAll", "lfoSpread" });
        case InitMatrix:    return numbered ("m") || is ({ "modDepthAll", "modSlew" });
        case InitGenerator: return starts ({ "gen", "pat", "lv", "rel" }) || is ({ "velMin", "velMax", "velAccent", "modMode", "mod1T", "mod1Max", "mod1Min", "mod2T", "mod2Max", "mod2Min", "modGroove", "lenSnap32", "expLoops", "expEvolve", "liveEvolve", "bassDiceFree" });
        case InitKosmos:    return starts ({ "mz", "geo", "journey", "helix", "muster", "mr", "kz", "cl" }) || is ({ "arpMuster" });
        case InitDialog:    return starts ({ "dlg", "iv" }) && ! is ({ "dlgOn" });
        case InitStimmen:   return starts ({ "vg" }) || numbered ("v") || is ({ "vTracks", "voicesThru" });
        case InitAkkorde:   return starts ({ "prog", "chord" }) && ! is ({ "progOn" });
        case InitMelodie:   return is ({ "meInMode", "meGenOct", "meOrigVel", "meGenVel", "meSeed" });
        default:            return false;
    }
}

juce::String FractalKeysProcessor::initArea (int area)
{
    if (area < 0 || area >= NumInitAreas) return {};
    initUndo.clear(); initUndoProps.clear(); initUndoCurves.clear();
    initUndoArea = area;
    if (area == InitMatrix)
        for (int j = 0; j < psy::lfo::numSlots; ++j)
        {
            const juce::String k = "m" + juce::String (j + 1) + "Param";
            initUndoProps.push_back ({ k, apvts.state.getProperty (k) });
            apvts.state.removeProperty (k, nullptr);
        }
    if (area == InitLfo)
        for (int i = 0; i < psy::lfo::numLfos; ++i) { initUndoCurves.push_back (getLfoCurve (i)); setLfoCurve (i, psy::lfo::Curve::standard()); }
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            if (initAreaContains (area, rp->getParameterID()))
            {
                initUndo.push_back ({ rp->getParameterID(), rp->getValue() });
                if (std::abs (rp->getValue() - rp->getDefaultValue()) > 1e-6f)
                {
                    rp->beginChangeGesture(); rp->setValueNotifyingHost (rp->getDefaultValue()); rp->endChangeGesture();
                }
            }
    if (area == InitMatrix) refreshParamMods();
    return juce::String::fromUTF8 ("INIT: ") + juce::String::fromUTF8 (initAreaName (area))
         + juce::String::fromUTF8 (" auf Startwerte gesetzt (Rückgängig im INIT-Menü).");
}

juce::String FractalKeysProcessor::undoInit()
{
    if (initUndo.empty()) return juce::String::fromUTF8 ("Nichts zum Rückgängigmachen.");
    for (auto& [id, v] : initUndo)
        if (auto* rp = apvts.getParameter (id)) { rp->beginChangeGesture(); rp->setValueNotifyingHost (v); rp->endChangeGesture(); }
    for (auto& [k, v] : initUndoProps) { if (v.isVoid()) apvts.state.removeProperty (k, nullptr); else apvts.state.setProperty (k, v, nullptr); }
    for (int i = 0; i < (int) initUndoCurves.size(); ++i) setLfoCurve (i, initUndoCurves[(size_t) i]);
    if (initUndoArea == InitMatrix) refreshParamMods();
    const auto name = juce::String::fromUTF8 (initAreaName (initUndoArea));
    initUndo.clear(); initUndoProps.clear(); initUndoCurves.clear(); initUndoArea = -1;
    return juce::String::fromUTF8 ("INIT rückgängig: ") + name + juce::String::fromUTF8 (" wie vorher.");
}

// Step-Pattern-Werkzeuge: 0 umkehren, 1 rotieren ◀, 2 rotieren ▶, 3 spiegeln, 4 humanize, 5 kopieren, 6 einfügen, 7 zurück (Undo)
juce::String FractalKeysProcessor::arpTool (int op, int step)
{
    const auto s = currentArpSettings();
    const int n = s.numSteps;
    std::vector<psy::ArpStepDef> st (s.steps, s.steps + psy::kMaxArpSteps);
    if (op == 7)
    {
        if (arpUndo.empty()) return U8 ("Nichts zum Zurücknehmen.");
        const auto prev = arpUndo.back();
        arpUndo.pop_back();
        for (int i = 0; i < psy::kMaxArpSteps; ++i) writeArpStep (i, prev[(size_t) i]);
        return U8 ("Arp-Steps: zurück.");
    }
    if (op == 5) { arpClipboard = st[(size_t) juce::jlimit (0, psy::kMaxArpSteps - 1, step)]; arpHasClip = true; return U8 ("Step ") + juce::String (step + 1) + U8 (" kopiert."); }
    arpUndo.push_back (st);
    if (arpUndo.size() > 32) arpUndo.erase (arpUndo.begin());
    switch (op)
    {
        case 0: std::reverse (st.begin(), st.begin() + n); break;
        case 1: std::rotate (st.begin(), st.begin() + 1, st.begin() + n); break;
        case 2: std::rotate (st.begin(), st.begin() + n - 1, st.begin() + n); break;
        case 3:
            for (int i = 0; i < n; ++i)
            {
                auto& d = st[(size_t) i];
                if (d.action == (int) psy::ArpAction::Next) d.action = (int) psy::ArpAction::Prev;
                else if (d.action == (int) psy::ArpAction::Prev) d.action = (int) psy::ArpAction::Next;
                else if (d.action == (int) psy::ArpAction::OctUp) d.action = (int) psy::ArpAction::OctDown;
                else if (d.action == (int) psy::ArpAction::OctDown) d.action = (int) psy::ArpAction::OctUp;
                d.oct = -d.oct;
            }
            break;
        case 4:
        {
            auto& r = juce::Random::getSystemRandom();
            for (int i = 1; i < n; ++i) st[(size_t) i].chance = juce::jlimit (0.5f, 1.0f, st[(size_t) i].chance - 0.15f * r.nextFloat());
            break;
        }
        case 6:
            if (! arpHasClip) { arpUndo.pop_back(); return U8 ("Erst einen Step kopieren."); }
            st[(size_t) juce::jlimit (0, psy::kMaxArpSteps - 1, step)] = arpClipboard;
            break;
        default: break;
    }
    for (int i = 0; i < psy::kMaxArpSteps; ++i) writeArpStep (i, st[(size_t) i]);
    static const char* names[] = { "umgekehrt", "nach links rotiert", "nach rechts rotiert", "gespiegelt (Richtung/Oktaven)", "humanisiert (Chance leicht variiert)", "", "eingefügt" };
    return U8 ("Arp-Steps ") + U8 (names[juce::jlimit (0, 6, op)]) + U8 (".");
}

juce::String FractalKeysProcessor::arpEvolve()
{
    { const auto s0 = currentArpSettings(); arpUndo.push_back (std::vector<psy::ArpStepDef> (s0.steps, s0.steps + psy::kMaxArpSteps)); }
    auto& r = juce::Random::getSystemRandom();
    const float amt = value ("arpEvoAmt");
    const auto s = currentArpSettings();
    int changed = 0;
    for (int i = 0; i < s.numSteps; ++i)
    {
        if (r.nextFloat() >= amt) continue;              // dieser Step bleibt wie er ist
        auto d = s.steps[i];
        const auto fresh = randomArpStep (r);
        switch (r.nextInt (4))                           // nur EINE Eigenschaft ändern – die Struktur bleibt erkennbar
        {
            case 0: d.action = fresh.action; break;
            case 1: d.rate = fresh.rate; break;
            case 2: d.chance = fresh.chance; break;
            default: d.oct = fresh.oct; break;
        }
        if (i == 0) d.enabled = true;
        writeArpStep (i, d);
        ++changed;
    }
    return U8 ("EVOLVE: ") + juce::String (changed) + U8 (" von ") + juce::String (s.numSteps)
           + U8 (" Steps leicht verändert (Evolution ") + juce::String (juce::roundToInt (amt * 100.0f)) + " %).";
}

juce::String FractalKeysProcessor::loadBassPreset (int index)
{
    const auto& all = bassPresets();
    if (index < 0 || index >= (int) all.size()) return {};
    const auto& bp = all[(size_t) index];
    Pattern p;
    if (! Pattern::deserialise (bp.pattern, p)) return U8 ("Preset defekt.");
    setParamIndex ("cat", (int) Category::Bassline);
    setParamIndex ("genRoll", bp.style);
    setParamIndex ("genBassTone", bp.tone);
    setParamIndex ("patRate", bp.rate >= 0 ? bp.rate : (bp.triplets ? 2 : 3));
    juce::String scaleInfo;
    if (bp.scale != nullptr)
    {
        const int si = scaleIndexByName (bp.scale);
        if (si >= 0) { setParamIndex ("scale", si); scaleInfo = U8 (", Skala ") + U8 (bp.scale); }
    }
    if (flag ("pcOn")) setParamValue (apvts, "pcOn", 0.0f);   // 26.12.: geladenes Material bleibt exakt – die Tonhöhen-Kurve schaltet sich aus
    setPattern (p, true);
    patternFromImport = true;          // Regler würfeln es nicht weg – WÜRFELN erzeugt Neues
    lastPresetName = U8 (bp.name);
    return U8 ("Bassline-Preset „") + U8 (bp.name) + U8 ("“ – ") + U8 (bp.category)
           + U8 (", auf deinem Grundton") + scaleInfo + U8 (". Glide-Anteil drehen = Glide dazu.");
}

// JAM ✂ SLICE & SHUFFLE (12.12., wie der Transienten-Slicer in RK-Cell): das Muster an den Noten-Anfängen zerschneiden
// und die Stücke zufällig neu ordnen. Länge und Noten bleiben, nur die Reihenfolge ändert sich. Undo wie immer.
juce::String FractalKeysProcessor::sliceShuffle()
{
    // 16.12.: im LEAD schneidet die Schere zufällig einzelne Blöcke in kürzere Noten – nichts fällt weg, Kick-Regel bleibt
    if (isLead())
    {
        const auto s = currentLeadSettings();
        auto blocks = lead::blocksFromPattern (getPattern(), s.phrase);
        std::mt19937 r ((uint32_t) juce::Random::getSystemRandom().nextInt());
        const auto before = blocks;
        blocks = lead::sliceBlocks (blocks, s.ending, r);
        if (blocks == before) return juce::String::fromUTF8 ("Schere: nichts mehr zu schneiden – alles sind schon Sechzehntel.");
        leadOverride = blocks;
        leadOverrideLevel = s.level;
        leadOverridePhrase = s.phrase;
        patternFromImport = false;
        setPattern (withLocks (withGlide (lead::build (blocks, s, currentKey().size(), leadPitchSeed, leadAnswerSeed))), true);
        return juce::String::fromUTF8 ("Schere: ") + juce::String ((int) (blocks.size() - before.size()))
               + juce::String::fromUTF8 (" Noten mehr (↶ = zurück).");
    }
    auto p = getPattern();
    const int len = p.length();
    std::vector<std::vector<psy::Step>> parts;
    std::vector<psy::Step> cur;
    for (int i = 0; i < len; ++i)
    {
        const auto& st = p.steps[(size_t) i];
        if (st.on && ! cur.empty() && (cur.size() >= 2 || cur.front().on)) { parts.push_back (cur); cur.clear(); }
        cur.push_back (st);
    }
    if (! cur.empty()) parts.push_back (cur);
    if (parts.size() < 2) return juce::String::fromUTF8 ("Slice & Shuffle: zu wenige Noten im Muster.");
    // gesperrte (🔒) Steps bleiben an ihrem Platz: Stücke mit gesperrten Steps nicht verschieben
    std::vector<size_t> movable;
    for (size_t k = 0; k < parts.size(); ++k)
    {
        bool lockedPart = false;
        for (auto& st : parts[k]) lockedPart = lockedPart || st.locked;
        if (! lockedPart) movable.push_back (k);
    }
    auto& rng = juce::Random::getSystemRandom();
    auto order = movable;
    for (int tries = 0; tries < 8; ++tries)
    {
        for (size_t k = order.size(); k > 1; --k) std::swap (order[k - 1], order[(size_t) rng.nextInt ((int) k)]);
        if (order != movable) break;
    }
    // Stücke tauschen nur untereinander, wenn sie gleich lang sind -> Raster bleibt erhalten; sonst ganze Kette neu legen
    std::vector<std::vector<psy::Step>> out = parts;
    for (size_t k = 0; k < movable.size(); ++k) out[movable[k]] = parts[order[k]];
    std::vector<psy::Step> flat;
    for (auto& part : out) for (auto& st : part) flat.push_back (st);
    flat.resize ((size_t) len);
    // gesperrte Steps exakt an ihrer alten Position
    for (int i = 0; i < len; ++i) if (p.steps[(size_t) i].locked) flat[(size_t) i] = p.steps[(size_t) i];
    p.steps = flat;
    setPattern (p, true);
    return juce::String::fromUTF8 ("Slice & Shuffle: ") + juce::String ((int) parts.size()) + juce::String::fromUTF8 (" Stücke neu geordnet (↶ = zurück).");
}

juce::String FractalKeysProcessor::glitch (bool remove, const std::vector<int>& selection, bool wholeHitech)
{
    auto p = getPattern();
    const int spb = std::max (1, juce::roundToInt (1.0 / stepLengthBeats ("patRate")));
    juce::String msg;
    std::vector<int> selNotes;
    for (int i : selection) if (i >= 0 && i < p.length() && p.steps[(size_t) i].on) selNotes.push_back (i);
    std::mt19937 r ((uint32_t) juce::Random::getSystemRandom().nextInt());
    if (remove && ! selNotes.empty())
    {
        for (int i : selNotes) { p.steps[(size_t) i].ratchet = 1; p.steps[(size_t) i].subSet = false; p.steps[(size_t) i].trill = 0; }
        msg = U8 ("Glitch bei den ausgewählten Noten entfernt.");
    }
    else if (remove) { bass::removeGlitches (p); msg = U8 ("Alle Glitches entfernt."); }
    else if (wholeHitech)
    {
        // Strg/Cmd + GLITCH: Hitech-Glitch (Vorlage „Hitech_16“) auf die ganze Bassline oder die Beats der Auswahl
        std::vector<int> beats;
        for (int i : selNotes) beats.push_back (i / spb);
        const auto d = bass::hitechGlitch (p, beats, r, spb);
        msg = U8 ("GLITCH (Hitech-Rampe, ") + (beats.empty() ? U8 ("ganze Bassline): ") : U8 ("Auswahl): ")) + U8 (d.c_str())
              + U8 ("  · Shift + GLITCH entfernt alle Glitches, Rückgängig stellt das Original wieder her.");
    }
    else if (! selNotes.empty())
    {
        // genau die ausgewählten Noten glitchen (Kick-Platz und Handwerte bleiben)
        const int type = std::uniform_int_distribution<int> (0, 3) (r);
        if (type == 3)
        {
            std::vector<int> beats;
            for (int i : selNotes) beats.push_back (i / spb);
            msg = U8 ("GLITCH auf Auswahl: Hitech-Rampe, ") + U8 (bass::hitechGlitch (p, beats, r, spb).c_str());
        }
        else
            msg = U8 ("GLITCH auf Auswahl: ") + U8 (bass::glitchNotes (p, selNotes, type, spb).c_str())
                  + U8 ("  – jede kleine Note ist in der Velocity-Spur einzeln ziehbar.");
    }
    else
    {
        const auto d = bass::addGlitch (p, spb, r);
        if (d.empty()) return U8 ("Kein freier Beat mehr für einen Glitch – Shift + GLITCH entfernt alle.");
        msg = U8 ("GLITCH: ") + U8 (d.c_str()) + U8 ("  (Shift + GLITCH = alle entfernen, Strg/Cmd + GLITCH = Hitech-Rampe auf alles)");
    }
    setPattern (p, true);
    patternFromImport = true;   // wie eine Handbearbeitung: Regler würfeln den Glitch nicht weg
    return msg;
}

// ---------------- Akkordfolge ----------------
std::vector<Chord> FractalKeysProcessor::getProgression() const
{
    std::vector<Chord> out;
    fillProgression (out);
    return out;
}

// wie getProgression(), aber in einen vorhandenen Puffer (17.12.: keine Speicheranforderung, wenn der Puffer schon groß genug ist)
void FractalKeysProcessor::fillProgression (std::vector<Chord>& out) const
{
    out.clear();
    const int n = juce::jlimit (0, maxProg, progLen.load());
    for (int i = 0; i < n; ++i)
    {
        auto c = Chord::unpack (progData[(size_t) i].load());
        c.nNotes = juce::jlimit (0, 8, progNoteN[(size_t) i].load());
        for (int j = 0; j < c.nNotes; ++j) c.notes[(size_t) j] = (int8_t) progNoteData[(size_t) i][(size_t) j].load();
        out.push_back (c);
    }
}

// Audio-Thread-sicher (ohne ValueTree): nur die Atomics
void FractalKeysProcessor::setProgressionRt (const std::vector<Chord>& prog)
{
    const int n = std::min ((int) prog.size(), maxProg);
    for (int i = 0; i < n; ++i)
    {
        const auto& c = prog[(size_t) i];
        const int nn = juce::jlimit (0, 8, c.nNotes);
        for (int j = 0; j < nn; ++j) progNoteData[(size_t) i][(size_t) j] = (int) c.notes[(size_t) j];
        progNoteN[(size_t) i] = nn;
        progData[(size_t) i] = c.pack();
    }
    progLen = n;
    ++progVersion;
    arpSeqDirty = true;
}

void FractalKeysProcessor::setProgression (const std::vector<Chord>& prog)
{
    setProgressionRt (prog);
    apvts.state.setProperty ("prog", progressionString(), nullptr);
}

juce::String FractalKeysProcessor::progressionString() const
{
    juce::StringArray parts;
    for (int i = 0; i < progLen.load(); ++i)
    {
        juce::String t (progData[(size_t) i].load());
        const int nn = juce::jlimit (0, 8, progNoteN[(size_t) i].load());
        if (nn > 0)
        {
            juce::StringArray ns;
            for (int j = 0; j < nn; ++j) ns.add (juce::String (progNoteData[(size_t) i][(size_t) j].load()));
            t << ":" << ns.joinIntoString (".");   // eigene Töne (alte Versionen lesen nur die Zahl davor)
        }
        parts.add (t);
    }
    return parts.joinIntoString (",");
}

juce::String FractalKeysProcessor::progressionToString (const std::vector<Chord>& prog)
{
    juce::StringArray parts;
    for (auto& c : prog)
    {
        juce::String t (c.pack());
        if (c.nNotes > 0)
        {
            juce::StringArray ns;
            for (int j = 0; j < juce::jlimit (0, 8, c.nNotes); ++j) ns.add (juce::String ((int) c.notes[(size_t) j]));
            t << ":" << ns.joinIntoString (".");
        }
        parts.add (t);
    }
    return parts.joinIntoString (",");
}

std::vector<Chord> FractalKeysProcessor::progressionFromString (const juce::String& t)
{
    std::vector<Chord> prog;
    for (auto& tok : juce::StringArray::fromTokens (t, ",", ""))
        if (tok.trim().isNotEmpty())
        {
            auto c = Chord::unpack (tok.getIntValue());
            if (tok.containsChar (':'))
                for (auto& n : juce::StringArray::fromTokens (tok.fromFirstOccurrenceOf (":", false, false), ".", ""))
                    if (n.trim().isNotEmpty() && c.nNotes < 8) c.notes[(size_t) c.nNotes++] = (int8_t) juce::jlimit (0, 127, n.getIntValue());
            prog.push_back (c);
        }
    return prog;
}

psy::harmony::RandomSettings FractalKeysProcessor::chordRandomSettings() const
{
    psy::harmony::RandomSettings rs;
    rs.surprise = value ("progSurprise");
    rs.colour = value ("progColor");
    rs.courage = value ("progCourage");
    const int st = param ("progStyle");
    if (st > 0 && st < (int) psy::harmony::styles().size())
    {
        const auto& s = psy::harmony::styles()[(size_t) st];
        rs.moodPool = s.moods;
        for (int k = 0; k < 6; ++k) rs.methodMul[k] = s.methodMul[(size_t) k];
    }
    return rs;
}

// Neue Folge: Überraschung entscheidet, ob variiert oder ganz neu gebaut wird; die letzten Folgen kommen nicht wieder
std::vector<Chord> FractalKeysProcessor::makeNewProgression (const std::vector<Chord>& current, std::mt19937& rng, juce::String* label)
{
    const auto key = currentKey();
    auto rs = chordRandomSettings();
    std::uniform_real_distribution<float> uni (0.0f, 1.0f);
    std::vector<Chord> best;
    for (int tries = 0; tries < 8; ++tries)
    {
        std::vector<Chord> p;
        int method = -1;
        if (! current.empty() && uni (rng) > rs.surprise * 1.1f)
        {
            p = current;
            const int n = 1 + (int) (uni (rng) * 2.0f);
            for (int k = 0; k < n; ++k) psy::harmony::mutate (p, key, rs.courage, rs.colour, rng);
            if (label != nullptr) *label = juce::String::fromUTF8 ("Variation");
        }
        else
        {
            // gesperrte Akkorde behalten ihren Platz
            p = psy::harmony::generate (key, rs, rng, &method);
            for (size_t i = 0; i < current.size() && i < p.size(); ++i) if (current[i].locked) p[i] = current[i];
            if (label != nullptr) *label = juce::String::fromUTF8 (psy::harmony::methodNames()[(size_t) juce::jlimit (0, 5, method)]);
        }
        psy::harmony::applyComplexity (p, key, value ("progComplex"), rng);   // 0,5 = unverändert
        psy::harmony::shapeTension (p, key, value ("progArc"));               // 0 = unverändert
        best = p;
        const uint32_t h = psy::harmony::progHash (p);
        if (std::find (recentProg.begin(), recentProg.end(), h) == recentProg.end())
        {
            recentProg[(size_t) (recentProgPos++ % (int) recentProg.size())] = h;
            break;
        }
    }
    return best;
}

juce::String FractalKeysProcessor::randomProgression()
{
    juce::String label;
    auto p = makeNewProgression (getProgression(), progRngUi, &label);
    setProgression (p);
    return label;
}

void FractalKeysProcessor::mutateProgression()
{
    auto p = getProgression();
    if (p.empty()) { randomProgression(); return; }
    psy::harmony::mutate (p, currentKey(), value ("progCourage"), value ("progColor"), progRngUi);
    setProgression (p);
}

void FractalKeysProcessor::smartMutateProgression()
{
    auto p = getProgression();
    if (p.empty()) { randomProgression(); return; }
    psy::harmony::smartMutate (p, currentKey(), value ("progMutStr"), value ("progColor"), progRngUi);
    setProgression (p);
}

bool FractalKeysProcessor::applyHarmonyStyle (int style)
{
    // nur bei einem echten Wechsel: ein geladenes Projekt behält die eigenen Regler-Werte
    if ((int) apvts.state.getProperty ("styleApplied", 0) == style) return false;
    apvts.state.setProperty ("styleApplied", style, nullptr);
    if (style <= 0 || style >= (int) psy::harmony::styles().size()) return false;
    const auto& s = psy::harmony::styles()[(size_t) style];
    auto set = [this] (const char* id, float v) { if (auto* p = apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (v)); };
    set ("progColor", s.colour); set ("progCourage", s.courage); set ("progTension", s.tension);
    set ("progComplex", s.complexity); set ("progArc", s.arc); set ("progChaos", s.chaos); set ("progRhyVar", s.rhythmVar);
    set ("progPedal", (float) s.pedal); set ("progRhythm", (float) s.rhythm);
    return true;
}

void FractalKeysProcessor::moodProgression (int mood)
{
    setProgression (psy::harmony::fromMood (currentKey(), mood, value ("progColor"), progRngUi));
}

double FractalKeysProcessor::chordBeats (const Chord& c) const { return psy::harmony::lenToBeats (c.len, chordLenBeats()); }

// Verschiebung (Halbtöne, -5..+6) zum gerade laufenden Akkord – für Melodien, die den Akkorden folgen
int FractalKeysProcessor::chordFollowShift() const
{
    if (! progressionActive() || ! flag ("progFollow")) return 0;
    const int r = progCurrentRoot.load();
    if (r < 0) return 0;
    int d = posMod (r - currentKey().root, 12);
    if (d > 6) d -= 12;
    return d;
}

// Standard-Länge der Akkorde: der stufenlose Chord-Length-Knob (die alte Auswahl ½/1/2 Takte stellt ihn ein)
double FractalKeysProcessor::chordLenBeats() const
{
    return psy::chordplus::knobToBeats (value ("progLenK"));
}

psy::chordplus::LenSettings FractalKeysProcessor::lenSettings() const
{
    psy::chordplus::LenSettings s;
    s.mode = param ("progLenMode");
    s.knobBeats = chordLenBeats();
    s.minStep = param ("progLenMin");
    s.maxStep = param ("progLenMax");
    s.intensity = value ("progLenRand");
    s.quant = param ("progLenQ");
    s.vary = flag ("progLenVary");
    s.seed = progLenSeed.load();
    return s;
}

std::vector<double> FractalKeysProcessor::chordLensForUi (const std::vector<Chord>& prog) const
{
    std::array<double, maxProg> L {};
    const int n = psy::chordplus::computeLens (prog, lenSettings(), progRunning ? progCycleUi.load() : 0, L);
    return std::vector<double> (L.begin(), L.begin() + n);
}

juce::String FractalKeysProcessor::newLenSeed()
{
    progLenSeed = (uint32_t) juce::Random::getSystemRandom().nextInt (0x7fffffff) | 1u;
    apvts.state.setProperty ("progLenSeed", (int) progLenSeed.load(), nullptr);
    return U8 ("Neue Längen (Zufall/Muster) gewürfelt.");
}

juce::StringArray FractalKeysProcessor::diceTargetNames()
{
    return { U8 ("Akkorde"), U8 ("Akkord-Längen"), U8 ("Voicing"), U8 ("Rhythmus"), U8 ("Melodie"), U8 ("Alles") };
}

// RANDOM / MUTATE gezielt auf eine Eigenschaft (gesperrte Akkorde bleiben immer, wie sie sind)
juce::String FractalKeysProcessor::diceTarget (int target, bool mutate)
{
    namespace cp = psy::chordplus;
    auto& rng = progRngUi;
    std::uniform_real_distribution<float> uni (0.0f, 1.0f);
    auto setF = [this] (const char* id, float v) { setParamValue (apvts, id, v); };
    juce::StringArray done;
    const bool all = target == 5;
    if (target == 0 || all)
    {
        if (mutate) mutateProgression(); else randomProgression();
        done.add (U8 ("Akkorde"));
    }
    if (target == 1 || all)
    {
        auto p = getProgression();
        if (! p.empty())
        {
            if (mutate) cp::mutateLenCode (p, chordLenBeats(), rng);
            else cp::randomLenCodes (p, param ("progLenMin"), param ("progLenMax"), rng);
            setProgression (p);
            if (param ("progLenMode") != cp::LPerChord && ! mutate) newLenSeed();
            done.add (U8 ("Längen"));
        }
    }
    if (target == 2 || all)
    {
        if (mutate) setF ("progSpread", juce::jlimit (0.0f, 1.0f, value ("progSpread") + (uni (rng) < 0.5f ? -0.15f : 0.15f)));
        else
        {
            setParamIndex ("progVoicing", (int) (rng() % (uint32_t) cp::NumAllVoicings));
            setF ("progSpread", 0.2f + 0.7f * uni (rng));
        }
        done.add (U8 ("Voicing"));
    }
    if (target == 3 || all)
    {
        // nie den ARP-Rhythmus würfeln (der schaltet den Arpeggiator ein)
        auto pick = [&rng] { int r; do r = (int) (rng() % (uint32_t) psy::harmony::NumClassicRhythms); while (r == psy::harmony::ArpRhythm); return r; };
        int r = param ("progRhythm");
        if (mutate) { r = r + ((rng() & 1u) ? 1 : -1); if (r < 0) r = psy::harmony::NumClassicRhythms - 1; if (r >= psy::harmony::NumClassicRhythms) r = 0; if (r == psy::harmony::ArpRhythm) r = psy::harmony::ArpRhythm + 1; }
        else r = pick();
        setParamIndex ("progRhythm", r);
        done.add (U8 ("Rhythmus"));
    }
    if (target == 4 || all)
    {
        if (mutate)
        {
            setF ("progMelJump", juce::jlimit (0.0f, 1.0f, value ("progMelJump") + (uni (rng) - 0.5f) * 0.4f));
            setF ("progMelDens", juce::jlimit (0.3f, 1.0f, value ("progMelDens") + (uni (rng) - 0.5f) * 0.3f));
            setParamIndex ("progMelDir", (int) (rng() % 5u));
        }
        else
        {
            if (param ("progMelody") == 0) setParamIndex ("progMelody", 1 + (int) (rng() % 2u));
            setParamIndex ("progMelTones", (int) (rng() % 6u));
            setParamIndex ("progMelDir", (int) (rng() % 5u));
            setF ("progMelDens", 0.5f + 0.5f * uni (rng));
            setF ("progMelJump", 0.6f * uni (rng));
            setF ("progMelRhy", 0.5f * uni (rng));
        }
        done.add (U8 ("Melodie"));
    }
    return (mutate ? U8 ("MUTATE: ") : U8 ("RANDOM: ")) + done.joinIntoString (", ") + U8 (" – gesperrte Akkorde bleiben.");
}

juce::String FractalKeysProcessor::chordVariation (int op)
{
    namespace cp = psy::chordplus;
    auto p = getProgression();
    if (p.empty()) return U8 ("Noch keine Akkordfolge.");
    if (cp::freeIdx (p).empty()) return U8 ("Alle Akkorde sind gesperrt – nichts zu verändern.");
    const auto key = currentKey();
    if (op == 0)
    {
        mutateProgression();
        return U8 ("Ein Akkord getauscht.");
    }
    if (op == 1)
    {
        if (! cp::changeAdjacent (p, key, value ("progCourage"), value ("progColor"), progRngUi)) return U8 ("Keine zwei freien Nachbar-Akkorde.");
        setProgression (p);
        return U8 ("Zwei benachbarte Akkorde verändert.");
    }
    const int kind = juce::jlimit (0, 3, op - 2);
    auto alt = cp::alternative (p, key, kind, progRngUi);
    if (alt.size() > (size_t) maxProg) alt.resize ((size_t) maxProg);
    setProgression (alt);
    return U8 (cp::altNames()[(size_t) kind]) + U8 (" – nur freie Akkorde verändert. < > blättert zurück.");
}

// Varianten B/C/D automatisch aus A (A = Original; ist A leer, wird die aktuelle Folge zu A)
juce::String FractalKeysProcessor::makeAltVersions()
{
    namespace cp = psy::chordplus;
    auto a = apvts.state.getProperty ("progVar0").toString();
    if (a.isEmpty())
    {
        a = progressionString();
        if (a.isEmpty()) return U8 ("Noch keine Akkordfolge.");
        apvts.state.setProperty ("progVar0", a, nullptr);
    }
    const auto orig = progressionFromString (a);
    const int kinds[] = { cp::AltHarmonic, cp::AltTension, cp::AltExperimental };
    for (int v = 0; v < 3; ++v)
    {
        auto alt = cp::alternative (orig, currentKey(), kinds[v], progRngUi);
        if (alt.size() > (size_t) maxProg) alt.resize ((size_t) maxProg);
        juce::StringArray parts;
        for (auto& c : alt) parts.add (juce::String (c.pack()));
        apvts.state.setProperty ("progVar" + juce::String (v + 1), parts.joinIntoString (","), nullptr);
    }
    return U8 ("Varianten: A = Original, B = harmonische Variation, C = mehr Spannung, D = experimentell.");
}

// Klang eines Akkords mit Voicing + Spread (für die Voicing-Ansicht), ohne Transponierung
std::vector<int> FractalKeysProcessor::voicingPreview (int idx, float spreadOverride) const
{
    const auto prog = getProgression();
    if (prog.empty()) return {};
    const int i = posMod (idx, (int) prog.size());
    std::vector<int> prev;
    if (i > 0) prev = psy::harmony::voiceLead (prog[(size_t) i - 1], {}, 57);
    auto v = psy::harmony::voiceLead (prog[(size_t) i], prev, 57);
    psy::chordfx::Fx fx;
    const int vs = param ("progVoicing");
    if (vs == psy::chordplus::VSmart) return smartChordNotes (i, 0);
    fx.tension = value ("progTension");
    fx.voicing = vs < psy::chordfx::NumVoicings ? vs : 0;
    auto out = psy::chordfx::apply (v, prog[(size_t) i].root, 0, currentKey(), fx, 0, i);
    return psy::chordplus::postVoicing (out, vs, spreadOverride >= 0.0f ? spreadOverride : value ("progSpread"), prev.empty() ? v : prev, 0, i);
}

MusterSettings FractalKeysProcessor::currentMuster() const
{
    MusterSettings m;
    m.muster = (Muster) param ("arpMuster");
    m.ray = param ("musterRay");
    m.positivePole = flag ("musterPole");
    m.scaleMode = param ("musterMode");
    m.octaves = param ("arpOct");
    m.messiaen = param ("musterMessiaen");
    if (m.muster == Muster::KosmosReise)   // Kosmos-Reise: das Muster des aktuellen Kapitels
    {
        m.muster = (Muster) kzViewMuster.load();
        m.ray = kzViewRay.load();
        m.positivePole = kzViewPole.load();
        m.messiaen = kzViewMessiaen.load();
    }
    return m;
}

bool FractalKeysProcessor::progressionActive() const { return activeModule() == ModChords && (progLen.load() > 0 || progKeyMode() == 2); }
// 26.12.: Tasten-Verhalten der Akkordseite. Ohne Folge ist „Folge spielt“ sinnlos (früher: Stille) – dann ist jede Taste ein Akkord.
int FractalKeysProcessor::progKeyMode() const { const int m = param ("progKeys"); return (m == 0 && progLen.load() == 0) ? 2 : m; }   // Akkorde nur als eigenes Modul

bool FractalKeysProcessor::journeyActive() const { return activeModule() == ModKosmos && param ("arpMuster") == (int) psy::Muster::Reise; }

void FractalKeysProcessor::journeyNewTrip()
{
    if (value ("journeyVar") < 0.05f)
        if (auto* p = apvts.getParameter ("journeyVar")) p->setValueNotifyingHost (p->convertTo0to1 (0.7f));
    journeyDice();
}

juce::String FractalKeysProcessor::journeyName (uint32_t seed)
{
    static const char* stars[] = { "Andromeda", "Orion", "Lyra", "Cygnus", "Vega", "Sirius", "Rigel", "Altair", "Kassiopeia", "Pegasus", "Draco",
                                   "Polaris", "Antares", "Aldebaran", "Beteigeuze", "Deneb", "Capella", "Arktur", "Spica", "Wega", "Plejaden", "Nebula" };
    return juce::String (stars[seed % 22u]) + " " + juce::String ((int) ((seed / 22u) % 9000u) + 1000);
}
// ================= MULTI-GENERATOR-ENGINE =================
bool FractalKeysProcessor::generatorsActive() const { return false; }   // Generatoren-Seite vorerst entfernt (Engine bleibt für später)

psy::gen::Intelligence FractalKeysProcessor::currentIntelligence() const
{
    psy::gen::Intelligence g;
    g.intelligence = value ("gIntel");
    g.creativity = value ("gCrea");
    g.chaos = value ("gChaos");
    g.evolution = value ("gEvo");
    g.density = value ("gDens");
    g.tension = value ("gTension");
    g.space = param ("gSpace");
    return g;
}

psy::gen::Slot FractalKeysProcessor::generatorSlot (int k) const
{
    const juce::String p = "g" + juce::String (k + 1);
    auto f = [&] (const char* suf) { return apvts.getRawParameterValue (p + suf)->load(); };
    auto i = [&] (const char* suf) { return (int) std::lround (f (suf)); };
    psy::gen::Slot s;
    s.on = f ("On") > 0.5f && gRun[(size_t) k].load();
    s.type = psy::gen::centralOrder()[(size_t) juce::jlimit (0, kNumGen - 1, k)];   // jede Karte = ein fester Generator
    s.output = i ("Out");
    const int rate = i ("Rate");
    s.stepBeats = rate == 14 ? juce::jlimit (1.0 / 256.0, 8.0, lastBpm.load() / 60.0 / (double) f ("Hz"))   // frei in Hz
                             : psy::gen::rateBeats (rate);
    s.stepBeats /= psy::gen::multFactor (i ("Mult"));                                                       // 2x = doppelt so schnell
    s.octave = i ("Oct");
    s.velocity = f ("Vel");
    s.density = f ("Dens");
    s.prob = f ("Prob");
    s.creativity = f ("Crea");
    s.chaos = f ("Chaos");
    s.evolution = f ("Evo");
    s.intelligence = f ("Intel");
    s.evoDiv = i ("EvoDiv");
    s.intervalRange = i ("Int");
    s.offsetBeats = 0.25 * i ("Off");
    s.phase = f ("Phase");
    s.gate = f ("Gate");
    s.swing = f ("Swing");
    s.humanize = f ("Hum");
    s.combine = i ("Comb");
    s.seed = gSeed.load() + 7919u * (uint32_t) k;
    return s;
}

std::vector<std::vector<psy::gen::Event>> FractalKeysProcessor::renderGenerators (int rootNote, int pass, bool fromStart) const
{
    std::vector<psy::gen::Slot> slots;
    std::vector<bool> mute, solo;
    for (int k = 0; k < kNumGen; ++k)
    {
        auto s = generatorSlot (k);
        s.pass = fromStart ? pass : std::max (0, pass - gPassBase[(size_t) k].load());   // jede Reise zählt ab ihrem Start / Reset
        slots.push_back (s);
        mute.push_back (flag (("g" + juce::String (k + 1) + "Mute").toRawUTF8()));
        solo.push_back (flag (("g" + juce::String (k + 1) + "Solo").toRawUTF8()));
    }
    return psy::gen::renderAll (rootNote, slots, mute, solo, currentIntelligence(), currentKey());
}

int FractalKeysProcessor::generatorHash() const
{
    // jede Regler-Änderung -> neu rendern (auch während der Wiedergabe); Tempo in Hz hängt am BPM
    uint32_t h = 2166136261u;
    for (auto* v : genParamPtrs) { h ^= (uint32_t) std::lround (v->load() * 1000.0f); h *= 16777619u; }
    h ^= (uint32_t) std::lround (lastBpm.load() * 10.0);
    for (int k = 0; k < kNumGen; ++k) { h ^= (uint32_t) (gRun[(size_t) k].load() ? 1 : 0) + 31u * (uint32_t) gPassBase[(size_t) k].load(); h *= 16777619u; }
    return (int) (h ^ gSeed.load());
}

void FractalKeysProcessor::genNoteOn (int ch, int note, float vel, double lengthSamples, int sample)
{
    ch = juce::jlimit (1, 16, ch);
    if (note < 0 || note > 127) return;
    auto& snd = genSounding[(size_t) ch - 1][(size_t) note];
    if (snd)
    {
        outEvents.push_back ({ sample, 0, juce::MidiMessage::noteOff (ch, note) });
        genOffs.erase (std::remove_if (genOffs.begin(), genOffs.end(), [ch, note] (const GenOff& o) { return o.ch == ch && o.note == note; }), genOffs.end());
    }
    outEvents.push_back ({ sample, 1, juce::MidiMessage::noteOn (ch, note, juce::jlimit (0.01f, 1.0f, vel)) });
    snd = true;
    genOffs.push_back ({ ch, note, sampleClock + sample + std::max<int64_t> (1, (int64_t) lengthSamples) });
}

void FractalKeysProcessor::emitGenOffs (int fromSample, int toSample)
{
    for (auto it = genOffs.begin(); it != genOffs.end();)
    {
        const int64_t rel = it->time - sampleClock;
        if (rel < toSample)
        {
            const int sm = (int) juce::jlimit<int64_t> (fromSample, std::max (fromSample, toSample - 1), rel);
            outEvents.push_back ({ sm, 0, juce::MidiMessage::noteOff (it->ch, it->note) });
            genSounding[(size_t) it->ch - 1][(size_t) it->note] = false;
            it = genOffs.erase (it);
        }
        else ++it;
    }
}

void FractalKeysProcessor::genAllOff (int sample)
{
    for (int c = 0; c < 16; ++c)
        for (int n = 0; n < 128; ++n)
            if (genSounding[(size_t) c][(size_t) n]) { outEvents.push_back ({ sample, 0, juce::MidiMessage::noteOff (c + 1, n) }); genSounding[(size_t) c][(size_t) n] = false; }
    genOffs.clear();
    gRunning = false;
}

void FractalKeysProcessor::runGenerators (double beatFrom, double beatTo, int sampleFrom, double spb, bool hostPlaying)
{
    const int sampleTo = sampleFrom + (int) std::lround ((beatTo - beatFrom) * spb);
    emitGenOffs (sampleFrom, sampleTo);
    const auto& keys = activeKeys();
    int root = -1;
    if (! keys.empty()) root = inputRootNote (keys);
    else if (flag ("gAuto") && hostPlaying) root = 60 + currentKey().root + (baseOctave() - 3) * 12;
    if (root < 0) { gRunning = false; gPlayPos = -1.0; gPass = 0; gPassUi = 0; for (auto& b : gPassBase) b = 0; return; }

    constexpr double cycle = 16.0;
    auto rebuild = [this] (int r, int pass)
    {
        gEvents = renderGenerators (r, pass);
        gHash = generatorHash();
        for (auto& nx : gNext) nx = 0;
        publishGenView (r);
    };
    if (! gRunning || root != gRoot)
    {
        gRoot = root;
        gPass = 0;
        rebuild (root, 0);
        gRunning = true;
        // DAW-Sync: Zyklus am 4-Takt-Raster des Songs; Free Running: ab dem Tastendruck
        gCycleStart = hostPlaying ? std::floor (beatFrom / cycle + 1e-9) * cycle : beatFrom;
        for (int k = 0; k < kNumGen; ++k)
        {
            gNext[(size_t) k] = 0;
            while (gNext[(size_t) k] < gEvents[(size_t) k].size() && gCycleStart + gEvents[(size_t) k][gNext[(size_t) k]].start < beatFrom - 1e-9) ++gNext[(size_t) k];
        }
    }
    else if (generatorHash() != gHash)
    {
        // Regler während der Wiedergabe geändert: neu rendern, Position bleibt
        rebuild (root, gPass);
        for (int k = 0; k < kNumGen; ++k)
            while (gNext[(size_t) k] < gEvents[(size_t) k].size() && gCycleStart + gEvents[(size_t) k][gNext[(size_t) k]].start < beatFrom - 1e-9) ++gNext[(size_t) k];
    }
    if (gCycleStart > beatTo + cycle || gCycleStart + 2.0 * cycle < beatFrom)
    {
        // Sprung im Song (Loop/Locator): ab der neuen Position weiter, ohne nachzuholen
        gCycleStart = std::floor (beatFrom / cycle) * cycle;
        for (int k = 0; k < kNumGen; ++k)
        {
            gNext[(size_t) k] = 0;
            while (gNext[(size_t) k] < gEvents[(size_t) k].size() && gCycleStart + gEvents[(size_t) k][gNext[(size_t) k]].start < beatFrom - 1e-9) ++gNext[(size_t) k];
        }
    }

    int guard = 0;
    while (guard++ < 8)
    {
        bool cycleDone = true;
        for (int k = 0; k < kNumGen; ++k)
        {
            const juce::String p = "g" + juce::String (k + 1);
            const int ch = (int) std::lround (apvts.getRawParameterValue (p + "Ch")->load());
            auto& ev = gEvents[(size_t) k];
            auto& nx = gNext[(size_t) k];
            while (nx < ev.size())
            {
                const auto& e = ev[nx];
                const double at = gCycleStart + e.start;
                if (at >= beatTo) break;
                int smp = sampleFrom + (int) std::lround ((std::max (at, beatFrom) - beatFrom) * spb);
                smp = juce::jlimit (sampleFrom, std::max (sampleFrom, sampleTo - 1), smp);
                // LFO-Modulation: Dichte (negativ = ausdünnen), Oktave, Velocity, Notenlänge
                const bool thinned = modDens < -0.001f && lfoThinRng.nextFloat() < -modDens;
                if (! thinned)
                {
                    const int octShift = (int) std::lround (juce::jlimit (-2.0f, 2.0f, modOct * 2.0f));
                    const float v = juce::jlimit (0.02f, 1.0f, e.vel * (1.0f + modVel));
                    const double len = e.length * std::max (0.1, 1.0 + 0.9 * (double) modLen);
                    for (int note : e.notes) genNoteOn (ch, note + 12 * octShift, v, len * spb, smp);
                    // Phase 6: Akkord-Ebene der Generator-Zentrale (nur bei Einzeltönen, nur zusätzliche Töne)
                    if (e.notes.size() == 1)
                    {
                        const auto ls = chordLayerSettings (LayerZentrale);
                        if (psy::chordlayer::shouldLayer (ls, e.start))
                        {
                            const int base = e.notes.front() + 12 * octShift;
                            const int c1 = juce::jlimit (1, 16, ch);
                            for (int n : psy::chordlayer::addedNotes (currentKey(), base, ls))
                                if (! genSounding[(size_t) c1 - 1][(size_t) n]) genNoteOn (ch, n, v * 0.8f, len * spb, smp);
                        }
                    }
                }
                ++nx;
            }
            if (nx < ev.size()) cycleDone = false;
        }
        if (! cycleDone || gCycleStart + cycle > beatTo) break;
        gCycleStart += cycle;          // nächster Durchlauf: Evolution
        rebuild (root, ++gPass);
    }
    gPlayPos = std::fmod (std::max (0.0, beatFrom - gCycleStart), cycle);
    gPassUi = gPass;
}

void FractalKeysProcessor::publishGenView (int root)
{
    GenView v;
    v.events = gEvents;
    v.root = root;
    const juce::SpinLock::ScopedLockType sl (gLock);
    gView = std::move (v);
}

void FractalKeysProcessor::genStart (int k)
{
    if (k < 0 || k >= kNumGen) return;
    gPassBase[(size_t) k] = gPass;   // die Reise beginnt jetzt von vorn
    gRun[(size_t) k] = true;
    if (auto* prm = apvts.getParameter ("g" + juce::String (k + 1) + "On")) prm->setValueNotifyingHost (1.0f);
}

void FractalKeysProcessor::genStop (int k)
{
    if (k < 0 || k >= kNumGen) return;
    gRun[(size_t) k] = false;
}

void FractalKeysProcessor::genReset (int k)
{
    if (k < 0 || k >= kNumGen) return;
    gPassBase[(size_t) k] = gPass;   // zurück zum Ausgangsmotiv (Abschnitt A)
}

// ---- A/B-Vergleich: A = gemerktes Motiv, B = Variation; Variationen-Liste zum Durchblättern ----
juce::String FractalKeysProcessor::abStatus() const
{
    juce::String t = abOnB ? "B" : "A";
    if (! abVariations.empty()) t << U8 ("  ·  Variation ") << juce::String (abIndex + 1) << "/" << juce::String ((int) abVariations.size());
    return t;
}

juce::String FractalKeysProcessor::abNewVariation()
{
    if (abSeedOrig.load() == 0) abSeedOrig = gSeed.load();
    if (! abOnB) abSeedA = gSeed.load();
    const uint32_t v = (uint32_t) juce::Random::getSystemRandom().nextInt (0x7fffffff) + 1u;
    abVariations.push_back (v);
    if (abVariations.size() > 16) abVariations.erase (abVariations.begin());
    abIndex = (int) abVariations.size() - 1;
    gSeed = v;
    abOnB = true;
    return U8 ("Neue Variation (B) – mit A/B vergleichen, ÜBERNEHMEN oder VERWERFEN.");
}

juce::String FractalKeysProcessor::abToggle()
{
    if (abVariations.empty()) return U8 ("Erst eine Variation erzeugen.");
    abOnB = ! abOnB;
    gSeed = abOnB ? abVariations[(size_t) juce::jlimit (0, (int) abVariations.size() - 1, abIndex)] : abSeedA.load();
    return abOnB ? U8 ("B: Variation") : U8 ("A: gemerktes Motiv");
}

juce::String FractalKeysProcessor::abAccept()
{
    abSeedA = gSeed.load();
    abOnB = false;
    apvts.state.setProperty ("gSeed", (int) gSeed.load(), nullptr);
    return U8 ("Variation übernommen – sie ist jetzt A.");
}

juce::String FractalKeysProcessor::abDiscard()
{
    if (abSeedA.load() != 0) gSeed = abSeedA.load();
    abOnB = false;
    return U8 ("Variation verworfen – zurück zu A.");
}

juce::String FractalKeysProcessor::abOriginal()
{
    if (abSeedOrig.load() == 0) return U8 ("Das ist schon das Ausgangsmotiv.");
    gSeed = abSeedOrig.load();
    abSeedA = gSeed.load();
    abOnB = false;
    return U8 ("Ausgangsmotiv wiederhergestellt.");
}

juce::String FractalKeysProcessor::abStep (int dir)
{
    if (abVariations.empty()) return abNewVariation();
    abIndex = juce::jlimit (0, (int) abVariations.size() - 1, abIndex + dir);
    if (! abOnB) abSeedA = gSeed.load();
    gSeed = abVariations[(size_t) abIndex];
    abOnB = true;
    return U8 ("Variation ") + juce::String (abIndex + 1) + "/" + juce::String ((int) abVariations.size());
}

void FractalKeysProcessor::generatorsDice()
{
    gSeed = (uint32_t) juce::Random::getSystemRandom().nextInt (0x7fffffff) + 1u;
    apvts.state.setProperty ("gSeed", (int) gSeed.load(), nullptr);
}

bool FractalKeysProcessor::helixActive() const
{
    return activeModule() == ModKosmos && param ("arpMuster") == (int) psy::Muster::Helix && param ("helixMode") != psy::helix::Spiral;
}

psy::helix::Settings FractalKeysProcessor::currentHelixSettings() const
{
    psy::helix::Settings s;
    s.mode = param ("helixMode");
    s.direction = param ("helixDir");
    s.octRange = param ("helixOct");
    s.interval = param ("helixInt");
    s.noteProb = value ("helixProb");
    s.repetition = value ("helixRep");
    s.density = value ("helixDens");
    s.stepBeats = rateToBeats (param ("helixRate"));
    s.gate = value ("helixGate");
    s.swing = value ("helixSwing");
    s.velCurve = value ("helixVel");
    s.rhythmProb = value ("helixRProb");
    s.stepBeatsB = rateToBeats (param ("helixRateB"));
    s.octA = param ("helixOctA");
    s.octB = param ("helixOctB");
    s.intervalB = param ("helixIntB");
    s.seed = hSeed.load();
    return s;
}

// Export / Ansicht: ein Zyklus (4 Takte) ab dem Grundton der Tonart
std::vector<psy::helix::Event> FractalKeysProcessor::renderHelix() const
{
    return psy::helix::render (60 + currentKey().root + (baseOctave() - 3) * 12, currentHelixSettings(), currentKey());
}

// Helix live: gehaltene Taste = Grundton, jeder Zyklus windet sich neu weiter
void FractalKeysProcessor::runHelix (double beatFrom, double beatTo, int sampleFrom, double spb, int channel)
{
    const auto& keys = activeKeys();
    if (keys.empty()) { hRunning = false; hPlaying = -1; journeyNotes.clear(); return; }
    const int sampleTo = sampleFrom + (int) std::lround ((beatTo - beatFrom) * spb);
    auto build = [this] (int pass)
    {
        auto st = currentHelixSettings();
        st.pass = pass;
        hEvents = psy::helix::render (hRoot, st, currentKey());
        hHash = helixHash();
        publishHelixView();
    };
    if (! hRunning)
    {
        hRoot = inputRootNote (keys);
        hPass = 0;
        build (0);
        hRunning = true;
        hStart = beatFrom;
        hNext = 0;
    }
    else if (helixHash() != hHash)
    {
        // Regler gedreht: neuer Zyklus ab der aktuellen Stelle
        build (hPass);
        hNext = 0;
        while (hNext < hEvents.size() && hStart + hEvents[hNext].start < beatFrom) ++hNext;
    }
    if (hStart > beatTo + 16.0 || hStart + 16.0 < beatFrom - 16.0) { hStart = beatFrom; hNext = 0; }
    int vMin = param ("velMin"), vMax = param ("velMax");
    if (vMin > vMax) std::swap (vMin, vMax);
    const bool arp = arpEngaged();
    int guard = 0;
    while (guard++ < 512)
    {
        if (hNext >= hEvents.size())
        {
            if (hStart + 16.0 > beatTo) break;
            hStart += 16.0;          // nächster Zyklus: die Helix windet sich weiter
            build (++hPass);
            hNext = 0;
            if (hEvents.empty()) break;
            continue;
        }
        const auto& e = hEvents[hNext];
        const double at = hStart + e.start;
        if (at >= beatTo) break;
        int smp = sampleFrom + (int) std::lround ((std::max (at, beatFrom) - beatFrom) * spb);
        smp = juce::jlimit (sampleFrom, std::max (sampleFrom, sampleTo - 1), smp);
        const float v = ((float) vMin + e.vel * (float) (vMax - vMin)) / 127.0f;
        if (arp) { journeyNotes = { e.note }; arpSeqDirty = true; }
        else if (e.ratchet > 1)
            for (int k = 0; k < e.ratchet; ++k)
                pendingOns.push_back ({ e.note, v * (k == 0 ? 1.0f : 0.8f), e.length / e.ratchet * 0.8 * spb,
                                        sampleClock + smp + (int64_t) (k * e.length / e.ratchet * spb) });
        else
        {
            seqNoteOn (e.note, v, e.length * spb, smp, channel);
            // Phase 6: Akkord-Ebene der Helix (nur zusätzliche Töne)
            const auto ls = chordLayerSettings (LayerHelix);
            if (psy::chordlayer::shouldLayer (ls, e.start))
            {
                const int keepLast = lastOutputNote.load();
                for (int n : psy::chordlayer::addedNotes (currentKey(), e.note, ls))
                    if (! seqSounding[(size_t) n]) seqNoteOn (n, v * 0.8f, e.length * spb, smp, channel);
                lastOutputNote = keepLast;
            }
        }
        hPlaying = (int) hNext;
        ++hNext;
    }
}

// ================= KOSMOS-SPIELER =================
bool FractalKeysProcessor::kosmosActive() const
{
    return activeModule() == ModKosmos && ! journeyActive() && ! helixActive();
}

bool FractalKeysProcessor::geometryActive() const { return param ("arpMuster") == (int) Muster::Geometrie; }

psy::geo::Settings FractalKeysProcessor::currentGeoSettings() const
{
    psy::geo::Settings g;
    g.form = param ("geoForm");
    g.rotation = value ("geoRot");
    g.expand = value ("geoExp");
    g.distort = value ("geoDist");
    g.symmetry = param ("geoSym") + 1;
    g.complexity = value ("geoCplx");
    g.evolution = value ("geoEvo");
    g.chaos = value ("mzChaos");
    g.density = value ("mzDens");
    g.octaves = juce::jlimit (1, 4, param ("mzOct"));
    g.length = param ("mzLen");
    return g;
}

std::vector<int> FractalKeysProcessor::kosmosPool (const std::vector<HeldKey>& keys) const
{
    int root = inputRootNote (keys);
    if (root < 0) return {};
    root = juce::jlimit (0, 127, root + chordFollowShift());           // folgt der Akkordfolge
    auto ms = currentMuster();
    ms.octaves = param ("mzOct");
    const auto key = currentKey();
    if (ms.muster == Muster::KosmosReise)
    {
        ms.muster = (Muster) kzViewMuster.load();
        ms.ray = kzViewRay.load();
        ms.positivePole = kzViewPole.load();
        ms.messiaen = kzViewMessiaen.load();
        if (ms.muster == Muster::Helix) { MusterSettings h = ms; return musterSequence (root, h, key); }
    }
    if (ms.muster != Muster::Klassisch) return musterSequence (root, ms, key);
    // Klassisch: gehaltene Töne – bei nur einer Taste wird daraus eine Terzschichtung in deiner Skala
    std::vector<int> pool;
    for (auto& k : keys) pool.push_back (k.inNote);
    std::sort (pool.begin(), pool.end());
    pool.erase (std::unique (pool.begin(), pool.end()), pool.end());
    if (pool.size() < 3)
    {
        const int d0 = key.nearestDegree (root);
        for (int k = 0; k < 4 * ms.octaves; ++k) pool.push_back (key.degreeToNote (d0 + 2 * k));
        if (keys.size() == 1) pool.front() = root;
    }
    else
        for (int o = 1; o < ms.octaves; ++o)
            for (auto& k : keys) pool.push_back (k.inNote + 12 * o);
    for (auto& n : pool) n = juce::jlimit (0, 127, n);
    return pool;
}

int FractalKeysProcessor::kosmosHash (const std::vector<int>& pool) const
{
    int h = 23;
    for (int n : pool) h = (int) ((uint32_t) h * 31u + (uint32_t) (n));
    for (auto* id : { "mzDir", "mzFig", "mzRhy", "mzLen" }) h = (int) ((uint32_t) h * 31u + (uint32_t) (param (id)));
    for (auto* id : { "mzChaos", "mzEvo", "mzDens" }) h = (int) ((uint32_t) h * 31u + (uint32_t) (juce::roundToInt (value (id) * 100.0f)));
    if (geometryActive())
    {
        for (auto* id : { "geoForm", "geoSym", "mzOct", "scale", "root" }) h = (int) ((uint32_t) h * 31u + (uint32_t) (param (id)));
        for (auto* id : { "geoRot", "geoExp", "geoDist", "geoCplx", "geoEvo" }) h = (int) ((uint32_t) h * 31u + (uint32_t) (juce::roundToInt (value (id) * 200.0f)));
    }
    return h ^ (int) kzSeed.load();
}

psy::chordlayer::Settings FractalKeysProcessor::chordLayerSettings (int target) const
{
    const juce::String pre (layerPrefix (target));
    psy::chordlayer::Settings s;
    s.on = apvts.getRawParameterValue (pre + "On")->load() > 0.5f;
    s.type = (int) std::lround (apvts.getRawParameterValue (pre + "Type")->load());
    s.density = (int) std::lround (apvts.getRawParameterValue (pre + "Dens")->load());
    s.position = (int) std::lround (apvts.getRawParameterValue (pre + "Pos")->load());
    return s;
}

void FractalKeysProcessor::kosmosDice()
{
    kzSeed = (uint32_t) juce::Random::getSystemRandom().nextInt (0x7fffffff) + 1u;
    apvts.state.setProperty ("kzSeed", (int) kzSeed.load(), nullptr);
}

void FractalKeysProcessor::runKosmos (double beatFrom, double beatTo, int sampleFrom, double spb, int channel)
{
    const auto& keys = activeKeys();
    if (keys.empty()) { kzRunning = false; return; }
    const bool reise = param ("arpMuster") == (int) Muster::KosmosReise;
    if (! kzRunning) { kzReiseStart = beatFrom; kzChapter = -1; }
    // Kosmos-Reise: alle Muster wandern endlos, jedes Kapitel mit eigener Richtung/Figur/Rhythmus und Spannungsbogen
    int rateIdx = param ("mzRate");
    float dens = value ("mzDens"), chaos = value ("mzChaos");
    int dir = param ("mzDir"), fig = param ("mzFig"), rhy = param ("mzRhy");
    if (reise)
    {
        static const double chBeats[] = { 4.0, 8.0, 16.0, 32.0 };
        const double cb = chBeats[juce::jlimit (0, 3, param ("mrBars"))];
        const int chapter = (int) std::floor ((beatFrom - kzReiseStart) / cb + 1e-9);
        const uint32_t seed = kzSeed.load();
        const uint32_t h = psy::voices::hash32 (seed * 977u + (uint32_t) chapter * 7919u + 3u);
        // Muster-Reihenfolge: jede Runde aus 5 Kapiteln neu gemischt
        static const Muster all[] = { Muster::Stern, Muster::Torus, Muster::Helix, Muster::Coltrane, Muster::Messiaen };
        int perm[5] = { 0, 1, 2, 3, 4 };
        std::mt19937 pr (seed + (uint32_t) (chapter / 5) * 31u);
        std::shuffle (perm, perm + 5, pr);
        if (chapter != kzChapter)
        {
            kzChapter = chapter;
            kzViewMuster = (int) all[perm[posMod (chapter, 5)]];
            kzViewRay = 1 + (int) (h % 7u);
            kzViewPole = ((h >> 4) & 1u) == 0;
            kzViewMessiaen = (int) ((h >> 7) % 3u);
            kzRunning = false;                                      // neues Kapitel: Raster neu ansetzen
        }
        static const int rhyPick[] = { 0, 1, 2, 4, 5, 6 };
        dir = (int) ((h >> 9) % 7u); fig = (int) ((h >> 12) % 7u); rhy = rhyPick[(h >> 15) % 6u];
        const float arc = value ("mrArc");
        const float inten = psy::journey::arcIntensity (chapter);
        if (arc > 0.5f && inten >= 0.85f) rateIdx = std::max (0, rateIdx - 2);       // Höhepunkt: schneller
        if (arc > 0.3f && inten < 0.31f) rateIdx = std::min (9, rateIdx + 2);        // Breakdown: langsamer
        dens = juce::jlimit (0.1f, 1.0f, dens * (1.0f - arc * (1.0f - inten) * 0.6f));
        chaos = juce::jlimit (0.0f, 1.0f, chaos + arc * (inten - 0.5f) * 0.4f);
        kzChapterUi = chapter;
    }
    const double L = kosmosRateBeats (rateIdx);
    const auto pool = kosmosPool (keys);
    if (pool.empty()) return;
    const int len = param ("mzLen");
    const float vary = value ("mzVary");
    auto build = [&] (int cycle)
    {
        psy::kosmos::Settings st;
        st.direction = dir; st.figure = fig; st.rhythm = rhy;
        // Varianten über die Zeit: alle 4 Durchläufe eine andere Richtung/Figur (und zurück)
        if (vary > 0.001f && ! reise)
        {
            const uint32_t hv = psy::voices::hash32 (kzSeed.load() + (uint32_t) (cycle / 4) * 2654435761u);
            if ((cycle / 4) % 3 != 0 && psy::voices::unit (hv) < vary)
            {
                st.direction = (int) ((hv >> 8) % 7u);
                if (psy::voices::unit (hv ^ 0x55u) < vary) st.figure = (int) ((hv >> 16) % 7u);
            }
        }
        st.length = len; st.chaos = chaos; st.evolution = value ("mzEvo");
        st.density = dens; st.gate = value ("mzGate");
        if (geometryActive())
            kzSteps = psy::geo::build (pool.front(), currentKey(), currentGeoSettings(), cycle, kzSeed.load());
        else
            kzSteps = psy::kosmos::build (pool, st, cycle, kzSeed.load() + (uint32_t) std::max (0, kzChapter) * 101u);
        kzCycle = cycle;
        kzHash = kosmosHash (pool) ^ (dir * 7 + fig * 31 + rhy * 131 + rateIdx * 523);
    };
    if (! kzRunning)
    {
        kzRunning = true;
        kzStart = reise ? std::ceil (beatFrom / L - 1e-7) * L : beatFrom;
        kzIdx = 0;
        build (0);
    }
    if (beatFrom < kzStart - 1e-6 || kzStart + (double) kzIdx * L < beatFrom - 4.0 * L)   // Sprung im Host
    {
        kzIdx = std::max<int64_t> (0, (int64_t) std::ceil ((beatFrom - kzStart) / L - 1e-7));
        if (beatFrom < kzStart) { kzStart = beatFrom; kzIdx = 0; }
    }
    int vMin = param ("velMin"), vMax = param ("velMax");
    if (vMin > vMax) std::swap (vMin, vMax);
    const double swingBeats = (double) value ("mzSwing") * L;
    const int sampleTo = sampleFrom + (int) std::lround ((beatTo - beatFrom) * spb);
    int guard = 0;
    while (guard++ < 1024)
    {
        const int cycle = (int) (kzIdx / len);
        if (cycle != kzCycle || (kosmosHash (pool) ^ (dir * 7 + fig * 31 + rhy * 131 + rateIdx * 523)) != kzHash) build (cycle);
        const double at = kzStart + (double) kzIdx * L + ((kzIdx & 1) ? swingBeats : 0.0);
        if (at >= beatTo) break;
        const auto& st = kzSteps[(size_t) (kzIdx % len) % kzSteps.size()];
        kzStepUi = (int) (kzIdx % len);
        kzCycleUi = cycle;
        ++kzIdx;
        if (at < beatFrom - 1e-7 || st.note < 0) continue;
        int smp = sampleFrom + (int) std::lround ((at - beatFrom) * spb);
        smp = juce::jlimit (sampleFrom, std::max (sampleFrom, sampleTo - 1), smp);
        const float v = ((float) vMin + st.vel * (float) (vMax - vMin)) / 127.0f;
        const double gateSmp = std::max (0.02, L * (double) value ("mzGate")) * spb;
        seqNoteOn (st.note, v, gateSmp, smp, channel);
        if (st.note2 >= 0 && st.note2 != st.note)
            seqNoteOn (st.note2, ((float) vMin + st.vel2 * (float) (vMax - vMin)) / 127.0f, gateSmp, smp, channel);
        // Phase 6: Akkord-Ebene (nur zusätzliche Töne; Melodie, Rhythmus und Längen bleiben)
        {
            const int mu = param ("arpMuster");
            const int lt = mu == (int) Muster::Stern ? LayerStern : mu == (int) Muster::Torus ? LayerTorus : mu == (int) Muster::Geometrie ? LayerGeo : -1;
            if (lt >= 0)
            {
                const auto ls = chordLayerSettings (lt);
                if (psy::chordlayer::shouldLayer (ls, at - kzStart))
                {
                    const int keepLast = lastOutputNote.load();
                    for (int n : psy::chordlayer::addedNotes (currentKey(), st.note, ls))
                        if (! seqSounding[(size_t) n]) seqNoteOn (n, v * 0.8f, gateSmp, smp, channel);
                    lastOutputNote = keepLast;
                }
            }
        }
    }
}

int FractalKeysProcessor::helixHash() const
{
    int h = 17;
    for (auto* id : { "helixMode", "helixDir", "helixOct", "helixInt", "helixRate", "helixRateB", "helixOctA", "helixOctB", "helixIntB", "scale", "root" })
        h = (int) ((uint32_t) h * 31u + (uint32_t) (param (id)));
    for (auto* id : { "helixProb", "helixRep", "helixDens", "helixGate", "helixSwing", "helixVel", "helixRProb" })
        h = (int) ((uint32_t) h * 31u + (uint32_t) (juce::roundToInt (value (id) * 100.0f)));
    return h ^ (int) hSeed.load();
}

void FractalKeysProcessor::publishHelixView()
{
    HelixView v;
    v.events = hEvents;
    v.root = hRoot;
    const juce::SpinLock::ScopedLockType sl (hLock);
    hView = std::move (v);
}

void FractalKeysProcessor::helixDice()
{
    hSeed = (uint32_t) juce::Random::getSystemRandom().nextInt (0x7fffffff) + 1u;
    apvts.state.setProperty ("hSeed", (int) hSeed.load(), nullptr);   // Preset/Projekt merkt sich die Helix
}

psy::journey::Settings FractalKeysProcessor::currentJourneySettings() const
{
    psy::journey::Settings s;
    static const double rates[] = { 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };
    const int r = param ("journeyRate");
    if (r >= 6) s.stepBeats = juce::jlimit (0.03, 8.0, value ("journeyMs") / 1000.0 * lastBpm.load() / 60.0);
    else s.stepBeats = rates[juce::jlimit (0, 5, r)];
    static const int bars[] = { 0, 1, 2, 4, 8 };
    s.barsPerChapter = bars[juce::jlimit (0, 4, param ("journeyBars"))];
    s.chapterMask = 0;
    for (int c = 0; c < psy::journey::classicChapters; ++c)   // Original-Reise: Kapitel 1–7
        if (flag (("jCh" + juce::String (c)).toRawUTF8())) s.chapterMask |= 1u << c;
    s.softCluster = flag ("journeySoft");
    s.scaleMode = param ("musterMode");
    s.chaos = value ("journeyChaos");
    s.seed = jSeed.load();
    // Reise 2.0 (Vielfalt/Bogen/Leitmotiv/endlos): freiwillige Variations-Schicht. Alle Regler 0 und „Endlos“ aus
    // = exakt der Original-Klang der Stern-Reise (Standard; per Test belegt)
    s.variety = value ("journeyVar");
    s.arc = value ("journeyArc");
    s.motif = value ("journeyMotif");
    s.endless = flag ("journeyEndless");
    return s;
}

void FractalKeysProcessor::journeyDice()
{
    jSeed = (uint32_t) juce::Random::getSystemRandom().nextInt (0x7fffffff) + 1u;
    apvts.state.setProperty ("jSeed", (int) jSeed.load(), nullptr);
    jRebuild = true;
}

std::vector<NoteEvent> FractalKeysProcessor::renderJourney() const
{
    std::vector<NoteEvent> out;
    const auto ev = psy::journey::build (60 + currentKey().root + 12 * param ("journeyOct") + (baseOctave() - 3) * 12,
                                         currentJourneySettings(), currentKey());
    int vMin = param ("velMin"), vMax = param ("velMax");
    if (vMin > vMax) std::swap (vMin, vMax);
    const auto ls = chordLayerSettings (LayerReise);   // Akkord-Ebene auch im Export
    for (auto& e : ev)
    {
        const float v = ((float) vMin + e.velocity * (float) (vMax - vMin)) / 127.0f;
        for (int n : e.notes)
            out.push_back ({ e.start, e.length * 0.95, n, v });
        if (e.notes.size() == 1 && psy::chordlayer::shouldLayer (ls, e.start))
            for (int n : psy::chordlayer::addedNotes (currentKey(), e.notes[0], ls))
                out.push_back ({ e.start, e.length * 0.95, n, v * 0.8f });
    }
    return out;
}

// Stern-Reise live: gehaltene Taste = Grundton, die Kapitel laufen nacheinander und dann von vorn
void FractalKeysProcessor::runJourney (double beatFrom, double beatTo, int sampleFrom, double spb, int channel)
{
    const auto& keys = activeKeys();
    if (keys.empty()) { jRunning = false; jChapter = -1; jMask = 0; journeyNotes.clear(); return; }
    const int sampleTo = sampleFrom + (int) std::lround ((beatTo - beatFrom) * spb);
    auto buildEvents = [this] (int pass)
    {
        auto st = currentJourneySettings();
        st.pass = pass;
        if (st.endless && pass > 0) st.chaos = std::max (st.chaos, std::min (0.45f, 0.12f + 0.04f * (float) pass));   // endlos: entwickelt sich weiter
        jEvents = psy::journey::build (jRootNote, st, currentKey());
        jTotal = psy::journey::totalLength (jEvents);
        int nOrder = 0, last = -1;
        for (auto& ev : jEvents)
            if (ev.chapter != last && nOrder < 16) { jOrder[(size_t) nOrder++] = ev.chapter; last = ev.chapter; }
        jOrderCount = nOrder;
        jLastChaos = st.chaos;
    };
    if (! jRunning)
    {
        jRootNote = inputRootNote (keys) + 12 * param ("journeyOct");
        jPass = 0;
        jRebuild = false;
        buildEvents (0);
        if (jEvents.empty() || jTotal <= 0.0) return;
        jRunning = true;
        jStartBeat = beatFrom;
        jNext = 0;
    }
    else if (jRebuild.exchange (false) || std::abs (value ("journeyChaos") - jLastChaos) > 0.005f)
    {
        // NEU WÜRFELN bzw. Chaos-Regler gedreht: neue Melodie, Position im Ablauf bleibt
        buildEvents (jPass);
        if (jEvents.empty() || jTotal <= 0.0) { jRunning = false; return; }
        jNext = 0;
        while (jNext < jEvents.size() && jStartBeat + jEvents[jNext].start < beatFrom) ++jNext;
    }
    if (jStartBeat > beatTo + 8.0 || jStartBeat + jTotal < beatFrom - 8.0) { jStartBeat = beatFrom; jNext = 0; }
    int vMin = param ("velMin"), vMax = param ("velMax");
    if (vMin > vMax) std::swap (vMin, vMax);
    const float held = keys.back().velocity;
    const bool hold = false;   // Reise 2.0 vorerst aus
    const int follow = chordFollowShift();
    // WARP: sofort (ab dem nächsten Schlag) ins nächste Kapitel
    if (jWarpReq.exchange (false) && ! jEvents.empty())
    {
        const int cur = jNext > 0 ? jEvents[jNext - 1].chapter : jEvents[0].chapter;
        size_t k = jNext;
        while (k < jEvents.size() && jEvents[k].chapter == cur) ++k;
        const double target = std::ceil (beatFrom - 1e-9);
        if (k < jEvents.size()) { jStartBeat = target - jEvents[k].start; jNext = k; }
        else { jStartBeat = target - jTotal; jNext = jEvents.size(); }
        jChapter = -1;
    }
    int guard = 0;
    while (guard++ < 256)
    {
        // Kapitel halten: am Ende des Kapitels an seinen Anfang zurück
        if (hold && jChapter >= 0 && ! jEvents.empty() && (jNext >= jEvents.size() || jEvents[jNext].chapter != jChapter))
        {
            size_t k0 = jNext > 0 ? jNext - 1 : 0;
            while (k0 > 0 && jEvents[k0 - 1].chapter == jChapter) --k0;
            if (k0 < jEvents.size() && jEvents[k0].chapter == jChapter)
            {
                const double endT = jNext < jEvents.size() ? jEvents[jNext].start : jTotal;
                jStartBeat += endT - jEvents[k0].start;
                jNext = k0;
            }
        }
        if (jNext >= jEvents.size())
        {
            jStartBeat += jTotal;
            jNext = 0;
            // Entwickeln: jeder Durchlauf ein Stück anders (mit Chaos) – endlos: immer
            if (flag ("journeyEvolve") && value ("journeyChaos") > 0.001f)
            {
                buildEvents (++jPass);
                if (jEvents.empty() || jTotal <= 0.0) { jRunning = false; break; }
            }
        }
        const auto& e = jEvents[jNext];
        const double at = jStartBeat + e.start;
        if (at >= beatTo) break;
        int smp = sampleFrom + (int) std::lround ((std::max (at, beatFrom) - beatFrom) * spb);
        smp = juce::jlimit (sampleFrom, std::max (sampleFrom, sampleTo - 1), smp);
        const float v = ((float) vMin + e.velocity * (float) (vMax - vMin)) / 127.0f * juce::jlimit (0.6f, 1.0f, 0.6f + 0.4f * held);
        int mask = 0;
        const bool arp = arpEngaged();
        std::vector<int> notes = e.notes;
        for (auto& n : notes) n = juce::jlimit (0, 127, n + follow);          // folgt dem Akkord
        for (int n : notes)
        {
            if (! arp) seqNoteOn (n, v, e.length * (e.cluster ? 0.98 : 0.9) * spb, smp, channel);
            mask |= 1 << psy::posMod (n, 12);
        }
        // Akkord-Ebene der Stern-Reise (nur zu Einzeltönen, nur zusätzliche Töne; aus = Reise unverändert)
        if (! arp && notes.size() == 1)
        {
            const auto ls = chordLayerSettings (LayerReise);
            if (psy::chordlayer::shouldLayer (ls, e.start))
            {
                const int keepLast = lastOutputNote.load();
                for (int n : psy::chordlayer::addedNotes (currentKey(), notes[0], ls))
                    if (! seqSounding[(size_t) n]) seqNoteOn (n, v * 0.8f, e.length * 0.9 * spb, smp, channel);
                lastOutputNote = keepLast;
            }
        }
        if (arp) { journeyNotes = notes; arpSeqDirty = true; }
        jChapter = e.chapter; jIndex = e.index; jCount = e.count; jRay = e.ray; jPole = e.pole; jMask = mask; jCluster = e.cluster;
        ++jNext;
    }
}

// Töne eines Akkords der Folge, transponiert um die gespielte Taste (Grundton der Tonart in Oktave 3 = wie geschrieben)
psy::smartvoicing::Settings FractalKeysProcessor::smartVoicingSettings() const
{
    psy::smartvoicing::Settings s;
    s.colour = (int) std::lround (1000.0f * value ("progVColor"));
    s.width  = (int) std::lround (1000.0f * value ("progVWidth"));
    s.smooth = (int) std::lround (1000.0f * value ("progVSmooth"));
    return s;
}

// Tonklassen eines Klangs, Grundton zuerst, dann aufsteigend nach Lage; höchstens kMaxTones (feste Felder)
int FractalKeysProcessor::smartPcs (const std::vector<int>& notes, int rootPc, int* pcs)
{
    int n = 0;
    auto add = [&] (int pc) { for (int i = 0; i < n; ++i) if (pcs[i] == pc) return; if (n < psy::smartvoicing::kMaxTones) pcs[n++] = pc; };
    bool hasRoot = false;
    for (int x : notes) hasRoot |= posMod (x, 12) == rootPc;
    if (hasRoot) add (rootPc);
    int sorted[16]; int m = 0;
    for (int x : notes) if (m < 16) sorted[m++] = x;
    std::sort (sorted, sorted + m);
    for (int i = 0; i < m; ++i) add (posMod (sorted[i], 12));
    return n;
}

// Voicing „Intelligent“ ohne laufende Wiedergabe (Export, Ziehen, ARP vor dem Start, Voicing-Ansicht): Kette über zwei
// Runden der Folge, damit auch der erste Akkord vom letzten her geführt wird. Gleiche Kosten wie live (chooseNext).
std::vector<int> FractalKeysProcessor::smartChordNotes (int idx, int transpose) const
{
    const auto prog = getProgression();
    const int n = (int) prog.size();
    if (n == 0) return {};
    const auto st = smartVoicingSettings();
    psy::smartvoicing::Voicing prev; prev.count = 0;
    std::vector<int> out;
    const int target = posMod (idx, n);
    for (int t = 0; t < 2 * n; ++t)
    {
        const int i = t % n;
        int pcs[psy::smartvoicing::kMaxTones];
        const int k = smartPcs (psy::harmony::voiceLead (prog[(size_t) i], {}, 57), posMod (prog[(size_t) i].root, 12), pcs);
        prev = psy::smartvoicing::chooseNext (pcs, k, prev.n.data(), prev.count, st);
        if (t >= n && i == target)
        {
            for (int j = 0; j < prev.count; ++j) out.push_back (juce::jlimit (0, 127, prev.n[(size_t) j] + transpose));
            break;
        }
    }
    return out;
}

std::vector<int> FractalKeysProcessor::progressionChordNotes (int idx, int transpose) const
{
    const auto prog = getProgression();
    if (prog.empty()) return {};
    const auto& c = prog[(size_t) posMod (idx, (int) prog.size())];
    if (c.rest) return {};   // Pause: keine Töne
    if (c.nNotes > 0)
    {
        // eigene Töne aus der Piano Roll: genau diese Noten (transponiert wie das Voicing)
        std::vector<int> v;
        for (int j = 0; j < c.nNotes; ++j) v.push_back (juce::jlimit (0, 127, (int) c.notes[(size_t) j] + transpose));
        std::sort (v.begin(), v.end());
        return v;
    }
    // gerade klingender Akkord – mit KREATIV (Spannung, Voicing, Evolution, Chaos), damit der ARP dieselben Akkorde spielt
    if (progRunning && posMod (idx, (int) prog.size()) == progLastIdx && ! progVoicing.empty()) return progPlay.empty() ? progVoicing : progPlay;
    if (param ("progVoicing") == psy::chordplus::VSmart) return smartChordNotes (idx, transpose);
    return psy::harmony::voiceLead (c, {}, 57 + transpose);
}

bool FractalKeysProcessor::isLead() const { return (Category) param ("cat") == Category::Lead; }

// 15.12.: gesperrte Noten des aktuellen Patterns in ein neu erzeugtes übernehmen
Pattern FractalKeysProcessor::withLocks (Pattern p) const
{
    // 15.12.: MIDI-Modifier „Beim Würfeln“ – neue Längen/Velocity gehören zum Wurf (Seed ändert sich nur beim Würfeln)
    if (param ("modMode") == 1) applyModifier (p, modSeed.load());
    psy::keepLockedNotes (getPattern(), p);
    return p;
}

Pattern FractalKeysProcessor::makeLeadPattern()
{
    const auto s = currentLeadSettings();
    lead::Blocks blocks;
    if (! leadOverride.empty() && leadOverrideLevel == s.level && leadOverridePhrase == s.phrase)
        blocks = leadOverride;                               // getauschte/geteilte Blöcke behalten
    else
    {
        leadOverride.clear();
        std::mt19937 r (leadRhythmSeed);
        blocks = lead::makeBlocks (s.phrase, 0, s.level, s.ending, r);
    }
    return lead::build (blocks, s, currentKey().size(), leadPitchSeed, leadAnswerSeed);
}

// Ausgewählte Noten teilen: lange Noten in der Mitte (auf dem Raster), eine einzelne 16tel in zwei 32tel
juce::String FractalKeysProcessor::splitNotes (const std::vector<int>& selection)
{
    auto p = getPattern();
    int done = 0;
    std::vector<int> idx;
    for (int i : selection) if (i >= 0 && i < p.length() && p.steps[(size_t) i].on) idx.push_back (i);
    std::sort (idx.begin(), idx.end());
    for (int i : idx)
    {
        auto& s = p.steps[(size_t) i];
        const float g = s.gate;
        if (g >= 1.5f)
        {
            const int half = std::max (1, (int) std::floor (g / 2.0f + 0.25f));
            if (i + half >= p.length()) continue;
            auto& t = p.steps[(size_t) (i + half)];
            if (t.on) continue;   // da liegt schon eine Note
            t = s;
            t.gate = std::max (0.25f, g - (float) half);
            t.locked = false;
            s.gate = (float) half;
            s.legato = false;
            ++done;
        }
        else if (std::abs (s.ratchet) <= 1)
        {
            s.ratchet = 2;   // eine 16tel -> zwei 32tel
            s.subSet = false;
            ++done;
        }
    }
    if (done == 0) return U8 ("Diese Noten lassen sich nicht weiter teilen.");
    patternFromImport = true;
    setPattern (p, true);
    return juce::String (done) + U8 (" Note(n) geteilt.");
}

// Ausgewählte Noten zusammenfügen: aufeinanderfolgende Noten werden zu einer langen Note (Tonhöhe der ersten).
// Nur eine Note ausgewählt = mit der nächsten Note verbinden.
juce::String FractalKeysProcessor::mergeNotes (const std::vector<int>& selection)
{
    auto p = getPattern();
    std::vector<int> idx;
    for (int i : selection) if (i >= 0 && i < p.length() && p.steps[(size_t) i].on) idx.push_back (i);
    std::sort (idx.begin(), idx.end());
    if (idx.size() == 1)
    {
        const int nx = idx[0] + p.distanceToNextNote (idx[0]);
        if (nx < p.length() && nx != idx[0]) idx.push_back (nx);
    }
    if (idx.size() < 2) return U8 ("Zum Zusammenfügen mindestens zwei Noten auswählen.");
    int merged = 0;
    size_t a = 0;
    while (a < idx.size())
    {
        size_t b = a;
        // Gruppe: keine fremde (nicht ausgewählte) Note dazwischen
        while (b + 1 < idx.size())
        {
            bool foreign = false;
            for (int k = idx[b] + 1; k < idx[b + 1]; ++k) if (p.steps[(size_t) k].on) foreign = true;
            if (foreign) break;
            ++b;
        }
        if (b > a)
        {
            auto& first = p.steps[(size_t) idx[a]];
            const auto& last = p.steps[(size_t) idx[b]];
            const float end = (float) idx[b] + std::max (last.gate, 0.25f);
            first.gate = std::min (16.0f, end - (float) idx[a]);
            first.ratchet = 1;
            first.subSet = false;
            first.legato = last.legato;
            for (size_t k = a + 1; k <= b; ++k) p.steps[(size_t) idx[k]] = {};
            merged += (int) (b - a);
        }
        a = b + 1;
    }
    if (merged == 0) return U8 ("Zwischen den ausgewählten Noten liegen andere Noten – nichts zusammengefügt.");
    patternFromImport = true;
    setPattern (p, true);
    return juce::String (merged + 1) + U8 (" Noten zu einer zusammengefügt.");
}

// Lead-VARIATION: jede Variante entsteht aus dem Original (nicht aufeinander gestapelt)
juce::String FractalKeysProcessor::leadVariation (const std::vector<int>& selection)
{
    if (getPattern().length() == 0) return U8 ("Noch keine Melodie.");
    if (! leadVaryHasBase || leadVaryVersion != patternVersion.load()) { leadVaryBase = getPattern(); leadVaryHasBase = true; }
    psy::leadvary::Settings s;
    static const float st[] = { 0.2f, 0.5f, 0.8f };
    s.strength = st[juce::jlimit (0, 2, param ("lvStrength"))];
    s.what = param ("lvWhat");
    s.shape = param ("lvShape");
    s.complexity = param ("lvCplx");
    s.range = param ("lvRange");
    std::set<int> sel (selection.begin(), selection.end());
    std::mt19937 rng ((uint32_t) juce::Random::getSystemRandom().nextInt());
    Pattern q = leadVaryBase;
    for (int attempt = 0; attempt < 8; ++attempt)
    {
        q = psy::leadvary::vary (leadVaryBase, sel, s, currentKey().size(), rng);
        if (psy::leadvary::difference (leadVaryBase, q) > 0.0f && q.serialise() != getPattern().serialise()) break;
    }
    patternFromImport = true;
    setPattern (q, true);
    leadVaryVersion = patternVersion.load();
    const int pct = juce::roundToInt (psy::leadvary::difference (leadVaryBase, q) * 100.0f);
    return U8 ("Variation (") + juce::String (juce::roundToInt (s.strength * 100.0f)) + U8 (" %): ") + juce::String (pct)
           + U8 (" % der Noten anders") + (sel.empty() ? juce::String() : U8 (" – nur die Auswahl")) + U8 (". ORIGINAL = zurück zur Grundlage.");
}

// 15.12.: Variation-REGLER (ersetzt VARIATION ▾ und VERWANDELN im Lead): Stärke stufenlos, immer aus dem Original.
// 0 % = Original. FLAT an = nur der Rhythmus ändert sich, alle Noten bleiben auf dem Grundton.
juce::String FractalKeysProcessor::leadVariationKnob (float amount)
{
    if (getPattern().length() == 0) return U8 ("Noch keine Melodie.");
    const bool sameBase = leadVaryHasBase && leadVaryVersion == patternVersion.load();
    if (amount < 0.01f)
        return sameBase ? leadVariationOriginal() : U8 ("Variation 0 % – das Pattern bleibt, wie es ist.");
    if (! sameBase) { leadVaryBase = getPattern(); leadVaryHasBase = true; }
    psy::leadvary::Settings s;
    s.strength = juce::jlimit (0.05f, 1.0f, amount);
    const bool flat = flag ("genFlat");
    s.what = flat ? (int) psy::leadvary::RhythmOnly : param ("lvWhat");
    s.shape = param ("lvShape");
    s.complexity = param ("lvCplx");
    s.range = param ("lvRange");
    std::mt19937 rng ((uint32_t) juce::Random::getSystemRandom().nextInt());
    Pattern q = leadVaryBase;
    if (! flat)
    {
        // 16.12.: Variation = wie viel sich die Töne ändern; „Töne“ = welche Töne erlaubt sind (Palette)
        const auto ls = currentLeadSettings();
        const int pal = ls.tone == ToneMode::Melody ? 2 : ls.tone == ToneMode::RootFifthOctave ? 1 : 0;
        const int n = currentKey().size();
        q = psy::leadvary::pitchVary (leadVaryBase, pal, amount, n, ls.lowestOctave * n, ls.rangeOctaves, rng);
    }
    else
        for (int attempt = 0; attempt < 8; ++attempt)
        {
            q = psy::leadvary::vary (leadVaryBase, {}, s, currentKey().size(), rng);
            if (psy::leadvary::difference (leadVaryBase, q) > 0.0f) break;
        }
    if (flat)
    {
        const int home = currentGeneratorSettings().lowestOctave * currentKey().size();
        for (auto& st : q.steps) if (st.on) { st.degree = home; st.legato = false; }
    }
    psy::keepLockedNotes (leadVaryBase, q);   // gesperrte Noten bleiben
    patternFromImport = true;
    setPattern (q, true);
    leadVaryVersion = patternVersion.load();
    const int pct = juce::roundToInt (psy::leadvary::difference (leadVaryBase, q) * 100.0f);
    return U8 ("Variation ") + juce::String (juce::roundToInt (amount * 100.0f)) + U8 (" %: ") + juce::String (pct)
           + U8 (" % der Noten anders") + (flat ? U8 (" (FLAT: nur Rhythmus)") : U8 (" (Töne aus der Auswahl „Töne“)")) + U8 (". Regler auf 0 = Original.");
}

juce::String FractalKeysProcessor::leadVariationOriginal()
{
    if (! leadVaryHasBase) return U8 ("Noch keine Variation erzeugt.");
    patternFromImport = true;
    setPattern (leadVaryBase, true);
    leadVaryVersion = patternVersion.load();
    return U8 ("Original-Melodie wiederhergestellt.");
}

juce::String FractalKeysProcessor::leadBlockAction (int which)
{
    if (! isLead()) return {};
    const auto s = currentLeadSettings();
    auto blocks = lead::blocksFromPattern (getPattern(), s.phrase);
    std::mt19937 r ((uint32_t) juce::Random::getSystemRandom().nextInt());
    const auto before = blocks;
    if (which == 0)      blocks = lead::swapBlocks (blocks, s.level, s.ending, r);
    else if (which == 1) blocks = lead::splitBlocks (blocks, s.level, s.ending, r);
    else                 blocks = lead::mergeBlocks (blocks, s.level, s.ending, r);
    leadOverride = blocks;
    leadOverrideLevel = s.level;
    leadOverridePhrase = s.phrase;
    patternFromImport = false;
    setPattern (withLocks (withGlide (lead::build (blocks, s, currentKey().size(), leadPitchSeed, leadAnswerSeed))), true);
    if (blocks == before)
        return juce::String::fromUTF8 (which == 0 ? "Bei diesen Blöcken gibt es keine andere passende Reihenfolge – erst Teilen."
                                     : which == 1 ? "Nichts mehr zu teilen – alles sind schon Sechzehntel."
                                                  : "Nichts zum Zusammenfügen.");
    juce::String txt;
    for (int l : blocks) txt << (l == 4 ? "lang " : l == 3 ? "punktiert " : l == 2 ? "mittel " : "kurz ");
    return juce::String::fromUTF8 (which == 0 ? "Blöcke getauscht: " : which == 1 ? "Geteilt: " : "Zusammengefügt: ") + txt.trim();
}

Pattern FractalKeysProcessor::freshDicePattern()
{
    glideSeed = (uint32_t) juce::Random::getSystemRandom().nextInt();
    patternFromImport = false;
    if (isBass())
    {
        // Bass-Würfel: neue Bassline aus Bausteinen der vorhandenen Presets (gleiche Rhythmus-Kategorie,
        // optional frei). Die Notenlängen kommen unverändert aus den Presets.
        static const auto lib = psy::bassdice::library (bassPresets());
        bassSeed = (uint32_t) juce::Random::getSystemRandom().nextInt();
        std::mt19937 rng (bassSeed);
        const auto res = psy::bassdice::vary (getPattern(), param ("patRate"), flag ("bassDiceFree"), lib, rng);
        auto q = withGlide (res.pattern);
        for (int i = 0; i < q.length() && i < res.pattern.length(); ++i) q.steps[(size_t) i].gate = res.pattern.steps[(size_t) i].gate;
        // Bass-Stil Rolling (K-B-B-B) bleibt beim Würfeln immer K-B-B-B: Töne aus dem Würfel, Rhythmus fest, keine langen Noten
        if (param ("genRoll") == 0 && param ("patRate") == 3) psy::guards::rollingGuard (q);
        lastBassDiceInfo = juce::String (psy::bassdice::categoryName (res.cat)) + (flag ("bassDiceFree") ? U8 (" · frei kombiniert") : U8 (" · ähnlich"))
                           + U8 (" · ") + juce::String (res.replacedBeats) + U8 (" Beats aus anderen Presets");
        patternFromImport = true;   // wie ein Preset: Regler würfeln es nicht weg
        psy::keepLockedNotes (getPattern(), q);   // 15.12.: gesperrte Noten bleiben
        return q;
    }
    if (isLead())
    {
        auto& rnd = juce::Random::getSystemRandom();
        leadRhythmSeed = (uint32_t) rnd.nextInt();
        leadPitchSeed = (uint32_t) rnd.nextInt();
        leadAnswerSeed = (uint32_t) rnd.nextInt();
        leadOverride.clear();
        return withLocks (withGlide (makeLeadPattern()));
    }
    const auto old = getPattern();
    genSeed = (uint32_t) juce::Random::getSystemRandom().nextInt();
    generator.setSeed (genSeed);
    return withGlide (generator.generate (currentGeneratorSettings(), currentKey().size(), &old));
}

void FractalKeysProcessor::dice()
{
    if (param ("modMode") == 1) modSeed = (uint32_t) juce::Random::getSystemRandom().nextInt();   // Modifier: neuer Wurf = neue Werte
    // nie zweimal fast dasselbe: bis zu 12 Versuche, bis sich das Ergebnis hörbar vom vorigen unterscheidet
    const auto before = getPattern();
    Pattern best;
    int bestDiff = -1;
    for (int attempt = 0; attempt < 12; ++attempt)
    {
        auto p = freshDicePattern();
        const int d = patternDifference (before, p);
        if (d > bestDiff) { bestDiff = d; best = p; }
        if (d >= std::max (3, p.length() / 6)) break;
    }
    setPattern (best, true);
}

// Wie verschieden sind zwei Patterns? (Steps, die anders klingen: an/aus, Tonhöhe oder deutlich andere Länge)
int FractalKeysProcessor::patternDifference (const Pattern& a, const Pattern& b)
{
    const int n = std::max (a.length(), b.length());
    int d = 0;
    for (int i = 0; i < n; ++i)
    {
        const bool ia = i < a.length(), ib = i < b.length();
        const auto sa = ia ? a.steps[(size_t) i] : Step {};
        const auto sb = ib ? b.steps[(size_t) i] : Step {};
        if (sa.on != sb.on) ++d;
        else if (sa.on && (sa.degree != sb.degree || std::abs (sa.gate - sb.gate) > 0.5f || sa.ratchet != sb.ratchet)) ++d;
    }
    return d;
}

// Würfeln nur im markierten Bereich – der Rest des Patterns bleibt genau so
juce::String FractalKeysProcessor::diceSelection (const std::vector<int>& selection)
{
    auto p = getPattern();
    if (selection.empty() || p.length() == 0) { dice(); return U8 ("Neu gewürfelt."); }
    const int lo = juce::jlimit (0, p.length() - 1, *std::min_element (selection.begin(), selection.end()));
    int hi = juce::jlimit (0, p.length() - 1, *std::max_element (selection.begin(), selection.end()));
    // die letzte markierte Note mit ihrer Länge einbeziehen
    hi = juce::jlimit (lo, p.length() - 1, hi + std::max (0, (int) std::ceil (p.steps[(size_t) hi].gate - 1.0f - 1e-4f)));
    const auto fresh = freshDicePattern();
    for (int i = lo; i <= hi; ++i)
    {
        if (p.steps[(size_t) i].locked) continue;
        p.steps[(size_t) i] = fresh.steps[(size_t) (i % std::max (1, fresh.length()))];
    }
    // Noten vor dem Bereich nicht in ihn hineinragen lassen
    for (int i = 0; i < lo; ++i)
    {
        auto& st = p.steps[(size_t) i];
        if (st.on && i + st.gate > lo && ! st.legato) st.gate = std::max (0.25f, (float) (lo - i));
    }
    patternFromImport = true;   // Regler-Vorschau soll den Rest nicht überschreiben
    setPattern (withGlide (p, false), true);
    return U8 ("Nur der markierte Bereich neu gewürfelt (Step ") + juce::String (lo + 1) + " - " + juce::String (hi + 1) + U8 (") – der Rest bleibt.");
}

// ================= DIALOG =================
psy::dialog::Settings FractalKeysProcessor::currentDialogSettings() const
{
    psy::dialog::Settings s;
    s.type = param ("dlgType");
    s.grid = rateToBeats (param ("dlgRate"));
    static const double lens[] = { 0.0, 4.0, 8.0, 16.0 };
    s.lengthBeats = lens[juce::jlimit (0, 3, param ("dlgLen"))];
    s.clean = value ("dlgClean");
    s.chaos = value ("dlgChaos");
    s.octave = param ("dlgOct");
    return s;
}

void FractalKeysProcessor::publishDialogView()
{
    DialogView v;
    v.phrase = dlgLastPhrase;
    v.response = dlgLastPhraseResp;
    v.paths = dlgPaths;
    v.phraseShift = dlgPhraseShift;
    v.respStart = dlgRespStart;
    const juce::SpinLock::ScopedLockType sl (dlgLock);
    dlgView = std::move (v);
}

void FractalKeysProcessor::dialogNoteOn (int note, float vel)
{
    const int mode = param ("dlgMode");
    if (mode == 1)
    {
        // Wege: aus dieser Note entstehen 4 Wege
        const auto key = currentKey();
        dlgSeed = (uint32_t) juce::Random::getSystemRandom().nextInt();
        for (int c = 0; c < 4; ++c)
            dlgPaths[(size_t) c] = psy::dialog::path (note, c, param ("dlgPathLen"), param ("dlgDist"), value ("dlgChaos"), key, dlgSeed);
        dlgPathPos = 0;
        dlgTicking = false;
        publishDialogView();
        return;
    }
    if (mode == 2) { dlgLastPlayed = note; return; }
    // Antwort: Phrase aufnehmen
    if (dlgRec.empty()) dlgPhraseStart = dlgNowBeat;
    if (dlgRec.size() < 128)
    {
        dlgRecIdx[(size_t) note] = (int) dlgRec.size();
        dlgRec.push_back ({ dlgNowBeat, 0.25, note, vel });
    }
    dlgState = 1;
}

void FractalKeysProcessor::dialogNoteOff (int note)
{
    if (param ("dlgMode") != 0) return;
    const int i = dlgRecIdx[(size_t) note];
    if (i >= 0 && i < (int) dlgRec.size() && dlgRec[(size_t) i].note == note)
        dlgRec[(size_t) i].length = std::max (0.05, dlgNowBeat - dlgRec[(size_t) i].beat);
    dlgLastRelease = dlgNowBeat;
}

void FractalKeysProcessor::regenerateDialog() { dlgRegen = true; }

void FractalKeysProcessor::dialogDemo()
{
    const auto key = currentKey();
    dlgLastPhrase = { { 0.0, 0.25, 66, 0.9f }, { 0.5, 0.25, 69, 0.8f }, { 0.75, 0.5, 68, 0.8f }, { 1.5, 0.5, 73, 0.8f }, { 2.25, 0.75, 71, 0.8f } };
    dlgLastPhraseResp = psy::dialog::respond (dlgLastPhrase, currentDialogSettings(), key, 5u);
    dlgPhraseShift = 0.0;
    dlgRespStart = 4.0;
    for (int c = 0; c < 4; ++c) dlgPaths[(size_t) c] = psy::dialog::path (66, c, 8, 12, value ("dlgChaos"), key, 9u);
    dlgState = 2;
    publishDialogView();
}

void FractalKeysProcessor::runDialog (double beatFrom, double beatTo, int sampleFrom, double spb, int channel)
{
    const int mode = param ("dlgMode");
    const auto key = currentKey();
    const int sampleTo = sampleFrom + (int) std::lround ((beatTo - beatFrom) * spb);
    auto sampleAt = [&] (double b) { return juce::jlimit (sampleFrom, std::max (sampleFrom, sampleTo - 1), sampleFrom + (int) std::lround ((b - beatFrom) * spb)); };
    int vMin = param ("velMin"), vMax = param ("velMax");
    if (vMin > vMax) std::swap (vMin, vMax);
    auto vel = [&] (float v) { return ((float) vMin + juce::jlimit (0.0f, 1.0f, v) * (float) (vMax - vMin)) / 127.0f; };
    const double grid = rateToBeats (param ("dlgRate"));
    dlgNowBeatUi = beatFrom;

    if (mode == 1)   // ---- Wege ----
    {
        if (dlgRegen.exchange (false) && ! dlgPaths[0].empty())
        {
            dlgSeed = (uint32_t) juce::Random::getSystemRandom().nextInt();
            const int start = dlgPaths[0].front();
            for (int c = 0; c < 4; ++c)
                dlgPaths[(size_t) c] = psy::dialog::path (start, c, param ("dlgPathLen"), param ("dlgDist"), value ("dlgChaos"), key, dlgSeed);
            publishDialogView();
        }
        if (activeKeys().empty() || dlgPaths[0].empty()) { dlgTicking = false; dlgPathStep = -1; return; }
        if (! dlgTicking) { dlgTicking = true; dlgTickBeat = std::ceil (beatFrom / grid - 1e-7) * grid; dlgPathPos = 0; }
        if (dlgTickBeat < beatFrom - 8.0 || dlgTickBeat > beatTo + 8.0) dlgTickBeat = std::ceil (beatFrom / grid - 1e-7) * grid;
        const auto& path = dlgPaths[(size_t) juce::jlimit (0, 3, param ("dlgPath") - 1)];
        int guard = 0;
        while (dlgTickBeat < beatTo && guard++ < 256)
        {
            const int idx = dlgPathPos % (int) path.size();
            const int n = std::clamp (path[(size_t) idx] + 12 * param ("dlgOct"), 0, 127);
            seqNoteOn (n, vel (idx == 0 ? 1.0f : 0.75f), grid * 0.8 * spb, sampleAt (dlgTickBeat), channel);
            dlgPathStep = idx;
            ++dlgPathPos;
            dlgTickBeat += grid;
        }
        return;
    }

    if (mode == 2)   // ---- Gegenstimme live ----
    {
        const auto& keys = activeKeys();
        if (keys.empty()) { dlgTicking = false; dlgLastCounter = -1; return; }
        if (! dlgTicking) { dlgTicking = true; dlgTickBeat = std::ceil (beatFrom / grid - 1e-7) * grid; }
        if (dlgTickBeat < beatFrom - 8.0 || dlgTickBeat > beatTo + 8.0) dlgTickBeat = std::ceil (beatFrom / grid - 1e-7) * grid;
        int guard = 0;
        int& prevPlayed = dlgCounterPrev;
        while (dlgTickBeat < beatTo && guard++ < 256)
        {
            const int played = keys.back().inNote;
            const int c = psy::dialog::counterNote (played, prevPlayed < 0 ? played : prevPlayed, dlgLastCounter, key, value ("dlgChaos"), dlgRng);
            prevPlayed = played;
            dlgLastCounter = c;
            const int n = std::clamp (c + 12 * param ("dlgOct"), 0, 127);
            seqNoteOn (n, vel (0.7f + 0.3f * keys.back().velocity), grid * 0.8 * spb, sampleAt (dlgTickBeat), channel);
            dlgTickBeat += grid;
        }
        return;
    }

    // ---- Antwort (Call & Response) ----
    const auto s = currentDialogSettings();
    const bool keysDown = ! held.empty();
    // Phrase fertig: nach einer kurzen Pause (alle Tasten los) – bei fester Länge erst, wenn die Länge erreicht ist
    const bool pauseAfter = ! dlgRec.empty() && ! keysDown && dlgLastRelease >= 0.0 && beatFrom - dlgLastRelease >= std::max (0.5, grid * 3.0);
    const bool lengthReached = s.lengthBeats <= 0.0 || beatFrom - dlgPhraseStart >= s.lengthBeats - 0.5;
    if (pauseAfter && lengthReached)
    {
        auto phrase = dlgRec;
        for (auto& n : phrase) if (n.length <= 0.0 || n.length == 0.25) n.length = std::max (n.length, grid);
        dlgRec.clear();
        dlgLastRelease = -1.0;
        std::vector<psy::dialog::NoteOut> resp;
        if (flag ("dlgFreeze") && ! dlgPrevResp.empty())
            resp = dlgPrevResp;
        else
        {
            resp = psy::dialog::respond (phrase, s, key, (uint32_t) juce::Random::getSystemRandom().nextInt());
            // Entwicklung: wenig = nah an der letzten Antwort, viel = jedes Mal neu
            const float ev = value ("dlgEvolve");
            if (! dlgPrevResp.empty() && resp.size() == dlgPrevResp.size())
                for (size_t i = 0; i < resp.size(); ++i)
                    if (juce::Random::getSystemRandom().nextFloat() > ev) resp[i].note = dlgPrevResp[i].note;
        }
        dlgPrevResp = resp;
        // Antwort startet auf dem nächsten Beat
        const double startAt = std::ceil (beatFrom - 1e-6);
        dlgEvents.clear();
        for (auto r : resp) { r.beat += startAt; dlgEvents.push_back (r); }
        dlgNext = 0;
        dlgLastPhrase = phrase;
        for (auto& n : dlgLastPhrase) n.beat -= phrase.front().beat;
        // Export: beide Stimmen ab dem Taktanfang der Phrase, mit ihren echten Abständen
        const double barStart = std::floor (phrase.front().beat / 4.0 + 1e-9) * 4.0;
        dlgPhraseShift = phrase.front().beat - barStart;
        dlgRespStart = startAt - barStart;
        dlgLastPhraseResp = resp;
        publishDialogView();
        dlgState = 2;
    }
    if (dlgRegen.exchange (false) && ! dlgLastPhrase.empty())
    {
        // "Neu antworten": gleiche Phrase, neue Antwort (spielt beim nächsten Beat)
        auto resp = psy::dialog::respond (dlgLastPhrase, s, key, (uint32_t) juce::Random::getSystemRandom().nextInt());
        dlgPrevResp = resp;
        dlgLastPhraseResp = resp;
        const double startAt = std::ceil (beatFrom - 1e-6);
        dlgEvents.clear();
        for (auto r : resp) { r.beat += startAt; dlgEvents.push_back (r); }
        dlgNext = 0;
        publishDialogView();
        dlgState = 2;
    }
    int guard = 0;
    while (dlgNext < dlgEvents.size() && guard++ < 256)
    {
        const auto& e = dlgEvents[dlgNext];
        if (e.beat >= beatTo) break;
        if (e.beat >= beatFrom - 1.0)
            seqNoteOn (e.note, vel (e.vel), e.length * 0.95 * spb, sampleAt (std::max (e.beat, beatFrom)), channel);
        dlgPlaying = (int) dlgNext;
        ++dlgNext;
    }
    if (dlgNext >= dlgEvents.size() && ! dlgEvents.empty() && beatFrom > dlgEvents.back().beat + dlgEvents.back().length)
    {
        dlgPlaying = -1;
        if (dlgState == 2) dlgState = dlgRec.empty() ? 0 : 1;
    }
}

std::vector<NoteEvent> FractalKeysProcessor::renderDialog() const
{
    std::vector<NoteEvent> out;
    const auto v = getDialogView();
    if (param ("dlgMode") == 1)
    {
        const auto& p = v.paths[(size_t) juce::jlimit (0, 3, param ("dlgPath") - 1)];
        const double g = rateToBeats (param ("dlgRate"));
        for (size_t i = 0; i < p.size(); ++i) out.push_back ({ (double) i * g, g * 0.8, std::clamp (p[i] + 12 * param ("dlgOct"), 0, 127), i == 0 ? 0.95f : 0.75f });
        return out;
    }
    for (auto& n : v.response) out.push_back ({ n.beat, n.length * 0.95, n.note, n.vel });
    return out;
}

// ================= LFOs =================
psy::lfo::Settings FractalKeysProcessor::lfoSettings (int i) const
{
    const auto& L = lfoPtr[(size_t) juce::jlimit (0, psy::lfo::numLfos - 1, i)];
    auto m = [this] (std::atomic<float>* p) { return modulatedRaw (p); };   // LFO -> LFO: Regler eines LFO dürfen moduliert sein
    psy::lfo::Settings s;
    s.on = m (L.on) > 0.5f;
    s.shape = (int) std::lround (m (L.shape));
    s.rate = (int) std::lround (m (L.sync));
    s.hz = L.hzMode->load() > 0.5f;
    s.hzValue = m (L.hz);
    s.smooth = m (L.smooth);
    s.rise = m (L.rise);
    s.delay = m (L.delay);
    s.phase = m (L.phase);
    s.mode = (int) std::lround (L.mode->load());
    s.perKey = s.mode == 1 || s.mode == 2;
    s.unipolar = m (L.uni) > 0.5f;
    s.depth = m (L.depth);
    s.offset = m (L.offset);
    s.width = m (L.width);
    s.fall = m (L.fall);
    s.randomAmt = m (L.rand);
    s.quant = (int) std::lround (m (L.quant));
    return s;
}

void FractalKeysProcessor::runLfos (double blockBeat, int numSamples, double spb, int channel)
{
    const double dt = (double) numSamples / std::max (1.0, getSampleRate());
    const double beatsPerSec = std::max (1.0, getSampleRate()) / std::max (1.0, spb);   // = bpm / 60
    const double sinceTrig = blockBeat - lfoTrigBeat;
    if (held.empty()) { if (lfoReleaseBeat < -999.0) lfoReleaseBeat = blockBeat; }
    else lfoReleaseBeat = -1000.0;
    const double sinceRelease = held.empty() && lfoTrigBeat > -999.0 ? blockBeat - lfoReleaseBeat : -1.0;
    // Kurven vom Editor übernehmen (ohne zu warten)
    if (curvesDirty.load())
    {
        const juce::SpinLock::ScopedTryLockType tl (curveLock);
        if (tl.isLocked()) { curveCache = lfoCurves; curvesDirty = false; }
    }
    if (lfoSyncReq.exchange (false)) { lfoHzPos = {}; lfoFreePos = {}; }
    const double rateAll = (double) gRateAll->load();
    const float spread = gSpread->load();
    std::array<float, psy::lfo::numLfos> val {}, valBi {}, valUni {};
    for (int i = 0; i < psy::lfo::numLfos; ++i)
    {
        auto s = lfoSettings (i);
        s.phase += spread * (float) i * 0.25f;
        const bool keyMode = s.mode == 1 || s.mode == 2;
        double pos;
        if (s.hz)
        {
            if (lfoRetrig && keyMode) lfoHzPos[(size_t) i] = 0.0;
            lfoHzPos[(size_t) i] += s.hzValue * rateAll * dt;
            pos = lfoHzPos[(size_t) i];
        }
        else
        {
            const double cyc = psy::lfo::syncBeats (s.rate) / rateAll;
            if (s.mode == 3) { lfoFreePos[(size_t) i] += dt * beatsPerSec / cyc; pos = lfoFreePos[(size_t) i]; }
            else pos = (keyMode ? std::max (0.0, sinceTrig) : blockBeat) / cyc;
        }
        if (s.mode == 2) pos = std::min (pos, 0.9999);          // One Shot: einmal durch, dann stehen bleiben
        const float raw = lfoEng[(size_t) i].process (s, pos, keyMode || s.delay > 0.0 || s.rise > 0.0 ? sinceTrig : 1e9, dt,
                                                      curveCache[(size_t) i], sinceRelease);
        val[(size_t) i] = s.on ? psy::lfo::applyOutput (s, raw) : 0.0f;
        {
            // dieselbe Welle als bipolar bzw. unipolar – für Zuweisungen mit eigener Polarität
            auto sb = s; sb.unipolar = false;
            auto su = s; su.unipolar = true;
            valBi[(size_t) i] = s.on ? psy::lfo::applyOutput (sb, raw) : 0.0f;
            valUni[(size_t) i] = s.on ? psy::lfo::applyOutput (su, raw) : 0.0f;
        }
        lfoValUi[(size_t) i] = val[(size_t) i];
        lfoRawUi[(size_t) i] = s.on ? raw : 0.0f;
        lfoPhaseUi[(size_t) i] = (float) (pos + s.phase - std::floor (pos + s.phase));
    }
    lfoRetrig = false;
    // Matrix
    std::array<float, 128> ccSum {};
    std::array<bool, 128> ccUsed {};
    float pb = 0.0f, mv = 0.0f, ml = 0.0f, md = 0.0f, mo = 0.0f;
    bool pbUsed = false;
    const float depthAll = gModDepth->load();
    const float slew = gModSlew->load();
    const float slewA = slew > 0.001f ? (float) std::exp (-dt / (0.25 * slew * slew + 0.002)) : 0.0f;
    for (int j = 0; j < psy::lfo::numSlots; ++j)
    {
        const auto& M = slotPtr[(size_t) j];
        const int src = (int) std::lround (M.src->load());
        const int tgt = (int) std::lround (M.tgt->load());
        float target = 0.0f;
        if (src <= 0 || M.byp->load() > 0.5f) slotValUi[(size_t) j] = 0.0f;
        else
        {
            const int pol = (int) std::lround (slotPol[(size_t) j]->load());
            const float lv = pol == 1 ? valBi[(size_t) (src - 1)] : pol == 2 ? valUni[(size_t) (src - 1)] : val[(size_t) (src - 1)];
            float v = psy::lfo::bendCurve (lv, M.crv->load()) * M.amt->load();
            // Phase 13: Skalierungsquelle – Stärke folgt einem zweiten LFO (unipolar 0..1); 0 = aus (wie bisher)
            if (const int sc = (int) std::lround (slotScl[(size_t) j]->load()); sc >= 1 && sc <= psy::lfo::numLfos)
                v *= juce::jlimit (0.0f, 1.0f, valUni[(size_t) (sc - 1)]);
            slotValUi[(size_t) j] = v;
            switch (tgt)
            {
                case 0: { const int cc = (int) std::lround (M.cc->load()); ccSum[(size_t) cc] += v; ccUsed[(size_t) cc] = true; break; }
                case 1: pb += v; pbUsed = true; break;
                case 2: mv += v; break;
                case 3: ml += v; break;
                case 4: md += v; break;
                case 5: mo += v; break;
                default: target = v * depthAll; break;   // Plugin-Regler
            }
        }
        modOffset[(size_t) j] = target;
        const float prev = modSmoothed[(size_t) j].load();
        modSmoothed[(size_t) j] = prev * slewA + target * (1.0f - slewA);
    }
    modVel = mv;
    modLen = ml;
    modDens = md;
    modOct = mo;
    for (int cc = 1; cc < 128; ++cc)
    {
        if (! ccUsed[(size_t) cc]) continue;
        const int out = juce::jlimit (0, 127, (int) std::lround (63.5 + 63.5 * ccSum[(size_t) cc]));
        if (out != lastLfoCC[(size_t) cc])
        {
            outEvents.push_back ({ 0, 2, juce::MidiMessage::controllerEvent (channel, cc, out) });
            lastLfoCC[(size_t) cc] = out;
        }
    }
    if (pbUsed)
    {
        const int out = juce::jlimit (0, 16383, (int) std::lround (8192.0 + 8191.0 * pb));
        if (out != lastLfoPB) { outEvents.push_back ({ 0, 2, juce::MidiMessage::pitchWheel (channel, out) }); lastLfoPB = out; }
    }
    else if (lastLfoPB >= 0 && lastLfoPB != 8192)
    {
        outEvents.push_back ({ 0, 2, juce::MidiMessage::pitchWheel (channel, 8192) });   // Pitchbend zurück in die Mitte
        lastLfoPB = 8192;
    }
    juce::ignoreUnused (spb);
}

// ================= STIMMEN =================
psy::voices::Settings FractalKeysProcessor::voiceSettings (int v) const
{
    const auto& V = voicePtr[(size_t) juce::jlimit (0, 4, v)];   // "v<n>On" usw., im Konstruktor aufgelöst
    auto m = [this] (std::atomic<float>* raw) { return modulatedRaw (raw); };
    psy::voices::Settings s;
    s.on = m (V.on) > 0.5f;
    s.type = (int) std::lround (m (V.type));
    s.loopLen = (int) std::lround (m (V.len));
    s.prob = m (V.prob);
    s.density = m (V.dens);
    s.chaos = m (V.chaos);
    s.interval = (int) std::lround (m (V.iv));
    s.octave = (int) std::lround (m (V.oct));
    return s;
}

FractalKeysProcessor::VoiceGlobals FractalKeysProcessor::voiceGlobals() const
{
    VoiceGlobals g;
    g.mode = param ("vgMode"); g.maxActive = param ("vgMax"); g.segBeats = psy::voices::segmentBeats (param ("vgSeg"));
    g.rotate = param ("vgRotate");
    g.chaos = value ("vgChaos"); g.density = value ("vgDens"); g.rest = value ("vgRest"); g.noteProb = value ("vgNoteProb");
    g.overlap = value ("vgOverlap"); g.silence = value ("vgSilence"); g.densEvo = value ("vgDensEvo");
    g.harmony = value ("vgHarm"); g.tension = value ("vgTension");
    g.evoSpeed = value ("vgEvoSpeed"); g.mutProb = value ("vgMutProb"); g.complexity = value ("vgComplex");
    g.repeat = value ("vgRepeat"); g.variation = value ("vgVariation"); g.memory = param ("vgMemory"); g.recursion = param ("vgRecursion");
    g.method = param ("vgMethod"); g.rhythm = value ("vgRhythm"); g.gate = value ("vgGate"); g.vel = value ("vgVel"); g.oct = param ("vgOct");
    bool anySolo = false;
    auto fl = [this] (std::atomic<float>* raw) { return modulatedRaw (raw) > 0.5f; };      // wie flag()
    auto pa = [this] (std::atomic<float>* raw) { return (int) std::lround (modulatedRaw (raw)); };   // wie param()
    for (int v = 0; v < 5; ++v) anySolo |= fl (voicePtr[(size_t) v].solo);
    for (int v = 0; v < 5; ++v)
    {
        const auto& V = voicePtr[(size_t) v];
        g.audible[(size_t) v] = ! fl (V.mute) && (! anySolo || fl (V.solo));
        g.locked[(size_t) v] = fl (V.lock);
        g.ch[(size_t) v] = pa (V.ch);
        g.vvel[(size_t) v] = modulatedRaw (V.vel);
        // gemeinsamer Tempo-Faktor: alle Stimmen proportional schneller/langsamer (Verhältnisse bleiben, im DAW-Takt)
        static const double mul[] = { 4.0, 2.0, 1.5, 1.0, 2.0 / 3.0, 0.5, 0.25 };
        g.rate[(size_t) v] = rateToBeats (pa (V.rate)) * mul[juce::jlimit (0, 6, param ("vgRateMul"))];
    }
    return g;
}

// Welche Stimmen spielen im Abschnitt? (Aktivitäts-Modus + Stille-Abschnitte)
int FractalKeysProcessor::voiceMaskFor (long long seg, const VoiceGlobals& g, uint32_t seed, int enabled) const
{
    if (g.silence > 0.001f && psy::voices::unit (seed * 31u + (uint32_t) (seg * 7919LL) + 17u) < g.silence * 0.6f) return 0;
    return psy::voices::activeMask (g.mode, seg, g.maxActive, enabled, seed, g.rotate, 0.25f + 0.5f * g.density);
}

// Ein Motiv weiterentwickeln (Gedächtnis: frühere Motive kommen wieder und werden variiert)
void FractalKeysProcessor::voiceEvolveStep (VoiceRt& rt, int root, const psy::Key& key, const VoiceGlobals& g, std::mt19937& rng, float amount)
{
    if (rt.motif.empty()) return;
    rt.memory.push_back (rt.motif);
    while ((int) rt.memory.size() > std::max (1, g.memory)) rt.memory.erase (rt.memory.begin());
    std::uniform_real_distribution<float> uni (0.0f, 1.0f);
    if (rt.memory.size() > 1 && uni (rng) < g.repeat)
    {
        rt.motif = rt.memory[(size_t) (rng() % (rt.memory.size() - 1))];   // früheres Motiv aufgreifen …
        amount *= 0.5f;                                                      // … und nur leicht verändern
    }
    psy::voices::MutateSettings ms;
    ms.amount = std::clamp (amount, 0.05f, 1.0f);
    ms.complexity = g.complexity;
    ms.recursion = g.recursion;
    ms.method = g.method;
    psy::voices::mutate (rt.motif, root, key, ms, (uint32_t) rng());
}

// Einen Step einer Stimme spielen: Aktivität, Dichte, Harmonie, Überlappung, Rhythmus
FractalKeysProcessor::VoiceStep FractalKeysProcessor::voiceStep (int v, double t, std::array<VoiceRt, 5>& rts, std::mt19937& rng, int root,
                                                                const psy::Key& key, const VoiceGlobals& g, const psy::voices::Settings& s,
                                                                int mask, const std::vector<int>& chordPcs, long long seg) const
{
    VoiceStep out;
    auto& rt = rts[(size_t) v];
    const int len = std::max (1, (int) rt.motif.size());
    const int idx = rt.pos % len;
    int n = rt.motif.empty() ? -1 : rt.motif[(size_t) idx];
    std::uniform_real_distribution<float> uni (0.0f, 1.0f);
    const float r1 = uni (rng), r2 = uni (rng), r3 = uni (rng), r4 = uni (rng), r5 = uni (rng);
    if (! s.on || ! g.audible[(size_t) v] || ((mask >> v) & 1) == 0) return out;
    // Dichte (global, mit Welle über die Abschnitte)
    float f = g.density * 2.0f;
    if (g.densEvo > 0.001f) f *= 1.0f - g.densEvo * 0.5f * (1.0f + (float) std::cos (6.283185307 * (double) seg / 8.0));
    if (n < 0)
    {
        if (f > 1.0f && rt.lastNote >= 0 && r1 < (f - 1.0f) * 0.6f) n = rt.lastNote - 12 * (s.octave + g.oct);   // Lücke füllen
        else return out;
    }
    else if (f < 1.0f && idx > 0 && r1 > f) return out;
    if (idx > 0 && r2 < g.rest * 0.8f) return out;
    if (r3 >= s.prob * g.noteProb) return out;
    n = juce::jlimit (0, 127, n + 12 * (s.octave + g.oct));
    // Überlappung: gleichzeitige Töne anderer Stimmen
    if (g.overlap < 0.999f)
        for (int o = 0; o < 5; ++o)
            if (o != v && rts[(size_t) o].lastBeat > t - 0.03 && r4 > g.overlap) return out;
    // Harmonie: auf die anderen Stimmen hören
    if (g.harmony > 0.001f)
    {
        psy::voices::HarmonyContext c;
        for (int o = 0; o < 5; ++o)
            if (o != v && rts[(size_t) o].lastNote >= 0 && rts[(size_t) o].lastBeat > t - 1.0) c.others[(size_t) o] = rts[(size_t) o].lastNote;
        c.chordPcs = chordPcs;
        c.prevOwn = rt.lastNote;
        c.strongBeat = std::abs (t - std::round (t)) < 1e-3;
        n = psy::voices::harmonize (n, key, c, g.harmony, g.tension, r5);
    }
    out.note = juce::jlimit (0, 127, n);
    const float accent = idx == 0 ? 1.0f : (idx % 4 == 0 ? 0.85f : 0.65f);
    out.vel = accent * g.vvel[(size_t) v] * g.vel;
    out.len = g.rate[(size_t) v] * (s.type == psy::voices::Accomp ? 0.95 : 0.7) * g.gate;
    out.ratchet = (g.rhythm > 0.001f && uni (rng) < g.rhythm * 0.45f) ? (uni (rng) < 0.7f ? 2 : 3) : 1;
    out.ch = g.ch[(size_t) v];
    rt.lastNote = out.note;
    rt.lastBeat = t;
    return out;
}

void FractalKeysProcessor::runVoices (double beatFrom, double beatTo, int sampleFrom, double spb, int channel)
{
    const auto& keys = activeKeys();
    if (keys.empty()) { vRunning = false; return; }
    const auto key = currentKey();
    const int root = key.degreeToNote (key.nearestDegree (keys.back().inNote));
    const int sampleTo = sampleFrom + (int) std::lround ((beatTo - beatFrom) * spb);
    int vMin = param ("velMin"), vMax = param ("velMax");
    if (vMin > vMax) std::swap (vMin, vMax);
    const auto g = voiceGlobals();
    const bool reseed = voicesReseed.exchange (false) || vReqDice.exchange (false);
    const bool firstStart = ! vRunning;
    if (firstStart || reseed) vSeed = (uint32_t) juce::Random::getSystemRandom().nextInt();
    std::vector<int> chordPcs;
    if (keys.size() >= 2) for (auto& k : keys) chordPcs.push_back (psy::posMod (k.inNote, 12));
    bool changed = false;
    // 1) Motive bauen (gesperrte Stimmen behalten ihr Motiv, folgen nur dem Grundton)
    for (int v = 0; v < 5; ++v)
    {
        const auto s = voiceSettings (v);
        auto& rt = vRt[(size_t) v];
        const uint32_t h = (uint32_t) (s.type * 131 + s.loopLen * 7 + (int) (s.density * 50) * 17 + (int) (s.chaos * 50) * 29 + s.interval * 3)
                           ^ (uint32_t) (voicePtr[(size_t) v].rate->load() * 977.0f);   // "v<n>Rate"
        const double L = g.rate[(size_t) v];
        const bool locked = g.locked[(size_t) v] && ! rt.motif.empty();
        if (locked && root != vRoot && vRoot >= 0)
        {
            for (auto& n : rt.motif) if (n >= 0) n = juce::jlimit (0, 127, n + (root - vRoot));
            changed = true;
        }
        else if (rt.motif.empty() || (! locked && (firstStart || reseed || h != rt.hash || root != vRoot)))
        {
            psy::voices::Settings sb = s;
            sb.chaos = 1.0f - (1.0f - s.chaos) * (1.0f - g.chaos * 0.6f);
            rt.motif = psy::voices::buildMotif (root, sb, key, vSeed + (uint32_t) v * 101u, vRt[0].motif);
            if (firstStart || reseed || rt.orig.empty()) { rt.orig = rt.motif; rt.memory.clear(); }
            rt.hash = h;
            changed = true;
        }
        if (firstStart) { rt.pos = 0; rt.cycles = 0; rt.next = std::ceil (beatFrom / L - 1e-7) * L; rt.lastNote = -1; rt.lastBeat = -100.0; }
        if (rt.next < beatFrom - 8.0 || rt.next > beatTo + 8.0) rt.next = std::ceil (beatFrom / L - 1e-7) * L;
    }
    // 2) Knöpfe: MUTATE / EVOLVE / RESET (nur ungesperrte Stimmen)
    if (vReqMutate.exchange (false))
    {
        std::uniform_real_distribution<float> uni (0.0f, 1.0f);
        const float amt = std::max (0.2f, g.chaos);
        int done = 0;
        for (int pass = 0; pass < 2 && done == 0; ++pass)
            for (int v = 0; v < 5; ++v)
            {
                if (g.locked[(size_t) v] || ! voiceSettings (v).on) continue;
                if (pass == 0 && uni (vRng) > 0.35f + 0.5f * amt) continue;        // nicht jede Mutation trifft alle Stimmen
                voiceEvolveStep (vRt[(size_t) v], root, key, VoiceGlobals (g).withRepeat (0.0f), vRng, amt);
                ++done;
                if (pass == 1) break;
            }
        changed = true;
    }
    if (vReqEvolve.exchange (false))
    {
        for (int v = 0; v < 5; ++v)
            if (! g.locked[(size_t) v]) voiceEvolveStep (vRt[(size_t) v], root, key, g, vRng, std::max (0.1f, g.variation * 0.6f));
        changed = true;
    }
    if (vReqReset.exchange (false))
    {
        for (auto& rt : vRt) if (! rt.orig.empty()) { rt.motif = rt.orig; rt.memory.clear(); }
        changed = true;
    }
    // 3) abspielen
    int enabled = 0;
    for (int v = 0; v < 5; ++v) if (voiceSettings (v).on && g.audible[(size_t) v]) enabled |= 1 << v;
    // Steps aller Stimmen zeitlich geordnet (wichtig für Harmonie und Überlappung)
    for (int guard = 0; guard < 1024; ++guard)
    {
        int v = -1;
        for (int k = 0; k < 5; ++k) if (vRt[(size_t) k].next < beatTo && (v < 0 || vRt[(size_t) k].next < vRt[(size_t) v].next)) v = k;
        if (v < 0) break;
        auto& rt = vRt[(size_t) v];
        const auto s = voiceSettings (v);
        const double L = g.rate[(size_t) v];
        const double t = rt.next;
        const long long seg = (long long) std::floor (t / g.segBeats + 1e-9);
        vSegIdx = seg;
        vMask = voiceMaskFor (seg, g, vSeed, enabled);   // jedes Mal neu: LFOs auf „max. aktiv“ / „Auswahl“ wirken sofort
        if (t >= beatFrom - 1e-9)
        {
            const auto st = voiceStep (v, t, vRt, vRng, root, key, g, s, vMask, chordPcs, seg);
            if (st.note >= 0)
            {
                int smp = sampleFrom + (int) std::lround ((std::max (t, beatFrom) - beatFrom) * spb);
                smp = juce::jlimit (sampleFrom, std::max (sampleFrom, sampleTo - 1), smp);
                const float vel = juce::jlimit (0.01f, 1.0f, ((float) vMin + st.vel * (float) (vMax - vMin)) / 127.0f);
                for (int k = 0; k < st.ratchet; ++k)
                {
                    const double sub = st.ratchet > 1 ? L / st.ratchet : 0.0;
                    const double ln = st.ratchet > 1 ? sub * 0.8 : st.len;
                    const int ks = smp + (int) std::lround (sub * k * spb);
                    if (st.ch > 0) genNoteOn (st.ch, st.note, vel * (k == 0 ? 1.0f : 0.8f), ln * spb, ks);
                    else if (k == 0) seqNoteOn (st.note, vel, ln * spb, ks, channel);
                    else pendingOns.push_back ({ st.note, vel * 0.8f, ln * spb, sampleClock + ks });
                }
            }
        }
        ++rt.pos;
        const int len = std::max (1, (int) rt.motif.size());
        if (rt.pos % len == 0)
        {
            ++rt.cycles;
            if (! g.locked[(size_t) v])
            {
                psy::voices::evolve (rt.motif, root, s, key, vRng);   // kleine Entwicklung wie bisher
                if (g.evoSpeed > 0.001f)
                {
                    const int every = std::max (1, (int) std::lround (8.0f - 7.0f * g.evoSpeed));
                    std::uniform_real_distribution<float> uni (0.0f, 1.0f);
                    if (rt.cycles % every == 0 && uni (vRng) < g.mutProb) voiceEvolveStep (rt, root, key, g, vRng, g.variation);
                }
            }
            changed = true;
        }
        rt.next += L;
    }
    vRoot = root;
    vRunning = true;
    // Ansicht
    {
        VoicesView vv;
        for (int v = 0; v < 5; ++v)
        {
            if (changed) vv.motifs[(size_t) v] = vRt[(size_t) v].motif;
            vv.pos[(size_t) v] = vRt[(size_t) v].motif.empty() ? 0 : vRt[(size_t) v].pos % (int) vRt[(size_t) v].motif.size();
            vv.lastNote[(size_t) v] = vRt[(size_t) v].lastNote;
            vv.lastBeat[(size_t) v] = vRt[(size_t) v].lastBeat;
            vv.memory[(size_t) v] = (int) vRt[(size_t) v].memory.size();
        }
        const juce::SpinLock::ScopedTryLockType sl (vLock);
        if (sl.isLocked())
        {
            if (changed) vView.motifs = vv.motifs;
            vView.pos = vv.pos;
            vView.lastNote = vv.lastNote;
            vView.lastBeat = vv.lastBeat;
            vView.memory = vv.memory;
            vView.activeMask = vMask;
            vView.nowBeat = beatTo;
            vView.running = true;
        }
    }
}

void FractalKeysProcessor::voicesDemo()
{
    const auto key = currentKey();
    std::vector<int> lead;
    for (int v = 0; v < 5; ++v)
    {
        vRt[(size_t) v].motif = psy::voices::buildMotif (66, voiceSettings (v), key, 50u + (uint32_t) v, lead);
        if (v == 0) lead = vRt[0].motif;
        vView.motifs[(size_t) v] = vRt[(size_t) v].motif;
        vView.pos[(size_t) v] = 3;
        vView.lastNote[(size_t) v] = vRt[(size_t) v].motif[3] >= 0 ? vRt[(size_t) v].motif[3] : 66;
        vView.lastBeat[(size_t) v] = 10.0 - 0.3 * v;
        vView.memory[(size_t) v] = v % 3;
    }
    vView.activeMask = 0b01011;
    vView.nowBeat = 10.1;
    vView.running = true;
}

// MIDI-Eingang: welcher gehaltene Ton ist der Grundton? (Erste / Tiefste / Akkord-Grundton / Letzte)
int FractalKeysProcessor::inputRootNote (const std::vector<HeldKey>& keys) const
{
    if (keys.empty()) return -1;
    switch (param ("inRoot"))
    {
        case 1: { int lo = 127; for (auto& k : keys) lo = std::min (lo, k.inNote); return lo; }
        case 2:
        {
            std::vector<int> ns; int lo = 127;
            for (auto& k : keys) { ns.push_back (k.inNote); lo = std::min (lo, k.inNote); }
            const auto r = psy::chord::detect (ns);
            if (r.root < 0) return keys.front().inNote;
            int n = lo - psy::posMod (lo - r.root, 12);   // Grundton im Bassbereich (≤ tiefste Taste)
            return juce::jlimit (0, 127, n);
        }
        case 3: return keys.back().inNote;
        default: return keys.front().inNote;
    }
}

std::vector<NoteEvent> FractalKeysProcessor::renderVoices (double beats) const
{
    std::vector<NoteEvent> out;
    for (auto& t : renderVoiceTracks (beats)) out.insert (out.end(), t.begin(), t.end());
    return out;
}

// eine Notenliste pro Stimme (Mute/Solo beachtet) – für den Mehrspur-Export; gleiche Regeln wie live
std::vector<std::vector<NoteEvent>> FractalKeysProcessor::renderVoiceTracks (double beats) const
{
    std::vector<std::vector<NoteEvent>> tracks (5);
    const auto key = currentKey();
    const int root = 60 + key.root + (baseOctave() - 3) * 12;
    const auto g = voiceGlobals();
    std::mt19937 rng (1234u);
    std::array<VoiceRt, 5> rts;
    std::vector<int> lead;
    int enabled = 0;
    for (int v = 0; v < 5; ++v)
    {
        const auto s = voiceSettings (v);
        psy::voices::Settings sb = s;
        sb.chaos = 1.0f - (1.0f - s.chaos) * (1.0f - g.chaos * 0.6f);
        rts[(size_t) v].motif = psy::voices::buildMotif (root, sb, key, 777u + (uint32_t) v * 101u, lead);
        if (v == 0) lead = rts[0].motif;
        rts[(size_t) v].lastBeat = -100.0;
        if (s.on && g.audible[(size_t) v]) enabled |= 1 << v;
    }
    long long segIdx = -1;
    int mask = 0;
    for (int guard = 0; guard < 20000; ++guard)
    {
        int v = -1;
        for (int k = 0; k < 5; ++k) if (rts[(size_t) k].next < beats - 1e-6 && (v < 0 || rts[(size_t) k].next < rts[(size_t) v].next)) v = k;
        if (v < 0) break;
        auto& rt = rts[(size_t) v];
        const auto s = voiceSettings (v);
        const double t = rt.next, L = g.rate[(size_t) v];
        const long long seg = (long long) std::floor (t / g.segBeats + 1e-9);
        if (seg != segIdx) { segIdx = seg; mask = voiceMaskFor (seg, g, 777u, enabled); }
        const auto st = voiceStep (v, t, rts, rng, root, key, g, s, mask, {}, seg);
        if (st.note >= 0)
            for (int k = 0; k < st.ratchet; ++k)
            {
                const double sub = st.ratchet > 1 ? L / st.ratchet : 0.0;
                tracks[(size_t) v].push_back ({ t + sub * k, st.ratchet > 1 ? sub * 0.8 : st.len, st.note, juce::jlimit (0.05f, 1.0f, st.vel * (k == 0 ? 0.95f : 0.75f)) });
            }
        ++rt.pos;
        if (rt.pos % std::max (1, (int) rt.motif.size()) == 0)
        {
            ++rt.cycles;
            if (! g.locked[(size_t) v])
            {
                psy::voices::evolve (rt.motif, root, s, key, rng);
                if (g.evoSpeed > 0.001f && rt.cycles % std::max (1, (int) std::lround (8.0f - 7.0f * g.evoSpeed)) == 0
                    && std::uniform_real_distribution<float> (0.0f, 1.0f) (rng) < g.mutProb)
                {
                    voiceEvolveStep (rt, root, key, g, rng, g.variation);
                }
            }
        }
        rt.next += L;
    }
    return tracks;
}

// Verwandlungen auf das ganze Pattern bzw. den markierten Bereich
juce::String FractalKeysProcessor::transformPattern (int type, const std::vector<int>& selection)
{
    auto p = getPattern();
    if (p.length() == 0) return {};
    int lo = 0, hi = p.length() - 1;
    if (! selection.empty())
    {
        lo = juce::jlimit (0, p.length() - 1, *std::min_element (selection.begin(), selection.end()));
        hi = juce::jlimit (lo, p.length() - 1, *std::max_element (selection.begin(), selection.end()));
    }
    if (! psy::transform::apply (p, type, lo, hi, currentKey(), (uint32_t) juce::Random::getSystemRandom().nextInt()))
        return U8 ("Keine Noten im Bereich.");
    patternFromImport = true;   // Regler sollen das Ergebnis nicht überschreiben
    setPattern (p, true);
    return U8 ("Verwandelt: ") + U8 (psy::transform::names()[(size_t) juce::jlimit (0, (int) psy::transform::NumTypes - 1, type)])
           + (selection.empty() ? U8 ("  (ganzes Pattern)") : U8 ("  (nur Auswahl)")) + U8 ("  – Cmd+Z = zurück");
}

// Bass-Fill auf Knopfdruck (neue Fill-Logik, core/BassFill.h): mit Auswahl genau die markierten Beats, ohne Auswahl
// die eingestellten letzten Beats (Fill-Länge, Fill wo). Nur dieser Bereich ändert sich; Kick-Plätze, Handwerte und
// gesperrte Noten bleiben. Kein Glide-Durchlauf danach – alles außerhalb des Bereichs bleibt bitgleich.
juce::String FractalKeysProcessor::fillSelection (const std::vector<int>& selection)
{
    auto p = getPattern();
    if (p.length() == 0) return U8 ("Kein Pattern vorhanden.");
    const int n = std::max (1, currentKey().size());
    const int spb = std::max (1, juce::roundToInt (1.0 / stepLengthBeats ("patRate")));
    const int fillType = param ("genFill");
    if (fillType <= 0) return U8 ("Bass-Fill steht auf „Aus“ – bitte einen Fill-Charakter wählen.");
    bassfill::Params bp;
    bp.character = bassfill::characterFromFillType (fillType, bassSeed);
    bp.stepsPerBeat = spb; bp.scaleSize = n; bp.homeDegree = currentGeneratorSettings().lowestOctave * n; bp.seed = bassSeed;
    bassfill::Result r;
    if (! selection.empty())
    {
        const int lo = juce::jlimit (0, p.length() - 1, *std::min_element (selection.begin(), selection.end()));
        const int hi = juce::jlimit (0, p.length() - 1, *std::max_element (selection.begin(), selection.end()));
        const int begin = (lo / spb) * spb, end = std::min (p.length(), (hi / spb + 1) * spb);   // ganze Beats
        r = bassfill::apply (p, begin, end, bp);
    }
    else
        r = bassfill::applyAtBarEnds (p, bp, param ("genFillLen"), spb * 4, param ("genFillWhere"));
    if (r.notes == 0) return U8 (r.text.empty() ? "Fill: nichts zu tun." : r.text.c_str());
    patternFromImport = true;
    setPattern (p, true);
    return U8 (r.text.c_str());
}

bool FractalKeysProcessor::regeneratePreview()
{
    // Gleicher Zufallswert wie beim letzten Würfeln -> beim Drehen ändert sich nur, was der Regler beeinflusst.
    if (patternFromImport) return false;
    if (isLead()) { setPattern (withLocks (withGlide (makeLeadPattern())), false); return true; }
    if (isBass()) { setPattern (withLocks (withGlide (makeBassPattern())), false); return true; }
    const auto old = getPattern();
    generator.setSeed (genSeed);
    setPattern (withGlide (generator.generate (currentGeneratorSettings(), currentKey().size(), &old)), false);
    return true;
}

void FractalKeysProcessor::commitPreview()
{
    history.push (getPattern());
}

void FractalKeysProcessor::diceRhythm()
{
    if (isBass()) { dice(); return; }
    if (isLead())
    {
        leadRhythmSeed = (uint32_t) juce::Random::getSystemRandom().nextInt();
        leadAnswerSeed = (uint32_t) juce::Random::getSystemRandom().nextInt();
        leadOverride.clear();
        patternFromImport = false;
        setPattern (withLocks (withGlide (makeLeadPattern())), true);
        return;
    }
    setPattern (withGlide (generator.rerollRhythm (currentGeneratorSettings(), getPattern())), true);
}

void FractalKeysProcessor::diceNotes()
{
    if (isBass())
    {
        // gleicher Rhythmus, neue Töne
        auto p = getPattern();
        const auto fresh = (bassSeed = (uint32_t) juce::Random::getSystemRandom().nextInt(), makeBassPattern());
        if (fresh.length() == p.length())
            for (int i = 0; i < p.length(); ++i)
                if (p.steps[(size_t) i].on && fresh.steps[(size_t) i].on && ! p.steps[(size_t) i].locked)
                    p.steps[(size_t) i].degree = fresh.steps[(size_t) i].degree;
        setPattern (withGlide (fresh.length() == p.length() ? p : fresh), true);
        return;
    }
    if (isLead())
    {
        // neue Töne, gleicher Rhythmus (auch nach Tauschen/Teilen)
        const auto s = currentLeadSettings();
        leadOverride = lead::blocksFromPattern (getPattern(), s.phrase);
        leadOverrideLevel = s.level;
        leadOverridePhrase = s.phrase;
        leadPitchSeed = (uint32_t) juce::Random::getSystemRandom().nextInt();
        patternFromImport = false;
        setPattern (withLocks (withGlide (makeLeadPattern())), true);
        return;
    }
    setPattern (withGlide (generator.rerollNotes (currentGeneratorSettings(), currentKey().size(), getPattern())), true);
}

void FractalKeysProcessor::historyBack()    { endNoteEdit(); const juce::ScopedValueSetter<bool> svs (pcBypass, true); if (auto* p = history.back())    setPattern (*p, false); }   // laufende Mausrad-Bearbeitung erst abschließen; 26.12.: exakt, ohne Kurve
void FractalKeysProcessor::historyForward() { endNoteEdit(); const juce::ScopedValueSetter<bool> svs (pcBypass, true); if (auto* p = history.forward()) setPattern (*p, false); }

juce::File FractalKeysProcessor::writeMidiFile() const
{
    const auto key = currentKey();
    const auto p = getPattern();
    static const int loopCounts[] = { 1, 2, 4, 8, 16 };
    const int loops = loopCounts[juce::jlimit (0, 4, param ("expLoops"))];
    const bool evolve = flag ("expEvolve") && loops > 1 && ! isLead();   // Lead: Wiederholung/Antwort steckt im Pattern
    const bool modLive = param ("modMode") == 2;   // 15.12.: MIDI-Modifier LIVE – jede Wiederholung im Clip eigene Werte
    const bool bass = (Category) param ("cat") == Category::Bassline;
    const uint32_t seed = (uint32_t) juce::Time::currentTimeMillis();
    uint32_t varSeed = 1;
    { const juce::SpinLock::ScopedLockType sl (patternLock); varSeed = cyclesSeed; }   // Varianten wie in der Pianoroll angezeigt
    const double stepBeats = stepLengthBeats ("patRate");
    const int ppq = 960;

    juce::MidiMessageSequence seq;
    const int ch = param ("channel");
    std::vector<NoteEvent> notes;
    const bool journeyExport = param ("mode") < 2 && journeyActive();
    const bool arpExport = param ("mode") < 2 && (arpEngaged() || progressionActive());
    double unitBeats = stepBeats;
    const bool dialogExport = dialogActive();
    bool patternNotes = false;   // reines Pattern (Generator) – nur dort wirkt die Beziehungs-Engine
    if (generatorsActive())
        return writeGeneratorsMidiFile();
    if (melodyActive())
        return writeMelodyMidiFile();   // MELODIE: die letzte Darbietung, genau wie gesendet
    if (voicesActive() && flag ("vTracks"))
    {
        // eine Spur pro Stimme, jede auf ihrem MIDI-Kanal
        const auto vt = renderVoiceTracks (16.0 * loops / 4.0);
        std::vector<std::pair<juce::String, std::vector<NoteEvent>>> tracks;
        std::vector<int> chans;
        for (int v = 0; v < 5; ++v)
        {
            if (vt[(size_t) v].empty()) continue;
            const auto s = voiceSettings (v);
            tracks.push_back ({ "Stimme " + juce::String (v + 1) + " " + juce::String::fromUTF8 (psy::voices::typeNames()[(size_t) s.type]), vt[(size_t) v] });
            const int vc = param (("v" + juce::String (v + 1) + "Ch").toRawUTF8());
            chans.push_back (vc > 0 ? vc : ch);
        }
        if (! tracks.empty()) return writeTracksFile (tracks, "FractalKeys Stimmen " + juce::String ((int) tracks.size()) + " Spuren", chans);
    }
    if (voicesActive())
    {
        notes = renderVoices (16.0 * loops / 4.0 * 1.0 + 0.0);   // so viele Takte wie "Wiederh."
        unitBeats = 1.0;
    }
    else if (dialogExport && param ("dlgMode") == 0)
        return writeDialogMidiFile();
    else if (param ("mode") < 2 && helixActive())
        return writeHelixMidiFile();
    else if (dialogExport)
    {
        notes = renderDialog();
        unitBeats = 1.0;
    }
    else if (journeyExport)
    {
        notes = renderJourney();   // die ganze Reise (aktive Kapitel) einmal
        unitBeats = 1.0;
    }
    else if (arpExport)
    {
        double arpBeats = 4.0 * loops;           // 1 Takt pro Wiederholung
        if (progressionActive())
        {
            // Akkordfolge: immer die ganze Folge (auch länger als 4 Takte), auf volle Durchläufe aufgerundet
            std::array<double, maxProg> lens {};
            const int nl = psy::chordplus::computeLens (getProgression(), lenSettings(), 0, lens);
            double folge = 0.0;
            for (int i = 0; i < nl; ++i) folge += lens[(size_t) i];
            if (folge > 1e-6) arpBeats = std::max (folge, std::ceil (arpBeats / folge - 1e-9) * folge);
        }
        notes = renderArp (arpBeats, seed);
        unitBeats = 1.0;                         // Arp-Noten sind schon in Vierteln
    }
    else if (evolve)
    {
        patternNotes = true;
        // jeder Durchlauf bekommt seine eigene Variante -> der Clip entwickelt sich über den Track
        for (int l = 0; l < loops; ++l)
            // 11.12.: dieselben Varianten wie live (Wiederholung l = Variante l), damit man hört, was man im Clip bekommt
            for (auto n : patternToNotes (modLive ? liveModified (outputPattern (cycleVariant (p, l, bass, varSeed)), l) : outputPattern (cycleVariant (p, l, bass, varSeed)),
                                          key, exportBaseDegree(), 1, noteLengthFactor(), seed + (uint32_t) l * 7919u))
            {
                n.startSteps += (double) l * p.length();
                notes.push_back (n);
            }
    }
    else if (modLive)
    {
        // 15.12.: MIDI-Modifier LIVE im Clip – jede Wiederholung wie live mit eigenen Längen/Velocity
        patternNotes = true;
        for (int l = 0; l < loops; ++l)
            for (auto n : patternToNotes (liveModified (outputPattern (p), l), key, exportBaseDegree(), 1, noteLengthFactor(), seed + (uint32_t) l * 7919u))
            {
                n.startSteps += (double) l * p.length();
                notes.push_back (n);
            }
    }
    else
    {
        patternNotes = true;
        notes = patternToNotes (outputPattern (p), key, exportBaseDegree(), loops, noteLengthFactor(), seed);   // Phase 7: Wahrscheinlichkeit einmal ausgewürfelt
    }

    // Beziehungs-Engine im Export (nur Bassline, alles aus = wie bisher): Kick-Regel, Bass folgt Akkorden, Lead-Partner als 2. Spur
    std::vector<NoteEvent> duoNotes;
    if (patternNotes && bass && p.length() > 0)
    {
        namespace rel = psy::relations;
        const int nDeg = key.size();
        auto chordShift = [&] (double beat) { const int r = flag ("relChord") ? progRootAtBeat (beat) : -1; return r >= 0 ? rel::degreeForRoot (key, r) : 0; };
        const int kr = param ("relKick"), kg = param ("relKickGrid");
        notes.erase (std::remove_if (notes.begin(), notes.end(), [&] (const NoteEvent& n) { return ! rel::bassAllowed (n.startSteps * unitBeats, kr, kg); }), notes.end());
        if (flag ("relChord"))
            for (auto& n : notes) n.note = key.degreeToNote (key.nearestDegree (n.note) + chordShift (n.startSteps * unitBeats));
        psy::Pattern duo;
        { const juce::SpinLock::ScopedLockType sl (patternLock); duo = duoPattern; }
        if (flag ("relDuo") && duo.length() > 0)
            for (int l = 0; l < loops; ++l)
                for (int i = 0; i < p.length(); ++i)
                {
                    const auto& st = p.steps[(size_t) i];
                    const int di = i % duo.length();
                    const auto& ds = duo.steps[(size_t) di];
                    const double at = (double) (l * p.length() + i);
                    if (! rel::duoPlays (param ("relDuoMode"), ds.on, st.on, st.velocity >= 0.8f)) continue;
                    const int deg = exportBaseDegree() + param ("relDuoOct") * nDeg + ds.degree + chordShift (at * unitBeats);
                    duoNotes.push_back ({ at, duo.lengthWithFactor (di, noteLengthFactor()), key.degreeToNote (deg), juce::jlimit (0.05f, 1.0f, ds.velocity) });
                }
    }

    // Swing auch im Export (Pattern: jeder zweite Step später)
    if (! journeyExport && ! arpExport && value ("swing") > 0.001f)
        for (auto& n : notes)
        {
            const double st = n.startSteps;
            if (std::abs (st - std::round (st)) < 1e-6 && ((int64_t) std::llround (st) & 1) != 0) n.startSteps += value ("swing");
        }
    if (! journeyExport && ! arpExport && value ("swing") > 0.001f)
        for (auto& n : duoNotes)
            if (std::abs (n.startSteps - std::round (n.startSteps)) < 1e-6 && ((int64_t) std::llround (n.startSteps) & 1) != 0) n.startSteps += value ("swing");
    for (auto* v : { &notes, &duoNotes })
    {
        for (auto& n : *v) { n.startSteps *= unitBeats; n.lengthSteps *= unitBeats; }
        // Phase 11 + Energieverlauf: gleiche Entscheidung wie live an derselben Position
        v->erase (std::remove_if (v->begin(), v->end(), [this] (NoteEvent& n)
        {
            float vm = 1.0f;
            const bool keep = psy::density::keeps (relDensityAt (n.startSteps, vm), n.startSteps);
            n.velocity = juce::jlimit (0.01f, 1.0f, n.velocity * vm);
            return ! keep;
        }), v->end());
    }
    notes = psy::midiexport::cleanNotes (notes);   // keine doppelten Events, keine überlappenden gleichen Töne
    unitBeats = 1.0;
    for (auto& n : notes)
    {
        const double on  = n.startSteps * unitBeats * ppq;
        const double off = (n.startSteps + n.lengthSteps) * unitBeats * ppq;   // Notenlänge ist schon eingerechnet (Glide-Noten überlappen)
        const int xn = masterNote (n.note);
        if (xn < 0) continue;   // Master Oktave: außerhalb des MIDI-Bereichs nicht exportieren
        auto mOn = juce::MidiMessage::noteOn (ch, xn, masterVelocity (n.velocity));
        mOn.setTimeStamp (on);
        auto mOff = juce::MidiMessage::noteOff (ch, xn);
        mOff.setTimeStamp (std::max (on + 1.0, off));
        seq.addEvent (mOn);
        seq.addEvent (mOff);
    }
    seq.sort();
    seq.updateMatchedPairs();

    juce::MidiFile file;
    file.setTicksPerQuarterNote (ppq);
    file.addTrack (seq);
    if (! duoNotes.empty())   // Lead-Partner als zweite Spur auf seinem Kanal
    {
        juce::MidiMessageSequence seq2;
        const int dch = param ("relDuoCh");
        for (auto& n : psy::midiexport::cleanNotes (duoNotes))
        {
            const double on = n.startSteps * ppq, off = (n.startSteps + n.lengthSteps) * ppq;
            const int xn = masterNote (n.note);
            if (xn < 0) continue;
            auto mOn = juce::MidiMessage::noteOn (dch, xn, masterVelocity (n.velocity)); mOn.setTimeStamp (on);
            auto mOff = juce::MidiMessage::noteOff (dch, xn); mOff.setTimeStamp (std::max (on + 1.0, off));
            seq2.addEvent (mOn); seq2.addEvent (mOff);
        }
        seq2.sort(); seq2.updateMatchedPairs();
        file.addTrack (seq2);
    }

    static const char* rootNames[] = { "C", "Cis", "D", "Dis", "E", "F", "Fis", "G", "Gis", "A", "Ais", "H" };
    auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("FractalKeys");
    dir.createDirectory();
    const juce::String name = juce::File::createLegalFileName (
        juce::String (journeyExport ? "FractalKeys Stern-Reise " : arpExport ? "FractalKeys Arp " : "FractalKeys Lead ") + juce::String (rootNames[key.root]) + " "
        + juce::String::fromUTF8 (allScales()[(size_t) key.scale].name) + " "
        + juce::String (juce::Time::getCurrentTime().toMilliseconds() % 100000) + ".mid");
    auto f = dir.getChildFile (name);
    f.deleteFile();
    if (auto out = f.createOutputStream())
        file.writeTo (*out);
    return f;
}

// Standard-MIDI-File mit einer oder mehreren Spuren (Tempo + Takt aus der DAW in der ersten Spur)
juce::File FractalKeysProcessor::writeSingleChordMidiFile (int idx) const
{
    const auto prog = getProgression();
    if (idx < 0 || idx >= (int) prog.size()) return {};
    const int transpose = (baseOctave() - 3) * 12;   // wie renderArp (Export der Folge)
    const auto chord = progressionChordNotes (idx, transpose);
    const double L = chordBeats (prog[(size_t) idx]);
    const double strumStep = 0.0625 * (double) value ("progStrum");
    const bool down = param ("progStrumDir") == 1;
    std::vector<NoteEvent> ev;
    for (size_t i = 0; i < chord.size(); ++i)
    {
        const double d = (strumStep > 0.0 && chord.size() > 1) ? strumDelay (chord, i, down, strumStep) : 0.0;
        ev.push_back ({ d, L * 0.97 - d, chord[i], 0.85f });
    }
    juce::String name = juce::String::fromUTF8 (psy::chordName (prog[(size_t) idx]).c_str());
    name = name.replaceCharacters ("#/", "sx");
    return writeTracksFile ({ { name, ev } }, "FractalKeys Akkord " + name, { param ("channel") });
}

juce::File FractalKeysProcessor::writeTracksFile (const std::vector<std::pair<juce::String, std::vector<NoteEvent>>>& tracks,
                                                 const juce::String& fileStem, const std::vector<int>& channels) const
{
    const int ppq = 960;
    std::vector<NoteEvent> all;
    for (auto& t : tracks) all.insert (all.end(), t.second.begin(), t.second.end());
    const double endTick = psy::midiexport::barLength (all) * ppq;

    juce::MidiFile file;
    file.setTicksPerQuarterNote (ppq);
    bool first = true;
    for (size_t ti = 0; ti < tracks.size(); ++ti)
    {
        const auto& t = tracks[ti];
        const int ch = ti < channels.size() ? juce::jlimit (1, 16, channels[ti]) : param ("channel");   // MIDI-Kanal pro Spur
        juce::MidiMessageSequence seq;
        auto name = juce::MidiMessage::textMetaEvent (3, t.first);
        name.setTimeStamp (0.0);
        seq.addEvent (name);
        if (first)
        {
            auto tempo = juce::MidiMessage::tempoMetaEvent (juce::roundToInt (60000000.0 / juce::jlimit (20.0, 400.0, lastBpm.load())));
            tempo.setTimeStamp (0.0);
            seq.addEvent (tempo);
            auto sig = juce::MidiMessage::timeSignatureMetaEvent (4, 4);
            sig.setTimeStamp (0.0);
            seq.addEvent (sig);
        }
        first = false;
        auto kept = t.second;   // Phase 11: Dichte global auch im Mehrspur-Export
        { const double dens = (double) value ("densAll");
          kept.erase (std::remove_if (kept.begin(), kept.end(), [dens] (const NoteEvent& n) { return ! psy::density::keeps (dens, n.startSteps); }), kept.end()); }
        for (auto& n : psy::midiexport::cleanNotes (kept))
        {
            const double on = n.startSteps * ppq, off = (n.startSteps + n.lengthSteps) * ppq;
            const int xn = masterNote (n.note);
            if (xn < 0) continue;
            auto mOn = juce::MidiMessage::noteOn (ch, xn, masterVelocity (juce::jlimit (1.0f / 127.0f, 1.0f, n.velocity)));
            mOn.setTimeStamp (on);
            auto mOff = juce::MidiMessage::noteOff (ch, xn);
            mOff.setTimeStamp (std::max (on + 1.0, off));
            seq.addEvent (mOn);
            seq.addEvent (mOff);
        }
        auto end = juce::MidiMessage::endOfTrack();
        end.setTimeStamp (endTick);   // Länge auf ganze Takte
        seq.addEvent (end);
        seq.sort();
        seq.updateMatchedPairs();
        file.addTrack (seq);
    }
    auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("FractalKeys");
    dir.createDirectory();
    auto f = dir.getChildFile (juce::File::createLegalFileName (fileStem + " " + juce::String (juce::Time::getCurrentTime().toMilliseconds() % 100000) + ".mid"));
    f.deleteFile();
    if (auto out = f.createOutputStream())
        file.writeTo (*out);
    return f;
}

// Generatoren: alle aktiven (hörbaren) Slots, ein Zyklus (4 Takte); auf Wunsch eine Spur pro Generator mit eigenem Kanal
juce::File FractalKeysProcessor::writeGeneratorsMidiFile() const
{
    // die Reise exportieren: so viele Durchläufe (je 4 Takte) wie "Wiederh."
    static const int loopCounts[] = { 1, 2, 4, 8, 16 };
    const int passes = loopCounts[juce::jlimit (0, 4, param ("expLoops"))];
    std::vector<std::vector<psy::gen::Event>> all ((size_t) kNumGen);
    for (int ps = 0; ps < passes; ++ps)
    {
        const auto one = renderGenerators (60 + currentKey().root + (baseOctave() - 3) * 12, ps, true);
        for (int k = 0; k < kNumGen; ++k)
            for (auto e : one[(size_t) k]) { e.start += 16.0 * ps; all[(size_t) k].push_back (e); }
    }
    std::vector<std::pair<juce::String, std::vector<NoteEvent>>> tracks;
    std::vector<int> chans;
    std::vector<NoteEvent> merged;
    for (int k = 0; k < kNumGen; ++k)
    {
        std::vector<NoteEvent> notes;
        const auto layer = chordLayerSettings (LayerZentrale);   // Phase 6: Akkord-Ebene auch im Export
        for (auto& e : all[(size_t) k])
        {
            for (int x : e.notes) notes.push_back ({ e.start, e.length, x, e.vel });
            if (e.notes.size() == 1 && psy::chordlayer::shouldLayer (layer, e.start))
                for (int x : psy::chordlayer::addedNotes (currentKey(), e.notes.front(), layer)) notes.push_back ({ e.start, e.length, x, e.vel * 0.8f });
        }
        if (notes.empty()) continue;
        const auto s = generatorSlot (k);
        tracks.push_back ({ "G" + juce::String (k + 1) + " " + juce::String::fromUTF8 (psy::gen::typeNames()[(size_t) s.type]) + " (" + psy::gen::outputNames()[(size_t) s.output] + ")", notes });
        chans.push_back (param (("g" + juce::String (k + 1) + "Ch").toRawUTF8()));
        merged.insert (merged.end(), notes.begin(), notes.end());
    }
    if (tracks.empty()) tracks.push_back ({ "Generatoren", {} });
    if (! flag ("gTracks") && tracks.size() > 1)
        return writeTracksFile ({ { "Generatoren", merged } }, "FractalKeys Generatoren");
    return writeTracksFile (tracks, juce::String ("FractalKeys Generatoren ") + juce::String ((int) tracks.size()) + " Spuren", chans);
}

// Dialog (Call & Response): ORIGINAL / RESPONSE / COMPLETE – als 1 oder 2 Spuren (Standard-MIDI-File Typ 1)
juce::File FractalKeysProcessor::writeDialogMidiFile() const
{
    using namespace psy::midiexport;
    const auto v = getDialogView();
    const auto kind = (DialogKind) juce::jlimit (0, 2, param ("dlgExport"));
    const auto t = dialogExport (v.phrase, v.response, v.phraseShift, v.respStart, kind);
    static const char* kindFile[] = { "Original", "Response", "Complete" };
    const bool two = flag ("dlgTwoTracks") && kind == DialogKind::Complete;
    if (two)
        return writeTracksFile ({ { "User Input", t.user }, { "Generated Response", t.response } },
                                juce::String ("FractalKeys Dialog ") + kindFile[(int) kind] + " 2 Spuren");
    auto all = t.user;
    all.insert (all.end(), t.response.begin(), t.response.end());
    static const char* names[] = { "User Input", "Generated Response", "Dialog" };
    return writeTracksFile ({ { names[(int) kind], all } }, juce::String ("FractalKeys Dialog ") + kindFile[(int) kind]);
}

// Helix: ein Zyklus (4 Takte); Dual auf Wunsch als zwei Spuren (Stimme A / B)
juce::File FractalKeysProcessor::writeHelixMidiFile() const
{
    std::vector<NoteEvent> a, b;
    const auto layer = chordLayerSettings (LayerHelix);   // Phase 6: Akkord-Ebene auch im Export
    for (auto& e : renderHelix())
    {
        for (int k = 0; k < std::max (1, e.ratchet); ++k)
        {
            const double len = e.length / std::max (1, e.ratchet);
            (e.voice == 0 ? a : b).push_back ({ e.start + k * len, len * (e.ratchet > 1 ? 0.8 : 1.0), e.note, e.vel });
        }
        if (e.ratchet <= 1 && psy::chordlayer::shouldLayer (layer, std::fmod (e.start, 16.0)))
            for (int x : psy::chordlayer::addedNotes (currentKey(), e.note, layer)) (e.voice == 0 ? a : b).push_back ({ e.start, e.length, x, e.vel * 0.8f });
    }
    const bool dual = param ("helixMode") == psy::helix::Dual;
    if (dual && flag ("helixTwoTracks"))
        return writeTracksFile ({ { "Helix A", a }, { "Helix B", b } }, "FractalKeys Helix Dual 2 Spuren");
    a.insert (a.end(), b.begin(), b.end());
    return writeTracksFile ({ { "Helix", a } }, juce::String ("FractalKeys Helix ") + psy::helix::modeNames()[(size_t) param ("helixMode")]);
}

// ============================================================================
//  MIDI-Import, Variieren, Presets (GUI-Thread)
// ============================================================================
float FractalKeysProcessor::noteLengthFactor() const
{
    return juce::jlimit (0.1f, 2.0f, value ("noteLen") / 100.0f);
}

void FractalKeysProcessor::setParamIndex (const char* id, int index)
{
    if (auto* p = apvts.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 ((float) index));
        p->endChangeGesture();
    }
}

juce::String FractalKeysProcessor::importMelody (const std::vector<MelodyNote>& notes, const Key* forcedKey,
                                                 const juce::String& name)
{
    if (notes.empty())
        return U8 ("Keine Noten gefunden.");

    Key key;
    juce::String keyInfo;
    if (forcedKey != nullptr)
        key = *forcedKey;
    else
    {
        const auto guess = detectKey (notes);
        key = guess.key;
        if (guess.outOfScale > 0)
            keyInfo = U8 (" · ") + juce::String (guess.outOfScale) + U8 (" Töne an die Skala angepasst");
    }
    setParamIndex ("root", key.root);
    setParamIndex ("scale", key.scale);

    const int base = exportBaseDegree();   // gleiche Oktave wie Anzeige und Export (C1 bleibt C1)
    auto p = melodyToPattern (notes, key, stepLengthBeats ("patRate"), base, 128);
    if (flag ("pcOn")) setParamValue (apvts, "pcOn", 0.0f);   // 26.12.: geladenes Material bleibt exakt – die Tonhöhen-Kurve schaltet sich aus
    setPattern (p, true);
    patternFromImport = true;
    lastPresetName = name;

    return name + U8 (" geladen: ") + juce::String (noteNames()[(size_t) key.root]) + " "
           + U8 (allScales()[(size_t) key.scale].name) + U8 (", ") + juce::String (p.length()) + " Steps" + keyInfo;
}

juce::String FractalKeysProcessor::importMidiFile (const juce::File& file)
{
    juce::FileInputStream in (file);
    juce::MidiFile mf;
    if (! in.openedOk() || ! mf.readFrom (in))
        return U8 ("Konnte die MIDI-Datei nicht lesen.");

    const int tpq = mf.getTimeFormat();
    if (tpq <= 0)
        return U8 ("Dieses MIDI-Zeitformat (SMPTE) wird nicht unterstützt.");

    std::vector<MelodyNote> notes;
    for (int t = 0; t < mf.getNumTracks(); ++t)
    {
        juce::MidiMessageSequence seqCopy (*mf.getTrack (t));
        seqCopy.updateMatchedPairs();
        for (int i = 0; i < seqCopy.getNumEvents(); ++i)
        {
            auto* ev = seqCopy.getEventPointer (i);
            if (! ev->message.isNoteOn()) continue;
            if (ev->message.getChannel() == 10) continue;            // Drums ignorieren
            const double start = ev->message.getTimeStamp() / tpq;
            double end = start + 0.25;
            if (ev->noteOffObject != nullptr) end = ev->noteOffObject->message.getTimeStamp() / tpq;
            notes.push_back ({ start, std::max (0.02, end - start), ev->message.getNoteNumber(),
                               ev->message.getFloatVelocity() });
        }
    }
    return importMelody (notes, nullptr, file.getFileNameWithoutExtension());
}

// ============================================================================
//  Melody & Chord Library – eigener Ordner, eigene Dateien, nichts gemeinsam mit den Bassline-Presets
// ============================================================================
juce::File FractalKeysProcessor::chordLibraryFolder()
{
    auto dir = presetFolder().getParentDirectory().getChildFile ("Melody-Chord-Library");
    dir.createDirectory();
    return dir;
}

static juce::var libPresetToVar (const psy::library::Preset& p)
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("name", juce::String::fromUTF8 (p.name.c_str()));
    o->setProperty ("genre", juce::String::fromUTF8 (p.genre.c_str()));
    o->setProperty ("mood", juce::String::fromUTF8 (p.mood.c_str()));
    o->setProperty ("scale", juce::String::fromUTF8 (p.scale.c_str()));
    o->setProperty ("root", p.root);
    o->setProperty ("minor", p.minor);
    o->setProperty ("bpm", p.bpm);
    o->setProperty ("kind", p.kind);
    o->setProperty ("rhythm", p.rhythm);
    juce::Array<juce::var> mel, ch;
    for (auto& n : p.melody) mel.add (juce::Array<juce::var> { n.start, n.len, n.note, (double) n.vel });
    for (auto& c : p.chords) ch.add (juce::Array<juce::var> { c.chord.pack(), c.beats });
    o->setProperty ("melody", mel);
    o->setProperty ("chords", ch);
    return juce::var (o);
}

static bool libPresetFromVar (const juce::var& v, psy::library::Preset& p)
{
    if (! v.isObject()) return false;
    p = {};
    p.factory = false;
    p.name = v["name"].toString().toStdString();
    p.genre = v["genre"].toString().toStdString();
    p.mood = v["mood"].toString().toStdString();
    p.scale = v["scale"].toString().toStdString();
    p.root = juce::jlimit (0, 11, (int) v["root"]);
    p.minor = (bool) v["minor"];
    p.bpm = juce::jlimit (20, 400, (int) v["bpm"]);
    p.kind = juce::jlimit (0, 2, (int) v["kind"]);
    p.rhythm = v.hasProperty ("rhythm") ? (int) v["rhythm"] : -1;
    if (auto* a = v["melody"].getArray())
        for (auto& e : *a)
            if (auto* q = e.getArray(); q != nullptr && q->size() >= 4)
                p.melody.push_back ({ (double) (*q)[0], std::max (0.02, (double) (*q)[1]), juce::jlimit (0, 127, (int) (*q)[2]), (float) (double) (*q)[3] });
    if (auto* a = v["chords"].getArray())
        for (auto& e : *a)
            if (auto* q = e.getArray(); q != nullptr && q->size() >= 2)
                p.chords.push_back ({ Chord::unpack ((int) (*q)[0]), std::max (0.25, (double) (*q)[1]) });
    if (p.chords.size() > (size_t) 16) p.chords.resize (16);
    return ! p.name.empty() && (! p.melody.empty() || ! p.chords.empty());
}

std::vector<psy::library::Preset> FractalKeysProcessor::userLibraryPresets() const
{
    std::vector<psy::library::Preset> out;
    auto files = chordLibraryFolder().findChildFiles (juce::File::findFiles, true, "*.fkmc");
    files.sort();
    for (auto& f : files)
    {
        psy::library::Preset p;
        if (libPresetFromVar (juce::JSON::parse (f.loadFileAsString()), p)) out.push_back (p);
    }
    return out;
}

juce::String FractalKeysProcessor::saveLibraryPreset (const psy::library::Preset& p) const
{
    const auto sub = p.kind == psy::library::KChords ? "Akkorde" : p.kind == psy::library::KMelody ? "Melodien" : "Melodie+Akkorde";
    auto dir = chordLibraryFolder().getChildFile (sub);
    dir.createDirectory();
    auto f = dir.getChildFile (juce::File::createLegalFileName (juce::String::fromUTF8 (p.name.c_str()))).withFileExtension ("fkmc");
    f = f.getNonexistentSibling (false);
    return f.replaceWithText (juce::JSON::toString (libPresetToVar (p))) ? U8 ("Gespeichert in der Library: ") + f.getFileNameWithoutExtension()
                                                                          : U8 ("Konnte nicht speichern.");
}

juce::StringArray FractalKeysProcessor::libraryFavourites()
{
    juce::StringArray fav;
    fav.addLines (chordLibraryFolder().getChildFile ("Favoriten.txt").loadFileAsString());
    fav.removeEmptyStrings();
    return fav;
}

void FractalKeysProcessor::setLibraryFavourite (const juce::String& name, bool fav)
{
    auto list = libraryFavourites();
    list.removeString (name);
    if (fav) list.add (name);
    chordLibraryFolder().getChildFile ("Favoriten.txt").replaceWithText (list.joinIntoString ("\n"));
}

// what: 0 = nur Melodie, 1 = nur Akkorde, 2 = beides. ownKey: in die eingestellte Tonart transponieren (sonst Original-Tonart übernehmen)
juce::String FractalKeysProcessor::loadLibraryPreset (const psy::library::Preset& p, int what, bool ownKey, int octave, double timeScale)
{
    namespace lib = psy::library;
    const bool wantMel = (what == 0 || what == 2) && ! p.melody.empty();
    const bool wantCh = (what == 1 || what == 2) && ! p.chords.empty();
    if (! wantMel && ! wantCh) return U8 ("Dieses Preset enthält das Gewünschte nicht.");
    lib::LoadOptions o;
    o.octave = octave;
    o.timeScale = timeScale;
    Key target = currentKey();
    if (ownKey) o.transpose = lib::shiftTo (p.root, target.root);
    else
    {
        target.root = p.root;
        const int sc = scaleIndexByName (p.scale);
        if (sc >= 0) target.scale = sc;
        setParamIndex ("root", target.root);
        setParamIndex ("scale", target.scale);
    }
    juce::StringArray info;
    if (wantCh)
    {
        auto ch = lib::chordsFor (p, o);
        if (ch.size() > (size_t) maxProg) ch.resize ((size_t) maxProg);
        setProgression (ch);
        setParamIndex ("progLenMode", psy::chordplus::LPerChord);   // Längen genau wie im Preset
        if (p.rhythm >= 0) setParamIndex ("progRhythm", p.rhythm);
        info.add (juce::String ((int) ch.size()) + U8 (" Akkorde"));
    }
    if (wantMel)
    {
        std::vector<MelodyNote> notes;
        for (auto& n : lib::melodyFor (p, o)) notes.push_back ({ n.start, n.len, n.note, n.vel });
        Key k = target;
        importMelody (notes, &k, juce::String::fromUTF8 (p.name.c_str()));
        info.add (U8 ("Melodie im GENERATOR-Pattern"));
        // Melodie wurde über genau diese Akkorde geschrieben: nicht zusätzlich den Akkorden folgen lassen
        if (wantCh) setParamValue (apvts, "progFollow", 0.0f);
    }
    lastPresetName = juce::String::fromUTF8 (p.name.c_str());
    return U8 ("Library: ") + lastPresetName + U8 (" geladen (") + info.joinIntoString (" + ") + U8 (") · ")
           + juce::String (noteNames()[(size_t) target.root]) + (ownKey ? U8 (" (deine Tonart)") : U8 (" (Original-Tonart)"));
}

// MIDI-Datei analysieren: Melodie / Akkorde erkennen, Basslines aussortieren, als eigene Library-Presets speichern
juce::String FractalKeysProcessor::importLibraryMidi (const juce::File& file, psy::library::Analysis* out, std::vector<psy::library::Preset>* made)
{
    namespace lib = psy::library;
    juce::FileInputStream in (file);
    juce::MidiFile mf;
    if (! in.openedOk() || ! mf.readFrom (in) || mf.getTimeFormat() <= 0) return U8 ("Konnte die MIDI-Datei nicht lesen.");
    const int tpq = mf.getTimeFormat();
    std::vector<std::vector<lib::LNote>> tracks;
    double bpm = 0.0;
    for (int t = 0; t < mf.getNumTracks(); ++t)
    {
        juce::MidiMessageSequence sq (*mf.getTrack (t));
        sq.updateMatchedPairs();
        // eine Spur kann mehrere Kanäle enthalten: pro Kanal trennen (Kanal 10 = Drums ignorieren)
        std::array<std::vector<lib::LNote>, 17> byCh;
        for (int i = 0; i < sq.getNumEvents(); ++i)
        {
            auto* ev = sq.getEventPointer (i);
            if (ev->message.isTempoMetaEvent() && bpm <= 0.0) bpm = 60.0 / std::max (1e-6, ev->message.getTempoSecondsPerQuarterNote());
            if (! ev->message.isNoteOn() || ev->message.getChannel() == 10) continue;
            const double st = ev->message.getTimeStamp() / tpq;
            double en = st + 0.25;
            if (ev->noteOffObject != nullptr) en = ev->noteOffObject->message.getTimeStamp() / tpq;
            byCh[(size_t) juce::jlimit (0, 16, ev->message.getChannel())].push_back ({ st, std::max (0.02, en - st), ev->message.getNoteNumber(), ev->message.getFloatVelocity() });
        }
        for (auto& v : byCh) if (! v.empty()) tracks.push_back (v);
    }
    auto a = lib::analyze (tracks);
    if (out != nullptr) *out = a;
    const auto base = file.getFileNameWithoutExtension().toStdString();
    lib::Preset p;
    p.factory = false;
    p.genre = "Eigene (Import)";
    p.mood = "";
    p.root = a.key.root;
    p.minor = a.key.minor;
    p.scale = a.key.minor ? "Moll (Aeolisch)" : "Dur (Ionisch)";
    p.bpm = bpm > 0.0 ? juce::roundToInt (bpm) : 140;
    juce::StringArray saved;
    if (a.hasMelody())
    {
        auto m = p; m.name = base + " (Melodie)"; m.kind = lib::KMelody; m.melody = a.melody;
        saved.add (saveLibraryPreset (m).fromFirstOccurrenceOf (": ", false, false));
        if (made != nullptr) made->push_back (m);
    }
    if (a.hasChords())
    {
        auto c = p; c.name = base + " (Akkorde)"; c.kind = lib::KChords; c.chords = a.chords;
        saved.add (saveLibraryPreset (c).fromFirstOccurrenceOf (": ", false, false));
        if (made != nullptr) made->push_back (c);
    }
    juce::String msg = U8 ("Import: ") + juce::String ((int) tracks.size()) + U8 (" Spuren · Melodie: ") + (a.hasMelody() ? juce::String ((int) a.melody.size()) + U8 (" Noten") : U8 ("keine"))
                       + U8 (" · Akkorde: ") + (a.hasChords() ? juce::String ((int) a.chords.size()) : U8 ("keine"));
    if (a.bassTracks > 0) msg += U8 (" · ") + juce::String (a.bassTracks) + U8 (" Bassline-Spur(en) aussortiert");
    if (saved.isEmpty()) msg += U8 (" – nichts gespeichert.");
    return msg;
}

// aktuelles Pattern / aktuelle Akkordfolge als Library-Preset (kind: 0 Melodie, 1 Akkorde, 2 beides)
psy::library::Preset FractalKeysProcessor::currentAsLibraryPreset (int kind) const
{
    namespace lib = psy::library;
    lib::Preset p;
    p.factory = false;
    const auto key = currentKey();
    p.root = key.root;
    p.scale = allScales()[(size_t) key.scale].name;
    p.minor = key.isInScale (key.root + 3) && ! key.isInScale (key.root + 4);
    p.bpm = juce::roundToInt (lastBpm.load());
    p.kind = kind;
    p.genre = "Eigene";
    if (kind != lib::KChords)
    {
        const auto pat = getPattern();
        const double stepB = stepLengthBeats ("patRate");
        const int base = exportBaseDegree();
        for (int i = 0; i < pat.length(); ++i)
        {
            const auto& st = pat.steps[(size_t) i];
            if (! st.on) continue;
            p.melody.push_back ({ i * stepB, std::max (0.05, (double) st.gate * stepB), juce::jlimit (0, 127, key.degreeToNote (base + st.degree) + st.chroma), st.velocity });
        }
    }
    if (kind != lib::KMelody)
        for (auto& c : getProgression()) p.chords.push_back ({ c, chordBeats (c) });
    return p;
}

// ---------------- Vorschau: spielt das Preset einmal über den MIDI-Ausgang (und das Vorhören) ----------------
void FractalKeysProcessor::libPreviewStart (const psy::library::Preset& p, int what)
{
    std::vector<LibPrevNote> v;
    if (what != 1) for (auto& n : p.melody) v.push_back ({ n.start, n.len, n.note, n.vel });
    if (what != 0)
    {
        double b = 0.0;
        for (auto& c : p.chords)
        {
            for (int n : psy::harmony::voiceLead (c.chord, {}, 57)) v.push_back ({ b, c.beats * 0.95, n, 0.7f });
            b += c.beats;
        }
    }
    std::sort (v.begin(), v.end(), [] (const LibPrevNote& a, const LibPrevNote& b) { return a.start < b.start; });
    {
        const juce::SpinLock::ScopedLockType sl (libPrevLock);
        libPrevPending = std::move (v);
    }
    libPrevNew = true;
}

void FractalKeysProcessor::runLibPreview (int numSamples, double spb, int channel, bool killAll)
{
    auto stopAll = [this, channel] (int at)
    {
        for (auto& o : libPrevOffs) directNoteOff (o.note, at, channel);
        libPrevOffs.clear();
        libPrevNotes.clear();
        libPrevNext = 0;
        libPreviewing = false;
    };
    if (killAll) { libPrevOffs.clear(); libPrevNotes.clear(); libPrevNext = 0; libPreviewing = false; }
    if (libPrevStopReq.exchange (false)) stopAll (0);
    if (libPrevNew.load())
    {
        const juce::SpinLock::ScopedTryLockType sl (libPrevLock);
        if (sl.isLocked())
        {
            stopAll (0);
            libPrevNotes.swap (libPrevPending);
            libPrevPending.clear();
            libPrevNew = false;
            libPrevPos = 0.0;
            libPrevNext = 0;
            libPrevEnd = 0.0;
            for (auto& n : libPrevNotes) libPrevEnd = std::max (libPrevEnd, n.start + n.len);
            libPreviewing = ! libPrevNotes.empty();
        }
    }
    if (! libPreviewing.load() && libPrevOffs.empty()) return;
    const double from = libPrevPos, to = libPrevPos + numSamples / spb;
    // Note-Offs
    for (auto it = libPrevOffs.begin(); it != libPrevOffs.end();)
    {
        const int64_t rel = it->time - sampleClock;
        if (rel < numSamples) { directNoteOff (it->note, (int) juce::jlimit<int64_t> (0, numSamples - 1, rel), channel); it = libPrevOffs.erase (it); }
        else ++it;
    }
    // Note-Ons
    while (libPreviewing.load() && libPrevNext < libPrevNotes.size() && libPrevNotes[libPrevNext].start < to)
    {
        const auto& n = libPrevNotes[libPrevNext++];
        const int at = juce::jlimit (0, numSamples - 1, (int) std::lround ((n.start - from) * spb));
        directNoteOn (n.note, n.vel, at, channel);
        libPrevOffs.push_back ({ n.note, sampleClock + at + std::max<int64_t> (1, (int64_t) (n.len * spb)) });
    }
    libPrevPos = to;
    if (libPrevPos > libPrevEnd + 0.01 && libPrevNext >= libPrevNotes.size()) libPreviewing = false;
}

juce::String FractalKeysProcessor::loadFactoryMelody (int index)
{
    const auto& all = factoryMelodies();
    if (index < 0 || index >= (int) all.size()) return {};
    const auto& fm = all[(size_t) index];
    setParamIndex ("cat", (int) fm.category);
    Key k { fm.root, std::max (0, scaleIndexByName (fm.scale)) };
    return importMelody (factoryMelodyNotes (fm), &k, U8 (fm.name));
}

void FractalKeysProcessor::vary()
{
    setPattern (withGlide (varyPattern (getPattern(), currentKey().size(), 0.3f, (uint32_t) juce::Random::getSystemRandom().nextInt())), true);
}

juce::File FractalKeysProcessor::presetFolder()
{
    auto dir = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                   .getChildFile ("FractalKeys").getChildFile ("Presets");
    dir.createDirectory();
    return dir;
}

juce::Array<juce::File> FractalKeysProcessor::userPresets()
{
    auto files = presetFolder().findChildFiles (juce::File::findFiles, false, "*.fkpreset");
    files.sort();
    return files;
}

bool FractalKeysProcessor::saveUserPreset (const juce::File& target)
{
    juce::MemoryBlock mb;
    getPresetState (mb);   // ohne Stimm-Aufnahme (die gehört zum Projekt, nicht zum Preset)
    auto f = target.withFileExtension ("fkpreset");
    lastPresetName = f.getFileNameWithoutExtension();
    return f.replaceWithData (mb.getData(), mb.getSize());
}

juce::String FractalKeysProcessor::loadUserPreset (const juce::File& file)
{
    juce::MemoryBlock mb;
    if (! file.loadFileAsData (mb)) return U8 ("Preset konnte nicht geladen werden.");
    setStateInformation (mb.getData(), (int) mb.getSize());
    patternFromImport = true;
    lastPresetName = file.getFileNameWithoutExtension();
    return U8 ("Preset geladen: ") + lastPresetName;
}

// ============================================================================
//  Audio-Thread: MIDI-Verarbeitung
// ============================================================================
// Stabiles Sortieren ohne Speicheranforderung (Audio-Thread). Die Listen sind kurz und fast immer schon sortiert.
template <typename Vec, typename Less>
static void stableInsertionSort (Vec& v, Less less)
{
    for (size_t i = 1; i < v.size(); ++i)
    {
        if (! less (v[i], v[i - 1])) continue;
        auto x = std::move (v[i]);
        size_t j = i;
        while (j > 0 && less (x, v[j - 1])) { v[j] = std::move (v[j - 1]); --j; }
        v[j] = std::move (x);
    }
}

const std::vector<FractalKeysProcessor::HeldKey>& FractalKeysProcessor::activeKeys() const
{
    if (! held.empty()) return held;
    return latched; // leer, wenn Halten aus ist
}

void FractalKeysProcessor::directNoteOn (int note, float vel, int sample, int channel)
{
    if (note < 0 || note > 127) return;
    vel *= 1.0f + modVel;
    if (refCount[(size_t) note]++ == 0)
        outEvents.push_back ({ sample, 1, juce::MidiMessage::noteOn (channel, note, juce::jlimit (0.01f, 1.0f, vel)) });
    lastOutputNote = note;
}

void FractalKeysProcessor::directNoteOff (int note, int sample, int channel)
{
    if (note < 0 || note > 127) return;
    if (refCount[(size_t) note] > 0 && --refCount[(size_t) note] == 0)
        outEvents.push_back ({ sample, 0, juce::MidiMessage::noteOff (channel, note) });
}

void FractalKeysProcessor::seqNoteOn (int note, float vel, double lengthSamples, int sample, int channel)
{
    if (note < 0 || note > 127) return;
    // Phase 11: Dichte global (1 = wie bisher). Entscheidung hängt nur von der Song-Position ab -> reproduzierbar, Akkorde bleiben zusammen
    float relVel = 1.0f;   // Beziehungs-Engine: Energieverlauf (aus = 1)
    if (! psy::density::keeps (relDensityAt (thinBlockBeat + (double) sample / thinSpb, relVel), thinBlockBeat + (double) sample / thinSpb)) return;
    vel *= relVel;
    if (seqSounding[(size_t) note])
    {
        outEvents.push_back ({ sample, 0, juce::MidiMessage::noteOff (channel, note) });
        pendingOffs.erase (std::remove_if (pendingOffs.begin(), pendingOffs.end(),
                                           [note] (const PendingOff& p) { return p.note == note; }),
                           pendingOffs.end());
    }
    vel *= 1.0f + modVel;
    lengthSamples *= std::max (0.1, 1.0 + 0.9 * (double) modLen);
    outEvents.push_back ({ sample, 1, juce::MidiMessage::noteOn (channel, note, juce::jlimit (0.01f, 1.0f, vel)) });
    seqSounding[(size_t) note] = true;
    pendingOffs.push_back ({ note, sampleClock + sample + std::max<int64_t> (1, (int64_t) lengthSamples) });
    lastOutputNote = note;
}

void FractalKeysProcessor::emitPendingOns (int fromSample, int toSample, int channel)
{
    for (auto it = pendingOns.begin(); it != pendingOns.end();)
    {
        const int64_t rel = it->time - sampleClock;
        if (rel < toSample)
        {
            const int s = (int) juce::jlimit<int64_t> (fromSample, std::max (fromSample, toSample - 1), rel);
            const auto on = *it;
            it = pendingOns.erase (it);
            seqNoteOn (on.note, on.vel, on.lengthSamples, s, channel);
        }
        else ++it;
    }
}

void FractalKeysProcessor::emitPendingOffs (int fromSample, int toSample, int channel)
{
    for (auto it = pendingOffs.begin(); it != pendingOffs.end();)
    {
        const int64_t rel = it->time - sampleClock;
        if (rel < toSample)
        {
            const int s = (int) juce::jlimit<int64_t> (fromSample, std::max (fromSample, toSample - 1), rel);
            outEvents.push_back ({ s, 0, juce::MidiMessage::noteOff (channel, it->note) });
            seqSounding[(size_t) it->note] = false;
            it = pendingOffs.erase (it);
        }
        else ++it;
    }
}

void FractalKeysProcessor::allNotesOff (int sample, int channel)
{
    for (int n = 0; n < 128; ++n)
    {
        if (refCount[(size_t) n] > 0 || seqSounding[(size_t) n])
            outEvents.push_back ({ sample, 0, juce::MidiMessage::noteOff (channel, n) });
        refCount[(size_t) n] = 0;
        seqSounding[(size_t) n] = false;
        directOut[(size_t) n].clear();
    }
    pendingOffs.clear();
    pendingOns.clear();
    genAllOff (sample);
    // MELODIE: Engine vergisst alles (die Note-Offs sind oben schon gesendet); Aufnahme: alles aus
    melEngine.reset();
    melIntelState.reset();
    melNewTake = true;
    if (melCapCount.load (std::memory_order_relaxed) > 0)
    {
        if (melBeatValid) melCapture (thinBlockBeat + (double) sample / thinSpb, 0, 0, 2, false);
        else melKillPending = sample + 1;
    }
}

std::vector<int> FractalKeysProcessor::notesForArp() const
{
    const auto key = currentKey();
    if ((journeyActive() || helixActive()) && ! journeyNotes.empty())
        return journeyNotes;
    if (progressionActive() && ! activeKeys().empty())
    {
        const int km2 = progKeyMode();
        if (km2 == 2)
        {
            // Jede Taste = ein Akkord: der ARP spielt den Akkord der zuletzt gedrückten Taste
            if (progRunning && ! progVoicing.empty()) return progPlay.empty() ? progVoicing : progPlay;
            const int n = std::max (1, key.size());
            const int deg = activeKeys().back().degree, degIn = posMod (deg, n);
            return psy::harmony::voiceLead (psy::harmony::diatonic (key, degIn), {}, 57 + 12 * juce::jlimit (-2, 2, activeKeys().back().inNote / 12 - 5));
        }
        return progressionChordNotes (progIndex, km2 == 1 ? activeKeys().front().inNote - (60 + key.root) : 0);
    }
    const auto km = (KeyMapMode) param ("keymap");
    const bool chords = param ("mode") == 1;
    ChordSettings cs;
    cs.type = (ChordType) param ("chordType");
    cs.inversion = param ("chordInv");
    cs.spread = flag ("chordSpread");
    cs.addBass = flag ("chordBass");

    std::vector<int> notes;
    for (auto& k : activeKeys())
    {
        if (chords)
            for (int n : buildChord (key, k.degree, cs)) notes.push_back (n);
        else
            notes.push_back (km == KeyMapMode::Off ? k.inNote : key.degreeToNote (k.degree));
    }
    // Duplikate entfernen, Reihenfolge behalten
    std::vector<int> unique;
    for (int n : notes)
        if (std::find (unique.begin(), unique.end(), n) == unique.end()) unique.push_back (n);
    return unique;
}

void FractalKeysProcessor::handleNoteOn (int note, float vel, int sample, int mode, int channel)
{
    lastInputNote = note;
    // 17.12.: Grundton = Clip-Note – bei laufender DAW im Pattern-Modus des GENERATORS wird die Tonart der Note übernommen.
    // Die Oktave folgt schon bisher der Taste (G1 -> Pattern ab G1); mit dem Grundton liegt die Note jetzt genau auf Stufe 0.
    if (rootFollowActive (mode) && note >= 0 && note < 128)
    {
        const int pc = note % 12;
        if (pc != currentKey().root) followRoot.store (pc, std::memory_order_relaxed);
    }

    // Home: dieselbe Taste noch einmal, bevor ihr Note-Off kam (DAW-Loop mit überlappender Note) -> Bassline läuft
    // unverändert weiter; das spätere Note-Off der alten Note wird mit diesem Zähler verrechnet und stoppt nichts.
    if (homeBassActive (mode) && note >= 0 && note < 128)
        for (auto& h : held)
            if (h.inNote == note) { if (homeExtraOn[(size_t) note] < 255) ++homeExtraOn[(size_t) note]; return; }

    // gleiche Taste nochmal ohne Note-Off -> erst loslassen (Neustart). 16.12.: Das Note-Off der alten Note kommt bei einem
    // DAW-Loop (Cubase-Cycle mit überlappender Clip-Note) erst danach – es darf die neue Note nicht beenden, sonst wird
    // der Generator mitten im Loop stumm. Es wird gezählt und später verschluckt.
    for (auto& h : held)
        if (h.inNote == note)
        {
            handleNoteOff (note, sample, mode, channel);
            // nur bei laufender DAW im Pattern-Modus (Clip-Noten im Loop); live am Keyboard bleibt es wie bisher
            if (wasHostPlaying && mode == 2 && ! melodyActive() && note >= 0 && note < 128 && retrigLateOff[(size_t) note] < 255)
                ++retrigLateOff[(size_t) note];
            break;
        }

    const auto key = currentKey();
    const auto km = (KeyMapMode) param ("keymap");
    int degree = 0;
    if (! mapKeyToDegree (key, km, note, degree))
        return; // z. B. schwarze Taste im Weiße-Tasten-Modus

    const bool wasEmpty = held.empty();
    const HeldKey hk { note, degree, vel, true };
    held.push_back (hk);
    updateDetectedChord();
    if (flag ("latch"))
    {
        if (wasEmpty) latched.clear();
        latched.push_back (hk);
    }
    arpSeqDirty = true;

    if (wasEmpty) { lfoTrigBeat = dlgNowBeat; lfoRetrig = true; }
    if (generatorsActive())
    {
        // Generatoren: die Taste ist Grundton/Ausgangspunkt (optional hörbar)
        if (flag ("gThru"))
        {
            const int out = (km == KeyMapMode::Off) ? note : key.degreeToNote (degree);
            directOut[(size_t) note] = { out };
            directNoteOn (out, vel, sample, channel);
        }
        return;
    }
    if (dialogActive())
    {
        dialogNoteOn (note, vel);
        const int dm = param ("dlgMode");
        // Antwort: eigene Noten wie eingestellt; Gegenstimme: standardmäßig nur die Gegenstimme hörbar; Wege: nie
        if ((dm == 0 && flag ("dlgThru")) || (dm == 2 && flag ("dlgThruCv")))
        {
            const int out = (km == KeyMapMode::Off) ? note : key.degreeToNote (degree);
            directOut[(size_t) note] = { out };
            directNoteOn (out, vel, sample, channel);
        }
        return;
    }
    if (gsActive())
    {
        // GEOMETRIE: die Taste ist nur Grundton – sie startet die Geometrie-Phrase (keine eigene Note)
        if (wasEmpty) { gsRestartReq = true; gsOffset = note - gsToAudio.read().rootMidi; }
        return;
    }
    if (melodyActive() && flag ("ideaPlay"))
    {
        // IDEEN vorhören: die Taste startet nur die gewählte Idee (keine eigene Note, keine Live-Melodie)
        if (wasEmpty) ideaRestart = true;
        return;
    }
    if (melodyActive())
    {
        // MELODIE: eigene Verarbeitung – Original durchlassen, unterdrücken oder ergänzen (je nach Eingabemodus)
        melodyNoteOn (note, (km == KeyMapMode::Off) ? note : key.degreeToNote (degree), vel, sample, channel, wasEmpty);
        return;
    }
    if (kosmosActive() && ! arpEngaged() && ! progressionActive())
    {
        // KOSMOS: die Taste ist nur Grundton – zu hören ist nur die Melodie (optional die Taste selbst)
        if (flag ("kzThru"))
        {
            const int out = (km == KeyMapMode::Off) ? note : key.degreeToNote (degree);
            directOut[(size_t) note] = { out };
            directNoteOn (out, vel, sample, channel);
        }
        return;
    }
    if (voicesActive())
    {
        if (flag ("voicesThru"))
        {
            const int out = (km == KeyMapMode::Off) ? note : key.degreeToNote (degree);
            directOut[(size_t) note] = { out };
            directNoteOn (out, vel, sample, channel);
        }
        return;
    }
    if (activeModule() == ModChords && ! progressionActive())
    {
        // AKKORDE-Modul ohne Akkordfolge: die Taste ist nur Steuerung – still (außer „Eigene Noten hören“)
        if (flag ("progThru"))
        {
            const int out = (km == KeyMapMode::Off) ? note : key.degreeToNote (degree);
            directOut[(size_t) note] = { out };
            directNoteOn (out, vel, sample, channel);
        }
        return;
    }
    if (mode < 2 && (arpEngaged() || progressionActive() || journeyActive() || helixActive()))
    {
        if (wasEmpty) restartSeq = true;   // Arp startet mit der ersten Taste
        else if (arpEngaged() && param ("arpRetrig") == 1 && ! journeyActive() && ! helixActive()) arpRunning = false;   // jede neue Note startet neu
        const bool thru = progressionActive() ? flag ("progThru")                                   // Akkorde: eigene Taste nur auf Wunsch
                                              : (arpEngaged() && flag ("arpThru") && ! journeyActive() && ! helixActive());
        if (thru)
        {
            const int out = (km == KeyMapMode::Off) ? note : key.degreeToNote (degree);
            directOut[(size_t) note] = { out };
            directNoteOn (out, vel, sample, channel);
        }
        return;
    }

    switch (mode)
    {
        case 0: // Noten
        {
            const int out = (km == KeyMapMode::Off) ? note : key.degreeToNote (degree);
            directOut[(size_t) note] = { out };
            directNoteOn (out, vel, sample, channel);
            break;
        }
        case 1: // Akkorde
        {
            ChordSettings cs;
            cs.type = (ChordType) param ("chordType");
            cs.inversion = param ("chordInv");
            cs.spread = flag ("chordSpread");
            cs.addBass = flag ("chordBass");
            if (flag ("chordLead"))
            {
                // Stimmführung: gleiche Akkordtöne in der Lage mit der kleinsten Bewegung zum zuletzt gespielten Akkord
                ChordSettings base = cs; base.spread = false; base.addBass = false;
                const auto raw = buildChord (key, degree, base);
                int c[psy::voicelead::kMax]; const int n = std::min ((int) raw.size(), psy::voicelead::kMax);
                for (int i = 0; i < n; ++i) c[i] = raw[(size_t) i];
                psy::voicelead::lead (c, n, chordLeadPrev.data(), chordLeadPrevN);
                for (int i = 0; i < n; ++i) chordLeadPrev[(size_t) i] = c[i];
                chordLeadPrevN = n;
                auto& out = directOut[(size_t) note];
                out.assign (c, c + n);
                if (cs.spread && n >= 3) { out[1] += 12; std::sort (out.begin(), out.end()); }
                if (cs.addBass) out.insert (out.begin(), key.degreeToNote (degree) - 12);
                out.erase (std::remove_if (out.begin(), out.end(), [] (int x) { return x < 0 || x > 127; }), out.end());
                out.erase (std::unique (out.begin(), out.end()), out.end());
            }
            else
                directOut[(size_t) note] = buildChord (key, degree, cs);
            for (int n : directOut[(size_t) note]) directNoteOn (n, vel, sample, channel);
            break;
        }
        default: // Pattern
            if (wasEmpty && flag ("patRetrig")) restartSeq = true;
            break;
    }
}

void FractalKeysProcessor::handleNoteOff (int note, int sample, int, int channel)
{
    if (note >= 0 && note < 128 && homeExtraOn[(size_t) note] > 0) { --homeExtraOn[(size_t) note]; return; }   // Home: Note-Off einer überlappten Note
    if (note >= 0 && note < 128 && retrigLateOff[(size_t) note] > 0)   // 16.12.: spätes Note-Off der alten Note (DAW-Loop)
    {
        bool stillHeld = false;
        for (auto& h : held) stillHeld = stillHeld || h.inNote == note;
        --retrigLateOff[(size_t) note];
        if (stillHeld) return;
    }
    held.erase (std::remove_if (held.begin(), held.end(), [note] (const HeldKey& h) { return h.inNote == note; }),
                held.end());
    for (int n : directOut[(size_t) note]) directNoteOff (n, sample, channel);
    directOut[(size_t) note].clear();
    if (dialogActive()) dialogNoteOff (note);
    if (melodyActive()) melodyNoteOff (note, sample, channel);
    // 26.12.: Akkordseite – letzte Taste losgelassen = die Akkorde enden sofort (vorher klangen sie bis zum Ende ihrer Länge
    // weiter, mehrere kurz gespielte Tasten überlagerten sich). „Taste transponiert“ (alte Projekte) bleibt wie bisher.
    if (progRunning && activeModule() == ModChords && progKeyMode() != 1 && activeKeys().empty())
    {
        for (int n = 0; n < 128; ++n)
            if (seqSounding[(size_t) n]) { outEvents.push_back ({ sample, 0, juce::MidiMessage::noteOff (channel, n) }); seqSounding[(size_t) n] = false; }
        pendingOffs.clear(); pendingOns.clear();
    }
    arpSeqDirty = true;
    updateDetectedChord();
}

void FractalKeysProcessor::updateDetectedChord()
{
    std::vector<int> ns;
    for (auto& k : held) ns.push_back (k.inNote);
    if (ns.size() < 2) { chordRoot = -1; return; }      // ein Ton = kein Akkord
    const auto r = psy::chord::detect (ns);
    chordQuality = r.quality; chordBass = r.bass; chordInv = r.inversion; chordRoot = r.root;
}

// ---------------------------------------------------------------- Melodie-Seite IDEEN
// Audio-Thread: gewählte Idee (und auf Wunsch die Akkorde) in Schleife spielen, solange eine Taste gehalten wird.
// Nur feste Puffer (IdeaRt über Exchange), Noten mit fester Länge über seqNoteOn.
void FractalKeysProcessor::runIdeas (double beatFrom, double beatTo, int sampleFrom, double spb, int channel)
{
    const auto& I = ideaToAudio.read();
    if (held.empty() || I.n == 0 || I.lengthBeats <= 0.0) { ideaRunning = false; return; }
    if (! ideaRunning || ideaRestart || I.version != ideaVersion)
    {
        if (! ideaRunning || ideaRestart) ideaLoopStart = beatFrom;   // neu: ab jetzt; Wechsel der Idee: Position bleibt
        ideaRunning = true; ideaRestart = false; ideaVersion = I.version;
        // Zeiger an die aktuelle Stelle der Schleife setzen
        const double rel = std::fmod (std::max (0.0, beatFrom - ideaLoopStart), I.lengthBeats);
        ideaLoopStart = beatFrom - rel;
        ideaNoteNext = 0; while (ideaNoteNext < I.n && I.notes[(size_t) ideaNoteNext].start < rel - 1e-9) ++ideaNoteNext;
        ideaChordNext = 0; while (ideaChordNext < I.nc && I.chords[(size_t) ideaChordNext].start < rel - 1e-9) ++ideaChordNext;
    }
    // Lage über die gehaltene Taste (11.12., AUTO-MELODIE): C3 = wie erzeugt, eine Oktave tiefer/höher = Melodie tiefer/höher
    // neutral: C2–B3 (wie erzeugt); tiefer als C2 = Oktave(n) tiefer, ab C4 = Oktave(n) höher
    const int kn = held.empty() ? 60 : held.front().inNote;
    const int keyOct = juce::jlimit (-2, 2, kn < 48 ? (int) std::floor ((double) (kn - 48) / 12.0) : kn > 71 ? (int) std::floor ((double) (kn - 60) / 12.0) : 0);
    const int oct = 12 * juce::jlimit (-3, 3, param ("ideaOct") + keyOct);
    const bool chords = flag ("ideaChords");
    auto sampleAt = [&] (double at) { return juce::jlimit (sampleFrom, sampleFrom + (int) std::ceil ((beatTo - beatFrom) * spb) - 1,
                                                           sampleFrom + (int) std::lround ((at - beatFrom) * spb)); };
    for (int guard = 0; guard < 512; ++guard)
    {
        if (ideaNoteNext >= I.n && (! chords || ideaChordNext >= I.nc)) { ideaLoopStart += I.lengthBeats; ideaNoteNext = 0; ideaChordNext = 0; }
        const double tn = ideaNoteNext < I.n ? ideaLoopStart + I.notes[(size_t) ideaNoteNext].start : 1e18;
        const double tc = (chords && ideaChordNext < I.nc) ? ideaLoopStart + I.chords[(size_t) ideaChordNext].start : 1e18;
        const double at = std::min (tn, tc);
        if (at >= beatTo) break;
        if (tc <= tn)
        {
            const auto& c = I.chords[(size_t) ideaChordNext++];
            if (at >= beatFrom - 1e-9)
                for (int k = 0; k < c.count; ++k) seqNoteOn (c.pitch[(size_t) k], 0.55f, c.len * spb * 0.98, sampleAt (at), channel);
        }
        else
        {
            const auto& n = I.notes[(size_t) ideaNoteNext++];
            if (at >= beatFrom - 1e-9) seqNoteOn (juce::jlimit (0, 127, n.pitch + oct), n.vel, n.len * spb, sampleAt (at), channel);
        }
    }
}

void FractalKeysProcessor::ideaInputs (std::vector<psy::Chord>& prog, std::vector<double>& lens) const
{
    prog = getProgression();
    lens.clear();
    if (prog.empty()) return;
    std::array<double, maxProg> l {};
    const int m = psy::chordplus::computeLens (prog, lenSettings(), 0, l);
    for (int i = 0; i < (int) prog.size(); ++i) lens.push_back (i < m && l[(size_t) i] > 0.0 ? l[(size_t) i] : 4.0);
}

psy::ideas::Settings FractalKeysProcessor::ideaSettings (uint32_t seed) const
{
    psy::ideas::Settings s;
    s.style = param ("ideaStyle");
    s.tension = value ("ideaTension");
    s.seed = seed;
    return s;
}

void FractalKeysProcessor::ideasGenerate()
{
    std::vector<psy::Chord> prog; std::vector<double> lens;
    ideaInputs (prog, lens);
    const auto key = currentKey();
    ideaSeedCounter += 7;
    auto set = psy::ideas::generateSet (prog, lens, key, ideaSettings (ideaSeedCounter), 4);
    if (ideas.size() < 4) { ideas.resize (4); ideaFav = {}; }
    size_t k = 0;
    for (int i = 0; i < 4; ++i)
        if (! ideaFav[(size_t) i] && k < set.size()) ideas[(size_t) i] = set[k++];   // gemerkte Ideen (Stern) bleiben
    if (ideaSel < 0 || ideaSel > 3) ideaSel = 0;
    ideasPublish();
}

void FractalKeysProcessor::ideasVary()
{
    if (ideaSel < 0 || ideaSel >= (int) ideas.size() || ideas[(size_t) ideaSel].notes.empty()) return;
    std::vector<psy::Chord> prog; std::vector<double> lens;
    ideaInputs (prog, lens);
    ideas[(size_t) ideaSel] = psy::ideas::vary (ideas[(size_t) ideaSel], prog, lens, currentKey(), 0.35f, ++ideaSeedCounter);
    ideasPublish();
}

void FractalKeysProcessor::ideasSelect (int i) { if (i >= 0 && i < (int) ideas.size()) { ideaSel = i; ideasPublish(); } }
void FractalKeysProcessor::ideasToggleFav (int i) { if (i >= 0 && i < 4) { ideaFav[(size_t) i] = ! ideaFav[(size_t) i]; ideasPublish(); } }

// gewählte Idee + Akkorde (Grundstellung wie im Export) an den Audio-Thread und in den Projekt-Zustand
void FractalKeysProcessor::ideasPublish()
{
    IdeaRt rt;
    if (ideaSel >= 0 && ideaSel < (int) ideas.size())
    {
        const auto& idea = ideas[(size_t) ideaSel];
        for (const auto& n : idea.notes)
            if (rt.n < (int) rt.notes.size()) rt.notes[(size_t) rt.n++] = { n.start, n.len, n.pitch, n.vel };
        rt.lengthBeats = idea.lengthBeats;
        std::vector<psy::Chord> prog; std::vector<double> lens;
        ideaInputs (prog, lens);
        double t = 0.0;
        const int transpose = (baseOctave() - 3) * 12;
        while (! prog.empty() && t < rt.lengthBeats - 1e-9 && rt.nc < (int) rt.chords.size())
            for (size_t i = 0; i < prog.size() && t < rt.lengthBeats - 1e-9 && rt.nc < (int) rt.chords.size(); ++i)
            {
                auto& c = rt.chords[(size_t) rt.nc++];
                c.start = t; c.len = std::min (lens[i], rt.lengthBeats - t);
                const auto notes = psy::harmony::voiceLead (prog[i], {}, 57 + transpose - 12);
                c.count = 0;
                for (int x : notes) if (c.count < (int) c.pitch.size()) c.pitch[(size_t) c.count++] = juce::jlimit (0, 127, x);
                t += lens[i];
            }
    }
    rt.version = ++ideaPubVersion;
    ideaToAudio.publish (rt);
    // Zustand speichern: je Idee „Stil;Seed;Länge;fav|start,len,pitch,vel …“
    juce::StringArray slots;
    for (size_t i = 0; i < ideas.size(); ++i)
    {
        juce::String sl; sl << ideas[i].style << ";" << (juce::int64) ideas[i].seed << ";" << ideas[i].lengthBeats << ";" << (ideaFav[i] ? 1 : 0) << "|";
        for (auto& n : ideas[i].notes) sl << n.start << "," << n.len << "," << n.pitch << "," << n.vel << " ";
        slots.add (sl.trim());
    }
    apvts.state.setProperty ("ideas", slots.joinIntoString ("#"), nullptr);
    apvts.state.setProperty ("ideaSel", ideaSel, nullptr);
    apvts.state.setProperty ("ideaSeed", (juce::int64) ideaSeedCounter, nullptr);
    ++ideaUiVersion;
}

void FractalKeysProcessor::ideasRestore()
{
    ideas.clear(); ideaFav = {};
    const auto all = apvts.state.getProperty ("ideas").toString();
    if (all.isNotEmpty())
    {
        auto slots = juce::StringArray::fromTokens (all, "#", "");
        for (int i = 0; i < slots.size() && i < 4; ++i)
        {
            psy::ideas::Idea idea;
            const auto head = juce::StringArray::fromTokens (slots[i].upToFirstOccurrenceOf ("|", false, false), ";", "");
            if (head.size() >= 4) { idea.style = head[0].getIntValue(); idea.seed = (uint32_t) head[1].getLargeIntValue(); idea.lengthBeats = head[2].getDoubleValue(); ideaFav[(size_t) i] = head[3].getIntValue() != 0; }
            for (auto& tok : juce::StringArray::fromTokens (slots[i].fromFirstOccurrenceOf ("|", false, false), " ", ""))
            {
                const auto f = juce::StringArray::fromTokens (tok, ",", "");
                if (f.size() >= 4) idea.notes.push_back ({ f[0].getDoubleValue(), f[1].getDoubleValue(), f[2].getIntValue(), (float) f[3].getDoubleValue() });
            }
            ideas.push_back (idea);
        }
    }
    ideaSel = (int) apvts.state.getProperty ("ideaSel", 0);
    ideaSeedCounter = (uint32_t) (juce::int64) apvts.state.getProperty ("ideaSeed", 0);
    ideasPublish();
}

juce::File FractalKeysProcessor::ideasWriteMidi (int i, bool withChords)
{
    if (i < 0 || i >= (int) ideas.size() || ideas[(size_t) i].notes.empty()) return {};
    const int oct = 12 * juce::jlimit (-2, 2, param ("ideaOct"));
    std::vector<NoteEvent> mel, ch;
    for (auto& n : ideas[(size_t) i].notes) mel.push_back ({ n.start, n.len, juce::jlimit (0, 127, n.pitch + oct), n.vel });
    if (withChords)
    {
        const auto& rt = ideaToAudio.read();   // gleiche Akkorde wie beim Vorhören (nur für die gewählte Idee aktuell)
        if (i == ideaSel)
            for (int k = 0; k < rt.nc; ++k)
                for (int j = 0; j < rt.chords[(size_t) k].count; ++j)
                    ch.push_back ({ rt.chords[(size_t) k].start, rt.chords[(size_t) k].len * 0.98, rt.chords[(size_t) k].pitch[(size_t) j], 0.6f });
    }
    std::vector<std::pair<juce::String, std::vector<NoteEvent>>> tracks { { "Idee " + juce::String (i + 1), mel } };
    if (! ch.empty()) tracks.push_back ({ "Akkorde", ch });
    return writeTracksFile (tracks, "FractalKeys Idee " + juce::String (i + 1), { param ("channel"), param ("channel") });
}

// ---------------------------------------------------------------- AKKORDE · IDEEN (Akkord-Ideenstudio)
psy::chordideas::Settings FractalKeysProcessor::cSettings (uint32_t seed) const
{
    psy::chordideas::Settings s;
    const auto key = currentKey();
    s.tonic = posMod (key.root, 12);
    int mask = 0;
    for (int d = 0; d < key.size(); ++d) mask |= 1 << posMod (key.degreeToNote (d), 12);
    s.scaleMask = mask == 0 ? 0xFFF : mask;
    s.character = param ("ciChar");
    s.darkness = value ("ciDark");
    s.count = param ("ciCount") == 1 ? 8 : 4;
    s.pedal = flag ("ciPedal");
    s.mut = value ("ciMut");
    // Moll-Tonart, wenn die Skala die kleine Terz hat und nicht die große (wählt die passende Genre-Statistik)
    s.minorMode = ((s.scaleMask >> posMod (s.tonic + 3, 12)) & 1) != 0 && ((s.scaleMask >> posMod (s.tonic + 4, 12)) & 1) == 0;
    s.seed = seed;
    return s;
}

void FractalKeysProcessor::cGenerate()
{
    cSeed += 11;
    std::vector<psy::chordideas::Idea> keep;
    for (size_t i = 0; i < cIdeas.size() && i < 4; ++i) if (cFav[i]) keep.push_back (cIdeas[i]);
    auto set = psy::chordideas::generateSet (cSettings (cSeed), 4, keep);
    if (cIdeas.size() < 4) { cIdeas.resize (4); cFav = {}; }
    size_t k = 0;
    for (int i = 0; i < 4; ++i) if (! cFav[(size_t) i] && k < set.size()) cIdeas[(size_t) i] = set[k++];
    if (cSel < 0 || cSel > 3) cSel = 0;
    cStore();
}

void FractalKeysProcessor::cVary()
{
    if (cSel < 0 || cSel >= (int) cIdeas.size() || cIdeas[(size_t) cSel].chords.empty()) return;
    cIdeas[(size_t) cSel] = psy::chordideas::vary (cIdeas[(size_t) cSel], cSettings (cSeed), ++cSeed * 31u);
    cStore();
    cAudition (cSel);
}

void FractalKeysProcessor::cSelect (int i, bool listen)
{
    if (i < 0 || i >= (int) cIdeas.size()) return;
    cSel = i; cStore();
    if (listen) cAudition (i);
}

void FractalKeysProcessor::cToggleFav (int i) { if (i >= 0 && i < 4) { cFav[(size_t) i] = ! cFav[(size_t) i]; cStore(); } }

void FractalKeysProcessor::cApply()
{
    if (cSel < 0 || cSel >= (int) cIdeas.size() || cIdeas[(size_t) cSel].chords.empty()) return;
    setProgression (cIdeas[(size_t) cSel].chords);
    ++cUiVersion;
}

std::vector<std::vector<int>> FractalKeysProcessor::cVoicings (int i) const
{
    if (i < 0 || i >= (int) cIdeas.size()) return {};
    return voicingsFor (cIdeas[(size_t) i].chords);
}

void FractalKeysProcessor::auditionChords (const std::vector<psy::Chord>& chords, double beatsEach)
{
    const auto vs = voicingsFor (chords);
    std::vector<psy::stargeo::Note> notes;
    for (size_t k = 0; k < vs.size(); ++k)
        for (size_t j = 0; j < vs[k].size(); ++j)
            notes.push_back ({ (double) k * beatsEach, beatsEach * 0.95, vs[k][j], j == 0 ? 0.85f : 0.7f, 0 });
    gsAudition (notes);
}

std::vector<std::vector<int>> FractalKeysProcessor::voicingsFor (const std::vector<psy::Chord>& chords) const
{
    std::vector<std::vector<int>> out;
    std::vector<int> prev;
    const int transpose = (baseOctave() - 3) * 12;
    for (auto& c : chords)
    {
        auto v = psy::harmony::voiceLead (c, prev, 60 + transpose);
        prev = v;
        if (c.bass >= 0) v.insert (v.begin(), 36 + transpose + posMod (c.bass, 12));
        else v.insert (v.begin(), 36 + transpose + posMod (c.root, 12));   // Grundton im Bass
        for (auto& n : v) n = juce::jlimit (0, 127, n);
        out.push_back (v);
    }
    return out;
}

void FractalKeysProcessor::cAudition (int i)
{
    const auto vs = cVoicings (i);
    if (vs.empty()) return;
    const double beats = vs.size() > 4 ? 2.0 : 4.0;
    std::vector<psy::stargeo::Note> notes;
    for (size_t k = 0; k < vs.size(); ++k)
        for (size_t j = 0; j < vs[k].size(); ++j)
            notes.push_back ({ (double) k * beats, beats * 0.95, vs[k][j], j == 0 ? 0.85f : 0.7f, 0 });
    gsAudition (notes);
}

juce::File FractalKeysProcessor::cWriteMidi (int i)
{
    const auto vs = cVoicings (i);
    if (vs.empty()) return {};
    const double beats = vs.size() > 4 ? 2.0 : 4.0;
    std::vector<NoteEvent> ch, bass;
    for (size_t k = 0; k < vs.size(); ++k)
        for (size_t j = 0; j < vs[k].size(); ++j)
            (j == 0 ? bass : ch).push_back ({ (double) k * beats, beats * 0.98, vs[k][j], j == 0 ? 0.85f : 0.7f });
    return writeTracksFile ({ { juce::String::fromUTF8 ("Akkorde"), ch }, { juce::String::fromUTF8 ("Bass"), bass } },
                            "FractalKeys Akkord-Idee " + juce::String (i + 1), { param ("channel"), param ("channel") });
}

// Zustand: je Idee „Charakter;Seed;fav|Pool-Index …“ – die Akkorde werden daraus mit der aktuellen Tonart gebaut
void FractalKeysProcessor::cStore()
{
    juce::StringArray slots;
    for (size_t i = 0; i < cIdeas.size(); ++i)
    {
        juce::String sl; sl << cIdeas[i].character << ";" << (juce::int64) cIdeas[i].seed << ";" << (cFav[i] ? 1 : 0) << "|";
        for (int e : cIdeas[i].entries) sl << e << " ";
        slots.add (sl.trim());
    }
    apvts.state.setProperty ("cIdeas", slots.joinIntoString ("#"), nullptr);
    apvts.state.setProperty ("cSel", cSel, nullptr);
    apvts.state.setProperty ("cSeed", (juce::int64) cSeed, nullptr);
    ++cUiVersion;
}

void FractalKeysProcessor::cRestore()
{
    cIdeas.clear(); cFav = {};
    const auto all = apvts.state.getProperty ("cIdeas").toString();
    if (all.isNotEmpty())
    {
        auto slots = juce::StringArray::fromTokens (all, "#", "");
        for (int i = 0; i < slots.size() && i < 4; ++i)
        {
            psy::chordideas::Idea d;
            const auto head = juce::StringArray::fromTokens (slots[i].upToFirstOccurrenceOf ("|", false, false), ";", "");
            if (head.size() >= 3) { d.character = head[0].getIntValue(); d.seed = (uint32_t) head[1].getLargeIntValue(); cFav[(size_t) i] = head[2].getIntValue() != 0; }
            for (auto& t : juce::StringArray::fromTokens (slots[i].fromFirstOccurrenceOf ("|", false, false), " ", ""))
            {
                const int e = t.getIntValue();
                if (e >= 0 && e < (int) psy::chordideas::pool().size()) d.entries.push_back (e);
            }
            auto s = cSettings (d.seed); s.character = d.character;
            psy::chordideas::build (d, s);
            cIdeas.push_back (d);
        }
    }
    cSel = juce::jlimit (0, 3, (int) apvts.state.getProperty ("cSel", 0));
    cSeed = (uint32_t) (juce::int64) apvts.state.getProperty ("cSeed", 0);
    ++cUiVersion;
}

// ---------------------------------------------------------------- KOSMOS · GEOMETRIE (Stern/Blume nach Carreño)
psy::stargeo::Settings FractalKeysProcessor::gsSettings() const
{
    psy::stargeo::Settings s;
    s.root = param ("gsRoot");
    s.steps = param ("gsSteps");
    static const double rates[] = { 0.125, 0.25, 0.5, 1.0 };
    s.stepBeats = rates[juce::jlimit (0, 3, param ("gsRate"))];
    s.gate = value ("gsGate");
    const int oct = 12 * juce::jlimit (-2, 2, param ("gsOct"));
    s.lo = 48 + oct; s.hi = 72 + oct;
    s.combine = param ("gsCombine");
    s.rhythm = param ("gsRhythm");
    s.mirror = flag ("gsMirror");
    return s;
}

void FractalKeysProcessor::gsRebuild()
{
    const auto s = gsSettings();
    auto res = psy::stargeo::compose (gsLines, s);
    // In Tonart einrasten (optional): jeder Ton auf die nächste Stufe der aktuellen Tonart
    if (flag ("gsSnap"))
    {
        const auto key = currentKey();
        for (auto& n : res.notes) n.pitch = juce::jlimit (0, 127, key.degreeToNote (key.nearestDegree (n.pitch)));
    }
    gsInfo = {};
    // Melodie-Engine (optional): die Geometrie-Phrase wird wie gespielt interpretiert (Akkordfolge, Profil, Intelligenz)
    if (flag ("gsMelEng") && ! res.notes.empty())
    {
        psy::phrase::Phrase ph;
        ph.length = (int64_t) std::llround (res.lengthBeats * psy::phrase::kPPQ);
        for (auto& n : res.notes)
        {
            psy::phrase::Note pn;
            pn.start = (int64_t) std::llround (n.start * psy::phrase::kPPQ);
            pn.length = (int32_t) std::max<int64_t> (1, std::llround (n.len * psy::phrase::kPPQ));
            pn.pitch = (uint8_t) juce::jlimit (0, 127, n.pitch);
            pn.velocity = (uint8_t) juce::jlimit (1, 127, (int) std::lround (n.vel * 127.0f));
            ph.notes.push_back (pn);
        }
        ph.sort();
        std::vector<std::pair<juce::String, std::vector<NoteEvent>>> tracks;
        juce::String how; int changed = 0;
        if (interpretPhraseToTracks (ph, tracks, how, changed) && tracks.size() > 1)
        {
            std::vector<psy::stargeo::Note> out;
            for (auto& e : tracks[1].second) out.push_back ({ e.startSteps, e.lengthSteps, e.note, e.velocity, 0 });
            res.notes = out;
            gsInfo = juce::String::fromUTF8 ("Melodie-Engine (") + how + "): " + juce::String (changed) + juce::String::fromUTF8 (" Töne verändert");
        }
    }
    gsNotes = res.notes;
    gsLength = res.lengthBeats;
    GsRt rt;
    for (auto& n : gsNotes)
        if (rt.n < (int) rt.notes.size()) rt.notes[(size_t) rt.n++] = { n.start, n.len, n.pitch, n.vel };
    std::sort (rt.notes.begin(), rt.notes.begin() + rt.n, [] (const IdeaNoteRt& a, const IdeaNoteRt& b) { return a.start < b.start; });
    rt.lengthBeats = gsLength;
    rt.rootMidi = 60 + param ("gsRoot") + 12 * juce::jlimit (-2, 2, param ("gsOct"));
    rt.version = ++gsPubVersion;
    gsToAudio.publish (rt);
    // Zustand: Linien „q,r,e;…“, Startzelle, Seed
    juce::StringArray ls;
    for (auto& l : gsLines) ls.add (juce::String (l.start.q) + "," + juce::String (l.start.r) + "," + juce::String (l.dir));
    apvts.state.setProperty ("gsLines", ls.joinIntoString (";"), nullptr);
    apvts.state.setProperty ("gsStart", juce::String (gsStart.q) + "," + juce::String (gsStart.r), nullptr);
    apvts.state.setProperty ("gsSeed", (juce::int64) gsSeedCounter, nullptr);
    ++gsUiVersion;
}

void FractalKeysProcessor::gsRestore()
{
    gsLines.clear();
    const auto ls = apvts.state.getProperty ("gsLines").toString();
    for (auto& t : juce::StringArray::fromTokens (ls, ";", ""))
    {
        const auto f = juce::StringArray::fromTokens (t, ",", "");
        if (f.size() >= 3 && gsLines.size() < 3) gsLines.push_back ({ { f[0].getIntValue(), f[1].getIntValue() }, juce::jlimit (0, 11, f[2].getIntValue()) });
    }
    const auto st = juce::StringArray::fromTokens (apvts.state.getProperty ("gsStart").toString(), ",", "");
    gsStart = st.size() >= 2 ? psy::stargeo::Hex { st[0].getIntValue(), st[1].getIntValue() } : psy::stargeo::Hex {};
    if (! psy::stargeo::locate (gsStart).valid) gsStart = {};
    gsSeedCounter = (uint32_t) (juce::int64) apvts.state.getProperty ("gsSeed", 0);
    if (gsLines.empty() && ! apvts.state.hasProperty ("gsLines")) gsLines.push_back ({ {}, 7 });   // Start: Quinten ab dem Zentrum
    gsRebuild();
}

void FractalKeysProcessor::gsToggleLine (int dir)
{
    for (size_t i = 0; i < gsLines.size(); ++i)
        if (gsLines[i].dir == dir && gsLines[i].start == gsStart) { gsLines.erase (gsLines.begin() + (long) i); gsRebuild(); return; }
    if (gsLines.size() >= 3) gsLines.erase (gsLines.begin());
    gsLines.push_back ({ gsStart, dir });
    gsRebuild();
}

void FractalKeysProcessor::gsSetStart (psy::stargeo::Hex h)
{
    if (! psy::stargeo::locate (h).valid) return;
    gsStart = h;
    for (auto& l : gsLines) l.start = h;    // alle Linien beginnen an der gewählten Zelle
    gsRebuild();
}

void FractalKeysProcessor::gsVary()
{
    gsLines = psy::stargeo::variation (++gsSeedCounter);
    if (! gsLines.empty()) gsStart = gsLines.front().start;
    gsRebuild();
}

void FractalKeysProcessor::gsClear() { gsLines.clear(); gsRebuild(); }

void FractalKeysProcessor::gsAudition (const std::vector<psy::stargeo::Note>& notes)
{
    std::vector<LibPrevNote> v;
    for (auto& n : notes) v.push_back ({ n.start, n.len, juce::jlimit (0, 127, n.pitch), n.vel });
    std::sort (v.begin(), v.end(), [] (const LibPrevNote& a, const LibPrevNote& b) { return a.start < b.start; });
    {
        const juce::SpinLock::ScopedLockType sl (libPrevLock);
        libPrevPending = std::move (v);
    }
    libPrevNew = true;
}

juce::File FractalKeysProcessor::gsWriteMidi()
{
    if (gsNotes.empty()) return {};
    std::vector<NoteEvent> ev;
    for (auto& n : gsNotes) ev.push_back ({ n.start, n.len, juce::jlimit (0, 127, n.pitch), n.vel });
    return writeTracksFile ({ { juce::String::fromUTF8 ("Geometrie"), ev } }, "FractalKeys Geometrie", { param ("channel"), param ("channel") });
}

// Audio-Thread: Geometrie-Phrase in Schleife; die erste gehaltene Taste setzt den Grundton (Transposition).
void FractalKeysProcessor::runGeometry (double beatFrom, double beatTo, int sampleFrom, double spb, int channel)
{
    const auto& G = gsToAudio.read();
    if (held.empty() || G.n == 0 || G.lengthBeats <= 0.0) { gsRunning = false; return; }
    if (! gsRunning || gsRestartReq || G.version != gsVersion)
    {
        if (! gsRunning || gsRestartReq) gsLoopStart = beatFrom;
        gsRunning = true; gsRestartReq = false; gsVersion = G.version;
        const double rel = std::fmod (std::max (0.0, beatFrom - gsLoopStart), G.lengthBeats);
        gsLoopStart = beatFrom - rel;
        gsNext = 0; while (gsNext < G.n && G.notes[(size_t) gsNext].start < rel - 1e-9) ++gsNext;
    }
    auto sampleAt = [&] (double at) { return juce::jlimit (sampleFrom, sampleFrom + (int) std::ceil ((beatTo - beatFrom) * spb) - 1,
                                                           sampleFrom + (int) std::lround ((at - beatFrom) * spb)); };
    for (int guard = 0; guard < 1024; ++guard)
    {
        if (gsNext >= G.n) { gsLoopStart += G.lengthBeats; gsNext = 0; }
        const auto& n = G.notes[(size_t) gsNext];
        const double at = gsLoopStart + n.start;
        if (at >= beatTo) break;
        ++gsNext;
        if (at >= beatFrom - 1e-9) seqNoteOn (juce::jlimit (0, 127, n.pitch + gsOffset), n.vel, n.len * spb, sampleAt (at), channel);
    }
}

void FractalKeysProcessor::runSequencer (double beatFrom, double beatTo, int sampleFrom, double samplesPerBeat,
                                     bool hostPlaying, int mode, int channel)
{
    if (beatTo <= beatFrom) return;
    if (generatorsActive()) { runGenerators (beatFrom, beatTo, sampleFrom, samplesPerBeat, hostPlaying); return; }
    if (dialogActive()) { runDialog (beatFrom, beatTo, sampleFrom, samplesPerBeat, channel); return; }
    if (melodyActive() && flag ("ideaPlay")) { runIdeas (beatFrom, beatTo, sampleFrom, samplesPerBeat, channel); return; }
    if (gsActive()) { runGeometry (beatFrom, beatTo, sampleFrom, samplesPerBeat, channel); return; }
    if (melodyActive())   // MELODIE: alles passiert beim Anschlag (keine zeitgesteuerten Noten, keine Latenz)
    {
        // Motiv-Anzeige: nach 1/2 Schlag Pause ohne Taste gilt das Motiv als fertig (nur Anzeige, keine Noten)
        if (motN > 0 && held.empty() && melLastReleaseBeat > -1.0e8 && beatTo - melLastReleaseBeat >= 0.5) motifClose();
        return;
    }
    if (voicesActive()) { runVoices (beatFrom, beatTo, sampleFrom, samplesPerBeat, channel); return; }
    if (mode < 2)
    {
        const bool prog = progressionActive();
        const bool arpOn = arpEngaged();
        const bool follow = flag ("progFollow");
        // Akkordfolge läuft immer mit (gibt den Akkord vor); hörbar nur mit „Akkorde hören“ (ohne Arp)
        if (prog) runProgression (beatFrom, beatTo, sampleFrom, samplesPerBeat, channel, ! arpOn);   // Akkorde-Modul: hörbar, außer der ARP spielt sie
        if (journeyActive() && (! prog || follow || arpOn))
        {
            runJourney (beatFrom, beatTo, sampleFrom, samplesPerBeat, channel);   // mit Arp an: liefert nur die Töne
            if (arpOn) runArp (beatFrom, beatTo, sampleFrom, samplesPerBeat, channel);
        }
        else if (helixActive() && (! prog || follow || arpOn))
        {
            runHelix (beatFrom, beatTo, sampleFrom, samplesPerBeat, channel);     // mit Arp an: liefert nur die Töne
            if (arpOn) runArp (beatFrom, beatTo, sampleFrom, samplesPerBeat, channel);
        }
        else if (arpOn) runArp (beatFrom, beatTo, sampleFrom, samplesPerBeat, channel);
        else if (kosmosActive() && (! prog || follow)) runKosmos (beatFrom, beatTo, sampleFrom, samplesPerBeat, channel);
        return;
    }

    const double L = rateToBeats (param ("patRate"));
    const auto& keys = activeKeys();
    const bool autoPlay = flag ("patAuto") && hostPlaying && keys.empty();
    if (keys.empty() && ! autoPlay) return;

    // Swing: jeder zweite Step kommt etwas später
    const double swingBeats = (double) value ("swing") * L;
    const int64_t kStart = (int64_t) std::ceil (beatFrom / L - 1e-7) - (swingBeats > 0.0 ? 1 : 0);
    const int64_t kEnd   = (int64_t) std::ceil (beatTo / L - 1e-7);
    const int sampleTo = sampleFrom + (int) std::lround ((beatTo - beatFrom) * samplesPerBeat);

    for (int64_t k = kStart; k < kEnd; ++k)
    {
        const double t = (double) k * L + ((k & 1) != 0 ? swingBeats : 0.0);
        if (t < beatFrom - 1e-9 || t >= beatTo) continue;
        int s = sampleFrom + (int) std::lround ((t - beatFrom) * samplesPerBeat);
        s = juce::jlimit (sampleFrom, std::max (sampleFrom, sampleTo - 1), s);
        emitPendingOffs (sampleFrom, s + 1, channel);

        // ---------- Pattern ----------
        {
            const auto key = currentKey();
            const int n = key.size();
            const int len = audioPattern.length();
            if (len <= 0) continue;

            int idx;
            int base;
            int64_t cycle = 0;
            // Home/Base: Tonhöhe immer aus der Pianoroll (exportBaseDegree = Anzeige = MIDI-Export); bei laufender DAW
            // folgt die Position der Song-Position -> jeder Loop-Durchlauf an derselben Stelle spielt exakt dieselben Noten.
            const bool home = homeBassActive (mode);
            if (autoPlay || (home && hostPlaying))
            {
                idx = (int) (((k % len) + len) % len); // taktgenau zum Song
                cycle = k >= 0 ? k / len : 0;
                base = exportBaseDegree();
            }
            else if (home)
            {
                const int64_t pos = flag ("patRetrig") ? patIndex : k;   // ohne DAW-Wiedergabe: ab Tastendruck
                idx = (int) (((pos % len) + len) % len);
                cycle = pos >= 0 ? pos / len : 0;
                ++patIndex;
                base = exportBaseDegree();
            }
            else
            {
                const int64_t pos = flag ("patRetrig") ? patIndex : k;
                idx = (int) (((pos % len) + len) % len);
                cycle = pos >= 0 ? pos / len : 0;
                ++patIndex;
                // Was du in der Pianoroll siehst, hörst du: Grundton in Oktave 3 (z. B. C3)
                // spielt das Pattern genau so, wie es angezeigt wird (inkl. Oktave-Regler).
                // Andere Tasten transponieren es tonleitereigen, eine Oktave höher = +1 Oktave.
                base = exportBaseDegree() + (keys.back().degree - 5 * n);
                // Bassline: gespielte Taste = Ausgabe-Oktave (C1 in Cubase gespielt -> Bass auf C1), keine automatische Verschiebung
                if (isBass()) base = keys.back().degree;   // Master Oktave zentral am Ausgang
            }
            // VARIATIONEN (11.12.): ein Schalter für live und Clip – live klingt Wiederholung k wie im Clip (Variante k)
            static const int loopCountsLive[] = { 1, 2, 4, 8, 16 };
            const bool varOn = (flag ("expEvolve") || flag ("liveEvolve")) && ! audioCycles.empty() && ! isLead();
            const int varLoops = loopCountsLive[juce::jlimit (0, 4, param ("expLoops"))];
            const int64_t varN = varLoops > 1 ? (int64_t) varLoops : (int64_t) audioCycles.size();
            const int varIdx = varOn ? (int) ((cycle % varN) % (int64_t) audioCycles.size()) : -1;
            const Pattern& basePat = varOn ? audioCycles[(size_t) varIdx] : audioPattern;
            // 15.12.: MIDI-Modifier LIVE – pro Durchlauf neue Längen/Velocity (einmal pro Durchlauf berechnet)
            const uint32_t mk = modifierKey();
            if (mk != 0 && (cycle != liveModCycle || mk != liveModKey || patternVersion.load() != liveModVersion || varIdx != liveModVar))
            {
                liveModPat = liveModified (basePat, cycle);
                liveModCycle = cycle; liveModKey = mk; liveModVersion = patternVersion.load(); liveModVar = varIdx;
            }
            const Pattern& playPat = mk != 0 ? liveModPat : basePat;
            base += param ("patOct") * n;
            playingStep = idx;
            liveCycleUi = varOn ? varIdx : -1;

            if (idx >= playPat.length()) continue;
            const auto& st = playPat.steps[(size_t) idx];
            // ---- Beziehungs-Engine (nur Bassline; alles aus = wie bisher) ----
            const bool bassRel = isBass();
            if (bassRel && flag ("relChord"))
                if (const int rootPc = progRootAtBeat (t); rootPc >= 0)
                    base += psy::relations::degreeForRoot (key, rootPc);   // Bass folgt der (stummen) Akkordfolge
            if (bassRel && flag ("relDuo") && audioDuo.length() > 0)
            {
                // Lead-Partner auf eigenem MIDI-Kanal: spielt in die Lücken, auf die Akzente oder frei
                const int di = idx % audioDuo.length();
                const auto& ds = audioDuo.steps[(size_t) di];
                const bool bassOn = st.on && psy::stepPlays (st, 0x9e3779b9u, cycle, idx);
                if (psy::relations::duoPlays (param ("relDuoMode"), ds.on, bassOn, st.velocity >= 0.8f))
                {
                    float rv = 1.0f;
                    if (psy::density::keeps (relDensityAt (t, rv), t))
                        genNoteOn (param ("relDuoCh"), key.degreeToNote (base + param ("relDuoOct") * n + ds.degree),
                                   juce::jlimit (0.05f, 1.0f, ds.velocity * rv), audioDuo.lengthWithFactor (di, noteLengthFactor()) * L * samplesPerBeat, s);
                }
            }
            if (! st.on) continue;
            if (! psy::stepPlays (st, 0x9e3779b9u, cycle, idx)) continue;   // Phase 7: Play Probability (pro Durchlauf neu)
            if (bassRel && ! psy::relations::bassAllowed (t, param ("relKick"), param ("relKickGrid"))) continue;   // Bass und Kick
            const int note = key.degreeToNote (base + st.degree) + st.chroma;   // chroma: Halbton ohne Skalenbindung (9.12.)
            if (std::abs (st.ratchet) > 1)
            {
                // Roll: Step in schnelle Wiederholungen zerhacken, Lautstärke steigt (oder fällt) an
                const int r = juce::jlimit (2, 4, std::abs (st.ratchet));
                const double sub = L * samplesPerBeat / r;
                const int trillNote = st.trill != 0 ? key.degreeToNote (base + st.degree + st.trill) + st.chroma : note;   // Hitech-Triller: oben, Grundton, oben, …
                for (int k = 0; k < r; ++k)
                {
                    const float v = psy::stepVelocity (ratchetSubVelocity (playPat, idx, k), st, 0x9e3779b9u, cycle, idx);
                    const int nk = (k % 2 == 0) ? trillNote : note;
                    if (k == 0) seqNoteOn (nk, v, sub * 0.8, s, channel);
                    else pendingOns.push_back ({ nk, v, sub * 0.8, sampleClock + s + (int64_t) (k * sub) });
                }
            }
            else
                seqNoteOn (note, psy::stepVelocity (st.velocity, st, 0x9e3779b9u, cycle, idx), playPat.lengthWithFactor (idx, noteLengthFactor()) * L * samplesPerBeat, s, channel);
        }
    }
}

ArpSettings FractalKeysProcessor::currentArpSettings() const
{
    ArpSettings s;
    s.numSteps = juce::jlimit (1, kMaxArpSteps, param ("arpSteps"));
    s.globalBeats = rateToBeats (param ("arpRate"));
    if (flag ("arpHzMode")) s.globalBeats = juce::jlimit (0.02, 8.0, lastBpm.load() / 60.0 / (double) value ("arpHz"));
    else
    {
        if (flag ("arpTrip")) s.globalBeats *= 2.0 / 3.0;
        if (flag ("arpDot"))  s.globalBeats *= 1.5;
    }
    s.transMode = param ("arpTrans");
    s.gate = value ("arpGate");
    s.chance = value ("arpChance");
    s.repeats = param ("arpRepeats");
    s.offset = param ("arpOffset");
    s.shift = param ("arpShift");
    s.range = param ("arpRange");
    for (int i = 0; i < kMaxArpSteps; ++i)
    {
        const auto& P = arpStepPtr[(size_t) i];   // im Konstruktor aufgelöst (gleiche Parameter wie "arpS<i>A" usw.)
        s.steps[i].action = (int) std::lround (P.a->load());
        s.steps[i].rate   = (int) std::lround (P.r->load()) - 1;
        s.steps[i].chance = P.c->load();
        s.steps[i].oct    = (int) std::lround (P.o->load());
        s.steps[i].enabled = P.e->load() > 0.5f;
        s.steps[i].len     = P.l->load();
        s.steps[i].vel     = P.v->load();
    }
    // Step-Sequenzer aus: der Arp läuft gleichmäßig im Pattern-Tempo durch die Töne (nur Shape, Oktaven, Transpose)
    if (! flag ("arpStepsOn"))
    {
        s.numSteps = 1;
        s.offset = 0;
        s.steps[0] = ArpStepDef {};
        s.steps[0].action = (int) ArpAction::Next;
        s.steps[0].enabled = true;
    }
    return s;
}

std::vector<int> FractalKeysProcessor::arpPool (const std::vector<int>& notes) const
{
    const auto ms = currentMuster();
    // 17.12.: Die Muster (Stern, Torus, Coltrane …) gehören zur Seite KOSMOS. Seit KOSMOS ausgeblendet ist, lässt sich das Muster
    // nicht mehr wählen – der Standard „Stern“ ließ den ARP auf der Akkordseite und im Noten-Modus eine Quarten-Kette durch
    // alle 12 Töne spielen (40 % der Töne außerhalb der Skala, Akkord und Richtung ohne Wirkung). Außerhalb von KOSMOS spielt
    // der ARP deshalb immer die gehaltenen Töne bzw. den Akkord (Richtung und Oktaven wirken wieder).
    if (ms.muster != Muster::Klassisch && ! notes.empty() && activeModule() == ModKosmos)
        return musterSequence (notes.front(), ms, currentKey());   // Muster beginnt auf der (ersten) gespielten Taste / dem Akkord-Grundton
    const auto mode = (ArpMode) param ("arpMode");
    auto seq = buildArpSequence (notes, mode, param ("arpOct"), (uint32_t) juce::Time::getMillisecondCounter());
    if (mode == ArpMode::Random)
    {
        std::mt19937 r ((uint32_t) seq.size() * 7919u + (uint32_t) juce::Time::getMillisecondCounter());
        std::shuffle (seq.begin(), seq.end(), r);
    }
    return seq;
}

void FractalKeysProcessor::runArp (double beatFrom, double beatTo, int sampleFrom, double spb, int channel)
{
    const auto& keys = activeKeys();
    if (keys.empty()) { arpRunning = false; return; }

    const auto s = currentArpSettings();
    static const double lq[] = { 0.0, 0.25, 0.5, 1.0, 4.0 };
    const double grid = lq[juce::jlimit (0, 4, param ("arpLaunchQ"))];
    auto quant = [&] (double b) { return grid > 0.0 ? std::ceil (b / grid - 1e-7) * grid : b; };
    if (! arpRunning)
    {
        arpRunning = true;
        arpBarAnchor = quant (beatFrom);
        arpEngine.reset (s);
        arpNextBeat = quant (beatFrom);
        arpSeqDirty = true;
        lastArpNotes.clear();
        progStartBeat = arpNextBeat;
        progIndex = 0;
    }
    if (arpNextBeat < beatFrom - 8.0 || arpNextBeat > beatTo + 8.0)   // Sprung im Song
        arpNextBeat = quant (beatFrom);
    if (arpSeqDirty)
    {
        arpSeq = arpPool (notesForArp());
        arpSeqDirty = false;
    }

    const auto key = currentKey();
    const int sampleTo = sampleFrom + (int) std::lround ((beatTo - beatFrom) * spb);
    const float vel = keys.back().velocity;
    int guard = 0;
    while (arpNextBeat < beatTo && guard++ < 512)
    {
        int smp = sampleFrom + (int) std::lround ((std::max (arpNextBeat, beatFrom) - beatFrom) * spb);
        smp = juce::jlimit (sampleFrom, std::max (sampleFrom, sampleTo - 1), smp);
        emitPendingOffs (sampleFrom, smp + 1, channel);

        if (progressionActive())
        {
            // Akkordfolge: der Arp spielt den gerade aktiven Akkord
            const int idx = std::max (0, playingChord.load());
            if (idx != progIndex) { progIndex = idx; arpSeq = arpPool (notesForArp()); }
        }
        // Retrigger alle 1/2/4 Takte: Steps und Transpose beginnen von vorn
        {
            const int rt = param ("arpRetrig");
            if (rt >= 2)
            {
                const double every = 4.0 * (rt == 2 ? 1 : rt == 3 ? 2 : 4);
                if (arpNextBeat >= arpBarAnchor + every - 1e-6)
                {
                    while (arpNextBeat >= arpBarAnchor + every - 1e-6) arpBarAnchor += every;
                    arpEngine.reset (s);
                }
            }
        }
        if (arpEngine.finished()) { arpNextBeat += s.globalBeats; playingArpStep = -1; continue; }
        // Phase 11: Zufall des ARP (Zufall-Aktion, Chance) hängt nur von der Song-Position ab -> jeder Bounce/Loop gleich
        if (flag ("arpStable")) arpRng.seed ((uint32_t) psy::density::mix ((uint64_t) psy::density::slotOf (arpNextBeat) ^ 0x41525021ull));   // Schalter, Standard aus = wie bisher
        const auto ev = arpEngine.next (arpSeq, s, key, arpRng, [] (int r) { return rateToBeats (r); });
        playingArpStep = ev.step;
        arpStepResult[(size_t) juce::jlimit (0, kMaxArpSteps - 1, ev.step)] = ev.disabled ? 0 : ev.skipped ? 2 : 1;
        if (ev.tie)
        {
            // Halten: die vorigen Noten klingen einen Step länger
            for (auto& po : pendingOffs)
                if (std::find (lastArpNotes.begin(), lastArpNotes.end(), po.note) != lastArpNotes.end())
                    po.time += (int64_t) (ev.lengthBeats * spb);
        }
        else
        {
            // Swing: ungerade Steps später (über die Warteschlange, falls es über den Block hinausgeht)
            const double sw = (ev.step % 2 == 1) ? (double) value ("swing") * ev.lengthBeats * spb : 0.0;
            for (int n : ev.notes)
            {
                const float v = ev.velocity >= 0.0f ? ev.velocity : vel;   // Phase 7b: eigene Step-Velocity
                if (sw < 1.0) seqNoteOn (n, v, ev.gateBeats * noteLengthFactor() * spb, smp, channel);
                else pendingOns.push_back ({ n, v, ev.gateBeats * noteLengthFactor() * spb, sampleClock + smp + (int64_t) sw });
            }
            if (! ev.notes.empty()) lastArpNotes.assign (ev.notes.begin(), ev.notes.end());   // 17.12.: ohne neue Speicheranforderung (Platz ist reserviert)
        }
        arpNextBeat += ev.lengthBeats;
    }
}

// Akkordfolge ohne Arp: Block-Akkorde, jeder so lang wie eingestellt
void FractalKeysProcessor::computeProgLens (const std::vector<Chord>& prog, int cycle)
{
    auto s = lenSettings();
    progLensN = psy::chordplus::computeLens (prog, s, cycle, progLens);
}

// Strum: Verzögerung (in Schlägen) für den Ton i eines Akkords – Rang nach Tonhöhe, „Ab“ = höchster zuerst
double FractalKeysProcessor::strumDelay (const std::vector<int>& chord, size_t i, bool down, double step)
{
    int rank = 0;
    for (size_t j = 0; j < chord.size(); ++j)
        if (chord[j] < chord[i] || (chord[j] == chord[i] && j < i)) ++rank;
    const int n = (int) chord.size();
    return step * (double) (down ? n - 1 - rank : rank);
}

void FractalKeysProcessor::runProgression (double beatFrom, double beatTo, int sampleFrom, double spb, int channel, bool hear)
{
    namespace cp = psy::chordplus;
    const auto& keys = activeKeys();
    if (keys.empty()) { progRunning = false; playingChord = -1; progCurrentRoot = -1; progJourneyPhaseUi = -1; return; }
    auto& prog = progRtBuf;   // gleicher Inhalt wie getProgression(), aber ohne neue Speicheranforderung pro Block
    prog.clear();
    // 26.12.: Tasten-Verhalten der Akkordseite. 0 = die Folge spielt genau so, wie sie da steht (jede Taste, deine Tonart),
    // 1 = die Taste verschiebt die Lage der Akkorde (wie bis 24.12.; tiefe Clip-Noten = sehr tiefe Akkorde),
    // 2 = jede Taste ist ein Akkord der Skala (immer in der Tonart).
    const int keyMode = progKeyMode();
    int keyTranspose = 0;
    bool keepVoicing = false;
    if (keyMode == 2)
    {
        const auto key = currentKey();
        const int n = std::max (1, key.size());
        const int deg = keys.back().degree;                       // zuletzt gedrückte Taste
        const int degIn = posMod (deg, n);
        // Oktave der Taste: C3–H3 = wie angezeigt; nur ganze Oktaven, höchstens zwei rauf oder runter
        keyTranspose = 12 * juce::jlimit (-2, 2, keys.back().inNote / 12 - 5);
        if (progRunning && deg != progKeyDeg)
        {
            // neue Taste bei laufendem Akkord: alter Akkord endet genau hier, der neue führt die Stimmen weiter
            for (int nn = 0; nn < 128; ++nn)
                if (seqSounding[(size_t) nn]) { outEvents.push_back ({ sampleFrom, 0, juce::MidiMessage::noteOff (channel, nn) }); seqSounding[(size_t) nn] = false; }
            pendingOffs.clear(); pendingOns.clear();
            progRunning = false;
            keepVoicing = true;
        }
        progKeyDeg = deg;
        progKeyDegUi = degIn;
        prog.push_back (psy::harmony::diatonic (key, degIn));
    }
    else
    {
        progKeyDeg = -100000; progKeyDegUi = -1;
        for (int i = 0, n = juce::jlimit (0, maxProg, progLen.load()); i < n; ++i) prog.push_back (Chord::unpack (progData[(size_t) i].load()));
    }
    if (prog.empty()) return;
    const int sampleTo = sampleFrom + (int) std::lround ((beatTo - beatFrom) * spb);
    if (! progRunning)
    {
        std::vector<int>& keepV = progKeepBuf;   // Stimmführung über den Tastenwechsel behalten (Puffer wird wiederverwendet)
        if (keepVoicing) keepV = progPlay.empty() ? progVoicing : progPlay;
        progRunning = true;
        progCatchUp = true;
        {
            // 11.12.: Start auf das 16tel-Raster legen – liegt die Note knapp daneben (DAW-Rundung, Clip-Start), gilt dieses 16tel,
            // sonst das nächste. Vorher wurde abgerundet: der erste Akkord-Anschlag lag dann schon „in der Vergangenheit“ und
            // der erste Akkord blieb stumm, bis der nächste Akkord kam (z. B. erst ab dem nächsten Takt).
            const double q = beatFrom * 4.0, r = std::round (q);
            progStartBeat = (std::abs (q - r) < 0.1 ? r : std::ceil (q)) / 4.0;
        }
        progAutoStart = progStartBeat;
        progLastIdx = -1;
        progVoicing.clear();
        progPlay.clear();
        progPrevPlayed.clear();
        progLastCycle = -1;
        progLastTransIdx = -1;
        progMelPrev = -1;
        progSongStep = 0;
        progSongA = prog;
        progSongB.clear();
        progCycleStart = progStartBeat;
        progCycle = 0;
        if (keepVoicing) { progVoicing = keepV; progPrevPlayed = keepV; }
    }
    if (progStartBeat > beatTo + 64.0 || progStartBeat < beatFrom - 100000.0) { progStartBeat = beatFrom; progAutoStart = beatFrom; progCycleStart = beatFrom; progCycle = 0; }
    const int transpose = keyMode == 1 ? inputRootNote (keys) - (60 + currentKey().root) : keyTranspose;
    const int rhythm = param ("progRhythm");
    const int autoMode = param ("progAuto");
    static const double autoBeats[] = { 16.0, 32.0, 64.0 };
    const double autoLen = autoBeats[juce::jlimit (0, 2, param ("progAutoBars"))];
    const float vel = keys.back().velocity;
    // Melodie aus Akkorden: über oder statt der Akkorde
    const bool melInstead = param ("progMelMode") == cp::MInstead;
    int melRate = param ("progMelody");
    if (melInstead && melRate == 0) melRate = 1;   // „statt der Akkorde“ braucht eine Melodie: 8tel
    cp::MelSettings ms;
    ms.tones = param ("progMelTones");
    ms.dir = param ("progMelDir");
    ms.density = value ("progMelDens");
    ms.jump = value ("progMelJump");
    ms.rhythm = value ("progMelRhy");
    const float melGate = value ("progMelGate");
    const int melLenMode = param ("progMelLen");
    const int transType = param ("progTrans");
    const float transAmt = value ("progTransAmt");
    const int journeySel = param ("progJourney");
    const int voicingSel = param ("progVoicing");
    // Raster: 16tel
    double gFirst = std::ceil (beatFrom * 4.0 - 1e-6) / 4.0;
    if (progCatchUp && progStartBeat < gFirst - 1e-9 && progStartBeat > beatFrom - 0.05) gFirst = progStartBeat;   // Startpunkt knapp vor der Note: nicht überspringen
    for (double g = gFirst; g < beatTo - 1e-9; g += 0.25)
    {
        // Auto-Wechsel: neue Folge (frei oder in Song-Form A A B A' C B' …)
        if (autoMode > 0 && keyMode != 2 && g - progAutoStart >= autoLen - 1e-6)
        {
            progAutoStart = g;
            std::vector<Chord> next;
            if (autoMode == 1) next = makeNewProgression (prog, progRngRt, nullptr);
            else
            {
                static const char form[] = { 'A', 'B', 'A', 'C', 'B', 'A' };   // nach dem ersten A
                const char f = form[progSongStep++ % 6];
                if (f == 'A') { next = progSongA; if (progSongStep > 2) psy::harmony::mutate (next, currentKey(), value ("progCourage"), value ("progColor"), progRngRt); }
                else if (f == 'B') { if (progSongB.empty()) progSongB = makeNewProgression (progSongA, progRngRt, nullptr); next = progSongB; }
                else next = makeNewProgression (progSongA, progRngRt, nullptr);
            }
            if (! next.empty()) { setProgressionRt (next); prog = next; progStartBeat = g; progLastIdx = -1; progCycleStart = g; progCycle = 0; }
        }
        // Runde und Akkord bestimmen. Längen können sich pro Runde ändern (Zufall/Muster/Progressiv),
        // deshalb läuft die Runde als Zustand mit; bei konstanten Längen identisch zu „Position modulo Gesamtlänge“.
        if (g < progCycleStart - 1e-6 || g - progCycleStart > 100000.0) { progCycleStart = progStartBeat; progCycle = 0; }   // DAW sprang zurück
        computeProgLens (prog, progCycle);
        double total = 0.0;
        for (int i = 0; i < progLensN; ++i) total += progLens[(size_t) i];
        if (total <= 0.0) break;
        for (int guard = 0; g - progCycleStart >= total - 1e-6 && guard < 100000; ++guard)
        {
            progCycleStart += total;
            ++progCycle;
            computeProgLens (prog, progCycle);
            total = 0.0;
            for (int i = 0; i < progLensN; ++i) total += progLens[(size_t) i];
            if (total <= 0.0) break;
        }
        if (total <= 0.0) break;
        progCycleUi = progCycle;
        const double within = g - progCycleStart;
        int idx = 0;
        double cStart = 0.0;
        for (; idx < progLensN; ++idx)
        {
            const double L = progLens[(size_t) idx];
            if (within < cStart + L - 1e-6) break;
            cStart += L;
        }
        idx = juce::jlimit (0, progLensN - 1, idx);
        Chord c = prog[(size_t) idx];
        const double L = progLens[(size_t) idx];
        const int cycle = progCycle;
        if (c.rest)
        {
            // Pause: nichts spielen; der nächste Akkord führt vom letzten Klang weiter
            playingChord = idx; progLastIdx = idx; progLastCycle = cycle;
            continue;
        }
        // Harmonische Reise: ruhig -> Spannung -> Höhepunkt -> Auflösung (nutzt Spannung/Chaos, keine eigenen Regler)
        const auto jr = cp::journey (journeySel, cycle);
        progJourneyPhaseUi = jr.phase;
        if (jr.phase == cp::JPeak && c.ext == 0 && c.kind == 0)
            psy::harmony::colourize (c, currentKey(), currentKey().nearestDegree (c.root + 60), 1);           // Höhepunkt: komplexere Akkorde
        if (jr.lastRound && idx == progLensN - 1 && progLensN > 1)
        {
            const auto tonic = psy::harmony::diatonic (currentKey(), 0);                                    // Auflösung: zurück zum Ruhepunkt
            c.root = tonic.root; c.minor = tonic.minor; c.kind = tonic.kind; c.ext = 0;
        }
        if (idx != progLastIdx || cycle != progLastCycle)
        {
            if (idx != progLastIdx || jr.phase >= 0)
            {
                if (! progPlay.empty()) progPrevPlayed = progPlay;
                progVoicing = psy::harmony::voiceLead (c, progVoicing, 57 + transpose);
                progLastIdx = idx;
                playingChord = idx;
                progCurrentRoot = c.root;
                arpSeqDirty = true;
            }
            progLastCycle = cycle;
            psy::chordfx::Fx fx;
            fx.tension = value ("progTension");
            fx.voicing = voicingSel < psy::chordfx::NumVoicings ? voicingSel : 0;
            fx.evolve = value ("progEvolve");
            fx.chaos = value ("progChaos");
            float spread = value ("progSpread");
            if (jr.phase >= 0)
            {
                const float peak = fx.tension > 0.01f ? fx.tension : 0.7f;
                fx.tension = peak * jr.curve;
                fx.chaos = juce::jlimit (0.0f, 1.0f, fx.chaos * (0.5f + jr.curve));
                spread = juce::jlimit (0.0f, 1.0f, spread + 0.15f * jr.curve);
            }
            progPlay = psy::chordfx::apply (progVoicing, posMod (c.root + transpose, 12), transpose, currentKey(), fx, cycle, idx);
            if (voicingSel == cp::VSmart)
            {
                // Voicing „Intelligent“: gleiche Töne (inkl. Spannung/Evolution), Lage nach Farbe/Breite/Glätte, geführt vom vorigen Klang
                int pcs[psy::smartvoicing::kMaxTones], pv[psy::smartvoicing::kMaxTones];
                for (auto& x : progPlay) x -= transpose;                       // in untransponierter Lage wählen (wie Export)
                const int k = smartPcs (progPlay, posMod (c.root, 12), pcs);
                for (auto& x : progPlay) x += transpose;
                int pn = 0;
                for (int x : progPrevPlayed) if (pn < psy::smartvoicing::kMaxTones) pv[pn++] = x - transpose;
                const auto v = psy::smartvoicing::chooseNext (pcs, k, pv, pn, smartVoicingSettings());
                if (v.count > 0)
                {
                    progPlay.clear();
                    for (int j = 0; j < v.count; ++j) progPlay.push_back (juce::jlimit (0, 127, v.n[(size_t) j] + transpose));
                }
            }
            else if (voicingSel >= psy::chordfx::NumVoicings || std::abs (spread - 0.5f) >= 0.01f)
                progPlay = cp::postVoicing (progPlay, voicingSel, spread, progPrevPlayed.empty() ? progVoicing : progPrevPlayed, cycle, idx);
            if (c.nNotes > 0)
            {
                // eigene Töne aus der Piano Roll ersetzen das Voicing
                progPlay.clear();
                for (int j = 0; j < c.nNotes; ++j) progPlay.push_back (juce::jlimit (0, 127, (int) c.notes[(size_t) j] + transpose));
                std::sort (progPlay.begin(), progPlay.end());
            }
        }
        progCatchUp = false;   // erster Rasterpunkt nach dem Start ist verarbeitet
        if (! hear) continue;
        const float chaos = value ("progChaos");
        const int s16 = (int) std::llround (g * 4.0);
        const double rel = within - cStart;
        int smp = sampleFrom + (int) std::lround ((std::max (g, beatFrom) - beatFrom) * spb);
        smp = juce::jlimit (sampleFrom, std::max (sampleFrom, sampleTo - 1), smp);
        const auto& play = progPlay.empty() ? progVoicing : progPlay;
        // Note jetzt oder (zwischen den 16teln, z. B. Triolen) ein paar Samples später
        auto playAt = [&] (int note, float v, double lenBeats, double offsetBeats)
        {
            if (offsetBeats < 1e-6) { seqNoteOn (juce::jlimit (0, 127, note), v, lenBeats * spb, smp, channel); return; }
            pendingOns.push_back ({ juce::jlimit (0, 127, note), v, lenBeats * spb, sampleClock + smp + (int64_t) std::llround (offsetBeats * spb) });
        };
        const double strumStep = 0.0625 * (double) value ("progStrum");   // bis 1/64 pro Ton (≈ 27 ms bei 140 BPM)
        const int strumDir = param ("progStrumDir");
        bool gatedPedal = false;
        if (! melInstead && rhythm != psy::harmony::Pad)
        {
            const auto hs = psy::harmony::hits (rhythm, L, (int) play.size(), (uint32_t) cycle * 131u + (uint32_t) idx * 7u + 1u);
            gatedPedal = ! hs.empty();   // jeder Rhythmus (auch Arpeggio/Gebrochen): Bass wird zerhackt statt gehalten
        }
        if (! melInstead)
        {
            const uint32_t rseed = (uint32_t) cycle * 131u + (uint32_t) idx * 7u + 1u;
            int hitNo = -1;   // Nummer des Anschlags im Akkord (Strum „Wechselnd“: wie im Export)
            const auto hitList = psy::harmony::varyHits (psy::harmony::hits (rhythm, L, (int) play.size(), rseed), value ("progRhyVar"), cycle, idx);
            // Orgelpunkt bei zerhackten Rhythmen (Trance-Gate, Stabs, Pumpen …): der Bass folgt dem Gate statt durchzuklingen
            const int gatePedalPc = gatedPedal ? psy::harmony::pedalBass (param ("progPedal"), c, currentKey(), idx) : -1;
            int gatePedalNote = -1;
            if (gatePedalPc >= 0 && ! progVoicing.empty())
            {
                gatePedalNote = progVoicing.front() - 12;
                gatePedalNote = gatePedalNote - posMod (gatePedalNote - gatePedalPc, 12);
            }
            const int lowVoice = play.empty() ? -1 : (int) (std::min_element (play.begin(), play.end()) - play.begin());   // Arpeggio: Bass mit dem tiefsten Ton
            for (const auto& h : hitList)
            {
                ++hitNo;
                const double off = h.start - rel;
                if (off < -1e-6 || off >= 0.25 - 1e-6) continue;   // gehört in diese 16tel
                float v = juce::jlimit (0.05f, 1.0f, vel * h.vel);
                if (chaos > 0.001f)
                {
                    // Chaos: manche Schläge fallen weg (nie der erste), Lautstärke lebt
                    const uint32_t hh = psy::chordfx::hash ((uint32_t) s16 * 2246822519u + 77u + (uint32_t) std::llround (off * 12.0));
                    if (h.start > 1e-6 && psy::chordfx::unit (hh) < chaos * 0.2f) continue;
                    v = juce::jlimit (0.05f, 1.0f, v * (1.0f - chaos * 0.25f * psy::chordfx::unit (hh >> 7)));
                }
                const double len = std::min (h.len, L - h.start);
                if (h.voice < 0 && strumStep > 0.0 && play.size() > 1)
                {
                    // Strum: Akkordtöne nacheinander (tiefster zuerst bei „Auf“), Ende bleibt gleich
                    const bool down = strumDir == 1 || (strumDir == 2 && ((idx + hitNo) & 1) != 0);
                    for (size_t i = 0; i < play.size(); ++i)
                    {
                        const double d = strumDelay (play, i, down, strumStep);
                        playAt (play[i], v, std::max (0.05, len - d), off + d);
                    }
                }
                else if (h.voice < 0) for (int n : play) playAt (n, v, len, off);
                else if (h.voice < (int) play.size()) playAt (play[(size_t) h.voice], v, len, off);
                if (gatePedalNote >= 0 && (h.voice < 0 || h.voice == lowVoice)) playAt (gatePedalNote, juce::jlimit (0.05f, 1.0f, v * 0.9f), len, off);
            }
        }
        // Melodie aus den Akkorden (über bzw. statt der Akkorde)
        if (melRate > 0 && (melRate == 2 || s16 % 2 == 0))
        {
            const int step = melRate == 1 ? s16 / 2 : s16;
            const int m = cp::melodyNote (play, posMod (c.root + transpose, 12), progMelPrev, transpose, currentKey(), step, cycle, chaos, ms);
            if (m >= 0)
            {
                progMelPrev = m;
                const double stepLen = melRate == 1 ? 0.5 : 0.25;
                double ml = (melRate == 1 && ms.isDefault() && std::abs (melGate - 0.9f) < 0.005f) ? 0.45
                          : (melRate == 2 && ms.isDefault() && std::abs (melGate - 0.9f) < 0.005f) ? 0.22 : stepLen * melGate;   // Standard = exakt wie bisher
                if (melLenMode == 1) ml = stepLen * 0.98;
                else if (melLenMode == 2 && (psy::chordfx::hash ((uint32_t) s16 * 2654435761u + 5u) & 3u) == 0u) ml = stepLen * 1.9;
                const double mlen = std::min (ml, L - rel);
                seqNoteOn (m, juce::jlimit (0.05f, 1.0f, vel * (step % 2 == 0 ? 0.9f : 0.72f)), mlen * spb, smp, channel);
            }
        }
        // Orgelpunkt / Bass unter dem Akkord, einmal pro Akkord (nicht bei „nur Melodie“)
        const int pedalPc = psy::harmony::pedalBass (param ("progPedal"), c, currentKey(), idx);   // „Wie Folge“ = c.bass
        if (! melInstead && ! gatedPedal && std::abs (rel) < 1e-6 && pedalPc >= 0 && ! progVoicing.empty())
        {
            int b = progVoicing.front() - 12;
            b = b - posMod (b - pedalPc, 12);
            seqNoteOn (juce::jlimit (0, 127, b), juce::jlimit (0.05f, 1.0f, vel * 0.9f), L * 0.97 * spb, smp, channel);
        }
        // Übergänge zum nächsten Akkord (die Folge selbst bleibt unverändert)
        if (transType > 0 && progLensN > 1)
        {
            const int nIdx = (idx + 1) % progLensN;
            const auto& nc = prog[(size_t) nIdx];
            if (! nc.sameHarmony (c) && ! nc.rest)
            {
                const auto nextV = psy::harmony::voiceLead (nc, progVoicing, 57 + transpose);
                for (const auto& t : cp::transition (transType, transAmt, play, nextV, currentKey(), transpose, cycle, idx, L))
                {
                    const double at = L - t.before;
                    const double off = at - rel;
                    if (off < -1e-6 || off >= 0.25 - 1e-6) continue;
                    playAt (t.note, juce::jlimit (0.05f, 1.0f, vel * t.vel), t.len, off);
                }
            }
        }
    }
}

// Arp-Ergebnis als Noten (für Export und Vorschau): Grundton bzw. Grundakkord halten
std::vector<NoteEvent> FractalKeysProcessor::renderArp (double totalBeats, uint32_t seed) const
{
    if (progressionActive())
    {
        // Akkordfolge: Block-Akkorde oder pro Akkord arpeggiert
        std::vector<NoteEvent> out;
        const int transpose = (baseOctave() - 3) * 12;
        const bool arp = arpEngaged();
        const auto s = currentArpSettings();
        std::mt19937 rng (seed);
        int idx = 0;
        // Längen pro Akkord und Runde (Pro Akkord / Fest / Zufall / Muster / Progressiv)
        const auto progv = getProgression();
        const auto ls = lenSettings();
        std::array<double, maxProg> lens {};
        int cyc = 0, k = 0;
        int nl = psy::chordplus::computeLens (progv, ls, 0, lens);
        if (nl <= 0) return out;
        for (double b0 = 0.0, L = lens[0]; b0 < totalBeats - 1e-6; b0 += L, ++idx,
             (++k >= nl ? (k = 0, nl = std::max (1, psy::chordplus::computeLens (progv, ls, ++cyc, lens))) : 0), L = lens[(size_t) k])
        {
            const auto chord = progressionChordNotes (idx, transpose);
            if (progv[(size_t) k].rest || chord.empty()) continue;   // Pause im Clip: Stille
            if (! arp && param ("progRhythm") != psy::harmony::Pad)
            {
                // Rhythmus wie live (runProgression): gleiche Anschläge, Variation, Chaos, Strum und Orgelpunkt/Trance-Gate
                const double strumStep = 0.0625 * (double) value ("progStrum");
                const int strumDir = param ("progStrumDir");
                const float chaos = value ("progChaos");
                const uint32_t rseed = (uint32_t) cyc * 131u + (uint32_t) k * 7u + 1u;
                const auto hitList = psy::harmony::varyHits (psy::harmony::hits (param ("progRhythm"), L, (int) chord.size(), rseed), value ("progRhyVar"), cyc, k);
                const bool gated = ! hitList.empty();
                const int lowVoice = chord.empty() ? -1 : (int) (std::min_element (chord.begin(), chord.end()) - chord.begin());
                const int pedalPc = psy::harmony::pedalBass (param ("progPedal"), progv[(size_t) k], currentKey(), k);
                int pedalNote = -1;
                if (pedalPc >= 0 && ! chord.empty())
                {
                    pedalNote = *std::min_element (chord.begin(), chord.end()) - 12;
                    pedalNote -= posMod (pedalNote - pedalPc, 12);
                    pedalNote = juce::jlimit (0, 127, pedalNote);
                }
                int hitNo = -1;
                for (const auto& h : hitList)
                {
                    ++hitNo;
                    const double at = b0 + h.start;
                    if (at >= totalBeats - 1e-6) continue;
                    float v = juce::jlimit (0.05f, 1.0f, 0.85f * h.vel);
                    if (chaos > 0.001f)
                    {
                        const int s16 = (int) std::floor (at * 4.0 + 1e-6);
                        const double off = at - (double) s16 * 0.25;
                        const uint32_t hh = psy::chordfx::hash ((uint32_t) s16 * 2246822519u + 77u + (uint32_t) std::llround (off * 12.0));
                        if (h.start > 1e-6 && psy::chordfx::unit (hh) < chaos * 0.2f) continue;
                        v = juce::jlimit (0.05f, 1.0f, v * (1.0f - chaos * 0.25f * psy::chordfx::unit (hh >> 7)));
                    }
                    const double len = std::min (h.len, L - h.start);
                    if (h.voice < 0 && strumStep > 0.0 && chord.size() > 1)
                    {
                        const bool down = strumDir == 1 || (strumDir == 2 && ((k + hitNo) & 1) != 0);
                        for (size_t i = 0; i < chord.size(); ++i)
                        {
                            const double d = strumDelay (chord, i, down, strumStep);
                            out.push_back ({ at + d, std::max (0.05, len - d), chord[i], v });
                        }
                    }
                    else if (h.voice < 0) for (int n : chord) out.push_back ({ at, len, n, v });
                    else if (h.voice < (int) chord.size()) out.push_back ({ at, len, chord[(size_t) h.voice], v });
                    if (gated && pedalNote >= 0 && (h.voice < 0 || h.voice == lowVoice)) out.push_back ({ at, len, pedalNote, juce::jlimit (0.05f, 1.0f, v * 0.9f) });
                }
                if (! gated && pedalNote >= 0) out.push_back ({ b0, L * 0.97, pedalNote, 0.85f * 0.9f });   // Orgelpunkt einmal pro Akkord
                continue;
            }
            if (! arp)
            {
                const double strumStep = 0.0625 * (double) value ("progStrum");   // wie live (runProgression)
                const int strumDir = param ("progStrumDir");
                const bool down = strumDir == 1 || (strumDir == 2 && (idx & 1) != 0);
                for (size_t i = 0; i < chord.size(); ++i)
                {
                    const double d = (strumStep > 0.0 && chord.size() > 1) ? strumDelay (chord, i, down, strumStep) : 0.0;
                    out.push_back ({ b0 + d, L * 0.97 - d, chord[i], 0.85f });
                }
                continue;
            }
            const auto pool = arpPool (chord);
            StepArpEngine eng;
            eng.reset (s);
            double beat = b0;
            int guard = 0;
            while (beat < std::min (b0 + L, totalBeats) - 1e-6 && guard++ < 512 && ! eng.finished())
            {
                const auto ev = eng.next (pool, s, currentKey(), rng, [] (int r) { return rateToBeats (r); });
                if (! ev.tie)
                    for (int n : ev.notes) out.push_back ({ beat, ev.gateBeats * noteLengthFactor(), n, ev.velocity >= 0.0f ? ev.velocity : 0.85f });
                beat += ev.lengthBeats;
            }
        }
        return out;
    }
    const auto key = currentKey();
    const int n = key.size();
    const int degree = (baseOctave() + 2) * n;   // Grundton in der aktuellen Oktave
    std::vector<int> input;
    if (param ("mode") == 1)
    {
        ChordSettings cs;
        cs.type = (ChordType) param ("chordType");
        cs.inversion = param ("chordInv");
        cs.spread = flag ("chordSpread");
        cs.addBass = flag ("chordBass");
        input = buildChord (key, degree, cs);
    }
    else
        input = { key.degreeToNote (degree) };

    const auto s = currentArpSettings();
    const auto pool = arpPool (input);
    StepArpEngine eng;
    eng.reset (s);
    std::mt19937 rng (seed);
    std::vector<NoteEvent> out;
    size_t lastStart = 0;
    double beat = 0.0;
    int guard = 0;
    while (beat < totalBeats - 1e-6 && guard++ < 4096)
    {
        if (eng.finished()) break;
        const auto ev = eng.next (pool, s, key, rng, [] (int r) { return rateToBeats (r); });
        if (ev.tie)
        {
            for (size_t i = lastStart; i < out.size(); ++i) out[i].lengthSteps += ev.lengthBeats;
        }
        else if (! ev.notes.empty())
        {
            lastStart = out.size();
            for (int note : ev.notes)
                out.push_back ({ beat, ev.gateBeats * noteLengthFactor(), note, ev.velocity >= 0.0f ? ev.velocity : 0.85f });
        }
        beat += ev.lengthBeats;
    }
    return out;   // startSteps/lengthSteps hier in Vierteln
}

void FractalKeysProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    buffer.clear();
    outEvents.clear();
    for (const auto m : midi) if (m.getMessage().isNoteOn()) { midiInCount.fetch_add (1, std::memory_order_relaxed); break; }   // nur Anzeige

    // --- Pattern vom GUI übernehmen ---
    // Bit 1 = Standardlänge, Bit 2 = volle Velocity
    const int normNow = (usesStandardBassLength() ? 1 : 0) | (isBass() ? 2 : 0);
    if (audioPatternVersion != patternVersion.load() || audioPatternNorm != normNow)
    {
        const juce::SpinLock::ScopedTryLockType sl (patternLock);
        if (sl.isLocked())
        {
            audioPattern = pattern;
            audioDuo = duoPattern;
            audioCycles = patternCycles;   // Kopie im Audio-Thread nur bei Pattern-Änderung
            if (normNow != 0)
            {
                audioPattern = outputPattern (audioPattern);
                for (auto& c : audioCycles) c = outputPattern (c);
            }
            audioPatternVersion = patternVersion.load();
            audioPatternNorm = normNow;
        }
    }

    // Pattern-Modus gehört zum GENERATOR – in den anderen Modulen spielt immer deren eigene Engine
    const int module = activeModule();
    const int mode = (module != ModGenerator && param ("mode") == 2) ? 0 : param ("mode");
    const int channel = param ("channel");

    wasBypassed = false;
    melBeatValid = false;
    const bool panicNow = panicRequest.exchange (false);
    const bool killAll = flushRequest.exchange (false) || panicNow;
    if (killAll)
    {
        // Host hat neu gestartet bzw. PANIC: alles vergessen, Ausgabe beendet unten jede klingende Note
        resetLiveState();
        allNotesOff (0, lastChannel);
        outEvents.clear();
    }

    const bool genNow = flag ("genMaster");
    if (genNow != lastGenMaster)
    {
        genAllOff (0);                 // Generatoren an/aus: klingende Generator-Noten sauber beenden
        lastGenMaster = genNow;
    }
    // Generatoren laufen auch ohne Block-Aufruf der Sequenzer weiter aus: Note-Offs nicht vergessen
    if ((! genNow || ! generatorsActive()) && ! genOffs.empty()) emitGenOffs (0, 1);   // nur schon fällige Note-Offs; der Rest sample-genau im Block
    const bool arpOnNow = arpEngaged();
    if (mode != lastMode || channel != lastChannel || arpOnNow != lastArpOn || module != lastModule)
    {
        // Moduswechsel: alles Klingende sauber beenden, kein Modul läuft im Hintergrund weiter
        allNotesOff (0, lastChannel);
        kzRunning = false;
        lastModule = module;
        arpRunning = false;
        progRunning = false;
        jRunning = false;
        lastArpOn = arpOnNow;
        arpIndex = patIndex = 0;
        arpSeqDirty = true;
        lastMode = mode;
        lastChannel = channel;
    }
    if (! flag ("latch") && ! latched.empty()) { latched.clear(); arpSeqDirty = true; }
    {
        // MELODIE: Eingabemodus gewechselt oder Preset/Projekt geladen -> alle Noten der Engine sauber beenden
        const bool rq = melResetRequest.exchange (false);
        if (module == ModMelody)
        {
            const int mm = param ("meInMode");
            if (rq || mm != melLastMode) { melodyAllOff (0, channel); melLastMode = mm; }
        }
        else melLastMode = -1;
    }

    // --- Tempo / Transport ---
    double bpm = 140.0;
    bool hostPlaying = false;
    double ppq = 0.0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = *b;
            hostPlaying = pos->getIsPlaying();
            if (auto p = pos->getPpqPosition()) ppq = *p;
            // Loop-/Cycle-Bereich der DAW (z. B. Cubase Takt 201–217 = 16 Takte) – für „Frage & Antwort“ und den großen Würfel
            double lb = 0.0;
            if (pos->getIsLooping())
                if (auto lp = pos->getLoopPoints()) lb = lp->ppqEnd - lp->ppqStart;
            hostLoopBeats.store (lb > 0.99 ? lb : 0.0, std::memory_order_relaxed);
        }
    if (! flag ("hostSync")) bpm = value ("freeBpm");   // Einstellungen: eigenes Tempo statt Host
    bpm = juce::jlimit (20.0, 400.0, bpm);
    lastBpm = bpm;
    const double spb = sr * 60.0 / bpm;

    if (wasHostPlaying && ! hostPlaying && held.empty())
    {
        // Transport gestoppt -> Sequenzer-Noten beenden
        for (int n = 0; n < 128; ++n)
            if (seqSounding[(size_t) n]) { outEvents.push_back ({ 0, 0, juce::MidiMessage::noteOff (channel, n) }); seqSounding[(size_t) n] = false; }
        pendingOffs.clear(); pendingOns.clear();
        genAllOff (0);
        playingStep = -1;
    }
    if (wasHostPlaying && ! hostPlaying) retrigLateOff.fill (0);   // 16.12.: nach dem Stopp keine verschluckten Note-Offs mehr offen
    // 16.12.: Transport und Loop-Sprünge mitschreiben; Loop-Sprung = PPQ springt zurück, während die DAW läuft
    if (hostPlaying && ! wasHostPlaying) midiLog.add (sampleClock, ppq, MidiLog::Play, 0, 0, (int) held.size());
    if (! hostPlaying && wasHostPlaying)
    {
        midiLog.add (sampleClock, ppq, MidiLog::Stop, 0, 0, (int) held.size());
        loopJumpSample = loopGraceUntil = -1;
        for (int n = 0; n < 128; ++n)   // beim Stopp: im Loop ignorierte Note-Offs jetzt nachholen, damit nichts hängt
            if (ignoredOff[(size_t) n]) { ignoredOff[(size_t) n] = false; handleNoteOff (n, 0, mode, channel); }
    }
    if (hostPlaying && wasHostPlaying && ppq < lastBlockEndPpq - 1.0e-3)
    {
        loopJumpSample = sampleClock;
        loopGraceUntil = sampleClock + (int64_t) std::max (4096.0, 0.25 * spb);
        midiLog.add (sampleClock, ppq, MidiLog::Jump, (int) std::lround (lastBlockEndPpq * 1000.0), 0, (int) held.size());
        // 17.12.: sauberer Schnitt am Loop-Sprung (Pattern-Modus) – Noten der alten Runde enden genau hier.
        // Sonst überlappt die letzte Note der Runde die erste der neuen; Mono-/Legato-Synths (z. B. Serum) schlagen
        // dann nicht neu an. Neue Noten der Runde kommen danach (Note-Off vor Note-On an derselben Stelle).
        if (mode == 2)
        {
            int cut = 0;
            for (int n = 0; n < 128; ++n)
                if (seqSounding[(size_t) n]) { outEvents.push_back ({ 0, 0, juce::MidiMessage::noteOff (channel, n) }); seqSounding[(size_t) n] = false; ++cut; }
            pendingOffs.clear(); pendingOns.clear();
            if (cut > 0) midiLog.add (sampleClock, ppq, MidiLog::SeamCut, cut, 0, (int) held.size());
        }
    }
    lastBlockEndPpq = hostPlaying ? ppq + (double) numSamples / spb : -1.0e9;
    wasHostPlaying = hostPlaying;

    double blockBeat = hostPlaying ? ppq : freeBeatAtBlockStart;

    // --- Glide-Zeit als Portamento-CC (CC 5) an den Synth, z. B. Serum per MIDI-Learn ---
    {
        // Glide-Regler auf 0, aber Glide-Noten gezeichnet -> trotzdem eine hörbare Glide-Zeit schicken
        float gl = value ("genGlide");
        if (gl < 0.01f && param ("mode") == 2 && patternHasGlide.load()) gl = 0.35f;
        const int cc = juce::roundToInt (gl * 127.0f);
        if (cc != lastGlideCC)
        {
            outEvents.push_back ({ 0, 2, juce::MidiMessage::controllerEvent (channel, 5, cc) });
            lastGlideCC = cc;
        }
    }

    engRt = engToAudio.read();   // Phase A5: Engine-Details lock-frei übernehmen (Phase A: noch ohne Wirkung)
    // --- Eingehendes MIDI einsammeln ---
    thinBlockBeat = blockBeat; thinSpb = std::max (1.0, (double) spb);   // Phase 11
    melBeatValid = true;
    melNowBeat = blockBeat;
    if (melKillPending > 0) { melCapture (blockBeat + (double) (melKillPending - 1) / spb, 0, 0, 2, false); melKillPending = 0; }
    if (module == ModMelody)
    {
        // Anzeige: Akkord jetzt / nächster Akkord (ohne Oberfläche berechnet, reine Lese-Operation)
        int cp = -1, np = -1;
        const auto ctx = melodyContextAt (blockBeat, &cp, &np);
        melUiChord = cp; melUiNext = np; melUiToNext = (float) ctx.beatsToNext;
    }
    runLfos (blockBeat, numSamples, spb, channel);
    runXyz (blockBeat, numSamples, spb, channel);   // 24.12.: XYZ-PAD (drei CCs); aus = kein Event

    auto& in = inEvents;
    in.clear();
    for (const auto meta : midi)
        in.push_back ({ meta.samplePosition, meta.getMessage() });
    // 15.12.: Loop/Cycle in der DAW – an derselben Sample-Position zuerst „alles aus“, dann Note-Offs, dann Note-Ons.
    // Sonst löscht ein Note-Off (oder All-Notes-Off) vom Loop-Ende die gerade neu angeschlagene Taste am Loop-Anfang
    // und Generator/Stimmen bleiben stumm, bis die nächste Note kommt.
    {
        auto rank = [] (const juce::MidiMessage& m) { return (m.isAllNotesOff() || m.isAllSoundOff()) ? 0 : m.isNoteOff() ? 1 : m.isNoteOn() ? 2 : 3; };
        // 17.12.: std::stable_sort holt sich bei jedem Aufruf einen Hilfspuffer vom Heap (Speicheranforderung im Audio-Thread)
        // -> stabiles Einfügesortieren ohne Speicher; pro Block sind es nur wenige Ereignisse
        stableInsertionSort (in, [&] (const auto& a, const auto& b)
                             { return a.sample != b.sample ? a.sample < b.sample : rank (a.msg) < rank (b.msg); });
    }

    int pos = 0;
    auto advance = [&] (int to)
    {
        if (to > pos)
        {
            runSequencer (blockBeat + pos / spb, blockBeat + to / spb, pos, spb, hostPlaying, mode, channel);
            emitPendingOns (pos, to, channel);
            emitPendingOffs (pos, to, channel);
            if (! generatorsActive() && ! genOffs.empty()) emitGenOffs (pos, to);   // Lead-Partner (eigener Kanal) sample-genau beenden
        }
        pos = std::max (pos, to);
    };

    for (auto& e : in)
    {
        const int t = juce::jlimit (0, std::max (0, numSamples - 1), e.sample);
        advance (t);

        dlgNowBeat = blockBeat + (double) t / spb;
        const int64_t evNow = sampleClock + t;
        const double evPpq = blockBeat + (double) t / spb;
        // 16.12.: kurz nach einem Loop-Sprung (Pattern-Modus, DAW läuft) – späte Nachrichten der alten Runde
        const bool loopGrace = hostPlaying && mode == 2 && loopJumpSample >= 0 && evNow < loopGraceUntil;
        if (e.msg.isNoteOn())
        {
            const int nn = e.msg.getNoteNumber();
            keyOnSample[(size_t) nn] = evNow;
            ignoredOff[(size_t) nn] = false;
            handleNoteOn (nn, e.msg.getFloatVelocity(), t, mode, channel);
            midiLog.add (evNow, evPpq, MidiLog::NoteOn, nn, e.msg.getVelocity(), (int) held.size());
            if (restartSeq)
            {
                midiLog.add (evNow, evPpq, MidiLog::Restart, 0, 0, (int) held.size());
                restartSeq = false;
                arpIndex = patIndex = 0;
                arpRunning = false;
                progRunning = false;
                jRunning = false;
                if (! hostPlaying)
                {
                    blockBeat = -(double) t / spb; // freier Takt startet genau jetzt
                    thinBlockBeat = blockBeat;
                }
            }
        }
        else if (e.msg.isNoteOff())
        {
            const int nn = e.msg.getNoteNumber();
            bool isHeld = false;
            for (auto& h : held) isHeld = isHeld || h.inNote == nn;
            // (Home-Bass und Neuanschlag ohne Off haben ihre eigene Verrechnung – dort nichts zusätzlich verschlucken)
            if (loopGrace && isHeld && keyOnSample[(size_t) nn] >= loopJumpSample
                && homeExtraOn[(size_t) nn] == 0 && retrigLateOff[(size_t) nn] == 0)
            {
                // Note-Off der alten Runde kommt nach dem Neuanschlag am Loop-Anfang -> ignorieren (beim Stopp nachgeholt)
                ignoredOff[(size_t) nn] = true;
                midiLog.add (evNow, evPpq, MidiLog::Swallowed, nn, 0, (int) held.size());
            }
            else
            {
                ignoredOff[(size_t) nn] = false;
                handleNoteOff (nn, t, mode, channel);
                midiLog.add (evNow, evPpq, MidiLog::NoteOff, nn, 0, (int) held.size());
            }
        }
        else if (e.msg.isAllNotesOff() || e.msg.isAllSoundOff())
        {
            // 16.12.: Alle-Noten-aus kurz nach dem Loop-Sprung beendet nicht die gerade neu angeschlagene Taste
            std::vector<HeldKey> keep;
            if (loopGrace)
                for (auto& h : held) if (keyOnSample[(size_t) (h.inNote & 127)] >= loopJumpSample) keep.push_back (h);
            held.clear(); latched.clear(); homeExtraOn.fill (0); retrigLateOff.fill (0);
            allNotesOff (t, channel);
            outEvents.push_back ({ t, 2, e.msg });
            if (! keep.empty())
            {
                held = keep;
                arpSeqDirty = true;
                updateDetectedChord();
                midiLog.add (evNow, evPpq, MidiLog::Protected, keep.front().inNote, (int) keep.size(), (int) held.size());
            }
            midiLog.add (evNow, evPpq, MidiLog::AllOff, e.msg.getControllerNumber(), 0, (int) held.size());
        }
        else
        {
            // CC, Pitchbend, Aftertouch usw. auf den Ausgangskanal durchreichen
            auto m = e.msg;
            if (m.isController()) midiLog.add (evNow, evPpq, MidiLog::Cc, m.getControllerNumber(), m.getControllerValue(), (int) held.size());
            if (m.getChannel() > 0) m.setChannel (channel);
            outEvents.push_back ({ t, 2, m });
        }
    }
    advance (numSamples);

    if (activeKeys().empty() && ! (mode == 2 && flag ("patAuto") && hostPlaying))
        playingStep = -1;
    if (activeKeys().empty()) { arpRunning = false; playingArpStep = -1; progRunning = false; playingChord = -1; jRunning = false; jChapter = -1; jMask = 0; hRunning = false; hPlaying = -1; }

    // 16.12.: Mitschreiben, wenn der Pattern-Modus bei laufender DAW und gehaltener Taste 4 Beats lang keine Note schickt
    // (17.12.: auch bei Auto-Play ohne Taste)
    if (hostPlaying && mode == 2 && (! activeKeys().empty() || flag ("patAuto")))
    {
        bool anyOn = false;
        for (auto& oe : outEvents) anyOn = anyOn || oe.msg.isNoteOn();
        if (anyOn)
        {
            if (silentLogged) midiLog.add (sampleClock, blockBeat, MidiLog::Resumed, 0, 0, (int) held.size());
            silentLogged = false;
            lastOutNoteSample = sampleClock;
        }
        else if (! silentLogged && sampleClock - lastOutNoteSample > (int64_t) (4.0 * spb))
        {
            midiLog.add (sampleClock, blockBeat, MidiLog::Silent, playingStep, 0, (int) held.size());
            silentLogged = true;
        }
    }
    else lastOutNoteSample = sampleClock;

    runLibPreview (numSamples, spb, channel, killAll);   // Library-Vorschau (eigener kleiner Spieler)
    freeBeatAtBlockStart = blockBeat + numSamples / spb;
    sampleClock += numSamples;

    // --- Ausgabe ---
    stableInsertionSort (outEvents, [] (const OutEvent& a, const OutEvent& b)
                         { return a.sample != b.sample ? a.sample < b.sample : a.order < b.order; });   // 17.12.: ohne Heap (siehe oben)
    writeOutput (midi, numSamples, killAll, panicNow);

    {   // 26.12.: Live-Memory – alle gesendeten Noten mit fortlaufender Zeit merken (fester Ring, keine Speicheranforderung)
        const double start = memBeat;
        const double safeSpb = std::max (1.0, spb);
        const juce::SpinLock::ScopedTryLockType tl (memLock);
        if (tl.isLocked())
        {
            for (int i = 0; i < memSpillN; ++i)
            {
                const auto& e = memSpill[(size_t) i];
                if (e.vel >= 0.0f) memRing.noteOn (e.start, e.note, e.vel); else memRing.noteOff (e.start, e.note);
            }
            memSpillN = 0;
        }
        for (const auto meta : midi)
        {
            const auto& m = meta.getMessage();
            if (! m.isNoteOnOrOff()) continue;
            const double b = start + (double) meta.samplePosition / safeSpb;
            if (tl.isLocked()) { if (m.isNoteOn()) memRing.noteOn (b, m.getNoteNumber(), m.getFloatVelocity()); else memRing.noteOff (b, m.getNoteNumber()); }
            else if (memSpillN < (int) memSpill.size()) memSpill[(size_t) memSpillN++] = { b, 0.0, m.getNoteNumber(), m.isNoteOn() ? m.getFloatVelocity() : -1.0f };
        }
        memBeat += (double) numSamples / safeSpb;
        const double bb = blockBeat - std::floor (blockBeat / 4.0) * 4.0;   // Abstand zur letzten Taktlinie (4/4)
        memAnchorUi = start - bb;
        memNowUi = memBeat;
    }

    // 17.12.: Ausgabe mitschreiben – pro Takt: gesendete Noten und gerade klingende; Ausgabe-Note länger als 16 Beats = hängt
    if (hostPlaying)
    {
        for (const auto meta : midi)
        {
            const auto& m = meta.getMessage();
            if (! m.isNoteOnOrOff()) continue;
            const int c = juce::jlimit (1, 16, m.getChannel()) - 1, n = m.getNoteNumber();
            if (m.isNoteOn()) { ++logBarOns; outOnSample[(size_t) (c * 128 + n)] = sampleClock - numSamples + meta.samplePosition; outHangLogged[(size_t) (c * 128 + n)] = 0; }
        }
        const int64_t bar = (int64_t) std::floor (blockBeat / 4.0 + 1.0e-9);
        if (bar != logBar)
        {
            int sounding = 0;
            for (int c = 0; c < 16; ++c)
                for (int n = 0; n < 128; ++n)
                    if (outActive[(size_t) c][(size_t) n] > 0)
                    {
                        ++sounding;
                        if (outHangLogged[(size_t) (c * 128 + n)] == 0 && sampleClock - outOnSample[(size_t) (c * 128 + n)] > (int64_t) (16.0 * spb))
                        {
                            outHangLogged[(size_t) (c * 128 + n)] = 1;
                            midiLog.add (sampleClock, blockBeat, MidiLog::OutHang, n, c + 1, (int) held.size());
                        }
                    }
            if (logBar >= 0) midiLog.add (sampleClock, blockBeat, MidiLog::OutBar, logBarOns, sounding, (int) held.size());
            logBar = bar; logBarOns = 0;
        }
    }
    else logBar = -1;

    // JAM: MIDI-Nachbearbeitung (Loop, Glitch, Scatter, Tonsprünge, CC-Zufall) – alles aus = unverändert
    const auto js = jamSettings();
    jam.processMidi (midi, numSamples, blockBeat, spb, sampleClock - numSamples, js, killAll, channel);
    for (int m = 0; m < InstrumentHost::kMacros; ++m)
        if (host.macroTargetOf (m) >= 0) host.setMacroValue (m, value (m == 0 ? "jamM1" : m == 1 ? "jamM2" : m == 2 ? "jamM3" : "jamM4"));

    if (flag ("preview"))
        preview.render (buffer, midi, value ("previewVol"));
    host.render (buffer, midi);   // geladenes Instrument spielt dieselben Noten
    if (host.hasInstrument() || flag ("preview"))
        jam.processAudio (buffer, blockBeat, spb, js);   // Audio-Glitch / Pan-Jitter auf den Klang aus dem Plugin
}

JamSettings FractalKeysProcessor::jamSettings() const
{
    JamSettings s;
    static const double loopLens[] = { 2.0, 4.0, 8.0, 16.0 };
    static const int ccNums[] = { 74, 71, 1, 11, 16, 17, 18, 19 };
    static const double ccRates[] = { 1.0, 0.5, 0.25, 0.125 };
    s.loop = flag ("jamLoop");
    s.loopBeats = loopLens[juce::jlimit (0, 3, param ("jamLoopLen"))];
    s.glitch = value ("jamGlitch"); s.scatter = value ("jamScatter"); s.jump = value ("jamJump");
    s.jumpMode = param ("jamJumpMode");
    s.ccOn = flag ("jamCcOn");
    s.ccNum = ccNums[juce::jlimit (0, 7, param ("jamCcNum"))];
    s.ccRateBeats = ccRates[juce::jlimit (0, 3, param ("jamCcRate"))];
    s.ccAmt = value ("jamCcAmt"); s.ccBase = value ("jamCcBase"); s.ccGlide = value ("jamCcGlide");
    s.audioGlitch = value ("jamAGlitch"); s.pan = value ("jamPan");
    return s;
}

void FractalKeysProcessor::setJamMacroTarget (int m, int paramIndex)
{
    host.setMacroTarget (m, paramIndex);
    apvts.state.setProperty ("jamMT" + juce::String (m), paramIndex, nullptr);
}

void FractalKeysProcessor::resetLiveState()
{
    held.clear(); homeExtraOn.fill (0); retrigLateOff.fill (0);
    latched.clear();
    arpRunning = progRunning = jRunning = hRunning = false;
    arpIndex = 0;
    patIndex = 0;
    arpSeqDirty = true;
    playingStep = -1;
    playingArpStep = -1;
    playingChord = -1;
}

void FractalKeysProcessor::writeOutput (juce::MidiBuffer& midi, int numSamples, bool killAll, bool sendPanicCC)
{
    const int last = std::max (0, numSamples - 1);
    midi.clear();
    // Master Oktave (zentral für alle Module): die Buchhaltung bleibt bei der Quell-Tonhöhe, outPitch merkt sich die beim
    // Note-On wirklich gesendete Tonhöhe -> Note-Off immer passend, auch wenn der Regler dazwischen bewegt wird.
    // Außerhalb 0..127 wird die Note nicht gesendet (keine stille Oktavkorrektur), ihr Note-Off entfällt ebenso.
    const int shift = 12 * param ("octShift");
    const float velScale = value ("masterVel");
    const bool vel100 = fixedVel100();
    const int ccVol = param ("masterVol");
    // Quell-Note n beenden: Note-Off erst, wenn keine andere Quelle dieselbe gesendete Tonhöhe mehr hält
    const auto offFor = [&] (int c, int n, int s, const juce::MidiMessage* orig = nullptr)
    {
        const int o = outPitch[(size_t) c][(size_t) n];
        outPitch[(size_t) c][(size_t) n] = -1;
        if (o < 0) return;   // nie gesendet (außerhalb 0..127)
        auto& oc = outCount[(size_t) c][(size_t) o];
        if (oc > 0) --oc;
        if (oc > 0) return;
        if (orig != nullptr && o == n) midi.addEvent (*orig, s);   // Standard: exakt die bisherige Nachricht
        else midi.addEvent (juce::MidiMessage::noteOff (c + 1, o, orig != nullptr ? (juce::uint8) orig->getVelocity() : (juce::uint8) 0), s);
    };
    // Master MIDI-Lautstärke: CC7 nur bei Änderung, nur auf Kanälen, auf denen FractalKeys spielt
    if (ccVol >= 0)
        for (int c = 0; c < 16; ++c)
            if (ccSent[(size_t) c] != -1 && ccSent[(size_t) c] != ccVol)
            {
                midi.addEvent (juce::MidiMessage::controllerEvent (c + 1, 7, ccVol), 0);
                ccSent[(size_t) c] = (int16_t) ccVol;
            }

    if (killAll)
    {
        for (int c = 0; c < 16; ++c)
            for (int n = 0; n < 128; ++n)
                if (outActive[(size_t) c][(size_t) n] > 0)
                {
                    offFor (c, n, 0);
                    outActive[(size_t) c][(size_t) n] = 0;
                }
        if (sendPanicCC)
            midi.addEvent (juce::MidiMessage::allNotesOff (lastChannel), 0);
    }

    for (auto& e : outEvents)
    {
        const int s = juce::jlimit (0, last, e.sample);   // nie hinter das Blockende (Cubase verwirft das)
        const auto& m = e.msg;
        if (m.isNoteOn())
        {
            const int c = juce::jlimit (1, 16, m.getChannel()) - 1, n = m.getNoteNumber();
            auto& a = outActive[(size_t) c][(size_t) n];
            if (a > 0)   // klingt schon -> sauber neu anschlagen statt doppeltem Note-On
                offFor (c, n, s);
            if (a < 255) ++a;
            const int o = n + shift;
            if (o < 0 || o > 127) { outPitch[(size_t) c][(size_t) n] = -1; continue; }   // nicht darstellbar: nicht senden
            outPitch[(size_t) c][(size_t) n] = (int16_t) o;
            auto& oc = outCount[(size_t) c][(size_t) o];
            if (oc > 0)   // andere Quelle hält diese Tonhöhe schon (nur nach Oktav-Wechsel möglich) -> sauber neu anschlagen
                midi.addEvent (juce::MidiMessage::noteOff (c + 1, o), s);
            if (oc < 255) ++oc;
            if (ccVol >= 0 && ccSent[(size_t) c] != ccVol)
            {
                midi.addEvent (juce::MidiMessage::controllerEvent (c + 1, 7, ccVol), s);
                ccSent[(size_t) c] = (int16_t) ccVol;
            }
            else if (ccVol < 0 && ccSent[(size_t) c] == -1)
                ccSent[(size_t) c] = -2;   // Kanal benutzt: wird MIDI-Vol später eingeschaltet, sofort CC7 senden
            if (shift == 0 && velScale >= 1.0f && ! vel100)
                midi.addEvent (m, s);   // Standardwerte: exakt die bisherige Nachricht
            else
            {
                const int v0 = vel100 ? 100 : (int) m.getVelocity();   // „Velocity fest 100“: alle Noten wie in Cubase gezeichnet
                const int v = velScale >= 1.0f ? v0 : juce::jlimit (1, 127, (int) std::lround ((float) v0 * velScale));
                midi.addEvent (juce::MidiMessage::noteOn (c + 1, o, (juce::uint8) v), s);
            }
        }
        else if (m.isNoteOff())
        {
            const int c = juce::jlimit (1, 16, m.getChannel()) - 1, n = m.getNoteNumber();
            auto& a = outActive[(size_t) c][(size_t) n];
            if (a == 0) continue;           // Note-Off ohne Note-On: weglassen
            if (--a > 0) continue;          // eine andere Quelle hält die Note noch
            offFor (c, n, s, &m);
        }
        else
            midi.addEvent (m, s);
    }

    // Wächter: jede Note, die keine Quelle mehr hält, wird spätestens jetzt beendet
    const int ch = juce::jlimit (1, 16, lastChannel) - 1;
    for (int c = 0; c < 16; ++c)
        for (int n = 0; n < 128; ++n)
        {
            auto& a = outActive[(size_t) c][(size_t) n];
            if (a == 0) continue;
            const int owners = ((c == ch) ? (refCount[(size_t) n] > 0 ? 1 : 0) + (seqSounding[(size_t) n] ? 1 : 0) : 0)
                               + (genSounding[(size_t) c][(size_t) n] ? 1 : 0);
            if (owners == 0)
            {
                offFor (c, n, last);
                a = 0;
            }
            else if (a > owners)
                a = (uint8_t) owners;
        }
    for (const auto m : midi) if (m.getMessage().isNoteOn()) { midiOutCount.fetch_add (1, std::memory_order_relaxed); break; }   // nur Anzeige
    // nur Anzeige (Klaviatur auf der Akkordseite): welche Töne gerade klingen, alle Kanäle
    {
        uint32_t w[4] = { 0, 0, 0, 0 };
        for (int c = 0; c < 16; ++c)
            for (int n = 0; n < 128; ++n)
                if (outActive[(size_t) c][(size_t) n] != 0) w[n >> 5] |= 1u << (n & 31);
        for (int i = 0; i < 4; ++i) uiNotes[(size_t) i].store (w[i], std::memory_order_relaxed);
    }
}

void FractalKeysProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    buffer.clear();
    outEvents.clear();
    const bool first = ! wasBypassed;
    wasBypassed = true;
    if (first)
    {
        resetLiveState();
        allNotesOff (0, lastChannel);
        outEvents.clear();
    }
    // Bypass: Plugin ist stumm, vorher klingende Noten werden beendet
    writeOutput (midi, buffer.getNumSamples(), first, false);
    if (first) jam.panicInto (midi);   // 17.12.: auch verzögerte / versetzte JAM-Noten (Scatter, Tonsprünge) beenden
}

// ============================================================================
//  Zustand
// ============================================================================
void FractalKeysProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("pattern", juce::String (getPattern().serialise()), nullptr);
    state.setProperty ("prog", progressionString(), nullptr);   // Auto-Wechsel ändert die Folge auch ohne Editor
    host.saveTo (state);   // geladenes Instrument + seine Einstellungen
    if (! engDetail.isDefault())   // Phase A5: nur wenn geändert -> unveränderte Projekte/Presets speichern exakt wie bisher
        state.setProperty ("engSettings", juce::String (psy::engine::serialise (engDetail)), nullptr);
    if (voiceInState)
    {
        // VOICE-TO-MELODY: erkannte Melodie immer, Original nur auf Wunsch (FLAC, einmal beim Import berechnet)
        const juce::ScopedLock sl (voiceLock);
        if (! voiceResult.notes.empty() || ! voiceAudio.empty())
        {
            state.setProperty ("vtm", 1, nullptr);
            state.setProperty ("vtmName", voiceName, nullptr);
            state.setProperty ("vtmKeep", voiceKeep, nullptr);
            state.setProperty ("vtmTuning", voiceResult.tuningCents, nullptr);
            state.setProperty ("vtmNotes", voiceNotesToString (voiceResult.notes), nullptr);
            if (voiceKeep && voiceAudioB64.isNotEmpty()) state.setProperty ("vtmAudio", voiceAudioB64, nullptr);
        }
    }
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void FractalKeysProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    melResetRequest = true;   // MELODIE: Preset/Projekt geladen -> klingende Melodie-Noten beenden
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        auto state = juce::ValueTree::fromXml (*xml);
        if (! state.isValid()) return;
        // alte Projekte: "In meine Skala einrasten" an -> Constrain, sonst Strict
        bool hasMode = false, oldSnap = false, hasSync = false;
        for (const auto& child : state)
        {
            if (child.getProperty ("id").toString() == "musterMode") hasMode = true;
            if (child.getProperty ("id").toString() == "lfo1Sync") hasSync = true;
            if (child.getProperty ("id").toString() == "musterSnap") oldSnap = (float) child.getProperty ("value") > 0.5f;
        }
        const auto pat = state.getProperty ("pattern").toString().toStdString();
        state.removeProperty ("pattern", nullptr);
        if (state.hasProperty ("hostDesc"))
        {
            // Instrument im Plugin: nur wenn im Zustand enthalten (Presets ohne Instrument lassen das geladene stehen)
            host.restoreFrom (state.getProperty ("hostDesc").toString(), state.getProperty ("hostState").toString());
            state.removeProperty ("hostDesc", nullptr); state.removeProperty ("hostState", nullptr);
        }
        {   // Phase A5: Engine-Details (fehlt in alten Projekten/Presets -> Standard)
            psy::engine::EngineSettings es;
            if (state.hasProperty ("engSettings")) psy::engine::parse (state.getProperty ("engSettings").toString().toStdString(), es);
            state.removeProperty ("engSettings", nullptr);
            setEngineSettings (es);
        }
        if (state.hasProperty ("vtm"))
        {
            // VOICE-TO-MELODY: Aufnahme und erkannte Melodie wiederherstellen (nur wenn im Zustand enthalten – Presets ändern sie nicht)
            auto notes = voiceNotesFromString (state.getProperty ("vtmNotes").toString());
            auto audio = voiceDecode (state.getProperty ("vtmAudio").toString());
            const auto name = state.getProperty ("vtmName").toString();
            const bool keep = (bool) state.getProperty ("vtmKeep", true);
            const float tuning = (float) state.getProperty ("vtmTuning", 0.0f);
            for (auto* id : { "vtm", "vtmName", "vtmKeep", "vtmTuning", "vtmNotes", "vtmAudio" }) state.removeProperty (id, nullptr);
            {
                const juce::ScopedLock sl (voiceLock);
                voiceKeep = keep;
                voiceResult = {};
                voiceResult.notes = std::move (notes);
                voiceResult.tuningCents = tuning;
                voiceMsg = {};
            }
            if (! audio.empty()) voiceSetAudio (std::move (audio), name, true, true);   // Kurve neu berechnen, gespeicherte Noten behalten
            else { const juce::ScopedLock sl (voiceLock); voiceAudio.clear(); voiceAudioB64 = {}; voiceEnv.clear(); voiceName = name; ++voiceVersion; }
        }
        bool hasModule = false, hasLenKnob = false;
        for (const auto& child : state)
        {
            if (child.getProperty ("id").toString() == "module") hasModule = true;
            if (child.getProperty ("id").toString() == "progLenK") hasLenKnob = true;
        }
        bool hasHome = false, hasProgKeys = false;
        for (const auto& child : state)
        {
            if (child.getProperty ("id").toString() == "bassHome") hasHome = true;
            if (child.getProperty ("id").toString() == "progKeys") hasProgKeys = true;
        }
        apvts.replaceState (state);
        loadXyzRouteFromState();   // 24.12.: Sternen-Bahn des XYZ-Pads
        loadXyzRecFromState();     // 26.12.: Aufnahme des XYZ-Pads
        for (int m = 0; m < InstrumentHost::kMacros; ++m)   // JAM-Makros: welcher Instrument-Parameter
            host.setMacroTarget (m, (int) apvts.state.getProperty ("jamMT" + juce::String (m), -1));
        if (! hasModule)
        {
            // ältere Projekte: aktives Modul aus der zuletzt offenen Seite übernehmen
            const int pg = (int) state.getProperty ("page", 0);
            setParamIndex ("module", pg == 1 ? ModKosmos : pg == 3 ? ModDialog : pg == 4 ? ModVoices : ModGenerator);
        }
        if (! hasMode) setParamIndex ("musterMode", oldSnap ? (int) ScaleMode::Constrain : (int) ScaleMode::Strict);
        // Projekte von vor dem Home-Modus: Taste transponiert weiter wie bisher (kein unbemerkt anderes Verhalten)
        if (! hasHome) setParamValue (apvts, "bassHome", 0.0f);
        // 26.12.: Projekte von vor dem Tasten-Schalter der Akkordseite laden mit dem neuen Standard „Folge spielt“ – das alte
        // Verhalten (Taste verschiebt die Lage, ohne Folge still, Akkorde klingen nach) war der gemeldete Fehler. Wer es braucht,
        // stellt den Parameter „Akkorde: Tasten“ auf „Taste bestimmt die Lage (wie bisher)“.
        (void) hasProgKeys;
        // ältere Projekte: Chord-Length-Knob aus der alten Auswahl „Länge pro Akkord“ übernehmen (gleiche Länge wie vorher)
        if (! hasLenKnob) setParamValue (apvts, "progLenK", psy::chordplus::stepToKnob (psy::chordplus::stepOfOldChoice (param ("chordLen"))));
        if (state.hasProperty ("jSeed")) jSeed = (uint32_t) (int) state.getProperty ("jSeed");
        if (state.hasProperty ("gSeed")) gSeed = (uint32_t) (int) state.getProperty ("gSeed");
        if (state.hasProperty ("hSeed")) hSeed = (uint32_t) (int) state.getProperty ("hSeed");
        if (state.hasProperty ("kzSeed")) kzSeed = (uint32_t) (int) state.getProperty ("kzSeed");
        if (state.hasProperty ("progLenSeed")) progLenSeed = (uint32_t) (int) state.getProperty ("progLenSeed");
        refreshParamMods();
        {
            // eigene Kurven (alte Projekte: 16er-Raster übernehmen)
            const auto toks = juce::StringArray::fromTokens (state.getProperty ("lfoPts").toString(), ",", "");
            for (int a = 0; a < psy::lfo::numLfos; ++a)
            {
                const auto key = "lfoCurve" + juce::String (a + 1);
                if (state.hasProperty (key)) setLfoCurve (a, psy::lfo::Curve::fromString (state.getProperty (key).toString().toStdString()));
                else if (toks.size() >= (a + 1) * psy::lfo::numPoints)
                {
                    float v[psy::lfo::numPoints];
                    for (int b = 0; b < psy::lfo::numPoints; ++b) v[b] = toks[a * psy::lfo::numPoints + b].getFloatValue();
                    setLfoCurve (a, psy::lfo::Curve::fromGrid (v, psy::lfo::numPoints));
                }
                else setLfoCurve (a, psy::lfo::Curve::standard());
            }
            // alte Projekte: LFO-Tempo aus der alten Liste übernehmen
            if (! hasSync)
                for (int a = 0; a < psy::lfo::numLfos; ++a)
                    setParamIndex (("lfo" + std::to_string (a + 1) + "Sync").c_str(),
                                   psy::lfo::syncFromOldRate (param (("lfo" + std::to_string (a + 1) + "Rate").c_str())));
        }
        {
            setProgression (progressionFromString (state.getProperty ("prog").toString()));
        }
        ideasRestore();   // Melodie-Ideen (falls im Projekt gespeichert)
        gsRestore();      // KOSMOS · GEOMETRIE (Linien, Startzelle)
        cRestore();       // AKKORDE · IDEEN
        {   // 26.12.: Tonhöhen-Kurve und Zauberwürfel
            psy::pitchcurve::Curve c;
            if (psy::pitchcurve::fromString (state.getProperty ("pitchCurve").toString().toStdString(), c)) pcCurve = c;
            // 26.12. (2): NOTEN-LFO; Projekte von vorher haben nur die alte Kurve – sie wird exakt übernommen
            psy::notelfo::Shape sh;
            if (psy::notelfo::fromString (state.getProperty ("noteLfo").toString().toStdString(), sh)) pcShape = sh;
            else pcShape = psy::notelfo::fromCurve (pcCurve);
        }
        Pattern p;
        if (Pattern::deserialise (pat, p))
        {
            const juce::ScopedValueSetter<bool> svs (pcBypass, true);   // gespeichertes Pattern exakt übernehmen
            setPattern (p, true);
            patternFromImport = true;   // gespeichertes Pattern nicht durch Regler-Vorschau überschreiben
        }
        {
            cubeMoves = psy::cube::movesFromString (state.getProperty ("cubeMoves").toString().toStdString());
            Pattern cb;
            if (Pattern::deserialise (state.getProperty ("cubeBase").toString().toStdString(), cb)) { cubeBase = cb; cubeHash = patternHashOf (getPattern()); }
            else { cubeBase = {}; cubeMoves.clear(); cubeHash = 0; }
        }
    }
}

juce::AudioProcessorEditor* FractalKeysProcessor::createEditor() { Design::loadSavedSkin(); return new FractalKeysEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new FractalKeysProcessor(); }

// ============================================================================
//  MELODIE – Intelligent Melody Engine, Phase 1 (docs/MELODY-ENGINE.md)
//  Audio-Thread: keine Speicheranforderung, keine Sperren. Ausgabe über directNoteOn/Off (Zählung je Tonhöhe),
//  damit PANIC, Modulwechsel und Host-Reset wie überall greifen.
// ============================================================================
psy::melody::Settings FractalKeysProcessor::melodySettings() const
{
    psy::melody::Settings s;
    s.mode = param ("meInMode");
    s.genOct = param ("meGenOct");
    s.origVel = value ("meOrigVel");
    s.genVel = value ("meGenVel");
    s.seed = (uint32_t) std::max (1, param ("meSeed"));
    return s;
}

// Akkord an einer Song-Position – direkt aus den Atomics der Akkordfolge (unabhängig von der Oberfläche).
// Zeitachse wie „Bass folgt der Akkordfolge“ (progRootAtBeat): Längen von Durchlauf 0.
psy::melody::Context FractalKeysProcessor::melodyContextAt (double beat, int* chordPacked, int* nextPacked)
{
    // Phase A3: gemeinsamer HarmonyContext. Eingaben wie bisher (Akkordfolge, Längen, Tonart); Neubau nur bei geänderter
    // Signatur, ohne Speicheranforderung. Abfrage rechnet identisch zur bisherigen Funktion (Test: harmonycontext_test).
    const int n = juce::jlimit (0, maxProg, progLen.load());
    std::array<int, maxProg> packed {};
    std::array<double, maxProg> lens {};
    int m = 0;
    if (n > 0)
    {
        melProgBuf.clear();   // Kapazität bleibt (im Konstruktor reserviert)
        for (int i = 0; i < n; ++i) { packed[(size_t) i] = progData[(size_t) i].load(); melProgBuf.push_back (psy::Chord::unpack (packed[(size_t) i])); }
        m = psy::chordplus::computeLens (melProgBuf, lenSettings(), 0, lens);
    }
    const auto key = currentKey();
    const int kg = param ("relKickGrid");
    const uint64_t sig = psy::hctx::signatureOf (packed, n, lens, m, key.root, key.scale, kg);
    if (sig != harmonyCtx.signature || harmonyCtx.generation == 0)
    {
        psy::hctx::build (harmonyCtx, packed, n, lens, m, key, kg, sig);
        harmonyForGui.publish (harmonyCtx);
    }
    return harmonyCtx.melodyContextAtBeat (beat, chordPacked, nextPacked);
}

void FractalKeysProcessor::melodyOut (int note, float vel, bool on, bool generated, int sample, int channel, double beat)
{
    if (note < 0 || note > 127) return;
    if (on)
    {
        const bool fresh = refCount[(size_t) note] == 0;   // klingt die Tonhöhe schon, wird sie nicht neu angeschlagen
        directNoteOn (note, vel, sample, channel);
        if (fresh)
            melCapture (beat, note, juce::jlimit (1, 127, juce::roundToInt (juce::jlimit (0.01f, 1.0f, vel * (1.0f + modVel)) * 127.0f)), 0, generated);
    }
    else
    {
        const bool was = refCount[(size_t) note] > 0;
        directNoteOff (note, sample, channel);
        if (was && refCount[(size_t) note] == 0) melCapture (beat, note, 0, 1, generated);
    }
}

void FractalKeysProcessor::motifClose()
{
    if (motN >= psy::motif::kMinNotes)
    {
        const auto sig = psy::motif::fromNotes (motStart.data(), motPitch.data(), motN, currentKey());
        const auto f = motMem.best (sig);
        const bool known = f.id != 0 && f.match.score >= motMem.threshold;
        const int id = motMem.observe (sig);
        int count = 0;
        for (auto& sl : motMem.slots) if (sl.id == id) count = sl.count;
        motUiId = id; motUiCount = count;
        motUiForm = known ? (int) f.match.form : -1;
        motUiScore = known ? f.match.score : 0;
        motUiUsed = motMem.used();
        ++motUiSeq;
    }
    motN = 0;
}

void FractalKeysProcessor::melodyNoteOn (int key, int pitch, float vel, int sample, int channel, bool wasEmpty)
{
    double beat = dlgNowBeat;
    {
        // Melody 2.0 C1: Motiv-Grenze bei einer Pause (>= 1/2 Schlag ohne Taste), neuer Aufnahme oder 16 Tönen – nur Anzeige
        const bool rest = wasEmpty && beat - melLastReleaseBeat >= 0.5;
        const bool jumpBack = beat < melLastEventBeat - 1e-6;
        if (motN > 0 && (rest || jumpBack || motN >= psy::motif::kMaxNotes)) motifClose();
        if (motN < psy::motif::kMaxNotes)
        {
            motStart[(size_t) motN] = (int64_t) std::llround (beat * psy::phrase::kPPQ);
            motPitch[(size_t) motN] = pitch;
            ++motN;
        }
    }
    // neue Aufnahme: nach einem Rücksetzpunkt, nach 2 Takten Pause oder wenn die Song-Position zurückspringt (Loop)
    const bool newTake = melNewTake || melCapCount.load (std::memory_order_relaxed) == 0
                         || (wasEmpty && beat - melLastReleaseBeat >= 8.0) || beat < melLastEventBeat - 1e-6;
    if (newTake)
    {
        melNewTake = false;
        melKillPending = 0;
        melCaptureReset();
        if (! wasHostPlaying)
        {
            restartSeq = true;   // ohne DAW: die Akkordfolge beginnt mit diesem Anschlag beim ersten Akkord
            beat = 0.0;
            melLastReleaseBeat = -1.0e9;
        }
    }
    int cp = -1, np = -1;
    const auto ctx = melodyContextAt (beat, &cp, &np);
    psy::melody::NoteOnResult r;
    if (flag ("meIntel"))
    {
        // PHASE B: intelligente Engine (gleiche Entscheidung wie offline: Song-Position in Ticks, Ganzzahl-Bewertung)
        const auto ms = melodySettings();
        const auto es = effectiveEngineSettingsRt();
        const int64_t tick = (int64_t) std::llround (beat * 960.0);
        const auto frame = psy::mintel::frameFor (ctx, tick, currentKey().root, ctx.scaleMask, ctx.chordRoot);
        psy::mintel::Choice last;
        r = melEngine.noteOnWith (key, pitch, vel, ms, [&] (int p, int forbid, auto busy)
        {
            last = psy::mintel::decide (p, 12 * std::clamp (ms.genOct, -2, 2), forbid, frame, melIntelState, es, busy);
            return last.pitch;
        });
        if (r.gen >= 0 || r.orig >= 0) psy::mintel::advance (melIntelState, pitch, r.gen);
        if (last.pitch >= 0) melUiWhy.store (last.why1 | (last.why2 << 8) | ((last.kept ? 1 : 0) << 16) | (1 << 17), std::memory_order_relaxed);
    }
    else
        r = melEngine.noteOn (key, pitch, vel, ctx, melodySettings());
    if (r.orig >= 0) melodyOut (r.orig, r.origVel, true, false, sample, channel, beat);
    if (r.gen >= 0)  melodyOut (r.gen, r.genVel, true, true, sample, channel, beat);
    melLastEventBeat = beat;
    melUiChord = cp; melUiNext = np; melUiToNext = (float) ctx.beatsToNext;
    const int i = melUiPairCount.load (std::memory_order_relaxed);
    melUiPairs[(size_t) (i % melUiPairsN)].store ((key + 1) | ((r.orig + 1) << 8) | ((r.gen + 1) << 16), std::memory_order_relaxed);
    melUiPairCount.store (i + 1, std::memory_order_release);
}

void FractalKeysProcessor::melodyNoteOff (int key, int sample, int channel)
{
    const auto r = melEngine.noteOff (key);
    const double beat = dlgNowBeat;
    if (r.orig >= 0) melodyOut (r.orig, 0.0f, false, false, sample, channel, beat);
    if (r.gen >= 0)  melodyOut (r.gen, 0.0f, false, true, sample, channel, beat);
    if (held.empty()) melLastReleaseBeat = beat;
    melLastEventBeat = std::max (melLastEventBeat, beat);
}

void FractalKeysProcessor::melodyAllOff (int sample, int channel)
{
    melEngine.releaseAll ([this, sample, channel] (int o, int g)
    {
        if (o >= 0) directNoteOff (o, sample, channel);
        if (g >= 0) directNoteOff (g, sample, channel);
    });
    melIntelState.reset();
    melNewTake = true;
    if (melCapCount.load (std::memory_order_relaxed) > 0)
    {
        if (melBeatValid) melCapture (thinBlockBeat + (double) sample / thinSpb, 0, 0, 2, false);
        else melKillPending = sample + 1;
    }
}

void FractalKeysProcessor::melCapture (double beat, int note, int vel127, int type, bool generated)
{
    const int i = melCapCount.load (std::memory_order_relaxed);
    if (i >= melCapMax) return;   // voll: die Aufnahme endet hier (der Export schließt offene Noten)
    melCapBeat[(size_t) i].store (beat, std::memory_order_relaxed);
    melCapData[(size_t) i].store ((uint32_t) (note & 127) | ((uint32_t) (vel127 & 127) << 7) | ((uint32_t) (type & 3) << 14) | ((generated ? 1u : 0u) << 16),
                                  std::memory_order_relaxed);
    melCapCount.store (i + 1, std::memory_order_release);
}

void FractalKeysProcessor::melCaptureReset()
{
    melCapGen.fetch_add (1, std::memory_order_relaxed);
    std::atomic_thread_fence (std::memory_order_release);
    melCapCount.store (0, std::memory_order_relaxed);
}

std::vector<FractalKeysProcessor::MelodyCapNote> FractalKeysProcessor::melodyCaptureNotes() const
{
    std::vector<std::pair<double, uint32_t>> ev;
    for (int tries = 0; tries < 8; ++tries)
    {
        const uint32_t g1 = melCapGen.load (std::memory_order_acquire);
        const int n = juce::jlimit (0, melCapMax, melCapCount.load (std::memory_order_acquire));
        ev.resize ((size_t) n);
        for (int i = 0; i < n; ++i)
            ev[(size_t) i] = { melCapBeat[(size_t) i].load (std::memory_order_relaxed), melCapData[(size_t) i].load (std::memory_order_relaxed) };
        std::atomic_thread_fence (std::memory_order_acquire);
        if (melCapGen.load (std::memory_order_relaxed) == g1) break;   // während des Lesens nicht zurückgesetzt
        ev.clear();
    }
    std::vector<MelodyCapNote> out;
    struct Open { bool on = false; double start = 0.0; float vel = 0.0f; bool gen = false; };
    std::array<Open, 128> open {};
    auto close = [&] (int p, double at)
    {
        auto& o = open[(size_t) p];
        if (! o.on) return;
        out.push_back ({ o.start, std::max (1.0e-3, at - o.start), p, o.vel, o.gen });
        o.on = false;
    };
    double last = 0.0;
    for (const auto& e : ev)
    {
        const int p = (int) (e.second & 127u), type = (int) ((e.second >> 14) & 3u);
        last = std::max (last, e.first);
        if (type == 0) { close (p, e.first); open[(size_t) p] = { true, e.first, (float) ((e.second >> 7) & 127u) / 127.0f, ((e.second >> 16) & 1u) != 0 }; }
        else if (type == 1) close (p, e.first);
        else for (int q = 0; q < 128; ++q) close (q, e.first);
    }
    // noch gehaltene Tasten: bis jetzt (oder 1 Viertel, falls die Zeit nicht passt)
    const double now = melNowBeat.load();
    const double endAt = (now >= last && now - last < 64.0) ? now : last + 1.0;
    for (int q = 0; q < 128; ++q) close (q, endAt);
    if (out.empty()) return out;
    std::sort (out.begin(), out.end(), [] (const MelodyCapNote& a, const MelodyCapNote& b) { return a.start != b.start ? a.start < b.start : a.note < b.note; });
    const double barStart = std::floor (out.front().start / 4.0 + 1e-9) * 4.0;
    for (auto& n : out) n.start -= barStart;
    return out;
}

juce::File FractalKeysProcessor::writeMelodyMidiFile() const
{
    const auto notes = melodyCaptureNotes();
    if (notes.empty()) return {};
    const int ppq = 960;
    const int ch = juce::jlimit (1, 16, param ("channel"));
    double endBeat = 0.0;
    for (auto& n : notes) endBeat = std::max (endBeat, n.start + n.length);
    const double endTick = std::ceil (endBeat / 4.0 - 1e-9) * 4.0 * ppq;
    juce::MidiFile file;
    file.setTicksPerQuarterNote (ppq);
    bool first = true;
    for (int kind = 0; kind < 2; ++kind)
    {
        bool any = false;
        for (auto& n : notes) if (n.generated == (kind == 1)) any = true;
        if (! any) continue;
        juce::MidiMessageSequence seq;
        auto name = juce::MidiMessage::textMetaEvent (3, kind == 0 ? juce::String ("Original") : juce::String ("Melodie"));
        name.setTimeStamp (0.0);
        seq.addEvent (name);
        if (first)
        {
            auto tempo = juce::MidiMessage::tempoMetaEvent (juce::roundToInt (60000000.0 / juce::jlimit (20.0, 400.0, lastBpm.load())));
            tempo.setTimeStamp (0.0);
            seq.addEvent (tempo);
            auto sig = juce::MidiMessage::timeSignatureMetaEvent (4, 4);
            sig.setTimeStamp (0.0);
            seq.addEvent (sig);
            first = false;
        }
        for (auto& n : notes)
        {
            if (n.generated != (kind == 1)) continue;
            const double on = n.start * ppq, off = (n.start + n.length) * ppq;
            const int xn = masterNote (n.note);
            if (xn < 0) continue;
            auto mOn = juce::MidiMessage::noteOn (ch, xn, masterVelocity (juce::jlimit (1.0f / 127.0f, 1.0f, n.vel)));
            mOn.setTimeStamp (on);
            auto mOff = juce::MidiMessage::noteOff (ch, xn);
            mOff.setTimeStamp (std::max (on + 1.0, off));
            seq.addEvent (mOn);
            seq.addEvent (mOff);
        }
        auto end = juce::MidiMessage::endOfTrack();
        end.setTimeStamp (std::max (endTick, (double) ppq));
        seq.addEvent (end);
        seq.sort();
        seq.updateMatchedPairs();
        file.addTrack (seq);
    }
    static const char* modeName[] = { "Original", "Interpretation", "Kombination" };
    auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("FractalKeys");
    dir.createDirectory();
    auto f = dir.getChildFile (juce::File::createLegalFileName (juce::String ("FractalKeys Melodie ") + modeName[juce::jlimit (0, 2, param ("meInMode"))]
                                                                + " " + juce::String (juce::Time::getCurrentTime().toMilliseconds() % 100000) + ".mid"));
    f.deleteFile();
    if (auto out = f.createOutputStream())
        file.writeTo (*out);
    return f;
}

// ============================================================================
//  VOICE-TO-MELODY – A0 (WAV-Import, Aufnahme verwalten, im Projekt speichern) und B (Transkription)
//  Läuft nur im GUI-Thread und in einem eigenen Hintergrund-Thread. Der Audio-Thread und die MIDI-Eingabe
//  sind davon nicht berührt (keine gemeinsamen Daten, keine Sperren im Echtzeitpfad).
// ============================================================================
void FractalKeysProcessor::getPresetState (juce::MemoryBlock& dest)
{
    const juce::ScopedValueSetter<bool> svs (voiceInState, false);
    getStateInformation (dest);
}

FractalKeysProcessor::VoiceView FractalKeysProcessor::getVoiceView() const
{
    const juce::ScopedLock sl (voiceLock);
    VoiceView v;
    v.name = voiceName;
    v.message = voiceMsg;
    v.seconds = (double) voiceAudio.size() / psy::voice::kAnalysisRate;
    v.hasAudio = ! voiceAudio.empty();
    v.keepAudio = voiceKeep;
    v.busy = voiceJobs.load() > 0;
    v.notes = voiceResult.notes;
    v.pitch = voiceResult.pitch;
    v.levelDb = voiceResult.levelDb;
    v.envelope = voiceEnv;
    v.hopSec = voiceResult.hopSec;
    v.firstFrameSec = voiceResult.firstFrameSec;
    v.tuningCents = voiceResult.tuningCents;
    v.storedBytes = (size_t) voiceAudioB64.getNumBytesAsUTF8();
    return v;
}

juce::String FractalKeysProcessor::voiceEncode (const std::vector<float>& audio)
{
    if (audio.empty()) return {};
    juce::MemoryBlock mb;
    {
        juce::FlacAudioFormat flac;
        std::unique_ptr<juce::OutputStream> os = std::make_unique<juce::MemoryOutputStream> (mb, false);
        auto w = flac.createWriterFor (os, juce::AudioFormatWriterOptions{}.withSampleRate (psy::voice::kAnalysisRate).withNumChannels (1).withBitsPerSample (16));
        if (w != nullptr)
        {
            const float* ch[] = { audio.data() };
            w->writeFromFloatArrays (ch, 1, (int) audio.size());
            w.reset();
            return "F" + mb.toBase64Encoding();
        }
    }
    // Ersatz: 16-Bit-PCM (falls FLAC nicht verfügbar)
    mb.setSize (audio.size() * 2);
    auto* p = static_cast<int16_t*> (mb.getData());
    for (size_t i = 0; i < audio.size(); ++i) p[i] = (int16_t) juce::jlimit (-32767, 32767, juce::roundToInt (audio[i] * 32767.0f));
    return "P" + mb.toBase64Encoding();
}

std::vector<float> FractalKeysProcessor::voiceDecode (const juce::String& b64)
{
    std::vector<float> out;
    if (b64.length() < 2) return out;
    juce::MemoryBlock mb;
    if (! mb.fromBase64Encoding (b64.substring (1))) return out;
    if (b64[0] == 'F')
    {
        juce::FlacAudioFormat flac;
        std::unique_ptr<juce::AudioFormatReader> r (flac.createReaderFor (new juce::MemoryInputStream (mb, true), true));
        if (r == nullptr) return out;
        const int n = (int) juce::jmin<juce::int64> (r->lengthInSamples, (juce::int64) (voiceMaxSeconds * psy::voice::kAnalysisRate));
        juce::AudioBuffer<float> buf (1, std::max (1, n));
        r->read (&buf, 0, n, 0, true, false);
        out.assign (buf.getReadPointer (0), buf.getReadPointer (0) + n);
    }
    else if (b64[0] == 'P')
    {
        const auto* p = static_cast<const int16_t*> (mb.getData());
        out.resize (mb.getSize() / 2);
        for (size_t i = 0; i < out.size(); ++i) out[i] = (float) p[i] / 32767.0f;
    }
    return out;
}

juce::String FractalKeysProcessor::voiceNotesToString (const std::vector<psy::voice::Note>& notes)
{
    juce::String s;
    for (auto& n : notes)
        s << juce::String (n.start, 4) << "," << juce::String (n.length, 4) << "," << n.note << "," << juce::String (n.vel, 3) << ","
          << juce::String (n.cents, 1) << "," << juce::String (n.confidence, 3) << ";";
    return s;
}

std::vector<psy::voice::Note> FractalKeysProcessor::voiceNotesFromString (const juce::String& s)
{
    std::vector<psy::voice::Note> out;
    for (auto& item : juce::StringArray::fromTokens (s, ";", ""))
    {
        auto f = juce::StringArray::fromTokens (item, ",", "");
        if (f.size() < 4) continue;
        psy::voice::Note n;
        n.start = f[0].getDoubleValue(); n.length = f[1].getDoubleValue(); n.note = juce::jlimit (0, 127, f[2].getIntValue());
        n.vel = (float) f[3].getDoubleValue();
        if (f.size() > 4) n.cents = (float) f[4].getDoubleValue();
        if (f.size() > 5) n.confidence = (float) f[5].getDoubleValue();
        out.push_back (n);
    }
    return out;
}

// Audio (16 kHz Mono) übernehmen; im Hintergrund: komprimieren (für das Projekt), Übersicht, Analyse
void FractalKeysProcessor::voiceSetAudio (std::vector<float> audio, const juce::String& name, bool analyse, bool keepNotes)
{
    {
        const juce::ScopedLock sl (voiceLock);
        voiceAudio = audio;
        voiceName = name;
        voiceAudioB64 = {};
        voiceEnv.clear();
        if (! keepNotes) voiceResult = {};
        voiceMsg = analyse ? juce::String::fromUTF8 ("Analysiere …") : juce::String();
    }
    ++voiceJobs;
    ++voiceVersion;
    voicePool.addJob ([this, audio = std::move (audio), analyse, keepNotes]
    {
        // Wellenform-Übersicht
        std::vector<float> env (600, 0.0f);
        float peak = 1.0e-6f;
        for (auto v : audio) peak = std::max (peak, std::abs (v));
        if (! audio.empty())
            for (size_t i = 0; i < audio.size(); ++i)
            {
                auto& e = env[std::min (env.size() - 1, i * env.size() / audio.size())];
                e = std::max (e, std::abs (audio[i]) / peak);
            }
        const auto b64 = voiceEncode (audio);
        psy::voice::Result r;
        if (analyse) r = psy::voice::transcribe (audio, psy::voice::kAnalysisRate);
        {
            const juce::ScopedLock sl (voiceLock);
            voiceEnv = std::move (env);
            voiceAudioB64 = b64;
            if (analyse)
            {
                auto keptNotes = voiceResult.notes;
                const float keptTuning = voiceResult.tuningCents;
                voiceResult = std::move (r);
                if (keepNotes) { voiceResult.notes = std::move (keptNotes); voiceResult.tuningCents = keptTuning; }
                voiceMsg = juce::String (voiceResult.notes.size()) + juce::String::fromUTF8 (" Noten erkannt");
            }
        }
        --voiceJobs;
        ++voiceVersion;
    });
}

void FractalKeysProcessor::importVoiceFile (const juce::File& file)
{
    {
        const juce::ScopedLock sl (voiceLock);
        voiceMsg = juce::String::fromUTF8 ("Lade ") + file.getFileName() + juce::String::fromUTF8 (" …");
    }
    ++voiceJobs;
    ++voiceVersion;
    voicePool.addJob ([this, file]
    {
        juce::AudioFormatManager fm;
        fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (file));
        std::vector<float> mono16;
        juce::String msg;
        if (r == nullptr || r->sampleRate <= 0.0 || r->lengthInSamples <= 0)
            msg = juce::String::fromUTF8 ("Datei nicht lesbar (WAV, AIFF oder FLAC verwenden).");
        else
        {
            const auto maxLen = (juce::int64) (voiceMaxSeconds * r->sampleRate);
            const int n = (int) juce::jmin (r->lengthInSamples, maxLen);
            if (r->lengthInSamples > maxLen) msg = juce::String::fromUTF8 ("Nur die ersten ") + juce::String ((int) voiceMaxSeconds) + juce::String::fromUTF8 (" s übernommen. ");
            const int chans = (int) juce::jmax (1u, r->numChannels);
            juce::AudioBuffer<float> buf (chans, n);
            r->read (&buf, 0, n, 0, true, chans > 1);
            std::vector<float> mono ((size_t) n, 0.0f);
            for (int c = 0; c < chans; ++c)
            {
                const float* p = buf.getReadPointer (c);
                for (int i = 0; i < n; ++i) mono[(size_t) i] += p[i] / (float) chans;
            }
            mono16 = psy::voice::resample (mono, r->sampleRate, psy::voice::kAnalysisRate);
        }
        if (! mono16.empty()) voiceSetAudio (std::move (mono16), file.getFileNameWithoutExtension(), true, false);
        {
            const juce::ScopedLock sl (voiceLock);
            if (mono16.empty() || msg.isNotEmpty()) voiceMsg = msg + (mono16.empty() ? juce::String() : voiceMsg);
        }
        --voiceJobs;
        ++voiceVersion;
    });
}

void FractalKeysProcessor::reanalyzeVoice()
{
    std::vector<float> audio;
    juce::String name;
    {
        const juce::ScopedLock sl (voiceLock);
        audio = voiceAudio;
        name = voiceName;
    }
    if (! audio.empty()) voiceSetAudio (std::move (audio), name, true, false);
}

void FractalKeysProcessor::deleteVoiceAudio()
{
    const juce::ScopedLock sl (voiceLock);
    voiceAudio.clear();
    voiceAudioB64 = {};
    voiceEnv.clear();
    voiceResult.pitch.clear();
    voiceResult.levelDb.clear();
    voiceMsg = juce::String::fromUTF8 ("Original gelöscht – die erkannte Melodie bleibt.");
    ++voiceVersion;
}

void FractalKeysProcessor::setVoiceKeepAudio (bool keep)
{
    const juce::ScopedLock sl (voiceLock);
    voiceKeep = keep;
    ++voiceVersion;
}

bool FractalKeysProcessor::waitForVoiceIdle (int timeoutMs) const
{
    const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) timeoutMs;
    while (voiceJobs.load() > 0)
    {
        if (juce::Time::getMillisecondCounter() > end) return false;
        juce::Thread::sleep (5);
    }
    return true;
}

juce::File FractalKeysProcessor::writeVoiceMidiFile() const
{
    std::vector<psy::voice::Note> notes;
    juce::String name;
    {
        const juce::ScopedLock sl (voiceLock);
        notes = voiceResult.notes;
        name = voiceName;
    }
    if (notes.empty()) return {};
    const int ppq = 960;
    const int ch = juce::jlimit (1, 16, param ("channel"));
    const double bpm = juce::jlimit (20.0, 400.0, lastBpm.load());
    const double beatsPerSec = bpm / 60.0;
    juce::MidiMessageSequence seq;
    auto tn = juce::MidiMessage::textMetaEvent (3, "Stimme");
    tn.setTimeStamp (0.0); seq.addEvent (tn);
    auto tempo = juce::MidiMessage::tempoMetaEvent (juce::roundToInt (60000000.0 / bpm));
    tempo.setTimeStamp (0.0); seq.addEvent (tempo);
    auto sig = juce::MidiMessage::timeSignatureMetaEvent (4, 4);
    sig.setTimeStamp (0.0); seq.addEvent (sig);
    double endTick = 0.0;
    for (auto& n : notes)
    {
        const double on = n.start * beatsPerSec * ppq, off = (n.start + n.length) * beatsPerSec * ppq;
        const int xn = masterNote (n.note);
        if (xn < 0) continue;
        auto a = juce::MidiMessage::noteOn (ch, xn, masterVelocity (juce::jlimit (1.0f / 127.0f, 1.0f, n.vel)));
        a.setTimeStamp (on);
        auto b = juce::MidiMessage::noteOff (ch, xn);
        b.setTimeStamp (std::max (on + 1.0, off));
        seq.addEvent (a); seq.addEvent (b);
        endTick = std::max (endTick, off);
    }
    auto end = juce::MidiMessage::endOfTrack();
    end.setTimeStamp (std::ceil (endTick / (4.0 * ppq) - 1e-9) * 4.0 * ppq);
    seq.addEvent (end);
    seq.sort();
    seq.updateMatchedPairs();
    juce::MidiFile file;
    file.setTicksPerQuarterNote (ppq);
    file.addTrack (seq);
    auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("FractalKeys");
    dir.createDirectory();
    auto f = dir.getChildFile (juce::File::createLegalFileName ("FractalKeys Stimme " + name + " " + juce::String (juce::Time::getCurrentTime().toMilliseconds() % 100000) + ".mid"));
    f.deleteFile();
    if (auto out = f.createOutputStream()) file.writeTo (*out);
    return f;
}
