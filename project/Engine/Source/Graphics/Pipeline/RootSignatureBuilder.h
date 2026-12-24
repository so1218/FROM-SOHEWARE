#pragma once

namespace FS
{

using Microsoft::WRL::ComPtr;

/// ルートパラメータと静的サンプラーを積んで、ルートシグネチャを作る
class RootSignatureBuilder
{
public:
    /// 異方性フィルタの最大の倍率
    static constexpr uint32_t kMaxAnisotropy = 16;

    RootSignatureBuilder() = default;
    ~RootSignatureBuilder() = default;

    // パラメータがdescriptorRangeStorage_の中を指すので、コピーもムーブもできない
    RootSignatureBuilder(const RootSignatureBuilder&) = delete;
    RootSignatureBuilder& operator=(const RootSignatureBuilder&) = delete;
    RootSignatureBuilder(RootSignatureBuilder&&) = delete;
    RootSignatureBuilder& operator=(RootSignatureBuilder&&) = delete;

    void AddCBV(uint32_t shaderRegister, D3D12_SHADER_VISIBILITY visibility, uint32_t registerSpace = 0);

    void AddSRV(uint32_t shaderRegister, D3D12_SHADER_VISIBILITY visibility, uint32_t registerSpace = 0);

    void AddUAV(uint32_t shaderRegister, D3D12_SHADER_VISIBILITY visibility, uint32_t registerSpace = 0);

    void AddConstants(uint32_t shaderRegister, uint32_t num32BitValues, D3D12_SHADER_VISIBILITY visibility, uint32_t registerSpace = 0);

    /// 範囲1つだけのディスクリプタテーブルを足す
    void AddDescriptorTableRange(
        D3D12_DESCRIPTOR_RANGE_TYPE type,
        uint32_t baseShaderRegister,
        uint32_t numDescriptors,
        D3D12_SHADER_VISIBILITY visibility,
        uint32_t registerSpace = 0);

    void AddDescriptorTable(const std::vector<D3D12_DESCRIPTOR_RANGE>& ranges, D3D12_SHADER_VISIBILITY visibility);

    /// 影の比較フィルターなら枠外を白に、ほかは透明の黒にする
    void AddStaticSampler(
        uint32_t shaderRegister,
        D3D12_FILTER filter,
        D3D12_TEXTURE_ADDRESS_MODE addressModeAll,
        D3D12_SHADER_VISIBILITY visibility = D3D12_SHADER_VISIBILITY_PIXEL,
        D3D12_COMPARISON_FUNC comparisonFunc = D3D12_COMPARISON_FUNC_NEVER,
        float maxLod = D3D12_FLOAT32_MAX);

    /// 作れなければログに出してnullptrを返す
    ComPtr<ID3D12RootSignature> Build(
        ID3D12Device* device,
        D3D12_ROOT_SIGNATURE_FLAGS flags,
        const std::string& nameForLogging = "");

private:
    std::vector<D3D12_ROOT_PARAMETER> parameters_;
    std::vector<D3D12_STATIC_SAMPLER_DESC> staticSamplers_;
    std::vector<std::vector<D3D12_DESCRIPTOR_RANGE>> descriptorRangeStorage_;
};

}
