// Test der Akkord-Bewertung (src/core/ChordScore.h)
#include "core/ChordScore.h"
#include <cassert>
#include <cmath>
#include <cstdio>

using namespace psy;
using namespace psy::chordscore;

static Chord mk (int root, bool minor, int kind = 0, int ext = 0) { Chord c; c.root = root; c.minor = minor; c.kind = kind; c.ext = ext; return c; }
static int failures = 0;
#define CHECK(x) do { if (! (x)) { std::printf ("FEHLER: %s (Zeile %d)\n", #x, __LINE__); ++failures; } } while (0)

int main()
{
    const Chord C = mk (0, false), Am = mk (9, true), Em = mk (4, true), G = mk (7, false), F = mk (5, false), Fs = mk (6, false);
    const int cMajor = (1<<0)|(1<<2)|(1<<4)|(1<<5)|(1<<7)|(1<<9)|(1<<11);

    // Grundgrößen
    CHECK (commonTones (C, Am) == 2);
    CHECK (commonTones (C, Em) == 2);
    CHECK (commonTones (C, Fs) == 0);
    CHECK (voiceLeading (C, Am) == 2);          // G -> A
    CHECK (voiceLeading (C, Em) == 1);          // C -> B
    CHECK (voiceLeading (C, C) == 0);
    CHECK (fifthsDistance (0, 7) == 1);
    CHECK (fifthsDistance (0, 5) == 1);
    CHECK (fifthsDistance (0, 6) == 6);
    CHECK (fifthsDistance (0, 2) == 2);
    CHECK (scaleFit (C, cMajor) == 1.0f);
    CHECK (scaleFit (Fs, cMajor) < 0.5f);
    CHECK (function (C, 0) == Tonic && function (F, 0) == Subdominant && function (G, 0) == Dominant);
    CHECK (tension (mk (11, false, 1)) > tension (C));   // vermindert > Dur

    // Ersatz für F zwischen C und G, wenig Farbe: alles leitereigen, beste Kandidaten weich
    Weights calm; calm.surprise = 0.2f; calm.colour = 0.0f; calm.courage = 0.0f;
    auto alt = alternatives (&C, F, &G, cMajor, 0, calm, 8);
    CHECK (alt.size() == 8);
    for (auto& a : alt) CHECK (a.why.fit == 1.0f);
    for (auto& a : alt) CHECK (! a.chord.sameHarmony (F));
    for (size_t i = 1; i < alt.size(); ++i) CHECK (alt[i - 1].score >= alt[i].score);

    // Kadenz-Klassiker: Dm (ii) zwischen C und G gehört zu den besten zwölf
    {
        auto a12 = alternatives (&C, F, &G, cMajor, 0, calm, 12);
        bool dm = false;
        for (auto& a : a12) dm |= a.chord.root == 2 && a.chord.minor && a.chord.kind == 0;
        CHECK (dm);
    }

    // Farbig erlaubt fremde Töne unter den besten
    Weights colourful; colourful.colour = 1.0f; colourful.courage = 0.6f; colourful.surprise = 0.8f;
    auto alt2 = alternatives (&C, F, &G, cMajor, 0, colourful, 24);
    bool foreign = false;
    for (auto& a : alt2) foreign |= a.why.fit < 1.0f;
    CHECK (foreign);

    // Zufall reproduzierbar, spread 0 = der beste
    CHECK (pick (alt, 42, 0.5f) == pick (alt, 42, 0.5f));
    int best = 0;
    for (uint32_t s = 0; s < 50; ++s) best += pick (alt, s, 0.0f) == 0 ? 1 : 0;
    CHECK (best >= 45);
    bool varied = false;
    for (uint32_t s = 0; s < 50; ++s) varied |= pick (alt, s, 1.0f) != pick (alt, 0, 1.0f);
    CHECK (varied);

    // Ohne Nachbarn: Tonika bevorzugt
    auto solo = alternatives (nullptr, G, nullptr, cMajor, 0, calm, 3);
    CHECK (solo.front().why.func == Tonic);

    if (failures == 0) std::printf ("chordscore_test: alle Prüfungen bestanden\n");
    return failures == 0 ? 0 : 1;
}
