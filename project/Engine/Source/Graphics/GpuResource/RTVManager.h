#pragma once
#include "Vector.h"

namespace FS
{

class DescriptorHeapManager;
class SwapChain;
class SRVManager;
class Engine;

/// スワップチェーンの画面ごとにRTVを作って持つ
class RTVManager
{
public:
    ~RTVManager() { rtvDescriptorHeap_.Reset(); }

    void Initialize(ID3D12Device* device, IDXGISwapChain4* swapChain, DescriptorHeapManager* descriptorManager);

    D3D12_RENDER_TARGET_VIEW_DESC rtvDesc{};
    std::vector<D3D12_CPU_DESCRIPTOR_HANDLE> rtvHandles;
    Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> rtvDescriptorHeap_;
    std::vector<Microsoft::WRL::ComPtr<ID3D12Resource>> swapChainResources;
    uint32_t descriptorSizeRTV_;

    D3D12_CPU_DESCRIPTOR_HANDLE GetCurrentBackBufferRTVCPUHandle(SwapChain* swapChainManager);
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

    void Initialize(ID3D12Device* device, SRVManager* srvManager, DescriptorHeapManager* descriptorManager);

    /// テクスチャとRTVのハンドル、SRVとUAVの番号を返し、UAVを作らないときは番号が0
    std::tuple<Microsoft::WRL::ComPtr<ID3D12Resource>, D3D12_CPU_DESCRIPTOR_HANDLE, uint32_t, uint32_t>
        CreateOffscreenRenderTarget(uint32_t width, uint32_t height, Vector4 clearColor, DXGI_FORMAT format, bool enableUAV = false);

    ID3D12DescriptorHeap* GetRTVDescriptorHeap() const { return rtvDescriptorHeap_.Get(); }

    /// Initializeで決めた色で、CreateOffscreenRenderTargetに渡した色ではない
    Vector4 GetClearColor() const { return clearColor_; }

    /// 作った順の番号で、SRVの番号を返す
    uint32_t GetOffscreenSRVIndex(uint32_t index) const
    {
        assert(index < offscreenSrvIndices_.size());
        return offscreenSrvIndices_[index];
    }

    /// UAVを付けて作ったものだけを数えた順の番号で、UAVの番号を返す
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
    Vector4 clearColor_;
    SRVManager* srvManager_ = nullptr;

    std::vector<uint32_t> offscreenSrvIndices_;

    std::vector<uint32_t> offscreenUavIndices_;
};

}