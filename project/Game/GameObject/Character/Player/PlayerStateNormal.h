#pragma once
#include "Player.h"

/// 立って歩き、ほかの動きへの入力を受ける
class PlayerStateNormal : public State<Player>
{
public:
    void Update(Player* player) override;

    const char* GetName() const override { return "Normal"; }
};
