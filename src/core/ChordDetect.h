#pragma once
// MIDI-Input-Intelligenz: aus gehaltenen Tönen Grundton, Akkordart und Umkehrung erkennen.
#include "Theory.h"
#include <algorithm>
#include <string>
#include <vector>

namespace psy::chord
{
struct Result { int root = -1; int quality = 0; int inversion = 0; int bass = -1; };   // root/bass = Tonklasse 0..11

inline const std::vector<const char*>& qualityNames()
{
    static const std::vector<const char*> n = { "", "m", "dim", "aug", "sus2", "sus4", "7", "maj7", "m7", "m7b5", "5", "(Ton)" };
    return n;
}

inline Result detect (std::vector<int> notes)
{
    Result r;
    if (notes.empty()) return r;
    std::sort (notes.begin(), notes.end());
    r.bass = posMod (notes.front(), 12);
    std::vector<int> pcs;
    for (int n : notes) { const int pc = posMod (n, 12); if (std::find (pcs.begin(), pcs.end(), pc) == pcs.end()) pcs.push_back (pc); }
    if (pcs.size() == 1) { r.root = pcs[0]; r.quality = 11; return r; }
    // Schablonen (Intervalle über dem Grundton), bevorzugt in dieser Reihenfolge
    struct T { int q; std::vector<int> iv; };
    static const std::vector<T> tpl {
        { 7, { 0, 4, 7, 11 } }, { 6, { 0, 4, 7, 10 } }, { 8, { 0, 3, 7, 10 } }, { 9, { 0, 3, 6, 10 } },
        { 0, { 0, 4, 7 } }, { 1, { 0, 3, 7 } }, { 2, { 0, 3, 6 } }, { 3, { 0, 4, 8 } }, { 5, { 0, 5, 7 } }, { 4, { 0, 2, 7 } },
        { 10, { 0, 7 } }, { 0, { 0, 4 } }, { 1, { 0, 3 } } };
    int bestScore = -100;
    for (int cand : pcs)
        for (auto& t : tpl)
        {
            int hit = 0, miss = 0;
            for (int iv : t.iv) (std::find (pcs.begin(), pcs.end(), posMod (cand + iv, 12)) != pcs.end() ? hit : miss)++;
            const int extra = (int) pcs.size() - hit;
            int score = hit * 10 - miss * 12 - extra * 4 + (cand == r.bass ? 3 : 0) + (int) t.iv.size();
            if (miss > 0) continue;
            if (score > bestScore) { bestScore = score; r.root = cand; r.quality = t.q; }
        }
    if (r.root < 0) { r.root = r.bass; r.quality = 11; }
    // Umkehrung: welcher Akkordton liegt im Bass
    const int b = posMod (r.bass - r.root, 12);
    r.inversion = b == 0 ? 0 : (b == 3 || b == 4 || b == 2 || b == 5) ? 1 : (b == 6 || b == 7 || b == 8) ? 2 : 3;
    return r;
}

inline std::string name (const Result& r)
{
    static const char* nn[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    if (r.root < 0) return "";
    std::string s = nn[posMod (r.root, 12)];
    s += qualityNames()[(size_t) std::clamp (r.quality, 0, 11)];
    if (r.inversion > 0 && r.bass >= 0 && r.quality != 11) { s += "/"; s += nn[posMod (r.bass, 12)]; }
    return s;
}
} // namespace psy::chord
