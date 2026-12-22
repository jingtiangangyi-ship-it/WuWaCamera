#pragma once
#include "HeadRotation.hpp"
#include "FirstPersonActionSignals.hpp"

namespace wuwa_action_idle {
using Quat=wuwa_head_rotation::Quat;
using Identity=std::array<uint64_t,6>;
enum class Phase { free_look,idle_performance,interrupted,attack,attack_recovery };
struct Result {
    float yaw{},offset{},heading{},quality{};
    Phase phase{Phase::free_look};
    bool reference{},reliable{};
    float torso_yaw_offset{};
    bool torso_yaw_valid{};
    bool airborne_attack{};
};
inline std::atomic<bool> enabled{};
class Policy {
    Identity owner_{};
    Quat reference_{0,0,0,1};
    Quat settled_ref_{0,0,0,1};
    Quat prev_body_{0,0,0,1};
    double tick_{},release_tick_{},calm_since_{},implicit_return_since_{};
    float last_heading_{},heading_{},offset_{},velocity_{},release_offset_{},recovery_offset_{},last_chest_yaw_{},pre_attack_chest_yaw_{};
    int index_{};
    bool reference_valid_{},settled_valid_{},prev_body_valid_{},last_chest_yaw_valid_{},pre_attack_chest_valid_{},implicit_idle_{},reliable_{true},catching_up_{};
    Phase phase_{Phase::free_look};
    void release(double now){
        phase_=Phase::interrupted;release_tick_=now;release_offset_=std::remainder(offset_,360.0f);
        implicit_idle_=false;implicit_return_since_=0;
    }
    static std::pair<float,float> relative_twist(const Quat& current,const Quat& base){
        const auto delta=wuwa_head_rotation::multiply(current,wuwa_head_rotation::inverse(base));
        const auto f=wuwa_head_rotation::rotate(delta,{1,0,0}),r=wuwa_head_rotation::rotate(delta,{0,1,0});
        const float x=f[0]+r[1],y=f[1]-r[0];
        return {std::atan2(y,x)*57.29577951308232f,std::hypot(x,y)*.5f};
    }
public:
    void reset(){*this=Policy{};}
    Result update(const Identity& owner,const Quat& root,const Quat& chest,bool pose_valid,
        const wuwa_action_signals::Sample& s,float control_yaw,double now,bool compensate=true){
        return update(owner,root,chest,pose_valid,s,control_yaw,now,compensate,compensate);
    }
    Result update(const Identity& owner,const Quat& root,const Quat& chest,bool pose_valid,
        const wuwa_action_signals::Sample& s,float control_yaw,double now,bool compensate_idle,bool compensate_attack,bool airborne=false){
        if(owner_!=owner||now<tick_){reset();owner_=owner;}
        const bool gap=tick_&&now-tick_>250;
        const float dt=tick_&&!gap?static_cast<float>(now-tick_):0;tick_=now;
        if(gap){
            reliable_=false;catching_up_=true;prev_body_valid_=false;last_chest_yaw_valid_=false;calm_since_=0;implicit_return_since_=0;
            if(!implicit_idle_)settled_valid_=false;
        }
        const bool quiet=s.status==1&&s.skill==0&&s.state_skill==0&&s.position==0&&s.move==1&&
            s.state_stand==1&&s.forward==0&&s.right==0;
        const bool explicit_performing=compensate_idle&&quiet&&s.performance!=0;
        const bool attack_ground=s.status==1&&s.position==0&&(s.move==0||s.move==1||s.move==2||s.move==4||s.move==5);
        const bool ground_locomotion=s.status==1&&s.position==0&&(s.move>=1&&s.move<=7);
        const bool recoverable=(attack_ground&&s.move==1)||airborne;
        const bool reference_pose=ground_locomotion&&!s.performance&&!s.skill&&!s.state_skill;
        const bool in_skill_action=s.status==1&&(attack_ground||airborne)&&(s.skill!=0||s.state_skill!=0);
        const bool attacking=compensate_attack&&in_skill_action;
        Quat body{0,0,0,1};
        if(pose_valid)body=wuwa_head_rotation::multiply(wuwa_head_rotation::inverse(root),chest);
        float rate_dps{};
        if(pose_valid&&prev_body_valid_&&dt>0.0f){
            rate_dps=std::abs(relative_twist(body,prev_body_).first)/(dt*0.001f);
        }
        if(pose_valid&&!reference_valid_&&(attacking||explicit_performing)){reference_=body;reference_valid_=true;}
        float quality{};
        bool attack_transition{};
        if(attacking&&reference_valid_&&pose_valid&&phase_!=Phase::attack){
            if(phase_==Phase::free_look){last_heading_=heading_=offset_=velocity_=0;reliable_=true;catching_up_=false;}
            phase_=Phase::attack;implicit_idle_=false;implicit_return_since_=0;attack_transition=true;
        }
        if(phase_==Phase::attack&&!attacking){
            if(compensate_attack&&recoverable){
                phase_=Phase::attack_recovery;release_tick_=now;
                // Remove complete turns together, retaining the filter error and equivalent visible angle.
                const float turns=offset_-std::remainder(offset_,360.0f);
                offset_-=turns;heading_-=turns;recovery_offset_=offset_;release_offset_=offset_;attack_transition=true;
            }else release(now);
        }
        if(phase_==Phase::attack_recovery&&(!compensate_attack||!recoverable))release(now);
        if(phase_==Phase::idle_performance){
            if(implicit_idle_){
                if(explicit_performing){implicit_idle_=false;index_=s.performance_index;implicit_return_since_=0;}
                else if(!compensate_idle||!quiet){release(now);}
                else if(pose_valid){
                    const auto [rel_ang,rel_q]=relative_twist(body,reference_);
                    if(std::abs(rel_ang)<4.5f&&rel_q>0.96f&&rate_dps<12.0f){
                        if(implicit_return_since_==0)implicit_return_since_=now;
                        else if(now-implicit_return_since_>=500.0){
                            release(now);settled_ref_=body;settled_valid_=true;calm_since_=now;
                        }
                    }else implicit_return_since_=0;
                }
            }else if(!explicit_performing||s.performance_index!=index_){
                release(now);
            }
        }
        // Explicit performances, attacks, and recovery phases can change the resting stance
        // (e.g. sheathing from a sideways combat stance back to neutral); always re-acquire settled_ref_ in free_look.
        if(!quiet||explicit_performing||!compensate_idle||phase_!=Phase::free_look){
            calm_since_=0;
            settled_valid_=false;
            if(!implicit_idle_)implicit_return_since_=0;
        }
        if(phase_==Phase::free_look){
            bool triggered_implicit{};
            if(compensate_idle&&quiet&&!explicit_performing&&pose_valid){
                if(!settled_valid_){
                    if(rate_dps<18.0f){
                        if(calm_since_==0)calm_since_=now;
                        else if(now-calm_since_>=350.0){settled_valid_=true;settled_ref_=body;}
                    }else calm_since_=0;
                }else{
                    const auto [rel_ang,rel_q]=relative_twist(body,settled_ref_);
                    if(std::abs(rel_ang)>=10.0f||rel_q<0.90f){
                        reference_=settled_ref_;reference_valid_=true;
                        phase_=Phase::idle_performance;implicit_idle_=true;implicit_return_since_=0;index_=s.performance_index;
                        last_heading_=heading_=offset_=velocity_=0;reliable_=true;catching_up_=false;
                        triggered_implicit=true;
                    }else if(std::abs(rel_ang)<4.0f&&rel_q>0.97f&&rate_dps<8.0f){
                        settled_ref_=body;
                    }
                }
            }
            // A pre-action pose is valid during ground locomotion too. Its lifetime follows the owner, not input quietness.
            if(!triggered_implicit){
                if(reference_pose&&pose_valid&&(!settled_valid_||std::abs(relative_twist(body,settled_ref_).first)<4.0f)){
                    reference_=body;reference_valid_=true;
                }else if(explicit_performing&&reference_valid_&&pose_valid){
                    phase_=Phase::idle_performance;implicit_idle_=false;index_=s.performance_index;
                    last_heading_=heading_=offset_=velocity_=0;reliable_=true;catching_up_=false;
                }
            }
        }
        if(pose_valid){prev_body_=body;prev_body_valid_=true;}else prev_body_valid_=false;
        const bool tracking=phase_==Phase::idle_performance||phase_==Phase::attack||phase_==Phase::attack_recovery;
        if(tracking&&pose_valid){
            // Remove Actor rotation and the skeleton's bind orientation before extracting twist.
            const auto [angle,q_val]=relative_twist(body,reference_);
            quality=q_val;
            // Both horizontal axes survive a 90-degree recline; smooth response avoids freeze-and-jump stutter on fast turns.
            if(quality<0.10f){reliable_=false;velocity_*=0.5f;}
            else{
                reliable_=true;
                heading_+=std::remainder(angle-last_heading_,360.0f);last_heading_=angle;
                auto& filtered=phase_==Phase::attack_recovery?recovery_offset_:offset_;
                const float step_dt=attack_transition?0:dt;
                const float step_s=step_dt*0.001f;
                if(step_s>0.0f&&step_s<0.25f){
                    const float q_scale=std::clamp((quality-0.10f)/0.18f,0.35f,1.0f);
                    const float omega=(2.0f/0.038f)*q_scale;
                    const float decay=std::exp(-omega*step_s);
                    const float err=filtered-heading_;
                    const float j=(velocity_+omega*err)*step_s;
                    filtered=heading_+(err+j)*decay;
                    velocity_=(velocity_-omega*j)*decay;
                }
            }
        }else if(tracking){reliable_=false;catching_up_=true;}
        if(phase_==Phase::attack_recovery){
            const float duration=350.0f+std::abs(release_offset_)*2.0f;
            const float t=std::clamp(static_cast<float>(now-release_tick_)/duration,0.0f,1.0f);
            offset_=recovery_offset_*(1-t*t*(3-2*t));
            if(t==1){phase_=Phase::free_look;offset_=heading_=0;}
        }
        if(phase_==Phase::interrupted){
            // Render-only handoff: preserve the first frame, then return without writing gameplay look/facing.
            const float duration=350.0f+std::abs(release_offset_)*2.0f;
            const float t=std::clamp(static_cast<float>(now-release_tick_)/duration,0.0f,1.0f);
            offset_=release_offset_*(1-t*t*(3-2*t));
            if(t==1){phase_=Phase::free_look;offset_=heading_=0;}
        }
        float torso_yaw_offset{};bool torso_yaw_valid{};
        if(pose_valid){
            // In UE skeleton component space (mesh_rot = root_world - 90 deg around Z),
            // chest bone local -Y points forward out of the chest, while actor +X/+Y map to mesh +Y/-X.
            const auto chest_fwd=wuwa_head_rotation::rotate(body,{0.0f,-1.0f,0.0f});
            if(std::hypot(chest_fwd[0],chest_fwd[1])>=0.5f){
                last_chest_yaw_=std::atan2(-chest_fwd[0],chest_fwd[1])*57.29577951308232f;
                last_chest_yaw_valid_=true;
            }
        }
        // When attack compensation is turned off, freeze the torso observation cone at the
        // pre-attack chest yaw during active skills so rapid weapon swings never drag the camera,
        // while keeping the 180-degree front observation limit intact.
        if(!in_skill_action){
            pre_attack_chest_valid_=last_chest_yaw_valid_;
            pre_attack_chest_yaw_=last_chest_yaw_;
        }else if(!compensate_attack&&!pre_attack_chest_valid_&&last_chest_yaw_valid_){
            pre_attack_chest_valid_=true;
            pre_attack_chest_yaw_=last_chest_yaw_;
        }
        const bool use_frozen_chest=in_skill_action&&!compensate_attack&&pre_attack_chest_valid_;
        if(use_frozen_chest||last_chest_yaw_valid_){
            const float chest_yaw=use_frozen_chest?pre_attack_chest_yaw_:last_chest_yaw_;
            torso_yaw_offset=std::remainder(chest_yaw-offset_,360.0f);
            torso_yaw_valid=true;
        }
        return {offset_==0?control_yaw:std::remainder(control_yaw+offset_,360.0f),offset_,heading_,quality,phase_,reference_valid_,reliable_,torso_yaw_offset,torso_yaw_valid,
            airborne&&compensate_attack&&(phase_==Phase::attack||phase_==Phase::attack_recovery)};
    }
};
}
