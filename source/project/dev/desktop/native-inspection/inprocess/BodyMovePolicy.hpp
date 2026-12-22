#pragma once
#include "BodyMoveInput.hpp"
#include <cmath>
#include <cstdint>

namespace wuwa_body_move_policy {
struct Decision {float yaw{};bool apply{},held{},rebased{};const char* reason{"NATIVE_ROTATION_PASSTHROUGH"};};
class Policy {
    uint64_t generation_{},epoch_{},action_{},movement_{},tick_{};
    float yaw_{},control_{};bool ready_{},held_{},recovering_{},back_down_{},side_pending_{};
public:
    void reset(){*this=Policy{};}
    void handoff(){held_=false;side_pending_=false;recovering_=true;ready_=false;}
    void accept_idle_yaw(float yaw){if(held_&&std::isfinite(yaw))yaw_=std::remainder(yaw,360.0f);}
    Decision update(float live,float control,float vx,float vy,const wuwa_body_input::Frame& input,
                    uint64_t generation,uint64_t now,bool allowed,bool known_path,bool ground,bool camera_relative=false){
        Decision out;out.yaw=live;
        const bool finite=std::isfinite(live)&&std::isfinite(control)&&std::isfinite(vx)&&std::isfinite(vy);
        const bool identity=ready_&&generation==generation_&&input.epoch==epoch_&&now>=tick_&&now-tick_<=100;
        if(!identity){held_=false;side_pending_=false;if(ready_)recovering_=true;}
        const bool action_changed=ready_&&input.action_revision!=action_;
        if(!finite||!allowed||!input.valid||!ground||!known_path||input.action||action_changed){
            handoff();out.reason=!ground?"NATIVE_ACTION_MODE_OWNS_YAW":!known_path?"UNRECOGNIZED_WRITER_OWNS_YAW":"INPUT_OR_ACTION_OWNS_YAW";
            back_down_=input.backward&&!input.forward;
            generation_=generation;epoch_=input.epoch;action_=input.action_revision;movement_=input.movement_revision;tick_=now;
            return out;
        }
        const bool manual=input.forward||input.backward||input.left||input.right;
        const bool back=input.backward&&!input.forward;
        const float radians=control*0.017453292519943295f;
        const float backwards=-(vx*std::cos(radians)+vy*std::sin(radians));
        const bool reverse=back&&(held_||backwards>2.0f);
        const float control_delta=identity?std::remainder(control-control_,360.0f):0;
        if(camera_relative&&manual){
            // Use the current input frame, including a stationary start or an immediate reversal.
            // A collision or a stopping animation can leave velocity pointing the wrong way.
            // Only the view-turn completion callback may advance the held heading.
            if(!held_)yaw_=live;
            held_=true;side_pending_=false;recovering_=false;
            out.yaw=yaw_;out.apply=true;out.reason="CAMERA_RELATIVE_MOVE";
        }else if(reverse){
            side_pending_=false;
            if(!held_||!back_down_){
                yaw_=recovering_?live:std::remainder(control,360.0f);
                out.rebased=recovering_;recovering_=false;
            }else yaw_=std::remainder(yaw_+control_delta,360.0f);
            held_=true;out.yaw=yaw_;out.apply=true;out.reason=out.rebased?"BACKPEDAL_REBASED_TO_ACTION_POSE":"BACKPEDAL_SINGLE_SUBMISSION_YAW";
        }else if(!manual&&(held_||side_pending_)){
            // Retain the last accepted target, never the next writer's changed pose.
            const bool side_stop=side_pending_;held_=true;side_pending_=false;
            out.yaw=yaw_;out.apply=true;
            out.reason=camera_relative?"CAMERA_RELATIVE_STOP":side_stop?"SIDE_STOP_ACCEPTED_YAW_HELD":"BACKPEDAL_STOP_ACCEPTED_YAW_HELD";
        }else{
            held_=false;
            if(recovering_){out.rebased=true;out.reason="ACTION_RETURN_CURRENT_POSE_NO_OLD_TARGET";}
            else if(manual&&input.look&&identity&&std::hypot(vx,vy)>2&&std::abs(control_delta)>0.00001f){
                out.yaw=std::remainder(live+control_delta,360.0f);out.apply=true;out.reason="MOVING_FRESH_LOOK_RELATIVE_YAW";
            }
            side_pending_=!input.forward&&!input.backward&&(input.left!=input.right);
            if(side_pending_)yaw_=std::remainder(out.apply?out.yaw:live,360.0f);
            recovering_=false;
        }
        out.held=held_;control_=control;generation_=generation;epoch_=input.epoch;
        back_down_=back;
        action_=input.action_revision;movement_=input.movement_revision;tick_=now;ready_=true;
        return out;
    }
};
using Quaternion=std::array<float,4>;
inline bool yaw(const Quaternion& q,float& value){
    double norm{};for(const auto component:q){if(!std::isfinite(component))return false;norm+=double(component)*component;}
    if(std::abs(norm-1)>0.01)return false;
    const auto x=q[0],y=q[1],z=q[2],w=q[3];
    value=static_cast<float>(std::atan2(2.0*(w*z+x*y),1.0-2.0*(y*y+z*z))*57.29577951308232);return std::isfinite(value);
}
inline bool replace_yaw(const Quaternion& source,float desired,Quaternion& result){
    float current{};if(!std::isfinite(desired)||!yaw(source,current))return false;
    const auto half=std::remainder(desired-current,360.0f)*0.008726646259971648f;
    const float s=std::sin(half),c=std::cos(half);
    result={c*source[0]-s*source[1],s*source[0]+c*source[1],c*source[2]+s*source[3],c*source[3]-s*source[2]};
    float checked{};return yaw(result,checked)&&std::abs(std::remainder(checked-desired,360.0f))<=0.05f;
}
}
