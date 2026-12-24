#pragma once
#include "Collider.h"
#include "AnimationModel.h"
#include "PropertyBinder.h"
#include "GameObject.h"
#include "StateMachine.h"
#include "ParticleEmitter.h"

namespace FS
{
class Camera;
class Terrain;
}
class FollowCamera;
class TreeField;
class PlayerWeapon;
class PlayerReticle;
class PlayerStamina;
class PlayerHealth;
class PlayerAmmoDisplay;
class PlayerMoneyDisplay;
class PlayerConcealment;
class PlayerBurn;
class GrassField;

/// 操作で歩き、走り、跳び、這い、避け、撃つプレイヤーで、HPとスタミナと燃え方と隠れ方を持つ
class Player : public FS::GameObject
{
public:
    /// 調整して保存する値
    struct Config
    {
        float runSpeed = 0.2f;
        float rotationSpeed = 10.0f;

        // アニメーションの速さと切り替えの時間
        float idleAnimSpeed = 1.0f;
        float runAnimSpeed = 1.0f;
        float jumpAnimSpeed = 1.0f;
        float idleToRunBlendTime = 0.15f;
        float runToIdleBlendTime = 0.20f;
        float jumpBlendTime = 0.10f;

        // ジャンプと重力
        float jumpInitialVelocity = 10.0f;
        float gravity = 29.8f;
        float airControlRate = 0.8f;

        float aimMoveSpeed = 0.08f;
        float aimIdleAnimSpeed = 0.5f;
        float aimWalkAnimSpeed = 0.8f;
        float aimBlendTime = 0.1f;

        // 絞ったときの威力の倍率と、絞っていないときの弾のばらつき
        float maxDamageMultiplier = 1.5f;
        float maxBulletSpread = 0.04f;

        // ダッシュ
        float sprintSpeedRate = 1.5f;
        float sprintAnimSpeed = 1.3f;
        float sprintStaminaPerSecond = 20.0f;
        /// 走り始めてから走りの速さになるまでの秒数
        float sprintRampTime = 0.4f;

        // 回避
        float dodgeDistance = 12.0f;
        float dodgeDuration = 0.4f;
        float dodgeStaminaCost = 30.0f;
        float dodgeAnimSpeed = 1.0f;

        // 殴られたとき
        float hitKnockbackDistance = 3.0f;
        float hitKnockbackTime = 0.25f;
        float hitStunTime = 0.4f;
        float hitInvulnerableTime = 0.8f;
        float damagedSoundVolume = 0.6f;
        float hitCameraShake = 0.04f;
        float hitStopTime = 0.05f;
        float hitStopTimeScale = 0.05f;

        float jumpStaminaCost = 15.0f;

        // 這う
        float crawlSpeed = 0.1f;
        float crawlWalkAnimSpeed = 0.7f;
        float crawlIdleAnimSpeed = 1.0f;
        float crawlBlendTime = 0.2f;
        float crawlColliderHeightRate = 0.6f;
    };

    Config config;

public:
    Player(FS::Engine* engine, FS::Camera* camera, FS::Terrain* terrain, TreeField* treeField);
    ~Player() override;

    void Initialize() override;
    void Update() override;
    void Draw() override;
    void DebugGui() override;

    void FireWeapon();
    void TakeHit(int damage, const FS::Vector3& knockbackDirection);
    /// 燃えている草の上で受ける継続ダメージ
    void TakeBurnDamage(int damage);

    void ResetToSpawn();
    /// HPが無くなって倒れている
    bool IsDefeated() const;
    int GetShotCount() const { return shotCount_; }

    // 所持金
    void AddMoney(int amount);
    int GetMoney() const { return money_; }
    void UpdateAimRotation();

    // Stateから呼ぶ移動と接地
    void UpdateRotation(const FS::Vector3& moveDirection);
    void ApplyHorizontalMovement(const FS::Vector3& moveDirection, float speed);
    void ApplyGravity();
    void SnapToGround();
    bool IsGrounded() const;

