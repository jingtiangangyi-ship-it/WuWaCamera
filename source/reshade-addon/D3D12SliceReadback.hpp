#pragma once
#include <d3d12.h>
#include <wrl/client.h>
#include <vector>
#include <cstdint>
#include <stdexcept>

namespace wuwa_index_readback {
using Microsoft::WRL::ComPtr;
class Job {
    ComPtr<ID3D12Resource> source_,readback_;
    ComPtr<ID3D12CommandAllocator> allocator_;
    ComPtr<ID3D12GraphicsCommandList> list_;
    ComPtr<ID3D12Fence> fence_;
    uint64_t size_{};bool submitted_{},signal_failed_{};
    uint32_t stage_{};HRESULT error_{S_OK};
public:
    uint32_t stage()const{return stage_;}HRESULT error()const{return error_;}
    // The caller owns all submissions that access the buffer until this copy
    // completes, keeps the Job alive until then, and has established COMMON
    // at the submission boundary.
    struct ExclusiveSource {ID3D12CommandQueue* queue;ID3D12Resource* buffer;};
    bool submit_exclusive_common(ID3D12Device* device,ExclusiveSource exclusive,uint64_t offset,uint64_t size){
        auto* queue=exclusive.queue;auto* source=exclusive.buffer;
        stage_=1;if(submitted_||!device||!queue||!source||!size||size>4*1024*1024||queue->GetDesc().Type!=D3D12_COMMAND_LIST_TYPE_DIRECT){error_=E_INVALIDARG;return false;}
        const auto desc=source->GetDesc();
        stage_=2;if(desc.Dimension!=D3D12_RESOURCE_DIMENSION_BUFFER||offset>desc.Width||size>desc.Width-offset){error_=E_INVALIDARG;return false;}
        stage_=3;ComPtr<ID3D12Device> actual,queue_device;
        error_=source->GetDevice(IID_PPV_ARGS(&actual));if(FAILED(error_))return false;
        error_=queue->GetDevice(IID_PPV_ARGS(&queue_device));if(FAILED(error_))return false;
        // GetDevice can return ReShade's proxy instead of get_native(); compare LUID and node count.
        const auto a=actual->GetAdapterLuid(),q=queue_device->GetAdapterLuid(),b=device->GetAdapterLuid();
        if(a.LowPart!=b.LowPart||a.HighPart!=b.HighPart||actual->GetNodeCount()!=device->GetNodeCount()||
           q.LowPart!=b.LowPart||q.HighPart!=b.HighPart||queue_device->GetNodeCount()!=device->GetNodeCount()){error_=E_INVALIDARG;return false;}
        D3D12_HEAP_PROPERTIES heap{};heap.Type=D3D12_HEAP_TYPE_READBACK;heap.CreationNodeMask=heap.VisibleNodeMask=1;
        D3D12_RESOURCE_DESC target{};target.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;target.Width=size;target.Height=1;target.DepthOrArraySize=1;target.MipLevels=1;target.SampleDesc.Count=1;target.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        stage_=4;error_=device->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&target,D3D12_RESOURCE_STATE_COPY_DEST,nullptr,IID_PPV_ARGS(&readback_));if(FAILED(error_))return false;
        stage_=5;error_=device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,IID_PPV_ARGS(&allocator_));if(FAILED(error_))return false;
        stage_=6;error_=device->CreateCommandList(0,D3D12_COMMAND_LIST_TYPE_DIRECT,allocator_.Get(),nullptr,IID_PPV_ARGS(&list_));if(FAILED(error_))return false;
        stage_=7;error_=device->CreateFence(0,D3D12_FENCE_FLAG_NONE,IID_PPV_ARGS(&fence_));if(FAILED(error_))return false;
        source_=source;size_=size;
        list_->CopyBufferRegion(readback_.Get(),0,source,offset,size);
        stage_=8;error_=list_->Close();if(FAILED(error_))return false;
        ID3D12CommandList* lists[]{list_.Get()};queue->ExecuteCommandLists(1,lists);submitted_=true;
        stage_=9;error_=queue->Signal(fence_.Get(),1);signal_failed_=FAILED(error_);return !signal_failed_;
    }
    bool in_flight()const{
        if(!submitted_)return false;
        if(signal_failed_){ComPtr<ID3D12Device> device;return !source_||FAILED(source_->GetDevice(IID_PPV_ARGS(&device)))||SUCCEEDED(device->GetDeviceRemovedReason());}
        return fence_->GetCompletedValue()<1;
    }
    int poll(std::vector<unsigned char>& bytes){
        if(!submitted_||signal_failed_)return -1;
        const auto done=fence_->GetCompletedValue();if(done==UINT64_MAX){stage_=10;error_=DXGI_ERROR_DEVICE_REMOVED;return -1;}if(done<1)return 0;
        D3D12_RANGE range{0,static_cast<SIZE_T>(size_)};void* pointer{};
        stage_=11;error_=readback_->Map(0,&range,&pointer);if(FAILED(error_)||!pointer)return -1;
        struct Unmap { ID3D12Resource* resource; ~Unmap(){const D3D12_RANGE written{0,0};resource->Unmap(0,&written);} } unmap{readback_.Get()};
        bytes.assign(static_cast<unsigned char*>(pointer),static_cast<unsigned char*>(pointer)+size_);
        return 1;
    }
};
}
