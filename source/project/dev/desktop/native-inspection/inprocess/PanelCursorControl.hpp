#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <safetyhook.hpp>
#include <array>
#include <atomic>
#include <mutex>

namespace wuwa_panel_cursor {
class Control;
inline Control* installed_control{};
class Control {
    using SetPosition=BOOL(WINAPI*)(int,int);
    using GetPosition=BOOL(WINAPI*)(LPPOINT);
    using Clip=BOOL(WINAPI*)(const RECT*);
    using Capture=HWND(WINAPI*)(HWND);
    using Release=BOOL(WINAPI*)();
    using Cursor=HCURSOR(WINAPI*)(HCURSOR);
    using Show=int(WINAPI*)(BOOL);
    using Key=SHORT(WINAPI*)(int);
    std::array<safetyhook::InlineHook,8> hooks_;
    SetPosition set_position_{};GetPosition get_position_{};Clip clip_{};
    Capture capture_{};Release release_capture_{};Cursor cursor_{};Show show_{};Key async_key_{};
    std::atomic<bool> active_{false};
    std::atomic<bool> closing_click_{false};
    std::atomic<HWND> owner_{nullptr},panel_{nullptr};
    std::atomic<uint64_t> frozen_{},restore_position_{};
    RECT clip_before_{};HWND capture_before_{};HCURSOR cursor_before_{};
    std::atomic<HCURSOR> requested_cursor_{nullptr};
    std::atomic<bool> cursor_requested_{false},show_requested_{false},requested_visible_{false};
    std::atomic<int> virtual_show_count_{};
    std::mutex intent_mutex_;
    RECT requested_clip_{};HWND requested_capture_{};
    bool clip_requested_{},clip_enabled_{},capture_requested_{};
    bool clip_saved_{};
    std::atomic<bool> ready_{false};
    int shown_{};
    static uint64_t packed(int x,int y){return uint64_t{static_cast<uint32_t>(x)}|(uint64_t{static_cast<uint32_t>(y)}<<32);}
    static POINT point(uint64_t value){return {static_cast<LONG>(value&0xffffffff),static_cast<LONG>(value>>32)};}
    bool foreground()const{
#ifdef WUWA_SIDE_FIXTURE
        if(fixture_foreground)return true;
#endif
        return owner_.load()&&GetForegroundWindow()==owner_.load();
    }
    bool blocked()const{return active_.load()&&foreground();}
    bool owner_window(HWND window)const{return window&&(window==owner_.load()||IsChild(owner_.load(),window));}
    static bool copy_rect(const RECT* source,RECT& destination)noexcept{
        __try{destination=*source;return true;}__except(EXCEPTION_EXECUTE_HANDLER){return false;}
    }
    static BOOL WINAPI set_position(int x,int y){
        auto& self=*installed_control;
        if(self.blocked()){self.restore_position_.store(packed(x,y));++self.recenters_blocked;return TRUE;}
        return self.set_position_(x,y);
    }
    static BOOL WINAPI get_position(LPPOINT out){
        auto& self=*installed_control;
        if(self.blocked()&&out){*out=point(self.frozen_.load());return TRUE;}
        return self.get_position_(out);
    }
    static BOOL WINAPI clip(const RECT* rect){
        auto& self=*installed_control;
        if(self.blocked()){
            RECT request{};if(rect&&!copy_rect(rect,request))return FALSE;
            if(rect&&(request.left>request.right||request.top>request.bottom))return FALSE;
            {std::scoped_lock lock(self.intent_mutex_);self.requested_clip_=request;
                self.clip_requested_=true;self.clip_enabled_=rect!=nullptr;}
            ++self.clips_blocked;return TRUE;
        }
        return self.clip_(rect);
    }
    static HWND WINAPI capture(HWND window){
        auto& self=*installed_control;
        if(self.blocked()&&window!=self.panel_.load()&&(!window||self.owner_window(window))){
            {std::scoped_lock lock(self.intent_mutex_);self.requested_capture_=window;self.capture_requested_=true;}
            ++self.captures_blocked;return GetCapture();
        }
        return self.capture_(window);
    }
    static BOOL WINAPI release_capture(){
        auto& self=*installed_control;
        if(self.blocked()&&GetCapture()!=self.panel_.load()){
            {std::scoped_lock lock(self.intent_mutex_);self.requested_capture_=nullptr;self.capture_requested_=true;}
            ++self.captures_blocked;return TRUE;
        }
        return self.release_capture_();
    }
    static HCURSOR WINAPI cursor(HCURSOR value){
        auto& self=*installed_control;
        if(self.blocked()){
            self.requested_cursor_.store(value);self.cursor_requested_.store(true);
            return self.cursor_(LoadCursorW(nullptr,MAKEINTRESOURCEW(32512)));
        }
        return self.cursor_(value);
    }
    static int WINAPI show(BOOL value){
        auto& self=*installed_control;
        if(self.blocked()){
            self.requested_visible_.store(value!=FALSE);self.show_requested_.store(true);++self.hides_blocked;
            const int delta=value?1:-1;
            return self.virtual_show_count_.fetch_add(delta)+delta;
        }
        return self.show_(value);
    }
    static SHORT WINAPI async_key(int key){
        auto& self=*installed_control;
        if(self.blocked()&&(key==VK_LBUTTON||key==VK_RBUTTON||key==VK_MBUTTON||key==VK_XBUTTON1||key==VK_XBUTTON2))return 0;
        return self.async_key_(key);
    }
    bool install(){
        if(ready_)return true;
        const auto user=GetModuleHandleW(L"user32.dll");
        const std::array<const char*,8> names{"SetCursorPos","GetCursorPos","ClipCursor","SetCapture","SetCursor","ShowCursor","GetAsyncKeyState","ReleaseCapture"};
        const std::array<void*,8> callbacks{reinterpret_cast<void*>(&set_position),reinterpret_cast<void*>(&get_position),
            reinterpret_cast<void*>(&clip),reinterpret_cast<void*>(&capture),reinterpret_cast<void*>(&cursor),
            reinterpret_cast<void*>(&show),reinterpret_cast<void*>(&async_key),reinterpret_cast<void*>(&release_capture)};
        installed_control=this;
        for(size_t i=0;i<hooks_.size();++i){
            hooks_[i]=safetyhook::create_inline(reinterpret_cast<void*>(GetProcAddress(user,names[i])),callbacks[i],safetyhook::InlineHook::StartDisabled);
            if(!hooks_[i])return false;
        }
        set_position_=hooks_[0].original<SetPosition>();get_position_=hooks_[1].original<GetPosition>();clip_=hooks_[2].original<Clip>();
        capture_=hooks_[3].original<Capture>();cursor_=hooks_[4].original<Cursor>();show_=hooks_[5].original<Show>();async_key_=hooks_[6].original<Key>();
        release_capture_=hooks_[7].original<Release>();
        for(auto& hook:hooks_)if(!hook.enable()){for(auto& prior:hooks_)if(prior.enabled())(void)prior.disable();return false;}
        ready_=true;return true;
    }
public:
#ifdef WUWA_SIDE_FIXTURE
    bool fixture_foreground{};
#endif
    std::atomic<uint64_t> recenters_blocked{},clips_blocked{},captures_blocked{},hides_blocked{},sessions{},visibility_restores{},capture_restores{},clip_restores{};
    bool acquire(HWND owner,HWND panel){
        if(!install())return false;
        release();owner_.store(owner);panel_.store(panel);
        POINT location{};if(!get_position_(&location))return false;
        frozen_.store(packed(location.x,location.y));restore_position_.store(frozen_.load());
        clip_saved_=GetClipCursor(&clip_before_)!=FALSE;capture_before_=GetCapture();
        CURSORINFO info{sizeof(CURSORINFO)};cursor_before_=GetCursorInfo(&info)?info.hCursor:nullptr;
        cursor_requested_=false;show_requested_=false;
        {std::scoped_lock lock(intent_mutex_);clip_requested_=capture_requested_=false;}
        release_capture_();clip_(nullptr);
        int show_count{};
        for(int i=0;i<16;++i){++shown_;show_count=show_(TRUE);if(show_count>=0)break;}
        virtual_show_count_.store(show_count-shown_);
        cursor_(LoadCursorW(nullptr,MAKEINTRESOURCEW(32512)));
        active_.store(true);++sessions;return true;
    }
    void release(){
        if(active_.load())closing_click_=foreground()&&mouse_down();
        if(!active_.exchange(false))return;
        if(GetCapture()==panel_.load())release_capture_();
        int show_count{};
        while(shown_>0){show_count=show_(FALSE);--shown_;}
        RECT clip_request{};HWND capture_request{};bool new_clip{},new_capture{},clip_enabled{};
        {std::scoped_lock lock(intent_mutex_);clip_request=requested_clip_;capture_request=requested_capture_;
            new_clip=clip_requested_;new_capture=capture_requested_;clip_enabled=clip_enabled_;
            clip_requested_=capture_requested_=false;}
        if(foreground()){
            const auto location=point(restore_position_.load());set_position_(location.x,location.y);
            if(new_clip){clip_(clip_enabled?&clip_request:nullptr);++clip_restores;}
            else if(clip_saved_)clip_(&clip_before_);
            const auto live_capture=GetCapture();
            if(!live_capture||owner_window(live_capture)){
                if(new_capture){
                    if(!capture_request)release_capture_();
                    else if(IsWindow(capture_request)&&owner_window(capture_request))capture_(capture_request);
                    ++capture_restores;
                }else if(capture_before_&&IsWindow(capture_before_))capture_(capture_before_);
            }
            cursor_(cursor_requested_.load()?requested_cursor_.load():cursor_before_);
            if(show_requested_.load()){
                const bool visible=requested_visible_.load();
                for(int i=0;i<16&&((show_count>=0)!=visible);++i)show_count=show_(visible?TRUE:FALSE);
                ++visibility_restores;
            }
        }
        clip_saved_=false;capture_before_=nullptr;cursor_requested_=false;show_requested_=false;
        owner_.store(nullptr);panel_.store(nullptr);
    }
    bool active()const{return active_.load();}
    bool primary_down()const{return async_key_&&(async_key_(VK_LBUTTON)&0x8000)!=0;}
    bool mouse_down()const{return primary_down()||(async_key_&&(async_key_(VK_RBUTTON)&0x8000)!=0);}
    bool consumes_actions(){
        if(blocked())return true;
        if(!closing_click_)return false;
        if(mouse_down())return true;
        closing_click_=false;
        return false;
    }
    std::atomic<uintptr_t> look_owner{};
    uintptr_t preview_owner()const{return blocked()?look_owner.load():0;}
    bool ready()const{return ready_.load();}
    BOOL actual_position(POINT& value)const{return get_position_?get_position_(&value):GetCursorPos(&value);}
    void stop(){release();for(auto& hook:hooks_)if(hook.enabled())(void)hook.disable();ready_=false;}
};
inline Control control;
}
