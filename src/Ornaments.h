#pragma once
// 26.12.2026: Ornamente der neuen Skins und das Fractaluc-Zeichen – alles eigene Zeichnungen im Code (keine Bilder, keine
// Vorlagen kopiert). Vier Muster-Welten:
//   Blackwork         – Punktarbeit (Dotwork): Ringe aus Punkten, Blütenblätter, feine Strahlen
//   Heilige Geometrie – Blume des Lebens als feines Gitter aus Kreisen
//   Labyrinth         – verschlungene, spiegelnde Linienwege mit Begleitlinie (angeregt von der Linienkunst der Shipibo;
//                       die Wege entstehen hier aus einer eigenen Rechenregel, es ist kein überliefertes Muster nachgezeichnet)
//   Schamane          – Bänder aus Zickzack, Rauten mit Auge und Punktreihen
// Ein Skin ändert nur die Optik, nie Funktionen.
#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>
#include <cstdint>

namespace ornaments
{
enum Kind { None = 0, Blackwork, Sacred, Labyrinth, Shaman };

inline uint32_t hash (uint32_t v) { v ^= v >> 16; v *= 0x7feb352du; v ^= v >> 15; v *= 0x846ca68bu; v ^= v >> 16; return v; }

// ---------------------------------------------------------------- Flächenmuster (sehr leise, liegt hinter allem)
inline void sacredBackground (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour ink)
{
    const float R = 46.0f, dy = R * 0.8660254f;
    g.setColour (ink.withAlpha (0.055f));
    int j = 0;
    for (float y = r.getY() - R; y < r.getBottom() + R; y += dy, ++j)
        for (float x = r.getX() - R + ((j & 1) ? R * 0.5f : 0.0f); x < r.getRight() + R; x += R)
            g.drawEllipse (x - R, y - R, 2.0f * R, 2.0f * R, 0.8f);
    // ein großer Kreis mit Sechsstern oben rechts
    const juce::Point<float> c (r.getRight() - 150.0f, r.getY() + 52.0f);
    g.setColour (ink.withAlpha (0.10f));
    for (float rr : { 44.0f, 88.0f }) g.drawEllipse (c.x - rr, c.y - rr, 2.0f * rr, 2.0f * rr, 0.9f);
    for (int t = 0; t < 2; ++t)
    {
        juce::Path tri;
        for (int k = 0; k < 3; ++k)
        {
            const float a = 6.2831853f * (float) k / 3.0f + (t == 0 ? -1.5707963f : 1.5707963f);
            const juce::Point<float> q (c.x + std::cos (a) * 88.0f, c.y + std::sin (a) * 88.0f);
            if (k == 0) tri.startNewSubPath (q); else tri.lineTo (q);
        }
        tri.closeSubPath();
        g.strokePath (tri, juce::PathStrokeType (0.9f));
    }
}

inline void blackworkBackground (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour ink)
{
    // Punktarbeit: von zwei Ecken aus laufen Ringe aus Punkten, nach außen kleiner und blasser
    const juce::Point<float> centres[2] = { { r.getX() + 40.0f, r.getY() + 40.0f }, { r.getRight() - 30.0f, r.getBottom() - 30.0f } };
    for (int ci = 0; ci < 2; ++ci)
    {
        const auto c = centres[ci];
        for (int ring = 3; ring < 46; ++ring)
        {
            const float rad = (float) ring * 15.0f;
            const int n = std::max (12, (int) (rad * 6.2831853f / 11.0f));
            const float fade = std::max (0.0f, 1.0f - (float) ring / 46.0f);
            for (int k = 0; k < n; ++k)
            {
                const float a = 6.2831853f * ((float) k + ((ring & 1) ? 0.5f : 0.0f)) / (float) n;
                const float x = c.x + std::cos (a) * rad, y = c.y + std::sin (a) * rad;
                if (! r.contains (x, y)) continue;
                const float wave = 0.5f + 0.5f * std::sin (a * 8.0f + (float) ring * 0.7f);
                const float sz = (0.7f + 1.5f * wave) * (0.5f + 0.5f * fade);
                g.setColour (ink.withAlpha ((0.05f + 0.10f * wave) * fade));
                g.fillEllipse (x - sz * 0.5f, y - sz * 0.5f, sz, sz);
            }
        }
        // Blütenblätter um die Ecke
        g.setColour (ink.withAlpha (0.10f));
        for (int k = 0; k < 16; ++k)
        {
            const float a = 6.2831853f * (float) k / 16.0f;
            juce::Path petal;
            const juce::Point<float> tip (c.x + std::cos (a) * 150.0f, c.y + std::sin (a) * 150.0f);
            const juce::Point<float> l (c.x + std::cos (a - 0.2f) * 86.0f, c.y + std::sin (a - 0.2f) * 86.0f), rr (c.x + std::cos (a + 0.2f) * 86.0f, c.y + std::sin (a + 0.2f) * 86.0f);
            const juce::Point<float> base (c.x + std::cos (a) * 50.0f, c.y + std::sin (a) * 50.0f);
            petal.startNewSubPath (base); petal.quadraticTo (l, tip); petal.quadraticTo (rr, base);
            g.strokePath (petal, juce::PathStrokeType (0.8f));
        }
    }
}

// Labyrinth: ein Feld aus 4×4 Zellen wird nach einer festen Regel mit Wegstücken gefüllt und nach rechts und unten gespiegelt.
// Jedes Wegstück wird als kräftige Linie mit zwei feinen Begleitlinien gezeichnet.
inline void labyrinthBackground (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour ink, juce::Colour ink2)
{
    const float cell = 30.0f;
    juce::Path main;
    const int cols = (int) (r.getWidth() / cell) + 2, rows = (int) (r.getHeight() / cell) + 2;
    for (int j = 0; j < rows; ++j)
        for (int i = 0; i < cols; ++i)
        {
            // gespiegelte Kachel aus 8×8 Zellen
            const int ti = i % 8, tj = j % 8;
            const int mi = ti < 4 ? ti : 7 - ti, mj = tj < 4 ? tj : 7 - tj;
            const bool flipX = ti >= 4, flipY = tj >= 4;
            const uint32_t h = hash ((uint32_t) (mi * 7 + mj * 31 + 5));
            const int motif = (int) (h % 5u);
            const float x0 = r.getX() + (float) i * cell, y0 = r.getY() + (float) j * cell;
            auto P = [&] (float u, float v) { return juce::Point<float> (x0 + (flipX ? 1.0f - u : u) * cell, y0 + (flipY ? 1.0f - v : v) * cell); };
            switch (motif)
            {
                case 0: main.startNewSubPath (P (0.0f, 0.5f)); main.lineTo (P (0.5f, 0.5f)); main.lineTo (P (0.5f, 0.0f)); break;                      // Ecke
                case 1: main.startNewSubPath (P (0.0f, 0.5f)); main.lineTo (P (0.3f, 0.5f)); main.lineTo (P (0.7f, 0.2f)); main.lineTo (P (1.0f, 0.2f)); break;   // Stufe
                case 2: main.startNewSubPath (P (0.5f, 0.0f)); main.lineTo (P (0.5f, 0.35f)); main.lineTo (P (0.2f, 0.65f)); main.lineTo (P (0.2f, 1.0f)); break;  // Stufe senkrecht
                case 3: main.startNewSubPath (P (0.0f, 0.5f)); main.lineTo (P (1.0f, 0.5f)); main.startNewSubPath (P (0.5f, 0.5f)); main.lineTo (P (0.5f, 1.0f)); break;   // T
                default: main.startNewSubPath (P (0.2f, 0.2f)); main.lineTo (P (0.8f, 0.2f)); main.lineTo (P (0.8f, 0.8f)); main.lineTo (P (0.2f, 0.8f)); main.lineTo (P (0.2f, 0.45f)); break;   // Schnecke
            }
        }
    g.setColour (ink2.withAlpha (0.05f));
    g.strokePath (main, juce::PathStrokeType (7.0f, juce::PathStrokeType::mitered, juce::PathStrokeType::square));
    g.setColour (juce::Colours::black.withAlpha (0.25f));
    g.strokePath (main, juce::PathStrokeType (4.6f, juce::PathStrokeType::mitered, juce::PathStrokeType::square));
    g.setColour (ink.withAlpha (0.085f));
    g.strokePath (main, juce::PathStrokeType (2.0f, juce::PathStrokeType::mitered, juce::PathStrokeType::square));
}

inline void shamanBackground (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour ink, juce::Colour ink2)
{
    const float band = 30.0f;
    int b = 0;
    for (float y = r.getY(); y < r.getBottom(); y += band, ++b)
    {
        const int kind = b % 4;
        if (kind == 0 || kind == 2)
        {
            juce::Path z;
            bool up = (kind == 0);
            z.startNewSubPath (r.getX(), y + (up ? band * 0.8f : band * 0.2f));
            for (float x = r.getX(); x < r.getRight() + band; x += band * 0.5f) { up = ! up; z.lineTo (x + band * 0.5f, y + (up ? band * 0.8f : band * 0.2f)); }
            g.setColour ((kind == 0 ? ink : ink2).withAlpha (0.065f));
            g.strokePath (z, juce::PathStrokeType (1.6f, juce::PathStrokeType::mitered));
        }
        else if (kind == 1)
        {
            g.setColour (ink.withAlpha (0.07f));
            for (float x = r.getX() + band; x < r.getRight(); x += band * 2.0f)
            {
                juce::Path d;
                d.startNewSubPath (x - band * 0.7f, y + band * 0.5f); d.lineTo (x, y + band * 0.1f); d.lineTo (x + band * 0.7f, y + band * 0.5f); d.lineTo (x, y + band * 0.9f); d.closeSubPath();
                g.strokePath (d, juce::PathStrokeType (1.2f));
                g.fillEllipse (x - 2.2f, y + band * 0.5f - 2.2f, 4.4f, 4.4f);
            }
        }
        else
        {
            g.setColour (ink2.withAlpha (0.08f));
            for (float x = r.getX() + 6.0f; x < r.getRight(); x += 12.0f) g.fillEllipse (x - 1.3f, y + band * 0.5f - 1.3f, 2.6f, 2.6f);
        }
    }
}

inline void background (juce::Graphics& g, juce::Rectangle<float> r, int kind, juce::Colour ink, juce::Colour ink2)
{
    switch (kind)
    {
        case Blackwork: blackworkBackground (g, r, ink); break;
        case Sacred:    sacredBackground (g, r, ink); break;
        case Labyrinth: labyrinthBackground (g, r, ink, ink2); break;
        case Shaman:    shamanBackground (g, r, ink, ink2); break;
        default: break;
    }
}

// ---------------------------------------------------------------- kleines Motiv am rechten Ende einer Titelzeile
inline void titleStrip (juce::Graphics& g, juce::Rectangle<float> r, int kind, juce::Colour ink)
{
    if (kind == None || r.getWidth() < 60.0f) return;
    const float cy = r.getCentreY(), x1 = r.getRight();
    const int n = 7;
    if (kind == Sacred)
    {
        g.setColour (ink.withAlpha (0.45f));
        for (int i = 0; i < n; ++i) g.drawEllipse (x1 - 14.0f - (float) i * 7.0f, cy - 7.0f, 14.0f, 14.0f, 0.8f);
    }
    else if (kind == Blackwork)
    {
        for (int i = 0; i < 14; ++i)
        {
            const float sz = 1.0f + 3.2f * (1.0f - std::abs ((float) i - 6.5f) / 6.5f);
            g.setColour (ink.withAlpha (0.25f + 0.35f * (sz / 4.2f)));
            g.fillEllipse (x1 - 6.0f - (float) i * 6.5f - sz * 0.5f, cy - sz * 0.5f, sz, sz);
        }
    }
    else if (kind == Labyrinth)
    {
        juce::Path p;
        float x = x1 - 4.0f;
        p.startNewSubPath (x, cy + 5.0f);
        for (int i = 0; i < n; ++i)
        {
            p.lineTo (x, cy - 5.0f); p.lineTo (x - 8.0f, cy - 5.0f); p.lineTo (x - 8.0f, cy + 1.0f); p.lineTo (x - 4.0f, cy + 1.0f);
            p.startNewSubPath (x - 12.0f, cy + 5.0f);
            x -= 12.0f;
        }
        g.setColour (ink.withAlpha (0.5f));
        g.strokePath (p, juce::PathStrokeType (1.3f, juce::PathStrokeType::mitered, juce::PathStrokeType::square));
    }
    else if (kind == Shaman)
    {
        juce::Path z;
        z.startNewSubPath (x1 - 4.0f, cy + 4.0f);
        for (int i = 1; i <= 2 * n; ++i) z.lineTo (x1 - 4.0f - (float) i * 6.0f, cy + ((i & 1) ? -4.0f : 4.0f));
        g.setColour (ink.withAlpha (0.5f));
        g.strokePath (z, juce::PathStrokeType (1.2f, juce::PathStrokeType::mitered));
        for (int i = 1; i < 2 * n; i += 2) g.fillEllipse (x1 - 4.0f - (float) i * 6.0f - 1.2f, cy + 4.5f, 2.4f, 2.4f);
    }
}

// ---------------------------------------------------------------- Fractaluc-Zeichen
// Koch-Schneeflocke (Fraktal) als Rahmen, innen die Saat des Lebens (sieben Kreise) – Fraktal und heilige Geometrie in einem Zeichen.
inline void kochEdge (juce::Path& p, juce::Point<float> a, juce::Point<float> b, int depth)
{
    if (depth <= 0) { p.lineTo (b); return; }
    const auto d = b - a;
    const auto p1 = a + d * (1.0f / 3.0f), p2 = a + d * (2.0f / 3.0f);
    const juce::Point<float> peak (p1.x + (d.x * 0.5f + d.y * 0.8660254f) / 3.0f, p1.y + (d.y * 0.5f - d.x * 0.8660254f) / 3.0f);
    kochEdge (p, a, p1, depth - 1); kochEdge (p, p1, peak, depth - 1); kochEdge (p, peak, p2, depth - 1); kochEdge (p, p2, b, depth - 1);
}
inline juce::Path kochSnowflake (juce::Point<float> c, float radius, int depth)
{
    juce::Path p;
    juce::Point<float> v[3];
    for (int k = 0; k < 3; ++k) { const float a = -1.5707963f + 6.2831853f * (float) k / 3.0f; v[k] = { c.x + std::cos (a) * radius, c.y + std::sin (a) * radius }; }
    p.startNewSubPath (v[0]);
    kochEdge (p, v[0], v[1], depth); kochEdge (p, v[1], v[2], depth); kochEdge (p, v[2], v[0], depth);
    p.closeSubPath();
    return p;
}
inline void logo (juce::Graphics& g, juce::Point<float> c, float radius, juce::Colour main, juce::Colour gold)
{
    const float R = radius;
    g.setGradientFill (juce::ColourGradient (main.withAlpha (0.28f), c.x, c.y, main.withAlpha (0.0f), c.x + R * 1.5f, c.y, true));
    g.fillEllipse (c.x - R * 1.5f, c.y - R * 1.5f, R * 3.0f, R * 3.0f);
    const auto flake = kochSnowflake (c, R * 1.12f, R > 40.0f ? 3 : 2);
    g.setColour (main.withAlpha (0.12f)); g.fillPath (flake);
    g.setColour (main); g.strokePath (flake, juce::PathStrokeType (std::max (1.0f, R * 0.065f), juce::PathStrokeType::mitered));
    // Saat des Lebens: Mittelkreis und sechs Kreise darum, alle gleich groß
    const float r = R * 0.30f;
    const float lw = std::max (0.8f, R * 0.045f);
    g.setColour (gold.withAlpha (0.95f));
    g.drawEllipse (c.x - r, c.y - r, 2.0f * r, 2.0f * r, lw);
    for (int k = 0; k < 6; ++k)
    {
        const float a = 6.2831853f * (float) k / 6.0f + 0.5235988f;
        g.drawEllipse (c.x + std::cos (a) * r - r, c.y + std::sin (a) * r - r, 2.0f * r, 2.0f * r, lw);
    }
    g.setColour (gold); g.fillEllipse (c.x - R * 0.07f, c.y - R * 0.07f, R * 0.14f, R * 0.14f);
}
}
