#pragma once
#include "Vector.h"

namespace FS
{

class DescriptorHeapManager;
class SwapChain;
class ShaderDescriptorHeap;
class Engine;

/// スワップチェーンの画面ごとにRTVを作って持つ
class RTVManager
{
public:
    ~RTVManager() { rtvDescriptorHeap_.Reset(); }

    void Initialize(ID3D12Device* device, IDXGISwapChain4* swapChain, DescriptorHeapManager* descriptorManager);

    D3D12_CPU_DESCRIPTOR_HANDLE GetCurrentBackBufferRTVCPUHandle(SwapChain* swapChainManager);
    ID3D12Resource* GetBackBuffer(uint32_t index) const { return swapChainResources_[index].Get(); }
    D3D12_CPU_DESCRIPTOR_HANDLE GetBackBufferRTV(uint32_t index) const { return rtvHandles_[index]; }
    const D3D12_RENDER_TARGET_VIEW_DESC& GetRTVDesc() const { return rtvDesc_; }

private:
    D3D12_RENDER_TARGET_VIEW_DESC rtvDesc_{};
    std::vector<D3D12_CPU_DESCRIPTOR_HANDLE> rtvHandles_;
    Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> rtvDescriptorHeap_;
    std::vector<Microsoft::WRL::ComPtr<ID3D12Resource>> swapChainResources_;
    uint32_t descriptorSize_ = 0;
};

enum class GBufferIndex : uint32_t
{
    Color = 0,
    Normal = 1,
};

/// 画面の外に描くテクスチャを作り、そのRTVとSRVとUAVを持つ
class OffscreenRTVManager
{
public:
    /// オフスクリーンに作れるRTVの上限
    static constexpr uint32_t kMaxRTVCount = 32;

    void Initialize(ID3D12Device* device, ShaderDescriptorHeap* shaderDescriptorHeap, DescriptorHeapManager* descriptorManager);

    /// テクスチャとRTVのハンドル、SRVとUAVの番号を返し、UAVを作らないときは番号が0
    std::tuple<Microsoft::WRL::ComPtr<ID3D12Resource>, D3D12_CPU_DESCRIPTOR_HANDLE, uint32_t, uint32_t>
        CreateOffscreenRenderTarget(uint32_t width, uint32_t height, Vector4 clearColor, DXGI_FORMAT format, bool enableUAV = false);

    ID3D12DescriptorHeap* GetRTVDescriptorHeap() const { return rtvDescriptorHeap_.Get(); }

    /// Initializeで決めた色で、CreateOffscreenRenderTargetに渡した色ではない
    Vector4 GetDefaultClearColor() const { return defaultClearColor_; }

    /// 作った順の番号で、SRVの番号を返す
    uint32_t GetOffscreenSRVIndex(uint32_t index) const
    {
        assert(index < offscreenSrvIndices_.size());
        return offscreenSrvIndices_[index];
    }

    /// 作った順の番号で、UAVを付けずに作ったものは0を返す
    uint32_t GetOffscreenUAVIndex(uint32_t index) const
    {
        assert(index < offscreenUavIndices_.size());
        return offscreenUavIndices_[index];
    }

private:
    ID3D12Device* device_ = nullptr;  

    Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> rtvDescriptorHeap_;
    uint32_t rtvDescriptorSize_ = 0;
    uint32_t createdRTVCount_ = 0;
    D3D12_CPU_DESCRIPTOR_HANDLE rtvHeapStart_;

    std::vector<D3D12_CPU_DESCRIPTOR_HANDLE> offscreenRTVHandles_;
    std::vector<Microsoft::WRL::ComPtr<ID3D12Resource>> offscreenTextures_;
    Vector4 defaultClearColor_;
    ShaderDescriptorHeap* shaderDescriptorHeap_ = nullptr;

    std::vector<uint32_t> offscreenSrvIndices_;

    std::vector<uint32_t> offscreenUavIndices_;
};

}