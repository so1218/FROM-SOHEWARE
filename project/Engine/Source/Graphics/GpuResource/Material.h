#pragma once
#include "Structures.h"

namespace FS
{

/// マテリアルの定数バッファを作り、既定の値を入れる
MaterialInstance CreateMaterial(ID3D12Device* device);

}
