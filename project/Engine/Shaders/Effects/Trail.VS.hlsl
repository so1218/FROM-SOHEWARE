#include "Common/Trail.hlsli"
#include "Common/MathUtils.hlsli"

TrailVSOutput main(TrailVSInput input)
{
    TrailVSOutput output;

    output.texcoord = input.texcoord;
    float3 position = input.position.xyz;

    float time = gFrameData.time;

    if (gTrailMaterial.jitterStrength > 0.0f)
    {
        float u = input.texcoord.x + gTrailMaterial.jitterPhase + gTrailMaterial.instanceSeed;
        float timeOffset = time * gTrailMaterial.jitterSpeed;
        float3 offset = float3(0.0f, 0.0f, 0.0f);

        if (gTrailMaterial.jitterMode == 0) // なめらかに揺らす
        {
            offset.x = sin((u + timeOffset) * gTrailMaterial.jitterFrequency);
            offset.y = cos((u + timeOffset * 1.2f) * gTrailMaterial.jitterFrequency);
            offset.z = sin((u + timeOffset * 0.8f) * gTrailMaterial.jitterFrequency);
        }
        else // 一定の間隔で、ばらばらな形に切り替える
        {
            float timeStep = floor(time * gTrailMaterial.jitterSpeed);
            float baseSeed = timeStep * 13.0f + (gTrailMaterial.instanceSeed * 100.0f);
            float noisePosition = input.texcoord.x * gTrailMaterial.jitterFrequency;

            float3 noise = ValueNoise31(noisePosition + baseSeed);
            float3 sharpNoise = abs(ValueNoise31(noisePosition * 2.5f - baseSeed * 1.5f)) * 2.0f - 1.0f;

            offset = noise * 0.7f + sharpNoise * 0.3f;

            // 両端は動かさず、真ん中ほど大きく揺らす
            float pinEnvelope = sin(input.texcoord.x * kPi);
            offset *= pinEnvelope;
        }

        position += offset * gTrailMaterial.jitterStrength;
    }

    output.position = mul(float4(position, 1.0), gTransformationMatrix.WVP);
    output.color = input.color;

    return output;
}
