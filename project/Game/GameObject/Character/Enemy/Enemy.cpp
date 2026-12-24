#include "pch.h"
#include "Enemy.h"
#include "EditorGui.h"
#include "Inspector.h"
#include "GameDefine.h"
#include "TimeManager.h"
#include "CollisionConfig.h"

using namespace FS;

Enemy::Enemy(Engine* engine, int slotId, EnemyType type, std::unique_ptr<IEnemyBehavior> behavior)
    : engine_(engine), slotId_(slotId), type_(type), behavior_(std::move(behavior))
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

    behavior_->Initialize(this);

    // HPと被弾の粒は、敵の種類ごとに決まっている
    hp_ = behavior_->GetBodyConfig().maxHP;
    std::string particleName = behavior_->GetDamageParticleName();

    damageParticleEmitter_ = engine_->GetParticleSystem()->SpawnEmitter(particleName);
}

void Enemy::Update()
{
    if (IsDead() || !IsActive()) return;

    behavior_->Update(this);

    // 同じ種類の敵で共有している値なので、調整中の変更がすぐ反映されるよう毎フレーム読む
    const EnemyBodyConfig& body = behavior_->GetBodyConfig();
    model_->GetTransform().scale_ = body.scale;
    collider_->SetSize(body.colliderSize);
    collider_->SetCenterOffset(body.colliderOffset);
}

void Enemy::TakeDamage(int damage, const Vector3& hitPoint, const Vector3& hitNormal, const FS::Collider* hitCollider)
{
    if (!IsActive()) return;

    damage = behavior_->ModifyDamage(this, damage, hitCollider);
    hp_ -= damage;

    if (damageParticleEmitter_)
    {
        damageParticleEmitter_->SetPosition(hitPoint);

        // 当たった面の法線の方へ粒を飛ばす
        Quaternion rotation = Quaternion::LookRotation(hitNormal, { 0.0f, 1.0f, 0.0f });
        damageParticleEmitter_->SetRotation(rotation);

        damageParticleEmitter_->Play();
    }

    behavior_->OnTakeDamage(this, damage, hitPoint, hitNormal);

    // 墜落などの演出がある敵は、演出のあとで自分からDie()する
    if (hp_ <= 0 && !behavior_->OnHealthDepleted(this))
    {
        Die();
    }
}

void Enemy::TakeDamageOverTime(int damage)
{
    if (!IsActive() || damage <= 0) return;

    hp_ -= damage;
    if (hp_ <= 0 && !behavior_->OnHealthDepleted(this))
    {
        Die();
    }
}

void Enemy::Die()
{
    isDefeated_ = true;
    behavior_->OnDeath(this);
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
    behavior_->OnDespawn(this);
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
    if (hitObject)
    {
        behavior_->OnCollisionEnter(this, hitObject);
    }
}

void Enemy::Draw()
{
    if (!IsActive()) return;

    if (model_ && behavior_->DrawsBodyModel())
    {
        model_->Draw();
    }
    behavior_->Draw(this);
}

void Enemy::DrawInspectorRow(bool isRevealRequested)
{
    ImGui::PushID(slotId_);
    const std::string rowLabel = "敵 " + std::to_string(slotId_);
    // 絞り込み中は行の見出しを描かないので、開く指定が次の項目に移らないようにする
    if (isRevealRequested && !Inspector::IsFiltering())
    {
        ImGui::SetNextItemOpen(true);
    }
    if (EditorGui::TreeNode(rowLabel))
    {
        if (isRevealRequested)
        {
            ImGui::SetScrollHereY(0.3f);
        }
        ImGui::Text("HP: %d", hp_);
        behavior_->DebugGui(this);
        EditorGui::TreePop();
    }
    ImGui::PopID();
}
