#pragma once
#include "RuntimeDiagnosticIdentity.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <charconv>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <regex>
#include <sstream>
#include <string>
#include <vector>

namespace wuwa_log {
enum class Topic:size_t {session,addon,bridge,attempt,camera,hud,render,marker,sensory,bone_host};
inline constexpr std::array<const char*,10> names{"session","addon","bridge","attempt","camera","hud","render","marker","sensory","bone_host"};
inline constexpr size_t log_limit=2*1024*1024;
class Sink {
    std::mutex mutex_;
    std::filesystem::path path_;
    std::array<std::string,names.size()> latest_;
    size_t bytes_{},limit_{log_limit};
    std::atomic<bool> detailed_{};
    std::atomic<uint64_t> failures_{};
    bool fail() noexcept {++failures_;OutputDebugStringA("WuWaCamera: diagnostic log I/O failed\n");return false;}
    void prune_legacy_backup() noexcept {
        const auto previous=path_.wstring()+L".1";
        const auto attrs=GetFileAttributesW(previous.c_str());
        if(attrs!=INVALID_FILE_ATTRIBUTES&&!(attrs&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))){
            std::error_code ec;
            std::filesystem::remove(previous,ec);
        }
    }
public:
    // One sink is shared by all add-on translation units. No render callback
    // writes here: its existing report worker remains the I/O boundary.
    bool initialize(const std::filesystem::path& directory,bool detailed,size_t limit=log_limit) noexcept {
        try{
            std::scoped_lock lock(mutex_);if(!path_.empty())return true;
            limit_=limit;detailed_=detailed;path_=directory/L"WuWaCamera.log";
            prune_legacy_backup();
            bytes_=0;
            std::ofstream file(path_,std::ios::binary|std::ios::trunc);
            if(!file){path_.clear();return fail();}return true;
        }catch(...){path_.clear();return fail();}
    }
    bool detailed()const{return detailed_.load();}
    uint64_t failures()const{return failures_.load();}
    bool write(Topic topic,std::string data) noexcept {
        try{
            std::scoped_lock lock(mutex_);if(path_.empty())return fail();
            while(!data.empty()&&(data.back()=='\n'||data.back()=='\r'))data.pop_back();
            // Preserve the original standalone reports independently of the
            // convenience log's record cap. The export includes both forms.
            if(detailed_){
                const wchar_t* name=topic==Topic::addon?L"WuWaCamera-addon-status.json":
                    topic==Topic::bridge?L"WuWaCamera-reshade-bridge.json":topic==Topic::hud?L"WuWaHud-status.json":
                    topic==Topic::render?L"WuWaCamera-transparency.json":nullptr;
                auto report=name?path_.parent_path()/name:std::filesystem::path{};
                if(topic==Topic::marker)report=path_.parent_path()/L"WuWaCameraData"/(L"head-mask-p"+std::to_wstring(GetCurrentProcessId()))/L"status.json";
                if(!report.empty()){
                    std::ofstream full(report,std::ios::binary|std::ios::trunc);full<<data<<'\n';full.close();if(!full)fail();
                }
            }
            // Allow large camera telemetry snapshots inside the compact 2 MiB single log.
            if(data.size()>limit_/3)return fail();
            const auto index=static_cast<size_t>(topic);
            std::string line="{\"event\":\""+std::string(names.at(index))+"\",\"diagnostic_write_failures\":"+
                std::to_string(failures_.load())+",\"data\":"+data+"}\n";
            latest_[index]=line;
            if(bytes_+line.size()>limit_){
                bytes_=0;
                std::ofstream file(path_,std::ios::binary|std::ios::trunc);
                // Keep a single compact log file by rewriting the latest component snapshots in place.
                for(const auto& snapshot:latest_){file<<snapshot;bytes_+=snapshot.size();}
                file.close();return file?true:fail();
            }
            std::ofstream file(path_,std::ios::binary|std::ios::app);file<<line;file.close();
            if(!file)return fail();bytes_+=line.size();return true;
        }catch(...){return fail();}
    }
};
inline Sink sink;

inline bool ordinary(const std::filesystem::path& path){
    const auto attrs=GetFileAttributesW(path.c_str());
    return attrs!=INVALID_FILE_ATTRIBUTES&&!(attrs&FILE_ATTRIBUTE_REPARSE_POINT);
}
inline bool inactive(DWORD pid){
    if(pid==GetCurrentProcessId())return false;
    const auto process=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
    if(!process)return GetLastError()==ERROR_INVALID_PARAMETER;
    DWORD code{};const bool exited=GetExitCodeProcess(process,&code)&&code!=STILL_ACTIVE;
    CloseHandle(process);return exited;
}
struct Retention {uint64_t removed{},errors{},protected_entries{};};
inline void prune(const std::filesystem::path& parent,const std::regex& pattern,size_t pid_group,size_t keep,Retention& result){
    if(!std::filesystem::exists(parent)||!ordinary(parent))return;
    struct Item {std::filesystem::path path;std::filesystem::file_time_type time;};
    std::vector<Item> stale;
    for(const auto& entry:std::filesystem::directory_iterator(parent)){
        const auto name=entry.path().filename().string();std::smatch match;
        if(!std::regex_match(name,match,pattern)||!entry.is_directory())continue;
        const auto pid_text=match[pid_group].str();DWORD pid{};
        const auto parsed=std::from_chars(pid_text.data(),pid_text.data()+pid_text.size(),pid);
        if(parsed.ec!=std::errc{}||!ordinary(entry.path())||!inactive(pid)){++result.protected_entries;continue;}
        stale.push_back({entry.path(),entry.last_write_time()});
    }
    std::sort(stale.begin(),stale.end(),[](const auto& a,const auto& b){return a.time>b.time;});
    for(size_t i=keep;i<stale.size();++i){
        const auto& path=stale[i].path;
        // Only generated children of this exact cache directory are eligible.
        // A junction anywhere in the tree protects the entire export.
        if(path.parent_path()!=parent||!ordinary(path)){++result.protected_entries;continue;}
        bool plain=true;for(const auto& child:std::filesystem::recursive_directory_iterator(path))
            if(!ordinary(child.path())){plain=false;break;}
        if(!plain){++result.protected_entries;continue;}
        std::error_code ec;std::filesystem::remove_all(path,ec);
        if(ec)++result.errors;else ++result.removed;
    }
}
inline Retention cleanup(const std::filesystem::path& directory,bool detailed){
    Retention result;
    try{
    const auto data=directory/L"WuWaCameraData";
    if(std::filesystem::exists(data)&&ordinary(data)){
        // Reserve one slot for this run's optional export; retain two otherwise.
        const size_t keep=detailed?1:2;
        prune(data,std::regex("head-mask-p([0-9]+)"),1,keep,result);
        prune(data/L"manual-captures",std::regex("run-([0-9]+)-p([0-9]+)-n([0-9]+)"),2,keep,result);
    }
    // An explicit lightweight mode can retire the standalone reports.
    if(!detailed)for(const auto* name:{L"WuWaCamera-addon-status.json",L"WuWaCamera-reshade-bridge.json",L"WuWaCamera-transparency.json",L"WuWaHud-status.json",L"WuWaHud-status.json.tmp"}){
        const auto path=directory/name;if(!std::filesystem::exists(path)||!ordinary(path))continue;
        std::error_code ec;std::filesystem::remove(path,ec);if(ec)++result.errors;
    }
    }catch(const std::filesystem::filesystem_error&){++result.errors;}
    return result;
}
}
