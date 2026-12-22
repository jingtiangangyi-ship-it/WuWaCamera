// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 WuwaTFR contributors

#include "fade_primitive_runtime.hpp"

#ifdef _WIN32
#include "device_activity_state.hpp"
#include "dxc_bridge.hpp"
#include "fade_primitive_detector.hpp"
#include "fade_primitive_runtime_observer.hpp"
#include "pipeline_replacement_coordinator.hpp"
#include "pixel_shader_identity.hpp"
#include "preparation_context_pool.hpp"
#include "shader_preparation_outcome.hpp"
#include "single_flight_cache.hpp"
#include "target_dither_bypass.hpp"
#include "deferred_pipeline.hpp"
#include <d3d12.h>
#include <wrl/client.h>
#include <map>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace wuwa_tfr {
namespace {
using namespace reshade::api;
using DeviceId = std::uintptr_t;

DeviceId DeviceKey(device* value) noexcept {
  return reinterpret_cast<DeviceId>(value);
}

class ScopedFlag {
 public:
  explicit ScopedFlag(bool& value) : value_(value), previous_(value) { value_ = true; }
  ~ScopedFlag() { value_ = previous_; }
 private:
  bool& value_;
  bool previous_;
};

thread_local bool g_internal_create = false;
thread_local bool g_internal_bind = false;
thread_local bool g_internal_destroy = false;
constexpr GUID kReplacementLifetime{0x9efbeea5,0x7bbf,0x48e1,{0xac,0x19,0x32,0x40,0x79,0x9a,0x32,0xe0}};

struct PreparedShader {
  bool matches = false;
  bool attempted = false;
  std::shared_ptr<const std::vector<std::uint8_t>> bytecode;
  std::string failure;
};

struct PreparedShaderPayloadBytes {
  std::size_t operator()(const PreparedShader& state) const noexcept {
    return state.bytecode ? state.bytecode->size() : 0;
  }
};

constexpr std::size_t kDxcContextPoolCapacity = 4;
} // namespace

struct FadePrimitiveRuntime::Impl {
  SingleFlightCache<std::uint64_t, PreparedShader, std::hash<std::uint64_t>,
      PreparedShaderPayloadBytes> prepared;
  std::filesystem::path dxc_runtime_directory;
  PreparationContextPool<DxcBridge> dxc_pool;
  std::atomic<std::uint32_t> device_count{0};
  DeviceActivityState<DeviceId> activity;
  PipelineReplacementCoordinator<DeviceId, pipeline> replacements;
  std::atomic<bool> enabled{false};
  FadePrimitiveRuntimeObserver* observer = nullptr;
  std::atomic<std::uint64_t> matched_shaders{0};
  std::atomic<std::uint64_t> prepared_shaders{0};
  std::atomic<std::uint64_t> replacements_created{0};
  std::atomic<std::uint64_t> replacements_failed{0};
  std::atomic<std::uint64_t> replacement_binds{0};
  PreparationQueue queue;
  std::mutex epoch_mutex;
  std::map<DeviceId,uint64_t> epochs;
  uint64_t next_epoch{};
  using WorkKey=std::pair<DeviceId,uint64_t>;
  struct Work {std::function<void()> task;uint64_t epoch{};size_t bytes{};bool queued{};std::atomic<bool> canceled{false};};
  std::mutex work_mutex;
  std::map<WorkKey,std::shared_ptr<Work>> pending;
  size_t pending_bytes{};
  ~Impl(){queue.stop();}

  void PumpLocked(){
    for(auto& [key,work]:pending){
      if(work->queued)continue;
      if(!queue.submit([this,key,work]{
        if(!work->canceled){
          auto lease=activity.Acquire(key.first);bool current=false;
          if(lease){std::lock_guard lock(epoch_mutex);const auto it=epochs.find(key.first);current=it!=epochs.end()&&it->second==work->epoch;}
          if(current&&!work->canceled){try{work->task();}catch(...){replacements_failed.fetch_add(1,std::memory_order_relaxed);}}
          if(lease)work->task={};
        }
        std::lock_guard lock(work_mutex);const auto it=pending.find(key);
        if(it!=pending.end()&&it->second==work){pending_bytes-=work->bytes;pending.erase(it);}
        PumpLocked();
      }))break;
      work->queued=true;
    }
  }
  bool Defer(WorkKey key,uint64_t epoch,size_t bytes,std::function<void()> task){
    std::lock_guard lock(work_mutex);
    if(pending.contains(key)||pending.size()>=8192||bytes>128*1024*1024-pending_bytes)return false;
    auto work=std::make_shared<Work>();work->task=std::move(task);work->epoch=epoch;work->bytes=bytes;
    pending.emplace(key,std::move(work));pending_bytes+=bytes;PumpLocked();return true;
  }
  void CancelWork(DeviceId owner,uint64_t pipeline=0){
    std::lock_guard lock(work_mutex);
    std::erase_if(pending,[&](const auto& entry){if(entry.first.first!=owner||(pipeline&&entry.first.second!=pipeline))return false;
      entry.second->canceled=true;
      // Owner teardown holds the exclusive activity guard, so queued tasks
      // cannot access their snapshots while root signatures are released here.
      if(!pipeline)entry.second->task={};
      pending_bytes-=entry.second->bytes;return true;});
  }

