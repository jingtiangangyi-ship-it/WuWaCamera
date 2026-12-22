#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <stdexcept>

namespace wuwa_keys {
inline int next_camera_mode(int current){
    switch(current){case 0:return 4;case 4:case 5:return 3;case 3:return 0;default:return 0;}
}
inline int next_camera_mode(int current,bool first_person_enabled,bool shoulder_enabled){
    if(!first_person_enabled&&!shoulder_enabled)return 0;
    if(first_person_enabled&&shoulder_enabled)return next_camera_mode(current);
    if(first_person_enabled)return current==3?0:3;
    return (current==4||current==5)?0:4;
}
enum : uint32_t { ctrl=1,shift=2,alt=4 };
struct Binding { uint32_t key{},modifiers{}; };
inline bool same(Binding a,Binding b){return a.key==b.key&&a.modifiers==b.modifiers;}
inline constexpr std::array<uint32_t,25> extra_keys{0x08,0x09,0x0d,0x13,0x14,0x20,0x21,0x22,0x23,0x24,0x25,0x26,0x27,0x28,0x2c,0x2d,0x2e,0x90,0x91,0xba,0xbb,0xbc,0xbd,0xbe,0xbf};
inline bool valid_cycle_binding(Binding value) {
    if(value.modifiers&~uint32_t(ctrl|shift|alt))return false;
    const auto key=value.key;
    const bool supported=(key>='A'&&key<='Z')||(key>='0'&&key<='9')||
        (key>=0x60&&key<=0x6f&&key!=0x6c)||(key>=0x70&&key<=0x87)||
        key==0xc0||(key>=0xdb&&key<=0xde)||
        [&]{for(auto extra:extra_keys)if(key==extra)return true;return false;}();
    return supported&&key!=0x13&&key!=0x2c&&!(key==0x73&&(value.modifiers&alt))&&!(key==0x09&&(value.modifiers&alt))&&
        !(key==0x2e&&(value.modifiers&ctrl)&&(value.modifiers&alt));
}
inline std::wstring describe(Binding value) {
    std::wstring text;
    if(value.modifiers&ctrl)text+=L"Ctrl+";
    if(value.modifiers&shift)text+=L"Shift+";
    if(value.modifiers&alt)text+=L"Alt+";
    if(value.key>=0x70&&value.key<=0x87)text+=L"F"+std::to_wstring(value.key-0x70+1);
    else if((value.key>='A'&&value.key<='Z')||(value.key>='0'&&value.key<='9'))text+=static_cast<wchar_t>(value.key);
    else if(value.key>=0x60&&value.key<=0x69)text+=L"Num "+std::to_wstring(value.key-0x60);
    else {
        constexpr std::array<const wchar_t*,35> names{L"Backspace",L"Tab",L"Enter",L"Pause",L"CapsLock",L"Space",L"PageUp",L"PageDown",L"End",L"Home",L"Left",L"Up",L"Right",L"Down",L"PrintScreen",L"Insert",L"Delete",L"NumLock",L"ScrollLock",L";",L"=",L",",L"-",L".",L"/",L"`",L"[",L"\\",L"]",L"'",L"Num *",L"Num +",L"Num -",L"Num .",L"Num /"};
        constexpr std::array<uint32_t,35> keys{0x08,0x09,0x0d,0x13,0x14,0x20,0x21,0x22,0x23,0x24,0x25,0x26,0x27,0x28,0x2c,0x2d,0x2e,0x90,0x91,0xba,0xbb,0xbc,0xbd,0xbe,0xbf,0xc0,0xdb,0xdc,0xdd,0xde,0x6a,0x6b,0x6d,0x6e,0x6f};
        for(size_t i=0;i<keys.size();++i)if(keys[i]==value.key)text+=names[i];
    }
    return text;
}
inline Binding parse(std::string text) {
    std::string clean;
    for (const auto ch:text) {
        if (ch==' ') continue;
        if (static_cast<unsigned char>(ch)>127) throw std::runtime_error("Hotkey must use ASCII key names");
        clean+=ch>='a' && ch<='z' ? static_cast<char>(ch-'a'+'A') : ch;
    }
    Binding value;
    size_t start{};
    while (true) {
        const auto plus=clean.find('+',start);
        const auto part=clean.substr(start,plus==std::string::npos ? plus : plus-start);
        if (plus!=std::string::npos) {
            const auto bit=part=="CTRL" ? ctrl : part=="SHIFT" ? shift : part=="ALT" ? alt : 0;
            if (!bit || (value.modifiers&bit)) throw std::runtime_error("Invalid or repeated hotkey modifier");
            value.modifiers|=bit; start=plus+1; continue;
        }
        if (part.size()==1 && ((part[0]>='A' && part[0]<='Z') || (part[0]>='0' && part[0]<='9'))) value.key=part[0];
        else if (part.size()>=2 && part.size()<=3 && part[0]=='F') {
            unsigned number{};
            for (size_t i=1;i<part.size();++i) {
                if (part[i]<'0' || part[i]>'9') throw std::runtime_error("Invalid function key");
                number=number*10+static_cast<unsigned>(part[i]-'0');
            }
            if (part[1]=='0' || number<1 || number>24) throw std::runtime_error("Function key must be F1 through F24");
            value.key=0x70+number-1;
        } else {
            constexpr std::array<const char*,6> names{"HOME","END","PAGEUP","PAGEDOWN","INSERT","DELETE"};
            constexpr std::array<uint32_t,6> keys{0x24,0x23,0x21,0x22,0x2d,0x2e};
            for(size_t i=0;i<names.size();++i) if (part==names[i]) value.key=keys[i];
        }
        if (!value.key) throw std::runtime_error("Unsupported hotkey key");
        return value;
    }
}
struct Config {
    std::array<std::string,4> names{"Ctrl+Shift+F1","Ctrl+Shift+F7","Ctrl+Shift+F8","Ctrl+Shift+End"};
    std::array<Binding,4> bindings{};
    bool remember{true};
#ifdef WUWA_FIRST_PERSON_PROBE
    bool stop_key_enabled{false};
#else
    bool stop_key_enabled{true};
#endif
#ifdef WUWA_FIRST_PERSON_PROBE
    std::string first_name{"Ctrl+Shift+F11"};
    Binding first_binding{};
#endif
    Config() { validate(); }
    void validate() {
#ifdef WUWA_SETTINGS_PANEL
        names={};bindings={};stop_key_enabled=false;
#ifdef WUWA_FIRST_PERSON_PROBE
        first_name.clear();first_binding={};
#endif
        return;
#else
        for(size_t i=0;i<bindings.size();++i) {
            if(i==3 && !stop_key_enabled){bindings[i]={};continue;}
            bindings[i]=parse(names[i]);
            for(size_t j=0;j<i;++j) if(bindings[i].key==bindings[j].key && bindings[i].modifiers==bindings[j].modifiers)
                throw std::runtime_error("Camera actions require distinct hotkeys");
        }
#ifdef WUWA_FIRST_PERSON_PROBE
        first_binding=parse(first_name);
        for(const auto& binding:bindings)
            if(binding.key==first_binding.key && binding.modifiers==first_binding.modifiers)
                throw std::runtime_error("First person requires a distinct hotkey");
#endif
#endif
    }
};
struct Result { int mode{-1}; bool consumed{}; uint32_t modifiers{}; };
class Input {
    std::array<bool,256> held{};
    std::array<bool,7> owned{};
    uint32_t owned_cycle_key{};
    uint32_t owned_settings_key{};
public:
    Config config;
    Binding cycle_binding{'Z',0};
    Binding settings_binding{0x7a,0};
    void reset() { held.fill(false); owned.fill(false); owned_cycle_key=owned_settings_key=0; }
    bool owns_press(uint32_t key) const {
        return (owned[5]&&key==owned_cycle_key)||(owned[6]&&key==owned_settings_key);
    }
    uint32_t modifiers() const {
        return (held[0x11] || held[0xa2] || held[0xa3] ? ctrl : 0) |
               (held[0x10] || held[0xa0] || held[0xa1] ? shift : 0) |
               (held[0x12] || held[0xa4] || held[0xa5] ? alt : 0);
    }
    Result message(uint32_t msg,uint32_t key,bool repeated,bool foreground,bool gameplay,bool panel_open=false) {
        (void)panel_open;
        if (!foreground) { reset(); return {}; }
        const bool down=msg==0x100 || msg==0x104,up=msg==0x101 || msg==0x105;
        if ((!down && !up) || key>=held.size()) return {};
        const auto before=modifiers();
        const bool was=held[key]; held[key]=down;
        const auto mods=modifiers();
        bool consumed{};
        if (up) {
#ifdef WUWA_SETTINGS_PANEL
            if(key==owned_settings_key){consumed=owned[6];owned[6]=false;owned_settings_key=0;}
#endif
            for(size_t i=0;i<config.bindings.size();++i) if(config.bindings[i].key==key) { consumed|=owned[i]; owned[i]=false; }
#ifdef WUWA_FIRST_PERSON_PROBE
            if(config.first_binding.key==key) { consumed|=owned[4]; owned[4]=false; }
#endif
#ifdef WUWA_Z_CYCLE
            if(key==owned_cycle_key){consumed|=owned[5];owned[5]=false;owned_cycle_key=0;}
#endif
            return {-1,consumed,before};
        }
#ifdef WUWA_Z_CYCLE
        if(owned[5]&&key==owned_cycle_key)return {-1,true,before};
        if((gameplay||panel_open) && key==cycle_binding.key && mods==cycle_binding.modifiers){
            owned[5]=true;owned_cycle_key=key;return {was||repeated||panel_open?-1:-3,true,before};
        }
#endif
#ifdef WUWA_SETTINGS_PANEL
        if(owned[6]&&key==owned_settings_key)return {-1,true,before};
        if(key==settings_binding.key && mods==settings_binding.modifiers && (gameplay || panel_open)){
            owned[6]=true;owned_settings_key=key;return {was||repeated?-1:-4,true,before};
        }
        // Player mode changes have exactly one configurable entry point.
        return {-1,false,before};
#else
        constexpr std::array<int,4> modes{0,4,5,-2};
#ifdef WUWA_FIRST_PERSON_PROBE
        if(gameplay && config.first_binding.key==key && config.first_binding.modifiers==mods) {
            owned[4]=true;
            return {was || repeated ? -1 : 3,true,before};
        }
#endif
        for(size_t i=0;i<config.bindings.size();++i) {
            if(i==3 && !config.stop_key_enabled) continue;
            const auto& binding=config.bindings[i];
            // Original and Stop remain available whenever this window is foreground.
            if(binding.key!=key || binding.modifiers!=mods || ((i==1 || i==2) && !gameplay)) continue;
            owned[i]=true;
            return {was || repeated ? -1 : modes[i],true,before};
        }
        return {-1,false,before};
#endif
    }
};
}
