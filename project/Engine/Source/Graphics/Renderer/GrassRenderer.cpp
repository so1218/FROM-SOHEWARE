#include "pch.h"
#include "GrassRenderer.h"
#include "DevError.h"
#include "GraphicsDevice.h"
#include "CommandManager.h"
#include "PSOManager.h"
#include "RootSignatureManager.h"
#include "LightManager.h"
#include "ShaderDescriptorHeap.h"
#include "FrameConstants.h"
#include "GpuBufferFactory.h"
#include "PostEffectManager.h"
#include "EnvironmentManager.h"
#include "PIXColors.h"
#include "RenderStatistics.h"

namespace FS
{

void GrassRenderer::ReleaseDescriptors(const RenderEnvironment& env)
{
    ShaderDescriptorHeap* shaderDescriptorHeap = env.shaderDescriptorHeap;
    shaderDescriptorHeap->Free(generatedSrvIndex_);
    shaderDescriptorHeap->Free(generatedUavIndex_);
    generatedSrvIndex_ = 0;
    generatedUavIndex_ = 0;
    for (int i = 0; i < kFrameCount; ++i)
    {
        shaderDescriptorHeap->Free(outputUavIndex_[i]);
        shaderDescriptorHeap->Free(outputSrvIndex_[i]);
        shaderDescriptorHeap->Free(indirectUavIndex_[i]);
        outputUavIndex_[i] = 0;
        outputSrvIndex_[i] = 0;
        indirectUavIndex_[i] = 0;
    }
}

void GrassRenderer::Initialize(const RenderEnvironment& env)
{
    ID3D12Device* device = env.device->GetDevice();
    auto* shaderDescriptorHeap = env.shaderDescriptorHeap;
    ReleaseDescriptors(env);

    D3D12_DRAW_ARGUMENTS drawArgs = { 8, 0, 0, 0 };
    D3D12_DRAW_ARGUMENTS* mappedArgs = nullptr;
    indirectArgsUploadBuffer_ = GpuBufferFactory::CreateMappedBuffer<D3D12_DRAW_ARGUMENTS>(device, 1, &mappedArgs);
    *mappedArgs = drawArgs;

    generatedGrassBuffer_ = GpuBufferFactory::CreateUAVBufferResource(
        device, sizeof(GrassInstanceData) * kMaxInstances);

    generatedSrvIndex_ = shaderDescriptorHeap->CreateStructuredBufferSRV(
        generatedGrassBuffer_.Get(), kMaxInstances, sizeof(GrassInstanceData));
    generatedUavIndex_ = shaderDescriptorHeap->CreateStructuredBufferUAV(
        generatedGrassBuffer_.Get(), kMaxInstances, sizeof(GrassInstanceData));

    generationDataResource_ = GpuBufferFactory::CreateMappedConstantBuffer<GrassGenerationData>(
        device, &mappedGenData_);

    for (int i = 0; i < kFrameCount; ++i)
    {
        outputInstanceBuffer_[i] = GpuBufferFactory::CreateUAVBufferResource(
            device, sizeof(GrassInstanceData) * kMaxInstances);

        indirectArgsBuffer_[i] = GpuBufferFactory::CreateUAVBufferResource(
            device, sizeof(D3D12_DRAW_ARGUMENTS));

        materialResource_[i] = GpuBufferFactory::CreateMappedConstantBuffer<GrassMaterialData>(
            device, &mappedMaterial_[i]);
        cullingDataResource_[i] = GpuBufferFactory::CreateMappedConstantBuffer<GrassCullingData>(
            device, &mappedCullingData_[i]);

        outputUavIndex_[i] = shaderDescriptorHeap->CreateStructuredBufferUAV(
            outputInstanceBuffer_[i].Get(), kMaxInstances, sizeof(GrassInstanceData));
        outputSrvIndex_[i] = shaderDescriptorHeap->CreateStructuredBufferSRV(
            outputInstanceBuffer_[i].Get(), kMaxInstances, sizeof(GrassInstanceData));
        indirectUavIndex_[i] = shaderDescriptorHeap->CreateRawBufferUAV(
            indirectArgsBuffer_[i].Get(), sizeof(D3D12_DRAW_ARGUMENTS));
    }

    D3D12_DESCRIPTOR_HEAP_DESC heapDesc = {};
    heapDesc.NumDescriptors = 16 * kFrameCount;
    heapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
    heapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
    DevError::FatalIfFailed(device->CreateDescriptorHeap(&heapDesc, IID_PPV_ARGS(&cullingHeap_)), "CreateDescriptorHeap");

    D3D12_INDIRECT_ARGUMENT_DESC argDesc = {};
    argDesc.Type = D3D12_INDIRECT_ARGUMENT_TYPE_DRAW;

    D3D12_COMMAND_SIGNATURE_DESC commandSignatureDesc = {};
    commandSignatureDesc.ByteStride = sizeof(D3D12_DRAW_ARGUMENTS);
    commandSignatureDesc.NumArgumentDescs = 1;
    commandSignatureDesc.pArgumentDescs = &argDesc;
    DevError::FatalIfFailed(device->CreateCommandSignature(&commandSignatureDesc, nullptr, IID_PPV_ARGS(&commandSignature_)), "CreateCommandSignature");
}

void GrassRenderer::BeginFrame()
{
    currentFrameIndex_ = (currentFrameIndex_ + 1) % kFrameCount;
}

void GrassRenderer::GenerateGrass(
    const RenderEnvironment& env,
    const GrassGenerationData& genData,
    uint32_t heightMapSrvHandle,
    uint32_t densityMapSrvHandle,
    D3D12_GPU_VIRTUAL_ADDRESS terrainSettingsAddress)
{
    auto* commandList = env.commandManager->GetCommandList();

    // 生成バッファに入りきらない分は作らない
    GrassGenerationData generationData = genData;
    generationData.maxGrassCount = std::min<uint32_t>(generationData.maxGrassCount, kMaxInstances);
    memcpy(mappedGenData_, &generationData, sizeof(GrassGenerationData));

    D3D12_RESOURCE_BARRIER barrier = CD3DX12_RESOURCE_BARRIER::Transition(
        generatedGrassBuffer_.Get(),
        D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,
        D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
    commandList->ResourceBarrier(1, &barrier);

    commandList->SetComputeRootSignature(env.rootSignatureManager->GetRootSignature("GrassGenerationCS"));
    commandList->SetPipelineState(env.psoManager->GetPSO("GrassGenerationCS"));

    ID3D12DescriptorHeap* heaps[] = { env.shaderDescriptorHeap->GetHeap() };
    commandList->SetDescriptorHeaps(1, heaps);

    commandList->SetComputeRootConstantBufferView(0, generationDataResource_->GetGPUVirtualAddress());
    commandList->SetComputeRootConstantBufferView(1, terrainSettingsAddress);

    commandList->SetComputeRootDescriptorTable(2, env.shaderDescriptorHeap->GetGPUHandle(heightMapSrvHandle));
    commandList->SetComputeRootDescriptorTable(3, env.shaderDescriptorHeap->GetGPUHandle(densityMapSrvHandle));
    commandList->SetComputeRootDescriptorTable(4, env.shaderDescriptorHeap->GetGPUHandle(generatedUavIndex_));

    // 1グループ64スレッドでXは1024グループまでとし、シェーダーのkThreadsPerRowと合わせる
    uint32_t groupCount = (generationData.maxGrassCount + 63) / 64;
    uint32_t groupCountX = std::min(groupCount, 1024u);
    uint32_t groupCountY = (groupCount + 1023) / 1024;
    commandList->Dispatch(groupCountX, std::max(groupCountY, 1u), 1);

    barrier = CD3DX12_RESOURCE_BARRIER::Transition(
        generatedGrassBuffer_.Get(),
        D3D12_RESOURCE_STATE_UNORDERED_ACCESS,
        D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
    commandList->ResourceBarrier(1, &barrier);

    totalGeneratedCount_ = generationData.maxGrassCount;
}

void GrassRenderer::Draw(
    const RenderEnvironment& env,
    uint32_t windMapTextureHandle,
    ShadowMap* shadowMap,
    const GrassMaterialData& materialData,
    const GrassCullingData& cullingData,
    D3D12_GPU_VIRTUAL_ADDRESS interactionCBAddress,
    D3D12_GPU_DESCRIPTOR_HANDLE interactionSrvHandle,
    D3D12_GPU_VIRTUAL_ADDRESS fireCBAddress,
    D3D12_GPU_DESCRIPTOR_HANDLE fireSrvHandle)
{
    if (totalGeneratedCount_ == 0)
    {
        return;
    }

    auto* commandList = env.commandManager->GetCommandList();
    ID3D12Device* device = env.device->GetDevice();

    PIXScopedEvent(commandList, FS::PIXColors::Geometry, "Grass Pass (Total Generated: %u)", totalGeneratedCount_);

    memcpy(mappedMaterial_[currentFrameIndex_], &materialData, sizeof(GrassMaterialData));

    GrassCullingData actualCullingData = cullingData;
    actualCullingData.totalInstanceCount = totalGeneratedCount_;
    memcpy(mappedCullingData_[currentFrameIndex_], &actualCullingData, sizeof(GrassCullingData));

    // カリングのCSが数を足していくので、先に0にする
    D3D12_RESOURCE_BARRIER resetBarrier = CD3DX12_RESOURCE_BARRIER::Transition(
        indirectArgsBuffer_[currentFrameIndex_].Get(),
        D3D12_RESOURCE_STATE_INDIRECT_ARGUMENT,
        D3D12_RESOURCE_STATE_COPY_DEST);
    commandList->ResourceBarrier(1, &resetBarrier);

    commandList->CopyBufferRegion(
        indirectArgsBuffer_[currentFrameIndex_].Get(), 0,
        indirectArgsUploadBuffer_.Get(), 0,
        sizeof(D3D12_DRAW_ARGUMENTS));

    {
        PIXScopedEvent(commandList, FS::PIXColors::Compute, "Grass Culling CS");

        D3D12_RESOURCE_BARRIER csBarriers[2] = {};
        csBarriers[0] = CD3DX12_RESOURCE_BARRIER::Transition(
            outputInstanceBuffer_[currentFrameIndex_].Get(),
            D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,
            D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        csBarriers[1] = CD3DX12_RESOURCE_BARRIER::Transition(
            indirectArgsBuffer_[currentFrameIndex_].Get(),
            D3D12_RESOURCE_STATE_COPY_DEST,
            D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        commandList->ResourceBarrier(2, csBarriers);

        commandList->SetComputeRootSignature(env.rootSignatureManager->GetRootSignature("GrassCullingCS"));
        commandList->SetPipelineState(env.psoManager->GetPSO("GrassCullingCS"));

        ID3D12DescriptorHeap* heaps[] = { cullingHeap_.Get() };
        commandList->SetDescriptorHeaps(1, heaps);

        // フレームごとに書く場所をずらし、GPUが読んでいる最中のディスクリプタを書きかえない
        uint32_t handleSize = device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
        uint32_t destOffset = 3 * currentFrameIndex_;

        D3D12_CPU_DESCRIPTOR_HANDLE destCPU = cullingHeap_->GetCPUDescriptorHandleForHeapStart();
        destCPU.ptr += destOffset * handleSize;

        D3D12_GPU_DESCRIPTOR_HANDLE destGPU = cullingHeap_->GetGPUDescriptorHandleForHeapStart();
        destGPU.ptr += destOffset * handleSize;

        device->CopyDescriptorsSimple(1, CD3DX12_CPU_DESCRIPTOR_HANDLE(destCPU, 0, handleSize), env.shaderDescriptorHeap->GetCopySourceHandleCPU(generatedSrvIndex_), D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
        device->CopyDescriptorsSimple(1, CD3DX12_CPU_DESCRIPTOR_HANDLE(destCPU, 1, handleSize), env.shaderDescriptorHeap->GetCopySourceHandleCPU(outputUavIndex_[currentFrameIndex_]), D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
        device->CopyDescriptorsSimple(1, CD3DX12_CPU_DESCRIPTOR_HANDLE(destCPU, 2, handleSize), env.shaderDescriptorHeap->GetCopySourceHandleCPU(indirectUavIndex_[currentFrameIndex_]), D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);

        commandList->SetComputeRootConstantBufferView(0, env.frameConstants->GetResource()->GetGPUVirtualAddress());
        commandList->SetComputeRootConstantBufferView(1, cullingDataResource_[currentFrameIndex_]->GetGPUVirtualAddress());
        commandList->SetComputeRootDescriptorTable(2, CD3DX12_GPU_DESCRIPTOR_HANDLE(destGPU, 0, handleSize));
        commandList->SetComputeRootDescriptorTable(3, CD3DX12_GPU_DESCRIPTOR_HANDLE(destGPU, 1, handleSize));
        commandList->SetComputeRootDescriptorTable(4, CD3DX12_GPU_DESCRIPTOR_HANDLE(destGPU, 2, handleSize));

        // 生成と同じく、1グループ64スレッドでXは1024グループまでとし、シェーダーのkThreadsPerRowと合わせる
        const uint32_t totalGroups = (totalGeneratedCount_ + 63) / 64;
        const uint32_t groupCountX = std::min(totalGroups, 1024u);
        const uint32_t groupCountY = (totalGroups + 1023) / 1024;
        commandList->Dispatch(groupCountX, std::max(groupCountY, 1u), 1);
    }

    {
        PIXScopedEvent(commandList, FS::PIXColors::Geometry, "Grass ExecuteIndirect Draw");

        D3D12_RESOURCE_BARRIER drawBarriers[2] = {};
        drawBarriers[0] = CD3DX12_RESOURCE_BARRIER::Transition(
            outputInstanceBuffer_[currentFrameIndex_].Get(),
            D3D12_RESOURCE_STATE_UNORDERED_ACCESS,
            D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
        drawBarriers[1] = CD3DX12_RESOURCE_BARRIER::Transition(
            indirectArgsBuffer_[currentFrameIndex_].Get(),
            D3D12_RESOURCE_STATE_UNORDERED_ACCESS,
            D3D12_RESOURCE_STATE_INDIRECT_ARGUMENT);
        commandList->ResourceBarrier(2, drawBarriers);

        commandList->SetPipelineState(env.psoManager->GetPSO("Grass"));
        commandList->SetGraphicsRootSignature(env.rootSignatureManager->GetRootSignature("Grass"));
        commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);

        ID3D12DescriptorHeap* mainHeaps[] = { env.shaderDescriptorHeap->GetHeap() };
        commandList->SetDescriptorHeaps(1, mainHeaps);

        commandList->SetGraphicsRootConstantBufferView(0, env.frameConstants->GetResource()->GetGPUVirtualAddress());
        commandList->SetGraphicsRootConstantBufferView(1, env.lightManager->GetDirectionalLightResource()->GetGPUVirtualAddress());
        commandList->SetGraphicsRootConstantBufferView(2, materialResource_[currentFrameIndex_]->GetGPUVirtualAddress());
        commandList->SetGraphicsRootConstantBufferView(3, cullingDataResource_[currentFrameIndex_]->GetGPUVirtualAddress());
        commandList->SetGraphicsRootConstantBufferView(4, EnvironmentManager::GetInstance().GetGlobalEnvironmentResource()->GetGPUVirtualAddress());
        commandList->SetGraphicsRootConstantBufferView(5, interactionCBAddress);

        if (shadowMap)
        {
            commandList->SetGraphicsRootConstantBufferView(6, env.lightManager->GetShadowDataResource()->GetGPUVirtualAddress());
            commandList->SetGraphicsRootDescriptorTable(9, shadowMap->GetSRVHandle());
        }

        commandList->SetGraphicsRootShaderResourceView(7, outputInstanceBuffer_[currentFrameIndex_]->GetGPUVirtualAddress());
        commandList->SetGraphicsRootDescriptorTable(8, env.shaderDescriptorHeap->GetGPUHandle(windMapTextureHandle));
        commandList->SetGraphicsRootDescriptorTable(10, interactionSrvHandle);
        commandList->SetGraphicsRootDescriptorTable(11, fireSrvHandle);
        commandList->SetGraphicsRootConstantBufferView(12, fireCBAddress);

        commandList->ExecuteIndirect(commandSignature_.Get(), 1, indirectArgsBuffer_[currentFrameIndex_].Get(), 0, nullptr, 0);

        commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    }

    // カリングを通った数は、カリングのCSが引数のInstanceCountに足している
    if (env.statistics)
    {
        env.statistics->AddCpuCount(RenderStatistics::Category::Grass, RenderStatistics::CountKind::Candidate, totalGeneratedCount_);
        env.statistics->CopyGpuCount(commandList, RenderStatistics::Category::Grass, RenderStatistics::CountKind::Drawn,
            indirectArgsBuffer_[currentFrameIndex_].Get(), 0, 1, sizeof(D3D12_DRAW_ARGUMENTS), offsetof(D3D12_DRAW_ARGUMENTS, InstanceCount),
            D3D12_RESOURCE_STATE_INDIRECT_ARGUMENT);
    }
}

}
