#pragma once
#include <algorithm>
#include <cmath>

namespace wuwa_shoulder_view {
// Initial composition tuning, independent of the accepted first-person limits.
inline constexpr float look_up=55.0f,look_down=70.0f;
inline float height_offset(int preset){return preset==2?-18.0f:preset==1?18.0f:0.0f;}
inline float camera_height(int height_tenths_cm,float eye_height){return eye_height-19.0f+std::clamp(height_tenths_cm,-250,250)/10.0f;}
inline float pitch(float value){return std::clamp(std::remainder(value,360.0f),-look_down,look_up);}
inline float lateral(float distance,float fov,float requested,bool centered){
    if(centered)return 0;
    // The slider controls a fraction of the horizontal half-frame.
    const float half_width=std::max(0.0f,distance)*std::tan(std::clamp(fov,50.0f,120.0f)*.00872664626f);
    return half_width*(std::clamp(requested,0.0f,60.0f)/60.0f);
}
inline float pivot_height(const float* eye,const float* rotation,const float* root){
    const float height=eye[2]-root[2],p=std::remainder(rotation[0],360.0f),yaw=rotation[1]*0.017453292519943295f;
    if(!std::isfinite(p)||std::abs(p)>85.01f)return height;
    const float back=-((eye[0]-root[0])*std::cos(yaw)+(eye[1]-root[1])*std::sin(yaw));
    const float neutral=height+back*std::tan(p*0.017453292519943295f);
    return back>=0&&std::isfinite(neutral)&&std::abs(neutral)<=1000?neutral:height;
}
}
