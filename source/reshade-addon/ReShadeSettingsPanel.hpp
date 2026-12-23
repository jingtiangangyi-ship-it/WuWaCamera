#pragma once
#include "FirstPersonSensory.hpp"
#include "FirstPersonSettings.hpp"
#include "WuWaCameraExtensionHost.hpp"
#include <bitset>

namespace wuwa_overlay_panel {
inline constexpr UINT gdi_message=WM_APP+0x53b;

// Window messages and effect-runtime callbacks can arrive on different threads.
class State {
    mutable std::mutex mutex_;
    HWND owner_{},gdi_{};
    const void* runtime_{};
    std::atomic<HWND> capture_{};
    bool enabled_{},floating_{},dock_seen_{},docked_{},skip_open_press_{},gdi_requested_{};
    uint64_t revision_{};
    std::bitset<256> consumed_;

    void publish(){
        const bool active=floating_||docked_;
        capture_.store(active?owner_:nullptr,std::memory_order_release);
        wuwa_ext_host::settings_open.store(active,std::memory_order_relaxed);
    }
    void dismiss(){
        floating_=dock_seen_=docked_=skip_open_press_=gdi_requested_=false;
        ++revision_;
        publish();
    }
public:
    void enable(bool value){
        std::scoped_lock lock(mutex_);
        enabled_=value;
        if(!value){dismiss();runtime_=nullptr;consumed_.reset();}
    }
    void owner(HWND value){
        std::scoped_lock lock(mutex_);
        if(owner_==value)return;
        dismiss();owner_=value;runtime_=nullptr;gdi_=nullptr;consumed_.reset();
    }
    bool attach(HWND window,const void* runtime){
        std::scoped_lock lock(mutex_);
        if(!enabled_||!window||owner_!=window||!runtime||(runtime_&&runtime_!=runtime))return false;
        runtime_=runtime;
        return true;
    }
    bool destroy_runtime(const void* runtime){
        std::scoped_lock lock(mutex_);
        if(!runtime||runtime_!=runtime)return false;
        dismiss();runtime_=nullptr;
        return true;
    }
    bool toggle(HWND window,bool from_window){
        std::scoped_lock lock(mutex_);
        if(!runtime_||!window||owner_!=window||(gdi_&&IsWindowVisible(gdi_)))return false;
        floating_=!floating_;
        dock_seen_=docked_=false;
        skip_open_press_=floating_&&from_window;
        ++revision_;
        publish();
        return true;
    }
    void close(HWND window){
        std::scoped_lock lock(mutex_);
        if(owner_==window&&(floating_||docked_||gdi_requested_))dismiss();
    }
    void lose_focus(HWND window){
        std::scoped_lock lock(mutex_);
        if(owner_!=window)return;
        if(floating_||docked_||gdi_requested_)dismiss();
        consumed_.reset();
    }
    bool input_active(HWND window)const{
        return window&&capture_.load(std::memory_order_acquire)==window;
    }
    bool floating()const{std::scoped_lock lock(mutex_);return floating_;}
    uint64_t revision()const{std::scoped_lock lock(mutex_);return revision_;}
    bool skip_open_press(){
        std::scoped_lock lock(mutex_);
        const bool skip=skip_open_press_;
        skip_open_press_=false;
        return skip;
    }
    void see_dock(){
        std::scoped_lock lock(mutex_);
        if(!runtime_||floating_||(gdi_&&IsWindowVisible(gdi_)))return;
        dock_seen_=docked_=true;
        publish();
    }
    void finish_dock_frame(){
        std::scoped_lock lock(mutex_);
        if(docked_&&!dock_seen_){docked_=false;++revision_;publish();}
        dock_seen_=false;
    }
    bool gdi_visible()const{
        std::scoped_lock lock(mutex_);
        return gdi_&&IsWindowVisible(gdi_);
    }
    void gdi(HWND window){std::scoped_lock lock(mutex_);gdi_=window;}
    void request_gdi(HWND window){
        std::scoped_lock lock(mutex_);
        if(owner_!=window||!runtime_||gdi_requested_)return;
        gdi_requested_=PostMessageW(window,gdi_message,0,0)!=FALSE;
    }
    bool take_gdi(HWND window){
        std::scoped_lock lock(mutex_);
        if(owner_!=window||!gdi_requested_)return false;
        dismiss();
        return true;
    }
    bool consume_key(HWND window,UINT msg,WPARAM key){
        const bool down=msg==WM_KEYDOWN||msg==WM_SYSKEYDOWN;
        const bool up=msg==WM_KEYUP||msg==WM_SYSKEYUP;
        if((!down&&!up)||key>=consumed_.size())return false;
        std::scoped_lock lock(mutex_);
        if(window!=owner_)return false;
        const bool handled=floating_||docked_||consumed_[key];
        consumed_.set(key,handled&&down);
        return handled;
    }
};
inline State state;

inline bool assign_binding(wuwa_settings::Values& values,bool settings,wuwa_keys::Binding binding){
    const auto other=settings?wuwa_keys::Binding{static_cast<uint32_t>(values.cycle_key),static_cast<uint32_t>(values.cycle_modifiers)}:
        wuwa_keys::Binding{static_cast<uint32_t>(values.settings_key),static_cast<uint32_t>(values.settings_modifiers)};
    if(!wuwa_keys::valid_cycle_binding(binding)||wuwa_keys::same(binding,other))return false;
    if(settings){values.settings_key=static_cast<int>(binding.key);values.settings_modifiers=static_cast<int>(binding.modifiers);}
    else{values.cycle_key=static_cast<int>(binding.key);values.cycle_modifiers=static_cast<int>(binding.modifiers);}
    return true;
}

struct Recording {
    int target{-1};
    bool invalid{};
    void clear(){target=-1;invalid=false;}
    bool apply(wuwa_settings::Values& values,wuwa_keys::Binding binding){
        if(target<0)return false;
        if(binding.key==VK_ESCAPE){clear();return false;}
        if(!assign_binding(values,target==1,binding)){invalid=true;return false;}
        clear();
        return true;
    }
};

template<class HasGlyph> bool language_supported(int language,HasGlyph has_glyph){
    constexpr std::array<const wchar_t*,6> samples{L"设置镜头龙",L"",L"設定カメラあ",L"설정카메라",L"Настройки",L"設定鏡頭龍"};
    for(const auto* cp=samples[std::clamp(language,0,5)];*cp;++cp)
        if(!has_glyph(*cp))return false;
    return true;
}
}

#ifdef IMGUI_VERSION_NUM
#include "FirstPersonPanel.hpp"

namespace wuwa_overlay_panel {
using Id=wuwa_settings_text::Id;
using Page=wuwa_settings::Panel::Page;
using Values=wuwa_settings::Values;

inline std::string utf8(const wchar_t* text){
    const int size=WideCharToMultiByte(CP_UTF8,0,text,-1,nullptr,0,nullptr,nullptr);
    if(size<=1)return {};
    std::string result(static_cast<size_t>(size),0);
    if(!WideCharToMultiByte(CP_UTF8,0,text,-1,result.data(),size,nullptr,nullptr))return {};
    result.pop_back();
    return result;
}

class Renderer {
    friend struct OverlayPanelFixture;
    static constexpr size_t label_count=static_cast<size_t>(Id::count);
    std::array<std::array<std::string,label_count>,6> labels_;
    std::array<uint8_t,label_count> glyphs_{};
    ImFont* font_{};
    int preference_{-1};
    int language_{1};
    uint64_t revision_{};
    Page page_{Page::first_person};
    std::string active_ext_tab_;
    Recording recording_;
    bool save_failed_{},hud_map_open_{},diag_open_{},sensory_open_{},eye_advanced_open_{};

    struct Colors {
        static constexpr ImU32 canvas_bg=IM_COL32(21,27,36,255);
        static constexpr ImU32 card_bg=IM_COL32(27,35,47,255);
        static constexpr ImU32 card_border=IM_COL32(47,59,76,255);
        static constexpr ImU32 pill_bg=IM_COL32(35,43,55,255);
        static constexpr ImU32 pill_hover=IM_COL32(45,56,72,255);
        static constexpr ImU32 pill_border=IM_COL32(65,78,96,255);
        static constexpr ImU32 pill_sel_bg=IM_COL32(34,65,83,255);
        static constexpr ImU32 pill_sel_hover=IM_COL32(41,78,99,255);
        static constexpr ImU32 accent=IM_COL32(101,205,220,255);
        static constexpr ImU32 accent_dim=IM_COL32(83,96,110,255);
        static constexpr ImU32 track_bg=IM_COL32(61,74,92,255);
        static constexpr ImU32 text_title=IM_COL32(239,245,250,255);
        static constexpr ImU32 text_primary=IM_COL32(232,239,246,255);
        static constexpr ImU32 text_muted=IM_COL32(149,169,189,255);
        static constexpr ImU32 text_disabled=IM_COL32(117,133,150,255);
        static constexpr ImU32 text_footer=IM_COL32(118,140,159,255);
        static constexpr ImU32 status_ok=IM_COL32(116,216,162,255);
        static constexpr ImU32 status_err=IM_COL32(243,154,124,255);
        static constexpr ImU32 diag_ok_border=IM_COL32(65,112,96,255);
        static constexpr ImU32 diag_err_border=IM_COL32(215,96,96,255);
    };

