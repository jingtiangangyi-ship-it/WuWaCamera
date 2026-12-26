// WuWaCamera — ReShade add-on (.addon64) entry point.
//
// This file replaces the D3D12 proxy shell of Proxy.cpp. Everything that does
// the real work (ShoulderProbe / ShoulderPipeline / settings / panel) is reused
// unchanged from the inprocess tree.
//
// Loading: ReShade enumerates <game dir>\*.addon64 and calls the exported
// AddonInit(HMODULE). We resolve ReShadeRegisterAddon from the hosting ReShade
// module at run time, so no import library and no reshade.hpp is required.
// The camera pipeline then runs on its own worker thread, because AddonInit is
// called from the render thread long before the game window exists.

#define WUWA_RESHADE_ADDON 1
#define WUWA_CAPTURE_TESTS 1

#include "../project/dev/desktop/native-inspection/NativeCodeCapture.cpp"

#include "ManualInstall.hpp"
#include "GameWindowWait.hpp"
#include "ViewpointObserver.hpp"
#include "ShoulderProbe.hpp"
#include "FirstPersonSettings.hpp"
#include "FirstPersonTransparency.hpp"
#include "EmbeddedDxc.hpp"
#include "PortableClientRuntime.hpp"
#include "RuntimeDiagnosticIdentity.hpp"
#include "RuntimeLog.hpp"
#include "DeveloperSettings.hpp"
#include <reshade.hpp>

#include <atomic>
#include <chrono>
#include <limits>
#include <mutex>
#include <string>
#ifndef WUWA_RELEASE_REGION
#define WUWA_RELEASE_REGION 0
#endif

namespace {

HMODULE self_module{};
std::atomic<bool> scheduled{};
std::atomic<bool> initial_session_logged{};
std::atomic<bool> transparency_ready{};
std::mutex host_lifecycle_mutex;
bool host_attached{};
#ifdef WUWA_ADDON_LIFECYCLE_FIXTURE
std::atomic<bool> fixture_client_check_complete{};
#endif

// The add-on keeps its own arm/settings pair so it can never be confused with
// the manual d3d12.dll install, which lives in the very same directory.
constexpr wchar_t arm_name[] = L"WuWaCameraReShade.ini";
constexpr wchar_t settings_name[] = L"WuWaCamera.settings.ini";
constexpr wchar_t legacy_arm_name[] = L"WuWaCamera.ini";
#ifdef WUWA_BODY_MANAGED_FACING
#ifdef WUWA_ACTION_IDLE
#ifdef WUWA_DEVELOPER
constexpr char version_text[] = "1.0.3.10-modular-hotplug-fix-developer";
#else
constexpr char version_text[] = "1.3.2-4.0-universal";
#endif
#elif defined(WUWA_ACTION_POSE_TRACE)
constexpr char version_text[] = "0.8.0-action-signals.2";
#else
constexpr char version_text[] = "0.7.0-universal-38";
#endif
#elif defined(WUWA_BODY_UPSTREAM_FACING)
constexpr char version_text[] = "0.4.16-reshade.1-body-facing.1-local";
#elif defined(WUWA_BODY_UPSTREAM_EVIDENCE)
constexpr char version_text[] = "0.4.16-reshade.1-body-upstream-evidence.1-local";
#elif defined(WUWA_BODY_MOVE_ARBITRATION)
constexpr char version_text[] = "0.4.16-reshade.1-body-move.2-local";
#else
constexpr char version_text[] = "0.4.16-reshade.1-body-request.1-evidence.2";
#endif

// The integrated rendering callbacks use the pinned API20 SDK. Older hosts can
// retain the API18 camera without enabling these rendering callbacks.
constexpr uint32_t api_candidates[] = {20,18};

using RegisterAddonFn = bool (*)(void*, uint32_t);
using UnregisterAddonFn = void (*)(void*);
using LogMessageFn = void (*)(void*, uint32_t, const char*);

HMODULE reshade_module{};
RegisterAddonFn register_addon{};
LogMessageFn reshade_log{};

// ReShade 6.x calls AddonInit(HMODULE) with the add-on's own module handle.
// Older/newer hosts may call it with a different arity, so never trust the
// argument alone: derive our handle from an address inside this module.
HMODULE own_module(const void* address) {
    HMODULE module{};
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            reinterpret_cast<LPCWSTR>(address), &module))
        throw capture::win_error("Own module handle");
    return module;
}

