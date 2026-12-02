#include "pch.h"
#include "ShakeEffect.h"
#include "MathUtils.h"
#include "TimeManager.h"

namespace FS
{

void ShakeEffect::Start(float duration, float intensity)
{
    duration_ = duration;
    intensity_ = intensity;
    timer_ = 0.0f;
    isActive_ = true;
    offset_ = { 0.0f, 0.0f, 0.0f };
}

void ShakeEffect::Update()
{
    if (!isActive_)
    {
        return;
    }

    // ポーズで時間が止まっているあいだは、揺れも止める
    const float deltaTime = TimeManager::GetInstance().GetDeltaTime();
    if (deltaTime <= 0.0f)
    {
        return;
    }

    timer_ += deltaTime;
    if (timer_ >= duration_)
    {
        isActive_ = false;
        offset_ = { 0.0f, 0.0f, 0.0f };
        return;
    }

    // 時間とともに弱める
    const float strength = intensity_ * (1.0f - timer_ / duration_);
    offset_ =
    {
        Math::RandomFloat(-1.0f, 1.0f) * strength,
        Math::RandomFloat(-1.0f, 1.0f) * strength,
        Math::RandomFloat(-1.0f, 1.0f) * strength
    };
}

}
