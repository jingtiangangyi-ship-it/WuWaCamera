#pragma once
#include "WuWaCameraExtensionAbi.h"
#include "FirstPersonSettings.hpp"
#include "RenderIdentityWitness.hpp"
#include <Windows.h>
#include <algorithm>
#include <atomic>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

namespace wuwa_ext_host {

struct RegisteredTab {
    std::string id;
    WuWaCameraExtensionTabV1 desc{};
};

class Registry {
    mutable std::mutex mutex_;
    std::vector<RegisteredTab> tabs_;

public:
    bool register_tab(const WuWaCameraExtensionTabV1* tab) noexcept {
        if(!tab||tab->size<sizeof(WuWaCameraExtensionTabV1)||tab->abi_version!=WUWACAMERA_EXT_ABI_VERSION||
           !tab->id||!tab->id[0]||!tab->get_tab_title||!tab->render_tab){
            return false;
        }
        try{
            std::scoped_lock lock(mutex_);
            for(auto& existing:tabs_){
                if(existing.id==tab->id){
                    existing.desc=*tab;
                    existing.desc.id=existing.id.c_str();
                    return true;
                }
            }
            if(tabs_.size()>=3)return false;
            RegisteredTab entry;
            entry.id=tab->id;
            entry.desc=*tab;
            entry.desc.id=entry.id.c_str();
            tabs_.push_back(std::move(entry));
            tabs_.back().desc.id=tabs_.back().id.c_str();
            return true;
        }catch(...){return false;}
    }

    void unregister_tab(const char* id) noexcept {
        if(!id||!id[0])return;
        try{
            std::scoped_lock lock(mutex_);
            tabs_.erase(std::remove_if(tabs_.begin(),tabs_.end(),[&](const RegisteredTab& t){return t.id==id;}),tabs_.end());
        }catch(...){}
    }

    std::vector<RegisteredTab> snapshot_tabs() const noexcept {
        try{
            std::scoped_lock lock(mutex_);
            return tabs_;
        }catch(...){return {};}
    }

    bool find_tab(const std::string& id, RegisteredTab& out) const noexcept {
        try{
            std::scoped_lock lock(mutex_);
            for(const auto& t:tabs_){
                if(t.id==id){out=t;return true;}
            }
            return false;
        }catch(...){return false;}
    }

    void clear() noexcept {
        try{
            std::scoped_lock lock(mutex_);
            tabs_.clear();
        }catch(...){}
    }
};

inline Registry registry;
inline std::atomic<bool> settings_open{false};
inline std::atomic<bool> close_panel_requested{false};

inline int __cdecl c_register_tab(const WuWaCameraExtensionTabV1* tab) {
    return registry.register_tab(tab) ? 1 : 0;
}

inline void __cdecl c_unregister_tab(const char* id) {
    registry.unregister_tab(id);
}

inline int __cdecl c_request_idle_cinema(int32_t close_settings_panel) {
    wuwa_settings::idle_cinema_force_start.store(true,std::memory_order_relaxed);
    if(close_settings_panel)close_panel_requested.store(true,std::memory_order_relaxed);
    return 1;
}

inline int __cdecl c_get_camera_snapshot(WuWaCameraSnapshotV1* out_snapshot) {
    constexpr size_t base_v1_size=offsetof(WuWaCameraSnapshotV1,idle_cinema_shot_index);
    if(!out_snapshot||out_snapshot->size<base_v1_size)return 0;
    const uint32_t caller_size=out_snapshot->size;
    std::memset(out_snapshot,0,(std::min)(static_cast<size_t>(caller_size),sizeof(WuWaCameraSnapshotV1)));
    out_snapshot->size=caller_size;

    const auto settings=wuwa_settings::store.get();
    out_snapshot->language=static_cast<uint32_t>(std::clamp(settings.language,0,5));
    out_snapshot->settings_open=settings_open.load(std::memory_order_relaxed)?1u:0u;
    out_snapshot->idle_cinema_active=(wuwa_settings::idle_cinema_letterbox.load(std::memory_order_relaxed)>0.01f||
                                      wuwa_settings::idle_cinema_dof_active.load(std::memory_order_relaxed)||
                                      wuwa_settings::idle_cinema_shot_index.load(std::memory_order_relaxed)>=0)?1u:0u;

    const auto frame=wuwa_render_witness::bus.read();
    const uint64_t now=GetTickCount64();
    const bool fresh=frame.tick>0&&frame.tick<=now&&(now-frame.tick)<=150;
    out_snapshot->tick_ms=frame.tick;
    out_snapshot->pawn=frame.pawn;
    out_snapshot->mode=static_cast<uint32_t>(frame.mode);
    if(fresh&&frame.pawn){
        out_snapshot->valid=1u;
        for(int i=0;i<3;++i){
            out_snapshot->camera_pos[i]=frame.eye[i];
            out_snapshot->camera_rot[i]=frame.rotation[i];
            out_snapshot->character_root[i]=frame.root[i];
            out_snapshot->character_head[i]=frame.head[i];
        }
        out_snapshot->fov=frame.fov;
        out_snapshot->head_valid=frame.head_valid?1u:0u;
    }
    if(caller_size>=sizeof(WuWaCameraSnapshotV1)){
        out_snapshot->idle_cinema_shot_index=wuwa_settings::idle_cinema_shot_index.load(std::memory_order_relaxed);
        out_snapshot->idle_cinema_shot_seq=wuwa_settings::idle_cinema_shot_seq.load(std::memory_order_relaxed);
        out_snapshot->idle_cinema_cut_fade=wuwa_settings::idle_cinema_cut_fade.load(std::memory_order_relaxed);
    }
    return 1;
}

inline const WuWaCameraExtensionHostV1* get_host_v1() noexcept {
    static const WuWaCameraExtensionHostV1 host{
        sizeof(WuWaCameraExtensionHostV1),
        WUWACAMERA_EXT_ABI_VERSION,
        &c_register_tab,
        &c_unregister_tab,
        &c_get_camera_snapshot,
        &c_request_idle_cinema
    };
    return &host;
}

} // namespace wuwa_ext_host
