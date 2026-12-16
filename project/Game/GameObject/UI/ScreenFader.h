#pragma once
#include "PropertyBinder.h"
#include "Sprite.h"

/// 画面を暗くしてから明けさせ、真っ暗になった瞬間を知らせる
class ScreenFader
{
public:
    explicit ScreenFader(FS::Engine* engine);

    void BindProperties(FS::PropertyBinder& binder, float fadeOutTime, float holdTime, float fadeInTime);
    void DrawProperties(FS::PropertyBinder& binder);

    /// 暗くし始める
    void Start();
    /// 途中でやめて何も出していない状態に戻す
    void Cancel();
    void Update(float deltaTime);
    void Draw();

    /// 真っ暗になった瞬間に一度だけtrueを返す
    bool TakeBlackedOut();

    /// 暗くし始めてから明けきるまで
    bool IsRunning() const { return phase_ != Phase::Idle; }
    bool IsFadingOut() const { return phase_ == Phase::FadeOut; }
    bool IsFadingIn() const { return phase_ == Phase::FadeIn; }
    /// 明け始めてからの時間
    float GetFadeInElapsed() const { return IsFadingIn() ? phaseTimer_ : 0.0f; }
    float GetFadeInTime() const { return fadeInTime_; }
    /// 今の暗さ
    float GetOpacity() const;
    /// 明けきるまでの残り時間
    float GetRemainingTime() const;

private:
    enum class Phase
    {
        Idle,
        FadeOut,
        Hold,
        FadeIn,
    };

    void ChangePhase(Phase phase);

    std::unique_ptr<FS::Sprite> blackout_;
    Phase phase_ = Phase::Idle;
    float phaseTimer_ = 0.0f;
    bool isBlackedOut_ = false;

    float fadeOutTime_ = 0.9f;
    float holdTime_ = 0.5f;
    float fadeInTime_ = 1.0f;
};
