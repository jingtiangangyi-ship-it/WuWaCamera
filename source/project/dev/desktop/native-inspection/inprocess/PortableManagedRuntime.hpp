#pragma once
#include "PortableRuntimeData.hpp"
#include "NativeAnchorReader.hpp"

namespace wuwa_portable_managed {
inline bool verify(HMODULE module){
    if(!module)return false;
    // Validate each API used by the existing bridge, including its field-offset constants.
    // Export names alone do not establish the embedding ABI.
    for(const auto& symbol:wuwa_portable_runtime_data::symbols){
        auto* entry=GetProcAddress(module,symbol.name);HMODULE owner{};
        if(!entry||!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(entry),&owner)||owner!=module)return false;
        const auto size=std::strlen(symbol.data)/2;std::vector<unsigned char> actual(size);
        if(!wuwa_anchor::copy_range(reinterpret_cast<uintptr_t>(entry),actual.data(),actual.size()))return false;
        auto nibble=[](char c){return c<='9'?c-'0':c-'a'+10;};
        for(size_t i=0;i<size;++i){const auto bits=(nibble(symbol.mask[i*2])<<4)|nibble(symbol.mask[i*2+1]);const auto value=(nibble(symbol.data[i*2])<<4)|nibble(symbol.data[i*2+1]);
            if((actual[i]&bits)!=(value&bits))return false;}
    }
    return true;
}
}
