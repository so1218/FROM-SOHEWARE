#include "pch.h"
#include "WeatherEffectManager.h"
#include "GameRandom.h"
#include "EnvironmentManager.h"
#include "TimeManager.h"
#include "AudioPlayer.h"
#include "RendererManager.h"
#include "EnvironmentWindow.h"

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
    thunderRainParticleEmitter_ = engine_->GetParticleSystem()->SpawnEmitter("thunderRain");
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
        thunderStrikeEmitters_.push_back(particleSystem->SpawnEmitter("thunderStrike"));
    }
}

void WeatherEffectManager::Update()
{
    auto env = &EnvironmentManager::GetInstance();
    float deltaTime = TimeManager::GetInstance().GetDeltaTime();

    WeatherState current = env->GetCurrentWeather();
    WeatherState target = env->GetTargetWeather();
    float transitionProgress = env->GetWeatherTransitionProgress();

    // EnvironmentManagerから、今フレームの補間済みビジュアルパラメータを取得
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

    // Volumetric Fogの設定適用
    auto fog = engine_->GetPostEffectManager()->GetVolumetricFogSettings();
    fog->noiseScale = visual.fog.noiseScale;
    fog->noiseIntensity = visual.fog.noiseIntensity;
    fog->heightDensity = visual.fog.heightDensity;
    fog->heightFalloff = visual.fog.heightFalloff;
    fog->extinction = visual.fog.extinction;
    fog->erosion = visual.fog.erosion;
    fog->ambientLight = visual.fog.ambientLight;
    fog->windSpeedMultiplier = visual.fog.windSpeedMultiplier;

    // 各天候のパーティクル強さを計算&制御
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

    // 雨パーティクルの制御
    if (rainIntensity > 0.0f)
    {
        rainParticleEmitter_->Play();
        rainParticleEmitter_->SetEmissionRateMultiplier(rainIntensity);
    }
    else
    {
        rainParticleEmitter_->Stop();
    }

    // 雷雨パーティクルの制御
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
        nextBgm = "sunnyBGM";
        nextBgmVolume = sunnyBgmVolume_;
    }
    if (current == WeatherState::Rain || current == WeatherState::Thunderstorm)
    {
        nextBgm = "rainBGM";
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

    // 落雷の制御
    if (lightningSystem_)
    {
        lightningSystem_->Update();
    }

    // 雷は現在が雷雨または雷雨へ遷移中で発生
    if (current == WeatherState::Thunderstorm || (target == WeatherState::Thunderstorm && transitionProgress > 0.5f))
    {
        thunderIntervalTimer_ -= deltaTime;

        // タイマーが0以下になったら雷を落とす
        if (thunderIntervalTimer_ <= 0.0f)
        {
            Vector3 playerPosition = player_->GetTransform().translation_;

            std::uniform_real_distribution<float> angleDistribution(0.0f, Math::PI * 2.0f);
            const auto [radiusMin, radiusMax] = std::minmax(strikeRadiusMin_, strikeRadiusMax_);
            const auto [countMin, countMax] = std::minmax(minStrikeCount_, maxStrikeCount_);
            std::uniform_real_distribution<float> radiusDistribution(radiusMin, radiusMax);
            std::uniform_int_distribution<int> countDistribution(countMin, countMax);

            // 今回落とす雷の本数を決定
            int strikeCount = countDistribution(GameRandom::GetEngine());
            PrepareThunderStrikeEmitters(strikeCount);

            // カメラシェイク用に最もプレイヤーに近い雷の距離を記録
            float closestRadius = 999999.0f;

            // 決定した本数分ループして雷を落とす
            for (int i = 0; i < strikeCount; ++i)
            {
                float angle = angleDistribution(GameRandom::GetEngine());
                float radius = radiusDistribution(GameRandom::GetEngine());

                if (radius < closestRadius) {
                    closestRadius = radius;
                }

                float targetX = playerPosition.x + std::cos(angle) * radius;
                float targetZ = playerPosition.z + std::sin(angle) * radius;
                float groundY = terrain_->GetHeight(targetX, targetZ);

                Vector3 startPosition(targetX, playerPosition.y + strikeHeight_, targetZ);
                Vector3 endPosition(targetX, groundY, targetZ);

                // 雷のメッシュとライトの生成
                lightningSystem_->SpawnStrike(startPosition, endPosition);

                // 3Dサウンドの再生
                AudioPlayer::GetInstance().Play3D("lightningStrike", endPosition, { .volume = 0.2f, .maxDistance = 500.0f });

                // 落雷パーティクルの再生
                thunderStrikeEmitters_[i]->SetPosition(endPosition);
                thunderStrikeEmitters_[i]->Play();

                // 落ちた所の草に火がつく
                std::uniform_real_distribution<float> igniteDistribution(0.0f, 1.0f);
                if (thunderIgniteRadius_ > 0.0f && igniteDistribution(GameRandom::GetEngine()) < thunderIgniteChance_)
                {
                    engine_->GetRendererManager()->SubmitGrassIgnition(endPosition, thunderIgniteRadius_);
                }
            }

            // カメラシェイク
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

            // 次の雷までのインターバルを設定
            const auto [intervalMin, intervalMax] = std::minmax(thunderMinInterval_, thunderMaxInterval_);
            std::uniform_real_distribution<float> intervalDistribution(intervalMin, intervalMax);
            thunderIntervalTimer_ = intervalDistribution(GameRandom::GetEngine());
        }
    }
}

