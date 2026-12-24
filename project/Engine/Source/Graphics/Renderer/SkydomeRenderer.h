#pragma once
#include "Mesh.h"
#include "RenderCommon.h"
#include "RenderEnvironment.h"

namespace FS
{

/// 時刻と天候に合わせた空を描く
class SkydomeRenderer
{
public:
    void Initialize(const RenderEnvironment& env);
    void BeginFrame();
    void Submit(uint32_t cloudNoiseSrvIndex, const AtmosphereSkyData& atmosphereSkyData);
    void Draw(const RenderEnvironment& env, const Matrix4x4& viewMatrix, const Matrix4x4& projectionMatrix);
private:
    static constexpr int kFrameCount = 3;
    int currentFrameIndex_ = 0;
    Mesh skydomeMesh_;
    Microsoft::WRL::ComPtr<ID3D12Resource> wvpResource_[kFrameCount];
    TransformationMatrix* mappedWvp_[kFrameCount] = {};
    Microsoft::WRL::ComPtr<ID3D12Resource> atmosphereSkyResource_[kFrameCount];
    AtmosphereSkyData* mappedAtmosphereSky_[kFrameCount] = {};
    bool isSubmitted_ = false;
    uint32_t cloudTextureIndex_ = 0;
    AtmosphereSkyData currentAtmosphereSkyData_;
};

}
