#pragma once
// Pattern (Lead-Sequenz) und Würfel-Generator – reines C++.
//
// Der Generator arbeitet nach der Methode "erst Rhythmus, dann Tonhöhe":
//  1. Eine kurze Phrase (z. B. 2 Beats = 8 Sechzehntel) wird aus Rhythmus-Zellen gebaut
//     (groß = eine Note pro Kick, dann mittel/groß gemischt, dann aufgeteilt, dann unregelmäßig,
//      dann "wie Sprache" mit Silben und Pausen).
//  2. Ein Abschluss am Phrasenende sorgt für Balance (Phrase "fällt nicht um").
//  3. Erst danach kommen Tonhöhen: Einzelton -> Oktaven -> Grundton/Quinte/Oktave -> freie Melodie.
#include "Theory.h"
#include <cmath>
#include <cstdint>
#include <sstream>
#include <string>
#include <vector>
#include <array>

namespace psy
{

struct Step
{
    bool on = false;
    int degree = 0;      // Skalen-Stufe relativ zum Grundton (bzw. zur gedrückten Taste)
    float velocity = 0.8f;
    float gate = 0.5f;   // Notenlänge in Steps (0.1 .. 16) – kann über mehrere Steps gehen
    bool legato = false; // Note läuft bis in die nächste Note (Slide bei Mono-Synths)
    bool locked = false; // beim Würfeln behalten
    int ratchet = 1;     // 1 = normal, 2..4 = Roll steigend, -2..-4 = Roll fallend (Note in schnelle Wiederholungen zerhackt)
    bool subSet = false;                 // eigene Velocity für jede kleine Roll-Note
    std::array<float, 4> sub { 0.8f, 0.8f, 0.8f, 0.8f };
    float prob = 1.0f;     // Phase 7: Play Probability (1 = spielt immer)
    float velVar = 0.0f;   // Phase 7: Velocity Variance (0 = feste Velocity)
    int trill = 0;         // Hitech-Glitch: Tonstufen-Versatz für jede zweite Roll-Note (Triller), 0 = aus
    int chroma = 0;        // 9.12.: Halbton-Versatz zur Skalenstufe (Tonhöhe ohne Skalenbindung), 0 = Skalenton
    bool manual = false;   // 9.12.: von Hand bearbeitete Velocity/Länge – hat Vorrang vor den Bassline-Ausgaberegeln
    bool hasChance() const { return prob < 0.999f || velVar > 0.001f; }
};

// Glide-Überlappung in Steps aus der Glide-Stärke (0..1). Aus (<= 0,001) = bisheriger Wert 0,3. Feiner steuerbar:
// 0,1 Steps (kaum Überlappung) bis 0,9 Steps (fast Bindebogen) – bei Stärke 0,25 genau der alte Wert.
constexpr double kGlideOverlapDefault = 0.3;
inline double glideOverlapFor (float strength)
{
    if (strength <= 0.001f) return kGlideOverlapDefault;
    return 0.1 + 0.8 * (double) std::clamp (strength, 0.0f, 1.0f);
}

struct Pattern
{
    std::vector<Step> steps = std::vector<Step> (16);
    double glideOverlap = kGlideOverlapDefault;   // Ausgabe-Einstellung (wird nicht gespeichert, siehe outputPattern)

    int length() const { return (int) steps.size(); }

    // Abstand (in Steps) bis zur nächsten Note, zyklisch
    int distanceToNextNote (int i) const
    {
        const int len = length();
        for (int k = 1; k <= len; ++k)
            if (steps[(size_t) ((i + k) % len)].on) return k;
        return len;
    }

    // Überlappt diese Note in die nächste? (Glide oder von Hand länger gezogen)
    bool overlapsNext (int i) const
    {
        const auto& s = steps[(size_t) i];
        return s.legato || (double) s.gate >= distanceToNextNote (i) - 0.02;
    }

    // tatsächlich gespielte Länge in Steps.
    // Glide-Noten überlappen deutlich in die nächste Note (damit Mono/Legato-Synths wirklich gleiten),
    // von Hand über die nächste Note gezogene Noten behalten ihre Länge (Überlappung erlaubt).
    double playedLength (int i) const
    {
        const auto& s = steps[(size_t) i];
        const double dist = distanceToNextNote (i);
        if (s.legato)
        {
            double ov = glideOverlap;
            if (ov > kGlideOverlapDefault)   // lange Überlappung nie über das Ende der nächsten Note hinaus
                ov = std::min (ov, std::max (kGlideOverlapDefault, 0.9 * (double) steps[(size_t) ((i + (int) dist) % length())].gate));
            return std::max ((double) s.gate, dist + ov);
        }
        if ((double) s.gate >= dist - 0.02) return (double) s.gate;
        return std::max (0.05, (double) s.gate);
    }

    // Länge mit dem Notenlängen-Regler – überlappende (Glide-)Noten werden NICHT gekürzt
    double lengthWithFactor (int i, double factor) const
    {
        return overlapsNext (i) ? playedLength (i) : playedLength (i) * factor;
    }

    std::string serialise() const
    {
        // v4 (Wahrscheinlichkeit, Velocity-Streuung) nur, wenn eine Note sie nutzt – sonst exakt das bisherige v3
        bool v4 = false, v5 = false, v6 = false;
        for (auto& s : steps) { v4 = v4 || s.hasChance(); v5 = v5 || s.trill != 0; v6 = v6 || s.chroma != 0 || s.manual; }
        v5 = v5 || v6;   // v6 (Halbton, Handbearbeitung) nur, wenn eine Note es nutzt
        v4 = v4 || v5;   // v5 (Triller) nur, wenn eine Note ihn nutzt
        std::ostringstream o;
        o << (v6 ? "v6 " : v5 ? "v5 " : v4 ? "v4 " : "v3 ") << steps.size();
        for (auto& s : steps)
        {
            o << ' ' << (int) s.on << ' ' << s.degree << ' ' << s.velocity << ' ' << s.gate << ' '
              << (int) s.legato << ' ' << (int) s.locked << ' ' << s.ratchet << ' ' << (int) s.subSet
              << ' ' << s.sub[0] << ' ' << s.sub[1] << ' ' << s.sub[2] << ' ' << s.sub[3];
            if (v4) o << ' ' << s.prob << ' ' << s.velVar;
            if (v5) o << ' ' << s.trill;
            if (v6) o << ' ' << s.chroma << ' ' << (int) s.manual;
        }
        return o.str();
    }

