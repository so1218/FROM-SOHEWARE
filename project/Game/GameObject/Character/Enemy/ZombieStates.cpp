#include "pch.h"
#include "ZombieStates.h"
#include "ZombieBehavior.h"
#include "Enemy.h"
#include "Player.h"
#include "AudioPlayer.h"
#include "FieldPoint.h"

using namespace FS;

namespace
{

// うろついて目的地に着いたら、ここまで立ち止まる
constexpr float kWanderPauseTime = 3.0f;
// うろつく先は、地形の端からこれより内側で選ぶ
constexpr float kWanderEdgeMargin = 10.0f;
constexpr int kWanderAttemptCount = 8;

}

void ZombieStateEmerge::Update(ZombieBehavior* zombie)
{
    Enemy* owner = zombie->owner_;

    // 足元から組み上がる間はその場で立って待ち、見た目はApplyDissolveで変える
    Vector3& position = owner->GetModelTransform().translation_;
    position.y = zombie->GetGroundHeight(position.x, position.z);
    zombie->PlayAnimation(ZombieBehavior::kIdleAnimation, true, 1.0f);

    // 光の粒は、組み上がっている境目の高さから出す
    if (zombie->teleportEmitter_)
    {
        const float edgeRate = std::clamp(1.0f - zombie->GetEmergeThreshold(), 0.0f, 1.0f);
        zombie->teleportEmitter_->SetPosition({ position.x, position.y + zombie->bodyHeight_ * edgeRate, position.z });
    }

    if (zombie->stateTimer_ < zombie->config_.emergeTime)
    {
        return;
    }

    // 現れきった合図の音
    AudioPlayer& audioPlayer = AudioPlayer::GetInstance();
    if (audioPlayer.HasSound(ZombieBehavior::kEmergeEndSound))
    {
        audioPlayer.Play3D(ZombieBehavior::kEmergeEndSound, position,
            { .volume = zombie->config_.emergeEndSoundVolume, .maxDistance = zombie->config_.emergeSoundMaxDistance });
    }

    // 現れきったら光の粒を止め、オーラを出す
    if (zombie->teleportEmitter_)
    {
        zombie->teleportEmitter_->Stop();
    }
    if (zombie->auraEmitter_)
    {
        zombie->auraEmitter_->Play();
    }

    // 現れたら、見えていれば追いかけ、隠れていればうろつく
    if (zombie->TryNoticePlayer(position))
    {
        zombie->ChangeState<ZombieStateChase>();
    }
    else
    {
        zombie->wanderTarget_ = position;
        zombie->ChangeState<ZombieStateWander>();
    }
}

void ZombieStateChase::Update(ZombieBehavior* zombie)
{
    Enemy* owner = zombie->owner_;
    const float deltaTime = zombie->deltaTime_;

    const Vector3& position = owner->GetModelTransform().translation_;

    // 少しの間見えなくても、すぐには見失わない
    const bool canSee = zombie->TryNoticePlayer(position);
    lostTimer_ = canSee ? 0.0f : lostTimer_ + deltaTime;
    if (lostTimer_ >= zombie->config_.loseTime)
    {
        zombie->ChangeState<ZombieStateSearch>();
        return;
    }

    // ダメージを受けない間は、近づいても飛びかからない
    if (canSee && zombie->player_->IsDamageEnabled()
        && ZombieBehavior::HorizontalDistance(position, zombie->player_->GetTransform().translation_) <= zombie->config_.attackRange)
    {
        // 前の飛びかかりが終わったままだと、最後の時間から始まってすぐ着地してしまう
        zombie->RestartAnimation(ZombieBehavior::kAttackAnimation, false, zombie->config_.attackAnimSpeed);
        zombie->ChangeState<ZombieStateAttack>();
        return;
    }

    // 攻撃しない間は、手前で立ち止まってこちらを向く
    const Vector3& playerPosition = zombie->player_->GetTransform().translation_;
    if (canSee && !zombie->player_->IsDamageEnabled()
        && ZombieBehavior::HorizontalDistance(position, playerPosition) <= zombie->config_.holdDistance)
    {
        zombie->PlayAnimation(ZombieBehavior::kIdleAnimation, true, 1.0f);
        zombie->FaceDirection(owner, playerPosition - position, deltaTime);
        return;
    }

    zombie->PlayAnimation(ZombieBehavior::kWalkAnimation, true, zombie->config_.walkAnimSpeed);
    zombie->MoveToward(owner, zombie->lastKnownPlayerPosition_, zombie->config_.chaseSpeed, deltaTime);
}

void ZombieStateAttack::Exit(ZombieBehavior* zombie)
{
    // 飛びかかりの途中でやめたら、予告の輪を消す
    if (zombie->jumpWarningEmitter_)
    {
        zombie->jumpWarningEmitter_->Stop();
    }
    zombie->isJumping_ = false;
}

