#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <optional>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace wuwa_draw_identity {
struct Slot {uint32_t reg{},space{},bytes{};std::string type;bool operator==(const Slot&)const=default;};
struct Rule {bool valid{};Slot model,view;};
class Source {
    std::map<std::string,std::string> definitions_,handles_;
    std::map<std::string,Slot> slots_;
    struct Load {Slot slot;uint32_t row{},column{};};
    std::string definition(const std::string& name)const{const auto it=definitions_.find(name);return it==definitions_.end()?std::string{}:it->second;}
    std::optional<Load> load(const std::string& name,bool extracted)const{
        auto instruction=definition(name);uint32_t column{};std::smatch match;
        static const std::regex extract(R"(^extractvalue %dx\.types\.CBufRet\.f32 (%[-a-zA-Z$._0-9]+), ([0-3])(?:\s|$))");
        if(extracted){if(!std::regex_search(instruction,match,extract))return {};column=static_cast<uint32_t>(std::stoul(match[2]));instruction=definition(match[1]);}
        static const std::regex buffer(R"(@dx\.op\.cbufferLoadLegacy\.f32\(i32 59, %dx\.types\.Handle (%[-a-zA-Z$._0-9]+), i32 ([0-9]+)\))");
        if(!std::regex_search(instruction,match,buffer))return {};
        const auto row=static_cast<uint32_t>(std::stoul(match[2]));const auto handle=handles_.find(match[1]);
        if(handle==handles_.end())return {};const auto slot=slots_.find(handle->second);if(slot==slots_.end())return {};
        return Load{slot->second,row,column};
    }
    std::optional<std::array<std::string,3>> mad(const std::string& name)const{
        static const std::regex expression(R"(@dx\.op\.tertiary\.f32\(i32 46, float ([^,]+), float ([^,]+), float ([^\)]+)\))");
        std::smatch m;const auto text=definition(name);if(!std::regex_search(text,m,expression))return {};
        return std::array<std::string,3>{m[1],m[2],m[3]};
    }
public:
    Rule inspect(const std::string& ir){
        if(ir.empty()||ir.size()>2*1024*1024)return {};
        static const std::regex slot(R"re(!\d+ = !\{i32 (\d+), %(hostlayout\.(?:View|Primitive))\* undef, !"[^"]*", i32 (\d+), i32 (\d+), i32 1, i32 (\d+), null\})re");
        for(auto i=std::sregex_iterator(ir.begin(),ir.end(),slot);i!=std::sregex_iterator();++i)
            slots_[(*i)[1]]={static_cast<uint32_t>(std::stoul((*i)[4])),static_cast<uint32_t>(std::stoul((*i)[3])),static_cast<uint32_t>(std::stoul((*i)[5])),(*i)[2]};
        static const std::regex assignment(R"(^\s*(%[-a-zA-Z$._0-9]+)\s*=\s*(.+)$)");
        static const std::regex handle(R"(@dx\.op\.createHandle\(i32 57, i8 2, i32 (\d+), i32 \d+, i1 false\))");
        std::istringstream lines(ir);std::string line;std::smatch match;
        while(std::getline(lines,line))if(std::regex_match(line,match,assignment)){
            const std::string name=match[1],value=match[2];definitions_[name]=value;
            if(std::regex_search(value,match,handle))handles_[name]=match[1];
        }
        static const std::regex signature(R"re(!\d+ = !\{i32 (\d+), !"SV_Position", i8 9, i8 3,)re");
        const auto signatures=std::distance(std::sregex_iterator(ir.begin(),ir.end(),signature),std::sregex_iterator());
        if(signatures!=1||!std::regex_search(ir,match,signature))return {};
        const auto id=match[1].str();
        const std::regex stores("@dx\\.op\\.storeOutput\\.f32\\(i32 5, i32 "+id+", i32 0, i8 ([0-3]), float (%[-a-zA-Z$._0-9]+)\\)");
        std::array<bool,4> channels{};std::array<std::string,3> coordinates{};Rule rule;
        for(auto i=std::sregex_iterator(ir.begin(),ir.end(),stores);i!=std::sregex_iterator();++i){
            const auto channel=static_cast<uint32_t>(std::stoul((*i)[1]));if(channels[channel])return {};channels[channel]=true;
            auto tail=mad((*i)[2]);if(!tail||(*tail)[0]!="1.000000e+00")return {};
            const auto row3=load((*tail)[1],true);if(!row3||row3->row!=3||row3->column!=channel||row3->slot.type!="hostlayout.View"||
                (row3->slot.bytes!=5952&&row3->slot.bytes!=6016))return {};
            if(rule.view.bytes&&rule.view!=row3->slot)return {};rule.view=row3->slot;
            std::array<std::string,3> xyz{};
            for(int row=2;row>=1;--row){
                tail=mad((*tail)[2]);if(!tail)return {};const auto coefficient=load((*tail)[1],true);
                if(!coefficient||coefficient->row!=static_cast<uint32_t>(row)||coefficient->column!=channel||coefficient->slot!=rule.view)return {};
                xyz[static_cast<size_t>(row)]=(*tail)[0];
            }
            const auto first=definition((*tail)[2]);
            static const std::regex multiply(R"(^fmul(?: fast)? float (%[-a-zA-Z$._0-9]+), (%[-a-zA-Z$._0-9]+))");
            if(!std::regex_search(first,match,multiply))return {};
            const auto left=load(match[1],true),right=load(match[2],true);
            if(left&&left->row==0&&left->column==channel&&left->slot==rule.view)xyz[0]=match[2];
            else if(right&&right->row==0&&right->column==channel&&right->slot==rule.view)xyz[0]=match[1];else return {};
            if(coordinates[0].empty())coordinates=xyz;else if(coordinates!=xyz)return {};
        }
        for(const bool channel:channels)if(!channel)return {};
        std::vector<std::string> pending(coordinates.begin(),coordinates.end());std::set<std::string> visited;std::array<bool,4> model_rows{};bool pretranslation=false;
        static const std::regex dependency(R"(%[-a-zA-Z$._0-9]+)");
        while(!pending.empty()){
            const auto name=pending.back();pending.pop_back();if(!visited.insert(name).second)continue;
            const auto instruction=definition(name);if(instruction.empty())continue;
            if(const auto value=load(name,false)){
                if(value->slot==rule.view&&value->row==70)pretranslation=true;
                if(value->slot.type=="hostlayout.Primitive"&&value->slot.bytes==720&&value->row<4){
                    if(rule.model.bytes&&rule.model!=value->slot)return {};rule.model=value->slot;model_rows[value->row]=true;
                }
            }
            const auto code=instruction.substr(0,instruction.find(';'));
            for(auto i=std::sregex_iterator(code.begin(),code.end(),dependency);i!=std::sregex_iterator();++i)if(definitions_.contains(i->str()))pending.push_back(i->str());
        }
        rule.valid=pretranslation;for(const bool row:model_rows)rule.valid=rule.valid&&row;
        return rule;
    }
};
inline Rule inspect(const std::string& ir){return Source{}.inspect(ir);}
inline bool matrix_equal(const unsigned char* bytes,size_t size,size_t offset,const std::array<double,16>& expected){
    if(!bytes||offset>size||size-offset<64)return false;
    for(size_t i=0;i<16;++i){float actual{};std::memcpy(&actual,bytes+offset+i*4,4);
        const auto tolerance=i>=12&&i<15?std::max(0.1,std::abs(expected[i])*0.00001):0.001;
        if(!std::isfinite(actual)||!std::isfinite(expected[i])||std::abs(actual-expected[i])>tolerance)return false;
    }return true;
}
inline bool model_matches(const unsigned char* bytes,size_t size,const std::array<float,12>& t){
    for(const auto value:t)if(!std::isfinite(value))return false;
    const double x=t[0],y=t[1],z=t[2],w=t[3],sx=t[8],sy=t[9],sz=t[10];
    if(std::abs(x*x+y*y+z*z+w*w-1)>0.001||sx<=0||sy<=0||sz<=0)return false;
    return matrix_equal(bytes,size,0,{(1-2*(y*y+z*z))*sx,2*(x*y+z*w)*sx,2*(x*z-y*w)*sx,0,
        2*(x*y-z*w)*sy,(1-2*(x*x+z*z))*sy,2*(y*z+x*w)*sy,0,
        2*(x*z+y*w)*sz,2*(y*z-x*w)*sz,(1-2*(x*x+y*y))*sz,0,t[4],t[5],t[6],1});
}
inline std::optional<double> view_aspect(const std::array<float,16>& inverse,float width,float height){
    double right_squared{},up_squared{};
    for(size_t i=0;i<3;++i){right_squared+=static_cast<double>(inverse[i])*inverse[i];up_squared+=static_cast<double>(inverse[4+i])*inverse[4+i];}
    const double aspect=std::sqrt(right_squared/up_squared);
    // Internal render dimensions are rounded independently; projection keeps the camera aspect.
    if(!std::isfinite(aspect)||aspect<=0||std::abs(aspect*height-width)>1+aspect)return {};
    return aspect;
}
inline constexpr float idle_eye_tolerance_cm=0.35f;
inline bool view_matches(const unsigned char* bytes,size_t size,std::array<float,3> eye,const std::array<float,3>& rotation,float fov,float width,float height,float eye_tolerance_cm=0){
    if(!bytes||size<1136||!std::isfinite(fov)||fov<=5||fov>=175||!std::isfinite(width)||!std::isfinite(height)||width<=0||height<=0)return false;
    for(const auto v:eye)if(!std::isfinite(v))return false;for(const auto v:rotation)if(!std::isfinite(v))return false;
    constexpr double radians=3.14159265358979323846/180;
    const double p=rotation[0]*radians,y=rotation[1]*radians,r=rotation[2]*radians;
    std::array<float,16> inverse{};std::memcpy(inverse.data(),bytes+768,64);
    if(eye_tolerance_cm>0){
        double squared_distance{},squared_pretranslation_distance{};
        for(size_t i=0;i<3;++i){
            float translation{};std::memcpy(&translation,bytes+1120+i*4,4);
            const double delta=static_cast<double>(inverse[12+i])-eye[i];
            const double pretranslation_delta=static_cast<double>(translation)+eye[i];
            squared_distance+=delta*delta;
            squared_pretranslation_distance+=pretranslation_delta*pretranslation_delta;
            eye[i]=inverse[12+i];
        }
        const double limit=static_cast<double>(eye_tolerance_cm)*eye_tolerance_cm;
        if(!(squared_distance<=limit&&squared_pretranslation_distance<=limit))return false;
    }
    const auto actual_aspect=view_aspect(inverse,width,height);if(!actual_aspect)return false;
    const double cp=std::cos(p),sp=std::sin(p),cy=std::cos(y),sy=std::sin(y),cr=std::cos(r),sr=std::sin(r),t=std::tan(fov*radians/2),aspect=*actual_aspect;
    const std::array<double,3> right{sr*sp*cy-cr*sy,sr*sp*sy+cr*cy,-sr*cp},up{-(cr*sp*cy+sr*sy),cy*sr-cr*sp*sy,cr*cp},forward{cp*cy,cp*sy,sp};
    std::array<float,16> projection{};std::memcpy(projection.data(),bytes,64);
    double jitter_x{},jitter_y{};
    for(size_t i=0;i<3;++i){jitter_x+=(projection[i*4]-right[i]/t)*forward[i];jitter_y+=(projection[i*4+1]-up[i]*aspect/t)*forward[i];}
    if(!std::isfinite(jitter_x)||!std::isfinite(jitter_y)||std::abs(jitter_x)>4/width||std::abs(jitter_y)>4/height)return false;
    // The inverse center ray contains the same temporal jitter as the projection.
    if(!matrix_equal(bytes,size,768,{right[0]*t,right[1]*t,right[2]*t,0,up[0]*t/aspect,up[1]*t/aspect,up[2]*t/aspect,0,
        forward[0]-jitter_x*right[0]*t-jitter_y*up[0]*t/aspect,
        forward[1]-jitter_x*right[1]*t-jitter_y*up[1]*t/aspect,
        forward[2]-jitter_x*right[2]*t-jitter_y*up[2]*t/aspect,0,eye[0],eye[1],eye[2],1}))return false;
    for(size_t i=0;i<3;++i){
        if(!std::isfinite(projection[i*4])||!std::isfinite(projection[i*4+1])||!std::isfinite(projection[i*4+3])||
           std::abs(projection[i*4]-(right[i]/t+jitter_x*forward[i]))>0.001||std::abs(projection[i*4+1]-(up[i]*aspect/t+jitter_y*forward[i]))>0.001||
           projection[i*4+2]!=0||std::abs(projection[i*4+3]-forward[i])>0.001)return false;
        float translation{};std::memcpy(&translation,bytes+1120+i*4,4);
        if(!std::isfinite(translation)||std::abs(translation+eye[i])>std::max(0.1,std::abs(static_cast<double>(eye[i]))*0.00001))return false;
    }
    return projection[12]==0&&projection[13]==0&&std::isfinite(projection[14])&&projection[14]>0&&projection[14]<=1000&&projection[15]==0;
}
inline bool perspective_at_eye(const unsigned char* bytes,size_t size,const std::array<float,3>& eye,float fov,float width,float height,float eye_tolerance_cm=0){
    if(!bytes||size<1136)return false;
    std::array<float,16> inverse{};std::memcpy(inverse.data(),bytes+768,64);
    for(const auto value:inverse)if(!std::isfinite(value))return false;
    const auto aspect=view_aspect(inverse,width,height);if(!aspect)return false;
    constexpr double degrees=180.0/3.14159265358979323846;
    std::array<float,16> projection{};std::memcpy(projection.data(),bytes,64);
    const double z=projection[11];if(z< -1||z>1)return false;
    const double pitch=std::asin(z),yaw=std::atan2(projection[7],projection[3]);
    const double roll=std::atan2(-inverse[2],inverse[6]*(*aspect));
    const std::array<float,3> rotation{static_cast<float>(pitch*degrees),static_cast<float>(yaw*degrees),static_cast<float>(roll*degrees)};
    return view_matches(bytes,size,eye,rotation,fov,width,height,eye_tolerance_cm);
}
}
