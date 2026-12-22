#pragma once
namespace wuwa_shoulder_action {
enum class Mode {scenic,travel,sprint,observe,combat,air,climb,swim,glide,vehicle,rail,floating,script};
inline const char* name(Mode mode){
    constexpr const char* names[]{"SCENIC","TRAVEL","SPRINT","OBSERVE","COMBAT","AIR","CLIMB","SWIM","GLIDE","VEHICLE","RAIL","FLOATING","SCRIPT"};
    return names[static_cast<unsigned>(mode)];
}
inline Mode classify(const Input& in,bool fighting,bool observing,bool sprinting){
    if(force_native_camera(in))return Mode::script;
    if(wuwa_soaring_camera::matches(in.position,in.move,in.vehicle_type,in.motor_sub_state))return Mode::glide;
    if((in.flags&8)||in.position==5)return Mode::vehicle;
    if(in.position==1)return Mode::climb;
    if(in.position==3)return Mode::swim;
    if(in.position==4||in.position==6)return Mode::rail;
    if(in.position==7)return Mode::floating;
    if(in.position==2)return Mode::air;
    if(observing)return Mode::observe;
    if(fighting)return Mode::combat;
    if(sprinting)return Mode::sprint;
    if(in.move==4||in.move==6)return Mode::travel;
    return Mode::scenic;
}
inline float projected_extent(const Vec& extent,const Vec& axis){
    return std::abs(extent[0]*axis[0])+std::abs(extent[1]*axis[1])+std::abs(extent[2]*axis[2]);
}
// Evaluate the actual world AABB corners in this frame's gravity and camera basis.
inline float framing_distance(const Vec& center,const Vec& extent,const Vec& pivot,const Vec& focus,
    const wuwa_head_rotation::Quat& inverse,const Vec& forward,const Vec& right,const Vec& up,float tan_x,float tan_y){
    float required{};
    for(int corner=0;corner<8;++corner){
        Vec point{};for(size_t i=0;i<3;++i)point[i]=center[i]+((corner&(1<<i))?extent[i]:-extent[i])-pivot[i];
        point=wuwa_head_rotation::rotate(inverse,point);for(size_t i=0;i<3;++i)point[i]-=focus[i];
        required=std::max(required,std::max(std::abs(dot(point,right))/(tan_x*.78f),std::abs(dot(point,up))/(tan_y*.72f))-dot(point,forward));
    }
    return required;
}
}
