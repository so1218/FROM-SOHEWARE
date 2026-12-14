#pragma once

namespace FS
{

/// 目標のFPSになるように、VSyncの回数と待つ時間を決める
class FrameLimiter
{
public:
    /// 0以下ならモニターのリフレッシュレートで回す
    explicit FrameLimiter(int targetFPS = 60);

    void Initialize(HWND hwnd);
    void Finalize();

    void WaitNextFrame();

    /// PresentのSyncIntervalにそのまま渡す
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
