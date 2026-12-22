#pragma once
#include "NativeAnchorReader.hpp"
#include "NativeBoneNames.hpp"
#include <mutex>
namespace wuwa_form_mesh {
enum class Kind { normal,fox,mech };
inline constexpr char suizhe_asset[]="MB1SuiZheMd00501";
inline constexpr float suizhe_pose_limit=1200.0f;
// Radius about Bip001Head from the helmet and face sections of the mounted LOD0.
inline constexpr float suizhe_head_radius=162.0f;
struct View {uintptr_t mesh{},asset{};Kind kind{};bool suizhe{},mecha{};};
class State {
    std::mutex mutex_;uintptr_t pawn_{},controller_{},mesh_{},asset_{};uint64_t tick_{},publications_{},candidates_{},last_type_{};
    static std::string asset_name(uintptr_t asset,uintptr_t base,wuwa_anchor::Reader reader){
        wuwa_bone_names::Name id{};std::string value;
        if(wuwa_anchor::field(reader,asset,0x18,id)&&wuwa_bone_names::resolve(base,id,value,reader))return value;
        return {};
    }
    static bool name(uintptr_t asset,uintptr_t base,const char* expected,wuwa_anchor::Reader reader){
        return asset_name(asset,base,reader)==expected;
    }
public:
    int observe(uintptr_t pawn,uintptr_t controller,uintptr_t mesh,int visible,uintptr_t base,wuwa_anchor::Reader reader=&wuwa_anchor::copy){
        uintptr_t player{};if(!wuwa_anchor::field(reader,controller,0x338,player))return 0;
        const auto anchor=wuwa_anchor::read(player,true,reader);
        if(!anchor.actor_readable||anchor.pawn!=pawn||anchor.controller!=controller)return 0;
        uintptr_t primary{},asset{},outer{},type{};
        if(!wuwa_anchor::field(reader,pawn,0x310,primary)||!wuwa_anchor::field(reader,primary,wuwa_bone_names::current_asset_offset(),asset))return 0;
        const bool xin=name(asset,base,"R2T1XinMd10011",reader)||name(asset,base,"R2T1ShenXinMd10011",reader);
        if(!mesh&&visible==-1)return xin?1:name(asset,base,"R2T1AimisiGDMd10011",reader)?2:0;
        std::scoped_lock lock(mutex_);
        if(!mesh){if(pawn_==pawn){pawn_=controller_=mesh_=asset_=tick_=0;}return 0;}
        if(!xin||!wuwa_anchor::field(reader,mesh,0x20,outer)||outer!=pawn||
           !wuwa_anchor::field(reader,mesh,wuwa_bone_names::current_asset_offset(),asset)||!name(asset,base,"SS1Huli",reader))return 0;
        ++candidates_;if(!wuwa_anchor::field(reader,mesh,0,type))return 0;last_type_=type;
        if(type!=base+wuwa_client::rva(wuwa_bone_names::observed_mesh_vtable_rva))return 0;
        if(visible==-1)return 3;
        if(visible!=1){if(pawn_==pawn){pawn_=controller_=mesh_=asset_=tick_=0;}return 0;}
        pawn_=pawn;controller_=controller;mesh_=mesh;asset_=asset;tick_=GetTickCount64();++publications_;return 1;
    }
    View read(const wuwa_anchor::Snapshot& anchor,uintptr_t base,wuwa_anchor::Reader reader=&wuwa_anchor::copy){
        std::scoped_lock lock(mutex_);View out;const auto now=GetTickCount64();uintptr_t outer{},asset{};
        if(pawn_==anchor.pawn&&controller_==anchor.controller&&mesh_&&now>=tick_&&now-tick_<=100&&
           wuwa_anchor::field(reader,mesh_,0x20,outer)&&outer==anchor.pawn&&
           wuwa_anchor::field(reader,mesh_,wuwa_bone_names::current_asset_offset(),asset)&&asset==asset_){return {mesh_,asset_,Kind::fox};}
        if(wuwa_anchor::field(reader,anchor.pawn,0x310,out.mesh)&&wuwa_anchor::field(reader,out.mesh,wuwa_bone_names::current_asset_offset(),out.asset)){
            const auto name=asset_name(out.asset,base,reader);
            if(name=="R2T1AimisiGDMd10011")out.kind=Kind::mech;
            out.suizhe=name==suizhe_asset;
            out.mecha=name=="EMechaMd10011";
        }
        return out;
    }
    void report(std::ostream& out){std::scoped_lock lock(mutex_);out<<"{\"fox_publications\":"<<publications_<<",\"fox_candidates\":"<<candidates_<<",\"last_component_type\":"<<last_type_
        <<",\"pawn\":"<<pawn_<<",\"mesh\":"<<mesh_<<",\"asset\":"<<asset_<<",\"last_visible_tick\":"<<tick_<<'}';}
};
inline State state;
}
