#pragma once
#include "AnimationData.h"

namespace FS
{

/// 読めなかったときは DevError を出して nullopt
std::optional<Animation> LoadAnimationFile(const std::string& filePath);

}