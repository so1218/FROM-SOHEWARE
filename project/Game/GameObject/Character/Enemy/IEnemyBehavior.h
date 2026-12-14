#pragma once
#include "Collider.h"

class Enemy; 

/// 敵のパラメータ
struct EnemyBodyConfig
{
    int maxHP = 100;
    FS::Vector3 scale = { 1.0f, 1.0f, 1.0f };
    FS::Vector3 colliderSize = { 2.0f, 2.0f, 2.0f };   
    FS::Vector3 colliderOffset = { 0.0f, 0.0f, 0.0f };
};

/// 全ての敵の挙動のベースとなるインターフェース
class IEnemyBehavior
{
public:
    virtual ~IEnemyBehavior() = default;

    virtual void Initialize(Enemy* owner) = 0;
    virtual void Update(Enemy* owner) = 0;
    virtual void DebugGui(Enemy* owner) = 0;

    /// 本体のモデルのほかに描くもの
    virtual void Draw(Enemy* owner) {}
    /// アニメーションするモデルを自分で描く敵は false にする
    virtual bool DrawsBodyModel() const { return true; }

    /// 衝突処理
    virtual void OnCollisionEnter(Enemy* owner, FS::GameObject* hitObject) {}

    // 敵固有のパラメータ・演出
    virtual const char* GetMeshName() const = 0;
    virtual const EnemyBodyConfig& GetBodyConfig() const = 0;
    virtual std::string GetDamageParticleName() const { return "EnemyDamageParticle"; }

    /// 当たったコライダーに応じてダメージを変える
    virtual int ModifyDamage(Enemy* owner, int damage, const FS::Collider* hitCollider) { return damage; }

    /// 被弾時の固有処理
    virtual void OnTakeDamage(Enemy* owner, int damage, const FS::Vector3& hitPoint, const FS::Vector3& hitNormal) {}

    /// HP が 0 になったとき
    virtual bool OnHealthDepleted(Enemy* owner) { return false; }

    /// 死亡時の固有処理
    virtual void OnDeath(Enemy* owner) {}

    /// 倒されずに消えるとき
    virtual void OnDespawn(Enemy* owner) {}
    /// 燃えているか
    virtual bool IsBurning() const { return false; }
};