#pragma once
#include "Player.h"

/// 跳んでいる間と落ちている間で、着地したら戻る
class PlayerStateJump : public State<Player>
{
public:
    void Enter(Player* player) override;
    void Update(Player* player) override;

    const char* GetName() const override { return "Jump"; }
};
