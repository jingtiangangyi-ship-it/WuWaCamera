#pragma once
#include <atomic>
#include <cstdint>
#include <limits>

namespace wuwa_fade {
class Gate {
    std::atomic<uint64_t> revision_{0},published_revision_{(std::numeric_limits<uint64_t>::max)()},tick_{0};
    std::atomic<uintptr_t> window_{0};
    std::atomic<bool> armed_{false};
    std::atomic<uint64_t> publication_attempts_{0},publications_{0},stale_publications_{0},clears_{0};
public:
    struct Snapshot {
        uint64_t revision{},published_revision{},tick{};
        uintptr_t window{};
        bool armed{},active{};
        const char* reason{"NOT_ARMED"};
        uint64_t publication_attempts{},publications{},stale_publications{},clears{};
    };
    static constexpr uint64_t lifetime_ms=250;
    uint64_t token() const noexcept { return revision_.load(); }
    void clear() noexcept { revision_.fetch_add(1);++clears_; }
    void clear(uint64_t expected) noexcept { if(revision_.compare_exchange_strong(expected,expected+1))++clears_; }
    void arm(bool enabled) noexcept { armed_=enabled;clear(); }
    void publish(uint64_t token,uint64_t tick,uintptr_t window) noexcept {
        ++publication_attempts_;
        if(revision_.load()!=token||!tick||!window){++stale_publications_;return;}
        window_=window;published_revision_=token;tick_=tick;
        ++publications_;
    }
    bool active(uint64_t now,uintptr_t foreground) const noexcept {
        const auto revision=revision_.load(),tick=tick_.load();
        return armed_.load()&&tick&&now>=tick&&now-tick<=lifetime_ms&&foreground&&
            foreground==window_.load()&&published_revision_.load()==revision&&revision_.load()==revision;
    }
    Snapshot snapshot(uint64_t now,uintptr_t foreground) const noexcept {
        Snapshot value;
        value.revision=revision_.load();value.published_revision=published_revision_.load();
        value.tick=tick_.load();value.window=window_.load();value.armed=armed_.load();
        value.publication_attempts=publication_attempts_.load();value.publications=publications_.load();
        value.stale_publications=stale_publications_.load();value.clears=clears_.load();
        value.active=active(now,foreground);
        value.reason=value.active?"ACTIVE":!value.armed?"NOT_ARMED":!value.tick?"NO_PUBLICATION":
            value.published_revision!=value.revision?"REVOKED":now<value.tick?"CLOCK_REVERSED":
            now-value.tick>lifetime_ms?"EXPIRED":!foreground?"NO_FOREGROUND":
            foreground!=value.window?"OTHER_FOREGROUND":"CONCURRENT_CHANGE";
        return value;
    }
};
inline Gate gate;

// Only a main render view can revoke or publish. Auxiliary views and queries
// may run after it while the render thread is still consuming its draw calls.
class Frame {
    Gate& gate_;
    uint64_t token_;
    bool authoritative_,accepted_{};
public:
    Frame(Gate& state,bool authoritative):gate_(state),token_(state.token()),authoritative_(authoritative){}
    ~Frame(){if(authoritative_&&!accepted_)gate_.clear(token_);}
    void accept(int mode,uint64_t tick,uintptr_t window) noexcept {
        if(!authoritative_)return;
        accepted_=true;
        if(mode==3)gate_.publish(token_,tick,window);else gate_.clear(token_);
    }
};
}
