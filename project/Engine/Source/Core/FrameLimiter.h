#pragma once

namespace FS
{

/// 目標の FPS に合わせる
/// モニターのリフレッシュレートが目標の整数倍なら VSync だけで合わせ、
/// そうでないときだけ自分で待つ
class FrameLimiter
{
public:
    /// 0 以下なら目標なし (VSync だけ)
    explicit FrameLimiter(int targetFPS = 60);

    void Initialize(HWND hwnd);
    void Finalize();

    void WaitNextFrame();

    /// Present に渡す値
    /// 目標 60fps で 120Hz のモニターなら 2
    uint32_t GetSyncInterval() const { return syncInterval_; }

private:
    void SleepUntil(std::chrono::steady_clock::time_point time);

    int targetFPS_ = 60;
    std::chrono::steady_clock::duration frameDuration_{};
    std::chrono::steady_clock::time_point nextFrameTime_;

    uint32_t syncInterval_ = 1;
    bool isWaitEnabled_ = false;
    HANDLE waitTimer_ = nullptr;
};

}
