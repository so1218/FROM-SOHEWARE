#pragma once
#include "Mesh.h"
#include "RenderCommon.h"
#include "ShadowMap.h"
#include "RenderEnvironment.h"
#include "Frustum.h"

namespace FS
{

/// モデルを視錐台で選び、同じ描き方のものをまとめてインスタンス描画する
class ModelRenderer
{
public:
    void Initialize(const RenderEnvironment& env);
    void Finalize();

    void BeginFrame();

    void SetCameraState(const Matrix4x4& view, const Matrix4x4& viewProjection);

    /// カメラと影のカスケードの視錐台で調べ、どこにも映らなければ積まない
    void Submit(const WorldTransform& worldTransform, const ModelData& modelData,
        const std::vector<MaterialInstance>& materials, BlendMode blendMode, CullMode cullMode,
        DepthMode depthMode, RenderGroup group, const Vector4& instanceColor,
        const Frustum& cameraFrustum, const std::vector<Frustum>& shadowFrustums);

    void SubmitAnimation(
        const WorldTransform& worldTransform,
        const AnimatedModelData& instance,
        const SkinCluster& skinCluster,
        const std::vector<MaterialInstance>& materials,
        BlendMode blendMode,
        RenderGroup group,
        const Vector4& instanceColor,
        const Frustum& cameraFrustum,
        const std::vector<Frustum>& shadowFrustums);

    void Draw(const RenderEnvironment& env, RenderGroup targetGroup, ShadowMap* shadowMap);

    void DrawShadow(const RenderEnvironment& env, uint32_t cascadeIndex);

    /// 積んだものを並べかえ、インスタンス描画のバッチとバッファを作る
    void PrepareBatches();

    uint32_t GetLastFrameCount() const { return lastFrameCount_; }
    /// このフレームに送られたメッシュのうち、カメラの視錐台で調べた数と通った数
    uint32_t GetCameraCandidateCount() const { return cameraCandidateCount_; }
    uint32_t GetCameraVisibleCount() const { return cameraVisibleCount_; }
    uint32_t GetMaxCount() const { return kMaxCount; }

private:
    struct ModelBatch
    {
        std::vector<Mesh> meshes;
    };

    struct PerObjectBuffer
    {
        Microsoft::WRL::ComPtr<ID3D12Resource> wvpResource;
        TransformationMatrix* wvpMapped = nullptr;
        Microsoft::WRL::ComPtr<ID3D12Resource> outlineResource;
    };

    /// SubmitとSubmitAnimationで共通の、メッシュ1つを積むときの値
    struct MeshSubmitParameters
    {
        const ModelData* modelData = nullptr;
        uint32_t meshIndex = 0;
        Matrix4x4 worldMatrix;
        Matrix4x4 previousWorldMatrix;
        const std::vector<MaterialInstance>* materials = nullptr;
        BlendMode blendMode = BlendMode::kBlendModeNone;
        CullMode cullMode = CullMode::Back;
        DepthMode depthMode = DepthMode::Write;
        RenderGroup group = RenderGroup::Opaque;
        Vector4 instanceColor;
        /// nullptrなら動かないモデル
        const SkinCluster* skinCluster = nullptr;
    };

    struct InstanceBuffer
    {
        Microsoft::WRL::ComPtr<ID3D12Resource> resource;
        Object3DInstanceData* mapped = nullptr;
        uint32_t srvIndex = 0;
    };

    const std::vector<Mesh>& GetOrCreateBatch(const ModelData& modelData);

    /// カメラと影のカスケードの視錐台で調べ、映っている所のビットを立てる
    uint8_t ComputeViewMask(const MeshData& meshPart, const Matrix4x4& worldMatrix,
        const Frustum& cameraFrustum, const std::vector<Frustum>& shadowFrustums);
    /// マテリアルを決め、行列を書きこんで積む
    void PushMeshSubmission(const MeshSubmitParameters& parameters, uint8_t viewMask);

    void DrawCore(const RenderEnvironment& env, const ModelSubmission& submission, ShadowMap* shadowMap,
        uint32_t instanceCount, uint32_t startInstanceLocation);
    void DrawOutline(const RenderEnvironment& env, const ModelSubmission& submission, const Mesh& mesh,
        uint32_t instanceCount, uint32_t startInstanceLocation);
    /// 影のPSOごとに違うルート引数を渡す
    void BindShadowParameters(const RenderEnvironment& env, const ModelSubmission& submission,
        uint32_t startInstanceLocation, uint32_t cascadeIndex, bool usesDissolve) const;

    TransformationMatrix* GetPerObjectMappedPointer(size_t index) const
    {
        return reinterpret_cast<TransformationMatrix*>(perObjectMappedData_ + (index * kAlignedPerObjectSize));
    }
    D3D12_GPU_VIRTUAL_ADDRESS GetPerObjectGPUAddress(size_t index) const
    {
        return perObjectBatchResource_->GetGPUVirtualAddress() + static_cast<uint64_t>(index * kAlignedPerObjectSize);
    }

private:
    static constexpr uint32_t kMaxCount = 10000; // Submitの最大数
    static constexpr uint32_t kMaxInstances = 10000; // インスタンシングの最大数
    InstanceBuffer instanceBuffer_;

    /// メッシュを作るためのデバイス
    GraphicsDevice* device_ = nullptr;

    std::map<const ModelData*, ModelBatch> meshCache_;
    std::vector<ModelSubmission> modelSubmissions_;

    uint32_t submittedCount_ = 0;
    uint32_t lastFrameCount_ = 0;

    Matrix4x4 viewMatrix_;
    Matrix4x4 viewProjectionMatrix_;

    uint32_t currentInstanceLocation_ = 0;

    std::vector<RenderBatch> batches_;

    uint32_t cameraCandidateCount_ = 0;
    uint32_t cameraVisibleCount_ = 0;

    // 1つずつの行列を、1本のバッファに256バイトずつ並べる
    Microsoft::WRL::ComPtr<ID3D12Resource> perObjectBatchResource_;
    uint8_t* perObjectMappedData_ = nullptr;

    static constexpr uint32_t kAlignedPerObjectSize = (sizeof(TransformationMatrix) + 255) & ~255;
};

}
