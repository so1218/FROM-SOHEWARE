#include "pch.h"
#include "FinalCompositePass.h"
#include "DevError.h"
#include "GpuBufferFactory.h"
#include "Engine.h"
#include "GraphicsDevice.h"
#include "FrameConstants.h"
#include "PSOManager.h"
#include "PIXColors.h"

namespace FS
{

void FinalCompositePass::Initialize(
    Engine* engine,
    uint32_t width,
    uint32_t height,
    PSOManager* psoManager,
    ShaderDescriptorHeap* shaderDescriptorHeap)
{
    InitializeBase(engine, width, height);
    psoManager_ = psoManager;
    shaderDescriptorHeap_ = shaderDescriptorHeap;

    ID3D12Device* device = engine->GetGraphicsDevice()->GetDevice();

    constantBuffer_ = GpuBufferFactory::CreateMappedConstantBuffer<FinalCompositeSettings>(
        device,
        &cbData_
    );

    cbData_->bloomIntensity = 0.8f;
    cbData_->enableSSAO = false;
    cbData_->enableDoF = false;
    cbData_->enableVolumetricFog = false;
    cbData_->dofStrength = 1.0f;

    D3D12_DESCRIPTOR_HEAP_DESC heapDesc = {};
    heapDesc.NumDescriptors = 6;
    heapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
    heapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;

    DevError::FatalIfFailed(device->CreateDescriptorHeap(
        &heapDesc,
        IID_PPV_ARGS(&passHeap_)
    ), "CreateDescriptorHeap");

    passHeap_->SetName(L"FinalCompositePass_Heap");
}

void FinalCompositePass::SetupInputViews(
    ID3D12Device* device,
    D3D12_CPU_DESCRIPTOR_HANDLE sceneCPU,
    D3D12_CPU_DESCRIPTOR_HANDLE bloomCPU,
    D3D12_CPU_DESCRIPTOR_HANDLE dofCPU,
    D3D12_CPU_DESCRIPTOR_HANDLE depthCPU,
    D3D12_CPU_DESCRIPTOR_HANDLE volumetricFogSRV,
    D3D12_CPU_DESCRIPTOR_HANDLE ssaoSRV
)
{
    D3D12_CPU_DESCRIPTOR_HANDLE destHandle =
        passHeap_->GetCPUDescriptorHandleForHeapStart();

    uint32_t descriptorSize =
        device->GetDescriptorHandleIncrementSize(
            D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV
        );

    device->CopyDescriptorsSimple(
        1, destHandle, sceneCPU, D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV
    );
    destHandle.ptr += descriptorSize;

    device->CopyDescriptorsSimple(
        1, destHandle, bloomCPU, D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV
    );
    destHandle.ptr += descriptorSize;

    device->CopyDescriptorsSimple(
        1, destHandle, dofCPU, D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV
    );
    destHandle.ptr += descriptorSize;

    device->CopyDescriptorsSimple(
        1, destHandle, depthCPU, D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV
    );
    destHandle.ptr += descriptorSize;

    device->CopyDescriptorsSimple(1, destHandle, volumetricFogSRV, D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    destHandle.ptr += descriptorSize;

    device->CopyDescriptorsSimple(1, destHandle, ssaoSRV, D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    destHandle.ptr += descriptorSize;
}

void FinalCompositePass::Execute(ID3D12GraphicsCommandList* commandList, const PostEffectContext& context,
    D3D12_GPU_DESCRIPTOR_HANDLE overrideInput)
{
    PIXScopedEvent(commandList, PIXColors::PostProcess, "Final Composite Pass");

    PreDraw(commandList);

    commandList->SetPipelineState(
        psoManager_->GetPSO("FinalComposite")
    );

    ID3D12DescriptorHeap* heaps[] = { passHeap_.Get() };
    commandList->SetDescriptorHeaps(1, heaps);

    commandList->SetGraphicsRootConstantBufferView(
        0, constantBuffer_->GetGPUVirtualAddress()
    );

    commandList->SetGraphicsRootConstantBufferView(
        1,
        engine_->GetFrameConstants()
        ->GetResource()
        ->GetGPUVirtualAddress()
    );

    commandList->SetGraphicsRootDescriptorTable(
        2,
        passHeap_->GetGPUDescriptorHandleForHeapStart()
    );

    commandList->IASetPrimitiveTopology(
        D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST
    );
    commandList->DrawInstanced(3, 1, 0, 0);

    PostDraw(commandList);
}

}
