#include "pch.h"
#include "PlayerReticle.h"
#include "EditorGui.h"
#include "Inspector.h"
#include "GameDefine.h"
#include "Engine.h"
#include "TimeManager.h"
#include "GameInput.h"
#include "UITextStyle.h"

using namespace FS;

PlayerReticle::PlayerReticle(Engine* engine)
    : engine_(engine)
{
    binder_ = std::make_unique<PropertyBinder>(engine_, "PlayerReticle");
    sprite_ = std::make_unique<Sprite>(engine_);

    for (std::unique_ptr<Text>* text : { &normalNameText_, &separatorText_, &incendiaryNameText_ })
    {
        *text = std::make_unique<Text>(engine_, "Maru");
        UITextStyle::ApplyMaruShadow(**text);
        (*text)->SetScreenAnchor({ 0.0f, 0.0f });
        (*text)->SetPivot({ 0.5f, 0.5f });
        (*text)->SetAlign(TextAlign::Center);
        (*text)->SetLayerOrder(20);
    }
    separatorText_->SetText("/");
    switchIcon_ = std::make_unique<Sprite>(engine_);
    switchIcon_->SetAnchorPoint({ 0.5f, 0.5f });
    switchIcon_->SetLayerOrder(20);
}

void PlayerReticle::Initialize()
{
    sprite_->SetTexture("white1x1");
    sprite_->SetAnchorPoint({ 0.5f, 0.5f });
    sprite_->SetVisible(true);

    binder_->Bind("LineThickness", &config_.lineThickness, 2.0f, 0.5f, 1.0f, 10.0f);
    binder_->Bind("LineLength", &config_.lineLength, 12.0f, 1.0f, 2.0f, 50.0f);
    binder_->Bind("MaxGap", &config_.maxGap, 35.0f, 1.0f, 10.0f, 100.0f);
    binder_->Bind("MinGap", &config_.minGap, 5.0f, 0.5f, 0.0f, 30.0f);
    binder_->Bind("CenterDotSize", &config_.centerDotSize, 3.0f, 0.5f, 1.0f, 20.0f);
    binder_->Bind("FocusTime", &config_.focusTime, 1.0f, 0.05f, 0.1f, 3.0f);
    binder_->Bind("ExpandSpeed", &config_.expandSpeed, 8.0f, 0.5f, 1.0f, 20.0f);
    binder_->Bind("AimStartFocus", &config_.aimStartFocus, 1.0f, 0.05f, 0.0f, 1.0f);
    binder_->Bind("Threshold", &config_.threshold, 0.8f, 0.05f, 0.5f, 0.95f);
    binder_->Bind("MidRatio", &config_.midRatio, 0.35f, 0.05f, 0.1f, 0.8f);
    binder_->Bind("FinalExponent", &config_.finalExponent, 3.0f, 0.5f, 1.0f, 8.0f);
    binder_->BindColor("NormalColor", &config_.normalColor, { 1.0f, 1.0f, 1.0f, 1.0f });
    binder_->BindColor("IncendiaryColor", &config_.incendiaryColor, { 1.0f, 0.6f, 0.25f, 1.0f });
    binder_->BindColor("OnEnemyColor", &config_.onEnemyColor, { 1.0f, 0.2f, 0.2f, 1.0f });

    binder_->BindString("Hint_NormalName", "通常弾", [this](const std::string& text) { normalAmmoName_ = text; });
    binder_->BindString("Hint_IncendiaryName", "焼夷弾", [this](const std::string& text) { incendiaryAmmoName_ = text; });
    binder_->Bind("Hint_NameGap", &hintNameGap_, 8.0f, 0.5f, -50.0f, 100.0f);
    binder_->Bind("Hint_InactiveOpacity", &hintInactiveOpacity_, 0.35f, 0.01f, 0.0f, 1.0f);
    binder_->Bind("Hint_OffsetY", &hintOffsetY_, 70.0f, 1.0f, -500.0f, 500.0f);
    binder_->Bind("Hint_FontSize", &hintFontSize_, 22.0f, 0.5f, 4.0f, 100.0f);
    binder_->Bind("Hint_IconSize", &hintIconSize_, 30.0f, 0.5f, 4.0f, 200.0f);
    binder_->Bind("Hint_IconGap", &hintIconGap_, 6.0f, 0.5f, -50.0f, 100.0f);
    binder_->Bind("Hint_HoldTime", &hintHoldTime_, 2.5f, 0.05f, 0.0f, 30.0f);
    binder_->Bind("Hint_FadeTime", &hintFadeTime_, 0.6f, 0.05f, 0.01f, 10.0f);
    binder_->Bind("Hint_DimOpacity", &hintDimOpacity_, 0.3f, 0.01f, 0.0f, 1.0f);

    binder_->Bind("Pip_Radius", &pipRadius_, 52.0f, 0.5f, 0.0f, 500.0f);
    binder_->Bind("Pip_Size", &pipSize_, 5.0f, 0.5f, 1.0f, 50.0f);
    binder_->Bind("Pip_AngleStep", &pipAngleStep_, 9.0f, 0.5f, 0.5f, 90.0f);
    binder_->Bind("Pip_MaxSpread", &pipMaxSpread_, 110.0f, 1.0f, 0.0f, 360.0f);
    binder_->Bind("Pip_LowAmmoRatio", &lowAmmoRatio_, 0.3f, 0.01f, 0.0f, 1.0f);
    binder_->BindColor("Pip_LowAmmoColor", &lowAmmoColor_, { 1.0f, 0.25f, 0.2f, 1.0f });
    binder_->BindColor("Pip_EmptyColor", &emptyPipColor_, { 1.0f, 1.0f, 1.0f, 0.25f });
    binder_->Bind("Pip_LowAmmoBlinkSpeed", &lowAmmoBlinkSpeed_, 6.0f, 0.1f, 0.0f, 30.0f);
}

