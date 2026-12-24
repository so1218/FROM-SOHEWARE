#include "pch.h"
#include "ParticleSystemObject.h"
#include "DebugGuiManager.h"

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
    // パーティクルエディターは、メニューの「ウィンドウ」から開いている間だけ出す
    engine_->GetParticleSystem()->DebugGui(engine_->GetDebugGuiManager()->GetParticleEditorOpenFlag());
}

}
