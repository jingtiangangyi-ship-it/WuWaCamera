#pragma once
#include "NativeDesktopBridge.hpp"
#include "FirstPersonFadeState.hpp"
#include "ViewSwitchFade.hpp"
#include <atomic>
#ifdef WUWA_SETTINGS_PANEL
#include "FirstPersonPanel.hpp"
#include "../../../../../reshade-addon/ReShadeSettingsPanel.hpp"
#include "ShoulderZoom.hpp"
#include "IdleShowcaseDirector.hpp"
#include "AttackPreviewInput.hpp"
#ifdef WUWA_BODY_MOVE_ARBITRATION
#include "BodyMoveInput.hpp"
#endif
#endif
#ifdef WUWA_CONFIGURABLE_SHOULDER
#include "CameraHotkeys.hpp"
#endif

namespace wuwa_window {
inline constexpr UINT cleanup_message=WM_APP+0x53a;
inline constexpr LPARAM cleanup_cookie=0x57555741;
#ifdef WUWA_CONTINUOUS_SHOULDER
inline constexpr bool continuous=true;
inline constexpr uint64_t session_limit_ms=600000;
#else
inline constexpr bool continuous=false;
#endif
#ifdef WUWA_F7F8_SHOULDER_PROBE
inline constexpr WPARAM left_key=VK_F7,right_key=VK_F8;
#else
inline constexpr WPARAM left_key=VK_F3,right_key=VK_F4;
#endif
struct Event {
    uint64_t tick{}; UINT message{}; uint32_t key{}; int requested{-1},selected{};
    uint32_t mapped_key{}; bool allowed{},ctrl{},shift{},repeated{},consumed{};
    uint64_t input_resets{};
    bool alt{};
};
struct Context {
#ifdef WUWA_SETTINGS_PANEL
    wuwa_settings::Panel panel;
    std::atomic<bool> panel_failed{false};
    std::atomic<uint64_t> look_input_tick{};
    std::atomic<bool> raw_mouse_seen{false};
    int cinema_mouse_x{},cinema_mouse_y{};
    bool cinema_mouse_known{};
    std::atomic<int> free_look_mouse_x{},free_look_mouse_y{};
    wuwa_attack_preview::Input attack_input;
#ifdef WUWA_BODY_MOVE_ARBITRATION
    wuwa_body_input::Input body_input;
#endif
    void* rotation_owner{};
    void (*release_rotation)(void*){};
    void release_body(){if(release_rotation)release_rotation(rotation_owner);}
    bool panel_open()const{return wuwa_overlay_panel::state.input_active(window.load())||panel.visible();}
    void cancel_cinema(){++wuwa_settings::idle_cinema_epoch;wuwa_settings::clear_idle_cinema();}
    void clear_panel_input(){
        free_look_mouse_x=0;free_look_mouse_y=0;look_input_tick=0;
        attack_input.cancel();
#ifdef WUWA_BODY_MOVE_ARBITRATION
        body_input.cancel();
#endif
    }
    void observe_look(UINT message,LPARAM data){
        if(panel_open()||!foreground()){attack_input.cancel();return;}
        const auto now=GetTickCount64();
        const bool attack_allowed=eligible.load()&&session&&session->selected_mode()==3;
        if(message==WM_LBUTTONDOWN||message==WM_LBUTTONDBLCLK||message==WM_LBUTTONUP){
            if(attack_allowed)attack_input.button(message!=WM_LBUTTONUP,GetTickCount64());else attack_input.cancel();
        }
        if(message==WM_INPUT){
            RAWINPUT packet{};UINT size=sizeof(packet);
            const auto received=GetRawInputData(reinterpret_cast<HRAWINPUT>(data),RID_INPUT,&packet,&size,sizeof(RAWINPUTHEADER));
            if(received==static_cast<UINT>(-1)||received<offsetof(RAWINPUT,data)+sizeof(RAWMOUSE)||received>sizeof(packet)||
               packet.header.dwType!=RIM_TYPEMOUSE||packet.header.dwSize!=received)return;
            const auto& mouse=packet.data.mouse;
            constexpr USHORT activity_buttons=RI_MOUSE_LEFT_BUTTON_DOWN|RI_MOUSE_RIGHT_BUTTON_DOWN|RI_MOUSE_MIDDLE_BUTTON_DOWN|
                RI_MOUSE_BUTTON_4_DOWN|RI_MOUSE_BUTTON_5_DOWN|RI_MOUSE_WHEEL|RI_MOUSE_HWHEEL;
            if(mouse.usButtonFlags&activity_buttons)
                wuwa_settings::idle_cinema_activity=wuwa_idle_showcase::clock_us();
            if(!(mouse.usFlags&MOUSE_MOVE_ABSOLUTE)&&wuwa_idle_showcase::intentional_mouse_look(mouse.lLastX,mouse.lLastY))
                wuwa_settings::idle_cinema_look_activity=wuwa_idle_showcase::clock_us();
            if(packet.data.mouse.usButtonFlags&RI_MOUSE_LEFT_BUTTON_DOWN){
                if(attack_allowed)attack_input.button(true,GetTickCount64());else attack_input.cancel();
            }
            if(packet.data.mouse.usButtonFlags&RI_MOUSE_LEFT_BUTTON_UP){
                if(attack_allowed)attack_input.button(false,GetTickCount64());else attack_input.cancel();
            }
#ifdef WUWA_BODY_MOVE_ARBITRATION
            body_input.raw_buttons(packet.data.mouse.usButtonFlags,now);
#endif
            if(packet.data.mouse.usFlags&MOUSE_MOVE_ABSOLUTE)return;
            raw_mouse_seen=true;
            if(packet.data.mouse.lLastX||packet.data.mouse.lLastY){
                look_input_tick=now;
                if(wuwa_settings::store.get().free_look){
                    free_look_mouse_x.fetch_add(packet.data.mouse.lLastX,std::memory_order_relaxed);
                    free_look_mouse_y.fetch_add(packet.data.mouse.lLastY,std::memory_order_relaxed);
                }
            }
        }else if(message==WM_MOUSEMOVE&&!raw_mouse_seen){
            RECT client{};if(!GetClientRect(window,&client))return;
            const int x=static_cast<short>(LOWORD(data)),y=static_cast<short>(HIWORD(data));
            const bool warped=x==(client.right-client.left)/2&&y==(client.bottom-client.top)/2;
            if(cinema_mouse_known&&!warped&&wuwa_idle_showcase::intentional_mouse_look(x-cinema_mouse_x,y-cinema_mouse_y))
                wuwa_settings::idle_cinema_look_activity=wuwa_idle_showcase::clock_us();
            cinema_mouse_x=x;cinema_mouse_y=y;cinema_mouse_known=true;
            // Ignore the game's center warp when raw mouse messages are unavailable.
            if(x!=(client.right-client.left)/2||y!=(client.bottom-client.top)/2)look_input_tick=GetTickCount64();
        }
    }
    bool manual_look(uint64_t now)const{
        const auto tick=look_input_tick.load();return tick&&now>=tick&&now-tick<=120;
    }
#endif
    wuwa_native::DesktopSession* session{};
    std::atomic<HWND> window{nullptr};
    WNDPROC original{};
    std::atomic<bool> enabled{false},eligible{false},installed{false},restored{false};
    std::atomic<bool> ever_installed{false};
    std::atomic<uint64_t> lease_end{},eligible_at{};
    std::atomic<uint64_t> first_activation_at{},wait_end{},hard_end{};
    std::atomic<int> desired_mode{};
    std::atomic<uint64_t> manual_choices{};
    std::atomic<bool> remember_selection{false};
    std::atomic<uint64_t> auto_resumes{};
    std::atomic<uint64_t> last_suspended_at{};
#ifdef WUWA_CONFIGURABLE_SHOULDER
    wuwa_keys::Input configurable_keys;
#endif
    std::atomic<bool> stop_requested{false};
#ifdef WUWA_CONTINUOUS_SHOULDER
    wuwa_desktop::Keys stop_keys;
#endif
    std::mutex events_mutex;
    std::array<Event,128> events{};
    uint64_t event_count{};
    std::array<uint64_t,6> accepted_modes{};
    uint64_t accepted_stop{};
    std::atomic<DWORD> owner_thread{};
    std::atomic<const char*> restore_reason{"NOT_INSTALLED"};
#ifdef WUWA_SIDE_FIXTURE
    bool fixture_foreground{};
#endif
    bool foreground() const {
#ifdef WUWA_SIDE_FIXTURE
        if (fixture_foreground) return true;
#endif
        return window && GetForegroundWindow()==window;
    }
    void reset() { wuwa_switch_fade::state.clear();wuwa_fade::gate.clear();desired_mode.store(0); session->reset(); lease_end.store(0);
#ifdef WUWA_SETTINGS_PANEL
        cancel_cinema();
        release_body();
        attack_input.cancel();
#ifdef WUWA_BODY_MOVE_ARBITRATION
        body_input.cancel();
#endif
#endif
    }
    void suspend(bool revoke_fade=true) {
        if(revoke_fade)wuwa_fade::gate.clear();
#ifdef WUWA_SETTINGS_PANEL
        release_body();
        attack_input.cancel();
#ifdef WUWA_BODY_MOVE_ARBITRATION
        body_input.cancel();
#endif
#endif
        last_suspended_at.store(GetTickCount64());
#ifdef WUWA_FIRST_PERSON_PROBE
        const auto mode=session?session->selected_mode():0;
        if(mode==3 || (remember_selection.load()&&(mode==4||mode==5))){
            desired_mode.store(mode);return;
        }
#endif
        if (!remember_selection.load()) desired_mode.store(0);
        session->reset(); lease_end.store(0);
    }
    int cycle_base()const{
        const int remembered=desired_mode.load();
        return wuwa_switch_fade::state.target_or(remembered?remembered:session->selected_mode());
    }
    void choose(int mode,uint64_t now){
        ++manual_choices;
        switch_view(mode,now);
    }
    void switch_view(int mode,uint64_t now){
        const int from=session->selected_mode();
        const bool need_fade=
#ifdef WUWA_SETTINGS_PANEL
            from!=3&&mode==3&&(wuwa_settings::store.active().hide_head||
                wuwa_settings::fp_entry_needs_align_fade.load(std::memory_order_relaxed));
#else
            from!=3&&mode==3;
#endif
        if(need_fade&&wuwa_switch_fade::state.request(from,mode,now))return;
        wuwa_switch_fade::state.clear();
        const bool keep_fade_gate=from==3&&mode!=3;
        (void)session->select(mode);selected(mode,now,keep_fade_gate);
    }
    void commit_fade(uint64_t now){
        const int mode=wuwa_switch_fade::state.commit(now);
        if(mode>=0){(void)session->select(mode);selected(mode,now,false);}
    }
    void selected(int mode,uint64_t now,bool keep_fade_gate=false) {
        if(!keep_fade_gate)wuwa_fade::gate.clear();
#ifdef WUWA_SETTINGS_PANEL
        cancel_cinema();
        if(mode!=3)release_body();
        attack_input.cancel();
#ifdef WUWA_BODY_MOVE_ARBITRATION
        body_input.cancel();
#endif
#endif
#ifdef WUWA_FIRST_PERSON_PROBE
        if (mode==3) {
            desired_mode.store(mode);
#ifdef WUWA_SETTINGS_PANEL
            wuwa_settings::first_person_align_requests.store(1,std::memory_order_release);
#endif
            uint64_t empty{}; first_activation_at.compare_exchange_strong(empty,now);
            lease_end.store(activation_end(now));
            return;
        }
#endif
        if (mode==4 || mode==5) {
            desired_mode.store(remember_selection ? mode : 0);
            uint64_t empty{}; first_activation_at.compare_exchange_strong(empty,now);
            lease_end.store(activation_end(now));
        } else { desired_mode.store(0); lease_end.store(0); session->request_original(); }
    }
    bool time_allows(uint64_t now) const {
        if (stop_requested.load()) return false;
        const auto limit=hard_end.load();
#ifdef WUWA_CONTINUOUS_SHOULDER
        return !limit || now<limit;
#else
        const auto waiting=wait_end.load(),active=first_activation_at.load();
        return (!limit || now<limit) && (active ? now<active+180000 : (!waiting || now<waiting));
#endif
    }
    uint64_t activation_end(uint64_t now) const {
        const auto limit=hard_end.load();
#ifdef WUWA_FIRST_PERSON_PROBE
        (void)now;
        return limit ? limit : (std::numeric_limits<uint64_t>::max)();
#elif defined(WUWA_CONTINUOUS_SHOULDER)
        return limit ? limit : now+session_limit_ms;
#else
        return limit ? (std::min)(now+8000,limit) : now+8000;
#endif
    }
    uint64_t phase_end() const {
        const auto limit=hard_end.load();
#ifdef WUWA_CONTINUOUS_SHOULDER
        return limit;
#else
        const auto active=first_activation_at.load();
        return active ? (limit ? (std::min)(active+180000,limit) : active+180000) : wait_end.load();
#endif
    }
    void event(UINT msg,uint32_t key,int requested,uint32_t mapped=0,bool allowed=false,
               bool repeated=false,bool consumed=false,wuwa_native::DesktopSession::InputState before={},bool alt_before=false) {
        std::scoped_lock lock(events_mutex);
        events[event_count++%events.size()]={GetTickCount64(),msg,key,requested,session->selected_mode(),mapped,
            allowed,before.ctrl,before.shift,repeated,consumed,before.resets,alt_before};
        if ((msg==WM_KEYDOWN || msg==WM_SYSKEYDOWN) && allowed && consumed && !repeated) {
            if (requested>=0 && requested<static_cast<int>(accepted_modes.size())) ++accepted_modes[requested];
            if (requested==-2) ++accepted_stop;
        }
    }
};
inline std::atomic<Context*> context{};
inline LRESULT CALLBACK procedure(HWND window,UINT message,WPARAM key,LPARAM data);

inline bool restore_on_owner(Context& ctx) {
#ifdef WUWA_SETTINGS_PANEL
    wuwa_overlay_panel::state.owner(nullptr);
    ctx.panel.destroy();
    wuwa_panel_cursor::control.stop();
#endif
    ctx.enabled.store(false); ctx.eligible.store(false); ctx.reset();
    if (!IsWindow(ctx.window)) { ctx.restore_reason="WINDOW_DESTROYED"; ctx.installed.store(false); return true; }
    if (GetCurrentThreadId()!=ctx.owner_thread) { ctx.restore_reason="RESTORE_WRONG_THREAD"; return false; }
    if (GetWindowLongPtrW(ctx.window,GWLP_WNDPROC)!=reinterpret_cast<LONG_PTR>(&procedure)) {
        ctx.restore_reason="WINDOW_CHAIN_CHANGED_NOT_OVERWRITTEN"; return false;
    }
    SetLastError(0);
    const auto previous=SetWindowLongPtrW(ctx.window,GWLP_WNDPROC,reinterpret_cast<LONG_PTR>(ctx.original));
    if (!previous && GetLastError()) { ctx.restore_reason="WINDOW_RESTORE_API_FAILED"; return false; }
    const bool restored=GetWindowLongPtrW(ctx.window,GWLP_WNDPROC)==reinterpret_cast<LONG_PTR>(ctx.original);
    ctx.restored.store(restored); ctx.installed.store(!restored);
    ctx.restore_reason=restored ? "ORIGINAL_WINDOW_PROCEDURE_RESTORED" : "WINDOW_RESTORE_CHECK_FAILED";
    return restored;
}
inline LRESULT CALLBACK procedure(HWND window,UINT message,WPARAM key,LPARAM data) {
    auto* ctx=context.load();
    if (!ctx || !ctx->original) return DefWindowProcW(window,message,key,data);
    if (message==cleanup_message && key==reinterpret_cast<WPARAM>(ctx) && data==cleanup_cookie)
        return restore_on_owner(*ctx) ? 1 : 0;
    try {
        if (message==WM_NCDESTROY) { (void)restore_on_owner(*ctx); }
        else if (ctx->enabled.load()) {
            const bool key_down=message==WM_KEYDOWN || message==WM_SYSKEYDOWN;
#ifdef WUWA_SETTINGS_PANEL
            if(key_down||message==WM_MOUSEWHEEL||message==WM_MOUSEHWHEEL||message==WM_LBUTTONDOWN||
               message==WM_RBUTTONDOWN||message==WM_MBUTTONDOWN||message==WM_XBUTTONDOWN||
               message==WM_LBUTTONDBLCLK||message==WM_RBUTTONDBLCLK||message==WM_MBUTTONDBLCLK||message==WM_XBUTTONDBLCLK)
                wuwa_settings::idle_cinema_activity=wuwa_idle_showcase::clock_us();
            if(message==WM_KILLFOCUS||(message==WM_ACTIVATEAPP&&!key)||message==WM_CANCELMODE){
                ctx->cancel_cinema();
            }
#endif
#ifdef WUWA_SETTINGS_PANEL
            if(message==wuwa_overlay_panel::gdi_message&&wuwa_overlay_panel::state.take_gdi(window)){
                if(ctx->foreground()){
                    ctx->cancel_cinema();
                    ctx->clear_panel_input();
                    ctx->panel_failed=!ctx->panel.open(window);
                    wuwa_overlay_panel::state.gdi(ctx->panel.handle());
                    if(ctx->panel.visible())ctx->release_body();
                }
                return 0;
            }
            if(message==WM_KILLFOCUS||(message==WM_ACTIVATEAPP&&!key)||message==WM_CANCELMODE)
                wuwa_overlay_panel::state.lose_focus(window);
            if(wuwa_overlay_panel::state.consume_key(window,message,key)){
                ctx->cancel_cinema();
#ifdef WUWA_CONFIGURABLE_SHOULDER
                const bool repeated=(static_cast<uintptr_t>(data)&(uintptr_t{1}<<30))!=0;
                (void)ctx->configurable_keys.message(message,static_cast<uint32_t>(key),repeated,ctx->foreground(),false);
#endif
                ctx->clear_panel_input();
                return 0;
            }
            if(wuwa_overlay_panel::state.input_active(window)){
                ctx->clear_panel_input();
                if(message==WM_INPUT)return DefWindowProcW(window,message,key,data);
                if((message>=WM_MOUSEFIRST&&message<=WM_MOUSELAST)||message==WM_CHAR||message==WM_SYSCHAR||
                   message==WM_DEADCHAR||message==WM_SYSDEADCHAR)return 0;
            }
            if(ctx->foreground()&&!ctx->panel_open()&&ctx->eligible.load()&&ctx->session&&
               (ctx->session->selected_mode()==4||ctx->session->selected_mode()==5)&&
               wuwa_settings::store.get().enable_shoulder&&wuwa_settings::store.get().shoulder_quick_adjust&&
               (GetAsyncKeyState(VK_MENU)&0x8000)!=0){
                if((key_down||message==WM_SYSCHAR)&&
                   (key=='W'||key=='A'||key=='S'||key=='D'||key=='w'||key=='a'||key=='s'||key=='d')){
                    return 0;
                }
                if(message==WM_MOUSEWHEEL){
                    wuwa_shoulder_zoom::control.adjust_fov_wheel(GET_WHEEL_DELTA_WPARAM(key),GetTickCount64());
                    return 0;
                }
            }
#endif
#ifdef WUWA_BODY_MOVE_ARBITRATION
            ctx->body_input.observe(message,key,data,ctx->foreground()&&!ctx->panel_open()&&ctx->eligible.load()&&
                ctx->session&&ctx->session->selected_mode()==3,GetTickCount64());
#endif
#ifdef WUWA_SETTINGS_PANEL
            if(message==WM_KILLFOCUS || (message==WM_ACTIVATEAPP && !key)){ctx->panel.clear_captured_keys();ctx->panel.close();ctx->attack_input.cancel();}
            if(ctx->panel.visible()){
                ctx->attack_input.cancel();
                if(message==WM_SETCURSOR){SetCursor(LoadCursorW(nullptr,MAKEINTRESOURCEW(32512)));return TRUE;}
                if(message==WM_INPUT){
                    if(ctx->foreground())ctx->panel.poll_pointer();
                    return DefWindowProcW(window,message,key,data);
                }
                if(message>=WM_MOUSEFIRST && message<=WM_MOUSELAST)return 0;
            }
            ctx->observe_look(message,data);
#endif
#ifdef WUWA_CONFIGURABLE_SHOULDER
#ifdef WUWA_SETTINGS_PANEL
            const auto key_settings=wuwa_settings::store.get();
            ctx->configurable_keys.cycle_binding={static_cast<uint32_t>(key_settings.cycle_key),static_cast<uint32_t>(key_settings.cycle_modifiers)};
            ctx->configurable_keys.settings_binding={static_cast<uint32_t>(key_settings.settings_key),static_cast<uint32_t>(key_settings.settings_modifiers)};
            const bool key_repeated=(static_cast<uintptr_t>(data)&(uintptr_t{1}<<30))!=0;
            if((key_down||message==WM_KEYUP||message==WM_SYSKEYUP)&&ctx->configurable_keys.owns_press(static_cast<uint32_t>(key))&&
                ctx->configurable_keys.message(message,static_cast<uint32_t>(key),key_repeated,ctx->foreground(),false).consumed)
                return 0;
            if(ctx->panel.key_message(message,static_cast<uint32_t>(key),key_repeated,ctx->configurable_keys.modifiers())){
                (void)ctx->configurable_keys.message(message,static_cast<uint32_t>(key),key_repeated,ctx->foreground(),false,true);
                return 0;
            }
#endif
            bool bound_chord{};
#ifdef WUWA_Z_CYCLE
            bound_chord=ctx->configurable_keys.cycle_binding.key==key&&
                ctx->configurable_keys.cycle_binding.modifiers==ctx->configurable_keys.modifiers();
#ifdef WUWA_SETTINGS_PANEL
            bound_chord|=ctx->configurable_keys.settings_binding.key==key&&ctx->configurable_keys.settings_binding.modifiers==ctx->configurable_keys.modifiers();
#endif
#endif
            for(const auto& binding:ctx->configurable_keys.config.bindings)
                bound_chord|=binding.key==key && binding.modifiers==ctx->configurable_keys.modifiers();
#ifdef WUWA_FIRST_PERSON_PROBE
            bound_chord|=ctx->configurable_keys.config.first_binding.key==key &&
                ctx->configurable_keys.config.first_binding.modifiers==ctx->configurable_keys.modifiers();
#endif
#else
            constexpr bool bound_chord=false;
#endif
            const bool focus_lost=message==WM_KILLFOCUS || message==WM_ACTIVATEAPP || message==WM_CANCELMODE;
            const bool cancel=key_down && !bound_chord && (key==VK_ESCAPE || key==VK_TAB || key==VK_RETURN || key=='M');
            if (focus_lost) {
#ifdef WUWA_CONFIGURABLE_SHOULDER
                ctx->configurable_keys.reset();
#endif
#ifdef WUWA_CONTINUOUS_SHOULDER
                ctx->stop_keys.reset();
#endif
#ifdef WUWA_SETTINGS_PANEL
                ctx->panel.clear_captured_keys();ctx->panel.close();
                ctx->release_body();
                ctx->attack_input.cancel();
#ifdef WUWA_BODY_MOVE_ARBITRATION
                ctx->body_input.cancel();
#endif
#endif
            } else if (cancel) {
#ifdef WUWA_CONFIGURABLE_SHOULDER
                (void)ctx->configurable_keys.message(message,static_cast<uint32_t>(key),
                    (static_cast<uintptr_t>(data)&(uintptr_t{1}<<30))!=0,ctx->foreground(),false);
#endif
#ifdef WUWA_CONTINUOUS_SHOULDER
                ctx->stop_keys.reset();
#endif
                ctx->suspend(); ctx->event(message,static_cast<uint32_t>(key),0);
            }
            else {
                const auto now=GetTickCount64();
                const bool settings_key_match=
#ifdef WUWA_SETTINGS_PANEL
                    key==ctx->configurable_keys.settings_binding.key;
#else
                    false;
#endif
                const bool allowed=ctx->foreground()&&ctx->time_allows(now)&&
                    (settings_key_match||
                     (ctx->eligible.load()&&now-ctx->eligible_at.load()<500)||
                     ((ctx->session->selected_mode()==3||ctx->session->selected_mode()==4||ctx->session->selected_mode()==5)&&(
#ifdef WUWA_Z_CYCLE
                      key==ctx->configurable_keys.cycle_binding.key
#else
                      key=='Z'
#endif
                      ))
#ifdef WUWA_SETTINGS_PANEL
                     ||ctx->panel.visible()
#endif
                    );
                const bool repeated=(static_cast<uintptr_t>(data)&(uintptr_t{1}<<30))!=0;
                auto before=ctx->session->input_state();
#ifdef WUWA_CONFIGURABLE_SHOULDER
                auto result=ctx->configurable_keys.message(message,static_cast<uint32_t>(key),repeated,
                    ctx->foreground(),allowed
#ifdef WUWA_SETTINGS_PANEL
                    ,ctx->panel.visible()
#endif
                    );
#ifdef WUWA_FIRST_PERSON_PROBE
                if(ctx->session->selected_mode()==3&&result.mode>=0)result.mode=-1;
#endif
#ifdef WUWA_Z_CYCLE
                if(result.mode==-3){
#ifdef WUWA_SETTINGS_PANEL
                    const auto cfg=wuwa_settings::store.get();
                    if(!cfg.enable_first_person&&!cfg.enable_shoulder){
                        result.mode=-1;result.consumed=false;
                    }else{
                        result.mode=wuwa_keys::next_camera_mode(ctx->cycle_base(),
                            cfg.enable_first_person,cfg.enable_shoulder);
                    }
#else
                    result.mode=wuwa_keys::next_camera_mode(ctx->cycle_base());
#endif
                }
#endif
#ifdef WUWA_SETTINGS_PANEL
                if(result.mode==-4){
                    ctx->clear_panel_input();
                    wuwa_overlay_panel::state.close(window);
                    ctx->panel_failed=!ctx->panel.toggle(window);
                    wuwa_overlay_panel::state.gdi(ctx->panel.handle());
                    if(ctx->panel_open())ctx->release_body();
                }
                if(result.mode>=0&&result.mode!=3)ctx->panel.close();
#endif
                before.ctrl=(result.modifiers&wuwa_keys::ctrl)!=0;
                before.shift=(result.modifiers&wuwa_keys::shift)!=0;
                if (result.mode==-2) { ctx->reset(); ctx->stop_requested.store(true); }
                else if(result.mode>=0) {
                    ctx->choose(result.mode,now);
                }
                const bool key_message=key_down || message==WM_KEYUP || message==WM_SYSKEYUP;
                bool relevant=key==VK_CONTROL || key==VK_LCONTROL || key==VK_RCONTROL ||
                    key==VK_SHIFT || key==VK_LSHIFT || key==VK_RSHIFT || key==VK_MENU || key==VK_LMENU || key==VK_RMENU;
                for(const auto& binding:ctx->configurable_keys.config.bindings) relevant|=binding.key==key;
#ifdef WUWA_Z_CYCLE
                relevant|=key==ctx->configurable_keys.cycle_binding.key;
#endif
#ifdef WUWA_SETTINGS_PANEL
                relevant|=key==ctx->configurable_keys.settings_binding.key;
#endif
#ifdef WUWA_FIRST_PERSON_PROBE
                relevant|=ctx->configurable_keys.config.first_binding.key==key;
#endif
                if(key_message && relevant) ctx->event(message,static_cast<uint32_t>(key),result.mode,static_cast<uint32_t>(key),
                    result.mode==0 || result.mode==-2 ? ctx->foreground() : allowed,repeated,result.consumed,before,
                    (result.modifiers&wuwa_keys::alt)!=0);
                if(result.consumed) return 0;
#else
#ifdef WUWA_CONTINUOUS_SHOULDER
                // Stop remains available even when gameplay eligibility has withdrawn.
                const bool modifier=key==VK_CONTROL || key==VK_LCONTROL || key==VK_RCONTROL ||
                    key==VK_SHIFT || key==VK_LSHIFT || key==VK_RSHIFT;
                if (modifier || key==VK_END) {
                    const auto stop=ctx->stop_keys.message(message,key==VK_END ? VK_F1 : static_cast<uint32_t>(key),
                        repeated,ctx->foreground());
                    if (key==VK_END && stop.consumed) {
                        if (stop.mode==0) { ctx->reset(); ctx->stop_requested.store(true); }
                        auto stop_before=before;
                        if (stop.mode==0) { stop_before.ctrl=true; stop_before.shift=true; }
                        ctx->event(message,static_cast<uint32_t>(key),stop.mode==0 ? -2 : -1,static_cast<uint32_t>(key),
                            true,repeated,true,stop_before);
                        return 0;
                    }
                }
#endif
                auto mapped=static_cast<uint32_t>(key);
                bool bypass{};
#ifdef WUWA_F7F8_SHOULDER_PROBE
                if (key==VK_F7) mapped=VK_F3;
                else if (key==VK_F8) mapped=VK_F4;
                // Retain the original key parser while leaving physical F3/F4 to the game.
                bypass=key==VK_F3 || key==VK_F4;
#endif
                auto result=bypass ? wuwa_desktop::KeyResult{} : ctx->session->message(message,mapped,repeated,allowed);
                if (result.mode>=0) {
                    ctx->selected(result.mode,now);
                }
                const bool key_message=key_down || message==WM_KEYUP || message==WM_SYSKEYUP;
                const bool relevant=key==VK_CONTROL || key==VK_LCONTROL || key==VK_RCONTROL || key==VK_SHIFT ||
                    key==VK_LSHIFT || key==VK_RSHIFT || (key>=VK_F1 && key<=VK_F4) || key==VK_F7 || key==VK_F8;
                if (key_message && relevant) ctx->event(message,static_cast<uint32_t>(key),result.mode,mapped,allowed,repeated,result.consumed,before);
                if (result.consumed) return 0;
#endif
            }
        }
    } catch (...) { ctx->enabled.store(false); ctx->eligible.store(false); }
    return CallWindowProcW(ctx->original,window,message,key,data);
}
inline bool install(Context& ctx,HWND window) {
    DWORD pid{};
    const auto owner=GetWindowThreadProcessId(window,&pid);
    if (!window || !IsWindow(window) || pid!=GetCurrentProcessId() || owner!=GetCurrentThreadId()) return false;
    ctx.window=window; ctx.owner_thread=owner;
    ctx.original=reinterpret_cast<WNDPROC>(GetWindowLongPtrW(window,GWLP_WNDPROC));
    if (!ctx.original || ctx.original==&procedure) return false;
    context.store(&ctx);
    SetLastError(0);
    const auto prior=SetWindowLongPtrW(window,GWLP_WNDPROC,reinterpret_cast<LONG_PTR>(&procedure));
    if (!prior && GetLastError()) return false;
    ctx.original=reinterpret_cast<WNDPROC>(prior);
    const bool installed=GetWindowLongPtrW(window,GWLP_WNDPROC)==reinterpret_cast<LONG_PTR>(&procedure);
#ifdef WUWA_SETTINGS_PANEL
    if(installed)wuwa_overlay_panel::state.owner(window);
#endif
    ctx.installed.store(installed); ctx.ever_installed.store(installed); ctx.enabled.store(installed); ctx.restore_reason="INSTALLED";
    return installed;
}
inline bool restore(Context& ctx) {
    ctx.enabled.store(false); ctx.eligible.store(false); ctx.reset();
#ifdef WUWA_SETTINGS_PANEL
    wuwa_overlay_panel::state.close(ctx.window.load());
#endif
    if (!ctx.installed.load()) return true;
    if (GetCurrentThreadId()==ctx.owner_thread) return restore_on_owner(ctx);
    if (!IsWindow(ctx.window)) { ctx.installed.store(false); ctx.restore_reason="WINDOW_DESTROYED"; return true; }
    DWORD_PTR result{};
    if (!SendMessageTimeoutW(ctx.window,cleanup_message,reinterpret_cast<WPARAM>(&ctx),cleanup_cookie,
                            SMTO_ABORTIFHUNG|SMTO_BLOCK,2000,&result)) {
        ctx.restore_reason="WINDOW_CLEANUP_MESSAGE_TIMED_OUT"; return false;
    }
    return result==1;
}
struct Candidate { HWND window{}; int64_t area{}; };
inline BOOL CALLBACK choose(HWND window,LPARAM param) {
    auto& best=*reinterpret_cast<Candidate*>(param);
    DWORD pid{}; GetWindowThreadProcessId(window,&pid);
    if (pid!=GetCurrentProcessId() || !IsWindowVisible(window) || GetWindow(window,GW_OWNER)) return TRUE;
    wchar_t name[128]{};
    if (!GetClassNameW(window,name,128) || std::wcscmp(name,L"UnrealWindow")!=0) return TRUE;
    RECT rect{};
    if (!GetClientRect(window,&rect) || rect.right-rect.left<640 || rect.bottom-rect.top<360) return TRUE;
    const int64_t area=int64_t{rect.right-rect.left}*(rect.bottom-rect.top);
    if (area>best.area) best={window,area};
    return TRUE;
}
inline HWND find() { Candidate best; EnumWindows(&choose,reinterpret_cast<LPARAM>(&best)); return best.window; }
}