    static bool deserialise (const std::string& str, Pattern& out)
    {
        std::istringstream in (str);
        size_t n = 0;
        bool v2 = false, v3 = false, v4 = false, v5 = false, v6 = false;
        if (str.rfind ("v2 ", 0) == 0) { std::string tag; in >> tag; v2 = true; }
        if (str.rfind ("v3 ", 0) == 0) { std::string tag; in >> tag; v2 = v3 = true; }
        if (str.rfind ("v4 ", 0) == 0) { std::string tag; in >> tag; v2 = v3 = v4 = true; }
        if (str.rfind ("v5 ", 0) == 0) { std::string tag; in >> tag; v2 = v3 = v4 = v5 = true; }
        if (str.rfind ("v6 ", 0) == 0) { std::string tag; in >> tag; v2 = v3 = v4 = v5 = v6 = true; }
        if (! (in >> n) || n == 0 || n > 256) return false;
        Pattern p;
        p.steps.assign (n, {});
        for (auto& s : p.steps)
        {
            int on, lg, lk;
            if (! (in >> on >> s.degree >> s.velocity >> s.gate >> lg >> lk)) return false;
            s.on = on != 0; s.legato = lg != 0; s.locked = lk != 0;
            if (v2 && ! (in >> s.ratchet)) return false;
            s.ratchet = s.ratchet <= -2 ? std::max (s.ratchet, -4) : std::clamp (s.ratchet, 1, 4);
            if (v3)
            {
                int ss = 0;
                if (! (in >> ss >> s.sub[0] >> s.sub[1] >> s.sub[2] >> s.sub[3])) return false;
                s.subSet = ss != 0;
            }
            if (v4)
            {
                if (! (in >> s.prob >> s.velVar)) return false;
                s.prob = std::clamp (s.prob, 0.0f, 1.0f); s.velVar = std::clamp (s.velVar, 0.0f, 1.0f);
            }
            if (v5 && ! (in >> s.trill)) return false;
            if (v6)
            {
                int man = 0;
                if (! (in >> s.chroma >> man)) return false;
                s.chroma = std::clamp (s.chroma, -11, 11); s.manual = man != 0;
            }
        }
        out = p;
        return true;
    }
};

// 15.12.: Gesperrte Noten beim Würfeln/Neu-Erzeugen exakt behalten (Lead, Bassline, Regler, Tauschen, Variation).
// Neue Noten, die in eine gesperrte Note hineinragen oder in ihr starten, werden gekürzt bzw. entfernt.
inline void keepLockedNotes (const Pattern& from, Pattern& to)
{
    const int n = std::min (from.length(), to.length());
    bool any = false;
    for (int i = 0; i < n; ++i) any = any || from.steps[(size_t) i].locked;
    if (! any) return;
    for (int i = 0; i < n; ++i)
    {
        const auto& L = from.steps[(size_t) i];
        if (! L.locked || ! L.on) continue;
        // neue Noten innerhalb der gesperrten Note entfernen
        const int span = std::max (1, (int) std::ceil (L.gate - 1e-4f));
        for (int k = i + 1; k < std::min (n, i + span); ++k)
            if (! from.steps[(size_t) k].locked) to.steps[(size_t) k].on = false;
        // neue Note davor, die in die gesperrte hineinragt, kürzen
        for (int j = i - 1; j >= 0; --j)
        {
            if (from.steps[(size_t) j].locked) break;
            auto& t = to.steps[(size_t) j];
            if (! t.on) continue;
            if (t.gate > (float) (i - j) - 0.05f) { t.gate = std::max (0.1f, (float) (i - j) - 0.05f); t.legato = false; }
            break;
        }
    }
    for (int i = 0; i < n; ++i)
        if (from.steps[(size_t) i].locked) to.steps[(size_t) i] = from.steps[(size_t) i];
}

enum class Structure { Free = 0, Repeat, CallResponse, Mutate };
inline const std::vector<const char*>& structureNames()
{
    static const std::vector<const char*> n = { "Frei", "Wiederholen (A A)", "Frage-Antwort (A B)", "Variation (A A')" };
    return n;
}

enum class RhythmMode { Cells = 0, RandomSteps, RollingBass, FastMelody };
inline const std::vector<const char*>& rhythmModeNames()
{
    static const std::vector<const char*> n = { "Rhythmus-Zellen", "Zufall pro Step", "Rolling Bass + Melodie", "Schnelle Melodie" };
    return n;
}

// Kategorien (Obermenü im Generator)
enum class Category { Lead = 0, Bassline, FastMelody };
inline const std::vector<const char*>& categoryNames()
{
    static const std::vector<const char*> n = { "LEAD", "BASSLINE", "SCHNELLE MELODIE" };
    return n;
}

inline const std::vector<const char*>& contourNames()
{
    static const std::vector<const char*> n = { "Aufwärts", "Abwärts", "Welle", "Zufall", "Pendel" };
    return n;
}

enum class ToneMode { Single = 0, Octaves, RootFifthOctave, Melody };
inline const std::vector<const char*>& toneModeNames()
{
    static const std::vector<const char*> n = { "Ein Ton (straight)", "Oktaven", "Grundton-Quinte-Oktave", "Melodie (Skala)" };
    return n;
}

inline const std::vector<const char*>& rollStyleNames()
{
    static const std::vector<const char*> n = { "K-B-B-B (3 pro Beat)", "K-.-B-B (2 pro Beat)", "K-.-B-. (Offbeat)" };
    return n;
}

inline const std::vector<const char*>& fillTypeNames()
{
    static const std::vector<const char*> n = { "Aus", "Zufall (jedes Würfeln anders)", "Absteigend (5-4-3)", "Aufsteigend (3-4-5)",
                                                "Oktav-Wechsel", "Pendel (Spannung)", "Leitton (7 → 1)", "Quint-Fall",
                                                "Dreiklang abwärts",
                                                "Melodisch", "Rhythmisch", "Steigend", "Fallend", "Oktavsprünge", "Rolls", "Stop-and-Go" };   // ab 9: neue Fill-Logik (core/BassFill.h)
    return n;
}
inline const std::vector<const char*>& fillWhereNames()
{
    static const std::vector<const char*> n = { "Am Ende", "Alle 2 Takte", "Jeder Takt" };
    return n;
}

inline const std::vector<const char*>& complexityNames()
{
    static const std::vector<const char*> n = { "1 - Jeder Kick", "2 - Groß + Mittel", "3 - Aufgeteilt",
                                                "4 - Unregelmäßig", "5 - Wie Sprache" };
    return n;
}

struct GeneratorSettings
{
    int length = 16;          // Steps gesamt
    RhythmMode rhythm = RhythmMode::Cells;
    int complexity = 3;       // 1..5 (Rhythmus-Zellen)
    int phraseSteps = 8;      // 4 / 8 / 16  (8 = 2 Beats wie im Video)
    bool phraseEnding = true; // Abschluss am Phrasenende (Balance)
    float staccato = 0.35f;   // 0 = Noten füllen ihre Zelle, 1 = sehr kurz
    float density = 0.75f;    // nur "Zufall pro Step"
    ToneMode tone = ToneMode::Octaves;
    int rangeOctaves = 1;     // 1..4  Tonumfang
    int lowestOctave = 0;     // -2..+2 Verschiebung (in Oktaven)
    float jumpiness = 0.3f;   // Oktaven-/Sprung-Häufigkeit: 0 = flach, 1 = wild
    float tonicPull = 0.4f;   // 0..1 Downbeats bleiben auf dem Grundton ("Anker")
    float velRandom = 0.3f;   // 0..1
    float accent = 0.3f;      // 0..1
    float gateRandom = 0.15f; // 0..1
    float legato = 0.0f;      // 0..1 Anteil Legato/Slide
    Structure structure = Structure::Repeat;
    // Rolling Bass + Melodie
    int rollStyle = 0;        // 0 = K-B-B-B, 1 = K-.-B-B, 2 = Offbeat
    float tension = 0.5f;     // 0..1 Anteil Spannungstöne (z. B. kleine Sekunde) vor der Rückkehr zum Grundton
    bool evolve = true;       // erst statisch, dann mehr Bewegung über die Takte
    int fillType = 1;         // 0 = aus, 1 = Zufall, 2.. = feste Variante (siehe fillTypeNames)
    int fillBeats = 3;        // 1..3 Beats lang
    int fillWhere = 0;        // 0 = am Ende, 1 = alle 2 Takte, 2 = jeder Takt
    // Schnelle Melodie
    int motifLen = 4;         // 2..8 Töne im Motiv
    int contour = 0;          // Richtung, in die das Motiv wandert (contourNames)
};

class Generator
{
public:
    explicit Generator (uint32_t seed = 1) : rng (seed) {}
    void setSeed (uint32_t s) { rng.seed (s); }

