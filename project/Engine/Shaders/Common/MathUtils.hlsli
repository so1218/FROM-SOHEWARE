#ifndef MATH_HLSLI
#define MATH_HLSLI

static const float kPi = 3.1415926535f;
static const float kEpsilon = 1e-5f;

// 5乗を掛け算だけで求め、Schlickの近似などで使う
float Pow5(float x)
{
    float x2 = x * x;
    return x2 * x2 * x;
}

float3 Pow5(float3 x)
{
    float3 x2 = x * x;
    return x2 * x2 * x;
}

// Dave HoskinsのHash without Sineによる、入力から決まる乱数

// 1つの値から、0~1を1つ
float Hash11(float seed)
{
    seed = frac(seed * 0.1031f);
    seed *= seed + 33.33f;
    seed *= seed + seed;
    return frac(seed);
}

// 2次元の座標から、0~1を1つ
float Hash12(float2 seed)
{
    float3 mixed = frac(float3(seed.xyx) * 0.1031f);
    mixed += dot(mixed, mixed.yzx + 33.33f);
    return frac((mixed.x + mixed.y) * mixed.z);
}

// 2次元の座標から、0~1を2つ
float2 Hash22(float2 seed)
{
    float3 mixed = frac(float3(seed.xyx) * float3(0.1031f, 0.1030f, 0.0973f));
    mixed += dot(mixed, mixed.yzx + 33.33f);
    return frac((mixed.xx + mixed.yz) * mixed.zy);
}

// 1つの値から、-1~1を3つ
float3 Hash31(float seed)
{
    float3 mixed = frac(float3(seed, seed, seed) * float3(0.1031f, 0.1030f, 0.0973f));
    mixed += dot(mixed, mixed.yzx + 33.33f);
    return frac((mixed.xxy + mixed.yzz) * mixed.zyx) * 2.0f - 1.0f;
}

// 3次元の座標から、-1~1を3つ
float3 Hash33(float3 mixed)
{
    mixed = frac(mixed * float3(0.1031f, 0.1030f, 0.0973f));
    mixed += dot(mixed, mixed.yxz + 33.33f);
    return -1.0f + 2.0f * frac((mixed.xxy + mixed.yxx) * mixed.zyx);
}

// Rec.709の重みで求めた明るさ
float CalculateLuminance(float3 color)
{
    return dot(color, float3(0.2126f, 0.7152f, 0.0722f));
}

// 画面の位置から決まる0~1のノイズで、ディザやSSAOの回転のずらしに使う
float InterleavedGradientNoise(float2 pixelPosition)
{
    float3 magic = float3(0.06711056f, 0.00583715f, 52.9829189f);
    return frac(magic.z * frac(dot(pixelPosition, magic.xy)));
}

// 時間などの1つの値から、なめらかに変わる-1~1を3つ
float3 ValueNoise31(float value)
{
    float cell = floor(value);
    float blend = frac(value);

    // 区切りの間を、smoothstepと同じ曲線でつなぐ
    blend = blend * blend * (3.0f - 2.0f * blend);
    return lerp(Hash31(cell), Hash31(cell + 1.0f), blend);
}

#endif