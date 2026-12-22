#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <psapi.h>
#include <bcrypt.h>
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace capture {
namespace fs = std::filesystem;
inline const wchar_t* target_file(){
    static const std::wstring current=[](){
        std::array<wchar_t,32768> path{};
        const auto size=GetModuleFileNameW(nullptr,path.data(),static_cast<DWORD>(path.size()));
        if(!size||size>=path.size())throw std::runtime_error("Current executable path unavailable");
        return std::wstring(path.data(),size);
    }();
    return current.c_str();
}
constexpr char target_hash[] = "61746ca0ccfb39326e56d86f08f907b48cd262a3ea00299b3758b4c909177633";
constexpr DWORD target_timestamp = 0x6aa96d56;
constexpr DWORD target_image_size = 0xadbc000;
constexpr DWORD read_rights = PROCESS_QUERY_INFORMATION | PROCESS_VM_READ;

struct Handle {
    HANDLE value;
    explicit Handle(HANDLE handle) : value(handle) {}
    ~Handle() { if (value && value != INVALID_HANDLE_VALUE) CloseHandle(value); }
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;
};

std::runtime_error win_error(const char* action) {
    return std::runtime_error(std::string(action) + ": Windows error " + std::to_string(GetLastError()));
}

std::string hex(uint64_t value) {
    std::ostringstream text;
    text << "0x" << std::hex << value;
    return text.str();
}

std::string utf8(const std::wstring& value) {
    if (value.empty()) return {};
    const int count = WideCharToMultiByte(CP_UTF8, 0, value.data(), static_cast<int>(value.size()), nullptr, 0, nullptr, nullptr);
    if (!count) throw win_error("WideCharToMultiByte");
    std::string result(static_cast<size_t>(count), '\0');
    if (!WideCharToMultiByte(CP_UTF8, 0, value.data(), static_cast<int>(value.size()), result.data(), count, nullptr, nullptr))
        throw win_error("WideCharToMultiByte");
    return result;
}

std::string quoted(const std::string& value) {
    std::ostringstream text;
    text << '"';
    for (const unsigned char character : value) {
        if (character == '\\' || character == '"') text << '\\' << character;
        else if (character < 32) text << "\\u00" << std::hex << std::setw(2) << std::setfill('0') << static_cast<unsigned>(character);
        else text << character;
    }
    text << '"';
    return text.str();
}

struct Hash {
    BCRYPT_ALG_HANDLE algorithm{};
    BCRYPT_HASH_HANDLE hash{};
    std::vector<unsigned char> object;
    Hash() {
        if (BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0) < 0)
            throw std::runtime_error("SHA256 provider failed");
        DWORD size{}, copied{};
        if (BCryptGetProperty(algorithm, BCRYPT_OBJECT_LENGTH, reinterpret_cast<PUCHAR>(&size), sizeof(size), &copied, 0) < 0) {
            BCryptCloseAlgorithmProvider(algorithm, 0);
            algorithm = nullptr;
            throw std::runtime_error("SHA256 object size failed");
        }
        object.resize(size);
        if (BCryptCreateHash(algorithm, &hash, object.data(), size, nullptr, 0, 0) < 0) {
            BCryptCloseAlgorithmProvider(algorithm, 0);
            algorithm = nullptr;
            throw std::runtime_error("SHA256 creation failed");
        }
    }
    ~Hash() {
        if (hash) BCryptDestroyHash(hash);
        if (algorithm) BCryptCloseAlgorithmProvider(algorithm, 0);
    }
    Hash(const Hash&) = delete;
    void add(const unsigned char* data, size_t size) {
        if (size > MAXDWORD || BCryptHashData(hash, const_cast<PUCHAR>(data), static_cast<ULONG>(size), 0) < 0)
            throw std::runtime_error("SHA256 update failed");
    }
    std::string finish() {
        std::array<unsigned char, 32> bytes{};
        if (BCryptFinishHash(hash, bytes.data(), static_cast<ULONG>(bytes.size()), 0) < 0)
            throw std::runtime_error("SHA256 finish failed");
        std::ostringstream text;
        for (const auto byte : bytes) text << std::hex << std::setw(2) << std::setfill('0') << static_cast<unsigned>(byte);
        return text.str();
    }
};

