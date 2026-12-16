#include "pch.h"
#include "SwapChain.h"

namespace FS
{

void SwapChain::Initialize(
    HWND hwnd,
    ID3D12CommandQueue* commandQueue,
    uint32_t width,
    uint32_t height,
    Microsoft::WRL::ComPtr <IDXGIFactory7> dxgiFactory)
{
    swapChainDesc_.Width = width;
    swapChainDesc_.Height = height;
    swapChainDesc_.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    swapChainDesc_.SampleDesc.Count = 1;
    swapChainDesc_.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    swapChainDesc_.BufferCount = kBufferCount;
    swapChainDesc_.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    HRESULT hr = dxgiFactory->CreateSwapChainForHwnd(
        commandQueue,
        hwnd,
        &swapChainDesc_,
        nullptr,
        nullptr,
        reinterpret_cast<IDXGISwapChain1**>(dxgiSwapChain_.GetAddressOf())
    );
    assert(SUCCEEDED(hr));

    // Alt+EnterでDXGIが勝手に排他フルスクリーンへ切り替えないようにする
    dxgiFactory->MakeWindowAssociation(hwnd, DXGI_MWA_NO_ALT_ENTER);
}

void SwapChain::Present()
{
    dxgiSwapChain_->Present(syncInterval_, 0);
}

}