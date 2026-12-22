#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>
#include "AutoSkin.hpp"
#include "AutoSkinReferences.inc"
#include <toml.hpp>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>

namespace wuwa_auto_skin {
Service service;
namespace {
float dot(Point a,Point b){float out{};for(size_t i=0;i<3;++i)out+=a[i]*b[i];return out;}
Point sub(Point a,Point b){for(size_t i=0;i<3;++i)a[i]-=b[i];return a;}
using Stamp=std::pair<std::filesystem::file_time_type,uintmax_t>;
thread_local std::map<std::filesystem::path,Stamp> read_stamps;
std::vector<unsigned char> bytes(const std::filesystem::path& path){
    const auto before=std::filesystem::last_write_time(path);
    std::ifstream stream(path,std::ios::binary|std::ios::ate);
    if(!stream)throw std::runtime_error("BUFFER_OPEN_FAILED");
    const auto size=stream.tellg();if(size<=0||size>64*1024*1024)throw std::runtime_error("BUFFER_SIZE_UNSUPPORTED");
    std::vector<unsigned char> out(static_cast<size_t>(size));stream.seekg(0);stream.read(reinterpret_cast<char*>(out.data()),size);
    if(!stream)throw std::runtime_error("BUFFER_READ_FAILED");
    const Stamp stamp{std::filesystem::last_write_time(path),std::filesystem::file_size(path)};
    if(stamp.first!=before||stamp.second!=out.size()||(read_stamps.contains(path)&&read_stamps.at(path)!=stamp))throw std::runtime_error("FILES_CHANGED_DURING_READ");
    read_stamps[path]=stamp;return out;
}
toml::table document(const std::filesystem::path& path){
    const auto data=bytes(path);return toml::parse(std::string_view(reinterpret_cast<const char*>(data.data()),data.size()));
}
uint32_t number(toml::node_view<const toml::node> node){const auto n=node.value<int64_t>();if(!n||*n<0||*n>UINT32_MAX)throw std::runtime_error("INVALID_UNSIGNED_METADATA");return static_cast<uint32_t>(*n);}
std::string text(toml::node_view<const toml::node> node){const auto s=node.value<std::string>();if(!s)throw std::runtime_error("MISSING_STRING_METADATA");return *s;}
std::wstring widen(const std::string& s){
    const int count=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),static_cast<int>(s.size()),nullptr,0);
    std::wstring out(static_cast<size_t>(count),0);if(count)MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),static_cast<int>(s.size()),out.data(),count);return out;
}
std::filesystem::path library(){
    wchar_t roaming[32768]{};if(!GetEnvironmentVariableW(L"APPDATA",roaming,32768))return {};
    const auto settings=std::filesystem::path(roaming)/L"Overtone/settings.ini";
    wchar_t value[32768]{};GetPrivateProfileStringW(L"Game.wuwa",L"Library",L"",value,32768,settings.c_str());return value;
}
const toml::table& table(toml::node_view<const toml::node> node){if(const auto* t=node.as_table())return *t;throw std::runtime_error("MISSING_TABLE_METADATA");}
const toml::table& table(const toml::node& node){if(const auto* t=node.as_table())return *t;throw std::runtime_error("INVALID_TABLE_METADATA");}
const toml::array& array(toml::node_view<const toml::node> node){if(const auto* a=node.as_array())return *a;throw std::runtime_error("MISSING_ARRAY_METADATA");}
std::vector<const toml::table*> components(const toml::table& mesh){
    std::map<uint32_t,const toml::table*> sorted;
    for(const auto& [key,value]:table(mesh["component"])){
        const auto s=std::string(key.str());size_t consumed{};const auto id=std::stoul(s,&consumed);
        if(consumed!=s.size()||id>UINT32_MAX||!value.is_table())throw std::runtime_error("INVALID_COMPONENT");
        sorted.emplace(static_cast<uint32_t>(id),value.as_table());
    }
    std::vector<const toml::table*> out;for(const auto& [id,value]:sorted){(void)id;out.push_back(value);}return out;
}
const Reference* find_reference(const std::vector<const toml::table*>& parts){
    const Reference* result{};
    for(const auto& ref:references){
        if(parts.size()!=ref.sections.size())continue;bool matched=true;
        for(size_t i=0;i<parts.size();++i){const auto& section=ref.sections[i];const auto& part=*parts[i];
            if(number(part["replaces"]["first"])!=section.first||number(part["replaces"]["count"])!=section.count||number(part["vertex_groups"]["count"])!=section.groups){matched=false;break;}}
        if(matched){if(result)throw std::runtime_error("AMBIGUOUS_REFERENCE_LAYOUT");result=&ref;}
    }
    return result;
}
const Reference& reference(const std::vector<const toml::table*>& parts){
    const auto* result=find_reference(parts);if(!result)throw std::runtime_error("UNKNOWN_REFERENCE_LAYOUT");return *result;
}
struct Gate {std::set<std::string> controlled,shown;};
std::vector<Gate> gates(const toml::table& desc,const toml::table& export_data,const toml::table& state){
    for(const auto* key:{"when","rule","slider","outfit"})if(desc.contains(key))throw std::runtime_error("CONDITIONAL_SELECTION_UNSUPPORTED");
    for(const auto* key:{"mesh","piece"})if(const auto* entries=desc[key].as_table())for(const auto& [name,value]:*entries){
        (void)name;if(const auto* entry=value.as_table())if(entry->contains("when")||entry->contains("cut"))throw std::runtime_error("CONDITIONAL_PIECE_UNSUPPORTED");}
    std::vector<Gate> out;const auto* options=desc["option"].as_table();if(!options)return out;
    for(const auto& [key,node]:*options){
        const auto& option=table(node);const auto name=key.str();std::vector<std::string> choices;
        const auto* declared=option["choices"].as_array();
        if(declared)for(const auto& choice:*declared){if(const auto n=choice.value<int64_t>())choices.push_back(std::to_string(*n));else choices.push_back(choice.value<std::string>().value());}
        else choices={"off","on"};
        if(choices.empty())throw std::runtime_error("EMPTY_SWITCH_CHOICES");
        std::string chosen=declared?choices[0]:"on";
        if(const auto n=option["default"].value<int64_t>())chosen=std::to_string(*n);
        else if(const auto s=option["default"].value<std::string>())chosen=*s;
        const auto meta=export_data["option"][name];const auto variable=meta["variable"].value<std::string>();
        if(variable)if(const auto value=state["chosen"][*variable].value<double>()){
            bool found=false;for(size_t i=0;i<choices.size();++i){const auto& choice=choices[i];double numeric{};
                if(const auto n=meta["values"][choice].value<double>())numeric=*n;
                else if(choice=="on")numeric=1;else if(choice=="off")numeric=0;
                else {try{size_t consumed{};numeric=std::stod(choice,&consumed);if(consumed!=choice.size())numeric=static_cast<double>(i);}catch(const std::invalid_argument&){numeric=static_cast<double>(i);}}
                if(numeric==*value){if(found)throw std::runtime_error("AMBIGUOUS_SWITCH_VALUE");chosen=choice;found=true;}}
            if(!found)throw std::runtime_error("UNKNOWN_SWITCH_VALUE");
        }
        Gate gate;
        for(const auto& choice:choices)if(const auto* show=option[choice]["show"].as_array())for(const auto& item:*show){
            const auto piece=item.value<std::string>().value();
            gate.controlled.insert(piece);if(choice==chosen)gate.shown.insert(piece);}
        out.push_back(std::move(gate));
    }return out;
}
bool selected(const std::string& piece,size_t component,const std::string& mesh,const std::vector<Gate>& switches,const toml::table& profile){
    const auto qualified=std::to_string(component)+"/"+piece;
    const auto mesh_qualified=mesh+" "+qualified;
    if(const auto* manual=profile["pieces"].as_array())if(std::none_of(manual->begin(),manual->end(),[&](const auto& node){const auto s=node.template value<std::string>();return s&&(*s==piece||*s==qualified||*s==mesh_qualified);}))return false;
    for(const auto& gate:switches)if((gate.controlled.contains(piece)||gate.controlled.contains(qualified)||gate.controlled.contains(mesh_qualified))&&!gate.shown.contains(piece)&&!gate.shown.contains(qualified)&&!gate.shown.contains(mesh_qualified))return false;
    return true;
}
std::filesystem::path buffer_path(const std::filesystem::path& folder,const toml::table& mesh,const char* key,const char* format,uint32_t stride){
    const auto b=mesh["buffers"][key];if(text(b["format"])!=format||number(b["stride"])!=stride)throw std::runtime_error("UNSUPPORTED_BUFFER_LAYOUT");
    const auto file=text(b["file"]);return folder/std::u8string(reinterpret_cast<const char8_t*>(file.data()),file.size());
}
Plan prepare(const std::filesystem::path& folder,const std::string& mesh_name,const toml::table& mesh,const toml::table& desc,const toml::table& profile,const std::vector<Gate>& switches,std::vector<std::filesystem::path>& watched){
    const auto parts=components(mesh);const auto& ref=reference(parts);
    const auto ppath=buffer_path(folder,mesh,"position","DXGI_FORMAT_R32G32B32_FLOAT",12),
               bpath=buffer_path(folder,mesh,"blend","DXGI_FORMAT_R8_UINT",number(mesh["buffers"]["blend"]["stride"])),
               ipath=buffer_path(folder,mesh,"index","DXGI_FORMAT_R32_UINT",12);
    watched.insert(watched.end(),{ppath,bpath,ipath});const auto pbytes=bytes(ppath),bbytes=bytes(bpath);
    const auto count=number(mesh["vertices"]);
    const auto blend_stride=number(mesh["buffers"]["blend"]["stride"]);
    if(blend_stride!=8&&blend_stride!=16)throw std::runtime_error("UNSUPPORTED_BLEND_STRIDE");
    if(pbytes.size()!=static_cast<size_t>(count)*12||bbytes.size()!=static_cast<size_t>(count)*blend_stride)throw std::runtime_error("VERTEX_SIZE_MISMATCH");
    std::vector<Point> points(count);std::memcpy(points.data(),pbytes.data(),pbytes.size());
    std::vector<std::array<uint8_t,16>> blend(count);const auto influences=blend_stride/2;
    for(size_t i=0;i<count;++i){std::memcpy(blend[i].data(),bbytes.data()+i*blend_stride,influences);std::memcpy(blend[i].data()+8,bbytes.data()+i*blend_stride+influences,influences);}
    for(const auto& point:points)for(const auto value:point)if(!std::isfinite(value))throw std::runtime_error("NONFINITE_POSITION");
    for(const auto& weights:blend){unsigned sum{};for(size_t i=8;i<16;++i)sum+=weights[i];if(sum!=255)throw std::runtime_error("UNNORMALIZED_BLEND_WEIGHTS");}
    std::vector<uint8_t> group_flags(number(mesh["vertex_groups"])),covered_groups(group_flags.size());size_t base{};
    for(size_t i=0;i<parts.size();++i){const auto begin=number((*parts[i])["vertex_groups"]["first"]),n=ref.sections[i].groups;
        if(begin>group_flags.size()||n>group_flags.size()-begin)throw std::runtime_error("INVALID_GROUP_RANGE");
        for(size_t b=0;b<n;++b){if(covered_groups[begin+b]++)throw std::runtime_error("OVERLAPPING_GROUP_RANGES");group_flags[begin+b]=ref.groups[base+b];}base+=n;}
    if(std::find(covered_groups.begin(),covered_groups.end(),0)!=covered_groups.end())throw std::runtime_error("INCOMPLETE_GROUP_PALETTE");
    const auto filename=folder.filename().u8string();
    Plan plan;plan.family=ref.family;plan.label=desc["name"].value_or(std::string(reinterpret_cast<const char*>(filename.data()),filename.size()))+"/"+mesh_name;plan.indices=bytes(ipath);
    if(plan.indices.size()%12||plan.indices.size()>4*1024*1024)throw std::runtime_error("INDEX_SIZE_UNSUPPORTED");
    std::vector<uint32_t> indices(plan.indices.size()/4);std::memcpy(indices.data(),plan.indices.data(),plan.indices.size());
    if(std::any_of(indices.begin(),indices.end(),[&](auto id){return id>=count;}))throw std::runtime_error("INDEX_OUT_OF_RANGE");
    plan.tags.resize(indices.size()/3);std::vector<uint8_t> covered(plan.tags.size());
    for(size_t i=0;i<parts.size();++i){const auto& part=*parts[i];const auto* runs=part["runs"].as_array();if(!runs)continue;
        std::vector<uint8_t> palette;for(const auto& group:array(part["bones"])){const auto id=group.value<int64_t>();if(!id||*id<0||static_cast<uint64_t>(*id)>=group_flags.size())throw std::runtime_error("INVALID_GROUP_ID");palette.push_back(group_flags[static_cast<size_t>(*id)]);}
        for(const auto& node:*runs){const auto& run=table(node);const auto& at=array(run["at"]);if(at.size()!=2)throw std::runtime_error("INVALID_RUN_RANGE");
            const auto first=number(toml::node_view<const toml::node>(&at[0])),n=number(toml::node_view<const toml::node>(&at[1]));
            if(first%3||n%3||!n||first>indices.size()||n>indices.size()-first)throw std::runtime_error("INVALID_RUN_RANGE");
            const auto tags=classify(points,std::span(indices).subspan(first,n),blend,palette,ref.neck,ref.head);
            for(size_t t=0;t<tags.size();++t){const auto dest=first/3+t;if(covered[dest]++)throw std::runtime_error("OVERLAPPING_RUNS");plan.tags[dest]=tags[t];}
            plan.runs.push_back({first,n,selected(text(run["piece"]),i,mesh_name,switches,profile)});
        }
    }
    if(std::find(covered.begin(),covered.end(),0)!=covered.end())throw std::runtime_error("INCOMPLETE_RUN_COVERAGE");return plan;
}
std::vector<Stamp> stamps(const std::vector<std::filesystem::path>& paths){std::vector<Stamp> out;for(const auto& path:paths){std::error_code error;const auto time=std::filesystem::last_write_time(path,error);out.emplace_back(error?std::filesystem::file_time_type::min():time,error?0:std::filesystem::file_size(path,error));}return out;}
}

