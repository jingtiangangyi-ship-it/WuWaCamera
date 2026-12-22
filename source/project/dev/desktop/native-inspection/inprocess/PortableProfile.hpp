#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>
#include "PortableClientData.hpp"

namespace wuwa_portable {
using Address=uint32_t;
inline std::vector<unsigned char> unhex(const char* text){
    std::vector<unsigned char> out;const auto n=std::strlen(text);out.reserve(n/2);
    auto nibble=[](char c){return c<='9'?c-'0':c-'a'+10;};
    for(size_t i=0;i<n;i+=2)out.push_back(static_cast<unsigned char>((nibble(text[i])<<4)|nibble(text[i+1])));
    return out;
}
struct Section{Address begin{},end{};bool executable{},readonly{};};
struct Image{
    std::vector<unsigned char> bytes;std::vector<Section> sections;uint64_t base{};Address timestamp{},size{};
    template<class T>T get(size_t at)const{if(at>bytes.size()||sizeof(T)>bytes.size()-at)throw std::runtime_error("Portable image range rejected");T out{};std::memcpy(&out,bytes.data()+at,sizeof(out));return out;}
    void parse(){
        if(get<uint16_t>(0)!=0x5a4d)throw std::runtime_error("Portable image DOS header rejected");
        const auto pe=get<uint32_t>(0x3c);
        if(pe>0x1000||get<uint32_t>(pe)!=0x4550||get<uint16_t>(pe+4)!=0x8664||get<uint16_t>(pe+24)!=0x20b)
            throw std::runtime_error("Portable image PE contract rejected");
        const auto count=get<uint16_t>(pe+6),optional=get<uint16_t>(pe+20);timestamp=get<uint32_t>(pe+8);
        base=get<uint64_t>(pe+24+24);size=get<uint32_t>(pe+24+56);
        if(base!=0x140000000ULL||size>0x20000000||size<0x1000000||bytes.size()<size||count>32)
            throw std::runtime_error("Portable image layout rejected");
        sections.clear();
        for(unsigned i=0;i<count;++i){const auto at=pe+24+optional+i*40;const auto start=get<uint32_t>(at+12),length=get<uint32_t>(at+8),flags=get<uint32_t>(at+36);
            if(start>size||length>size-start)throw std::runtime_error("Portable section range rejected");
            sections.push_back({start,start+length,(flags&0x20000000)!=0,(flags&0x40000000)!=0&&(flags&0x80000000)==0});
        }
    }
    bool executable(Address at)const{for(const auto& s:sections)if(s.begin<=at&&at<s.end)return s.executable;return false;}
};
struct Pattern{
    std::vector<unsigned char> data,mask;size_t anchor{},length{};
    Pattern(const char* raw,const char* bits):data(unhex(raw)),mask(unhex(bits)){
        if(data.size()!=mask.size()||data.empty())throw std::runtime_error("Portable pattern rejected");
        for(size_t i=0;i<mask.size();){if(mask[i]!=255){++i;continue;}const auto start=i;while(i<mask.size()&&mask[i]==255)++i;
            if(i-start>length){anchor=start;length=i-start;}}
    }
    bool matches(const Image& image,size_t at)const{
        if(at>image.bytes.size()||data.size()>image.bytes.size()-at)return false;
        for(size_t i=0;i<data.size();++i)if((image.bytes[at+i]&mask[i])!=(data[i]&mask[i]))return false;
        return true;
    }
    std::vector<Address> find(const Image& image,bool executable)const{
        if(length<6)throw std::runtime_error("Portable anchor lacks discriminating bytes");
        std::vector<Address> out;
        for(const auto& s:image.sections){if(executable?!s.executable:!s.readonly||s.executable)continue;
            size_t at=s.begin;while(at+length<=s.end){
                const auto* first=static_cast<const unsigned char*>(std::memchr(image.bytes.data()+at,data[anchor],s.end-at));
                if(!first)break;at=static_cast<size_t>(first-image.bytes.data());
                if(at+length<=s.end&&std::memcmp(first,data.data()+anchor,length)==0&&at>=s.begin+anchor){
                    const auto start=at-anchor;
                    if(start+data.size()<=s.end&&matches(image,start)){out.push_back(static_cast<Address>(start));if(out.size()>1024)throw std::runtime_error("Portable pattern too ambiguous");}}
                ++at;
            }
        }
        return out;
    }
};
class Resolver{
    const Image& image_;std::map<Address,std::vector<Address>> candidates_;std::map<Address,Address> resolved_;
    std::map<Address,Pattern> patterns_;
    bool bind(Address key,Address value){
        if(!value||value>=image_.size)throw std::runtime_error("Portable reference outside image");
        if(const auto it=resolved_.find(key);it!=resolved_.end()){if(it->second!=value)throw std::runtime_error("Portable reference conflict");return false;}
        if(const auto it=candidates_.find(key);it!=candidates_.end()&&std::find(it->second.begin(),it->second.end(),value)==it->second.end())
            throw std::runtime_error("Portable reference fails code or string contract");
        if(const auto it=patterns_.find(key);it!=patterns_.end()&&!it->second.matches(image_,value))throw std::runtime_error("Portable callee contract changed: "+std::to_string(key));
        resolved_[key]=value;return true;
    }
    bool contains(Address key,Address value)const{
        if(const auto it=resolved_.find(key);it!=resolved_.end())return it->second==value;
        if(const auto it=candidates_.find(key);it!=candidates_.end())return std::find(it->second.begin(),it->second.end(),value)!=it->second.end();
        const auto it=patterns_.find(key);return it!=patterns_.end()&&it->second.matches(image_,value);
    }
public:
    explicit Resolver(const Image& image):image_(image){}
    std::map<Address,Address> run(){
        for(const auto& c:wuwa_portable_data::code){Pattern p(c.data,c.mask);patterns_.emplace(c.key,p);if(!c.search)continue;auto values=p.find(image_,true);
            if(values.empty())throw std::runtime_error("Portable code missing: "+std::to_string(c.key));candidates_[c.key]=std::move(values);}
        for(const auto& c:wuwa_portable_data::strings){Pattern p(c.data,c.mask);patterns_.emplace(c.key,p);if(!c.search)continue;auto values=p.find(image_,false);
            if(values.empty())throw std::runtime_error("Portable string missing: "+std::to_string(c.key));candidates_[c.key]=std::move(values);}
        for(const auto& [key,values]:candidates_)if(values.size()==1)bind(key,values[0]);
        for(unsigned pass=0;pass<16;++pass){bool changed=false;
            for(auto& [key,values]:candidates_)if(!resolved_.contains(key)){
                std::vector<Address> valid;
                for(auto value:values){bool accepted=true;
                    for(const auto& link:wuwa_portable_data::links)if(link.source==key){
                        const auto at=value+link.offset;const int64_t disp=link.width==4?image_.get<int32_t>(at+link.disp):image_.get<int8_t>(at+link.disp);
                        const auto target=static_cast<int64_t>(at)+link.length+disp;
                        if((resolved_.contains(link.target)||patterns_.contains(link.target))&&(target<=0||target>=image_.size||!contains(link.target,static_cast<Address>(target)))){accepted=false;break;}
                    }
                    if(accepted)valid.push_back(value);
                }
                if(valid.empty())throw std::runtime_error("Portable reference graph rejected: "+std::to_string(key));
                if(valid.size()==1)changed=bind(key,valid[0])||changed;
                values=std::move(valid);
            }
            for(const auto& point:wuwa_portable_data::points){const auto it=resolved_.find(point.source);if(it!=resolved_.end())changed=bind(point.target,it->second+point.offset)||changed;}
            for(const auto& link:wuwa_portable_data::links){const auto it=resolved_.find(link.source);if(it==resolved_.end())continue;
                const auto at=it->second+link.offset;int64_t disp{};
                if(link.width==4)disp=image_.get<int32_t>(at+link.disp);else if(link.width==1)disp=image_.get<int8_t>(at+link.disp);else throw std::runtime_error("Portable displacement rejected");
                const auto target=static_cast<int64_t>(at)+link.length+disp;
                if(target<=0||target>=image_.size)throw std::runtime_error("Portable relative target rejected");
                changed=bind(link.target,static_cast<Address>(target))||changed;
            }
            for(const auto& table:wuwa_portable_data::tables){
                std::vector<Address> found;
                for(const auto& section:image_.sections){if(!section.readonly||section.executable)continue;
                    for(Address at=section.begin;at+table.extent<=section.end;at+=8){bool valid=true;
                        for(size_t i=0;i<table.count;++i){const auto& edge=wuwa_portable_data::edges[table.first+i];const auto pointer=image_.get<uint64_t>(at+edge.offset);
                            if(pointer<image_.base||pointer-image_.base<edge.delta||pointer-image_.base>=image_.size||
                               !contains(edge.target,static_cast<Address>(pointer-image_.base-edge.delta))){valid=false;break;}}
                        if(valid){found.push_back(at);if(found.size()>1024)throw std::runtime_error("Portable table too ambiguous");}
                    }
                }
                if(found.size()==1){changed=bind(table.key,found[0])||changed;
                    for(size_t i=0;i<table.count;++i){const auto& edge=wuwa_portable_data::edges[table.first+i];changed=bind(edge.target,static_cast<Address>(image_.get<uint64_t>(found[0]+edge.offset)-image_.base-edge.delta))||changed;}}
                else if(resolved_.contains(table.key)){
                    const auto target=resolved_.at(table.key);if(std::find(found.begin(),found.end(),target)==found.end())throw std::runtime_error("Portable table disagrees with code reference");
                    for(size_t i=0;i<table.count;++i){const auto& edge=wuwa_portable_data::edges[table.first+i];changed=bind(edge.target,static_cast<Address>(image_.get<uint64_t>(target+edge.offset)-image_.base-edge.delta))||changed;}
                }
            }
            if(!changed)break;
        }
        for(const auto& point:wuwa_portable_data::points)if(!resolved_.contains(point.target)){
            std::string message="Portable address unresolved: "+std::to_string(point.target)+" candidates";
            for(auto value:candidates_[point.source])message+=" "+std::to_string(value);
            throw std::runtime_error(message);
        }
        // Verify complete reviewed ranges after locating, not just their search anchors.
        for(const auto& range:wuwa_portable_data::contracts){const auto it=resolved_.find(range.key);
            if(it==resolved_.end()||!Pattern(range.data,range.mask).matches(image_,it->second))throw std::runtime_error("Portable full contract changed: "+std::to_string(range.key));}
        for(const auto& p:wuwa_portable_data::pointers){
            if(!resolved_.contains(p.source)||!resolved_.contains(p.target)||image_.get<uint64_t>(resolved_.at(p.source)+p.offset)!=image_.base+resolved_.at(p.target))
                throw std::runtime_error("Portable typed pointer contract changed: "+std::to_string(p.source));
        }
        return resolved_;
    }
};
}
