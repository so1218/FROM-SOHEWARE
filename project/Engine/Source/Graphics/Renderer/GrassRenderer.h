#pragma once
#include "Mesh.h"
#include "RenderCommon.h"
#include "ShadowMap.h"
#include "RenderEnvironment.h"

namespace FS
{

/// 草をGPUで生やし、GPUのカリングを通ったものだけを描く
class GrassRenderer
{
public:
    void Initialize(const RenderEnvironment& env);
    void BeginFrame();

    /// ハイトマップと密度マップから、GPUで草を生やす
    void GenerateGrass(
        const RenderEnvironment& env,
        const GrassGenerationData& genData,
        uint32_t heightMapSrvHandle,
        uint32_t densityMapSrvHandle,
        D3D12_GPU_VIRTUAL_ADDRESS terrainSettingsAddress);

    void Draw(
        const RenderEnvironment& env,
        uint32_t windMapTextureHandle,
        ShadowMap* shadowMap,
        const GrassMaterialData& materialData,
        const GrassCullingData& cullingData,
        D3D12_GPU_VIRTUAL_ADDRESS interactionCBAddress,  
        D3D12_GPU_DESCRIPTOR_HANDLE interactionSrvHandle,
        D3D12_GPU_VIRTUAL_ADDRESS fireCBAddress,
        D3D12_GPU_DESCRIPTOR_HANDLE fireSrvHandle);

    /// 草の数を0にして、描かないようにする
    void Reset() { totalGeneratedCount_ = 0; }

private:
    /// ステージを切り替えるたびにInitializeし直すので、前のディスクリプタを返す
    void ReleaseDescriptors(const RenderEnvironment& env);

    static const int32_t kMaxInstances = 2000000;
    /// 今はCPUが毎フレームGPUを待つが、待たなくなっても使用中のバッファに書かないように分ける
    static constexpr int kFrameCount = 3;

    Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> cullingHeap_;
    Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> generationHeap_;

    /// 生やした全部の草
    Microsoft::WRL::ComPtr<ID3D12Resource> generatedGrassBuffer_;

    /// カリングを通った草
    Microsoft::WRL::ComPtr<ID3D12Resource> outputInstanceBuffer_[kFrameCount];

    /// カリングのCSが数を足していく、ExecuteIndirectの引数
    Microsoft::WRL::ComPtr<ID3D12Resource> indirectArgsBuffer_[kFrameCount];

    /// 引数を0に戻すときの写し元
    Microsoft::WRL::ComPtr<ID3D12Resource> indirectArgsUploadBuffer_;

    Microsoft::WRL::ComPtr<ID3D12Resource> generationDataResource_;
    Microsoft::WRL::ComPtr<ID3D12Resource> materialResource_[kFrameCount];
    Microsoft::WRL::ComPtr<ID3D12Resource> cullingDataResource_[kFrameCount];

    GrassGenerationData* mappedGenData_ = nullptr;
    GrassMaterialData* mappedMaterial_[kFrameCount] = {};
    GrassCullingData* mappedCullingData_[kFrameCount] = {};

    /// 0は確保していない印で、0番はImGuiの枠なので返しても何もしない
    uint32_t generatedSrvIndex_ = 0;
    uint32_t generatedUavIndex_ = 0;
    uint32_t outputUavIndex_[kFrameCount] = {};
    uint32_t outputSrvIndex_[kFrameCount] = {};
    uint32_t indirectUavIndex_[kFrameCount] = {};

    Microsoft::WRL::ComPtr<ID3D12CommandSignature> commandSignature_;

    int currentFrameIndex_ = 0;
    uint32_t totalGeneratedCount_ = 0; // GPU側で生成された草の総数
};

}