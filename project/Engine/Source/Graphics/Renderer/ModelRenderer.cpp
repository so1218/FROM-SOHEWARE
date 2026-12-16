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

namespace
{

/// 動かないモデルか、骨で動かすモデルかで変わるパイプラインの名前
struct GeometryPipelineNames
{
    const char* mainFallback; // ブレンドなどを組み合わせたPSOが無いときに使う
    const char* mainRootSignature;
    const char* outline;
    const char* outlineRootSignature;
    // 影はPSOとルートシグネチャが同じ名前
    const char* shadow;
    const char* shadowDissolve;
};

constexpr GeometryPipelineNames kStaticPipelineNames = {
    .mainFallback = "Object3D_Opaque",
    .mainRootSignature = "Instancing3D",
    .outline = "OutlineInstanced",
    .outlineRootSignature = "Instancing3D",
    .shadow = "ShadowMapInstanced",
    .shadowDissolve = "ShadowMapDissolveInstanced",
};

constexpr GeometryPipelineNames kSkinnedPipelineNames = {
    .mainFallback = "Skinning",
    .mainRootSignature = "Skinning",
    .outline = "OutlineSkinning",
    .outlineRootSignature = "OutlineSkinning",
    .shadow = "ShadowMapSkinning",
    .shadowDissolve = "ShadowMapSkinningDissolve",
};

bool IsSkinned(const ModelSubmission& submission)
{
    return submission.skinCluster != nullptr;
}

const GeometryPipelineNames& GetPipelineNames(const ModelSubmission& submission)
{
    return IsSkinned(submission) ? kSkinnedPipelineNames : kStaticPipelineNames;
}

/// 骨で動かすモデルはインスタンス描画せず、1体ずつ描く
uint32_t GetDrawInstanceCount(const ModelSubmission& submission, uint32_t batchInstanceCount)
{
    return IsSkinned(submission) ? 1 : batchInstanceCount;
}

/// メインのパスで使うPSOの名前を、ブレンドと裏面と深度の設定から作る
std::string GetMainPipelineName(const ModelSubmission& submission)
{
    std::string psoName;
    if (IsSkinned(submission))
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
        default:                            psoName = "Object3D_Opaque";      break;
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
    return psoName;
}

/// 骨で動かすモデルは、骨と重みの頂点バッファも2本目に渡す
void BindGeometry(ID3D12GraphicsCommandList* commandList, const Mesh& mesh, const ModelSubmission& submission)
{
    if (IsSkinned(submission))
    {
        const auto& influence = submission.skinCluster->meshInfluences[submission.meshIndex];
        D3D12_VERTEX_BUFFER_VIEW vertexBufferViews[2] = { mesh.GetVertexBufferView(), influence.influenceBufferView };
        commandList->IASetVertexBuffers(0, 2, vertexBufferViews);
    }
    else
    {
        commandList->IASetVertexBuffers(0, 1, &mesh.GetVertexBufferView());
    }
    commandList->IASetIndexBuffer(&mesh.GetIndexBufferView());
}

}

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

uint8_t ModelRenderer::ComputeViewMask(const MeshData& meshPart, const Matrix4x4& worldMatrix,
    const Frustum& cameraFrustum, const std::vector<Frustum>& shadowFrustums)
{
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

    Vector3 worldCenter = worldMatrix.TransformPoint(localCenter);

    // 回したAABBを囲む箱の、半分の大きさ
    Vector3 worldExtents;
    worldExtents.x = std::abs(worldMatrix.m[0][0]) * localExtents.x + std::abs(worldMatrix.m[1][0]) * localExtents.y + std::abs(worldMatrix.m[2][0]) * localExtents.z;
    worldExtents.y = std::abs(worldMatrix.m[0][1]) * localExtents.x + std::abs(worldMatrix.m[1][1]) * localExtents.y + std::abs(worldMatrix.m[2][1]) * localExtents.z;
    worldExtents.z = std::abs(worldMatrix.m[0][2]) * localExtents.x + std::abs(worldMatrix.m[1][2]) * localExtents.y + std::abs(worldMatrix.m[2][2]) * localExtents.z;

    Vector3 worldMin = { worldCenter.x - worldExtents.x, worldCenter.y - worldExtents.y, worldCenter.z - worldExtents.z };
    Vector3 worldMax = { worldCenter.x + worldExtents.x, worldCenter.y + worldExtents.y, worldCenter.z + worldExtents.z };

    uint8_t viewMask = 0;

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
    return viewMask;
}

