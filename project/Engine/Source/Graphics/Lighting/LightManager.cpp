#include "pch.h"
#include "LightManager.h"
#include "EditorGui.h"
#include "Inspector.h"
#include "DevError.h"
#include "Structures.h"
#include "DebugDraw.h"
#include "ImGuiManager.h"
#include "PropertyBinder.h"
#include "ParameterStore.h"
#include "MathUtils.h"

namespace FS
{

void LightManager::Initialize(ID3D12Device* device)
{
    directionalLightResource_ = GpuBufferFactory::CreateBufferResource(
        device, sizeof(DirectionalLight) * MAX_DIRECTIONAL_LIGHTS);
    DevError::FatalIfFailed(directionalLightResource_->Map(0, nullptr, reinterpret_cast<void**>(&directionalLightData_)), "Map");

    for (int i = 0; i < MAX_DIRECTIONAL_LIGHTS; ++i)
    {
        directionalLightData_[i].enable = false;
        directionalLightData_[i].color = { 1.0f, 1.0f, 1.0f, 1.0f };
        directionalLightData_[i].direction = { 0.0f, -1.0f, 1.25f };
        directionalLightData_[i].intensity = 1.0f;
        directionalLightData_[i].volumetricScatteringIntensity = 5.0f;
        directionalLightPositions_[i] = { 0.0f, 10.0f, 0.0f };
    }

    pointLightResource_ = GpuBufferFactory::CreateBufferResource(
        device, sizeof(PointLight) * MAX_POINT_LIGHTS);
    DevError::FatalIfFailed(pointLightResource_->Map(0, nullptr, reinterpret_cast<void**>(&pointLightData_)), "Map");

    spotLightResource_ = GpuBufferFactory::CreateBufferResource(
        device, sizeof(SpotLight) * MAX_SPOT_LIGHTS);
    DevError::FatalIfFailed(spotLightResource_->Map(0, nullptr, reinterpret_cast<void**>(&spotLightData_)), "Map");

    shadowDataResource_ = GpuBufferFactory::CreateMappedConstantBuffer(device, &shadowData_);

    for (int i = 0; i < MAX_CASCADE_COUNT; ++i)
    {
        shadowData_->cascadeLightViewProj[i] = Matrix4x4::MakeIdentity();
    }
    shadowData_->cascadeSplits = { 0.0f, 0.0f, 0.0f, 0.0f };

    BeginFrame();
}

void LightManager::BeginFrame()
{
    activePointLightCount_ = 0;
    activeSpotLightCount_ = 0;
    isDirectionalLightDrivenByTime_ = false;

    for (int i = 0; i < MAX_POINT_LIGHTS; ++i)
    {
        pointLightData_[i].enable = false;
    }
    for (int i = 0; i < MAX_SPOT_LIGHTS; ++i)
    {
        spotLightData_[i].enable = false;
    }
}

bool LightManager::SubmitPointLight(
    const Vector3& position,
    const Vector4& color,
    float intensity,
    float radius,
    float volumetricScatteringIntensity)
{
    if (activePointLightCount_ >= MAX_POINT_LIGHTS)
    {
        return false;
    }

    int index = activePointLightCount_++;
    auto& light = pointLightData_[index];

    light.enable = true;
    light.position = position;
    light.color = color;
    light.intensity = intensity;
    light.radius = radius;
    light.volumetricScatteringIntensity = volumetricScatteringIntensity;

    return true;
}

bool LightManager::SubmitSpotLight(
    const Vector3& position,
    const Vector4& color,
    float intensity,
    float distance,
    const Vector3& direction,
    float cosAngle,
    float volumetricScatteringIntensity)
{
    if (activeSpotLightCount_ >= MAX_SPOT_LIGHTS)
    {
        return false;
    }

    int index = activeSpotLightCount_++;
    auto& light = spotLightData_[index];

    light.enable = true;
    light.position = position;
    light.direction = direction;
    light.color = color;
    light.intensity = intensity;
    light.distance = distance;
    light.cosAngle = cosAngle;
    light.volumetricScatteringIntensity = volumetricScatteringIntensity;

    return true;
}

void LightManager::SubmitPlacedLights(const Vector3& cameraPosition)
{
    lastCameraPosition_ = cameraPosition;
    droppedPlacedLightCount_ = 0;

    // 光が届く範囲の端までが近い順にすると、遠くても大きな光を先に残せる
    auto distanceToReach = [&cameraPosition](const Vector3& position, float reach)
        {
            return std::max((position - cameraPosition).Length() - reach, 0.0f);
        };

    std::vector<std::pair<float, int>> submitOrder;
    for (int i = 0; i < static_cast<int>(placedPointLights_.size()); ++i)
    {
        const PlacedPointLight& light = placedPointLights_[i];
        if (light.isEnabled)
        {
            submitOrder.emplace_back(distanceToReach(light.position, light.radius), i);
        }
    }
    std::sort(submitOrder.begin(), submitOrder.end());
    for (const auto& [distance, index] : submitOrder)
    {
        const PlacedPointLight& light = placedPointLights_[index];
        if (!SubmitPointLight(light.position, light.color, light.intensity, light.radius, light.volumetricScatteringIntensity))
        {
            ++droppedPlacedLightCount_;
        }
    }

    submitOrder.clear();
    for (int i = 0; i < static_cast<int>(placedSpotLights_.size()); ++i)
    {
        const PlacedSpotLight& light = placedSpotLights_[i];
        if (light.isEnabled)
        {
            submitOrder.emplace_back(distanceToReach(light.position, light.distance), i);
        }
    }
    std::sort(submitOrder.begin(), submitOrder.end());
    for (const auto& [distance, index] : submitOrder)
    {
        const PlacedSpotLight& light = placedSpotLights_[index];
        const float cosAngle = std::cos(Math::ToRadians(std::clamp(light.angleDegrees, 1.0f, 89.0f)));
        if (!SubmitSpotLight(light.position, light.color, light.intensity, light.distance, light.direction.Normalize(), cosAngle, light.volumetricScatteringIntensity))
        {
            ++droppedPlacedLightCount_;
        }
    }
}

void LightManager::SetDirectionalLight(
    int index,
    const Vector3& direction,
    const Vector4& color,
    float intensity,
    float volumetricScatteringIntensity)
{
    if (index < 0 || index >= MAX_DIRECTIONAL_LIGHTS) return;

    directionalLightData_[index].enable = true;
    directionalLightData_[index].direction = direction;
    directionalLightData_[index].color = color;
    directionalLightData_[index].intensity = intensity;
    directionalLightData_[index].volumetricScatteringIntensity = volumetricScatteringIntensity;
}

void LightManager::UpdateCascadedShadows(
    const Vector3& lightDirection,
    const Matrix4x4& cameraView,
    const Matrix4x4& cameraProj,
    float cameraNear,
    float cameraFar)
{
    const float shadowMapResolution = static_cast<float>(SHADOW_MAP_RESOLUTION);
    Vector3 normalizedLightDirection = lightDirection.Normalize();

    Matrix4x4 invCamViewProj = Matrix4x4::Inverse(cameraView * cameraProj);

    // 影はカメラの描画距離ではなく、影を落とす距離までにする
    const float shadowFar = std::clamp(shadowDistance_, cameraNear + 0.01f, (std::max)(cameraFar, cameraNear + 0.01f));

    float splits[MAX_CASCADE_COUNT + 1];
    splits[0] = cameraNear;
    splits[MAX_CASCADE_COUNT] = shadowFar;

    const float lambda = std::clamp(cascadeSplitLambda_, 0.0f, 1.0f);

    // lambdaが1に近いほど対数で分けて手前を細かくし、0に近いほど均等に分ける
    for (int i = 1; i < MAX_CASCADE_COUNT; ++i)
    {
        float fraction = static_cast<float>(i) / static_cast<float>(MAX_CASCADE_COUNT);

        float logSplit = cameraNear * std::pow(shadowFar / cameraNear, fraction);
        float linSplit = cameraNear + (shadowFar - cameraNear) * fraction;

        splits[i] = lambda * logSplit + (1.0f - lambda) * linSplit;
    }

    shadowData_->cascadeSplits = Vector4{ splits[1], splits[2], splits[3], 0.0f };

    for (int i = 0; i < MAX_CASCADE_COUNT; ++i)
    {
        float nearDistance = splits[i];
        float farDistance = splits[i + 1];

        // カメラからの距離を、投影したあとの深度に直す
        float m22 = cameraProj.m[2][2];
        float m32 = cameraProj.m[3][2];
        float minZ = (nearDistance * m22 + m32) / nearDistance;
        float maxZ = (farDistance * m22 + m32) / farDistance;

        Vector3 frustumCorners[8] = {
            { -1.0f,  1.0f, minZ }, {  1.0f,  1.0f, minZ }, {  1.0f, -1.0f, minZ }, { -1.0f, -1.0f, minZ },
            { -1.0f,  1.0f, maxZ }, {  1.0f,  1.0f, maxZ }, {  1.0f, -1.0f, maxZ }, { -1.0f, -1.0f, maxZ }
        };

        Vector3 center{ 0.0f, 0.0f, 0.0f };
        for (int j = 0; j < 8; ++j)
        {
            frustumCorners[j] = invCamViewProj.TransformPoint(frustumCorners[j]);
            center = center + frustumCorners[j];
        }
        center = center * (1.0f / 8.0f);

        float radius = 0.0f;
        for (int j = 0; j < 8; ++j)
        {
            float distance = (frustumCorners[j] - center).Length();
            radius = (std::max)(radius, distance);
        }
        // 球で囲んで切り上げるので、カメラが回っても範囲の大きさが変わらない
        radius = std::ceil(radius * 1.1f);

        Vector3 up = { 0.0f, 1.0f, 0.0f };
        if (std::abs(normalizedLightDirection.y) > 0.99f)
        {
            up = { 1.0f, 0.0f, 0.0f };
        }

        Vector3 lightPosition = center - (normalizedLightDirection * radius);
        Matrix4x4 lightView = Matrix4x4::MakeLookAt(lightPosition, center, up);

        // ライトとカメラの範囲の間にある物も影を落とせるように、手前にも広げる
        float shadowNearZ = -radius * 2.0f;
        float shadowFarZ = radius * 2.0f;
        Matrix4x4 shadowProj = Matrix4x4::MakeOrthographic(radius * 2.0f, radius * 2.0f, shadowNearZ, shadowFarZ);
        Matrix4x4 shadowViewProj = lightView * shadowProj;

        // 原点を影のテクセルの境目にそろえ、カメラが動いても影の縁がちらつかないようにする
        Vector3 shadowOrigin = { 0.0f, 0.0f, 0.0f };
        shadowOrigin = shadowViewProj.TransformPoint(shadowOrigin);
        shadowOrigin = shadowOrigin * (shadowMapResolution / 2.0f);

        Vector3 roundedOrigin{ std::round(shadowOrigin.x), std::round(shadowOrigin.y), std::round(shadowOrigin.z) };
        Vector3 roundOffset = roundedOrigin - shadowOrigin;
        roundOffset = roundOffset * (2.0f / shadowMapResolution);

        shadowProj.m[3][0] += roundOffset.x;
        shadowProj.m[3][1] += roundOffset.y;

        shadowData_->cascadeLightViewProj[i] = lightView * shadowProj;
    }
}

void LightManager::DrawDebugLights()
{
#ifdef ENABLE_DEBUG_DRAW
    for (int i = 0; i < MAX_DIRECTIONAL_LIGHTS; ++i)
    {
        if (!directionalLightData_[i].enable) continue;

        Vector4 color = directionalLightData_[i].color;
        color.w = 1.0f;

        // 平行光源には位置がないので、ギズモ用の仮の位置に描く
        Vector3 virtualPosition = directionalLightPositions_[i];

        Vector3 direction = directionalLightData_[i].direction.Normalize();

        Vector3 up = { 0.0f, 1.0f, 0.0f };
        if (fabsf(direction.y) > 0.99f)
        {
            up = { 1.0f, 0.0f, 0.0f };
        }
        Vector3 right = up.Cross(direction);
        up = direction.Cross(right).Normalize();

        float sunRadius = 0.5f;
        float ringRadius = 1.5f;
        float rayLength = 5.0f;
        int segments = 8;

        DebugDraw::DrawSphere(virtualPosition, sunRadius, color);

        // 平行な光に見えるよう、円の上から同じ向きの線を出す
        float step = (Math::PI * 2.0f) / segments;
        for (int j = 0; j < segments; ++j)
        {
            float theta = j * step;
            float nextTheta = (j + 1) * step;

            Vector3 offset1 = (right * cosf(theta) * ringRadius) + (up * sinf(theta) * ringRadius);
            Vector3 offset2 = (right * cosf(nextTheta) * ringRadius) + (up * sinf(nextTheta) * ringRadius);

            Vector3 p1 = virtualPosition + offset1;
            Vector3 p2 = virtualPosition + offset2;

            DebugDraw::DrawLine(p1, p2, color);

            Vector3 p1End = p1 + (direction * rayLength);
            DebugDraw::DrawLine(p1, p1End, color);
        }

        DebugDraw::DrawLine(virtualPosition, virtualPosition + (direction * rayLength), color);
    }

    for (int i = 0; i < MAX_POINT_LIGHTS; ++i)
    {
        if (!pointLightData_[i].enable) continue;

        Vector4 color = pointLightData_[i].color;
        color.w = 1.0f;

        DebugDraw::DrawSphere(pointLightData_[i].position, pointLightData_[i].radius, color);
    }

    for (int i = 0; i < MAX_SPOT_LIGHTS; ++i)
    {
        if (!spotLightData_[i].enable) continue;

        Vector4 color = spotLightData_[i].color;
        color.w = 1.0f;

        Vector3 startPosition = spotLightData_[i].position;
        Vector3 direction = spotLightData_[i].direction;
        float distance = spotLightData_[i].distance;
        float angleCos = spotLightData_[i].cosAngle;

        Vector3 baseCenter = startPosition + (direction * distance);

        float angle = acosf(angleCos);
        float radius = distance * tanf(angle);

        DebugDraw::DrawLine(startPosition, baseCenter, color);

        Vector3 up = { 0, 1, 0 };
        if (fabsf(direction.y) > 0.99f)
        {
            up = { 1, 0, 0 };
        }
        Vector3 right = up.Cross(direction);
        up = direction.Cross(right).Normalize();

        const int segments = 16;
        float step = (Math::PI * 2.0f) / segments;
        for (int j = 0; j < segments; ++j)
        {
            float theta = j * step;
            float nextTheta = (j + 1) * step;

            Vector3 p1 = baseCenter + (right * (cosf(theta) * radius)) + (up * (sinf(theta) * radius));
            Vector3 p2 = baseCenter + (right * (cosf(nextTheta) * radius)) + (up * (sinf(nextTheta) * radius));

            DebugDraw::DrawLine(p1, p2, color);
            // 4本おきに始点から円まで線を引き、円錐に見せる
            if (j % 4 == 0)
            {
                DebugDraw::DrawLine(startPosition, p1, color);
            }
        }
    }

#endif
}

void LightManager::DrawSelectedLightGizmo()
{
#ifdef ENABLE_IMGUI
    if (selectedLightType_ == SelectedLightType::None || selectedLightIndex_ < 0) return;

    // ギズモはライトを直接扱えないので、ライトの値から行列を作る
    Matrix4x4 lightMatrix;
    if (selectedLightType_ == SelectedLightType::Point)
    {
        if (selectedLightIndex_ >= static_cast<int>(placedPointLights_.size())) return;
        const PlacedPointLight& light = placedPointLights_[selectedLightIndex_];
        lightMatrix = Matrix4x4::MakeAffine(Vector3{ light.radius, light.radius, light.radius }, Vector3{ 0.0f, 0.0f, 0.0f }, light.position);
    }
    else if (selectedLightType_ == SelectedLightType::Spot)
    {
        if (selectedLightIndex_ >= static_cast<int>(placedSpotLights_.size())) return;
        const PlacedSpotLight& light = placedSpotLights_[selectedLightIndex_];
        lightMatrix = Matrix4x4::MakeFromDirection(light.direction, light.position);
    }
    else
    {
        // 時刻で決めている間は、動かしても次のフレームで戻るので出さない
        if (isDirectionalLightDrivenByTime_) return;
        lightMatrix = Matrix4x4::MakeFromDirection(directionalLightData_[0].direction, directionalLightPositions_[0]);
    }

    if (!ImGuiManager::DrawGizmoMatrix(lightMatrix)) return;

    Vector3 outPosition, outRotation, outScale;
    ImGuizmo::DecomposeMatrixToComponents(&lightMatrix.m[0][0], &outPosition.x, &outRotation.x, &outScale.x);
    // 行列のZ軸が前の向き
    Vector3 forward = { lightMatrix.m[2][0], lightMatrix.m[2][1], lightMatrix.m[2][2] };
    forward = forward.Normalize();

    // ギズモで変えた値は項目を通らないので、保存データにも書いて保存していない印を出す
    if (selectedLightType_ == SelectedLightType::Point)
    {
        PlacedPointLight& light = placedPointLights_[selectedLightIndex_];
        light.position = outPosition;
        // 拡大の3軸の平均を半径にする
        light.radius = std::max(0.1f, (outScale.x + outScale.y + outScale.z) / 3.0f);
        StorePlacedPointLight(selectedLightIndex_);
    }
    else if (selectedLightType_ == SelectedLightType::Spot)
    {
        PlacedSpotLight& light = placedSpotLights_[selectedLightIndex_];
        light.position = outPosition;
        light.direction = forward;
        StorePlacedSpotLight(selectedLightIndex_);
    }
    else
    {
        const std::string p = prefix_.empty() ? "" : prefix_ + "/";
        directionalLightPositions_[0] = outPosition;
        directionalLightData_[0].direction = forward;
        ParameterStore::GetInstance().SetValue(binderGroupPath_, p + "Directional/0/Direction", forward);
    }
#endif
}

void LightManager::BindProperties(PropertyBinder& binder, const std::string& prefix)
{
    prefix_ = prefix;
    binderGroupPath_ = binder.GetGroupPath();
    std::string p = prefix_.empty() ? "" : prefix_ + "/";

    if (!directionalLightData_) return;

    binder.Bind(p + "Directional/Count", &directionalLightCount_, directionalLightCount_, 1.0f, 0, MAX_DIRECTIONAL_LIGHTS);

    for (int i = 0; i < MAX_DIRECTIONAL_LIGHTS; ++i)
    {
        std::string dp = p + "Directional/" + std::to_string(i) + "/";
        auto& directionalLight = directionalLightData_[i];

        binder.BindBool(dp + "Enable", &directionalLight.enable, false);

        binder.Bind(dp + "Direction", &directionalLight.direction, { 0.0f, -1.0f, 1.0f }, 0.05f);
        binder.BindColor(dp + "Color", &directionalLight.color, { 1.0f, 1.0f, 1.0f, 1.0f });
        binder.Bind(dp + "Intensity", &directionalLight.intensity, 1.0f, 0.05f, 0.0f, 100.0f);
        binder.Bind(dp + "VolumetricScattering", &directionalLight.volumetricScatteringIntensity, 5.0f, 0.1f, 0.0f, 50.0f);
    }
    // 平行光源は0番の1つだけを使い、エディターにも出さない1番以降は消しておく
    for (int i = 1; i < MAX_DIRECTIONAL_LIGHTS; ++i)
    {
        directionalLightData_[i].enable = false;
    }

    binder.Bind(p + "Shadow/Distance", &shadowDistance_, 300.0f, 1.0f, 5.0f, 2000.0f);
    binder.Bind(p + "Shadow/SplitLambda", &cascadeSplitLambda_, 0.75f, 0.01f, 0.0f, 1.0f);

    // 前のシーンで置いたライトは持ち越さない
    placedPointLights_.clear();
    placedSpotLights_.clear();
    SetSelectedLight(SelectedLightType::None, -1);
    BindPlacedLights(binder);
}

std::string LightManager::GetPlacedPointLightKey(int index) const
{
    const std::string p = prefix_.empty() ? "" : prefix_ + "/";
    return p + "Placed/Point/" + std::to_string(index) + "/";
}

std::string LightManager::GetPlacedSpotLightKey(int index) const
{
    const std::string p = prefix_.empty() ? "" : prefix_ + "/";
    return p + "Placed/Spot/" + std::to_string(index) + "/";
}

void LightManager::BindPlacedLights(PropertyBinder& binder)
{
    const std::string p = prefix_.empty() ? "" : prefix_ + "/";

    placedPointLightCount_ = static_cast<int>(placedPointLights_.size());
    placedSpotLightCount_ = static_cast<int>(placedSpotLights_.size());
    binder.Bind(p + "Placed/PointCount", &placedPointLightCount_, placedPointLightCount_, 1.0f, 0, kMaxPlacedLights);
    binder.Bind(p + "Placed/SpotCount", &placedSpotLightCount_, placedSpotLightCount_, 1.0f, 0, kMaxPlacedLights);
    placedPointLights_.resize(std::clamp(placedPointLightCount_, 0, kMaxPlacedLights));
    placedSpotLights_.resize(std::clamp(placedSpotLightCount_, 0, kMaxPlacedLights));

    for (int i = 0; i < static_cast<int>(placedPointLights_.size()); ++i)
    {
        const std::string key = GetPlacedPointLightKey(i);
        PlacedPointLight& light = placedPointLights_[i];
        binder.Bind(key + "IsEnabled", &light.isEnabled, light.isEnabled);
        binder.Bind(key + "Position", &light.position, light.position, 0.1f);
        binder.BindColor(key + "Color", &light.color, light.color);
        binder.Bind(key + "Intensity", &light.intensity, light.intensity, 0.1f, 0.0f, 100.0f);
        binder.Bind(key + "Radius", &light.radius, light.radius, 0.1f, 0.1f, 200.0f);
        binder.Bind(key + "VolumetricScattering", &light.volumetricScatteringIntensity, light.volumetricScatteringIntensity, 0.1f, 0.0f, 50.0f);
    }

    for (int i = 0; i < static_cast<int>(placedSpotLights_.size()); ++i)
    {
        const std::string key = GetPlacedSpotLightKey(i);
        PlacedSpotLight& light = placedSpotLights_[i];
        binder.Bind(key + "IsEnabled", &light.isEnabled, light.isEnabled);
        binder.Bind(key + "Position", &light.position, light.position, 0.1f);
        binder.Bind(key + "Direction", &light.direction, light.direction, 0.05f, -1.0f, 1.0f);
        binder.BindColor(key + "Color", &light.color, light.color);
        binder.Bind(key + "Intensity", &light.intensity, light.intensity, 0.1f, 0.0f, 100.0f);
        binder.Bind(key + "Distance", &light.distance, light.distance, 0.1f, 0.1f, 200.0f);
        binder.Bind(key + "AngleDegrees", &light.angleDegrees, light.angleDegrees, 0.5f, 1.0f, 89.0f);
        binder.Bind(key + "VolumetricScattering", &light.volumetricScatteringIntensity, light.volumetricScatteringIntensity, 0.1f, 0.0f, 50.0f);
    }
}

void LightManager::StorePlacedPointLight(int index)
{
    ParameterStore& parameterStore = ParameterStore::GetInstance();
    const std::string key = GetPlacedPointLightKey(index);
    const PlacedPointLight& light = placedPointLights_[index];
    parameterStore.SetValue(binderGroupPath_, key + "IsEnabled", light.isEnabled);
    parameterStore.SetValue(binderGroupPath_, key + "Position", light.position);
    parameterStore.SetValue(binderGroupPath_, key + "Color", light.color);
    parameterStore.SetValue(binderGroupPath_, key + "Intensity", light.intensity);
    parameterStore.SetValue(binderGroupPath_, key + "Radius", light.radius);
    parameterStore.SetValue(binderGroupPath_, key + "VolumetricScattering", light.volumetricScatteringIntensity);
}

void LightManager::StorePlacedSpotLight(int index)
{
    ParameterStore& parameterStore = ParameterStore::GetInstance();
    const std::string key = GetPlacedSpotLightKey(index);
    const PlacedSpotLight& light = placedSpotLights_[index];
    parameterStore.SetValue(binderGroupPath_, key + "IsEnabled", light.isEnabled);
    parameterStore.SetValue(binderGroupPath_, key + "Position", light.position);
    parameterStore.SetValue(binderGroupPath_, key + "Direction", light.direction);
    parameterStore.SetValue(binderGroupPath_, key + "Color", light.color);
    parameterStore.SetValue(binderGroupPath_, key + "Intensity", light.intensity);
    parameterStore.SetValue(binderGroupPath_, key + "Distance", light.distance);
    parameterStore.SetValue(binderGroupPath_, key + "AngleDegrees", light.angleDegrees);
    parameterStore.SetValue(binderGroupPath_, key + "VolumetricScattering", light.volumetricScatteringIntensity);
}

void LightManager::DebugGui(PropertyBinder& binder)
{
    std::string p = prefix_.empty() ? "" : prefix_ + "/";

    if (EditorGui::Section("影の範囲"))
    {
        binder.Draw(p + "Shadow/Distance", "影を落とす距離 (m)");
        binder.Draw(p + "Shadow/SplitLambda", "カスケードの分け方 (1 に近いほど手前が細かい)");
        ImGui::Text("カスケードの境目: %.1f m / %.1f m / %.1f m",
            shadowData_->cascadeSplits.x, shadowData_->cascadeSplits.y, shadowData_->cascadeSplits.z);
    }

    if (EditorGui::Section("平行光源", ImGuiTreeNodeFlags_DefaultOpen))
    {
        const std::string dp = p + "Directional/0/";
        if (isDirectionalLightDrivenByTime_)
        {
            ImGui::TextWrapped("「時間と天気」→「時間帯」の「時刻で太陽を動かす」がオンなので、時刻で決まる");
            ImGui::BeginDisabled();
        }
        else if (!Inspector::IsFiltering())
        {
            const bool isSelected = (selectedLightType_ == SelectedLightType::Directional);
            if (ImGui::Selectable("ギズモで向きを変える", isSelected))
            {
                SetSelectedLight(isSelected ? SelectedLightType::None : SelectedLightType::Directional, isSelected ? -1 : 0);
            }
        }
        binder.Draw(dp + "Enable", "使う");
        binder.Draw(dp + "Direction", "向き");
        binder.Draw(dp + "Color", "色");
        binder.Draw(dp + "Intensity", "強さ");
        binder.Draw(dp + "VolumetricScattering", "霧を照らす強さ");
        if (isDirectionalLightDrivenByTime_)
        {
            ImGui::EndDisabled();
        }
    }

    if (EditorGui::Section("置いたライト", ImGuiTreeNodeFlags_DefaultOpen))
    {
        DrawPlacedLights(binder);
    }

    if (EditorGui::Section("コードが出しているライト"))
    {
        if (EditorGui::TreeNode("点光源 (" + std::to_string(activePointLightCount_) + " 個)###CodePointLights"))
        {
            if (activePointLightCount_ == 0)
            {
                ImGui::TextUnformatted("このフレームにコードが出している点光源はない");
            }
            for (int i = 0; i < activePointLightCount_; ++i)
            {
                const PointLight& light = pointLightData_[i];
                ImGui::Text("点光源 %d (%.1f, %.1f, %.1f)", i, light.position.x, light.position.y, light.position.z);
            }
            EditorGui::TreePop();
        }
        if (EditorGui::TreeNode("スポットライト (" + std::to_string(activeSpotLightCount_) + " 個)###CodeSpotLights"))
        {
            if (activeSpotLightCount_ == 0)
            {
                ImGui::TextUnformatted("このフレームにコードが出しているスポットライトはない");
            }
            for (int i = 0; i < activeSpotLightCount_; ++i)
            {
                const SpotLight& light = spotLightData_[i];
                ImGui::Text("スポットライト %d (%.1f, %.1f, %.1f)", i, light.position.x, light.position.y, light.position.z);
            }
            EditorGui::TreePop();
        }
    }
}

void LightManager::DrawPlacedLights(PropertyBinder& binder)
{
    ParameterStore& parameterStore = ParameterStore::GetInstance();
    const std::string p = prefix_.empty() ? "" : prefix_ + "/";

    if (droppedPlacedLightCount_ > 0)
    {
        ImGui::TextColored(EditorGui::kWarningColor, "数の上限に入らないので、カメラから遠い %d 個を出していない", droppedPlacedLightCount_);
    }

    if (!Inspector::IsFiltering())
    {
        const float buttonWidth = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * 0.5f;

        ImGui::BeginDisabled(static_cast<int>(placedPointLights_.size()) >= kMaxPlacedLights);
        if (ImGui::Button("点光源を足す", ImVec2(buttonWidth, 0.0f)))
        {
            PlacedPointLight light;
            light.position = lastCameraPosition_;
            placedPointLights_.push_back(light);
            const int index = static_cast<int>(placedPointLights_.size()) - 1;
            // 前に消したライトの値が同じ番号に残っていても、足した値で上書きする
            StorePlacedPointLight(index);
            parameterStore.SetValue(binderGroupPath_, p + "Placed/PointCount", static_cast<int>(placedPointLights_.size()));
            BindPlacedLights(binder);
            SetSelectedLight(SelectedLightType::Point, index);
        }
        ImGui::EndDisabled();

        ImGui::SameLine();
        ImGui::BeginDisabled(static_cast<int>(placedSpotLights_.size()) >= kMaxPlacedLights);
        if (ImGui::Button("スポットライトを足す", ImVec2(buttonWidth, 0.0f)))
        {
            PlacedSpotLight light;
            light.position = lastCameraPosition_;
            placedSpotLights_.push_back(light);
            const int index = static_cast<int>(placedSpotLights_.size()) - 1;
            StorePlacedSpotLight(index);
            parameterStore.SetValue(binderGroupPath_, p + "Placed/SpotCount", static_cast<int>(placedSpotLights_.size()));
            BindPlacedLights(binder);
            SetSelectedLight(SelectedLightType::Spot, index);
        }
        ImGui::EndDisabled();
    }

    const float deleteButtonWidth = ImGui::GetFontSize() * 3.5f;
    // 名前をクリックするとギズモで動かせ、もう一度クリックするとやめる
    auto drawLightHeader = [this, deleteButtonWidth](SelectedLightType type, int index, const std::string& name)
        {
            const bool isSelected = (selectedLightType_ == type && selectedLightIndex_ == index);
            ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_OpenOnDoubleClick | ImGuiTreeNodeFlags_AllowOverlap;
            if (isSelected)
            {
                flags |= ImGuiTreeNodeFlags_Selected;
            }
            if (Inspector::IsFiltering())
            {
                ImGui::SetNextItemOpen(true);
            }
            const bool isOpen = ImGui::TreeNodeEx(name.c_str(), flags);
            if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen())
            {
                SetSelectedLight(isSelected ? SelectedLightType::None : type, isSelected ? -1 : index);
            }
            ImGui::SameLine(ImGui::GetContentRegionAvail().x - deleteButtonWidth);
            const bool isDeleteRequested = EditorGui::DangerButton("消す", ImVec2(deleteButtonWidth, 0.0f));
            return std::make_pair(isOpen, isDeleteRequested);
        };

