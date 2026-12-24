#include "pch.h"
#include "ZombieBehavior.h"
#include "GameRandom.h"
#include "Enemy.h"
#include "Player.h"
#include "GameDefine.h"
#include "GameObjectManager.h"
#include "TimeManager.h"
#include "AnimationManager.h"
#include "MathUtils.h"
#include "Terrain.h"
#include "AudioPlayer.h"
#include "RendererManager.h"
#include "CollisionConfig.h"
#include "FollowCamera.h"
#include "CollisionMath.h"
#include "DebugDraw.h"
#include "ZombieStates.h"

using namespace FS;

namespace
{

// 目的地に着いたとみなす距離
constexpr float kArriveDistance = 0.3f;

}

bool ZombieBehavior::HasAnimation(const char* name)
{
    return AnimationManager::GetInstance().Get(name) != nullptr;
}

float ZombieBehavior::HorizontalDistance(const Vector3& from, const Vector3& to)
{
    const float x = to.x - from.x;
    const float z = to.z - from.z;
    return std::sqrt(x * x + z * z);
}

ZombieBehavior::ZombieBehavior(const ZombieConfig& config, const Terrain* terrain, const AnimationModel* materialSource, const Vector3& spawnPosition, float spawnYaw)
    : config_(config), terrain_(terrain), materialSource_(materialSource), spawnPosition_(spawnPosition), spawnYaw_(spawnYaw)
{
}

void ZombieBehavior::Initialize(Enemy* owner)
{
    owner_ = owner;
    stateMachine_ = std::make_unique<StateMachine<ZombieBehavior>>(this);

    const char* firstAnimation = HasAnimation(kIdleAnimation) ? kIdleAnimation : kWalkAnimation;
    animationModel_ = std::make_unique<AnimationModel>(owner->GetEngine(), kMeshName, firstAnimation);

    // 体の形に沿って出し、動きについてくる
    auraEmitter_ = owner->GetEngine()->GetParticleSystem()->SpawnEmitter("zombieAura");
    if (auraEmitter_)
    {
        auraEmitter_->SetTargetAnimationModel(animationModel_.get());
    }

    // 頭は弾のレイだけが当たる球にする
    headCollider_ = owner->AddSphereCollider(config_.headRadius);
    headCollider_->SetCollisionLayer(CollisionLayer::EnemyWeakPoint);
    headCollider_->SetRaycastOnly(true);
    headCollider_->SetRotateCenterOffset(false);
    headCollider_->SetColor({ 1.0f, 0.2f, 0.2f, 1.0f });

    for (const char* jointName : { "mixamorig1:Head", "mixamorig:Head" })
    {
        if (animationModel_->GetSkeleton().jointMap.contains(jointName))
        {
            headJointName_ = jointName;
            break;
        }
    }

    // 頭の骨が見つからないときは、当たり判定の高さで代わりにする
    const float headHeight = MeasureHeadHeight();
    bodyHeight_ = (headHeight > 0.1f) ? headHeight : config_.body.colliderSize.y;

    const float groundHeight = GetGroundHeight(spawnPosition_.x, spawnPosition_.z);
    WorldTransform& transform = owner->GetModelTransform();
    transform.translation_ = { spawnPosition_.x, groundHeight, spawnPosition_.z };
    transform.SetRotation(Quaternion::FromEuler({ 0.0f, spawnYaw_, 0.0f }));
    owner->SyncTransform();
    // 現れた最初のフレームに大きな速さが出ないよう、前の位置をそろえておく
    previousPosition_ = transform.translation_;

    // 現れている間、組み上がる境目に光の輪を出し、高さはUpdateEmergeで合わせる
    teleportEmitter_ = owner->GetEngine()->GetParticleSystem()->SpawnEmitter(kEmergeParticle);
    if (teleportEmitter_)
    {
        teleportEmitter_->SetPosition({ spawnPosition_.x, groundHeight, spawnPosition_.z });
        teleportEmitter_->Play();
    }

    explosionEmitter_ = owner->GetEngine()->GetParticleSystem()->SpawnEmitter("floatingEnemyExplosion");
    deathSparkEmitter_ = owner->GetEngine()->GetParticleSystem()->SpawnEmitter("enemyDeathSpark");
    headshotZapEmitter_ = owner->GetEngine()->GetParticleSystem()->SpawnEmitter("zombieHeadshotZap");
    jumpWarningEmitter_ = owner->GetEngine()->GetParticleSystem()->SpawnEmitter(kJumpWarningParticle);
    jumpImpactEmitter_ = owner->GetEngine()->GetParticleSystem()->SpawnEmitter(kJumpImpactParticle);
    jumpExplosionEmitter_ = owner->GetEngine()->GetParticleSystem()->SpawnEmitter(kJumpExplosionParticle);
    jumpSparkEmitter_ = owner->GetEngine()->GetParticleSystem()->SpawnEmitter(kJumpSparkParticle);

    PlayAnimation(kIdleAnimation, true, 1.0f);
    ChangeState<ZombieStateEmerge>();

    AudioPlayer& audioPlayer = AudioPlayer::GetInstance();
    if (audioPlayer.HasSound(kEmergeSound))
    {
        audioPlayer.Play3D(kEmergeSound, spawnPosition_,
            { .volume = config_.emergeSoundVolume, .maxDistance = config_.emergeSoundMaxDistance });
    }
    // 出てきてすぐ吠えないよう、最初も間を空ける
    roarTimer_ = GameRandom::Range(config_.roarMinInterval, std::max(config_.roarMinInterval, config_.roarMaxInterval));
}