capture::fs::path module_path(HMODULE module) {
    std::array<wchar_t, 32768> path{};
    const auto length = GetModuleFileNameW(module, path.data(), static_cast<DWORD>(path.size()));
    if (!length || length >= path.size()) throw capture::win_error("Module path");
    return capture::fs::path(std::wstring(path.data(), length));
}

std::wstring setting(const capture::fs::path& path, const wchar_t* key) {
    std::array<wchar_t, 32768> value{};
    const auto size = GetPrivateProfileStringW(L"Diagnostic", key, L"", value.data(),
                                               static_cast<DWORD>(value.size()), path.c_str());
    if (size >= value.size() - 1) throw std::runtime_error("Arm setting exceeds limit");
    return std::wstring(value.data(), size);
}

int64_t unix_time() {
    return std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
}

struct Arm {
    capture::fs::path output;
    int64_t expiry{};
    wuwa_keys::Config keys;
    uint64_t window_wait_ms{};
    std::string disk_exe_sha256;
};

// Find the ReShade host module by scanning the loaded module list for the one
// that exports ReShadeRegisterAddon, then probe the API version.
bool bridge_reshade(HMODULE self, uint32_t& accepted) {
    std::vector<HMODULE> modules(1024);
    DWORD needed{};
    accepted = 0;
    for (;;) {
        const auto capacity = static_cast<DWORD>(modules.size() * sizeof(HMODULE));
        if (!K32EnumProcessModules(GetCurrentProcess(), modules.data(), capacity, &needed)) return false;
        if (needed <= capacity) break;
        modules.resize(needed / sizeof(HMODULE));
    }
    modules.resize(needed / sizeof(HMODULE));
    for (const auto module : modules) {
        if (!module || module == self) continue;
        const auto entry = GetProcAddress(module, "ReShadeRegisterAddon");
        if (!entry) continue;
        const auto function = reinterpret_cast<RegisterAddonFn>(entry);
        for (const auto version : api_candidates) {
            if (!function(self, version)) continue;
            reshade_module = module;
            reshade::internal::set_reshade_module_handle(module);
            register_addon = function;
            reshade_log = reinterpret_cast<LogMessageFn>(GetProcAddress(module, "ReShadeLogMessage"));
            accepted = version;
            return true;
        }
        // This module looked like a host but refused every version; keep looking
        // rather than assuming it is the only candidate.
    }
    return false;
}

void addon_status(const char* status, const std::string& error = {}) noexcept {
    try {
        std::ostringstream file;
        file << '{';wuwa_diagnostic_identity::write(file);
        file << ",\"loader\":\"RESHADE_ADDON\",\"version\":\"" << version_text << "\",\"status\":" << capture::quoted(status)
             << ",\"error\":" << capture::quoted(error)
             << ",\"addon_file\":\"WuWaCamera.addon64\",\"arm_file\":\"WuWaCameraReShade.ini\""
             << ",\"time_unix\":" << unix_time() << "}\n";
        wuwa_log::sink.write(wuwa_log::Topic::addon,file.str());
    } catch (...) {}
}

// Keep registration as a distinct log event, including across size rotation.
void bridge_report(bool registered, uint32_t version) noexcept {
    try {
        std::ostringstream file;
        file << '{';wuwa_diagnostic_identity::write(file);
        file << ",\"loader\":\"RESHADE_ADDON\",\"version\":\"" << version_text << "\",\"registered\":" << (registered ? "true" : "false")
             << ",\"accepted_api_version\":" << version
             << ",\"host_module\":"
             << capture::quoted(reshade_module ? capture::utf8(module_path(reshade_module).filename().wstring())
                                               : std::string{})
             << ",\"time_unix\":" << unix_time() << "}\n";
        wuwa_log::sink.write(wuwa_log::Topic::bridge,file.str());
    } catch (...) {}
}

