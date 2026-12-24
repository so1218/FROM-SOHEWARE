#include "pch.h"
#include "PostEffectPass.h"
#include "Engine.h"
#include "RTVManager.h"
#include "ShaderDescriptorHeap.h"

namespace FS
{

PostEffectPass::~PostEffectPass()
{
    if (engine_->GetShaderDescriptorHeap() && srvIndex_ != 0)
    {
        engine_->GetShaderDescriptorHeap()->Free(srvIndex_);
        srvIndex_ = 0;
    }
}

void PostEffectPass::InitializeBase(Engine* engine, uint32_t width, uint32_t height, DXGI_FORMAT format, bool isCompute)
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

    viewport_ = { 0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height), 0.0f, 1.0f };
    scissorRect_ = { 0, 0, (LONG)width, (LONG)height };
}

D3D12_GPU_DESCRIPTOR_HANDLE PostEffectPass::GetGPUHandle()
{
    return engine_->GetShaderDescriptorHeap()
        ? engine_->GetShaderDescriptorHeap()->GetGPUHandle(srvIndex_)
        : D3D12_GPU_DESCRIPTOR_HANDLE{ 0 };
}

void PostEffectPass::PreDraw(ID3D12GraphicsCommandList* commandList)
{
    auto barrier = CD3DX12_RESOURCE_BARRIER::Transition(
        textureResource_.Get(),
        D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,
        D3D12_RESOURCE_STATE_RENDER_TARGET);
    commandList->ResourceBarrier(1, &barrier);

    commandList->RSSetViewports(1, &viewport_);
    commandList->RSSetScissorRects(1, &scissorRect_);
    commandList->OMSetRenderTargets(1, &rtvHandle_, FALSE, nullptr);

    const float clearColor[] = { 0, 0, 0, 1 };
    commandList->ClearRenderTargetView(rtvHandle_, clearColor, 0, nullptr);
}

void PostEffectPass::PostDraw(ID3D12GraphicsCommandList* commandList)
{
    auto barrier = CD3DX12_RESOURCE_BARRIER::Transition(
        textureResource_.Get(),
        D3D12_RESOURCE_STATE_RENDER_TARGET,
        D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    commandList->ResourceBarrier(1, &barrier);
}

}