    bool glyph(wchar_t c)const{
        return c<128||(font_&&imgui_function_table_instance()->ImFont_IsGlyphInFont&&font_->IsGlyphInFont(static_cast<ImWchar>(c)));
    }
    bool has_text(const wchar_t* text)const{
        for(;*text;++text)if(!glyph(*text))return false;
        return true;
    }
    int label_language(Id id){
        if(language_==1)return 1;
        auto& cached=glyphs_[static_cast<size_t>(id)];
        if(!cached)cached=has_text(wuwa_settings_text::get(id,language_))?1:2;
        return cached==1?language_:1;
    }
    const char* text(Id id){
        const int language=label_language(id);
        auto& cached=labels_[language][static_cast<size_t>(id)];
        if(cached.empty())cached=utf8(wuwa_settings_text::get(id,language));
        return cached.c_str();
    }
    template<class Number> std::string format(Id id,Number value){
        wchar_t formatted[256]{};
        swprintf_s(formatted,wuwa_settings_text::get(id,label_language(id)),value);
        return utf8(formatted);
    }
    static bool has_custom_draw(){
        const auto* t=imgui_function_table_instance();
        return t&&t->GetWindowDrawList&&t->InvisibleButton&&t->GetItemRectMin&&t->GetItemRectMax&&t->CalcTextSize;
    }
    static void colored_text(const char* value,ImU32 color){
        const auto* t=imgui_function_table_instance();
        if(t&&t->PushStyleColor&&t->PopStyleColor){
            ImGui::PushStyleColor(ImGuiCol_Text,color);
            ImGui::TextUnformatted(value);
            ImGui::PopStyleColor();
        }else{
            ImGui::TextWrapped("%s",value);
        }
    }
    void label_text(Id id,bool enabled=true){colored_text(text(id),enabled?Colors::text_primary:Colors::text_disabled);}
    void wrapped_text(const char* value,ImU32 color=Colors::text_muted){
        const auto* t=imgui_function_table_instance();
        if(t&&t->PushStyleColor&&t->PopStyleColor){
            ImGui::PushStyleColor(ImGuiCol_Text,color);
            ImGui::TextWrapped("%s",value);
            ImGui::PopStyleColor();
        }else{
            ImGui::TextWrapped("%s",value);
        }
    }
    void note(Id id,ImU32 color=Colors::text_muted){wrapped_text(text(id),color);}
    static void vspace(float px){
        const auto* t=imgui_function_table_instance();
        if(t&&t->Dummy)ImGui::Dummy(ImVec2(0.0f,px));
    }
    static bool begin_card(const char* id,ImU32 border=Colors::card_border){
        const auto* t=imgui_function_table_instance();
        if(!t||!t->BeginChild||!t->EndChild)return false;
        if(t->PushStyleColor&&t->PushStyleVar){
            ImGui::PushStyleColor(ImGuiCol_ChildBg,Colors::card_bg);
            ImGui::PushStyleColor(ImGuiCol_Border,border);
            ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding,8.0f);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,ImVec2(14.0f,12.0f));
        }
        return ImGui::BeginChild(id,ImVec2(0.0f,0.0f),
            ImGuiChildFlags_Borders|ImGuiChildFlags_AutoResizeY|ImGuiChildFlags_AlwaysUseWindowPadding,
            ImGuiWindowFlags_NoScrollbar|ImGuiWindowFlags_NoScrollWithMouse);
    }
    static void end_card(){
        const auto* t=imgui_function_table_instance();
        if(!t||!t->BeginChild||!t->EndChild)return;
        ImGui::EndChild();
        if(t->PushStyleColor&&t->PushStyleVar){
            ImGui::PopStyleVar(2);
            ImGui::PopStyleColor(2);
        }
    }
    static ImU32 role_color(int32_t role){
        switch(role){
        case WUWACAMERA_UI_COLOR_TITLE: return Colors::text_title;
        case WUWACAMERA_UI_COLOR_MUTED: return Colors::text_muted;
        case WUWACAMERA_UI_COLOR_DISABLED: return Colors::text_disabled;
        case WUWACAMERA_UI_COLOR_ACCENT: return Colors::accent;
        case WUWACAMERA_UI_COLOR_OK: return Colors::status_ok;
        case WUWACAMERA_UI_COLOR_ERR: return Colors::status_err;
        default: return Colors::text_primary;
        }
    }
    static int __cdecl ext_begin_card(void*,const char* id){
        if(!id)return 0;
        if(!has_custom_draw())return 1;
        return begin_card(id)?1:0;
    }
    static void __cdecl ext_end_card(void*){
        if(has_custom_draw())end_card();
    }
    static void __cdecl ext_vspace(void*,float px){vspace(px);}
    static void __cdecl ext_same_line(void*,float spacing){ImGui::SameLine(0.0f,spacing);}
    static void __cdecl ext_text(void*,const char* value,int32_t role){
        if(value)colored_text(value,role_color(role));
    }
    static void __cdecl ext_text_wrapped(void*,const char* value,int32_t role){
        if(!value)return;
        const auto* t=imgui_function_table_instance();
        if(t&&t->PushStyleColor&&t->PopStyleColor){
            ImGui::PushStyleColor(ImGuiCol_Text,role_color(role));
            ImGui::TextWrapped("%s",value);
            ImGui::PopStyleColor();
        }else{
            ImGui::TextWrapped("%s",value);
        }
    }
    static void __cdecl ext_card_header(void*,const char* title,const char* badge,int32_t badge_role){
        if(!title)title="";
        if(!has_custom_draw()){
            ImGui::TextUnformatted(title);
            if(badge&&badge[0]){ImGui::SameLine();ImGui::TextUnformatted(badge);}
            return;
        }
        const float avail=(std::max)(80.0f,ImGui::GetContentRegionAvail().x);
        const ImVec2 p=ImGui::GetCursorScreenPos();
        const ImVec2 ts=ImGui::CalcTextSize(title);
        const float row_h=(std::max)(22.0f,ts.y+4.0f);
        auto* dl=ImGui::GetWindowDrawList();
        dl->AddText(ImVec2(p.x,p.y+(row_h-ts.y)*0.5f),Colors::text_title,title);
        if(badge&&badge[0]){
            const ImVec2 bs=ImGui::CalcTextSize(badge);
            const float bw=(std::min)(avail*0.58f,bs.x+16.0f);
            const float bh=22.0f;
            const ImVec2 b0(p.x+(std::max)(ts.x+8.0f,avail-bw),p.y+(row_h-bh)*0.5f);
            const ImVec2 b1(p.x+avail,b0.y+bh);
            const ImU32 bc=role_color(badge_role);
            dl->AddRectFilled(b0,b1,IM_COL32(23,36,49,255),11.0f);
            dl->AddRect(b0,b1,bc,11.0f,0,1.0f);
            dl->PushClipRect(ImVec2(b0.x+6.0f,b0.y),ImVec2(b1.x-6.0f,b1.y),true);
            const float bx=b0.x+((b1.x-b0.x)-bs.x)*0.5f;
            dl->AddText(ImVec2((std::max)(b0.x+7.0f,bx),b0.y+(bh-bs.y)*0.5f),bc,badge);
            dl->PopClipRect();
        }
        ImGui::Dummy(ImVec2(avail,row_h));
    }
    static void __cdecl ext_divider(void*){
        if(!has_custom_draw()){ImGui::Separator();return;}
        const float avail=(std::max)(40.0f,ImGui::GetContentRegionAvail().x);
        const ImVec2 p=ImGui::GetCursorScreenPos();
        auto* dl=ImGui::GetWindowDrawList();
        dl->AddLine(ImVec2(p.x,p.y+4.0f),ImVec2(p.x+avail,p.y+4.0f),Colors::card_border,1.0f);
        ImGui::Dummy(ImVec2(avail,9.0f));
    }
    static int __cdecl ext_check_box(void*,const char* id,const char* label,int32_t* value_inout,int32_t enabled){
        if(!id||!label||!value_inout)return 0;
        bool val=(*value_inout!=0);
        bool clicked=false;
        if(has_custom_draw()){
            clicked=check_box(id,label,val,enabled!=0,0.0f);
        }else{
            const auto* t=imgui_function_table_instance();
            const bool disabled=!enabled&&t->BeginDisabled&&t->EndDisabled;
            const bool muted=!enabled&&!disabled&&t->PushStyleColor&&t->PopStyleColor;
            if(disabled)ImGui::BeginDisabled();
            if(muted)ImGui::PushStyleColor(ImGuiCol_Text,Colors::text_disabled);
            const std::string stable=std::string(label)+"###"+id;
            clicked=ImGui::Checkbox(stable.c_str(),&val)&&enabled;
            if(muted)ImGui::PopStyleColor();
            if(disabled)ImGui::EndDisabled();
        }
        if(clicked)*value_inout=val?1:0;
        return clicked?1:0;
    }
    static int __cdecl ext_pill_button(void*,const char* id,const char* label,float width,float height,int32_t selected,int32_t enabled){
        if(!id||!label)return 0;
        return pill_button(id,label,width,height,selected!=0,enabled!=0,false)?1:0;
    }
    static int __cdecl ext_begin_scroll(void*,const char* id,float width,float height){
        const auto* t=imgui_function_table_instance();
        if(!id||!t||!t->BeginChild||!t->EndChild)return 0;
        if(has_custom_draw()&&t->PushStyleColor&&t->PushStyleVar){
            ImGui::PushStyleColor(ImGuiCol_ChildBg,IM_COL32(20,26,36,255));
            ImGui::PushStyleColor(ImGuiCol_Border,Colors::card_border);
            ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding,6.0f);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,ImVec2(8.0f,8.0f));
        }
        return ImGui::BeginChild(id,ImVec2(width,height),
            ImGuiChildFlags_Borders|ImGuiChildFlags_AlwaysUseWindowPadding,
            ImGuiWindowFlags_None)?1:0;
    }
    static void __cdecl ext_end_scroll(void*){
        const auto* t=imgui_function_table_instance();
        if(!t||!t->BeginChild||!t->EndChild)return;
        ImGui::EndChild();
        if(has_custom_draw()&&t->PushStyleColor&&t->PushStyleVar){
            ImGui::PopStyleVar(2);
            ImGui::PopStyleColor(2);
        }
    }
    static float __cdecl ext_get_avail_width(void*){
        return (std::max)(80.0f,ImGui::GetContentRegionAvail().x);
    }
    WuWaCameraUiApiV1 make_ext_ui_api(float avail,bool framed)const{
        return WuWaCameraUiApiV1{
            sizeof(WuWaCameraUiApiV1),
            avail,
            static_cast<uint32_t>(std::clamp(language_,0,5)),
            framed?1u:0u,
            &ext_begin_card,
            &ext_end_card,
            &ext_vspace,
            &ext_same_line,
            &ext_text,
            &ext_text_wrapped,
            &ext_card_header,
            &ext_divider,
            &ext_check_box,
            &ext_pill_button,
            &ext_begin_scroll,
            &ext_end_scroll,
            &ext_get_avail_width
        };
    }
    static bool pill_button(const char* id,const char* label,float width,float height,bool selected,bool enabled=true,bool radio=false){
        const bool tab=std::strncmp(id,"##wl_page_",10)==0||std::strncmp(id,"##tab_",6)==0;
        const bool module=std::strncmp(id,"##peer_",7)==0;
        if(!has_custom_draw()){
            const auto* t=imgui_function_table_instance();
            const bool disabled=!enabled&&t->BeginDisabled&&t->EndDisabled;
            const bool style=t->PushStyleColor&&t->PopStyleColor;
            if(disabled)ImGui::BeginDisabled();
            if(style){
                if(tab || module || selected)
                    ImGui::PushStyleColor(ImGuiCol_Button,selected
                        ? (module?IM_COL32(21,89,112,255):IM_COL32(39,77,91,255))
                        : (tab?IM_COL32(0,0,0,0):IM_COL32(25,34,46,255)));
                if(!enabled&&!disabled)ImGui::PushStyleColor(ImGuiCol_Text,Colors::text_disabled);
            }
            const std::string stable=std::string(label)+"###"+id;
            const bool clicked=ImGui::Button(stable.c_str(),ImVec2(width,height));
            if(style){
                if(!enabled&&!disabled)ImGui::PopStyleColor();
                if(tab || module || selected)ImGui::PopStyleColor();
            }
            if(disabled)ImGui::EndDisabled();
            return enabled&&clicked;
        }
        const bool clicked=ImGui::InvisibleButton(id,ImVec2(width,height));
        const ImVec2 p0=ImGui::GetItemRectMin();
        const ImVec2 p1=ImGui::GetItemRectMax();
        const bool hovered=enabled&&ImGui::IsItemHovered();
        auto* dl=ImGui::GetWindowDrawList();
        const ImU32 bg=(enabled&&selected)?(hovered?Colors::pill_sel_hover:Colors::pill_sel_bg):(hovered?Colors::pill_hover:Colors::pill_bg);
        const ImU32 border=(enabled&&selected)?Colors::accent:Colors::pill_border;
        if(tab){
            if(hovered||selected)dl->AddRectFilled(p0,p1,IM_COL32(27,37,49,255));
            if(selected)dl->AddRectFilled(ImVec2(p0.x,p1.y-2.0f),p1,Colors::accent);
        }else{
            dl->AddRectFilled(p0,p1,module&&selected?IM_COL32(21,89,112,255):bg,6.0f);
            dl->AddRect(p0,p1,border,6.0f,0,1.0f);
            if(module&&selected)dl->AddRectFilled(ImVec2(p0.x+5.0f,p1.y-4.0f),ImVec2(p1.x-5.0f,p1.y-2.0f),Colors::accent);
        }
        float text_left=p0.x+6.0f,text_right=p1.x-6.0f;
        const float cy=(p0.y+p1.y)*0.5f;
        if(radio){
            const float cx=p0.x+17.0f;
            dl->AddCircle(ImVec2(cx,cy),5.5f,border,16,1.2f);
            if(selected)dl->AddCircleFilled(ImVec2(cx,cy),2.8f,enabled?Colors::accent:Colors::text_disabled,16);
            text_left=p0.x+27.0f;
        }
        if(radio&&!enabled){
            const float lx=p1.x-13.0f;
            dl->AddCircle(ImVec2(lx,cy-2.5f),3.2f,Colors::text_disabled,12,1.2f);
            dl->AddRectFilled(ImVec2(lx-4.0f,cy-1.5f),ImVec2(lx+4.5f,cy+5.5f),Colors::pill_bg,1.0f);
            dl->AddRect(ImVec2(lx-4.0f,cy-1.5f),ImVec2(lx+4.5f,cy+5.5f),Colors::text_disabled,1.0f,0,1.1f);
            text_right=p1.x-22.0f;
        }
        const ImVec2 ts=ImGui::CalcTextSize(label);
        const float box_w=(std::max)(1.0f,text_right-text_left);
        const float tx=text_left+(std::max)(0.0f,(box_w-ts.x)*0.5f);
        const float ty=p0.y+((p1.y-p0.y)-ts.y)*0.5f;
        dl->PushClipRect(ImVec2(text_left,p0.y),ImVec2(text_right,p1.y),true);
        const ImU32 fg=enabled?(tab&&!selected?Colors::text_muted:Colors::text_primary):Colors::text_disabled;
        dl->AddText(ImVec2(tx,ty),fg,label);
        if(module&&selected)dl->AddText(ImVec2(tx+0.45f,ty),fg,label);
        dl->PopClipRect();
        return enabled&&clicked;
    }
    static bool check_box(const char* id,const char* label,bool& value,bool enabled=true,float width=0.0f){
        if(!has_custom_draw())return false;
        const ImVec2 ts=ImGui::CalcTextSize(label);
        const float box=16.0f,gap=8.0f;
        const float h=(std::max)(22.0f,ts.y+4.0f);
        const float w=width>0.0f?width:(box+gap+ts.x+4.0f);
        const bool clicked=ImGui::InvisibleButton(id,ImVec2(w,h));
        if(enabled&&clicked)value=!value;
        const ImVec2 p0=ImGui::GetItemRectMin();
        const ImVec2 p1=ImGui::GetItemRectMax();
        const bool hovered=enabled&&ImGui::IsItemHovered();
        auto* dl=ImGui::GetWindowDrawList();
        const float cy=(p0.y+p1.y)*0.5f;
        const ImVec2 b0(p0.x,cy-box*0.5f),b1(p0.x+box,cy+box*0.5f);
        const ImU32 fill=(enabled&&value)?Colors::pill_sel_bg:(hovered?Colors::pill_hover:Colors::pill_bg);
        const ImU32 border=(enabled&&value)?Colors::accent:Colors::pill_border;
        dl->AddRectFilled(b0,b1,fill,3.0f);
        dl->AddRect(b0,b1,border,3.0f,0,1.1f);
        if(value){
            const ImU32 ck=enabled?Colors::accent:Colors::text_disabled;
            dl->AddLine(ImVec2(b0.x+3.5f,cy+0.5f),ImVec2(b0.x+6.8f,b1.y-4.0f),ck,2.0f);
            dl->AddLine(ImVec2(b0.x+6.8f,b1.y-4.0f),ImVec2(b1.x-3.5f,b0.y+4.0f),ck,2.0f);
        }
        dl->AddText(ImVec2(b1.x+gap,cy-ts.y*0.5f),enabled?Colors::text_primary:Colors::text_disabled,label);
        return enabled&&clicked;
    }
    static bool slim_percent_slider(const char* id,float& ratio,bool enabled=true){
        if(!has_custom_draw())return false;
        const float avail=(std::max)(40.0f,ImGui::GetContentRegionAvail().x);
        ImGui::InvisibleButton(id,ImVec2(avail,20.0f));
        const ImVec2 p0=ImGui::GetItemRectMin();
        const ImVec2 p1=ImGui::GetItemRectMax();
        const float pad=5.0f;
        const float left=p0.x+pad,right=(std::max)(left+1.0f,p1.x-pad);
        const float span=right-left;
        const bool active=enabled&&(ImGui::IsItemActive()||ImGui::IsItemClicked(0));
        const bool hovered=enabled&&ImGui::IsItemHovered();
        bool changed{};
        if(active){
            const float next=std::clamp((ImGui::GetMousePos().x-left)/span,0.0f,1.0f);
            if(std::fabs(next-ratio)>1e-4f){ratio=next;changed=true;}
        }
        const float clamped=std::clamp(ratio,0.0f,1.0f);
        const float cy=(p0.y+p1.y)*0.5f;
        const float kx=left+span*clamped;
        auto* dl=ImGui::GetWindowDrawList();
        const ImU32 acc=enabled?(active||hovered?IM_COL32(130,224,238,255):Colors::accent):Colors::accent_dim;
        dl->AddRectFilled(ImVec2(left,cy-2.5f),ImVec2(right,cy+2.5f),Colors::track_bg,2.5f);
        if(kx>left)dl->AddRectFilled(ImVec2(left,cy-2.5f),ImVec2(kx,cy+2.5f),acc,2.5f);
        dl->AddRectFilled(ImVec2(kx-4.0f,cy-7.5f),ImVec2(kx+4.0f,cy+7.5f),acc,2.0f);
        return changed;
    }
    bool slim_slider(const char* label,const char* id,int& value,int low,int high,bool enabled=true){
        if(label&&*label)colored_text(label,enabled?Colors::text_primary:Colors::text_disabled);
        float ratio=high>low?static_cast<float>(value-low)/static_cast<float>(high-low):0.0f;
        if(!slim_percent_slider(id,ratio,enabled))return false;
        const int next=std::clamp(low+static_cast<int>(std::lround(ratio*static_cast<float>(high-low))),low,high);
        if(next==value)return false;
        value=next;
        return true;
    }
    bool fov(const char* id,int& fov_value,bool enabled=true,int max_fov=140){
        const std::string lbl=fov_value?format(Id::fov,fov_value):std::string(text(Id::fov_game));
        const float avail=has_custom_draw()?ImGui::GetContentRegionAvail().x:440.0f;
        const float btn_w=118.0f,btn_h=24.0f;
        const ImVec2 start=has_custom_draw()?ImGui::GetCursorScreenPos():ImVec2(0.0f,0.0f);
        colored_text(lbl.c_str(),enabled?Colors::text_primary:Colors::text_disabled);
        bool changed{};
        if(has_custom_draw()){
            const ImVec2 after=ImGui::GetCursorScreenPos();
            ImGui::SetCursorScreenPos(ImVec2(start.x+(std::max)(120.0f,avail-btn_w),start.y-2.0f));
            if(pill_button((std::string(id)+"_def").c_str(),text(Id::game_default),btn_w,btn_h,!fov_value,enabled)){
                if(fov_value!=0){fov_value=0;changed=true;}
            }
            ImGui::SetCursorScreenPos(ImVec2(start.x,(std::max)(after.y,start.y+btn_h+2.0f)));
        }
        int position=fov_value?fov_value:75;
        if(slim_slider(nullptr,id,position,50,max_fov,enabled)){fov_value=position;changed=true;}
        return changed;
    }
    bool first_person(Values& v){
        bool changed{};
        if(begin_card("##card_fp_master")){
            changed|=check_box("##fp_enable",text(Id::fp_module_title),v.enable_first_person,true);
            if(!v.enable_first_person)note(Id::fp_module_off_help);
        }
        end_card();
        vspace(6.0f);
        const bool fp=v.enable_first_person;
        if(fp){
            if(begin_card("##card_fp_sensory")){
                const float avail=has_custom_draw()?ImGui::GetContentRegionAvail().x:440.0f;
                const bool has_tri=glyph(L'\x25be')&&glyph(L'\x25b4');
                const std::string sens_lbl=std::string(text(Id::fp_sensory))+(sensory_open_?(has_tri?" \xE2\x96\xB4":" ^"):(has_tri?" \xE2\x96\xBE":" v"));
                if(pill_button("##fp_sensory",sens_lbl.c_str(),avail,32.0f,sensory_open_))sensory_open_=!sensory_open_;
                if(sensory_open_){
                    vspace(4.0f);
                    const ImVec2 dof_row=has_custom_draw()?ImGui::GetCursorScreenPos():ImVec2(0.0f,0.0f);
                    const int dof_pct=static_cast<int>(std::lround(v.fp_autofocus_dof_strength*100.0f));
                    changed|=check_box("##fp_autofocus",text(Id::fp_autofocus),v.fp_autofocus_dof_enabled,true,std::max(180.0f,avail-68.0f));
                    if(has_custom_draw()){
                        char pct_buf[24]{};
                        std::snprintf(pct_buf,sizeof(pct_buf),"%d%%",dof_pct);
                        const float pw=ImGui::CalcTextSize(pct_buf).x;
                        const ImVec2 after=ImGui::GetCursorScreenPos();
                        ImGui::SetCursorScreenPos(ImVec2(dof_row.x+(std::max)(160.0f,avail-pw),dof_row.y));
                        colored_text(pct_buf,v.fp_autofocus_dof_enabled?Colors::text_primary:Colors::text_disabled);
                        ImGui::SetCursorScreenPos(ImVec2(dof_row.x,after.y));
                    }
                    float ratio=(v.fp_autofocus_dof_strength-0.10f)/0.90f;
                    if(slim_percent_slider("##autofocus_strength",ratio,v.fp_autofocus_dof_enabled)){
                        v.fp_autofocus_dof_strength=std::round((0.10f+0.90f*ratio)*100.0f)/100.0f;changed=true;
                    }
                    note(Id::fp_autofocus_help);
                    vspace(6.0f);
                    const std::string bob_lbl=v.fp_headbob_strength>0?format(Id::fp_headbob,v.fp_headbob_strength):std::string(text(Id::fp_headbob_off));
                    changed|=slim_slider(bob_lbl.c_str(),"##fp_headbob",v.fp_headbob_strength,0,100,true);
                    vspace(6.0f);
                    changed|=check_box("##fp_listener",text(Id::fp_listener),v.fp_listener_at_eye,true,avail);
                    vspace(6.0f);
                    {
                        using wuwa_fp_sensory::PaniniState;
                        bool panini_on=wuwa_fp_sensory::panini_state.load()!=PaniniState::off;
                        const ImVec2 p_row=has_custom_draw()?ImGui::GetCursorScreenPos():ImVec2(0.0f,0.0f);
                        if(check_box("##fp_distortion",text(Id::fp_distortion),panini_on,true,(std::max)(180.0f,avail-68.0f))){
                            wuwa_fp_sensory::panini_state=panini_on?PaniniState::allowed:PaniniState::off;
                        }
                        if(has_custom_draw()){
                            char val_buf[24]{};
                            std::snprintf(val_buf,sizeof(val_buf),"%.2f",v.fp_panini_strength);
                            const float vw=ImGui::CalcTextSize(val_buf).x;
                            const ImVec2 after=ImGui::GetCursorScreenPos();
                            ImGui::SetCursorScreenPos(ImVec2(p_row.x+(std::max)(160.0f,avail-vw),p_row.y));
                            colored_text(val_buf,panini_on?Colors::text_primary:Colors::text_disabled);
                            ImGui::SetCursorScreenPos(ImVec2(p_row.x,after.y));
                        }
                        float p_ratio=(v.fp_panini_strength-0.05f)/0.45f;
                        if(slim_percent_slider("##fp_panini_strength",p_ratio,panini_on)){
                            v.fp_panini_strength=std::round((0.05f+0.45f*p_ratio)*100.0f)/100.0f;
                            changed=true;
                        }
                        note(Id::fp_distortion_help);
                    }
                }
            }
            end_card();
            vspace(6.0f);
        }
        if(begin_card("##card_fp")){
            const float avail=has_custom_draw()?ImGui::GetContentRegionAvail().x:440.0f;
            const float gap=8.0f;
            const ImVec2 top_pos=has_custom_draw()?ImGui::GetCursorScreenPos():ImVec2(0.0f,0.0f);
            label_text(Id::head_display,fp);
            if(has_custom_draw()){
                const ImVec2 after=ImGui::GetCursorScreenPos();
                const float dot_w=16.0f+8.0f+ImGui::CalcTextSize(text(Id::dot_crosshair)).x+6.0f;
                ImGui::SetCursorScreenPos(ImVec2(top_pos.x+(std::max)(140.0f,avail-dot_w),top_pos.y-2.0f));
                changed|=check_box("##dot_crosshair",text(Id::dot_crosshair),v.dot_crosshair,fp,dot_w);
                ImGui::SetCursorScreenPos(ImVec2(top_pos.x,(std::max)(after.y,top_pos.y+24.0f)));
            }
            const float w2=(avail-gap)*0.5f;
            if(pill_button("##fp_hide_head",text(v.hide_head?Id::hide_on:Id::hide_off),w2,34.0f,v.hide_head,fp)){v.hide_head=!v.hide_head;changed=true;}
            ImGui::SameLine(0.0f,gap);
            if(pill_button("##fp_hide_hair",text(v.hide_hair?Id::hair_on:Id::hair_off),w2,34.0f,v.hide_hair,fp)){v.hide_hair=!v.hide_hair;changed=true;}

            vspace(4.0f);
            label_text(Id::eye_height,fp);
            const bool adv_enabled=fp&&v.hide_head;
            if(!adv_enabled)eye_advanced_open_=false;
            const bool has_tri=glyph(L'\x25be')&&glyph(L'\x25b4');
            const char* tri_open=has_tri?" \xE2\x96\xB4":" ^";
            const char* tri_closed=has_tri?" \xE2\x96\xBE":" v";
            const std::string adv_lbl=std::string(text(Id::eye_advanced))+(eye_advanced_open_?tri_open:tri_closed);
            const auto active_v=wuwa_settings::effective(v);
            constexpr std::array eyes{Id::eye_low,Id::eye_middle,Id::eye_high};
            constexpr std::array eye_ids{"##eye0","##eye1","##eye2"};
            const float w3=(avail-gap*2.0f)/3.0f;
            for(int i=0;i<3;++i){
                if(i)ImGui::SameLine(0.0f,gap);
                if(pill_button(eye_ids[i],text(eyes[i]),w3,34.0f,!active_v.eye_custom_offset&&active_v.eye_height==i,fp&&(i==0||v.hide_head),true)){
                    v.eye_height=i;
                    v.eye_custom_offset=false;
                    const auto pt=wuwa_settings::eye_preset_tenths(i);
                    v.eye_forward_tenths_cm=pt[0];
                    v.eye_vertical_tenths_cm=pt[1];
                    changed=true;
                }
            }
            vspace(4.0f);
            if(pill_button("##eye_adv",adv_lbl.c_str(),avail,28.0f,eye_advanced_open_||active_v.eye_custom_offset,adv_enabled)){
                eye_advanced_open_=!eye_advanced_open_;
            }
            if(adv_enabled&&eye_advanced_open_){
                vspace(4.0f);
                const auto pt=wuwa_settings::eye_preset_tenths(v.eye_height);
                int cur_fwd=v.eye_custom_offset?v.eye_forward_tenths_cm:pt[0];
                int cur_vert=v.eye_custom_offset?v.eye_vertical_tenths_cm:pt[1];
                if(slim_slider(format(Id::eye_forward_cm,cur_fwd/10.0).c_str(),"##eye_fwd",cur_fwd,
                    wuwa_settings::eye_forward_min_tenths,wuwa_settings::eye_forward_max_tenths,true)){
                    if(!v.eye_custom_offset)v.eye_vertical_tenths_cm=pt[1];
                    v.eye_custom_offset=true;
                    v.eye_forward_tenths_cm=cur_fwd;
                    changed=true;
                }
                vspace(2.0f);
                if(slim_slider(format(Id::eye_vertical_cm,cur_vert/10.0).c_str(),"##eye_vert",cur_vert,
                    wuwa_settings::eye_vertical_min_tenths,wuwa_settings::eye_vertical_max_tenths,true)){
                    if(!v.eye_custom_offset)v.eye_forward_tenths_cm=pt[0];
                    v.eye_custom_offset=true;
                    v.eye_vertical_tenths_cm=cur_vert;
                    changed=true;
                }
            }

            vspace(4.0f);
            label_text(Id::body_mode,fp);
            const bool following=v.hide_head||v.body_follow_camera;
            if(pill_button("##body_off",text(Id::body_off),w3,34.0f,!following,fp&&!v.hide_head,true)){v.body_follow_camera=false;changed=true;}
            ImGui::SameLine(0.0f,gap);
            if(pill_button("##body_lim",text(Id::view_limits),w3,34.0f,following&&v.body_follow_mode==0,fp,true)){v.body_follow_camera=true;v.body_follow_mode=0;changed=true;}
            ImGui::SameLine(0.0f,gap);
            if(pill_button("##body_fol",text(Id::body_follow),w3,34.0f,following&&v.body_follow_mode==1,fp,true)){v.body_follow_camera=true;v.body_follow_mode=1;changed=true;}
            note(following&&v.body_follow_mode==0?Id::body_adaptive_help:(v.hide_head?Id::linked:Id::body_help));

            vspace(4.0f);
            changed|=fov("##fp_fov",v.fov,fp);
            vspace(2.0f);
            const bool sway_enabled=fp&&!wuwa_settings::observer_eye_stabilized.load();
            changed|=slim_slider(format(sway_enabled||!fp?Id::shake:Id::shake_overridden,v.shake).c_str(),"##sway",v.shake,0,100,sway_enabled);
            vspace(2.0f);
            const bool turn_enabled=fp&&following&&v.body_follow_mode==0;
            const int turn_speed=v.idle_turn_speed_dps;
            const std::string turn_lbl=turn_speed?format(Id::idle_turn_speed,turn_speed):std::string(text(Id::idle_turn_off));
            colored_text(turn_lbl.c_str(),turn_enabled?Colors::text_primary:Colors::text_disabled);
            float turn_ratio=turn_speed==0?0.0f:0.04f+static_cast<float>(turn_speed-90)*0.96f/450.0f;
            if(slim_percent_slider("##idle_turn",turn_ratio,turn_enabled)){
                const int next=turn_ratio<0.036f?0:std::clamp(90+static_cast<int>(std::lround((turn_ratio-0.04f)*450.0f/0.96f)),90,540);
                if(next!=v.idle_turn_speed_dps){v.idle_turn_speed_dps=next;changed=true;}
            }

            vspace(6.0f);
            label_text(Id::view_mode,fp);
            const int mode=v.full_head_rotation?2:v.follow_character?1:0;
            constexpr std::array modes{Id::stable,Id::follow,Id::full};
            constexpr std::array mode_ids{"##mode0","##mode1","##mode2"};
            for(int i=0;i<3;++i){
                if(i)ImGui::SameLine(0.0f,gap);
                if(pill_button(mode_ids[i],text(modes[i]),w3,34.0f,mode==i,fp,true)){
                    v.follow_character=i==1;v.full_head_rotation=i==2;changed=true;
                }
            }
            note(mode==0?Id::stable_help:mode==1?Id::follow_help:Id::full_help);
            if(mode!=2){
                vspace(2.0f);
                changed|=check_box("##idle_comp",text(Id::idle_compensation),v.action_compensation,fp&&v.hide_head,w2);
                ImGui::SameLine(0.0f,gap);
                changed|=check_box("##atk_comp",text(Id::attack_compensation),v.attack_compensation,fp&&v.hide_head,w2);
            }
            if(mode!=0){
                vspace(2.0f);
                changed|=slim_slider(format(Id::smoothing,v.follow_stability).c_str(),"##stability",v.follow_stability,0,100,fp);
                vspace(2.0f);
                const std::string amt=v.face_motion?format(Id::amount,v.face_motion):std::string(text(Id::amount_zero));
                changed|=slim_slider(amt.c_str(),"##face_motion",v.face_motion,0,100,fp);
            }else{
                note(Id::action_compensation_help);
            }
        }
        end_card();
        return changed;
    }
    bool shoulder(Values& v){
        bool changed{};
        if(begin_card("##card_sh_master")){
            changed|=check_box("##sh_enable",text(Id::shoulder_module_title),v.enable_shoulder,true);
            if(!v.enable_shoulder)note(Id::shoulder_module_off_help);
        }
        end_card();
        vspace(6.0f);
        const bool sh=v.enable_shoulder;
        if(begin_card("##card_sh_main")){
            const float avail=has_custom_draw()?ImGui::GetContentRegionAvail().x:440.0f;
            const float gap=8.0f;
            const float w3=(avail-gap*2.0f)/3.0f;
            label_text(Id::shoulder_side,sh);
            constexpr std::array sides{Id::left,Id::center,Id::right};
            constexpr std::array side_ids{"##side0","##side1","##side2"};
            const int side=v.shoulder_center?1:v.shoulder_right?2:0;
            for(int i=0;i<3;++i){
                if(i)ImGui::SameLine(0.0f,gap);
                if(pill_button(side_ids[i],text(sides[i]),w3,38.0f,side==i,sh,true)){
                    v.shoulder_center=i==1;
                    if(i!=1){v.shoulder_right=i==2;if(!v.shoulder_lateral_cm)v.shoulder_lateral_cm=40;}
                    changed=true;
                }
            }
            vspace(6.0f);
            int distance=v.shoulder_distance_cm?v.shoulder_distance_cm:200;
            if(slim_slider(format(Id::shoulder_distance,distance).c_str(),"##distance",distance,110,300,sh)){
                v.shoulder_distance_cm=distance;changed=true;
            }
            vspace(4.0f);
            changed|=slim_slider(format(Id::shoulder_height,v.shoulder_height_tenths_cm/10.0).c_str(),"##height",v.shoulder_height_tenths_cm,-250,250,sh);
            vspace(4.0f);
            int lateral=v.shoulder_center?0:(v.shoulder_right?-v.shoulder_lateral_cm:v.shoulder_lateral_cm);
            if(slim_slider(format(Id::shoulder_position,lateral*100/60).c_str(),"##position",lateral,-60,60,sh)){
                v.shoulder_lateral_cm=std::abs(lateral);v.shoulder_center=lateral==0;
                if(lateral)v.shoulder_right=lateral<0;
                changed=true;
            }
            note(Id::composition_help);
            vspace(4.0f);
            changed|=fov("##sh_fov",v.shoulder_fov,sh,120);
        }
        end_card();
        vspace(6.0f);
        if(begin_card("##card_sh_dyn")){
            changed|=check_box("##sh_action",text(Id::action_camera),v.shoulder_action_camera,sh);
            note(Id::action_camera_help);
            vspace(4.0f);
            changed|=check_box("##sh_quick",text(Id::shoulder_quick_adjust),v.shoulder_quick_adjust,sh);
            note(Id::shoulder_quick_hint);
            note(Id::shoulder_quick_hint2);
            vspace(6.0f);
            {
                const float avail=has_custom_draw()?ImGui::GetContentRegionAvail().x:440.0f;
                const ImVec2 irow=has_custom_draw()?ImGui::GetCursorScreenPos():ImVec2(0.0f,0.0f);
                const float step_w=128.0f;
                const float check_w=v.shoulder_idle_cinema?(std::max)(180.0f,avail-step_w-8.0f):avail;
                changed|=check_box("##sh_idle_cinema",text(Id::shoulder_idle_cinema),v.shoulder_idle_cinema,sh,check_w);
                if(v.shoulder_idle_cinema&&has_custom_draw()){
                    const ImVec2 after=ImGui::GetCursorScreenPos();
                    const float bw=36.0f,bh=26.0f,val_w=46.0f,g=4.0f;
                    const float sx=irow.x+(std::max)(188.0f,avail-(bw*2.0f+val_w+g*2.0f));
                    ImGui::SetCursorScreenPos(ImVec2(sx,irow.y-2.0f));
                    if(pill_button("##sh_idle_dec","-",bw,bh,false,sh&&v.shoulder_idle_delay_s>5)){
                        v.shoulder_idle_delay_s=(std::max)(5,v.shoulder_idle_delay_s-5);changed=true;
                    }
                    const std::string delay_txt=format(Id::shoulder_idle_delay_short,v.shoulder_idle_delay_s);
                    const ImVec2 ts=ImGui::CalcTextSize(delay_txt.c_str());
                    const float tx=sx+bw+g+(std::max)(0.0f,(val_w-ts.x)*0.5f);
                    const float ty=irow.y-2.0f+(std::max)(0.0f,(bh-ts.y)*0.5f);
                    ImGui::GetWindowDrawList()->AddText(ImVec2(tx,ty),sh?Colors::text_primary:Colors::text_disabled,delay_txt.c_str());
                    ImGui::SetCursorScreenPos(ImVec2(sx+bw+g+val_w+g,irow.y-2.0f));
                    if(pill_button("##sh_idle_inc","+",bw,bh,false,sh&&v.shoulder_idle_delay_s<60)){
                        v.shoulder_idle_delay_s=(std::min)(60,v.shoulder_idle_delay_s+5);changed=true;
                    }
                    ImGui::SetCursorScreenPos(ImVec2(irow.x,(std::max)(after.y,irow.y+bh+2.0f)));
                }
            }
        }
        end_card();
        return changed;
    }
    bool hud_map(Values& v){
        if(!has_custom_draw())return false;
        constexpr std::array parts{Id::hud_minimap,Id::hud_quest,Id::hud_party,Id::hud_role,Id::hud_skills,
            Id::hud_ping,Id::hud_markers,Id::hud_dialogue,Id::hud_stamina};
        const auto hidden=[&](int i){return i==7?v.plot_clean_ui:(v.hud_custom_mask&(1<<(i==8?7:i)))!=0;};
        const auto toggle=[&](int i){if(i==7)v.plot_clean_ui=!v.plot_clean_ui;else v.hud_custom_mask^=1<<(i==8?7:i);};
        bool changed{};
        note(Id::hud_map_legend);
        const float avail=(std::max)(220.0f,ImGui::GetContentRegionAvail().x);
        const float scale=avail/720.0f;
        const float map_w=720.0f*scale,map_h=405.0f*scale;
        const ImVec2 origin=ImGui::GetCursorScreenPos();
        auto* dl=ImGui::GetWindowDrawList();
        dl->AddRectFilled(origin,ImVec2(origin.x+map_w,origin.y+map_h),IM_COL32(15,20,28,255),8.0f);
        dl->AddRect(origin,ImVec2(origin.x+map_w,origin.y+map_h),IM_COL32(75,92,112,255),8.0f,0,1.0f);
        // Center character silhouette anchor matching FirstPersonPanel::draw_hud_map.
        const float cx=origin.x+360.0f*scale;
        dl->AddCircleFilled(ImVec2(cx,origin.y+164.0f*scale),16.0f*scale,IM_COL32(28,37,49,255),20);
        dl->AddCircle(ImVec2(cx,origin.y+164.0f*scale),16.0f*scale,IM_COL32(44,56,72,255),20,1.0f);
        dl->AddRectFilled(ImVec2(cx-28.0f*scale,origin.y+184.0f*scale),ImVec2(cx+28.0f*scale,origin.y+218.0f*scale),IM_COL32(28,37,49,255),10.0f*scale);
        dl->AddRect(ImVec2(cx-28.0f*scale,origin.y+184.0f*scale),ImVec2(cx+28.0f*scale,origin.y+218.0f*scale),IM_COL32(44,56,72,255),10.0f*scale,0,1.0f);

        ImGui::PushID("hud_regions");
        for(int i=0;i<static_cast<int>(parts.size());++i){
            const RECT box=wuwa_settings::Panel::hud_map_item_rect(i);
            const ImVec2 b0(origin.x+static_cast<float>(box.left-20)*scale,origin.y+static_cast<float>(box.top-56)*scale);
            const ImVec2 b1(origin.x+static_cast<float>(box.right-20)*scale,origin.y+static_cast<float>(box.bottom-56)*scale);
            ImGui::SetCursorScreenPos(b0);
            ImGui::PushID(i);
            const bool clicked=ImGui::InvisibleButton("##region",ImVec2((std::max)(8.0f,b1.x-b0.x),(std::max)(8.0f,b1.y-b0.y)));
            const bool hovered=v.immersive_hud&&ImGui::IsItemHovered();
            if(v.immersive_hud&&clicked){toggle(i);changed=true;}
            const bool is_hidden=hidden(i);
            const ImU32 fill=(v.immersive_hud&&is_hidden)?(hovered?Colors::pill_sel_hover:Colors::pill_sel_bg):
                (hovered?Colors::pill_hover:IM_COL32(26,33,44,255));
            const ImU32 border=(v.immersive_hud&&is_hidden)?Colors::accent:IM_COL32(78,94,114,255);
            dl->AddRectFilled(b0,b1,fill,6.0f);
            dl->AddRect(b0,b1,border,6.0f,0,is_hidden?1.2f:1.0f);
            if(i==2){
                const ImVec2 wc((b0.x+b1.x)*0.5f,(b0.y+b1.y)*0.5f);
                dl->AddCircle(wc,30.0f*scale,v.immersive_hud&&is_hidden?IM_COL32(64,132,148,255):IM_COL32(48,60,76,255),24,1.0f);
            }else if(i==8){
                const float bar_y0=b1.y-12.0f*scale,bar_y1=b1.y-6.0f*scale,mid=(b0.x+b1.x)*0.5f;
                dl->AddRectFilled(ImVec2(b0.x+10.0f*scale,bar_y0),ImVec2(mid-2.0f*scale,bar_y1),IM_COL32(235,196,78,255),2.0f);
                dl->AddRectFilled(ImVec2(mid+2.0f*scale,bar_y0),ImVec2(b1.x-10.0f*scale,bar_y1),IM_COL32(92,208,132,255),2.0f);
            }
            if(is_hidden){
                dl->AddCircleFilled(ImVec2(b1.x-8.0f*scale,b0.y+8.0f*scale),(std::max)(3.0f,4.0f*scale),
                    v.immersive_hud?Colors::accent:Colors::text_disabled,12);
            }
            const char* lbl=text(parts[i]);
            const ImVec2 ts=ImGui::CalcTextSize(lbl);
            const float text_bottom=i==8?b1.y-14.0f*scale:b1.y-2.0f;
            const float tx=b0.x+(std::max)(2.0f,(b1.x-b0.x-ts.x)*0.5f);
            const float ty=b0.y+(std::max)(1.0f,(text_bottom-b0.y-ts.y)*0.5f);
            dl->PushClipRect(ImVec2(b0.x+2.0f,b0.y+1.0f),ImVec2(b1.x-2.0f,text_bottom),true);
            dl->AddText(ImVec2(tx,ty),!v.immersive_hud?IM_COL32(104,118,134,255):is_hidden?IM_COL32(238,245,252,255):IM_COL32(156,173,192,255),lbl);
            dl->PopClipRect();
            if(hovered&&imgui_function_table_instance()->SetTooltipV)ImGui::SetTooltip("%s",lbl);
            ImGui::PopID();
        }
        ImGui::PopID();
        ImGui::SetCursorScreenPos(ImVec2(origin.x,origin.y+map_h+4.0f));
        return changed;
    }
    bool general(Values& v){
        bool changed{};
        constexpr std::array<const char*,6> names{"Chinese (Simplified)","English","Japanese","Korean","Russian","Chinese (Traditional)"};
        const auto language_name=[&](int i){
            const auto* name=wuwa_settings::Panel::language_name(i);
            return has_text(name)?utf8(name):std::string(names[i]);
        };
        if(begin_card("##card_gen_lang")){
            const float avail=has_custom_draw()?ImGui::GetContentRegionAvail().x:440.0f;
            const float combo_w=198.0f;
            const ImVec2 row=has_custom_draw()?ImGui::GetCursorScreenPos():ImVec2(0.0f,0.0f);
            if(has_custom_draw())ImGui::SetCursorScreenPos(ImVec2(row.x,row.y+4.0f));
            label_text(Id::language);
            if(has_custom_draw()){
                ImGui::SetCursorScreenPos(ImVec2(row.x+(std::max)(120.0f,avail-combo_w),row.y));
                ImGui::SetNextItemWidth(combo_w);
            }
            const auto* t=imgui_function_table_instance();
            const bool styled=t&&t->PushStyleColor&&t->PushStyleVar;
            if(styled){
                ImGui::PushStyleColor(ImGuiCol_FrameBg,Colors::pill_bg);
                ImGui::PushStyleColor(ImGuiCol_FrameBgHovered,Colors::pill_hover);
                ImGui::PushStyleColor(ImGuiCol_FrameBgActive,Colors::pill_sel_bg);
                ImGui::PushStyleColor(ImGuiCol_Button,Colors::pill_bg);
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered,Colors::pill_hover);
                ImGui::PushStyleColor(ImGuiCol_PopupBg,Colors::card_bg);
                ImGui::PushStyleColor(ImGuiCol_Border,Colors::pill_border);
                ImGui::PushStyleColor(ImGuiCol_Header,Colors::pill_sel_bg);
                ImGui::PushStyleColor(ImGuiCol_HeaderHovered,Colors::pill_sel_hover);
                ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding,6.0f);
                ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize,1.0f);
                ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,ImVec2(10.0f,6.0f));
            }
            if(t&&t->BeginCombo&&ImGui::BeginCombo("##language",language_name(v.language).c_str())){
                for(int i=0;i<6;++i){
                    if(ImGui::Selectable(language_name(i).c_str(),v.language==i)){v.language=i;changed=true;}
                }
                ImGui::EndCombo();
            }
            if(styled){ImGui::PopStyleVar(3);ImGui::PopStyleColor(9);}
        }
        end_card();

        vspace(6.0f);
        if(begin_card("##card_gen_hud")){
            const float avail=has_custom_draw()?ImGui::GetContentRegionAvail().x:440.0f;
            const float gap=8.0f;
            const ImVec2 top=has_custom_draw()?ImGui::GetCursorScreenPos():ImVec2(0.0f,0.0f);
            label_text(Id::hud);
            if(has_custom_draw()){
                const ImVec2 after=ImGui::GetCursorScreenPos();
                const float en_w=16.0f+8.0f+ImGui::CalcTextSize(text(Id::hud_enable)).x+6.0f;
                ImGui::SetCursorScreenPos(ImVec2(top.x+(std::max)(140.0f,avail-en_w),top.y-2.0f));
                changed|=check_box("##hud_en",text(Id::hud_enable),v.immersive_hud,true,en_w);
                ImGui::SetCursorScreenPos(ImVec2(top.x,(std::max)(after.y,top.y+24.0f)));
            }
            const float w2=(avail-gap)*0.5f;
            if(pill_button("##hud_always",text(Id::hud_always),w2,34.0f,!v.hud_auto_hide,v.immersive_hud,true)){v.hud_auto_hide=false;changed=true;}
            ImGui::SameLine(0.0f,gap);
            if(pill_button("##hud_out",text(Id::hud_outcombat),w2,34.0f,v.hud_auto_hide,v.immersive_hud,true)){v.hud_auto_hide=true;changed=true;}

            if(v.hud_auto_hide){
                vspace(4.0f);
                const ImVec2 drow=has_custom_draw()?ImGui::GetCursorScreenPos():ImVec2(0.0f,0.0f);
                if(has_custom_draw())ImGui::SetCursorScreenPos(ImVec2(drow.x,drow.y+5.0f));
                colored_text(format(Id::hud_delay,v.hud_hide_delay).c_str(),v.immersive_hud?Colors::text_primary:Colors::text_disabled);
                if(has_custom_draw()){
                    const float bw=42.0f,bh=28.0f;
                    ImGui::SetCursorScreenPos(ImVec2(drow.x+(std::max)(160.0f,avail-bw*2.0f-gap),drow.y));
                    if(pill_button("##hud_delay_dec","-",bw,bh,false,v.immersive_hud&&v.hud_hide_delay>1)){--v.hud_hide_delay;changed=true;}
                    ImGui::SameLine(0.0f,gap);
                    if(pill_button("##hud_delay_inc","+",bw,bh,false,v.immersive_hud&&v.hud_hide_delay<30)){++v.hud_hide_delay;changed=true;}
                }
            }

            vspace(4.0f);
            label_text(Id::hud_scope);
            constexpr std::array levels{Id::hud_none,Id::hud_partial,Id::hud_all,Id::hud_custom};
            constexpr std::array level_ids{"##hmode0","##hmode1","##hmode2","##hmode3"};
            const float w4=(avail-gap*3.0f)*0.25f;
            for(int i=0;i<4;++i){
                if(i)ImGui::SameLine(0.0f,gap);
                if(pill_button(level_ids[i],text(levels[i]),w4,34.0f,v.hud_hide_mode==i,v.immersive_hud)){
                    v.hud_hide_mode=i;
                    if(i!=3)hud_map_open_=false;
                    changed=true;
                }
            }

            vspace(4.0f);
            if(v.hud_hide_mode==3){
                int hidden_count=v.plot_clean_ui?1:0;
                for(int i=0;i<8;++i)if(v.hud_custom_mask&(1<<i))++hidden_count;
                if(pill_button("##hud_map_toggle",format(Id::hud_open_map,hidden_count).c_str(),avail,36.0f,hud_map_open_,v.immersive_hud)){
                    hud_map_open_=!hud_map_open_;
                }
                if(hud_map_open_){
                    vspace(4.0f);
                    changed|=hud_map(v);
                }
            }else{
                note(!v.immersive_hud?Id::need_hud:v.hud_hide_mode==1?Id::hud_hidden_help:v.hud_hide_mode==2?Id::hud_all_help:Id::hud_show_help);
            }

            vspace(4.0f);
            changed|=slim_slider(format(Id::hud_scale,v.hud_scale).c_str(),"##hud_scale",v.hud_scale,60,120,v.immersive_hud);
        }
        end_card();

        vspace(6.0f);
        if(begin_card("##card_gen_combat")){
            const float avail=has_custom_draw()?ImGui::GetContentRegionAvail().x:440.0f;
            const float gap=8.0f;
            label_text(Id::battle);
            constexpr std::array cmodes{Id::combat_off,Id::combat_fp_shoulder,Id::combat_fp_orig,Id::combat_all_orig};
            constexpr std::array cmode_ids{"##cmode0","##cmode1","##cmode2","##cmode3"};
            constexpr std::array chelps{Id::combat_help_0,Id::combat_help_1,Id::combat_help_2,Id::combat_help_3};
            const float w4=(avail-gap*3.0f)*0.25f;
            for(int i=0;i<4;++i){
                if(i)ImGui::SameLine(0.0f,gap);
                if(pill_button(cmode_ids[i],text(cmodes[i]),w4,34.0f,v.combat_view_mode==i,true)){
                    wuwa_settings::set_combat_view_mode(v,i);changed=true;
                }
            }
            note(chelps[std::clamp(v.combat_view_mode,0,3)]);
            vspace(4.0f);
            changed|=check_box("##pad_cycle",text(Id::gamepad_cycle),v.gamepad_cycle_view,true);
        }
        end_card();

        vspace(6.0f);
        if(begin_card("##card_gen_motion")){
            changed|=check_box("##soar_cam",text(Id::soaring_camera),v.soaring_camera,true);
            if(v.soaring_camera){
                vspace(2.0f);
                changed|=slim_slider(format(Id::soaring_intensity,v.soaring_intensity).c_str(),"##soar_int",v.soaring_intensity,0,150,true);
            }
            vspace(4.0f);
            changed|=check_box("##motor_cam",text(Id::motorcycle_camera),v.motorcycle_camera,true);
            if(v.motorcycle_camera){
                vspace(2.0f);
                changed|=slim_slider(format(Id::motorcycle_intensity,v.motorcycle_intensity).c_str(),"##motor_int",v.motorcycle_intensity,0,150,true);
            }
            changed|=check_box("##mecha_cam",text(Id::mecha_camera),v.mecha_camera,true);
            if(v.mecha_camera){
                vspace(2.0f);
                changed|=slim_slider(format(Id::mecha_intensity,v.mecha_intensity).c_str(),"##mecha_int",v.mecha_intensity,0,150,true);
            }
        }
        end_card();

        vspace(6.0f);
        if(begin_card("##card_gen_diag")){
            const auto diag=wuwa_settings::diagnostics.get();
            const int blocked=diag.blocked_count();
            const bool any_wait=diag.any_waiting();
            const float avail=has_custom_draw()?ImGui::GetContentRegionAvail().x:440.0f;
            const ImVec2 top=has_custom_draw()?ImGui::GetCursorScreenPos():ImVec2(0.0f,0.0f);
            label_text(Id::diag_title);
            if(blocked>0)colored_text(format(Id::diag_blocked,blocked).c_str(),Colors::status_err);
            else if(any_wait)colored_text(text(Id::diag_waiting),Colors::text_muted);
            else colored_text(text(Id::diag_all_ok),Colors::status_ok);
            if(has_custom_draw()){
                const ImVec2 after=ImGui::GetCursorScreenPos();
                const float btn_w=134.0f,btn_h=34.0f;
                ImGui::SetCursorScreenPos(ImVec2(top.x+(std::max)(180.0f,avail-btn_w),top.y+3.0f));
                if(pill_button("##diag_toggle",text(Id::diag_open),btn_w,btn_h,diag_open_,true))diag_open_=!diag_open_;
                ImGui::SetCursorScreenPos(ImVec2(top.x,(std::max)(after.y,top.y+btn_h+6.0f)));
            }
            if(diag_open_){
                vspace(4.0f);
                const auto skin=wuwa_auto_skin::get_status();
                if(!skin.detail.empty()){wrapped_text(utf8(skin.detail.c_str()).c_str(),Colors::text_muted);vspace(2.0f);}
                struct DiagItem { Id title; int state; std::string detail; const char* id; };
                const auto st=[](bool ok,bool wait,bool off){return off?3:(ok?2:(wait?1:0));};
                const auto detail=[&](const std::string& code){
                    if(label_language(Id::diag_title)==0)if(auto zh=wuwa_settings_text::diagnostic_zh(code))return utf8(zh);
                    return code;
                };
                const auto fac_det=diag.facing_error.empty()?detail(diag.facing_stage):diag.facing_error+" ("+diag.facing_stage+")";
                const auto vw_det=!diag.view_error.empty()?diag.view_error:detail(diag.view_caps.empty()?diag.view_stage:diag.view_caps);
                const auto hd_det=diag.hud_error.empty()?detail(diag.hud_stage):diag.hud_error+" ("+diag.hud_stage+")";
                const auto act_det=detail(diag.action_code)+"  "+text(Id::idle_compensation)+":"+(diag.idle_comp_active?"ON":"OFF")+"  "+
                    text(Id::attack_compensation)+":"+(diag.attack_comp_active?"ON":"OFF");
                const std::array<DiagItem,6> items{{
                    {Id::diag_sec_base,diag.camera,detail(diag.base_code),"##diag0"},
                    {Id::diag_mask,diag.mask,detail(diag.mask_detail()),"##diag5"},
                    {Id::diag_sec_facing,st(diag.facing_ok,diag.facing_waiting,diag.facing_disabled),fac_det,"##diag1"},
                    {Id::diag_sec_view,st(diag.view_ok,diag.view_waiting,diag.view_disabled),vw_det,"##diag2"},
                    {Id::diag_sec_hud,st(diag.hud_ok,diag.hud_waiting,diag.hud_disabled),hd_det,"##diag3"},
                    {Id::diag_sec_action,diag.action,act_det,"##diag4"}
                }};
                for(const auto& item:items){
                    const ImU32 bcol=item.state==0?Colors::diag_err_border:item.state==2?Colors::diag_ok_border:Colors::pill_border;
                    if(begin_card(item.id,bcol)){
                        const float inner=has_custom_draw()?ImGui::GetContentRegionAvail().x:400.0f;
                        const ImVec2 p=has_custom_draw()?ImGui::GetCursorScreenPos():ImVec2(0.0f,0.0f);
                        label_text(item.title);
                        const char* badge=text(item.state==2?Id::diag_status_ok:item.state==3?Id::diag_status_off:item.state==1?Id::diag_status_wait:Id::diag_status_blocked);
                        const ImU32 scol=item.state==2?Colors::status_ok:(item.state==1||item.state==3)?Colors::text_muted:Colors::status_err;
                        if(has_custom_draw()){
                            const ImVec2 after_t=ImGui::GetCursorScreenPos();
                            const float bw=ImGui::CalcTextSize(badge).x;
                            ImGui::SetCursorScreenPos(ImVec2(p.x+(std::max)(120.0f,inner-bw),p.y));
                            colored_text(badge,scol);
                            ImGui::SetCursorScreenPos(ImVec2(p.x,after_t.y));
                        }else colored_text(badge,scol);
                        wrapped_text(item.detail.c_str(),Colors::text_muted);
                    }
                    end_card();
                }
                if(!diag.profile.empty())wrapped_text(diag.profile.c_str(),Colors::text_footer);
                wrapped_text(text(Id::diag_log_hint),Colors::text_footer);
            }
        }
        end_card();
        return changed;
    }
    bool bindings(Values& v){
        bool changed{};
        const float avail=has_custom_draw()?ImGui::GetContentRegionAvail().x:440.0f;
        const float gap=8.0f,def_w=78.0f,label_w=148.0f,row_h=32.0f;
        const float key_w=(std::max)(110.0f,avail-label_w-def_w-gap*2.0f);
        for(int i=0;i<2;++i){
            ImGui::PushID(i);
            const bool settings=i==1;
            const auto name=utf8(wuwa_keys::describe({static_cast<uint32_t>(settings?v.settings_key:v.cycle_key),
                static_cast<uint32_t>(settings?v.settings_modifiers:v.cycle_modifiers)}).c_str());
            if(has_custom_draw()){
                const ImVec2 row=ImGui::GetCursorScreenPos();
                ImGui::SetCursorScreenPos(ImVec2(row.x,row.y+7.0f));
                label_text(settings?Id::settings_shortcut:Id::shortcut);
                ImGui::SetCursorScreenPos(ImVec2(row.x+label_w+gap,row.y));
                if(pill_button("##bind",recording_.target==i?text(Id::record):name.c_str(),key_w,row_h,recording_.target==i,true)){
                    recording_={i,false};
                }
                ImGui::SameLine(0.0f,gap);
                if(pill_button("##def",text(Id::default_key),def_w,row_h,false,true)){
                    recording_.clear();
                    const bool accepted=assign_binding(v,settings,{settings?static_cast<uint32_t>(VK_F11):static_cast<uint32_t>('Z'),0});
                    changed|=accepted;recording_.invalid=!accepted;
                }
                vspace(2.0f);
            }else{
                note(settings?Id::settings_shortcut:Id::shortcut);
                if(ImGui::Button(recording_.target==i?text(Id::record):name.c_str()))recording_={i,false};
                ImGui::SameLine();
                if(ImGui::Button(text(Id::default_key))){
                    recording_.clear();
                    const bool accepted=assign_binding(v,settings,{settings?static_cast<uint32_t>(VK_F11):static_cast<uint32_t>('Z'),0});
                    changed|=accepted;recording_.invalid=!accepted;
                }
            }
            ImGui::PopID();
        }
        note(recording_.invalid?Id::invalid_key:recording_.target>=0?Id::record_help:Id::shortcut_help,
            recording_.invalid?Colors::status_err:Colors::text_muted);
        return changed;
    }
    void refresh_language(int pref){
        auto* table=imgui_function_table_instance();
        auto* current_font=table&&table->GetFont?ImGui::GetFont():nullptr;
        if(current_font!=font_||preference_!=pref){
            font_=current_font;preference_=pref;glyphs_.fill(0);
            language_=language_supported(pref,[&](wchar_t cp){return glyph(cp);})?pref:1;
        }
    }
    void save(const Values& v){
        wuwa_settings::store.set(v);
        save_failed_=!wuwa_settings::store.save();
    }
