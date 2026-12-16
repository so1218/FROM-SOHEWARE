#pragma once
#include "GpuBufferFactory.h"
#include "Structures.h"

namespace FS
{

class PropertyBinder;

/// ギズモで選んでいるライトの種類
enum class SelectedLightType 
{
    None,
    Directional,
    Point,
    Spot
};

/// ライトと影の範囲を、シェーダーが読むバッファに書く
class LightManager
{
public:
    void Initialize(ID3D12Device* device);

    /// フレームの最初に呼び、登録された点光源とスポットライトを全部消す
    void BeginFrame();

    /// 上限を超えたらfalseを返し、登録しない
    bool SubmitPointLight(
        const Vector3& position,
        const Vector4& color = { 1.0f, 1.0f, 1.0f, 1.0f },
        float intensity = 5.0f,
        float radius = 10.0f,
        float volumetricScatteringIntensity = 1.0f);

    /// 上限を超えたらfalseを返し、登録しない
    bool SubmitSpotLight(
        const Vector3& position,
        const Vector4& color = { 1.0f, 1.0f, 1.0f, 1.0f },
        float intensity = 5.0f,
        float distance = 20.0f,
        const Vector3& direction = { 0.0f, -1.0f, 0.0f },
        float cosAngle = 0.866f,
        float volumetricScatteringIntensity = 8.0f);

    /// 呼ぶと有効になり、範囲外のindexは無視する
    void SetDirectionalLight(
        int index,
        const Vector3& direction,
        const Vector4& color = { 1.0f, 1.0f, 1.0f, 1.0f },
        float intensity = 1.0f,
        float volumetricScatteringIntensity = 5.0f);

    /// 影を落とす距離までをカスケードに分け、それぞれのライトの行列を作る
    void UpdateCascadedShadows(
        const Vector3& lightDirection,
        const Matrix4x4& cameraView,
        const Matrix4x4& cameraProj,
        float cameraNear,
        float cameraFar);
    void DrawDebugLights();
    void DrawSelectedLightGizmo();

    void BindProperties(PropertyBinder& binder, const std::string& prefix = "Light");

    void DebugGui(PropertyBinder& binder);

    void SetSelectedLight(SelectedLightType type, int index)
    {
        selectedLightType_ = type;
        selectedLightIndex_ = index;
    }
    SelectedLightType GetSelectedLightType() const { return selectedLightType_; }
    int GetSelectedLightIndex() const { return selectedLightIndex_; }

    int GetDirectionalLightCount() const { return directionalLightCount_; }
    int GetActivePointLightCount() const { return activePointLightCount_; }
    int GetActiveSpotLightCount() const { return activeSpotLightCount_; }

    DirectionalLight* GetDirectionalLightData() { return directionalLightData_; }
    PointLight* GetPointLightData() { return pointLightData_; }
    SpotLight* GetSpotLightData() { return spotLightData_; }
    const ShadowData* GetShadowData() const { return shadowData_; }
    /// カメラからこの距離(m)までに影を落とす
    float GetShadowDistance() const { return shadowDistance_; }

    ID3D12Resource* GetDirectionalLightResource() const { return directionalLightResource_.Get(); }
    ID3D12Resource* GetPointLightResource() const { return pointLightResource_.Get(); }
    ID3D12Resource* GetSpotLightResource() const { return spotLightResource_.Get(); }
    ID3D12Resource* GetShadowDataResource() const { return shadowDataResource_.Get(); }

private:
    Microsoft::WRL::ComPtr<ID3D12Resource> directionalLightResource_;
    Microsoft::WRL::ComPtr<ID3D12Resource> pointLightResource_;
    Microsoft::WRL::ComPtr<ID3D12Resource> spotLightResource_;
    Microsoft::WRL::ComPtr<ID3D12Resource> shadowDataResource_;

    DirectionalLight* directionalLightData_ = nullptr;
    PointLight* pointLightData_ = nullptr;
    SpotLight* spotLightData_ = nullptr;
    ShadowData* shadowData_ = nullptr;

    int directionalLightCount_ = MAX_DIRECTIONAL_LIGHTS;
    int activePointLightCount_ = 0;
    int activeSpotLightCount_ = 0;

    SelectedLightType selectedLightType_ = SelectedLightType::None;
    int selectedLightIndex_ = -1;

    /// ギズモとデバッグ表示に使う仮の位置で、光の計算には使わない
    Vector3 directionalLightPositions_[MAX_DIRECTIONAL_LIGHTS];

    std::string prefix_;

    float shadowDistance_ = 300.0f;
    /// 1に近いほど手前のカスケードを細かくする
    float cascadeSplitLambda_ = 0.75f;   
};

}
