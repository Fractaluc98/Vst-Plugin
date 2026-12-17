#pragma once
#include <initializer_list>
#include <stdexcept>
#include <array>
// Step-Arpeggiator: bis zu 16 Steps, jeder mit eigener Aktion, eigenem Tempo,
// eigener Chance und Oktave. Dazu Wiederholungen, Versatz, Transponieren (Shift/Range),
// globale Chance und Gate. Plattformunabhängig, im Audio-Thread und beim MIDI-Export nutzbar.
#include "Theory.h"
#include <vector>
#include <random>
#include <algorithm>

namespace psy
{
// Reihenfolge nicht ändern (gespeicherte Projekte) – neue Aktionen nur hinten anhängen
enum class ArpAction { Next = 0, Prev, Same, Random, Chord, Rest, Tie, Skip, OctUp, OctDown, Mirror };

inline const std::vector<const char*>& arpActionNames()
{
    static const std::vector<const char*> n = { "Weiter", "Zurück", "Gleich", "Zufall", "Akkord", "Pause", "Halten",
                                                "Skip", "Okt. hoch", "Okt. runter", "Spiegel" };
    return n;
}
// kurze Anzeige im Step-Feld
inline const std::vector<const char*>& arpActionShort()
{
    static const std::vector<const char*> n = { "Weiter", "Zurück", "Gleich", "Zufall", "Akkord", "Pause", "Halten",
                                                "Skip", "Okt+", "Okt-", "Spiegel" };
    return n;
}

constexpr int kMaxArpSteps = 16;

struct ArpStepDef
{
    int action = 0;        // ArpAction
    int rate = -1;         // -1 = globales Tempo, sonst Index in die Tempo-Liste
    float chance = 1.0f;   // 0..1
    int oct = 0;           // -2..+2
    bool enabled = true;   // Step aus = spielt nie
    float len = 0.0f;      // Phase 7: eigene Notenlänge als Anteil der Step-Länge; 0 = globales Gate (wie bisher)
    float vel = 0.0f;      // Phase 7b: eigene Velocity 0..1 (wie beim Virus); 0 = wie bisher (Anschlag der Taste bzw. Standard)
};

struct ArpSettings
{
    int numSteps = 8;
    double globalBeats = 0.25;   // Länge eines Steps beim globalen Tempo (in Vierteln)
    double gate = 0.5;           // Anteil der Step-Länge
    float chance = 1.0f;
    int repeats = 0;             // 0 = endlos, sonst so viele Durchläufe der Steps
    int offset = 0;              // Start-Step
    int shift = 0;               // Transponieren pro Durchlauf durch die Töne (Skalen-Stufen)
    int range = 0;               // nach so vielen Durchläufen zurück auf 0 (0 = aus)
    int transMode = 0;           // 0 Hoch, 1 Runter, 2 Hoch-Runter, 3 Zufall
    ArpStepDef steps[kMaxArpSteps];
};

// 17.12.: Notenliste mit festem Speicher (kein Heap) – der Arp wird im Audio-Thread für jeden Step aufgerufen.
// Gleiche Bedienung wie std::vector<int> für alles, was hier gebraucht wird.
struct NoteList
{
    static constexpr int kCap = 128;
    std::array<int, kCap> v {};
    int n = 0;
    NoteList() = default;
    NoteList (std::initializer_list<int> init) { for (int x : init) push_back (x); }
    void push_back (int x) { if (n < kCap) v[(size_t) n++] = x; }
    bool empty() const { return n == 0; }
    size_t size() const { return (size_t) n; }
    void resize (size_t k) { n = (int) std::min<size_t> (k, (size_t) n); }   // nur kürzen
    void clear() { n = 0; }
    int* begin() { return v.data(); }
    int* end() { return v.data() + n; }
    const int* begin() const { return v.data(); }
    const int* end() const { return v.data() + n; }
    int at (size_t i) const { if (i >= (size_t) n) throw std::out_of_range ("NoteList"); return v[i]; }
    int operator[] (size_t i) const { return v[i]; }
    int front() const { return v[0]; }
    int back() const { return v[(size_t) (n - 1)]; }
    bool operator== (const NoteList& o) const { return n == o.n && std::equal (begin(), end(), o.begin()); }
    bool operator!= (const NoteList& o) const { return ! (*this == o); }
    operator std::vector<int>() const { return std::vector<int> (begin(), end()); }
};

struct ArpEvent
{
    NoteList notes;              // leer = Pause
    double lengthBeats = 0.25;   // bis zum nächsten Step
    double gateBeats = 0.125;    // wie lang die Noten klingen
    bool tie = false;            // vorige Noten weiterklingen lassen
    int step = 0;
    bool disabled = false;       // Step ist ausgeschaltet
    bool skipped = false;        // durch die Chance übersprungen
    float velocity = -1.0f;      // Phase 7b: < 0 = bisherige Velocity, sonst eigene Velocity des Steps (0..1)
};

class StepArpEngine
{
public:
    void reset (const ArpSettings& s)
    {
        stepIdx = std::max (0, s.offset) % std::max (1, s.numSteps);
        ptr = -1; transposePasses = 0; stepCount = 0; done = false;
    }

