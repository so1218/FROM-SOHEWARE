#pragma once

namespace FS
{

class SwapChain;
class RTVManager;
class OffscreenRTVManager;
class CommandManager;
class RenderContext;
class DSVManager;

class RenderCoordinator
{
public:
    // 初期化
    void Initialize(
        SwapChain* swapChainManager,
        RTVManager* rtvManager,
        OffscreenRTVManager* offscreenRenderTargetManager,
        CommandManager* commandManager,
        RenderContext* renderContext,
        DSVManager* dsvManager
    );

    // フレーム描画開始・終了
    void BeginFrame();
    void EndFrame();

    // オフスクリーン描画開始・終了
    void BeginOffscreenRender();
    void EndOffscreenRender();

    // オフスクリーンカラーリソース取得 
    ID3D12Resource* GetOffscreenColorResource() const { return offscreenTexColor_.Get(); }

    void TransitionDepthToShaderResource();
    void TransitionDepthToDepthWrite();

    // 深度の SRV は DSVManager::GetDSVTextureSRVIndex にこの番号を渡して取る
    uint32_t GetOffscreenDsvIndex() const { return offscreenDsvIndex_; }

private:
    // 外部依存オブジェクト
    SwapChain* swapChain_ = nullptr;
    RTVManager* rtvManager_ = nullptr;
    OffscreenRTVManager* offscreenRTVManager_ = nullptr;
    CommandManager* commandManager_ = nullptr;
    RenderContext* renderContext_ = nullptr;

    // オフスクリーンの深度
    D3D12_CPU_DESCRIPTOR_HANDLE offscreenDsvHandle_{};
    ID3D12Resource* offscreenDepthResource_ = nullptr;

    Microsoft::WRL::ComPtr<ID3D12Resource> offscreenTexColor_;
    Microsoft::WRL::ComPtr<ID3D12Resource> offscreenTexNormal_;

    D3D12_CPU_DESCRIPTOR_HANDLE offscreenRtvColor_;
    D3D12_CPU_DESCRIPTOR_HANDLE offscreenRtvNormal_;

    // 現在のオフスクリーンのリソースステートを追跡
    D3D12_RESOURCE_STATES currentOffscreenState_ = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;


    // DSVインデックスを保持
    uint32_t offscreenDsvIndex_ = 0;
};

}