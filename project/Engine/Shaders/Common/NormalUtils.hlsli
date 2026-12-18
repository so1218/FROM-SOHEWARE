// 法線マップから、ワールドの法線を求める
float3 CalculateNormalFromMap(
    float3 vertexNormal, float3 vertexTangent, float2 uv,
    float normalIntensity, Texture2D<float4> normalTexture, SamplerState textureSampler)
{
    float3 mapSample = normalTexture.Sample(textureSampler, uv).rgb;

    // 0~1で入っている値を-1~1に戻す
    float3 mapNormal = mapSample * 2.0f - 1.0f;

    // 傾きだけを強めて、凹凸を強く見せる
    mapNormal.xy *= normalIntensity;

    float3 normal = normalize(vertexNormal);

    // 補間でずれた接線を、法線と直角になるよう直す
    float3 tangent = normalize(vertexTangent - dot(vertexTangent, normal) * normal);
    float3 bitangent = cross(normal, tangent);

    float3x3 tangentToWorld = float3x3(tangent, bitangent, normal);
    float3 transformedNormal = mul(mapNormal, tangentToWorld);

    return normalize(transformedNormal);
}
