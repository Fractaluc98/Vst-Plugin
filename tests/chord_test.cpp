#include "core/ChordDetect.h"
#include <cassert>
#include <iostream>
using namespace psy;
int main()
{
    assert (chord::name (chord::detect ({ 60, 64, 67 })) == "C");
    assert (chord::name (chord::detect ({ 57, 60, 64 })) == "Am");
    assert (chord::name (chord::detect ({ 64, 67, 72 })) == "C/E");          // 1. Umkehrung
    assert (chord::name (chord::detect ({ 67, 72, 76 })) == "C/G");          // 2. Umkehrung
    assert (chord::name (chord::detect ({ 62, 65, 68 })) == "Ddim");
    assert (chord::name (chord::detect ({ 60, 64, 67, 70 })) == "C7");
    assert (chord::name (chord::detect ({ 60, 63, 67, 70 })) == "Cm7");
    assert (chord::name (chord::detect ({ 60, 67 })) == "C5");
    assert (chord::detect ({ 54 }).root == 6);
    assert (chord::detect ({}).root == -1);
    std::cout << "chord ok\n";
}
