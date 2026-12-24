#pragma once
#include "MathUtils.h"
#include "Structures.h"

namespace FS
{

class LightManager;
class Engine;
class PropertyBinder;

/// 時間帯ごとの空とライトの色
struct TimeOfDayProfile
{
    // 空の色
    Vector3 zenithColor;
    Vector3 horizonColor;
    /// 太陽のまわりの大気の光の強さ
    float sunAtmosphereGlow;
    // ライト
    Vector3 directionalLightColor;
    float directionalLightIntensity;
    // 環境光は、空の見た目の色とは別に決める
    Vector3 ambientSkyColor;
    Vector3 ambientGroundColor;
};

enum class WeatherState
{
    Sunny,
    Rain,
    Thunderstorm
};

/// ボリュームフォグの見た目
struct FogProfile
{
    float noiseScale = 0.03f;
    float noiseIntensity = 0.0f;
    float heightDensity = 0.0f;
    float heightFalloff = 0.0f;
    Vector3 ambientLight = { 10.0f / 255.0f, 10.0f / 255.0f, 10.0f / 255.0f };
    float extinction = 0.005f;
    float erosion = 0.0f;
    float windSpeedMultiplier = 1.0f;
    float sunScattering = 13.0f;
};

/// 天候で変わる地形の質感と霧
struct WeatherVisualParams
{
    // 地形
    float metalness = 0.15f;
    float roughness = 1.00f;
    float environmentMapIntensity = 0.5f;
    float rippleSize = 0.0f;
    float normalIntensity = 1.7f;
    Vector4 color = { 175.0f / 255.0f, 255.0f / 255.0f, 166.0f / 255.0f, 1.0f };
    float emissiveIntensity = 3.5f;

    FogProfile fog;
};

/// 天候ごとの雲と光と風、空の色
struct WeatherProfile
{
    float cloudThreshold;
    float cloudShadowBrightness;
    float lightDimmer;
    float atmosphereGlowDimmer;
    float wetness;
    float rainIntensity;
    Vector2 windDirection;
    float windSpeed;
    float windTurbulence;
    Vector3 skyZenithColor;
    Vector3 skyHorizonColor;
    float skyColorBlendWeight;
    float transitionSpeed;

    WeatherVisualParams visual;
};

/// tが0でa、1でbになる
inline TimeOfDayProfile BlendProfiles(const TimeOfDayProfile& a, const TimeOfDayProfile& b, float t)
{
    TimeOfDayProfile result;
    result.zenithColor = FS::Math::Lerp(a.zenithColor, b.zenithColor, t);
    result.horizonColor = FS::Math::Lerp(a.horizonColor, b.horizonColor, t);
    result.sunAtmosphereGlow = FS::Math::Lerp(a.sunAtmosphereGlow, b.sunAtmosphereGlow, t);
    result.directionalLightColor = FS::Math::Lerp(a.directionalLightColor, b.directionalLightColor, t);
    result.directionalLightIntensity = FS::Math::Lerp(a.directionalLightIntensity, b.directionalLightIntensity, t);
    result.ambientSkyColor = FS::Math::Lerp(a.ambientSkyColor, b.ambientSkyColor, t);
    result.ambientGroundColor = FS::Math::Lerp(a.ambientGroundColor, b.ambientGroundColor, t);
    return result;
}

/// 時刻と天候を進め、空とライトと霧の色を決める
class EnvironmentManager
{
public:
    static EnvironmentManager& GetInstance()
    {
        static EnvironmentManager instance;
        return instance;
    }

    void Initialize(Engine* engine);

    /// 時間と天候と霧などの設定を、groupNameのグループから読み直す
    void LoadSettings(const std::string& groupName);

    void Update(LightManager* lightManager);
    /// インスペクターの「時間と天気」に、時間帯と天気を出す
    void DebugGui();

    void Finalize();

    float GetTimeOfDay() const { return timeOfDay_; }
    void SetTimeOfDay(float time) { timeOfDay_ = time; }
    /// falseの間は時刻を自動で進めない
    void SetTimeFlowEnabled(bool isEnabled) { isTimeFlowEnabled_ = isEnabled; }
    Vector3 GetSunDirection() const { return sunDirection_; }

    const TimeOfDayProfile& GetCurrentProfile() const { return currentProfile_; }

