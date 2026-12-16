#pragma once
#include "Structures.h"
#include "WorldTransform.h"
#include "MathUtils.h"

namespace FS
{

class PropertyBinder;

/// 位置と回転、視野角を持ち、描画に使うビュー行列と射影行列を作る
class Camera
{
public:
    Camera() { Initialize(); }

    void Initialize();

    void BindProperties(PropertyBinder& binder, const std::string& prefix = "Camera");
    void DebugGui(PropertyBinder& binder);

    /// 書き換えると行列が古いまま残るので、読むだけにする
    const WorldTransform& GetWorldTransform() const { return worldTransform_; }

    void SetWorldTransform(const WorldTransform& worldTransform)
    {
        worldTransform_ = worldTransform;
        UpdateViewProjectionMatrix();
    }

    Vector3 GetTranslation() const { return worldTransform_.translation_; }

    void SetTranslation(const Vector3& translation)
    {
        worldTransform_.translation_ = translation;
        UpdateViewProjectionMatrix();
    }

    Quaternion GetRotation() const { return worldTransform_.rotation_; }

    void SetRotation(const Quaternion& rotation)
    {
        worldTransform_.SetRotation(rotation);
        UpdateViewProjectionMatrix();
    }

    Vector3 GetWorldRotationEuler() const { return worldTransform_.GetRotationEuler(); }

    /// 縦の視野角(ラジアン)
    float GetFov() const { return fovY_; }
    void SetFov(float fovY)
    {
        fovY_ = fovY;
        UpdateViewProjectionMatrix();
    }

    float GetAspectRatio() const { return aspectRatio_; }
    void SetAspectRatio(float aspectRatio)
    {
        aspectRatio_ = aspectRatio;
        UpdateViewProjectionMatrix();
    }

    float GetNearClip() const { return nearClip_; }
    void SetNearClip(float nearClip)
    {
        nearClip_ = nearClip;
        UpdateViewProjectionMatrix();
    }

    float GetFarClip() const { return farClip_; }
    void SetFarClip(float farClip)
    {
        farClip_ = farClip;
        UpdateViewProjectionMatrix();
    }

    const Matrix4x4& GetViewMatrix() const { return viewMatrix_; }
    const Matrix4x4& GetProjectionMatrix() const { return projectionMatrix_; }
    const Matrix4x4& GetViewProjectionMatrix() const { return viewProjectionMatrix_; }

    /// Setの付く関数が中で呼ぶので、ふつうは自分で呼ばなくてよい
    void UpdateViewProjectionMatrix()
    {
        viewMatrix_ = Matrix4x4::Inverse(worldTransform_.GetWorldMatrix());
        projectionMatrix_ = Matrix4x4::MakePerspectiveFov(fovY_, aspectRatio_, nearClip_, farClip_);
        viewProjectionMatrix_ = viewMatrix_ * projectionMatrix_;
    }

private:
    WorldTransform worldTransform_;
    std::string prefix_ = "Camera";

    float fovY_ = 0.45f;
    float aspectRatio_ = 16.0f / 9.0f;
    float nearClip_ = 0.1f;
    float farClip_ = 500.0f;

    Matrix4x4 viewMatrix_;
    Matrix4x4 projectionMatrix_;
    Matrix4x4 viewProjectionMatrix_;
};

}