    void PlayAnimation(const std::string& name, bool isLoop = true, float speed = 1.0f, float blendTime = 0.2f)
    {
        animationModel_->Play(name, isLoop, speed, blendTime);
    }

    // カメラから見た移動の入力
    const FS::Vector3& GetMoveDirection() const { return moveDirection_; }
    bool IsMoving() const { return moveDirection_.LengthSq() > kMovingThreshold * kMovingThreshold; }
    FS::Vector3 GetLastMoveDirection() const { return lastMoveDirection_; }

    /// 入力があり、スタミナが足りれば、その動きを始める
    bool TryStartDodge();
    bool TryStartJump();

    void SetVelocityY(float vy) { velocityY_ = vy; }
    float GetVelocityY() const { return velocityY_; }

    FS::Camera* GetCamera() const { return camera_; }
    PlayerReticle* GetReticle() const { return reticle_.get(); }
    FollowCamera* GetFollowCamera() const { return followCamera_; }
    StateMachine<Player>* GetStateMachine() { return stateMachine_.get(); }

    /// FollowCameraはプレイヤーを追いかけるので、プレイヤーを作ったあとで渡す
    void SetFollowCamera(FollowCamera* followCamera) { followCamera_ = followCamera; }
    /// プロップの上に乗っていることを、プロップから知らせる
    void SetGroundedOnObject(bool isGrounded) { isGroundedOnObject_ = isGrounded; }

    /// 走りのアニメーションで足がついた瞬間に足音を鳴らす
    void UpdateFootstepEvents();
    /// 今のアニメーションの位置から数え直し、動き出した瞬間に足音が鳴らないようにする
    void ResetFootstepState();

    // ダッシュと回避
    PlayerStamina* GetStamina() const { return stamina_.get(); }
    FS::Vector3 GetColliderCenter() { return GetTransform().translation_ + GetCurrentColliderOffset(); }
    FS::Vector3 GetColliderHalfSize() const { return GetCurrentColliderSize() * 0.5f; }
    /// 這っている間は低くなる
    FS::Vector3 GetCurrentColliderSize() const;
    FS::Vector3 GetCurrentColliderOffset() const;
    bool IsSprintInputActive() const { return isSprintInputActive_; }
    /// 走り始めてから走りの速さになるまでの割合
    float GetSprintRatio() const;
    /// ダッシュを止めて、動き続けた時間を数え直す
    void CancelSprintInput();
    bool IsDodgeInputTriggered() const;
    bool IsAimInputActive() const;
    bool IsJumpInputTriggered() const;
    bool IsShootInputTriggered() const;
    bool IsReloadInputTriggered() const;
    bool IsCrawlInputTriggered() const;

    /// 這うと隠れる
    bool IsCrawling() const;
    /// 這っていれば立ち上がらせる
    void StandUp();
    /// 這って草に入っているか、置いた霧の中にいる
    bool IsHidden() const;
    void SetGrassField(const GrassField* grassField);
    PlayerWeapon* GetWeapon() const { return weapon_.get(); }

    /// falseの間は入力を受け付けず、HUDも出さない
    void SetControllable(bool isControllable) { isControllable_ = isControllable; }
    /// trueの間は、周りの音を隠れているときと同じにする
    void SetWorldSoundMuffled(bool isMuffled);
    /// trueの間は、周りの音をだんだん消す
    void SetWorldSoundSilenced(bool isSilenced);
    /// falseの間は、攻撃や炎でダメージを受けない
    void SetDamageEnabled(bool isEnabled) { isDamageEnabled_ = isEnabled; }
    /// チュートリアルの間はfalseで、敵は攻撃を始めない
    bool IsDamageEnabled() const { return isDamageEnabled_; }
    bool IsControllable() const { return isControllable_; }