std::string hash_file(const fs::path& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) throw std::runtime_error("Image file open failed");
    Hash hash;
    std::array<unsigned char, 65536> buffer{};
    while (file) {
        file.read(reinterpret_cast<char*>(buffer.data()), buffer.size());
        hash.add(buffer.data(), static_cast<size_t>(file.gcount()));
    }
    if (!file.eof()) throw std::runtime_error("Image file read failed");
    return hash.finish();
}

template<class T> T field(const std::vector<unsigned char>& bytes, size_t offset) {
    if (offset > bytes.size() || sizeof(T) > bytes.size() - offset) throw std::runtime_error("Header bounds failed");
    T result{};
    std::memcpy(&result, bytes.data() + offset, sizeof(result));
    return result;
}

struct Region { std::string name; DWORD rva; DWORD size; };
struct Image { DWORD timestamp; DWORD size; uintptr_t preferred_base; std::vector<Region> regions; };

Image image_header(const std::vector<unsigned char>& bytes) {
    const auto dos = field<IMAGE_DOS_HEADER>(bytes, 0);
    if (dos.e_magic != IMAGE_DOS_SIGNATURE || dos.e_lfanew < 0) throw std::runtime_error("DOS header failed");
    const size_t pe = static_cast<size_t>(dos.e_lfanew);
    if (field<DWORD>(bytes, pe) != IMAGE_NT_SIGNATURE) throw std::runtime_error("PE signature failed");
    const auto file = field<IMAGE_FILE_HEADER>(bytes, pe + sizeof(DWORD));
    const auto optional = field<IMAGE_OPTIONAL_HEADER64>(bytes, pe + sizeof(DWORD) + sizeof(file));
    if (file.Machine != IMAGE_FILE_MACHINE_AMD64 || optional.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC ||
        file.SizeOfOptionalHeader < sizeof(optional) || file.NumberOfSections < 2 || file.NumberOfSections > 32 ||
        optional.NumberOfRvaAndSizes <= IMAGE_DIRECTORY_ENTRY_EXCEPTION)
        throw std::runtime_error("Unsupported image layout");
    if (file.TimeDateStamp != target_timestamp || optional.SizeOfImage != target_image_size)
        throw std::runtime_error("Client build changed; no capture performed");
    if (!(file.Characteristics & IMAGE_FILE_RELOCS_STRIPPED) ||
        (optional.DllCharacteristics & IMAGE_DLLCHARACTERISTICS_DYNAMIC_BASE) || optional.ImageBase != 0x140000000ULL)
        throw std::runtime_error("Main image is not the reviewed fixed-base build");
    const auto sections = pe + sizeof(DWORD) + sizeof(file) + file.SizeOfOptionalHeader;
    const auto code = field<IMAGE_SECTION_HEADER>(bytes, sections);
    const auto constants = field<IMAGE_SECTION_HEADER>(bytes, sections + sizeof(code));
    if (!(code.Characteristics & IMAGE_SCN_MEM_EXECUTE) || !(code.Characteristics & IMAGE_SCN_MEM_READ) ||
        code.VirtualAddress != 0x1000 || code.Misc.VirtualSize != 0x7396b9e ||
        !(constants.Characteristics & IMAGE_SCN_MEM_READ) ||
        (constants.Characteristics & (IMAGE_SCN_MEM_WRITE | IMAGE_SCN_MEM_EXECUTE)) ||
        constants.VirtualAddress != 0x7398000 || constants.Misc.VirtualSize != 0x1f83958)
        throw std::runtime_error("Client section profile changed; no capture performed");
    const auto exceptions = optional.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXCEPTION];
    Image result{file.TimeDateStamp, optional.SizeOfImage, static_cast<uintptr_t>(optional.ImageBase), {
        {"main-code", code.VirtualAddress, code.Misc.VirtualSize},
        {"readonly-constants", constants.VirtualAddress, constants.Misc.VirtualSize},
        {"function-boundaries", exceptions.VirtualAddress, exceptions.Size}
    }};
    uint64_t total{};
    for (const auto& region : result.regions) {
        if (!region.size || region.rva >= result.size || region.size > result.size - region.rva)
            throw std::runtime_error("Capture range exceeds image");
        total += region.size;
    }
    if (total > 192ULL * 1024 * 1024) throw std::runtime_error("Capture size exceeds limit");
    return result;
}