void ZombieStateAttack::Update(ZombieBehavior* zombie)
{
    Enemy* owner = zombie->owner_;
    const float deltaTime = zombie->deltaTime_;

    Vector3& position = owner->GetModelTransform().translation_;
    const Vector3 playerPosition = zombie->player_->GetTransform().translation_;
    const bool hasAttackAnimation = ZombieBehavior::HasAnimation(ZombieBehavior::kAttackAnimation);
    const float attackProgress = hasAttackAnimation ? zombie->animationModel_->GetNormalizedTime() : (zombie->stateTimer_ - jumpHoldTimer_) / ZombieBehavior::kAnimationFallbackTime;

    // 跳ぶ直前で踏ん張っている間は、アニメーションを止める
    const bool isHolding = !hasTakenOff_ && attackProgress >= zombie->config_.jumpTakeoffTime;
    const float animationSpeed = isHolding ? 0.0f : (hasLanded_ ? zombie->config_.attackRecoverAnimSpeed : zombie->config_.attackAnimSpeed);
    zombie->PlayAnimation(ZombieBehavior::kAttackAnimation, false, animationSpeed);

    // 溜めている間はプレイヤーへ向き直る
    if (!hasTakenOff_)
    {
        position.y = zombie->GetGroundHeight(position.x, position.z);
        zombie->FaceDirection(owner, playerPosition - position, deltaTime);

        if (!isHolding)
        {
            return;
        }

        // 踏ん張っている間にプレイヤーの速さを測る
        if (jumpHoldTimer_ <= 0.0f)
        {
            trackedPlayerPosition_ = playerPosition;
            playerVelocity_ = { 0.0f, 0.0f, 0.0f };
        }
        else if (deltaTime > 0.0f)
        {
            Vector3 frameVelocity = (playerPosition - trackedPlayerPosition_) * (1.0f / deltaTime);
            frameVelocity.y = 0.0f;
            const float smoothRate = 1.0f - std::exp(-10.0f * deltaTime);
            playerVelocity_ = playerVelocity_ + (frameVelocity - playerVelocity_) * smoothRate;
            trackedPlayerPosition_ = playerPosition;
        }

        // 着地するころにプレイヤーがいる所を先読みし、その手前へ着地点を合わせ続ける
        const Vector3 aimPosition = playerPosition + playerVelocity_ * (zombie->GetJumpAirTime() * zombie->config_.jumpLeadRate);
        Vector3 toPlayer = { aimPosition.x - position.x, 0.0f, aimPosition.z - position.z };
        const float distance = toPlayer.Length();
        const float jumpDistance = std::clamp(distance - zombie->config_.jumpLandingGap, 0.0f, zombie->config_.jumpMaxDistance);
        const Vector3 direction = (distance > 0.001f) ? toPlayer * (1.0f / distance) : owner->GetModelTransform().rotation_.RotateVector({ 0.0f, 0.0f, 1.0f });
        zombie->jumpLandingPosition_ = { position.x + direction.x * jumpDistance, 0.0f, position.z + direction.z * jumpDistance };
        zombie->jumpLandingPosition_.y = zombie->GetGroundHeight(zombie->jumpLandingPosition_.x, zombie->jumpLandingPosition_.z);

        // 着地点の地面に予告の輪を出し、着地点についていかせる
        if (zombie->jumpWarningEmitter_)
        {
            zombie->jumpWarningEmitter_->SetPosition({ zombie->jumpLandingPosition_.x, zombie->jumpLandingPosition_.y + 0.1f, zombie->jumpLandingPosition_.z });
            if (jumpHoldTimer_ <= 0.0f)
            {
                zombie->jumpWarningEmitter_->Play();
            }
        }

        if (jumpHoldTimer_ < zombie->config_.jumpHoldTime)
        {
            jumpHoldTimer_ += deltaTime;
            return;
        }

        // 跳ぶ瞬間に着地点が決まる
        hasTakenOff_ = true;
        zombie->isJumping_ = true;
        jumpStartPosition_ = position;
        owner->GetModelTransform().SetRotation(Quaternion::FromEuler({ 0.0f, std::atan2(direction.x, direction.z), 0.0f }));
        zombie->PlayAnimation(ZombieBehavior::kAttackAnimation, false, zombie->config_.attackAnimSpeed);
    }

    // 空中は着地点へ放物線を描いて進む
    if (!hasLanded_)
    {
        const float airTime = std::max(zombie->config_.jumpLandTime - zombie->config_.jumpTakeoffTime, 0.01f);
        const float t = std::clamp((attackProgress - zombie->config_.jumpTakeoffTime) / airTime, 0.0f, 1.0f);
        position.x = jumpStartPosition_.x + (zombie->jumpLandingPosition_.x - jumpStartPosition_.x) * t;
        position.z = jumpStartPosition_.z + (zombie->jumpLandingPosition_.z - jumpStartPosition_.z) * t;
        const float baseHeight = jumpStartPosition_.y + (zombie->jumpLandingPosition_.y - jumpStartPosition_.y) * t;
        position.y = baseHeight + zombie->config_.jumpHeight * 4.0f * t * (1.0f - t);

        if (attackProgress < zombie->config_.jumpLandTime)
        {
            return;
        }

        hasLanded_ = true;
        zombie->isJumping_ = false;
        position = zombie->jumpLandingPosition_;
        zombie->LandJumpAttack(owner);
    }

    position.y = zombie->GetGroundHeight(position.x, position.z);

    // 起き上がるまでの間が、撃ち返すチャンス
    const bool isFinished = hasAttackAnimation ? zombie->animationModel_->IsFinished() : attackProgress >= 1.0f;
    if (isFinished)
    {
        zombie->ChangeState<ZombieStateChase>();
    }
}

