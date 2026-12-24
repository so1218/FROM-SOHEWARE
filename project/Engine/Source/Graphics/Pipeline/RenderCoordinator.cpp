#include "pch.h"
#include "RenderCoordinator.h"
#include "DevError.h"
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
    swapChain_ = swapChainManager;
    rtvManager_ = rtvManager;
    offscreenRTVManager_ = offscreenRenderTargetManager;
    commandManager_ = commandManager;
    renderContext_ = renderContext;

    offscreenDsvIndex_ = dsvManager->CreateDepthStencilView(Engine::GetClientWidth(), Engine::GetClientHeight());

    offscreenDsvHandle_ = dsvManager->GetDSVHandle(offscreenDsvIndex_);
    offscreenDepthResource_ = dsvManager->GetResource(offscreenDsvIndex_);

    auto [texColor, rtvColor, srvColor, uavIndexColor] = offscreenRTVManager_->CreateOffscreenRenderTarget(
        Engine::GetClientWidth(), Engine::GetClientHeight(), offscreenRTVManager_->GetDefaultClearColor(), DXGI_FORMAT_R16G16B16A16_FLOAT);
    offscreenColorTexture_ = texColor;
    offscreenRtvColor_ = rtvColor;

    auto [texNormal, rtvNormal, srvNormal, uavIndexNormal] = offscreenRTVManager_->CreateOffscreenRenderTarget(
        Engine::GetClientWidth(), Engine::GetClientHeight(), Vector4(0, 0, 0, 0), DXGI_FORMAT_R16G16B16A16_FLOAT);
    offscreenNormalTexture_ = texNormal;
    offscreenRtvNormal_ = rtvNormal;
}

void RenderCoordinator::BeginFrame()
{
    uint32_t backBufferIndex = swapChain_->GetSwapChain()->GetCurrentBackBufferIndex();
    CD3DX12_RESOURCE_BARRIER barrier = CD3DX12_RESOURCE_BARRIER::Transition(
        rtvManager_->GetBackBuffer(backBufferIndex),
        D3D12_RESOURCE_STATE_PRESENT,
        D3D12_RESOURCE_STATE_RENDER_TARGET
    );
    commandManager_->GetCommandList()->ResourceBarrier(1, &barrier);

    const D3D12_CPU_DESCRIPTOR_HANDLE backBufferRTV = rtvManager_->GetBackBufferRTV(backBufferIndex);
    commandManager_->GetCommandList()->OMSetRenderTargets(1, &backBufferRTV, false, nullptr);

    float clearColor[] = { 0.0f, 0.0f, 0.0f, 1.0f };
    commandManager_->GetCommandList()->ClearRenderTargetView(backBufferRTV, clearColor, 0, nullptr);

    // このあと最終合成に描くので、ゲームの解像度のビューポートにしておく
    commandManager_->GetCommandList()->RSSetViewports(1, &renderContext_->GetViewport());
    commandManager_->GetCommandList()->RSSetScissorRects(1, &renderContext_->GetScissorRect());
}

void RenderCoordinator::EndFrame()
{
    uint32_t backBufferIndex = swapChain_->GetSwapChain()->GetCurrentBackBufferIndex();
    CD3DX12_RESOURCE_BARRIER barrier = CD3DX12_RESOURCE_BARRIER::Transition(
        rtvManager_->GetBackBuffer(backBufferIndex),
        D3D12_RESOURCE_STATE_RENDER_TARGET,
        D3D12_RESOURCE_STATE_PRESENT
    );
    commandManager_->GetCommandList()->ResourceBarrier(1, &barrier);

    HRESULT hr = commandManager_->GetCommandList()->Close();
    DevError::FatalIfFailed(hr, "Close");
    ID3D12CommandList* commandLists[] = { commandManager_->GetCommandList() };
    commandManager_->GetCommandQueue()->ExecuteCommandLists(1, commandLists);

    // GPUが描き終わるまで待つので、CPUとGPUの処理は重ならない
    const uint64_t fenceValue = commandManager_->Signal();
    swapChain_->Present();
    commandManager_->WaitForFenceValue(fenceValue);

    hr = commandManager_->GetCommandAllocator()->Reset();
    DevError::FatalIfFailed(hr, "Reset");
    hr = commandManager_->GetCommandList()->Reset(commandManager_->GetCommandAllocator(), nullptr);
    DevError::FatalIfFailed(hr, "Reset");
}

