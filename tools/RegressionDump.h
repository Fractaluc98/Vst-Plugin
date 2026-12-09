// Regressions-Fingerabdruck der Akkord-Engine: gleiche Einstellungen -> gleiche MIDI-Ausgabe (alt vs. neu)
#pragma once
// Regressions-Fingerabdruck (alt gegen neu): Akkord-Engine, Bassline-Presets, KOSMOS, GENERATOR.
// Aufruf: FractalKeysSnapshot --regdump  -> Ausgabe mit der des alten Stands vergleichen (muss identisch sein).
#include <cstdio>
#include <string>

static void rdSetF (FractalKeysProcessor& p, const char* id, float v)
{
    if (auto* prm = p.apvts.getParameter (id)) prm->setValueNotifyingHost (prm->convertTo0to1 (v));
}

static int runRegressionDumpPhase0();
struct RdCfg { std::string name; std::vector<std::pair<const char*, float>> params; bool lens; };

static int runRegressionDump()
{
    std::vector<RdCfg> cfgs;
    for (int r = 0; r <= 8; ++r) cfgs.push_back ({ "rhythm" + std::to_string (r), { { "progRhythm", (float) r } }, false });
    for (int m = 1; m <= 2; ++m) cfgs.push_back ({ "melody" + std::to_string (m), { { "progMelody", (float) m } }, false });
    for (int v = 0; v <= 5; ++v) cfgs.push_back ({ "voicing" + std::to_string (v), { { "progVoicing", (float) v }, { "progRhythm", 1.0f } }, false });
    cfgs.push_back ({ "tension", { { "progTension", 0.7f } }, false });
    cfgs.push_back ({ "chaos", { { "progChaos", 0.5f }, { "progRhythm", 2.0f } }, false });
    cfgs.push_back ({ "evolve", { { "progEvolve", 0.8f } }, false });
    cfgs.push_back ({ "all", { { "progTension", 0.4f }, { "progChaos", 0.3f }, { "progEvolve", 0.5f }, { "progVoicing", 5.0f }, { "progMelody", 2.0f }, { "progRhythm", 4.0f } }, false });
    for (int c = 0; c <= 2; ++c) cfgs.push_back ({ "chordLen" + std::to_string (c), { { "chordLen", (float) c }, { "progRhythm", 1.0f } }, false });
    cfgs.push_back ({ "perChordLens", { { "progRhythm", 3.0f } }, true });
    cfgs.push_back ({ "perChordLensMel", { { "progMelody", 1.0f }, { "progRhythm", 7.0f } }, true });
    for (const auto& c : cfgs)
    {
        FractalKeysProcessor p;
        p.prepareToPlay (48000.0, 512);
        p.setParamIndex ("module", FractalKeysProcessor::ModChords);
        rdSetF (p, "progOn", 1.0f);
        rdSetF (p, "hostSync", 0.0f);
        rdSetF (p, "freeBpm", 140.0f);
        std::vector<psy::Chord> pr { { 6, true }, { 7, false }, { 2, false }, { 1, false } };
        pr[1].ext = 3; pr[3].bass = 6;
        if (c.lens) { pr[0].len = 1; pr[1].len = 3; pr[2].len = 2; pr[3].len = 1; }
        p.setProgression (pr);
        for (auto& kv : c.params) rdSetF (p, kv.first, kv.second);
        uint64_t h = 1469598103934665603ull;
        int ons = 0, offs = 0;
        std::string first;
        int64_t clock = 0;
        for (int b = 0; b < 1200; ++b)
        {
            juce::AudioBuffer<float> buf (2, 512);
            juce::MidiBuffer midi;
            if (b == 0) midi.addEvent (juce::MidiMessage::noteOn (1, 66, (juce::uint8) 100), 0);
            if (b == 1150) midi.addEvent (juce::MidiMessage::noteOff (1, 66), 0);
            p.processBlock (buf, midi);
            for (const auto meta : midi)
            {
                const auto m = meta.getMessage();
                if (! m.isNoteOnOrOff()) continue;
                const int64_t t = clock + meta.samplePosition;
                const uint64_t x = (uint64_t) t * 1315423911ull ^ (uint64_t) (m.getNoteNumber() * 2 + (m.isNoteOn() ? 1 : 0)) * 2654435761ull ^ (uint64_t) m.getVelocity();
                h = (h ^ x) * 1099511628211ull;
                if (m.isNoteOn()) { ++ons; if (ons <= 12) first += std::to_string (m.getNoteNumber()) + "@" + std::to_string (t) + " "; }
                else ++offs;
            }
            clock += 512;
        }
        std::printf ("%-18s ons=%5d offs=%5d hash=%016llx  %s\n", c.name.c_str(), ons, offs, (unsigned long long) h, first.c_str());
    }
    // Bassline-Presets: jedes Preset laden -> identisches Pattern und identische Parameter
    {
        uint64_t h = 1469598103934665603ull;
        const int n = (int) psy::bassPresets().size();
        for (int i = 0; i < n; ++i)
        {
            FractalKeysProcessor p;
            p.prepareToPlay (48000.0, 512);
            const auto msg = p.loadBassPreset (i);
            const auto ser = p.getPattern().serialise() + "|" + msg.toStdString();
            std::string ps;
            for (auto* id : { "cat", "genRoll", "genBassTone", "patRate", "root", "scale" }) ps += std::to_string (p.param (id)) + ",";
            for (char ch : ser + ps) h = (h ^ (uint64_t) (unsigned char) ch) * 1099511628211ull;
        }
        std::printf ("%-18s count=%d hash=%016llx\n", "bassPresets", n, (unsigned long long) h);
    }
    // KOSMOS und GENERATOR: Taste halten -> MIDI-Ausgabe
    for (int mod : { 1, 0 })
        for (int variant = 0; variant < 3; ++variant)
        {
            FractalKeysProcessor p;
            p.prepareToPlay (48000.0, 512);
            rdSetF (p, "hostSync", 0.0f);
            rdSetF (p, "freeBpm", 140.0f);
            rdSetF (p, "bassHome", 0.0f);   // Referenz = bisheriges Verhalten (siehe rdBase)
            rdSetF (p, "genFill", 1.0f); rdSetF (p, "genFillLen", 3.0f);   // alte Fill-Standardwerte (Referenz)
            p.setParamIndex ("module", mod);
            if (mod == 1) { rdSetF (p, "kosmosOn", 1.0f); p.setParamIndex ("arpMuster", variant == 0 ? 1 : variant == 1 ? 2 : 6); }
            else { p.setParamIndex ("mode", 2); p.setParamIndex ("cat", variant); if (variant == 2) p.loadBassPreset (3); }
            uint64_t h = 1469598103934665603ull;
            int ons = 0;
            int64_t clock = 0;
            for (int b = 0; b < 600; ++b)
            {
                juce::AudioBuffer<float> buf (2, 512);
                juce::MidiBuffer midi;
                if (b == 0) midi.addEvent (juce::MidiMessage::noteOn (1, 66, (juce::uint8) 100), 0);
                if (b == 580) midi.addEvent (juce::MidiMessage::noteOff (1, 66), 0);
                p.processBlock (buf, midi);
                for (const auto meta : midi)
                {
                    const auto m = meta.getMessage();
                    if (! m.isNoteOnOrOff()) continue;
                    if (m.isNoteOn()) ++ons;
                    const uint64_t x = (uint64_t) (clock + meta.samplePosition) * 1315423911ull ^ (uint64_t) (m.getNoteNumber() * 2 + (m.isNoteOn() ? 1 : 0)) * 2654435761ull;
                    h = (h ^ x) * 1099511628211ull;
                }
                clock += 512;
            }
            std::printf ("%-18s ons=%5d hash=%016llx\n", (std::string (mod == 1 ? "kosmos" : "generator") + std::to_string (variant)).c_str(), ons, (unsigned long long) h);
        }
    return runRegressionDumpPhase0();
}

