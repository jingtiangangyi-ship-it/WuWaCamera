#pragma once
#include "NativeAnchorReader.hpp"
#include "../../../../mod/uevr/src/utility/WuWaDesktopInput.hpp"
#include "CameraSolverSource.hpp"
#include <string>
#include <stdexcept>
#include <mutex>
extern "C" {
#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>
}

namespace wuwa_native {
class Solver {
    lua_State* state{};
    int module{LUA_NOREF};
    void number(const char* name, double value) {
        lua_pushnumber(state,value); lua_setfield(state,-2,name);
    }
    void point(const std::array<float,3>& value) {
        lua_createtable(state,0,3);
        number("x",value[0]); number("y",value[1]); number("z",value[2]);
    }
    bool read_point(int index, float* output) {
        if (!lua_istable(state,index)) return false;
        constexpr const char* names[]{"x","y","z"};
        for (int i=0;i<3;++i) {
            lua_getfield(state,index,names[i]);
            const bool numeric=lua_type(state,-1)==LUA_TNUMBER;
            const auto value=lua_tonumber(state,-1);
            lua_pop(state,1);
            if (!numeric || !std::isfinite(value) || std::abs(value)>1.0e8) return false;
            output[i]=static_cast<float>(value);
        }
        return true;
    }
public:
    struct Profile { float distance{},height{},lateral{},forward{5},right{},up{}; };
    Solver() {
        state=luaL_newstate();
        if (!state) throw std::runtime_error("Lua state creation failed");
        luaL_requiref(state,"_G",luaopen_base,1); lua_pop(state,1);
        luaL_requiref(state,"math",luaopen_math,1); lua_pop(state,1);
        for (const char* name : {"dofile","loadfile","load","print","collectgarbage"}) {
            lua_pushnil(state); lua_setglobal(state,name);
        }
        if (luaL_loadbufferx(state,camera_solver_source,sizeof(camera_solver_source)-1,"wuwa_desktop_camera.lua","t") != LUA_OK ||
            lua_pcall(state,0,1,0) != LUA_OK || !lua_istable(state,-1)) {
            const std::string error=lua_tostring(state,-1) ? lua_tostring(state,-1) : "Invalid camera module";
            lua_close(state); state=nullptr;
            throw std::runtime_error(error);
        }
        module=luaL_ref(state,LUA_REGISTRYINDEX);
    }
    ~Solver() { if (state) lua_close(state); }
    Solver(const Solver&)=delete;
    Solver& operator=(const Solver&)=delete;
    bool locate(int mode,const Profile& p,const wuwa_anchor::Snapshot& anchor,const Pose& original,Pose& solved) {
        if (mode!=3 && mode!=4 && mode!=5) return false;
        const auto top=lua_gettop(state);
        lua_rawgeti(state,LUA_REGISTRYINDEX,module);
        lua_getfield(state,-1,"locate");
        lua_pushinteger(state,mode);
        lua_createtable(state,0,6);
        number("distance",p.distance); number("height",p.height); number("lateral",p.lateral);
        number("forward",p.forward); number("right",p.right); number("up",p.up);
        point(anchor.pivot); point(anchor.eye_candidate);
        point({original.rotation[0],original.rotation[1],original.rotation[2]});
        const auto result=lua_pcall(state,5,2,0);
        const bool ok=result==LUA_OK && read_point(lua_gettop(state)-1,solved.location) && read_point(lua_gettop(state),solved.rotation);
        lua_settop(state,top);
        return ok;
    }
};
// Host must dispatch actual game-window messages and supply verified context.
// No window subclass, game pointer access or camera writes occur on construction.
class DesktopSession {
    Solver solver;
    wuwa_desktop::Keys keys;
    uintptr_t pawn{};
    int mode{};
    mutable std::mutex mutex;
    uint64_t generation{};
    std::array<bool,6> modifiers{};
    uint64_t input_resets{};
    void reset_locked() { mode=0; pawn=0; keys.reset(); modifiers.fill(false); ++input_resets; ++generation; }
public:
    struct Selection { int mode{}; uint64_t generation{}; };
    struct InputState { bool ctrl{},shift{}; uint64_t resets{}; };
    InputState input_state() const {
        std::scoped_lock lock(mutex);
        return {modifiers[0] || modifiers[1] || modifiers[2],modifiers[3] || modifiers[4] || modifiers[5],input_resets};
    }
    void reset() { std::scoped_lock lock(mutex); reset_locked(); }
    void request_original() { std::scoped_lock lock(mutex); mode=0; pawn=0; ++generation; }
    bool select(int requested) {
#ifdef WUWA_FIRST_PERSON_PROBE
        if (requested!=0 && requested!=3 && requested!=4 && requested!=5) return false;
#else
        if (requested!=0 && requested!=4 && requested!=5) return false;
#endif
        std::scoped_lock lock(mutex); mode=requested; pawn=0; ++generation; return true;
    }
    int selected_mode() const { std::scoped_lock lock(mutex); return mode; }
    Selection selection() const { std::scoped_lock lock(mutex); return {mode,generation}; }
    wuwa_desktop::KeyResult message(uint32_t msg,uint32_t key,bool repeated,bool allowed) {
        std::scoped_lock lock(mutex);
        if (!allowed || msg==0x0007 || msg==0x0008 || msg==0x001c) reset_locked();
        const bool down=msg==0x0100 || msg==0x0104;
        const bool up=msg==0x0101 || msg==0x0105;
        if (allowed && (down || up)) {
            constexpr std::array<uint32_t,6> modifier_keys{0x11,0xa2,0xa3,0x10,0xa0,0xa1};
            for (size_t i=0;i<modifier_keys.size();++i) if (key==modifier_keys[i]) modifiers[i]=down;
        }
        auto result=keys.message(msg,key,repeated,allowed);
        if (result.mode>=0) { mode=result.mode; ++generation; }
        return result;
    }
    bool solve(Selection selected,const Solver::Profile& profile,const wuwa_anchor::Snapshot& anchor,const Pose& original,Pose& output,int shoulder_side=0) {
        std::scoped_lock lock(mutex);
        if (selected.generation!=generation || selected.mode!=mode || !anchor.actor_readable) return false;
#ifdef WUWA_FIRST_PERSON_PROBE
        if (mode==3) { if (!anchor.base_eye_readable || !wuwa_anchor::vector_valid(anchor.eye_candidate)) return false; }
        else if (mode!=4 && mode!=5) return false;
#else
        if (mode!=4 && mode!=5) return false;
#endif
        return solver.locate((mode==4||mode==5)&&shoulder_side?shoulder_side:mode,profile,anchor,original,output);
    }
    bool apply(ViewHeader& output,const wuwa_anchor::Snapshot& anchor,const Solver::Profile& profile,ApplyContext context) {
        std::scoped_lock lock(mutex);
        if (!context.foreground || !context.gameplay_allowed || !anchor.actor_readable ||
            !anchor.pawn || (pawn && pawn!=anchor.pawn)) { reset_locked(); return false; }
        pawn=anchor.pawn;
        context.mode=mode;
        if (!mode || !context.camera_write_approved || !context.actor_anchor_verified ||
            (mode==3 && (!context.eye_anchor_verified || !anchor.base_eye_readable))) return false;
        Pose solved{};
        return solver.locate(mode,profile,anchor,output.pose,solved) && apply_solver_pose(output,solved,context);
    }
};
}
