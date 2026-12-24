#pragma once
#include "WorldTransform.h"
#include "Structures.h"

namespace FS
{

class Engine;
class Terrain;
class PropertyBinder;

/// 体の跡の地図の設定を持ち、毎フレームレンダラーに渡す
class WorldInteractionSystem
{
public:
    WorldInteractionSystem(FS::Engine* engine);
    ~WorldInteractionSystem();

    void Initialize();
    void Update();
    void Draw();
    /// インスペクターの「環境」に、草と霧の押しのけを出す
    void DebugGui();

    /// この地形の中心と大きさと高さを、地図に使う
    void SetTerrain(FS::Terrain* terrain) { terrain_ = terrain; }

private:
    Engine* engine_ = nullptr;
    Terrain* terrain_ = nullptr;
    std::unique_ptr<PropertyBinder> binder_;

    InteractionConstants constants_{};
};

}
