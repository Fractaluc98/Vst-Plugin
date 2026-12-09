#pragma once
// MELODIE-INTELLIGENZ (Phase B): Kriterien, Profile (Bewahren/Interpretieren/Verwandeln), Eingriffsstärke, Mut, Seed.
// Leitidee: nur ändern, wenn es musikalisch besser ist. Die gespielte Note ist immer Kandidat; eine Alternative gewinnt
// nur mit einem Vorsprung über der Schwelle θ (Profil + Stärke). Mut wählt nie schlechter als „Original + θ“.
// - Nur Ganzzahl-Arithmetik (Milli-Punkte) -> bit-gleich auf Windows/Mac, live = offline.
// - Feste Größen, keine Speicheranforderung, keine Sperre -> im Audio-Thread nutzbar.
// - Phase 1 (melody::rate/choose) bleibt unverändert; dieser Pfad läuft nur mit „Intelligente Engine“ an.
#include "EngineSettings.h"
#include "MelodyEngine.h"
#include "Rng.h"
#include <array>
#include <cstdint>
#include <cstdlib>

namespace psy::mintel
{
// Kriterien (Reihenfolge = Gewichts-Tabelle)
enum Crit { KScale = 0, KChord, KDiss, KFidelity, KContour, KInterval, KVoice, KResolve, KRange, KRepeat, KSecond, NumCrit };
// Begründungen (Anzeige)
enum Why : uint8_t { WNone = 0, WKeptFits, WScale, WChordTone, WChordRoot, WAvoidDiss, WContour, WStep, WLeapComp, WResolveNext,
                     WLeading, WRange, WNoRepeat, WThird, WCloseToInput, NumWhy };
inline const char* whyText (int w)
{
    static const char* t[] = { "", "passt bereits", "in der Skala", "Akkordton", "Grundton", "keine Reibung", "Richtung wie gespielt",
                               "Schritt", "Sprung ausgeglichen", "löst in den nächsten Akkord", "Leitton", "gute Lage", "keine Wiederholung",
                               "Terz/Sexte zum Original", "nah an der gespielten Note" };
    return (w >= 0 && w < NumWhy) ? t[w] : "";
}

// Gewichte je Profil in Promille (Startwerte, im Hörtest zu justieren)
inline const std::array<std::array<int, NumCrit>, 3>& profileWeights()
{
    static const std::array<std::array<int, NumCrit>, 3> w { {
        //   Skala Akkord Diss Treue Kontur Intervall Stimmf. Auflösung Lage Wiederh. Zweitst.
        { {  1000,   300,  800, 3000,   600,      600,    200,      300,  500,     100,    1000 } },   // Bewahren
        { {  1000,   900, 1000, 1000,   900,      700,    600,      800,  700,     400,    1000 } },   // Interpretieren
        { {   800,  1000, 1000,  250,   400,      200,    900,     1000,  800,     900,    1000 } },   // Verwandeln
    } };
    return w;
}
inline const std::array<int, 3>& profileThreshold() { static const std::array<int, 3> t { 3000, 700, 200 }; return t; }   // θ in Milli-Punkten

// Effektive Gewichte: Position t = Profil + (Stärke − 0,5), in Promille, auf [0, 2000] begrenzt, linear zwischen den Profilen
struct Weights { std::array<int, NumCrit> w {}; int theta = 1000; };
inline Weights weightsFor (const engine::EngineSettings& s)
{
    const int pos = std::clamp (s.profile * 1000 + (s.strength - 500), 0, 2000);
    const int lo = std::min (1, pos / 1000), frac = pos - lo * 1000;
    const auto& W = profileWeights();
    const auto& T = profileThreshold();
    Weights r;
    for (int i = 0; i < NumCrit; ++i)
    {
        const int a = W[(size_t) lo][(size_t) i], b = W[(size_t) lo + 1][(size_t) i];
        r.w[(size_t) i] = (a * (1000 - frac) + b * frac) / 1000 * s.weights[(size_t) std::min (i, (int) engine::NumCriteria - 1)] / 1000;
    }
    r.theta = (T[(size_t) lo] * (1000 - frac) + T[(size_t) lo + 1] * frac) / 1000;
    return r;
}

// Zustand zwischen den Anschlägen (POD, live und offline identisch fortgeschrieben)
struct State
{
    int prevIn = -1, prevOut = -1, prevOut2 = -1, prevOut3 = -1;
    int lastLeap = 0;      // letztes Ausgabe-Intervall (Halbtöne, mit Vorzeichen)
    int runLen = 0;        // wie oft prevOut zuletzt wiederholt wurde
    uint32_t counter = 0;
    void reset() { *this = State {}; }
};

// Harmonischer Rahmen eines Anschlags
struct Frame
{
    melody::Context ctx;   // Skala, Akkord, nächster Akkord, Beats bis zum Wechsel (aus dem HarmonyContext)
    int metric = 500;      // Betonung 0..1000 (Zählzeit 1 = 1000)
    bool dominant = false; // aktueller Akkord ist Dominante zum nächsten (Grundton eine Quinte über dem nächsten)
    bool phrygian = false; // Skala hat die kleine Sekunde über dem Grundton
    int64_t tick = 0;      // Song-Position (Ticks, 960 pro Viertel) für den Zufall
};

inline int pcOf (int p) { return posMod (p, 12); }
inline bool inMask (uint16_t m, int pc) { return ((m >> pc) & 1u) != 0; }

struct Cand { int pitch, input, anchor, forbid; };

// Einzelne Kriterien (Milli-Punkte, grob −1000..+1000; Treue/Lage können darüber hinaus strafen)
inline int critScale (const Cand& c, const Frame& f)
{
    const int pc = pcOf (c.pitch);
    if (inMask (f.ctx.scaleMask, pc)) return 1000;
    if (inMask (f.ctx.chordMask, pc)) return 800;   // Akkordton außerhalb der Skala (z. B. Leitton G# über E in a-Moll) passt
    // chromatischer Durchgang auf schwacher Zeit, der per Halbton in einen Akkordton (jetzt oder gleich) führt
    if (f.metric <= 250)
        for (int d : { -1, 1 })
        {
            const int t = pcOf (c.pitch + d);
            if (inMask (f.ctx.chordMask, t) || (f.ctx.beatsToNext <= 1.0 && inMask (f.ctx.nextMask, t))) return -200;
        }
    return -1000;
}
inline int critChord (const Cand& c, const Frame& f)
{
    if (f.ctx.chordMask == 0) return 0;
    const int pc = pcOf (c.pitch);
    const int w = 300 + 7 * f.metric / 10;   // betonte Zeit zählt mehr
    if (! inMask (f.ctx.chordMask, pc)) return -(400 * f.metric / 1000);
    const int iv = posMod (pc - f.ctx.chordRoot, 12);
    const int base = iv == 0 ? 1000 : (iv == 3 || iv == 4) ? 800 : iv == 7 ? 700 : 500;
    return base * w / 1000;
}
inline int critDiss (const Cand& c, const Frame& f)
{
    if (f.ctx.chordMask == 0 || f.metric < 500) return 0;
    const int pc = pcOf (c.pitch);
    if (inMask (f.ctx.chordMask, pc)) return 0;
    // kleine None/kleine Sekunde über einem Akkordton auf betonter Zeit
    if (inMask (f.ctx.chordMask, pcOf (pc - 1))) return -1500;
    return 0;
}
inline int critFidelity (const Cand& c)
{
    const int d = std::abs (c.pitch - c.input);
    return -(d * 120 + d * d * 25);
}
inline int critContour (const Cand& c, const State& s)
{
    if (s.prevIn < 0 || s.prevOut < 0) return 0;
    const int dirIn = (c.input > s.prevIn) - (c.input < s.prevIn);
    const int dirOut = (c.pitch > s.prevOut) - (c.pitch < s.prevOut);
    if (dirIn != 0) return dirOut == dirIn ? 500 : dirOut == 0 ? -800 : -1500;
    return dirOut == 0 ? 800 : -500;
}
inline int critInterval (const Cand& c, const State& s)
{
    if (s.prevIn < 0 || s.prevOut < 0) return 0;
    return -120 * std::abs ((c.pitch - s.prevOut) - (c.input - s.prevIn));
}
inline int critVoice (const Cand& c, const State& s)
{
    if (s.prevOut < 0) return 0;
    const int iv = c.pitch - s.prevOut, a = std::abs (iv);
    int v = a == 0 ? 0 : a <= 2 ? 300 : a <= 4 ? 100 : a <= 7 ? 0 : -400;
    if (std::abs (s.lastLeap) > 4)   // nach großem Sprung: Gegenrichtung im Schritt
    {
        const bool opposite = (iv > 0) != (s.lastLeap > 0) && iv != 0;
        if (opposite && a <= 2) v += 400;
        else if (! opposite && a > 4) v -= 500;
    }
    return v;
}
inline int critResolve (const Cand& c, const Frame& f)
{
    if (f.ctx.nextMask == 0 || f.ctx.beatsToNext > 1.0) return 0;
    const int pc = pcOf (c.pitch);
    int v = 0;
    if (inMask (f.ctx.nextMask, pc)) v += f.metric < 500 ? 800 : 600;               // Vorwegnahme des nächsten Akkords
    else if (inMask (f.ctx.nextMask, pcOf (pc + 1)) || inMask (f.ctx.nextMask, pcOf (pc - 1))
             || inMask (f.ctx.nextMask, pcOf (pc + 2)) || inMask (f.ctx.nextMask, pcOf (pc - 2))) v += 300;   // führt im Schritt hinein
    if (f.dominant && pc == pcOf (f.ctx.nextRoot - 1)) v += 500;                    // Leitton zur Tonika
    if (f.phrygian && pc == pcOf (f.ctx.nextRoot + 1)) v += 300;                    // phrygisch: b2 -> 1
    return v;
}
inline int critRange (const Cand& c)
{
    const int d = std::abs (c.pitch - c.anchor);
    return d > 12 ? -800 * (d - 12) : 0;
}
inline int critRepeat (const Cand& c, const State& s)
{
    int v = 0;
    const bool inputRepeats = s.prevIn >= 0 && c.input == s.prevIn;
    if (! inputRepeats && c.pitch == s.prevOut && s.runLen >= 1) v -= 700;
    if (s.prevOut2 >= 0 && s.prevOut3 >= 0 && c.pitch == s.prevOut2 && s.prevOut == s.prevOut3 && c.pitch != s.prevOut) v -= 400;   // A-B-A-B
    return v;
}
inline int critSecond (const Cand& c, const State& s)
{
    if (c.forbid < 0) return 0;
    const int iv = std::abs (c.pitch - c.forbid) % 12;
    int v = (iv == 3 || iv == 4 || iv == 8 || iv == 9) ? 600 : (iv == 5 || iv == 7) ? 300 : (iv == 0) ? -3000 : (iv <= 2) ? -2000 : 0;
    // keine Quint-/Oktavparallelen zum vorigen Paar
    if (s.prevIn >= 0 && s.prevOut >= 0)
    {
        const int prevIv = std::abs (s.prevOut - s.prevIn) % 12, curIv = std::abs (c.pitch - c.forbid) % 12;
        if ((curIv == 7 || curIv == 0) && prevIv == curIv && c.pitch != s.prevOut) v -= 800;
    }
    return v;
}

struct Scored { int pitch = -1; int64_t total = 0; std::array<int, NumCrit> part {}; };

inline Scored score (const Cand& c, const Frame& f, const State& s, const Weights& w)
{
    Scored r;
    r.pitch = c.pitch;
    r.part[KScale] = critScale (c, f);
    r.part[KChord] = critChord (c, f);
    r.part[KDiss] = critDiss (c, f);
    r.part[KFidelity] = critFidelity (c);
    r.part[KContour] = critContour (c, s);
    r.part[KInterval] = critInterval (c, s);
    r.part[KVoice] = critVoice (c, s);
    r.part[KResolve] = critResolve (c, f);
    r.part[KRange] = critRange (c);
    r.part[KRepeat] = critRepeat (c, s);
    r.part[KSecond] = critSecond (c, s);
    int64_t t = 0;
    for (int i = 0; i < NumCrit; ++i) t += (int64_t) w.w[(size_t) i] * r.part[(size_t) i];
    r.total = t / 1000;
    return r;
}

struct Choice
{
    int pitch = -1;        // -1 = keine Note
    bool kept = false;     // Original behalten
    int64_t score = 0, scoreOrig = 0;
    uint8_t why1 = WNone, why2 = WNone;
    int candidates = 0;
};

inline uint8_t whyOf (int crit, const Scored& s)
{
    switch (crit)
    {
        case KScale: return WScale;
        case KChord: return (s.part[KChord] >= 600) ? WChordRoot : WChordTone;
        case KDiss: return WAvoidDiss;
        case KFidelity: return WCloseToInput;
        case KContour: return WContour;
        case KInterval: return WContour;
        case KVoice: return WStep;
        case KResolve: return WResolveNext;
        case KRange: return WRange;
        case KRepeat: return WNoRepeat;
        case KSecond: return WThird;
        default: return WNone;
    }
}

// Entscheidung für einen Anschlag.
// input = gespielte (bzw. nach Tasten-Modus) Tonhöhe; shift = Oktave der Melodie (Halbtöne); forbid = Original bei KOMBINATION (sonst -1)
// sounding(p) = Tonhöhe ist belegt (keine Dopplung). Ohne Speicheranforderung.
template <typename Busy>
inline Choice decide (int input, int shift, int forbid, const Frame& f, const State& st, const engine::EngineSettings& es, Busy&& sounding)
{
    Choice out;
    const Weights w = weightsFor (es);
    const int base = input + shift;
    const int anchor = forbid >= 0 ? base + 4 : base;
    std::array<Scored, 26> cand {};
    int n = 0;
    auto consider = [&] (int p)
    {
        if (p < 0 || p > 127 || sounding (p) || p == forbid) return;
        if (forbid >= 0 && std::abs (p - forbid) <= 2) return;
        for (int i = 0; i < n; ++i) if (cand[(size_t) i].pitch == p) return;
        cand[(size_t) n++] = score ({ p, base, anchor, forbid }, f, st, w);
    };
    const bool origAllowed = forbid < 0;   // KOMBINATION: die zweite Stimme ist nie das Original
    if (origAllowed) consider (base);
    const int origIdx = (origAllowed && n == 1) ? 0 : -1;
    for (int d = -12; d <= 12 && n < (int) cand.size(); ++d) consider (anchor + d);
    out.candidates = n;
    if (n == 0) return out;
    // Gleichstand-Brecher wie Phase 1: Hash aus Seed, Zähler, Tonhöhe (verändert keine echte Bewertung)
    auto tie = [&] (int p) { return (int64_t) (melody::hash32 (es.seed * 2654435761u ^ (st.counter * 40503u + (uint32_t) p * 97u + 11u)) & 0xff); };
    int best = 0;
    for (int i = 1; i < n; ++i)
    {
        const auto a = cand[(size_t) i].total * 256 + tie (cand[(size_t) i].pitch);
        const auto b = cand[(size_t) best].total * 256 + tie (cand[(size_t) best].pitch);
        if (a > b) best = i;
    }
    int pick = best;
    if (origIdx >= 0)
    {
        out.scoreOrig = cand[0].total;
        // nur ändern, wenn es um mindestens θ besser ist
        if (best != origIdx && cand[(size_t) best].total - cand[0].total < w.theta) pick = origIdx;
    }
    // Mut: aus den Kandidaten nahe am besten (höchstens 4) gewichtet würfeln; nie schlechter als Original + θ
    if (es.courage > 0 && pick != origIdx)
    {
        const int64_t delta = (int64_t) w.theta * es.courage / 1000 + 1;
        const int64_t floorScore = origIdx >= 0 ? cand[0].total + w.theta : INT64_MIN / 2;
        std::array<int, 4> idx {}; std::array<double, 4> wt {};
        int k = 0;
        for (int i = 0; i < n && k < 4; ++i)
        {
            const auto& c = cand[(size_t) i];
            if (i == origIdx || c.total < floorScore || c.total < cand[(size_t) best].total - delta) continue;
            const int64_t g = std::max<int64_t> (1, delta - (cand[(size_t) best].total - c.total));
            idx[(size_t) k] = i; wt[(size_t) k] = (double) (g * g); ++k;
        }
        if (k > 1)
        {
            const int sel = rng::weighted ({ es.seed, rng::PMelodyPick, f.tick, st.counter }, wt.data(), k);
            if (sel >= 0) pick = idx[(size_t) sel];
        }
    }
    const auto& ch = cand[(size_t) pick];
    out.pitch = ch.pitch;
    out.kept = pick == origIdx;
    out.score = ch.total;
    // Begründung: die zwei Kriterien mit dem größten gewichteten Beitrag (bzw. „passt bereits“)
    int b1 = -1, b2 = -1; int64_t v1 = INT64_MIN, v2 = INT64_MIN;
    for (int i = 0; i < NumCrit; ++i)
    {
        const int64_t v = (int64_t) w.w[(size_t) i] * ch.part[(size_t) i];
        if (v > v1) { v2 = v1; b2 = b1; v1 = v; b1 = i; }
        else if (v > v2) { v2 = v; b2 = i; }
    }
    out.why1 = out.kept ? (uint8_t) WKeptFits : (b1 >= 0 ? whyOf (b1, ch) : (uint8_t) WNone);
    out.why2 = b2 >= 0 && v2 > 0 ? whyOf (out.kept ? b1 : b2, ch) : (uint8_t) WNone;
    return out;
}

// Zustand nach einem Anschlag fortschreiben (live und offline identisch)
inline void advance (State& s, int input, int output)
{
    if (output >= 0)
    {
        s.runLen = (output == s.prevOut) ? s.runLen + 1 : 0;
        s.lastLeap = s.prevOut >= 0 ? output - s.prevOut : 0;
        s.prevOut3 = s.prevOut2; s.prevOut2 = s.prevOut; s.prevOut = output;
    }
    s.prevIn = input;
    ++s.counter;
}

// Frame aus dem Melodie-Kontext (Phase A) und der Song-Position bauen
inline Frame frameFor (const melody::Context& ctx, int64_t tick, int keyRoot, uint16_t scaleMask, int chordRoot)
{
    Frame f;
    f.ctx = ctx;
    f.tick = tick;
    const int64_t bar = 4 * 960;
    int64_t t = tick % bar; if (t < 0) t += bar;
    f.metric = t == 0 ? 1000 : t == 1920 ? 750 : t % 960 == 0 ? 500 : t % 480 == 0 ? 250 : t % 240 == 0 ? 125 : 60;
    f.dominant = ctx.chordMask != 0 && ctx.nextMask != 0 && posMod (chordRoot - ctx.nextRoot, 12) == 7;
    f.phrygian = inMask (scaleMask, pcOf (keyRoot + 1));
    return f;
}
} // namespace psy::mintel
