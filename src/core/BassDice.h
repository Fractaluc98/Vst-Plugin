#pragma once
// Bass-Würfel aus den vorhandenen Presets.
// Jedes Preset wird intern nach seinem Rhythmus eingeordnet (Rolling, Offbeat, Triplet, Komplex) – die sichtbare
// Preset-Struktur (nach Skalen) bleibt unverändert. Beim Würfeln werden einzelne Beats der aktuellen Bassline durch
// Beats aus anderen Presets ersetzt: "Ähnlich" nur aus derselben Rhythmus-Kategorie, "Frei" aus allen.
// Notenlängen kommen unverändert aus den Presets (die Standardlänge wird erst beim Abspielen angewendet),
// gesperrte Steps bleiben, Rolls/Glitches kommen nur über den GLITCH-Knopf dazu.
#include "BassPresets.h"
#include "Pattern.h"
#include <algorithm>
#include <random>
#include <vector>

namespace psy::bassdice
{
enum Category { Rolling = 0, Offbeat, Triplet, Complex };
inline const char* categoryName (int c)
{
    static const char* n[] = { "Rolling", "Offbeat", "Triolen", "Komplex" };
    return n[std::clamp (c, 0, 3)];
}

inline bool isTripletRate (int rate) { return rate == 2 || rate == 4 || rate == 6; }

// Steps pro Beat zu einem Tempo-Index (1/4, 1/8, 1/8T, 1/16, 1/16T, 1/32, 1/32T, 1/2, 1/1)
inline int stepsPerBeat (int rate)
{
    static const int s[] = { 1, 2, 3, 4, 6, 8, 12, 1, 1 };
    return s[std::clamp (rate, 0, 8)];
}

inline Category classify (const Pattern& p, int rate)
{
    if (isTripletRate (rate)) return Triplet;
    const int spb = stepsPerBeat (rate);
    if (spb != 4) return Complex;
    int beats = 0, rolling = 0, offbeat = 0;
    for (int b = 0; b * 4 < p.length(); ++b)
    {
        int mask = 0;
        for (int k = 0; k < 4 && b * 4 + k < p.length(); ++k)
            if (p.steps[(size_t) (b * 4 + k)].on) mask |= 1 << k;
        if (mask == 0) continue;
        ++beats;
        if (mask == 0b1110) ++rolling;        // Kick, dann drei Noten
        else if (mask == 0b0100) ++offbeat;   // eine Note auf dem Offbeat
    }
    if (beats == 0) return Complex;
    if (rolling * 2 >= beats) return Rolling;
    if (offbeat * 2 >= beats) return Offbeat;
    return Complex;
}

struct Entry { Pattern pattern; int rate; Category cat; int index; };

inline int presetRate (const BassPreset& bp) { return bp.rate >= 0 ? bp.rate : (bp.triplets ? 2 : 3); }

// alle Presets einmal einlesen und einordnen
inline std::vector<Entry> library (const std::vector<BassPreset>& presets)
{
    std::vector<Entry> out;
    for (int i = 0; i < (int) presets.size(); ++i)
    {
        Pattern p;
        if (! Pattern::deserialise (presets[(size_t) i].pattern, p) || p.length() <= 0) continue;
        const int rate = presetRate (presets[(size_t) i]);
        out.push_back ({ p, rate, classify (p, rate), i });
    }
    return out;
}

inline bool beatLocked (const Pattern& p, int b, int spb)
{
    for (int k = 0; k < spb && b * spb + k < p.length(); ++k) if (p.steps[(size_t) (b * spb + k)].locked) return true;
    return false;
}
inline bool beatEqual (const Pattern& a, int ba, const Pattern& d, int bd, int spb)
{
    for (int k = 0; k < spb; ++k)
    {
        const auto& x = a.steps[(size_t) (ba * spb + k)];
        const auto& y = d.steps[(size_t) (bd * spb + k)];
        if (x.on != y.on || (x.on && x.degree != y.degree)) return false;
    }
    return true;
}

struct Result { Pattern pattern; Category cat; int replacedBeats = 0; std::vector<int> donors; };

// current = aktuelle Bassline, rate = Pattern-Tempo, free = freie Variation (alle Kategorien)
inline Result vary (const Pattern& current, int rate, bool free, const std::vector<Entry>& lib, std::mt19937& rng)
{
    Result res;
    res.pattern = current;
    res.cat = classify (current, rate);
    const int spb = stepsPerBeat (rate);
    std::vector<const Entry*> pool;
    for (auto& e : lib)
        if (e.rate == rate && e.pattern.length() % spb == 0 && (free || e.cat == res.cat)) pool.push_back (&e);
    if (pool.empty()) for (auto& e : lib) if (e.rate == rate && e.pattern.length() % spb == 0) pool.push_back (&e);
    if (pool.empty()) return res;
    std::uniform_real_distribution<float> uni (0.0f, 1.0f);
    auto pick = [&] { return pool[(size_t) (rng() % pool.size())]; };

    int notes = 0;
    for (auto& s : current.steps) notes += s.on ? 1 : 0;
    if (notes < 2 || current.length() % spb != 0)
    {
        // leer oder unpassendes Raster: ein ganzes Preset der Kategorie als Grundlage
        const auto* e = pick();
        res.pattern = e->pattern;
        for (auto& s : res.pattern.steps) { s.locked = false; if (std::abs (s.ratchet) > 1) { s.ratchet = 1; s.subSet = false; } }
        res.cat = e->cat;
        res.donors.push_back (e->index);
        return res;
    }

    const int beats = current.length() / spb;
    std::vector<int> order ((size_t) beats);
    for (int b = 0; b < beats; ++b) order[(size_t) b] = b;
    std::shuffle (order.begin(), order.end(), rng);
    // Frei: manchmal ein ganzer Takt (4 Beats) aus einem anderen Preset
    int want = std::max (1, (int) std::lround ((float) beats * (0.25f + 0.25f * uni (rng))));
    if (free && beats >= 8 && uni (rng) < 0.35f)
    {
        const int bar = (int) (rng() % (uint32_t) (beats / 4));
        const auto* e = pick();
        const int dBeats = e->pattern.length() / spb;
        for (int k = 0; k < 4; ++k)
        {
            const int b = bar * 4 + k;
            if (beatLocked (current, b, spb)) continue;
            for (int s = 0; s < spb; ++s)
            {
                auto st = e->pattern.steps[(size_t) ((b % dBeats) * spb + s)];
                st.locked = false;
                if (std::abs (st.ratchet) > 1) { st.ratchet = 1; st.subSet = false; }
                res.pattern.steps[(size_t) (b * spb + s)] = st;
            }
            ++res.replacedBeats;
        }
        res.donors.push_back (e->index);
        want = std::max (0, want - 4);
    }
    for (int b : order)
    {
        if (want <= 0) break;
        if (beatLocked (current, b, spb)) continue;
        for (int tries = 0; tries < 8; ++tries)
        {
            const auto* e = pick();
            const int dBeats = e->pattern.length() / spb;
            const int db = b % dBeats;   // gleiche Stelle im Takt
            if (beatEqual (res.pattern, b, e->pattern, db, spb)) continue;
            for (int s = 0; s < spb; ++s)
            {
                auto st = e->pattern.steps[(size_t) (db * spb + s)];
                st.locked = false;
                if (std::abs (st.ratchet) > 1) { st.ratchet = 1; st.subSet = false; }
                res.pattern.steps[(size_t) (b * spb + s)] = st;
            }
            res.donors.push_back (e->index);
            ++res.replacedBeats;
            --want;
            break;
        }
    }
    return res;
}
}
