#pragma once
#include <Windows.h>
#include <mmsystem.h>
#include <Xinput.h>
#include <algorithm>
#include <array>
#include <cmath>

namespace wuwa_free_look_pad {
inline float axis(float value,int deadzone_percent=24){
    const float deadzone=std::clamp(deadzone_percent,0,40)*.01f;
    return std::copysign(std::clamp((std::abs(value)-deadzone)/(1-deadzone),0.0f,1.0f),value);
}
struct Device {int source{};UINT slot{};std::array<float,2> axes{};};
#ifdef WUWA_SIDE_FIXTURE
inline std::array<float,2> (*fixture_read)(){};
inline size_t (*fixture_scan)(Device*,size_t){};
#endif
class Source {
    using XState=DWORD (WINAPI*)(DWORD,XINPUT_STATE*);
    using JoyCaps=MMRESULT (WINAPI*)(UINT_PTR,LPJOYCAPSW,UINT);
    using JoyPos=MMRESULT (WINAPI*)(UINT,LPJOYINFOEX);
    using JoyCount=UINT (WINAPI*)();
    HMODULE xinput_{},winmm_{};
    XState xstate_{};
    JoyCaps caps_{};
    JoyPos pos_{};
    JoyCount count_{};
    struct Sony {UINT slot{};JOYCAPSW ranges{};};
    std::array<Sony,16> sony_{};
    size_t sony_count_{};
    int last_source_{};
    UINT last_slot_{UINT_MAX};
    uint64_t scan_tick_{};
    bool loaded_{};

    static float normalize(DWORD value,UINT lo,UINT hi){
        if(hi<=lo)return 0;
        return std::clamp((static_cast<float>(value)-lo)*2/(hi-lo)-1,-1.0f,1.0f);
    }
public:
    std::array<float,2> choose(const Device* devices,size_t count,int source,int deadzone_percent){
        std::array<float,2> best{};float score=-1;int best_source{};UINT best_slot=UINT_MAX;
        for(size_t i=0;i<count;++i){
            const auto& device=devices[i];if(source&&source!=device.source)continue;
            const std::array<float,2> axes{axis(device.axes[0],deadzone_percent),axis(device.axes[1],deadzone_percent)};
            const float magnitude=axes[0]*axes[0]+axes[1]*axes[1];
            const bool previous=device.source==last_source_&&device.slot==last_slot_;
            if(magnitude>score||(magnitude==score&&previous)){
                score=magnitude;best=axes;best_source=device.source;best_slot=device.slot;
            }
        }
        last_source_=best_source;last_slot_=best_slot;return best;
    }
    int selected_source()const{return last_source_;}
    UINT selected_slot()const{return last_slot_;}
    std::array<float,2> read(uint64_t now,int source=0,int deadzone_percent=24){
#ifdef WUWA_SIDE_FIXTURE
        if(fixture_read)return fixture_read();
        if(fixture_scan){std::array<Device,20> devices{};const auto count=fixture_scan(devices.data(),devices.size());
            return choose(devices.data(),(std::min)(count,devices.size()),source,deadzone_percent);}
#endif
        if(!loaded_){
            loaded_=true;
            xinput_=LoadLibraryExW(L"xinput1_4.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
            winmm_=LoadLibraryExW(L"winmm.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
            if(xinput_)xstate_=reinterpret_cast<XState>(GetProcAddress(xinput_,"XInputGetState"));
            if(winmm_){
                caps_=reinterpret_cast<JoyCaps>(GetProcAddress(winmm_,"joyGetDevCapsW"));
                pos_=reinterpret_cast<JoyPos>(GetProcAddress(winmm_,"joyGetPosEx"));
                count_=reinterpret_cast<JoyCount>(GetProcAddress(winmm_,"joyGetNumDevs"));
            }
        }
        std::array<Device,20> devices{};size_t found{};
        if(xstate_&&source!=2)for(DWORD i=0;i<XUSER_MAX_COUNT;++i){
            XINPUT_STATE state{};
            if(xstate_(i,&state)==ERROR_SUCCESS)
                devices[found++]={1,i,{state.Gamepad.sThumbRX/32768.0f,state.Gamepad.sThumbRY/32768.0f}};
        }
        if(caps_&&pos_&&count_&&source!=1){
            if(!scan_tick_||now<scan_tick_||now-scan_tick_>=1000){
                scan_tick_=now;sony_count_=0;
                for(UINT i=0,n=count_();i<n&&sony_count_<sony_.size();++i){
                    JOYCAPSW caps{};
                    if(caps_(i,&caps,sizeof(caps))!=JOYERR_NOERROR||caps.wMid!=0x054c||
                       (caps.wPid!=0x0ce6&&caps.wPid!=0x0df2))continue;
                    sony_[sony_count_++]={i,caps};
                }
            }
            for(size_t i=0;i<sony_count_;++i){
                const auto& device=sony_[i];const auto& ranges=device.ranges;
                JOYINFOEX state{};state.dwSize=sizeof(state);state.dwFlags=JOY_RETURNZ|JOY_RETURNR;
                if(pos_(device.slot,&state)==JOYERR_NOERROR)
                    devices[found++]={2,device.slot,{normalize(state.dwZpos,ranges.wZmin,ranges.wZmax),
                            -normalize(state.dwRpos,ranges.wRmin,ranges.wRmax)}};
            }
        }
        // Select one active stick; a connected idle device never hides another device's input.
        return choose(devices.data(),found,source,deadzone_percent);
    }
};
}
