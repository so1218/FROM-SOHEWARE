#pragma once
#include "PostEffectContext.h"
#include "Structures.h"

namespace FS
{

class Engine;
class OffscreenRTVManager;

/// 1枚の出力テクスチャに描くポストエフェクトの土台
class PostEffectPass
{
protected:
    // 出力用レンダーターゲット
    Microsoft::WRL::ComPtr<ID3D12Resource> textureResource_;
    D3D12_CPU_DESCRIPTOR_HANDLE rtvHandle_;
    uint32_t srvIndex_ = 0;
    uint32_t uavIndex_ = 0; // isComputeで作ったときだけ使う

    D3D12_RESOURCE_STATES currentState_ = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;

    D3D12_VIEWPORT viewport_;
    D3D12_RECT scissorRect_;

    Engine* engine_ = nullptr;

public:
    virtual ~PostEffectPass();

    /// isComputeならUAVも作る
    void InitializeBase(
        Engine* engine,
        uint32_t width,
        uint32_t height,
        DXGI_FORMAT format = DXGI_FORMAT_R16G16B16A16_FLOAT,
        bool isCompute = false 
    );

    /// overrideInputはシーンの色のかわりの入力で、BloomPassとBilateralBlurPassしか見ない
    virtual void Execute(ID3D12GraphicsCommandList* commandList, const PostEffectContext& context, 
        D3D12_GPU_DESCRIPTOR_HANDLE overrideInput = { 0 }) = 0;

    D3D12_GPU_DESCRIPTOR_HANDLE GetSRVHandleGPU();
    uint32_t GetSRVIndex() const { return srvIndex_; }

    /// コンピュートで書く前に呼ぶ
    void PreCompute(ID3D12GraphicsCommandList* commandList) {
        auto barrier = CD3DX12_RESOURCE_BARRIER::Transition(
            textureResource_.Get(),
            D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,
            D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
        commandList->ResourceBarrier(1, &barrier);
    }

    /// コンピュートで書いたあとに呼ぶ
    void PostCompute(ID3D12GraphicsCommandList* commandList) {
        auto barrier = CD3DX12_RESOURCE_BARRIER::Transition(
            textureResource_.Get(),
            D3D12_RESOURCE_STATE_UNORDERED_ACCESS,
            D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
        commandList->ResourceBarrier(1, &barrier);
    }

    ID3D12Resource* GetResource() const { return textureResource_.Get(); }

protected:
    /// 出力を描き先にしてクリアする
    void PreDraw(ID3D12GraphicsCommandList* commandList);

    /// 出力をシェーダーで読める状態に戻す
    void PostDraw(ID3D12GraphicsCommandList* commandList);
};

}