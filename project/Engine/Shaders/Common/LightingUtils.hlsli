#ifndef LIGHTING_UTILS_HLSLI
#define LIGHTING_UTILS_HLSLI

#include "ShaderConstants.hlsli"
#include "PBRUtils.hlsli"

// 平行光源で照らし、マテリアルの照らし方で計算を切り替える
float3 ApplyDirectionalLights(
    SurfaceData surface, float3 toEye, float shadowFactor, const DirectionalLight directionalLights[MAX_DIRECTIONAL_LIGHTS],
    Texture2D<float4> toonRamp, SamplerState clampSampler)
{
    float3 finalColor = float3(0.0f, 0.0f, 0.0f);
    float roughness = clamp(surface.roughness, 0.05f, 1.0f);
    float metalness = saturate(surface.metalness);

    for (int i = 0; i < MAX_DIRECTIONAL_LIGHTS; ++i)
    {
        if (directionalLights[i].enable == 0)
            continue;

        float3 lightDirection = normalize(-directionalLights[i].direction);
        float3 lightColor = directionalLights[i].color.rgb * directionalLights[i].color.a;
        float lightIntensity = directionalLights[i].intensity;

        float NdotL = dot(surface.normal, lightDirection);
        float saturateNdotL = saturate(NdotL);

        // 自己陰と落ち影を合わせた明るさ
        float combinedShadow = saturateNdotL;
        if (i == 0)
            combinedShadow *= shadowFactor;

        float3 radiance = float3(0.0f, 0.0f, 0.0f);

        if (surface.lightMode == SHADING_MODEL_PBR)
        {
            radiance = CalculatePBR(surface.pbrAlbedo, surface.normal, toEye, lightDirection, lightColor, lightIntensity, roughness, metalness);
            if (i == 0)
            {
                radiance *= shadowFactor; // shadowFactorにはもう影の濃さが入っている
            }
        }
        else
        {
            float3 diffuse = float3(0.0f, 0.0f, 0.0f);
            float3 specular = float3(0.0f, 0.0f, 0.0f);

            if (surface.lightMode == SHADING_MODEL_HALFLAMBERT)
            {
                float halfLambert = pow(saturateNdotL * 0.5f + 0.5f, surface.diffuseReflection);
                if (i == 0)
                    halfLambert *= shadowFactor;
                diffuse = surface.albedo * lightColor * halfLambert * lightIntensity;
            }
            else if (surface.lightMode == SHADING_MODEL_PHONG)
            {
                diffuse = surface.albedo * lightColor * combinedShadow * lightIntensity;
                if (NdotL > 0.0f)
                {
                    float3 halfVector = normalize(lightDirection + toEye);
                    float spec = pow(saturate(dot(surface.normal, halfVector)), surface.shininess);
                    specular = surface.specularColor * lightColor * spec * lightIntensity;
                    if (i == 0)
                        specular *= shadowFactor;
                }
            }
            else if (surface.lightMode == SHADING_MODEL_TOON)
            {
                float rampU = NdotL * 0.5f + 0.5f;
                if (i == 0)
                    rampU *= shadowFactor;
                float3 rampColor = toonRamp.Sample(clampSampler, float2(rampU, 0.5f)).rgb;
                diffuse = surface.albedo * rampColor * lightColor * lightIntensity;
            }
            radiance = diffuse + specular;
        }
        finalColor += radiance;
    }

    return finalColor;
}

// PBRだけで照らし、トゥーンランプを持たない地形や木の幹で使う
float3 ApplyDirectionalLightsPBR(
    SurfaceData surface, float3 toEye, float shadowFactor, const DirectionalLight directionalLights[MAX_DIRECTIONAL_LIGHTS])
{
    float3 finalColor = float3(0.0f, 0.0f, 0.0f);
    float roughness = clamp(surface.roughness, 0.05f, 1.0f);
    float metalness = saturate(surface.metalness);

    for (int i = 0; i < MAX_DIRECTIONAL_LIGHTS; ++i)
    {
        if (directionalLights[i].enable == 0)
            continue;

        float3 lightDirection = normalize(-directionalLights[i].direction);
        float3 lightColor = directionalLights[i].color.rgb * directionalLights[i].color.a;
        float3 radiance = CalculatePBR(surface.pbrAlbedo, surface.normal, toEye, lightDirection, lightColor, directionalLights[i].intensity, roughness, metalness);
        if (i == 0)
            radiance *= shadowFactor;

        finalColor += radiance;
    }
    return finalColor;
}

// 点光源で照らす
float3 ApplyPointLights(
    SurfaceData surface, float3 worldPosition, float3 toEye,
    const PointLight pointLights[MAX_POINT_LIGHTS])
{
    float3 finalColor = float3(0.0f, 0.0f, 0.0f);

    for (int i = 0; i < MAX_POINT_LIGHTS; ++i)
    {
        if (pointLights[i].enable == 0)
            continue;

        float3 lightVec = pointLights[i].position - worldPosition;
        float distance = length(lightVec);
        float radius = pointLights[i].radius;
        if (distance > radius)
            continue;

        float3 lightDirection = (distance > 0.001f) ? (lightVec / distance) : float3(0.0f, 1.0f, 0.0f);
        float attenuation = pow(saturate(1.0f - distance / radius), 2.0f);

        float3 lightColor = pointLights[i].color.rgb;
        float3 radiance = float3(0.0f, 0.0f, 0.0f);

        if (surface.lightMode == SHADING_MODEL_PBR)
        {
            radiance = CalculatePBR(surface.pbrAlbedo, surface.normal, toEye, lightDirection, lightColor, pointLights[i].intensity, surface.roughness, surface.metalness) * attenuation;
        }
        else
        {
            float NdotL = saturate(dot(surface.normal, lightDirection));
            float3 diffuse = surface.albedo * lightColor * NdotL * pointLights[i].intensity * attenuation;

            float3 specular = float3(0, 0, 0);
            if (NdotL > 0.0f)
            {
                float3 halfVector = normalize(lightDirection + toEye);
                float spec = pow(saturate(dot(surface.normal, halfVector)), surface.shininess);
                specular = surface.specularColor * lightColor * pointLights[i].intensity * spec * attenuation;
            }
            radiance = diffuse + specular;
        }
        finalColor += radiance;
    }
    return finalColor;
}

