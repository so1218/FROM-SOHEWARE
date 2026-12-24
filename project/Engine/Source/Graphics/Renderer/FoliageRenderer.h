#pragma once
#include "Mesh.h"
#include "RenderCommon.h"
#include "RenderEnvironment.h"
#include "ShadowMap.h"

namespace FS
{

/// 植物の種類1つ分の、メッシュとテクスチャと設定
struct FoliageTypeConfig
{
    const Mesh* mesh;
    uint32_t albedoSrvHandle;
    uint32_t densityMapSrvHandle;

    FoliageMaterialData material;
    FoliageGenerationData genData;
};

/// 種類ごとに植物をGPUで生やし、GPUのカリングを通ったものだけを描く
class FoliageRenderer
{
public:
    void Initialize(const RenderEnvironment& env, const std::vector<FoliageTypeConfig>& configs);
    void BeginFrame();

    void GenerateFoliage(
        const RenderEnvironment& env,
        uint32_t heightMapSrvHandle,
        D3D12_GPU_VIRTUAL_ADDRESS terrainSettingsAddress);

    void Draw(
        const RenderEnvironment& env,
        ShadowMap* shadowMap,
        const FoliageCullingData& cullingData,
        D3D12_GPU_VIRTUAL_ADDRESS interactionCBAddress,
        D3D12_GPU_DESCRIPTOR_HANDLE interactionSrvHandle);

    void UpdateConfigs(const std::vector<FoliageTypeConfig>& configs);

    void Reset()
    {
        isGenerated_ = false;
        types_.clear();
    }

private:
    /// ステージを切り替えるたびにInitializeし直すので、前のディスクリプタを返す
    void ReleaseDescriptors(const RenderEnvironment& env);

    static constexpr int32_t kMaxInstances = 200000;
    /// 今はCPUが毎フレームGPUを待つが、待たなくなっても使用中のバッファに書かないように分ける
    static constexpr int kFrameCount = 3;

    struct TypeResource
    {
        FoliageTypeConfig config;

        /// 生やしたもので、CSがAppendStructuredBufferとして積む
        Microsoft::WRL::ComPtr<ID3D12Resource> generatedBuffer;
        Microsoft::WRL::ComPtr<ID3D12Resource> appendCounterBuffer;
        uint32_t generatedSrvIndex = 0;
        uint32_t generatedUavIndex = 0;

        /// 生やした数を、カリングのCSが読むためのSRV
        uint32_t counterSrvIndex = 0;

        /// カリングを通ったものと、ExecuteIndirectの引数
        Microsoft::WRL::ComPtr<ID3D12Resource> outputInstanceBuffer[kFrameCount];
        Microsoft::WRL::ComPtr<ID3D12Resource> indirectArgsBuffer[kFrameCount];
        Microsoft::WRL::ComPtr<ID3D12Resource> indirectArgsUploadBuffer[kFrameCount];

        uint32_t outputUavIndex[kFrameCount] = {};
        uint32_t indirectUavIndex[kFrameCount] = {};
        D3D12_DRAW_INDEXED_ARGUMENTS* mappedArgs[kFrameCount] = {};

        Microsoft::WRL::ComPtr<ID3D12Resource> generationDataResource[kFrameCount];
        Microsoft::WRL::ComPtr<ID3D12Resource> materialResource[kFrameCount];
        FoliageGenerationData* mappedGenData[kFrameCount] = {};
        FoliageMaterialData* mappedMaterial[kFrameCount] = {};
    };

    std::vector<TypeResource> types_;

    Microsoft::WRL::ComPtr<ID3D12Resource> counterResetUploadBuffer_;

    /// 描くたびにディスクリプタを写さなくていいように、カリング用のヒープに前もって並べておく
    Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> cullingHeap_;
    Microsoft::WRL::ComPtr<ID3D12CommandSignature> commandSignature_;

    Microsoft::WRL::ComPtr<ID3D12Resource> cullingDataResource_[kFrameCount];
    FoliageCullingData* mappedCullingData_[kFrameCount] = {};

    int currentFrameIndex_ = 0;
    bool isGenerated_ = false;
};

}
