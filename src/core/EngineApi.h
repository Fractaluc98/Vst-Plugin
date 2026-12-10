#pragma once
// ENGINE-SCHNITTSTELLE UND BEWERTER (Entwicklungsplan Phase A4).
// - Request { Quell-Phrase, HarmonyContext, Einstellungen, Seed } -> Result { Phrase, Entscheidungen }.
// - Decision: gewählte Note, Gesamtwert, Teilwerte je Kriterium und Hauptbegründung (für Anzeige, Tests, Analyse).
// - Evaluator: allgemeiner Kriterien-Rahmen mit Gewichten (Promille aus EngineSettings) für die Engines ab Phase B.
// - MelodyInterpretEngine: die Melody Engine Phase 1 offline über eine Phrase; liefert exakt dieselben Noten wie live,
//   weil sie dieselbe melody::Engine mit demselben Kontext benutzt.
// Bewusste Entscheidung: melody::rate() bleibt unverändert und maßgeblich. Ein Umbau auf einzelne Kriterien wäre auf
// ARM (Mac) wegen möglicher FMA-Zusammenfassung nicht sicher bit-identisch; explainMelody() zerlegt den Wert nur zur
// Erklärung (Summe der Teilwerte stimmt bis auf Rundung, siehe tests/engineapi_test.cpp).
#include "EngineSettings.h"
#include "HarmonyContext.h"
#include "MelodyEngine.h"
#include "MelodyIntel.h"
#include "Phrase.h"
#include <array>
#include <cstdint>
#include <vector>

namespace psy::engine
{
// Begründungen (Teilwerte); neue nur hinten anhängen
enum Reason : uint8_t
{
    RNone = 0, RScaleTone, ROutOfScale, RChordTone, RChordRoot, RDistance, RContourKept, RContourFlat, RContourAgainst,
    RRepeatKept, RRepeatBroken, RIntervalDiff, RSecondToOriginal, RAboveOriginal, RTieBreak, NumReasons
};

struct Term { uint8_t reason = RNone; float value = 0.0f; };

struct Decision
{
    int64_t tick = 0;          // Position der Entscheidung
    int input = -1;            // Eingangs-Tonhöhe
    int chosen = -1;           // gewählte Tonhöhe (-1 = keine)
    float score = 0.0f;        // Gesamtwert (maßgeblich)
    int candidates = 0;        // geprüfte Kandidaten
    std::array<Term, 8> terms {};
    int numTerms = 0;
    uint8_t mainReason = RNone;   // größter positiver Teilwert

    void add (uint8_t r, float v) { if (numTerms < (int) terms.size()) terms[(size_t) numTerms++] = { r, v }; }
    float sumTerms() const { float s = 0.0f; for (int i = 0; i < numTerms; ++i) s += terms[(size_t) i].value; return s; }
    void finish()
    {
        float best = 0.0f;
        for (int i = 0; i < numTerms; ++i)
            if (terms[(size_t) i].value > best) { best = terms[(size_t) i].value; mainReason = terms[(size_t) i].reason; }
    }
};

// Zerlegt melody::rate() in Teilwerte (gleiche Terme, gleiche Reihenfolge). score = rate() selbst.
inline Decision explainMelody (const melody::Candidate& c, const melody::Context& ctx)
{
    Decision d;
    d.chosen = c.pitch;
    const int pc = posMod (c.pitch, 12);
    const bool inScale = ((ctx.scaleMask >> pc) & 1u) != 0;
    d.add (inScale ? RScaleTone : ROutOfScale, inScale ? 2.0f : -6.0f);
    if (ctx.chordMask != 0 && ((ctx.chordMask >> pc) & 1u) != 0)
        d.add (pc == ctx.chordRoot ? RChordRoot : RChordTone, pc == ctx.chordRoot ? 0.9f : 0.6f);
    const float dist = (float) std::abs (c.pitch - c.played);
    d.add (RDistance, -(0.6f * dist + 0.35f * dist * dist));
    if (c.prevPlayed >= 0 && c.prevGen >= 0)
    {
        const int dirIn = (c.played > c.prevPlayed) - (c.played < c.prevPlayed);
        const int dirOut = (c.pitch > c.prevGen) - (c.pitch < c.prevGen);
        if (dirIn != 0) d.add (dirOut == dirIn ? RContourKept : dirOut == 0 ? RContourFlat : RContourAgainst, dirOut == dirIn ? 0.5f : dirOut == 0 ? -1.5f : -6.0f);
        else            d.add (dirOut == 0 ? RRepeatKept : RRepeatBroken, dirOut == 0 ? 3.0f : -2.0f);
        d.add (RIntervalDiff, -0.25f * (float) std::abs ((c.pitch - c.prevGen) - (c.played - c.prevPlayed)));
    }
    if (c.forbid >= 0)
    {
        const int dd = std::abs (c.pitch - c.forbid);
        if (dd == 1 || dd == 2) d.add (RSecondToOriginal, -2.5f);
        if (c.pitch > c.forbid) d.add (RAboveOriginal, 0.1f);
    }
    d.score = melody::rate (c, ctx);
    d.finish();
    return d;
}

// ---------------- allgemeiner Bewerter (ab Phase B) ----------------
// Jedes Kriterium liefert einen Rohwert; Gesamtwert = Summe(Gewicht/1000 * Rohwert) in fester Reihenfolge.
template <typename Cand, typename Ctx>
struct Evaluator
{
    using Fn = float (*) (const Cand&, const Ctx&);
    struct Entry { uint8_t criterion; uint8_t reason; Fn fn; };
    std::array<Entry, NumCriteria> entries {};
    int count = 0;

