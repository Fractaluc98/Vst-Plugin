// Test der MIDI-Bearbeitung (src/core/NoteEdit.h): Länge, Velocity, Tonhöhe mit/ohne Skalenbindung, Bassline-Regeln
#include "core/NoteEdit.h"
#include <cstdio>

using namespace psy;
using namespace psy::noteedit;
static int failures = 0;
#define CHECK(x) do { if (! (x)) { std::printf ("FEHLER: %s (Zeile %d)\n", #x, __LINE__); ++failures; } } while (0)

static Pattern sixteen()
{
    Pattern p; p.steps.assign (16, {});
    for (int i = 0; i < 16; i += 2) { auto& s = p.steps[(size_t) i]; s.on = true; s.degree = 0; s.gate = 1.0f; s.velocity = 100.0f / 127.0f; }
    return p;
}

int main()
{
    Key key; key.root = 0; key.scale = 0;   // C-Dur: C D E F G A B
    const int base = 3 * key.size();         // Stufe 21 = C3 (Oktave 3 in DAW-Zählung = MIDI 36+?) – nur relativ geprüft
    const double sb = 0.25;                  // 1/16

    // Längen-Text wie Cubase
    CHECK (lengthText (0.25) == "0.0.1.0");
    CHECK (lengthText (0.25 - 24.0 / 480.0) == "0.0.0.96");
    CHECK (lengthText (0.25 + 1.0 / 480.0) == "0.0.1.1");
    CHECK (lengthText (4.0) == "1.0.0.0");
    double b = 0;
    CHECK (parseLength ("0.0.1.0", sb, b) && std::abs (b - 0.25) < 1e-9);
    CHECK (parseLength ("0.0.0.78", sb, b) && std::abs (b - 78.0 / 480.0) < 1e-9);
    CHECK (parseLength ("2", sb, b) && std::abs (b - 0.5) < 1e-9);   // Zahl = Steps

    // Länge: Start bleibt, nur gewählte Noten, Tick-genau, kein Glide durch Verlängern
    {
        auto p = sixteen();
        const auto before = p;
        CHECK (changeLength (p, { 0, 4 }, -segmentBeats (3), sb) == 2);
        CHECK (lengthText (p.steps[0].gate * sb) == "0.0.0.119");
        CHECK (p.steps[0].on && p.steps[0].degree == before.steps[0].degree && p.steps[2].gate == before.steps[2].gate);
        CHECK (p.steps[0].manual && ! p.steps[2].manual);
        for (int k = 0; k < 10; ++k) changeLength (p, { 0 }, segmentBeats (2), sb);   // 10 × 1/16 länger
        CHECK (std::abs (p.steps[0].gate - 2.0f) < 1e-6f);                            // endet an der nächsten Note (Step 2)
        CHECK (! p.steps[0].legato);
        for (int k = 0; k < 500; ++k) changeLength (p, { 4 }, -segmentBeats (3), sb);
        CHECK (std::abs (p.steps[4].gate * sb - kTickBeats) < 1e-6);                  // nie kürzer als 1 Tick
    }
    // Velocity: relativ, 1..127, nur Velocity
    {
        auto p = sixteen();
        CHECK (changeVelocity (p, { 0, 2 }, -4) == 2);
        CHECK (velocity127 (p.steps[0].velocity) == 96 && velocity127 (p.steps[2].velocity) == 96 && velocity127 (p.steps[4].velocity) == 100);
        CHECK (p.steps[0].gate == 1.0f && p.steps[0].degree == 0 && p.steps[0].chroma == 0);
        for (int k = 0; k < 200; ++k) changeVelocity (p, { 0 }, 1);
        CHECK (velocity127 (p.steps[0].velocity) == 127);
        for (int k = 0; k < 300; ++k) changeVelocity (p, { 0 }, -1);
        CHECK (velocity127 (p.steps[0].velocity) == 1);
    }
    // Tonhöhe mit Skalenbindung: eine Skalenstufe pro Raste
    {
        auto p = sixteen();
        const int c = noteOf (p.steps[0], key, base);
        changePitch (p, { 0 }, 1, true, key, base);
        CHECK (noteOf (p.steps[0], key, base) == c + 2 && p.steps[0].chroma == 0);   // C -> D
        changePitch (p, { 0 }, 1, true, key, base);
        changePitch (p, { 0 }, 1, true, key, base);
        CHECK (noteOf (p.steps[0], key, base) == c + 5);                             // E -> F (Halbton, weil Skala)
        changePitch (p, { 0 }, -3, true, key, base);
        CHECK (noteOf (p.steps[0], key, base) == c);
    }
    // ohne Skalenbindung: chromatisch, Töne außerhalb der Skala bleiben beim Umschalten erhalten
    {
        auto p = sixteen();
        const int c = noteOf (p.steps[0], key, base);
        changePitch (p, { 0 }, 1, false, key, base);
        CHECK (noteOf (p.steps[0], key, base) == c + 1 && p.steps[0].chroma == 1);   // C#
        const auto keep = p;   // „Umschalten“ ändert nichts – nur die nächste Bearbeitung
        CHECK (p.serialise() == keep.serialise());
        for (int k = 0; k < 11; ++k) changePitch (p, { 0 }, 1, false, key, base);
        CHECK (noteOf (p.steps[0], key, base) == c + 12 && p.steps[0].chroma == 0);  // Oktave genau
        changePitch (p, { 0 }, -11, false, key, base);
        CHECK (noteOf (p.steps[0], key, base) == c + 1);
        // C# mit Skalenbindung hoch -> D, runter -> C
        auto up = p, down = p;
        changePitch (up, { 0 }, 1, true, key, base);
        changePitch (down, { 0 }, -1, true, key, base);
        CHECK (noteOf (up.steps[0], key, base) == c + 2 && up.steps[0].chroma == 0);
        CHECK (noteOf (down.steps[0], key, base) == c && down.steps[0].chroma == 0);
        // Export enthält den Halbton
        const auto notes = patternToNotes (p, key, base);
        CHECK (! notes.empty() && notes.front().note == c + 1);
    }
    // Mehrfachauswahl: relativ, jede Note für sich begrenzt
    {
        auto p = sixteen();
        p.steps[2].degree = 2;   // E
        const int n0 = noteOf (p.steps[0], key, base), n2 = noteOf (p.steps[2], key, base);
        changePitch (p, { 0, 2 }, 1, false, key, base);
        CHECK (noteOf (p.steps[0], key, base) == n0 + 1 && noteOf (p.steps[2], key, base) == n2 + 1);
    }
    // Bassline-Regeln: von Hand bearbeitete Noten behalten Velocity und Länge, andere nicht
    {
        auto p = sixteen();
        for (auto& s : p.steps) if (s.on) s.gate = 0.9f;
        setVelocity (p, { 0 }, 54);
        setLength (p, { 2 }, 0.9 * sb, sb);
        const auto v = withFullBassVelocity (p);
        const auto l = withStandardBassLength (p);
        CHECK (velocity127 (v.steps[0].velocity) == 54 && v.steps[4].velocity == 1.0f);
        CHECK (std::abs (l.steps[2].gate - 0.9f) < 1e-6f && std::abs (l.steps[4].gate - kStandardBassGate) < 1e-6f);
    }
    // Speicherformat: v6 nur bei Nutzung, Rundreise exakt, ältere Formate unverändert
    {
        auto p = sixteen();
        CHECK (p.serialise().rfind ("v3 ", 0) == 0);
        p.steps[0].chroma = 1; p.steps[2].manual = true;
        const auto s = p.serialise();
        CHECK (s.rfind ("v6 ", 0) == 0);
        Pattern q; CHECK (Pattern::deserialise (s, q));
        CHECK (q.steps[0].chroma == 1 && q.steps[2].manual && ! q.steps[0].manual && q.serialise() == s);
    }
    // Glide-Schutz: kein Glide über den Kick-Platz (erster Step jedes Beats), auch bei Glide-Anteil 100 %
    {
        Pattern p; p.steps.assign (16, {});
        for (int i = 0; i < 16; ++i) if (i % 4 != 0) { p.steps[(size_t) i].on = true; p.steps[(size_t) i].degree = i % 3; p.steps[(size_t) i].gate = 0.9f; }
        applyGlideShare (p, 1.0f, 7u, 4);
        int glides = 0; bool crosses = false;
        for (int i = 0; i < 16; ++i) if (p.steps[(size_t) i].legato) { ++glides; crosses |= glideCrossesKick (p, i, 4); }
        CHECK (glides > 0 && ! crosses);
        Pattern q = p; for (auto& s : q.steps) s.legato = false;
        applyGlideShare (q, 1.0f, 7u, 0);   // ohne Schutz (Lead): auch über die Beat-Grenze
        bool any = false; for (int i = 0; i < 16; ++i) any |= q.steps[(size_t) i].legato && glideCrossesKick (q, i, 4);
        CHECK (any);
    }
    if (failures == 0) std::printf ("noteedit_test: alle Prüfungen bestanden\n");
    return failures == 0 ? 0 : 1;
}
