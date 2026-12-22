#pragma once
#include <windows.h>
#include <filesystem>
#include <atomic>
#include <chrono>
#include <stdexcept>

namespace wuwa_manual {
inline void directory(const std::filesystem::path& path){
    auto attributes=GetFileAttributesW(path.c_str());
    if(attributes==INVALID_FILE_ATTRIBUTES){
        const auto error=GetLastError();
        if(error!=ERROR_FILE_NOT_FOUND&&error!=ERROR_PATH_NOT_FOUND)throw std::runtime_error("Mod log directory inaccessible");
        std::filesystem::create_directory(path);
        attributes=GetFileAttributesW(path.c_str());
    }
    if(attributes==INVALID_FILE_ATTRIBUTES||!(attributes&FILE_ATTRIBUTE_DIRECTORY)||(attributes&FILE_ATTRIBUTE_REPARSE_POINT))
        throw std::runtime_error("Mod log directory must be an ordinary directory");
}
inline std::filesystem::path new_run(const std::filesystem::path& module_directory){
    const auto root=module_directory/L"WuWaCameraData";directory(root);
    const auto captures=root/L"manual-captures";directory(captures);
    static std::atomic<uint64_t> serial{};
    const auto stamp=std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
    for(unsigned attempt=0;attempt<32;++attempt){
        const auto name=L"run-"+std::to_wstring(stamp)+L"-p"+std::to_wstring(GetCurrentProcessId())+L"-n"+std::to_wstring(serial.fetch_add(1));
        const auto output=captures/name;
        if(std::filesystem::create_directory(output))return output;
    }
    throw std::runtime_error("Could not allocate a fresh Mod run directory");
}
}