    bool add (uint8_t criterion, uint8_t reason, Fn fn)
    {
        if (count >= (int) entries.size() || fn == nullptr) return false;
        entries[(size_t) count++] = { criterion, reason, fn };
        return true;
    }
    float score (const Cand& c, const Ctx& ctx, const EngineSettings& s, Decision* d = nullptr) const
    {
        float total = 0.0f;
        for (int i = 0; i < count; ++i)
        {
            const auto& e = entries[(size_t) i];
            const float w = (float) s.weights[(size_t) std::min<int> (e.criterion, NumCriteria - 1)] * 0.001f;
            const float v = w * e.fn (c, ctx);
            total += v;
            if (d != nullptr) d->add (e.reason, v);
        }
        if (d != nullptr) { d->score = total; d->finish(); }
        return total;
    }
};

// ---------------- Schnittstelle ----------------
struct Request
{
    const phrase::Phrase* source = nullptr;
    const hctx::Context* harmony = nullptr;
    EngineSettings settings;
    uint64_t seed = 1;
};

struct Result
{
    phrase::Phrase phrase;
    std::vector<Decision> decisions;
    bool ok = false;
};

class IEngine
{
public:
    virtual ~IEngine() = default;
    virtual const char* name() const = 0;
    virtual int version() const = 0;
    virtual Result process (const Request& r) = 0;   // offline (GUI-/Hintergrund-Thread)
};

// Melody Engine Phase 1 offline: jede Note der Quell-Phrase (Stimme 0) wie ein Anschlag; Note-Offs vor Note-Ons
// an derselben Position (wie die Ausgabeschicht). Kontext je Anschlag aus dem HarmonyContext.
class MelodyInterpretEngine : public IEngine
{
public:
    melody::Settings melSettings;   // Modus, Oktave, Anteile, Seed (aus den bisherigen Melodie-Parametern)
    bool intel = false;             // Phase B: intelligente Engine (sonst Phase 1)
    int keyRoot = 0;                // Grundton der Tonart (für die phrygische Auflösung)

    const char* name() const override { return "MelodyInterpret"; }
    int version() const override { return 1; }

