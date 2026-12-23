#pragma once
#include <string>
#include <string_view>

namespace wuwa_managed_cache {
// A changed helper must never occupy a previous build's cache slot.
// Only naming uses a prefix. Publication and loading verify all 256 bits.
inline std::wstring directory(const wchar_t* prefix,std::string_view sha256){
    std::wstring name(prefix);
    name.append(sha256.begin(),sha256.begin()+16);
    return name;
}
}
