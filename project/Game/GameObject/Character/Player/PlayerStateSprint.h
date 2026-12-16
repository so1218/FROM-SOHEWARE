#pragma once
#include "Player.h"

/// スタミナを使って走り、少しずつ速くなる
class PlayerStateSprint : public State<Player>
{
public:
    void Enter(Player* player) override;
    void Update(Player* player) override;

    const char* GetName() const override { return "Sprint"; }
};
