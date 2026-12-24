#include "pch.h"
#include "TimeManager.h"

namespace FS
{

TimeManager& TimeManager::GetInstance()
{
    static TimeManager instance;
    return instance;
}

void TimeManager::Initialize()
{
    startTime_ = Clock::now();
    previousTime_ = startTime_;
    pausedDuration_ = Clock::duration::zero();
    deltaTime_ = 0.0f;
    totalTime_ = 0.0f;
    fps_ = 0.0f;
    isPaused_ = false;
    averageFps_ = 0.0f;
    frameCount_ = 0;
    timeElapsedForFps_ = 0.0f;
}

void TimeManager::Update()
{
    auto currentTime = Clock::now();

    if (isPaused_)
    {
        if (pauseStartTime_ == Clock::time_point{})
        {
            pauseStartTime_ = currentTime;
        }

        deltaTime_ = 0.0f;
        fps_ = 0.0f;

        return;
    }
    else
    {
        // ポーズしていた時間はtotalTimeに数えない
        if (pauseStartTime_ != Clock::time_point{})
        {
            pausedDuration_ += currentTime - pauseStartTime_;
            pauseStartTime_ = Clock::time_point{};

            previousTime_ = currentTime;
        }
    }

    std::chrono::duration<float> frameDuration = currentTime - previousTime_;
    std::chrono::duration<float> totalDuration = currentTime - startTime_ - pausedDuration_;

    // FPSの表示は、上限を付ける前の実際の時間で数える
    const float realDeltaTime = frameDuration.count();
    deltaTime_ = std::min(realDeltaTime, kMaxDeltaTime);
    totalTime_ = totalDuration.count();

    if (realDeltaTime > 0.0001f)
    {
        fps_ = 1.0f / realDeltaTime;
    }
    else
    {
        fps_ = 0.0f;
    }

    // 平均FPSは1秒ごとに更新する
    timeElapsedForFps_ += realDeltaTime;
    frameCount_++;

    if (timeElapsedForFps_ >= 1.0f)
    {
        averageFps_ = static_cast<float>(frameCount_) / timeElapsedForFps_;

        frameCount_ = 0;
        timeElapsedForFps_ -= 1.0f;
    }

    previousTime_ = currentTime;
}

}
