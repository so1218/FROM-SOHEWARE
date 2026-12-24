#pragma once
#include "Engine.h"
#include "IEnemyBehavior.h"
#include "PropertyBinder.h"
#include "AnimationModel.h"
#include "ParticleEmitter.h"
#include "BurnStatus.h"
#include "StateMachine.h"

namespace FS { class Terrain; }

class Player;

/// ゾンビで共通の設定
struct ZombieConfig
{
    void Bind(FS::PropertyBinder& binder);
    void Draw(FS::PropertyBinder& binder);

    EnemyBodyConfig body = { 60, { 1.0f, 1.0f, 1.0f }, { 0.8f, 1.8f, 0.8f }, { 0.0f, 0.9f, 0.0f } };
    float turnSpeed = 6.0f;

    // 出現
    bool isSpawnEnabled = true;
    int maxAliveCount = 10;
    float spawnInterval = 5.0f;
    float spawnMinDistance = 15.0f;
    float spawnMaxDistance = 35.0f;
    float despawnDistance = 90.0f;
    float emergeTime = 2.5f;

    // 発見
    float sightRange = 40.0f;
    float closeNoticeRange = 4.0f;
    float hearingRange = 60.0f;
    float loseTime = 1.0f;
    float searchTime = 6.0f;

    // 移動
    float chaseSpeed = 2.2f;
    float wanderSpeed = 0.8f;
    float wanderRadius = 8.0f;
    float separationRadius = 1.2f;
    /// プレイヤーと重ならないように保つ間隔
    float playerSeparationRadius = 0.8f;
    /// チュートリアルで攻撃しない間、プレイヤーの手前で立ち止まる距離
    float holdDistance = 2.5f;

    // 草と霧を押しのける
    float interactionRadius = 1.5f;
    float interactionForce = 1.0f;
    float interactionMaxVerticalDistance = 2.0f;

    // 攻撃
    float attackRange = 6.0f;
    int attackDamage = 10;
    float jumpTakeoffTime = 0.15f;
    float jumpHoldTime = 1.0f;
    /// 着地点をプレイヤーの動きに合わせてどれだけ先読みするか
    float jumpLeadRate = 1.0f;
    float jumpLandTime = 0.43f;
    float jumpMaxDistance = 7.0f;
    float jumpHeight = 0.8f;
    float jumpLandingGap = 0.8f;
    float impactRadius = 2.5f;
    float impactCameraShake = 0.03f;
    float impactShakeDistance = 10.0f;
    float impactSoundVolume = 0.8f;

    // アニメーション速度
    float walkAnimSpeed = 1.0f;
    float attackAnimSpeed = 1.0f;
    float attackRecoverAnimSpeed = 1.5f;
    float animBlendTime = 0.25f;

    // 撃たれたときの音
    float damagedSoundVolume = 0.6f;
    float sparkSoundVolume = 0.5f;

    // 頭の当たり判定
    float headRadius = 1.2f;
    FS::Vector3 headOffset = { 0.0f, 0.6f, 0.0f };
    float headDamageRate = 2.0f;
    float flinchAnimSpeed = 0.5f;
    float flinchEndTime = 0.6f;
    float headshotSoundVolume = 0.8f;

    /// 燃えている草の上での継続ダメージ
    BurnConfig burn = { 0.2f, 20.0f, 0.5f, 3.0f };
    /// 燃えている間に、回路が焼ける音を鳴らす間隔と大きさ
    float burnSparkInterval = 0.8f;
    float burnSparkVolume = 0.35f;
    float burnSparkHearingDistance = 30.0f;

    /// 転送されて現れるときのディゾルブ
    FS::Vector3 dissolveEdgeColor = { 0.2f, 0.8f, 1.0f };
    float dissolveEdgeIntensity = 8.0f;
    float dissolveEdgeWidth = 0.06f;

    // 転送されて現れるときの音
    float emergeSoundVolume = 0.25f;
    float emergeEndSoundVolume = 0.4f;
    float emergeSoundMaxDistance = 60.0f;
    // 吠える
    float roarVolume = 0.6f;
    float roarMaxDistance = 60.0f;
    float roarMinInterval = 6.0f;
    float roarMaxInterval = 14.0f;

