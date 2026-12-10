// Test der Phrase-Übersetzer (src/core/PhraseConvert.h), Phase A2:
// - alle Bass-Presets: Pattern -> Phrase+Extras -> Pattern exakt gleich (serialise identisch)
// - ohne Extras: musikalischer Inhalt (Start, Länge, Tonhöhe, Velocity, Glide, Lock, Chance) übersteht die Rundreise
// - Einweg-Übersetzer: NoteEvent, ArpEvent, Reise, Helix, Stimme, Beat-Liste
#include "core/FractalucBassPresets.h"
#include "core/PhraseConvert.h"
#include <cstdio>

using namespace psy;
using namespace psy::phrase;
static int failures = 0;
#define CHECK(x) do { if (! (x)) { std::printf ("FEHLER: %s (Zeile %d)\n", #x, __LINE__); ++failures; } } while (0)

static bool sameMusic (const Phrase& a, const Phrase& b)
{
    if (a.notes.size() != b.notes.size() || a.length != b.length) return false;
    for (size_t i = 0; i < a.notes.size(); ++i)
    {
        const auto& x = a.notes[i]; const auto& y = b.notes[i];
        if (x.start != y.start || x.length != y.length || x.pitch != y.pitch || x.velocity != y.velocity || x.prob != y.prob
            || (x.flags & (FLocked | FGlide)) != (y.flags & (FLocked | FGlide)) || x.degree != y.degree || x.origin != y.origin)
            return false;
    }
    return true;
}

