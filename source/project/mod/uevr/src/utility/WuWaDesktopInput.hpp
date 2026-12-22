#pragma once
#include <array>
#include <cstdint>

namespace wuwa_desktop {
struct KeyResult { int mode{-1}; bool consumed{false}; };
// Existing game-window messages only. No hooks, polling, synthetic input or UObject access.
class Keys {
    std::array<bool, 256> held{};
    std::array<bool, 4> owned{};
public:
    void reset() { held.fill(false); owned.fill(false); }
    KeyResult message(uint32_t msg, uint32_t key, bool repeated, bool allowed) {
        if (!allowed || msg == 0x0008 || msg == 0x0007 || msg == 0x001c) {
            reset(); return {};
        }
        if (key >= held.size()) return {};
        const bool down = msg == 0x0100 || msg == 0x0104;
        const bool up = msg == 0x0101 || msg == 0x0105;
        if (!down && !up) return {};
        const bool was = held[key]; held[key] = down;
        const int slot = key >= 0x70 && key <= 0x73 ? static_cast<int>(key - 0x70) : -1;
        if (slot < 0) return {};
        if (up) { const bool consume=owned[slot]; owned[slot]=false; return {-1,consume}; }
        const bool ctrl=held[0x11] || held[0xa2] || held[0xa3];
        const bool shift=held[0x10] || held[0xa0] || held[0xa1];
        if (!ctrl || !shift) return {};
        owned[slot]=true;
        constexpr std::array<int,4> modes{0,3,4,5};
        return {was || repeated ? -1 : modes[slot],true};
    }
};
}
