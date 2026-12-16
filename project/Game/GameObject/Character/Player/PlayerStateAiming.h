#pragma once
#include "Player.h"

/// 構えたままカメラの向きを向いて歩き、撃つ
class PlayerStateAiming : public State<Player>
{
public:
    void Enter(Player* player) override;
    void Update(Player* player) override;
    void Exit(Player* player) override;

    const char* GetName() const override { return "Aiming"; }
};
