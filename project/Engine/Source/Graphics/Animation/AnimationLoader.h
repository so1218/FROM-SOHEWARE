#pragma once
#include "AnimationData.h"

namespace FS
{

/// ファイルの最初のアニメーションだけを読み、読めなかったときはDevErrorを出してstd::nulloptを返す
std::optional<Animation> LoadAnimationFile(const std::string& filePath);

}
