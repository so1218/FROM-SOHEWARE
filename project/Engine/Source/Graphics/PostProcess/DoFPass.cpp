#include "pch.h"
#include "DoFPass.h"
#include "GpuBufferFactory.h"
#include "Engine.h"
#include "GraphicsDevice.h"
#include "FrameConstants.h"
#include "RootSignatureManager.h"
#include "PSOManager.h"
#include "PIXColors.h"

namespace FS
{

void DoFPass::Initialize(Engine* engine,
    uint32_t width,
    uint32_t height,
    PSOManager* psoManager)
{
    InitializeBase(engine, width, height, DXGI_FORMAT_R16G16B16A16_FLOAT);
    psoManager_ = psoManager;

    constantBuffer_ = GpuBufferFactory::CreateMappedConstantBuffer<DoFSettings>(
        engine->GetGraphicsDevice()->GetDevice(),
        &cbData_
    );

    cbData_->focusDistance = 10.0f;
    cbData_->focusRange = 5.0f;
    cbData_->transitionRange = 5.0f;
    cbData_->bokehRadius = 5.0f;
    cbData_->bokehHighlightThreshold = 1.0f;
    cbData_->bokehHighlightIntensity = 50.0f;
}

void DoFPass::Execute(ID3D12GraphicsCommandList* commandList, const PostEffectContext& context,
    D3D12_GPU_DESCRIPTOR_HANDLE overrideInput)
{
    PIXScopedEvent(commandList, PIXColors::PostProcess, "Depth Of Field Pass");

    D3D12_GPU_DESCRIPTOR_HANDLE sceneSrvGPU = context.GetGPUHandle(context.sceneColorSrvIndex);
    D3D12_GPU_DESCRIPTOR_HANDLE depthSrvGPU = context.GetGPUHandle(context.sceneDepthSrvIndex);

    PreDraw(commandList);

    commandList->SetGraphicsRootSignature(
        engine_->GetRootSignatureManager()->GetRootSignature("DoF"));
    commandList->SetPipelineState(
        psoManager_->GetPSO("DoF"));

    commandList->SetGraphicsRootConstantBufferView(
        0, constantBuffer_->GetGPUVirtualAddress());

    commandList->SetGraphicsRootConstantBufferView(
        1,
        engine_->GetFrameConstants()->GetResource()->GetGPUVirtualAddress());

    commandList->SetGraphicsRootDescriptorTable(2, sceneSrvGPU);
    commandList->SetGraphicsRootDescriptorTable(3, depthSrvGPU);

    commandList->DrawInstanced(3, 1, 0, 0);

    PostDraw(commandList);
}

}