public:
    void reset(){
        font_=nullptr;preference_=-1;glyphs_.fill(0);recording_.clear();
        revision_=state.revision();save_failed_=false;hud_map_open_=false;diag_open_=false;
    }
    void sync(){
        const auto revision=state.revision();
        if(revision_!=revision){recording_.clear();revision_=revision;}
    }
    bool recording()const{return recording_.target>=0;}
    void record_key(wuwa_keys::Binding binding){
        auto v=wuwa_settings::store.get();
        if(recording_.apply(v,binding))save(v);
    }
    void draw_gdi_open_notice(){
        sync();
        const auto v=wuwa_settings::store.get();
        refresh_language(v.language);
        const bool chinese=language_==0||language_==5;
        const char* notice=chinese?
            "独立 F11 设置窗口已打开，关闭该窗口后即可在 ReShade 内继续调整。":
            "The standalone F11 settings window is currently open. Close it to edit settings here in ReShade.";
        const bool framed=has_custom_draw();
        if(framed){
            const float avail=(std::max)(260.0f,ImGui::GetContentRegionAvail().x);
            const float canvas_w=(std::min)(avail,536.0f);
            ImGui::PushStyleColor(ImGuiCol_ChildBg,Colors::canvas_bg);
            ImGui::PushStyleColor(ImGuiCol_Border,Colors::card_border);
            ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding,8.0f);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,ImVec2(16.0f,14.0f));
            if(ImGui::BeginChild("##wuwa_gdi_notice",ImVec2(canvas_w,0.0f),
                ImGuiChildFlags_Borders|ImGuiChildFlags_AutoResizeY|ImGuiChildFlags_AlwaysUseWindowPadding,
                ImGuiWindowFlags_NoScrollbar|ImGuiWindowFlags_NoScrollWithMouse)){
                colored_text(text(Id::title),Colors::text_title);
                vspace(6.0f);
                if(begin_card("##card_gdi_open")){
                    wrapped_text(notice,Colors::text_primary);
                }
                end_card();
            }
            ImGui::EndChild();
            ImGui::PopStyleVar(2);
            ImGui::PopStyleColor(2);
        }else{
            wrapped_text(notice,Colors::text_primary);
        }
    }
    void draw_settings_contents(HWND window){
        sync();
        auto v=wuwa_settings::store.get();
        refresh_language(v.language);
        const bool framed=has_custom_draw();
        bool changed{};
        const auto draw_body=[&](){
            const auto* table=imgui_function_table_instance();
            const float avail=table->GetContentRegionAvail
                ? (std::max)(1.0f,ImGui::GetContentRegionAvail().x) : 440.0f;
            if(framed){
                const ImVec2 hdr=ImGui::GetCursorScreenPos();
                colored_text(text(Id::title),Colors::text_title);
                const ImVec2 after_hdr=ImGui::GetCursorScreenPos();
                const auto gdi_key=utf8(wuwa_keys::describe({static_cast<uint32_t>(v.settings_key),static_cast<uint32_t>(v.settings_modifiers)}).c_str());
                const std::string pop_lbl=gdi_key.empty()?"F11":gdi_key;
                const float pop_w=(std::max)(58.0f,ImGui::CalcTextSize(pop_lbl.c_str()).x+22.0f);
                ImGui::SetCursorScreenPos(ImVec2(hdr.x+(std::max)(160.0f,avail-pop_w),hdr.y-3.0f));
                if(pill_button("##open_win32",pop_lbl.c_str(),pop_w,26.0f,false,true))state.request_gdi(window);
                if(ImGui::IsItemHovered()&&imgui_function_table_instance()->SetTooltipV){
                    ImGui::SetTooltip("%s",language_==0||language_==5?"打开独立设置窗口":"Open standalone settings window");
                }
                ImGui::SetCursorScreenPos(ImVec2(hdr.x,(std::max)(after_hdr.y,hdr.y+28.0f)));
                vspace(4.0f);
            }
            if(language_!=v.language){
                if(framed){
                    if(begin_card("##card_font_warn",Colors::diag_err_border)){
                        wrapped_text("This font is missing glyphs for the saved language. Select a system font in ReShade Settings, or open the Windows panel.",Colors::text_primary);
                        vspace(4.0f);
                        if(pill_button("##open_win32_warn","Open Windows settings panel",ImGui::GetContentRegionAvail().x,30.0f,false,true)){
                            state.request_gdi(window);
                        }
                    }
                    end_card();
                    vspace(6.0f);
                }else{
                    ImGui::TextWrapped("This font is missing glyphs for the saved language. Select a system font in ReShade Settings, or open the Windows panel.");
                    if(ImGui::Button("Open Windows settings panel"))state.request_gdi(window);
                }
            }
            const auto ext_tabs=wuwa_ext_host::registry.snapshot_tabs();
            const wuwa_ext_host::RegisteredTab* active_ext{};
            if(!active_ext_tab_.empty()){
                for(const auto& et:ext_tabs){
                    if(et.id==active_ext_tab_){active_ext=&et;break;}
                }
                if(!active_ext)active_ext_tab_.clear();
            }
            if(!ext_tabs.empty()){
                const size_t peer_count=1+ext_tabs.size();
                const float pgap=8.0f;
                const float close_w=(std::min)(84.0f,avail*0.2f);
                const float lane_w=(std::max)(1.0f,avail-close_w-pgap*2.0f);
                const float peer_w=(std::max)(1.0f,(lane_w-pgap*static_cast<float>(peer_count-1))/static_cast<float>(peer_count));
                if(framed){
                    const ImVec2 pos=ImGui::GetCursorScreenPos();
                    auto* dl=ImGui::GetWindowDrawList();
                    const ImVec2 from(pos.x-3.0f,pos.y-3.0f),to(pos.x+lane_w+3.0f,pos.y+41.0f);
                    dl->AddRectFilled(from,to,IM_COL32(14,19,27,255),8.0f);
                    dl->AddRect(from,to,Colors::card_border,8.0f,0,1.0f);
                }
                constexpr std::array<const char*,6> cam_names{"\xE9\xB8\xA3\xE6\xBD\xAE\xE7\x9B\xB8\xE6\x9C\xBA","WuWaCamera","\xE9\xB3\xB4\xE6\xBD\xAE\xE3\x82\xAB\xE3\x83\xA1\xE3\x83\xA9","\xEB\xAA\x85\xEC\xA1\xB0 \xEC\xB9\xB4\xEB\xA9\x94\xEB\x9D\xBC","Камера WuWa","\xE9\xB3\xB4\xE6\xBD\xAE\xE7\x9B\xB8\xE6\xA9\x9F"};
                const char* cam_lbl=cam_names[static_cast<size_t>(std::clamp(language_,0,5))];
                if(pill_button("##peer_cam",cam_lbl,peer_w,38.0f,!active_ext,true)){
                    if(active_ext){active_ext_tab_.clear();active_ext=nullptr;recording_.clear();}
                }
                for(size_t j=0;j<ext_tabs.size();++j){
                    ImGui::SameLine(0.0f,pgap);
                    const auto& et=ext_tabs[j];
                    const std::string ext_btn_id="##peer_ext_"+et.id;
                    const char* raw_title=et.desc.get_tab_title?et.desc.get_tab_title(et.desc.user_data,static_cast<uint32_t>(std::clamp(language_,0,5))):nullptr;
                    const char* tab_lbl=(raw_title&&raw_title[0])?raw_title:"WuWaLive";
                    const bool selected=active_ext&&active_ext->id==et.id;
                    if(pill_button(ext_btn_id.c_str(),tab_lbl,peer_w,38.0f,selected,true)){
                        if(!selected){hud_map_open_=false;diag_open_=false;active_ext_tab_=et.id;active_ext=&et;recording_.clear();}
                    }
                }
                ImGui::SameLine(0.0f,pgap*2.0f);
                if(pill_button("##settings_close",text(Id::close),close_w,38.0f,false,true))state.close(window);
                ImGui::Separator();
                vspace(4.0f);
            }
            if(active_ext&&active_ext->desc.render_tab){
                const auto ui_api=make_ext_ui_api(avail,framed);
                active_ext->desc.render_tab(active_ext->desc.user_data,&ui_api,this);
            }else if(!framed&&ext_tabs.empty()&&table->BeginTabBar){
                if(ImGui::BeginTabBar("##camera_pages")){
                    constexpr std::array pages{Id::general,Id::first_person,Id::shoulder};
                    constexpr std::array page_ids{"###general","###first_person","###shoulder"};
                    for(size_t i=0;i<pages.size();++i){
                        const auto name=std::string(text(pages[i]))+page_ids[i];
                        if(ImGui::BeginTabItem(name.c_str())){
                            const auto selected=i==0?Page::general:i==1?Page::first_person:Page::shoulder;
                            if(page_!=selected){page_=selected;recording_.clear();}
                            changed|=i==0?general(v):i==1?first_person(v):shoulder(v);
                            ImGui::EndTabItem();
                        }
                    }
                    ImGui::EndTabBar();
                }
            }else{
                const float gap=10.0f;
                const float tab_w=(std::max)(1.0f,(avail-gap*2.0f)/3.0f);
                constexpr std::array pages{Id::general,Id::first_person,Id::shoulder};
                constexpr std::array tab_ids{"##tab_gen","##tab_fp","##tab_sh"};
                constexpr std::array targets{Page::general,Page::first_person,Page::shoulder};
                for(size_t i=0;i<pages.size();++i){
                    if(i)ImGui::SameLine(0.0f,gap);
                    const bool selected=page_==targets[i];
                    if(pill_button(tab_ids[i],text(pages[i]),tab_w,30.0f,selected,true)&&!selected){
                        if(targets[i]!=Page::general){hud_map_open_=false;diag_open_=false;}
                        page_=targets[i];
                        recording_.clear();
                    }
                }
                vspace(8.0f);
                changed|=page_==Page::general?general(v):page_==Page::first_person?first_person(v):shoulder(v);
            }
            if(framed||!ext_tabs.empty())vspace(8.0f);
            if(!active_ext)changed|=bindings(v);
            vspace(4.0f);
            if(framed){
                if(pill_button("##reset_page",text(Id::reset),avail,32.0f,false,true)){
                    if(active_ext){
                        if(active_ext->desc.reset_tab)active_ext->desc.reset_tab(active_ext->desc.user_data);
                    }else{
                        wuwa_settings::Panel::reset_page(v,page_);if(page_==Page::first_person)eye_advanced_open_=false;changed=true;
                    }
                }
                vspace(4.0f);
                const ImVec2 foot=ImGui::GetCursorScreenPos();
                colored_text("by BEILV123",Colors::text_footer);
                const char* save_txt=text(Id::save);
                const float sw=ImGui::CalcTextSize(save_txt).x;
                ImGui::SetCursorScreenPos(ImVec2(foot.x+(std::max)(120.0f,avail-sw),foot.y));
                colored_text(save_txt,Colors::text_footer);
            }else{
                if(ImGui::Button(text(Id::reset))){
                    if(active_ext){
                        if(active_ext->desc.reset_tab)active_ext->desc.reset_tab(active_ext->desc.user_data);
                    }else{
                        wuwa_settings::Panel::reset_page(v,page_);if(page_==Page::first_person)eye_advanced_open_=false;changed=true;
                    }
                }
            }
            if(changed)save(v);
            if(save_failed_)colored_text("Settings could not be saved.",Colors::status_err);
        };
        if(framed){
            const float avail=(std::max)(260.0f,ImGui::GetContentRegionAvail().x);
            const float canvas_w=(std::min)(avail,536.0f);
            ImGui::PushStyleColor(ImGuiCol_ChildBg,Colors::canvas_bg);
            ImGui::PushStyleColor(ImGuiCol_Border,Colors::card_border);
            ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding,8.0f);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,ImVec2(16.0f,14.0f));
            if(ImGui::BeginChild("##wuwa_canvas",ImVec2(canvas_w,0.0f),
                ImGuiChildFlags_Borders|ImGuiChildFlags_AutoResizeY|ImGuiChildFlags_AlwaysUseWindowPadding,
                ImGuiWindowFlags_NoScrollbar|ImGuiWindowFlags_NoScrollWithMouse)){
                draw_body();
            }
            ImGui::EndChild();
            ImGui::PopStyleVar(2);
            ImGui::PopStyleColor(2);
        }else{
            draw_body();
        }
    }
};
inline Renderer renderer;
}
#endif
