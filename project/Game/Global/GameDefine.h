#pragma once
#include <cstdint>

namespace ObjectTag
{
    enum ID : uint32_t
    {
        None = 0,
        Player,
        Enemy,
    };
}

namespace SceneName
{
    inline const std::string Play = "PlayScene";
    inline const std::string Test = "TestScene";
}