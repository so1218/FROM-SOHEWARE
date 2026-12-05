#include "pch.h"
#include "ScreenFader.h"
#include "Engine.h"
#include "UIEase.h"

using namespace FS;

ScreenFader::ScreenFader(Engine* engine)
{
    blackout_ = std::make_unique<Sprite>(engine);
    blackout_->SetScreenAnchor({ 0.0f, 0.0f });
    blackout_->SetAnchorPoint({ 0.0f, 0.0f });
    blackout_->SetLayerOrder(49);
}

void ScreenFader::BindProperties(PropertyBinder& binder, float fadeOutTime, float holdTime, float fadeInTime)
{
    binder.Bind("FadeOutTime", &fadeOutTime_, fadeOutTime, 0.01f, 0.01f, 5.0f);
    binder.Bind("HoldTime", &holdTime_, holdTime, 0.01f, 0.0f, 5.0f);
    binder.Bind("FadeInTime", &fadeInTime_, fadeInTime, 0.01f, 0.01f, 5.0f);
}

void ScreenFader::DrawProperties(PropertyBinder& binder)
{
    binder.Draw("FadeOutTime", "暗くなるまで (秒)");
    binder.Draw("HoldTime", "真っ暗なまま待つ時間 (秒)");
    binder.Draw("FadeInTime", "明けるまで (秒)");
}

void ScreenFader::Start()
{
    isBlackedOut_ = false;
    ChangePhase(Phase::FadeOut);
}

void ScreenFader::Cancel()
{
    isBlackedOut_ = false;
    ChangePhase(Phase::Idle);
}

void ScreenFader::ChangePhase(Phase phase)
{
    phase_ = phase;
    phaseTimer_ = 0.0f;
}

void ScreenFader::Update(float deltaTime)
{
    if (phase_ == Phase::Idle)
    {
        return;
    }
    phaseTimer_ += deltaTime;

    switch (phase_)
    {
    case Phase::FadeOut:
        if (phaseTimer_ >= fadeOutTime_)
        {
            isBlackedOut_ = true;
            ChangePhase(Phase::Hold);
        }
        break;

    case Phase::Hold:
        if (phaseTimer_ >= holdTime_)
        {
            ChangePhase(Phase::FadeIn);
        }
        break;

    case Phase::FadeIn:
        if (phaseTimer_ >= fadeInTime_)
        {
            ChangePhase(Phase::Idle);
        }
        break;

    case Phase::Idle:
        break;
    }
}

bool ScreenFader::TakeBlackedOut()
{
    const bool isBlackedOut = isBlackedOut_;
    isBlackedOut_ = false;
    return isBlackedOut;
}

float ScreenFader::GetOpacity() const
{
    switch (phase_)
    {
    case Phase::FadeOut:
        return UIEase::SmoothStep01(UIEase::Ratio(phaseTimer_, fadeOutTime_));
    case Phase::Hold:
        return 1.0f;
    case Phase::FadeIn:
        return 1.0f - UIEase::SmoothStep01(UIEase::Ratio(phaseTimer_, fadeInTime_));
    case Phase::Idle:
        break;
    }
    return 0.0f;
}

float ScreenFader::GetRemainingTime() const
{
    switch (phase_)
    {
    case Phase::FadeOut:
        return std::max(fadeOutTime_ - phaseTimer_, 0.0f) + holdTime_ + fadeInTime_;
    case Phase::Hold:
        return std::max(holdTime_ - phaseTimer_, 0.0f) + fadeInTime_;
    case Phase::FadeIn:
        return std::max(fadeInTime_ - phaseTimer_, 0.0f);
    case Phase::Idle:
        break;
    }
    return 0.0f;
}

void ScreenFader::Draw()
{
    const float opacity = GetOpacity();
    if (opacity <= 0.0f)
    {
        return;
    }
    blackout_->SetSize({ Engine::GetUIWidth(), Engine::GetUIHeight() });
    blackout_->SetColor({ 0.0f, 0.0f, 0.0f, opacity });
    blackout_->Draw();
}
