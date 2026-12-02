#pragma once

namespace FS
{

class GraphicsDevice
{
public:
    void Initialize();

    // ゲッター
    ID3D12Device* GetDevice() const { return device_.Get(); }
    IDXGIFactory7* GetDXGIFactory() const { return dxgiFactory_.Get(); }

private:
    void CreateFactory();
    void SelectAdapter();
    void CreateDevice();
    // デバッグレイヤーのメッセージで止める重さと、出さないメッセージを決める
    void ConfigureInfoQueue();

    // DXリソース
    Microsoft::WRL::ComPtr<IDXGIFactory7> dxgiFactory_ = nullptr;
    Microsoft::WRL::ComPtr<IDXGIAdapter4> useAdapter_ = nullptr;
    Microsoft::WRL::ComPtr<ID3D12Device> device_ = nullptr;
    Microsoft::WRL::ComPtr<ID3D12InfoQueue> infoQueue_ = nullptr;
};

}
