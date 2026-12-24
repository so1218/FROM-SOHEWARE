#include "pch.h"
#include "LightManager.h"
#include "EditorGui.h"
#include "Inspector.h"
#include "DevError.h"
#include "Structures.h"
#include "DebugDraw.h"
#include "ImGuiManager.h"
#include "PropertyBinder.h"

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

    Matrix4x4 lightMatrix;
    Vector3 scale = { 1, 1, 1 };
    Vector3 rotation = { 0, 0, 0 };
    Vector3 position = { 0, 0, 0 };

    // ギズモはライトを直接扱えないので、ライトの値から行列を作る
    if (selectedLightType_ == SelectedLightType::Point)
    {
        PointLight& light = pointLightData_[selectedLightIndex_];
        position = light.position;
        scale = { light.radius, light.radius, light.radius };
        lightMatrix = Matrix4x4::MakeAffine(scale, rotation, position);
    }
    else if (selectedLightType_ == SelectedLightType::Spot)
    {
        SpotLight& light = spotLightData_[selectedLightIndex_];
        position = light.position;
        lightMatrix = Matrix4x4::MakeFromDirection(light.direction, position);
    }
    else if (selectedLightType_ == SelectedLightType::Directional)
    {
        DirectionalLight& light = directionalLightData_[selectedLightIndex_];
        Vector3 position = directionalLightPositions_[selectedLightIndex_];
        lightMatrix = Matrix4x4::MakeFromDirection(light.direction, position);
    }

    if (ImGuiManager::DrawGizmoMatrix(lightMatrix))
    {
        Vector3 outPosition, outRotDeg, outScale;
        ImGuizmo::DecomposeMatrixToComponents(&lightMatrix.m[0][0], &outPosition.x, &outRotDeg.x, &outScale.x);

        if (selectedLightType_ == SelectedLightType::Point)
        {
            PointLight& light = pointLightData_[selectedLightIndex_];
            light.position = outPosition;
            // 拡大の3軸の平均を半径にする
            light.radius = std::max(0.1f, (outScale.x + outScale.y + outScale.z) / 3.0f);
        }
        else if (selectedLightType_ == SelectedLightType::Spot)
        {
            SpotLight& light = spotLightData_[selectedLightIndex_];
            light.position = outPosition;

            // 行列のZ軸が前の向き
            Vector3 newDirection = { lightMatrix.m[2][0], lightMatrix.m[2][1], lightMatrix.m[2][2] };
            light.direction = newDirection.Normalize();
        }
        else if (selectedLightType_ == SelectedLightType::Directional)
        {
            DirectionalLight& light = directionalLightData_[selectedLightIndex_];

            directionalLightPositions_[selectedLightIndex_] = outPosition;

            // 行列のZ軸が前の向き
            Vector3 newDirection = { lightMatrix.m[2][0], lightMatrix.m[2][1], lightMatrix.m[2][2] };
            light.direction = newDirection.Normalize();
        }
    }
#endif
}

void LightManager::BindProperties(PropertyBinder& binder, const std::string& prefix)
{
    prefix_ = prefix;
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

    binder.Bind(p + "Shadow/Distance", &shadowDistance_, 300.0f, 1.0f, 5.0f, 2000.0f);
    binder.Bind(p + "Shadow/SplitLambda", &cascadeSplitLambda_, 0.75f, 0.01f, 0.0f, 1.0f);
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

    if (EditorGui::Section("ライト", ImGuiTreeNodeFlags_DefaultOpen))
    {
        ImGui::Spacing();

        bool hasSelection = (selectedLightType_ != SelectedLightType::None);
        if (!hasSelection)
        {
            ImGui::BeginDisabled();
        }
        if (ImGui::Button("ギズモの選択を外す", ImVec2(-1, 0)))
        {
            SetSelectedLight(SelectedLightType::None, -1);
        }
        if (!hasSelection)
        {
            ImGui::EndDisabled();
        }

        ImGui::Spacing();

        if (EditorGui::TreeNode("平行光源"))
        {
            for (int i = 0; i < directionalLightCount_; ++i)
            {
                std::string dp = p + "Directional/" + std::to_string(i) + "/";
                std::string nodeLabel = "平行光源 " + std::to_string(i);

                bool isSelected = (selectedLightType_ == SelectedLightType::Directional && selectedLightIndex_ == i);
                ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_OpenOnDoubleClick;
                if (isSelected)
                {
                    flags |= ImGuiTreeNodeFlags_Selected;
                }

                // 絞り込んでいる間は、中の項目が見えるように開いておく
                if (Inspector::IsFiltering())
                {
                    ImGui::SetNextItemOpen(true);
                }
                bool isOpen = ImGui::TreeNodeEx(nodeLabel.c_str(), flags);
                if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen())
                {
                    SetSelectedLight(SelectedLightType::Directional, i);
                }

                if (isOpen)
                {
                    binder.Draw(dp + "Enable", "使う");
                    binder.Draw(dp + "Direction", "向き");
                    binder.Draw(dp + "Color", "色");
                    binder.Draw(dp + "Intensity", "強さ");
                    binder.Draw(dp + "VolumetricScattering", "霧を照らす強さ");

                    ImGui::TreePop();
                }
            }
            EditorGui::TreePop();
        }

        std::string pointHeader = "点光源 (" + std::to_string(activePointLightCount_) + " 個)###PointLights";
        if (EditorGui::TreeNode(pointHeader))
        {
            if (activePointLightCount_ == 0)
            {
                ImGui::TextUnformatted("このフレームに出ている点光源はない");
            }
            else
            {
                for (int i = 0; i < activePointLightCount_; ++i)
                {
                    std::string nodeLabel = "点光源 " + std::to_string(i);

                    bool isSelected = (selectedLightType_ == SelectedLightType::Point && selectedLightIndex_ == i);
                    if (ImGui::Selectable(nodeLabel.c_str(), isSelected))
                    {
                        SetSelectedLight(SelectedLightType::Point, i);
                    }

                    ImGui::SameLine();
                    ImGui::Text("(%.1f, %.1f, %.1f)",
                        pointLightData_[i].position.x,
                        pointLightData_[i].position.y,
                        pointLightData_[i].position.z);
                }
            }
            EditorGui::TreePop();
        }

        std::string spotHeader = "スポットライト (" + std::to_string(activeSpotLightCount_) + " 個)###SpotLights";
        if (EditorGui::TreeNode(spotHeader))
        {
            if (activeSpotLightCount_ == 0)
            {
                ImGui::TextUnformatted("このフレームに出ているスポットライトはない");
            }
            else
            {
                for (int i = 0; i < activeSpotLightCount_; ++i)
                {
                    std::string nodeLabel = "スポットライト " + std::to_string(i);

                    bool isSelected = (selectedLightType_ == SelectedLightType::Spot && selectedLightIndex_ == i);
                    if (ImGui::Selectable(nodeLabel.c_str(), isSelected))
                    {
                        SetSelectedLight(SelectedLightType::Spot, i);
                    }

                    ImGui::SameLine();
                    ImGui::Text("(%.1f, %.1f, %.1f)",
                        spotLightData_[i].position.x,
                        spotLightData_[i].position.y,
                        spotLightData_[i].position.z);
                }
            }
            EditorGui::TreePop();
        }
    }
}

}
