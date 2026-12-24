#pragma once
#include "PropertyBinder.h"
#include "Sprite.h"

/// プレイヤーのHPを持ち、画面左下にゲージを出す
class PlayerHealth
{
public:
    PlayerHealth(FS::Engine* engine);

    void BindProperties(FS::PropertyBinder& binder);
    void DrawProperties(FS::PropertyBinder& binder);

    void Update();
    void DrawHUD();

    /// showFlashがfalseなら、画面全体を赤くする被弾の色を出さない
    void TakeDamage(int damage, bool showFlash = true);
    /// 燃えている間は、ゲージを赤く点滅させる
    void SetBurning(bool isBurning) { isBurning_ = isBurning; }
    void Refill();

    bool IsDead() const { return currentHP_ <= 0; }
    int GetCurrent() const { return currentHP_; }
private:
    int maxHP_ = 100;
    int currentHP_ = 100;

    // 画面左下のゲージ
    std::unique_ptr<FS::Sprite> gaugeBack_;
    std::unique_ptr<FS::Sprite> gaugeTrail_;
    std::unique_ptr<FS::Sprite> gaugeFill_;
    FS::Vector2 gaugeOffset_ = { 40.0f, -40.0f }; // 画面左下からのずれ
    FS::Vector2 gaugeSize_ = { 327.0f, 12.0f };
    FS::Vector4 gaugeColor_ = { 0.75f, 0.1f, 0.08f, 1.0f };

    /// ゲージを囲む擦れた真鍮の枠
    std::unique_ptr<FS::Sprite> gaugeFrame_;
    /// 画像に引いた枠の線に合わせた、ゲージから枠の外までの広さ
    FS::Vector2 framePadding_ = { 4.0f, 2.0f };
    FS::Vector4 frameColor_ = { 1.0f, 1.0f, 1.0f, 1.0f };

    /// 減った分を少し残してから縮める残像
    float trailRatio_ = 1.0f;
    float trailDelayTimer_ = 0.0f;
    float trailDelay_ = 0.4f;
    float trailShrinkSpeed_ = 8.0f;
    FS::Vector4 trailColor_ = { 1.0f, 0.92f, 0.85f, 0.9f };

    /// 被弾時にゲージを光らせて揺らす
    float hitReactTimer_ = 0.0f;
    float hitReactDuration_ = 0.2f;
    FS::Vector4 hitFlashColor_ = { 1.0f, 1.0f, 1.0f, 1.0f };
    float hitShakeAmount_ = 4.0f;
    float hitShakeSpeed_ = 70.0f;

    /// 被弾時に画面の縁を赤くする
    std::unique_ptr<FS::Sprite> damageFlash_;
    FS::Vector4 flashColor_ = { 0.8f, 0.0f, 0.0f, 0.6f };
    float flashDuration_ = 0.35f;
    float flashTimer_ = 0.0f;

    /// 燃えている間のゲージの点滅
    bool isBurning_ = false;
    float burnBlinkTime_ = 0.0f;
    FS::Vector4 burnBlinkColor_ = { 1.0f, 0.3f, 0.05f, 0.95f };
    float burnBlinkSpeed_ = 8.0f;
};