    const WeatherProfile& GetCurrentWeatherProfile() const { return currentWeatherProfile_; }

    /// 天候を切り替え始める
    void RequestWeatherChange(WeatherState nextWeather);
    /// 切り替えの途中を飛ばして、すぐにその天候にする
    void SetWeatherImmediately(WeatherState weather);

    WeatherState GetCurrentWeather() const { return currentWeather_; }
    WeatherState GetTargetWeather() const { return targetWeather_; }
    float GetWeatherTransitionProgress() const { return weatherTransitionT_; }

    /// 向かっている天候の、切り替えの速さを返す
    float GetCurrentTransitionSpeed() const;

    ID3D12Resource* GetGlobalEnvironmentResource() const { return constantBuffer_.Get(); }

    const WeatherVisualParams& GetCurrentVisualParams() const { return currentVisualParams_; }

    Vector2 GetWindDirection() const { return currentWeatherProfile_.windDirection; }
    float GetWindSpeed() const { return currentWeatherProfile_.windSpeed; }

    /// 天候の濡れ率へ時間をかけて近づけた濡れ具合
    float GetWetness() const { return wetness_; }

private:
    EnvironmentManager();
    ~EnvironmentManager();

    EnvironmentManager(const EnvironmentManager&) = delete;
    EnvironmentManager& operator=(const EnvironmentManager&) = delete;

    const WeatherProfile& GetWeatherProfile(WeatherState state) const;
    // インスペクターの「時間帯」と「天気」の中身
    void DrawTimeOfDaySettings();
    void DrawWeatherSettings();
    /// 霧の設定を並べ、labelPrefixは絞り込んでいるときにどの霧かを見分けるため名前の前に付ける
    void DrawFogSettings(const std::string& prefix, const std::string& labelPrefix);

    Engine* engine_ = nullptr;
    std::unique_ptr<PropertyBinder> binder_;
    int32_t startWeather_ = 0;

    float timeOfDay_ = 12.0f;
    float timeSpeedMultiplier_ = 24.0f;
    // 夕方の移り変わりの時刻
    float duskStartHour_ = 17.0f;
    float sunsetHour_ = 18.0f;
    float nightHour_ = 19.0f;
    /// 時刻を、夕方の移り変わりの時刻に合わせて見た目の時刻に変える
    float CalculateVisualTime(float time) const;
    bool isTimeFlowEnabled_ = true;
    /// falseの間は平行光源を手で決め、空の太陽はその向きに合わせる
    bool isSunDrivenByTime_ = true;
    Vector3 sunDirection_ = { 0.0f, -1.0f, 0.0f };

    TimeOfDayProfile profileNight_;
    TimeOfDayProfile profileSunrise_;
    TimeOfDayProfile profileDay_;
    TimeOfDayProfile profileSunset_;

    /// 時刻で混ぜた今の色
    TimeOfDayProfile currentProfile_;

    // 晴れのときの霧
    FogProfile fogDay_;
    FogProfile fogNight_;

    WeatherState currentWeather_ = WeatherState::Sunny;
    WeatherState targetWeather_ = WeatherState::Sunny;
    float weatherTransitionT_ = 1.0f;
    float accumulatedWindTime_ = 0.0f;
    Vector2 windOffset_ = { 0.0f, 0.0f };

    // 濡れ具合
    float wetness_ = 0.0f;
    float wettingTime_ = 20.0f;
    float dryingTime_ = 120.0f;
    /// モデルと木の幹は、この濡れ具合で濡れきる
    float surfaceWetFullLevel_ = 0.5f;
    float wetRoughness_ = 0.2f;
    float wetDarkening_ = 0.55f;

    WeatherProfile profileSunny_, profileRain_, profileThunder_;
    WeatherProfile currentWeatherProfile_;

    /// 切り替えの途中で次の天候を頼まれたときの、その時点の見た目
    WeatherProfile transitionFrom_;
    bool hasTransitionFrom_ = false;

    WeatherState editingWeather_ = WeatherState::Sunny;

    Microsoft::WRL::ComPtr<ID3D12Resource> constantBuffer_;
    GlobalEnvironmentData* cbData_ = nullptr;

    /// 天候で混ぜた今の地形の質感と霧
    WeatherVisualParams currentVisualParams_;
};

}