    /// 倒されて爆発したときに、足元の草に火がつく半径
    float deathIgniteRadius = 4.0f;
};

/// 足元から組み上がって現れ、プレイヤーを追いかけて飛びかかるゾンビ
class ZombieBehavior : public IEnemyBehavior
{
public:
    // アニメーションと見た目のモデルの名前
    static constexpr const char* kMeshName = "zombie_mesh";
    static constexpr const char* kIdleAnimation = "zombie_idle";
    static constexpr const char* kWalkAnimation = "zombie_walk";
    static constexpr const char* kAttackAnimation = "zombie_attack";
    static constexpr const char* kDeathAnimation = "zombie_death";
    static constexpr const char* kFlinchAnimation = "zombie_flinch";
    // 現れるときの音と光の粒
    static constexpr const char* kEmergeSound = "zombie_teleport";
    static constexpr const char* kEmergeEndSound = "zombie_teleport_end";
    // 飛びかかりの着地点の予告と、着地の衝撃
    static constexpr const char* kJumpWarningParticle = "zombie_jump_warning";
    static constexpr const char* kJumpImpactParticle = "zombie_jump_impact";
    static constexpr const char* kJumpExplosionParticle = "zombie_impact_explosion";
    static constexpr const char* kJumpSparkParticle = "zombie_impact_spark";
    static constexpr const char* kJumpImpactSound = "zombie_impact";
    static constexpr const char* kEmergeParticle = "zombie_teleport";

    /// materialSourceは全員で共有するマテリアルを持つモデル
    ZombieBehavior(const ZombieConfig& config, const FS::Terrain* terrain, const FS::AnimationModel* materialSource, const FS::Vector3& spawnPosition, float spawnYaw);

    void Initialize(Enemy* owner) override;
    void Update(Enemy* owner) override;
    void DebugGui(Enemy* owner) override;
    void Draw(Enemy* owner) override;

    const char* GetMeshName() const override { return kMeshName; }
    const EnemyBodyConfig& GetBodyConfig() const override { return config_.body; }
    std::string GetDamageParticleName() const override { return "zombie_hit_bullet"; }
    bool IsBurning() const override { return burn_.IsBurning(); }
    bool DrawsBodyModel() const override { return false; }

    bool OnHealthDepleted(Enemy* owner) override;
    void OnDeath(Enemy* owner) override;
    void OnDespawn(Enemy* owner) override;
    int ModifyDamage(Enemy* owner, int damage, const FS::Collider* hitCollider) override;
    void OnTakeDamage(Enemy* owner, int damage, const FS::Vector3& hitPoint, const FS::Vector3& hitNormal) override;

private:
    // 状態ごとの処理はZombieStates.cppにあり、ここの値と関数を使う
    friend class ZombieStateEmerge;
    friend class ZombieStateChase;
    friend class ZombieStateAttack;
    friend class ZombieStateSearch;
    friend class ZombieStateWander;
    friend class ZombieStateDying;
    friend class ZombieStateFlinch;

    /// 攻撃や倒れるアニメーションが無いときに次へ進むまで
    static constexpr float kAnimationFallbackTime = 3.0f;

    static bool HasAnimation(const char* name);
    static float HorizontalDistance(const FS::Vector3& from, const FS::Vector3& to);

    /// 状態を切り替え、状態の経過時間を0に戻す
    template <class StateType, class... Arguments>
    void ChangeState(Arguments&&... arguments)
    {
        stateTimer_ = 0.0f;
        stateMachine_->ChangeState<StateType>(std::forward<Arguments>(arguments)...);
    }
    /// 切り替えを頼んだばかりの状態も、その状態にいるとみなす
    template <class StateType>
    bool IsInState() const { return stateMachine_ && stateMachine_->IsCurrentOrNextState<StateType>(); }

    /// 頭の当たり判定を頭の骨の位置へ動かす
    void UpdateHeadCollider(Enemy* owner);

