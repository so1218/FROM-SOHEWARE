#pragma once
#include "StateMachine.h"

class FloatingBehavior;

/// フィールドを徘徊し、プレイヤーを見つけたら追いかける
class FloatingStatePatrol : public State<FloatingBehavior>
{
public:
    /// shouldRestartWanderがtrueなら、目的地を選び直して今いる所から徘徊し直す
    explicit FloatingStatePatrol(bool shouldRestartWander = true) : shouldRestartWander_(shouldRestartWander) {}
    void Enter(FloatingBehavior* floating) override;
    void Update(FloatingBehavior* floating) override;
    const char* GetName() const override { return "巡回"; }

private:
    bool shouldRestartWander_ = true;
};

/// プレイヤーの周りを回りながら近づき、間を空けて狙う
class FloatingStateChase : public State<FloatingBehavior>
{
public:
    void Update(FloatingBehavior* floating) override;
    const char* GetName() const override { return "追跡"; }
};

/// ライトを絞って少し遅れて狙いを追い、ためてから撃つ
class FloatingStateLockOn : public State<FloatingBehavior>
{
public:
    void Enter(FloatingBehavior* floating) override;
    void Exit(FloatingBehavior* floating) override;
    void Update(FloatingBehavior* floating) override;
    const char* GetName() const override { return "ロックオン"; }
};

/// 決めた数だけ連射し、追いかけに戻る
class FloatingStateFire : public State<FloatingBehavior>
{
public:
    void Update(FloatingBehavior* floating) override;
    const char* GetName() const override { return "射撃"; }

private:
    int shotsFired_ = 0;
};

/// 回りながら落ち、地面に着くか時間が来たら爆発する
class FloatingStateCrash : public State<FloatingBehavior>
{
public:
    void Update(FloatingBehavior* floating) override;
    const char* GetName() const override { return "墜落"; }
};
