#include "pch.h"
#include "PlayerStamina.h"
#include "EditorGui.h"
#include "TimeManager.h"
#include "Engine.h"
#include "Camera.h"
#include "MathUtils.h"
#include "AudioPlayer.h"
#include "UISound.h"

using namespace FS;

PlayerStamina::PlayerStamina(Engine* engine)
{
    wheelBack_ = std::make_unique<Sprite>(engine);
    wheelFill_ = std::make_unique<Sprite>(engine);
    for (Sprite* wheel : { wheelBack_.get(), wheelFill_.get() })
    {
        wheel->SetTexture("ui_ring");
        wheel->SetScreenAnchor({ 0.0f, 0.0f });
        wheel->SetAnchorPoint({ 0.5f, 0.5f });
    }
    wheelBack_->SetLayerOrder(10);
    wheelFill_->SetLayerOrder(11);

    wheelFill_->SetDissolveTexture("ui_ring_mask");
    wheelFill_->SetEnableDissolve(true);
    wheelFill_->SetUVTransform({ .scale = { -1.0f, 1.0f, 1.0f }, .translation = { 1.0f, 0.0f, 0.0f } });
    SpriteMaterial* material = wheelFill_->GetMaterial();
    material->edgeWidth = 0.0f;
    material->edgeIntensity = 0.0f;
}

void PlayerStamina::BindProperties(PropertyBinder& binder)
{
    binder.Bind("Stamina_Max", &maxStamina_, 100.0f, 1.0f, 1.0f, 1000.0f);
    binder.Bind("Stamina_RegenPerSecond", &regenPerSecond_, 30.0f, 0.5f, 0.0f, 500.0f);
    binder.Bind("Stamina_RegenDelay", &regenDelay_, 0.8f, 0.01f, 0.0f, 5.0f);
    binder.Bind("Stamina_ExhaustedRecover", &exhaustedRecoverAmount_, 40.0f, 1.0f, 0.0f, 1000.0f);

    binder.BindColor("Stamina_GaugeColor", &gaugeColor_, { 0.95f, 0.78f, 0.25f, 0.95f });
    binder.Bind("Stamina_ExhaustedBlinkSpeed", &exhaustedBlinkSpeed_, 3.0f, 0.1f, 0.0f, 20.0f);
    binder.Bind("Stamina_ExhaustedBlinkMinAlpha", &exhaustedBlinkMinAlpha_, 0.35f, 0.01f, 0.0f, 1.0f);

    binder.Bind("Stamina_WheelHeight", &wheelHeight_, 1.3f, 0.05f, -5.0f, 10.0f);
    binder.Bind("Stamina_WheelScreenOffset", &wheelScreenOffset_, { 55.0f, 0.0f }, 1.0f, -500.0f, 500.0f);
    binder.Bind("Stamina_WheelSize", &wheelSize_, 44.0f, 0.5f, 4.0f, 300.0f);
    binder.BindColor("Stamina_WheelBackColor", &wheelBackColor_, { 0.0f, 0.0f, 0.0f, 0.45f });
    binder.BindColor("Stamina_WheelWarningColor", &wheelWarningColor_, { 0.95f, 0.2f, 0.15f, 0.95f });
    binder.Bind("Stamina_WheelHideDelay", &wheelHideDelay_, 0.6f, 0.05f, 0.0f, 10.0f);
    binder.Bind("Stamina_WheelFadeTime", &wheelFadeTime_, 0.25f, 0.01f, 0.01f, 5.0f);
    binder.Bind("Stamina_InsufficientDuration", &insufficientDuration_, 0.6f, 0.01f, 0.05f, 5.0f);
    binder.Bind("Stamina_InsufficientShakeDistance", &insufficientShakeDistance_, 5.0f, 0.5f, 0.0f, 50.0f);
    binder.Bind("Stamina_InsufficientShakeSpeed", &insufficientShakeSpeed_, 45.0f, 1.0f, 0.0f, 200.0f);

    Refill();
}

void PlayerStamina::Refill()
{
    currentStamina_ = maxStamina_;
    timeSinceUsed_ = 0.0f;
    isExhausted_ = false;
    exhaustedTime_ = 0.0f;
    // 満タンから始めるときは出さない
    timeSinceFull_ = wheelHideDelay_;
    wheelOpacity_ = 0.0f;
    insufficientTimer_ = 0.0f;
}

void PlayerStamina::DrawProperties(PropertyBinder& binder)
{
    ImGui::Text("現在: %.1f / %.1f %s", currentStamina_, maxStamina_, isExhausted_ ? "(息切れ)" : "");
    binder.Draw("Stamina_Max", "最大値");
    binder.Draw("Stamina_RegenPerSecond", "1 秒あたりの回復量");
    binder.Draw("Stamina_RegenDelay", "回復が始まるまでの時間 (秒)");
    binder.Draw("Stamina_ExhaustedRecover", "息切れから戻る量");
    binder.Draw("Stamina_GaugeColor", "ゲージの色");
    binder.Draw("Stamina_ExhaustedBlinkSpeed", "息切れ中の点滅の速さ (1 秒あたりの回数)");
    binder.Draw("Stamina_ExhaustedBlinkMinAlpha", "息切れ中に一番薄くなったときの濃さ");

    EditorGui::SubHeading("キャラクターの横の円いゲージ");
    binder.Draw("Stamina_WheelHeight", "足元からの高さ (m)");
    binder.Draw("Stamina_WheelScreenOffset", "画面上でずらす量");
    binder.Draw("Stamina_WheelSize", "大きさ");
    binder.Draw("Stamina_WheelBackColor", "背景の色");
    binder.Draw("Stamina_WheelWarningColor", "息切れと足りないときの色");
    binder.Draw("Stamina_WheelHideDelay", "満タンになってから消え始めるまで (秒)");
    binder.Draw("Stamina_WheelFadeTime", "出る・消えるのにかかる時間 (秒)");
    binder.Draw("Stamina_InsufficientDuration", "足りないときに知らせる長さ (秒)");
    binder.Draw("Stamina_InsufficientShakeDistance", "足りないときに揺らす幅");
    binder.Draw("Stamina_InsufficientShakeSpeed", "足りないときに揺らす速さ");
}

