#pragma once

namespace FS
{

class DescriptorHeapManager;
class ShaderDescriptorHeap;

/// 深度バッファを作り、そのDSVとSRVを持つ
class DSVManager
{
public:
    /// 作れる深度バッファの上限
    static constexpr uint32_t kMaxDSVCount = 8;

    void Initialize(ID3D12Device* device, DescriptorHeapManager* descriptorManager, ShaderDescriptorHeap* shaderDescriptorHeap);

    /// 深度バッファとDSVとSRVを作り、DSVの番号を返す
    uint32_t CreateDepthStencilView(uint32_t width, uint32_t height);

    D3D12_CPU_DESCRIPTOR_HANDLE GetDSVHandle(uint32_t dsvIndex) const;
    ID3D12Resource* GetResource(uint32_t dsvIndex) const;
    /// 範囲外のときは0を返す
    uint32_t GetDSVTextureSRVIndex(uint32_t dsvIndex) const;

private:
    ID3D12Device* device_ = nullptr;
    ShaderDescriptorHeap* shaderDescriptorHeap_ = nullptr;

    Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> dsvHeap_;
    uint32_t dsvDescriptorSize_ = 0;
    D3D12_CPU_DESCRIPTOR_HANDLE dsvHeapStart_{};

    uint32_t createdDSVCount_ = 0;

    std::vector<Microsoft::WRL::ComPtr<ID3D12Resource>> depthTextures_;

    std::vector<uint32_t> depthSrvIndices_;
};

}
