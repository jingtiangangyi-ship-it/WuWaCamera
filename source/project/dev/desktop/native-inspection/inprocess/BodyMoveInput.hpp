#pragma once
#include <Windows.h>
#include <array>
#include <bitset>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>

namespace wuwa_body_input {
struct Bindings {std::array<unsigned,4> movement{};std::bitset<256> actions;bool valid{};std::bitset<256> sprint;};
inline unsigned key_code(const std::string& name){
    if(name.size()==1&&name[0]>='A'&&name[0]<='Z')return static_cast<unsigned>(name[0]);
    if(name.size()==1&&name[0]>='0'&&name[0]<='9')return static_cast<unsigned>(name[0]);
    struct Named {const char* name;unsigned code;};
    for(const auto& key:std::array<Named,22>{{{"SpaceBar",VK_SPACE},{"LeftShift",VK_LSHIFT},{"RightShift",VK_RSHIFT},
        {"LeftControl",VK_LCONTROL},{"RightControl",VK_RCONTROL},{"LeftAlt",VK_LMENU},{"RightAlt",VK_RMENU},
        {"LeftMouseButton",VK_LBUTTON},{"RightMouseButton",VK_RBUTTON},{"MiddleMouseButton",VK_MBUTTON},
        {"ThumbMouseButton",VK_XBUTTON1},{"ThumbMouseButton2",VK_XBUTTON2},{"One",'1'},{"Two",'2'},{"Three",'3'},
        {"Four",'4'},{"Up",VK_UP},{"Down",VK_DOWN},{"Left",VK_LEFT},{"Right",VK_RIGHT},{"Escape",VK_ESCAPE},{"Tab",VK_TAB}}})
        if(name==key.name)return key.code;
    return 0;
}
inline Bindings parse(const std::string& text){
    Bindings out;
    // Match the installed UTF-8 action names rather than assuming WASD bindings.
    const std::array<std::string,4> names{"\xe5\x90\x91\xe5\x89\x8d\xe7\xa7\xbb\xe5\x8a\xa8",
        "\xe5\x90\x91\xe5\x90\x8e\xe7\xa7\xbb\xe5\x8a\xa8","\xe5\x90\x91\xe5\xb7\xa6\xe7\xa7\xbb\xe5\x8a\xa8",
        "\xe5\x90\x91\xe5\x8f\xb3\xe7\xa7\xbb\xe5\x8a\xa8"};
    for(size_t at=0;at<text.size();){
        const auto end=text.find('\n',at);const auto line=text.substr(at,end==std::string::npos?end:end-at);
        at=end==std::string::npos?text.size():end+1;
        if(line.find("ActionMappings=")==std::string::npos)continue;
        const auto name_at=line.find("ActionName=\"");const auto key_at=line.find(",Key=");
        if(name_at==std::string::npos||key_at==std::string::npos)continue;
        const auto name_end=line.find('"',name_at+12);if(name_end==std::string::npos)continue;
        const auto name=line.substr(name_at+12,name_end-name_at-12);
        const auto key_end=line.find_first_of(",)\r",key_at+5);if(key_end==std::string::npos)continue;
        const auto key=key_code(line.substr(key_at+5,key_end-key_at-5));if(!key||key>=256)continue;
        bool movement{};
        for(size_t i=0;i<names.size();++i)if(name==names[i]){movement=true;if(!out.movement[i])out.movement[i]=key;}
        if(!movement){out.actions.set(key);if(name=="\xe9\x97\xaa\xe9\x81\xbf")out.sprint.set(key);}
    }
    out.valid=true;
    for(size_t i=0;i<out.movement.size();++i){
        if(!out.movement[i])out.valid=false;
        for(size_t j=0;j<i;++j)if(out.movement[i]==out.movement[j])out.valid=false;
        if(out.movement[i])out.actions.reset(out.movement[i]);
    }
    return out;
}
inline Bindings load(const std::filesystem::path& path){
    std::ifstream file(path,std::ios::binary|std::ios::ate);if(!file)return {};
    const auto size=file.tellg();if(size<=0||size>65536)return {};
    std::string text(static_cast<size_t>(size),'\0');file.seekg(0);file.read(text.data(),size);
    return file?parse(text):Bindings{};
}
struct Frame {uint64_t epoch{},movement_revision{},action_revision{};bool valid{},forward{},backward{},left{},right{},action{},look{};};
class Input {
    mutable std::mutex mutex_;Bindings bindings_;std::bitset<256> down_;
    uint64_t epoch_{},movement_{},action_{},action_tick_{},sprint_tick_{};bool permitted_{},sprint_consumed_{};
    void button(unsigned key,bool down,uint64_t now){
        if(key>=256)return;
        const bool changed=down_[key]!=down;down_[key]=down;
        for(const auto move:bindings_.movement)if(key==move){if(changed&&down)++movement_;return;}
        if(bindings_.actions[key]&&changed){
            if(down)++action_;
            if(bindings_.sprint[key]){sprint_tick_=now;if(down)sprint_consumed_=false;}
            else action_tick_=now;
        }
    }
public:
    bool configured()const{std::scoped_lock lock(mutex_);return bindings_.valid;}
    // Controller axes can resume without a single Win32 keyboard or mouse event.
    void resume_game_axes(){std::scoped_lock lock(mutex_);permitted_=true;}
    bool non_sprint_action(uint64_t now)const{
        std::scoped_lock lock(mutex_);
        return !bindings_.valid||!permitted_||(down_&bindings_.actions&~bindings_.sprint).any()||
            (action_tick_&&now>=action_tick_&&now-action_tick_<=650);
    }
    void configure(Bindings bindings){std::scoped_lock lock(mutex_);bindings_=bindings;down_.reset();action_tick_=sprint_tick_=0;sprint_consumed_=false;++epoch_;}
    void cancel(){std::scoped_lock lock(mutex_);if(permitted_||down_.any()){++epoch_;++action_;}permitted_=false;down_.reset();action_tick_=sprint_tick_=0;sprint_consumed_=false;}
    // Only a consumed, owner-verified game sprint command acknowledges this hardware action.
    void consume_sprint(){std::scoped_lock lock(mutex_);sprint_consumed_=true;}
    void raw_buttons(unsigned flags,uint64_t now){
        std::scoped_lock lock(mutex_);if(!permitted_)return;
        for(const auto& key:std::array<std::array<unsigned,3>,5>{{{RI_MOUSE_LEFT_BUTTON_DOWN,RI_MOUSE_LEFT_BUTTON_UP,VK_LBUTTON},
            {RI_MOUSE_RIGHT_BUTTON_DOWN,RI_MOUSE_RIGHT_BUTTON_UP,VK_RBUTTON},{RI_MOUSE_MIDDLE_BUTTON_DOWN,RI_MOUSE_MIDDLE_BUTTON_UP,VK_MBUTTON},
            {RI_MOUSE_BUTTON_4_DOWN,RI_MOUSE_BUTTON_4_UP,VK_XBUTTON1},{RI_MOUSE_BUTTON_5_DOWN,RI_MOUSE_BUTTON_5_UP,VK_XBUTTON2}}}){
            if(flags&key[0])button(key[2],true,now);if(flags&key[1])button(key[2],false,now);
        }
    }
    void observe(UINT message,WPARAM key,LPARAM data,bool allowed,uint64_t now){
        if(!allowed){cancel();return;}
        std::scoped_lock lock(mutex_);permitted_=true;
        if(message==WM_KEYDOWN||message==WM_SYSKEYDOWN||message==WM_KEYUP||message==WM_SYSKEYUP){
            auto code=static_cast<unsigned>(key);
            if(code==VK_SHIFT)code=MapVirtualKeyW((static_cast<unsigned>(data)>>16)&255,MAPVK_VSC_TO_VK_EX);
            if(code==VK_CONTROL)code=(static_cast<uintptr_t>(data)&(uintptr_t{1}<<24))?VK_RCONTROL:VK_LCONTROL;
            if(code==VK_MENU)code=(static_cast<uintptr_t>(data)&(uintptr_t{1}<<24))?VK_RMENU:VK_LMENU;
            button(code,message==WM_KEYDOWN||message==WM_SYSKEYDOWN,now);
        }
        for(const auto& pair:std::array<std::array<unsigned,3>,3>{{{WM_LBUTTONDOWN,WM_LBUTTONUP,VK_LBUTTON},
            {WM_RBUTTONDOWN,WM_RBUTTONUP,VK_RBUTTON},{WM_MBUTTONDOWN,WM_MBUTTONUP,VK_MBUTTON}}})
            if(message==pair[0]||message==pair[1])button(pair[2],message==pair[0],now);
        if(message==WM_XBUTTONDOWN||message==WM_XBUTTONUP)button(HIWORD(key)==XBUTTON1?VK_XBUTTON1:VK_XBUTTON2,message==WM_XBUTTONDOWN,now);
    }
    Frame snapshot(uint64_t now)const{
        std::scoped_lock lock(mutex_);Frame out{epoch_,movement_,action_,bindings_.valid&&permitted_};
        if(!out.valid)return out;
        out.forward=down_[bindings_.movement[0]];out.backward=down_[bindings_.movement[1]];
        out.left=down_[bindings_.movement[2]];out.right=down_[bindings_.movement[3]];
        out.action=(down_&bindings_.actions&~bindings_.sprint).any()||(action_tick_&&now>=action_tick_&&now-action_tick_<=650)||
            (!sprint_consumed_&&((down_&bindings_.sprint).any()||(sprint_tick_&&now>=sprint_tick_&&now-sprint_tick_<=650)));
        return out;
    }
};
}
