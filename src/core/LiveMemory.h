#pragma once
// 26.12.2026: LIVE-MEMORY – merkt sich, was gerade gespielt wurde (die letzten Takte), damit man es als MIDI-Clip
// herausziehen kann. Fester Ringpuffer ohne Speicheranforderung (Audio-Thread schreibt). Die Zeit ist ein fortlaufender
// Beat-Zähler, der nie zurückspringt – auch nicht, wenn die DAW im Loop springt. Reines C++, Test: tests/livememory_test.cpp.
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace psy::livememory
{
constexpr int capacity = 4096;       // Noten im Ring (bei 16teln reicht das für 64 Takte und mehr)
constexpr double maxNoteBeats = 16.0;

struct Note { double start = 0.0, length = -1.0; int note = 0; float vel = 0.0f; };

struct Ring
{
    std::array<Note, capacity> n {};
    int write = 0, count = 0;
    std::array<int, 128> open {};
    Ring() { open.fill (-1); }

    void clear() { write = 0; count = 0; open.fill (-1); }
    void noteOn (double beat, int note, float vel)
    {
        if (note < 0 || note > 127) return;
        if (open[(size_t) note] >= 0) noteOff (beat, note);          // dieselbe Taste nochmal: alte Note endet hier
        // der Platz, der überschrieben wird, gehört vielleicht noch einer offenen Note
        for (auto& o : open) if (o == write) o = -1;
        n[(size_t) write] = { beat, -1.0, note, vel };
        open[(size_t) note] = write;
        write = (write + 1) % capacity;
        count = std::min (capacity, count + 1);
    }
    void noteOff (double beat, int note)
    {
        if (note < 0 || note > 127) return;
        const int i = open[(size_t) note];
        if (i < 0) return;
        n[(size_t) i].length = std::clamp (beat - n[(size_t) i].start, 0.01, maxNoteBeats);
        open[(size_t) note] = -1;
    }
    // Noten, die im Fenster [from, to) beginnen – Zeiten relativ zu from, Länge am Fensterende gekürzt;
    // noch klingende Noten enden bei „now“ bzw. am Fensterende
    std::vector<Note> window (double from, double to, double now) const
    {
        std::vector<Note> out;
        for (int k = 0; k < count; ++k)
        {
            const auto& e = n[(size_t) ((write - count + k + capacity * 2) % capacity)];
            if (e.start < from - 1.0e-9 || e.start >= to - 1.0e-9) continue;
            double len = e.length >= 0.0 ? e.length : std::max (0.05, now - e.start);
            len = std::min (len, to - e.start);
            if (len <= 1.0e-6) continue;
            out.push_back ({ e.start - from, len, e.note, e.vel });
        }
        std::sort (out.begin(), out.end(), [] (const Note& a, const Note& b) { return a.start < b.start || (a.start == b.start && a.note < b.note); });
        return out;
    }
    double firstBeat() const { return count == 0 ? 0.0 : n[(size_t) ((write - count + capacity * 2) % capacity)].start; }
};

// Fenster der letzten „bars“ Takte: endet an der letzten Taktlinie (barAnchor = irgendeine Taktlinie auf der Beat-Achse).
// Ist der laufende Takt schon zu mindestens drei Vierteln gespielt, zählt er mit.
struct Span { double from = 0.0, to = 0.0; };
inline Span lastBars (double now, double barAnchor, int bars, double beatsPerBar = 4.0)
{
    const double rel = now - barAnchor;
    double lastLine = barAnchor + std::floor (rel / beatsPerBar + 1.0e-9) * beatsPerBar;
    if (now - lastLine >= 0.75 * beatsPerBar) lastLine += beatsPerBar;
    Span s; s.to = lastLine; s.from = lastLine - (double) std::max (1, bars) * beatsPerBar;
    return s;
}
}
