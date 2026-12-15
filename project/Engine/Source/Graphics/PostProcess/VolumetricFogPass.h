#pragma once
#include "PostEffectPass.h"
#include "PSOManager.h"
#include "NoiseTextureGenerator.h"

namespace FS
{

class Terrain;

/// 画面を区切ったフロクセルに霧の光と濃さを入れ、手前から積み上げて画面の霧を作る
class VolumetricFogPass : public PostEffectPass
{
public:
    void Initialize(Engine* engine, uint32_t width, uint32_t height, PSOManager* psoManager);
    void Execute(ID3D12GraphicsCommandList* commandList, const PostEffectContext& context,
        D3D12_GPU_DESCRIPTOR_HANDLE overrideInput = { 0 }) override;

    /// 置いた霧の数を0に戻す
    void BeginFrame();

    VolumetricFogSettings* GetSettings() { return settings_; }

    /// 霧の押しのけの設定
    struct InteractionSettings
    {
        bool isEnabled = true;
        // プレイヤーなどの通った跡 
        float trailThreshold = 0.85f;
        float trailCarve = 0.9f;
        float trailWarp = 1.5f;
        float trailSwirl = 2.0f;
        float trailHeight = 2.5f;
        float rimBoost = 0.3f;
        /// 跡のある所だけ、前のフレームと混ぜるときの今のフレームの重みを上げる
        float trailResponseWeight = 0.35f;
        // 渦の乱れ
        float swirlTurbulence = 1.5f;
        float carveBreakup = 0.35f;
        float turbulenceScale = 0.35f;
        float turbulenceSpeed = 0.4f;
    };
    InteractionSettings& GetInteractionSettings() { return interactionSettings_; }

    /// エディタで編集する、置いた霧の設定
    struct FogVolumeData
    {
        int type = 0;
        Vector3 position = { 0.0f, 0.0f, 0.0f };
        Vector3 rotation = { 0.0f, 0.0f, 0.0f };
        Vector3 scale = { 10.0f, 10.0f, 10.0f };

        Vector3 color = { 1.0f, 1.0f, 1.0f };
        float density = 1.0f;

        Vector3 noiseScale = { 0.1f, 0.1f, 0.1f };
        float noiseIntensity = 0.5f;

        Vector3 windDirection = { 1.0f, 0.0f, 0.0f };
        float windSpeed = 0.2f;

        float blendDistance = 0.2f;

        float coverage = 0.5f;
        float erosion = 0.2f;
        float noiseFeather = 0.3f;

        float distortionAmount = 0.15f;
        float heightFalloff = 0.0f;

        bool isVisible = true;
    };

    /// 置いた霧を、このフレームの描画に加え、上限を超えたらfalseを返す
    bool SubmitFogVolume(const FogVolumeData& volumeData);

    std::vector<FogVolumeData>& GetFogVolumesData() { return editorVolumes_; }

    /// 高さの霧を沿わせる地形を渡し、呼ばないフレームは世界の高さだけで決めるので毎フレーム呼ぶ
    void SubmitGroundTerrain(const Terrain& terrain);

    /// バッファビューアーで見る段階
    enum class DebugFroxelStage
    {
        Inject,
        Filtered,
        TemporalResolved,
        Accumulated,
    };
    struct DebugFroxel
    {
        ID3D12Resource* resource = nullptr;
        uint32_t srvIndex = 0;
    };
    /// まだ一度もExecuteしていなければresourceはnull
    DebugFroxel GetDebugFroxel(DebugFroxelStage stage) const;
    uint32_t GetFroxelDepth() const { return kFroxelDepth; }

private:
    /// フロクセルの数で、横と縦は画面の比率に合わせ、奥行きは指数で分ける
    static constexpr uint32_t kFroxelWidth = 160;
    static constexpr uint32_t kFroxelHeight = 90;
    static constexpr uint32_t kFroxelDepth = 64;

    /// 霧の濃淡に使う3Dノイズの1辺の大きさ
    static constexpr uint32_t kNoiseResolution = 64;

    struct FroxelTexture
    {
        Microsoft::WRL::ComPtr<ID3D12Resource> resource;
        uint32_t srvIndex = 0;
        uint32_t uavIndex = 0;
    };

    FroxelTexture CreateFroxelTexture(ID3D12Device* device, D3D12_RESOURCE_STATES initialState, const wchar_t* name);

    PSOManager* psoManager_ = nullptr;
    GeneratedTextureData noiseTexture_;

    Microsoft::WRL::ComPtr<ID3D12Resource> constantBuffer_;
    VolumetricFogSettings* settings_ = nullptr;

    Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> passHeap_;

    FroxelTexture injectTexture_; // 各フロクセルの光と濃さ
    FroxelTexture filteredTexture_; // となりとならしたもの
    FroxelTexture historyTextures_[2]; // 前のフレームと混ぜたもの
    FroxelTexture accumulateTexture_; // 手前から積み上げたもの

    uint32_t frameCounter_ = 0;

    Microsoft::WRL::ComPtr<ID3D12Resource> volumeConstantBuffer_;
    FogVolumeBuffer* volumeBuffer_ = nullptr;
    std::vector<FogVolumeData> editorVolumes_;

    /// SubmitGroundTerrainで渡された地形の高さの地図
    uint32_t terrainHeightMapSrvIndex_ = 0;

    /// 霧の押しのけの値をGPUに渡す
    void UpdateInteractionData();

    InteractionSettings interactionSettings_;
    Microsoft::WRL::ComPtr<ID3D12Resource> interactionConstantBuffer_;
    FogInteractionData* interactionData_ = nullptr;
};

}
