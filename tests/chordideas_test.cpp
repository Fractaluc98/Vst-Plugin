// Akkord-Ideenstudio (src/core/ChordIdeas.h): Verschiedenheit, Start auf dem Grundton, Dunkelheit, Charakter, Orgelpunkt, Determinismus.
#include "core/ChordIdeas.h"
#include <cstdio>
#include <set>
using namespace psy::chordideas;
static int fails = 0;
static void check (bool ok, const char* what) { std::printf ("%s  %s\n", ok ? "OK  " : "FEHL", what); if (! ok) ++fails; }
int main()
{
    Settings s; s.tonic = 6; s.character = Psy; s.darkness = 0.6f; s.count = 4; s.seed = 5;
    auto set = generateSet (s, 4);
    check (set.size() == 4, "4 Ideen");
    bool startT = true, len = true, distinct = true;
    for (size_t i = 0; i < set.size(); ++i)
    {
        startT &= set[i].chords[0].root == 6;
        len &= set[i].chords.size() == 4;
        for (size_t j = 0; j < i; ++j) distinct &= ! sameSequence (set[i], set[j]);
        std::printf ("      %s  (Wert %.2f)\n", set[i].why.c_str(), set[i].score);
    }
    check (startT, "jede Folge beginnt auf dem Grundton (F#)");
    check (len, "Länge 4 Akkorde");
    check (distinct, "die 4 Ideen unterscheiden sich in mindestens 2 Akkorden");
    // Dunkelheit wirkt: Mittel der Helligkeit über viele Seeds
    float hell = 0, dunkel = 0;
    for (uint32_t k = 1; k <= 20; ++k)
    {
        Settings a = s; a.seed = k; a.darkness = 0.0f; for (auto& d : generateSet (a, 4)) hell += d.meanBright;
        Settings b = s; b.seed = k; b.darkness = 1.0f; for (auto& d : generateSet (b, 4)) dunkel += d.meanBright;
    }
    std::printf ("      Helligkeit Mittel: Dunkelheit 0 -> %.2f, Dunkelheit 1 -> %.2f\n", hell / 80, dunkel / 80);
    check (dunkel < hell - 0.8f * 80, "Regler Dunkelheit macht die Folgen hörbar dunkler");
    // Charakter: Hitech kehrt öfter zum Grundton zurück, Psy nutzt die phrygische bII
    int hiT = 0, prT = 0, psyB2 = 0;
    for (uint32_t k = 1; k <= 20; ++k)
    {
        Settings h = s; h.seed = k; h.character = Hitech;
        for (auto& d : generateSet (h, 4)) for (auto& c : d.chords) hiT += c.root == 6;
        Settings p = s; p.seed = k; p.character = Progressive;
        for (auto& d : generateSet (p, 4)) for (auto& c : d.chords) prT += c.root == 6;
        Settings q = s; q.seed = k; q.character = Psy;
        for (auto& d : generateSet (q, 4)) for (auto& c : d.chords) psyB2 += c.root == 7;
    }
    std::printf ("      Grundton-Akkorde: Hitech %d, Progressive %d; bII bei Psy: %d\n", hiT, prT, psyB2);
    check (hiT > prT, "Hitech bleibt öfter auf dem Grundton als Progressive");
    check (psyB2 > 20, "Psytrance nutzt die phrygische bII");
    // Orgelpunkt
    bool ped = true; for (auto& d : set) for (size_t i = 1; i < d.chords.size(); ++i) ped &= d.chords[i].root == 6 || d.chords[i].bass == 6;
    check (ped, "Orgelpunkt: jeder Akkord hat den Grundton im Bass");
    Settings np = s; np.pedal = false;
    bool noPed = true; for (auto& d : generateSet (np, 4)) for (auto& c : d.chords) noPed &= c.bass == -1;
    check (noPed, "ohne Orgelpunkt: kein fester Bass");
    // Determinismus und Variieren
    auto again = generateSet (s, 4);
    bool det = true; for (size_t i = 0; i < 4; ++i) det &= again[i].entries == set[i].entries;
    check (det, "gleicher Seed = gleiche Ideen");
    auto v = vary (set[0], s, 99);
    int diff = 0; for (size_t i = 0; i < v.entries.size(); ++i) diff += v.entries[i] != set[0].entries[i];
    check (diff == 1 && v.entries[0] == set[0].entries[0], "Variieren ändert genau einen Akkord, der erste bleibt");
    // behaltene Ideen werden nicht wiederholt
    auto fresh = generateSet (s, 3, { set[0] });
    bool notDup = true; for (auto& f : fresh) notDup &= ! sameSequence (f, set[0]);
    check (notDup, "neue Ideen wiederholen keine behaltene (Stern)");
    Settings e8 = s; e8.count = 8;
    check (generateSet (e8, 4)[0].chords.size() == 8, "8 Akkorde möglich");
    // Statistik-Genres (Chordonomicon): Pop in Dur, Reggae in Moll, Jazz; Mut macht ungewöhnlicher
    {
        Settings p; p.tonic = 0; p.character = Pop; p.minorMode = false; p.darkness = 0.2f; p.pedal = false; p.seed = 3; p.mut = 0.2f;
        auto set = generateSet (p, 4);
        bool startC = true; std::set<int> roots;
        for (auto& d : set) { startC &= d.chords[0].root == 0 && ! d.chords[0].minor; for (auto& c : d.chords) roots.insert (c.root); std::printf ("      Pop: %s\n", d.why.c_str()); }
        check (startC, "Pop (Dur): jede Folge beginnt auf C-Dur");
        check (roots.count (5) || roots.count (7), "Pop: typische Stufen IV/V kommen vor");
        Settings r = p; r.character = Reggae; r.minorMode = true; r.tonic = 9;
        auto rs = generateSet (r, 4);
        bool startAm = true; for (auto& d : rs) { startAm &= d.chords[0].root == 9 && d.chords[0].minor; std::printf ("      Reggae: %s\n", d.why.c_str()); }
        check (startAm, "Reggae (Moll): jede Folge beginnt auf a-Moll");
        Settings j = p; j.character = Jazz; for (auto& d : generateSet (j, 2)) std::printf ("      Jazz: %s\n", d.why.c_str());
        auto again = generateSet (p, 4); bool det = true; for (size_t i = 0; i < 4; ++i) det &= again[i].entries == set[i].entries;
        check (det, "Statistik-Genres: gleicher Seed = gleiche Folgen");
        float t0 = 0, t1 = 0;
        for (uint32_t k = 1; k <= 15; ++k)
        {
            Settings a = p; a.seed = k; a.mut = 0.0f; for (auto& d : generateSet (a, 4)) t0 += d.typical;
            Settings b = p; b.seed = k; b.mut = 1.0f; for (auto& d : generateSet (b, 4)) t1 += d.typical;
        }
        std::printf ("      Pop typisch: Mut 0 -> %.2f, Mut 1 -> %.2f\n", t0 / 60, t1 / 60);
        check (t1 < t0, "Mut macht die Folgen ungewöhnlicher");
        auto v = vary (set[0], p, 5); int diff = 0; for (size_t i = 0; i < v.entries.size(); ++i) diff += v.entries[i] != set[0].entries[i];
        check (diff == 1, "Variieren auch bei Statistik-Genres");
    }
    std::printf ("Akkord-Ideen: %s (%d Fehler)\n", fails == 0 ? "alle bestanden" : "FEHLER", fails);
    return fails;
}
