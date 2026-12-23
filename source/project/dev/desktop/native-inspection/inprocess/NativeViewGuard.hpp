#pragma once
#include "ViewAnglePolicy.hpp"
#include "WaterView.hpp"
#include "RenderIdentityWitness.hpp"
#include "NativeHeadMaskState.hpp"
#include "NativeActionState.hpp"
#include "NativeGameplayGuard.hpp"
#include "NativeBoneNames.hpp"
#include "NativeFormMesh.hpp"
#include "FirstPersonSettings.hpp"
#include "ActorHeading.hpp"
#include "SoftBodyTurnPolicy.hpp"
#include "MovingBodyTurn.hpp"
#include <atomic>
#include <climits>

namespace wuwa_view_guard {
struct Scope {
    uintptr_t player{},base{},pawn{},controller{},root{},mesh{},asset{};
    uint64_t generation{},tick{};void* owner{};
    bool (*permitted)(void*,uint64_t,uint64_t){};
    float neck_safe_yaw{};
    bool neck_safe_yaw_valid{};
    float torso_yaw_offset{};
    bool torso_yaw_offset_valid{};
    bool idle_performing{};
    bool (*input_blocked)(void*){};
    bool gliding{},mecha_stunt{},diving{};
    float dive_pitch{};
};
class Guard {
    std::mutex mutex_;Scope scope_;wuwa_anchor::Reader reader_;
    wuwa_action_state::Source actions_;
    DWORD thread_{};uint64_t calls_{},accepted_{},limited_{},rejected_{},render_limited_{},yaw_passthrough_{},body_turn_samples_{};
    float sampled_root_{};bool root_sampled_{};
    int scope_epoch_{1};
    uint64_t follow_requests_{},follow_completions_{},follow_tick_{};uintptr_t follow_pawn_{};float follow_start_{},follow_target_{};
    bool follow_gravity_{};std::array<float,3> follow_up_{};
    uint64_t gravity_requests_{},gravity_completions_{};
    wuwa_view_angle::IdleObservation observation_;
    static constexpr float idle_turn_threshold=85.0f;
    bool stationary_turn_off(const wuwa_settings::Values& settings)const{
        return !idle_blocked_&&settings.body_follow_camera&&settings.body_follow_mode==0&&settings.idle_turn_speed_dps==0;
    }
    wuwa_soft_body_turn::Policy idle_turn_;
    wuwa_animation_clock::Reading (*turn_clock_)()=wuwa_animation_clock::read;
    uint64_t idle_turn_requests_{};
    bool idle_blocked_{},idle_turn_armed_{};
    bool adaptive_looking_down_{},adaptive_stationary_{};
    uint64_t adaptive_exit_tick_{};
    uint64_t adaptive_lookdown_frames_{};
    void reset_adaptive(){adaptive_looking_down_=false;adaptive_stationary_=false;adaptive_exit_tick_=0;}
    bool update_adaptive_lookdown(float pitch_deg,int fov_setting,uint64_t now){
        const float eff_fov=fov_setting>0?std::clamp(static_cast<float>(fov_setting),75.0f,115.0f):90.0f;
        const float enter_pitch=std::clamp(-20.0f+(eff_fov-90.0f)*0.25f,-22.0f,-14.0f);
        const float exit_pitch=enter_pitch+5.0f;
        const bool prev=adaptive_looking_down_;
        if(!adaptive_looking_down_&&pitch_deg<=enter_pitch)adaptive_looking_down_=true;
        else if(adaptive_looking_down_&&pitch_deg>=exit_pitch)adaptive_looking_down_=false;
        if(prev&&!adaptive_looking_down_)adaptive_exit_tick_=now;
        else if(adaptive_looking_down_)adaptive_exit_tick_=0;
        if(adaptive_looking_down_)++adaptive_lookdown_frames_;
        return adaptive_looking_down_;
    }
    float observation_reference(float reference)const{
        return idle_blocked_&&scope_.torso_yaw_offset_valid?
            wuwa_view_angle::wrap(reference+scope_.torso_yaw_offset):reference;
    }
    wuwa_view_angle::IdleObservation action_observation_;
    float action_half_{};
    float action_center_{},hover_center_{};
    float gravity_reference_{};
    uint64_t gravity_reference_tick_{};
    uint64_t observation_samples_{},observation_limits_{},observation_follow_suppressed_{};
    std::array<uint64_t,8> modes_{};
    struct Sample{uint64_t tick;float requested,yaw,reference,pitch;uint8_t mode;};
    std::array<Sample,64> samples_{};uint64_t captured_{};
    const char* reason_{"WAITING_FOR_SCOPE"};
    bool live_locked(uintptr_t pawn,uintptr_t controller,uint64_t now,wuwa_anchor::Snapshot& anchor,float& yaw,wuwa_view_angle::Limits& limits,uint8_t& mode,bool gravity_body=false,wuwa_form_mesh::Kind* form_kind=nullptr){
        const auto& s=scope_;const auto witness=wuwa_render_witness::bus.read();
        reason_="SCOPE_OR_MASK_NOT_ACTIVE";
        if(!s.pawn||pawn!=s.pawn||controller!=s.controller||now<s.tick||now-s.tick>100||!s.permitted||!s.permitted(s.owner,now,s.generation)||
           witness.pawn!=s.pawn||witness.mesh!=s.mesh||witness.asset!=s.asset||witness.generation!=s.generation||witness.mode!=3||!witness.first_person_output)return false;
        anchor=wuwa_anchor::read(s.player,true,reader_);
        reason_=anchor.status;
        if(!anchor.actor_readable||anchor.pawn!=s.pawn||anchor.controller!=s.controller||anchor.root!=s.root)return false;
        const auto guard=wuwa_gameplay::read(anchor,s.base,true,reader_,true);
        if(!guard.allowed){reason_=guard.reason;return false;}
        reason_="MESH_ASSET_OR_ROOT_CHANGED";
        uintptr_t asset{};std::array<float,4> q{};
        const auto form=wuwa_form_mesh::state.read(anchor,s.base,reader_);
        const auto mesh=form.mesh;
        if(mesh!=s.mesh||
           !wuwa_anchor::field(reader_,mesh,wuwa_bone_names::current_asset_offset(),asset)||asset!=s.asset||
           !reader_(s.root+0x1e0,&q,sizeof(q)))return false;
        reason_="ROOT_QUATERNION_INVALID";float length{};for(auto v:q){if(!std::isfinite(v))return false;length+=v*v;}
        if(length<0.98f||length>1.02f)return false;
        if(!gravity_body&&1-2*(q[0]*q[0]+q[1]*q[1])<0.999f){reason_="NONSTANDARD_GRAVITY_GAME_ROTATION";return false;}
        yaw=static_cast<float>(std::atan2(2.0*(q[3]*q[2]+q[0]*q[1]),1.0-2.0*(q[1]*q[1]+q[2]*q[2]))*180.0/3.141592653589793);
        const auto action=actions_.read(anchor,s.base,now,form.mecha);reason_=action.reason;if(!action.valid)return false;mode=action.mode;
        if(form.mecha&&action.mech_flight()){
            // Focus flight steers from the game camera. Do not clamp its steering yaw.
            limits={90,-85,85,false};
        }else if(form.mecha&&action.mech_hover()){
            limits={90,-75,75,!s.mecha_stunt};
        }else if(action.kind==wuwa_action_anchor::Kind::dive)limits=wuwa_water_view::limits(s.diving?s.dive_pitch:0.f);
        else if(action.kind==wuwa_action_anchor::Kind::swim)limits={75,-55,65,true};
        else if(action.kind==wuwa_action_anchor::Kind::climb)limits={60,-60,70,true};
        else if(s.gliding&&action.kind==wuwa_action_anchor::Kind::other)limits={60,-75,75,true};
        else limits={90,-75,75,action.mode!=1&&action.mode!=2};
        if(form_kind)*form_kind=form.kind;
        reason_="VERIFIED_CAMERA_ROTATION_SCOPE";return true;
    }
public:
    explicit Guard(wuwa_anchor::Reader reader=&wuwa_anchor::copy):reader_(reader),actions_(reader){}
#ifdef WUWA_CAPTURE_TESTS
    void fixture_turn_clock(wuwa_animation_clock::Reading (*clock)()){turn_clock_=clock;}
#endif
#ifdef WUWA_SIDE_FIXTURE
    void fixture_reader(wuwa_anchor::Reader reader){std::scoped_lock lock(mutex_);reader_=reader;actions_=wuwa_action_state::Source(reader);root_sampled_=false;}
#endif
    std::atomic<bool> ready{};
    int animation_scope(uintptr_t pawn,uintptr_t controller,uintptr_t mesh){
        std::scoped_lock lock(mutex_);
        wuwa_anchor::Snapshot anchor;float yaw{};wuwa_view_angle::Limits limits;uint8_t mode{};
        wuwa_form_mesh::Kind form_kind{};
        // Keep URO disabled across ground (1/2), falling/jumping (3), flying (5) and custom gliding/climbing (6)
        // so the player's own skeleton never skips pose ticks mid-air, while preserving swimming (4) boundary.
        if((scope_.input_blocked&&scope_.input_blocked(scope_.owner))||!ready||!mesh||mesh!=scope_.mesh||(thread_&&thread_!=GetCurrentThreadId())||
           !live_locked(pawn,controller,GetTickCount64(),anchor,yaw,limits,mode,true,&form_kind)||
           (mode!=1&&mode!=2&&mode!=3&&mode!=5&&mode!=6)||form_kind!=wuwa_form_mesh::Kind::normal)return 0;
        return 1;
    }
    int follow(uintptr_t pawn,uintptr_t controller,float requested,float dt,int stage,float& actual){
        if(stage<0||stage>9)return 0;
        std::scoped_lock lock(mutex_);const auto now=GetTickCount64();
        wuwa_anchor::Snapshot anchor;float reference{};wuwa_view_angle::Limits limits;uint8_t mode{};
        wuwa_form_mesh::Kind form_kind{};
        const auto settings=wuwa_settings::store.active();
        if((scope_.input_blocked&&scope_.input_blocked(scope_.owner))||(stage!=3&&stage!=8&&!settings.body_follow_camera)||!ready||!wuwa_view_angle::finite(requested)||!std::isfinite(dt)||dt<=0||dt>0.25f||
           (thread_&&thread_!=GetCurrentThreadId())||!live_locked(pawn,controller,now,anchor,reference,limits,mode,stage>=3,&form_kind)||
           form_kind!=wuwa_form_mesh::Kind::normal)return 0;
        if(stage==8){gravity_reference_=requested;gravity_reference_tick_=now;return 1;}
        // The managed axis hold may span takeoff, flight and gliding, but never
        // grant an airborne body turn or take over climbing/swimming controls.
        if(stage==3)return mode==1||(settings.hide_head&&(mode==3||mode==5||(mode==6&&scope_.gliding)))?scope_epoch_:0;
        if(mode!=1)return 0;
        if(stage==6||stage==7||stage==9){
            if(gravity_reference_tick_&&now>=gravity_reference_tick_&&now-gravity_reference_tick_<=100)reference=gravity_reference_;
            const bool perf_blocked=stage==9||(stage==6&&scope_.idle_performing);
            idle_blocked_=perf_blocked&&settings.body_follow_mode==0;
            adaptive_stationary_=stage==6&&!scope_.idle_performing;
            if(stage==6&&!scope_.idle_performing&&settings.body_follow_mode==0&&adaptive_looking_down_){
                uintptr_t movement{};std::array<float,3> velocity{};
                idle_blocked_=!wuwa_anchor::field(reader_,anchor.pawn,0x318,movement)||
                    !reader_(movement+wuwa_moving_body::velocity_offset(),&velocity,sizeof(velocity))||
                    !wuwa_anchor::vector_valid(velocity)||std::hypot(velocity[0],velocity[1])>2||std::abs(velocity[2])>2;
                const float obs_ref=observation_reference(reference);
                if(idle_blocked_){observation_.track(obs_ref,requested);idle_turn_.reset();idle_turn_armed_=false;}
                else {if(!observation_.active())idle_turn_armed_=false;observation_.track(obs_ref,requested);++observation_samples_;}
            }
            else {
                if(idle_blocked_)observation_.track(observation_reference(reference),requested);else observation_.reset();
                idle_turn_.reset();idle_turn_armed_=false;
            }
            return 1;
        }
        if(stage==4||stage==5){
            if(stage==4&&(observation_.active()||idle_blocked_)){++observation_follow_suppressed_;return 0;}
            std::array<float,4> q{};if(!reader_(anchor.root+0x1e0,&q,sizeof(q)))return 0;
            const std::array<float,3> up{2*(q[0]*q[2]+q[3]*q[1]),2*(q[1]*q[2]-q[3]*q[0]),1-2*(q[0]*q[0]+q[1]*q[1])};
            if(up[2]>=0.999f)return 0;
            if(stage==4){thread_=GetCurrentThreadId();follow_gravity_=true;follow_pawn_=pawn;follow_tick_=now;follow_target_=requested;follow_up_=up;++gravity_requests_;return 1;}
            if(!follow_gravity_||follow_pawn_!=pawn||now<follow_tick_||now-follow_tick_>100)return 0;
            follow_pawn_=0;follow_gravity_=false;
            float alignment{};for(size_t i=0;i<3;++i)alignment+=up[i]*follow_up_[i];
            if(alignment<0.9999f||std::abs(wuwa_view_angle::wrap(reference-follow_target_))>0.1f)return 0;
            actual=reference;++gravity_completions_;return 1;
        }
        std::array<float,4> rotation{};
        if(!reader_(anchor.root+0x1e0,&rotation,sizeof(rotation))||1-2*(rotation[0]*rotation[0]+rotation[1]*rotation[1])<0.94f)return 0;
        // Admission-only queries never create or consume a pending rotation transaction.
        if(stage==2)return 1;
        if(stage==1){
            if(follow_gravity_||follow_pawn_!=pawn||now<follow_tick_||now-follow_tick_>100)return 0;
            follow_pawn_=0;actual=reference;
            if(std::abs(wuwa_view_angle::wrap(reference-follow_target_))>0.1f){
                const float step=wuwa_view_angle::wrap(follow_target_-follow_start_);
                const float progress=wuwa_view_angle::wrap(reference-follow_start_)*(step>=0?1.0f:-1.0f);
                if(progress<0.01f||progress>std::abs(step)+0.02f)return 0;
            }
            ++follow_completions_;
            return 1;
        }
        if(idle_blocked_){++observation_follow_suppressed_;return 0;}
        // The movement-facing target follows the complete camera yaw, including while running.
        float target=wuwa_view_angle::wrap(requested);
        if(observation_.active()){
            if(settings.idle_turn_speed_dps<=0){idle_turn_.reset();++observation_follow_suppressed_;return 0;}
            if(!idle_turn_armed_){++observation_follow_suppressed_;return 0;}
            wuwa_body_input::Frame stationary;stationary.valid=true;stationary.epoch=static_cast<uint64_t>(scope_epoch_);
            const float response=static_cast<float>(settings.idle_turn_speed_dps)/wuwa_soft_body_turn::Policy::max_speed;
            const auto turn=idle_turn_.update(reference,requested,0,0,stationary,scope_.generation,now,turn_clock_(),true,idle_turn_threshold,75,response,0.0);
            if(!turn.apply){++observation_follow_suppressed_;return 0;}
            target=turn.yaw;++idle_turn_requests_;
        }else if(settings.body_follow_mode==0&&adaptive_exit_tick_&&now>=adaptive_exit_tick_&&now-adaptive_exit_tick_<=220){
            const float diff=wuwa_view_angle::wrap(requested-reference);
            if(std::abs(diff)>1.0f){
                target=wuwa_view_angle::wrap(reference+std::clamp(diff,-540.0f*dt,540.0f*dt));
            }else adaptive_exit_tick_=0;
        }
        follow_gravity_=false;follow_pawn_=pawn;follow_tick_=now;follow_start_=reference;follow_target_=target;++follow_requests_;
        return 65536|static_cast<int>(std::lround((target+180.0f)*100.0f));
    }
    void publish(const Scope& scope){std::scoped_lock lock(mutex_);
        if(scope.pawn!=scope_.pawn||scope.controller!=scope_.controller||scope.root!=scope_.root||scope.mesh!=scope_.mesh||scope.asset!=scope_.asset||scope.generation!=scope_.generation||scope.owner!=scope_.owner){
            root_sampled_=false;follow_pawn_=0;thread_=0;gravity_reference_tick_=0;idle_blocked_=idle_turn_armed_=false;observation_.reset();idle_turn_.reset();action_observation_.reset();reset_adaptive();scope_epoch_=scope_epoch_==INT_MAX?1:scope_epoch_+1;
        }
        scope_=scope;
    }
    void clear(){publish({});}
    int apply(uintptr_t pawn,uintptr_t controller,float pitch,float requested,float roll,float dt,float* out_pitch,float* out_yaw,float* out_roll){
        std::scoped_lock lock(mutex_);++calls_;
        if(pawn!=scope_.pawn||controller!=scope_.controller||(thread_&&thread_!=GetCurrentThreadId())){++rejected_;return 0;}
        wuwa_anchor::Snapshot anchor;float reference{};wuwa_view_angle::Limits limits;uint8_t mode{};const auto now=GetTickCount64();
        if(!ready||!wuwa_view_angle::finite(pitch)||!wuwa_view_angle::finite(requested)||!wuwa_view_angle::finite(roll)||
           !std::isfinite(dt)||dt<=0||dt>1||!out_pitch||!out_yaw||!out_roll||
           !live_locked(pawn,controller,now,anchor,reference,limits,mode,true)){root_sampled_=false;observation_.reset();idle_turn_.reset();idle_turn_armed_=false;action_observation_.reset();reset_adaptive();++rejected_;return 0;}
        if(gravity_reference_tick_&&now>=gravity_reference_tick_&&now-gravity_reference_tick_<=100)reference=gravity_reference_;
        thread_=GetCurrentThreadId();
        const auto settings=wuwa_settings::store.active();
        if(wuwa_settings::first_person_align_requests.exchange(0,std::memory_order_acq_rel)>0){
            observation_.reset();idle_turn_.reset();idle_turn_armed_=false;action_observation_.reset();reset_adaptive();
            const float diff=std::abs(wuwa_view_angle::wrap(requested-reference));
            if(diff>75.0f){
                *out_yaw=reference;
                *out_pitch=std::clamp(pitch,-20.0f,20.0f);
            }else{
                *out_yaw=requested;
                *out_pitch=pitch;
            }
            *out_roll=roll;
            ++accepted_;++modes_[mode];
            return 1;
        }
        const bool hover=scope_.asset&&mode==6&&limits.action_yaw&&wuwa_render_witness::bus.read().asset_family==78;
        if(hover&&settings.body_follow_mode==0){
            // While inspecting the armor use the heading at entry, not each idle animation's yaw.
            if(!adaptive_looking_down_)hover_center_=reference;
            if(update_adaptive_lookdown(pitch,settings.fov,now)){
                hover_center_=wuwa_view_angle::yaw(hover_center_,reference,12.f);
                reference=hover_center_;
            }
            observation_.reset();idle_turn_.reset();idle_turn_armed_=false;
        }else if(mode!=1||settings.body_follow_mode==1){observation_.reset();idle_turn_.reset();idle_blocked_=idle_turn_armed_=false;reset_adaptive();}
        else {
            const float clamped_pitch=settings.character_facing_view?wuwa_view_angle::pitch(pitch,limits):pitch;
            const bool lookdown=update_adaptive_lookdown(clamped_pitch,settings.fov,now);
            if(idle_blocked_){
                observation_.track(observation_reference(reference),requested);
                idle_turn_.reset();idle_turn_armed_=false;
            }else if(lookdown&&adaptive_stationary_){
                uintptr_t movement{};std::array<float,3> velocity{};
                const bool residual=!wuwa_anchor::field(reader_,anchor.pawn,0x318,movement)||
                    !reader_(movement+wuwa_moving_body::velocity_offset(),&velocity,sizeof(velocity))||
                    !wuwa_anchor::vector_valid(velocity)||std::hypot(velocity[0],velocity[1])>2||std::abs(velocity[2])>2;
                if(residual){observation_.reset();idle_turn_.reset();idle_turn_armed_=false;}
                else {
                    if(!observation_.active()){idle_turn_armed_=false;++observation_samples_;}
                    observation_.track(observation_reference(reference),requested);
                }
            }else{
                observation_.reset();idle_turn_.reset();idle_turn_armed_=false;
            }
        }
        // Only player input consumes the cone; its center follows the observed body.
        const float previous=observation_.last();
        if(observation_.active()&&!idle_blocked_&&std::abs(wuwa_view_angle::wrap(requested-previous))>0.15f)idle_turn_armed_=true;
        const bool turn_off=stationary_turn_off(settings);
        const bool limit_idle=settings.character_facing_view||turn_off;
        const float half=turn_off?idle_turn_threshold:wuwa_view_angle::IdleObservation::half_angle;
        const float soft=(!turn_off&&!idle_blocked_&&settings.body_follow_camera&&settings.body_follow_mode==0)?82.0f:wuwa_view_angle::IdleObservation::soft_start;
        const float accepted_yaw=mode==1?observation_.accept(requested,limit_idle,half,soft):requested;
        *out_yaw=accepted_yaw;
        if(observation_.active()){
            // Entering or recentering observation can leave the soft stop outside the cone.
            if(limit_idle)*out_yaw=observation_.constrain(*out_yaw,half);
            if(settings.hide_head&&scope_.neck_safe_yaw_valid&&!idle_blocked_&&
               std::abs(wuwa_view_angle::wrap(scope_.neck_safe_yaw-reference))<=20.0f)
                *out_yaw=wuwa_view_angle::limit_toward_neck(previous,*out_yaw,scope_.neck_safe_yaw);
            if(*out_yaw!=accepted_yaw)observation_.commit(*out_yaw);
        }
        if(settings.hide_head&&limits.action_yaw){
            if(action_half_!=limits.body_follow_yaw)action_observation_.reset();
            action_half_=limits.body_follow_yaw;
            action_center_=reference;
            // A mid-air root flip must not force a matching cut in player look.
            // Move only the edge already pushing the view, never filter input.
            if((mode==3||mode==5)&&!scope_.gliding){
                const float last=action_observation_.active()?action_observation_.last():requested;
                const float step=240.0f*std::min(dt,0.05f);
                action_center_=wuwa_view_angle::yaw(reference,last,action_half_+step);
            }
            action_observation_.track(action_center_,requested);
            *out_yaw=action_observation_.accept(requested,true,action_half_,action_half_-15);
            // A new action or a turn of the body can put the previous angle outside
            // the new cone even with zero input. Commit the same edge as the renderer.
            *out_yaw=action_observation_.constrain(*out_yaw,action_half_);
            action_observation_.commit(*out_yaw);
        }else action_observation_.reset();
        if(*out_yaw!=requested)++observation_limits_;
        *out_pitch=(settings.character_facing_view||scope_.diving)?wuwa_view_angle::pitch(pitch,limits):pitch;*out_roll=roll;
        ++accepted_;if(*out_yaw==requested)++yaw_passthrough_;++modes_[mode];
        const bool limited=std::abs(wuwa_view_angle::wrap(*out_pitch-pitch))>0.001f;
        const bool body_turned=root_sampled_&&std::abs(wuwa_view_angle::wrap(reference-sampled_root_))>=2;
        if(limited)++limited_;
        if(!root_sampled_||limited||body_turned){
            if(body_turned)++body_turn_samples_;
            samples_[captured_++%samples_.size()]={now,requested,*out_yaw,reference,*out_pitch,mode};
            sampled_root_=reference;root_sampled_=true;
        }
        return 1;
    }
    void render(float* rotation,const wuwa_head_rotation::Quat* gravity=nullptr,float animation_yaw=0){
        if(!ready||!rotation)return;
        const auto settings=wuwa_settings::store.active();
        std::scoped_lock lock(mutex_);
        if(!scope_.diving&&!settings.character_facing_view&&settings.idle_turn_speed_dps!=0)return;
        const bool turn_off=stationary_turn_off(settings);
        if(!scope_.diving&&!settings.character_facing_view&&(!turn_off||!observation_.active()))return;
        wuwa_anchor::Snapshot anchor;float reference{};wuwa_view_angle::Limits limits;uint8_t mode{};
        if(!live_locked(scope_.pawn,scope_.controller,GetTickCount64(),anchor,reference,limits,mode,gravity!=nullptr))return;
        wuwa_head_rotation::Vec view{rotation[0],rotation[1],rotation[2]};
        if(gravity){
            const auto actor=wuwa_actor_heading::read(anchor,reader_);
            if(!actor.valid)return;
            const auto inverse=wuwa_head_rotation::inverse(*gravity);
            reference=wuwa_head_rotation::angles(wuwa_head_rotation::multiply(inverse,actor.world.rotation))[1];
            view=wuwa_head_rotation::angles(wuwa_head_rotation::multiply(inverse,wuwa_head_rotation::quaternion(view)));
        }
        const auto original=view;
        if(mode==6&&limits.action_yaw&&adaptive_looking_down_&&wuwa_render_witness::bus.read().asset_family==78)
            reference=wuwa_view_angle::yaw(hover_center_,reference,12.f);
        if(settings.character_facing_view||scope_.diving)view[0]=wuwa_view_angle::pitch(view[0],limits);
        if(mode==1&&observation_.active()){
            const float player_yaw=wuwa_view_angle::wrap(view[1]-animation_yaw);
            const float half=turn_off?idle_turn_threshold:wuwa_view_angle::IdleObservation::half_angle;
            observation_.track(observation_reference(reference),player_yaw);
            view[1]=wuwa_view_angle::wrap(observation_.constrain(player_yaw,half)+animation_yaw);
        }
        if(settings.hide_head&&limits.action_yaw){
            if((mode==3||mode==5)&&!scope_.gliding&&action_observation_.active()&&action_half_==limits.body_follow_yaw)
                reference=action_center_;
            // Unwrap a rear-facing stock pose from the last accepted side. At the
            // +/-180 seam independent shortest arcs would jump between the two stops.
            float offset=wuwa_view_angle::wrap(view[1]-reference);
            if(action_observation_.active()&&action_half_==limits.body_follow_yaw&&std::abs(offset)>90){
                const float last=action_observation_.last();
                offset=wuwa_view_angle::wrap(last-reference)+wuwa_view_angle::wrap(view[1]-last);
            }
            view[1]=wuwa_view_angle::wrap(reference+std::clamp(offset,-limits.body_follow_yaw,limits.body_follow_yaw));
        }
        if(view==original)return;
        ++render_limited_;
        if(gravity)view=wuwa_head_rotation::angles(wuwa_head_rotation::multiply(*gravity,wuwa_head_rotation::quaternion(view)));
        std::copy(view.begin(),view.end(),rotation);
    }
    void report(std::ostream& out){std::scoped_lock lock(mutex_);
        out<<"{\"ready\":"<<(ready?"true":"false")<<",\"calls\":"<<calls_<<",\"accepted\":"<<accepted_<<",\"limited\":"<<limited_<<",\"rejected\":"<<rejected_
           <<",\"render_limited\":"<<render_limited_<<",\"follow_requests\":"<<follow_requests_<<",\"follow_completions\":"<<follow_completions_
           <<",\"gravity_follow_requests\":"<<gravity_requests_<<",\"gravity_follow_completions\":"<<gravity_completions_
           <<",\"follow_start_yaw\":"<<follow_start_<<",\"follow_target_yaw\":"<<follow_target_<<",\"scope_epoch\":"<<scope_epoch_<<",\"reason\":\""<<reason_<<"\",\"mode_calls\":[";
        for(size_t i=0;i<modes_.size();++i){if(i)out<<',';out<<modes_[i];}out<<"],\"captured\":"<<captured_<<",\"samples\":[";
        const auto count=std::min<uint64_t>(captured_,samples_.size());for(uint64_t i=0;i<count;++i){if(i)out<<',';const auto& s=samples_[(captured_-count+i)%samples_.size()];
            out<<"{\"tick\":"<<s.tick<<",\"requested_yaw\":"<<s.requested<<",\"accepted_yaw\":"<<s.yaw<<",\"root_yaw\":"<<s.reference<<",\"pitch\":"<<s.pitch<<",\"mode\":"<<unsigned(s.mode)<<'}';}
        out<<"],\"yaw_mode\":\"SELECTABLE_FOLLOW_WITH_HIDDEN_HEAD_ACTION_CONE\",\"body_yaw_clamp\":false,\"yaw_passthrough\":"<<yaw_passthrough_
           <<",\"body_turn_samples\":"<<body_turn_samples_<<",\"pitch_guard\":true,\"body_follow_mode\":\"GROUND_MOVEMENT_VIEW_YAW\""
           <<",\"idle_observation_active\":"<<(observation_.active()?"true":"false")<<",\"idle_observation_half_angle\":"<<wuwa_view_angle::IdleObservation::half_angle
           <<",\"idle_observation_samples\":"<<observation_samples_<<",\"idle_observation_limits\":"<<observation_limits_
           <<",\"idle_follow_suppressed\":"<<observation_follow_suppressed_
           <<",\"idle_threshold_turn_requests\":"<<idle_turn_requests_
           <<",\"selected_body_follow_mode\":"<<wuwa_settings::store.active().body_follow_mode
           <<",\"adaptive_looking_down\":"<<(adaptive_looking_down_?"true":"false")
           <<",\"adaptive_lookdown_frames\":"<<adaptive_lookdown_frames_
           <<",\"action_observation_active\":"<<(action_observation_.active()?"true":"false")
           <<",\"direct_root_or_bone_memory_writes\":false,\"engine_movement_rotation_requested\":true,\"game_visual_verified\":false}";
    }
};
inline Guard guard;
class Frame {
    bool main_{},accepted_{};
public:
    explicit Frame(bool main):main_(main){}
    void accept(){accepted_=true;}
    ~Frame(){if(main_&&!accepted_)guard.clear();}
};
}
