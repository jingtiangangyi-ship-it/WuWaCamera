#pragma once
#include <Windows.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <map>
#include <mutex>
#include <unordered_map>
#include <vector>

namespace wuwa_part_marker {
class MappedBuffers {
    using Key=std::pair<uintptr_t,uint64_t>;
    struct KeyHash {
        size_t operator()(const Key& k)const noexcept{
            return std::hash<uintptr_t>{}(k.first)^(std::hash<uint64_t>{}(k.second)*0x9e3779b97f4a7c15ULL);
        }
    };
    struct Buffer {uint64_t generation{},size{},offset{},length{};const unsigned char* pointer{};std::vector<unsigned char> shadow;
        uint64_t watched_offset{},shadow_offset{},map_count{};size_t watched_bytes{},watched_required{};};
    std::mutex mutex_;
    std::unordered_map<Key,Buffer,KeyHash> buffers_;
    uint64_t generation_{},shadow_bytes_{};
    static bool copy_checked(void* output,const void* input,size_t size)noexcept{
        __try{std::memcpy(output,input,size);return true;}
        __except(EXCEPTION_EXECUTE_HANDLER){return false;}
    }
    static bool stable_copy(const void* source,size_t size,std::vector<unsigned char>& bytes){
        // Keep one bounded scratch copy per callback thread; both samples are
        // still copied and compared on every read, including reused mappings.
        // Trivial TLS storage has no callback into an unloaded add-on.
        thread_local std::array<unsigned char,65536> second{};
        if(size>second.size()){bytes.clear();return false;}bytes.resize(size);
        if(!copy_checked(bytes.data(),source,size)||!copy_checked(second.data(),source,size)||std::memcmp(bytes.data(),second.data(),size)!=0){bytes.clear();return false;}
        return true;
    }
public:
    static constexpr size_t max_constant_bytes=65536;
    struct Read {uint64_t generation{};const char* status{"UNTRACKED_RESOURCE"};std::vector<unsigned char> bytes;};
    struct Identity {uint64_t generation{},size{};};
    Identity identity(uintptr_t owner,uint64_t handle){std::scoped_lock lock(mutex_);const auto it=buffers_.find({owner,handle});return it==buffers_.end()?Identity{}:Identity{it->second.generation,it->second.size};}
    static bool copy_visible(const void* data,size_t size,std::vector<unsigned char>& bytes){return data&&size&&size<=max_constant_bytes&&stable_copy(data,size,bytes);}
    std::atomic<uint64_t> map_events{},unmap_events{},read_failures{},limits{};
    std::atomic<uint64_t> nested_map_events{},retained_mapping_unmaps{};
    std::atomic<uint64_t> unmap_copied_bytes{};
    void resource(uintptr_t owner,uint64_t handle,uint64_t size){
        std::scoped_lock lock(mutex_);const Key key{owner,handle};
        if(auto old=buffers_.find(key);old!=buffers_.end()){shadow_bytes_-=old->second.shadow.size();buffers_.erase(old);}
        if(!size||!handle)return;
        if(buffers_.size()>=16384){++limits;return;}
        buffers_[key]={++generation_,size,0,0,nullptr,{}};
    }
    void mapped(uintptr_t owner,uint64_t handle,uint64_t offset,uint64_t size,const void* data){
        std::scoped_lock lock(mutex_);++map_events;
        const auto it=buffers_.find({owner,handle});if(it==buffers_.end()||offset>it->second.size)return;
        auto& buffer=it->second;
        // D3D12 Map is reference-counted, including calls without an output pointer.
        // A nested Unmap does not end the application's persistent CPU mapping.
        if(buffer.map_count++)++nested_map_events;
        else{shadow_bytes_-=buffer.shadow.size();buffer.shadow.clear();}
        if(!buffer.pointer){
            buffer.offset=offset;buffer.length=std::min(size,buffer.size-offset);buffer.pointer=static_cast<const unsigned char*>(data);
        }
    }
    void unmapped(uintptr_t owner,uint64_t handle){
        std::scoped_lock lock(mutex_);++unmap_events;
        const auto it=buffers_.find({owner,handle});if(it==buffers_.end())return;
        auto& buffer=it->second;
        if(!buffer.map_count)return;
        if(--buffer.map_count){++retained_mapping_unmaps;return;}
        // Unrelated upload buffers require no snapshot. Keep the last requested
        // constant prefix, while validating its entire shader-layout span.
        if(buffer.pointer&&buffer.watched_bytes&&buffer.watched_offset>=buffer.offset&&
           buffer.watched_offset-buffer.offset<=buffer.length&&
           buffer.watched_required<=buffer.length-(buffer.watched_offset-buffer.offset)&&
           shadow_bytes_+buffer.watched_bytes<=32*1024*1024){
            if(stable_copy(buffer.pointer+(buffer.watched_offset-buffer.offset),buffer.watched_bytes,buffer.shadow)){
                buffer.shadow_offset=buffer.watched_offset;shadow_bytes_+=buffer.shadow.size();unmap_copied_bytes+=buffer.shadow.size();
            }
            else ++read_failures;
        }
        buffer.pointer=nullptr;
    }
    Read read(uintptr_t owner,uint64_t handle,uint64_t offset,size_t size,size_t required=0){
        std::scoped_lock lock(mutex_);Read result;
        const auto it=buffers_.find({owner,handle});if(it==buffers_.end())return result;
        auto& buffer=it->second;result.generation=buffer.generation;
        const auto span=(std::max)(size,required);
        if(!size||span>max_constant_bytes||offset<buffer.offset||offset>buffer.size||span>buffer.size-offset||
            offset-buffer.offset>buffer.length||span>buffer.length-(offset-buffer.offset)){
            result.status="OUTSIDE_CAPTURED_MAPPING";return result;
        }
        const auto relative=static_cast<size_t>(offset-buffer.offset);
        buffer.watched_offset=offset;buffer.watched_bytes=size;buffer.watched_required=span;
        if(buffer.pointer){
            if(stable_copy(buffer.pointer+relative,size,result.bytes))result.status="OK_LIVE_MAPPING";
            else{result.status="UNSTABLE_OR_INVALID_CPU_COPY";++read_failures;}
        }else if(offset>=buffer.shadow_offset&&offset-buffer.shadow_offset<=buffer.shadow.size()&&size<=buffer.shadow.size()-(offset-buffer.shadow_offset)){
            const auto shadow_relative=static_cast<size_t>(offset-buffer.shadow_offset);
            result.bytes.assign(buffer.shadow.begin()+shadow_relative,buffer.shadow.begin()+shadow_relative+size);result.status="OK_UNMAP_SNAPSHOT";
        }else result.status="NO_CPU_MAPPING_OR_SHADOW";
        return result;
    }
    void destroy(uintptr_t owner,uint64_t handle){std::scoped_lock lock(mutex_);const auto it=buffers_.find({owner,handle});if(it!=buffers_.end()){shadow_bytes_-=it->second.shadow.size();buffers_.erase(it);}}
    void clear_owner(uintptr_t owner){std::scoped_lock lock(mutex_);std::erase_if(buffers_,[&](const auto& entry){if(entry.first.first!=owner)return false;shadow_bytes_-=entry.second.shadow.size();return true;});}
    void suspend(){std::scoped_lock lock(mutex_);buffers_.clear();shadow_bytes_=0;}
};
}
