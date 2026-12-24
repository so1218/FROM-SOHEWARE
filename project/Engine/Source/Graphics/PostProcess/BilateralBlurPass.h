#pragma once
#include "PostEffectPass.h"
#include "PSOManager.h"

namespace FS
{

/// 深度と法線で縁を残しながら、横と縦の2回でぼかす
class BilateralBlurPass : public PostEffectPass
{
public:
    void Initialize(Engine* engine, uint32_t width, uint32_t height, PSOManager* psoManager);

    void Execute(ID3D12GraphicsCommandList* commandList, const PostEffectContext& context,
        D3D12_GPU_DESCRIPTOR_HANDLE overrideInput) override;

    BilateralBlurSettings* GetSettings() { return settingsData_; }

    ~BilateralBlurPass() override;

private:
    PSOManager* psoManager_ = nullptr;

    Microsoft::WRL::ComPtr<ID3D12Resource> constantBufferBlurX_;
    Microsoft::WRL::ComPtr<ID3D12Resource> constantBufferBlurY_;
    BilateralBlurSettings* cbDataBlurX_ = nullptr;
    BilateralBlurSettings* cbDataBlurY_ = nullptr;

    BilateralBlurSettings settingsDataTemp_;
    BilateralBlurSettings* settingsData_ = &settingsDataTemp_;

    /// 横にぼかした結果
    Microsoft::WRL::ComPtr<ID3D12Resource> intermediateResource_;
    D3D12_CPU_DESCRIPTOR_HANDLE intermediateRTV_;
    uint32_t intermediateSRVIndex_ = 0;
};

}
