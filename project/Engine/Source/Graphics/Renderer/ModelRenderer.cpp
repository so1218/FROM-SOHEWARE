#include "pch.h"
#include "ModelRenderer.h"
#include "GraphicsDevice.h"
#include "CommandManager.h"
#include "PSOManager.h"
#include "RootSignatureManager.h"
#include "LightManager.h"
#include "ShaderDescriptorHeap.h"
#include "FrameConstants.h"
#include "GpuBufferFactory.h"
#include "PostEffectManager.h"
#include "PIXColors.h"
#include "EnvironmentManager.h"

namespace FS
{

void ModelRenderer::Initialize(const RenderEnvironment& env)
{
    device_ = env.device;

    const size_t totalPerObjectSize = static_cast<size_t>(kAlignedPerObjectSize) * kMaxCount;
    perObjectBatchResource_ = GpuBufferFactory::CreateMappedBuffer(
        device_->GetDevice(),
        totalPerObjectSize,
        &perObjectMappedData_
    );

    instanceBuffer_.resource = GpuBufferFactory::CreateMappedBuffer(
        device_->GetDevice(),
        kMaxInstances, 
        &instanceBuffer_.mapped 
    );

    instanceBuffer_.srvIndex = env.shaderDescriptorHeap->CreateStructuredBufferSRV(
        instanceBuffer_.resource.Get(),
        kMaxInstances,
        sizeof(Object3DInstanceData)
    );
}

void ModelRenderer::Finalize()
{
    meshCache_.clear();
}

void ModelRenderer::BeginFrame()
{
    lastFrameCount_ = submittedCount_;
    submittedCount_ = 0;
    cameraCandidateCount_ = 0;
    cameraVisibleCount_ = 0;
    modelSubmissions_.clear();
    currentInstanceLocation_ = 0;
    batches_.clear();
}

void ModelRenderer::SetCameraState(const Matrix4x4& view, const Matrix4x4& viewProjection)
{
    viewMatrix_ = view;
    viewProjectionMatrix_ = viewProjection;
}

const std::vector<Mesh>& ModelRenderer::GetOrCreateBatch(const ModelData& modelData)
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

void ModelRenderer::Submit(const WorldTransform& worldTransform, const ModelData& modelData,
    const std::vector<MaterialInstance>& materials, BlendMode blendMode, CullMode cullMode,
    DepthMode depthMode, RenderGroup group, const Vector4& instanceColor,
    const Frustum& cameraFrustum, const std::vector<Frustum>& shadowFrustums)
{
    const auto& meshes = GetOrCreateBatch(modelData);

    std::function<void(const Node&, const Matrix4x4&, const Matrix4x4&)> Traverse =
        [&](const Node& node, const Matrix4x4& parentMatrix, const Matrix4x4& parentPreviousMatrix)
        {
            Matrix4x4 currentWorldMatrix = node.localMatrix * parentMatrix;
            Matrix4x4 currentPreviousWorldMatrix = node.localMatrix * parentPreviousMatrix;

            for (unsigned int meshIndex : node.meshIndices)
            {
                if (submittedCount_ >= kMaxCount) return; // 上限を超えた分は描かない

                const auto& meshPart = modelData.meshes[meshIndex];

                Vector3 localCenter = {
                    (meshPart.localAABB.min.x + meshPart.localAABB.max.x) * 0.5f,
                    (meshPart.localAABB.min.y + meshPart.localAABB.max.y) * 0.5f,
                    (meshPart.localAABB.min.z + meshPart.localAABB.max.z) * 0.5f
                };
                Vector3 localExtents = {
                    (meshPart.localAABB.max.x - meshPart.localAABB.min.x) * 0.5f,
                    (meshPart.localAABB.max.y - meshPart.localAABB.min.y) * 0.5f,
                    (meshPart.localAABB.max.z - meshPart.localAABB.min.z) * 0.5f
                };

                Vector3 worldCenter = currentWorldMatrix.TransformPoint(localCenter);

                // 回したAABBを囲む箱の、半分の大きさ
                Vector3 worldExtents;
                worldExtents.x = std::abs(currentWorldMatrix.m[0][0]) * localExtents.x + std::abs(currentWorldMatrix.m[1][0]) * localExtents.y + std::abs(currentWorldMatrix.m[2][0]) * localExtents.z;
                worldExtents.y = std::abs(currentWorldMatrix.m[0][1]) * localExtents.x + std::abs(currentWorldMatrix.m[1][1]) * localExtents.y + std::abs(currentWorldMatrix.m[2][1]) * localExtents.z;
                worldExtents.z = std::abs(currentWorldMatrix.m[0][2]) * localExtents.x + std::abs(currentWorldMatrix.m[1][2]) * localExtents.y + std::abs(currentWorldMatrix.m[2][2]) * localExtents.z;

                Vector3 worldMin = { worldCenter.x - worldExtents.x, worldCenter.y - worldExtents.y, worldCenter.z - worldExtents.z };
                Vector3 worldMax = { worldCenter.x + worldExtents.x, worldCenter.y + worldExtents.y, worldCenter.z + worldExtents.z };

                uint8_t viewMask = 0;

                ++cameraCandidateCount_;
                if (cameraFrustum.IntersectsAABB(worldMin, worldMax))
                {
                    viewMask |= (1 << 0);
                    ++cameraVisibleCount_;
                }

                for (uint32_t i = 0; i < shadowFrustums.size(); ++i)
                {
                    if (shadowFrustums[i].IntersectsAABB(worldMin, worldMax))
                    {
                        viewMask |= (1 << (i + 1));
                    }
                }

                if (viewMask == 0)
                {
                    continue;
                }

                MaterialInstance actualMaterial;
                if (meshIndex < materials.size())
                {
                    actualMaterial = materials[meshIndex];
                }
                else
                {
                    actualMaterial = materials.empty() ? meshPart.material : materials[0];
                }

                uint32_t actualTextureHandle = actualMaterial.textureHandle;
                if (actualTextureHandle == 0)
                {
                    actualTextureHandle = meshPart.textureData.textureHandle;
                }

                TransformationMatrix* wvpMapped = GetPerObjectMappedPointer(submittedCount_);

                Matrix4x4 wvp = currentWorldMatrix * viewProjectionMatrix_;
                wvpMapped->WVP = wvp;
                wvpMapped->World = currentWorldMatrix;
                wvpMapped->WorldInverseTranspose = Matrix4x4::Inverse(currentWorldMatrix.Transpose());
                wvpMapped->WorldColor = instanceColor;
                wvpMapped->PrevWorld = currentPreviousWorldMatrix;

                ModelSubmission submission{};
                submission.type = RenderType::Model;
                submission.group = group;
                submission.modelData = &modelData;
                submission.meshIndex = meshIndex;
                submission.material = actualMaterial;
                submission.textureHandle = actualTextureHandle;
                submission.envMapSrvHandle = actualMaterial.envMapHandle;
                submission.toonRampHandle = actualMaterial.toonRampHandle;
                submission.dissolveTextureHandle = actualMaterial.dissolveMapHandle;
                submission.normalMapHandle = actualMaterial.normalMapHandle;
                submission.worldMatrix = currentWorldMatrix;
                submission.worldInverseTranspose = Matrix4x4::Inverse(currentWorldMatrix.Transpose());
                submission.instancingColor = instanceColor;
                submission.wvpMatrix = wvp;
                submission.previousWorldMatrix = currentPreviousWorldMatrix;

                if (actualMaterial.materialData)
                {
                    submission.enableOutline = (actualMaterial.materialData->enableOutline != 0);
                }
                else
                {
                    submission.enableOutline = false;
                }

                submission.instanceIndex = submittedCount_;
                submission.blendMode = blendMode;
                submission.cullMode = cullMode;
                submission.depthMode = depthMode;
                submission.viewMask = viewMask;

                bool hasAlpha = (Math::ColorVectorToUint32(submission.material.materialData->color) & 0xFF) < 255;
                bool isBlend = submission.blendMode != BlendMode::kBlendModeNone;

                if (hasAlpha || isBlend)
                {
                    submission.group = RenderGroup::Transparent;
                    if (submission.blendMode == BlendMode::kBlendModeNone)
                    {
                        submission.blendMode = BlendMode::kBlendModeNormal;
                    }
                }
                else
                {
                    submission.group = group;
                }

                Matrix4x4 worldView = currentWorldMatrix * viewMatrix_;
                submission.depth = worldView.m[3][2];

                modelSubmissions_.push_back(submission);
                submittedCount_++;
            }

            for (const auto& child : node.children)
            {
                Traverse(child, currentWorldMatrix, currentPreviousWorldMatrix);
            }
        };

        Traverse(modelData.rootNode, worldTransform.GetWorldMatrix(), worldTransform.GetPreviousWorldMatrix());
}

void ModelRenderer::SubmitAnimation(
    const WorldTransform& worldTransform,
    const AnimatedModelData& instance,
    const SkinCluster& skinCluster,
    const std::vector<MaterialInstance>& materials,
    BlendMode blendMode,
    RenderGroup group,
    const Vector4& instanceColor,
    const Frustum& cameraFrustum,                 
    const std::vector<Frustum>& shadowFrustums)  
{
    const ModelData* modelData = instance.modelData;
    GetOrCreateBatch(*modelData);

    for (size_t i = 0; i < modelData->meshes.size(); ++i)
    {
        if (submittedCount_ >= kMaxCount) return; // 上限を超えた分は描かない

        const auto& meshPart = modelData->meshes[i];
        Matrix4x4 world = worldTransform.GetWorldMatrix();
        Matrix4x4 previousWorld = worldTransform.GetPreviousWorldMatrix();

        Vector3 localCenter = {
            (meshPart.localAABB.min.x + meshPart.localAABB.max.x) * 0.5f,
            (meshPart.localAABB.min.y + meshPart.localAABB.max.y) * 0.5f,
            (meshPart.localAABB.min.z + meshPart.localAABB.max.z) * 0.5f
        };
        Vector3 localExtents = {
            (meshPart.localAABB.max.x - meshPart.localAABB.min.x) * 0.5f,
            (meshPart.localAABB.max.y - meshPart.localAABB.min.y) * 0.5f,
            (meshPart.localAABB.max.z - meshPart.localAABB.min.z) * 0.5f
        };

        Vector3 worldCenter = world.TransformPoint(localCenter);

        Vector3 worldExtents;
        worldExtents.x = std::abs(world.m[0][0]) * localExtents.x + std::abs(world.m[1][0]) * localExtents.y + std::abs(world.m[2][0]) * localExtents.z;
        worldExtents.y = std::abs(world.m[0][1]) * localExtents.x + std::abs(world.m[1][1]) * localExtents.y + std::abs(world.m[2][1]) * localExtents.z;
        worldExtents.z = std::abs(world.m[0][2]) * localExtents.x + std::abs(world.m[1][2]) * localExtents.y + std::abs(world.m[2][2]) * localExtents.z;

        Vector3 worldMin = { worldCenter.x - worldExtents.x, worldCenter.y - worldExtents.y, worldCenter.z - worldExtents.z };
        Vector3 worldMax = { worldCenter.x + worldExtents.x, worldCenter.y + worldExtents.y, worldCenter.z + worldExtents.z };

        uint8_t viewMask = 0;

        // ビット0がカメラ、ビット1から先が影のカスケードに映っているか
        ++cameraCandidateCount_;
        if (cameraFrustum.IntersectsAABB(worldMin, worldMax))
        {
            viewMask |= (1 << 0);
            ++cameraVisibleCount_;
        }

        for (uint32_t cascadeIndex = 0; cascadeIndex < shadowFrustums.size(); ++cascadeIndex)
        {
            if (shadowFrustums[cascadeIndex].IntersectsAABB(worldMin, worldMax))
            {
                viewMask |= (1 << (cascadeIndex + 1));
            }
        }

        if (viewMask == 0)
        {
            continue;
        }

        TransformationMatrix* wvpMapped = GetPerObjectMappedPointer(submittedCount_);

        // どのメッシュもモデル全体のワールド行列を使う
        Matrix4x4 wvp = world * viewProjectionMatrix_;
        wvpMapped->WVP = wvp;
        wvpMapped->World = world;
        wvpMapped->WorldInverseTranspose = Matrix4x4::Inverse(world.Transpose());
        wvpMapped->WorldColor = instanceColor;
        wvpMapped->PrevWorld = previousWorld;

        MaterialInstance actualMaterial;
        if (i < materials.size())
        {
            actualMaterial = materials[i];
        }
        else
        {
            actualMaterial = materials.empty() ? meshPart.material : materials[0];
        }

        uint32_t actualTextureHandle = actualMaterial.textureHandle;
        if (actualTextureHandle == 0)
        {
            actualTextureHandle = meshPart.textureData.textureHandle;
        }

        ModelSubmission submission{};
        submission.type = RenderType::Skinning;
        submission.group = group;
        submission.modelData = modelData;
        submission.meshIndex = static_cast<uint32_t>(i);
        submission.material = actualMaterial;
        submission.textureHandle = actualTextureHandle;
        submission.envMapSrvHandle = actualMaterial.envMapHandle;
        submission.toonRampHandle = actualMaterial.toonRampHandle;
        submission.dissolveTextureHandle = actualMaterial.dissolveMapHandle;
        submission.normalMapHandle = actualMaterial.normalMapHandle;
        submission.worldMatrix = world;
        submission.wvpMatrix = wvp;
        submission.worldInverseTranspose = Matrix4x4::Inverse(world.Transpose());
        submission.instancingColor = instanceColor;
        submission.previousWorldMatrix = previousWorld;

        if (actualMaterial.materialData)
        {
            submission.enableOutline = (actualMaterial.materialData->enableOutline != 0);
        }
        else
        {
            submission.enableOutline = false;
        }
        submission.instanceIndex = submittedCount_;
        submission.skinCluster = &skinCluster;
        submission.blendMode = blendMode;
        submission.viewMask = viewMask; 

        bool hasAlpha = (Math::ColorVectorToUint32(submission.material.materialData->color) & 0xFF) < 255;
        bool isBlend = submission.blendMode != BlendMode::kBlendModeNone;

        if (hasAlpha || isBlend)
        {
            submission.group = RenderGroup::Transparent;
            if (submission.blendMode == BlendMode::kBlendModeNone)
            {
                submission.blendMode = BlendMode::kBlendModeNormal;
            }
        }
        else
        {
            submission.group = group;
        }

        Matrix4x4 worldView = world * viewMatrix_;
        submission.depth = worldView.m[3][2];

        modelSubmissions_.push_back(submission);
        submittedCount_++;
    }
}

void ModelRenderer::Draw(const RenderEnvironment& env, RenderGroup targetGroup, ShadowMap* shadowMap)
{
    if (batches_.empty()) return;

    auto* commandList = env.commandManager->GetCommandList();
    ID3D12DescriptorHeap* heaps[] = { env.shaderDescriptorHeap->GetHeap() };
    commandList->SetDescriptorHeaps(_countof(heaps), heaps);
    commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

    for (const auto& batch : batches_)
    {
        const auto& submission = *batch.baseSubmission;

        // カメラに映っていないバッチは描かない
        if ((submission.viewMask & (1 << 0)) == 0) continue;

        if (submission.group != targetGroup) continue;

        DrawCore(env, submission, shadowMap, batch.instanceCount, batch.startInstanceLocation);
    }
}

void ModelRenderer::DrawCore(const RenderEnvironment& env, const ModelSubmission& submission, ShadowMap* shadowMap,
    uint32_t instanceCount, uint32_t startInstanceLocation)
{
    const std::vector<Mesh>& meshes = GetOrCreateBatch(*submission.modelData);
    assert(submission.meshIndex < meshes.size());
    const Mesh* mesh = &meshes[submission.meshIndex];

    auto* commandList = env.commandManager->GetCommandList();
    uint32_t indexCount = static_cast<uint32_t>(mesh->GetIndexCount());

    bool isSkinning = (submission.skinCluster != nullptr);

    PIXScopedEvent(commandList, FS::PIXColors::Geometry, "Model DrawCore [%s] (Mesh: %u, Instances: %u)",
        isSkinning ? "Skinning" : "Static", submission.meshIndex, isSkinning ? 1 : instanceCount);

    std::string psoName;
    if (isSkinning)
    {
        psoName = "Skinning";
    }
    else
    {
        switch (submission.blendMode)
        {
        case BlendMode::kBlendModeAdd:      psoName = "Object3D_Add";         break;
        case BlendMode::kBlendModeNormal:   psoName = "Object3D_Transparent"; break;
        case BlendMode::kBlendModeNone:
        default:                            psoName = "Object3D_Opaque";          break;
        }
    }

    if (submission.cullMode == CullMode::None || submission.cullMode == CullMode::Front)
    {
        psoName += "_NoCull";
    }
    if (submission.depthMode == DepthMode::ReadOnly)
    {
        psoName += "_DepthRead";
    }
    else if (submission.depthMode == DepthMode::None)
    {
        psoName += "_DepthOff";
    }

    if (submission.enableOutline)
    {
        PIXScopedEvent(commandList, FS::PIXColors::Geometry, "Outline Pass (%s)", isSkinning ? "Skinning" : "Static");

        if (isSkinning)
        {
            commandList->SetPipelineState(env.psoManager->GetPSO("OutlineSkinning"));
            commandList->SetGraphicsRootSignature(env.rootSignatureManager->GetRootSignature("OutlineSkinning"));

            commandList->SetGraphicsRootConstantBufferView(0, env.frameConstants->GetResource()->GetGPUVirtualAddress());
            commandList->SetGraphicsRootDescriptorTable(1, env.shaderDescriptorHeap->GetGPUHandle(submission.skinCluster->paletteSrvIndex));
            commandList->SetGraphicsRootConstantBufferView(2, submission.material.resource->GetGPUVirtualAddress());
            commandList->SetGraphicsRootConstantBufferView(3, GetPerObjectGPUAddress(submission.instanceIndex));

            const auto& influence = submission.skinCluster->meshInfluences[submission.meshIndex];
            D3D12_VERTEX_BUFFER_VIEW vbvs[2] = { mesh->GetVertexBufferView(), influence.influenceBufferView };
            commandList->IASetVertexBuffers(0, 2, vbvs);

            commandList->IASetIndexBuffer(&mesh->GetIndexBufferView());
            commandList->DrawIndexedInstanced(indexCount, 1, 0, 0, 0);
        }
        else
        {
            commandList->SetPipelineState(env.psoManager->GetPSO("OutlineInstanced"));
            commandList->SetGraphicsRootSignature(env.rootSignatureManager->GetRootSignature("Instancing3D"));

            commandList->IASetVertexBuffers(0, 1, &mesh->GetVertexBufferView());
            commandList->IASetIndexBuffer(&mesh->GetIndexBufferView());

            commandList->SetGraphicsRootConstantBufferView(0, env.frameConstants->GetResource()->GetGPUVirtualAddress()); 
            commandList->SetGraphicsRootConstantBufferView(4, submission.material.resource->GetGPUVirtualAddress());
            commandList->SetGraphicsRoot32BitConstant(5, startInstanceLocation, 0);
            commandList->SetGraphicsRootDescriptorTable(13, env.shaderDescriptorHeap->GetGPUHandle(instanceBuffer_.srvIndex));

            commandList->DrawIndexedInstanced(indexCount, instanceCount, 0, 0, startInstanceLocation);
        }
    }

    if (isSkinning)
    {
        ID3D12PipelineState* pso = env.psoManager->GetPSO(psoName);
        if (!pso) { pso = env.psoManager->GetPSO("Skinning"); }
        commandList->SetPipelineState(pso);
        commandList->SetGraphicsRootSignature(env.rootSignatureManager->GetRootSignature("Skinning"));

        const auto& influence = submission.skinCluster->meshInfluences[submission.meshIndex];
        D3D12_VERTEX_BUFFER_VIEW vbvs[2] = { mesh->GetVertexBufferView(), influence.influenceBufferView };
        commandList->IASetVertexBuffers(0, 2, vbvs);
    }
    else
    {
        ID3D12PipelineState* pso = env.psoManager->GetPSO(psoName);
        if (!pso) { pso = env.psoManager->GetPSO("Object3D_Opaque"); } 
        commandList->SetPipelineState(pso);
        commandList->SetGraphicsRootSignature(env.rootSignatureManager->GetRootSignature("Instancing3D"));

        commandList->IASetVertexBuffers(0, 1, &mesh->GetVertexBufferView());
    }

    commandList->IASetIndexBuffer(&mesh->GetIndexBufferView());

    commandList->SetGraphicsRootConstantBufferView(0, env.frameConstants->GetResource()->GetGPUVirtualAddress());
    commandList->SetGraphicsRootConstantBufferView(1, env.lightManager->GetDirectionalLightResource()->GetGPUVirtualAddress());
    commandList->SetGraphicsRootConstantBufferView(2, env.lightManager->GetPointLightResource()->GetGPUVirtualAddress());
    commandList->SetGraphicsRootConstantBufferView(3, env.lightManager->GetSpotLightResource()->GetGPUVirtualAddress());
    commandList->SetGraphicsRootConstantBufferView(4, submission.material.resource->GetGPUVirtualAddress());
    commandList->SetGraphicsRootConstantBufferView(6, env.lightManager->GetShadowDataResource()->GetGPUVirtualAddress());

    commandList->SetGraphicsRootDescriptorTable(7, env.shaderDescriptorHeap->GetGPUHandle(submission.textureHandle));
    commandList->SetGraphicsRootDescriptorTable(8, env.shaderDescriptorHeap->GetGPUHandle(submission.envMapSrvHandle));
    commandList->SetGraphicsRootDescriptorTable(9, shadowMap->GetSRVHandle());
    commandList->SetGraphicsRootDescriptorTable(10, env.shaderDescriptorHeap->GetGPUHandle(submission.toonRampHandle));
    commandList->SetGraphicsRootDescriptorTable(11, env.shaderDescriptorHeap->GetGPUHandle(submission.dissolveTextureHandle));
    commandList->SetGraphicsRootDescriptorTable(12, env.shaderDescriptorHeap->GetGPUHandle(submission.normalMapHandle));

    const D3D12_GPU_VIRTUAL_ADDRESS environmentAddress = EnvironmentManager::GetInstance().GetGlobalEnvironmentResource()->GetGPUVirtualAddress();

    if (isSkinning)
    {
        commandList->SetGraphicsRootConstantBufferView(5, GetPerObjectGPUAddress(submission.instanceIndex));
        commandList->SetGraphicsRootDescriptorTable(13, env.shaderDescriptorHeap->GetGPUHandle(submission.skinCluster->paletteSrvIndex));
        commandList->SetGraphicsRootDescriptorTable(14, env.shaderDescriptorHeap->GetGPUHandle(submission.skinCluster->previousPaletteSrvIndex));
        commandList->SetGraphicsRootConstantBufferView(15, environmentAddress);
        commandList->DrawIndexedInstanced(indexCount, 1, 0, 0, 0);
    }
    else
    {
        commandList->SetGraphicsRoot32BitConstant(5, startInstanceLocation, 0);
        commandList->SetGraphicsRootDescriptorTable(13, env.shaderDescriptorHeap->GetGPUHandle(instanceBuffer_.srvIndex));
        commandList->SetGraphicsRootConstantBufferView(14, environmentAddress);
        commandList->DrawIndexedInstanced(indexCount, instanceCount, 0, 0, 0);
    }
}

void ModelRenderer::DrawShadow(const RenderEnvironment& env, uint32_t cascadeIndex)
{
    auto* commandList = env.commandManager->GetCommandList();

    PIXScopedEvent(commandList, FS::PIXColors::Shadow, "Model Shadow Pass (Cascade %u)", cascadeIndex);

    commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

    for (const auto& batch : batches_)
    {
        const auto& submission = *batch.baseSubmission;

        uint8_t targetMask = (1 << (cascadeIndex + 1));
        if ((submission.viewMask & targetMask) == 0) continue;

        if (submission.type != RenderType::Model && submission.type != RenderType::Skinning) continue;
        if (submission.group == RenderGroup::Background || submission.group == RenderGroup::UI) continue;
        if (submission.material.materialData->color.w <= 0.0f) continue; // 透明度0なら影を描かない

        const std::vector<Mesh>& meshes = GetOrCreateBatch(*submission.modelData);
        assert(submission.meshIndex < meshes.size());
        const Mesh* mesh = &meshes[submission.meshIndex];

        bool isSkinning = (submission.skinCluster != nullptr);
        bool usesDissolve = (submission.material.materialData->enableDissolve != 0) ||
            (submission.material.materialData->color.w < 1.0f);

        PIXScopedEvent(commandList, FS::PIXColors::Shadow, "Shadow Batch [%s%s] (Mesh: %u, Instances: %u)",
            isSkinning ? "Skinning" : "Static", usesDissolve ? " + Dissolve" : "",
            submission.meshIndex, isSkinning ? 1 : batch.instanceCount);

        uint32_t indexCount = static_cast<uint32_t>(mesh->GetIndexCount());

        if (usesDissolve)
        {
            if (isSkinning)
            {
                commandList->SetPipelineState(env.psoManager->GetPSO("ShadowMapSkinningDissolve"));
                commandList->SetGraphicsRootSignature(env.rootSignatureManager->GetRootSignature("ShadowMapSkinningDissolve"));

                commandList->SetGraphicsRootConstantBufferView(0, env.lightManager->GetDirectionalLightResource()->GetGPUVirtualAddress());
                commandList->SetGraphicsRootConstantBufferView(1, GetPerObjectGPUAddress(submission.instanceIndex));

                commandList->SetGraphicsRootConstantBufferView(2, env.lightManager->GetShadowDataResource()->GetGPUVirtualAddress());
                commandList->SetGraphicsRoot32BitConstant(3, cascadeIndex, 0);

                commandList->SetGraphicsRootConstantBufferView(4, submission.material.resource->GetGPUVirtualAddress());
                commandList->SetGraphicsRootDescriptorTable(5, env.shaderDescriptorHeap->GetGPUHandle(submission.skinCluster->paletteSrvIndex));
                commandList->SetGraphicsRootDescriptorTable(6, env.shaderDescriptorHeap->GetGPUHandle(submission.dissolveTextureHandle));

                const auto& influence = submission.skinCluster->meshInfluences[submission.meshIndex];
                D3D12_VERTEX_BUFFER_VIEW vbvs[2] = { mesh->GetVertexBufferView(), influence.influenceBufferView };
                commandList->IASetVertexBuffers(0, 2, vbvs);
                commandList->IASetIndexBuffer(&mesh->GetIndexBufferView());
                commandList->DrawIndexedInstanced(indexCount, 1, 0, 0, 0);
            }
            else
            {
                commandList->SetPipelineState(env.psoManager->GetPSO("ShadowMapDissolveInstanced"));
                commandList->SetGraphicsRootSignature(env.rootSignatureManager->GetRootSignature("ShadowMapDissolveInstanced"));

                commandList->SetGraphicsRootConstantBufferView(0, env.frameConstants->GetResource()->GetGPUVirtualAddress()); 
                commandList->SetGraphicsRootConstantBufferView(1, env.lightManager->GetDirectionalLightResource()->GetGPUVirtualAddress()); 
                commandList->SetGraphicsRootConstantBufferView(2, submission.material.resource->GetGPUVirtualAddress()); 
                commandList->SetGraphicsRoot32BitConstant(3, batch.startInstanceLocation, 0); 
                commandList->SetGraphicsRootConstantBufferView(4, env.lightManager->GetShadowDataResource()->GetGPUVirtualAddress()); 
                commandList->SetGraphicsRoot32BitConstant(5, cascadeIndex, 0);
                commandList->SetGraphicsRootDescriptorTable(6, env.shaderDescriptorHeap->GetGPUHandle(instanceBuffer_.srvIndex)); 

                commandList->SetGraphicsRootDescriptorTable(7, env.shaderDescriptorHeap->GetGPUHandle(submission.dissolveTextureHandle)); 

                commandList->IASetVertexBuffers(0, 1, &mesh->GetVertexBufferView());
                commandList->IASetIndexBuffer(&mesh->GetIndexBufferView());
                commandList->DrawIndexedInstanced(indexCount, batch.instanceCount, 0, 0, 0);
            }
        }
        else
        {
            if (isSkinning)
            {
                commandList->SetPipelineState(env.psoManager->GetPSO("ShadowMapSkinning"));
                commandList->SetGraphicsRootSignature(env.rootSignatureManager->GetRootSignature("ShadowMapSkinning"));

                commandList->SetGraphicsRootConstantBufferView(0, env.lightManager->GetDirectionalLightResource()->GetGPUVirtualAddress());
                commandList->SetGraphicsRootConstantBufferView(1, GetPerObjectGPUAddress(submission.instanceIndex));

                commandList->SetGraphicsRootConstantBufferView(2, env.lightManager->GetShadowDataResource()->GetGPUVirtualAddress());
                commandList->SetGraphicsRoot32BitConstant(3, cascadeIndex, 0);

                commandList->SetGraphicsRootDescriptorTable(4, env.shaderDescriptorHeap->GetGPUHandle(submission.skinCluster->paletteSrvIndex));

                const auto& influence = submission.skinCluster->meshInfluences[submission.meshIndex];
                D3D12_VERTEX_BUFFER_VIEW vbvs[2] = { mesh->GetVertexBufferView(),  influence.influenceBufferView };
                commandList->IASetVertexBuffers(0, 2, vbvs);
                commandList->IASetIndexBuffer(&mesh->GetIndexBufferView());
                commandList->DrawIndexedInstanced(indexCount, 1, 0, 0, 0);
            }
            else
            {
                commandList->SetPipelineState(env.psoManager->GetPSO("ShadowMapInstanced"));
                commandList->SetGraphicsRootSignature(env.rootSignatureManager->GetRootSignature("ShadowMapInstanced"));

                commandList->SetGraphicsRootConstantBufferView(0, env.frameConstants->GetResource()->GetGPUVirtualAddress()); 
                commandList->SetGraphicsRootConstantBufferView(1, env.lightManager->GetDirectionalLightResource()->GetGPUVirtualAddress()); 
                commandList->SetGraphicsRootConstantBufferView(2, submission.material.resource->GetGPUVirtualAddress()); 
                commandList->SetGraphicsRoot32BitConstant(3, batch.startInstanceLocation, 0); 
                commandList->SetGraphicsRootConstantBufferView(4, env.lightManager->GetShadowDataResource()->GetGPUVirtualAddress()); 
                commandList->SetGraphicsRoot32BitConstant(5, cascadeIndex, 0); 
                commandList->SetGraphicsRootDescriptorTable(6, env.shaderDescriptorHeap->GetGPUHandle(instanceBuffer_.srvIndex)); 

                commandList->IASetVertexBuffers(0, 1, &mesh->GetVertexBufferView());
                commandList->IASetIndexBuffer(&mesh->GetIndexBufferView());
                commandList->DrawIndexedInstanced(indexCount, batch.instanceCount, 0, 0, 0);
            }
        }
    }
}

void ModelRenderer::PrepareBatches()
{
    batches_.clear();
    if (modelSubmissions_.empty()) return;

    std::sort(modelSubmissions_.begin(), modelSubmissions_.end(),
        [](const ModelSubmission& a, const ModelSubmission& b) {
            if (a.viewMask != b.viewMask) return a.viewMask < b.viewMask;
            if (a.group != b.group) return a.group < b.group;
            if (a.group == RenderGroup::Transparent) return a.depth > b.depth;
            if (a.type != b.type) return a.type < b.type;
            if (a.modelData != b.modelData) return a.modelData < b.modelData;
            if (a.meshIndex != b.meshIndex) return a.meshIndex < b.meshIndex;
            return a.material.materialData < b.material.materialData;
        });

    uint32_t instanceCount = 0;

    for (size_t i = 0; i < modelSubmissions_.size(); ++i)
    {
        const auto& submission = modelSubmissions_[i];

        auto& instanceData = instanceBuffer_.mapped[currentInstanceLocation_ + instanceCount];
        instanceData.World = submission.worldMatrix;
        instanceData.WorldInverseTranspose = submission.worldInverseTranspose;
        instanceData.WorldColor = submission.instancingColor;
        instanceData.PrevWorld = submission.previousWorldMatrix;

        instanceCount++;

        bool isLast = (i == modelSubmissions_.size() - 1);
        bool shouldFlush = isLast;

        if (!isLast)
        {
            const auto& nextSubmission = modelSubmissions_[i + 1];
            if (submission.viewMask != nextSubmission.viewMask ||
                submission.modelData != nextSubmission.modelData ||
                submission.meshIndex != nextSubmission.meshIndex ||
                submission.material.materialData != nextSubmission.material.materialData ||
                submission.type != nextSubmission.type ||
                submission.type == RenderType::Skinning ||
                submission.group != nextSubmission.group)
            {
                shouldFlush = true;
            }
        }

        if (shouldFlush)
        {
            RenderBatch batch;
            batch.baseSubmission = &submission;
            batch.instanceCount = instanceCount;
            batch.startInstanceLocation = currentInstanceLocation_;
            batches_.push_back(batch);

            currentInstanceLocation_ += instanceCount;
            instanceCount = 0;

            if (currentInstanceLocation_ >= kMaxInstances) break;
        }
    }
}

}