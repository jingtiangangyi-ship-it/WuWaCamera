#pragma once
#define ImTextureID ImU64
#include "../overlay-sdk/imgui.h"
#include <reshade.hpp>
#include "ViewSwitchFade.hpp"
#include "FirstPersonFadeState.hpp"
#include "FirstPersonSettings.hpp"
#include "IdleShowcaseDirector.hpp"
#include "ReShadeSettingsPanel.hpp"
namespace wuwa_switch_overlay {
inline void draw(uint64_t now,HWND window=nullptr){
    if(!imgui_function_table_instance())return;
    if(wuwa_settings::store.get().enable_first_person&&wuwa_settings::store.get().dot_crosshair&&wuwa_settings::dot_eligible.load()&&
       wuwa_fade::gate.active(now,reinterpret_cast<uintptr_t>(GetForegroundWindow()))){
        const auto size=ImGui::GetIO().DisplaySize;
        const float scale=std::max(1.0f,std::min(size.x/1920.0f,size.y/1080.0f));
        const ImVec2 center(size.x*.5f,size.y*.5f);
        auto* draw=ImGui::GetForegroundDrawList();
        draw->AddCircleFilled(center,4.5f*scale,IM_COL32(0,0,0,220),24);
        draw->AddCircleFilled(center,3.0f*scale,IM_COL32(255,255,255,255),24);
    }
    const float letterbox=wuwa_settings::idle_cinema_letterbox.load();
    const float cut_fade=wuwa_settings::idle_cinema_cut_fade.load();
    if((letterbox>.001f||cut_fade>.001f)&&window&&window==GetForegroundWindow()&&!wuwa_overlay_panel::state.input_active(window)){
        const auto size=ImGui::GetIO().DisplaySize;
        const float height=wuwa_idle_showcase::letterbox_height(size.x,size.y,letterbox);
        const int alpha=static_cast<int>(255*letterbox);
        auto* draw=ImGui::GetForegroundDrawList();
        draw->AddRectFilled(ImVec2(0,0),ImVec2(size.x,height),IM_COL32(0,0,0,alpha));
        draw->AddRectFilled(ImVec2(0,size.y-height),size,IM_COL32(0,0,0,alpha));
        if(cut_fade>.001f)
            draw->AddRectFilled(ImVec2(0,height),ImVec2(size.x,size.y-height),
                IM_COL32(0,0,0,static_cast<int>(255*cut_fade)));
    }
    const float opacity=wuwa_switch_fade::state.opacity(now);
    if(opacity<=0)return;
    ImGui::GetForegroundDrawList()->AddRectFilled(ImVec2(0,0),ImGui::GetIO().DisplaySize,
        IM_COL32(0,0,0,static_cast<int>(opacity*255)));
}
}

namespace wuwa_overlay_panel {
inline bool scope(reshade::api::effect_runtime* runtime,HWND& window){
    if(!runtime||!imgui_function_table_instance())return false;
    window=static_cast<HWND>(runtime->get_hwnd());
    if(!state.attach(window,runtime))return false;
    if(window==GetForegroundWindow())return true;
    state.lose_focus(window);
    return false;
}

inline void draw_docked(reshade::api::effect_runtime* runtime){
    HWND window{};
    if(!scope(runtime,window))return;
    if(state.gdi_visible()){
        renderer.draw_gdi_open_notice();
        return;
    }
    if(ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows)||
       ImGui::IsWindowHovered(ImGuiHoveredFlags_RootAndChildWindows)||renderer.recording())state.see_dock();
    renderer.draw_settings_contents(window);
    if(ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows)||renderer.recording())state.see_dock();
}

inline void draw_frame(reshade::api::effect_runtime* runtime){
    HWND window{};
    if(!scope(runtime,window))return;
    if(state.gdi_visible()){
        state.close(window);
        renderer.sync();
        return;
    }
    state.finish_dock_frame();
    renderer.sync();
    if(renderer.recording()){
        const auto& io=ImGui::GetIO();
        const uint32_t modifiers=(io.KeyCtrl?wuwa_keys::ctrl:0U)|(io.KeyShift?wuwa_keys::shift:0U)|(io.KeyAlt?wuwa_keys::alt:0U);
        if(runtime->is_key_pressed(VK_ESCAPE))renderer.record_key({VK_ESCAPE,0});
        else for(uint32_t key=VK_BACK;key<256;++key){
            if(key==VK_ESCAPE||key==VK_CONTROL||key==VK_SHIFT||key==VK_MENU||
               (key>=VK_LSHIFT&&key<=VK_RMENU)||!runtime->is_key_pressed(key))continue;
            renderer.record_key({key,modifiers});
            break;
        }
    }
    if(!state.input_active(window))return;
    runtime->block_input_next_frame();
    const auto* table=imgui_function_table_instance();
    if(table->SetNextFrameWantCaptureMouse)ImGui::SetNextFrameWantCaptureMouse(true);
    if(table->SetNextFrameWantCaptureKeyboard)ImGui::SetNextFrameWantCaptureKeyboard(true);
}
}
