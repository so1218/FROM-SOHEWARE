#pragma once
#include "PostEffectPass.h"
#include "PSOManager.h"

namespace FS
{

/// しきい値より明るい所だけを取り出す
class BrightExtractPass : public PostEffectPass
{
    Microsoft::WRL::ComPtr<ID3D12Resource> constantBuffer_;
    BrightExtractSettings* cbData_ = nullptr;
    PSOManager* psoManager_ = nullptr;

public:
    void Initialize(Engine* engine, uint32_t width, uint32_t height, PSOManager* psoManager);

    void Execute(ID3D12GraphicsCommandList* commandList, const PostEffectContext& context,
        D3D12_GPU_DESCRIPTOR_HANDLE overrideInput = { 0 }) override;

    BrightExtractSettings* GetSettings() { return cbData_; }
};

}
