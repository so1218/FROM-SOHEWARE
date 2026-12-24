struct ParticleVSOutput
{
    float4 position : SV_POSITION;
    float2 uv : TEXCOORD;
    float4 color : COLOR;
    float textureIndex : TEXCOORD1;
};

Texture2D<float4> gTextures[] : register(t1);
SamplerState gSampler : register(s0);

float4 main(ParticleVSOutput input) : SV_TARGET
{
    uint textureIndex = (uint) (input.textureIndex + 0.5f);
    float4 textureColor = gTextures[NonUniformResourceIndex(textureIndex)].Sample(gSampler, input.uv);
    float4 finalColor = textureColor * input.color;

    // アルファが小さければ描画しない
    if (finalColor.a < 0.01)
        discard;

    return finalColor;
}
