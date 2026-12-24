#include "pch.h"
#include "FoliageRenderer.h"
#include "DevError.h"
#include "GraphicsDevice.h"
#include "CommandManager.h"
#include "PSOManager.h"
#include "RootSignatureManager.h"
#include "LightManager.h"
#include "ShaderDescriptorHeap.h"
#include "FrameConstants.h"
#include "GpuBufferFactory.h"
#include "EnvironmentManager.h"
#include "PIXColors.h"
#include "RenderStatistics.h"

namespace FS
{

void FoliageRenderer::ReleaseDescriptors(const RenderEnvironment& env)
{
    ShaderDescriptorHeap* shaderDescriptorHeap = env.shaderDescriptorHeap;
    for (TypeResource& typeResource : types_)
    {
        shaderDescriptorHeap->Free(typeResource.generatedSrvIndex);
        shaderDescriptorHeap->Free(typeResource.generatedUavIndex);
        shaderDescriptorHeap->Free(typeResource.counterSrvIndex);
        typeResource.generatedSrvIndex = 0;
        typeResource.generatedUavIndex = 0;
        typeResource.counterSrvIndex = 0;
        for (int i = 0; i < kFrameCount; ++i)
        {
            shaderDescriptorHeap->Free(typeResource.outputUavIndex[i]);
            shaderDescriptorHeap->Free(typeResource.indirectUavIndex[i]);
            typeResource.outputUavIndex[i] = 0;
            typeResource.indirectUavIndex[i] = 0;
        }
    }
}

void FoliageRenderer::Initialize(const RenderEnvironment& env, const std::vector<FoliageTypeConfig>& configs)
{
    if (configs.empty()) return;

    ReleaseDescriptors(env);
    isGenerated_ = false;

    ID3D12Device* device = env.device->GetDevice();
    auto* shaderDescriptorHeap = env.shaderDescriptorHeap;
    size_t numTypes = configs.size();

    types_.resize(numTypes);

    uint32_t* counterResetMapped = nullptr;
    counterResetUploadBuffer_ = GpuBufferFactory::CreateMappedBuffer<uint32_t>(device, 1, &counterResetMapped);
    *counterResetMapped = 0;

    D3D12_DESCRIPTOR_HEAP_DESC heapDesc = {};
    heapDesc.NumDescriptors = 4 * static_cast<uint32_t>(numTypes) * kFrameCount;
    heapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
    heapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
    DevError::FatalIfFailed(device->CreateDescriptorHeap(&heapDesc, IID_PPV_ARGS(&cullingHeap_)), "CreateDescriptorHeap");

    uint32_t handleSize = device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    D3D12_CPU_DESCRIPTOR_HANDLE destCPU = cullingHeap_->GetCPUDescriptorHandleForHeapStart();

    for (int i = 0; i < kFrameCount; ++i)
    {
        cullingDataResource_[i] = GpuBufferFactory::CreateMappedConstantBuffer<FoliageCullingData>(device, &mappedCullingData_[i]);

        for (size_t typeIndex = 0; typeIndex < numTypes; ++typeIndex)
        {
            auto& typeResource = types_[typeIndex];
            if (i == 0)
            {
                typeResource.config = configs[typeIndex];
            }

            typeResource.generationDataResource[i] = GpuBufferFactory::CreateMappedConstantBuffer<FoliageGenerationData>(device, &typeResource.mappedGenData[i]);
            typeResource.materialResource[i] = GpuBufferFactory::CreateMappedConstantBuffer<FoliageMaterialData>(device, &typeResource.mappedMaterial[i]);

            // 生成用のバッファはフレームで分けないので、1つ目のときだけ作る
            if (i == 0)
            {
                typeResource.generatedBuffer = GpuBufferFactory::CreateUAVBufferResource(device, sizeof(FoliageInstanceData) * kMaxInstances);
                typeResource.appendCounterBuffer = GpuBufferFactory::CreateUAVBufferResource(device, sizeof(uint32_t));

                typeResource.generatedSrvIndex = shaderDescriptorHeap->CreateStructuredBufferSRV(typeResource.generatedBuffer.Get(), kMaxInstances, sizeof(FoliageInstanceData));
                typeResource.generatedUavIndex = shaderDescriptorHeap->CreateAppendStructuredBufferUAV(
                    typeResource.generatedBuffer.Get(), typeResource.appendCounterBuffer.Get(), kMaxInstances, sizeof(FoliageInstanceData));

                // 生やした数をカリングのCSが読めるように、カウンターをRawBufferとして見る
                typeResource.counterSrvIndex = shaderDescriptorHeap->CreateRawBufferSRV(typeResource.appendCounterBuffer.Get(), sizeof(uint32_t));
            }

            typeResource.outputInstanceBuffer[i] = GpuBufferFactory::CreateUAVBufferResource(device, sizeof(FoliageInstanceData) * kMaxInstances);
            typeResource.indirectArgsBuffer[i] = GpuBufferFactory::CreateUAVBufferResource(device, sizeof(D3D12_DRAW_INDEXED_ARGUMENTS));

            typeResource.indirectArgsUploadBuffer[i] = GpuBufferFactory::CreateMappedBuffer<D3D12_DRAW_INDEXED_ARGUMENTS>(device, 1, &typeResource.mappedArgs[i]);
            *typeResource.mappedArgs[i] = {};

            typeResource.outputUavIndex[i] = shaderDescriptorHeap->CreateStructuredBufferUAV(typeResource.outputInstanceBuffer[i].Get(), kMaxInstances, sizeof(FoliageInstanceData));
            typeResource.indirectUavIndex[i] = shaderDescriptorHeap->CreateRawBufferUAV(typeResource.indirectArgsBuffer[i].Get(), sizeof(D3D12_DRAW_INDEXED_ARGUMENTS));

            // 毎フレーム写さなくていいように、初期化のときにカリング用のヒープへ写しておく
            device->CopyDescriptorsSimple(1, destCPU, env.shaderDescriptorHeap->GetCopySourceHandleCPU(typeResource.generatedSrvIndex), D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
            destCPU.ptr += handleSize;

            device->CopyDescriptorsSimple(1, destCPU, env.shaderDescriptorHeap->GetCopySourceHandleCPU(typeResource.counterSrvIndex), D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
            destCPU.ptr += handleSize;

            device->CopyDescriptorsSimple(1, destCPU, env.shaderDescriptorHeap->GetCopySourceHandleCPU(typeResource.outputUavIndex[i]), D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
            destCPU.ptr += handleSize;

            device->CopyDescriptorsSimple(1, destCPU, env.shaderDescriptorHeap->GetCopySourceHandleCPU(typeResource.indirectUavIndex[i]), D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
            destCPU.ptr += handleSize;
        }
    }

    D3D12_INDIRECT_ARGUMENT_DESC argDesc = {};
    argDesc.Type = D3D12_INDIRECT_ARGUMENT_TYPE_DRAW_INDEXED;
    D3D12_COMMAND_SIGNATURE_DESC commandSignatureDesc = {};
    commandSignatureDesc.ByteStride = sizeof(D3D12_DRAW_INDEXED_ARGUMENTS);
    commandSignatureDesc.NumArgumentDescs = 1;
    commandSignatureDesc.pArgumentDescs = &argDesc;
    DevError::FatalIfFailed(device->CreateCommandSignature(&commandSignatureDesc, nullptr, IID_PPV_ARGS(&commandSignature_)), "CreateCommandSignature");
}

void FoliageRenderer::BeginFrame()
{
    currentFrameIndex_ = (currentFrameIndex_ + 1) % kFrameCount;
}

void FoliageRenderer::GenerateFoliage(
    const RenderEnvironment& env,
    uint32_t heightMapSrvHandle,
    D3D12_GPU_VIRTUAL_ADDRESS terrainSettingsAddress)
{
    if (types_.empty()) return;

    auto* commandList = env.commandManager->GetCommandList();
    size_t numTypes = types_.size();

    // 初めて生やすときと生やし直すときで、今の状態が違う
    D3D12_RESOURCE_STATES beforeState = isGenerated_ ?
        D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE :
        D3D12_RESOURCE_STATE_UNORDERED_ACCESS;

    std::vector<D3D12_RESOURCE_BARRIER> barriers;
    barriers.reserve(numTypes * 2);

    for (size_t i = 0; i < numTypes; ++i)
    {
        if (isGenerated_)
        {
            barriers.push_back(CD3DX12_RESOURCE_BARRIER::Transition(
                types_[i].generatedBuffer.Get(), beforeState, D3D12_RESOURCE_STATE_UNORDERED_ACCESS));
        }
        barriers.push_back(CD3DX12_RESOURCE_BARRIER::Transition(
            types_[i].appendCounterBuffer.Get(), beforeState, D3D12_RESOURCE_STATE_COPY_DEST));
    }

    if (!barriers.empty())
    {
        commandList->ResourceBarrier(static_cast<uint32_t>(barriers.size()), barriers.data());
    }

    // Appendのカウンターを、アップロードバッファから写して0にする
    for (size_t i = 0; i < numTypes; ++i)
    {
        commandList->CopyBufferRegion(types_[i].appendCounterBuffer.Get(), 0, counterResetUploadBuffer_.Get(), 0, sizeof(uint32_t));
    }

    std::vector<D3D12_RESOURCE_BARRIER> counterBarriers2(numTypes);
    for (size_t i = 0; i < numTypes; ++i)
    {
        counterBarriers2[i] = CD3DX12_RESOURCE_BARRIER::Transition(
            types_[i].appendCounterBuffer.Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
    }
    commandList->ResourceBarrier(static_cast<uint32_t>(numTypes), counterBarriers2.data());

    commandList->SetComputeRootSignature(env.rootSignatureManager->GetRootSignature("FoliageGenerationCS"));
    commandList->SetPipelineState(env.psoManager->GetPSO("FoliageGenerationCS"));

    ID3D12DescriptorHeap* heaps[] = { env.shaderDescriptorHeap->GetHeap() };
    commandList->SetDescriptorHeaps(1, heaps);

    commandList->SetComputeRootConstantBufferView(1, terrainSettingsAddress);
    commandList->SetComputeRootDescriptorTable(2, env.shaderDescriptorHeap->GetGPUHandle(heightMapSrvHandle));

    // 種類ごとに密度マップと設定を渡して生やす
    for (size_t i = 0; i < numTypes; ++i)
    {
        auto& typeResource = types_[i];
        // 生成バッファに入りきらない分は作らない
        FoliageGenerationData generationData = typeResource.config.genData;
        generationData.maxInstanceCount = std::min<uint32_t>(generationData.maxInstanceCount, kMaxInstances);
        memcpy(typeResource.mappedGenData[currentFrameIndex_], &generationData, sizeof(FoliageGenerationData));

        commandList->SetComputeRootConstantBufferView(0, typeResource.generationDataResource[currentFrameIndex_]->GetGPUVirtualAddress());
        commandList->SetComputeRootDescriptorTable(3, env.shaderDescriptorHeap->GetGPUHandle(typeResource.config.densityMapSrvHandle));
        commandList->SetComputeRootDescriptorTable(4, env.shaderDescriptorHeap->GetGPUHandle(typeResource.generatedUavIndex));

        // 1グループ64スレッドでXは1024グループまでとし、シェーダーのkThreadsPerRowと合わせる
        uint32_t groupCount = (generationData.maxInstanceCount + 63) / 64;
        uint32_t groupCountX = std::min(groupCount, 1024u);
        uint32_t groupCountY = (groupCount + 1023) / 1024;
        commandList->Dispatch(groupCountX, std::max(groupCountY, 1u), 1);
    }

    std::vector<D3D12_RESOURCE_BARRIER> readBarriers(numTypes * 2);
    for (size_t i = 0; i < numTypes; ++i)
    {
        readBarriers[i * 2 + 0] = CD3DX12_RESOURCE_BARRIER::Transition(
            types_[i].generatedBuffer.Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
        readBarriers[i * 2 + 1] = CD3DX12_RESOURCE_BARRIER::Transition(
            types_[i].appendCounterBuffer.Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
    }
    commandList->ResourceBarrier(static_cast<uint32_t>(readBarriers.size()), readBarriers.data());

    isGenerated_ = true;
}

void FoliageRenderer::Draw(
    const RenderEnvironment& env,
    ShadowMap* shadowMap,
    const FoliageCullingData& cullingData,
    D3D12_GPU_VIRTUAL_ADDRESS interactionCBAddress,
    D3D12_GPU_DESCRIPTOR_HANDLE interactionSrvHandle)
{
    if (!isGenerated_ || types_.empty() || !mappedCullingData_[currentFrameIndex_])
    {
        return;
    }

    auto* commandList = env.commandManager->GetCommandList();
    ID3D12Device* device = env.device->GetDevice();
    size_t numTypes = types_.size();

    PIXScopedEvent(commandList, FS::PIXColors::Geometry, "Foliage Pass (%zu Types)", numTypes);

    memcpy(mappedCullingData_[currentFrameIndex_], &cullingData, sizeof(FoliageCullingData));
    uint32_t handleSize = device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);

    // 生やしたものを、視錐台と距離で選ぶ
    {
        PIXScopedEvent(commandList, FS::PIXColors::Compute, "Foliage GPU Culling CS Pass");

        commandList->SetComputeRootSignature(env.rootSignatureManager->GetRootSignature("FoliageCullingCS"));
        commandList->SetPipelineState(env.psoManager->GetPSO("FoliageCullingCS"));

        ID3D12DescriptorHeap* cullingHeaps[] = { cullingHeap_.Get() };
        commandList->SetDescriptorHeaps(1, cullingHeaps);

        for (int typeIndex = 0; typeIndex < numTypes; ++typeIndex)
        {
            PIXScopedEvent(commandList, FS::PIXColors::Compute, "Culling CS [Type %d]", typeIndex);

            auto& typeResource = types_[typeIndex];
            memcpy(typeResource.mappedMaterial[currentFrameIndex_], &typeResource.config.material, sizeof(FoliageMaterialData));

            D3D12_DRAW_INDEXED_ARGUMENTS drawArgs = {};
            drawArgs.IndexCountPerInstance = static_cast<uint32_t>(typeResource.config.mesh->GetIndexCount());
            drawArgs.InstanceCount = 0;
            *typeResource.mappedArgs[currentFrameIndex_] = drawArgs;

            D3D12_RESOURCE_BARRIER resetBarrier = CD3DX12_RESOURCE_BARRIER::Transition(
                typeResource.indirectArgsBuffer[currentFrameIndex_].Get(), D3D12_RESOURCE_STATE_INDIRECT_ARGUMENT, D3D12_RESOURCE_STATE_COPY_DEST);
            commandList->ResourceBarrier(1, &resetBarrier);

            commandList->CopyBufferRegion(
                typeResource.indirectArgsBuffer[currentFrameIndex_].Get(), 0,
                typeResource.indirectArgsUploadBuffer[currentFrameIndex_].Get(), 0,
                sizeof(D3D12_DRAW_INDEXED_ARGUMENTS));

            D3D12_RESOURCE_BARRIER csBarriers[2] = {
                CD3DX12_RESOURCE_BARRIER::Transition(typeResource.outputInstanceBuffer[currentFrameIndex_].Get(), D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_UNORDERED_ACCESS),
                CD3DX12_RESOURCE_BARRIER::Transition(typeResource.indirectArgsBuffer[currentFrameIndex_].Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_UNORDERED_ACCESS)
            };
            commandList->ResourceBarrier(2, csBarriers);

            uint32_t slotOffset = static_cast<uint32_t>((currentFrameIndex_ * numTypes + typeIndex) * 4);
            D3D12_GPU_DESCRIPTOR_HANDLE destGPU = cullingHeap_->GetGPUDescriptorHandleForHeapStart();
            destGPU.ptr += slotOffset * handleSize;

            commandList->SetComputeRootConstantBufferView(0, env.frameConstants->GetResource()->GetGPUVirtualAddress());
            commandList->SetComputeRootConstantBufferView(1, cullingDataResource_[currentFrameIndex_]->GetGPUVirtualAddress());

            commandList->SetComputeRootDescriptorTable(2, destGPU); destGPU.ptr += handleSize;
            commandList->SetComputeRootDescriptorTable(3, destGPU); destGPU.ptr += handleSize;
            commandList->SetComputeRootDescriptorTable(4, destGPU); destGPU.ptr += handleSize;
            commandList->SetComputeRootDescriptorTable(5, destGPU);

            // Dispatchの数の上限を超えないように切る
            uint32_t maxGroupsX = 1024;
            uint32_t dispatchX = std::min(static_cast<uint32_t>(kMaxInstances + 63) / 64, maxGroupsX);
            uint32_t dispatchY = (static_cast<uint32_t>(kMaxInstances) + 65535) / 65536;
            commandList->Dispatch(dispatchX, dispatchY, 1);
        }
    }

    // 描く数はカリングのCSが書いたので、ExecuteIndirectで描く
    {
        PIXScopedEvent(commandList, FS::PIXColors::Geometry, "Foliage Indirect Draw Pass");

        commandList->SetPipelineState(env.psoManager->GetPSO("Foliage"));
        commandList->SetGraphicsRootSignature(env.rootSignatureManager->GetRootSignature("Foliage"));
        commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

        ID3D12DescriptorHeap* mainHeaps[] = { env.shaderDescriptorHeap->GetHeap() };
        commandList->SetDescriptorHeaps(1, mainHeaps);

        commandList->SetGraphicsRootConstantBufferView(0, env.frameConstants->GetResource()->GetGPUVirtualAddress());
        commandList->SetGraphicsRootConstantBufferView(1, env.lightManager->GetDirectionalLightResource()->GetGPUVirtualAddress());
        commandList->SetGraphicsRootConstantBufferView(2, EnvironmentManager::GetInstance().GetGlobalEnvironmentResource()->GetGPUVirtualAddress());
        commandList->SetGraphicsRootConstantBufferView(4, interactionCBAddress);

        if (shadowMap)
        {
            commandList->SetGraphicsRootConstantBufferView(5, env.lightManager->GetShadowDataResource()->GetGPUVirtualAddress());
            commandList->SetGraphicsRootDescriptorTable(8, shadowMap->GetSRVHandle());
        }

        commandList->SetGraphicsRootDescriptorTable(9, interactionSrvHandle);

        for (int typeIndex = 0; typeIndex < numTypes; ++typeIndex)
        {
            PIXScopedEvent(commandList, FS::PIXColors::Geometry, "ExecuteIndirect [Type %d]", typeIndex);

            auto& typeResource = types_[typeIndex];

            D3D12_RESOURCE_BARRIER drawBarriers[2] = {
                CD3DX12_RESOURCE_BARRIER::Transition(typeResource.outputInstanceBuffer[currentFrameIndex_].Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE),
                CD3DX12_RESOURCE_BARRIER::Transition(typeResource.indirectArgsBuffer[currentFrameIndex_].Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_INDIRECT_ARGUMENT)
            };
            commandList->ResourceBarrier(2, drawBarriers);

            commandList->SetGraphicsRootConstantBufferView(3, typeResource.materialResource[currentFrameIndex_]->GetGPUVirtualAddress());
            commandList->SetGraphicsRootShaderResourceView(6, typeResource.outputInstanceBuffer[currentFrameIndex_]->GetGPUVirtualAddress());
            commandList->SetGraphicsRootDescriptorTable(7, env.shaderDescriptorHeap->GetGPUHandle(typeResource.config.albedoSrvHandle));

            commandList->IASetVertexBuffers(0, 1, &typeResource.config.mesh->GetVertexBufferView());
            commandList->IASetIndexBuffer(&typeResource.config.mesh->GetIndexBufferView());

            commandList->ExecuteIndirect(
                commandSignature_.Get(), 1,
                typeResource.indirectArgsBuffer[currentFrameIndex_].Get(), 0, nullptr, 0);

            // 次のフレームで生やし直せるように、状態を戻す
            D3D12_RESOURCE_BARRIER restoreBarriers[2] = {
                CD3DX12_RESOURCE_BARRIER::Transition(typeResource.generatedBuffer.Get(), D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_UNORDERED_ACCESS),
                CD3DX12_RESOURCE_BARRIER::Transition(typeResource.appendCounterBuffer.Get(), D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_UNORDERED_ACCESS)
            };
            commandList->ResourceBarrier(2, restoreBarriers);

            // 生成した数はAppendのカウンター、カリングを通った数は引数のInstanceCountにある
            if (env.statistics)
            {
                env.statistics->CopyGpuCount(commandList, RenderStatistics::Category::Foliage, RenderStatistics::CountKind::Candidate,
                    typeResource.appendCounterBuffer.Get(), 0, 1, sizeof(uint32_t), 0, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
                env.statistics->CopyGpuCount(commandList, RenderStatistics::Category::Foliage, RenderStatistics::CountKind::Drawn,
                    typeResource.indirectArgsBuffer[currentFrameIndex_].Get(), 0, 1, sizeof(D3D12_DRAW_INDEXED_ARGUMENTS),
                    offsetof(D3D12_DRAW_INDEXED_ARGUMENTS, InstanceCount), D3D12_RESOURCE_STATE_INDIRECT_ARGUMENT);
            }
        }
    }
}

void FoliageRenderer::UpdateConfigs(const std::vector<FoliageTypeConfig>& configs)
{
    // バッファは作り直さず、設定の値だけを書きかえる
    size_t count = std::min(types_.size(), configs.size());
    for (size_t i = 0; i < count; ++i)
    {
        types_[i].config = configs[i];
    }
}

}
