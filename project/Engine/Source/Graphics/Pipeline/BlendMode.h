#pragma once

namespace FS
{

/// モデルやパーティクルのブレンドモード
enum BlendMode
{
    kBlendModeNone,
    kBlendModeNormal,
    kBlendModeAdd,
    kBlendModeSubtract,
    kBlendModeMultiply,
    kBlendModeScreen,
    kBlendModeExclusion,

    /// 種類の数で、ブレンドモードとしては使わない
    kCountOfBlendMode,
};

}
