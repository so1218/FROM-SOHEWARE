#include "pch.h"
#include "PlayerAmmoDisplay.h"
#include "UITextStyle.h"
#include "PlayerWeapon.h"
#include "TimeManager.h"
#include "GameInput.h"
#include "TextureManager.h"

using namespace FS;

namespace
{

// 弾の絵の画像の幅と高さの比で、焼夷弾の炎も同じ大きさの画像に収めてある
constexpr float kAmmoIconAspect = 160.0f / 256.0f;

}

PlayerAmmoDisplay::PlayerAmmoDisplay(Engine* engine)
    : engine_(engine)
{
    ammoText_ = std::make_unique<Text>(engine_, "Title");
    UITextStyle::ApplyNumberShadow(*ammoText_);
    ammoText_->SetScreenAnchor({ 0.0f, 1.0f });
    ammoText_->SetPivot({ 1.0f, 1.0f });
    ammoText_->SetAlign(TextAlign::Right);
    ammoText_->SetLayerOrder(12);

    magazineText_ = std::make_unique<Text>(engine_, "Title");
    UITextStyle::ApplyNumberShadow(*magazineText_);
    magazineText_->SetScreenAnchor({ 0.0f, 1.0f });
    magazineText_->SetPivot({ 1.0f, 1.0f });
    magazineText_->SetAlign(TextAlign::Right);
    magazineText_->SetLayerOrder(12);

    captionText_ = std::make_unique<Text>(engine_, "Maru");
    UITextStyle::ApplyMaruShadow(*captionText_);
    captionText_->SetScreenAnchor({ 0.0f, 1.0f });
    captionText_->SetPivot({ 0.0f, 1.0f });
    captionText_->SetAlign(TextAlign::Left);
    captionText_->SetLayerOrder(12);

    promptText_ = std::make_unique<Text>(engine_, "Maru");
    UITextStyle::ApplyMaruShadow(*promptText_);
    promptText_->SetAnchor(UIAnchor::Center);
    promptText_->SetAlign(TextAlign::Center);
    promptText_->SetLayerOrder(12);

    reloadText_ = std::make_unique<Text>(engine_, "Maru");
    UITextStyle::ApplyMaruShadow(*reloadText_);
    reloadText_->SetAnchor(UIAnchor::Center);
    reloadText_->SetAlign(TextAlign::Center);
    reloadText_->SetLayerOrder(12);

    ammoIcon_ = std::make_unique<Sprite>(engine_);
    ammoIcon_->SetScreenAnchor({ 0.0f, 1.0f });
    ammoIcon_->SetAnchorPoint({ 1.0f, 0.5f });
    ammoIcon_->SetLayerOrder(12);
    // 弾を切り替えるたびに名前で探さないよう、先に番号を引いておく
    normalAmmoIconHandle_ = TextureManager::GetInstance().Get("ammo_standard");
    incendiaryAmmoIconHandle_ = TextureManager::GetInstance().Get("ammo_incendiary");

    promptIcon_ = std::make_unique<Sprite>(engine_);
    promptIcon_->SetScreenAnchor({ 0.5f, 0.5f });
    promptIcon_->SetAnchorPoint({ 0.5f, 0.5f });
    promptIcon_->SetLayerOrder(12);

    // ゲージは左端から伸ばすので、左端を基準にする
    reloadBarBack_ = std::make_unique<Sprite>(engine_);
    reloadBarBack_->SetScreenAnchor({ 0.5f, 0.5f });
    reloadBarBack_->SetAnchorPoint({ 0.0f, 0.5f });
    reloadBarBack_->SetLayerOrder(12);

    reloadBarFill_ = std::make_unique<Sprite>(engine_);
    reloadBarFill_->SetScreenAnchor({ 0.5f, 0.5f });
    reloadBarFill_->SetAnchorPoint({ 0.0f, 0.5f });
    reloadBarFill_->SetLayerOrder(13);
}