    Pattern generate (const GeneratorSettings& g, int scaleSize, const Pattern* previous = nullptr)
    {
        if (g.rhythm == RhythmMode::FastMelody)
        {
            Pattern f = makeFast (g, std::max (1, scaleSize));
            if (previous != nullptr) keepLocked (*previous, f);
            return f;
        }
        Pattern p = makeRhythm (g);
        assignPitches (g, scaleSize, p);
        applyPitchStructure (g, scaleSize, p);
        if (previous != nullptr) keepLocked (*previous, p);
        return p;
    }

    // Nur Rhythmus neu würfeln – vorhandene Töne werden der Reihe nach weiterverwendet
    Pattern rerollRhythm (const GeneratorSettings& g, const Pattern& src)
    {
        std::vector<int> degrees;
        for (auto& s : src.steps) if (s.on) degrees.push_back (s.degree);
        if (degrees.empty()) degrees.push_back (0);

        GeneratorSettings g2 = g; g2.length = src.length();
        Pattern p = makeRhythm (g2);
        size_t k = 0;
        for (auto& s : p.steps) if (s.on) s.degree = degrees[k++ % degrees.size()];
        keepLocked (src, p);
        return p;
    }

    // Nur Töne neu würfeln, Rhythmus behalten
    Pattern rerollNotes (const GeneratorSettings& g, int scaleSize, const Pattern& src)
    {
        if (g.rhythm == RhythmMode::FastMelody)
        {
            // neue Motiv-Töne, alter Rhythmus
            GeneratorSettings g2 = g; g2.length = src.length();
            Pattern f = makeFast (g2, std::max (1, scaleSize));
            std::vector<int> degrees;
            for (auto& s : f.steps) if (s.on) degrees.push_back (s.degree);
            Pattern p = src;
            size_t k = 0;
            if (! degrees.empty())
                for (auto& s : p.steps) if (s.on && ! s.locked) s.degree = degrees[k++ % degrees.size()];
            return p;
        }
        Pattern p = src;
        assignPitches (g, scaleSize, p);
        applyPitchStructure (g, scaleSize, p);
        keepLocked (src, p);
        return p;
    }

private:
    std::mt19937 rng;

    float uni() { return std::uniform_real_distribution<float> (0.0f, 1.0f) (rng); }
    bool chance (float p) { return uni() < p; }
    int randInt (int lo, int hi) { return std::uniform_int_distribution<int> (lo, hi) (rng); }

    static void keepLocked (const Pattern& from, Pattern& to)
    {
        for (int i = 0; i < to.length() && i < from.length(); ++i)
            if (from.steps[(size_t) i].locked)
                to.steps[(size_t) i] = from.steps[(size_t) i];
    }

    // ---------------- Rhythmus ----------------
    // Eine Zelle = Folge von Slot-Längen in Sechzehnteln, negativ = Pause.
    using Cell = std::vector<int>;

    std::vector<Cell> cellsFor (int complexity) const
    {
        std::vector<Cell> c;
        // 1: jeder Kick eine große Note
        c.push_back ({ 4 });
        if (complexity >= 2) { c.push_back ({ 2, 2 }); c.push_back ({ 3, 1 }); c.push_back ({ 4 }); }
        if (complexity >= 3) { c.push_back ({ 1, 3 }); c.push_back ({ 2, 1, 1 }); c.push_back ({ 1, 1, 2 });
                               c.push_back ({ 1, 2, 1 }); c.push_back ({ 3, 1 }); }
        if (complexity >= 4) { c.push_back ({ 3, 3, 2 }); c.push_back ({ 1, 2, 3, 2 }); c.push_back ({ 2, 3, 3 });
                               c.push_back ({ 1, -1, 2 }); c.push_back ({ 3, -1 }); c.push_back ({ 1, 3, 1, 3 }); }
        if (complexity >= 5) { c.push_back ({ 1, 1, 2, 1, 3 }); c.push_back ({ 3, 1, 1, 1, 2 });
                               c.push_back ({ 1, 1, 1, 1 }); c.push_back ({ -1, 1, 1, 1 });
                               c.push_back ({ 2, -1, 1, 1, 1, 2 }); c.push_back ({ 1, 1, -2 }); }
        return c;
    }

