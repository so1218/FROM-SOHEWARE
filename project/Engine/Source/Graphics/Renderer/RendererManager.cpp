#include "pch.h"
#include "RendererManager.h"
#include "GraphicsDevice.h"
#include "CommandManager.h"
#include "PSOManager.h"
#include "RootSignatureManager.h"
#include "LightManager.h"
#include "ShaderDescriptorHeap.h"
#include "FrameConstants.h"
#include "GpuBufferFactory.h"
#include "ShapeGenerator.h"
#include "Camera.h"
#include "PostEffectManager.h"
#include "TextureManager.h"
#include "ModelRenderer.h"
#include "SpriteRenderer.h"
#include "LineRenderer.h"
#include "ParticleRenderer.h"
#include "TrailRenderer.h"
#include "SkyboxRenderer.h"
#include "GrassRenderer.h"
#include "SkydomeRenderer.h"
#include "TerrainRenderer.h"
#include "LightningRenderer.h"
#include "TreeRenderer.h"
#include "PIXColors.h"
#include "Engine.h"
#include "RenderStatistics.h"
#include "GpuProfiler.h"

namespace FS
{

RendererManager::RendererManager() {}
RendererManager::~RendererManager() {}

void RendererManager::Initialize(
    GraphicsDevice* device, CommandManager* commandManager,
    PSOManager* psoManager, RootSignatureManager* rootSignatureManager,
    TextureLoader* textureLoader, ShaderDescriptorHeap* shaderDescriptorHeap, LightManager* lightManager,
    FrameConstants* frameConstants,
    PostEffectManager* postEffectManager, RenderCoordinator* renderCoordinator,
    int clientWidth, int clientHeight, ShadowMap* shadowMap)
{
    device_ = device;
    commandManager_ = commandManager;
    psoManager_ = psoManager;
    rootSignatureManager_ = rootSignatureManager;
    textureLoader_ = textureLoader;
    shaderDescriptorHeap_ = shaderDescriptorHeap;
    lightManager_ = lightManager;
    frameConstants_ = frameConstants;
    postEffectManager_ = postEffectManager;
    renderCoordinator_ = renderCoordinator;

    env_.device = device_;
    env_.commandManager = commandManager_;
    env_.psoManager = psoManager_;
    env_.rootSignatureManager = rootSignatureManager_;
    env_.textureLoader = textureLoader_;
    env_.shaderDescriptorHeap = shaderDescriptorHeap_;
    env_.lightManager = lightManager_;
    env_.frameConstants = frameConstants_;
    env_.postEffectManager = postEffectManager_;

    modelRenderer_ = std::make_unique<ModelRenderer>();
    modelRenderer_->Initialize(env_);
    spriteRenderer_ = std::make_unique<SpriteRenderer>();
    spriteRenderer_->Initialize(env_, clientWidth, clientHeight);
    lineRenderer_ = std::make_unique<LineRenderer>();
    lineRenderer_->Initialize(env_);
    particleRenderer_ = std::make_unique<ParticleRenderer>();
    particleRenderer_->Initialize(env_);
    trailRenderer_ = std::make_unique<TrailRenderer>();
    trailRenderer_->Initialize(env_);
    skyboxRenderer_ = std::make_unique<SkyboxRenderer>();
    skyboxRenderer_->Initialize(env_);
    grassRenderer_ = std::make_unique<GrassRenderer>();
    treeRenderer_ = std::make_unique<TreeRenderer>();
    treeRenderer_->Initialize(env_);
    foliageRenderer_ = std::make_unique<FoliageRenderer>();
    skydomeRenderer_ = std::make_unique<SkydomeRenderer>();
    skydomeRenderer_->Initialize(env_);
    terrainRenderer_ = std::make_unique<TerrainRenderer>();
    terrainRenderer_->Initialize(env_);
    lightningRenderer_ = std::make_unique<LightningRenderer>();
    lightningRenderer_->Initialize(env_);

    grassFireSettings_.burnDuration = 6.0f;
    grassFireSettings_.spreadRate = 2.5f;
    grassFireSettings_.rainSuppression = 0.9f;
    grassFireSettings_.coolingRate = 0.5f;
    grassFireSettings_.densityThreshold = 0.5f;
    grassFireSettings_.charHeightRatio = 0.15f;
    grassFireSettings_.scorchColor = { 0.35f, 0.25f, 0.1f };
    grassFireSettings_.groundScorchDarkness = 0.85f;
    grassFireSettings_.charColor = { 0.03f, 0.025f, 0.02f };
    grassFireSettings_.maxSpreadDistance = 25.0f;
    grassFireSettings_.rainSpreadDistanceRate = 0.35f;

    viewMatrix_ = Matrix4x4::MakeIdentity();
    projectionMatrix_ = Matrix4x4::MakeIdentity();
    viewProjectionMatrix_ = Matrix4x4::MakeIdentity();

    shadowMap_ = shadowMap;
}

void RendererManager::Finalize()
{
    if (modelRenderer_) { modelRenderer_->Finalize(); }
}

void RendererManager::BeginFrame()
{
    if (modelRenderer_) { modelRenderer_->BeginFrame(); }
    if (spriteRenderer_) { spriteRenderer_->BeginFrame(); }
    if (lineRenderer_) { lineRenderer_->BeginFrame(); }
    if (particleRenderer_) { particleRenderer_->BeginFrame(); }
    if (trailRenderer_) { trailRenderer_->BeginFrame(); }
    if (skyboxRenderer_) { skyboxRenderer_->BeginFrame(); }
    if (grassRenderer_) { grassRenderer_->BeginFrame(); }
    if (treeRenderer_) { treeRenderer_->BeginFrame(); }
    if (foliageRenderer_) { foliageRenderer_->BeginFrame(); }
    if (skydomeRenderer_) { skydomeRenderer_->BeginFrame(); }
    if (terrainRenderer_) { terrainRenderer_->BeginFrame(); }
    if (lightningRenderer_) { lightningRenderer_->BeginFrame(); }

    interactionEntities_.clear();
}

void RendererManager::SetCameraState(const Matrix4x4& view, const Matrix4x4& projection, const Vector3& cameraPosition)
{
    viewMatrix_ = view;
    projectionMatrix_ = projection;
    viewProjectionMatrix_ = view * projection;
    cameraPosition_ = cameraPosition;
    if (!isCullingFrozen_)
    {
        cullingViewProjection_ = viewProjectionMatrix_;
        cullingCameraPosition_ = cameraPosition;
    }

    if (modelRenderer_)
    {
        modelRenderer_->SetCameraState(viewMatrix_, viewProjectionMatrix_);
    }

    // 木は行列をGPUカリングの視錐台にだけ使う
    if (treeRenderer_)
    {
        treeRenderer_->SetCameraState(viewMatrix_, cullingViewProjection_);
    }
}

void RendererManager::UpdateCullingFrustums()
{
    cameraFrustum_.ExtractFromMatrix(cullingViewProjection_);

    shadowFrustums_.resize(MAX_CASCADE_COUNT);
    if (lightManager_)
    {
        const ShadowData* shadowData = lightManager_->GetShadowData();
        for (int i = 0; i < MAX_CASCADE_COUNT; ++i)
        {
            shadowFrustums_[i].ExtractFromMatrix(shadowData->cascadeLightViewProj[i]);
        }
    }
}

void RendererManager::DrawPostEffectsProcess(uint32_t inputSrvIndex)
{
    auto* commandList = commandManager_->GetCommandList();

    PIXScopedEvent(commandList, FS::PIXColors::PostProcess, "Post Effects Pass");

    ID3D12DescriptorHeap* heaps[] = { shaderDescriptorHeap_->GetHeap() };
    commandList->SetDescriptorHeaps(_countof(heaps), heaps);

    commandList->SetPipelineState(psoManager_->GetPSO("PostEffects"));
    commandList->SetGraphicsRootSignature(rootSignatureManager_->GetRootSignature("PostEffects"));

    commandList->SetGraphicsRootConstantBufferView(0, postEffectManager_->GetPostEffectDataAddress());

    commandList->SetGraphicsRootDescriptorTable(1, shaderDescriptorHeap_->GetGPUHandle(inputSrvIndex));

    commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    commandList->DrawInstanced(3, 1, 0, 0);
}

void RendererManager::DrawFullScreenQuadWithOffscreenTexture()
{
    DrawPostEffectsProcess(postEffectManager_->GetFinalCompositeSRVIndex());
}

void RendererManager::DrawFinalResult(uint32_t srvIndex)
{
    auto commandList = commandManager_->GetCommandList();

    PIXScopedEvent(commandList, FS::PIXColors::PostProcess, "Draw Final Result To BackBuffer");

    ID3D12DescriptorHeap* heaps[] = { shaderDescriptorHeap_->GetHeap() };
    commandList->SetDescriptorHeaps(_countof(heaps), heaps);

    commandList->SetPipelineState(psoManager_->GetPSO("FinalCopy"));
    commandList->SetGraphicsRootSignature(rootSignatureManager_->GetRootSignature("FinalCopy"));

    commandList->SetGraphicsRootDescriptorTable(0, shaderDescriptorHeap_->GetGPUHandle(srvIndex));

    commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    commandList->DrawInstanced(3, 1, 0, 0);
}

void RendererManager::PrepareShadowBatches()
{
    if (modelRenderer_)
    {
        modelRenderer_->PrepareBatches();
    }
    if (treeRenderer_)
    {
        treeRenderer_->PrepareBatches();
    }

    auto* commandList = commandManager_->GetCommandList();
    ID3D12DescriptorHeap* heaps[] = { shaderDescriptorHeap_->GetHeap() };
    commandList->SetDescriptorHeaps(_countof(heaps), heaps);
}

void RendererManager::DrawSceneForShadow(uint32_t cascadeIndex)
{
    if (terrainRenderer_)
    {
        terrainRenderer_->DrawShadow(env_, cascadeIndex);
    }

    if (treeRenderer_)
    {
        treeRenderer_->DrawShadow(env_, cascadeIndex, windMapSrvIndex_);
    }

    if (modelRenderer_)
    {
        modelRenderer_->DrawShadow(env_, cascadeIndex);
    }
}

void RendererManager::Draw3D()
{
    auto* commandList = commandManager_->GetCommandList();

    ID3D12DescriptorHeap* heaps[] = { shaderDescriptorHeap_->GetHeap() };
    commandList->SetDescriptorHeaps(_countof(heaps), heaps);
    commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

    // 地形を不透明の最初に描き、後ろの物を深度で早く省く
    if (terrainRenderer_)
    {
        GpuProfileScope profileScope(env_.gpuProfiler, commandList, "地形");
        terrainRenderer_->Draw(env_, shadowMap_, grassFireMapSrvIndex_, grassFireCBAddress_);
    }

    if (foliageRenderer_)
    {
        GpuProfileScope profileScope(env_.gpuProfiler, commandList, "植物 (Foliage)");
        foliageRenderer_->Draw(
            env_,
            shadowMap_,
            foliageCullingData_,
            interactionData_.cbAddress,
            shaderDescriptorHeap_->GetGPUHandle(GetWorldInteractionSRVIndex())
        );
    }

    if (treeRenderer_)
    {
        GpuProfileScope profileScope(env_.gpuProfiler, commandList, "木");
        treeRenderer_->Draw(env_, shadowMap_, windMapSrvIndex_);
    }

    if (modelRenderer_)
    {
        GpuProfileScope profileScope(env_.gpuProfiler, commandList, "モデル (不透明)");
        modelRenderer_->Draw(env_, RenderGroup::Opaque, shadowMap_);

        if (env_.statistics)
        {
            env_.statistics->AddCpuCount(RenderStatistics::Category::Model, RenderStatistics::CountKind::Candidate, modelRenderer_->GetCameraCandidateCount());
            env_.statistics->AddCpuCount(RenderStatistics::Category::Model, RenderStatistics::CountKind::Drawn, modelRenderer_->GetCameraVisibleCount());
        }
    }

    if (grassRenderer_)
    {
        GpuProfileScope profileScope(env_.gpuProfiler, commandList, "草");
        grassRenderer_->Draw(env_, grassTextureHandle_, shadowMap_, grassMaterialData_, grassCullingData_,
            interactionData_.cbAddress, shaderDescriptorHeap_->GetGPUHandle(GetWorldInteractionSRVIndex()),
            grassFireCBAddress_, shaderDescriptorHeap_->GetGPUHandle(grassFireMapSrvIndex_));
    }

    {
        GpuProfileScope profileScope(env_.gpuProfiler, commandList, "空とデバッグ表示");

        if (modelRenderer_)
        {
            modelRenderer_->Draw(env_, RenderGroup::Grid, shadowMap_);
        }

        if (skyboxRenderer_)
        {
            skyboxRenderer_->Draw(env_, viewMatrix_, projectionMatrix_);
        }

        if (lineRenderer_)
        {
            lineRenderer_->Draw(env_, viewProjectionMatrix_);
        }

        if (skydomeRenderer_)
        {
            skydomeRenderer_->Draw(env_, viewMatrix_, projectionMatrix_);
        }
    }

    {
        GpuProfileScope profileScope(env_.gpuProfiler, commandList, "半透明 (モデル・パーティクル・トレイル・雷)");

        if (modelRenderer_)
        {
            modelRenderer_->Draw(env_, RenderGroup::Transparent, shadowMap_);
        }

        if (particleRenderer_)
        {
            particleRenderer_->Draw(env_);
        }

        if (trailRenderer_)
        {
            trailRenderer_->Draw(env_, viewProjectionMatrix_);
        }

        if (lightningRenderer_)
        {
            lightningRenderer_->Draw(env_, cameraPosition_);
        }
    }
}

void RendererManager::DrawUI()
{
    auto* commandList = commandManager_->GetCommandList();

    ID3D12DescriptorHeap* heaps[] = { shaderDescriptorHeap_->GetHeap() };
    commandList->SetDescriptorHeaps(_countof(heaps), heaps);
    commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

    if (spriteRenderer_)
    {
        spriteRenderer_->Draw(env_);
    }
}

void RendererManager::SubmitModel(const WorldTransform& worldTransform, const ModelData& modelData,
    const std::vector<MaterialInstance>& materials, BlendMode blendMode, CullMode cullMode,
    DepthMode depthMode, RenderGroup group, const Vector4& instanceColor)
{
    if (modelRenderer_)
    {
        modelRenderer_->Submit(
            worldTransform, modelData, materials, blendMode, cullMode, depthMode, group, instanceColor,
            cameraFrustum_, shadowFrustums_
        );
    }
}

void RendererManager::ClearSceneRenderStates()
{
    if (grassRenderer_)
    {
        grassRenderer_->Reset();
    }
    if (foliageRenderer_)
    {
        foliageRenderer_->Reset();
    }
    if (treeRenderer_)
    {
        treeRenderer_->Reset();
    }
}

void RendererManager::SubmitAnimationModel(
    const WorldTransform& worldTransform,
    const AnimatedModelData& instance,
    const SkinCluster& skinCluster,
    const std::vector<MaterialInstance>& materials,
    BlendMode blendMode,
    RenderGroup group,
    const Vector4& instanceColor)
{
    if (modelRenderer_)
    {
        modelRenderer_->SubmitAnimation(
            worldTransform, instance, skinCluster, materials, blendMode, group, instanceColor,
            cameraFrustum_, shadowFrustums_
        );
    }
}

void RendererManager::SubmitSprite(const SpriteInstance& instance, int layerOrder)
{
    if (spriteRenderer_ && isSpriteDrawEnabled_)
    {
        // UIは高さ720の画面を基準に置いているので、実際の解像度に合わせて拡大する
        SpriteInstance scaledInstance = instance;
        const float uiScale = Engine::GetUIScale();
        scaledInstance.position = instance.position * uiScale;
        scaledInstance.size = instance.size * uiScale;
        spriteRenderer_->Submit(scaledInstance, layerOrder);
    }
}

void RendererManager::SubmitLine(const Vector3& start, const Vector3& end, uint32_t color)
{
    if (lineRenderer_) { lineRenderer_->Submit(start, end, color); }
}

void RendererManager::SubmitParticleInstance(const WorldTransform& worldTransform, uint32_t color, uint32_t textureIndex, float rotationZ,
    BlendMode blendMode, bool isBillboard, float intensity)
{
    if (particleRenderer_)
    {
        particleRenderer_->Submit(worldTransform, color, textureIndex, rotationZ, blendMode, isBillboard, intensity);
    }
}

void RendererManager::SubmitTrail(const std::vector<TrailPoint>& points, const TrailModule& config,
    float instanceSeed)
{
    if (trailRenderer_)
    {
        trailRenderer_->Submit(points, config, cameraPosition_, instanceSeed);
    }
}

void RendererManager::SubmitSkybox(const WorldTransform& worldTransform, uint32_t color, uint32_t cubeTextureSrvIndex)
{
    if (skyboxRenderer_)
    {
        skyboxRenderer_->Submit(worldTransform, color, cubeTextureSrvIndex);
    }
}

void RendererManager::InitializeGrass()
{
    if (grassRenderer_)
    {
        grassRenderer_->Initialize(env_);
    }
}

void RendererManager::SetGrassRenderingParams(uint32_t windMapHandle, const GrassMaterialData& materialData, const GrassCullingData& cullingData)
{
    grassTextureHandle_ = windMapHandle;
    grassMaterialData_ = materialData;
    grassCullingData_ = cullingData;
}

void RendererManager::GenerateGrass(const GrassGenerationData& genData, uint32_t heightMapSrvHandle, uint32_t densityMapSrvHandle)
{
    if (grassRenderer_ && terrainRenderer_)
    {
        // TerrainRendererから地形設定のアドレスをもらい、GrassRendererに渡す
        D3D12_GPU_VIRTUAL_ADDRESS terrainSettingsAddress = terrainRenderer_->GetSettingsBuffer()->GetGPUVirtualAddress();

        grassRenderer_->GenerateGrass(
            env_,
            genData,
            heightMapSrvHandle,
            densityMapSrvHandle,
            terrainSettingsAddress
        );
    }

    // 燃え具合の地図は、草を生やす範囲に合わせる
    grassFireSettings_.areaCenter = genData.terrainCenter;
    grassFireSettings_.areaSize = { genData.terrainWidth, genData.terrainDepth };
    grassFireSettings_.densityThreshold = genData.densityThreshold;
    grassFireDensityMapSrvIndex_ = densityMapSrvHandle;
    ResetGrassFire();
}

float RendererManager::SampleGrassFire(float worldX, float worldZ) const
{
    return SampleGrassReadback(grassFireReadback_, worldX, worldZ);
}

float RendererManager::SampleGrassBurnt(float worldX, float worldZ) const
{
    return SampleGrassReadback(grassBurntReadback_, worldX, worldZ);
}

float RendererManager::SampleGrassReadback(const std::vector<float>& readback, float worldX, float worldZ) const
{
    const uint32_t resolution = grassFireReadbackResolution_;
    if (resolution == 0 || readback.size() < static_cast<size_t>(resolution) * resolution
        || grassFireSettings_.areaSize.x <= 0.0f || grassFireSettings_.areaSize.y <= 0.0f)
    {
        return 0.0f;
    }

    // 地図の向きは、燃え具合の地図と同じくuがX、vがZ
    const float u = (worldX - grassFireSettings_.areaCenter.x) / grassFireSettings_.areaSize.x + 0.5f;
    const float v = (worldZ - grassFireSettings_.areaCenter.y) / grassFireSettings_.areaSize.y + 0.5f;
    if (u < 0.0f || u >= 1.0f || v < 0.0f || v >= 1.0f)
    {
        return 0.0f;
    }

    const uint32_t cellX = std::min(static_cast<uint32_t>(u * static_cast<float>(resolution)), resolution - 1);
    const uint32_t cellZ = std::min(static_cast<uint32_t>(v * static_cast<float>(resolution)), resolution - 1);
    return std::clamp(readback[static_cast<size_t>(cellZ) * resolution + cellX], 0.0f, 1.0f);
}

void RendererManager::SubmitGrassIgnition(const Vector3& position, float radius, float strength)
{
    if (grassIgnitions_.size() >= MAX_GRASS_FIRE_IGNITIONS)
    {
        return;
    }
    grassIgnitions_.push_back({ { position.x, position.z }, radius, strength });
}

void RendererManager::SubmitTree(const WorldTransform& worldTransform, const ModelData& modelData,
    const TreeMaterial& treeMaterial)
{
    if (treeRenderer_)
    {
        treeRenderer_->Submit(worldTransform, modelData, treeMaterial);
    }
}

void RendererManager::InitializeFoliage(const std::vector<FoliageTypeConfig>& configs)
{
    if (foliageRenderer_)
    {
        foliageRenderer_->Initialize(env_, configs);
    }
}

void RendererManager::SetFoliageRenderingParams(const FoliageCullingData& cullingData)
{
    foliageCullingData_ = cullingData;
}

void RendererManager::UpdateFoliageConfigs(const std::vector<FoliageTypeConfig>& configs)
{
    if (foliageRenderer_)
    {
        foliageRenderer_->UpdateConfigs(configs);
    }
}

void RendererManager::GenerateFoliage(uint32_t heightMapSrvHandle)
{
    // TerrainRendererから地形バッファのGPUアドレスを取得してFoliageRendererへ渡す
    if (foliageRenderer_ && terrainRenderer_)
    {
        D3D12_GPU_VIRTUAL_ADDRESS terrainSettingsAddress =
            terrainRenderer_->GetSettingsBuffer()->GetGPUVirtualAddress();

        foliageRenderer_->GenerateFoliage(
            env_,
            heightMapSrvHandle,
            terrainSettingsAddress
        );
    }
}

void RendererManager::SubmitSkydome(uint32_t cloudNoiseSrvIndex, const AtmosphereSkyData& atmosphereSkyData)
{
    if (skydomeRenderer_)
    {
        skydomeRenderer_->Submit(cloudNoiseSrvIndex, atmosphereSkyData);
    }
}

void RendererManager::SubmitTerrain(const TerrainDrawData& drawData, const std::vector<TerrainChunkData>& visibleChunks)
{
    terrainHeightMapSrvIndex_ = drawData.heightMapHandle;

    if (terrainRenderer_)
    {
        terrainRenderer_->Submit(drawData, visibleChunks);
    }
}

void RendererManager::SubmitTerrainVista(const TerrainDrawData& drawData, const std::vector<TerrainChunkData>& visibleChunks)
{
    if (terrainRenderer_)
    {
        terrainRenderer_->SubmitVista(drawData, visibleChunks);
    }
}

void RendererManager::SubmitLightning(const std::vector<LightningPath>& paths, float brightness)
{
    if (lightningRenderer_)
    {
        lightningRenderer_->Submit(paths, brightness);
    }
}

void RendererManager::SetLightningConfig(const LightningConfig& config)
{
    if (lightningRenderer_)
    {
        lightningRenderer_->SetConfig(config);
    }
}

uint32_t RendererManager::GetModelCount() const
{
    return modelRenderer_ ? modelRenderer_->GetLastFrameCount() : 0;
}
uint32_t RendererManager::GetSpriteCount() const
{
    return spriteRenderer_ ? spriteRenderer_->GetCount() : 0;
}
uint32_t RendererManager::GetLineCount() const
{
    return lineRenderer_ ? lineRenderer_->GetLastFrameCount() : 0;
}
uint32_t RendererManager::GetParticleCount() const
{
    return particleRenderer_ ? particleRenderer_->GetLastFrameCount() : 0;
}
uint32_t RendererManager::GetTrailCount() const
{
    return trailRenderer_ ? trailRenderer_->GetLastFrameCount() : 0;
}

uint32_t RendererManager::GetMaxModelCount() const
{
    return modelRenderer_ ? modelRenderer_->GetMaxCount() : 0;
}
uint32_t RendererManager::GetMaxSpriteCount() const
{
    return spriteRenderer_ ? spriteRenderer_->GetMaxCount() : 0;
}
uint32_t RendererManager::GetMaxLineCount() const
{
    return lineRenderer_ ? lineRenderer_->GetMaxCount() : 0;
}
uint32_t RendererManager::GetMaxParticleCount() const
{
    return particleRenderer_ ? particleRenderer_->GetMaxCount() : 0;
}
uint32_t RendererManager::GetMaxTrailCount() const
{
    return trailRenderer_ ? trailRenderer_->GetMaxCount() : 0;
}

}
