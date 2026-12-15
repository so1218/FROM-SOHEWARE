#pragma once
#include "MathUtils.h"

namespace FS
{

/// 雷の見た目と形と寿命と光の設定
struct LightningConfig
{
    // 見た目
    Vector3 coreColor = { 1.0f, 1.0f, 1.0f };
    Vector3 fringeColor = { 0.1f, 0.5f, 1.0f };
    float thickness = 0.5f;
    float coreThickness = 0.15f;
    float corePower = 4.0f;
    float glowPower = 2.5f;
    float emissiveIntensity = 50.0f;

    // 形
    int fractalDepth = 6;
    float displacement = 20.0f;
    float branchProbability = 0.3f;
    float branchLengthScale = 0.6f;

    // 寿命と明滅
    float durationMin = 0.08f;
    float durationMax = 0.35f;
    float flickerSpeed = 60.0f;
    float flickerMin = 0.4f;
    float flickerMax = 1.2f;

    // 落ちた場所を照らす光
    Vector4 lightColor = { 0.7f, 0.85f, 1.0f, 1.0f };
    float lightIntensityMax = 150.0f;
    float lightRadius = 100.0f;
    float lightHeightOffset = 10.0f;
    float volumetricScattering = 5.0f;
};

/// 雷の幹か枝の1本の線
struct LightningPath
{
    std::vector<Vector3> points;
    float thicknessScale = 1.0f; // 枝は幹より細くする
};

}