void PlayerAmmoDisplay::BindProperties(PropertyBinder& binder)
{
    binder.Bind("Ammo_TextOffset", &ammoTextOffset_, { 75.0f, -45.0f }, 1.0f);
    binder.Bind("Ammo_FontSize", &ammoFontSize_, 40.0f, 0.5f, 4.0f, 200.0f);
    binder.Bind("Ammo_MagazineTextOffset", &magazineTextOffset_, { 108.0f, -51.0f }, 1.0f);
    binder.Bind("Ammo_MagazineFontSize", &magazineFontSize_, 21.0f, 0.5f, 4.0f, 200.0f);
    binder.BindString("Ammo_NormalName", "通常弾", [this](const std::string& text) { normalAmmoName_ = text; });
    binder.BindString("Ammo_IncendiaryName", "焼夷弾", [this](const std::string& text) { incendiaryAmmoName_ = text; });
    binder.BindColor("Ammo_IncendiaryColor", &incendiaryColor_, { 1.0f, 0.55f, 0.15f, 0.95f });
    binder.Bind("Ammo_CaptionOffset", &captionOffset_, { 28.0f, -88.0f }, 1.0f);
    binder.Bind("Ammo_CaptionFontSize", &captionFontSize_, 18.0f, 0.5f, 4.0f, 200.0f);
    binder.Bind("Ammo_IconHeight", &ammoIconHeight_, 32.0f, 0.5f, 1.0f, 200.0f);
    binder.Bind("Ammo_IconGap", &ammoIconGap_, 6.0f, 0.5f, -100.0f, 100.0f);
    binder.Bind("Ammo_PromptCenterOffset", &promptOffset_, { 0.0f, 90.0f }, 1.0f);
    binder.Bind("Ammo_PromptFontSize", &promptFontSize_, 24.0f, 0.5f, 4.0f, 200.0f);
    binder.Bind("Ammo_PromptIconSize", &promptIconSize_, 36.0f, 0.5f, 4.0f, 200.0f);
    binder.Bind("Ammo_PromptIconGap", &promptIconGap_, 8.0f, 0.5f, -100.0f, 200.0f);
    binder.Bind("Ammo_ReloadBarOffset", &reloadBarOffset_, { 0.0f, 90.0f }, 1.0f);
    binder.Bind("Ammo_ReloadBarSize", &reloadBarSize_, { 70.0f, 3.0f }, 0.5f, 1.0f, 1000.0f);
    binder.Bind("Ammo_ReloadTextOffset", &reloadTextOffset_, { 0.0f, 100.0f }, 1.0f);
    binder.Bind("Ammo_ReloadFontSize", &reloadFontSize_, 16.0f, 0.5f, 4.0f, 200.0f);
    binder.BindColor("Ammo_NormalColor", &normalColor_, { 1.0f, 1.0f, 1.0f, 0.95f });
    binder.BindColor("Ammo_LowColor", &lowAmmoColor_, { 1.0f, 0.35f, 0.25f, 0.95f });
    binder.BindColor("Ammo_EmptyRoundColor", &reloadBarBackColor_, { 1.0f, 1.0f, 1.0f, 0.2f });
    binder.Bind("Ammo_LowRatio", &lowAmmoRatio_, 0.3f, 0.01f, 0.0f, 1.0f);

    binder.BindFontName("Ammo_NumberFont", ammoText_->GetFontName(), [this](const std::string& fontName)
        {
            ammoText_->SetFont(fontName);
            magazineText_->SetFont(fontName);
        });
    binder.BindFontName("Ammo_LabelFont", promptText_->GetFontName(), [this](const std::string& fontName)
        {
            promptText_->SetFont(fontName);
            captionText_->SetFont(fontName);
            reloadText_->SetFont(fontName);
        });
}

void PlayerAmmoDisplay::DrawProperties(PropertyBinder& binder)
{
    binder.Draw("Ammo_TextOffset", "残弾の数字の位置 (画面左下から、右端)");
    binder.Draw("Ammo_FontSize", "残弾の数字の大きさ");
    binder.Draw("Ammo_MagazineTextOffset", "装弾数の位置 (画面左下から、右端)");
    binder.Draw("Ammo_MagazineFontSize", "装弾数の大きさ");
    binder.Draw("Ammo_NormalName", "見出し: 通常弾の名前");
    binder.Draw("Ammo_IncendiaryName", "見出し: 焼夷弾の名前");
    binder.Draw("Ammo_IncendiaryColor", "見出し: 焼夷弾のときの色");
    binder.Draw("Ammo_CaptionOffset", "見出しの位置 (画面左下から、左端)");
    binder.Draw("Ammo_CaptionFontSize", "見出しの文字の大きさ");
    binder.Draw("Ammo_IconHeight", "弾の絵の高さ");
    binder.Draw("Ammo_IconGap", "弾の絵と見出しの間");
    binder.Draw("Ammo_PromptCenterOffset", "弾切れの表示の位置 (画面中央から)");
    binder.Draw("Ammo_PromptFontSize", "弾切れの表示の文字の大きさ");
    binder.Draw("Ammo_PromptIconSize", "ボタン画像の大きさ");
    binder.Draw("Ammo_PromptIconGap", "ボタン画像と文字の間");
    binder.Draw("Ammo_ReloadBarOffset", "リロードのゲージの位置 (画面中央から)");
    binder.Draw("Ammo_ReloadBarSize", "リロードのゲージの大きさ");
    binder.Draw("Ammo_ReloadTextOffset", "「リロード中」の位置 (画面中央から)");
    binder.Draw("Ammo_ReloadFontSize", "「リロード中」の文字の大きさ");
    binder.Draw("Ammo_NormalColor", "色");
    binder.Draw("Ammo_LowColor", "残り少ないときの色");
    binder.Draw("Ammo_EmptyRoundColor", "リロードのゲージの背景の色");
    binder.Draw("Ammo_LowRatio", "残り少ないとみなす割合");
    binder.Draw("Ammo_NumberFont", "数字 (残弾と装弾数) のフォント");
    binder.Draw("Ammo_LabelFont", "文字 (リロードの表示) のフォント (Title は日本語が出ない)");
}