int main()
{
    // ---- 1) Pattern-Rundreise über alle Bass-Presets und mehrere Tonarten ----
    {
        int presets = 0, exact = 0, music = 0, valid = 0, notes = 0;
        for (const auto& bp : bassPresets())
        {
            Pattern p;
            if (! Pattern::deserialise (bp.pattern, p)) continue;
            ++presets;
            for (int scale : { 0, 1, 3 })
            {
                PatternMap m; m.key.root = (presets * 5) % 12; m.key.scale = scale; m.baseDegree = 3 * m.key.size();
                PatternExtras ex;
                const auto ph = fromPattern (p, m, &ex);
                notes += (int) ph.notes.size();
                if (validate (ph) == Ok) ++valid;
                if (toPattern (ph, m, &ex).serialise() == p.serialise()) ++exact;
                if (sameMusic (fromPattern (toPattern (ph, m), m), ph)) ++music;
                // Phrase übersteht auch das Speicherformat
                Phrase back; CHECK (parse (serialise (ph), back) && hashOf (back) == hashOf (ph));
            }
        }
        std::printf ("phraseconvert_test: %d Presets x 3 Tonarten, %d Noten, exakt %d, Musik %d, gueltig %d\n", presets, notes, exact, music, valid);
        CHECK (presets >= 274);
        CHECK (exact == presets * 3 && music == presets * 3 && valid == presets * 3);
    }
    // ---- 2) Pattern mit allen Sonderfällen (Halbton, Hand, Roll, Triller, Chance) ----
    {
        Pattern p; p.steps.assign (16, Step {});
        p.steps[0].on = true; p.steps[0].degree = 0; p.steps[0].gate = 1.5f; p.steps[0].legato = true;
        p.steps[3].on = true; p.steps[3].degree = -4; p.steps[3].chroma = 1; p.steps[3].manual = true; p.steps[3].velocity = 0.33f;
        p.steps[5].on = true; p.steps[5].degree = 9; p.steps[5].ratchet = -3; p.steps[5].trill = 2; p.steps[5].subSet = true; p.steps[5].sub = { 0.1f, 0.2f, 0.3f, 0.4f };
        p.steps[8].on = true; p.steps[8].prob = 0.5f; p.steps[8].velVar = 0.2f; p.steps[8].locked = true;
        p.steps[11].degree = 7; p.steps[11].velocity = 0.1f;   // ausgeschaltet, aber mit Daten
        PatternMap m; m.baseDegree = 21;
        PatternExtras ex;
        const auto ph = fromPattern (p, m, &ex);
        CHECK (ph.notes.size() == 4 && ph.length == 16 * 240);
        CHECK (ph.notes[0].length == 360 && (ph.notes[0].flags & FGlide));
        CHECK (ph.notes[1].pitch == m.key.degreeToNote (21 - 4) + 1 && ph.notes[1].origin == Origin::Edited);
        CHECK ((ph.notes[2].flags & FOrnament) && (ph.notes[3].flags & FLocked) && ph.notes[3].prob == 127);
        CHECK (toPattern (ph, m, &ex).serialise() == p.serialise());
        const auto rough = toPattern (ph, m);   // ohne Extras: Musik bleibt, Roll/Triller/ausgeschaltete Daten nicht
        CHECK (rough.steps[3].chroma == 1 && rough.steps[3].degree == -4 && rough.steps[0].legato && ! rough.steps[11].on);
        // Note ohne Stufe: nächster Skalenton + Halbton-Versatz
        Phrase raw; raw.length = 960; Note n; n.start = 240; n.length = 240; n.pitch = 61; n.velocity = 100; raw.notes.push_back (n);
        const auto rp = toPattern (raw, m);
        CHECK (rp.length() == 4 && rp.steps[1].on && m.key.degreeToNote (21 + rp.steps[1].degree) + rp.steps[1].chroma == 61);
    }
    // ---- 3) Einweg-Übersetzer ----
    {
        std::vector<NoteEvent> ne { { 0.0, 2.0, 54, 0.8f }, { 4.0, 1.0, 57, 1.0f }, { 2.0, 1.0, 200, 0.5f } };
        const auto a = fromNoteEvents (ne, 0.25, 4.0, Origin::Generated);
        CHECK (a.notes.size() == 2 && a.notes[0].length == 480 && a.notes[1].start == 960 && a.length == 3840 && validate (a) == Ok);

        std::vector<ArpEvent> ae (3);
        ae[0].notes = { 54, 61 }; ae[1].notes = {}; ae[2].notes = { 57 }; ae[2].velocity = 0.5f; ae[2].tie = true;
        const auto b = fromArpEvents (ae, 0.8f);
        CHECK (b.notes.size() == 3 && b.notes[2].start == 480 && b.notes[2].velocity == 64 && (b.notes[2].flags & FTie) && b.length == 720);

        std::vector<journey::Event> je (2);
        je[0].start = 0.0; je[0].length = 1.0; je[0].notes = { 50, 54, 57 }; je[0].chapter = 2;
        je[1].start = 1.0; je[1].length = 0.5; je[1].notes = { 61 };
        const auto c = fromJourney (je, 2.0);
        CHECK (c.notes.size() == 4 && c.notes[0].group == 3 && validate (c) == Ok);

        std::vector<helix::Event> he { { 0.0, 0.25, 60, 0.8f, 0, 1 }, { 0.25, 0.25, 67, 0.7f, 1, 2 } };
        const auto d = fromHelix (he, 1.0);
        CHECK (d.voices.size() == 2 && d.notes[1].voice == 1 && (d.notes[1].flags & FOrnament) && validate (d) == Ok);

        std::vector<voice::Note> vn (2);
        vn[0].start = 0.5; vn[0].length = 0.25; vn[0].note = 60; vn[1].start = 1.0; vn[1].length = 0.5; vn[1].note = 62;
        const auto e = fromVoiceNotes (vn, 120.0);   // 2 Beats pro Sekunde
        CHECK (e.notes[0].start == 960 && e.notes[0].length == 480 && e.notes[0].origin == Origin::Voice && e.length == 2 * 960 + 960);

        struct Cap { double start, length; int note; float vel; };
        std::vector<Cap> cap { { 0.5, 0.5, 66, 0.5f } };
        const auto f = fromBeats (cap, 4.0, Origin::Live);
        CHECK (f.notes.size() == 1 && f.notes[0].start == 480 && f.length == 3840 && f.notes[0].origin == Origin::Live);
    }
    if (failures == 0) std::printf ("phraseconvert_test: alle Tests bestanden\n");
    return failures == 0 ? 0 : 1;
}
