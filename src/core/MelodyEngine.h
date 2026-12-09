#pragma once
// MELODIE – Intelligent Melody Engine, Phase 1 (Fundament).
// Eigenständig: hängt nicht vom Dialog ab, nutzt nur die gemeinsame Musiktheorie (Key, Chord).
// Echtzeit: alles wird im Moment des Anschlags entschieden – keine Verzögerung, keine zeitgesteuerten Noten.
// Kein JUCE, keine Speicheranforderung, keine Sperren: nur feste Arrays (im Audio-Thread nutzbar, voll testbar).
// Verhalten der drei Eingabemodi: docs/MELODY-ENGINE.md (verbindlich).
#include "Muster.h"
#include "Theory.h"
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace psy::melody
{
// Reihenfolge nicht ändern (gespeicherte Projekte) – neue Modi nur hinten anhängen
enum InputMode { Original = 0, Interpretation, Combination, NumInputModes };

inline const std::vector<const char*>& inputModeNames()
{
    static const std::vector<const char*> n = { "Original", "Interpretation", "Kombination" };
    return n;
}

// ---------------- Musikalischer Kontext (zum Zeitpunkt des Anschlags) ----------------
// Masken: Bit p = Tonklasse p (0 = C … 11 = H), absolut.
struct Context
{
    uint16_t scaleMask = 0x0fff;   // Tonmaterial der Skala
    int chordRoot = -1;            // Grundton (Tonklasse) des aktuellen Akkords, -1 = keine Akkordfolge
    uint16_t chordMask = 0;        // Akkordtöne (0 = keine Akkordfolge)
    int nextRoot = -1;             // nächster Akkord (Phase 1 nur Information, für Phase 3 „Predictive Harmony“)
    uint16_t nextMask = 0;
    double beatsToNext = 0.0;      // Viertel bis zum nächsten Akkordwechsel
};

inline uint16_t rotateMask (uint16_t m, int by)
{
    by = posMod (by, 12);
    return (uint16_t) (((m << by) | (m >> (12 - by))) & 0x0fff);
}

inline uint16_t scaleMaskOf (const Key& k)
{
    uint16_t m = 0;
    for (int s : k.steps()) m = (uint16_t) (m | (1u << posMod (k.root + s, 12)));
    return m;
}

// Akkordformen (Grundton C) für alle Kombinationen aus Moll, Art (0..7) und Erweiterung (0..3).
// Einmal beim Start berechnen (chordShapes() im Konstruktor aufrufen) – danach nur Lesezugriff, keine Speicheranforderung.
inline const std::array<uint16_t, 64>& chordShapes()
{
    static const std::array<uint16_t, 64> table = []
    {
        std::array<uint16_t, 64> t {};
        for (int minor = 0; minor < 2; ++minor)
            for (int kind = 0; kind < 8; ++kind)
                for (int ext = 0; ext < 4; ++ext)
                {
                    Chord c;
                    c.root = 0; c.minor = minor == 1; c.kind = kind; c.ext = ext;
                    uint16_t m = 0;
                    for (int iv : chordIntervals (c)) m = (uint16_t) (m | (1u << posMod (iv, 12)));
                    t[(size_t) (minor * 32 + kind * 4 + ext)] = m;
                }
        return t;
    }();
    return table;
}

inline uint16_t chordMaskOf (const Chord& c)
{
    const int idx = (c.minor ? 32 : 0) + std::clamp (c.kind, 0, 7) * 4 + std::clamp (c.ext, 0, 3);
    uint16_t m = rotateMask (chordShapes()[(size_t) idx], c.root);
    if (c.bass >= 0) m = (uint16_t) (m | (1u << posMod (c.bass, 12)));   // Slash-Bass gehört zum Klang
    return m;
}

// ---------------- Einstellungen ----------------
struct Settings
{
    int mode = Original;
    int genOct = 0;          // Oktave der erzeugten Note (-2..2)
    float origVel = 1.0f;    // KOMBINATION: Anteil Original (0 = nicht senden)
    float genVel = 1.0f;     // KOMBINATION: Anteil Melodie (0 = nicht senden)
    uint32_t seed = 1;       // Phase 1: entscheidet nur bei Gleichstand
};

struct NoteOnResult  { int orig = -1; float origVel = 0.0f; int gen = -1; float genVel = 0.0f; };
struct NoteOffResult { int orig = -1; int gen = -1; };

inline uint32_t hash32 (uint32_t x)
{
    x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16;
    return x;
}
inline float unit01 (uint32_t h) { return (float) (h >> 8) * (1.0f / 16777216.0f); }

// ---------------- Bewertung eines Kandidaten (Phase 1) ----------------
// Kriterien: Skala, Akkordton, Nähe zur gespielten Note, Kontur (Richtung + Sprunggröße), Stimmenverteilung zum Original.
struct Candidate { int pitch, played, prevPlayed, prevGen, forbid; };

inline float rate (const Candidate& c, const Context& ctx)
{
    const int pc = posMod (c.pitch, 12);
    float sc = ((ctx.scaleMask >> pc) & 1u) != 0 ? 2.0f : -6.0f;          // Skala
    if (ctx.chordMask != 0 && ((ctx.chordMask >> pc) & 1u) != 0)
        sc += pc == ctx.chordRoot ? 0.9f : 0.6f;                           // Akkordton (entscheidet bei gleicher Nähe)
    const float dist = (float) std::abs (c.pitch - c.played);
    sc -= 0.6f * dist + 0.35f * dist * dist;                               // Nähe zur gespielten Note (weite Wege werden schnell teuer)
    if (c.prevPlayed >= 0 && c.prevGen >= 0)
    {
        const int dirIn = (c.played > c.prevPlayed) - (c.played < c.prevPlayed);
        const int dirOut = (c.pitch > c.prevGen) - (c.pitch < c.prevGen);
        if (dirIn != 0) sc += dirOut == dirIn ? 0.5f : dirOut == 0 ? -1.5f : -6.0f;   // aufwärts bleibt aufwärts
        else            sc += dirOut == 0 ? 3.0f : -2.0f;                             // Tonwiederholung bleibt Tonwiederholung
        sc -= 0.25f * (float) std::abs ((c.pitch - c.prevGen) - (c.played - c.prevPlayed));   // Intervall möglichst wie gespielt
    }
    if (c.forbid >= 0)
    {
        const int d = std::abs (c.pitch - c.forbid);
        if (d == 1 || d == 2) sc -= 2.5f;   // keine Sekunde zum Original (Terz, Quarte, Quinte entstehen)
        if (c.pitch > c.forbid) sc += 0.1f; // bei Gleichstand: zweite Stimme über dem Original
    }
    return sc;
}

class Engine
{
public:
    Engine() { reset(); }

    // Rücksetzpunkt: alles vergessen (die Ausgabeschicht beendet klingende Noten selbst)
    void reset()
    {
        origOf.fill (-1);
        genOf.fill (-1);
        used.fill (false);
        sounding.fill (0);
        prevPlayed = prevGen = -1;
        counter = 0;
    }

    bool active (int key) const { return key >= 0 && key < 128 && (origOf[(size_t) key] >= 0 || genOf[(size_t) key] >= 0 || used[(size_t) key]); }
    int soundingCount (int pitch) const { return pitch >= 0 && pitch < 128 ? sounding[(size_t) pitch] : 0; }
    int lastPlayed() const { return prevPlayed; }      // nur lesend (Erklärung der Entscheidung, Phase A4)
    int lastGenerated() const { return prevGen; }

    // Anschlag: key = Eingangstaste (Index der Note-Off-Tabelle), pitch = Original-Tonhöhe (nach Tasten-Modus).
    // Voraussetzung: dieselbe Taste wurde vorher losgelassen (der Processor beendet sie vorher). Sonst: keine Ausgabe.
    NoteOnResult noteOn (int key, int pitch, float vel, const Context& ctx, const Settings& s)
    {
        NoteOnResult r;
        if (key < 0 || key > 127 || pitch < 0 || pitch > 127 || active (key)) return r;
        vel = std::clamp (vel, 0.0f, 1.0f);
        const int mode = std::clamp (s.mode, 0, (int) NumInputModes - 1);
        if (mode == Original || mode == Combination)
        {
            const float v = mode == Original ? vel : vel * std::clamp (s.origVel, 0.0f, 1.0f);
            if (v > 0.0f) { r.orig = pitch; r.origVel = v; }
        }
        if (mode == Interpretation || mode == Combination)
        {
            const float v = mode == Interpretation ? vel : vel * std::clamp (s.genVel, 0.0f, 1.0f);
            if (v > 0.0f)
            {
                // die eigene Originalnote zählt als belegt (keine Dopplung im selben Anschlag)
                if (r.orig >= 0) ++sounding[(size_t) r.orig];
                const int g = choose (pitch, mode == Combination ? pitch : -1, ctx, s);
                if (r.orig >= 0) --sounding[(size_t) r.orig];
                if (g >= 0) { r.gen = g; r.genVel = v; }
            }
        }
        origOf[(size_t) key] = (int8_t) r.orig;
        genOf[(size_t) key] = (int8_t) r.gen;
        used[(size_t) key] = true;
        if (r.orig >= 0) ++sounding[(size_t) r.orig];
        if (r.gen >= 0) ++sounding[(size_t) r.gen];
        prevPlayed = pitch;
        if (r.gen >= 0) prevGen = r.gen;
        ++counter;
        return r;
    }

    // Phase B: wie noteOn, aber die erzeugte Note wählt ein externer Entscheider (Intelligente Engine).
    // choose (pitch, forbid, isBusy) -> Tonhöhe oder -1. Phase 1 (noteOn) bleibt unverändert.
    template <typename Chooser>
    NoteOnResult noteOnWith (int key, int pitch, float vel, const Settings& s, Chooser&& chooseFn)
    {
        NoteOnResult r;
        if (key < 0 || key > 127 || pitch < 0 || pitch > 127 || active (key)) return r;
        vel = std::clamp (vel, 0.0f, 1.0f);
        const int mode = std::clamp (s.mode, 0, (int) NumInputModes - 1);
        if (mode == Original || mode == Combination)
        {
            const float v = mode == Original ? vel : vel * std::clamp (s.origVel, 0.0f, 1.0f);
            if (v > 0.0f) { r.orig = pitch; r.origVel = v; }
        }
        if (mode == Interpretation || mode == Combination)
        {
            const float v = mode == Interpretation ? vel : vel * std::clamp (s.genVel, 0.0f, 1.0f);
            if (v > 0.0f)
            {
                if (r.orig >= 0) ++sounding[(size_t) r.orig];
                const auto busy = [this] (int p) { return p >= 0 && p < 128 && sounding[(size_t) p] > 0; };
                const int g = chooseFn (pitch, mode == Combination ? pitch : -1, busy);
                if (r.orig >= 0) --sounding[(size_t) r.orig];
                if (g >= 0 && g < 128) { r.gen = g; r.genVel = v; }
            }
        }
        origOf[(size_t) key] = (int8_t) r.orig;
        genOf[(size_t) key] = (int8_t) r.gen;
        used[(size_t) key] = true;
        if (r.orig >= 0) ++sounding[(size_t) r.orig];
        if (r.gen >= 0) ++sounding[(size_t) r.gen];
        prevPlayed = pitch;
        if (r.gen >= 0) prevGen = r.gen;
        ++counter;
        return r;
    }

    NoteOffResult noteOff (int key)
    {
        NoteOffResult r;
        if (key < 0 || key > 127) return r;
        r.orig = origOf[(size_t) key];
        r.gen = genOf[(size_t) key];
        if (r.orig >= 0 && sounding[(size_t) r.orig] > 0) --sounding[(size_t) r.orig];
        if (r.gen >= 0 && sounding[(size_t) r.gen] > 0) --sounding[(size_t) r.gen];
        origOf[(size_t) key] = genOf[(size_t) key] = -1;
        used[(size_t) key] = false;
        return r;
    }

    // Alles beenden: f (orig, gen) für jede gehaltene Taste, danach Rücksetzpunkt
    template <typename F> void releaseAll (F&& f)
    {
        for (int k = 0; k < 128; ++k)
            if (active (k)) { const auto r = noteOff (k); f (r.orig, r.gen); }
        reset();
    }

private:
    int choose (int played, int forbid, const Context& ctx, const Settings& s) const
    {
        const int shift = 12 * std::clamp (s.genOct, -2, 2);
        const int base = played + shift;
        // KOMBINATION: die zweite Stimme sucht ihren Platz um eine Terz über dem Original (Terz, Quarte, Quinte, Sexte)
        const int anchor = forbid >= 0 ? base + 4 : base;
        int best = -1;
        float bestSc = -1.0e9f;
        for (int d = -9; d <= 9; ++d)
        {
            const int n = anchor + d;
            if (n < 0 || n > 127 || sounding[(size_t) n] > 0 || n == forbid) continue;
            if (forbid >= 0 && std::abs (n - forbid) <= 2) continue;   // keine Prime/Sekunde zum Original
            float sc = rate ({ n, anchor, prevPlayed < 0 ? -1 : prevPlayed + (anchor - played), prevGen, forbid }, ctx);
            sc += 0.001f * unit01 (hash32 (s.seed * 2654435761u ^ (counter * 40503u + (uint32_t) n * 97u + 11u)));   // nur Gleichstand
            if (sc > bestSc) { bestSc = sc; best = n; }
        }
        return best;
    }

    std::array<int8_t, 128> origOf {}, genOf {};
    std::array<bool, 128> used {};
    std::array<uint8_t, 128> sounding {};
    int prevPlayed = -1, prevGen = -1;
    uint32_t counter = 0;
};
} // namespace psy::melody
