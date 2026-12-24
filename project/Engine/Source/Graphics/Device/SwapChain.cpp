#include "pch.h"
#include "SwapChain.h"
#include "DevError.h"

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
    DevError::FatalIfFailed(hr, "CreateSwapChainForHwnd");

    // Alt+EnterでDXGIが勝手に排他フルスクリーンへ切り替えないようにする
    dxgiFactory->MakeWindowAssociation(hwnd, DXGI_MWA_NO_ALT_ENTER);
}

void SwapChain::Present()
{
    const HRESULT result = dxgiSwapChain_->Present(syncInterval_, 0);

    // ドライバーの更新やGPUの不具合でデバイスが外れたら、原因を出して終わる
    if (result == DXGI_ERROR_DEVICE_REMOVED || result == DXGI_ERROR_DEVICE_RESET)
    {
        HRESULT reason = result;
        // D3D12のスワップチェーンが持つのはコマンドキューなので、そこからデバイスを取る
        Microsoft::WRL::ComPtr<ID3D12CommandQueue> commandQueue;
        Microsoft::WRL::ComPtr<ID3D12Device> device;
        if (SUCCEEDED(dxgiSwapChain_->GetDevice(IID_PPV_ARGS(&commandQueue))) && SUCCEEDED(commandQueue->GetDevice(IID_PPV_ARGS(&device))))
        {
            reason = device->GetDeviceRemovedReason();
        }
        DevError::Fatal(std::format("GPUが使えなくなった (原因 0x{:08X})\nGPUのドライバーを新しくする。続くときはDebugで動かして、出力ウィンドウのエラーを見る", static_cast<uint32_t>(reason)));
    }
    DevError::FatalIfFailed(result, "Present");
}

}
