#include "pch.h"
#include "RenderCoordinator.h"
#include "SwapChain.h"
#include "RTVManager.h"
#include "CommandManager.h"
#include "RenderContext.h"
#include "DSVManager.h"
#include "Engine.h"

namespace FS
{

void RenderCoordinator::Initialize(
    SwapChain* swapChainManager,
    RTVManager* rtvManager,
    OffscreenRTVManager* offscreenRenderTargetManager,
    CommandManager* commandManager,
    RenderContext* renderContext,
    DSVManager* dsvManager
)
{
    // 各マネージャーとリソースのポインタを保持
    swapChain_ = swapChainManager;
    rtvManager_ = rtvManager;
    offscreenRTVManager_ = offscreenRenderTargetManager;
    commandManager_ = commandManager;
    renderContext_ = renderContext;

    // 深度ステンシルビューの作成
    offscreenDsvIndex_ = dsvManager->CreateDepthStencilView(Engine::GetClientWidth(), Engine::GetClientHeight());

    // ハンドルとリソースを取得して保持
    offscreenDsvHandle_ = dsvManager->GetDSVHandle(offscreenDsvIndex_);
    offscreenDepthResource_ = dsvManager->GetResource(offscreenDsvIndex_);

    // カラー用
    auto [texColor, rtvColor, srvColor, uavIndexColor] = offscreenRTVManager_->CreateOffscreenRenderTarget(
        Engine::GetClientWidth(), Engine::GetClientHeight(), offscreenRTVManager_->GetClearColor(), DXGI_FORMAT_R16G16B16A16_FLOAT);
    offscreenTexColor_ = texColor;
    offscreenRtvColor_ = rtvColor;

    // 法線用
    auto [texNormal, rtvNormal, srvNormal, uavIndexNormal] = offscreenRTVManager_->CreateOffscreenRenderTarget(
        Engine::GetClientWidth(), Engine::GetClientHeight(), Vector4(0, 0, 0, 0), DXGI_FORMAT_R16G16B16A16_FLOAT);
    offscreenTexNormal_ = texNormal;
    offscreenRtvNormal_ = rtvNormal;
}

void RenderCoordinator::BeginFrame()
{
    // バックバッファを取得し、描画可能状態に遷移
    uint32_t backBufferIndex = swapChain_->GetSwapChain()->GetCurrentBackBufferIndex();
    CD3DX12_RESOURCE_BARRIER barrier = CD3DX12_RESOURCE_BARRIER::Transition(
        rtvManager_->swapChainResources[backBufferIndex].Get(),
        D3D12_RESOURCE_STATE_PRESENT,
        D3D12_RESOURCE_STATE_RENDER_TARGET
    );
    commandManager_->GetCommandList()->ResourceBarrier(1, &barrier);

    // 描画先のRTVを設定
    commandManager_->GetCommandList()->OMSetRenderTargets(1, &rtvManager_->rtvHandles[backBufferIndex], false, nullptr);

    // レンダーターゲットをクリア
    float clearColor[] = { 0.0f, 0.0f, 0.0f, 1.0f };
    commandManager_->GetCommandList()->ClearRenderTargetView(rtvManager_->rtvHandles[backBufferIndex], clearColor, 0, nullptr);

    // このあと最終合成に描くので、ゲームの解像度のビューポートにしておく
    commandManager_->GetCommandList()->RSSetViewports(1, &renderContext_->GetViewport());
    commandManager_->GetCommandList()->RSSetScissorRects(1, &renderContext_->GetScissorRect());
}

void RenderCoordinator::EndFrame()
{
    // バックバッファをプレゼント状態に遷移
    uint32_t backBufferIndex = swapChain_->GetSwapChain()->GetCurrentBackBufferIndex();
    CD3DX12_RESOURCE_BARRIER barrier = CD3DX12_RESOURCE_BARRIER::Transition(
        rtvManager_->swapChainResources[backBufferIndex].Get(),
        D3D12_RESOURCE_STATE_RENDER_TARGET,
        D3D12_RESOURCE_STATE_PRESENT
    );
    commandManager_->GetCommandList()->ResourceBarrier(1, &barrier);

    // コマンドリストをクローズしてGPUに送信
    HRESULT hr = commandManager_->GetCommandList()->Close();
    assert(SUCCEEDED(hr));
    ID3D12CommandList* commandLists[] = { commandManager_->GetCommandList() };
    commandManager_->GetCommandQueue()->ExecuteCommandLists(1, commandLists);

    // フェンスでGPU完了を待つ
    const uint64_t fenceValue = commandManager_->Signal();
    swapChain_->Present();
    commandManager_->WaitForFenceValue(fenceValue);

    // 次フレーム用にコマンドアロケーターとリストをリセット
    hr = commandManager_->GetCommandAllocator()->Reset();
    assert(SUCCEEDED(hr));
    hr = commandManager_->GetCommandList()->Reset(commandManager_->GetCommandAllocator(), nullptr);
    assert(SUCCEEDED(hr));
}

void RenderCoordinator::BeginOffscreenRender()
{
    auto* cmdList = commandManager_->GetCommandList();

    D3D12_RESOURCE_BARRIER barriers[2];
    barriers[0] = CD3DX12_RESOURCE_BARRIER::Transition(offscreenTexColor_.Get(), currentOffscreenState_, D3D12_RESOURCE_STATE_RENDER_TARGET);
    barriers[1] = CD3DX12_RESOURCE_BARRIER::Transition(offscreenTexNormal_.Get(), currentOffscreenState_, D3D12_RESOURCE_STATE_RENDER_TARGET);
    cmdList->ResourceBarrier(2, barriers);

    // 2枚のRTVハンドルを配列にしてセット
    D3D12_CPU_DESCRIPTOR_HANDLE rtvHandles[2] = { offscreenRtvColor_, offscreenRtvNormal_ };
    cmdList->OMSetRenderTargets(2, rtvHandles, FALSE, &offscreenDsvHandle_);

    // それぞれをクリアする
    Vector4 cc = offscreenRTVManager_->GetClearColor();
    float clearColorDefault[] = { cc.x, cc.y, cc.z, cc.w };
    float clearColorZero[] = { 0.0f, 0.0f, 0.0f, 0.0f };    // 法線・材質用

    cmdList->ClearRenderTargetView(offscreenRtvColor_, clearColorDefault, 0, nullptr);
    cmdList->ClearRenderTargetView(offscreenRtvNormal_, clearColorZero, 0, nullptr);
    cmdList->ClearDepthStencilView(offscreenDsvHandle_, D3D12_CLEAR_FLAG_DEPTH, 1.0f, 0, 0, nullptr);

    // ビューポートとシザーを設定
    cmdList->RSSetViewports(1, &renderContext_->GetViewport());
    cmdList->RSSetScissorRects(1, &renderContext_->GetScissorRect());
}

void RenderCoordinator::EndOffscreenRender()
{
    D3D12_RESOURCE_BARRIER barriers[2];

    // 両方のシェーダーで読めるステートを定義
    D3D12_RESOURCE_STATES readState = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;

    barriers[0] = CD3DX12_RESOURCE_BARRIER::Transition(offscreenTexColor_.Get(), D3D12_RESOURCE_STATE_RENDER_TARGET, readState);
    barriers[1] = CD3DX12_RESOURCE_BARRIER::Transition(offscreenTexNormal_.Get(), D3D12_RESOURCE_STATE_RENDER_TARGET, readState);
    
    commandManager_->GetCommandList()->ResourceBarrier(2, barriers);

    // 次のフレームの BeginOffscreenRender のためにステートを更新
    currentOffscreenState_ = readState;
}

void RenderCoordinator::TransitionDepthToShaderResource()
{
    auto* cmdList = commandManager_->GetCommandList();
    D3D12_RESOURCE_BARRIER barrier = CD3DX12_RESOURCE_BARRIER::Transition(
        offscreenDepthResource_,
        D3D12_RESOURCE_STATE_DEPTH_WRITE,
        D3D12_RESOURCE_STATE_DEPTH_READ | D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE
    );
    cmdList->ResourceBarrier(1, &barrier);
}

void RenderCoordinator::TransitionDepthToDepthWrite()
{
    auto* cmdList = commandManager_->GetCommandList();
    D3D12_RESOURCE_BARRIER barrier = CD3DX12_RESOURCE_BARRIER::Transition(
        offscreenDepthResource_,
        D3D12_RESOURCE_STATE_DEPTH_READ | D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,
        D3D12_RESOURCE_STATE_DEPTH_WRITE
    );
    cmdList->ResourceBarrier(1, &barrier);
}

}
