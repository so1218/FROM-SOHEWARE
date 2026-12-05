#include "pch.h"
#include "PlayerStateAiming.h"
#include "PlayerStateNormal.h"
#include "PlayerReticle.h"
#include "FollowCamera.h"

using namespace FS;

void PlayerStateAiming::Enter(Player* player)
{
    player->PlayAnimation("humanPistolIdle", true, player->config.aimIdleAnimSpeed, player->config.aimBlendTime);
    player->GetFollowCamera()->SetAiming(true);
}

void PlayerStateAiming::Update(Player* player)
{
    player->ApplyGravity();
    player->SnapToGround();

    if (!player->IsAimInputActive())
    {
        player->GetStateMachine()->ChangeState<PlayerStateNormal>();
        return;
    }

    if (player->TryStartDodge())
        return;

    player->UpdateAimRotation();

    if (player->IsMoving())
    {
        const Vector3& moveDirection = player->GetMoveDirection();
        player->ApplyHorizontalMovement(moveDirection, player->config.aimMoveSpeed);

        // どの向きに歩いても同じ歩き方にする
        player->PlayAnimation("humanPistolWalk", true, player->config.aimWalkAnimSpeed, player->config.aimBlendTime);
    }
    else
    {
        player->PlayAnimation("humanPistolIdle", true, player->config.aimIdleAnimSpeed, player->config.aimBlendTime);
    }

    if (player->IsShootInputTriggered())
    {
        player->FireWeapon();
    }
}

void PlayerStateAiming::Exit(Player* player)
{
    player->GetFollowCamera()->SetAiming(false);

    if (player->GetReticle())
    {
        player->GetReticle()->Reset();
    }
}
