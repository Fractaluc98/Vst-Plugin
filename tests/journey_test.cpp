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
    // Natürlich: Abstand der Ereignis-Starts für den Tempo-Vergleich
    const auto natural = ev;
    s.barsPerChapter = 4;
    ev = journey::build (66, s, k);
    // feste Länge: Reise-Tempo bleibt (keine Stauchung), jedes Kapitel ist ein Vielfaches von 4 Takten (mindestens 4 Takte)
    {
        double chStart[7] = {}, chEnd[7] = {}; bool seen[7] = {};
        for (size_t i = 0; i < ev.size(); ++i)
        {
            const int c = ev[i].chapter;
            if (! seen[c]) { seen[c] = true; chStart[c] = ev[i].start; }
            chEnd[c] = (i + 1 < ev.size()) ? ev[i + 1].start : journey::totalLength (ev);
        }
        for (int c = 0; c < 7; ++c)
        {
            const double span = chEnd[c] - chStart[c];
            assert (span >= 16.0 - 1e-6 && std::abs (std::fmod (span + 1e-9, 16.0)) < 1e-6);
        }
        // gleiche Ereignis-Abstände wie „Natürlich“ innerhalb eines Kapitels (bis auf das Auffüllen am Kapitel-Ende)
        assert (ev.size() == natural.size());
        for (size_t i = 0; i + 1 < ev.size(); ++i)
            if (ev[i].chapter == ev[i + 1].chapter)
                assert (std::abs ((ev[i + 1].start - ev[i].start) - (natural[i + 1].start - natural[i].start)) < 1e-6);
        std::cout << "Feste Laenge 4 Takte: " << journey::totalLength (ev) / 4.0 << " Takte, Tempo wie Natuerlich\n";
    }
    s.chapterMask = 1u << 4; s.barsPerChapter = 0;
    ev = journey::build (66, s, k);
    for (auto& e : ev) assert (e.chapter == 4);
    s.scaleMode = (int) ScaleMode::Constrain; s.chapterMask = 0x7f;
    // Constrain: nichts wird verschoben – jeder Ton ist in der Skala, geschützt (Grundton / prägendes Intervall) oder fällt weg
    for (auto& e : journey::build (66, s, k)) for (int n : e.notes) assert (k.isInScale (n) || posMod (n - 66, 12) == 0 || e.index >= 0);
    std::cout << "journey ok\n";
}
