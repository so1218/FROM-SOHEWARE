#pragma once
#include "Structures.h"

namespace FS
{

class ShaderDescriptorHeap;

/// ライトから見た深度をカスケードごとの層に描き、影に使う
class ShadowMap
{
public:

    static const uint32_t kNumCascades = MAX_CASCADE_COUNT;

    void Initialize(ID3D12Device* device, ShaderDescriptorHeap* shaderDescriptorHeap);

    D3D12_GPU_DESCRIPTOR_HANDLE GetSRVHandle() const;

    /// CopyDescriptorsSimpleのコピー元にするヒープの位置を返す
    D3D12_CPU_DESCRIPTOR_HANDLE GetCopySourceHandleCPU() const;

    D3D12_CPU_DESCRIPTOR_HANDLE GetDSVHandle(uint32_t cascadeIndex) const;

    uint32_t GetSRVIndex() const { return srvIndex_; }

    /// ふだんはシェーダーで読む状態に置き、描くあいだだけ深度を書く状態にする
    void TransitionToDepthWrite(ID3D12GraphicsCommandList* commandList);
    void TransitionToRead(ID3D12GraphicsCommandList* commandList);

    /// cascadeIndexの層を描き先にしてクリアする
    void BeginPass(ID3D12GraphicsCommandList* commandList, uint32_t cascadeIndex);

    ID3D12Resource* GetResource() const { return shadowResource_.Get(); }

private:
    Microsoft::WRL::ComPtr<ID3D12Resource> shadowResource_;
    Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> dsvHeap_;

    ShaderDescriptorHeap* shaderDescriptorHeap_ = nullptr;
    uint32_t srvIndex_ = 0;

    uint32_t width_ = 0;
    uint32_t height_ = 0;
    D3D12_VIEWPORT viewport_{};
    D3D12_RECT scissorRect_{};

    uint32_t dsvDescriptorSize_ = 0;
};

}
