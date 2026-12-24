#pragma once
#include "Mesh.h"
#include "RenderCommon.h"
#include "RenderEnvironment.h"

namespace FS
{

/// キューブマップの空を、カメラの回転だけで描く
class SkyboxRenderer
{
public:
    void Initialize(const RenderEnvironment& env);
    void BeginFrame();

    void Submit(const WorldTransform& worldTransform, uint32_t color, uint32_t cubeTextureSrvIndex);

    void Draw(const RenderEnvironment& env, const Matrix4x4& viewMatrix, const Matrix4x4& projectionMatrix);

private:
    Mesh skyboxMesh_;
    Microsoft::WRL::ComPtr<ID3D12Resource> skyboxWvpResource_;
    TransformationMatrix* mappedSkyboxWvp_ = nullptr;
    MaterialInstance skyboxMaterialHandle_;

    bool isSubmitted_ = false;
    WorldTransform currentTransform_;
    uint32_t currentColor_ = 0xFFFFFFFF;
    uint32_t currentTextureIndex_ = 0;
};

}
