#include "pch.h"
#include "DSVManager.h"
#include "DevError.h"
#include "DescriptorHeapManager.h"
#include "Logger.h"
#include "ShaderDescriptorHeap.h"

namespace FS
{

void DSVManager::Initialize(
    ID3D12Device* device,
    DescriptorHeapManager* descriptorManager,
    ShaderDescriptorHeap* shaderDescriptorHeap
)
{
    device_ = device;
    shaderDescriptorHeap_ = shaderDescriptorHeap;
    createdDSVCount_ = 0;

    // シェーダーからは使わないので、シェーダーから見えないヒープに作る
    dsvHeap_ = descriptorManager->CreateDescriptorHeap(
        device_,
        D3D12_DESCRIPTOR_HEAP_TYPE_DSV,
        kMaxDSVCount,
        false
    );

    dsvDescriptorSize_ =
        device_->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_DSV);
    dsvHeapStart_ = dsvHeap_->GetCPUDescriptorHandleForHeapStart();
}

uint32_t DSVManager::CreateDepthStencilView(uint32_t width, uint32_t height)
{
    assert(createdDSVCount_ < kMaxDSVCount);

    Microsoft::WRL::ComPtr<ID3D12Resource> resource;

    // シェーダーでも深度を読めるように、TYPELESSで作ってDSVはD24、SRVはR24として見る
    D3D12_RESOURCE_DESC resourceDesc{};
    resourceDesc.Width = width;
    resourceDesc.Height = height;
    resourceDesc.MipLevels = 1;
    resourceDesc.DepthOrArraySize = 1;
    resourceDesc.Format = DXGI_FORMAT_R24G8_TYPELESS;
    resourceDesc.SampleDesc.Count = 1;
    resourceDesc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    resourceDesc.Flags = D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;

    D3D12_HEAP_PROPERTIES heapProperties{};
    heapProperties.Type = D3D12_HEAP_TYPE_DEFAULT;

    D3D12_CLEAR_VALUE depthClearValue{};
    depthClearValue.DepthStencil.Depth = 1.0f;
    depthClearValue.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;

    HRESULT hr = device_->CreateCommittedResource(
        &heapProperties,
        D3D12_HEAP_FLAG_NONE,
        &resourceDesc,
        D3D12_RESOURCE_STATE_DEPTH_WRITE,
        &depthClearValue,
        IID_PPV_ARGS(&resource)
    );
    DevError::FatalIfFailed(hr, "CreateCommittedResource");

    D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc{};
    srvDesc.Format = DXGI_FORMAT_R24_UNORM_X8_TYPELESS;
    srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    srvDesc.Shader4ComponentMapping =
        D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    srvDesc.Texture2D.MipLevels = 1;

    uint32_t srvIndex = shaderDescriptorHeap_->CreateSRV(resource.Get(), srvDesc);
    depthSrvIndices_.push_back(srvIndex);

    depthTextures_.push_back(resource);

    uint32_t dsvIndex = createdDSVCount_++;
    D3D12_CPU_DESCRIPTOR_HANDLE dsvHandle = dsvHeapStart_;
    dsvHandle.ptr +=
        static_cast<SIZE_T>(dsvIndex) * dsvDescriptorSize_;

    D3D12_DEPTH_STENCIL_VIEW_DESC dsvDesc{};
    dsvDesc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
    dsvDesc.ViewDimension = D3D12_DSV_DIMENSION_TEXTURE2D;
    dsvDesc.Flags = D3D12_DSV_FLAG_NONE;

    device_->CreateDepthStencilView(resource.Get(), &dsvDesc, dsvHandle);

    return dsvIndex;
}

D3D12_CPU_DESCRIPTOR_HANDLE DSVManager::GetDSVHandle(uint32_t dsvIndex) const
{
    assert(dsvIndex < createdDSVCount_);
    D3D12_CPU_DESCRIPTOR_HANDLE handle = dsvHeapStart_;
    handle.ptr += static_cast<SIZE_T>(dsvIndex) * dsvDescriptorSize_;
    return handle;
}

ID3D12Resource* DSVManager::GetResource(uint32_t dsvIndex) const
{
    assert(dsvIndex < depthTextures_.size());
    return depthTextures_[dsvIndex].Get();
}

uint32_t FS::DSVManager::GetDSVTextureSRVIndex(uint32_t dsvIndex) const
{
    if (dsvIndex < depthSrvIndices_.size())
    {
        return depthSrvIndices_[dsvIndex];
    }

    return 0;
}

}
