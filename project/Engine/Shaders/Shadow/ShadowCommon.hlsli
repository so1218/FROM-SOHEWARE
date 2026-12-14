#ifndef SHADOW_COMMON_HLSLI
#define SHADOW_COMMON_HLSLI

struct ShadowVSOutput
{
    float4 position : SV_POSITION;
    float2 texcoord : TEXCOORD0;
    float worldY : TEXCOORD1;
};

#endif