    Result process (const Request& r) override
    {
        Result res;
        if (r.source == nullptr) return res;
        const auto& src = *r.source;
        hctx::Context empty;
        const auto& hc = r.harmony != nullptr ? *r.harmony : empty;
        melody::Engine eng;
        mintel::State istate;
        res.phrase.length = src.length;
        res.phrase.voices.assign (2, { phrase::Role::Melody, 0 });
        res.phrase.voices[1].role = phrase::Role::Counter;
        res.phrase.prov.engine = 1;
        res.phrase.prov.engineVersion = (uint16_t) version();
        res.phrase.prov.seed = melSettings.seed;
        // Ereignisliste: (tick, art 0 = aus / 1 = an, Notenindex)
        struct Ev { int64_t tick; int kind; size_t idx; };
        std::vector<Ev> ev;
        for (size_t i = 0; i < src.notes.size(); ++i)
        {
            const auto& n = src.notes[i];
            if (n.voice != 0) continue;
            ev.push_back ({ n.start, 1, i });
            ev.push_back ({ n.start + n.length, 0, i });
        }
        std::stable_sort (ev.begin(), ev.end(), [] (const Ev& a, const Ev& b) { return a.tick != b.tick ? a.tick < b.tick : a.kind < b.kind; });
        std::vector<int> genIdx (src.notes.size(), -1), origIdx (src.notes.size(), -1);
        for (const auto& e : ev)
        {
            const auto& n = src.notes[e.idx];
            if (e.kind == 0)
            {
                eng.noteOff (n.pitch);
                for (int k : { genIdx[e.idx], origIdx[e.idx] })
                    if (k >= 0) res.phrase.notes[(size_t) k].length = (int32_t) std::max<int64_t> (1, e.tick - res.phrase.notes[(size_t) k].start);
                continue;
            }
            const auto ctx = hc.melodyContextAtBeat ((double) e.tick / phrase::kPPQ);
            const int prevPlayed = eng.lastPlayed(), prevGen = eng.lastGenerated();
            melody::NoteOnResult out;
            mintel::Choice last;
            if (intel)
            {
                const auto frame = mintel::frameFor (ctx, e.tick, keyRoot, ctx.scaleMask, ctx.chordRoot);
                out = eng.noteOnWith (n.pitch, n.pitch, (float) n.velocity / 127.0f, melSettings, [&] (int p, int forbid, auto busy)
                {
                    last = mintel::decide (p, 12 * std::clamp (melSettings.genOct, -2, 2), forbid, frame, istate, r.settings, busy);
                    return last.pitch;
                });
                if (out.gen >= 0 || out.orig >= 0) mintel::advance (istate, n.pitch, out.gen);
            }
            else
                out = eng.noteOn (n.pitch, n.pitch, (float) n.velocity / 127.0f, ctx, melSettings);
            if (out.orig >= 0)
            {
                auto o = n; o.velocity = (uint8_t) std::clamp ((int) std::lround (out.origVel * 127.0f), 1, 127); o.voice = 0;
                origIdx[e.idx] = (int) res.phrase.notes.size();
                res.phrase.notes.push_back (o);
            }
            if (out.gen >= 0)
            {
                auto g = n; g.pitch = (uint8_t) out.gen; g.voice = 1; g.origin = phrase::Origin::Generated; g.degree = phrase::kNoDegree;
                g.velocity = (uint8_t) std::clamp ((int) std::lround (out.genVel * 127.0f), 1, 127);
                genIdx[e.idx] = (int) res.phrase.notes.size();
                res.phrase.notes.push_back (g);
                // Begründung der gewählten Note (gleicher Kandidat wie in melody::Engine::choose)
                const int forbid = std::clamp (melSettings.mode, 0, (int) melody::NumInputModes - 1) == melody::Combination ? (int) n.pitch : -1;
                const int anchor = (int) n.pitch + 12 * std::clamp (melSettings.genOct, -2, 2) + (forbid >= 0 ? 4 : 0);
                auto d = intel ? Decision {} : explainMelody ({ out.gen, anchor, prevPlayed < 0 ? -1 : prevPlayed + (anchor - (int) n.pitch), prevGen, forbid }, ctx);
                if (intel) { d.chosen = out.gen; d.score = (float) last.score; d.mainReason = last.why1; }
                d.tick = e.tick; d.input = n.pitch; d.candidates = 19;
                res.decisions.push_back (d);
            }
        }
        res.phrase.sort();
        res.ok = true;
        return res;
    }
};
} // namespace psy::engine
