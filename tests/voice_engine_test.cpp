#include "core/VoiceEngine.h"
#include "core/Voices.h"
#include <cassert>
#include <iostream>
#include <set>
using namespace psy;
using namespace psy::voices;
int main()
{
    // Aktivität: nie mehr als max, nur eingeschaltete Stimmen, nie leer
    for (int mode = 0; mode < NumActivities; ++mode)
        for (int mx = 1; mx <= 5; ++mx)
            for (int en : { 0b11111, 0b10101, 0b00110, 0b00001 })
            {
                std::set<int> seen;
                for (long long seg = 0; seg < 32; ++seg)
                {
                    const int m = activeMask (mode, seg, mx, en, 7u);
                    assert (popCount (m) >= 1 && popCount (m) <= mx);
                    assert ((m & ~en) == 0);
                    seen.insert (m);
                    assert (m == activeMask (mode, seg, mx, en, 7u));                    // deterministisch
                }
                if (mode != AllTogether && popCount (en) > mx) assert (seen.size() > 1);   // Stimmen wechseln
            }
    // Ruf & Antwort: abwechselnd Stimme 1 / die anderen
    assert (activeMask (CallResponse, 0, 5, 0b11111, 1u) == 0b00001);
    assert (activeMask (CallResponse, 1, 5, 0b11111, 1u) == 0b11110);
    // Schichten: 1,2,3 …
    assert (popCount (activeMask (Layered, 0, 3, 0b11111, 1u)) == 1 && popCount (activeMask (Layered, 2, 3, 0b11111, 1u)) == 3);
    // Fraktal: Lineal-Folge 1,2,1,3
    assert (popCount (activeMask (FractalAct, 0, 5, 0b11111, 1u)) == 1 && popCount (activeMask (FractalAct, 1, 5, 0b11111, 1u)) == 2
            && popCount (activeMask (FractalAct, 3, 5, 0b11111, 1u)) == 3);

    // Mutation: alle Verfahren bleiben in der Skala, ändern etwas, Anker bleibt hörbar, deterministisch
    Key key; key.root = 6; key.scale = 0;
    Settings vs; vs.loopLen = 16;
    const auto base = buildMotif (66, vs, key, 5u, {});
    for (int meth = 0; meth < NumMethods; ++meth)
        for (float amt : { 0.1f, 0.5f, 1.0f })
        {
            auto m = base;
            MutateSettings ms; ms.method = meth; ms.amount = amt; ms.complexity = 0.6f; ms.recursion = 2;
            mutate (m, 66, key, ms, 99u);
            auto m2 = base; mutate (m2, 66, key, ms, 99u);
            assert (m == m2);
            assert (m.size() == base.size() && m[0] >= 0);
            int diff = 0;
            for (size_t i = 0; i < m.size(); ++i) { diff += m[i] != base[i]; if (m[i] >= 0) assert (key.isInScale (m[i]) && m[i] <= 127); }
            if (amt >= 0.5f) assert (diff > 0);
        }
    // Harmonie: kleine Sekunde zu einer anderen Stimme wird bei voller Harmonie vermieden
    {
        HarmonyContext c; c.others[1] = 66; c.strongBeat = true;
        const int n = harmonize (67, key, c, 1.0f, 0.0f, 0.0f);   // G gegen F# (in F# phryg. ist G Skalenton)
        assert (roughness (n, 66) == 0 && key.isInScale (n));
        assert (harmonize (67, key, c, 0.0f, 0.0f, 0.0f) == 67);  // aus = unverändert
        HarmonyContext ch; ch.chordPcs = { 6, 9, 1 }; ch.strongBeat = true;
        const int t = harmonize (68, key, ch, 1.0f, 0.0f, 0.0f);
        assert (t % 12 == 6 || t % 12 == 9 || t % 12 == 1);
    }
    std::cout << "voice engine ok\n";
}
