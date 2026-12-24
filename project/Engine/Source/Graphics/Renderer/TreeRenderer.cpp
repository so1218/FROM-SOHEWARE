#include "pch.h"
#include "TreeRenderer.h"
#include "DevError.h"
#include "GpuBufferFactory.h"
#include "PSOManager.h"
#include "RootSignatureManager.h"
#include "LightManager.h"
#include "ShaderDescriptorHeap.h"
#include "FrameConstants.h"
#include "CommandManager.h"
#include "RenderStatistics.h"
#include "GraphicsDevice.h"
#include "EnvironmentManager.h"
#include "Frustum.h"
#include "PIXColors.h"

namespace FS
{

void TreeRenderer::Initialize(const RenderEnvironment& env)
{
    device_ = env.device;
    auto* device = device_->GetDevice();
    auto* shaderDescriptorHeap = env.shaderDescriptorHeap;

    const uint32_t maxTotalInstances = kMaxInstances * kMaxPasses;
    const uint32_t maxTotalBatches = kMaxBatches * kMaxPasses;

    for (int i = 0; i < kFrameCount; ++i)
    {
        frameResources_[i].inputInstanceBuffer = GpuBufferFactory::CreateMappedBuffer<TreeInstanceData>(
            device, maxTotalInstances, &frameResources_[i].mappedInputInstanceData);

        frameResources_[i].outputInstanceBuffer = GpuBufferFactory::CreateUAVBufferResource(
            device, sizeof(TreeInstanceData) * maxTotalInstances);

        frameResources_[i].outputSrvIndex = shaderDescriptorHeap->CreateStructuredBufferSRV(
            frameResources_[i].outputInstanceBuffer.Get(), maxTotalInstances, sizeof(TreeInstanceData));

        frameResources_[i].indirectArgsBuffer = GpuBufferFactory::CreateUAVBufferResource(
            device, sizeof(AlignedDrawIndexedArguments) * maxTotalBatches);

        frameResources_[i].indirectArgsUploadBuffer = GpuBufferFactory::CreateMappedBuffer<AlignedDrawIndexedArguments>(
            device, maxTotalBatches, &frameResources_[i].mappedIndirectArgs);

        frameResources_[i].cullingDataBuffer = GpuBufferFactory::CreateMappedConstantBufferArray<TreeCullingData>(
            device, maxTotalBatches, &frameResources_[i].mappedCullingData);
    }

    D3D12_DESCRIPTOR_HEAP_DESC heapDesc = {};
    heapDesc.NumDescriptors = maxTotalBatches * 3 * kFrameCount;
    heapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
    heapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
    DevError::FatalIfFailed(device->CreateDescriptorHeap(&heapDesc, IID_PPV_ARGS(&cullingHeap_)), "CreateDescriptorHeap");

    D3D12_INDIRECT_ARGUMENT_DESC argDesc = {};
    argDesc.Type = D3D12_INDIRECT_ARGUMENT_TYPE_DRAW_INDEXED;

    D3D12_COMMAND_SIGNATURE_DESC commandSignatureDesc = {};
    commandSignatureDesc.ByteStride = sizeof(AlignedDrawIndexedArguments);
    commandSignatureDesc.NumArgumentDescs = 1;
    commandSignatureDesc.pArgumentDescs = &argDesc;
    DevError::FatalIfFailed(device->CreateCommandSignature(&commandSignatureDesc, nullptr, IID_PPV_ARGS(&commandSignature_)), "CreateCommandSignature");
}

void TreeRenderer::BeginFrame()
{
    submissions_.clear();
    batches_.clear();
    currentInstanceLocation_ = 0;
    currentPassIndex_ = 0;

    currentFrameIndex_ = (currentFrameIndex_ + 1) % kFrameCount;
}

const std::vector<Mesh>& TreeRenderer::GetOrCreateBatch(const ModelData& modelData)
{
    auto it = meshCache_.find(&modelData);
    if (it != meshCache_.end()) return it->second.meshes;

    ModelBatch batch;
    batch.meshes.resize(modelData.meshes.size());

    for (size_t i = 0; i < modelData.meshes.size(); ++i)
    {
        batch.meshes[i].Initialize(device_->GetDevice(), modelData.meshes[i].vertices, modelData.meshes[i].indices);
        batch.meshes[i].SetVertexCount(static_cast<uint32_t>(modelData.meshes[i].vertices.size()));
        batch.meshes[i].SetIndexCount(static_cast<uint32_t>(modelData.meshes[i].indices.size()));
    }

    meshCache_[&modelData] = std::move(batch);
    return meshCache_[&modelData].meshes;
}

void TreeRenderer::Submit(
    const WorldTransform& worldTransform,
    const ModelData& modelData,
    const TreeMaterial& treeMaterial)
{
    GetOrCreateBatch(modelData);

    // ノードをたどり、メッシュごとのワールド行列を集める
    std::function<void(const Node&, const Matrix4x4&)> Traverse =
        [&](const Node& node, const Matrix4x4& parentMatrix)
        {
            Matrix4x4 currentWorld = node.localMatrix * parentMatrix;

            for (unsigned int meshIndex : node.meshIndices)
            {
                if (submissions_.size() >= kMaxInstances) return;

                TreeSubmission submission{};
                submission.modelData = &modelData;
                submission.meshIndex = meshIndex;
                submission.treeMaterial = treeMaterial;
                submission.worldMatrix = currentWorld;

                // メッシュIndex 0を幹、1以降を葉
                submission.isLeaf = (meshIndex >= 1);
                if (submission.isLeaf && !treeMaterial.isLeafVisible)
                {
                    continue;
                }

                submissions_.push_back(submission);
            }

            for (const auto& child : node.children)
            {
                Traverse(child, currentWorld);
            }
        };

    Traverse(modelData.rootNode, worldTransform.GetWorldMatrix());
}

void TreeRenderer::PrepareBatches()
{
    batches_.clear();
    if (submissions_.empty()) return;

    // 同じメッシュとマテリアルが並ぶように並べる
    std::sort(submissions_.begin(), submissions_.end(),
        [](const TreeSubmission& a, const TreeSubmission& b) {
            if (a.isLeaf != b.isLeaf) return a.isLeaf < b.isLeaf;
            if (a.modelData != b.modelData) return a.modelData < b.modelData;
            if (a.meshIndex != b.meshIndex) return a.meshIndex < b.meshIndex;

            if (a.treeMaterial.leafMaterialBuffer.Get() != b.treeMaterial.leafMaterialBuffer.Get())
            {
                return a.treeMaterial.leafMaterialBuffer.Get() < b.treeMaterial.leafMaterialBuffer.Get();
            }

            return a.treeMaterial.trunkMaterialBuffer.Get() < b.treeMaterial.trunkMaterialBuffer.Get();
        });

    uint32_t instanceCount = 0;
    currentInstanceLocation_ = 0;
    auto& frameResource = frameResources_[currentFrameIndex_];

    // 並べた順に見て、メッシュかマテリアルが変わったらバッチを区切る
    for (size_t i = 0; i < submissions_.size(); ++i)
    {
        const auto& submission = submissions_[i];

        if (currentInstanceLocation_ + instanceCount >= kMaxInstances) break;

        auto& instanceGPU = frameResource.mappedInputInstanceData[currentInstanceLocation_ + instanceCount];
        instanceGPU.worldMatrix = submission.worldMatrix;
        instanceGPU.lodFade = 1.0f; // カリングのCSが距離から上書きする

        instanceCount++;

        bool isLast = (i == submissions_.size() - 1);
        bool shouldFlush = isLast;

        if (!isLast)
        {
            const auto& nextSubmission = submissions_[i + 1];
            shouldFlush = (
                submission.isLeaf != nextSubmission.isLeaf ||
                submission.modelData != nextSubmission.modelData ||
                submission.meshIndex != nextSubmission.meshIndex ||
                submission.treeMaterial.leafMaterialBuffer.Get() != nextSubmission.treeMaterial.leafMaterialBuffer.Get() ||
                submission.treeMaterial.trunkMaterialBuffer.Get() != nextSubmission.treeMaterial.trunkMaterialBuffer.Get()
                );
        }

        if (shouldFlush)
        {
            TreeBatch batch{};
            batch.modelData = submission.modelData;
            batch.meshIndex = submission.meshIndex;
            batch.treeMaterial = submission.treeMaterial;
            batch.isLeaf = submission.isLeaf;
            batch.instanceCount = instanceCount;
            batch.startInstanceLocation = currentInstanceLocation_;

            batches_.push_back(batch);

            currentInstanceLocation_ += instanceCount;
            instanceCount = 0;
        }
    }
}

void TreeRenderer::Draw(const RenderEnvironment& env, ShadowMap* shadowMap, uint32_t windMapSrvIndex)
{
    if (batches_.empty()) return;

    auto* commandList = env.commandManager->GetCommandList();

    PIXScopedEvent(commandList, FS::PIXColors::Geometry, "Tree Main Pass");

    auto& frameResource = frameResources_[currentFrameIndex_];

    // カメラと影のカスケードで同じバッファを使うので、パスごとに場所を分ける
    uint32_t passIndex = currentPassIndex_++;
    uint32_t instanceOffset = passIndex * kMaxInstances;
    uint32_t batchOffset = passIndex * kMaxBatches;

    Frustum cameraFrustum;
    cameraFrustum.ExtractFromMatrix(viewProjectionMatrix_);

    uint32_t alignedSize = (sizeof(TreeCullingData) + 255) & ~255;
    uint8_t* cullingDataAddress = reinterpret_cast<uint8_t*>(frameResource.mappedCullingData) + (batchOffset * alignedSize);
    AlignedDrawIndexedArguments* mappedArgs = frameResource.mappedIndirectArgs + batchOffset;

    for (size_t i = 0; i < batches_.size(); ++i)
    {
        if (i >= kMaxBatches) break;
        const auto& batch = batches_[i];
        const auto& meshes = GetOrCreateBatch(*batch.modelData);
        const Mesh* mesh = &meshes[batch.meshIndex];

        mappedArgs[i].args.IndexCountPerInstance = static_cast<uint32_t>(mesh->GetIndexCount());
        // CSがInterlockedAddで数を足していくので、描く前に必ず0にする
        mappedArgs[i].args.InstanceCount = 0;
        mappedArgs[i].args.StartIndexLocation = 0;
        mappedArgs[i].args.BaseVertexLocation = 0;
        mappedArgs[i].args.StartInstanceLocation = batch.startInstanceLocation + instanceOffset;

        TreeCullingData cullingData = {};
        cullingData.totalInstanceCount = batch.instanceCount;
        cullingData.maxDrawDistance = this->currentMaxDrawDistance_;
        cullingData.approxTreeHeight = this->currentTreeHeight_;
        cullingData.approxTreeRadius = this->currentTreeRadius_;

        for (int planeIndex = 0; planeIndex < 6; ++planeIndex)
        {
            cullingData.frustumPlanes[planeIndex] = Vector4(
                cameraFrustum.planes[planeIndex].a, cameraFrustum.planes[planeIndex].b,
                cameraFrustum.planes[planeIndex].c, cameraFrustum.planes[planeIndex].d
            );
        }

        *reinterpret_cast<TreeCullingData*>(cullingDataAddress + i * alignedSize) = cullingData;
    }

    D3D12_RESOURCE_BARRIER resetBarrier = CD3DX12_RESOURCE_BARRIER::Transition(
        frameResource.indirectArgsBuffer.Get(),
        D3D12_RESOURCE_STATE_INDIRECT_ARGUMENT,
        D3D12_RESOURCE_STATE_COPY_DEST);
    commandList->ResourceBarrier(1, &resetBarrier);

    commandList->CopyBufferRegion(
        frameResource.indirectArgsBuffer.Get(), batchOffset * sizeof(AlignedDrawIndexedArguments),
        frameResource.indirectArgsUploadBuffer.Get(), batchOffset * sizeof(AlignedDrawIndexedArguments),
        sizeof(AlignedDrawIndexedArguments) * batches_.size());

    D3D12_RESOURCE_BARRIER csBarriers[2] = {
        CD3DX12_RESOURCE_BARRIER::Transition(frameResource.indirectArgsBuffer.Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_UNORDERED_ACCESS),
        CD3DX12_RESOURCE_BARRIER::Transition(frameResource.outputInstanceBuffer.Get(), D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_UNORDERED_ACCESS)
    };
    commandList->ResourceBarrier(2, csBarriers);

    {
        PIXScopedEvent(commandList, FS::PIXColors::Compute, "Tree Culling CS");

        commandList->SetComputeRootSignature(env.rootSignatureManager->GetRootSignature("TreeCullingCS"));
        commandList->SetPipelineState(env.psoManager->GetPSO("TreeCullingCS"));

        commandList->SetComputeRootConstantBufferView(0, env.frameConstants->GetResource()->GetGPUVirtualAddress());

        for (size_t i = 0; i < batches_.size(); ++i)
        {
            const auto& batch = batches_[i];

            D3D12_GPU_VIRTUAL_ADDRESS cbAddress = frameResource.cullingDataBuffer->GetGPUVirtualAddress() + ((batchOffset + i) * alignedSize);
            commandList->SetComputeRootConstantBufferView(1, cbAddress);

            D3D12_GPU_VIRTUAL_ADDRESS inputSrvAddress = frameResource.inputInstanceBuffer->GetGPUVirtualAddress()
                + (batch.startInstanceLocation * sizeof(TreeInstanceData));
            commandList->SetComputeRootShaderResourceView(2, inputSrvAddress);

            D3D12_GPU_VIRTUAL_ADDRESS outputUavAddress = frameResource.outputInstanceBuffer->GetGPUVirtualAddress()
                + ((batch.startInstanceLocation + instanceOffset) * sizeof(TreeInstanceData));
            commandList->SetComputeRootUnorderedAccessView(3, outputUavAddress);

            D3D12_GPU_VIRTUAL_ADDRESS indirectUavAddress = frameResource.indirectArgsBuffer->GetGPUVirtualAddress()
                + ((batchOffset + i) * sizeof(AlignedDrawIndexedArguments));
            commandList->SetComputeRootUnorderedAccessView(4, indirectUavAddress);

            uint32_t groupX = (batch.instanceCount + 63) / 64;
            commandList->Dispatch(groupX, 1, 1);
        }
    }

    D3D12_RESOURCE_BARRIER drawBarriers[2] = {
        CD3DX12_RESOURCE_BARRIER::Transition(frameResource.outputInstanceBuffer.Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE),
        CD3DX12_RESOURCE_BARRIER::Transition(frameResource.indirectArgsBuffer.Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_INDIRECT_ARGUMENT)
    };
    commandList->ResourceBarrier(2, drawBarriers);

    {
        PIXScopedEvent(commandList, FS::PIXColors::Geometry, "Tree Indirect Draw");

        ID3D12DescriptorHeap* heaps[] = { env.shaderDescriptorHeap->GetHeap() };
        commandList->SetDescriptorHeaps(1, heaps);
        commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

        for (size_t i = 0; i < batches_.size(); ++i)
        {
            const auto& batch = batches_[i];
            const auto& meshes = GetOrCreateBatch(*batch.modelData);
            const Mesh* mesh = &meshes[batch.meshIndex];

            TreeInstanceOffset offsetData{};
            offsetData.baseInstanceIndex = batch.startInstanceLocation + instanceOffset;
            offsetData.isLeaf = batch.isLeaf ? 1u : 0u;

            if (batch.isLeaf)
            {
                commandList->SetPipelineState(env.psoManager->GetPSO("TreeFoliage"));
                commandList->SetGraphicsRootSignature(env.rootSignatureManager->GetRootSignature("TreeFoliage"));

                commandList->SetGraphicsRootConstantBufferView(0, env.frameConstants->GetResource()->GetGPUVirtualAddress());
                commandList->SetGraphicsRootConstantBufferView(1, env.lightManager->GetDirectionalLightResource()->GetGPUVirtualAddress());
                commandList->SetGraphicsRootConstantBufferView(2, EnvironmentManager::GetInstance().GetGlobalEnvironmentResource()->GetGPUVirtualAddress());
                commandList->SetGraphicsRootConstantBufferView(3, batch.treeMaterial.leafMaterialBuffer->GetGPUVirtualAddress());
                commandList->SetGraphicsRootConstantBufferView(4, env.lightManager->GetShadowDataResource()->GetGPUVirtualAddress());

                commandList->SetGraphicsRoot32BitConstants(5, 2, &offsetData, 0);

                commandList->SetGraphicsRootDescriptorTable(6, shadowMap->GetSRVHandle());
                commandList->SetGraphicsRootDescriptorTable(7, env.shaderDescriptorHeap->GetGPUHandle(frameResource.outputSrvIndex));
                commandList->SetGraphicsRootDescriptorTable(8, env.shaderDescriptorHeap->GetGPUHandle(windMapSrvIndex));
                commandList->SetGraphicsRootDescriptorTable(9, env.shaderDescriptorHeap->GetGPUHandle(batch.treeMaterial.leafTextureHandle));
            }
            else
            {
                commandList->SetPipelineState(env.psoManager->GetPSO("TreeTrunk"));
                commandList->SetGraphicsRootSignature(env.rootSignatureManager->GetRootSignature("TreeTrunk"));

                commandList->SetGraphicsRootConstantBufferView(0, env.frameConstants->GetResource()->GetGPUVirtualAddress());
                commandList->SetGraphicsRootConstantBufferView(1, env.lightManager->GetDirectionalLightResource()->GetGPUVirtualAddress());
                commandList->SetGraphicsRootConstantBufferView(2, env.lightManager->GetPointLightResource()->GetGPUVirtualAddress());
                commandList->SetGraphicsRootConstantBufferView(3, env.lightManager->GetSpotLightResource()->GetGPUVirtualAddress());
                commandList->SetGraphicsRootConstantBufferView(4, EnvironmentManager::GetInstance().GetGlobalEnvironmentResource()->GetGPUVirtualAddress());
                commandList->SetGraphicsRootConstantBufferView(5, batch.treeMaterial.leafMaterialBuffer->GetGPUVirtualAddress());
                commandList->SetGraphicsRootConstantBufferView(6, batch.treeMaterial.trunkMaterialBuffer->GetGPUVirtualAddress());
                commandList->SetGraphicsRootConstantBufferView(7, env.lightManager->GetShadowDataResource()->GetGPUVirtualAddress());

                commandList->SetGraphicsRoot32BitConstants(8, 2, &offsetData, 0);

                commandList->SetGraphicsRootDescriptorTable(9, env.shaderDescriptorHeap->GetGPUHandle(batch.treeMaterial.trunkTextureHandle));
                commandList->SetGraphicsRootDescriptorTable(10, shadowMap->GetSRVHandle());
                commandList->SetGraphicsRootDescriptorTable(11, env.shaderDescriptorHeap->GetGPUHandle(batch.treeMaterial.trunkNormalMapHandle));
                commandList->SetGraphicsRootDescriptorTable(12, env.shaderDescriptorHeap->GetGPUHandle(frameResource.outputSrvIndex));
                commandList->SetGraphicsRootDescriptorTable(13, env.shaderDescriptorHeap->GetGPUHandle(windMapSrvIndex));
            }

            commandList->IASetVertexBuffers(0, 1, &mesh->GetVertexBufferView());
            commandList->IASetIndexBuffer(&mesh->GetIndexBufferView());

            uint32_t argsOffset = static_cast<uint32_t>((batchOffset + i) * sizeof(AlignedDrawIndexedArguments));
            commandList->ExecuteIndirect(commandSignature_.Get(), 1, frameResource.indirectArgsBuffer.Get(), argsOffset, nullptr, 0);
        }
    }

    // バッチは幹と葉のメッシュごとなので、数もメッシュ単位
    if (env.statistics)
    {
        const uint32_t batchCount = static_cast<uint32_t>((std::min)(batches_.size(), static_cast<size_t>(kMaxBatches)));
        uint64_t candidateCount = 0;
        for (uint32_t batchIndex = 0; batchIndex < batchCount; ++batchIndex)
        {
            candidateCount += batches_[batchIndex].instanceCount;
        }
        env.statistics->AddCpuCount(RenderStatistics::Category::Tree, RenderStatistics::CountKind::Candidate, candidateCount);
        env.statistics->CopyGpuCount(commandList, RenderStatistics::Category::Tree, RenderStatistics::CountKind::Drawn,
            frameResource.indirectArgsBuffer.Get(), static_cast<uint64_t>(batchOffset) * sizeof(AlignedDrawIndexedArguments), batchCount,
            sizeof(AlignedDrawIndexedArguments), offsetof(D3D12_DRAW_INDEXED_ARGUMENTS, InstanceCount), D3D12_RESOURCE_STATE_INDIRECT_ARGUMENT);
    }
}

void TreeRenderer::DrawShadow(const RenderEnvironment& env, uint32_t cascadeIndex, uint32_t windMapSrvIndex)
{
    if (batches_.empty() || currentPassIndex_ >= kMaxPasses) return;

    auto* commandList = env.commandManager->GetCommandList();

    PIXScopedEvent(commandList, FS::PIXColors::Shadow, "Tree Shadow Pass (Cascade %u)", cascadeIndex);

    auto& frameResource = frameResources_[currentFrameIndex_];

    uint32_t passIndex = currentPassIndex_++;
    uint32_t instanceOffset = passIndex * kMaxInstances;
    uint32_t batchOffset = passIndex * kMaxBatches;

    // そのカスケードのライトの視錐台で、影に映らない木を省く
    const ShadowData* shadowData = env.lightManager->GetShadowData();
    Frustum lightFrustum;
    lightFrustum.ExtractFromMatrix(shadowData->cascadeLightViewProj[cascadeIndex]);

    uint32_t alignedSize = (sizeof(TreeCullingData) + 255) & ~255;
    uint8_t* cullingDataBytes = reinterpret_cast<uint8_t*>(frameResource.mappedCullingData) + (batchOffset * alignedSize);
    AlignedDrawIndexedArguments* mappedArgs = frameResource.mappedIndirectArgs + batchOffset;

    for (size_t i = 0; i < batches_.size(); ++i)
    {
        if (i >= kMaxBatches) break;
        const auto& batch = batches_[i];
        const auto& meshes = GetOrCreateBatch(*batch.modelData);
        const Mesh* mesh = &meshes[batch.meshIndex];

        mappedArgs[i].args.IndexCountPerInstance = static_cast<uint32_t>(mesh->GetIndexCount());
        mappedArgs[i].args.InstanceCount = 0;
        mappedArgs[i].args.StartIndexLocation = 0;
        mappedArgs[i].args.BaseVertexLocation = 0;
        mappedArgs[i].args.StartInstanceLocation = batch.startInstanceLocation + instanceOffset;

        TreeCullingData cullingData = {};
        cullingData.totalInstanceCount = batch.instanceCount;
        cullingData.maxDrawDistance = this->currentMaxDrawDistance_;
        cullingData.approxTreeHeight = this->currentTreeHeight_;
        cullingData.approxTreeRadius = this->currentTreeRadius_;

        for (int planeIndex = 0; planeIndex < 6; ++planeIndex)
        {
            cullingData.frustumPlanes[planeIndex] = Vector4(
                lightFrustum.planes[planeIndex].a, lightFrustum.planes[planeIndex].b,
                lightFrustum.planes[planeIndex].c, lightFrustum.planes[planeIndex].d
            );
        }
        *reinterpret_cast<TreeCullingData*>(cullingDataBytes + i * alignedSize) = cullingData;
    }

    D3D12_RESOURCE_BARRIER resetBarrier = CD3DX12_RESOURCE_BARRIER::Transition(
        frameResource.indirectArgsBuffer.Get(), D3D12_RESOURCE_STATE_INDIRECT_ARGUMENT, D3D12_RESOURCE_STATE_COPY_DEST);
    commandList->ResourceBarrier(1, &resetBarrier);

    commandList->CopyBufferRegion(
        frameResource.indirectArgsBuffer.Get(), batchOffset * sizeof(AlignedDrawIndexedArguments),
        frameResource.indirectArgsUploadBuffer.Get(), batchOffset * sizeof(AlignedDrawIndexedArguments),
        sizeof(AlignedDrawIndexedArguments) * batches_.size());

    D3D12_RESOURCE_BARRIER csBarriers[2] = {
        CD3DX12_RESOURCE_BARRIER::Transition(frameResource.indirectArgsBuffer.Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_UNORDERED_ACCESS),
        CD3DX12_RESOURCE_BARRIER::Transition(frameResource.outputInstanceBuffer.Get(), D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_UNORDERED_ACCESS)
    };
    commandList->ResourceBarrier(2, csBarriers);

    {
        PIXScopedEvent(commandList, FS::PIXColors::Compute, "Tree Shadow Culling CS");

        commandList->SetComputeRootSignature(env.rootSignatureManager->GetRootSignature("TreeCullingCS"));
        commandList->SetPipelineState(env.psoManager->GetPSO("TreeCullingCS"));

        commandList->SetComputeRootConstantBufferView(0, env.frameConstants->GetResource()->GetGPUVirtualAddress());

        for (size_t i = 0; i < batches_.size(); ++i)
        {
            const auto& batch = batches_[i];

            D3D12_GPU_VIRTUAL_ADDRESS cbAddress = frameResource.cullingDataBuffer->GetGPUVirtualAddress() + ((batchOffset + i) * alignedSize);
            commandList->SetComputeRootConstantBufferView(1, cbAddress);

            D3D12_GPU_VIRTUAL_ADDRESS inputSrvAddress = frameResource.inputInstanceBuffer->GetGPUVirtualAddress()
                + (batch.startInstanceLocation * sizeof(TreeInstanceData));
            commandList->SetComputeRootShaderResourceView(2, inputSrvAddress);

            D3D12_GPU_VIRTUAL_ADDRESS outputUavAddress = frameResource.outputInstanceBuffer->GetGPUVirtualAddress()
                + ((batch.startInstanceLocation + instanceOffset) * sizeof(TreeInstanceData));
            commandList->SetComputeRootUnorderedAccessView(3, outputUavAddress);

            D3D12_GPU_VIRTUAL_ADDRESS indirectUavAddress = frameResource.indirectArgsBuffer->GetGPUVirtualAddress()
                + ((batchOffset + i) * sizeof(AlignedDrawIndexedArguments));
            commandList->SetComputeRootUnorderedAccessView(4, indirectUavAddress);

            uint32_t groupX = (batch.instanceCount + 63) / 64;
            commandList->Dispatch(groupX, 1, 1);
        }
    }

    D3D12_RESOURCE_BARRIER drawBarriers[2] = {
        CD3DX12_RESOURCE_BARRIER::Transition(frameResource.outputInstanceBuffer.Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE),
        CD3DX12_RESOURCE_BARRIER::Transition(frameResource.indirectArgsBuffer.Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_INDIRECT_ARGUMENT)
    };
    commandList->ResourceBarrier(2, drawBarriers);

    {
        PIXScopedEvent(commandList, FS::PIXColors::Shadow, "Tree Shadow Indirect Draw");

        ID3D12DescriptorHeap* heaps[] = { env.shaderDescriptorHeap->GetHeap() };
        commandList->SetDescriptorHeaps(1, heaps);
        commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

        for (size_t i = 0; i < batches_.size(); ++i)
        {
            const auto& batch = batches_[i];
            const auto& meshes = GetOrCreateBatch(*batch.modelData);
            const Mesh* mesh = &meshes[batch.meshIndex];

            TreeInstanceOffset offsetData{};
            offsetData.baseInstanceIndex = batch.startInstanceLocation + instanceOffset;
            offsetData.isLeaf = batch.isLeaf ? 1u : 0u;

            if (batch.isLeaf)
            {
                commandList->SetPipelineState(env.psoManager->GetPSO("ShadowMapTreeFoliage"));
                commandList->SetGraphicsRootSignature(env.rootSignatureManager->GetRootSignature("ShadowMapTreeFoliage"));

                commandList->SetGraphicsRootConstantBufferView(0, env.frameConstants->GetResource()->GetGPUVirtualAddress());
                commandList->SetGraphicsRootConstantBufferView(1, batch.treeMaterial.leafMaterialBuffer->GetGPUVirtualAddress());
                commandList->SetGraphicsRoot32BitConstants(2, 2, &offsetData, 0);
                commandList->SetGraphicsRootConstantBufferView(3, env.lightManager->GetShadowDataResource()->GetGPUVirtualAddress());
                commandList->SetGraphicsRoot32BitConstant(4, cascadeIndex, 0);
                commandList->SetGraphicsRootConstantBufferView(5, EnvironmentManager::GetInstance().GetGlobalEnvironmentResource()->GetGPUVirtualAddress());

                commandList->SetGraphicsRootDescriptorTable(6, env.shaderDescriptorHeap->GetGPUHandle(frameResource.outputSrvIndex));
                commandList->SetGraphicsRootDescriptorTable(7, env.shaderDescriptorHeap->GetGPUHandle(windMapSrvIndex));
                commandList->SetGraphicsRootDescriptorTable(8, env.shaderDescriptorHeap->GetGPUHandle(batch.treeMaterial.leafTextureHandle));
            }
            else
            {
                commandList->SetPipelineState(env.psoManager->GetPSO("ShadowMapTreeTrunk"));
                commandList->SetGraphicsRootSignature(env.rootSignatureManager->GetRootSignature("ShadowMapTreeTrunk"));

                commandList->SetGraphicsRootConstantBufferView(0, env.frameConstants->GetResource()->GetGPUVirtualAddress());
                commandList->SetGraphicsRootConstantBufferView(1, batch.treeMaterial.trunkMaterialBuffer->GetGPUVirtualAddress());
                commandList->SetGraphicsRoot32BitConstants(2, 2, &offsetData, 0);
                commandList->SetGraphicsRootConstantBufferView(3, env.lightManager->GetShadowDataResource()->GetGPUVirtualAddress());
                commandList->SetGraphicsRoot32BitConstant(4, cascadeIndex, 0);
                commandList->SetGraphicsRootConstantBufferView(5, EnvironmentManager::GetInstance().GetGlobalEnvironmentResource()->GetGPUVirtualAddress());

                commandList->SetGraphicsRootDescriptorTable(6, env.shaderDescriptorHeap->GetGPUHandle(frameResource.outputSrvIndex));
                commandList->SetGraphicsRootDescriptorTable(7, env.shaderDescriptorHeap->GetGPUHandle(windMapSrvIndex));
            }

            commandList->IASetVertexBuffers(0, 1, &mesh->GetVertexBufferView());
            commandList->IASetIndexBuffer(&mesh->GetIndexBufferView());

            uint32_t argsOffset = static_cast<uint32_t>((batchOffset + i) * sizeof(AlignedDrawIndexedArguments));
            commandList->ExecuteIndirect(commandSignature_.Get(), 1, frameResource.indirectArgsBuffer.Get(), argsOffset, nullptr, 0);
        }
    }
}

void TreeRenderer::SetCullingParameters(float maxDrawDistance, float treeHeight, float treeRadius)
{
    currentMaxDrawDistance_ = maxDrawDistance;
    currentTreeHeight_ = treeHeight;
    currentTreeRadius_ = treeRadius;
}

}
