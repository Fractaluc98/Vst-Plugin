// Test der Tonhöhenerkennung und Transkription (src/core/VoiceTranscribe.h) mit künstlichen Stimm-Signalen
#include "core/VoiceTranscribe.h"
#include <chrono>
#include <functional>
#include <cstdio>
#include <random>
#include <vector>

using namespace psy::voice;

static int failures = 0;
#define CHECK(x) do { if (! (x)) { std::printf ("FEHLER: %s (Zeile %d)\n", #x, __LINE__); ++failures; } } while (0)

static const double SR = kAnalysisRate;
static double midiHz (double m) { return 440.0 * std::pow (2.0, (m - 69.0) / 12.0); }

// stimmähnlicher Klang: Grundton + Obertöne, weiche Hüllkurve, Phase läuft kontinuierlich mit (auch bei Gleiten/Vibrato)
struct Synth
{
    std::vector<float> x;
    double phase = 0.0;
    std::mt19937 rng { 7 };
    std::vector<float> harm { 1.0f, 0.5f, 0.33f, 0.25f, 0.2f, 0.16f };
    void tone (double secs, std::function<double (double)> midiAt, std::function<double (double)> ampAt)
    {
        const int n = (int) (secs * SR);
        for (int i = 0; i < n; ++i)
        {
            const double t = i / SR;
            phase += 2.0 * M_PI * midiHz (midiAt (t)) / SR;
            double v = 0.0;
            for (size_t h = 0; h < harm.size(); ++h) v += harm[h] * std::sin ((double) (h + 1) * phase);
            x.push_back ((float) (0.25 * ampAt (t) * v));
        }
    }
    void note (double secs, double midi, double amp = 1.0)
    {
        tone (secs, [midi] (double) { return midi; }, [secs, amp] (double t) { return amp * std::min ({ 1.0, t / 0.015, (secs - t) / 0.02 }); });
    }
    void silence (double secs, float noise = 0.0005f)
    {
        std::normal_distribution<float> nd (0.0f, noise);
        for (int i = 0; i < (int) (secs * SR); ++i) x.push_back (nd (rng));
    }
    void breath (double secs, float level)
    {
        std::normal_distribution<float> nd (0.0f, level);
        float lp = 0.0f;
        for (int i = 0; i < (int) (secs * SR); ++i)
        {
            const double t = i / SR;
            const float env = (float) std::sin (M_PI * t / secs);
            lp += 0.5f * (nd (rng) - lp);   // leicht gefiltertes Rauschen wie Atem
            x.push_back (env * lp);
        }
    }
};

static void dump (const Result& r)
{
    for (auto& n : r.notes) std::printf ("  note %d  start %.3f  len %.3f  vel %.2f  cents %.0f  conf %.2f\n", n.note, n.start, n.length, n.vel, n.cents, n.confidence);
}

