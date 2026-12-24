#include "Common/FullScreenQuad.hlsli"

VSOutput main(uint vertexID : SV_VertexID)
{
    VSOutput output;

    // 画面を覆う大きな三角形1枚で描き、四角形を2枚に分けたときの継ぎ目を作らない
    float2 positions[3] =
    {
        float2(-1.0f, -3.0f),
        float2(-1.0f, 1.0f),
        float2(3.0f, 1.0f)
    };

    output.position = float4(positions[vertexID], 0.0f, 1.0f);
    output.uv = float2((positions[vertexID].x + 1.0f) * 0.5f, 1.0f - ((positions[vertexID].y + 1.0f) * 0.5f));

    return output;
}
