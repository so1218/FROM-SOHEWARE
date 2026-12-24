#include "pch.h"
#include "PlayerHealth.h"
#include "TimeManager.h"
#include "Engine.h"

using namespace FS;

PlayerHealth::PlayerHealth(Engine* engine)
{
    gaugeBack_ = std::make_unique<Sprite>(engine);
    gaugeTrail_ = std::make_unique<Sprite>(engine);
    gaugeFill_ = std::make_unique<Sprite>(engine);
    gaugeFrame_ = std::make_unique<Sprite>(engine);
    gaugeFrame_->SetTexture("health_frame");
    // 下の縁が削れた画像を、下地と残像と中身で同じ形に使う
    for (Sprite* gaugePart : { gaugeBack_.get(), gaugeTrail_.get(), gaugeFill_.get() })
    {
        gaugePart->SetTexture("health_gauge");
    }
    damageFlash_ = std::make_unique<Sprite>(engine);
    // 中心を透明にして、敵と照準を隠さずに画面の縁だけを赤くする
    damageFlash_->SetTexture("damage_vignette");
}

void PlayerHealth::BindProperties(PropertyBinder& binder)
{
    binder.Bind("Health_Max", &maxHP_, 100, 1.0f, 1, 10000);

    binder.Bind("Health_GaugeOffset", &gaugeOffset_, { 40.0f, -40.0f }, 1.0f);
    binder.Bind("Health_GaugeSize", &gaugeSize_, { 327.0f, 12.0f }, 1.0f, 1.0f, 1280.0f);
    binder.BindColor("Health_GaugeColor", &gaugeColor_, { 0.75f, 0.1f, 0.08f, 1.0f });
    binder.Bind("Health_FramePadding", &framePadding_, { 4.0f, 2.0f }, 0.5f, -50.0f, 50.0f);
    binder.BindColor("Health_FrameColor", &frameColor_, { 1.0f, 1.0f, 1.0f, 1.0f });
    binder.BindColor("Health_TrailColor", &trailColor_, { 1.0f, 0.92f, 0.85f, 0.9f });
    binder.Bind("Health_TrailDelay", &trailDelay_, 0.4f, 0.01f, 0.0f, 3.0f);
    binder.Bind("Health_TrailShrinkSpeed", &trailShrinkSpeed_, 8.0f, 0.1f, 0.1f, 50.0f);

    binder.BindColor("Health_HitFlashColor", &hitFlashColor_, { 1.0f, 1.0f, 1.0f, 1.0f });
    binder.Bind("Health_HitReactDuration", &hitReactDuration_, 0.2f, 0.01f, 0.01f, 2.0f);
    binder.Bind("Health_HitShakeAmount", &hitShakeAmount_, 4.0f, 0.1f, 0.0f, 50.0f);
    binder.Bind("Health_HitShakeSpeed", &hitShakeSpeed_, 70.0f, 1.0f, 0.0f, 300.0f);

    binder.BindColor("Health_FlashColor", &flashColor_, { 0.8f, 0.0f, 0.0f, 0.6f });
    binder.Bind("Health_FlashDuration", &flashDuration_, 0.35f, 0.01f, 0.01f, 3.0f);
    binder.BindColor("Health_BurnBlinkColor", &burnBlinkColor_, { 1.0f, 0.3f, 0.05f, 0.95f });
    binder.Bind("Health_BurnBlinkSpeed", &burnBlinkSpeed_, 8.0f, 0.1f, 0.0f, 50.0f);

    Refill();
}

void PlayerHealth::DrawProperties(PropertyBinder& binder)
{
    ImGui::Text("現在: %d / %d", currentHP_, maxHP_);
    if (ImGui::Button("全回復"))
    {
        Refill();
    }
    ImGui::SameLine();
    if (ImGui::Button("10ダメージを受けてみる"))
    {
        TakeDamage(10);
    }
    binder.Draw("Health_Max", "最大 HP");
    binder.Draw("Health_GaugeOffset", "ゲージの位置 (画面左下から)");
    binder.Draw("Health_GaugeSize", "ゲージの大きさ");
    binder.Draw("Health_GaugeColor", "ゲージの色");
    binder.Draw("Health_FramePadding", "枠をゲージから広げる量");
    binder.Draw("Health_FrameColor", "枠の色");
    binder.Draw("Health_TrailColor", "減った分の残像の色");
    binder.Draw("Health_TrailDelay", "残像が縮み始めるまで (秒)");
    binder.Draw("Health_TrailShrinkSpeed", "残像が縮む速さ");
    binder.Draw("Health_HitFlashColor", "被弾時にゲージが光る色");
    binder.Draw("Health_HitReactDuration", "被弾時にゲージが光って揺れる時間 (秒)");
    binder.Draw("Health_HitShakeAmount", "被弾時に揺れる幅");
    binder.Draw("Health_HitShakeSpeed", "被弾時に揺れる速さ");
    binder.Draw("Health_FlashColor", "被弾時の画面の色");
    binder.Draw("Health_FlashDuration", "被弾時の色が消えるまで (秒)");
    binder.Draw("Health_BurnBlinkColor", "燃えている間に点滅する色");
    binder.Draw("Health_BurnBlinkSpeed", "燃えている間の点滅の速さ");
}

