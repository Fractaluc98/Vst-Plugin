#pragma once
// DIALOG: das Plugin hört zu und antwortet.
//  - Antwort (Call & Response): aus deiner gespielten Geste (Richtung, Rhythmus, Start/Ziel, Sprunggröße)
//    wird eine saubere Phrase in der Skala gebaut. Du musst nicht Klavier spielen können.
//  - Wege: aus einer einzigen Note entstehen 4 verschiedene musikalische Wege, bewertet nach Skala,
//    Akkordtönen, Schrittgröße, Entfernung und Auflösung. Regler "Intelligenz <-> Chaos".
//  - Gegenstimme live: während du spielst, läuft eine zweite Stimme in Gegenbewegung (Terzen/Sexten/Quinten).
#include "MotifTransform.h"
#include "Theory.h"
#include <algorithm>
#include <cmath>
#include <random>
#include <vector>

namespace psy::dialog
{
struct NoteIn  { double beat = 0.0; double length = 0.25; int note = 60; float vel = 0.8f; };
struct NoteOut { double beat = 0.0; double length = 0.25; int note = 60; float vel = 0.8f; };

// neue Antworttypen immer hinten anhängen (gespeicherte Projekte)
enum Response { Variation = 0, Contrary, Mirror, Octave, Interval, RhythmAnswer, NewRelated, RandomType,
                Retrograde, Complement, FractalDNA, Harmonic, QuestionAnswer, MotifAnswer, NumResponses };

inline const std::vector<const char*>& responseNames()
{
    static const std::vector<const char*> n = { "Variation", "Gegenrichtung (Umkehrung)", "Spiegel (rückwärts)", "Oktav-Antwort",
                                                "Intervall-Antwort (Quarte/Quinte)", "Rhythmus-Antwort (neue Töne)",
                                                "Neue verwandte Melodie", "Zufall (jedes Mal anders)",
                                                "Krebs (Töne + Rhythmus rückwärts)", "Komplement (spielt in deine Lücken)",
                                                "Fraktal-DNA (Motiv im Motiv)", "Harmonische Antwort (Terzen dazu)", "Frage & Antwort",
                                                "Motiv-Antwort (dein Motiv, endet stabil)" };
    return n;
}

struct Settings
{
    int type = Variation;
    double grid = 0.25;       // Raster in Beats (1/16 = 0,25)
    double lengthBeats = 0.0; // 0 = so lang wie gespielt
    float clean = 0.7f;       // Aufräumen 0..1
    float chaos = 0.3f;       // Intelligenz (0) <-> Chaos (1)
    int octave = 0;           // Antwort-Oktave
};

// Bewertung eines Kandidaten-Tons (höher = musikalischer) – Kern von "Musical Intelligence"
inline float scoreNote (int cand, int prev, int start, const Key& key, int maxDist, bool last, float chaos)
{
    float s = 0.0f;
    const bool inScale = key.isInScale (cand);
    s += inScale ? 2.0f : -3.0f * (1.0f - chaos);
    const int rel = posMod (cand - (key.root), 12);
    const bool chordTone = rel == 0 || rel == key.degreeToNote (2) - key.degreeToNote (0) || rel == 7 || rel == key.degreeToNote (4) - key.degreeToNote (0);
    if (chordTone) s += 0.8f;
    const int step = std::abs (cand - prev);
    if (step == 0) s -= 0.8f;
    else if (step <= 2) s += 1.2f;            // Schritt
    else if (step <= 4) s += 0.7f;            // Terz
    else if (step == 5 || step == 7) s += 0.6f;   // Quarte / Quinte
    else if (step == 12) s -= 0.6f;           // Oktave (eher selten)
    else s -= 0.3f + 0.6f * (float) (step - 7) / 5.0f;
    if (step == 6 || step == 11 || step == 1) s -= 0.4f * (1.0f - chaos);   // Tritonus/große Septime/Halbton nur mit Chaos
    const int dist = std::abs (cand - start);
    if (dist > maxDist) s -= 2.5f * (float) (dist - maxDist);
    if (last)
    {
        if (rel == 0) s += 2.0f;               // Auflösung auf den Grundton
        else if (chordTone) s += 1.0f;
    }
    return s;
}

// gewichtete Auswahl: Chaos = Temperatur (0 -> fast immer der beste Ton, 1 -> fast gleichverteilt)
inline int choose (const std::vector<int>& cands, const std::vector<float>& scores, float chaos, std::mt19937& rng)
{
    const float temp = 0.1f + 3.6f * chaos * chaos;
    float mx = -1e9f;
    for (float x : scores) mx = std::max (mx, x);
    std::vector<float> w (scores.size());
    float sum = 0.0f;
    for (size_t i = 0; i < scores.size(); ++i) { w[i] = std::exp ((scores[i] - mx) / temp); sum += w[i]; }
    float r = std::uniform_real_distribution<float> (0.0f, sum) (rng);
    for (size_t i = 0; i < w.size(); ++i) { r -= w[i]; if (r <= 0.0f) return cands[i]; }
    return cands.back();
}

inline int nextNote (int prev, int start, int dirHint, const Key& key, int maxDist, bool last, float chaos, std::mt19937& rng,
                     int minStep = 0, int maxStep = 12)
{
    std::vector<int> cands;
    std::vector<float> scores;
    for (int d = -maxStep; d <= maxStep; ++d)
    {
        if (std::abs (d) < minStep) continue;
        const int c = prev + d;
        if (c < 24 || c > 108) continue;
        float s = scoreNote (c, prev, start, key, maxDist, last, chaos);
        if (dirHint != 0 && d != 0) s += (d > 0) == (dirHint > 0) ? 1.0f : -1.0f;
        cands.push_back (c);
        scores.push_back (s);
    }
    if (cands.empty()) return prev;
    return choose (cands, scores, chaos, rng);
}

// ---------------- Antwort ----------------
inline std::vector<NoteOut> respond (std::vector<NoteIn> in, const Settings& s, const Key& key, uint32_t seed)
{
    std::vector<NoteOut> out;
    if (in.empty()) return out;
    std::mt19937 rng (seed);
    std::sort (in.begin(), in.end(), [] (const NoteIn& a, const NoteIn& b) { return a.beat < b.beat; });
    const double t0 = in.front().beat;
    // 1) Aufräumen: Rhythmus aufs Raster, Töne in die Skala, Mini-Noten zusammenfassen
    std::vector<NoteOut> ph;
    for (auto& n : in)
    {
        double b = n.beat - t0;
        const double q = std::round (b / s.grid) * s.grid;
        b = b + (q - b) * s.clean;
        double len = std::max (s.grid * 0.5, n.length);
        const double ql = std::max (s.grid, std::round (len / s.grid) * s.grid);
        len = len + (ql - len) * s.clean;
        int note = key.degreeToNote (key.nearestDegree (n.note));
        if (! ph.empty() && std::abs (ph.back().beat - b) < s.grid * 0.5 * s.clean) continue;   // Akkord-Getippe -> eine Note
        ph.push_back ({ b, len, note, n.vel });
    }
    // große Sprünge glätten (je nach Aufräumen)
    for (size_t i = 1; i < ph.size(); ++i)
    {
        const int jump = ph[i].note - ph[i - 1].note;
        if (std::abs (jump) > 9 && s.clean > 0.4f)
            ph[i].note = key.degreeToNote (key.nearestDegree (ph[i].note - 12 * (jump > 0 ? 1 : -1)));
    }
    double phraseLen = ph.back().beat + ph.back().length;
    phraseLen = std::max (1.0, std::ceil (phraseLen - 1e-6));   // auf ganze Beats
    if (s.lengthBeats > 0.0) phraseLen = s.lengthBeats;

    int type = s.type;
    if (type == RandomType) type = (int) (rng() % (unsigned) RandomType);
    const int start = ph.front().note;
    const int maxDist = 12;
    const float chaos = s.chaos;

    std::vector<int> pitches;
    for (auto& n : ph) pitches.push_back (n.note);
    const int axis = pitches.front();
    switch (type)
    {
        case Contrary:
            for (auto& p : pitches) p = key.degreeToNote (key.nearestDegree (axis) - (key.nearestDegree (p) - key.nearestDegree (axis)));
            break;
        case Mirror:
            std::reverse (pitches.begin(), pitches.end());
            break;
        case Octave:
        {
            const int o = rng() % 2 ? 12 : -12;
            for (auto& p : pitches) p += o;
            break;
        }
        case Interval:
        {
            const int shift = rng() % 2 ? 3 : 4;   // Quarte/Quinte in Skalen-Stufen
            for (auto& p : pitches) p = key.degreeToNote (key.nearestDegree (p) + shift);
            break;
        }
        case RhythmAnswer:
        case NewRelated:
        {
            int prev = start;
            for (size_t i = 0; i < pitches.size(); ++i)
            {
                const bool last = i + 1 == pitches.size();
                const int dirHint = type == RhythmAnswer && i > 0 ? (pitches[i] > pitches[i - 1] ? -1 : 1) : 0;
                const int nn = i == 0 ? start : nextNote (prev, start, dirHint, key, maxDist, last, chaos, rng);
                pitches[i] = nn;
                prev = nn;
            }
            break;
        }
        case FractalDNA:
        {
            // die Intervall-DNA der Phrase auf zwei Ebenen: innen (Ton für Ton) und außen (pro Motiv-Durchlauf)
            std::vector<int> iv;
            for (size_t i = 1; i < pitches.size(); ++i) iv.push_back (key.nearestDegree (pitches[i]) - key.nearestDegree (pitches[i - 1]));
            if (iv.empty()) break;
            const int k = (int) iv.size();
            int d = key.nearestDegree (start);
            const int base = d;
            for (size_t i = 1; i < pitches.size(); ++i)
            {
                d += iv[(i - 1) % (size_t) k] + (i % (size_t) k == 0 ? iv[((i - 1) / (size_t) k) % (size_t) k] : 0);
                d = std::clamp (d, base - 7, base + 9);
                pitches[i] = key.degreeToNote (d);
            }
            break;
        }
        case QuestionAnswer:
        {
            // erste Hälfte = deine Frage, zweite Hälfte führt zurück zum Grundton (Antwort)
            const size_t half = pitches.size() / 2;
            int prev = pitches[half > 0 ? half - 1 : 0];
            for (size_t i = half; i < pitches.size(); ++i)
            {
                const bool last = i + 1 == pitches.size();
                const int toward = start > prev ? 1 : (start < prev ? -1 : 0);
                pitches[i] = last ? start : nextNote (prev, start, toward, key, maxDist, false, chaos, rng);
                prev = pitches[i];
            }
            break;
        }
        case MotifAnswer:
        {
            // Melody 2.0 (C3): dein Motiv bleibt erkennbar – erste Hälfte wie gespielt, zweite Hälfte in Gegenbewegung,
            // Schluss auf dem nächsten Ton des Tonika-Dreiklangs (motif::answer, diatonisch, deterministisch)
            motif::Notes q;
            for (size_t i = 0; i < pitches.size(); ++i) { phrase::Note n; n.start = (int64_t) i * phrase::kPPQ; n.pitch = (uint8_t) std::clamp (pitches[i], 0, 127); q.push_back (n); }
            const int tonicMask = (1 << posMod (key.degreeToNote (0), 12)) | (1 << posMod (key.degreeToNote (2), 12)) | (1 << posMod (key.degreeToNote (4), 12));
            const auto a = motif::answer (q, key, tonicMask);
            for (size_t i = 0; i < pitches.size() && i < a.size(); ++i) pitches[i] = a[i].pitch;
            break;
        }
        case Retrograde:
        case Complement:
        case Harmonic:
            break;   // Töne bleiben – unten wird der Rhythmus bzw. die Harmonie gebaut
        default:   // Variation: 1-3 Töne leicht verändert, Ende löst auf
        {
            const int changes = 1 + (int) (rng() % 3);
            for (int c = 0; c < changes && pitches.size() > 1; ++c)
            {
                const size_t i = 1 + rng() % (pitches.size() - 1);
                pitches[i] = nextNote (pitches[i - 1], start, 0, key, maxDist, i + 1 == pitches.size(), chaos, rng, 1, 7);
            }
            break;
        }
    }
    // Chaos > 0,5: gelegentlich ein Ton "daneben", aber bewertet
    if (chaos > 0.5f)
        for (size_t i = 1; i < pitches.size(); ++i)
            if (std::uniform_real_distribution<float> (0.0f, 1.0f) (rng) < (chaos - 0.5f) * 0.6f)
                pitches[i] = nextNote (pitches[i - 1], start, 0, key, 19, false, chaos, rng);

    // Rhythmus-Antwort / Neue Melodie: Rhythmus leicht variieren
    std::vector<NoteOut> res;
    for (size_t i = 0; i < ph.size(); ++i)
    {
        auto n = ph[i];
        n.note = pitches[i] + 12 * s.octave;
        if (n.beat >= phraseLen) break;
        n.length = std::min (n.length, phraseLen - n.beat);
        res.push_back (n);
    }
    if (type == NewRelated && res.size() >= 2 && rng() % 2)
    {
        // eine Note teilen = neue rhythmische Idee
        const size_t i = rng() % res.size();
        if (res[i].length >= s.grid * 2.0)
        {
            auto half = res[i];
            res[i].length *= 0.5;
            half.beat += res[i].length;
            half.length = res[i].length;
            half.note = nextNote (res[i].note, start, 0, key, maxDist, false, chaos, rng);
            res.insert (res.begin() + (long) i + 1, half);
        }
    }
    if (type == Retrograde)
    {
        // Krebs: Töne UND Rhythmus rückwärts – eine Note endet dort, wo sie vorher begann
        for (auto& n : res) n.beat = std::max (0.0, phraseLen - (n.beat + n.length));
        std::sort (res.begin(), res.end(), [] (const NoteOut& a, const NoteOut& b) { return a.beat < b.beat; });
    }
    else if (type == Complement)
    {
        // Komplement: spielt genau dort, wo du nicht gespielt hast (Lücken im Raster)
        std::vector<NoteOut> gaps;
        int prev = start;
        for (double t = 0.0; t < phraseLen - 1e-6 && gaps.size() < 32; t += s.grid)
        {
            bool covered = false;
            for (auto& n : ph) if (t >= n.beat - 1e-6 && t < n.beat + n.length - 1e-6) { covered = true; break; }
            if (covered) continue;
            const int nn = nextNote (prev, start, 0, key, maxDist, false, chaos, rng);
            gaps.push_back ({ t, s.grid * 0.9, nn + 12 * s.octave, 0.75f });
            prev = nn;
        }
        if (! gaps.empty()) res = gaps;
    }
    else if (type == Harmonic)
    {
        // Harmonische Antwort: jede Note bekommt die Terz darüber (in der Skala) – zweistimmig
        std::vector<NoteOut> two;
        for (auto& n : res)
        {
            two.push_back (n);
            auto h = n;
            h.note = key.degreeToNote (key.nearestDegree (n.note) + 2);
            h.vel = n.vel * 0.85f;
            two.push_back (h);
        }
        res = two;
    }
    // Ende auflösen (Intelligenz): letzte Note auf Grundton/Akkordton ziehen
    if (! res.empty() && chaos < 0.6f)
    {
        auto& lastN = res.back();
        const int deg = key.nearestDegree (lastN.note);
        const int pos = posMod (deg, key.size());
        if (pos != 0 && pos != 2 && pos != 4) lastN.note = key.degreeToNote (deg + (pos == 1 || pos == 3 ? -1 : (pos >= 5 ? key.size() - pos : 0)));
    }
    for (auto& n : res) n.note = std::clamp (n.note, 0, 127);
    return res;
}

// ---------------- Wege ----------------
// 4 Charaktere: Akkord (Terzen), Quart/Quint, Schritte abwärts, Sprung + Gegenschritt
inline const std::vector<const char*>& pathNames()
{
    static const std::vector<const char*> n = { "Akkord-Weg", "Quart/Quint-Weg", "Schritt-Weg", "Sprung-Weg" };
    return n;
}

inline std::vector<int> path (int startNote, int character, int length, int maxDistSemis, float chaos, const Key& key, uint32_t seed)
{
    std::mt19937 rng (seed + (uint32_t) character * 7919u);
    std::vector<int> out { startNote };
    int prev = startNote;
    for (int i = 1; i < length; ++i)
    {
        const bool last = i + 1 == length;
        std::vector<int> cands;
        std::vector<float> scores;
        for (int d = -12; d <= 12; ++d)
        {
            const int c = prev + d;
            float sc = scoreNote (c, prev, startNote, key, maxDistSemis, last, chaos);
            const int a = std::abs (d);
            switch (character)
            {
                case 0: sc += (a == 3 || a == 4) ? 2.0f : (a == 7 ? 0.8f : -0.5f); if (d > 0 && i < length / 2 + 1) sc += 0.6f; break;
                case 1: sc += (a == 5 || a == 7) ? 2.2f : (a == 12 ? 0.6f : -0.6f); break;
                case 2: sc += (a == 1 || a == 2) ? 2.0f : -1.0f; if (d < 0) sc += 1.0f; break;
                default: sc += (i % 2 == 1) ? (a >= 5 ? 1.8f : -0.8f) : (a <= 2 && a > 0 ? 1.6f : -0.6f); break;
            }
            // nicht direkt zurück auf den vorletzten Ton (lebendiger), außer Chaos
            if (out.size() >= 2 && c == out[out.size() - 2]) sc -= 0.7f;
            cands.push_back (c);
            scores.push_back (sc);
        }
        const int nn = choose (cands, scores, chaos, rng);
        out.push_back (std::clamp (nn, 0, 127));
        prev = nn;
    }
    return out;
}

// ---------------- Gegenstimme live ----------------
// Konsonante Gegenbewegung zur gespielten Note: Terz/Sexte/Quinte darunter oder darüber, gegen die Richtung
inline int counterNote (int played, int lastPlayed, int lastCounter, const Key& key, float chaos, std::mt19937& rng)
{
    const int dir = played > lastPlayed ? -1 : played < lastPlayed ? 1 : 0;   // Gegenbewegung
    std::vector<int> cands;
    std::vector<float> scores;
    static const int cons[] = { -9, -8, -5, -4, -3, 3, 4, 7, 8, 9, 12, -12 };
    for (int iv : cons)
    {
        const int c = played + iv;
        float sc = key.isInScale (c) ? 2.0f : -3.0f * (1.0f - chaos);
        if (lastCounter >= 0)
        {
            const int mv = c - lastCounter;
            sc += std::abs (mv) <= 4 ? 1.0f : -0.3f * (float) std::abs (mv) / 4.0f;
            if (dir != 0 && mv != 0) sc += ((mv > 0) == (dir > 0)) ? 1.2f : -0.6f;
        }
        if (iv < 0) sc += 0.3f;   // eher darunter (die Melodie bleibt oben)
        cands.push_back (c);
        scores.push_back (sc);
    }
    return std::clamp (choose (cands, scores, chaos, rng), 0, 127);
}
} // namespace psy::dialog
