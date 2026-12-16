#pragma once
#include "PropertyBinder.h"
#include "Sprite.h"

namespace FS
{
class Camera;
}

/// ダッシュと回避とジャンプに使うスタミナを持ち、キャラクターの横に円いゲージを出す
class PlayerStamina
{
public:
    PlayerStamina(FS::Engine* engine);

    void BindProperties(FS::PropertyBinder& binder);
    void DrawProperties(FS::PropertyBinder& binder);

    void Update();
    /// キャラクターの横に円いゲージを出す
    void DrawWheel(const FS::Camera* camera, const FS::Vector3& footPosition);
    /// 回避しようとしたのに足りなかったことを知らせる
    void NotifyInsufficient();

    /// 足りていればamountだけ減らしてtrueを返す
    bool TryConsume(float amount);
    void Refill();
    /// 1秒あたりamountPerSecondの割合で減らす
    void Drain(float amountPerSecond);

    /// 使い切ってから一定量まで戻るまでの間
    bool IsExhausted() const { return isExhausted_; }
    float GetCurrent() const { return currentStamina_; }

private:
    float maxStamina_ = 100.0f;
    float regenPerSecond_ = 30.0f;
    float regenDelay_ = 0.8f;
    float exhaustedRecoverAmount_ = 40.0f;

    float currentStamina_ = 100.0f;
    float timeSinceUsed_ = 0.0f;
    bool isExhausted_ = false;
    /// 息切れしてからの時間
    float exhaustedTime_ = 0.0f;

    FS::Vector4 gaugeColor_ = { 0.95f, 0.78f, 0.25f, 0.95f };
    // 息切れ中の点滅
    float exhaustedBlinkSpeed_ = 3.0f;
    float exhaustedBlinkMinAlpha_ = 0.35f;

    /// キャラクターの横の円いゲージ
    std::unique_ptr<FS::Sprite> wheelBack_;
    std::unique_ptr<FS::Sprite> wheelFill_;
    /// 足元からの高さ
    float wheelHeight_ = 1.3f;
    FS::Vector2 wheelScreenOffset_ = { 55.0f, 0.0f };
    float wheelSize_ = 44.0f;
    FS::Vector4 wheelBackColor_ = { 0.0f, 0.0f, 0.0f, 0.45f };
    FS::Vector4 wheelWarningColor_ = { 0.95f, 0.2f, 0.15f, 0.95f };
    /// 満タンに戻ってから消え始めるまでの秒数
    float wheelHideDelay_ = 0.6f;
    float wheelFadeTime_ = 0.25f;
    float wheelOpacity_ = 0.0f;
    float timeSinceFull_ = 0.0f;
    // 足りなかったときの知らせ
    float insufficientDuration_ = 0.6f;
    float insufficientShakeDistance_ = 5.0f;
    float insufficientShakeSpeed_ = 45.0f;
    float insufficientTimer_ = 0.0f;
};
