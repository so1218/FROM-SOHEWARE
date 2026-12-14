#pragma once
#include "Mesh.h"
#include "RenderCommon.h"
#include "ShadowMap.h"
#include "RenderEnvironment.h"

namespace FS
{

class GrassRenderer
{
public:
    void Initialize(const RenderEnvironment& env);
    void BeginFrame();

    /// GPU上でハイトマップ・密度マップから草を全自動生成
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

    /// 描画状態をクリア（草の数を0にする）
    void Reset() { totalGeneratedCount_ = 0; }

private:
    /// ステージを切り替えるたびに Initialize し直すので、前のディスクリプタを返す
    void ReleaseDescriptors(const RenderEnvironment& env);

    static const int32_t kMaxInstances = 2000000;
    static constexpr int kFrameCount = 3;

    Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> cullingHeap_;
    Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> generationHeap_;

    /// GenerationCSが生成した全草の基本バッファ (Default Heap)
    Microsoft::WRL::ComPtr<ID3D12Resource> generatedGrassBuffer_;

    /// CullingCSが生き残った草を書き込むバッファ (Default Heap)
    Microsoft::WRL::ComPtr<ID3D12Resource> outputInstanceBuffer_[kFrameCount];

    /// CullingCSがカウントアップするバッファ
    Microsoft::WRL::ComPtr<ID3D12Resource> indirectArgsBuffer_[kFrameCount];

    /// 間接描画引数を初期化するためのアップロードバッファ
    Microsoft::WRL::ComPtr<ID3D12Resource> indirectArgsUploadBuffer_;

    // 定数バッファ
    Microsoft::WRL::ComPtr<ID3D12Resource> generationDataResource_;
    Microsoft::WRL::ComPtr<ID3D12Resource> materialResource_[kFrameCount];
    Microsoft::WRL::ComPtr<ID3D12Resource> cullingDataResource_[kFrameCount];

    GrassGenerationData* mappedGenData_ = nullptr;
    GrassMaterialData* mappedMaterial_[kFrameCount] = {};
    GrassCullingData* mappedCullingData_[kFrameCount] = {};

    /// SRV/UAVインデックス
    /// 0 は確保していない印 (0 番は ImGui の予約で、解放しても何もしない)
    uint32_t generatedSrvIndex_ = 0;
    uint32_t generatedUavIndex_ = 0;
    uint32_t outputUavIndex_[kFrameCount] = {};
    uint32_t outputSrvIndex_[kFrameCount] = {};
    uint32_t indirectUavIndex_[kFrameCount] = {};

    /// 間接描画コマンドシグネチャ
    Microsoft::WRL::ComPtr<ID3D12CommandSignature> commandSignature_;

    int currentFrameIndex_ = 0;
    uint32_t totalGeneratedCount_ = 0; // GPU側で生成された草の総数
};

}