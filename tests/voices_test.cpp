#include "core/Voices.h"
#include <cassert>
#include <iostream>
using namespace psy;
int main()
{
    Key k; k.root = 6; k.scale = 0;
    voices::Settings s1; s1.loopLen = 16;
    auto lead = voices::buildMotif (66, s1, k, 3u, {});
    for (int t = 0; t < voices::NumTypes; ++t)
    {
        voices::Settings s; s.type = t; s.loopLen = t == 0 ? 16 : 12;
        auto m = voices::buildMotif (66, s, k, 5u, lead);
        assert ((int) m.size() == s.loopLen);
        std::cout << voices::typeNames()[(size_t) t] << ": ";
        for (int n : m) { std::cout << (n < 0 ? std::string (".") : std::to_string (n)) << " "; if (n >= 0) assert (k.isInScale (n) || t == 5); }
        std::cout << "\n";
    }
    std::mt19937 r (1);
    for (int i = 0; i < 20; ++i) voices::evolve (lead, 66, s1, k, r);
    for (int n : lead) assert (n < 0 || (n >= 0 && n <= 127));
    std::cout << "voices ok\n";
}
