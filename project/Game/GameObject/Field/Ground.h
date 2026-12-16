#pragma once
#include "Engine.h"
#include "GameObject.h"
#include "PropertyBinder.h"
#include "Terrain.h"
#include "WorldInteractionSystem.h"

/// 歩ける地形を持ち、高さの霧をこの地形に沿わせる
class Ground : public FS::GameObject
{
public:
    Ground(FS::Engine* engine, const std::string& groupName);

    void Initialize() override;
    void Update() override;
    void Draw() override;
    void DebugGui() override;

    FS::Terrain* GetTerrain() const { return terrain_.get(); }

private:
    void BindTerrain();
    void DrawTerrainEditor();

    FS::Engine* engine_;

    std::unique_ptr<FS::PropertyBinder> binder_;
    std::unique_ptr<FS::Terrain> terrain_;
    std::unique_ptr<FS::WorldInteractionSystem> interactionSystem_;
};
