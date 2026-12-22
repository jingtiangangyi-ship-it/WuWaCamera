#pragma once
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <thread>

namespace wuwa_head_probe {
class CheckpointWriter {
    struct State {
        std::mutex mutex;
        std::condition_variable done;
        std::atomic<bool> busy{false};
        std::atomic<uint64_t> committed{0},failures{0};
    };
    std::shared_ptr<State> state_=std::make_shared<State>();
public:
    bool busy()const{return state_->busy.load();}
    uint64_t committed()const{return state_->committed.load();}
    uint64_t failures()const{return state_->failures.load();}
    bool wait(){
        std::unique_lock lock(state_->mutex);
        return state_->done.wait_for(lock,std::chrono::seconds(5),[&]{return !state_->busy.load();});
    }
    bool submit(const std::filesystem::path& root,uint64_t sequence,std::function<void(const std::filesystem::path&)> write){
        bool idle=false;if(!state_->busy.compare_exchange_strong(idle,true))return false;
        try{
            // The worker owns only copied metadata. No engine pointers or probe lifetime.
            std::thread([state=state_,root,sequence,write=std::move(write)]{
                try{
                    const auto name="checkpoint-"+std::to_string(sequence);
                    const auto pending=root/(name+".pending"),final=root/name;
                    if(std::filesystem::exists(final)||!std::filesystem::create_directory(pending))
                        throw std::runtime_error("Checkpoint destination already exists");
                    write(pending);
                    std::filesystem::rename(pending,final);
                    state->committed=sequence;
                }catch(...){++state->failures;}
                {std::scoped_lock lock(state->mutex);state->busy=false;}
                state->done.notify_all();
            }).detach();
        }catch(...){
            {std::scoped_lock lock(state_->mutex);state_->busy=false;}
            state_->done.notify_all();throw;
        }
        return true;
    }
};
}