std::vector<unsigned char> disk_header() {
    std::ifstream file(target_file(), std::ios::binary);
    std::vector<unsigned char> bytes(4096);
    file.read(reinterpret_cast<char*>(bytes.data()), bytes.size());
    if (file.gcount() != static_cast<std::streamsize>(bytes.size())) throw std::runtime_error("Image header read failed");
    return bytes;
}

struct Span { uint64_t offset; uint64_t size; std::string status; DWORD error; };
struct ReadResult { std::vector<Span> spans; uint64_t read{}; std::string sha256; };

void span_add(std::vector<Span>& spans, uint64_t offset, uint64_t size, const std::string& status, DWORD error) {
    if (!spans.empty() && spans.back().offset + spans.back().size == offset &&
        spans.back().status == status && spans.back().error == error) spans.back().size += size;
    else spans.push_back({offset, size, status, error});
}

ReadResult read_range(HANDLE process, uintptr_t address, size_t length, uintptr_t allocation,
                      DWORD expected_type, const fs::path& output, bool stop_on_failure = false) {
    std::ofstream file(output, std::ios::binary);
    if (!file) throw std::runtime_error("Output file open failed");
    ReadResult result;
    Hash hash;
    size_t offset{};
    std::array<unsigned char, 65536> buffer{};
    SYSTEM_INFO system{};
    GetSystemInfo(&system);
    while (offset < length) {
        MEMORY_BASIC_INFORMATION memory{};
        const uintptr_t current = address + offset;
        const auto queried = VirtualQueryEx(process, reinterpret_cast<const void*>(current), &memory, sizeof(memory));
        size_t chunk = std::min(buffer.size(), length - offset);
        std::string status = "ok";
        DWORD error{};
        if (!queried) {
            error = GetLastError();
            chunk = std::min(chunk, static_cast<size_t>(system.dwPageSize - current % system.dwPageSize));
            status = "query_failed";
        } else {
            const auto region_base = reinterpret_cast<uintptr_t>(memory.BaseAddress);
            if (current < region_base || current - region_base >= memory.RegionSize)
                throw std::runtime_error("Memory query range invalid");
            chunk = std::min(chunk, memory.RegionSize - (current - region_base));
            const DWORD protection = memory.Protect & 0xff;
            if (memory.State != MEM_COMMIT || memory.Type != expected_type ||
                reinterpret_cast<uintptr_t>(memory.AllocationBase) != allocation ||
                (memory.Protect & PAGE_GUARD) ||
                (protection != PAGE_READONLY && protection != PAGE_EXECUTE_READ))
                status = "skipped_memory_attributes";
        }
        std::fill(buffer.begin(), buffer.end(), static_cast<unsigned char>(0));
        if (status == "ok") {
            SIZE_T copied{};
            if (!ReadProcessMemory(process, reinterpret_cast<const void*>(current), buffer.data(), chunk, &copied) || copied != chunk) {
                error = GetLastError();
                status = "read_failed";
                std::fill(buffer.begin(), buffer.end(), static_cast<unsigned char>(0));
            } else result.read += chunk;
        }
        if (stop_on_failure && (status == "query_failed" || status == "read_failed"))
            throw std::runtime_error("Range access stopped at " + hex(current) + ": Windows error " + std::to_string(error));
        // Missing spans are explicit in the manifest; zero fill is never evidence of code.
        file.write(reinterpret_cast<const char*>(buffer.data()), static_cast<std::streamsize>(chunk));
        if (!file) throw std::runtime_error("Output write failed");
        hash.add(buffer.data(), chunk);
        span_add(result.spans, offset, chunk, status, error);
        offset += chunk;
    }
    file.close();
    if (!file) throw std::runtime_error("Output close failed");
    result.sha256 = hash.finish();
    return result;
}

