#pragma once
#include "PostEffectPass.h"
#include "PSOManager.h"

namespace FS
{

/// 明るい所を、縮小と拡大を繰り返してにじませる
class BloomPass : public PostEffectPass
{
public:
    void Initialize(Engine* engine, uint32_t width, uint32_t height, PSOManager* psoManager);

    void Execute(ID3D12GraphicsCommandList* commandList, const PostEffectContext& context,
        D3D12_GPU_DESCRIPTOR_HANDLE overrideInput) override;

    BloomSettings* GetSettings() { return &settings_; }

private:
    struct BloomMipLevel
    {
        uint32_t width;
        uint32_t height;

        Microsoft::WRL::ComPtr<ID3D12Resource> resource;
        D3D12_CPU_DESCRIPTOR_HANDLE rtvHandle{};
        uint32_t srvIndex = 0;

        D3D12_VIEWPORT viewport{};
        D3D12_RECT scissorRect{};

        Microsoft::WRL::ComPtr<ID3D12Resource> constantBuffer;
        BloomSettings* cbData = nullptr;
    };

    PSOManager* psoManager_ = nullptr;
    BloomSettings settings_{}; // 毎フレーム各段の定数バッファに写す

    std::vector<BloomMipLevel> mipChain_;
    static constexpr uint32_t kMaxMipLevels = 5;
};

}
