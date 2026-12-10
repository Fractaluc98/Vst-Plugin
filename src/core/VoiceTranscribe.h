#pragma once
// VOICE-TO-MELODY – Tonhöhenerkennung und Transkription (Phase B). Kein JUCE, keine Sperren, voll testbar.
// Gebaut für monophone Stimme (Summen, Singen). Dieselbe Engine dient später dem Mikrofon (Sidechain):
//  - FrameAnalyzer arbeitet Fenster für Fenster (auch im Strom nutzbar),
//  - track() glättet über alle Fenster (Viterbi); live später mit festem Nachlauf,
//  - segment() macht aus der Tonhöhenkurve musikalische Noten.
// Verfahren: YIN (de Cheveigné & Kawahara 2002) mit Kandidaten pro Fenster und Viterbi-Glättung (pYIN-Prinzip).
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace psy::voice
{
constexpr double kAnalysisRate = 16000.0;   // genügt für Stimme (Grundton < 1,1 kHz), spart Speicher und Rechenzeit

// ---------------- Abtastrate wandeln (offline, Tiefpass gegen Aliasing) ----------------
inline std::vector<float> resample (const std::vector<float>& in, double srIn, double srOut)
{
    if (in.empty() || srIn <= 0.0 || srOut <= 0.0) return {};
    if (std::abs (srIn - srOut) < 1e-6) return in;
    const double ratio = srOut / srIn;
    const double cutoff = std::min (1.0, ratio) * 0.45;           // relativ zur Eingangsrate
    const int half = 24;                                            // Filterlänge je Seite (Eingangsabtastwerte, skaliert)
    const double scale = std::max (1.0, 1.0 / ratio);
    const int taps = (int) std::ceil (half * scale);
    const size_t nOut = (size_t) std::floor ((double) in.size() * ratio);
    std::vector<float> out (nOut);
    const double pi = 3.14159265358979323846;
    for (size_t i = 0; i < nOut; ++i)
    {
        const double pos = (double) i / ratio;
        const int c = (int) std::floor (pos);
        double acc = 0.0, wsum = 0.0;
        for (int k = c - taps + 1; k <= c + taps; ++k)
        {
            if (k < 0 || k >= (int) in.size()) continue;
            const double t = pos - (double) k;
            const double x = 2.0 * cutoff * t;
            const double sinc = std::abs (x) < 1e-9 ? 1.0 : std::sin (pi * x) / (pi * x);
            const double w = 0.5 + 0.5 * std::cos (pi * t / (double) taps);   // Hann-Fenster
            const double h = 2.0 * cutoff * sinc * w;
            acc += h * (double) in[(size_t) k];
            wsum += h;
        }
        out[i] = (float) (wsum != 0.0 ? acc / wsum : 0.0);
    }
    return out;
}

// ---------------- Analyse pro Fenster (YIN) ----------------
struct PitchSettings
{
    double minHz = 55.0, maxHz = 1100.0;
    double windowSec = 0.040;     // Integrationsfenster
    double hopSec = 0.005;        // Schrittweite (5 ms)
    float candidateMax = 0.5f;    // nur Minima darunter sind Kandidaten
    float threshold = 0.15f;      // YIN-Schwelle (erstes Minimum darunter wird bevorzugt)
};

constexpr int kMaxCand = 5;
struct Frame
{
    double time = 0.0;            // Mitte des Fensters (Sekunden)
    float rms = 0.0f;
    float aperiodicity = 1.0f;    // bestes CMND-Minimum (0 = perfekt periodisch)
    int nCand = 0;
    std::array<float, kMaxCand> candHz {}, candValue {};
    int firstBelow = -1;          // Index des ersten Kandidaten unter der YIN-Schwelle
    float hz = 0.0f;              // nach der Glättung: Tonhöhe, 0 = stimmlos
};

class FrameAnalyzer
{
public:
    FrameAnalyzer (double sampleRate, const PitchSettings& s) : sr (sampleRate), set (s)
    {
        window = std::max (32, (int) std::lround (s.windowSec * sr));
        tauMin = std::max (2, (int) std::floor (sr / s.maxHz));
        tauMax = std::max (tauMin + 2, (int) std::ceil (sr / s.minHz));
        d.assign ((size_t) tauMax + 2, 0.0f);
        cmnd.assign ((size_t) tauMax + 2, 1.0f);
    }
    int span() const { return window + tauMax + 1; }   // Abtastwerte, die ein Fenster braucht
    int windowSize() const { return window; }

    // x zeigt auf span() Abtastwerte
    Frame analyze (const float* x)
    {
        Frame f;
        double e = 0.0;
        for (int j = 0; j < window; ++j) e += (double) x[j] * x[j];
        f.rms = (float) std::sqrt (e / window);
        // Differenzfunktion
        for (int tau = 1; tau <= tauMax; ++tau)
        {
            double acc = 0.0;
            const float* a = x;
            const float* b = x + tau;
            for (int j = 0; j < window; ++j) { const double v = (double) a[j] - (double) b[j]; acc += v * v; }
            d[(size_t) tau] = (float) acc;
        }
        // kumulativ normiert (CMND)
        cmnd[0] = 1.0f;
        double run = 0.0;
        for (int tau = 1; tau <= tauMax; ++tau)
        {
            run += d[(size_t) tau];
            cmnd[(size_t) tau] = run > 0.0 ? (float) ((double) d[(size_t) tau] * tau / run) : 1.0f;
        }
        // Kandidaten: lokale Minima
        float best = 1.0f;
        for (int tau = tauMin; tau < tauMax && f.nCand < kMaxCand; ++tau)
        {
            const float v = cmnd[(size_t) tau];
            if (v < set.candidateMax && v <= cmnd[(size_t) tau - 1] && v < cmnd[(size_t) tau + 1])
            {
                // parabolische Feinbestimmung
                const double y0 = cmnd[(size_t) tau - 1], y1 = v, y2 = cmnd[(size_t) tau + 1];
                const double den = y0 - 2.0 * y1 + y2;
                const double off = std::abs (den) > 1e-12 ? std::clamp (0.5 * (y0 - y2) / den, -0.5, 0.5) : 0.0;
                const double t = (double) tau + off;
                const float val = (float) std::max (0.0, y1 - 0.25 * (y0 - y2) * off);
                f.candHz[(size_t) f.nCand] = (float) (sr / t);
                f.candValue[(size_t) f.nCand] = val;
                if (f.firstBelow < 0 && val < set.threshold) f.firstBelow = f.nCand;
                best = std::min (best, val);
                ++f.nCand;
            }
        }
        f.aperiodicity = best;
        return f;
    }

private:
    double sr;
    PitchSettings set;
    int window = 640, tauMin = 14, tauMax = 291;
    std::vector<float> d, cmnd;
};

inline float hzToMidi (float hz) { return hz > 0.0f ? 69.0f + 12.0f * std::log2 (hz / 440.0f) : -1.0f; }

inline std::vector<Frame> analyzeFrames (const std::vector<float>& x, double sr, const PitchSettings& s)
{
    FrameAnalyzer fa (sr, s);
    const int hop = std::max (1, (int) std::lround (s.hopSec * sr));
    std::vector<Frame> out;
    if ((int) x.size() < fa.span()) return out;
    out.reserve ((x.size() - (size_t) fa.span()) / (size_t) hop + 1);
    for (size_t start = 0; start + (size_t) fa.span() <= x.size(); start += (size_t) hop)
    {
        auto f = fa.analyze (x.data() + start);
        f.time = ((double) start + 0.5 * fa.windowSize()) / sr;
        out.push_back (f);
    }
    return out;
}

// Rauschgate: passt sich an das Grundrauschen an, bleibt aber unter der Stimme
inline float gateLevel (const std::vector<Frame>& fr)
{
    if (fr.empty()) return 0.0f;
    std::vector<float> r;
    r.reserve (fr.size());
    for (auto& f : fr) r.push_back (f.rms);
    std::sort (r.begin(), r.end());
    const float floor10 = r[r.size() / 10];
    const float peak = r.back();
    return std::clamp (floor10 * 3.16f, 0.002f, std::max (0.002f, peak * 0.1f));
}

// ---------------- Glättung über alle Fenster (Viterbi über Kandidaten + „stimmlos“) ----------------
inline void track (std::vector<Frame>& fr, float gate)
{
    const size_t n = fr.size();
    if (n == 0) return;
    constexpr int S = kMaxCand + 1;   // Zustand kMaxCand = stimmlos
    auto obs = [&] (const Frame& f, int s) -> float
    {
        const bool quiet = f.rms < gate;
        if (s == kMaxCand) return quiet ? 0.0f : 0.30f;
        if (s >= f.nCand) return 1.0e6f;
        float c = f.candValue[(size_t) s] + (quiet ? 1.0f : 0.0f);
        if (f.firstBelow >= 0 && s != f.firstBelow) c += 0.08f;   // YIN-Regel: erstes Minimum unter der Schwelle (gegen Oktavfehler)
        return c;
    };
    auto trans = [&] (const Frame& a, int sa, const Frame& b, int sb) -> float
    {
        const bool va = sa != kMaxCand, vb = sb != kMaxCand;
        if (! va && ! vb) return 0.0f;
        if (va != vb) return 0.4f;
        const float st = std::abs (hzToMidi (a.candHz[(size_t) sa]) - hzToMidi (b.candHz[(size_t) sb]));
        return 0.6f * std::min (st, 12.0f);
    };
    std::vector<std::array<float, S>> cost (n);
    std::vector<std::array<int8_t, S>> back (n);
    for (int s = 0; s < S; ++s) cost[0][(size_t) s] = obs (fr[0], s);
    for (size_t i = 1; i < n; ++i)
        for (int s = 0; s < S; ++s)
        {
            const float o = obs (fr[i], s);
            float best = 1.0e9f; int arg = kMaxCand;
            if (o < 1.0e5f)
                for (int p = 0; p < S; ++p)
                {
                    if (cost[i - 1][(size_t) p] >= 1.0e5f) continue;
                    const float c = cost[i - 1][(size_t) p] + trans (fr[i - 1], p, fr[i], s);
                    if (c < best) { best = c; arg = p; }
                }
            cost[i][(size_t) s] = o < 1.0e5f ? best + o : 1.0e6f;
            back[i][(size_t) s] = (int8_t) arg;
        }
    int s = kMaxCand; float best = 1.0e9f;
    for (int k = 0; k < S; ++k) if (cost[n - 1][(size_t) k] < best) { best = cost[n - 1][(size_t) k]; s = k; }
    for (size_t i = n; i-- > 0;)
    {
        fr[i].hz = s == kMaxCand ? 0.0f : fr[i].candHz[(size_t) s];
        if (i > 0) s = back[i][(size_t) s];
    }
}

// ---------------- Noten bilden ----------------
struct Note
{
    double start = 0.0, length = 0.0;   // Sekunden
    int note = 60;
    float vel = 0.8f;                   // 0..1
    float cents = 0.0f;                 // mittlere Abweichung zur gerundeten Note (nach Stimmungs-Ausgleich)
    float confidence = 1.0f;            // 0..1
};

struct TranscribeSettings
{
    PitchSettings pitch;
    double minNoteSec = 0.06;      // kürzere Fetzen werden verworfen bzw. zusammengelegt
    double changeSec = 0.07;       // so lange muss eine neue Tonhöhe stabil sein
    float changeSemis = 0.6f;      // ab dieser Abweichung zählt es als neue Tonhöhe (Vibrato bleibt darunter)
    float reOnsetDb = 7.0f;        // Pegel-Einbruch + Wiederanstieg = neue Silbe auf gleicher Tonhöhe
    bool autoTuning = true;        // Gesamtstimmung der Stimme ausgleichen (z. B. 30 Cent zu tief)
};

struct Result
{
    std::vector<Note> notes;
    std::vector<float> pitch;      // MIDI-Tonhöhe je Fenster (nach Glättung und Stimmung), -1 = stimmlos
    std::vector<float> levelDb;    // Pegel je Fenster
    double hopSec = 0.005, firstFrameSec = 0.0;
    float tuningCents = 0.0f;      // erkannte Gesamtstimmung der Stimme
    float gate = 0.0f;
};

inline float median (std::vector<float> v)
{
    if (v.empty()) return 0.0f;
    const size_t m = v.size() / 2;
    std::nth_element (v.begin(), v.begin() + (long) m, v.end());
    return v[m];
}

inline Result transcribe (const std::vector<float>& x, double sr, const TranscribeSettings& ts = {})
{
    Result res;
    auto fr = analyzeFrames (x, sr, ts.pitch);
    const size_t n = fr.size();
    if (n == 0) return res;
    res.hopSec = ts.pitch.hopSec;
    res.firstFrameSec = fr[0].time;
    res.gate = gateLevel (fr);
    track (fr, res.gate);

    std::vector<float> m (n), db (n);
    for (size_t i = 0; i < n; ++i)
    {
        m[i] = fr[i].hz > 0.0f ? hzToMidi (fr[i].hz) : -1.0f;
        db[i] = 20.0f * std::log10 (std::max (1.0e-6f, fr[i].rms));
    }
    const int minFrames = std::max (2, (int) std::lround (ts.minNoteSec / ts.pitch.hopSec));
    const int changeFrames = std::max (2, (int) std::lround (ts.changeSec / ts.pitch.hopSec));

    // kleine stimmlose Löcher (Konsonanten, Knackser) schließen
    for (size_t i = 1; i + 1 < n; ++i)
        if (m[i] < 0.0f)
        {
            size_t j = i;
            while (j < n && m[j] < 0.0f) ++j;
            if (j < n && j - i <= 2 && i > 0 && m[i - 1] >= 0.0f && std::abs (m[j] - m[i - 1]) < 1.0f)
                for (size_t k = i; k < j; ++k) m[k] = m[i - 1] + (m[j] - m[i - 1]) * (float) (k - i + 1) / (float) (j - i + 1);
            i = j;
        }
    // Medianfilter (5) innerhalb stimmhafter Abschnitte
    {
        auto src = m;
        for (size_t i = 0; i < n; ++i)
        {
            if (src[i] < 0.0f) continue;
            float w[5]; int c = 0;
            for (int k = -2; k <= 2; ++k)
            {
                const long j = (long) i + k;
                if (j >= 0 && j < (long) n && src[(size_t) j] >= 0.0f) w[c++] = src[(size_t) j];
            }
            for (int a = 1; a < c; ++a) for (int b = a; b > 0 && w[b - 1] > w[b]; --b) std::swap (w[b - 1], w[b]);   // Einfügesortieren (max. 5)
            m[i] = w[c / 2];
        }
    }
    // Gesamtstimmung (Kreis-Mittel der Nachkommastellen) ausgleichen
    if (ts.autoTuning)
    {
        double sx = 0.0, sy = 0.0; int cnt = 0;
        for (size_t i = 0; i < n; ++i)
            if (m[i] >= 0.0f)
            {
                const double a = 2.0 * 3.14159265358979323846 * ((double) m[i] - std::round ((double) m[i]));
                sx += std::cos (a); sy += std::sin (a); ++cnt;
            }
        if (cnt > 0 && std::sqrt (sx * sx + sy * sy) / cnt > 0.3)   // nur bei klarer Tendenz
        {
            const float off = (float) (std::atan2 (sy, sx) / (2.0 * 3.14159265358979323846));
            res.tuningCents = std::clamp (off, -0.5f, 0.5f) * 100.0f;
            for (auto& v : m) if (v >= 0.0f) v -= res.tuningCents / 100.0f;
        }
    }

    // Abschnitte segmentieren
    struct Seg { size_t a, b; };   // [a, b)
    std::vector<Seg> segs;
    size_t i = 0;
    while (i < n)
    {
        if (m[i] < 0.0f) { ++i; continue; }
        size_t runEnd = i;
        while (runEnd < n && m[runEnd] >= 0.0f) ++runEnd;
        if ((int) (runEnd - i) >= minFrames)
        {
            size_t noteStart = i;
            std::vector<float> cur;
            float ref = m[i];
            long devStart = -1; int devSign = 0;
            float peakDb = db[i]; long dipAt = -1; float dipDb = 0.0f;
            for (size_t k = i; k < runEnd; ++k)
            {
                // Bezug: Median der bisherigen Note (alle 8 Fenster neu)
                cur.push_back (m[k]);
                if (cur.size() <= 8 || cur.size() % 8 == 0) ref = median (cur);
                const float dev = m[k] - ref;
                const int sign = dev > ts.changeSemis ? 1 : dev < -ts.changeSemis ? -1 : 0;
                bool split = false; size_t splitAt = 0;
                if (sign != 0)
                {
                    if (devStart < 0 || sign != devSign) { devStart = (long) k; devSign = sign; }
                    if ((long) k - devStart + 1 >= changeFrames) { split = true; splitAt = (size_t) devStart; }
                }
                else devStart = -1;
                // neue Silbe: Pegel-Einbruch und Wiederanstieg
                if (! split)
                {
                    peakDb = std::max (peakDb, db[k]);
                    if (dipAt < 0 && db[k] < peakDb - ts.reOnsetDb) { dipAt = (long) k; dipDb = db[k]; }
                    if (dipAt >= 0)
                    {
                        if (db[k] < dipDb) { dipDb = db[k]; dipAt = (long) k; }
                        if (db[k] > dipDb + ts.reOnsetDb && (long) k - dipAt < (long) (0.25 / ts.pitch.hopSec))
                        { split = true; splitAt = (size_t) dipAt; }
                        else if ((long) k - dipAt >= (long) (0.25 / ts.pitch.hopSec)) { dipAt = -1; peakDb = db[k]; }
                    }
                }
                if (split && (int) (splitAt - noteStart) >= minFrames && splitAt > noteStart)
                {
                    segs.push_back ({ noteStart, splitAt });
                    noteStart = splitAt;
                    cur.assign (m.begin() + (long) splitAt, m.begin() + (long) k + 1);
                    ref = median (cur);
                    devStart = -1; dipAt = -1; peakDb = db[k];
                }
            }
            segs.push_back ({ noteStart, runEnd });
        }
        i = runEnd;
    }

    // Gleiten (Portamento): ein kurzer Zwischen-Abschnitt ohne Pause, dessen Tonhöhe zwischen Vorgänger und Nachfolger
    // liegt und der nicht stabil ist, gehört zur Zielnote
    {
        auto segPitch = [&] (const Seg& s) { std::vector<float> v (m.begin() + (long) s.a, m.begin() + (long) s.b); return median (v); };
        auto unstable = [&] (const Seg& s)
        {
            const float med = segPitch (s);
            int in = 0;
            for (size_t k = s.a; k < s.b; ++k) if (std::abs (m[k] - med) <= 0.35f) ++in;
            return (float) in / (float) (s.b - s.a) < 0.7f;
        };
        const size_t shortFrames = (size_t) std::lround (0.12 / ts.pitch.hopSec);
        for (size_t k = 1; k + 1 < segs.size();)
        {
            const auto& A = segs[k - 1]; const auto& B = segs[k]; const auto& C = segs[k + 1];
            if (A.b == B.a && B.b == C.a && B.b - B.a <= shortFrames && unstable (B))
            {
                const float pa = segPitch (A), pb = segPitch (B), pc = segPitch (C);
                if ((pa < pb && pb < pc) || (pa > pb && pb > pc))
                {
                    segs[k + 1].a = B.a;
                    segs.erase (segs.begin() + (long) k);
                    continue;
                }
            }
            ++k;
        }
    }

    // Noten aus Abschnitten
    float takePeak = -120.0f;
    for (size_t k = 0; k < n; ++k) if (m[k] >= 0.0f) takePeak = std::max (takePeak, db[k]);
    for (auto& s : segs)
    {
        if ((int) (s.b - s.a) < minFrames) continue;
        // Tonhöhe: Median der mittleren Fenster (Einschwingen/Gleiten am Anfang zählt weniger)
        const size_t len = s.b - s.a;
        const size_t skip = std::min (len / 4, (size_t) std::lround (0.03 / ts.pitch.hopSec));
        std::vector<float> core (m.begin() + (long) (s.a + skip), m.begin() + (long) s.b);
        const float med = median (core);
        Note nt;
        nt.note = std::clamp ((int) std::lround (med), 0, 127);
        nt.cents = (med - (float) nt.note) * 100.0f;
        nt.start = fr[s.a].time;
        nt.length = fr[s.b - 1].time - fr[s.a].time + ts.pitch.hopSec;
        int inTune = 0; float ap = 0.0f, pk = -120.0f;
        for (size_t k = s.a; k < s.b; ++k)
        {
            if (std::abs (m[k] - (float) nt.note) <= 0.5f) ++inTune;
            ap += fr[k].aperiodicity;
            pk = std::max (pk, db[k]);
        }
        nt.confidence = std::clamp ((float) inTune / (float) len * (1.0f - ap / (float) len), 0.0f, 1.0f);
        nt.vel = std::clamp (0.35f + (pk - takePeak + 30.0f) / 30.0f * 0.65f, 0.2f, 1.0f);
        // direkt anschließende gleiche Note ohne Silbengrenze zusammenführen
        res.notes.push_back (nt);
    }
    res.pitch = std::move (m);
    res.levelDb = std::move (db);
    return res;
}
} // namespace psy::voice
