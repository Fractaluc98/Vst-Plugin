// Motiv-Kern (Phase C1): Signatur, Ähnlichkeit, Formen, Gedächtnis, Segmentierung, keine Speicheranforderung
#include "core/Motif.h"
#include <atomic>
#include <cassert>
#include <cstdio>
#include <new>
#include <random>

static std::atomic<long> gAllocs { 0 };
static bool gCount = false;
void* operator new (std::size_t n) { if (gCount) ++gAllocs; if (void* p = std::malloc (n ? n : 1)) return p; throw std::bad_alloc(); }
void operator delete (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }

using namespace psy;

static motif::Signature sig (std::vector<int> pitches, std::vector<int> ioisEighths, const Key& k, int tickPerUnit = 480)
{
    std::vector<int64_t> st; int64_t t = 0;
    for (size_t i = 0; i < pitches.size(); ++i) { st.push_back (t); if (i < ioisEighths.size()) t += (int64_t) ioisEighths[i] * tickPerUnit; }
    return motif::fromNotes (st.data(), pitches.data(), (int) pitches.size(), k);
}

int main()
{
    Key k; k.root = 9; k.scale = 1;   // a-Moll (Skala 1 = Moll im Projekt)
    int fails = 0;
    auto check = [&] (bool ok, const char* what) { std::printf ("%s %s\n", ok ? "OK  " : "FEHL", what); if (! ok) ++fails; };

    // Grundmotiv: A C B A E (Rhythmus 1 1 2 1 in Achteln)
    const std::vector<int> m0 { 69, 72, 71, 69, 64 };
    const std::vector<int> r0 { 1, 1, 2, 1 };
    const auto a = sig (m0, r0, k);
    check (a.valid() && a.intervals() == 4, "Signatur: 5 Toene = 4 Intervalle");

    const auto same = motif::compare (a, a);
    check (same.score == 1000 && same.form == motif::Form::Same, "identisch = 1000");

    // Transponiert (diatonisch eine Terz hoeher, andere Halbtoene) und chromatisch transponiert
    std::vector<int> tr; for (int p : m0) tr.push_back (p + 12);
    const auto mOct = motif::compare (a, sig (tr, r0, k));
    check (mOct.score == 1000 && mOct.transposeSemis == 12, "Oktave hoeher = 1000, Transposition 12");
    std::vector<int> dia; for (int p : m0) dia.push_back (k.degreeToNote (k.nearestDegree (p) + 2));
    const auto mDia = motif::compare (a, sig (dia, r0, k));
    std::printf ("      diatonische Sequenz (+2 Stufen): %d\n", mDia.score);
    check (mDia.score >= 850, "diatonische Sequenz >= 850 (gleiche Stufen, andere Halbtoene)");

    // Augmentation: gleicher Rhythmus, doppelte Dauer
    const auto mAug = motif::compare (a, sig (m0, r0, k, 960));
    check (mAug.score == 1000 && mAug.tempoPermille == 2000, "Augmentation = 1000, Tempo 2000 Promille");

    // Umkehrung und Krebs
    std::vector<int> inv; for (int p : m0) inv.push_back (2 * m0[0] - p);
    const auto mInv = motif::compare (a, sig (inv, r0, k));
    std::printf ("      Umkehrung: %d Form %d\n", mInv.score, (int) mInv.form);
    check (mInv.form == motif::Form::Inverted && mInv.score >= 850, "Umkehrung erkannt (Form Inverted, >= 850)");
    std::vector<int> ret (m0.rbegin(), m0.rend()); std::vector<int> rr (r0.rbegin(), r0.rend());
    const auto mRet = motif::compare (a, sig (ret, rr, k));
    std::printf ("      Krebs: %d Form %d\n", mRet.score, (int) mRet.form);
    check (mRet.form == motif::Form::Retrograde && mRet.score >= 850, "Krebs erkannt (Form Retrograde, >= 850)");

    // Variante: ein Ton geaendert -> aehnlich, aber nicht gleich
    auto var = m0; var[2] = 74;
    const auto mVar = motif::compare (a, sig (var, r0, k));
    std::printf ("      ein Ton anders: %d\n", mVar.score);
    check (mVar.score >= 500 && mVar.score < 900, "Variante (ein Ton anders): 500..899");

    // Zufaellige Motive: im Mittel deutlich unaehnlich
    std::mt19937 rng (7);
    long sum = 0; int n = 0, high = 0;
    for (int t = 0; t < 400; ++t)
    {
        std::vector<int> p, r;
        int len = 4 + (int) (rng() % 5);
        for (int i = 0; i < len; ++i) p.push_back (55 + (int) (rng() % 25));
        for (int i = 0; i + 1 < len; ++i) r.push_back (1 + (int) (rng() % 3));
        const int s = motif::compare (a, sig (p, r, k)).score;
        sum += s; ++n; high += s >= 780 ? 1 : 0;
    }
    std::printf ("      400 Zufallsmotive: Mittel %ld, ueber Schwelle %d\n", sum / n, high);
    check (sum / n < 450 && high <= 8, "Zufallsmotive: Mittel < 450, hoechstens 2 % ueber der Schwelle");

    // Gedaechtnis: gleiches Motiv in drei Formen = eine id mit Zaehler 3; neue Motive belegen neue Plaetze
    motif::Memory mem;
    const auto sTr = sig (tr, r0, k), sInv = sig (inv, r0, k), sOther = sig ({ 60, 60, 60, 67, 67 }, { 2, 2, 2, 2 }, k);
    gCount = true; gAllocs = 0;   // nur observe/compare zaehlen (Signaturen oben vorbereitet)
    const auto id1 = mem.observe (a);
    const auto id2 = mem.observe (sTr);
    const auto id3 = mem.observe (sInv);
    const auto id4 = mem.observe (sOther);
    gCount = false;
    check (id1 == id2 && id1 == id3 && id4 != id1 && mem.used() == 2, "Gedaechtnis: Formen desselben Motivs = eine id");
    int cnt = 0; for (auto& s : mem.slots) if (s.id == id1) cnt = s.count;
    check (cnt == 3, "Gedaechtnis: Zaehler 3");
    check (gAllocs.load() == 0, "observe/compare ohne Speicheranforderung");

    // Ueberlauf: 40 verschiedene Motive -> 16 Plaetze, haeufiges Motiv bleibt
    for (int t = 0; t < 40; ++t)
    {
        std::vector<int> p { 60, 60 + (t % 7) + 1, 60 + (t % 11) - 5, 60 + t % 5, 62 + t % 9 };
        mem.observe (sig (p, { 1 + t % 3, 2, 1 + (t / 3) % 3, 1 }, k));
    }
    bool kept = false; for (auto& s : mem.slots) kept |= s.id == id1;
    check (mem.used() == motif::kMemSlots && kept, "Ueberlauf: 16 Plaetze, haeufiges Motiv bleibt erhalten");

    // Segmentierung: zwei Motive mit Pause, ein Akkord zaehlt als ein Ton, Laengenbegrenzung
    phrase::Phrase ph;
    auto add = [&] (int64_t st, int len, int pitch) { phrase::Note nt; nt.start = st; nt.length = len; nt.pitch = (uint8_t) pitch; ph.notes.push_back (nt); };
    int64_t t = 0;
    for (size_t i = 0; i < m0.size(); ++i) { const int ioi = 480 * (i < r0.size() ? r0[i] : 1); add (t, ioi - 40, m0[i]); t += ioi; }   // legato
    t += 960;   // Pause
    add (t, 400, 60); add (t, 400, 64); t += 480;   // Akkord
    for (int p : { 62, 64, 65 }) { add (t, 400, p); t += 480; }
    const auto segs = motif::segment (ph, 0);
    check (segs.size() == 2, "Segmentierung: 2 Motive durch Pause getrennt");
    if (segs.size() == 2)
    {
        const auto s1 = motif::fromPhrase (ph, 0, segs[0].first, segs[0].last, k);
        const auto s2 = motif::fromPhrase (ph, 0, segs[1].first, segs[1].last, k);
        check (motif::compare (a, s1).score == 1000, "Segment 1 = Grundmotiv");
        check (s2.n == 4 && s2.firstPitch == 64, "Segment 2: Akkord als ein Ton (oberster)");
    }
    phrase::Phrase lng; for (int i = 0; i < 40; ++i) { phrase::Note nt; nt.start = i * 240; nt.length = 200; nt.pitch = (uint8_t) (60 + i % 7); lng.notes.push_back (nt); }
    const auto sl = motif::segment (lng, 0);
    bool maxOk = ! sl.empty(); for (auto& s : sl) maxOk &= (s.last - s.first) <= (size_t) motif::kMaxNotes;
    check (maxOk && sl.size() == 3, "Segmentierung: Laufkette in Stuecke zu hoechstens 16 Toenen");

    std::printf ("motif: %s (%d Fehler)\n", fails == 0 ? "alle bestanden" : "FEHLER", fails);
    return fails;
}
