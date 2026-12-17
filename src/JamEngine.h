#pragma once
// ============================================================================
// JAM (12.12., Ideen aus Rhythmizer 5 / R-Konnekt / RK-Cell, eigene Umsetzung):
//  MIDI am Ausgang (gilt für alle Seiten):
//   - LOOP: den gerade gespielten Moment (½ … 4 Takte) festhalten und wiederholen, solange LOOP an ist
//   - MIDI-Glitch: auf dem 16tel-Raster zufällig schnelle Wiederholungen (Ratschen) der klingenden Noten;
//     wenig = sauber im Raster, viel = wilder (Triolen, 64tel)
//   - Scatter: Noten leicht verzögert (bis 40 ms) – menschlicher/lockerer
//   - Tonsprünge: einzelne Noten springen zufällig eine Oktave/Quinte
//   - CC-Zufall: zufällige Controller-Werte (z. B. CC 74 Cutoff) im Raster an den Synth, mit Gleiten
//  Audio (nur Klang aus dem Plugin, also geladenes Instrument / Vorhören):
//   - Audio-Glitch: kurze Stücke des Klangs werden im Raster wiederholt (Stutter), viel = auch halbe/doppelte Tonhöhe
//   - Pan-Jitter: jede 16tel eine neue Stereo-Position
// Alles ist aus (0), bis man es einschaltet – dann ist die Ausgabe exakt wie vorher.
// ============================================================================
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <cstdint>
#include <vector>

struct JamSettings
{
    bool loop = false;
    double loopBeats = 4.0;
    float glitch = 0.0f, scatter = 0.0f, jump = 0.0f;
    int jumpMode = 0;           // 0 Oktave, 1 Oktave + Quinte, 2 Quinte
    bool ccOn = false;
    int ccNum = 74;
    double ccRateBeats = 0.25;
    float ccAmt = 0.5f, ccBase = 0.5f, ccGlide = 0.3f;
    float audioGlitch = 0.0f, pan = 0.0f;
    bool midiNeutral() const { return ! loop && glitch <= 0.0f && scatter <= 0.0f && jump <= 0.0f && ! ccOn; }
};

