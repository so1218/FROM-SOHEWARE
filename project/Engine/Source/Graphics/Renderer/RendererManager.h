#pragma once
#include "Mesh.h"
#include "RenderCommon.h" 
#include "BlendMode.h" 
#include "TextureLoader.h"
#include "Structures.h"
#include "ShadowMap.h"
#include "RenderEnvironment.h"
#include "ParticleDefinition.h"
#include "TerrainRenderer.h"
#include "FoliageRenderer.h"
#include "RenderCoordinator.h"

namespace FS
{

/// インタラクションデータ保持用の構造体
struct WorldInteractionData 
{
    uint32_t srvIndex = 0;
    float worldSize = 40.0f;
    Vector2 centerWorldPos = { 0.0f, 0.0f };
    D3D12_GPU_VIRTUAL_ADDRESS cbAddress = 0;
};

class Camera;
class ModelRenderer;
class SpriteRenderer;
class LineRenderer;
class ParticleRenderer;
class TrailRenderer;
class SkyboxRenderer;
class GrassRenderer;
class TreeRenderer;
class SkydomeRenderer;
class LightningRenderer;

class RendererManager
{
public:
    RendererManager();
    ~RendererManager();

    void Initialize(
        GraphicsDevice* device,
        CommandManager* commandManager,
        PSOManager* psoManager,
        RootSignatureManager* rootSignatureManager,
        TextureLoader* textureLoader,
        SRVManager* srvManager,
        LightManager* lightManager,
        GlobalConstants* globalConstants,
        PostEffectManager* postEffectManager,
        RenderCoordinator* renderCoordinator,
        int clientWidth, int clientHeight, ShadowMap* shadowMap
    );
    void Finalize();

    /// フレーム処理
    void BeginFrame(); // 描画カウンターのリセットなど

    /// このフレームで使うカメラ行列をセットする
    void SetCameraState(const Matrix4x4& view, const Matrix4x4& projection, const Vector3& cameraPosition);
    void UpdateCullingFrustums();

    /// 止めている間は、止めた時のカメラでカリングし続ける
    /// 描くのは今のカメラ
    void SetCullingFrozen(bool isFrozen) { isCullingFrozen_ = isFrozen; }
    bool IsCullingFrozen() const { return isCullingFrozen_; }
    const Matrix4x4& GetCullingViewProjection() const { return cullingViewProjection_; }
    const Vector3& GetCullingCameraPosition() const { return cullingCameraPosition_; }
    void SetRenderStatistics(RenderStatistics* statistics) { env_.statistics = statistics; }
    void SetGpuProfiler(GpuProfiler* gpuProfiler) { env_.gpuProfiler = gpuProfiler; }

    // 描画関数
    void SubmitModel(const WorldTransform& worldTransform, const ModelData& modelData,
        const std::vector<MaterialHandle>& materials, BlendMode blendMode, CullMode cullMode,
        DepthMode depthMode, RenderGroup group, const Vector4& instanceColor);
    void SubmitAnimationModel(const WorldTransform& worldTransform,
        const AnimatedModelData& instance, const SkinCluster& skinCluster,
        const std::vector<MaterialHandle>& materials, BlendMode blendMode,
        RenderGroup group, const Vector4& instanceColor);
    void SubmitSprite(const SpriteInstance& instance, int layerOrder);
    /// false の間はスプライトと文字を描かない
    /// 動画を撮るときに UI を消すのに使う
    void SetSpriteDrawEnabled(bool isEnabled) { isSpriteDrawEnabled_ = isEnabled; }
    bool IsSpriteDrawEnabled() const { return isSpriteDrawEnabled_; }
    void SubmitLine(const Vector3& start, const Vector3& end, uint32_t color);
    void SubmitParticleInstance(const WorldTransform& worldTransform, uint32_t color, uint32_t textureIndex, float rotationZ,
        BlendMode blendMode, bool isBillboard, float intensity);
    void SubmitSkybox(const WorldTransform& worldTransform, uint32_t color, uint32_t cubeTextureSrvIndex);
    void SubmitTrail(const std::vector<TrailPoint>& points, const TrailModule& config,
        float instanceSeed);
    void GenerateGrass(const GrassGenerationData& genData,
        uint32_t heightMapSrvHandle, uint32_t densityMapSrvHandle);
    void SubmitTree(const WorldTransform& worldTransform, const ModelData& modelData,
        const TreeMaterialHandle& treeMaterial);
    void SubmitSkydome(uint32_t cloudNoiseSrvIndex, const AtmosphereSkyData& atmosphereSkyData);
    void SubmitTerrain(const TerrainDrawData& drawData, const std::vector<TerrainChunkData>& visibleChunks);
    /// 歩ける地形の外に見せる遠景の地形
    void SubmitTerrainVista(const TerrainDrawData& drawData, const std::vector<TerrainChunkData>& visibleChunks);
    void DrawFullScreenQuadWithOffscreenTexture();
    /// テクスチャをそのまま画面に出すメソッド
    void DrawFinalResult(uint32_t srvIndex);
    // バッチ準備
    void PrepareShadowBatches();
    void DrawSceneForShadow(uint32_t cascadeIndex);
    void Draw3D();
    void DrawUI();

