#pragma once

namespace FS
{

class SwapChain;
class RTVManager;
class OffscreenRTVManager;
class CommandManager;
class RenderContext;
class DSVManager;

/// 画面とオフスクリーンの描き先を用意し、描き終えたらGPUに送って表示する
class RenderCoordinator
{
public:
    void Initialize(
        SwapChain* swapChainManager,
        RTVManager* rtvManager,
        OffscreenRTVManager* offscreenRenderTargetManager,
        CommandManager* commandManager,
        RenderContext* renderContext,
        DSVManager* dsvManager
    );

    void BeginFrame();
    /// GPUが描き終わるまで待ってから戻る
    void EndFrame();

    /// カラーと法線の2枚と深度を描き先にしてクリアする
    void BeginOffscreenRender();
    void EndOffscreenRender();

    ID3D12Resource* GetOffscreenColorResource() const { return offscreenColorTexture_.Get(); }

    void TransitionDepthToShaderResource();
    void TransitionDepthToDepthWrite();

    /// 深度のSRVはDSVManager::GetDSVTextureSRVIndexにこの番号を渡して取る
    uint32_t GetOffscreenDsvIndex() const { return offscreenDsvIndex_; }

private:
    SwapChain* swapChain_ = nullptr;
    RTVManager* rtvManager_ = nullptr;
    OffscreenRTVManager* offscreenRTVManager_ = nullptr;
    CommandManager* commandManager_ = nullptr;
    RenderContext* renderContext_ = nullptr;

    // オフスクリーンの深度
    D3D12_CPU_DESCRIPTOR_HANDLE offscreenDsvHandle_{};
    ID3D12Resource* offscreenDepthResource_ = nullptr;

    Microsoft::WRL::ComPtr<ID3D12Resource> offscreenColorTexture_;
    Microsoft::WRL::ComPtr<ID3D12Resource> offscreenNormalTexture_;

    D3D12_CPU_DESCRIPTOR_HANDLE offscreenRtvColor_;
    D3D12_CPU_DESCRIPTOR_HANDLE offscreenRtvNormal_;

    /// カラーと法線のいまの状態
    D3D12_RESOURCE_STATES currentOffscreenState_ = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;

    uint32_t offscreenDsvIndex_ = 0;
};

}
