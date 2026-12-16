#pragma once
#include "Player.h"

/// 倒れたまま、地面まで落ちる
class PlayerStateDeath : public State<Player>
{
public:
    void Enter(Player* player) override;
    void Update(Player* player) override;

    const char* GetName() const override { return "Death"; }
};
