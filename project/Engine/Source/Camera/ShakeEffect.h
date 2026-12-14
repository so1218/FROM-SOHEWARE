#pragma once
#include "Vector3.h"

namespace FS
{

/// カメラの位置に足すランダムな揺れ
class ShakeEffect
{
public:
    void Start(float duration, float intensity);
    void Update();

    /// 今のフレームの揺れの量で、カメラの位置に足す
    const Vector3& GetOffset() const { return offset_; }

    bool IsActive() const { return isActive_; }

private:
    float duration_ = 0.0f;
    float timer_ = 0.0f;
    float intensity_ = 0.0f;
    bool isActive_ = false;
    Vector3 offset_ = { 0.0f, 0.0f, 0.0f };
};

}
