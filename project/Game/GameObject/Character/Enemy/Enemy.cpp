#include "pch.h"
#include "Enemy.h"
#include "GameDefine.h"
#include "TimeManager.h"
#include "CollisionConfig.h"

using namespace FS;

Enemy::Enemy(Engine* engine, int id, EnemyType type, std::unique_ptr<IEnemyBehavior> behavior)
    : engine_(engine), id_(id), type_(type), behavior_(std::move(behavior))
{
    model_ = std::make_unique<FS::Model>(engine_, behavior_->GetMeshName());
    collider_ = AddBoxCollider(behavior_->GetBodyConfig().colliderSize);
    collider_->SetRotateCenterOffset(false);
    collider_->SetCollisionLayer(CollisionLayer::Enemy);
    collider_->SetCollisionMask(CollisionLayer::Player);
}

void Enemy::Initialize()
{
    SetTag(ObjectTag::Enemy);

    if (behavior_)
    {
        behavior_->Initialize(this);
    }

    // HPと被弾の粒は、敵の種類ごとに決まっている
    if (behavior_)
    {
        hp_ = behavior_->GetBodyConfig().maxHP;
        std::string particleName = behavior_->GetDamageParticleName();

        damageParticleEmitter_ = engine_->GetParticleSystem()->SpawnEmitter(particleName);
    }

}

void Enemy::Update()
{
    if (IsDead() || !IsActive()) return;

    if (behavior_)
    {
        behavior_->Update(this);
    }

    // 同じ種類の敵で共有している値なので、調整中の変更がすぐ反映されるよう毎フレーム読む
    const EnemyBodyConfig& body = behavior_->GetBodyConfig();
    model_->GetTransform().scale_ = body.scale;
    collider_->SetSize(body.colliderSize);
    collider_->SetCenterOffset(body.colliderOffset);
}

void Enemy::TakeDamage(int damage, const Vector3& hitPoint, const Vector3& hitNormal, const FS::Collider* hitCollider)
{
    if (!IsActive()) return;

    if (behavior_)
    {
        damage = behavior_->ModifyDamage(this, damage, hitCollider);
    }
    hp_ -= damage;

    if (damageParticleEmitter_)
    {
        damageParticleEmitter_->SetPosition(hitPoint);

        // 当たった面の法線の方へ粒を飛ばす
        Quaternion rotation = Quaternion::LookRotation(hitNormal, { 0.0f, 1.0f, 0.0f });
        damageParticleEmitter_->SetRotation(rotation);

        damageParticleEmitter_->Play();
    }

    if (behavior_)
    {
        behavior_->OnTakeDamage(this, damage, hitPoint, hitNormal);
    }

    // 墜落などの演出がある敵は、演出のあとで自分からDie()する
    if (hp_ <= 0 && !(behavior_ && behavior_->OnHealthDepleted(this)))
    {
        Die();
    }
}

void Enemy::TakeDamageOverTime(int damage)
{
    if (!IsActive() || damage <= 0) return;

    hp_ -= damage;
    if (hp_ <= 0 && !(behavior_ && behavior_->OnHealthDepleted(this)))
    {
        Die();
    }
}

void Enemy::Die()
{
    isDefeated_ = true;
    if (behavior_)
    {
        behavior_->OnDeath(this);
    }
    // 敵はこのあと消えるので、被弾のパーティクルは出し終わったら消えるようにする
    if (damageParticleEmitter_)
    {
        damageParticleEmitter_->DestroyWhenFinished();
        damageParticleEmitter_ = nullptr;
    }
    SetActive(false);
}

void Enemy::Despawn()
{
    if (behavior_)
    {
        behavior_->OnDespawn(this);
    }
    if (damageParticleEmitter_)
    {
        damageParticleEmitter_->Destroy();
        damageParticleEmitter_ = nullptr;
    }
    SetActive(false);
}

void Enemy::OnCollisionEnter(FS::Collider* mine, FS::Collider* other)
{
    FS::GameObject* hitObject = other ? other->GetOwner() : nullptr;
    if (hitObject && behavior_)
    {
        behavior_->OnCollisionEnter(this, hitObject);
    }
}

void Enemy::Draw()
{
    if (!IsActive()) return;

    if (model_ && behavior_ && behavior_->DrawsBodyModel())
    {
        model_->Draw();
    }
    if (behavior_)
    {
        behavior_->Draw(this);
    }
}

void Enemy::DebugGui()
{
    ImGui::PushID(id_);
    std::string headerName = "敵 " + std::to_string(id_) + " の設定";

    if (ImGui::CollapsingHeader(headerName.c_str()))
    {
        ImGui::Text("HP: %d", hp_);
        if (behavior_)
        {
            behavior_->DebugGui(this);
        }
    }
    ImGui::PopID();
}
