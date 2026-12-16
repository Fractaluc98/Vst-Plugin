#include "../src/core/LeadBlocks.h"
#include <cassert>
#include <cstdio>
using namespace psy;
static void show (const lead::Blocks& b, int P)
{
    std::string s;
    for (int l : b) { s += "#"; for (int i = 1; i < l; ++i) s += "-"; }
    std::printf ("%-34s (", s.c_str());
    for (int l : b) std::printf ("%d ", l);
    std::printf (")\n");
    int sum = 0; for (int l : b) sum += l; assert (sum == P);
}
int main()
{
    std::mt19937 r (7);
    for (int lvl = 1; lvl <= 6; ++lvl)
    {
        std::printf ("Stufe %d:\n", lvl);
        for (int k = 0; k < 4; ++k) { auto b = lead::makeBlocks (8, 0, lvl, true, r); assert (lead::valid (b, 0, lvl, true) || lvl == 6); show (b, 8); }
    }
    std::printf ("1 Takt, Stufe 5:\n");
    for (int k = 0; k < 3; ++k) show (lead::makeBlocks (16, 0, 5, true, r), 16);
    auto b = lead::makeBlocks (8, 0, 4, true, r);
    std::printf ("tauschen:\n"); show (b, 8); for (int k = 0; k < 3; ++k) show (lead::swapBlocks (b, 4, true, r), 8);
    std::printf ("teilen/zusammen:\n"); auto sp = lead::splitBlocks (b, 4, true, r); show (sp, 8); show (lead::mergeBlocks (sp, 4, true, r), 8);
    std::printf ("antwort:\n"); show (b, 8); show (lead::answerBlocks (b, 8, 4, true, r), 8);
    LeadSettings s; s.length = 16; s.phrase = 8; s.answer = 1; s.tone = ToneMode::Octaves;
    auto p = lead::build (b, s, 7, 11, 22);
    for (auto& st : p.steps) std::printf ("%s", st.on ? (st.degree > 0 ? "^" : "#") : ".");
    std::printf ("\n");
    auto back = lead::blocksFromPattern (p, 8);
    assert (back == b);
    // Stufe 7 (15.12.): durchgehend Sechzehntel, auch mit Antwort und 2 Takten
    for (int P : { 8, 16, 32 })
    {
        std::mt19937 r7 (3);
        const auto b7 = lead::makeBlocks (P, 0, 7, true, r7);
        assert ((int) b7.size() == P);
        for (int l : b7) assert (l == 1);
        LeadSettings s7; s7.length = 32; s7.phrase = P; s7.level = 7; s7.answer = 1; s7.tone = ToneMode::Single;
        const auto p7 = lead::build (b7, s7, 7, 5, 9);
        for (auto& st : p7.steps) assert (st.on && st.gate <= 1.0f);
    }
    std::puts ("Stufe 7: alles Sechzehntel ok");
    // 16.12. Kick-Regel: keine Note beginnt vor einem Beat und läuft darüber; keine Lücken (jeder Block = Note)
    for (int lvl = 1; lvl <= 7; ++lvl)
        for (int P : { 8, 16, 32 })
            for (int seed = 1; seed <= 300; ++seed)
            {
                std::mt19937 rk ((uint32_t) seed);
                auto bk = lead::makeBlocks (P, 0, lvl, true, rk);
                int sum = 0; for (int l : bk) { assert (l > 0); sum += l; } assert (sum == P);
                if (seed % 2) bk = lead::sliceBlocks (bk, true, rk);
                if (seed % 3 == 0) bk = lead::swapBlocks (bk, lvl, true, rk);
                sum = 0; for (int l : bk) { assert (l > 0); sum += l; } assert (sum == P);
                LeadSettings sk; sk.length = 32; sk.phrase = P; sk.level = lvl; sk.answer = seed % 2;
                sk.tone = ToneMode::Melody; sk.legato = (float) (seed % 3) * 0.5f; sk.staccato = 0.0f;
                const auto pk = lead::build (bk, sk, 7, (uint32_t) seed, (uint32_t) seed * 7u);
                int notes = 0;
                for (int i = 0; i < pk.length(); ++i)
                    if (pk.steps[(size_t) i].on) { ++notes; assert (i % 4 + pk.steps[(size_t) i].gate <= 4.0f + 1e-4f); }
                assert (notes > 0);
            }
    // Schere: mehr Noten, nie weniger
    {
        std::mt19937 rs (9);
        for (int k = 0; k < 200; ++k)
        {
            const auto b0 = lead::makeBlocks (16, 0, 3, true, rs);
            const auto b1 = lead::sliceBlocks (b0, true, rs);
            assert (b1.size() >= b0.size());
        }
    }
    std::puts ("Kick-Regel, Schere ok");
    std::puts ("lead ok");
}
