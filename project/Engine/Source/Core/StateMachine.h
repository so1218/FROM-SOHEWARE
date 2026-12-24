#pragma once

/// StateMachineで切り替える1つの状態
template <class T>
class State
{
public:
    virtual ~State() = default;
    virtual void Enter(T* owner) {}
    virtual void Update(T* owner) = 0;
    virtual void Exit(T* owner) {}

    virtual const char* GetName() const = 0;
};

/// ownerの状態を1つ持ち、切り替えるときにExitとEnterを呼ぶ
template <class T>
class StateMachine
{
public:
    explicit StateMachine(T* owner) : owner_(owner) {}

    /// 状態のUpdateの中から呼べるように、その場では切り替えずUpdateの中で切り替える
    template <class StateType, class... Arguments>
    void ChangeState(Arguments&&... arguments)
    {
        nextState_ = std::make_unique<StateType>(std::forward<Arguments>(arguments)...);
    }

    void Update()
    {
        ApplyNextState();
        if (currentState_)
        {
            currentState_->Update(owner_);
        }
        ApplyNextState();
    }

    template <class StateType>
    bool IsCurrentState() const
    {
        return dynamic_cast<const StateType*>(currentState_.get()) != nullptr;
    }

    /// 切り替えを頼んだ状態があればそれを、無ければ今の状態を調べ、状態のUpdateの外から頼んだ切り替えもすぐ反映して見る
    template <class StateType>
    bool IsCurrentOrNextState() const
    {
        const State<T>* state = nextState_ ? nextState_.get() : currentState_.get();
        return dynamic_cast<const StateType*>(state) != nullptr;
    }

    const char* GetCurrentStateName() const
    {
        return currentState_ ? currentState_->GetName() : "None";
    }

private:
    void ApplyNextState()
    {
        if (!nextState_) return;

        if (currentState_)
        {
            currentState_->Exit(owner_);
        }
        currentState_ = std::move(nextState_);
        currentState_->Enter(owner_);
    }

    T* owner_ = nullptr;
    std::unique_ptr<State<T>> currentState_;
    std::unique_ptr<State<T>> nextState_;
};