    int erasedPointIndex = -1;
    ImGui::PushID("PlacedPointLights");
    for (int i = 0; i < static_cast<int>(placedPointLights_.size()); ++i)
    {
        ImGui::PushID(i);
        const std::string key = GetPlacedPointLightKey(i);
        const auto [isOpen, isDeleteRequested] = drawLightHeader(SelectedLightType::Point, i, "点光源 " + std::to_string(i));
        if (isDeleteRequested)
        {
            erasedPointIndex = i;
        }
        if (isOpen)
        {
            binder.Draw(key + "IsEnabled", "使う");
            binder.Draw(key + "Position", "位置");
            binder.Draw(key + "Color", "色");
            binder.Draw(key + "Intensity", "強さ");
            binder.Draw(key + "Radius", "届く距離 (m)");
            binder.Draw(key + "VolumetricScattering", "霧を照らす強さ");
            ImGui::TreePop();
        }
        ImGui::PopID();
    }
    ImGui::PopID();

    int erasedSpotIndex = -1;
    ImGui::PushID("PlacedSpotLights");
    for (int i = 0; i < static_cast<int>(placedSpotLights_.size()); ++i)
    {
        ImGui::PushID(i);
        const std::string key = GetPlacedSpotLightKey(i);
        const auto [isOpen, isDeleteRequested] = drawLightHeader(SelectedLightType::Spot, i, "スポットライト " + std::to_string(i));
        if (isDeleteRequested)
        {
            erasedSpotIndex = i;
        }
        if (isOpen)
        {
            binder.Draw(key + "IsEnabled", "使う");
            binder.Draw(key + "Position", "位置");
            binder.Draw(key + "Direction", "向き");
            binder.Draw(key + "Color", "色");
            binder.Draw(key + "Intensity", "強さ");
            binder.Draw(key + "Distance", "届く距離 (m)");
            binder.Draw(key + "AngleDegrees", "広がり (度)");
            binder.Draw(key + "VolumetricScattering", "霧を照らす強さ");
            ImGui::TreePop();
        }
        ImGui::PopID();
    }
    ImGui::PopID();