Arm reviewed_arm() {
    const auto directory = module_path(self_module).parent_path();
    // The d3d12.dll proxy hooks the same viewpoint function. Two inline hooks on
    // one address conflict, and the proxy's own bytes break our fingerprint, so
    // refuse loudly instead of racing it.
    const auto legacy = directory / legacy_arm_name;
    if (capture::fs::is_regular_file(legacy) &&
        setting(legacy, L"PackageId") == L"wuwa-desktop-camera-manual-20261015-v1")
        throw std::runtime_error(
            "MANUAL_PROXY_STILL_PRESENT: remove d3d12.dll and WuWaCamera.ini before using the ReShade add-on");
    wuwa_keys::Config keys;
    keys.remember = true;
    keys.validate();
    wuwa_settings::store.load((directory / settings_name).wstring());
#ifdef WUWA_DEVELOPER
    wuwa_developer::store.initialize(directory);
#endif
#ifdef WUWA_ACTION_POSE_TRACE
    const auto diagnostic_manifest=directory/arm_name;
#ifdef WUWA_DEVELOPER
    constexpr int default_action_trace=1;
#else
    constexpr int default_action_trace=0;
#endif
    wuwa_action_trace::trace.enable(GetPrivateProfileIntW(L"Diagnostic",L"ActionPoseTrace",default_action_trace,diagnostic_manifest.c_str())==1,true,
        GetPrivateProfileIntW(L"Diagnostic",L"HairPoseTrace",0,diagnostic_manifest.c_str())==1);
#endif
#ifdef WUWA_ACTION_IDLE
    wuwa_action_idle::enabled=GetPrivateProfileIntW(L"Diagnostic",L"ActionIdleCamera",0,(directory/arm_name).c_str())==1;
#endif
    if(!capture::fs::exists(directory/settings_name)&&!wuwa_settings::store.save())throw std::runtime_error("Initial settings save failed");
    return {wuwa_log::sink.detailed()?wuwa_manual::new_run(directory):directory/L"WuWaCameraData", (std::numeric_limits<int64_t>::max)(), keys, 0};
}

void state(const Arm& arm, const char* status, const std::string& error = {}) {
    std::ostringstream file;
    auto* ctx = wuwa_probe::context.load();
    const auto observed_ts=wuwa_portable_runtime::observed_timestamp.load(std::memory_order_relaxed);
    const auto observed_sz=wuwa_portable_runtime::observed_image_size.load(std::memory_order_relaxed);
    std::ostringstream ts_text,sz_text;
    if(observed_ts)ts_text<<"0x"<<std::hex<<observed_ts;
    if(observed_sz)sz_text<<"0x"<<std::hex<<observed_sz;
    file << '{';wuwa_diagnostic_identity::write(file);
    file << ",\"mode\":\"NATIVE_SHOULDER_WRITE_PROBE\",\"status\":" << capture::quoted(status)
         << ",\"error\":" << capture::quoted(error)
         << ",\"version\":\"" << version_text << "\",\"client_profile\":" << capture::quoted(wuwa_client::name())
         << ",\"contract_matched\":" << (wuwa_client::portable_contract_matched.load() ? "true" : "false")
         << ",\"disk_exe_sha256\":" << capture::quoted(arm.disk_exe_sha256)
         << ",\"client_pe_timestamp\":" << capture::quoted(ts_text.str())
         << ",\"client_image_size\":" << capture::quoted(sz_text.str())
         << ",\"window_wait_ms\":" << arm.window_wait_ms
         << ",\"loading_method\":\"RESHADE_ADDON\",\"nonofficial_module_loaded\":true"
         << ",\"camera_values_written\":" << (ctx && ctx->pipeline.write_count() ? "true" : "false")
         << ",\"first_person_enabled\":true,\"first_person_candidate_experiment\":true"
         << ",\"client_compatibility\":\"NOT_TESTED\"}\n";
    const auto text=file.str();
    if(wuwa_log::sink.detailed()){
        std::ofstream full(arm.output/"attempt.json",std::ios::binary|std::ios::trunc);full<<text;full.close();
        if(!full)throw std::runtime_error("Attempt full report write failed");
    }
    (void)wuwa_log::sink.write(wuwa_log::Topic::attempt,text);
}