void RenderCoordinator::BeginOffscreenRender()
{
    auto* commandList = commandManager_->GetCommandList();

    D3D12_RESOURCE_BARRIER barriers[2];
    barriers[0] = CD3DX12_RESOURCE_BARRIER::Transition(offscreenColorTexture_.Get(), currentOffscreenState_, D3D12_RESOURCE_STATE_RENDER_TARGET);
    barriers[1] = CD3DX12_RESOURCE_BARRIER::Transition(offscreenNormalTexture_.Get(), currentOffscreenState_, D3D12_RESOURCE_STATE_RENDER_TARGET);
    commandList->ResourceBarrier(2, barriers);

    D3D12_CPU_DESCRIPTOR_HANDLE rtvHandles[2] = { offscreenRtvColor_, offscreenRtvNormal_ };
    commandList->OMSetRenderTargets(2, rtvHandles, FALSE, &offscreenDsvHandle_);

    Vector4 cc = offscreenRTVManager_->GetDefaultClearColor();
    float clearColorDefault[] = { cc.x, cc.y, cc.z, cc.w };
    float clearColorZero[] = { 0.0f, 0.0f, 0.0f, 0.0f };

    commandList->ClearRenderTargetView(offscreenRtvColor_, clearColorDefault, 0, nullptr);
    commandList->ClearRenderTargetView(offscreenRtvNormal_, clearColorZero, 0, nullptr);
    commandList->ClearDepthStencilView(offscreenDsvHandle_, D3D12_CLEAR_FLAG_DEPTH, 1.0f, 0, 0, nullptr);

    commandList->RSSetViewports(1, &renderContext_->GetViewport());
    commandList->RSSetScissorRects(1, &renderContext_->GetScissorRect());
}

void RenderCoordinator::EndOffscreenRender()
{
    D3D12_RESOURCE_BARRIER barriers[2];

    // ピクセルシェーダーからもコンピュートからも読めるようにする
    D3D12_RESOURCE_STATES readState = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;

    barriers[0] = CD3DX12_RESOURCE_BARRIER::Transition(offscreenColorTexture_.Get(), D3D12_RESOURCE_STATE_RENDER_TARGET, readState);
    barriers[1] = CD3DX12_RESOURCE_BARRIER::Transition(offscreenNormalTexture_.Get(), D3D12_RESOURCE_STATE_RENDER_TARGET, readState);

    commandManager_->GetCommandList()->ResourceBarrier(2, barriers);

    currentOffscreenState_ = readState;
}

void RenderCoordinator::TransitionDepthToShaderResource()
{
    auto* commandList = commandManager_->GetCommandList();
    D3D12_RESOURCE_BARRIER barrier = CD3DX12_RESOURCE_BARRIER::Transition(
        offscreenDepthResource_,
        D3D12_RESOURCE_STATE_DEPTH_WRITE,
        D3D12_RESOURCE_STATE_DEPTH_READ | D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE
    );
    commandList->ResourceBarrier(1, &barrier);
}

void RenderCoordinator::TransitionDepthToDepthWrite()
{
    auto* commandList = commandManager_->GetCommandList();
    D3D12_RESOURCE_BARRIER barrier = CD3DX12_RESOURCE_BARRIER::Transition(
        offscreenDepthResource_,
        D3D12_RESOURCE_STATE_DEPTH_READ | D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,
        D3D12_RESOURCE_STATE_DEPTH_WRITE
    );
    commandList->ResourceBarrier(1, &barrier);
}

}
