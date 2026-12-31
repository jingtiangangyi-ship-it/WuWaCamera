#pragma once
#include <Windows.h>
#include <Xinput.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <climits>
#include <cmath>
#include <cstdint>
#include <cwchar>
#include <mutex>
#include <string>
#include "CameraHotkeys.hpp"
#include "HeadRotation.hpp"
#include "ShoulderViewPolicy.hpp"

namespace wuwa_settings {
// near_clip_tenths is retained for configuration compatibility only: the panel no longer
// exposes it, so a saved value keeps applying without ever being rewritten by the UI.
struct Values {
    int fov{100}; int shake{100}; bool follow_character{}; int near_clip_tenths{20};
    int follow_stability{100};
    bool attack_preview{};
    bool sprint_lowering{};
    bool climb_correction{};
    int shoulder_preset{2}; // Legacy nearest preset, retained for older-version rollback.
    int cycle_key{'Z'},cycle_modifiers{};
    int face_motion{100};
    bool follow_head_position{};
    bool full_head_rotation{};
    bool body_follow_camera{true};
    bool character_facing_view{true};
    bool shoulder_right{true};
    bool combat_original{};
    bool hide_head{true};
    int shoulder_distance_cm{200}; // Zero retains the legacy 200 cm selection.
    int language{}; // Keep existing language indices stable.
    bool immersive_hud{true};
    int hud_hide_delay{3},hud_scale{70};
    bool hud_auto_hide{true};
    int body_follow_mode{}; // 0: adaptive (free upright, pause lookdown + optional threshold turn), 1: always follow.
    bool shoulder_dynamic_fov{true};
    bool plot_clean_ui{};
    bool shoulder_action_camera{true};
    int hud_hide_mode{}; // 0 layout only, 1 partial HUD, 2 all gameplay HUD.
    bool hud_hide_guidance{true};
    bool shoulder_center{};
    bool free_look{true};
    int settings_key{0x7a},settings_modifiers{};
    int shoulder_lateral_cm{24};
    bool action_compensation{true}; // Keep the legacy AttackCompensation INI key when saving.
    int shoulder_height_tenths_cm{-100};
    int shoulder_fov{}; // Zero follows the game's current FOV.
    int eye_height{1}; // 0 close/low body-presence, 1 calibrated middle, 2 elevated high.
    bool hide_hair{};
    int hud_custom_mask{}; // Minimap, quests, party, role, skills, ping, world markers, stamina.
    bool dot_crosshair{};
    int idle_turn_speed_dps{540};
    bool shoulder_quick_adjust{true};
    bool gamepad_cycle_view{true};
    bool first_person_dynamics{true};
    bool attack_compensation{true};
    bool flight_dynamic_chase{false};
    bool enable_first_person{true};
    bool enable_shoulder{true};
    bool soaring_camera{false};
    int soaring_intensity{100};
    bool soaring_takeoff_shot{true};
    bool motorcycle_camera{false};
    int motorcycle_intensity{100};
    bool motorcycle_auto_follow{true};
    bool shoulder_idle_cinema{true};
    int shoulder_idle_delay_s{15};
    bool fp_autofocus_dof_enabled{};
    float fp_autofocus_dof_strength{0.65f};
    bool eye_custom_offset{};
    int eye_forward_tenths_cm{};
    int eye_vertical_tenths_cm{};
    int combat_view_mode{}; // 0: off, 1: FP->shoulder, 2: FP->original, 3: all->original.
    int fp_headbob_strength{35}; // 0..100 subtle breathing + stride rhythm.
    bool fp_listener_at_eye{};
    float fp_panini_strength{0.18f}; // 0.05..0.50 UE4 r.Upscale.Panini.D live strength.
    bool mecha_camera{true};
    int mecha_intensity{100};
    bool editing_mecha{}; // Snapshot context, never persisted as an option.
    bool hud_shortcuts{};
    int hud_reveal_key{VK_MENU},hud_reveal_modifiers{};
    int hud_hide_key{VK_OEM_3},hud_hide_modifiers{};
    int ui_scale_percent{100};
};
// I keep the default Alt binding valid while allowing the usual key and modifier combinations.
inline bool valid_hud_binding(wuwa_keys::Binding value){
    return (value.key==VK_MENU&&value.modifiers==0)||wuwa_keys::valid_cycle_binding(value);
}
inline wuwa_keys::Binding keyboard_binding_at(const Values& v,int target){
    if(target==1)return {static_cast<uint32_t>(v.settings_key),static_cast<uint32_t>(v.settings_modifiers)};
    if(target==2)return {static_cast<uint32_t>(v.hud_reveal_key),static_cast<uint32_t>(v.hud_reveal_modifiers)};
    if(target==3)return {static_cast<uint32_t>(v.hud_hide_key),static_cast<uint32_t>(v.hud_hide_modifiers)};
    return {static_cast<uint32_t>(v.cycle_key),static_cast<uint32_t>(v.cycle_modifiers)};
}
inline bool assign_keyboard_binding_at(Values& v,int target,wuwa_keys::Binding binding){
    if(target<0||target>3)return false;
    if(!(target<2?wuwa_keys::valid_cycle_binding(binding):valid_hud_binding(binding)))return false;
    for(int i=0;i<4;++i){
        if(i==target)continue;
        if(i>=2&&!v.hud_shortcuts)continue;
        if(wuwa_keys::same(binding,keyboard_binding_at(v,i)))return false;
    }
    if(target==1){v.settings_key=static_cast<int>(binding.key);v.settings_modifiers=static_cast<int>(binding.modifiers);}
    else if(target==2){v.hud_reveal_key=static_cast<int>(binding.key);v.hud_reveal_modifiers=static_cast<int>(binding.modifiers);}
    else if(target==3){v.hud_hide_key=static_cast<int>(binding.key);v.hud_hide_modifiers=static_cast<int>(binding.modifiers);}
    else{v.cycle_key=static_cast<int>(binding.key);v.cycle_modifiers=static_cast<int>(binding.modifiers);}
    return true;
}
inline bool hud_shortcuts_conflict(const Values& v){
    for(int i=0;i<4;++i)for(int j=i+1;j<4;++j){
        if(wuwa_keys::same(keyboard_binding_at(v,i),keyboard_binding_at(v,j)))return true;
    }
    return false;
}
inline void set_combat_view_mode(Values& v,int mode) noexcept {
    v.combat_view_mode=std::clamp(mode,0,3);
    v.combat_original=v.combat_view_mode!=0;
}
inline constexpr int eye_forward_min_tenths=-25;  // -2.5 cm
inline constexpr int eye_forward_max_tenths=100;  // +10.0 cm (idle hair-free max)
inline constexpr int eye_vertical_min_tenths=-60; // -6.0 cm (legacy low preset equivalent in model-eye space)
inline constexpr int eye_vertical_max_tenths=35;  // +3.5 cm (current high preset)
inline constexpr std::array<int,2> eye_preset_tenths(int preset) noexcept {
    return preset==0?std::array<int,2>{0,-25}:(preset==2?std::array<int,2>{0,35}:std::array<int,2>{0,0});
}
inline int hud_flags(const Values& v){
    return (v.immersive_hud?1:0)|(v.hud_hide_delay<<1)|(v.hud_scale<<6)|(v.hud_auto_hide?1<<14:0)|(v.plot_clean_ui?1<<15:0)|
        (v.hud_hide_mode<<16)|(v.hud_hide_guidance?1<<18:0)|(v.hud_custom_mask<<19);
}
inline constexpr int hud_flag_idle_cinema_hide = 1 << 27;
inline constexpr int hud_flag_temporary_reveal = 1 << 28;
inline constexpr int hud_flag_hide_all_fade = 1 << 29;
// I let the input poller override the visible HUD presentation without touching stored settings.
inline std::atomic<uint64_t> hud_reveal_until{};
// Fresh, physically idle samples from the window thread. Zero means unknown or active.
inline std::atomic<uint64_t> movement_idle_tick{},pad_idle_tick{};
inline std::atomic<bool> hud_hide_all_active{};
inline std::atomic<bool> idle_cinema_hide_hud{false};
inline std::atomic<bool> external_cinema_hide_hud{false};
inline std::atomic<float> idle_cinema_letterbox{0.0f};
inline std::atomic<float> idle_cinema_cut_fade{0.0f};
inline std::atomic<bool> idle_cinema_dof_active{false};
inline std::atomic<float> idle_cinema_dof_distance{0.0f};
inline std::atomic<float> idle_cinema_dof_fstop{0.0f};
inline std::atomic<float> idle_cinema_dof_blur_amount{0.0f};
inline std::atomic<float> idle_cinema_dof_blur_radius{0.0f};
inline std::atomic<uintptr_t> idle_cinema_pawn{},idle_cinema_controller{};
inline std::atomic<bool> idle_cinema_managed_owned{};
inline std::atomic<bool> idle_cinema_hud_wanted{};
inline std::atomic<uint64_t> idle_cinema_activity{},idle_cinema_frame_activity{},idle_cinema_frame_us{},idle_cinema_epoch{};
inline std::atomic<uint64_t> idle_cinema_look_activity{};
inline std::atomic<int32_t> idle_cinema_shot_index{-1};
inline std::atomic<uint32_t> idle_cinema_shot_seq{0};
inline std::atomic<bool> idle_cinema_force_start{false};
inline void clear_idle_cinema(bool keep_hud_ready=false) {
    idle_cinema_hud_wanted=keep_hud_ready;
    if(!idle_cinema_dof_active&&!idle_cinema_frame_us&&!idle_cinema_hide_hud&&idle_cinema_letterbox==0&&idle_cinema_cut_fade==0&&idle_cinema_shot_index==-1)return;
    idle_cinema_dof_active=false;idle_cinema_hide_hud=false;idle_cinema_letterbox=0;idle_cinema_cut_fade=0;
    idle_cinema_dof_distance=0;idle_cinema_dof_fstop=0;idle_cinema_dof_blur_amount=0;idle_cinema_dof_blur_radius=0;
    idle_cinema_pawn=0;idle_cinema_controller=0;idle_cinema_frame_us=0;idle_cinema_shot_index=-1;
}
enum class FollowState { off,waiting,active };
inline std::atomic<FollowState> follow_state{FollowState::off};
inline std::atomic<bool> swimming_auto_follow{};
inline std::atomic<bool> observer_eye_stabilized{};
inline std::atomic<bool> dot_eligible{};
// Current angle between the rendered view and the character's own line of sight, in degrees.
inline std::atomic<int> follow_drift_degrees{};
// Set by the panel's recenter button; the pipeline consumes it on the next solved frame.
inline std::atomic<int> recenter_requests{};
// The window timer classifies shared chords. ManagedViewGuard validates short taps before cycling.
inline std::atomic<uint64_t> gamepad_tap_time{};
inline std::atomic<int> gamepad_cycle_requests{};
inline std::atomic<bool> gamepad_cycle_allowed{};
// I publish standalone panel visibility so the managed input filter also applies while both camera modules are off.
inline std::atomic<bool> settings_panel_visible{};
// One-shot align to actor facing when entering first person (during black fade).
inline std::atomic<int> first_person_align_requests{};
// True when current non-FP camera looks at the character's front (>75 deg from actor heading),
// requiring a brief soft fade + yaw alignment instead of a zero-fade smooth dolly-in.
inline std::atomic<bool> fp_entry_needs_align_fade{false};
// F11 distance changes are consumed on the next main render, without adding a cycle entry.
enum class CombatStatus { off,waiting,custom_view,original_view };
inline std::atomic<CombatStatus> combat_status{CombatStatus::off};
inline Values bounded(Values v) {
    // Retain the legacy field/key for compatibility, but never reactivate climbing correction.
    v.climb_correction=false;
    v.attack_preview=v.sprint_lowering=v.follow_head_position=false;
    if(v.full_head_rotation)v.follow_character=false;
    v.fov=v.fov==0?0:std::clamp(v.fov,50,140);
    v.shoulder_fov=v.shoulder_fov==0?0:std::clamp(v.shoulder_fov,50,120);
    v.shake=std::clamp(v.shake,0,100);v.near_clip_tenths=std::clamp(v.near_clip_tenths,0,1000);
    v.follow_stability=std::clamp(v.follow_stability,0,100);
    v.face_motion=std::clamp(v.face_motion,0,100);
    v.shoulder_height_tenths_cm=std::clamp(v.shoulder_height_tenths_cm,-250,250);
    v.shoulder_preset=v.shoulder_height_tenths_cm>=90?1:v.shoulder_height_tenths_cm<=-90?2:0;
    v.language=std::clamp(v.language,0,5);
    v.free_look=true;
    v.first_person_dynamics=true;
    v.body_follow_mode=v.body_follow_mode==1?1:0;
    v.idle_turn_speed_dps=v.idle_turn_speed_dps<=0?0:std::clamp(v.idle_turn_speed_dps,90,540);
    v.hud_hide_delay=std::clamp(v.hud_hide_delay,1,30);v.hud_scale=std::clamp(v.hud_scale,60,120);
    v.ui_scale_percent=std::clamp(v.ui_scale_percent,75,250);
    v.hud_hide_mode=std::clamp(v.hud_hide_mode,0,3);
    v.eye_height=std::clamp(v.eye_height,0,2);v.hud_custom_mask&=255;
    v.eye_forward_tenths_cm=std::clamp(v.eye_forward_tenths_cm,eye_forward_min_tenths,eye_forward_max_tenths);
    v.eye_vertical_tenths_cm=std::clamp(v.eye_vertical_tenths_cm,eye_vertical_min_tenths,eye_vertical_max_tenths);
    if(v.shoulder_distance_cm)v.shoulder_distance_cm=std::clamp(v.shoulder_distance_cm,70,450);
    if(!wuwa_keys::valid_cycle_binding({static_cast<uint32_t>(v.cycle_key),static_cast<uint32_t>(v.cycle_modifiers)})){
        v.cycle_key='Z';v.cycle_modifiers=0;
    }
    if(!wuwa_keys::valid_cycle_binding({static_cast<uint32_t>(v.settings_key),static_cast<uint32_t>(v.settings_modifiers)})){
        v.settings_key=0x7a;v.settings_modifiers=0;
    }
    if(wuwa_keys::same({static_cast<uint32_t>(v.cycle_key),static_cast<uint32_t>(v.cycle_modifiers)},
        {static_cast<uint32_t>(v.settings_key),static_cast<uint32_t>(v.settings_modifiers)})){
        v.cycle_key='Z';v.cycle_modifiers=0;v.settings_key=0x7a;v.settings_modifiers=0;
    }
    if(!valid_hud_binding({static_cast<uint32_t>(v.hud_reveal_key),static_cast<uint32_t>(v.hud_reveal_modifiers)})){
        v.hud_reveal_key=VK_MENU;v.hud_reveal_modifiers=0;
    }
    if(!valid_hud_binding({static_cast<uint32_t>(v.hud_hide_key),static_cast<uint32_t>(v.hud_hide_modifiers)})){
        v.hud_hide_key=VK_OEM_3;v.hud_hide_modifiers=0;
    }
    v.shoulder_lateral_cm=std::clamp(v.shoulder_lateral_cm,0,60);
    v.soaring_intensity=std::clamp(v.soaring_intensity,0,150);
    v.mecha_intensity=std::clamp(v.mecha_intensity,0,150);
    v.motorcycle_intensity=std::clamp(v.motorcycle_intensity,0,150);
    v.shoulder_idle_delay_s=std::clamp(v.shoulder_idle_delay_s,5,60);
    const Values defaults;
    const auto bounded_float=[](float x,float low,float high,float fallback){
        return std::isfinite(x)?std::clamp(x,low,high):fallback;
    };
    v.fp_autofocus_dof_strength=bounded_float(v.fp_autofocus_dof_strength,0.10f,1.0f,defaults.fp_autofocus_dof_strength);
    v.fp_panini_strength=bounded_float(v.fp_panini_strength,0.05f,0.50f,defaults.fp_panini_strength);
    v.combat_view_mode=std::clamp(v.combat_view_mode,0,3);
    if(v.combat_view_mode==0&&v.combat_original)v.combat_view_mode=3;
    else if(v.combat_view_mode!=0&&!v.combat_original)v.combat_view_mode=0;
    v.fp_headbob_strength=std::clamp(v.fp_headbob_strength,0,100);
    // I never keep the shortcut layer active with overlapping bindings.
    if(v.hud_shortcuts&&hud_shortcuts_conflict(v))v.hud_shortcuts=false;
    return v;
}
inline Values effective(Values v){
    // Keep head hiding on the tested 2 cm projection, independent of legacy saved defaults.
    v.character_facing_view=v.hide_head;
    if(v.hide_head){v.body_follow_camera=true;v.near_clip_tenths=20;}
    else{v.eye_height=0;v.eye_custom_offset=false;}
    return v;
}
inline std::array<float,3> eye_offset(const Values& v,float /*yaw*/,const std::array<float,3>& up){
    const auto active=effective(v);
    if(!active.hide_head)return {};
    const float vertical=active.eye_custom_offset
        ?static_cast<float>(active.eye_vertical_tenths_cm)*0.1f
        :(active.eye_height==0?-2.5f:(active.eye_height==2?3.5f:0.0f));
    if(vertical==0.0f)return {};
    return {vertical*up[0],vertical*up[1],vertical*up[2]};
}
class Store {
    mutable std::mutex mutex_;
    Values values_;
    struct MechaShoulder {
        int distance{130},height{100},lateral{35};
        bool right{true},center{};
        void apply(Values& v)const{
            v.shoulder_distance_cm=distance;v.shoulder_height_tenths_cm=height;
            v.shoulder_lateral_cm=lateral;v.shoulder_right=right;v.shoulder_center=center;
        }
    } mecha_;
    bool mecha_active_{};
    Values selected()const{
        auto v=values_;
        if(mecha_active_){mecha_.apply(v);v.editing_mecha=true;}
        return v;
    }
    std::atomic<int> hud_flags_{wuwa_settings::hud_flags(values_)};
    std::wstring path_;
    uint64_t body_revision_{};
public:
    struct BodyPreference {bool enabled;uint64_t revision;};
    BodyPreference body_preference()const{
        std::scoped_lock lock(mutex_);return {wuwa_settings::effective(values_).body_follow_camera,body_revision_};
    }
    Values get() const {std::scoped_lock lock(mutex_);return selected();}
    Values select_form(bool mecha){
        std::scoped_lock lock(mutex_);mecha_active_=mecha;return effective(selected());
    }
    Values active() const {std::scoped_lock lock(mutex_);return effective(selected());}
    int hud_flags() const {
        const bool reveal=GetTickCount64()<hud_reveal_until.load(std::memory_order_relaxed);
        const bool hide_all=hud_hide_all_active.load(std::memory_order_relaxed);
        const bool hide_all_fade=hide_all&&!reveal;
        const bool cinema=idle_cinema_hide_hud.load(std::memory_order_relaxed)||
            external_cinema_hide_hud.load(std::memory_order_relaxed)||hide_all_fade;
        int flags=hud_flags_.load(std::memory_order_relaxed)|(cinema?hud_flag_idle_cinema_hide:0)|
            (hide_all_fade?hud_flag_hide_all_fade:0);
        // I reuse the existing cinematic HUD fade for the hide-all toggle and the reveal lift in ImmersiveHud.
        if(reveal){
            flags&=~(1<<15);
            flags|=hud_flag_temporary_reveal;
        }
        return flags;
    }
    void set(Values v) {
        std::scoped_lock lock(mutex_);v=bounded(v);
        if(effective(v).body_follow_camera!=effective(values_).body_follow_camera||v.hide_head!=values_.hide_head||v.body_follow_mode!=values_.body_follow_mode)++body_revision_;
        if(v.editing_mecha){
            mecha_={v.shoulder_distance_cm?v.shoulder_distance_cm:130,v.shoulder_height_tenths_cm,v.shoulder_lateral_cm,v.shoulder_right,v.shoulder_center};
            v.shoulder_distance_cm=values_.shoulder_distance_cm;v.shoulder_height_tenths_cm=values_.shoulder_height_tenths_cm;
            v.shoulder_lateral_cm=values_.shoulder_lateral_cm;v.shoulder_right=values_.shoulder_right;v.shoulder_center=values_.shoulder_center;
            v.shoulder_preset=values_.shoulder_preset;v.editing_mecha=false;
        }
        values_=v;
        hud_flags_.store(wuwa_settings::hud_flags(values_),std::memory_order_relaxed);
        if(!values_.hud_shortcuts||!values_.immersive_hud){
            hud_reveal_until=0;
            hud_hide_all_active.store(false,std::memory_order_relaxed);
        }
    }
    void restart_body_follow(){std::scoped_lock lock(mutex_);++body_revision_;}
    void load(const std::wstring& path) {
        std::scoped_lock lock(mutex_);path_=path;
        auto read=[&](const wchar_t* key,int fallback,int minimum=0,int maximum=1000){
            wchar_t text[64]{};GetPrivateProfileStringW(L"FirstPerson",key,L"",text,64,path.c_str());
            wchar_t* end{};const auto n=std::wcstol(text,&end,10);
            return !text[0]||*end||n<minimum||n>maximum?fallback:static_cast<int>(n);
        };
        auto read_float=[&](const wchar_t* key,float fallback){
            wchar_t text[64]{};GetPrivateProfileStringW(L"FirstPerson",key,L"",text,64,path.c_str());
            wchar_t* end{};const float value=std::wcstof(text,&end);
            return !text[0]||*end?fallback:value;
        };
        const Values defaults;
        const bool previous_body=effective(values_).body_follow_camera;
        const int previous_mode=values_.body_follow_mode;
        const int legacy_flight_chase=read(L"FlightDynamicChase",0);
        auto camera_enabled=[&](const wchar_t* key){
            wchar_t value[8]{};
            const wchar_t* missing=L"\x1f";
            GetPrivateProfileStringW(L"FirstPerson",key,missing,value,8,path.c_str());
            return std::wcscmp(value,missing)==0?legacy_flight_chase==1:read(key,0)==1;
        };
        const int legacy_combat_mode=read(L"CombatOriginalView",0)==1?3:0;
        const int loaded_combat_mode=read(L"CombatViewMode",-1,-1,3);
        const int combat_mode=loaded_combat_mode>=0?loaded_combat_mode:legacy_combat_mode;
        values_=bounded({read(L"FOV",100),read(L"ShakePercent",100),read(L"FollowCharacterView",0)==1,read(L"NearClipTenthsCm",20),
            read(L"FollowStability",100),read(L"AttackLoweringPreview",1)==1,read(L"SprintLowering",1)==1,
            read(L"ClimbCorrection",0)==1,read(L"ShoulderPreset",2),read(L"CycleKey",'Z'),read(L"CycleModifiers",0),
            read(L"FaceMotionPercent",100),read(L"FollowHeadPosition",0)==1,read(L"FullHeadRotation",0)==1,read(L"BodyFollowCamera",1)==1,
            read(L"LimitTurning",1)==1,read(L"ShoulderRight",1)==1,combat_mode!=0,read(L"HideHead",1)==1,read(L"ShoulderDistanceCm",200),read(L"Language",0),
            read(L"ImmersiveHud",1)==1,read(L"HudHideDelaySeconds",3),read(L"HudScalePercent",70),read(L"HudAutoHide",1)==1,read(L"BodyFollowMode",0),read(L"ShoulderDynamicFOV",1)==1,read(L"PlotCleanUI",0)==1,
            read(L"ShoulderActionCamera",1)==1,read(L"HudHideMode",0),read(L"HudHideGuidance",1)==1,read(L"ShoulderCenter",0)==1,read(L"FreeLook",1)==1,
            read(L"SettingsKey",0x7a),read(L"SettingsModifiers",0),read(L"ShoulderLateralCm",24),read(L"AttackCompensation",1)==1,
            read(L"ShoulderHeightTenthsCm",-100,-250,250),read(L"ShoulderFOV",0),
            read(L"EyeHeight",1),read(L"HideHair",0)==1,read(L"HudCustomMask",0),read(L"DotCrosshair",0)==1,
            read(L"IdleTurnSpeedDps",540,0,540),read(L"ShoulderQuickAdjust",1)==1,read(L"GamepadCycleView",1)==1,read(L"FirstPersonDynamics",1)==1,
            read(L"AttackActionCompensation",read(L"AttackCompensation",1))==1,legacy_flight_chase==1,
            read(L"EnableFirstPerson",1)==1,read(L"EnableShoulder",1)==1,
            camera_enabled(L"SoaringCamera"),read(L"SoaringIntensity",100,INT_MIN,INT_MAX),true,
            camera_enabled(L"MotorcycleCamera"),read(L"MotorcycleIntensity",100,INT_MIN,INT_MAX),true,
            read(L"ShoulderIdleCinema",1)==1,read(L"ShoulderIdleDelaySec",15,5,60),
            read(L"FPAutoFocusDoFEnabled",0)==1,read_float(L"FPAutoFocusDoFStrength",defaults.fp_autofocus_dof_strength),
            read(L"EyeCustomOffset",0)==1,read(L"EyeForwardTenthsCm",0,INT_MIN,INT_MAX),read(L"EyeVerticalTenthsCm",0,INT_MIN,INT_MAX),
            combat_mode,read(L"FPHeadbobStrength",defaults.fp_headbob_strength,0,100),read(L"FPListenerAtEye",0)==1,
            read_float(L"FPPaniniStrength",defaults.fp_panini_strength),
            read(L"MechaCamera",1)==1,read(L"MechaIntensity",100,0,150)});
        mecha_={read(L"MechaDistanceCm",130,70,450),read(L"MechaHeightTenthsCm",100,-250,250),
            read(L"MechaLateralCm",35,0,60),read(L"MechaRight",1)==1,read(L"MechaCenter",0)==1};
        // Repair only the unversioned V0.5 default tuple; retain explicit custom profiles.
        const int defaults_version=read(L"DefaultsVersion",0);
        if(!defaults_version&&values_.near_clip_tenths==0&&values_.follow_stability==60){
            values_.near_clip_tenths=20;values_.follow_stability=100;
            if(!values_.fov)values_.fov=100;
        }
        if(defaults_version<2&&values_.near_clip_tenths==1)values_.near_clip_tenths=20;
        values_.hud_shortcuts=read(L"HudShortcuts",0)==1||
            (defaults_version==3&&read(L"HudTouchSwipe",0)==1);
        values_.hud_reveal_key=read(L"HudRevealKey",VK_MENU);
        values_.hud_reveal_modifiers=read(L"HudRevealModifiers",0,0,7);
        values_.hud_hide_key=read(L"HudHideKey",VK_OEM_3);
        values_.hud_hide_modifiers=read(L"HudHideModifiers",0,0,7);
        values_.ui_scale_percent=read(L"PanelScalePercent",100,75,250);
        values_=bounded(values_);
        if(!values_.hud_shortcuts||!values_.immersive_hud){
            hud_reveal_until=0;
            hud_hide_all_active.store(false,std::memory_order_relaxed);
        }
        if(previous_body!=effective(values_).body_follow_camera||previous_mode!=values_.body_follow_mode)++body_revision_;
        hud_flags_.store(wuwa_settings::hud_flags(values_),std::memory_order_relaxed);
    }
    bool save() const {
        std::scoped_lock lock(mutex_);if(path_.empty())return true;
        return WritePrivateProfileStringW(L"FirstPerson",L"FOV",std::to_wstring(values_.fov).c_str(),path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"EyeHeight",std::to_wstring(values_.eye_height).c_str(),path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"EyeCustomOffset",values_.eye_custom_offset?L"1":L"0",path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"EyeForwardTenthsCm",std::to_wstring(values_.eye_forward_tenths_cm).c_str(),path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"EyeVerticalTenthsCm",std::to_wstring(values_.eye_vertical_tenths_cm).c_str(),path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"DotCrosshair",values_.dot_crosshair?L"1":L"0",path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"HideHair",values_.hide_hair?L"1":L"0",path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"HudCustomMask",std::to_wstring(values_.hud_custom_mask).c_str(),path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"ShakePercent",std::to_wstring(values_.shake).c_str(),path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"FollowCharacterView",values_.follow_character?L"1":L"0",path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"AttackCompensation",values_.action_compensation?L"1":L"0",path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"AttackActionCompensation",values_.attack_compensation?L"1":L"0",path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"NearClipTenthsCm",std::to_wstring(values_.near_clip_tenths).c_str(),path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"FollowStability",std::to_wstring(values_.follow_stability).c_str(),path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"AttackLoweringPreview",nullptr,path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"SprintLowering",nullptr,path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"ClimbCorrection",L"0",path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"ShoulderPreset",std::to_wstring(values_.shoulder_preset).c_str(),path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"ShoulderHeightTenthsCm",std::to_wstring(values_.shoulder_height_tenths_cm).c_str(),path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"ShoulderFOV",std::to_wstring(values_.shoulder_fov).c_str(),path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"ShoulderDistanceCm",std::to_wstring(values_.shoulder_distance_cm).c_str(),path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"ShoulderDynamicFOV",values_.shoulder_dynamic_fov?L"1":L"0",path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"ShoulderActionCamera",values_.shoulder_action_camera?L"1":L"0",path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"ShoulderQuickAdjust",values_.shoulder_quick_adjust?L"1":L"0",path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"GamepadCycleView",values_.gamepad_cycle_view?L"1":L"0",path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"FirstPersonDynamics",values_.first_person_dynamics?L"1":L"0",path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"FlightDynamicChase",(values_.soaring_camera||values_.motorcycle_camera)?L"1":L"0",path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"SoaringCamera",values_.soaring_camera?L"1":L"0",path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"SoaringIntensity",std::to_wstring(values_.soaring_intensity).c_str(),path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"SoaringTakeoffShot",values_.soaring_takeoff_shot?L"1":L"0",path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"MotorcycleCamera",values_.motorcycle_camera?L"1":L"0",path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"MotorcycleIntensity",std::to_wstring(values_.motorcycle_intensity).c_str(),path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"MechaDistanceCm",std::to_wstring(mecha_.distance).c_str(),path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"MechaHeightTenthsCm",std::to_wstring(mecha_.height).c_str(),path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"MechaLateralCm",std::to_wstring(mecha_.lateral).c_str(),path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"MechaRight",mecha_.right?L"1":L"0",path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"MechaCenter",mecha_.center?L"1":L"0",path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"MechaCamera",values_.mecha_camera?L"1":L"0",path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"MechaIntensity",std::to_wstring(values_.mecha_intensity).c_str(),path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"MotorcycleAutoFollow",values_.motorcycle_auto_follow?L"1":L"0",path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"ShoulderIdleCinema",values_.shoulder_idle_cinema?L"1":L"0",path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"ShoulderIdleDelaySec",std::to_wstring(values_.shoulder_idle_delay_s).c_str(),path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"FPAutoFocusDoFEnabled",values_.fp_autofocus_dof_enabled?L"1":L"0",path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"FPAutoFocusDoFStrength",std::to_wstring(values_.fp_autofocus_dof_strength).c_str(),path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"Language",std::to_wstring(values_.language).c_str(),path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"ImmersiveHud",values_.immersive_hud?L"1":L"0",path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"HudHideMode",std::to_wstring(values_.hud_hide_mode).c_str(),path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"HudHideGuidance",values_.hud_hide_guidance?L"1":L"0",path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"HudAutoHide",values_.hud_auto_hide?L"1":L"0",path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"PlotCleanUI",values_.plot_clean_ui?L"1":L"0",path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"HudHideDelaySeconds",std::to_wstring(values_.hud_hide_delay).c_str(),path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"HudScalePercent",std::to_wstring(values_.hud_scale).c_str(),path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"PanelScalePercent",std::to_wstring(values_.ui_scale_percent).c_str(),path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"CycleKey",std::to_wstring(values_.cycle_key).c_str(),path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"CycleModifiers",std::to_wstring(values_.cycle_modifiers).c_str(),path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"SettingsKey",std::to_wstring(values_.settings_key).c_str(),path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"SettingsModifiers",std::to_wstring(values_.settings_modifiers).c_str(),path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"ShoulderLateralCm",std::to_wstring(values_.shoulder_lateral_cm).c_str(),path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"FaceMotionPercent",std::to_wstring(values_.face_motion).c_str(),path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"FollowHeadPosition",nullptr,path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"FullHeadRotation",values_.full_head_rotation?L"1":L"0",path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"BodyFollowCamera",values_.body_follow_camera?L"1":L"0",path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"BodyFollowMode",std::to_wstring(values_.body_follow_mode).c_str(),path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"IdleTurnSpeedDps",std::to_wstring(values_.idle_turn_speed_dps).c_str(),path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"CharacterFacingView",L"0",path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"LimitTurning",values_.character_facing_view?L"1":L"0",path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"HideHead",values_.hide_head?L"1":L"0",path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"ShoulderRight",values_.shoulder_right?L"1":L"0",path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"ShoulderCenter",values_.shoulder_center?L"1":L"0",path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"FreeLook",values_.free_look?L"1":L"0",path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"CombatOriginalView",values_.combat_view_mode!=0?L"1":L"0",path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"CombatViewMode",std::to_wstring(values_.combat_view_mode).c_str(),path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"FPHeadbobStrength",std::to_wstring(values_.fp_headbob_strength).c_str(),path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"FPListenerAtEye",values_.fp_listener_at_eye?L"1":L"0",path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"FPPaniniStrength",std::to_wstring(values_.fp_panini_strength).c_str(),path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"EnableFirstPerson",values_.enable_first_person?L"1":L"0",path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"EnableShoulder",values_.enable_shoulder?L"1":L"0",path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"HudShortcuts",values_.hud_shortcuts?L"1":L"0",path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"HudRevealKey",std::to_wstring(values_.hud_reveal_key).c_str(),path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"HudRevealModifiers",std::to_wstring(values_.hud_reveal_modifiers).c_str(),path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"HudHideKey",std::to_wstring(values_.hud_hide_key).c_str(),path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"HudHideModifiers",std::to_wstring(values_.hud_hide_modifiers).c_str(),path_.c_str()) &&
            WritePrivateProfileStringW(L"FirstPerson",L"DefaultsVersion",L"4",path_.c_str());
    }
};
inline Store store;

struct DiagnosticsSnapshot {
    // Same states as the two diagnostic panels: blocked, awaiting evidence, observed, off.
    int camera{1},mask{3},action{1};
    std::string base_code{"WAITING_FOR_MAIN_VIEW"},action_code{"WAITING_FOR_MOVEMENT"};
    bool facing_ok{};
    bool facing_waiting{true};
    bool facing_disabled{};
    std::string facing_stage{"WAITING_FOR_MANAGED_ROTATION"};
    std::string facing_error;
    uint64_t facing_exceptions{};
    bool view_ok{};
    bool view_waiting{true};
    bool view_disabled{};
    std::string view_stage{"WAITING_FOR_VERIFIED_RUNTIME"};
    std::string view_error;
    std::string view_caps;
    uint64_t view_exceptions{};
    bool hud_ok{};
    bool hud_waiting{true};
    bool hud_disabled{};
    std::string hud_stage{"WAITING_FOR_VERIFIED_RUNTIME"};
    std::string hud_error;
    bool idle_comp_active{};
    bool attack_comp_active{};
    bool env_active{};
    std::string profile{"UNVERIFIED"};
    uint64_t revision{};
    const char* mask_detail()const{
        return mask==3?"MASK_OFF":mask==2?"MASK_APPLIED":mask==1?"MASK_WAIT":"MASK_MISSING";
    }
    int blocked_count() const {
        int n = 0;
        if (!camera) ++n;
        if (!mask) ++n;
        if (!facing_disabled && !facing_ok && !facing_waiting) ++n;
        if (!view_disabled && !view_ok && !view_waiting) ++n;
        if (!hud_disabled && !hud_ok && !hud_waiting) ++n;
        if (!action) ++n;
        return n;
    }
    bool any_waiting() const {
        return camera==1 || mask==1 || action==1 || (!facing_disabled && facing_waiting) || (!view_disabled && view_waiting) || (!hud_disabled && hud_waiting);
    }
};

class DiagnosticsStore {
    mutable std::mutex mutex_;
    DiagnosticsSnapshot snap_;
    uint64_t last_frame_{},last_movement_{},last_hud_{},missing_mask_since_{};
    uintptr_t mask_mesh_{},mask_asset_{};
    bool stale(uint64_t now)const{return last_frame_&&now>last_frame_+2500&&snap_.camera!=3;}
public:
    std::atomic<uint64_t> facing_write{},view_write{};
    DiagnosticsSnapshot get() const {
        std::scoped_lock lock(mutex_);
        auto result=snap_;
        const auto now=GetTickCount64();
        if(result.facing_ok){
            const auto tick=facing_write.load();
            result.facing_ok=tick&&now<=tick+5000;result.facing_waiting=!result.facing_ok;
            result.facing_stage=result.facing_ok?"BODY_ROTATION_WRITTEN":"WAITING_FOR_BODY_ROTATION";
        }
        if(result.view_ok){
            const auto tick=view_write.load();
            result.view_ok=tick&&now<=tick+5000;result.view_waiting=!result.view_ok;
            result.view_caps=result.view_ok?"VIEW_WRITTEN":"WAITING_FOR_VIEW_WRITE";
        }
        if(result.hud_ok&&now>last_hud_+3000){
            result.hud_ok=false;result.hud_waiting=true;result.hud_stage="WAITING_FOR_HUD_TICK";
        }
        if(result.action!=3&&now>last_movement_+2500){
            result.action=1;result.action_code="WAITING_FOR_MOVEMENT";
        }
        if(stale(now)&&result.camera!=0){
            result.camera=1;result.base_code="NO_RECENT_MAIN_VIEW";
            if(result.mask!=3)result.mask=1;
            result.action=1;result.action_code="WAITING_FOR_MOVEMENT";
        }
        return result;
    }
    uint64_t revision() const { std::scoped_lock lock(mutex_); const auto now=GetTickCount64();
        return 32*snap_.revision+16*(now>last_hud_+3000)+8*(now>last_movement_+2500)+4*stale(now)+2*(now<=facing_write.load()+5000)+(now<=view_write.load()+5000); }
    void frame(uint64_t now,int mode,bool written,bool fallback,bool transition,const char* reason,
               bool mask_requested,bool masked,uintptr_t mesh,uintptr_t asset){
        std::scoped_lock lock(mutex_);
        const bool requested=mode>=3&&mode<=5;
        const int camera=!requested?3:transition||fallback?1:written?2:
            (std::string_view(reason).find("FAILED")!=std::string_view::npos||std::string_view(reason).find("UNVERIFIED")!=std::string_view::npos?0:1);
        const char* code=!requested?"ORIGINAL_VIEW":transition?"TRANSITION":fallback?"STOCK_FALLBACK":
            written?(mode==3?"FIRST_PERSON_WRITTEN":"SHOULDER_WRITTEN"):reason;
        if(mesh!=mask_mesh_||asset!=mask_asset_||!mask_requested||masked||now>last_frame_+2500)
            missing_mask_since_=0;
        mask_mesh_=mesh;mask_asset_=asset;last_frame_=now;
        if(mask_requested&&!masked&&!missing_mask_since_)missing_mask_since_=now;
        const int mask=!mask_requested?3:masked?2:now>=missing_mask_since_+1500?0:1;
        if(snap_.camera!=camera||snap_.mask!=mask||snap_.base_code!=code){
            snap_.camera=camera;snap_.mask=mask;snap_.base_code=code;++snap_.revision;
        }
        if(!requested&&snap_.action!=3){snap_.action=3;snap_.action_code="ORIGINAL_VIEW";++snap_.revision;}
    }
    void set_facing(bool ok, bool waiting, const std::string& stage, const std::string& err, const std::string& profile, uint64_t ex, bool disabled = false) {
        std::scoped_lock lock(mutex_);
        if (snap_.facing_ok == ok && snap_.facing_waiting == waiting && snap_.facing_disabled == disabled && snap_.facing_stage == stage &&
            snap_.facing_error == err && snap_.profile == profile && snap_.facing_exceptions == ex) return;
        if(!ok)facing_write=0;
        snap_.facing_ok = ok; snap_.facing_waiting = waiting; snap_.facing_disabled = disabled; snap_.facing_stage = stage;
        snap_.facing_error = err; snap_.profile = profile; snap_.facing_exceptions = ex;
        ++snap_.revision;
    }
    void set_view(bool ok, bool waiting, const std::string& stage, const std::string& err, const std::string& caps, uint64_t ex, bool disabled = false) {
        std::scoped_lock lock(mutex_);
        if (snap_.view_ok == ok && snap_.view_waiting == waiting && snap_.view_disabled == disabled && snap_.view_stage == stage &&
            snap_.view_error == err && snap_.view_caps == caps && snap_.view_exceptions == ex) return;
        if(!ok)view_write=0;
        snap_.view_ok = ok; snap_.view_waiting = waiting; snap_.view_disabled = disabled; snap_.view_stage = stage;
        snap_.view_error = err; snap_.view_caps = caps; snap_.view_exceptions = ex;
        ++snap_.revision;
    }
    void set_hud(bool ok, bool waiting, const std::string& stage, const std::string& err, bool disabled = false) {
        std::scoped_lock lock(mutex_);
        if(ok)last_hud_=GetTickCount64();
        if (snap_.hud_ok == ok && snap_.hud_waiting == waiting && snap_.hud_disabled == disabled && snap_.hud_stage == stage && snap_.hud_error == err) return;
        snap_.hud_ok = ok; snap_.hud_waiting = waiting; snap_.hud_disabled = disabled; snap_.hud_stage = stage; snap_.hud_error = err;
        ++snap_.revision;
    }
    void set_action(int state,const char* code,bool idle_active, bool attack_active, bool env_active) {
        std::scoped_lock lock(mutex_);
        last_movement_=GetTickCount64();
        if (snap_.action == state && snap_.action_code==code && snap_.idle_comp_active == idle_active &&
            snap_.attack_comp_active == attack_active && snap_.env_active == env_active) return;
        snap_.action=state;snap_.action_code=code; snap_.idle_comp_active = idle_active;
        snap_.attack_comp_active = attack_active; snap_.env_active = env_active;
        ++snap_.revision;
    }
};
inline DiagnosticsStore diagnostics;

inline std::array<float,3> bounded_reference(std::array<float,3> value,const std::array<float,3>& head,float limit=16.0f) {
    float length2{};for(size_t i=0;i<3;++i)length2+=(value[i]-head[i])*(value[i]-head[i]);
    if(length2>limit*limit){const float scale=limit/std::sqrt(length2);
        for(size_t i=0;i<3;++i)value[i]=head[i]+(value[i]-head[i])*scale;}
    return value;
}

// Filter animation in the current mesh frame; actor translation and turning remain immediate.
class Sway {
    std::array<float,3> slow_{};
    uintptr_t actor_{},mesh_{},asset_{};
    uint64_t generation_{},tick_{};
    bool valid_{};
public:
    void reset(){valid_=false;}
    std::array<float,3> apply(const std::array<float,3>& head,const std::array<float,3>& root,
        uintptr_t actor,uintptr_t mesh,uintptr_t asset,uint64_t generation,uint64_t now,int percent,
        const wuwa_head_rotation::Quat& frame=wuwa_head_rotation::Quat{0,0,0,1}) {
        std::array<float,3> offset{},out=head;
        wuwa_eye::Transform orientation;orientation.rotation=frame;
        if(!wuwa_eye::valid(orientation)){reset();return head;}
        for(size_t i=0;i<3;++i){offset[i]=head[i]-root[i];if(!std::isfinite(offset[i])){reset();return head;}}
        offset=wuwa_head_rotation::rotate(wuwa_head_rotation::inverse(frame),offset);
        float jump{};for(size_t i=0;i<3;++i)jump+=(offset[i]-slow_[i])*(offset[i]-slow_[i]);
        if(!valid_||actor_!=actor||mesh_!=mesh||asset_!=asset||generation_!=generation||now<tick_||now-tick_>250||jump>64*64){
            slow_=offset;valid_=true;
        }else{
            const float alpha=-std::expm1(-static_cast<float>(now-tick_)/180.0f);
            for(size_t i=0;i<3;++i)slow_[i]+=alpha*(offset[i]-slow_[i]);
        }
        actor_=actor;mesh_=mesh;asset_=asset;generation_=generation;tick_=now;
        const float amount=1-static_cast<float>(std::clamp(percent,0,100))/100;
        std::array<float,3> correction{};float length2{};
        for(size_t i=0;i<3;++i){correction[i]=(slow_[i]-offset[i])*amount;length2+=correction[i]*correction[i];}
        const float scale=length2>16*16?16/std::sqrt(length2):1;
        const auto world_correction=wuwa_head_rotation::rotate(frame,correction);
        for(size_t i=0;i<3;++i)out[i]+=world_correction[i]*scale;
        return out;
    }
};
}