// スポットライトで照らす
float3 ApplySpotLights(
    SurfaceData surface, float3 worldPosition, float3 toEye,
    const SpotLight spotLights[MAX_SPOT_LIGHTS])
{
    float3 finalColor = float3(0.0f, 0.0f, 0.0f);

    for (int i = 0; i < MAX_SPOT_LIGHTS; ++i)
    {
        if (spotLights[i].enable == 0)
            continue;

        float3 lightVecFromLight = worldPosition - spotLights[i].position;
        float distance = length(lightVecFromLight);
        if (distance > spotLights[i].distance)
            continue;

        float3 directionFromLight = (distance > 0.001f) ? (lightVecFromLight / distance) : normalize(spotLights[i].direction);

        float distanceAtt = pow(saturate(1.0f - distance / spotLights[i].distance), 2.0f);
        float coneDot = dot(normalize(spotLights[i].direction), directionFromLight);
        float angleAtt = smoothstep(spotLights[i].cosAngle, lerp(1.0f, spotLights[i].cosAngle, 0.8f), coneDot);
        float attenuation = distanceAtt * angleAtt;

        if (attenuation <= 0.0f)
            continue;

        float3 lightColor = spotLights[i].color.rgb;
        float lightIntensity = spotLights[i].intensity;
        float3 toLight = -directionFromLight;
        float3 radiance = float3(0.0f, 0.0f, 0.0f);

        if (surface.lightMode == SHADING_MODEL_PBR)
        {
            float3 reflection = reflect(-toEye, surface.normal);
            float fakeSourceRadius = 0.1f;
            float3 closestPoint = toLight + reflection * clamp(dot(toLight, reflection), 0.0f, fakeSourceRadius);

            float alpha = surface.roughness * surface.roughness;
            float modifiedRoughness = sqrt(saturate(alpha + (fakeSourceRadius / max(distance, 0.001f) * 0.5f)));

            radiance = CalculatePBR(surface.pbrAlbedo, surface.normal, toEye, normalize(closestPoint), lightColor, lightIntensity, modifiedRoughness, surface.metalness) * attenuation;
        }
        else
        {
            float NdotL = saturate(dot(surface.normal, toLight));
            float3 diffuse = surface.albedo * lightColor * NdotL * lightIntensity * attenuation;

            float3 specular = float3(0, 0, 0);
            if (NdotL > 0.0f)
            {
                float3 halfVector = normalize(toLight + toEye);
                float spec = pow(saturate(dot(surface.normal, halfVector)), surface.shininess);
                specular = surface.specularColor * lightColor * lightIntensity * spec * attenuation;
            }
            radiance = diffuse + specular;
        }
        finalColor += radiance;
    }
    return finalColor;
}

// 環境光で、PBRは環境マップの鏡面反射と弱い拡散光、それ以外は環境マップの色を足す
float3 ApplyAmbient(
    SurfaceData surface, float3 toEye, float shadowFactor, float shadowEnvStrength, float environmentIntensity,
    TextureCube<float4> environmentTexture, SamplerState environmentSampler)
{
    float3 reflectionVector = reflect(-toEye, surface.normal);
    float ambientOcclusion = lerp(shadowEnvStrength, 1.0f, shadowFactor);

    if (surface.lightMode != SHADING_MODEL_PBR)
    {
        float3 envColor = environmentTexture.Sample(environmentSampler, reflectionVector).rgb;
        return envColor * environmentIntensity * ambientOcclusion;
    }

    float NdotV = max(dot(surface.normal, toEye), 0.0f);
    float3 specularRatio = FresnelSchlickRoughness(NdotV, 0.04f.xxx, surface.roughness);
    float3 diffuseRatio = (1.0f.xxx - specularRatio) * (1.0f - surface.metalness);
    float3 ambientDiffuse = diffuseRatio * surface.pbrAlbedo * 0.03f;

    float3 envColor = environmentTexture.SampleLevel(environmentSampler, reflectionVector, surface.roughness * 6.0f).rgb;
    float3 F0 = lerp(0.04f.xxx, surface.pbrAlbedo, surface.metalness);
    float3 ambientSpecular = envColor * FresnelSchlickRoughness(NdotV, F0, surface.roughness);

    return (ambientDiffuse + ambientSpecular) * environmentIntensity * ambientOcclusion;
}

// 輪郭ほど明るくするリムライト
float3 ApplyRimLight(
    float3 normal, float3 toEye, float3 toLight,
    float rimPower, int rimUseLightDir, float3 rimColor, float rimIntensity)
{
    float NdotV = saturate(dot(normal, toEye));
    float rim = 1.0f - NdotV;
    rim = pow(rim, max(rimPower, 0.001f));

    // rimUseLightDirのときは、光の当たっている側だけを光らせる
    if (rimUseLightDir != 0)
    {
        float NdotL = saturate(dot(normal, toLight));
        rim *= NdotL;
    }

    return rimColor * rim * rimIntensity;
}

#endif
