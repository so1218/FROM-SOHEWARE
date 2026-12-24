#include "Common/ShaderConstants.hlsli"

// パーティクル1つずつの位置、回転、大きさ、色
StructuredBuffer<ParticleInstanceData> gInstances : register(t0);
ConstantBuffer<FrameData> gFrameData : register(b0);

struct ParticleVSOutput
{
    float4 position : SV_POSITION;
    float2 uv : TEXCOORD;
    float4 color : COLOR;
    float textureIndex : TEXCOORD1;
};

ParticleVSOutput main(uint vertexId : SV_VertexID, uint instanceId : SV_InstanceID)
{
    ParticleVSOutput output;
    ParticleInstanceData instance = gInstances[instanceId];

    uint textureIndex = instance.textureAndFlags & 0x7FFFFFFF;
    uint isBillboard = (instance.textureAndFlags >> 31) & 1;

    // 板ポリゴンの6頂点のUV
    float2 uvList[6] =
    {
        float2(0, 1), // 左下
        float2(1, 1), // 右下
        float2(0, 0), // 左上
        float2(1, 1), // 右下
        float2(1, 0), // 右上
        float2(0, 0) // 左上
    };

    float2 uv = uvList[vertexId];
    // UVの上下を反転して、真ん中を原点にする
    float2 localPosition = float2(uv.x - 0.5f, 0.5f - uv.y);

    float3 worldPosition;

    // 板の面の中で回す
    float cosRotation = cos(instance.rotationZ);
    float sinRotation = sin(instance.rotationZ);
    float rotatedX = localPosition.x * cosRotation - localPosition.y * sinRotation;
    float rotatedY = localPosition.x * sinRotation + localPosition.y * cosRotation;

    if (isBillboard == 1)
    {
        float3 right = gFrameData.cameraRight;
        float3 up = gFrameData.cameraUp;
        worldPosition = instance.position + (rotatedX * right * instance.scale.x) + (rotatedY * up * instance.scale.y);
    }
    else
    {
        // 板をXY平面に置き、回転モジュールの向きへ回す
        float3 local = float3(localPosition.x * instance.scale.x, localPosition.y * instance.scale.y, 0.0f);
        float3 axis = instance.rotation.xyz;
        local += 2.0f * cross(axis, cross(axis, local) + instance.rotation.w * local);
        worldPosition = instance.position + local;
    }

    output.position = mul(float4(worldPosition, 1.0f), gFrameData.viewProjectionMatrix);
    output.uv = uv;
    output.color = instance.color;
    output.color.rgb *= instance.intensity;
    output.textureIndex = (float)textureIndex;

    return output;
}
