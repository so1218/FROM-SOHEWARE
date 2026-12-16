#pragma once
#include "GameObject.h"
#include "PropertyBinder.h"
#include "Sprite.h"
#include "Text.h"
#include "ScreenFader.h"

/// 倒れたときにスローとDeathの文字を出し、暗転して遊び直させる
class GameOverScreen : public FS::GameObject
{
public:
    explicit GameOverScreen(FS::Engine* engine);

    void Initialize() override;
    void Update() override;
    void Draw() override;
    void DebugGui() override;

    /// 倒れた瞬間に呼ぶ
    void Begin();
    /// 途中でやめて何も出していない状態に戻す
    void Cancel();

    /// 画面が真っ暗になった瞬間に一度だけtrueを返す
    bool TakeRestartRequest();
    /// 暗転が明けきるまでの残り時間
    float GetFadeRemainingTime() const { return fader_.GetRemainingTime(); }

private:
    enum class Phase
    {
        Hidden,
        Dying,
        Revealed,
        Restarting,
    };

    void ChangePhase(Phase phase);
    void UpdateTimeScale();
    void ApplyVignette();
    void DrawDeathText(float opacity);
    void DrawPrompt(float opacity);

    FS::Engine* engine_ = nullptr;
    std::unique_ptr<FS::PropertyBinder> binder_;

    std::unique_ptr<FS::Sprite> dimOverlay_;
    std::unique_ptr<FS::Text> deathText_;
    std::unique_ptr<FS::Text> echoText_;
    std::unique_ptr<FS::Sprite> keyIcon_;
    std::unique_ptr<FS::Sprite> buttonIcon_;
    std::unique_ptr<FS::Text> separatorText_;
    std::unique_ptr<FS::Text> promptText_;
    ScreenFader fader_;

    Phase phase_ = Phase::Hidden;
    float phaseTimer_ = 0.0f;
    float deathTimer_ = 0.0f;    
    float revealTimer_ = 0.0f;    
    bool isRestartRequested_ = false;
    bool isSlowMotionActive_ = false;
    float timeScaleBeforeDeath_ = 1.0f;

    // 倒れた直後
    float slowMotionScale_ = 0.3f;
    float slowMotionTime_ = 1.2f;
    FS::Vector4 dimColor_ = { 0.0f, 0.0f, 0.0f, 0.55f };
    float dimTime_ = 1.5f;
    float vignetteAmount_ = 0.8f;
    FS::Vector3 vignetteColor_ = { 0.12f, 0.0f, 0.0f };

    // Deathの文字
    float deathTextDelay_ = 1.8f;
    float deathTextFontSize_ = 150.0f;
    float deathTextOffsetY_ = -20.0f;
    FS::Vector4 deathTextColor_ = { 0.72f, 0.04f, 0.03f, 1.0f };
    FS::Vector4 deathTextGlowColor_ = { 0.45f, 0.0f, 0.0f, 0.8f };
    float deathTextGlowSoftness_ = 12.0f;
    float deathTextStartScale_ = 1.35f;
    float deathTextSettleTime_ = 0.6f;
    float deathTextFadeTime_ = 0.3f;
    float deathTextDrift_ = 0.04f;
    float deathTextDriftTime_ = 6.0f;
    float echoScale_ = 1.9f;
    float echoTime_ = 1.1f;
    float echoOpacity_ = 0.45f;
    float deathTextSoundVolume_ = 0.7f;

    // 再開の案内
    float promptDelay_ = 1.4f;
    float promptFadeTime_ = 0.5f;
    float promptOffsetY_ = 210.0f;
    float promptFontSize_ = 24.0f;
    float promptIconSize_ = 34.0f;
    float promptSpacing_ = 8.0f;
    FS::Vector4 promptColor_ = { 1.0f, 1.0f, 1.0f, 0.85f };
};