bool target_process() {
    // Z_CYCLE makes capture::target_file() report the host executable, so this
    // stays portable; it only ever needs to match the shipping client name.
    wchar_t fixture[8]{};
    if (GetEnvironmentVariableW(L"WUWA_ADDON_FIXTURE", fixture, 8) && fixture[0] == L'1') return true;
    return _wcsicmp(capture::fs::path(capture::target_file()).filename().c_str(),
                    L"Client-Win64-Shipping.exe") == 0;
}

DWORD WINAPI worker([[maybe_unused]] void* host) {
#ifdef WUWA_ADDON_LIFECYCLE_FIXTURE
    // This separate test target replaces only the game admission boundary.
    const auto await_verified=reinterpret_cast<bool(*)()>(GetProcAddress(static_cast<HMODULE>(host),"FixtureAwaitVerifiedClient"));
    if(await_verified)wuwa_transparency::set_client_verified(await_verified());
    fixture_client_check_complete=true;
    return 0;
#else
    Arm arm;
    bool writable{};
    try {
        if (!target_process()) {
            addon_status("NOT_THE_GAME_PROCESS", "WuWaCamera.addon64 only acts inside Client-Win64-Shipping.exe");
            return 0;
        }
        const auto retained=wuwa_log::cleanup(module_path(self_module).parent_path(),wuwa_log::sink.detailed());
        const auto directory=module_path(self_module).parent_path();
        const auto disk_hash=capture::hash_file(capture::target_file());
        std::ostringstream storage;storage<<'{';wuwa_diagnostic_identity::write(storage);
        storage<<",\"version\":\""<<version_text<<"\",\"detailed_exports\":"<<(wuwa_log::sink.detailed()?"true":"false")
            <<",\"log_limit_bytes\":"<<wuwa_log::log_limit<<",\"retained_logs\":2,\"removed_exports\":"<<retained.removed
            <<",\"cleanup_errors\":"<<retained.errors<<",\"protected_exports\":"<<retained.protected_entries
            <<",\"disk_exe_sha256\":"<<capture::quoted(disk_hash)
            <<",\"disk_addon_sha256\":"<<capture::quoted(capture::hash_file(module_path(self_module)))
            <<",\"disk_manifest_sha256\":"<<capture::quoted(capture::hash_file(directory/arm_name))<<'}';
        wuwa_log::sink.write(wuwa_log::Topic::session,storage.str());
        arm = reviewed_arm();
        arm.disk_exe_sha256 = disk_hash;
        capture::Handle claim(nullptr);
        if(wuwa_log::sink.detailed()){
            claim.value=CreateFileW((arm.output/L"consumed.lock").c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
            if(claim.value==INVALID_HANDLE_VALUE)return 0;
        }
        writable = true;
        wuwa_portable_runtime::admit_disk(disk_hash,WUWA_RELEASE_REGION);
        wuwa_embedded_dxc::prepare_managed(self_module,module_path(self_module).parent_path());
        if(!wuwa_portable_runtime::pending)wuwa_transparency::set_client_verified(true);
        addon_status("ARMED_WAITING_FOR_GAME");
        state(arm, "WAITING_30_SECONDS_NO_CAMERA_CHANGE");
        // Same 30 s settle as the reviewed proxy install: the camera systems must
        // be fully running before an inline hook is placed on the viewpoint path.
#ifdef WUWA_BODY_UPSTREAM_FACING
        // Admit the exact loaded code before gameplay modules are required.
        // The query returns zero until a verified live first-person target exists.
        const auto bridge_started=GetTickCount64();
        while(GetTickCount64()-bridge_started<30000){
#ifdef WUWA_BODY_MANAGED_FACING
            wuwa_body_managed::bridge.defer_until_live_world(true);
            if(!wuwa_portable_runtime::pending&&wuwa_body_managed::bridge.install(reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr))))break;
#else
            if(wuwa_body_facing::bridge.install(reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr))))break;
#endif
            Sleep(50);
        }
        const auto bridge_wait=GetTickCount64()-bridge_started;
        if(bridge_wait<30000)Sleep(static_cast<DWORD>(30000-bridge_wait));
#else
        Sleep(30000);
