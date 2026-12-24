#pragma once
#include "WorldTransform.h"
#include "Structures.h"

namespace FS
{

class Engine;
class PropertyBinder;

/// 時刻と天候に合わせて、空の色と雲を描く
class Skydome
{
public:
    Skydome(Engine* engine, const std::string& groupName = "Skydome");
    ~Skydome();

    void Initialize();
    void Update();
    void Draw();
    /// インスペクターの「時間と天気」に空を出す
    void DebugGui();

private:
    Engine* engine_ = nullptr;
    std::unique_ptr<PropertyBinder> binder_;

    uint32_t cloudNoiseHandle_ = 0;

    AtmosphereSkyData atmosphereSkyData_{};
};

}
