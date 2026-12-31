#pragma once
#include "FirstPersonSettings.hpp"
#include "FirstPersonSensory.hpp"
#include "SettingsText.hpp"
#include "PanelCursorControl.hpp"
#include "DeveloperSettings.hpp"
#include "AutoSkinStatus.hpp"
#include "PanelGamepadInput.hpp"
#include "../../../../../reshade-addon/WuWaCameraGdiExtRenderer.hpp"
#include <vector>
#ifdef _MSC_VER
#pragma comment(lib,"gdiplus.lib")
#endif
#include <objbase.h>
#include <objidl.h>
#include <propidl.h>
#include <gdiplus.h>
#include <cstring>

namespace wuwa_gdiplus {
inline bool ensure(){
    static const bool ready=[](){
        Gdiplus::GdiplusStartupInput input;ULONG_PTR token{};
        return Gdiplus::GdiplusStartup(&token,&input,nullptr)==Gdiplus::Ok;
    }();
    return ready;
}
}

namespace wuwa_settings {
class Panel {
    HWND window_{},owner_{},hud_map_window_{},diag_window_{};
    bool dirty_{},recording_{},invalid_binding_{},languages_open_{};
    static constexpr std::array<const wchar_t*,6> languages{L"简体中文",L"English",L"日本語",L"한국어",L"Русский",L"繁體中文"};
    int recording_target_{};
    int hud_map_focus_{0};
    std::array<bool,256> captured_keys_{};
    int drag_{-1},drag_x_{};
    bool moving_{},positioned_{},sensory_open_{},eye_advanced_open_{};
    POINT move_grab_{},owner_offset_{};
    uint64_t last_visual_{};
    int ext_scroll_y_{0},ext_scroll_max_{0};
    RECT ext_scroll_region_{};
    int rounded_w_{},rounded_h_{},rounded_logical_h_{};
    int hud_map_round_w_{},hud_map_round_h_{};
    // I key controller focus by role instead of index, so rows that appear or
    // disappear after a toggle never shift the current selection.
    enum class FocusId {
        none,LanguageButton,Language0,Language1,Language2,Language3,Language4,Language5,
        HudEnabled,HudAlways,HudOutCombat,HudDelayMinus,HudDelayPlus,
        HudScopeNone,HudScopePartial,HudScopeAll,HudScopeCustom,HudMapButton,HudScale,HudShortcuts,UiScaleMinus,UiScalePlus,
        CombatOff,CombatFirstPersonShoulder,CombatFirstPersonOriginal,CombatAllOriginal,
        GamepadCycle,Soaring,SoaringIntensity,Motorcycle,MotorcycleIntensity,
        Mecha,MechaIntensity,Diagnostics,
        FirstPersonEnabled,FirstPersonSensory,DofEnabled,DofStrength,Headbob,ListenerAtEye,Panini,PaniniStrength,
        DotCrosshair,HideHead,HideHair,EyeLow,EyeMiddle,EyeHigh,EyeAdvanced,
        EyeForward,EyeVertical,BodyOff,BodyLimits,BodyFollow,
        Fov,Shake,IdleTurnSpeed,ViewStable,ViewFollow,ViewFull,
        ActionCompensation,AttackCompensation,FollowStability,FaceMotion,
        ShoulderEnabled,ShoulderLeft,ShoulderCenter,ShoulderRight,
        ShoulderDistance,ShoulderHeight,ShoulderPosition,ShoulderFov,ShoulderFovDefault,
        ShoulderActionCamera,ShoulderQuickAdjust,ShoulderIdleCinema,ShoulderIdleMinus,ShoulderIdlePlus,
        CycleDefault,SettingsDefault,ResetPage
    };
    struct FocusTarget { FocusId id; RECT rect; POINT hit; int drag; };
    FocusId focus_id_{FocusId::none};
    POINT focus_center_{};
    int focus_page_{-1};
    bool focus_active_{};
    WORD pad_buttons_{},pad_dirs_{};
    uint64_t pad_next_repeat_{},pad_dir_start_{};
#ifdef WUWA_DEVELOPER
    int developer_page_{};bool developer_dirty_{};
#endif
    static constexpr wchar_t class_name[]=L"WuWaFirstPersonSettingsV2";
    static constexpr wchar_t hud_map_class[]=L"WuWaHudLayoutMapV1";
    static constexpr wchar_t diag_class[]=L"WuWaDiagnosticsPopupV1";
    static constexpr int diag_width=540,diag_height=570;
    static constexpr int close_left=396;
    static constexpr int module_offset=64,eye_adv_bar=38;
    static constexpr int idle_turn_slider_y=500+module_offset+eye_adv_bar,idle_turn_drag=10;
    static bool idle_turn_slider_enabled(const Values& v){return v.enable_first_person&&(v.hide_head||v.body_follow_camera)&&v.body_follow_mode==0;}
    static void label(HDC dc,int x,int y,const wchar_t* value){TextOutW(dc,x,y,value,static_cast<int>(std::wcslen(value)));}
    static bool contains(const RECT& r,int x,int y){return x>=r.left&&x<=r.right&&y>=r.top&&y<=r.bottom;}
    static int custom_hidden_count(const Values& v){
        int n=v.plot_clean_ui?1:0;for(int i=0;i<8;++i)if(v.hud_custom_mask&(1<<i))++n;return n;
    }
    struct HudLayout {
        int mode,items,scale,combat;
        int motion,soar_row,soar_sub,motor_row,motor_sub,mecha_row,mecha_sub,motion_bottom;
        int diag,page_bottom;
        int shortcut,reveal_row,hide_row,shortcut_hint;
    };
    static HudLayout hud_layout(const Values& v){
        const int mode=(v.hud_auto_hide?342:298)+110;
        const int scale=mode+(v.hud_hide_mode==3?112:88);
        const int shortcut=scale+52;
        const int reveal_row=shortcut+32;
        const int hide_row=reveal_row+40;
        const int shortcut_hint=hide_row+40;
        const int shortcut_bottom=v.hud_shortcuts?shortcut_hint+84:shortcut+26;
        const int combat=shortcut_bottom+16;
        const int motion=combat+220;
        const int soar_row=motion+12;
        const int soar_sub=soar_row+30;
        const int motor_row=v.soaring_camera?(soar_sub+54):(soar_row+34);
        const int motor_sub=motor_row+30;
        const int mecha_row=v.motorcycle_camera?(motor_sub+54):(motor_row+34);
        const int mecha_sub=mecha_row+30;
        const int motion_bottom=v.mecha_camera?(mecha_sub+56):(mecha_row+34);
        const int diag=motion_bottom+10;
        const int page_bottom=diag+64+188;
        return {mode,mode+52,scale,combat,motion,soar_row,soar_sub,motor_row,motor_sub,mecha_row,mecha_sub,motion_bottom,diag,page_bottom,shortcut,reveal_row,hide_row,shortcut_hint};
    }
    static bool ensure_gdiplus(){return wuwa_gdiplus::ensure();}
    static void rounded_path(const RECT& r,int radius,Gdiplus::GraphicsPath& path){
        const float l=static_cast<float>(r.left),t=static_cast<float>(r.top),w=static_cast<float>(r.right-r.left),h=static_cast<float>(r.bottom-r.top);
        const float d=static_cast<float>(radius);
        if(d<=0.1f){path.AddRectangle(Gdiplus::RectF(l,t,w,h));return;}
        path.AddArc(l,t,d,d,180.0f,90.0f);
        path.AddArc(l+w-d,t,d,d,270.0f,90.0f);
        path.AddArc(l+w-d,t+h-d,d,d,0.0f,90.0f);
        path.AddArc(l,t+h-d,d,d,90.0f,90.0f);
        path.CloseFigure();
    }
    static void round_box(HDC dc,const RECT& r,int radius,COLORREF fill,COLORREF border,int border_width=1,bool dashed=false){
        if(r.right<=r.left||r.bottom<=r.top)return;
        if(ensure_gdiplus()){
            Gdiplus::Graphics g(dc);
            g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
            Gdiplus::GraphicsPath path(Gdiplus::FillModeAlternate);rounded_path(r,radius,path);
            Gdiplus::SolidBrush brush(Gdiplus::Color(255,GetRValue(fill),GetGValue(fill),GetBValue(fill)));
            g.FillPath(&brush,&path);
            if(border_width>0){
                Gdiplus::Pen pen(Gdiplus::Color(255,GetRValue(border),GetGValue(border),GetBValue(border)),static_cast<float>(border_width));
                pen.SetLineJoin(Gdiplus::LineJoinRound);
                if(dashed){pen.SetDashStyle(Gdiplus::DashStyleDot);pen.SetDashCap(Gdiplus::DashCapRound);}
                g.DrawPath(&pen,&path);
            }
            return;
        }
        const auto brush=CreateSolidBrush(fill);const auto pen=CreatePen(dashed?PS_DOT:PS_SOLID,border_width,border);
        const auto old_brush=SelectObject(dc,brush),old_pen=SelectObject(dc,pen);
        RoundRect(dc,r.left,r.top,r.right,r.bottom,radius,radius);
        SelectObject(dc,old_brush);SelectObject(dc,old_pen);DeleteObject(brush);DeleteObject(pen);
    }
    static void round_outline(HDC dc,const RECT& r,int radius,COLORREF border,float stroke_width=2.0f){
        if(r.right<=r.left||r.bottom<=r.top)return;
        if(!ensure_gdiplus()){
            const auto pen=CreatePen(PS_SOLID,1,border);const auto old_pen=SelectObject(dc,pen),old_brush=SelectObject(dc,GetStockObject(NULL_BRUSH));
            RoundRect(dc,r.left,r.top,r.right,r.bottom,radius,radius);
            SelectObject(dc,old_brush);SelectObject(dc,old_pen);DeleteObject(pen);return;
        }
        Gdiplus::Graphics g(dc);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
        Gdiplus::GraphicsPath path(Gdiplus::FillModeAlternate);rounded_path(r,radius,path);
        Gdiplus::Pen pen(Gdiplus::Color(255,GetRValue(border),GetGValue(border),GetBValue(border)),stroke_width);
        pen.SetLineJoin(Gdiplus::LineJoinRound);
        g.DrawPath(&pen,&path);
    }
    static void ellipse_box(HDC dc,int x,int y,int w,int h,COLORREF fill,COLORREF border,int border_width=1){
        if(w<=0||h<=0)return;
        if(ensure_gdiplus()){
            Gdiplus::Graphics g(dc);
            g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
            Gdiplus::SolidBrush brush(Gdiplus::Color(255,GetRValue(fill),GetGValue(fill),GetBValue(fill)));
            g.FillEllipse(&brush,static_cast<float>(x),static_cast<float>(y),static_cast<float>(w),static_cast<float>(h));
            if(border_width>0){
                Gdiplus::Pen pen(Gdiplus::Color(255,GetRValue(border),GetGValue(border),GetBValue(border)),static_cast<float>(border_width));
                g.DrawEllipse(&pen,static_cast<float>(x),static_cast<float>(y),static_cast<float>(w),static_cast<float>(h));
            }
            return;
        }
        const auto brush=CreateSolidBrush(fill);const auto pen=CreatePen(PS_SOLID,border_width,border);
        const auto old_brush=SelectObject(dc,brush),old_pen=SelectObject(dc,pen);
        Ellipse(dc,x,y,x+w,y+h);
        SelectObject(dc,old_brush);SelectObject(dc,old_pen);DeleteObject(brush);DeleteObject(pen);
    }
    static void ellipse_outline(HDC dc,int x,int y,int w,int h,COLORREF border,float stroke_width=1.0f){
        if(w<=0||h<=0)return;
        if(ensure_gdiplus()){
            Gdiplus::Graphics g(dc);
            g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
            Gdiplus::Pen pen(Gdiplus::Color(255,GetRValue(border),GetGValue(border),GetBValue(border)),stroke_width);
            g.DrawEllipse(&pen,static_cast<float>(x),static_cast<float>(y),static_cast<float>(w),static_cast<float>(h));
            return;
        }
        const auto pen=CreatePen(PS_SOLID,1,border);const auto old_pen=SelectObject(dc,pen),old_brush=SelectObject(dc,GetStockObject(NULL_BRUSH));
        Ellipse(dc,x,y,x+w,y+h);
        SelectObject(dc,old_brush);SelectObject(dc,old_pen);DeleteObject(pen);
    }
    static void card_box(HDC dc,const RECT& r){round_box(dc,r,16,RGB(24,32,45),RGB(43,57,76),1);}
    static void checkbox(HDC dc,int x,int y,bool checked,bool enabled=true){
        const RECT box{x,y+2,x+18,y+20};
        const COLORREF fill=!enabled?RGB(25,32,43):checked?RGB(74,181,207):RGB(28,37,51);
        const COLORREF border=!enabled?RGB(48,60,77):checked?RGB(125,222,239):RGB(79,98,124);
        round_box(dc,box,8,fill,border,1);
        if(checked){
            const COLORREF color=enabled?RGB(250,253,255):RGB(130,145,162);
            if(ensure_gdiplus()){
                Gdiplus::Graphics g(dc);
                g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
                g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
                Gdiplus::Pen pen(Gdiplus::Color(255,GetRValue(color),GetGValue(color),GetBValue(color)),2.0f);
                pen.SetStartCap(Gdiplus::LineCapRound);pen.SetEndCap(Gdiplus::LineCapRound);pen.SetLineJoin(Gdiplus::LineJoinRound);
                const Gdiplus::PointF points[3]{{static_cast<float>(x+4),static_cast<float>(y+11)},{static_cast<float>(x+8),static_cast<float>(y+15)},{static_cast<float>(x+14),static_cast<float>(y+7)}};
                g.DrawLines(&pen,points,3);
            }else{
                const auto pen=CreatePen(PS_SOLID,2,color);
                const auto old_pen=SelectObject(dc,pen);
                MoveToEx(dc,x+4,y+11,nullptr);LineTo(dc,x+8,y+15);LineTo(dc,x+14,y+7);
                SelectObject(dc,old_pen);DeleteObject(pen);
            }
        }
    }
    static void checkbox_row(HDC dc,int x,int y,const wchar_t* text,bool checked,bool enabled=true){
        checkbox(dc,x,y,checked,enabled);
        SetTextColor(dc,enabled?RGB(232,239,246):RGB(112,128,146));
        label(dc,x+28,y,text);
        SetTextColor(dc,RGB(232,239,246));
    }
    static void button(HDC dc,RECT r,const wchar_t* text,bool selected=false,bool enabled=true,bool radio=false){
        const COLORREF fill=!enabled?RGB(25,32,43):selected?RGB(29,66,85):RGB(33,43,58);
        const COLORREF border=!enabled?RGB(46,58,74):selected?RGB(103,210,226):RGB(60,76,98);
        round_box(dc,r,12,fill,border,selected&&enabled?2:1);
        if(radio){
            const int cx=r.left+20,cy=(r.top+r.bottom)/2;
            const COLORREF ring_color=!enabled?RGB(76,90,108):selected?RGB(103,210,226):RGB(112,132,158);
            if(ensure_gdiplus()){
                Gdiplus::Graphics g(dc);
                g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
                g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
                Gdiplus::Pen ring(Gdiplus::Color(255,GetRValue(ring_color),GetGValue(ring_color),GetBValue(ring_color)),2.0f);
                g.DrawEllipse(&ring,static_cast<float>(cx-7),static_cast<float>(cy-7),15.0f,15.0f);
                if(selected){
                    const COLORREF dot_color=!enabled?RGB(106,122,140):RGB(103,210,226);
                    Gdiplus::SolidBrush dot(Gdiplus::Color(255,GetRValue(dot_color),GetGValue(dot_color),GetBValue(dot_color)));
                    g.FillEllipse(&dot,static_cast<float>(cx-3),static_cast<float>(cy-3),7.0f,7.0f);
                }
            }else{
                const auto ring=CreatePen(PS_SOLID,2,ring_color);
                const auto old_pen=SelectObject(dc,ring),old_brush=SelectObject(dc,GetStockObject(NULL_BRUSH));
                Ellipse(dc,cx-7,cy-7,cx+8,cy+8);
                SelectObject(dc,old_brush);SelectObject(dc,old_pen);DeleteObject(ring);
                if(selected){
                    const auto dot=CreateSolidBrush(!enabled?RGB(106,122,140):RGB(103,210,226));
                    const auto old_brush2=SelectObject(dc,dot),old_pen2=SelectObject(dc,GetStockObject(NULL_PEN));
                    Ellipse(dc,cx-3,cy-3,cx+4,cy+4);
                    SelectObject(dc,old_pen2);SelectObject(dc,old_brush2);DeleteObject(dot);
                }
            }
            r.left+=22;
        }
        SetTextColor(dc,enabled?RGB(232,239,246):RGB(112,128,146));
        DrawTextW(dc,text,-1,&r,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
        SetTextColor(dc,RGB(232,239,246));
    }
    static void slider(HDC dc,int y,int amount,bool enabled=true){
        amount=std::clamp(amount,0,100);
        const COLORREF accent=enabled?RGB(103,210,226):RGB(80,96,116);
        round_box(dc,{36,y-4,484,y+5},9,RGB(44,56,73),RGB(56,72,93),1);
        const int x=36+448*amount/100;
        if(amount>0){RECT fill{36,y-4,(std::max)(36+9,x),y+5};round_box(dc,fill,9,accent,accent,1);}
        if(ensure_gdiplus()){
            Gdiplus::Graphics g(dc);
            g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
            Gdiplus::SolidBrush shadow(Gdiplus::Color(255,20,28,39));
            g.FillEllipse(&shadow,static_cast<float>(x-8),static_cast<float>(y-5),16.0f,16.0f);
            const COLORREF knob_color=enabled?RGB(240,247,252):RGB(137,151,168);
            Gdiplus::SolidBrush knob(Gdiplus::Color(255,GetRValue(knob_color),GetGValue(knob_color),GetBValue(knob_color)));
            Gdiplus::Pen ring(Gdiplus::Color(255,GetRValue(accent),GetGValue(accent),GetBValue(accent)),2.0f);
            g.FillEllipse(&knob,static_cast<float>(x-7),static_cast<float>(y-7),15.0f,15.0f);
            g.DrawEllipse(&ring,static_cast<float>(x-7),static_cast<float>(y-7),15.0f,15.0f);
        }else{
            const auto shadow=CreateSolidBrush(RGB(20,28,39));
            const auto old_shadow=SelectObject(dc,shadow),old_shadow_pen=SelectObject(dc,GetStockObject(NULL_PEN));
            Ellipse(dc,x-8,y-5,x+9,y+11);
            SelectObject(dc,old_shadow_pen);SelectObject(dc,old_shadow);DeleteObject(shadow);
            const auto knob=CreateSolidBrush(enabled?RGB(240,247,252):RGB(137,151,168));
            const auto ring=CreatePen(PS_SOLID,2,accent);
            const auto old_knob=SelectObject(dc,knob),old_ring=SelectObject(dc,ring);
            Ellipse(dc,x-7,y-7,x+8,y+8);
            SelectObject(dc,old_knob);SelectObject(dc,old_ring);DeleteObject(knob);DeleteObject(ring);
        }
    }
public:
    enum class Page { first_person,shoulder,general,extension
#ifdef WUWA_DEVELOPER
        ,developer
#endif
    };
    static constexpr int width=520,height=966+module_offset+eye_adv_bar;
    static constexpr RECT sensory_button{274,123,486,163};
    static constexpr int sensory_top=216;
    static constexpr int sensory_bottom=sensory_top+260;
    static constexpr int hud_map_width=760,hud_map_height=476;
    static const wchar_t* language_name(int language){return languages[std::clamp(language,0,5)];}
    static void reset_page(Values& v,Page page){
        Values defaults{};
        if(page==Page::shoulder){
            if(v.editing_mecha){
                defaults.shoulder_distance_cm=130;defaults.shoulder_height_tenths_cm=100;defaults.shoulder_lateral_cm=35;
            }
            v.enable_shoulder=defaults.enable_shoulder;
            v.shoulder_right=defaults.shoulder_right;v.shoulder_center=defaults.shoulder_center;v.shoulder_lateral_cm=defaults.shoulder_lateral_cm;
            v.shoulder_height_tenths_cm=defaults.shoulder_height_tenths_cm;v.shoulder_distance_cm=defaults.shoulder_distance_cm;
            v.shoulder_dynamic_fov=defaults.shoulder_dynamic_fov;v.shoulder_action_camera=defaults.shoulder_action_camera;
            v.shoulder_quick_adjust=defaults.shoulder_quick_adjust;v.shoulder_fov=defaults.shoulder_fov;
            v.shoulder_idle_cinema=defaults.shoulder_idle_cinema;v.shoulder_idle_delay_s=defaults.shoulder_idle_delay_s;
        }else if(page==Page::general){
            v.combat_original=defaults.combat_original;v.combat_view_mode=defaults.combat_view_mode;v.gamepad_cycle_view=defaults.gamepad_cycle_view;v.immersive_hud=defaults.immersive_hud;
            v.hud_auto_hide=defaults.hud_auto_hide;v.hud_hide_delay=defaults.hud_hide_delay;v.hud_scale=defaults.hud_scale;
            v.plot_clean_ui=defaults.plot_clean_ui;v.hud_hide_mode=defaults.hud_hide_mode;v.hud_hide_guidance=defaults.hud_hide_guidance;v.hud_custom_mask=defaults.hud_custom_mask;
            v.flight_dynamic_chase=defaults.flight_dynamic_chase;
            v.soaring_camera=defaults.soaring_camera;v.soaring_intensity=defaults.soaring_intensity;v.soaring_takeoff_shot=defaults.soaring_takeoff_shot;
            v.motorcycle_camera=defaults.motorcycle_camera;v.motorcycle_intensity=defaults.motorcycle_intensity;v.motorcycle_auto_follow=defaults.motorcycle_auto_follow;
            v.mecha_camera=defaults.mecha_camera;v.mecha_intensity=defaults.mecha_intensity;
            v.hud_shortcuts=defaults.hud_shortcuts;v.hud_reveal_key=defaults.hud_reveal_key;v.hud_reveal_modifiers=defaults.hud_reveal_modifiers;
            v.hud_hide_key=defaults.hud_hide_key;v.hud_hide_modifiers=defaults.hud_hide_modifiers;
            v.ui_scale_percent=defaults.ui_scale_percent;
        }else if(page==Page::first_person){
            v.enable_first_person=defaults.enable_first_person;
            v.fov=100;v.shake=100;v.hide_head=true;v.body_follow_camera=true;v.body_follow_mode=0;v.character_facing_view=true;
            v.follow_character=false;v.full_head_rotation=false;v.follow_head_position=false;v.eye_height=1;v.eye_custom_offset=false;v.eye_forward_tenths_cm=0;v.eye_vertical_tenths_cm=0;v.hide_hair=false;v.dot_crosshair=false;
            v.follow_stability=100;v.face_motion=100;v.idle_turn_speed_dps=defaults.idle_turn_speed_dps;
            v.action_compensation=defaults.action_compensation;v.attack_compensation=defaults.attack_compensation;v.first_person_dynamics=defaults.first_person_dynamics;
            v.fp_autofocus_dof_enabled=false;
            v.fp_autofocus_dof_strength=defaults.fp_autofocus_dof_strength;
            v.fp_headbob_strength=defaults.fp_headbob_strength;
            v.fp_listener_at_eye=false;
            v.fp_panini_strength=defaults.fp_panini_strength;
            wuwa_fp_sensory::panini_state=wuwa_fp_sensory::PaniniState::off;
            recenter_requests.store(1);store.restart_body_follow();
        }
    }
    static RECT hud_map_item_rect(int index){
        switch(index){
        case 0:return {36,72,186,152};   // Minimap (top-left)
        case 1:return {36,168,186,256};  // Quests (mid-left)
        case 2:return {36,326,186,444};  // Party wheel (bottom-left, MOD HUD layout)
        case 3:return {236,384,432,444}; // Role info / HP bar (bottom-center)
        case 4:return {554,344,724,444}; // Skills (bottom-right)
        case 5:return {588,72,724,122};  // Ping / latency (top-right)
        case 6:return {280,108,480,166}; // World quest markers (upper-center)
        case 7:return {250,296,510,356}; // Dialogue box (lower-center)
        case 8:return {444,376,544,444}; // Stamina bar: character yellow + vehicle green (right of HP)
        default:return {};
        }
    }
    static void draw_hud_map(HDC dc,int focus){
        using Id=wuwa_settings_text::Id;
        const auto v=store.get();
        const auto tr=[&](Id id){return wuwa_settings_text::get(id,v.language);};
        RECT area{0,0,hud_map_width,hud_map_height};
        const auto bg=CreateSolidBrush(RGB(21,27,36));FillRect(dc,&area,bg);DeleteObject(bg);
        round_outline(dc,{1,1,hud_map_width-1,hud_map_height-1},18,RGB(160,177,196),1.0f);
        SetBkMode(dc,TRANSPARENT);
        constexpr std::array<const wchar_t*,6> fonts{L"Microsoft YaHei UI",L"Segoe UI",L"Yu Gothic UI",L"Malgun Gothic",L"Segoe UI",L"Microsoft JhengHei UI"};
        const auto face=fonts[v.language];
        const auto title_font=CreateFontW(-18,0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,face);
        const auto body_font=CreateFontW(-15,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,face);
        const auto small_font=CreateFontW(-13,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,face);
        const auto prior=SelectObject(dc,title_font?title_font:GetStockObject(DEFAULT_GUI_FONT));
        SetTextColor(dc,RGB(239,245,250));label(dc,22,16,tr(Id::hud_map_title));
        SelectObject(dc,small_font?small_font:GetStockObject(DEFAULT_GUI_FONT));
        SetTextColor(dc,RGB(149,169,189));
        RECT legend{380,18,656,38};DrawTextW(dc,tr(Id::hud_map_legend),-1,&legend,DT_RIGHT|DT_VCENTER|DT_SINGLELINE);
        SetTextColor(dc,RGB(180,196,214));
        RECT close_r{670,12,742,40};DrawTextW(dc,tr(Id::close),-1,&close_r,DT_RIGHT|DT_VCENTER|DT_SINGLELINE);
        // 16:9 virtual game screen (720 x 405).
        round_box(dc,{20,56,740,461},12,RGB(15,20,28),RGB(75,92,112),1);
        // Center character silhouette anchor.
        ellipse_box(dc,380-16,204,32,32,RGB(28,37,49),RGB(44,56,72),1);
        round_box(dc,{380-28,240,380+28,274},16,RGB(28,37,49),RGB(44,56,72),1);
        SelectObject(dc,body_font?body_font:GetStockObject(DEFAULT_GUI_FONT));
        const std::array<Id,9> parts{Id::hud_minimap,Id::hud_quest,Id::hud_party,Id::hud_role,Id::hud_skills,Id::hud_ping,Id::hud_markers,Id::hud_dialogue,Id::hud_stamina};
        for(int i=0;i<9;++i){
            const bool hidden=i==7?v.plot_clean_ui:i==8?(v.hud_custom_mask&128)!=0:(v.hud_custom_mask&(1<<i))!=0;
            const RECT box=hud_map_item_rect(i);
            const bool highlighted=v.immersive_hud&&hidden;
            round_box(dc,box,8,highlighted?RGB(34,65,83):RGB(26,33,44),
                highlighted?RGB(101,205,220):RGB(78,94,114),1,!highlighted);
            if(i==2){
                // Subtle wheel circle hint inside bottom-left party wheel card.
                const int wcx=(box.left+box.right)/2,wcy=(box.top+box.bottom)/2;
                ellipse_outline(dc,wcx-34,wcy-34,68,68,highlighted?RGB(64,132,148):RGB(48,60,76),1.0f);
            }else if(i==8){
                // Yellow (character) + green (vehicle) stamina bar accents.
                const RECT yel{box.left+14,box.bottom-14,(box.left+box.right)/2-3,box.bottom-8};
                const RECT grn{(box.left+box.right)/2+3,box.bottom-14,box.right-14,box.bottom-8};
                round_box(dc,yel,2,RGB(235,196,78),RGB(235,196,78),1);
                round_box(dc,grn,2,RGB(92,208,132),RGB(92,208,132),1);
            }
            if(hidden){
                const COLORREF dot_color=v.immersive_hud?RGB(101,205,220):RGB(117,133,150);
                ellipse_box(dc,box.right-14,box.top+7,8,8,dot_color,dot_color,0);
            }
            RECT tr_box{box.left+6,box.top+4,box.right-6,i==8?box.bottom-18:box.bottom-4};
            SetTextColor(dc,!v.immersive_hud?RGB(104,118,134):hidden?RGB(238,245,252):RGB(156,173,192));
            DrawTextW(dc,tr(parts[i]),-1,&tr_box,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
        }
        if(focus>=0&&focus<9){
            RECT ring=hud_map_item_rect(focus);InflateRect(&ring,3,3);
            round_outline(dc,ring,11,RGB(101,205,220),2.0f);
        }
        SelectObject(dc,prior);
        if(title_font)DeleteObject(title_font);if(body_font)DeleteObject(body_font);if(small_font)DeleteObject(small_font);
    }
    static int eye_advanced_offset(const Values& v,bool sensory_open,bool eye_advanced_open){
        return (v.enable_first_person&&v.hide_head&&!sensory_open&&eye_advanced_open)?104:0;
    }
    // The footer keeps the navigation hint, binding feedback and reset action.
    static constexpr int footer_height=128;
    static constexpr int settings_key_y=212,ui_scale_y=176,settings_hint_y=252;
    static constexpr int combat_key_y=34,combat_options_y=78,combat_help_y=120,combat_gamepad_y=148,combat_hint_y=176,combat_bottom=210;
    static int page_height(Page page,bool sensory_open=false,bool eye_advanced_open=false){
        if(page==Page::extension)return 744;
        if(page==Page::general)return hud_layout(store.get()).page_bottom-174+footer_height;
        return (page==Page::first_person?(height+eye_advanced_offset(store.get(),sensory_open,eye_advanced_open)):(964+module_offset))-174+footer_height;
    }
    static const wchar_t* camera_module_title(int lang){
        constexpr std::array<const wchar_t*,6> titles{L"鸣潮相机",L"WuWaCamera",L"鳴潮カメラ",L"명조 카메라",L"Камера WuWa",L"鳴潮相機"};
        return titles[static_cast<size_t>(std::clamp(lang,0,5))];
    }
    static constexpr std::array<RECT,2> module_rects{{{20,12,182,45},{190,12,352,45}}};
    static constexpr std::array<RECT,3> camera_tab_rects{{{20,58,174,92},{182,58,336,92},{344,58,500,92}}};

    static int navigation_at(const auto& rects,int x,int y){
        for(size_t i=0;i<rects.size();++i)
            if(wuwa_gdi_ext::contains(rects[i],x,y))return static_cast<int>(i);
        return -1;
    }
private:
    Page page_{Page::first_person};
    Page last_camera_page_{Page::first_person};
public:
    // All pages preserve the retained near clip and the other page's settings.
    static void draw(HDC dc,bool recording=false,bool invalid_binding=false,Page page=Page::first_person,int recording_target=0,bool languages_open=false,int developer_page=0,bool diag_open=false,int ext_scroll_y=0,int* out_ext_scroll_max=nullptr,RECT* out_ext_scroll_region=nullptr,bool sensory_open=false,bool eye_advanced_open=false){
        (void)developer_page;
        using Id=wuwa_settings_text::Id;
        const auto v=store.get();
        const bool ps=wuwa_panel_pad::playstation.load();
        sensory_open=sensory_open&&v.enable_first_person;
        const int eye_adv=eye_advanced_offset(v,sensory_open,eye_advanced_open);
        const auto ext_tabs=wuwa_ext_host::registry.snapshot_tabs();
        if(page==Page::extension&&ext_tabs.empty())page=Page::first_person;
        const int canvas_height=page_height(page,sensory_open,eye_advanced_open),controls_footer=canvas_height-footer_height;
        const auto tr=[&](Id id){return wuwa_settings_text::get(id,v.language);};
        RECT area{0,0,width,canvas_height};const auto background=CreateSolidBrush(RGB(15,20,29));
        FillRect(dc,&area,background);DeleteObject(background);SetBkMode(dc,TRANSPARENT);
        round_outline(dc,{1,1,width-1,canvas_height-1},18,RGB(160,177,196),1.0f);
        constexpr std::array<const wchar_t*,6> fonts{L"Microsoft YaHei UI",L"Segoe UI",L"Yu Gothic UI",L"Malgun Gothic",L"Segoe UI",L"Microsoft JhengHei UI"};
        const auto face=fonts[v.language];
        const auto font=CreateFontW(-16,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,
            CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,face);
        const auto heading=CreateFontW(-23,0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,
            CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,face);
        const auto prior=SelectObject(dc,heading?heading:GetStockObject(DEFAULT_GUI_FONT));
#ifndef WUWA_DEVELOPER
        if(!ext_tabs.empty()){
            const auto& et=ext_tabs[0];
            const char* raw_title=et.desc.get_tab_title?et.desc.get_tab_title(et.desc.user_data,static_cast<uint32_t>(std::clamp(v.language,0,5))):nullptr;
            const auto ext_w=wuwa_gdi_ext::utf8_to_wide((raw_title&&raw_title[0])?raw_title:"WuWaLive");
            const wuwa_gdi_ext::PanelFonts ext_fonts(v.language);
            round_box(dc,{14,8,358,49},11,RGB(14,19,27),RGB(47,59,76),1);
            SelectObject(dc,wuwa_gdi_ext::PanelFonts::usable(ext_fonts.module));
            const wchar_t* module_titles[]{camera_module_title(v.language),ext_w.empty()?L"WuWaLive":ext_w.c_str()};
            for(size_t i=0;i<module_rects.size();++i){
                const bool selected=(page==Page::extension)==(i==1);
                button(dc,module_rects[i],module_titles[i],selected);
            }
            wuwa_gdi_ext::fill(dc,{20,52,500,54},RGB(56,76,94));
            SelectObject(dc,font?font:GetStockObject(DEFAULT_GUI_FONT));
            SetTextColor(dc,RGB(140,158,178));label(dc,400,24,tr(Id::close));
            if(page==Page::extension){
                const auto res=wuwa_gdi_ext::render_extension_tab(et,dc,ext_fonts,
                    static_cast<uint32_t>(std::clamp(v.language,0,5)),ext_scroll_y,false,-1,-1);
                if(out_ext_scroll_max)*out_ext_scroll_max=res.scroll_max;
                if(out_ext_scroll_region)*out_ext_scroll_region=res.scroll_region;
                button(dc,{20,canvas_height-62,500,canvas_height-32},tr(Id::reset));
                SetTextColor(dc,RGB(118,140,159));label(dc,24,canvas_height-24,L"WuWaLive · by BEILV123");label(dc,375,canvas_height-24,tr(Id::save));
                SelectObject(dc,prior);if(font)DeleteObject(font);if(heading)DeleteObject(heading);
                return;
            }
            button(dc,camera_tab_rects[0],tr(Id::general),page==Page::general);
            button(dc,camera_tab_rects[1],tr(Id::first_person),page==Page::first_person);
            button(dc,camera_tab_rects[2],tr(Id::shoulder),page==Page::shoulder);
        }else{
            SetTextColor(dc,RGB(239,245,250));label(dc,24,18,tr(Id::title));
            SelectObject(dc,font?font:GetStockObject(DEFAULT_GUI_FONT));
            SetTextColor(dc,RGB(140,158,178));label(dc,400,24,tr(Id::close));
            button(dc,camera_tab_rects[0],tr(Id::general),page==Page::general);
            button(dc,camera_tab_rects[1],tr(Id::first_person),page==Page::first_person);
            button(dc,camera_tab_rects[2],tr(Id::shoulder),page==Page::shoulder);
        }
#else
        SetTextColor(dc,RGB(239,245,250));label(dc,24,18,tr(Id::title));
        SelectObject(dc,font?font:GetStockObject(DEFAULT_GUI_FONT));
        SetTextColor(dc,RGB(140,158,178));label(dc,400,24,tr(Id::close));
        button(dc,{20,58,132,92},tr(Id::general),page==Page::general);
        button(dc,{140,58,252,92},tr(Id::first_person),page==Page::first_person);
        button(dc,{260,58,372,92},tr(Id::shoulder),page==Page::shoulder);
        button(dc,{380,58,500,92},dev_text(v.language,{L"开发者调控",L"Developer",L"開発者調整",L"개발자 설정",L"Отладка",L"開發者調控"}),page==Page::developer);
        if(page==Page::developer){developer_draw(dc,developer_page,v.language);SelectObject(dc,prior);if(font)DeleteObject(font);if(heading)DeleteObject(heading);return;}
#endif
        if(page==Page::general){
            RECT content{20,116,500,282};card_box(dc,content);
            const auto h=hud_layout(v);
            RECT hud_card{20,290,500,h.combat-12},combat_card{20,h.combat,500,h.combat+combat_bottom},motion_card{20,h.motion,500,h.motion_bottom},diag_card{20,h.diag,500,h.diag+64};
            card_box(dc,hud_card);card_box(dc,combat_card);card_box(dc,motion_card);card_box(dc,diag_card);
        }else if(page==Page::shoulder){
            RECT master{20,116,500,170},content{20,116+module_offset,500,516+module_offset},dynamics{20,532+module_offset,500,750+module_offset};
            card_box(dc,master);card_box(dc,content);card_box(dc,dynamics);
        }else{
            RECT master{20,116,500,170},content{20,116+module_offset,500,sensory_open?sensory_bottom:782+module_offset+eye_adv_bar+eye_adv};
            card_box(dc,master);card_box(dc,content);
        }
        SetTextColor(dc,RGB(232,239,246));
        wchar_t text[160]{};
        if(page==Page::first_person){
            const bool fp=v.enable_first_person;
            const int my=fp?133:122;
            checkbox_row(dc,34,my,tr(Id::fp_module_title),fp,true);
            if(fp)button(dc,sensory_button,tr(Id::fp_sensory),sensory_open);
            if(!fp){SetTextColor(dc,RGB(149,169,189));RECT mr{34,146,488,166};DrawTextW(dc,tr(Id::fp_module_off_help),-1,&mr,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);}
            if(fp&&sensory_open){
                const int y=sensory_top;
                const float ratio=(v.fp_autofocus_dof_strength-.10f)/.90f;
                checkbox_row(dc,36,y,tr(Id::fp_autofocus),v.fp_autofocus_dof_enabled);
                swprintf_s(text,L"%d%%",static_cast<int>(std::lround(v.fp_autofocus_dof_strength*100.0f)));
                RECT amount{396,y,484,y+22};
                DrawTextW(dc,text,-1,&amount,DT_RIGHT|DT_VCENTER|DT_SINGLELINE);
                slider(dc,y+38,static_cast<int>(std::lround(ratio*100)),v.fp_autofocus_dof_enabled);
                SetTextColor(dc,RGB(149,169,189));
                RECT dof_help{34,y+52,486,y+72};DrawTextW(dc,tr(Id::fp_autofocus_help),-1,&dof_help,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
                SetTextColor(dc,RGB(232,239,246));
                if(v.fp_headbob_strength>0)swprintf_s(text,tr(Id::fp_headbob),v.fp_headbob_strength);
                else swprintf_s(text,L"%ls",tr(Id::fp_headbob_off));
                label(dc,34,y+84,text);
                slider(dc,y+118,v.fp_headbob_strength,true);
                checkbox_row(dc,36,y+138,tr(Id::fp_listener),v.fp_listener_at_eye);
                using wuwa_fp_sensory::PaniniState;
                const bool panini_on=wuwa_fp_sensory::panini_state.load()!=PaniniState::off;
                checkbox_row(dc,36,y+174,tr(Id::fp_distortion),panini_on);
                swprintf_s(text,L"%.2f",v.fp_panini_strength);
                RECT panini_amount{396,y+174,484,y+196};
                SetTextColor(dc,panini_on?RGB(232,239,246):RGB(117,133,150));
                DrawTextW(dc,text,-1,&panini_amount,DT_RIGHT|DT_VCENTER|DT_SINGLELINE);
                const float panini_ratio=(v.fp_panini_strength-0.05f)/0.45f;
                slider(dc,y+212,static_cast<int>(std::lround(panini_ratio*100.0f)),panini_on);
                SetTextColor(dc,RGB(149,169,189));
                RECT panini_help{34,y+226,486,y+246};
                DrawTextW(dc,tr(Id::fp_distortion_help),-1,&panini_help,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
            }else{
            const int o=module_offset;
            SetTextColor(dc,fp?RGB(232,239,246):RGB(117,133,150));
            label(dc,34,130+o,tr(Id::head_display));
            checkbox_row(dc,316,130+o,tr(Id::dot_crosshair),v.dot_crosshair,fp);
            button(dc,{34,154+o,254,190+o},tr(v.hide_head?Id::hide_on:Id::hide_off),v.hide_head,fp);
            button(dc,{264,154+o,486,190+o},tr(v.hide_hair?Id::hair_on:Id::hair_off),v.hide_hair,fp);
            SetTextColor(dc,fp?RGB(232,239,246):RGB(117,133,150));
            label(dc,34,198+o,tr(Id::eye_height));
            const auto active_v=store.active();
            const std::array<Id,3> eyes{Id::eye_low,Id::eye_middle,Id::eye_high};
            for(int i=0;i<3;++i)button(dc,{34+i*154,222+o,178+i*154,258+o},tr(eyes[i]),!active_v.eye_custom_offset&&active_v.eye_height==i,fp&&(i==0||v.hide_head),true);
            const std::wstring adv_label=std::wstring(tr(Id::eye_advanced))+((eye_adv>0)?L" ▴":L" ▾");
            button(dc,{34,266+o,486,294+o},adv_label.c_str(),eye_adv>0||active_v.eye_custom_offset,fp&&v.hide_head);
            if(eye_adv>0){
                const auto sub_bg=CreateSolidBrush(RGB(22,29,40));
                const auto sub_pen=CreatePen(PS_SOLID,1,RGB(50,65,82));
                const auto osb=SelectObject(dc,sub_bg),osp=SelectObject(dc,sub_pen);
                RoundRect(dc,28,300+o,492,400+o,8,8);
                SelectObject(dc,osb);SelectObject(dc,osp);DeleteObject(sub_bg);DeleteObject(sub_pen);
                const auto pt=eye_preset_tenths(v.eye_height);
                const int cur_fwd=v.eye_custom_offset?v.eye_forward_tenths_cm:pt[0];
                const int cur_vert=v.eye_custom_offset?v.eye_vertical_tenths_cm:pt[1];
                SetTextColor(dc,RGB(232,239,246));
                swprintf_s(text,tr(Id::eye_forward_cm),cur_fwd/10.0);label(dc,36,306+o,text);
                slider(dc,332+o,(cur_fwd-eye_forward_min_tenths)*100/(eye_forward_max_tenths-eye_forward_min_tenths),true);
                swprintf_s(text,tr(Id::eye_vertical_cm),cur_vert/10.0);label(dc,36,354+o,text);
                slider(dc,380+o,(cur_vert-eye_vertical_min_tenths)*100/(eye_vertical_max_tenths-eye_vertical_min_tenths),true);
            }
            const int body_off=eye_adv_bar+eye_adv;
            const bool following=v.hide_head||v.body_follow_camera;
            SetTextColor(dc,fp?RGB(232,239,246):RGB(117,133,150));
            label(dc,34,284+o+body_off,tr(Id::body_mode));
            button(dc,{34,308+o+body_off,178,344+o+body_off},tr(Id::body_off),!following,fp&&!v.hide_head,true);
            button(dc,{188,308+o+body_off,332,344+o+body_off},tr(Id::view_limits),following&&v.body_follow_mode==0,fp,true);
            button(dc,{342,308+o+body_off,486,344+o+body_off},tr(Id::body_follow),following&&v.body_follow_mode==1,fp,true);
            SetTextColor(dc,RGB(149,169,189));label(dc,34,350+o+body_off,tr(following&&v.body_follow_mode==0?Id::body_adaptive_help:(v.hide_head?Id::linked:Id::body_help)));
            SetTextColor(dc,fp?RGB(232,239,246):RGB(117,133,150));
            if(v.fov)swprintf_s(text,tr(Id::fov),v.fov);else swprintf_s(text,L"%ls",tr(Id::fov_game));
            label(dc,36,380+o+body_off,text);slider(dc,406+o+body_off,((v.fov?v.fov:75)-50)*100/90,fp);
            const bool sway_enabled=fp&&!observer_eye_stabilized.load();
            swprintf_s(text,tr(sway_enabled||!fp?Id::shake:Id::shake_overridden),v.shake);
            SetTextColor(dc,sway_enabled?RGB(232,239,246):RGB(117,133,150));label(dc,36,426+o+body_off,text);slider(dc,454+o+body_off,v.shake,sway_enabled);
            const bool turn_speed_enabled=fp&&following&&v.body_follow_mode==0;
            const int turn_speed=v.idle_turn_speed_dps;
            const int turn_percent=turn_speed==0?0:4+(turn_speed-90)*96/450;
            if(turn_speed)swprintf_s(text,tr(Id::idle_turn_speed),turn_speed);
            SetTextColor(dc,turn_speed_enabled?RGB(232,239,246):RGB(117,133,150));
            label(dc,36,idle_turn_slider_y-28+eye_adv,turn_speed?text:tr(Id::idle_turn_off));
            slider(dc,idle_turn_slider_y+eye_adv,turn_percent,turn_speed_enabled);
            SetTextColor(dc,fp?RGB(232,239,246):RGB(117,133,150));label(dc,34,524+o+body_off,tr(Id::view_mode));
            const int mode=v.full_head_rotation?2:v.follow_character?1:0;
            button(dc,{34,552+o+body_off,178,588+o+body_off},tr(Id::stable),mode==0,fp,true);
            button(dc,{188,552+o+body_off,332,588+o+body_off},tr(Id::follow),mode==1,fp,true);
            button(dc,{342,552+o+body_off,486,588+o+body_off},tr(Id::full),mode==2,fp,true);
            SetTextColor(dc,RGB(149,169,189));label(dc,34,600+o+body_off,tr(mode==0?Id::stable_help:mode==1?Id::follow_help:Id::full_help));SetTextColor(dc,fp?RGB(232,239,246):RGB(117,133,150));
            if(mode!=2){
                checkbox(dc,34,634+o+body_off,v.action_compensation,fp&&v.hide_head);
                SetTextColor(dc,fp&&v.hide_head?RGB(232,239,246):RGB(112,128,146));label(dc,62,634+o+body_off,tr(Id::idle_compensation));
                checkbox(dc,264,634+o+body_off,v.attack_compensation,fp&&v.hide_head);
                SetTextColor(dc,fp&&v.hide_head?RGB(232,239,246):RGB(112,128,146));label(dc,292,634+o+body_off,tr(Id::attack_compensation));SetTextColor(dc,fp?RGB(232,239,246):RGB(117,133,150));
            }
            if(mode==1){
                const int smoothing_y=676+o+body_off,amount_y=720+o+body_off;
                swprintf_s(text,tr(Id::smoothing),v.follow_stability);label(dc,36,smoothing_y,text);slider(dc,smoothing_y+26,v.follow_stability,fp);
                if(v.face_motion)swprintf_s(text,tr(Id::amount),v.face_motion);
                else swprintf_s(text,L"%ls",tr(Id::amount_zero));
                label(dc,36,amount_y,text);slider(dc,amount_y+26,v.face_motion,fp);
            }else if(mode==0){
                SetTextColor(dc,RGB(149,169,189));label(dc,34,676+o+body_off,tr(Id::action_compensation_help));
            }
            }
        }else if(page==Page::shoulder){
            const bool sh=v.enable_shoulder;
            const int my=sh?133:122;
            checkbox_row(dc,34,my,tr(Id::shoulder_module_title),sh,true);
            if(!sh){SetTextColor(dc,RGB(149,169,189));RECT mr{34,146,488,166};DrawTextW(dc,tr(Id::shoulder_module_off_help),-1,&mr,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);}
            const int o=module_offset;
            SetTextColor(dc,sh?RGB(232,239,246):RGB(117,133,150));
            label(dc,34,130+o,tr(Id::shoulder_side));
            button(dc,{34,158+o,178,202+o},tr(Id::left),!v.shoulder_center&&!v.shoulder_right,sh,true);
            button(dc,{188,158+o,332,202+o},tr(Id::center),v.shoulder_center,sh,true);
            button(dc,{342,158+o,486,202+o},tr(Id::right),!v.shoulder_center&&v.shoulder_right,sh,true);
            const auto check=[&](int y,Id id,bool value){checkbox_row(dc,34,y,tr(id),value,sh);};
            SetTextColor(dc,sh?RGB(232,239,246):RGB(117,133,150));
            swprintf_s(text,tr(Id::shoulder_distance),v.shoulder_distance_cm?v.shoulder_distance_cm:200);
            label(dc,36,234+o,text);slider(dc,264+o,((v.shoulder_distance_cm?v.shoulder_distance_cm:200)-110)*100/190,sh);
            swprintf_s(text,tr(Id::shoulder_height),v.shoulder_height_tenths_cm/10.0);label(dc,36,300+o,text);slider(dc,330+o,(v.shoulder_height_tenths_cm+250)*100/500,sh);
            const int position=v.shoulder_center?0:(v.shoulder_right?-1:1)*v.shoulder_lateral_cm*100/60;
            swprintf_s(text,tr(Id::shoulder_position),position);label(dc,36,366+o,text);slider(dc,396+o,(position+100)/2,sh);
            SetTextColor(dc,RGB(149,169,189));label(dc,34,416+o,tr(Id::composition_help));SetTextColor(dc,sh?RGB(232,239,246):RGB(117,133,150));
            if(v.shoulder_fov)swprintf_s(text,tr(Id::fov),v.shoulder_fov);else swprintf_s(text,L"%ls",tr(Id::fov_game));
            label(dc,36,448+o,text);button(dc,{342,440+o,486,472+o},tr(Id::game_default),!v.shoulder_fov,sh);
            slider(dc,488+o,((v.shoulder_fov?v.shoulder_fov:75)-50)*100/70,sh);
            check(548+o,Id::action_camera,v.shoulder_action_camera);
            SetTextColor(dc,RGB(149,169,189));label(dc,34,580+o,tr(Id::action_camera_help));
            check(616+o,Id::shoulder_quick_adjust,v.shoulder_quick_adjust);
            SetTextColor(dc,RGB(149,169,189));label(dc,34,648+o,tr(Id::shoulder_quick_hint));
            label(dc,34,672+o,tr(Id::shoulder_quick_hint2));
            check(708+o,Id::shoulder_idle_cinema,v.shoulder_idle_cinema);
            if(v.shoulder_idle_cinema){
                button(dc,{354,702+o,392,736+o},L"−",false,sh&&v.shoulder_idle_delay_s>5);
                swprintf_s(text,tr(Id::shoulder_idle_delay_short),v.shoulder_idle_delay_s);
                RECT val_rc{394,702+o,446,736+o};
                SetTextColor(dc,sh?RGB(232,239,246):RGB(117,133,150));
                DrawTextW(dc,text,-1,&val_rc,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
                button(dc,{448,702+o,486,736+o},L"+",false,sh&&v.shoulder_idle_delay_s<60);
            }
        }else{
            label(dc,34,130,tr(Id::language));
            const std::wstring language=std::wstring(languages[v.language])+L"  ▾";
            button(dc,{288,122,486,158},language.c_str(),languages_open);
            SetTextColor(dc,RGB(232,239,246));
            swprintf_s(text,tr(Id::ui_scale),v.ui_scale_percent);label(dc,34,ui_scale_y,text);
            button(dc,{386,ui_scale_y-6,430,ui_scale_y+28},L"−",false,v.ui_scale_percent>75);
            button(dc,{440,ui_scale_y-6,486,ui_scale_y+28},L"+",false,v.ui_scale_percent<250);
            label(dc,34,settings_key_y+8,tr(Id::settings_shortcut));
            const auto settings_binding=wuwa_keys::describe({static_cast<uint32_t>(v.settings_key),static_cast<uint32_t>(v.settings_modifiers)});
            button(dc,{180,settings_key_y,402,settings_key_y+34},recording&&recording_target==1?tr(Id::record):settings_binding.c_str(),recording&&recording_target==1);
            button(dc,{414,settings_key_y,486,settings_key_y+34},tr(Id::default_key));
            SetTextColor(dc,RGB(149,169,189));
            swprintf_s(text,tr(Id::settings_pad_hint),ps?L"L1 + L3":L"LB + LS");
            label(dc,34,settings_hint_y,text);
            const auto check=[&](int x,int y,Id id,bool value,bool enabled=true){checkbox_row(dc,x,y,tr(id),value,enabled);};
            SetTextColor(dc,RGB(232,239,246));label(dc,34,306,tr(Id::hud));check(368,306,Id::hud_enable,v.immersive_hud);
            const auto h=hud_layout(v);
            button(dc,{34,338,254,374},tr(Id::hud_always),!v.hud_auto_hide,v.immersive_hud,true);
            button(dc,{266,338,486,374},tr(Id::hud_outcombat),v.hud_auto_hide,v.immersive_hud,true);
            if(v.hud_auto_hide){
                SetTextColor(dc,v.immersive_hud?RGB(232,239,246):RGB(117,133,150));
                swprintf_s(text,tr(Id::hud_delay),v.hud_hide_delay);label(dc,34,392,text);
                button(dc,{386,384,432,420},L"−",false,v.immersive_hud&&v.hud_hide_delay>1);
                button(dc,{440,384,486,420},L"+",false,v.immersive_hud&&v.hud_hide_delay<30);
            }
            SetTextColor(dc,RGB(232,239,246));label(dc,34,h.mode-24,tr(Id::hud_scope));
            const std::array<Id,4> levels{Id::hud_none,Id::hud_partial,Id::hud_all,Id::hud_custom};
            for(int i=0;i<4;++i){const int x=34+i*116;button(dc,{x,h.mode,x+104,h.mode+36},tr(levels[i]),v.hud_hide_mode==i,v.immersive_hud);}
            if(v.hud_hide_mode==3){
                swprintf_s(text,tr(Id::hud_open_map),custom_hidden_count(v));
                button(dc,{34,h.items,486,h.items+40},text,false,v.immersive_hud);
            }else{
                SetTextColor(dc,RGB(149,169,189));label(dc,34,h.mode+52,tr(!v.immersive_hud?Id::need_hud:v.hud_hide_mode==1?Id::hud_hidden_help:v.hud_hide_mode==2?Id::hud_all_help:Id::hud_show_help));
            }
            SetTextColor(dc,v.immersive_hud?RGB(232,239,246):RGB(117,133,150));
            swprintf_s(text,tr(Id::hud_scale),v.hud_scale);label(dc,34,h.scale,text);slider(dc,h.scale+32,(v.hud_scale-60)*100/60,v.immersive_hud);
            check(34,h.shortcut,Id::hud_shortcuts,v.hud_shortcuts,v.immersive_hud);
            if(v.hud_shortcuts){
                const wuwa_keys::Binding reveal_binding{static_cast<uint32_t>(v.hud_reveal_key),static_cast<uint32_t>(v.hud_reveal_modifiers)};
                const wuwa_keys::Binding hide_binding{static_cast<uint32_t>(v.hud_hide_key),static_cast<uint32_t>(v.hud_hide_modifiers)};
                const auto reveal_name=wuwa_keys::describe(reveal_binding);
                const auto hide_name=wuwa_keys::describe(hide_binding);
                SetTextColor(dc,v.immersive_hud?RGB(232,239,246):RGB(117,133,150));
                RECT reveal_label{34,h.reveal_row,176,h.reveal_row+34};
                DrawTextW(dc,tr(Id::hud_shortcut_reveal),-1,&reveal_label,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
                button(dc,{180,h.reveal_row,402,h.reveal_row+34},recording&&recording_target==2?tr(Id::record):reveal_name.c_str(),recording&&recording_target==2,v.immersive_hud);
                button(dc,{414,h.reveal_row,486,h.reveal_row+34},tr(Id::default_key),false,v.immersive_hud);
                RECT hide_label{34,h.hide_row,176,h.hide_row+34};
                DrawTextW(dc,tr(Id::hud_shortcut_hide),-1,&hide_label,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
                button(dc,{180,h.hide_row,402,h.hide_row+34},recording&&recording_target==3?tr(Id::record):hide_name.c_str(),recording&&recording_target==3,v.immersive_hud);
                button(dc,{414,h.hide_row,486,h.hide_row+34},tr(Id::default_key),false,v.immersive_hud);
                SetTextColor(dc,invalid_binding?RGB(243,154,124):RGB(149,169,189));
                RECT hint_rect{34,h.shortcut_hint,486,h.shortcut_hint+22};
                DrawTextW(dc,invalid_binding?tr(Id::invalid_key):tr(Id::hud_shortcut_help),-1,&hint_rect,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
                SetTextColor(dc,RGB(149,169,189));
                RECT pad_hint{34,h.shortcut_hint+28,486,h.shortcut_hint+76};
                DrawTextW(dc,tr(ps?Id::ps_hud:Id::xb_hud),-1,&pad_hint,DT_LEFT|DT_TOP|DT_WORDBREAK|DT_NOPREFIX);
            }
            SetTextColor(dc,RGB(232,239,246));label(dc,34,h.combat+10,tr(Id::battle));
            const auto cycle_binding=wuwa_keys::describe({static_cast<uint32_t>(v.cycle_key),static_cast<uint32_t>(v.cycle_modifiers)});
            label(dc,34,h.combat+combat_key_y+8,tr(Id::shortcut));
            button(dc,{180,h.combat+combat_key_y,402,h.combat+combat_key_y+34},recording&&recording_target==0?tr(Id::record):cycle_binding.c_str(),recording&&recording_target==0);
            button(dc,{414,h.combat+combat_key_y,486,h.combat+combat_key_y+34},tr(Id::default_key));
            const std::array<Id,4> cmodes{Id::combat_off,Id::combat_fp_shoulder,Id::combat_fp_orig,Id::combat_all_orig};
            for(int i=0;i<4;++i){const int x=34+i*116;button(dc,{x,h.combat+combat_options_y,x+104,h.combat+combat_options_y+36},tr(cmodes[i]),v.combat_view_mode==i,true);}
            const std::array<Id,4> chelps{Id::combat_help_0,Id::combat_help_1,Id::combat_help_2,Id::combat_help_3};
            SetTextColor(dc,RGB(149,169,189));
            RECT ch_r{34,h.combat+combat_help_y,486,h.combat+combat_help_y+20};DrawTextW(dc,tr(chelps[std::clamp(v.combat_view_mode,0,3)]),-1,&ch_r,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
            check(34,h.combat+combat_gamepad_y,Id::gamepad_cycle,v.gamepad_cycle_view);
            SetTextColor(dc,RGB(149,169,189));
            label(dc,34,h.combat+combat_hint_y,tr(ps?Id::ps_camera:Id::xb_camera));
            check(34,h.soar_row,Id::soaring_camera,v.soaring_camera);
            if(v.soaring_camera){
                swprintf_s(text,tr(Id::soaring_intensity),v.soaring_intensity);label(dc,54,h.soar_sub,text);
                slider(dc,h.soar_sub+30,v.soaring_intensity*100/150,true);
            }
            check(34,h.motor_row,Id::motorcycle_camera,v.motorcycle_camera);
            if(v.motorcycle_camera){
                swprintf_s(text,tr(Id::motorcycle_intensity),v.motorcycle_intensity);label(dc,54,h.motor_sub,text);
                slider(dc,h.motor_sub+30,v.motorcycle_intensity*100/150,true);
            }
            check(34,h.mecha_row,Id::mecha_camera,v.mecha_camera);
            if(v.mecha_camera){
                swprintf_s(text,tr(Id::mecha_intensity),v.mecha_intensity);label(dc,54,h.mecha_sub,text);
                slider(dc,h.mecha_sub+30,v.mecha_intensity*100/150,true);
            }
            SetTextColor(dc,RGB(232,239,246));
            const auto diag=diagnostics.get();
            const int blocked=diag.blocked_count();
            const bool any_wait=diag.any_waiting();
            label(dc,34,h.diag+10,tr(Id::diag_title));
            if(blocked>0){SetTextColor(dc,RGB(243,154,124));swprintf_s(text,tr(Id::diag_blocked),blocked);}
            else if(any_wait){SetTextColor(dc,RGB(149,169,189));swprintf_s(text,L"%ls",tr(Id::diag_waiting));}
            else{SetTextColor(dc,RGB(116,216,162));swprintf_s(text,L"%ls",tr(Id::diag_all_ok));}
            label(dc,34,h.diag+36,text);
            SetTextColor(dc,RGB(232,239,246));
            button(dc,{340,h.diag+14,486,h.diag+50},tr(Id::diag_open),diag_open);
        }
        const bool has_status=invalid_binding||recording;
        if(has_status){
            SetTextColor(dc,invalid_binding?RGB(243,154,124):RGB(149,169,189));
            const auto status=invalid_binding?Id::invalid_key:Id::record_help;
            label(dc,34,controls_footer+4,tr(status));
        }
        SetTextColor(dc,RGB(232,239,246));
        label(dc,34,controls_footer+(has_status?32:10),tr(ps?Id::ps_nav:Id::xb_nav));
        button(dc,{20,controls_footer+56,500,controls_footer+86},tr(Id::reset));
        SetTextColor(dc,RGB(118,140,159));label(dc,24,canvas_height-24,L"by BEILV123");label(dc,375,canvas_height-24,tr(Id::save));
        if(page==Page::general&&languages_open)
            for(int i=0;i<static_cast<int>(languages.size());++i)
                button(dc,{288,162+i*35,486,196+i*35},languages[i],i==v.language);
        SelectObject(dc,prior);if(font)DeleteObject(font);if(heading)DeleteObject(heading);
    }
private:
#ifdef WUWA_DEVELOPER
    static const wchar_t* dev_text(int language,const std::array<const wchar_t*,6>& texts){
        return texts[static_cast<size_t>(std::clamp(language,0,5))];
    }
    static void developer_draw(HDC dc,int page,int language){
        using namespace wuwa_developer;const auto values=wuwa_developer::store.get(),active=wuwa_developer::store.active();const auto state=snapshot();
        const auto dt=[&](const std::array<const wchar_t*,6>& texts){return dev_text(language,texts);};
        const std::array<const wchar_t*,4> groups{
            dt({L"镜头位置",L"Camera Pos",L"カメラ位置",L"카메라 위치",L"Позиция",L"鏡頭位置"}),
            dt({L"动画旋转",L"Anim & Clip",L"回転・裁剪",L"회전·클립",L"Вращение",L"動畫旋轉"}),
            dt({L"头发与遮罩",L"Hair & Mask",L"髪とマスク",L"머리·마스크",L"Волосы",L"頭髮與遮罩"}),
            dt({L"补面与检查",L"Caps & Debug",L"補面と確認",L"보정·검사",L"Проверка",L"補面與檢查"})
        };
        for(int i=0;i<4;++i)button(dc,{24+i*122,120,138+i*122,152},groups[i],page==i);
        const auto asset=wuwa_developer::store.scope();const std::wstring name(asset.begin(),asset.end());wchar_t text[256]{};
        const bool global=wuwa_developer::store.editing_global(),editable=global||!asset.empty();
        button(dc,{28,160,250,184},dt({L"编辑全局参数",L"Edit Global",L"全体設定を編集",L"전역 설정 편집",L"Общие параметры",L"編輯全域參數"}),global);
        button(dc,{262,160,492,184},dt({L"编辑当前角色",L"Edit Character",L"現在キャラ編集",L"현재 캐릭터 편집",L"Текущий герой",L"編輯目前角色"}),!global,!asset.empty());
        button(dc,{28,188,250,220},global?(values[enabled]?
            dt({L"全局自定义：开启",L"Global custom: On",L"全体カスタム：オン",L"전역 커스텀: 켬",L"Общие: вкл.",L"全域自訂：開啟"}):
            dt({L"全局自定义：关闭",L"Global custom: Off",L"全体カスタム：オフ",L"전역 커스텀: 끔",L"Общие: выкл.",L"全域自訂：關閉"})):
            (values[enabled]?
            dt({L"角色单独配置：开启",L"Role override: On",L"キャラ別設定：オン",L"캐릭터 개별: 켬",L"Свои героя: вкл.",L"角色單獨設定：開啟"}):
            dt({L"角色配置：继承全局",L"Role: Inherit global",L"キャラ設定：全体継承",L"캐릭터: 전역 상속",L"Герой: как общие",L"角色設定：繼承全域"})),values[enabled]!=0,editable);
        button(dc,{262,188,492,220},wuwa_developer::store.comparing()?
            dt({L"恢复自定义预览",L"Resume custom",L"カスタム表示に戻す",L"커스텀 미리보기 복귀",L"Вернуть свои",L"恢復自訂預覽"}):
            dt({L"临时对照正式参数",L"Compare default",L"標準設定と比較",L"기본 설정과 비교",L"Сравнить с базой",L"臨時對照正式參數"}),wuwa_developer::store.comparing(),editable);
        int row{};for(size_t i=1;i<fields.size();++i){const auto& field=fields[i];if(field.page!=page)continue;const int y=232+row++*34;
            SetTextColor(dc,RGB(232,239,246));label(dc,28,y+6,wuwa_developer::field_label(i,language));
            if((i>=forward&&i<=up)||i==near_clip_tenths)swprintf_s(text,L"%.1f",values.numbers[i]/10.0);
            else if(i==near_clip_mode)swprintf_s(text,L"%ls",values.numbers[i]==0?
                dt({L"正式",L"Std",L"標準",L"기본",L"Баз.",L"正式"}):values.numbers[i]==1?
                dt({L"游戏",L"Game",L"ゲーム",L"게임",L"Игра",L"遊戲"}):
                dt({L"自定义",L"Custom",L"独自",L"커스텀",L"Свой",L"自訂"}));
            else swprintf_s(text,L"%d",values.numbers[i]);
            RECT number{326,y,388,y+30};DrawTextW(dc,text,-1,&number,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
            button(dc,{390,y,436,y+30},L"−",false,editable&&values.numbers[i]>field.minimum);button(dc,{444,y,490,y+30},L"+",false,editable&&values.numbers[i]<field.maximum);
        }
        SetTextColor(dc,RGB(149,169,189));
        if(page==2)label(dc,28,478,dt({L"0显示；100正式范围；200隐藏全类头发",L"0: Show; 100: Standard mask; 200: Hide entire category",L"0:表示 / 100:標準範囲 / 200:カテゴリ全体を非表示",L"0: 표시 / 100: 기본 범위 / 200: 해당 부위 전체 숨김",L"0: показать; 100: стандарт; 200: скрыть всё",L"0顯示；100正式範圍；200隱藏全類頭髮"}));
        if(page==1){
            label(dc,28,446,dt({L"近裁剪：正式参数 / 游戏原始值 / 自定义",L"Near clip: Standard / Game default / Custom",L"ニアクリップ：標準 / ゲーム既定 / カスタム",L"근접 클립: 기본 / 게임 원본 / 사용자 지정",L"Ближн. отсечение: стандарт / игра / своё",L"近裁剪：正式參數 / 遊戲原始值 / 自訂"}));
            label(dc,28,468,dt({L"启用所选层自定义后生效；游戏模式不覆盖投影",L"Active when layer custom is on; Game mode keeps projection",L"層のカスタム有効時に反映；ゲーム時は投影を上書きしない",L"선택한 레이어 커스텀 활성화 시 적용 · 게임 모드는 미덮어쓰기",L"Работает при вкл. слое; режим «Игра» не меняет проекцию",L"啟用所選層自訂後生效；遊戲模式不覆蓋投影"}));
            label(dc,28,490,dt({L"动画比例只调附加旋转，玩家转向保持即时",L"Anim scale only adjusts additive rotation; player look stays instant",L"動作比率は付加回転のみ調整し、プレイヤー操作は即時維持",L"애니메이션 비율은 추가 회전만 조절 · 플레이어 조작은 즉시 유지",L"Масштаб меняет лишь доп. вращение; обзор игрока мгновенный",L"動畫比例只調附加旋轉，玩家轉向保持即時"}));
        }
        if(page==3){
            label(dc,28,350,dt({L"分类：1刘海 2侧发 3后发 4发尾",L"Parts: 1 Bangs  2 Side  3 Back  4 Tail",L"分類：1前髪 2横髪 3後髪 4毛先",L"분류: 1앞머리 2옆머리 3뒷머리 4머리끝",L"Части: 1 чёлка 2 бок 3 зад 4 концы",L"分類：1瀏海 2側髮 3後髮 4髮尾"}));
            label(dc,28,372,dt({L"5头饰 6头脸 7身体 8补面；0退出隔离",L"5 Gear  6 Head  7 Body  8 Caps;  0 Exit isolate",L"5頭飾 6頭顔 7身体 8補面；0で単独解除",L"5장식 6머리 7몸체 8보정면; 0 단독 해제",L"5 декор 6 голова 7 тело 8 загл.; 0 выход",L"5頭飾 6頭臉 7身體 8補面；0退出隔離"}));
            swprintf_s(text,dt({L"分类数据：%ls  裁切完整：%ls",L"Topology: %ls  Mask complete: %ls",L"分類データ：%ls  裁切完了：%ls",L"분류 데이터: %ls  마스크 완료: %ls",L"Топология: %ls  Маска полная: %ls",L"分類資料：%ls  裁切完整：%ls"}),
                state.classified?dt({L"精确匹配",L"Matched",L"一致",L"정확 일치",L"Совпала",L"精確匹配"}):dt({L"未分类/等待绘制",L"Waiting",L"待機中",L"대기 중",L"Ожидание",L"未分類/等待繪製"}),
                state.mask_complete?dt({L"是",L"Yes",L"はい",L"예",L"Да",L"是"}):dt({L"否",L"No",L"いいえ",L"아니오",L"Нет",L"否"}));
            label(dc,28,404,text);
            swprintf_s(text,dt({L"裁切重绘 %llu  额外补面 %llu",L"Mask replays %llu  Extra caps %llu",L"裁切再描画 %llu  追加補面 %llu",L"마스크 재드로우 %llu  추가 보정면 %llu",L"Перерисовка %llu  Заглушки %llu",L"裁切重繪 %llu  額外補面 %llu"}),
                static_cast<unsigned long long>(state.replays),static_cast<unsigned long long>(state.caps));label(dc,28,426,text);
            swprintf_s(text,dt({L"分类三角面：%u %u %u %u %u %u",L"Part tris: %u %u %u %u %u %u",L"分類三角数：%u %u %u %u %u %u",L"분류 삼각형: %u %u %u %u %u %u",L"Треуг. частей: %u %u %u %u %u %u",L"分類三角面：%u %u %u %u %u %u"}),
                state.regions[1],state.regions[2],state.regions[3],state.regions[4],state.regions[5],state.regions[6]);label(dc,28,448,text);
            label(dc,28,474,dt({L"隔离仅作用于当前角色，退出隔离恢复原取景",L"Isolation affects current character only; 0 restores framing",L"単独表示は現在キャラのみ有効、解除で元の視点へ",L"단독 표시는 현재 캐릭터만 적용, 해제 시 원래 시점 복원",L"Изоляция лишь для текущего героя; 0 вернёт вид",L"隔離僅作用於目前角色，退出隔離恢復原取景"}));
            swprintf_s(text,dt({L"分项确认：头脸 %ls  头发 %ls",L"Verify: Head %ls  Hair %ls",L"確認：頭顔 %ls  髪 %ls",L"확인: 머리 %ls  머리카락 %ls",L"Статус: голова %ls  волосы %ls",L"分項確認：頭臉 %ls  頭髮 %ls"}),
                state.head_confirmed?dt({L"隐藏",L"Hidden",L"非表示",L"숨김",L"скрыта",L"隱藏"}):dt({L"可见/待确认",L"Visible/Wait",L"表示/確認待ち",L"표시/대기",L"видна/ждём",L"可見/待確認"}),
                state.hair_confirmed?dt({L"正式裁切",L"Masked",L"標準裁切",L"기본 절단",L"обрезаны",L"正式裁切"}):dt({L"局部可见/待确认",L"Partial/Wait",L"一部表示/待機",L"일부/대기",L"частично",L"局部可見/待確認"}));
            label(dc,28,496,text);
        }
        if(values[status_display]){
            SetTextColor(dc,active[enabled]?RGB(238,186,91):RGB(149,169,189));
            label(dc,28,530,active[enabled]?
                dt({L"正在使用开发者参数",L"Using developer parameters",L"開発者パラメータを適用中",L"개발자 파라미터 적용 중",L"Активны параметры отладки",L"正在使用開發者參數"}):
                dt({L"正在使用正式参数",L"Using standard parameters",L"標準パラメータを適用中",L"기본 파라미터 적용 중",L"Активны стандартные параметры",L"正在使用正式參數"}));
            swprintf_s(text,dt({L"请求：%.2f  %.2f  %.2f",L"Req: %.2f  %.2f  %.2f",L"要求：%.2f  %.2f  %.2f",L"요청: %.2f  %.2f  %.2f",L"Запрос: %.2f  %.2f  %.2f",L"請求：%.2f  %.2f  %.2f"}),state.requested[0],state.requested[1],state.requested[2]);label(dc,28,552,text);
            swprintf_s(text,dt({L"最终：%.2f  %.2f  %.2f",L"Final: %.2f  %.2f  %.2f",L"最終：%.2f  %.2f  %.2f",L"최종: %.2f  %.2f  %.2f",L"Итог: %.2f  %.2f  %.2f",L"最終：%.2f  %.2f  %.2f"}),state.final[0],state.final[1],state.final[2]);label(dc,28,574,text);
            swprintf_s(text,dt({L"修正：%+.2f  %+.2f  %+.2f%ls",L"Delta: %+.2f  %+.2f  %+.2f%ls",L"補正：%+.2f  %+.2f  %+.2f%ls",L"보정: %+.2f  %+.2f  %+.2f%ls",L"Сдвиг: %+.2f  %+.2f  %+.2f%ls",L"修正：%+.2f  %+.2f  %+.2f%ls"}),
                state.final[0]-state.requested[0],state.final[1]-state.requested[1],state.final[2]-state.requested[2],
                state.fallback?dt({L"  原视图回退",L"  Fallback",L"  原視点退避",L"  기본 시점 복귀",L"  Откат",L"  原視圖回退"}):L"");label(dc,28,596,text);
            if(!state.render_error.empty()){SetTextColor(dc,RGB(243,154,124));label(dc,28,620,state.render_error=="DEVELOPER_CACHE_LIMIT"?
                dt({L"调参缓存已满，正常重启游戏后可继续",L"Tuning cache full; restart game to continue",L"調整キャッシュ満杯。ゲーム再起動で再開可能",L"조정 캐시가 가득 찼습니다. 게임 재시작 후 계속하세요",L"Кэш отладки полон; перезапустите игру",L"調參快取已滿，正常重啟遊戲後可繼續"}):
                dt({L"调参资源创建失败，详见诊断快照",L"Tuning resource failed; see diagnostic snapshot",L"調整リソース作成失敗。診断スナップショット参照",L"조정 리소스 생성 실패 · 진단 스냅샷 확인",L"Ошибка ресурса отладки; см. снимок диагностики",L"調參資源建立失敗，詳見診斷快照"}));}
            // A local displacement diagram distinguishes the requested point from collision output.
            const auto pen=CreatePen(PS_SOLID,2,RGB(238,186,91));const auto prior=SelectObject(dc,pen);
            MoveToEx(dc,436,620,nullptr);LineTo(dc,436+static_cast<int>(3*std::clamp(state.final[0]-state.requested[0],-12.0f,12.0f)),620-static_cast<int>(3*std::clamp(state.final[2]-state.requested[2],-6.0f,6.0f)));
            SelectObject(dc,prior);DeleteObject(pen);
        }
        const std::array<const wchar_t*,4> actions{
            dt({L"保存当前层",L"Save layer",L"現在層保存",L"현재 층 저장",L"Сохранить",L"儲存目前層"}),
            dt({L"导出参数",L"Export",L"設定書出",L"내보내기",L"Экспорт",L"匯出參數"}),
            dt({L"撤销本次调整",L"Undo",L"変更を戻す",L"실행 취소",L"Отменить",L"復原調整"}),
            dt({L"恢复默认",L"Reset",L"初期化",L"기본값 복원",L"Сбросить",L"恢復預設"})
        };
        for(int i=0;i<4;++i)button(dc,{24+i*122,652,138+i*122,684},actions[i],false,editable);
        const int result=action_result.load();SetTextColor(dc,result==3?RGB(243,154,124):RGB(149,169,189));
        label(dc,28,694,result==1?
            dt({L"已保存；重启后仍需主动启用自定义",L"Saved; custom toggle still starts off after restart",L"保存済み（再起動後は手動でカスタム有効化が必要）",L"저장됨 · 재시작 후 커스텀을 다시 켜야 합니다",L"Сохранено; после перезапуска нужно снова включить",L"已儲存；重啟後仍需主動啟用自訂"}):result==2?
            dt({L"已导出到游戏目录，诊断ZIP也会包含参数",L"Exported to game folder and diagnostic ZIP",L"ゲームフォルダへ出力済み（診断ZIPにも含まれます）",L"게임 폴더에 내보냈습니다 (진단 ZIP 포함)",L"Экспортировано в папку игры и архив диагностики",L"已匯出到遊戲目錄，診斷ZIP也會包含參數"}):result==3?
            dt({L"参数写入失败，当前修改仍保留",L"Failed to write file; current edits remain active",L"書き込み失敗（現在の調整内容は維持）",L"저장 실패 · 현재 변경 사항은 유지됩니다",L"Ошибка записи; текущие правки сохранены в памяти",L"參數寫入失敗，目前修改仍保留"}):
            dt({L"角色单独配置优先；关闭后继承全局参数",L"Role override takes priority; off inherits global settings",L"キャラ別設定が優先；オフ時は全体設定を継承",L"캐릭터 개별 설정 우선 · 끄면 전역 설정 상속",L"Приоритет у настроек героя; выкл. — общие",L"角色單獨設定優先；關閉後繼承全域參數"}));
        SetTextColor(dc,RGB(118,140,159));label(dc,24,728,asset.empty()?
            dt({L"等待进入第一人称以识别角色",L"Enter first person to detect character",L"一人称に入ってキャラクターを識別待機中",L"1인칭 진입 후 캐릭터 인식 대기 중",L"Войдите от 1-го лица для определения героя",L"等待進入第一人稱以識別角色"}):name.c_str());
    }
    bool developer_click(int x,int y){
        using namespace wuwa_developer;
        if(contains({24,120,504,152},x,y)){developer_page_=std::clamp((x-24)/122,0,3);invalidate();return true;}
        if(contains({28,160,492,184},x,y)){if(x<256||!wuwa_developer::store.scope().empty())wuwa_developer::store.edit_global(x<256);invalidate();return true;}
        if(!wuwa_developer::store.editing_global()&&wuwa_developer::store.scope().empty())return true;
        auto v=wuwa_developer::store.get();
        if(contains({28,188,250,220},x,y)){v[enabled]=!v[enabled];wuwa_developer::store.set(v);developer_dirty_=true;}
        else if(contains({262,188,492,220},x,y))wuwa_developer::store.compare();
        else if(contains({24,652,504,684},x,y)){
            const int action=std::clamp((x-24)/122,0,3);
            if(action<2){const bool good=wuwa_developer::store.save(action==1);action_result=good?(action==1?2:1):3;save_failed=!good;}
            else if(action==2){wuwa_developer::store.undo();developer_dirty_=true;action_result=0;}
            else{wuwa_developer::store.set(wuwa_developer::Values{});developer_dirty_=true;action_result=0;}
        }else{int row{};for(size_t i=1;i<fields.size();++i){const auto& f=fields[i];if(f.page!=developer_page_)continue;const int top=232+row++*34;
            if(contains({390,top,490,top+30},x,y)){v.numbers[i]+=x<440?-f.step:f.step;wuwa_developer::store.set(v);developer_dirty_=true;action_result=0;break;}}}
        invalidate();return true;
    }
#endif
    uint64_t fingerprint()const{
        const auto v=store.get();uint64_t value=1469598103934665603ULL;
        auto add=[&](uint64_t n){value=(value^n)*1099511628211ULL;};
        for(int n:{v.fov,v.shake,v.follow_stability,v.face_motion,v.shoulder_preset,v.cycle_key,v.cycle_modifiers,v.settings_key,v.settings_modifiers,v.shoulder_distance_cm,v.shoulder_lateral_cm,v.language,v.hud_hide_delay,v.hud_scale,recording_target_})add(static_cast<uint64_t>(n));
        add(v.immersive_hud);
        add(v.hud_shortcuts);add(static_cast<uint64_t>(v.hud_reveal_key));add(v.hud_reveal_modifiers);
        add(static_cast<uint64_t>(v.hud_hide_key));add(v.hud_hide_modifiers);
        add(wuwa_panel_pad::playstation.load());
        add(v.hud_auto_hide);
        add(v.ui_scale_percent);
        add(v.hud_hide_mode);add(v.hud_hide_guidance);add(v.hud_custom_mask);add(v.eye_height);add(v.eye_custom_offset);add(static_cast<uint64_t>(v.eye_forward_tenths_cm+100));add(static_cast<uint64_t>(v.eye_vertical_tenths_cm+100));add(eye_advanced_open_);add(v.hide_hair);add(v.dot_crosshair);
        add(v.plot_clean_ui);
        add(v.free_look);
        add(v.body_follow_mode);
        add(v.idle_turn_speed_dps);
        add(v.shoulder_dynamic_fov);
        add(static_cast<uint64_t>(v.shoulder_fov));
        add(v.shoulder_action_camera);
        add(v.shoulder_quick_adjust);add(v.gamepad_cycle_view);
        add(v.shoulder_idle_cinema);add(static_cast<uint64_t>(v.shoulder_idle_delay_s));
        add(v.action_compensation);add(v.attack_compensation);add(v.flight_dynamic_chase);add(v.enable_first_person);add(v.enable_shoulder);
        add(sensory_open_);add(v.fp_autofocus_dof_enabled);
        add(v.fp_listener_at_eye);
        add(static_cast<uint64_t>(wuwa_fp_sensory::panini_state.load()));
        add(static_cast<uint64_t>(std::lround(v.fp_panini_strength*100)));
        add(static_cast<uint64_t>(std::lround(v.fp_autofocus_dof_strength*100)));
        add(v.combat_view_mode);add(v.fp_headbob_strength);
        add(v.soaring_camera);add(static_cast<uint64_t>(v.soaring_intensity));add(v.soaring_takeoff_shot);
        add(v.motorcycle_camera);add(static_cast<uint64_t>(v.motorcycle_intensity));add(v.motorcycle_auto_follow);
        add(v.mecha_camera);add(static_cast<uint64_t>(v.mecha_intensity));
        add(observer_eye_stabilized.load());
        if(page_==Page::general||diag_visible())add(diagnostics.revision());
        if(diag_visible())add(wuwa_auto_skin::get_status().revision);
        add(v.shoulder_center);
        add(static_cast<uint64_t>(v.shoulder_height_tenths_cm+250));
        for(bool n:{v.follow_character,v.full_head_rotation,v.shoulder_right,v.combat_original,v.hide_head,v.body_follow_camera,v.character_facing_view,recording_,invalid_binding_})add(n);
        add(static_cast<uint64_t>(combat_status.load()));
        add(static_cast<uint64_t>(page_));add(static_cast<uint64_t>(follow_state.load()));
        add(static_cast<uint64_t>(follow_drift_degrees.load()));add(swimming_auto_follow.load());
        const auto ext_tabs=wuwa_ext_host::registry.snapshot_tabs();
        add(static_cast<uint64_t>(ext_tabs.size()));
        if(page_==Page::extension){add(static_cast<uint64_t>(ext_scroll_y_));add(GetTickCount64()/250ULL);}
#ifdef WUWA_DEVELOPER
        add(wuwa_developer::store.revision());add(developer_page_);add(wuwa_developer::action_result.load());if(page_==Page::developer)add(wuwa_developer::telemetry_tick()/100);
#endif
        return value;
    }
    void invalidate(uint64_t visual){
        last_visual_=visual;
        const int lang=store.get().language;
        if(window_){position();SetWindowTextW(window_,wuwa_settings_text::get(wuwa_settings_text::Id::title,lang));InvalidateRect(window_,nullptr,FALSE);}
        if(hud_map_window_){SetWindowTextW(hud_map_window_,wuwa_settings_text::get(wuwa_settings_text::Id::hud_map_title,lang));if(IsWindowVisible(hud_map_window_))InvalidateRect(hud_map_window_,nullptr,FALSE);}
        if(diag_window_){SetWindowTextW(diag_window_,wuwa_settings_text::get(wuwa_settings_text::Id::diag_title,lang));if(IsWindowVisible(diag_window_))InvalidateRect(diag_window_,nullptr,FALSE);}
    }
    void invalidate(){invalidate(fingerprint());}
    void paint(){
        PAINTSTRUCT ps{};const auto target=BeginPaint(window_,&ps);RECT client{};GetClientRect(window_,&client);
        const auto buffer=CreateCompatibleDC(target);
        HBITMAP bitmap=nullptr;
        if(buffer&&client.right>0&&client.bottom>0){
            BITMAPINFO header{};header.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);header.bmiHeader.biWidth=client.right;header.bmiHeader.biHeight=-client.bottom;
            header.bmiHeader.biPlanes=1;header.bmiHeader.biBitCount=32;header.bmiHeader.biCompression=BI_RGB;
            void* pixels=nullptr;bitmap=CreateDIBSection(buffer,&header,DIB_RGB_COLORS,&pixels,nullptr,0);
        }
        if(buffer&&bitmap){
            const auto prior=SelectObject(buffer,bitmap);const int saved=SaveDC(buffer);
            SetGraphicsMode(buffer,GM_ADVANCED);const XFORM scale{float(client.right)/width,0,0,float(client.bottom)/page_height(page_,sensory_open_,eye_advanced_open_),0,0};
            SetWorldTransform(buffer,&scale);draw(buffer,recording_,invalid_binding_,page_,recording_target_,languages_open_
#ifdef WUWA_DEVELOPER
                ,developer_page_
#else
                ,0
#endif
                ,diag_visible(),ext_scroll_y_,&ext_scroll_max_,&ext_scroll_region_,sensory_open_,eye_advanced_open_
            );if(focus_active_)draw_focus(buffer);RestoreDC(buffer,saved);
            BitBlt(target,0,0,client.right,client.bottom,buffer,0,0,SRCCOPY);SelectObject(buffer,prior);
        }else{
            const int saved=SaveDC(target);SetGraphicsMode(target,GM_ADVANCED);
            const XFORM scale{float(client.right)/width,0,0,float(client.bottom)/page_height(page_,sensory_open_,eye_advanced_open_),0,0};SetWorldTransform(target,&scale);
            draw(target,recording_,invalid_binding_,page_,recording_target_,false
#ifdef WUWA_DEVELOPER
                ,developer_page_
#else
                ,0
#endif
                ,diag_visible(),ext_scroll_y_,&ext_scroll_max_,&ext_scroll_region_,sensory_open_,eye_advanced_open_
            );if(focus_active_)draw_focus(target);RestoreDC(target,saved);
        }
        ext_scroll_y_=std::clamp(ext_scroll_y_,0,ext_scroll_max_);
        if(bitmap)DeleteObject(bitmap);if(buffer)DeleteDC(buffer);++paint_count;EndPaint(window_,&ps);
    }
    POINT pointer(LPARAM data)const{
        RECT client{};GetClientRect(window_,&client);
        return {static_cast<short>(LOWORD(data))*width/(std::max)(1L,client.right),
            static_cast<short>(HIWORD(data))*page_height(page_,sensory_open_,eye_advanced_open_)/(std::max)(1L,client.bottom)};
    }
    void change(int x){
        if(drag_<0)return;auto v=store.get();const int n=std::clamp(x-36,0,448);
        if(drag_==0){if(!v.enable_first_person)return;v.fov=50+(n*90+224)/448;}
        else if(drag_==1){if(!v.enable_first_person||observer_eye_stabilized.load())return;v.shake=(n*100+224)/448;}
        else if(drag_==2){if(!v.enable_first_person)return;v.follow_stability=(n*100+224)/448;}
        else if(drag_==3){if(!v.enable_first_person)return;v.face_motion=(n*100+224)/448;}
        else if(drag_==5){if(!v.immersive_hud)return;v.hud_scale=60+(n*60+224)/448;}
        else if(drag_==6){if(!v.enable_shoulder)return;v.shoulder_distance_cm=110+(n*190+224)/448;}
        else if(drag_==7){if(!v.enable_shoulder)return;const int position=(n*120+224)/448-60;
            v.shoulder_lateral_cm=std::abs(position);v.shoulder_center=position==0;
            if(position)v.shoulder_right=position<0;
        }
        else if(drag_==8){if(!v.enable_shoulder)return;v.shoulder_height_tenths_cm=-250+(n*500+224)/448;}
        else if(drag_==9){if(!v.enable_shoulder)return;v.shoulder_fov=50+(n*70+224)/448;}
        else if(drag_==idle_turn_drag){
            if(!idle_turn_slider_enabled(v))return;
            v.idle_turn_speed_dps=n<16?0:std::clamp(90+((n-16)*450+216)/432,90,540);
        }
        else if(drag_==11){if(!v.soaring_camera)return;v.soaring_intensity=(n*150+224)/448;}
        else if(drag_==12){if(!v.motorcycle_camera)return;v.motorcycle_intensity=(n*150+224)/448;}
        else if(drag_==19){if(!v.mecha_camera)return;v.mecha_intensity=(n*150+224)/448;}
        else if(drag_==14&&v.fp_autofocus_dof_enabled)v.fp_autofocus_dof_strength=(10+(n*90+224)/448)*.01f;
        else if(drag_==17)v.fp_headbob_strength=(n*100+224)/448;
        else if(drag_==18&&wuwa_fp_sensory::panini_state.load()!=wuwa_fp_sensory::PaniniState::off)v.fp_panini_strength=(5+(n*45+224)/448)*.01f;
        else if(drag_==15){
            if(!v.enable_first_person||!v.hide_head)return;
            if(!v.eye_custom_offset){const auto pt=eye_preset_tenths(v.eye_height);v.eye_forward_tenths_cm=pt[0];v.eye_vertical_tenths_cm=pt[1];}
            v.eye_custom_offset=true;
            v.eye_forward_tenths_cm=eye_forward_min_tenths+(n*(eye_forward_max_tenths-eye_forward_min_tenths)+224)/448;
        }
        else if(drag_==16){
            if(!v.enable_first_person||!v.hide_head)return;
            if(!v.eye_custom_offset){const auto pt=eye_preset_tenths(v.eye_height);v.eye_forward_tenths_cm=pt[0];v.eye_vertical_tenths_cm=pt[1];}
            v.eye_custom_offset=true;
            v.eye_vertical_tenths_cm=eye_vertical_min_tenths+(n*(eye_vertical_max_tenths-eye_vertical_min_tenths)+224)/448;
        }
        store.set(v);dirty_=true;invalidate();
    }
    void click(int x,int y){
        const int controls_footer=page_height(page_,sensory_open_,eye_advanced_open_)-footer_height;
        if(contains({close_left,14,500,48},x,y)){close();return;}
        if(page_==Page::general){
            if(contains({288,122,486,158},x,y)){languages_open_=!languages_open_;invalidate();return;}
            if(languages_open_){
                languages_open_=false;
                if(contains({288,162,486,371},x,y)){
                    auto v=store.get();v.language=(y-162)/35;store.set(v);dirty_=true;
                }
                invalidate();return;
            }
        }
        const auto ext_tabs=wuwa_ext_host::registry.snapshot_tabs();
        if(page_==Page::extension&&ext_tabs.empty())page_=Page::first_person;
#ifndef WUWA_DEVELOPER
        if(!ext_tabs.empty()){
            if(navigation_at(module_rects,x,y)==0){
                if(page_==Page::extension){
                    page_=last_camera_page_;
                    recording_=invalid_binding_=false;
                    invalidate();
                }
                return;
            }
            if(navigation_at(module_rects,x,y)==1){
                if(page_!=Page::extension){
                    last_camera_page_=page_;
                    close_hud_map();close_diag_window();
                    page_=Page::extension;ext_scroll_y_=ext_scroll_max_=0;ext_scroll_region_={};recording_=invalid_binding_=false;
                    invalidate();
                }
                return;
            }
        }
#endif
        if(page_==Page::extension&&!ext_tabs.empty()){
            const int ch=page_height(Page::extension);
            if(wuwa_gdi_ext::contains({20,ch-62,500,ch-32},x,y)){
                if(ext_tabs[0].desc.reset_tab)ext_tabs[0].desc.reset_tab(ext_tabs[0].desc.user_data);
                ext_scroll_y_=ext_scroll_max_=0;ext_scroll_region_={};invalidate();return;
            }
            const auto v_ext=store.get();
            const wuwa_gdi_ext::PanelFonts fonts(v_ext.language);
            const auto res=wuwa_gdi_ext::render_extension_tab(ext_tabs[0],nullptr,fonts,
                static_cast<uint32_t>(std::clamp(v_ext.language,0,5)),ext_scroll_y_,true,x,y);
            if(wuwa_ext_host::close_panel_requested.exchange(false,std::memory_order_relaxed)){close();return;}
            ext_scroll_max_=res.scroll_max;
            ext_scroll_y_=res.scroll_offset;
            ext_scroll_region_=res.scroll_region;
            invalidate();return;
        }
#ifdef WUWA_DEVELOPER
        if(contains({20,58,500,92},x,y)){
            const auto next=x<136?Page::general:x<256?Page::first_person:x<376?Page::shoulder:Page::developer;
            if(page_!=next){if(next!=Page::general){close_hud_map();close_diag_window();}page_=next;recording_=invalid_binding_=false;if(next==Page::developer)wuwa_developer::store.checkpoint();invalidate();}return;
        }
#else
        if(contains({20,58,500,92},x,y)){
            const int tab=navigation_at(camera_tab_rects,x,y);
            if(tab<0)return;
            const auto next=tab==0?Page::general:tab==1?Page::first_person:Page::shoulder;
            if(page_!=next){if(next!=Page::general){close_hud_map();close_diag_window();}page_=next;last_camera_page_=next;recording_=invalid_binding_=false;invalidate();}return;
        }
#endif
#ifdef WUWA_DEVELOPER
        if(page_==Page::developer){(void)developer_click(x,y);return;}
#endif
        auto v=store.get();bool changed{};
        if(contains({20,controls_footer+56,500,controls_footer+86},x,y)){
            reset_page(v,page_);
            if(page_==Page::first_person){eye_advanced_open_=false;}
            changed=true;
        }else if(page_==Page::first_person){
            const int o=module_offset;
            const int eye_adv=eye_advanced_offset(v,sensory_open_,eye_advanced_open_);
            if(v.enable_first_person&&contains(sensory_button,x,y)){sensory_open_=!sensory_open_;invalidate();return;}
            if(contains({20,116,500,170},x,y)){v.enable_first_person=!v.enable_first_person;changed=true;}
            else if(v.enable_first_person&&sensory_open_){
                const int row=sensory_top;
                if(contains({34,row-4,486,row+26},x,y)){v.fp_autofocus_dof_enabled=!v.fp_autofocus_dof_enabled;changed=true;}
                else if(v.fp_autofocus_dof_enabled&&contains({32,row+26,488,row+50},x,y))drag_=14;
                else if(contains({32,row+106,488,row+130},x,y))drag_=17;
                else if(contains({34,row+134,486,row+164},x,y)){v.fp_listener_at_eye=!v.fp_listener_at_eye;changed=true;}
                else if(contains({34,row+170,486,row+200},x,y)){
                    using namespace wuwa_fp_sensory;
                    panini_state=panini_state.load()==PaniniState::off?PaniniState::allowed:PaniniState::off;
                    invalidate();return;
                }
                else if(wuwa_fp_sensory::panini_state.load()!=wuwa_fp_sensory::PaniniState::off&&contains({32,row+200,488,row+224},x,y))drag_=18;
            }
            else if(v.enable_first_person){
                const int body_off=eye_adv_bar+eye_adv;
                if(contains({308,122+o,486,152+o},x,y)){v.dot_crosshair=!v.dot_crosshair;changed=true;}
                else if(contains({34,154+o,254,190+o},x,y)){v.hide_head=!v.hide_head;if(!v.hide_head)eye_advanced_open_=false;changed=true;}
                else if(contains({264,154+o,486,190+o},x,y)){v.hide_hair=!v.hide_hair;changed=true;}
                else if(y>=222+o&&y<=258+o){for(int i=0;i<3;++i)if((i==0||v.hide_head)&&contains({34+i*154,222+o,178+i*154,258+o},x,y)){
                    v.eye_height=i;v.eye_custom_offset=false;const auto pt=eye_preset_tenths(i);v.eye_forward_tenths_cm=pt[0];v.eye_vertical_tenths_cm=pt[1];changed=true;
                }}
                else if(v.hide_head&&contains({34,266+o,486,294+o},x,y)){eye_advanced_open_=!eye_advanced_open_;invalidate();return;}
                else if(eye_adv>0&&contains({32,320+o,488,344+o},x,y))drag_=15;
                else if(eye_adv>0&&contains({32,368+o,488,392+o},x,y))drag_=16;
                else if(!v.hide_head&&contains({34,308+o+body_off,178,344+o+body_off},x,y)){v.body_follow_camera=false;changed=true;}
                else if(contains({188,308+o+body_off,332,344+o+body_off},x,y)||contains({342,308+o+body_off,486,344+o+body_off},x,y)){
                    v.body_follow_camera=true;v.body_follow_mode=x>=342?1:0;changed=true;
                }
                else if(contains({32,394+o+body_off,488,418+o+body_off},x,y))drag_=0;
                else if(!observer_eye_stabilized.load()&&contains({32,442+o+body_off,488,466+o+body_off},x,y))drag_=1;
                else if(idle_turn_slider_enabled(v)&&contains({32,idle_turn_slider_y-12+eye_adv,488,idle_turn_slider_y+12+eye_adv},x,y))drag_=idle_turn_drag;
                else if(v.hide_head&&!v.full_head_rotation&&contains({34,626+o+body_off,254,662+o+body_off},x,y)){
                    v.action_compensation=!v.action_compensation;changed=true;
                }
                else if(v.hide_head&&!v.full_head_rotation&&contains({264,626+o+body_off,486,662+o+body_off},x,y)){
                    v.attack_compensation=!v.attack_compensation;changed=true;
                }
                else{
                    for(int i=0;i<3;++i)if(contains({34+i*154,552+o+body_off,178+i*154,588+o+body_off},x,y)){
                        v.follow_character=false;v.full_head_rotation=false;
                        if(i==1)v.follow_character=true;else if(i==2)v.full_head_rotation=true;changed=true;
                    }
                    const int smoothing_y=702+o+body_off,amount_y=746+o+body_off;
                    if(v.follow_character&&!v.full_head_rotation&&contains({32,smoothing_y-12,488,smoothing_y+12},x,y))drag_=2;
                    else if(v.follow_character&&!v.full_head_rotation&&contains({32,amount_y-12,488,amount_y+12},x,y))drag_=3;
                }
            }
        }else if(page_==Page::shoulder){
            const int o=module_offset;
            if(contains({20,116,500,170},x,y)){v.enable_shoulder=!v.enable_shoulder;changed=true;}
            else if(v.enable_shoulder){
                if(contains({34,540+o,486,576+o},x,y)){v.shoulder_action_camera=!v.shoulder_action_camera;changed=true;}
                if(contains({34,608+o,486,644+o},x,y)){v.shoulder_quick_adjust=!v.shoulder_quick_adjust;changed=true;}
                if(contains({34,700+o,344,738+o},x,y)){v.shoulder_idle_cinema=!v.shoulder_idle_cinema;changed=true;}
                else if(v.shoulder_idle_cinema&&contains({354,702+o,392,736+o},x,y)&&v.shoulder_idle_delay_s>5){v.shoulder_idle_delay_s=std::max(5,v.shoulder_idle_delay_s-5);changed=true;}
                else if(v.shoulder_idle_cinema&&contains({448,702+o,486,736+o},x,y)&&v.shoulder_idle_delay_s<60){v.shoulder_idle_delay_s=std::min(60,v.shoulder_idle_delay_s+5);changed=true;}
                if(contains({342,440+o,486,472+o},x,y)){v.shoulder_fov=0;changed=true;}
                if(contains({32,318+o,488,342+o},x,y))drag_=8;
                else if(contains({32,252+o,488,276+o},x,y))drag_=6;
                else if(contains({32,384+o,488,408+o},x,y))drag_=7;
                else if(contains({32,476+o,488,500+o},x,y))drag_=9;
                if(contains({34,158+o,178,202+o},x,y)){v.shoulder_right=false;v.shoulder_center=false;if(!v.shoulder_lateral_cm)v.shoulder_lateral_cm=40;changed=true;}
                else if(contains({188,158+o,332,202+o},x,y)){v.shoulder_center=true;changed=true;}
                else if(contains({342,158+o,486,202+o},x,y)){v.shoulder_right=true;v.shoulder_center=false;if(!v.shoulder_lateral_cm)v.shoulder_lateral_cm=40;changed=true;}
            }
        }else if(page_==Page::general){
            if(contains({180,settings_key_y,402,settings_key_y+34},x,y)){recording_target_=1;recording_=true;invalid_binding_=false;invalidate();return;}
            if(contains({414,settings_key_y,486,settings_key_y+34},x,y)){
                recording_=false;invalid_binding_=!assign_keyboard_binding_at(v,1,{static_cast<uint32_t>(0x7a),0});
                if(!invalid_binding_){store.set(v);dirty_=true;invalidate();}else invalidate();return;
            }
            if(contains({386,ui_scale_y-6,430,ui_scale_y+28},x,y)||contains({440,ui_scale_y-6,486,ui_scale_y+28},x,y)){
                if(contains({386,ui_scale_y-6,430,ui_scale_y+28},x,y)&&v.ui_scale_percent>75)v.ui_scale_percent-=5;
                else if(contains({440,ui_scale_y-6,486,ui_scale_y+28},x,y)&&v.ui_scale_percent<250)v.ui_scale_percent+=5;
                else return;
                store.set(v);dirty_=true;invalidate();return;
            }
            const auto h=hud_layout(v);
            if(contains({180,h.combat+combat_key_y,402,h.combat+combat_key_y+34},x,y)){recording_target_=0;recording_=true;invalid_binding_=false;invalidate();return;}
            if(contains({414,h.combat+combat_key_y,486,h.combat+combat_key_y+34},x,y)){
                recording_=false;invalid_binding_=!assign_keyboard_binding_at(v,0,{static_cast<uint32_t>('Z'),0});
                if(!invalid_binding_){store.set(v);dirty_=true;invalidate();}else invalidate();return;
            }
            bool combat_hit=false;
            for(int i=0;i<4;++i){
                if(contains({34+i*116,h.combat+combat_options_y,138+i*116,h.combat+combat_options_y+36},x,y)){set_combat_view_mode(v,i);changed=true;combat_hit=true;break;}
            }
            if(combat_hit){}
            else if(contains({34,h.combat+combat_gamepad_y-4,486,h.combat+combat_gamepad_y+26},x,y)){v.gamepad_cycle_view=!v.gamepad_cycle_view;changed=true;}
            else if(contains({34,h.soar_row-4,486,h.soar_row+24},x,y)){v.soaring_camera=!v.soaring_camera;changed=true;}
            else if(v.soaring_camera&&contains({32,h.soar_sub+18,488,h.soar_sub+42},x,y))drag_=11;
            else if(contains({34,h.motor_row-4,486,h.motor_row+24},x,y)){v.motorcycle_camera=!v.motorcycle_camera;changed=true;}
            else if(v.motorcycle_camera&&contains({32,h.motor_sub+18,488,h.motor_sub+42},x,y))drag_=12;
            else if(contains({34,h.mecha_row-4,486,h.mecha_row+24},x,y)){v.mecha_camera=!v.mecha_camera;changed=true;}
            else if(v.mecha_camera&&contains({32,h.mecha_sub+18,488,h.mecha_sub+42},x,y))drag_=19;
            else if(contains({340,h.diag+14,486,h.diag+50},x,y)){toggle_diag_window();return;}
            else if(contains({34,298,486,330},x,y)){v.immersive_hud=!v.immersive_hud;changed=true;}
            else if(v.immersive_hud){
                if(contains({34,338,254,374},x,y)){v.hud_auto_hide=false;changed=true;}
                else if(contains({266,338,486,374},x,y)){v.hud_auto_hide=true;changed=true;}
                else if(v.hud_auto_hide&&contains({386,384,432,420},x,y)&&v.hud_hide_delay>1){--v.hud_hide_delay;changed=true;}
                else if(v.hud_auto_hide&&contains({440,384,486,420},x,y)&&v.hud_hide_delay<30){++v.hud_hide_delay;changed=true;}
                else{
                    for(int i=0;i<4;++i)if(contains({34+i*116,h.mode,138+i*116,h.mode+36},x,y)){v.hud_hide_mode=i;if(i!=3)close_hud_map();changed=true;}
                    if(v.hud_hide_mode==3&&contains({34,h.items,486,h.items+40},x,y)){toggle_hud_map();return;}
                    if(contains({32,h.scale+20,488,h.scale+44},x,y))drag_=5;
                    else if(contains({34,h.shortcut-4,486,h.shortcut+26},x,y)){
                        if(v.hud_shortcuts){v.hud_shortcuts=false;invalid_binding_=false;changed=true;}
                        else if(hud_shortcuts_conflict(v)){invalid_binding_=true;invalidate();return;}
                        else{v.hud_shortcuts=true;invalid_binding_=false;changed=true;}
                    }
                    else if(v.hud_shortcuts&&contains({180,h.reveal_row,402,h.reveal_row+34},x,y)){
                        recording_target_=2;recording_=true;invalid_binding_=false;invalidate();return;
                    }
                    else if(v.hud_shortcuts&&contains({414,h.reveal_row,486,h.reveal_row+34},x,y)){
                        recording_=false;invalid_binding_=!assign_keyboard_binding_at(v,2,{static_cast<uint32_t>(VK_MENU),0});
                        if(!invalid_binding_)changed=true;else invalidate();
                    }
                    else if(v.hud_shortcuts&&contains({180,h.hide_row,402,h.hide_row+34},x,y)){
                        recording_target_=3;recording_=true;invalid_binding_=false;invalidate();return;
                    }
                    else if(v.hud_shortcuts&&contains({414,h.hide_row,486,h.hide_row+34},x,y)){
                        recording_=false;invalid_binding_=!assign_keyboard_binding_at(v,3,{static_cast<uint32_t>(VK_OEM_3),0});
                        if(!invalid_binding_)changed=true;else invalidate();
                    }
                }
            }
        }
        if(changed){store.set(v);dirty_=true;if(v.hud_hide_mode!=3||!v.immersive_hud)close_hud_map();else if(hud_map_visible())InvalidateRect(hud_map_window_,nullptr,FALSE);invalidate();}
        if(drag_>=0){drag_x_=x;change(x);}
    }
    bool hud_map_visible()const{return hud_map_window_&&IsWindowVisible(hud_map_window_);}
    void close_hud_map(){if(hud_map_window_)ShowWindow(hud_map_window_,SW_HIDE);}
    void position_hud_map(){
        if(!hud_map_window_||!owner_)return;
        RECT owner{},panel_r{};if(!GetWindowRect(owner_,&owner))return;
        MONITORINFO info{sizeof(info)};const bool bounded=GetMonitorInfoW(MonitorFromWindow(owner_,MONITOR_DEFAULTTONEAREST),&info)!=FALSE;
        float scale=static_cast<float>(std::clamp(store.get().ui_scale_percent,75,250))/100.0f;
        if(bounded){
            const int max_w=static_cast<int>(info.rcWork.right-info.rcWork.left),max_h=static_cast<int>(info.rcWork.bottom-info.rcWork.top);
            scale=(std::min)(scale,(std::min)(static_cast<float>(max_w)/hud_map_width,static_cast<float>(max_h)/hud_map_height));
        }
        const int w=(std::max)(1,static_cast<int>(std::lround(hud_map_width*scale)));
        const int h=(std::max)(1,static_cast<int>(std::lround(hud_map_height*scale)));
        LONG x=(owner.left+owner.right-w)/2,y=(owner.top+owner.bottom-h)/2;
        if(window_&&GetWindowRect(window_,&panel_r)){
            if(!bounded||panel_r.left-w-12>=info.rcWork.left){x=panel_r.left-w-12;y=panel_r.top+80;}
            else if(panel_r.right+12+w<=info.rcWork.right){x=panel_r.right+12;y=panel_r.top+80;}
        }
        if(bounded){x=std::clamp(x,info.rcWork.left,info.rcWork.right-w);y=std::clamp(y,info.rcWork.top,info.rcWork.bottom-h);}
        RECT current{};
        if(GetWindowRect(hud_map_window_,&current)&&current.left==x&&current.top==y&&current.right-current.left==w&&current.bottom-current.top==h){
            apply_hud_map_region();return;
        }
        SetWindowPos(hud_map_window_,HWND_TOPMOST,x,y,w,h,SWP_NOACTIVATE|SWP_NOOWNERZORDER);
        apply_hud_map_region();
    }
    void apply_hud_map_region(){
        if(!hud_map_window_)return;
        RECT wr{};if(!GetWindowRect(hud_map_window_,&wr))return;
        const int ww=wr.right-wr.left,hh=wr.bottom-wr.top;
        if(ww<=0||hh<=0||(ww==hud_map_round_w_&&hh==hud_map_round_h_))return;
        const int radius=std::clamp(static_cast<int>(std::lround(18.0f*static_cast<float>(ww)/hud_map_width)),10,48);
        const HRGN region=CreateRoundRectRgn(0,0,ww+1,hh+1,radius,radius);
        if(!region)return;
        if(SetWindowRgn(hud_map_window_,region,TRUE)){hud_map_round_w_=ww;hud_map_round_h_=hh;}else DeleteObject(region);
    }
    void open_hud_map(){
        if(!window_||!owner_)return;
        if(!hud_map_window_){
            WNDCLASSW wc{};wc.lpfnWndProc=&hud_map_procedure;wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=hud_map_class;
            if(!RegisterClassW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return;
            hud_map_window_=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,hud_map_class,
                wuwa_settings_text::get(wuwa_settings_text::Id::hud_map_title,store.get().language),WS_POPUP,
                0,0,hud_map_width,hud_map_height,owner_,nullptr,wc.hInstance,this);
            if(!hud_map_window_)return;
            hud_map_round_w_=hud_map_round_h_=0;
        }
        SetWindowTextW(hud_map_window_,wuwa_settings_text::get(wuwa_settings_text::Id::hud_map_title,store.get().language));
        hud_map_focus_=0;
        position_hud_map();ShowWindow(hud_map_window_,SW_SHOWNOACTIVATE);InvalidateRect(hud_map_window_,nullptr,FALSE);
    }
    void toggle_hud_map(){if(hud_map_visible())close_hud_map();else open_hud_map();}
    void toggle_hud_map_item(int index){
        auto v=store.get();
        if(!v.immersive_hud||v.hud_hide_mode!=3||index<0||index>=9)return;
        if(index==7)v.plot_clean_ui=!v.plot_clean_ui;
        else if(index==8)v.hud_custom_mask^=128;
        else v.hud_custom_mask^=1<<index;
        store.set(v);dirty_=true;
        if(hud_map_window_)InvalidateRect(hud_map_window_,nullptr,FALSE);
        invalidate();
    }
    void move_hud_map_focus(WORD dirs){
        if(hud_map_focus_<0||hud_map_focus_>=9)hud_map_focus_=0;
        const POINT origin=center_of(hud_map_item_rect(hud_map_focus_));
        int best=-1;long long best_score=-1;
        for(int i=0;i<9;++i){
            if(i==hud_map_focus_)continue;
            const POINT c=center_of(hud_map_item_rect(i));
            long long primary{},side{};
            if(dirs&XINPUT_GAMEPAD_DPAD_UP){primary=static_cast<long long>(origin.y)-c.y;side=static_cast<long long>(c.x)-origin.x;}
            else if(dirs&XINPUT_GAMEPAD_DPAD_DOWN){primary=static_cast<long long>(c.y)-origin.y;side=static_cast<long long>(c.x)-origin.x;}
            else if(dirs&XINPUT_GAMEPAD_DPAD_LEFT){primary=static_cast<long long>(origin.x)-c.x;side=static_cast<long long>(c.y)-origin.y;}
            else if(dirs&XINPUT_GAMEPAD_DPAD_RIGHT){primary=static_cast<long long>(c.x)-origin.x;side=static_cast<long long>(c.y)-origin.y;}
            else return;
            if(primary<=4)continue;
            if(side<0)side=-side;
            const long long score=primary*primary+side*side*4;
            if(best_score<0||score<best_score){best_score=score;best=i;}
        }
        if(best<0)return;
        hud_map_focus_=best;
        if(hud_map_window_)InvalidateRect(hud_map_window_,nullptr,FALSE);
    }
    void click_hud_map(int x,int y){
        if(contains({664,8,748,44},x,y)){close_hud_map();return;}
        for(int i=0;i<9;++i)if(contains(hud_map_item_rect(i),x,y)){hud_map_focus_=i;toggle_hud_map_item(i);return;}
    }
    void paint_hud_map(){
        PAINTSTRUCT ps{};const auto dc=BeginPaint(hud_map_window_,&ps);
        RECT client{};GetClientRect(hud_map_window_,&client);
        const int cw=client.right,ch=client.bottom;
        bool painted=false;
        if(dc&&cw>0&&ch>0){
            const auto mem=CreateCompatibleDC(dc);
            BITMAPINFO header{};header.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);header.bmiHeader.biWidth=cw;header.bmiHeader.biHeight=-ch;
            header.bmiHeader.biPlanes=1;header.bmiHeader.biBitCount=32;header.bmiHeader.biCompression=BI_RGB;
            void* pixels=nullptr;
            const auto bmp=mem?CreateDIBSection(mem,&header,DIB_RGB_COLORS,&pixels,nullptr,0):nullptr;
            if(mem&&bmp){
                const auto prev=SelectObject(mem,bmp);
                const int saved=SaveDC(mem);
                SetGraphicsMode(mem,GM_ADVANCED);
                const XFORM scale{static_cast<float>(cw)/hud_map_width,0,0,static_cast<float>(ch)/hud_map_height,0,0};
                SetWorldTransform(mem,&scale);
                draw_hud_map(mem,hud_map_focus_);
                RestoreDC(mem,saved);
                BitBlt(dc,0,0,cw,ch,mem,0,0,SRCCOPY);
                SelectObject(mem,prev);
                painted=true;
            }
            if(bmp)DeleteObject(bmp);if(mem)DeleteDC(mem);
        }
        if(!painted)draw_hud_map(dc,hud_map_focus_);
        EndPaint(hud_map_window_,&ps);
    }
    static LRESULT CALLBACK hud_map_procedure(HWND h,UINT msg,WPARAM key,LPARAM data){
        auto* self=reinterpret_cast<Panel*>(GetWindowLongPtrW(h,GWLP_USERDATA));
        if(msg==WM_NCCREATE){self=static_cast<Panel*>(reinterpret_cast<CREATESTRUCTW*>(data)->lpCreateParams);
            self->hud_map_window_=h;SetWindowLongPtrW(h,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(self));}
        if(!self)return DefWindowProcW(h,msg,key,data);
        if(msg==WM_MOUSEACTIVATE)return MA_NOACTIVATE;
#ifndef WUWA_SIDE_FIXTURE
        if(!self->dispatching_pointer_&&(msg==WM_LBUTTONDOWN||msg==WM_LBUTTONUP||msg==WM_MOUSEMOVE)){
            self->poll_pointer();return 0;
        }
#endif
        if(msg==WM_ERASEBKGND)return 1;
        if(msg==WM_SETCURSOR){SetCursor(LoadCursorW(nullptr,MAKEINTRESOURCEW(32512)));return TRUE;}
        if(msg==WM_PAINT){self->paint_hud_map();return 0;}
        if(msg==WM_LBUTTONDOWN){
            RECT client{};GetClientRect(h,&client);
            const int x=client.right>0?static_cast<short>(LOWORD(data))*hud_map_width/client.right:static_cast<short>(LOWORD(data));
            const int y=client.bottom>0?static_cast<short>(HIWORD(data))*hud_map_height/client.bottom:static_cast<short>(HIWORD(data));
            self->click_hud_map(x,y);return 0;
        }
        if(msg==WM_CLOSE){self->close_hud_map();return 0;}
        return DefWindowProcW(h,msg,key,data);
    }
    bool diag_visible()const{return diag_window_&&IsWindowVisible(diag_window_);}
    void close_diag_window(){if(diag_window_)ShowWindow(diag_window_,SW_HIDE);}
    void position_diag_window(){
        if(!diag_window_||!owner_)return;
        RECT owner{},panel_r{};if(!GetWindowRect(owner_,&owner))return;
        MONITORINFO info{sizeof(info)};const bool bounded=GetMonitorInfoW(MonitorFromWindow(owner_,MONITOR_DEFAULTTONEAREST),&info)!=FALSE;
        float scale=static_cast<float>(std::clamp(store.get().ui_scale_percent,75,250))/100.0f;
        if(bounded){
            const int max_w=static_cast<int>(info.rcWork.right-info.rcWork.left),max_h=static_cast<int>(info.rcWork.bottom-info.rcWork.top);
            scale=(std::min)(scale,(std::min)(static_cast<float>(max_w)/diag_width,static_cast<float>(max_h)/diag_height));
        }
        const int w=(std::max)(1,static_cast<int>(std::lround(diag_width*scale)));
        const int h=(std::max)(1,static_cast<int>(std::lround(diag_height*scale)));
        LONG x=(owner.left+owner.right-w)/2,y=(owner.top+owner.bottom-h)/2;
        if(window_&&GetWindowRect(window_,&panel_r)){
            if(!bounded||panel_r.right+12+w<=info.rcWork.right){x=panel_r.right+12;y=panel_r.top+80;}
            else if(panel_r.left-w-12>=info.rcWork.left){x=panel_r.left-w-12;y=panel_r.top+80;}
        }
        if(bounded){x=std::clamp(x,info.rcWork.left,info.rcWork.right-w);y=std::clamp(y,info.rcWork.top,info.rcWork.bottom-h);}
        RECT current{};
        if(GetWindowRect(diag_window_,&current)&&current.left==x&&current.top==y&&current.right-current.left==w&&current.bottom-current.top==h)return;
        SetWindowPos(diag_window_,HWND_TOPMOST,x,y,w,h,SWP_NOACTIVATE|SWP_NOOWNERZORDER);
    }
    void open_diag_window(){
        if(!window_||!owner_)return;
        if(!diag_window_){
            WNDCLASSW wc{};wc.lpfnWndProc=&diag_procedure;wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=diag_class;
            if(!RegisterClassW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return;
            diag_window_=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,diag_class,
                wuwa_settings_text::get(wuwa_settings_text::Id::diag_title,store.get().language),WS_POPUP|WS_BORDER,
                0,0,diag_width,diag_height,owner_,nullptr,wc.hInstance,this);
            if(!diag_window_)return;
        }
        SetWindowTextW(diag_window_,wuwa_settings_text::get(wuwa_settings_text::Id::diag_title,store.get().language));
        position_diag_window();ShowWindow(diag_window_,SW_SHOWNOACTIVATE);InvalidateRect(diag_window_,nullptr,FALSE);
    }
    void toggle_diag_window(){if(diag_visible())close_diag_window();else open_diag_window();}
    static void draw_diag_window(HDC dc){
        using Id=wuwa_settings_text::Id;
        const auto v=store.get();
        const auto d=diagnostics.get();
        const auto tr=[&](Id id){return wuwa_settings_text::get(id,v.language);};
        RECT area{0,0,diag_width,diag_height};
        const auto bg=CreateSolidBrush(RGB(21,27,36));FillRect(dc,&area,bg);DeleteObject(bg);
        SetBkMode(dc,TRANSPARENT);
        constexpr std::array<const wchar_t*,6> fonts{L"Microsoft YaHei UI",L"Segoe UI",L"Yu Gothic UI",L"Malgun Gothic",L"Segoe UI",L"Microsoft JhengHei UI"};
        const auto face=fonts[v.language];
        const auto title_font=CreateFontW(-18,0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,face);
        const auto body_font=CreateFontW(-15,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,face);
        const auto small_font=CreateFontW(-13,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,face);
        const auto prior=SelectObject(dc,title_font?title_font:GetStockObject(DEFAULT_GUI_FONT));
        SetTextColor(dc,RGB(239,245,250));label(dc,22,16,tr(Id::diag_title));
        SelectObject(dc,small_font?small_font:GetStockObject(DEFAULT_GUI_FONT));
        SetTextColor(dc,RGB(149,169,189));
        auto widen=[&](const std::string& s){
            if(v.language==0)if(auto zh=wuwa_settings_text::diagnostic_zh(s))return std::wstring(zh);
            std::wstring w;w.reserve(s.size());for(unsigned char c:s)w.push_back(static_cast<wchar_t>(c));return w;};
        const std::wstring prof=widen(d.profile);
        RECT pr{230,18,430,38};DrawTextW(dc,prof.c_str(),-1,&pr,DT_RIGHT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
        button(dc,{442,10,520,42},tr(Id::close));
        struct Item { Id title; int state; std::wstring detail; };
        const auto st=[](bool ok,bool wait,bool off){return off?3:(ok?2:(wait?1:0));};
        const auto mask_det=widen(d.mask_detail());
        const std::wstring fac_det=d.facing_error.empty()?widen(d.facing_stage):widen(d.facing_error)+L" ("+widen(d.facing_stage)+L")";
        const std::wstring vw_det=!d.view_error.empty()?widen(d.view_error):(!d.view_caps.empty()?widen(d.view_caps):widen(d.view_stage));
        const std::wstring hd_det=d.hud_error.empty()?widen(d.hud_stage):widen(d.hud_error)+L" ("+widen(d.hud_stage)+L")";
        const std::wstring act_det=widen(d.action_code)+L"   Idle:"+(d.idle_comp_active?L"ON":L"OFF")+L"  Attack:"+(d.attack_comp_active?L"ON":L"OFF")+L"  Env:"+(d.env_active?L"ON":L"OFF");
        const std::array<Item,6> items{{
            {Id::diag_sec_base,d.camera,widen(d.base_code)},
            {Id::diag_mask,d.mask,mask_det},
            {Id::diag_sec_facing,st(d.facing_ok,d.facing_waiting,d.facing_disabled),fac_det},
            {Id::diag_sec_view,st(d.view_ok,d.view_waiting,d.view_disabled),vw_det},
            {Id::diag_sec_hud,st(d.hud_ok,d.hud_waiting,d.hud_disabled),hd_det},
            {Id::diag_sec_action,d.action,act_det}
        }};
        for(int i=0;i<6;++i){
            const int y=58+i*76;
            RECT card_r{20,y,diag_width-20,y+66};
            const auto fill=CreateSolidBrush(RGB(27,35,47));
            const auto pen=CreatePen(PS_SOLID,1,items[i].state==0?RGB(215,96,96):items[i].state==2?RGB(65,112,96):RGB(65,78,96));
            const auto ob=SelectObject(dc,fill),op=SelectObject(dc,pen);
            RoundRect(dc,card_r.left,card_r.top,card_r.right,card_r.bottom,10,10);
            SelectObject(dc,ob);SelectObject(dc,op);DeleteObject(fill);DeleteObject(pen);
            SelectObject(dc,body_font?body_font:GetStockObject(DEFAULT_GUI_FONT));
            SetTextColor(dc,RGB(232,239,246));label(dc,34,y+10,tr(items[i].title));
            const wchar_t* badge=tr(items[i].state==2?Id::diag_status_ok:items[i].state==3?Id::diag_status_off:items[i].state==1?Id::diag_status_wait:Id::diag_status_blocked);
            SetTextColor(dc,items[i].state==2?RGB(116,216,162):(items[i].state==1||items[i].state==3)?RGB(149,169,189):RGB(243,154,124));
            RECT br{360,y+10,diag_width-34,y+30};DrawTextW(dc,badge,-1,&br,DT_RIGHT|DT_VCENTER|DT_SINGLELINE);
            SelectObject(dc,small_font?small_font:GetStockObject(DEFAULT_GUI_FONT));
            SetTextColor(dc,RGB(156,173,192));
            RECT dr{34,y+36,diag_width-34,y+58};DrawTextW(dc,items[i].detail.c_str(),-1,&dr,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
        }
        SelectObject(dc,small_font?small_font:GetStockObject(DEFAULT_GUI_FONT));
        SetTextColor(dc,RGB(156,173,192));
        const auto skin=wuwa_auto_skin::get_status();
        RECT skin_area{24,516,diag_width-24,538};DrawTextW(dc,skin.detail.c_str(),-1,&skin_area,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
        label(dc,24,542,tr(Id::diag_log_hint));
        SelectObject(dc,prior);
        if(title_font)DeleteObject(title_font);if(body_font)DeleteObject(body_font);if(small_font)DeleteObject(small_font);
    }
    void paint_diag_window(){
        PAINTSTRUCT ps{};const auto dc=BeginPaint(diag_window_,&ps);
        RECT client{};GetClientRect(diag_window_,&client);
        const auto mem=CreateCompatibleDC(dc);const auto bmp=CreateCompatibleBitmap(dc,diag_width,diag_height);
        if(mem&&bmp){
            const auto prev=SelectObject(mem,bmp);draw_diag_window(mem);
            SetStretchBltMode(dc,HALFTONE);
            StretchBlt(dc,0,0,client.right,client.bottom,mem,0,0,diag_width,diag_height,SRCCOPY);
            SelectObject(mem,prev);
        }else draw_diag_window(dc);
        if(bmp)DeleteObject(bmp);if(mem)DeleteDC(mem);
        EndPaint(diag_window_,&ps);
    }
    static LRESULT CALLBACK diag_procedure(HWND h,UINT msg,WPARAM key,LPARAM data){
        auto* self=reinterpret_cast<Panel*>(GetWindowLongPtrW(h,GWLP_USERDATA));
        if(msg==WM_NCCREATE){self=static_cast<Panel*>(reinterpret_cast<CREATESTRUCTW*>(data)->lpCreateParams);
            self->diag_window_=h;SetWindowLongPtrW(h,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(self));}
        if(!self)return DefWindowProcW(h,msg,key,data);
        if(msg==WM_MOUSEACTIVATE)return MA_NOACTIVATE;
#ifndef WUWA_SIDE_FIXTURE
        if(!self->dispatching_pointer_&&(msg==WM_LBUTTONDOWN||msg==WM_LBUTTONUP||msg==WM_MOUSEMOVE)){
            self->poll_pointer();return 0;
        }
#endif
        if(msg==WM_ERASEBKGND)return 1;
        if(msg==WM_SETCURSOR){SetCursor(LoadCursorW(nullptr,MAKEINTRESOURCEW(32512)));return TRUE;}
        if(msg==WM_PAINT){self->paint_diag_window();return 0;}
        if(msg==WM_LBUTTONDOWN){
            RECT client{};GetClientRect(h,&client);
            const int x=client.right>0?static_cast<short>(LOWORD(data))*diag_width/client.right:static_cast<short>(LOWORD(data));
            const int y=client.bottom>0?static_cast<short>(HIWORD(data))*diag_height/client.bottom:static_cast<short>(HIWORD(data));
            if(contains({442,10,520,42},x,y)){self->close_diag_window();return 0;}
            return 0;
        }
        if(msg==WM_CLOSE){self->close_diag_window();return 0;}
        return DefWindowProcW(h,msg,key,data);
    }
    bool owner_active()const{
#ifdef WUWA_SIDE_FIXTURE
        if(fixture_keep_open)return true;
#endif
        return GetForegroundWindow()==owner_&&IsWindowVisible(owner_)&&!IsIconic(owner_);
    }
    static POINT center_of(const RECT& r){return {(r.left+r.right)/2,(r.top+r.bottom)/2};}
    const FocusTarget* focused_target(const std::vector<FocusTarget>& targets)const{
        for(const auto& target:targets)if(target.id==focus_id_)return &target;
        return nullptr;
    }
    static FocusId language_focus_id(int language){
        static constexpr FocusId ids[]{FocusId::Language0,FocusId::Language1,FocusId::Language2,
            FocusId::Language3,FocusId::Language4,FocusId::Language5};
        return ids[static_cast<size_t>(std::clamp(language,0,5))];
    }
    std::vector<FocusTarget> focus_targets()const{
        std::vector<FocusTarget> targets;
        const auto v=store.get();
        const auto button=[&](FocusId id,RECT r){targets.push_back({id,r,center_of(r),-1});};
        const auto slider=[&](FocusId id,RECT r,int drag){targets.push_back({id,r,POINT{},drag});};
        if(page_==Page::general&&languages_open_){
            static constexpr FocusId ids[]{FocusId::Language0,FocusId::Language1,FocusId::Language2,
                FocusId::Language3,FocusId::Language4,FocusId::Language5};
            for(int i=0;i<6;++i)button(ids[i],{288,162+i*35,486,196+i*35});
            return targets;
        }
        if(page_!=Page::general&&page_!=Page::first_person&&page_!=Page::shoulder)return targets;
        const int controls_footer=page_height(page_,sensory_open_,eye_advanced_open_)-footer_height;
        if(page_==Page::general){
            const auto h=hud_layout(v);
            button(FocusId::LanguageButton,{288,122,486,158});
            if(v.ui_scale_percent>75)button(FocusId::UiScaleMinus,{386,ui_scale_y-6,430,ui_scale_y+28});
            if(v.ui_scale_percent<250)button(FocusId::UiScalePlus,{440,ui_scale_y-6,486,ui_scale_y+28});
            button(FocusId::SettingsDefault,{414,settings_key_y,486,settings_key_y+34});
            button(FocusId::HudEnabled,{34,298,486,330});
            if(v.immersive_hud){
                button(FocusId::HudAlways,{34,338,254,374});
                button(FocusId::HudOutCombat,{266,338,486,374});
                if(v.hud_auto_hide){
                    button(FocusId::HudDelayMinus,{386,384,432,420});
                    button(FocusId::HudDelayPlus,{440,384,486,420});
                }
                const FocusId scopes[]{FocusId::HudScopeNone,FocusId::HudScopePartial,FocusId::HudScopeAll,FocusId::HudScopeCustom};
                for(int i=0;i<4;++i)button(scopes[i],{34+i*116,h.mode,34+i*116+104,h.mode+36});
                if(v.hud_hide_mode==3)button(FocusId::HudMapButton,{34,h.items,486,h.items+40});
                slider(FocusId::HudScale,{32,h.scale,488,h.scale+44},5);
                button(FocusId::HudShortcuts,{34,h.shortcut-4,486,h.shortcut+26});
            }
            button(FocusId::CycleDefault,{414,h.combat+combat_key_y,486,h.combat+combat_key_y+34});
            const FocusId combats[]{FocusId::CombatOff,FocusId::CombatFirstPersonShoulder,
                FocusId::CombatFirstPersonOriginal,FocusId::CombatAllOriginal};
            for(int i=0;i<4;++i)button(combats[i],{34+i*116,h.combat+combat_options_y,34+i*116+104,h.combat+combat_options_y+36});
            button(FocusId::GamepadCycle,{34,h.combat+combat_gamepad_y-4,486,h.combat+combat_gamepad_y+26});
            button(FocusId::Soaring,{34,h.soar_row-4,486,h.soar_row+24});
            if(v.soaring_camera)slider(FocusId::SoaringIntensity,{32,h.soar_sub,488,h.soar_sub+42},11);
            button(FocusId::Motorcycle,{34,h.motor_row-4,486,h.motor_row+24});
            if(v.motorcycle_camera)slider(FocusId::MotorcycleIntensity,{32,h.motor_sub,488,h.motor_sub+42},12);
            button(FocusId::Mecha,{34,h.mecha_row-4,486,h.mecha_row+24});
            if(v.mecha_camera)slider(FocusId::MechaIntensity,{32,h.mecha_sub,488,h.mecha_sub+42},19);
            button(FocusId::Diagnostics,{340,h.diag+14,486,h.diag+50});
        }else if(page_==Page::first_person){
            const int o=module_offset;
            const bool fp=v.enable_first_person;
            button(FocusId::FirstPersonEnabled,{20,116,500,170});
            if(fp){
                button(FocusId::FirstPersonSensory,sensory_button);
                if(sensory_open_){
                    const int y=sensory_top;
                    button(FocusId::DofEnabled,{34,y-4,486,y+26});
                    if(v.fp_autofocus_dof_enabled)slider(FocusId::DofStrength,{32,y+26,488,y+52},14);
                    slider(FocusId::Headbob,{32,y+82,488,y+130},17);
                    button(FocusId::ListenerAtEye,{34,y+134,486,y+164});
                    button(FocusId::Panini,{34,y+170,486,y+200});
                    if(wuwa_fp_sensory::panini_state.load()!=wuwa_fp_sensory::PaniniState::off)
                        slider(FocusId::PaniniStrength,{32,y+200,488,y+246},18);
                }else{
                    const int eye_adv=eye_advanced_offset(v,sensory_open_,eye_advanced_open_);
                    const int body_off=eye_adv_bar+eye_adv;
                    const int mode=v.full_head_rotation?2:v.follow_character?1:0;
                    button(FocusId::DotCrosshair,{308,122+o,486,152+o});
                    button(FocusId::HideHead,{34,154+o,254,190+o});
                    button(FocusId::HideHair,{264,154+o,486,190+o});
                    button(FocusId::EyeLow,{34,222+o,178,258+o});
                    if(v.hide_head){
                        button(FocusId::EyeMiddle,{188,222+o,332,258+o});
                        button(FocusId::EyeHigh,{342,222+o,486,258+o});
                        button(FocusId::EyeAdvanced,{34,266+o,486,294+o});
                    }
                    if(eye_adv>0){
                        slider(FocusId::EyeForward,{32,306+o,488,344+o},15);
                        slider(FocusId::EyeVertical,{32,354+o,488,392+o},16);
                    }
                    if(!v.hide_head)button(FocusId::BodyOff,{34,308+o+body_off,178,344+o+body_off});
                    button(FocusId::BodyLimits,{188,308+o+body_off,332,344+o+body_off});
                    button(FocusId::BodyFollow,{342,308+o+body_off,486,344+o+body_off});
                    slider(FocusId::Fov,{32,376+o+body_off,488,418+o+body_off},0);
                    if(!observer_eye_stabilized.load())slider(FocusId::Shake,{32,420+o+body_off,488,466+o+body_off},1);
                    if(idle_turn_slider_enabled(v))slider(FocusId::IdleTurnSpeed,
                        {32,idle_turn_slider_y-28+eye_adv,488,idle_turn_slider_y+14+eye_adv},idle_turn_drag);
                    button(FocusId::ViewStable,{34,552+o+body_off,178,588+o+body_off});
                    button(FocusId::ViewFollow,{188,552+o+body_off,332,588+o+body_off});
                    button(FocusId::ViewFull,{342,552+o+body_off,486,588+o+body_off});
                    if(mode!=2&&v.hide_head){
                        button(FocusId::ActionCompensation,{34,626+o+body_off,254,662+o+body_off});
                        button(FocusId::AttackCompensation,{264,626+o+body_off,486,662+o+body_off});
                    }
                    if(mode==1){
                        const int smoothing_y=676+o+body_off;
                        const int amount_y=smoothing_y+44;
                        slider(FocusId::FollowStability,{32,smoothing_y-30,488,smoothing_y+28},2);
                        slider(FocusId::FaceMotion,{32,amount_y-30,488,amount_y+28},3);
                    }
                }
            }
        }else if(page_==Page::shoulder){
            const int o=module_offset;
            const bool sh=v.enable_shoulder;
            button(FocusId::ShoulderEnabled,{20,116,500,170});
            if(sh){
                button(FocusId::ShoulderLeft,{34,158+o,178,202+o});
                button(FocusId::ShoulderCenter,{188,158+o,332,202+o});
                button(FocusId::ShoulderRight,{342,158+o,486,202+o});
                slider(FocusId::ShoulderDistance,{32,230+o,488,280+o},6);
                slider(FocusId::ShoulderHeight,{32,296+o,488,344+o},8);
                slider(FocusId::ShoulderPosition,{32,362+o,488,410+o},7);
                button(FocusId::ShoulderFovDefault,{342,440+o,486,472+o});
                slider(FocusId::ShoulderFov,{32,474+o,488,500+o},9);
                button(FocusId::ShoulderActionCamera,{34,540+o,486,576+o});
                button(FocusId::ShoulderQuickAdjust,{34,608+o,486,644+o});
                button(FocusId::ShoulderIdleCinema,{34,700+o,344,738+o});
                if(v.shoulder_idle_cinema){
                    button(FocusId::ShoulderIdleMinus,{354,702+o,392,736+o});
                    button(FocusId::ShoulderIdlePlus,{448,702+o,486,736+o});
                }
            }
        }
        button(FocusId::ResetPage,{20,controls_footer+56,500,controls_footer+86});
        return targets;
    }
    void ensure_focus(){
        const auto targets=focus_targets();
        const int previous_page=focus_page_;
        focus_page_=static_cast<int>(page_);
        if(targets.empty()){focus_id_=FocusId::none;return;}
        for(const auto& t:targets)if(t.id==focus_id_){focus_center_=center_of(t.rect);return;}
        const FocusTarget* best{};long long best_distance=-1;
        if(focus_id_!=FocusId::none&&previous_page==static_cast<int>(page_)){
            for(const auto& t:targets){
                const POINT c=center_of(t.rect);
                const long long dx=static_cast<long long>(c.x)-focus_center_.x;
                const long long dy=static_cast<long long>(c.y)-focus_center_.y;
                const long long distance=dx*dx+dy*dy;
                if(best_distance<0||distance<best_distance){best_distance=distance;best=&t;}
            }
        }
        if(!best)best=&targets.front();
        focus_id_=best->id;focus_center_=center_of(best->rect);
    }
    void step_focus(int delta){
        ensure_focus();
        const auto targets=focus_targets();
        if(targets.empty())return;
        int index=-1;
        for(size_t i=0;i<targets.size();++i)if(targets[i].id==focus_id_){index=static_cast<int>(i);break;}
        if(index<0)return;
        const int count=static_cast<int>(targets.size());
        index+=delta;
        if(index<0||index>=count)return;
        focus_id_=targets[static_cast<size_t>(index)].id;
        focus_center_=center_of(targets[static_cast<size_t>(index)].rect);
        focus_page_=static_cast<int>(page_);
        focus_active_=true;
        invalidate();
    }
    // I change the displayed value directly because a normalized slider step would leave percent values unchanged or coarse.
    void nudge_focus_slider(int delta,int speed=1){
        const auto targets=focus_targets();
        const auto* current=focused_target(targets);
        if(!current||current->drag<0)return;
        auto v=store.get();
        const int amount=delta*speed;
        bool changed=false;
        const auto assign=[&](int& field,int next){if(field!=next){field=next;changed=true;}};
        switch(current->drag){
        case 0:{if(!v.enable_first_person)return;assign(v.fov,std::clamp((v.fov?v.fov:75)+amount,50,140));break;}
        case 1:if(!v.enable_first_person||observer_eye_stabilized.load())return;assign(v.shake,std::clamp(v.shake+amount,0,100));break;
        case 2:if(!v.enable_first_person)return;assign(v.follow_stability,std::clamp(v.follow_stability+amount,0,100));break;
        case 3:if(!v.enable_first_person)return;assign(v.face_motion,std::clamp(v.face_motion+amount,0,100));break;
        case 5:if(!v.immersive_hud)return;assign(v.hud_scale,std::clamp(v.hud_scale+amount,60,120));break;
        case 6:if(!v.enable_shoulder)return;assign(v.shoulder_distance_cm,std::clamp((v.shoulder_distance_cm?v.shoulder_distance_cm:200)+amount*2,110,300));break;
        case 7:{if(!v.enable_shoulder)return;
            const int pos=v.shoulder_center?0:(v.shoulder_right?-1:1)*v.shoulder_lateral_cm*100/60;
            const int target=std::clamp(pos+amount,-100,100);
            const int magnitude=target<0?-target:target;
            const int current_magnitude=pos<0?-pos:pos;
            const bool outward=magnitude>current_magnitude;
            int lateral=0,best_diff=101;
            for(int candidate=0;candidate<=60;++candidate){
                const int displayed=candidate*100/60;
                const int diff=displayed>magnitude?displayed-magnitude:magnitude-displayed;
                if(diff<best_diff||(diff==best_diff&&((outward&&candidate>lateral)||(!outward&&candidate<lateral)))){
                    lateral=candidate;best_diff=diff;
                }
            }
            const bool center=lateral==0;
            const bool right=!center&&target<0;
            if(v.shoulder_lateral_cm!=lateral||v.shoulder_center!=center||(lateral&&v.shoulder_right!=right)){
                v.shoulder_lateral_cm=lateral;v.shoulder_center=center;if(lateral)v.shoulder_right=right;changed=true;
            }
            break;}
        case 8:if(!v.enable_shoulder)return;assign(v.shoulder_height_tenths_cm,std::clamp(v.shoulder_height_tenths_cm+amount*5,-250,250));break;
        case 9:{if(!v.enable_shoulder)return;assign(v.shoulder_fov,std::clamp((v.shoulder_fov?v.shoulder_fov:75)+amount,50,120));break;}
        case 10:{if(!idle_turn_slider_enabled(v))return;
            if(v.idle_turn_speed_dps==0){if(amount>0)assign(v.idle_turn_speed_dps,90);break;}
            if(amount<0&&v.idle_turn_speed_dps<=90){assign(v.idle_turn_speed_dps,0);break;}
            assign(v.idle_turn_speed_dps,std::clamp(v.idle_turn_speed_dps+amount*5,90,540));break;}
        case 11:if(!v.soaring_camera)return;assign(v.soaring_intensity,std::clamp(v.soaring_intensity+amount,0,150));break;
        case 12:if(!v.motorcycle_camera)return;assign(v.motorcycle_intensity,std::clamp(v.motorcycle_intensity+amount,0,150));break;
        case 19:if(!v.mecha_camera)return;assign(v.mecha_intensity,std::clamp(v.mecha_intensity+amount,0,150));break;
        case 14:{if(!v.fp_autofocus_dof_enabled)return;
            const int percent=static_cast<int>(std::lround(v.fp_autofocus_dof_strength*100.0f));
            const int next=std::clamp(percent+amount,10,100);
            if(next!=percent){v.fp_autofocus_dof_strength=next*.01f;changed=true;}break;}
        case 17:assign(v.fp_headbob_strength,std::clamp(v.fp_headbob_strength+amount,0,100));break;
        case 18:{if(wuwa_fp_sensory::panini_state.load()==wuwa_fp_sensory::PaniniState::off)return;
            const int percent=static_cast<int>(std::lround(v.fp_panini_strength*100.0f));
            const int next=std::clamp(percent+amount,5,50);
            if(next!=percent){v.fp_panini_strength=next*.01f;changed=true;}break;}
        case 15:
        case 16:{
            if(!v.enable_first_person||!v.hide_head)return;
            if(!v.eye_custom_offset){const auto pt=eye_preset_tenths(v.eye_height);v.eye_forward_tenths_cm=pt[0];v.eye_vertical_tenths_cm=pt[1];v.eye_custom_offset=true;changed=true;}
            if(current->drag==15)assign(v.eye_forward_tenths_cm,std::clamp(v.eye_forward_tenths_cm+amount,eye_forward_min_tenths,eye_forward_max_tenths));
            else assign(v.eye_vertical_tenths_cm,std::clamp(v.eye_vertical_tenths_cm+amount,eye_vertical_min_tenths,eye_vertical_max_tenths));
            break;}
        default:return;
        }
        if(!changed)return;
        store.set(v);dirty_=true;invalidate();focus_active_=true;
    }
    void horizontal_focus(int delta,int speed=1){
        ensure_focus();
        const auto targets=focus_targets();
        const auto* current=focused_target(targets);
        if(!current){step_focus(delta);return;}
        if(current->drag>=0){nudge_focus_slider(delta,speed);return;}
        const RECT current_rect=current->rect;
        const POINT current_center=center_of(current_rect);
        const FocusTarget* best{};long long best_score=-1;
        for(const auto& t:targets){
            if(t.id==current->id)continue;
            if(!(t.rect.top<=current_rect.bottom&&t.rect.bottom>=current_rect.top))continue;
            const POINT c=center_of(t.rect);
            const long long primary=delta>0?static_cast<long long>(c.x)-current_center.x:static_cast<long long>(current_center.x)-c.x;
            if(primary<=4)continue;
            const long long cross=c.y>current_center.y?c.y-current_center.y:current_center.y-c.y;
            const long long score=primary*primary+cross*cross*4;
            if(best_score<0||score<best_score){best_score=score;best=&t;}
        }
        if(best){
            focus_id_=best->id;focus_center_=center_of(best->rect);focus_page_=static_cast<int>(page_);
            focus_active_=true;invalidate();
        }else step_focus(delta);
    }
    void apply_direction(WORD dirs,int speed=1){
        if(dirs&XINPUT_GAMEPAD_DPAD_UP)step_focus(-1);
        else if(dirs&XINPUT_GAMEPAD_DPAD_DOWN)step_focus(1);
        else if(dirs&XINPUT_GAMEPAD_DPAD_LEFT)horizontal_focus(-1,speed);
        else if(dirs&XINPUT_GAMEPAD_DPAD_RIGHT)horizontal_focus(1,speed);
    }
    void activate_focus(){
        ensure_focus();
        auto targets=focus_targets();
        const auto* current=focused_target(targets);
        if(!current)return;
        focus_active_=true;
        if(current->drag>=0){nudge_focus_slider(1);return;}
        const FocusId before=current->id;
        const POINT hit=current->hit;
        const bool language_open=languages_open_;
        click(hit.x,hit.y);
        if(language_open){
            if(!languages_open_){focus_id_=FocusId::LanguageButton;focus_page_=static_cast<int>(page_);ensure_focus();}
            invalidate();return;
        }
        if(before==FocusId::LanguageButton&&languages_open_){
            focus_id_=language_focus_id(store.get().language);
            focus_page_=static_cast<int>(page_);
            ensure_focus();invalidate();return;
        }
        if(visible()){ensure_focus();invalidate();}
    }
    void cycle_page(int delta){
        static constexpr Page order[3]{Page::general,Page::first_person,Page::shoulder};
        int index=-1;for(int i=0;i<3;++i)if(order[i]==page_)index=i;
        const int next=index<0?(delta>0?0:2):(index+delta+3)%3;
        const Page target=order[next];
        recording_=false;invalid_binding_=false;languages_open_=false;
        if(page_!=target){
            if(target!=Page::general){close_hud_map();close_diag_window();}
            page_=target;last_camera_page_=target;
        }
        focus_id_=FocusId::none;focus_page_=static_cast<int>(page_);
        focus_active_=true;ensure_focus();invalidate();
    }
    void draw_focus(HDC dc){
        if(!focus_active_)return;
        const auto targets=focus_targets();
        const auto* current=focused_target(targets);
        if(!current)return;
        RECT r=current->rect;InflateRect(&r,3,3);
        round_outline(dc,r,12,RGB(101,205,220),2.0f);
    }
public:
    void gamepad_reset(){
        pad_buttons_=0;pad_dirs_=0;pad_next_repeat_=0;pad_dir_start_=0;
    }
    void gamepad_adopt(WORD buttons){
        pad_buttons_=buttons;
        pad_dirs_=static_cast<WORD>(buttons&(XINPUT_GAMEPAD_DPAD_UP|XINPUT_GAMEPAD_DPAD_DOWN|XINPUT_GAMEPAD_DPAD_LEFT|XINPUT_GAMEPAD_DPAD_RIGHT));
        pad_next_repeat_=0;pad_dir_start_=0;
    }
    void gamepad_update(WORD buttons,uint64_t now){
        if(!visible()||!owner_active()){
            gamepad_reset();
            return;
        }
        const WORD pressed=static_cast<WORD>(buttons&~pad_buttons_);
        pad_buttons_=buttons;
        if(recording_){
            if(pressed&XINPUT_GAMEPAD_B){recording_=false;invalid_binding_=false;focus_active_=true;invalidate();}
            pad_dirs_=0;pad_next_repeat_=0;pad_dir_start_=0;return;
        }
        if(hud_map_visible()){
            if(pressed&XINPUT_GAMEPAD_B){close_hud_map();pad_dirs_=0;pad_next_repeat_=0;pad_dir_start_=0;return;}
            if(pressed&XINPUT_GAMEPAD_LEFT_SHOULDER){focus_active_=true;cycle_page(-1);return;}
            if(pressed&XINPUT_GAMEPAD_RIGHT_SHOULDER){focus_active_=true;cycle_page(1);return;}
            if(pressed&XINPUT_GAMEPAD_A){toggle_hud_map_item(hud_map_focus_);return;}
            const WORD map_dirs=static_cast<WORD>(buttons&(XINPUT_GAMEPAD_DPAD_UP|XINPUT_GAMEPAD_DPAD_DOWN|XINPUT_GAMEPAD_DPAD_LEFT|XINPUT_GAMEPAD_DPAD_RIGHT));
            if(map_dirs!=pad_dirs_){
                pad_dirs_=map_dirs;pad_dir_start_=map_dirs?now:0;
                if(map_dirs){move_hud_map_focus(map_dirs);pad_next_repeat_=now+350;}
                return;
            }
            if(map_dirs&&now>=pad_next_repeat_){move_hud_map_focus(map_dirs);pad_next_repeat_=now+110;}
            return;
        }
        if(pressed&XINPUT_GAMEPAD_B){
            if(diag_visible()){close_diag_window();return;}
            if(languages_open_){languages_open_=false;focus_id_=FocusId::LanguageButton;focus_page_=static_cast<int>(page_);invalidate();return;}
            close();return;
        }
        if(pressed&XINPUT_GAMEPAD_LEFT_SHOULDER){focus_active_=true;cycle_page(-1);return;}
        if(pressed&XINPUT_GAMEPAD_RIGHT_SHOULDER){focus_active_=true;cycle_page(1);return;}
        if(pressed&XINPUT_GAMEPAD_A){focus_active_=true;activate_focus();return;}
        const WORD dirs=static_cast<WORD>(buttons&(XINPUT_GAMEPAD_DPAD_UP|XINPUT_GAMEPAD_DPAD_DOWN|XINPUT_GAMEPAD_DPAD_LEFT|XINPUT_GAMEPAD_DPAD_RIGHT));
        if(dirs!=pad_dirs_){
            pad_dirs_=dirs;pad_dir_start_=dirs?now:0;
            if(dirs){focus_active_=true;apply_direction(dirs);pad_next_repeat_=now+350;}
            return;
        }
        if(dirs&&now>=pad_next_repeat_){
            // I keep the first press at one step and accelerate only after a sustained hold.
            apply_direction(dirs,now-pad_dir_start_>=3000?5:1);
            pad_next_repeat_=now+110;
        }
    }

private:
    static LRESULT CALLBACK procedure(HWND h,UINT msg,WPARAM key,LPARAM data){
        auto* self=reinterpret_cast<Panel*>(GetWindowLongPtrW(h,GWLP_USERDATA));
        if(msg==WM_NCCREATE){self=static_cast<Panel*>(reinterpret_cast<CREATESTRUCTW*>(data)->lpCreateParams);
            self->window_=h;SetWindowLongPtrW(h,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(self));}
        if(!self)return DefWindowProcW(h,msg,key,data);
        if(msg==WM_MOUSEACTIVATE)return MA_NOACTIVATE;
#ifndef WUWA_SIDE_FIXTURE
        if(!self->dispatching_pointer_&&(msg==WM_LBUTTONDOWN||msg==WM_LBUTTONUP||msg==WM_MOUSEMOVE)){
            self->poll_pointer();return 0;
        }
#endif
        if(msg==WM_ERASEBKGND)return 1;
        if(msg==WM_SETCURSOR){SetCursor(LoadCursorW(nullptr,MAKEINTRESOURCEW(32512)));return TRUE;}
        if(msg==WM_PAINT){self->paint();return 0;}
        if(msg==WM_LBUTTONDOWN){
            if(self->focus_active_){self->focus_active_=false;self->invalidate();}
            const auto p=self->pointer(data);
            const bool on_peer_pill=
#ifndef WUWA_DEVELOPER
                !wuwa_ext_host::registry.snapshot_tabs().empty()&&navigation_at(module_rects,p.x,p.y)>=0;
#else
                false;
#endif
            if(p.y>=0&&p.y<54&&p.x>=0&&p.x<close_left&&!on_peer_pill){
                POINT start{static_cast<short>(LOWORD(data)),static_cast<short>(HIWORD(data))};RECT bounds{};
                if(ClientToScreen(h,&start)&&GetWindowRect(h,&bounds)){
                    self->moving_=true;self->move_grab_={start.x-bounds.left,start.y-bounds.top};SetCapture(h);
                }
            }else self->click(p.x,p.y);return 0;}
        if(msg==WM_MOUSEMOVE&&self->moving_){
            POINT p{static_cast<short>(LOWORD(data)),static_cast<short>(HIWORD(data))};RECT owner{};
            if(ClientToScreen(h,&p)&&GetWindowRect(self->owner_,&owner)){
                self->owner_offset_={p.x-self->move_grab_.x-owner.left,p.y-self->move_grab_.y-owner.top};self->position();
            }return 0;}
        if(msg==WM_MOUSEMOVE&&self->drag_>=0){self->change(self->pointer(data).x);return 0;}
        if(msg==WM_MOUSEWHEEL&&self->page_==Page::extension){
            POINT client{static_cast<short>(LOWORD(data)),static_cast<short>(HIWORD(data))};
            if(!ScreenToClient(h,&client))return 0;
            const auto p=self->pointer(MAKELPARAM(client.x,client.y));
            if(!wuwa_gdi_ext::contains(self->ext_scroll_region_,p.x,p.y))return 0;
            const int wheel=GET_WHEEL_DELTA_WPARAM(key);
            self->ext_scroll_y_=std::clamp(self->ext_scroll_y_-wheel/2,0,self->ext_scroll_max_);
            self->invalidate();return 0;
        }
        if(msg==WM_LBUTTONUP){self->moving_=false;self->drag_=-1;if(GetCapture()==h)ReleaseCapture();return 0;}
        if(msg==WM_CAPTURECHANGED){self->moving_=false;return 0;}
        if(msg==WM_TIMER&&key==2){self->poll_pointer();return 0;}
        if(msg==WM_TIMER){
            if(!self->owner_active()||wuwa_ext_host::close_panel_requested.exchange(false,std::memory_order_relaxed)){self->clear_captured_keys();self->close();return 0;}
            const auto visual=self->fingerprint();
            if(self->last_visual_!=visual)self->invalidate(visual);
            else self->position();
            return 0;
        }
        if(msg==WM_CLOSE){self->close();return 0;}
        return DefWindowProcW(h,msg,key,data);
    }
    void apply_rounded_region(){
        if(!window_)return;
        RECT wr{};if(!GetWindowRect(window_,&wr))return;
        const int ww=wr.right-wr.left,hh=wr.bottom-wr.top;
        const int logical=page_height(page_,sensory_open_,eye_advanced_open_);
        if(ww<=0||hh<=0||logical<=0||(ww==rounded_w_&&hh==rounded_h_&&logical==rounded_logical_h_))return;
        const int rx=std::clamp(static_cast<int>(std::lround(18.0f*static_cast<float>(ww)/width)),10,48);
        const int ry=std::clamp(static_cast<int>(std::lround(18.0f*static_cast<float>(hh)/logical)),10,48);
        const HRGN region=CreateRoundRectRgn(0,0,ww+1,hh+1,rx,ry);
        if(!region)return;
        if(SetWindowRgn(window_,region,TRUE)){rounded_w_=ww;rounded_h_=hh;rounded_logical_h_=logical;}else DeleteObject(region);
    }
    void position(){
        RECT owner{},current{};if(!GetWindowRect(owner_,&owner))return;
        MONITORINFO info{sizeof(info)};const bool bounded=GetMonitorInfoW(MonitorFromWindow(owner_,MONITOR_DEFAULTTONEAREST),&info)!=FALSE;
        float scale=static_cast<float>(std::clamp(store.get().ui_scale_percent,75,250))/100.0f;
        const int logical=page_height(page_,sensory_open_,eye_advanced_open_);
        if(bounded){
            const int max_w=static_cast<int>(info.rcWork.right-info.rcWork.left),max_h=static_cast<int>(info.rcWork.bottom-info.rcWork.top);
            scale=(std::min)(scale,(std::min)(static_cast<float>(max_w)/width,static_cast<float>(max_h)/logical));
        }
        const int w=(std::max)(1,static_cast<int>(std::lround(width*scale)));
        const int h=(std::max)(1,static_cast<int>(std::lround(logical*scale)));
        const LONG desired_x=positioned_?owner.left+owner_offset_.x:owner.right-w-24;
        const LONG desired_y=positioned_?owner.top+owner_offset_.y:owner.top+56;
        const int x=bounded?std::clamp(desired_x,info.rcWork.left,info.rcWork.right-w):desired_x;
        const int y=bounded?std::clamp(desired_y,info.rcWork.top,info.rcWork.bottom-h):desired_y;
        owner_offset_={x-owner.left,y-owner.top};positioned_=true;
        const bool topmost=(GetWindowLongPtrW(window_,GWL_EXSTYLE)&WS_EX_TOPMOST)!=0;
        if(topmost&&GetWindowRect(window_,&current)&&current.left==x&&current.top==y&&current.right-current.left==w&&current.bottom-current.top==h){
            apply_rounded_region();
        }else{
            SetWindowPos(window_,HWND_TOPMOST,x,y,w,h,SWP_NOACTIVATE|SWP_NOOWNERZORDER|(topmost?SWP_NOZORDER:0));++layout_changes;apply_rounded_region();
        }
        if(hud_map_window_&&IsWindowVisible(hud_map_window_))position_hud_map();
        if(diag_window_&&IsWindowVisible(diag_window_))position_diag_window();
    }
public:
#ifdef WUWA_SIDE_FIXTURE
    void fixture_click(int x,int y){click(x,y);drag_=-1;}
    void fixture_click_hud_map(int x,int y){click_hud_map(x,y);}
    bool fixture_keep_open{};
#endif
    std::atomic<uint64_t> layout_changes{},paint_count{},slider_moves{};
    std::atomic<bool> save_failed{false};
    std::atomic<const char*> last_open_failure{"NONE"};
    void clear_captured_keys(){captured_keys_.fill(false);}
    bool key_message(UINT message,uint32_t key,bool repeated,uint32_t modifiers){
        const bool down=message==WM_KEYDOWN||message==WM_SYSKEYDOWN,up=message==WM_KEYUP||message==WM_SYSKEYUP;
        if((!down&&!up)||key>=captured_keys_.size())return false;
        if(up){const bool consumed=captured_keys_[key];captured_keys_[key]=false;return consumed;}
        if(captured_keys_[key])return true;
        if(!visible()||!recording_)return false;
        captured_keys_[key]=true;if(repeated)return true;
        if(key==VK_ESCAPE){recording_=false;invalid_binding_=false;}
        else if(key==VK_CONTROL||key==VK_LCONTROL||key==VK_RCONTROL||key==VK_SHIFT||key==VK_LSHIFT||key==VK_RSHIFT||
            key==VK_MENU||key==VK_LMENU||key==VK_RMENU)return true;
        else{
            auto v=store.get();
            if(assign_keyboard_binding_at(v,recording_target_,{key,modifiers})){
                store.set(v);dirty_=true;recording_=invalid_binding_=false;
            }else invalid_binding_=true;
        }
        invalidate();return true;
    }
    bool visible()const{return window_&&IsWindowVisible(window_);}
    // The game sees a frozen cursor. The panel consumes physical transitions once,
    // regardless of whether a legacy button message reached its window.
    bool primary_down_{};
    bool dispatching_pointer_{};
    void poll_pointer(){
        if(!visible()||!owner_active()||dispatching_pointer_)return;
        auto& cursor=wuwa_panel_cursor::control;
        const bool down=cursor.primary_down();
        const bool dragging=moving_||drag_>=0;
        if(down==primary_down_&&!dragging)return;
        POINT screen{};if(!cursor.actual_position(screen))return;
        const bool changed=primary_down_!=down;
        primary_down_=down;
        // The game may reclaim capture while the physical button is still down.
        // Track the slider directly in panel coordinates, including outside its bounds.
        if(drag_>=0){
            POINT client=screen;
            if(ScreenToClient(window_,&client)){
                const int x=pointer(MAKELPARAM(client.x,client.y)).x;
                if(x!=drag_x_){
                    drag_x_=x;
                    ++slider_moves;
                    dispatching_pointer_=true;
                    change(x);
                    dispatching_pointer_=false;
                }
            }
            if(!down)drag_=-1;
            return;
        }
        for(HWND target:{diag_window_,hud_map_window_,window_}){
            if(!target||!IsWindowVisible(target)||(dragging&&target!=window_))continue;
            RECT bounds{};POINT p=screen;
            if(!GetClientRect(target,&bounds)||!ScreenToClient(target,&p)||(!dragging&&!PtInRect(&bounds,p)))continue;
            const UINT msg=changed?(down?WM_LBUTTONDOWN:WM_LBUTTONUP):WM_MOUSEMOVE;
            dispatching_pointer_=true;
            SendMessageW(target,msg,down?MK_LBUTTON:0,MAKELPARAM(p.x,p.y));
            dispatching_pointer_=false;
            break;
        }
    }
    bool open(HWND owner,bool from_gamepad=false){
        if(visible())return true;if(owner_!=owner)positioned_=false;owner_=owner;
        if(!window_){
            WNDCLASSW wc{};wc.lpfnWndProc=&procedure;wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=class_name;
            if(!RegisterClassW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS){last_open_failure="PANEL_CLASS_FAILED";return false;}
            if(!CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,class_name,wuwa_settings_text::get(wuwa_settings_text::Id::title,store.get().language),WS_POPUP,
                0,0,width,height,owner,nullptr,wc.hInstance,this)){last_open_failure="PANEL_CREATE_FAILED";return false;}
            rounded_w_=rounded_h_=rounded_logical_h_=0;
        }
        position();
        if(!wuwa_panel_cursor::control.acquire(owner_,window_)){
            last_open_failure=wuwa_panel_cursor::control.acquire_error;
            return false;
        }
        focus_active_=from_gamepad;
        if(from_gamepad)ensure_focus();
        last_visual_=fingerprint();ShowWindow(window_,SW_SHOWNOACTIVATE);InvalidateRect(window_,nullptr,FALSE);
        wuwa_settings::settings_panel_visible.store(true,std::memory_order_release);
        primary_down_=wuwa_panel_cursor::control.primary_down();
        SetTimer(window_,2,16,nullptr);
        SetTimer(window_,1,100,nullptr);return true;
    }
    void close(){
        wuwa_settings::settings_panel_visible.store(false,std::memory_order_release);
        focus_active_=false;gamepad_reset();
        close_hud_map();close_diag_window();
        if(!window_)return;recording_=invalid_binding_=languages_open_=false;
        if(GetCapture()==window_)ReleaseCapture();moving_=false;drag_=-1;KillTimer(window_,1);KillTimer(window_,2);ShowWindow(window_,SW_HIDE);
        wuwa_panel_cursor::control.release();if(dirty_){dirty_=!store.save();save_failed=dirty_;}
#ifdef WUWA_DEVELOPER
        if(developer_dirty_){developer_dirty_=!wuwa_developer::store.save_modified();if(developer_dirty_){save_failed=true;wuwa_developer::action_result=3;}}
#endif
    }
    void destroy(){close();if(hud_map_window_){DestroyWindow(hud_map_window_);hud_map_window_=nullptr;}if(diag_window_){DestroyWindow(diag_window_);diag_window_=nullptr;}if(window_){DestroyWindow(window_);window_=nullptr;}}
    bool toggle(HWND owner,bool from_gamepad=false){if(visible()){close();return true;}return open(owner,from_gamepad);}
    HWND handle()const{return window_;}
    Page page()const{return page_;}
};
}