#endif
        const auto wait_started = GetTickCount64();
        const auto window = wuwa_window_wait::ready([]() { return wuwa_window::find(); },
            []() { return GetTickCount64(); }, [](uint32_t ms) { Sleep(ms); },
            [&](uint64_t elapsed) { arm.window_wait_ms = elapsed; state(arm, "WAITING_FOR_VISIBLE_GAME_WINDOW"); },
            300000);
        arm.window_wait_ms = GetTickCount64() - wait_started;
        if (!window)
            throw std::runtime_error("Visible owned UnrealWindow was not ready within 300 seconds; no camera hook");
        if (unix_time() > arm.expiry) throw std::runtime_error("Arm expired before capture");
        if(wuwa_portable_runtime::pending){
            state(arm,"VERIFYING_SHARED_CN_CAMERA_CONTRACTS");
            wuwa_portable_runtime::prepare();
            wuwa_transparency::set_client_verified(true);
#ifdef WUWA_BODY_MANAGED_FACING
            if(!wuwa_body_managed::bridge.install(reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr))))throw std::runtime_error("Portable managed bridge unavailable");
#endif
        }
        state(arm, "SHOULDER_PROBE_STARTED_DEFAULT_ORIGINAL");
        wuwa_probe::run(arm.output, arm.expiry, arm.keys);
        wuwa_fade::gate.clear();
        state(arm, "SHOULDER_PROBE_FINISHED_NOT_COMPATIBILITY");
        addon_status("SHOULDER_PROBE_FINISHED_NOT_COMPATIBILITY");
    } catch (const std::exception& error) {
        wuwa_fade::gate.clear();
        if (writable) {
            try { state(arm, "STOPPED_NO_RETRY", error.what()); } catch (...) {}
        }
        addon_status("STOPPED_NO_RETRY", error.what());
    } catch (...) {
        wuwa_fade::gate.clear();
        if (writable) {
            try { state(arm, "STOPPED_NO_RETRY", "Unexpected diagnostic exception"); } catch (...) {}
        }
        addon_status("STOPPED_NO_RETRY", "Unexpected add-on exception");
    }
    return 0;
#endif
}

void schedule() noexcept {
    try {
        if (scheduled.exchange(true)) return;
        // Pin only our own module so the worker cannot outlive an explicit unload.
        HMODULE pinned{};
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                                reinterpret_cast<LPCWSTR>(&scheduled), &pinned)) {
            addon_status("PIN_FAILED");
            return;
        }
        capture::Handle thread(CreateThread(nullptr, 0, worker, reshade_module, 0, nullptr));
        if (!thread.value) addon_status("THREAD_FAILED");
    } catch (...) {}
}

}  // namespace

extern "C" __declspec(dllexport) bool AddonInit(HMODULE addon_module) {
    std::scoped_lock lock(host_lifecycle_mutex);
    if(host_attached)return true;
    if (!addon_module) addon_module = own_module(reinterpret_cast<const void*>(&AddonInit));
    self_module = addon_module;
    const auto directory=module_path(addon_module).parent_path();
    const auto ini=directory/arm_name;
#ifdef WUWA_DEVELOPER
    constexpr int default_detailed=1;
#else
    constexpr int default_detailed=0;
#endif
    const bool detailed=GetPrivateProfileIntW(L"Diagnostic",L"DetailedDiagnostics",default_detailed,ini.c_str())==1||
        GetPrivateProfileIntW(L"Diagnostic",L"ActionPoseTrace",default_detailed,ini.c_str())==1;
    if(!wuwa_log::sink.initialize(directory,detailed))return false;
    if(!initial_session_logged.exchange(true)){
        std::ostringstream session;session<<'{';wuwa_diagnostic_identity::write(session);
        session<<",\"version\":\""<<version_text<<"\",\"detailed_exports\":"<<(detailed?"true":"false")<<'}';
        wuwa_log::sink.write(wuwa_log::Topic::session,session.str());
    }
    uint32_t accepted{};
    const bool registered = bridge_reshade(addon_module, accepted);
    host_attached=registered;
    if(registered&&accepted==20&&target_process()){
        transparency_ready=wuwa_transparency::initialize(addon_module,directory);
    }
    bridge_report(registered, accepted);
    addon_status(registered ? "ADDON_REGISTERED" : "ADDON_LOADED_WITHOUT_REGISTRATION",
                 registered ? std::string{} : std::string{"ReShadeRegisterAddon not found or rejected"});
    if (registered && reshade_log)
        reshade_log(addon_module, 3, "WuWaCamera: first-person camera add-on registered");
    if(registered&&reshade_log)
        reshade_log(addon_module,3,transparency_ready?"WuWaCamera: integrated first-person-only transparency removal ready":
            "WuWaCamera: integrated transparency removal inactive; camera retained");
    wuwa_fp_sensory::mailbox.attached=true;
    schedule();
    return true;
}