    // Baut eine Phrase der Länge len (in Sechzehnteln) als Liste von Slots
    std::vector<int> makePhraseSlots (const GeneratorSettings& g, int len)
    {
        const auto cells = cellsFor (std::clamp (g.complexity, 1, 5));
        std::vector<int> slots;
        int pos = 0;
        int guard = 0;
        while (pos < len && guard++ < 200)
        {
            const int remaining = len - pos;
            std::vector<const Cell*> fitting;
            for (auto& c : cells)
            {
                int sum = 0; for (int v : c) sum += std::abs (v);
                if (sum > remaining) continue;
                if (pos == 0 && c.front() < 0) continue;  // Phrase beginnt immer mit einer Note
                fitting.push_back (&c);
            }
            if (fitting.empty()) { slots.push_back (remaining); break; }
            const Cell& chosen = *fitting[(size_t) randInt (0, (int) fitting.size() - 1)];
            for (int v : chosen) { slots.push_back (v); pos += std::abs (v); }
        }

        // Abschluss: das Ende mit zwei kurzen Noten "schließen" (Balance)
        if (g.phraseEnding && len >= 4 && g.complexity >= 2 && chance (0.75f))
        {
            int total = 0; for (int v : slots) total += std::abs (v);
            // letzte 2 Sechzehntel durch 1 + 1 ersetzen
            int cut = 2;
            while (cut > 0 && ! slots.empty())
            {
                int& last = slots.back();
                const int a = std::abs (last);
                if (a <= cut) { cut -= a; slots.pop_back(); }
                else { last = (last < 0 ? -(a - cut) : a - cut); cut = 0; }
            }
            slots.push_back (1); slots.push_back (1);
            (void) total;
        }
        return slots;
    }

    void slotsToSteps (const GeneratorSettings& g, const std::vector<int>& slots, Pattern& p, int offset)
    {
        int pos = offset;
        for (int v : slots)
        {
            const int a = std::abs (v);
            if (v > 0 && pos < p.length())
            {
                auto& s = p.steps[(size_t) pos];
                s.on = true;
                // Länge: lange Zellen klingen lang, Staccato kürzt
                double len = a >= 2 ? a * (1.0 - 0.45 * g.staccato) : 1.0 - 0.6 * g.staccato;
                len *= 1.0 + (uni() * 2.0 - 1.0) * g.gateRandom * 0.3;
                s.gate = (float) std::clamp (len, 0.15, (double) a);
                s.legato = chance (g.legato);
                s.velocity = velocityFor (g, pos);
            }
            pos += a;
        }
    }

    float velocityFor (const GeneratorSettings& g, int pos)
    {
        float vel = 0.78f - g.velRandom * 0.2f + g.velRandom * 0.4f * uni();
        if (pos % 4 == 0 && chance (0.3f + g.accent * 0.7f)) vel = std::max (vel, 0.95f);
        return std::clamp (vel, 0.1f, 1.0f);
    }

    // ---------------- Schnelle Melodie ----------------
    // Ein kurzes Motiv (2..8 Töne) läuft im 1/16- bzw. 1/32-Raster und wandert durch die Skala
    // (aufwärts, abwärts, Welle …). Am Phrasenende optional ein Spannungston, danach zurück zum Grundton.
    std::vector<int> makeMotif (const GeneratorSettings& g)
    {
        const int len = std::clamp (g.motifLen, 2, 8);
        const float j = std::clamp (g.jumpiness, 0.0f, 1.0f);
        std::vector<int> m { 0 };
        int d = 0;
        for (int k = 1; k < len; ++k)
        {
            const float r = uni();
            int step = r < 0.3f ? 1 : r < 0.55f ? -1 : r < 0.7f ? 2 : r < 0.8f ? -2 : r < 0.9f ? 0 : (chance (0.5f) ? 3 : 4);
            if (chance (j * 0.3f)) step += (chance (0.5f) ? 4 : -3);   // gelegentlich größere Sprünge
            d = std::clamp (d + step, -3, 6);
            m.push_back (d);
        }
        return m;
    }

    int contourShift (int contour, int rep, const std::vector<int>& randomShifts) const
    {
        switch (contour)
        {
            case 0: return rep;                                       // Aufwärts
            case 1: return -rep;                                      // Abwärts
            case 2: { static const int w[] = { 0, 2, 1, 3, 2, 1 }; return w[rep % 6]; }  // Welle
            case 3: return randomShifts[(size_t) rep % randomShifts.size()];              // Zufall
            case 4: return (rep % 2 == 0) ? 0 : 2;                    // Pendel zwischen zwei Lagen
            default: return 0;
        }
    }

    std::vector<Step> makeFastPhrase (const GeneratorSettings& g, int n, int phrase, const std::vector<int>& motif,
                                      bool answer)
    {
        const int lo = g.lowestOctave * n;
        const int hi = lo + std::clamp (g.rangeOctaves, 1, 4) * n;
        const float j = std::clamp (g.jumpiness, 0.0f, 1.0f);
        std::vector<int> randomShifts;
        for (int k = 0; k < 8; ++k) randomShifts.push_back (randInt (-2, 3));

        std::vector<Step> out ((size_t) phrase);
        const int mlen = (int) motif.size();
        for (int i = 0; i < phrase; ++i)
        {
            auto& s = out[(size_t) i];
            const int rep = i / mlen;
            int d = lo + contourShift (g.contour, rep, randomShifts) + motif[(size_t) (i % mlen)];
            if (i > 0 && chance (j * 0.15f)) d += n;                   // Oktav-Spitzen
            // Umfang Okt. >= 2 (9.12.): gelegentliche höhere Spitzen, die Melodie bleibt überwiegend unten.
            // „Sprünge“ bestimmt, wie oft; der Umfang, wie weit nach oben. Umfang 1 = exakt wie bisher (kein Zufall verbraucht).
            if (g.rangeOctaves >= 2 && i > 0 && chance (0.03f + 0.25f * j)) d += n * randInt (1, std::clamp (g.rangeOctaves, 1, 4) - 1);
            while (d > hi) d -= n;
            while (d < lo) d += n;

            s.on = (i == 0) || ! chance ((1.0f - g.density) * 0.6f);
            s.degree = (i == 0) ? lo : d;
            s.gate = (float) std::clamp (0.95 - 0.7 * g.staccato + (uni() * 2.0 - 1.0) * g.gateRandom * 0.2, 0.15, 1.0);
            s.velocity = velocityFor (g, i);
            s.legato = chance (g.legato);
        }
        // Spannung am Phrasenende: die letzten zwei Noten einen Skalenschritt höher – bzw. Antwort endet zuhause
        if (phrase >= 4)
        {
            for (int i = phrase - 2; i < phrase; ++i)
            {
                auto& s = out[(size_t) i];
                if (! s.on) continue;
                if (answer) s.degree = (i == phrase - 1) ? lo : s.degree;
                else if (chance (0.3f + 0.6f * g.tension)) s.degree = std::min (hi, s.degree + 1);
            }
        }
        return out;
    }

