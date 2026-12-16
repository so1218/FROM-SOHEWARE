#pragma once
#include "Engine.h"
#include "GameObject.h"
#include "Skydome.h"

namespace FS
{

/// シーンの時刻と天候と霧の設定を読み、EnvironmentManagerを動かして、空を描く
class Environment : public GameObject
{
public:
    Environment(Engine* engine, const std::string& environmentGroupName = "Environment", const std::string& skydomeGroupName = "Skydome");

    void Initialize() override;
    void Update() override;
    void Draw() override;
    void DebugGui() override;

private:
    Engine* engine_;
    std::unique_ptr<Skydome> skydome_;
};

}