void ModelRenderer::PushMeshSubmission(const MeshSubmitParameters& parameters, uint8_t viewMask)
{
    const MeshData& meshPart = parameters.modelData->meshes[parameters.meshIndex];
    const std::vector<MaterialInstance>& materials = *parameters.materials;

    MaterialInstance actualMaterial;
    if (parameters.meshIndex < materials.size())
    {
        actualMaterial = materials[parameters.meshIndex];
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

    const Matrix4x4& worldMatrix = parameters.worldMatrix;
    const Matrix4x4 worldInverseTranspose = Matrix4x4::Inverse(worldMatrix.Transpose());
    const Matrix4x4 wvp = worldMatrix * viewProjectionMatrix_;

    TransformationMatrix* wvpMapped = GetPerObjectMappedPointer(submittedCount_);
    wvpMapped->WVP = wvp;
    wvpMapped->World = worldMatrix;
    wvpMapped->WorldInverseTranspose = worldInverseTranspose;
    wvpMapped->WorldColor = parameters.instanceColor;
    wvpMapped->PrevWorld = parameters.previousWorldMatrix;

    ModelSubmission submission{};
    submission.modelData = parameters.modelData;
    submission.meshIndex = parameters.meshIndex;
    submission.material = actualMaterial;
    submission.textureHandle = actualTextureHandle;
    submission.envMapSrvHandle = actualMaterial.envMapHandle;
    submission.toonRampHandle = actualMaterial.toonRampHandle;
    submission.dissolveTextureHandle = actualMaterial.dissolveMapHandle;
    submission.normalMapHandle = actualMaterial.normalMapHandle;
    submission.worldMatrix = worldMatrix;
    submission.worldInverseTranspose = worldInverseTranspose;
    submission.instancingColor = parameters.instanceColor;
    submission.wvpMatrix = wvp;
    submission.previousWorldMatrix = parameters.previousWorldMatrix;
    submission.enableOutline = actualMaterial.materialData && (actualMaterial.materialData->enableOutline != 0);
    submission.instanceIndex = submittedCount_;
    submission.skinCluster = parameters.skinCluster;
    submission.blendMode = parameters.blendMode;
    submission.cullMode = parameters.cullMode;
    submission.depthMode = parameters.depthMode;
    submission.viewMask = viewMask;

    // 色が透けているか、ブレンドを指定されていれば、半透明として奥から描く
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
        submission.group = parameters.group;
    }

    Matrix4x4 worldView = worldMatrix * viewMatrix_;
    submission.depth = worldView.m[3][2];

    modelSubmissions_.push_back(submission);
    submittedCount_++;
}

