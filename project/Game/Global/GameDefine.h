#pragma once
#include <cstdint>

/// GameObjectに付けて探すためのタグ
namespace ObjectTag
{
    enum ID : uint32_t
    {
        None = 0,
        Player,
        Enemy,
    };
}

/// SceneManagerに登録するシーンの名前
namespace SceneName
{
    inline const std::string Play = "PlayScene";
}
