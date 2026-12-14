#include "pch.h"
#include "PlayerStateSprint.h"
#include "PlayerStateNormal.h"
#include "PlayerStateJump.h"
#include "PlayerStateAiming.h"
#include "PlayerStateCrawl.h"
#include "PlayerStamina.h"

using namespace FS;

namespace
{

// 歩きの速さから少しずつ走りの速さへ上げ、アニメも合わせる
void PlaySprintAnimation(Player* player, float ratio)
{
    const float animSpeed = std::lerp(player->config.runAnimSpeed, player->config.sprintAnimSpeed, ratio);
    player->PlayAnimation("humanRun", true, animSpeed, player->config.idleToRunBlendTime);
}

}

void PlayerStateSprint::Enter(Player* player)
{
    PlaySprintAnimation(player, player->GetSprintRatio());
}

void PlayerStateSprint::Update(Player* player)
{
    player->ApplyGravity();
    player->SnapToGround();

    if (!player->IsGrounded())
    {
        player->GetStateMachine()->ChangeState<PlayerStateJump>();
        return;
    }

    PlayerStamina* stamina = player->GetStamina();
    if (!player->IsMoving() || !player->IsSprintInputActive() || stamina->IsExhausted())
    {
        player->GetStateMachine()->ChangeState<PlayerStateNormal>();
        return;
    }

    const float sprintRatio = player->GetSprintRatio();
    PlaySprintAnimation(player, sprintRatio);
    const Vector3& moveDirection = player->GetMoveDirection();
    player->UpdateRotation(moveDirection);
    player->ApplyHorizontalMovement(moveDirection, player->config.runSpeed * std::lerp(1.0f, player->config.sprintSpeedRate, sprintRatio));
    player->UpdateFootstepEvents();
    stamina->Drain(player->config.sprintStaminaPerSecond);

    if (player->IsCrawlInputTriggered())
    {
        player->GetStateMachine()->ChangeState<PlayerStateCrawl>();
        return;
    }

    if (player->TryStartDodge())
        return;

    if (player->IsAimInputActive())
    {
        player->GetStateMachine()->ChangeState<PlayerStateAiming>();
        return;
    }

    player->TryStartJump();
}
