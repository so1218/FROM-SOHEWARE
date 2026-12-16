#pragma once
#include "Mesh.h"
#include "RenderCommon.h"
#include "RenderEnvironment.h"

namespace FS
{

/// パーティクル1つの描画に要るもの
struct ParticleRequest 
{
    ParticleInstanceData data;
    BlendMode blendMode;
    uint32_t textureIndex;

    bool operator<(const ParticleRequest& other) const
    {
        // ブレンドモードだけで並び替える
        return blendMode < other.blendMode;
    }
};

/// パーティクルをブレンドの方法ごとにまとめて、インスタンス描画する
class ParticleRenderer
{
public:
    void Initialize(const RenderEnvironment& env);
    void BeginFrame();

    void Submit(const WorldTransform& worldTransform, uint32_t color, uint32_t textureIndex, float rotationZ,
        BlendMode blendMode, bool isBillboard, float intensity);

    void Draw(const RenderEnvironment& env);

    uint32_t GetLastFrameCount() const { return lastFrameCount_; }
    uint32_t GetMaxCount() const { return kMaxCount; }

private:
    std::string GetPSOName(BlendMode blendMode);

    static const int32_t kMaxCount = 3000;
    static constexpr int kFrameCount = 3;

    Mesh mesh_;
    Microsoft::WRL::ComPtr<ID3D12Resource> particleInstanceBuffer_[kFrameCount];
    ParticleInstanceData* mappedInstanceData_[kFrameCount] = {};
    int currentFrameIndex_ = 0;

    std::vector<ParticleRequest> requests_;

    uint32_t lastFrameCount_ = 0;
};

}