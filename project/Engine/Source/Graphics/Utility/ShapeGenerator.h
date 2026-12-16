#pragma once
#include "Structures.h"

namespace FS
{

/// 空に使う箱と球のメッシュを作る
class ShapeGenerator
{
public:
    /// 内側から見える、1辺が2の立方体
    static void CreateSkyboxMesh(std::vector<VertexData>& vertices, std::vector<uint32_t>& indices);

    /// 内側から見える半径1の球で、UVは経度と緯度
    static void CreateSkydomeMesh(std::vector<VertexData>& vertices, std::vector<uint32_t>& indices, uint32_t slices = 32, uint32_t stacks = 16);

};

}
