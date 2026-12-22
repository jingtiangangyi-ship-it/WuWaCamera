#pragma once
#include <windows.h>
#include <cstdint>
#include <ostream>

namespace wuwa_diagnostic_identity {
inline uint64_t process_started_filetime() noexcept {
    static const uint64_t value=[] {
        FILETIME created{},exited{},kernel{},user{};
        if(!GetProcessTimes(GetCurrentProcess(),&created,&exited,&kernel,&user))return uint64_t{};
        return (uint64_t{created.dwHighDateTime}<<32)|created.dwLowDateTime;
    }();
    return value;
}
inline void write(std::ostream& out) {
    FILETIME now{};GetSystemTimeAsFileTime(&now);
    const auto ticks=(uint64_t{now.dwHighDateTime}<<32)|now.dwLowDateTime;
    // A PID can be reused. Keep the full creation time as a string for JSON readers.
    out<<"\"diagnostic_schema\":1,\"pid\":"<<GetCurrentProcessId()
       <<",\"process_started_filetime\":\""<<process_started_filetime()
       <<"\",\"reported_unix_ms\":"<<(ticks-116444736000000000ULL)/10000;
}
}
