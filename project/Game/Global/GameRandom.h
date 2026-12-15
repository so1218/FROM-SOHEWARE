#pragma once

/// ゲーム全体で使う乱数
namespace GameRandom
{

inline std::mt19937& GetEngine()
{
    static std::mt19937 engine{ std::random_device{}() };
    return engine;
}

/// min以上max未満の値で、minとmaxが逆でも入れかえて使う
inline float Range(float min, float max)
{
    if (min > max)
    {
        std::swap(min, max);
    }
    return std::uniform_real_distribution<float>(min, max)(GetEngine());
}

}
