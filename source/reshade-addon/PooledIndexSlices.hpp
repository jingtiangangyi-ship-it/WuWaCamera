#pragma once
#include "D3D12SliceReadback.hpp"
#include <map>
#include <memory>
#include <deque>
#include <mutex>
#include <thread>
#include <chrono>
#include <span>

namespace wuwa_topology {
using namespace reshade::api;
struct SliceKey {
    uintptr_t owner{};uint64_t resource{},generation{},offset{};uint32_t width{},family{};
    auto operator<=>(const SliceKey&)const=default;
};
class RetiredReadbacks {
    struct Entry {std::unique_ptr<wuwa_index_readback::Job> job;uint64_t bytes;};
    std::mutex mutex_;std::vector<Entry> jobs_;uint64_t bytes_{};bool running_{};
    void run(){
        for(;;){
            {std::scoped_lock lock(mutex_);
                std::erase_if(jobs_,[&](const Entry& item){if(item.job->in_flight())return false;bytes_-=item.bytes;return true;});
                if(jobs_.empty()){running_=false;return;}
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
    }
public:
    static RetiredReadbacks& instance(){static auto* value=new RetiredReadbacks;return *value;}
    uint64_t bytes(){std::scoped_lock lock(mutex_);return bytes_;}
    size_t count(){std::scoped_lock lock(mutex_);return jobs_.size();}
    bool retire(std::unique_ptr<wuwa_index_readback::Job>& job,uint64_t size){
        std::scoped_lock lock(mutex_);
        try{
            if(!running_){std::thread worker([this]{run();});worker.detach();running_=true;}
            jobs_.push_back({nullptr,size});jobs_.back().job=std::move(job);bytes_+=size;return true;
        }catch(...){return false;}
    }
};
class PooledSlices {
    struct Slice {
        uint64_t bytes{},valid_bytes{},last_used{};uintptr_t command{},queue{};size_t profile{SIZE_MAX};bool valid{true},submitted{},finished{},failed{};
        DWORD submit_thread{};
        bool queue_ordered{};
        std::unique_ptr<wuwa_index_readback::Job> job;
        Microsoft::WRL::ComPtr<ID3D12CommandQueue> native_queue;
    };
    std::map<SliceKey,Slice> slices_;
    struct Upload {uintptr_t owner;uint64_t resource,generation,offset;std::vector<unsigned char> bytes;};
    std::deque<Upload> uploads_;
    size_t upload_bytes_{};
    uint64_t queued_{},issued_{},complete_{},unknown_{},failed_{},invalidated_{},busy_{},bytes_{};
    uint32_t failure_stage_{};long failure_hresult_{};
    uint64_t secondary_links_{},unverified_queue_{},separate_queue_issues_{};
public:
    static bool overlaps(uint64_t a,uint64_t n,uint64_t b,uint64_t m){return n&&m&&(a>b?a-b<m:b-a<n);}
    int status(uint32_t family)const{
        int out{};for(const auto& [key,s]:slices_)if(key.family==family&&s.valid){
            if(s.profile!=SIZE_MAX)return 3;
            if(!s.finished)out=2;else if(!out)out=s.failed?-4:-5;
        }return out;
    }
    size_t profile(const SliceKey& key){
        const auto found=slices_.find(key);if(found!=slices_.end())found->second.last_used=GetTickCount64();
        return found!=slices_.end()&&found->second.valid&&found->second.finished?found->second.profile:SIZE_MAX;
    }
    bool known(const SliceKey& key)const{const auto found=slices_.find(key);return found!=slices_.end()&&found->second.valid;}
    void observe_upload(const SliceKey& key,std::vector<unsigned char> bytes){
        if(bytes.empty()||bytes.size()>4*1024*1024)return;
        while(!uploads_.empty()&&(uploads_.size()>=64||upload_bytes_+bytes.size()>32*1024*1024)){
            upload_bytes_-=uploads_.front().bytes.size();uploads_.pop_front();
        }
        upload_bytes_+=bytes.size();
        uploads_.push_back({key.owner,key.resource,key.generation,key.offset,std::move(bytes)});
    }
    std::span<const unsigned char> upload(const SliceKey& key,uint64_t maximum)const{
        for(const auto& entry:uploads_)if(entry.owner==key.owner&&entry.resource==key.resource&&entry.generation==key.generation&&
                                           key.offset>=entry.offset&&key.offset-entry.offset<entry.bytes.size()){
            const auto start=static_cast<size_t>(key.offset-entry.offset);
            return std::span(entry.bytes).subspan(start,static_cast<size_t>((std::min)(maximum,entry.bytes.size()-start)));
        }
        return {};
    }
    void identify_upload(const SliceKey& key,size_t profile,uint64_t bytes,uintptr_t command){
        if(auto found=slices_.find(key);found!=slices_.end()&&(!found->second.valid||found->second.bytes<bytes)){
            retire_slice(found->second);
            if(!(found->second.job&&found->second.job->in_flight())){bytes_-=found->second.bytes;slices_.erase(found);}
        }
        if(!request(key,bytes,command))return;
        auto& item=slices_.at(key);
        if(bytes<item.bytes){bytes_-=item.bytes-bytes;item.bytes=bytes;}
        item.valid_bytes=item.bytes;item.command=0;item.finished=true;item.profile=profile;item.native_queue.Reset();++complete_;
    }
    bool request(const SliceKey& key,uint64_t bytes,uintptr_t command){
        if(!bytes||bytes>4*1024*1024||!command)return false;
        if(const auto found=slices_.find(key);found!=slices_.end())return found->second.valid;
        if(slices_.size()+RetiredReadbacks::instance().count()>=32||bytes_+RetiredReadbacks::instance().bytes()+bytes>16*1024*1024){
            const auto now=GetTickCount64();
            std::erase_if(slices_,[&](const auto& item){const auto& s=item.second;if(!s.finished||s.job||now<s.last_used||now-s.last_used<=1000)return false;bytes_-=s.bytes;return true;});
        }
        if(slices_.size()+RetiredReadbacks::instance().count()>=32||bytes_+RetiredReadbacks::instance().bytes()+bytes>16*1024*1024){++busy_;return false;}
        Slice item;item.bytes=bytes;item.valid_bytes=bytes;item.command=command;item.last_used=GetTickCount64();slices_.emplace(key,std::move(item));bytes_+=bytes;++queued_;return true;
    }
    void executed(uintptr_t queue,uintptr_t command,ID3D12CommandQueue* native=nullptr){
        if(wuwa_part_marker::internal)return;
        for(auto& [key,s]:slices_){(void)key;if(s.valid&&!s.queue&&!s.submitted&&!s.finished&&s.command==command){
            s.queue=queue;s.native_queue=native;s.submit_thread=GetCurrentThreadId();
        }}
    }
    void secondary(uintptr_t primary,uintptr_t secondary){
        if(wuwa_part_marker::internal||!primary||!secondary||primary==secondary)return;
        for(auto& [key,s]:slices_){(void)key;if(s.valid&&!s.queue&&!s.submitted&&!s.finished&&s.command==secondary){
            s.command=primary;++secondary_links_;
        }}
    }
    void reset(uintptr_t command){
        const auto thread=GetCurrentThreadId();
        for(auto& [key,s]:slices_){
            (void)key;
            if(s.command==command&&s.queue&&s.submit_thread==thread)s.queue_ordered=true;
        }
        std::erase_if(slices_,[&](const auto& item){const auto& s=item.second;if(s.command!=command||s.queue||s.submitted||s.finished)return false;bytes_-=s.bytes;return true;});
    }
    void invalidate(uintptr_t owner,uint64_t resource,uint64_t offset,uint64_t size,bool destroyed=false){
        std::erase_if(uploads_,[&](const Upload& item){
            if(item.owner!=owner||item.resource!=resource||(!destroyed&&!overlaps(item.offset,item.bytes.size(),offset,size)))return false;
            upload_bytes_-=item.bytes.size();return true;
        });
        for(auto& [key,s]:slices_)if(key.owner==owner&&key.resource==resource&&(destroyed||overlaps(key.offset,s.bytes,offset,size))){
            if(!s.valid)continue;
            if(!destroyed&&!s.finished&&offset>key.offset){
                const uint64_t intact=offset-key.offset;
                if(intact<s.valid_bytes)s.valid_bytes=intact;
                continue;
            }
            s.valid=false;s.profile=SIZE_MAX;s.native_queue.Reset();++invalidated_;
        }
    }
    template<class Find>void present(command_queue* queue,Find find){
        if(!queue)return;auto* owner=queue->get_device();if(owner->get_api()!=device_api::d3d12)return;
        const auto owner_id=reinterpret_cast<uintptr_t>(owner),queue_id=reinterpret_cast<uintptr_t>(queue);
        pump(owner_id,reinterpret_cast<ID3D12Device*>(owner->get_native()),queue_id,reinterpret_cast<ID3D12CommandQueue*>(queue->get_native()),find);
    }
    template<class Find>void pump(uintptr_t owner_id,ID3D12Device* device,uintptr_t present_queue,ID3D12CommandQueue* native_present_queue,Find find){
        // Present pumps the jobs. Execute the copy on the draw's Direct queue, after its submission.
        wuwa_part_marker::Internal internal;
        const auto thread=GetCurrentThreadId();
        unsigned issued_this_present{};
        for(auto& [key,s]:slices_){
            if(key.owner!=owner_id)continue;
            if(s.queue&&s.submit_thread==thread)s.queue_ordered=true;
            if(s.valid&&!s.submitted&&!s.finished&&s.queue_ordered){
                const bool same_queue=s.queue==present_queue&&(!native_present_queue||s.native_queue.Get()==native_present_queue);
                if(!device||!present_queue||!s.native_queue||s.native_queue->GetDesc().Type!=D3D12_COMMAND_LIST_TYPE_DIRECT||
                   (!same_queue&&!native_present_queue)){
                    s.finished=true;s.native_queue.Reset();++unverified_queue_;
                    continue;
                }
                if(issued_this_present<1){
                    s.job=std::make_unique<wuwa_index_readback::Job>();s.submitted=true;++issued_;++issued_this_present;
                    const auto native_queue=std::move(s.native_queue);
                    if(!s.job->submit_exclusive_common(device,{native_queue.Get(),reinterpret_cast<ID3D12Resource*>(key.resource)},key.offset,s.bytes)){
                        ++failed_;s.finished=true;s.failed=true;failure_stage_=s.job->stage();failure_hresult_=s.job->error();
                        if(!s.job->in_flight())s.job.reset();
                    }else if(!same_queue)++separate_queue_issues_;
                }
            }
            if(!s.job||s.finished)continue;
            std::vector<unsigned char> bytes;const auto result=s.job->poll(bytes);if(!result)continue;
            s.finished=true;
            if(result<0){++failed_;s.failed=true;failure_stage_=s.job->stage();failure_hresult_=s.job->error();if(!s.job->in_flight())s.job.reset();continue;}
            if(s.valid){
                if(s.valid_bytes<bytes.size())bytes.resize(static_cast<size_t>(s.valid_bytes));
                size_t matched=SIZE_MAX;uint64_t matched_bytes=s.bytes;
                using Found=decltype(find(key,bytes));
                if constexpr(std::is_same_v<Found,size_t>){
                    matched=find(key,bytes);
                }else{
                    const auto found=find(key,bytes);
                    matched=found.first;matched_bytes=found.second;
                }
                if(matched!=SIZE_MAX&&matched_bytes>0&&matched_bytes<=s.valid_bytes){
                    s.profile=matched;
                    if(matched_bytes<s.bytes){bytes_-=(s.bytes-matched_bytes);s.bytes=matched_bytes;}
                    s.valid_bytes=s.bytes;++complete_;
                }else if(s.valid_bytes<s.bytes){
                    s.valid=false;s.profile=SIZE_MAX;++invalidated_;
                }else ++unknown_;
            }
            s.job.reset();
        }
        std::erase_if(slices_,[&](const auto& item){const auto& s=item.second;
            if(s.valid)return false;if(s.job&&s.job->in_flight())return false;bytes_-=s.bytes;return true;
        });
    }
    void retire_slice(Slice& s){
        s.valid=false;s.profile=SIZE_MAX;s.native_queue.Reset();
        if(s.job&&s.job->in_flight())(void)RetiredReadbacks::instance().retire(s.job,s.bytes);
    }
    void clear_device(uintptr_t owner){
        std::erase_if(uploads_,[&](const Upload& item){if(item.owner!=owner)return false;upload_bytes_-=item.bytes.size();return true;});
        for(auto& [key,s]:slices_)if(key.owner==owner)retire_slice(s);
        std::erase_if(slices_,[&](const auto& item){if(item.first.owner!=owner||(item.second.job&&item.second.job->in_flight()))return false;bytes_-=item.second.bytes;return true;});
    }
    void stop(){
        uploads_.clear();upload_bytes_=0;
        for(auto& [key,s]:slices_){(void)key;retire_slice(s);}
        std::erase_if(slices_,[&](const auto& item){if(item.second.job&&item.second.job->in_flight())return false;bytes_-=item.second.bytes;return true;});
    }
    void report(std::ostream& out)const{
        uint64_t awaiting_execution{},awaiting_queue_order{},awaiting_readback{};
        for(const auto& [key,s]:slices_){(void)key;if(s.valid&&!s.submitted&&!s.finished){
            if(!s.queue)++awaiting_execution;else if(!s.queue_ordered)++awaiting_queue_order;else ++awaiting_readback;
        }}
        out<<"{\"requests\":"<<queued_<<",\"issued\":"<<issued_<<",\"exact_matches\":"<<complete_<<",\"unknown\":"<<unknown_<<",\"failures\":"<<failed_
           <<",\"invalidations\":"<<invalidated_<<",\"capacity_rejections\":"<<busy_<<",\"retained_bytes\":"<<bytes_<<",\"failure_stage\":"<<failure_stage_<<",\"failure_hresult\":"<<failure_hresult_
           <<",\"awaiting_execution\":"<<awaiting_execution<<",\"awaiting_queue_order\":"<<awaiting_queue_order<<",\"awaiting_readback\":"<<awaiting_readback<<",\"separate_queue_issues\":"<<separate_queue_issues_<<",\"secondary_links\":"<<secondary_links_<<",\"unverified_queue\":"<<unverified_queue_<<",\"gpu_waits\":0,\"max_jobs_per_present\":1}";
    }
    friend struct PooledSliceFixture;
};
}
