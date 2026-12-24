#pragma once
#include "PropertyBinder.h"
#include "Sprite.h"
#include "Text.h"

/// 構えている間の照準で、動くと広がり、止まると絞られて、弾の残りと種類も出す
class PlayerReticle
{
public:
    /// 調整して保存する値
    struct Config
    {
        float lineThickness = 2.0f;
        float lineLength = 12.0f;
        float maxGap = 35.0f;
        float minGap = 5.0f;
        float centerDotSize = 3.0f;

        float focusTime = 1.0f;
        float expandSpeed = 8.0f;
        float aimStartFocus = 1.0f;

        float threshold = 0.8f;
        float midRatio = 0.35f;
        float finalExponent = 3.0f;

        // 弾の種類で色を変える
        FS::Vector4 normalColor = { 1.0f, 1.0f, 1.0f, 1.0f };
        FS::Vector4 incendiaryColor = { 1.0f, 0.6f, 0.25f, 1.0f };
        /// 真ん中が敵に乗っているときの色
        FS::Vector4 onEnemyColor = { 1.0f, 0.2f, 0.2f, 1.0f };
    };

    PlayerReticle(FS::Engine* engine);

    void Initialize();
    void Update(bool isMoving, bool isAiming);
    void Draw(bool isIncendiary);
    void DebugGui();

    void OnShootRecoil();
    /// レティクルの横に並べる弾の粒のために、Drawの前に渡す
    void SetAmmoState(int ammo, int magazineSize, bool isReloading, float reloadProgress);
    void Reset();
    /// 真ん中が敵に乗っているか
    void SetEnemyAtCenter(bool isEnemyAtCenter) { isEnemyAtCenter_ = isEnemyAtCenter; }

    /// 絞り具合で0~1、1で一番絞っている
    float GetFocusRatio() const { return focusRatio_; }

private:
    FS::Engine* engine_ = nullptr;
    std::unique_ptr<FS::Sprite> sprite_;
    std::unique_ptr<FS::PropertyBinder> binder_;

    Config config_;

    float focusTimer_ = 0.0f;
    float focusRatio_ = 0.0f;
    float reticleAlpha_ = 0.0f;
    bool wasAiming_ = false;
    bool isEnemyAtCenter_ = false;

    /// レティクルの下の弾の切り替えのボタン
    void DrawAmmoHint(bool isIncendiary, float centerX, float centerY);

    std::unique_ptr<FS::Text> normalNameText_;
    std::unique_ptr<FS::Text> separatorText_;
    std::unique_ptr<FS::Text> incendiaryNameText_;
    std::unique_ptr<FS::Sprite> switchIcon_;
    std::string normalAmmoName_ = "通常弾";
    std::string incendiaryAmmoName_ = "焼夷弾";
    float hintNameGap_ = 8.0f;
    float hintInactiveOpacity_ = 0.35f;
    float hintOffsetY_ = 70.0f;
    float hintFontSize_ = 22.0f;
    float hintIconSize_ = 30.0f;
    float hintIconGap_ = 6.0f;
    /// 濃く出しておく秒数と、薄くなるまでの秒数
    float hintHoldTime_ = 2.5f;
    float hintFadeTime_ = 0.6f;
    float hintDimOpacity_ = 0.3f;
    float hintTimer_ = 0.0f;
    bool wasIncendiary_ = false;

    /// レティクルの右に、弾倉の弾を1発1粒で弧に並べる
    void DrawAmmoPips(bool isIncendiary, float centerX, float centerY);
    int ammo_ = 0;
    int magazineSize_ = 0;
    bool isReloading_ = false;
    float reloadProgress_ = 0.0f;
    float blinkTimer_ = 0.0f;
    float pipRadius_ = 52.0f;
    float pipSize_ = 5.0f;
    /// 粒の間の角度と、並べる範囲の最大の角度
    float pipAngleStep_ = 9.0f;
    float pipMaxSpread_ = 110.0f;
    /// 残りが装弾数のこの割合以下になったら赤くする
    float lowAmmoRatio_ = 0.3f;
    FS::Vector4 lowAmmoColor_ = { 1.0f, 0.25f, 0.2f, 1.0f };
    FS::Vector4 emptyPipColor_ = { 1.0f, 1.0f, 1.0f, 0.25f };
    float lowAmmoBlinkSpeed_ = 6.0f;
};
