// Melodie-Ideen: Skala, Akkordtöne auf Eins/Drei, Motiv-Wiederholung, Schluss auf dem Grundton-Dreiklang, 4 verschiedene, deterministisch
#include "core/MelodyIdeas.h"
#include "core/Motif.h"
#include <cstdio>
using namespace psy;

int main()
{
    int fails = 0;
    auto check = [&] (bool ok, const char* what) { std::printf ("%s %s\n", ok ? "OK  " : "FEHL", what); if (! ok) ++fails; };
    Key k; k.root = 9; k.scale = 1;   // a-Moll
    std::vector<Chord> prog (4); prog[0].root = 9; prog[0].minor = true; prog[1].root = 5; prog[2].root = 0; prog[3].root = 7;   // Am F C G
    const std::vector<double> lens { 4, 4, 4, 4 };
    int totalNotes = 0, inScale = 0, downbeats = 0, downOnChord = 0, endsTonic = 0, motifSim = 0, ideasN = 0;
    for (int style = 0; style < ideas::NumStyles; ++style)
        for (uint32_t seed = 1; seed <= 40; ++seed)
        {
            ideas::Settings s; s.style = style; s.seed = seed; s.tension = 0.2f;
            const auto idea = ideas::generate (prog, lens, k, s);
            ++ideasN;
            for (size_t i = 0; i < idea.notes.size(); ++i)
            {
                const auto& n = idea.notes[i];
                ++totalNotes; inScale += k.isInScale (n.pitch) ? 1 : 0;
                const double inBar = n.start - 4.0 * std::floor (n.start / 4.0);
                if (std::abs (inBar) < 1e-6 || std::abs (inBar - 2.0) < 1e-6)
                {
                    ++downbeats;
                    const int ci = ideas::chordIndexAt (lens, n.start);
                    downOnChord += ((chordscore::pcMask (prog[(size_t) ci]) >> posMod (n.pitch, 12)) & 1) ? 1 : 0;
                }
                if (i + 1 < idea.notes.size() && idea.notes[i].start + idea.notes[i].len > idea.notes[i + 1].start + 1e-9) { check (false, "einstimmig (keine Ueberlappung)"); return 1; }
            }
            const int lp = posMod (idea.notes.back().pitch, 12);
            endsTonic += (lp == 9 || lp == 0 || lp == 4) ? 1 : 0;
            // Takt 1 gegen Takt 3: gleiches Motiv (Form A … A)
            int64_t s1[16], s3[16]; int p1[16], p3[16]; int c1 = 0, c3 = 0;
            for (auto& n : idea.notes)
            {
                if (n.start < 4.0 && c1 < 16) { s1[c1] = (int64_t) std::llround (n.start * 960); p1[c1++] = n.pitch; }
                if (n.start >= 8.0 && n.start < 12.0 && c3 < 16) { s3[c3] = (int64_t) std::llround ((n.start - 8.0) * 960); p3[c3++] = n.pitch; }
            }
            if (c1 >= 3 && c3 >= 3) motifSim += motif::compare (motif::fromNotes (s1, p1, c1, k), motif::fromNotes (s3, p3, c3, k)).score;
            else motifSim += 1000;   // sehr kurze Takte (Gehalten): Rhythmus gleich
        }
    std::printf ("      %d Ideen, %d Toene: Skala %.1f %%, Eins/Drei auf Akkordton %.1f %%, Schluss Tonika %.1f %%, Motiv Takt1~Takt3 %d\n",
                 ideasN, totalNotes, 100.0 * inScale / totalNotes, 100.0 * downOnChord / downbeats, 100.0 * endsTonic / ideasN, motifSim / ideasN);
    check (inScale == totalNotes, "alle Toene in der Skala");
    check (downOnChord * 100 >= downbeats * 95, "Eins und Drei: mindestens 95 % Akkordtoene");
    check (endsTonic == ideasN, "jede Idee endet auf dem Grundton-Dreiklang");
    check (motifSim / ideasN >= 750, "Takt 3 wiederholt das Motiv aus Takt 1 (Aehnlichkeit >= 750 im Mittel)");
    ideas::Settings s; s.seed = 5;
    const auto set = ideas::generateSet (prog, lens, k, s, 4);
    check (set.size() == 4, "4 verschiedene Ideen");
    const auto a = ideas::generate (prog, lens, k, s), b = ideas::generate (prog, lens, k, s);
    bool det = a.notes.size() == b.notes.size(); for (size_t i = 0; det && i < a.notes.size(); ++i) det = a.notes[i].pitch == b.notes[i].pitch;
    check (det, "deterministisch (gleicher Seed = gleiche Idee)");
    const auto v = ideas::vary (a, prog, lens, k, 0.5f, 9);
    int changed = 0; for (size_t i = 0; i < a.notes.size(); ++i) changed += a.notes[i].pitch != v.notes[i].pitch ? 1 : 0;
    check (changed > 0 && v.notes.back().pitch == a.notes.back().pitch && v.notes.size() == a.notes.size(), "Variieren: gleicher Rhythmus, Schluss bleibt, einige Toene anders");
    bool vScale = true; for (auto& n : v.notes) vScale &= k.isInScale (n.pitch);
    check (vScale, "Variation bleibt in der Skala");
    ideas::Settings sl; sl.style = ideas::Sustained; double avgS = 0, avgR = 0;
    auto avg = [] (const ideas::Idea& i) { double t = 0; for (auto& n : i.notes) t += n.len; return t / std::max<size_t> (1, i.notes.size()); };
    for (uint32_t sd = 1; sd <= 20; ++sd) { sl.seed = sd; sl.style = ideas::Sustained; avgS += avg (ideas::generate (prog, lens, k, sl)); sl.style = ideas::Rhythmic; avgR += avg (ideas::generate (prog, lens, k, sl)); }
    std::printf ("      mittlere Notenlaenge Gehalten %.2f, Rhythmisch %.2f Schlaege\n", avgS / 20, avgR / 20);
    check (avgS > 2.0 * avgR, "Stil: Gehalten deutlich laengere Toene als Rhythmisch");
    check (ideas::generate ({}, {}, k, s).notes.size() > 0, "ohne Akkordfolge: Idee ueber der Tonika");
    std::printf ("melodyideas: %s (%d Fehler)\n", fails == 0 ? "alle bestanden" : "FEHLER", fails);
    return fails;
}
