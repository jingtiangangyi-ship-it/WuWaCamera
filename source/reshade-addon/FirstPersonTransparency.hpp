#pragma once
#include <Windows.h>
#include <filesystem>
namespace wuwa_transparency {
bool initialize(HMODULE self,const std::filesystem::path& directory) noexcept;
void set_client_verified(bool verified) noexcept;
void shutdown() noexcept;
}
