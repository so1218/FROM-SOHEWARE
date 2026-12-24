#include "pch.h"
#include "BloomPass.h"
#include "GpuBufferFactory.h"
#include "Engine.h"
#include "GraphicsDevice.h"
#include "RTVManager.h"
#include "PSOManager.h"
#include "PIXColors.h"

namespace FS
{

void BloomPass::Initialize(Engine* engine, uint32_t width, uint32_t height, PSOManager* psoManager)
{
    // 半分のサイズからスタート
    uint32_t currentWidth = std::max(1u, width / 2);
    uint32_t currentHeight = std::max(1u, height / 2);
    InitializeBase(engine, currentWidth, currentHeight);
    psoManager_ = psoManager;

    settings_.radius = 1.0f;
    mipChain_.resize(kMaxMipLevels);

    auto* offscreenRTV = engine_->GetOffscreenRTVManager();
    ID3D12Device* device = engine_->GetGraphicsDevice()->GetDevice();

    for (uint32_t i = 0; i < kMaxMipLevels; ++i)
    {
        auto& mip = mipChain_[i];
        mip.width = currentWidth;
        mip.height = currentHeight;

        mip.viewport = { 0.0f, 0.0f, static_cast<float>(currentWidth), static_cast<float>(currentHeight), 0.0f, 1.0f };
        mip.scissorRect = { 0, 0, static_cast<LONG>(currentWidth), static_cast<LONG>(currentHeight) };

        if (i == 0)
        {
            mip.resource = textureResource_;
            mip.rtvHandle = rtvHandle_;
            mip.srvIndex = srvIndex_;
        }
        else
        {
            auto [resource, rtvHandle, srvIndex, uavIndex] = offscreenRTV->CreateOffscreenRenderTarget(
                currentWidth, currentHeight, Vector4(0, 0, 0, 0), DXGI_FORMAT_R16G16B16A16_FLOAT
            );
            mip.resource = resource;
            mip.rtvHandle = rtvHandle;
            mip.srvIndex = srvIndex;
        }

        mip.constantBuffer = GpuBufferFactory::CreateMappedConstantBuffer<BloomSettings>(device, &mip.cbData);
        mip.cbData->texelSize = { 1.0f / currentWidth, 1.0f / currentHeight };
        mip.cbData->radius = 1.0f;

        currentWidth = std::max(1u, currentWidth / 2);
        currentHeight = std::max(1u, currentHeight / 2);
    }
}

void BloomPass::Execute(ID3D12GraphicsCommandList* commandList, const PostEffectContext& context,
    D3D12_GPU_DESCRIPTOR_HANDLE overrideInput)
{
    PIXScopedEvent(commandList, PIXColors::PostProcess, "Bloom Dual Filter Pass");

    D3D12_GPU_DESCRIPTOR_HANDLE inputSRV = (overrideInput.ptr != 0)
        ? overrideInput
        : context.GetGPUHandle(context.sceneColorSrvIndex);

    commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

    // 縮めながらぼかしていき、小さい段ほど広くにじむ
    commandList->SetPipelineState(psoManager_->GetPSO("Downsample"));

    D3D12_GPU_DESCRIPTOR_HANDLE currentInputSRV = inputSRV;

    for (size_t i = 0; i < mipChain_.size(); ++i)
    {
        auto& mip = mipChain_[i];

        CD3DX12_RESOURCE_BARRIER barrier = CD3DX12_RESOURCE_BARRIER::Transition(
            mip.resource.Get(), D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET
        );
        commandList->ResourceBarrier(1, &barrier);

        commandList->RSSetViewports(1, &mip.viewport);
        commandList->RSSetScissorRects(1, &mip.scissorRect);
        commandList->OMSetRenderTargets(1, &mip.rtvHandle, FALSE, nullptr);

        commandList->SetGraphicsRootDescriptorTable(2, currentInputSRV);
        commandList->SetGraphicsRootConstantBufferView(0, mip.constantBuffer->GetGPUVirtualAddress());

        commandList->DrawInstanced(3, 1, 0, 0);

        barrier = CD3DX12_RESOURCE_BARRIER::Transition(
            mip.resource.Get(), D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE
        );
        commandList->ResourceBarrier(1, &barrier);

        currentInputSRV = context.GetGPUHandle(mip.srvIndex);
    }

    // 小さい段から順に広げて、1つ大きい段に足していく
    commandList->SetPipelineState(psoManager_->GetPSO("Upsample"));

    for (int i = static_cast<int>(mipChain_.size()) - 2; i >= 0; --i)
    {
        auto& inputMip = mipChain_[i + 1];
        auto& targetMip = mipChain_[i];

        targetMip.cbData->radius = settings_.radius;

        CD3DX12_RESOURCE_BARRIER barrier = CD3DX12_RESOURCE_BARRIER::Transition(
            targetMip.resource.Get(), D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET
        );
        commandList->ResourceBarrier(1, &barrier);

        commandList->RSSetViewports(1, &targetMip.viewport);
        commandList->RSSetScissorRects(1, &targetMip.scissorRect);
        commandList->OMSetRenderTargets(1, &targetMip.rtvHandle, FALSE, nullptr);

        commandList->SetGraphicsRootDescriptorTable(2, context.GetGPUHandle(inputMip.srvIndex));
        commandList->SetGraphicsRootConstantBufferView(0, targetMip.constantBuffer->GetGPUVirtualAddress());

        commandList->DrawInstanced(3, 1, 0, 0);

        barrier = CD3DX12_RESOURCE_BARRIER::Transition(
            targetMip.resource.Get(), D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE
        );
        commandList->ResourceBarrier(1, &barrier);
    }
}

}