void PlayerReticle::Update(bool isMoving, bool isAiming)
{
    if (!isAiming)
    {
        Reset();
        return;
    }

    float deltaTime = TimeManager::GetInstance().GetDeltaTime();

    // 構えた瞬間は絞った状態から始め、動くと広がる
    if (!wasAiming_)
    {
        focusTimer_ = config_.focusTime * config_.aimStartFocus;
        wasAiming_ = true;
    }

    hintTimer_ += deltaTime;
    blinkTimer_ += deltaTime;

    // フレームレートによらず同じ速さで濃くする
    reticleAlpha_ = Math::Lerp(reticleAlpha_, 1.0f, 1.0f - std::exp(-15.0f * deltaTime));

    if (!isMoving)
    {
        focusTimer_ += deltaTime;
    }
    else
    {
        focusTimer_ -= deltaTime * config_.expandSpeed;
    }

    focusTimer_ = std::clamp(focusTimer_, 0.0f, config_.focusTime);
    focusRatio_ = focusTimer_ / config_.focusTime;
}

void PlayerReticle::Reset()
{
    focusTimer_ = 0.0f;
    focusRatio_ = 0.0f;
    reticleAlpha_ = 0.0f;
    wasAiming_ = false;
    isEnemyAtCenter_ = false;
    hintTimer_ = 0.0f;
}

void PlayerReticle::OnShootRecoil()
{
    focusTimer_ *= 0.2f;
}

void PlayerReticle::Draw(bool isIncendiary)
{
    if (!sprite_ || reticleAlpha_ <= 0.001f) return;

    if (isEnemyAtCenter_)
    {
        sprite_->SetColor(config_.onEnemyColor);
    }
    else
    {
        sprite_->SetColor(isIncendiary ? config_.incendiaryColor : config_.normalColor);
    }

    float centerX = Engine::GetUIWidth() * 0.5f;
    float centerY = Engine::GetUIHeight() * 0.5f;

    float easedRatio = 0.0f;
    float t = std::clamp(focusRatio_, 0.0f, 1.0f);

    if (t <= config_.threshold)
    {
        float normalizedT = t / config_.threshold;
        easedRatio = config_.midRatio * normalizedT;
    }
    else
    {
        float normalizedT = (t - config_.threshold) / (1.0f - config_.threshold);
        easedRatio = config_.midRatio + (1.0f - config_.midRatio) * std::pow(normalizedT, config_.finalExponent);
    }

    float currentGap = Math::Lerp(config_.maxGap, config_.minGap, easedRatio);
    bool isFullyFocused = (focusRatio_ >= 0.98f);

    float thickness = config_.lineThickness;
    float length = config_.lineLength;

    // 上
    sprite_->SetPosition({ centerX, centerY - currentGap - length * 0.5f });
    sprite_->SetSize({ thickness, length });
    sprite_->Draw();

    // 下
    sprite_->SetPosition({ centerX, centerY + currentGap + length * 0.5f });
    sprite_->SetSize({ thickness, length });
    sprite_->Draw();

    // 左
    sprite_->SetPosition({ centerX - currentGap - length * 0.5f, centerY });
    sprite_->SetSize({ length, thickness });
    sprite_->Draw();

    // 右
    sprite_->SetPosition({ centerX + currentGap + length * 0.5f, centerY });
    sprite_->SetSize({ length, thickness });
    sprite_->Draw();

    // 絞りきったら真ん中に点を出す
    if (isFullyFocused && config_.centerDotSize > 0.0f)
    {
        float dotSize = config_.centerDotSize;
        sprite_->SetPosition({ centerX, centerY });
        sprite_->SetSize({ dotSize, dotSize });
        sprite_->Draw();
    }

    DrawAmmoHint(isIncendiary, centerX, centerY);
    DrawAmmoPips(isIncendiary, centerX, centerY);
}

