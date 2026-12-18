#pragma once
#include "Engine.h"
#include "GameObject.h"
#include "ParticleEmitter.h"
#include "Player.h"
#include "Terrain.h"
#include "PropertyBinder.h"
#include "LightningSystem.h"
#include "EnvironmentManager.h"
#include "CameraManager.h"

/// 天候に合わせて、雨と雷と地形の質感と霧とBGMを変える
class WeatherEffectManager : public FS::GameObject
{
public:
    WeatherEffectManager(FS::Engine* engine, FS::Camera* camera, FS::CameraManager* cameraManager, Player* player, FS::Terrain* terrain);

    void Initialize() override;
    void Update() override;
    void DebugGui() override;

    /// 落ちた雷の数で、増えたことで雷の瞬間を知るために使う
    int GetThunderStrikeCount() const { return thunderStrikeCount_; }

private:
    /// 同時に落ちる雷の数だけ、落雷のパーティクルのエミッターを用意
    void PrepareThunderStrikeEmitters(int count);

    FS::Engine* engine_;
    FS::Camera* camera_;
    Player* player_;
    FS::Terrain* terrain_;

    std::unique_ptr<FS::PropertyBinder> binder_ = nullptr;

    FS::ParticleEmitter* rainParticleEmitter_ = nullptr;
    FS::ParticleEmitter* thunderRainParticleEmitter_ = nullptr;
    /// 落雷1本につき1つ
    std::vector<FS::ParticleEmitter*> thunderStrikeEmitters_;

    /// 次の雷までの残り時間
    float thunderIntervalTimer_ = 0.0f; 

    float thunderMinInterval_ = 3.0f;    
    float thunderMaxInterval_ = 8.0f;  

    std::unique_ptr<FS::LightningSystem> lightningSystem_;
    int thunderStrikeCount_ = 0;

    // 落雷の発生範囲
    float strikeRadiusMin_ = 30.0f;
    float strikeRadiusMax_ = 100.0f;
    float strikeHeight_ = 250.0f; // 空の高さ

    int minStrikeCount_ = 1;
    int maxStrikeCount_ = 3;

    // カメラの揺れ
    float thunderShakeDuration_ = 0.5f;
    float thunderShakeIntensity_ = 2.0f;
    float thunderShakeMaxDistance_ = 300.0f;
    /// 落ちた所の草に火がつく半径
    float thunderIgniteRadius_ = 4.0f;
    /// 1本の雷が火をつける割合で、0~1
    float thunderIgniteChance_ = 0.3f;

    FS::CameraManager* cameraManager_ = nullptr;

    /// 現在再生中のBGMの名前と、鳴らし始めたときの音量
    std::string currentBgmName_ = "";
    float currentBgmVolume_ = 0.0f;

    /// 天気ごとのBGMの音量
    float sunnyBgmVolume_ = 0.5f;
    float rainBgmVolume_ = 0.8f;
};
