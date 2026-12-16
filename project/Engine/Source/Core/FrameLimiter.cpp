#include "pch.h"
#include "FrameLimiter.h"
#include "Logger.h"

// 古いWindows SDKには無いので、値を自分で決めておく
#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif

namespace FS
{

namespace
{

using Clock = std::chrono::steady_clock;

// 59Hzや119Hzと出るモニターがあるので、整数倍かを見るときに1Hzのずれは許す
constexpr int kRefreshRateTolerance = 1;
// Presentに渡せるVSyncの回数の上限
constexpr int kMaxSyncInterval = 4;
// タイマーで寝ると少し遅れて起きるので、最後のこの時間は時刻を見ながら待つ
constexpr auto kSpinDuration = std::chrono::microseconds(500);

// 分からなければ0を返す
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

    // 0と1は「ハードウェアの既定」という意味で、実際の値ではない
    return mode.dmDisplayFrequency > 1 ? static_cast<int>(mode.dmDisplayFrequency) : 0;
}

}

FrameLimiter::FrameLimiter(int targetFPS)
    : targetFPS_(targetFPS)
{
}

void FrameLimiter::Initialize(HWND hwnd)
{
    // タイマーの精度を1msにして、寝すぎを減らす
    timeBeginPeriod(1);

    // 高精度のタイマーはWindows 10 1803からなので、作れないときは普通のタイマーにする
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

    // 自分で待ってからVSyncも待つと、VSyncを1回逃してカクつくことがある
    // 整数倍ならVSyncを待つ回数で目標に合わせ、自分では待たない
    const int refreshRate = GetRefreshRate(hwnd);
    const int multiple = static_cast<int>(std::lround(static_cast<double>(refreshRate) / targetFPS_));
    if (multiple >= 1 && multiple <= kMaxSyncInterval &&
        std::abs(refreshRate - multiple * targetFPS_) <= kRefreshRateTolerance)
    {
        syncInterval_ = static_cast<uint32_t>(multiple);
        LOG_INFO("リフレッシュレート {} Hz、目標 {} FPS なので、VSync {} 回ごとに出す", refreshRate, targetFPS_, multiple);
        return;
    }

    // 144Hzと60fpsのように割り切れないときは、VSync 1回ずつで出しながら自分で待つ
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

    // 重くて1フレーム以上遅れたときは、取り戻そうと待たずに何フレームも続けて回らないように数え直す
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
        // 単位は100ナノ秒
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
