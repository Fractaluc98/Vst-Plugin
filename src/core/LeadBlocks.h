#pragma once
// LEAD nach der Block-Methode (Video "erst Rhythmus, dann Töne"):
//  - Eine Phrase (2 Beats = 8 Sechzehntel, 1 Takt oder 2 Takte) besteht aus Blöcken.
//    Jeder Block = eine Note, Länge in Sechzehnteln (4 = Viertel, 2 = Achtel, 1 = Sechzehntel, 3 = punktiert).
//  - Stufen: 1 eine Note pro Kick -> 2 ein Viertel geteilt -> 3 mehr geteilt -> 4 mit Sechzehnteln
//            -> 5 "Wörter" -> 6 "fallen" (Noten neben dem Beat, groovig) -> 7 alles Sechzehntel (durchgehend, 15.12.).
//  - Blöcke tauschen = gleiche Blöcke, andere Reihenfolge. Teilen / Zusammenfügen = eine Stufe feiner/gröber.
//  - Abschluss: am Ende eine lange Note -> Balance. Antwort: zweite Wiederholung endet anders.
//  - Töne erst danach: ein Ton -> Oktaven -> Grundton/Quinte/Oktave -> Melodie. Der Rhythmus bleibt dabei gleich.
//  - 16.12.: Kick-Regel – keine Note beginnt vor einem Beat und läuft über ihn (kurze Noten auf der Kick sind ok).
//            Schere: zufällig einzelne Blöcke teilen, es fällt nie eine Note weg.
#include "Pattern.h"
#include <algorithm>
#include <numeric>
#include <random>
#include <vector>

