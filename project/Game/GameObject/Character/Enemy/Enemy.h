#pragma once
#include "GameObject.h"
#include "Model.h"
#include "Collider.h"
#include "ParticleEmitter.h"
#include "IEnemyBehavior.h"

enum class EnemyType
{
    Floating,
    Zombie,
};

/// 敵1体の本体で、HPと当たり判定を持ち、種類ごとの動きはBehaviorに任せる
class Enemy : public FS::GameObject
{
public:
    Enemy(FS::Engine* engine, int slotId, EnemyType type, std::unique_ptr<IEnemyBehavior> behavior);

    void Initialize() override;
    void Update() override;
    void Draw() override;

    /// 敵マネージャーのインスペクターの一覧に、この敵の行を描く
    /// isRevealRequestedがtrueなら、行を開いてそこまでスクロールする
    void DrawInspectorRow(bool isRevealRequested);

    void OnCollisionEnter(FS::Collider* mine, FS::Collider* other) override;

    /// 弾が当たったときで、当たった所に粒を出し、HPが無くなれば倒れる
    void TakeDamage(int damage, const FS::Vector3& hitPoint, const FS::Vector3& hitNormal, const FS::Collider* hitCollider = nullptr);
    /// 燃えているときなどの継続ダメージ
    void TakeDamageOverTime(int damage);
    /// 倒れていく間など、弾もプレイヤーも当たらないようにする
    void DisableCollider() { collider_->SetEnable(false); }
    void Die();
    void Despawn();
    /// 倒されて消えたか
    bool IsDefeated() const { return isDefeated_; }
    bool IsBurning() const { return behavior_->IsBurning(); }

    FS::Engine* GetEngine() const { return engine_; }
    /// 敵の位置と向きはモデルが持っている
    FS::WorldTransform& GetModelTransform() { return model_->GetTransform(); }
    FS::Model* GetModel() const { return model_.get(); }
    EnemyType GetType() const { return type_; }
    /// EnemyManagerが決めた枠の番号
    int GetSlotId() const { return slotId_; }

    /// モデルの位置と向きを、GameObjectの位置と向きに写す
    void SyncTransform() { SetTransform(model_->GetTransform()); }

private:
    FS::Engine* engine_ = nullptr;
    int slotId_ = 0;
    EnemyType type_;

    std::unique_ptr<FS::Model> model_;
    FS::Collider* collider_ = nullptr;
    FS::ParticleEmitter* damageParticleEmitter_ = nullptr;

    /// 種類ごとの動き
    std::unique_ptr<IEnemyBehavior> behavior_;

    int hp_ = 100;
    bool isDefeated_ = false;

};
