#pragma once
#include "BodyMoveEvidence.hpp"
#include "BodyMovePolicy.hpp"
#include "NativeGameplayGuard.hpp"

namespace wuwa_body_arbitration {
class Controller {
    mutable std::mutex mutex_;wuwa_body_move_policy::Policy policy_;
    wuwa_body_evidence::Target owner_;
    uint64_t calls_{},adjusted_{},held_{},rebased_{},handoffs_{};float last_target_{};
    const char* reason_{"WAITING_FOR_VERIFIED_ROOT_CALL"};
public:
    static bool known(const wuwa_body_move::Event& event,uintptr_t base){
        const auto caller=event.caller>=base?event.caller-base:0;
        if(event.stack[0]!=caller)return false;
        if(caller==0x4ffe175)return (event.stack[1]==0x4d9a602&&event.stack[2]==0x53cf1a8&&event.stack[3]==0x545ec23)||
            (event.stack[1]==0x4d92335&&event.stack[2]==0x21e0d78);
        if(caller==0x500a6ed)return event.stack[1]==0x4fe3cfc&&event.stack[2]==0x4d91a77;
        if(caller!=0x4fcf80a)return false;
        if(event.stack[1]==0x4f61222&&event.stack[2]==0x4f4986e)return true;
        // Ordinary movement submits the current rotation alongside displacement.
        // A new rotating path is handed back to the engine rather than guessed.
        float before{},requested{};
        return wuwa_body_move_policy::yaw(event.before,before)&&wuwa_body_move_policy::yaw(event.requested,requested)&&
            std::abs(std::remainder(requested-before,360.0f))<=0.02f;
    }
    bool choose(const wuwa_body_move::Event& event,const wuwa_body_evidence::Target& target,
                const wuwa_body_input::Input& input,wuwa_body_move_policy::Quaternion& rotation,
                bool manual_look=false,wuwa_anchor::Reader reader=&wuwa_anchor::copy){
        std::scoped_lock lock(mutex_);++calls_;
        if(!target||event.root!=target.root||event.generation!=target.generation){policy_.handoff();++handoffs_;return false;}
        if(owner_&&owner_!=target)policy_.handoff();owner_=target;
        const auto now=GetTickCount64();const auto anchor=wuwa_anchor::read(target.player,true,reader);
        const auto guard=wuwa_gameplay::read(anchor,target.base,true,reader,true);
        std::array<float,4> live{};std::array<float,3> control{},velocity{};uint16_t mode{};
        uintptr_t movement{},updated{},root_type{},movement_type{};
        if(anchor.pawn!=target.pawn||anchor.root!=target.root||anchor.controller!=target.controller||
           !reader(target.pawn+0x318,&movement,sizeof(movement))||movement!=target.movement||
           !reader(target.movement+0xc0,&updated,sizeof(updated))||updated!=target.root||
           !reader(target.root,&root_type,sizeof(root_type))||root_type!=target.root_type||
           !reader(target.movement,&movement_type,sizeof(movement_type))||movement_type!=target.movement_type||
           !reader(target.root+0x1e0,&live,sizeof(live))||!reader(target.controller+0x320,&control,sizeof(control))||
           !reader(target.movement+wuwa_moving_body::velocity_offset(),&velocity,sizeof(velocity))||!reader(target.movement+0x188,&mode,sizeof(mode))){
            policy_.handoff();reason_="ROOT_OR_INPUT_IDENTITY_CHANGED";++handoffs_;return false;
        }
        float live_yaw{},requested_yaw{};
        if(!wuwa_body_move_policy::yaw(live,live_yaw)||!wuwa_body_move_policy::yaw(event.requested,requested_yaw)||
           1-2*(live[0]*live[0]+live[1]*live[1])<0.94f||
           1-2*(event.requested[0]*event.requested[0]+event.requested[1]*event.requested[1])<0.94f){
            policy_.handoff();reason_="TILTED_ACTION_OR_INVALID_QUATERNION";++handoffs_;return false;
        }
        auto intent=input.snapshot(now);intent.look=manual_look;
        const auto decision=policy_.update(live_yaw,control[1],velocity[0],velocity[1],intent,target.generation,now,
                                           guard.allowed,known(event,target.base),(mode&255)==1);
        reason_=decision.reason;last_target_=decision.yaw;held_+=decision.held;rebased_+=decision.rebased;
        if(!decision.apply)return false;
        if(!wuwa_body_move_policy::replace_yaw(event.requested,decision.yaw,rotation)){
            policy_.handoff();reason_="NATIVE_QUATERNION_REPLACEMENT_REJECTED";++handoffs_;return false;
        }
        const auto final_intent=input.snapshot(GetTickCount64());
        if(final_intent.epoch!=intent.epoch||final_intent.action_revision!=intent.action_revision||final_intent.action){
            policy_.handoff();reason_="ACTION_CHANGED_BEFORE_NATIVE_SUBMISSION";++handoffs_;return false;
        }
        ++adjusted_;return true;
    }
    void cancel(){std::scoped_lock lock(mutex_);policy_.handoff();}
    void report(std::ostream& out)const{
        std::scoped_lock lock(mutex_);out<<"{\"calls\":"<<calls_<<",\"adjusted\":"<<adjusted_<<",\"held\":"<<held_
            <<",\"rebased\":"<<rebased_<<",\"handoffs\":"<<handoffs_<<",\"target\":"<<last_target_
            <<",\"reason\":\""<<reason_<<"\",\"position_or_input_written\":false}";
    }
};
}
