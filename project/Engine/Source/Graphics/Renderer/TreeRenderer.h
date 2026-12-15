#pragma once
#include "Mesh.h"
#include "RenderCommon.h"
#include "ShadowMap.h"
#include "RenderEnvironment.h"

namespace FS
{

/// 木を幹と葉のメッシュごとにまとめ、GPUのカリングを通ったものだけを描く
class TreeRenderer
{
public:
    void Initialize(const RenderEnvironment& env);
    void BeginFrame();

    void Submit(
        const WorldTransform& worldTransform,
        const ModelData& modelData,
        const TreeMaterialHandle& treeMaterial
    );

    /// 同じメッシュとマテリアルをまとめて、インスタンス描画のバッチにする
    void PrepareBatches();

    void Draw(const RenderEnvironment& env, ShadowMap* shadowMap, uint32_t windMapSrvIndex);
    void DrawShadow(const RenderEnvironment& env, uint32_t cascadeIndex, uint32_t windMapSrvIndex);

    void Reset()
    {
        submissions_.clear();
        batches_.clear();
        meshCache_.clear(); 
        currentInstanceLocation_ = 0;
    }

    void SetCullingParameters(float maxDrawDistance, float treeHeight, float treeRadius);
    uint32_t GetCount() const { return static_cast<uint32_t>(submissions_.size()); }
    uint32_t GetMaxCount() const { return kMaxInstances; }

    void SetCameraState(const Matrix4x4& view, const Matrix4x4& viewProjection)
    {
        viewMatrix_ = view;
        viewProjectionMatrix_ = viewProjection;
    }

private:
    struct InstanceBuffer
    {
        Microsoft::WRL::ComPtr<ID3D12Resource> resource;
        TreeInstanceData* mapped = nullptr;
        uint32_t srvIndex = 0;
    };

    struct TreeSubmission
    {
        const ModelData* modelData = nullptr;
        uint32_t meshIndex = 0;
        TreeMaterialHandle treeMaterial;

        /// 幹と葉でPSOが違う
        bool isLeaf = false;

        Matrix4x4 worldMatrix;
    };

    struct TreeBatch
    {
        const ModelData* modelData = nullptr;
        uint32_t meshIndex = 0;
        TreeMaterialHandle treeMaterial;
        bool isLeaf = false;

        uint32_t instanceCount = 0;
        uint32_t startInstanceLocation = 0;
    };

    struct ModelBatch
    {
        std::vector<Mesh> meshes;
    };

    /// ExecuteIndirectの引数を32バイトにそろえたもの
    struct AlignedDrawIndexedArguments
    {
        D3D12_DRAW_INDEXED_ARGUMENTS args;
        uint32_t padding[3];
    };

    const std::vector<Mesh>& GetOrCreateBatch(const ModelData& modelData);

private:
    static constexpr uint32_t kMaxInstances = 8000;
    static constexpr uint32_t kMaxBatches = 256;
    /// 今はCPUが毎フレームGPUを待つが、待たなくなっても使用中のバッファに書かないように分ける
    static constexpr uint32_t kFrameCount = 2;
    static constexpr uint32_t kMaxPasses = 5;

    std::vector<TreeSubmission> submissions_;
    std::vector<TreeBatch> batches_;
    std::map<const ModelData*, ModelBatch> meshCache_;

    GraphicsDevice* device_ = nullptr;
    uint32_t currentInstanceLocation_ = 0;

    Microsoft::WRL::ComPtr<ID3D12CommandSignature> commandSignature_;
    Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> cullingHeap_;

    /// CPUが毎フレーム書くバッファ
    struct FrameResource
    {
        Microsoft::WRL::ComPtr<ID3D12Resource> indirectArgsBuffer;
        Microsoft::WRL::ComPtr<ID3D12Resource> outputInstanceBuffer;
        Microsoft::WRL::ComPtr<ID3D12Resource> cullingDataBuffer;

        Microsoft::WRL::ComPtr<ID3D12Resource> indirectArgsUploadBuffer;
        AlignedDrawIndexedArguments* mappedIndirectArgs = nullptr;

        TreeCullingData* mappedCullingData = nullptr;
        uint32_t outputSrvIndex = 0;

        Microsoft::WRL::ComPtr<ID3D12Resource> inputInstanceBuffer;
        TreeInstanceData* mappedInputInstanceData = nullptr;
    };
    FrameResource frameResources_[kFrameCount];

    uint32_t currentFrameIndex_ = 0;
    uint32_t currentPassIndex_ = 0;

    float currentMaxDrawDistance_ = 1000.0f;
    float currentTreeHeight_ = 10.0f;
    float currentTreeRadius_ = 2.0f;

    Matrix4x4 viewMatrix_{};
    Matrix4x4 viewProjectionMatrix_{};
};

}