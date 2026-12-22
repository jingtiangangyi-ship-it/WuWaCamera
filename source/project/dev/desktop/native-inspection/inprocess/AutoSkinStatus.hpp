#pragma once
#include <array>
#include <atomic>
#include <mutex>
#include <string>
namespace wuwa_auto_skin {
struct Status {std::wstring detail{L"自动皮肤：尚未检测"};uint64_t revision{};};
inline std::mutex status_mutex;
inline Status status;
inline std::array<std::atomic<bool>,129> active_families;
inline void publish_status(std::wstring detail){std::scoped_lock lock(status_mutex);if(status.detail!=detail){status.detail=std::move(detail);++status.revision;}}
inline Status get_status(){std::scoped_lock lock(status_mutex);return status;}
inline bool active_family(int family){return family>0&&family<static_cast<int>(active_families.size())&&active_families[family].load();}
}
