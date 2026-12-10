// DIALOG „Motiv-Antwort“ (Melody 2.0 C3): Rhythmus wie gespielt, Motiv erkennbar, Schluss stabil, leitereigen
#include "core/Dialog.h"
#include "core/Motif.h"
#include <cassert>
#include <cstdio>
using namespace psy;
int main()
{
    Key k; k.root = 6; k.scale = 1;   // f#-Moll
    std::vector<dialog::NoteIn> in;
    const int ps[] = { 66, 69, 68, 66, 61, 62, 64, 68 };
    for (int i = 0; i < 8; ++i) in.push_back ({ 0.5 * i, 0.4, ps[i], 0.8f });
    dialog::Settings s; s.type = dialog::MotifAnswer; s.chaos = 0.2f;
    const auto out = dialog::respond (in, s, k, 7);
    const auto out2 = dialog::respond (in, s, k, 99);
    assert (out.size() == 8);
    for (auto& n : out) assert (k.isInScale (n.note));
    for (size_t i = 0; i < 8; ++i) assert (std::abs (out[i].beat - 0.5 * i) < 1e-9);   // Rhythmus wie gespielt (Raster 1/16)
    const int last = posMod (out.back().note, 12);
    assert (last == 6 || last == 9 || last == 1);                                        // f# a c# (Tonika-Dreiklang)
    for (size_t i = 0; i < out.size(); ++i) assert (out[i].note == out2[i].note);        // unabhängig vom Zufall
    int64_t st[8], st2[8]; int p1[8], p2[8];
    for (int i = 0; i < 8; ++i) { st[i] = st2[i] = i * 480; p1[i] = ps[i]; p2[i] = out[(size_t) i].note; }
    const int sim = motif::compare (motif::fromNotes (st, p1, 8, k), motif::fromNotes (st2, p2, 8, k)).score;
    std::printf ("Motiv-Antwort:"); for (auto& n : out) std::printf (" %d", n.note); std::printf ("  Aehnlichkeit %d\n", sim);
    assert (sim >= 500 && sim < 1000);
    assert (std::string (dialog::responseNames()[dialog::MotifAnswer]).find ("Motiv") != std::string::npos);
    assert ((int) dialog::responseNames().size() == dialog::NumResponses);
    std::printf ("dialog_motif ok\n");
}
