#pragma once
#include "IPostEffect.h"
#include "PSOManager.h"

namespace FS
{

class BilateralBlurPass : public IPostEffect
{
public:
    void Initialize(Engine* engine, uint32_t width, uint32_t height, PSOManager* psoManager);

    /// IPostEffectの純粋仮想関数
    void Execute(ID3D12GraphicsCommandList* cmdList, const PostEffectContext& context,
        D3D12_GPU_DESCRIPTOR_HANDLE overrideInput) override;

    BilateralBlurSettings* GetSettings() { return settingsData_; }

    /// 中間バッファのSRVを解放するためのデストラクタ
    ~BilateralBlurPass() override;

private:
    PSOManager* psoManager_ = nullptr;

    /// 横パス用と縦パス用の定数バッファ
    Microsoft::WRL::ComPtr<ID3D12Resource> constantBufferBlurX_;
    Microsoft::WRL::ComPtr<ID3D12Resource> constantBufferBlurY_;
    BilateralBlurSettings* cbDataBlurX_ = nullptr;
    BilateralBlurSettings* cbDataBlurY_ = nullptr;

    BilateralBlurSettings settingsDataTemp_;
    BilateralBlurSettings* settingsData_ = &settingsDataTemp_;

    /// 中間バッファ（横ブラー結果を一時保存するため）
    Microsoft::WRL::ComPtr<ID3D12Resource> intermediateResource_;
    D3D12_CPU_DESCRIPTOR_HANDLE intermediateRTV_;
    uint32_t intermediateSRVIndex_ = 0;
};

}