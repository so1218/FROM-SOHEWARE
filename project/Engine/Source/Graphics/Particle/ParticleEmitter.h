#pragma once
#include "Vector3.h"
#include "WorldTransform.h"
#include "ParticleSystem.h"
#include "Model.h"
#include "AnimationModel.h"

namespace FS
{

/// 決まった間隔で粒を出し、ついていく相手がいれば位置を合わせる
class ParticleEmitter
{
public:
    void Initialize(const EmitterConfig& config);

    void Update(ParticleSystem& particleSystem);

    /// targetの位置と向きについていき、targetを消す前にnullptrを渡す
    void SetTargetToFollow(WorldTransform* target);

    void SetFollowOffset(const Vector3& offset) { followOffset_ = offset; }
    void SetOffsetScale(const Vector3& scale) { offsetScale_ = scale; }
    void SetAttractionTarget(const WorldTransform* target) { attractionTarget_ = target; }
    void SetPosition(const Vector3& position) { position_ = position; }
    void SetRotation(const Quaternion& rotation) { rotation_ = rotation; }
    /// プリセットの寿命のかわりに使う、出す粒の寿命(秒)
    void SetLifetime(float lifetime) { lifetime_ = lifetime; }

    void Play(); // 最初から出し直す
    void Stop();

    void Destroy();
    /// 今の再生が終わったら消し、再生していないときや終わりがないときはすぐ消す
    /// 出た粒は寿命まで残り、呼んだあとはポインターを使わない
    void DestroyWhenFinished();

    void SetFollowAxes(bool isFollowingX, bool isFollowingY, bool isFollowingZ);
    /// JSONの間隔を倍率で割り、ほぼ0以下なら出さない
    void SetEmissionRateMultiplier(float multiplier);

    /// モデルの位置と向きについていく
    void SetTargetModel(const Model* model)
    {
        if (model)
        {
            SetTargetToFollow(const_cast<WorldTransform*>(&model->GetTransform()));
        }
    }

    void SetTargetAnimationModel(const AnimationModel* animModel)
    {
        if (animModel)
        {
            SetTargetToFollow(const_cast<WorldTransform*>(&animModel->GetTransform()));
        }
    }

private:
    // ParticleSystemが作って消し、エディターが設定を入れ直す
    friend class ParticleSystem;
    friend class ParticleEditor;

    Vector3 position_ = { 0.0f, 0.0f, 0.0f };
    Quaternion rotation_ = { 0.0f, 0.0f, 0.0f, 1.0f };
    float spawnInterval_ = 0.0f;
    float lifetime_ = 0.0f;
    float timeSinceLastSpawn_ = 0.0f;
    int amount_ = 0;
    float duration_ = 0.0f;
    bool isLooping_ = false;
    bool isPlaying_ = false;
    float elapsedTime_ = 0.0f;
    WorldTransform* targetToFollow_ = {};
    Vector3 followOffset_ = { 0.0f, 0.0f, 0.0f };
    Vector3 offsetScale_ = { 1.0f, 1.0f, 1.0f };
    const WorldTransform* attractionTarget_ = nullptr;

    std::string presetName_;

    EmitterConfig emitterConfig_;
    ParticleConfig particleConfig_;

    bool isDead_ = false;
    bool isDestroyedWhenFinished_ = false;

    bool isFollowingX_ = true;
    bool isFollowingY_ = true;
    bool isFollowingZ_ = true;
};

}
