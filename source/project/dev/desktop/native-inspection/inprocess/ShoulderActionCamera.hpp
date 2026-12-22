#pragma once
#include "ShoulderZoom.hpp"
#include "HeadRotation.hpp"
#include "FreeLookGamepad.hpp"
#include "MotorcycleCameraDirector.hpp"
#include <ostream>

namespace wuwa_shoulder_action {
using Vec=std::array<float,3>;
inline constexpr int frame_rider=1024;
inline constexpr int configured_look=2048;
inline constexpr int cinema_stand=4096,cinema_skill=8192,cinema_performance=16384,cinema_zoom=32768;
struct Input {
    int32_t device{},position{},move{},flags{};
    float dt{},pitch{},yaw{},roll{},forward{},right{},look_x{},look_y{};
    float vx{},vy{},vz{},ux{},uy{},uz{1},x{},y{},z{},tx{},ty{},tz{};
    uint64_t subject{},target{};
    float sx{},sy{},sz{},sex{},sey{},sez{},tcx{},tcy{},tcz{},tex{},tey{},tez{};
    int32_t vehicle_type{},motor_sub_state{-1},dynamic_flags{},soar_up_down{1};
    float vehicle_speed{},vehicle_yaw{},vehicle_turn_rate{},soar_turn_angle{};
};
static_assert(sizeof(Input)==192&&offsetof(Input,subject)==96&&offsetof(Input,vehicle_type)==160);
inline bool motorcycle(const Input& in){return (in.position==5||(in.flags&8))&&in.vehicle_type==6;}
inline bool force_native_camera(const Input& in){
    return (in.flags&32)&&!(motorcycle(in)&&in.motor_sub_state!=5&&(in.dynamic_flags&wuwa_traversal_camera::camera_follow_only));
}
struct View {
    float distance{},lateral{40},height{},fov{},roll{},orbit_yaw{},takeoff_shot_weight{},weight{1},roll_limit{};
    float rig_distance{},rig_height{},rig_lateral{},open_travel{};
    Vec offset{},pivot{},sight_target{};
    uint64_t ignore_actor{},target_actor{};
    bool active{},native_owned{},vehicle{},vehicle_rig{},glide{},on_foot{};
};
struct LookDelta {float yaw{},pitch{};bool gamepad{},fresh{};};
struct Spring {
    float value{},velocity{};
    void reset(float x=0){value=x;velocity=0;}
    float step(float target,float dt,float time){
        const float omega=2/std::max(time,.01f),decay=std::exp(-omega*dt),error=value-target,j=(velocity+omega*error)*dt;
        value=target+(error+j)*decay;velocity=(velocity-omega*j)*decay;return value;
    }
};
inline float wrap(float x){return std::remainder(x,360.0f);}
inline float length(const Vec& v){return std::sqrt(v[0]*v[0]+v[1]*v[1]+v[2]*v[2]);}
inline float smooth(float x){x=std::clamp(x,0.0f,1.0f);return x*x*(3-2*x);}
inline float observation_release(uint64_t now,uint64_t look,int device){
    if(now<look)return 0;
    const float elapsed=static_cast<float>(now-look),grace=device?900.0f:1300.0f;
    return smooth((elapsed-grace)/650.0f);
}
inline Vec cap(Vec v,float limit){const float n=length(v);if(n>limit)for(auto& x:v)x*=limit/n;return v;}
inline float dot(const Vec& a,const Vec& b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
struct CinemaInput {bool valid{},hard{},idle{},activity{},look{};};
inline CinemaInput cinema_input(const Input& in){
    const bool hard=in.position!=0||!(in.flags&16)||(in.flags&(2|8|32|512));
    const bool idle=(in.move==1&&(in.flags&(cinema_stand|cinema_performance))!=0)||
        ((in.flags&cinema_performance)!=0&&in.position==0);
    const bool activity=(in.flags&(1|4|cinema_skill|cinema_zoom))||std::abs(in.forward)>.01f||
        std::abs(in.right)>.01f||
        length({in.vx,in.vy,in.vz})>15.0f;
    return {true,hard,idle,activity,std::abs(in.look_x)>.15f||std::abs(in.look_y)>.15f};
}
inline float outside(float value,float margin){return value-std::clamp(value,-margin,margin);}
inline wuwa_head_rotation::Quat gravity_rotation(const Vec& up){
    wuwa_head_rotation::Quat q{-up[1],up[0],0,1+up[2]};float n{};for(auto x:q)n+=x*x;
    if(n<1e-8f)return {1,0,0,0};for(auto& x:q)x/=std::sqrt(n);return q;
}
}
#include "ShoulderDirector.hpp"
namespace wuwa_shoulder_action {
class Controller {
    mutable std::mutex mutex_;wuwa_shoulder_zoom::Scope scope_{};DWORD thread_{};
    Input input_{};uint64_t input_tick_{},view_tick_{},look_tick_{},sprint_since_{},combat_tick_{};
    bool held_{},view_ready_{},sprinting_{},combat_seen_{},vehicle_{};float held_pitch_{},held_yaw_{};
    uint64_t free_look_tick_{},free_look_generation_{};
    float free_pitch_{},free_yaw_{};
    bool free_look_ready_{};
    wuwa_free_look_pad::Source free_pad_;
    bool mecha_view_{};
    bool independent_{};uint64_t input_serial_{},consumed_serial_{};
    LookDelta configured_delta_{};uint64_t configured_generation_{};
    struct FreeLookFrame {uint64_t tick{},sample{};int mode{},device{},position{},flags{};bool active{},fallback{};float x{},y{},pitch{},yaw{},stock_pitch{},stock_yaw{};
        int native_move{},move{};float animation_yaw{};};
    std::array<FreeLookFrame,192> free_frames_{};
    uint64_t free_frame_count_{},free_frame_tick_{};
    Vec up_{0,0,1},previous_root_{},previous_offset_{};std::array<Spring,3> root_,lead_,settle_;Spring distance_,side_,height_,fov_,landing_dip_;bool settling_{};
    bool was_airborne_{},prev_yaw_valid_{},prev_veh_yaw_valid_{},neutral_traversal_{};
    float prev_air_vz_{},prev_yaw_{},prev_vz_{},prev_veh_yaw_{},veh_yaw_rate_f_{},last_pivot_speed_{};
    wuwa_soaring_camera::Director soaring_;
    wuwa_motor_camera::Director motor_;
    wuwa_motor_camera::Follow motor_follow_;
    wuwa_traversal_camera::PreciseClock view_clock_;
    std::array<int,5> director_settings_{};
    uint64_t view_input_serial_{};
    std::array<Spring,3> focus_,subject_offset_;Spring speed_,fight_weight_,return_weight_,sprint_weight_,travel_lag_;
    Spring dodge_,swing_;
    float scope_mix_{};uint64_t scope_tick_{};bool scope_ready_{};
    Mode mode_{Mode::scenic};uint64_t mode_changes_{},subject_{},target_{};bool suspended_{},framing_limited_{};
    uint64_t visibility_actor_{},visibility_clear_since_{};bool target_occluded_{};
    uint64_t samples_{},look_frames_{},recenter_frames_{},view_frames_{};View last_{};const char* reason_{"WAITING_FOR_SHOULDER"};
    std::array<uint64_t,8> gates_{};std::array<uint64_t,6> profiles_{};
    float last_native_delta_{},last_velocity_delta_{},max_offset_{},max_extra_{},last_margin_x_{},last_margin_y_{};
    struct Event {uint64_t tick{},pawn{},generation{};int device{},move{},flags{},gate{};float forward{},right{},speed{},requested{},accepted{},native_delta{},velocity_delta{};};
    std::array<Event,48> events_{};size_t event_count_{},event_next_{};uint64_t event_tick_{};int previous_gate_{-1};
    void decision(int gate,uint64_t now){
        ++gates_[static_cast<size_t>(gate)];
        if(now>=event_tick_&&now-event_tick_>=200&&(gate!=previous_gate_||now-event_tick_>=1000)){
            events_[event_next_]={now,scope_.pawn,scope_.generation,input_.device,input_.move,input_.flags,gate,input_.forward,input_.right,
                std::hypot(input_.vx,input_.vy),input_.yaw,held_yaw_,last_native_delta_,last_velocity_delta_};
            event_next_=(event_next_+1)%events_.size();event_count_=std::min(event_count_+1,events_.size());event_tick_=now;previous_gate_=gate;
        }
    }
    void reset(){held_=view_ready_=sprinting_=combat_seen_=settling_=vehicle_=neutral_traversal_=false;suspended_=scope_ready_=false;scope_mix_=0;scope_tick_=0;sprint_weight_.reset();landing_dip_.reset();was_airborne_=prev_yaw_valid_=prev_veh_yaw_valid_=false;prev_air_vz_=prev_yaw_=prev_vz_=prev_veh_yaw_=veh_yaw_rate_f_=last_pivot_speed_=0;subject_=target_=visibility_actor_=visibility_clear_since_=0;target_occluded_=false;previous_offset_={};input_tick_=view_tick_=look_tick_=sprint_since_=combat_tick_=0;soaring_.reset();motor_.reset();motor_follow_.reset();view_clock_.reset();}
public:
    void publish(const wuwa_shoulder_zoom::Scope& s,bool independent=false){std::scoped_lock lock(mutex_);
        if(s.pawn!=scope_.pawn||s.controller!=scope_.controller||s.owner!=scope_.owner){reset();thread_=0;free_look_ready_=false;}
        else if(s.generation!=scope_.generation)reset();
        if(s.generation!=scope_.generation||s.pawn!=scope_.pawn||s.controller!=scope_.controller||
           independent_!=(s.pawn&&independent)){configured_delta_={};consumed_serial_=input_serial_;}
        scope_=s;independent_=s.pawn&&independent;
    }
    int sample(uintptr_t pawn,uintptr_t controller,const Input& in,float* pitch,float* yaw,uint64_t now){
        std::scoped_lock lock(mutex_);const auto& s=scope_;const auto settings=wuwa_settings::store.get();
        if((!settings.shoulder_action_camera&&!settings.free_look&&!settings.shoulder_idle_cinema)||!s.pawn||pawn!=s.pawn||controller!=s.controller||now<s.tick||now-s.tick>100||
           !s.permitted||!s.permitted(s.owner,now,s.generation)||!pitch||!yaw||!std::isfinite(in.dt)||in.dt<=0||in.dt>.25f||
           (thread_&&thread_!=GetCurrentThreadId()))return 0;
        if(in.flags==0x40000000)return 1;
        if(in.flags==0x20000000)return independent_?1:0;
        for(float x:{in.pitch,in.yaw,in.roll,in.forward,in.right,in.look_x,in.look_y,in.vx,in.vy,in.vz,in.ux,in.uy,in.uz,in.x,in.y,in.z,in.tx,in.ty,in.tz,in.sx,in.sy,in.sz,in.sex,in.sey,in.sez,in.tcx,in.tcy,in.tcz,in.tex,in.tey,in.tez,in.vehicle_speed,in.vehicle_yaw,in.vehicle_turn_rate,in.soar_turn_angle})if(!std::isfinite(x))return 0;
        if(in.device<0||in.device>1||in.position<0||in.position>8)return 0;
        thread_=GetCurrentThreadId();++samples_;
        const bool device_change=input_tick_&&input_.device!=in.device;
        const float alignment=input_.ux*in.ux+input_.uy*in.uy+input_.uz*in.uz;
        if(device_change||!input_tick_||now<input_tick_||now-input_tick_>250||alignment<.98f)held_=false;
        input_=in;input_tick_=now;++input_serial_;*pitch=in.pitch;*yaw=in.yaw;
        if(in.flags&configured_look){
            configured_delta_={in.vx,in.vy,in.device!=0,true};configured_generation_=s.generation;
            input_.vx=input_.vy=0;
        }else configured_delta_={};
        if(in.position!=6)free_look_ready_=false;
        if(s.input_blocked&&s.input_blocked(s.owner)){
            motor_follow_.reset();
            input_.forward=input_.right=input_.look_x=input_.look_y=0;input_.vx=input_.vy=0;configured_delta_={};
            return 0;
        }
        const auto cinema=cinema_input(input_);
        if(wuwa_settings::idle_cinema_dof_active&&pawn==wuwa_settings::idle_cinema_pawn&&
           wuwa_settings::idle_cinema_frame_activity==wuwa_settings::idle_cinema_activity&&
           !cinema.hard&&!cinema.activity){held_=false;return 0;}
        if(!settings.shoulder_action_camera||(in.flags&512))return 1;
        const bool on_motor=wuwa_motor_camera::matches(in.position,(in.flags&8)!=0,in.vehicle_type,in.motor_sub_state)&&
            !wuwa_traversal_camera::ignored_air_mode(in.move);
        if(on_motor){
            held_=false;
            const bool manual=in.look_x!=0||in.look_y!=0;
            if(manual){look_tick_=now;++look_frames_;}
            const float speed=(in.dynamic_flags&wuwa_traversal_camera::vehicle_vel_valid)?in.vehicle_speed:std::hypot(in.vx,in.vy);
            const bool drift=(in.dynamic_flags&wuwa_traversal_camera::motor_drifting)||in.motor_sub_state==4;
            *yaw=motor_follow_.update(now,in.dt,in.device!=0,manual,in.yaw,in.vehicle_yaw,speed,
                (in.dynamic_flags&wuwa_traversal_camera::vehicle_yaw_valid)!=0,drift,
                settings.motorcycle_camera&&settings.motorcycle_intensity>0&&
                !force_native_camera(in)&&(in.flags&16)&&!(in.flags&3));
            return 1;
        }
        motor_follow_.reset();
        if(wuwa_traversal_camera::ignored_air_mode(in.move)||(in.position==2&&in.move==28)){
            held_=false;return 1;
        }
        // Mecha can report airborne position 2 while the game is still
        // applying pitch after the stick returns to neutral. Keep the same
        // game-owned rotation as position 8 throughout the form.
        const bool own=settings.editing_mecha||(in.flags&47)!=0||!(in.flags&16)||in.position==1||in.position==3||in.position>=4;
        if(own){held_=false;held_yaw_=in.yaw;last_native_delta_=last_velocity_delta_=0;reason_="GAME_ACTION_OR_TARGET_OWNS_LOOK";decision(0,now);return 1;}
        if(!held_){held_pitch_=in.pitch;held_yaw_=in.yaw;look_tick_=now;held_=true;}
        const bool horizontal=in.look_x!=0,vertical=in.look_y!=0;
        if(horizontal||vertical){look_tick_=now;++look_frames_;}
        if(horizontal)held_yaw_=in.yaw;
        if(vertical)held_pitch_=in.pitch;
        const float speed=std::hypot(in.vx,in.vy);
        const bool recent=now>=look_tick_&&now-look_tick_<(in.device?900U:1300U);
        last_native_delta_=wrap(in.yaw-held_yaw_);
        last_velocity_delta_=speed>1?wrap(std::atan2(in.vy,in.vx)*57.295779513f-held_yaw_):0;
        int gate{};
        if(horizontal||vertical){gate=1;reason_="PLAYER_LOOK_IMMEDIATE";}
        else if(recent){gate=2;reason_="PLAYER_OBSERVATION_GRACE";}
        else if(in.position!=0||(in.move!=4&&in.move!=6)||speed<=180){gate=3;reason_="SCENIC_OR_OTHER_MOVEMENT";}
        else if(!(in.flags&16)){gate=4;reason_="GRAVITY_OWNS_ROTATION";}
        else if(in.forward<=.35f||std::abs(in.right)>=.45f){gate=5;reason_="STRAFE_OR_BACKPEDAL_OBSERVATION";}
        else if(std::abs(last_native_delta_)<.05f){gate=6;reason_="GAME_CAMERA_ALREADY_ALIGNED";}
        else {
            // Movement is camera-relative. Resume the game's yaw request, not a moving velocity-derived target.
            const float speed_limit=in.device?65.0f:35.0f,response=in.device?.55f:.85f;
            const float release=observation_release(now,look_tick_,in.device);
            const float amount=last_native_delta_*(-std::expm1(-in.dt/response))*release;
            held_yaw_=wrap(held_yaw_+std::clamp(amount,-speed_limit*in.dt*release,speed_limit*in.dt*release));++recenter_frames_;
            gate=7;reason_="GAME_CAMERA_RECENTER_RESUMED";
        }
        decision(gate,now);
        *pitch=held_pitch_;*yaw=held_yaw_;return 1;
    }
    Input mecha_input(uintptr_t pawn,uintptr_t controller,uint64_t now)const{
        std::scoped_lock lock(mutex_);
        if(pawn!=scope_.pawn||controller!=scope_.controller||!input_tick_||now<input_tick_||now-input_tick_>100)return {};
        return input_;
    }
    CinemaInput cinema(uintptr_t pawn,uintptr_t controller,uint64_t now)const{
        std::scoped_lock lock(mutex_);
        if(pawn!=scope_.pawn||controller!=scope_.controller||!input_tick_||now<input_tick_||now-input_tick_>100)return {};
        return cinema_input(input_);
    }
    bool free_look(uintptr_t pawn,uint64_t generation,uint64_t now,float* rotation,int mouse_x=0,int mouse_y=0,bool input_blocked=false){
        std::scoped_lock lock(mutex_);
        if(!wuwa_settings::store.get().free_look||pawn!=scope_.pawn||generation!=scope_.generation){
            free_look_ready_=false;return false;
        }
        if(input_blocked){
            if(!free_look_ready_||free_look_generation_!=generation)return false;
            free_look_tick_=input_tick_;
            rotation[0]=free_pitch_;rotation[1]=free_yaw_;return true;
        }
        if(!input_tick_||now<input_tick_||now-input_tick_>100||input_.position!=6||!(input_.flags&16)||(input_.flags&41)){
            free_look_ready_=false;return false;
        }
        if(!free_look_ready_||free_look_generation_!=generation){
            free_pitch_=rotation[0];free_yaw_=rotation[1];free_look_tick_=0;
            free_look_generation_=generation;free_look_ready_=true;
        }
        if(input_tick_!=free_look_tick_){
            const float scale=input_.device?120.0f*std::min(input_.dt,.05f):1.0f;
            if(input_.device&&input_.look_x==0&&input_.look_y==0){
                const auto stick=free_pad_.read(now);
                free_yaw_=wrap(free_yaw_+stick[0]*scale);
                free_pitch_=std::clamp(free_pitch_+stick[1]*scale,-75.0f,75.0f);
            }else{
                free_yaw_=wrap(free_yaw_+input_.look_x*scale);
                free_pitch_=std::clamp(free_pitch_-input_.look_y*scale,-75.0f,75.0f);
            }
            free_look_tick_=input_tick_;
        }
        if(input_.look_x==0&&input_.look_y==0){
            constexpr float degrees_per_count=.12f;
            free_yaw_=wrap(free_yaw_+std::clamp(mouse_x,-250,250)*degrees_per_count);
            free_pitch_=std::clamp(free_pitch_-std::clamp(mouse_y,-250,250)*degrees_per_count,-75.0f,75.0f);
        }
        rotation[0]=free_pitch_;rotation[1]=free_yaw_;return true;
    }
    void accept_free_look_limit(uintptr_t pawn,uint64_t generation,const std::array<float,3>& rotation){
        std::scoped_lock lock(mutex_);
        if(!free_look_ready_||pawn!=scope_.pawn||generation!=free_look_generation_)return;
        free_pitch_=rotation[0];free_yaw_=rotation[1];
    }
    LookDelta take_independent_look(uintptr_t pawn,uint64_t generation,uint64_t now){
        std::scoped_lock lock(mutex_);
        if(!independent_||pawn!=scope_.pawn||generation!=scope_.generation||generation!=configured_generation_||!configured_delta_.fresh||
           !input_tick_||now<input_tick_||now-input_tick_>100||input_serial_==consumed_serial_)return {};
        consumed_serial_=input_serial_;
        return configured_delta_;
    }
    bool native_camera(uintptr_t pawn,uint64_t generation,uint64_t now)const{
        std::scoped_lock lock(mutex_);return wuwa_settings::store.get().shoulder_action_camera&&pawn==scope_.pawn&&generation==scope_.generation&&input_tick_&&now>=input_tick_&&now-input_tick_<=100&&force_native_camera(input_);
    }
    void visibility(uintptr_t pawn,uint64_t generation,uint64_t target,bool clear,uint64_t now){
        std::scoped_lock lock(mutex_);if(pawn!=scope_.pawn||generation!=scope_.generation||!target)return;
        if(target!=visibility_actor_){visibility_actor_=target;visibility_clear_since_=0;target_occluded_=false;}
        if(!clear){target_occluded_=true;visibility_clear_since_=0;}
        else if(target_occluded_){if(!visibility_clear_since_)visibility_clear_since_=now;if(now>=visibility_clear_since_&&now-visibility_clear_since_>=200)target_occluded_=false;}
    }
    View view(uintptr_t pawn,uint64_t generation,uint64_t now,const Vec& root_arg,const Vec& up,float distance,float height,bool combat,
              const Vec& angles={0,0,0},float fov=75,float aspect=16.0f/9,bool right_shoulder=true,bool centered=false,float lateral=40,
              bool use_actor_bounds=true){
        std::scoped_lock lock(mutex_);View out;out.distance=distance;out.height=height;
        const float requested_lateral=lateral;
        out.lateral=lateral=wuwa_shoulder_view::lateral(distance,fov,requested_lateral,centered);const auto settings=wuwa_settings::store.get();
        if(!settings.shoulder_action_camera||pawn!=scope_.pawn||generation!=scope_.generation||!input_tick_||now<input_tick_||now-input_tick_>100||force_native_camera(input_)){
            out.native_owned=input_tick_&&now>=input_tick_&&now-input_tick_<=100&&force_native_camera(input_);
            if(out.native_owned){mode_=Mode::script;suspended_=true;}
            soaring_.reset();motor_.reset();motor_follow_.reset();view_clock_.reset();view_ready_=false;return out;
        }
        const std::array<int,5> director_config{settings.soaring_camera,settings.soaring_intensity,use_actor_bounds,
            settings.motorcycle_camera,settings.motorcycle_intensity};
        if(view_ready_&&view_clock_.same_live_frame(now)&&view_input_serial_==input_serial_&&director_settings_==director_config)return last_;
        director_settings_=director_config;view_input_serial_=input_serial_;
        const bool rider_framing=(input_.flags&frame_rider)!=0;
        const bool vehicle=!rider_framing&&((input_.flags&8)||input_.position==5);
        const bool subject_bounds=(use_actor_bounds||vehicle)&&(input_.flags&64)&&input_.subject&&(!vehicle||input_.subject!=pawn)&&input_.sex>0&&input_.sey>0&&input_.sez>0;
        const bool dynamic_scope=!vehicle||subject_bounds||motorcycle(input_);
        if(!scope_ready_||now<scope_tick_||now-scope_tick_>250){scope_mix_=dynamic_scope?1.0f:0.0f;scope_ready_=true;}
        else {const float step=static_cast<float>(now-scope_tick_)/300.0f;scope_mix_=std::clamp(scope_mix_+(dynamic_scope?step:-step),0.0f,1.0f);}
        scope_tick_=now;
        if(!dynamic_scope){out.native_owned=true;soaring_.reset();motor_.reset();view_ready_=false;return out;}
        out.vehicle=vehicle;const float base_height=height;
        const bool target_bounds=(input_.flags&128)&&input_.target&&input_.tex>0&&input_.tey>0&&input_.tez>0;
        const bool use_target=!vehicle&&(input_.flags&1)&&!(target_bounds&&visibility_actor_==input_.target&&target_occluded_);
        if(!vehicle&&target_bounds&&(input_.flags&1)){out.target_actor=input_.target;out.sight_target={input_.tcx,input_.tcy,input_.tcz};}
        const auto q=gravity_rotation(up),inverse=wuwa_head_rotation::inverse(q);
        if(view_ready_&&dot(up,up_)<.999999f){
            const auto old=gravity_rotation(up_);Vec value{},velocity{};
            for(size_t i=0;i<3;++i){value[i]=subject_offset_[i].value;velocity[i]=subject_offset_[i].velocity;}
            value=wuwa_head_rotation::rotate(inverse,wuwa_head_rotation::rotate(old,value));velocity=wuwa_head_rotation::rotate(inverse,wuwa_head_rotation::rotate(old,velocity));
            for(size_t i=0;i<3;++i){subject_offset_[i].value=value[i];subject_offset_[i].velocity=velocity[i];}
        }
        const bool is_bike=motorcycle(input_);
        const bool is_soaring_now=wuwa_soaring_camera::matches(input_.position,input_.move,input_.vehicle_type,input_.motor_sub_state);
        const bool lock_live_pivot=settings.editing_mecha||is_bike||is_soaring_now;
        // Logical actor coordinates may have a different world origin from the rendering frame.
        const Vec subject_origin=vehicle?Vec{root_arg[0]+input_.x,root_arg[1]+input_.y,root_arg[2]+input_.z}:Vec{input_.sx,input_.sy,input_.sz};
        const Vec target_point{root_arg[0]+input_.tx,root_arg[1]+input_.ty,root_arg[2]+input_.tz};
        Vec delta=(subject_bounds&&!lock_live_pivot)?Vec{subject_origin[0]-root_arg[0],subject_origin[1]-root_arg[1],subject_origin[2]-root_arg[2]}:Vec{};
        delta=wuwa_head_rotation::rotate(inverse,delta);const float subject_dt=view_ready_&&now>=view_tick_&&now-view_tick_<=250?static_cast<float>(now-view_tick_)/1000.0f:0;
        // Ease out the previous human pivot when a form takes over its bounds.
        Vec pivot_delta{};
        for(size_t i=0;i<3;++i){
            if(!view_ready_||vehicle!=vehicle_||now<view_tick_||now-view_tick_>250||lock_live_pivot)
                subject_offset_[i].reset(vehicle?delta[i]:0.f);
            pivot_delta[i]=lock_live_pivot?0.f:subject_offset_[i].step(delta[i],subject_dt,.35f);
        }
        pivot_delta=wuwa_head_rotation::rotate(q,pivot_delta);Vec root=root_arg;for(size_t i=0;i<3;++i)root[i]+=pivot_delta[i];
        out.pivot=root;out.ignore_actor=vehicle&&subject_bounds&&input_.subject!=pawn?input_.subject:0;
        // Keep rider shoulder/upper-body height on motorcycles instead of dropping to wheel-hub origin (0).
        if(vehicle&&subject_bounds&&!is_bike)height=0;
        const float framing_height=vehicle?height:height-wuwa_shoulder_view::height_offset(settings.shoulder_preset);
        const Vec local=wuwa_head_rotation::rotate(inverse,root),velocity=wuwa_head_rotation::rotate(inverse,{input_.vx,input_.vy,input_.vz});
        const float speed=std::hypot(velocity[0],velocity[1]);
        const Vec jump{root[0]-previous_root_[0],root[1]-previous_root_[1],root[2]-previous_root_[2]};
        const float jump_limit=(vehicle||input_.position==2)?2500.0f:250.0f;
        // A form change can keep the same pawn and camera generation.
        const bool same_form=mecha_view_==settings.editing_mecha;
        mecha_view_=settings.editing_mecha;
        const bool continuous=same_form&&view_ready_&&now>=view_tick_&&now-view_tick_<=250&&length(jump)<jump_limit;
        const float dt=view_clock_.step(now,continuous);
        if(continuous){
            const auto old=gravity_rotation(up_);
            const auto rebase=[&](std::array<Spring,3>& springs){
                Vec values{},velocities{};for(size_t i=0;i<3;++i){values[i]=springs[i].value;velocities[i]=springs[i].velocity;}
                values=wuwa_head_rotation::rotate(inverse,wuwa_head_rotation::rotate(old,values));
                velocities=wuwa_head_rotation::rotate(inverse,wuwa_head_rotation::rotate(old,velocities));
                for(size_t i=0;i<3;++i){springs[i].value=values[i];springs[i].velocity=velocities[i];}
            };
            if(dot(up,up_)<.999999f){rebase(root_);rebase(lead_);rebase(settle_);rebase(focus_);previous_offset_=wuwa_head_rotation::rotate(inverse,wuwa_head_rotation::rotate(old,previous_offset_));}
        }else{
            for(size_t i=0;i<3;++i){root_[i].reset(local[i]);lead_[i].reset();focus_[i].reset();}
            distance_.reset();side_.reset(1);height_.reset();fov_.reset();landing_dip_.reset();was_airborne_=prev_yaw_valid_=false;prev_air_vz_=prev_yaw_=prev_vz_=0;
            speed_.reset(input_.move==8?0.f:speed);fight_weight_.reset(combat?.15f:0.f);
            return_weight_.reset(suspended_?0.0f:1.0f);sprint_weight_.reset();settling_=false;previous_offset_={};
            dodge_.reset();swing_.reset();
            soaring_.reset();motor_.reset();
        }
        if(continuous&&vehicle!=vehicle_){for(size_t i=0;i<3;++i){root_[i].reset(local[i]);lead_[i].reset();}settling_=false;previous_offset_={};}
        const bool ground=(input_.position==0||rider_framing)&&!vehicle;
        const bool scenic=rider_framing||(ground&&(input_.move==1||input_.move==2||input_.move==3||speed<120));
        if(combat){combat_seen_=true;combat_tick_=now;}
        const bool fight=combat||(combat_seen_&&now>=combat_tick_&&now-combat_tick_<350)||(input_.flags&1);
        const bool sprint=ground&&input_.move==6&&speed>180;
        if(sprint&&!sprinting_)sprint_since_=now;sprinting_=sprint;
        const bool sustained=sprint&&now>=sprint_since_&&now-sprint_since_>=200;
        const float sprint_weight=std::clamp(sprint_weight_.step(sustained?1.0f:0.0f,dt,.35f),0.0f,1.0f);
        // A dash is a short impulse, not a change in cruising speed.
        const bool dodging=input_.move==8&&!vehicle;
        const float filtered_speed=speed_.step(dodging?std::min(speed,speed_.value):speed,dt,.25f);
        const float running=scenic?0:smooth((filtered_speed-180)/500);
        const bool glide=input_.position==2&&(input_.move==28||wuwa_traversal_camera::ignored_air_mode(input_.move));
        const bool traversal=vehicle||glide||rider_framing;
        const bool special=input_.position==1||input_.position==3||input_.position>=4;
        const bool observing=now>=look_tick_&&now-look_tick_<(input_.device?900U:1300U);
        const Mode current=rider_framing?Mode::scenic:classify(input_,fight,observing,sustained);if(current!=mode_){mode_=current;++mode_changes_;}
        const float fight_weight=fight_weight_.step(fight?1.0f:0.0f,dt,.35f);
        const float release=observation_release(now,look_tick_,input_.device),movement_weight=release*running;
        const float yaw=angles[1]*.01745329252f,pitch=angles[0]*.01745329252f;
        const Vec forward{std::cos(yaw),std::sin(yaw),0},right{-forward[1],forward[0],0};
        const Vec view_forward{forward[0]*std::cos(pitch),forward[1]*std::cos(pitch),std::sin(pitch)};
        const Vec view_up{-forward[0]*std::sin(pitch),-forward[1]*std::sin(pitch),std::cos(pitch)};
        const float tan_x=std::tan(std::clamp(fov,50.0f,120.0f)*.00872664626f),tan_y=tan_x/std::clamp(aspect,1.0f,3.0f);
        const float travel_extra=running*std::min(68.f,distance*(ground?.31f:.25f))+(ground?35.f*sprint_weight:0);
        const bool exploring=ground&&!rider_framing&&!fight&&!dodging&&!(input_.flags&(cinema_zoom|cinema_skill|512));
        const float still=1-smooth((filtered_speed-10.f)/70.f);
        const float scenic_weight=exploring&&scenic?release*(1-smooth((filtered_speed-130.f)/150.f)):0.f;
        const float scenic_pull=-scenic_weight*std::min(std::max(0.f,distance-85.f),distance*(.15f+.10f*still));
        out.open_travel=exploring?movement_weight*(1-fight_weight):0.f;
        const float run_fov=running*(ground?2.5f:1.5f);
        const float travel_fov=run_fov+(6.f-run_fov)*(ground?sprint_weight:0.f);
        float extra=(scenic_pull+travel_extra)*(1-fight_weight)+std::min(90.0f,distance*.42f)*fight_weight;
        // Pitch-driven framing (2): lift pivot & tighten slightly on steep look-up; widen & recenter slightly on steep look-down.
        const float pitch_deg=angles[0];
        const float look_up_t=traversal?0.0f:smooth((pitch_deg-12.0f)/38.0f);
        const float look_down_t=traversal?0.0f:smooth((-pitch_deg-15.0f)/40.0f);
        const float pitch_dist_extra=-std::min(28.0f,distance*0.12f)*look_up_t+18.0f*look_down_t;
        const float pitch_height_extra=14.0f*look_up_t;
        const float pitch_side_scale=1.0f-.22f*look_down_t;
        const float yaw_rate=(continuous&&dt>0.001f&&prev_yaw_valid_)?std::clamp(wrap(angles[1]-prev_yaw_)/std::max(dt,0.012f),-180.0f,180.0f):0.0f;
        const float vertical_accel=dt>.001f?std::clamp((velocity[2]-prev_vz_)/std::max(dt,.012f),-1800.0f,1800.0f):0;
        prev_yaw_=angles[1];prev_yaw_valid_=true;
        prev_vz_=velocity[2];
        if(!continuous){
            prev_veh_yaw_valid_=false;prev_veh_yaw_=veh_yaw_rate_f_=last_pivot_speed_=0;
        }
        const float jump_len=length(jump);
        if(continuous&&dt>.003f){
            if(jump_len>.5f){
                const float raw_pivot_speed=std::min(jump_len/dt,6000.0f);
                last_pivot_speed_=wuwa_traversal_camera::ease(last_pivot_speed_,raw_pivot_speed,dt,.14f);
            }else{
                last_pivot_speed_*=std::exp(-dt/.14f);
            }
            if((input_.dynamic_flags&wuwa_traversal_camera::vehicle_yaw_valid)!=0){
                if(prev_veh_yaw_valid_&&dt>=.008f){
                    const float raw_vrate=std::clamp(wrap(input_.vehicle_yaw-prev_veh_yaw_)/dt,-160.0f,160.0f);
                    veh_yaw_rate_f_=wuwa_traversal_camera::ease(veh_yaw_rate_f_,raw_vrate,dt,.18f);
                }
                prev_veh_yaw_=input_.vehicle_yaw;prev_veh_yaw_valid_=true;
            }else{
                prev_veh_yaw_valid_=false;veh_yaw_rate_f_*=std::exp(-dt/.14f);
            }
        }
        const bool has_auth_speed=(input_.dynamic_flags&wuwa_traversal_camera::vehicle_vel_valid)!=0;
        const float traversal_speed=has_auth_speed?input_.vehicle_speed:std::max(std::hypot(speed,velocity[2]),last_pivot_speed_);
        const float slip_angle=(input_.dynamic_flags&wuwa_traversal_camera::vehicle_yaw_valid)?
            wrap(input_.vehicle_yaw-angles[1]):0.0f;
        const wuwa_traversal_camera::Frame frame{input_.position,input_.move,input_.vehicle_type,input_.motor_sub_state,
            input_.dynamic_flags,input_.soar_up_down,(input_.flags&8)!=0,input_.look_x!=0||input_.look_y!=0,
            traversal_speed,velocity[2],vertical_accel,yaw_rate,dot(velocity,right),pitch_deg,
            input_.vehicle_turn_rate,input_.soar_turn_angle,veh_yaw_rate_f_,slip_angle,dt};
        const auto soar=soaring_.update(frame,settings.soaring_camera,settings.soaring_intensity,true,false);
        const auto motor=motor_.update(frame,settings.motorcycle_camera,settings.motorcycle_intensity,false,
            settings.soaring_camera,settings.soaring_intensity,true);
        const auto& effect=is_bike?motor:(soar.active?soar:motor);
        const bool neutral=traversal||effect.active;
        const bool airborne=(input_.position==2||input_.position==7)&&!neutral;
        out.on_foot=!neutral&&(ground||airborne);
        if(!out.on_foot){dodge_.reset();swing_.reset();}
        const bool swinging=airborne&&input_.move==20;
        const float dodge=dodge_.step(out.on_foot&&dodging?1.f:0.f,dt,dodging?.11f:.24f);
        const float swing=swing_.step(swinging?smooth(speed/750.f):0.f,dt,swinging?.20f:.42f);
        if(neutral)landing_dip_.reset();
        if(airborne){prev_air_vz_=was_airborne_?std::min(prev_air_vz_,velocity[2]):velocity[2];}
        else if(was_airborne_&&ground&&prev_air_vz_<-280.0f){
            const float dip=std::clamp((-prev_air_vz_-280.0f)/700.0f,0.0f,1.0f)*4.5f+1.5f;
            landing_dip_.velocity-=dip*14.0f;
            prev_air_vz_=0.0f;
        }else if(!airborne){prev_air_vz_=0.0f;}
        was_airborne_=airborne;
        const float landing_dip_z=std::clamp(landing_dip_.step(0.0f,dt,0.18f),-6.0f,1.5f);
        switch(mode_){
            case Mode::climb:extra=20;break;
            case Mode::swim:extra=15;break;
            case Mode::rail:extra=25;break;
            case Mode::floating:extra=20;break;
            default:break;
        }
        Vec focus_target{};float vertical_focus{},close_target{},tall_target{};
        if(use_target){
            const auto target=wuwa_head_rotation::rotate(inverse,{(target_bounds?input_.tcx:target_point[0])-root[0],(target_bounds?input_.tcy:target_point[1])-root[1],(target_bounds?input_.tcz:target_point[2])-root[2]});
            if(dot(target,view_forward)>-distance*.5f){
                if(out.on_foot){
                    const Vec extents{input_.tex,input_.tey,input_.tez};
                    const float radius=target_bounds?projected_extent(extents,wuwa_head_rotation::rotate(q,forward)):0;
                    const float gap=std::hypot(target[0],target[1])-radius;
                    close_target=fight_weight*(1-smooth((gap-50.f)/145.f));
                    if(target_bounds)tall_target=fight_weight*smooth((projected_extent(extents,up)-100.f)/160.f);
                }
                const float share=.30f-.15f*close_target;
                focus_target=cap({target[0]*share,target[1]*share,std::clamp(target[2]*.2f,-24.0f,40.0f)},std::min(100.0f,distance*.35f));
                if(out.on_foot)for(auto& axis:focus_target)axis*=fight_weight;
            }
        }
        Vec focus{};for(size_t i=0;i<3;++i){if(!continuous&&!suspended_)focus_[i].reset(focus_target[i]);focus[i]=focus_[i].step(focus_target[i],dt,.35f);}
        vertical_focus=focus[2];focus[2]=0;
        Vec frame_focus=focus;frame_focus[2]=framing_height+vertical_focus;
        const float side_sign=centered?0.0f:right_shoulder?1.0f:-1.0f;
        for(size_t i=0;i<3;++i)frame_focus[i]+=right[i]*lateral*.55f*side_.value*side_sign;
        float required=distance;
        if(subject_bounds){
            const float subject_distance=framing_distance(subject_origin,{input_.sex,input_.sey,input_.sez},root,frame_focus,inverse,view_forward,right,view_up,tan_x,tan_y);
            // Ground exploration preserves the chosen zoom; combat gradually adds subject framing.
            required=std::max(required,distance+std::max(0.0f,subject_distance-distance)*(ground?fight_weight:1.0f));
        }
        if(use_target){
            const Vec center=target_bounds?Vec{input_.tcx,input_.tcy,input_.tcz}:target_point;
            const Vec relative=wuwa_head_rotation::rotate(inverse,{center[0]-root[0],center[1]-root[1],center[2]-root[2]});
            if(dot(relative,view_forward)>-distance*.5f){
                const float fit=framing_distance(center,target_bounds?Vec{input_.tex,input_.tey,input_.tez}:Vec{},root,frame_focus,inverse,view_forward,right,view_up,tan_x,tan_y);
                required=std::max(required,distance+(fit-distance)*(out.on_foot?fight_weight:1.f));
            }
        }
        const float exploration_budget=std::min(400.0f,distance);
        // A giant target can exceed the whole view. Preserve the player's zoom
        // preference instead of chasing the full bounds all the way to 400 cm extra.
        const float combat_budget=out.on_foot?std::clamp(distance*1.20f,120.f,400.f):400.f;
        const float budget=exploration_budget+(vehicle?0:(combat_budget-exploration_budget)*fight_weight);
        framing_limited_=required>distance+budget;
        const float combat_space=vehicle?0:fight_weight*std::clamp(distance*.25f,35.0f,70.0f);
        // Only a real subject-fit constraint may override the slow-walk push-in.
        if(required>distance||fight)extra=std::max(extra,std::clamp(required-distance,0.0f,budget)+combat_space);
        extra+=pitch_dist_extra;
        extra+=close_target*std::min(32.f,distance*.16f);
        if(neutral)extra=(effect.active&&!is_bike&&!soar.active)?std::clamp(required-distance,0.0f,budget):0.0f;
        Vec lead_target{};
        if(!neutral&&!scenic&&!special&&!observing&&!dodging){
            const float intent=smooth((input_.forward-.1f)/.5f)*movement_weight;
            const float lead_forward=std::clamp(dot(velocity,forward)*.12f,-22.0f,std::min(65.0f,distance*.3f));
            const float lead_right=std::clamp(dot(velocity,right)*.10f,-38.0f,38.0f);
            const float strafe=smooth((std::abs(input_.right)-.1f)/.6f)*movement_weight*(1-fight_weight);
            for(size_t i=0;i<2;++i)
                lead_target[i]+=forward[i]*lead_forward*intent+right[i]*lead_right*std::max(intent,strafe);
        }
        lead_target=cap(lead_target,std::min(100.0f,distance*.42f));
        // A screen-space free region permits small actor motion before the pivot follows.
        const float margin_x=!neutral&&!scenic?std::min(24.0f,distance*tan_x*.075f)*movement_weight:0;
        const float margin_y=neutral?0:ground?std::min(12.0f,distance*tan_y*.08f):std::min(20.0f,distance*tan_y*.14f);
        const float margin_depth=!neutral&&!scenic?std::min(18.0f,distance*.075f)*movement_weight:0;
        const Vec error{local[0]-root_[0].value,local[1]-root_[1].value,local[2]-root_[2].value};
        const float ex=outside(dot(error,right),margin_x),ey=outside(dot(error,view_up),margin_y),ez=outside(dot(error,view_forward),margin_depth);
        const Vec previous{root_[0].value,root_[1].value,root_[2].value};
        for(size_t i=0;i<3;++i){
            const float target=(!effect.active&&(scenic||observing))?local[i]:previous[i]+right[i]*ex+view_up[i]*ey+view_forward[i]*ez;
            if(neutral&&!effect.active)root_[i].reset(local[i]);
            else root_[i].step(target,dt,effect.active?.24f:i==2?.2f:.14f);
            if(speed<5&&(target-previous[i])*(root_[i].value-target)>0)root_[i].reset(target);
        }
        const float lag_limit=neutral?effect.lag_limit*(observing?.5f:1.0f):(ground?35.0f:input_.position==2?18.0f:input_.position==1||input_.position==3?10.0f:0);
        Vec lag=cap({root_[0].value-local[0],root_[1].value-local[1],0},lag_limit);
        const float vertical_limit=neutral?lag_limit:ground?12.0f:input_.position==2?28.0f:10.0f;
        lag[2]=std::clamp(root_[2].value-local[2],-vertical_limit,vertical_limit);
        if(neutral)lag=cap(lag,lag_limit);
        Vec offset{};
        const float lead_time=.18f+.17f*release;
        // Keep slow ground travel attached to the live pivot, then blend in the running lag.
        const float travel_lag_target=scenic?0.0f:smooth((filtered_speed-120)/180);
        if(!continuous||!ground)travel_lag_.reset();
        const float lag_weight=neutral?1.0f:(ground?fight_weight+(1-fight_weight)*travel_lag_.step(travel_lag_target,dt,.6f):1.0f);
        for(size_t i=0;i<3;++i){
            root_[i].value=local[i]+lag[i];
            if(neutral)lead_[i].reset();
            // Keep short steps out of the camera even at walking speed.
            const float follow=i==2&&ground&&!neutral?std::max(lag_weight,.65f*smooth(speed/80.f)):lag_weight;
            offset[i]=lag[i]*follow+lead_[i].step(lead_target[i],dt,lead_time);
        }
        const bool stopping=!neutral&&ground&&speed<5&&!fight;
        if(stopping){
            for(size_t i=0;i<3;++i){
                if(!settling_)settle_[i].reset(previous_offset_[i]);
                const float previous_settle=settle_[i].value;settle_[i].step(0,dt,.35f);
                if(previous_settle*settle_[i].value<0)settle_[i].reset();
                offset[i]=settle_[i].value;root_[i].reset(local[i]);lead_[i]=settle_[i];
            }
        }
        settling_=stopping;previous_offset_=offset;
        for(size_t i=0;i<2;++i)offset[i]+=(neutral?0:focus[i])+right[i]*effect.lateral;
        const float scenic_height=(3.f+3.f*still)*scenic_weight;
        const float target_side=neutral?1.0f:(1-running*.24f-sprint_weight*.08f)*(1-fight_weight)+.6f*fight_weight-.10f*close_target;
        const float target_height=neutral?0.0f:vertical_focus+pitch_height_extra+scenic_height+5*fight_weight+running*4*(1-fight_weight)+16*tall_target+4*close_target;
        const float target_fov=neutral?0.0f:5*fight_weight+travel_fov*(1-fight_weight);
        if(!continuous&&!suspended_){
            distance_.reset(extra);side_.reset(target_side);
            height_.reset(target_height);
            fov_.reset(target_fov);
        }
        const float travel_ease=ground?.45f*(1-fight_weight):0.0f;
        out.vehicle_rig=is_bike;
        if(is_bike){
            // Full-vehicle rig anchored on the game's native chase camera (entire bike stays heroically framed, zero self-collision jitter).
            out.distance=distance;
            out.height=height;
            out.fov=effect.active?effect.fov:0.0f;
            out.roll=effect.active?effect.roll:0.0f;
            out.roll_limit=effect.active?effect.roll_limit:0.0f;
            out.rig_distance=effect.active?effect.distance:0.0f;
            out.rig_height=effect.active?effect.height:0.0f;
            out.rig_lateral=effect.active?effect.lateral:0.0f;
            out.orbit_yaw=0.0f;
            out.takeoff_shot_weight=0.0f;
            out.glide=input_.motor_sub_state==5;
            out.offset={};
            out.active=true;
            out.weight=return_weight_.step(1,dt,.3f);
            suspended_=false;subject_=subject_bounds?input_.subject:pawn;target_=0;
            if(scope_mix_<1){
                out.fov*=scope_mix_;out.roll*=scope_mix_;out.rig_distance*=scope_mix_;out.rig_height*=scope_mix_;out.rig_lateral*=scope_mix_;
            }
            out.lateral=0.0f;
        }else{
            const float recovery=ground&&!fight?.54f:.85f;
            out.distance=std::max(70.0f,distance+distance_.step(extra,dt,std::max(travel_ease,extra>distance_.value?.4f:recovery))+effect.distance+6*dodge+14*swing);
            side_.step(target_side,dt,std::max(travel_ease,.45f));
            out.height=height+height_.step(target_height,dt,std::max(travel_ease,.45f))+landing_dip_z+effect.height;
            out.fov=fov_.step(target_fov,dt,std::max(travel_ease,.6f))+effect.fov+1.8f*swing;
            out.roll=effect.roll;out.orbit_yaw=effect.orbit_yaw;out.takeoff_shot_weight=soar.active?soar.shot_weight:0.0f;
            out.roll_limit=effect.roll_limit;out.glide=glide||soar.active;
            // The mecha director supplies lift separately. Do not stack
            // airborne lag or the human framing height on the slider value.
            if(mecha_view_){offset[2]=0;out.height=base_height;}
            out.offset=wuwa_head_rotation::rotate(q,offset);out.active=true;
            for(size_t i=0;i<3;++i)out.offset[i]+=root[i]-root_arg[i];
            out.weight=return_weight_.step(1,dt,.3f);suspended_=false;subject_=subject_bounds?input_.subject:pawn;target_=target_bounds?input_.target:0;
            if(scope_mix_<1){
                out.distance=distance+(out.distance-distance)*scope_mix_;
                out.height=base_height+(out.height-base_height)*scope_mix_;out.fov*=scope_mix_;out.roll*=scope_mix_;out.orbit_yaw*=scope_mix_;out.takeoff_shot_weight*=scope_mix_;
                for(size_t i=0;i<3;++i){out.offset[i]*=scope_mix_;out.pivot[i]=root_arg[i]+(out.pivot[i]-root_arg[i])*scope_mix_;}
            }
            out.lateral=wuwa_shoulder_view::lateral(out.distance,fov+out.fov*out.weight,requested_lateral,centered)*
                std::clamp(side_.value*pitch_side_scale,0.45f,1.15f)*effect.side_scale;
        }
        last_margin_x_=margin_x;last_margin_y_=margin_y;max_offset_=std::max(max_offset_,length(out.offset));max_extra_=std::max(max_extra_,out.distance-distance);
        ++profiles_[vehicle?5:special||glide?4:fight?3:scenic?0:sustained?2:1];
        vehicle_=vehicle;neutral_traversal_=neutral;view_ready_=true;view_tick_=now;previous_root_=root;up_=up;++view_frames_;last_=out;return out;
    }
    void record_free_look(uint64_t tick,int mode,bool active,bool fallback,const float* stock,const float* output,
                          int native_move,float animation_yaw){
        std::scoped_lock lock(mutex_);
        if(!wuwa_settings::store.get().free_look||(!active&&input_.position==0&&!(input_.flags&36))||
           (tick>=free_frame_tick_&&tick-free_frame_tick_<32))return;
        free_frame_tick_=tick;
        free_frames_[free_frame_count_++%free_frames_.size()]={tick,input_tick_,mode,input_.device,input_.position,input_.flags,active,fallback,
            input_.look_x,input_.look_y,output[0],output[1],stock[0],stock[1],native_move,input_.move,animation_yaw};
    }
    void report(std::ostream& out)const{std::scoped_lock lock(mutex_);
        out<<"{\"mode\":\""<<name(mode_)<<"\",\"mode_changes\":"<<mode_changes_<<",\"subject\":"<<subject_<<",\"target\":"<<target_<<",\"target_occluded\":"<<(target_occluded_?"true":"false")<<",\"framing_limited\":"<<(framing_limited_?"true":"false")
           <<",\"height_cm\":"<<last_.height<<",\"combat_weight\":"<<fight_weight_.value<<",\"subject_bounds\":["<<input_.sx<<','<<input_.sy<<','<<input_.sz<<','<<input_.sex<<','<<input_.sey<<','<<input_.sez<<']'
           <<",\"enabled\":"<<(wuwa_settings::store.get().shoulder_action_camera?"true":"false")<<",\"samples\":"<<samples_<<",\"view_frames\":"<<view_frames_<<",\"manual_look_frames\":"<<look_frames_<<",\"recenter_frames\":"<<recenter_frames_
           <<",\"device\":\""<<(input_.device?"GAMEPAD":"MOUSE_KEYBOARD")<<"\",\"move_state\":"<<input_.move<<",\"position_state\":"<<input_.position
           <<",\"fallback_pad_source\":"<<free_pad_.selected_source()<<",\"fallback_pad_slot\":"<<free_pad_.selected_slot()
           <<",\"distance_cm\":"<<last_.distance<<",\"lateral_cm\":"<<last_.lateral<<",\"fov_offset\":"<<last_.fov<<",\"reason\":\""<<reason_<<"\""
           <<",\"flags\":"<<input_.flags<<",\"forward_axis\":"<<input_.forward<<",\"right_axis\":"<<input_.right
           <<",\"speed_cm_s\":"<<std::hypot(input_.vx,input_.vy)<<",\"native_yaw_delta\":"<<last_native_delta_<<",\"velocity_yaw_delta\":"<<last_velocity_delta_
           <<",\"free_region_cm\":["<<last_margin_x_<<','<<last_margin_y_<<"],\"offset_cm\":["<<last_.offset[0]<<','<<last_.offset[1]<<','<<last_.offset[2]
           <<"],\"max_offset_cm\":"<<max_offset_<<",\"max_extra_distance_cm\":"<<max_extra_<<",\"gate_counts\":[";
        for(size_t i=0;i<gates_.size();++i){if(i)out<<',';out<<gates_[i];}
        out<<"],\"gate_names\":[\"GAME_OWNS\",\"MANUAL\",\"LOOK_GRACE\",\"SCENIC_OR_OTHER\",\"GRAVITY\",\"STRAFE_OR_BACKPEDAL\",\"ALIGNED\",\"NATIVE_RECENTER\"],\"profile_frames\":[";
        for(size_t i=0;i<profiles_.size();++i){if(i)out<<',';out<<profiles_[i];}
        out<<"],\"profile_names\":[\"SCENIC\",\"RUN\",\"SPRINT\",\"FIGHT\",\"SPECIAL\",\"VEHICLE\"],\"events\":[";
        for(size_t i=0;i<event_count_;++i){const auto& e=events_[(event_next_+events_.size()-event_count_+i)%events_.size()];if(i)out<<',';
            out<<"{\"tick\":"<<e.tick<<",\"pawn\":"<<e.pawn<<",\"generation\":"<<e.generation<<",\"device\":"<<e.device<<",\"move\":"<<e.move<<",\"flags\":"<<e.flags<<",\"gate\":"<<e.gate
               <<",\"axes\":["<<e.forward<<','<<e.right<<"],\"speed\":"<<e.speed<<",\"requested_yaw\":"<<e.requested<<",\"accepted_yaw\":"<<e.accepted
               <<",\"native_delta\":"<<e.native_delta<<",\"velocity_delta\":"<<e.velocity_delta<<'}';}
        out<<"],\"free_look_columns\":[\"tick\",\"input_tick\",\"mode\",\"device\",\"position\",\"flags\",\"active\",\"fallback\",\"look_x\",\"look_y\",\"pitch\",\"yaw\",\"stock_pitch\",\"stock_yaw\",\"native_mode\",\"move\",\"animation_yaw\"],\"free_look_frames\":[";
        const auto count=std::min<uint64_t>(free_frame_count_,free_frames_.size());
        for(uint64_t i=0;i<count;++i){if(i)out<<',';const auto& f=free_frames_[(free_frame_count_-count+i)%free_frames_.size()];
            out<<'['<<f.tick<<','<<f.sample<<','<<f.mode<<','<<f.device<<','<<f.position<<','<<f.flags<<','<<f.active<<','<<f.fallback
                <<','<<f.x<<','<<f.y<<','<<f.pitch<<','<<f.yaw<<','<<f.stock_pitch<<','<<f.stock_yaw
                <<','<<f.native_move<<','<<f.move<<','<<f.animation_yaw<<']';}
        out<<"]}";
    }
};
inline Controller control;
}
