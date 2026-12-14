#include "pch.h"
#include "FrameLimiter.h"
#include "Logger.h"

// 古い Windows SDK には無いので、値を自分で決めておく
#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif

namespace FS
{

namespace
{

using Clock = std::chrono::steady_clock;

// 59Hz や 119Hz と出るモニターがあるので、整数倍かを見るときに 1Hz のずれは許す
constexpr int kRefreshRateTolerance = 1;
// Present に渡せる VSync の回数の上限
constexpr int kMaxSyncInterval = 4;
// タイマーで寝ると少し遅れて起きるので、最後のこの時間は時刻を見ながら待つ
constexpr auto kSpinDuration = std::chrono::microseconds(500);

// 分からなければ 0 を返す
int GetRefreshRate(HWND hwnd)
{
    MONITORINFOEXW monitorInfo = {};
    monitorInfo.cbSize = sizeof(monitorInfo);
    if (!GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTOPRIMARY), &monitorInfo))
    {
        return 0;
    }

    DEVMODEW mode = {};
    mode.dmSize = sizeof(mode);
    if (!EnumDisplaySettingsW(monitorInfo.szDevice, ENUM_CURRENT_SETTINGS, &mode))
    {
        return 0;
    }

    // 0 と 1 は「ハードウェアの既定」という意味で、実際の値ではない
    return mode.dmDisplayFrequency > 1 ? static_cast<int>(mode.dmDisplayFrequency) : 0;
}

}

FrameLimiter::FrameLimiter(int targetFPS)
    : targetFPS_(targetFPS)
{
}

void FrameLimiter::Initialize(HWND hwnd)
{
    // タイマーの精度を 1ms にして、寝すぎを減らす
    timeBeginPeriod(1);

    // 高精度のタイマーは Windows 10 1803 からなので、作れないときは普通のタイマーにする
    waitTimer_ = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    if (!waitTimer_)
    {
        waitTimer_ = CreateWaitableTimerExW(nullptr, nullptr, 0, TIMER_ALL_ACCESS);
    }

    syncInterval_ = 1;
    isWaitEnabled_ = false;
    if (targetFPS_ <= 0)
    {
        LOG_INFO("目標の FPS が 0 以下なので、モニターのリフレッシュレートで回す");
        return;
    }

    frameDuration_ = std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(1.0 / targetFPS_));
    nextFrameTime_ = Clock::now() + frameDuration_;

    // 自分で待ってから VSync も待つと、VSync を 1 回逃してカクつくことがある
    // 整数倍なら VSync を待つ回数で目標に合わせ、自分では待たない
    const int refreshRate = GetRefreshRate(hwnd);
    const int multiple = static_cast<int>(std::lround(static_cast<double>(refreshRate) / targetFPS_));
    if (multiple >= 1 && multiple <= kMaxSyncInterval &&
        std::abs(refreshRate - multiple * targetFPS_) <= kRefreshRateTolerance)
    {
        syncInterval_ = static_cast<uint32_t>(multiple);
        LOG_INFO("リフレッシュレート {} Hz、目標 {} FPS なので、VSync {} 回ごとに出す", refreshRate, targetFPS_, multiple);
        return;
    }

    // 144Hz と 60fps のように割り切れないときは、VSync 1 回ずつで出しながら自分で待つ
    isWaitEnabled_ = true;
    if (refreshRate > 0)
    {
        LOG_INFO("リフレッシュレート {} Hz、目標 {} FPS で割り切れないので、自分で待って合わせる", refreshRate, targetFPS_);
    }
    else
    {
        LOG_INFO("リフレッシュレートが分からないので、目標 {} FPS に自分で待って合わせる", targetFPS_);
    }
}

void FrameLimiter::Finalize()
{
    if (waitTimer_)
    {
        CloseHandle(waitTimer_);
        waitTimer_ = nullptr;
    }

    // タイマー精度を元に戻す
    timeEndPeriod(1);
}

void FrameLimiter::WaitNextFrame()
{
    if (!isWaitEnabled_)
    {
        return;
    }

    SleepUntil(nextFrameTime_);

    // 待ち終わった時刻ではなく前の目標から数えるので、待ちの誤差が積み重ならない
    nextFrameTime_ += frameDuration_;

    // 重くて 1 フレーム以上遅れたときは、取り戻そうと待たずに何フレームも続けて回らないように数え直す
    const Clock::time_point now = Clock::now();
    if (now > nextFrameTime_)
    {
        nextFrameTime_ = now + frameDuration_;
    }
}

void FrameLimiter::SleepUntil(Clock::time_point time)
{
    const Clock::duration sleepDuration = time - Clock::now() - kSpinDuration;
    if (waitTimer_ && sleepDuration > Clock::duration::zero())
    {
        // 負の値は今からの時間
        // 単位は 100 ナノ秒
        using HundredNanoseconds = std::chrono::duration<LONGLONG, std::ratio<1, 10'000'000>>;
        LARGE_INTEGER dueTime = {};
        dueTime.QuadPart = -std::chrono::duration_cast<HundredNanoseconds>(sleepDuration).count();
        if (SetWaitableTimer(waitTimer_, &dueTime, 0, nullptr, nullptr, FALSE))
        {
            WaitForSingleObject(waitTimer_, INFINITE);
        }
    }

    while (Clock::now() < time)
    {
        std::this_thread::yield();
    }
}

}
