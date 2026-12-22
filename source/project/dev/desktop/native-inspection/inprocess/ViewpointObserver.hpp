#pragma once
#include "NativeViewpoint.hpp"
#include <intrin.h>
#include <mutex>
#include <iomanip>
#include <safetyhook.hpp>
#ifdef WUWA_ANCHOR_OBSERVER
#include "NativeAnchorReader.hpp"
#endif

namespace wuwa_observer {
struct Sample {
    uint64_t sequence{};
    DWORD thread{};
    uintptr_t return_rva{};
    int32_t pass{}, index{};
    wuwa_native::ViewHeader view{};
    bool readable{}, valid{};
    uint64_t tick{};
    uint32_t channel{};
#ifdef WUWA_ANCHOR_OBSERVER
    wuwa_anchor::Snapshot anchor{};
    std::array<uintptr_t,8> image_stack{};
    uint32_t image_frames{};
#endif
};
struct Context {
    safetyhook::InlineHook hook;
    wuwa_native::Viewpoint original{};
    uintptr_t base{};
    std::atomic<bool> recording{false}, read_failed{false};
    std::mutex mutex;
    std::array<Sample, 128> samples{};
    uint64_t calls{}, projection{}, scene{}, other{}, saved{};
    std::array<uint64_t,4> channel_calls{}, channel_saved{};
#ifdef WUWA_ANCHOR_OBSERVER
    std::atomic<bool> anchor_read_failed{false};
#endif
};
inline Context* context{};

inline bool copy_header(const void* source, wuwa_native::ViewHeader& output) noexcept {
    __try { if (!source) return false; std::memcpy(&output, source, sizeof(output)); return true; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

inline void record(Context* ctx,[[maybe_unused]] void* player,void* output,int32_t pass,int32_t index,uintptr_t return_rva) {
    if (!ctx->recording.load(std::memory_order_relaxed) || ctx->read_failed.load(std::memory_order_relaxed)
#ifdef WUWA_ANCHOR_OBSERVER
        || ctx->anchor_read_failed.load(std::memory_order_relaxed)
#endif
    ) return;
    const DWORD error = GetLastError();
    {
        std::scoped_lock lock(ctx->mutex);
        if (ctx->recording.load(std::memory_order_relaxed) && !ctx->read_failed.load(std::memory_order_relaxed)
#ifdef WUWA_ANCHOR_OBSERVER
            && !ctx->anchor_read_failed.load(std::memory_order_relaxed)
#endif
        ) {
            const auto sequence = ++ctx->calls;
            const auto role = wuwa_native::caller(return_rva);
            if (role == wuwa_native::Caller::projection) ++ctx->projection;
            else if (role == wuwa_native::Caller::scene) ++ctx->scene;
            else ++ctx->other;
            const uint32_t channel = index==0 && pass==0 && role==wuwa_native::Caller::scene ? 0 :
                index==0 && pass==0 && role==wuwa_native::Caller::projection ? 1 :
                index==0 && pass==1 && role==wuwa_native::Caller::projection ? 2 : 3;
            const auto channel_count=++ctx->channel_calls[channel];
            if (role != wuwa_native::Caller::other && (channel_count <= 8 || channel_count % 60 == 0)) {
                Sample sample{sequence, GetCurrentThreadId(), return_rva, pass, index};
                sample.tick=GetTickCount64(); sample.channel=channel;
                sample.readable = copy_header(output, sample.view);
                sample.valid = sample.readable && wuwa_native::valid(sample.view);
                if (!sample.readable) ctx->read_failed.store(true);
#ifdef WUWA_ANCHOR_OBSERVER
                if (sample.valid && index==0 && pass==0) {
                    sample.anchor=wuwa_anchor::read(reinterpret_cast<uintptr_t>(player),true);
                    if (std::strstr(sample.anchor.status,"READ_FAILED") ||
                        std::strcmp(sample.anchor.status,"ROOT_POSITION_INVALID")==0) ctx->anchor_read_failed.store(true);
                } else sample.anchor.status="NON_MAIN_VIEW_NOT_READ";
                void* stack[12]{};
                const auto frames=CaptureStackBackTrace(0,12,stack,nullptr);
                for (USHORT frame=0; frame<frames && sample.image_frames<sample.image_stack.size(); ++frame) {
                    const auto address=reinterpret_cast<uintptr_t>(stack[frame]);
                    if (address>=ctx->base && address<ctx->base+0xadbc000)
                        sample.image_stack[sample.image_frames++]=address-ctx->base;
                }
#endif
                ctx->samples[channel*32+ctx->channel_saved[channel]++%32] = sample;
                ++ctx->saved;
            }
        }
    }
    SetLastError(error);
}

__declspec(noinline) inline void observe(void* player, void* output, int32_t pass, int32_t index) {
    const auto return_address=reinterpret_cast<uintptr_t>(_ReturnAddress());
    auto* ctx=context;
    ctx->original(player,output,pass,index);
    record(ctx,player,output,pass,index,return_address-ctx->base);
}

inline void verify_bytes(uintptr_t address, size_t size, const char* expected) {
    std::vector<unsigned char> data(size);
    SIZE_T copied{};
    if (!ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(address), data.data(), size, &copied) || copied != size)
        throw capture::win_error("Viewpoint code verification read");
    capture::Hash hash;
    hash.add(data.data(), data.size());
    if (hash.finish() != expected) throw std::runtime_error("Viewpoint code fingerprint changed; no hook");
}

inline void run(const capture::fs::path& output, int64_t expiry) {
    const auto base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    if (base != 0x140000000ULL || capture::hash_file(capture::target_file()) != capture::target_hash)
        throw std::runtime_error("Client identity changed; no hook");
    verify_bytes(base + wuwa_native::viewpoint_rva, 0x375, "685a834e744dd300b5569cc223666467a6d0fac41acb957c1f6f53f61a1c29d6");
    verify_bytes(base + 0x527fd20, 0x19, "a882c5a10a49222c035671e68b8136f74865373d8fcb7c509e101476cdd335b5");
    verify_bytes(base + 0x5278054, 0x2e, "bd3c5234a1a00ad0a98080aecbd328abcf38ded2d23a662273f7780a711dd1a6");
    uintptr_t slot{};
    SIZE_T copied{};
    if (!ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(base + wuwa_native::localplayer_vtable_rva + 0x2a0), &slot, sizeof(slot), &copied) || copied != sizeof(slot) || slot != base + wuwa_native::viewpoint_rva)
        throw std::runtime_error("LocalPlayer viewpoint slot changed; no hook");
#ifdef WUWA_ANCHOR_OBSERVER
    verify_bytes(base+0x22725b0,8,"b82846ca989b7e688861be5e04b28e6b2a37055ca9610c15e1bf80bf388b2bed");
    verify_bytes(base+0x58e21d0,0x20,"738ed06550c6037806a6b3fed5e64161b837ae11fe4e038432e01b30fbf037b8");
    verify_bytes(base+0x576bbc0,0x7a,"e4cd35faf75fd2ff07fefed5e08c7d2353747d64b049a43499457263ad9d71f8");
    verify_bytes(base+0x544c050,0x70,"312f35b4716fe282e1162287c42f33480344d9819abbbcefb03164e930261df1");
    verify_bytes(base+0x53ce1d6,0x34,"f78ff47398cee31edd99648081004693091767869d0dfa18d867292e545b34c6");
#endif
    // Keep trampoline/context alive until process exit, including callbacks already in flight.
    auto* ctx = new Context;
    ctx->base = base;
    ctx->hook = safetyhook::create_inline(reinterpret_cast<void*>(slot), &observe, safetyhook::InlineHook::StartDisabled);
    if (!ctx->hook) throw std::runtime_error("Native observer hook preparation failed; no retry");
    ctx->original = ctx->hook.original<wuwa_native::Viewpoint>();
    context = ctx;
    struct Cleanup {
        Context* ctx;
        bool attempted{};
        ~Cleanup() {
            ctx->recording.store(false);
            if (!attempted && ctx->hook.enabled()) (void)ctx->hook.disable();
        }
    } cleanup{ctx};
    if (!ctx->hook.enable()) throw std::runtime_error("Native observer hook enable failed; no retry");
    ctx->recording.store(true);
    const auto end = GetTickCount64() + 90000;
    while (GetTickCount64() < end && std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count() < expiry && !ctx->read_failed.load()
#ifdef WUWA_ANCHOR_OBSERVER
           && !ctx->anchor_read_failed.load()
#endif
    ) Sleep(100);
    ctx->recording.store(false);
    cleanup.attempted = true;
    const bool restore_api = static_cast<bool>(ctx->hook.disable());
    bool restored{};
    std::string restore_error;
    if (restore_api) try {
        verify_bytes(base + wuwa_native::viewpoint_rva, 0x375, "685a834e744dd300b5569cc223666467a6d0fac41acb957c1f6f53f61a1c29d6");
        restored = true;
    } catch (const std::exception& error) { restore_error = error.what(); }
    else restore_error = "Hook disable API failed";
    std::scoped_lock lock(ctx->mutex);
    std::ofstream file(output / "viewpoint-observation.json", std::ios::binary);
    if (!file) throw std::runtime_error("Observation output open failed");
    file << std::setprecision(9);
    const char* result_status=!restored ? "HOOK_RESTORE_FAILED" : ctx->read_failed ? "STOPPED_SAMPLE_READ_FAILED" : "OBSERVATION_FINISHED_CAMERA_UNTESTED";
#ifdef WUWA_ANCHOR_OBSERVER
    if (ctx->anchor_read_failed && restored) result_status="STOPPED_ANCHOR_READ_FAILED";
#endif
    file << "{\"status\":" << capture::quoted(result_status)
         << ",\"function_hook_installed\":true,\"hook_disable_api_succeeded\":" << (restore_api ? "true" : "false")
         << ",\"restore_error\":" << capture::quoted(restore_error) << ",\"function_bytes_restored\":" << (restored ? "true" : "false")
         << ",\"function_code_modified_temporarily\":true,\"page_protection_adjusted_temporarily\":true,\"camera_values_written\":false,"
            "\"runtime_camera_compatibility\":\"NOT_TESTED\",\"calls\":" << ctx->calls << ",\"projection_calls\":" << ctx->projection
         << ",\"scene_calls\":" << ctx->scene << ",\"other_calls\":" << ctx->other << ",\"samples\":[";
    bool separator{};
    for (uint32_t channel=0; channel<4; ++channel) {
      const auto count=(std::min<uint64_t>)(ctx->channel_saved[channel],32);
      for (uint64_t i=0; i<count; ++i) {
        if (separator) file << ',';
        separator=true;
        const auto& sample=ctx->samples[channel*32+static_cast<size_t>((ctx->channel_saved[channel]-count+i)%32)];
        file << "{\"sequence\":" << sample.sequence << ",\"thread\":" << sample.thread << ",\"caller_rva\":" << capture::quoted(capture::hex(sample.return_rva))
             << ",\"tick_ms\":" << sample.tick << ",\"channel\":" << channel
             << ",\"pass\":" << sample.pass << ",\"index\":" << sample.index << ",\"readable\":" << (sample.readable ? "true" : "false")
             << ",\"valid\":" << (sample.valid ? "true" : "false");
        if (sample.valid) {
            file << ",\"location\":[" << sample.view.pose.location[0] << ',' << sample.view.pose.location[1] << ',' << sample.view.pose.location[2]
                 << "],\"rotation\":[" << sample.view.pose.rotation[0] << ',' << sample.view.pose.rotation[1] << ',' << sample.view.pose.rotation[2]
                 << "],\"fov\":" << sample.view.fov;
        }
#ifdef WUWA_ANCHOR_OBSERVER
        const auto& anchor=sample.anchor;
        file << ",\"anchor\":{\"status\":" << capture::quoted(anchor.status)
             << ",\"controller\":" << capture::quoted(capture::hex(anchor.controller))
             << ",\"pawn\":" << capture::quoted(capture::hex(anchor.pawn))
             << ",\"root\":" << capture::quoted(capture::hex(anchor.root))
             << ",\"actor_readable\":" << (anchor.actor_readable ? "true" : "false")
             << ",\"base_eye_readable\":" << (anchor.base_eye_readable ? "true" : "false");
        if (anchor.actor_readable) file << ",\"pivot\":[" << anchor.pivot[0] << ',' << anchor.pivot[1] << ',' << anchor.pivot[2] << ']';
        if (anchor.base_eye_readable) file << ",\"base_eye_height\":" << anchor.base_eye_height
             << ",\"eye_candidate\":[" << anchor.eye_candidate[0] << ',' << anchor.eye_candidate[1] << ',' << anchor.eye_candidate[2] << ']';
        file << "},\"image_stack_rvas\":[";
        for (uint32_t frame=0; frame<sample.image_frames; ++frame) {
            if (frame) file<<',';
            file<<capture::quoted(capture::hex(sample.image_stack[frame]));
        }
        file<<']';
#endif
        file << '}';
      }
    }
    file << "],\"channel_calls\":[" << ctx->channel_calls[0] << ',' << ctx->channel_calls[1] << ',' << ctx->channel_calls[2] << ',' << ctx->channel_calls[3] << ']';
#ifdef WUWA_ANCHOR_OBSERVER
    file << ",\"anchor_observation\":true,\"anchor_read_failed\":" << (ctx->anchor_read_failed ? "true" : "false")
         << ",\"anchor_runtime_verified\":false,\"menu_filter_verified\":false,\"native_eye_function_called\":false,\"camera_solver_called\":false";
#endif
    file << "}\n";
    file.close();
    if (!file) throw std::runtime_error("Observation output write failed");
    if (!restored) throw std::runtime_error("Hook restoration failed; close game and roll back");
    if (ctx->read_failed) throw std::runtime_error("Sample read failed; observation stopped without retry");
#ifdef WUWA_ANCHOR_OBSERVER
    if (ctx->anchor_read_failed) throw std::runtime_error("Anchor read failed; observation stopped without retry");
#endif
}
}
