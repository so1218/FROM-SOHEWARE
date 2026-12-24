#pragma once
#include "PostEffectPass.h"
#include "PSOManager.h"

namespace FS
{

/// シーンに、ブルームとDoFと霧とSSAOを合わせる
class FinalCompositePass : public PostEffectPass
{
public:
    void Initialize(
        Engine* engine,
        uint32_t width,
        uint32_t height,
        PSOManager* psoManager,
        ShaderDescriptorHeap* shaderDescriptorHeap
    );

    /// 毎フレーム、渡した順にこのパスのヒープへ写すので、シェーダーのレジスターの順と合わせる
    void SetupInputViews(
        ID3D12Device* device,
        D3D12_CPU_DESCRIPTOR_HANDLE sceneCPU,
        D3D12_CPU_DESCRIPTOR_HANDLE bloomCPU,
        D3D12_CPU_DESCRIPTOR_HANDLE dofCPU,
        D3D12_CPU_DESCRIPTOR_HANDLE depthCPU,
        D3D12_CPU_DESCRIPTOR_HANDLE volumetricFogSRV,
        D3D12_CPU_DESCRIPTOR_HANDLE ssaoSRV
    );

    void Execute(ID3D12GraphicsCommandList* commandList, const PostEffectContext& context,
        D3D12_GPU_DESCRIPTOR_HANDLE overrideInput = { 0 }) override;

    FinalCompositeSettings* GetSettings() const { return cbData_; }

private:
    Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> passHeap_;

    Microsoft::WRL::ComPtr<ID3D12Resource> constantBuffer_;
    FinalCompositeSettings* cbData_ = nullptr;

    PSOManager* psoManager_ = nullptr;
    ShaderDescriptorHeap* shaderDescriptorHeap_ = nullptr;
};

}
