#pragma once

namespace FS
{

class Engine;

struct GeneratedTextureData
{
    Microsoft::WRL::ComPtr<ID3D12Resource> resource;
    uint32_t srvIndex = 0;
};

/// コンピュートシェーダーでノイズのテクスチャを作る
class NoiseTextureGenerator
{
public:
    void Initialize(Engine* engine);

    /// cmdListに積むだけなので、実行されるまで中身は空
    GeneratedTextureData Generate3DPerlinNoise(
        ID3D12GraphicsCommandList* commandList,
        uint32_t width, uint32_t height, uint32_t depth);

private:
    Engine* engine_ = nullptr;
};

}
