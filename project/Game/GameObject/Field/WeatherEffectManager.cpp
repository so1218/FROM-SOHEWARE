#include "pch.h"
#include "WeatherEffectManager.h"
#include "EditorGui.h"
#include "Inspector.h"
#include "GameRandom.h"
#include "EnvironmentManager.h"
#include "TimeManager.h"
#include "AudioPlayer.h"
#include "RendererManager.h"

using namespace FS;

WeatherEffectManager::WeatherEffectManager(FS::Engine* engine, FS::Camera* camera, FS::CameraManager* cameraManager, Player* player, Terrain* terrain)
{
    engine_ = engine;
    camera_ = camera;
    cameraManager_ = cameraManager;
    player_ = player;
    terrain_ = terrain;

    lightningSystem_ = std::make_unique<LightningSystem>(engine_);
    binder_ = std::make_unique<FS::PropertyBinder>(engine_, "WeatherEffect");
}

void WeatherEffectManager::Initialize()
{
    rainParticleEmitter_ = engine_->GetParticleSystem()->SpawnEmitter("rain");
    rainParticleEmitter_->SetTargetToFollow(&player_->GetTransform());
    thunderRainParticleEmitter_ = engine_->GetParticleSystem()->SpawnEmitter("thunder_rain");
    thunderRainParticleEmitter_->SetTargetToFollow(&player_->GetTransform());

    lightningSystem_->Initialize();

    binder_->Bind("SunnyBgmVolume", &sunnyBgmVolume_, 0.5f, 0.01f, 0.0f, 2.0f);
    binder_->Bind("RainBgmVolume", &rainBgmVolume_, 0.8f, 0.01f, 0.0f, 2.0f);
    binder_->Bind("ThunderMinInterval", &thunderMinInterval_, 3.0f, 0.1f, 0.5f, 30.0f);
    binder_->Bind("ThunderMaxInterval", &thunderMaxInterval_, 8.0f, 0.1f, 1.0f, 60.0f);
    binder_->Bind("MinStrikeCount", &minStrikeCount_, 1, 1, 1, 10);
    binder_->Bind("MaxStrikeCount", &maxStrikeCount_, 3, 1, 1, 10);
    binder_->Bind("StrikeRadiusMin", &strikeRadiusMin_, 30.0f, 1.0f, 5.0f, 100.0f);
    binder_->Bind("StrikeRadiusMax", &strikeRadiusMax_, 100.0f, 1.0f, 30.0f, 500.0f);
    binder_->Bind("StrikeHeight", &strikeHeight_, 250.0f, 5.0f, 50.0f, 1000.0f);

    binder_->Bind("ThunderShakeDuration", &thunderShakeDuration_, 0.5f, 0.0f, 0.1f, 5.0f);
    binder_->Bind("ThunderShakeIntensity", &thunderShakeIntensity_, 2.0f, 0.0f, 0.1f, 20.0f);
    binder_->Bind("ThunderShakeMaxDist", &thunderShakeMaxDistance_, 300.0f, 1.0f, 10.0f, 1000.0f);
    binder_->Bind("ThunderIgniteRadius", &thunderIgniteRadius_, 4.0f, 0.1f, 0.0f, 50.0f);
    binder_->Bind("ThunderIgniteChance", &thunderIgniteChance_, 0.3f, 0.01f, 0.0f, 1.0f);

    PrepareThunderStrikeEmitters(maxStrikeCount_);
}

void WeatherEffectManager::PrepareThunderStrikeEmitters(int count)
{
    auto* particleSystem = engine_->GetParticleSystem();
    while (static_cast<int>(thunderStrikeEmitters_.size()) < count)
    {
        thunderStrikeEmitters_.push_back(particleSystem->SpawnEmitter("thunder_strike"));
    }
}