void WeatherEffectManager::DebugGui()
{
    if (!FS::BeginEnvironmentTab("雷"))
    {
        return;
    }

    if (ImGui::CollapsingHeader("天気の音"))
    {
        binder_->Draw("SunnyBgmVolume", "晴れの音の大きさ");
        binder_->Draw("RainBgmVolume", "雨と雷雨の音の大きさ");
    }

    if (ImGui::CollapsingHeader("落雷の発生", ImGuiTreeNodeFlags_DefaultOpen))
    {
        binder_->Draw("ThunderMinInterval", "最小インターバル (秒)");
        binder_->Draw("ThunderMaxInterval", "最大インターバル (秒)");

        ImGui::Separator();
        ImGui::Text("同時発生数");
        binder_->Draw("MinStrikeCount", "最小本数");
        binder_->Draw("MaxStrikeCount", "最大本数");
        if (minStrikeCount_ > maxStrikeCount_) 
        {
            maxStrikeCount_ = minStrikeCount_;
        }

        if (thunderMinInterval_ > thunderMaxInterval_)
        {
            thunderMaxInterval_ = thunderMinInterval_;
        }

        ImGui::Separator();
        ImGui::Text("落雷の発生範囲");
        binder_->Draw("StrikeRadiusMin", "最小発生距離");
        binder_->Draw("StrikeRadiusMax", "最大発生距離");
        binder_->Draw("StrikeHeight", "雷雲の高さ(Y)");
        binder_->Draw("ThunderIgniteRadius", "落ちた所の草に火がつく半径 (0 でつかない)");
        binder_->Draw("ThunderIgniteChance", "1 本の雷が火をつける割合 (0 ~ 1)");

        if (strikeRadiusMin_ > strikeRadiusMax_)
        {
            strikeRadiusMax_ = strikeRadiusMin_;
        }

        ImGui::Separator();
        ImGui::Text("落雷時のカメラシェイク");
        binder_->Draw("ThunderShakeDuration", "シェイク時間 ");
        binder_->Draw("ThunderShakeIntensity", "シェイク強度");
        binder_->Draw("ThunderShakeMaxDist", "揺れが届く最大距離");
    }

    if (lightningSystem_)
    {
        lightningSystem_->DebugGui();
    }

    FS::EndEnvironmentTab();
}
