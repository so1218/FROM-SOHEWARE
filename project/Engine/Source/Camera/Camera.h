#pragma once
#include "Structures.h"
#include "WorldTransform.h"
#include "MathUtils.h"

namespace FS
{

class PropertyBinder;

class Camera
{
public:
    Camera() { Initialize(); }

    void Initialize();

    // PropertyBinderへの登録
    void BindProperties(PropertyBinder& binder, const std::string& prefix = "Camera");
    void DebugGui(PropertyBinder& binder);

    // WorldTransform関連
    WorldTransform& GetWorldTransform() { return worldTransform_; }
    const WorldTransform& GetWorldTransform() const { return worldTransform_; }

    void SetWorldTransform(const WorldTransform& wt) {
        worldTransform_ = wt;
        UpdateViewProjectionMatrix();
    }

    Vector3 GetTranslation() const { return worldTransform_.translation_; }

    void SetTranslation(const Vector3& translation) {
        worldTransform_.translation_ = translation;
        UpdateViewProjectionMatrix();
    }

    Quaternion GetRotation() const { return worldTransform_.rotation_; }

    void SetRotation(const Quaternion& rotation) {
        worldTransform_.SetRotation(rotation);
        UpdateViewProjectionMatrix();
    }

    Vector3 GetWorldRotationEuler() const { return worldTransform_.GetRotationEuler(); }

    // カメラパラメータ
    float GetFov() const { return fovY_; }
    void SetFov(float fovY) {
        fovY_ = fovY;
        UpdateViewProjectionMatrix();
    }

    float GetAspectRatio() const { return aspectRatio_; }
    void SetAspectRatio(float aspectRatio) {
        aspectRatio_ = aspectRatio;
        UpdateViewProjectionMatrix();
    }

    float GetNearClip() const { return nearClip_; }
    void SetNearClip(float nearClip) {
        nearClip_ = nearClip;
        UpdateViewProjectionMatrix();
    }

    float GetFarClip() const { return farClip_; }
    void SetFarClip(float farClip) {
        farClip_ = farClip;
        UpdateViewProjectionMatrix();
    }

    // 行列取得
    const Matrix4x4& GetViewMatrix() const { return matView_; }
    const Matrix4x4& GetProjectionMatrix() const { return matProjection_; }
    const Matrix4x4& GetViewProjectionMatrix() const { return matViewProjection_; }

    // 位置・回転・視野角などから、3 つの行列をまとめて作り直す
    void UpdateViewProjectionMatrix() {
        matView_ = Matrix4x4::Inverse(worldTransform_.GetWorldMatrix());
        matProjection_ = Matrix4x4::MakePerspectiveFov(fovY_, aspectRatio_, nearClip_, farClip_);
        matViewProjection_ = matView_ * matProjection_;
    }

private:
    WorldTransform worldTransform_;
    std::string prefix_ = "Camera";

    float fovY_ = 0.45f;
    float aspectRatio_ = 16.0f / 9.0f;
    float nearClip_ = 0.1f;
    float farClip_ = 500.0f;

    Matrix4x4 matView_;
    Matrix4x4 matProjection_;
    Matrix4x4 matViewProjection_;
};

}