// ---------------------------------------------------------------------------------------------
// Phase 0 (Masterplan V1.1): erweiterte Vergleichsbasis. Wird NUR angehängt, die Zeilen oben bleiben unverändert.
// Neu: alle KOSMOS-Muster (Stern, Torus, Helix-Modi, Coltrane, Messiaen, Stern-Reise, Kosmos-Reise, 13 Geometrie-Formen),
// Generator-Zentrale (13 Slots x 4 Durchläufe), ARP (Richtungen + Step-Sequenzen), Bass-Presets als MIDI-Ausgabe
// (Töne/Zeiten und Velocity getrennt, damit eine gewollte Velocity-Änderung die Töne nicht verdeckt).
static uint64_t rdMix (uint64_t h, uint64_t x) { return (h ^ x) * 1099511628211ull; }

struct RdRun { int ons = 0; uint64_t hNotes = 1469598103934665603ull, hVel = 1469598103934665603ull; };

static RdRun rdRunBlocks (FractalKeysProcessor& p, int blocks, std::vector<int> keys = { 66 })
{
    RdRun r;
    int64_t clock = 0;
    for (int b = 0; b < blocks; ++b)
    {
        juce::AudioBuffer<float> buf (2, 512);
        juce::MidiBuffer midi;
        if (b == 0) for (int k : keys) midi.addEvent (juce::MidiMessage::noteOn (1, k, (juce::uint8) 100), 0);
        if (b == blocks - 20) for (int k : keys) midi.addEvent (juce::MidiMessage::noteOff (1, k), 0);
        p.processBlock (buf, midi);
        for (const auto meta : midi)
        {
            const auto m = meta.getMessage();
            if (! m.isNoteOnOrOff()) continue;
            if (m.isNoteOn()) ++r.ons;
            r.hNotes = rdMix (r.hNotes, (uint64_t) (clock + meta.samplePosition) * 1315423911ull ^ (uint64_t) (m.getNoteNumber() * 2 + (m.isNoteOn() ? 1 : 0)) * 2654435761ull);
            if (m.isNoteOn()) r.hVel = rdMix (r.hVel, (uint64_t) m.getVelocity() * 40503ull + (uint64_t) (clock + meta.samplePosition));
        }
        clock += 512;
    }
    return r;
}

