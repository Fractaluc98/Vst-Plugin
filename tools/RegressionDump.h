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
    return 0;
}
