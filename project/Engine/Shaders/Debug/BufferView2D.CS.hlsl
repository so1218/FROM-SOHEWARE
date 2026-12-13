#include "Debug/BufferView.hlsli"

Texture2D<float4> gSource : register(t0);

[numthreads(8, 8, 1)]
void main(uint3 dispatchThreadId : SV_DispatchThreadID)
{
    if (IsOutsideOutput(dispatchThreadId.xy))
        return;

    uint width, height;
    gSource.GetDimensions(width, height);
    uint2 sourceCoord = CalculateSourceCoord(dispatchThreadId.xy, uint2(width, height));
    WriteVisualized(dispatchThreadId.xy, gSource.Load(int3(sourceCoord, 0)));
}
