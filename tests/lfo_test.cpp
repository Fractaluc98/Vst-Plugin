#include "core/Lfo.h"
#include <cassert>
#include <iostream>
#include <set>
using namespace psy::lfo;
int main()
{
    Curve cv = Curve::standard();
    for (int sh = 0; sh < NumShapes; ++sh)
    {
        Engine e; Settings s; s.shape = sh;
        float lo = 2, hi = -2;
        for (int k = 0; k < 400; ++k) { const float v = e.process (s, k / 100.0, 10.0, 0.005, cv); lo = std::min (lo, v); hi = std::max (hi, v); assert (v >= -1.0f && v <= 1.0f); }
        std::cout << shapeNames()[(size_t) sh] << ": " << lo << " .. " << hi << "\n";
        if (sh <= Square || sh == Pulse) assert (hi > 0.9f && lo < -0.9f);
    }
    { Engine e; Settings s; s.delay = 1.0; s.rise = 1.0;
      assert (std::abs (e.process (s, 0.25, 0.5, 0.01, cv)) < 1e-6);
      assert (std::abs (e.process (s, 0.25, 1.5, 0.01, cv) - 0.5f) < 1e-3); }
    // Fall: nach dem Loslassen ausblenden
    { Engine e; Settings s; s.fall = 2.0;
      assert (std::abs (e.process (s, 0.25, 10, 0.01, cv, 1.0) - 0.5f) < 1e-3);
      assert (std::abs (e.process (s, 0.25, 10, 0.01, cv, 3.0)) < 1e-6); }
    // Polarität, Depth, Offset
    { Settings s; s.unipolar = true; assert (applyOutput (s, -1.0f) == 0.0f && applyOutput (s, 1.0f) == 1.0f);
      s.depth = 0.5f; assert (std::abs (applyOutput (s, 1.0f) - 0.5f) < 1e-6);
      Settings b; b.offset = 0.5f; assert (applyOutput (b, 1.0f) == 1.0f && std::abs (applyOutput (b, -1.0f) + 0.5f) < 1e-6); }
    // Pulsbreite
    { Settings s; s.shape = Pulse; s.width = 0.25f; int hi = 0; Engine e;
      for (int k = 0; k < 100; ++k) hi += e.process (s, k / 100.0, 10, 0.001, cv) > 0; assert (hi == 25); }
    // Quantisierung: 4 Stufen
    { Settings s; s.shape = SawUp; s.quant = 4; Engine e; std::set<int> lv;
      for (int k = 0; k < 100; ++k) lv.insert ((int) std::lround (e.process (s, k / 100.0, 10, 0.001, cv) * 1000)); assert (lv.size() == 4); }
    // Kurve: Punkte, Interpolation, Werkzeuge, Speichern
    { Curve c; c.n = 0; c.add (0.0f, 0.0f); c.add (0.5f, 1.0f); assert (c.n == 2);
      assert (std::abs (c.at (0.25) - 0.5f) < 1e-3); assert (std::abs (c.at (0.75) - 0.5f) < 1e-3);
      c.interp[0] = Step; assert (c.at (0.25) == 0.0f);
      c.interp[0] = Smooth; assert (c.at (0.1) < 0.2f);
      Curve r = c; r.invert(); assert (std::abs (r.at (0.0) - 1.0f) < 1e-6);
      Curve d = c; d.repeat(); assert (d.n == 4 && std::abs (d.at (0.25) - 1.0f) < 1e-3);
      Curve m = Curve::standard(); m.reverse(); assert (m.n == 4);
      Curve mi = Curve::standard(); mi.mirror(); assert (mi.n >= 3);
      const auto t = Curve::standard().toString(); Curve back = Curve::fromString (t);
      assert (back.n == 4 && std::abs (back.at (0.6) - Curve::standard().at (0.6)) < 1e-3);
      c.remove (0); assert (c.n == 1); }
    // Sync-Liste geordnet, alte Tempi übernehmen
    for (int i = 1; i < (int) syncNames().size(); ++i) assert (syncBeats (i) < syncBeats (i - 1));
    for (int o = 0; o < 14; ++o) assert (std::abs (syncBeats (syncFromOldRate (o)) - rateBeats (o)) < 1e-9);
    // Rückkopplung
    { std::array<std::array<bool, numLfos>, numLfos> ed {}; ed[0][1] = true;
      assert (wouldCycle (ed, 1, 0)); assert (! wouldCycle (ed, 0, 2)); assert (wouldCycle (ed, 2, 2)); ed[1][2] = true; assert (wouldCycle (ed, 2, 0)); }
    assert (std::abs (bendCurve (0.5f, 0.0f) - 0.5f) < 1e-6 && bendCurve (0.5f, 1.0f) < 0.5f && bendCurve (-0.5f, 1.0f) > -0.5f);
    std::cout << "lfo ok\n";
}
