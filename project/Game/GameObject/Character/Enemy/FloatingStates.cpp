#include "pch.h"
#include "FloatingStates.h"
#include "FloatingBehavior.h"
#include "Enemy.h"
#include "Player.h"
#include "GameRandom.h"
#include "Terrain.h"

using namespace FS;

void FloatingStatePatrol::Enter(FloatingBehavior* floating)
{
    // 見失ったら、その場所から徘徊し直す
    if (!shouldRestartWander_)
    {
        return;
    }
    floating->hasWanderTarget_ = false;
    floating->wanderPauseTimer_ = 0.0f;
    if (floating->player_)
    {
        floating->lastPlayerShotCount_ = floating->player_->GetShotCount();
    }
}

void FloatingStatePatrol::Update(FloatingBehavior* floating)
{
    Enemy* owner = floating->owner_;
    const float deltaTime = floating->deltaTime_;

    // 目的地に着いたとみなす水平距離
    constexpr float kArriveDistance = 4.0f;

    const Vector3& position = owner->GetModelTransform().translation_;
    if (!floating->hasWanderTarget_)
    {
        floating->ChooseWanderTarget(position);
    }

    // 地形の起伏に沿って地面から一定の高さを飛び、上空から入ってきたときはここへ降りてくる
    const float cruiseHeight = floating->GetGroundHeight(position.x, position.z) + floating->config_.wanderHeight;

    if (floating->wanderPauseTimer_ > 0.0f)
    {
        // 止まって、ライトで周りを照らしながらゆっくり見回す
        floating->MoveToward(owner, { position.x, cruiseHeight, position.z }, floating->config_.wanderSpeed, deltaTime);
        floating->scanAngle_ += floating->scanDirection_ * floating->config_.scanTurnSpeed * deltaTime;
        floating->FaceDirection(owner, { std::sin(floating->scanAngle_), 0.0f, std::cos(floating->scanAngle_) }, deltaTime);

        floating->wanderPauseTimer_ -= deltaTime;
        if (floating->wanderPauseTimer_ <= 0.0f)
        {
            floating->ChooseWanderTarget(position);
        }
    }
    else
    {
        floating->MoveToward(owner, { floating->wanderTarget_.x, cruiseHeight, floating->wanderTarget_.z }, floating->config_.wanderSpeed, deltaTime);
        floating->FaceDirection(owner, { floating->velocity_.x, 0.0f, floating->velocity_.z }, deltaTime);

        const float offsetX = floating->wanderTarget_.x - position.x;
        const float offsetZ = floating->wanderTarget_.z - position.z;
        if (offsetX * offsetX + offsetZ * offsetZ < kArriveDistance * kArriveDistance)
        {
            floating->wanderPauseTimer_ = GameRandom::Range(floating->config_.wanderPauseMinTime, std::max(floating->config_.wanderPauseMinTime, floating->config_.wanderPauseMaxTime));
            const Vector3 forward = owner->GetModelTransform().rotation_.RotateVector({ 0.0f, 0.0f, -1.0f });
            floating->scanAngle_ = std::atan2(forward.x, forward.z);
            floating->scanDirection_ = GameRandom::Range(0.0f, 1.0f) < 0.5f ? -1.0f : 1.0f;
        }
    }

    if (floating->CanDetectPlayer(position))
    {
        floating->StartChase(owner);
    }
}

void FloatingStateChase::Update(FloatingBehavior* floating)
{
    Enemy* owner = floating->owner_;
    const float deltaTime = floating->deltaTime_;

    const Vector3& position = owner->GetModelTransform().translation_;
    const Vector3 playerCenter = floating->player_->GetColliderCenter();
    const float distance = (playerCenter - position).Length();

    if (distance > floating->config_.loseRange || floating->hiddenTimer_ >= floating->config_.hiddenLoseTime)
    {
        floating->ChangeState<FloatingStatePatrol>();
        return;
    }

    // ときどき周回の向きを変えて読まれにくくする
    floating->orbitChangeTimer_ -= deltaTime;
    if (floating->orbitChangeTimer_ <= 0.0f)
    {
        if (GameRandom::Range(0.0f, 1.0f) < 0.5f)
        {
            floating->orbitDirection_ = -floating->orbitDirection_;
        }
        floating->orbitChangeTimer_ = GameRandom::Range(1.5f, 4.0f);
    }
    floating->orbitAngle_ += floating->config_.orbitSpeed * floating->orbitDirection_ * deltaTime;

    const Vector3 wobble = {
        std::sin(floating->elapsedTime_ * 1.3f) * floating->config_.wobbleAmount,
        std::sin(floating->elapsedTime_ * 2.1f) * floating->config_.wobbleAmount * 0.5f,
        std::cos(floating->elapsedTime_ * 1.7f) * floating->config_.wobbleAmount
    };
    const Vector3 target = floating->player_->GetTransform().translation_
        + Vector3(std::cos(floating->orbitAngle_) * floating->config_.keepDistance, floating->config_.keepHeight, std::sin(floating->orbitAngle_) * floating->config_.keepDistance)
        + wobble;

    floating->MoveToward(owner, target, floating->config_.moveSpeed, deltaTime);
    floating->FaceDirection(owner, playerCenter - position, deltaTime);

    // 見えていない相手と、ダメージを受けない間の相手は狙わない
    if (floating->stateTimer_ >= floating->config_.attackInterval && distance <= floating->config_.maxFireDistance
        && !floating->IsPlayerHiddenFrom(distance) && floating->player_->IsDamageEnabled())
    {
        floating->ChangeState<FloatingStateLockOn>();
    }
}

