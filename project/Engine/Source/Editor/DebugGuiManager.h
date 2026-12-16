#pragma once
#include "Vector.h"

namespace FS
{

class LightManager;
class DebugCamera;
class Engine;
class ShaderDescriptorHeap;
class PropertyBinder;

/// 全体のデバッグ情報のウィンドウと、ゲームの絵を出すSceneのウィンドウを出す
class DebugGuiManager
{
public:
    DebugGuiManager();
    ~DebugGuiManager(); 

    void Initialize(Engine* engine, LightManager* lightManager, DebugCamera* debugCamera);
    void Update();

    void BeginSceneView(ShaderDescriptorHeap* shaderDescriptorHeap, uint32_t srvIndexToShow);
    void EndSceneView();

private:
    Engine* engine_ = nullptr;
    LightManager* lightManager_ = nullptr;
    DebugCamera* debugCamera_ = nullptr;

    /// フレームの途中で表示が切り替わっても、Beginした回だけEndするために覚えておく
    bool isSceneViewBegun_ = false;

    bool isGpuProfilerOpen_ = false;
    bool isBufferViewerOpen_ = false;
    bool isRenderStatisticsOpen_ = false;
    bool isLogOpen_ = false;
    bool isPerformanceOverlayVisible_ = true;

    /// 光源などエンジン全体の設定をEngineGlobal.jsonに保存する
    std::unique_ptr<PropertyBinder> engineBinder_;

    // 平行光源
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
    /// FPSと1フレームの時間、GPUの時間を1行に出す
    void DrawPerformanceSummary();
    /// チェックを名前の長さに合わせて横に並べ、入りきらなければ折り返す
    void DrawToggleGrid(std::span<const ToggleItem> items);
    /// カリングを止める操作と、描画の統計のウィンドウを出す
    void DrawRenderStatisticsWindow();
    /// Sceneの右上にFPSとGPUの時間を重ねる
    void DrawPerformanceOverlay(const ImVec2& sceneMin, const ImVec2& sceneMax);
    /// Sceneの絵の上に、Gizmoの切り替えと表示とデバッグカメラのメニューを出す
    void DrawSceneMenuBar();
    /// 移動と回転と拡大のボタンを並べ、選んでいるものを目立たせる
    void DrawGizmoOperationButtons();
    /// デバッグ描画とスプライトと性能の表示を切り替える
    void DrawDisplayMenu();
    /// デバッグカメラのオンとオフと速さ
    void DrawDebugCameraMenu();
};

}