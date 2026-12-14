#include "Debug/BufferView.hlsli"

Texture3D<float4> gSource : register(t0);

[numthreads(8, 8, 1)]
void main(uint3 dispatchThreadId : SV_DispatchThreadID)
{
    if (IsOutsideOutput(dispatchThreadId.xy))
        return;

    uint width, height, depth;
    gSource.GetDimensions(width, height, depth);
    uint2 sourceCoord = CalculateSourceCoord(dispatchThreadId.xy, uint2(width, height));
    uint slice = min(gBufferView.sliceIndex, depth - 1);
    WriteVisualized(dispatchThreadId.xy, gSource.Load(int4(sourceCoord, slice, 0)));
}