void ZombieStateSearch::Update(ZombieBehavior* zombie)
{
    Enemy* owner = zombie->owner_;
    const float deltaTime = zombie->deltaTime_;

    const Vector3& position = owner->GetModelTransform().translation_;
    if (zombie->TryNoticePlayer(position))
    {
        zombie->ChangeState<ZombieStateChase>();
        return;
    }

    // 最後に見た場所まで行き、そこで探す
    if (zombie->MoveToward(owner, zombie->lastKnownPlayerPosition_, zombie->config_.chaseSpeed * 0.7f, deltaTime))
    {
        zombie->PlayAnimation(ZombieBehavior::kIdleAnimation, true, 1.0f);
    }
    else
    {
        zombie->PlayAnimation(ZombieBehavior::kWalkAnimation, true, zombie->config_.walkAnimSpeed);
    }

    if (zombie->stateTimer_ >= zombie->config_.searchTime)
    {
        zombie->wanderTarget_ = position;
        zombie->ChangeState<ZombieStateWander>();
    }
}

void ZombieStateWander::Update(ZombieBehavior* zombie)
{
    Enemy* owner = zombie->owner_;
    const float deltaTime = zombie->deltaTime_;

    const Vector3& position = owner->GetModelTransform().translation_;
    if (zombie->TryNoticePlayer(position))
    {
        zombie->ChangeState<ZombieStateChase>();
        return;
    }

    if (!zombie->MoveToward(owner, zombie->wanderTarget_, zombie->config_.wanderSpeed, deltaTime))
    {
        zombie->PlayAnimation(ZombieBehavior::kWalkAnimation, true, zombie->config_.walkAnimSpeed * 0.6f);
        return;
    }

    // 着いたら少し立ち止まってから、近くの別の場所へ向かう
    zombie->PlayAnimation(ZombieBehavior::kIdleAnimation, true, 1.0f);
    if (zombie->stateTimer_ >= kWanderPauseTime)
    {
        // 地形の外へは歩いていかない
        if (!FieldPoint::PickAround(zombie->terrain_, position, zombie->config_.wanderRadius * 0.3f, zombie->config_.wanderRadius, kWanderEdgeMargin, kWanderAttemptCount, zombie->wanderTarget_))
        {
            zombie->wanderTarget_ = position;
        }
        zombie->stateTimer_ = 0.0f;
    }
}

void ZombieStateDying::Update(ZombieBehavior* zombie)
{
    Enemy* owner = zombie->owner_;

    // 飛びかかりの空中で倒されても、地面で倒れる
    Vector3& position = owner->GetModelTransform().translation_;
    position.y = zombie->GetGroundHeight(position.x, position.z);
    zombie->PlayAnimation(ZombieBehavior::kDeathAnimation, false, 1.0f);

    const bool isFinished = ZombieBehavior::HasAnimation(ZombieBehavior::kDeathAnimation) ? zombie->animationModel_->IsFinished() : true;
    if (isFinished || zombie->stateTimer_ >= ZombieBehavior::kAnimationFallbackTime)
    {
        owner->Die();
    }
}

void ZombieStateFlinch::Update(ZombieBehavior* zombie)
{
    // ひるむアニメーションが無いときは、その場で立ち止まる
    const bool hasFlinchAnimation = ZombieBehavior::HasAnimation(ZombieBehavior::kFlinchAnimation);
    zombie->PlayAnimation(hasFlinchAnimation ? ZombieBehavior::kFlinchAnimation : ZombieBehavior::kIdleAnimation, false, zombie->config_.flinchAnimSpeed);

    // 一番のけぞった所まで流したら、止めずにそのまま追いかけに戻す
    constexpr float kFlinchFallbackTime = 0.5f;
    const bool isFinished = hasFlinchAnimation
        ? zombie->animationModel_->IsFinished() || zombie->animationModel_->GetNormalizedTime() >= zombie->config_.flinchEndTime
        : zombie->stateTimer_ >= kFlinchFallbackTime;
    if (isFinished || zombie->stateTimer_ >= ZombieBehavior::kAnimationFallbackTime)
    {
        if (zombie->player_)
        {
            zombie->lastKnownPlayerPosition_ = zombie->player_->GetTransform().translation_;
        }
        zombie->ChangeState<ZombieStateChase>();
    }
}
