#pragma once
#include "FirstPersonSettings.hpp"
#include "ShoulderViewPolicy.hpp"
#include <ostream>

namespace wuwa_shoulder_zoom {
struct Scope {
    uintptr_t pawn{},controller{};uint64_t generation{},tick{};void* owner{};
    bool (*permitted)(void*,uint64_t,uint64_t){};
    bool (*input_blocked)(void*){};
};
class Controller {
    std::mutex mutex_;Scope scope_{};DWORD thread_{};
    float distance_{};int setting_{-1};bool dirty_{};
    float lateral_f_{},height_f_{},fov_f_{75.0f},base_fov_{75.0f};
    int last_lat_signed_{-999},last_height_{-999},last_fov_{-1};
    uint64_t center_snap_until_{},adjust_changes_{};
    uint64_t last_change_{},samples_{},changes_{},saves_{},rejected_{};
public:
    static float default_distance(){return 200.0f;}
    void set_base_fov(float fov){
        if(std::isfinite(fov)&&fov>=50.0f&&fov<=120.0f){std::scoped_lock lock(mutex_);base_fov_=fov;}
    }
    float distance(){
        std::scoped_lock lock(mutex_);const auto v=wuwa_settings::store.get();
        if(setting_!=v.shoulder_distance_cm){
            setting_=v.shoulder_distance_cm;
            distance_=setting_?static_cast<float>(setting_):default_distance();dirty_=false;
        }
        return distance_;
    }
    void publish(const Scope& scope){std::scoped_lock lock(mutex_);
        if(!scope.pawn&&dirty_){if(wuwa_settings::store.save())++saves_;dirty_=false;}
        if(scope.pawn!=scope_.pawn||scope.controller!=scope_.controller||scope.generation!=scope_.generation||scope.owner!=scope_.owner)thread_=0;
        scope_=scope;
    }
    int sample(uintptr_t pawn,uintptr_t controller,float delta,float dt,uint64_t now){
        std::scoped_lock lock(mutex_);const auto& s=scope_;
        if(!s.pawn||s.pawn!=pawn||s.controller!=controller||now<s.tick||now-s.tick>100||!s.permitted||!s.permitted(s.owner,now,s.generation)||
           !std::isfinite(delta)||std::abs(delta)>500||!std::isfinite(dt)||dt<=0||dt>0.25f||(thread_&&thread_!=GetCurrentThreadId())){++rejected_;return 0;}
        if(s.input_blocked&&s.input_blocked(s.owner))return 0;
        thread_=GetCurrentThreadId();++samples_;
        auto v=wuwa_settings::store.get();
        if(setting_!=v.shoulder_distance_cm){setting_=v.shoulder_distance_cm;distance_=setting_?static_cast<float>(setting_):default_distance();dirty_=false;}
        if(delta!=0){
            distance_=std::clamp(distance_+std::clamp(delta,-60.0f,60.0f),70.0f,450.0f);
            setting_=v.shoulder_distance_cm=static_cast<int>(std::lround(distance_));wuwa_settings::store.set(v);
            dirty_=true;last_change_=now;++changes_;
        }else if(dirty_&&now>=last_change_&&now-last_change_>=300){if(wuwa_settings::store.save())++saves_;dirty_=false;}
        return 1;
    }
    int can_quick_adjust(uintptr_t pawn,uintptr_t controller,uint64_t now){
        std::scoped_lock lock(mutex_);const auto& s=scope_;
        if(!s.pawn||s.pawn!=pawn||s.controller!=controller||now<s.tick||now-s.tick>100||!s.permitted||!s.permitted(s.owner,now,s.generation)||
           (s.input_blocked&&s.input_blocked(s.owner)))return 0;
        return wuwa_settings::store.get().shoulder_quick_adjust?1:0;
    }
    int adjust(uintptr_t pawn,uintptr_t controller,float encoded,float dt,uint64_t now){
        std::scoped_lock lock(mutex_);const auto& s=scope_;
        if(!s.pawn||s.pawn!=pawn||s.controller!=controller||now<s.tick||now-s.tick>100||!s.permitted||!s.permitted(s.owner,now,s.generation)||
           !std::isfinite(encoded)||!std::isfinite(dt)||dt<=0||dt>0.25f||(thread_&&thread_!=GetCurrentThreadId()))return 0;
        if(s.input_blocked&&s.input_blocked(s.owner))return 0;
        auto v=wuwa_settings::store.get();
        if(!v.shoulder_quick_adjust)return 0;
        thread_=GetCurrentThreadId();
        int ri=0,ui=0;
        const int code=static_cast<int>(std::lround(encoded));
        if(code==9){
            if((GetAsyncKeyState(VK_MENU)&0x8000)!=0){
                if((GetAsyncKeyState('D')&0x8000)!=0)ri+=1;
                if((GetAsyncKeyState('A')&0x8000)!=0)ri-=1;
                if((GetAsyncKeyState('W')&0x8000)!=0)ui+=1;
                if((GetAsyncKeyState('S')&0x8000)!=0)ui-=1;
            }
        }else if(code>=0&&code<=8){
            ri=code/3-1;ui=code%3-1;
        }
        const int cur_lat=v.shoulder_center?0:(v.shoulder_right?v.shoulder_lateral_cm:-v.shoulder_lateral_cm);
        if(last_lat_signed_!=cur_lat){last_lat_signed_=cur_lat;lateral_f_=static_cast<float>(cur_lat);}
        if(last_height_!=v.shoulder_height_tenths_cm){last_height_=v.shoulder_height_tenths_cm;height_f_=static_cast<float>(v.shoulder_height_tenths_cm);}
        bool changed=false;
        if(ri!=0){
            if(now>=center_snap_until_){
                // Pressing Right (D / D-Pad Right) moves the character toward the right side of the screen
                // (camera shifts left: signed_lateral decreases from +right toward -left).
                float next=std::clamp(lateral_f_-static_cast<float>(ri)*52.0f*dt,-60.0f,60.0f);
                if((lateral_f_>0.01f&&next<=0.0f)||(lateral_f_<-0.01f&&next>=0.0f)){
                    next=0.0f;center_snap_until_=now+60;
                }
                lateral_f_=next;
                const int rounded=static_cast<int>(std::lround(lateral_f_));
                if(rounded!=cur_lat){
                    if(rounded==0){v.shoulder_center=true;v.shoulder_lateral_cm=0;}
                    else{v.shoulder_center=false;v.shoulder_right=(rounded>0);v.shoulder_lateral_cm=std::clamp(std::abs(rounded),1,60);}
                    last_lat_signed_=rounded;changed=true;
                }
            }
        }else{center_snap_until_=0;}
        if(ui!=0){
            height_f_=std::clamp(height_f_+static_cast<float>(ui)*360.0f*dt,-250.0f,250.0f);
            const int rounded=static_cast<int>(std::lround(height_f_));
            if(rounded!=v.shoulder_height_tenths_cm){
                v.shoulder_height_tenths_cm=rounded;last_height_=rounded;changed=true;
            }
        }
        if(changed){
            wuwa_settings::store.set(v);dirty_=true;last_change_=now;++adjust_changes_;
        }else if(dirty_&&now>=last_change_&&now-last_change_>=300){
            if(wuwa_settings::store.save())++saves_;dirty_=false;
        }
        return 1;
    }
    bool adjust_fov_wheel(int wheel_delta,uint64_t now){
        if(wheel_delta==0)return false;
        std::scoped_lock lock(mutex_);const auto& s=scope_;
        if(!s.pawn||now<s.tick||now-s.tick>250||!s.permitted||!s.permitted(s.owner,now,s.generation)||
           (s.input_blocked&&s.input_blocked(s.owner)))return false;
        auto v=wuwa_settings::store.get();
        if(!v.shoulder_quick_adjust)return false;
        const float start_fov=v.shoulder_fov?static_cast<float>(v.shoulder_fov):base_fov_;
        const float step=static_cast<float>(wheel_delta)/120.0f*2.0f;
        const int next_fov=std::clamp(static_cast<int>(std::lround(start_fov+step)),50,120);
        if(next_fov!=v.shoulder_fov){
            v.shoulder_fov=next_fov;fov_f_=static_cast<float>(next_fov);last_fov_=next_fov;
            wuwa_settings::store.set(v);dirty_=true;last_change_=now;++adjust_changes_;
        }else{
            fov_f_=static_cast<float>(next_fov);last_fov_=v.shoulder_fov;
        }
        return true;
    }
    int limit(uintptr_t pawn,uintptr_t controller,float pitch,float yaw,float roll,float dt,float* p,float* y,float* r,uint64_t now){
        std::scoped_lock lock(mutex_);const auto& s=scope_;
        if(!s.pawn||s.pawn!=pawn||s.controller!=controller||now<s.tick||now-s.tick>100||!s.permitted||!s.permitted(s.owner,now,s.generation)||
           !p||!y||!r||!std::isfinite(pitch)||!std::isfinite(yaw)||!std::isfinite(roll)||!std::isfinite(dt)||dt<=0||dt>0.25f||
           (thread_&&thread_!=GetCurrentThreadId()))return 0;
        thread_=GetCurrentThreadId();
        if(s.input_blocked&&s.input_blocked(s.owner))return 3;
        *p=wuwa_shoulder_view::pitch(pitch);*y=yaw;*r=roll;
        return 2;
    }
    void report(std::ostream& out){std::scoped_lock lock(mutex_);out<<"{\"samples\":"<<samples_<<",\"changes\":"<<changes_<<",\"adjust_changes\":"<<adjust_changes_<<",\"saves\":"<<saves_<<",\"rejected\":"<<rejected_<<",\"distance_cm\":"<<distance_<<",\"source\":\"GAME_ZOOM_AXIS_AND_DEVICE_SPEED\"}";}
};
inline Controller control;
}
