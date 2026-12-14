#pragma once
#include "Camera.h"
#include "ICameraController.h"
#include "ShakeEffect.h"

namespace FS
{

/// Camera に ICameraController を 1 つつなぎ、差し替えることで動かし方を切り替える
class CameraManager
{
public:
    CameraManager(Camera* camera);

    /// controller は持たないので、使っている間は呼ぶ側で生かしておく
    /// Reset は呼ばないので、補間の途中の値を捨てたいときは自分で呼ぶ
    void ChangeController(ICameraController* newController);

    /// コントローラーでカメラを動かしてから、揺れを足す
    void Update();

    /// 位置を軸ごとに最大 intensity ずらし、duration 秒かけて 0 まで弱める
    void RequestShake(float duration, float intensity);
    void DebugGui();
    void Draw();

    Camera* GetMainCamera() const { return mainCamera_; }

private:
    Camera* mainCamera_ = nullptr;
    ICameraController* currentController_ = nullptr;

    ShakeEffect shake_;
};

}