  Impl()
      : dxc_pool(kDxcContextPoolCapacity, [this] {
          return std::make_unique<DxcBridge>(dxc_runtime_directory);
        }) {}

  PreparedShader PrepareOne(std::uint64_t hash, const shader_desc& original) {
    PreparedShader state;
    state.attempted = true;
    std::optional<DxilInspectionOutput> inspected;
    FadePrimitiveDiagnostic diagnostic;
    std::optional<TargetDitherBypassResult> patched;
    bool analysis_reached_verdict = false;
    try {
      auto dxc = dxc_pool.Acquire();
      if (!dxc) {
        state.failure = "DXC context allocation failed";
      } else if (!dxc->available()) {
        state.failure = dxc->init_error();
      } else {
        inspected = dxc->InspectShader(original.code, original.code_size);
        if (!inspected->success) {
          state.failure = inspected->error;
        } else {
          diagnostic = AnalyzeFadePrimitiveV1(inspected->original_ir);
          analysis_reached_verdict = true;
          state.matches = !diagnostic.instances.empty();
          if (!state.matches) {
            state.failure = "no fully verified transparency-filter primitive";
          } else {
            matched_shaders.fetch_add(1, std::memory_order_relaxed);
            patched = PatchAllVerifiedFadePrimitiveInstancesPreFadeOperand(
                inspected->original_ir, diagnostic);
            if (!patched->success ||
                patched->verified_instance_count != diagnostic.instances.size() ||
                patched->patched_instance_count != diagnostic.instances.size()) {
              state.failure = patched->error.empty() ?
                  "structural verification failed" : patched->error;
            } else {
              auto bytes = std::make_shared<std::vector<std::uint8_t>>();
              std::string error;
              DxilAssemblyValidationOutput result;
              if (!dxc->AssembleAndValidate(patched->llvm_ir, *bytes, error, result)) {
                state.failure = error;
              } else {
                state.bytecode = std::move(bytes);
                prepared_shaders.fetch_add(1, std::memory_order_relaxed);
              }
            }
          }
        }
      }
    } catch (const std::exception& exception) {
      state.failure = "preparation exception: " + std::string(exception.what());
    } catch (...) {
      state.failure = "preparation exception";
    }
    if (ShaderPreparationIsFailure(ClassifyShaderPreparation(
            analysis_reached_verdict, state.matches,
            state.bytecode != nullptr)))
      replacements_failed.fetch_add(1, std::memory_order_relaxed);

    if (observer) {
      FadePrimitiveRuntimeObserver::ShaderPreparationObservation observation;
      observation.original_shader_hash = hash;
      observation.original_bytecode_size = original.code_size;
      observation.inspection_succeeded = inspected.has_value() && inspected->success;
      if (inspected) {
        if (!inspected->success) observation.inspection_error = inspected->error;
      } else {
        observation.inspection_error = state.failure;
      }
      if (observation.inspection_succeeded)
        observation.original_ir = &inspected->original_ir;
      observation.fade_primitive = diagnostic;
      if (patched) {
        observation.pre_fade_evidence = patched->instance_evidence;
        observation.patch_succeeded = patched->success;
        if (!patched->success) observation.patch_failure = state.failure;
      }
      observation.prepared_succeeded = state.bytecode != nullptr;
      observation.prepared_failure = state.failure;
      observer->OnShaderPrepared(observation);
    }
    return state;
  }

  std::shared_ptr<const std::vector<std::uint8_t>> Prepare(
      std::uint64_t hash, const shader_desc& original) {
    const PreparedShader state = prepared.GetOrPrepare(
        hash,
        [&] { return PrepareOne(hash, original); },
        [&] {
          PreparedShader aborted;
          aborted.attempted = true;
          aborted.failure = "preparation aborted";
          replacements_failed.fetch_add(1, std::memory_order_relaxed);
          return aborted;
        });
    return state.bytecode;
  }
};

