#include "pch.h"
#include "RTVManager.h"
#include "DevError.h"
#include "DescriptorHeapManager.h"
#include "Engine.h"
#include "SwapChain.h"
#include "ShaderDescriptorHeap.h"

namespace FS
{

void RTVManager::Initialize(ID3D12Device* device, IDXGISwapChain4* swapChain, DescriptorHeapManager* descriptorManager)
{
    rtvHandles_.resize(SwapChain::kBufferCount);
    swapChainResources_.resize(SwapChain::kBufferCount);

    // シェーダーからは使わないので、シェーダーから見えないヒープに作る
    rtvDescriptorHeap_ = descriptorManager->CreateDescriptorHeap(device, D3D12_DESCRIPTOR_HEAP_TYPE_RTV, SwapChain::kBufferCount, false);

    D3D12_CPU_DESCRIPTOR_HANDLE rtvHeapStartCPUHandle = rtvDescriptorHeap_->GetCPUDescriptorHandleForHeapStart();

    descriptorSize_ = device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);

    // 画面のバッファはUNORMのまま、書くときにsRGBへ変換させる
    rtvDesc_.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
    rtvDesc_.ViewDimension = D3D12_RTV_DIMENSION_TEXTURE2D;

    for (uint32_t i = 0; i < SwapChain::kBufferCount; ++i)
    {
        HRESULT hr = swapChain->GetBuffer(i, IID_PPV_ARGS(&swapChainResources_[i]));
        DevError::FatalIfFailed(hr, "GetBuffer");

        rtvHandles_[i].ptr = rtvHeapStartCPUHandle.ptr + (SIZE_T)i * descriptorSize_;

        device->CreateRenderTargetView(swapChainResources_[i].Get(), &rtvDesc_, rtvHandles_[i]);
    }
}

D3D12_CPU_DESCRIPTOR_HANDLE RTVManager::GetCurrentBackBufferRTVCPUHandle(SwapChain* swapChainManager)
{
    uint32_t backBufferIndex = swapChainManager->GetSwapChain()->GetCurrentBackBufferIndex();
    assert(backBufferIndex < rtvHandles_.size());
    return rtvHandles_[backBufferIndex];
}

void OffscreenRTVManager::Initialize(ID3D12Device* device, ShaderDescriptorHeap* shaderDescriptorHeap, DescriptorHeapManager* descriptorManager)
{
    device_ = device;
    shaderDescriptorHeap_ = shaderDescriptorHeap;

    rtvDescriptorHeap_ = descriptorManager->CreateDescriptorHeap(device_, D3D12_DESCRIPTOR_HEAP_TYPE_RTV, kMaxRTVCount, false);
    rtvDescriptorSize_ = device_->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
    rtvHeapStart_ = rtvDescriptorHeap_->GetCPUDescriptorHandleForHeapStart();
    offscreenRTVHandles_.resize(kMaxRTVCount);

    createdRTVCount_ = 0;
    defaultClearColor_ = Vector4(0.03f, 0.03f, 0.03f, 1.0f);
}

std::tuple<Microsoft::WRL::ComPtr<ID3D12Resource>, D3D12_CPU_DESCRIPTOR_HANDLE, uint32_t, uint32_t>
OffscreenRTVManager::CreateOffscreenRenderTarget(uint32_t width, uint32_t height, Vector4 clearColor, DXGI_FORMAT format, bool enableUAV)
{
    uint32_t rtvIndex = createdRTVCount_;
    assert(rtvIndex < kMaxRTVCount);
    createdRTVCount_++;

    D3D12_RESOURCE_DESC textureDesc = {};
    textureDesc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    textureDesc.Width = width;
    textureDesc.Height = height;
    textureDesc.DepthOrArraySize = 1;
    textureDesc.MipLevels = 1;
    textureDesc.Format = format;
    textureDesc.SampleDesc.Count = 1;
    textureDesc.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;

    if (enableUAV)
    {
        textureDesc.Flags |= D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
    }

    D3D12_CLEAR_VALUE clearValue = {};
    clearValue.Format = format;
    clearValue.Color[0] = clearColor.x;
    clearValue.Color[1] = clearColor.y;
    clearValue.Color[2] = clearColor.z;
    clearValue.Color[3] = clearColor.w;

    CD3DX12_HEAP_PROPERTIES heapProps(D3D12_HEAP_TYPE_DEFAULT);
    Microsoft::WRL::ComPtr<ID3D12Resource> texture;
    HRESULT hr = device_->CreateCommittedResource(
        &heapProps,
        D3D12_HEAP_FLAG_NONE,
        &textureDesc,
        D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,
        &clearValue,
        IID_PPV_ARGS(&texture)
    );
    DevError::FatalIfFailed(hr, "CreateCommittedResource");

    offscreenTextures_.push_back(texture);

    D3D12_CPU_DESCRIPTOR_HANDLE rtvHandle = rtvHeapStart_;
    rtvHandle.ptr += rtvIndex * rtvDescriptorSize_;
    device_->CreateRenderTargetView(texture.Get(), nullptr, rtvHandle);
    offscreenRTVHandles_[rtvIndex] = rtvHandle;

    D3D12_SHADER_RESOURCE_VIEW_DESC sceneSrvDesc = {};
    sceneSrvDesc.Format = format;
    sceneSrvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    sceneSrvDesc.Texture2D.MipLevels = 1;
    sceneSrvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;

    uint32_t srvIndex = shaderDescriptorHeap_->CreateSRV(texture.Get(), sceneSrvDesc);

    offscreenSrvIndices_.push_back(srvIndex);

    uint32_t uavIndex = 0;
    if (enableUAV)
    {
        D3D12_UNORDERED_ACCESS_VIEW_DESC uavDesc = {};
        uavDesc.Format = format;
        uavDesc.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE2D;
        uavIndex = shaderDescriptorHeap_->CreateUAV(texture.Get(), uavDesc);
    }
    offscreenUavIndices_.push_back(uavIndex);

    return { texture, rtvHandle, srvIndex, uavIndex };
}

}
