#include "pch.h"
#include "SSAOPass.h"
#include "Engine.h"
#include "GraphicsDevice.h"
#include "FrameConstants.h"
#include "PSOManager.h"
#include "RootSignatureManager.h"
#include "PIXColors.h"

namespace FS
{

void SSAOPass::Initialize(Engine* engine, uint32_t width, uint32_t height, PSOManager* psoManager)
{
    InitializeBase(engine, width, height, DXGI_FORMAT_R8_UNORM);
    psoManager_ = psoManager;

    constantBuffer_ = GpuBufferFactory::CreateMappedConstantBuffer<SSAOSettings>(
        engine->GetGraphicsDevice()->GetDevice(),
        &cbData_
    );

    cbData_->radius = 1.0f;
    cbData_->intensity = 2.5f;
    cbData_->bias = 0.025f;      
    cbData_->sampleCount = 32;    

    cbData_->fadeStart = 50.0f;  
    cbData_->fadeEnd = 100.0f;
}

void SSAOPass::Execute(ID3D12GraphicsCommandList* commandList, const PostEffectContext& context,
    D3D12_GPU_DESCRIPTOR_HANDLE overrideInput)
{
    PIXScopedEvent(commandList, PIXColors::PostProcess, "SSAO Pass");

    D3D12_GPU_DESCRIPTOR_HANDLE normalSRV = context.GetGPUHandle(context.normalSrvIndex);
    D3D12_GPU_DESCRIPTOR_HANDLE depthSRV = context.GetGPUHandle(context.sceneDepthSrvIndex);

    PreDraw(commandList);

    commandList->SetGraphicsRootSignature(engine_->GetRootSignatureManager()->GetRootSignature("SSAO"));
    commandList->SetPipelineState(psoManager_->GetPSO("SSAO"));

    commandList->SetGraphicsRootConstantBufferView(0, constantBuffer_->GetGPUVirtualAddress());
    commandList->SetGraphicsRootConstantBufferView(1, engine_->GetFrameConstants()->GetResource()->GetGPUVirtualAddress());
    commandList->SetGraphicsRootDescriptorTable(2, normalSRV);
    commandList->SetGraphicsRootDescriptorTable(3, depthSRV);

    commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    commandList->DrawInstanced(3, 1, 0, 0);

    PostDraw(commandList);
}

}