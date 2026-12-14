#pragma once
#include "GameObject.h"
#include "Engine.h" 

namespace FS
{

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