float ZombieBehavior::MeasureHeadHeight()
{
    // Mixamoのモデルは、書き出し方で骨の名前の頭が変わる
    constexpr const char* kHeadJointNames[] = { "mixamorig1:HeadTop_End", "mixamorig:HeadTop_End", "mixamorig1:Head", "mixamorig:Head" };
    const auto& jointMap = animationModel_->GetSkeleton().jointMap;

    for (const char* jointName : kHeadJointNames)
    {
        if (!jointMap.contains(jointName))
        {
            continue;
        }

        // 原点に本体と同じ大きさで置き、姿勢を一度計算してから測る
        WorldTransform& visual = animationModel_->GetTransform();
        visual.translation_ = { 0.0f, 0.0f, 0.0f };
        visual.scale_ = config_.body.scale;
        animationModel_->Update();
        return animationModel_->GetJointWorldMatrix(jointName).m[3][1];
    }
    return 0.0f;
}

void ZombieBehavior::Update(Enemy* owner)
{
    const float deltaTime = TimeManager::GetInstance().GetDeltaTime();
    owner_ = owner;
    deltaTime_ = deltaTime;
    stateTimer_ += deltaTime;

    if (!player_)
    {
        player_ = owner->GetManager()->FindObjectWithTag<Player>(ObjectTag::Player);
        // 出てくる前に撃った分は銃声として扱わない
        lastPlayerShotCount_ = player_ ? player_->GetShotCount() : 0;
    }

    stateMachine_->Update();

    // Dyingの中でDie()されたときはここで終わる
    if (!owner->IsActive())
    {
        return;
    }

    // 燃えて倒れたときもここで終わる
    UpdateBurning(owner, deltaTime);
    if (!owner->IsActive())
    {
        return;
    }

    owner->SyncTransform();

    // 見た目は本体の位置と向きに合わせる
    const WorldTransform& body = owner->GetModelTransform();
    WorldTransform& visual = animationModel_->GetTransform();
    visual.translation_ = body.translation_;
    visual.rotation_ = body.rotation_;
    visual.scale_ = config_.body.scale;

    // テクスチャを変えたときも反映されるよう毎フレーム写し、ディゾルブは1体ずつ違うので共有しない
    animationModel_->CopyMaterialsFrom(materialSource_);
    ApplyDissolve(owner);
    animationModel_->Update();
    UpdateHeadCollider(owner);

    UpdateRoar(owner, deltaTime);
    SubmitInteraction(owner, deltaTime);
    impactDebugTimer_ = std::max(impactDebugTimer_ - deltaTime, 0.0f);
}

void ZombieBehavior::SubmitInteraction(Enemy* owner, float deltaTime)
{
    const Vector3 position = owner->GetModelTransform().translation_;
    const Vector3 velocity = (deltaTime > 0.0001f) ? (position - previousPosition_) * (1.0f / deltaTime) : Vector3{ 0.0f, 0.0f, 0.0f };
    previousPosition_ = position;

    // 現れている途中と倒れていく途中は、草も霧も動かさない
    if (IsInState<ZombieStateEmerge>() || IsInState<ZombieStateDying>())
    {
        return;
    }

    InteractionEntity entity{};
    entity.position = position;
    entity.radius = config_.interactionRadius;
    entity.velocity = velocity;
    entity.maxVerticalDist = config_.interactionMaxVerticalDistance;
    entity.forceMultiplier = config_.interactionForce;
    owner->GetEngine()->GetRendererManager()->SubmitInteractionEntity(entity);
}

void ZombieBehavior::LandJumpAttack(Enemy* owner)
{
    if (jumpWarningEmitter_)
    {
        jumpWarningEmitter_->Stop();
    }
    // 地面を走る輪と、倒されたときと同じ形の爆発と火花を着地点で出す
    const Vector3 effectPosition = { jumpLandingPosition_.x, jumpLandingPosition_.y + 0.1f, jumpLandingPosition_.z };
    for (FS::ParticleEmitter* emitter : { jumpImpactEmitter_, jumpExplosionEmitter_, jumpSparkEmitter_ })
    {
        if (emitter)
        {
            emitter->SetPosition(effectPosition);
            emitter->Play();
        }
    }
    impactDebugTimer_ = 0.5f;

    // 着地の音
    AudioPlayer& audioPlayer = AudioPlayer::GetInstance();
    const char* impactSound = audioPlayer.HasSound(kJumpImpactSound) ? kJumpImpactSound : "floatingEnemyExplosion";
    audioPlayer.Play3D(impactSound, jumpLandingPosition_, { .volume = config_.impactSoundVolume, .maxDistance = config_.emergeSoundMaxDistance });

    const Vector3 playerPosition = player_->GetTransform().translation_;
    const float distance = HorizontalDistance(jumpLandingPosition_, playerPosition);

    // 近いほどカメラを大きく揺らす
    FollowCamera* followCamera = player_->GetFollowCamera();
    if (followCamera && config_.impactShakeDistance > 0.0f && distance < config_.impactShakeDistance)
    {
        const float shake = config_.impactCameraShake * (1.0f - distance / config_.impactShakeDistance);
        followCamera->AddRecoil(GameRandom::Range(-shake, shake), GameRandom::Range(-shake, shake));
    }

    // 着地点を中心にした球と、プレイヤーの当たり判定の箱が重なれば当たる
    if (!IsBoxSphereOverlap(player_->GetColliderCenter(), player_->GetColliderHalfSize(), jumpLandingPosition_, config_.impactRadius))
    {
        return;
    }

    // 着地点から外へ押し飛ばす
    Vector3 knockbackDirection = { playerPosition.x - jumpLandingPosition_.x, 0.0f, playerPosition.z - jumpLandingPosition_.z };
    if (knockbackDirection.LengthSq() < 0.0001f)
    {
        knockbackDirection = owner->GetModelTransform().rotation_.RotateVector({ 0.0f, 0.0f, 1.0f });
    }
    player_->TakeHit(config_.attackDamage, knockbackDirection);
}