    Pattern makeFast (const GeneratorSettings& g, int n)
    {
        const int len = std::clamp (g.length, 1, 128);
        const int phrase = std::clamp (g.phraseSteps, 4, len);
        Pattern p;
        p.steps.assign ((size_t) len, {});

        auto motifA = makeMotif (g);
        auto phraseA = makeFastPhrase (g, n, phrase, motifA, false);
        auto phraseB = makeFastPhrase (g, n, phrase, makeMotif (g), true);

        int idx = 0;
        for (int start = 0; start < len; start += phrase, ++idx)
        {
            std::vector<Step> ph;
            switch (g.structure)
            {
                case Structure::Free:         ph = idx == 0 ? phraseA : makeFastPhrase (g, n, phrase, makeMotif (g), idx % 2 == 1); break;
                case Structure::Repeat:       ph = phraseA; break;
                case Structure::CallResponse: ph = (idx % 2 == 0) ? phraseA : phraseB; break;
                case Structure::Mutate:
                    ph = phraseA;
                    if (idx % 2 == 1)
                        for (auto& s : ph) if (s.on && chance (0.25f)) s.degree += chance (0.5f) ? 1 : -1;
                    break;
            }
            for (int i = 0; i < phrase && start + i < len; ++i)
                p.steps[(size_t) (start + i)] = ph[(size_t) i];
        }
        return p;
    }

    Pattern makeRhythm (const GeneratorSettings& g)
    {
        if (g.rhythm == RhythmMode::FastMelody)
            return makeFast (g, 7);
        const int len = std::clamp (g.length, 1, 128);
        Pattern p;
        p.steps.assign ((size_t) len, {});

        if (g.rhythm == RhythmMode::RollingBass)
        {
            static const int offs[3][3] = { { 1, 2, 3 }, { 2, 3, -1 }, { 2, -1, -1 } };
            const int style = std::clamp (g.rollStyle, 0, 2);
            for (int beat = 0; beat * 4 < len; ++beat)
                for (int k = 0; k < 3; ++k)
                {
                    const int o = offs[style][k];
                    const int i = beat * 4 + o;
                    if (o < 0 || i >= len) continue;
                    auto& s = p.steps[(size_t) i];
                    s.on = true;
                    s.gate = (float) std::clamp (0.85 - 0.5 * g.staccato + (uni() * 2 - 1) * g.gateRandom * 0.2, 0.2, 0.95);
                    s.velocity = std::clamp (0.85f - g.velRandom * 0.15f + g.velRandom * 0.3f * uni(), 0.1f, 1.0f);
                    s.legato = false;
                }
            return p;
        }

        if (g.rhythm == RhythmMode::RandomSteps)
        {
            for (int i = 0; i < len; ++i)
            {
                float d = g.density + (i % 4 == 0 ? 0.15f : 0.0f);
                if (i == 0 || chance (d))
                {
                    auto& s = p.steps[(size_t) i];
                    s.on = true;
                    s.gate = (float) std::clamp (1.0 - 0.6 * g.staccato + (uni() * 2 - 1) * g.gateRandom * 0.3, 0.15, 1.0);
                    s.legato = chance (g.legato);
                    s.velocity = velocityFor (g, i);
                }
            }
            return p;
        }

        const int phrase = std::clamp (g.phraseSteps, 2, len);
        std::vector<int> a = makePhraseSlots (g, phrase);
        std::vector<int> b = makePhraseSlots (g, phrase);

        int phraseIndex = 0;
        for (int start = 0; start < len; start += phrase, ++phraseIndex)
        {
            const int thisLen = std::min (phrase, len - start);
            std::vector<int> slots;
            switch (g.structure)
            {
                case Structure::Free:         slots = phraseIndex == 0 ? a : makePhraseSlots (g, phrase); break;
                case Structure::Repeat:       slots = a; break;
                case Structure::CallResponse: slots = (phraseIndex % 2 == 0) ? a : b; break;
                case Structure::Mutate:
                    slots = a;
                    if (phraseIndex % 2 == 1) mutate (slots);
                    break;
            }
            if (thisLen < phrase) slots = makePhraseSlots (g, thisLen);
            slotsToSteps (g, slots, p, start);
        }
        if (! p.steps[0].on) { p.steps[0].on = true; p.steps[0].gate = 1.0f; p.steps[0].velocity = 0.9f; }
        return p;
    }

    // Variation: eine Note aufteilen oder zwei zusammenfassen
    void mutate (std::vector<int>& slots)
    {
        if (slots.size() < 2) return;
        const int i = randInt (0, (int) slots.size() - 2);
        if (slots[(size_t) i] >= 2 && chance (0.6f))
        {
            const int a = slots[(size_t) i];
            const int first = randInt (1, a - 1);
            slots[(size_t) i] = first;
            slots.insert (slots.begin() + i + 1, a - first);
        }
        else if (slots[(size_t) i] > 0 && slots[(size_t) i + 1] > 0)
        {
            slots[(size_t) i] += slots[(size_t) i + 1];
            slots.erase (slots.begin() + i + 1);
        }
    }

    // Phrasen-Struktur auch auf die Töne anwenden (A A / A B / A A')
    void applyPitchStructure (const GeneratorSettings& g, int scaleSize, Pattern& p)
    {
        if (g.rhythm != RhythmMode::Cells || g.structure == Structure::Free) return;  // Rolling Bass hat eigene Entwicklung
        const int phrase = std::clamp (g.phraseSteps, 2, p.length());
        const int n = std::max (1, scaleSize);
        for (int i = phrase; i < p.length(); ++i)
        {
            auto& s = p.steps[(size_t) i];
            if (! s.on || s.locked) continue;
            const int phraseIndex = i / phrase;
            const auto& a = p.steps[(size_t) (i % phrase)];
            switch (g.structure)
            {
                case Structure::Repeat:
                    if (a.on) s.degree = a.degree;
                    break;
                case Structure::Mutate:
                    if (a.on && ! (phraseIndex % 2 == 1 && chance (0.25f))) s.degree = a.degree;
                    break;
                case Structure::CallResponse:
                {
                    // B-Phrasen behalten eigene Töne; jede 2. Phrase (Antwort) endet auf dem Grundton
                    const bool lastNoteOfPhrase = [&] {
                        for (int k = i + 1; k < (phraseIndex + 1) * phrase && k < p.length(); ++k)
                            if (p.steps[(size_t) k].on) return false;
                        return true; }();
                    if (phraseIndex % 2 == 1 && lastNoteOfPhrase)
                        s.degree = g.lowestOctave * n;
                    else if (phraseIndex % 2 == 0 && a.on)
                        s.degree = a.degree;
                    break;
                }
                case Structure::Free: break;
            }
        }
    }

    // ---------------- Tonhöhen ----------------
    static int fifthDegree (int n)
    {
        // Stufe, die am nächsten an 7 Halbtönen liegt – bei 7-Ton-Skalen meist Stufe 4
        return n >= 5 ? (n == 5 ? 3 : 4) : std::max (1, n - 1);
    }