    // 消したあとの番号に詰めた値を保存データにも書いてから登録し直さないと、消す前の同じ番号の値が読まれる
    auto fixSelectionAfterErase = [this](SelectedLightType type, int erasedIndex)
        {
            if (selectedLightType_ != type) return;
            if (selectedLightIndex_ == erasedIndex)
            {
                SetSelectedLight(SelectedLightType::None, -1);
            }
            else if (selectedLightIndex_ > erasedIndex)
            {
                --selectedLightIndex_;
            }
        };
    if (erasedPointIndex >= 0)
    {
        placedPointLights_.erase(placedPointLights_.begin() + erasedPointIndex);
        for (int i = erasedPointIndex; i < static_cast<int>(placedPointLights_.size()); ++i)
        {
            StorePlacedPointLight(i);
        }
        parameterStore.SetValue(binderGroupPath_, p + "Placed/PointCount", static_cast<int>(placedPointLights_.size()));
        fixSelectionAfterErase(SelectedLightType::Point, erasedPointIndex);
        BindPlacedLights(binder);
    }
    if (erasedSpotIndex >= 0)
    {
        placedSpotLights_.erase(placedSpotLights_.begin() + erasedSpotIndex);
        for (int i = erasedSpotIndex; i < static_cast<int>(placedSpotLights_.size()); ++i)
        {
            StorePlacedSpotLight(i);
        }
        parameterStore.SetValue(binderGroupPath_, p + "Placed/SpotCount", static_cast<int>(placedSpotLights_.size()));
        fixSelectionAfterErase(SelectedLightType::Spot, erasedSpotIndex);
        BindPlacedLights(binder);
    }
}

}
