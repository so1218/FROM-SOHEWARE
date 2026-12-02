#pragma once   
#include "Structures.h"  

namespace FS
{

class MaterialManager
{
public:
    // マテリアルの生成
    MaterialHandle CreateMaterial(ID3D12Device* device);
};

}

