#pragma once
// Gemeinsamer MIDI-Export-Puffer – plattformunabhängig und testbar.
//  - cleanNotes: keine doppelten Events, gleiche Tonhöhe überlappt nie (sonst hängende Noten in der DAW),
//    jede Note hat eine Länge > 0 (Note-On + Note-Off garantiert).
//  - dialogExport: Call & Response als zwei Stimmen mit ihren originalen Zeiten, Längen, Velocities.
#include "Pattern.h"
#include "Dialog.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace psy::midiexport
{
enum class DialogKind { Original = 0, Response, Complete };

inline const std::vector<const char*>& dialogKindNames()
{
    static const std::vector<const char*> n = { "ORIGINAL (nur du)", "RESPONSE (nur Antwort)", "COMPLETE DIALOG (beides)" };
    return n;
}

// Noten in Beats (startSteps/lengthSteps = Viertel)
inline std::vector<NoteEvent> cleanNotes (std::vector<NoteEvent> notes, double minLen = 1.0 / 64.0)
{
    std::stable_sort (notes.begin(), notes.end(), [] (const NoteEvent& a, const NoteEvent& b)
                      { return a.startSteps != b.startSteps ? a.startSteps < b.startSteps : a.note < b.note; });
    std::vector<NoteEvent> out;
    for (auto n : notes)
    {
        if (n.note < 0 || n.note > 127) continue;
        n.lengthSteps = std::max (minLen, n.lengthSteps);
        bool dup = false;
        for (auto it = out.rbegin(); it != out.rend(); ++it)
        {
            if (it->note != n.note) continue;
            if (std::abs (it->startSteps - n.startSteps) < 1e-6)                // doppelt: eine Note, die längere gewinnt
            {
                it->lengthSteps = std::max (it->lengthSteps, n.lengthSteps);
                it->velocity = std::max (it->velocity, n.velocity);
                dup = true;
            }
            else if (it->startSteps + it->lengthSteps > n.startSteps)          // überlappt: vorige Note endet hier
                it->lengthSteps = std::max (minLen, n.startSteps - it->startSteps);
            break;
        }
        if (! dup) out.push_back (n);
    }
    return out;
}

// auf ganze Takte aufgefüllte Länge (mindestens ein Takt)
inline double barLength (const std::vector<NoteEvent>& notes, double beatsPerBar = 4.0)
{
    double end = 0.0;
    for (auto& n : notes) end = std::max (end, n.startSteps + n.lengthSteps);
    return std::max (beatsPerBar, std::ceil (end / beatsPerBar - 1e-6) * beatsPerBar);
}

struct DialogTracks { std::vector<NoteEvent> user, response; double lengthBeats = 4.0; };

// phrase: Beats ab Phrasenbeginn; resp: Beats ab Antwortbeginn.
// phraseShift = Position des ersten Tons im Takt, respStart = Beginn der Antwort ab demselben Taktanfang.
inline DialogTracks dialogExport (const std::vector<dialog::NoteIn>& phrase, const std::vector<dialog::NoteOut>& resp,
                                  double phraseShift, double respStart, DialogKind kind, double respLengthFactor = 0.95)
{
    DialogTracks t;
    if (kind != DialogKind::Response)
        for (auto& n : phrase) t.user.push_back ({ phraseShift + n.beat, n.length, n.note, n.vel });
    if (kind != DialogKind::Original)
    {
        // nur Antwort: beginnt am Taktanfang ihres eigenen Takts (keine leeren Takte davor)
        const double base = kind == DialogKind::Response ? respStart - std::floor (respStart / 4.0 + 1e-9) * 4.0 : respStart;
        for (auto& r : resp) t.response.push_back ({ base + r.beat, r.length * respLengthFactor, r.note, r.vel });
    }
    t.user = cleanNotes (t.user);
    t.response = cleanNotes (t.response);
    std::vector<NoteEvent> all = t.user;
    all.insert (all.end(), t.response.begin(), t.response.end());
    t.lengthBeats = barLength (all);
    return t;
}
} // namespace psy::midiexport