void WeatherEffectManager::Update()
{
    auto env = &EnvironmentManager::GetInstance();
    float deltaTime = TimeManager::GetInstance().GetDeltaTime();

    WeatherState current = env->GetCurrentWeather();
    WeatherState target = env->GetTargetWeather();
    float transitionProgress = env->GetWeatherTransitionProgress();

    const FS::WeatherVisualParams& visual = env->GetCurrentVisualParams();

    // 地形の質感は天候ごとの設定で決める
    TerrainMaterialData* terrainMaterial = terrain_->GetMaterial().data;
    terrainMaterial->color = visual.color;
    terrainMaterial->metalness = visual.metalness;
    terrainMaterial->roughness = visual.roughness;
    terrainMaterial->environmentMapIntensity = visual.environmentMapIntensity;
    terrainMaterial->emissiveIntensity = visual.emissiveIntensity;
    terrainMaterial->normalIntensity = visual.normalIntensity;
    terrainMaterial->rippleSize = visual.rippleSize;
    terrainMaterial->wetness = env->GetWetness();

    auto fog = engine_->GetPostEffectManager()->GetVolumetricFogSettings();
    fog->noiseScale = visual.fog.noiseScale;
    fog->noiseIntensity = visual.fog.noiseIntensity;
    fog->heightDensity = visual.fog.heightDensity;
    fog->heightFalloff = visual.fog.heightFalloff;
    fog->extinction = visual.fog.extinction;
    fog->erosion = visual.fog.erosion;
    fog->ambientLight = visual.fog.ambientLight;
    fog->windSpeedMultiplier = visual.fog.windSpeedMultiplier;

    // 降り始めと止み始めは、遷移の進み具合で強さを変える
    auto CalculateIntensity = [&](WeatherState checkState) -> float
        {
            bool isTarget = (target == checkState);
            bool isCurrent = (current == checkState);

            if (isTarget && !isCurrent) return transitionProgress; // 降り始め
            if (!isTarget && isCurrent) return 1.0f - transitionProgress; // 止み始め
            if (isTarget && isCurrent)  return 1.0f; // 完全に降っている
            return 0.0f; // 降っていない
        };

    float rainIntensity = CalculateIntensity(WeatherState::Rain);
    float thunderRainIntensity = CalculateIntensity(WeatherState::Thunderstorm);

    if (rainIntensity > 0.0f)
    {
        rainParticleEmitter_->Play();
        rainParticleEmitter_->SetEmissionRateMultiplier(rainIntensity);
    }
    else
    {
        rainParticleEmitter_->Stop();
    }

    if (thunderRainIntensity > 0.0f)
    {
        thunderRainParticleEmitter_->Play();
        thunderRainParticleEmitter_->SetEmissionRateMultiplier(thunderRainIntensity);
    }
    else
    {
        thunderRainParticleEmitter_->Stop();
    }

    std::string nextBgm = "";
    float nextBgmVolume = 0.0f;
    if (current == WeatherState::Sunny)
    {
        nextBgm = "sunny_bgm";
        nextBgmVolume = sunnyBgmVolume_;
    }
    if (current == WeatherState::Rain || current == WeatherState::Thunderstorm)
    {
        nextBgm = "rain_bgm";
        nextBgmVolume = rainBgmVolume_;
    }

    if (currentBgmName_ != nextBgm || currentBgmVolume_ != nextBgmVolume)
    {
        if (!currentBgmName_.empty())
        {
            AudioPlayer::GetInstance().StopBgm(currentBgmName_);
        }

        if (!nextBgm.empty())
        {
            AudioPlayer::GetInstance().PlayBgm(nextBgm, nextBgmVolume);
        }

        currentBgmName_ = nextBgm;
        currentBgmVolume_ = nextBgmVolume;
    }

    if (lightningSystem_)
    {
        lightningSystem_->Update();
    }

    // 雷雨のときと、雷雨へ半分以上移ったときだけ雷を落とす
    if (current == WeatherState::Thunderstorm || (target == WeatherState::Thunderstorm && transitionProgress > 0.5f))
    {
        thunderIntervalTimer_ -= deltaTime;

        if (thunderIntervalTimer_ <= 0.0f)
        {
            Vector3 playerPosition = player_->GetTransform().translation_;

            std::uniform_real_distribution<float> angleDistribution(0.0f, Math::PI * 2.0f);
            const auto [radiusMin, radiusMax] = std::minmax(strikeRadiusMin_, strikeRadiusMax_);
            const auto [countMin, countMax] = std::minmax(minStrikeCount_, maxStrikeCount_);
            std::uniform_real_distribution<float> radiusDistribution(radiusMin, radiusMax);
            std::uniform_int_distribution<int> countDistribution(countMin, countMax);

            int strikeCount = countDistribution(GameRandom::GetEngine());
            PrepareThunderStrikeEmitters(strikeCount);

            // 一番近い雷の距離で、カメラの揺れの強さを決める
            float closestRadius = 999999.0f;

            for (int i = 0; i < strikeCount; ++i)
            {
                float angle = angleDistribution(GameRandom::GetEngine());
                float radius = radiusDistribution(GameRandom::GetEngine());

                if (radius < closestRadius)
                {
                    closestRadius = radius;
                }

                float targetX = playerPosition.x + std::cos(angle) * radius;
                float targetZ = playerPosition.z + std::sin(angle) * radius;
                float groundY = terrain_->GetHeight(targetX, targetZ);

                Vector3 startPosition(targetX, playerPosition.y + strikeHeight_, targetZ);
                Vector3 endPosition(targetX, groundY, targetZ);

                lightningSystem_->SpawnStrike(startPosition, endPosition);
                ++thunderStrikeCount_;

                AudioPlayer::GetInstance().Play3D("lightning_strike", endPosition, { .volume = 0.2f, .maxDistance = 500.0f });

                thunderStrikeEmitters_[i]->SetPosition(endPosition);
                thunderStrikeEmitters_[i]->Play();

                // 落ちた所の草に火がつく
                std::uniform_real_distribution<float> igniteDistribution(0.0f, 1.0f);
                if (thunderIgniteRadius_ > 0.0f && igniteDistribution(GameRandom::GetEngine()) < thunderIgniteChance_)
                {
                    engine_->GetRendererManager()->SubmitGrassIgnition(endPosition, thunderIgniteRadius_);
                }
            }

            if (cameraManager_ && closestRadius < thunderShakeMaxDistance_)
            {
                float distanceAttenuation = 1.0f - (closestRadius / thunderShakeMaxDistance_);
                distanceAttenuation = std::clamp(distanceAttenuation, 0.0f, 1.0f);

                float finalIntensity = thunderShakeIntensity_ * distanceAttenuation;
                if (finalIntensity > 0.01f)
                {
                    cameraManager_->RequestShake(thunderShakeDuration_, finalIntensity);
                }
            }

            const auto [intervalMin, intervalMax] = std::minmax(thunderMinInterval_, thunderMaxInterval_);
            std::uniform_real_distribution<float> intervalDistribution(intervalMin, intervalMax);
            thunderIntervalTimer_ = intervalDistribution(GameRandom::GetEngine());
        }
    }
}

