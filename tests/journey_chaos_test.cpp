// Stern-Reise mit Intelligenz <-> Chaos: immer in der Skala, keine Sprünge über eine Oktave,
// Kapitel-Längen bleiben gleich, gleicher Würfel = gleiche Melodie.
#include "core/Journey.h"
#include <cassert>
#include <cmath>
#include <iostream>
using namespace psy;
int main()
{
    for (int mode = 0; mode < 3; ++mode)
    for (int scale = 0; scale < 4; ++scale)
    for (int bars : { 0, 2 })
    for (float ch : { 0.15f, 0.5f, 0.85f, 1.0f })
    for (uint32_t seed = 1; seed < 40; ++seed)
    {
        Key k; k.root = 6; k.scale = scale;
        journey::Settings s0; s0.barsPerChapter = bars; s0.scaleMode = mode;
        journey::Settings s = s0; s.chaos = ch; s.seed = seed;
        const auto base = journey::build (66, s0, k);
        const auto ev = journey::build (66, s, k);
        assert (! ev.empty());
        assert (std::abs (journey::totalLength (base) - journey::totalLength (ev)) < 1e-6);
        // Kapitelgrenzen gleich
        for (int c = 0; c < 7; ++c)
        {
            double a0 = 1e9, a1 = 0, b0 = 1e9, b1 = 0;
            for (auto& e : base) if (e.chapter == c) { a0 = std::min (a0, e.start); a1 = std::max (a1, e.start + e.length); }
            for (auto& e : ev)   if (e.chapter == c) { b0 = std::min (b0, e.start); b1 = std::max (b1, e.start + e.length); }
            assert (std::abs (a0 - b0) < 1e-6 && std::abs (a1 - b1) < 1e-6);
        }
        int prev = -1, prevCh = -1; double prevEnd = 0;
        for (auto& e : ev)
        {
            if (e.chapter != prevCh || e.cluster) prev = -1;
            prevCh = e.chapter;
            assert (e.length > 0.0 && e.start >= prevEnd - 1e-6);   // keine Überlappung
            prevEnd = e.start + e.length;
            for (int n : e.notes) { assert (n >= 0 && n <= 127); if (mode == (int) ScaleMode::Constrain) assert (k.isInScale (n) || posMod (n - 66, 12) == 0); }
            if (e.notes.size() == 1 && ! e.cluster)
            {
                if (prev >= 0 && std::abs (e.notes[0] - prev) > 12) { std::cout << "Sprung " << prev << "->" << e.notes[0] << " Kapitel " << e.chapter << " bei " << e.start << " scale " << scale << " ch " << ch << " seed " << seed << " mode " << mode << std::endl; assert (false); }
                prev = e.notes[0];
            }
        }
        const auto again = journey::build (66, s, k);
        assert (again.size() == ev.size());
        for (size_t i = 0; i < ev.size(); ++i) assert (again[i].notes == ev[i].notes && again[i].start == ev[i].start);
    }
    // anderer Würfel -> andere Melodie
    Key k; journey::Settings a; a.chaos = 0.6f; a.seed = 3; auto b = a; b.seed = 4;
    const auto x = journey::build (60, a, k), y = journey::build (60, b, k);
    bool differ = x.size() != y.size();
    for (size_t i = 0; ! differ && i < x.size(); ++i) differ = x[i].notes != y[i].notes;
    assert (differ);
    // Chaos 0 = unverändert
    journey::Settings z; z.seed = 99;
    assert (journey::build (60, z, k).size() == journey::build (60, journey::Settings {}, k).size());
    std::cout << "journey chaos ok\n";
    // Beispiel ausgeben: Kapitel 1 (Spirale) mit 50 % Chaos
    journey::Settings d; d.chaos = 0.5f; d.seed = 7; d.chapterMask = 1;
    for (auto& e : journey::build (60, d, k)) std::cout << e.start << ":" << e.notes[0] << "(" << e.length << ") ";
    std::cout << "\n";
}