std::wstring label_for_ui(const std::string& value){return widen(value);}

std::vector<uint8_t> classify(std::span<const Point> points,std::span<const uint32_t> triangles,std::span<const std::array<uint8_t,16>> blend,std::span<const uint8_t> palette,const Point& neck,const Point& head){
    if(points.size()!=blend.size()||triangles.size()%3)throw std::runtime_error("INVALID_CLASSIFIER_INPUT");
    Point axis=sub(head,neck),middle{};const float length=std::sqrt(dot(axis,axis));if(!(length>0))throw std::runtime_error("INVALID_HEAD_FRAME");
    for(size_t j=0;j<3;++j){axis[j]/=length;middle[j]=(neck[j]+head[j])*0.5f;}
    struct Influence {float head{},hair{},neck{};};std::vector<Influence> weights(points.size());
    for(const auto id:triangles){if(id>=points.size())throw std::runtime_error("CLASSIFIER_INDEX_OUT_OF_RANGE");auto& w=weights[id];w={};
        for(size_t b=0;b<8;++b){const auto amount=blend[id][b+8];if(!amount)continue;const auto bone=blend[id][b];if(bone>=palette.size())throw std::runtime_error("BLEND_PALETTE_OUT_OF_RANGE");const auto flags=palette[bone];const float value=amount/255.0f;
            if(flags&1)w.head+=value;if(flags&2)w.hair+=value;if(flags&4)w.neck+=value;}}
    const auto n=triangles.size()/3;std::vector<uint8_t> tags(n);std::vector<float> hair(n);std::vector<size_t> parent(n);std::map<Point,uint32_t> welded;
    std::map<std::pair<uint32_t,uint32_t>,size_t> edges;
    const auto root=[&](size_t id){while(parent[id]!=id){parent[id]=parent[parent[id]];id=parent[id];}return id;};
    for(size_t t=0;t<n;++t){parent[t]=t;Point center{};float h{},neck_w{};std::array<uint32_t,3> ids{};
        for(size_t v=0;v<3;++v){const auto id=triangles[t*3+v];const auto& point=points[id];for(size_t j=0;j<3;++j)center[j]+=point[j]/3;h+=weights[id].head/3;hair[t]+=weights[id].hair/3;neck_w+=weights[id].neck/3;
            auto [it,inserted]=welded.try_emplace(point,static_cast<uint32_t>(welded.size()));(void)inserted;ids[v]=it->second;}
        if(h>=0.5f&&dot(sub(center,middle),axis)>=0)tags[t]|=1;if(hair[t]>=0.5f)tags[t]|=2;
        if((h>0&&h<0.5f)||(hair[t]>0&&hair[t]<0.5f))tags[t]|=4;
        if(h+neck_w<0.95f)continue;
        for(size_t v=0;v<3;++v){auto a=ids[v],b=ids[(v+1)%3];if(a==b)continue;if(a>b)std::swap(a,b);
            const auto [it,added]=edges.try_emplace(std::pair{a,b},t);if(!added){const auto l=root(t),r=root(it->second);parent[l]=r;}}
    }
    struct Group {float hair{};size_t count{};bool seed{};};std::vector<Group> groups(n);
    for(size_t t=0;t<n;++t){auto& group=groups[root(t)];group.hair+=hair[t];++group.count;group.seed|=(tags[t]&2)!=0;}
    for(size_t t=0;t<n;++t){const auto& group=groups[root(t)];if(group.seed&&group.hair/static_cast<float>(group.count)>=0.5f)tags[t]|=2;}
    return tags;
}
void Service::start(){std::scoped_lock lock(mutex_);if(worker_.joinable())return;stopping_=false;worker_=std::thread([this]{run();});}
void Service::stop(){{std::scoped_lock lock(mutex_);stopping_=true;}changed_.notify_all();if(worker_.joinable())worker_.join();}
void Service::report(std::ostream& out)const{
    const auto current=snapshot();toml::array plans,failures;
    for(const auto& plan:current->plans)plans.push_back(toml::table{{"family",plan.family},{"label",plan.label},{"index_bytes",static_cast<int64_t>(plan.indices.size())}});
    for(const auto& failure:current->failures){toml::array families;for(const auto family:failure.families)families.push_back(family);failures.push_back(toml::table{{"label",failure.label},{"error",failure.error},{"families",std::move(families)}});}
    std::ostringstream formatted;formatted<<toml::json_formatter(toml::table{{"revision",static_cast<int64_t>(current->revision)},{"error",current->error},{"plans",std::move(plans)},{"failures",std::move(failures)}});
    auto json=formatted.str();std::erase(json,'\r');std::erase(json,'\n');out<<json;
}
void Service::run(){
    std::vector<std::filesystem::path> watched;std::vector<Stamp> previous;std::filesystem::path previous_library;uint64_t revision{},plan_id{};
    for(;;){
        try{
            const auto folder=library();
            const auto profile_path=folder/L"overtone.profile.toml";
            // Overtone can leave Library configured after the library is removed.
            // An absent profile must not block native topology or retain a previous skin.
            if(folder.empty()||!std::filesystem::exists(profile_path)){
                if(!revision||!previous_library.empty()||!snapshot_.load()->error.empty()){
                    previous_library.clear();watched.clear();previous.clear();read_stamps.clear();
                    auto inactive=std::make_shared<Snapshot>();
                    inactive->revision=++revision;
                    snapshot_=inactive;
                    for(auto& active:active_families)active=false;
                    publish_status(L"自动皮肤：未检测到 Overtone 皮肤配置");
                }
            }
            else if(folder!=previous_library||stamps(watched)!=previous){
                read_stamps.clear();
                previous_library=folder;watched={profile_path};auto next=std::make_shared<Snapshot>();next->revision=++revision;
                publish_status(L"自动皮肤：正在分析");
                // Revoke the old family before reading changing files; no old result authorizes a new skin.
                auto pending=std::make_shared<Snapshot>(*snapshot_.load());pending->revision=revision;pending->plans.clear();pending->error="PREPARING";snapshot_=pending;
                const auto profile=document(watched[0]);if(number(profile["version"])!=2)throw std::runtime_error("PROFILE_VERSION_UNSUPPORTED");
                std::map<std::string,std::vector<std::filesystem::path>> descriptions;
                for(const auto& item:std::filesystem::recursive_directory_iterator(folder)){
                    if(item.path().filename()!=L"overtone.mod.toml")continue;bool internal=false;for(const auto& part:item.path().lexically_relative(folder))if(part==L".overtone"){internal=true;break;}if(internal)continue;
                    const auto desc=document(item.path());descriptions[text(desc["id"])].push_back(item.path());
                }
                for(const auto& node:array(profile["drawn"]["selected"])){
                    const auto& chosen=table(node);const auto start=next->plans.size();Failure failure;failure.label=text(chosen["id"]);
                    try{
                    const auto& matches=descriptions[failure.label];if(matches.size()!=1)throw std::runtime_error("SELECTED_MOD_ID_NOT_UNIQUE");
                    const auto desc_path=matches[0],mod_folder=desc_path.parent_path(),export_path=mod_folder/L".overtone/export.toml",state_path=mod_folder/L".overtone/state.toml";
                    watched.insert(watched.end(),{desc_path,export_path,state_path});const auto desc=document(desc_path),export_data=document(export_path);
                    const auto filename=mod_folder.filename().u8string();failure.label=desc["name"].value_or(std::string(reinterpret_cast<const char*>(filename.data()),filename.size()));
                    for(const auto& [name,value]:table(export_data["mesh"])){
                        (void)name;const auto& mesh=table(value);if(!mesh.contains("buffers"))continue;
                        if(const auto* ref=find_reference(components(mesh)))if(std::find(failure.families.begin(),failure.families.end(),ref->family)==failure.families.end())failure.families.push_back(ref->family);
                    }
                    for(const auto family:failure.families)if(std::find(next->families.begin(),next->families.end(),family)==next->families.end())next->families.push_back(family);
                    if(number(desc["format"])!=63||number(export_data["export"])!=26)throw std::runtime_error("MOD_FORMAT_UNSUPPORTED");
                    const auto state=std::filesystem::exists(state_path)?document(state_path):toml::table{};
                    const auto switches=gates(desc,export_data,state);
                    for(const auto& [name,value]:table(export_data["mesh"])){
                        const auto& mesh=table(value);if(!mesh.contains("buffers"))continue;
                        try{
                        auto plan=prepare(mod_folder,std::string(name.str()),mesh,desc,chosen,switches,watched);plan.id=++plan_id;
                        if(std::find(next->families.begin(),next->families.end(),plan.family)==next->families.end())next->families.push_back(plan.family);
                        next->plans.push_back(std::move(plan));
                        }catch(const std::exception& error){
                            if(std::string_view(error.what())=="FILES_CHANGED_DURING_READ")throw;
                            next->failures.push_back({failure.label+"/"+std::string(name.str()),error.what(),failure.families});
                        }
                    }
                    }catch(const std::exception& error){
                        if(std::string_view(error.what())=="FILES_CHANGED_DURING_READ")throw;
                        next->plans.resize(start);failure.error=error.what();next->failures.push_back(std::move(failure));
                    }
                }
                // Multiple complete replacements of the same family need a composition contract.
                for(const auto family:next->families)if(std::count_if(next->plans.begin(),next->plans.end(),[&](const Plan& p){return p.family==family;})>1){
                    next->failures.push_back({"family "+std::to_string(family),"MULTIPLE_MESH_COMPOSITION_UNSUPPORTED",{family}});
                    std::erase_if(next->plans,[&](const Plan& p){return p.family==family;});
                }
                for(const auto& [path,stamp]:read_stamps)if(stamps({path})[0]!=stamp)throw std::runtime_error("FILES_CHANGED_DURING_READ");
                previous=stamps(watched);snapshot_=next;
                for(size_t i=0;i<active_families.size();++i)active_families[i]=std::find(next->families.begin(),next->families.end(),static_cast<uint32_t>(i))!=next->families.end();
                if(!next->failures.empty())publish_status(L"自动皮肤：可分析 "+std::to_wstring(next->plans.size())+L"，未支持 "+std::to_wstring(next->failures.size())+L" · "+widen(next->failures.front().label)+L" · "+widen(next->failures.front().error));
                else publish_status(next->plans.empty()?L"自动皮肤：当前未启用皮肤":L"自动皮肤：等待完整 CPU 索引及主画面确认；不读回显存");
            }
        }catch(const std::exception& error){
            auto failed=std::make_shared<Snapshot>(*snapshot_.load());failed->revision=++revision;failed->plans.clear();failed->error=error.what();snapshot_=failed;
            publish_status(L"自动皮肤：未支持 · "+widen(error.what()));
            previous=std::string_view(error.what())=="FILES_CHANGED_DURING_READ"?std::vector<Stamp>{}:stamps(watched);
        }
        std::unique_lock lock(mutex_);if(changed_.wait_for(lock,std::chrono::seconds(1),[&]{return stopping_;}))return;
    }
}
}
