#pragma once
// GEOMETRIE: mathematische Formen und Systeme als Melodie-Motoren für den KOSMOS-Spieler.
// Jede Form erzeugt eine Bahn aus Punkten. Ein gemeinsamer Übersetzer macht daraus Musik:
//   Polar:     Winkel -> Tonstufe (eine Umdrehung = eine Oktave der Skala), Abstand zur Mitte -> Oktave + Lautstärke
//   Kartesisch: x (bzw. y) -> Tonhöhe, die andere Achse -> Lautstärke
//   Bewegung:  fast stehen -> Pause (Atem), scharfe Kurve -> Akzent, Mitte -> Pause
// Regler: Rotation, Ausdehnung, Verzerrung, Symmetrie (k-fach), Komplexität (Form-Parameter), Evolution (über Durchläufe)
#include "Theory.h"
#include "MusterPlay.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <random>
#include <vector>

namespace psy::geo
{
enum Form { Spirale = 0, Rose, Lissajous, Spirograph, Torus, Fraktal, Fibonacci, Zellautomat, Lorenz, Mandala, Treppe, Primzahlen, Verzweigung, NumForms };

inline const std::vector<const char*>& formNames()
{
    static const std::vector<const char*> n = { "Spirale", "Rose", "Lissajous", "Spirograph", "Torus-Knoten", "Fraktal (Drachenkurve)", "Fibonacci (Sonnenblume)",
                                                "Zellautomat", "Lorenz-Chaos", "Mandala", "Unmögliche Treppe", "Primzahlen", "Verzweigung" };
    return n;
}
inline const std::vector<const char*>& formInfo()
{
    static const std::vector<const char*> n = {
        "Dreht sich von innen nach außen – die Melodie steigt in Kreisen durch die Oktaven.",
        "Blütenblätter: jedes Blatt ist ein Motiv, in der Mitte atmet die Melodie (Pause).",
        "Zwei Schwingungen gegeneinander – komplexe, immer wiederkehrende Muster.",
        "Kreise in Kreisen – verschachtelte, hypnotische Sequenzen.",
        "Ein Knoten um einen Ring – die Melodie windet sich auf und ab.",
        "Drachenkurve: Muster im Muster, kantig und überraschend.",
        "Goldener Winkel: jede Note springt 137,5° weiter – nie gleich, immer harmonisch.",
        "Zellen leben und sterben nach einer Regel – Rhythmus und Töne entstehen von selbst.",
        "Chaotischer Attraktor: unvorhersehbar, aber zusammenhängend – kein reiner Zufall.",
        "Ringe sind Oktaven, Speichen sind Töne – eine Melodie wie ein Mandala.",
        "Steigt (oder fällt) endlos und landet doch immer wieder am Anfang (Shepard-Illusion).",
        "Primzahlen bestimmen Töne und Rhythmus – unregelmäßig, aber nie zufällig.",
        "Eine Note teilt sich in Äste – die Melodie wächst wie ein Baum nach oben." };
    return n;
}

struct Settings
{
    int form = 0;
    float rotation = 0.0f;   // 0..1 (eine Umdrehung)
    float expand = 0.0f;     // -1..1 (zusammenziehen .. ausdehnen)
    float distort = 0.0f;    // 0..1
    int symmetry = 1;        // 1..8
    float complexity = 0.5f; // 0..1
    float evolution = 0.3f;  // 0..1
    float chaos = 0.0f;      // 0..1
    float density = 1.0f;    // 0..1
    int octaves = 2;         // 1..4
    int length = 16;         // Punkte pro Durchlauf
};

enum Mapping { Polar = 0, CartX, CartY };

struct Pt { float x = 0.0f, y = 0.0f; bool rest = false; };

struct Shape
{
    std::vector<Pt> pts;
    int mapping = Polar;
    bool dots = false;       // Zellautomat: Punkte statt Linie
    bool shepard = false;    // Treppe: Oktav-Doppel mit Überblendung
};

namespace detail
{
    constexpr float twoPi = 6.2831853f;
    inline uint32_t hash (uint32_t x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16; return x; }
    inline float unit (uint32_t h) { return (float) (h & 0xffffffu) / 16777216.0f; }
    inline bool isPrime (int n) { if (n < 2) return false; for (int d = 2; d * d <= n; ++d) if (n % d == 0) return false; return true; }

