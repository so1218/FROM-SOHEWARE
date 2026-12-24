#pragma once
#include "PropertyBinder.h"
#include "Sprite.h"
#include "Text.h"

class PlayerWeapon;

/// 残弾と弾の種類を出し、リロード中は進み具合を、弾切れのときはリロードのボタンを出す
class PlayerAmmoDisplay
{
public:
    PlayerAmmoDisplay(FS::Engine* engine);

    void BindProperties(FS::PropertyBinder& binder);
    void DrawProperties(FS::PropertyBinder& binder);

    void Draw(const PlayerWeapon& weapon);

private:
    void DrawReloadPrompt(const PlayerWeapon& weapon);
    void DrawReloadProgress(const PlayerWeapon& weapon);

    FS::Engine* engine_ = nullptr;
    std::unique_ptr<FS::Text> ammoText_;
    std::unique_ptr<FS::Text> magazineText_;
    std::unique_ptr<FS::Text> captionText_;
    std::unique_ptr<FS::Text> promptText_;
    std::unique_ptr<FS::Text> reloadText_;
    std::unique_ptr<FS::Sprite> promptIcon_;
    /// 見出しの左に置く、弾の種類の絵
    std::unique_ptr<FS::Sprite> ammoIcon_;
    uint32_t normalAmmoIconHandle_ = 0;
    uint32_t incendiaryAmmoIconHandle_ = 0;
    std::unique_ptr<FS::Sprite> reloadBarBack_;
    std::unique_ptr<FS::Sprite> reloadBarFill_;
    float elapsedTime_ = 0.0f;

    // 調整する値
    FS::Vector2 ammoTextOffset_ = { 75.0f, -45.0f };
    float ammoFontSize_ = 40.0f;
    FS::Vector2 magazineTextOffset_ = { 108.0f, -51.0f };
    float magazineFontSize_ = 21.0f;
    std::string normalAmmoName_ = "通常弾";
    std::string incendiaryAmmoName_ = "焼夷弾";
    FS::Vector4 incendiaryColor_ = { 1.0f, 0.55f, 0.15f, 0.95f };
    FS::Vector2 captionOffset_ = { 28.0f, -88.0f };
    float captionFontSize_ = 18.0f;
    /// 幅は画像の比で決める
    float ammoIconHeight_ = 32.0f;
    /// 弾の絵の右端から見出しの左端までの間
    float ammoIconGap_ = 6.0f;

    /// 弾切れの表示は、リロードのゲージと同じ画面中央の下に出す
    FS::Vector2 promptOffset_ = { 0.0f, 90.0f };
    float promptFontSize_ = 24.0f;
    float promptIconSize_ = 36.0f;
    float promptIconGap_ = 8.0f;

    // リロードの進み具合
    FS::Vector2 reloadBarOffset_ = { 0.0f, 90.0f };
    FS::Vector2 reloadBarSize_ = { 70.0f, 3.0f };
    FS::Vector2 reloadTextOffset_ = { 0.0f, 100.0f };
    float reloadFontSize_ = 16.0f;

    FS::Vector4 normalColor_ = { 1.0f, 1.0f, 1.0f, 0.95f };
    FS::Vector4 lowAmmoColor_ = { 1.0f, 0.35f, 0.25f, 0.95f };
    FS::Vector4 reloadBarBackColor_ = { 1.0f, 1.0f, 1.0f, 0.2f };
    float lowAmmoRatio_ = 0.3f;
};
