#pragma once

namespace FS
{

/// ルートシグネチャを名前で作り、使い回す
class RootSignatureManager
{
public:
    void Initialize(ID3D12Device* device);

    ID3D12RootSignature* GetRootSignature(const std::string& name);

private:
    /// 知らない名前ならFatalで止める
    Microsoft::WRL::ComPtr<ID3D12RootSignature> CreateRootSignature(const std::string& name);

    ID3D12Device* device_ = nullptr;

    std::unordered_map<std::string, Microsoft::WRL::ComPtr<ID3D12RootSignature>> rootSignatureCache_;
};

}