    /// trueの間は敵に気づかれず、狙われていても見失われる
    void SetIgnoredByEnemies(bool isIgnored) { isIgnoredByEnemies_ = isIgnored; }
    bool IsIgnoredByEnemies() const { return isIgnoredByEnemies_; }
    /// 敵が気づける状態か
    bool CanBeNoticed() const { return isControllable_ && !isIgnoredByEnemies_; }

private:
    static constexpr float kMovingThreshold = 0.1f;

    FS::Vector3 ReadMoveInput() const;
    /// 殴られたり撃たれたりしたときの音
    void PlayDamagedSound();
    void DrawInspector();

    FS::Engine* engine_ = nullptr;
    FS::Camera* camera_ = nullptr;
    FS::Terrain* terrain_ = nullptr;
    TreeField* treeField_ = nullptr;
    FollowCamera* followCamera_ = nullptr;

    std::unique_ptr<FS::AnimationModel> animationModel_;
    std::unique_ptr<PlayerWeapon> weapon_;
    std::unique_ptr<PlayerAmmoDisplay> ammoDisplay_;
    std::unique_ptr<PlayerMoneyDisplay> moneyDisplay_;
    int money_ = 0;
    std::unique_ptr<PlayerReticle> reticle_;

    FS::Collider* collider_ = nullptr;
    std::unique_ptr<FS::PropertyBinder> binder_;
    /// 残弾と所持金の表示はUIとして、プレイヤーとは別のファイルに保存する
    std::unique_ptr<FS::PropertyBinder> hudBinder_;

    FS::Vector3 moveDirection_{ 0.0f, 0.0f, 0.0f };
    FS::Vector3 lastMoveDirection_ = { 0.0f, 0.0f, 1.0f };
    float velocityY_ = 0.0f;

    std::unique_ptr<StateMachine<Player>> stateMachine_;

    // 当たり判定の箱
    FS::Vector3 colliderOffset_ = { 0.0f, 1.0f, 0.0f };
    FS::Vector3 colliderSize_ = { 1.0f, 2.0f, 1.0f };

    // まわりの草を押しのける範囲と強さ
    FS::Vector3 previousPosition_{ 0.0f, 0.0f, 0.0f };
    float interactionRadius_ = 1.5f;
    float interactionForce_ = 1.0f;
    float maxVerticalDistance_ = 2.0f;

    bool isGroundedOnObject_ = false;

    /// 姿勢や銃の位置に使う骨の名前
    std::string spine1JointName_;
    std::string spine2JointName_;
    std::string neckJointName_;
    std::string rightHandJointName_;

    float previousAnimationNormalizedTime_ = 0.0f;

    void UpdateSprintInput();

    std::unique_ptr<PlayerStamina> stamina_;
    std::unique_ptr<PlayerHealth> health_;
    std::unique_ptr<PlayerConcealment> concealment_;
    std::unique_ptr<PlayerBurn> burn_;
    void PlaceAtSpawn();
    void StartDeath();
    /// 当たった瞬間に一瞬だけ時間を遅くして、衝撃を強く見せる
    void StartHitStop();
    void UpdateHitStop();
    void EndHitStop();
    FS::Vector3 spawnPosition_ = { 0.0f, 0.0f, 0.0f };
    float spawnRotationY_ = 0.0f;
    bool isSprintInputActive_ = false;
    bool isControllerSprintLatched_ = false;
    bool isSprintRepressRequired_ = false;
    /// ダッシュの入力が続いている時間
    float sprintTimer_ = 0.0f;

    int shotCount_ = 0;

    // 殴られたとき
    float invulnerableTimer_ = 0.0f;
    bool isHitStopActive_ = false;
    float hitStopTimer_ = 0.0f;
    float timeScaleBeforeHitStop_ = 1.0f;
    bool isControllable_ = true;
    bool isDamageEnabled_ = true;
    bool isIgnoredByEnemies_ = false;
};