void ModelRenderer::Submit(const WorldTransform& worldTransform, const ModelData& modelData,
    const std::vector<MaterialInstance>& materials, BlendMode blendMode, CullMode cullMode,
    DepthMode depthMode, RenderGroup group, const Vector4& instanceColor,
    const Frustum& cameraFrustum, const std::vector<Frustum>& shadowFrustums)
{
    GetOrCreateBatch(modelData);

    MeshSubmitParameters parameters;
    parameters.modelData = &modelData;
    parameters.materials = &materials;
    parameters.blendMode = blendMode;
    parameters.cullMode = cullMode;
    parameters.depthMode = depthMode;
    parameters.group = group;
    parameters.instanceColor = instanceColor;

    // ノードの木をたどり、メッシュごとに親の行列を掛けて積む
    std::function<void(const Node&, const Matrix4x4&, const Matrix4x4&)> Traverse =
        [&](const Node& node, const Matrix4x4& parentMatrix, const Matrix4x4& parentPreviousMatrix)
        {
            Matrix4x4 currentWorldMatrix = node.localMatrix * parentMatrix;
            Matrix4x4 currentPreviousWorldMatrix = node.localMatrix * parentPreviousMatrix;

            for (unsigned int meshIndex : node.meshIndices)
            {
                if (submittedCount_ >= kMaxCount) return; // 上限を超えた分は描かない

                uint8_t viewMask = ComputeViewMask(modelData.meshes[meshIndex], currentWorldMatrix, cameraFrustum, shadowFrustums);
                if (viewMask == 0) continue;

                parameters.meshIndex = meshIndex;
                parameters.worldMatrix = currentWorldMatrix;
                parameters.previousWorldMatrix = currentPreviousWorldMatrix;
                PushMeshSubmission(parameters, viewMask);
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

    MeshSubmitParameters parameters;
    parameters.modelData = modelData;
    // どのメッシュもモデル全体のワールド行列を使い、形は骨で変える
    parameters.worldMatrix = worldTransform.GetWorldMatrix();
    parameters.previousWorldMatrix = worldTransform.GetPreviousWorldMatrix();
    parameters.materials = &materials;
    parameters.blendMode = blendMode;
    parameters.group = group;
    parameters.instanceColor = instanceColor;
    parameters.skinCluster = &skinCluster;

    for (uint32_t meshIndex = 0; meshIndex < modelData->meshes.size(); ++meshIndex)
    {
        if (submittedCount_ >= kMaxCount) return; // 上限を超えた分は描かない

        uint8_t viewMask = ComputeViewMask(modelData->meshes[meshIndex], parameters.worldMatrix, cameraFrustum, shadowFrustums);
        if (viewMask == 0) continue;

        parameters.meshIndex = meshIndex;
        PushMeshSubmission(parameters, viewMask);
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
    const Mesh& mesh = meshes[submission.meshIndex];

    auto* commandList = env.commandManager->GetCommandList();
    uint32_t indexCount = static_cast<uint32_t>(mesh.GetIndexCount());
    const bool isSkinned = IsSkinned(submission);
    const GeometryPipelineNames& pipelineNames = GetPipelineNames(submission);

    PIXScopedEvent(commandList, FS::PIXColors::Geometry, "Model DrawCore [%s] (Mesh: %u, Instances: %u)",
        isSkinned ? "Skinning" : "Static", submission.meshIndex, GetDrawInstanceCount(submission, instanceCount));

    if (submission.enableOutline)
    {
        DrawOutline(env, submission, mesh, instanceCount, startInstanceLocation);
    }

    ID3D12PipelineState* pso = env.psoManager->GetPSO(GetMainPipelineName(submission));
    if (!pso)
    {
        pso = env.psoManager->GetPSO(pipelineNames.mainFallback);
    }
    commandList->SetPipelineState(pso);
    commandList->SetGraphicsRootSignature(env.rootSignatureManager->GetRootSignature(pipelineNames.mainRootSignature));
    BindGeometry(commandList, mesh, submission);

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

    // 5番から先は、骨で動かすモデルは1体ぶんの行列と骨、動かないモデルはインスタンスの並びを渡す
    if (isSkinned)
    {
        commandList->SetGraphicsRootConstantBufferView(5, GetPerObjectGPUAddress(submission.instanceIndex));
        commandList->SetGraphicsRootDescriptorTable(13, env.shaderDescriptorHeap->GetGPUHandle(submission.skinCluster->paletteSrvIndex));
        commandList->SetGraphicsRootDescriptorTable(14, env.shaderDescriptorHeap->GetGPUHandle(submission.skinCluster->previousPaletteSrvIndex));
        commandList->SetGraphicsRootConstantBufferView(15, environmentAddress);
    }
    else
    {
        commandList->SetGraphicsRoot32BitConstant(5, startInstanceLocation, 0);
        commandList->SetGraphicsRootDescriptorTable(13, env.shaderDescriptorHeap->GetGPUHandle(instanceBuffer_.srvIndex));
        commandList->SetGraphicsRootConstantBufferView(14, environmentAddress);
    }

    commandList->DrawIndexedInstanced(indexCount, GetDrawInstanceCount(submission, instanceCount), 0, 0, 0);
}

void ModelRenderer::DrawOutline(const RenderEnvironment& env, const ModelSubmission& submission, const Mesh& mesh,
    uint32_t instanceCount, uint32_t startInstanceLocation)
{
    auto* commandList = env.commandManager->GetCommandList();
    const bool isSkinned = IsSkinned(submission);
    const GeometryPipelineNames& pipelineNames = GetPipelineNames(submission);

    PIXScopedEvent(commandList, FS::PIXColors::Geometry, "Outline Pass (%s)", isSkinned ? "Skinning" : "Static");

    commandList->SetPipelineState(env.psoManager->GetPSO(pipelineNames.outline));
    commandList->SetGraphicsRootSignature(env.rootSignatureManager->GetRootSignature(pipelineNames.outlineRootSignature));
    BindGeometry(commandList, mesh, submission);

    commandList->SetGraphicsRootConstantBufferView(0, env.frameConstants->GetResource()->GetGPUVirtualAddress());

    uint32_t drawStartInstance = 0;
    if (isSkinned)
    {
        commandList->SetGraphicsRootDescriptorTable(1, env.shaderDescriptorHeap->GetGPUHandle(submission.skinCluster->paletteSrvIndex));
        commandList->SetGraphicsRootConstantBufferView(2, submission.material.resource->GetGPUVirtualAddress());
        commandList->SetGraphicsRootConstantBufferView(3, GetPerObjectGPUAddress(submission.instanceIndex));
    }
    else
    {
        commandList->SetGraphicsRootConstantBufferView(4, submission.material.resource->GetGPUVirtualAddress());
        commandList->SetGraphicsRoot32BitConstant(5, startInstanceLocation, 0);
        commandList->SetGraphicsRootDescriptorTable(13, env.shaderDescriptorHeap->GetGPUHandle(instanceBuffer_.srvIndex));
        drawStartInstance = startInstanceLocation;
    }

    commandList->DrawIndexedInstanced(static_cast<uint32_t>(mesh.GetIndexCount()),
        GetDrawInstanceCount(submission, instanceCount), 0, 0, drawStartInstance);
}

void ModelRenderer::DrawShadow(const RenderEnvironment& env, uint32_t cascadeIndex)
{
    auto* commandList = env.commandManager->GetCommandList();

    PIXScopedEvent(commandList, FS::PIXColors::Shadow, "Model Shadow Pass (Cascade %u)", cascadeIndex);

    commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

    const uint8_t targetMask = (1 << (cascadeIndex + 1));
    for (const auto& batch : batches_)
    {
        const auto& submission = *batch.baseSubmission;

        if ((submission.viewMask & targetMask) == 0) continue;
        if (submission.group == RenderGroup::Background || submission.group == RenderGroup::UI) continue;
        if (submission.material.materialData->color.w <= 0.0f) continue; // 透明度0なら影を描かない

        const std::vector<Mesh>& meshes = GetOrCreateBatch(*submission.modelData);
        assert(submission.meshIndex < meshes.size());
        const Mesh& mesh = meshes[submission.meshIndex];

        bool usesDissolve = (submission.material.materialData->enableDissolve != 0) ||
            (submission.material.materialData->color.w < 1.0f);
        uint32_t drawInstanceCount = GetDrawInstanceCount(submission, batch.instanceCount);

        PIXScopedEvent(commandList, FS::PIXColors::Shadow, "Shadow Batch [%s%s] (Mesh: %u, Instances: %u)",
            IsSkinned(submission) ? "Skinning" : "Static", usesDissolve ? " + Dissolve" : "",
            submission.meshIndex, drawInstanceCount);

        const GeometryPipelineNames& pipelineNames = GetPipelineNames(submission);
        const char* pipelineName = usesDissolve ? pipelineNames.shadowDissolve : pipelineNames.shadow;
        commandList->SetPipelineState(env.psoManager->GetPSO(pipelineName));
        commandList->SetGraphicsRootSignature(env.rootSignatureManager->GetRootSignature(pipelineName));
        BindShadowParameters(env, submission, batch.startInstanceLocation, cascadeIndex, usesDissolve);
        BindGeometry(commandList, mesh, submission);

        commandList->DrawIndexedInstanced(static_cast<uint32_t>(mesh.GetIndexCount()), drawInstanceCount, 0, 0, 0);
    }
}

void ModelRenderer::BindShadowParameters(const RenderEnvironment& env, const ModelSubmission& submission,
    uint32_t startInstanceLocation, uint32_t cascadeIndex, bool usesDissolve) const
{
    auto* commandList = env.commandManager->GetCommandList();

    if (IsSkinned(submission))
    {
        commandList->SetGraphicsRootConstantBufferView(0, env.lightManager->GetDirectionalLightResource()->GetGPUVirtualAddress());
        commandList->SetGraphicsRootConstantBufferView(1, GetPerObjectGPUAddress(submission.instanceIndex));
        commandList->SetGraphicsRootConstantBufferView(2, env.lightManager->GetShadowDataResource()->GetGPUVirtualAddress());
        commandList->SetGraphicsRoot32BitConstant(3, cascadeIndex, 0);

        if (usesDissolve)
        {
            commandList->SetGraphicsRootConstantBufferView(4, submission.material.resource->GetGPUVirtualAddress());
            commandList->SetGraphicsRootDescriptorTable(5, env.shaderDescriptorHeap->GetGPUHandle(submission.skinCluster->paletteSrvIndex));
            commandList->SetGraphicsRootDescriptorTable(6, env.shaderDescriptorHeap->GetGPUHandle(submission.dissolveTextureHandle));
        }
        else
        {
            commandList->SetGraphicsRootDescriptorTable(4, env.shaderDescriptorHeap->GetGPUHandle(submission.skinCluster->paletteSrvIndex));
        }
    }
    else
    {
        commandList->SetGraphicsRootConstantBufferView(0, env.frameConstants->GetResource()->GetGPUVirtualAddress());
        commandList->SetGraphicsRootConstantBufferView(1, env.lightManager->GetDirectionalLightResource()->GetGPUVirtualAddress());
        commandList->SetGraphicsRootConstantBufferView(2, submission.material.resource->GetGPUVirtualAddress());
        commandList->SetGraphicsRoot32BitConstant(3, startInstanceLocation, 0);
        commandList->SetGraphicsRootConstantBufferView(4, env.lightManager->GetShadowDataResource()->GetGPUVirtualAddress());
        commandList->SetGraphicsRoot32BitConstant(5, cascadeIndex, 0);
        commandList->SetGraphicsRootDescriptorTable(6, env.shaderDescriptorHeap->GetGPUHandle(instanceBuffer_.srvIndex));

        if (usesDissolve)
        {
            commandList->SetGraphicsRootDescriptorTable(7, env.shaderDescriptorHeap->GetGPUHandle(submission.dissolveTextureHandle));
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
            if (IsSkinned(a) != IsSkinned(b)) return IsSkinned(a) < IsSkinned(b);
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
            // 骨で動かすモデルは1体ずつ描くので、前後のどちらかがそうなら区切る
            if (IsSkinned(submission) || IsSkinned(nextSubmission) ||
                submission.viewMask != nextSubmission.viewMask ||
                submission.modelData != nextSubmission.modelData ||
                submission.meshIndex != nextSubmission.meshIndex ||
                submission.material.materialData != nextSubmission.material.materialData ||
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