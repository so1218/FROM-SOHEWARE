#pragma once

namespace FS
{

/// パスごとの GPU 時間をタイムスタンプで測る
class GpuProfiler
{
public:
    static constexpr uint32_t kInvalidScope = UINT32_MAX;

    GpuProfiler();
    ~GpuProfiler();

    void Initialize(ID3D12Device* device, ID3D12CommandQueue* commandQueue);

    /// GPU が終えたフレームの値を取り込み、このフレームの計測を始める
    void BeginFrame(uint64_t completedFenceValue);
    /// name は文字列リテラルを渡す
    /// 読み返すまで指したまま持つ
    uint32_t BeginScope(ID3D12GraphicsCommandList* commandList, const char* name);
    void EndScope(ID3D12GraphicsCommandList* commandList, uint32_t scopeIndex);
    /// コマンドリストを閉じる前に、測った値を読み返し用のバッファへ写す
    void ResolveFrame(ID3D12GraphicsCommandList* commandList);
    /// ResolveFrame を含むコマンドを送ったあと、そのフェンスの値を渡す
    void OnFrameSubmitted(uint64_t fenceValue);

    void DebugGui(bool* isOpen);
    /// 1 フレーム全体の平均 (ms)
    /// まだ測れていなければ 0
    float GetFrameMilliseconds() const;

private:
    static constexpr uint32_t kMaxScopes = 64;
    /// 今は CPU が毎フレーム GPU を待つが、待たなくなっても書き込み中の値を読まないように枠を分ける
    static constexpr uint32_t kFrameSlotCount = 3;
    static constexpr uint32_t kHistoryCount = 120;
    /// 平均に今の値を混ぜる割合
    /// 10 フレームほどでなじむ
    static constexpr float kAverageBlend = 0.1f;

    struct Scope
    {
        const char* name = nullptr;
        uint32_t depth = 0;
        bool isEnded = false;
    };

    enum class SlotState
    {
        Free,
        Recording,
        /// 読み返し用のバッファへ写すコマンドは積んだが、まだ送っていない
        Resolved,
        /// 送ったので、フェンスの値まで GPU が終えたら読める
        Submitted,
    };

    struct FrameSlot
    {
        std::array<Scope, kMaxScopes> scopes{};
        uint32_t scopeCount = 0;
        uint64_t frameNumber = 0;
        uint64_t fenceValue = 0;
        SlotState state = SlotState::Free;
    };

    struct ScopeResult
    {
        std::string name;
        uint32_t depth = 0;
        float lastMilliseconds = 0.0f;
        float averageMilliseconds = 0.0f;
    };

    static uint32_t CalculateQueryIndex(uint32_t slotIndex, uint32_t scopeIndex, bool isEnd);
    void ReadSlot(const FrameSlot& slot, uint32_t slotIndex);
    void PushFrameHistory(float milliseconds);

    Microsoft::WRL::ComPtr<ID3D12QueryHeap> queryHeap_;
    Microsoft::WRL::ComPtr<ID3D12Resource> readbackBuffer_;
    /// 1 秒あたりのタイムスタンプの数
    uint64_t timestampFrequency_ = 0;

    std::array<FrameSlot, kFrameSlotCount> slots_{};
    uint32_t currentSlot_ = 0;
    uint64_t frameNumber_ = 0;
    uint32_t currentDepth_ = 0;
    bool isRecording_ = false;

    std::vector<ScopeResult> results_;
    std::array<float, kHistoryCount> frameHistory_{};
    uint32_t historyOffset_ = 0;
    uint32_t historyCount_ = 0;
    bool isPaused_ = false;
};

/// 囲んだ範囲の GPU 時間を測る
/// profiler が null なら何もしない
class GpuProfileScope
{
public:
    GpuProfileScope(GpuProfiler* profiler, ID3D12GraphicsCommandList* commandList, const char* name);
    ~GpuProfileScope();

    GpuProfileScope(const GpuProfileScope&) = delete;
    GpuProfileScope& operator=(const GpuProfileScope&) = delete;

private:
    GpuProfiler* profiler_ = nullptr;
    ID3D12GraphicsCommandList* commandList_ = nullptr;
    uint32_t scopeIndex_ = GpuProfiler::kInvalidScope;
};

}
