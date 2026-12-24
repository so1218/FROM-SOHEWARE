#pragma once
#include "Camera.h"

namespace FS
{

/// カメラの動かし方1つ分で、CameraManagerに渡して使う
class ICameraController
{
public:
    virtual ~ICameraController() = default;

    /// 毎フレームcameraの位置と向きを決める
    virtual void UpdateCamera(Camera* camera) = 0;

    virtual void DebugGui() {}

    virtual void Draw() {}

    /// 切り替えた直後やリスポーン時に、補間の途中の値を捨てて今の状態に合わせる
    virtual void Reset(Camera* camera) {}
};

}