    /// シーン遷移時に全環境系レンダラーの描画状態を一括クリア
    void ClearSceneRenderStates();

    // 描画カウント取得
    uint32_t GetModelCount() const;
    uint32_t GetSpriteCount() const;
    uint32_t GetLineCount() const;
    uint32_t GetParticleCount() const;
    uint32_t GetTrailCount() const;

    uint32_t GetMaxModelCount() const;
    uint32_t GetMaxSpriteCount() const;
    uint32_t GetMaxLineCount() const;
    uint32_t GetMaxParticleCount() const;
    uint32_t GetMaxTrailCount() const;

    TreeRenderer* GetTreeRenderer() const { return treeRenderer_.get(); }

    void InitializeGrass();
    void SetGrassRenderingParams(uint32_t windMapHandle, const GrassMaterialData& materialData, const GrassCullingData& cullingData);

    /// 初期化 (構成のリストを渡す)
    void InitializeFoliage(const std::vector<FoliageTypeConfig>& configs);
    /// 毎フレームのカリング設定などを渡す
    void SetFoliageRenderingParams(const FoliageCullingData& cullingData);
    void UpdateFoliageConfigs(const std::vector<FoliageTypeConfig>& configs);
    /// 地形生成・配置
    void GenerateFoliage(uint32_t heightMapSrvHandle);

    void SetWindMap(uint32_t windMapSrvIndex) { windMapSrvIndex_ = windMapSrvIndex; }

    /// 雷
    /// 形と明るさは LightningSystem が毎フレーム渡す
    void SubmitLightning(const std::vector<LightningPath>& paths, float brightness);
    void SetLightningConfig(const LightningConfig& config);

    /// 地形ハイトマップSRVインデックスのゲッター
    uint32_t GetTerrainHeightMapSRVIndex() const { return terrainHeightMapSrvIndex_; }

    /// ワールドインタラクションデータの設定
    void SetWorldInteractionData(uint32_t srvIndex, float worldSize, const Vector2& centerPos, D3D12_GPU_VIRTUAL_ADDRESS cbAddress)
    {
        interactionData_.srvIndex = srvIndex;
        interactionData_.worldSize = worldSize;
        interactionData_.centerWorldPos = Vector2(centerPos.x, centerPos.y);
        interactionData_.cbAddress = cbAddress;
    }
    /// インタラクション対象の登録
    void SubmitInteractionEntity(const InteractionEntity& entity) {
        if (interactionEntities_.size() < 64) { // kMaxEntities 上限チェック
            interactionEntities_.push_back(entity);
        }
    }
    /// エンティティリストのゲッター (Scene等から集約したリストを返す)
    const std::vector<InteractionEntity>& GetInteractionEntities() const { return interactionEntities_; }
    /// ワールドインタラクションパラメータの送信
    void SubmitWorldInteractionParams(const InteractionConstants& constants) {
        interactionConstants_ = constants;
    }
    // パス参照用ゲッター
    const InteractionConstants& GetWorldInteractionConstants() const { return interactionConstants_; }
    uint32_t GetWorldInteractionSRVIndex() const { return interactionData_.srvIndex; }
    /// 通った跡の地図の範囲
    const WorldInteractionData& GetWorldInteractionData() const { return interactionData_; }
    /// ゲーム側から追従対象の座標を受け取る関数
    void SetWorldInteractionCenter(const Vector2& center) { interactionCenter_ = center; }
    Vector2 GetWorldInteractionCenter() const { return interactionCenter_; }

    /// 草の延焼
    GrassFireConstants& GetGrassFireSettings() { return grassFireSettings_; }
    /// その場所の草に火をつける
    void SubmitGrassIgnition(const Vector3& position, float radius, float strength = 1.0f);
    /// 燃え跡を全部消す
    void ResetGrassFire() { isGrassFireResetRequested_ = true; }

