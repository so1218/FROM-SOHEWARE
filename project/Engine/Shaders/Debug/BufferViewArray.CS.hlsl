#include "Debug/BufferView.hlsli"

Texture2DArray<float4> gSource : register(t0);

[numthreads(8, 8, 1)]
void main(uint3 dispatchThreadId : SV_DispatchThreadID)
{
    if (IsOutsideOutput(dispatchThreadId.xy))
        return;

    uint width, height, elementCount;
    gSource.GetDimensions(width, height, elementCount);
    uint2 sourceCoord = CalculateSourceCoord(dispatchThreadId.xy, uint2(width, height));
    uint slice = min(gBufferView.sliceIndex, elementCount - 1);
    WriteVisualized(dispatchThreadId.xy, gSource.Load(int4(sourceCoord, slice, 0)));
}
