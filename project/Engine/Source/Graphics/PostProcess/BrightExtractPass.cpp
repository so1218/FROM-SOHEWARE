#include "pch.h"
#include "BrightExtractPass.h"
#include "GpuBufferFactory.h"
#include "Engine.h"
#include "GraphicsDevice.h"
#include "PSOManager.h"
#include "PIXColors.h"

namespace FS
{

void BrightExtractPass::Initialize(Engine* engine, uint32_t width, uint32_t height, PSOManager* psoManager)
{
    InitializeBase(engine, width, height); 
    psoManager_ = psoManager;

    constantBuffer_ = GpuBufferFactory::CreateMappedConstantBuffer<BrightExtractSettings>(
        engine->GetGraphicsDevice()->GetDevice(),
        &cbData_
    );

    cbData_->threshold = 1.0f;
    cbData_->intensity = 0.80f;
}

void BrightExtractPass::Execute(ID3D12GraphicsCommandList* commandList, const PostEffectContext& context,
    D3D12_GPU_DESCRIPTOR_HANDLE overrideInput)
{
    PIXScopedEvent(commandList, PIXColors::PostProcess, "Bright Extract Pass");

    D3D12_GPU_DESCRIPTOR_HANDLE sceneSrvGPU = context.GetGPUHandle(context.sceneColorSrvIndex);

    PreDraw(commandList);

    ID3D12DescriptorHeap* heaps[] = { context.shaderDescriptorHeap->GetHeap() };
    commandList->SetDescriptorHeaps(1, heaps);

    commandList->SetGraphicsRootSignature(context.rootSignatureManager->GetRootSignature("PostProcess"));

    commandList->SetPipelineState(psoManager_->GetPSO("BrightnessExtract"));
    commandList->SetGraphicsRootDescriptorTable(2, sceneSrvGPU);
    commandList->SetGraphicsRootConstantBufferView(0, constantBuffer_->GetGPUVirtualAddress()); 

    commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    commandList->DrawInstanced(3, 1, 0, 0);

    PostDraw(commandList);
}

}