#pragma once
#include "GameObject.h"
#include "Engine.h" 

namespace FS
{

/// エンジンのParticleSystemを、シーンのGameObjectとして毎フレーム更新して描く
class ParticleSystemWrapper : public GameObject
{
public:
    ParticleSystemWrapper(Engine* engine);

    void Update() override;
    void Draw() override;
    void DebugGui() override;

private:
    Engine* engine_;
};

}
