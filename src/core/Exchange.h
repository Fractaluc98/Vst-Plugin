#pragma once
// Lock-freier Austausch eines Werts fester Größe zwischen genau einem Schreiber und genau einem Leser
// (Dreifach-Puffer). Keine Sperre, keine Speicheranforderung, kein Warten – für Audio-Thread <-> GUI.
// Gleiches Prinzip wie phrase::PhraseExchange, aber für beliebige kopierbare Werte (HarmonyContext, Engine-Einstellungen).
#include <array>
#include <atomic>
#include <type_traits>

namespace psy
{
template <typename T>
class Exchange
{
    static_assert (std::is_trivially_copyable<T>::value, "Exchange<T>: T muss ohne Speicheranforderung kopierbar sein");
public:
    // nur Schreiber: Wert setzen und veröffentlichen
    void publish (const T& v) noexcept
    {
        buf[(size_t) w] = v;
        const int old = middle.exchange (w | kNew, std::memory_order_acq_rel);
        w = old & kIdx;
    }
    // nur Leser: neuesten veröffentlichten Wert holen (oder den zuletzt gelesenen behalten)
    const T& read() noexcept
    {
        if ((middle.load (std::memory_order_relaxed) & kNew) != 0)
        {
            const int old = middle.exchange (r, std::memory_order_acq_rel);
            r = old & kIdx;
        }
        return buf[(size_t) r];
    }
    bool isLockFree() const noexcept { return middle.is_lock_free(); }

private:
    static constexpr int kIdx = 3, kNew = 4;
    std::array<T, 3> buf {};
    std::atomic<int> middle { 1 };
    int w = 0, r = 2;
};
} // namespace psy
