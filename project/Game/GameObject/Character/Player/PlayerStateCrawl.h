#pragma once
#include "Player.h"

/// 這って低く進み、草の中なら隠れる
class PlayerStateCrawl : public State<Player>
{
public:
    void Enter(Player* player) override;
    void Update(Player* player) override;

    const char* GetName() const override { return "Crawl"; }
};
