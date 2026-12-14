#pragma once
#include <algorithm>

namespace UIEase
{

/// 経過時間を 0〜1 の割合にする
inline float Ratio(float time, float duration)
{
    return std::clamp(time / std::max(duration, 0.001f), 0.0f, 1.0f);
}

/// 始めと終わりがなめらかに止まる
inline float SmoothStep01(float t)
{
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

/// 速く動き出して、ゆっくり止まる
inline float EaseOutCubic(float t)
{
    const float inverse = 1.0f - std::clamp(t, 0.0f, 1.0f);
    return 1.0f - inverse * inverse * inverse;
}

}
