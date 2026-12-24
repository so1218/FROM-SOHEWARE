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

/// アウトライナーの種類の名前で、エンジンにある種類はFS::InspectorCategoryの名前を使う
namespace GameInspectorCategory
{
    inline constexpr const char* kCharacter = "キャラクター";
    inline constexpr const char* kUI = "UI";
    inline constexpr const char* kGame = "ゲーム";
}
