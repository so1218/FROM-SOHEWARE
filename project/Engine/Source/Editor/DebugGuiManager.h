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

    void DrawSelectedLightGizmo();

private:
    Engine* engine_ = nullptr;
    LightManager* lightManager_ = nullptr;
    DebugCamera* debugCamera_ = nullptr;

    // フレームの途中で表示が切り替わっても、Begin した回だけ End するために覚えておく
    bool isSceneViewBegun_ = false;

    // エンジン全体のプロパティバインダー
    std::unique_ptr<PropertyBinder> engineBinder_;

    // 光源設定
    Vector3 directionalLightDirection_ = { 0.0f, -1.0f, 0.0f };
    Vector4 directionalLightColor_ = { 1.0f, 1.0f, 1.0f, 1.0f };
    float directionalLightIntensity_ = 1.0f;

    void DrawRenderSettings();
    void DrawTimeSettings();
    void DrawInformationDisplays();  
};

}