FadePrimitiveRuntime::FadePrimitiveRuntime() : impl_(new Impl()) {}
FadePrimitiveRuntime::~FadePrimitiveRuntime() { delete impl_; }

void FadePrimitiveRuntime::set_dxc_runtime_directory(
    std::filesystem::path addon_directory) {
  impl_->dxc_runtime_directory = std::move(addon_directory);
}

void FadePrimitiveRuntime::set_observer(FadePrimitiveRuntimeObserver* observer) {
  impl_->observer = observer;
}

void FadePrimitiveRuntime::OnInitDevice(device* owner) {
  if (!owner || owner->get_api() != device_api::d3d12) return;
  if (impl_->activity.Activate(DeviceKey(owner))){
    std::lock_guard lock(impl_->epoch_mutex);
    impl_->epochs[DeviceKey(owner)]=++impl_->next_epoch;
    impl_->device_count.fetch_add(1, std::memory_order_relaxed);
  }
}

void FadePrimitiveRuntime::OnDestroyDevice(device* owner) {
  if (!owner || owner->get_api() != device_api::d3d12) return;
  auto teardown = impl_->activity.Deactivate(DeviceKey(owner));
  if (!teardown) return;
  impl_->CancelWork(DeviceKey(owner));
  {std::lock_guard lock(impl_->epoch_mutex);impl_->epochs.erase(DeviceKey(owner));}
  impl_->replacements.OnDestroyOwner(DeviceKey(owner), [owner](pipeline replacement) {
    ScopedFlag internal(g_internal_destroy);
    owner->destroy_pipeline(replacement);
  });
  if (impl_->device_count.fetch_sub(1, std::memory_order_acq_rel) == 1) {
    impl_->dxc_pool.Drain();
  }
}

void FadePrimitiveRuntime::OnInitPipeline(device* owner, pipeline_layout layout,
    std::uint32_t count, const pipeline_subobject* subobjects, pipeline application) {
  if (g_internal_create || !impl_->enabled.load(std::memory_order_relaxed) ||
      !owner || owner->get_api()!=device_api::d3d12 || application.handle == 0) return;
  {
    const bool active=static_cast<bool>(impl_->activity.Acquire(DeviceKey(owner)));
    if(!active)OnInitDevice(owner);
  }
  auto active = impl_->activity.Acquire(DeviceKey(owner));
  if (!active) return;
  const shader_desc* original = nullptr;
  std::uint64_t hash = 0;
  const bool has_pixel_shader =
      FindDxilPixelShader(count, subobjects, original, hash);
  if (impl_->observer) {
    FadePrimitiveRuntimeObserver::PipelineInitObservation observation;
    observation.device = owner;
    observation.application_pipeline = application.handle;
    observation.pixel_shader_identified = has_pixel_shader;
    observation.pixel_shader_hash = has_pixel_shader ? hash : 0;
    impl_->observer->OnPipelineInit(observation);
  }
  const auto destroy_replacement = [owner](pipeline replacement) {
    ScopedFlag internal(g_internal_destroy);
    owner->destroy_pipeline(replacement);
  };
  if(!has_pixel_shader)return;
  auto snapshot=OwnedGraphicsPipeline::capture(layout,count,subobjects);
  if(!snapshot)return;
  uint64_t epoch{};
  {std::lock_guard lock(impl_->epoch_mutex);
   const auto it=impl_->epochs.find(DeviceKey(owner));if(it==impl_->epochs.end())return;epoch=it->second;}
  impl_->replacements.OnInitDeferred(
      DeviceKey(owner), application.handle, has_pixel_shader ? hash : 0,
      [this,owner,epoch,application,snapshot](std::function<void()> work){
        return impl_->Defer({DeviceKey(owner),application.handle},epoch,snapshot->payload_bytes,std::move(work));
      },
      [this,owner,layout,count,hash,snapshot]() -> std::optional<pipeline> {
        const shader_desc* original{};uint64_t copied_hash{};
        const auto* subobjects=snapshot->objects.data();
        if(!FindDxilPixelShader(count,subobjects,original,copied_hash)||copied_hash!=hash)return std::nullopt;
        const auto bytecode = impl_->Prepare(hash, *original);
        if (!bytecode) return std::nullopt;
        std::vector<pipeline_subobject> replacement_subobjects(
            subobjects, subobjects + count);
        shader_desc replacement_shader = *original;
        replacement_shader.code = bytecode->data();
        replacement_shader.code_size = bytecode->size();
        bool replaced = false;
        for (auto& subobject : replacement_subobjects) {
          if (subobject.type == pipeline_subobject_type::pixel_shader &&
              subobject.data == original) {
            subobject.data = &replacement_shader;
            replaced = true;
          }
        }
        if (!replaced) {
          impl_->replacements_failed.fetch_add(1, std::memory_order_relaxed);
          return std::nullopt;
        }
        pipeline replacement{};
        ScopedFlag internal(g_internal_create);
        if (!owner->create_pipeline(layout, count, replacement_subobjects.data(),
                &replacement) || replacement.handle == 0) {
          impl_->replacements_failed.fetch_add(1, std::memory_order_relaxed);
          return std::nullopt;
        }
        impl_->replacements_created.fetch_add(1, std::memory_order_relaxed);
        return replacement;
      }, destroy_replacement);
}