    /// RenderPipeline が燃え具合を進めるのに使う
    const std::vector<GrassFireIgnition>& GetGrassIgnitions() const { return grassIgnitions_; }
    void ClearGrassIgnitions() { grassIgnitions_.clear(); }
    uint32_t GetGrassFireDensityMapSrvIndex() const { return grassFireDensityMapSrvIndex_; }
    bool ConsumeGrassFireReset()
    {
        const bool isRequested = isGrassFireResetRequested_;
        isGrassFireResetRequested_ = false;
        return isRequested;
    }
    void SetGrassFireData(uint32_t srvIndex, D3D12_GPU_VIRTUAL_ADDRESS cbAddress)
    {
        grassFireMapSrvIndex_ = srvIndex;
        grassFireCBAddress_ = cbAddress;
    }
    void SetGrassFireReadback(const std::vector<float>& values, const std::vector<float>& burntValues, uint32_t resolution)
    {
        grassFireReadback_ = values;
        grassBurntReadback_ = burntValues;
        grassFireReadbackResolution_ = resolution;
    }

    /// 1 フレーム前の、燃えている場所の小さな地図
    const std::vector<float>& GetGrassFireReadback() const { return grassFireReadback_; }
    uint32_t GetGrassFireReadbackResolution() const { return grassFireReadbackResolution_; }
    /// その場所の炎の強さ
    float SampleGrassFire(float worldX, float worldZ) const;
    /// その場所の草の燃え進み具合
    float SampleGrassBurnt(float worldX, float worldZ) const;

private:
    void DrawPostEffectsProcess(uint32_t inputSrvIndex);
    float SampleGrassReadback(const std::vector<float>& readback, float worldX, float worldZ) const;

    /// Engineから受け取るポインタ
    GraphicsDevice* device_ = nullptr;
    CommandManager* commandManager_ = nullptr;
    PSOManager* psoManager_ = nullptr;
    RootSignatureManager* rootSignatureManager_ = nullptr;
    TextureLoader* textureLoader_ = nullptr;
    SRVManager* srvManager_ = nullptr;
    LightManager* lightManager_ = nullptr;
    GlobalConstants* globalConstants_ = nullptr;
    PostEffectManager* postEffectManager_ = nullptr;
    ShadowMap* shadowMap_ = nullptr;
    RenderCoordinator* renderCoordinator_ = nullptr;

    /// 現在設定されているカメラ行列
    Matrix4x4 viewMatrix_;
    Matrix4x4 projectionMatrix_;
    Matrix4x4 viewProjectionMatrix_;
    bool isCullingFrozen_ = false;
    Matrix4x4 cullingViewProjection_;
    Vector3 cullingCameraPosition_;
    Vector3 cameraPosition_;

    uint32_t grassTextureHandle_ = 0;
    GrassMaterialData grassMaterialData_ = {};
    GrassCullingData grassCullingData_{};

    uint32_t windMapSrvIndex_ = 0;

    FoliageCullingData foliageCullingData_ = {};

    // カリング用のキャッシュ
    Frustum cameraFrustum_;
    std::vector<Frustum> shadowFrustums_;

    WorldInteractionData interactionData_{};
    uint32_t terrainHeightMapSrvIndex_ = 0;
    std::vector<InteractionEntity> interactionEntities_;
    InteractionConstants interactionConstants_{};
    Vector2 interactionCenter_{ 0.0f, 0.0f };

    // 草の延焼
    GrassFireConstants grassFireSettings_{};
    std::vector<GrassFireIgnition> grassIgnitions_;
    uint32_t grassFireDensityMapSrvIndex_ = 0;
    bool isGrassFireResetRequested_ = false;
    uint32_t grassFireMapSrvIndex_ = 0;
    D3D12_GPU_VIRTUAL_ADDRESS grassFireCBAddress_ = 0;
    std::vector<float> grassFireReadback_;
    std::vector<float> grassBurntReadback_;
    uint32_t grassFireReadbackResolution_ = 0;

    /// 描画インデックスと描画情報
    RenderEnvironment env_; // 各種マネージャーのポインタをまとめた構造体
    std::unique_ptr<ModelRenderer> modelRenderer_;
    std::unique_ptr<SpriteRenderer> spriteRenderer_;
    bool isSpriteDrawEnabled_ = true;
    std::unique_ptr<LineRenderer> lineRenderer_;
    std::unique_ptr<ParticleRenderer> particleRenderer_;
    std::unique_ptr<TrailRenderer> trailRenderer_;
    std::unique_ptr<SkyboxRenderer> skyboxRenderer_;
    std::unique_ptr<GrassRenderer> grassRenderer_;
    std::unique_ptr<TreeRenderer> treeRenderer_;
    std::unique_ptr<FoliageRenderer> foliageRenderer_;
    std::unique_ptr<SkydomeRenderer> skydomeRenderer_;
    std::unique_ptr<TerrainRenderer> terrainRenderer_;
    std::unique_ptr<LightningRenderer> lightningRenderer_;
};

}