std::string span_json(const ReadResult& result) {
    std::ostringstream text;
    text << '[';
    bool first = true;
    for (const auto& span : result.spans) {
        if (!first) text << ',';
        first = false;
        text << "{\"offset\":" << span.offset << ",\"size\":" << span.size
             << ",\"status\":" << quoted(span.status) << ",\"windows_error\":" << span.error << '}';
    }
    text << ']';
    return text.str();
}

DWORD parse_pid(const wchar_t* input) {
    std::wstring text(input);
    if (text.empty() || text.size() > 10 || text.find_first_not_of(L"0123456789") != std::wstring::npos)
        throw std::runtime_error("Invalid process ID");
    const auto value = std::stoull(text);
    if (!value || value > MAXDWORD) throw std::runtime_error("Invalid process ID");
    return static_cast<DWORD>(value);
}

uintptr_t main_image_base(HANDLE process, const Image& profile) {
    const auto base = profile.preferred_base;
    MEMORY_BASIC_INFORMATION region{};
    if (!VirtualQueryEx(process, reinterpret_cast<const void*>(base), &region, sizeof(region)))
        throw win_error("Main image mapping query");
    if (region.State != MEM_COMMIT || region.Type != MEM_IMAGE ||
        reinterpret_cast<uintptr_t>(region.AllocationBase) != base || (region.Protect & PAGE_GUARD))
        throw std::runtime_error("Preferred base is not an accessible image mapping");
    std::array<wchar_t, 32768> mapped{};
    if (!K32GetMappedFileNameW(process, reinterpret_cast<void*>(base), mapped.data(), static_cast<DWORD>(mapped.size())))
        throw win_error("Main image mapped-file identity");
    std::array<wchar_t, 32768> device{};
    const auto drive=std::wstring(target_file()).substr(0,2);
    if (!QueryDosDeviceW(drive.c_str(), device.data(), static_cast<DWORD>(device.size())))
        throw win_error("Target drive identity");
    const std::wstring expected = std::wstring(device.data()) + std::wstring(target_file()).substr(2);
    if (_wcsicmp(mapped.data(), expected.c_str()) != 0)
        throw std::runtime_error("Preferred image mapping is not the fixed WuWa executable");
    return base;
}