void PlayerAmmoDisplay::Draw(const PlayerWeapon& weapon)
{
    elapsedTime_ += TimeManager::GetInstance().GetDeltaTime();

    const int ammo = weapon.GetAmmo();
    const int magazineSize = weapon.GetMagazineSize();
    const bool isLow = ammo <= static_cast<int>(static_cast<float>(magazineSize) * lowAmmoRatio_);

    ammoText_->SetText(std::to_string(ammo));
    ammoText_->SetPosition(ammoTextOffset_);
    ammoText_->SetFontSize(ammoFontSize_);
    ammoText_->SetColor(isLow ? lowAmmoColor_ : normalColor_);
    ammoText_->Draw();

    magazineText_->SetText("/ " + std::to_string(magazineSize));
    magazineText_->SetPosition(magazineTextOffset_);
    magazineText_->SetFontSize(magazineFontSize_);
    magazineText_->SetColor(normalColor_);
    magazineText_->Draw();

    const bool isIncendiary = weapon.GetAmmoType() == PlayerWeapon::AmmoType::Incendiary;
    captionText_->SetText(isIncendiary ? incendiaryAmmoName_ : normalAmmoName_);
    captionText_->SetPosition(captionOffset_);
    captionText_->SetFontSize(captionFontSize_);
    captionText_->SetColor(isIncendiary ? incendiaryColor_ : normalColor_);
    captionText_->Draw();

    const Vector2 captionSize = captionText_->MeasureSize();
    ammoIcon_->SetTextureHandle(isIncendiary ? incendiaryAmmoIconHandle_ : normalAmmoIconHandle_);
    ammoIcon_->SetPosition({ captionOffset_.x - ammoIconGap_, captionOffset_.y - captionSize.y * 0.5f });
    ammoIcon_->SetSize({ ammoIconHeight_ * kAmmoIconAspect, ammoIconHeight_ });
    ammoIcon_->SetColor({ 1.0f, 1.0f, 1.0f, normalColor_.w });
    ammoIcon_->Draw();

    DrawReloadPrompt(weapon);
    DrawReloadProgress(weapon);
}

void PlayerAmmoDisplay::DrawReloadProgress(const PlayerWeapon& weapon)
{
    if (!weapon.IsReloading())
    {
        return;
    }

    const Vector2 barLeft = { reloadBarOffset_.x - reloadBarSize_.x * 0.5f, reloadBarOffset_.y };
    reloadBarBack_->SetPosition(barLeft);
    reloadBarBack_->SetSize(reloadBarSize_);
    reloadBarBack_->SetColor(reloadBarBackColor_);
    reloadBarBack_->Draw();

    reloadBarFill_->SetPosition(barLeft);
    reloadBarFill_->SetSize({ reloadBarSize_.x * weapon.GetReloadProgress(), reloadBarSize_.y });
    reloadBarFill_->SetColor(normalColor_);
    reloadBarFill_->Draw();

    reloadText_->SetText("リロード中");
    reloadText_->SetPosition(reloadTextOffset_);
    reloadText_->SetFontSize(reloadFontSize_);
    reloadText_->SetColor(normalColor_);
    reloadText_->Draw();
}

void PlayerAmmoDisplay::DrawReloadPrompt(const PlayerWeapon& weapon)
{
    if (weapon.IsReloading() || weapon.GetAmmo() > 0)
    {
        return;
    }

    // 弾切れ
    const float blinkOpacity = 0.6f + 0.4f * (std::cos(elapsedTime_ * 6.0f) * 0.5f + 0.5f);

    promptText_->SetText("リロード");
    promptText_->SetFontSize(promptFontSize_);
    promptText_->SetColor(lowAmmoColor_);
    promptText_->SetOpacity(blinkOpacity);

    // ボタンの絵と文字をひとまとまりにして、真ん中を位置に合わせる
    const float textWidth = promptText_->MeasureSize().x;
    const float groupLeft = promptOffset_.x - (promptIconSize_ + promptIconGap_ + textWidth) * 0.5f;
    promptText_->SetPosition({ groupLeft + promptIconSize_ + promptIconGap_ + textWidth * 0.5f, promptOffset_.y });
    promptText_->Draw();

    const bool isUsingController = GameInput::IsUsingController();
    promptIcon_->SetTexture(isUsingController ? "xbox_rt" : "mouse_left");
    promptIcon_->SetPosition({ groupLeft + promptIconSize_ * 0.5f, promptOffset_.y });
    promptIcon_->SetSize({ promptIconSize_, promptIconSize_ });
    promptIcon_->Draw();
}
