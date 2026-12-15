#include "pch.h"
#include "IPostEffect.h"
#include "Engine.h"
#include "RTVManager.h"
#include "SRVManager.h"

namespace FS
{

IPostEffect::~IPostEffect()
{
    if (engine_->GetSRVManager() && srvIndex_ != 0)
    {
        engine_->GetSRVManager()->FreeSRV(srvIndex_);
        srvIndex_ = 0;
    }
}

void IPostEffect::InitializeBase(Engine* engine, uint32_t width, uint32_t height, DXGI_FORMAT format, bool isCompute)
{
    engine_ = engine;

    Vector4 clearColor(0.0f, 0.0f, 0.0f, 1.0f);

    auto [resource, rtvHandle, srvIndex, uavIndex] =
        engine_->GetOffscreenRTVManager()->CreateOffscreenRenderTarget(
            width, height, clearColor, format, isCompute
        );

    textureResource_ = resource;
    rtvHandle_ = rtvHandle;
    srvIndex_ = srvIndex;
    uavIndex_ = uavIndex;

    viewport_ = { 0.0f, 0.0f, (float)width, (float)height, 0.0f, 1.0f };
    scissorRect_ = { 0, 0, (LONG)width, (LONG)height };
}

D3D12_GPU_DESCRIPTOR_HANDLE IPostEffect::GetSRVHandleGPU()
{
    return engine_->GetSRVManager()
        ? engine_->GetSRVManager()->GetSRVHandleGPU(srvIndex_)
        : D3D12_GPU_DESCRIPTOR_HANDLE{ 0 };
}

void IPostEffect::PreDraw(ID3D12GraphicsCommandList* cmdList)
{
    auto barrier = CD3DX12_RESOURCE_BARRIER::Transition(
        textureResource_.Get(),
        D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,
        D3D12_RESOURCE_STATE_RENDER_TARGET);
    cmdList->ResourceBarrier(1, &barrier);

    cmdList->RSSetViewports(1, &viewport_);
    cmdList->RSSetScissorRects(1, &scissorRect_);
    cmdList->OMSetRenderTargets(1, &rtvHandle_, FALSE, nullptr);

    const float clearColor[] = { 0, 0, 0, 1 };
    cmdList->ClearRenderTargetView(rtvHandle_, clearColor, 0, nullptr);
}

void IPostEffect::PostDraw(ID3D12GraphicsCommandList* cmdList)
{
    auto barrier = CD3DX12_RESOURCE_BARRIER::Transition(
        textureResource_.Get(),
        D3D12_RESOURCE_STATE_RENDER_TARGET,
        D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    cmdList->ResourceBarrier(1, &barrier);
}

}