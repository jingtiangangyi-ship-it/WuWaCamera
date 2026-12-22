#pragma once
#include "NativeActionState.hpp"
#include "NativeBoneNames.hpp"
#include "SprintLowering.hpp"

namespace wuwa_native_sprint {
inline constexpr uintptr_t instance_type_rva=0x7803598;
inline constexpr uintptr_t field_offset=0xc3e;
inline constexpr std::array<unsigned char,8> setter_bytes{0xc6,0x81,0x3e,0x0c,0,0,1,0xc3};
inline uintptr_t current_field_offset(){return wuwa_client::update40()?0xc72:wuwa_client::update38()?0xc52:field_offset;}
inline std::array<unsigned char,8> current_setter_bytes(){auto value=setter_bytes;value[2]=static_cast<unsigned char>(current_field_offset()&0xff);return value;}
inline constexpr std::array<uintptr_t,4> type_functions{0x16e2d30,0x9fe9e0,0x34099d0,0xa00640};
struct Observation {
    uint64_t tick{};
    uintptr_t actor{},mesh{},instance{},type{},object_class{};
    unsigned raw{},kind{},stage{};
};
class Source {
    wuwa_anchor::Reader reader_;
    uintptr_t verified_base_{};
    std::array<Observation,128> changes_{};
    std::array<uint64_t,8> stages_{};
    uint64_t reads_{},failures_{},sprint_frames_{},count_{};
    Observation last_{};
    bool profile(uintptr_t base){
        if(base==verified_base_)return true;
        std::array<unsigned char,8> code{};
        std::array<uintptr_t,4> methods{};
        uintptr_t name{},setter{};
        using wuwa_anchor::field;
        using wuwa_client::rva;
        if(!reader_(base+rva(0x17aaa30),code.data(),code.size())||code!=current_setter_bytes()||
           !field(reader_,base+rva(0x7824400),0,name)||name!=base+rva(0x7826788)||
           !field(reader_,base+rva(0x7824400),0x30,setter)||setter!=base+rva(0x17aaa30)||
           !reader_(base+rva(instance_type_rva),methods.data(),sizeof(methods)))return false;
        for(size_t i=0;i<methods.size();++i)if(methods[i]!=base+rva(type_functions[i]))return false;
        verified_base_=base;return true;
    }
public:
    explicit Source(wuwa_anchor::Reader reader=&wuwa_anchor::copy):reader_(reader){}
    wuwa_sprint::State read(const wuwa_anchor::Snapshot& anchor,uintptr_t mesh,uintptr_t base,
                            wuwa_action_anchor::Kind kind,uint64_t now){
        ++reads_;Observation out;out.tick=now;out.actor=anchor.pawn;out.mesh=mesh;out.kind=static_cast<unsigned>(kind);
        auto finish=[&](unsigned stage){
            out.stage=stage;++stages_[stage];failures_+=stage!=0;
            const bool sprint=stage==0&&kind==wuwa_action_anchor::Kind::ground&&out.raw==1;
            sprint_frames_+=sprint;
            if(!count_||out.actor!=last_.actor||out.mesh!=last_.mesh||out.instance!=last_.instance||
               out.object_class!=last_.object_class||out.raw!=last_.raw||out.kind!=last_.kind||out.stage!=last_.stage)
                changes_[count_++%changes_.size()]=out;
            last_=out;return wuwa_sprint::State{stage==0,sprint};
        };
        if(!profile(base))return finish(1);
        using wuwa_anchor::field;
        uintptr_t linked{},root{},mesh_type{},again{},final_mesh{},final_root{},final_type{},final_class{};
        unsigned char value{},final_value{};
        if(!anchor.actor_readable||!field(reader_,anchor.pawn,0x310,linked)||linked!=mesh||
           !field(reader_,anchor.pawn,0x1a0,root)||root!=anchor.root)return finish(2);
        if(!field(reader_,mesh,0,mesh_type)||mesh_type!=base+wuwa_client::rva(wuwa_bone_names::observed_mesh_vtable_rva))return finish(3);
        if(!field(reader_,mesh,wuwa_client::update40()?0x960:0x910,out.instance)||!wuwa_anchor::object_pointer(out.instance))return finish(4);
        // Bind to the native type observed on three character instances. Object +0x20 is not an ownership pointer in this client.
        if(!field(reader_,out.instance,0,out.type)||out.type!=base+wuwa_client::rva(instance_type_rva)||
           !field(reader_,out.instance,0x10,out.object_class)||!wuwa_anchor::object_pointer(out.object_class))return finish(5);
        if(!field(reader_,out.instance,current_field_offset(),value)||value>1)return finish(6);
        if(!field(reader_,mesh,wuwa_client::update40()?0x960:0x910,again)||again!=out.instance||
           !field(reader_,anchor.pawn,0x310,final_mesh)||final_mesh!=mesh||
           !field(reader_,anchor.pawn,0x1a0,final_root)||final_root!=root||
           !field(reader_,out.instance,0,final_type)||final_type!=out.type||
           !field(reader_,out.instance,0x10,final_class)||final_class!=out.object_class||
           !field(reader_,out.instance,current_field_offset(),final_value)||final_value!=value)return finish(7);
        out.raw=value;return finish(0);
    }
    void report(std::ostream& file)const{
        file<<"\"sprint_profile_verified\":"<<(verified_base_?"true":"false")
            <<",\"sprint_visual_state_verified\":false,\"sprint_state_reads\":"<<reads_<<",\"sprint_state_failures\":"<<failures_
            <<",\"sprint_state_active_frames\":"<<sprint_frames_<<",\"sprint_field_offset\":"<<current_field_offset()
            <<",\"sprint_state_stage_counts\":[";
        for(size_t i=0;i<stages_.size();++i){if(i)file<<',';file<<stages_[i];}
        file<<"],\"sprint_state_stage_labels\":[\"SUCCESS\",\"PROFILE\",\"PAWN_MESH_ROOT\",\"MESH_TYPE\",\"ANIM_INSTANCE\",\"INSTANCE_TYPE_CLASS\",\"BOOL_VALUE\",\"RECHECK\"],\"sprint_state_change_count\":"<<count_<<",\"sprint_state_changes\":[";
        const auto size=std::min<uint64_t>(count_,changes_.size());
        for(uint64_t i=0;i<size;++i){if(i)file<<',';const auto& e=changes_[(count_-size+i)%changes_.size()];
            file<<"{\"tick\":"<<e.tick<<",\"actor\":"<<e.actor<<",\"mesh\":"<<e.mesh<<",\"instance\":"<<e.instance
                <<",\"type\":"<<e.type<<",\"class\":"<<e.object_class<<",\"raw\":"<<e.raw<<",\"kind\":"<<e.kind<<",\"stage\":"<<e.stage<<'}';}
        file<<"],";
    }
};
}