    /// 見えているか、銃声が聞こえたら、プレイヤーの位置を覚えてtrue
    bool TryNoticePlayer(const FS::Vector3& position);
    /// 地面に沿って歩き、進む向きを向く
    bool MoveToward(Enemy* owner, const FS::Vector3& target, float speed, float deltaTime);
    /// 着地の瞬間に、着地点の周りにいるプレイヤーへ当てる
    void LandJumpAttack(Enemy* owner);
    void FaceDirection(Enemy* owner, const FS::Vector3& direction, float deltaTime);
    float GetGroundHeight(float x, float z) const;
    /// 跳んでから着地するまでの秒数
    float GetJumpAirTime() const;
    void PlayAnimation(const char* name, bool isLoop, float speed);
    /// 同じアニメーションが流れ終わったあとでも、最初から流しなおす
    void RestartAnimation(const char* name, bool isLoop, float speed);
    void ReleaseEffects();
    /// 足元の炎で燃え、継続ダメージを受ける
    void UpdateBurning(Enemy* owner, float deltaTime);
    void UpdateBurnEffects(Enemy* owner);
    /// 現れている間だけ、自分のマテリアルにディゾルブをかける
    void ApplyDissolve(Enemy* owner);
    /// 現れている間のディゾルブのしきい値
    float GetEmergeThreshold() const;
    /// 生きて動いている間、ときどき吠える
    void UpdateRoar(Enemy* owner, float deltaTime);
    /// 本体と同じ大きさで立たせたときの、足元から頭までの高さ
    float MeasureHeadHeight();
    /// 通った跡の地図に、自分の位置と速さを渡す
    void SubmitInteraction(Enemy* owner, float deltaTime);

    const ZombieConfig& config_;
    const FS::Terrain* terrain_ = nullptr;
    const FS::AnimationModel* materialSource_ = nullptr;
    Player* player_ = nullptr;
    std::unique_ptr<FS::AnimationModel> animationModel_;
    FS::Collider* headCollider_ = nullptr;
    std::string headJointName_;
    /// ModifyDamageで頭に当たったかを覚え、OnTakeDamageで使う
    bool wasHeadHit_ = false;
    FS::ParticleEmitter* auraEmitter_ = nullptr;
    FS::ParticleEmitter* teleportEmitter_ = nullptr;
    FS::ParticleEmitter* explosionEmitter_ = nullptr;
    FS::ParticleEmitter* deathSparkEmitter_ = nullptr;
    FS::ParticleEmitter* headshotZapEmitter_ = nullptr;
    FS::ParticleEmitter* jumpWarningEmitter_ = nullptr;
    FS::ParticleEmitter* jumpImpactEmitter_ = nullptr;
    FS::ParticleEmitter* jumpExplosionEmitter_ = nullptr;
    FS::ParticleEmitter* jumpSparkEmitter_ = nullptr;
    /// 着地の衝撃の球を、デバッグ表示で少しの間だけ見せる
    float impactDebugTimer_ = 0.0f;
    FS::ParticleEmitter* burnEmbersEmitter_ = nullptr;
    bool isBurnEffectPlaying_ = false;
    BurnStatus burn_;
    float burnSparkTimer_ = 0.0f;
    /// 次に吠えるまでの時間
    float roarTimer_ = 0.0f;
    /// 足元から頭のてっぺんまでの高さで、下から組み上がるディゾルブの範囲に使う
    float bodyHeight_ = 0.0f;

    std::unique_ptr<StateMachine<ZombieBehavior>> stateMachine_;
    /// 状態のUpdateから使うため、Updateで受け取ったものを持っておく
    Enemy* owner_ = nullptr;
    float deltaTime_ = 0.0f;
    float stateTimer_ = 0.0f;
    /// 飛びかかって空中にいる間はひるませない
    bool isJumping_ = false;
    FS::Vector3 jumpLandingPosition_ = { 0.0f, 0.0f, 0.0f };
    int lastPlayerShotCount_ = 0;

    FS::Vector3 spawnPosition_;
    /// 速さを求めるための、前のフレームの位置
    FS::Vector3 previousPosition_ = { 0.0f, 0.0f, 0.0f };
    float spawnYaw_ = 0.0f;
    FS::Vector3 lastKnownPlayerPosition_ = { 0.0f, 0.0f, 0.0f };
    FS::Vector3 wanderTarget_ = { 0.0f, 0.0f, 0.0f };

};
