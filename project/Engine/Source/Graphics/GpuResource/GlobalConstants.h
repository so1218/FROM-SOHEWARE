#pragma once
#include "Structures.h"   

namespace FS
{

/// カメラとライトと時間を、全シェーダー共通の定数バッファに毎フレーム書く
class GlobalConstants
{
public:
    void Initialize(ID3D12Device* device);

    /// 前フレームの行列と位置を残してから、今フレームの値を書く
    void Update(
        const Matrix4x4& viewMatrix,
        const Matrix4x4& projectionMatrix,
        const Vector3& eyePosition,
        float nearClip,
        float farClip,
        const DirectionalLight& mainLight
    );
    /// カリングに使う視錐台とカメラの位置を、Updateで入れた今のカメラの値から差し替える
    void SetCullingView(const Matrix4x4& viewProjection, const Vector3& cameraPosition);

    ID3D12Resource* GetResource() { return constantBuffer_.Get(); }

private:
    Microsoft::WRL::ComPtr<ID3D12Resource> constantBuffer_;
    FrameData* frameData_ = nullptr;
};

}