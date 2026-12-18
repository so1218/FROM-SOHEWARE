#pragma once

namespace FS
{

/// カリングの前と後の数と、シーンを描く間のGPUの統計を集める
class RenderStatistics
{
public:
    enum class Category : uint32_t
    {
        Model,
        Tree,
        Grass,
        Foliage,
        Count,
    };

    enum class CountKind : uint32_t
    {
        /// カリングにかけた数
        Candidate,
        /// カリングを通って描いた数
        Drawn,
        Count,
    };

    RenderStatistics();
    ~RenderStatistics();

    void Initialize(ID3D12Device* device);
    /// falseの間は数えず、GPUへの読み返しのコマンドも積まない
    void SetEnabled(bool isEnabled) { isEnabled_ = isEnabled; }

    /// GPUが終えたフレームの値を取り込み、このフレームの集計を始める
    void BeginFrame(uint64_t completedFenceValue);
    /// CPUで数えた数を足す
    void AddCpuCount(Category category, CountKind kind, uint64_t count);
    /// GPUのバッファに書かれた数を写して足す
    void CopyGpuCount(ID3D12GraphicsCommandList* commandList, Category category, CountKind kind,
        ID3D12Resource* source, uint64_t sourceOffset, uint32_t elementCount, uint32_t stride, uint32_t fieldOffset,
        D3D12_RESOURCE_STATES stateBefore);
    /// 囲んだ間にGPUが処理した三角形やピクセルの数を測る
    void BeginPipelineStatistics(ID3D12GraphicsCommandList* commandList);
    void EndPipelineStatistics(ID3D12GraphicsCommandList* commandList);
    /// コマンドリストを閉じる前に、測った値を読み返し用のバッファへ写す
    void ResolveFrame(ID3D12GraphicsCommandList* commandList);
    /// ResolveFrameを含むコマンドを送ったあと、そのフェンスの値を渡す
    void OnFrameSubmitted(uint64_t fenceValue);

    /// ウィンドウの中身だけを描き、screenWidthとscreenHeightは重ね塗りの割合に使う
    void DrawGui(uint32_t screenWidth, uint32_t screenHeight) const;

private:
    static constexpr uint32_t kCategoryCount = static_cast<uint32_t>(Category::Count);
    static constexpr uint32_t kKindCount = static_cast<uint32_t>(CountKind::Count);
    /// 今はCPUが毎フレームGPUを待つが、待たなくなっても書き込み中の値を読まないように枠を分ける
    static constexpr uint32_t kFrameSlotCount = 3;
    /// 1フレームで写せるバイト数と回数
    static constexpr uint32_t kCounterBytesPerSlot = 16 * 1024;
    static constexpr uint32_t kMaxCopiesPerSlot = 64;

    struct Counts
    {
        std::array<std::array<uint64_t, kKindCount>, kCategoryCount> values{};
        std::array<std::array<bool, kKindCount>, kCategoryCount> hasValue{};

        void Add(Category category, CountKind kind, uint64_t count);
    };

    struct GpuCopy
    {
        Category category = Category::Model;
        CountKind kind = CountKind::Candidate;
        uint32_t readbackOffset = 0;
        uint32_t elementCount = 0;
        uint32_t stride = 0;
        uint32_t fieldOffset = 0;
    };

    enum class SlotState
    {
        Free,
        Recording,
        /// 読み返し用のバッファへ写すコマンドは積んだが、まだ送っていない
        Resolved,
        /// 送ったので、フェンスの値までGPUが終えたら読める
        Submitted,
    };

    struct FrameSlot
    {
        Counts cpuCounts;
        std::array<GpuCopy, kMaxCopiesPerSlot> copies{};
        uint32_t copyCount = 0;
        uint32_t writtenBytes = 0;
        bool hasPipelineStatistics = false;
        uint64_t frameNumber = 0;
        uint64_t fenceValue = 0;
        SlotState state = SlotState::Free;
    };

    uint64_t CalculateCounterOffset(uint32_t slotIndex) const;
    uint64_t CalculatePipelineStatisticsOffset(uint32_t slotIndex) const;
    void ReadSlot(const FrameSlot& slot, uint32_t slotIndex);

    Microsoft::WRL::ComPtr<ID3D12QueryHeap> pipelineQueryHeap_;
    Microsoft::WRL::ComPtr<ID3D12Resource> readbackBuffer_;

    std::array<FrameSlot, kFrameSlotCount> slots_{};
    uint32_t currentSlot_ = 0;
    uint64_t frameNumber_ = 0;
    bool isEnabled_ = false;
    bool isRecording_ = false;
    bool isPipelineQueryActive_ = false;

    Counts latestCounts_;
    D3D12_QUERY_DATA_PIPELINE_STATISTICS latestPipelineStatistics_{};
    bool hasLatestPipelineStatistics_ = false;
};

}
