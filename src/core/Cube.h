#pragma once
// 26.12.2026: ZAUBERWÜRFEL – ein echter 3×3×3-Würfel, der dein Pattern verdreht.
// Das Pattern wird in acht gleich lange Blöcke geteilt; jeder Block sitzt auf einer Ecke des Würfels:
//   oberes Stockwerk  = erste Hälfte des Patterns (vorn links, vorn rechts, hinten rechts, hinten links = Block 1–4)
//   unteres Stockwerk = zweite Hälfte (gleiche Reihenfolge = Block 5–8)
// Eine Drehung tauscht vier Blöcke im Kreis. OBEN/UNTEN drehen nur die Reihenfolge innerhalb einer Hälfte; die vier
// Seiten mischen beide Hälften und verdrehen die Ecken – eine verdrehte Ecke spielt ihren Block eine Terz bzw. Quinte
// höher (immer in der Skala). Gelöster Würfel = dein Original. Jede Drehung lässt sich zurückdrehen: viermal dieselbe
// Seite = wieder wie vorher. Reines C++ ohne JUCE, Test: tests/cube_test.cpp.
#include "Pattern.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

namespace psy::cube
{
enum Face { U = 0, D, L, R, F, B, numFaces };   // oben, unten, links, rechts, vorn, hinten
constexpr int numMoves = 12;                     // Zug = Seite * 2 + (0 = im Uhrzeigersinn, 1 = dagegen)
inline const char* faceName (int f)
{
    static const char* n[] = { "OBEN", "UNTEN", "LINKS", "RECHTS", "VORN", "HINTEN" };
    return n[(size_t) std::clamp (f, 0, 5)];
}

struct V3 { int x = 0, y = 0, z = 0; };
struct M3
{
    int m[9] = { 1, 0, 0, 0, 1, 0, 0, 0, 1 };
    V3 mul (V3 v) const { return { m[0] * v.x + m[1] * v.y + m[2] * v.z, m[3] * v.x + m[4] * v.y + m[5] * v.z, m[6] * v.x + m[7] * v.y + m[8] * v.z }; }
    M3 mul (const M3& o) const
    {
        M3 r;
        for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j)
        { int s = 0; for (int k = 0; k < 3; ++k) s += m[i * 3 + k] * o.m[k * 3 + j]; r.m[i * 3 + j] = s; }
        return r;
    }
};
// Vierteldrehung um eine Achse (0 x, 1 y, 2 z); dir +1 = gegen den Uhrzeigersinn, wenn man von der Achsenspitze zur Mitte schaut
inline M3 quarter (int axis, int dir)
{
    M3 r;
    const int s = dir >= 0 ? 1 : -1;
    if (axis == 0) { const int t[9] = { 1, 0, 0, 0, 0, -s, 0, s, 0 }; std::copy (t, t + 9, r.m); }
    else if (axis == 1) { const int t[9] = { 0, 0, s, 0, 1, 0, -s, 0, 0 }; std::copy (t, t + 9, r.m); }
    else { const int t[9] = { 0, -s, 0, s, 0, 0, 0, 0, 1 }; std::copy (t, t + 9, r.m); }
    return r;
}

struct Cubie { V3 home; M3 rot; V3 pos() const { return rot.mul (home); } };

// Ecke -> Platz 0..7 in Spielreihenfolge (siehe oben)
inline int slotOf (V3 p)
{
    const int ring = p.z > 0 ? (p.x < 0 ? 0 : 1) : (p.x > 0 ? 2 : 3);
    return (p.y > 0 ? 0 : 4) + ring;
}