    // Rolling Bass: untere Schicht = Grundton, obere Schicht = Melodie mit Spannung & Auflösung
    void assignRollingPitches (const GeneratorSettings& g, int n, Pattern& p)
    {
        const int lo = g.lowestOctave * n;
        const int top = std::clamp (g.rangeOctaves, 1, 4);
        const int bars = std::max (1, p.length() / 16);
        const int f = fifthDegree (n);
        int lastUpperIdx = -1;

        for (int i = 0; i < p.length(); ++i)
        {
            auto& s = p.steps[(size_t) i];
            if (! s.on || s.locked) continue;
            s.degree = lo;

            // erste Bassnote nach der Kick bleibt immer auf dem Grundton
            bool firstOfBeat = true;
            int notesInBeat = 0;
            for (int k = (i / 4) * 4; k < (i / 4) * 4 + 4 && k < p.length(); ++k) if (p.steps[(size_t) k].on) ++notesInBeat;
            for (int k = (i / 4) * 4; k < i; ++k) if (p.steps[(size_t) k].on) { firstOfBeat = false; break; }
            if (notesInBeat == 1) firstOfBeat = ((i / 4) % 2 == 0);   // Offbeat-Stil: Beat 2 und 4 dürfen hoch
            if (firstOfBeat) continue;
            if (i < 4) continue; // Takt beginnt zuhause

            const int bar = i / 16;
            const float evolveFactor = g.evolve ? (float) (bar + 1) / (float) bars : 1.0f;
            const float upperProb = (0.08f + 0.5f * g.jumpiness) * evolveFactor;
            if (! chance (upperProb)) continue;

            // Ungerade Takte (2, 4) = Spannung, gerade = Zuhause
            const bool tensionBar = (bar % 2 == 1);
            const int oct = lo + n * randInt (1, top);
            int d;
            if (tensionBar && chance (0.35f + 0.6f * g.tension))
                d = chance (0.7f) ? oct + 1 : oct - 1;           // Halbton/Ton über bzw. Leitton unter dem Grundton
            else
            {
                const int homes[] = { oct, oct, oct + f, oct + 2 };
                d = homes[randInt (0, 3)];
            }
            s.degree = d;
            lastUpperIdx = i;
        }
        // Auflösung: die letzte obere Note geht nach Hause (Grundton eine Oktave höher)
        if (lastUpperIdx >= 0 && ! p.steps[(size_t) lastUpperIdx].locked)
            p.steps[(size_t) lastUpperIdx].degree = lo + n;

        applyBassFills (g, n, lo, p);

        // Glide: Noten, nach denen sich die Tonhöhe ändert, gleiten in die nächste (Slide bei Mono-Synths)
        if (g.legato > 0.0f)
            for (int i = 0; i < p.length(); ++i)
            {
                auto& s = p.steps[(size_t) i];
                if (! s.on || s.locked) continue;
                const int nx = (i + p.distanceToNextNote (i)) % p.length();
                if (p.steps[(size_t) nx].degree != s.degree && chance (g.legato)) s.legato = true;
            }
    }

    // Stufe für eine Note im Fill (relativ zu lo). b = Beat im Fill, k = Note im Beat
    static int fillDegree (int type, int b, int k, int beats, int n)
    {
        const int top = std::min (4, n - 1);
        switch (type)
        {
            case 2: return std::max (0, std::min (top, beats + 1) - b);             // absteigend, z. B. 4-3-2
            case 3: return std::min (top, top - beats + 1 + b);                      // aufsteigend, endet auf der Quinte
            case 4: return (k % 2 == 0) ? 0 : n;                                     // Grundton / Oktave im Wechsel
            case 5: return (k % 2 == 0) ? 1 : 0;                                     // Pendel: Sekunde – Grundton
            case 6: return (b == beats - 1) ? -1 : (k % 2 == 0 ? 0 : -1);           // Leitton unter dem Grundton
            case 7: return (b % 2 == 0) ? top : top - n;                             // Quinte oben / Quinte unten
            case 8: { const int arp[3] = { top, std::min (2, top), 0 }; return arp[k % 3]; } // Dreiklang abwärts
            default: return 0;
        }
    }

    void applyBassFills (const GeneratorSettings& g, int n, int lo, Pattern& p)
    {
        if (g.fillType <= 0 || g.fillType >= 9 || p.length() < 8) return;   // >= 9: neue Fill-Logik (BassFill.h, im Processor)
        const int bars = std::max (1, p.length() / 16);
        const int every = g.fillWhere == 2 ? 1 : g.fillWhere == 1 ? 2 : bars;

        for (int bar = every - 1; bar < bars; bar += every)
        {
            int type = g.fillType;
            int beats = std::clamp (g.fillBeats, 1, 3);
            if (type == 1) { type = randInt (2, 8); beats = randInt (1, 3); }   // Zufall: Variante und Länge würfeln
            const bool isLastBar = (bar == bars - 1);
            if (! isLastBar && beats > 2) beats = 2;                             // Zwischen-Fills kürzer halten

            const int barEndBeat = std::min ((bar + 1) * 4, p.length() / 4);   // erster Beat nach dem Takt
            for (int b = 0; b < beats; ++b)
            {
                const int beat = barEndBeat - beats + b;
                if (beat < 1) continue;
                int k = 0;
                for (int i = beat * 4; i < beat * 4 + 4 && i < p.length(); ++i)
                {
                    auto& s = p.steps[(size_t) i];
                    if (! s.on || s.locked) continue;
                    s.degree = lo + fillDegree (type, b, k++, beats, n);
                }
            }
        }
    }

    void assignPitches (const GeneratorSettings& g, int scaleSize, Pattern& p)
    {
        const int n = std::max (1, scaleSize);
        if (g.rhythm == RhythmMode::RollingBass) { assignRollingPitches (g, n, p); return; }
        const int lo = g.lowestOctave * n;
        const int hi = lo + std::clamp (g.rangeOctaves, 1, 4) * n;
        const float j = std::clamp (g.jumpiness, 0.0f, 1.0f);
        int cur = lo;

        for (int i = 0; i < p.length(); ++i)
        {
            auto& s = p.steps[(size_t) i];
            if (! s.on || s.locked) { if (s.on) cur = s.degree; continue; }

            const bool anchor = (i % 4 == 0) && chance (0.3f + 0.7f * g.tonicPull);
            int d = lo;
            switch (g.tone)
            {
                case ToneMode::Single:
                    d = lo;
                    break;
                case ToneMode::Octaves:
                {
                    if (anchor) { d = lo; break; }
                    const int maxOct = std::clamp (g.rangeOctaves, 1, 4);
                    d = lo;
                    if (chance (0.15f + 0.6f * j)) d = lo + n * randInt (1, maxOct);
                    break;
                }
                case ToneMode::RootFifthOctave:
                {
                    if (anchor) { d = lo; break; }
                    const int f = fifthDegree (n);
                    std::vector<int> options = { lo, lo, lo + f };
                    for (int o = 1; o <= std::clamp (g.rangeOctaves, 1, 4); ++o)
                    {
                        options.push_back (lo + o * n);
                        if (chance (j)) options.push_back (lo + o * n + f);
                    }
                    d = options[(size_t) randInt (0, (int) options.size() - 1)];
                    break;
                }
                case ToneMode::Melody:
                    d = anchor ? nearestOf (cur, n, { 0, 2, 4 }) : nextDegree (j, cur, lo, hi, n);
                    break;
            }
            s.degree = std::clamp (d, lo, hi + (g.tone == ToneMode::RootFifthOctave ? fifthDegree (n) : 0));
            cur = s.degree;
        }
    }

