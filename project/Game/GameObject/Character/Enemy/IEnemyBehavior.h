#pragma once
#include "Collider.h"

class Enemy;

/// 敵の種類ごとのHPと大きさと当たり判定
struct EnemyBodyConfig
{
    int maxHP = 100;
    FS::Vector3 scale = { 1.0f, 1.0f, 1.0f };
    FS::Vector3 colliderSize = { 2.0f, 2.0f, 2.0f };
    FS::Vector3 colliderOffset = { 0.0f, 0.0f, 0.0f };
};

/// 敵の種類ごとの動きで、Enemyから呼ばれる
class IEnemyBehavior
{
public:
    virtual ~IEnemyBehavior() = default;

    virtual void Initialize(Enemy* owner) = 0;
    virtual void Update(Enemy* owner) = 0;
    virtual void DebugGui(Enemy* owner) = 0;

    /// 本体のモデルのほかに描くもの
    virtual void Draw(Enemy* owner) {}
    /// アニメーションするモデルを自分で描く敵はfalseにする
    virtual bool DrawsBodyModel() const { return true; }

    virtual void OnCollisionEnter(Enemy* owner, FS::GameObject* hitObject) {}

    // 種類ごとのモデルと設定と被弾の粒
    virtual const char* GetMeshName() const = 0;
    virtual const EnemyBodyConfig& GetBodyConfig() const = 0;
    virtual std::string GetDamageParticleName() const { return "EnemyDamageParticle"; }

    /// 当たったコライダーに応じてダメージを変える
    virtual int ModifyDamage(Enemy* owner, int damage, const FS::Collider* hitCollider) { return damage; }

    /// ダメージが入ったあとで、音やひるみを出す
    virtual void OnTakeDamage(Enemy* owner, int damage, const FS::Vector3& hitPoint, const FS::Vector3& hitNormal) {}

    /// HPが0になったときで、trueを返すと演出のあとで自分からDie()する
    virtual bool OnHealthDepleted(Enemy* owner) { return false; }

    /// 倒されて消えるとき
    virtual void OnDeath(Enemy* owner) {}

    /// 倒されずに消えるとき
    virtual void OnDespawn(Enemy* owner) {}
    virtual bool IsBurning() const { return false; }
};