struct State
{
    std::array<Cubie, 26> c {};
    State()
    {
        int k = 0;
        for (int x = -1; x <= 1; ++x) for (int y = -1; y <= 1; ++y) for (int z = -1; z <= 1; ++z)
            if (x != 0 || y != 0 || z != 0) c[(size_t) k++].home = { x, y, z };
    }
    void turn (int move)
    {
        const int face = std::clamp (move / 2, 0, 5);
        const bool ccw = (move % 2) != 0;
        static const int axisOf[6] = { 1, 1, 0, 0, 2, 2 }, signOf[6] = { 1, -1, -1, 1, 1, -1 };
        const int axis = axisOf[face], sign = signOf[face];
        // im Uhrzeigersinn von außen gesehen = -90° um die nach außen zeigende Achse = (-sign)·90° um die positive Achse
        const M3 r = quarter (axis, (ccw ? 1 : -1) * sign);
        for (auto& q : c)
        {
            const V3 p = q.pos();
            const int coord = axis == 0 ? p.x : axis == 1 ? p.y : p.z;
            if (coord == sign) q.rot = r.mul (q.rot);
        }
    }
    bool solved() const
    {
        for (auto& q : c) for (int i = 0; i < 9; ++i) if (q.rot.m[i] != M3().m[i]) return false;
        return true;
    }
    // Ecken lesen: welcher Block (Heimat-Platz) sitzt auf Platz i, und wie ist er verdreht (0, 1, 2)
    void corners (std::array<int, 8>& source, std::array<int, 8>& twist) const
    {
        for (auto& q : c)
        {
            if (q.home.x == 0 || q.home.y == 0 || q.home.z == 0) continue;
            const int slot = slotOf (q.pos());
            source[(size_t) slot] = slotOf (q.home);
            const V3 n = q.rot.mul (V3 { 0, q.home.y, 0 });   // wohin zeigt die Fläche, die im gelösten Würfel oben/unten war
            twist[(size_t) slot] = n.y != 0 ? 0 : n.x != 0 ? 1 : 2;
        }
    }
    // Farbe eines sichtbaren Aufklebers: Seite (U, F oder R), Zeile/Spalte 0..2 -> Heimat-Seite 0..5 (-1 = nichts)
    // U: Spalte = x (-1..1), Zeile = z (-1 hinten .. 1 vorn);  F: Spalte = x, Zeile = y (1 oben .. -1 unten);  R: Spalte = z (1 vorn .. -1 hinten), Zeile = y
    int sticker (int face, int row, int col, int* cornerHomeSlot = nullptr) const
    {
        V3 want, normal;
        if (face == U)      { want = { col - 1, 1, row - 1 }; normal = { 0, 1, 0 }; }
        else if (face == F) { want = { col - 1, 1 - row, 1 }; normal = { 0, 0, 1 }; }
        else                { want = { 1, 1 - row, 1 - col }; normal = { 1, 0, 0 }; }
        if (cornerHomeSlot != nullptr) *cornerHomeSlot = -1;
        for (auto& q : c)
        {
            const V3 p = q.pos();
            if (p.x != want.x || p.y != want.y || p.z != want.z) continue;
            if (cornerHomeSlot != nullptr && q.home.x != 0 && q.home.y != 0 && q.home.z != 0) *cornerHomeSlot = slotOf (q.home);
            const V3 hn[3] = { { q.home.x, 0, 0 }, { 0, q.home.y, 0 }, { 0, 0, q.home.z } };
            for (auto& h : hn)
            {
                if (h.x == 0 && h.y == 0 && h.z == 0) continue;
                const V3 n = q.rot.mul (h);
                if (n.x == normal.x && n.y == normal.y && n.z == normal.z)
                    return h.y > 0 ? U : h.y < 0 ? D : h.x < 0 ? L : h.x > 0 ? R : h.z > 0 ? F : B;
            }
        }
        return -1;
    }
};

inline int inverseMove (int move) { return move ^ 1; }

// Zustand aus einer Zugfolge
inline State fromMoves (const std::vector<int>& moves) { State s; for (int m : moves) if (m >= 0 && m < numMoves) s.turn (m); return s; }

// Zugfolge kürzen: Zug und Gegenzug heben sich auf, viermal derselbe Zug auch
inline void simplify (std::vector<int>& moves)
{
    bool again = true;
    while (again)
    {
        again = false;
        for (size_t i = 0; i + 1 < moves.size(); ++i)
            if (moves[i + 1] == inverseMove (moves[i])) { moves.erase (moves.begin() + (long) i, moves.begin() + (long) i + 2); again = true; break; }
        if (again) continue;
        for (size_t i = 0; i + 3 < moves.size(); ++i)
            if (moves[i] == moves[i + 1] && moves[i] == moves[i + 2] && moves[i] == moves[i + 3]) { moves.erase (moves.begin() + (long) i, moves.begin() + (long) i + 4); again = true; break; }
    }
}

inline int twistDegrees (int twist) { return twist == 1 ? 2 : twist == 2 ? 4 : 0; }   // Terz bzw. Quinte in der Skala

// Würfel auf ein Pattern anwenden. Länge nicht durch 8 teilbar: der Rest am Ende bleibt, wie er ist.
// Gesperrte Noten bleiben an ihrer Stelle (ihr Step wird nicht überschrieben).
inline Pattern apply (const Pattern& base, const State& s)
{
    Pattern out = base;
    const int len = base.length();
    const int bl = len / 8;
    if (bl <= 0) return out;
    std::array<int, 8> source {}, twist {};
    s.corners (source, twist);
    for (int slot = 0; slot < 8; ++slot)
        for (int k = 0; k < bl; ++k)
        {
            const int to = slot * bl + k, from = source[(size_t) slot] * bl + k;
            if (base.steps[(size_t) to].locked) continue;
            auto st = base.steps[(size_t) from];
            if (st.locked) { st = {}; }                        // eine gesperrte Note wandert nicht mit (sie bleibt an ihrem Platz)
            if (st.on)
            {
                st.degree += twistDegrees (twist[(size_t) slot]);
                // Note nicht über den Block hinausragen lassen (sonst überlagert sie den Nachbarblock, der jetzt ein anderer ist)
                const float room = (float) (bl - k);
                if (st.gate > room && ! st.legato) st.gate = room;
            }
            out.steps[(size_t) to] = st;
        }
    return out;
}

inline std::string movesToString (const std::vector<int>& moves)
{
    std::string s;
    for (int m : moves) { if (! s.empty()) s += ' '; s += std::to_string (m); }
    return s;
}
inline std::vector<int> movesFromString (const std::string& s)
{
    std::vector<int> out;
    size_t i = 0;
    while (i < s.size())
    {
        while (i < s.size() && (s[i] < '0' || s[i] > '9')) ++i;
        if (i >= s.size()) break;
        int v = 0;
        while (i < s.size() && s[i] >= '0' && s[i] <= '9') { v = v * 10 + (s[i] - '0'); ++i; }
        if (v >= 0 && v < numMoves && out.size() < 200) out.push_back (v);
    }
    return out;
}
inline std::string moveText (int move) { return std::string (faceName (move / 2)) + ((move % 2) != 0 ? " zurück" : ""); }
}
