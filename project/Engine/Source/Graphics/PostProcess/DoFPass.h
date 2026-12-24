#pragma once
#include "PostEffectPass.h"
#include "PSOManager.h"

namespace FS
{

/// ピントから外れた所をぼかす
class DoFPass : public PostEffectPass
{
public:
    void Initialize(Engine* engine, uint32_t width, uint32_t height, PSOManager* psoManager);

    void Execute(ID3D12GraphicsCommandList* commandList, const PostEffectContext& context,
        D3D12_GPU_DESCRIPTOR_HANDLE overrideInput = { 0 }) override;

    DoFSettings* GetSettings() const { return cbData_; }

private:
    Microsoft::WRL::ComPtr<ID3D12Resource> constantBuffer_;
    DoFSettings* cbData_ = nullptr;

    PSOManager* psoManager_ = nullptr;
};

}