void PlayerReticle::SetAmmoState(int ammo, int magazineSize, bool isReloading, float reloadProgress)
{
    ammo_ = ammo;
    magazineSize_ = magazineSize;
    isReloading_ = isReloading;
    reloadProgress_ = reloadProgress;
}

void PlayerReticle::DrawAmmoPips(bool isIncendiary, float centerX, float centerY)
{
    if (magazineSize_ <= 0)
    {
        return;
    }

    // リロード中は弾が1発ずつ戻っていくように見せる
    int filledCount = ammo_;
    if (isReloading_)
    {
        filledCount = static_cast<int>(std::clamp(reloadProgress_, 0.0f, 1.0f) * static_cast<float>(magazineSize_));
    }

    Vector4 filledColor = isIncendiary ? config_.incendiaryColor : config_.normalColor;
    const bool isLowAmmo = !isReloading_ && filledCount > 0
        && static_cast<float>(filledCount) <= static_cast<float>(magazineSize_) * lowAmmoRatio_;
    if (isLowAmmo)
    {
        const float wave = std::cos(blinkTimer_ * lowAmmoBlinkSpeed_) * 0.5f + 0.5f;
        filledColor = lowAmmoColor_;
        filledColor.w *= 0.45f + 0.55f * wave;
    }

    // 右向きを中心に上下へ広げる
    const float step = (magazineSize_ > 1)
        ? std::min(pipAngleStep_, pipMaxSpread_ / static_cast<float>(magazineSize_ - 1))
        : 0.0f;
    const float startAngle = -step * static_cast<float>(magazineSize_ - 1) * 0.5f;

    sprite_->SetSize({ pipSize_, pipSize_ });
    for (int pipIndex = 0; pipIndex < magazineSize_; ++pipIndex)
    {
        // 上の粒から撃った分だけ消える
        const bool isFilled = pipIndex >= magazineSize_ - filledCount;
        Vector4 color = isFilled ? filledColor : emptyPipColor_;
        color.w *= reticleAlpha_;

        // 画面は下向きが+yなので、角度が小さいほど上になる
        const float angle = Math::ToRadians(startAngle + step * static_cast<float>(pipIndex));
        sprite_->SetPosition({ centerX + std::cos(angle) * pipRadius_, centerY + std::sin(angle) * pipRadius_ });
        sprite_->SetColor(color);
        sprite_->Draw();
    }
}

void PlayerReticle::DrawAmmoHint(bool isIncendiary, float centerX, float centerY)
{
    // 弾を切り替えたら、また濃く出し直す
    if (isIncendiary != wasIncendiary_)
    {
        wasIncendiary_ = isIncendiary;
        hintTimer_ = 0.0f;
    }

    const float fadeRatio = std::clamp((hintTimer_ - hintHoldTime_) / std::max(hintFadeTime_, 0.01f), 0.0f, 1.0f);
    const float opacity = Math::Lerp(1.0f, hintDimOpacity_, fadeRatio) * reticleAlpha_;
    if (opacity <= 0.001f)
    {
        return;
    }

    normalNameText_->SetText(normalAmmoName_);
    incendiaryNameText_->SetText(incendiaryAmmoName_);
    for (Text* text : { normalNameText_.get(), separatorText_.get(), incendiaryNameText_.get() })
    {
        text->SetFontSize(hintFontSize_);
    }
    switchIcon_->SetTexture(GameInput::IsUsingController() ? "xbox_button_y" : "keyboard_q");

    // ボタンの絵と2つの弾の名前をひとまとまりにして、レティクルの真下の中央にそろえる
    const float normalWidth = normalNameText_->MeasureSize().x;
    const float separatorWidth = separatorText_->MeasureSize().x;
    const float incendiaryWidth = incendiaryNameText_->MeasureSize().x;
    const float totalWidth = hintIconSize_ + hintIconGap_ + normalWidth + hintNameGap_ + separatorWidth + hintNameGap_ + incendiaryWidth;
    const float left = centerX - totalWidth * 0.5f;
    const float hintY = centerY + hintOffsetY_;

    const float iconX = left + hintIconSize_ * 0.5f;
    switchIcon_->SetPosition({ iconX, hintY });
    switchIcon_->SetSize({ hintIconSize_, hintIconSize_ });
    switchIcon_->SetColor(Vector4(1.0f, 1.0f, 1.0f, opacity));
    switchIcon_->Draw();

    // 今の弾は弾の色ではっきり、もう片方と区切りは白で薄く
    const Vector4 inactiveColor(1.0f, 1.0f, 1.0f, 1.0f);
    float nameX = left + hintIconSize_ + hintIconGap_;
    const auto drawName = [&](Text* text, float width, bool isActive, const Vector4& activeColor)
        {
            text->SetColor(isActive ? activeColor : inactiveColor);
            text->SetOpacity(opacity * (isActive ? 1.0f : hintInactiveOpacity_));
            text->SetPosition({ nameX + width * 0.5f, hintY });
            text->Draw();
            nameX += width + hintNameGap_;
        };
    drawName(normalNameText_.get(), normalWidth, !isIncendiary, config_.normalColor);
    drawName(separatorText_.get(), separatorWidth, false, inactiveColor);
    drawName(incendiaryNameText_.get(), incendiaryWidth, isIncendiary, config_.incendiaryColor);
}

