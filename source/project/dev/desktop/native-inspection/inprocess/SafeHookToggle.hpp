#pragma once
#include <safetyhook.hpp>
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <vector>
#include "NativeAnchorReader.hpp"

namespace wuwa_safe_hook {

// Wraps a SafetyHook inline hook so runtime hot-disable only restores original
// bytes when the target prologue still matches the bytes we installed. If
// another plugin (e.g. WuWa Enhancer) chained a hook on top of ours later,
// safe_disable() refuses to overwrite the foreign trampoline and signals the
// caller to stay in transparent pass-through mode instead of crashing.
class ManagedInlineHook {
    safetyhook::InlineHook hook_;
    std::vector<uint8_t> patched_bytes_;
    bool passthrough_only_{};

    static bool read_bytes(uintptr_t address,std::vector<uint8_t>& out,size_t count){
        if(!address||!count)return false;
        out.resize(count);
        return wuwa_anchor::copy_range(address,out.data(),count);
    }
public:
    ManagedInlineHook()=default;
    ManagedInlineHook(const ManagedInlineHook&)=delete;
    ManagedInlineHook& operator=(const ManagedInlineHook&)=delete;
    ManagedInlineHook(ManagedInlineHook&&)=default;
    ManagedInlineHook& operator=(ManagedInlineHook&&)=default;

    explicit operator bool()const{return static_cast<bool>(hook_);}
    bool enabled()const{return hook_.enabled();}
    bool passthrough_only()const{return passthrough_only_;}
    uintptr_t target_address()const{return hook_.target_address();}
    uintptr_t destination_address()const{return hook_.destination_address();}
    const auto& original_bytes()const{return hook_.original_bytes();}
    template<class T> T original()const{return hook_.original<T>();}

    bool create_disabled(void* target,void* destination){
        reset();
        hook_=safetyhook::create_inline(target,destination,safetyhook::InlineHook::StartDisabled);
        return static_cast<bool>(hook_);
    }

    bool safe_enable(){
        if(!hook_)return false;
        if(hook_.enabled()){passthrough_only_=false;return true;}
        const auto& orig=hook_.original_bytes();
        std::vector<uint8_t> current;
        if(!orig.empty()&&read_bytes(hook_.target_address(),current,orig.size())){
            if(current!=orig)return false;
        }
        if(!hook_.enable())return false;
        passthrough_only_=false;
        if(!orig.empty())(void)read_bytes(hook_.target_address(),patched_bytes_,orig.size());
        return true;
    }

    // Returns true if the hook is now physically disabled (original bytes restored
    // or already disabled). Returns false and sets passthrough_only() if another
    // hook overwrote the target entry after us so callers can keep pass-through.
    bool safe_disable(bool* kept_passthrough=nullptr){
        if(kept_passthrough)*kept_passthrough=false;
        if(!hook_||!hook_.enabled()){passthrough_only_=false;return true;}
        if(!patched_bytes_.empty()){
            std::vector<uint8_t> current;
            if(!read_bytes(hook_.target_address(),current,patched_bytes_.size())||current!=patched_bytes_){
                passthrough_only_=true;
                if(kept_passthrough)*kept_passthrough=true;
                return false;
            }
        }
        const bool ok=static_cast<bool>(hook_.disable());
        if(ok){passthrough_only_=false;return true;}
        passthrough_only_=true;
        if(kept_passthrough)*kept_passthrough=true;
        return false;
    }

    void reset(){
        bool kept{};
        if(hook_&&hook_.enabled()&&!safe_disable(&kept)&&kept){
            // Never destroy/unhook a trampoline that another plugin still chains into.
            // Detach logically by leaking the small trampoline allocation safely.
            auto* leaked=new safetyhook::InlineHook(std::move(hook_));
            (void)leaked;
        }else{
            hook_.reset();
        }
        patched_bytes_.clear();
        passthrough_only_=false;
    }
};

} // namespace wuwa_safe_hook
