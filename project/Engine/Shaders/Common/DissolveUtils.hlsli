#ifndef DISSOLVE_UTILS_HLSLI
#define DISSOLVE_UTILS_HLSLI

// ディゾルブでしきい値と比べる値
float CalculateDissolveValue(float noise, float worldY, int mode, float heightMin, float heightMax)
{
    if (mode != 1)
    {
        return noise;
    }

    float height = saturate((worldY - heightMin) / max(heightMax - heightMin, 0.001f));
    return 1.0f - height;
}

#endif
