#ifndef TREE_WIND_HLSLI
#define TREE_WIND_HLSLI

// axisを軸にangleだけ回す行列
float3x3 AngleAxisTo3x3(float3 axis, float angle)
{
    float sine, cosine;
    sincos(angle, sine, cosine);
    float oneMinusCosine = 1.0f - cosine;

    return float3x3(
        oneMinusCosine * axis.x * axis.x + cosine, oneMinusCosine * axis.x * axis.y - axis.z * sine, oneMinusCosine * axis.z * axis.x + axis.y * sine,
        oneMinusCosine * axis.x * axis.y + axis.z * sine, oneMinusCosine * axis.y * axis.y + cosine, oneMinusCosine * axis.y * axis.z - axis.x * sine,
        oneMinusCosine * axis.z * axis.x - axis.y * sine, oneMinusCosine * axis.y * axis.z + axis.x * sine, oneMinusCosine * axis.z * axis.z + cosine
    );
}

// 1本の木にかかる風
struct TreeWind
{
    float3x3 bendRotation; // 幹のしなり
    float strength; // 突風を足した風の強さ
    float time;
    float treePhase; // 木ごとの揺れのずれ
};

TreeWind EvaluateTreeWind(float3 rootPosition, float heightRatio,
    float2 windDirection, float2 windOffset, float windSpeed, float windTime,
    float gustScale, float gustStrength, float windSpeedMultiplier, float trunkFlexibility,
    Texture2D<float> windMap, SamplerState windSampler)
{
    TreeWind wind;

    // 風の強さ
    float2 direction = normalize(windDirection);
    float2 windUV = rootPosition.xz * gustScale - windOffset * windSpeedMultiplier * 0.05f;
    float gust = smoothstep(0.2f, 0.8f, windMap.SampleLevel(windSampler, windUV, 0).r);
    wind.strength = windSpeed * (1.0f + gust * gustStrength);

    // 木ごとに揺れのタイミングをずらす
    wind.treePhase = dot(rootPosition.xz, float2(0.13f, 0.17f));
    wind.time = windTime * windSpeedMultiplier;

    // 幹のしなり
    float swayWave = sin(wind.time + wind.treePhase) * 0.3f + 0.7f;
    float bendAngle = swayWave * heightRatio * heightRatio * trunkFlexibility * wind.strength * 0.15f;
    wind.bendRotation = AngleAxisTo3x3(normalize(float3(-direction.y, 0.0f, direction.x)), bendAngle);
    return wind;
}

// 葉だけの細かい揺れ
float3 GetLeafFlutterOffset(TreeWind wind, float3 localPosition, float3 bentNormal, float leafFlutterAmount)
{
    float flutterPhase = dot(localPosition, float3(3.5f, 4.2f, 2.8f)) + wind.treePhase;
    float flutterWave = sin(wind.time * 14.0f + flutterPhase) * cos(wind.time * 9.0f + flutterPhase * 0.5f);
    return bentNormal * flutterWave * leafFlutterAmount * wind.strength;
}

#endif