float ZombieBehavior::GetEmergeThreshold() const
{
    // 最後は光る縁が頭の上へ抜けきるまで下げる
    const float progress = std::clamp(stateTimer_ / std::max(config_.emergeTime, 0.01f), 0.0f, 1.0f);
    return 1.0f - progress * (1.0f + config_.dissolveEdgeWidth);
}

void ZombieBehavior::ApplyDissolve(Enemy* owner)
{
    if (!IsInState<ZombieStateEmerge>())
    {
        return;
    }

    const float threshold = GetEmergeThreshold();
    const float groundHeight = owner->GetModelTransform().translation_.y;
    for (size_t i = 0; i < animationModel_->GetMaterialCount(); ++i)
    {
        MaterialInstance* material = animationModel_->GetMaterial(i);
        if (!material || !material->materialData)
        {
            continue;
        }

        MaterialData& data = *material->materialData;
        data.enableDissolve = 1;
        data.dissolveMode = 1;
        data.dissolveThreshold = threshold;
        data.dissolveHeightMin = groundHeight;
        data.dissolveHeightMax = groundHeight + bodyHeight_;
        data.edgeColor = config_.dissolveEdgeColor;
        data.edgeWidth = config_.dissolveEdgeWidth;
        data.edgeIntensity = config_.dissolveEdgeIntensity;
    }
}

void ZombieBehavior::UpdateHeadCollider(Enemy* owner)
{
    if (!headCollider_)
    {
        return;
    }

    const bool isEnabled = !headJointName_.empty() && !IsInState<ZombieStateDying>();
    headCollider_->SetEnable(isEnabled);
    if (!isEnabled)
    {
        return;
    }

    const Matrix4x4 headMatrix = animationModel_->GetJointWorldMatrix(headJointName_);
    const Vector3 headPosition = Vector3(headMatrix.m[3][0], headMatrix.m[3][1], headMatrix.m[3][2]) + config_.headOffset;
    headCollider_->SetCenterOffset(headPosition - owner->GetModelTransform().GetWorldPosition());
    headCollider_->SetRadius(config_.headRadius);
}

bool ZombieBehavior::TryNoticePlayer(const Vector3& position)
{
    if (!player_ || !player_->CanBeNoticed())
    {
        return false;
    }

    const Vector3 playerPosition = player_->GetTransform().translation_;
    const float distance = (playerPosition - position).Length();

    // 銃声は隠れていても聞こえる
    const int playerShotCount = player_->GetShotCount();
    const bool hasHeardShot = playerShotCount != lastPlayerShotCount_ && distance <= config_.hearingRange;
    lastPlayerShotCount_ = playerShotCount;

    // 霧や草に隠れていると、すぐそばまで来ないと気づかない
    const float noticeRange = player_->IsHidden() ? config_.closeNoticeRange : config_.sightRange;
    if (distance <= noticeRange || hasHeardShot)
    {
        lastKnownPlayerPosition_ = playerPosition;
        return true;
    }
    return false;
}

bool ZombieBehavior::MoveToward(Enemy* owner, const Vector3& target, float speed, float deltaTime)
{
    Vector3& position = owner->GetModelTransform().translation_;
    const Vector3 toTarget = { target.x - position.x, 0.0f, target.z - position.z };
    const float distance = toTarget.Length();

    if (distance > kArriveDistance)
    {
        const Vector3 direction = toTarget * (1.0f / distance);
        const float step = std::min(speed * deltaTime, distance);
        position.x += direction.x * step;
        position.z += direction.z * step;
        FaceDirection(owner, direction, deltaTime);
    }
    position.y = GetGroundHeight(position.x, position.z);

    return distance <= kArriveDistance;
}

void ZombieBehavior::FaceDirection(Enemy* owner, const Vector3& direction, float deltaTime)
{
    if (direction.x * direction.x + direction.z * direction.z < 0.0001f)
    {
        return;
    }

    // モデルは+Zが正面
    WorldTransform& transform = owner->GetModelTransform();
    const float targetYaw = std::atan2(direction.x, direction.z);
    const Quaternion targetRotation = Quaternion::FromEuler({ 0.0f, targetYaw, 0.0f });
    transform.SetRotation(Quaternion::Slerp(transform.rotation_, targetRotation, std::min(config_.turnSpeed * deltaTime, 1.0f)));
}

