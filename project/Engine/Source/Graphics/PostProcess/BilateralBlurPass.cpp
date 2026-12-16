#include "pch.h"
#include "BilateralBlurPass.h"
#include "Engine.h"
#include "GraphicsDevice.h"
#include "RTVManager.h"
#include "FrameConstants.h"
#include "PSOManager.h"
#include "RootSignatureManager.h"
#include "ShaderDescriptorHeap.h"
#include "PIXColors.h"

namespace FS
{

BilateralBlurPass::~BilateralBlurPass()
{
    if (engine_->GetShaderDescriptorHeap() && intermediateSRVIndex_ != 0)
    {
        engine_->GetShaderDescriptorHeap()->Free(intermediateSRVIndex_);
        intermediateSRVIndex_ = 0;
    }
}

void BilateralBlurPass::Initialize(Engine* engine, uint32_t width, uint32_t height, PSOManager* psoManager)
{
    InitializeBase(engine, width, height, DXGI_FORMAT_R8_UNORM);
    psoManager_ = psoManager;

    Vector4 clearColor(0.0f, 0.0f, 0.0f, 1.0f);
    auto [resource, rtvHandle, srvIndex, uavIndex] = engine_->GetOffscreenRTVManager()->CreateOffscreenRenderTarget(
        width, height, clearColor, DXGI_FORMAT_R8_UNORM
    );
    intermediateResource_ = resource;
    intermediateRTV_ = rtvHandle;
    intermediateSRVIndex_ = srvIndex;

    auto device = engine->GetGraphicsDevice()->GetDevice();
   
    constantBufferBlurX_ = GpuBufferFactory::CreateMappedConstantBuffer<BilateralBlurSettings>(
        device,
        &cbDataBlurX_
    );

    constantBufferBlurY_ = GpuBufferFactory::CreateMappedConstantBuffer<BilateralBlurSettings>(
        device,
        &cbDataBlurY_
    );

    settingsData_->texelSize = { 1.0f / width, 1.0f / height };
    settingsData_->depthTolerance = 1.0f;
    settingsData_->normalTolerance = 16.0f;

    *cbDataBlurX_ = *settingsData_;
    cbDataBlurX_->direction = { 1.0f, 0.0f };

    *cbDataBlurY_ = *settingsData_;
    cbDataBlurY_->direction = { 0.0f, 1.0f };
}

void BilateralBlurPass::Execute(ID3D12GraphicsCommandList* commandList, const PostEffectContext& context,
    D3D12_GPU_DESCRIPTOR_HANDLE overrideInput)
{
    PIXScopedEvent(commandList, PIXColors::PostProcess, "Bilateral Blur Pass");

    D3D12_GPU_DESCRIPTOR_HANDLE inputSRV = (overrideInput.ptr != 0)
        ? overrideInput
        : context.GetGPUHandle(context.sceneColorSrvIndex);
    D3D12_GPU_DESCRIPTOR_HANDLE depthSRV = context.GetGPUHandle(context.sceneDepthSrvIndex);
    D3D12_GPU_DESCRIPTOR_HANDLE normalSRV = context.GetGPUHandle(context.normalSrvIndex);

    cbDataBlurX_->depthTolerance = settingsData_->depthTolerance;
    cbDataBlurX_->normalTolerance = settingsData_->normalTolerance;
    cbDataBlurY_->depthTolerance = settingsData_->depthTolerance;
    cbDataBlurY_->normalTolerance = settingsData_->normalTolerance;

    commandList->SetGraphicsRootSignature(engine_->GetRootSignatureManager()->GetRootSignature("BilateralBlur"));
    commandList->SetPipelineState(psoManager_->GetPSO("BilateralBlur"));
    commandList->SetGraphicsRootConstantBufferView(1, engine_->GetFrameConstants()->GetResource()->GetGPUVirtualAddress());

    // 横にぼかして中間バッファへ書き、そのあと縦にぼかして出力へ書く

    auto barrierToRTV = CD3DX12_RESOURCE_BARRIER::Transition(
        intermediateResource_.Get(),
        D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,
        D3D12_RESOURCE_STATE_RENDER_TARGET);
    commandList->ResourceBarrier(1, &barrierToRTV);

    commandList->RSSetViewports(1, &viewport_);
    commandList->RSSetScissorRects(1, &scissorRect_);
    commandList->OMSetRenderTargets(1, &intermediateRTV_, FALSE, nullptr);
    const float clearColor[] = { 0, 0, 0, 1 };
    commandList->ClearRenderTargetView(intermediateRTV_, clearColor, 0, nullptr);

    commandList->SetGraphicsRootConstantBufferView(0, constantBufferBlurX_->GetGPUVirtualAddress());

    commandList->SetGraphicsRootDescriptorTable(2, inputSRV);
    commandList->SetGraphicsRootDescriptorTable(3, depthSRV); 
    commandList->SetGraphicsRootDescriptorTable(4, normalSRV); 

    commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    commandList->DrawInstanced(3, 1, 0, 0);

    auto barrierToSRV = CD3DX12_RESOURCE_BARRIER::Transition(
        intermediateResource_.Get(),
        D3D12_RESOURCE_STATE_RENDER_TARGET,
        D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    commandList->ResourceBarrier(1, &barrierToSRV);

    PreDraw(commandList);

    commandList->SetGraphicsRootConstantBufferView(0, constantBufferBlurY_->GetGPUVirtualAddress());

    D3D12_GPU_DESCRIPTOR_HANDLE intermediateSRVHandle = engine_->GetShaderDescriptorHeap()->GetGPUHandle(intermediateSRVIndex_);
    commandList->SetGraphicsRootDescriptorTable(2, intermediateSRVHandle);

    commandList->SetGraphicsRootDescriptorTable(3, depthSRV);
    commandList->SetGraphicsRootDescriptorTable(4, normalSRV);

    commandList->DrawInstanced(3, 1, 0, 0);

    PostDraw(commandList);
}

}