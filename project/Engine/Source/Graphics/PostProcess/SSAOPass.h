#pragma once
#include "PostEffectPass.h"
#include "PSOManager.h"

namespace FS
{

/// 深度と法線から、物のかげで暗くなる所を求める
class SSAOPass : public PostEffectPass 
{
public:
    void Initialize(Engine* engine, uint32_t width, uint32_t height, PSOManager* psoManager);

    void Execute(ID3D12GraphicsCommandList* commandList, const PostEffectContext& context,
        D3D12_GPU_DESCRIPTOR_HANDLE overrideInput = { 0 }) override;

    SSAOSettings* GetSettings() { return cbData_; }

private:
    PSOManager* psoManager_ = nullptr;
    Microsoft::WRL::ComPtr<ID3D12Resource> constantBuffer_;
    SSAOSettings* cbData_ = nullptr;
};

}