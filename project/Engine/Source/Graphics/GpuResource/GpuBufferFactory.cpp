#include "pch.h"
#include "GpuBufferFactory.h"

namespace FS
{

Microsoft::WRL::ComPtr<ID3D12Resource> GpuBufferFactory::CreateBufferResource(
    ID3D12Device* device,
    size_t sizeInBytes,
    D3D12_RESOURCE_FLAGS flags, 
    D3D12_RESOURCE_STATES initialState, 
    D3D12_HEAP_TYPE heapType
)
{
    D3D12_HEAP_PROPERTIES heapProperties = {};
    heapProperties.Type = heapType; 

    D3D12_RESOURCE_DESC resourceDesc = {}; 
    resourceDesc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    resourceDesc.Width = sizeInBytes;
    resourceDesc.Height = 1;
    resourceDesc.DepthOrArraySize = 1;
    resourceDesc.MipLevels = 1;
    resourceDesc.SampleDesc.Count = 1;
    resourceDesc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    resourceDesc.Flags = flags; 

    Microsoft::WRL::ComPtr<ID3D12Resource> bufferResource = nullptr;
    HRESULT hr = device->CreateCommittedResource(
        &heapProperties,
        D3D12_HEAP_FLAG_NONE,
        &resourceDesc,
        initialState,
        nullptr,
        IID_PPV_ARGS(&bufferResource)
    );

    assert(SUCCEEDED(hr));

    if (FAILED(hr))
    {
        return nullptr;
    }

    return bufferResource;
}

Microsoft::WRL::ComPtr<ID3D12Resource> GpuBufferFactory::CreateUAVBufferResource(ID3D12Device* device, size_t size)
{
    Microsoft::WRL::ComPtr<ID3D12Resource> resource;

    // GPUだけが読み書きするので、DEFAULTヒープに作る
    CD3DX12_HEAP_PROPERTIES heapProps(D3D12_HEAP_TYPE_DEFAULT);

    CD3DX12_RESOURCE_DESC desc = CD3DX12_RESOURCE_DESC::Buffer(
        size,
        D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS
    );

    HRESULT hr = device->CreateCommittedResource(
        &heapProps,
        D3D12_HEAP_FLAG_NONE,
        &desc,
        D3D12_RESOURCE_STATE_COMMON,
        nullptr,
        IID_PPV_ARGS(&resource)
    );

    if (FAILED(hr))
    {
        // 失敗してもnullのまま返す
    }

    return resource;
}

}