    bool finished() const { return done; }

    // rateBeats(index) -> Länge in Vierteln für einen Tempo-Index
    template <typename RateFn>
    ArpEvent next (const std::vector<int>& pool, const ArpSettings& s, const Key& key, std::mt19937& rng, RateFn rateBeats)
    {
        ArpEvent ev;
        const int n = std::max (1, std::min (kMaxArpSteps, s.numSteps));
        if (stepIdx >= n) stepIdx = 0;
        const auto& st = s.steps[stepIdx];
        ev.step = stepIdx;
        ev.lengthBeats = st.rate < 0 ? s.globalBeats : rateBeats (st.rate);
        ev.gateBeats = ev.lengthBeats * std::clamp (st.len > 0.001f ? (double) st.len : s.gate, 0.02, 1.5);
        if (st.vel > 0.001f) ev.velocity = std::clamp (st.vel, 0.01f, 1.0f);

        const int size = (int) pool.size();
        if (! st.enabled) ev.disabled = true;
        if (! done && size > 0 && st.enabled)
        {
            auto advance = [&] (int dir)
            {
                if (ptr < 0) { ptr = dir >= 0 ? 0 : size - 1; return; }
                const int np = ptr + dir;
                if (np >= size || np < 0) wrap();
                ptr = ((np % size) + size) % size;
            };
            std::uniform_real_distribution<float> uni (0.0f, 1.0f);
            const auto action = (ArpAction) st.action;
            NoteList notes;
            switch (action)
            {
                case ArpAction::Next:   advance (1);  notes.push_back (pool[(size_t) ptr]); break;
                case ArpAction::Prev:   advance (-1); notes.push_back (pool[(size_t) ptr]); break;
                case ArpAction::Same:   if (ptr < 0) ptr = 0; notes.push_back (pool[(size_t) ptr]); break;
                case ArpAction::Random:
                    ptr = std::uniform_int_distribution<int> (0, size - 1) (rng);
                    notes.push_back (pool[(size_t) ptr]);
                    break;
                case ArpAction::Chord:
                {
                    for (int v : pool)
                        if (v >= 0 && std::find (notes.begin(), notes.end(), v) == notes.end()) notes.push_back (v);
                    std::sort (notes.begin(), notes.end());
                    if (notes.size() > 8) notes.resize (8);
                    break;
                }
                case ArpAction::Rest: break;
                case ArpAction::Tie:  ev.tie = true; break;
                case ArpAction::Skip:   advance (1); advance (1); notes.push_back (pool[(size_t) ptr]); break;   // einen Ton überspringen
                case ArpAction::OctUp:  { advance (1); const int v = pool[(size_t) ptr]; notes.push_back (v < 0 ? -1 : v + 12); break; }
                case ArpAction::OctDown: { advance (1); const int v = pool[(size_t) ptr]; notes.push_back (v < 0 ? -1 : v - 12); break; }
                case ArpAction::Mirror: advance (1); notes.push_back (pool[(size_t) (size - 1 - ptr)]); break;    // Spiegelbild der Position
            }

            const bool play = uni (rng) < st.chance * s.chance;
            ev.skipped = ! play && (! notes.empty() || action == ArpAction::Tie);
            if (play)
            {
                const int trans = transposeAmount (s, rng);
                for (int v : notes)
                {
                    if (v < 0) continue;                 // Pause im Arp-Vorrat (Euklid / Wahrscheinlichkeit)
                    int out = v;
                    if (trans != 0)
                        out = key.degreeToNote (key.nearestDegree (v) + trans);
                    out += 12 * st.oct;
                    if (out >= 0 && out <= 127) ev.notes.push_back (out);
                }
            }
            else
                ev.tie = false;
        }

        // nächster Step
        ++stepIdx;
        if (stepIdx >= n)
        {
            stepIdx = 0;
            ++stepCount;
            if (s.repeats > 0 && stepCount >= s.repeats) done = true;
        }
        return ev;
    }

    // Transponieren pro Durchlauf durch die Töne: Shift = Schritt, Range = wie viele Durchläufe, Modus = Richtung
    int transposeAmount (const ArpSettings& s, std::mt19937& rng)
    {
        const int p = transposePasses, R = s.range;
        int k = 0;
        switch (s.transMode)
        {
            case 1:  k = R > 0 ? -(p % (R + 1)) : -p; break;
            case 2:  if (R > 0) { const int m = p % (2 * R); k = m <= R ? m : 2 * R - m; } else k = p; break;
            case 3:
                if (p != lastRandPass) { lastRandPass = p; randPass = std::uniform_int_distribution<int> (0, std::max (1, R)) (rng); }
                k = p == 0 ? 0 : randPass;
                break;
            default: k = R > 0 ? p % (R + 1) : p; break;
        }
        return k * s.shift;
    }

private:
    int stepIdx = 0, ptr = -1, transposePasses = 0, stepCount = 0, lastRandPass = -1, randPass = 0;
    bool done = false;
    void wrap() { ++transposePasses; if (transposePasses > 64) transposePasses = 0; }
};
} // namespace psy