void PlayerHealth::Update()
{
    const float deltaTime = TimeManager::GetInstance().GetDeltaTime();
    flashTimer_ = std::max(flashTimer_ - deltaTime, 0.0f);
    burnBlinkTime_ = isBurning_ ? burnBlinkTime_ + deltaTime : 0.0f;
    hitReactTimer_ = std::max(hitReactTimer_ - deltaTime, 0.0f);

    // 回復で残像より上がったら残像も合わせ、減ったときは待ってから今のHPへ縮める
    const float healthRatio = static_cast<float>(currentHP_) / static_cast<float>(maxHP_);
    if (trailRatio_ <= healthRatio)
    {
        trailRatio_ = healthRatio;
        trailDelayTimer_ = 0.0f;
    }
    else if (trailDelayTimer_ > 0.0f)
    {
        trailDelayTimer_ = std::max(trailDelayTimer_ - deltaTime, 0.0f);
    }
    else
    {
        // フレームレートが変わっても同じ速さで縮める
        trailRatio_ += (healthRatio - trailRatio_) * (1.0f - std::exp(-trailShrinkSpeed_ * deltaTime));
        if (trailRatio_ - healthRatio < 0.001f)
        {
            trailRatio_ = healthRatio;
        }
    }
}

void PlayerHealth::TakeDamage(int damage, bool showFlash)
{
    currentHP_ = std::max(currentHP_ - damage, 0);
    trailDelayTimer_ = trailDelay_;
    // 燃焼のように細かく続くダメージでは揺らさない
    if (showFlash)
    {
        flashTimer_ = flashDuration_;
        hitReactTimer_ = hitReactDuration_;
    }
}

void PlayerHealth::Refill()
{
    currentHP_ = maxHP_;
    flashTimer_ = 0.0f;
    isBurning_ = false;
    burnBlinkTime_ = 0.0f;
    trailRatio_ = 1.0f;
    trailDelayTimer_ = 0.0f;
    hitReactTimer_ = 0.0f;
}

void PlayerHealth::DrawHUD()
{
    if (flashTimer_ > 0.0f)
    {
        Vector4 color = flashColor_;
        color.w *= flashTimer_ / flashDuration_;

        damageFlash_->SetScreenAnchor({ 0.0f, 0.0f });
        damageFlash_->SetAnchorPoint({ 0.0f, 0.0f });
        damageFlash_->SetPosition({ 0.0f, 0.0f });
        damageFlash_->SetSize({ Engine::GetUIWidth(), Engine::GetUIHeight() });
        damageFlash_->SetColor(color);
        damageFlash_->SetLayerOrder(9);
        damageFlash_->Draw();
    }

    const float healthRatio = static_cast<float>(currentHP_) / static_cast<float>(maxHP_);
    const float hitRatio = hitReactTimer_ / std::max(hitReactDuration_, 0.001f);

    // 被弾直後だけ全体を揺らし、時間とともに揺れを収める
    float shakeX = 0.0f;
    float shakeY = 0.0f;
    if (hitRatio > 0.0f)
    {
        const float shakePhase = (hitReactDuration_ - hitReactTimer_) * hitShakeSpeed_;
        shakeX = std::sin(shakePhase) * hitShakeAmount_ * hitRatio;
        shakeY = std::cos(shakePhase * 1.3f) * hitShakeAmount_ * 0.5f * hitRatio;
    }
    const Vector2 gaugePosition = { gaugeOffset_.x + shakeX, gaugeOffset_.y + shakeY };

    // 同じ番号の中では描いた順に重なるので、下地、残像の順に描く
    // 画像を縮めると傷の形が変わるので、ゲージの割合の範囲だけをUVで切り出す
    auto drawGaugePart = [&](Sprite& sprite, float startRatio, float endRatio, const Vector4& color, int layerOrder)
        {
            sprite.SetScreenAnchor({ 0.0f, 1.0f });
            sprite.SetAnchorPoint({ 0.0f, 0.5f });
            sprite.SetPosition({ gaugePosition.x + gaugeSize_.x * startRatio, gaugePosition.y });
            sprite.SetSize({ gaugeSize_.x * (endRatio - startRatio), gaugeSize_.y });
            sprite.SetUVRect({ startRatio, 0.0f, endRatio, 1.0f });
            sprite.SetColor(color);
            sprite.SetLayerOrder(layerOrder);
            sprite.Draw();
        };

    drawGaugePart(*gaugeBack_, 0.0f, 1.0f, Vector4(0.0f, 0.0f, 0.0f, 0.5f), 10);

    if (trailRatio_ > healthRatio)
    {
        drawGaugePart(*gaugeTrail_, healthRatio, trailRatio_, trailColor_, 10);
    }

    // 枠は中身より上に重ね、HPが0でも出す
    gaugeFrame_->SetScreenAnchor({ 0.0f, 1.0f });
    gaugeFrame_->SetAnchorPoint({ 0.0f, 0.5f });
    gaugeFrame_->SetPosition({ gaugePosition.x - framePadding_.x, gaugePosition.y });
    gaugeFrame_->SetSize({ gaugeSize_.x + framePadding_.x * 2.0f, gaugeSize_.y + framePadding_.y * 2.0f });
    gaugeFrame_->SetColor(frameColor_);
    gaugeFrame_->SetLayerOrder(12);
    gaugeFrame_->Draw();

    if (healthRatio <= 0.0f)
    {
        return;
    }

    Vector4 fillColor = gaugeColor_;
    if (isBurning_)
    {
        // 燃えている間は、いつもの色と炎の色の間を行き来する
        const float blink = std::sin(burnBlinkTime_ * burnBlinkSpeed_) * 0.5f + 0.5f;
        fillColor = fillColor + (burnBlinkColor_ - fillColor) * blink;
    }
    fillColor = fillColor + (hitFlashColor_ - fillColor) * (hitRatio * hitRatio);
    drawGaugePart(*gaugeFill_, 0.0f, healthRatio, fillColor, 11);
}
