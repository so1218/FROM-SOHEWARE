#pragma once

// 描くときの裏面カリングと深度の決め方

namespace FS
{

enum class CullMode
{
    Back,
    Front,
    None
};

enum class DepthMode
{
    Write, // テストも書き込みもする
    ReadOnly, // テストだけして、半透明やエフェクトに使う
    None // UIのように常に手前に描く
};

}