void WeatherEffectManager::DebugGui()
{
    if (!FS::Inspector::Begin(FS::InspectorCategory::kTimeAndWeather, "雷", binder_.get()))
    {
        return;
    }

    if (FS::EditorGui::Section("落ちる間隔と本数", ImGuiTreeNodeFlags_DefaultOpen))
    {
        binder_->Draw("ThunderMinInterval", "次が落ちるまで (最短、秒)");
        binder_->Draw("ThunderMaxInterval", "次が落ちるまで (最長、秒)");
        binder_->Draw("MinStrikeCount", "一度に落ちる本数 (最小)");
        binder_->Draw("MaxStrikeCount", "一度に落ちる本数 (最大)");
        if (thunderMinInterval_ > thunderMaxInterval_)
        {
            thunderMaxInterval_ = thunderMinInterval_;
        }
        if (minStrikeCount_ > maxStrikeCount_)
        {
            maxStrikeCount_ = minStrikeCount_;
        }
    }

    if (FS::EditorGui::Section("落ちる場所", ImGuiTreeNodeFlags_DefaultOpen))
    {
        binder_->Draw("StrikeRadiusMin", "プレイヤーからの距離 (最小)");
        binder_->Draw("StrikeRadiusMax", "プレイヤーからの距離 (最大)");
        binder_->Draw("StrikeHeight", "雷雲の高さ");
        binder_->Draw("ThunderIgniteRadius", "落ちた所の草に火がつく半径 (0 でつかない)");
        binder_->Draw("ThunderIgniteChance", "1 本の雷が火をつける割合 (0 ~ 1)");
        if (strikeRadiusMin_ > strikeRadiusMax_)
        {
            strikeRadiusMax_ = strikeRadiusMin_;
        }
    }

    if (FS::EditorGui::Section("カメラの揺れ"))
    {
        binder_->Draw("ThunderShakeDuration", "揺れる長さ (秒)");
        binder_->Draw("ThunderShakeIntensity", "揺れの強さ");
        binder_->Draw("ThunderShakeMaxDist", "揺れが届く距離");
    }

    if (FS::EditorGui::Section("天気の音"))
    {
        binder_->Draw("SunnyBgmVolume", "晴れの音の大きさ");
        binder_->Draw("RainBgmVolume", "雨と雷雨の音の大きさ");
    }

    if (lightningSystem_)
    {
        lightningSystem_->DebugGui();
    }

    FS::Inspector::End();
}
