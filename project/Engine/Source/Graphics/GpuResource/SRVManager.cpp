#include "pch.h"
#include "SRVManager.h"
#include "DescriptorHeapManager.h"
#include "Logger.h"
#include "DevError.h"

namespace FS
{

void SRVManager::Initialize(ID3D12Device* device)
{
    device_ = device;
    srvDescriptorSize_ = device_->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);

    D3D12_DESCRIPTOR_HEAP_DESC heapDescVisible = {};
    heapDescVisible.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
    heapDescVisible.NumDescriptors = kMaxDescriptorCount;
    heapDescVisible.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
    HRESULT hr = device_->CreateDescriptorHeap(&heapDescVisible, IID_PPV_ARGS(&srvHeap_));
    assert(SUCCEEDED(hr));

    D3D12_DESCRIPTOR_HEAP_DESC heapDescCPU = {};
    heapDescCPU.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
    heapDescCPU.NumDescriptors = kMaxDescriptorCount;
    heapDescCPU.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
    hr = device_->CreateDescriptorHeap(&heapDescCPU, IID_PPV_ARGS(&srvHeapCPU_));
    assert(SUCCEEDED(hr));

    allocator_ = std::make_unique<SRVAllocator>(kMaxDescriptorCount);
}

uint32_t SRVManager::CreateSRV(ID3D12Resource* resource, const D3D12_SHADER_RESOURCE_VIEW_DESC& srvDesc)
{
    uint32_t index = AllocateIndex();

    D3D12_CPU_DESCRIPTOR_HANDLE cpuHandleVisible = srvHeap_->GetCPUDescriptorHandleForHeapStart();
    cpuHandleVisible.ptr += (SIZE_T)index * srvDescriptorSize_;
    device_->CreateShaderResourceView(resource, &srvDesc, cpuHandleVisible);

    // コピー元にするヒープにも同じものを作る
    D3D12_CPU_DESCRIPTOR_HANDLE cpuHandleCopy = srvHeapCPU_->GetCPUDescriptorHandleForHeapStart();
    cpuHandleCopy.ptr += (SIZE_T)index * srvDescriptorSize_;
    device_->CreateShaderResourceView(resource, &srvDesc, cpuHandleCopy);

    return index;
}

uint32_t SRVManager::CreateStructuredBufferSRV(ID3D12Resource* resource, uint32_t numElements, uint32_t stride)
{
    uint32_t index = AllocateIndex();

    D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
    srvDesc.Format = DXGI_FORMAT_UNKNOWN;
    srvDesc.ViewDimension = D3D12_SRV_DIMENSION_BUFFER;
    srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    srvDesc.Buffer.FirstElement = 0;
    srvDesc.Buffer.NumElements = numElements;
    srvDesc.Buffer.StructureByteStride = stride;
    srvDesc.Buffer.Flags = D3D12_BUFFER_SRV_FLAG_NONE;

    device_->CreateShaderResourceView(resource, &srvDesc, GetSRVHandleCPU_Visible(index));
    device_->CreateShaderResourceView(resource, &srvDesc, GetSRVHandleCPU_ForCopying(index));

    return index;
}

uint32_t SRVManager::CreateStructuredBufferUAV(ID3D12Resource* resource, uint32_t numElements, uint32_t stride)
{
    uint32_t index = AllocateIndex();

    D3D12_UNORDERED_ACCESS_VIEW_DESC uavDesc = {};
    uavDesc.Format = DXGI_FORMAT_UNKNOWN;
    uavDesc.ViewDimension = D3D12_UAV_DIMENSION_BUFFER;
    uavDesc.Buffer.FirstElement = 0;
    uavDesc.Buffer.NumElements = numElements;
    uavDesc.Buffer.StructureByteStride = stride;

    device_->CreateUnorderedAccessView(resource, nullptr, &uavDesc, GetSRVHandleCPU_Visible(index));
    device_->CreateUnorderedAccessView(resource, nullptr, &uavDesc, GetSRVHandleCPU_ForCopying(index));

    return index;
}

uint32_t SRVManager::CreateAppendStructuredBufferUAV(ID3D12Resource* resource, ID3D12Resource* counterResource, uint32_t numElements, uint32_t stride)
{
    uint32_t index = AllocateIndex();

    D3D12_UNORDERED_ACCESS_VIEW_DESC uavDesc = {};
    uavDesc.Format = DXGI_FORMAT_UNKNOWN;
    uavDesc.ViewDimension = D3D12_UAV_DIMENSION_BUFFER;
    uavDesc.Buffer.FirstElement = 0;
    uavDesc.Buffer.NumElements = numElements;
    uavDesc.Buffer.StructureByteStride = stride;
    uavDesc.Buffer.CounterOffsetInBytes = 0;
    uavDesc.Buffer.Flags = D3D12_BUFFER_UAV_FLAG_NONE;

    device_->CreateUnorderedAccessView(resource, counterResource, &uavDesc, GetSRVHandleCPU_Visible(index));
    device_->CreateUnorderedAccessView(resource, counterResource, &uavDesc, GetSRVHandleCPU_ForCopying(index));

    return index;
}