float ZombieBehavior::GetJumpAirTime() const
{
    const float airRatio = std::max(config_.jumpLandTime - config_.jumpTakeoffTime, 0.0f);
    const Animation* attack = AnimationManager::GetInstance().Get(kAttackAnimation);
    if (!attack)
    {
        return airRatio * kAnimationFallbackTime;
    }
    return airRatio * attack->duration / std::max(config_.attackAnimSpeed, 0.01f);
}

float ZombieBehavior::GetGroundHeight(float x, float z) const
{
    return terrain_ ? terrain_->GetHeight(x, z) : 0.0f;
}

void ZombieBehavior::PlayAnimation(const char* name, bool isLoop, float speed)
{
    // 用意していないアニメーションは、歩きで代わりにする
    const char* animation = HasAnimation(name) ? name : kWalkAnimation;
    animationModel_->Play(animation, isLoop, speed, config_.animBlendTime);
}

void ZombieBehavior::RestartAnimation(const char* name, bool isLoop, float speed)
{
    // Playは同じアニメーションだと時間を戻さないので、ここで戻す
    PlayAnimation(name, isLoop, speed);
    animationModel_->ResetAnimation();
}

void ZombieBehavior::UpdateRoar(Enemy* owner, float deltaTime)
{
    // 現れている間と倒れていく間は吠えない
    if (IsInState<ZombieStateEmerge>() || IsInState<ZombieStateDying>())
    {
        return;
    }

    roarTimer_ -= deltaTime;
    if (roarTimer_ > 0.0f)
    {
        return;
    }
    roarTimer_ = GameRandom::Range(config_.roarMinInterval, std::max(config_.roarMinInterval, config_.roarMaxInterval));

    AudioPlayer::GetInstance().Play3D("zombieRoar", owner->GetModelTransform().translation_,
        { .volume = config_.roarVolume, .maxDistance = config_.roarMaxDistance });
}

void ZombieBehavior::OnDeath(Enemy* owner)
{
    ReleaseEffects();

    // 倒れきって消える瞬間に爆発させ、急に消えるのを隠す
    AudioPlayer::GetInstance().Play("floatingEnemyExplosion", 0.4f);
    if (explosionEmitter_)
    {
        explosionEmitter_->SetPosition(owner->GetModelTransform().translation_);
        explosionEmitter_->Play();
    }

    // 爆発と一緒に火花を降らせる
    if (deathSparkEmitter_)
    {
        deathSparkEmitter_->SetPosition(owner->GetModelTransform().translation_);
        deathSparkEmitter_->Play();
    }

    // 敵はこのあと消えるので、出し終わったら消えるようにして手放す
    for (FS::ParticleEmitter** emitter : { &explosionEmitter_, &deathSparkEmitter_, &headshotZapEmitter_, &jumpImpactEmitter_, &jumpExplosionEmitter_, &jumpSparkEmitter_ })
    {
        if (*emitter)
        {
            (*emitter)->DestroyWhenFinished();
            *emitter = nullptr;
        }
    }

    // 足元の草に火がつく
    if (config_.deathIgniteRadius > 0.0f)
    {
        const Vector3& position = owner->GetModelTransform().translation_;
        owner->GetEngine()->GetRendererManager()->SubmitGrassIgnition(
            { position.x, GetGroundHeight(position.x, position.z), position.z }, config_.deathIgniteRadius);
    }
}

void ZombieBehavior::OnDespawn(Enemy* owner)
{
    ReleaseEffects();

    if (explosionEmitter_)
    {
        explosionEmitter_->Destroy();
        explosionEmitter_ = nullptr;
    }

    if (deathSparkEmitter_)
    {
        deathSparkEmitter_->Destroy();
        deathSparkEmitter_ = nullptr;
    }

    if (headshotZapEmitter_)
    {
        headshotZapEmitter_->Destroy();
        headshotZapEmitter_ = nullptr;
    }

    for (FS::ParticleEmitter** emitter : { &jumpImpactEmitter_, &jumpExplosionEmitter_, &jumpSparkEmitter_ })
    {
        if (*emitter)
        {
            (*emitter)->Destroy();
            *emitter = nullptr;
        }
    }
}

void ZombieBehavior::UpdateBurning(Enemy* owner, float deltaTime)
{
    // 倒れている最中は燃えない
    if (IsInState<ZombieStateDying>())
    {
        return;
    }

    const int damage = burn_.Update(owner->GetEngine()->GetRendererManager(), owner->GetModelTransform().translation_, config_.burn, deltaTime);
    if (damage > 0)
    {
        owner->TakeDamageOverTime(damage);
    }
    UpdateBurnEffects(owner);

    if (!burn_.IsBurning())
    {
        // ゾンビごとにずらしておき、何体も同時に燃え始めても音がそろわないようにする
        burnSparkTimer_ = GameRandom::Range(0.0f, config_.burnSparkInterval);
        return;
    }

    // 回路が焼ける音を、間を置いて鳴らす
    burnSparkTimer_ -= deltaTime;
    if (burnSparkTimer_ > 0.0f)
    {
        return;
    }
    burnSparkTimer_ = config_.burnSparkInterval * GameRandom::Range(0.7f, 1.3f);

    if (!player_ || config_.burnSparkHearingDistance <= 0.0f)
    {
        return;
    }
    const Vector3 toPlayer = player_->GetTransform().translation_ - owner->GetModelTransform().translation_;
    const float distance = std::sqrt(toPlayer.x * toPlayer.x + toPlayer.y * toPlayer.y + toPlayer.z * toPlayer.z);
    if (distance < config_.burnSparkHearingDistance)
    {
        AudioPlayer::GetInstance().Play("zombieSpark", config_.burnSparkVolume * (1.0f - distance / config_.burnSparkHearingDistance));
    }
}

