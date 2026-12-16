#include "../src/core/LeadBlocks.h"
#include <cassert>
#include <cstdio>
using namespace psy;
static void show (const lead::Blocks& b, int P)
{
    std::string s;
    for (int l : b) { if (l < 0) { for (int i = 0; i < -l; ++i) s += "."; continue; } s += "#"; for (int i = 1; i < l; ++i) s += "-"; }
    std::printf ("%-34s (", s.c_str());
    for (int l : b) std::printf ("%d ", l);
    std::printf (")\n");
    assert (lead::blocksSum (b) == P);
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
    // 16.12. Kick-Regel: keine Note beginnt vor einem Beat und läuft darüber – alle Stufen, Längen, Antwort, Legato
    for (int lvl = 1; lvl <= 7; ++lvl)
        for (int P : { 8, 16, 32 })
            for (int seed = 1; seed <= 300; ++seed)
            {
                std::mt19937 rk ((uint32_t) seed);
                const auto bk = lead::makeBlocks (P, 0, lvl, true, rk);
                assert (lead::blocksSum (bk) == P);
                assert (lead::valid (bk, 0, std::max (lvl, 6), true));
                LeadSettings sk; sk.length = 32; sk.phrase = P; sk.level = lvl; sk.answer = seed % 2;
                sk.tone = ToneMode::Melody; sk.legato = (seed % 3) * 0.5f; sk.staccato = 0.0f;
                const auto pk = lead::build (bk, sk, 7, (uint32_t) seed, (uint32_t) seed * 7u);
                for (int i = 0; i < pk.length(); ++i)
                    if (pk.steps[(size_t) i].on) assert (i % 4 + pk.steps[(size_t) i].gate <= 4.0f + 1e-4f);
            }
    // Tauschen behält ganze Beat-Figuren und die Kick-Regel
    {
        std::mt19937 rs (5);
        const auto bs = lead::makeBlocks (16, 0, 5, true, rs);
        for (int k = 0; k < 50; ++k) { const auto sw = lead::swapBlocks (bs, 5, true, rs); assert (lead::blocksSum (sw) == 16); assert (lead::valid (sw, 0, 6, true)); }
    }
    // Pausen überleben den Weg Pattern -> Blöcke
    {
        const lead::Blocks pr { -2, 2, -1, 1, 2 };
        LeadSettings sp; sp.length = 8; sp.phrase = 8;
        const auto pp = lead::build (pr, sp, 7, 1, 2);
        assert (lead::blocksFromPattern (pp, 8) == pr);
    }
    std::puts ("Kick-Regel, Tauschen, Pausen ok");
    std::puts ("lead ok");
}
