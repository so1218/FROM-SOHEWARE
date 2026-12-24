#include "pch.h"
#include "EnvironmentManager.h"
#include "TimeManager.h"
#include "LightManager.h"
#include "Engine.h"
#include "GraphicsDevice.h"
#include "PropertyBinder.h"
#include "Inspector.h"
#include "EditorGui.h"

namespace FS
{

EnvironmentManager::EnvironmentManager() = default;
EnvironmentManager::~EnvironmentManager() = default;

void EnvironmentManager::Initialize(Engine* engine)
{
    constantBuffer_ = GpuBufferFactory::CreateMappedConstantBuffer(
        engine->GetGraphicsDevice()->GetDevice(),
        &cbData_
    );

    engine_ = engine;
}

void EnvironmentManager::LoadSettings(const std::string& groupName)
{
    // 前の設定のImGuiの項目と値の結び付きは、PropertyBinderごと作り直して捨てる
    binder_ = std::make_unique<PropertyBinder>(engine_, groupName);

    // 時間の進み方
    binder_->Bind("TimeOfDay", &timeOfDay_, 12.0f, 0.1f, 0.0f, 24.0f);
    binder_->Bind("TimeSpeedMultiplier", &timeSpeedMultiplier_, 24.0f, 1.0f, -100.0f, 1000.0f);
    binder_->Bind("IsSunDrivenByTime", &isSunDrivenByTime_, true);
    binder_->Bind("DuskStartHour", &duskStartHour_, 17.0f, 0.05f, 12.0f, 24.0f);
    binder_->Bind("SunsetHour", &sunsetHour_, 18.0f, 0.05f, 12.0f, 24.0f);
    binder_->Bind("NightHour", &nightHour_, 19.0f, 0.05f, 12.0f, 24.0f);

    // 時間帯ごとの色
    binder_->BindColor("Night_ZenithColor", &profileNight_.zenithColor, { 0.05f, 0.15f, 0.4f });
    binder_->BindColor("Night_HorizonColor", &profileNight_.horizonColor, { 0.4f, 0.6f, 0.8f });
    binder_->Bind("Night_AtmoGlow", &profileNight_.sunAtmosphereGlow, 0.5f, 0.01f, 0.0f, 2.0f);
    binder_->BindColor("Night_LightColor", &profileNight_.directionalLightColor, { 1.0f, 0.95f, 0.9f });
    binder_->Bind("Night_LightIntensity", &profileNight_.directionalLightIntensity, 1.0f, 0.01f, 0.0f, 5.0f);
    binder_->BindColor("Night_AmbientSky", &profileNight_.ambientSkyColor, { 0.015f, 0.02f, 0.04f });
    binder_->BindColor("Night_AmbientGround", &profileNight_.ambientGroundColor, { 0.005f, 0.005f, 0.008f });

    binder_->BindColor("Sunrise_ZenithColor", &profileSunrise_.zenithColor, { 0.05f, 0.15f, 0.4f });
    binder_->BindColor("Sunrise_HorizonColor", &profileSunrise_.horizonColor, { 0.4f, 0.6f, 0.8f });
    binder_->Bind("Sunrise_AtmoGlow", &profileSunrise_.sunAtmosphereGlow, 0.5f, 0.01f, 0.0f, 2.0f);
    binder_->BindColor("Sunrise_LightColor", &profileSunrise_.directionalLightColor, { 1.0f, 0.95f, 0.9f });
    binder_->Bind("Sunrise_LightIntensity", &profileSunrise_.directionalLightIntensity, 1.0f, 0.01f, 0.0f, 5.0f);
    binder_->BindColor("Sunrise_AmbientSky", &profileSunrise_.ambientSkyColor, { 0.2f, 0.16f, 0.15f });
    binder_->BindColor("Sunrise_AmbientGround", &profileSunrise_.ambientGroundColor, { 0.06f, 0.05f, 0.04f });

    binder_->BindColor("Day_ZenithColor", &profileDay_.zenithColor, { 0.05f, 0.15f, 0.4f });
    binder_->BindColor("Day_HorizonColor", &profileDay_.horizonColor, { 0.4f, 0.6f, 0.8f });
    binder_->Bind("Day_AtmoGlow", &profileDay_.sunAtmosphereGlow, 0.5f, 0.01f, 0.0f, 2.0f);
    binder_->BindColor("Day_LightColor", &profileDay_.directionalLightColor, { 1.0f, 0.95f, 0.9f });
    binder_->Bind("Day_LightIntensity", &profileDay_.directionalLightIntensity, 1.0f, 0.01f, 0.0f, 5.0f);
    binder_->BindColor("Day_AmbientSky", &profileDay_.ambientSkyColor, { 0.25f, 0.28f, 0.33f });
    binder_->BindColor("Day_AmbientGround", &profileDay_.ambientGroundColor, { 0.08f, 0.07f, 0.05f });

    binder_->BindColor("Sunset_ZenithColor", &profileSunset_.zenithColor, { 0.05f, 0.15f, 0.4f });
    binder_->BindColor("Sunset_HorizonColor", &profileSunset_.horizonColor, { 0.4f, 0.6f, 0.8f });
    binder_->Bind("Sunset_AtmoGlow", &profileSunset_.sunAtmosphereGlow, 0.5f, 0.01f, 0.0f, 2.0f);
    binder_->BindColor("Sunset_LightColor", &profileSunset_.directionalLightColor, { 1.0f, 0.95f, 0.9f });
    binder_->Bind("Sunset_LightIntensity", &profileSunset_.directionalLightIntensity, 1.0f, 0.01f, 0.0f, 5.0f);
    binder_->BindColor("Sunset_AmbientSky", &profileSunset_.ambientSkyColor, { 0.2f, 0.14f, 0.13f });
    binder_->BindColor("Sunset_AmbientGround", &profileSunset_.ambientGroundColor, { 0.06f, 0.04f, 0.03f });

    // 天候ごとの設定
    binder_->Bind("Sunny_TransitionSpeed", &profileSunny_.transitionSpeed, 0.1f, 0.005f, 0.001f, 2.0f);
    binder_->Bind("Sunny_CloudMin", &profileSunny_.cloudThreshold, 0.35f, 0.01f, 0.0f, 1.0f);
    binder_->Bind("Sunny_CloudShadow", &profileSunny_.cloudShadowBrightness, 0.60f, 0.01f, 0.0f, 1.0f);
    binder_->Bind("Sunny_LightDim", &profileSunny_.lightDimmer, 1.00f, 0.01f, 0.0f, 1.0f);
    binder_->Bind("Sunny_AtmoDim", &profileSunny_.atmosphereGlowDimmer, 1.00f, 0.01f, 0.0f, 1.0f);
    binder_->Bind("Sunny_Wetness", &profileSunny_.wetness, 0.00f, 0.01f, 0.0f, 1.0f);
    binder_->Bind("Sunny_RainIntens", &profileSunny_.rainIntensity, 0.0f, 0.01f, 0.0f, 1.0f);
    binder_->Bind("Sunny_WindDir", &profileSunny_.windDirection, { 1.0f, 0.0f }, 0.01f, -1.0f, 1.0f);
    binder_->Bind("Sunny_WindSpeed", &profileSunny_.windSpeed, 1.0f, 0.1f, 0.0f, 20.0f);
    binder_->Bind("Sunny_WindTurbul", &profileSunny_.windTurbulence, 0.2f, 0.01f, 0.0f, 1.0f);
    binder_->BindColor("Sunny_SkyZenith", &profileSunny_.skyZenithColor, { 0.05f, 0.15f, 0.4f });
    binder_->BindColor("Sunny_SkyHorizon", &profileSunny_.skyHorizonColor, { 0.4f, 0.6f, 0.8f });
    binder_->Bind("Sunny_SkyBlendWeight", &profileSunny_.skyColorBlendWeight, 0.00f, 0.01f, 0.0f, 1.0f);

    binder_->Bind("Rain_TransitionSpeed", &profileRain_.transitionSpeed, 0.1f, 0.005f, 0.001f, 2.0f);
    binder_->Bind("Rain_CloudMin", &profileRain_.cloudThreshold, 0.80f, 0.01f, 0.0f, 1.0f);
    binder_->Bind("Rain_CloudShadow", &profileRain_.cloudShadowBrightness, 0.90f, 0.01f, 0.0f, 1.0f);
    binder_->Bind("Rain_LightDim", &profileRain_.lightDimmer, 0.20f, 0.01f, 0.0f, 1.0f);
    binder_->Bind("Rain_AtmoDim", &profileRain_.atmosphereGlowDimmer, 0.20f, 0.01f, 0.0f, 1.0f);
    binder_->Bind("Rain_Wetness", &profileRain_.wetness, 0.50f, 0.01f, 0.0f, 1.0f);
    binder_->Bind("Rain_RainIntens", &profileRain_.rainIntensity, 0.8f, 0.01f, 0.0f, 1.0f);
    binder_->Bind("Rain_WindDir", &profileRain_.windDirection, { 1.0f, 0.0f }, 0.01f, -1.0f, 1.0f);
    binder_->Bind("Rain_WindSpeed", &profileRain_.windSpeed, 3.0f, 0.1f, 0.0f, 20.0f);
    binder_->Bind("Rain_WindTurbul", &profileRain_.windTurbulence, 0.5f, 0.01f, 0.0f, 1.0f);
    binder_->BindColor("Rain_SkyZenith", &profileRain_.skyZenithColor, { 0.12f, 0.15f, 0.2f });
    binder_->BindColor("Rain_SkyHorizon", &profileRain_.skyHorizonColor, { 0.3f, 0.32f, 0.35f });
    binder_->Bind("Rain_SkyBlendWeight", &profileRain_.skyColorBlendWeight, 0.70f, 0.01f, 0.0f, 1.0f);

    binder_->Bind("Thunder_TransitionSpeed", &profileThunder_.transitionSpeed, 0.1f, 0.005f, 0.001f, 2.0f);
    binder_->Bind("Thunder_CloudMin", &profileThunder_.cloudThreshold, 0.80f, 0.01f, 0.0f, 1.0f);
    binder_->Bind("Thunder_CloudShadow", &profileThunder_.cloudShadowBrightness, 0.95f, 0.01f, 0.0f, 1.0f);
    binder_->Bind("Thunder_LightDim", &profileThunder_.lightDimmer, 0.15f, 0.01f, 0.0f, 1.0f);
    binder_->Bind("Thunder_AtmoDim", &profileThunder_.atmosphereGlowDimmer, 0.10f, 0.01f, 0.0f, 1.0f);
    binder_->Bind("Thunder_Wetness", &profileThunder_.wetness, 0.50f, 0.01f, 0.0f, 1.0f);
    binder_->Bind("Thunder_RainIntens", &profileThunder_.rainIntensity, 1.0f, 0.01f, 0.0f, 1.0f);
    binder_->Bind("Thunder_WindDir", &profileThunder_.windDirection, { 1.0f, 0.0f }, 0.01f, -1.0f, 1.0f);
    binder_->Bind("Thunder_WindSpeed", &profileThunder_.windSpeed, 5.0f, 0.1f, 0.0f, 20.0f);
    binder_->Bind("Thunder_WindTurbul", &profileThunder_.windTurbulence, 0.8f, 0.01f, 0.0f, 1.0f);
    binder_->BindColor("Thunder_SkyZenith", &profileThunder_.skyZenithColor, { 0.04f, 0.05f, 0.08f });
    binder_->BindColor("Thunder_SkyHorizon", &profileThunder_.skyHorizonColor, { 0.15f, 0.14f, 0.18f });
    binder_->Bind("Thunder_SkyBlendWeight", &profileThunder_.skyColorBlendWeight, 0.85f, 0.01f, 0.0f, 1.0f);

    auto bindVisual = [&](const std::string& p, WeatherVisualParams& v)
        {
            // 地形
            binder_->Bind((p + "_V_Metal").c_str(), &v.metalness, v.metalness, 0.01f, 0.0f, 1.0f);
            binder_->Bind((p + "_V_Rough").c_str(), &v.roughness, v.roughness, 0.01f, 0.0f, 1.0f);
            binder_->Bind((p + "_V_EnvIntens").c_str(), &v.environmentMapIntensity, v.environmentMapIntensity, 0.01f, 0.0f, 5.0f);
            binder_->Bind((p + "_V_RippleSize").c_str(), &v.rippleSize, v.rippleSize, 0.1f, 0.0f, 10.0f);
            binder_->Bind((p + "_V_NormalIntens").c_str(), &v.normalIntensity, v.normalIntensity, 0.05f, 0.0f, 5.0f);
            binder_->BindColor((p + "_V_Color").c_str(), &v.color, v.color);
            binder_->Bind((p + "_V_Emissive").c_str(), &v.emissiveIntensity, v.emissiveIntensity, 0.1f, 0.0f, 50.0f);

        };

    // 霧の初期値はdefaultsから取る
    auto bindFog = [&](const std::string& p, FogProfile& fog, const FogProfile& defaults)
        {
            binder_->Bind((p + "_V_FogNoiseScale").c_str(), &fog.noiseScale, defaults.noiseScale, 0.001f, 0.001f, 1.0f);
            binder_->Bind((p + "_V_FogNoiseIntens").c_str(), &fog.noiseIntensity, defaults.noiseIntensity, 0.05f, 0.0f, 5.0f);
            binder_->Bind((p + "_V_FogHDensity").c_str(), &fog.heightDensity, defaults.heightDensity, 0.05f, 0.0f, 10.0f);
            binder_->Bind((p + "_V_FogHFalloff").c_str(), &fog.heightFalloff, defaults.heightFalloff, 0.01f, 0.0f, 2.0f);
            binder_->BindColor((p + "_V_FogAmbient").c_str(), &fog.ambientLight, defaults.ambientLight);
            binder_->Bind((p + "_V_FogExtinct").c_str(), &fog.extinction, defaults.extinction, 0.001f, 0.0f, 1.0f);
            binder_->Bind((p + "_V_FogErosion").c_str(), &fog.erosion, defaults.erosion, 0.01f, 0.0f, 1.0f);
            binder_->Bind((p + "_V_FogWindSpeedMultiplier").c_str(), &fog.windSpeedMultiplier, defaults.windSpeedMultiplier, 0.05f, 0.0f, 10.0f);
            binder_->Bind((p + "_V_FogSunScattering").c_str(), &fog.sunScattering, defaults.sunScattering, 0.1f, 0.0f, 50.0f);
        };

    bindVisual("Sunny", profileSunny_.visual);
    bindVisual("Rain", profileRain_.visual);
    bindVisual("Thunder", profileThunder_.visual);

    const FogProfile defaultFog;
    bindFog("Sunny", profileSunny_.visual.fog, defaultFog);
    bindFog("Rain", profileRain_.visual.fog, defaultFog);
    bindFog("Thunder", profileThunder_.visual.fog, defaultFog);

    // 昼と夜の霧は、はじめは今までの晴れの霧と同じにして、見た目を変えずに調整を始められるようにする
    bindFog("Day", fogDay_, profileSunny_.visual.fog);
    bindFog("Night", fogNight_, profileSunny_.visual.fog);

    // 始まりの天気
    binder_->BindCombo("StartWeather", &startWeather_, 0, "晴れ\0雨\0雷雨\0");
    const int weatherIndex = std::clamp(startWeather_, 0, static_cast<int>(WeatherState::Thunderstorm));
    currentWeather_ = static_cast<WeatherState>(weatherIndex);
    targetWeather_ = currentWeather_;
    weatherTransitionT_ = 1.0f;

    // 濡れ具合
    binder_->Bind("WettingTime", &wettingTime_, 20.0f, 0.5f, 0.1f, 600.0f);
    binder_->Bind("DryingTime", &dryingTime_, 120.0f, 0.5f, 0.1f, 600.0f);
    binder_->Bind("SurfaceWetFullLevel", &surfaceWetFullLevel_, 0.5f, 0.01f, 0.01f, 1.0f);
    binder_->Bind("WetRoughness", &wetRoughness_, 0.2f, 0.01f, 0.05f, 1.0f);
    binder_->Bind("WetDarkening", &wetDarkening_, 0.55f, 0.01f, 0.0f, 1.0f);
    wetness_ = GetWeatherProfile(currentWeather_).wetness;
}

inline FogProfile LerpFogProfile(const FogProfile& a, const FogProfile& b, float t)
{
    FogProfile result;
    result.noiseScale = FS::Math::Lerp(a.noiseScale, b.noiseScale, t);
    result.noiseIntensity = FS::Math::Lerp(a.noiseIntensity, b.noiseIntensity, t);
    result.heightDensity = FS::Math::Lerp(a.heightDensity, b.heightDensity, t);
    result.heightFalloff = FS::Math::Lerp(a.heightFalloff, b.heightFalloff, t);
    result.ambientLight = FS::Math::Lerp(a.ambientLight, b.ambientLight, t);
    result.extinction = FS::Math::Lerp(a.extinction, b.extinction, t);
    result.erosion = FS::Math::Lerp(a.erosion, b.erosion, t);
    result.windSpeedMultiplier = FS::Math::Lerp(a.windSpeedMultiplier, b.windSpeedMultiplier, t);
    result.sunScattering = FS::Math::Lerp(a.sunScattering, b.sunScattering, t);
    return result;
}

// 昼の霧をどれだけ使うかで、空の色と同じく5~7時で夜から昼へ、17~19時で昼から夜へ移る
inline float CalculateDayFogRatio(float timeOfDay)
{
    auto smooth = [](float value)
        {
            const float clamped = std::clamp(value, 0.0f, 1.0f);
            return clamped * clamped * (3.0f - 2.0f * clamped);
        };
    if (timeOfDay < 12.0f)
    {
        return smooth((timeOfDay - 5.0f) / 2.0f);
    }
    return 1.0f - smooth((timeOfDay - 17.0f) / 2.0f);
}

inline WeatherVisualParams LerpVisualParams(const WeatherVisualParams& a, const WeatherVisualParams& b, float t)
{
    WeatherVisualParams result;
    result.metalness = FS::Math::Lerp(a.metalness, b.metalness, t);
    result.roughness = FS::Math::Lerp(a.roughness, b.roughness, t);
    result.environmentMapIntensity = FS::Math::Lerp(a.environmentMapIntensity, b.environmentMapIntensity, t);
    result.rippleSize = FS::Math::Lerp(a.rippleSize, b.rippleSize, t);
    result.normalIntensity = FS::Math::Lerp(a.normalIntensity, b.normalIntensity, t);
    result.color = {
        FS::Math::Lerp(a.color.x, b.color.x, t),
        FS::Math::Lerp(a.color.y, b.color.y, t),
        FS::Math::Lerp(a.color.z, b.color.z, t),
        FS::Math::Lerp(a.color.w, b.color.w, t)
    };
    result.emissiveIntensity = FS::Math::Lerp(a.emissiveIntensity, b.emissiveIntensity, t);
    result.fog = LerpFogProfile(a.fog, b.fog, t);
    return result;
}

float EnvironmentManager::CalculateVisualTime(float time) const
{
    constexpr float kNoonHour = 12.0f;
    constexpr float kMinimumGap = 0.01f;
    if (time < kNoonHour)
    {
        return time;
    }

    const float duskStart = std::clamp(duskStartHour_, kNoonHour + kMinimumGap, 24.0f - kMinimumGap * 3.0f);
    const float sunset = std::clamp(sunsetHour_, duskStart + kMinimumGap, 24.0f - kMinimumGap * 2.0f);
    const float night = std::clamp(nightHour_, sunset + kMinimumGap, 24.0f - kMinimumGap);

    const float settingHours[] = { kNoonHour, duskStart, sunset, night, 24.0f };
    constexpr float kStandardHours[] = { kNoonHour, 17.0f, 18.0f, 19.0f, 24.0f };
    for (size_t index = 0; index + 1 < std::size(settingHours); ++index)
    {
        if (time < settingHours[index + 1])
        {
            const float ratio = (time - settingHours[index]) / (settingHours[index + 1] - settingHours[index]);
            return kStandardHours[index] + (kStandardHours[index + 1] - kStandardHours[index]) * ratio;
        }
    }
    return time;
}

void EnvironmentManager::Update(LightManager* lightManager)
{
    float deltaTime = TimeManager::GetInstance().GetDeltaTime();

    if (isTimeFlowEnabled_)
    {
        timeOfDay_ += (deltaTime / 60.0f) * timeSpeedMultiplier_;
    }
    while (timeOfDay_ >= 24.0f) { timeOfDay_ -= 24.0f; }
    while (timeOfDay_ < 0.0f) { timeOfDay_ += 24.0f; }

    // 太陽の向きと時間帯の色と霧は、見た目の時刻で決める
    const float visualTime = CalculateVisualTime(timeOfDay_);
    float timeOffset = visualTime - 6.0f;
    float angle = (timeOffset / 24.0f) * (Math::PI * 2.0f);

    Vector3 sunDirection;
    sunDirection.x = -std::cosf(angle); sunDirection.y = -std::sinf(angle); sunDirection.z = 0.3f;
    float length = std::sqrtf(sunDirection.x * sunDirection.x + sunDirection.y * sunDirection.y + sunDirection.z * sunDirection.z);
    sunDirection.x /= length; sunDirection.y /= length; sunDirection.z /= length;
    Vector3 moonDirection = { -sunDirection.x, -sunDirection.y, -sunDirection.z };
    sunDirection_ = sunDirection;

    if (visualTime >= 5.0f && visualTime < 6.0f)
    {
        float t = (visualTime - 5.0f) / 1.0f;
        currentProfile_ = BlendProfiles(profileNight_, profileSunrise_, t);
    }
    else if (visualTime >= 6.0f && visualTime < 7.0f)
    {
        float t = (visualTime - 6.0f) / 1.0f;
        currentProfile_ = BlendProfiles(profileSunrise_, profileDay_, t);
    }
    else if (visualTime >= 7.0f && visualTime < 17.0f)
    {
        currentProfile_ = profileDay_;
    }
    else if (visualTime >= 17.0f && visualTime < 18.0f)
    {
        float t = (visualTime - 17.0f) / 1.0f;
        currentProfile_ = BlendProfiles(profileDay_, profileSunset_, t);
    }
    else if (visualTime >= 18.0f && visualTime < 19.0f)
    {
        float t = (visualTime - 18.0f) / 1.0f;
        currentProfile_ = BlendProfiles(profileSunset_, profileNight_, t);
    }
    else
    {
        currentProfile_ = profileNight_;
    }

    // 天候の遷移
    if (weatherTransitionT_ < 1.0f)
    {
        float currentSpeed = GetCurrentTransitionSpeed();

        weatherTransitionT_ += deltaTime * currentSpeed;
        if (weatherTransitionT_ >= 1.0f)
        {
            weatherTransitionT_ = 1.0f;
            currentWeather_ = targetWeather_;
            hasTransitionFrom_ = false;
        }
    }

    const WeatherProfile& currentW = hasTransitionFrom_ ? transitionFrom_ : GetWeatherProfile(currentWeather_);
    const WeatherProfile& targetW = GetWeatherProfile(targetWeather_);

    // 天候の値を混ぜる
    currentWeatherProfile_.cloudThreshold = FS::Math::Lerp(currentW.cloudThreshold, targetW.cloudThreshold, weatherTransitionT_);
    currentWeatherProfile_.cloudShadowBrightness = FS::Math::Lerp(currentW.cloudShadowBrightness, targetW.cloudShadowBrightness, weatherTransitionT_);
    currentWeatherProfile_.lightDimmer = FS::Math::Lerp(currentW.lightDimmer, targetW.lightDimmer, weatherTransitionT_);
    currentWeatherProfile_.atmosphereGlowDimmer = FS::Math::Lerp(currentW.atmosphereGlowDimmer, targetW.atmosphereGlowDimmer, weatherTransitionT_);
    currentWeatherProfile_.wetness = FS::Math::Lerp(currentW.wetness, targetW.wetness, weatherTransitionT_);
    currentWeatherProfile_.rainIntensity = FS::Math::Lerp(currentW.rainIntensity, targetW.rainIntensity, weatherTransitionT_);
    currentWeatherProfile_.windSpeed = FS::Math::Lerp(currentW.windSpeed, targetW.windSpeed, weatherTransitionT_);
    currentWeatherProfile_.windTurbulence = FS::Math::Lerp(currentW.windTurbulence, targetW.windTurbulence, weatherTransitionT_);
    currentWeatherProfile_.skyZenithColor = FS::Math::Lerp(currentW.skyZenithColor, targetW.skyZenithColor, weatherTransitionT_);
    currentWeatherProfile_.skyHorizonColor = FS::Math::Lerp(currentW.skyHorizonColor, targetW.skyHorizonColor, weatherTransitionT_);
    currentWeatherProfile_.skyColorBlendWeight = FS::Math::Lerp(currentW.skyColorBlendWeight, targetW.skyColorBlendWeight, weatherTransitionT_);

    currentVisualParams_ = LerpVisualParams(currentW.visual, targetW.visual, weatherTransitionT_);

    // 霧は、晴れなら昼と夜を時間で混ぜた値、雨と雷雨なら天候の値を使い、天候の移り変わりに合わせて混ぜる
    const FogProfile timeOfDayFog = LerpFogProfile(fogNight_, fogDay_, CalculateDayFogRatio(visualTime));
    auto GetWeatherFog = [&](WeatherState state, const WeatherProfile& profile) -> const FogProfile&
        {
            return (state == WeatherState::Sunny) ? timeOfDayFog : profile.visual.fog;
        };
    // 途中から切り替えたときは、その時点の霧から混ぜる
    const FogProfile& fromFog = hasTransitionFrom_ ? transitionFrom_.visual.fog : GetWeatherFog(currentWeather_, currentW);
    currentVisualParams_.fog = LerpFogProfile(fromFog, GetWeatherFog(targetWeather_, targetW), weatherTransitionT_);

    float currentAngle = std::atan2(currentW.windDirection.y, currentW.windDirection.x);
    float targetAngle = std::atan2(targetW.windDirection.y, targetW.windDirection.x);

    // 遠回りせず、近いほうへ回す
    float deltaAngle = targetAngle - currentAngle;
    while (deltaAngle > Math::PI)
    {
        deltaAngle -= Math::PI * 2.0f;
    }
    while (deltaAngle < -Math::PI)
    {
        deltaAngle += Math::PI * 2.0f;
    }

    float blendedAngle = currentAngle + deltaAngle * weatherTransitionT_;

    // 角度から作るので、長さはもう1
    currentWeatherProfile_.windDirection = { std::cos(blendedAngle), std::sin(blendedAngle) };

    // 濡れ具合は天候の遷移とは別に、濡れるときは早く、乾くときはゆっくり変える
    const float targetWetness = currentWeatherProfile_.wetness;
    const float wetChangeTime = (targetWetness > wetness_) ? wettingTime_ : dryingTime_;
    const float wetStep = deltaTime / (std::max)(wetChangeTime, 0.1f);
    wetness_ = (targetWetness > wetness_)
        ? (std::min)(wetness_ + wetStep, targetWetness)
        : (std::max)(wetness_ - wetStep, targetWetness);

    // 時間帯の色に天候を掛ける
    float finalLightIntensity = currentProfile_.directionalLightIntensity * currentWeatherProfile_.lightDimmer;

    auto lightData = lightManager->GetDirectionalLightData();
    if (isSunDrivenByTime_)
    {
        lightManager->MarkDirectionalLightDrivenByTime();
        // 太陽はEnvironmentが受け持つので、シーンに保存した平行光源0の「使う」がオフでも光らせる
        lightData[0].enable = true;
        if (sunDirection.y <= 0.0f)
        {
            lightData[0].direction = sunDirection;
        }
        else
        {
            lightData[0].direction = moonDirection;
        }
        lightData[0].intensity = finalLightIntensity;
        lightData[0].volumetricScatteringIntensity = currentVisualParams_.fog.sunScattering;
        lightData[0].color = { currentProfile_.directionalLightColor.x, currentProfile_.directionalLightColor.y, currentProfile_.directionalLightColor.z, 1.0f };
    }
    else if (lightData[0].direction.LengthSq() > 0.0f)
    {
        // 空の太陽の円盤と蛍が読む向きを、手で決めた平行光源に合わせる
        sunDirection_ = lightData[0].direction.Normalize();
    }

    // 空の色に天候の色を混ぜる
    float skyBlendWeight = currentWeatherProfile_.skyColorBlendWeight;
    currentProfile_.zenithColor = FS::Math::Lerp(currentProfile_.zenithColor, currentWeatherProfile_.skyZenithColor, skyBlendWeight);
    currentProfile_.horizonColor = FS::Math::Lerp(currentProfile_.horizonColor, currentWeatherProfile_.skyHorizonColor, skyBlendWeight);

    // 雲が出ると、太陽のまわりの光も弱くする
    currentProfile_.sunAtmosphereGlow *= currentWeatherProfile_.atmosphereGlowDimmer;

    // 風の模様は、経過時間に風速を掛けた時間で動かす
    accumulatedWindTime_ += currentWeatherProfile_.windSpeed * deltaTime;
    windOffset_.x += currentWeatherProfile_.windDirection.x * currentWeatherProfile_.windSpeed * deltaTime;
    windOffset_.y += currentWeatherProfile_.windDirection.y * currentWeatherProfile_.windSpeed * deltaTime;

    if (cbData_)
    {
        cbData_->wetness = wetness_;
        cbData_->surfaceWetness = std::clamp(wetness_ / (std::max)(surfaceWetFullLevel_, 0.01f), 0.0f, 1.0f);
        cbData_->wetRoughness = wetRoughness_;
        cbData_->wetDarkening = wetDarkening_;
        cbData_->rainIntensity = currentWeatherProfile_.rainIntensity;
        cbData_->windDirection = currentWeatherProfile_.windDirection;
        cbData_->windSpeed = currentWeatherProfile_.windSpeed;
        cbData_->windTime = accumulatedWindTime_;
        cbData_->windOffset = windOffset_;
        cbData_->windTurbulence = currentWeatherProfile_.windTurbulence;

        // 雨や雷雨では空の光が雲で散らされるので、天候が空の色を変える強さだけ環境光の色味を抜く
        auto removeTint = [skyBlendWeight](const Vector3& color)
            {
                float luminance = color.x * 0.2126f + color.y * 0.7152f + color.z * 0.0722f;
                return FS::Math::Lerp(color, Vector3{ luminance, luminance, luminance }, skyBlendWeight);
            };
        const Vector3 ambientSky = removeTint(currentProfile_.ambientSkyColor);
        const Vector3 ambientGround = removeTint(currentProfile_.ambientGroundColor);
        cbData_->ambientSkyColor = { ambientSky.x, ambientSky.y, ambientSky.z, 1.0f };
        cbData_->ambientGroundColor = { ambientGround.x, ambientGround.y, ambientGround.z, 1.0f };
    }
}

void EnvironmentManager::DebugGui()
{
    // ステージの設定を読み込む前は、調整する値がない
    if (!binder_)
    {
        return;
    }

    if (Inspector::Begin(InspectorCategory::kTimeAndWeather, "時間帯", binder_.get()))
    {
        DrawTimeOfDaySettings();
        Inspector::End();
    }

    if (Inspector::Begin(InspectorCategory::kTimeAndWeather, "天気", binder_.get()))
    {
        DrawWeatherSettings();
        Inspector::End();
    }
}

void EnvironmentManager::DrawTimeOfDaySettings()
{
    const int hour = static_cast<int>(timeOfDay_);
    const int minute = static_cast<int>((timeOfDay_ - hour) * 60.0f);
    ImGui::Text("今の時刻: %02d:%02d", hour, minute);

    binder_->Draw("TimeOfDay", "時刻 (0~24 時)");
    binder_->Draw("TimeSpeedMultiplier", "時間の進む速さの倍率");
    binder_->Draw("IsSunDrivenByTime", "時刻で太陽を動かす");

    EditorGui::SubHeading("夕方の移り変わり (標準は 17 / 18 / 19 時)");
    binder_->Draw("DuskStartHour", "夕焼けになり始める時刻");
    binder_->Draw("SunsetHour", "日が沈む時刻");
    binder_->Draw("NightHour", "夜になりきる時刻");

    struct ProfileTab
    {
        const char* label;
        const char* keyPrefix;
    };

    // 時間帯ごとの色は、タブで切り替える
    // 絞り込んでいる間はタブの中が見えないので、どの時間帯の項目かを名前の前に付けて全部並べる
    EditorGui::SubHeading("時間帯ごとの空と光");
    const ProfileTab timeTabs[] = { { "夜 (0 時)", "Night" }, { "朝 (6 時)", "Sunrise" }, { "昼 (12 時)", "Day" }, { "夕方 (18 時)", "Sunset" } };
    auto drawTimeProfile = [this](const std::string& labelPrefix, const std::string& keyPrefix)
        {
            binder_->Draw(keyPrefix + "_ZenithColor", labelPrefix + "天頂の色");
            binder_->Draw(keyPrefix + "_HorizonColor", labelPrefix + "地平線の色");
            binder_->Draw(keyPrefix + "_AtmoGlow", labelPrefix + "大気の光の強さ");
            binder_->Draw(keyPrefix + "_LightColor", labelPrefix + "太陽と月の光の色");
            binder_->Draw(keyPrefix + "_LightIntensity", labelPrefix + "太陽と月の光の強さ");
            binder_->Draw(keyPrefix + "_AmbientSky", labelPrefix + "環境光 (空から)");
            binder_->Draw(keyPrefix + "_AmbientGround", labelPrefix + "環境光 (地面の照り返し)");
        };
    if (Inspector::IsFiltering())
    {
        for (const ProfileTab& tab : timeTabs)
        {
            drawTimeProfile(std::string(tab.label) + ": ", tab.keyPrefix);
        }
    }
    else if (ImGui::BeginTabBar("TimeOfDayProfiles"))
    {
        for (const ProfileTab& tab : timeTabs)
        {
            if (ImGui::BeginTabItem(tab.label))
            {
                drawTimeProfile("", tab.keyPrefix);
                ImGui::EndTabItem();
            }
        }
        ImGui::EndTabBar();
    }

    EditorGui::SubHeading("晴れのときの霧");
    const ProfileTab fogTabs[] = { { "昼の霧", "Day" }, { "夜の霧", "Night" } };
    if (Inspector::IsFiltering())
    {
        for (const ProfileTab& tab : fogTabs)
        {
            DrawFogSettings(tab.keyPrefix, std::string(tab.label) + ": ");
        }
    }
    else if (ImGui::BeginTabBar("TimeOfDayFog"))
    {
        for (const ProfileTab& tab : fogTabs)
        {
            if (ImGui::BeginTabItem(tab.label))
            {
                DrawFogSettings(tab.keyPrefix, "");
                ImGui::EndTabItem();
            }
        }
        ImGui::EndTabBar();
    }
}

void EnvironmentManager::DrawWeatherSettings()
{
    const char* weatherNames[] = { "晴れ", "雨", "雷雨" };

    ImGui::Text("今の天気: %s  →  向かっている天気: %s",
        weatherNames[static_cast<int>(currentWeather_)],
        weatherNames[static_cast<int>(targetWeather_)]);

    // 向かっている天気のボタンは、押している色にして分かるようにする
    auto drawWeatherButton = [this](const char* label, WeatherState state)
        {
            const bool isTarget = targetWeather_ == state;
            if (isTarget)
            {
                ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
            }
            if (ImGui::Button(label, ImVec2(ImGui::GetFontSize() * 5.0f, 0.0f)))
            {
                RequestWeatherChange(state);
            }
            if (isTarget)
            {
                ImGui::PopStyleColor();
            }
        };
    drawWeatherButton("晴れ", WeatherState::Sunny);
    ImGui::SameLine();
    drawWeatherButton("雨", WeatherState::Rain);
    ImGui::SameLine();
    drawWeatherButton("雷雨", WeatherState::Thunderstorm);

    binder_->Draw("StartWeather", "始まりの天気");

    EditorGui::SubHeading("濡れ具合");
    ImGui::Text("今の濡れ具合: %.2f", wetness_);
    binder_->Draw("WettingTime", "0 から 1 まで濡れる時間 (秒)");
    binder_->Draw("DryingTime", "1 から 0 まで乾く時間 (秒)");
    binder_->Draw("SurfaceWetFullLevel", "モデルと木の幹が濡れきる濡れ具合");
    binder_->Draw("WetRoughness", "濡れきったときの粗さ");
    binder_->Draw("WetDarkening", "濡れきったときの色の暗さ (掛ける値)");

    EditorGui::SubHeading("天気ごとの設定");
    int editingIndex = static_cast<int>(editingWeather_);
    if (ImGui::Combo("編集する天気", &editingIndex, weatherNames, IM_ARRAYSIZE(weatherNames)))
    {
        editingWeather_ = static_cast<WeatherState>(editingIndex);
    }

    const char* prefixes[] = { "Sunny", "Rain", "Thunder" };
    const std::string p = prefixes[editingIndex];

    binder_->Draw(p + "_TransitionSpeed", "この天気へ移る速さ");

    if (EditorGui::TreeNode("雲と大気"))
    {
        binder_->Draw(p + "_CloudMin", "雲が出る濃さ (大きいほど雲が減る)");
        binder_->Draw(p + "_CloudShadow", "雲の陰の明るさ");
        binder_->Draw(p + "_LightDim", "太陽と月の光を遮る割合");
        binder_->Draw(p + "_AtmoDim", "大気の光を弱める割合");
        binder_->Draw(p + "_Wetness", "濡れ具合 (地面・モデル・木の幹)");
        binder_->Draw(p + "_SkyZenith", "天頂の色");
        binder_->Draw(p + "_SkyHorizon", "地平線の色");
        binder_->Draw(p + "_SkyBlendWeight", "空の色をこの天気の色に寄せる割合");
        EditorGui::TreePop();
    }

    if (EditorGui::TreeNode("雨と風"))
    {
        binder_->Draw(p + "_RainIntens", "雨の強さ");
        binder_->Draw(p + "_WindDir", "風の向き");
        binder_->Draw(p + "_WindSpeed", "風の速さ");
        binder_->Draw(p + "_WindTurbul", "風の乱れ");
        EditorGui::TreePop();
    }

    if (EditorGui::TreeNode("地面の質感"))
    {
        binder_->Draw(p + "_V_Metal", "メタリック");
        binder_->Draw(p + "_V_Rough", "ラフネス");
        binder_->Draw(p + "_V_EnvIntens", "環境マップの映り込み");
        binder_->Draw(p + "_V_RippleSize", "波紋の大きさ");
        binder_->Draw(p + "_V_NormalIntens", "法線の強さ");
        binder_->Draw(p + "_V_Color", "色");
        binder_->Draw(p + "_V_Emissive", "発光の強さ");
        EditorGui::TreePop();
    }

    if (editingWeather_ != WeatherState::Sunny && EditorGui::TreeNode("霧"))
    {
        DrawFogSettings(p, "");
        EditorGui::TreePop();
    }
}

void EnvironmentManager::DrawFogSettings(const std::string& prefix, const std::string& labelPrefix)
{
    binder_->Draw(prefix + "_V_FogExtinct", labelPrefix + "濃さ");
    binder_->Draw(prefix + "_V_FogHDensity", labelPrefix + "高さによる濃さ");
    binder_->Draw(prefix + "_V_FogHFalloff", labelPrefix + "上へ薄くなる速さ");
    binder_->Draw(prefix + "_V_FogNoiseScale", labelPrefix + "ノイズの大きさ");
    binder_->Draw(prefix + "_V_FogNoiseIntens", labelPrefix + "ノイズの強さ");
    binder_->Draw(prefix + "_V_FogErosion", labelPrefix + "縁の削り");
    binder_->Draw(prefix + "_V_FogAmbient", labelPrefix + "環境光 (霧の明るさ)");
    binder_->Draw(prefix + "_V_FogWindSpeedMultiplier", labelPrefix + "風で流れる速さの倍率");
    binder_->Draw(prefix + "_V_FogSunScattering", labelPrefix + "太陽と月の光が霧を照らす強さ");
}

void EnvironmentManager::Finalize()
{
    // シングルトンはデバイスより後に消えるので、ここで先に手放す
    constantBuffer_.Reset();
}

void EnvironmentManager::RequestWeatherChange(WeatherState nextWeather)
{
    // 向かっている天候と同じなら、切り替えをやり直さない
    if (nextWeather == targetWeather_)
    {
        return;
    }

    // 切り替えの途中なら、今の見た目を元にして、元の天候へ一瞬で戻らないようにする
    if (weatherTransitionT_ < 1.0f)
    {
        transitionFrom_ = currentWeatherProfile_;
        transitionFrom_.visual = currentVisualParams_;
        hasTransitionFrom_ = true;
    }

    targetWeather_ = nextWeather;
    weatherTransitionT_ = 0.0f;
}

void EnvironmentManager::SetWeatherImmediately(WeatherState weather)
{
    currentWeather_ = weather;
    targetWeather_ = weather;
    weatherTransitionT_ = 1.0f;
    hasTransitionFrom_ = false;
    wetness_ = GetWeatherProfile(weather).wetness;
}

const WeatherProfile& EnvironmentManager::GetWeatherProfile(WeatherState state) const
{
    switch (state)
    {
    case WeatherState::Sunny:        return profileSunny_;
    case WeatherState::Rain:         return profileRain_;
    case WeatherState::Thunderstorm: return profileThunder_;
    default:                         return profileSunny_;
    }
}

float EnvironmentManager::GetCurrentTransitionSpeed() const
{
    return GetWeatherProfile(targetWeather_).transitionSpeed;
}

}