void PlayerReticle::DebugGui()
{
    if (!Inspector::Begin(GameInspectorCategory::kUI, "レティクル", binder_.get()))
    {
        return;
    }

    if (EditorGui::Section("形", ImGuiTreeNodeFlags_DefaultOpen))
    {
        binder_->Draw("LineThickness", "線の太さ");
        binder_->Draw("LineLength", "線の長さ");
        binder_->Draw("MaxGap", "一番広がったときの間");
        binder_->Draw("MinGap", "絞りきったときの間");
        binder_->Draw("CenterDotSize", "絞りきったときの中心の点の大きさ");
    }

    if (EditorGui::Section("色"))
    {
        binder_->Draw("NormalColor", "通常弾のとき");
        binder_->Draw("IncendiaryColor", "焼夷弾のとき");
        binder_->Draw("OnEnemyColor", "真ん中が敵に乗っているとき");
    }

    if (EditorGui::Section("絞り方"))
    {
        binder_->Draw("FocusTime", "絞りきるまで (秒)");
        binder_->Draw("ExpandSpeed", "動いたときに広がる速さ");
        binder_->Draw("AimStartFocus", "構えた瞬間の絞り具合 (0 で広い、1 で絞りきり)");

        EditorGui::SubHeading("絞り方の曲線");
        binder_->Draw("Threshold", "速く絞り始める時点");
        binder_->Draw("MidRatio", "その時点での絞り具合");
        binder_->Draw("FinalExponent", "最後に絞る速さ");
    }

    if (EditorGui::Section("下の弾の名前"))
    {
        binder_->Draw("Hint_NormalName", "通常弾の名前");
        binder_->Draw("Hint_IncendiaryName", "焼夷弾の名前");
        binder_->Draw("Hint_NameGap", "名前と「/」の間");
        binder_->Draw("Hint_InactiveOpacity", "使っていない方の名前の濃さ");
        binder_->Draw("Hint_OffsetY", "レティクルの中心から下への距離");
        binder_->Draw("Hint_FontSize", "文字の大きさ");
        binder_->Draw("Hint_IconSize", "ボタンの絵の大きさ");
        binder_->Draw("Hint_IconGap", "ボタンの絵と文字の間");
        binder_->Draw("Hint_HoldTime", "濃く出しておく時間 (秒)");
        binder_->Draw("Hint_FadeTime", "薄くなるまで (秒)");
        binder_->Draw("Hint_DimOpacity", "薄くなったときの濃さ");
    }

    if (EditorGui::Section("横の弾の粒"))
    {
        binder_->Draw("Pip_Radius", "レティクルの中心からの距離");
        binder_->Draw("Pip_Size", "粒の大きさ");
        binder_->Draw("Pip_AngleStep", "粒の間の角度 (度)");
        binder_->Draw("Pip_MaxSpread", "並べる範囲の最大の角度 (度)");
        binder_->Draw("Pip_LowAmmoRatio", "少ないとみなす残りの割合");
        binder_->Draw("Pip_LowAmmoColor", "少ないときの色");
        binder_->Draw("Pip_EmptyColor", "撃った分の粒の色");
        binder_->Draw("Pip_LowAmmoBlinkSpeed", "少ないときの点滅の速さ");
    }

    Inspector::End();
}
