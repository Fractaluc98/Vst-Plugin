// Motiv-Umformungen (C2): jede Umformung wird vom Motiv-Kern (C1) als verwandt erkannt, Tonart bleibt erhalten
#include "core/Motif.h"
#include "core/MotifTransform.h"
#include <cassert>
#include <cstdio>
using namespace psy;
using motif::Notes;

static motif::Signature sigOf (const Notes& n, const Key& k)
{
    int64_t st[motif::kMaxNotes]; int pi[motif::kMaxNotes]; int c = 0;
    for (auto& x : n) { if (c == motif::kMaxNotes) break; st[c] = x.start; pi[c] = x.pitch; ++c; }
    return motif::fromNotes (st, pi, c, k);
}

int main()
{
    int fails = 0;
    auto check = [&] (bool ok, const char* what) { std::printf ("%s %s\n", ok ? "OK  " : "FEHL", what); if (! ok) ++fails; };
    Key k; k.root = 9; k.scale = 1;   // a-Moll
    Notes q;
    const int pitches[] = { 69, 72, 71, 69, 64, 65 };
    const int iois[] = { 480, 480, 960, 480, 480, 960 };
    int64_t t = 0;
    for (int i = 0; i < 6; ++i) { phrase::Note n; n.start = t; n.length = iois[i] - 40; n.pitch = (uint8_t) pitches[i]; q.push_back (n); t += iois[i]; }
    const auto a = sigOf (q, k);
    auto inKey = [&] (const Notes& n) { for (auto& x : n) if (! k.isInScale (x.pitch)) return false; return true; };

    const auto seq = motif::sequence (q, k, 2);
    const auto mSeq = motif::compare (a, sigOf (seq, k));
    std::printf ("      Sequenz +2: %d\n", mSeq.score);
    check (inKey (seq) && mSeq.score >= 850 && mSeq.form == motif::Form::Same, "Sequenz: leitereigen, als gleiches Motiv erkannt (>= 850)");

    const auto inv = motif::invert (q, k);
    const auto mInv = motif::compare (a, sigOf (inv, k));
    std::printf ("      Umkehrung: %d Form %d\n", mInv.score, (int) mInv.form);
    check (inKey (inv) && inv.front().pitch == q.front().pitch && mInv.form == motif::Form::Inverted && mInv.score >= 850, "Umkehrung: um den ersten Ton, als Umkehrung erkannt");

    const auto ret = motif::retrograde (q);
    const auto mRet = motif::compare (a, sigOf (ret, k));
    std::printf ("      Krebs: %d Form %d\n", mRet.score, (int) mRet.form);
    check (mRet.form == motif::Form::Retrograde && mRet.score >= 900 && ret.front().start == q.front().start, "Krebs: als Krebs erkannt, gleicher Start");
    bool mono = true; for (size_t i = 0; i + 1 < ret.size(); ++i) mono &= ret[i].end() <= ret[i + 1].start;
    check (mono, "Krebs: bleibt einstimmig (keine Ueberlappung)");

    const auto aug = motif::stretch (q, 2, 1);
    const auto mAug = motif::compare (a, sigOf (aug, k));
    check (mAug.score == 1000 && mAug.tempoPermille == 2000, "Augmentation x2: 1000, Tempo 2000 Promille");
    const auto dim = motif::stretch (q, 1, 2);
    check (motif::compare (a, sigOf (dim, k)).tempoPermille == 500, "Diminution x1/2: Tempo 500 Promille");

    check (motif::fragment (q, 3).size() == 3 && motif::fragment (q, 10).size() == 6, "Fragment: erste n Toene");

    // Antwort: Schluss auf einem Ton des Tonika-Dreiklangs (a C e), Rhythmus gleich, verwandt aber nicht gleich
    const int tonic = (1 << 9) | (1 << 0) | (1 << 4);
    const auto ans = motif::answer (q, k, tonic);
    bool sameRhythm = ans.size() == q.size(); for (size_t i = 0; sameRhythm && i < q.size(); ++i) sameRhythm = ans[i].start == q[i].start;
    const int lastPc = posMod (ans.back().pitch, 12);
    const auto mAns = motif::compare (a, sigOf (ans, k));
    std::printf ("      Antwort: Schluss %d, Aehnlichkeit %d\n", (int) ans.back().pitch, mAns.score);
    check (sameRhythm && (lastPc == 9 || lastPc == 0 || lastPc == 4), "Antwort: gleicher Rhythmus, Schluss auf Tonika-Dreiklang");
    check (mAns.score >= 500 && mAns.score < 1000, "Antwort: verwandt (>= 500), aber keine Kopie (< 1000)");
    check (motif::shiftTo (ans, 7680).front().start == 7680, "shiftTo: Antwort hinter die Frage setzen");

    // Determinismus
    check (motif::answer (q, k, tonic).back().pitch == ans.back().pitch && motif::invert (q, k)[3].pitch == inv[3].pitch, "deterministisch");
    std::printf ("motiftransform: %s (%d Fehler)\n", fails == 0 ? "alle bestanden" : "FEHLER", fails);
    return fails;
}