void FadePrimitiveRuntime::wait_for_preparations(){impl_->queue.wait();impl_->queue.stop();}

void FadePrimitiveRuntime::reset_devices(){
  set_enabled(false);
  wait_for_preparations();
  while(!impl_->epochs.empty()){
    const auto owner=impl_->epochs.begin()->first;
    [[maybe_unused]] const auto teardown=impl_->activity.Deactivate(owner);
    impl_->CancelWork(owner);
    impl_->epochs.erase(owner);
    impl_->replacements.OnDestroyOwner(owner, [](pipeline replacement){
      ScopedFlag internal(g_internal_destroy);
      reinterpret_cast<ID3D12PipelineState*>(replacement.handle)->Release();
    });
  }
  impl_->device_count=0;
  impl_->dxc_pool.Drain();
}

void FadePrimitiveRuntime::OnDestroyPipeline(device* owner, pipeline application) {
  if (g_internal_destroy || !owner || application.handle == 0) return;
  auto active = impl_->activity.Acquire(DeviceKey(owner));
  if (!active) return;
  impl_->CancelWork(DeviceKey(owner),application.handle);
  impl_->replacements.OnDestroyPipeline(DeviceKey(owner), application.handle,
      [owner](pipeline replacement) {
        ScopedFlag internal(g_internal_destroy);
        owner->destroy_pipeline(replacement);
      });
}

void FadePrimitiveRuntime::OnBindPipeline(command_list* list, pipeline_stage stages,
    pipeline application) {
  if (g_internal_bind || !impl_->enabled.load(std::memory_order_relaxed) ||
      !list || (stages & pipeline_stage::pixel_shader) != pipeline_stage::pixel_shader)
    return;
  device* owner = list->get_device();
  if (!owner || owner->get_api()!=device_api::d3d12 || !application.handle) return;
  impl_->replacements.OnBind(DeviceKey(owner), application.handle,
      [&](pipeline replacement) {
        ScopedFlag internal(g_internal_bind);
        list->bind_pipeline(stages, replacement);
        impl_->replacement_binds.fetch_add(1, std::memory_order_relaxed);
      });
}

bool FadePrimitiveRuntime::enabled() const {
  return impl_->enabled.load(std::memory_order_relaxed);
}

void FadePrimitiveRuntime::set_enabled(bool enabled) {
  if(enabled)impl_->queue.restart();
  impl_->enabled.store(enabled, std::memory_order_relaxed);
}

FadePrimitiveRuntimeTelemetrySnapshot
FadePrimitiveRuntime::memory_telemetry_snapshot() const {
  const auto cache = impl_->prepared.GetSnapshot();
  const auto replacement_count = impl_->replacements.RetainedSize();
  return {
      static_cast<std::uint64_t>(cache.completed_entries),
      static_cast<std::uint64_t>(cache.retained_payload_bytes),
      static_cast<std::uint64_t>(cache.in_flight_entries),
      static_cast<std::uint64_t>(replacement_count),
      impl_->device_count.load(std::memory_order_relaxed),
      impl_->matched_shaders.load(std::memory_order_relaxed),
      impl_->prepared_shaders.load(std::memory_order_relaxed),
      impl_->replacements_created.load(std::memory_order_relaxed),
      impl_->replacements_failed.load(std::memory_order_relaxed),
      impl_->replacement_binds.load(std::memory_order_relaxed)};
}

} // namespace wuwa_tfr
#endif