void FloatingStateLockOn::Enter(FloatingBehavior* floating)
{
    Enemy* owner = floating->owner_;

    // 今向いている先から追いかけ始める
    const Vector3 muzzle = floating->GetMuzzlePosition(owner);
    const Vector3 toPlayer = floating->player_->GetColliderCenter() - muzzle;
    const Vector3 forward = owner->GetModelTransform().rotation_.RotateVector({ 0.0f, 0.0f, -1.0f });
    floating->aimDirection_ = (forward.LengthSq() > 0.0001f) ? forward.Normalize() : toPlayer.Normalize();

    floating->PlayIfLoaded3D("floating_lock_on", muzzle, floating->config_.lockOnSoundVolume);

    floating->chargeTarget_.translation_ = muzzle;
    if (floating->chargeEmitter_)
    {
        floating->chargeEmitter_->SetPosition(muzzle);
        floating->chargeEmitter_->SetEmissionRateMultiplier(floating->config_.chargeRateStart);
        floating->chargeEmitter_->Play();
    }
}

void FloatingStateLockOn::Exit(FloatingBehavior* floating)
{
    // ためるのは狙っている間だけ
    if (floating->chargeEmitter_)
    {
        floating->chargeEmitter_->Stop();
    }
}

void FloatingStateLockOn::Update(FloatingBehavior* floating)
{
    Enemy* owner = floating->owner_;
    const float deltaTime = floating->deltaTime_;

    // 狙っている間はほとんど止まる
    floating->MoveToward(owner, owner->GetModelTransform().translation_, floating->config_.moveSpeed, deltaTime);

    const float lockOnTime = std::max(floating->config_.lockOnTime, 0.01f);
    const float trackEndTime = std::max(lockOnTime - floating->config_.lockFreezeTime, 0.0f);
    const bool isLocked = floating->stateTimer_ >= trackEndTime;
    const Vector3 muzzle = floating->GetMuzzlePosition(owner);

    floating->chargeTarget_.translation_ = muzzle;
    if (floating->chargeEmitter_)
    {
        const float chargeRatio = std::min(floating->stateTimer_ / lockOnTime, 1.0f);
        floating->chargeEmitter_->SetPosition(muzzle);
        floating->chargeEmitter_->SetEmissionRateMultiplier(floating->config_.chargeRateStart + (floating->config_.chargeRateEnd - floating->config_.chargeRateStart) * chargeRatio);
    }

    // 少し遅れて追いかけるので、横へ動き続ければ狙いをずらせる
    if (!isLocked)
    {
        const Vector3 toPlayer = floating->player_->GetColliderCenter() - muzzle;
        if (toPlayer.LengthSq() > 0.0001f)
        {
            const float blend = 1.0f - std::exp(-floating->config_.aimTrackSharpness * deltaTime);
            floating->aimDirection_ = (floating->aimDirection_ + (toPlayer.Normalize() - floating->aimDirection_) * blend).Normalize();
        }
    }
    floating->FaceDirection(owner, floating->aimDirection_, deltaTime);

    if (floating->stateTimer_ >= lockOnTime)
    {
        floating->ChangeState<FloatingStateFire>();
    }
}

void FloatingStateFire::Update(FloatingBehavior* floating)
{
    Enemy* owner = floating->owner_;
    const float deltaTime = floating->deltaTime_;

    floating->MoveToward(owner, owner->GetModelTransform().translation_, floating->config_.moveSpeed, deltaTime);

    if (floating->stateTimer_ < floating->config_.shotInterval)
    {
        return;
    }
    floating->stateTimer_ -= floating->config_.shotInterval;

    floating->FireShot(owner);
    ++shotsFired_;

    if (shotsFired_ >= floating->config_.burstCount)
    {
        floating->ChangeState<FloatingStateChase>();
    }
}

void FloatingStateCrash::Update(FloatingBehavior* floating)
{
    Enemy* owner = floating->owner_;
    const float deltaTime = floating->deltaTime_;

    constexpr float kSpinSpeed = 8.0f;

    floating->velocity_.y -= floating->config_.crashGravity * deltaTime;
    WorldTransform& transform = owner->GetModelTransform();
    transform.translation_ += floating->velocity_ * deltaTime;
    transform.SetRotation(Quaternion::FromAxisAngle({ 0.0f, 1.0f, 0.0f }, kSpinSpeed * deltaTime) * transform.rotation_);

    // 地面まで落ちたらそこで爆発する
    float groundHeight = 0.0f;
    const bool hasGround = floating->terrain_ && floating->terrain_->GetHeightAt(transform.translation_.x, transform.translation_.z, groundHeight);
    if (hasGround && transform.translation_.y <= groundHeight)
    {
        transform.translation_.y = groundHeight;
        owner->Die();
        return;
    }

    if (floating->stateTimer_ >= floating->config_.crashTime)
    {
        owner->Die();
    }
}
