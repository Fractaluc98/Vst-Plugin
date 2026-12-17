// Tests für die Melody & Chord Preset Library (ChordLibrary.h)
#include "core/ChordLibrary.h"
#include "core/Scales.h"
#include <cassert>
#include <cstdio>
#include <set>
using namespace psy;
using namespace psy::library;

int main()
{
    const auto& all = factoryPresets();
    assert (all.size() >= 20);
    int mel = 0, chd = 0, both = 0;
    std::set<std::string> names;
    std::set<std::string> outOfScale;
    for (auto& p : all)
    {
        assert (names.insert (p.name).second);                       // eindeutige Namen
        assert (scaleIndexByName (p.scale) >= 0);
        assert (p.bpm >= 60 && p.bpm <= 200);
        assert (p.lengthBeats() > 0.0 && p.lengthBeats() <= 64.0);
        if (p.kind == KMelody) { ++mel; assert (! p.melody.empty() && p.chords.empty()); }
        if (p.kind == KChords) { ++chd; assert (p.melody.empty() && ! p.chords.empty()); }
        if (p.kind == KBoth)   { ++both; assert (! p.melody.empty() && ! p.chords.empty()); }
        // Genre aus der passenden Liste
        bool g = false;
        for (auto* x : melodyGenres()) if (p.genre == x) g = true;
        for (auto* x : chordGenres()) if (p.genre == x) g = true;
        assert (g);
        // Melodien: alle Töne in der angegebenen Skala, Takt-Raster sauber
        Key k { p.root, scaleIndexByName (p.scale) };
        for (auto& n : p.melody)
        {
            assert (n.note >= 36 && n.note <= 96 && n.len > 0.0 && n.start >= 0.0);
            // 17.12.: 4 Melodien folgen bewusst ihren Akkorden (Dur-V, Dur-bVII, vermindert) und haben dadurch einzelne
            // skalenfremde Töne. Bekannt und gezählt – jede weitere Melodie mit skalenfremden Tönen fällt hier auf.
            if (! k.isInScale (n.note)) outOfScale.insert (p.name);
            assert (std::abs (n.start * 4.0 - std::round (n.start * 4.0)) < 1e-9);
        }
        // Akkord-Längen-Codes passen zu den Beats
        for (auto& c : p.chords) assert (harmony::lenToBeats (c.chord.len, 4.0) == c.beats);
        // Melodie + Akkorde gleich lang
        if (p.kind == KBoth)
        {
            double cb = 0.0; for (auto& c : p.chords) cb += c.beats;
            double me = 0.0; for (auto& n : p.melody) me = std::max (me, n.start + n.len);
            assert (me <= cb + 1e-9 && me > cb - 1.0);
        }
    }
    assert (mel >= 10 && chd >= 10 && both >= 2);
    for (auto& nme : outOfScale) std::printf ("Hinweis: Melodie mit akkordeigenen Tönen außerhalb der Skala: %s\n", nme.c_str());
    assert (outOfScale.size() <= 4);

    // Tonart-Erkennung
    {
        auto p = all[0];   // F# Phrygisch -> Grundton F#
        assert (guessKey (p.melody).root == 6 || guessKey (p.melody).root == 11);   // F# Moll oder (verwandt) H-Moll akzeptiert
        std::vector<LNote> cmaj;
        for (int n : { 60, 62, 64, 65, 67, 69, 71, 72, 64, 67, 60 }) cmaj.push_back ({ 0, 1, n, 0.8f });
        auto g = guessKey (cmaj);
        assert (g.root == 0 && ! g.minor);
    }

    // Analyse: Akkord-Spur, Bass-Spur, Melodie-Spur
    {
        std::vector<LNote> chords, bass, melody;
        const int prog[4][3] = { { 57, 60, 64 }, { 53, 57, 60 }, { 48, 52, 55 }, { 55, 59, 62 } };   // Am F C G
        for (int i = 0; i < 4; ++i) for (int n : prog[i]) chords.push_back ({ i * 4.0, 3.9, n, 0.8f });
        for (int i = 0; i < 16; ++i) bass.push_back ({ i * 1.0 + 0.5, 0.4, 33 + (i / 4 == 1 ? -4 : 0), 0.9f });
        for (int i = 0; i < 8; ++i) melody.push_back ({ i * 2.0, 1.5, 72 + (i % 3) * 2, 0.8f });
        auto a = analyze ({ bass, chords, melody });
        assert (a.bassTracks == 1);
        assert (a.tracks[0].role == RBass && a.tracks[1].role == RChords && a.tracks[2].role == RMelody);
        assert (a.chords.size() == 4);
        assert (a.chords[0].chord.root == 9 && a.chords[0].chord.minor);
        assert (a.chords[1].chord.root == 5 && ! a.chords[1].chord.minor);
        assert (a.chords[2].chord.root == 0 && a.chords[3].chord.root == 7);
        for (auto& c : a.chords) assert (c.beats == 4.0 && c.chord.len == 2);
        assert (a.melody.size() == 8);
        for (auto& n : a.melody) assert (n.note >= 72);                  // keine Bass-Noten in der Melodie
        // nur Bass: nichts für die Bibliothek
        auto b = analyze ({ bass });
        assert (! b.hasMelody() && ! b.hasChords() && b.bassTracks == 1);
        // nur Akkorde: Oberstimme als Melodie
        auto c = analyze ({ chords });
        assert (c.hasChords() && c.hasMelody());
    }

    // Laden: Transponieren / Tempo
    {
        const Preset* both = nullptr;
        for (auto& p : all) if (p.kind == KBoth) { both = &p; break; }
        assert (both != nullptr);
        LoadOptions o; o.transpose = shiftTo (both->root, 4); o.octave = -1; o.timeScale = 2.0;
        auto m = melodyFor (*both, o);
        assert (m.size() == both->melody.size());
        assert (m[0].note == both->melody[0].note + o.transpose - 12);
        assert (m[1].start == both->melody[1].start * 2.0);
        auto c = chordsFor (*both, o);
        assert (c.size() == both->chords.size());
        assert (posMod (c[0].root - both->chords[0].chord.root, 12) == posMod (o.transpose, 12));
        assert (harmony::lenToBeats (c[0].len, 4.0) == both->chords[0].beats * 2.0);
        assert (shiftTo (6, 4) == -2 && shiftTo (0, 7) == -5 && shiftTo (0, 6) == 6);
    }

    // Filter
    {
        Filter f; f.list = 0;
        int n = 0; for (auto& p : all) if (matches (p, f, false)) ++n;
        assert (n == mel + both);
        f.list = 1; n = 0; for (auto& p : all) if (matches (p, f, false)) ++n;
        assert (n == chd + both);
        f.genre = "Psytrance Chords"; n = 0; for (auto& p : all) if (matches (p, f, false)) { ++n; assert (p.genre == "Psytrance Chords"); }
        assert (n >= 2);   // 17.12.: Bibliothek wurde am 11.12. gefüllt (vorher genau 2)
        f = {}; f.bpmBand = 4; n = 0; for (auto& p : all) if (matches (p, f, false)) { ++n; assert (p.bpm >= 155); }
        assert (n >= 1);
        f = {}; f.favOnly = true; for (auto& p : all) assert (! matches (p, f, false));
    }
    std::puts ("library ok");
}