    static int nearestOf (int degree, int n, std::initializer_list<int> targets)
    {
        int best = degree, bestDist = 1000;
        const int oct = floorDiv (degree, n);
        for (int o = oct - 1; o <= oct + 1; ++o)
            for (int t : targets)
            {
                const int d = o * n + t;
                if (std::abs (d - degree) < bestDist) { bestDist = std::abs (d - degree); best = d; }
            }
        return best;
    }

    int nextDegree (float j, int cur, int lo, int hi, int n)
    {
        const int maxJump = 1 + (int) std::round (j * (float) (n + 3));
        std::vector<float> w;
        std::vector<int> iv;
        for (int k = -maxJump; k <= maxJump; ++k)
        {
            float weight = std::exp (-(float) std::abs (k) * (2.2f * (1.0f - j) + 0.25f));
            if (k == 0) weight *= (1.0f - j) * 1.2f + 0.1f;
            if (std::abs (k) == n) weight += j * 0.6f;   // Oktavsprung – sehr psy
            iv.push_back (k); w.push_back (weight);
        }
        std::discrete_distribution<int> dist (w.begin(), w.end());
        int next = cur + iv[(size_t) dist (rng)];
        if (next > hi) next = hi - (next - hi);
        if (next < lo) next = lo + (lo - next);
        return std::clamp (next, lo, hi);
    }
};

// Verlauf (Undo/Redo) für gewürfelte Patterns
class PatternHistory
{
public:
    void push (const Pattern& p)
    {
        if (index + 1 < (int) items.size()) items.resize ((size_t) index + 1);
        items.push_back (p);
        if (items.size() > 64) items.erase (items.begin());
        index = (int) items.size() - 1;
    }
    bool canBack() const    { return index > 0; }
    bool canForward() const { return index + 1 < (int) items.size(); }
    const Pattern* back()    { if (! canBack()) return nullptr; return &items[(size_t) --index]; }
    const Pattern* forward() { if (! canForward()) return nullptr; return &items[(size_t) ++index]; }
    int position() const { return index + 1; }
    const Pattern* current() const { return index >= 0 && index < (int) items.size() ? &items[(size_t) index] : nullptr; }
    int count() const { return (int) items.size(); }

private:
    std::vector<Pattern> items;
    int index = -1;
};

// Pattern -> Notenliste (für MIDI-Export)
struct NoteEvent { double startSteps, lengthSteps; int note; float velocity; };

// Roll/Glitch: Lautstärke jeder kleinen Note. Folgen mehrere Roll-Noten direkt aufeinander,
// läuft die Rampe durchgehend über alle (wie ein echter Roll), statt in jeder Note neu zu starten.
inline float ratchetSubVelocity (const Pattern& p, int i, int k)
{
    const auto& s = p.steps[(size_t) i];
    const int r = std::clamp (std::abs (s.ratchet), 1, 4);
    if (r <= 1) return s.velocity;
    if (s.subSet) return std::clamp (s.sub[(size_t) std::clamp (k, 0, 3)], 0.02f, 1.0f);
    const bool falling = s.ratchet < 0;
    const int prev = (i - 1 + p.length()) % p.length();
    const auto& ps = p.steps[(size_t) prev];
    const bool chained = i > 0 && ps.on && std::abs (ps.ratchet) > 1 && ((ps.ratchet < 0) == falling);
    float from = chained ? ps.velocity : s.velocity * (falling ? 1.25f : 0.45f);
    const float t = (float) (k + 1) / (float) r;
    return std::clamp (from + (s.velocity - from) * t, 0.05f, 1.0f);
}

// Aktuelle Roll-Rampe in die einzelnen Velocitys schreiben (danach frei bearbeitbar)
inline void bakeSubVelocities (Pattern& p)
{
    std::vector<std::array<float, 4>> vals (p.steps.size());
    for (int i = 0; i < p.length(); ++i)
        if (p.steps[(size_t) i].on && std::abs (p.steps[(size_t) i].ratchet) > 1 && ! p.steps[(size_t) i].subSet)
            for (int k = 0; k < 4; ++k) vals[(size_t) i][(size_t) k] = ratchetSubVelocity (p, i, k);
    for (int i = 0; i < p.length(); ++i)
    {
        auto& s = p.steps[(size_t) i];
        if (s.on && std::abs (s.ratchet) > 1 && ! s.subSet) { s.sub = vals[(size_t) i]; s.subSet = true; }
        if (std::abs (s.ratchet) <= 1) s.subSet = false;
    }
}

// Glide-Anteil: genau share * Anzahl Noten bekommen Glide (zufällig verteilt, gleicher Seed = gleiche Auswahl)
// kickSteps > 0 (neu erzeugte Basslines, 9.12.): der erste Step jedes Beats gehört der Kick – kein Glide darf über ihn
// hinweg in die nächste Note führen. Von Hand gezogene Glides (deutlich überlappend) bleiben, wie sie sind.
inline bool glideCrossesKick (const Pattern& p, int i, int kickSteps)
{
    if (kickSteps <= 0) return false;
    const int j = i + p.distanceToNextNote (i);   // ungefaltet: über das Pattern-Ende hinaus = nächster Durchlauf
    return (i / kickSteps) != (j / kickSteps);
}
inline void applyGlideShare (Pattern& p, float share, uint32_t seed, int kickSteps = 0)
{
    std::vector<std::pair<uint32_t, int>> notes;
    // von Hand über die nächste Note gezogene Noten (deutlich überlappend) bleiben immer Glide
    auto manual = [&p] (int i)
    {
        const auto& st = p.steps[(size_t) i];
        return st.on && (double) st.gate > p.distanceToNextNote (i) + 0.1
               && p.steps[(size_t) ((i + p.distanceToNextNote (i)) % p.length())].degree != st.degree;
    };
    for (int i = 0; i < p.length(); ++i) p.steps[(size_t) i].legato = manual (i);
    for (int i = 0; i < p.length(); ++i)
        if (p.steps[(size_t) i].on && ! manual (i) && ! glideCrossesKick (p, i, kickSteps)
            && p.steps[(size_t) ((i + p.distanceToNextNote (i)) % p.length())].degree != p.steps[(size_t) i].degree)   // nur bei Tonwechsel
        {
            uint32_t h = seed ^ (uint32_t) (i + 1) * 2654435761u;
            h ^= h >> 15; h *= 2246822519u; h ^= h >> 13;
            notes.push_back ({ h, i });
        }
    std::sort (notes.begin(), notes.end());
    const int k = (int) std::lround (std::clamp (share, 0.0f, 1.0f) * (float) notes.size());
    for (size_t j = 0; j < notes.size(); ++j)
        if ((int) j < k) p.steps[(size_t) notes[j].second].legato = true;
}

// Velocity in den Bereich Min..Max bringen (Generator-Pipeline). Die lauteste Note liegt auf Max, die anderen so weit
// darunter, wie der Generator sie gesetzt hat. WICHTIG: Diese Umrechnung ist nicht idempotent – sie darf pro erzeugtem
// Pattern genau EINMAL laufen (nach dem Würfeln), nie nach Glide-Änderungen. Von Hand bearbeitete Noten (manual) bleiben.
inline void fitVelocities (Pattern& p, int vMin, int vMax)
{
    float lo = 1.0f, hi = 0.0f;
    for (auto& st : p.steps) if (st.on && ! st.manual) { lo = std::min (lo, st.velocity); hi = std::max (hi, st.velocity); }
    if (vMin > vMax) std::swap (vMin, vMax);
    if (! (hi >= lo)) return;
    constexpr float genSpan = 0.8f;   // Velocity-Bereich des Generators (0,2 … 1,0)
    auto fit = [&] (float v)
    {
        const float n = std::clamp (1.0f - (hi - v) / genSpan, 0.0f, 1.0f);
        return std::clamp (((float) vMin + n * (float) (vMax - vMin)) / 127.0f, 1.0f / 127.0f, 1.0f);
    };
    for (auto& st : p.steps)
        if (st.on && ! st.manual)
        {
            st.velocity = fit (st.velocity);
            if (st.subSet) for (auto& x : st.sub) x = std::clamp (x, 1.0f / 127.0f, 1.0f);
        }
}

// Bassline: einheitliche Standardlänge (Referenz Hi-Tech 1 = 0,925 Steps). Nur normale Noten zwischen 0,85 und 1,0
// werden angeglichen – bewusst kürzere/längere Noten, Rolls und Glides bleiben, wie sie sind.
constexpr float kStandardBassGate = 0.925f;
inline Pattern withStandardBassLength (Pattern p)
{
    for (auto& s : p.steps)
        if (s.on && ! s.manual && std::abs (s.ratchet) <= 1 && ! s.legato && s.gate >= 0.85f - 1e-4f && s.gate <= 1.0f + 1e-4f)
            s.gate = kStandardBassGate;   // von Hand bearbeitete Noten behalten ihre Länge
    return p;
}

// Bassline: alle normalen Noten mit voller Velocity (100 %). Rolls (2er, 3er, 4er) bleiben unverändert,
// damit ihre ansteigende bzw. fallende Rampe erhalten bleibt. Nur Ausgabe – das gespeicherte Pattern bleibt, wie es ist.
inline Pattern withFullBassVelocity (Pattern p)
{
    for (auto& s : p.steps)
        if (s.on && ! s.manual && std::abs (s.ratchet) <= 1) s.velocity = 1.0f;   // von Hand bearbeitete Noten behalten ihre Velocity
    return p;
}

// Phase 7: Wahrscheinlichkeit und Velocity-Streuung pro Note. Gleicher Seed, gleicher Durchlauf, gleiche Note = gleiches Ergebnis
// (live wechselt der Durchlauf, beim Export wird jeder Durchlauf einmal ausgewürfelt und fest geschrieben).
inline float chanceUnit (uint32_t seed, int64_t loop, int i, uint32_t salt)
{
    uint32_t x = seed ^ (uint32_t) (loop * 2654435761LL) ^ ((uint32_t) i * 40503u) ^ (salt * 2246822519u);
    x ^= x >> 16; x *= 2246822519u; x ^= x >> 13; x *= 3266489917u; x ^= x >> 16;
    return (float) (x & 0xffffff) / 16777216.0f;
}
inline bool stepPlays (const Step& s, uint32_t seed, int64_t loop, int i)
{
    return s.prob >= 0.999f || chanceUnit (seed, loop, i, 1u) < s.prob;
}
inline float stepVelocity (float v, const Step& s, uint32_t seed, int64_t loop, int i)
{
    if (s.velVar <= 0.001f) return v;
    return std::clamp (v * (1.0f + s.velVar * (2.0f * chanceUnit (seed, loop, i, 2u) - 1.0f)), 0.02f, 1.0f);
}

inline std::vector<NoteEvent> patternToNotes (const Pattern& p, const Key& key, int baseDegree, int loops = 1, double lenFactor = 1.0, uint32_t chanceSeed = 0)
{
    std::vector<NoteEvent> out;
    const int len = p.length();
    for (int l = 0; l < loops; ++l)
        for (int i = 0; i < len; ++i)
        {
            const auto& s = p.steps[(size_t) i];
            if (! s.on) continue;
            if (! stepPlays (s, chanceSeed, l, i)) continue;
            const int note = key.degreeToNote (baseDegree + s.degree) + s.chroma;
            if (note < 0 || note > 127) continue;
            const int r = std::clamp (std::abs (s.ratchet), 1, 4);
            if (r <= 1)
                out.push_back ({ (double) (l * len + i), p.lengthWithFactor (i, lenFactor), note, stepVelocity (s.velocity, s, chanceSeed, l, i) });
            else
            {
                // Roll: Note zerhackt, Lautstärke steigt an
                const double whole = 1.0;   // ein Step
                const double sub = whole / r;
                const int trillNote = s.trill != 0 ? key.degreeToNote (baseDegree + s.degree + s.trill) + s.chroma : note;   // Hitech-Triller
                for (int k = 0; k < r; ++k)
                    out.push_back ({ (double) (l * len + i) + k * sub, sub * 0.8, (k % 2 == 0) ? trillNote : note, stepVelocity (ratchetSubVelocity (p, i, k), s, chanceSeed, l, i) });
            }
        }
    return out;
}

} // namespace psy
