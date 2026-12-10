#pragma once
// PHRASE-ÜBERSETZER (Entwicklungsplan Phase A2): bestehende Notenformate <-> gemeinsames Phrase-Format.
// Die bestehenden Formate bleiben unverändert und weiterhin maßgeblich; die Übersetzer sind Zusatzwege für neue Engines.
//  - Pattern <-> Phrase: zweiseitig. Die Phrase trägt den musikalischen Inhalt (Start, Länge, Tonhöhe, Stufe, Velocity,
//    Glide, Lock, Chance); alles, was die Phrase nicht ausdrücken kann (exakte Float-Werte, Roll, Triller, Roll-Velocities,
//    Varianz, Handbearbeitung, ausgeschaltete Steps), steht in PatternExtras -> Pattern -> Phrase+Extras -> Pattern ist verlustfrei.
//  - Einweg zur Phrase: NoteEvent, ArpEvent, journey::Event, helix::Event, voice::Note (Sekunden) und Beat-Listen.
// Nur GUI-/Hintergrund-Thread (verwendet std::vector).
#include "Helix.h"
#include "Journey.h"
#include "Pattern.h"
#include "Phrase.h"
#include "StepArp.h"
#include "Theory.h"
#include "VoiceTranscribe.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace psy::phrase
{
// Ticks <-> Beats (Viertel)
inline int64_t ticksOf (double beats) { return (int64_t) std::llround (beats * kPPQ); }
inline uint8_t vel127 (float v) { return (uint8_t) std::clamp ((int) std::lround (v * 127.0f), 1, 127); }
inline uint8_t prob255 (float p) { return p >= 0.999f ? kAlways : (uint8_t) std::clamp ((int) std::lround (p * 254.0f), 0, 254); }
inline int8_t degree8 (int d) { return (int8_t) std::clamp (d, -127, 127); }

// ---------------- Pattern <-> Phrase ----------------
struct PatternExtras
{
    std::vector<Step> steps;   // vollständige Step-Daten (ein Eintrag je Step, auch ausgeschaltete)
};

struct PatternMap
{
    Key key;                   // Tonart der Pianoroll
    int baseDegree = 0;        // wie exportBaseDegree() (Grundton-Stufe der Anzeige)
    int64_t stepTicks = kPPQ / 4;   // ein Step = 1/16 bei Standard
    uint8_t voice = 0;
    Origin origin = Origin::Generated;
};

inline Phrase fromPattern (const Pattern& p, const PatternMap& m, PatternExtras* extras = nullptr)
{
    Phrase ph;
    ph.length = (int64_t) p.length() * m.stepTicks;
    ph.voices.assign (1, { Role::Melody, 0 });
    if (extras != nullptr) extras->steps = p.steps;
    for (int i = 0; i < p.length(); ++i)
    {
        const auto& s = p.steps[(size_t) i];
        if (! s.on) continue;
        Note n;
        n.start = (int64_t) i * m.stepTicks;
        n.length = (int32_t) std::max<int64_t> (1, std::llround ((double) s.gate * (double) m.stepTicks));
        n.pitch = (uint8_t) std::clamp (m.key.degreeToNote (m.baseDegree + s.degree) + s.chroma, 0, 127);
        n.velocity = vel127 (s.velocity);
        n.voice = m.voice;
        n.flags = (uint8_t) ((s.locked ? FLocked : 0) | (s.legato ? FGlide : 0) | (s.ratchet != 1 || s.trill != 0 ? FOrnament : 0));
        n.origin = s.manual ? Origin::Edited : m.origin;
        n.prob = prob255 (s.prob);
        n.degree = degree8 (s.degree);
        ph.notes.push_back (n);
    }
    ph.sort();
    return ph;
}

// Phrase -> Pattern. Mit Extras (aus fromPattern) exakt das Original; ohne Extras aus den Noten rekonstruiert
// (Raster = stepTicks, Stufe aus Note::degree oder nächster Skalenton + Halbton-Versatz).
inline Pattern toPattern (const Phrase& ph, const PatternMap& m, const PatternExtras* extras = nullptr)
{
    Pattern p;
    const int len = (int) std::clamp<int64_t> ((ph.length + m.stepTicks - 1) / m.stepTicks, 1, 256);
    if (extras != nullptr && (int) extras->steps.size() == len)
    {
        p.steps = extras->steps;
        return p;
    }
    p.steps.assign ((size_t) len, Step {});
    for (const auto& n : ph.notes)
    {
        if (n.voice != m.voice) continue;
        const int i = (int) (n.start / m.stepTicks);
        if (i < 0 || i >= len) continue;
        auto& s = p.steps[(size_t) i];
        s.on = true;
        s.degree = n.degree != kNoDegree ? (int) n.degree : m.key.nearestDegree (n.pitch) - m.baseDegree;
        s.chroma = (int) n.pitch - m.key.degreeToNote (m.baseDegree + s.degree);
        s.velocity = (float) n.velocity / 127.0f;
        s.gate = std::clamp ((float) ((double) n.length / (double) m.stepTicks), 0.1f, 16.0f);
        s.legato = (n.flags & FGlide) != 0;
        s.locked = (n.flags & FLocked) != 0;
        s.manual = n.origin == Origin::Edited;
        s.prob = n.prob == kAlways ? 1.0f : (float) n.prob / 254.0f;
    }
    return p;
}

// ---------------- Einweg zur Phrase ----------------
// NoteEvent (Steps) -> Phrase; unitBeats = Beats pro Step
inline Phrase fromNoteEvents (const std::vector<NoteEvent>& ev, double unitBeats, double lengthBeats, Origin origin, uint8_t voice = 0)
{
    Phrase ph;
    ph.length = std::max<int64_t> (1, ticksOf (lengthBeats));
    ph.voices.assign (1, { Role::Melody, 0 });
    ph.voices.resize ((size_t) voice + 1);
    for (const auto& e : ev)
    {
        if (e.note < 0 || e.note > 127) continue;
        Note n;
        n.start = ticksOf (e.startSteps * unitBeats);
        n.length = (int32_t) std::max<int64_t> (1, ticksOf (e.lengthSteps * unitBeats));
        n.pitch = (uint8_t) e.note; n.velocity = vel127 (e.velocity); n.voice = voice; n.origin = origin;
        ph.notes.push_back (n);
    }
    ph.sort();
    return ph;
}

// ArpEvent-Folge (aufeinanderfolgend, je lengthBeats) -> Phrase; defaultVel für Steps ohne eigene Velocity
inline Phrase fromArpEvents (const std::vector<ArpEvent>& ev, float defaultVel, Origin origin = Origin::Generated, uint8_t voice = 0)
{
    Phrase ph;
    ph.voices.assign (1, { Role::Melody, 0 });
    ph.voices.resize ((size_t) voice + 1);
    double t = 0.0;
    for (const auto& e : ev)
    {
        if (! e.disabled && ! e.skipped)
            for (int note : e.notes)
            {
                if (note < 0 || note > 127) continue;
                Note n;
                n.start = ticksOf (t);
                n.length = (int32_t) std::max<int64_t> (1, ticksOf (e.gateBeats));
                n.pitch = (uint8_t) note; n.velocity = vel127 (e.velocity >= 0.0f ? e.velocity : defaultVel);
                n.voice = voice; n.origin = origin; n.flags = e.tie ? FTie : 0;
                ph.notes.push_back (n);
            }
        t += e.lengthBeats;
    }
    ph.length = std::max<int64_t> (1, ticksOf (t));
    ph.sort();
    return ph;
}

// Reise-Ereignisse (Beats, mehrere Töne) -> Phrase
inline Phrase fromJourney (const std::vector<journey::Event>& ev, double lengthBeats, uint8_t voice = 0)
{
    Phrase ph;
    ph.length = std::max<int64_t> (1, ticksOf (lengthBeats));
    ph.voices.assign (1, { Role::Melody, 0 });
    ph.voices.resize ((size_t) voice + 1);
    for (const auto& e : ev)
        for (int note : e.notes)
        {
            if (note < 0 || note > 127) continue;
            Note n;
            n.start = ticksOf (e.start); n.length = (int32_t) std::max<int64_t> (1, ticksOf (e.length));
            n.pitch = (uint8_t) note; n.velocity = vel127 (e.velocity); n.voice = voice; n.origin = Origin::Generated;
            n.group = (uint16_t) std::clamp (e.chapter + 1, 0, 0xffff);
            ph.notes.push_back (n);
        }
    ph.sort();
    return ph;
}

// Helix-Ereignisse (Beats, Stimme A/B) -> Phrase mit je einer Stimme pro Helix-Stimme
inline Phrase fromHelix (const std::vector<helix::Event>& ev, double lengthBeats)
{
    Phrase ph;
    ph.length = std::max<int64_t> (1, ticksOf (lengthBeats));
    int maxVoice = 0;
    for (const auto& e : ev) maxVoice = std::max (maxVoice, std::clamp (e.voice, 0, 255));
    ph.voices.clear();
    for (int v = 0; v <= maxVoice; ++v) ph.voices.push_back ({ v == 0 ? Role::Melody : Role::Counter, 0 });
    for (const auto& e : ev)
    {
        if (e.note < 0 || e.note > 127) continue;
        Note n;
        n.start = ticksOf (e.start); n.length = (int32_t) std::max<int64_t> (1, ticksOf (e.length));
        n.pitch = (uint8_t) e.note; n.velocity = vel127 (e.vel); n.voice = (uint8_t) std::clamp (e.voice, 0, 255);
        n.origin = Origin::Generated; n.flags = e.ratchet != 1 ? FOrnament : 0;
        ph.notes.push_back (n);
    }
    ph.sort();
    return ph;
}

// Stimme (Transkription in Sekunden) -> Phrase über das Tempo
inline Phrase fromVoiceNotes (const std::vector<voice::Note>& ev, double bpm)
{
    Phrase ph;
    ph.voices.assign (1, { Role::Melody, 0 });
    const double bps = std::max (1.0, bpm) / 60.0;
    int64_t end = 1;
    for (const auto& e : ev)
    {
        if (e.note < 0 || e.note > 127) continue;
        Note n;
        n.start = ticksOf (e.start * bps); n.length = (int32_t) std::max<int64_t> (1, ticksOf (e.length * bps));
        n.pitch = (uint8_t) e.note; n.velocity = vel127 (e.vel); n.origin = Origin::Voice;
        ph.notes.push_back (n);
        end = std::max (end, n.start + n.length);
    }
    ph.length = end;
    ph.sort();
    return ph;
}

// allgemeine Beat-Liste (z. B. Melodie-Aufnahme): T braucht start, length (Beats), note, vel (0..1)
template <typename T>
inline Phrase fromBeats (const std::vector<T>& ev, double lengthBeats, Origin origin)
{
    Phrase ph;
    ph.voices.assign (1, { Role::Melody, 0 });
    int64_t end = 1;
    for (const auto& e : ev)
    {
        if (e.note < 0 || e.note > 127) continue;
        Note n;
        n.start = ticksOf (e.start); n.length = (int32_t) std::max<int64_t> (1, ticksOf (e.length));
        n.pitch = (uint8_t) e.note; n.velocity = vel127 (e.vel); n.origin = origin;
        ph.notes.push_back (n);
        end = std::max (end, n.start + n.length);
    }
    ph.length = std::max (end, ticksOf (lengthBeats));
    ph.sort();
    return ph;
}

// Mehrstimmige Notenliste (z. B. eine MIDI-Datei, Ticks in kPPQ) -> einstimmige Melodie: „Skyline“ (Phase B4).
// Bei gleichem Einsatz zählt der höchste Ton; überlappt eine Note die nächste Melodienote, endet sie dort.
// Tiefere Töne, die während einer höheren Melodienote einsetzen, werden ignoriert. Ergebnis: Stimme 0, Länge auf ganze Takte.
struct RawNote { int64_t start = 0; int64_t length = 0; int pitch = 60; int velocity = 100; };
inline Phrase skylineMelody (std::vector<RawNote> in, Origin origin = Origin::Imported)
{
    Phrase ph;
    ph.voices.assign (1, { Role::Melody, 0 });
    in.erase (std::remove_if (in.begin(), in.end(), [] (const RawNote& r) { return r.pitch < 0 || r.pitch > 127 || r.length <= 0; }), in.end());
    std::stable_sort (in.begin(), in.end(), [] (const RawNote& a, const RawNote& b) { return a.start != b.start ? a.start < b.start : a.pitch > b.pitch; });
    int64_t curEnd = -1; int curPitch = -1;
    for (size_t i = 0; i < in.size(); ++i)
    {
        const auto& r = in[i];
        if (i > 0 && r.start == in[i - 1].start) continue;            // gleicher Einsatz: der höchste kam zuerst
        if (r.start < curEnd && r.pitch < curPitch) continue;          // tieferer Ton unter einer klingenden Melodienote
        if (! ph.notes.empty() && ph.notes.back().end() > r.start)    // vorige Note endet hier
            ph.notes.back().length = (int32_t) std::max<int64_t> (1, r.start - ph.notes.back().start);
        Note n;
        n.start = r.start; n.length = (int32_t) std::min<int64_t> (r.length, INT32_MAX);
        n.pitch = (uint8_t) r.pitch; n.velocity = (uint8_t) std::clamp (r.velocity, 1, 127); n.origin = origin;
        ph.notes.push_back (n);
        curEnd = r.start + r.length; curPitch = r.pitch;
    }
    int64_t end = 1;
    for (auto& n : ph.notes) end = std::max (end, n.end());
    const int64_t bar = 4 * kPPQ;
    ph.length = ((end + bar - 1) / bar) * bar;
    return ph;
}
} // namespace psy::phrase
