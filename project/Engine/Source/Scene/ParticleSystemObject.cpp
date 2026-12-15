#include "pch.h"
#include "ParticleSystemObject.h" 

namespace FS
{

ParticleSystemObject::ParticleSystemObject(Engine* engine)
{
    engine_ = engine;
}

void ParticleSystemObject::Update()
{
    engine_->GetParticleSystem()->Update();
}

void ParticleSystemObject::Draw()
{
    engine_->GetParticleSystem()->Draw();
}

void ParticleSystemObject::DebugGui()
{
    engine_->GetParticleSystem()->DebugGui();
}

}
