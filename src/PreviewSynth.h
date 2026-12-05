#pragma once
// Kleiner Vorhör-Synth (Supersaw-artig), damit man auch ohne externen Synth etwas hört.
#include <juce_audio_basics/juce_audio_basics.h>

class PreviewSound : public juce::SynthesiserSound
{
public:
    bool appliesToNote (int) override    { return true; }
    bool appliesToChannel (int) override { return true; }
};

class PreviewVoice : public juce::SynthesiserVoice
{
public:
    bool canPlaySound (juce::SynthesiserSound* s) override { return dynamic_cast<PreviewSound*> (s) != nullptr; }

    void startNote (int midiNote, float velocity, juce::SynthesiserSound*, int) override
    {
        freq = juce::MidiMessage::getMidiNoteInHertz (midiNote);
        level = velocity * 0.18f;
        for (int i = 0; i < 3; ++i) phase[i] = juce::Random::getSystemRandom().nextFloat();
        env.setSampleRate (getSampleRate());
        env.setParameters ({ 0.002f, 0.12f, 0.55f, 0.06f });
        env.noteOn();
        lp = 0.0f;
    }

    void stopNote (float, bool allowTailOff) override
    {
        if (allowTailOff) env.noteOff();
        else { env.reset(); clearCurrentNote(); }
    }

    void pitchWheelMoved (int) override {}
    void controllerMoved (int, int) override {}

    void renderNextBlock (juce::AudioBuffer<float>& out, int start, int num) override
    {
        if (! isVoiceActive()) return;
        const float sr = (float) getSampleRate();
        const float detune[3] = { 1.0f, 1.0071f, 0.9932f };
        const float cutoff = juce::jlimit (0.02f, 0.9f, (float) (freq * 6.0 / sr));

        for (int i = 0; i < num; ++i)
        {
            float s = 0.0f;
            for (int v = 0; v < 3; ++v)
            {
                phase[v] += (float) freq * detune[v] / sr;
                if (phase[v] >= 1.0f) phase[v] -= 1.0f;
                s += 2.0f * phase[v] - 1.0f;
            }
            lp += cutoff * (s - lp); // einfacher Tiefpass
            const float e = env.getNextSample();
            const float smp = lp * e * level;
            for (int ch = 0; ch < out.getNumChannels(); ++ch)
                out.addSample (ch, start + i, smp);

            if (! env.isActive()) { clearCurrentNote(); break; }
        }
    }

private:
    double freq = 440.0;
    float level = 0.0f, lp = 0.0f;
    float phase[3] {};
    juce::ADSR env;
};

class PreviewSynth
{
public:
    PreviewSynth()
    {
        for (int i = 0; i < 12; ++i) synth.addVoice (new PreviewVoice());
        synth.addSound (new PreviewSound());
    }
    void prepare (double sampleRate) { synth.setCurrentPlaybackSampleRate (sampleRate); }
    void render (juce::AudioBuffer<float>& buffer, const juce::MidiBuffer& midi, float gain)
    {
        synth.renderNextBlock (buffer, midi, 0, buffer.getNumSamples());
        buffer.applyGain (gain);
    }
    void allOff() { synth.allNotesOff (0, false); }

private:
    juce::Synthesiser synth;
};
