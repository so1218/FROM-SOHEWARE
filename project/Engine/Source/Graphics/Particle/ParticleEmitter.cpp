#include "pch.h"
#include "ParticleEmitter.h"
#include "TimeManager.h"

namespace FS
{

namespace
{
// 間隔が0だと1フレームで出し続けて止まらないので、下限を決める
constexpr float kMinSpawnInterval = 0.001f;
}

void ParticleEmitter::Initialize(const EmitterConfig& config)
{
    emitterConfig_ = config;

    position_ = config.position;
    spawnInterval_ = config.spawnInterval;
    lifetime_ = config.lifetime;
    amount_ = config.amount;
    duration_ = config.duration;
    isLooping_ = config.looping;
    followOffset_ = config.followOffset;

    timeSinceLastSpawn_ = 0.0f;
    isPlaying_ = false;

    if (config.playOnAwake)
    {
        Play();
    }
}

void ParticleEmitter::SetTargetToFollow(WorldTransform* target)
{
    targetToFollow_ = target;
}

void ParticleEmitter::Update(ParticleSystem& particleSystem)
{
    // 止まっていれば、終わったら消す約束のものをここで消す
    if (!isPlaying_)
    {
        if (isDestroyedWhenFinished_)
        {
            isDead_ = true;
        }
        return;
    }

    if (targetToFollow_)
    {
        Vector3 finalOffset = followOffset_;
        finalOffset.x *= offsetScale_.x;
        finalOffset.y *= offsetScale_.y;
        finalOffset.z *= offsetScale_.z;

        Matrix4x4 targetMatrix = Matrix4x4::MakeAffine(
            targetToFollow_->scale_,
            targetToFollow_->rotation_,
            { 0.0f, 0.0f, 0.0f } // 回転とスケールだけ使う
        );

        Vector3 rotatedOffset = targetMatrix.TransformVector(finalOffset);

        Vector3 targetPosition = targetToFollow_->translation_ + rotatedOffset;

        if (isFollowingX_)
        {
            position_.x = targetPosition.x;
        }
        if (isFollowingY_)
        {
            position_.y = targetPosition.y;
        }
        if (isFollowingZ_)
        {
            position_.z = targetPosition.z;
        }

    }

    float deltaTime = TimeManager::GetInstance().GetDeltaTime();
    elapsedTime_ += deltaTime;

    if (duration_ >= 0.0f && elapsedTime_ >= duration_)
    {
        if (isLooping_)
        {
            elapsedTime_ -= duration_;
        }
        else
        {
            Stop();
            return;
        }
    }

    timeSinceLastSpawn_ += deltaTime;

    const float spawnInterval = (std::max)(spawnInterval_, kMinSpawnInterval);
    while (timeSinceLastSpawn_ >= spawnInterval)
    {
        for (int i = 0; i < amount_; ++i)
        {
            WorldTransform spawnTransform;
            spawnTransform.translation_ = position_;

            if (targetToFollow_)
            {
                spawnTransform.scale_ = targetToFollow_->scale_;
                spawnTransform.rotation_ = targetToFollow_->rotation_;
            }
            else
            {
                spawnTransform.scale_ = { 1.0f, 1.0f, 1.0f };
                spawnTransform.rotation_ = rotation_;
            }

            particleSystem.SpawnParticle(spawnTransform, presetName_, lifetime_, attractionTarget_);
        }

        timeSinceLastSpawn_ -= spawnInterval;
    }
}

void ParticleEmitter::Play()
{
    elapsedTime_ = 0.0f;
    timeSinceLastSpawn_ = spawnInterval_; // 再生した最初のフレームで出す
    isPlaying_ = true;
}

void ParticleEmitter::Stop()
{
    isPlaying_ = false;
}

void ParticleEmitter::Destroy()
{
    isDead_ = true;
    Stop();
}

void ParticleEmitter::DestroyWhenFinished()
{
    // 終わりが来ないものは待たずに消す
    if (!isPlaying_ || isLooping_ || duration_ < 0.0f)
    {
        Destroy();
        return;
    }
    isDestroyedWhenFinished_ = true;
}

void ParticleEmitter::SetFollowAxes(bool isFollowingX, bool isFollowingY, bool isFollowingZ)
{
    isFollowingX_ = isFollowingX;
    isFollowingY_ = isFollowingY;
    isFollowingZ_ = isFollowingZ;
}

void ParticleEmitter::SetEmissionRateMultiplier(float multiplier)
{
    // ほぼ0以下なら、間隔をとても長くして出さない
    if (multiplier <= 0.001f)
    {
        spawnInterval_ = 999999.0f;
    }
    else
    {
        spawnInterval_ = emitterConfig_.spawnInterval / multiplier;
    }
}

}
