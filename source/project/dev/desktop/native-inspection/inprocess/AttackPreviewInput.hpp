#pragma once
#include <atomic>
#include <cstdint>

namespace wuwa_attack_preview {
class Input {
    std::atomic<uint64_t> event_{};
public:
    static constexpr uint64_t release_hold_ms=650;
    void button(bool down,uint64_t now){event_.store((now<<1)|(down?1ULL:0ULL));}
    void cancel(){event_.store(0);}
    bool active(uint64_t now)const{
        const auto value=event_.load(),tick=value>>1;
        return value&&now>=tick&&((value&1)||now-tick<=release_hold_ms);
    }
};
}
