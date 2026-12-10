// Phase B4: mehrstimmige MIDI-Noten -> einstimmige Melodie (Skyline)
#include "core/PhraseConvert.h"
#include <cassert>
#include <cstdio>
using namespace psy::phrase;
int main()
{
    const int q = kPPQ;
    // Akkord C-E-G mit Melodie G darüber, dann Melodie A (Akkord klingt weiter), dann Bass-Ton allein, dann überlappende Melodie
    std::vector<RawNote> in {
        { 0, 4 * q, 48, 80 }, { 0, 4 * q, 52, 80 }, { 0, 4 * q, 55, 80 }, { 0, q, 67, 100 },   // Einsatz 0: höchster = 67
        { q, q, 69, 100 },                                                                     // Melodie
        { q + q / 2, q / 2, 50, 70 },                                                          // tiefer Ton unter klingender 69 -> ignoriert
        { 2 * q, 2 * q, 71, 100 }, { 3 * q, q, 72, 100 },                                      // 71 überlappt 72 -> 71 endet bei 3q
        { 5 * q, q, 40, 60 },                                                                  // allein (Pause darüber) -> zählt
    };
    const auto ph = skylineMelody (in);
    std::vector<int> pitches; for (auto& n : ph.notes) pitches.push_back (n.pitch);
    for (int p : pitches) std::printf ("%d ", p);
    std::printf ("\n");
    assert ((pitches == std::vector<int> { 67, 69, 71, 72, 40 }));
    assert (ph.notes[2].length == q);                 // 71 auf 1 Viertel gekürzt
    assert (ph.length == 8 * q);                       // 2 Takte
    for (size_t i = 1; i < ph.notes.size(); ++i) assert (ph.notes[i - 1].end() <= ph.notes[i].start);   // einstimmig
    assert (validate (ph) == Ok);
    assert (skylineMelody ({}).notes.empty());
    std::printf ("skyline ok\n");
}
