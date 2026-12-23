#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "NativeAnchorReader.hpp"
#include "ActionAnchorPolicy.hpp"
#include <ostream>

namespace wuwa_action_state {
struct State {
    uintptr_t actor{},component{},type{},updated{},getter{},predicate{};
    uint64_t tick{};
    uint8_t mode{},custom{};
    bool valid{},custom_verified{};
    bool mech_hover()const{return valid&&mode==6&&custom==16;}
    bool mech_flight()const{return valid&&mode==6&&custom==17;}
    wuwa_action_anchor::Kind kind{wuwa_action_anchor::Kind::unknown};
    const char* reason{"ACTION_STATE_NOT_READ"};
};
inline constexpr std::array<unsigned char,8> getter_bytes{0x48,0x8b,0x81,0x18,0x03,0,0,0xc3};
inline constexpr std::array<unsigned char,11> swimming_bytes{0x80,0xb9,0x88,0x01,0,0,0x04,0x0f,0x94,0xc0,0xc3};
inline constexpr uintptr_t observed_movement_type_rva=0x841e8b0;
inline constexpr uintptr_t derived_swimming_rva=0x4f4f030;
inline constexpr std::array<unsigned char,25> derived_swimming_bytes{
    0x80,0xb9,0x88,0x01,0,0,0x04,0x75,0x0d,0x48,0x83,0xb9,0xc0,0,0,0,0,0x74,0x03,0xb0,0x01,0xc3,0x32,0xc0,0xc3};
class Source {
    wuwa_anchor::Reader reader_;
    uintptr_t verified_base_{};
    bool standard_verified_{},derived_verified_{},custom_verified_{};
    std::array<State,32> changes_{};
    uint64_t changes_count_{};
    State last_{};
    bool profile(uintptr_t base,bool derived){
        using wuwa_client::rva;
        if(base!=verified_base_){
            standard_verified_=derived_verified_=custom_verified_=false;
            std::array<unsigned char,8> getter{};
            if(!reader_(base+rva(0x4eda400),getter.data(),getter.size())||getter!=getter_bytes)return false;
            verified_base_=base;
        }
        // Check the actual dispatch target. An unused override cannot veto the active one.
        if(derived&&!derived_verified_){
            std::array<unsigned char,25> bytes{};
            if(!reader_(base+rva(derived_swimming_rva),bytes.data(),bytes.size())||bytes!=derived_swimming_bytes)return false;
            derived_verified_=true;
        }else if(!derived&&!standard_verified_){
            std::array<unsigned char,11> bytes{};
            if(!reader_(base+rva(0x529f0c0),bytes.data(),bytes.size())||bytes!=swimming_bytes)return false;
            standard_verified_=true;
        }
        if(!custom_verified_){
            std::array<uint64_t,4> values{};
            custom_verified_=reader_(base+rva(0x76933b0),values.data(),sizeof(values))&&
                values==std::array<uint64_t,4>{base+rva(0x76934b0),0,base+rva(0x76934d0),1};
        }
        return true;
    }
public:
    uint64_t reads{},failures{},ground_frames{},climb_frames{},swim_frames{},other_frames{};
    explicit Source(wuwa_anchor::Reader reader=&wuwa_anchor::copy):reader_(reader){}
    State read(const wuwa_anchor::Snapshot& anchor,uintptr_t base,uint64_t now,bool mecha=false){
        State out;out.actor=anchor.pawn;out.tick=now;++reads;
        auto finish=[&](const char* reason){out.reason=reason;
            if(!out.valid)++failures;
            if(!changes_count_||out.actor!=last_.actor||out.component!=last_.component||out.valid!=last_.valid||
               out.mode!=last_.mode||(out.mode==6&&out.custom!=last_.custom)||std::strcmp(out.reason,last_.reason)!=0)
                changes_[changes_count_++%changes_.size()]=out;
            last_=out;return out;};
        uintptr_t pawn_type{},final_component{},final_updated{};uint16_t packed{},again{};
        if(!anchor.actor_readable||!wuwa_anchor::field(reader_,anchor.pawn,0x318,out.component)||
           !wuwa_anchor::object_pointer(out.component))return finish("ACTION_MOVEMENT_COMPONENT_UNAVAILABLE");
        using wuwa_client::rva;
        if(!wuwa_anchor::field(reader_,anchor.pawn,0,pawn_type)||
           !wuwa_anchor::field(reader_,pawn_type,0x738,out.getter)||out.getter!=base+rva(0x4eda400)||
           !wuwa_anchor::field(reader_,out.component,0,out.type)||
           !wuwa_anchor::field(reader_,out.type,0x5b8,out.predicate)||
           (out.predicate!=base+rva(0x529f0c0)&&
            !(out.type==base+rva(observed_movement_type_rva)&&out.predicate==base+rva(derived_swimming_rva))))
            return finish("ACTION_ACCESSOR_OR_MOVEMENT_TYPE_UNVERIFIED");
        if(!profile(base,out.predicate==base+rva(derived_swimming_rva)))return finish("ACTION_MOVEMENT_CODE_UNVERIFIED");
        out.custom_verified=custom_verified_;
        if(!wuwa_anchor::field(reader_,out.component,0xc0,out.updated)||out.updated!=anchor.root||
           !wuwa_anchor::field(reader_,out.component,0x188,packed)||
           !wuwa_anchor::field(reader_,anchor.pawn,0x318,final_component)||final_component!=out.component||
           !wuwa_anchor::field(reader_,out.component,0xc0,final_updated)||final_updated!=out.updated||
           !wuwa_anchor::field(reader_,out.component,0x188,again)||again!=packed)
            return finish("ACTION_COMPONENT_OR_MODE_CHANGED_DURING_READ");
        out.mode=static_cast<uint8_t>(packed&255);out.custom=static_cast<uint8_t>(packed>>8);
        if(out.mode==6&&!out.custom_verified)return finish("ACTION_CUSTOM_ENUM_UNVERIFIED");
        // CharacterDivingComponent.IsDivingMode uses MOVE_Custom + 18.
        // Do not broaden the range for unrelated custom movement or mecha.
        const bool diving=out.mode==6&&out.custom==18&&!mecha;
        if(!diving&&(out.mode>7||(out.mode==6&&out.custom>(mecha?17:15))))return finish("ACTION_ENUM_OUT_OF_PROFILE");
        using Kind=wuwa_action_anchor::Kind;out.valid=true;
        if(diving){out.kind=Kind::dive;return finish("DIVING_CUSTOM_18");}
        if(out.mech_hover()||out.mech_flight()){
            out.kind=Kind::other;++other_frames;return finish(out.mech_hover()?"MECHA_HOVER":"MECHA_JET_FLIGHT");
        }
        if(out.mode==1||out.mode==2){out.kind=Kind::ground;++ground_frames;return finish("GROUND_MOVEMENT");}
        if(out.mode==4||(out.mode==6&&out.custom==1)){out.kind=Kind::swim;++swim_frames;return finish("SWIMMING_ENUM_MAPPING");}
        if(out.mode==6&&out.custom==0){out.kind=Kind::climb;++climb_frames;return finish("CLIMBING_CUSTOM_ENUM_MAPPING");}
        out.kind=Kind::other;++other_frames;return finish("OTHER_MOVEMENT_CURRENT_HEAD");
    }
    void report(std::ostream& file)const{
        file<<"\"action_state_reads\":"<<reads<<",\"action_state_failures\":"<<failures
            <<",\"action_ground_frames\":"<<ground_frames<<",\"action_climb_frames\":"<<climb_frames
            <<",\"action_swim_frames\":"<<swim_frames<<",\"action_other_frames\":"<<other_frames
            <<",\"action_profile_verified\":"<<((standard_verified_||derived_verified_)?"true":"false")
            <<",\"action_custom_verified\":"<<(custom_verified_?"true":"false")
            <<",\"action_visual_state_verified\":false,\"action_state_change_count\":"<<changes_count_<<",\"action_state_changes\":[";
        const auto count=std::min<uint64_t>(changes_count_,changes_.size());
        for(uint64_t i=0;i<count;++i){if(i)file<<',';const auto& s=changes_[(changes_count_-count+i)%changes_.size()];
            file<<"{\"tick\":"<<s.tick<<",\"actor\":"<<s.actor<<",\"component\":"<<s.component<<",\"type\":"<<s.type
                <<",\"getter\":"<<s.getter<<",\"predicate\":"<<s.predicate<<",\"updated\":"<<s.updated
                <<",\"mode\":"<<static_cast<unsigned>(s.mode)<<",\"custom\":"<<static_cast<unsigned>(s.custom)
                <<",\"valid\":"<<(s.valid?"true":"false")<<",\"reason\":\""<<s.reason<<"\"}";
        }
        file<<"],";
    }
};
}
