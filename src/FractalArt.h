#pragma once
// Fraktale Ornamente (eigene Zeichnung im Code): streng symmetrisch, feine Linien, die sich einrollen und verzweigen –
// Petrol/Türkis mit Gold auf Schwarz. Einmal berechnet und als Bild gecacht, dann nur noch dezent darübergelegt.
#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>
#include <functional>

namespace fractal
{
inline const juce::Colour teal { 0xff2fd3c0 };
inline const juce::Colour gold { 0xffe8c37a };

// Eine eingerollte Ranke (log. Spirale) mit Seitenranken – rekursiv
inline void curl (juce::Path& lines, juce::Path& dots, juce::Point<float> p, float ang, float len, float turn, int depth)
{
    if (depth <= 0 || len < 2.5f) { dots.addEllipse (p.x - 1.0f, p.y - 1.0f, 2.0f, 2.0f); return; }
    const int steps = 18;
    juce::Point<float> q = p;
    lines.startNewSubPath (q);
    float a = ang;
    for (int i = 1; i <= steps; ++i)
    {
        const float t = (float) i / (float) steps;
        a = ang + turn * t * t * 2.4f;
        const float seg = len / (float) steps * (1.0f - 0.55f * t);
        q = q + juce::Point<float> (std::cos (a), std::sin (a)) * seg;
        lines.lineTo (q);
        if (i == 7 || i == 12)
        {
            const float side = (i == 7 ? 1.0f : -1.0f);
            curl (lines, dots, q, a + side * 1.05f, len * 0.46f, -turn * 0.9f, depth - 1);
        }
    }
    dots.addEllipse (q.x - 1.4f, q.y - 1.4f, 2.8f, 2.8f);
}

// Mandala: sym-fache Spiegel-Symmetrie, Speichen, feine Ringe, Ranken mit goldenen Spitzen
inline juce::Image mandala (int w, int h, int sym = 8, float density = 1.0f)
{
    juce::Image img (juce::Image::ARGB, std::max (1, w), std::max (1, h), true);
    juce::Graphics g (img);
    const juce::Point<float> c ((float) w * 0.5f, (float) h * 0.5f);
    const float R = std::min ((float) w, (float) h) * 0.5f;
    // Speichen und Ringe (Tiefe, wie ein Tunnel)
    for (int k = 0; k < sym * 6; ++k)
    {
        const float a = juce::MathConstants<float>::twoPi * (float) k / (float) (sym * 6);
        g.setColour (teal.withAlpha (k % 6 == 0 ? 0.16f : 0.05f));
        g.drawLine (c.x, c.y, c.x + std::cos (a) * R * 1.4f, c.y + std::sin (a) * R * 1.4f, k % 6 == 0 ? 0.9f : 0.6f);
    }
    for (int ring = 1; ring <= 9; ++ring)
    {
        const float rr = R * std::pow ((float) ring / 9.0f, 1.6f);
        g.setColour (teal.withAlpha (0.05f + 0.01f * (float) (ring % 3)));
        g.drawEllipse (c.x - rr, c.y - rr, rr * 2.0f, rr * 2.0f, 0.7f);
    }
    // Ranken, gespiegelt (jede Richtung links- und rechtsdrehend)
    juce::Path lines, dots;
    for (int k = 0; k < sym; ++k)
    {
        const float a = juce::MathConstants<float>::twoPi * (float) k / (float) sym;
        for (float mirror : { 1.0f, -1.0f })
        {
            const auto start = c + juce::Point<float> (std::cos (a), std::sin (a)) * R * 0.16f;
            curl (lines, dots, start, a + mirror * 0.25f, R * 0.62f * density, mirror * 1.0f, 4);
            const auto mid = c + juce::Point<float> (std::cos (a + juce::MathConstants<float>::pi / (float) sym), std::sin (a + juce::MathConstants<float>::pi / (float) sym)) * R * 0.55f;
            curl (lines, dots, mid, a + juce::MathConstants<float>::pi / (float) sym + mirror * 0.6f, R * 0.32f * density, -mirror * 1.2f, 3);
        }
    }
    g.setColour (teal.withAlpha (0.22f));
    g.strokePath (lines, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (teal.brighter (0.4f).withAlpha (0.55f));
    g.strokePath (lines, juce::PathStrokeType (0.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (gold.withAlpha (0.8f));
    g.fillPath (dots);
    // Mitte: goldener Stern
    juce::Path star;
    for (int k = 0; k < sym * 2; ++k)
    {
        const float a = juce::MathConstants<float>::twoPi * (float) k / (float) (sym * 2) - juce::MathConstants<float>::halfPi;
        const float rr = (k % 2 == 0 ? 0.11f : 0.045f) * R;
        const juce::Point<float> q (c.x + std::cos (a) * rr, c.y + std::sin (a) * rr);
        if (k == 0) star.startNewSubPath (q); else star.lineTo (q);
    }
    star.closeSubPath();
    g.setColour (gold.withAlpha (0.25f));
    g.fillPath (star);
    g.setColour (gold.withAlpha (0.7f));
    g.strokePath (star, juce::PathStrokeType (0.9f));
    return img;
}

// Kleines Eck-Ornament (zwei gespiegelte Ranken) für Panels
inline void corner (juce::Graphics& g, juce::Point<float> p, float size, float dirX, float dirY, float alpha)
{
    juce::Path lines, dots;
    const float a1 = std::atan2 (0.0f, dirX), a2 = std::atan2 (dirY, 0.0f);
    curl (lines, dots, p, a1, size, dirX * dirY * 1.0f, 2);
    curl (lines, dots, p, a2, size, -dirX * dirY * 1.0f, 2);
    g.setColour (teal.withAlpha (0.35f * alpha));
    g.strokePath (lines, juce::PathStrokeType (0.9f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (gold.withAlpha (0.6f * alpha));
    g.fillPath (dots);
}
} // namespace fractal