namespace psy
{
inline const std::vector<const char*>& leadLevelNames()
{
    static const std::vector<const char*> n = { "1 Pro Kick", "2 Geteilt", "3 Achtel", "4 16tel", "5 Wörter", "6 Fallen", "7 Alles 16tel" };
    return n;
}
inline const std::vector<const char*>& leadAnswerNames()
{
    static const std::vector<const char*> n = { "Gleich", "Antwort (Ende anders)" };
    return n;
}

struct LeadSettings
{
    int length = 16;         // Steps gesamt
    int phrase = 8;          // Steps pro Phrase
    int level = 4;           // 1..6
    bool ending = true;      // Abschluss mit langer Note
    int answer = 0;          // 0 = gleich, 1 = Antwort
    ToneMode tone = ToneMode::Single;
    int rangeOctaves = 1;
    int lowestOctave = 0;
    float jumpiness = 0.3f;
    float staccato = 0.35f;
    float velRandom = 0.3f;
    float accent = 0.3f;
    float legato = 0.0f;
    bool snapHalf = false;   // 15.12.: Notenlänge auf halbe Steps einrasten (1/32 beim 16tel-Raster)
};

namespace lead
{
using Blocks = std::vector<int>;

// 16.12. Kick-Regel: eine Note endet spätestens auf dem nächsten Beat
inline bool kickSafe (int pos, int len) { return len <= 4 - (pos % 4); }

inline bool aligned (int pos, int len, int level)
{
    if (! kickSafe (pos, len)) return false;
    if (level >= 6) return true;              // Stufe 6: darf "fallen"
    if (len == 3) return false;
    if (len >= 4) return pos % 4 == 0;
    if (len == 2) return pos % 2 == 0;
    return true;
}

inline bool valid (const Blocks& b, int startPos, int level, bool ending)
{
    int pos = startPos;
    for (int len : b) { if (! aligned (pos, len, level)) return false; pos += len; }
    if (ending && ! b.empty() && b.size() > 1)
    {
        const int maxLen = *std::max_element (b.begin(), b.end());
        if (b.back() < std::min (2, maxLen)) return false;   // Ende nicht mit einer kurzen Note
    }
    return true;
}

// Grundfüllung: Viertel auf den Beats, Rest mit Achteln / Sechzehnteln
inline Blocks baseFill (int len, int startPos)
{
    Blocks b;
    int pos = startPos;
    const int end = startPos + len;
    while (pos < end)
    {
        const int rem = end - pos;
        const int l = (pos % 4 == 0 && rem >= 4) ? 4 : (pos % 2 == 0 && rem >= 2) ? 2 : 1;
        b.push_back (l);
        pos += l;
    }
    return b;
}

// Einen Block teilen – welche Teilungen erlaubt sind, hängt von der Stufe ab
inline bool splitOne (Blocks& b, int level, bool sixteenthsOnly, bool protectLast, std::mt19937& r)
{
    std::vector<int> cand;
    for (int i = 0; i < (int) b.size(); ++i)
    {
        if (protectLast && i == (int) b.size() - 1 && b.size() > 1) continue;
        const int l = b[(size_t) i];
        if (sixteenthsOnly ? (l == 2 || l == 3) : (l >= 4)) cand.push_back (i);
    }
    if (cand.empty()) return false;
    const int i = cand[(size_t) std::uniform_int_distribution<int> (0, (int) cand.size() - 1) (r)];
    const int l = b[(size_t) i];
    Blocks parts;
    if (l >= 4)
    {
        if (level >= 6 && std::uniform_real_distribution<float> (0, 1) (r) < 0.4f)
            parts = std::uniform_int_distribution<int> (0, 1) (r) ? Blocks { 3, 1 } : Blocks { 1, 3 };
        else
            parts = { l / 2, l - l / 2 };
    }
    else if (l == 3) parts = { 2, 1 };
    else             parts = { 1, 1 };
    b.erase (b.begin() + i);
    b.insert (b.begin() + i, parts.begin(), parts.end());
    return true;
}

// Reihenfolge mischen, bis alle Regeln passen (Ausrichtung, Abschluss)
inline Blocks arrange (Blocks b, int startPos, int level, bool ending, std::mt19937& r, const Blocks* avoid = nullptr)
{
    for (int attempt = 0; attempt < 300; ++attempt)
    {
        Blocks t = b;
        std::shuffle (t.begin(), t.end(), r);
        if (! valid (t, startPos, level, ending)) continue;
        if (avoid != nullptr && t == *avoid && attempt < 250) continue;
        return t;
    }
    // Rückfall: lange Blöcke zuerst auf die Beats, langer Block ans Ende
    std::sort (b.begin(), b.end(), std::greater<int>());
    if (ending && b.size() > 1) std::rotate (b.begin(), b.begin() + 1, b.end());
    return valid (b, startPos, level, ending) ? b : baseFill (std::accumulate (b.begin(), b.end(), 0), startPos);
}

inline Blocks makeBlocks (int len, int startPos, int level, bool ending, std::mt19937& r)
{
    // Stufe 7 (15.12.): durchgehend Sechzehntel – jeder Step eine Note, kein Zufall verbraucht
    if (level >= 7) return Blocks ((size_t) std::max (0, len), 1);
    level = std::clamp (level, 1, 6);
    Blocks b = baseFill (len, startPos);
    const float k = std::max (0.5f, (float) len / 8.0f);
    auto n = [&] (float base) { return std::max (level > 1 ? 1 : 0, (int) std::lround (base * k)); };

    int coarse = 0, fine = 0;
    switch (level)
    {
        case 1: break;
        case 2: coarse = n (1); break;
        case 3: coarse = n (2); break;
        case 4: coarse = n (1); fine = n (1); break;
        case 5: coarse = n (2); fine = n (2); break;
        default: coarse = n (1) + std::uniform_int_distribution<int> (0, 1) (r);
                 fine = n (1) + std::uniform_int_distribution<int> (0, 2) (r); break;
    }
    for (int i = 0; i < coarse; ++i) splitOne (b, level, false, false, r);
    for (int i = 0; i < fine; ++i)   if (! splitOne (b, level, true, ending, r)) splitOne (b, level, false, ending, r);

    Blocks out = arrange (b, startPos, level, ending, r);
    if (level >= 6)
    {
        // mindestens ein "Fallen": ein Block startet neben dem Raster
        for (int t = 0; t < 60; ++t)
        {
            int pos = startPos; bool off = false;
            for (int l : out) { if (l >= 2 && pos % 2 == 1) off = true; pos += l; }
            if (off) break;
            out = arrange (b, startPos, level, ending, r);
        }
    }
    return out;
}

inline Blocks swapBlocks (const Blocks& b, int level, bool ending, std::mt19937& r)
{
    return arrange (b, 0, std::max (level, 1), ending, r, &b);
}

inline Blocks splitBlocks (Blocks b, int level, bool ending, std::mt19937& r)
{
    if (! splitOne (b, std::max (level, 4), false, ending, r))
        splitOne (b, std::max (level, 4), true, false, r);
    return valid (b, 0, std::max (level, 4), ending) ? b : arrange (b, 0, std::max (level, 4), ending, r);
}

inline Blocks mergeBlocks (Blocks b, int level, bool ending, std::mt19937& r)
{
    std::vector<int> cand;
    int pos = 0;
    for (int i = 0; i + 1 < (int) b.size(); ++i)
    {
        const int sum = b[(size_t) i] + b[(size_t) i + 1];
        if (sum <= 4 && (sum != 3 || level >= 6) && aligned (pos, sum, std::max (level, 5))) cand.push_back (i);
        pos += b[(size_t) i];
    }
    if (cand.empty()) return b;
    const int i = cand[(size_t) std::uniform_int_distribution<int> (0, (int) cand.size() - 1) (r)];
    b[(size_t) i] += b[(size_t) i + 1];
    b.erase (b.begin() + i + 1);
    return b;
}

// 16.12. Schere: zufällig 1–3 Blöcke teilen (lang -> zwei kurze). Es fällt nie eine Note weg, die Kick-Regel bleibt.
inline Blocks sliceBlocks (Blocks b, bool ending, std::mt19937& r)
{
    std::vector<int> cand;
    for (int i = 0; i < (int) b.size(); ++i) if (b[(size_t) i] >= 2) cand.push_back (i);
    if (cand.empty()) return b;
    std::shuffle (cand.begin(), cand.end(), r);
    const int maxCuts = std::max (1, std::min ((int) cand.size(), (int) b.size() / 3 + 1));
    const int cuts = std::uniform_int_distribution<int> (1, std::min (3, maxCuts)) (r);
    std::sort (cand.begin(), cand.begin() + cuts, std::greater<int>());   // von hinten teilen, Indizes bleiben gültig
    for (int k = 0; k < cuts; ++k)
    {
        const int i = cand[(size_t) k];
        const int l = b[(size_t) i];
        if (ending && i == (int) b.size() - 1 && b.size() > 1 && l <= 2) continue;   // Abschluss nicht zerhacken
        Blocks parts = l == 4 ? (std::uniform_int_distribution<int> (0, 2) (r) == 0 ? Blocks { 2, 1, 1 } : Blocks { 2, 2 })
                     : l == 3 ? Blocks { 2, 1 } : Blocks { 1, 1 };
        b.erase (b.begin() + i);
        b.insert (b.begin() + i, parts.begin(), parts.end());
    }
    return b;
}

// 16.12. Kick-Regel für fertige Patterns (nach Random-Länge des MIDI-Modifiers). Glide bleibt.
inline void kickSafePattern (Pattern& p, int stepsPerBeat = 4)
{
    stepsPerBeat = std::max (1, stepsPerBeat);
    for (int i = 0; i < p.length(); ++i)
    {
        auto& st = p.steps[(size_t) i];
        if (! st.on || st.legato) continue;
        const float room = (float) (stepsPerBeat - i % stepsPerBeat);
        if (st.gate > room) st.gate = room;
    }
}

// Antwort: erste Hälfte bleibt, der Rest wird neu gebaut (und muss anders sein)
inline Blocks answerBlocks (const Blocks& a, int phrase, int level, bool ending, std::mt19937& r)
{
    Blocks keep;
    int pos = 0;
    for (int l : a)
    {
        if (pos >= phrase / 2) break;
        keep.push_back (l);
        pos += l;
    }
    const int rest = phrase - pos;
    if (rest <= 0) return a;
    Blocks origTail (a.begin() + (long) keep.size(), a.end());
    Blocks tail;
    for (int t = 0; t < 30; ++t)
    {
        tail = makeBlocks (rest, pos, std::max (level, 2), ending, r);
        if (tail != origTail) break;
    }
    keep.insert (keep.end(), tail.begin(), tail.end());
    return keep;
}

// Blöcke der ersten Phrase aus einem Pattern lesen (für Tauschen/Teilen nach Würfeln oder Bearbeiten)
inline Blocks blocksFromPattern (const Pattern& p, int phrase)
{
    phrase = std::min (phrase, p.length());
    std::vector<int> onsets;
    for (int i = 0; i < phrase; ++i) if (p.steps[(size_t) i].on) onsets.push_back (i);
    if (onsets.empty()) return baseFill (phrase, 0);
    if (onsets.front() != 0) onsets.insert (onsets.begin(), 0);
    Blocks b;
    for (size_t i = 0; i < onsets.size(); ++i)
        b.push_back ((i + 1 < onsets.size() ? onsets[i + 1] : phrase) - onsets[i]);
    return b;
}

inline int fifthDegree (int n) { return std::clamp ((int) std::lround (n * 7.0 / 12.0), 1, std::max (1, n - 1)); }

// Töne für eine Phrase (pro Block eine Stufe). Rhythmus wird hier nicht verändert.
inline std::vector<int> pitchesFor (const Blocks& b, const LeadSettings& s, int n, std::mt19937& r, int startPos = 0)
{
    std::vector<int> d (b.size(), 0);
    std::uniform_real_distribution<float> uni (0.0f, 1.0f);
    const int top = std::max (1, s.rangeOctaves) * n;
    int pos = startPos;
    std::vector<int> starts;
    for (int l : b) { starts.push_back (pos); pos += l; }
    const int last = (int) b.size() - 1;

    switch (s.tone)
    {
        case ToneMode::Single: break;
        case ToneMode::Octaves:
        {
            // Oktav-Sprünge bevorzugt auf kurzen Noten neben dem Beat, nie auf der ersten/letzten
            const float p = 0.2f + 0.45f * s.jumpiness;
            bool any = false;
            for (int i = 1; i < last; ++i)
            {
                const float w = (b[(size_t) i] == 1 ? 1.3f : 0.7f) * (starts[(size_t) i] % 4 != 0 ? 1.2f : 0.6f);
                if (uni (r) < p * w) { d[(size_t) i] = n; any = true; }
            }
            if (! any && last >= 2) d[(size_t) (1 + (int) (uni (r) * (float) (last - 1)) % std::max (1, last - 1))] = n;
            break;
        }
        case ToneMode::RootFifthOctave:
        {
            const int opts[] = { 0, fifthDegree (n), n };
            for (int i = 1; i < (int) b.size(); ++i)
                d[(size_t) i] = starts[(size_t) i] % 4 == 0 && uni (r) < 0.6f ? 0 : opts[(int) (uni (r) * 3.0f) % 3];
            if (last > 0 && s.ending) d[(size_t) last] = uni (r) < 0.6f ? 0 : n;
            break;
        }
        case ToneMode::Melody:
        default:
        {
            int cur = 0;
            for (int i = 1; i < (int) b.size(); ++i)
            {
                int step;
                const float x = uni (r);
                if (x < 0.25f) step = 0;
                else if (x < 0.25f + 0.55f * (1.0f - s.jumpiness)) step = uni (r) < 0.5f ? 1 : -1;
                else step = (uni (r) < 0.5f ? 1 : -1) * (2 + (int) (uni (r) * 3.0f * s.jumpiness));
                cur = std::clamp (cur + step, -2, top);
                if (starts[(size_t) i] % 8 == 0 && uni (r) < 0.5f) cur = 0;   // Anker auf dem Beat
                d[(size_t) i] = cur;
            }
            if (last > 0 && s.ending) d[(size_t) last] = uni (r) < 0.5f ? 0 : (uni (r) < 0.5f ? fifthDegree (n) : n);
            break;
        }
    }
    // Umfang Okt. >= 2 (9.12.): gelegentliche höhere Spitzen (nie auf der ersten/letzten Note), überwiegend bleibt die Phrase unten.
    // „Sprünge“ bestimmt, wie oft; der Umfang, wie weit nach oben. Umfang 1 = exakt wie bisher (kein Zufall verbraucht).
    if (s.rangeOctaves >= 2)
        for (int i = 1; i < last; ++i)
            if (uni (r) < 0.03f + 0.25f * s.jumpiness)
                d[(size_t) i] = std::min (top, d[(size_t) i] + n * (1 + std::min (s.rangeOctaves - 2, (int) (uni (r) * (float) (s.rangeOctaves - 1)))));
    for (auto& v : d) v += s.lowestOctave * n;
    return d;
}

inline void writeBlocks (Pattern& p, int start, const Blocks& b, const std::vector<int>& deg, const LeadSettings& s,
                         std::mt19937& r)
{
    std::uniform_real_distribution<float> uni (0.0f, 1.0f);
    int pos = start;
    for (size_t i = 0; i < b.size(); ++i)
    {
        if (pos >= p.length()) break;
        auto& st = p.steps[(size_t) pos];
        st.on = true;
        st.degree = deg[i];
        const float len = (float) std::min ({ b[i], p.length() - pos, 4 - pos % 4 });   // 16.12.: Kick-Regel
        st.gate = std::max (0.3f, len - (0.2f + 0.6f * s.staccato));   // leicht kürzer als der Block -> knackig
        if (s.snapHalf) st.gate = std::clamp (std::round (st.gate * 2.0f) / 2.0f, 0.5f, len);   // 15.12.: Raster 1/32
        const bool onBeat = (pos % 4) == 0;
        float v = onBeat ? 0.82f + 0.15f * s.accent : 0.8f - 0.12f * s.accent;
        v += (uni (r) - 0.5f) * 0.3f * s.velRandom;
        st.velocity = std::clamp (v, 0.2f, 1.0f);
        st.legato = false;
        pos += b[i];
    }
}

// Ganzes Pattern: Phrase A, bei "Antwort" jede zweite Wiederholung mit anderem Ende
inline Pattern build (const Blocks& phraseBlocks, const LeadSettings& s, int n, uint32_t pitchSeed, uint32_t answerSeed)
{
    Pattern p;
    p.steps.assign ((size_t) std::max (1, s.length), Step {});
    const int phrase = std::clamp (s.phrase, 2, p.length());
    std::mt19937 pr (pitchSeed), ar (answerSeed), vr (pitchSeed ^ 0x51ed27u);
    const auto degA = pitchesFor (phraseBlocks, s, n, pr);
    const Blocks bB = answerBlocks (phraseBlocks, phrase, s.level, s.ending, ar);
    // Antwort: gleiche Töne im behaltenen Teil, neue Töne im neuen Teil
    std::vector<int> degB (bB.size(), s.lowestOctave * n);
    {
        std::mt19937 pr2 (pitchSeed ^ 0x9e3779b9u);
        const auto fresh = pitchesFor (bB, s, n, pr2);
        for (size_t i = 0; i < bB.size(); ++i)
            degB[i] = (i < phraseBlocks.size() && bB[i] == phraseBlocks[i] && i < bB.size() / 2) ? degA[i] : fresh[i];
    }
    int idx = 0;
    for (int start = 0; start < p.length(); start += phrase, ++idx)
    {
        const bool ans = s.answer == 1 && (idx % 2) == 1;
        writeBlocks (p, start, ans ? bB : phraseBlocks, ans ? degB : degA, s, vr);
    }
    // Glide/Legato nur, wenn sich die Tonhöhe ändert
    if (s.legato > 0.0f && s.tone != ToneMode::Single)
    {
        std::uniform_real_distribution<float> uni (0.0f, 1.0f);
        for (int i = 0; i < p.length(); ++i)
        {
            auto& st = p.steps[(size_t) i];
            if (! st.on) continue;
            const int d = p.distanceToNextNote (i);
            const auto& nx = p.steps[(size_t) ((i + d) % p.length())];
            if (nx.degree != st.degree && uni (pr) < s.legato && d <= 4 - i % 4) { st.legato = true; st.gate = (float) d; }   // 16.12.: nicht über die Kick
        }
    }
    return p;
}
} // namespace lead
} // namespace psy
