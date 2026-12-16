#pragma once
#include "StateMachine.h"
#include "Vector3.h"

class ZombieBehavior;

/// 足元から組み上がって現れ、現れきったら追いかけるかうろつく
class ZombieStateEmerge : public State<ZombieBehavior>
{
public:
    void Update(ZombieBehavior* zombie) override;
    const char* GetName() const override { return "転送"; }
};

/// 見失うまで追いかけ、届く距離に入ったら飛びかかる
class ZombieStateChase : public State<ZombieBehavior>
{
public:
    void Update(ZombieBehavior* zombie) override;
    const char* GetName() const override { return "追跡"; }

private:
    /// 見えなくなってからの時間
    float lostTimer_ = 0.0f;
};

/// 踏ん張って着地点を先読みし、跳んで着地の衝撃でプレイヤーに当てる
class ZombieStateAttack : public State<ZombieBehavior>
{
public:
    void Exit(ZombieBehavior* zombie) override;
    void Update(ZombieBehavior* zombie) override;
    const char* GetName() const override { return "攻撃"; }

private:
    bool hasTakenOff_ = false;
    bool hasLanded_ = false;
    /// 跳ぶ前に踏ん張っている時間
    float jumpHoldTimer_ = 0.0f;
    // 踏ん張っている間にプレイヤーの速さを測る
    FS::Vector3 trackedPlayerPosition_ = { 0.0f, 0.0f, 0.0f };
    FS::Vector3 playerVelocity_ = { 0.0f, 0.0f, 0.0f };
    FS::Vector3 jumpStartPosition_ = { 0.0f, 0.0f, 0.0f };
};

/// 最後に見た所まで行って探し、見つからなければうろつく
class ZombieStateSearch : public State<ZombieBehavior>
{
public:
    void Update(ZombieBehavior* zombie) override;
    const char* GetName() const override { return "捜索"; }
};

/// 近くの場所を歩いて回り、着くたびに少し立ち止まる
class ZombieStateWander : public State<ZombieBehavior>
{
public:
    void Update(ZombieBehavior* zombie) override;
    const char* GetName() const override { return "うろつく"; }
};

/// 倒れるアニメーションを流し、終わったら消える
class ZombieStateDying : public State<ZombieBehavior>
{
public:
    void Update(ZombieBehavior* zombie) override;
    const char* GetName() const override { return "倒れる"; }
};

/// 撃たれてのけぞり、終わったら追いかけに戻る
class ZombieStateFlinch : public State<ZombieBehavior>
{
public:
    void Update(ZombieBehavior* zombie) override;
    const char* GetName() const override { return "ひるむ"; }
};