int main()
{
    // 1) Tonfolge C4 D4 E4 F4 G4 mit Pausen
    {
        Synth s; s.silence (0.2);
        const int seq[] = { 60, 62, 64, 65, 67 };
        std::vector<double> onsets;
        for (int m : seq) { onsets.push_back (s.x.size() / SR); s.note (0.4, m); s.silence (0.1); }
        s.silence (0.2);
        const auto r = transcribe (s.x, SR);
        CHECK (r.notes.size() == 5);
        if (r.notes.size() != 5) dump (r);
        for (size_t i = 0; i < std::min<size_t> (5, r.notes.size()); ++i)
        {
            CHECK (r.notes[i].note == seq[i]);
            CHECK (std::abs (r.notes[i].start - onsets[i]) < 0.03);
            CHECK (std::abs (r.notes[i].length - 0.4) < 0.05);
        }
    }
    // 2) Vibrato ±50 Cent, 5,5 Hz, 2 s auf A3 -> eine Note
    {
        Synth s; s.silence (0.2);
        s.tone (2.0, [] (double t) { return 57.0 + 0.5 * std::sin (2.0 * M_PI * 5.5 * t); }, [] (double t) { return std::min ({ 1.0, t / 0.02, (2.0 - t) / 0.02 }); });
        s.silence (0.2);
        const auto r = transcribe (s.x, SR);
        CHECK (r.notes.size() == 1 && r.notes[0].note == 57);
        if (r.notes.size() != 1) dump (r);
    }
    // 3) langer gehaltener Ton (4 s) mit leichtem Lautstärke-Schwanken -> eine Note
    {
        Synth s; s.silence (0.2);
        s.tone (4.0, [] (double) { return 50.0; }, [] (double t) { return (0.8 + 0.2 * std::sin (2.0 * M_PI * 0.7 * t)) * std::min ({ 1.0, t / 0.02, (4.0 - t) / 0.02 }); });
        s.silence (0.2);
        const auto r = transcribe (s.x, SR);
        CHECK (r.notes.size() == 1 && r.notes[0].note == 50 && r.notes[0].length > 3.8);
        if (r.notes.size() != 1) dump (r);
    }
    // 4) Portamento: E4 -> Gleiten 150 ms -> A4 (ohne Pause) -> zwei Noten
    {
        Synth s; s.silence (0.2);
        s.tone (1.15, [] (double t) { return t < 0.5 ? 64.0 : t < 0.65 ? 64.0 + 5.0 * (t - 0.5) / 0.15 : 69.0; },
                [] (double t) { return std::min ({ 1.0, t / 0.02, (1.15 - t) / 0.02 }); });
        s.silence (0.2);
        const auto r = transcribe (s.x, SR);
        CHECK (r.notes.size() == 2);
        if (r.notes.size() == 2) { CHECK (r.notes[0].note == 64 && r.notes[1].note == 69); CHECK (r.notes[1].start > 0.2 + 0.5 && r.notes[1].start < 0.2 + 0.66); }
        else dump (r);
    }
    // 5) gleiche Tonhöhe zweimal mit Silben-Einbruch (-15 dB für 60 ms) -> zwei Noten
    {
        Synth s; s.silence (0.2);
        s.tone (0.86, [] (double) { return 62.0; }, [] (double t) { const double dip = (t > 0.4 && t < 0.46) ? 0.18 : 1.0; return dip * std::min ({ 1.0, t / 0.02, (0.86 - t) / 0.02 }); });
        s.silence (0.2);
        const auto r = transcribe (s.x, SR);
        CHECK (r.notes.size() == 2 && r.notes[0].note == 62 && r.notes[1].note == 62);
        if (r.notes.size() != 2) dump (r);
    }
    // 6) Atemgeräusche zwischen den Tönen -> keine zusätzlichen Noten
    {
        Synth s; s.silence (0.2);
        s.note (0.4, 60); s.breath (0.3, 0.05f); s.note (0.4, 64); s.breath (0.3, 0.05f); s.note (0.4, 67);
        s.silence (0.2);
        const auto r = transcribe (s.x, SR);
        CHECK (r.notes.size() == 3);
        if (r.notes.size() == 3) CHECK (r.notes[0].note == 60 && r.notes[1].note == 64 && r.notes[2].note == 67);
        else dump (r);
    }
    // 7) ganze Aufnahme 30 Cent zu tief -> Stimmung erkannt und ausgeglichen
    {
        Synth s; s.silence (0.2);
        for (int m : { 60, 62, 64, 62, 60 }) { s.note (0.35, m - 0.3); s.silence (0.08); }
        const auto r = transcribe (s.x, SR);
        CHECK (r.notes.size() == 5);
        if (r.notes.size() == 5) { const int want[] = { 60, 62, 64, 62, 60 }; for (int i = 0; i < 5; ++i) CHECK (r.notes[(size_t) i].note == want[i]); }
        CHECK (std::abs (r.tuningCents + 30.0f) < 8.0f);
    }
    // 8) starker 2. Oberton (lauter als der Grundton) -> kein Oktavfehler
    {
        Synth s; s.harm = { 0.6f, 1.0f, 0.3f, 0.2f };
        s.silence (0.2); s.note (0.6, 55); s.silence (0.1); s.note (0.6, 59); s.silence (0.2);
        const auto r = transcribe (s.x, SR);
        CHECK (r.notes.size() == 2);
        if (r.notes.size() == 2) CHECK (r.notes[0].note == 55 && r.notes[1].note == 59);
        else dump (r);
    }
    // 9) tiefes Summen (G2) und hoher Ton (A5)
    {
        Synth s; s.silence (0.2); s.note (0.6, 43); s.silence (0.15); s.note (0.6, 81); s.silence (0.2);
        const auto r = transcribe (s.x, SR);
        CHECK (r.notes.size() == 2);
        if (r.notes.size() == 2) CHECK (r.notes[0].note == 43 && r.notes[1].note == 81);
        else dump (r);
    }
    // 10) Abtastrate 44,1 kHz -> 16 kHz wandeln, dann erkennen
    {
        std::vector<float> x;
        const double sr = 44100.0;
        for (int i = 0; i < (int) (0.3 * sr); ++i) x.push_back (0.0f);
        double ph = 0.0;
        for (int i = 0; i < (int) (0.8 * sr); ++i) { ph += 2.0 * M_PI * 440.0 / sr; x.push_back ((float) (0.3 * (std::sin (ph) + 0.4 * std::sin (2 * ph)))); }
        for (int i = 0; i < (int) (0.3 * sr); ++i) x.push_back (0.0f);
        const auto y = resample (x, sr, SR);
        CHECK (std::abs ((double) y.size() - x.size() * SR / sr) < 2.0);
        const auto r = transcribe (y, SR);
        CHECK (r.notes.size() == 1 && r.notes[0].note == 69);
        if (r.notes.size() == 1) CHECK (std::abs (r.notes[0].start - 0.3) < 0.03);
        else dump (r);
    }
    // 11) nur Stille und Rauschen -> keine Noten
    {
        Synth s; s.silence (1.0, 0.002f); s.breath (0.5, 0.03f); s.silence (1.0, 0.002f);
        const auto r = transcribe (s.x, SR);
        CHECK (r.notes.empty());
        if (! r.notes.empty()) dump (r);
    }
    // 12) leise Aufnahme (-30 dB) -> trotzdem erkannt
    {
        Synth s; s.silence (0.2, 0.00005f); s.note (0.5, 60, 0.03); s.silence (0.1, 0.00005f); s.note (0.5, 67, 0.03); s.silence (0.2, 0.00005f);
        const auto r = transcribe (s.x, SR);
        CHECK (r.notes.size() == 2);
        if (r.notes.size() != 2) dump (r);
    }
    // 13) reproduzierbar + Laufzeit für 30 s
    {
        Synth s; std::mt19937 g (3);
        std::vector<int> truth; std::vector<double> truthStart;
        while (s.x.size() < (size_t) (30.0 * SR))
        {
            const int m = 50 + (int) (g() % 20);
            truth.push_back (m); truthStart.push_back (s.x.size() / SR);
            s.note (0.2 + 0.05 * (g() % 6), m); s.silence (0.05 + 0.03 * (g() % 3));
        }
        const auto t0 = std::chrono::steady_clock::now();
        const auto r1 = transcribe (s.x, SR);
        const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        const auto r2 = transcribe (s.x, SR);
        bool same = r1.notes.size() == r2.notes.size();
        for (size_t i = 0; same && i < r1.notes.size(); ++i) same = r1.notes[i].note == r2.notes[i].note && r1.notes[i].start == r2.notes[i].start;
        CHECK (same);
        CHECK (r1.notes.size() == truth.size());
        int ok = 0;
        for (size_t i = 0; i < std::min (truth.size(), r1.notes.size()); ++i)
            if (r1.notes[i].note == truth[i] && std::abs (r1.notes[i].start - truthStart[i]) < 0.03) ++ok;
        CHECK (ok == (int) truth.size());
        std::printf ("voicetranscribe_test: %d von %zu Noten exakt (Tonhoehe und Anfang +-30 ms)\n", ok, truth.size());
        std::printf ("voicetranscribe_test: 30 s Aufnahme in %.2f s analysiert, %zu Noten\n", secs, r1.notes.size());
        CHECK (secs < 10.0);
    }

    if (failures == 0) std::printf ("voicetranscribe_test: alle Tests bestanden\n");
    return failures == 0 ? 0 : 1;
}
