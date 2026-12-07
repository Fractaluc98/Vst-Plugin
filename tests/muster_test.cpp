#include "../src/core/Muster.h"
#include <cassert>
#include <cstdio>
using namespace psy;
static void show (const char* t, const std::vector<int>& v)
{ static const char* N[]={"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"}; std::printf ("%-22s", t); for (int x : v) std::printf ("%s%d ", N[x%12], x/12-2); std::printf ("\n"); }
int main()
{
    Key key; key.root = 0; key.scale = 0;
    MusterSettings s;
    for (int r = 0; r < 8; ++r) { s.muster = Muster::Stern; s.ray = r; show (rayNames()[r], musterSequence (60, s, key)); }
    s.ray = 5; s.positivePole = false; show ("Quarten Pol -", musterSequence (60, s, key));
    s.positivePole = true; s.muster = Muster::Torus; show ("Torus +", musterSequence (60, s, key));
    s.positivePole = false; show ("Torus -", musterSequence (57, s, key));
    s.positivePole = true; s.muster = Muster::Helix; s.octaves = 2; show ("Helix", musterSequence (60, s, key));
    s.muster = Muster::Coltrane; s.octaves = 1; show ("Coltrane", musterSequence (60, s, key));
    s.muster = Muster::Messiaen; s.messiaen = 1; show ("Messiaen 2", musterSequence (60, s, key));
    s.muster = Muster::Stern; s.ray = 5; s.scaleMode = (int) ScaleMode::Constrain; show ("Quarten eingerastet", musterSequence (60, s, key));
    Chord c { 0, false };
    assert (applyPLR (c, 'R').root == 9 && applyPLR (c, 'R').minor);
    assert (applyPLR (c, 'L').root == 4 && applyPLR (c, 'L').minor);
    assert (applyPLR (c, 'P').minor && applyPLR (applyPLR (c, 'L'), 'L').root == 0);
    assert (keySignature (7, false) == 1 && keySignature (9, true) == 0 && keySignature (5, false) == -1);
    std::puts ("muster ok");
}