extern "C" __declspec(dllexport) int WuWaCamera_InteractionViewV3(uint64_t session,uint64_t pawn,int side,int options,const float* pose) {
    const auto now=GetTickCount64();
    auto& view=wuwa_interaction_view::director;
    if(!pose||!session||!pawn)return view.submit(0,0,0,0,nullptr,now);
    const auto frame=wuwa_render_witness::bus.read();
    if(!(options&4)||frame.pawn!=pawn||!frame.mesh||now<frame.tick||now-frame.tick>120)
        return view.submit(0,0,0,0,nullptr,now);
    // Relative offsets use the same world axes. Only the origin differs between game and render space.
    float render[5]{};
    for(int i=0;i<3;++i)render[i]=frame.mesh_transform[4+i]+pose[i];
    render[3]=pose[3];render[4]=pose[4];
    return view.submit(session,pawn,side,options,render,now);
}

extern "C" __declspec(dllexport) int WuWaCamera_InteractionViewV4(uint64_t session,uint64_t pawn,int side,int options,const float* pose7) {
    const auto now=GetTickCount64();
    auto& view=wuwa_interaction_view::director;
    if(!pose7||!session||!pawn)return view.submit_v4(0,0,0,0,nullptr,now);
    const auto frame=wuwa_render_witness::bus.read();
    if(!(options&4)||frame.pawn!=pawn||!frame.mesh||now<frame.tick||now-frame.tick>120)
        return view.submit_v4(0,0,0,0,nullptr,now);
    // pose7: [dx, dy, dz, pitch, yaw, roll, hfov (0 = keep game FOV)].
    float render[7]{};
    for(int i=0;i<3;++i)render[i]=frame.mesh_transform[4+i]+pose7[i];
    for(int i=3;i<7;++i)render[i]=pose7[i];
    return view.submit_v4(session,pawn,side,options,render,now);
}

extern "C" __declspec(dllexport) int WuWaCamera_SetExternalCinemaHideHud(int active) {
    wuwa_settings::external_cinema_hide_hud.store(active != 0, std::memory_order_relaxed);
    return wuwa_settings::diagnostics.get().hud_ok ? 1 : 0;
}

extern "C" __declspec(dllexport) void AddonUninit(HMODULE) {
    std::scoped_lock lock(host_lifecycle_mutex);
    if(!host_attached)return;
    wuwa_settings::external_cinema_hide_hud.store(false, std::memory_order_relaxed);
    wuwa_fp_sensory::mailbox.attached=false;
    wuwa_fp_sensory::mailbox.clear();
    wuwa_transparency::shutdown();transparency_ready=false;
    // The module and its single camera worker are pinned for the owned game
    // window's lifetime. ReShade reloads only detach rendering callbacks;
    // the worker and the process-wide extension host keep their registrations.
    if (register_addon && reshade_module) {
        if (const auto entry = GetProcAddress(reshade_module, "ReShadeUnregisterAddon"))
            reinterpret_cast<UnregisterAddonFn>(entry)(self_module);
    }
    host_attached=false;
    reshade_module=nullptr;
    register_addon=nullptr;
    reshade_log=nullptr;
    reshade::internal::set_reshade_module_handle(nullptr);
    addon_status("ADDON_UNLOADED");
}

#ifdef WUWA_ADDON_LIFECYCLE_FIXTURE
extern "C" __declspec(dllexport) void FixturePublishFirstPerson(){
    wuwa_fade::Frame frame(wuwa_fade::gate,true);
    frame.accept(3,GetTickCount64(),1);
}
extern "C" __declspec(dllexport) bool FixtureClientCheckComplete(){return fixture_client_check_complete.load();}
#endif