void do_capture(DWORD pid, const fs::path& output) {
    const auto disk = disk_header();
    const auto profile = image_header(disk);
    if (hash_file(target_file()) != target_hash) throw std::runtime_error("Disk image hash changed; no process opened");
    Handle process(OpenProcess(read_rights, FALSE, pid));
    if (!process.value) throw win_error("Read-only process open");
    std::array<wchar_t, 32768> path{};
    DWORD path_size = static_cast<DWORD>(path.size());
    if (!QueryFullProcessImageNameW(process.value, 0, path.data(), &path_size)) throw win_error("Process image identity");
    if (_wcsicmp(path.data(), target_file()) != 0) throw std::runtime_error("Selected process is not the fixed WuWa executable");
    const auto base = main_image_base(process.value, profile);
    std::vector<unsigned char> header(4096);
    SIZE_T copied{};
    if (!ReadProcessMemory(process.value, reinterpret_cast<const void*>(base), header.data(), header.size(), &copied) || copied != header.size())
        throw win_error("Loaded PE header read");
    const auto live = image_header(header);
    if (live.regions.size() != profile.regions.size()) throw std::runtime_error("Loaded section profile changed");
    for (size_t i = 0; i < profile.regions.size(); ++i)
        if (live.regions[i].rva != profile.regions[i].rva || live.regions[i].size != profile.regions[i].size)
            throw std::runtime_error("Loaded section profile changed");
    if (!fs::create_directory(output)) throw std::runtime_error("Output directory already exists or is invalid");
    std::ofstream manifest(output / "capture.json", std::ios::binary);
    if (!manifest) throw std::runtime_error("Manifest open failed");
    manifest << "{\n\"schema\":1,\"status\":\"IN_PROGRESS\",\"pid\":" << pid << "}\n";
    manifest.close();
    std::vector<ReadResult> results;
    uint64_t expected{}, actual{};
    for (const auto& region : live.regions) {
        std::cout << "Reading " << region.name << " (" << region.size << " bytes)\n";
        results.push_back(read_range(process.value, base + region.rva, region.size, base, MEM_IMAGE, output / (region.name + ".bin")));
        expected += region.size;
        actual += results.back().read;
    }
    manifest.open(output / "capture.json", std::ios::binary | std::ios::trunc);
    manifest << "{\n\"schema\":1,\"status\":" << quoted(actual == expected ? "CAPTURE_COMPLETE_NOT_COMPATIBILITY" : "PARTIAL_UNREADABLE")
             << ",\n\"pid\":" << pid << ",\"image_base\":" << quoted(hex(base))
             << ",\"disk_sha256\":" << quoted(target_hash)
             << ",\"timestamp\":" << quoted(hex(live.timestamp)) << ",\"image_size\":" << quoted(hex(live.size))
             << ",\n\"process_access\":" << quoted(hex(read_rights))
             << ",\"process_memory_written\":false,\"injection_performed\":false,\"runtime_compatibility\":\"NOT_TESTED\",\n\"ranges\":[";
    for (size_t i = 0; i < live.regions.size(); ++i) {
        if (i) manifest << ',';
        const auto& region = live.regions[i];
        manifest << "{\"file\":" << quoted(region.name + ".bin") << ",\"rva\":" << quoted(hex(region.rva))
                 << ",\"size\":" << region.size << ",\"bytes_read\":" << results[i].read
                 << ",\"sha256\":" << quoted(results[i].sha256) << ",\"spans\":" << span_json(results[i]) << '}';
    }
    manifest << "]\n}\n";
    manifest.close();
    if (!manifest) throw std::runtime_error("Manifest write failed");
    std::cout << "Captured " << actual << '/' << expected << " bytes. Camera compatibility remains NOT_TESTED.\n";
}
}

#ifndef WUWA_CAPTURE_TESTS
int wmain(int argc, wchar_t** argv) try {
    if (argc == 2 && std::wstring(argv[1]) == L"--inspect-disk") {
        const auto image = capture::image_header(capture::disk_header());
        const auto hash = capture::hash_file(capture::target_file());
        std::cout << "{\"mode\":\"DISK_ONLY\",\"timestamp\":" << capture::quoted(capture::hex(image.timestamp))
                  << ",\"image_size\":" << capture::quoted(capture::hex(image.size)) << ",\"sha256\":" << capture::quoted(hash)
                  << ",\"profile_match\":" << (hash == capture::target_hash ? "true" : "false")
                  << ",\"process_opened\":false,\"injection_performed\":false}\n";
        return hash == capture::target_hash ? 0 : 3;
    }
    if (argc == 6 && std::wstring(argv[1]) == L"--capture" && std::wstring(argv[2]) == L"--pid" && std::wstring(argv[4]) == L"--output") {
        const auto pid = capture::parse_pid(argv[3]);
        const auto output = capture::fs::path(argv[5]);
        if (!output.is_absolute()) throw std::runtime_error("Output path must be absolute");
        capture::do_capture(pid, output);
        return 0;
    }
    std::cout << "NativeCodeCapture --inspect-disk\nNativeCodeCapture --capture --pid PID --output NEW_ABSOLUTE_DIRECTORY\n";
    return 2;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
#endif
