#pragma once
#include <string>
#include <string_view>

namespace wuwa_body_facing_script {
inline constexpr std::string_view input_sha256="42f125adac26a26a24eddd9ccad0f1f7ff2264eacd0a2c86d64eec27deb9eb29";
inline constexpr std::string_view input_prefix=R"WUWA(this.__wuwaFacingWord=0;this.__wuwaFacingFrame=Time_1.Time.Frame;if(this.Hte?.IsMyRoleAndCtrlByMe()&&this.Hte.IsMoveAutonomousProxy){var wuwaFacingAllowed=!this.k_y()&&!this.Hxp&&!this.t6c&&!this.tRr?.CurrentSkill&&!this.Gce?.LockedRotation&&this.mBe?.Valid&&this.mBe.PositionState===CharacterUnifiedStateTypes_1.ECharPositionState.Ground&&this.mBe.DirectionState!==CharacterUnifiedStateTypes_1.ECharDirectionState.AimDirection&&this.mBe.DirectionState!==CharacterUnifiedStateTypes_1.ECharDirectionState.LockDirection;this.__wuwaFacingWord=UE.KismetSystemLibrary.GetConsoleVariableIntValue("WuWaCamera.BodyFacing|"+UE.KismetSystemLibrary.GetObjectName(this.Hte.Actor)+"|"+(wuwaFacingAllowed?1:0));if(wuwaFacingAllowed&&(this.__wuwaFacingWord&131072))this.Hte.SetInputFacing(this.Hte.ActorForwardProxy);})WUWA";
inline constexpr std::string_view facing_prefix=R"WUWA(if(this.__wuwaFacingFrame===Time_1.Time.Frame&&(this.__wuwaFacingWord&65536)&&!this.k_y()&&!this.Hxp&&!this.t6c&&!this.tRr?.CurrentSkill&&!this.Gce?.LockedRotation){var wuwaFacingRadians=((this.__wuwaFacingWord&65535)*0.01-180)*Math.PI/180;this.cz.Set(Math.cos(wuwaFacingRadians),Math.sin(wuwaFacingRadians),0);this.Hte.SetInputFacing(this.cz,t);return;})WUWA";

inline bool insert_once(std::string& source,std::string_view marker,std::string_view prefix){
    const auto at=source.find(marker);
    if(at==std::string::npos||source.find(marker,at+marker.size())!=std::string::npos)return false;
    source.insert(at+marker.size(),prefix);return true;
}
inline bool patch(std::string_view original,std::string& result){
    result.assign(original);
    if(original.find("__wuwaFacingWord")!=std::string_view::npos||
       !insert_once(result,"i8r(t){",input_prefix)||!insert_once(result,"Q8r(t=!0){",facing_prefix)){
        result.clear();return false;
    }
    return true;
}
}