class JamEngine
{
public:
    JamEngine()
    {
        pending.reserve (1024); work.reserve (2048); glitchAt.reserve (64); history.resize (kHist); loopNotes.reserve (512);
        for (auto& c : jMap) c.fill (-1);
        for (auto& c : dMap) c.fill (0);
        for (auto& c : cnt) c.fill (0);
        for (auto& c : open) c.fill (-1);
    }

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        ring.setSize (2, kRing, false, true, false);
        ring.clear();
        wpos = 0;
    }

    bool isLooping() const { return looping; }
    int loopNoteCount() const { return (int) loopNotes.size(); }

    // ------------------------------------------------------------------ MIDI
    // midi = fertige Ausgabe dieses Blocks (Note-On/Off ausgeglichen). blockBeat = Beat am Blockanfang.
    void processMidi (juce::MidiBuffer& midi, int numSamples, double blockBeat, double spb, int64_t clock,
                      const JamSettings& s, bool killAll, int channel)
    {
        const double blockEndBeat = blockBeat + numSamples / spb;
        record (midi, blockBeat, spb);   // Verlauf für LOOP (immer, verändert nichts)
        if (s.midiNeutral() && ! looping && pending.empty() && ! loopFlush)
        {
            // JAM aus: exakt die bisherige Ausgabe – nur mitzählen, was klingt (damit späteres Einschalten nichts hängen lässt)
            if (killAll) for (auto& row : cnt) row.fill (0);
            for (const auto meta : midi)
            {
                const auto& m = meta.getMessage();
                if (! m.isNoteOnOrOff()) continue;
                auto& k = cnt[(size_t) (juce::jlimit (1, 16, m.getChannel()) - 1)][(size_t) m.getNoteNumber()];
                if (m.isNoteOn()) { if (k < 255) ++k; }
                else if (k > 0) --k;
            }
            lastBeat = blockEndBeat;
            return;
        }
        work.clear();
        auto push = [this, numSamples, clock] (int64_t when, int type, const juce::MidiMessage& m)
        {
            const uint32_t q = nextSeq++;
            if (when < clock + numSamples) work.push_back ({ (int) std::max<int64_t> (0, when - clock), type, m, q });
            else if (pending.size() < 4000) pending.push_back ({ when, type, m, q });
        };
        // fällige Ereignisse aus früheren Blöcken
        for (size_t i = 0; i < pending.size();)
        {
            if (pending[i].when < clock + numSamples) { work.push_back ({ (int) std::max<int64_t> (0, pending[i].when - clock), pending[i].type, pending[i].msg, pending[i].seq }); pending[i] = pending.back(); pending.pop_back(); }
            else ++i;
        }
        if (killAll)
        {
            pending.clear(); work.clear();
            stopLoop (false);
        }

        // LOOP ein/aus
        if (s.loop && ! looping && ! killAll) startLoop (blockBeat, s.loopBeats, channel);
        if (! s.loop && looping) stopLoop (true);

        // Live-Ausgabe übernehmen (während LOOP stumm)
        for (const auto meta : midi)
        {
            const auto& m = meta.getMessage();
            const int64_t t = clock + meta.samplePosition;
            if (m.isNoteOn())
            {
                if (looping) continue;
                const int c = juce::jlimit (1, 16, m.getChannel()) - 1, n = m.getNoteNumber();
                int o = n;
                if (s.jump > 0.0f && rnd() < s.jump * 0.5f)
                {
                    static const int octOnly[] = { 12, -12 }, octFifth[] = { 12, -12, 7, 19 }, fifth[] = { 7, -5 };
                    const int d = s.jumpMode == 1 ? octFifth[rndi (4)] : s.jumpMode == 2 ? fifth[rndi (2)] : octOnly[rndi (2)];
                    if (n + d >= 0 && n + d <= 127) o = n + d;
                }
                const int delay = s.scatter > 0.0f ? (int) (rnd() * s.scatter * 0.040 * sr) : 0;
                jMap[(size_t) c][(size_t) n] = (int16_t) o;
                dMap[(size_t) c][(size_t) n] = delay;
                push (t + delay, kOn, juce::MidiMessage::noteOn (c + 1, o, (juce::uint8) m.getVelocity()));
            }
            else if (m.isNoteOff())
            {
                if (looping) continue;
                const int c = juce::jlimit (1, 16, m.getChannel()) - 1, n = m.getNoteNumber();
                const int o = jMap[(size_t) c][(size_t) n] >= 0 ? jMap[(size_t) c][(size_t) n] : n;
                const int delay = dMap[(size_t) c][(size_t) n];
                jMap[(size_t) c][(size_t) n] = -1;
                push (t + delay, kOff, juce::MidiMessage::noteOff (c + 1, o));
            }
            else work.push_back ({ meta.samplePosition, kOther, m, nextSeq++ });
        }

        // LOOP abspielen
        if (looping && loopLen > 0.0)
        {
            for (const auto& ln : loopNotes)
            {
                // alle Wiederholungen dieses Tons, die in diesen Block fallen
                double k0 = std::ceil ((blockBeat - loopStart - ln.start) / loopLen - 1e-9);
                for (double k = std::max (0.0, k0);; k += 1.0)
                {
                    const double b = loopStart + ln.start + k * loopLen;
                    if (b >= blockEndBeat - 1e-9) break;
                    if (b < blockBeat - 1e-9) continue;
                    const int64_t on = clock + (int64_t) ((b - blockBeat) * spb);
                    push (on, kOn, juce::MidiMessage::noteOn (ln.ch + 1, ln.note, ln.vel));
                    push (on + std::max<int64_t> (16, (int64_t) (ln.len * spb)), kOff, juce::MidiMessage::noteOff (ln.ch + 1, ln.note));
                }
            }
        }

        // MIDI-Glitch: am 16tel-Raster
        if (s.glitch > 0.0f)
        {
            for (double g = std::ceil (blockBeat * 4.0 - 1e-9) / 4.0; g < blockEndBeat - 1e-9; g += 0.25)
            {
                if (rnd() >= s.glitch * 0.6f) continue;
                // wenig: 32tel; mehr: auch Triolen und 64tel
                static const int divs[] = { 2, 2, 3, 4, 6 };
                const int div = s.glitch < 0.35f ? 2 : divs[rndi (s.glitch < 0.7f ? 3 : 5)];
                const double step = 0.25 / div;
                const int64_t base = clock + (int64_t) ((g - blockBeat) * spb);
                glitchAt.push_back ({ base, step * spb, div });
            }
            for (auto& ga : glitchAt)
                for (int r = 1; r < ga.div; ++r)
                {
                    const int64_t at = ga.base + (int64_t) (r * ga.stepSamples);
                    for (int c = 0; c < 16; ++c)
                        for (int n = 0; n < 128; ++n)
                            if (cntAtStart (c, n))
                            {
                                push (at - 8, kGlitchOff, juce::MidiMessage::noteOff (c + 1, n));
                                push (at, kGlitchOn, juce::MidiMessage::noteOn (c + 1, n, (juce::uint8) juce::jlimit (1, 127, 90 - r * 8)));
                            }
                }
            glitchAt.clear();
        }

        // CC-Zufall
        if (s.ccOn)
        {
            const double rate = std::max (0.0625, s.ccRateBeats);
            for (double g = std::ceil (blockBeat / rate - 1e-9) * rate; g < blockEndBeat - 1e-9; g += rate)
            {
                const float lo = juce::jlimit (0.0f, 1.0f, s.ccBase - s.ccAmt * 0.5f), hi = juce::jlimit (0.0f, 1.0f, s.ccBase + s.ccAmt * 0.5f);
                ccTarget = lo + rnd() * (hi - lo);
                if (s.ccGlide <= 0.01f) ccCur = ccTarget;
            }
            // gleiten: alle 128 Samples ein Wert (nur bei Änderung)
            for (int i = 0; i < numSamples; i += 128)
            {
                if (s.ccGlide > 0.01f) ccCur += (ccTarget - ccCur) * juce::jlimit (0.02f, 1.0f, (1.0f - s.ccGlide) * 0.35f + 0.02f);
                const int v = juce::jlimit (0, 127, (int) std::lround (ccCur * 127.0f));
                if (v != ccSentVal || ccSentNum != s.ccNum)
                {
                    work.push_back ({ i, kOther, juce::MidiMessage::controllerEvent (juce::jlimit (1, 16, channel), juce::jlimit (0, 127, s.ccNum), v), nextSeq++ });
                    ccSentVal = v; ccSentNum = s.ccNum;
                }
            }
        }
        else ccSentVal = -1;

        // ausgeben: zeitlich sortiert, Note-Offs vor Note-Ons; Buchhaltung, damit nichts hängen bleibt
        // 17.12.: stabiles Einfügesortieren statt std::stable_sort (das holt sich im Audio-Thread einen Hilfspuffer vom Heap)
        {
            auto less = [] (const Ev& a, const Ev& b) { return a.s != b.s ? a.s < b.s : (int32_t) (a.seq - b.seq) < 0; };   // gleiche Zeit: Reihenfolge des Eintreffens
            for (size_t i = 1; i < work.size(); ++i)
            {
                if (! less (work[i], work[i - 1])) continue;
                Ev x = std::move (work[i]);
                size_t j = i;
                while (j > 0 && less (x, work[j - 1])) { work[j] = std::move (work[j - 1]); --j; }
                work[j] = std::move (x);
            }
        }
        midi.clear();
        const int last = std::max (0, numSamples - 1);
        if (killAll || loopFlush)
        {
            for (int c = 0; c < 16; ++c)
                for (int n = 0; n < 128; ++n)
                    if (cnt[(size_t) c][(size_t) n] > 0) { midi.addEvent (juce::MidiMessage::noteOff (c + 1, n), 0); cnt[(size_t) c][(size_t) n] = 0; }
            loopFlush = false;
        }
        for (auto& e : work)
        {
            const int sPos = juce::jlimit (0, last, e.s);
            const int c = juce::jlimit (1, 16, e.msg.getChannel()) - 1;
            const int n = e.msg.isNoteOnOrOff() ? e.msg.getNoteNumber() : 0;
            auto& k = cnt[(size_t) c][(size_t) n];
            switch (e.type)
            {
                case kOn:
                    if (k > 0) midi.addEvent (juce::MidiMessage::noteOff (c + 1, n), sPos);
                    if (k < 255) ++k;
                    midi.addEvent (e.msg, sPos);
                    break;
                case kOff:
                    if (k == 0) break;
                    if (--k > 0) break;
                    midi.addEvent (e.msg, sPos);
                    break;
                case kGlitchOff: if (k > 0) midi.addEvent (e.msg, sPos); break;
                case kGlitchOn:  if (k > 0) midi.addEvent (e.msg, sPos); break;
                default: midi.addEvent (e.msg, sPos); break;
            }
        }
        lastBeat = blockEndBeat;
    }

    // 17.12.: Bypass / Notfall – alles, was JAM noch offen hat, sofort beenden und Wartendes verwerfen.
    // (Im Bypass läuft processMidi nicht; verzögerte Scatter-Noten kamen sonst nach dem Bypass ohne Note-Off.)
    void panicInto (juce::MidiBuffer& midi)
    {
        for (int c = 0; c < 16; ++c)
            for (int n = 0; n < 128; ++n)
                if (cnt[(size_t) c][(size_t) n] > 0) { midi.addEvent (juce::MidiMessage::noteOff (c + 1, n), 0); cnt[(size_t) c][(size_t) n] = 0; }
        pending.clear(); work.clear();
        stopLoop (false);
        loopFlush = false;
        for (auto& c : jMap) c.fill (-1);
    }

    // ------------------------------------------------------------------ Audio (nach dem Instrument)
    void processAudio (juce::AudioBuffer<float>& buf, double blockBeat, double spb, const JamSettings& s)
    {
        const int n = buf.getNumSamples();
        if (ring.getNumSamples() < kRing || n <= 0) return;
        const int chs = std::min (2, buf.getNumChannels());
        const bool active = s.audioGlitch > 0.0f || s.pan > 0.0f || glitchOn || std::abs (panCur) > 1e-4f;
        // immer mitschreiben (damit beim Einschalten sofort Material da ist)
        for (int i = 0; i < n; ++i)
        {
            for (int c = 0; c < 2; ++c) ring.setSample (c, (wpos + i) & (kRing - 1), buf.getSample (std::min (c, chs - 1), i));
        }
        if (! active) { wpos = (wpos + n) & (kRing - 1); return; }
        const double sixteenth = spb * 0.25;
        for (int i = 0; i < n; ++i)
        {
            const double beat = blockBeat + i / spb;
            const double g = std::floor (beat * 4.0 + 1e-9);
            if (g != lastGrid)
            {
                lastGrid = g;
                // neue 16tel: Glitch? Pan?
                glitchOn = s.audioGlitch > 0.0f && rnd() < s.audioGlitch * 0.55f;
                if (glitchOn)
                {
                    static const int divs[] = { 2, 4, 4, 8, 16 };
                    const int div = divs[rndi (s.audioGlitch < 0.4f ? 2 : s.audioGlitch < 0.75f ? 4 : 5)];
                    sliceLen = std::max (64.0, sixteenth / div);
                    sliceStart = (double) ((wpos + i) & (kRing - 1)) - sliceLen;
                    if (sliceStart < 0) sliceStart += kRing;
                    rate = 1.0;
                    if (s.audioGlitch > 0.6f) { const float r = rnd(); rate = r < 0.15f ? 0.5 : r < 0.3f ? 2.0 : 1.0; }   // Tonhöhen-Sprung
                    gPhase = 0.0; gPos = 0;
                    gLen = (int) sixteenth;
                }
                if (s.pan > 0.0f) panTarget = (rnd() * 2.0f - 1.0f) * s.pan;
                else panTarget = 0.0f;
            }
            float l = buf.getSample (0, i), r = chs > 1 ? buf.getSample (1, i) : l;
            if (glitchOn)
            {
                const double ph = std::fmod (gPhase, sliceLen);
                const float w = (float) std::min ({ 1.0, ph / 48.0, (sliceLen - ph) / 48.0 });     // kein Klicken an den Schnitten
                const float edge = (float) std::min ({ 1.0, gPos / 64.0, (gLen - gPos) / 64.0 });   // weich ein/aus
                const int idx = ((int) (sliceStart + ph)) & (kRing - 1);
                const float gl = ring.getSample (0, idx) * w, gr = ring.getSample (1, idx) * w;
                l = l * (1.0f - edge) + gl * edge;
                r = r * (1.0f - edge) + gr * edge;
                gPhase += rate; ++gPos;
                if (gPos >= gLen) glitchOn = false;
            }
            panCur += (panTarget - panCur) * 0.0015f;
            if (std::abs (panCur) > 1e-4f && chs > 1)
            {
                // Balance mit konstanter Leistung (Mitte = unverändert)
                const float a = (panCur + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
                l *= std::cos (a) * 1.41421356f;
                r *= std::sin (a) * 1.41421356f;
            }
            buf.setSample (0, i, l);
            if (chs > 1) buf.setSample (1, i, r);
        }
        wpos = (wpos + n) & (kRing - 1);
    }

private:
    enum { kOn = 0, kOff, kGlitchOff, kGlitchOn, kOther };
    // 17.12.: seq = Reihenfolge des Eintreffens. Bei gleicher Zeit wird danach sortiert (vorher: Note-Off immer vor Note-On).
    // Sonst landete das Note-Off einer sehr kurzen Note vor ihrem eigenen Note-On, wurde verworfen und die Note blieb hängen.
    struct Ev { int s; int type; juce::MidiMessage msg; uint32_t seq = 0; };
    struct PEv { int64_t when; int type; juce::MidiMessage msg; uint32_t seq = 0; };
    uint32_t nextSeq = 0;
    struct HNote { double on = -1.0, off = -1.0; uint8_t note = 0, vel = 0, ch = 0; };
    struct LNote { double start, len; uint8_t note, vel, ch; };
    struct GlitchAt { int64_t base; double stepSamples; int div; };
    static constexpr int kHist = 1024;
    static constexpr int kRing = 1 << 17;

    bool cntAtStart (int c, int n) const { return cnt[(size_t) c][(size_t) n] > 0; }
    float rnd() { seed = seed * 1664525u + 1013904223u; return (float) (seed >> 8) / 16777216.0f; }
    int rndi (int n) { return std::min (n - 1, (int) (rnd() * (float) n)); }

    // was zuletzt gespielt wurde (Beat-Zeiten), für LOOP
    void record (const juce::MidiBuffer& midi, double blockBeat, double spb)
    {
        for (const auto meta : midi)
        {
            const auto& m = meta.getMessage();
            if (! m.isNoteOnOrOff()) continue;
            const int c = juce::jlimit (1, 16, m.getChannel()) - 1, n = m.getNoteNumber();
            const double b = blockBeat + meta.samplePosition / spb;
            if (m.isNoteOn())
            {
                auto& h = history[(size_t) hpos];
                h.on = b; h.off = -1.0; h.note = (uint8_t) n; h.vel = (uint8_t) m.getVelocity(); h.ch = (uint8_t) c;
                open[(size_t) c][(size_t) n] = hpos;
                hpos = (hpos + 1) % kHist;
            }
            else
            {
                const int k = open[(size_t) c][(size_t) n];
                if (k >= 0 && history[(size_t) k].note == n && history[(size_t) k].off < 0.0) history[(size_t) k].off = b;
                open[(size_t) c][(size_t) n] = -1;
            }
        }
    }
    void startLoop (double nowBeat, double lenBeats, int)
    {
        loopNotes.clear();
        const double from = nowBeat - lenBeats;
        for (const auto& h : history)
        {
            if (h.on < from - 1e-9 || h.on >= nowBeat - 1e-9) continue;
            const double st = h.on - from;
            double len = (h.off > h.on ? h.off : nowBeat) - h.on;
            len = std::min (len, lenBeats - st - 0.01);
            if (len < 0.02) len = 0.02;
            if (loopNotes.size() < 500) loopNotes.push_back ({ st, len, h.note, h.vel, h.ch });
        }
        looping = true;
        loopStart = nowBeat;
        loopLen = lenBeats;
        loopFlush = true;          // alles Klingende beenden, dann nur noch die Schleife
        pending.clear();
        for (auto& c : jMap) c.fill (-1);
    }
    void stopLoop (bool flush)
    {
        if (! looping) return;
        looping = false;
        loopNotes.clear();
        pending.clear();
        if (flush) loopFlush = true;
        for (auto& c : jMap) c.fill (-1);
    }

    double sr = 48000.0;
    uint32_t seed = 0x51ed270bu;
    std::vector<PEv> pending;
    std::vector<Ev> work;
    std::vector<GlitchAt> glitchAt;
    std::array<std::array<int16_t, 128>, 16> jMap {};
    std::array<std::array<int, 128>, 16> dMap {};
    std::array<std::array<uint8_t, 128>, 16> cnt {};
    std::array<std::array<int, 128>, 16> open {};
    std::vector<HNote> history;
    int hpos = 0;
    std::vector<LNote> loopNotes;
    bool looping = false, loopFlush = false;
    double loopStart = 0.0, loopLen = 0.0, lastBeat = 0.0;
    float ccCur = 0.5f, ccTarget = 0.5f;
    int ccSentVal = -1, ccSentNum = -1;
    // Audio
    juce::AudioBuffer<float> ring;
    int wpos = 0;
    double lastGrid = -1.0, sliceLen = 512.0, sliceStart = 0.0, rate = 1.0, gPhase = 0.0;
    int gPos = 0, gLen = 0;
    bool glitchOn = false;
    float panCur = 0.0f, panTarget = 0.0f;
};
