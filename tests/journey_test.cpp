#include "core/Journey.h"
#include <cassert>
#include <iostream>
using namespace psy;
int main()
{
    Key k; k.root = 6; k.scale = 0;
    journey::Settings s;
    auto ev = journey::build (66, s, k);
    assert (! ev.empty());
    int perChapter[7] = {};
    for (auto& e : ev) { perChapter[e.chapter]++; assert (! e.notes.empty()); for (int n : e.notes) assert (n >= 0 && n <= 127); if (e.cluster && s.softCluster) assert (e.notes.size() <= 4); }
    for (int c = 0; c < 7; ++c) { assert (perChapter[c] > 0); std::cout << journey::chapterNames()[c] << ": " << perChapter[c] << " Ereignisse, " << journey::naturalChapterSteps (c) << " Schritte\n"; }
    std::cout << "Gesamt (1/8): " << journey::totalLength (ev) / 4.0 << " Takte\n"; assert (std::abs (std::fmod (journey::totalLength (ev), 4.0)) < 1e-6);
    s.barsPerChapter = 4;
    ev = journey::build (66, s, k);
    assert (std::abs (journey::totalLength (ev) - 7 * 16.0) < 1e-6);
    s.chapterMask = 1u << 4; s.barsPerChapter = 0;
    ev = journey::build (66, s, k);
    for (auto& e : ev) assert (e.chapter == 4);
    s.scaleMode = (int) ScaleMode::Constrain; s.chapterMask = 0x7f;
    // Constrain: nichts wird verschoben – jeder Ton ist in der Skala, geschützt (Grundton / prägendes Intervall) oder fällt weg
    for (auto& e : journey::build (66, s, k)) for (int n : e.notes) assert (k.isInScale (n) || posMod (n - 66, 12) == 0 || e.index >= 0);
    std::cout << "journey ok\n";
}