static void rdPrintRun (const std::string& name, const RdRun& r)
{
    std::printf ("%-18s ons=%5d hash=%016llx vel=%016llx\n", name.c_str(), r.ons, (unsigned long long) r.hNotes, (unsigned long long) r.hVel);
}

static void rdBase (FractalKeysProcessor& p)
{
    p.prepareToPlay (48000.0, 512);
    rdSetF (p, "hostSync", 0.0f);
    rdSetF (p, "freeBpm", 140.0f);
    rdSetF (p, "bassHome", 0.0f);   // Referenz = bisheriges Verhalten „Taste transponiert“ (Home-Modus hat eigene MIDI-Tests)
    rdSetF (p, "genFill", 1.0f);    // 9.12.: neue Standardwerte (Fill „Melodisch“, 2 Beats) – Referenz fährt weiter die alten (Zufall, 3 Beats)
    rdSetF (p, "genFillLen", 3.0f);
}

static int runRegressionDumpPhase0()
{
    // KOSMOS: jedes Muster; Helix je Modus; Geometrie je Form; Reise mit 1 Takt pro Kapitel (alle Kapitel in ~14 s)
    const char* musterName[] = { "klassisch", "stern", "torus", "helix", "coltrane", "messiaen", "reise", "kosmosreise", "geometrie" };
    for (int m = 0; m <= 8; ++m)
    {
        if (m == 3)
        {
            const int hm = (int) psy::helix::modeNames().size();
            for (int mode = 0; mode < hm; ++mode)
            {
                FractalKeysProcessor p; rdBase (p);
                p.setParamIndex ("module", 1); rdSetF (p, "kosmosOn", 1.0f);
                p.setParamIndex ("arpMuster", 3); p.setParamIndex ("helixMode", mode);
                rdPrintRun ("helix.mode" + std::to_string (mode), rdRunBlocks (p, 900));
            }
            continue;
        }
        if (m == 8)
        {
            for (int f = 0; f < (int) psy::geo::NumForms; ++f)
            {
                FractalKeysProcessor p; rdBase (p);
                p.setParamIndex ("module", 1); rdSetF (p, "kosmosOn", 1.0f);
                p.setParamIndex ("arpMuster", 8); p.setParamIndex ("geoForm", f);
                rdPrintRun ("geo.form" + std::to_string (f), rdRunBlocks (p, 900));
            }
            continue;
        }
        FractalKeysProcessor p; rdBase (p);
        p.setParamIndex ("module", 1); rdSetF (p, "kosmosOn", 1.0f);
        p.setParamIndex ("arpMuster", m);
        if (m == 6 || m == 7) p.setParamIndex ("journeyBars", 1);
        rdPrintRun (std::string ("kosmos.") + musterName[m], rdRunBlocks (p, (m == 6 || m == 7) ? 2600 : 900));
    }
    // Stern-Reise: zusätzlich Chaos + Entwickeln (anderer Pfad im Generator der Reise)
    {
        FractalKeysProcessor p; rdBase (p);
        p.setParamIndex ("module", 1); rdSetF (p, "kosmosOn", 1.0f);
        p.setParamIndex ("arpMuster", 6); p.setParamIndex ("journeyBars", 1);
        rdSetF (p, "journeyChaos", 0.4f); rdSetF (p, "journeyEvolve", 1.0f);
        rdPrintRun ("reise.chaos", rdRunBlocks (p, 2600));
    }
    // Generator-Zentrale: 13 Slots x Durchläufe 0..3, reine Render-Funktion mit festem Seed
    {
        FractalKeysProcessor p; rdBase (p);
        p.gSeed.store (12345u);
        for (int k = 0; k < FractalKeysProcessor::kNumGen; ++k) p.genStart (k);   // alle 13 Karten laufen lassen, sonst bleibt das Rendern leer
        for (int pass = 0; pass < 4; ++pass)
        {
            const auto all = p.renderGenerators (60, pass, true);
            for (size_t k = 0; k < all.size(); ++k)
            {
                uint64_t h = 1469598103934665603ull; int n = 0;
                for (const auto& e : all[k])
                {
                    h = rdMix (h, (uint64_t) std::llround (e.start * 1000.0) * 2654435761ull + (uint64_t) std::llround (e.length * 1000.0));
                    h = rdMix (h, (uint64_t) std::llround (e.vel * 1000.0));
                    for (int nt : e.notes) { h = rdMix (h, (uint64_t) (nt + 1000)); ++n; }
                }
                std::printf ("%-18s events=%4d notes=%5d hash=%016llx\n", ("zentrale.s" + std::to_string (k) + ".p" + std::to_string (pass)).c_str(), (int) all[k].size(), n, (unsigned long long) h);
            }
        }
    }
    // ARP: Richtungen live mit gehaltenem Dreiklang (Zufall und Wahrscheinlichkeit nutzen die Systemzeit als Seed -> nicht vergleichbar, ausgelassen)
    for (int m = 0; m < (int) psy::arpModeNames().size(); ++m)
    {
        if (m == 4 || m == 15) continue;
        FractalKeysProcessor p; rdBase (p);
        rdSetF (p, "arpOn", 1.0f); p.setParamIndex ("arpMode", m);
        rdPrintRun ("arp.mode" + std::to_string (m), rdRunBlocks (p, 700, { 60, 64, 67 }));
    }
    for (int variant = 0; variant < 4; ++variant)
    {
        FractalKeysProcessor p; rdBase (p);
        rdSetF (p, "arpOn", 1.0f);
        if (variant > 0)
        {
            uint32_t s = 1234u + (uint32_t) variant * 777u;   // feste, gewürfelte Step-Sequenz
            auto nx = [&s] (int n) { s = s * 1664525u + 1013904223u; return (int) ((s >> 8) % (uint32_t) n); };
            p.setParamIndex ("arpSteps", variant == 1 ? 8 : variant == 2 ? 12 : 16);
            for (int i = 0; i < 16; ++i)
            {
                const juce::String b = "arpS" + juce::String (i);
                p.setParamIndex ((b + "A").toRawUTF8(), i == 0 ? 0 : nx (11));
                p.setParamIndex ((b + "R").toRawUTF8(), nx (4));
                rdSetF (p, (b + "C").toRawUTF8(), 0.5f + 0.5f * (float) nx (2));
                rdSetF (p, (b + "O").toRawUTF8(), (float) (nx (3) - 1));
                rdSetF (p, (b + "E").toRawUTF8(), i == 0 || nx (5) != 0 ? 1.0f : 0.0f);
            }
        }
        rdPrintRun ("arp.steps" + std::to_string (variant), rdRunBlocks (p, 700));
    }
    // Bass-Presets: jedes Preset als MIDI-Ausgabe (Töne/Zeiten und Velocity getrennt)
    {
        uint64_t hn = 1469598103934665603ull, hv = 1469598103934665603ull; int ons = 0;
        const int n = (int) psy::bassPresets().size();
        for (int i = 0; i < n; ++i)
        {
            FractalKeysProcessor p; rdBase (p);
            p.loadBassPreset (i);
            p.setParamIndex ("module", 0); p.setParamIndex ("mode", 2);
            const auto r = rdRunBlocks (p, 400);
            ons += r.ons; hn = rdMix (hn, r.hNotes); hv = rdMix (hv, r.hVel);
        }
        std::printf ("%-18s count=%d ons=%6d hash=%016llx vel=%016llx\n", "bassMidi", n, ons, (unsigned long long) hn, (unsigned long long) hv);
    }
    return 0;
}