void ZombieBehavior::UpdateBurnEffects(Enemy* owner)
{
    const bool shouldPlay = burn_.IsBurning();
    if (shouldPlay && !burnEmbersEmitter_)
    {
        // 見た目はプレイヤーが燃えているときと同じ
        burnEmbersEmitter_ = owner->GetEngine()->GetParticleSystem()->SpawnEmitter("playerBurnEmbers");
        if (burnEmbersEmitter_)
        {
            burnEmbersEmitter_->SetTargetAnimationModel(animationModel_.get());
        }
    }
    if (shouldPlay == isBurnEffectPlaying_)
    {
        return;
    }

    if (burnEmbersEmitter_)
    {
        if (shouldPlay)
        {
            burnEmbersEmitter_->Play();
        }
        else
        {
            burnEmbersEmitter_->Stop();
        }
    }
    isBurnEffectPlaying_ = shouldPlay;
}

void ZombieBehavior::ReleaseEffects()
{
    isBurnEffectPlaying_ = false;
    for (FS::ParticleEmitter** emitter : { &auraEmitter_, &teleportEmitter_, &burnEmbersEmitter_, &jumpWarningEmitter_ })
    {
        if (*emitter)
        {
            (*emitter)->Stop();
            (*emitter)->Destroy();
            *emitter = nullptr;
        }
    }
}

bool ZombieBehavior::OnHealthDepleted(Enemy* owner)
{
    if (!IsInState<ZombieStateDying>())
    {
        ChangeState<ZombieStateDying>();
    }

    // 倒れていく間は当たらず、オーラも炎も出さない
    owner->DisableCollider();
    burn_.Extinguish();
    isBurnEffectPlaying_ = false;
    for (FS::ParticleEmitter** emitter : { &auraEmitter_, &burnEmbersEmitter_ })
    {
        if (*emitter)
        {
            (*emitter)->Stop();
            (*emitter)->Destroy();
            *emitter = nullptr;
        }
    }
    return true;
}

int ZombieBehavior::ModifyDamage(Enemy* owner, int damage, const Collider* hitCollider)
{
    if (IsInState<ZombieStateDying>())
    {
        return 0;
    }

    wasHeadHit_ = hitCollider && hitCollider == headCollider_;
    if (wasHeadHit_)
    {
        damage = static_cast<int>(static_cast<float>(damage) * config_.headDamageRate);
    }

    // 撃たれたら、隠れていてもそちらへ向かう
    if (player_ && player_->CanBeNoticed() && (IsInState<ZombieStateSearch>() || IsInState<ZombieStateWander>()))
    {
        lastKnownPlayerPosition_ = player_->GetTransform().translation_;
        ChangeState<ZombieStateChase>();
    }
    return damage;
}

void ZombieBehavior::OnTakeDamage(Enemy* owner, int damage, const Vector3& hitPoint, const Vector3& hitNormal)
{
    // 倒れている最中は弾が効かないので、音も鳴らさない
    if (damage <= 0)
    {
        return;
    }

    // 撃った手応えとして、距離に関係なく同じ大きさで鳴らす
    AudioPlayer& audioPlayer = AudioPlayer::GetInstance();
    audioPlayer.Play("zombieDamaged", config_.damagedSoundVolume);
    audioPlayer.Play("zombieSpark", config_.sparkSoundVolume);

    if (!wasHeadHit_)
    {
        return;
    }
    wasHeadHit_ = false;

    if (audioPlayer.HasSound("zombieHeadshot"))
    {
        audioPlayer.Play("zombieHeadshot", config_.headshotSoundVolume);
    }

    // 頭の真ん中で、電撃を一瞬だけ走らせる
    const Vector3 headPosition = headCollider_ ? headCollider_->GetWorldPosition() : hitPoint;
    if (headshotZapEmitter_)
    {
        headshotZapEmitter_->SetPosition(headPosition);
        headshotZapEmitter_->Play();
    }

    // 現れている途中と、飛びかかって空中にいる間はひるませない
    if (!IsInState<ZombieStateEmerge>() && !isJumping_)
    {
        RestartAnimation(HasAnimation(kFlinchAnimation) ? kFlinchAnimation : kIdleAnimation, false, config_.flinchAnimSpeed);
        ChangeState<ZombieStateFlinch>();
    }
}