void PlayerStamina::Update()
{
    const float deltaTime = TimeManager::GetInstance().GetDeltaTime();
    timeSinceUsed_ += deltaTime;
    exhaustedTime_ = isExhausted_ ? exhaustedTime_ + deltaTime : 0.0f;

    if (timeSinceUsed_ >= regenDelay_)
    {
        currentStamina_ = std::min(currentStamina_ + regenPerSecond_ * deltaTime, maxStamina_);
    }

    if (isExhausted_ && currentStamina_ >= exhaustedRecoverAmount_)
    {
        isExhausted_ = false;
    }

    timeSinceFull_ = currentStamina_ >= maxStamina_ ? timeSinceFull_ + deltaTime : 0.0f;
    insufficientTimer_ = std::max(insufficientTimer_ - deltaTime, 0.0f);
    const bool isWheelShown = timeSinceFull_ < wheelHideDelay_ || insufficientTimer_ > 0.0f;
    const float fadeStep = deltaTime / std::max(wheelFadeTime_, 0.01f);
    wheelOpacity_ = std::clamp(wheelOpacity_ + (isWheelShown ? fadeStep : -fadeStep), 0.0f, 1.0f);
}

void PlayerStamina::Drain(float amountPerSecond)
{
    currentStamina_ -= amountPerSecond * TimeManager::GetInstance().GetDeltaTime();
    timeSinceUsed_ = 0.0f;
    if (currentStamina_ <= 0.0f)
    {
        currentStamina_ = 0.0f;
        isExhausted_ = true;
    }
}

void PlayerStamina::NotifyInsufficient()
{
    insufficientTimer_ = insufficientDuration_;

    AudioPlayer& audioPlayer = AudioPlayer::GetInstance();
    if (audioPlayer.HasSound("stamina_empty"))
    {
        audioPlayer.Play("stamina_empty", 0.6f);
    }
    else
    {
        UISound::PlayCancel();
    }
}

void PlayerStamina::DrawWheel(const Camera* camera, const Vector3& footPosition)
{
    if (!camera || wheelOpacity_ <= 0.0f)
    {
        return;
    }

    const Vector3 anchorPosition(footPosition.x, footPosition.y + wheelHeight_, footPosition.z);
    Vector2 center = Math::WorldToScreen(anchorPosition, camera->GetViewProjectionMatrix(), Engine::GetUIWidth(), Engine::GetUIHeight());
    // カメラの後ろにあるときは、とても遠い値が返る
    if (center.x < -1000.0f)
    {
        return;
    }
    center.x += wheelScreenOffset_.x;
    center.y += wheelScreenOffset_.y;

    // 足りなかった直後は、横に揺らしながら弱めていく
    const bool isWarning = insufficientTimer_ > 0.0f;
    if (isWarning)
    {
        const float strength = insufficientTimer_ / std::max(insufficientDuration_, 0.01f);
        center.x += std::sin(insufficientTimer_ * insufficientShakeSpeed_) * insufficientShakeDistance_ * strength;
    }

    Vector4 backColor = wheelBackColor_;
    backColor.w *= wheelOpacity_;
    wheelBack_->SetPosition(center);
    wheelBack_->SetSize({ wheelSize_, wheelSize_ });
    wheelBack_->SetColor(backColor);
    wheelBack_->Draw();

    Vector4 fillColor = (isExhausted_ || isWarning) ? wheelWarningColor_ : gaugeColor_;
    if (isExhausted_ || isWarning)
    {
        const float wave = 0.5f + 0.5f * std::cos(exhaustedTime_ * exhaustedBlinkSpeed_ * 2.0f * std::numbers::pi_v<float>);
        const float blink = isWarning ? (std::sin(insufficientTimer_ * insufficientShakeSpeed_ * 0.5f) > 0.0f ? 1.0f : exhaustedBlinkMinAlpha_) : wave;
        fillColor.w *= exhaustedBlinkMinAlpha_ + (1.0f - exhaustedBlinkMinAlpha_) * blink;
    }
    fillColor.w *= wheelOpacity_;

    const float staminaRatio = maxStamina_ > 0.0f ? std::clamp(currentStamina_ / maxStamina_, 0.0f, 1.0f) : 0.0f;
    if (staminaRatio <= 0.0f)
    {
        return;
    }
    wheelFill_->GetMaterial()->dissolveThreshold = 1.0f - staminaRatio;
    wheelFill_->SetPosition(center);
    wheelFill_->SetSize({ wheelSize_, wheelSize_ });
    wheelFill_->SetColor(fillColor);
    wheelFill_->Draw();
}

bool PlayerStamina::TryConsume(float amount)
{
    if (currentStamina_ < amount)
    {
        return false;
    }

    currentStamina_ -= amount;
    timeSinceUsed_ = 0.0f;
    if (currentStamina_ <= 0.0f)
    {
        isExhausted_ = true;
    }
    return true;
}
