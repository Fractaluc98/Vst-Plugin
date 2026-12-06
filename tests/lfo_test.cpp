#include "core/Lfo.h"
#include <cassert>
#include <iostream>
using namespace psy::lfo;
int main()
{
    std::array<float, numPoints> pts {};
    for (int i = 0; i < numPoints; ++i) pts[(size_t) i] = (float) i / 15.0f;
    for (int sh = 0; sh < NumShapes; ++sh)
    {
        Engine e; Settings s; s.shape = sh;
        float lo = 2, hi = -2;
        for (int k = 0; k < 400; ++k) { const float v = e.process (s, k / 100.0, 10.0, 0.005, pts); lo = std::min (lo, v); hi = std::max (hi, v); assert (v >= -1.0f && v <= 1.0f); }
        std::cout << shapeNames()[(size_t) sh] << ": " << lo << " .. " << hi << "\n";
        if (sh <= Square) assert (hi > 0.9f && lo < -0.9f);
    }
    Engine e; Settings s; s.delay = 1.0; s.rise = 1.0;
    assert (std::abs (e.process (s, 0.25, 0.5, 0.01, pts)) < 1e-6);         // noch im Delay
    assert (std::abs (e.process (s, 0.25, 1.5, 0.01, pts) - 0.5f) < 1e-3); // halb eingeblendet
    std::cout << "lfo ok\n";
}