void ZombieBehavior::Draw(Enemy* owner)
{
    animationModel_->Draw();

    // 着地の衝撃はコライダーを使わない判定なので、コライダーの表示には出ない
    if (impactDebugTimer_ > 0.0f)
    {
        DebugDraw::DrawSphere(jumpLandingPosition_, config_.impactRadius, { 1.0f, 0.3f, 0.1f, 1.0f });
    }
}

void ZombieBehavior::DebugGui(Enemy* owner)
{
    ImGui::Text("状態: %s", stateMachine_->GetCurrentStateName());
}

void ZombieConfig::Bind(PropertyBinder& binder)
{
    binder.Bind("HP", &body.maxHP, 60, 1.0f, 1, 100000);
    binder.Bind("Scale", &body.scale, { 1.0f, 1.0f, 1.0f });
    binder.Bind("ColliderSize", &body.colliderSize, { 0.8f, 1.8f, 0.8f });
    binder.Bind("ColliderOffset", &body.colliderOffset, { 0.0f, 0.9f, 0.0f });
    binder.Bind("TurnSpeed", &turnSpeed, 6.0f, 0.1f, 0.0f, 50.0f);

    binder.Bind("SpawnEnable", &isSpawnEnabled, true);
    binder.Bind("MaxAliveCount", &maxAliveCount, 10, 1.0f, 0, 50);
    binder.Bind("SpawnInterval", &spawnInterval, 5.0f, 0.1f, 0.1f, 120.0f);
    binder.Bind("SpawnMinDistance", &spawnMinDistance, 15.0f, 0.5f, 0.0f, 300.0f);
    binder.Bind("SpawnMaxDistance", &spawnMaxDistance, 35.0f, 0.5f, 1.0f, 300.0f);
    binder.Bind("DespawnDistance", &despawnDistance, 90.0f, 1.0f, 10.0f, 1000.0f);
    binder.Bind("EmergeTime", &emergeTime, 2.5f, 0.05f, 0.1f, 10.0f);

    binder.Bind("SightRange", &sightRange, 40.0f, 0.5f, 0.0f, 300.0f);
    binder.Bind("CloseNoticeRange", &closeNoticeRange, 4.0f, 0.1f, 0.0f, 50.0f);
    binder.Bind("HearingRange", &hearingRange, 60.0f, 0.5f, 0.0f, 300.0f);
    binder.Bind("LoseTime", &loseTime, 1.0f, 0.05f, 0.0f, 10.0f);
    binder.Bind("SearchTime", &searchTime, 6.0f, 0.1f, 0.0f, 60.0f);

    binder.Bind("ChaseSpeed", &chaseSpeed, 2.2f, 0.05f, 0.0f, 20.0f);
    binder.Bind("WanderSpeed", &wanderSpeed, 0.8f, 0.05f, 0.0f, 20.0f);
    binder.Bind("WanderRadius", &wanderRadius, 8.0f, 0.1f, 0.0f, 100.0f);
    binder.Bind("SeparationRadius", &separationRadius, 1.2f, 0.05f, 0.0f, 10.0f);
    binder.Bind("PlayerSeparationRadius", &playerSeparationRadius, 0.8f, 0.05f, 0.0f, 10.0f);
    binder.Bind("HoldDistance", &holdDistance, 2.5f, 0.05f, 0.0f, 30.0f);

    binder.Bind("InteractionRadius", &interactionRadius, 1.5f, 0.1f, 0.0f, 10.0f);
    binder.Bind("InteractionForce", &interactionForce, 1.0f, 0.1f, 0.0f, 10.0f);
    binder.Bind("InteractionMaxVerticalDist", &interactionMaxVerticalDistance, 2.0f, 0.1f, 0.0f, 10.0f);

    binder.Bind("AttackRange", &attackRange, 6.0f, 0.05f, 0.1f, 30.0f);
    binder.Bind("AttackDamage", &attackDamage, 10, 1.0f, 0, 1000);
    binder.Bind("JumpTakeoffTime", &jumpTakeoffTime, 0.15f, 0.01f, 0.0f, 1.0f);
    binder.Bind("JumpHoldTime", &jumpHoldTime, 1.0f, 0.05f, 0.0f, 5.0f);
    binder.Bind("JumpLeadRate", &jumpLeadRate, 1.0f, 0.05f, 0.0f, 2.0f);
    binder.Bind("JumpLandTime", &jumpLandTime, 0.43f, 0.01f, 0.0f, 1.0f);
    binder.Bind("JumpMaxDistance", &jumpMaxDistance, 7.0f, 0.1f, 0.0f, 30.0f);
    binder.Bind("JumpHeight", &jumpHeight, 0.8f, 0.05f, 0.0f, 10.0f);
    binder.Bind("JumpLandingGap", &jumpLandingGap, 0.8f, 0.05f, 0.0f, 5.0f);
    binder.Bind("ImpactRadius", &impactRadius, 2.5f, 0.05f, 0.1f, 20.0f);
    binder.Bind("ImpactCameraShake", &impactCameraShake, 0.03f, 0.001f, 0.0f, 0.3f);
    binder.Bind("ImpactShakeDistance", &impactShakeDistance, 10.0f, 0.5f, 0.0f, 100.0f);
    binder.Bind("ImpactSoundVolume", &impactSoundVolume, 0.8f, 0.01f, 0.0f, 2.0f);

    binder.Bind("WalkAnimSpeed", &walkAnimSpeed, 1.0f, 0.01f, 0.1f, 5.0f);
    binder.Bind("AttackAnimSpeed", &attackAnimSpeed, 1.0f, 0.01f, 0.1f, 5.0f);
    binder.Bind("AttackRecoverAnimSpeed", &attackRecoverAnimSpeed, 1.5f, 0.01f, 0.1f, 5.0f);
    binder.Bind("AnimBlendTime", &animBlendTime, 0.25f, 0.01f, 0.0f, 2.0f);

    binder.Bind("DamagedSoundVolume", &damagedSoundVolume, 0.6f, 0.01f, 0.0f, 2.0f);
    binder.Bind("SparkSoundVolume", &sparkSoundVolume, 0.5f, 0.01f, 0.0f, 2.0f);

    binder.Bind("HeadRadius", &headRadius, 1.2f, 0.01f, 0.01f, 20.0f);
    binder.Bind("HeadOffset", &headOffset, { 0.0f, 0.6f, 0.0f });
    binder.Bind("HeadDamageRate", &headDamageRate, 2.0f, 0.1f, 0.0f, 20.0f);
    binder.Bind("FlinchAnimSpeed", &flinchAnimSpeed, 0.5f, 0.01f, 0.1f, 5.0f);
    binder.Bind("FlinchEndTime", &flinchEndTime, 0.6f, 0.01f, 0.05f, 1.0f);
    binder.Bind("HeadshotSoundVolume", &headshotSoundVolume, 0.8f, 0.01f, 0.0f, 2.0f);

    burn.Bind(binder, "Burn", ZombieConfig().burn);
    binder.Bind("BurnSparkInterval", &burnSparkInterval, 0.8f, 0.01f, 0.05f, 10.0f);
    binder.Bind("BurnSparkVolume", &burnSparkVolume, 0.35f, 0.01f, 0.0f, 2.0f);
    binder.Bind("BurnSparkHearingDistance", &burnSparkHearingDistance, 30.0f, 0.5f, 0.0f, 500.0f);

    binder.BindColor("DissolveEdgeColor", &dissolveEdgeColor, { 0.2f, 0.8f, 1.0f });
    binder.Bind("DissolveEdgeIntensity", &dissolveEdgeIntensity, 8.0f, 0.1f, 0.0f, 100.0f);
    binder.Bind("DissolveEdgeWidth", &dissolveEdgeWidth, 0.06f, 0.005f, 0.0f, 0.5f);

    binder.Bind("EmergeSoundVolume", &emergeSoundVolume, 0.25f, 0.01f, 0.0f, 2.0f);
    binder.Bind("EmergeEndSoundVolume", &emergeEndSoundVolume, 0.4f, 0.01f, 0.0f, 2.0f);
    binder.Bind("EmergeSoundMaxDistance", &emergeSoundMaxDistance, 60.0f, 0.5f, 1.0f, 500.0f);
    binder.Bind("RoarVolume", &roarVolume, 0.6f, 0.01f, 0.0f, 2.0f);
    binder.Bind("RoarMaxDistance", &roarMaxDistance, 60.0f, 0.5f, 1.0f, 500.0f);
    binder.Bind("RoarMinInterval", &roarMinInterval, 6.0f, 0.1f, 0.5f, 120.0f);
    binder.Bind("RoarMaxInterval", &roarMaxInterval, 14.0f, 0.1f, 0.5f, 120.0f);

    binder.Bind("DeathIgniteRadius", &deathIgniteRadius, 4.0f, 0.1f, 0.0f, 50.0f);
}

