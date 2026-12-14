#pragma once

namespace FS
{

class Engine;
class ShadowMap;
class VolumetricFogPass;

/// 描画の途中のバッファを、見て分かる色の画像に直して ImGui に出す
class BufferViewer
{
public:
    enum class Source : int
    {
        Depth,
        Normal,
        ShadowMap,
        Froxel,
        InteractionMap,
    };

    /// Execute で読むもの
    struct Inputs
    {
        uint32_t depthSrvIndex = 0;
        uint32_t normalSrvIndex = 0;
        const ShadowMap* shadowMap = nullptr;
        const VolumetricFogPass* volumetricFogPass = nullptr;
        /// 無効にしたフレームはフロクセルを書いていない
        bool isVolumetricFogEnabled = false;
        // 地形が無いシーンでは 0
        uint32_t interactionSrvIndex = 0;
        uint32_t interactionWidth = 0;
        uint32_t interactionHeight = 0;
        float nearClip = 0.1f;
        float farClip = 1000.0f;
    };

    BufferViewer();
    ~BufferViewer();

    void Initialize(Engine* engine);
    /// ウィンドウが見えているフレームだけ変換する
    void Execute(ID3D12GraphicsCommandList* commandList, const Inputs& inputs);
    void DebugGui(bool* isOpen);
    /// このフレームで変換するか
    bool IsRequested() const { return isRequested_; }

private:
    /// 表示用の画像の 1 辺
    static constexpr uint32_t kOutputSize = 640;

    /// 変換する元
    struct Target
    {
        ID3D12Resource* resource = nullptr;
        uint32_t srvIndex = 0;
        const char* psoName = nullptr;
        D3D12_RESOURCE_STATES stateBefore = D3D12_RESOURCE_STATE_COMMON;
        /// コンピュートから読めない状態なら、読む間だけ移す
        bool needsTransition = false;
        uint32_t width = 0;
        uint32_t height = 0;
        uint32_t mode = 0;
        uint32_t sliceIndex = 0;
        float rangeMin = 0.0f;
        float rangeMax = 1.0f;
    };

    enum class Status
    {
        Idle,
        Drawn,
        Unavailable,
    };

    bool FindTarget(const Inputs& inputs, Target& target) const;
    void DrawSettings();
    void DrawSourceSettings();
    /// 空いている所に比率を保って収め、カーソルの下を拡大して見せる
    void DrawImage();

    Engine* engine_ = nullptr;

    Microsoft::WRL::ComPtr<ID3D12Resource> outputTexture_;
    uint32_t outputSrvIndex_ = 0;
    uint32_t outputUavIndex_ = 0;
    Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> passHeap_;
    /// 最後に書いた範囲 (px)
    uint32_t outputWidth_ = 0;
    uint32_t outputHeight_ = 0;
    /// 最後に変換した元の大きさ (px)
    /// カーソルの下の座標に使う
    uint32_t sourceWidth_ = 0;
    uint32_t sourceHeight_ = 0;
    Status status_ = Status::Idle;
    float lastNearClip_ = 0.0f;
    float lastFarClip_ = 0.0f;

    /// DebugGui で決め、Execute で使う
    bool isRequested_ = false;
    Source source_ = Source::Depth;
    // m
    float depthWhiteDistance_ = 150.0f;
    int shadowCascade_ = 0;
    float shadowRangeMin_ = 0.0f;
    float shadowRangeMax_ = 1.0f;
    int froxelStage_ = 2;
    int froxelSlice_ = 50;
    bool isFroxelAlphaShown_ = false;
    float froxelExposure_ = 4.0f;
    /// 1/m
    float froxelExtinctionMax_ = 0.1f;
};

}
