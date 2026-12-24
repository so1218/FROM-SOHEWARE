#pragma once

namespace FS
{

/// モデルやパーティクルの重ね方
enum BlendMode
{
    kBlendModeNone,
    kBlendModeNormal,
    kBlendModeAdd,
    kBlendModeSubtract,
    kBlendModeMultiply,
    kBlendModeScreen,
    kBlendModeExclusion,

    /// 種類の数で、重ね方としては使わない
    kCountOfBlendMode,
};

}
