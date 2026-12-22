#pragma once
#include <Windows.h>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>
namespace wuwa_embedded_dxc {
std::filesystem::path prepare(HMODULE self,const std::filesystem::path& addon_directory);
void prepare_managed(HMODULE self,const std::filesystem::path& addon_directory);
std::vector<char> compile(const std::filesystem::path& compiler,std::string_view source,
    const wchar_t* entry,const wchar_t* target);
}