    // Linie aus Eckpunkten gleichmäßig in N Punkte zerlegen
    inline std::vector<Pt> resample (const std::vector<Pt>& poly, int N)
    {
        std::vector<Pt> out;
        if (poly.empty() || N <= 0) return out;
        std::vector<float> acc (poly.size(), 0.0f);
        for (size_t i = 1; i < poly.size(); ++i) acc[i] = acc[i - 1] + std::hypot (poly[i].x - poly[i - 1].x, poly[i].y - poly[i - 1].y);
        const float total = acc.back();
        size_t k = 0;
        for (int i = 0; i < N; ++i)
        {
            const float d = total * (float) i / (float) N;
            while (k + 1 < poly.size() - 1 && acc[k + 1] < d) ++k;
            const size_t k1 = std::min (k + 1, poly.size() - 1);
            const float seg = acc[k1] - acc[k];
            const float u = seg > 1e-6f ? (d - acc[k]) / seg : 0.0f;
            out.push_back ({ poly[k].x + (poly[k1].x - poly[k].x) * u, poly[k].y + (poly[k1].y - poly[k].y) * u, false });
        }
        return out;
    }
    inline void normalize (std::vector<Pt>& p)
    {
        if (p.empty()) return;
        float minX = 1e9f, maxX = -1e9f, minY = 1e9f, maxY = -1e9f;
        for (auto& q : p) { minX = std::min (minX, q.x); maxX = std::max (maxX, q.x); minY = std::min (minY, q.y); maxY = std::max (maxY, q.y); }
        const float cx = 0.5f * (minX + maxX), cy = 0.5f * (minY + maxY);
        const float s = 2.0f / std::max (1e-6f, std::max (maxX - minX, maxY - minY));
        for (auto& q : p) { q.x = (q.x - cx) * s; q.y = (q.y - cy) * s; }
    }
}

// Rohe Form (vor Rotation/Ausdehnung/Verzerrung/Symmetrie). N = Anzahl Punkte, phase = Verschiebung entlang der Bahn (0..1)
inline Shape rawShape (const Settings& s, int N, float phase, int cycle, uint32_t seed)
{
    using namespace detail;
    Shape sh;
    const float c = std::clamp (s.complexity, 0.0f, 1.0f);
    auto tAt = [&] (int i) { return std::fmod ((float) i / (float) N + phase + 10.0f, 1.0f); };
    switch (s.form)
    {
        case Spirale:
        {
            const float turns = 1.0f + std::round (c * 4.0f);
            const bool inward = (cycle % 2) == 1 && s.evolution > 0.15f;          // jede zweite Runde nach innen zurück
            for (int i = 0; i < N; ++i)
            {
                float t = tAt (i);
                if (inward) t = 1.0f - t;
                const float a = twoPi * turns * t;
                const float r = 0.08f + 0.92f * t;
                sh.pts.push_back ({ r * std::sin (a), r * std::cos (a), false });
            }
            break;
        }
        case Rose:
        {
            const int k = 2 + (int) std::round (c * 6.0f);                          // 2..8 Blätter (ungerade: k, gerade: 2k)
            for (int i = 0; i < N; ++i)
            {
                const float a = twoPi * tAt (i) * ((k % 2) ? 0.5f : 1.0f);
                const float r = std::cos ((float) k * a);
                sh.pts.push_back ({ r * std::sin (a), r * std::cos (a), false });
            }
            break;
        }
        case Lissajous:
        {
            static const int ratios[][2] = { { 1, 2 }, { 2, 3 }, { 3, 4 }, { 3, 5 }, { 4, 5 }, { 5, 6 }, { 5, 8 } };
            const auto& rt = ratios[(int) std::round (c * 6.0f)];
            const float ph = 0.25f * twoPi + (float) cycle * s.evolution * 0.35f;
            for (int i = 0; i < N; ++i)
            {
                const float t = twoPi * tAt (i);
                sh.pts.push_back ({ std::sin ((float) rt[0] * t + ph), std::sin ((float) rt[1] * t), false });
            }
            sh.mapping = CartX;
            break;
        }
        case Spirograph:
        {
            static const float rr[] = { 0.25f, 0.4f, 0.3f, 0.2f, 0.36f, 0.29f };
            const float r = rr[(int) std::round (c * 5.0f)];
            const float d = 0.6f * r + 0.2f;
            const float R = 1.0f;
            // Anzahl Umläufe bis die Figur sich schließt (gerundet)
            const float loops = std::min (8.0f, std::round (1.0f / r));
            for (int i = 0; i < N; ++i)
            {
                const float t = twoPi * loops * tAt (i);
                const float x = (R - r) * std::cos (t) + d * std::cos ((R - r) / r * t);
                const float y = (R - r) * std::sin (t) - d * std::sin ((R - r) / r * t);
                sh.pts.push_back ({ x / (R - r + d), y / (R - r + d), false });
            }
            break;
        }
        case Torus:
        {
            static const int pq[][2] = { { 2, 3 }, { 2, 5 }, { 3, 4 }, { 3, 5 }, { 2, 7 }, { 3, 7 } };
            const auto& k = pq[(int) std::round (c * 5.0f)];
            for (int i = 0; i < N; ++i)
            {
                const float t = twoPi * tAt (i);
                const float r = 0.62f + 0.36f * std::cos ((float) k[1] * t);
                const float a = (float) k[0] * t;
                sh.pts.push_back ({ r * std::sin (a), r * std::cos (a), false });
            }
            break;
        }
        case Fraktal:
        {
            // Drachenkurve (Faltung): Ordnung 4..9
            const int order = 4 + (int) std::round (c * 5.0f);
            std::vector<int> turns;
            for (int o = 0; o < order; ++o)
            {
                std::vector<int> nt = turns;
                nt.push_back (1);
                for (auto it = turns.rbegin(); it != turns.rend(); ++it) nt.push_back (-*it);
                turns.swap (nt);
            }
            std::vector<Pt> poly { { 0.0f, 0.0f, false } };
            int dir = 0; float x = 0.0f, y = 0.0f;
            static const int dx[] = { 1, 0, -1, 0 }, dy[] = { 0, 1, 0, -1 };
            x += (float) dx[dir]; y += (float) dy[dir]; poly.push_back ({ x, y, false });
            for (int tn : turns) { dir = (dir + (tn > 0 ? 1 : 3)) % 4; x += (float) dx[dir]; y += (float) dy[dir]; poly.push_back ({ x, y, false }); }
            normalize (poly);
            auto rs = resample (poly, N * 4);
            const int off = (int) std::floor (phase * (float) N * 4.0f);
            for (int i = 0; i < N; ++i) sh.pts.push_back (rs[(size_t) ((i * 4 + off) % (int) rs.size())]);
            sh.mapping = CartX;
            break;
        }
        case Fibonacci:
        {
            // Sonnenblume: goldener Winkel (Komplexität verstimmt ihn leicht -> andere Spiralarme)
            const float golden = 137.50776f + (c - 0.5f) * 6.0f;
            const int start = (int) std::floor (phase * 89.0f) + cycle * (s.evolution > 0.15f ? N : 0);
            const int total = std::max (N, 89);
            for (int i = 0; i < N; ++i)
            {
                const int n = (start + i) % total + 1;
                const float a = golden * (float) n * twoPi / 360.0f;
                const float r = std::sqrt ((float) n / (float) total);
                sh.pts.push_back ({ r * std::sin (a), r * std::cos (a), false });
            }
            break;
        }
        case Zellautomat:
        {
            static const int rules[] = { 30, 90, 110, 150, 45, 73, 105 };
            const int rule = rules[(int) std::round (c * 6.0f)];
            const int W = 16;
            const int rows = (N + W - 1) / W;
            const int gen0 = s.evolution > 0.05f ? cycle * rows : 0;
            std::vector<int> cells ((size_t) W, 0);
            cells[(size_t) (W / 2)] = 1;
            for (int b = 0; b < 3; ++b) cells[(size_t) (hash (seed + (uint32_t) b) % (uint32_t) W)] = 1;
            auto stepCa = [&]
            {
                std::vector<int> nx ((size_t) W, 0);
                for (int x = 0; x < W; ++x)
                {
                    const int l = cells[(size_t) ((x + W - 1) % W)], m = cells[(size_t) x], r = cells[(size_t) ((x + 1) % W)];
                    nx[(size_t) x] = (rule >> (l * 4 + m * 2 + r)) & 1;
                }
                cells.swap (nx);
            };
            for (int g = 0; g < (gen0 % 512); ++g) stepCa();
            for (int i = 0; i < N; ++i)
            {
                const int col = i % W;
                if (col == 0 && i > 0) stepCa();
                const int row = i / W;
                sh.pts.push_back ({ -1.0f + 2.0f * ((float) col + 0.5f) / (float) W, 0.9f - 1.8f * ((float) row + 0.5f) / (float) std::max (1, rows), cells[(size_t) col] == 0 });
            }
            sh.mapping = CartX;
            sh.dots = true;
            break;
        }
        case Lorenz:
        {
            double x = 0.1 + 0.4 * unit (hash (seed)), y = 0.0, z = 20.0;
            const double dt = 0.006 + 0.012 * c;                   // Komplexität = Geschwindigkeit durch den Attraktor
            const int sub = 4;
            const int skip = 300 + (s.evolution > 0.05f ? (cycle % 48) * N * sub : 0) + (int) (phase * (float) N * (float) sub);
            auto adv = [&] { const double dx = 10.0 * (y - x), dy = x * (28.0 - z) - y, dz = x * y - 8.0 / 3.0 * z; x += dx * dt; y += dy * dt; z += dz * dt; };
            for (int k = 0; k < skip; ++k) adv();
            for (int i = 0; i < N; ++i)
            {
                for (int k = 0; k < sub; ++k) adv();
                sh.pts.push_back ({ (float) (x / 20.0), (float) ((z - 25.0) / 20.0), false });
            }
            sh.mapping = CartX;
            break;
        }
        case Mandala:
        {
            const int spokes = 4 + (int) std::round (c * 8.0f);    // 4..12 Speichen
            const int rings = std::max (2, s.octaves + 1);
            const int jump = spokes % 3 == 0 ? 2 : 3;               // Sternsprung über die Speichen
            const int off = (int) std::floor (phase * (float) spokes);
            for (int i = 0; i < N; ++i)
            {
                const int sp = (off + i * jump) % spokes;
                int ring = (i / spokes) % (2 * rings - 2);
                if (ring >= rings) ring = 2 * rings - 2 - ring;          // aus- und wieder einatmen
                const float r = 0.3f + 0.7f * (float) ring / (float) (rings - 1);
                const float a = twoPi * (float) sp / (float) spokes;
                sh.pts.push_back ({ r * std::sin (a), r * std::cos (a), false });
            }
            break;
        }
        case Treppe:
        {
            // Penrose-Treppe: vier Seiten, Stufen laufen im Kreis – klingt endlos steigend
            const int steps = 8 + (int) std::round (c * 8.0f);
            const bool down = s.evolution > 0.6f && (cycle / 2) % 2 == 1;
            for (int i = 0; i < N; ++i)
            {
                float t = std::fmod ((float) i / (float) steps + phase, 1.0f);
                if (down) t = 1.0f - t;
                const float side = t * 4.0f;
                const int sd = std::min (3, (int) side);
                const float u = side - (float) sd;
                float x = 0, y = 0;
                if (sd == 0) { x = -0.8f + 1.6f * u; y = 0.8f; }
                else if (sd == 1) { x = 0.8f; y = 0.8f - 1.6f * u; }
                else if (sd == 2) { x = 0.8f - 1.6f * u; y = -0.8f; }
                else { x = -0.8f; y = -0.8f + 1.6f * u; }
                sh.pts.push_back ({ x, y, false });
            }
            sh.shepard = true;
            break;
        }
        case Primzahlen:
        {
            // Sacks-Spirale: Primzahl p bei Winkel sqrt(p)·2π, Radius sqrt(p) – Rhythmus: Primzahl-Positionen
            const int modA = 2 + (int) std::round (c * 4.0f);
            int p = 2 + (int) (phase * 50.0f) + (s.evolution > 0.05f ? (cycle % 40) * 7 : 0);
            const float pmax = (float) (p + 6 * N);
            for (int i = 0; i < N; ++i)
            {
                while (! isPrime (p)) ++p;
                const float a = twoPi * std::sqrt ((float) p);
                const float r = std::sqrt ((float) p / pmax);
                const bool rest = ! isPrime (i + modA) && (i % 4) != 0;
                sh.pts.push_back ({ r * std::sin (a), r * std::cos (a), rest });
                ++p;
            }
            break;
        }
        case Verzweigung:
        default:
        {
            // Binärbaum: Tiefe 3..6, Weg durch den Baum (Stamm -> Ast -> Zweig -> zurück)
            const int depth = 3 + (int) std::round (c * 3.0f);
            std::vector<Pt> poly;
            std::mt19937 rng (seed + (uint32_t) (s.evolution > 0.05f ? cycle : 0) * 977u);
            std::uniform_real_distribution<float> jit (-0.25f, 0.25f);
            std::function<void (float, float, float, float, int)> grow = [&] (float x, float y, float a, float len, int d)
            {
                const float nx = x + len * std::sin (a), ny = y + len * std::cos (a);
                poly.push_back ({ x, y, false });
                poly.push_back ({ nx, ny, false });
                if (d > 0)
                {
                    grow (nx, ny, a - 0.45f + jit (rng), len * 0.72f, d - 1);
                    grow (nx, ny, a + 0.45f + jit (rng), len * 0.72f, d - 1);
                }
                poly.push_back ({ x, y, true });   // zurück zum Ast: Pause
            };
            grow (0.0f, -1.0f, 0.0f, 0.6f, depth);
            normalize (poly);
            const int off = (int) std::floor (phase * (float) poly.size());
            for (int i = 0; i < N; ++i)
            {
                const size_t k = (size_t) ((off + i * std::max (1, (int) poly.size() / N)) % (int) poly.size());
                sh.pts.push_back (poly[k]);
            }
            sh.mapping = CartY;
            break;
        }
    }
    return sh;
}

// Form + Regler (Rotation, Ausdehnung, Verzerrung, Symmetrie, Evolution)
inline Shape shape (const Settings& s, int N, int cycle, uint32_t seed)
{
    using namespace detail;
    const float ev = std::clamp (s.evolution, 0.0f, 1.0f);
    const float phase = ev * 0.11f * (float) cycle;                                            // Bahn wandert weiter
    Shape sh = rawShape (s, N, std::fmod (phase, 1.0f), cycle, seed);
    const float rot = twoPi * (s.rotation + ev * 0.035f * (float) cycle);                      // dreht sich langsam
    const float breath = ev * 0.35f * std::sin ((float) cycle * 0.9f);                         // atmet
    const float scale = std::pow (2.0f, std::clamp (s.expand + breath, -1.2f, 1.2f) * 0.8f);
    const int k = std::clamp (s.symmetry, 1, 8);
    const float dist = std::clamp (s.distort, 0.0f, 1.0f);
    const float ws = 1.0f + 3.0f * unit (hash (seed ^ 0x9e37u));
    for (int i = 0; i < (int) sh.pts.size(); ++i)
    {
        auto& p = sh.pts[(size_t) i];
        float x = p.x, y = p.y;
        // Verzerrung: Wellen-Verformung
        if (dist > 0.0f)
        {
            const float nx = x + dist * 0.45f * std::sin (ws * y + 1.3f);
            const float ny = y + dist * 0.45f * std::sin (ws * x + 0.4f);
            x = nx; y = ny;
        }
        // Symmetrie: die Form wird k-mal um die Mitte gelegt (jedes Stück der Bahn eine Drehung weiter)
        const int part = (int) ((long) i * k / std::max (1, (int) sh.pts.size()));
        const float a = rot + twoPi * (float) part / (float) k;
        const float ca = std::cos (a), sa = std::sin (a);
        p.x = (x * ca + y * sa) * scale;
        p.y = (-x * sa + y * ca) * scale;
    }
    return sh;
}

// Melodie aus der Form. rootNote = gehaltene Taste
inline std::vector<kosmos::Step> build (int rootNote, const Key& key, const Settings& s, int cycle, uint32_t seed)
{
    using namespace detail;
    const int N = std::clamp (s.length, 2, 64);
    const Shape sh = shape (s, N, cycle, seed);
    const int S = std::max (1, key.size());
    const int O = std::clamp (s.octaves, 1, 4);
    const int range = S * O;
    const int d0 = key.nearestDegree (rootNote);
    std::vector<kosmos::Step> out ((size_t) N);
    int prevDeg = -9999;
    for (int i = 0; i < N; ++i)
    {
        const auto& p = sh.pts[(size_t) i];
        auto& st = out[(size_t) i];
        if (p.rest) continue;
        int deg = 0;
        float vel = 0.8f;
        const float rho = std::hypot (p.x, p.y);
        if (sh.shepard)
        {
            // Treppe: Stufe für Stufe; zwei Oktaven gleichzeitig, sanft überblendet -> endlos
            const int stepsPerOct = S;
            const int pos = posMod (i + (int) std::floor (std::atan2 (p.x, p.y) / twoPi * (float) stepsPerOct), stepsPerOct);
            const float fade = (float) pos / (float) stepsPerOct;            // 0 -> 1 über die Oktave
            st.note = key.degreeToNote (d0 + pos);
            st.vel = 0.35f + 0.6f * (1.0f - fade);
            st.note2 = key.degreeToNote (d0 + pos - S);
            st.vel2 = 0.35f + 0.6f * fade;
            continue;
        }
        if (sh.mapping == Polar)
        {
            if (rho < 0.06f) continue;                                         // Mitte = Atem
            float a = std::atan2 (p.x, p.y);
            if (a < 0.0f) a += twoPi;
            const int inOct = posMod ((int) std::lround (a / twoPi * (float) S), S);
            const int oct = std::clamp ((int) std::floor (std::min (rho, 0.999f) * (float) O), 0, O - 1);
            deg = inOct + S * oct;
            vel = 0.5f + 0.5f * std::min (1.0f, rho);
        }
        else
        {
            const float pv = sh.mapping == CartX ? p.x : p.y;
            const float ov = sh.mapping == CartX ? p.y : p.x;
            deg = std::clamp ((int) std::lround ((std::clamp (pv, -1.2f, 1.2f) + 1.0f) * 0.5f * (float) (range - 1)), -S, range + S);
            vel = 0.5f + 0.45f * std::clamp ((ov + 1.0f) * 0.5f, 0.0f, 1.0f);
        }
        // Bewegung: Stillstand -> Pause, scharfe Kurve -> Akzent
        if (i > 0 && i + 1 < N)
        {
            const auto& a = sh.pts[(size_t) i - 1];
            const auto& b = sh.pts[(size_t) i + 1];
            const float v1x = p.x - a.x, v1y = p.y - a.y, v2x = b.x - p.x, v2y = b.y - p.y;
            const float l1 = std::hypot (v1x, v1y), l2 = std::hypot (v2x, v2y);
            if (l1 > 1e-4f && l2 > 1e-4f)
            {
                const float cosT = (v1x * v2x + v1y * v2y) / (l1 * l2);
                if (cosT < 0.3f) vel += 0.18f;
            }
        }
        if (deg == prevDeg && ! sh.dots && (i % 4) != 0) { prevDeg = -9999; continue; }   // gleicher Ton bei langsamer Bahn = gehalten
        // Chaos: kleine Abweichungen (pro Durchlauf anders)
        const uint32_t h = hash (seed * 2654435761u + (uint32_t) cycle * 40503u + (uint32_t) i * 97u);
        if (unit (h) < s.chaos * 0.4f) deg += (h & 0x100u) ? 1 : -1;
        if (unit (h >> 3) < s.chaos * 0.12f) continue;
        // Dichte
        if (s.density < 0.999f && (i % 4) != 0 && unit (hash (h + 7u)) > s.density) continue;
        st.note = std::clamp (key.degreeToNote (d0 + deg), 0, 127);
        st.vel = std::clamp (vel, 0.1f, 1.0f);
        prevDeg = deg;
    }
    return out;
}
}
