#pragma once
#include "Vector.h"

namespace FS
{

class LightManager;
class DebugCamera;
class Engine;
class SRVManager;
class PropertyBinder;

class DebugGuiManager
{
public:
    DebugGuiManager();
    ~DebugGuiManager(); 

    void Initialize(Engine* engine, LightManager* lightManager, DebugCamera* debugCamera);
    void Update();

    void BeginSceneView(SRVManager* srvManager, uint32_t srvIndexToShow);
    void EndSceneView();

private:
    Engine* engine_ = nullptr;
    LightManager* lightManager_ = nullptr;
    DebugCamera* debugCamera_ = nullptr;

    /// フレームの途中で表示が切り替わっても、Begin した回だけ End するために覚えておく
    bool isSceneViewBegun_ = false;

    bool isGpuProfilerOpen_ = false;
    bool isBufferViewerOpen_ = false;
    bool isRenderStatisticsOpen_ = false;
    bool isLogOpen_ = false;
    bool isPerformanceOverlayVisible_ = true;

    /// エンジン全体のプロパティバインダー
    std::unique_ptr<PropertyBinder> engineBinder_;

    // 光源設定
    Vector3 directionalLightDirection_ = { 0.0f, -1.0f, 0.0f };
    Vector4 directionalLightColor_ = { 1.0f, 1.0f, 1.0f, 1.0f };
    float directionalLightIntensity_ = 1.0f;

    void DrawRenderSettings();
    /// チェックで切り替える項目
    struct ToggleItem
    {
        const char* label;
        bool isOn;
        std::function<void(bool)> setOn;
        const char* tooltip;
    };
    /// FPS・1 フレームの時間・GPU の時間を出す
    void DrawPerformanceSummary();
    /// チェックを名前の長さに合わせて横に並べ、入りきらなければ折り返す
    void DrawToggleGrid(std::span<const ToggleItem> items);
    void DrawTimeSettings();
    /// カリングを止める操作と、描画の統計
    void DrawRenderStatisticsWindow();
    /// Scene の右上に FPS と GPU の時間を重ねる
    void DrawPerformanceOverlay(const ImVec2& sceneMin, const ImVec2& sceneMax);
};

}