void ZombieConfig::Draw(PropertyBinder& binder)
{
    if (ImGui::TreeNode("本体"))
    {
        binder.Draw("HP", "HP");
        binder.Draw("Scale", "スケール");
        binder.Draw("ColliderSize", "当たり判定の大きさ");
        binder.Draw("ColliderOffset", "当たり判定の位置");
        binder.Draw("TurnSpeed", "向きを変える速さ");
        ImGui::TreePop();
    }

    if (ImGui::TreeNode("出現"))
    {
        binder.Draw("SpawnEnable", "出す");
        binder.Draw("MaxAliveCount", "同時に出ている数の上限");
        binder.Draw("SpawnInterval", "出す間隔 (秒)");
        binder.Draw("SpawnMinDistance", "プレイヤーから一番近くて");
        binder.Draw("SpawnMaxDistance", "プレイヤーから一番遠くて");
        binder.Draw("DespawnDistance", "これより離れたら消す");
        binder.Draw("EmergeTime", "転送されて現れきるまでの秒数");
        binder.Draw("DissolveEdgeColor", "現れるときの光る縁の色");
        binder.Draw("DissolveEdgeIntensity", "光る縁の明るさ");
        binder.Draw("DissolveEdgeWidth", "光る縁の太さ (0 ~ 1)");
        ImGui::TreePop();
    }

    if (ImGui::TreeNode("発見"))
    {
        binder.Draw("SightRange", "見えているプレイヤーに気づく距離");
        binder.Draw("CloseNoticeRange", "隠れていても気づく距離");
        binder.Draw("HearingRange", "銃声に気づく距離");
        binder.Draw("LoseTime", "見えなくなってから見失うまで (秒)");
        binder.Draw("SearchTime", "最後に見た場所を探す秒数");
        ImGui::TreePop();
    }

    if (ImGui::TreeNode("移動"))
    {
        binder.Draw("ChaseSpeed", "追いかける速さ (m/秒)");
        binder.Draw("WanderSpeed", "うろつく速さ (m/秒)");
        binder.Draw("WanderRadius", "うろつく範囲");
        binder.Draw("SeparationRadius", "ゾンビどうしの間隔");
        binder.Draw("PlayerSeparationRadius", "プレイヤーとの間隔");
        binder.Draw("HoldDistance", "チュートリアルで立ち止まる距離");
        ImGui::TreePop();
    }

    if (ImGui::TreeNode("草と霧を押しのける"))
    {
        binder.Draw("InteractionRadius", "押しのける半径");
        binder.Draw("InteractionForce", "押しのける強さ");
        binder.Draw("InteractionMaxVerticalDist", "地面からこの高さまで離れても押しのける");
        ImGui::TreePop();
    }

    if (ImGui::TreeNode("攻撃"))
    {
        binder.Draw("AttackRange", "飛びかかりを始める距離");
        binder.Draw("AttackDamage", "ダメージ");
        binder.Draw("JumpTakeoffTime", "跳ぶ瞬間 (アニメーションの 0 ~ 1)。ここで止まって踏ん張る");
        binder.Draw("JumpHoldTime", "跳ぶ前に踏ん張る秒数。この間は着地点がプレイヤーを追う");
        binder.Draw("JumpLeadRate", "着地点の先読みの強さ (0 で先読みしない、1 で歩く速さの通り)");
        binder.Draw("JumpLandTime", "着地の瞬間 (アニメーションの 0 ~ 1)");
        binder.Draw("JumpMaxDistance", "一番遠くまで跳ぶ距離");
        binder.Draw("JumpHeight", "跳ぶ高さ");
        binder.Draw("JumpLandingGap", "プレイヤーの手前で降りる距離");
        binder.Draw("ImpactRadius", "着地の衝撃の球の半径 (中心は着地点の地面)");
        binder.Draw("ImpactCameraShake", "着地でカメラが揺れる大きさ");
        binder.Draw("ImpactShakeDistance", "カメラが揺れる距離");
        binder.Draw("ImpactSoundVolume", "着地の音 (zombieImpact) の大きさ");
        ImGui::TreePop();
    }

    if (ImGui::TreeNode("アニメーション"))
    {
        binder.Draw("WalkAnimSpeed", "歩く速さ");
        binder.Draw("AttackAnimSpeed", "飛びかかりの溜めと空中の速さ");
        binder.Draw("AttackRecoverAnimSpeed", "着地から起き上がる速さ");
        binder.Draw("AnimBlendTime", "切り替えの補間時間 (秒)");
        ImGui::TreePop();
    }

    if (ImGui::TreeNode("撃たれたときの音"))
    {
        binder.Draw("DamagedSoundVolume", "当たる音の大きさ");
        binder.Draw("SparkSoundVolume", "ショートする音の大きさ");
        ImGui::TreePop();
    }

    if (ImGui::TreeNode("頭"))
    {
        binder.Draw("HeadRadius", "頭の当たり判定の半径");
        binder.Draw("HeadOffset", "頭の骨からのずれ");
        binder.Draw("HeadDamageRate", "頭に当たったときのダメージ (倍)");
        binder.Draw("FlinchAnimSpeed", "ひるむ速さ (humanHit)。遅いほど長くひるむ");
        binder.Draw("FlinchEndTime", "ひるむアニメーションをどこまで流すか (0 ~ 1)");
        binder.Draw("HeadshotSoundVolume", "頭に当たったときの音 (zombieHeadshot) の大きさ");
        ImGui::TreePop();
    }

    if (ImGui::TreeNode("燃える"))
    {
        burn.Draw(binder, "Burn");
        binder.Draw("BurnSparkInterval", "回路が焼ける音 (zombieSpark) の間隔 (秒)");
        binder.Draw("BurnSparkVolume", "回路が焼ける音の大きさ");
        binder.Draw("BurnSparkHearingDistance", "回路が焼ける音が聞こえる距離 (m)");
        binder.Draw("DeathIgniteRadius", "倒されて爆発したときに草に火がつく半径 (0 でつかない)");
        ImGui::TreePop();
    }

    if (ImGui::TreeNode("声"))
    {
        binder.Draw("EmergeSoundVolume", "現れるときの音 (zombieTeleport) の大きさ");
        binder.Draw("EmergeEndSoundVolume", "現れきったときの音 (zombieTeleportEnd) の大きさ");
        binder.Draw("EmergeSoundMaxDistance", "現れるときの音が聞こえる距離 (m)");
        binder.Draw("RoarVolume", "吠える声 (zombieRoar) の大きさ");
        binder.Draw("RoarMaxDistance", "吠える声が聞こえる距離 (m)");
        binder.Draw("RoarMinInterval", "次に吠えるまでの最短 (秒)");
        binder.Draw("RoarMaxInterval", "次に吠えるまでの最長 (秒)");
        ImGui::TreePop();
    }
}
