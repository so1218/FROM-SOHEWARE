#include "pch.h"
#include "WorldInteractionSystem.h"
#include "Engine.h"
#include "PropertyBinder.h"
#include "Inspector.h"
#include "Terrain.h"
#include "WorldInteractionPass.h"

namespace FS
{

WorldInteractionSystem::WorldInteractionSystem(FS::Engine* engine)
    : engine_(engine)
{
    binder_ = std::make_unique<FS::PropertyBinder>(engine_, "WorldInteraction");
}

WorldInteractionSystem::~WorldInteractionSystem() = default;

void WorldInteractionSystem::Initialize()
{
    binder_->Bind("TrailDuration", &constants_.trailDuration, 0.5f, 0.05f, 0.01f, 5.0f);
    binder_->Bind("WorldSize", &constants_.worldSize, 50.0f, 1.0f, 10.0f, 200.0f);
}

void WorldInteractionSystem::Update()
{
    // 地形があれば、ハイトマップの中心と大きさを合わせる
    if (terrain_)
    {
        constants_.terrainCenter = terrain_->GetCenterXZ();
        constants_.terrainSize = terrain_->GetSizeXZ();
        constants_.terrainHeightScale = terrain_->GetHeightScale();
    }
}

void WorldInteractionSystem::Draw()
{
    engine_->GetRendererManager()->SubmitWorldInteractionParams(constants_);
}

void WorldInteractionSystem::DebugGui()
{
    if (!Inspector::Begin(InspectorCategory::kEnvironment, "草と霧の押しのけ", binder_.get()))
    {
        return;
    }

    binder_->Draw("TrailDuration", "跡が消えるまでの時間 (秒)");
    binder_->Draw("WorldSize", "地図が覆う広さ (m)");

    Inspector::End();
}

}