uint32_t SRVManager::CreateRawBufferSRV(ID3D12Resource* resource, uint32_t sizeInBytes)
{
    uint32_t index = AllocateIndex();

    D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
    srvDesc.Format = DXGI_FORMAT_R32_TYPELESS;         
    srvDesc.ViewDimension = D3D12_SRV_DIMENSION_BUFFER;
    srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    srvDesc.Buffer.FirstElement = 0;
    srvDesc.Buffer.NumElements = sizeInBytes / 4;      
    srvDesc.Buffer.StructureByteStride = 0;           
    srvDesc.Buffer.Flags = D3D12_BUFFER_SRV_FLAG_RAW;  

    device_->CreateShaderResourceView(resource, &srvDesc, GetSRVHandleCPU_Visible(index));
    device_->CreateShaderResourceView(resource, &srvDesc, GetSRVHandleCPU_ForCopying(index));

    return index;
}

uint32_t SRVManager::CreateRawBufferUAV(ID3D12Resource* resource, uint32_t sizeInBytes)
{
    uint32_t index = AllocateIndex();

    D3D12_UNORDERED_ACCESS_VIEW_DESC uavDesc = {};
    uavDesc.Format = DXGI_FORMAT_R32_TYPELESS;
    uavDesc.ViewDimension = D3D12_UAV_DIMENSION_BUFFER;
    uavDesc.Buffer.NumElements = sizeInBytes / 4;
    uavDesc.Buffer.Flags = D3D12_BUFFER_UAV_FLAG_RAW;

    device_->CreateUnorderedAccessView(resource, nullptr, &uavDesc, GetSRVHandleCPU_Visible(index));
    device_->CreateUnorderedAccessView(resource, nullptr, &uavDesc, GetSRVHandleCPU_ForCopying(index));

    return index;
}

uint32_t SRVManager::CreateUAV(ID3D12Resource* resource, const D3D12_UNORDERED_ACCESS_VIEW_DESC& uavDesc)
{
    uint32_t index = AllocateIndex();

    D3D12_CPU_DESCRIPTOR_HANDLE cpuHandleVisible = GetSRVHandleCPU_Visible(index);
    device_->CreateUnorderedAccessView(resource, nullptr, &uavDesc, cpuHandleVisible);

    D3D12_CPU_DESCRIPTOR_HANDLE cpuHandleCopy = GetSRVHandleCPU_ForCopying(index);
    device_->CreateUnorderedAccessView(resource, nullptr, &uavDesc, cpuHandleCopy);

    return index;
}

uint32_t SRVManager::AllocateIndex()
{
    std::optional<uint32_t> index = allocator_->Allocate();
    if (!index)
    {
        DevError::Fatal(std::format("SRV の枠 ({} 個) が足りなくなった\nSRVManager::kMaxDescriptorCount を増やす", kMaxDescriptorCount));
    }
    return *index;
}

void SRVManager::FreeSRV(uint32_t index)
{
    allocator_->Free(index);
}

D3D12_GPU_DESCRIPTOR_HANDLE SRVManager::GetSRVHandleGPU(uint32_t index) const
{
    D3D12_GPU_DESCRIPTOR_HANDLE gpuHandle = srvHeap_->GetGPUDescriptorHandleForHeapStart();
    gpuHandle.ptr += (SIZE_T)index * srvDescriptorSize_;
    return gpuHandle;
}

D3D12_CPU_DESCRIPTOR_HANDLE SRVManager::GetSRVHandleCPU_Visible(uint32_t index) const
{
    D3D12_CPU_DESCRIPTOR_HANDLE cpuHandle = srvHeap_->GetCPUDescriptorHandleForHeapStart();
    cpuHandle.ptr += (SIZE_T)index * srvDescriptorSize_;
    return cpuHandle;
}

D3D12_CPU_DESCRIPTOR_HANDLE SRVManager::GetSRVHandleCPU_ForCopying(uint32_t index) const
{
    D3D12_CPU_DESCRIPTOR_HANDLE cpuHandle = srvHeapCPU_->GetCPUDescriptorHandleForHeapStart();
    cpuHandle.ptr += (SIZE_T)index * srvDescriptorSize_;
    return cpuHandle;
}

D3D12_CPU_DESCRIPTOR_HANDLE SRVManager::GetSRVHandleCPU(uint32_t index) const
{
    D3D12_CPU_DESCRIPTOR_HANDLE cpuHandle = srvHeap_->GetCPUDescriptorHandleForHeapStart();
    cpuHandle.ptr += (SIZE_T)index * srvDescriptorSize_;
    return cpuHandle;
}

}