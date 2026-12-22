#pragma once
#include "NativeViewpoint.hpp"
#include "HeadRotation.hpp"

namespace wuwa_transition {
using Vec=wuwa_eye::Vec;
using Quat=wuwa_head_rotation::Quat;
inline constexpr uint64_t duration_ms=350;
struct Identity {uintptr_t player{},pawn{},root{};bool operator==(const Identity&)const=default;};
struct Frame {wuwa_native::Pose pose{};float fov{},progress{1};bool blending{},from_first{};};
class Blend {
    Identity identity_{};
    Vec last_local_{},from_local_{};
    Quat last_rotation_{0,0,0,1},from_rotation_{0,0,0,1};
    float last_fov_offset_{},from_fov_offset_{};
    uint64_t tick_{},started_{},generation_{};
    int key_{},from_mode_{},mode_{};
    int committed_key_{};uint64_t committed_generation_{};bool committed_selection_{};
    bool ready_{},active_{},first_path_{};
    Quat frame_{0,0,0,1};
    Vec local(const wuwa_native::Pose& pose,const Vec& pivot)const{
        return wuwa_head_rotation::rotate(wuwa_head_rotation::inverse(frame_),
            {pose.location[0]-pivot[0],pose.location[1]-pivot[1],pose.location[2]-pivot[2]});
    }
    Vec world(const Vec& point,const Vec& pivot)const{
        const auto delta=wuwa_head_rotation::rotate(frame_,point);
        return {pivot[0]+delta[0],pivot[1]+delta[1],pivot[2]+delta[2]};
    }
    static Quat offset(const wuwa_native::Pose& pose,const wuwa_native::Pose& stock){
        return wuwa_head_rotation::multiply(wuwa_head_rotation::inverse(wuwa_head_rotation::quaternion(
            {stock.rotation[0],stock.rotation[1],stock.rotation[2]})),
            wuwa_head_rotation::quaternion({pose.rotation[0],pose.rotation[1],pose.rotation[2]}));
    }
public:
    void reset(bool forget_selection=false){ready_=active_=first_path_=false;tick_=started_=0;if(forget_selection)committed_selection_=false;}
    void fail_selection(){ready_=active_=first_path_=false;tick_=started_=0;if(key_||generation_){committed_key_=key_;committed_generation_=generation_;committed_selection_=true;}}
    Vec previous_point(const Vec& pivot)const{return world(last_local_,pivot);}
    bool returning(Identity identity,uint64_t now)const{
        return ready_&&identity==identity_&&now>=tick_&&now-tick_<=250&&(mode_!=0||active_);
    }
    Frame propose(Identity identity,int mode,bool right,uint64_t generation,const Vec& pivot,
                  const wuwa_native::ViewHeader& stock,const wuwa_native::Pose& target,float fov,
                  uint64_t now,uint64_t duration=duration_ms,int composition=0,bool center=false,
                  const Quat* gravity_heading=nullptr){
        frame_=gravity_heading?*gravity_heading:wuwa_head_rotation::quaternion({0,stock.pose.rotation[1],0});
        const bool shoulder=mode==4||mode==5;
        const int key=(mode*3+(shoulder?composition:0))*3+(shoulder?(center?1:right?2:0):0);
        const bool continuous=ready_&&identity==identity_&&now>=tick_&&now-tick_<=250;
        const bool reacquiring=!continuous&&committed_selection_&&key==committed_key_&&generation==committed_generation_;
        if(!continuous){
            reset();identity_=identity;mode_=from_mode_=0;key_=0;
            last_local_=local(stock.pose,pivot);last_rotation_={0,0,0,1};last_fov_offset_=0;
        }
        if(!continuous||key!=key_||generation!=generation_){
            first_path_=mode_==3||mode==3||(active_&&first_path_);
            from_local_=last_local_;from_rotation_=last_rotation_;from_fov_offset_=last_fov_offset_;
            from_mode_=mode_;started_=now;active_=duration>0&&!reacquiring;key_=key;mode_=mode;generation_=generation;
        }
        const float t=duration?std::clamp(float(now-started_)/float(duration),0.0f,1.0f):1.0f;
        const float amount=t*t*t*(t*(t*6.0f-15.0f)+10.0f);
        Frame out{target,fov,t,active_&&t<1,first_path_};
        if(!out.blending){active_=false;return out;}
        auto point=local(target,pivot);
        for(size_t i=0;i<3;++i)point[i]=from_local_[i]+(point[i]-from_local_[i])*amount;
        // Keep the requested path monotonic; the pipeline resolves current body/world clearance.
        const auto position=world(point,pivot);
        std::copy(position.begin(),position.end(),out.pose.location);
        const auto rotation=wuwa_head_rotation::multiply(wuwa_head_rotation::quaternion(
            {stock.pose.rotation[0],stock.pose.rotation[1],stock.pose.rotation[2]}),
            wuwa_head_rotation::blend(from_rotation_,offset(target,stock.pose),amount));
        const auto angles=wuwa_head_rotation::angles(rotation,stock.pose.rotation[1]);
        std::copy(angles.begin(),angles.end(),out.pose.rotation);
        out.fov=stock.fov+from_fov_offset_+(fov-stock.fov-from_fov_offset_)*amount;
        return out;
    }
    void commit(const Frame& frame,const Vec& pivot,const wuwa_native::ViewHeader& stock,uint64_t now){
        if(!frame.blending)active_=false;
        last_local_=local(frame.pose,pivot);
        last_rotation_=offset(frame.pose,stock.pose);last_fov_offset_=frame.fov-stock.fov;
        tick_=now;ready_=true;committed_key_=key_;committed_generation_=generation_;committed_selection_=true;
    }
};
}
