#pragma once
#include "NativeAnchorReader.hpp"
#include "NativeCombatProfile.hpp"
#include <ostream>

namespace wuwa_combat {
struct State {bool valid{},active{};const char* reason{"COMBAT_NOT_READ"};};
using WorldGetter=uintptr_t(__fastcall*)(uintptr_t,uintptr_t,int32_t);
using SubsystemGetter=uintptr_t(__fastcall*)(uintptr_t);
#ifdef WUWA_SIDE_FIXTURE
inline WorldGetter fixture_world_getter{};
inline SubsystemGetter fixture_subsystem_getter{};
#endif
class Source {
    wuwa_anchor::Reader reader_;
    const Profile* verified_profile_{};uintptr_t verified_base_{};bool faulted_{};
    struct Change {uint64_t tick{};uintptr_t pawn{},world{},subsystem{};unsigned raw{255};State state;};
    std::array<Change,32> changes_{};uint64_t changes_count_{};
    bool hex(uintptr_t address,const char* text)const{
        const auto size=std::strlen(text)/2;auto nibble=[](char c){return c<='9'?c-'0':c-'a'+10;};
        for(size_t at=0;at<size;){
            std::array<unsigned char,32> bytes{};const auto n=(std::min)(bytes.size(),size-at);
            if(!reader_(address+at,bytes.data(),n))return false;
            for(size_t i=0;i<n;++i)if(bytes[i]!=static_cast<unsigned char>((nibble(text[(at+i)*2])<<4)|nibble(text[(at+i)*2+1])))return false;
            at+=n;
        }
        return true;
    }
    static int resolve(const Profile& p,uintptr_t base,uintptr_t engine,uintptr_t pawn,uintptr_t& world,uintptr_t& subsystem)noexcept{
#ifdef WUWA_SIDE_FIXTURE
        (void)p;(void)base;
        const auto get_world=fixture_world_getter;const auto get_subsystem=fixture_subsystem_getter;
#else
        const auto get_world=reinterpret_cast<WorldGetter>(base+p.world);
        const auto get_subsystem=reinterpret_cast<SubsystemGetter>(base+p.subsystem);
#endif
        __try{
            if(!get_world||!get_subsystem)return 0;
            world=get_world(engine,pawn,0);
            if(!world)return false;
            subsystem=get_subsystem(world);
            return subsystem!=0;
        }__except(EXCEPTION_EXECUTE_HANDLER){return -1;}
    }
public:
    uint64_t reads{},failures{},active_frames{},native_calls{};
    State last;
    explicit Source(wuwa_anchor::Reader reader=&wuwa_anchor::copy):reader_(reader){}
    State read(const wuwa_anchor::Snapshot& anchor,uintptr_t base){
        ++reads;State out;Change change;change.tick=GetTickCount64();change.pawn=anchor.pawn;
        auto finish=[&](const char* reason){
            out.reason=reason;change.state=out;failures+=!out.valid;active_frames+=out.valid&&out.active;
            const auto& previous=changes_[(changes_count_?changes_count_-1:0)%changes_.size()];
            if(!changes_count_||previous.pawn!=change.pawn||previous.world!=change.world||previous.subsystem!=change.subsystem||
               previous.raw!=change.raw||std::strcmp(previous.state.reason,reason)!=0)changes_[changes_count_++%changes_.size()]=change;
            last=out;return out;
        };
        const auto* p=profile();if(!p||!anchor.actor_readable)return finish("COMBAT_CLIENT_OR_ACTOR_UNAVAILABLE");
        if(verified_profile_!=p||verified_base_!=base){
            if(!hex(base+p->getter,p->getter_hex)||!hex(base+p->world,p->world_hex)||!hex(base+p->subsystem,p->subsystem_hex))
                return finish("COMBAT_NATIVE_GETTER_UNVERIFIED");
            verified_profile_=p;verified_base_=base;
        }
        using wuwa_anchor::field;DWORD thread{};uintptr_t engine{};
        if(!reader_(base+wuwa_client::rva(0x992e380),&thread,sizeof(thread))||!thread||thread!=GetCurrentThreadId())
            return finish("COMBAT_NOT_GAME_THREAD");
        if(faulted_)return finish("COMBAT_NATIVE_QUERY_FAULTED");
        if(!field(reader_,base+p->engine,0,engine)||!wuwa_anchor::object_pointer(engine))return finish("COMBAT_ENGINE_UNAVAILABLE");
        ++native_calls;
        const auto resolved=resolve(*p,base,engine,anchor.pawn,change.world,change.subsystem);
        if(resolved<0){faulted_=true;return finish("COMBAT_NATIVE_QUERY_FAULTED");}
        if(!resolved){
            // Missing world/subsystem is a loading state, not proof of an inactive battle.
            return finish("COMBAT_WORLD_SUBSYSTEM_UNAVAILABLE");
        }
        uintptr_t owner{},klass{},type{},root{},pawn{},engine_again{},owner_again{},class_again{},type_again{};
        unsigned char value{},again{};
        if(!wuwa_anchor::object_pointer(change.world)||!wuwa_anchor::object_pointer(change.subsystem)||
           !field(reader_,change.subsystem,0,type)||!wuwa_anchor::object_pointer(type)||
           !field(reader_,change.subsystem,0x10,klass)||!wuwa_anchor::object_pointer(klass)||
           !field(reader_,change.subsystem,0x28,owner)||owner!=change.world||
           !field(reader_,change.subsystem,0x420,value)||value>1)return finish("COMBAT_SUBSYSTEM_IDENTITY_OR_VALUE_INVALID");
        change.raw=value;
        if(!field(reader_,anchor.pawn,0x1a0,root)||root!=anchor.root||
           !field(reader_,anchor.controller,0x2e8,pawn)||pawn!=anchor.pawn||
           !field(reader_,base+p->engine,0,engine_again)||engine_again!=engine||
           !field(reader_,change.subsystem,0x28,owner_again)||owner_again!=owner||
           !field(reader_,change.subsystem,0x10,class_again)||class_again!=klass||
           !field(reader_,change.subsystem,0,type_again)||type_again!=type||
           !field(reader_,change.subsystem,0x420,again)||again!=value)return finish("COMBAT_STATE_CHANGED_DURING_READ");
        out.valid=true;out.active=value==1;return finish(out.active?"NATIVE_CHARACTER_IN_BATTLE":"NATIVE_CHARACTER_OUT_OF_BATTLE");
    }
    void report(std::ostream& file)const{
        file<<"\"combat_state_method\":\"NATIVE_WORLD_RENDERING_CHARACTER_IN_BATTLE\",\"combat_native_calls\":"<<native_calls
            <<",\"combat_state_change_count\":"<<changes_count_<<",\"combat_state_changes\":[";
        const auto count=(std::min)(changes_count_,static_cast<uint64_t>(changes_.size()));
        for(uint64_t i=0;i<count;++i){if(i)file<<',';const auto& c=changes_[(changes_count_-count+i)%changes_.size()];
            file<<"{\"tick\":"<<c.tick<<",\"pawn\":"<<c.pawn<<",\"world\":"<<c.world<<",\"subsystem\":"<<c.subsystem
                <<",\"raw\":"<<c.raw<<",\"valid\":"<<(c.state.valid?"true":"false")<<",\"reason\":\""<<c.state.reason<<"\"}";
        }
        file<<"],";
    }
};
// Enter immediately; require a continuous quiet interval before returning to a custom view.
class Policy {
    uintptr_t pawn_{},root_{};
    uint64_t quiet_since_{},tick_{};
    bool quiet_{},suppressed_{};
public:
    static constexpr uint64_t quiet_interval_ms=1500;
    void reset(){pawn_=root_=quiet_since_=tick_=0;quiet_=suppressed_=false;}
    bool update(bool enabled,State state,uintptr_t pawn,uintptr_t root,uint64_t now,uint64_t quiet_ms=quiet_interval_ms){
        if(!enabled){reset();return false;}
        if(pawn!=pawn_||root!=root_||now<tick_||now-tick_>250)quiet_=false;
        pawn_=pawn;root_=root;tick_=now;
        if(!state.valid||state.active){quiet_=false;suppressed_=true;return true;}
        if(suppressed_){
            if(!quiet_){quiet_=true;quiet_since_=now;}
            if(now-quiet_since_>=quiet_ms)suppressed_=false;
        }
        return suppressed_;
    }
};
}
