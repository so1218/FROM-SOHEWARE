#pragma once
#include "MathUtils.h"

// 頂点バッファに入れる頂点の形

namespace FS
{

struct VertexData
{
    Vector4 position;
    Vector2 texcoord;
    Vector3 normal;
    Vector3 tangent;
    Vector3 smoothNormal;
    Vector4 color;
};

struct TrailVertexData
{
    Vector4 position;
    Vector2 texcoord;
    Vector4 color;
};

struct LineVertexData
{
    Vector4 position;
    Vector4 color;
};

/// チャンクの中で何番目の頂点かで、ワールドの位置と高さはシェーダーで決める
struct TerrainVertexData
{
    uint32_t gridX;
    uint32_t gridZ;
};

struct LightningVertexData
{
    Vector4 position;
    Vector2 texcoord;
    float brightness; // 消えていく分と明滅を掛けた明るさ
};

}
