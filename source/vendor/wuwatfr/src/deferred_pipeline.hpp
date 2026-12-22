#pragma once
#include <reshade.hpp>
#include <unknwn.h>
#include <condition_variable>
#include <cstring>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace wuwa_tfr {
class PreparationQueue {
  std::mutex mutex_;
  std::condition_variable wake_, idle_;
  std::deque<std::function<void()>> tasks_;
  std::thread worker_;
  bool stopping_{}, running_{};
public:
  ~PreparationQueue(){ stop(); }
  void restart(){std::lock_guard lock(mutex_);if(!worker_.joinable())stopping_=false;}
  bool submit(std::function<void()> task){
    std::lock_guard lock(mutex_);
    if(stopping_||tasks_.size()>=128)return false;
    if(!worker_.joinable())worker_=std::thread([this]{
      std::unique_lock guard(mutex_);
      for(;;){
        wake_.wait(guard,[&]{return stopping_||!tasks_.empty();});
        if(stopping_&&tasks_.empty())break;
        auto work=std::move(tasks_.front());tasks_.pop_front();running_=true;
        guard.unlock();try{work();}catch(...){}guard.lock();running_=false;
        if(tasks_.empty())idle_.notify_all();
      }
    });
    tasks_.push_back(std::move(task));wake_.notify_one();return true;
  }
  void wait(){std::unique_lock lock(mutex_);idle_.wait(lock,[&]{return tasks_.empty()&&!running_;});}
  void stop(){
    {std::lock_guard lock(mutex_);stopping_=true;tasks_.clear();wake_.notify_all();if(!running_)idle_.notify_all();}
    if(worker_.joinable())worker_.join();
  }
};

// Only owned DXIL graphics descriptors cross the host callback boundary.
// Root signatures are COM objects in D3D12 and remain retained through creation.
struct OwnedGraphicsPipeline {
  using Type=reshade::api::pipeline_subobject_type;
  std::vector<reshade::api::pipeline_subobject> objects;
  std::vector<std::vector<unsigned char>> storage;
  std::deque<std::string> strings;
  std::deque<std::vector<unsigned char>> shader_bytes;
  std::deque<reshade::api::shader_desc> shaders;
  IUnknown* root{};
  size_t payload_bytes{};
  ~OwnedGraphicsPipeline(){if(root)root->Release();}
  static std::shared_ptr<OwnedGraphicsPipeline> capture(reshade::api::pipeline_layout layout,
      uint32_t count,const reshade::api::pipeline_subobject* source){
    using namespace reshade::api;
    if(!layout.handle||!source||count>64)return {};
    auto out=std::make_shared<OwnedGraphicsPipeline>();out->objects.assign(source,source+count);out->storage.resize(count);
    size_t total{};
    for(uint32_t i=0;i<count;++i){auto& item=out->objects[i];
      if(!item.count){item.data=nullptr;continue;}
      if(!item.data||item.count>256)return {};
      size_t size{};
      switch(item.type){
      case Type::vertex_shader:case Type::pixel_shader:case Type::hull_shader:case Type::domain_shader:case Type::geometry_shader:
      case Type::amplification_shader:case Type::mesh_shader:{
        if(item.count!=1)return {};
        auto shader=*static_cast<const shader_desc*>(item.data);
        if(shader.spec_constants||shader.entry_point||shader.code_size>4*1024*1024||(!shader.code&&shader.code_size))return {};
        out->shader_bytes.emplace_back(shader.code_size);
        if(shader.code_size)std::memcpy(out->shader_bytes.back().data(),shader.code,shader.code_size);
        total+=shader.code_size;if(total>8*1024*1024)return {};
        shader.code=out->shader_bytes.back().data();shader.spec_constant_ids=nullptr;shader.spec_constant_values=nullptr;
        out->shaders.push_back(shader);item.data=&out->shaders.back();continue;
      }
      case Type::input_layout:size=sizeof(input_element);break;
      case Type::stream_output_state:size=sizeof(stream_output_desc);break;
      case Type::blend_state:size=sizeof(blend_desc);break;
      case Type::rasterizer_state:size=sizeof(rasterizer_desc);break;
      case Type::depth_stencil_state:size=sizeof(depth_stencil_desc);break;
      case Type::primitive_topology:size=sizeof(primitive_topology);break;
      case Type::depth_stencil_format:case Type::render_target_formats:size=sizeof(format);break;
      case Type::dynamic_pipeline_states:size=sizeof(dynamic_state);break;
      case Type::sample_mask:case Type::sample_count:case Type::viewport_count:case Type::max_vertex_count:case Type::flags:size=sizeof(uint32_t);break;
      default:return {};
      }
      out->storage[i].resize(size*item.count);std::memcpy(out->storage[i].data(),item.data,out->storage[i].size());item.data=out->storage[i].data();
      if(item.type==Type::input_layout){auto* elements=static_cast<input_element*>(item.data);
        for(uint32_t j=0;j<item.count;++j)if(elements[j].semantic){out->strings.emplace_back(elements[j].semantic);elements[j].semantic=out->strings.back().c_str();}}
    }
    out->payload_bytes=total;
    out->root=reinterpret_cast<IUnknown*>(layout.handle);out->root->AddRef();return out;
  }
};
}
