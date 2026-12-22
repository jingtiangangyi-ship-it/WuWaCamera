#pragma once
#include <algorithm>
#include <cstdint>

namespace wuwa_window_wait {
// Retry discovery only. A failed client/profile check or camera hook is never retried.
template<class Find,class Clock,class Pause,class Progress>
auto ready(Find find,Clock clock,Pause pause,Progress progress,uint64_t timeout_ms=180000,uint64_t stable_ms=500) {
    using Window=decltype(find());
    const auto started=clock();
    uint64_t stable_since{},next_report{};
    Window candidate{};
    for(;;){
        const auto now=clock();
        if(now<started||now-started>=timeout_ms)return Window{};
        const auto elapsed=now-started;
        const auto current=find();
        if(current!=candidate){candidate=current;stable_since=now;}
        if(current&&now>=stable_since&&now-stable_since>=stable_ms)return current;
        if(elapsed>=next_report){progress(elapsed);next_report=elapsed+5000;}
        pause(static_cast<uint32_t>(std::min(uint64_t{100},timeout_ms-elapsed)));
    }
}
}
